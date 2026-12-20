# Pixel Gambit

Voxel chess in crisp pixel art, with 25 over-the-top capture animations. Made for CachyOS / Arch Linux, shipped as a single AppImage.

![The board](docs/board.png)

| | |
|---|---|
| ![Abducted](docs/abducted.png) | ![Tsunami](docs/tsunami.png) |
| ![Deep freeze](docs/freeze.png) | ![Tutorial](docs/tutorial.png) |

## Play

Download `PixelGambit-x86_64.AppImage` from [Releases](../../releases/latest), then:

```sh
chmod +x PixelGambit-x86_64.AppImage
./PixelGambit-x86_64.AppImage
```

It needs a 64-bit Linux system with OpenGL 3.3. The AppImage is built on a current CachyOS install, so older
distributions may have too old a glibc; build from source there.

## Features

- Every piece is a real 3D voxel model that breaks into its own cubes when captured
- 25 capture animations, dealt from a shuffled deck: meteors, UFOs, portals, a tsunami...
- Play the computer (four levels), a friend on the same PC, or watch the computer play itself
- **Remorse Chess** mode: capturing makes a piece guilty, so it can't capture or give check until a friendly bishop
  moves next to it
- 16 interactive lessons for beginners
- Original chiptune music that reacts to the game; all sound and graphics are generated in code
- Options for fullscreen, window size, pixel size and volume, remembered in `~/.config/pixel-gambit/settings.ini`

## Controls

| Input | Action |
|---|---|
| Left click | select / move; during an animation: skip it |
| Right drag, arrow keys, wheel | orbit / zoom |
| U / F / C | undo / flip board / cinematic camera |
| P / M / N | pixel size / mute everything / music on-off |
| F11 / O / Esc | fullscreen / options / menu |

## Build

Needs a C++20 compiler, CMake, and the X11 and OpenGL development headers. raylib 5.5 is downloaded and
checksum-verified automatically.

```sh
./build-appimage.sh      # makes PixelGambit-x86_64.AppImage
```

Or just the program: `cmake -S . -B build && cmake --build build`, then run `build/pixel-gambit`.

Tests: `build/selftest` checks the chess rules and the computer player, `build/pixel-gambit --soak` plays full games, and
`build/pixel-gambit --shots DIR` exercises and renders every animation, lesson and menu.

## Credits

- Built with [raylib](https://www.raylib.com) (zlib licence)
- Remorse Chess was popularised by Bardelo Bardalini; edge-case rules follow
  [nabous.dev](https://nabous.dev/lab/remorse-chess/)
- Written with [Claude Code](https://claude.com/claude-code)

## Licence

[MIT](LICENSE). raylib, which is linked into the AppImage, is under the zlib licence.
