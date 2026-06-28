/**
 * MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
 *
 * Copyright (c) 2026 LordDog
 * Open source — feel free to use, modify, and distribute.
 * Credits are appreciated but not required.
 */
#pragma once
#include <string>
#include <vector>
#include <windows.h>

// ── Inline-Span ──────────────────────────────────────────────────────────────
struct Span {
    std::wstring text;
    bool bold        = false;
    bool italic      = false;
    bool code        = false; // Inline-Code
    bool link        = false;
    COLORREF color   = 0;    // 0 = Theme-Default verwenden
};

// ── Block-Typen ──────────────────────────────────────────────────────────────
enum class BlockKind {
    Paragraph,
    Heading,    // level 1–6
    FencedCode, // code block
    Quote,      // blockquote (children)
    UList,      // unordered list (children = Items)
    OList,      // ordered list  (children = Items)
    Item,       // list item (children = sub-blocks)
    Rule,       // horizontal rule
    Blank,      // Leerzeile
};

struct Block {
    BlockKind kind      = BlockKind::Blank;
    int       level     = 0;           // Heading-Level
    bool      ordered   = false;       // OList
    int       ordinal   = 0;           // Item-Nummer in OList
    int       listDepth = 0;
    std::wstring language;             // FencedCode
    std::wstring codeText;             // FencedCode: vollständiger Text (UTF-16)
    std::vector<Span>  spans;          // Inline-Inhalt für Text-Blöcke
    std::vector<Block> children;       // Nested blocks (Quote, List, Items)
};

using Document = std::vector<Block>;
