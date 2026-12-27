"""Repack the checked-in boutique bank for a cartridge, without model sources.

The mesh rack stays at its original address. A 64-byte row per look at
the end of the file relocates the four assembly lists and eight materials.
The top 12 bits of a material give its LZ4 byte count, or zero for raw.
"""
import argparse
from pathlib import Path
import re
from struct import Struct

from formats.monster_compact import _align, _expand, _lz4, _pad

ROOT = Path(__file__).resolve().parents[1]
ROW = Struct('>13I4sII')
PAGE = 4096
MASK = (1 << 20) - 1


def require(ok, reason):
    if not ok:
        raise ValueError('outfits.bin: ' + reason)


def directory(raw):
    header = (ROOT / 'src/outfit_bank.inc').read_text(encoding='ascii')
    enum = (ROOT / 'src/outfits.h').read_text(encoding='ascii')
    names = re.findall(r'\bOUTFIT_(\w+)\b', enum)
    require(len(names) >= 3 and names[0] == 'BASE' and names[-1] == 'COUNT', 'unexpected inventory')
    require(f'OUTFIT_BANK_BYTES={len(raw)},' in header, 'wrong source size')
    rows = {}
    for name, recipe, pages, end in re.findall(
            r'\[OUTFIT_(\w+)\]=\{\{([\d,]+)\},\{([\d,]+)\},(\d+)\},', header):
        offsets = tuple(map(int, recipe.split(','))) + (int(end),)
        materials = tuple(map(int, pages.split(',')))
        require(len(offsets) == 5 and len(materials) == 8, 'invalid row')
        require(all(i % 16 == 0 for i in offsets + materials), 'unaligned data')
        require(all(0 < a < b <= len(raw) for a, b in zip(offsets, offsets[1:])), 'bad recipe')
        require(all(p + PAGE <= len(raw) for p in materials), 'bad material')
        rows[name] = offsets, materials
    require(set(names[1:-1]) == rows.keys() and rows, 'inventory and assets disagree')
    return [rows[name] for name in names[1:-1]]


def packets(raw, packed):
    """Check every recipe and material, yielding each unique physical page."""
    rows = directory(raw)
    limit = len(packed) - ROW.size * len(rows)
    first = min(r[0][0] for r in rows)
    require(first <= limit and raw[:first] == packed[:first], 'changed mesh rack')
    seen = {}
    for i, (source, materials) in enumerate(rows):
        row = ROW.unpack_from(packed, limit + ROW.size * i)
        require(row[13:] == (b'IWCL', i+1, len(raw)), 'wrong directory version or index')
        target = row[:4] + row[12:13]
        require(first <= target[0] < target[-1] <= limit, 'recipe outside bank')
        for a, b, c, d in zip(source, source[1:], target, target[1:]):
            require(c % 16 == 0 and raw[a:b] == packed[c:d], 'assembly list changed')
        for old, desc in zip(materials, row[4:12]):
            require(bool(old) == bool(desc), 'material selection changed')
            if not old:
                continue
            if old in seen:
                require(seen[old] == desc, 'lost page sharing')
                continue
            seen[old] = desc
            pos, n = desc & MASK, desc >> 20
            require(first <= pos and pos % 16 == 0 and pos + _align(n or PAGE) <= limit,
                    'material outside bank')
            payload = packed[pos:pos+(n or PAGE)]
            original = raw[old:old+PAGE]
            require((_expand(payload, PAGE) if n else payload) == original, 'changed pixels')
            yield original, payload


def build(raw):
    rows = directory(raw)
    out = bytearray(raw[:min(r[0][0] for r in rows)])
    pages = {0: 0}
    table = bytearray()
    for i, (source, materials) in enumerate(rows, 1):
        target = [a - source[0] + len(out) for a in source]
        out += raw[source[0]:source[-1]]
        for old in materials:
            if old in pages:
                continue
            data = raw[old:old+PAGE]
            stream = _lz4(data)
            n = len(stream) if _align(len(stream)) < PAGE else 0
            require(len(out) <= MASK, 'offset overflow')
            pages[old] = len(out) | n << 20
            out += _pad(stream) if n else data
        table += ROW.pack(*target[:4], *(pages[p] for p in materials), target[-1], b'IWCL', i, len(raw))
    packed = bytes(out + table)
    require(len(packed) < len(raw), 'no ROM savings')
    require(sum(1 for _ in packets(raw, packed)) == len(pages) - 1, 'lost pages')
    return packed


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('source', type=Path)
    cli.add_argument('output', type=Path)
    cli.add_argument('--check', action='store_true', help='Verify existing output without writing')
    args = cli.parse_args()
    if args.source.resolve() == args.output.resolve():
        cli.error('Use a separate output file')
    raw = args.source.read_bytes()
    packed = build(raw)
    if args.check:
        require(packed == args.output.read_bytes(), 'run the outfit packer again')
    else:
        args.output.parent.mkdir(exist_ok=True, parents=True)
        args.output.write_bytes(packed)
    print(f'Outfits: {len(raw):,} -> {len(packed):,} bytes, {len(raw)-len(packed):,} saved')


if __name__ == '__main__':
    main()
