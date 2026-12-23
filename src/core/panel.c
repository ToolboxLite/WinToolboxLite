/*
 * Main window: the tools as an icon grid with the selected tool's details. Right-click on a tool
 * for its actions; the bottom row holds only base and management functions.
 * Closing the window hides it; tools keep running.
 */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/panel.h"
#include "core/toolbox.h"
#include "resource.h"

/* IID_IShellItem and IID_IShellItemImageFactory are not exported by MinGW's libuuid, so they are spelled out. */
static const GUID kIidShellItem = { 0x43826d1e, 0xe718, 0x42ee, { 0xbc, 0x55, 0xa1, 0xe2, 0x61, 0xc3, 0x7b, 0xfe } };
static const GUID kIidShellItemImageFactory = { 0xbcc18b79, 0xba16, 0x442f, { 0x80, 0xc4, 0x8a, 0x59, 0xc3, 0x0c, 0x46, 0x3b } };

#define ICON_PX       88            /* icon size in the grid; WinDock's launchpad uses the same */

#define PANEL_CLASS   L"WinToolboxLitePanel"
#define PANEL_TITLE   L"WinToolboxLite"

#define IDC_LIST      2001
#define IDC_DETAIL    2013
#define IDC_CHECK     2005
#define IDC_SELF      2008
#define IDC_AUTOSTART 2009
#define IDC_LINKS     2010
#define IDC_ABOUT     2011
#define IDC_EXIT      2012
#define IDC_LINK_BASE 2100          /* 2100..: entries of the open-source links menu */

/* Context menu on a tool. */
#define IDM_CTX_TOGGLE    2200
#define IDM_CTX_OPEN      2201
#define IDM_CTX_FOLDER    2202
#define IDM_CTX_INSTALL   2203
#define IDM_CTX_UNINSTALL 2204
#define IDM_CTX_ACTION    2210      /* 2210..2213: the tool's own actions */
#define ACTION_SLOTS      4

#define CLIENT_W      820
#define PAD           12
#define LIST_Y        PAD
#define LIST_H        300
#define DETAIL_Y      (LIST_Y + LIST_H + 8)
#define DETAIL_H      64
#define BTN_W         120
#define BTN_H         30
#define BTN_GAP       8
#define ROW_Y         (DETAIL_Y + DETAIL_H + 8)
#define CLIENT_H      (ROW_Y + BTN_H + PAD)
#define BTN_X(n)      (PAD + (n) * (BTN_W + BTN_GAP))

static HWND g_panel, g_list, g_detail;
static HWND g_btnCheck, g_btnSelf, g_chkAutostart, g_btnLinks, g_btnAbout, g_btnExit;
static HFONT g_font;
static HIMAGELIST g_icons;
static wchar_t (*g_iconKey)[64];    /* per tool: what the icon was loaded for; a change reloads it */
static wchar_t g_lastDetail[512];
static BOOL g_classReg;

/* Colors follow WinDock's palette and the Windows app mode (light or dark). */
static BOOL g_dark;
static COLORREF g_clrBg, g_clrText, g_clrSub, g_clrBtn, g_clrBtnDown, g_clrBorder;
static HBRUSH g_brBg;

static BOOL SystemIsDark(void)
{
    DWORD v = 1, n = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &v, &n) == ERROR_SUCCESS) {
        return v == 0;
    }
    return FALSE;
}

static void ApplyTheme(void)
{
    g_dark = SystemIsDark();
    if (g_dark) {
        g_clrBg = RGB(36, 37, 44);
        g_clrText = RGB(242, 242, 247);
        g_clrSub = RGB(152, 152, 164);
        g_clrBtn = RGB(66, 66, 76);
        g_clrBtnDown = RGB(86, 86, 98);
        g_clrBorder = RGB(92, 92, 104);
    } else {
        g_clrBg = RGB(246, 246, 249);
        g_clrText = RGB(30, 30, 34);
        g_clrSub = RGB(112, 112, 122);
        g_clrBtn = RGB(255, 255, 255);
        g_clrBtnDown = RGB(226, 226, 234);
        g_clrBorder = RGB(208, 208, 216);
    }
    if (g_brBg) DeleteObject(g_brBg);
    g_brBg = CreateSolidBrush(g_clrBg);
    if (g_list) {
        ListView_SetBkColor(g_list, g_clrBg);
        ListView_SetTextBkColor(g_list, g_clrBg);
        ListView_SetTextColor(g_list, g_clrText);
    }
    if (g_panel) InvalidateRect(g_panel, NULL, TRUE);
}

/* Owner-drawn button: rounded, filled with the theme color, dimmed text when disabled. */
static void DrawButton(const DRAWITEMSTRUCT *dis)
{
    wchar_t text[128];
    BOOL enabled = IsWindowEnabled(dis->hwndItem);
    BOOL down = (dis->itemState & ODS_SELECTED) != 0;
    RECT rc = dis->rcItem;
    HBRUSH fill = CreateSolidBrush(down ? g_clrBtnDown : g_clrBtn);
    HPEN pen = CreatePen(PS_SOLID, 1, g_clrBorder);
    HGDIOBJ oldBrush, oldPen, oldFont;

    GetWindowTextW(dis->hwndItem, text, 128);
    FillRect(dis->hDC, &rc, g_brBg);
    oldBrush = SelectObject(dis->hDC, fill);
    oldPen = SelectObject(dis->hDC, pen);
    RoundRect(dis->hDC, rc.left, rc.top, rc.right, rc.bottom, 10, 10);
    SelectObject(dis->hDC, oldBrush);
    SelectObject(dis->hDC, oldPen);
    DeleteObject(fill);
    DeleteObject(pen);

    oldFont = SelectObject(dis->hDC, g_font);
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, enabled ? g_clrText : g_clrSub);
    DrawTextW(dis->hDC, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dis->hDC, oldFont);
}

static int SelectedRow(void)
{
    return (int)SendMessageW(g_list, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
}

/* Icon of an installed tool at the requested size, from the shell (the same source as the Explorer
 * icon view). The caller deletes the bitmap. */
static HBITMAP ExeBitmap(const wchar_t *path, int px)
{
    IShellItem *item = NULL;
    IShellItemImageFactory *factory = NULL;
    HBITMAP bmp = NULL;
    SIZE sz;

    sz.cx = px;
    sz.cy = px;
    if (SUCCEEDED(SHCreateItemFromParsingName(path, NULL, &kIidShellItem, (void **)&item)) && item) {
        if (SUCCEEDED(item->lpVtbl->QueryInterface(item, &kIidShellItemImageFactory, (void **)&factory)) && factory) {
            factory->lpVtbl->GetImage(factory, sz, SIIGBF_ICONONLY, &bmp);
            factory->lpVtbl->Release(factory);
        }
        item->lpVtbl->Release(item);
    }
    return bmp;
}

/* Sets the image of tool i. Installed tools use their exe; others use the icon fetched from the
 * repository, or the base's own icon until it arrives. */
static void SetToolImage(int i)
{
    wchar_t path[MAX_PATH];
    HBITMAP bmp;
    HICON icon = NULL;

    if (Toolbox_IsInstalled(i) && Toolbox_ToolExePath(i, path, MAX_PATH)) {
        bmp = ExeBitmap(path, ICON_PX);
        if (bmp) {
            ImageList_Replace(g_icons, i, bmp, NULL);
            DeleteObject(bmp);
            return;
        }
    } else if (Toolbox_ToolIconFile(i, path, MAX_PATH)) {
        icon = (HICON)LoadImageW(NULL, path, IMAGE_ICON, ICON_PX, ICON_PX, LR_LOADFROMFILE);
    }
    if (!icon) {
        icon = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
                                 ICON_PX, ICON_PX, LR_DEFAULTCOLOR);
    }
    if (icon) {
        ImageList_ReplaceIcon(g_icons, i, icon);
        DestroyIcon(icon);
    }
}

/* Reloads a tool's icon when it is installed, removed, updated, or its icon file arrives. */
static void UpdateIcon(int i)
{
    wchar_t key[64], path[MAX_PATH];
    BOOL hasFile = FALSE;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    DWORD stamp = 0;

    if (!Toolbox_IsInstalled(i)) {
        hasFile = Toolbox_ToolIconFile(i, path, MAX_PATH);
        /* A refreshed icon file changes the key, so the image is reloaded. */
        if (hasFile && GetFileAttributesExW(path, GetFileExInfoStandard, &fad)) stamp = fad.ftLastWriteTime.dwLowDateTime;
    }
    _snwprintf(key, 63, L"%ls|%d|%d|%lx", Toolbox_InstalledVersion(i),
               Toolbox_IsInstalled(i) ? 1 : 0, hasFile ? 1 : 0, (unsigned long)stamp);
    key[63] = L'\0';
    if (wcscmp(key, g_iconKey[i]) == 0) return;
    wcsncpy(g_iconKey[i], key, 63);
    g_iconKey[i][63] = L'\0';

    SetToolImage(i);
    ListView_RedrawItems(g_list, i, i);
}

static void UpdateDetail(void)
{
    int sel = SelectedRow();
    wchar_t text[512], status[160];

    if (sel < 0) {
        wcsncpy(text, L"右键点击工具可以启动、打开、更新或卸载。", 511);
    } else {
        Toolbox_GetStatus(sel, status, 160);
        _snwprintf(text, 511, L"%ls    %ls\r\n已装版本: %ls    最新版本: %ls\r\n%ls",
                   Toolbox_ToolName(sel), status,
                   Toolbox_IsInstalled(sel) ? Toolbox_InstalledVersion(sel) : L"未安装",
                   Toolbox_LatestText(sel), Toolbox_ToolDesc(sel));
    }
    text[511] = L'\0';
    if (wcscmp(text, g_lastDetail) != 0) {
        wcsncpy(g_lastDetail, text, 511);
        g_lastDetail[511] = L'\0';
        SetWindowTextW(g_detail, text);
    }
}

static void RefreshRows(void)
{
    int total = Toolbox_ToolCount();
    for (int i = 0; i < total; i++) UpdateIcon(i);
    SendMessageW(g_chkAutostart, BM_SETCHECK, Toolbox_GetAutostart() ? BST_CHECKED : BST_UNCHECKED, 0);
    UpdateDetail();
}

static HWND MakeControl(HWND parent, HINSTANCE hi, const wchar_t *cls, const wchar_t *text,
                        DWORD style, int id, int x, int y, int w, int h)
{
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
                             x, y, w, h, parent, (HMENU)(INT_PTR)id, hi, NULL);
    if (c) SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    return c;
}

static HWND MakeButton(HWND parent, HINSTANCE hi, const wchar_t *text, int id, int x, int y)
{
    return MakeControl(parent, hi, L"BUTTON", text, BS_OWNERDRAW, id, x, y, BTN_W, BTN_H);
}

static void CreateControls(HWND h, HINSTANCE hi)
{
    int total = Toolbox_ToolCount();
    LVITEMW item;

    g_font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");

    /* Image index = tool number. Every tool gets a slot, filled in by UpdateIcon. */
    g_icons = ImageList_Create(ICON_PX, ICON_PX, ILC_COLOR32 | ILC_MASK, total > 0 ? total : 1, 4);
    ImageList_SetImageCount(g_icons, total);
    g_iconKey = calloc(total > 0 ? total : 1, sizeof(*g_iconKey));

    g_list = MakeControl(h, hi, WC_LISTVIEWW, L"", LVS_ICON | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_AUTOARRANGE,
                         IDC_LIST, PAD, LIST_Y, CLIENT_W - 2 * PAD, LIST_H);
    ListView_SetImageList(g_list, g_icons, LVSIL_NORMAL);
    ListView_SetIconSpacing(g_list, 160, 150);
    for (int i = 0; i < total; i++) {
        ZeroMemory(&item, sizeof(item));
        item.mask = LVIF_TEXT | LVIF_IMAGE;
        item.iItem = i;
        item.iImage = i;
        item.pszText = (LPWSTR)Toolbox_ToolName(i);
        ListView_InsertItem(g_list, &item);
    }
    if (total > 0) {
        ListView_SetItemState(g_list, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }

    g_detail = MakeControl(h, hi, L"STATIC", L"", SS_LEFT, IDC_DETAIL, PAD, DETAIL_Y, CLIENT_W - 2 * PAD, DETAIL_H);

    /* Bottom row: base and management functions only. */
    g_btnCheck = MakeButton(h, hi, L"检查工具更新", IDC_CHECK, BTN_X(0), ROW_Y);
    g_btnSelf = MakeButton(h, hi, L"检查基座更新", IDC_SELF, BTN_X(1), ROW_Y);
    g_chkAutostart = MakeControl(h, hi, L"BUTTON", L"开机自启", BS_AUTOCHECKBOX, IDC_AUTOSTART,
                                 BTN_X(2), ROW_Y, BTN_W, BTN_H);
    g_btnLinks = MakeButton(h, hi, L"开源工具", IDC_LINKS, BTN_X(3), ROW_Y);
    g_btnAbout = MakeButton(h, hi, L"关于", IDC_ABOUT, BTN_X(4), ROW_Y);
    g_btnExit = MakeButton(h, hi, L"退出", IDC_EXIT, BTN_X(5), ROW_Y);

    ApplyTheme();
    RefreshRows();
}

static void ExecToolCommand(int sel, UINT cmd)
{
    if (cmd == IDM_CTX_TOGGLE) {
        if (Toolbox_IsInstalled(sel)) Toolbox_SetRunning(sel, !Toolbox_IsRunning(sel));
        else Toolbox_Install(sel);
    } else if (cmd == IDM_CTX_OPEN) {
        Toolbox_OpenTool(sel);
    } else if (cmd == IDM_CTX_FOLDER) {
        Toolbox_OpenToolFolder(sel);
    } else if (cmd == IDM_CTX_INSTALL) {
        Toolbox_Install(sel);
    } else if (cmd == IDM_CTX_UNINSTALL) {
        Toolbox_Uninstall(sel);
    } else if (cmd >= IDM_CTX_ACTION && cmd < IDM_CTX_ACTION + ACTION_SLOTS) {
        Toolbox_RunAction(sel, (int)cmd - IDM_CTX_ACTION);
    }
}

static void ShowToolMenu(HWND h, int sel, POINT screenPt)
{
    HMENU menu = CreatePopupMenu();
    BOOL installed = Toolbox_IsInstalled(sel);
    BOOL running = Toolbox_IsRunning(sel);
    int count = Toolbox_ActionCount(sel);
    UINT cmd;

    if (!menu) return;
    AppendMenuW(menu, MF_STRING, IDM_CTX_TOGGLE,
                !installed ? L"下载安装" : (running ? L"停止" : L"启动"));
    AppendMenuW(menu, MF_STRING | (running ? 0 : MF_GRAYED), IDM_CTX_OPEN, L"打开");
    AppendMenuW(menu, MF_STRING, IDM_CTX_FOLDER, L"打开文件目录");
    if (Toolbox_HasUpdate(sel)) {
        wchar_t label[64];
        _snwprintf(label, 63, L"更新到 v%ls", Toolbox_LatestText(sel));
        label[63] = L'\0';
        AppendMenuW(menu, MF_STRING, IDM_CTX_INSTALL, label);
    }
    AppendMenuW(menu, MF_STRING | (installed ? 0 : MF_GRAYED), IDM_CTX_UNINSTALL, L"卸载");
    if (count > 0) {
        AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
        for (int j = 0; j < count && j < ACTION_SLOTS; j++) {
            AppendMenuW(menu, MF_STRING | (running ? 0 : MF_GRAYED),
                        IDM_CTX_ACTION + j, Toolbox_ActionLabel(sel, j));
        }
    }

    SetForegroundWindow(h);
    cmd = (UINT)TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                               screenPt.x, screenPt.y, 0, h, NULL);
    DestroyMenu(menu);
    if (cmd) ExecToolCommand(sel, cmd);
}

static void ShowLinksMenu(HWND h)
{
    HMENU menu = CreatePopupMenu();
    RECT rc;
    int count = Toolbox_LinkCount();

    if (!menu) return;
    for (int k = 0; k < count; k++) AppendMenuW(menu, MF_STRING, IDC_LINK_BASE + k, Toolbox_LinkTitle(k));
    GetWindowRect(g_btnLinks, &rc);
    TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_TOPALIGN, rc.left, rc.bottom, 0, h, NULL);
    DestroyMenu(menu);
}

static LRESULT CALLBACK PanelProc(HWND h, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE:
        CreateControls(h, GetModuleHandleW(NULL));
        return 0;

    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lParam;
        if (nh->idFrom != IDC_LIST) return 0;
        if (nh->code == LVN_ITEMCHANGED) {
            UpdateDetail();
        } else if (nh->code == NM_DBLCLK) {
            int sel = SelectedRow();
            if (sel >= 0) {
                /* Not installed: install. Installed: start if needed, then open. */
                if (!Toolbox_IsInstalled(sel)) {
                    Toolbox_Install(sel);
                } else {
                    if (!Toolbox_IsRunning(sel)) Toolbox_SetRunning(sel, TRUE);
                    Toolbox_OpenTool(sel);
                }
                RefreshRows();
            }
        } else if (nh->code == NM_RCLICK) {
            NMITEMACTIVATE *ia = (NMITEMACTIVATE *)lParam;
            POINT pt;
            if (ia->iItem < 0) return 0;
            ListView_SetItemState(g_list, ia->iItem, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            GetCursorPos(&pt);
            ShowToolMenu(h, ia->iItem, pt);
            RefreshRows();
        }
        return 0;
    }

    case WM_COMMAND: {
        UINT id = LOWORD(wParam);

        if ((int)id >= IDC_LINK_BASE && (int)id < IDC_LINK_BASE + Toolbox_LinkCount()) {
            Toolbox_OpenLink((int)id - IDC_LINK_BASE);
            return 0;
        }
        switch (id) {
        case IDC_CHECK:
            Toolbox_CheckUpdates();
            break;
        case IDC_SELF:
            Toolbox_CheckSelf();
            break;
        case IDC_AUTOSTART:
            Toolbox_SetAutostart(IsDlgButtonChecked(h, IDC_AUTOSTART) == BST_CHECKED);
            break;
        case IDC_LINKS:
            ShowLinksMenu(h);
            break;
        case IDC_ABOUT:
            Toolbox_ShowAbout();
            break;
        case IDC_EXIT:
            Toolbox_Exit();
            break;
        }
        RefreshRows();
        return 0;
    }

    case WM_ERASEBKGND: {
        RECT rc;
        GetClientRect(h, &rc);
        FillRect((HDC)wParam, &rc, g_brBg);
        return 1;
    }

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        SetTextColor((HDC)wParam, g_clrText);
        SetBkColor((HDC)wParam, g_clrBg);
        return (LRESULT)g_brBg;

    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT *dis = (const DRAWITEMSTRUCT *)lParam;
        if (dis->CtlType == ODT_BUTTON) DrawButton(dis);
        return TRUE;
    }

    case WM_SETTINGCHANGE:
    case WM_THEMECHANGED:
        ApplyTheme();
        InvalidateRect(h, NULL, TRUE);
        return 0;

    case WM_CLOSE:
        ShowWindow(h, SW_HIDE);
        return 0;
    }
    return DefWindowProcW(h, msg, wParam, lParam);
}

BOOL Panel_Create(HINSTANCE hInst)
{
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc = { 0, 0, CLIENT_W, CLIENT_H };

    if (!g_classReg) {
        WNDCLASSEXW wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = PanelProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
                                     0, 0, LR_DEFAULTSIZE | LR_SHARED);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = PANEL_CLASS;
        if (!RegisterClassExW(&wc)) return FALSE;
        g_classReg = TRUE;
    }

    AdjustWindowRectEx(&rc, style, FALSE, 0);
    g_panel = CreateWindowExW(0, PANEL_CLASS, PANEL_TITLE, style, 0, 0,
                              rc.right - rc.left, rc.bottom - rc.top,
                              NULL, NULL, hInst, NULL);
    return g_panel != NULL;
}

void Panel_Destroy(void)
{
    if (g_panel) DestroyWindow(g_panel);
    g_panel = g_list = g_detail = NULL;
    g_btnCheck = g_btnSelf = g_chkAutostart = g_btnLinks = g_btnAbout = g_btnExit = NULL;
    if (g_brBg) {
        DeleteObject(g_brBg);
        g_brBg = NULL;
    }
    if (g_icons) {
        ImageList_Destroy(g_icons);
        g_icons = NULL;
    }
    free(g_iconKey);
    g_iconKey = NULL;
    if (g_font) {
        DeleteObject(g_font);
        g_font = NULL;
    }
}

void Panel_Show(void)
{
    RECT wa, rc;
    if (!g_panel) return;
    if (!IsWindowVisible(g_panel)) {
        int x, y;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        GetWindowRect(g_panel, &rc);
        x = wa.left + (wa.right - wa.left - (rc.right - rc.left)) / 2;
        y = wa.top + (wa.bottom - wa.top - (rc.bottom - rc.top)) / 3;
        SetWindowPos(g_panel, HWND_TOP, x, y, 0, 0, SWP_NOSIZE);
    }
    ShowWindow(g_panel, SW_SHOWNORMAL);
    SetForegroundWindow(g_panel);
    RefreshRows();
}

void Panel_Refresh(void)
{
    if (!g_panel || !g_list || !IsWindowVisible(g_panel)) return;
    RefreshRows();
}

BOOL Panel_PreTranslate(MSG *msg)
{
    return g_panel && IsWindowVisible(g_panel) && IsDialogMessageW(g_panel, msg);
}
