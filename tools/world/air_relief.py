"""Bake the field's ridge profiles and small landmarks into sparse Fly pages."""
import math
import re
from collections import defaultdict

# Matches the relief extension in air_land.inc. All coordinates in this
# file are field units. Project through the same district seam as the base.
ROCK, CROWN, AWNING, CRATES, CASKS, RAIL, ICE, SNOW = range(1, 9)
LIMIT = 24


def landmarks(root, project):
    cliffs = (root/'src/sea_cliffs.inc').read_text(encoding='utf8')
    regions = dict(VALENCIA=0, TANGELO=1, SUNBURST=6, MANDARIN=7, PINKAN=9,
                   FUKUHARA=10, KINNOW=11, ROUTE57=12, GRAPEFRUITS=13, NAVEL=14, MORO=15)
    formations = re.findall(r'FORM\((\w+),([A-Z0-9_]+),\d+,\d+,\d+,(\d+)\)', cliffs)
    assert formations
    for name, district, tall in formations:
        def rows(suffix):
            table = cliffs.split(f' {name}_{suffix}[]={{', 1)[1].split('};', 1)[0]
            return [tuple(map(int, a.split(','))) for a in re.findall(r'\{([\d, ]+)\}', table)]
        d = regions[district]
        rock, crown = (ICE,SNOW) if name=='summit' else (ROCK,CROWN)
        for x, z, n, width, rise in rows('shelves'):
            assert n in (0, 2, 4, 6) and width < 32
            yield *project(d, x, z), rock, n*32+width, rise
        for row, (x, z, n, length) in enumerate(rows('rows')):
            dx, dz = [(0, -2), (2, 0), (0, 2), (-2, 0)][n//2]
            for i in range(length):
                yield *project(d, x+dx*i, z+dz*i), crown, n, int(row < int(tall))

    # Stalls have no Building record. Read their footprints and the runs of
    # barrels, baskets and fence posts directly from Sunburst's town blocks.
    shore = (root/'src/shore_data.inc').read_text(encoding='utf8')
    blocks = shore.split(' blocks_sunburst[]={', 1)[1].split('};', 1)[0]
    left, top, span = map(int, re.search(r'\[SUNBURST\]=\{\w+,6,(\d+),(\d+),(\d+),', shore).groups())
    for i, code in enumerate(re.findall(r'0x([0-9a-f]+)', blocks)):
        x, z = (i % (span//4))*4+left, (i // (span//4))*4+top
        b = int(code, 16)
        if b == 0x40:
            yield *project(6, x+2, z+2), AWNING, ((x == 132)+2*(z == 144)), 0
        elif 100 <= x <= 136 and 136 <= z <= 164:
            if b in (0xf5, 0xd2, 0x41, 0xce, 0xd1, 0xf7, 0x37, 0xdf, 0xd3):
                off = 1 if b == 0x41 else 3 if b in (0xce, 0xd1) else 2
                kind = CASKS if b in (0xd3, 0xdf) else CRATES
                yield *project(6, x+off, z+2), kind, 1 if off != 2 else 2, b
            elif b in (0x48, 0x4a, 0x3d, 0x4c, 0x4e, 0xba, 0xb4):
                yield *project(6, x+2, z+2), RAIL, b, 0
    # Blue market awnings share block 40, but their display is specific
    # to the citrus grove or the harbor. Use the live store coordinates.
    for area, shop in [('GRAPEFRUITS', 4), ('MORO', 5)]:
        key = area.lower()
        blocks = shore.split(f' blocks_{key}[]={{', 1)[1].split('};', 1)[0]
        d, left, top, span = map(int, re.search(
            rf'\[{area}\]=\{{\w+,(\d+),(\d+),(\d+),(\d+),', shore).groups())
        for i, code in enumerate(re.findall(r'0x([0-9a-f]+)', blocks)):
            if int(code, 16) == 0x40:
                x, z = (i % (span//4))*4+left, (i // (span//4))*4+top
                yield *project(d, x+2, z+2), AWNING, shop, 0


def relief_pages(root, project, elevation, props, columns, rows, west, north):
    """Insert the 56 missing vertices only where a second sample matters.

    The coarse mesh has a four-unit pitch. A fine tile covers the same
    footprint in four two-unit strips and still uses one 32 px texture.
    """
    marks = defaultdict(list)
    def page(x, z):
        i,j = (x-west)//16,(z-north)//16
        if not (0<=i<columns and 0<=j<rows):
            raise ValueError(f'Fly landmark ({x},{z}) is outside the {columns}x{rows} grid')
        return j*columns+i
    for x, z, kind, param, size in landmarks(root, project):
        marks[page(x, z)].append((x, z, kind, param, size))

    profiles = {}
    for j in range(rows):
        for i in range(columns):
            x, z = west+16*i, north+16*j
            key = j*columns+i
            grid = [elevation(x+2*a, z+2*b) for b in range(9) for a in range(9)]
            hi, lo = max(grid)[0], min(grid)[0]
            if key in marks or (hi >= 4*16 and hi-lo >= 24):
                profiles[key] = grid

    # Weld a fine edge to the straight edge of a coarse neighbouring page.
    # Heights are even sixteenths, so its midpoint is representable exactly.
    for key, grid in profiles.items():
        for side, start, step in ((-columns, 0, 1), (columns, 72, 1),
                                  (-1, 0, 9), (1, 8, 9)):
            # Consecutive indices at opposite row ends are not neighbours.
            if key+side in profiles and (step==1 or key//columns==(key+side)//columns):
                continue
            for k in range(start+step, start+9*step, 2*step):
                grid[k] = tuple((a+b)//2 for a, b in zip(grid[k-step], grid[k+step]))

    def height(key, u, v):
        # Match the terrain strip's diagonal at each object's actual root.
        ground = profiles.get(key)
        pitch = 2 if ground else 4
        x, z = west+key%columns*16, north+key//columns*16
        def point(a, b):
            return ground[9*b+a][0] if ground else elevation(x+4*a, z+4*b)[0]
        i = min(u//(pitch*8), 16//pitch-1)
        j = min(v//(pitch*8), 16//pitch-1)
        a, b = u/(pitch*8)-i, v/(pitch*8)-j
        value = point(i, j)*(1-max(a,b)) + point(i+1, j+1)*min(a,b)
        value += point(i+1, j)*(a-b) if a>b else point(i, j+1)*(b-a)
        return round(value)

    # A feathered envelope under low flights keeps both the mount and
    # trailing camera clear of trees and the newly restored high ridges.
    # Store quarter units in the unused top six bits of each directory word.
    lift = [0]*(columns*rows)
    def protect(x, z, top):
        if top <= 11.5:
            return
        col, row = int((x-west)//16), int((z-north)//16)
        for b in range(max(0,row-2),min(rows,row+3)):
            for a in range(max(0,col-2),min(columns,col+3)):
                dist = math.hypot(x-west-a*16-8, z-north-b*16-8)
                h = math.ceil(4*(top-11.5-max(0, dist-13)*.32))
                lift[b*columns+a] = max(h, lift[b*columns+a])

    for key, grid in profiles.items():
        for i, (h, _) in enumerate(grid):
            protect(west+16*(key%columns)+2*(i%9), north+16*(key//columns)+2*(i//9), h/16+4.6)
    # The support arms stand above the two cable station roofs. Keep a
    # banked rider's feet clear of the upper arm even over the switchback.
    for x, z in ((169, 99), (181, 75)):
        u, v = project(14, x, z)
        protect(u, v, elevation(u, v)[0]/16 + 9.3 + 3.6)
    for key, items in props.items():
        for i, (u, v, _, kind, w, d) in enumerate(items):
            y = height(key, u, v)
            items[i] = u, v, y, kind, w, d
            if not kind:
                continue
            high = 5.6 if kind==1 else 5.1 if kind==2 else 7.5 if kind>=64 else 6.4
            protect(west+16*(key%columns)+u/8, north+16*(key//columns)+v/8, y/16+high+2.6)
    assert max(lift) < 64
    accents = {}
    for key, items in marks.items():
        values = bytearray()
        for x, z, kind, param, size in items:
            u, v = x%16*8, z%16*8
            y = height(key, u, v)
            values.extend((u, v, y, kind, param, size))
            if kind in (ROCK,ICE):
                protect(x, z, y/16+.25*size+4)
        assert len(items) <= LIMIT, (key, len(items))
        accents[key] = values
    return profiles, accents, lift
