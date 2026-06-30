#pragma once
#include <windows.h>

#define LISTPLUGIN_OK    0
#define LISTPLUGIN_ERROR 1

#define lcp_wraptext       1
#define lcp_fittowindow    2
#define lcp_ansi           4
#define lcp_ascii          8
#define lcp_variable      16
#define lcp_forceshow     32
#define lcp_fitlargeronly 64
#define lcp_center       128

#define lc_copy        1
#define lc_newparams   2
#define lc_selectall   3
#define lc_setpercent  4

#define lcs_findfirst  1
#define lcs_matchcase  2
#define lcs_wholewords 4
#define lcs_backwards  8

#pragma pack(push, 4)
struct ListDefaultParamStruct {
    int   size;
    DWORD PluginInterfaceVersionLow;
    DWORD PluginInterfaceVersionHi;
    char  DefaultIniName[MAX_PATH];
};
#pragma pack(pop)

#ifdef __cplusplus
extern "C" {
#endif
__declspec(dllexport) HWND __stdcall ListLoad(HWND ParentWin, char* FileToLoad, int ShowFlags);
__declspec(dllexport) HWND __stdcall ListLoadW(HWND ParentWin, WCHAR* FileToLoad, int ShowFlags);
__declspec(dllexport) void __stdcall ListCloseWindow(HWND ListWin);
__declspec(dllexport) void __stdcall ListGetDetectString(char* DetectString, int maxlen);
__declspec(dllexport) int  __stdcall ListLoadNext(HWND ParentWin, HWND ListWin, char* FileToLoad, int ShowFlags);
__declspec(dllexport) int  __stdcall ListLoadNextW(HWND ParentWin, HWND ListWin, WCHAR* FileToLoad, int ShowFlags);
__declspec(dllexport) int  __stdcall ListSearchText(HWND ListWin, char* SearchString, int SearchParameter);
__declspec(dllexport) int  __stdcall ListSearchTextW(HWND ListWin, WCHAR* SearchString, int SearchParameter);
__declspec(dllexport) int  __stdcall ListSendCommand(HWND ListWin, int Command, int Parameter);
__declspec(dllexport) void __stdcall ListSetDefaultParams(ListDefaultParamStruct* dps);
#ifdef __cplusplus
}
#endif
