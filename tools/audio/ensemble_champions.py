"""Four champion scenes. Keep the original cadence, pauses and tempo map."""

DRAKE = {
    0: (0, 'Piano', 42, 102),
    1: (50, 'Island strings', 49, 96),
    2: (60, 'Low horns', 78, 97),
    3: (35, 'Arena bass', 64, 113),
    4: (62, 'Brass section', 72, 95),
    5: (47, 'Timpani', 50, 96),
    6: (114, 'Steel pan', 81, 102),
    9: (16, 'Arena drums', 66, 108),
}
GEETA = {
    0: (0, 'Felt piano', 48, 104),
    1: (50, 'Violins', 53, 95),
    2: (25, 'Acoustic guitar', 85, 105),
    3: (32, 'Finger bass', 63, 118),
    4: (62, 'Brass', 70, 94),
    5: (8, 'Harp', 37, 107),
    6: (46, 'Pizzicato', 82, 100),
    9: (8, 'Hand drums', 66, 107),
}
KUKUI = {
    0: (13, 'Marimba', 47, 101),
    1: (50, 'String section', 55, 94),
    2: (25, 'Acoustic guitar', 84, 110),
    3: (32, 'Finger bass', 64, 118),
    4: (62, 'Brass section', 70, 96),
    5: (114, 'Steel drums', 49, 102),
    6: (0, 'Piano', 79, 104),
    9: (8, 'Island percussion', 67, 111),
}
BLUE = {
    0: (13, 'Marimba', 41, 99),
    1: (50, 'Bowed strings', 50, 94),
    2: (27, 'Lead guitar', 76, 107),
    3: (34, 'Picked bass', 63, 103),
    4: (62, 'Brass', 71, 96),
    5: (0, 'Piano', 39, 100),
    6: (28, 'Palm mute', 86, 99),
    9: (16, 'Arena kit', 65, 106),
}


def drake(c):
    assert (c.loop, c.end) == (48*c.ppq, 260*c.ppq)
    N, C = c.note, c.chord
    # The pan foreshadows the descending bass line from the repeat.
    # A low horn takes the held chords against short answered pairs.
    for t, d, ch, k, v in c.original:
        if k > 90:
            ch, v = 0, v-8
        elif ch == 3:
            d *= .89 if t % 1 else .98
            v += 5 if t % 4 == 0 else -4 if t % 1 else 0
        elif ch == 4:
            if 80 <= t < 112 or 216 <= t < 228:
                ch, v = 6, v+2
            elif 192 <= t < 208 and k <= 68:
                ch, v = 2, v-6
            else:
                v -= 7 if k > 78 else 3
            d *= .95
        elif ch == 2:
            if k > 68:
                ch = 6
            v -= 5
        elif ch == 9:
            if k == 39:
                k = 38
            elif k == 81:
                k, v = 46, v-9
            elif k == 49 and t % 8:
                k, v = 46, v-9
            elif k == 64 or k == 45 and t % .5:
                k, v = 42, v-16
            d = min(d, .18)
        N(ch, t, k, d, v-6 if ch == 1 and k > 82 else v)
    # The opening is a 3+3+2 figure. Clip the piano and low drum
    # with the brass, leaving the written rests after the stabs.
    for i, root in enumerate((40, 36, 40, 36)):
        a = 8*i
        for j in (0, 3):
            C(0, a+j+.03, (root+12, root+19, 64), .31, 78, .03)
            N(5, a+j, root, .37, 76)
        if i >= 2:
            c.run(6, a+1.54, (71, 67, 64), .46, .32, 69, 76)
            N(9, a+4.51, 38, .16, 73)
    for j, lo in enumerate((40, 39, 38, 37, 36, 37, 38, 39)):
        N(5, 32.02+j, lo, .63, 72+j)
    C(2, 40.03, (47, 54), 2.12, 72, .024)
    c.run(5, 46.01, (35, 42, 35, 35), .5, .39, 63, 82)
    # E minor, D, A over C-sharp, C. On the second pass, catch the
    # last two piano notes of the broken chord on the steel pan.
    for j, (lo, third, top) in enumerate(((52, 55, 59), (50, 54, 57),
                                          (49, 52, 57), (48, 52, 55))*2):
        a = 48+j*4
        N(2, a+.03, lo, 1.26, 73)
        N(2, a+2.56, top, .52, 67)
        for i, k in enumerate((third, top, lo+12, top, third)):
            N(6 if i > 2 and j >= 4 else 0, a+.52+.50*i, k+12, .42, 64+i*2)
        if not j % 2:
            N(5, a, lo-12, .78, 70)
    for a, k in ((80, 52), (88, 48), (96, 52), (104, 48), (108, 50)):
        N(2, a+.04, k, 2.31, 73)
        N(4, a+1.58, k+7, .42, 67)
        N(4, a+2.08, k+12, .75, 69)
        if a < 104:
            C(0, a+4.56, (k+7, k+12), .49, 73, .033)
            N(2, a+6.02, k, .92, 68)
    # A broad string line under the pan, then the whole march rises
    # from C and D to E-flat and F. Add a little timpani at each turn.
    for j, (root, third) in enumerate(((48, 52), (45, 48), (52, 56), (52, 57),
                                       (48, 52), (50, 54), (48, 52), (50, 54),
                                       (51, 55), (53, 57))):
        a = 112+j*8
        C(2, a+.04, (root, root+7), 2.35, 68, .035)
        for b in (a+.55, a+4.55):
            c.run(6 if j % 2 else 0, b, (third+12, root+19, root+24, root+19),
                  .5, .38, 64, 72)
        if j >= 5:
            N(5, a, root-12, .83, 79)
            N(5, a+6.5, root-5, .53, 66)
            N(5, a+7.5, root-12, .38, 71)
    # Return to the opening rhythm at half the density before the pickup.
    for j, k in enumerate((48, 47, 52, 48, 50, 56, 52, 48, 50, 52, 52, 48, 50, 52, 52, 48, 50)):
        a = 192+4*j
        N(5, a, k-12, .71, 74)
        N(0, a+1.53, k+7, .55, 67)
        N(0, a+2.54, k+12, .56, 72)
        if j >= 9:
            C(2, a+.04, (k, k+7), 1.24, 66, .03)
            N(9, a+3.54, 42, .13, 61)
    for a in (47, 79, 111, 159, 191, 227, 259):
        c.run(9, a+.03, (38, 45, 45, 38), .238, .12, 63, 84)


def geeta(c):
    assert (c.loop, c.end) == (20*c.ppq, 224*c.ppq)
    N, C = c.note, c.chord
    # At the first tempo change the C/F/G figure starts in two octaves.
    # Split it between piano, harp and strings. Whenever the source
    # takes the figure higher, thin the texture under the top note.
    for t, d, ch, k, v in c.original:
        if k > 90:
            ch, v = 0, v-14
        elif ch == 3:
            d *= .88
            v += 5 if t % 2 == 0 else -2
        elif ch == 4:
            if 20 <= t < 52:
                ch = 5 if int(t//4) % 2 else 0
                v -= 7 if t % 1 else 1
            elif 52 <= t < 84 or 120 <= t < 136:
                ch = 1 if d > .4 else 5
                v -= 4
            elif 160 <= t < 196:
                ch = 0 if d < .5 else 4
                v -= 2
            else:
                v -= 8 if k > 78 else 3
            d *= .89 if d < .6 else .96
        elif ch == 6:
            d *= .76
        elif ch == 9:
            # Hand-drum rolls with alternating open and muted strokes.
            if k == 64:
                if t % 1 == .5:
                    k, v = 63, v-8
                elif t % 1 == .75:
                    k, v = 82, v-15
                else:
                    v -= 11
            if k == 49 and t % 4:
                k, v = 42, v-9
            d = min(d, .16)
        N(ch, t, k, d, v-7 if ch == 1 and k > 81 else v)
    for a, k in ((0, 51), (4, 51), (8, 53), (12, 53), (16, 53)):
        C(2, a+.05, (k, k+7), .83, 75, .046)
        if a >= 8:
            N(1, a+.03, 57, 1.84, 63)
    # The intro drops out for a full beat before the double-time reply.
    c.run(5, 18.04, (72, 69, 65, 60), .19, .20, 70, 56)
    for j in range(8):
        a = 20+4*j
        N(1, a+.06, 53 if j % 2 else 55, 2.37, 66)
        if j % 2:
            N(2, a+.54, 48, .52, 70)
            N(2, a+2.52, 55, .36, 68)
        if j >= 2:
            N(6, a+1.51, 60, .35, 73)
        if j >= 3:
            N(9, a+2.51, 76, .12, 60)
    # Keep C in the bass when the upper E alternates with A-flat.
    # Place the rolled chord early enough that the melody can answer.
    for j, top in enumerate((68, 64, 68, 69, 68, 64, 68)):
        a = 52+4*j
        C(2, a+.54, (48, 55, top-12), .48, 69, .047)
        N(2, a+2.51, 60, .39, 73)
        N(0, a+3.03, top, .45, 71)
        if j in (1, 3, 5):
            N(4, a+.08, 55, 1.19, 64)
    C(5, 81.53, (55, 60, 67), .18, 64, .041)
    # At the final tempo the G major cadence extends over two bars.
    # Swap the melody and the countermelody when it returns at 160.
    for repeat in (84, 160):
        for j, (lo, third, fifth) in enumerate(((48, 52, 55), (53, 56, 60), (53, 56, 60),
                                               (55, 59, 62), (55, 59, 62), (48, 52, 55),
                                               (53, 56, 60), (53, 57, 60), (46, 50, 53))):
            a = repeat+4*j
            ch = 2 if repeat == 84 else 6
            C(ch, a+.52, (third, fifth), .38, 67, .037)
            N(ch, a+2.78, lo+12, .24, 72)
            N(1, a+.04, fifth, 1.82, 61)
            if j % 2:
                c.run(5, a+2.07, (third+12, fifth+12, lo+24), .49, .35, 64, 70)
    for a, k in ((120, 48), (124, 51), (128, 48), (132, 53), (136, 48),
                 (140, 48), (144, 53), (148, 54), (152, 53), (156, 53)):
        N(6, a+.04, k, .43, 74)
        N(6, a+1.53, k+7, .44, 71)
        N(2, a+2.55, k+12, .57, 68)
        if a < 136:
            N(3, a+3.05, k-12, .69, 73)
    for j, k in enumerate((48, 55, 46, 56, 51, 50, 55)):
        a = 196+4*j
        C(1, a+.03, (k, k+7), 2.11, 61, .04)
        c.run(5, a+.54, (k+7, k+12, k+19, k+12, k+7), .48, .37, 65, 75)
        if j % 2:
            N(9, a+3.52, 38, .16, 69)


def kukui(c):
    assert (c.loop, c.end) == (40*c.ppq, 296*c.ppq)
    N, C = c.note, c.chord
    # The high-speed pickup is a hand-drum solo. Keep all its tuplet
    # strokes. Each eighth of the roll gets its own open or closed tone.
    stroke = 0
    for t, d, ch, k, v in c.original:
        if k > 90 or ch == 1 and k >= 84 and t >= 272:
            ch, v = 6, v-10
        elif 40 <= t < 48 and ch in (0, 1):
            # Hand the bright octave to the piano on the first call.
            ch, v = 6, v-8
        elif ch == 3:
            v += 4 if t % 2 == 0 else -2
            d *= .93
        elif ch == 4:
            if t < 40 or 120 <= t < 152 or 184 <= t < 216 or t >= 272:
                ch, v = 5, v+2
            elif 40 <= t < 84:
                ch = 2 if k < 68 and d < .5 else 4
            if ch == 4:
                v -= 6 if k > 78 else 2
            d *= .86 if d < .3 else .94
        elif ch == 9:
            if k == 37:
                k = (45, 63, 37, 64, 78, 63, 64, 37)[stroke % 8]
                v += 13 if stroke % 4 == 0 else 2
                stroke += 1
            if k == 36 and t % 1:
                k, v = (45, v-10) if t % .5 == 0 else (63, v-16)
            elif k == 49 and t % 8:
                k, v = 82, v-10
            d = min(d, .13)
        N(ch, t, k, d, v-9 if ch == 1 and k > 82 else v)
    for j, k in enumerate((57, 58, 60, 61)):
        for a in (1+4*j, 24+2*j):
            N(2, a+.07, 50, .67, 77)
            N(6, a+.43, k, .52, 66)
    # The CGB band cuts out together from beat 36 until beat 40.
    # Tuck both replies inside the held D to preserve that long stop.
    C(2, 32.03, (50, 54, 57, 62), 3.3, 75, .04)
    N(5, 33.5, 69, .81, 65)
    N(1, 34.03, 62, 1.55, 58)
    N(5, 35, 74, .66, 64)
    for beat, key in ((41.52, 45), (42.03, 38), (43.55, 45),
                      (44.03, 38), (45.55, 45), (46.03, 38), (47.51, 45)):
        N(3, beat, key, .36 if key == 45 else .88, 73 if key == 45 else 81)
    for i in range(11):
        a = 40+4*i
        k = 56 if i in (4, 8) else 58 if i in (6, 10) else 57
        if i:
            C(2, a+.58, (50, k), .43, 76, .044)
        N(2, a+1.76, 62, .27, 66)
        C(2, a+2.52, (k, 64), .43, 70, .04)
        N(9, a+1.51, 82, .12, 59)
        if i % 2:
            N(5, a+3.03, 74, .40, 71)
            N(5, a+3.55, 76, .32, 66)
        if 1 <= i < 10:
            N(9, a+.03, 36, .17, 85)
            N(9, a+2.06, 38, .14, 72)
    C(6, 85.54, (57, 64, 69), .34, 66, .045)
    # Guitar offbeats continue under the lyrical A section and stop
    # for the snare rolls at 152. Pan plays a separate, rising answer.
    verse = (45, 50, 45, 53, 52, 50, 45, 53,
             45, 50, 45, 53, 45, 50, 45, 45)
    for i, k in enumerate(verse):
        a = 88+4*i
        N(2, a+.04, k, .64, 75)
        C(2, a+1.55, (k+7, k+12), .34, 70, .04)
        if i in (1, 3, 4, 7):
            c.run(5, a+2.05, (k+12, k+19, k+24), .48, .32, 68, 77)
        if i < 6 or i >= 8:
            N(9, a+1.02, 82, .14, 60)
            N(9, a+2.05, 38, .15, 74)
            N(9, a+3.51, 64, .14, 63)
    for a, k in ((152, 54), (156, 52), (160, 49), (164, 54),
                 (168, 50), (172, 49), (176, 54), (180, 51)):
        N(2, a+.54, k, .41, 70)
        N(2, a+2.51, k+7, .38, 72)
    # Piano takes over the guitar's rhythm on the brighter reprise.
    roots = (54, 54, 52, 54, 47, 51, 52, 52, 45, 45, 50, 56, 45, 45, 49, 49)
    for j, k in enumerate(roots):
        a = 184+4*j
        C(6, a+.53, (k+7, k+12), .52, 72, .035)
        N(2, a+1.76, k, .25, 68)
        N(2, a+2.53, k+7, .31, 72)
        if not j % 2:
            N(3, a+.03, k-12, 1.36, 73)
            N(9, a+.04, 36, .17, 83)
        N(9, a+1.55, 82, .12, 59)
        N(9, a+3.52, 64, .14, 67)
    for j in range(6):
        a = 248+8*j
        N(3, a+.03, 41, 1.14, 78)
        N(3, a+3.52, 36, .38, 72)
        N(3, a+4.03, 41, 1.04, 80)
        if j < 3:
            c.run(5, a+3.04, (72, 69, 65, 60, 65), .51, .34, 74, 62)
        else:
            C(2, a+.54, (53, 60), .39, 71, .04)
            C(2, a+2.53, (57, 60), .37, 71, .04)
            N(6, a+5.08, 60, .43, 66)
            N(6, a+6.54, 65, .45, 72)
    c.run(9, 295.03, (63, 64, 45, 38), .23, .12, 68, 85)


def blue(c):
    assert (c.loop, c.end) == (40*c.ppq, 212*c.ppq)
    N, C = c.note, c.chord
    # Crossed chromatic lines. The muted guitar shadows the descending
    # voice in every second bar. Hold back the full lead until beat 40.
    for t, d, ch, k, v in c.original:
        if k > 90:
            ch = 5
        elif ch == 3:
            v += 4 if not t % 2 else -3
            d *= .84
        elif ch == 4:
            if t < 8 or 40 <= t < 56 or 80 <= t < 96 or 132 <= t < 164 or t >= 196:
                ch = 2
            elif 24 <= t < 40 and k < 73:
                ch, v = 6, v-4
            else:
                v -= 7 if k > 78 else 4
            d *= .94 if d > .4 else .81
        elif ch == 9:
            if k == 36 and t % 1:
                k, v = (45, v-18) if t % 1 == .5 else (42, v-23)
            elif k == 64:
                k, v = (45, v-9) if t % 1 == 0 else (42, v-11)
            elif k == 39:
                k = 38 if t % 1 == 0 else 42
            d = min(d, .17)
        N(ch, t, k, d, v-5 if ch == 1 and k > 80 else v)
    for j, k in enumerate((54, 55, 57, 56)):
        N(1, 2*j+.03, k, 1.25, 65)
    for a in (8, 12, 16, 20, 24, 28, 32, 36):
        N(6, a+.54, 54, .34, 75)
        N(6, a+1.79, 61, .26, 68)
        N(6, a+2.54, 54, .31, 76)
        if a < 24:
            N(2, a+.03, 61, 1.12, 71)
    for j, root in enumerate((54, 53, 52, 49, 56, 56, 49, 49, 54, 53, 52, 49)):
        a = 40+2*j
        C(5, a+.53, (root, root+7), .48, 68, .03)
        N(6, a+1.56, root, .32, 72)
        if j in (0, 4, 8):
            N(9, a+.04, 36, .16, 82)
    for a in (64, 68, 72, 76, 80, 84, 88, 92):
        C(6, a+.52, (54, 61), .36, 71, .04)
        N(6, a+2.54, 61, .29, 68)
        if a in (80, 84):
            c.run(5, a+1.05, (61, 64, 66, 73), .49, .36, 68, 76)
            N(9, a+2.01, 38, .14, 76)
    # The three rising statements change by a semitone. Lead guitar
    # replies to the trumpet on the weak beat, only the longer notes
    # acquire the lower fifth. The bridge switches roles between them.
    for j, k in enumerate((54, 54, 55, 55, 56, 56, 56, 56, 56)):
        a = 96+4*j
        N(2, a+.53, k+7, .52, 71)
        N(2, a+1.54, k+12, .61, 76)
        N(2, a+3.02, k, .66, 67)
        if j % 2:
            N(1, a+.05, k+7, 2.22, 64)
    for j, k in enumerate((57, 54, 47, 49, 52, 48, 51, 54)):
        a = 132+4*j
        N(4, a+.06, k+7, .66, 69)
        C(5, a+1.54, (k, k+7), .47, 70, .035)
        N(4, a+2.54, k+12, .52, 67)
        N(6, a+3.78, k+7, .21, 66)
    for j, k in enumerate((57, 52, 54, 55, 56, 49, 49, 54, 48, 56, 54, 54)):
        a = 164+4*j
        N(6, a+.52, k, .30, 69)
        N(6, a+2.52, k+7, .30, 73)
        C(2 if j < 8 else 4, a+.02, (k, k+7), 1.08, 64, .04)
        if j in (0, 3, 10, 11):
            c.run(5, a+1.55, (k+7, k+12, k+19, k+12), .47, .36, 65, 73)
    for a in (39, 79, 95, 131, 163, 211):
        c.run(9, a+.04, (45, 38, 45, 38), .23, .12, 64, 80)


ARRANGEMENTS = {
    'Drake-Champion': (DRAKE, drake),
    'Geeta': (GEETA, geeta),
    'Kukui': (KUKUI, kukui),
    'Blue': (BLUE, blue),
}
