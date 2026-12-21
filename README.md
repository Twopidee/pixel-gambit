# Pixel Gambit

Voxel chess in crisp pixel art, with 25 over-the-top capture animations. For Windows, macOS and Linux.

![The board](docs/board.png)

| | |
|---|---|
| ![Abducted](docs/abducted.png) | ![Tsunami](docs/tsunami.png) |
| ![Deep freeze](docs/freeze.png) | ![Tutorial](docs/tutorial.png) |

## Play

Download the file for your system from [Releases](../../releases/latest). All versions need OpenGL 3.3.

**Windows** (10 or 11, 64-bit): run `PixelGambit-windows-x86_64.exe`; there is nothing to install. It isn't signed, so
SmartScreen may warn about it: choose *More info*, then *Run anyway*.

**macOS** (11 or newer, Apple silicon or Intel): unzip `PixelGambit-macos-universal.zip` and open *Pixel Gambit*. It isn't
notarized by Apple, so macOS blocks the first launch: go to *System Settings > Privacy & Security* and choose *Open Anyway*
(before macOS 15 you can also right-click the app and choose *Open*).

**Linux**: get `PixelGambit-x86_64.AppImage`, then

```sh
chmod +x PixelGambit-x86_64.AppImage
./PixelGambit-x86_64.AppImage
```

The AppImage is built on a current CachyOS install, so older
distributions may have too old a glibc; build from source there.

## Features

- Every piece is a real 3D voxel model that breaks into its own cubes when captured
- 25 capture animations, dealt from a shuffled deck: meteors, UFOs, portals, a tsunami...
- Play the computer (four levels), a friend on the same PC, or watch the computer play itself
- **Remorse Chess** mode: capturing makes a piece guilty, so it can't capture or give check until a friendly bishop
  moves next to it
- 16 interactive lessons for beginners
- Original chiptune music that reacts to the game; all sound and graphics are generated in code
- Options for fullscreen, window size, pixel size and volume, remembered between games
  (`~/.config/pixel-gambit` on Linux, `%APPDATA%\pixel-gambit` on Windows, `~/Library/Application Support/pixel-gambit`
  on macOS)

## Controls

| Input | Action |
|---|---|
| Left click | select / move; during an animation: skip it |
| Right drag, arrow keys, wheel | orbit / zoom |
| U / F / C | undo / flip board / cinematic camera |
| P / M / N | pixel size / mute everything / music on-off |
| F11 or Alt+Enter / O / Esc | fullscreen (Option+Return on a Mac) / options / menu |

## Build

Needs a C++20 compiler and CMake, plus the X11 and OpenGL development headers on Linux or MinGW-w64 (MSYS2) on Windows. raylib 5.5 is downloaded and
checksum-verified automatically.

```sh
./build-appimage.sh      # Linux: makes PixelGambit-x86_64.AppImage
./build-macos.sh         # macOS: makes PixelGambit-macos-universal.zip
```

Or just the program: `cmake -S . -B build && cmake --build build`, then run `build/pixel-gambit`.
The Windows and macOS files are built and tested by [GitHub Actions](.github/workflows/build.yml).

Tests: `./run-tests.sh` runs everything. `build/selftest` checks the chess rules and the computer player, `build/pixel-gambit --soak` plays full games, and
`build/pixel-gambit --shots DIR` exercises and renders every animation, lesson and menu.

## Credits

- Built with [raylib](https://www.raylib.com) (zlib licence)
- Remorse Chess was popularised by Bardelo Bardalini; edge-case rules follow
  [nabous.dev](https://nabous.dev/lab/remorse-chess/)
- Written with [Claude Code](https://claude.com/claude-code)

## Licence

[MIT](LICENSE). raylib, which is linked into the game, is under the zlib licence.
