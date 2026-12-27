"""Small, self-contained material bank for the Yambera valley.

Each 64 x 32 page fits TMEM in one upload. Textured meshes provide the
silhouettes. These patterns cover the finer joinery, masonry and foliage.
"""
from math import cos, hypot, pi, sin
from pathlib import Path
from random import Random
import argparse
import struct


def tint(c, k):
    return sum(min(255, max(0, round(((c >> b) & 255) * k))) << b for b in (16, 8, 0))


def mix(a, b, t):
    return sum(round(((a >> k) & 255) * (1-t) + ((b >> k) & 255) * t) << k for k in (16, 8, 0))


class Page:
    def __init__(self, base=None):
        self.p = [base] * 2048

    def dot(self, x, y, color):
        if 0 <= x < 64 and 0 <= y < 32:
            self.p[int(y) * 64 + int(x)] = color

    def box(self, x, y, w, h, color):
        for j in range(y, y+h):
            for i in range(x, x+w):
                self.dot(i, j, color)

    def disk(self, x, y, r, c):
        for j in range(int(y-r), int(y+r)+1):
            for i in range(int(x-r), int(x+r)+1):
                if hypot(x-i, y-j) <= r:
                    self.dot(i, j, c)

    def line(self, x, y, a, b, color):
        n = max(1, abs(x-a), abs(y-b))
        for i in range(n+1):
            self.dot(round(x+(a-x)*i/n), round(y+(b-y)*i/n), color)

    def bytes(self):
        # Preserve foliage colour along the transparent border. Bilinear
        # filtering mixes these texels in before the RDP alpha test.
        out = bytearray()
        for i, c in enumerate(self.p):
            alpha = int(c is not None)
            if c is None:
                x, y = i % 64, i // 64
                neighbors = [self.p[v*64+u]
                             for v in range(max(0, y-1), min(32, y+2))
                             for u in range(max(0, x-1), min(64, x+2))
                             if u//32 == x//32 and self.p[v*64+u] is not None]
                c = neighbors[0] if neighbors else 0
            word = ((c >> 8) & 0xf800) | ((c >> 5) & 0x7c0) | ((c >> 2) & 62) | alpha
            out.extend(struct.pack('>H', word))
        return bytes(out)


def image_bank():
    rng = Random(1101)
    jitter = rng.uniform
    pages = []

    def page(c=None):
        f = Page(c)
        pages.append(f)
        return f

    def blocks(f, x, y, w, h, bw, bh, base):
        for j in range(0, h, bh):
            off = (j // bh & 1) * (bw // 2)
            for start in range(-off, w, bw):
                c = tint(base, jitter(.88, 1.10))
                for v in range(bh):
                    for u in range(bw):
                        if start+u < 0 or start+u >= w or j+v >= h:
                            continue
                        k = .70 if u == bw-1 or v == bh-1 else 1.11 if v == 0 else 1.
                        f.dot(x+start+u, y+j+v, tint(c, k*jitter(.947, 1.06)))

    def window(f, x, y, w, h, glass=0x78b6d2, timber=0x4e3026, golden=False):
        f.box(x-2, y-2, w+4, h+5, timber)
        f.box(x-1, y-1, w+2, h+2, 0xffdd9a if golden else 0xac8163)
        for v in range(h):
            for u in range(w):
                s = mix(glass, 0xffeed2 if golden else 0xc3ecec, v/h)
                f.dot(x+u, y+v, tint(s, 1.20 if 1 < (u+v) % 10 < 4 else .88))
        f.box(x+w//2, y, 1, h, timber)
        f.box(x, y+h//3, w, 1, timber)
        f.box(x-3, y+h+1, w+6, 1, 0xdcb787)
        f.box(x-3, y+h+2, w+6, 1, 0x684536)

    # 0 | Flower meadow and ochre cobbles.
    f = page()
    for i in range(32):
        for j in range(32):
            t = pi/16
            k = sin(i*t)*cos(j*t*2)*.075 + sin((i+j)*t*3)*.04 + cos((i-j)*t*2)*.08
            f.dot(i, j, tint(0x88ba44, 1+k+jitter(-.072, .072)))
    for _ in range(93):
        x, y = rng.randrange(31), rng.randrange(1, 32)
        f.dot(x, y, 0x5b962f)
        f.dot(x+1, y-1, 0xa9ce53)
    blocks(f, 32, 0, 32, 32, 8, 4, 0xe7bd91)

    # 1 | Two timber-framed bays, with an occasional flower box.
    for night in (False, True):
        f = page(0x6874a0 if night else 0xffefca)
        dark, beam = (0x1f1b2d, 0x362537) if night else (0x41262a, 0x674332)
        for x in (0, 32):
            f.box(x, 0, 32, 5, dark)
            f.box(x, 2, 32, 2, beam)
            f.box(x, 29, 32, 3, dark)
            f.box(x, 0, 2, 32, dark)
            f.box(x+30, 0, 2, 32, dark)
            for side in range(2):
                a, b = (x+1, x+8) if not side else (x+30, x+23)
                for i in range(3):
                    f.line(a, 6+i, b, 15+i, dark)
                    f.line(a, 27-i, b, 18-i, dark)
            for post in (7, 23):
                f.box(x+post, 3, 2, 27, beam)
            window(f, x+11, 9, 10, 13, 0xffb744 if night else 0x345d87, dark, night)
            if night:
                f.box(x+8, 23, 16, 1, 0xa56644)
                f.box(x+8, 24, 16, 1, 0x402335)
            if not x:
                f.box(7, 23, 18, 4, 0xb55135)
                f.box(6, 22, 20, 2, 0x405e22)
                for i in range(21):
                    f.dot(rng.randrange(6, 26), rng.randrange(20, 24),
                          rng.choice((0x759435, 0x314321, 0xff6570, 0xffeab3, 0x93ad37)))

    # 3 | Foundations and the church sandstone.
    f = page()
    blocks(f, 0, 0, 32, 32, 8, 4, 0xa7978f)
    blocks(f, 32, 0, 32, 32, 8, 4, 0xf0ca91)
    # 4 | Two runs of fired roof tiles. Their edges break at the ridge.
    f = page()
    for left, color in ((0, 0xca6633), (32, 0xb33536)):
        for j in range(0, 32, 4):
            for i in range(0, 32, 4):
                c = tint(color, jitter(.9, 1.16))
                for u in range(4):
                    for v in range(4):
                        k = (.68, 1.21, 1.01, .96)[u] * (1, 1, .84, .59)[v]
                        f.dot(left+(i+u+j//2) % 32, j+v, tint(c, k))

    # 5 | Carved arched doors with a fanlight, limestone edging, shutters.
    f = page()
    for left, color in ((0, 0x703618), (32, 0xab3730)):
        for y in range(32):
            for x in range(32):
                r = hypot(x-15.5, min(0, y-15))
                if r > 15.5:
                    continue
                wood = tint(color, (.65 if x % 4 == 0 else 1)*jitter(.90, 1.18))
                c = 0x72473d if r > 14 or 9.5 < r < 11 else 0xe8c49a if r > 11 else wood
                if r <= 9.5:
                    if y < 14 and (x+y) % 5 and (x-y) % 5:
                        c = 0xffcf66
                    if y in (14, 15, 29) or x == 15:
                        c = 0x472225
                f.dot(left+x, y, c)
        for x in (13, 18):
            f.disk(left+x, 23, 1.2, 0xffbf48)
            f.dot(left+x, 22, 0xffef9a)

    # 6 | Belfry. The curved openings are dark recesses in the stone.
    f = page()
    blocks(f, 0, 0, 64, 32, 8, 4, 0xf0ca91)
    for x in (13, 32, 51):
        f.disk(x, 13, 9, 0xc78456)
        f.disk(x, 13, 7.4, 0x48232a)
        f.box(x-7, 13, 15, 15, 0x48232a)
        f.box(x-1, 7, 3, 7, 0x825136)
        f.disk(x, 16, 4, 0xedac3d)
        f.box(x-4, 16, 9, 6, 0xd08923)
        f.box(x-6, 21, 13, 2, 0xffca56)
        f.box(x-3, 14, 2, 7, 0xffeb84)
        f.disk(x, 24, 1.5, 0xa36b29)
        f.box(x-9, 28, 19, 2, 0x845038)

    # 7 | Broadleaf clusters and the ridges of an old trunk.
    f = page()
    for x in range(32):
        for y in range(32):
            f.dot(x, y, 0x30652a)
            f.dot(x+32, y, tint(0x955d36, .83+.17*sin(x+y*.12)+.16*cos(2*x-y*.21)+jitter(-.08, .08)))
    for _ in range(280):
        x, y = rng.randrange(32), rng.randrange(32)
        c = rng.choice((0x619735, 0x46772e, 0x8cb642, 0x639b37, 0x5b9f3a, 0x437327))
        for i, j, k in [(0, 0, 1.16), (1, 0, 1.19), (-1, 1, .84), (0, 1, 1.), (0, 2, .67)]:
            f.dot((x+i)&31, (y+j)&31, tint(c, k))

    # 8 | The Dyna crown uses a vertical vertex gradient over these leaves.
    f = page(0xfff3f8)
    for j in range(32):
        for i in range(64):
            t = pi / 16
            k = .92 + .065*sin(i*t*2+j*t) + .046*cos(j*t*4+sin(i*.7))
            f.dot(i, j, tint(0xfffbfd, k+jitter(-.021, .021)))
    for _ in range(195):
        x, y = rng.randrange(64), rng.randrange(32)
        c = rng.choice((0xffffff, 0xfdedfa, 0xf2dbe9, 0xe6c6d4, 0xd0b2c8))
        f.dot(x, y, c)
        f.dot((x+1)&63, y, c)
        f.dot(x, (y+1)&31, tint(c, .94))
    # Rosettes sit in darker clumps, with a sunlit edge on each bunch.
    # Use the two halves separately to break up repeated bands of fruit.
    leaves = Random(531)
    for side in (0, 32):
        for _ in range(42):
            u, v = leaves.randrange(32), leaves.randrange(32)
            radius = leaves.uniform(1.7, 3.6)
            color = leaves.choice((0xfffefe, 0xf7ebf2, 0xfff0fd, 0xebd2e7))
            for j in range(-4, 5):
                for i in range(-4, 5):
                    if hypot(i, j) > radius:
                        continue
                    x, y = side+((i+u)&31), (j+v)&31
                    lit = 1-.125*j/radius+leaves.uniform(-.069, .065)
                    f.dot(x, y, mix(f.p[64*y+x], tint(color, lit), .71))
    for x, y in ((12, 8), (46, 22), (57, 5), (23, 26)):
        for dx, dy in ((0, -1), (2, 0), (1, 2), (-1, 2), (-2, 0)):
            f.disk(x+dx, y+dy, 1.31, 0xfff8f4 if dy < 1 else 0xe0aac8)
        f.dot(x, y, 0xffb6c9)
        f.dot(x-1, y-1, 0xffffff)

    # 9 | A cool basin and the boards of the two crossings.
    f = page()
    for j in range(32):
        for i in range(32):
            t = pi/16
            u = sin((i+2*j)*t+cos(t*(i-j)))*cos(4*j*t-sin(t*i))
            v = sin(7*j*t+.75*sin(i*t*2))
            f.dot(i, j, mix(0x278ca6, 0x93eddf, .18+.13*u+.08*v+.43*max(0, v+u-1.1)))
            f.dot(32+i, j, tint(0xc08850, (.58 if i%4 == 0 else 1)+sin(i)*.10+jitter(-.09, .10)))
    for j in (2, 29):
        for i in range(34, 64, 4):
            f.dot(i, j, 0x67412e)

    # 10 | Cutout blades, and small drifts of Galarica flowers.
    f = page()
    for side in (0, 32):
        for _ in range(78):
            x, y = side+rng.randrange(3, 29), rng.randrange(3, 27)
            f.line(x, 31, x+rng.randint(-3, 3), y, rng.choice((0x428132,0x5a932a,0x92c842,0x87ba27)))
        if side:
            for _ in range(18):
                x, y = side+rng.randrange(3, 29), rng.randrange(4, 26)
                c = rng.choice((0xffcfda,0xff7893,0xffeece,0xd2a9ff,0xf76f99))
                f.disk(x, y, 2, c)
                f.dot(x, y, 0xffb232)
                f.dot(x+1, y-1, 0xffffff)

    # 11 | A warm striated cliff and its moss-covered lip.
    f = page()
    for j in range(32):
        for i in range(32):
            q = pi/16
            s = j+sin(i*q)*2.65+cos(i*q*3)*.58
            t = .93+.11*sin(s*q)+.05*cos(s*q*5)+.09*sin(i*q*3+j*q)+jitter(-.06, .06)
            if (s+3) % 14 < .85:
                t *= .72
            c = tint(0xb8916d, t)
            f.dot(i, j, c)
            f.dot(32+i, j, mix(c, tint(0x8ca041, t), max(0, min(1, 1-s*.13+rng.uniform(-.1, .1)))))

    # 12 | Floor, wainscot and two woven borders for the upstairs rooms.
    f = page()
    blocks(f, 0, 0, 32, 32, 16, 4, 0xd9a572)
    f.box(32, 0, 32, 32, 0xf4e5bb)
    for x in range(32, 64, 4):
        f.box(x, 0, 1, 21, 0xe3c398)
    blocks(f, 32, 21, 32, 11, 4, 11, 0x855235)
    f.box(32, 20, 32, 1, 0x5f3829)
    f.box(32, 21, 32, 1, 0xc38c57)

    # 13 | Center and Mart signs, individually modeled awnings below.
    f = page()
    f.disk(15, 15, 15, 0x462432)
    for y in range(32):
        for x in range(32):
            if hypot(x-15,y-15) < 13.6:
                f.dot(x,y,0xda3042 if y < 14 else 0xffffff if y > 16 else 0x472733)
    f.disk(15,15,6,0x472733)
    f.disk(15,15,4,0xfffaf6)
    f.dot(10,6,0xffeadb)
    f.box(32,1,32,30,0x382633)
    f.box(34,3,28,26,0x347c9c)
    f.box(40,11,16,13,0xffecc4)
    f.box(42,8,12,5,0xffecc4)
    f.box(44,6,8,4,0xffecc4)
    f.box(45,8,6,4,0x347c9c)
    f.box(43,17,10,2,0xb68144)

    # 14 | A gable truss fitted around a loft window, with a plaster spandrel.
    f = page(0xf8e6bf)
    for side in (0, 32):
        for j in range(3):
            f.line(side, 31-j, side+15, 1, 0x583023)
            f.line(side+31, 31-j, side+16, 1, 0x583023)
        f.box(side+15,0,2,32,0x512d27)
        f.box(side,29,32,3,0x512d27)
        if not side:
            window(f, 12, 16, 8, 10)

    # 15 | Glazed entryway and the edges of broadleaf canopies.
    f = page(0x502929)
    for x in range(3, 32, 10):
        window(f,x,4,6,21,0x76b6cd)
    # Edge leaves for the low-detail, solid faceted canopies. The
    # tapered top sits over the shoulder and breaks up the silhouette.
    f.box(32,0,32,32,None)
    for j in range(32):
        for i in range(32):
            r = hypot((i-15.5)*.97, (j-17.5)*.95)
            if r > 15.39 + jitter(-1.61,1.61):
                continue
            n = .98 + .12*sin((i+j)*.5) + .09*cos((i-j)*.24)
            n += jitter(-.089,.082)
            c = mix(0x97c73d,0x226439,min(1,j/28))
            f.dot(i+32,j,tint(c,n))
    assert len(pages) == 16
    return b''.join(p.bytes() for p in pages)


if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('--check', action='store_true')
    dst = Path(__file__).resolve().parents[1]/'filesystem/yambera.bin'
    data = image_bank()
    if args.parse_args().check:
        if dst.read_bytes() != data:
            raise SystemExit('Yambera textures are out of date')
    else:
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_bytes(data)
