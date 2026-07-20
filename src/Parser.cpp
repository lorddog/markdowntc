/**
 * MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
 *
 * Copyright (c) 2026 LordDog
 * Open source — feel free to use, modify, and distribute.
 * Credits are appreciated but not required.
 */
#include "Parser.h"
#include "Theme.h"
#include "md4c.h"
#include <stack>
#include <windows.h>

// ── UTF-8 → UTF-16 ────────────────────────────────────────────────────────────
static std::wstring ToWide(const char* s, MD_SIZE len)
{
    if (!s || len == 0) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s, (int)len, nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, (int)len, w.data(), n);
    return w;
}

// ── Parser-Zustand ─────────────────────────────────────────────────────────────
// Pointer-sichere Variante: Blöcke werden als vollständige Objekte gebaut,
// erst nach leave_block() in die Elternliste eingefügt.
struct Frame {
    Block             header;   // der Block selbst (Kind, Level, …)
    std::vector<Block> children; // seine Kinder, während wir sie aufbauen
    int               textIdx = -1; // Index des aktuell mit Inline-Inhalt befüllten Blocks
};

struct ParseState {
    std::vector<Frame> stack;   // stack.back() = aktueller Container
    std::vector<Span>  spans;   // aktive Inline-Attribute (als Stack interpretiert)
    bool inThead = false;       // innerhalb MD_BLOCK_THEAD?

    // Häufig benötigte Hilfsmethoden
    Frame& top()  { return stack.back(); }
    Block& currentText() {
        return top().children[top().textIdx];
    }

    void pushFrame(Block hdr) {
        Frame f;
        f.header = std::move(hdr);
        stack.push_back(std::move(f));
    }

    // Schließt aktuellen Frame: fügt fertigen Block + seine Kinder in den Eltern-Frame ein
    void popAndCommit() {
        Frame done = std::move(stack.back());
        stack.pop_back();
        done.header.children = std::move(done.children);
        if (stack.empty()) {
            // Sollte nicht passieren nach DOC-Austritt, aber absichern
            stack.push_back({});
        } else {
            stack.back().children.push_back(std::move(done.header));
        }
    }

    // Fügt einen Blatt-Block in den aktuellen Container ein
    void addLeaf(Block b) {
        int idx = (int)top().children.size();
        top().children.push_back(std::move(b));
        top().textIdx = idx;
    }

    // Aktuellen Inline-Stil aus dem Span-Stack akkumulieren
    Span currentSpanAttrs() const {
        Span s;
        for (const auto& a : spans) {
            if (a.bold)   s.bold   = true;
            if (a.italic) s.italic = true;
            if (a.code)   s.code   = true;
            if (a.link)   { s.link = true; s.linkTarget = a.linkTarget; }
            if (a.color)  s.color  = a.color;
        }
        return s;
    }
};

// ── md4c Callbacks ─────────────────────────────────────────────────────────────
static int cb_enter_block(MD_BLOCKTYPE type, void* detail, void* ud)
{
    auto& s = *static_cast<ParseState*>(ud);

    switch (type) {
    case MD_BLOCK_DOC:
        s.pushFrame(Block{}); // Root-Frame
        break;

    case MD_BLOCK_H: {
        auto* d = static_cast<MD_BLOCK_H_DETAIL*>(detail);
        Block b; b.kind = BlockKind::Heading; b.level = d->level;
        s.addLeaf(std::move(b));
        break;
    }
    case MD_BLOCK_P: {
        Block b; b.kind = BlockKind::Paragraph;
        s.addLeaf(std::move(b));
        break;
    }
    case MD_BLOCK_CODE: {
        auto* d = static_cast<MD_BLOCK_CODE_DETAIL*>(detail);
        Block b; b.kind = BlockKind::FencedCode;
        if (d->lang.text)
            b.language = ToWide(d->lang.text, d->lang.size);
        s.addLeaf(std::move(b));
        break;
    }
    case MD_BLOCK_HR: {
        Block b; b.kind = BlockKind::Rule;
        s.top().children.push_back(std::move(b));
        s.top().textIdx = -1;
        break;
    }
    case MD_BLOCK_QUOTE: {
        Block hdr; hdr.kind = BlockKind::Quote;
        s.pushFrame(std::move(hdr));
        break;
    }
    case MD_BLOCK_UL: {
        Block hdr; hdr.kind = BlockKind::UList;
        s.pushFrame(std::move(hdr));
        break;
    }
    case MD_BLOCK_OL: {
        auto* d = static_cast<MD_BLOCK_OL_DETAIL*>(detail);
        Block hdr; hdr.kind = BlockKind::OList;
        hdr.ordered = true; hdr.ordinal = d->start;
        s.pushFrame(std::move(hdr));
        break;
    }
    case MD_BLOCK_LI: {
        // Ordinal-Zähler im Eltern-OList-Header pflegen
        Frame& parent = s.top();
        Block hdr; hdr.kind = BlockKind::Item;
        hdr.ordered  = parent.header.ordered;
        hdr.ordinal  = parent.header.ordinal++;
        hdr.listDepth = (int)s.stack.size() - 1;
        s.pushFrame(std::move(hdr));
        break;
    }
    case MD_BLOCK_TABLE: {
        auto* d = static_cast<MD_BLOCK_TABLE_DETAIL*>(detail);
        Block hdr; hdr.kind = BlockKind::Table; hdr.colCount = (int)d->col_count;
        s.pushFrame(std::move(hdr));
        break;
    }
    case MD_BLOCK_THEAD:
        s.inThead = true;
        break;
    case MD_BLOCK_TBODY:
        s.inThead = false;
        break;
    case MD_BLOCK_TR: {
        Block hdr; hdr.kind = BlockKind::TableRow; hdr.tableHeader = s.inThead;
        s.pushFrame(std::move(hdr));
        break;
    }
    case MD_BLOCK_TH:
    case MD_BLOCK_TD: {
        auto* d = static_cast<MD_BLOCK_TD_DETAIL*>(detail);
        Block b; b.kind = BlockKind::TableCell; b.align = (CellAlign)d->align;
        s.addLeaf(std::move(b));
        break;
    }
    default: break;
    }
    return 0;
}

static int cb_leave_block(MD_BLOCKTYPE type, void* /*detail*/, void* ud)
{
    auto& s = *static_cast<ParseState*>(ud);
    switch (type) {
    case MD_BLOCK_DOC:
        // Root-Frame bleibt stehen; wir lesen .children danach aus
        break;
    case MD_BLOCK_QUOTE:
    case MD_BLOCK_UL:
    case MD_BLOCK_OL:
    case MD_BLOCK_LI:
    case MD_BLOCK_TABLE:
    case MD_BLOCK_TR:
        s.popAndCommit();
        break;
    case MD_BLOCK_THEAD:
    case MD_BLOCK_TBODY:
        break; // kein eigener Frame, kein Wert zu committen
    default:
        s.top().textIdx = -1; // Blatt-Block beendet
        break;
    }
    return 0;
}

static int cb_enter_span(MD_SPANTYPE type, void* detail, void* ud)
{
    auto& s = *static_cast<ParseState*>(ud);
    Span attr;
    switch (type) {
    case MD_SPAN_STRONG: attr.bold   = true; break;
    case MD_SPAN_EM:     attr.italic = true; break;
    case MD_SPAN_CODE:   attr.code   = true; attr.color = Theme::INLINE_CODE; break;
    case MD_SPAN_A: {
        auto* d = static_cast<MD_SPAN_A_DETAIL*>(detail);
        attr.link = true; attr.color = Theme::LINK;
        attr.linkTarget = ToWide(d->href.text, d->href.size);
        break;
    }
    default: break;
    }
    s.spans.push_back(attr);
    return 0;
}

static int cb_leave_span(MD_SPANTYPE /*type*/, void* /*detail*/, void* ud)
{
    auto& s = *static_cast<ParseState*>(ud);
    if (!s.spans.empty()) s.spans.pop_back();
    return 0;
}

static int cb_text(MD_TEXTTYPE type, const MD_CHAR* text, MD_SIZE size, void* ud)
{
    auto& s = *static_cast<ParseState*>(ud);

    // Tight-Listen: md4c sendet Text direkt im LI-Frame ohne MD_BLOCK_P.
    // Impliziten Paragraph erzeugen, damit der Text nicht verworfen wird.
    if (s.top().textIdx < 0 && s.top().header.kind == BlockKind::Item) {
        Block b; b.kind = BlockKind::Paragraph;
        s.addLeaf(std::move(b));
    }

    if (s.top().textIdx < 0) return 0; // kein aktiver Text-Block

    Block& blk = s.currentText();

    std::wstring wtext = ToWide(text, size);
    if (type == MD_TEXT_SOFTBR) wtext = L" ";
    if (type == MD_TEXT_BR)     wtext = L"\n";
    if (wtext.empty()) return 0;

    if (blk.kind == BlockKind::FencedCode) {
        blk.codeText += wtext;
        return 0;
    }

    Span sp = s.currentSpanAttrs();
    sp.text = std::move(wtext);
    blk.spans.push_back(std::move(sp));
    return 0;
}

// ── Öffentliche Funktion ───────────────────────────────────────────────────────
Document ParseMarkdown(const std::string& utf8)
{
    ParseState state;

    MD_PARSER parser = {};
    parser.abi_version = 0;
    parser.flags       = MD_FLAG_STRIKETHROUGH | MD_FLAG_TABLES | MD_FLAG_TASKLISTS
                       | MD_FLAG_NOHTMLSPANS | MD_FLAG_NOHTMLBLOCKS;
    parser.enter_block = cb_enter_block;
    parser.leave_block = cb_leave_block;
    parser.enter_span  = cb_enter_span;
    parser.leave_span  = cb_leave_span;
    parser.text        = cb_text;

    md_parse(utf8.c_str(), (MD_SIZE)utf8.size(), &parser, &state);

    // Root-Frame: .children sind die Top-Level-Blöcke
    if (!state.stack.empty())
        return std::move(state.stack.front().children);
    return {};
}
