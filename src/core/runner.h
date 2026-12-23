/* Runs a tool as a child process and talks to its main window. */
#ifndef RUNNER_H
#define RUNNER_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include "core/tool.h"

/* Starts exePath with --embedded, so the tool shows no tray icon. */
BOOL Runner_Start(const wchar_t *exePath, HANDLE *process, DWORD *pid);

/* TRUE while the process has not exited. */
BOOL Runner_IsAlive(HANDLE process);

/* Asks the tool to close (WM_CLOSE), terminates it after a timeout, and clears *process. */
void Runner_Stop(const ToolSpec *spec, HANDLE *process, DWORD pid);

/* Posts a registered message (by name) to the tool's main window. */
BOOL Runner_PostByName(const ToolSpec *spec, DWORD pid, const wchar_t *messageName);

#endif /* RUNNER_H */
