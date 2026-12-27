"""Make the in-game Sea Map sheets from the same survey as the terrain.

Run after the district survey (build/survey/d*.dat). Production builds
only read filesystem/chart.bin. Each 16-byte projection stores the exact
transform used by the destination and player markers at runtime.
"""
import argparse
from math import floor, cos, sin
from pathlib import Path
from struct import pack
import subprocess
if __package__:
    from .qa_temp import scratch, scratch_env
    from .world.field_regions import REGIONS
    from .menu_pages import decode, encode
    from .map_editor.terrain import _palette
else:
    from qa_temp import scratch, scratch_env
    from world.field_regions import REGIONS
    from menu_pages import decode, encode
    from map_editor.terrain import _palette

ROOT = Path(__file__).resolve().parents[1]
TARGET = ROOT / 'filesystem/chart.bin'
INDOOR = (5, 8, 16, 18, 19)
W, H = 160, 144
SIZE = 16 + 32 + W*H//2
# Open water, grid/ripples, shallows, surf, reef, bank, roads, sand,
# lower and upper meadow, canopy and understory, rock, white, two roof colors.
WARM = ('155580 20668a 2695ab 65d3c3 ace9c6 a46552 fff0c3 f6d075 '
        'abda62 77c860 34875b 1b6253 665b5c fff7d8 e65a49 9e3c44')
JUNGLE = ('154665 1a5472 218a99 68d3ba aee9bb a56650 fff2c2 efc36f '
          'bbd958 7bb74c 23895d 145950 675858 fff7dd d9624c 8e3437')
CAVE = ('201f38 302948 354362 538c9c 85b7b6 714f60 e8c586 b99179 '
        'a18892 69566f 645473 4a3d5b 3f364f eddbb2 cc5e62 784965')


FROST = ('102845 18375c 2884a3 55baca 9be7ea 617aa3 fff8df e6f4fc '
         'd0ebf5 adcadf 6d99b5 245977 344866 f1fcff d84949 983d49')
AMBER = ('281930 372038 543354 52649c 9a8fb4 78362d f9d589 a66d4a '
         'cd8b63 b36e4a 7b4b42 54313d 3f2432 ffe39a f48a4b a54324')


def ink(district):
    if district in (14, 18, 19):
        scheme = FROST
    elif district == 16:
        scheme = AMBER
    else:
        scheme = CAVE if district in (5, 8) else JUNGLE if district in (2, 4, 13, 17) else WARM
    return [int(k, 16) for k in scheme.split()]


def n64(c):
    return ((c >> 8) & 0xf800) | ((c >> 5) & 0x7c0) | ((c >> 2) & 62) | 1


def sheet(path, district):
    record = path.read_bytes()
    width, height = record[:2]
    size = width*height
    assert len(record) == 2+size*3, path
    ground = record[2:2+size].decode('ascii')
    cover = record[2+size:2+size*2].decode('ascii')
    block = record[2+size*2:]
    if district == 18:
        # Walk collision merges rock floor and ice. Read the original
        # movement quadrants to distinguish slides, pits and ladders.
        import re
        data = (ROOT/'src/shore_data.inc').read_text(encoding='utf8')
        table = re.search(r'blocks_navel_1f,(quadrants_\d+),', data)[1]
        tiles = _palette(data, table)
        lookup = [tiles.get(k, '\0'*4).encode('ascii') for k in range(256)]
        special = bytes(lookup[b][(i//width & 2) + ((i%width & 2) >> 1)]
                        for i, b in enumerate(block))
        cover = ''.join(chr(s) if t != ' ' and s in b'IulS' else t
                        for t, s in zip(cover, special))
    occupied = [i for i, t in enumerate(cover) if t != ' ']
    left, right = min(i % width for i in occupied), max(i % width for i in occupied)+1
    top, bottom = min(occupied)//width, max(occupied)//width+1
    # Uniform scale across both axes. Leave a margin around the playable
    # edge for a ring and a location pin, including Route 49 North at z=0.
    cx2, cz2 = left+right, top+bottom
    step = min(256*(W-18)//(right-left), 256*(H-18)//(bottom-top))
    header = pack('>4s6H', b'IWC1', district, cx2, cz2, step, W, H)
    assert step > 0

    def source(u, v, du=0, dv=0):
        x = floor(cx2*.5+(u+.5+du-W*.5)*256/step)
        z = floor(cz2*.5+(v+.5+dv-H*.5)*256/step)
        if not (0 <= x < width and 0 <= z < height):
            return ' '
        k = z*width+x
        t = cover[k]
        # Don't chart a cuttable tree, NPC or item as a permanent object.
        if t in 'sbncmFTw':
            return ground[k]
        if t == 'u' and district != 18:
            return 'r'
        return t

    def sample(u, v):
        center = source(u, v)
        if step >= 256 or center in '=|H':
            return center
        # Keep a passable route visible when a shore channel or road
        # narrows to a single chart pixel. No erosion at larger scales.
        around = [source(u, v, du, dv) for du in (-.33, .33) for dv in (-.33, .33)]
        for c in '=|H':
            if around.count(c) >= 2:
                return c
        return center

    chart = [[sample(u, v) for u in range(W)] for v in range(H)]

    def at(u, v):
        return chart[v][u] if 0 <= u < W and 0 <= v < H else ' '

    # Beyond the movement boundary, the renderer fills up to eight
    # extra field units with solid trees. Scallop only that decoration
    # so the surveyed island doesn't have a square green picture frame.
    if district not in (0, 5):
        for v, row in enumerate(chart):
            for u, t in enumerate(row):
                if t not in 'WPK':
                    continue
                x = floor(cx2*.5+(u+.5-W*.5)*256/step)
                z = floor(cz2*.5+(v+.5-H*.5)*256/step)
                k = z*width+x
                if block[k] != 255:
                    continue
                near = round(3.3+1.8*cos(x*.31)+1.33*sin(z*.42))
                if not any(block[j*width+i] != 255
                           for j in range(max(0, z-near), min(height, z+near+1))
                           for i in range(max(0, x-near), min(width, x+near+1))):
                    row[u] = ' '

    # A chamfer distance transform washes deep sea into brighter
    # tidal water along the actual shoreline, not the map rectangle.
    water = ' ~hp,o'
    depth = [[64 if t in water else 0 for t in row] for row in chart]
    for step_y in (1, -1):
        ys = range(H) if step_y == 1 else reversed(range(H))
        for z in ys:
            xs = range(W) if step_y == 1 else reversed(range(W))
            for x in xs:
                for u, v, d in ((x-step_y, z, 2), (x, z-step_y, 2),
                                (x-step_y, z-step_y, 3), (x+step_y, z-step_y, 3)):
                    if 0 <= u < W and 0 <= v < H:
                        depth[z][x] = min(depth[z][x], depth[v][u]+d)

    def tint(x, z):
        t = chart[z][x]
        a, b = at(x-1, z), at(x+1, z)
        c, d = at(x, z-1), at(x, z+1)
        grid = (x-8) % 16 == 0 or (z-8) % 16 == 0
        if t == ' ' and district in INDOOR:
            return int(grid)
        if district in INDOOR:
            if district == 18:
                if t == 'I':
                    return 4 if c in 'Iu' else 3
                if t == 'u':
                    return 0
                if t in 'lS':
                    return 14
            if t == 'C':
                return 3
            if district == 16 and t in '~o':
                return 3 if a in '~o' and b in '~o' else 4
            if t == '#':
                return 11 if d == '#' else 5
            if t == 'r':
                return 8 if c != 'r' else 5 if d != 'r' else 11
            if t == '=':
                return 6
            # The blocked edges follow the actual cave walls, while the
            # walkable floor follows the original raised rock pattern.
            k = int(cz2*.5+(z+.5-H*.5)*256/step)*width + int(cx2*.5+(x+.5-W*.5)*256/step)
            if a in '#r' or c in '#r':
                return 10
            return 9 if block[k] % 3 else 8
        if t in ' ~hp' or t == 'o' and depth[z][x] > 14:
            limit = 12 if t != ' ' else 8
            r = depth[z][x]
            if r <= 2:
                return 4 if t != ' ' else 3
            if r <= limit:
                return 3 if grid else 2
            if r <= 2*limit:
                return 2 if grid else 1
            return int(grid)
        if t == ',':
            return 4 if d in '~ ' else 3
        if t == 'o':
            return 1 if d == 'o' else 12
        if t in 'rv<>#':
            if c not in '#vr<>':
                return 7
            return 12 if d not in '#vr<>' else 5
        if t in '=|':
            return 6 if t != '|' or z % 3 else 5
        if t == ':':
            return 6 if d in '~,' else 7
        if t == 'H':
            if d != 'H':
                return 15
            if c != 'H' and x % 3 == 0:
                return 13
            return 14
        if t in 'WPK':
            if c not in 'WPK' or a not in 'WPK':
                return 9
            if d not in 'WPK' or b not in 'WPK':
                return 11
            # Cartographic scallops: stagger treetops in connected woods.
            q = (x+3*(z//5 % 2)) % 6
            lip = (2, 1, 0, 0, 1, 2)[q]
            if z % 5 == lip:
                return 11
            return 9 if z % 5 == (lip+1) and q == 2 else 10
        if t in 'lg':
            return 9 if ((x+z*3)%5) else 10
        if c in 'WHK#' or a in 'WHK#':
            return 9
        return 8

    indices = [[tint(x, z) for x in range(W)] for z in range(H)]
    # Short pairs of wavelets in open water, avoiding grid intersections.
    if district not in INDOOR:
        for z in range(7, H-4, 11):
            for x in range(5+(z*11 % 23), W-6, 29):
                if all(depth[z][x+i] > 20 for i in range(-2, 6)):
                    indices[z][x:x+2] = [1, 1]
                    indices[z-1][x+2:x+4] = [1, 1]
    pairs = bytes((r[x] << 4) | r[x+1] for r in indices for x in range(0, W, 2))
    pixels = header+pack('>16H', *(n64(c) for c in ink(district)))+pairs
    assert len(pixels) == SIZE
    return pixels


def build(directory):
    pages = b''.join(sheet(directory/f'd{k}.dat', j) for j, k in enumerate(REGIONS))
    return encode(pages, SIZE)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    source = p.add_mutually_exclusive_group()
    source.add_argument('--survey', type=Path, default=ROOT/'build/survey')
    source.add_argument('--field', type=Path, help='run this host field surveyor in a temporary directory')
    p.add_argument('--check', action='store_true')
    a = p.parse_args()
    if a.field:
        with scratch('sea-chart-') as tmp:
            directory = Path(tmp)
            env = scratch_env(tmp)
            for area in REGIONS:
                dest = directory / f'd{area}.dat'
                subprocess.run([a.field.resolve(), dest, str(area)], env=env, check=True)
                if dest.stat().st_size != 2+3*228*216 or dest.read_bytes()[:2] != bytes([228,216]):
                    raise ValueError(f'Incomplete field survey for area {area}')
            bank = build(directory)
    else:
        bank = build(a.survey)
    if a.check:
        if TARGET.read_bytes() != bank:
            current = decode(TARGET.read_bytes(), len(REGIONS), SIZE)
            expected = decode(bank, len(REGIONS), SIZE)
            stale = [j for j in range(len(REGIONS))
                     if current[j*SIZE:(j+1)*SIZE] != expected[j*SIZE:(j+1)*SIZE]]
            raise SystemExit(f'Rebuild {TARGET} with make chart. Changed districts {stale}')
    else:
        TARGET.write_bytes(bank)
    print(f'{len(REGIONS)} Sea Map sheets, {len(bank)} bytes, {SIZE} decoded per sheet')
