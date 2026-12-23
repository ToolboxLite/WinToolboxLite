/* Tool panel: one row per tool, with its status and version, and buttons to act on it. */
#ifndef PANEL_H
#define PANEL_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

BOOL Panel_Create(HINSTANCE hInst);
void Panel_Destroy(void);
void Panel_Show(void);
void Panel_Refresh(void);      /* updates the rows while the panel is visible */
BOOL Panel_PreTranslate(MSG *msg);

#endif /* PANEL_H */
