#!/bin/bash
# Build the Cbrowse Windows release: Cbrowse.exe launcher, Cbrowse-Setup.exe
# self-extracting installer and a portable ZIP.
#
# Requirements: MinGW-w64 GCC/windres, unzip, python3, curl (only if the
# XULRunner runtime archive must be downloaded).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/build"
CACHE="$ROOT/cache"
VERSION="0.1.0"
XR_VERSION="6.6.0.1"
XR_ZIP="${XR_WIN_ZIP:-$CACHE/xulrunner-$XR_VERSION.win64.zip}"
XR_URL="ftp://ftp.palemoon.org/xulrunner/releases/$XR_VERSION/runtime/xulrunner-$XR_VERSION.win64.zip"
CC="${CC:-x86_64-w64-mingw32-gcc}"
WINDRES="${WINDRES:-x86_64-w64-mingw32-windres}"

mkdir -p "$BUILD" "$CACHE"

if [ ! -f "$XR_ZIP" ]; then
  echo ">> Downloading XULRunner $XR_VERSION runtime..."
  for i in 1 2 3 4 5 6 7 8; do
    curl -L -C - --ftp-method nocwd -o "$XR_ZIP" "$XR_URL" && break || true
  done
  test -s "$XR_ZIP"
fi

echo ">> Building launcher Cbrowse.exe"
rm -f "$BUILD/launcher.res" "$BUILD/Cbrowse.exe"
( cd "$ROOT/src" && "$WINDRES" launcher.rc -O coff -o "$BUILD/launcher.res" )
"$CC" -O2 -municode -mwindows -Wall -Wextra -o "$BUILD/Cbrowse.exe" \
  "$ROOT/src/launcher.c" "$BUILD/launcher.res" \
  -lshlwapi -lole32 -luuid -lshell32 -ladvapi32 -luser32 -lgdi32

echo ">> Staging payload"
rm -rf "$BUILD/payload" "$BUILD/xr-extract"
mkdir -p "$BUILD/payload/runtime" "$BUILD/xr-extract"
unzip -q -o "$XR_ZIP" -d "$BUILD/xr-extract"
if [ -d "$BUILD/xr-extract/xulrunner" ]; then
  XR_DIR="$BUILD/xr-extract/xulrunner"
else
  XR_DIR="$BUILD/xr-extract"
fi
cp -a "$XR_DIR/." "$BUILD/payload/runtime/"
cp -a "$ROOT/app" "$BUILD/payload/app"
cp "$BUILD/Cbrowse.exe" "$BUILD/payload/Cbrowse.exe"
cp "$ROOT/LICENSE" "$BUILD/payload/LICENSE.txt"
cp "$ROOT/THIRD_PARTY_NOTICES.md" "$BUILD/payload/THIRD_PARTY_NOTICES.md"
cp "$ROOT/THIRD_PARTY_XULRUNNER_LICENSE.txt" "$BUILD/payload/THIRD_PARTY_XULRUNNER_LICENSE.txt"
cp "$ROOT/src/third_party/miniz/LICENSE" "$BUILD/payload/LICENSE-miniz.txt"

echo ">> Packing payload ZIP"
python3 "$ROOT/scripts/make_zip.py" "$BUILD/payload" "$BUILD/payload.zip"

echo ">> Building installer Cbrowse-Setup.exe"
rm -f "$BUILD/setup.res" "$BUILD/Cbrowse-Setup.exe"
( cd "$BUILD" && "$WINDRES" "$ROOT/src/setup.rc" -O coff -o setup.res )
"$CC" -O2 -municode -mwindows -Wall -Wextra -I"$ROOT/src" -o "$BUILD/Cbrowse-Setup.exe" \
  "$ROOT/src/setup.c" "$ROOT/src/third_party/miniz/miniz.c" "$BUILD/setup.res" \
  -lshlwapi -lole32 -luuid -lshell32 -ladvapi32 -luser32 -lgdi32

echo ">> Creating portable ZIP"
python3 "$ROOT/scripts/make_zip.py" "$BUILD/payload" "$BUILD/Cbrowse-$VERSION-win64-portable.zip"

echo ">> Done:"
ls -lh "$BUILD/Cbrowse.exe" "$BUILD/Cbrowse-Setup.exe" "$BUILD/Cbrowse-$VERSION-win64-portable.zip"
