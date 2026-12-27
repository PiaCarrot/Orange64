"""Independently streamable CI8 sectors for IslandWalker's N64 terrain.

A sector's eight 64 x 32 TMEM uploads share the texels in their gutters.
Compress the continuous image using adjacent colors, then restore its upload
layout on demand. The scene never has to rescale the decoded image.
"""
from pathlib import Path
from struct import pack, pack_into, unpack_from, iter_unpack
from zlib import crc32

if __package__:
    from .world.near_ground import DEPTH, TABLE, prepare, row_copies
else:
    from world.near_ground import DEPTH, TABLE, prepare, row_copies

BASE = Path(__file__).resolve().parents[1]
SIZE = 16384
HEADER = 16 + TABLE + 256
STRIDE = 8
HOME, SHORE = 15, 12


def expand_lz4(blob, original):
    # Also used by the rig attachment exporter for raw IWM1 blocks.
    p=0
    def length(n):
        nonlocal p
        if n==15:
            while True:
                x=blob[p]
                p+=1
                n+=x
                if x!=255:break
        return n
    out=bytearray()
    while p<len(blob):
        token=blob[p]
        p+=1
        n=length(token>>4)
        out+=blob[p:p+n]
        p+=n
        if p==len(blob):break
        distance=blob[p]+256*blob[p+1]
        p+=2
        n=length(token&15)+4
        assert 0<distance<=len(out) and len(out)+n<=original
        j=len(out)-distance
        if n<=distance:out+=out[j:j+n]
        else:out+=(out[j:]*((n+distance-1)//distance))[:n]
    assert p==len(blob) and len(out)==original
    return out

def retile(plane, rate):
    """Each of the four strips feeds two 2 KiB pages with filtering borders."""
    w, h = rate*8+4, rate*8+2
    assert len(plane) == w*h
    out = bytearray(SIZE)
    for strip in range(4):
        for j in range(2*rate+2):
            i = (strip*2*rate+j)*w
            p = strip*4096+j*64
            out[p:p+4*rate+4] = plane[i:i+4*rate+4]
            out[p+2048:p+2048+4*rate+4] = plane[i+4*rate:i+w]
    return out


def samples(rate, border):
    # Preserve the outside gutters, taking nearest centers inside the sector.
    n = 8*rate
    return [*range(border), *(border+(2*i+1)*120//(2*n) for i in range(n)),
            *range(border+120, 2*border+120)]


def gather(page, rate):
    plane = bytearray(124*122)
    for strip in range(4):
        for j in range(32):
            i = (strip*30+j)*124
            p = strip*4096+j*64
            plane[i:i+64] = page[p:p+64]
            plane[i+60:i+124] = page[p+2048:p+2112]
    assert retile(plane, HOME) == page, 'Inconsistent filtering gutters'
    if rate == HOME:
        return plane
    across = samples(rate, 2)
    return bytes(plane[y*124+x] for y in samples(rate, 1) for x in across)


def encode(plane, symbols, words):
    bits, extra = symbols
    code = bytearray(2)
    value = available = 0
    for i in bits:
        v, n = words[i]
        value = (value<<n) | v
        available += n
        if available >= 16:
            available -= 16
            code.extend(pack('>H', value >> available))
            value &= (1<<available)-1
    if available:
        code.extend(pack('>H', value << (16-available)))
    code.extend(b'\0\0')  # Guard for the final ten-bit lookup.
    if len(code)+len(extra) >= 2+len(plane):
        return b'\0\0'+plane
    pack_into('>H', code, 0, len(code))
    return code+extra


def tables(data):
    """Read the two fixed-size IWG2 book layouts."""
    raw, inks = data[16:16+TABLE], data[16+TABLE:HEADER]
    assert len(raw) == TABLE and len(inks) == 256 and inks[0] == 0
    if raw[0] & 128:
        # A control byte and two four-bit columns per ten-bit prefix.
        # The next 2 KiB hold sixteen likely successors per common color.
        ctrl, pair = raw[:1024], raw[1024:2048]
        assert all(c <= DEPTH or c & 128 for c in ctrl)
        table = [(n & 15, (n >> 4) & 7, p >> 4, p & 15) for n,p in zip(ctrl,pair)]
        next_ink = raw[2048:]
        assert max(next_ink) < 128
    else:
        table = list(iter_unpack('>BBbb', raw))
        next_ink = None
    assert all(1 <= n <= DEPTH and kind <= (5 if next_ink is not None else 4)
               for n,kind,_,_ in table)
    return table, inks, next_ink


def decode(block, table, inks, rate, next_ink=None):
    """Independent host reader. Advance a bit cursor over the prefix stream."""
    split, = unpack_from('>H', block)
    width = 8*rate+4
    total = width*(width-2)
    if not split:
        assert len(block) == 2+total
        return block[2:]
    assert 6 <= split <= len(block) and not split%2
    assert not any(block[split-2:split])
    literal, bit, prev = split, 16, 0
    out = bytearray()
    row = {ink:rank & 127 for rank,ink in enumerate(inks) if ink}
    row[0] = 0
    while len(out) < total:
        i = bit//8
        prefix = ((block[i]<<16) | (block[i+1]<<8) | block[i+2])
        n, kind, a, b = table[(prefix >> (24-DEPTH-bit%8)) & ((1<<DEPTH)-1)]
        bit += n
        assert 1 <= n <= DEPTH and bit <= (split-2)*8
        if kind == 5:
            pairs = a*16+b
            if not pairs:
                assert literal < len(block)
                pairs = block[literal]
                literal += 1
            start = len(out)-width
            assert start>=0 and 0 < pairs*2 <= width and len(out)+pairs*2 <= total
            out.extend(out[start:start+pairs*2])
            prev = row[out[-1]]
            continue
        if kind == 4:
            pairs = ((a << 4) | b) if next_ink is not None else 0
            if not pairs:
                count = block[literal]
                literal += 1
                if count == 255:
                    count, = unpack_from('<H', block, literal)
                    literal += 2
                pairs = count+1
            assert len(out)+2*pairs <= total
            out.extend(bytes(2*pairs))
            prev = 0
            continue
        if kind & 1:
            a = block[literal]
            literal += 1
        elif next_ink is not None:
            a = next_ink[(prev & 127)*16+a]
        else:
            a += prev
        if kind & 2:
            b = block[literal]
            literal += 1
        elif next_ink is not None:
            b = next_ink[(a & 127)*16+b]
        else:
            b += a
        assert 0 <= a <= 255 and 0 <= b <= 255
        out.append(inks[a])
        out.append(inks[b])
        prev = b
    assert literal == len(block) and len(out) == total
    assert (bit+15)//16*2 == split-2
    return out


def unpack(data, rate=HOME, *, planes=None):
    magic, count, check, density = unpack_from('>4sIII', data)
    assert magic == b'IWG2' and rate == density and rate in (HOME, SHORE)
    assert 0 < count <= 29*27
    table, inks, next_ink = tables(data)
    previous = HEADER+STRIDE*count
    result = bytearray()
    for i in range(count):
        offset, length = unpack_from('>II', data, HEADER+STRIDE*i)
        assert offset%8 == 0 and 0 <= offset-previous < 8
        previous = offset+length
        assert 2 < length <= SIZE and previous <= len(data)
        plane = decode(data[offset:previous], table, inks, rate, next_ink)
        if planes is not None:
            planes.append(plane)
        result += retile(plane, rate)
    assert previous == len(data) and crc32(result) == check
    return result


def pack_planes(planes, rate):
    """Share a district book, with a separate DMA span per area."""
    expected = b''.join(retile(p, rate) for p in planes)
    book, words, rank, codes = prepare(planes)
    book, words, streams = row_copies(planes, rate*8+4, book, words, rank, codes)
    assert len(book) == TABLE+256
    archive = bytearray(pack('>4sIII', b'IWG2', len(planes), crc32(expected), rate))
    archive += book+bytes(STRIDE*len(planes))
    for i, plane in enumerate(planes):
        sector = encode(plane, streams[i], words)
        archive += bytes(-len(archive)%8)
        pack_into('>II', archive, HEADER+i*STRIDE, len(archive), len(sector))
        archive += sector
    # Compare every CI8 index, including the filtering gutters. Keep the
    # original palette for time of day, neighboring shores and Fly.
    assert unpack(archive, rate) == expected
    return archive


def pack_sectors(raw, palette, rate=HOME):
    assert len(raw) and not len(raw)%SIZE and rate in (HOME, SHORE)
    # Preserve the original first exact RGBA16 alias, as in lighting.py.
    colors = unpack_from('>256H', palette)
    canonical = bytes(colors.index(c) for c in colors)
    planes = [gather(raw[i:i+SIZE].translate(canonical), rate) for i in range(0, len(raw), SIZE)]
    archive = pack_planes(planes, rate)
    print(f'{len(planes)} sectors at {rate} texels/unit, {len(archive):,} bytes verified')
    return archive


def repack_near(data, rate=SHORE):
    """Rebuild an existing archive without resampling or changing its density."""
    count, = unpack_from('>I', data, 4)
    assert 0 < count <= 29*27
    at, size = unpack_from('>II', data, HEADER+(count-1)*STRIDE)
    assert 0 <= len(data)-at-size < (1 if rate == HOME else 16)
    assert not any(data[at+size:])
    data = data[:at+size]
    planes = []
    unpack(data, rate, planes=planes)
    packed = pack_planes(planes, rate)
    return packed if len(packed) < len(data) else data


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=BASE/'filesystem/field.bin')
    parser.add_argument('--compact', action='store_true', help='repack a verified existing IWG2 file')
    args = parser.parse_args()
    if args.compact:
        original = args.output.read_bytes()
        data = repack_near(original, HOME)
        print(f'Full-density terrain {len(original):,} -> {len(data):,} bytes')
    else:
        data = pack_sectors((BASE/'build/field.raw').read_bytes(), (BASE/'art/ground.ci8').read_bytes())
    args.output.write_bytes(data)
