"""Kinnow's original field materials, eleven 64 by 32 N64 CI4 tiles.

Palettes share the same ink order for day and lit windows at night.
The art is procedural so a contributor can edit even one shop in a
normal cartridge build without running a 3D exporter.
"""
import struct
import sys
from pathlib import Path

# A hand-lettered condensed shop sign, five columns by seven rows.
LETTERS = {
    'A': (14,17,17,31,17,17,17), 'C': (15,16,16,16,16,16,15),
    'E': (31,16,16,30,16,16,31), 'I': (31,4,4,4,4,4,31),
    'K': (17,18,20,24,20,18,17), 'L': (16,16,16,16,16,16,31),
    'M': (17,27,21,21,17,17,17), 'N': (17,25,25,21,19,19,17),
    'O': (14,17,17,17,17,17,14), 'R': (30,17,17,30,20,18,17),
    'S': (15,16,16,14,1,1,30), 'T': (31,4,4,4,4,4,4),
    'U': (17,17,17,17,17,17,14), '5': (31,16,16,30,1,1,30),
    '7': (31,1,2,4,8,8,8), ' ': (0,)*7,
    'B': (30,17,17,30,17,17,30), 'Q': (14,17,17,17,21,18,13),
}


def tile(t):
    # On facade pages, inks 0 and 15 are plain glass in daylight and
    # separate warm window colors at dusk. Signs keep their own white.
    pic = bytearray(64*32)

    def fill(x, y, w, h, c):
        assert x >= 0 and y >= 0 and x+w <= 64 and y+h <= 32
        for b in range(y, y+h):
            pic[64*b+x:64*b+x+w] = bytes([c])*w

    def text(word, j, c):
        left = 32-4*len(word)
        for i, ch in enumerate(word):
            for r, bits in enumerate(LETTERS[ch]):
                for k in range(5):
                    if bits & 16 >> k:
                        fill(left+8*i+k, j+2*r, 2, 2, c)

    trim = ['396d89 15516d 4b93b8', 'bf814e 764d44 ffc574',
            '549a98 317374 77d1c0', '53658c 3b436b 8794cc']
    if t < 5:
        accent = trim[t % 4]
        for j in range(2):
            b = j*16
            # Strip windows in pale concrete, nautical hotel balconies,
            # blue-green curtain wall and a square office grid.
            fill(0,b,64,16, 12 if t==2 else 5)
            fill(0,b,64,2, 4 if t==1 else 2)
            fill(0,b+2,64,1, 3)
            fill(0,b+15,64,1, 13)
            for i in range(4):
                x = i*16
                left = x+(1,3,0,2,0)[t]
                w = (15,10,16,12,16)[t]
                top = b+(4,4,0,3,0)[t]
                h = (9,11,16,10,16)[t]
                fill(left,top,w,h,1)
                fill(left+1,top+1,w-2,h-1,8)
                fill(left+1,top+1,w-2,2,7)
                fill(left+1,top+h-3,w-2,2,9)
                # Bands of light in adjacent panes follow one diagonal.
                for l in range(1,w-1):
                    for m in range(3,h-1):
                        v = (left+l+2*m+j*13+t*8) % 43
                        if v < 8:
                            fill(left+l,top+m,1,1,10 if v>1 else 11)
                        elif (i+2*j+3*t)%4==0:
                            fill(left+l,top+m,1,1,6)
                # Stagger occupied rooms across the two storeys. At
                # street level the lobby stays open behind the transoms.
                occupied = ((0, 3, 5), (1, 4, 6), (0, 2, 7), (1, 3, 6), (0, 1, 3, 4, 6, 7))
                if 4*j+i in occupied[t]:
                    for line in range(top+2,top+h-2):
                        for col in range(left+1,left+w-1):
                            k = 64*line+col
                            if pic[k] in (6,8,9):
                                pic[k] = 15 if (i+j+t)%3 else 0
                if t in (0,1,4):
                    fill(left+w//2,top+1,1,h-1,3)
                if t < 2:
                    fill(left,top+h,w,1,6 if t==0 else 4)
                if t==1:
                    fill(x,b+10,16,1,12)
                    for q in range(x,x+16,4):
                        fill(q,b+11,1,4,13)
                if t==2:
                    fill(x+15,b,1,16,3)
                if t==3:
                    fill(x,b+13,16,1,6)
                    fill(x,b+14,16,1,14)
        if t==4:
            # One broad lobby window with a continuous headlight.
            fill(0,15,64,1,9)
            fill(0,16,64,1,10)
            for i in (15,31,47,63):
                fill(i,0,1,32,3)
            fill(0,1,64,2,10)
            fill(0,30,64,2,2)
    elif t == 10:
        # A gold leaf border, enamel and a small second line for the
        # boutique. Keep the two lines legible on a 64-texel fascia.
        accent = '07585d 103744 ffb949'
        fill(0,0,64,32,13)
        fill(1,1,62,30,14)
        fill(2,2,60,28,12)
        for x in (5,58):
            fill(x,8,1,5,14)
            fill(x-1,9,3,3,14)
        text('CITRUS', 5, 13)
        text('CITRUS', 4, 15)
        for i,ch in enumerate('BOUTIQUE'):
            for r,bits in enumerate(LETTERS[ch]):
                for k in range(5):
                    if bits & 16 >> k:
                        fill(8+6*i+k,21+r,1,1,6)
    else:
        accent = ('dc3939 9b2134 ff7856','168caf 0f4782 45cedd',
                  '1f9d93 124560 57d3ad','e9464d 8a2636 fe9961',
                  '30796c 144350 57c1ac')[t-5]
        fill(0,0,64,32,1)
        fill(0,1,64,29,3)
        fill(0,2,64,26,6)
        fill(0,4,64,22,12)
        fill(0,4,64,3,14)
        fill(0,23,64,3,13)
        for x in (1,61):
            fill(x,5,2,19,13)
            fill(x,6,2,6,14)
        word = ('CENTER','MART','SKATE','MAIL','ROUTE 57')[t-5]
        text(word, 10, 13)
        text(word, 8, 15)
    steel = '182847 202f4f 405775 8399ad b4c5c9 dce4df f5f1cf '
    day = '195786 396d9a 469fc7 84cce5 d5f7f2 '
    dusk = '0d1c3b 1e3965 284c73 577486 829eb5 '
    buf = bytearray()
    for glass in [day, dusk]:
        ink = (steel+glass+accent+' fffef2').split()
        if t<5:
            ink[0] = ink[15] = ink[8]
            if glass==dusk:
                ink[:7] = 'ffad55 122240 26355b 526687 718295 8f9ab0 6d879e'.split()
                ink[15] = 'ffed99'
        for rgb in ink:
            val = int(rgb, 16)
            packed = ((val>>19)<<11) | (((val>>11)&31)<<6) | (((val>>3)&31)<<1) | 1
            buf.extend(struct.pack('>H', packed))
    buf.extend(a*16+b for a,b in zip(pic[::2], pic[1::2]))
    assert len(buf)==1088
    return buf


if __name__ == '__main__':
    Path(sys.argv[1]).write_bytes(b''.join(tile(i) for i in range(11)))
