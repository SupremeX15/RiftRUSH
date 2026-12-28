# Third-Party Notices

RIFT RUSH is built with the following third-party software and assets. Everything else in this repository (game code, documentation, generated textures, sound effects and music) is original work created for this project.

## raylib 5.5

- **Project:** raylib — simple and easy-to-use game programming library (https://www.raylib.com)
- **Author:** Ramon Santamaria (@raysan5) and contributors
- **License:** zlib License
- **Files:** `third_party/raylib/include/*`, `third_party/raylib/lib/raylib.lib`, `third_party/raylib/lib/raylib.dll`, `third_party/raylib/LICENSE`
- **Usage:** statically linked into `bin/Release/RiftRush.exe` (headers + import/library files); the full license text is in `third_party/raylib/LICENSE`.

raylib's only bundled dependencies (GLFW, miniaudio, stb, etc.) are compiled into the official raylib 5.5 MSVC16 release binaries that are vendored here; their permissive licenses are covered by raylib's distribution and license file.

## Fonts

- **Orbitron** (Matt McInerney) — `assets/fonts/Orbitron-Black.ttf`, `Orbitron-Bold.ttf`
- **Rajdhani** (Indian Type Foundry) — `assets/fonts/Rajdhani-Regular.ttf`, `Rajdhani-Medium.ttf`, `Rajdhani-SemiBold.ttf`, `Rajdhani-Bold.ttf`
- **License:** SIL Open Font License, Version 1.1 — full texts in `assets/fonts/OFL-Orbitron.txt` and `assets/fonts/OFL-Rajdhani.txt`.
- **Usage:** loaded at runtime for the UI, HUD and in-world pixel-perfect UI text.

## Generated assets

- **Textures** (`assets/textures/*.png`, 25 files) — procedurally painted by `scripts/generate_textures.py` using Python, Pillow and numpy. No third-party artwork is included.
- **Audio** (`assets/audio/*.wav` — 21 effects; `*.ogg` — 3 music loops) — procedurally synthesised by `scripts/generate_audio.py` using Python and numpy, with OGG Vorbis encoding via FFmpeg/libvorbis. No third-party recordings, samples or melodies are included.

## Development tools (not redistributed)

- Visual Studio 2022 / MSVC build tools (Microsoft) — used to build the game.
- Python 3, Pillow, numpy, FFmpeg — used only to generate the committed assets.
