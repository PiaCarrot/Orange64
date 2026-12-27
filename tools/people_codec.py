"""Lossless, independently loadable packets for the base cast.

The authoring tools address the original sequence of meshes and 64x32
texture pages. The game can look up one of those packets directly by role.
"""
import argparse
from pathlib import Path
import re
from struct import pack_into, unpack_from
from zlib import crc32

from formats.monster_compact import _lz4, _expand

ROOT = Path(__file__).resolve().parents[1]
SLOTS = 7
PAGE = 4096


def split(raw, header):
    rows = [tuple(map(int, r)) for r in re.findall(r'{(\d+),(\d+),(\d+),(\d+),(\d+)}', header)]
    if not rows or rows[0][0] != 0:
        raise ValueError('Missing base cast directory')
    for i, (near, far, tex, a, b) in enumerate(rows):
        end = rows[i+1][0] if i+1 < len(rows) else len(raw)
        if near+a != far or far+b != tex or (end-tex) not in (PAGE*3, PAGE*4, PAGE*5):
            raise ValueError(f'Bad cast offsets at role {i+1}')
        yield [raw[near:far], raw[far:tex]] + [raw[k:k+PAGE] for k in range(tex, end, PAGE)]


def encode(raw, header):
    raw = bytes(raw)
    groups = list(split(raw, header))
    out = bytearray((16+6*SLOTS*len(groups)+15) & ~15)
    shared = {}
    for i, group in enumerate(groups):
        for j, part in enumerate(group):
            if not part:
                continue
            if part not in shared:
                payload = _lz4(part)
                if len(payload)+15 >= len(part):
                    payload = part
                shared[part] = len(out)//16, len(payload), len(part)
                out += payload
                out += bytes(-len(out) % 16)
            pack_into('>3H', out, 16+6*(i*SLOTS+j), *shared[part])
    pack_into('>4sHHII', out, 0, b'IWN1', len(groups), SLOTS, len(out), crc32(raw))
    bank = bytes(out)
    if decode(bank) != raw:
        raise ValueError('Failed base cast round trip')
    return bank


def decode(bank):
    magic, n, slots, length, crc = unpack_from('>4sHHII', bank)
    if magic != b'IWN1' or not n or slots != SLOTS or length != len(bank):
        raise ValueError('Invalid cast directory')
    raw = bytearray()
    first = (16+6*SLOTS*n+15) & ~15
    if first > length:
        raise ValueError('Truncated cast directory')
    for i in range(n*SLOTS):
        line, packed, size = unpack_from('>3H', bank, 16+6*i)
        if line == packed == size == 0:
            continue
        start, end = line*16, line*16+packed
        if start < first or not 0 < packed <= size or size % 16 or (end+15)&~15 > length:
            raise ValueError(f'Invalid cast packet {i}')
        if i % SLOTS >= 2 and size != PAGE:
            raise ValueError(f'Invalid face or fabric size at {i}')
        data = bytes(bank[start:end])
        raw.extend(data if size == packed else _expand(data, size))
    if crc32(raw) != crc:
        raise ValueError('Cast checksum mismatch')
    return bytes(raw)


def verify(bank, header):
    raw = decode(bank)
    groups = list(split(raw, header))
    if len(groups) != unpack_from('>H', bank, 4)[0]:
        raise ValueError('Cast role count mismatch')
    for i, row in enumerate(groups):
        sizes = [unpack_from('>H', bank, 20+6*(i*SLOTS+j))[0] for j in range(SLOTS)]
        if [len(p) for p in row] + [0]*(SLOTS-len(row)) != sizes:
            raise ValueError(f'Cast packet layout mismatch at {i+1}')
    return raw


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument('--expand', action='store_true')
    mode.add_argument('--pack', action='store_true')
    ap.add_argument('source', type=Path)
    ap.add_argument('target', type=Path)
    args = ap.parse_args()
    if args.source.resolve() == args.target.resolve():
        raise SystemExit('Use a different output file')
    header = (ROOT/'src/people_data.h').read_text()
    data = args.source.read_bytes()
    out = verify(data, header) if args.expand else encode(data, header)
    args.target.parent.mkdir(parents=True, exist_ok=True)
    args.target.write_bytes(out)
    print(f'Base cast: {len(data):,} -> {len(out):,} bytes')
