"""Individually addressable, lossless chart sheets and item icons.

With --expand, write editable raw packets to build/menu-pages. With --pack,
read those packets and write the indexed archives to the chosen output path.
The regular cartridge build consumes the prepacked game data directly.
"""
import argparse
from pathlib import Path
from struct import pack, pack_into, unpack_from
from zlib import crc32

if __package__:
    from .world.field_regions import REGIONS
    from .formats.monster_compact import _lz4, _expand
else:
    from world.field_regions import REGIONS
    from formats.monster_compact import _lz4, _expand

ROOT = Path(__file__).resolve().parents[1]
MENUS = {'chart.bin': (len(REGIONS), 11568), 'bag.icons': (633, 304)}


def encode(raw, stride):
    raw = bytes(raw)
    if not raw or not 0 < stride < 32768 or stride % 16 or len(raw) % stride:
        raise ValueError('Expected complete 16-byte aligned records')
    count = len(raw)//stride
    if count > 65535:
        raise ValueError('Too many page references')
    out = bytearray(16 + (4*count+15)//16*16)
    seen = {}
    for i in range(count):
        page = raw[i*stride:(i+1)*stride]
        if page not in seen:
            # libdragon writes up to eight bytes past a block. Own those
            # bytes inside this packet, restoring a clear border implicitly.
            clear = not any(page[-8:])
            data = _lz4(page[:-8]) + (b'' if clear else page[-8:])
            if len(data)+15 >= stride:
                data = page
                clear = False
            at = len(out)//16
            if at > 65535:
                raise ValueError('Page offset exceeds 16-bit directory')
            seen[page] = (at, len(data) | (0x8000 if clear else 0))
            out += data
            out += bytes(-len(data) % 16)
        pack_into('>HH', out, 16+4*i, *seen[page])
    pack_into('>4sHHII', out, 0, b'IWP2', count, stride, len(out), crc32(raw))
    bank = bytes(out)
    if decode(bank, count, stride) != raw:
        raise ValueError('Menu page round trip failed')
    return bank


def decode(bank, count, stride):
    signature, n, size, length, crc = unpack_from('>4sHHII', bank)
    if (signature, n, size, length) != (b'IWP2', count, stride, len(bank)):
        raise ValueError('Unexpected page header')
    data = bytearray()
    first = 16 + (4*count+15)//16*16
    if not count or not 0 < stride < 32768 or stride % 16 or first > length:
        raise ValueError('Invalid page directory')
    for i in range(count):
        line, span = unpack_from('>HH', bank, 16+4*i)
        clear = span & 0x8000
        span &= 0x7fff
        start, end = line*16, line*16+span
        if not 0 < span <= stride or start < first or (end+15)&~15 > length:
            raise ValueError(f'Invalid page {i}')
        page = bytes(bank[start:end])
        if span == stride and not clear:
            data.extend(page)
        elif span > stride-16 or (not clear and span <= 8):
            raise ValueError(f'Invalid compressed length at {i}')
        else:
            payload, tail = (page, bytes(8)) if clear else (page[:-8], page[-8:])
            data.extend(_expand(payload, stride-8))
            data.extend(tail)
    if crc32(data) != crc:
        raise ValueError('Expanded page checksum mismatch')
    return bytes(data)


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument('--expand', action='store_true')
    mode.add_argument('--pack', action='store_true')
    ap.add_argument('--input', type=Path)
    ap.add_argument('--output', type=Path)
    args = ap.parse_args()
    edit = ROOT / 'build/menu-pages'
    src = args.input or (ROOT/'filesystem' if args.expand else edit)
    dst = args.output or (edit if args.expand else ROOT/'build/menu-packed')
    if src.resolve() == dst.resolve():
        raise SystemExit('Use different input and output folders')
    dst.mkdir(exist_ok=True, parents=True)
    for name, (n, size) in MENUS.items():
        data = (src/name).read_bytes()
        if args.pack and len(data) != n*size:
            raise ValueError(f'Expected {n} raw packets for {name}')
        output = decode(data, n, size) if args.expand else encode(data, size)
        (dst/name).write_bytes(output)
        print(f"{name}: {len(data):,} -> {len(output):,}")
