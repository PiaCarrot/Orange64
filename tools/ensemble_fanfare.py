"""IslandWalker victory loops and the separate Evolution build."""


TRAINER = {
    0: (13, 'Marimba', 42, 99),
    1: (50, 'Violins', 46, 93),
    2: (25, 'Acoustic guitar', 84, 100),
    3: (35, 'Round bass', 64, 113),
    4: (62, 'Trumpets', 69, 94),
    5: (11, 'Vibes', 51, 91),
    6: (44, 'Pizzicato', 88, 95),
    9: (16, 'Victory kit', 66, 92),
}

LEADER = {
    0: (13, 'Bright mallets', 88, 101),
    1: (50, 'Violins', 47, 99),
    2: (60, 'Low horns', 36, 95),
    3: (35, 'Electric bass', 64, 109),
    4: (62, 'Brass', 75, 93),
    5: (47, 'Timpani', 67, 99),
    6: (44, 'Short strings', 57, 94),
    9: (16, 'Arena kit', 65, 96),
}

WILD = {
    0: (13, 'Marimba', 40, 98),
    1: (74, 'Flute', 65, 87),
    2: (25, 'Island guitar', 82, 104),
    3: (32, 'Finger bass', 64, 118),
    4: (114, 'Steel pans', 59, 102),
    5: (11, 'Vibraphone', 75, 91),
    6: (46, 'Pizzicato', 45, 97),
    9: (8, 'Island percussion', 69, 103),
}

EVOLUTION = {
    0: (0, 'Felt piano', 41, 97),
    1: (49, 'Legato', 54, 99),
    2: (8, 'Harp', 86, 104),
    3: (35, 'Round bass', 65, 111),
    4: (50, 'Strings', 69, 95),
    5: (11, 'Vibraphone', 75, 89),
    6: (46, 'Pizzicato', 36, 97),
    9: (16, 'Soft sticks', 60, 90),
}


def trainer(c):
    """Play the entire trainer march in triplets, including the fills."""
    N, C = c.note, c.chord
    for t, d, ch, k, v in c.original:
        if ch == 4:
            # Hand the second statement to strings. Use the top octave
            # sparingly, above middle brass for the answering figure.
            if 12 <= t < 20:
                ch = 1
            v -= 10 if k >= 84 else 3
            d *= .88 if d > .5 else .92
        elif ch == 3:
            v += 6 if t % 2 == 0 else -1
        elif ch == 2:
            k -= 12
        N(ch, t, k, d, v)
    C(1, 0, (55, 62), 1.79, 72, .035)
    C(2, 2, (57, 62, 66), 1.37, 80, .05)
    N(9, 0, 49, .3, 70)
    c.run(9, 3, (38, 38, 38), 1/3, .12, 57, 78)
    # D–Em–F#m–A. In the second chorus, answer the bowed phrase
    # with a quiet lower trumpet instead of doubling the tune.
    for i, (root, third) in enumerate([(50, 54), (52, 55), (54, 57), (57, 61)]*2
                                       + [(50, 54), (52, 55), (53, 57), (55, 58)]):
        a = 4+2*i
        N(9, a, 36, .16, 84 if i % 2 == 0 else 75)
        N(9, a+1, 37 if i < 4 else 38, .16, 65)
        N(9, a+5/3, 42, .12, 54)
        C(2, a+1/3, (root, third), .26, 72, .032)
        N(2, a+1+2/3, root+7, .26, 67)
        if 4 <= i < 8:
            N(4, a+2/3, root+12, .27, 70)
            N(4, a+1, root+7, .72, 67)
        if i in (3, 7, 11):
            N(9, a+4/3, 45, .17, 72)
    for i, keys in enumerate(((50, 54, 57, 62), (45, 52, 57, 61))):
        a = 28+4*i
        N(9, a, 49 if not i else 36, .23, 76)
        C(1, a+.06, keys[1:3], 2.37, 69, .04)
        c.run(2, a, keys, 1/3, .49, 70, 78)
        c.run(2, a+2, keys[-1:0:-1], 1/3, .42, 72, 61)
        c.run(9, a+3, (45, 38, 38), 1/3, .16, 61, 80)


def leader(c):
    """Carry the opening D-major signal into a lower horn counterline."""
    N, C = c.note, c.chord
    for t, d, ch, k, v in c.original:
        if ch == 4:
            # One continuous octave transposition for the success call.
            # The final response returns to the original high register.
            if t < 40 or 72 <= t < 96:
                k -= 12
            d *= .91
            v -= 11 if k >= 84 else 2
        elif ch == 1 and k >= 83:
            v -= 9
        elif ch == 5:
            ch = 0
        elif ch == 3:
            v += 5 if t % 2 == 0 else -2
        elif ch == 9:
            if k == 39:
                k, v = 42, v-11
            elif k == 38 and t % 1:
                k, v = 37, v-13
            d = min(d, .22)
        N(ch, t, k, d, v)
    for a, key in ((0, 50), (2, 54), (4, 57), (6, 62)):
        N(2, a+.02, key, 1.34, 78)
        N(5, a, 38 if a != 6 else 45, .84, 83)
    c.run(9, 7, (38, 38, 38, 38), .25, .13, 62, 81)
    for i in range(4):
        a = 8+8*i
        for j, lo in enumerate((50, 49, 47, 50 if i % 2 else 45)):
            n = a+2*j
            # G/B and A/C# need different intervals from the root.
            key = (57, 57, 55, 57 if i % 2 else 52)[j]
            N(2, n+.04, lo, .72, 74)
            N(2, n+.78, key, .39, 66)
            if j == 0:
                N(5, n, 38, .74, 77)
            if i > 1:
                N(6, n+.53, key+12, .32, 72)
                N(6, n+1.52, key, .31, 69)
            if j != 3:
                N(9, n+.53, 42, .15, 59)
        if i % 2:
            c.run(9, a+7, (45, 45, 38, 38), .25, .18, 64, 84)
    for i in range(2):
        b = 40+32*i
        for j, keys in enumerate(((50, 54, 57), (45, 54, 57), (52, 56, 59),
                                  (47, 56, 59), (45, 52, 61), (45, 55, 61),
                                  (50, 55 if i else 54, 59), (50, 54, 57) if i else (45, 52, 57))):
            a = b+4*j
            lo, mid, hi = keys
            if j % 2 == 0:
                N(5, a, lo if lo <= 47 else lo-12, .91, 82)
                N(2, a+.02, lo, 1.54, 77)
                N(2, a+2.01, mid, 1.25, 75)
                if j == 0:
                    N(9, a, 49, .24, 77)
            else:
                C(2, a+.03, (lo, hi), .89, 72, .035)
                N(2, a+1.54, mid, .72, 70)
            if i or j in (1, 3, 5, 7):
                c.run(6, a+.52, (hi, mid, hi), 1, .36, 72, 63)
            if j == 7:
                c.run(9, a+3.04, (45, 45, 38, 38), .23, .13, 64, 85)


def wild(c):
    """Answer the island pans in E, then lift into F for the second turn."""
    N, C = c.note, c.chord
    for t, d, ch, k, v in c.original:
        if ch == 4 and 12 <= t < 19:
            ch, k, v = 1, k-12, v-4
        elif ch == 4:
            d *= .89
            v -= 7 if k >= 83 else 2
        elif ch == 3:
            v += 5 if t % 2 == 0 else 0
        elif ch == 5:
            k -= 12
        N(ch, t, k, d, v)
    C(2, 1, (52, 59, 64, 68), 2.21, 78, .055)
    N(3, 1, 40, 1.57, 84)
    N(9, 1, 49, .25, 70)
    c.run(9, 3, (64, 63, 64, 37), .25, .14, 67, 81)
    for i in range(4):
        a, lift = 4+8*i, int(i >= 2)
        for off, keys in ((.52, (52, 59)), (1.76, (59, 64)), (2.76, (57, 62)),
                          (4.52, (57, 61)), (5.75, (61, 64))):
            C(2, a+off, [k+lift for k in keys], .42, 76, .035)
        if i % 2 == 0:
            C(2, a+6.5, (54+lift, 59+lift), .80, 71, .032)
        else:
            C(2, a+7, (47 if i == 3 else 48, 54 if i == 3 else 55), .85, 77, .042)
        N(5, a+3.03, 71+lift, .54, 67)
        N(5, a+5.04, 73+lift, .42, 72)
        for n in range(8):
            if n % 2 == 0:
                N(9, a+n, 36, .15, 79 if n in (0, 4) else 68)
            else:
                N(9, a+n, 37, .13, 73)
            N(9, a+n+.51, 82, .12, 64 if n % 2 else 57)
        for t, key in ((1.76, 63), (3.25, 64), (5.76, 63), (6.75, 64)):
            N(9, a+t, key, .16, 72)
        if i % 2:
            c.run(9, a+7.25, (45, 63, 64), .25, .13, 65, 78)


def evolution(c):
    """Expand the two-note ostinato in stages as the silhouette glows."""
    N, C = c.note, c.chord
    for t, d, ch, k, v in c.original:
        if ch == 6 and t < 1:
            # Pulse one jumps to register 1777 on the C attacks and
            # holds G. Its nominal slide to the high A never completes.
            N(6, t, k, d, v+4)
            if k == 60:
                c.wheel(6, t, 10.64)
                c.wheel(6, t+d, 0)
            continue
        if ch == 9:
            if k == 38 and (t < 18 or t % 1):
                k = 37
            if k == 42 and t >= 34:
                k = 46 if not t % 1 else 42
            v -= 9 if t < 18 else 4
            d = min(.17, d)
        elif ch == 4 and t >= 2:
            # Let the repeated two-note figure grow in colour as well
            # as density. The piano gives way to ringing upper partials,
            # then to bowed strings for the modulation at beat 34.
            if t < 10:
                ch, v = 0, v+2
            elif t < 18:
                ch, v = 5, v-3
            elif t < 34 and t % 2:
                ch, v = 2, v-2
            else:
                v -= 8 if t >= 34 else 13
            d *= .80
        elif ch == 3:
            v += 4
        N(ch, t, k, d, v)
    # All four channels rest together for the second beat.
    C(0, 0, (48, 55), .74, 82, .064)
    N(5, .51, 79, .32, 63)
    for i in range(6):
        a = 2+8*i
        up = 2 if i >= 4 else 0
        base = 60+up
        top = (69, 71)[i % 2]+up
        # Leave the original suspended fourth and minor seventh unresolved.
        # Use the changes of register to mark each eight-beat cycle.
        for j in range(3):
            b = a+2*j
            low, high = base+2, base+7
            N(0, b+.03, base-12, .86, 67+2*i)
            N(0, b+1.04, low-12, .78, 64+2*i)
            if i >= 2:
                N(6, b+.54, high, .32, 69)
                N(6, b+1.54, base, .31, 65)
            if i >= 3 or j == 2:
                c.run(2, b+.29, (base, high, low+12), .48, .58, 62, 73)
            if i >= 4:
                N(5, b+1.01, high+12, .68, 63+3*j)
        N(0, a+6.04, base, .85, 74)
        N(0, a+7.04, base+6, .83, 73)
        c.run(2, a+6, (base, base+7, base+12, top, top+12), .32, .48, 61, 75)
        if i % 2:
            N(5, a+7, top+12 if i == 1 else top, .94, 69)
        if i >= 4:
            N(9, a, 49, .23, 63)


ARRANGEMENTS = {
    'Trainer-Victory': (TRAINER, trainer),
    'Leader-Victory': (LEADER, leader),
    'Wild-Victory': (WILD, wild),
    'Evolution': (EVOLUTION, evolution),
}
