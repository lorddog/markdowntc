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

extern HINSTANCE g_hInst;

static HMODULE g_hMsftedit = nullptr;
static void EnsureRichEdit()
{
    if (!g_hMsftedit) g_hMsftedit = LoadLibraryW(L"Msftedit.dll");
}

// ── Subklasse: Tasten weiterleiten + Kontextmenü ─────────────────────────────
static LRESULT CALLBACK RichEditSubclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                          UINT_PTR /*uid*/, DWORD_PTR /*data*/)
{
    if (msg == WM_KEYDOWN) {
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

    SetWindowSubclass(m_richEdit, RichEditSubclass, 1, 0);
    SendMessage(m_richEdit, EM_SETEVENTMASK, 0, ENM_NONE);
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
    if (!m_richEdit) return;
    std::ifstream f(path, std::ios::binary);
    if (!f) return;
    std::ostringstream ss;
    ss << f.rdbuf();
    std::string utf8 = ss.str();

    if (utf8.size() >= 3 &&
        (unsigned char)utf8[0] == 0xEF &&
        (unsigned char)utf8[1] == 0xBB &&
        (unsigned char)utf8[2] == 0xBF)
        utf8.erase(0, 3);

    m_doc = ParseMarkdown(utf8);
    m_lastWidth = 0;
    Render();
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
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
