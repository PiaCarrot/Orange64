"""Bake the Navel Gym climbing wall from the original movement quadrants.

Use python tools/navel_gym.py <IslandWalker source> [--check] to rebuild
or check the small strip tables. Normal ground bakes use the checked-in
tables and do not need a second checkout of the game.
"""
from collections import deque
from pathlib import Path
import argparse
import re

import numpy as np


ROOT = Path(__file__).resolve().parents[1]
TABLES = ROOT / 'src/navel_gym_map.inc'
X0, Z0, SPAN = 64, 64, 2
RISE, BASE = 9., .375


def read_map(source):
    asm = (source / 'maps/NavelGym.asm').read_text('utf8')
    data = (source / 'maps/NavelGym.ablk').read_bytes()
    coll = (source / 'data/tilesets/navel_gym_collision.asm').read_text('utf8')
    quadrants = [re.findall('[A-Z_]+', line.split(';')[0])
                 for line in coll.splitlines() if 'tilecoll ' in line]
    assert len(data) == 24 * 20 and len(quadrants) == 176
    assert all(len(row) == 4 for row in quadrants)
    floor, holds, exits = set(), {}, set()
    for z in range(40):
        for x in range(48):
            b = data[(z // 2) * 24 + x // 2]
            q = 2 * (z % 2) + (x % 2)
            a = quadrants[b & ~1 if b >= 64 else b][q]
            c = quadrants[b | 1 if b >= 64 else b][q]
            if c == 'CLIMB':
                assert a == 'WALL' and b >= 64
                holds[x, z] = (b >> 1) & 3
            elif c == 'FLOOR':
                assert a == c
                floor.add((x, z))
            elif c == 'WARP_CARPET_DOWN':
                assert a == c
                exits.add((x, z))
            else:
                assert a == c == 'WALL'
    assert exits == {(23, 39), (24, 39)}
    switches = [(int(x), int(z), name) for x, z, name in
                re.findall(r'bg_event\s+(\d+),\s*(\d+), BGEVENT_SILENT, (\w+)', asm)]
    objects = [(int(x), int(z)) for x, z in
               re.findall(r'object_event\s+(\d+),\s*(\d+),', asm)]
    assert len(switches) == 20 and len(objects) == 13
    assert set(objects[7:]) == {(x, z) for x in range(27, 30) for z in range(2)}
    pairs = []
    landing = floor.copy()
    for (x, z, name), (u, v, other) in zip(switches[::2], switches[1::2]):
        assert name == other and x + 2 == u and z == v
        a, b = [(data[z // 2 * 24 + i // 2] >> 1) & 3 for i in (x, u)]
        mask = int(re.search(rf'{name}:\s+setval %([01]+)', asm)[1], 2)
        assert (1 << a) | (1 << b) == mask and a != b
        assert (x, z) not in floor and (u, z) not in floor
        pairs.append((x, z, a, b))
        landing.update(((x, z), (u, z)))
    decks = []
    routes = []
    for z in range(40):
        for x in range(48):
            if (x, z) in landing and (x-1, z) not in landing and (x, z-1) not in landing:
                w = 1
                while (x+w, z) in landing:
                    w += 1
                decks.append((x, z, w))
            if (x, z) in holds and (x, z-1) not in holds:
                n = 1
                while (x, z+n) in holds:
                    n += 1
                assert (x, z-1) in floor and (x, z+n) in floor
                routes.append((x, z, n, holds[x, z]))
    assert {(x+i, z+j) for x, z, w in decks for i in range(w) for j in range(3)} == landing
    assert {(x, z+i): k for x, z, n, k in routes for i in range(n)} == holds
    assert len(decks) == 27 and len(routes) == 40
    verify(floor - set(objects), holds, pairs, objects[0])
    return decks, routes, pairs


def verify(floor, holds, pairs, leader):
    # A can only be pressed on a cardinally adjacent tile. Walking and a
    # successful swap are reversible. An exhaustive search from the two
    # entrance tiles checks every possible branch, not just one solution.
    buttons = {(x+i, z): (1 << a) | (1 << b)
               for x, z, a, b in pairs for i in (0, 2)}
    start = (24, 38, 5)
    queue = deque([start])
    distance = {start: 0}
    used = set()
    closest = {}
    while queue:
        x, z, active = state = queue.popleft()
        for p in ((x, z-1), (x, z+1), (x-1, z), (x+1, z)):
            cost = 0
            if p == leader:
                closest[state] = distance[state]
                continue
            if p in buttons:
                used.add(p)
                mask = buttons[p]
                if (active & mask) in (0, mask):
                    continue
                new = (x, z, active ^ mask)
                cost = 1
            elif p in floor or (p in holds and active & (1 << holds[p])):
                new = (*p, active)
            else:
                continue
            if distance.get(new, 65536) <= distance[state] + cost:
                continue
            distance[new] = distance[state] + cost
            (queue.append if cost else queue.appendleft)(new)
    assert set(c for _, _, c in distance) == {3, 5, 6, 9, 10, 12}
    assert closest and all(c & 8 for _, _, c in closest)
    assert used == set(buttons)
    print(f'{len(distance)} reachable positions and color combinations, '
          f'{len(used)} accessible buttons, {min(closest.values())} swaps to Danny')


def tables(layout):
    lines = ['// Generated by tools/navel_gym.py from NavelGym.ablk, '
             'NavelGym.asm and navel_gym_collision.asm.']
    for tag, records in zip(('deck', 'route', 'pair'), layout):
        lines.append(f'const uint8_t navel_{tag}s[{len(records)}][{len(records[0])}]={{')
        for i in range(0, len(records), 5):
            lines.append('    ' + ''.join('{' + ','.join(map(str, row)) + '},'
                                           for row in records[i:i+5]))
        lines.append('};')
    return ('\n'.join(lines) + '\n').encode('ascii')


def layout():
    data = TABLES.read_text('ascii')
    return tuple([tuple(map(int, row.split(','))) for row in
                  re.findall(r'\{([0-9,]+)\}', section)]
                 for section in data.split('};')[:3])


def elevation(u, v):
    """Six flat decks. The two offset platforms move a crest and foot together."""
    x = (u-X0) / SPAN
    z = (v-Z0) / SPAN
    y = np.full_like(z, BASE)
    for i in range(5):
        top = 4 + i*7
        bottom = top + 4
        if i in (1, 2):
            shift = (x >= 15) & (x <= 22)
            if i == 1:
                bottom += shift
            else:
                top += shift
        if i in (3, 4):
            shift = (x >= 35) & (x <= 42)
            if i == 3:
                bottom += shift
            else:
                top += shift
        y += RISE * np.clip((bottom - z) / (bottom - top), 0, 1)
    return np.where((x >= 0) & (x <= 48) & (z >= 0) & (z <= 40), y, BASE)


def inks():
    # Slate, dark metal, turquoise decking, warm decking, brass, white enamel.
    return (
        ([(18, 31, 46), (39, 58, 78), (75, 97, 116), (111, 133, 146)], 64),
        ([(12, 22, 38), (39, 67, 84), (84, 119, 133), (169, 204, 209)], 32),
        ([(35, 83, 102), (88, 143, 157), (140, 198, 204), (221, 249, 238)], 48),
        ([(116, 54, 40), (191, 96, 53), (239, 159, 79), (255, 235, 171)], 48),
        ([(96, 52, 32), (196, 119, 42), (255, 196, 74), (255, 248, 165)], 32),
        ([(90, 156, 163), (172, 231, 228), (241, 254, 247)], 31))


def paint(board, x, z, cloud, noise):
    """Color the bolted deck plates, slate face and guide channels.

    The terrain never encodes a puzzle state. All holds, control buttons
    and their moving shadows are drawn in 3-D by navel_gym_stage.inc.
    """
    board.fill(0)
    decks, routes, pairs = layout()
    # Slice before applying the stone pattern. Ground is baked at 15
    # texels/unit with one filter gutter shared by neighboring sectors.
    s = np.s_[Z0*15-2:(Z0+80)*15+4, X0*15-2:(X0+96)*15+5]
    out = board[s]
    x0 = x[s] - X0
    z0 = z[s] - Z0
    grain = noise[s]
    mottling = cloud[s]
    inside = (x0 >= 0) & (x0 <= 96) & (z0 >= 0) & (z0 <= 80)
    # Split the basalt into staggered, slightly uneven courses. Rounded
    # seams, lighter ridges and a dusty blue cast keep the holds legible.
    row = .568*z0 + .094*np.sin(.73*x0 + .42*z0) + .025*mottling
    course = np.floor(row)
    col = .236*x0 + .062*np.cos(1.69*z0) + .44*np.sin(7.35*course)
    block = np.sin(1.79*np.floor(col) + 3.84*course)
    u, v = col % 1, row % 1
    cut = np.minimum(2*np.minimum(u, 1-u), np.minimum(v, 1-v))
    rim = np.clip(1 - 22*cut, 0, 1)
    polish = np.clip(1 - 10*np.abs(v-.09), 0, 1)
    raw = 27 + 4*block + 5*mottling + 3*grain + 7*polish - 17*rim
    raw += 3*np.sin(x0*2.2 - z0*.83 + block)
    out[inside] = np.clip(raw[inside], 2, 63).astype(np.uint8)

    def panel(sx, sz, width, depth):
        # Inclusive range padded for the filter gutter and bevel.
        ys = slice(max(0, int(sz*15)-6), int((sz+depth)*15)+11)
        xs = slice(max(0, int(sx*15)-6), int((sx+width)*15)+11)
        return (out[ys, xs], x0[ys, xs]-sx, z0[ys, xs]-sz,
                grain[ys, xs], mottling[ys, xs])

    for x, z, length, _ in routes:
        page, u, v, dust, tint = panel(2*x, 2*z, 2, 2*length)
        w = np.abs(u-1)
        channel = (w < .97) & (v >= 0) & (v < 2*length)
        value = 73 + 4*tint + dust*2 + 4*(v % 1 < .1)
        value += 8*(w > .76) + 8*((w > .83) & (w < .9))
        value -= 4*(w > .93)
        page[channel] = np.clip(value[channel], 65, 96).astype(np.uint8)
    for x, z, width in decks:
        w = width*2
        page, u, v, dust, tint = panel(2*x, 2*z, w, 6)
        edge = np.minimum(np.minimum(u, w-u), np.minimum(v, 6-v))
        p = (edge >= 0)
        page[(edge >= -.27) & ~p & (page > 0)] = 66
        # Bolts sit behind the rounded, brighter edge of each 2 x 2 plate.
        su = (u+.01) % 2
        sv = (v+.01) % 2
        seam = np.minimum(np.minimum(su, 2-su), np.minimum(sv, 2-sv))
        bolts = (np.abs(su-1)-.776)**2 + (np.abs(sv-1)-.776)**2
        patina = .5*np.sin(.88*u+.77*v) + .34*np.cos(1.22*v-.44*u)
        texture = 30 + 2*patina + 1.5*tint + 1.75*dust
        texture += 1.7*np.cos(np.floor(.5*u)*7+np.floor(.5*v)*4)
        texture += 3*(sv < .13) - 6*(seam < .075) - 7*(seam < .033)
        texture -= 14*(bolts < .0065)
        texture -= 7*(v < .56) + 4*(v < 1.28)
        warm = (x, z) in ((17, 1), (19, 36))
        base = 145 if warm else 97
        page[p] = (base + np.clip(texture[p], 0, 47)).astype(np.uint8)
        page[p & (edge < .26)] = 77
        page[p & (edge < .135)] = 242 if not warm else 217
        page[p & (edge < .06)] = 80
        # A short diagonal safety stripe at either end. The north and
        # south rims stay open wherever a climb joins this platform.
        ends = np.minimum(u, w-u)
        guard = (ends > .33) & (ends < .58) & (v > .44) & (v < 5.56)
        page[guard] = 77
        page[guard & ((v-ends) % 1 < .42)] = 218
        for gx, gz, length, _ in routes:
            if gx < x or gx >= x+width:
                continue
            if gz == z+3 or gz+length == z:
                lip = 6-v if gz == z+3 else v
                a = np.abs(u-2*(gx-x)-1)
                cut = (a < .95) & (lip >= -.28) & (lip < .38)
                page[cut] = 74
                page[cut & ((a > .79) | (lip > .25))] = 90
                page[(a < .55) & (lip > .46+a*.58) & (lip < .62+a*.58)] = 81
        for px, pz, _, _ in pairs:
            if pz != z or px < x or px >= x+width:
                continue
            # Two raised sockets share a recessed metal brace.
            a = np.abs(u-2*(px-x)-3)
            page[(a < 2.75) & (v > .63) & (v < 1.45)] = 68
            page[(a < 2.56) & (v > .92) & (v < 1.09)] = 93
    # The only two walkable carpet tiles lie south of the warm entry.
    page, u, v, _, _ = panel(46, 77, 4, 3)
    h = np.abs(u-2)
    carpet = (h <= 2) & (v >= 0) & (v < 3)
    page[carpet] = 158
    page[carpet & (h > 1.68)] = 217
    page[carpet & (h > 1.85)] = 148
    page[carpet & (h < 1.2) & ((v+.69*h) % 1.15 < .31)] = 190


def verify_heights(geometry):
    decks, routes, _ = geometry
    v, u = np.mgrid[0:217:2, 0:233:2]
    h = elevation(u, v)[Z0//2:, X0//2:]
    for x, z, w in decks:
        y = h[z:z+4, x:x+w+1]
        assert np.all(y == y[0, 0]), (x, z, w)
    for x, z, n, _ in routes:
        y = h[z:z+n+1, x:x+2]
        assert np.allclose(np.diff(y, axis=0), -RISE/n), (x, z, n)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    geometry = read_map(args.source)
    verify_heights(geometry)
    data = tables(geometry)
    if args.check:
        assert TABLES.read_bytes() == data, TABLES
    else:
        TABLES.write_bytes(data)
    assert layout() == geometry
    print('Checked', TABLES.name)
