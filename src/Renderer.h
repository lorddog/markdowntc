/**
 * MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
 *
 * Copyright (c) 2026 LordDog
 * Open source — feel free to use, modify, and distribute.
 * Credits are appreciated but not required.
 */
#pragma once
#include "Document.h"
#include <windows.h>

// Gibt für einen Block die Pixelhöhe bei gegebener Breite zurück.
int MeasureBlock(HDC hdc, const Block& b, int width, int indentPx);

// Zeichnet einen Block. Gibt die tatsächlich gezeichnete Höhe zurück.
int DrawBlock(HDC hdc, const Block& b, int x, int y, int width, int indentPx);
