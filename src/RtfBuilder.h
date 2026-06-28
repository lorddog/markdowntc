/**
 * MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
 *
 * Copyright (c) 2026 LordDog
 * Open source — feel free to use, modify, and distribute.
 * Credits are appreciated but not required.
 */
#pragma once
#include "Document.h"
#include <string>

// Konvertiert ein Document in einen RTF-String für RichEdit50W.
// cellWidthTwips: Breite der Code-Block-Tabellenzellen (Fenstergröße dynamisch übergeben).
std::string BuildRtf(const Document& doc, int cellWidthTwips = 9000);
