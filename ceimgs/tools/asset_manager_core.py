# CeimGS - Asset Manager controller
#
# Coordinate explicit resource inspection, extraction and verification requests.
# See LEGAL.md for copyright and licensing information.

"""Non-visual controller for the CeimGS Asset Manager.

This layer is deliberately thin: the existing M5.01 ProDOS extractor retains
sole ownership of file selection, exact-byte extraction and overwrite safety.
No original game assets or alternate compression routines are bundled here.
"""

from __future__ import annotations

from contextlib import redirect_stdout
from dataclasses import dataclass
from io import StringIO
from pathlib import Path
from typing import Dict, Optional

from extract_prodos_assets import DiskError, ProDOSImage, extract

OPERATIONS = ("inspect", "extract", "verify")


@dataclass(frozen=True)
class Result:
    operation: str
    summary: str
    log: str
    counts: Dict[str, int]
    destination: Optional[Path]


def run_operation(disk_a: str, disk_b: str, destination: str,
                  operation: str, *, overwrite: bool = False) -> Result:
    """Run an explicit user-requested action; never include HIGHSCORES.

    This is synchronous by design. The Tk GUI runs it on a worker thread and
    marshals *all* Tk updates back to the main event loop via a queue.
    """
    if operation not in OPERATIONS:
        raise ValueError(f"Unknown action: {operation}")
    if not disk_a.strip() or not disk_b.strip():
        raise DiskError("Choose both original Apple IIgs disks A and B.")
    a = Path(disk_a).expanduser().resolve()
    b = Path(disk_b).expanduser().resolve()
    if a == b:
        raise DiskError("Disk A and Disk B must be different image files.")
    images = [ProDOSImage(a), ProDOSImage(b)]
    a_entries = {entry.path.upper() for entry in images[0].entries()}
    b_entries = {entry.path.upper() for entry in images[1].entries()}
    if "RASTAN.SYSTEM" not in a_entries:
        raise DiskError("Disk A is not the expected Rastan game disk (RASTAN.SYSTEM missing).")
    if "MAPS/RND1A.MAP" not in b_entries:
        raise DiskError("Disk B is not the expected Rastan game disk (MAPS/RND1A.MAP missing).")

    output: Optional[Path] = None
    if operation != "inspect":
        if not destination.strip():
            raise DiskError("Choose the game resource folder before extracting or verifying.")
        output = Path(destination).expanduser().resolve()
        if output == output.parent:
            raise DiskError("Choose a game folder, not a filesystem drive root.")
    if operation != "extract" and overwrite:
        raise DiskError("Overwrite is supported only during extraction.")

    log = StringIO()
    with redirect_stdout(log):
        result = extract(images, output,
                         list_only=operation == "inspect",
                         verify=operation == "verify",
                         overwrite=overwrite,
                         include_highscores=False,
                         manifest=None)
    files = result["files"]
    if operation == "inspect":
        summary = f"Found {files} game resource files on disks A and B."
    elif operation == "extract":
        summary = (f"Prepared {files} files: {result['written']} written, "
                   f"{result['unchanged']} already identical.")
    else:
        summary = f"Verified {result['verified']} of {files} files against original disk bytes."
    return Result(operation, summary, log.getvalue(), result, output)