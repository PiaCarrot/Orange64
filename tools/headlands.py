"""Continue exposed island rims past the last surveyed block.

Each section has a line of existing terrain samples, a wooded crest, a
lower shelf and a toe in the sea. Both the field and the Fly atlas use the
same triangles. Nothing here creates movement tiles, warps or map IDs.
"""
from pathlib import Path
import math
import re
import struct
import sys

if __package__:
    from .map_editor.shore_archive import directory
else:
    from map_editor.shore_archive import directory


ROOT = Path(__file__).resolve().parents[1]
WOODS, STONE, PINK, SNOW = range(4)
# Local landing centre and level. The small pockets are beyond the
# original western and northern movement boundaries, respectively.
GLADES = {6: (66, 194, 2.), 9: (162, 90, 3.5)}
_HILL_SOURCE = (ROOT/'src/kinnow_hills.h').read_text(encoding='utf8')


def hill_sites(table):
    """Read the off-grid offices and tree roots used in the walking view."""
    body = _HILL_SOURCE.split(f' {table}[', 1)[1].split('={', 1)[1].split('};', 1)[0]
    return tuple(tuple(map(int, row.split(','))) for row in re.findall(r'\{([\d, ]+)\}', body))


KINNOW_HILLS = hill_sites('city_hills')
KINNOW_GROVE = hill_sites('city_grove')
KINNOW_PALMS = int(re.search(r'CITY_BEACH_PALMS\s*=\s*(\d+)', _HILL_SOURCE)[1])


def clear_of_towers(x, z):
    return all(max(a-x, x-a-w, b-z, z-b-d) >= 2.5 for a,b,w,d,_,_ in KINNOW_HILLS)

# The field already grows these eight-unit forest aprons outside its
# map rectangles (district_tiles). Keep this list separate from the
# flight/landing map bounds. Leave the road to Route 54 open and the
# entire Millsweet bank on Rind unchanged.
APRONS = (
    (1, 24, 196, 72, 204), (1, 84, 196, 104, 204), (1, 24, 188, 32, 196),
    (1, 44, 108, 68, 116), (3, 88, 184, 96, 204),
    (3, 148, 84, 156, 128), (3, 148, 168, 156, 196),
    (7, 56, 96, 64, 180), (7, 64, 96, 68, 104),
    (7, 136, 104, 144, 180), (7, 64, 172, 80, 180), (7, 124, 172, 136, 180),
    (14, 120, 48, 208, 56), (14, 200, 56, 208, 128), (14, 128, 128, 208, 136),
    (15, 60, 108, 68, 176), (15, 68, 168, 140, 176), (15, 132, 116, 140, 168),
)


def outlines():
    """(District, surface, profile). Coordinates are in field units.

    Each knot gives the source x,z, the new shoreline x,z and the height
    of the crest between them. Successive knots can share a source point
    to round a right-angled corner. The last edge dips below the waves.
    """
    # Valencia's short returns either side of the Route 49 approach.
    yield 0, WOODS, [
        (48,100,48,100,0), (48,104,41,103,1.75),
        (48,108,42,109,1.25), (48,112,48,112,0)]
    yield 0, WOODS, [
        (112,88,112,88,0), (112,96,123,96,2),
        (112,104,125,99,2.75), (112,112,126,102,2.25),
        (124,112,132,105,1.5), (132,112,132,112,0)]
    # The southern woods behind Tangelo stop short of the northern
    # approach to the hangar. Preserve the two inlets and the channel.
    yield 1, WOODS, [
        (24,196,24,196,0), (24,204,19,203,1),
        (24,204,24,209,1.5), (32,204,32,213,2),
        (44,204,45,216,3), (56,204,57,214,2.5),
        (64,204,63,217,2), (72,204,76,209,1), (72,196,72,196,0)]
    yield 1, WOODS, [
        (84,196,84,196,0), (84,204,80,208,1),
        (92,204,91,214,2.5), (100,204,102,211,2),
        (104,204,108,206,1), (104,196,104,196,0)]
    yield 1, WOODS, [
        (44,116,44,116,0), (44,108,37,104,1.5),
        (56,108,56,98,3), (68,108,68,108,0)]
    # The two Route 52 banks face one another across a water route.
    yield 3, WOODS, [
        (156,84,156,84,0), (156,96,163,96,2.5),
        (156,108,161,108,3), (156,120,166,122,2.5),
        (156,128,160,133,1), (148,128,148,128,0)]
    yield 3, WOODS, [
        (148,168,148,168,0), (156,168,161,166,1),
        (156,180,169,177,2), (156,188,167,188,2.5),
        (156,196,162,198,2), (156,204,156,204,0)]
    yield 3, WOODS, [
        (96,184,96,184,0), (88,184,83,179,1.5),
        (88,192,76,193,3), (88,204,88,204,0)]

    # Sunburst. Enclose the little beach below the trees, with a break
    # in the canopy on the west shoulder. Stop before the harbour.
    yield 6, WOODS, [
        (76,184,76,184,0), (76,186,65,178,2),
        (76,190,55,180,2.75), (76,194,50,189,2),
        (76,198,51,199,2), (76,202,59,206,1.75),
        (76,204,68,211,1.25), (76,206,76,206,0)]
    # One long, descending headland from the Crystal Cave ridge to the
    # back of Route 55. (156,212) and (20,72) are the same point in Fly.
    yield 6, STONE, [
        (124,212,124,212,0), (128,212,122,217,3),
        (136,212,123,223,6), (144,212,121,230,9.5),
        (152,212,124,234,9), (156,212,128,237,8)]
    yield 9, STONE, [
        (20,72,-8,97,8), (20,80,-6,101,7.5),
        (20,88,-6,107,7), (20,96,0,111,5),
        (20,104,1,115,3), (20,112,4,119,2.5)]
    yield 9, WOODS, [
        (20,112,4,119,2.5), (20,124,2,126,3),
        (20,132,5,134,2), (20,140,3,141,3.25),
        (20,148,8,151,2), (20,156,9,157,2.5),
        (20,162,13,165,1.5), (20,166,20,166,0)]
    # Wrap the other side of Sunburst around Route 55 Cove. Keep the
    # sea lane leading north from Route 53 and its pier well clear.
    yield 6, WOODS, [
        (156,112,156,112,0), (156,120,164,117,1.5),
        (156,132,169,126,3), (156,140,166,134,2.5),
        (156,148,173,140,4), (156,156,177,146,5),
        (156,168,180,151,5)]
    yield 9, WOODS, [
        (20,28,44,11,5), (28,28,50,14,4),
        (40,28,57,13,3.25), (52,28,62,15,3),
        (64,28,69,18,2), (72,28,75,16,2.75),
        (84,28,85,17,2), (92,28,94,22,1), (98,28,98,28,0)]
    # Pinkan's unbroken high orchard, clear to the north of the new
    # glade. Its low east and west shoulders shelter the reserve.
    yield 9, PINK, [
        (136,100,136,100,0), (140,100,135,94,2),
        (148,100,140,87,3.25), (154,100,149,80,4),
        (162,100,162,77,3.5), (170,100,171,80,3.75),
        (178,100,180,79,4.25), (188,100,190,88,3),
        (194,100,198,94,2), (196,100,196,100,0)]
    # Only Mandarin North, south of the water separating it from Rind.
    yield 7, WOODS, [
        (68,96,68,96,0), (56,96,51,92,1.5),
        (56,108,43,108,3), (56,120,39,119,4.5),
        (56,132,42,130,4), (56,144,40,144,3),
        (56,156,44,159,2.75), (56,168,43,167,2),
        (56,180,53,185,1.5), (68,180,66,188,1.75),
        (80,180,80,180,0)]
    yield 7, WOODS, [
        (144,104,144,104,0), (144,116,152,113,2.5),
        (144,128,156,127,3.25), (144,140,154,141,3),
        (144,152,161,153,2.5), (144,164,156,165,2),
        (144,176,154,176,1.75), (144,180,148,183,1.5),
        (136,180,136,188,2), (124,180,124,180,0)]

    # Fukuhara's wooded limestone spine crosses the two Route 56 banks.
    # The last spur ends before Kinnow and its harbour approaches.
    yield 10, STONE, [
        (144,68,144,68,0), (152,68,149,61,3.5),
        (164,68,164,53,6), (176,68,175,55,7.5),
        (188,68,189,49,9), (200,68,203,54,7.5),
        (212,68,212,52,6)]
    yield 11, STONE, [
        (32,104,32,88,6), (44,104,44,91,4.5),
        (52,104,56,98,2), (58,104,58,104,0)]
    # Kinnow. The lower hotel gardens rise to a wooded arc around the
    # offices, then fall away to a shallow beach. Round the northwest
    # bend with a fan of ribs anchored at the same corner of the city.
    # Keep the southern channel and the Route 57 approach in open water.
    yield 11, WOODS, [
        (112,100,112,100,0), (112,96,102,98,1.5),
        (112,88,91,94,2.75), (112,80,85,85,4.5),
        (112,72,80,73,5), (112,64,82,65,4.25),
        (112,56,76,56,6), (112,48,77,45,5.5),
        (112,40,83,38,4), (112,32,81,30,4.75),
        (112,32,86,19,5.25), (112,32,96,9,4.5),
        (112,32,104,6,4), (112,32,112,4,4.5),
        (124,32,121,0,5.75), (132,32,132,3,5),
        (140,32,139,2,4.5), (148,32,147,-3,6),
        (156,32,157,0,5.25), (164,32,164,6,4.25),
        (172,32,174,6,4.75), (180,32,182,12,3.25),
        (186,32,187,22,2), (190,32,190,32,0)]
    # Ovale and its small outlying spit. The north edge is continuous
    # across the open Route 58 join. Leave water between the two islands.
    yield 12, STONE, [
        (88,80,88,80,0), (88,72,79,77,2),
        (88,60,76,60,4), (88,48,70,46,4.75),
        (88,36,81,29,3), (100,36,101,22,3.5),
        (112,36,110,26,2), (124,36,125,23,4),
        (136,36,136,28,2)]
    yield 14, STONE, [(24,88,24,80,2), (32,88,34,83,1.5), (42,88,42,88,0)]
    yield 12, WOODS, [
        (88,118,88,118,0), (88,126,78,127,2),
        (88,130,80,132,1), (88,132,88,132,0)]
    yield 12, WOODS, [(88,166,88,166,0), (88,172,82,172,1.5), (88,180,88,180,0)]
    # The easternmost grapefruit orchard and Route 59 share one coast.
    yield 13, WOODS, [
        (192,128,192,128,0), (192,136,201,134,2),
        (192,146,204,146,2.75), (192,152,199,158,2),
        (184,152,185,161,2), (172,152,172,166,2.5),
        (160,152,159,164,2), (148,152,148,167,2),
        (136,152,135,161,2.5), (120,152,125,163,2),
        (108,152,116,162,2)]
    yield 15, WOODS, [
        (152,44,160,54,2), (152,54,162,61,2.25),
        (152,64,160,66,1.75), (152,76,152,76,0)]
    # The alpine apron starts beyond the firs. Keep the snow bridge to
    # Route 58 and both sides of the ropeway exactly as surveyed.
    yield 14, SNOW, [
        (120,56,120,56,0), (120,48,115,43,2.5),
        (132,48,131,37,4.5), (144,48,141,29,7.5),
        (156,48,160,33,6), (168,48,166,27,8),
        (180,48,179,29,7), (192,48,196,35,6),
        (204,48,208,38,3.5), (208,48,214,45,3),
        (208,60,218,57,4), (208,72,215,74,3.5),
        (208,84,220,82,5), (208,96,218,96,5.5),
        (208,108,215,108,4), (208,120,218,122,4.25),
        (208,132,214,134,3.5), (208,136,208,142,3),
        (196,136,194,149,5), (184,136,186,146,4),
        (172,136,171,153,5.5), (160,136,158,155,6),
        (148,136,151,148,6.5), (136,136,132,146,4),
        (128,136,128,136,0)]
    yield 14, SNOW, [
        (128,56,128,56,0), (128,68,116,64,3.25),
        (128,80,114,80,3.5), (128,88,128,88,0)]
    # Round both sides of Moro, with the museum's wooded surroundings
    # above the sand and the northern approach still open.
    yield 15, WOODS, [
        (92,102,92,102,0), (92,112,87,109,1.5),
        (92,116,82,108,1.25), (80,116,77,105,1.75),
        (68,116,73,104,2), (68,108,68,102,2),
        (60,108,55,104,2.25), (60,120,47,119,3),
        (60,132,44,131,2.75), (60,144,49,143,2),
        (60,156,42,156,3), (60,168,48,171,2),
        (60,176,55,181,2), (72,176,74,188,2.75),
        (84,176,83,186,2), (96,176,94,191,3),
        (108,176,108,187,2.25), (120,176,119,189,2),
        (132,176,133,186,3), (140,176,148,182,2),
        (140,164,152,167,2.5), (140,152,149,149,2),
        (140,140,154,139,3), (140,128,152,130,2),
        (140,116,156,124,1.75), (152,116,160,118,1.5),
        (152,108,159,106,1.25), (152,98,152,98,0)]


def terrain_sample(shores):
    """Read the field lattice directly, including the unwalkable apron."""
    entries, _ = directory(shores)
    def sample(d, x, z):
        assert not (x | z) & 1 and 0 <= x <= 232 and 0 <= z <= 216
        if not 0 <= d < len(entries):
            raise ValueError(f'Missing headland district {d}')
        meta = entries[d][0]
        offset = meta + 2080
        cell, = struct.unpack_from('>H', shores, offset+2*((x >> 3)+(z >> 3)*30))
        cell += ((x >> 1) & 3) + 2*(z & 6)
        return struct.unpack_from('>hB', shores, offset+1680+4*cell)
    return sample


def ridge_returns():
    # The walk to Route 55 goes *under* this mountain. Each side loads
    # only one field, so continue its silhouette behind the missing side
    # in the field view. In flight the other surveyed face is present.
    yield 6, STONE, [
        (156,168,180,151,5), (156,176,186,160,6),
        (156,184,191,179,8), (156,196,190,199,10),
        (156,208,186,216,9), (156,212,173,235,7),
        (156,212,151,240,6), (156,212,128,237,8)]
    yield 9, STONE, [
        (20,28,44,11,5), (20,28,22,5,4),
        (20,28,1,9,3), (20,40,-10,24,6),
        (20,52,-15,50,8.5), (20,64,-12,70,9),
        (20,72,-8,97,8)]


def sections(sample, profiles=outlines):
    """Make four-unit strips with the original two-unit knots at the seam."""
    for d, kind, outline in profiles():
        ribs = []
        glade = GLADES.get(d)
        for a, b in zip(outline, outline[1:]):
            span = abs(b[0]-a[0])+abs(b[1]-a[1])
            assert span % 2 == 0 and (a[0] == b[0] or a[1] == b[1])
            steps = list(range(4, span, 4)) + [span]
            if not ribs:
                steps.insert(0, 0)
            for j in steps:
                u = j/span if span else int(bool(ribs))
                x, z, tx, tz, h = [l+u*(r-l) for l, r in zip(a, b)]
                x, z = round(x), round(z)
                seed = (x*33191 ^ z*15881 ^ int(117*tx + 81*tz)) & 255
                if not ribs or (b == outline[-1] and j == span):
                    # Identical heights and roots at the ends of joined
                    # ribbons, even when their district origins differ.
                    seed = round((tx-x)*123 + (tz-z)*91) & 255
                root = sample(d, x, z)[0]/128
                row = [(x, z, root)]
                trees = 0
                for k, f in enumerate((.41, .76, 1.)):
                    px, pz = x+(tx-x)*f, z+(tz-z)*f
                    y = (h, .38*h+.12, -.375)[k]
                    if not h:
                        y = root
                    elif k != 2:
                        y *= .89+((seed >> (4*k)) & 15)*.015
                        dist = math.hypot(px-glade[0], pz-glade[1]) if glade else 100
                        if dist < 8.5:
                            y += (glade[2]-y)*min(1., (8.5-dist)*.44)
                        if (dist >= 8.5 and y > .75 and (not k or (seed & 3) == 0)
                                and (d != 11 or clear_of_towers(px, pz))):
                            trees |= 1 << k
                    row.append((px, pz, y))
                # The midpoint of the inner edge is an actual terrain
                # vertex. Retaining it avoids holes under steep banks.
                middle = root
                if ribs:
                    prev = ribs[-1][0][0]
                    mx, mz = (prev[0]+x)/2, (prev[1]+z)/2
                    middle = (prev[2]+root)/2 if int(mx+mz)&1 else sample(d, int(mx), int(mz))[0]/128
                row = [tuple(round(v*128)/128 for v in p) for p in row]
                ribs.append((row, middle, trees, seed))
        if d == 11 and kind == WOODS:
            check_hills(ribs)
        yield d, kind, ribs


def quads(ribs):
    for (a, _, _, _), (b, middle, _, _) in zip(ribs, ribs[1:]):
        if abs(a[0][2]+b[0][2]-2*middle) <= 1/128:
            yield 0, (a[0], b[0], b[1], a[1])
        else:
            mid, crest = (tuple((x+y)/2 for x, y in zip(a[i], b[i])) for i in (0, 1))
            mid = mid[0], mid[1], middle
            yield 0, (a[0], mid, crest, a[1])
            yield 0, (mid, b[0], b[1], crest)
        yield 1, (a[1], b[1], b[2], a[2])
        yield 2, (a[2], b[2], b[3], a[3])


def triangles(a, b, c, pitch, half):
    """Rasterize either half-unit texel centres or two-unit mesh knots."""
    x0, z0, y0 = a
    ax, az, ay = [u-v for u, v in zip(b, a)]
    bx, bz, by = [u-v for u, v in zip(c, a)]
    det = ax*bz-az*bx
    if abs(det) < 1e-6:
        return
    def span(coord):
        values = [(p[coord]-half)/pitch for p in (a, b, c)]
        return range(math.ceil(min(values)), math.floor(max(values))+1)
    cols = span(0)
    for j in span(1):
        z = j*pitch+half-z0
        for i in cols:
            x = i*pitch+half-x0
            u, v = (x*bz-z*bx)/det, (z*ax-x*az)/det
            if u >= -1.e-6 and v >= -1.e-6 and u+v <= 1.000001:
                yield i, j, y0+u*ay+v*by


def check_hills(ribs):
    """Verify every planted root and every foundation against the field mesh."""
    terrain = {}
    for _, (a, b, c, e) in quads(ribs):
        for tri in ((a, b, c), (a, c, e)):
            for x, z, y in triangles(*tri, 1, 0):
                assert abs(terrain.get((x,z), y)-y) < 1/128, (x,z)
                terrain[x,z] = y
    assert KINNOW_HILLS and 0 < KINNOW_PALMS < len(KINNOW_GROVE)
    for x,z,w,d,_,_ in KINNOW_HILLS:
        assert min(terrain[i,j] for i in range(x,x+w+1) for j in range(z,z+d+1)) > 1
    for x,z,root in KINNOW_GROVE:
        assert clear_of_towers(x,z) and round(16*terrain[x,z]) == root, (x,z)


def atlas(sample, offsets):
    pixels, relief, crowns = {}, {}, []
    for d, kind, ribs in sections(sample):
        ox, oz = offsets[d]
        for band, (a, b, c, e) in quads(ribs):
            for tri in ((a, b, c), (a, c, e)):
                for i, j, y in triangles(*tri, .5, .25):
                    if y > 0:
                        pixels[2*ox+i, 2*oz+j] = d, kind, band, y
                for i, j, y in triangles(*tri, 2, 0):
                    if y > 0:
                        relief[ox+2*i, oz+2*j] = y
        for row, _, trees, seed in ribs[:-1]:
            for k in (0, 1):
                if trees & (1 << k):
                    x, z, _ = row[k+1]
                    crowns.append((x+ox, z+oz, kind, (seed+37*k)&255))
    return pixels, relief, crowns


def check_clearings(pixels, crowns, offsets, field):
    # Half-unit texels must remain outside every original map. This also
    # guards Surf lanes, Rind, Kinnow's harbour and all gate landings.
    assert all(field(i/2+.25, j/2+.25)[0] < 0 for i, j in pixels)
    for d, (x, z, _) in GLADES.items():
        cx, cz = x+offsets[d][0], z+offsets[d][1]
        assert all((u-cx)**2+(v-cz)**2 >= 8.45**2 for u, v, _, _ in crowns)
        for u in range(-15, 15):
            for v in range(-15, 15):
                if (u+.5)**2+(v+.5)**2 < 15**2:
                    assert (2*cx+u, 2*cz+v) in pixels


def landing_edge(d, ribs):
    # The stage camera faces west on Sunburst and north on Pinkan.
    # Project the submerged toe into that view, then sample at the same
    # two-unit intervals as the field. The ends turn back into the bank.
    cx, cz, level = GLADES[d]
    edge = []
    for row, _, _, _ in ribs[1:-1]:
        x, z, _ = row[-1]
        edge.append((cz-z, x-cx) if d == 6 else (x-cx, z-cz))
    if d == 6:
        edge.reverse()
    assert all(a[0] < b[0] for a, b in zip(edge, edge[1:]))
    span = 8 if d == 6 else 10
    samples = []
    for x in range(-2*span, 2*span+1, 2):
        (u, z), (v, w) = next((a, b) for a, b in zip(edge, edge[1:]) if a[0] <= x <= b[0])
        depth = z+(w-z)*(x-u)/(v-u)
        if abs(x) <= 6:
            assert depth < -10
        samples.append(str(round(depth*128)))
    return '    {%d,%d,{%s}},' % (round(level*128), span, ','.join(samples))


def write_field(path):
    sample = terrain_sample((ROOT/'filesystem/shores.bin').read_bytes())
    lines = ['// Generated by tools/headlands.py', 'static const CapeRib cape_ribs[]={']
    directory, landings = [], {}
    start = 0
    for d, kind, ribs in (*sections(sample), *sections(sample, ridge_returns)):
        for i, (row, middle, trees, seed) in enumerate(ribs):
            # Midpoint of the first cross-section, as in draw_headlands.
            # Include every vertex of both ribs and the visible crowns.
            center = (row[0][0]+row[3][0])/2, (row[0][1]+row[3][1])/2, 4
            radius = 0
            if i+1 < len(ribs):
                radius = max(math.dist(p, center) for p in row+ribs[i+1][0])
                inner = ribs[i+1][0][0]
                mid = (row[0][0]+inner[0])/2, (row[0][1]+inner[1])/2, ribs[i+1][1]
                radius = max(radius, math.dist(mid, center))
                for k in (0, 1):
                    if trees & (1 << k):
                        x, z, y = row[k+1]
                        radius = max(radius, math.dist((x,z,y+2.8), center)+5)
            flags = (math.ceil(radius) << 2) | trees
            assert flags < 128 and all(-256 <= v < 256 for p in row for v in p)
            if d in GLADES and math.dist(row[1][:2], GLADES[d][:2]) < 7.5:
                flags |= 128
                if d not in landings:
                    landings[d] = landing_edge(d, ribs)
            points = ','.join('{%d,%d,%d}' % tuple(round(v*128) for v in p) for p in row)
            lines.append('    {{%s},%d,%d,%d},' % (points, round(middle*128), flags, seed))
        directory.append('    {%d,%d,%d,%d},' % (d, kind, start, len(ribs)))
        start += len(ribs)
    lines += ['};', 'static const CapeSection capes[]={', *directory, '};',
              'static const CapeLanding cape_landings[]={', landings[6], landings[9], '};', '']
    path.write_text('\n'.join(lines), encoding='ascii')


if __name__ == '__main__':
    write_field(Path(sys.argv[1]))
