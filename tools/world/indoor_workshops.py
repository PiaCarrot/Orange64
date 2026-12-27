"""One CI4 bank shared by the Radio Tower and the island workshops.

The edge artwork and the collision table come from the same decoded maps.
Use a single direction for the spinner and rotate its UVs in the renderer.
"""
from math import hypot


def materials(rooms, atlas, islands, crop):
    def rgb(value):
        return ((value >> 8 & 0xf800) | (value >> 5 & 0x07c0) | (value >> 2 & 62) | 1)

    def palette(name, codes):
        nonlocal page, ink
        page = name
        ink = [rgb(int(c, 16)) for c in codes.split()]
        assert len(ink) <= 16

    def panel(fill, w=32, h=32):
        return [[ink[fill]]*w for _ in range(h)]

    def rect(p, x, y, w, h, color):
        assert x >= 0 and y >= 0 and x+w <= len(p[0]) and y+h <= len(p)
        for row in p[y:y+h]:
            row[x:x+w] = [ink[color]]*w

    def inset(p, x, y, w, h, edge, fill):
        rect(p, x, y, w, h, edge)
        rect(p, x+1, y+1, w-2, h-2, fill)

    def put(name, x, y, p):
        atlas.put(name, page, x, y, p)

    def source(pic, ramp):
        # All machine cells use the first four (metal) or the green and
        # amber four-colour palettes of the source tileset.
        old = sorted({c for row in pic for c in row})
        assert len(old) == len(ramp), (page, old)
        table = dict(zip(old, (ink[i] for i in ramp)))
        return [[table[c] for c in row] for row in pic]

    page, ink = 0, []
    radio = rooms['RADIO_B1']
    tones = '141823 202436 292e3c 393e50 4b5367 626a7b 848e9c a3aeba ced1d7 f3f0e4 712635 b52a39 ed4142 ff8264 f2b45d fff2a1'
    palette(0, tones)
    deck = source(radio.ts.render(0x5c), [2, 4, 5])
    for u in (0, 16):
        for v in (0, 16):
            rect(deck, u+2, v+2, 12, 1, 6)
            rect(deck, u+2, v+14, 12, 1, 3)
            for x in (3, 12):
                rect(deck, u+x, v+4, 1, 1, 3)
                rect(deck, u+x, v+12, 1, 1, 3)
    put('RF_DECK', 0, 0, deck)
    lid = panel(2)
    inset(lid, 0, 0, 32, 32, 1, 4)
    inset(lid, 1, 1, 30, 29, 6, 5)
    for y in (2, 24):
        rect(lid, 2, y, 28, 6, 4)
        rect(lid, 2, y+1, 28, 2, 6)
        for x in (4, 26):
            rect(lid, x, y+2, 2, 2, 2)
            rect(lid, x, y+3, 2, 1, 7)
    for y in range(10, 24, 3):
        rect(lid, 5, y, 22, 2, 3)
        rect(lid, 5, y+2, 22, 1, 6)
    put('RF_LID', 32, 0, lid)

    palette(1, tones)
    wall = panel(7)
    for y, h, k in [(0, 2, 2), (2, 1, 9), (3, 7, 8), (10, 3, 11), (10, 1, 12),
                    (13, 1, 10), (14, 1, 6), (23, 1, 6), (24, 3, 4),
                    (27, 4, 2), (31, 1, 0)]:
        rect(wall, 0, y, 32, h, k)
    for x in (0, 16):
        for y in (4, 21):
            rect(wall, x+2, y, 1, 1, 5)
            rect(wall, x+13, y, 1, 1, 5)
        rect(wall, x, 0, 1, 24, 4)
        rect(wall, x+1, 14, 1, 9, 8)
        for y in (27, 29):
            rect(wall, x+2, y, 12, 1, 1)
    put('RF_WALL', 0, 0, wall)
    rack = panel(0, 16)
    inset(rack, 0, 0, 16, 32, 1, 4)
    inset(rack, 1, 1, 14, 28, 6, 1)
    for y in (3, 9, 15, 21):
        rect(rack, 2, y, 12, 5, 3)
        rect(rack, 2, y, 12, 1, 5)
        rect(rack, 3, y+2, 6, 2, 0)
        for x in (3, 5, 7):
            rect(rack, x, y+2, 1, 2, 8 if y == 15 else 12)
        rect(rack, 11, y+2, 2, 1, 15 if y < 15 else 12)
    put('RF_RACK', 32, 0, rack)
    meter = panel(1, 16)
    inset(meter, 0, 0, 16, 32, 2, 4)
    inset(meter, 1, 1, 14, 12, 1, 0)
    for x in range(3, 14, 2):
        for i in range((x*2+1)%4 + 2):
            rect(meter, x, 10-2*i, 1, 1, 14 if i < 3 else 12)
    for x in (2, 8):
        inset(meter, x, 14, 6, 5, 1, 6)
        rect(meter, x+2, 15, 1, 2, 9)
    inset(meter, 2, 20, 12, 10, 2, 3)
    for x in range(3, 14, 2):
        rect(meter, x, 22, 1, 6, 1)
    put('RF_METER', 48, 0, meter)

    palette(2, '162135 293446 485667 8fa9b5 d9e2e3 ffe991 f7b948 b95419 af2734 ff493e 125543 11986a 24cd85 80f4b7 e1ffce fffcec')
    for i, (kind, ramp, border) in enumerate((
            ('SPIN_UP', [10, 11, 12, 14], 13), ('STOP_SPIN', [1, 7, 6, 5], 5),
            ('WARP_PANEL', [7, 6, 15], 5))):
        x, z = next((x, z) for z, row in enumerate(radio.cells) for x, t in enumerate(row) if t == kind)
        pic = crop(radio.colors, 16*x, 16*z)
        # The exact arrows and brake bars are the puzzle's language.
        old = sorted({p for row in pic for p in row})
        assert len(old) == len(ramp)
        table = dict(zip(old, (ink[k] for k in ramp)))
        pic = [[table[t] for t in row] for row in pic]
        for j in range(16):
            pic[0][j] = pic[j][0] = ink[border]
            pic[-1][j] = pic[j][-1] = ink[1]
        put(('RF_SPIN', 'RF_BRAKE', 'RF_WARP')[i], i*16, 0, pic)
    step = panel(0, 16, 16)
    inset(step, 1, 1, 14, 14, 2, 1)
    for x in range(4):
        rect(step, 2+3*x, 10-2*x, 3, 2, 5)
    put('RF_STEPS', 48, 0, step)
    keyboard = panel(1, 16, 16)
    inset(keyboard, 0, 0, 16, 16, 0, 3)
    for y in (2, 5, 8, 11):
        rect(keyboard, 1, y, 14, 3, 1)
        for x in range(2, 15, 2):
            rect(keyboard, x, y, 1, 2, 9 if x == 14 else 4)
    rect(keyboard, 4, 11, 8, 2, 4)
    put('RF_KEYS', 0, 16, keyboard)
    screen = panel(1, 32, 16)
    inset(screen, 0, 0, 32, 16, 2, 0)
    inset(screen, 2, 1, 24, 14, 10, 0)
    for y in range(3, 14, 3):
        rect(screen, 3, y, 22, 1, 10)
    for x, y in enumerate((9, 9, 8, 7, 7, 6, 5, 5, 6, 7, 8, 10, 11, 9, 7, 5, 5, 6, 8, 8)):
        rect(screen, 4+x, y, 1, 2, 13)
    for y in range(3, 13, 3):
        rect(screen, 27, y, 3, 2, 9 if y == 3 else 4)
    put('RF_TRACE', 16, 16, screen)
    crest = panel(0, 16, 16)
    for y, bits in enumerate(('11111100', '11111110', '11000111', '11000111',
                              '11111110', '11111000', '11011100', '11001110', '11000111')):
        for x, c in enumerate(bits):
            if c == '1':
                rect(crest, 4+x, 3+y, 1, 1, 9 if y < 6 else 8)
    put('RF_MARK', 48, 16, crest)

    palette(3, tones)
    sign = panel(0, 64)
    inset(sign, 1, 1, 62, 30, 6, 1)
    inset(sign, 2, 2, 60, 28, 3, 0)
    glyphs = {'O': (14, 17, 17, 17, 17, 17, 14), 'N': (17, 25, 25, 21, 19, 19, 17),
              'A': (14, 17, 17, 31, 17, 17, 17), 'I': (31, 4, 4, 4, 4, 4, 31),
              'R': (30, 17, 17, 30, 20, 18, 17)}
    for x, letter in zip([4, 15, 28, 39, 50], 'ONAIR'):
        for y, mask in enumerate(glyphs[letter]):
            for k in range(5):
                if mask & (16 >> k):
                    rect(sign, x+k*2, 9+y*2, 2, 2, 12)
                    rect(sign, x+k*2, 9+y*2, 1, 1, 13)
    for y in (5, 25):
        rect(sign, 5, y, 54, 1, 10)
        rect(sign, 12, y, 40, 1, 13)
    put('RF_ON_AIR', 0, 0, sign)

    palette(4, '121e2c 172e43 224b5c 25666e 279995 36c8ab 60dcba 96eec5 c0ffd8 fffadc 707683 3a4959 9da8b0 d0d6d9 ee4347 ffa845')
    glass = panel(0)
    for y, row in enumerate(glass):
        for x in range(32):
            light = max(0, 5-abs(x-14)//3)
            row[x] = ink[min(9, 1+light+(1 if 6 < y < 22 else 0)+(3 if x in (3, 4, 25) else 0))]
    for x in (1, 28):
        rect(glass, x, 0, 2, 32, 4)
        rect(glass, x, 0, 1, 32, 8)
    for x, y in ((6, 4), (16, 24), (22, 7), (9, 20)):
        inset(glass, x, y, 3, 3, 7, 6)
    put('RF_GLASS', 0, 0, glass)
    speaker = panel(0)
    for y in range(32):
        for x in range(32):
            r = hypot(x-15.5, y-15.5)
            k = 12 if r < 4 else 1 if r < 6 else 11 if r < 11 else 1 if r < 13 else 10 if r < 14 else 0
            speaker[y][x] = ink[k]
    for y in (2, 28):
        for x in (2, 28):
            rect(speaker, x, y, 2, 2, 12)
    put('RF_SPEAKER', 32, 0, speaker)

    # Keep Sunburst's brick courses face-on and lay the workshop
    # floor as interlocking heat-stained slabs of two different lengths.
    workshop = rooms['MATEOS_HOUSE']
    palette(5, '372c34 4f3d45 68515b 795a55 93655b b36c57 d5886c ebac82 72605c 917b71 a69081 b19a8a c0a794 d2bda4')
    brick = source(workshop.ts.render(2), [1, 3, 4, 5, 8, 6])
    put('GL_BRICK', 0, 0, brick)
    paving = panel(9)
    for y, start in [(0, 0), (10, 11), (21, 22)]:
        high = 10 if not y else 11
        for off, length in [(0, 19), (19, 13)]:
            for i in range(length):
                for j in range(high):
                    lip = min(i, j)
                    far = min(length-1-i, high-1-j)
                    if lip == 0:
                        k = 8 if far < 1 else 9
                    elif lip == 1:
                        k = 12 if far < 2 else 13
                    elif far == 0:
                        k = 10
                    else:
                        vein = (i+3*j+(i*j)%4+off)%16
                        k = 11+(vein<3)-(vein==7 and not off)
                    paving[y+j][(start+off+i)%32] = ink[k]
    put('GL_STONE', 32, 0, paving)

    palette(6, '241d27 3b2e32 50393a 704443 905448 b56550 e28756 eeb276 ffeba3 fff9d1 ffab24 ff6a13 ec3e1b 93241d 632d2f 8f7471')
    arch = panel(2)
    for y, row in enumerate(arch):
        for x in range(32):
            a = abs(x-15.5)
            r = hypot(a, min(0, y-17))
            if r > 15:
                k = 2 if (y%5 and (x+y//5*5)%9) else 1
            elif r >= 10:
                k = 6 if r < 11 else 5 if r < 13 else 4
                if y > 16 and y%5 == 2 or y <= 16 and int(a/(18-y)*9)%7 == 1:
                    k = 2
            else:
                f = y + (abs((x*11)%7-3)+abs(x%10-5))*1.1
                k = 14 if f < 16 else 13 if f < 21 else 12 if f < 25 else 11 if f < 28 else 10 if f < 32 else 8
            row[x] = ink[k]
    rect(arch, 0, 28, 32, 4, 1)
    rect(arch, 1, 28, 30, 1, 7)
    for x in range(7, 26, 3):
        rect(arch, x, 23, 1, 5, 2)
    put('GL_FIRE', 0, 0, arch)
    copper = panel(3)
    for x in range(32):
        band = 6 if x in (6, 7, 19) else 5 if 3 < x < 23 else 4 if 1 < x < 27 else 3
        rect(copper, x, 0, 1, 32, band)
    for y in (1, 15, 29):
        rect(copper, 0, y-1, 32, 3, 1)
        rect(copper, 0, y, 32, 1, 15)
        for x in (2, 8, 15, 22, 28):
            rect(copper, x, y, 1, 1, 7)
    put('GL_COPPER', 32, 0, copper)

    palette(7, '3a2939 4d3949 603f41 825742 b57b51 d7ab69 f1cf8c ffeac4 2c4749 436a61 65857a 889f82 e0d2c5 eae0ce f1e6d6 fff5df')
    wall = panel(9)
    for x in range(0, 32, 8):
        rect(wall, x, 0, 1, 32, 8)
        rect(wall, x+1, 0, 1, 32, 10)
        for y in (4, 13):
            rect(wall, x+4, y, 1, 5, 10)
            rect(wall, x+3, y+1, 3, 3, 10)
            rect(wall, x+4, y+2, 1, 1, 11)
    rect(wall, 0, 20, 32, 12, 3)
    for u in range(0, 32, 8):
        inset(wall, u, 21, 8, 10, 2, 3)
        rect(wall, u+1, 22, 1, 7, 4)
    for y, k in ((0, 2), (1, 4), (19, 6), (20, 2), (30, 4), (31, 1)):
        rect(wall, 0, y, 32, 1, k)
    put('GL_PAPER', 0, 0, wall)
    # Same pile on both sides of the bed outline. Source block $54's
    # right column is clean. The room light darkens the worn field.
    paving = panel(13)
    for y in range(32):
        for x in range(32):
            k = 13+((x^y)&1)
            if (x-2*y)%16 in (0, 1) and y%8==2:
                k = 15
            elif x%8==4 and y%16 in (10, 11):
                k = 12
            paving[y][x] = ink[k]
    put('GL_SPECKLE', 32, 0, paving)

    # Reinforced rails, warm lanterns and wall lights at the edge of
    # each basement sector. The sculptor's kiln uses the same palette.
    palette(9, '111325 252a3d 35394d 505267 727581 9a9da4 c9c5b6 ece6d5 602e39 9a333f e34f41 bc815c dfa582 fec35c fff6a9 22ccae')
    rail = panel(2)
    for i in range(4):
        rect(rail, i*8, 2, 1, 28, 4)
        rect(rail, i*8+1, 2, 1, 28, 0)
        rect(rail, i*8+2, 14, 6, 2, 5)
        rect(rail, i*8+2, 16, 6, 4, 0)
    for y in (1, 22):
        inset(rail, 0, y, 32, 8, 1, 4)
        rect(rail, 0, y+1, 32, 1, 6)
        rect(rail, 0, y+6, 32, 1, 3)
        for x in (2, 26):
            rect(rail, x, y+2, 4, 4, 1)
            rect(rail, x, y+2, 3, 3, 5)
        if y == 22:
            rect(rail, 10, y+2, 12, 4, 0)
            rect(rail, 11, y+3, 10, 2, 10)
    put('RF_RAIL', 0, 0, rail)
    trim = panel(3)
    inset(trim, 0, 0, 32, 32, 1, 5)
    inset(trim, 1, 1, 30, 30, 6, 3)
    for i in range(4):
        rect(trim, 3+i*7, 2, 1, 28, 4)
        rect(trim, 4+i*7, 2, 1, 28, 2)
    inset(trim, 6, 4, 20, 23, 1, 0)
    for y in range(7, 26, 4):
        rect(trim, 8, y, 16, 2, 4)
        rect(trim, 8, y, 16, 1, 5)
    rect(trim, 9, 2, 14, 1, 13)
    rect(trim, 10, 2, 12, 1, 14)
    put('RF_DUCT', 32, 0, trim)

    # Salt-damaged wall and floor. Match the cracks, missing patches
    # and blue glass to the original abandoned house.
    palette(13, '1a2031 293048 40435e 495271 645560 766a75 91818a a38f83 b8927d ddbb9e e3cfbd c7c6d4 365a81 4a90aa 8dcedd eaf6eb')
    wall = panel(9)
    for y in range(0, 32, 5):
        rect(wall, 0, y, 32, 1, 8)
        if y<31:
            rect(wall, 0, y+1, 32, 1, 10)
    for y in range(8, 21):
        x = 11+y//4 - (y//3%2)
        rect(wall, x, y, 1, 1, 5)
        if y in (12, 15, 16):
            rect(wall, x+1, y, 2, 1, 6)
    rect(wall, 0, 25, 32, 7, 4)
    rect(wall, 0, 26, 32, 2, 7)
    rect(wall, 0, 31, 32, 1, 1)
    window = panel(0, 16, 16)
    inset(window, 0, 0, 16, 16, 1, 13)
    for y in range(2, 14):
        for x in range(2, 14):
            window[y][x] = ink[14 if (x+y)%9 < 2 else 13 if y>7 else 12]
    for i in (1, 7, 14):
        rect(window, i, 1, 1, 14, 2)
        rect(window, 1, i, 14, 1, 2)
    rect(window, 2, 8, 12, 1, 11)
    rect(window, 8, 2, 1, 12, 11)
    boards = panel(7, 16, 16)
    for y in range(16):
        for x in range(16):
            if (x-y)%8==1 and (x+y)%4==0:
                boards[y][x]=ink[6]
    for i in range(2):
        x,y=3+i*10,2+i*8
        rect(boards,x,y,2,1,4)
        rect(boards,x+1,y+1,2,1,5)
        rect(boards,x,y+1,1,1,8)
    islands.put('IS_DERELICT',13,0,0,wall)
    islands.put('IS_DUST',13,32,0,boards)
    islands.put('IS_BROKEN_PANE',13,48,0,window)

    palette(13, '192336 2e3e56 50647b 7f91a2 bac8ca e8ece9 fff0d7 dc793c a74426 f6ad55 70b9c6 477999 9fcd69 458d65 ef5246 ffd44e')
    for slot in range(5):
        face = panel(5, 16, 16)
        inset(face, 0, 0, 16, 16, 2, 5)
        rect(face, 1, 1, 14, 3, 4)
        for x in (2, 5, 8):
            rect(face, x, 2, 2, 1, 2)
        rect(face, 12, 2, 2, 1, 14)
        if slot in (0, 2):
            if slot == 0:
                inset(face, 1, 5, 14, 10, 7, 8)
                inset(face, 2, 7, 12, 7, 1, 0)
                rect(face, 3, 9, 10, 1, 7)
                rect(face, 3, 11, 10, 1, 14)
                rect(face, 3, 5, 10, 1, 5)
            else:
                rect(face, 1, 1, 14, 14, 10)
                rect(face, 1, 1, 14, 1, 5)
                rect(face, 1, 5, 14, 1, 2)
                rect(face, 2, 7, 2, 5, 2)
                rect(face, 2, 7, 1, 4, 6)
                rect(face, 11, 8, 2, 2, 14)
        if slot in (1, 3):
            for y in range(16):
                for x in range(16):
                    u, v = x-7.5, y-(9 if slot==1 else 7.5)
                    r = hypot(u, v)
                    if slot == 1:
                        k = 10 if u < -1 else 11
                        if r < 6:
                            face[y][x] = ink[k if r < 4 else 1 if r < 5 else 3]
                    elif r < 7:
                        fan = (u*v>0 and abs(u)<4 and abs(v)<5)
                        face[y][x] = ink[7 if r<2 or fan else 8 if r<6 else 4]
        if slot == 4:
            rect(face, 1, 4, 14, 10, 13)
            for y in (5, 7, 9):
                rect(face, 3, y, 10, 1, 12)
            rect(face, 2, 11, 12, 3, 0)
            for x in range(3, 14, 3):
                rect(face, x, 11, 1, 2, 5)
        put('GL_'+('OVEN', 'WASHER', 'FRIDGE', 'FAN', 'MOWER')[slot], 16*(slot%4), 16*(slot//4), face)
    quilt = panel(15, 16, 16)
    for x in (1, 14):
        rect(quilt, x, 1, 1, 3, 8)
        rect(quilt, x, 11, 2, 2, 14)
    for x in (4, 10):
        rect(quilt, x, 6, 2, 3, 0)
        rect(quilt, x, 6, 1, 1, 6)
    rect(quilt, 7, 9, 2, 1, 8)
    rect(quilt, 5, 12, 6, 1, 8)
    rect(quilt, 7, 11, 2, 1, 15)
    put('GL_QUILT', 16, 16, quilt)
    # Small wood price board with a blue maker's mark.
    label = panel(3, 32, 16)
    inset(label, 0, 0, 32, 16, 8, 7)
    inset(label, 1, 1, 30, 14, 9, 6)
    rect(label, 4, 4, 7, 8, 11)
    rect(label, 5, 5, 3, 3, 10)
    for y in (4, 7, 10):
        rect(label, 13, y, 10+y%5, 1, 8)
    put('GL_LABEL', 32, 16, label)

    # Existing furniture helpers reference fixed page indices. Copy only
    # these four pages so the same 14 KiB window renders every new layout.
    for i in (8, 10, 11, 12):
        atlas.pages[i] = islands.pages[i]
