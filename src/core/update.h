/* GitHub release lookup and download, using WinHTTP (ships with Windows). */
#ifndef UPDATE_H
#define UPDATE_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

typedef struct ReleaseInfo {
    wchar_t tag[64];          /* e.g. v1.2.0 */
    wchar_t downloadUrl[512]; /* matching asset */
    wchar_t pageUrl[512];     /* release web page */
} ReleaseInfo;

/*
 * Reads the latest release of "owner/name". The asset is matched exactly by
 * assetName when it is not NULL, otherwise by assetPrefix and assetSuffix.
 * Returns FALSE on network errors, a non-200 reply, or when no asset matches.
 */
BOOL Update_FetchLatest(const wchar_t *repo, const wchar_t *assetName,
                        const wchar_t *assetPrefix, const wchar_t *assetSuffix,
                        ReleaseInfo *out);

/* Downloads url to destPath through a .part file, then replaces destPath. */
BOOL Update_DownloadFile(const wchar_t *url, const wchar_t *destPath);

/* Compares dotted versions such as "v1.2.0" and "1.10". Returns <0, 0 or >0. */
int Version_Compare(const wchar_t *a, const wchar_t *b);

#endif /* UPDATE_H */
