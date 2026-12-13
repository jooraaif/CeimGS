# Original Apple IIgs disk-image preparation for CeimGS

**Windows GUI available:** `CeimGS-AssetManager.exe` provides Disk A/B browsing,
resource inspection, extraction, verification, saved-score protection and an
optional button to launch CeimGS. To build it locally, run
`ceimgs/tools/build_asset_manager.ps1` on Windows. See
[the Asset Manager guide](README_ASSET_MANAGER.md). The Python CLI below remains
supported for automated workflows.

From the repository root with Python 3.9+, prepare resources directly beside
a locally installed `CeimGS.exe` (preferred when the EXE uses the same working directory):

```powershell
py -3 ceimgs/tools/extract_prodos_assets.py "C:\Disks\RastanA.2mg" "C:\Disks\RastanB.2mg" --out "C:\CeimGS"
py -3 ceimgs/tools/extract_prodos_assets.py "C:\Disks\RastanA.2mg" "C:\Disks\RastanB.2mg" --out "C:\CeimGS" --verify
```

This produces `C:\CeimGS\RASTAN.SYSTEM`, `C:\CeimGS\RASTAN\...`
and `C:\CeimGS\MAPS\...`. Start `CeimGS.exe` from that directory,
or explicitly supply `C:\CeimGS` as the resource-directory argument.
Without an argument the executable uses `.` (the **current working directory**),
not automatically its own path. For a separate assets folder, use
`--out "C:\CeimGS\Original"` and start `CeimGS.exe "Original"`.

Only game resources are extracted. Existing `FINDER.DATA` (in `RASTAN`, `MAPS`,
`ICONS`), `RASTAN.ICONS` and `PRODOS` are not needed by the Windows loader;
existing files with these names are left untouched. `RASTAN/HIGHSCORES`
is optional but must survive upgrades. The tool excludes it by default, even
with `--overwrite`. `RASTAN1.decoded`, `RASTAN2.decoded` and
`RASTSHPDATA.decoded` are research sidecars, not CeimGS inputs.

The tool extracts exact original **packed** game resources, not decoded graphics.
Never commit original disk images or extracted resources. Use the Asset Manager guide for the graphical workflow.

Run the synthetic ProDOS regression without any commercial images:

```powershell
py -3 -m unittest discover -s ceimgs/tools -p test_extract_prodos_assets.py -v
```
