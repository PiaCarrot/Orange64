"""Legendary encounters. All entries use the original IW conductor track."""

MEGA = {
    0: (0, 'Piano', 44, 103),
    1: (50, 'Bowed strings', 51, 94),
    2: (27, 'Electric guitar', 81, 108),
    3: (34, 'Picked bass', 63, 105),
    4: (62, 'Brass', 71, 95),
    5: (11, 'Vibraphone', 77, 104),
    6: (47, 'Timpani', 49, 96),
    9: (16, 'Arena kit', 66, 107),
}
SUICUNE = {
    0: (0, 'Piano', 43, 105),
    1: (74, 'Flute', 65, 87),
    2: (8, 'Harp', 82, 106),
    3: (32, 'Finger bass', 63, 119),
    4: (50, 'Bowed strings', 53, 95),
    5: (11, 'Vibraphone', 74, 105),
    6: (46, 'Plucked strings', 40, 100),
    9: (8, 'Hand percussion', 66, 102),
}
BIRDS = {
    0: (0, 'Piano', 41, 102),
    1: (50, 'String ensemble', 55, 94),
    2: (60, 'Low horns', 73, 97),
    3: (35, 'Electric bass', 64, 112),
    4: (62, 'Brass', 70, 95),
    5: (8, 'Harp', 84, 104),
    6: (47, 'Timpani', 48, 98),
    9: (16, 'Arena drums', 65, 105),
}
EON = {
    0: (13, 'Marimba', 42, 98),
    1: (74, 'Flute', 66, 88),
    2: (25, 'Acoustic guitar', 83, 105),
    3: (35, 'Electric bass', 64, 113),
    4: (62, 'Brass', 69, 93),
    5: (50, 'Bowed strings', 48, 96),
    6: (0, 'Piano', 78, 101),
    9: (16, 'Arena kit', 62, 107),
}


def mega(c):
    from .ensemble_bends import gestures, play
    assert (c.loop, c.end) == (72*c.ppq, 248*c.ppq)
    N, C = c.note, c.chord
    bends = gestures(c, 'marshadowbattle')
    assert set(bends) == {(40, 85), (40.5, 85)}
    # The opening leaves the bass absent for much of the first 32
    # beats. Put a bell above a low piano in that space. The arena
    # drums arrive only when the source breaks its silence at 32.
    for t, d, ch, k, v in c.original:
        if (t, k) in bends:
            # In the CGB playback the first high C-sharp holds steady,
            # then the second one dives a major sixth into the brass.
            span, n, beat, sweep, slide, delay = bends[t, k]
            if t == 40:
                N(2, t, k, .44, 92)
            else:
                play(c, 2, t, k, span*.98, 109, n, beat, sweep, slide, delay)
            continue
        if k > 90:
            ch, v = 0, v-11
        elif ch == 4:
            if t == 40:
                v -= 5
            elif t < 32:
                ch = 0 if k <= 60 else 5
            elif 40 <= t < 72 or 104 <= t < 136 or 200 <= t < 216:
                ch = 2
            else:
                v -= 8 if k >= 80 else 4
            d *= .92
        elif ch == 3:
            v += 5 if t % 4 == 0 else -2
            d *= .88 if t % 1 else .94
        elif ch == 6:
            ch = 0 if k > 51 else 6
        elif ch == 9:
            if k == 39:
                k, v = (36, v+13) if not t % 2 else (45, v-7)
            elif k == 37:
                k, v = 42, v-4
            elif k == 81:
                k, v = 46, v-9
            elif k == 38 and not t % 4:
                k, v = 36, v+8
            d = min(d, .16)
        N(ch, t, k, d, v-7 if ch == 1 and k > 81 else v)
    for i, k in enumerate((54, 54, 49, 47, 54, 54, 49, 49)):
        a = 4*i
        N(0, a+.03, k-12, 2.34, 69+i)
        N(5, a+1.55, k+7, .62, 64)
        if i >= 4:
            N(2, a+2.54, k, .96, 66)
    N(6, 32, 42, .87, 78)
    c.run(6, 38.03, (37, 37, 42, 42), .48, .39, 68, 83)
    for i in range(4):
        a = 40+8*i
        N(6, a, 42, .86, 74)
        N(6, a+4, 37, .84, 68)
        c.run(0, a+.54, (54, 61, 66, 69, 66, 61), .49, .43, 66, 73)
        N(4, a+4.04, 54, 1.36, 70)
        N(4, a+6.55, 61, .52, 67)
    # The middle pair of verses has a real change of ending. In the
    # second, the C sharp major turnaround replaces the D answer.
    for i, (k, third, fifth) in enumerate(((54, 57, 61), (50, 54, 57), (47, 50, 54),
                                          (50, 54, 57), (54, 57, 61), (50, 54, 57),
                                          (47, 50, 54), (49, 53, 56))):
        a = 72+8*i
        N(6, a, k-12, .81, 77)
        for j in (0, 4):
            C(0, a+j+.54, (third, fifth), .55, 72, .038)
            N(0, a+j+2.53, k+12, .43, 68)
        other = 2 if i < 4 else 4
        N(other, a+1.54, fifth+12, .46, 69)
        N(other, a+2.03, k+12, .87, 71)
        N(other, a+5.53, third+12, .47, 69)
        if i % 2:
            c.run(5, a+5.03, (k+12, fifth+12, k+24, fifth+12), .50, .42, 63, 69)
    for a, k in ((136, 50), (144, 54), (152, 50), (160, 49)):
        C(1, a+.05, (k, k+7), 2.16, 64, .045)
        c.run(2, a+.55, (k+12, k+7, k+12, k+19), .5, .34, 69, 76)
        N(6, a+4.01, k-12, .65, 74)
        C(0, a+5.55, (k+7, k+12), .37, 71, .045)
    for j, k in enumerate((49, 50, 52, 50)):
        a = 168+4*j
        N(5, a+.06, k+12, 1.48, 72)
        N(5, a+1.55, k+19, .92, 64)
        N(6, a+3.02, k-12, .63, 73)
    # A descending piano response over the long high horn line.
    for j in range(8):
        a = 184+4*j
        c.run(0, a+.03, (73, 69, 66, 61, 57, 54), .5, .45, 72, 62)
        N(6, a, 42, .58, 71)
        if j % 2:
            N(6, a+2.52, 37, .51, 76)
    for a in range(216, 244, 4):
        N(2, a+.04, 54, .71, 71)
        N(2, a+1.52, 60, .39, 70)
        N(2, a+2.53, 59, .52, 69)
        if a % 8 == 0:
            N(6, a, 42, .76, 78)
    C(5, 244.04, (61, 66, 69), 2.34, 70, .046)
    for a in (71, 103, 135, 167, 183, 215, 247):
        c.run(9, a+.03, (38, 45, 45, 38), .23, .13, 62, 83)


def suicune(c):
    assert (c.loop, c.end) == (40*c.ppq, 330*c.ppq)
    N, C = c.note, c.chord
    # Water-like answering figures. The original flute switches with
    # the vibraphone on alternate phrases. Save real drum strokes for
    # the low B/F ostinato, where the source has only two active parts.
    for t, d, ch, k, v in c.original:
        if k > 90:
            ch, v = 0, v-11
        elif ch == 1:
            if 72 <= t < 104 or 136 <= t < 168 or 232 <= t < 248 or t >= 296:
                ch, v = 5, v+4
            else:
                d *= .92
                v -= 3
        elif ch == 3:
            d *= .88
            v += 4 if not t % 2 else -2
        elif ch == 4:
            if 200 <= t < 232 or 248 <= t < 264:
                ch = 6 if k < 55 else 0
            elif 232 <= t < 248 or 264 <= t < 280:
                ch = 0 if k < 57 else 5
            elif 56 <= t < 72 or 104 <= t < 120 or 152 <= t < 168:
                ch = 2 if d < .61 else 4
            v -= 9 if k > 82 else 4
            d *= .93
        elif ch == 6 and k < 48:
            ch = 0
        N(ch, t, k, d, v)
    N(5, .02, 69, 2.26, 74)
    c.run(2, .52, (57, 64, 69, 76, 81, 76), .51, .58, 63, 71)
    for i in range(4):
        a = 8+8*i
        C(0, a+.05, (45, 52), 1.67, 68, .056)
        c.run(2, a+1.53, (57, 62, 64, 69, 64, 62), .50, .55, 62, 72)
        N(5, a+5.04, 69, 1.26, 70)
        N(5, a+6.56, 64, .76, 63)
    for i, (k, mid, hi) in enumerate(((45, 50, 52), (45, 50, 52), (48, 52, 55),
                                      (48, 52, 55))*2):
        a = 40+8*i
        for j in (0, 4):
            c.run(2, a+j+.51, (mid+12, hi+12, k+24, hi+12), .50, .52, 63+j, 71)
            N(6, a+j+3.03, k+12, .43, 70)
        C(0, a+.04, (k, hi), 1.41, 71, .05)
        if i % 2:
            N(9, a+1.51, 82, .14, 55)
            N(9, a+5.51, 64, .14, 63)
    for j, k in enumerate((47, 48, 50, 48, 47, 47, 47, 47)):
        a = 104+8*j
        for off in (0, 4):
            N(0, a+off+.04, k, .85, 70)
            N(0, a+off+1.52, k+7, .53, 68)
            N(0, a+off+2.53, k+12, .48, 72)
        if j in (0, 2, 5, 7):
            c.run(2, a+4.03, (k+7, k+12, k+19, k+24, k+19, k+12), .5, .41, 66, 73)
    for j, k in enumerate((47, 48, 47, 48, 47, 48, 52, 48)):
        a = 168+4*j
        C(5, a+.04, (k+12, k+19), 1.37, 67, .06)
        N(6, a+1.55, k+7, .35, 74)
        N(6, a+2.53, k+12, .39, 69)
    # B/E/F becomes D/G/Ab in the second strain. Preserve the
    # tritones instead of filling them out into major or minor triads.
    for j in range(10):
        a = 200+8*j
        k = 50 if j in (4, 5, 8, 9) else 47
        for off in (0, 4):
            t = a+off
            N(9, t, 36, .18, 82)
            N(9, t+1.54, 82, .12, 58)
            N(9, t+2.05, 64, .13, 65)
            N(9, t+3.53, 63 if off else 42, .11, 61)
            N(2, t+.53, k+12, .38, 68)
            N(2, t+2.53, k+17, .42, 72)
        if not j % 2:
            N(4, a+.07, k+12, 3.18, 63)
            N(4, a+4.05, k+17, 2.51, 60)
        else:
            c.run(5, a+4.53, (k+18, k+17, k+12, k+17, k+18), .53, .45, 65, 72)
    for i, k in enumerate((45, 45, 48, 48, 48, 45)):
        a = 280+8*i
        C(0, a+.04, (k, k+7), 1.51, 72, .046)
        N(6, a+2.51, k+12, .47, 73)
        c.run(2, a+3.51, (k+7, k+12, k+19, k+24, k+19, k+12, k+7),
              .48, .56, 65, 76)
        if i % 2:
            N(9, a+1.53, 82, .13, 57)
            N(9, a+5.53, 82, .13, 61)
    c.run(2, 328.04, (52, 57, 64, 69), .49, .41, 65, 74)


def birds(c):
    assert (c.loop*2, c.end*2) == (c.ppq, 721*c.ppq)
    N, C = c.note, c.chord
    # Three registers in the opening. Alternate piano and harp for
    # the fluttering line, reserve the bowed notes for the long calls,
    # and reassign the very high string accents to piano harmonics.
    for t, d, ch, k, v in c.original:
        if k > 90:
            ch, v = 0, v-12
        elif ch == 3:
            d *= .91
            v += 4 if (t-.5) % 2 == 0 else -2
        elif ch == 4:
            if t < 80.5 and d < .33:
                ch = 5 if (t-.5) % 1 in (.25, .75) else 0
            elif 264.5 <= t and d < .34:
                ch = 5 if (t-.5) % 1 in (0, .5) else 0
            elif 128.5 <= t < 176.5 and k < 69:
                ch = 2
            elif k <= 51:
                ch = 3
            v -= 8 if k >= 80 else 4
            d *= .86 if d < .42 else .96
        elif ch == 5:
            v -= 5 if k >= 80 else 2
        elif ch == 6 and k > 51:
            ch = 2
        elif ch == 9 and k == 39:
            k = 45
        N(ch, t, k, d, v-9 if ch == 1 and k > 80 else v)
    for i, k in enumerate((46, 44, 41, 47)):
        a = .5+4*i
        N(6, a, k, .40 if i==2 else .72, 72)
        N(2, a+.04, k+7, .32 if i==2 else 1.21, 66)
    # These sections share the top pattern but the final return is
    # accompanied by the original long, triplet-based counterline.
    for start, groups in ((16.5, 8), (264.5, 10)):
        for j in range(groups):
            a = start+8*j
            lo = 42 if j % 2 else 46
            N(6, a+.02, lo, .81, 75)
            N(6, a+4.55, 41, .52, 67)
            N(2, a+.05, lo+12, 2.19, 63)
            N(2, a+4.05, 53, 1.82, 64)
            if start < 20:
                N(1, a+2.03, 58, 1.32, 64)
                N(1, a+5.56, 61 if not j % 2 else 66, 1.06, 66)
            else:
                N(4, a+2.54, 58, .55, 65)
                N(4, a+3.55, 53, .42, 68)
            if j % 2:
                N(9, a+.04, 36, .16, 84)
                N(9, a+3.02, 42, .12, 59)
                N(9, a+6.55, 45, .15, 66)
    for i, k in enumerate((46, 47, 46, 42, 48, 42, 44, 49, 44, 52, 47, 43, 50, 50, 45)):
        a = 80.5+8*i
        C(2, a+.05, (k, k+7), 1.88, 63, .04)
        N(6, a, k-12 if k > 50 else k, .63, 73)
        if i < 6:
            c.run(0, a+1.54, (k+7, k+12, k+19, k+12), .49, .39, 65, 72)
            N(1, a+4.04, k+12, .51 if a==104.5 else 2.39, 65)
        else:
            N(4, a+2.53, k+7, .45, 70)
            c.run(5, a+4.55, (k+7, k+12, k+19, k+24, k+19), .49, .55, 64, 73)
        if i % 2 == 0:
            N(9, a+4.05, 36, .18, 85)
            N(9, a+6.04, 38, .14, 70)
    # A very different texture at the central march. The source
    # snare pattern stays in the foreground. Keep a soft brass choir
    # under the strings until the opening returns on a half-beat.
    for i, k in enumerate((47, 45, 47, 54, 47, 47, 45, 48)):
        a = 200.5+8*i
        N(6, a+.01, k-12, .73, 74)
        N(6, a+4.51, k-5, .56, 68)
        C(2, a+.06, (k, k+7), 2.07, 64, .05)
        c.run(4, a+2.56, (k+7, k+12, k+19), .52, .46, 64, 70)
        C(0, a+5.04, (k+12, k+19), .57, 70, .04)
        N(9, a+7.54, 42, .13, 57)
    for j in range(4):
        a = 344.5+4*j
        N(6, a, 46 if j < 2 else 37, .81, 73)
        N(2, a+.04, 53 if j < 2 else 49, 1.38, 66)
        N(2, a+2.51, 58 if j < 2 else 54, .61, 71)
    for a in (79.5, 127.5, 175.5, 199.5, 231.5, 263.5, 295.5, 343.5):
        c.run(9, a+.03, (45, 45, 38, 38), .23, .12, 62, 81)


def eon(c):
    assert (c.loop*4, c.end*4) == (128*c.ppq, 2151*c.ppq)
    N, C = c.note, c.chord
    # A long duet with nine different tempo entries. The brass and
    # flute each sing a verse, the strings come forward at 96, and
    # all three are back for the reprise. Keep the busy source snare
    # but alternate closed hat, rim and tom for the weaker attacks.
    for t, d, ch, k, v in c.original:
        if ch == 1:
            if k > 84:
                ch, v = 6, v-4
            elif 64 <= t < 96 or 192 <= t < 224 or 309 <= t < 341 or 436.75 <= t < 468.75:
                ch, v = 5, v+3
            else:
                d *= .91
                v -= 2 if k > 73 else 0
        elif ch == 3:
            d *= .88
            v += 4 if t % 2 == 0 else -3
        elif ch == 4:
            if 96 <= t < 160 or 253 <= t < 277 or 373 <= t < 402.75 or 468.75 <= t < 498.75:
                ch = 5 if d >= .43 else 0
            elif 32 <= t < 64 or 277 <= t < 309 or 402.75 <= t < 436.75:
                ch = 6 if k < 64 else 4
            v -= 7 if k >= 80 else 4
            d *= .92
        elif ch == 9:
            if k == 39:
                k, v = (45, v-8) if t % 4 == 0 else (42, v-9)
            elif k == 38 and t % 1:
                k, v = (37, v-7) if t % 2 < 1 else (42, v-13)
            elif k == 36 and t % 1:
                k, v = 45, v-17
            d = min(d, .17)
        N(ch, t, k, d, v)
    # D minor and B-flat. The brass gets a quiet rolled guitar step
    # above the moving bass, with piano replies on the second pass.
    for i in range(12):
        a = 8*i
        k, third = (50, 53) if i % 2 == 0 else (46, 50)
        for b in (a, a+4):
            C(2, b+.53, (third+12, k+19), .36, 70, .039)
            N(2, b+2.54, k+12, .38, 73)
        if i < 4:
            N(5, a+.04, k+7, 2.43, 64)
            N(5, a+4.03, k+12, 2.08, 66)
        elif i < 8:
            C(5, a+.03, (k+7, k+12), 2.59, 63, .044)
            N(4, a+4.04, k+7, 1.31, 66)
        else:
            c.run(6, a+3.55, (k+12, third+12, k+19, k+24, k+19),
                  .51, .39, 65, 73)
    # A separate answer over the A major cadence before the return.
    for i, k in enumerate((46, 43, 46, 45, 46, 43, 46, 45, 50, 46, 50, 46)):
        a = 96+8*i
        N(4 if i < 8 else 5, a+.04, k+7, .37 if a==160 else 1.67, 64)
        keys = (k+19, k+12, k+7) if a==160 else (k+12, k+19, k+12, k+7)
        c.run(6, a+(1.04 if a==160 else .54), keys, .5, .39, 65, 72)
        C(2, a+4.55, (k+7, k+12), .39, 71, .036)
        N(2, a+6.54, k+19, .38, 68)
        if i in (3, 7, 11):
            c.run(9, a+7.04, (38, 45, 45, 38), .23, .12, 64, 82)
    for i, k in enumerate((46, 45, 46, 41, 46, 45, 46, 41)):
        a = 192+8*i
        N(2, a+.04, k+12, .44, 68)
        N(2, a+1.55, k+19, .40, 70)
        C(6, a+2.54, (k+7, k+12), .52, 70, .034)
        if i < 7:
            c.run(0, a+4.53, (k+12, k+19, k+24, k+19, k+12), .49, .37, 66, 75)
    # The A trill rises through B-flat, B and C before a fermata.
    # Let the low piano decay naturally under the percussion pickup.
    for a, k in ((253, 45), (257, 46), (261, 47), (265, 48), (269, 45)):
        C(2, a+.52, (k+7, k+12), .34, 72, .032)
        N(2, a+2.53, k+19, .41, 68)
    C(6, 273.05, (45, 52, 57, 64), 1.59, 69, .045)
    N(2, 274.54, 52, .31, 64)
    # Three answers, eight beats to a line, each with a different
    # countervoice. The tempo eases into the last statement.
    for i in range(12):
        a = 277+8*i
        k = 45 if i % 4 == 1 else 52 if i % 4 == 2 else 50
        other = (5, 6, 0)[i//4]
        N(other, a+.04, k+7, 1.22, 67)
        c.run(2, a+1.55, (k+12, k+7, k+12, k+19), .48, .39, 64, 73)
        C(other, a+4.54, (k+7, k+12), .62, 66, .042)
        N(other, a+6.53, k+19, .41, 69)
    for a in (373, 389, 468.75, 484.75):
        for j, k in enumerate((50, 48, 47, 46, 53, 48, 53, 50)):
            t = a+2*j
            N(2, t+.54, k, .46, 70)
            N(2, t+1.55, k+7, .38, 68)
            if not j % 2:
                C(6, t+.03, (k+12, k+19), .53, 67, .041)
    for i, k in enumerate((46, 43, 46, 45, 46, 43, 46, 45)):
        a = 402.75+8*i
        C(2, a+.55, (k+7, k+12), .37, 71, .039)
        N(2, a+2.53, k+12, .38, 68)
        N(4 if i < 4 else 6, a+3.05, k+19, .74, 66)
        c.run(0, a+4.55, (k+7, k+12, k+19, k+12), .5, .35, 63, 72)
    # The last four tempo segments end on a fractional beat.
    for j, k in enumerate((49, 47, 46, 45, 44, 43, 43, 50)):
        a = 502.75+4*j
        C(5, a+.06, (k, k+7), 1.86, 64, .035)
        c.run(6, a+.52, (k+12, k+19, k+24, k+19), .49, .40, 66, 75)
    for a in (31, 63, 95, 191, 252, 308, 340, 372, 402, 436, 468, 498, 536):
        c.run(9, a+.04, (38, 45, 45, 38), .23, .12, 62, 81)


ARRANGEMENTS = {
    'Wild-Mega': (MEGA, mega),
    'Suicune': (SUICUNE, suicune),
    'Legendary-Birds': (BIRDS, birds),
    'Eon-Duo': (EON, eon),
}
