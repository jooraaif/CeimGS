#!/usr/bin/env python3
# CeimGS - ProDOS resource extraction
#
# Inspect disk images and extract selected original resource files without conversion.
# See LEGAL.md for copyright and licensing information.

"""Extract exact ProDOS file bytes from Apple IIgs 2IMG/PO disk images.

Designed for CeimGS's private resource directory (either the game root
containing CeimGS.exe, or a separately selected Original/ directory).
Selects RASTAN.SYSTEM, RASTAN.PLAY, RASTAN/*, and MAPS/* from disk A/B.
Compressed RASTAN resources remain packed: production owns decoding.

Formats: .po (512-byte ProDOS-order blocks) and .2mg/.2img with image format 1.
ProDOS storage types: seedling (1), sapling (2), tree (3), subdirectory (D).
Extended (5), DOS-order/nibble formats and non-ProDOS volumes are rejected.

No third-party libraries. Python 3.9+.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import sys
import tempfile
from dataclasses import dataclass
from typing import Dict, Iterable, List, Optional, Tuple

BLOCK = 512
NAME_RE = re.compile(r"[A-Z0-9][A-Z0-9.]*\Z")


class DiskError(ValueError):
    """Image is not a supported/consistent ProDOS volume."""


def _u16(buf: bytes, pos: int) -> int:
    return buf[pos] | (buf[pos + 1] << 8)


def _u24(buf: bytes, pos: int) -> int:
    return buf[pos] | (buf[pos + 1] << 8) | (buf[pos + 2] << 16)


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


@dataclass(frozen=True)
class Entry:
    path: str
    storage: int
    file_type: int
    key_block: int
    blocks_used: int
    eof: int
    aux_type: int


class ProDOSImage:
    def __init__(self, path: Path):
        self.path = Path(path)
        self.original = self.path.read_bytes()
        original = self.original
        if original.startswith(b"2IMG"):
            if len(original) < 64:
                raise DiskError(f"{path}: truncated 2IMG header")
            header_len = _u16(original, 8)
            image_format = struct.unpack_from("<I", original, 12)[0]
            blocks = struct.unpack_from("<I", original, 20)[0]
            start, length = struct.unpack_from("<II", original, 24)
            if header_len < 64 or start < header_len:
                raise DiskError(f"{path}: invalid 2IMG data/header offset")
            if image_format != 1:
                raise DiskError(f"{path}: 2IMG format {image_format}, require ProDOS-order format 1")
            if not length:
                length = blocks * BLOCK
            if start + length > len(original) or length % BLOCK or not length:
                raise DiskError(f"{path}: invalid/truncated 2IMG disk extent")
            if blocks and length != blocks * BLOCK:
                raise DiskError(f"{path}: 2IMG block count and data length disagree")
            self.data = original[start:start + length]
            self.image_format = "2IMG / ProDOS-order"
        else:
            if len(original) < BLOCK * 3 or len(original) % BLOCK:
                raise DiskError(f"{path}: raw image is not a whole number of 512-byte blocks")
            self.data = original
            self.image_format = "raw ProDOS-order"
        self.num_blocks = len(self.data) // BLOCK
        self.image_sha256 = sha256(original)
        self.volume = self._validate_volume()

    def block(self, number: int) -> bytes:
        if not (0 < number < self.num_blocks):
            raise DiskError(f"{self.path}: invalid block {number} / {self.num_blocks}")
        off = number * BLOCK
        return self.data[off:off + BLOCK]

    def _validate_volume(self) -> str:
        if self.num_blocks < 7:
            raise DiskError(f"{self.path}: too few ProDOS blocks")
        b = self.block(2)
        header = b[4:43]
        if header[0] >> 4 != 0xF or not (1 <= header[0] & 15 <= 15):
            raise DiskError(f"{self.path}: missing ProDOS volume directory in block 2")
        if header[0x1F] != 39 or header[0x20] != 13:
            raise DiskError(f"{self.path}: nonstandard ProDOS directory entry geometry")
        total = _u16(header, 0x25)
        if total and total > self.num_blocks:
            raise DiskError(f"{self.path}: volume claims {total} blocks, image has {self.num_blocks}")
        name = self._name(header)
        return name

    @staticmethod
    def _name(raw: bytes) -> str:
        n = raw[0] & 15
        if not 1 <= n <= 15:
            raise DiskError(f"invalid ProDOS name length {n}")
        name = raw[1:1 + n].decode("ascii", errors="strict")
        if name in (".", "..") or not NAME_RE.fullmatch(name):
            raise DiskError(f"unsafe/nonstandard ProDOS filename {name!r}")
        return name

    def entries(self) -> List[Entry]:
        result: List[Entry] = []
        occupied_paths: set[str] = set()
        directory_blocks: set[int] = set()

        def visit(directory_key: int, parent: str, depth: int) -> None:
            if depth > 16:
                raise DiskError(f"{self.path}: excessive directory depth")
            key = directory_key
            local: set[int] = set()
            first = True
            while key:
                if key in local or key in directory_blocks:
                    raise DiskError(f"{self.path}: directory block loop/reuse at {key}")
                local.add(key)
                directory_blocks.add(key)
                b = self.block(key)
                expected_header = 0xF if (first and directory_key == 2) else 0xE
                if first and (b[4] >> 4) != expected_header:
                    raise DiskError(f"{self.path}: wrong directory header at block {key}")
                for slot in range(1 if first else 0, 13):
                    off = 4 + 39 * slot
                    raw = b[off:off + 39]
                    storage = raw[0] >> 4
                    if not storage:
                        continue
                    if storage in (0xE, 0xF):
                        raise DiskError(f"{self.path}: unexpected nested directory header at {key}:{slot}")
                    name = self._name(raw)
                    fullname = parent + name
                    if fullname.casefold() in occupied_paths:
                        raise DiskError(f"{self.path}: duplicate ProDOS path {fullname}")
                    occupied_paths.add(fullname.casefold())
                    entry = Entry(
                        path=fullname,
                        storage=storage,
                        file_type=raw[16],
                        key_block=_u16(raw, 17),
                        blocks_used=_u16(raw, 19),
                        eof=_u24(raw, 21),
                        aux_type=_u16(raw, 31),
                    )
                    if storage == 0xD:
                        if entry.key_block == 0:
                            raise DiskError(f"{self.path}: directory {fullname} has no key block")
                        visit(entry.key_block, fullname + "/", depth + 1)
                    elif storage in (1, 2, 3):
                        result.append(entry)
                    else:
                        raise DiskError(f"{self.path}: unsupported ProDOS storage type 0x{storage:X} for {fullname}")
                key = _u16(b, 2)
                first = False

        visit(2, "", 0)
        return result

    def read_file(self, entry: Entry) -> bytes:
        if entry.storage not in (1, 2, 3):
            raise DiskError(f"{self.path}: {entry.path} isn't a regular ProDOS file")
        count = (entry.eof + BLOCK - 1) // BLOCK
        limit = (1, 256, 65536)[entry.storage - 1]
        if count > limit or entry.eof > self.num_blocks * BLOCK * 4:
            raise DiskError(f"{self.path}: {entry.path} invalid EOF {entry.eof}")
        if not count:
            return b""

        def ptr(index_block: int, slot: int) -> int:
            if index_block == 0:
                return 0
            b = self.block(index_block)
            return b[slot] | (b[slot + 256] << 8)

        output = bytearray()
        for i in range(count):
            if entry.storage == 1:
                data_block = entry.key_block
            elif entry.storage == 2:
                data_block = ptr(entry.key_block, i)
            else:
                index_block = ptr(entry.key_block, i // 256)
                data_block = ptr(index_block, i % 256)
            output.extend(self.block(data_block) if data_block else b"\x00" * BLOCK)
        return bytes(output[:entry.eof])


def _safe_destination(root: Path, relative: str) -> Path:
    parts = relative.split("/")
    for component in parts:
        if not NAME_RE.fullmatch(component) or component in (".", ".."):
            raise DiskError(f"invalid extraction path {relative!r}")
    target = root.joinpath(*parts)
    # Never write through symlinked directories or an existing symlink target.
    current = root
    if current.is_symlink():
        raise DiskError(f"output root is a symlink: {root}")
    for part in parts:
        current = current / part
        if current.is_symlink():
            raise DiskError(f"output path traverses symlink: {current}")
    return target


def _atomic_write(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    name: Optional[str] = None
    try:
        with tempfile.NamedTemporaryFile(prefix=".rastan-", dir=str(path.parent), delete=False) as f:
            name = f.name
            f.write(data)
        os.replace(name, path)
    finally:
        if name and os.path.exists(name):
            os.unlink(name)


def extract(images: List[ProDOSImage], output: Optional[Path], *, list_only: bool,
            verify: bool, overwrite: bool, include_highscores: bool,
            manifest: Optional[Path] = None) -> Dict[str, int]:
    if not images:
        raise DiskError("at least one image is required")
    if not list_only and output is None:
        raise DiskError("--out is required unless --list is selected")
    if output is not None:
        output = Path(output)
        if output.exists() and not output.is_dir():
            raise DiskError(f"not a directory: {output}")

    selected: Dict[str, Tuple[ProDOSImage, Entry, bytes]] = {}
    excluded = 0
    excluded_non_game = 0
    for disk in images:
        print(f"{disk.path.name}: /{disk.volume}, {disk.num_blocks} blocks, {disk.image_format}")
        for entry in disk.entries():
            upper = entry.path.upper()
            # System PRODOS and Finder/desktop files can occur on both volumes
            # with different bytes. CeimGS needs the game's logical files,
            # not either disk's bootloader or desktop metadata.
            if not (upper in ("RASTAN.PLAY", "RASTAN.SYSTEM")
                    or upper.startswith("RASTAN/")
                    or upper.startswith("MAPS/")) or upper.endswith("/FINDER.DATA"):
                excluded_non_game += 1
                continue
            if upper == "RASTAN/HIGHSCORES" and not include_highscores:
                excluded += 1
                continue
            data = disk.read_file(entry)
            previous = selected.get(entry.path.casefold())
            if previous is not None:
                if previous[2] != data:
                    raise DiskError(f"different bytes for {entry.path}: {previous[0].path} vs {disk.path}")
                continue
            selected[entry.path.casefold()] = (disk, entry, data)

    items = sorted(selected.values(), key=lambda item: item[1].path)
    counts = dict(files=len(items), written=0, unchanged=0, verified=0,
                  excluded_scores=excluded, excluded_non_game=excluded_non_game)
    if list_only:
        for disk, entry, data in items:
            print(f"{entry.path:<29} {entry.eof:>8} bytes  {sha256(data)}  {disk.path.name}")
        print(f"Listed {len(items)} game files; skipped {excluded_non_game} system/desktop files "
              f"and {excluded} saved score file(s)")
        return counts

    assert output is not None
    # Preflight entire selection before writing anything. A failed operation
    # must not silently mix incompatible disk-image versions in an old root.
    actions = []
    for disk, entry, data in items:
        target = _safe_destination(output, entry.path)
        if target.exists():
            if not target.is_file():
                raise DiskError(f"target is not a regular file: {target}")
            actual = target.read_bytes()
            if actual == data:
                action = "verified" if verify else "unchanged"
            elif verify:
                raise DiskError(f"verification failed: {target}")
            elif not overwrite:
                raise DiskError(f"conflicting existing file: {target} (use --overwrite deliberately)")
            else:
                action = "write"
        elif verify:
            raise DiskError(f"missing file for verification: {target}")
        else:
            action = "write"
        actions.append((target, data, action))

    if not verify and manifest is not None:
        manifest = Path(manifest)
        if manifest.is_symlink():
            raise DiskError(f"manifest destination is a symlink: {manifest}")
        # Avoid distributing image metadata in the game-resource root by default.
        metadata = {
            "format": "rastan-prodos-extract-1",
            "images": [{"name": d.path.name, "sha256": d.image_sha256, "volume": d.volume}
                       for d in images],
            "files": [{"path": e.path, "size": len(data), "sha256": sha256(data),
                       "image": disk.path.name, "prodos_file_type": e.file_type,
                       "prodos_aux_type": e.aux_type} for disk, e, data in items],
            "highscores_skipped": not include_highscores,
        }
        manifest_bytes = (json.dumps(metadata, indent=2, sort_keys=True) + "\n").encode("utf-8")
        if manifest.exists() and manifest.read_bytes() != manifest_bytes and not overwrite:
            raise DiskError(f"conflicting manifest: {manifest} (use --overwrite)")
    for target, data, action in actions:
        if action == "write":
            _atomic_write(target, data)
            counts["written"] += 1
        elif action == "unchanged":
            counts["unchanged"] += 1
        else:
            counts["verified"] += 1
    if not verify and manifest is not None:
        if not manifest.exists() or manifest.read_bytes() != manifest_bytes:
            _atomic_write(manifest, manifest_bytes)
    label = "Verified" if verify else "Extracted"
    print(f"{label}: {counts['files']} files; {counts['written']} written, "
          f"{counts['unchanged']} unchanged, {counts['verified']} verified; "
          f"{excluded} saved score file(s) intentionally skipped; "
          f"{excluded_non_game} system/desktop files excluded")
    return counts


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("images", nargs="+", type=Path, help="Original .2mg/.2img/.po images, usually disk A then B")
    parser.add_argument("--out", type=Path, help="Game resource root containing RASTAN/ and MAPS/ (may be EXE directory or separate Original/); keep private")
    parser.add_argument("--list", action="store_true", help="List all files and hashes without writing")
    parser.add_argument("--verify", action="store_true", help="Verify output files match disk bytes, never writing")
    parser.add_argument("--overwrite", action="store_true", help="Allow replacing differing existing files")
    parser.add_argument("--include-highscores", action="store_true", help="Also extract saved HIGHSCORES (default: protect existing scores)")
    parser.add_argument("--manifest", type=Path, help="Optional JSON extraction provenance report")
    args = parser.parse_args(argv)
    if args.list and args.verify:
        parser.error("--list and --verify are mutually exclusive")
    if args.manifest is not None and (args.list or args.verify):
        parser.error("--manifest applies only to extraction")
    try:
        images = [ProDOSImage(path) for path in args.images]
        extract(images, args.out, list_only=args.list, verify=args.verify,
                overwrite=args.overwrite, include_highscores=args.include_highscores,
                manifest=args.manifest)
    except (DiskError, OSError, UnicodeError) as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())