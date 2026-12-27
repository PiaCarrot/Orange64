"""Repack dialogue, Bag notes and move, ability and Dex text for DragonFS.

IWL1 keeps one shared phrase table and a four-byte address per row. Rows
can be read independently, even when story text contains substitution
markers or a Dex record begins with binary heights and weights. The three
editable source banks and every original row number remain unchanged.
"""
from collections import Counter
from itertools import chain
from pathlib import Path
from struct import pack, unpack_from

FILES = ('bag.notes', 'island.bin', 'info.bin')
DIRECT = 252       # FC-FE select three longer phrase ranges, FF escapes one byte
TOKENS = DIRECT + 3 * 256
TABLE = 4096
MAX_ROW = 736
RAW = 1024


def require(ok, what):
    if not ok:
        raise ValueError('Text bank: ' + what)


def source_rows(base):
    notes, story, info = [(base / name).read_bytes() for name in FILES]
    require(len(notes) % 112 == 0, 'note stride')
    items = []
    for start in range(0, len(notes), 112):
        record = notes[start:start + 112]
        item = record.partition(b'\0')[0] + b'\0'
        require(item.ljust(112, b'\0') == record, 'note padding')
        items.append(item)

    magic, count, first, size = unpack_from('>4sHHI', story)
    require(magic == b'IWT1' and first >= 16 + 4*count and size == len(story), 'story header')
    lines = []
    for i in range(count):
        offset, length = unpack_from('>HH', story, 16 + 4*i)
        at = 2*offset
        row = story[at:at + length]
        require(at >= first and len(row) == length and length >= 3 and row.endswith(b'\0'),
                f'story row {i}')
        lines.append(row)

    magic, moves, abilities, species, first, size = unpack_from('>4s4HI', info)
    count = moves + abilities + species
    require(magic == b'IWI1' and 16*first >= 16 + 4*count and size == len(info), 'info header')
    data = []
    for i in range(count):
        offset, length, category = unpack_from('>HBB', info, 16 + 4*i)
        at = 16*offset
        row = info[at:at + length]
        require(offset >= first and len(row) == length and length >= 2 and row.endswith(b'\0'),
                f'info row {i}')
        data.append(row + bytes([category]))
    return items, lines, data


def phrases(rows):
    # Train in small batches to keep incremental builds fast. Pair order is
    # deterministic even for ties. Never merge across two different records.
    table = [bytes([i]) for i in range(256)]
    lines = list(rows)
    for _ in range(32):
        freq = Counter(chain.from_iterable(zip(line, line[1:]) for line in lines))
        pairs = {}
        for (a, b), count in freq.most_common(42):
            if count < 6:
                break
            word = table[a] + table[b]
            if len(word) <= 32:
                pairs[a, b] = len(table)
                table.append(word)
            if len(pairs) == 32:
                break
        if not pairs:
            break
        for i, line in enumerate(lines):
            result = []
            for value in line:
                merged = pairs.get((result[-1], value)) if result else None
                if merged is None:
                    result.append(value)
                else:
                    result[-1] = merged
            lines[i] = result
    freq = Counter(chain.from_iterable(lines))
    words = []
    used = 2
    for index, _ in freq.most_common():
        word = table[index]
        if len(words) == TOKENS:
            break
        if used + 2 + len(word) <= TABLE and (len(word) >= 3 or len(words) < DIRECT):
            used += 2 + len(word)
            words.append(word)
    return words


def compress(rows, words):
    # Select the shortest stream for each row. Always allow arbitrary bytes
    # and store an uncompressed record if that is cheaper.
    choices = [[] for _ in range(256)]
    for i, word in enumerate(words):
        code = bytes([i]) if i < DIRECT else (0xfc00 + i - DIRECT).to_bytes(2, 'big')
        choices[word[0]].append((word, code))
    result = {}
    for row in rows:
        best = [b''] * (len(row) + 1)
        for i in range(len(row) - 1, -1, -1):
            shortest = b'\xff' + row[i:i+1] + best[i+1]
            for word, code in choices[row[i]]:
                if row.startswith(word, i) and len(code) + len(best[i+len(word)]) < len(shortest):
                    shortest = code + best[i+len(word)]
            best[i] = shortest
        result[row] = best[0] if len(best[0]) < len(row) else row
    return result


def align(n):
    return (n + 15) & ~15


def encode(groups):
    lengths = tuple(map(len, groups))
    require(len(groups) == 3 and all(0 < n <= 65535 for n in lengths), 'row count')
    rows = dict.fromkeys(chain.from_iterable(groups))
    require(all(0 < len(row) <= MAX_ROW for row in rows), 'oversized row')
    words = phrases(rows)
    at = 2*(len(words) + 1)
    pointers = bytearray(pack('>H', at))
    for word in words:
        at += len(word)
        pointers.extend(pack('>H', at))
    table = pointers + b''.join(words)
    start = 16 + align(len(table)) + align(4*sum(lengths))
    payload = bytearray()
    addresses = {}
    for row, encoded in compress(rows, words).items():
        flags = RAW if len(encoded) == len(row) else 0
        addresses[row] = ((start + len(payload)) << 11) | flags | len(encoded)
        payload.extend(encoded)
    size = align(start + len(payload))
    require(size <= 1 << 21, 'more than 2 MiB')
    index = b''.join(pack('>I', addresses[row]) for row in chain.from_iterable(groups))
    head = pack('>4sI4H', b'IWL1', size, *lengths, len(table))
    result = head + table.ljust(align(len(table)), b'\0') + index.ljust(align(len(index)), b'\0')
    return (result + payload).ljust(size, b'\0')

def decode(data):
    """Independently verify the packet boundaries and decode every row."""
    require(len(data) >= 16 and not len(data) % 16, 'alignment')
    magic, size, notes, lines, info, span = unpack_from('>4sI4H', data)
    require(magic == b'IWL1' and size == len(data) and notes and lines and info, 'header')
    index = 16 + align(span)
    cursor = index + align(4 * (notes + lines + info))
    require(5 <= span <= TABLE and cursor < size, 'layout')
    table = data[16:16 + span]
    first = unpack_from('>H', table)[0]
    require(4 <= first < span and first % 2 == 0 and first <= 2*(TOKENS + 1), 'offsets')
    offsets = unpack_from(f'>{first//2}H', table)
    require(offsets[-1] == span and all(a < b for a, b in zip(offsets, offsets[1:])), 'terms')
    require(not any(data[16 + span:index]), 'table padding')
    words = [table[a:b] for a, b in zip(offsets, offsets[1:])]
    seen = {}
    result = []
    for count in (notes, lines, info):
        group = []
        for _ in range(count):
            address = unpack_from('>I', data, index)[0]
            index += 4
            if address not in seen:
                offset = address >> 11
                length = address & (RAW - 1)
                require(offset == cursor and 0 < length <= MAX_ROW and cursor + length <= size, 'record')
                cursor += length
                encoded = data[offset:cursor]
                if address & RAW:
                    row = bytes(encoded)
                else:
                    out = bytearray()
                    stream = iter(encoded)
                    for i in stream:
                        if i >= DIRECT:
                            low = next(stream, None)
                            require(low is not None, 'escape')
                            if i == 255:
                                out.append(low)
                                continue
                            i = DIRECT + 256*(i - DIRECT) + low
                        require(i < len(words), 'term number')
                        out.extend(words[i])
                    row = bytes(out)
                require(0 < len(row) <= MAX_ROW, 'decoded length')
                seen[address] = row
            group.append(seen[address])
        result.append(group)
    require(not any(data[index:align(index)]), 'index padding')
    require(align(cursor) == size and not any(data[cursor:]), 'payload padding')
    return tuple(result)


def verify(data, base):
    rows = decode(data)
    require(rows == source_rows(base), 'record differs from authoring bank')
    return sum(map(len, rows))


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--source', type=Path, default=Path('filesystem'))
    args = parser.parse_args()
    bank = encode(source_rows(args.source))
    count = verify(bank, args.source)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temp = args.output.with_suffix('.tmp')
    temp.write_bytes(bank)
    temp.replace(args.output)
    before = sum((args.source / name).stat().st_size for name in FILES)
    print(f'{count:,} text records verified, {before:,} -> {len(bank):,} bytes')
