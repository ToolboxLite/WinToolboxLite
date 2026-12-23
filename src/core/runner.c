#include <stdio.h>
#include <string.h>
#include "core/runner.h"
#include <shellapi.h>

#define CLOSE_TIMEOUT_MS 3000

/* TRUE when data contains the ASCII text needle. */
static BOOL ContainsText(const char *data, DWORD size, const char *needle)
{
    size_t n = strlen(needle);
    DWORD i;
    if (n == 0 || size < n) return FALSE;
    for (i = 0; i + n <= size; i++) {
        if (memcmp(data + i, needle, n) == 0) return TRUE;
    }
    return FALSE;
}

/* TRUE when the exe's embedded manifest asks for administrator rights. */
static BOOL NeedsElevation(const wchar_t *exePath)
{
    HMODULE mod;
    HRSRC res;
    HGLOBAL data;
    const char *text;
    BOOL result = FALSE;

    mod = LoadLibraryExW(exePath, NULL, LOAD_LIBRARY_AS_DATAFILE);
    if (!mod) return FALSE;
    res = FindResourceW(mod, MAKEINTRESOURCEW(1), RT_MANIFEST);   /* CREATEPROCESS_MANIFEST_RESOURCE_ID */
    if (res) {
        data = LoadResource(mod, res);
        text = data ? (const char *)LockResource(data) : NULL;
        if (text) result = ContainsText(text, SizeofResource(mod, res), "requireAdministrator");
    }
    FreeLibrary(mod);
    return result;
}

/* Starts an administrator-only tool through the UAC prompt. CreateProcess cannot do this. */
static BOOL StartElevated(const wchar_t *exePath, HANDLE *process, DWORD *pid)
{
    SHELLEXECUTEINFOW sei;
    wchar_t dir[MAX_PATH];
    wchar_t *slash;

    wcsncpy(dir, exePath, MAX_PATH - 1);
    dir[MAX_PATH - 1] = L'\0';
    slash = wcsrchr(dir, L'\\');
    if (slash) *slash = L'\0';

    ZeroMemory(&sei, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    sei.lpFile = exePath;
    sei.lpParameters = L"--embedded";
    sei.lpDirectory = dir;
    sei.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&sei) || !sei.hProcess) return FALSE;

    *process = sei.hProcess;
    *pid = GetProcessId(sei.hProcess);
    return TRUE;
}

typedef struct FindCtx {
    DWORD pid;
    const wchar_t *cls;
    HWND found;
} FindCtx;

static BOOL CALLBACK FindMainCb(HWND hwnd, LPARAM lParam)
{
    FindCtx *ctx = (FindCtx *)lParam;
    DWORD pid = 0;
    wchar_t cls[128];
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != ctx->pid) return TRUE;
    if (GetClassNameW(hwnd, cls, 128) > 0 && wcscmp(cls, ctx->cls) == 0) {
        ctx->found = hwnd;
        return FALSE;
    }
    return TRUE;
}

/* Top-level window of the tool process with the given class, or NULL. */
static HWND FindMain(DWORD pid, const wchar_t *cls)
{
    FindCtx ctx;
    ctx.pid = pid;
    ctx.cls = cls;
    ctx.found = NULL;
    EnumWindows(FindMainCb, (LPARAM)&ctx);
    return ctx.found;
}

BOOL Runner_Start(const wchar_t *exePath, HANDLE *process, DWORD *pid)
{
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    wchar_t cmd[MAX_PATH * 2];
    wchar_t dir[MAX_PATH];
    wchar_t *slash;

    /* Tools that need administrator rights are started elevated, after the UAC prompt. */
    if (NeedsElevation(exePath)) return StartElevated(exePath, process, pid);

    _snwprintf(cmd, MAX_PATH * 2 - 1, L"\"%ls\" --embedded", exePath);
    cmd[MAX_PATH * 2 - 1] = L'\0';
    wcsncpy(dir, exePath, MAX_PATH - 1);
    dir[MAX_PATH - 1] = L'\0';
    slash = wcsrchr(dir, L'\\');
    if (slash) *slash = L'\0';

    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);
    if (!CreateProcessW(exePath, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi)) return FALSE;

    CloseHandle(pi.hThread);
    *process = pi.hProcess;
    *pid = pi.dwProcessId;
    return TRUE;
}

BOOL Runner_IsAlive(HANDLE process)
{
    return process && WaitForSingleObject(process, 0) == WAIT_TIMEOUT;
}

void Runner_Stop(const ToolSpec *spec, HANDLE *process, DWORD pid)
{
    if (!*process) return;
    if (Runner_IsAlive(*process)) {
        HWND main = FindMain(pid, spec->main_class);
        if (main) PostMessageW(main, WM_CLOSE, 0, 0);
        if (WaitForSingleObject(*process, CLOSE_TIMEOUT_MS) != WAIT_OBJECT_0) {
            TerminateProcess(*process, 1);
            WaitForSingleObject(*process, 1000);
        }
    }
    CloseHandle(*process);
    *process = NULL;
}

BOOL Runner_PostByName(const ToolSpec *spec, DWORD pid, const wchar_t *messageName)
{
    UINT msg = RegisterWindowMessageW(messageName);
    HWND main = FindMain(pid, spec->main_class);
    if (!msg || !main) return FALSE;
    return PostMessageW(main, msg, 0, 0);
}
