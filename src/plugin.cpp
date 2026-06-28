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
    int n = MultiByteToWideChar(CP_ACP, 0, FileToLoad, -1, nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, FileToLoad, -1, w.data(), n);
    return ListLoadW(ParentWin, w.data(), ShowFlags);
}

HWND __stdcall ListLoadW(HWND ParentWin, WCHAR* FileToLoad, int /*ShowFlags*/)
{
    auto* view = new(std::nothrow) MdView(ParentWin);
    if (!view) return nullptr;

    HWND hwnd = view->Hwnd();
    if (!hwnd) { delete view; return nullptr; }  // Fenster-Erstellung fehlgeschlagen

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
    int n = MultiByteToWideChar(CP_ACP, 0, FileToLoad, -1, nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, FileToLoad, -1, w.data(), n);
    return ListLoadNextW(ParentWin, ListWin, w.data(), ShowFlags);
}

int __stdcall ListLoadNextW(HWND /*ParentWin*/, HWND ListWin, WCHAR* FileToLoad, int /*ShowFlags*/)
{
    MdView* view = GetView(ListWin);
    if (!view) return LISTPLUGIN_ERROR;
    view->LoadFile(std::wstring(FileToLoad));
    return LISTPLUGIN_OK;
}

int __stdcall ListSendCommand(HWND /*ListWin*/, int /*Command*/, int /*Parameter*/)
{
    return LISTPLUGIN_OK;
}

void __stdcall ListSetDefaultParams(ListDefaultParamStruct* /*dps*/) {}
