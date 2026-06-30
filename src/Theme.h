/**
 * MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
 *
 * Copyright (c) 2026 LordDog
 * Open source — feel free to use, modify, and distribute.
 * Credits are appreciated but not required.
 */
#pragma once
#include <windows.h>

// Catppuccin Mocha – Dark-Theme
namespace Theme {
    // Hintergrund & Text
    constexpr COLORREF BG          = RGB(0x1e, 0x1e, 0x2e); // base
    constexpr COLORREF FG          = RGB(0xcd, 0xd6, 0xf4); // text
    constexpr COLORREF SUBTLE      = RGB(0x6c, 0x70, 0x86); // overlay0

    // Headings
    constexpr COLORREF H1          = RGB(0xf3, 0x8b, 0xa8); // red
    constexpr COLORREF H2          = RGB(0xcb, 0xa6, 0xf7); // mauve
    constexpr COLORREF H3          = RGB(0x89, 0xb4, 0xfa); // blue
    constexpr COLORREF H4          = RGB(0xa6, 0xe3, 0xa1); // green
    constexpr COLORREF H5          = RGB(0xf9, 0xe2, 0xaf); // yellow
    constexpr COLORREF H6          = RGB(0xfa, 0xb3, 0x87); // peach

    // Code
    constexpr COLORREF CODE_BG     = RGB(0x31, 0x32, 0x44); // surface0
    constexpr COLORREF CODE_BORDER = RGB(0x45, 0x47, 0x5a); // surface1
    constexpr COLORREF CODE_FG     = RGB(0xcd, 0xd6, 0xf4); // text
    constexpr COLORREF INLINE_CODE = RGB(0xf3, 0x8b, 0xa8); // red

    // Sonstige Elemente
    constexpr COLORREF LINK        = RGB(0x89, 0xdc, 0xeb); // sky
    constexpr COLORREF QUOTE_BAR   = RGB(0x45, 0x47, 0x5a); // surface1
    constexpr COLORREF QUOTE_FG    = RGB(0x93, 0x99, 0xb2); // overlay2
    constexpr COLORREF RULE        = RGB(0x45, 0x47, 0x5a); // surface1
    constexpr COLORREF BULLET      = RGB(0xcb, 0xa6, 0xf7); // mauve

    // Layout
    constexpr int MARGIN_X        = 32;  // px links/rechts
    constexpr int MARGIN_TOP      = 20;  // px oben
    constexpr int LINE_GAP        = 6;   // px zwischen Blöcken
    constexpr int CODE_PAD_X      = 12;
    constexpr int CODE_PAD_Y      = 8;
    constexpr int QUOTE_BAR_W     = 3;
    constexpr int QUOTE_INDENT    = 16;
    constexpr int LIST_INDENT     = 20;
    constexpr int TABLE_PAD_X     = 8;
    constexpr int TABLE_PAD_Y     = 4;
    constexpr COLORREF TABLE_BORDER    = RGB(0x45, 0x47, 0x5a); // surface1
    constexpr COLORREF TABLE_HEADER_BG = RGB(0x31, 0x32, 0x44); // surface0
}
