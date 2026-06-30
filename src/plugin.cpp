/**
 * MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
 *
 * Copyright (c) 2026 LordDog
 * Open source — feel free to use, modify, and distribute.
 * Credits are appreciated but not required.
 */
#include <windows.h>
#include <unordered_map>
#include <mutex>
#include "listplug.h"
#include "MdView.h"

HINSTANCE g_hInst = nullptr;

static std::unordered_map<HWND, MdView*> g_views;
static std::mutex                         g_mutex;

static MdView* GetView(HWND hwnd)
{
    std::lock_guard<std::mutex> lk(g_mutex);
    auto it = g_views.find(hwnd);
    return it != g_views.end() ? it->second : nullptr;
}

BOOL APIENTRY DllMain(HMODULE hMod, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        g_hInst = hMod;
        DisableThreadLibraryCalls(hMod);
        MdView::RegisterClass(hMod);
    }
    return TRUE;
}

// ── WLX Exports ───────────────────────────────────────────────────────────────
HWND __stdcall ListLoad(HWND ParentWin, char* FileToLoad, int ShowFlags)
{
    if (!ParentWin || !FileToLoad) return nullptr;
    int n = MultiByteToWideChar(CP_ACP, 0, FileToLoad, -1, nullptr, 0);
    if (n <= 0) return nullptr;
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, FileToLoad, -1, w.data(), n);
    return ListLoadW(ParentWin, w.data(), ShowFlags);
}

HWND __stdcall ListLoadW(HWND ParentWin, WCHAR* FileToLoad, int /*ShowFlags*/)
{
    if (!ParentWin || !FileToLoad || FileToLoad[0] == L'\0') return nullptr;

    auto* view = new(std::nothrow) MdView(ParentWin);
    if (!view) return nullptr;

    HWND hwnd = view->Hwnd();
    if (!hwnd) { delete view; return nullptr; }

    view->LoadFile(std::wstring(FileToLoad));

    {
        std::lock_guard<std::mutex> lk(g_mutex);
        g_views[hwnd] = view;
    }
    return hwnd;
}

void __stdcall ListCloseWindow(HWND ListWin)
{
    MdView* view = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_mutex);
        auto it = g_views.find(ListWin);
        if (it != g_views.end()) { view = it->second; g_views.erase(it); }
    }
    delete view;
}

void __stdcall ListGetDetectString(char* DetectString, int maxlen)
{
    strncpy_s(DetectString, maxlen,
        "EXT=\"MD\" | EXT=\"MARKDOWN\" | EXT=\"MDX\" | EXT=\"MDN\"", _TRUNCATE);
}

int __stdcall ListLoadNext(HWND ParentWin, HWND ListWin, char* FileToLoad, int ShowFlags)
{
    if (!FileToLoad) return LISTPLUGIN_ERROR;
    int n = MultiByteToWideChar(CP_ACP, 0, FileToLoad, -1, nullptr, 0);
    if (n <= 0) return LISTPLUGIN_ERROR;
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, FileToLoad, -1, w.data(), n);
    return ListLoadNextW(ParentWin, ListWin, w.data(), ShowFlags);
}

int __stdcall ListLoadNextW(HWND /*ParentWin*/, HWND ListWin, WCHAR* FileToLoad, int /*ShowFlags*/)
{
    if (!FileToLoad || FileToLoad[0] == L'\0') return LISTPLUGIN_ERROR;
    MdView* view = GetView(ListWin);
    if (!view) return LISTPLUGIN_ERROR;
    view->LoadFile(std::wstring(FileToLoad));
    return LISTPLUGIN_OK;
}

int __stdcall ListSearchText(HWND ListWin, char* SearchString, int SearchParameter)
{
    if (!SearchString || SearchString[0] == '\0') return LISTPLUGIN_ERROR;
    int n = MultiByteToWideChar(CP_ACP, 0, SearchString, -1, nullptr, 0);
    if (n <= 0) return LISTPLUGIN_ERROR;
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, SearchString, -1, w.data(), n);
    if (!w.empty() && w.back() == L'\0') w.pop_back();
    return ListSearchTextW(ListWin, w.data(), SearchParameter);
}

int __stdcall ListSearchTextW(HWND ListWin, WCHAR* SearchString, int SearchParameter)
{
    if (!SearchString || SearchString[0] == L'\0') return LISTPLUGIN_ERROR;
    MdView* view = GetView(ListWin);
    if (!view) return LISTPLUGIN_ERROR;
    return view->SearchText(SearchString, SearchParameter) ? LISTPLUGIN_OK : LISTPLUGIN_ERROR;
}

int __stdcall ListSendCommand(HWND ListWin, int Command, int Parameter)
{
    MdView* view = GetView(ListWin);

    switch (Command) {

    case lc_newparams:
        // Tastendrücke 1-8 wechseln den View-Modus in TC.
        // LISTPLUGIN_ERROR signalisiert TC, den eingebauten Viewer zu nutzen.
        // Nur wenn TC das Plugin explizit erzwingt (lcp_forceshow), bleiben wir aktiv.
        if (Parameter & lcp_forceshow)
            return LISTPLUGIN_OK;
        return LISTPLUGIN_ERROR;

    case lc_copy:
        if (view) SendMessage(view->RichEditHwnd(), WM_COPY, 0, 0);
        return LISTPLUGIN_OK;

    case lc_selectall:
        if (view) SendMessage(view->RichEditHwnd(), EM_SETSEL, 0, -1);
        return LISTPLUGIN_OK;

    case lc_setpercent: {
        if (!view) return LISTPLUGIN_OK;
        HWND re = view->RichEditHwnd();
        SCROLLINFO si = {};
        si.cbSize = sizeof(si);
        si.fMask  = SIF_ALL;
        if (GetScrollInfo(re, SB_VERT, &si)) {
            int range = si.nMax - (int)si.nPage;
            if (range > 0) {
                int pos = MulDiv(Parameter, range, 100);
                si.fMask = SIF_POS;
                si.nPos  = pos;
                SetScrollInfo(re, SB_VERT, &si, TRUE);
                SendMessage(re, WM_VSCROLL, MAKEWPARAM(SB_THUMBPOSITION, pos), 0);
            }
        }
        return LISTPLUGIN_OK;
    }

    default:
        return LISTPLUGIN_OK;
    }
}

void __stdcall ListSetDefaultParams(ListDefaultParamStruct* /*dps*/) {}
