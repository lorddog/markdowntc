/**
 * MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
 *
 * Copyright (c) 2026 LordDog
 * Open source — feel free to use, modify, and distribute.
 * Credits are appreciated but not required.
 */
#include "RtfBuilder.h"
#include "SyntaxHighlighter.h"
#include "Theme.h"
#include <windows.h>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>

// RTF-Farbtabelle (1-basiert)
namespace Ci {
    constexpr int FG        =  1;  // Catppuccin text
    constexpr int H1        =  2;  // red
    constexpr int H2        =  3;  // mauve  (auch: Bullet, inline-code-farbe)
    constexpr int H3        =  4;  // blue
    constexpr int H4        =  5;  // green
    constexpr int H5        =  6;  // yellow
    constexpr int H6        =  7;  // peach
    constexpr int LINK      =  8;  // sky
    constexpr int SUBTLE    =  9;  // overlay0
    constexpr int QUOTE_FG  = 10;  // overlay2
    constexpr int CODE_BG   = 11;  // surface0
    constexpr int SURFACE   = 12;  // surface1 (rule, borders)
    constexpr int ICODE_FG  =  2;  // inline-code text = H1 (red)
    constexpr int BULLET    =  3;  // bullet = H2 (mauve)
}

// ── Hilfsfunktionen ───────────────────────────────────────────────────────────

static std::string rgb_entry(COLORREF c)
{
    char buf[48];
    snprintf(buf, sizeof(buf), "\\red%u\\green%u\\blue%u;",
        GetRValue(c), GetGValue(c), GetBValue(c));
    return buf;
}

// RTF-Header: Font- und Farbtabelle
static std::string rtf_header()
{
    std::string h;
    h.reserve(512);
    h += "{\\rtf1\\ansi\\uc1\r\n";
    h += "{\\fonttbl\r\n";
    h += "{\\f0\\fswiss\\fcharset0 Segoe UI;}\r\n";
    h += "{\\f1\\fmodern\\fcharset0 Cascadia Mono;}\r\n";
    h += "}\r\n";
    h += "{\\colortbl;";
    // 1..12 – Reihenfolge muss exakt mit den Ci:: Konstanten übereinstimmen
    h += rgb_entry(Theme::FG);          //  1
    h += rgb_entry(Theme::H1);          //  2
    h += rgb_entry(Theme::H2);          //  3
    h += rgb_entry(Theme::H3);          //  4
    h += rgb_entry(Theme::H4);          //  5
    h += rgb_entry(Theme::H5);          //  6
    h += rgb_entry(Theme::H6);          //  7
    h += rgb_entry(Theme::LINK);        //  8
    h += rgb_entry(Theme::SUBTLE);      //  9
    h += rgb_entry(Theme::QUOTE_FG);    // 10
    h += rgb_entry(Theme::CODE_BG);     // 11
    h += rgb_entry(Theme::RULE);        // 12
    h += "}\r\n";
    // Standard: Segoe UI 14 pt, FG-Farbe, Absatz-Zurücksetzen
    h += "\\pard\\f0\\fs28\\cf1 ";
    return h;
}

// RTF-Zeichen escapen; newline → \line (Zeilenumbruch im Absatz)
static std::string escape(const std::wstring& s, bool nl_as_line = false)
{
    std::string out;
    out.reserve(s.size() * 2);
    for (wchar_t c : s) {
        if      (c == L'\\') { out += "\\\\"; }
        else if (c == L'{')  { out += "\\{"; }
        else if (c == L'}')  { out += "\\}"; }
        else if (c == L'\r') { /* ignorieren */ }
        else if (c == L'\n') {
            if (nl_as_line) out += "\\line "; else out += ' ';
        }
        else if (c < 0x20)   { /* andere Steuerzeichen überspringen */ }
        else if (c <= 0x7E)  { out += (char)c; }
        else {
            // RTF-Unicode-Escape: \uN? – N ist vorzeichenbehaftete 16-Bit-Zahl
            char buf[16];
            snprintf(buf, sizeof(buf), "\\u%d?", (int)(short)c);
            out += buf;
        }
    }
    return out;
}

// Inline-Spans → RTF-Text (kein \pard, kein \par)
static std::string spans_to_rtf(const std::vector<Span>& spans)
{
    std::string out;
    for (const auto& sp : spans) {
        // Links: echtes RTF-Hyperlink-Feld, damit RichEdit beim Klick eine
        // EN_LINK-Benachrichtigung inkl. Ziel-URL liefert.
        if (sp.link) {
            out += "{\\field{\\*\\fldinst{HYPERLINK \"";
            out += escape(sp.linkTarget);
            out += "\"}}{\\fldrslt{\\cf"; out += std::to_string(Ci::LINK); out += "\\ul ";
            if (sp.bold && sp.italic) out += "\\b\\i ";
            else if (sp.bold)         out += "\\b ";
            else if (sp.italic)       out += "\\i ";
            out += escape(sp.text);
            out += "}}}";
            continue;
        }

        bool grp = sp.bold || sp.italic || sp.code;
        if (grp) out += '{';

        if (sp.code) {
            // Inline-Code: Monospace, rote Farbe, leichter Hintergrund (cb)
            out += "\\f1\\fs26\\cf";
            out += std::to_string(Ci::ICODE_FG);
            out += "\\cb";
            out += std::to_string(Ci::CODE_BG);
            out += ' ';
        } else {
            if (sp.bold && sp.italic) out += "\\b\\i ";
            else if (sp.bold)         out += "\\b ";
            else if (sp.italic)       out += "\\i ";
        }

        out += escape(sp.text);

        // Inline-Code: Hintergrundfarbe zurücksetzen
        if (sp.code) out += "\\cb0 ";

        if (grp) out += '}';
    }
    return out;
}

// ── Block-Funktionen ─────────────────────────────────────────────────────────

static int g_cellWidthTwips = 9000; // wird in BuildRtf gesetzt

static std::string block_to_rtf(const Block& b, int depth = 0);

static std::string table_to_rtf(const Block& b)
{
    int colCount = b.colCount > 0 ? b.colCount
                 : (b.children.empty() ? 0 : (int)b.children[0].children.size());
    if (colCount <= 0) return {};

    const int total = g_cellWidthTwips;
    std::vector<int> cellx(colCount);
    for (int i = 0; i < colCount; ++i)
        cellx[i] = total * (i + 1) / colCount;

    auto rtfAlign = [](CellAlign a) -> const char* {
        switch (a) {
        case CellAlign::Center: return "\\qc";
        case CellAlign::Right:  return "\\qr";
        default:                return "\\ql";
        }
    };

    std::string out;
    for (const auto& row : b.children) {
        out += "\\trowd\\trgaph0\\trleft0\r\n";
        for (int c = 0; c < colCount; ++c) {
            out += "\\clbrdrt\\brdrs\\brdrw10\\brdrcf"; out += std::to_string(Ci::SURFACE);
            out += "\\clbrdrb\\brdrs\\brdrw10\\brdrcf"; out += std::to_string(Ci::SURFACE);
            out += "\\clbrdrl\\brdrs\\brdrw10\\brdrcf"; out += std::to_string(Ci::SURFACE);
            out += "\\clbrdrr\\brdrs\\brdrw10\\brdrcf"; out += std::to_string(Ci::SURFACE);
            out += "\r\n\\clpadt60\\clpadb60\\clpadl120\\clpadr120"
                   "\\clpadft3\\clpadfb3\\clpadfl3\\clpadfr3\r\n";
            if (row.tableHeader) {
                out += "\\clcbpat"; out += std::to_string(Ci::CODE_BG);
            }
            out += "\\cellx"; out += std::to_string(cellx[c]); out += "\r\n";
        }
        for (int c = 0; c < colCount; ++c) {
            const Block* cell = (c < (int)row.children.size()) ? &row.children[c] : nullptr;
            out += "\\pard\\intbl";
            out += rtfAlign(cell ? cell->align : CellAlign::Default);
            out += "\\sb0\\sa0\\f0\\fs24\\cf"; out += std::to_string(Ci::FG); out += ' ';
            if (row.tableHeader) out += "\\b ";
            if (cell) out += spans_to_rtf(cell->spans);
            if (row.tableHeader) out += "\\b0 ";
            out += "\\cell\r\n";
        }
        out += "\\row\r\n";
    }
    out += "\\pard\\sb60\\sa0\\f0\\fs6 \\par\r\n";
    return out;
}

static std::string heading_to_rtf(const Block& b)
{
    std::string out;
    int ci, fs, sb, sa;
    switch (b.level) {
    case 1: ci = Ci::H1; fs = 44; sb = 280; sa = 80; break;  // 22pt
    case 2: ci = Ci::H2; fs = 38; sb = 240; sa = 60; break;  // 19pt
    case 3: ci = Ci::H3; fs = 34; sb = 200; sa = 60; break;  // 17pt
    case 4: ci = Ci::H4; fs = 30; sb = 180; sa = 40; break;  // 15pt
    case 5: ci = Ci::H5; fs = 28; sb = 160; sa = 40; break;  // 14pt
    default:ci = Ci::H6; fs = 26; sb = 140; sa = 40; break;  // 13pt
    }

    out += "\\pard\\sb"; out += std::to_string(sb);
    out += "\\sa";       out += std::to_string(sa);

    // H1/H2 bekommen eine Unterstrich-Border
    if (b.level <= 2) {
        out += "\\brdrb\\brdrs\\brdrw10\\brdrcf";
        out += std::to_string(ci);
    }

    out += "\\b\\fs"; out += std::to_string(fs);
    out += "\\cf";    out += std::to_string(ci);
    out += ' ';
    out += spans_to_rtf(b.spans);
    out += "\\par\r\n";
    return out;
}

static std::string paragraph_to_rtf(const Block& b, int li_twips = 0)
{
    std::string out;
    out += "\\pard\\sb0\\sa120\\f0\\fs28\\cf";
    out += std::to_string(Ci::FG);
    if (li_twips > 0) {
        out += "\\li"; out += std::to_string(li_twips);
    }
    out += ' ';
    out += spans_to_rtf(b.spans);
    out += "\\par\r\n";
    return out;
}

static std::string codeblock_to_rtf(const Block& b)
{
    const int cellWidthTwips = g_cellWidthTwips;
    std::string out;

    // Sprache-Label (subtil) vor dem Code-Block
    if (!b.language.empty()) {
        out += "\\pard\\sb60\\sa0\\f0\\fs20\\cf";
        out += std::to_string(Ci::SUBTLE);
        out += ' ';
        out += escape(b.language);
        out += "\\par\r\n";
    }

    // Trailing-Newlines entfernen
    std::wstring code = b.codeText;
    while (!code.empty() && (code.back() == L'\n' || code.back() == L'\r'))
        code.pop_back();

    // TokKind → RTF-Farb-Index
    auto tok_ci = [](TokKind k) -> int {
        switch (k) {
        case TokKind::Keyword: return Ci::H2;     // mauve
        case TokKind::String:  return Ci::H4;     // green
        case TokKind::Number:  return Ci::H6;     // peach
        case TokKind::Comment: return Ci::SUBTLE; // gray
        default:               return Ci::FG;
        }
    };

    // Tokenisieren + Multi-Zeilen-Tokens am \n aufteilen
    auto raw = Tokenize(code, b.language);
    std::vector<SynToken> flat;
    flat.reserve(raw.size());
    for (auto& tok : raw) {
        size_t start = 0;
        for (size_t j = 0; j <= tok.text.size(); ++j) {
            if (j == tok.text.size() || tok.text[j] == L'\n') {
                if (j > start)
                    flat.push_back({tok.text.substr(start, j - start), tok.kind});
                if (j < tok.text.size())
                    flat.push_back({L"\n", TokKind::Default});
                start = j + 1;
            }
        }
    }

    // Tokens in Zeilen aufteilen
    std::vector<std::vector<SynToken>> lines;
    lines.emplace_back();
    for (auto& tok : flat) {
        if (tok.text == L"\n") lines.emplace_back();
        else                   lines.back().push_back(tok);
    }
    if (lines.empty()) lines.emplace_back();

    // Border in CODE_BG-Farbe = optisch unsichtbar (brdrnil wird von RichEdit ignoriert)
    std::string cellHdr;
    cellHdr += "\\trowd\\trgaph0\\trleft0\r\n";
    cellHdr += "\\clbrdrt\\brdrs\\brdrw1\\brdrcf"; cellHdr += std::to_string(Ci::CODE_BG);
    cellHdr += "\\clbrdrb\\brdrs\\brdrw1\\brdrcf"; cellHdr += std::to_string(Ci::CODE_BG);
    cellHdr += "\\clbrdrl\\brdrs\\brdrw1\\brdrcf"; cellHdr += std::to_string(Ci::CODE_BG);
    cellHdr += "\\clbrdrr\\brdrs\\brdrw1\\brdrcf"; cellHdr += std::to_string(Ci::CODE_BG);
    cellHdr += "\r\n\\clpadt0\\clpadb0\\clpadl0\\clpadr0"
               "\\clpadft3\\clpadfb3\\clpadfl3\\clpadfr3\r\n";
    cellHdr += "\\clcbpat"; cellHdr += std::to_string(Ci::CODE_BG);
    cellHdr += "\\cellx"; cellHdr += std::to_string(cellWidthTwips); cellHdr += "\r\n";

    for (const auto& line : lines) {
        out += cellHdr;
        out += "\\pard\\intbl\\sb0\\sa0\\li240\\ri0\\f1\\fs24\\cf1 ";
        for (const auto& tok : line) {
            int ci = tok_ci(tok.kind);
            if (ci != Ci::FG) {
                out += "{\\cf"; out += std::to_string(ci); out += ' ';
                out += escape(tok.text);
                out += '}';
            } else {
                out += escape(tok.text);
            }
        }
        out += "\\cell\r\n\\row\r\n";
    }

    // Aus Tabellenmodus heraus + minimaler Abstand
    out += "\\pard\\sb60\\sa0\\f0\\fs6 \\par\r\n";
    return out;
}

static std::string rule_to_rtf()
{
    // Horizontale Linie: Absatz mit unterem Rahmen
    std::string out;
    out += "\\pard\\sb100\\sa100\\brdrb\\brdrs\\brdrw15\\brdrcf";
    out += std::to_string(Ci::SURFACE);
    out += " \\par\r\n";
    return out;
}

static std::string quote_to_rtf(const Block& b)
{
    std::string out;
    for (const auto& child : b.children) {
        if (child.kind == BlockKind::Paragraph) {
            out += "\\pard\\li480\\sb60\\sa60";
            out += "\\brdrl\\brdrs\\brdrw30\\brdrcf";
            out += std::to_string(Ci::SURFACE);
            out += "\\brsp120\\f0\\fs28\\cf";
            out += std::to_string(Ci::QUOTE_FG);
            out += ' ';
            out += spans_to_rtf(child.spans);
            out += "\\par\r\n";
        } else {
            // Verschachtelte Blöcke im Quote mit Einrückung
            out += block_to_rtf(child, 1);
        }
    }
    return out;
}

static std::string list_item_to_rtf(const Block& item, bool ordered, int ordinal, int depth)
{
    std::string out;
    // 480 Twips ≈ 8,5 mm Basiseinrückung; jede Tiefe +360 Twips
    int li = 480 + depth * 360;

    bool first = true;
    for (const auto& child : item.children) {
        if (child.kind == BlockKind::Paragraph && first) {
            out += "\\pard\\li"; out += std::to_string(li);
            out += "\\fi-240\\sb30\\sa30\\f0\\fs28\\cf";
            out += std::to_string(Ci::FG);
            out += ' ';

            // Bullet / Ordnungszahl
            if (ordered) {
                out += "{\\cf"; out += std::to_string(Ci::BULLET); out += ' ';
                out += std::to_string(ordinal);
                out += ".}\\tab ";
            } else {
                // Bullet-Zeichen U+2022 •
                out += "{\\cf"; out += std::to_string(Ci::BULLET);
                out += " \\u8226?}\\tab ";
            }

            out += spans_to_rtf(child.spans);
            out += "\\par\r\n";
            first = false;
        } else {
            // Folge-Absätze / verschachtelte Listen ohne neues Bullet
            out += block_to_rtf(child, depth + 1);
        }
    }
    return out;
}

static std::string block_to_rtf(const Block& b, int depth)
{
    switch (b.kind) {

    case BlockKind::Heading:
        return heading_to_rtf(b);

    case BlockKind::Paragraph:
        return paragraph_to_rtf(b, depth * 480);

    case BlockKind::FencedCode:
        return codeblock_to_rtf(b);

    case BlockKind::Rule:
        return rule_to_rtf();

    case BlockKind::Table:
        return table_to_rtf(b);

    case BlockKind::Quote:
        return quote_to_rtf(b);

    case BlockKind::UList:
    case BlockKind::OList: {
        std::string out;
        int ord = b.ordinal;
        for (const auto& item : b.children) {
            out += list_item_to_rtf(item, b.ordered, ord++, depth);
        }
        return out;
    }

    case BlockKind::Item:
        // Sollte nur über den UList/OList-Pfad erreichbar sein
        return list_item_to_rtf(b, b.ordered, b.ordinal, depth);

    case BlockKind::Blank:
    default:
        return "\\pard\\sb60\\sa60 \\par\r\n";
    }
}

// ── Öffentliche API ──────────────────────────────────────────────────────────

std::string BuildRtf(const Document& doc, int cellWidthTwips)
{
    g_cellWidthTwips = (cellWidthTwips > 500) ? cellWidthTwips : 9000;
    std::string out;
    out.reserve(doc.size() * 256);
    out += rtf_header();
    for (const auto& b : doc) {
        out += block_to_rtf(b, 0);
    }
    out += "\\pard\\f0\\fs28\\cf1 \r\n}";
    return out;
}
