/**
 * MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
 *
 * Copyright (c) 2026 LordDog
 * Open source — feel free to use, modify, and distribute.
 * Credits are appreciated but not required.
 */
#include "MdView.h"
#include "Parser.h"
#include "RtfBuilder.h"
#include "Theme.h"
#include "listplug.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <richedit.h>
#include <commctrl.h>
#include <commdlg.h>
#include <windowsx.h>
#include <shlwapi.h>
#include <shellapi.h>

extern HINSTANCE g_hInst;

static HMODULE g_hMsftedit = nullptr;
static void EnsureRichEdit()
{
    if (!g_hMsftedit) g_hMsftedit = LoadLibraryW(L"Msftedit.dll");
}

// ── Subklasse: Tasten weiterleiten + Kontextmenü ─────────────────────────────
static LRESULT CALLBACK RichEditSubclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                          UINT_PTR /*uid*/, DWORD_PTR data)
{
    auto* view = reinterpret_cast<MdView*>(data);

    if (msg == WM_KEYDOWN) {
        // Gibt es eine Link-Navigationshistorie, springt ESC zunächst zurück,
        // statt den Lister zu schließen.
        if (wp == VK_ESCAPE && view && view->GoBack())
            return 0;

        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        // ESC, Zifferntasten 1-8 (View-Modus-Wechsel) sowie Strg+F/F3/F7
        // (Lister-Suchleiste) an TC weiterleiten, statt sie im RichEdit
        // verpuffen zu lassen.
        bool forward = (wp == VK_ESCAPE) ||
                       (wp >= L'1' && wp <= L'8') ||
                       (wp == VK_F3) || (wp == VK_F7) ||
                       (ctrl && wp == L'F');
        if (forward) {
            HWND tc = GetParent(GetParent(hwnd));
            if (tc) PostMessage(tc, msg, wp, lp);
            return 0;
        }
    }
    // Maus-"Zurück"-Taste (XBUTTON1) springt in der Link-Historie zurück.
    if (msg == WM_XBUTTONUP) {
        if (GET_XBUTTON_WPARAM(wp) == XBUTTON1 && view && view->GoBack())
            return TRUE;
    }
    if (msg == WM_CONTEXTMENU) {
        HMENU hMenu = CreatePopupMenu();
        AppendMenuW(hMenu, MF_STRING, 1, L"Kopieren");

        CHARRANGE cr = {};
        SendMessage(hwnd, EM_EXGETSEL, 0, (LPARAM)&cr);
        if (cr.cpMin == cr.cpMax)
            EnableMenuItem(hMenu, 1, MF_BYCOMMAND | MF_GRAYED);

        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        if (pt.x == -1 && pt.y == -1) GetCursorPos(&pt);

        int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                 pt.x, pt.y, 0, hwnd, nullptr);
        DestroyMenu(hMenu);
        if (cmd == 1) SendMessage(hwnd, WM_COPY, 0, 0);
        return 0;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

// ── Markdown-Datei laden und parsen ──────────────────────────────────────────
static bool LoadMarkdownDoc(const std::wstring& path, Document& outDoc)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    std::string utf8 = ss.str();

    if (utf8.size() >= 3 &&
        (unsigned char)utf8[0] == 0xEF &&
        (unsigned char)utf8[1] == 0xBB &&
        (unsigned char)utf8[2] == 0xBF)
        utf8.erase(0, 3);

    outDoc = ParseMarkdown(utf8);
    return true;
}

// ── RTF-Stream-Callback ───────────────────────────────────────────────────────
struct StreamState { const char* ptr; size_t remaining; };

static DWORD CALLBACK RtfStreamCallback(DWORD_PTR cookie, LPBYTE buf, LONG cb, LONG* pcb)
{
    auto* sd = reinterpret_cast<StreamState*>(cookie);
    LONG n = (LONG)std::min(sd->remaining, (size_t)cb);
    if (n > 0) { memcpy(buf, sd->ptr, n); sd->ptr += n; sd->remaining -= n; }
    *pcb = n;
    return 0;
}

// ── Klasse registrieren ───────────────────────────────────────────────────────
bool MdView::RegisterClass(HINSTANCE hInst)
{
    WNDCLASSEXW wc  = {};
    wc.cbSize       = sizeof(wc);
    wc.lpfnWndProc  = WndProc;
    wc.hInstance    = hInst;
    wc.hbrBackground= CreateSolidBrush(Theme::BG);
    wc.lpszClassName= CLASS_NAME;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return false;
    return true;
}

// ── Konstruktor / Destruktor ──────────────────────────────────────────────────
MdView::MdView(HWND parent)
{
    EnsureRichEdit();

    RECT rc;
    GetClientRect(parent, &rc);

    m_hwnd = CreateWindowExW(0, CLASS_NAME, nullptr,
        WS_CHILD | WS_VISIBLE,
        0, 0, rc.right, rc.bottom, parent, nullptr, g_hInst, this);
    if (!m_hwnd) return;

    m_richEdit = CreateWindowExW(0, L"RichEdit50W", nullptr,
        WS_CHILD | WS_VISIBLE | WS_VSCROLL |
        ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_NOHIDESEL,
        0, 0, rc.right, rc.bottom, m_hwnd, nullptr, g_hInst, nullptr);
    if (!m_richEdit) return;

    SendMessage(m_richEdit, EM_SETBKGNDCOLOR, 0, (LPARAM)Theme::BG);
    SendMessage(m_richEdit, EM_AUTOURLDETECT, FALSE, 0);
    SetWindowLongW(m_richEdit, GWL_EXSTYLE,
        GetWindowLongW(m_richEdit, GWL_EXSTYLE) & ~WS_EX_CLIENTEDGE);
    SendMessage(m_richEdit, EM_SETMARGINS,
        EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(24, 24));

    SetWindowSubclass(m_richEdit, RichEditSubclass, 1, reinterpret_cast<DWORD_PTR>(this));
    SendMessage(m_richEdit, EM_SETEVENTMASK, 0, ENM_LINK);
}

MdView::~MdView()
{
    if (m_richEdit) RemoveWindowSubclass(m_richEdit, RichEditSubclass, 1);
    if (m_hwnd)     DestroyWindow(m_hwnd);
}

// ── Breite in Twips ───────────────────────────────────────────────────────────
int MdView::CellWidthTwips() const
{
    if (!m_richEdit) return 9000;
    RECT rc;
    GetClientRect(m_richEdit, &rc);
    int textPx = (rc.right - rc.left) - 48;
    if (textPx < 100) textPx = 100;
    UINT dpi = GetDpiForWindow(m_richEdit);
    if (dpi == 0) dpi = 96;
    return MulDiv(textPx, 1440, (int)dpi);
}

// ── RTF streamen ──────────────────────────────────────────────────────────────
void MdView::StreamRtf(const std::string& rtf)
{
    StreamState sd { rtf.data(), rtf.size() };
    EDITSTREAM es  { (DWORD_PTR)&sd, 0, RtfStreamCallback };
    SendMessage(m_richEdit, EM_STREAMIN, SF_RTF, (LPARAM)&es);
    SendMessage(m_richEdit, EM_SETSEL, 0, 0);
    SendMessage(m_richEdit, EM_SCROLLCARET, 0, 0);
}

// ── Rendern ───────────────────────────────────────────────────────────────────
void MdView::Render()
{
    if (!m_richEdit || m_doc.empty()) return;

    POINT scroll = {};
    SendMessage(m_richEdit, EM_GETSCROLLPOS, 0, (LPARAM)&scroll);

    std::string rtf = BuildRtf(m_doc, CellWidthTwips());
    StreamRtf(rtf);

    SendMessage(m_richEdit, EM_SETSCROLLPOS, 0, (LPARAM)&scroll);
}

// ── Datei laden ───────────────────────────────────────────────────────────────
void MdView::LoadFile(const std::wstring& path)
{
    // Öffentlicher Einstiegspunkt (TC lädt eine neue Datei) — Link-Historie verwerfen.
    m_backStack.clear();

    if (!m_richEdit) return;
    if (!LoadMarkdownDoc(path, m_doc)) return;

    m_currentPath = path;
    m_lastWidth = 0;
    Render();
}

// ── Ziel eines Markdown-Links zu einem absoluten Pfad auflösen ────────────────
std::wstring MdView::ResolveLinkPath(const std::wstring& target) const
{
    if (target.empty() || m_currentPath.empty()) return {};
    // Externe URLs / Anker / mailto nicht als Datei behandeln.
    if (target.find(L"://") != std::wstring::npos) return {};
    if (target.front() == L'#') return {};
    if (_wcsnicmp(target.c_str(), L"mailto:", 7) == 0) return {};

    // Anker-Anteil (nach '#') für die Dateiauflösung abschneiden.
    std::wstring rel = target;
    size_t hash = rel.find(L'#');
    if (hash != std::wstring::npos) rel.erase(hash);
    if (rel.empty()) return {};

    wchar_t dir[MAX_PATH];
    wcsncpy_s(dir, m_currentPath.c_str(), _TRUNCATE);
    PathRemoveFileSpecW(dir);

    wchar_t combined[MAX_PATH];
    if (!PathCombineW(combined, dir, rel.c_str())) return {};

    DWORD attr = GetFileAttributesW(combined);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY))
        return {};
    return combined;
}

// ── Klick auf einen Hyperlink im RichEdit ─────────────────────────────────────
void MdView::HandleLinkClick(const CHARRANGE& chrg)
{
    if (!m_richEdit) return;

    CHARRANGE prevSel = {};
    SendMessage(m_richEdit, EM_EXGETSEL, 0, (LPARAM)&prevSel);

    CHARRANGE sel = chrg;
    SendMessage(m_richEdit, EM_EXSETSEL, 0, (LPARAM)&sel);

    std::string rtfOut;
    EDITSTREAM es = {};
    es.dwCookie = (DWORD_PTR)&rtfOut;
    es.pfnCallback = [](DWORD_PTR cookie, LPBYTE buf, LONG cb, LONG* pcb) -> DWORD {
        auto* s = reinterpret_cast<std::string*>(cookie);
        s->append(reinterpret_cast<char*>(buf), cb);
        *pcb = cb;
        return 0;
    };
    SendMessage(m_richEdit, EM_STREAMOUT, SF_RTF | SFF_SELECTION, (LPARAM)&es);

    SendMessage(m_richEdit, EM_EXSETSEL, 0, (LPARAM)&prevSel);

    size_t p = rtfOut.find("HYPERLINK");
    if (p == std::string::npos) return;
    p = rtfOut.find('"', p);
    if (p == std::string::npos) return;
    ++p;

    std::wstring target;
    while (p < rtfOut.size() && rtfOut[p] != '"') {
        if (rtfOut[p] == '\\' && p + 1 < rtfOut.size()) {
            char c = rtfOut[p + 1];
            if (c == '\\' || c == '{' || c == '}') {
                target.push_back((wchar_t)(unsigned char)c);
                p += 2;
                continue;
            }
            if (c == 'u') {
                size_t q = p + 2;
                bool neg = false;
                if (q < rtfOut.size() && rtfOut[q] == '-') { neg = true; ++q; }
                int val = 0;
                size_t digitsStart = q;
                while (q < rtfOut.size() && isdigit((unsigned char)rtfOut[q])) { val = val * 10 + (rtfOut[q] - '0'); ++q; }
                if (q > digitsStart) {
                    if (neg) val = -val;
                    target.push_back((wchar_t)(short)val);
                    if (q < rtfOut.size() && rtfOut[q] == ' ') ++q;
                    // Fallback-Zeichen (durch \uc1 genau eins) überspringen.
                    if (q < rtfOut.size()) ++q;
                    p = q;
                    continue;
                }
            }
            if (c == '\'' && p + 3 < rtfOut.size() &&
                isxdigit((unsigned char)rtfOut[p + 2]) && isxdigit((unsigned char)rtfOut[p + 3])) {
                // \'hh — Byte im aktuellen ANSI-Codepage (Standard: Windows-1252)
                char hex[3] = { rtfOut[p + 2], rtfOut[p + 3], '\0' };
                unsigned char byte = (unsigned char)strtol(hex, nullptr, 16);
                wchar_t wc = 0;
                MultiByteToWideChar(1252, 0, (char*)&byte, 1, &wc, 1);
                target.push_back(wc);
                p += 4;
                continue;
            }
        }
        target.push_back((wchar_t)(unsigned char)rtfOut[p]);
        ++p;
    }
    if (target.empty()) return;

    if (target.find(L"://") != std::wstring::npos ||
        _wcsnicmp(target.c_str(), L"mailto:", 7) == 0) {
        ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return;
    }

    std::wstring resolved = ResolveLinkPath(target);
    if (resolved.empty()) return;

    Document newDoc;
    if (!LoadMarkdownDoc(resolved, newDoc)) return;

    NavEntry cur;
    cur.path = m_currentPath;
    SendMessage(m_richEdit, EM_GETSCROLLPOS, 0, (LPARAM)&cur.scroll);
    m_backStack.push_back(std::move(cur));

    m_doc = std::move(newDoc);
    m_currentPath = resolved;
    m_lastWidth = 0;
    Render();
}

// ── Zurück zur vorherigen Datei (ESC / Maus-Zurück-Taste) ─────────────────────
bool MdView::GoBack()
{
    if (m_backStack.empty() || !m_richEdit) return false;

    NavEntry prev = std::move(m_backStack.back());
    m_backStack.pop_back();

    Document newDoc;
    if (!LoadMarkdownDoc(prev.path, newDoc)) return false;

    m_doc = std::move(newDoc);
    m_currentPath = prev.path;
    m_lastWidth = 0;
    Render();

    SendMessage(m_richEdit, EM_SETSCROLLPOS, 0, (LPARAM)&prev.scroll);
    return true;
}

// ── Suche (von TCs Lister-Suchleiste via ListSearchText[W] aufgerufen) ──────────
bool MdView::SearchText(const std::wstring& text, int searchParameter)
{
    if (!m_richEdit || text.empty()) return false;

    bool backwards = (searchParameter & lcs_backwards) != 0;

    DWORD findFlags = 0;
    if (searchParameter & lcs_matchcase)  findFlags |= FR_MATCHCASE;
    if (searchParameter & lcs_wholewords) findFlags |= FR_WHOLEWORD;
    if (!backwards) findFlags |= FR_DOWN;

    GETTEXTLENGTHEX gtl = { GTL_NUMCHARS, CP_ACP };
    LONG textLen = (LONG)SendMessage(m_richEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);

    FINDTEXTEXW ft = {};
    ft.lpstrText = text.c_str();

    if (searchParameter & lcs_findfirst) {
        ft.chrg.cpMin = backwards ? textLen : 0;
        ft.chrg.cpMax = backwards ? 0 : textLen;
    } else {
        CHARRANGE cur = {};
        SendMessage(m_richEdit, EM_EXGETSEL, 0, (LPARAM)&cur);
        if (backwards) {
            ft.chrg.cpMin = cur.cpMin;
            ft.chrg.cpMax = 0;
        } else {
            ft.chrg.cpMin = cur.cpMax;
            ft.chrg.cpMax = textLen;
        }
    }

    LRESULT pos = SendMessage(m_richEdit, EM_FINDTEXTEXW, findFlags, (LPARAM)&ft);
    if (pos < 0) return false;

    SendMessage(m_richEdit, EM_EXSETSEL, 0, (LPARAM)&ft.chrgText);
    SendMessage(m_richEdit, EM_SCROLLCARET, 0, 0);
    return true;
}

// ── Fenster-Proc ──────────────────────────────────────────────────────────────
LRESULT CALLBACK MdView::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    MdView* self = nullptr;
    if (msg == WM_CREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<MdView*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<MdView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(hwnd, msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT MdView::HandleMessage(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {

    case WM_SIZE: {
        int w = (int)LOWORD(lp), h = (int)HIWORD(lp);
        if (m_richEdit)
            SetWindowPos(m_richEdit, nullptr, 0, 0, w, h, SWP_NOZORDER | SWP_NOACTIVATE);

        if (!m_doc.empty() && std::abs(w - m_lastWidth) > 5) {
            m_lastWidth = w;
            Render();
        }
        return 0;
    }

    case WM_SETFOCUS:
        if (m_richEdit) SetFocus(m_richEdit);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_NOTIFY: {
        auto* nm = reinterpret_cast<NMHDR*>(lp);
        if (nm->code == EN_LINK) {
            auto* el = reinterpret_cast<ENLINK*>(lp);
            if (el->msg == WM_LBUTTONUP) {
                HandleLinkClick(el->chrg);
                return TRUE;
            }
            if (el->msg == WM_SETCURSOR) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
        }
        break;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
