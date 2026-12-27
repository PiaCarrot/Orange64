"""Kanto opponents. Positions are beats in the original IW scores."""

LEADER = {
    0: (13, 'Marimba', 36, 99),
    1: (50, 'Bowed strings', 48, 98),
    2: (60, 'Low horns', 81, 98),
    3: (35, 'Electric bass', 64, 114),
    4: (62, 'Arena brass', 66, 96),
    5: (0, 'Felt piano', 79, 98),
    6: (44, 'Short strings', 89, 97),
    9: (16, 'Arena kit', 63, 101),
}
ELITE = {
    0: (13, 'Marimba', 39, 91),
    1: (50, 'String ensemble', 53, 98),
    2: (28, 'Muted guitar', 85, 97),
    3: (34, 'Picked bass', 64, 104),
    4: (62, 'Brass', 73, 96),
    5: (0, 'Concert piano', 46, 103),
    6: (27, 'Electric guitar', 77, 108),
    9: (16, 'Arena kit', 64, 98),
}
TRAINER = {
    0: (13, 'Wooden mallets', 43, 98),
    1: (50, 'Strings', 52, 95),
    2: (25, 'Fingerpicked guitar', 82, 108),
    3: (32, 'Finger bass', 64, 115),
    4: (62, 'Brass', 70, 94),
    5: (0, 'Felt piano', 76, 105),
    6: (46, 'Plucked strings', 43, 101),
    9: (8, 'Island percussion', 61, 103),
}
RED = {
    0: (0, 'Piano', 36, 100),
    1: (50, 'Bowed strings', 48, 96),
    2: (27, 'Electric guitar', 71, 107),
    3: (35, 'Electric bass', 64, 111),
    4: (62, 'Brass', 74, 94),
    5: (28, 'Muted guitar', 87, 102),
    6: (47, 'Timpani', 52, 95),
    9: (16, 'Arena kit', 66, 99),
}


def leader(c):
    assert (c.loop, c.end) == (8*c.ppq, 176*c.ppq)
    N, C = c.note, c.chord
    # Three chromatic figures run headlong into each other at the top.
    # Let them lock in before the entrance of the drums and D pedal.
    for t, d, ch, k, v in c.original:
        if ch == 3:
            d *= .78 if t % 1 else .88
            v += 5 if t % 4 == 0 else -4 if t % 1 else 1
        elif ch == 4:
            if k > 90:
                ch, v = 5, v-8
            elif 88 <= t < 104:
                ch = 1 if k > 68 else 2
            else:
                v -= 8 if k >= 82 else 3
            d *= .76 if 8 <= t < 40 and d < 1 else .95
        elif ch == 5:
            d *= .74
        elif ch == 2:
            if t < 8:
                ch = 6
            v -= 9
        elif ch == 9:
            if k == 39:
                k = 38
            elif k == 37 and t % 1:
                k = 42
            elif k == 36 and t % 1 == .75:
                k, v = 45, v-14
            d = min(d, .17)
        N(ch, t, k, d, v-7 if ch in (1, 4) and k > 82 else v)
    for i in range(4):
        root = 50
        a = 8+8*i
        N(9, a, 49 if i % 2 == 0 else 46, .22, 73)
        N(2, a+.04, root, 1.06, 77)
        N(2, a+1.55, 57, .37, 66)
        N(2, a+2.04, root, .63, 74)
        C(6, a+3.52, (57, 62), .34, 73, .035)
        N(1, a+4.06, 57, 2.17, 62)
        N(2, a+5.56, 62, .37, 68)
        N(2, a+6.51, (51, 44, 51, 52)[i], .76, 76)
        if i % 2 == 0:
            c.run(5, a+2.78, (74, 69, 62), .24, .21, 66, 60)
    # D major and C major trade off. The bass has its own fast run on
    # the first D, so save the piano chords for the following answer.
    for i in range(4):
        a = 40+8*i
        root, third, fifth = (50, 54, 57) if i % 2 == 0 else (48, 52, 55)
        for j in range(2):
            t = a+4*j
            N(2, t+.02, root, 1.13, 70+4*j)
            N(2, t+1.55, fifth, .45, 70)
            C(6, t+2.50, (third+12, fifth+12), .33, 70, .03)
            if i:
                C(5, t+.77, (fifth, root+12), .47, 66, .04)
                N(5, t+3.04, third+12, .42, 63)
        N(9, a+.51, 46, .16, 63)
        N(9, a+4.51, 42, .14, 59)
    # D minor break. The rising bass is answered a beat later on
    # marimba. The brief marching passage dissolves into low strings.
    for j, k in enumerate((50, 53, 50, 55, 50, 53, 50, 50, 53, 50, 55, 50, 53, 50)):
        a = 72+j
        N(0, a+.52, k+12, .36, 73 if j % 2 else 68)
        if j % 2 == 0:
            N(2, a+.03, k, .67, 71)
    for a in (88, 96, 104):
        N(1, a+.03, 50, 3.48, 66)
        N(2, a+4.08, 50, 1.14, 70)
        N(9, a+2.49, 42, .14, 58)
        N(9, a+6.49, 46, .14, 62)
    for i, (lo, hi) in enumerate(((50, 57), (48, 55), (54, 57), (48, 55),
                                  (50, 57), (50, 57))):
        a = 112+8*i
        N(2, a+.02, lo, 2.02, 72)
        N(2, a+4.01, 50 if i == 2 else lo, 1.24, 74)
        if i < 3 or i == 4:
            c.run(5, a+.55, (lo+12, hi+12, lo+24, hi+12, lo+12), .50, .39, 65, 74)
            C(6, a+5.55, (hi, lo+12), .35, 71, .04)
    for a in (160, 168):
        for j in range(3):
            N(2, a+2*j+.04, 50, 1.11 if j == 0 else .58, 72+j)
            N(6, a+2*j+1.52, 57, .34, 70)
    for a in (39, 111, 159):
        c.run(9, a+.02, (38, 45, 45, 38), .24, .13, 68, 83)


def elite(c):
    assert (c.loop, c.end) == (12*c.ppq, 205*c.ppq)
    N, C = c.note, c.chord
    # The original contains 32nd-note drum rolls, a chromatic descent
    # under a fixed B-flat figure and long, irregular bursts of bass.
    # Keep these attacks and leave space around the fastest passages.
    for t, d, ch, k, v in c.original:
        if k > 90:
            ch, v = 5, v-13
        elif ch == 3:
            d *= .84 if d < .3 else .94
            v += 4 if t % 2 == 0 else -3 if t % .5 else 0
        elif ch == 4:
            if 36 <= t < 56 or 120 <= t < 137 or 152 <= t < 168:
                ch, v = 6, v+1
            else:
                v -= 8 if k > 80 else 3
            d *= .89 if d < .61 else .96
        elif ch == 6:
            if k < 50:
                ch = 5
            else:
                v -= 5
        elif ch == 0:
            v -= 6 if t % 1 else 0
            d *= .84
        elif ch == 2:
            d *= .81
        elif ch == 9:
            if k == 64:
                k, v = (45, v-7) if t % 2 == 0 else (42, v-14)
            elif k == 81:
                k, v = 46, v-13
            elif k == 39:
                k = 38 if t % 1 == 0 else 42
            elif k == 49 and t % 4:
                k, v = 46, v-10
            d = min(d, .14)
        N(ch, t, k, d, v-6 if ch == 1 and k > 82 else v)
    C(1, .05, (52, 59), 2.94, 62, .05)
    N(1, 4.05, 59, 2.52, 66)
    for a in (8, 12, 16, 20):
        N(6, a+.03, 51, .62, 76)
        N(1, a+.50, 58, .75, 64)
    for a in (24, 28, 32):
        N(1, a+.02, 58, 1.72, 64)
    for i in range(5):
        a = 36+4*i
        N(1, a+.03, 53, 2.37, 64)
        N(2, a+.74, 58, .19, 70)
        N(2, a+2.52, 65, .27, 75)
        if i in (1, 3):
            N(4, a+3.01, 58, .56, 73)
    # D-sharp minor and E. Pivot through the descending semitones with
    # contrary motion in the piano, then let the two guitars alternate.
    for a, root, third in ((56, 51, 54), (60, 51, 54), (66, 52, 56),
                           (82, 52, 56), (86, 52, 56), (90, 51, 54),
                           (94, 51, 54), (98, 51, 54), (102, 51, 54), (106, 51, 54)):
        N(6, a+.03, root, .82, 73)
        C(5, a+1.52, (third, root+7), .44, 65, .03)
        N(2, a+2.78, root+12, .23, 73)
    for j, k in enumerate((61, 63, 64, 66, 68, 69, 71, 73)):
        N(5, 73.03+j, k, .51, 64+j)
    for i, lo in enumerate((52, 52, 54, 54, 52, 49, 49, 51)):
        a = 113+i*4
        N(1, a+.03, lo, 1.82, 65)
        N(6, a+.76, lo+7, .45, 74)
        N(6, a+2.53, lo+12, .37, 67)
    # A-flat and D-flat chorus. Electric first time, piano response on
    # the repeat. End with a quieter minor third before the short pickup.
    for i, root in enumerate((56, 56, 54, 49, 56, 56, 54, 49)):
        a = 153+4*i
        N(2, a+.04, root, .32, 74)
        N(2, a+1.53, root+7, .26, 71)
        N(1, a+2.03, root+7, 1.34, 66)
        if i > 3:
            c.run(5, a+2.54, (root+7, root+12, root+19), .45, .30, 65, 72)
    for a in (185, 193):
        C(5, a+.04, (56, 59, 63), .81, 72, .031)
        for j in (1, 3, 5):
            N(6, a+j+.49, 63 if j != 3 else 59, .51, 71)
            N(9, a+j, 42, .14, 59)
        C(1, a+4.05, (56, 63), 2.32, 64, .04)
    N(6, 201.05, 51, .63, 76)
    N(6, 202.55, 58, .57, 71)


def trainer(c):
    assert (c.loop, c.end) == (32*c.ppq, 266*c.ppq)
    N, C = c.note, c.chord
    # The original has three active lines and no drums. Preserve the
    # exposed descent and wait for the bass to enter before the groove.
    for t, d, ch, k, v in c.original:
        if k > 90:
            ch, v = 5, v-9
        elif ch == 3:
            v += 4 if t % 2 == 0 else -3
            d *= .88
        elif ch == 4:
            if 96 <= t < 128 or 184 <= t < 218:
                ch = 1 if d > .4 else 5
            elif k < 60:
                ch = 6
            v -= 7 if k > 80 else 3
        elif ch == 2:
            if d < .13 or 96 <= t < 128 and t % .5:
                ch = 6
            v -= 6 if t % 1 else 1
            d *= .82
        elif ch == 5 and d > 2:
            ch = 1
        elif ch == 0:
            d *= .80
        N(ch, t, k, d, v-7 if ch in (1, 4) and k > 82 else v)
    for i in range(2):
        a = 8+8*i
        N(1, a+.08, 59, 2.59, 65)
        N(1, a+4.05, 54, 1.98, 63)
        N(9, a+6.53, 82, .13, 55)
        N(9, a+7.51, 64, .12, 67)
    for j, k in enumerate((59, 57, 56, 55)):
        N(5, 24.02+1.5*j, k, .96, 73)
    c.run(9, 30.02, (63, 64, 63, 64, 45, 38, 38, 45), .242, .12, 62, 83)
    # B minor / C major. Light, rolled offbeats leave holes for the
    # triplet pickup at the end of each answer. Move up a fourth at 64.
    for i, (k, third) in enumerate(((47, 50), (48, 52), (47, 50), (45, 49),
                                     (52, 55), (45, 49), (52, 55), (45, 49))):
        a = 32+8*i
        for j in range(2):
            t = a+4*j
            C(2, t+.53, (third+12, k+19), .35, 73-j*4, .039)
            N(2, t+1.74, k+12, .21, 62)
            C(6, t+2.52, (k+12, third+12), .36, 70, .029)
            if j == 0:
                N(1, t+.06, k+7, 2.04, 64)
            else:
                N(0, t+3.10, third+12, .29, 62)
                N(0, t+3.55, k+19, .29, 68)
    # Climbing B, C, C-sharp, D ostinato. Drop the kick drum and
    # emphasise the last note of each four-beat mallet answer.
    for i in range(4):
        a = 96+8*i
        N(3, a+.03, 35+i, 2.19, 78)
        N(3, a+3.52, 42+i, .39, 73)
        N(3, a+4.07, 35+i, 1.21, 75)
        N(9, a+2.49, 64, .14, 68)
        N(9, a+4.53, 82, .14, 57)
        if i < 3:
            C(5, a+5.55, (59+i, 62+i), .65, 69, .039)
    # F, G and B-flat turn. Leave the chromatic flourish at beat 148
    # unaccompanied. The next answer starts two beats into the bar.
    for a, k in ((128, 50), (131, 55), (136, 50), (139, 55), (154, 57),
                 (162, 58), (170, 57), (178, 58)):
        N(2, a+.07, k, .67, 74)
        N(2, a+1.52, k+7, .38, 70)
        if a > 150:
            C(6, a+3.52, (k, k+7), .34, 68, .03)
            c.run(5, a+4.52, (k+12, k+7, k+12, k+19), .5, .36, 66, 73)
    for i in range(4):
        a = 186+8*i
        N(3, a+.03, 46, 1.24, 76)
        N(3, a+2.52, 41, .66, 71)
        N(3, a+4.03, 46, 1.34, 80)
        N(1, a+5.05, 65, 1.59, 64)
        C(2, a+1.53, (53, 58), .38, 71, .033)
    for i, root in enumerate((57, 57, 57, 58, 59, 60)):
        a = 218+8*i
        for j in (0, 2, 4):
            C(6, a+j+.51, (root, root+7), .36, 69, .04)
        c.run(5, a+1.06, (root+12, root+7, root), .48, .44, 66, 73)
    for start, stop in ((32, 96), (128, 144), (154, 266)):
        for a in range(start, stop, 4):
            N(9, a, 36, .19, 87)
            N(9, a+1.52, 82, .12, 59)
            N(9, a+2, 38 if a < 186 or a >= 218 else 64, .14, 72)
            N(9, a+3.52, 64 if (a-start) % 8 else 42, .13, 64)
    for a in (63, 95, 153, 185, 217, 265):
        c.run(9, a+.02, (63, 64, 45, 38), .24, .12, 62, 80)


def red(c):
    from .ensemble_bends import gestures, play
    assert (c.loop, c.end) == (32*c.ppq, 204*c.ppq)
    N, C = c.note, c.chord
    bends = gestures(c, 'championbattle')
    assert len(bends) == 11
    for t, d, ch, k, v in c.original:
        if (t, k) in bends and ch != 9:
            # Channel 1 drops off the high E and A-flat at the end of
            # the two calls. Keep those answers clear of sustained harmony.
            span, n, beat, sweep, slide, delay = bends.pop((t, k))
            if sweep:
                play(c, 2, t, k, span*.985, 107 if t in (71, 99) else 99,
                     n, beat, sweep, None, delay)
            elif t in (38.4375, 70.625):
                # The original pulse stays level on these quick pickups.
                # The following note supplies the change in pitch.
                N(4, t, k, span*.94, v+7)
            else:
                play(c, 2, t, k, span*.96, v+15, n, beat, None, slide, delay)
            continue
        if ch == 3:
            d *= .75 if t % 1 else .94
            v += 4 if t % 4 == 0 else -3 if t % 1 else 0
        elif ch == 4:
            if t in (98, 160) and k == 71:
                # The horn holds straight while the guitar dips.
                v -= 2
            elif 72 <= t < 104 or 140 <= t < 172:
                ch, v = 2, v+1
            else:
                v -= 6 if k > 78 else 2
                d *= .93
        elif ch == 5:
            if t < 128 and k > 73:
                ch = 0
            v += 4
        elif ch == 6:
            if k > 51:
                ch = 0 if d > .3 else 5
            else:
                v -= 9
        elif ch == 9:
            if k == 39:
                k = 38
            elif k == 64:
                k, v = 42 if t % 1 else 45, v-12
            elif k == 81:
                k, v = 46, v-8
            elif k == 49 and t % 4:
                k, v = 42, v-10
            d = min(d, .18)
        N(ch, t, k, d, v)
    assert not bends
    # Four calls from low E-flat. Timpani answer the string entrance.
    for i, third in enumerate((66, 65, 63, 61)):
        a = 8*i
        for j in (0, 4):
            t = a+j
            N(6, t, 39, 1.04, 79+j)
            N(2, t+.04, 51, .98, 74)
            N(2, t+2.54, 58, .58, 67)
            N(6, t+3.04, 46, .56, 64)
            if i:
                C(0, t+1.54, (58, third), .54, 67, .04)
        N(9, a, 49, .26, 72)
    for i in range(4):
        a = 32+8*i
        for j in range(2):
            t = a+4*j
            N(5, t+.51, 51, .34, 74)
            N(5, t+1.54, 58, .34, 70)
            N(5, t+2.51, 51, .35, 78)
            C(2, t+.06, (51, 58), 1.18 if i % 2 else .57, 66, .046)
        N(6, a+6.07, 39, .49, 77)
        N(6, a+7.53, 46, .30, 75)
    c.run(0, 68.04, (71, 67, 71, 66, 70, 65, 69), .49, .32, 61, 78)
    for i, root in enumerate((51, 52, 51, 52)):
        a = 72+8*i
        N(1, a+.03, root, 3.18, 66)
        N(1, a+4.04, root+7, 2.69, 63)
        N(4, a+1.52, root+7, .81, 70)
        N(4, a+3.06, root+12, .66, 66)
        N(9, a+3.55, 46, .14, 60)
    # A very spare middle eight. Leave the four-beat half-tempo
    # tremolo in counterpoint to the muted guitar and bring down
    # the timpani under the suspended B and E-flat.
    for a, root in ((104, 51), (112, 51), (120, 46), (124, 47)):
        N(6, a+.02, root-12 if root > 50 else root, 1.21, 74)
        c.run(0, a+.52, (root+12, root+19, root+24, root+19), .51, .44, 66, 75)
        N(5 if a in (104, 124) else 2, a+2.55, 51, 1.22, 69)
    for j in range(8):
        N(6, 128.05+.5*j, 39, .21, 48+4*j)
    N(9, 132, 49, .24, 80)
    for a, k in ((132, 51), (136, 51), (140, 52), (144, 52), (148, 52), (152, 52),
                 (156, 51), (160, 51), (164, 52), (168, 52), (172, 51), (176, 51)):
        C(0, a+.52, (k+7, k+12), .54, 68, .04)
        N(5, a+1.75, k, .25, 70)
        N(5, a+2.51, k+7, .34, 76)
        if a % 8 == 4:
            N(1, a+.04, k, 2.96, 61)
    for a in (180, 188, 196):
        N(6, a, 39, .85, 75)
        N(6, a+4, 46, .65, 73)
        for j in (0, 2, 4, 6):
            part = 5 if a+j == 182 else 2
            N(part, a+j+.07, 51, .46, 68+j)
            N(part, a+j+.51, 58, .21, 70)
    for a in (31, 63, 103, 139, 171, 203):
        c.run(9, a+.02, (38, 45, 38, 45), .24, .11, 67, 80)


ARRANGEMENTS = {
    'Kanto-Leader': (LEADER, leader),
    'Elite-Four': (ELITE, elite),
    'Kanto-Trainer': (TRAINER, trainer),
    'Red': (RED, red),
}
