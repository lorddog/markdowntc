/**
 * MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
 *
 * Copyright (c) 2026 LordDog
 * Open source — feel free to use, modify, and distribute.
 * Credits are appreciated but not required.
 */
#include "SyntaxHighlighter.h"
#include <unordered_set>
#include <algorithm>
#include <cwctype>

// ── Keyword-Tabellen ──────────────────────────────────────────────────────────

static const std::unordered_set<std::wstring> KW_C {
    L"if",L"else",L"for",L"while",L"do",L"switch",L"case",L"break",
    L"continue",L"return",L"goto",L"default",L"typedef",L"struct",
    L"union",L"enum",L"static",L"extern",L"const",L"volatile",L"inline",
    L"sizeof",L"auto",L"register",L"void",L"int",L"char",L"short",
    L"long",L"float",L"double",L"unsigned",L"signed",L"bool",
    L"class",L"namespace",L"template",L"virtual",L"override",L"final",
    L"explicit",L"friend",L"mutable",L"constexpr",L"noexcept",L"nullptr",
    L"this",L"new",L"delete",L"operator",L"using",L"public",L"private",
    L"protected",L"throw",L"try",L"catch",L"true",L"false",L"typename",
    L"decltype",L"alignas",L"alignof",L"static_assert",L"thread_local",
    L"and",L"or",L"not",L"xor",L"bitand",L"bitor",L"compl",
    L"and_eq",L"or_eq",L"not_eq",L"xor_eq",
};

static const std::unordered_set<std::wstring> KW_JAVA {
    L"abstract",L"assert",L"boolean",L"break",L"byte",L"case",L"catch",
    L"char",L"class",L"const",L"continue",L"default",L"do",L"double",
    L"else",L"enum",L"extends",L"final",L"finally",L"float",L"for",
    L"if",L"implements",L"import",L"instanceof",L"int",L"interface",
    L"long",L"native",L"new",L"package",L"private",L"protected",L"public",
    L"return",L"short",L"static",L"strictfp",L"super",L"switch",
    L"synchronized",L"this",L"throw",L"throws",L"transient",L"try",
    L"void",L"volatile",L"while",L"true",L"false",L"null",L"var",
    L"sealed",L"permits",L"record",L"yield",
};

static const std::unordered_set<std::wstring> KW_JS {
    L"if",L"else",L"for",L"while",L"do",L"switch",L"case",L"break",
    L"continue",L"return",L"try",L"catch",L"finally",L"throw",
    L"var",L"let",L"const",L"function",L"class",L"extends",
    L"import",L"export",L"default",L"async",L"await",L"yield",
    L"new",L"delete",L"typeof",L"instanceof",L"in",L"of",L"void",
    L"true",L"false",L"null",L"undefined",L"this",L"super",L"static",
    L"get",L"set",L"from",L"as",
    // TypeScript
    L"interface",L"type",L"enum",L"abstract",L"readonly",L"implements",
    L"declare",L"namespace",L"module",L"keyof",L"infer",L"never",
    L"any",L"unknown",L"string",L"number",L"boolean",L"object",L"symbol",
};

static const std::unordered_set<std::wstring> KW_PYTHON {
    L"if",L"elif",L"else",L"for",L"while",L"break",L"continue",L"return",
    L"pass",L"yield",L"with",L"as",L"in",L"not",L"and",L"or",L"is",
    L"lambda",L"raise",L"try",L"except",L"finally",L"import",L"from",
    L"del",L"assert",L"global",L"nonlocal",L"async",L"await",
    L"class",L"def",L"None",L"True",L"False",
};

static const std::unordered_set<std::wstring> KW_RUST {
    L"fn",L"let",L"mut",L"const",L"static",L"struct",L"enum",L"impl",
    L"trait",L"use",L"mod",L"pub",L"crate",L"super",L"self",L"Self",
    L"where",L"type",L"async",L"await",L"move",L"ref",L"dyn",L"unsafe",
    L"if",L"else",L"match",L"loop",L"while",L"for",L"in",L"return",
    L"break",L"continue",L"extern",L"true",L"false",L"as",L"use",
};

static const std::unordered_set<std::wstring> KW_GO {
    L"func",L"var",L"const",L"type",L"struct",L"interface",L"map",L"chan",
    L"package",L"import",L"return",L"if",L"else",L"for",L"range",
    L"break",L"continue",L"goto",L"select",L"case",L"default",L"defer",
    L"go",L"switch",L"fallthrough",L"true",L"false",L"nil",L"iota",
};

static const std::unordered_set<std::wstring> KW_SQL {
    L"SELECT",L"FROM",L"WHERE",L"JOIN",L"INNER",L"OUTER",L"LEFT",L"RIGHT",
    L"FULL",L"CROSS",L"ON",L"INSERT",L"INTO",L"VALUES",L"UPDATE",L"SET",
    L"DELETE",L"CREATE",L"DROP",L"ALTER",L"TABLE",L"INDEX",L"VIEW",
    L"DATABASE",L"SCHEMA",L"PRIMARY",L"KEY",L"FOREIGN",L"REFERENCES",
    L"CONSTRAINT",L"UNIQUE",L"NOT",L"NULL",L"DEFAULT",L"AS",L"AND",L"OR",
    L"IN",L"LIKE",L"BETWEEN",L"IS",L"EXISTS",L"HAVING",L"GROUP",L"BY",
    L"ORDER",L"ASC",L"DESC",L"LIMIT",L"OFFSET",L"UNION",L"ALL",
    L"DISTINCT",L"COUNT",L"SUM",L"AVG",L"MIN",L"MAX",L"CASE",L"WHEN",
    L"THEN",L"ELSE",L"END",L"WITH",L"BEGIN",L"COMMIT",L"ROLLBACK",
    L"TRANSACTION",L"TRUNCATE",L"PROCEDURE",L"FUNCTION",L"TRIGGER",
    L"RETURNS",L"RETURN",L"DECLARE",L"IF",L"WHILE",L"DO",
};

// ── Sprachkonfiguration ───────────────────────────────────────────────────────

struct LangCfg {
    const std::unordered_set<std::wstring>* kw = nullptr;
    bool lineSlash  = false;  // // Zeilenkommentar
    bool lineHash   = false;  // # Zeilenkommentar
    bool lineDash   = false;  // -- Zeilenkommentar
    bool blockC     = false;  // /* */ Blockkommentar
    bool sqStr      = true;   // '...' String
    bool btStr      = false;  // `...` String (Template-Literal)
    bool tripleStr  = false;  // """ / ''' (Python)
    bool sqlMode    = false;  // Keywords großgeschrieben vergleichen
};

static LangCfg DetectLang(std::wstring lang)
{
    std::transform(lang.begin(), lang.end(), lang.begin(), ::towlower);
    LangCfg c;

    if (lang==L"c"||lang==L"cpp"||lang==L"c++"||lang==L"cxx"||
        lang==L"h"||lang==L"hpp"||lang==L"cc") {
        c.kw=&KW_C; c.lineSlash=c.blockC=true;
    } else if (lang==L"java"||lang==L"kotlin"||lang==L"kt") {
        c.kw=&KW_JAVA; c.lineSlash=c.blockC=true;
    } else if (lang==L"cs"||lang==L"csharp"||lang==L"c#") {
        c.kw=&KW_JAVA; c.lineSlash=c.blockC=true;
    } else if (lang==L"js"||lang==L"javascript"||lang==L"mjs"||lang==L"cjs"||
               lang==L"jsx") {
        c.kw=&KW_JS; c.lineSlash=c.blockC=true; c.btStr=true;
    } else if (lang==L"ts"||lang==L"typescript"||lang==L"tsx") {
        c.kw=&KW_JS; c.lineSlash=c.blockC=true; c.btStr=true;
    } else if (lang==L"python"||lang==L"py"||lang==L"python3") {
        c.kw=&KW_PYTHON; c.lineHash=true; c.tripleStr=true;
    } else if (lang==L"rust"||lang==L"rs") {
        c.kw=&KW_RUST; c.lineSlash=c.blockC=true;
    } else if (lang==L"go"||lang==L"golang") {
        c.kw=&KW_GO; c.lineSlash=c.blockC=true;
    } else if (lang==L"sql"||lang==L"mysql"||lang==L"postgresql"||
               lang==L"sqlite"||lang==L"tsql"||lang==L"plsql") {
        c.kw=&KW_SQL; c.lineDash=c.blockC=true; c.sqlMode=true;
    } else if (lang==L"sh"||lang==L"bash"||lang==L"zsh"||lang==L"shell"||
               lang==L"fish"||lang==L"ps1"||lang==L"powershell") {
        c.lineHash=true;
    } else {
        // Unbekannte Sprache: C-ähnliche Syntax als Fallback
        c.lineSlash=c.blockC=true;
    }
    return c;
}

// ── Tokenizer ─────────────────────────────────────────────────────────────────

std::vector<SynToken> Tokenize(const std::wstring& code, const std::wstring& lang)
{
    LangCfg cfg = DetectLang(lang);
    std::vector<SynToken> out;
    out.reserve(code.size() / 4);

    size_t i = 0;
    const size_t n = code.size();

    auto peek = [&](size_t off = 1) -> wchar_t {
        return (i + off < n) ? code[i + off] : L'\0';
    };

    auto push = [&](std::wstring t, TokKind k) {
        if (!t.empty()) out.push_back({std::move(t), k});
    };

    while (i < n) {
        wchar_t c = code[i];

        // Zeilenumbruch
        if (c == L'\n') { push(L"\n", TokKind::Default); ++i; continue; }
        if (c == L'\r') { ++i; continue; }

        // Zeilenkommentar //
        if (cfg.lineSlash && c==L'/' && peek()==L'/') {
            std::wstring t;
            while (i<n && code[i]!=L'\n') t+=code[i++];
            push(std::move(t), TokKind::Comment); continue;
        }

        // Blockkommentar /* */
        if (cfg.blockC && c==L'/' && peek()==L'*') {
            std::wstring t;
            t+=code[i++]; t+=code[i++];
            while (i<n) {
                if (code[i]==L'*' && peek()==L'/') { t+=code[i++]; t+=code[i++]; break; }
                t+=code[i++];
            }
            push(std::move(t), TokKind::Comment); continue;
        }

        // Zeilenkommentar #
        if (cfg.lineHash && c==L'#') {
            std::wstring t;
            while (i<n && code[i]!=L'\n') t+=code[i++];
            push(std::move(t), TokKind::Comment); continue;
        }

        // Zeilenkommentar --
        if (cfg.lineDash && c==L'-' && peek()==L'-') {
            std::wstring t;
            while (i<n && code[i]!=L'\n') t+=code[i++];
            push(std::move(t), TokKind::Comment); continue;
        }

        // Triple-String """ oder ''' (Python)
        if (cfg.tripleStr && (c==L'"'||c==L'\'') && peek()==c && peek(2)==c) {
            wchar_t q=c; std::wstring t;
            t+=code[i++]; t+=code[i++]; t+=code[i++];
            while (i<n) {
                if (code[i]==q && peek()==q && peek(2)==q) {
                    t+=code[i++]; t+=code[i++]; t+=code[i++]; break;
                }
                if (code[i]==L'\\' && i+1<n) { t+=code[i++]; }
                t+=code[i++];
            }
            push(std::move(t), TokKind::String); continue;
        }

        // String " oder ' oder `
        if (c==L'"' || (cfg.sqStr&&c==L'\'') || (cfg.btStr&&c==L'`')) {
            wchar_t q=c; std::wstring t;
            t+=code[i++];
            while (i<n && code[i]!=q && code[i]!=L'\n') {
                if (code[i]==L'\\' && i+1<n) { t+=code[i++]; }
                if (i<n && code[i]!=L'\n') t+=code[i++];
            }
            if (i<n && code[i]==q) t+=code[i++];
            push(std::move(t), TokKind::String); continue;
        }

        // Zahlen: 0x..., Dezimal/Float
        if (iswdigit(c) || (c==L'.' && iswdigit(peek()))) {
            std::wstring t;
            if (c==L'0' && (peek()==L'x'||peek()==L'X')) {
                t+=code[i++]; t+=code[i++];
                while (i<n && iswxdigit(code[i])) t+=code[i++];
            } else {
                while (i<n && (iswdigit(code[i]) || code[i]==L'.' ||
                       code[i]==L'e' || code[i]==L'E' ||
                       ((code[i]==L'+'||code[i]==L'-') && i>0 &&
                        (code[i-1]==L'e'||code[i-1]==L'E')))) t+=code[i++];
                while (i<n && (code[i]==L'u'||code[i]==L'U'||
                               code[i]==L'l'||code[i]==L'L'||
                               code[i]==L'f'||code[i]==L'F')) t+=code[i++];
            }
            push(std::move(t), TokKind::Number); continue;
        }

        // Bezeichner / Schlüsselwort
        if (iswalpha(c) || c==L'_') {
            std::wstring t;
            while (i<n && (iswalnum(code[i])||code[i]==L'_')) t+=code[i++];

            TokKind kind = TokKind::Default;
            if (cfg.kw) {
                if (cfg.sqlMode) {
                    std::wstring up=t;
                    std::transform(up.begin(),up.end(),up.begin(),::towupper);
                    if (cfg.kw->count(up)) kind = TokKind::Keyword;
                } else {
                    if (cfg.kw->count(t)) kind = TokKind::Keyword;
                }
            }
            push(std::move(t), kind); continue;
        }

        // Alles andere: Operatoren, Satzzeichen – bis zum nächsten Token-Anfang
        {
            std::wstring t;
            while (i<n) {
                wchar_t ch=code[i];
                if (ch==L'\n'||ch==L'\r') break;
                if (cfg.lineSlash  && ch==L'/' && (peek()==L'/'||peek()==L'*')) break;
                if (cfg.lineHash   && ch==L'#') break;
                if (cfg.lineDash   && ch==L'-' && peek()==L'-') break;
                if (ch==L'"'||(cfg.sqStr&&ch==L'\'')||(cfg.btStr&&ch==L'`')) break;
                if (iswdigit(ch)||(ch==L'.'&&iswdigit(peek()))) break;
                if (iswalpha(ch)||ch==L'_') break;
                t+=code[i++];
            }
            push(std::move(t), TokKind::Default);
        }
    }
    return out;
}
