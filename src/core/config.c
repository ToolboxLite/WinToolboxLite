/*
 * tools.ini reader. The file is UTF-8 (a BOM is allowed) with [section] headers and
 * key=value lines. Lines starting with ';' or '#' are comments. The format is parsed
 * here rather than with GetPrivateProfileString, which reads the ANSI code page.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/config.h"
#include "core/tool.h"

#define MAX_ENTRIES 512

typedef struct Entry {
    wchar_t section[64];
    wchar_t key[64];
    wchar_t value[512];
} Entry;

static Entry g_entries[MAX_ENTRIES];
static int g_entryCount;

ToolSpec g_toolSpecs[TOOLBOX_MAX_TOOLS];
wchar_t g_selfRepo[128];
wchar_t g_selfAssetPrefix[64];
wchar_t g_selfAssetSuffix[64];

void Config_AppDir(wchar_t *out, size_t cap)
{
    wchar_t *slash;
    GetModuleFileNameW(NULL, out, (DWORD)cap);
    out[cap - 1] = L'\0';
    slash = wcsrchr(out, L'\\');
    if (slash) *slash = L'\0';
}

static void Trim(wchar_t *s)
{
    size_t n = wcslen(s);
    wchar_t *start = s;
    while (*start == L' ' || *start == L'\t') start++;
    if (start != s) memmove(s, start, (wcslen(start) + 1) * sizeof(wchar_t));
    n = wcslen(s);
    while (n > 0 && (s[n - 1] == L' ' || s[n - 1] == L'\t' || s[n - 1] == L'\r')) {
        s[--n] = L'\0';
    }
}

/* Reads the whole file and decodes it as UTF-8. Returns NULL on failure. */
static wchar_t *ReadUtf8File(const wchar_t *path)
{
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    LARGE_INTEGER size;
    char *bytes = NULL;
    wchar_t *wide = NULL;
    DWORD got = 0;
    int wlen, skip = 0;

    if (f == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx(f, &size) || size.QuadPart <= 0 || size.QuadPart > 1024 * 1024) goto done;
    bytes = (char *)malloc((size_t)size.QuadPart + 1);
    if (!bytes || !ReadFile(f, bytes, (DWORD)size.QuadPart, &got, NULL)) goto done;
    bytes[got] = '\0';
    if (got >= 3 && (unsigned char)bytes[0] == 0xEF && (unsigned char)bytes[1] == 0xBB &&
        (unsigned char)bytes[2] == 0xBF) {
        skip = 3;
    }
    wlen = MultiByteToWideChar(CP_UTF8, 0, bytes + skip, (int)got - skip, NULL, 0);
    if (wlen <= 0) goto done;
    wide = (wchar_t *)malloc(((size_t)wlen + 1) * sizeof(wchar_t));
    if (!wide) goto done;
    MultiByteToWideChar(CP_UTF8, 0, bytes + skip, (int)got - skip, wide, wlen);
    wide[wlen] = L'\0';

done:
    free(bytes);
    CloseHandle(f);
    return wide;
}

static void ParseIni(wchar_t *text)
{
    wchar_t section[64] = L"";
    wchar_t *line = text;
    g_entryCount = 0;
    while (line && *line) {
        wchar_t *eol = wcschr(line, L'\n');
        wchar_t *eq;
        if (eol) *eol = L'\0';
        Trim(line);
        if (line[0] == L'[') {
            wchar_t *close = wcschr(line, L']');
            if (close) {
                *close = L'\0';
                wcsncpy(section, line + 1, 63);
                section[63] = L'\0';
                Trim(section);
            }
        } else if (line[0] && line[0] != L';' && line[0] != L'#' && section[0] &&
                   g_entryCount < MAX_ENTRIES && (eq = wcschr(line, L'=')) != NULL) {
            Entry *e = &g_entries[g_entryCount];
            *eq = L'\0';
            wcsncpy(e->section, section, 63);
            e->section[63] = L'\0';
            wcsncpy(e->key, line, 63);
            e->key[63] = L'\0';
            Trim(e->key);
            wcsncpy(e->value, eq + 1, 511);
            e->value[511] = L'\0';
            Trim(e->value);
            g_entryCount++;
        }
        line = eol ? eol + 1 : NULL;
    }
}

/* Copies the value of section/key into out. Leaves out empty when the key is missing. */
static void Get(const wchar_t *section, const wchar_t *key, wchar_t *out, size_t cap)
{
    out[0] = L'\0';
    for (int i = 0; i < g_entryCount; i++) {
        if (wcscmp(g_entries[i].section, section) == 0 && wcscmp(g_entries[i].key, key) == 0) {
            wcsncpy(out, g_entries[i].value, cap - 1);
            out[cap - 1] = L'\0';
            return;
        }
    }
}

static void AddTool(const wchar_t *id, int index)
{
    ToolSpec *t = &g_toolSpecs[index];
    wchar_t key[64];
    ZeroMemory(t, sizeof(*t));
    wcsncpy(t->id, id, 31);
    Get(id, L"name", t->name, 64);
    Get(id, L"desc", t->desc, 256);
    Get(id, L"repo", t->repo, 128);
    Get(id, L"asset_name", t->asset_name, 128);
    Get(id, L"asset_prefix", t->asset_prefix, 64);
    Get(id, L"asset_suffix", t->asset_suffix, 64);
    Get(id, L"exe", t->exe_name, 64);
    Get(id, L"main_class", t->main_class, 128);
    if (!t->name[0]) wcsncpy(t->name, id, 63);

    for (int n = 1; n <= TOOLBOX_MAX_ACTIONS; n++) {
        ToolActionSpec *a = &t->actions[t->actionCount];
        _snwprintf(key, 63, L"action%d_label", n);
        key[63] = L'\0';
        Get(id, key, a->label, 64);
        _snwprintf(key, 63, L"action%d_message", n);
        key[63] = L'\0';
        Get(id, key, a->message, 64);
        if (!a->label[0] || !a->message[0]) break;
        t->actionCount++;
    }
}

int Config_Load(void)
{
    wchar_t dir[MAX_PATH], path[MAX_PATH], list[512], *p;
    wchar_t *text;
    int count = 0;

    Config_AppDir(dir, MAX_PATH);
    _snwprintf(path, MAX_PATH - 1, L"%ls\\tools.ini", dir);
    path[MAX_PATH - 1] = L'\0';

    text = ReadUtf8File(path);
    if (!text) return -1;
    ParseIni(text);
    free(text);

    Get(L"toolbox", L"repo", g_selfRepo, 128);
    Get(L"toolbox", L"asset_prefix", g_selfAssetPrefix, 64);
    Get(L"toolbox", L"asset_suffix", g_selfAssetSuffix, 64);

    Get(L"toolbox", L"tools", list, 512);
    p = list;
    while (p && *p && count < TOOLBOX_MAX_TOOLS) {
        wchar_t *comma = wcschr(p, L',');
        if (comma) *comma = L'\0';
        Trim(p);
        if (p[0]) {
            AddTool(p, count);
            if (g_toolSpecs[count].repo[0] && g_toolSpecs[count].exe_name[0]) count++;
        }
        p = comma ? comma + 1 : NULL;
    }
    return count;
}
