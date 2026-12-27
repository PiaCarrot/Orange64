"""Visible parts of all connected shores from Pinkan to Moro.

Keep a single copy of a sector's vertex data even if the sector overlooks
three other districts. CI8 textures stay in shores.bin. Each active shore
gets a compact list of 16-unit squares with at most four sector numbers,
plus a contiguous run of trees, palms, reefs and buildings for each square.
"""
from collections import defaultdict
from pathlib import Path
import re
import struct


SOURCE = Path(__file__).resolve().parents[2] / 'src'
FIRST, LAST = 9, 15
COLS, ROWS = 29, 27
PATCHES, ROOTS, NEIGHBORS = 192, 1120, 3
PATCH_START = 16*NEIGHBORS + 256
VIEW = PATCH_START + 12*PATCHES
VERTICES = 25*4
PAGE_BITS = 9
MARK_TREE, TREE, PALM, BUILDING = 128, 1, 5, 6


class ExpandedVertices(Exception):
    """The current survey needs the original four bytes per vertex."""


class VertexCodec:
    """One 64-byte transfer per 5x5 mesh, with exact light and offset data.

    A halfword holds the signed twelve-bit elevation and low shade index
    nibble. The last fourteen bytes carry the other nibbles plus padding.
    A single table serves both North and all of the eastern crossings.
    """
    def __init__(self, compact):
        self.compact = compact
        self.stride = 64 if compact else VERTICES
        self.table_size = 1024 if compact else 0
        self.colors = {0: 0}  # Preserve zero-filled, unreachable records.

    def table(self):
        if not self.compact:
            return b''
        return b''.join(struct.pack('>I', c) for c in self.colors).ljust(self.table_size,b'\0')

    def packet(self, data):
        assert len(data)==VERTICES
        if not self.compact:
            return data
        out = bytearray(self.stride)
        for i, (y, bright, detail) in enumerate(struct.iter_unpack('>hBB', data)):
            # The RDP consumes the high three bytes as RGB. Keep the
            # original displacement and ambient shade in the low byte.
            if not -2048<=y<=2047 or bright+(detail&15)>255:
                raise ExpandedVertices
            shade = ((bright*0x010101+(detail&15))<<8) | detail
            key = self.colors.setdefault(shade,len(self.colors))
            if key>=256:
                raise ExpandedVertices
            struct.pack_into('>H',out,i*2,((y&4095)<<4)|(key&15))
            out[50+(i>>1)] |= (key>>4)<<(4*(i&1))
        return out


def geometry():
    """Use the cartridge's map offsets, bank assignments and open exits."""
    header = (SOURCE/'shore.h').read_text()
    data = (SOURCE/'shore_data.inc').read_text()
    origins = []
    for axis in 'xz':
        values = header.split(f'int16_t {axis}[]={{')[1].split('}')[0]
        origins.append([int(n) for n in values.split(',')])
    origins = dict(enumerate(zip(*origins), FIRST))
    assert tuple(origins) == tuple(range(FIRST, LAST+1))
    bounds = defaultdict(list)
    districts = {}
    for name, *record in re.findall(
            r'\[(\w+)\]=\{0x\w+,(\d+),(\d+),(\d+),(\d+),(\d+),', data):
        bank, x, z, w, d = map(int, record)
        bounds[bank].append((x, z, x+w, z+d))
        districts[name] = bank
    exits = header.split('bool coast_join(')[1].split('default:')[0]
    neighbors = defaultdict(set)
    for name, joins in re.findall(r'case (\w+):return ([^;]+);', exits):
        a = districts[name]
        for other in re.findall(r'b==(\w+)', joins):
            b = districts[other]
            assert a != b and a in origins and b in origins
            neighbors[a].add(b)
            neighbors[b].add(a)
    assert set(neighbors) == set(origins)
    return origins, bounds, neighbors, data


def roots_for(bank, scenery, data, height):
    offset, = struct.unpack_from('>I', scenery, 8 + bank*4)
    n, props, trees, palms = struct.unpack_from('>4I', scenery, offset)
    assert n == bank
    for start, count in ((800, trees), (2848, palms)):
        for i in range(count):
            x, z, h = struct.unpack_from('>BBh', scenery, offset+start+4*i)
            kind = (scenery[offset+3200+i//2] >> (4*(i&1))) & 15
            kind = PALM if start == 2848 else TREE+kind
            assert TREE <= kind <= PALM
            if h == -32768:
                # A very few trees on Route 55 sit on displaced rock.
                # These are only visible as distant crowns from Route 56.
                h = 4*height(x, z)
            yield x, z, kind, round(h/32)
    for i in range(props):
        x, z, kind = struct.unpack_from('>BBB', scenery, offset+5072+6*i)
        if kind == 2:
            yield x, z, 0, 0
    lots = data.split(f'coast_homes_{bank}[]={{')[1].split('};')[0]
    for j, lot in enumerate(re.findall(r'\{(\d+),(\d+),(\d+),(\d+),', lots)):
        x, z, w, d = map(int, lot)
        yield x, z, BUILDING+j, round(height(x+w//2, z+d//2)/8)


def source(bank, land, scenery, data):
    meta, size, _, _ = struct.unpack_from('>4I', land, 16 + bank*16)
    grid = struct.unpack_from('>783H', land, meta+512)
    assert sorted(p for p in grid if p) == list(range(1, max(grid)+1))
    base = meta + 2080

    def vertex(x, z):
        index, = struct.unpack_from('>H', land, base+2*((x>>3)+(z>>3)*30))
        off = base+1680+4*(index+((x>>1)&3)+2*(z&6))
        assert off+4 <= meta+size
        return land[off:off+4]

    def height(x, z):
        return struct.unpack_from('>h', vertex(x, z))[0]

    pages = bytearray(VERTICES * max(grid))
    for i, page in enumerate(grid):
        if not page:
            continue
        u, v = i%COLS*8, i//COLS*8
        start = VERTICES*(page-1)
        pages[start:start+VERTICES] = b''.join(vertex(x, z)
            for z in range(v, v+9, 2) for x in range(u, u+9, 2))
    roots = list(roots_for(bank, scenery, data, height))
    return grid, pages, roots, land[meta:meta+512]


def remap(palette, current):
    """Match Pinkan's separate berry palette to the current lit palette."""
    def colors(p):
        return [(i>>11, (i>>6)&31, (i>>1)&31, i&1) for i, in struct.iter_unpack('>H', p)]
    lookup = colors(current)
    out = []
    for r, g, b, alpha in colors(palette):
        def distance(i):
            x, y, z, _ = lookup[i]
            return 3*(x-r)**2+5*(y-g)**2+2*(z-b)**2
        out.append(min((i for i, p in enumerate(lookup) if p[3]==alpha), key=distance))
    return bytes(out)


def view(bank, origins, neighbors, bounds, sources, refs):
    current = sources[bank][3]
    index = bytearray(VIEW)
    roots = bytearray(4*ROOTS)
    base = cells = count = 0
    woods = sum(TREE <= k < PALM for _, _, k, _ in sources[bank][2])
    # An alternative TLUT is uploaded at most once, on the final neighbor.
    order = sorted(neighbors[bank], key=lambda d: (sources[d][3] != current, d))
    assert len(order) <= NEIGHBORS
    for n, remote in enumerate(order):
        grid, _, props, palette = sources[remote]
        if palette != current:
            assert n+1 == len(order) and FIRST in (bank, remote)
            index[PATCH_START-256:PATCH_START] = remap(palette, current)
        dx = origins[remote][0] - origins[bank][0]
        dz = origins[remote][1] - origins[bank][1]

        def distance2(x, z):
            x, z = x+dx, z+dz
            return min(max(x0-x, x-x1, 0)**2+max(z0-z, z-z1, 0)**2
                       for x0,z0,x1,z1 in bounds[bank])

        # Include the camera orbit and the diagonal corners of the
        # expanded frustum. Reefs and distant trees use radial cutoffs.
        patches = defaultdict(lambda: ([0]*4, []))
        for i, page in enumerate(grid):
            x, z = i%COLS, i//COLS
            if page and distance2(x*8+4, z*8+4) < 148**2:
                patches[x//2+16*(z//2)][0][(x&1)+2*(z&1)] = page
        for x, z, kind, y in props:
            dist = distance2(x, z)
            if dist >= (99 if not kind else 148 if kind>=BUILDING else 140)**2:
                continue
            if TREE <= kind < PALM and dist < 36**2:
                kind |= MARK_TREE
                woods += 1
            assert 0 <= y <= 255, (remote, x, z, y)
            patches[x//16+16*(z//16)][1].append((x, z, kind, y))
        first = cells
        for cell, (pages, props) in sorted(patches.items()):
            assert cells < PATCHES and count+len(props) <= ROOTS, (bank, cells, count)
            at = PATCH_START+cells*12
            struct.pack_into('>BB5H', index, at, cell, len(props), count, *pages)
            for i,page in enumerate(pages):
                if page:
                    refs[remote][page].append((index,at+4+2*i))
            for prop in props:
                struct.pack_into('>4B', roots, count*4, *prop)
                count += 1
            cells += 1
        x0, z0, x1, z1 = zip(*bounds[remote])
        struct.pack_into('>I3H6B', index, 16*n, 0, first, cells, base,
                         remote, int(palette!=current), min(x0), min(z0), max(x1), max(z1))
        base += max(grid)
    assert base <= COLS*ROWS and woods <= 512, (bank, base, woods)
    # Only the occupied prefix of each array is addressed by this view.
    del index[(PATCH_START+12*cells+15)&~15:]
    del roots[(4*count+15)&~15:]
    return index, roots


def assemble(land, scenery, start, codec):
    origins, bounds, neighbors, data = geometry()
    banks = range(FIRST,LAST+1)
    sources = {b: source(b,land,scenery,data) for b in banks}
    refs = {b:defaultdict(list) for b in banks}
    views = [view(b,origins,neighbors,bounds,sources,refs) for b in banks]
    blob = bytearray()
    offsets = {}
    for b in banks:
        offsets[b] = start+len(blob)
        vertices = sources[b][1]
        # Keep the original CI8 page in the low nine bits. Seven bits
        # select a vertex record up to 127 positions earlier. No extra
        # table read is needed on the cartridge, even across three banks.
        shared = {}
        for page,links in sorted(refs[b].items()):
            at = (page-1)*VERTICES
            packet = bytes(vertices[at:at+VERTICES])
            pos = shared.get(packet,0)
            if not pos or page-pos>=128:
                pos = 1+(start+len(blob)-offsets[b])//codec.stride
                # A long gap between visible areas can exceed the skip field.
                if page-pos>=128:
                    blob += bytes((page-pos-127)*codec.stride)
                    pos = page-127
                shared[packet] = pos
                blob += codec.packet(packet)
            assert 0<page<1<<PAGE_BITS and 0<=page-pos<128
            code = page | ((page-pos)<<PAGE_BITS)
            for index,where in links:
                struct.pack_into('>H',index,where,code)
        blob += bytes(-len(blob)%16)
    directory = bytearray()
    version = b'IWX3' if codec.compact else b'IWX2'
    for index,roots in views:
        for i in range(NEIGHBORS):
            district = index[16*i+10]
            if district:
                struct.pack_into('>I',index,16*i,offsets[district])
        directory += struct.pack('>4s3I',version,start+len(blob),len(index),len(roots))
        blob += index+roots
    return blob+directory
