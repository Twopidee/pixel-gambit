#!/usr/bin/env bash
# Builds PixelGambit-x86_64.AppImage next to this script.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)" --target pixel-gambit
D=build/AppDir; rm -rf "$D"; mkdir -p "$D/usr/bin" "$D/usr/share/applications" "$D/usr/share/icons/hicolor/256x256/apps"
install -m755 build/pixel-gambit "$D/usr/bin/"; strip "$D/usr/bin/pixel-gambit"
[ -f packaging/pixel-gambit.png ] || ./build/pixel-gambit --icon packaging/pixel-gambit.png
cp packaging/pixel-gambit.desktop "$D/"; cp packaging/pixel-gambit.desktop "$D/usr/share/applications/"
cp packaging/pixel-gambit.png "$D/"; cp packaging/pixel-gambit.png "$D/usr/share/icons/hicolor/256x256/apps/"
ln -sf usr/bin/pixel-gambit "$D/AppRun"
T=build/appimagetool; [ -x "$T" ] || { curl -fL -o "$T" https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage; chmod +x "$T"; }
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$T" --no-appstream "$D" build/out.AppImage
mv -f build/out.AppImage PixelGambit-x86_64.AppImage  # safe even while the game is running
