/*
 * WinToolboxLite base: downloads and runs tools, owns the single tray icon and
 * the tool panel, and checks GitHub releases for updates.
 */
#ifndef TOOLBOX_H
#define TOOLBOX_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#define TOOLBOX_NAME         L"WinToolboxLite"
#define TOOLBOX_MUTEX        L"WinToolboxLite_SingleInstance"
#define TOOLBOX_HOST_CLASS   L"WinToolboxLiteHost"
#define WM_TOOLBOX_SHOWPANEL (WM_APP + 2)   /* posted to the first instance by a second launch */

/* Lifecycle, called from wWinMain. */
BOOL Toolbox_Init(HINSTANCE hInst);
void Toolbox_Shutdown(void);
BOOL Toolbox_PreTranslate(MSG *msg);

/* Redraws the tray tooltip and the panel, and notices tools that exited. */
void Toolbox_Refresh(void);

/* Tool information. Indexes run from 0 to Toolbox_ToolCount() - 1. */
int           Toolbox_ToolCount(void);
const wchar_t *Toolbox_ToolName(int i);
const wchar_t *Toolbox_ToolDesc(int i);
const wchar_t *Toolbox_InstalledVersion(int i);   /* "" when not installed */
const wchar_t *Toolbox_LatestText(int i);         /* latest version, or a status word */
BOOL          Toolbox_IsInstalled(int i);
BOOL          Toolbox_IsRunning(int i);
BOOL          Toolbox_HasUpdate(int i);
void          Toolbox_GetStatus(int i, wchar_t *buf, size_t cap);

/* Actions. */
void Toolbox_SetRunning(int i, BOOL on);   /* start or stop, and remember the choice */
void Toolbox_Install(int i);               /* download the latest release, then start it */
void Toolbox_Uninstall(int i);            /* stop, confirm, and delete the tool's folder */
void Toolbox_OpenTool(int i);
void Toolbox_CheckUpdates(void);           /* checks every tool, one request each */
void Toolbox_CheckSelf(void);              /* checks WinToolboxLite itself */
void Toolbox_ShowPanel(void);

/* Main window actions. */
BOOL          Toolbox_ToolExePath(int i, wchar_t *out, size_t cap);   /* FALSE when not installed */
BOOL          Toolbox_ToolIconFile(int i, wchar_t *out, size_t cap);  /* cached icon file; FALSE until fetched */
void          Toolbox_OpenToolFolder(int i);                          /* tools\<id> in Explorer */
int           Toolbox_ActionCount(int i);
const wchar_t *Toolbox_ActionLabel(int i, int j);
void          Toolbox_RunAction(int i, int j);
int           Toolbox_LinkCount(void);
const wchar_t *Toolbox_LinkTitle(int k);
void          Toolbox_OpenLink(int k);
BOOL          Toolbox_GetAutostart(void);
void          Toolbox_SetAutostart(BOOL on);
void          Toolbox_ShowAbout(void);
void          Toolbox_Exit(void);

#endif /* TOOLBOX_H */
