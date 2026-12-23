/* Loads tools.ini (next to WinToolboxLite.exe) into g_toolSpecs and the self-update settings. */
#ifndef CONFIG_H
#define CONFIG_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/* Returns the number of tools loaded, or -1 when tools.ini is missing or unreadable. */
int Config_Load(void);

/* The program folder, without a trailing backslash. */
void Config_AppDir(wchar_t *out, size_t cap);

/* Settings from the [toolbox] section, used to check for a new WinToolboxLite release. */
extern wchar_t g_selfRepo[128];
extern wchar_t g_selfAssetPrefix[64];
extern wchar_t g_selfAssetSuffix[64];

#endif /* CONFIG_H */
