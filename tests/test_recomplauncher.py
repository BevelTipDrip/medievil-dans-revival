"""RecompLauncher support (issue #14): the manifest shipped in every release and the launcher under it."""
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from paths import ROOT

sys.path.insert(0, str(ROOT / 'launcher'))


class ManifestTest(unittest.TestCase):
    def setUp(self):
        self.manifest = json.loads((ROOT / 'recomplauncher.json').read_text(encoding='utf-8'))

    def test_what_it_says(self):
        m = self.manifest
        self.assertEqual((m['format'], m['repo']), (1, 'BevelTipDrip/medievil-dans-revival'))
        from game_profiles import MEDIEVIL_IDS
        (game,) = m['inputs']
        self.assertEqual((game['id'], game['formats']), ('game', [{'type': 'folder'}]))
        self.assertEqual(game['check'], {'file': 'eboot.bin', 'ids': list(MEDIEVIL_IDS)})
        # The program of each system, started without the launcher's window, with the player's copy.
        self.assertEqual(m['start']['program'], ['Play MediEvil.exe', 'AppRun'])
        self.assertEqual(m['start']['args'], ['--play'])
        self.assertEqual(m['start']['env'], {'GOW3_GAME_DIR': '{input:game}'})
        # Everything written is under {data} (RECOMPLAUNCHER_DATA = the data folder): the saves are in user/savedata.
        self.assertEqual(m['saves'], ['{data}/user/savedata'])

    def test_every_release_carries_it(self):
        windows = (ROOT / 'packaging/windows/package.sh').read_text(encoding='utf-8')
        linux = (ROOT / 'packaging/linux/appimage.sh').read_text(encoding='utf-8')
        self.assertIn('cp recomplauncher.json "$dest/"', windows)  # the top of the zip
        self.assertIn('cp recomplauncher.json "$app/"', linux)  # the AppDir root
        self.assertIn('"$dest/Play MediEvil.exe"', windows)
        apprun = (ROOT / 'packaging/linux/AppRun').read_text(encoding='utf-8')
        self.assertIn('GOW3_DATA_DIR=${RECOMPLAUNCHER_DATA:-', apprun)


class LauncherUnderRecompLauncherTest(unittest.TestCase):
    def folders(self, **extra):
        """The launcher's data and settings folders and its update switch, in a fresh process with `extra` set."""
        env = {k: v for k, v in os.environ.items()
               if k not in ('RECOMPLAUNCHER', 'RECOMPLAUNCHER_DATA', 'GOW3_DATA_DIR')}
        env.update(extra)
        code = ('import sys, json; sys.path.insert(0, sys.argv[1]); import medievil_launcher as l; '
                'print(json.dumps([str(l.DATA_DIR), str(l.CONFIG_DIR), l.RECOMP]))')
        out = subprocess.run([sys.executable, '-c', code, str(ROOT / 'launcher')], env=env, capture_output=True,
                             text=True, check=True).stdout
        return json.loads(out.strip().splitlines()[-1])

    def test_everything_is_written_to_its_data_folder(self):
        with tempfile.TemporaryDirectory() as temp:
            data, config, recomp = self.folders(RECOMPLAUNCHER='1', RECOMPLAUNCHER_DATA=temp)
            self.assertEqual((Path(data), Path(config), recomp), (Path(temp), Path(temp) / 'launcher-data', True))
            # Without its switch the variable alone changes nothing.
            data, config, recomp = self.folders(RECOMPLAUNCHER_DATA=temp)
            self.assertFalse(recomp)
            self.assertNotEqual(Path(config), Path(temp) / 'launcher-data')

    def test_the_copy_it_passes_wins_over_a_saved_folder(self):
        import medievil_launcher as launcher
        saved = {'game_dir': 'C:/old'}
        self.assertEqual(launcher.recomp_game_dir(saved, {'RECOMPLAUNCHER': '1', 'GOW3_GAME_DIR': 'D:/copy'})['game_dir'],
                         'D:/copy')
        self.assertEqual(launcher.recomp_game_dir(saved, {'GOW3_GAME_DIR': 'D:/copy'})['game_dir'], 'C:/old')
        self.assertEqual(launcher.recomp_game_dir(saved, {'RECOMPLAUNCHER': '1'})['game_dir'], 'C:/old')

    def test_no_update_check(self):
        source = (ROOT / 'launcher/medievil_launcher.py').read_text(encoding='utf-8')
        self.assertIn("self.app.get('update_check', True) and not RECOMP", source)
        self.assertIn('if RECOMP:  # RecompLauncher installs the releases itself', source)


if __name__ == '__main__':
    unittest.main()
