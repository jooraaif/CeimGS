# CeimGS Asset Manager

A small desktop application to prepare a private CeimGS installation from
original Apple IIgs disks A/B (`.2mg`, `.2img`, or ProDOS-order `.po`). It is
**a graphical front end for the ProDOS extractor**. The GUI delegates
all reading, output preflight, exact-byte extraction and verification to
`extract_prodos_assets.py` through `asset_manager_core.py`.

## Build both applications in Visual Studio 2026

Open the repository **root folder** in Visual Studio 2026 (CMake 4.2+) and select the
`vs2026-x64` configure preset with Release for normal play or Debug for debugging. The root `CMakeLists.txt` exposes
three independent Windows build targets:

| CMake target | What it produces |
| --- | --- |
| `CeimGS` | Native C game EXE only (existing normal workflow; no Python required) |
| `CeimGSAssetManager` | Standalone GUI EXE using the existing Python/PyInstaller script |
| `CeimGSBoth` | Both EXEs, side by side in the **same selected CMake build directory** |

Select `CeimGSBoth` in Visual Studio's **CMake Targets View** and build
that target. With the `vs2026-release` build preset, the
resulting executables are:

```text
out/build/vs2026-x64/Release/CeimGS.exe
out/build/vs2026-x64/Release/CeimGS-AssetManager.exe
```

Equivalent PowerShell command from the repo root after CMake configuration:

```powershell
cmake --preset vs2026-x64
cmake --build --preset vs2026-release --target CeimGSBoth
```

A normal **Build All** or build of `CeimGS` remains independent of Python,
PyInstaller, internet access and the Asset Manager. The **combined target is
deliberately opt-in**. If it is not shown in Visual Studio, reconfigure CMake.
It is only defined on Windows hosts. The script runs its existing Python test
suite before packaging and may need internet access for the first PyInstaller
install. Both EXEs are separate applications; the C game never embeds Python.

**Incremental packaging:** CMake tracks the generated
`CeimGS-AssetManager.exe` as an output. After one successful
`CeimGSBoth` or `CeimGSAssetManager` build, a second unchanged build
**skips PyInstaller entirely**. It repackages only if the EXE is absent or
one of its Python source files, extractor, tests or PowerShell packaging
script changes. Rebuilding native `CeimGS` alone does not force the
Asset Manager to repackage. The explicit `CeimGSBoth` target remains
available; **Build All is intentionally unchanged**. This only applies
when packaging via CMake; running the PowerShell script directly always
requests packaging.

When invoked directly (outside CMake), the pre-existing PowerShell script
still writes to `out/asset-manager/CeimGS-AssetManager.exe` by default.
CMake sets its new `-OutputDirectory` argument to the native game's actual
build output directory. The build is designed not to bundle original game assets in either
EXE; actual package contents require independent inspection. Use the Asset Manager to prepare a private runtime resource root.

## Windows application

If you have a locally built `CeimGS-AssetManager.exe`,
place it next to `CeimGS.exe` and double-click it. No Python installation is
needed. Alternatively, generate your own executable from the repository root:

```powershell
powershell -ExecutionPolicy Bypass -File ceimgs/tools/build_asset_manager.ps1
```

This uses a local Python 3 interpreter and a private build virtual environment,
installs PyInstaller 6.x, runs the standard-library tests, and produces:

    out/asset-manager/CeimGS-AssetManager.exe

For branded local builds, place `CeimGS.ico` in the repository root (or pass `-IconFile` to the packaging script). The same artwork is embedded in the EXE and available to the Tk window. The existing default icon fallback applies if no artwork is supplied.

Python's **Tkinter** Windows component must be available on the build PC.
For source-only execution (no packaging), run:

```powershell
py -3 ceimgs/tools/asset_manager_gui.py
```

## Workflow

1. Browse for the original **Disk A** and **Disk B** image files.
2. Choose your **CeimGS game folder** (normally the directory containing
   `CeimGS.exe`). You can alternatively select a separate `Original/` folder.
3. Choose **Inspect disks** to list included game files and checksums without
   writing.
4. Choose **Extract resources** to copy exact packed/raw files into the selected
   folder. A confirmation dialog shows the target directory. Matching files are
   kept unchanged; a mismatch is rejected unless you intentionally enable
   replacement and explicitly confirm it in a second dialog.
5. Choose **Verify files** to compare prepared resource files byte-for-byte
   against the selected disk images; verification never writes anything.
6. Optionally select **Launch CeimGS** to run the executable with the selected
   directory as both its working directory and explicit resource-root argument.

`HIGHSCORES` is **always excluded** by the GUI, including when overwriting is
explicitly selected. Apple IIgs Finder, `PRODOS`, `RASTAN.ICONS`, and `*.decoded`
sidecar files are never altered. The originals are not LZW-unpacked into the
game directory; CeimGS decodes the chosen packed streams at runtime.

The GUI requires an image with `RASTAN.SYSTEM` for Disk A and `MAPS/RND1A.MAP`
for Disk B. This prevents accidentally selecting the same, swapped or unrelated
images. The EXE is intended to contain no original commercial game media; actual distribution packages require separate inspection. This tool prepares local resources only; it does not prove that the game
is fully faithful or legal to distribute with commercial assets.

## Testing

Run all extractor and asset-manager tests without commercial disks:

```powershell
py -3 -m unittest discover -s ceimgs/tools -p "test_*.py" -v
```

The GUI imports in a headless Python environment, and controller/extractor tests
run without creating a desktop window. **Windows launch, file-picker behavior,
window rendering, packaged-EXE execution and real CeimGS gameplay acceptance
require actual local operator tests**.