"""Check every IWTC geometry packet on the host or prepare the N64 DMA benchmark."""
from pathlib import Path
from struct import pack, unpack_from
import argparse
import re
import subprocess
import sys
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from formats.coach_stream import expand_coach, filter_mesh
from formats.monster_compact import _lz4, _pad


def packets():
    data = (ROOT/'filesystem/coaches.bin').read_bytes()
    listing = (ROOT/'src/coaches.inc').read_text()
    assert unpack_from('>4sHHII', data) == (b'IWTC', 121, 110, len(data), 5)
    seen = {}
    for fields in re.findall(r'    \{([\d,]+)\}, // \w+', listing):
        row = list(map(int, fields.split(',')))
        if len(row) == 5:
            pos, mesh, length, face, _ = row
            if not pos or pos in seen:
                continue
            fabric = seen[pos] = 4096 if face else 0
        else:
            near, pos, mesh, length = row
            fabric = seen[near]
        block = data[pos:pos+length]
        raw = expand_coach(block, mesh, fabric)
        assert filter_mesh(filter_mesh(raw, mesh), mesh, restore=True) == raw
        yield mesh, block, raw


def paired_vertices(raw):
    """Independent reference for actor_prepare, before the RSP address fixup."""
    out = bytearray(raw)
    pos = 0
    while raw[pos:pos+2] != bytes(2):
        n, _, _, count = unpack_from('>4H', raw, pos)
        start = pos+8
        points = [raw[start+16*i:start+16*(i+1)] for i in range(n)]
        joints = {int.from_bytes(p[6:8], 'big') for p in points}
        rigid = len(joints) == 1 and min(joints) < 22 and not n % 2
        out[pos+2:pos+4] = pack('>H', min(joints) if rigid else 65535)
        for i in range(0, n-1, 2):
            a, b = points[i:i+2]
            spatial = b''.join(p[:6]+bytes(2) if rigid else p[:8] for p in (a, b))
            colors = b''.join(p[9:12]+bytes([255]) for p in (a, b))
            out[start+16*i:start+16*i+32] = spatial+colors+a[12:]+b[12:]
        pos = (start+16*n+2*count+7) & ~7
    return bytes(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prepare', action='store_true', help='Build input for tests/texture_pages.mk')
    args = parser.parse_args()
    rows = list(packets())
    raw = b''.join(row[-1] for row in rows)
    # Expanded meshes and shirt pages from the v4 bank in physical order.
    assert (len(rows), len(raw), zlib.crc32(raw)) == (180, 2258208, 0x99adec88)
    print(f'{len(rows)} trainer meshes and fabrics, {len(raw):,} original bytes')
    if not args.prepare:
        records = b''.join(pack('>III', mesh, len(block), len(buf))+block+paired_vertices(buf)
                           for mesh, block, buf in rows)
        subprocess.run([ROOT/'build/test_coach_stream'], input=records, check=True)
        return
    pairs = bytearray()
    before = after = 0
    for mesh, block, buf in rows:
        old = _lz4(buf)
        n, m = len(_pad(old)), len(_pad(block))
        before += n
        after += m
        size = len(buf) | (0x80000000 if len(buf) != mesh else 0)
        pairs.extend(pack('>IHHII', size, len(old), len(block), n, m))
        pairs.extend(_pad(old)+_pad(block))
    out = ROOT/'build/page-fixture/pages.bin'
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(pack('>4I', len(rows), before, after, 3)+pairs)
    print(f'Trainer PI traffic {before:,} -> {after:,} bytes')


if __name__ == '__main__':
    main()
