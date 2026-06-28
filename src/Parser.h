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

// Parst UTF-8-Markdown-Text und gibt ein Document zurück.
Document ParseMarkdown(const std::string& utf8);
