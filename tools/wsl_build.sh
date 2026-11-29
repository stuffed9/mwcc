#!/bin/bash
# Build this checkout in WSL: mirror the sources into a Linux-side directory (the build is much faster there than on
# /mnt/c), build the compiler, and optionally copy the exe to a Windows directory.
#
# usage (from Windows): wsl -d Ubuntu -- bash "/mnt/c/.../refs/mwcc-stuffed9/tools/wsl_build.sh" [copy-to-dir]
# environment: MWCC_BUILD_DIR (default ~/mwcc), MWCC_VERSION (default GC_1_2_5)
#
# The mirror is only a build directory: edit and commit in this checkout, not there.
# A modified compiler links with "SHA-1 is not ..." and ninja reports a failure; the exe is still written.
# ninja and unshield come from ~/mwcc-deps if they aren't installed (apt download + dpkg -x, no root needed).
set -u
SRC="$(cd "$(dirname "$0")/.." && pwd)"
DST="${MWCC_BUILD_DIR:-$HOME/mwcc}"
VERSION="${MWCC_VERSION:-GC_1_2_5}"
export PATH="$HOME/mwcc-deps/root/usr/bin:$PATH"
export LD_LIBRARY_PATH="$HOME/mwcc-deps/root/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

mkdir -p "$DST"
# Files that .gitignore lists (build outputs, downloads, ninja state) are neither copied nor deleted.
rsync -a --delete --exclude .git --filter=':- .gitignore' "$SRC/" "$DST/"
cd "$DST"
if [ ! -f build.ninja ] || ! grep -q "$VERSION" build.ninja; then
    python3 configure.py --version "$VERSION" || exit 1
fi
EXE="$DST/build/$VERSION/mwcceppc.exe"
rm -f "$EXE"  # so that a failed compile does not leave the previous exe looking like a fresh build
ninja "build/$VERSION/mwcceppc.exe" 2>&1 | grep -v "tools/link.py" | grep -E "rror|arning|MWCC|LINK|SHA-1|bytes, not|^#"
[ -f "$EXE" ] || { echo "no exe built"; exit 1; }
echo "built: $EXE ($(stat -c %s "$EXE") bytes)"
if [ $# -ge 1 ]; then
    cp "$EXE" "$1/" && echo "copied to $1"
fi
