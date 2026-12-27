"""Bake a compact, streaming view of the outdoor groups for the Fly camera.

The ground is sampled from the cartridge CI8 horizon pages. One 16-unit
square has 25 shared heights, a 32x32 tile, and up to twelve tree groups,
palms and buildings. Optional relief after the tile restores two-unit
profiles at cliffs and holds the smaller landmarks.
"""
import argparse
import math
import os
import sys
from collections import defaultdict
from functools import lru_cache
from typing import NamedTuple
if __package__:
    from .world.air_relief import relief_pages, LIMIT
    from .formats.monster_compact import _lz4, _expand
    from . import headlands
    from .world import kinnow
    from .pack_shores import distant_pages
    from .map_editor.shore_archive import directory
    from .far_ground import unpack_horizon
    from .field_packets import scenery
else:
    from world.air_relief import relief_pages, LIMIT
    from formats.monster_compact import _lz4, _expand
    import headlands
    from world import kinnow
    from pack_shores import distant_pages
    from map_editor.shore_archive import directory
    from far_ground import unpack_horizon
    from field_packets import scenery
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[1]
FS = ROOT/'filesystem'
SIDE = 16


class Grid(NamedTuple):
    w: int
    h: int
    x0: int
    z0: int
    capacity: int
    base: int

    @property
    def bits(self):
        # In-memory index only. The file stores a byte-sized row rank.
        return (self.capacity-1).bit_length()


def _layouts():
    header = (ROOT/'src/air_layout.h').read_text(encoding='utf8')
    default = re.search(r'^#define AIR_WIDE ([01])$', header, re.M).group(1)
    wide = os.getenv('AIR_WIDE', default)
    if wide not in ('0', '1'):
        raise ValueError('AIR_WIDE must be 0 or 1')
    fields = re.findall(r'AIR_(\w+)\s*=\s*AIR_WIDE\s*\?\s*(-?\d+)\s*:\s*(-?\d+)', header)
    values = {name:(int(normal),int(large)) for name,large,normal in fields}
    keys = ('COLUMNS','ROWS','ORIGIN_X','ORIGIN_Z','CAPACITY','BASE_BYTES')
    return tuple(Grid(*(values[k][i] for k in keys)) for i in (0,1)), int(wide)


GRIDS, WIDE = _layouts()
GRID = GRIDS[WIDE]
W, H, X0, Z0, CAPACITY, BASE = GRID
PAGE_SHIFT = GRID.bits
PAGE_MASK = (1<<PAGE_SHIFT)-1
PAGE = 1152
PROPS = 12
WOOD, BAMBOO, PINK, BLUSH, PALM = range(5)  # scenery.h, per-trunk tags
ORCHARD, FIR = 5, 6                       # Fly-only variants
ALPINE, HARBOR = 64, 128                  # high bits of a building style


def _atlas_limit(reason):
    hint = ('Update the wide grid and its memory limits.' if WIDE else
            'Set AIR_WIDE to 1 in src/air_layout.h and rebuild the atlas and game together.')
    raise ValueError(f'Fly atlas {reason}. {hint}')


def eastern_groups():
    """Use the continuous sea coordinates, with Pinkan as the shared anchor."""
    shore = (ROOT/'src/shore.h').read_text(encoding='utf8')
    data = (ROOT/'src/shore_data.inc').read_text(encoding='utf8')
    def displacements(axis, anchor):
        raw = shore.split(f'sea_origin_{axis}(', 1)[1].split('[]={', 1)[1].split('}', 1)[0]
        values = [int(n) for n in raw.split(',')]
        return [anchor + n - values[0] for n in values]
    dx, dz = displacements('x', 214), displacements('z', -298)
    areas = {}
    for name, *bounds in re.findall(
            r'\[(\w+)\]=\{0x[\da-fA-F]+,(\d+),(\d+),(\d+),(\d+),(\d+),', data):
        d, x, z, w, h = map(int, bounds)
        if not 10 <= d <= 15:
            continue
        u,v = dx[d-9],dz[d-9]
        areas[name] = (d,x,z,x+w,z+h,u,v)
    assert len(areas) == 12 and areas['ROUTE56_WEST'][1]+dx[1] == 418
    return areas


EAST = eastern_groups()
# Match sky_offset. The south part of Tangelo's column is displaced by
# one source block. The two coasts meet through the open sea.
# district, origin in its field, far edge, translation to flying coordinates
GROUPS = (
    (0,48,0,112,112,0,0), (0,0,112,132,212,0,0), (0,132,120,228,216,0,0),
    (1,32,116,112,196,-64,-120), (1,68,8,112,116,-64,-116),
    (1,112,36,192,116,-64,-116), (2,76,64,156,144,-62,-254),
    (3,56,28,96,68,-58,-394), (3,96,8,168,76,-58,-394),
    (3,96,76,148,204,-58,-394), (4,84,76,144,136,-10,-522),
    (6,32,76,156,112,78,-438), (6,112,8,156,76,78,-438),
    (6,76,112,156,212,78,-438), (7,64,104,136,172,110,-602),
    (7,68,64,168,104,110,-602), (7,76,24,140,64,110,-602),
    (9,20,68,124,188,214,-298), (9,20,28,124,68,214,-298),
    (9,124,100,204,172,214,-298),
    *EAST.values(),
)
OUTDOORS = sorted({g[0] for g in GROUPS})
OFFSETS = {d: next(g[-2:] for g in GROUPS if g[0] == d) for d in OUTDOORS}
VISIBLE = GROUPS + tuple((*bounds, *OFFSETS[bounds[0]]) for bounds in headlands.APRONS)


def within(area, d, x, z):
    bank,l,t,r,b,_,_ = EAST[area]
    return d == bank and l <= x < r and t <= z < b


def group_index():
    """Avoid scanning all 32 rectangles for every half-unit ground texel."""
    result = defaultdict(list)
    for rect in VISIBLE:
        d,l,t,r,b,u,v = rect
        if not (X0<=l+u<r+u<=X0+W*SIDE and Z0<=t+v<b+v<=Z0+H*SIDE):
            _atlas_limit(f'district {d} rectangle ({l+u},{t+v})..({r+u},{b+v}) '
                         f'is outside the {W}x{H} grid')
        for j in range((t+v)//SIDE, (b+v-1)//SIDE+1):
            for i in range((l+u)//SIDE, (r+u-1)//SIDE+1):
                result[i,j].append(rect)
    return dict(result)


INDEX = group_index()


def field(x, z):
    for d, l, t, r, b, u, v in INDEX.get((int(x//SIDE),int(z//SIDE)), ()):
        if l+u <= x < r+u and t+v <= z < b+v:
            return d, x-u, z-v
    return -1, 0, 0


def forest_edges():
    """Grow outside the same land borders the walkers see at ground level."""
    text = (ROOT/'src/border.inc').read_text(encoding='utf-8')
    segments = re.findall(
        r'\{DIST_([A-Z]+),(\d+),(\d+),(\d+),(-?\d+),(-?\d+),(\d+)\}', text)
    districts = ('VALENCIA', 'TANGELO', 'JUNGLE', 'MIKAN', 'THICKET')
    assert segments and set(s[0] for s in segments) == set(districts[1:])
    ridge = {}
    cane = set()
    for name, *spec in segments:
        d = districts.index(name)
        x,z,length,nx,nz,bamboo = map(int, spec)
        assert 0 <= bamboo <= length
        ox,oz = next(g[-2:] for g in GROUPS if g[0] == d)
        # The entire northern apron of Tangelo shares Route 51's grid.
        if d == 1:
            oz = -116
        for t in range(-14, length+14):
            u = x+ox+(t if nz else 0)
            v = z+oz+(t if nx else 0)
            width = 15.6 + 2.8*math.cos(.12*u+.06*v) + 3.2*math.sin(.29*v-.22*u)
            if d == 1 and nz>0:
                width *= .61
            end = max(0, -t, t-length)
            for j in range(24):
                # Negative normals include the previous integer cell.
                i,k = u+(j+(nx<0))*nx, v+(j+(nz<0))*nz
                extent = width - math.hypot(end, j)
                if extent<=0 or field(i+.5,k+.5)[0] >= 0:
                    continue
                level = max(0., min(extent, j+1.0))
                height = int(5+level*(4.1+1.15*math.sin(i*.22+k*.25)))
                if height > ridge.get((i,k),0):
                    ridge[i,k] = height
                    if bamboo and (bamboo == length or t < bamboo):
                        cane.add((i,k))
                    else:
                        cane.discard((i,k))
    return ridge, cane


def rgb(c):
    return c >> 11, (c >> 6) & 31, (c >> 1) & 31


def kinnow_streets(palette):
    """Keep the city's asphalt blue and its crossings legible from above."""
    # The tropical palette has many repeated inks. tone() always picks
    # the first occurrence, so a later copy is free for a regional color
    # without remapping any other island's texels or increasing the TLUT.
    inks = struct.unpack('>256H', palette)
    slots = [i for i in range(2, 256) if inks[i] in inks[1:i]]
    colors = ((7, 11, 16), (8, 12, 17), (9, 14, 19), (17, 21, 25),
              (26, 28, 29), (31, 24, 9), (29, 30, 30), (21, 25, 28))
    assert len(slots) >= len(colors)
    for i, (r,g,b) in zip(slots, colors):
        struct.pack_into('>H', palette, i*2, r<<11 | g<<6 | b<<1 | 1)
    dark, road, lit, edge, curb, gold, white, quay = slots[:len(colors)]
    cross_x = [a for a,b,c,d in kinnow.ROADS if a==c]
    cross_z = [b for a,b,c,d in kinnow.ROADS if b==d]

    def paint(x, z, original):
        # A center dash is thinner than one overhead sample. Rasterize
        # it at one texel, leaving the crossings clear in both directions.
        best = 99
        ink = original
        for a,b,c,d in kinnow.ROADS:
            dist = max(a-x, x-c, b-z, z-d)
            if dist >= best or dist > 2.26:
                continue
            best = dist
            if dist > 2:
                ink = curb
                continue
            if a == c:
                u,v,start,end,cross = z,x-a,b,d,cross_z
            else:
                u,v,start,end,cross = x,z-b,a,c,cross_x
            ink = dark if dist > 1.5 else lit if u % 3 < .5 else road
            stop = min(abs(u-k) for k in cross)
            if start < u < end:
                if 2.39 < stop <= 3.41 and v % 1 < .5:
                    ink = white
                elif stop > 3.5 and 0 < v < .5 and u % 2.25 < 1.13:
                    ink = gold
        if best < 99:
            return ink
        a,b,c,d = kinnow.QUAY
        if a <= x < c and b+6 <= z < d:
            return edge if x % 4 < .5 or z % 4 < .5 else quay
        return original
    return paint


# Group displacements use 16-byte cache lines. A 16-bit group base
# addresses 2 MiB in IWF6..8 and 8 MiB in the larger IWF9 directory.
UNIT, GROUP = 16, 8


def _directory(grid, previous=False):
    w,h,_,_,cap,_ = grid
    fmt = f'>4sHHII512s{h+2}H{cap}H{cap}s{w*h}s'
    if not previous:
        fmt += f'{cap//GROUP}H'
    # 64 eviction ranks, padding if required and the visibility mask.
    pad = 72 + (-(struct.calcsize(fmt)+72) % UNIT)
    return struct.Struct(fmt+f'{pad}x')


_DIRECTORIES = tuple(map(_directory, GRIDS))
DIRECTORY = _DIRECTORIES[WIDE]
_PREVIOUS = _directory(GRIDS[0], previous=True)
CLEAR, TRAILING = 64, 128
SPARSE = CLEAR | TRAILING
SPARSE_GAIN = 128  # Keep direct transfers when they cost fewer than eight extra lines.
LZ_GAIN = 128      # Charge against the best existing representation, including padding.


def _lengths(props, marks, profile):
    """Lengths in cache lines, including the 56- and 112-byte headers."""
    assert 0<=props<=PROPS and 0<=marks<=(LIMIT if profile else 0)
    return (56+6*props+15)//UNIT, (112+6*marks+15)//UNIT if profile else 0


def _texture(image):
    """Use the longest end trim unless dropping interior zeros earns enough."""
    lead = (1024-len(image.lstrip(b'\0'))) & -UNIT
    end = (1024-len(image.rstrip(b'\0'))) & -UNIT
    if lead==1024:
        return CLEAR, b''
    mode, direct = (TRAILING, image[:1024-end]) if end>lead else (0, image[lead:])
    words = [image[i:i+8] for i in range(0,1024,8)]
    keep = bytearray(any(word) for word in words)
    # The last payload word must end flush with the descriptor so an
    # in-place forward expansion can never catch an unread word. For an
    # odd count keep one real zero in the stream instead of padding it.
    if sum(keep)&1:
        keep[keep.rindex(0)] = 1
    if UNIT + 8*sum(keep) + SPARSE_GAIN > len(direct):
        return mode, direct
    bits = sum(flag<<i for i,flag in enumerate(keep))
    masks = struct.pack('>QQ',bits&0xffffffffffffffff,bits>>64)
    return SPARSE, masks + b''.join(word for word,flag in zip(words,keep) if flag)


def _expand_texture(image):
    assert 32<=len(image)<1024 and len(image)%UNIT==0
    low, high = struct.unpack_from('>QQ',image)
    bits = low | high<<64
    raw = bytearray(1024)
    pos = UNIT
    for i in range(128):
        if bits>>i&1:
            assert pos+8<=len(image)
            raw[8*i:8*i+8] = image[pos:pos+8]
            pos += 8
    assert pos==len(image)
    return raw


def _pack_texture(image):
    """Keep cheap direct/word transfers. Only compact a substantial further saving."""
    mode, texture = _texture(image)
    if len(texture) >= LZ_GAIN + 2*UNIT:
        # CLEAR with an occupied image is new in IWF8. Place the compressed
        # bytes flush against the descriptor and save the last line literally
        # at the front. Decoding in place then has a full line of headroom.
        block = _lz4(bytes(image[:-UNIT]), short=True)
        size = (UNIT + 2 + len(block) + UNIT-1) & -UNIT
        if size + LZ_GAIN <= len(texture):
            header = image[-UNIT:] + struct.pack('>H', len(block))
            return CLEAR, header.ljust(size-len(block), b'\0') + block
    return mode, texture


def _expand_lz(image):
    assert 2*UNIT<=len(image)<1024 and len(image)%UNIT==0
    size, = struct.unpack_from('>H', image, UNIT)
    assert size and UNIT+2<=len(image)-size<2*UNIT+2
    assert not any(image[UNIT+2:-size])
    return _expand(image[-size:], 1024-UNIT, short=True) + image[:UNIT]


def unpack_routes(data):
    """Read either grid, regardless of build selection, including older layouts."""
    previous = data[:4]==b'IWF5'
    wide = data[:4]==b'IWF9'
    grid = GRIDS[wide]
    cap = grid.capacity
    header = _PREVIOUS if previous else _DIRECTORIES[wide]
    magic,w,h,count,size,palette,*tables = header.unpack_from(data)
    assert magic in (b'IWF5', b'IWF6', b'IWF7', b'IWF8', b'IWF9')
    assert (w,h)==(grid.w,grid.h) and count<cap
    assert _DIRECTORIES[wide].size==(24864 if wide else 8544) and header.size+size==len(data)
    row = tables[:h+2]
    lines = tables[h+2:h+2+cap]
    flags, cells, *bases = tables[h+2+cap:]

    def offset(page):
        if previous:
            return header.size + 2*UNIT*lines[page]
        return header.size + grid.base*bases[page//GROUP] + UNIT*(lines[page]>>6)

    assert row[h]==count and offset(0)==header.size and offset(count)==len(data)
    index,raw,relief = [],bytearray(),bytearray()
    for i,cell in enumerate(cells):
        page = len(raw)//PAGE
        if i%w==0:
            assert row[i//w]==page
        if cell<64:
            index.append(cell<<grid.bits)
            continue
        assert page<count and cell==128+page-row[i//w]
        flags_here = flags[page]
        index.append(((flags_here&63)<<grid.bits) | (page+1))
        a,b = offset(page),offset(page+1)
        if previous:
            body_len, extra_len = 128, 256 if flags_here&64 else 0
        else:
            code = lines[page]&63
            body_len = UNIT*(4+code%5)
            extra_len = UNIT*(6+code//5) if code>=5 else 0
        image_end = b-extra_len-body_len
        assert 0<=image_end-a<=1024 and extra_len<=256 and b<=len(data)
        image = data[a:image_end]
        body = data[image_end:b-extra_len]
        n,_,profile,marks = struct.unpack_from('>BBHB', body, 50)
        assert profile==(len(relief)//256+1 if extra_len else 0)
        lengths = _lengths(n, marks, profile)
        mode = flags_here & SPARSE
        if not previous:
            assert lengths==(body_len//UNIT,extra_len//UNIT)
            assert image or mode==CLEAR
            assert len(image)<1024 or not mode
        if not previous and mode==SPARSE:
            assert magic in (b'IWF7', b'IWF8', b'IWF9')
            raw += _expand_texture(image)
        elif not previous and mode==CLEAR and image:
            assert magic in (b'IWF8', b'IWF9')
            raw += _expand_lz(image)
        else:
            raw += image.ljust(1024,b'\0') if flags_here&TRAILING else image.rjust(1024,b'\0')
        raw += body.ljust(128,b'\0')
        if extra_len:
            relief += data[b-extra_len:b].ljust(256,b'\0')
    assert len(raw)==count*PAGE
    return index,palette,raw,relief


def pack_routes(index, palette, raw, relief):
    """Keep one direct texture DMA and one optional relief DMA per page."""
    if len(raw)//PAGE>=CAPACITY:
        _atlas_limit(f'needs {len(raw)//PAGE} pages, but this grid holds {CAPACITY-1}')
    cells,flags,stream = bytearray(),bytearray(),bytearray()
    row,lines,bases = [],[],[]

    def record(code):
        if len(lines)%GROUP==0:
            bases.append(len(stream)//BASE)
        delta = (len(stream)-BASE*bases[-1])//UNIT
        assert len(stream)%UNIT==0 and delta<1024 and code<64
        lines.append((delta<<6)|code)

    for i,entry in enumerate(index):
        page = len(flags)
        if i%W==0:
            row.append(page)
        height = entry>>PAGE_SHIFT
        assert height<64
        if not entry&PAGE_MASK:
            cells.append(height)
            continue
        assert entry&PAGE_MASK==page+1
        cells.append(128+page-row[-1])
        tile = raw[page*PAGE:(page+1)*PAGE]
        image,body = tile[:1024],tile[1024:]
        mode, texture = _pack_texture(image)
        n,_,profile,marks = struct.unpack_from('>BBHB', body, 50)
        body_lines,extra_lines = _lengths(n, marks, profile)
        # Five body lengths (4..8) and eleven relief lengths (0 or 7..16).
        record(body_lines-4+5*(extra_lines-6 if profile else 0))
        flags.append(height | mode)
        stream += texture
        stream += body[:body_lines*UNIT]
        if profile:
            pos = (profile-1)*256
            stream += relief[pos:pos+extra_lines*UNIT]
    record(0)
    count = len(flags)
    assert count<CAPACITY and bases[-1]<65536
    row += [count,0]
    lines += [0]*(CAPACITY-len(lines))
    bases += [0]*(CAPACITY//GROUP-len(bases))
    data = DIRECTORY.pack(b'IWF9' if WIDE else b'IWF8',W,H,count,len(stream),
                          palette,*row,*lines,flags,cells,*bases)+stream
    assert unpack_routes(data)==(index,palette,raw,relief)
    return data


def _field_height(y, district, x, z):
    # Fly stores sixteenths in one byte and rounds field samples to eighths.
    # The last 1/16 below 16 would round to 256. Keep the highest even byte.
    if y >= 16:
        raise ValueError(f'Fly height {y} at district {district} ({x}, {z}) must be below 16')
    return max(2, min(254, round(y*8)*2))


def generate():
    shores = (FS/'shores.bin').read_bytes()
    entries, _ = directory(shores)
    coast = unpack_horizon((FS/'horizon.ci8').read_bytes())
    roots = scenery((FS/'scenery.bin').read_bytes(), expand=True)
    if (struct.unpack_from('>4sI', roots) != (b'IWO3', len(entries))
            or len(entries) <= max(OUTDOORS)):
        raise ValueError('Rebuild terrain and scenery together before Fly')
    palettes, pages, bases = [], [], []
    for d in range(max(OUTDOORS)+1):
        meta = entries[d][0]
        palettes.append([rgb(c) for c in struct.unpack_from('>256H', shores, meta)])
        pages.append(struct.unpack_from('>783H', shores, meta+512))
        bases.append((coast if not d else distant_pages(shores,d), 0))

    @lru_cache(maxsize=None)
    def tone(r, g, b):
        return min(range(1,256), key=lambda i:
                   sum((a-c)**2 for a,c in zip(palettes[0][i], (r,g,b))))

    colors = [bytes([0]+[tone(*c) for c in palette[1:]]) for palette in palettes]
    meta = entries[0][0]
    ink = bytearray(shores[meta:meta+512])
    street = kinnow_streets(ink)
    lime = [tone(10+i,19+i,6+i) for i in range(5)]
    woods = [tone(4+i,13+i,5+i) for i in range(5)]
    fern = [tone(7+i,16+i,7+i) for i in range(5)]
    sand = [tone(26+i,22+i,13+i) for i in range(5)]
    stone = [tone(15+i,10+i,7+i) for i in range(5)]
    snow = [tone(22+i,26+i,27+i) for i in range(5)]
    grove = [tone(14+i,22+i,6+i) for i in range(5)]
    meadow = [tone(20+i,27+i,9+i) for i in range(5)]
    ridges, cane = forest_edges()
    sample = headlands.terrain_sample(shores)
    caps, rises, crowns = headlands.atlas(sample, OFFSETS)
    headlands.check_clearings(caps, crowns, OFFSETS, field)
    clearings = [(x+OFFSETS[d][0], z+OFFSETS[d][1], y)
                 for d, (x,z,y) in headlands.GLADES.items()]
    shadows = {}
    # The offices are drawn separately from the ground pages. Keep the
    # masonry anchored to the green slopes with a short, soft shadow in
    # the trees' lighting direction, clipped to the new hillside.
    city_bank, *_, ox, oz = EAST['KINNOW']
    for x,z,w,d,_,_ in headlands.KINNOW_HILLS:
        for u in range(-5, 2*w+3):
            for v in range(-3, 2*d+5):
                point = 2*(x+ox)+u, 2*(z+oz)+v
                if point not in caps:
                    continue
                distance = max(-u-2, u-2*w+3, 2-v, v-2*d-1, 0)
                shadows[point] = min(16, 9+2*distance)

    def shaded(color, point):
        shade = shadows.get(point)
        if shade and color:
            r,g,b = palettes[0][color]
            return tone(r*shade//16, g*shade//16, (b*shade+4)//16)
        return color

    def pixel(x,z):
        noise = (int(x*13.1)^int(z*29.1)) % 5
        # A hidden shelf behind the hangar and a clearing within the
        # jungle canopy. Their entrances are below a safe glide height.
        cove = (x-12)**2+(z-119)**2
        jungle = (x-27)**2+(z+141)**2
        if cove < 78+math.sin(.9*x+.56*z)*6:
            return sand[noise]
        if jungle < 61:
            return lime[noise]
        d, a, b = field(x,z)
        if d>=0:
            p = pages[d][int(a//8)+int(b//8)*29]
            if p:
                data, start = bases[d]
                idx = start+(p-1)*1024+int(a%8*3.75+1)+32*int(b%8*3.75+.5)
                color = colors[d][data[idx]]
                # Dappled shade belongs to the atlas, so it cannot pop
                # or float above a slope when a tree drops a detail level.
                color = shaded(color, (int(2*x),int(2*z)))
                # Shade uses the unmodified tropical palette. Apply the
                # city's additional inks only after that conversion.
                if color and d==EAST['KINNOW'][0] and within('KINNOW', d, a, b):
                    return street(a,b,color)
                return color
        point = math.floor(2*x), math.floor(2*z)
        cap = caps.get(point)
        if cap:
            district, kind, band, rise = cap
            ripple = math.sin(.9*x+.56*z) + .5*math.sin(.31*x-.97*z)
            if kind == headlands.SNOW:
                ink = snow
            elif kind == headlands.STONE and (band == 2 or
                    (band and rise < 4.8+ripple) or rise < 1.7+.6*ripple):
                ink = stone
            elif band == 2:
                ink = stone if kind == headlands.PINK else sand
            elif district == city_bank and kind == headlands.WOODS:
                ink = fern if rise > 2.2+.6*ripple else lime
            elif district == 9:
                ink = grove if rise < 3.6+.65*ripple else lime
            else:
                ink = woods if rise > .95+.28*ripple else lime
            for cx, cz, _ in clearings:
                if (x-cx)**2 + (z-cz)**2 < 54+5*ripple:
                    ink = sand if kind == headlands.WOODS else meadow
            return shaded(ink[noise], point)
        level = ridges.get((math.floor(x),math.floor(z)))
        if level:
            return (woods if level>10 else lime)[noise]
        return 0

    @lru_cache(maxsize=None)
    def ground(d,x,z):
        u, v = min(227,max(0,int(x))),min(215,max(0,int(z)))
        y, value = sample(d, u&~1, v&~1)
        return y/128, value

    @lru_cache(maxsize=None)
    def elevation(x,z):
        if (x-12)**2+(z-119)**2 < 80:
            return 12,246
        d,a,b = field(x,z)
        if d<0:
            y = rises.get((x,z))
            if y is not None:
                for cx, cz, level in clearings:
                    if (x-cx)**2+(z-cz)**2 <= 49:
                        return round(level*16), 245
                slope = rises.get((x-2,z),y)-rises.get((x+2,z),y)
                slope += .5*(rises.get((x,z+2),y)-rises.get((x,z-2),y))
                return max(2,round(y*8)*2), max(135,min(249,round(218+10*slope)))
            h = ridges.get((x,z), 0)
            return (2*round(h*2/3),218) if h else (2,211)
        y, value = ground(d,a,b)
        # The west-facing light breaks up a long wall into bright shoulders
        # and darker returns. Preserve the field's own shade on flat paths.
        if y > 1.25:
            west = ground(d,a-2,b)[0] - ground(d,a+2,b)[0]
            south = ground(d,a,b+2)[0] - ground(d,a,b-2)[0]
            value = max(102,min(255,round(value+max(-33,min(20,4*west+2*south)))))
        return _field_height(y, d, a, b), value

    def project(d,x,z):
        for group,l,t,r,b,u,v in VISIBLE:
            if group==d and l<=x<r and t<=z<b:
                return x+u,z+v
        return None
    props = defaultdict(list)
    def insert(d,x,z,kind,w=0,h=0):
        pt = project(d,x,z)
        if pt is None:
            return
        a,b = pt
        if kind<4 and ((a-27)**2+(b+141)**2 < 56 or (a-12)**2+(b-119)**2 < 64):
            return
        i,j = int((a-X0)//SIDE), int((b-Z0)//SIDE)
        assert 0<=i<W and 0<=j<H
        props[j*W+i].append((round((a-X0-i*SIDE)*8),round((b-Z0-j*SIDE)*8),0,kind,w,h))

    for d in OUTDOORS:
        start, = struct.unpack_from('>I',roots,8+4*d)
        _, n, trees, palms = struct.unpack_from('>4I',roots,start)
        for at, count, first in [(800,trees,0),(2848,palms,512)]:
            for i in range(count):
                x,z = struct.unpack_from('>BB',roots,start+at+i*4)
                tag = (roots[start+3200+(first+i)//2] >> (4*(i&1))) & 15
                assert tag <= PALM and (first or tag != PALM)
                # Same field snow line as east_surface.py and scene.c.
                if tag == WOOD and d == EAST['NAVEL'][0] and (x >= 128 or (x >= 89 and z < 141)):
                    tag = FIR
                # For vegetation the last byte is free. Store the exact field
                # species without enlarging the fixed 1,152-byte Fly pages.
                insert(d,x+.5,z+.5,2 if tag == PALM else 1,((x*37)^(z*51))&255,tag)
        for i in range(n):
            x,z,kind = struct.unpack_from('>BBB',roots,start+5072+i*6)
            if kind==2 and ((x^z)&3)==0:
                insert(d,x+.5,z+.5,0)
    # Reuse the exact footprint for every building with a 3D roof.
    text = (ROOT/'src/shore_data.inc').read_text(encoding='utf-8')
    # Grepa trees occupy their four scripted cells, even on visits where
    # the player has already picked the berry.
    fruit = text.split('Spot coast_spots_13[]={',1)[1].split('};',1)[0]
    trees = re.findall(r'\{(\d+),(\d+),BERRY,',fruit)
    assert len(trees)==4
    for x,z in trees:
        insert(13,int(x),int(z),1,(int(x)*37 ^ int(z)*51)&255,ORCHARD)
    world = (ROOT/'src/world.h').read_text(encoding='utf-8')
    names = re.findall(r'([A-Z_]+)_STYLE',world[world.index("enum { HOME_STYLE"):].split("};",1)[0])
    assert len(names)==len(set(names)) and names[-1]=='CLOSED'
    styles = {name: 4+i for i,name in enumerate(names)}
    buildings = 0
    for d in OUTDOORS:
        source = (ROOT/'src/world.c').read_text(encoding='utf-8') if not d else text
        name = 'island_homes' if not d else f'coast_homes_{d}'
        contents = source.split('Building '+name+'[',1)[1].split('};',1)[0]
        for west,x,z,w,h,style in re.findall(
                r'\{(WEST\+)?(\d+),(\d+),(\d+),(\d+),-?\d+,([A-Z_]+)_STYLE\}', contents):
            x,z,w,h = map(int,(x,z,w,h))
            x,z = x+bool(west)*48+w/2,z+h/2
            district = ALPINE if within('NAVEL',d,x,z) else HARBOR if within('MORO',d,x,z) else 0
            assert styles[style] < ALPINE
            insert(d,x,z,styles[style]|district,w,h)
            buildings+=1
    assert buildings>=29

    def off_grid_tree(x,z,seed,tag):
        i,j = int((x-X0)//SIDE), int((z-Z0)//SIDE)
        assert 0<=i<W and 0<=j<H
        props[j*W+i].append((round(8*(x%SIDE)),round(8*(z%SIDE)),0,
                             2 if tag==PALM else 1,seed,tag))

    for x,z,kind,seed in crowns:
        tag = (WOOD, WOOD, PINK if seed & 1 else BLUSH, FIR)[kind]
        off_grid_tree(x,z,seed,tag)
    palm_start = len(headlands.KINNOW_GROVE)-headlands.KINNOW_PALMS
    for i, (x,z,_) in enumerate(headlands.KINNOW_GROVE):
        off_grid_tree(x+ox,z+oz,(x*37 ^ z*51)&255,PALM if i>=palm_start else WOOD)

    # Vary the silhouettes outside the field without baking a large
    # additional tree list. Keep both hidden landing circles clear.
    for (x,z), h in sorted(ridges.items()):
        if h<11 or (x-27)**2 + (z+141)**2<61 or (2*x+1,2*z+1) in caps:
            continue
        seed = (x//5*21757 ^ z//5*37397) & 0xffffffff
        if x%5!=1+seed%3 or z%5!=1+(seed>>3)%3:
            continue
        i,j = (x-X0)//SIDE,(z-Z0)//SIDE
        if 0<=i<W and 0<=j<H:
            props[j*W+i].append((8*(x%16)+4,8*(z%16)+4,h,1,seed&255,
                                 BAMBOO if (x,z) in cane else WOOD))
    for x,z in [(6,115),(18,116),(5,119),(19,120)]:
        i,j=(x-X0)//SIDE,(z-Z0)//SIDE
        props[j*W+i].append((8*(x%16),8*(z%16),9,2,(x*23+z)&255,PALM))
    for key, local in props.items():
        # Preserve buildings and characteristic groves on busy shore pages.
        # Shadows and geometry must describe the same twelve objects.
        local.sort(key=lambda p:(-3 if p[3]==1 and p[5] in (BAMBOO,PINK,ORCHARD) else -p[3],p[4]))
        del local[PROPS:]
        for a,b,_,kind,w,_ in local:
            if kind not in (1,2):
                continue
            x = 2*(X0 + key%W*SIDE)+a//4-1
            z = 2*(Z0 + key//W*SIDE)+b//4+1
            radius = 5 if kind==1 else 4
            for u in range(-radius,radius+1):
                for v in range(-radius,radius+1):
                    d2 = u*u+v*v
                    if d2<radius*radius:
                        point = (x+u,z+v)
                        shadow = 10 + d2*6//(radius*radius)
                        shadows[point] = min(shadow,shadows.get(point,16))

    profiles, marks, lifts = relief_pages(ROOT, project, elevation, props, W, H, X0, Z0)
    index = [a << PAGE_SHIFT for a in lifts]
    extra = bytearray()
    raw = bytearray()
    seen = 0
    for j in range(H):
        for i in range(W):
            idx = j*W+i
            x,z = X0+i*SIDE,Z0+j*SIDE
            texels = bytes(pixel(x+(u+.5)/2,z+(v+.5)/2) for v in range(32) for u in range(32))
            group = props[idx]
            if not any(texels) and not group and idx not in marks:
                continue
            # A duplicated edge sample has the same height on both pages.
            verts = [elevation(x+4*a,z+4*b) for b in range(5) for a in range(5)]
            detail = 0
            high = max(h for h,v in verts)
            accents = marks.get(idx, b'')
            if idx in profiles:
                grid = profiles[idx]
                high = max(h for h,v in grid)
                detail = len(extra)//256 + 1
                inner = [p for k,p in enumerate(grid) if (k%9 | k//9) & 1]
                extra += bytes(h for h,v in inner) + bytes(v for h,v in inner)
                extra += accents + bytes(6*LIMIT-len(accents))
                assert len(extra)==detail*256
            body = bytes(h for h,v in verts)+bytes(v for h,v in verts)
            body += struct.pack('>BBHBx',len(group), high, detail, len(accents)//6)
            body += b''.join(bytes(p) for p in group)+bytes(6*(PROPS-len(group)))
            seen += sum(p[3]>=4 for p in group)
            assert len(body)==128
            if len(raw)//PAGE+1 >= CAPACITY:
                _atlas_limit(f'exceeds the limit of {CAPACITY-1} pages at ({x},{z})')
            index[idx] |= len(raw)//PAGE+1
            raw.extend(texels+body)
    assert seen==buildings
    assert sum(p[3]==1 and p[5]==ORCHARD for group in props.values() for p in group)==4
    return pack_routes(index,ink,raw,extra)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    output=parser.add_mutually_exclusive_group()
    output.add_argument('--check',action='store_true')
    output.add_argument('--stdout',action='store_true',
                        help='stream a test atlas to tests/air_routes.c without updating the ROM assets')
    args=parser.parse_args()
    path=FS/'routes.bin'
    data=generate()
    if args.stdout:
        sys.stdout.buffer.write(data)
        sys.exit(0)
    if args.check:
        assert data==path.read_bytes(), 'Fly atlas is stale'
    else:
        path.write_bytes(data)
    print(f'Fly atlas covers {len(GROUPS)+1} maps, {struct.unpack_from(">I",data,8)[0]} streaming pages, {len(data):,} bytes')
