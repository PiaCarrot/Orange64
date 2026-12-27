"""Lossless 32x32 CI8 pages for distant terrain on the cartridge."""
from struct import pack, unpack_from
from zlib import crc32

# An older planar packet always has tag 2..255 in its second byte.
# L3 carries a full 8x8 array of 4x4-pixel swatch tags. A high bit in
# place of L means the next two bytes instead encode a bounding rectangle
# of swatches, lower bounds inclusive and upper bounds exclusive.
# Tags: 0 zero, 1 literal, 2 four column bases, 3..5 horizontal split,
# 6..8 vertical split, 9 reserved, 10..134 3-bit ramp, 135..255 4-bit ramp.
# Ramp bases are even, allowing both fast paths to share a 512-byte table.
LANES = b'\x02\x00L3'


def _halves(n):
    return bytes(((n[0]<<4)|n[1],(n[2]<<4)|n[3]))


def _split(tile):
    """Two contiguous ramps, separated at a horizontal or vertical seam."""
    for vertical in (False, True):
        cells = b''.join(tile[i::4] for i in range(4)) if vertical else tile
        for k in (2, 1, 3):
            a, b = cells[:4*k], cells[4*k:]
            lo, hi = min(240,min(a)), min(240,min(b))
            if max(a)-lo<16 and max(b)-hi<16:
                n = bytes(x-(lo if (i%4 if vertical else i//4)<k else hi)
                          for i,x in enumerate(tile))
                return (5 if vertical else 2)+k, bytes((lo,hi)), n
    return None


def _trim(tags):
    """Drop outer rows and columns of zero swatches if a DMA unit is saved."""
    used = [i for i,t in enumerate(tags) if t]
    if used:
        x0 = min(i%8 for i in used)
        x1 = max(i%8 for i in used)+1
        y0, y1 = used[0]//8, used[-1]//8+1
        compact = b''.join(tags[i*8+x0:i*8+x1] for i in range(y0,y1))
        if len(compact)<=56:
            bounds = bytes((128+x0*16+x1, y0*16+y1))
            return LANES[:2]+bounds+compact+bytes(-len(compact)%8)
    return LANES+tags


def encode_lanes(tiles):
    tags, body, halves = bytearray(), bytearray(), []
    for tile,lo,hi in tiles:
        if not hi:
            tags.append(0)
            continue
        narrow = min(248, min(tile)&~1)
        base = lo&~1
        if hi-narrow<8:
            tags.append(10+narrow//2)
            v = bytes(x-narrow for x in tile)
            # Keep the first two rows and two bits of the third in a word.
            # Four nibbles store the remaining bit and the fourth row.
            body.extend(v[j] | v[4+j]<<3 | (v[8+j]&3)<<6 for j in range(4))
            halves.append(_halves([(v[8+j]>>2) | v[12+j]<<1 for j in range(4)]))
            continue
        if hi-base<16:
            tags.append(135+base//2)
            n = bytes(x-base for x in tile)
        elif (split := _split(tile)):
            kind, colors, n = split
            tags.append(kind)
            halves.append(colors)
        else:
            col = bytes(min(240,min(tile[k::4])) for k in range(4))
            if all(x-col[j%4]<16 for j,x in enumerate(tile)):
                tags.append(2)
                body.extend(col)
                n = bytes(x-col[j%4] for j,x in enumerate(tile))
            else:
                tags.append(1)
                body.extend(tile)
                continue
        body.extend((a<<4)|b for a,b in zip(n[:8],n[8:]))
    # Words grow forward, halfwords backward. No unaligned reads on the CPU.
    front = _trim(tags)+body
    return front+bytes(-(len(front)+2*len(halves))%8)+b''.join(reversed(halves))


def decode_lanes(data):
    assert len(data)>=8 and len(data)%8==0 and data[:2]==LANES[:2]
    if data[2]&128:
        x0, x1 = (data[2]>>4)&7, data[2]&15
        y0, y1 = data[3]>>4, data[3]&15
        assert x0<x1<=8 and y0<y1<=8
    else:
        assert data[:4]==LANES
        x0, x1, y0, y1 = 0, 8, 0, 8
    cols = x1-x0
    count = cols*(y1-y0)
    pos, tail = 4+((count+7)&~7), len(data)
    assert pos<=tail and not any(data[4+count:pos])

    def half():
        nonlocal tail
        tail -= 2
        assert tail>=pos
        return data[tail:tail+2]

    def nibbles():
        return [v for b in half() for v in (b>>4,b&15)]

    dst = bytearray(1024)
    for i, tag in enumerate(data[4:4+count]):
        if not tag:
            continue
        if tag==1:
            tile = data[pos:pos+16]
            pos += 16
        elif 10<=tag<135:
            mid = nibbles()
            word = data[pos:pos+4]
            pos += 4
            n = ([b&7 for b in word]+[(b>>3)&7 for b in word]
                 +[(b>>6)|((mid[j]&1)<<2) for j,b in enumerate(word)]+[b>>1 for b in mid])
            tile = bytes(x+2*(tag-10) for x in n)
        else:
            if tag==2:
                col = data[pos:pos+4]
                pos += 4
            n = [(b>>s)&15 for s in (4,0) for b in data[pos:pos+8]]
            pos += 8
            if tag>=135:
                tile = bytes(x+2*(tag-135) for x in n)
            elif tag==2:
                tile = bytes(x+col[j%4] for j,x in enumerate(n))
            elif tag<=8:
                a, b = half()
                tile = bytes(x+(a if (j//4<tag-2 if tag<=5 else j%4<tag-5) else b)
                             for j,x in enumerate(n))
            else:
                raise AssertionError('Reserved distant tile tag')
        assert pos<=tail and len(tile)==16
        start = (y0+i//cols)*128+(x0+i%cols)*4
        for row in range(4):
            q = start+row*32
            dst[q:q+4] = tile[row*4:row*4+4]
    assert 0<=tail-pos<8 and not any(data[pos:tail])
    return dst


def encode_page(page):
    # Store the first and third row together in one word and the second
    # and fourth in the next. The VR4300 can then recover each row with
    # one word mask, a shift and a lane-wise addition of the palette base.
    assert len(page)==1024
    tiles = []
    for row in range(0, 1024, 128):
        for i in range(row, row+32, 4):
            tile = page[i:i+4]+page[i+32:i+36]+page[i+64:i+68]+page[i+96:i+100]
            tiles.append((tile,min(240,min(tile)),max(tile)))
    # Wide ramps are costlier than copying a literal tile. Limit them on
    # pages that contain few of the quick single-ramp tiles.
    budget = sum(hi>0 and hi-lo<=15 for _,lo,hi in tiles)//2
    tags, body = bytearray(), bytearray()
    for tile,lo,hi in tiles:
        if not hi:
            tags.append(2)
            continue
        if tags and hi-lo<=15:
            tags.append(lo+15)
            n = bytes(c-lo for c in tile)
        else:
            # A leading tag 2..14 distinguishes planar pages from older
            # swatches. The first ramp uses four explicit column bases.
            col = bytes(min(240,min(tile[k::4])) for k in range(4))
            wide = min(9,lo//16)
            if all(c-col[k%4]<16 for k,c in enumerate(tile)):
                tags.append(4)
                body.extend(col)
                n = bytes(c-col[k%4] for k,c in enumerate(tile))
            elif budget and hi-16*wide<64:
                tags.append(5+wide)
                budget -= 1
                body.extend(sum(((tile[j+4*k]>>4)-wide)<<(6-2*k) for k in range(4)) for j in range(4))
                n = bytes(c&15 for c in tile)
            else:
                tags.append(3)
                body.extend(tile)
                continue
        body.extend((a<<4)|b for a,b in zip(n[:8],n[8:]))
    body.extend(bytes(-len(body)%8))
    planar = tags+body if len(body)<960 else page
    lanes = encode_lanes(tiles)
    return lanes if len(lanes)<len(planar) else planar


def decode_page(data):
    if len(data)==1024:
        return data
    assert 8<=len(data)<1024 and not len(data)%8
    if data[:2]==LANES[:2]:
        return decode_lanes(data)
    assert len(data)>=64
    planar = 2<=data[0]<15
    dst = bytearray(1024)
    pos = 64
    for i,tag in enumerate(data[:64]):
        if tag==(2 if planar else 0):
            continue
        if tag==(3 if planar else 1):
            tile = data[pos:pos+16]
            pos += 16
        elif planar:
            assert tag>=4
            if tag<15:
                extra = data[pos:pos+4]
                pos += 4
            n = [(b>>s)&15 for s in (4,0) for b in data[pos:pos+8]]
            if tag==4:
                tile = bytes(v+extra[j%4] for j,v in enumerate(n))
            elif tag<15:
                tile = bytes(v+16*(tag-5+((extra[j%4]>>(6-2*(j//4)))&3)) for j,v in enumerate(n))
            else:
                tile = bytes(v+tag-15 for v in n)
            pos += 8
        else:
            assert tag>=15
            tile = bytes(tag-15+t for b in data[pos:pos+8] for t in (b>>4,b&15))
            pos += 8
        assert len(tile)==16
        start = (i>>3)*128 + (i&7)*4
        for j in range(4):
            x = start+32*j
            dst[x:x+4] = tile[4*j:4*j+4]
    assert pos==len(data) or (planar and len(data)-pos==4 and not any(data[pos:]))
    return dst


def table_size(count):
    """CRC and (count+1) reversed offsets, aligned with the height map."""
    return (4+2*(count+1)+15)&~15


def pack_far(raw, available):
    assert raw and not len(raw)%1024
    data = bytearray()
    offsets = [0]
    for i in range(0, len(raw), 1024):
        page = raw[i:i+1024]
        encoded = encode_page(page)
        assert decode_page(encoded)==page
        data.extend(encoded)
        offsets.append(len(data)//8)
    data.extend(bytes(-len(data)%16))
    # Offset 0 sits at the end of the resident height map. Index backwards
    # from there so a remote draw can fetch just two entries without opening
    # the other island's full terrain bank or knowing its page count.
    size = table_size(len(offsets)-1)
    if size>available or size+len(data)>=len(raw) or offsets[-1]>65535:
        return b'', raw
    toc = pack('>I', crc32(raw))+bytes(size-4-2*len(offsets))
    return toc+pack(f'>{len(offsets)}H', *reversed(offsets)), data


def unpack_far(blob, end, far, count):
    size = table_size(count)
    check, = unpack_from('>I', blob, end-size)
    offsets = unpack_from(f'>{count+1}H', blob, end-2*(count+1))[::-1]
    assert offsets[0]==0
    raw = bytearray()
    for a,b in zip(offsets, offsets[1:]):
        assert a<b<=a+128
        raw.extend(decode_page(blob[far+a*8:far+b*8]))
    assert len(raw)==count*1024 and crc32(raw)==check
    return bytes(raw), far+((offsets[-1]*8+15)&~15)


def pack_horizon(raw):
    # District zero owns a separate DFS stream. Keep its directory with
    # the far images so a new shore build can never stale their offsets.
    toc, data = pack_far(raw, table_size(len(raw)//1024))
    blob = pack('>4sIII', b'IWFH', len(raw)//1024, len(toc), 16+len(toc)+len(data)) + toc + data
    assert unpack_horizon(blob) == raw
    return blob


def unpack_horizon(blob):
    sig, count, toc, length = unpack_from('>4sIII', blob)
    assert sig == b'IWFH' and length == len(blob) and count
    if not toc:
        assert length == 16+count*1024
        return blob[16:]
    assert toc == table_size(count)
    data, end = unpack_far(blob, 16+toc, 16+toc, count)
    assert end == length
    return data


if __name__=='__main__':
    import argparse
    from pathlib import Path
    parser = argparse.ArgumentParser(description='Repack the existing home horizon losslessly')
    parser.add_argument('input', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    original = args.input.read_bytes()
    compact = pack_horizon(unpack_horizon(original))
    data = compact if len(compact)<len(original) else original
    args.output.write_bytes(data)
    print(f'Home horizon {len(original):,} -> {len(data):,} bytes')
