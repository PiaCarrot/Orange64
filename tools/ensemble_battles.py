"""Orchestration for the Orange Islands encounters and their fanfares."""

# Programs are zero-based. The setup is explicit for each variation. Night
# gives the descending cascade to the bells and guitar, while High keeps the
# source tritone transposition and puts the answering voice on horns.
WILD = {
    0: (13, "Marimba", 38, 100), 1: (50, "Strings", 76, 96),
    2: (25, "Guitar", 86, 93), 3: (35, "Bass", 64, 109),
    4: (114, "Steel pan", 57, 102), 5: (60, "Horns", 47, 93),
    6: (44, "Short strings", 83, 101), 9: (16, "Arena kit", 65, 99),
}
WILD_NIGHT = {
    0: (11, "Vibraphone", 39, 107), 1: (74, "Flute", 65, 94),
    2: (25, "Acoustic guitar", 84, 100), 3: (32, "Fingerstyle", 63, 117),
    4: (50, "Strings", 54, 86), 5: (13, "Marimba", 74, 101),
    6: (46, "Pizzicato", 40, 101), 9: (8, "Island percussion", 67, 106),
}
WILD_HIGH = {
    0: (13, "Marimba", 43, 98), 1: (50, "Strings", 75, 94),
    2: (44, "Short strings", 88, 97), 3: (34, "Picked bass", 64, 113),
    4: (62, "High brass", 65, 93), 5: (60, "Horns", 48, 96),
    6: (47, "Timpani", 82, 95), 9: (16, "Arena kit", 63, 100),
}
TRAINER = {
    0: (13, "Marimba", 36, 103), 1: (50, "Strings", 77, 93),
    2: (60, "Horns", 44, 95), 3: (35, "Electric bass", 64, 108),
    4: (62, "Brass section", 63, 96), 5: (114, "Steel pan", 74, 100),
    6: (25, "Acoustic guitar", 87, 99), 9: (16, "Arena kit", 65, 98),
}
CROSS = {
    0: (13, "Marimba", 38, 98), 1: (50, "String ensemble", 75, 93),
    2: (28, "Muted guitar", 88, 107), 3: (35, "Electric bass", 63, 114),
    4: (27, "Electric guitar", 57, 102), 5: (62, "Brass section", 66, 95),
    6: (44, "Short strings", 48, 95), 9: (16, "Arena kit", 65, 101),
}


def wild(c):
    assert (c.loop, c.end) == (12*c.ppq, 172*c.ppq)
    night = c.parts is WILD_NIGHT
    high = c.parts is WILD_HIGH
    N, C = c.note, c.chord
    for t, d, ch, key, v in c.original:
        if ch == 9:
            # Keep the syncopated kick but don't hit it twice in a row.
            if key == 36 and t % 4 == 2.5:
                key, v = (63, v-12) if night else (42, v-27)
            if key == 39:
                key, v = (64, v+8) if night else (42, v-6)
            if 104 <= t < 120 and key == 38:
                key, v = 37, v-13
            if 7 <= t < 8:
                key = (38, 45, 45, 38)[round(4*(t-7))]
                v += round((t-7)*19)-9
            d = min(d, .19)
        elif ch == 3:
            # The octave alternating bass leaves room for the drums.
            d *= .94 if t % 1 == 0 else .64
            v += (3 if t % 4 == 0 else -5 if t % 1 else 0)
        elif t < 8:
            # Preserve both chromatic lines but let the high-speed octave
            # pedal ricochet between speakers instead of a brass tremolo.
            if ch == 4:
                if night:
                    ch = 2 if key <= 72 else 0
                elif high:
                    ch = 2 if key < 80 else 1
                v -= 9
            if high and ch == 5:
                ch = 0
        elif high and ch == 6:
            ch = 2
            v -= 3
        elif ch == 2 and high and d > 1:
            ch, key, v = 5, key-12, v-8
        elif ch == 1:
            d *= .96
            v += 3 if not high else -1
        elif ch == 4 and high:
            d *= .89 if d < .9 else .96
            v -= 4
        elif ch == 0:
            v -= 3
        N(ch, t, key, d, v)

    # The chromatic descent under the octave pedal ends on a held fifth
    # and a little pickup. High gets a staggered timpani roll, Night a
    # guitar answer rather than eight identical accents.
    wind = 4 if night else 5
    up = 6 if high else 0
    for j in range(8):
        key = 60-j+up
        if j % 2 == 0 or not night:
            N(wind, j+.035, key, .83 if night else .41, 68+2*j)
        if high and j in (0, 3, 6):
            N(6, j, key-24, .60, 81)

    # Opening G minor / A-flat / G minor / C. There is an exact reprise
    # down a whole tone at 136, followed by the first four beats that
    # lead back to the marker. Each of those four starts at beat 168.
    opening = [(55, 58, 62), (56, 60, 63), (55, 58, 62), (53, 57, 60)]
    for i in range(17):
        a = 8+i*4 if i < 8 else 136+(i-8)*4
        transpose = up-(2 if 8 <= i < 16 else 0)
        lo, mid, hi = [k+transpose for k in opening[i % 4]]
        if night:
            C(4, a+.08, (lo, mid), 2.63, 64)
            N(2, a+1.76, hi, .49, 75)
            N(2, a+2.54, mid, .44, 67)
        else:
            N(5, a+.03, lo-12, 1.28, 83)
            N(5, a+1.55, mid-12, .43, 74)
            N(5, a+2.05, hi-12, .82, 76)
            if i % 4 == 3:
                N(5, a+3.42, mid-12, .40, 72)
            if i % 8 >= 4:
                C(1, a+.14, (lo, mid), 2.56, 62)
            if high:
                N(6, a, lo-24, .67, 83)
        if i % 4 in (1, 2):
            c.run(0, a+2.53, (hi+12, mid+12, hi, mid), .337, .26, 66, 59)
        if i in (0, 4, 8, 12):
            N(9, a, 49, .32, 61 if night else 77)

    # D minor to C, G and D. The solo changes hands between the pan
    # and strings. Counterlines anticipate the next bar by an eighth.
    middle = [(53, 57), (52, 55), (55, 59), (53, 57)]*2
    middle += [(57, 60), (53, 57), (55, 59), (55, 62),
               (57, 60), (53, 57), (53, 57), (52, 55)]
    for i, (lo, hi) in enumerate(middle):
        a = 40+i*4
        lo, hi = lo+up, hi+up
        if i % 4 in (0, 1) or night:
            C(wind, a+.06, (lo, hi), 2.81 if night else 1.31, 64 if night else 67)
        else:
            N(wind, a+.03, lo, .92, 74)
            N(wind, a+1.52, hi, .40, 71)
        pluck = 2 if high else 6
        N(pluck, a+.76, hi, .32, 71)
        N(pluck, a+2.78, lo+12, .26, 65)
        if high and i % 2 == 0:
            N(6, a+2, lo-12, .62, 78)
        if i in (2, 6, 10, 14):
            c.run(pluck, a+3, (lo, hi, lo+12), .31, .26, 66, 77)

    # In the long held-note passage, replace the old straight pulse
    # behind it with a broken triad, then bring back the full rhythm.
    for i, keys in enumerate(((55, 59, 62), (55, 59, 62), (55, 62, 71), (55, 60, 64),
                              (57, 62, 65), (57, 60, 67), (57, 62, 69), (57, 64, 69))):
        a = 104+4*i
        lo, mid, hi = [k+up for k in keys]
        lead = 5 if night else 0
        line = (lo, mid, hi, mid, hi, mid) if i % 2 == 0 else (mid, hi, lo+12, hi, mid, lo)
        c.run(lead, a+.53, line, .5, .33, 72+i, 64+i)
        if i % 2 == 0:
            N(wind, a+.10, lo-12, 2.8, 61+i)
        if i >= 4:
            N(9, a+2.56, 45, .27, 59+3*i)
            if high:
                N(6, a, lo-24, .66, 65+2*i)
    for i in range(2, 43):
        a = i*4
        if 104 <= a < 120:
            continue
        steps = (1.53, 3.53) if i % 4 else (.52, 1.52, 3.52)
        for j, t in enumerate(steps):
            N(9, a+t, 82 if night else 46 if i % 4 == 3 and j == 1 else 42,
              .13, 55+5*(j % 2))
    for a in (39, 71, 103, 135, 167):
        c.run(9, a, (63, 64, 63, 64) if night else (38, 45, 45, 38), .25, .12, 61, 84)


def trainer(c):
    # F-major fanfare. The repeat is a beat and a half after the downbeat.
    # Do not quantize it to beat ten or a whole-bar boundary.
    assert (c.loop*2, c.end*2) == (19*c.ppq, 403*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, key, v in c.original:
        if ch == 3:
            v += 5 if t % 4 == 0 else -4 if t % 1 else 1
            d *= .92 if t % 1 == 0 else .68
        elif ch == 4:
            if t < 8 or 168 <= t < 198:
                ch = 5  # Steel pan carries the rapid opening and coda.
            else:
                v -= 5 if key > 78 else 2
                d *= .92 if d < .7 else .97
        elif ch == 9:
            if key == 39:
                key, v = 42, v-6
            elif key == 37 and t % 1:
                key, v = 42, v-2
            elif key == 36 and t % 4 == 2.5:
                key, v = 45, v-21
            d = min(d, .19)
        elif ch == 5:
            v -= 7
        N(ch, t, key, d, v)
    for j, k in enumerate((53, 53, 53, 53, 56, 56, 56, 58)):
        N(2, j+.038, k, .48 if j % 2 else .68, 73+2*j)
        if j in (0, 4):
            N(1, j, k+12, 2.74, 64)
            N(9, j, 49, .36, 73)
    N(2, 8, 48, 1.39, 82)
    N(9, 8, 49, .29, 76)
    # Opening call and its transposed replies. Place guitar downstrokes
    # in the gaps between the horn answers, then use short bowed thirds.
    opening = [(9.5, 48, 55), (12, 46, 53), (16, 53, 60), (20, 56, 63),
               (22, 58, 65), (24, 48, 55), (28, 46, 53), (32, 53, 60),
               (36, 56, 63), (38, 58, 65), (40, 51, 58), (41.5, 50, 53),
               (44, 53, 58), (46, 53, 62), (48, 51, 58), (52, 46, 53),
               (56, 56, 63), (57.5, 55, 58), (60, 58, 63), (62, 55, 63),
               (64, 56, 63), (68, 51, 58), (72, 49, 56)]
    for i, ((a, lo, hi), (b, _, _)) in enumerate(zip(opening, opening[1:])):
        span = b-a
        N(2, a+.04, lo, min(1.13, span*.54), 73+i % 4)
        N(2, b-.46, hi, .36, 71)
        if span >= 2:
            C(6, a+.76, (lo+12, hi+12), .39, 64, .036)
        if span >= 4:
            N(6, a+2.48, hi, .33, 68)
            N(6, a+2.98, lo+12, .32, 62)
            if i % 2:
                C(1, a+2.04, (lo, hi), 1.36, 63)
    # D-flat and E-flat ostinato with alternating accent groups. Ease
    # off the horns for the marimba solo and answer it on the pan.
    for i in range(16):
        a = 72+i*4
        lo, third, hi = (49, 53, 56) if i % 4 < 2 else (51, 55, 58)
        if i < 8:
            C(1, a+.06, (third, hi), 2.81 if i % 2 == 0 else 2.13, 63)
            N(2, a+.54, lo, .58, 72)
            N(2, a+2.53, hi, .39, 66)
        else:
            N(2, a+.04, 49, 1.04, 76)
            N(2, a+1.76, 56, .52, 69)
            if i != 15:
                N(2, a+3.52, 51, .39, 77)
            if i % 2 and i < 15:
                c.run(5, a+.52, (70, 68, 67, 63, 68), .46, .36, 72, 62)
    # Four held chords rise through the bass changes. Return the marimba
    # in a different register and leave headroom for the final brass pickup.
    for i, (k, third) in enumerate([(44, 48), (46, 49), (49, 53), (51, 55)]*2):
        a = 136+i*4
        N(2, a+.01, k, 2.55, 74)
        line = (k+12, third+12, k+19, third+12, k+19, k+24)
        c.run(0, a+.52, line if i < 4 else line[::-1], .5, .39, 65, 72)
        if i % 2:
            C(6, a+3.24, (third+12, k+19), .51, 66, .048)
    for i, (k, third) in enumerate([(49, 53)]*2+[(51, 55)]*2+[(49, 53)]*2+[(44, 48)]*2):
        a = 168+i*4
        C(6, a+.77, (third+12, k+19), .41, 72, .045)
        if i < 7:
            N(2, a+.01, k, 1.33, 73)
            N(2, a+2.06, k+7, 1.34, 66)
        if i in (1, 3, 5):
            c.run(4, a+2.33, (k+19, k+24, third+24), .48, .36, 62, 71)
    for a, k in [(198, 46), (200, 48)]:
        N(2, a+.02, k, 1.40, 82)
    for a in range(8, 200, 4):
        if a % 8:
            N(9, a+1.48, 42, .13, 62)
        N(9, a+3.53, 46 if a % 16 == 12 else 42, .13, 64)
    for a in (23, 39, 55, 71, 103, 135, 167, 199):
        c.run(9, a+.03, (38, 45, 45, 38), .239, .14, 64, 84)


def cross(c):
    assert (c.loop, c.end) == (40*c.ppq, 232*c.ppq)
    N, C = c.note, c.chord
    # Let the two melodic voices trade leads instead of keeping the
    # electric guitar doubled by a continuous wall of brass.
    for t, d, ch, key, v in c.original:
        if ch == 4:
            if t < 8:
                ch = 4 if t % 1 == 0 else 2
                v -= 3
            elif 72 <= t < 104 or 136 <= t < 168 or t >= 216:
                ch, v = 5, v-4
            else:
                v -= 6 if key > 77 else 1
                d *= .86 if d < .6 else .96
        elif ch == 5:
            ch = 0
        elif ch == 3:
            d *= .91 if t % 1 == 0 else .71
            v += 6 if t % 4 == 0 else -4 if t % 1 else 0
        elif ch == 9:
            if key == 39:
                key, v = 42, v-7
            elif key == 37 and t % .5:
                key = 42
            elif key == 36 and t % 4 == 2.5:
                key, v = 45, v-20
            if key == 49 and t % 8:
                key, v = 46, v-11
            d = min(d, .18)
        N(ch, t, key, d, v)
    # The opening pedal on G moves chromatically against a falling line.
    for j in (0, 2, 4, 6):
        N(5, j+.03, 55, .49, 76)
    for i in range(4):
        a = 8+8*i
        for off, key in ((.04, 55), (1.52, 53), (2.04, 55), (3.52, 56),
                         (4.04, 55), (5.52, 53), (6.04, 55)):
            N(2, a+off, key, .32, 73 if off % 1 < .5 else 67)
        if i in (1, 3):
            N(5, a+.06, 62, .72, 66)
            N(5, a+4.06, 58, .69, 71)
        if i == 3:
            c.run(2, a+6.04, (55, 57, 58, 60), .48, .33, 64, 79)
    # The first two answers are a semitone apart. On bars nine through
    # sixteen the brass takes the foreground and guitar plays offbeats.
    for i, lo in enumerate([55, 56, 55, 53, 55, 56, 55, 58,
                            55, 56, 55, 53, 55, 56, 58, 53]):
        a = 40+4*i
        backing = 5 if i < 8 else 4
        N(backing, a+.02, lo, .62, 73)
        N(backing, a+2.04, lo+7, .82 if i % 2 == 0 else .48, 66)
        N(2, a+.79, lo+7, .26, 73)
        N(2, a+1.54, lo, .30, 77)
        N(2, a+2.79, lo+7, .29, 69)
        if i % 4 == 2:
            c.run(0, a+3.04, (lo+12, lo+7, lo), .31, .21, 69, 58)
        if i % 2:
            N(9, a+3.58, 46, .17, 61)
    # Half-time C minor bridge. Leave the low bass alone until the
    # faster answers enter, then return the guitar in a higher octave.
    for i in range(4):
        a = 104+16*i
        for start, end, root, third in ((0, 2, 48, 51), (2, 4, 46, 50), (4, 8, 43, 46),
                                        (8, 12, 44, 48), (12, 16, 46, 50)):
            t = a+start
            span = end-start
            if i % 2 == 0:
                C(6, t+.10, (third+12, root+19), .54, 68, .038)
            N(2, t+.76, root+12, .32, 77)
            N(2, t+1.54, root+19, .24, 65)
            if span > 2:
                N(2, t+2.76, third+12, .29, 77)
                N(5 if i < 2 else 4, t+3.03, root+19, .63, 68)
        if i in (1, 3):
            c.run(9, a+15.04, (45, 45, 38, 38), .23, .13, 63, 79)
    # The short solo peaks over the rising bass at 200. Save the crash
    # until it resolves. Every pickup finishes before the actual repeat.
    roots = [44, 46, 50, 46, 48, 44, 46, 50] + [48, 50, 51, 53]*2
    for i, low in enumerate(roots):
        a = 168+4*i
        other = 5 if i < 12 else 4
        if i < 8:
            C(2, a+.53, (low+12, low+19), .34, 73, .032)
            N(2, a+2.54, low+12, .30, 66)
            N(other, a+3, low+19, .71, 66)
        else:
            for j in range(3):
                N(2, a+j+.52, low+12 if j % 2 else low+19, .28, 70+4*(j % 2))
            N(other, a+.06, low+12, 1.23, 68)
            N(other, a+2.53, low+19, .45, 71)
            if i in (8, 12):
                N(9, a, 49, .24, 75)
    for a in (39, 71, 103, 167, 199, 231):
        c.run(9, a+.04, (38, 45, 45, 38), .23, .12, 65, 84)


ARRANGEMENTS = {
    'Wild-Battle': (WILD, wild),
    'Wild-Battle-Night': (WILD_NIGHT, wild),
    'Wild-Battle-High': (WILD_HIGH, wild),
    'Orange-Trainer': (TRAINER, trainer),
    'Cross': (CROSS, cross),
}
