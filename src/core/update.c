#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <winhttp.h>
#include "core/update.h"

#define USER_AGENT L"WinToolboxLite/0.1"

typedef struct HttpCtx {
    HINTERNET session;
    HINTERNET connect;
    HINTERNET request;
} HttpCtx;

static void HttpClose(HttpCtx *h)
{
    if (h->request) WinHttpCloseHandle(h->request);
    if (h->connect) WinHttpCloseHandle(h->connect);
    if (h->session) WinHttpCloseHandle(h->session);
    h->request = h->connect = h->session = NULL;
}

/* Opens a GET request and waits for the response headers. */
static BOOL HttpBegin(HttpCtx *h, const wchar_t *url, const wchar_t *extraHeaders, DWORD *status)
{
    URL_COMPONENTS uc;
    wchar_t host[256];
    wchar_t path[2048];
    DWORD flags = 0;
    DWORD tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
    DWORD code = 0;
    DWORD size = sizeof(code);

    h->session = h->connect = h->request = NULL;
    ZeroMemory(&uc, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(url, 0, 0, &uc)) return FALSE;

    h->session = WinHttpOpen(USER_AGENT, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                             WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!h->session) return FALSE;
    WinHttpSetOption(h->session, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof(tls));
    WinHttpSetTimeouts(h->session, 8000, 8000, 15000, 60000);

    h->connect = WinHttpConnect(h->session, host, uc.nPort, 0);
    if (!h->connect) goto fail;
    if (uc.nScheme == INTERNET_SCHEME_HTTPS) flags = WINHTTP_FLAG_SECURE;
    h->request = WinHttpOpenRequest(h->connect, L"GET", path, NULL, WINHTTP_NO_REFERER,
                                    WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!h->request) goto fail;
    if (extraHeaders) {
        WinHttpAddRequestHeaders(h->request, extraHeaders, (DWORD)-1L, WINHTTP_ADDREQ_FLAG_ADD);
    }
    if (!WinHttpSendRequest(h->request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, 0, 0)) goto fail;
    if (!WinHttpReceiveResponse(h->request, NULL)) goto fail;

    WinHttpQueryHeaders(h->request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX);
    if (status) *status = code;
    return TRUE;

fail:
    HttpClose(h);
    return FALSE;
}

/* Reads the whole body into a NUL-terminated buffer. */
static BOOL HttpReadAll(HINTERNET request, char **out, DWORD *len)
{
    DWORD cap = 65536, used = 0, avail = 0, got = 0;
    char *buf = (char *)malloc(cap);
    if (!buf) return FALSE;
    for (;;) {
        if (!WinHttpQueryDataAvailable(request, &avail)) goto fail;
        if (avail == 0) break;
        if (used + avail + 1 > cap) {
            DWORD newCap = used + avail + 1;
            char *grown = (char *)realloc(buf, newCap);
            if (!grown) goto fail;
            buf = grown;
            cap = newCap;
        }
        if (!WinHttpReadData(request, buf + used, avail, &got)) goto fail;
        used += got;
    }
    buf[used] = '\0';
    *out = buf;
    *len = used;
    return TRUE;
fail:
    free(buf);
    return FALSE;
}

/* Copies the text between the current position and the next quote into out. */
static void CopyQuoted(const wchar_t *p, wchar_t *out, size_t cap)
{
    size_t n = 0;
    while (p[n] && p[n] != L'"' && n + 1 < cap) {
        out[n] = p[n];
        n++;
    }
    out[n] = L'\0';
}

/* Value of the first "key": "..." pair at or after from. key includes the quotes and colon. */
static BOOL FindStringValue(const wchar_t *from, const wchar_t *key, wchar_t *out, size_t cap,
                            const wchar_t **after)
{
    const wchar_t *p = wcsstr(from, key);
    if (!p) return FALSE;
    p += wcslen(key);
    CopyQuoted(p, out, cap);
    if (after) *after = p + wcslen(out);
    return TRUE;
}

static BOOL AssetMatches(const wchar_t *name, const wchar_t *assetName,
                         const wchar_t *prefix, const wchar_t *suffix)
{
    size_t n = wcslen(name);
    if (assetName && assetName[0]) return _wcsicmp(name, assetName) == 0;
    if (!prefix || !suffix || !prefix[0] || !suffix[0]) return FALSE;
    if (wcsncmp(name, prefix, wcslen(prefix)) != 0) return FALSE;
    if (n < wcslen(prefix) + wcslen(suffix)) return FALSE;
    return wcscmp(name + n - wcslen(suffix), suffix) == 0;
}

static BOOL ParseRelease(const wchar_t *json, const wchar_t *assetName,
                         const wchar_t *prefix, const wchar_t *suffix, ReleaseInfo *out)
{
    const wchar_t *p = json;
    wchar_t name[256];

    if (!FindStringValue(json, L"\"tag_name\":\"", out->tag, 64, NULL)) return FALSE;
    FindStringValue(json, L"\"html_url\":\"", out->pageUrl, 512, NULL);

    /* Each asset lists "name" before its "browser_download_url". */
    while ((p = wcsstr(p, L"\"name\":\"")) != NULL) {
        const wchar_t *after = NULL;
        p += wcslen(L"\"name\":\"");
        CopyQuoted(p, name, 256);
        after = p + wcslen(name);
        if (AssetMatches(name, assetName, prefix, suffix)) {
            if (FindStringValue(after, L"\"browser_download_url\":\"", out->downloadUrl, 512, NULL)) {
                return TRUE;
            }
            return FALSE;
        }
        p = after;
    }
    return FALSE;
}

BOOL Update_FetchLatest(const wchar_t *repo, const wchar_t *assetName,
                        const wchar_t *assetPrefix, const wchar_t *assetSuffix,
                        ReleaseInfo *out)
{
    HttpCtx h;
    wchar_t url[256];
    DWORD status = 0, len = 0;
    char *body = NULL;
    wchar_t *wide = NULL;
    int wlen = 0;
    BOOL ok = FALSE;

    ZeroMemory(out, sizeof(*out));
    _snwprintf(url, 255, L"https://api.github.com/repos/%ls/releases/latest", repo);
    url[255] = L'\0';

    if (!HttpBegin(&h, url, L"Accept: application/vnd.github+json\r\n", &status)) return FALSE;
    if (status != 200 || !HttpReadAll(h.request, &body, &len)) goto done;

    wlen = MultiByteToWideChar(CP_UTF8, 0, body, (int)len, NULL, 0);
    if (wlen <= 0) goto done;
    wide = (wchar_t *)malloc(((size_t)wlen + 1) * sizeof(wchar_t));
    if (!wide) goto done;
    MultiByteToWideChar(CP_UTF8, 0, body, (int)len, wide, wlen);
    wide[wlen] = L'\0';

    ok = ParseRelease(wide, assetName, assetPrefix, assetSuffix, out);

done:
    free(body);
    free(wide);
    HttpClose(&h);
    return ok;
}

BOOL Update_DownloadFile(const wchar_t *url, const wchar_t *destPath)
{
    HttpCtx h;
    DWORD status = 0;
    wchar_t part[MAX_PATH];
    HANDLE file = INVALID_HANDLE_VALUE;
    BYTE chunk[65536];
    DWORD avail = 0, got = 0, wrote = 0;
    ULONGLONG total = 0;
    BOOL ok = FALSE;

    if (!HttpBegin(&h, url, NULL, &status) || status != 200) {
        HttpClose(&h);
        return FALSE;
    }
    _snwprintf(part, MAX_PATH - 1, L"%ls.part", destPath);
    part[MAX_PATH - 1] = L'\0';
    file = CreateFileW(part, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) goto done;

    for (;;) {
        if (!WinHttpQueryDataAvailable(h.request, &avail)) goto done;
        if (avail == 0) break;
        if (avail > sizeof(chunk)) avail = sizeof(chunk);
        if (!WinHttpReadData(h.request, chunk, avail, &got)) goto done;
        if (got == 0) break;
        if (!WriteFile(file, chunk, got, &wrote, NULL) || wrote != got) goto done;
        total += got;
    }
    CloseHandle(file);
    file = INVALID_HANDLE_VALUE;
    if (total == 0) goto done;
    ok = MoveFileExW(part, destPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);

done:
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    if (!ok) DeleteFileW(part);
    HttpClose(&h);
    return ok;
}

/* Reads up to four dotted numbers, ignoring a leading "v". */
static void ParseVersion(const wchar_t *s, int parts[4])
{
    int i;
    for (i = 0; i < 4; i++) parts[i] = 0;
    if (*s == L'v' || *s == L'V') s++;
    for (i = 0; i < 4 && *s; i++) {
        while (*s >= L'0' && *s <= L'9') {
            parts[i] = parts[i] * 10 + (*s - L'0');
            s++;
        }
        if (*s != L'.') break;
        s++;
    }
}

int Version_Compare(const wchar_t *a, const wchar_t *b)
{
    int va[4], vb[4], i;
    ParseVersion(a, va);
    ParseVersion(b, vb);
    for (i = 0; i < 4; i++) {
        if (va[i] != vb[i]) return va[i] < vb[i] ? -1 : 1;
    }
    return 0;
}
