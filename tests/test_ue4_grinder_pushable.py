"""Grain Grinder (G1-G3) and pushable (P1 + P2) edits (ue4_override, study-grain-grinder-pushables-fix.md): same
length, one match each in the live copies. Real-file checks need the game files (defaults below, or
GOW3_TEST_GAME_0100 / GOW3_TEST_GAME_0102) and are skipped elsewhere."""
import os
import unittest
from pathlib import Path

import paths  # noqa: F401
import ue4_override as uo

GAMES = {'01.00': os.environ.get('GOW3_TEST_GAME_0100', r'C:\Users\Ty\MediEvil\Game Files\CUSA11227'),
         '01.02': os.environ.get('GOW3_TEST_GAME_0102', r'E:\MediEvil\CUSA11227-0102')}


def have(version):
    return (Path(GAMES[version]) / 'eboot.bin').exists()


class GrinderPushableTest(unittest.TestCase):
    def test_same_length(self):
        for old, new, count in uo.GRINDER_EDITS + uo.PUSHABLE_EDITS:
            self.assertEqual(len(old), len(new))
            self.assertEqual(count, 1)
        # the 60 FPS target is in G1
        self.assertIn(bytes.fromhex('1e00007042'), uo.GRINDER_EDITS[0][1])

    def test_grinder_0102_live_copy(self):
        if not have('01.02'):
            self.skipTest('no 01.02 game files')
        game = Path(GAMES['01.02'])
        files = uo.grinder_files(game)
        uexp = files[f'OVERBITE/Content/{uo.GRINDER}.uexp']
        original = uo.read_file(game, uo.GRINDER + '.uexp', uo.GRINDER_PAK)
        self.assertEqual(len(uexp), len(original))
        self.assertNotEqual(uexp, original)
        self.assertEqual(files[f'OVERBITE/Content/{uo.GRINDER}.uasset'],
                         uo.read_file(game, uo.GRINDER + '.uasset', uo.GRINDER_PAK))
        # the old 01.00 copy in pakchunk1 does not match (read_file without a pak returns it first)
        with self.assertRaises(ValueError):
            uo.apply_edits(uo.GRINDER, uo.read_file(game, uo.GRINDER + '.uexp'), uo.GRINDER_EDITS)

    def test_grinder_0100_not_available(self):
        if not have('01.00'):
            self.skipTest('no 01.00 game files')
        with self.assertRaises((ValueError, FileNotFoundError)):
            uo.grinder_files(Path(GAMES['01.00']))

    def test_pushable_both_builds(self):
        found = 0
        for version, game in GAMES.items():
            if not have(version):
                continue
            with self.subTest(version=version):
                original = uo.read_file(Path(game), uo.PUSHABLE)
                edited = uo.edited_asset(Path(game), uo.PUSHABLE, uo.PUSHABLE_EDITS)
                self.assertEqual(len(edited), len(original))
                self.assertNotEqual(edited, original)
                found += 1
        if not found:
            self.skipTest('no game files')


if __name__ == '__main__':
    unittest.main()
