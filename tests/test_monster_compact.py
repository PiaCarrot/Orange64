"""Run python -B tests/test_monster_compact.py for the format fixtures.

Set IW_CHECK_MODEL_BANKS to a directory containing monsters.bin, pbr.bin
and mega.bin to recheck a complete set in memory. No ROM or writes needed.
"""
from hashlib import sha256
import os
from pathlib import Path
from random import Random
from struct import pack, pack_into
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from formats import monster_compact as codec

# Exact repacks of the original three v4 banks. Future art revisions
# naturally have different hashes and still run all semantic comparisons.
V4_REPACKS = {
    '04283ac604474b21b8d710f71b891af67ec663fd02a8287dbc108ba9dda884f7':
    '7844bd0cc097189f4145bdb583800f4b3807112d20e4f0864dbf9083a57a08b1',
    'b7967906b9b79592cecb5c17e7b50456e9b66a8ebf839797283884bdd2c70905':
    'b18ec26a75bcd22c625a476ee197b28fb124e6bd86f37196bf750bd2545fc64d',
    '87d2874c912133680f920bf4763d4d543b566af9d0f06bd29de717e959dc65e7':
    '4aa437d752b242f59a911326fba416c7fdd78c6885b5554ca1f57f9d6f96136b',
}
V4_MEGAS = {*range(502, 515), *range(516, 532), 550, 551}


def fixture():
    # One 3-vertex strip, two resident 8x8 textures, six color rows. The
    # second pair is used only by a Mega. The third is shared with a live
    # form and must remain available even if Mega 503 takes precedence.
    header = bytearray(32 + 2 * 560)
    pack_into('>4sHHII', header, 0, b'IWM1', 1, 560, 32, 4)
    for species, color in ((1, 0), (2, 0), (450, 4), (502, 2), (503, 4)):
        pack_into('>BB', header, 32 + 2 * species, 1, color)
    mesh = pack('>4H', 3, 2, 0, 3)
    mesh += pack('>3hH3hHII4h', 0, 0, 0, 7, 20, 0, 0, 7, 0xffffffa0, 0xffffffa2, 0, 0, 0, 8)
    mesh += pack('>3hH4b2h', 0, 20, 0, 7, 0, 0, 0, 0, 8, 8)
    mesh += pack('>3H', 0, 1, 2) + bytes(18)
    geometry = 64 + len(mesh)
    pack_into('>HHIII', header, 16, 1, 6, len(header), geometry, 256)
    raw = pack('>HH4BII', 8, 4, 1, 1, 255, 0, 64, 0)
    raw += pack('>HHIIHBB', 8, 8, geometry, geometry + 128, 0, 1, 0)
    rows = bytearray(16 * 6)
    pages = bytearray()
    face = bytearray(80)

    def page(dst, at, data, mode=0):
        pos = geometry + len(rows) + len(pages)
        pack_into('>HH', dst, at, pos // 16, mode)
        pages.extend(data)

    for color in range(6):
        page(rows, color * 16, bytes([color, 193]) * 64)
        if color & 1:
            # First sixty-four palette indices use CI4.
            page(rows, color * 16 + 4, bytes([color, 42]) * 8 + bytes(32), 0x8030)
        else:
            page(rows, color * 16 + 4, bytes([color, 53]) * 8 + bytes(64), 80)
        page(face, 32 + 4 * color, bytes([color, 91]) * 64)
    page(face, 64, bytes(range(128)))
    frames = [pack('>3I3H', k, k, k, selector, 0, 0) + bytes(14)
              for k, selector in ((1, 0), (2, 0x8002), (3, 4))]
    sequence = b''.join(frames[i] for i in (0, 1, 0, 1, 0, 0, 2))
    steps = (0, 64, 128, 289, 462, 576, 653, 768)
    motion = geometry + len(rows) + len(pages)
    raw += pack('>II4H8H', motion, motion + len(sequence), 7, 0, 0, 0, *steps)
    return b''.join((header, raw, mesh, rows, pages, sequence, face))


class TestCompact(unittest.TestCase):
    def test_live_rows_and_selectors(self):
        src = fixture()
        self.assertEqual(codec.bank_species(src), {1, 2, 450, 502, 503})
        result = codec.compact_bank(src, shadowed=iter((502, 503)))
        self.assertLess(len(result), len(src))
        new = codec._Bank(result)
        self.assertEqual(new.ids, {1: (1, 0), 2: (1, 0), 450: (1, 2)})
        m = new.model(1)
        self.assertEqual((m.colors, len(m.frames)), (4, 4))
        for c, source in enumerate((0, 1, 4, 5)):
            self.assertEqual(m.pages[m.rows[0, 0][c]].pixels, bytes([source, 193]) * 64)
            self.assertEqual(m.pages[m.rows[0, 1][c]].pixels,
                             bytes([source, 42 if source & 1 else 53]) * 64)
            self.assertEqual(m.pages[m.atlas[0x8002][c]].pixels, bytes([source, 91]) * 64)
        self.assertEqual(m.pages[m.atlas[4][0]].pixels, bytes(range(128)))
        self.assertEqual(codec.compact_bank(result, shadowed=(502, 503)), result)
        self.assertEqual(codec.bank_species(codec.compact_bank(src)), codec.bank_species(src))
        self.assertEqual(sha256(result).hexdigest(),
                         '2e42590eaf3ca7c9ccead0da4d6ee4d8eb3503a61d68f3779823265e378f6487')

    def test_reject_unsafe_or_changed_data(self):
        src = fixture()
        for shadowed in ((254,), (1,), (560,)):
            with self.assertRaises(ValueError):
                codec.compact_bank(src, shadowed=shadowed)
        for broken in (b'', src[16:], src[:-32], src[:12] + bytes(4) + src[16:]):
            with self.assertRaises(ValueError):
                codec.compact_bank(broken)
        bad = bytearray(src)
        start = 32 + 2 * 560
        for pos in (start + 64 + 8, start + 48, start + 144 + 2):
            bad[:] = src
            bad[pos] ^= 0x40
            with self.assertRaises(ValueError):
                codec.verify_bank(src, bad)
        result = codec.compact_bank(src, shadowed=(502,))
        with self.assertRaises(ValueError):
            codec.verify_bank(src, result)
        # A valid selector address leading to a different color must fail.
        bad[:] = result
        bad[-48:-44] = bad[-44:-40]
        with self.assertRaises(ValueError):
            codec.verify_bank(src, bad, shadowed=(502,))

    def test_q7_playback(self):
        rng = Random(1827)
        for _ in range(250):
            frames = [bytes([rng.randrange(12)]) for i in range(rng.randrange(1, 96))]
            steps = [rng.randrange((len(frames) - 1) * 128 + 1) for i in range(160)]
            new, playback = codec._keys(frames, steps)
            self.assertLessEqual(len(new), len(frames))
            self.assertEqual(set(frames), set(new))
            for before, after in zip(steps, playback):
                i, a = divmod(before, 128)
                j, b = divmod(after, 128)
                self.assertEqual(frames[i], new[j])
                if a and frames[i] != frames[i + 1]:
                    self.assertEqual(a, b)
                    self.assertEqual(frames[i + 1], new[j + 1])
                else:
                    self.assertTrue(b == 0 or new[j] == new[j + 1])

    def test_signed_overflow_keeps_second_read(self):
        original = bytearray(fixture())
        # At scale 521, 63 * 521 wraps the first int16 component. The
        # blender still sees the int32 value as its second operand.
        for index in (0, 2, 4, 5):
            pack_into('>3I', original, len(original) - 80 - (7-index)*32, 63 << 25 | 1, 1, 1)
        m = codec._Bank(codec.compact_bank(original)).model(1)
        left, right, alpha = m.sample(m.steps[5])
        self.assertEqual(left, right)
        self.assertEqual(alpha, 64)

    def test_blocks(self):
        rng = Random(4096)
        for size in (0, 1, 5, 11, 12, 13, 14, 15, 16, 19, 254, 269, 270, 4096, 37136):
            for pattern in (b'Z', b'abcd', bytes(range(256)), bytes(rng.randrange(256) for _ in range(size))):
                data = (pattern * (1 + size // max(1, len(pattern))))[:size]
                result = codec._lz4(data)
                self.assertEqual(codec._expand(result, size), data)
        for invalid in (b'\x00\0\0', b'\xff', b'\x40abc', b'\x10A\xff\xff'):
            with self.assertRaises(ValueError):
                codec._expand(invalid, 5)

    @unittest.skipUnless(os.getenv('IW_CHECK_MODEL_BANKS'), 'optional full-bank repack')
    def test_banks(self):
        src = Path(os.environ['IW_CHECK_MODEL_BANKS'])
        mega = codec.bank_species((src / 'mega.bin').read_bytes())
        for name in ('mega', 'pbr', 'monsters'):
            with self.subTest(bank=name):
                initial = (src / (name + '.bin')).read_bytes()
                shadowed = mega if name == 'monsters' else ()
                packed = codec.compact_bank(initial, shadowed=shadowed)
                self.assertLessEqual(len(packed), len(initial))
                self.assertEqual(codec.bank_species(packed), codec.bank_species(initial) - set(shadowed))
                digest = sha256(packed).hexdigest()
                expected = V4_REPACKS.get(sha256(initial).hexdigest())
                if expected and (name != 'monsters' or mega == V4_MEGAS):
                    self.assertEqual(expected, digest)
                print(f'{name}.bin {len(initial):,} -> {len(packed):,}  {digest}')


if __name__ == '__main__':
    unittest.main()
