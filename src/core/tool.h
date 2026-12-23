/*
 * A tool that WinToolboxLite downloads from GitHub and runs as a child process.
 * Tools are declared in tools.ini next to WinToolboxLite.exe (see core/config.c).
 */
#ifndef TOOL_H
#define TOOL_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#define TOOLBOX_MAX_TOOLS   16
#define TOOLBOX_MAX_ACTIONS 4

typedef struct ToolActionSpec {
    wchar_t label[64];      /* tray menu text */
    wchar_t message[64];    /* registered message name, posted to the tool's main window */
} ToolActionSpec;

typedef struct ToolSpec {
    wchar_t id[32];             /* folder name under tools\ and key in tools.ini */
    wchar_t name[64];           /* display name */
    wchar_t desc[256];          /* one-line description */
    wchar_t repo[128];          /* GitHub "owner/name" */
    wchar_t asset_name[128];    /* exact release asset name; empty to match by prefix and suffix */
    wchar_t asset_prefix[64];
    wchar_t asset_suffix[64];
    wchar_t exe_name[64];       /* file name inside tools\<id>\ */
    wchar_t main_class[128];    /* window class of the tool's top-level main window */
    int actionCount;
    ToolActionSpec actions[TOOLBOX_MAX_ACTIONS];
} ToolSpec;

/* Filled by Config_Load(). */
extern ToolSpec g_toolSpecs[TOOLBOX_MAX_TOOLS];

#endif /* TOOL_H */
