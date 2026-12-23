#!/bin/sh
# Build WinToolboxLite. Run in MSYS2 UCRT64 (gcc, windres and make on PATH).
#   ./build.sh               build build/WinToolboxLite.exe
#   ./build.sh --package     also build the installer in dist/ (needs Inno Setup 6.3+)
#   ./build.sh --tag v1.2.3  also fail if the tag does not match src/version.h
# Set ISCC=/path/to/ISCC.exe if Inno Setup is not found automatically.
set -eu
cd "$(dirname "$0")"

die() { echo "build.sh: $*" >&2; exit 1; }

to_unix() { if command -v cygpath >/dev/null 2>&1; then cygpath -u "$1"; else printf '%s\n' "$1" | tr '\\' /; fi; }
to_win() { if command -v cygpath >/dev/null 2>&1; then cygpath -w "$1"; else printf '%s\n' "$1"; fi; }

iscc_candidates() {
    for v in 7 6; do
        for base in "/c/Program Files" "/c/Program Files (x86)" "C:/Program Files" "C:/Program Files (x86)"; do
            echo "$base/Inno Setup $v/ISCC.exe"
        done
        if [ -n "${LOCALAPPDATA:-}" ]; then echo "$(to_unix "$LOCALAPPDATA")/Programs/Inno Setup $v/ISCC.exe"; fi
    done
}

find_iscc() {
    if [ -n "${ISCC:-}" ]; then echo "$ISCC"; return 0; fi
    for name in ISCC.exe iscc; do
        if command -v "$name" >/dev/null 2>&1; then command -v "$name"; return 0; fi
    done
    old_ifs=$IFS
    IFS='
'
    for c in $(iscc_candidates); do
        if [ -f "$c" ]; then IFS=$old_ifs; echo "$c"; return 0; fi
    done
    IFS=$old_ifs
    return 1
}

package=0
tag=""
while [ $# -gt 0 ]; do
    case "$1" in
        --package) package=1; shift ;;
        --tag) [ $# -ge 2 ] || die "--tag needs a value"; tag=$2; shift 2 ;;
        -h|--help) sed -n '2,6s/^# \{0,1\}//p' "$0"; exit 0 ;;
        *) die "unknown option: $1" ;;
    esac
done

version=$(sed -n 's/^#define[[:space:]]\{1,\}APP_VERSION[[:space:]]\{1,\}"\([^"]*\)".*/\1/p' src/version.h)
[ -n "$version" ] || die "APP_VERSION not found in src/version.h"
[ -z "$tag" ] || [ "$tag" = "v$version" ] || die "tag $tag does not match src/version.h (v$version)"

for tool in gcc windres make; do
    command -v "$tool" >/dev/null 2>&1 || die "$tool not found. Run this script in MSYS2 UCRT64."
done

make clean
make
echo "WinToolboxLite $version: build/WinToolboxLite.exe"

if [ "$package" -eq 1 ]; then
    iscc=$(find_iscc) || die "Inno Setup 6.3+ not found. Install it or set ISCC=/path/to/ISCC.exe."
    mkdir -p dist
    # MSYS2_ARG_CONV_EXCL keeps MSYS2 from rewriting the /D... switch as a path.
    MSYS2_ARG_CONV_EXCL='*' MSYS_NO_PATHCONV=1 \
        "$iscc" "/DAppVersion=$version" "$(to_win "$(pwd)/installer/WinToolboxLite.iss")"
    installer="dist/WinToolboxLite-Setup-$version.exe"
    [ -f "$installer" ] || die "installer not found at $installer"
    echo "WinToolboxLite $version: $installer"
fi
