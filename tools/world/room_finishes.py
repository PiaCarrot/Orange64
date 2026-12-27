"""Build repeatable interior surface materials in the native CI4 page format.

A floor cell is 16 texels. The renderer can trim the page at a half-board,
a wall or a doorway without rescaling the grain. Keep contrast low enough
for oblique, 320x240 views with the RDP three-point filter.
"""


def rgba16(rgb):
    return (rgb >> 8 & 0xf800) | (rgb >> 5 & 0x07c0) | (rgb >> 2 & 0x3e) | 1


def palette(values):
    return [rgba16(int(c, 16)) for c in values.split()]


def planks():
    """Six staggered ash boards, 4 x 2 cells, with short and long cuts."""
    ink = palette('68372a 814437 925135 a4603c b56e44 bd794a c6804a d08752 '
                  'd8905a e09861 e8a468 f0ac70 f3b578 f7bf84 ffcb91 ffdaa7')
    rows = []
    # The darker socket and pale upper arris belong to one plank. No
    # duplicated dark pixels at the UV wrap or where two quads meet.
    for i, (h, joint, length, base) in enumerate((
            (5, 9, 33, 8), (6, 26, 31, 7), (5, 0, 38, 10),
            (5, 18, 35, 8), (5, 29, 33, 9), (6, 12, 28, 7))):
        for y in range(h):
            row = []
            for x in range(64):
                u = (x-joint) % 64
                alt = u >= length
                if alt:
                    u -= length
                k = base + (1 if i & 1 else -1) * (2 if alt else 0)
                # Long tapering medullary rays follow the plank, with
                # occasional pores. Keep both end cuts easy to pick out.
                s = (x+7*i) % 32
                if y == 2 and 2 < s < 11 or y == h-2 and 17 < s < 25:
                    k -= 1
                if y == 3 and s in (8, 9, 19, 20, 21, 22, 23, 24):
                    k += 1
                if s in (14, 15, 16) and y == 2 and i in (1, 4):
                    k -= 2 if s == 15 else 1
                if y == 0:
                    k = 2 + k//5
                elif u == 0:
                    k = 2 + k//4
                elif y == 1:
                    k += 2
                elif u == 1:
                    k += 1
                row.append(ink[k])
            rows.append(row)
    return rows


def ceramic(w, h, colors, accent=False, checker=False):
    """Soft grout, glazed arris and a small inlaid corner at each junction."""
    joint, base, sheen, inset = palette(colors)
    rows = []
    period = 8 if checker else 16
    for z in range(h):
        row = []
        for x in range(w):
            u, v = x % period, z % period
            bevel = min(u, period-u) + min(v, period-v)
            if accent and bevel <= 2:
                color = inset
            elif u == 0 or v == 0:
                color = joint
            elif checker:
                color = sheen if (x//period + z//period) & 1 else inset
            elif u == 1 or v == 1 or (u+v in (7, 8) and min(u, v) > 1):
                color = sheen
            else:
                color = base
            row.append(color)
        rows.append(row)
    return rows


def weave():
    # Alternate the twill every four threads. A full 16-texel seam
    # repeats in both directions even when the carpet has an odd width.
    wool = palette('efd4bd f4ddcb fce5ce')
    rows = []
    for z in range(16):
        row = []
        for x in range(32):
            turn = min(x%8, 7-x%8)
            thread = (z-turn)%4
            row.append(wool[(0, 1, 2, 1)[thread]])
        rows.append(row)
    return rows


def straw_floor():
    # Shallow patches of compacted earth, then a little loose straw.
    # Use periodic curves so there is no hard seam between repeats.
    from math import sin, tau
    earth = palette('9e6444 ae7450 b98255 c18d58 d9a15a ffd37c')
    rows = []
    for z in range(32):
        row = []
        for x in range(32):
            a, b = tau*x/32, tau*z/32
            light = .42*sin(a+2*b)+.36*sin(3*a-b)+.27*sin(5*b+a)
            grit = ((19*x+x*x+71*z+31*x*z)%17-8)*.084
            row.append(earth[round(2+light+grit)])
        rows.append(row)
    for x,z,n,dz in [(2,22,4,1),(12,4,3,0),(28,8,5,-1),(16,13,2,1),
                     (21,21,3,-1),(7,16,2,1),(11,30,3,-1),(2,1,2,0)]:
        for i in range(n):
            rows[(z+i*dz//2)%32][(x+i)%32] = earth[4+(i<n-1)]
    return rows


def rush_mat():
    # The woven centre is much paler than the two stitched hems. The
    # actual mats will be turned and interlocked around the low table.
    straw = palette('bc8b59 d9a86a e8bf7e edce8d f4dc9b fce4ac fff0be')
    selvage = palette('44564a 6b805c 91a36d')
    rows = []
    for z in range(16):
        row = []
        for x in range(32):
            if z == 0:
                color = selvage[0]
            elif z == 1 or z == 15:
                color = selvage[1+(x % 4 == 1)]
            elif x == 0:
                color = straw[1]
            elif z == 2:
                color = straw[2]
            else:
                color = straw[4+(x % 2)+((x*13+z*19) % 37 < 4)]
            row.append(color)
        rows.append(row)
    return rows


def mat(rose):
    # Quiet central weave. The binding runs along the two long edges,
    # letting long hall sections meet without a stripe down the middle.
    edge, dye, piping = palette('913746 d34a50 ffb274' if rose else '215979 3295ae 86d1d3')
    rows = []
    for z in range(16):
        band = min(z, 15-z)
        row = []
        for x in range(32):
            if band == 0:
                color = edge
            elif band == 1 or (band == 3 and x % 4 in (0, 1)):
                color = piping
            else:
                color = dye
            row.append(color)
        rows.append(row)
    return rows
