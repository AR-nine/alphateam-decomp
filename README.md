# alphateam-decomp

[По-русски](README.ru.md) · [Contributing](CONTRIBUTING.md) · [Format notes (RU)](docs/FORMATS.md)

An independent C++17 project exploring the file formats and runtime of **LEGO Alpha Team (Windows, 2000)**. Its first working tool is an SDL2 and OpenGL wireframe viewer. It reads data directly from your own copy of the game.

**Status — early prototype.** On Windows x64, the viewer loads 12 objects from `M1010.PUZ` and draws 1,878 triangles from `E1010.FIN`. Press Space or click anywhere to signal the panel. Two markers change color as the signal reaches the door. This tests a proposed interpretation of the level properties. The full puzzle simulation, character models, animation, materials and menus remain unfinished.

## Build and test without game files

Use a C++17 compiler with filesystem support, CMake 3.20+ and Python 3.11+. Run commands from the repository root.

```sh
cmake -S . -B build/core -DDESKTOP=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
python -m unittest discover -s tests
```

These tests create synthetic archives and a two-object puzzle. To run the optional five-second integration test, configure with `-DGAME_DATA=/absolute/path/to/extracted_game` and rebuild.

## Supply game data locally

If you already have the game archives, point the viewer at their directory. The default scene needs `Etc.pac`, `Fin.pac`, `Map.pac` and `Audio.pac`. Keep game data outside Git.

To extract the tested InstallShield 6 edition, copy the contents of your disc into `iso/` so that `iso/data1.hdr`, `iso/data1.cab` and `iso/data2.cab` are present. Use an empty output directory. The extractor is specific to this disc layout and overwrites matching output files.

```sh
python tools/extract.py
python tools/pack.py
```

The extractor writes `extracted_game/` and verifies the CAB payloads. It does not run the installer. For optional asset validation and static PE inspection, install Pillow in a virtual environment and run the following commands with the disc folder still present.

```sh
python -m pip install -r requirements.txt
python tools/validate.py
python tools/inspect_pe.py
```

Validation exports local WAV and text files under `build/assets/`. Generated reports under `docs/` are ignored.

## Windows x64 viewer

Extract these three packages under `build/sdk/`. Keep the top-level directory names shown below.

| Package | Expected folder |
| --- | --- |
| [w64devkit x64 2.12.1](https://github.com/skeeto/w64devkit/releases/tag/v2.12.1) | `w64devkit/` |
| [SDL2 MinGW development archive](https://www.libsdl.org/release/SDL2-devel-2.32.10-mingw.zip) | `SDL2-2.32.10/` |
| [SDL2_mixer MinGW development archive](https://www.libsdl.org/projects/SDL_mixer/release/SDL2_mixer-devel-2.8.2-mingw.zip) | `SDL2_mixer-2.8.2/` |

In PowerShell, run the following commands. Use `-SdkRoot` to point at an existing SDK directory. Omit `-GameData` to compile and run synthetic tests only.

```powershell
./tools/build-windows.ps1 -GameData ./extracted_game
./build/windows/alpha.exe ./extracted_game M1010.PUZ
```

## Desktop build with CMake

Install the SDL2 and SDL2_mixer development packages with CMake configuration files, plus OpenGL development libraries. On Ubuntu 24.04, use `libsdl2-dev libsdl2-mixer-dev libgl-dev`. The viewer needs an OpenGL 3.3 Core context.

```sh
cmake -S . -B build/desktop -DDESKTOP=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/desktop --config Release
./build/desktop/alpha ./extracted_game M1010.PUZ
```

Arrow keys pan the view. Space, left click or controller A activates the panel. Esc exits. To exercise the same data loaders without a window, run `alpha --headless ./extracted_game`. The default test runs 300 ticks at 60 Hz and checks the goal.

## Project scope

- `src/engine/` parses puzzle records, advances signals and reads ordinary NiTriShape geometry.
- `src/hal/` handles files, PACK archives, input, audio and OpenGL. No original game DLL is loaded.
- `tools/` contains Python inspection tools, a Windows build helper and an experimental ARM probe.
- [Design notes (RU)](DECISIONS.md) record assumptions and known limitations. The implementation is based on format inspection and static analysis. No formal two-team clean-room process was used.

The [MIT license](LICENSE) applies to the original project code. Game files, artwork, audio, trademarks and third-party dependencies belong to their respective owners. This is an unofficial project with no affiliation to the LEGO Group. Do not upload game content to this repository.
