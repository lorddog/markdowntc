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
#include <richedit.h>
#include <string>
#include <vector>

class MdView {
public:
    static bool RegisterClass(HINSTANCE hInst);

    explicit MdView(HWND parent);
    ~MdView();

    MdView(const MdView&) = delete;
    MdView& operator=(const MdView&) = delete;

    void LoadFile(const std::wstring& path);
    bool SearchText(const std::wstring& text, int searchParameter);
    bool GoBack(); // Vorherige Datei (samt Scrollposition) wiederherstellen
    HWND Hwnd()       const { return m_hwnd; }
    HWND RichEditHwnd() const { return m_richEdit; }

private:
    struct NavEntry {
        std::wstring path;
        POINT        scroll = {};
    };

    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT HandleMessage(HWND, UINT, WPARAM, LPARAM);

    void Render();
    void StreamRtf(const std::string& rtf);
    int  CellWidthTwips() const;

    void HandleLinkClick(const CHARRANGE& chrg);
    std::wstring ResolveLinkPath(const std::wstring& target) const;

    HWND     m_hwnd      = nullptr;
    HWND     m_richEdit  = nullptr;
    Document m_doc;
    int      m_lastWidth = 0;
    std::wstring m_currentPath;
    std::vector<NavEntry> m_backStack;

    static constexpr wchar_t CLASS_NAME[] = L"MarkdownTCView";
};
