"""Four CI4 pages for the new island facades, in the original 64x32 UV grid.

The exterior blocks in Valencia and Mikan reuse tile shapes. One neutral
ceramic page takes the red, blue and ochre roof tints. The small notices
follow the silhouettes and lettering of the actual GBC facade blocks.
"""
from pathlib import Path
from struct import pack
import argparse

ROOT = Path(__file__).resolve().parents[1]
ASSET = ROOT / 'art/island_facades.ci4'


class Page:
    def __init__(self, colors, base=0):
        self.rgb = [int(i, 16) for i in colors.split()]
        assert len(self.rgb) == 16
        self.rows = [[base] * 64 for _ in range(32)]

    def rect(self, u, v, w, h, c):
        assert 0 <= u and u+w <= 64 and 0 <= v and v+h <= 32
        for row in self.rows[v:v+h]:
            row[u:u+w] = [c] * w

    def rim(self, u, v, w, h, a, b):
        self.rect(u, v, w, h, a)
        self.rect(u+1, v+1, w-2, h-2, b)

    def labels(self, x, y, word, ink):
        glyphs = {
            'P': (14, 9, 9, 14, 8, 8), 'O': (6, 9, 9, 9, 9, 6),
            'K': (9, 10, 12, 12, 10, 9), 'E': (15, 8, 14, 8, 8, 15),
            'M': (17, 27, 21, 17, 17, 17), 'A': (6, 9, 9, 15, 9, 9),
            'R': (14, 9, 9, 14, 10, 9), 'T': (31, 4, 4, 4, 4, 4),
            'G': (7, 8, 11, 9, 9, 7), 'Y': (17, 17, 10, 4, 4, 4),
        }
        for ch in word:
            width = 5 if ch in 'MTY' else 4
            for j, row in enumerate(glyphs[ch]):
                for i in range(width):
                    if row & 1 << (width-1-i):
                        self.rect(x+i, y+j, 1, 1, ink)
            x += width+1

    def bytes(self):
        pal = [((c >> 8) & 0xf800) | ((c >> 5) & 0x7c0) | ((c >> 2) & 62) | 1
               for c in self.rgb]
        return pack('>16H', *pal) + bytes((r[x] << 4) | r[x+1]
                                          for r in self.rows for x in range(0, 64, 2))


def ceramic():
    # Sunlight along the raised lip of each course. No transparent edge,
    # so all four roof faces can meet at a sealed hip.
    a = Page('46374b 605368 796680 8e7f95 9c8da4 b5a5b3 bdb3c0 cabec9 '
             'd2c9d4 d8d1d9 dfd9e1 e7dfe4 e8e3e9 f7f0ec fff9f4 ffffff')
    for y in range(32):
        for x in range(64):
            p = (x+((y//5) & 1)*4) % 8
            c = (4, 9, 12, 13, 13, 12, 10, 7)[p]
            c += ((x//8*19+y//5*7) % 5) - 2
            if y % 5 == 0:
                c = 4 if p not in (0, 7) else 3
            elif y % 5 == 4:
                c = min(15, c+2)
            elif y % 5 == 1:
                c = max(3, c-2)
            if y >= 30:
                c = 14 if y == 30 else 5
            a.rows[y][x] = c
    return a


def masonry():
    a = Page('8a7a82 b5a2a3 c8b5b1 d4c5bf e5d5cb f3e7d7 f5eade fffbed '
             '28395a 3d5a7e 398eb4 69b6d2 80d8e5 b5f2fd f6eff1 fffdf6')
    for y in range(32):
        # Two brick lengths in half a page leave a narrow strip for
        # the Mikan bathhouse. Both families can share a single bank.
        for x in range(16):
            p = (x+4*(y//6 % 2)) % 8
            c = 6-((x//5+3*(y//6)) % 2)
            if y % 6 == 5 or not p:
                c = 2
            elif y % 6 == 0:
                c = 7
            elif (x*5+y*11) % 43 == 0:
                c = 4
            a.rows[y][x] = c
    # A pair of rice-paper panels in cedar frames. Tint the neutral
    # lattice warm with the vertex colors and reuse its light at dusk.
    a.rect(16, 0, 16, 32, 8)
    for i in (17, 24):
        a.rect(i, 1, 7, 24, 0)
        for y in (2, 6, 10, 14, 18):
            for x in (i+1, i+4):
                a.rect(x, y, 2, 3, 4 if y < 5 else 6)
                a.rect(x, y+1, 2, 1, 5 if y < 5 else 7)
        a.rect(i+1, 22, 5, 2, 1)
    for x in range(17, 32, 2):
        a.rect(x, 26, 1, 5, 0)
    for k in range(2):
        x = 32+16*k
        a.rim(x, 0, 16, 32, 8, 14)
        a.rim(x+1, 2, 14, 28, 9, 10)
        a.rect(x+2, 3, 12, 8, 11)
        a.rect(x+2, 3, 12, 2, 12)
        a.rect(x+2, 21, 12, 8, 9)
        for j in range(12):
            a.rect(x+2+j, 16-j, 1, 3, 12)
            a.rect(x+2+j, 20-j, 1, 1, 13)
        a.rect(x+1, 25, 14, 2, 14)
        a.rect(x+(12 if k == 0 else 2), 16, 2, 6, 15)
    return a


def signs():
    a = Page('28233d 182c55 274573 3573a4 37b1cb 97e0d6 fff4d5 fffff3 '
             'ce3342 ef5040 ff9660 ffd55b 8b4a50 ed9dc3 337c48 9bce43', 6)
    for x, word, tone in ((0, 'POKE', 8), (26, 'MART', 2)):
        a.rim(x, 0, 26, 16, tone, 6)
        a.rect(x+1, 1, 24, 1, 7)
        a.rect(x+1, 13, 24, 2, 10 if not x else 4)
        a.labels(x+(3 if not x else 2), 5, word, 1)
        if not x:
            a.rect(x+20, 3, 2, 1, 1)
            a.rect(x+19, 4, 2, 1, 1)
    # Large seals can be read on the steep bank of a roof.
    for y in range(16):
        for x in range(16):
            d = (x-7.5)**2+(y-7.5)**2
            a.rows[16+y][x] = (7 if d <= 4 else 0 if d < 11 or
                                (y in (7, 8) and d < 48) else
                                (9 if y < 8 else 7) if d < 38 else 0 if d < 54 else 8)
    a.rect(4, 20, 3, 1, 7)
    a.rect(16, 16, 16, 16, 2)
    a.rim(19, 22, 10, 7, 7, 4)
    a.rim(21, 19, 6, 4, 7, 2)
    a.rect(18, 22, 12, 2, 7)
    for x in (21, 24, 26):
        a.rect(x, 25, 1, 3, 7)
    a.rim(32, 16, 20, 16, 12, 6)
    a.labels(34, 21, 'GYM', 1)
    a.rect(52, 0, 12, 16, 1)
    for i, radius in enumerate((0, 1, 1, 2, 3, 3, 4, 4, 4, 3, 2, 1)):
        a.rect(57-radius, 2+i, 2*radius+2, 1, 7)
        if 1 < i < 11:
            a.rect(58-radius, 2+i, 2*radius, 1, 4 if i < 8 else 3)
    a.rect(55, 8, 1, 3, 7)
    # White hot spring crest in the indigo entrance curtain. Keep the
    # water seal of Cissy's house beside it, on the same 1 KiB texture.
    a.rect(52, 16, 12, 16, 1)
    a.rect(53, 17, 10, 13, 2)
    for x in (55, 58, 61):
        for i, off in enumerate((0, -1, -1, 0, 0, -1)):
            a.rect(x+off, 19+i, 1, 1, 7)
    for x in (53, 61):
        a.rect(x, 25, 2, 2, 7)
    a.rect(54, 27, 8, 1, 6)
    a.rect(56, 28, 4, 1, 5)
    a.rect(52, 30, 12, 1, 4)
    return a


def timber():
    a = Page('4b2a2f 743433 89412f a35133 bf663e de8854 f7af69 ffce88 '
             'ffdca5 fff7de 843254 cc537e fed3d6 284f38 5a9b42 bde05a')
    # A braced plank door and shutter pair on the left. The right half
    # carries the Berry Master's striped roof and the two harvest panels.
    for k in range(8):
        x = k*4
        a.rect(x, 0, 4, 32, 3+k%2)
        a.rect(x, 0, 1, 32, 1)
        a.rect(x+1, 0, 1, 32, 5)
    for x in (0, 16):
        for y in (1, 28):
            a.rim(x, y, 16, 3, 1, 6)
        for j in range(24):
            a.rect(x+(j//2 if not x else 12-j//2), 4+j, 4, 1, 1)
            a.rect(x+1+(j//2 if not x else 12-j//2), 4+j, 2, 1, 7)
        for y in (4, 25):
            a.rect(x+2, y, 2, 2, 0)
    for k in range(8):
        x = 32+k*4
        a.rect(x, 0, 4, 16, 12 if k%2 == 0 else 9)
        a.rect(x, 0, 1, 16, 11 if k%2 == 0 else 8)
    a.rect(32, 14, 32, 2, 10)
    a.rect(32, 16, 32, 16, 13)
    for x in range(32, 63, 8):
        for j in range(6):
            a.rect(x+j, 17+j, 3, 3, 15 if j%2 == 0 else 14)
            a.rect(x+5-j, 22+j, 3, 3, 14 if j%2 == 0 else 15)
        a.rim(x+1, 24, 5, 6, 10, 11)
        a.rect(x+2, 25, 2, 1, 12)
    return a


def build():
    pages = [ceramic(), masonry(), signs(), timber()]
    data = b''.join(p.bytes() for p in pages)
    assert len(data) == 4*1056
    return data


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    pixels = build()
    if args.check:
        assert ASSET.read_bytes() == pixels, ASSET
    else:
        ASSET.write_bytes(pixels)
    print(len(pixels), 'bytes of civic facade art')
