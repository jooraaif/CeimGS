#!/usr/bin/env python3
# CeimGS - ProDOS extraction regression tests
#
# Exercise disk parsing, extraction and validation using synthetic filesystem data.
# See LEGAL.md for copyright and licensing information.

"""Synthetic ProDOS filesystem checks; no commercial Rastan bytes included."""

import contextlib
import io
from pathlib import Path
import struct
import tempfile
import unittest

from extract_prodos_assets import DiskError, ProDOSImage, extract


def name_entry(name, storage, key=0, size=0):
    n = name.encode('ascii')
    assert 1 <= len(n) <= 15
    entry = bytearray(39)
    entry[0] = (storage << 4) | len(n)
    entry[1:1+len(n)] = n
    struct.pack_into('<H', entry, 17, key)
    struct.pack_into('<H', entry, 19, (size + 511)//512)
    entry[21:24] = size.to_bytes(3, 'little')
    return entry


def test_image(volume='VOLUMEA', *, different=False):
    """ProDOS block-order image exercising seedling, sapling and tree data."""
    blocks = [bytearray(512) for _ in range(330)]
    root = blocks[2]
    root[4:43] = name_entry(volume, 15)
    root[4+31] = 39
    root[4+32] = 13
    struct.pack_into('<H', root, 4+37, len(blocks))
    root[4+39:4+78] = name_entry('RASTAN.SYSTEM', 1, 18, 5)
    blocks[18][:5] = b'SYST' + (b'B' if different else b'A')
    root[4+78:4+117] = name_entry('RASTAN', 13, 3)
    rdir = blocks[3]
    rdir[4:43] = name_entry('RASTAN', 14)
    rdir[4+39:4+78] = name_entry('RASTAN1', 2, 19, 700)
    # ProDOS sapling index pointers use separate low and high tables.
    blocks[19][0], blocks[19][256] = 20, 0
    blocks[19][1], blocks[19][257] = 21, 0
    blocks[20][:] = b'A' * 512
    blocks[21][:] = b'B' * 512
    rdir[4+78:4+117] = name_entry('RNDASHPDATA', 3, 29, 131073)
    # Tree master index -> two sapling indices, 257 data blocks total.
    blocks[29][0] = 30
    blocks[29][1] = 31
    for i in range(257):
        idx = 30 if i < 256 else 31
        j = i % 256
        number = 40 + i
        blocks[idx][j] = number & 0xFF
        blocks[idx][256 + j] = number >> 8
        blocks[number][:] = bytes([i % 251]) * 512
    rdir[4+117:4+156] = name_entry('HIGHSCORES', 1, 22, 4)
    blocks[22][:4] = b'SAVE'
    # Root PRODOS and irrelevant desktop items intentionally filtered.
    root[4+117:4+156] = name_entry('PRODOS', 1, 23, 3)
    blocks[23][:3] = b'OS!'
    return b''.join(blocks)


class ProDOSTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.base = Path(self.tmp.name)
        self.raw = self.base/'disk.po'
        self.raw.write_bytes(test_image())

    def image(self):
        return ProDOSImage(self.raw)

    def run_extract(self, images, *, out=None, verify=False, overwrite=False,
                    include_scores=False, list_only=False, manifest=None):
        with contextlib.redirect_stdout(io.StringIO()):
            return extract(images, out, list_only=list_only, verify=verify,
                           overwrite=overwrite, include_highscores=include_scores,
                           manifest=manifest)

    def test_seedling_sapling_tree_and_highscore_protection(self):
        image = self.image()
        self.assertEqual(image.volume, 'VOLUMEA')
        out = self.base/'Original'
        counts = self.run_extract([image], out=out)
        self.assertEqual(counts['files'], 3)
        self.assertEqual((out/'RASTAN.SYSTEM').read_bytes(), b'SYSTA')
        self.assertEqual((out/'RASTAN'/'RASTAN1').read_bytes(), b'A'*512+b'B'*188)
        whole = (out/'RASTAN'/'RNDASHPDATA').read_bytes()
        self.assertEqual(len(whole), 131073)
        self.assertEqual(whole[0], 0)
        self.assertEqual(whole[255*512], 255 % 251)
        self.assertEqual(whole[256*512], 256 % 251)
        self.assertFalse((out/'RASTAN'/'HIGHSCORES').exists())
        self.assertFalse((out/'PRODOS').exists())
        verified = self.run_extract([image], out=out, verify=True)
        self.assertEqual(verified['verified'], 3)
        (out/'RASTAN'/'RASTAN1').write_bytes(b'bad')
        with self.assertRaisesRegex(DiskError, 'verification failed'):
            self.run_extract([image], out=out, verify=True)
        with self.assertRaisesRegex(DiskError, 'conflicting existing'):
            self.run_extract([image], out=out)
        self.run_extract([image], out=out, overwrite=True)
        self.assertEqual((out/'RASTAN'/'RASTAN1').read_bytes(), b'A'*512+b'B'*188)

    def test_highscore_preservation_and_include_switch(self):
        image = self.image()
        out = self.base/'Original'
        saved = out/'RASTAN'/'HIGHSCORES'
        saved.parent.mkdir(parents=True)
        saved.write_bytes(b'PLAYER SAVED SCORES')
        self.run_extract([image], out=out, overwrite=True)
        self.assertEqual(saved.read_bytes(), b'PLAYER SAVED SCORES')
        with self.assertRaisesRegex(DiskError, 'conflicting existing'):
            self.run_extract([image], out=out, include_scores=True)
        self.run_extract([image], out=out, include_scores=True, overwrite=True)
        self.assertEqual(saved.read_bytes(), b'SAVE')

    def test_2img_wrapper_and_rejection_of_wrong_format(self):
        raw = self.raw.read_bytes()
        hdr = bytearray(64)
        hdr[:4] = b'2IMG'
        struct.pack_into('<H', hdr, 8, 64)
        struct.pack_into('<I', hdr, 12, 1)
        struct.pack_into('<I', hdr, 20, len(raw)//512)
        struct.pack_into('<II', hdr, 24, 64, len(raw))
        img = self.base/'disk.2mg'
        img.write_bytes(hdr+raw)
        self.assertEqual(ProDOSImage(img).num_blocks, 330)
        struct.pack_into('<I', hdr, 12, 0)
        img.write_bytes(hdr+raw)
        with self.assertRaisesRegex(DiskError, 'require ProDOS-order'):
            ProDOSImage(img)
        struct.pack_into('<I', hdr, 12, 1)
        img.write_bytes(hdr+raw[:-1])
        with self.assertRaisesRegex(DiskError, 'invalid/truncated'):
            ProDOSImage(img)

    def test_duplicate_game_file_must_not_silently_select_other_disk(self):
        second = self.base/'diskB.po'
        second.write_bytes(test_image('VOLUMEB', different=True))
        out = self.base/'Original'
        with self.assertRaisesRegex(DiskError, 'different bytes for RASTAN.SYSTEM'):
            self.run_extract([self.image(), ProDOSImage(second)], out=out)
        self.assertFalse(out.exists())

    def test_existing_game_root_keeps_apple_desktop_and_analysis_sidecars(self):
        image = self.image()
        game_root = self.base/'GameFolder'
        extras = {
            'CeimGS.exe': b'untouched executable',
            'PRODOS': b'Apple IIgs boot system',
            'RASTAN.ICONS': b'Apple desktop icon metadata',
            'RASTAN/FINDER.DATA': b'Finder notes',
            'MAPS/FINDER.DATA': b'map folder Finder notes',
            'ICONS/FINDER.DATA': b'icon folder Finder notes',
            'RASTAN/RASTAN1.decoded': b'analysis data',
            'RASTAN/RASTSHPDATA.decoded': b'analysis data',
            'RASTAN/HIGHSCORES': b'operator score file',
        }
        for relative, content in extras.items():
            target = game_root/relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(content)

        extracted = self.run_extract([image], out=game_root)
        self.assertEqual(extracted['files'], 3)
        self.assertEqual((game_root/'RASTAN.SYSTEM').read_bytes(), b'SYSTA')
        verified = self.run_extract([image], out=game_root, verify=True)
        self.assertEqual(verified['verified'], 3)
        for relative, content in extras.items():
            self.assertEqual((game_root/relative).read_bytes(), content,
                             msg=f'extraction touched auxiliary file {relative}')

    def test_manifest_and_idempotence(self):
        out = self.base/'Original'
        manifest = self.base/'provenance.json'
        image = self.image()
        self.run_extract([image], out=out, manifest=manifest)
        original = manifest.read_bytes()
        second = self.run_extract([image], out=out, manifest=manifest)
        self.assertEqual(second['unchanged'], 3)
        self.assertEqual(manifest.read_bytes(), original)
        self.assertIn(b'RASTAN.SYSTEM', original)

    def test_output_path_must_not_traverse_symlink(self):
        image = self.image()
        out = self.base/'Original'
        out.mkdir()
        try:
            (out/'RASTAN').symlink_to(self.base, target_is_directory=True)
        except (OSError, NotImplementedError):
            self.skipTest('symlinks unsupported here')
        with self.assertRaisesRegex(DiskError, 'traverses symlink'):
            self.run_extract([image], out=out)


if __name__ == '__main__':
    unittest.main()