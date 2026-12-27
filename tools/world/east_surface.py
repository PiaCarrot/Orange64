"""Bake the eastern CI8 pages, from Route 56 West to Mt. Navel.

All coastlines, gradients and cut-bank shadows use the same field samples
as the walking mesh. The art pass runs in strips to limit peak memory on
machines that can also run the original district bakes.
"""
from pathlib import Path
import argparse
import re

import numpy as np

from . import east_relief
from . import kinnow
from . import shore_surface as shore
from terrain_pages import COLS, ROWS

ROOT = shore.ROOT
STEP = 15
SIZE = (ROWS*120 + 2, COLS*120 + 4)


def inks(bank):
    if bank == 19:
        from navel_gym import inks as gym_inks
        return gym_inks()
    if bank == 18:
        # Slate, crystal, hoarfrost, glacier ice, basalt and bright quartz.
        return (
            ([(14, 21, 52), (32, 46, 85), (48, 83, 130), (95, 140, 174), (185, 221, 234)], 64),
            ([(32, 46, 91), (45, 89, 141), (80, 156, 194), (151, 232, 237)], 32),
            ([(42, 72, 123), (110, 151, 190), (174, 207, 230), (240, 254, 253)], 48),
            ([(26, 71, 122), (61, 129, 182), (124, 193, 221), (173, 227, 244), (244, 254, 255)], 48),
            ([(8, 13, 29), (19, 34, 63), (35, 65, 98), (73, 109, 144)], 32),
            ([(35, 135, 190), (108, 217, 236), (243, 255, 249)], 31))
    if bank == 16:
        # Warm rhyolite darkens around the lakes and in the deeper galleries.
        return (
            ([(38, 29, 52), (87, 51, 66), (151, 88, 74), (201, 141, 103), (245, 199, 148)], 64),
            ([(36, 32, 56), (68, 60, 79), (91, 110, 129), (146, 183, 179)], 32),
            ([(65, 41, 55), (135, 83, 75), (213, 154, 104), (253, 221, 150)], 48),
            ([(49, 40, 58), (116, 65, 67), (186, 104, 79), (245, 164, 102)], 48),
            ([(24, 20, 36), (61, 37, 55), (121, 65, 72), (175, 108, 85)], 32),
            ([(39, 121, 154), (107, 189, 196), (200, 239, 214)], 31))
    if bank == 17:
        # Ancient forest canopy, moss and blue-green jungle schist.
        return (
            ([(7, 29, 47), (16, 72, 76), (39, 117, 85), (98, 157, 78), (177, 209, 105)], 64),
            ([(4, 19, 30), (12, 51, 56), (26, 92, 75), (67, 148, 97)], 32),
            ([(23, 28, 52), (38, 59, 78), (87, 105, 116), (165, 178, 162)], 48),
            ([(38, 36, 51), (107, 77, 76), (148, 113, 82), (231, 180, 111)], 48),
            ([(5, 11, 24), (18, 34, 54), (44, 61, 80), (83, 104, 119)], 32),
            ([(19, 84, 110), (64, 145, 145), (194, 229, 174)], 31))
    # These six districts meet at open borders. Keep their palette the
    # same even though only the snow belt uses the full winter ramp.
    return (
        ([(26, 78, 60), (54, 129, 69), (103, 172, 75), (157, 203, 90), (214, 227, 127)], 64),
        ([(16, 56, 59), (30, 99, 74), (70, 147, 77), (135, 188, 99)], 32),
        ([(40, 70, 105), (93, 135, 174), (141, 184, 208), (195, 224, 237), (251, 254, 247)], 48),
        ([(128, 76, 51), (200, 133, 83), (242, 186, 113), (253, 220, 163), (255, 242, 199)], 48),
        ([(61, 49, 55), (106, 79, 70), (175, 126, 89), (244, 211, 159)], 32),
        ([(41, 146, 143), (125, 205, 183), (243, 253, 226)], 31))


def palette(bank):
    colors = [(0, 0, 0)]
    for stops, n in inks(bank):
        for i in range(n):
            t = i*(len(stops)-1)/(n-1)
            k = min(int(t), len(stops)-2)
            colors.append(tuple(round(a+(t-k)*(b-a)) for a, b in zip(stops[k], stops[k+1])))
    return colors


def ramp(start, count):
    return lambda value: start + np.rint(np.clip(value, 0, 1)*(count-1)).astype(np.uint8)


lawn, meadow, ice, beach, soil, foam = (ramp(i, n) for i, n in
    [(1, 64), (65, 32), (97, 48), (145, 48), (193, 32), (225, 31)])


def corners(y, cuts):
    """Resolve the four heights used by each near or distant square."""
    a = np.stack((y[:-1, :-1], y[:-1, 1:], y[1:, :-1], y[1:, 1:]), axis=2)
    for (x, z), replacement in cuts.items():
        for k, h in replacement.items():
            a[z//2, x//2, k] = h
    return a.astype('f')


def source_tiles(blocks, area):
    """Recover special floor kinds that look the same after collision."""
    data = (ROOT/'src/shore_data.inc').read_text(encoding='utf8')
    table = re.search(rf'blocks_{area},(quadrants_\d+),', data)[1]
    rows = data.split(f'static const char {table}[256][4]={{', 1)[1].split('};', 1)[0]
    lookup = np.zeros((256, 4), np.uint8)
    for block, entries in re.findall(r'\[0x([a-f0-9]+)\]=\{([^}}]+)\}', rows):
        lookup[int(block, 16)] = [ord(t) for t in re.findall("'(.)'", entries)]
    z, x = np.indices(blocks.shape)
    return lookup[blocks, (z & 2) + ((x & 2) >> 1)]


def mix(a, n=1):
    """Soft coverage, preserving an opaque interior and transparent sea."""
    field = a.astype('f')
    for _ in range(n):
        p = np.pad(field, 1)
        field = (4*field + p[1:-1, 2:] + p[1:-1, :-2] + p[2:, 1:-1] + p[:-2, 1:-1])*.125
    return field


def noise_fields(x, z, rng):
    cloud = (.43*np.sin(.51*x-.49*z) + .27*np.sin(1.01*x+.93*z)
             + .37*np.cos(.86*z-.37*x) + .18*np.cos(2.61*z+2.31*x))
    return cloud, rng.random(cloud.shape, dtype='f') - .5


class Strip:
    """Continuous coordinates of an opaque patch and its filtering border."""

    def __init__(self, x, z, rng, grain, samples):
        self.x, self.z = x, z
        self.cloud, self.noise = noise_fields(x, z, rng)
        self.grain = grain
        u = np.clip(x-.5, 0, 226.999)
        v = np.clip(z-.5, 0, 214.999)
        self.i, self.j = u.astype('i'), v.astype('i')
        self.r, self.s = u-self.i.astype('f'), v-self.j.astype('f')
        i = np.clip(x*.5, 0, 113.999)
        j = np.clip(z*.5, 0, 107.999)
        a, b, c, d = samples[j.astype('i'), i.astype('i')].T
        i, j = i % 1, j % 1
        self.h = a*(1-np.maximum(i, j)) + d*np.minimum(i, j)
        self.h += b*np.maximum(i-j, 0) + c*np.maximum(j-i, 0)
        dx = np.where(i > j, b-a, d-c)
        dz = np.where(i > j, d-b, c-a)
        self.grade = .5*np.sqrt(dx*dx + dz*dz)

    def field(self, values):
        r, s, j, i = self.r, self.s, self.j, self.i
        top = (1-r)*values[j, i] + r*values[j, i+1]
        bot = (1-r)*values[j+1, i] + r*values[j+1, i+1]
        return top*(1-s) + bot*s

    def tile(self, k, x, z):
        return self.grain[k, z.astype('i') & 31, x.astype('i') & 31]

    def seams(self, mask):
        detail = np.zeros_like(self.h)
        if np.any(mask):
            detail[mask] = shore.stone_joints(self.x[mask], self.z[mask],
                                              self.h[mask], self.cloud[mask])
        return detail


def fields(bank, terrain, objects, blocks):
    """Use metatiles for material and actual N64 collision for coverage."""
    has = lambda chars: east_relief.mask(terrain, chars)
    dry = ~has(b' ~o,|hp')
    rock = has(b'#v<>')
    tall = has(b'g')
    woods = east_relief.mask(objects, b'WKPFTb')
    household = has(b'H')
    # Keep the front step in sunlight, including the two tall doorways
    # of the gym. Small paired shadows break up the edges of the groves.
    shadow = .37*mix(rock, 4) + .63*mix(household, 3) + .22*mix(woods, 5)
    for j, i in zip(*np.where(east_relief.mask(objects, b'KPTFb'))):
        a, b = max(0, j-3), max(0, i-3)
        patch = shadow[a:j+5, b:i+5]
        z, x = np.indices(patch.shape, dtype='f')
        d = .21*(x+b-i-.46)**2 + .27*(z+a-j-.38)**2
        patch += .32*np.exp(-d)
    result = dict(dry=dry, rock=rock, house=household, tall=tall, woods=woods,
                  shade=np.clip(shadow, 0, 1), edge=mix(dry, 5))
    if bank == 18:
        raw = source_tiles(blocks, 'navel_1f')
        # The live pit rim sits over the same ice as the surrounding slide.
        result.update(glaze=np.isin(raw, [ord('I'), ord('u')]))
    elif bank == 16:
        result.update(deep=np.isin(blocks, [0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97]))
    else:
        z, x = np.indices(blocks.shape)
        dunes = np.isin(blocks, [8, 9, 10, 11, 0xbb, *range(0x9e, 0xac)])
        walk = np.isin(blocks, [0x4b, 0xf4, 0xf8])
        street = np.zeros_like(dry)
        snow = np.zeros_like(dry)
        if bank == 10:
            walk |= (blocks == 0xe5) & (x >= 110)
        if bank == 11:
            dunes |= np.isin(blocks, [0x49, 0x4d]) & (x < 80)
            walk |= (blocks == 0xf8) & (x < 80)
        if bank == 13:
            walk |= np.isin(blocks, [0xf2, 0xf3, 0xf6, 0x8c])
        if bank == 14:
            snow = (x >= 128) | ((x >= 89) & (z < 141))
            dunes &= ~snow
            walk &= ~snow
        if bank == 15:
            street = np.isin(blocks, [0x0c, 0xec, 0xee, 0xf4, 0xd6]) & (z >= 116)
            dunes &= z < 116
            walk = ((z >= 116) & np.isin(blocks, [0x09, 0xf7, 0xfd])) | (blocks == 0x4b)
        result.update(dune=mix(dunes, 4), walk=mix(walk, 4), street=street, snow=snow)
    return result


def connection_ink(bank, p, board):
    """Paint both sides of the dry borders on a common local grid.

    The border itself and its filtering gutter must have no wave line.
    Taller crossings are through unbroken woods. Three walks connect
    on foot, one in the sand and two between the palms.
    """
    for horizontal, length, h, x, z, sign in east_relief.joins(bank):
        d, across = (p.x-x, p.z-z) if horizontal else (p.z-z, p.x-x)
        inside = across*sign
        limit = .91 + .073*np.sin(d*3.76)
        edge = (d > .04) & (d < length-.04) & (inside > -.13) & (inside < limit)
        if not edge.any():
            continue
        u, v = d[edge], inside[edge]
        speckle = .047*np.sin(7.16*u+3.3*v) + .036*np.sin(1.83*u-.71*v)
        woodland = meadow(.486+speckle+.072*np.sin(.63*u))
        if h == east_relief.SEA:
            color = beach(.66+speckle)
        elif length in (24, 46):
            axis = 14 if length == 24 else 24
            width = 2 if length == 24 else 4
            lane = np.abs(u-axis) < width+.25*np.sin(3.14*u-2*v)
            color = np.where(lane, lawn(.66+speckle), woodland)
        else:
            color = woodland
        board[edge] = np.where(v >= -.052, color, 0)
    return board


def island(bank, p, masks):
    x, z, cloud, noise = p.x, p.z, p.cloud, p.noise
    def field(name):
        return p.field(masks[name])
    # Break the hard square coastline into a rounded band of wet sand
    # or salt-stained stone. The edge next to a split stays opaque right
    # to the lip of the raised floor, because the surf runs far below.
    ripple = .044*np.sin(x*3.67+z*2.17) + .027*np.cos(x*1.32-z*6.73) + .042*noise
    ripple += .063*cloud
    dry = field('dry')
    land = dry + .63*ripple
    exposed = p.h > .38
    shoreward = np.clip((.94-field('edge'))*2.45, 0, 1)
    shade = field('shade')
    forest = field('woods')
    long_grass = np.maximum(field('tall'), .88*forest)
    rock = field('rock')
    sand = field('dune') + 1.54*ripple + .07*cloud
    dust = field('walk') + .98*ripple
    wind = .6*np.sin(3.13*x-1.49*z) + .4*np.cos(6.46*z+2.13*x)
    silty = p.tile(0, x*8.6+.54*cloud, z*8.2)
    grit = p.tile(6, x*9.5, z*8.8-.33*cloud)
    grass = p.tile(3, 7.35*x+.43*cloud, 7.81*z)
    grain = .039*noise + .034*wind
    glaze = .68 + .098*cloud + .02*np.sin(x*.29-z*.86)
    blades = glaze + .113*grass + grain - .56*shade - .14*shoreward
    velvet = .68 + .09*cloud + .14*grass + .056*wind + .04*noise - .45*shade
    board = np.where(long_grass+ripple > .42, meadow(velvet), lawn(blades))
    # Bright, irregular groups of citrus blossoms around the orchards.
    if bank == 13:
        blossom = (np.sin(1.63*x+.35*z) + np.cos(1.38*z-.94*x) + cloud*.29) > .62
        bud = np.sin(12.71*x+.26*z) + np.cos(14.4*z+4.9*x) + noise*.45
        petal = blossom & (bud > 1.63) & (long_grass < .61) & (shade < .55)
        board[petal] = np.where(bud[petal] > 1.89, 190, 169)
    path = .69 + .064*cloud + grain + .082*silty - .38*shade
    dune = .716 + .058*cloud + .094*silty + grain - .41*shade - .25*shoreward
    dune += .047*np.cos(.52*x-2.25*z+1.9*cloud)*shoreward
    board = np.where(dust > .44, beach(path-.13), board)
    board = np.where((sand > .31) & (sand < .45), lawn(blades+.13), board)
    board = np.where(sand >= .45, beach(dune), board)
    if bank == 15:
        # The square and its museum forecourt share a staggered bond.
        # Lay the paving past door thresholds and into the stair treads.
        row = .99*z+.33
        column = .61*x + .5*(np.floor(row) % 2)
        brick = .05*np.sin(4.63*np.floor(row)+2.41*np.floor(column))
        gap = np.minimum(row % 1, (column % 1)*1.55)
        stone = .615 + brick + grain + .059*cloud - .34*shade + .093*silty
        stone += .076*(gap < .138) - .245*(gap < .064)
        board = np.where(field('street') > .46, beach(stone), board)
    # Lay a snow blanket with drifts, darker spruce litter under the
    # trees and a firm blue walk. Windswept shelves retain a bright lip.
    snow = field('snow')+.95*ripple > .49
    if bank == 14:
        drift = np.cos(x*.85+z*2.21+1.66*cloud)
        powder = .863 + .061*cloud + .029*drift + .042*noise
        powder -= .36*shade + .064*forest + .043*long_grass
        glaze = .73 + .064*silty + .04*drift + .059*cloud - .31*shade
        road = ((x < 128) & (z >= 101)) | ((z > 103) & (z < 108) & (x < 165))
        board = np.where(snow, ice(np.where(road & (long_grass < .42), glaze, powder)), board)
    # Project joints through the 3-D rock. The height-dependent seam
    # makes the strata continue across the diagonal of both triangles.
    face = (p.grade > .46+.073*cloud) | ((rock+ripple > .61) & (p.grade > .19))
    face |= (rock+ripple > .74) & (forest < .28) & (field('house') < .15)
    cliff = face & (dry >= .34)
    joints = p.seams(cliff)
    w = p.h*.79 + .056*z - .044*x + .112*cloud + .049*np.sin(2.57*x+1.4*z)
    crack = np.clip(1-np.abs(w-np.rint(w))*10.3, 0, 1)
    stone = .62 + joints + .07*cloud + .115*grit + .036*wind + .041*noise
    stone += .063*np.sin(2.1*w) - .149*crack - .153*shoreward - .13*shade
    basalt = np.where(snow, ice(stone*.76+.034), soil(stone))
    # Herbaceous strips cling to nearly level seams. Avoid covering the
    # narrow cross-wall handhold paths with flowering grass.
    shelf = (p.grade < 1.55) & (w % 1 > .74) & (cloud > .19) & (rock < .89)
    cover = np.where(snow, ice(.87+grain+.064*cloud), meadow(velvet*.89))
    board = np.where(cliff, np.where(shelf, cover, basalt), board)
    edge = np.where(sand > .32, beach(dune-.1), soil(.29+grain+grit*.093))
    board = np.where((land < .658) & ~exposed, edge, board)
    board = np.where((land < .532) & ~exposed, foam(.82+(land-.48)*2.64+.156*noise), board)
    board = np.where(np.where(exposed, dry >= .485, land > .31), board, 0)
    if bank == 11:
        board = port_streets(p, board, forest)
    return connection_ink(bank, p, board)


def port_streets(p, board, forest):
    """Bake the avenues into the same CI8 pages as the surrounding islands.

    Pavement edges, crossings and scuppers are in world units. Even distant
    street markings use the same continuous coordinates across page edges.
    """
    ii = ((p.x >= 112) & (p.x < 192) & (p.z >= 32) & (p.z < 104))
    if not ii.any():
        return board
    x, z = p.x[ii], p.z[ii]
    texture = .029*p.noise[ii] + .027*p.cloud[ii]

    def within(x0, z0, x1, z1):
        return (x >= x0) & (z >= z0) & (x < x1) & (z < z1)

    def joint(q, spacing):
        return np.abs((q + spacing/2) % spacing - spacing/2)

    def segment(x0, z0, x1, z1):
        return np.hypot(x-x.clip(x0, x1), z-z.clip(z0, z1))

    # Warm pale stone under the shops, contrasting with salt-blue concrete
    # on the quay. Vary the slabs, not the palette on each camera frame.
    seams = (joint(z, 1) < .052) | (joint(x+.75*(np.floor(z)%2), 1.5) < .04)
    grain = texture + .015*np.sin(np.floor(z)*23+np.floor(x*2/3)*7)
    pavement = beach(.81+grain-.18*seams)
    bay = within(*kinnow.QUAY) & (z >= 80)
    slab = (joint(x, 2) < .044) | (joint(z, 2) < .044)
    pavement = np.where(bay, ice(.77+texture-.13*slab), pavement)
    border = (x < 116) | (z < 36) | (z > 95) & ((x < 132) | (x > 140))
    pavement = np.where(border | (forest[ii] > .35), lawn(.57+texture*1.5), pavement)
    shadow = np.zeros_like(x)
    for a, b, c, d, height, _ in (*kinnow.TOWERS,
             *((a,b,c,d,6,0) for _,_,a,b,c,d,_ in kinnow.SHOPS)):
        shadow = np.maximum(shadow, np.clip(1-segment(a,b,c,d)/1.1, 0, 1))
    pavement -= np.rint(6*shadow).astype(np.uint8)

    # Two through avenues and three cross streets. Stop lane markings at
    # each crossing so the zebra stripes stay readable at 320 x 240.
    dist = np.full_like(x, 40)
    lane = np.zeros_like(x, dtype=bool)
    stripe = np.zeros_like(lane)
    crossing = np.zeros_like(lane)
    for a, b, c, d in kinnow.ROADS:
        dist = np.minimum(dist, segment(a,b,c,d))
        along, across, ends = (z, x-a, (b,d)) if a == c else (x, z-b, (a,c))
        lane |= ((np.abs(across) < .063) & (along >= ends[0]+1)
                 & (along < ends[1]-1) & (along % 2.25 < 1.13))
        for center in ((46,60,78) if a == c else (136,170)):
            span = np.abs(along-center)
            crossing |= (span < 3.5) & (np.abs(across) < 2.1)
            stripe |= ((span > 2.39) & (span <= 3.41) & (np.abs(across) < 1.91)
                       & (joint(across, .57) < .15)
                       & (along > ends[0]) & (along < ends[1]))
    road = ice(.146+.55*texture+.032*np.sin(dist*4))
    road = np.where(dist > 1.87, ice(.077+texture), road)
    road = np.where(lane & ~crossing, beach(.46), road)
    road = np.where(stripe & (dist <= 1.92), ice(.95+texture), road)
    border = np.where(dist < 2.17, ice(.866+texture), ice(.405+texture))
    result = np.where(dist < 2.02, road, np.where(dist < 2.26, border, pavement))
    # Inset brick mats, wide enough to see the entrance on either side.
    for _, _, _, _, _, end, door in kinnow.SHOPS:
        mat = within(door-1.36, end, door+1.36, end+1.43)
        result = np.where(mat, soil(.57+grain-.12*(joint(x,.34)<.038)), result)
    for px, pz in kinnow.PLANTERS:
        radius = np.hypot(x-px,z-pz)
        result = np.where(radius < 1.28, np.where(radius < 1., meadow(.65+grain),
                                                 ice(.93+texture)), result)
    # Crisp silhouette at the concrete edge. Keep the two-pixel bilinear
    # filtering skirt, but never blend the road surface into a sandy beach.
    deck = within(*kinnow.DECK) | within(*kinnow.BRIDGE)
    deck_grain = .065*np.cos(17*x+np.sin(3*z)) - .19*(joint(z,.45)<.05)
    result = np.where(deck, soil(.73+grain+deck_grain), result)
    sea = within(150,86,192,104) | within(190,74,192,86) | within(112,100,114,104)
    board[ii] = np.where(sea & ~deck, 0, result)
    return board


def cracks(x, z, warp):
    """Angular fractures that meet at a shared vertex under the ice."""
    s = .274*x + .107*z + .051*warp
    t = .313*z - .128*x + .027*warp
    u, v = np.floor(s).astype(np.int32), np.floor(t).astype(np.int32)
    offsets = np.random.default_rng(211).uniform(.16, .84, (1024, 2)).astype('f')
    a = np.full_like(x, 9.)
    b = a.copy()
    depth = np.zeros_like(a)
    for i in (-1, 0, 1):
        for j in (-1, 0, 1):
            p, q = offsets[((u+i)*541+(v+j)*97) & 1023].T
            dx, dz = s-(u+i).astype('f')-p, t-(v+j).astype('f')-q
            d = dx*dx + dz*dz
            depth = np.where(d < a, p, depth)
            b = np.minimum(b, np.maximum(d, a))
            a = np.minimum(a, d)
    return np.sqrt(b)-np.sqrt(a), depth


def ice_cave(bank, p, masks):
    x, z, cloud, noise = p.x, p.z, p.cloud, p.noise
    field = lambda name: p.field(masks[name])
    shade = field('shade')
    glaze = field('glaze')
    stone = p.tile(6, x*7.84, z*8.11)
    dark = .47 + .074*cloud + .054*noise - .38*shade
    mottle = .058*np.cos(1.69*x+1.13*z+.96*cloud)
    slate = dark + .123*stone + mottle
    # Little pools of light on the dry landings give a reference for
    # the start and end of a slide, even as the camera pivots overhead.
    out = lawn(slate + .079*field('dry'))
    edge, tint = cracks(x, z, cloud)
    band = np.sin(.47*x+.39*z+.43*cloud)+np.cos(.54*z-.16*x+.29*cloud)
    clear = np.clip(band*.45+.41, 0, 1)
    vein = np.clip(1.-24*edge, 0, 1)
    seam = vein*np.clip(.43+cloud+.38*tint, 0, 1)
    luster = .665 + .056*cloud + .093*tint - .173*clear + .029*noise
    luster -= .33*shade + .084*seam
    luster += .182*(seam > .46) + .104*(glaze < .89)
    # Parallel flashes of reflected light cross the broad blue panels.
    streak = np.sin(3.63*x+3.27*z+.53*cloud)
    gleam = (streak > .93) & (cloud+tint*.34 > .82)
    out = np.where(glaze > .49+.056*cloud, beach(luster+.16*gleam), out)
    edge = (glaze < .54+.068*cloud) & (glaze >= .399+.051*cloud)
    out = np.where(edge, ice(.73+.08*cloud+.055*noise-.36*shade), out)
    return np.where(field('dry') > .39, out, 0)


def cave(bank, p, masks):
    x, z, cloud, noise = p.x, p.z, p.cloud, p.noise
    field = lambda name: p.field(masks[name])
    dry = field('dry')
    shade = field('shade')
    hard = field('rock')
    face = (p.grade > .385) | (hard > .76)
    grain = .107*p.tile(6, 8.7*x, 9.1*z) + .068*p.tile(8, 6.47*z, 6.6*x)
    # Split the sediment into uneven plates. Fine copper seams and
    # groups of quartz chips catch a few highlights between the lamps.
    band = .65*x-.47*z+.56*np.sin(.53*z+.31*x)+.36*cloud
    line = np.sin(2.17*band + 1.34*np.sin(x*1.63+z*1.18))
    rim = np.abs(line) < .094
    grit = grain + .047*noise + .056*cloud - .049*rim
    glint = (line > .93) & (cloud > .47) & (noise > .26)
    stone = .6 + grit - .36*shade + .046*np.sin(.4*x+.32*z+.21*cloud)
    if bank == 16:
        stone += .179*glint + .088*np.minimum(p.h, 1.) - .098*(z >= 156.)
        chisel = (p.grade > .39) | ((hard > .35) & (hard < .81))
        stone += .8*p.seams(chisel) - .14*hard
        # Match the two levels of the winding path around the B2F lake.
        low = np.clip((z-98)*.41, 0, 1) * ((x > 104) & (z < 144))
        stone -= .158*np.maximum(low, field('deep')*.45)
        out = lawn(stone)
        out = np.where((cloud > .68) & rim, ice(stone+.183), out)
        wet = ((field('edge') < .96) & (p.h < .31)) | (dry < .81)
        out = np.where(wet, meadow(stone-.066), out)
    else:
        old = (x < 77) & (z < 88)
        ledge = np.sin(p.h*3.21+.14*x-.39*z+.66*cloud)
        shade_line = .186*np.clip((ledge-.74)*4., 0, 1)
        faults = p.seams(face & (dry > .35))
        rock = stone + .104*ledge - shade_line + faults
        wet = np.cos(x*1.61+.33*cloud)+np.sin(z*.39+cloud+.71*x)
        moss = (.57*wet + .71*cloud + .32*grain > .77) & face
        out = np.where(face, soil(rock), beach(stone))
        out = np.where(moss, meadow(.42+grit+.124*cloud-.33*shade), out)
        woods = field('woods')
        cover = .75 + .096*cloud + .09*p.tile(3, x*8., z*8.) - .48*shade
        out = np.where(old & (~face | (woods > .58)), lawn(cover), out)
    out = np.where(dry < .55, foam(.77+(dry-.47)*1.9+.128*noise), out)
    return np.where(dry + .038*cloud > .31, out, 0)


def board_image(bank, terrain, objects, blocks, y, cuts):
    rng = np.random.default_rng(49)
    board = np.zeros(SIZE, np.uint8)
    x = (np.arange(SIZE[1], dtype='f')-1.5)/STEP
    z = (np.arange(SIZE[0], dtype='f')-.5)/STEP
    if bank == 19:
        import navel_gym
        x, z = np.broadcast_arrays(x, z[:, None])
        navel_gym.paint(board, x, z, *noise_fields(x, z, rng))
        return board
    samples = corners(y, cuts)
    grain = np.frombuffer((ROOT/'art/shore_tiles.i8').read_bytes(), np.uint8)
    grain = grain.reshape(-1, 32, 32).astype('f')
    grain = (grain-grain.mean(axis=(1, 2), keepdims=True))/3.
    masks = fields(bank, terrain, objects, blocks)
    ocean = mix(masks['dry'], 2) == 0
    cols = np.clip(x.astype('i'), 0, 227)
    rows = np.clip(z.astype('i'), 0, 215)
    for first in range(0, SIZE[0], 240):
        end = min(first+240, SIZE[0])
        crop = ~ocean[rows[first:end, None], cols]
        j, i = np.where(crop)
        if not len(i):
            continue
        p = Strip(x[i], z[j+first], rng, grain, samples)
        fn = ice_cave if bank == 18 else cave if bank in (16, 17) else island
        board[first:end][crop] = fn(bank, p, masks)
    return board


def bake(bank, survey, output):
    raw = (survey/f'd{shore.REGIONS[bank]}.dat').read_bytes()
    assert tuple(raw[:2]) == (228, 216)
    grid = np.frombuffer(raw[2:], np.uint8).reshape(3, raw[1], raw[0])
    y, cuts = east_relief.elevation(bank, *grid)
    from map_editor.terrain import apply_heights
    apply_heights(ROOT, bank, y, None, cuts)
    samples, y = shore.mesh(y, 0)
    if cuts:
        from .relief import write_cuts
        output.mkdir(parents=True, exist_ok=True)
        write_cuts(output/f'ground_cuts_{bank}.inc', y, cuts)
    board = board_image(bank, *grid, y, cuts)
    shore.save(bank, *shore.pages(board, palette(bank), samples), dest=survey)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--shore', type=int, nargs='+', choices=range(10, 20), required=True)
    parser.add_argument('--survey', type=Path, default=ROOT/'build/survey')
    parser.add_argument('--cuts', type=Path, default=ROOT/'src')
    args = parser.parse_args(argv)
    for bank in args.shore:
        bake(bank, args.survey, args.cuts)
