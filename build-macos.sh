#!/usr/bin/env bash
# Builds PixelGambit-macos-universal.zip (Apple silicon + Intel) next to this script. Run it on a Mac.
set -euo pipefail
cd "$(dirname "$0")"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"
cmake --build build -j"$(sysctl -n hw.ncpu)"
APP="build/Pixel Gambit.app"; I=build/pixel-gambit.iconset; mkdir -p "$I" "$APP/Contents/Resources"
for s in 16 32 128 256; do
  sips -z $s $s packaging/pixel-gambit.png --out "$I/icon_${s}x${s}.png" >/dev/null
  sips -z $((s * 2)) $((s * 2)) packaging/pixel-gambit.png --out "$I/icon_${s}x${s}@2x.png" >/dev/null
done
iconutil -c icns "$I" -o "$APP/Contents/Resources/pixel-gambit.icns"
strip "$APP/Contents/MacOS/Pixel Gambit"
codesign --force --sign - "$APP"  # ad-hoc: Apple silicon refuses unsigned code. Not notarized.
codesign --verify --strict "$APP"
rm -f PixelGambit-macos-universal.zip
ditto -c -k --keepParent "$APP" PixelGambit-macos-universal.zip
