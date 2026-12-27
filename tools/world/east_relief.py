"""Eastern geography, in the same two-unit coordinates as the field sampler.

The camera, props, low-detail Fly view and near terrain all share these
vertices. Use a separate corner only where a playable square ends against
a *different* floor (e.g. an upper tunnel crossing its lower entrance).
"""
from collections import Counter

import numpy as np

from terrain_pages import HEIGHT, WIDTH
from .shore_surface import footprints

# World coordinates of vertices and NW corners of movement squares.
Z, X = np.mgrid[:HEIGHT, :WIDTH] * 2.
v, u = Z[:-1, :-3], X[:-1, :-3]
SEA = .125
WEST_RAIL, EAST_RAIL = 3.625, 5.25
ICE_TOWN, ICE_FOOT, ICE_MIDDLE, ICE_RIM, ICE_TOP = 1.125, 4., 7., 10., 12.625

# Dry crossings in the coordinate systems of both maps. The other
# junctions are in the open sea. Offsets match src/shore.h. A border
# through a grove gets one crown of hills instead of two coastal slopes.
JOINS = (
    # Horizontal edge, length, height and local coordinates on each map.
    (False, 64, 8.875, (10, 212, 68), (11, 32, 104)),
    (False, 8, 1.875, (12, 136, 104), (13, 32, 64)),
    (False, 16, 3.625, (12, 136, 36), (14, 24, 88)),
    (False, 8, SEA, (12, 136, 56), (14, 24, 108)),
    (True, 46, 1.25, (14, 24, 156), (13, 32, 64)),
    (True, 16, 2.5, (14, 108, 156), (13, 116, 64)),
    (True, 24, WEST_RAIL, (13, 56, 152), (15, 100, 44)),
    (True, 12, 1.625, (13, 96, 152), (15, 140, 44)),
)


def joins(bank):
    for horizontal, length, h, before, after in JOINS:
        for (district, x, z), sign in [(before, -1), (after, 1)]:
            if district == bank:
                yield horizontal, length, h, x, z, sign


def mask(cells, chars):
    return np.isin(cells, list(chars))


def smooth(a):
    a = np.clip(a, 0, 1)
    return a * a * (3 - 2*a)


def box(x, z, w, h):
    return (u >= x) & (u < x+w) & (v >= z) & (v < z+h)


def hill(x, z, w, d):
    return np.exp(-((X-x)/w)**2 - ((Z-z)/d)**2)


def knots(area):
    """Number of incident quads selected at each sample of the lattice."""
    k = np.zeros(X.shape, np.uint8)
    h, w = area.shape
    for i in (0, 1):
        for j in (0, 1):
            k[j:j+h, i:i+w] += area
    return k


def mean4(field):
    return .25 * (np.roll(field, 1, 0) + np.roll(field, -1, 0) +
                  np.roll(field, 1, 1) + np.roll(field, -1, 1))


def inland(mask, n=10):
    """Octile distance to the nearest edge, measured on the terrain lattice."""
    d = np.where(mask, 2.*n, 0.)
    for _ in range(n):
        b = np.pad(d, 1)
        near = np.minimum.reduce([b[1:-1, :-2], b[1:-1, 2:], b[:-2, 1:-1], b[2:, 1:-1]])
        diag = np.minimum.reduce([b[:-2, :-2], b[2:, :-2], b[:-2, 2:], b[2:, 2:]])
        d = np.minimum(d, np.minimum(near + 2, diag + np.sqrt(8)))
    return d


class Field:
    def __init__(self, bank, terrain, objects, blocks):
        self.bank = bank
        self.ground = terrain[::2, ::2]
        self.cells = objects[::2, ::2]
        self.block = blocks[::2, ::2]
        self.dry = ~mask(self.ground, b' ~o,|hp')
        self.woods = mask(self.cells, b'WKPFTb')
        self.wall = mask(self.cells, b'#v<>')
        self.play = self.dry & ~mask(self.cells, b'WKPFT#v<>H')
        self.land = knots(self.dry)
        self.interior = knots(self.woods | self.wall) == 4
        self.distance = inland(self.land == 4)
        # Coastal vertices double as the waterline. Keep them on the
        # surface, including those under the one-texel filtering fringe.
        self.y = SEA + np.minimum(.265*self.distance, 1.21 + .18*np.sin(.23*X+.31*Z)
                                  + .15*np.cos(.27*X-.15*Z))
        self.level = np.full(u.shape, np.nan)
        self.ramps = {}

    def flight(self, x, z, high, low, length=2, width=2):
        """A linear grade across one or more full movement squares."""
        assert high > low and not (x | z | length | width) & 1
        for i in range(x, x+width, 2):
            for j in range(0, length, 2):
                a = high + j*(low-high)/length
                b = high + (j+2)*(low-high)/length
                self.level[(z+j)//2, i//2] = np.nan
                self.ramps[i, z+j] = (a, a, b, b)

    def grade(self, cells, y):
        """Hold a curved path level across knots shared with the sea."""
        for j, i in zip(*cells.nonzero()):
            self.ramps[i*2, j*2] = tuple(y[j:j+2, i:i+2].flat)

    def pad(self, x, z, w, d, y, blend=4):
        dist = np.maximum(np.maximum(x-X, X-x-w), np.maximum(z-Z, Z-z-d))
        self.y += (y-self.y)*smooth((blend-dist)/max(1, blend-1))

    def borders(self):
        locked = np.zeros(X.shape, bool)
        for horizontal, length, h, x, z, sign in joins(self.bank):
            d, across = (X-x, Z-z) if horizontal else (Z-z, X-x)
            inside = across*sign
            seam = (d >= 0) & (d <= length) & (inside >= 0) & (inside < 4) & ~locked
            profile = np.full_like(d, h)
            if length == 64:
                # The spine of Fukuhara rises above both halves of the
                # forest and narrows to a point just east of the port.
                profile += .76*np.sin(.5*d) + .61*np.sin(.29*d+.4)
                taper = smooth(d/5)*smooth((length-d)/11)
            else:
                taper = smooth(np.minimum(d, length-d)/4)
            profile = SEA + (profile-SEA)*taper
            self.y[seam] += ((profile-self.y)*smooth(1-inside/4))[seam]
            locked |= seam & (inside == 0)
            # A high landing can meet another walking square right over
            # the seam. The common knot then belongs to both districts.
            self.land[seam & (inside == 0) & (taper == 1)] = 4

    def finish(self):
        # Hard-edged ledges share almost every sample. Keep the majority
        # on the main grid and encode only the other users of a knot.
        owners = {}

        def add(x, z, corners):
            for k, h in enumerate(corners):
                p = (z//2 + k//2, x//2 + k%2)
                owners.setdefault(p, {})[x, z, k] = round(h*128)/128

        for j, i in zip(*np.isfinite(self.level).nonzero()):
            add(i*2, j*2, [self.level[j, i]]*4)
        for (x, z), corners in self.ramps.items():
            add(x, z, corners)
        cuts = {}
        for (j, i), adjacent in owners.items():
            y = min(Counter(adjacent.values()).items(), key=lambda p: (-p[1], p[0]))[0]
            if self.land[j, i] < 4:
                y = SEA
            self.y[j, i] = y
            for (x, z, k), h in adjacent.items():
                if h != y:
                    cuts.setdefault((x, z), {})[k] = h
        assert len(cuts) <= 255, (self.bank, len(cuts))
        return self.y, cuts


def fukuhara(f):
    # Two arcs of stone on Route 56 West. The landing to the east rises
    # toward the north. The upper arc bends south around a small grove.
    island = box(28, 108, 20, 20)
    foot = island & f.play & (u == 44) & (v >= 112)
    upper = island & f.play & ~foot & (f.block != 0x0a)
    f.y += f.interior * hill(38, 116, 6, 6) * 6.1
    f.y[(X >= 34) & (X <= 40) & (Z >= 112) & (Z <= 120)] = 6.68
    f.level[upper] = 4.125
    f.level[foot] = 2.125
    f.level[foot & (v <= 112)] = .8125
    f.ramps[44,114] = (.8125, .8125, 1.5, 1.5)
    f.ramps[44,116] = (1.5, 1.5, 2.125, 2.125)
    f.level[island & f.play & (v == 124) & (u >= 34)] = 2.125
    f.flight(34, 122, 4.125, 2.125)
    # A narrow high walk on Fukuhara runs right up to the southern
    # escarpment. It passes above the mouth of the 1F cave and the quay.
    land = (X >= 108) & (f.land == 4)
    foreshore = 7.08 + 1.63*hill(165, 89, 22, 15) + .49*np.cos(.16*X-.08*Z)
    foreshore += .26*np.sin(.24*Z+.28*X) + .55*hill(140, 107, 13, 18)
    base = foreshore * (.26 + .74*smooth(f.distance/6))
    head = ((X >= 126) & (X <= 204) & (Z <= 94)) | ((X <= 150) & (Z <= 130))
    head |= (X >= 190) & (Z <= 130)
    exposed = land & (knots(f.play) > 0) & head
    base[exposed] = foreshore[exposed]
    # The small lower coves get their own bed at surf level. Behind the
    # quay, the three-block climb rises between outcrops of dark rock.
    quay = (X >= 158) & (X <= 198) & (Z >= 100) & (Z <= 108)
    tunnel = (X >= 118) & (X <= 124) & (Z >= 94) & (Z <= 100)
    apron = .125 + np.minimum(.71, .21*f.distance)
    base[quay | tunnel] = apron[quay | tunnel]
    base += f.interior * (4.6*hill(166, 77, 12, 11) + 3.1*hill(177, 78, 10, 11)
                          + 3.7*hill(129, 90, 9, 17) + 4.7*hill(205, 96, 7, 19)
                          + 2.8*hill(194, 121, 11, 9) + 1.8*hill(134, 115, 18, 14))
    base += f.interior * (.49*np.cos(.83*X+.32*Z) + .52*np.sin(.42*X-.72*Z))
    f.y[land] = base[land]
    f.pad(180, 96, 7, 9, .875)
    f.pad(171, 98, 4, 4, .875, 3)
    f.pad(167, 86, 4, 4, 8.625, 3)
    f.pad(120, 94, 4, 4, .625, 2)
    for x, z, w, top in [(120, 92, 4, 5.125), (172, 96, 2, 5.25), (168, 84, 2, 12.875)]:
        f.y[(X >= x) & (X <= x+w) & (Z == z)] = top
    f.flight(166, 94, 8.5, .875, 6)
    # The southern walk turns west well above the sea. Keep both of its
    # rims on a single rolling shelf, including the one-cell neck.
    path = f.play & (u >= 124) & ((u < 158) | (v < 94) | (u >= 188))
    path &= (f.block != 0xe5)
    foreshore[(X >= 166) & (X <= 172) & (Z >= 86) & (Z <= 90)] = 8.625
    foreshore[(X >= 164) & (X <= 168) & (Z == 94)] = 8.5
    f.grade(path, foreshore)
    f.y[(X >= 164) & (X <= 168) & (Z == 92)] = 8.5
    f.y[f.land < 4] = SEA


def kinnow(f):
    # The east end of the Fukuhara massif overlooks the narrow cove.
    # There are two separate tongues of sand below the wooded shoulder.
    ridge = (X <= 56) & (Z >= 104) & (Z < 166) & (f.land == 4)
    rise = 7.9 + 2.8*hill(40, 110, 10, 17) + 3.8*hill(37, 138, 7, 12)
    rise += .75*np.sin(.49*X+.31*Z) + .47*np.sin(.68*Z-.28*X)
    toe = smooth((47-X)/6) * smooth((158-Z)/9)
    toe = np.maximum(toe, smooth((124-Z)/8) * smooth((56-X)/4))
    f.y[ridge] += (rise-f.y)[ridge]*toe[ridge]
    f.pad(48, 122, 4, 5, .625, 3)
    f.y[(X >= 46) & (X <= 52) & (Z == 120)] = 4.625
    f.y[(X >= 44) & (X <= 52) & (Z == 118)] = 8.75
    f.pad(54, 130, 6, 6, .625, 4)
    f.pad(40, 156, 4, 4, .625, 5)
    f.pad(132, 106, 8, 10, .5625)
    f.y[f.land < 4] = SEA
    # A small stack south of the gate has one stairway from sea level.
    stack = box(60, 164, 24, 12)
    f.level[stack & f.play] = 2.875
    f.y[(X >= 66) & (X <= 78) & (Z >= 166) & (Z <= 172)] = 2.875
    f.flight(72, 174, 2.875, SEA)
    # A shallow slope leads up from the gate onto the town's promenade.
    # Keep the deck one unit over sea level and never raise the ocean
    # vertices on the opposite sides of these vertical quay walls.
    city = box(112, 32, 80, 72) & f.dry
    lane = (X >= 112) & (X <= 192) & (Z >= 32) & (Z <= 104)
    path = 1.0 - .4375*smooth((Z-98)/6)
    f.y[lane & (f.land == 4)] = path[lane & (f.land == 4)]
    f.level[city & (v < 98)] = 1.
    f.grade(city & (v >= 98), path)


def route57(f):
    # Ovale's high sandy trail curls round a small grove and drops to
    # the bay over a wide one-way ledge. Its east end opens directly
    # onto the beach of Route 58, a separate outdoor bank.
    north = (Z <= 84) & (f.land == 4)
    cap = 2.875 + .26*np.sin(.24*X-.16*Z) + .18*np.cos(.12*X+.21*Z)
    height = (5.8*hill(94, 57, 9, 16) + 6.1*hill(127, 43, 12, 14)
              + 3.8*hill(132, 71, 7, 6) + 3.*hill(109, 57, 5, 4))
    height += .48*np.sin(.59*X+.33*Z) + .43*np.cos(.31*X-.48*Z)
    upper = np.maximum(smooth((69-Z)/5), smooth((99-X)/8))
    plateau = SEA + (cap-SEA)*upper*smooth((132-X)/12)
    plateau = np.maximum(plateau, f.y)
    f.y[north] = (plateau + f.interior*height*smooth(f.distance/5))[north]
    f.pad(104, 64, 12, 2, 2.875, 3)
    f.pad(100, 68, 24, 2, .875, 2)
    pass_east = (Z >= 56) & (Z <= 64) & (X >= 120)
    f.y[pass_east] = SEA + (2.875-SEA)*smooth((132-X[pass_east])/12)
    f.level[box(104, 36, 12, 4) & f.play] = 2.875
    # The six downhill hops on Route 57 form a pair of consecutive
    # drops, the second landing beside the patch of tall grass.
    f.y += f.interior * (1.35*hill(98, 179, 9, 16) + 1.87*hill(130, 102, 8, 9))
    f.y += 1.42*hill(99, 121, 8, 5)*f.interior
    f.pad(88, 190, 8, 6, .75, 5)
    f.y[f.land < 4] = SEA
    f.y[60:62, 52:55] = 2.
    f.y[62:64, 50:55] = 1.125
    f.y[64, 50:55] = .375
    f.y[65, 50:55] = SEA
    f.y[58, 52:55] = .625
    f.y[59, 52:54] = 1.25
    f.y[59, 54] = .8125
    f.y[60, 53:55] = (1.75, 1.125)
    f.y[60:62, 51] = 1.625
    f.y[60, 55] = .975
    f.y[61, 55] = 1.75
    f.y[62:64, 55] = 1.125
    f.y[64:66, 55] = .875


def grapefruits(f):
    # Seven separate islands. The low sandbars around the shop and the
    # western beach meet the high-water sheet at y=.125. Three wooded
    # islands have elevated rail landings with a navigable channel below.
    f.y += f.interior * (2.41*hill(52, 71, 18, 6) + 1.73*hill(65, 86, 8, 8)
                         + 2.78*hill(177, 144, 13, 12) + 2.1*hill(131, 143, 9, 12))
    f.pad(84, 100, 8, 9, 1.05)
    f.y[f.land < 4] = SEA
    # Northern orchard. The one broad sloping walk receives its own
    # shelf above the trees. Reserve the east lip for the stepped rail.
    north = box(104, 64, 50, 44) & ~box(104, 100, 2, 8)
    bench = box(138, 76, 12, 6)
    f.level[north & (f.play | f.woods)] = 2.5
    f.level[bench & f.dry] = EAST_RAIL
    f.flight(140, 82, EAST_RAIL, 2.5)
    cap = (X >= 110) & (X <= 148) & (Z >= 68) & (Z <= 94)
    high = 4.8*hill(136, 71, 16, 11) + 2.4*hill(115, 91, 9, 8)
    # Let the shaded interior of the grove rise behind the orchard.
    inside = f.interior & cap
    f.y[inside] = 2.5 + high[inside] + .27*np.sin(.57*X[inside]+.31*Z[inside])
    f.level[north & f.woods & (knots(f.woods)[:-1, :-3] >= 3)] = np.nan
    f.level[north & f.woods & (v == 64)] = np.nan
    # East stack. The short climb leads from the shallows to the
    # horizontal deck. The second reaches a walled orchard in the middle.
    stack = box(154, 96, 30, 20)
    middle = box(162, 100, 12, 10)
    f.level[stack & f.play] = EAST_RAIL
    f.level[middle & (f.play | f.woods)] = 7.75
    f.flight(164, 110, 7.75, EAST_RAIL)
    f.flight(164, 114, EAST_RAIL, SEA)
    # Western suspension rail and its two stone abutments. Keep the
    # landing south of the second span level through the bend to Route 59.
    west = box(48, 128, 42, 24)
    spine = box(110, 128, 8, 10)
    f.level[west & f.play] = WEST_RAIL
    f.level[spine & f.play] = WEST_RAIL
    f.level[box(118, 124, 8, 12) & f.play] = 1.5
    hilltop = (X >= 50) & (X <= 86) & (Z >= 128) & (Z < 152) & (f.land == 4)
    f.y[hilltop] = WEST_RAIL + .49*np.sin(.48*X[hilltop]+.27*Z[hilltop])
    f.y += f.interior * 1.7*hill(69, 136, 17, 8)
    f.flight(112, 138, WEST_RAIL, 1.5)
    f.level[box(108, 140, 10, 4) & f.play] = 1.5
    # The lane over to Route 58 is level on both sides of the transfer.
    f.y[(X >= 48) & (X <= 58) & (Z == 64)] = SEA


def navel(f):
    # The west gate leads through a belt of snow-laden pines on Route
    # 58 East. It faces a second lodge just below the main mountain.
    f.y += f.interior * (2.29*hill(34, 93, 10, 7) + 1.4*hill(56, 151, 10, 5)
                         + 2.1*hill(118, 149, 8, 6) + 1.6*hill(118, 98, 9, 6))
    f.pad(88, 112, 8, 8, .73, 4)
    f.pad(116, 102, 14, 6, ICE_TOWN, 6)
    f.pad(24, 108, 4, 8, SEA, 4)
    f.y[f.land < 4] = SEA
    # A continuous path spirals out behind the upper station, circles
    # the back of the mountain, then descends two flights in the east.
    # Its wooded spurs continue beyond the exposed road and share all
    # vertices with it. Reach the same heights by the rock-climb route.
    base = box(128, 56, 72, 72)
    foot = (box(144, 56, 50, 4) | box(142, 60, 8, 4) | box(138, 64, 6, 4)
            | box(138, 68, 2, 20) | box(138, 88, 42, 2) | box(152, 90, 4, 4)
            | box(164, 86, 2, 2) | box(192, 60, 6, 4) | box(196, 64, 2, 62)
            | box(172, 124, 26, 2))
    rim = (box(152, 80, 38, 2) | box(188, 82, 2, 34) | box(180, 116, 10, 2))
    f.level[base & f.play] = ICE_TOWN
    f.level[foot & f.play] = ICE_FOOT
    f.level[box(144, 84, 40, 2) & f.play] = ICE_MIDDLE
    f.level[box(176, 120, 16, 2) & f.play] = ICE_MIDDLE
    f.level[rim & f.play] = ICE_RIM
    top = box(152, 68, 34, 10)
    f.level[top & f.play] = ICE_TOP
    f.level[box(130, 56, 8, 6) & f.play] = ICE_FOOT
    for x in (140, 172):
        f.flight(x, 90, ICE_FOOT, ICE_TOWN)
    f.flight(152, 86, ICE_MIDDLE, ICE_FOOT)
    f.flight(156, 82, ICE_RIM, ICE_MIDDLE)
    f.flight(168, 78, ICE_TOP, ICE_RIM)
    f.flight(184, 118, ICE_RIM, ICE_MIDDLE)
    f.flight(184, 122, ICE_MIDDLE, ICE_FOOT)
    # Three high snow ridges follow the ravines around the town. Their
    # transverse profile fades into the station at the foot of the climb.
    peak = 2.6*hill(164, 65, 14, 4) + 2.1*hill(152, 70, 5, 10)
    peak += 2.35*hill(184, 71, 5, 8)
    shoulder = smooth((X-136)/16)*smooth((202-X)/17)*smooth((Z-54)/15)
    bench = np.maximum(smooth((99-Z)/21), smooth((X-174)/12)*smooth((128-Z)/14))
    mass = ICE_FOOT + (ICE_TOP-ICE_FOOT)*shoulder*bench + peak
    mass += .54*np.cos(.47*X+.33*Z) + .37*np.sin(.73*X-.39*Z)
    mass += 2.66*hill(163, 126, 19, 6) + 1.93*hill(134, 111, 10, 8)
    back = (X >= 128) & (X <= 208) & (Z <= 136) & (f.land == 4)
    f.y[back] = mass[back]
    village = (X >= 128) & (X <= 176) & (Z >= 92) & (Z <= 120)
    f.y[village & back] = ICE_TOWN
    # Level pads and cave arches. The underside of each arch faces south
    # with a standing walk directly over the portal on the next terrace.
    f.y[(X >= 154)&(X <= 184)&(Z >= 68)&(Z <= 78)] = ICE_TOP
    f.y[(X >= 162)&(X <= 168)&(Z >= 84)&(Z <= 86)] = ICE_MIDDLE
    f.y[(X >= 150)&(X <= 156)&(Z >= 90)&(Z <= 94)] = ICE_FOOT
    np.minimum(f.y, 15.8125, out=f.y)


def moro(f):
    # The two ends of the tiny northern spit are part of the raised
    # coast on Grapefruit. The south stair ends at the little sandbar.
    cape = box(100, 44, 20, 18)
    f.level[cape & f.play] = WEST_RAIL
    neck = (X >= 102) & (X <= 122) & (Z < 62) & (f.land == 4)
    f.y[neck] = WEST_RAIL + .35*np.sin(.65*X[neck]+.79*Z[neck])
    f.flight(108, 62, WEST_RAIL, .625)
    f.y += f.interior*(3.6*hill(138, 59, 10, 9) + 1.4*hill(118, 92, 9, 16))
    # Shaded footpaths climb away from the southern shore. The museum
    # steps have two runs within one metatile and meet the paved square.
    f.y += f.interior*(2.84*hill(140, 126, 14, 14) + 1.95*hill(114, 176, 11, 8)
                       + 2.29*hill(77, 165, 10, 12) + 3.3*hill(75, 119, 13, 7))
    f.pad(78, 132, 35, 27, 1.25, 6)
    for x, z, w, d in footprints(f.bank):
        f.pad(x, z, w, d+1, 1.25, 4)
    f.pad(70, 116, 28, 12, 3.625, 6)
    f.pad(100, 120, 4, 4, 2.25, 4)
    f.level[box(68, 116, 30, 12) & f.play] = 3.625
    f.pad(68, 130, 36, 4, 1.25, 2)
    f.flight(88, 128, 3.625, 1.25, 4)
    f.y[f.land < 4] = SEA


def fukuhara_cave(f):
    # Flat, cut limestone around the ladders. In both large chambers
    # leave a place to embark on the lake between the raised walks.
    f.y[:] = .375
    lakes = (Z >= 62) & (Z <= 146)
    f.y[lakes & (f.land < 4)] = SEA
    for x, z, w, d, h in [
            (24, 16, 14, 7, 1.38), (106, 18, 12, 6, .85),
            (22, 70, 8, 6, 1.63), (34, 104, 6, 4, 1.22),
            (68, 112, 4, 10, 1.875), (118, 78, 8, 6, 1.27),
            (128, 94, 12, 4, 1.875), (156, 94, 12, 4, 1.875),
            (122, 134, 4, 6, 1.18), (24, 172, 8, 8, 1.15)]:
        f.pad(x, z, w, d, h, 6)
    # The narrow rock spit at the top of the hill emerges from the
    # lake. Split the climb evenly across its two approach squares.
    f.y[(Z == 90) & (X >= 148) & (X <= 174)] = .625
    f.y[(Z == 92) & (X >= 148) & (X <= 174)] = .875
    f.y[(Z == 94) & (X >= 148) & (X <= 174)] = 1.
    f.y[(Z == 94) & (X >= 126) & (X <= 140)] = 1.375
    # A southward hop and a ramp share the same lip. The stair is in
    # the middle of the row. The whole of each landing stays at grade.
    f.y[(Z == 100) & (X >= 126) & (X <= 170)] = .375
    f.y[(Z == 124) & (X >= 66) & (X <= 74)] = .375
    f.y[lakes & (f.land < 4)] = SEA


def ancient(f):
    # Past Fukuhara and its adjoining chamber share a resident bank.
    old = (X <= 72) & (Z < 84) & (f.land == 4)
    f.y[old] += (smooth((68-Z)/8)*(4.9 + 2.1*hill(49, 47, 14, 9))
                 + 1.55*hill(38, 59, 9, 8)*f.interior)[old]
    f.pad(45, 58, 10, 6, 3.25, 4)
    f.level[box(32, 40, 36, 26) & f.play] = 3.25
    f.y[old & (Z == 56) & (X >= 46) & (X <= 52)] = 7.25
    f.y[(X >= 106) & (Z < 70)] = .375


def navel_cave(f):
    # Sliding and pit tiles must be completely level in every direction.
    # A little topography on the inaccessible crystal formations leaves
    # room for ice fins between the floors without lifting their rims.
    f.y[:] = .375
    high = f.interior & (f.land == 4)
    ridges = (1.69*hill(25, 39, 20, 8) + 1.27*hill(44, 65, 9, 10)
              + 2.14*hill(111, 57, 14, 14) + 2.58*hill(126, 86, 11, 11)
              + 2.1*hill(80, 148, 19, 12))
    f.y += high * np.maximum(0, ridges + .27*np.cos(.71*Z-.43*X) - .32)


def elevation(bank, terrain, objects, blocks):
    if bank == 19:
        import navel_gym
        return navel_gym.elevation(X, Z), {}
    functions = (fukuhara, kinnow, route57, grapefruits, navel, moro,
                 fukuhara_cave, ancient, navel_cave)
    f = Field(bank, terrain, objects, blocks)
    functions[bank-10](f)
    f.borders()
    return f.finish()
