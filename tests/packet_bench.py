"""Time packet loads from the same DMA address order as the cartridge."""
from pathlib import Path
from struct import pack, pack_into, unpack_from
import argparse
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from field_packets import stamps, houses, scenery
from formats.monster_compact import _align


def fixture(reference):
    out = ROOT/'build/packet-fixture'
    out.mkdir(parents=True, exist_ok=True)

    def pair(codec, name):
        packed = (ROOT/'filesystem'/name).read_bytes()
        raw = codec(packed, expand=True)
        if reference:
            source = (reference/name).read_bytes()
            if name == "scenery.bin" and len(source) < len(raw):
                assert raw[len(source):len(source)+4] == b'IWJ1'
                assert raw[:len(source)] == source
            else:
                assert raw == source, name
        return raw, packed

    raw, new = pair(houses, 'houses.bin')
    (out/'facades.raw').write_bytes(raw)
    (out/'facades.bin').write_bytes(new)
    records = bytearray(16)
    count = 0

    def record(start, length, pos, size, room, cells=None):
        nonlocal count
        if not length:
            assert not size
            return
        assert size <= length <= room
        records.extend(pack('>4I', length, size, room, int(cells is not None)))
        if cells is not None:
            records.extend(cells)
        records.extend(raw[start:start+length])
        records.extend(new[pos:pos+_align(size)])
        count += 1

    for i in range(unpack_from('>H', raw, 8)[0]):
        start, length = unpack_from('>IH', raw, 16+i*16)
        pos, size = unpack_from('>IH', new, 16+i*16)
        record(start, length, pos, size, length+96)
    models, count = count, 0

    raw, new = pair(scenery, 'scenery.bin')
    districts, = unpack_from('>I', raw, 4)
    for i in range(districts):
        start, = unpack_from('>I', raw, 8+4*i)
        pos, = unpack_from('>I', new, 8+4*i)
        first, last = unpack_from('>HH', new, _align(8+4*districts)+4*i)
        props = unpack_from('>I', raw, start+4)[0]
        record(start, 5072, pos, first, 19824)
        record(start+5072, _align(6*props), pos+_align(first), last, 19824, raw[start+3504:start+5072])
    props, count = count, 0

    raw, new = pair(stamps, 'party.ci4')
    (out/'party.ci4').write_bytes(new)
    (out/'stamps.raw').write_bytes(raw)
    for i in range(1,553):
        start, length = unpack_from('>HH', raw, 16+4*i)
        pos, code = unpack_from('>HH', new, 16+4*i)
        assert length == code >> 10
        record(start*16, length*16, pos*16, (code & 1023) or length*16, 992)
    pack_into('>4I', records, 0, models, props, count, len(records))
    (out/'packets.bin').write_bytes(records)
    print(models, 'facades,', props, 'district blocks,', count, 'stamps')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference', type=Path)
    parser.add_argument('--run', action='store_true')
    args = parser.parse_args()
    if args.run:
        from bench_display import run
        run('PacketBench.z64', ('local facades','district blocks','party icons','full building atlas','warm party images'))
    else:
        fixture(args.reference)
