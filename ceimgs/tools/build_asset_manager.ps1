# CeimGS - Asset Manager packaging
#
# Build the standalone Windows Asset Manager using PyInstaller.
# See LEGAL.md for copyright and licensing information.

# Build a standalone Windows GUI executable with PyInstaller.
# No game disk files are embedded or copied into the executable.
param(
    [string]$PythonLauncher = 'py',
    [string]$OutputDirectory = '',
    [string]$IconFile = ''
)
$ErrorActionPreference = 'Stop'
$tools = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = (Resolve-Path (Join-Path $tools '../..')).Path
if ([string]::IsNullOrWhiteSpace($IconFile)) {
    $localIcon = Join-Path $root 'CeimGS.ico'
    if (Test-Path -LiteralPath $localIcon -PathType Leaf) { $IconFile = $localIcon }
}
$iconArgs = @()
if (-not [string]::IsNullOrWhiteSpace($IconFile)) {
    if (-not (Test-Path -LiteralPath $IconFile -PathType Leaf)) { throw "Icon file missing: $IconFile" }
    $IconFile = (Resolve-Path -LiteralPath $IconFile).Path
    $iconArgs = @('--icon', $IconFile, '--add-data', "$IconFile;branding")
}
$venv = Join-Path $root 'build/asset-manager-venv'
$python = Join-Path $venv 'Scripts/python.exe'

if (-not (Test-Path $python)) {
    if ($PythonLauncher -eq 'py') {
        & py -3 -m venv $venv
    } else {
        & $PythonLauncher -m venv $venv
    }
    if ($LASTEXITCODE -ne 0) { throw 'Unable to create Python virtual environment' }
}
& $python -m pip install --disable-pip-version-check 'pyinstaller>=6,<7'
if ($LASTEXITCODE -ne 0) { throw 'PyInstaller installation failed' }

# Python's standard-library Tkinter is required. Test before producing EXE.
# Avoid embedded double quotes in -c: Windows PowerShell 5.1 can strip
# them when forwarding native arguments, producing an invalid Python command.
# A non-zero exit here indicates a real import failure, not a syntax typo.
& $python -c 'import tkinter; import _tkinter; print(tkinter.TkVersion)'
if ($LASTEXITCODE -ne 0) {
    throw 'Python Tkinter import check failed. Verify the Python installation includes Tcl/Tk.'
}
& $python -m unittest discover -s $tools -p 'test_*.py' -v
if ($LASTEXITCODE -ne 0) { throw 'Asset Manager regression tests failed' }

$work = Join-Path $root 'build/asset-manager-pyinstaller'
$spec = Join-Path $root 'build'
# When invoked from CMake, write beside the actual CeimGS target.
# Direct PowerShell builds keep the historical standalone output location.
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $dist = Join-Path $root 'out/asset-manager'
} else {
    $dist = [System.IO.Path]::GetFullPath($OutputDirectory)
}
& $python -m PyInstaller --clean --noconfirm --onefile --windowed `
    --name 'CeimGS-AssetManager' @iconArgs `
    --paths $tools --workpath $work --specpath $spec --distpath $dist `
    (Join-Path $tools 'asset_manager_gui.py')
if ($LASTEXITCODE -ne 0) { throw 'PyInstaller failed' }
$exe = Join-Path $dist 'CeimGS-AssetManager.exe'
if (-not (Test-Path $exe)) { throw "Expected Windows application missing: $exe" }
Write-Host "Built: $exe"
Write-Host 'Original commercial game resources were NOT embedded.'