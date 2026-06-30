/**
 * MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
 *
 * Copyright (c) 2026 LordDog
 * Open source — feel free to use, modify, and distribute.
 * Credits are appreciated but not required.
 */
#include "Renderer.h"
#include "Theme.h"
#include <algorithm>
#include <vector>
#include <string>

// ── Font-Cache ─────────────────────────────────────────────────────────────────
// Alle Fonts werden einmalig aus dem ersten MdView erstellt und nie freigegeben
// (Lebensdauer = Prozess-Lebensdauer).
struct FontSet {
    HFONT regular   = nullptr;
    HFONT bold      = nullptr;
    HFONT italic    = nullptr;
    HFONT boldItalic= nullptr;
    HFONT mono      = nullptr;
    HFONT monoBold  = nullptr;
    int   lineH     = 0;  // Zeilenhöhe regulär
    int   monoLineH = 0;
};

static FontSet g_fonts;
static bool    g_fontsReady = false;

static void EnsureFonts(HDC hdc)
{
    if (g_fontsReady) return;

    auto makeFont = [&](int weight, bool italic, bool mono, int ptExtra = 0) -> HFONT {
        LOGFONTW lf = {};
        lf.lfHeight         = -MulDiv(13 + ptExtra, GetDeviceCaps(hdc, LOGPIXELSY), 72);
        lf.lfWeight         = weight;
        lf.lfItalic         = italic ? TRUE : FALSE;
        lf.lfCharSet        = DEFAULT_CHARSET;
        lf.lfQuality        = CLEARTYPE_QUALITY;
        lf.lfPitchAndFamily = mono ? (FIXED_PITCH | FF_MODERN) : (DEFAULT_PITCH | FF_SWISS);
        wcscpy_s(lf.lfFaceName, mono ? L"Cascadia Mono" : L"Segoe UI");
        HFONT f = CreateFontIndirectW(&lf);
        if (!f) {
            // Fallback
            wcscpy_s(lf.lfFaceName, mono ? L"Consolas" : L"Tahoma");
            f = CreateFontIndirectW(&lf);
        }
        return f;
    };

    g_fonts.regular    = makeFont(FW_NORMAL, false, false);
    g_fonts.bold       = makeFont(FW_BOLD,   false, false);
    g_fonts.italic     = makeFont(FW_NORMAL, true,  false);
    g_fonts.boldItalic = makeFont(FW_BOLD,   true,  false);
    g_fonts.mono       = makeFont(FW_NORMAL, false, true);
    g_fonts.monoBold   = makeFont(FW_BOLD,   false, true);

    HFONT prev = (HFONT)SelectObject(hdc, g_fonts.regular);
    TEXTMETRICW tm;
    GetTextMetricsW(hdc, &tm);
    g_fonts.lineH = tm.tmHeight + tm.tmExternalLeading + 2;

    SelectObject(hdc, g_fonts.mono);
    GetTextMetricsW(hdc, &tm);
    g_fonts.monoLineH = tm.tmHeight + tm.tmExternalLeading + 1;

    SelectObject(hdc, prev);
    g_fontsReady = true;
}

static HFONT PickFont(bool bold, bool italic, bool mono)
{
    if (mono)  return bold ? g_fonts.monoBold : g_fonts.mono;
    if (bold && italic) return g_fonts.boldItalic;
    if (bold)           return g_fonts.bold;
    if (italic)         return g_fonts.italic;
    return g_fonts.regular;
}

// ── Hilfsfunktionen ────────────────────────────────────────────────────────────
static COLORREF HeadingColor(int level)
{
    switch (level) {
    case 1: return Theme::H1;
    case 2: return Theme::H2;
    case 3: return Theme::H3;
    case 4: return Theme::H4;
    case 5: return Theme::H5;
    default: return Theme::H6;
    }
}

static int HeadingExtraPt(int level)
{
    switch (level) {
    case 1: return 8;
    case 2: return 5;
    case 3: return 3;
    case 4: return 1;
    default: return 0;
    }
}

// Heading-Font mit Größen-Variation
static HFONT GetHeadingFont(HDC hdc, int level)
{
    int extra = HeadingExtraPt(level);
    if (extra == 0) return g_fonts.bold;

    // Nicht gecachte Heading-Fonts – klein und einmalig
    LOGFONTW lf = {};
    lf.lfHeight   = -MulDiv(13 + extra, GetDeviceCaps(hdc, LOGPIXELSY), 72);
    lf.lfWeight   = FW_BOLD;
    lf.lfCharSet  = DEFAULT_CHARSET;
    lf.lfQuality  = CLEARTYPE_QUALITY;
    lf.lfPitchAndFamily = DEFAULT_PITCH | FF_SWISS;
    wcscpy_s(lf.lfFaceName, L"Segoe UI");
    return CreateFontIndirectW(&lf); // Caller must DeleteObject
}

// ── Inline-Text messen und zeichnen ──────────────────────────────────────────
// Gibt Gesamthöhe des gerenderten Texts zurück.
// drawY < 0 → nur messen
static int RenderSpans(HDC hdc,
                       const std::vector<Span>& spans,
                       int x0, int y0, int availW,
                       COLORREF forceFg,
                       bool measure,
                       CellAlign align = CellAlign::Default)
{
    if (spans.empty()) return g_fonts.lineH;

    struct Word { std::wstring text; int w; bool bold; bool italic; bool code; COLORREF fg; COLORREF bg; };
    std::vector<Word> words;

    // Alle Spans in Wörter aufteilen, Breite messen
    for (const auto& sp : spans) {
        HFONT f = PickFont(sp.bold, sp.italic, sp.code);
        HFONT prev = (HFONT)SelectObject(hdc, f);
        COLORREF fg = forceFg ? forceFg : (sp.color ? sp.color : Theme::FG);
        COLORREF bg = sp.code ? Theme::CODE_BG : CLR_INVALID;

        // Span-Text in Wörter zerlegen (an Leerzeichen)
        std::wstring tok;
        for (wchar_t c : sp.text) {
            if (c == L' ' || c == L'\n') {
                if (!tok.empty()) {
                    SIZE sz; GetTextExtentPoint32W(hdc, tok.c_str(), (int)tok.size(), &sz);
                    words.push_back({ tok + L" ", sz.cx, sp.bold, sp.italic, sp.code, fg, bg });
                    tok.clear();
                }
            } else {
                tok += c;
            }
        }
        if (!tok.empty()) {
            SIZE sz; GetTextExtentPoint32W(hdc, tok.c_str(), (int)tok.size(), &sz);
            words.push_back({ tok, sz.cx, sp.bold, sp.italic, sp.code, fg, bg });
        }
        SelectObject(hdc, prev);
    }

    // Wörter in Zeilen umbrechen
    int lineH = g_fonts.lineH;
    std::vector<std::vector<Word>> lines;
    lines.emplace_back();
    int lineW = 0;
    for (auto& w : words) {
        bool wrap = (lineW + w.w > availW) && (lineW > 0);
        if (wrap) { lines.emplace_back(); lineW = 0; }
        lines.back().push_back(w);
        lineW += w.w;
    }

    if (!measure) {
        int lineY = y0;
        for (auto& line : lines) {
            int lineWidth = 0;
            for (auto& w : line) lineWidth += w.w;

            int lineX = x0;
            if (align == CellAlign::Center) lineX = x0 + std::max(0, (availW - lineWidth) / 2);
            else if (align == CellAlign::Right) lineX = x0 + std::max(0, availW - lineWidth);

            for (auto& w : line) {
                HFONT f    = PickFont(w.bold, w.italic, w.code);
                HFONT prev = (HFONT)SelectObject(hdc, f);
                SetTextColor(hdc, w.fg);
                if (w.bg != CLR_INVALID) {
                    SetBkColor(hdc, w.bg);
                    SetBkMode(hdc, OPAQUE);
                } else {
                    SetBkMode(hdc, TRANSPARENT);
                }
                TextOutW(hdc, lineX, lineY, w.text.c_str(), (int)w.text.size());
                SelectObject(hdc, prev);
                lineX += w.w;
            }
            lineY += lineH;
        }
    }

    return (int)lines.size() * lineH;
}

// ── Code-Block zeichnen ────────────────────────────────────────────────────────
static int RenderCode(HDC hdc, const Block& b, int x, int y, int w, bool measure)
{
    HFONT prev = (HFONT)SelectObject(hdc, g_fonts.mono);

    // Zeilen aufteilen
    std::vector<std::wstring> lines;
    std::wstring cur;
    for (wchar_t c : b.codeText) {
        if (c == L'\n') { lines.push_back(cur); cur.clear(); }
        else cur += c;
    }
    if (!cur.empty()) lines.push_back(cur);
    if (lines.empty()) lines.push_back(L"");

    // Längste Zeile messen für Hintergrundbreite
    int maxLineW = w;
    for (const auto& l : lines) {
        SIZE sz; GetTextExtentPoint32W(hdc, l.c_str(), (int)l.size(), &sz);
        maxLineW = std::max(maxLineW, (int)sz.cx + Theme::CODE_PAD_X * 2);
    }

    int totalH = (int)lines.size() * g_fonts.monoLineH + Theme::CODE_PAD_Y * 2;

    if (!measure) {
        RECT bg = { x, y, x + std::min(maxLineW, w), y + totalH };
        HBRUSH br = CreateSolidBrush(Theme::CODE_BG);
        FillRect(hdc, &bg, br);
        DeleteObject(br);

        // Border oben + unten
        HPEN pen = CreatePen(PS_SOLID, 1, Theme::CODE_BORDER);
        HPEN prevPen = (HPEN)SelectObject(hdc, pen);
        MoveToEx(hdc, x, y, nullptr);         LineTo(hdc, bg.right, y);
        MoveToEx(hdc, x, y + totalH - 1, nullptr); LineTo(hdc, bg.right, y + totalH - 1);
        SelectObject(hdc, prevPen);
        DeleteObject(pen);

        // Sprache-Label
        if (!b.language.empty()) {
            HFONT fSmall = PickFont(false, true, false);
            SelectObject(hdc, fSmall);
            SetTextColor(hdc, Theme::SUBTLE);
            SetBkMode(hdc, TRANSPARENT);
            SIZE sz; GetTextExtentPoint32W(hdc, b.language.c_str(), (int)b.language.size(), &sz);
            TextOutW(hdc, x + maxLineW - sz.cx - Theme::CODE_PAD_X, y + 1,
                     b.language.c_str(), (int)b.language.size());
            SelectObject(hdc, g_fonts.mono);
        }

        SetTextColor(hdc, Theme::CODE_FG);
        SetBkColor(hdc, Theme::CODE_BG);
        SetBkMode(hdc, OPAQUE);
        int ly = y + Theme::CODE_PAD_Y;
        for (const auto& l : lines) {
            TextOutW(hdc, x + Theme::CODE_PAD_X, ly, l.c_str(), (int)l.size());
            ly += g_fonts.monoLineH;
        }
    }

    SelectObject(hdc, prev);
    return totalH;
}

// ── Horizontale Linie ──────────────────────────────────────────────────────────
static int RenderRule(HDC hdc, int x, int y, int w, bool measure)
{
    if (!measure) {
        HPEN pen = CreatePen(PS_SOLID, 1, Theme::RULE);
        HPEN prev = (HPEN)SelectObject(hdc, pen);
        MoveToEx(hdc, x, y + g_fonts.lineH / 2, nullptr);
        LineTo(hdc, x + w, y + g_fonts.lineH / 2);
        SelectObject(hdc, prev);
        DeleteObject(pen);
    }
    return g_fonts.lineH;
}

// ── Tabelle zeichnen ────────────────────────────────────────────────────────────
static int RenderTable(HDC hdc, const Block& b, int x, int y, int w, bool measure)
{
    int colCount = b.colCount > 0 ? b.colCount
                 : (b.children.empty() ? 0 : (int)b.children[0].children.size());
    if (colCount <= 0) return 0;

    std::vector<int> colX(colCount + 1);
    for (int i = 0; i <= colCount; ++i)
        colX[i] = x + (w * i) / colCount;

    HFONT prevFont = (HFONT)SelectObject(hdc, g_fonts.regular);
    int curY = y;

    for (const auto& row : b.children) {
        HFONT rowFont = row.tableHeader ? g_fonts.bold : g_fonts.regular;
        SelectObject(hdc, rowFont);

        int rowH = 0;
        for (int c = 0; c < colCount && c < (int)row.children.size(); ++c) {
            int cellW = std::max(colX[c + 1] - colX[c] - Theme::TABLE_PAD_X * 2, 1);
            rowH = std::max(rowH, RenderSpans(hdc, row.children[c].spans, 0, 0, cellW, 0, true));
        }
        rowH += Theme::TABLE_PAD_Y * 2;

        if (!measure) {
            if (row.tableHeader) {
                RECT bg = { colX[0], curY, colX[colCount], curY + rowH };
                HBRUSH br = CreateSolidBrush(Theme::TABLE_HEADER_BG);
                FillRect(hdc, &bg, br);
                DeleteObject(br);
            }
            for (int c = 0; c < colCount && c < (int)row.children.size(); ++c) {
                const Block& cell = row.children[c];
                int cellX = colX[c] + Theme::TABLE_PAD_X;
                int cellW = std::max(colX[c + 1] - colX[c] - Theme::TABLE_PAD_X * 2, 1);
                SelectObject(hdc, rowFont);
                RenderSpans(hdc, cell.spans, cellX, curY + Theme::TABLE_PAD_Y, cellW, 0, false, cell.align);
            }

            HPEN pen = CreatePen(PS_SOLID, 1, Theme::TABLE_BORDER);
            HPEN prevPen = (HPEN)SelectObject(hdc, pen);
            for (int c = 0; c <= colCount; ++c) {
                MoveToEx(hdc, colX[c], curY, nullptr);
                LineTo(hdc, colX[c], curY + rowH);
            }
            MoveToEx(hdc, colX[0], curY + rowH - 1, nullptr);
            LineTo(hdc, colX[colCount], curY + rowH - 1);
            SelectObject(hdc, prevPen);
            DeleteObject(pen);
        }

        curY += rowH;
    }

    if (!measure) {
        HPEN pen = CreatePen(PS_SOLID, 1, Theme::TABLE_BORDER);
        HPEN prevPen = (HPEN)SelectObject(hdc, pen);
        MoveToEx(hdc, x, y, nullptr);
        LineTo(hdc, x + w, y);
        SelectObject(hdc, prevPen);
        DeleteObject(pen);
    }

    SelectObject(hdc, prevFont);
    return curY - y;
}

// ── Vorwärtsdeklaration ────────────────────────────────────────────────────────
static int RenderBlockInternal(HDC hdc, const Block& b, int x, int y, int w, int indent, bool measure);

static int RenderChildren(HDC hdc, const std::vector<Block>& children,
                          int x, int y, int w, int indent, bool measure)
{
    int totalH = 0;
    for (const auto& child : children) {
        int h = RenderBlockInternal(hdc, child, x, y + totalH, w, indent, measure);
        totalH += h + Theme::LINE_GAP;
    }
    return totalH;
}

// ── Haupt-Render-Funktion ──────────────────────────────────────────────────────
static int RenderBlockInternal(HDC hdc, const Block& b, int x, int y, int w, int indent, bool measure)
{
    EnsureFonts(hdc);

    switch (b.kind) {

    case BlockKind::Heading: {
        HFONT hf   = GetHeadingFont(hdc, b.level);
        HFONT prev = (HFONT)SelectObject(hdc, hf);
        COLORREF hc = HeadingColor(b.level);

        int h = RenderSpans(hdc, b.spans, x, y, w, hc, measure);

        // Unterline für H1 und H2
        if (!measure && b.level <= 2) {
            HPEN pen = CreatePen(PS_SOLID, 1, hc);
            HPEN pp  = (HPEN)SelectObject(hdc, pen);
            MoveToEx(hdc, x, y + h + 2, nullptr);
            LineTo(hdc, x + w, y + h + 2);
            SelectObject(hdc, pp);
            DeleteObject(pen);
            h += 4;
        }

        SelectObject(hdc, prev);
        if (hf != g_fonts.bold) DeleteObject(hf);
        return h;
    }

    case BlockKind::Paragraph:
        return RenderSpans(hdc, b.spans, x, y, w, 0, measure);

    case BlockKind::FencedCode:
        return RenderCode(hdc, b, x, y, w, measure);

    case BlockKind::Rule:
        return RenderRule(hdc, x, y, w, measure);

    case BlockKind::Table:
        return RenderTable(hdc, b, x, y, w, measure);

    case BlockKind::Quote: {
        int innerX = x + Theme::QUOTE_BAR_W + Theme::QUOTE_INDENT;
        int innerW = w - Theme::QUOTE_BAR_W - Theme::QUOTE_INDENT;
        int h = RenderChildren(hdc, b.children, innerX, y, innerW, indent, measure);
        if (!measure) {
            HBRUSH br = CreateSolidBrush(Theme::QUOTE_BAR);
            RECT r    = { x, y, x + Theme::QUOTE_BAR_W, y + h };
            FillRect(hdc, &r, br);
            DeleteObject(br);
        }
        return h;
    }

    case BlockKind::UList:
    case BlockKind::OList:
        return RenderChildren(hdc, b.children, x, y, w, indent, measure);

    case BlockKind::Item: {
        int ix = x + Theme::LIST_INDENT;
        int iw = w - Theme::LIST_INDENT;
        int h  = RenderChildren(hdc, b.children, ix, y, iw, indent, measure);
        if (!measure) {
            // Bullet / Zahl
            SelectObject(hdc, g_fonts.regular);
            SetBkMode(hdc, TRANSPARENT);
            if (b.ordered) {
                std::wstring lbl = std::to_wstring(b.ordinal) + L".";
                SetTextColor(hdc, Theme::BULLET);
                TextOutW(hdc, x, y, lbl.c_str(), (int)lbl.size());
            } else {
                SetTextColor(hdc, Theme::BULLET);
                TextOutW(hdc, x, y, L"•", 1);
            }
        }
        return h;
    }

    case BlockKind::Blank:
    default:
        return g_fonts.lineH / 2;
    }
}

// ── Öffentliche API ────────────────────────────────────────────────────────────
int MeasureBlock(HDC hdc, const Block& b, int width, int indentPx)
{
    EnsureFonts(hdc);
    return RenderBlockInternal(hdc, b, 0, 0, width, indentPx, true);
}

int DrawBlock(HDC hdc, const Block& b, int x, int y, int width, int indentPx)
{
    EnsureFonts(hdc);
    return RenderBlockInternal(hdc, b, x, y, width, indentPx, false);
}
