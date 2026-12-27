"""Build a paired pose cartridge fixture, or time it in the N64 test core."""
import argparse
from pathlib import Path
from struct import pack, pack_into, unpack_from
import sys
from bench_display import run

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import monster_motion as mm


def streams(data):
    n = unpack_from('>H', data, 4)[0]
    for i in range(1, n+1):
        start, geometry = unpack_from('>II', data, i*16+4)
        end = unpack_from('>I', data, i*16+20)[0] if i < n else len(data)
        block = data[start:end]
        base, index, bones = mm.motion_index(block, geometry)
        unit = mm.motion_unit(index)
        prefix = mm.reference_bytes(bones) if data[15]>=7 else 0
        base -= prefix
        span = prefix + mm._align(unit * index[-1])
        yield len(index)-1, bones, block[base:base+span]


def prepare(ref, source):
    payload = bytearray(16)
    count = poses = 0
    for name in mm.NAMES:
        path = source / (name+'.bin')
        new = path.read_bytes()
        assert new[15] in (6,7,8)
        if ref:
            old = (ref / path.name).read_bytes()
        elif new[15]>=7:
            try:
                old = mm.pack_bank(mm.expand_bank(new), linked=False)
            except ModuleNotFoundError as e:
                if e.name != 'numpy':
                    raise
                raise SystemExit('This timing fixture needs NumPy or --reference path/to/v6/filesystem') from e
        else:
            old = mm.convert_bank(new, False)
        # Seeded anchors and ordinary joint maps have the same outer
        # v8 bank layout. Keep the legacy v5/v6 and v6/v7-v8 pairs too.
        assert old[15]+1==min(7, new[15]) or old[15]==new[15]==8
        assert old[4:12]==new[4:12]
        for left, right in zip(streams(old), streams(new)):
            assert left[:2] == right[:2]
            n, bones = left[:2]
            count += 1
            poses += n
            payload.extend(pack('>4I', n, bones, len(left[2]), len(right[2])))
            payload.extend(left[2])
            payload.extend(right[2])
    pack_into('>4I', payload, 0, count, poses, old[15], new[15])
    out = ROOT / 'build' / 'pose-fixture' / 'poses.bin'
    out.parent.mkdir(exist_ok=True, parents=True)
    out.write_bytes(payload)
    print(f'Comparing {count} rigs, {poses} poses')


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--input', type=Path, default=ROOT / 'filesystem')
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument('--run', action='store_true', help='run the built PoseBench.z64')
    mode.add_argument('--reference', type=Path, help='previous banks, including an unseeded v8 baseline')
    args = ap.parse_args()
    if args.run:
        run('PoseBench.z64')
    else:
        prepare(args.reference, args.input)
