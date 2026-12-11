"""GPU particle single pass: the flip guard's hook sites and stubs (src/particle_hook.h,
src/runtime_extra.c, gpu/shim/gow3_toggles.h). The "GPU particle fixed step in the single pass"
patch was removed 2026-12-11 (card ue4/particle-single-fixed)."""
import re
import unittest

from paths import ROOT
from patches import selected_patches

HOOK = (ROOT / 'src' / 'particle_hook.h').read_text(encoding='utf-8')
EXTRA = (ROOT / 'src' / 'runtime_extra.c').read_text(encoding='utf-8')
TOGGLES = (ROOT / 'gpu' / 'shim' / 'gow3_toggles.h').read_text(encoding='utf-8')


def stub_pattern(name):
    """The bytes of a stub's pattern array in particle_hook.h and its declared length."""
    body = HOOK[HOOK.index(f'void {name}('):]
    array = re.sub(r'/\*.*?\*/', '', body[body.index('pattern['):body.index('};')])
    data = bytes(int(v, 0) for v in re.findall(r'0x[0-9a-fA-F]+|\b0\b', array[array.index('{'):]))
    return data, body


class ParticleFixedStepTest(unittest.TestCase):
    def test_removed_patch_dropped(self):
        # The fixed-step patch is gone from the XML; a saved selection naming it must not stop the start.
        name = 'GPU particle fixed step in the single pass'
        xml = ROOT / 'patches/MediEvil.xml'
        self.assertNotIn(name, xml.read_text(encoding='utf-8'))
        for version in ('01.00', '01.02'):
            self.assertNotIn(name, selected_patches(xml, version, f'{name};X', only=True))
            self.assertIn('X', selected_patches(xml, version, f'{name};X', only=True))

    def test_hook_sites(self):
        rows = re.findall(r'\{(0x[0-9a-f]+), (0x[0-9a-f]+), (0x[0-9a-f]+), (0x[0-9a-f]+)\}, /\* (01\.0\d) \*/', HOOK)
        sites = {v: [int(x, 16) for x in r] for *r, v in rows}
        self.assertEqual(sites['01.00'], [0x230de02, 0x230df0a, 0x23667e0, 0x236a050])
        self.assertEqual(sites['01.02'], [a + 0x2dd0 for a in sites['01.00']])

    def test_stubs(self):
        for name, length_name, immediates in (
                ('medievil_particle_build_advance_stub', 'MEDIEVIL_PARTICLE_ADVANCE_STUB_LENGTH', (14, 42)),
                ('medievil_particle_build_pre_render_stub', 'MEDIEVIL_PARTICLE_PRE_RENDER_STUB_LENGTH', (14, 35, 59))):
            data, body = stub_pattern(name)
            length = int(re.search(length_name + r' = (\d+)', HOOK).group(1))
            self.assertEqual(len(data), length, name)
            found = tuple(int(o) for o in re.findall(r'memcpy\(code \+ (\d+), &', body[:body.index('#endif')
                                                                                          if '#endif' in body else None])[:len(immediates)])
            self.assertEqual(found, immediates, name)
            for at in immediates:
                self.assertEqual(data[at - 2:at], b'\x48\xb8', name)  # movabs rax, imm64
                self.assertEqual(data[at:at + 8], bytes(8), name)
        advance, _ = stub_pattern('medievil_particle_build_advance_stub')
        self.assertEqual(advance[38:40], b'\x74\x0c')        # jz to the ret
        self.assertEqual(advance[40 + 12], 0xc3)
        pre_render, _ = stub_pattern('medievil_particle_build_pre_render_stub')
        self.assertEqual(pre_render[26:28], b'\x74\x11')     # jz past the AdvanceGPUParticleFrame call
        self.assertEqual(pre_render[28 + 17:28 + 21], bytes.fromhex('4883c408'))
        self.assertEqual(pre_render[28:33], bytes.fromhex('488b7c2430'))  # the saved rdi (6 pushes, 8)

    def test_toggle_bit(self):
        second = TOGGLES[TOGGLES.index('namespace Gow3Toggle2'):]
        second = second[:second.index('};')]
        bit = int(re.search(r'ParticleFlipGuardOff = (\d+),', second).group(1))
        self.assertEqual(bit, 16384)
        self.assertEqual(bit, int(re.search(r'#define TOGGLE2_PARTICLE_FLIP_GUARD_OFF UINT64_C\((\d+)\)', EXTRA).group(1)))


if __name__ == '__main__':
    unittest.main()
