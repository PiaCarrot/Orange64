"""Check two-byte IWM1 lookup compatibility and high slots entirely in memory."""
from collections import Counter
from pathlib import Path
from struct import pack_into
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools import monster_motion as motion, rig_bank, texture_pages
from tools.formats import monster_compact as codec
from test_monster_compact import fixture


def wire_format():
    pair = bytearray(2)
    for slot in range(1, 256):
        for palette in range(16):
            codec.write_alias(pair, 0, slot, palette)
            assert pair == bytes((slot, palette))
            assert codec.read_alias(pair, 0) == (slot, palette)
    for slot, palette, expected in ((0, 0, b'\x00\x00'), (256, 0, b'\x00\x10'),
                                    (512, 4, b'\x00\x24'), (4095, 15, b'\xff\xff')):
        codec.write_alias(pair, 0, slot, palette)
        assert pair == expected and codec.read_alias(pair, 0) == (slot, palette)
    for slot, palette in ((-1, 0), (0, 1), (4096, 0), (1, 16), (256, -1)):
        try:
            codec.write_alias(pair, 0, slot, palette)
        except ValueError:
            continue
        raise AssertionError((slot, palette))


def wide_fixture():
    # Share the small, animated six-palette fixture. Slot 256's low byte
    # is zero even for a nonzero alternate palette and a shadowed Mega.
    template = codec._Bank(codec.compact_bank(fixture()))
    _, colors, start, end, mesh, pages = template.entries[1]
    count = 257
    lookup = 16 * (count + 1)
    data = bytearray(lookup + 2 * template.slots)
    pack_into('>4sHHII', data, 0, b'IWM1', count, template.slots, lookup, 4)
    for slot in range(1, count + 1):
        pack_into('>HHIII', data, slot * 16, slot, colors, len(data), mesh, pages)
        codec.write_alias(data, lookup + 2 * slot, slot, 0)
        data.extend(template.data[start:end])
    for ident, color in ((450, 4), (502, 2), (503, 4)):
        codec.write_alias(data, lookup + 2 * ident, 256, color)
    return bytes(data)


def round_trip():
    v4 = wide_fixture()
    bank = codec._Bank(v4)
    assert bank.aliases[256] == {256: 0, 450: 4, 502: 2, 503: 4}
    assert bank.layout(())[0] == v4[:bank.first]
    header, _ = bank.layout({502})
    assert codec.read_alias(header, bank.lookup + 2 * 502) == (0, 0)
    assert codec.read_alias(header, bank.lookup + 2 * 450) == (256, 2)

    v6 = motion.pack_bank(v4, linked=False)
    v5 = motion.convert_bank(v6, tight=False)
    v8 = motion.pack_bank(v4)
    v7 = motion.convert_meshes(v8, expand=True)
    for version, blob in enumerate((v4, v5, v6, v7, v8), 4):
        assert codec._Directory(blob, version).ids == bank.ids
        assert motion.expand_bank(blob) == v4
    assert texture_pages.rebuild(v8, Counter()) == v8
    single = rig_bank.extract(v8, 450)
    assert single == rig_bank.extract(v8, 256)
    donor = codec._Bank(single)
    assert donor.aliases[1] == bank.aliases[256]

    # Change the first key via the alias, then restore it via the primary.
    model = donor.model(1)
    at = donor.first + model.motion + model.stored - model.geometry
    edited = bytearray(single)
    edited[at:at+12] = bytes(12)
    changed = rig_bank.replace(v8, 450, bytes(edited))
    assert changed != v8 and rig_bank.extract(changed, 256) == edited
    assert rig_bank.extract(changed, 257) == rig_bank.extract(v8, 257)
    assert rig_bank.replace(changed, 256, single) == v8


if __name__ == '__main__':
    wire_format()
    round_trip()
    print('IWM1 v4-v8 rig aliases, palette packing and 257-slot round trips passed')
