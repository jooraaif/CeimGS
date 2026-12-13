# CeimGS — build and play guide

CeimGS is a native Windows port of the Apple IIgs version of Rastan (1987), built on a reconstructed C11 engine. The goal is to preserve the original game’s graphics, controls, levels, combat, enemies, progression and sound while providing a maintainable modern application.

The game is playable, including the reconstructed round progression, title and attract screens, and high-score persistence. Fidelity work is ongoing. The original Apple IIgs release remains the reference for game behavior.

## Build and play

Requirements: Windows 10 x64, Visual Studio 2026 with Desktop development with C++ and CMake 4.2+ (Visual Studio 18 2026 generator). Local portable core builds use CMake 3.25+ and Ninja. Building the optional Asset Manager also requires Python 3 with Tkinter and PyInstaller.

From PowerShell in the repository root:

```powershell
cmake --preset vs2026-x64
cmake --build --preset vs2026-release
ctest --preset vs2026-release -V
```

Debug uses `vs2026-debug` for the build and CTest commands. Both use the same configured solution under `out/build/vs2026-x64`, with separate configuration output folders. Visual Studio can also open the repository root and select the CMake preset. The approved root `CeimGS.ico` is discovered by the existing CMake code.

To build both production applications explicitly:

```powershell
cmake --build --preset vs2026-release --target CeimGSBoth
```

Release outputs are `out/build/vs2026-x64/Release/CeimGS.exe` and `out/build/vs2026-x64/Release/CeimGS-AssetManager.exe`. Debug outputs are in `Debug/`. Normal builds do not package the Asset Manager or require Python. Keep any previous installation and its private resources, settings and high scores. Use the Asset Manager to prepare or verify the new game folder, and deliberately carry over your own saved settings/scores if desired. Never commit original resources.

Local regression testing is enabled in all presets. For the two additional original-resource tests, configure using your own private resource directory containing RASTAN/ and MAPS/ (do not commit that path):

```powershell
cmake --preset vs2026-x64 -DRASTAN_ORIGINAL_RESOURCE_DIR="D:/path/to/private/game"
cmake --build --preset vs2026-release
ctest --preset vs2026-release -V
```

Use `-DRASTAN_ORIGINAL_RESOURCE_DIR=` to clear the cached path. Local Linux/Ninja core verification uses `cmake --preset host-release`, `cmake --build --preset host-release`, and `ctest --preset host-release -V` (or `host-debug`). The native Windows EXE is Windows-only. No tests are automatically run on GitHub. Retain strict compiler warnings and local playtesting.

Original game data is required and is not supplied. The game expects the original `RASTAN/` and `MAPS/` resource directories under its current working directory, or under a resource root specified at launch.

See the [Asset Manager guide](tools/README_ASSET_MANAGER.md) for disk formats and command-line preparation.

## Controls

Function-key groups: F1–F4 information, input and sound; F5–F8 gameplay; F9–F12 graphics. F6 hot-swaps Original or Enhanced gameplay in the current level.

| Key | Action |
| --- | --- |
| 1 / 2 | Start one-player / two-player game |
| K / J | Select keyboard / joystick |
| Arrow keys or WASD | Move |
| Space | Jump |
| Ctrl or Z | Attack |
| P | Pause |
| M | Toggle music |
| F1 | Function-key help |
| F2 | Keyboard controls |
| F3 | Joystick controls |
| F4 | Sound mode and volume |
| F5 | Cheat information; successful typed cheats play the existing SFX |
| F6 | Gameplay mode: O Original / E Enhanced (enemy personalities and wing animation) |
| F7 | Toggle native caption ticker (on-screen feedback) |
| F8 | Toggle auto-fire (on-screen feedback) |
| F9 | Decrease integer scale in any display mode |
| F10 | Increase integer scale in any display mode |
| F11 | Toggle camera presentation (on-screen feedback) |
| F12 | Presentation mode: O original / E enhanced (60 FPS target) |
| Esc | Quit menu (frontend: Y exits, N/Esc cancels; gameplay: T title, W Windows, R/Esc returns) |
| Alt+Enter | Toggle fullscreen |

The native Windows title bar shows FPS, game updates and scrolling controls when the ticker (F7) is enabled. It is hidden in borderless fullscreen. F1/F2/F3/F4/F5/F6/F12 pause the scene; press the same key or Escape to close, or another menu key to switch. Closing any of these menus (or cancelling quit) preserves an explicit P pause. F7/F8/F11 toggle during play or manual pause, with feedback above PAUSED; modal panels retain exclusive input. Auto-fire, camera, sound and ticker preferences persist in CeimGS.ini.

F6 saves the preference as `GameplayEnhanced` in CeimGS.ini (default 0) and immediately updates the live player game at the paused menu boundary, without restarting the level. The menu displays active mode only. Attract demos always run Original; changes during a demo affect the saved player preference only. Enhanced mode adds 42 personality variants across nine enemy families: Winged Man, Green Warrior, Mantis, Sword Warrior, Skeleton Warrior, Harpie, Serpent Lady and Goat Man (five each), plus Kemmler (two). Winged Man and Harpie have animated wings in pursuit. The enhanced cliff leap and descending sword attack belong exclusively to Green Pursuers. Bosses retain original behavior in both modes. Native maximum speed, collision, damage and authored attack sequences remain unchanged; Enhanced personalities can vary when an attack is admitted. Switch back to Original to compare during the same encounter. Both modes use the same high-score table. Any game started or switched to Enhanced receives a final diamond name marker, even after returning to Original; the existing score file and ranking rules are retained. Up to nine name characters plus marker, or ten characters for an Original-only game.

The shared display scale is a consecutive integer multiple of 320×200 (1× default), saved as WindowScale in CeimGS.ini. F9/F10 step down/up in restored, maximized or fullscreen mode with a 1.5-second notice. A restored window resizes; maximized and borderless fullscreen windows remain in their current mode and center the selected viewport on black margins. Each mode limits the effective scale to its available area; a temporary clamp does not overwrite the saved preference. Mouse-edge snapping remains available and explicitly selects a new tier. F9/F10 also work during manual pause, with feedback above PAUSED; modal panels retain exclusive input. Alt+Enter changes display mode, not the selected scale.

F12 changes only the presentation scheduler. Original retains the existing Win32 timer; enhanced targets 60 FPS using a high-resolution waitable timer when supported. Both retain 20 game updates/s and the independent F11 camera choice. The selected mode persists as PresentationEnhanced in CeimGS.ini (default original). Actual FPS is measured, not guaranteed; missed render deadlines are skipped, not replayed. F12 also offers W - ANIMATED WATER ON/OFF (WaterAnimation in CeimGS.ini, default off). It uses the active original gameplay palette on selected waterfall cells in Levels 1A, 3A and 4A only, before actors are drawn; with Original camera the current sample is used. Menus/pause display the native still image. F3 offers S - SWAP ATTACK / JUMP, which reverses joystick buttons 1 and 2, updates the displayed mapping, and persists as JoystickSwap in CeimGS.ini (default off). Keyboard controls, directional controls, Start/Pause and Quit/Cancel are unchanged.

During the final ending animation, press Enter or the joystick's currently mapped Attack button to skip directly to the existing game-over/score sequence. A fresh press is required; held Attack and autofire do not skip. Start/Pause, Escape and F3 button swapping retain their existing behavior. The game-over and high-score/name-entry handling remain unchanged.


## Source layout

- `apple_iigs/src/` — reconstructed original game engine.
- `ceimgs/` — production application, integration and tests.
- `platform/` — platform support.
- `ceimgs/tools/` — original-resource preparation and Asset Manager.

The root CMake project is the production build. With testing enabled, CTest registers resource-independent production regressions; setting `RASTAN_ORIGINAL_RESOURCE_DIR` adds two original-resource regressions.

Settings use `CeimGS.ini` with section `[CeimGS]`. To migrate from an older RastanWin installation, copy the old INI under the new name and change its section header. Original resource names and high scores are unchanged.

## Local diagnostics

Routine development traces are disabled by default. To enable them for a troubleshooting session, set an environment variable to `1` before launching CeimGS from that PowerShell session: `CEIMGS_TRACE_HOST` (caption and progression), `CEIMGS_TRACE_BAT_TIMING` (bat timing overlay/log), `CEIMGS_TRACE_ENCOUNTERS` or `CEIMGS_TRACE_TERRAIN` (bounded encounter/terrain reports). Remove the variable afterwards, for example `Remove-Item Env:CEIMGS_TRACE_HOST`. Audio stereo tracing is a separate build option, `CEIMGS_DOC_STEREO_TRACE`, off by default. Actual original-execution failures still produce `CeimGS-runtime-error.txt` and a visible error; caption timer failures can still produce `CeimGS-caption.txt`. Diagnostics are local and must not be included in a distribution package.

## Legal and attribution

This is an independent, unofficial reconstruction project, not endorsed by the original game's rights holders. Rastan and its original game content belong to their respective rights holders. Original commercial game media are not part of this repository and must be obtained separately.

The source is currently maintained in a private development repository. See [CeimGS — Legal and Copyright Notice](../LEGAL.md) for the agreed non-commercial preservation policy and current licensing position. No public licence is granted for the reconstructed engine as a whole. See [third-party notices](../THIRD_PARTY_NOTICES.md). Distribution eligibility and actual package contents remain under review; existing attribution in the source is preserved.
