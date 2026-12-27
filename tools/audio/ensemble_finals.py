"""World Tournament closer and paired rivals."""

FINAL = {
    0: (13, 'Marimba', 42, 96),
    1: (50, 'String ensemble', 52, 96),
    2: (28, 'Muted guitar', 81, 98),
    3: (35, 'Arena bass', 64, 111),
    4: (62, 'Brass', 68, 94),
    5: (0, 'Grand piano', 74, 106),
    6: (60, 'Low horns', 39, 99),
    9: (16, 'Tournament drums', 65, 108),
}
DUO = {
    0: (0, 'Piano', 38, 102),
    1: (50, 'Strings', 51, 97),
    2: (27, 'Lead guitar', 78, 111),
    3: (34, 'Picked bass', 64, 107),
    4: (62, 'Brass', 55, 95),
    5: (47, 'Timpani', 57, 96),
    6: (28, 'Muted guitar', 85, 100),
    9: (16, 'Arena kit', 66, 106),
}


def tournament(c):
    from math import log2
    from .ensemble_bends import gestures
    assert (c.loop, c.end) == (52*c.ppq, 232*c.ppq)
    N, C = c.note, c.chord
    bends = gestures(c, 'PWTfinalorange')
    assert len(bends) == 48
    # The tremolo climbs a fourth every four beats. First a muted
    # guitar, then marimba and finally the piano, leaving the brass
    # room to hold a real chord behind the short repeated notes.
    for t, d, ch, k, v in c.original:
        if (t, k) in bends and ch == 3:
            # The legacy channel-three slide sequence is the drum-like
            # bass in front of the tremolo. On each triplet two notes
            # fall towards F1, then the low B-flat holds its pitch.
            span, n, beat, sweep, slide, delay = bends.pop((t, k))
            if slide[1]:
                # Preserve the octave jump folded down in the bass part.
                # Linear motion in the CGB period register, not in cents.
                up = n.pitch-k
                limit = .84 if not t % 1 else .91
                N(3, t, k, span*.94, v+5)
                for j in range(5):
                    a = j*limit/4
                    amount = up-12*log2(1-a*(1-2**(-slide[1]/12)))
                    c.wheel(3, t+j/(60*beat), amount)
                c.wheel(3, t+span*.94, 0)
            else:
                N(3, t, k, span*.81, v)
            continue
        if k > 90:
            ch, v = 5, v-10
        elif t < 16 and ch in (2, 4):
            ch = 2 if t < 4 else 0 if t < 8 else 5
            d *= .77
            v -= 10 if t % .5 else 1
        elif ch == 2:
            if k < 49:
                ch = 3
            elif k < 58 and t >= 120:
                ch = 6
            v -= 4
        elif ch == 3:
            d *= .87
            v += 4 if not t % 2 else -3
        elif ch == 4:
            if k <= 50:
                ch = 3
            elif 64 <= t < 96 or 184 <= t < 200:
                ch = 6 if k < 66 else 1
            elif 136 <= t < 152 or 168 <= t < 184:
                ch = 0
            v -= 7 if k > 78 else 2
            d *= .92
        elif ch == 9:
            if k == 39:
                k = 38
            elif k == 36 and t % .5:
                k, v = 45, v-17
            elif k == 37 and t % 1:
                k = 42
            d = min(d, .16)
        N(ch, t, k, d, v-6 if ch == 1 and k > 81 else v)
    assert not bends
    for i, k in enumerate((54, 59, 64, 69)):
        a = 4*i
        N(6, a+.03, k-12, 1.77, 69+i*2)
        N(4, a+2.06, k, .61, 64+i*3)
        N(4, a+3.04, k, .73, 68+i*3)
        if i:
            N(9, a, 49, .24, 68+i)
    # The C sharp intro riff is repeated at 104. Leave the first
    # statement to strings, then join the low horns and piano on top.
    for start in (16, 104):
        for i in range(4):
            a = start+4*i
            N(6, a+.03, 49, 1.17, 70)
            C(2, a+.54, (56, 61), .34, 72, .039)
            N(2, a+1.77, 56, .23, 67)
            N(2, a+2.54, 61, .33, 73)
            if start == 104:
                c.run(5, a+2.03, (68, 64, 61), .49, .35, 64, 71)
    for a, root in ((32, 56), (36, 56), (40, 45), (44, 47), (48, 45),
                    (52, 47), (56, 45), (60, 47), (64, 49), (68, 49)):
        N(6, a+.06, root, 1.57, 71)
        N(1, a+.11, root+7, 1.09, 62)
        C(5, a+1.54, (root+12, root+19), .44, 69, .04)
        N(2, a+2.53, root+12, .31, 71)
    for i, root in enumerate((50, 50, 49, 49, 50, 50, 52, 54)):
        a = 72+4*i
        c.run(5, a+.51, (root+7, root+12, root+19, root+12), .50, .41, 64, 73)
        if not i % 2:
            N(4, a+.04, root+7, 1.32, 67)
            N(4, a+2.53, root+12, .48, 71)
    # On this melody the bass is traded between the original lower
    # voices. Answer the high piano with a restrained horn flourish,
    # saving the tonic and the larger drum fill for bar sixteen.
    for i, root in enumerate((45, 47, 49, 46, 45, 47, 49, 44)*2):
        a = 120+4*i
        N(1, a+.06, root+7, 1.23, 62)
        if i % 2:
            C(2, a+1.54, (root+12, root+19), .33, 71, .044)
            N(2, a+3.01, root+12, .37, 69)
        else:
            N(6, a+2.04, root+7, .48, 67)
            N(6, a+2.57, root+12, .47, 70)
    for j, k in enumerate((49, 50, 52, 50, 49, 50, 52, 54, 56, 45, 47, 45)):
        a = 184+j*4
        N(6, a+.04, k, .82, 71)
        C(5, a+.54, (k+7, k+12), .44, 70, .03)
        N(2, a+1.71, k+7, .24, 70)
        N(2, a+2.56, k+12, .35, 73)
        if j in (0, 4, 8):
            N(9, a, 49, .22, 74)
    for a in (31, 51, 71, 103, 119, 151, 183, 215, 231):
        c.run(9, a+.04, (38, 45, 45, 38), .23, .13, 62, 80)


def duo(c):
    assert (c.loop, c.end) == (33*c.ppq, 237*c.ppq)
    N, C = c.note, c.chord
    # The E over the twenty-four beat ostinato is very high. Let it
    # decay on piano with a quieter held string octave underneath.
    # Keep Blue's palm-muted riff against Red's timpani responses.
    for t, d, ch, k, v in c.original:
        if t < 1 and ch == 1:
            # The written pitch_slide does not reach E in the CGB
            # performance. Two bright, even notes before the low B.
            ch, v = 2, v+7
        elif ch == 4:
            if t < 33 and k >= 82:
                ch, v = 0, v-5
                if d >= 1:
                    N(1, t+.04, k-12, d*.90, 63)
            elif 33 <= t < 49 or 69 <= t < 101 or 141 <= t < 173 or 197 <= t < 213:
                ch, v = 2, v+2
            elif k >= 82:
                v -= 8
            else:
                v -= 3
            d *= .95
        elif ch == 3:
            v += 4 if t % 2 == 1 else -3
            d *= .89
        elif ch == 5:
            ch, v = 0, v+3
        elif ch == 9:
            if k == 81:
                k, v = 46, v-8
            elif k == 64:
                k, v = 45, v-5
            elif k == 39:
                k = 38 if t % 1 == 0 else 42
            d = min(d, .17)
        N(ch, t, k, d, v-5 if ch == 1 and k > 81 else v)
    for i in range(8):
        a = 1+4*i
        N(5, a, 40, 1.21, 72+i)
        N(2, a+.07, 52, .67, 74)
        N(2, a+2.56, 59, .43, 68)
        if i >= 2:
            N(9, a, 36, .18, 84)
            N(9, a+2.03, 38, .16, 75)
        if i % 2:
            N(5, a+3.52, 47, .36, 68)
    # Odd-numbered downbeats, including the repeat at 33. Brass
    # answers guitar at first and then they trade places.
    for i, root in enumerate((52, 52, 52, 52, 52, 52, 52, 53, 45)):
        a = 33+4*i
        other = 4 if i < 4 else 2
        N(5, a+.02, root-12, .68, 70)
        N(other, a+.55, root+7, .57, 69)
        N(other, a+2.52, root+12, .45, 73)
        C(0, a+3.05, (root+7, root+12), .52, 66, .04)
    for i, k in enumerate((52, 52, 45, 53, 52, 52, 52, 45)*2):
        a = 69+4*i
        C(6, a+.55, (k, k+7), .32, 71, .04)
        N(6, a+1.78, k, .23, 66)
        N(6, a+2.53, k+7, .34, 72)
        N(1, a+.04, k+7, 2.19, 62)
        if i % 2:
            c.run(0, a+2.03, (k+12, k+19, k+12, k+7), .46, .37, 65, 71)
    # Pivot through F sharp and F. Bring out the one-semitone turn
    # by giving each repeated pair a different answering instrument.
    for j, k in enumerate((51, 50, 54, 54, 53, 53, 51, 51, 54, 53, 54, 54, 53, 53, 52, 52)):
        a = 133+4*j
        N(5, a, k-12, .65, 74)
        N(5, a+2.51, k-5, .41, 66)
        C(0, a+.56, (k+7, k+12), .47, 72, .04)
        other = 4 if 2 <= j < 10 else 2
        N(other, a+1.55, k+7, .43, 68)
        N(other, a+3.06, k+12, .61, 71)
    for i in range(10):
        a, k = 197+4*i, 45 if i == 0 else 52
        C(6, a+.54, (k, k+7), .38, 72, .03)
        N(6, a+2.54, k+12, .33, 74)
        if i in (2, 4, 6, 8):
            c.run(0, a+.10, (59, 64, 67, 71, 76, 71), .50, .41, 64, 77)
            N(5, a+3.55, 47, .36, 72)
    for a in (32, 68, 100, 132, 172, 196, 236):
        c.run(9, a+.03, (38, 45, 38, 45), .24, .12, 64, 83)


ARRANGEMENTS = {
    'Tournament-Final': (FINAL, tournament),
    'Blue-and-Red': (DUO, duo),
}
