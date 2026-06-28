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

enum class TokKind { Default, Keyword, String, Number, Comment };

struct SynToken {
    std::wstring text;
    TokKind      kind = TokKind::Default;
};

// Tokenisiert 'code' für die angegebene Sprache (z.B. L"python", L"cpp").
// Zeilenumbrüche erscheinen als eigene Tokens {L"\n", Default}.
std::vector<SynToken> Tokenize(const std::wstring& code, const std::wstring& lang);
