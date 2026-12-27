"""Compare every PFX2 move and animation frame with the editable PFX1 bank."""
from argparse import ArgumentParser
from pathlib import Path
from struct import unpack_from
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from formats.monster_compact import _expand
import pfx_packets as packets
from pbr_effects_verify import INDEX, verify


def check(source, bank):
    stats = verify(source)
    assert stats['variant'] == 'merged'
    assert bank[16:INDEX] == source[16:INDEX]
    assert packets.expand(bank) == source
    assert len(bank) < len(source)
    peak = frames_checked = layers = 0
    groups = {}
    modes = set()
    for row in range(16, INDEX, 16):
        start, _, _, count = unpack_from('>IHBB', bank, row)
        used = 0
        for at in range(start, start+count*16, 16):
            layers += 1
            # Match the cartridge's direct page addressing independently of
            # the packer's sequential walk through all unique image groups.
            assert source[at+2:at+12] == bank[at+2:at+12]
            assert source[at+14:at+16] == bank[at+14:at+16]
            page, w, h, frames, fmt = unpack_from('>H4B', bank, at)
            key, = unpack_from('>H', bank, at+12)
            assert key & 511 == unpack_from('>H', source, at+12)[0]
            original = unpack_from('>H', source, at)[0]*16
            size = w*h*2 if fmt & 1 else w*h//2
            length = (key >> 9)*16
            target = page*16
            modes.add((bool(length), frames > 1))
            if length:
                group = bank[target:target+length]
                n, = unpack_from('>H', group)
                assert 0 < n <= length-2 and not any(group[2:length-n])
                assert 32 + (n >> 8) <= packets.MARGIN
                assert size*frames <= packets.MAX_GROUP
                pixels = _expand(group[-n:], size*frames)
            else:
                pixels = bank[target:target+size*frames]
            assert groups.setdefault(original, (page, frames)) == (page, frames)
            for frame in range(frames):
                off = frame*size
                assert pixels[off:off+size] == source[original+off:original+off+size]
                frames_checked += 1
            used += packets.MARGIN + (size*frames if length else size)
            assert used % 16 == 0
        peak = max(peak, used)
    assert peak == packets.cache_peak(bank) <= packets.WORK
    assert layers == stats['packed_layers'] and len(groups) == stats['packed_groups']
    assert sum(n for _, n in groups.values()) == stats['packed_frames']
    assert len(modes) == 4  # Packed and raw paths for still and animated layers.

    # A packet may not borrow the next layer's bytes or its padding.
    atlas, = unpack_from('>I', bank, 8)
    at = next(i for i in range(INDEX, atlas, 16) if bank[i+12] >> 1)
    offset = unpack_from('>H', bank, at)[0]*16
    for pos, bad in ((0, b'PFX1'), (at, b'\0\0'), (offset, b'\0\0'), (offset, b'\xff\xff')):
        changed = bytearray(bank)
        changed[pos:pos+len(bad)] = bad
        try:
            packets.expand(changed)
        except ValueError:
            continue
        raise AssertionError(f'Invalid PFX2 record accepted at {pos}')
    print(f'{layers:,} layers, {frames_checked:,} frame references, '
          f'{len(groups)} image groups, {peak:,} bytes peak cache')


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('bank', type=Path, nargs='?', help='Optional generated build/pbrfx.bin')
    args = cli.parse_args()
    source = (ROOT / 'filesystem/pbrfx.bin').read_bytes()
    bank = packets.build(source)
    if args.bank:
        assert bank == args.bank.read_bytes(), 'Rebuild the particle bank'
    check(source, bank)
