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
#include <string>

class MdView {
public:
    static bool RegisterClass(HINSTANCE hInst);

    explicit MdView(HWND parent);
    ~MdView();

    MdView(const MdView&) = delete;
    MdView& operator=(const MdView&) = delete;

    void LoadFile(const std::wstring& path);
    bool SearchText(const std::wstring& text, int searchParameter);
    HWND Hwnd()       const { return m_hwnd; }
    HWND RichEditHwnd() const { return m_richEdit; }

private:
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT HandleMessage(HWND, UINT, WPARAM, LPARAM);

    void Render();
    void StreamRtf(const std::string& rtf);
    int  CellWidthTwips() const;

    HWND     m_hwnd      = nullptr;
    HWND     m_richEdit  = nullptr;
    Document m_doc;
    int      m_lastWidth = 0;

    static constexpr wchar_t CLASS_NAME[] = L"MarkdownTCView";
};
