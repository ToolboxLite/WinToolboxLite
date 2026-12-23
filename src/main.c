/*
 * WinToolboxLite entry point: single-instance check, base startup, and the one
 * message loop shared by the base and every tool.
 */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include "core/toolbox.h"

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR cmdLine, int nShow)
{
    HANDLE mutex;
    INITCOMMONCONTROLSEX icc;
    MSG msg;
    int exitCode = 0;

    (void)hPrev;
    (void)cmdLine;
    (void)nShow;

    mutex = CreateMutexW(NULL, TRUE, TOOLBOX_MUTEX);
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND first = FindWindowW(TOOLBOX_HOST_CLASS, NULL);
        if (first) PostMessageW(first, WM_TOOLBOX_SHOWPANEL, 0, 0);
        CloseHandle(mutex);
        return 0;
    }

    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_HOTKEY_CLASS | ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icc);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    ZeroMemory(&msg, sizeof(msg));
    if (!Toolbox_Init(hInst)) {
        exitCode = 1;
    } else {
        while (GetMessageW(&msg, NULL, 0, 0) > 0) {
            if (Toolbox_PreTranslate(&msg)) continue;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        exitCode = (int)msg.wParam;
    }

    Toolbox_Shutdown();
    CoUninitialize();
    if (mutex) {
        ReleaseMutex(mutex);
        CloseHandle(mutex);
    }
    return exitCode;
}
