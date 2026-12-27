"""Pack each generated collision map for a single, cache-aligned ROM read.

tile_rows.inc remains the canonical output of the field code, also consumed
by the editor and distant views. Only the active district needs its grid in
RAM. A patch is (gap from previous run, width, cell). Zero-width patches
emit one or more copies of the current row, including the final row.
"""
import argparse
from collections import Counter
from pathlib import Path
import re
import struct

WIDTH, HEIGHT = 228, 216
DIRECT, PAIRS = 128, 256
INDEX = 16 + 3 * DIRECT + 2 * PAIRS


def packets(source):
    def numbers(key):
        field = source.split(key + '[]={', 1)[1].split('};', 1)[0]
        return list(map(int, re.findall(r'\d+', field)))

    data = bytes(numbers('shore_rows'))
    offsets = numbers('shore_at') + [len(data)]
    if offsets[0] != 0 or len(offsets) < 2:
        raise ValueError('Missing first district')
    for district, (start, end) in enumerate(zip(offsets, offsets[1:])):
        buf = data[start:end]
        if not buf or buf[0] > 128:
            raise ValueError(f'Invalid cell count for district {district}')
        used = 128 + buf[0]
        head = 1 + 2 * buf[0]
        p = head
        edits = []
        rows = 0
        while p < len(buf):
            cursor = 0
            while p < len(buf) and buf[p]:
                n, x, value = buf[p:p+3]
                if x < cursor or x+n > WIDTH or value >= used:
                    raise ValueError(f'Invalid patch at {district} ({x},{rows})')
                edits.append((x-cursor, n, value))
                cursor = x+n
                p += 3
            q = p
            while p < len(buf) and not buf[p]:
                p += 1
            if p == q:
                raise ValueError(f'Unterminated collision row in district {district}')
            edits.append((p-q, 0, 0))
            rows += p-q
        if rows != HEIGHT:
            raise ValueError(f'Expected {HEIGHT} rows in district {district}, got {rows}')
        yield buf[:head], edits


def codebook(keys, limit, width):
    codes = {key: i for i, (key, _) in enumerate(Counter(keys).most_common(limit))}
    return codes, b''.join(map(bytes, codes)).ljust(width*limit, b'\0')


def pack(source):
    maps = list(packets(source))
    direct, triples = codebook((t for _, edits in maps for t in edits), DIRECT, 3)
    short, pairs = codebook((t[1:] for _, edits in maps for t in edits
                             if t not in direct and t[0] < 255-DIRECT), PAIRS, 2)
    bank = bytearray((INDEX + 4*len(maps) + 15) & ~15)
    bank[16:INDEX] = triples + pairs
    for i, (cells, edits) in enumerate(maps):
        payload = bytearray(cells)
        # The PI reads into the tail of the grid. End-align the payload so
        # the last patch is consumed before the last row overwrites it.
        remaining = limit = WIDTH*HEIGHT
        for t in edits:
            gap, n, val = t
            if t in direct:
                payload.append(direct[t])
            elif gap < 255-DIRECT and (n, val) in short:
                payload.extend((DIRECT+gap, short[n, val]))
            else:
                payload.extend((255, gap, n, val))
            if not n:
                remaining -= gap * WIDTH
                limit = min(limit, len(payload) + remaining)
        # At each emitted row the unread suffix must fit after the output.
        # Check in the same order as the in-place reader, including long
        # runs of identical rows and partial source rows at the very end.
        if len(payload) > limit:
            raise ValueError(f'Collision packet {i} exceeds the grid buffer')
        struct.pack_into('>HH', bank, INDEX + i*4, len(bank)//16, len(payload))
        bank.extend(bytes(-len(payload) % 16))
        bank.extend(payload)
    struct.pack_into('>4s4HI', bank, 0, b'IWR1', len(maps), WIDTH, HEIGHT, 0, len(bank))
    return bytes(bank)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rows', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    data = pack(args.rows.read_text(encoding='ascii'))
    args.output.write_bytes(data)
    print(f'Collision rows: {len(data):,} bytes, one district read per crossing')
