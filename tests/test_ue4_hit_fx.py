"""E1, hit effects once per contact (ue4_override.HIT_FX_ONCE_EDITS, study-sword-hit-effects.md): the edit keeps
the asset's length and matches exactly one place in each game version's BP_WeaponBase.uexp. The real-file checks
need the game files (defaults below, or GOW3_TEST_GAME_0100 / GOW3_TEST_GAME_0102) and are skipped elsewhere."""
import os
import unittest
from pathlib import Path

import paths  # noqa: F401
import ue4_override as uo

GAMES = {'01.00': os.environ.get('GOW3_TEST_GAME_0100', r'C:\Users\Ty\MediEvil\Game Files\CUSA11227'),
         '01.02': os.environ.get('GOW3_TEST_GAME_0102', r'E:\MediEvil\CUSA11227-0102')}


class HitFxOnceTest(unittest.TestCase):
    def test_same_length_variants(self):
        for variants in uo.HIT_FX_ONCE_EDITS:
            for old, new, count in variants:
                self.assertEqual(len(old), len(new))
                self.assertEqual(count, 1)

    def test_synthetic_asset(self):
        old, new, _ = uo.HIT_FX_ONCE_EDITS[0][1]  # the 01.00 variant
        data = b'head' + old + b'tail'
        edited = uo.apply_edits(uo.HIT_FX, data, uo.HIT_FX_ONCE_EDITS)
        self.assertEqual(edited, b'head' + new + b'tail')
        with self.assertRaises(ValueError):
            uo.apply_edits(uo.HIT_FX, b'no such bytes', uo.HIT_FX_ONCE_EDITS)

    def test_real_game_files(self):
        found = 0
        for version, game in GAMES.items():
            if not (Path(game) / 'eboot.bin').exists():
                continue
            with self.subTest(version=version):
                data = uo.read_file(Path(game), uo.HIT_FX)
                edited = uo.edited_asset(Path(game), uo.HIT_FX, uo.HIT_FX_ONCE_EDITS)
                self.assertEqual(len(edited), len(data))
                self.assertNotEqual(edited, data)
                diff = [i for i in range(len(data)) if data[i] != edited[i]]
                self.assertLess(diff[-1] - diff[0], 30)  # one 30-byte statement changed
                found += 1
        if not found:
            self.skipTest('no game files')


if __name__ == '__main__':
    unittest.main()
