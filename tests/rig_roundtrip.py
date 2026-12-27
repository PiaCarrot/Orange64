"""Exercise one-rig editing with the shipped IWM1 banks, entirely in memory."""
import argparse
from pathlib import Path
from struct import pack, pack_into
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))

import monster_motion as motion
from formats.monster_compact import _Bank, _Directory, _Page
from rig_bank import extract, replace


def rejected(fn, *args):
    try:
        fn(*args)
    except ValueError:
        return
    raise AssertionError(f'{fn.__name__} accepted invalid input')


def tied_profile():
    # One zero matrix. The old skip code (profile 0) and the newer one
    # (profile 48) both take six bytes. A seed pass must still canonicalize it.
    header = pack('>4sHHIIHHIII', b'IWM1', 1, 8, 32, 8, 1, 1, 48, 64, 0)
    lookup = b'\0\0\1\0' + bytes(12)
    model = pack('>HH4BII', 1, 0, 1, 0, 0, 0, 48, 0)
    model += pack('>II4H', 64, 96, 1, 0, 0, 0) + bytes(32)
    prefix = header + lookup + model
    old = motion._pack_keys([bytes(32)], 1, linked=True, seeded=False)
    new = motion._pack_keys([bytes(32)], 1, linked=True, seeded=True)
    assert len(old) == len(new) and old != new
    assert motion.seed_bank(prefix + old) == prefix + new
    assert motion.seed_bank(prefix + new) == prefix + new


def check(source, alias, primary):
    before = _Directory(source, 8)
    row = before.ids[primary][0]
    single = extract(source, alias)
    assert single == extract(source, primary)
    donor = _Bank(single)
    assert donor.aliases[1] == before.aliases[row]
    assert replace(source, primary, single) == source
    rejected(extract, source, before.slots)
    rejected(replace, source, alias, single[:-16])
    rejected(replace, source, alias, source)
    if alias != primary:
        missing = bytearray(single)
        pack_into('>H', missing, donor.lookup + 2 * alias, 0)
        rejected(replace, source, primary, bytes(missing))

    # Change only one key, leaving expressions, texture pairs and all
    # other model records intact. Exercise relocation of later offsets.
    model = donor.model(1)
    pos = donor.first + model.motion + model.stored - model.geometry
    edited = bytearray(single)
    edited[pos:pos+12*model.head[4]] = bytes(12*model.head[4])
    assert edited != single
    updated = replace(source, alias, bytes(edited))
    assert extract(updated, primary) == edited
    after = _Directory(updated, 8)
    assert before.ids == after.ids and before.entries.keys() == after.entries.keys()
    for i, old in before.entries.items():
        if i != row:
            new = after.entries[i]
            assert old[:2] == new[:2] and old[4:] == new[4:]
            assert source[old[2]:old[3]] == updated[new[2]:new[3]]
    assert replace(updated, primary, single) == source
    print(f'ID {alias}, primary {primary}, size change {len(updated)-len(source):+d} bytes')
    return len(updated) != len(source)


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--input', type=Path, default=ROOT / 'filesystem')
    args = ap.parse_args()
    assert _Page.encoded_size(0, 4096) == 4096
    for mode in (0x0123, 0x4123, 0x6123, 0x8123, 0xc123, 0xd123, 0xe123, 0xf123):
        assert _Page.encoded_size(mode, 4096) == 0x123
    tied_profile()
    moved = False
    for name, alias, primary in (('monsters', 419, 131), ('pbr', 254, 254),
                                 ('mega', 551, 512), ('forms', 552, 412)):
        moved |= check((args.input / (name+'.bin')).read_bytes(), alias, primary)
    assert moved, 'expected a changed offset'
