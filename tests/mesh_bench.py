"""Create comparison records for every rig and time PI reads in the test ROM."""
import argparse
from pathlib import Path
import sys
from struct import pack, pack_into, unpack_from

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from monster_mesh import NAMES, convert_bank, read_geometry, transform


def fixture(source, reference, output=None):
    records = bytearray(16)
    count = batches = 0
    for name in NAMES:
        path = source/(name+'.bin')
        new = path.read_bytes()
        old = (reference/path.name).read_bytes() if reference else convert_bank(new, expand=True)
        assert old[15] in (7, 8) and new[15] == 8 and old[0:15] == new[0:15]
        _, n, slots, index = unpack_from('>4sHHI', old)
        assert old[index:index+2*slots] == new[index:index+2*slots]
        for i in range(1, n+1):
            blocks = []
            original = None
            for data in (old, new):
                row, a, size, tex = unpack_from('>4I', data, i*16)
                b = unpack_from('>I', data, i*16+20)[0] if i < n else len(data)
                blob = data[a:b]
                stored, body = read_geometry(blob, size)
                first, _, fire = unpack_from('>IHH', blob, 8)
                key = (row, size, tex, blob[:12], blob[14:16], blob[stored:])
                if original is None:
                    if data[15] == 8:
                        body = transform(body, first-16, (fire or size)-16, blob[4], expand=True)
                    original = (key, body)
                else:
                    assert original == (key, transform(body, first-16, (fire or size)-16,
                                                       blob[4], expand=True))
                    pos = first-16
                    while body[pos:pos+2] != b'\0\0':
                        total, tag, _, length = unpack_from('>4H', body, pos)
                        batches += int(bool(tag & 0x8000))
                        pos = (pos+8+16*total+length*2+7) & ~7
                blocks.append(blob[:stored])
            records.extend(pack('>4I', size, tex, len(blocks[0]), len(blocks[1])))
            records.extend(blocks[0])
            records.extend(blocks[1])
            count += 1
    assert count and batches
    pack_into('>4I', records, 0, count, batches, len(records), 0)
    out = output or ROOT/'build/mesh-fixture/meshes.bin'
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(records)
    print(f'{count} rigs, {batches} filtered batches. All other data identical.')


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--input', type=Path, default=ROOT/'filesystem')
    ap.add_argument('--reference', type=Path)
    ap.add_argument('--output', type=Path, help='write the comparison fixture at this path')
    ap.add_argument('--run', action='store_true')
    args = ap.parse_args()
    if args.run:
        from bench_display import run
        run('MeshBench.z64', ('model loads',))
    else:
        fixture(args.input, args.reference, args.output)
