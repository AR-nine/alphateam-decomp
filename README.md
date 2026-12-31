# alphateam-decomp

## Frame rate

In Settings → Video, turn on **Show FPS** or set **FPS limit** to 20, 24, 30, 40, 60, 90 or Unlimited. The default is 60 with the counter off. Both options are saved in the local profile. VSync and the driver may impose a lower limit. The counter measures presented frames. Simulation runs at 60 Hz, so higher rates may repeat a pose. The AVI intro uses its own media clock.

## Windows campaign verification

See [the verification report in Russian](VERIFY_1TO1_REPORT.md) and the [earlier behavior audit](docs/PARITY_AUDIT.ru.md). All 51 solutions now finish on the same tick after import, minimal edits or rebuilding the layout through planning commands. No untouched or empty campaign layout wins in the 600-tick test. These are engine regression checks, not a comparison against a running copy of the 2000 executable.

Run `ctest --test-dir build/windows --output-on-failure` with game data configured. The restart test uses an isolated temporary profile. For the accelerated desktop run, install Pillow in the Python environment, keep local game data in `../extracted_game`, and run `python tools/verify_route.py` from the repository root with a working OpenGL display and audio device. The script requires a new `build/audit_1to1` directory and creates it automatically. Move any previous album aside first. Use `python tools/verify_route.py --check` to validate an existing album and log. Keep local captures and game data out of Git.

## Perspective camera and contextual tools

The field uses perspective and the original PUZ camera poses. C or the crosshair switches between automatic direction and free orbit. Drag with RMB or Alt + LMB to orbit, drag with MMB to pan, and use the wheel to zoom. Backquote cancels a selection or link.

Click a gadget to open the nearby tool strip. From left to right it turns left, turns right, reverses polarity or turns 180°, starts a connection, and returns the gadget to inventory. Click a valid floor cell to move the selected gadget. Open the inventory with the arrow on the left of the console or a number key. During a run, click a lit portrait to follow that agent. The landscape button restores the free view.

Run `alpha.exe --check-world <data-directory> M1020.PUZ` for the planning, contextual and rotated captures, and `alpha.exe --shots <data-directory> M1020.PUZ` for the solved sequence. Use `alpha.exe --fall-test <data-directory> M1020.PUZ` to capture the original unsolved arrangement at the gap and on the failure screen. Captures are written to the working directory. Use a build directory. See [Iteration 13](ITERATION_13_REPORT.md).


[По-русски](README.ru.md) · [Contributing](CONTRIBUTING.md) · [Format notes (RU)](docs/FORMATS.md)

An independent C++17 project exploring the formats and runtime of **LEGO Alpha Team (Windows, 2000)**. The SDL2 and OpenGL 3.3 prototype loads the original textured environment and actor meshes from your own copy of the game.

## Iteration 12

The window, HUD, briefings and mission picker use display names. Press F3 to see the file ID in play. The original UILAYOUT groups provide the HQ, ten pages of missions, story panels and results. Choose the first card for the illustrated introduction. Click the logo in HQ to replay the AVI. Use the wheel or shoulder buttons to turn pages. Use 1–4 for compounds and 5 for training. Page Up and Page Down during play still browse the whole local catalogue.

The supplied Russian edition uses the filename Locale_en.pac. Russian names come directly from the archive. To use original English strings alongside it, place your English edition's Locale_en.pac in extracted_game/English/. Without that archive the English names are project translations. [Verification and known differences](ITERATION_12_REPORT.md).

## Iteration 11

In HQ, click Dash to start training or the screen to browse missions. Use the wheel to turn the camera. The four icons below the scene also work with a controller. Open Settings with the third icon.

Use 1–3 or LB/RB to switch between Controls, Video and Audio. Click a control and press a key, button or move a stick. Esc cancels capture. Right-click clears a binding or decreases a value. Click the device strip to cycle through live readings. Rescan after connecting a legacy joystick. Windows polls XInput directly, then checks DirectInput and WinMM alongside SDL. The deadzone in the saved profile takes priority during interactive play.

Changes are saved to the local campaign profile in `save.json`. MSAA applies on restart. See the [validation report](ITERATION_11_REPORT.md) for the device routing rules and limitations.

## Iteration 10

The HUD and HQ use the original GUI atlas, portraits, icons and cursor from your own game data. The steel frames and button prompts combine atlas fragments with procedural details. Move the mouse or press a key to restore desktop hints.

Connect a controller before or during play. Use the left stick or D-pad to navigate or aim. The right stick orbits, pressing it recentres, and LT/RT zoom. LB/RB switch tabs, tools or agents. A confirms, picks up or places. B cancels, removes or goes back. X rotates. Y links ports in order or flips the selected tool. Start runs or stops the plan. Back opens the mission browser, where X restarts and Y returns to HQ.

SDL uses the mapped controller path when available. For unmapped devices set `ALPHA_JOY_AXES` (LX, LY, RX, RY, LT, RT) and `ALPHA_JOY_BUTTONS` (A, B, X, Y, Back, Start, LB, RB, LS, RS, Up, Down, Left, Right) before launch. Use comma-separated zero-based indices or -1 to disable a binding. `ALPHA_DEADZONE` defaults to 6500 for both paths. See the [test report](ITERATION_10_REPORT.md).

## Iteration 9

In planning and manual play, the curved arrows cycle level cameras, as do Tab and Shift+Tab. Hold the left mouse button on either middle control and drag. The vertical arrows move the camera forward or backward. The eight arrows turn the view in place. Move the pointer to a screen edge to slide the view.

The crosshair next to Go or C toggles automatic direction. During an automatic run, portraits and Tab select an agent. The landscape button restores the wide shot.

Right-click to centre the view on a point on the board. Drag with RMB or Alt + LMB to orbit. Drag with MMB to pan. Scroll to zoom. WASD or arrows pan, Q/E or comma/period rotate. F or Home restores the overview or follows an agent during a run.

The top bar controls simulation, reset, agent focus, camera and menu. In planning, click Link and select ports in order. Use Flip on a selected device or Cancel to leave linking. Green marks a valid drop, red an occupied spot and yellow an interactive object. The mission browser has episode totals, training (5), wheel scrolling and a clickable scroll track. See [iteration 9](ITERATION_9_REPORT.md).

## Iteration 8

Dash and Teevee now use FIN idle and gesture tracks in HQ. The campaign test clears **51 of 51** missions, up from 39, within 600 ticks per trial using supplied layouts where available. The separate OpenGL check draws 111 scenes including variants. See the [mission breakdown](ITERATION_8_REPORT.md).

Start `alpha` without a mission to play the intro and enter HQ. Passing a PUZ name opens it directly. F3 toggles diagnostic links. Esc opens the mission browser. A star marks a completed campaign mission. Next Mission skips presets and returns to HQ after the finale.

Settings controls master volume (left/right in 5% steps), effects and RU/EN interface language. M toggles background music. Mission text follows the installed localization. A first clear earns one star. Replays, training, presets and automated runs cannot increase the score. The game writes `save.json` in SDL's user preference directory, typically `%APPDATA%/alphateam-decomp/campaign/` on Windows. It stores progress and preferences, not a mid-mission snapshot.

On first launch the game migrates a valid legacy `profile.dat` if `save.json` is missing. The old file is retained. Corrupt or unsupported data disables saving for that session.

### Training

Click Start Mission, then press Space in M0010 to follow the four fixed arrows. For M0020–M0040 hover over each device in order and press L at each port. Link the switch to the lift, the motor to the laser, then in the final lesson the winch through the pulley to the seesaw. Press Space once the connection is ready. Backquote cancels an unfinished connection. These four lessons do not contribute to the 51 campaign stars.

### Streaming intro

Keep `lmiintro.avi` at the root of the extracted data directory. Use FFmpeg 7 shared libraries with the indeo5 decoder enabled. On Windows place `avcodec-61.dll`, `avutil-59.dll`, `swscale-8.dll` and their runtime dependencies (including `swresample-5.dll` for this build) next to alpha.exe. On Linux/macOS install the corresponding shared libraries in the loader search path. No Python conversion or video cache is needed. Missing decoder libraries skip the intro during normal startup. Esc, Space or a left click skips playback.

Run `--intro-test` to decode the entire clip and capture the frame at 20 seconds, `--intro-play` for real-time playback statistics, `--showcase` for menu screenshots, and `--gl-audit` to draw all scenes. Use a build directory for generated screenshots. Run `python tools/campaign.py build/windows/alpha.exe ../extracted_game` from the repository root to check the 51 trials against the regression list.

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

If you already have the game archives, point the viewer at their directory. The default scene needs `Etc.pac`, `Fin.pac`, `Map.pac`, `LMap.pac` and `Audio.pac`. Keep game data outside Git.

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

## Choose a mission

With extracted_game in the working directory or in an ancestor of the executable, run the following commands from the repository root.

```powershell
./build/windows/alpha.exe M1020.PUZ
./build/windows/alpha.exe --tour M1010.PUZ
./build/windows/alpha.exe --audit
```

Use PageUp and PageDown to cycle through the archive. The title bar displays the mission, catalog position and simulation state. Switching discards the current plan. Solution variants follow standard entries. Select an _SOLVED.PUZ directly to play a prepared layout. The tour displays five consecutive scenes. The audit loads the full catalog without a window and runs two 600-tick trials per scene, first from the original layout and then with matching solution gadgets and connectors when available. Its exit status checks loading. Inspect the trial lines for completion.

### Pause and browse

Press Esc to pause or resume. Choose an episode with 1–4 or Left/Right, and use 0 for all 111 files. Select with Up/Down or the wheel, page with PageUp/PageDown and load with Enter or a click. In the menu, R reloads the original layout of the selected game session. Use Quit to exit. Outside the menu, R restores your edited plan.

M toggles local music. The mixer loops BUILD during planning and GO during simulation, using stereo PCM from your Audio.pac. Try `./build/windows/alpha.exe M4060_SOLVED.PUZ` and press Space to see the winch and belt chain.

## Toolbox

Each card represents one unlocked U-series actor. The number after x counts stored copies of that type. A cyan edge marks a deployed item. Select a card to highlight its object. The panel shows nine cards per page. Use NEXT to reach later items.

| Action | Controls |
| --- | --- |
| Select | Card, 1–9 on the current page |
| Place or move | Select, then left-click the floor or press G at the cursor |
| Rotate | Select a gadget and use its curved arrows, R, T or the middle button |
| Store | Press Delete on the selection |
| Cancel selection | Backquote |
| Run or return to planning | Space, R to reset |

To connect devices, point at a source and press L. Press L over each pulley in order, then over a compatible destination. Repeat the same path to disconnect. Backquote cancels the pending path. Dotted lines show electrical connections in cyan, ropes in yellow, belts in orange and completed transfers in green. P reverses the selected supported device.

Placement uses original PUZ anchors plus a 10-unit XY grid on DDEnv collision boxes near 36-unit elevation steps. Occupied positions are rejected. Reset preserves your layout until you switch missions. The HUD displays the filename and phase. Step sounds use a shortened THUD sample. To check local audio metadata and print episode totals, run `python tools/compatibility.py build/windows/alpha.exe ./extracted_game`.

## Play M1010

1. Select a yellow direction tile and click the clockwise arrow. Leave the upper tile pointing down and turn the lower one left. Clicking the wall panel previews the door signal.
2. Press Space, Enter or controller Start to run. The agent follows the tiles, presses the button and waits for the door. The title bar shows the current phase.
3. Press R to return to planning with the tile directions preserved. Arrow keys pan, the wheel zooms and Esc opens the menu.

Run **alpha --headless ./extracted_game M1010.PUZ** for a 300-tick trial using a matching _SOLVED layout when available. Use **--smoke** in place of **--headless** for a five-second graphics check. It writes frame.bmp, run.bmp and finish.bmp in the working directory. Use a build directory for these local screenshots. CTest adds the input and graphical checks when configured with -DGRAPHICS_TESTS=ON and -DGAME_DATA pointing to your files. A live OpenGL display is required.

## Project scope

- `src/engine/` parses puzzle records, advances signals and loads FIN hierarchies, mesh weights, materials and light maps.
- `src/hal/` handles files, PACK archives, input, audio and OpenGL. No original game DLL is loaded.
- `tools/` contains Python inspection tools, a Windows build helper and an experimental ARM probe.
- [Design notes (RU)](DECISIONS.md) record assumptions and known limitations. The implementation is based on format inspection and static analysis. No formal two-team clean-room process was used.

The [MIT license](LICENSE) applies to the original project code. Game files, artwork, audio, trademarks and third-party dependencies belong to their respective owners. This is an unofficial project with no affiliation to the LEGO Group. Do not upload game content to this repository.

### In-engine sequences and camera arrows

The disc contains one identified standalone movie, `lmiintro.avi`. Enter missions through HQ to see the voiced sequences. These use PUZ scenes, FIN animation and speech from `Locale_en.pac`. Esc, Space or left click skips a scene. Leaving HQ idle for 60 seconds starts a demo. Continue after the finale to see the credits.

In planning, click a curved cyan arrow once to cycle to the previous or next authored viewpoint. Holding it keeps the button depressed. Drag the central controls to adjust zoom and orbit. A blocked camera path cuts directly to the destination.

For a short playback check, run `alpha.exe --reel-test <data-directory> M1010.PUZ` in a build directory. This samples the sequence and checks audio startup. It does not verify synchronization throughout. FIN texture cycles follow NiFlipTextures. Lighting, camera transitions and effect timing are reconstructions.

During planning the objective appears with its recorded voice. Click the objective or press F1 to hide it. Press F1 again to replay it. Hover over a gadget or camera button for help. Missing descriptions use the language available on the disc.

### Ogel subtitles and scripted cameras

The local Russian dub can use `extracted_game/OGEL_RU.SUB`. Each Windows-1251 line contains a DDS filename, a start tick at 60 Hz relative to that recording and the caption, separated by spaces. A caption lasts until the next cue or the end of the clip. The transcript stays with the local game data and is excluded from Git. Speech plays without it.

Run `alpha.exe --gl-audit <data-directory>` for a per-scene camera check. The audit samples 19 poses from the planning view to each PUZ mount, including static cuts where environment triangles block travel. It checks projection matrices and end directions. The paths are reconstructed from camera poses, and the checks do not cover every live actor route or prove clear framing in every shot.
