"""Lossless, independently readable packets for houses, district props and party art.

The source layouts stay available to the authoring tools. Each packet is
stored raw when LZ4 would not save a complete 16-byte transfer, or when
in-place decoding would need more memory than the destination owns.
"""
import argparse
from pathlib import Path
from struct import pack_into, unpack_from

if __package__:
    from .formats.monster_compact import _align, _expand, _lz4, _pad
    from .map_editor.shore_archive import MAX_DISTRICTS
else:
    from formats.monster_compact import _align, _expand, _lz4, _pad
    from map_editor.shore_archive import MAX_DISTRICTS


def require(ok):
    if not ok:
        raise ValueError("Invalid or truncated field asset")


def put(out, raw, capacity):
    size = len(raw)
    require(len(out) % 16 == size % 16 == 0 and size <= min(capacity, 65535))
    if not size:
        return 0
    block = _lz4(bytes(raw))
    # Same safety gap as packet_room in src/packet_dma.h.
    if _align(len(block)) >= size or size + _align((len(block) >> 8) + 47) > capacity:
        block = raw
    out.extend(_pad(block))
    return len(block)


def get(data, at, stored, size, capacity):
    end = at + _align(stored)
    require(0 <= stored <= size <= capacity and end <= len(data) and
            size % 16 == at % 16 == 0 and not any(data[at+stored:end]))
    block = bytes(data[at:at+stored])
    if stored == size:
        return block
    require(stored and size + _align((stored >> 8) + 47) <= capacity)
    return _expand(block, size)


def _atlas(data, count, stride, expand):
    # The last packet uses only the beginning of the unbuilt Yambera mesh,
    # or the spare lines before the first indoor battle buffer.
    require(0 < count <= 4 and 0 < stride <= 32768 and stride % 16 == 0)
    capacity = stride + 176
    if not expand:
        require(len(data) == count * stride)
        out = bytearray(16)
        lengths = [put(out, data[i*stride:(i+1)*stride], capacity) for i in range(count)]
        pack_into('>4s6H', out, 0, b'IWA1', count, stride, *(lengths + [0]*(4-count)))
        return bytes(out)
    require(len(data) >= 16)
    magic, n, size, *lengths = unpack_from('>4s6H', data)
    require(magic == b'IWA1' and n == count and size == stride and not any(lengths[count:]))
    out = bytearray()
    at = 16
    for stored in lengths[:count]:
        out.extend(get(data, at, stored, stride, capacity))
        at += _align(stored)
    require(at == len(data))
    return bytes(out)


def indoors(data, expand=False):
    return _atlas(data, 3, 14*(32+1024), expand)


def yambera(data, expand=False):
    return _atlas(data, 2, 32768, expand)


def houses(data, expand=False):
    # The byte count in the bank header is always the resident size.
    # The run table and the quad count give the expanded size of a style.
    tag, size, count, pages = unpack_from('>4sIHH', data)
    require(tag == (b'IWH2' if expand else b'IWH1') and count and pages)
    pos = 16 + count*16 + pages*1056
    require(pos < len(data) <= size)
    out = bytearray(data[:pos])
    out[:4] = b'IWH1' if expand else b'IWH2'
    for i in range(count):
        row = 16 + 16*i
        offset, stored, quads = unpack_from('>IHH', data, row)
        raw = 64*quads + _align(4*data[row+15])
        require(offset == pos and 0 < stored <= raw <= 65535)
        start = len(out)
        if expand:
            out.extend(get(data, offset, stored, raw, raw+96))
            n = raw
        else:
            require(stored == raw)
            n = put(out, data[offset:offset+raw], raw+96)
        pack_into('>IH', out, row, start, n)
        pos += _align(stored)
    require(pos == len(data) and (len(out) if expand else len(data)) == size)
    return bytes(out)


STAMPS = 552
STAMP_START = 16 + 4*556


def stamps(data, expand=False):
    # The high six bits of each length store the expanded size in lines.
    # The low ten store the compressed bytes, zero for an unchanged cut.
    tag, count, peak, size, unique = unpack_from('>4sHHII', data)
    require(tag == (b'IWP3' if expand else b'IWP1') and count == STAMPS and
            size == len(data) and peak <= 992 and not any(data[16:20]))
    out = bytearray(data[:STAMP_START])
    out[:4] = b'IWP1' if expand else b'IWP3'
    pos, seen = STAMP_START, {}
    for i in range(1, count+1):
        row = 16+4*i
        line, code = unpack_from('>HH', data, row)
        key = line, code
        if key not in seen:
            raw = (code >> 10 if expand else code)*16
            require(line*16 == pos and 80 <= raw <= peak)
            start = len(out)//16
            if expand:
                stored = (code & 1023) or raw
                out.extend(get(data, pos, stored, raw, 992))
                new = raw//16
            else:
                stored = raw
                n = put(out, data[pos:pos+raw], 992)
                new = (code << 10) | (n if n < raw else 0)
            pos += _align(stored)
            seen[key] = start, new
        pack_into('>HH', out, row, *seen[key])
    require(pos == size and len(seen) == unique)
    pack_into('>I', out, 8, len(out))
    return bytes(out)


# The sector index already locates each decoration within an 8x8 square.
# A token has two three-bit local coordinates, a kind/radius pair, and a
# height code. Code 31 is followed by the unmodified 16-bit height.
def prop_rows(details):
    first = 0
    for cell in range(783):
        end = unpack_from('>H', details, 3504+2*(cell+1))[0] & 4095
        require(first <= end <= 3300)
        base = ((cell % 29)*8 << 8) | (cell // 29)*8
        for i in range(first, end):
            yield i, base
        first = end
    require(first == unpack_from('>I', details, 4)[0])


def prop_block(details, raw):
    from collections import Counter
    records = [unpack_from('>3H', raw, 6*i) for i, _ in prop_rows(details)]
    kinds = list(dict.fromkeys(k for _, k, _ in records))
    if len(kinds) > 8 or len(raw) <= 80:
        return raw
    heights = {h: i for i, (h, _) in enumerate(Counter(y for _, _, y in records).most_common(31))}
    block = bytearray(80)
    for i, kind in enumerate(kinds):
        pack_into('>H', block, 2*i, kind)
    for height, i in heights.items():
        pack_into('>H', block, 16+2*i, height)
    for i, base in prop_rows(details):
        xy, kind, height = records[i]
        require(xy & 0xf8f8 == base)
        code = heights.get(height, 31)
        token = (xy & 0x707) | (kinds.index(kind) << 3) | (code << 11)
        block.extend(token.to_bytes(2, 'big'))
        if code == 31:
            block.extend(height.to_bytes(2, 'big'))
    return bytes(block) if _align(len(block)) < len(raw) else raw


def restore_props(details, data, size):
    if len(data) == size:
        return data
    require(80 < len(data) < size and len(data) % 2 == 0)
    table = unpack_from('>40H', data)
    raw = bytearray(size)
    at = 80
    for i, base in prop_rows(details):
        code, = unpack_from('>H', data, at)
        at += 2
        height = code >> 11
        if height == 31:
            height, = unpack_from('>H', data, at)
            at += 2
        else:
            height = table[8+height]
        pack_into('>3H', raw, i*6, base | (code & 0x707), table[(code >> 3) & 7], height)
    require(at == len(data))
    return bytes(raw)


def scenery(data, expand=False):
    tag, count = unpack_from('>4sI', data)
    require(tag == (b'IWO5' if expand else b'IWO3') and 0 < count <= MAX_DISTRICTS)
    index = _align(8+4*count)
    top = index + _align(4*count)
    # The baker appends the two visible strips for the Mandarin crossing.
    # Put these behind the directory for one short DMA in either direction.
    if expand:
        border = top
    else:
        last, = unpack_from('>I', data, 8+4*(count-1))
        border = last + 5072 + _align(6*unpack_from('>I', data, last+4)[0])
    magic, first, second, reserved = unpack_from('>4sIII', data, border)
    require(magic == b'IWJ1' and first <= 512 and second <= 512 and not reserved)
    length = 16 + _align(4*first) + _align(4*second)
    roots = data[border:border+length]
    require(len(roots) == length)
    pos = top+length if expand else index
    out = bytearray(data[:index])
    if not expand:
        out.extend(bytes(top-index))
        out.extend(roots)
    out[:4] = b'IWO3' if expand else b'IWO5'
    for i in range(count):
        offset, = unpack_from('>I', data, 8+4*i)
        require(offset == pos)
        pack_into('>I', out, 8+4*i, len(out))
        if expand:
            head, tail = unpack_from('>HH', data, index+4*i)
            details = get(data, pos, head, 5072, 19824)
            out.extend(details)
        else:
            details = data[pos:pos+5072]
            head = put(out, details, 19824)
        district, props = unpack_from('>II', details)
        require(district == i and props <= 3300)
        size = _align(props * 6)
        if expand:
            pos += _align(head)
            require(pos+_align(tail) <= len(data) and not any(data[pos+tail:pos+_align(tail)]))
            out.extend(restore_props(details, data[pos:pos+tail], size))
            pos += _align(tail)
        else:
            pos += 5072
            block = prop_block(details, data[pos:pos+size])
            out.extend(_pad(block))
            pack_into('>HH', out, index+4*i, head, len(block))
            pos += size
    if expand:
        out.extend(roots)
    else:
        require(pos == border)
        pos += length
    require(pos == len(data))
    return bytes(out)


def encode(codec, data):
    bank = codec(data)
    if codec(bank, expand=True) != data:
        raise ValueError(f"{codec.__name__} round trip failed")
    return bank


def main():
    codecs = {f.__name__: f for f in (houses, stamps, scenery, indoors, yambera)}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kind", choices=codecs)
    parser.add_argument("source", type=Path)
    parser.add_argument("target", type=Path)
    parser.add_argument("--expand", action="store_true")
    args = parser.parse_args()
    data = args.source.read_bytes()
    codec = codecs[args.kind]
    result = codec(data, expand=True) if args.expand else encode(codec, data)
    args.target.write_bytes(result)
    print(f"{args.kind} {len(data):,} to {len(result):,} bytes")


if __name__ == '__main__':
    main()
