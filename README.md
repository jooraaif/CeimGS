<div align="center">

<img src="ceimgs-header.svg" alt="CeimGS — An enhanced engine for Apple IIgs Rastan" width="760">

*Preserving the legend since 1990.*

By **Joorah Ferchibirk**

</div>

---

## About CeimGS

**CeimGS** is an independent, fan-made preservation and reconstruction project dedicated to the Apple IIgs edition of *Rastan*.

Its name comes from **Ceim**, the kingdom in Rastan's story. The **GS** suffix pays tribute to the computer for which this particular implementation was created.

The aim is to preserve the original game's technical and artistic heritage through a readable C reconstruction and a faithful modern Windows implementation — retaining its gameplay, graphics, physics, level layouts, enemies, combat and progression, while introducing appropriate platform and presentation improvements.

The original 65C816 game logic has been reconstructed in C11, with the Windows-specific services kept separate from the game engine. CeimGS runs directly on Windows rather than emulating the Apple IIgs. Original graphics, level data, music and sound resources are loaded from files prepared from the two original game disks.

<div align="center">

<img src="ceimgs-showcase.png" alt="CeimGS showcase — Rastan title screen, gameplay and story introduction" width="760">

</div>

## Features

The v1.0 private release candidate includes:

- Reconstructed player movement, combat, enemy behavior, level progression and original game presentation, with the original Apple IIgs release as the behavioral reference.
- Optional Enhanced gameplay with 42 personality variants across nine enemy families, including original-reference personalities. Original boss behavior is retained in both modes; attract demos always use Original gameplay.
- Independent presentation settings, including an optional 60 FPS presentation target, smooth camera and animated waterfalls. These do not change the original gameplay update cadence.
- Native 320 × 200 game image, integer scaling, windowed and borderless fullscreen modes.
- Keyboard and joystick controls, configurable autofire and original or enhanced camera presentation.
- Reconstructed Ensoniq DOC audio playback, with original-style mono and enhanced stereo options and separate music and sound-effect volume controls.
- Persistent high scores and game preferences, stored locally.
- Built-in help, pause and sound menus, optional cheats and a configurable window-caption information ticker.
- A standalone Asset Manager for preparing original resources and launching the game.

CeimGS v1.0 is the first private release candidate, built and playtested on Windows. **64-bit Windows 10 is the only officially supported platform.** Other operating systems are untested and unsupported, but compatibility reports are welcome. The portable engine can also be compiled and regression-tested on Linux; this does not establish support for a complete Linux application.

## Disclaimer and copyright notice

**CeimGS is not affiliated with, authorized, sponsored or endorsed by Taito Corporation, NovaLogic, Apple Inc. or their respective rights holders.**

The reconstructed game logic is derived from the original Apple IIgs implementation. It is not a clean-room rewrite. No ownership of the underlying proprietary game code or intellectual property is claimed.

All rights to the original game, including its code, characters, graphics, music, sound effects and associated materials, remain with their respective rights holders.

No permission to reproduce, modify, distribute or commercially exploit the original proprietary material is granted by this project. A preservation purpose and the absence of bundled game assets do not themselves establish permission to distribute derivative code.

## The preservation philosophy

<div align="center">
Every creative work inherits something from the past. Preservation ensures that it can also contribute something to the future.
</div>

CeimGS is conceived as a tribute to the achievements of the original developers, not as a competitor or an official release.

The original Apple IIgs implementation remains the authority for game behavior. The intention is to understand, document and preserve the engineering behind the game, rather than merely emulate its original hardware.

## Project goals

| Area | Objective |
| --- | --- |
| Fidelity | Preserve original gameplay, combat, physics and progression. |
| Reconstruction | Express the original engine's behavior in readable, maintainable C. |
| Presentation | Retain the native 320 × 200 game image while supporting modern displays. |
| Platform | Provide a standalone Windows application with modern input and window management. |
| Documentation | Explain the reconstruction, installation, controls and enhancements in a future manual. |

## How to run CeimGS

CeimGS runs natively on 64-bit Windows 10. An Apple IIgs emulator is not required.

These instructions describe the private v1.0 release candidate and its installation workflow. Executables are not yet publicly available from this repository.

### Requirements

- `CeimGS.exe` — the game.
- `CeimGS-AssetManager.exe` — the standalone resource preparation utility.
- Lawfully obtained original Apple IIgs Rastan **Disk A** and **Disk B** images, in `.2mg`, `.2img` or ProDOS-order `.po` format.

### Installation and first launch

1. Place both executables in the same folder.
2. Open `CeimGS-AssetManager.exe`.
3. Browse for your original Disk A and Disk B images.
4. Select the game folder containing `CeimGS.exe`.
5. Click **Inspect disks** to check the selected images and their contents.
6. Click **Extract resources** and confirm the destination.
7. Click **Verify files** to check the extracted resources against the selected disk images.
8. Click **Launch CeimGS** to start the game.

After successful preparation, a typical installation looks like this:

```text
CeimGS/
├── CeimGS.exe
├── CeimGS-AssetManager.exe
├── RASTAN.SYSTEM
├── RASTAN/
└── MAPS/
```

The original resource files and directories are prepared from your original disk images. You can subsequently start `CeimGS.exe` directly from this prepared working directory; the Asset Manager is not needed for every launch.

### About the CeimGS Asset Manager

The Asset Manager is a separate graphical utility that prepares and verifies original game resources locally. The packaged Windows application does not require a separate Python installation.

| Function | Description |
| --- | --- |
| Inspect disks | Checks disk identities and lists game files and checksums without writing anything. |
| Extract resources | Copies required packed and raw resource files from the original disk images. |
| Verify files | Compares the prepared files byte-for-byte against the selected disk images without modifying them. |
| Launch CeimGS | Starts the game with the selected resource folder. |

The utility checks that Disk A contains `RASTAN.SYSTEM` and Disk B contains `MAPS/RND1A.MAP`, helping prevent accidental selection of swapped, duplicate or unrelated disks. Existing matching files are preserved. Replacing mismatched files requires an explicit choice and confirmation. The original `HIGHSCORES` file is never extracted or overwritten by the graphical utility.

The Asset Manager does not download original game content, bundle commercial assets or require an Apple IIgs emulator. Original packed resources are decoded by CeimGS at runtime. The original disks must be obtained independently and lawfully; resource verification is not a determination of licensing or distribution rights.

## Controls

| Key | Action |
| --- | --- |
| 1 / 2 | Start a one-player or two-player game |
| Arrow keys / WASD | Move |
| Space | Jump |
| Ctrl / Z | Attack |
| K / J | Select keyboard / joystick |
| P | Pause |
| M | Toggle music |
| F1 | Function-key help |
| F2 / F3 | Keyboard / joystick help |
| F4 | Sound options |
| F5 | Cheat information |
| F6 | Gameplay mode (Original / Enhanced) |
| F7 | Caption ticker |
| F8 | Autofire |
| F9 / F10 | Decrease / increase display scale |
| F11 | Camera presentation (Original / Smooth) |
| F12 | Presentation options and animated waterfalls |
| Alt+Enter | Toggle fullscreen |
| Esc | Quit menu |
| Enter / mapped joystick Attack | Skip the final ending animation |

F6 can switch gameplay modes during a live game without restarting the level. Both modes share one high-score table; any game using Enhanced receives a diamond marker in the score name. F3 offers joystick Attack/Jump swapping. See [Build and play](ceimgs/BUILD_AND_PLAY.md) for detailed controls and settings.

## Building from source

The following describes the private release candidate's build system. A public source release has not been authorized.

### Development requirements

- 64-bit Windows 10.
- Visual Studio with the Desktop development with C++ workload and CMake support (tested with Visual Studio 2026).
- [CMake](https://cmake.org/) 4.2 or newer for the Visual Studio 2026 generator. Portable Linux/Ninja verification uses CMake 3.25 or newer.
- Python 3 with Tkinter and PyInstaller 6.x, only if building the standalone Asset Manager.

The native game is written in C11 and uses the Win32 API for window management, presentation, input and sound. No SDL, Boost, emulator or separate Python runtime is required to build the game itself.

### Visual Studio

1. Open the source root as a folder in Visual Studio.
2. Select the `vs2026-x64` configure preset with Release for normal play or Debug for debugging.
3. Build the appropriate target:

| CMake target | Output |
| --- | --- |
| `CeimGS` | Native game executable |
| `CeimGSAssetManager` | Standalone resource preparation utility |
| `CeimGSBoth` | Both applications in the same build directory |

The optional `CeimGS.ico` artwork can be placed in the source root before configuring CMake.

### Command-line build

From PowerShell in the source root:

```powershell
cmake --preset vs2026-x64
cmake --build --preset vs2026-release --target CeimGSBoth
```

The two executables are produced in `out/build/vs2026-x64/Release/`. Use the Asset Manager workflow above to prepare the original resources before launching the game. Building only the native executable requires the `CeimGS` target instead.

For local regression verification:

```powershell
cmake --build --preset vs2026-release
ctest --preset vs2026-release -V
```

See [Build and play](ceimgs/BUILD_AND_PLAY.md) for Debug, portable Linux and optional private-resource tests, and the [Asset Manager guide](ceimgs/tools/README_ASSET_MANAGER.md) for the standalone utility.

## Source layout

| Directory | Purpose |
| --- | --- |
| `apple_iigs/src/` | Reconstructed C engine |
| `ceimgs/` | Production Windows application and optional enhancements |
| `platform/` | Platform services |
| `ceimgs/tools/` | Asset Manager and local verification utilities |
| `ceimgs/tests/` | Active production regressions |

Local regressions are retained; they are not run automatically on GitHub.

## Documentation

The intended documentation includes a player manual, installation guide, controls and descriptions of CeimGS enhancements. A complete public manual is planned but has not yet been published.

## Bug reports and feature requests

Please use [GitHub Issues](https://github.com/jooraaif/CeimGS/issues) to report problems or suggest improvements. Check existing issues first to avoid duplicates, then choose the [bug report or feature request form](https://github.com/jooraaif/CeimGS/issues/new/choose).

For bug reports, include the CeimGS version (the first release candidate is v1.0), operating system and build, the affected round or screen if applicable, what happened, and the steps needed to reproduce it. Screenshots, short videos and relevant diagnostic logs are helpful. Please do not attach original game disk images, extracted commercial resources, or personal information.

Windows 10 x64 is the only officially supported platform. Reports from other systems are welcome, but compatibility and fixes are not guaranteed. When reporting an apparent gameplay discrepancy, please describe how it differs from the original Apple IIgs version, if known. Authentic original-game behavior is not automatically considered a bug.

## Publication principles

- Non-commercial preservation and research.
- No distribution of original game resource files, graphics, music or sound effects.
- Any eventual playable release would require lawfully obtained original game resources.
- Transparent acknowledgment of the reconstruction methodology, original developers and rights holders.
- No claim of ownership over the underlying proprietary implementation.
- No blanket open-source or source-available license for translated game logic. Independently authored components may be considered separately after provenance review.
- Copyright and distribution questions remain subject to review before any public release. No rights-holder authorization is asserted.
- Prompt cooperation with legitimate rights-holder concerns and requests.

## Project status

This working tree contains the private v1.0 release candidate, including the reconstructed C engine, production application and Asset Manager source. The two Windows applications have been built and tested locally. Original commercial game media are not supplied.

Public visibility and any future distribution are separate decisions. No public release is announced; this working tree is not an approved export or distribution package.

## License

See [CeimGS — Legal and Copyright Notice](LEGAL.md) and [Third-party notices](THIRD_PARTY_NOTICES.md). No public licence is currently granted for the reconstructed engine as a whole; rights-holder permissions, third-party obligations, actual package contents and distribution eligibility remain under review. Do not distribute original game media or extracted resources with the application.

## Acknowledgments

CeimGS recognizes the work of the original Rastan developers, including those responsible for the Apple IIgs adaptation. Their achievements are the foundation and inspiration for this preservation effort.

Reconstruction assisted with ChatGPT

---

<div align="center">

*Reconstructed. Preserved. Reborn.*

</div>
