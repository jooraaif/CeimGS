#!/usr/bin/env python3
# CeimGS - Asset Manager regression tests
#
# Exercise resource operations and controller behavior with synthetic disks.
# See LEGAL.md for copyright and licensing information.

"""Headless Asset Manager tests using synthetic ProDOS disks only."""

import tempfile
from pathlib import Path
import unittest
from unittest.mock import patch

from asset_manager_core import run_operation
from asset_manager_gui import AssetManager, suggested_destination
from extract_prodos_assets import DiskError
from test_extract_prodos_assets import name_entry, test_image


def make_disk_b() -> bytes:
    blocks = [bytearray(test_image()[i:i + 512]) for i in range(0, 330 * 512, 512)]
    root = blocks[2]
    root[4 + 39 * 4:4 + 39 * 5] = name_entry('MAPS', 13, 4)
    directory = blocks[4]
    directory[4:43] = name_entry('MAPS', 14)
    directory[4 + 39:4 + 78] = name_entry('RND1A.MAP', 1, 5, 6)
    blocks[5][:6] = b'MAPHEX'
    return b''.join(blocks)


class AssetManagerCoreTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.folder = Path(self.tmp.name)
        self.disk_a = self.folder / 'A.po'
        self.disk_b = self.folder / 'B.po'
        self.destination = self.folder / 'Game'
        self.disk_a.write_bytes(test_image())
        self.disk_b.write_bytes(make_disk_b())

    def run_action(self, action, *, dest=None, overwrite=False, disk_a=None, disk_b=None):
        return run_operation(str(disk_a or self.disk_a), str(disk_b or self.disk_b),
                             str(dest if dest is not None else self.destination),
                             action, overwrite=overwrite)

    def test_inspect_never_writes(self):
        result = self.run_action('inspect', dest='')
        self.assertEqual(result.counts['files'], 4)
        self.assertIn('RASTAN/RASTAN1', result.log)
        self.assertIn('MAPS/RND1A.MAP', result.log)
        self.assertFalse(self.destination.exists())

    def test_extract_then_verify_uses_existing_m501_owner(self):
        self.destination.mkdir()
        scores = self.destination / 'RASTAN' / 'HIGHSCORES'
        scores.parent.mkdir()
        scores.write_bytes(b'USER SCORES')
        result = self.run_action('extract')
        self.assertEqual(result.counts['written'], 4)
        self.assertEqual((self.destination / 'MAPS' / 'RND1A.MAP').read_bytes(), b'MAPHEX')
        self.assertEqual(scores.read_bytes(), b'USER SCORES')
        verified = self.run_action('verify')
        self.assertEqual(verified.counts['verified'], 4)
        self.assertEqual(scores.read_bytes(), b'USER SCORES')

    def test_conflict_requires_explicit_overwrite_and_preserves_scores(self):
        self.run_action('extract')
        resource = self.destination / 'MAPS' / 'RND1A.MAP'
        resource.write_bytes(b'OTHER MAP')
        scores = self.destination / 'RASTAN' / 'HIGHSCORES'
        scores.write_bytes(b'CUSTOM SCORES')
        with self.assertRaisesRegex(DiskError, 'conflicting existing'):
            self.run_action('extract')
        self.assertEqual(resource.read_bytes(), b'OTHER MAP')
        with self.assertRaisesRegex(DiskError, 'verification failed'):
            self.run_action('verify')
        result = self.run_action('extract', overwrite=True)
        self.assertEqual(result.counts['written'], 1)
        self.assertEqual(resource.read_bytes(), b'MAPHEX')
        self.assertEqual(scores.read_bytes(), b'CUSTOM SCORES')

    def test_reject_swapped_disks(self):
        with self.assertRaisesRegex(DiskError, 'MAPS/RND1A.MAP missing'):
            self.run_action('inspect', disk_a=self.disk_b, disk_b=self.disk_a)

    def test_reject_same_disk_and_missing_path(self):
        with self.assertRaisesRegex(DiskError, 'different image files'):
            self.run_action('inspect', disk_a=self.disk_a, disk_b=self.disk_a)
        with self.assertRaisesRegex(DiskError, 'Choose both'):
            run_operation('', str(self.disk_b), '', 'inspect')
        with self.assertRaisesRegex(DiskError, 'Choose the game resource folder'):
            run_operation(str(self.disk_a), str(self.disk_b), '', 'verify')

    def test_reject_invalid_actions_and_unsafe_overwrite(self):
        with self.assertRaisesRegex(ValueError, 'Unknown action'):
            self.run_action('delete')
        with self.assertRaisesRegex(DiskError, 'only during extraction'):
            self.run_action('verify', overwrite=True)
        with self.assertRaisesRegex(DiskError, 'not a filesystem drive root'):
            self.run_action('verify', dest=Path(self.folder.anchor))

    def test_default_destination_only_when_exe_is_present(self):
        with patch('asset_manager_gui.sys.frozen', False, create=True), patch(
                'asset_manager_gui.Path.cwd', return_value=self.folder):
            self.assertEqual(suggested_destination(), '')
            (self.folder / 'RastanWin.exe').write_bytes(b'old executable')
            self.assertEqual(suggested_destination(), '')
            (self.folder / 'CeimGS.exe').write_bytes(b'test executable')
            self.assertEqual(Path(suggested_destination()), self.folder)

    def test_launch_uses_ceimgs_executable_and_resource_root(self):
        from types import SimpleNamespace
        from unittest.mock import Mock
        self.destination.mkdir()
        exe = self.destination / 'CeimGS.exe'
        exe.write_bytes(b'test executable')
        manager = SimpleNamespace(destination=Mock(), root=None)
        manager.destination.get.return_value = str(self.destination)
        with patch('asset_manager_gui.subprocess.Popen') as launch:
            AssetManager._launch_game(manager)
            launch.assert_called_once_with([str(exe), str(self.destination)],
                                           cwd=str(self.destination), close_fds=True)


if __name__ == '__main__':
    unittest.main()