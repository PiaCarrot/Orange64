"""Chamber arrangements for Ivy, Mom, the tour and Prima's two cues."""
INTRO = {
    0: (13, "Marimba", 40, 99), 1: (74, "Flute", 65, 90),
    2: (25, "Acoustic guitar", 82, 101), 3: (35, "Bass", 64, 106),
    4: (114, "Steel pan", 57, 101), 5: (8, "Harp", 75, 101),
    6: (49, "Strings", 45, 87), 9: (8, "Island percussion", 69, 100),
}
MOM = {
    0: (0, "Piano", 55, 104), 1: (11, "Vibraphone", 71, 97),
    2: (25, "Guitar", 84, 89), 3: (32, "Fingerstyle", 64, 117),
    5: (8, "Harp", 46, 103), 6: (46, "Plucked strings", 42, 94),
    9: (8, "Hand percussion", 65, 98),
}
LAB = {
    0: (0, "Piano", 50, 100), 1: (74, "Flute", 67, 92),
    2: (25, "Guitar", 79, 102), 3: (32, "Bass", 64, 112),
    4: (114, "Steel pan", 60, 100), 5: (8, "Harp", 38, 104),
    6: (49, "Strings", 49, 88), 9: (8, "Shaker", 72, 96),
}
TOUR = {
    0: (13, "Marimba", 37, 99), 1: (74, "Flute", 64, 87),
    2: (25, "Guitar", 82, 104), 3: (35, "Bass", 64, 105),
    4: (114, "Steel pan", 55, 101), 5: (11, "Vibraphone", 76, 98),
    6: (46, "Plucked strings", 46, 98), 9: (8, "Hand percussion", 70, 102),
}
PRIMA = {
    0: (11, "Vibraphone", 40, 99), 1: (74, "Flute", 64, 91),
    2: (8, "Harp", 84, 103), 3: (35, "Bass", 64, 107),
    4: (50, "String ensemble", 60, 95), 5: (0, "Piano", 73, 100),
    6: (46, "Plucked strings", 43, 102), 9: (8, "Island percussion", 71, 99),
}
AFTER = {
    0: (13, "Marimba", 37, 99), 1: (74, "Flute", 67, 92),
    2: (25, "Acoustic guitar", 83, 98), 3: (32, "Fingerstyle", 63, 114),
    4: (114, "Steel pan", 58, 104), 5: (11, "Vibraphone", 76, 100),
    6: (46, "Plucked strings", 44, 102), 9: (8, "Hand percussion", 70, 99),
}


def intro(c):
    assert (c.loop, c.end) == (4*c.ppq, 60*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, key, v in c.original:
        if ch == 9:
            key = 82 if key == 37 else 78 if key == 39 else 64
            d = min(d, .16)
            v += 6
        elif ch == 6:
            # The second guitar figure is plucked in a higher register,
            # leaving the bowed part free below the flute.
            ch, v = 5, v+2
        elif ch == 1:
            v -= 2
            d *= .958
        elif ch == 5:
            v += 4
        N(ch, t, key, d, v)
    # The last four beats reprise the opening exactly. A high answer on
    # harp and pan reverses the contour with each new statement.
    for i, a in enumerate((0, 4, 8, 12, 56)):
        C(6, a+.06, (56, 59), 2.62, 67 if i in (2, 3) else 61)
        C(5, a+.55, (64, 71), .72, 72, .062)
        if i % 2 == 0:
            N(3, a+2.05, 35, .57, 66)
            N(0, a+2.54, 66, .36, 65)
            N(0, a+3.04, 69, .31, 61)
        else:
            c.run(5, a+2.07, (76, 71, 68, 64), .44, .57, 65, 73)
        if i in (1, 3):
            N(9, a+2.54, 63, .18, 60)
    # The source drops its low voice for two bars as the harp ripples
    # down by thirds. Bring it back very lightly on the changing roots.
    for i, (root, lo, hi) in enumerate(((45, 57, 61), (44, 56, 59), (42, 54, 57), (40, 52, 56))):
        a = 16+2*i
        N(3, a+.02, root, 1.17, 69)
        C(6, a+.11, (lo, hi), 1.58, 60+i*2)
    for a, lo, hi in ((24, 54, 57), (28, 56, 59), (32, 54, 62), (36, 56, 59),
                      (40, 54, 62), (44, 56, 59), (48, 54, 62), (52, 54, 63)):
        C(6, a+.05, (lo, hi), 3.22, 62 if a < 40 else 67)
        if a % 8 == 0:
            N(9, a+.1, 36, .26, 63)
            N(9, a+2.5, 63, .20, 60)
        if a in (32, 40, 48):
            N(0, a+.53, hi+12, .52, 67)
            N(0, a+1.54, hi+4, .42, 57)
            N(0, a+3.03, lo+12, .54, 63)
        elif a != 52:
            C(2, a+.78, (lo, hi), .36, 66, .05)
            C(2, a+2.55, (hi, lo+12), .61, 62, .03)
    c.run(5, 54.05, (59, 63, 66, 69, 71, 75), .32, .48, 58, 75)


def mom(c):
    # A single eight-beat loop. The piano completes the A6 pickup;
    # answer it once, leaving room around the chromatic turn at beat 9.
    assert (c.loop, c.end) == (2*c.ppq, 10*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, key, v in c.original:
        if ch == 9:
            key = {36: 36, 38: 78, 37: 82, 64: 64}[key]
            d, v = min(.19, d), v-4
        elif ch == 5:
            v -= 8
        elif ch == 1 and key < 55:
            ch = 0
        N(ch, t, key, d, v)
    C(2, .54, (56, 64), .71, 60, .05)
    C(0, 2.05, (57, 64, 69), .36, 70, .035)
    C(2, 2.79, (57, 64), .44, 68, .046)
    N(6, 3.56, 57, .33, 68)
    C(2, 4.03, (54, 57), .62, 72, .05)
    N(5, 4.55, 73, .40, 63)
    c.run(6, 5.54, (57, 61, 64), .47, .33, 64, 75)
    C(2, 6.76, (57, 64), .38, 65, .032)
    C(0, 7.12, (57, 61), .58, 60, .048)
    N(5, 8.02, 71, .42, 60)
    N(5, 8.57, 69, .33, 63)
    N(6, 9.53, 52, .32, 64)


def lab(c):
    # In the lab the little 1.5-beat rocking figures are important.
    # The second half of this 21-beat loop is its own 12-beat intro.
    assert (c.loop, c.end) == (12*c.ppq, 33*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, key, v in c.original:
        if ch == 9:
            key, d = 82, min(.12, d)
        elif ch == 6:
            ch, v = 0, v-4
        elif ch == 2:
            v -= 5 if d < .3 else 2
        N(ch, t, key, d, v)
    for start in (0, 21):
        for j, (lo, hi) in enumerate(((55, 63), (56, 60), (55, 63), (53, 62),
                                       (55, 63), (56, 60), (55, 63), (55, 58))):
            a = start+1.5*j
            if j % 2 == 0:
                C(6, a+.04, (lo, hi), 1.93, 57)
            N(5, a+.08, lo+12, .48, 69)
            N(5, a+.81, hi+12, .46, 61 if j % 2 else 64)
            if j in (1, 3, 6):
                N(9, a+.76, 64, .15, 49)
        c.run(0, start+10.48, (63, 65, 67, 70), .358, .40, 53, 68)
    for a, root, upper in ((12, 55, 62), (13.5, 55, 58), (15, 55, 60),
                           (16.5, 53, 62), (18, 53, 60), (19.5, 57, 63)):
        C(0, a+.11, (root, upper), .83, 65, .046)
        if a != 19.5:
            N(5, a+.79, upper+7, .46, 65)
        if a in (12, 18):
            C(6, a+.06, (root, upper), 1.34 if a == 18 else 2.65, 61)
    c.run(5, 20.03, (65, 69, 72, 75), .234, .38, 58, 70)


def tour(c):
    assert (c.loop, c.end) == (8*c.ppq, 56*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, key, v in c.original:
        if ch == 9:
            d = min(.18, d)
            if key == 37:
                key, v = 76, v-8
            if key == 38 and t < 24:
                key = 78
        elif ch == 1 and key > 83:
            ch, v = 5, v-7
        elif ch == 3:
            v -= 4 if t % 1 else 1
        N(ch, t, key, d, v)
    # Wingull's takeoff. A rising pluck at the beginning and a soft
    # response to the two octave dives before the invitation to walk.
    c.run(2, .04, (52, 56, 59, 64, 68, 71), .325, .39, 63, 75)
    C(6, 2.50, (56, 64), .49, 69, .027)
    C(2, 4.07, (52, 59), .76, 72, .031)
    c.run(6, 5.04, (59, 64, 68, 71), .42, .29, 62, 71)
    for i in range(6):
        a = 8+8*i
        # The short home motif returns in three different registers.
        # Use a fingerstyle stride that skips the last two beats of the
        # rising bridge instead of continuing the tonic underneath it.
        for j, (low, high) in enumerate(((57, 61), (54, 62), (57, 61), (56, 59))):
            if i in (3, 5) and j >= 2:
                continue
            t = a+j*2
            N(2, t+.05, low, .42, 72)
            C(2, t+.76, (high, low+12), .38, 69, .036)
            if i < 4:
                N(2, t+1.51, high, .27, 62)
            N(9, t+.54, 82, .12, 59)
            N(9, t+1.54, 82, .11, 52)
        if i in (0, 2, 4):
            c.run(5, a+3.05, (74, 73, 69), .45, .36, 65, 56)
        if i in (0, 1):
            c.run(6, a+4.47, (57, 61, 64, 61), .47, .27, 62, 74)
        if i in (3, 5):
            c.run(2, a+4.05, (56, 59, 61, 64, 69), .61, .40, 61, 78)
            c.run(9, a+7, (63, 64, 63, 64), .25, .13, 56, 75)


def prima(c):
    # The tutorial entrance has a four-beat lead-in. Its answer rejoins
    # the same phrase after two. Follow each cue's own MIDI and lead-in.
    after = c.parts is AFTER
    start = 2 if after else 4
    assert (c.loop, c.end) == (start*c.ppq, (start+80)*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, key, v in c.original:
        if ch == 9:
            if key == 39:
                key, v = (63, v-3) if after else (78, v-7)
            elif key == 37:
                key = 82
            elif after and key == 38:
                key = 37
            d = min(d, .14)
        elif ch == 4:
            v -= (5 if key > 78 else 1) if after else 6
            d *= .89 if d < .6 else .96
        elif ch == 3:
            d *= .88
            v -= 3 if t % 1 else 0
        N(ch, t, key, d, v)
    if after:
        # Match the two lone drum attacks before the short pickup.
        # No guitar in the half-beat of silence preceding the first one.
        c.run(2, 1.06, (62, 66), .47, .41, 65, 72)
    else:
        C(5, .04, (54, 61), 1.02, 66, .06)
        c.run(2, 2.06, (57, 61, 64, 66, 70, 73), .312, .43, 63, 73)
    # B minor descends over A and G-sharp to G. On the second statement
    # reverse the hands and catch the new E in the bass at the top.
    pattern = [(54, 62), (54, 61), (52, 59), (55, 62),
               (54, 62), (52, 59), (52, 59), (55, 62)]
    for i, (lo, hi) in enumerate(pattern*2):
        a = start+4*i
        if i < 8:
            C(2, a+.04, (lo, hi), .81, 73 if after else 69, .049)
            N(2, a+1.54, hi+12, .41, 63)
            N(2, a+2.24, lo+12, .45, 68)
            if i % 2:
                N(5, a+3.04, hi+7, .42, 64)
        else:
            C(5, a+.08, (lo, hi), .92, 66, .048)
            c.run(6, a+1.56, (hi, lo+12, hi+12), .49, .33, 68, 59)
            if i % 2:
                N(9, a+3.5, 64, .19, 70)
        if i in (3, 7, 11, 15):
            C(5, a+2.08, (54, 61) if i >= 8 else (57, 61), .69, 67, .045)
        if after and i % 2 == 0:
            N(9, a+3.29, 76, .16, 60)
    for j, (lo, hi) in enumerate(((55, 62), (57, 61), (55, 62), (52, 59))):
        a = start+64+4*j
        C(2, a+.02, (lo, hi), .81, 71, .045)
        if j < 3:
            c.run(5, a+1.56, (hi+12, lo+12, hi+7), .55, .42, 62, 72)
        else:
            c.run(2, a+2.05, (54, 58, 61, 64), .47, .35, 63, 76)


ARRANGEMENTS = {
    'Ivy-Intro': (INTRO, intro),
    'Mom': (MOM, mom),
    'Ivy-Lab': (LAB, lab),
    'Ivy-Tour': (TOUR, tour),
    'Prima-Theme': (PRIMA, prima),
    'Prima-After': (AFTER, prima),
}
