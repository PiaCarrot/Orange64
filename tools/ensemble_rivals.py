"""Guest trainers. The two tower arrangements share several original phrases."""

TRACEY = {
    0: (13, 'Marimba', 41, 101),
    1: (74, 'Island flute', 67, 87),
    2: (25, 'Acoustic guitar', 82, 106),
    3: (32, 'Finger bass', 63, 119),
    4: (114, 'Steel pans', 56, 103),
    5: (11, 'Vibraphone', 38, 102),
    6: (49, 'Soft strings', 72, 92),
    9: (8, 'Island percussion', 67, 110),
}
LAWRENCE = {
    0: (0, 'Grand piano', 37, 102),
    1: (50, 'Bowed strings', 51, 98),
    2: (60, 'Low horns', 78, 100),
    3: (35, 'Electric bass', 64, 115),
    4: (62, 'Brass section', 70, 94),
    5: (47, 'Timpani', 56, 96),
    6: (8, 'Harp', 84, 108),
    9: (16, 'Arena drums', 64, 106),
}
TOWER = {
    0: (0, 'Piano', 42, 101),
    1: (50, 'Strings', 50, 96),
    2: (27, 'Electric guitar', 79, 108),
    3: (34, 'Picked bass', 63, 107),
    4: (62, 'Brass', 69, 94),
    5: (10, 'Music box', 46, 90),
    6: (44, 'Short strings', 82, 100),
    9: (16, 'Arena kit', 67, 108),
}
SEVII = {
    0: (13, 'Marimba', 43, 99),
    1: (50, 'Bowed strings', 54, 94),
    2: (25, 'Acoustic guitar', 86, 109),
    3: (32, 'Finger bass', 64, 117),
    4: (114, 'Steel pans', 58, 103),
    5: (0, 'Piano', 40, 105),
    6: (46, 'Pizzicato', 76, 102),
    9: (8, 'Island drums', 67, 109),
}
IMAKUNI = {
    0: (13, 'Marimba', 39, 104),
    1: (60, 'Horn', 81, 99),
    2: (28, 'Muted guitar', 85, 102),
    3: (35, 'Electric bass', 63, 115),
    4: (114, 'Pan', 59, 106),
    5: (10, 'Music box', 69, 98),
    6: (46, 'Pizzicato', 44, 105),
    9: (8, 'Island percussion', 65, 109),
}


def tracey(c):
    assert (c.loop, c.end) == (40*c.ppq, 248*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, k, v in c.original:
        if ch == 1:
            if 72 <= t < 104 or 136 <= t < 152 or 200 <= t < 216:
                ch, v = 5, v+6
            else:
                d *= .88
                v -= 4
        elif ch == 3:
            v += 4 if not t % 2 else -3
            d *= .86 if t % 1 else .97
        elif ch == 4:
            if 104 <= t < 136 or 184 <= t < 200:
                ch, v = 0, v-5
            elif 136 <= t < 152:
                ch, v = 1, v-12
            d *= .93
        elif ch == 6 and d < .6:
            ch = 2
        elif ch == 9:
            if k == 39:
                k, v = (36, v+10) if not t % 4 else (64, v)
            elif k == 42:
                k = 82 if t % 2 < 1 else 42
            elif k == 37:
                k = 63 if t % 4 == 3 else 37
            d = min(d, .16)
        N(ch, t, k, d, v)
    c.run(2, .11, (52, 53, 55, 57), .98, .42, 65, 75)
    N(9, 4, 36, .17, 88)
    N(9, 6.5, 45, .17, 72)
    # Steel pan answers the flute in D minor. Change from a soft
    # two-finger backbeat to a fuller strum on the repeated verse.
    for j, (lo, third) in enumerate(((50, 53), (48, 52), (46, 50), (46, 50))*2):
        a = 8+j*4
        C(2, a+.55, (third+12, lo+19), .36, 74, .034)
        N(2, a+1.80, lo+12, .28, 66)
        C(2, a+2.55, (lo+12, third+12), .37, 71, .034)
        if j in (2, 6):
            c.run(5, a+1.03, (65, 62, 58, 53), .47, .37, 67, 75)
    for j, (lo, third) in enumerate(((50, 53), (46, 50), (50, 53), (46, 50),
                                     (50, 53), (48, 52), (46, 50), (45, 49),
                                     (46, 50), (50, 53), (46, 50), (45, 49))):
        a = 40+8*j
        N(6, a+.04, third+12, 3.18, 62)
        for turn in range(2):
            t = a+4*turn
            C(2, t+.52, (lo+7, lo+12, third+12), .39, 68, .037)
            N(2, t+2.56, lo+7, .43, 70)
            N(2, t+3.57, lo+12, .29, 65)
        if j in (1, 5, 9):
            c.run(5, a+5.12, (third+12, lo+19, lo+24, lo+19), .49, .37, 63, 72)
        elif j >= 8:
            N(4, a+4.56, lo+19, .74, 71)
            N(4, a+6.53, lo+24, .91, 76)
    # The third of the chord changes to F sharp. Leave a soft
    # guitar arpeggio under the four longer calls in the bridge.
    for i, (k, third) in enumerate(((50, 54), (50, 54), (46, 50), (48, 52))*2):
        a = 136+4*i
        if i < 3 or i == 6:
            c.run(2, a+.04, (k, k+7, k+12, third+12, k+12, k+7), .54, .60, 72, 65)
            C(6, a+.10, (third+12, k+19), 3.12, 65, .05)
        else:
            C(2, a+.55, (third+12, k+19), .34, 71, .04)
            N(2, a+2.55, k+12, .37, 72)
    for i, k in enumerate((50, 48, 47, 46, 50, 48, 46, 45)):
        a = 168+8*i
        N(6, a+.03, k+7, 2.51, 68)
        N(6, a+4.02, k+12, 2.18, 62)
        for j in (0, 4):
            C(2, a+j+.55, (k+7, k+12), .40, 72, .036)
            N(2, a+j+2.58, k+19, .41, 69)
        if i % 2:
            c.run(0, a+5.03, (k+12, k+19, k+24, k+19, k+12), .51, .37, 64, 73)
    for a in (232, 240):
        C(6, a+.05, (57, 62), 2.65, 64, .04)
        c.run(5, a+2.06, (74, 69, 65, 62, 65, 69), .49, .39, 69, 76)
    for a in (7, 39, 71, 103, 135, 167, 215, 231, 247):
        c.run(9, a+.03, (63, 64, 63, 45), .24, .12, 62, 82)


def lawrence(c):
    assert (c.loop, c.end) == (64*c.ppq, 224*c.ppq)
    N, C = c.note, c.chord
    # Leave the opening parallel fourths exposed on brass and strings.
    # A timpani stroke beneath each change of bass, with a harp echo.
    for t, d, ch, k, v in c.original:
        if ch == 3:
            d *= .94 if d >= .75 else .82
            v += 4 if t % 2 == 0 else -2
        elif ch == 4:
            if (32 <= t < 64 or t >= 192) and k < 69:
                ch = 2
            if 80 <= t < 112:
                ch = 0 if d < .5 else 1
            v -= 4
            d *= .92
        elif ch == 2 and k > 68:
            ch = 6
        elif ch == 9:
            if k == 39:
                k, v = (45, v-6) if t % 2 else (36, v+11)
            elif k == 37:
                k, v = 42, v-4
            elif k == 49 and t % 8:
                k, v = 46, v-9
            d = min(d, .20)
        N(ch, t, k, d, v)
    for j, root in enumerate((36, 36, 39, 39)):
        a = 8*j
        N(5, a, root, .99, 75)
        N(5, a+3, root+3, .86, 71)
        N(2, a+.04, root+7, 2.46, 68)
        N(2, a+3.04, root+10, 2.92, 68)
        c.run(6, a+4.51, (root+27, root+22, root+15, root+22), .51, .48, 62, 73)
    for start in (32, 192):
        for i in range(8):
            a = start+4*i
            root = 42 if i < 4 else 43
            N(5, a, root, .62, 74)
            C(0, a+.54, (root+12, root+19), .42, 68, .044)
            N(0, a+2.52, root+12, .36, 67)
            if i % 2:
                c.run(6, a+2.03, (root+19, root+24, root+31), .49, .39, 63, 72)
            else:
                N(4, a+1.54, root+19, .53, 69)
    # C minor. Arpeggiated harp and a slower harmonic rhythm over
    # the mallet solo, changing to triple piano strokes at beat 112.
    for a in (64, 72):
        C(2, a+.04, (48, 55), 2.22, 67, .03)
        c.run(6, a+1.54, (55, 60, 63, 67, 72, 67, 63, 60), .5, .53, 61, 75)
        N(5, a+6.53, 36, .77, 72)
    for i in range(4):
        a = 80+8*i
        N(5, a+.02, 36, .78, 72)
        N(5, a+4.51, 39, .52, 68)
        N(1, a+.03, 48, 2.92, 66)
        N(1, a+4.04, 55, 2.13, 62)
        N(9, a+.04, 36, .19, 86)
        N(9, a+2.06, 38, .14, 75)
        if i % 2:
            c.run(6, a+4.51, (60, 63, 67, 72, 75), .49, .38, 62, 71)
    for i, k in enumerate((48, 51, 53, 50, 48, 51, 53, 55)):
        a = 112+4*i
        C(2, a+.04, (k, k+7), 2.44, 63, .05)
        c.run(0, a+.10, (k+12, k+19, k+24), 2/3, .60, 73, 64)
        N(5, a+3.09, k-12, .68, 68)
    for i, k in enumerate((48, 48, 49, 51, 53, 53)):
        a = 144+8*i
        for j in (0, 4):
            N(2, a+j+.02, k, 1.36, 68)
            N(2, a+j+2.53, k+7, .65, 70)
            N(5, a+j, k-12, .73, 74)
        if i < 4:
            c.run(6, a+.51, (k+12, k+19, k+24, k+19), .51, .43, 62, 73)
        else:
            C(0, a+1.55, (60, 65), .48, 71, .04)
            C(0, a+5.54, (60, 67), .51, 74, .04)
    for a in (31, 63, 79, 111, 143, 171, 191, 223):
        c.run(9, a+.04, (45, 45, 38, 38), .23, .12, 62, 82)


def tower(c):
    assert (c.loop*2, c.end*2) == (115*c.ppq, 587*c.ppq)
    N, C = c.note, c.chord
    islands = c.name == 'Sevii-Trainer'
    # These two charts have their own source MIDIs. In both, the
    # plucked line is actually the bass from 48 to 136 and 244 to 276.
    for t, d, ch, k, v in c.original:
        if ch == 6 and k < 49:
            ch = 3
            v += 5 if not t % 2 else -4
            d *= .83
        elif ch == 3:
            v += 5 if not t % 2 else -3
            d *= .88
        elif ch == 4:
            if islands:
                if 104 <= t < 136 or 196 <= t < 228:
                    ch, v = 1, v-5
                elif 164 <= t < 196 and d < .4:
                    ch = 0
                else:
                    v += 2
            else:
                if 24 <= t < 48 or 88 <= t < 112 or 164 <= t < 196 or t >= 244:
                    ch, v = 2, v+1
                else:
                    v -= 8 if k > 78 else 3
            d *= .9 if d < .6 else .97
        elif ch == 5:
            if d >= 1.6:
                ch, v = 1, v-5
            elif 71 <= t < 72:
                ch = 0
            elif not islands and k >= 80:
                v -= 5
        elif ch == 9:
            if k == 81:
                k, v = (76, v-5) if islands else (46, v-9)
            elif k == 37:
                k, v = (82, v-2) if islands else (42, v+2)
            elif k == 39:
                k, v = (64, v) if islands else (38, v-3)
            elif k == 49 and t % 4:
                k, v = 42, v-9
            d = min(d, .16)
        N(ch, t, k, d, v)
    if islands:
        c.run(0, .54, (69, 67, 66, 64, 62, 61, 60), .98, .38, 66, 74)
    else:
        c.run(2, .05, (54, 53, 52, 51, 50, 49), 1, .54, 69, 78)
    for j in range(4):
        a = 8+8*j
        N(1, a+.03, 55 if j < 2 else 52, 2.53, 63)
        N(9, a, 36, .15, 84)
        if islands:
            C(2, a+.53, (55, 64), .35, 74, .042)
            C(2, a+2.54, (59, 64), .34, 67, .044)
            N(9, a+4.56, 63, .12, 64)
        else:
            N(2, a+.04, 52, .58, 71)
            N(2, a+1.56, 59, .44, 66)
            N(6, a+4.50, 64, .33, 73)
    # Opening turnaround, also the end of the loop. The last arpeggio
    # finishes just before the half-beat seam.
    for start in (40, 276):
        for i, root in enumerate((52, 52, 53, 53)):
            a = start+4*i
            C(1, a+.04, (root, root+7), 1.66, 63, .04)
            if islands:
                C(2, a+.56, (root+7, root+12), .39, 73, .04)
                N(9, a+1.79, 64, .13, 65)
            else:
                c.run(0, a+1.54, (root+12, root+19, root+12), .49, .34, 67, 73)
            N(9, a+.04, 36, .17, 85)
        N(2, start+16.08, 52, .87, 71)
    # C and D alternate under the first theme. Move the strokes from
    # the guitar to the piano on the repeat, then climb E to G in
    # semitone steps under each version's distinct chromatic runs.
    for i, k in enumerate((52, 50, 48, 50, 48, 50, 52, 53, 54, 55)):
        a = 57.5 if not i else 56+8*i
        N(1, a+.06, k, 2.57, 65)
        N(9, a+.03, 36, .15, 86)
        if islands:
            for j in (0, 4):
                C(2, a+j+.53, (k+7, k+12), .37, 72, .04)
                N(2, a+j+1.78, k+7, .27, 64)
                N(9, a+j+2.51, 64, .13, 65)
            if i in (2, 4, 6, 8):
                c.run(0, a+4.04, (k+7, k+12, k+19, k+12), .5, .38, 65, 74)
        else:
            N(2, a+.06, k, .56, 71)
            N(2, a+1.58, k+7, .41, 69)
            N(2, a+3.03, k+12, .48, 74)
            N(9, a+4.04, 36, .17, 83)
            if i < 6:
                C(0, a+4.52, (k+7, k+12), .41, 67, .04)
                C(0, a+6.55, (k+12, k+19), .44, 72, .04)
            else:
                N(4, a+5.07, k+7, .62, 67)
    for a, k in ((136, 48), (140, 48), (144, 55), (148, 51), (152, 51),
                 (156, 52), (160, 52)):
        N(6, a+.56, k+7, .41, 72)
        N(6, a+1.52, k+12, .45, 67)
        C(2, a+2.54, (k, k+7), .61 if islands else .98, 68, .04)
    for j, (k, third) in enumerate(((50, 53), (51, 55), (50, 53), (51, 55))):
        a = 164+8*j
        C(1, a+.04, (k, k+7), 2.41, 61, .041)
        c.run(0, a+1.51, (k+12, third+12, k+19, k+24), .48, .34, 64, 73)
        N(2, a+4.57, third+12, .44, 70)
        N(2, a+6.55, k+7, .47, 68)
    # The long E-flat pedal opens space for the second solo.
    for j, k in enumerate((51, 53, 51, 53, 51, 53, 48, 46, 50, 50, 50, 50)):
        a = 196+4*j
        C(6, a+.52, (k+7, k+12), .36, 69, .03)
        N(2, a+2.55, k+7, .52, 69)
        if j < 8:
            c.run(0 if islands else 2, a+1.06, (k+12, k+19, k+12), .5, .37, 63, 72)
            N(9, a+2.02, 38, .17, 73)
        elif j % 2:
            N(1, a+.04, 57, 2.16, 63)
    for j, k in enumerate((50, 51, 52, 53)):
        a = 244+8*j
        N(1, a+.05, k, 2.52, 63)
        for b in (a+.54, a+4.54):
            C(2 if islands else 0, b, (k+7, k+12), .43, 70, .036)
            N(6, b+1.97, k+19, .34, 67)
    for a in (23, 39, 103, 135, 163, 195, 227, 243, 275):
        c.run(9, a+.03, (64, 63, 45, 38) if islands else (38, 45, 45, 38),
              .23, .13, 65, 81)


def imakuni(c):
    assert (c.loop*2, c.end*2) == (5*c.ppq, 197*c.ppq)
    N, C = c.note, c.chord
    # The odd C sharp against D and G is deliberate. Let the music
    # box and steel pan argue about it. Horns get the last word.
    for t, d, ch, k, v in c.original:
        if ch == 3:
            d *= .85
            v += 5 if t % 1 == 0 else -1
        elif ch == 4:
            if 48 <= t < 64 and k < 69:
                ch = 1
                v -= 9
            d *= .91
        elif ch == 5:
            v += 5
        elif ch == 9:
            if k == 49:
                k, v = (82, v-3) if t % 8 != 2.5 else (49, v)
            elif k == 38 and t % 1:
                k, v = 64 if t % 1 == .5 else 63, v-8
            d = min(d, .17)
        N(ch, t, k, d, v)
    for j in range(12):
        a = 2.5+4*j
        if j != 11:
            N(1, a+1.52, 55, .29, 68+j % 2*8)
            N(6, a+2.03, 55, .32, 77)
            N(2, a+2.51, 61, .22, 70)
            N(2, a+3.02, 62, .24, 73)
        if j < 4:
            N(9, a+.04, 78, .12, 63)
            if j % 2:
                c.run(0, a+.27, (74, 73, 67), .22, .16, 64, 75)
        else:
            N(6, a+.03, 62, .39, 70)
    for a in (48, 52, 56, 60):
        C(6, a+.04, (48, 55), .31, 73, .04)
        N(2, a+.77, 60, .21, 71)
        N(2, a+1.52, 64, .27, 70)
        c.run(0, a+2.54, (64, 63, 60), .31, .21, 74, 61)
        N(9, a+3.78, 76, .11, 66)
    for a in (64, 68, 72, 76):
        N(1, a+.03, 55, .36, 74)
        N(1, a+1.09, 61, .24, 66)
        N(6, a+1.53, 62, .35, 71)
        c.run(2, a+2.03, (55, 61, 62), .48, .25, 68, 76)
    for a, k in ((80, 53), (84, 51), (88, 50), (92, 48)):
        N(1, a+.04, k, .67, 70)
        C(6, a+1.53, (k+7, k+12), .31, 68, .03)
        N(0, a+2.02, k+12, .23, 73)
        N(0, a+2.52, k+19, .22, 71)
        N(9, a+3.75, 78, .11, 65)
    c.run(1, 96.03, (55, 61, 62), .54, .24, 65, 79)


ARRANGEMENTS = {
    'Tracey': (TRACEY, tracey),
    'Lawrence': (LAWRENCE, lawrence),
    'Green-Tower': (TOWER, tower),
    'Sevii-Trainer': (SEVII, tower),
    'Imakuni': (IMAKUNI, imakuni),
}
