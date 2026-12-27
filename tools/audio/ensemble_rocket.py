"""A shared falling line, three different Rocket bands.

The common opening is written at twice the note value in the first two
charts. The Team repeat starts half a beat after the bass downbeat.
"""
TEAM = {
    0: (13, 'Wooden mallets', 40, 94),
    1: (50, 'Strings', 55, 94),
    2: (28, 'Muted guitar', 83, 101),
    3: (34, 'Picked bass', 64, 104),
    4: (27, 'Electric guitar', 66, 111),
    5: (60, 'Low horns', 44, 98),
    6: (44, 'Short strings', 78, 95),
    9: (16, 'Arena drums', 67, 101),
}
# The two upper pulse parts have independent guitar and brass bends.
# Upper strings and the piano stay clear of the main low guitar attacks.
ADMINS = {
    0: (29, 'Power chords', 42, 103),
    1: (50, 'Bowed strings', 48, 91),
    2: (27, 'Electric lead', 72, 112),
    3: (35, 'Arena bass', 64, 110),
    4: (62, 'Brass', 55, 92),
    5: (28, 'Muted guitar', 86, 99),
    6: (0, 'Piano', 49, 94),
    9: (16, 'Arena kit', 64, 104),
}
BOSS = {
    0: (29, 'Power chords', 44, 108),
    1: (50, 'Violins', 47, 95),
    2: (27, 'Electric lead', 74, 112),
    3: (35, 'Arena bass', 64, 111),
    4: (62, 'Brass', 56, 96),
    5: (28, 'Muted guitar', 83, 104),
    6: (0, 'Concert piano', 58, 98),
    9: (16, 'Arena kit', 67, 103),
}


def team(c):
    assert (c.loop*2, c.end*2) == (145*c.ppq, 497*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, k, v in c.original:
        if ch == 3:
            d *= .88 if t % 1 else .73
            v += 4 if not t % 2 else -3
        elif ch == 1:
            if 104 <= t < 136 and d < .5:
                ch = 6
            elif 168 <= t < 200 and k < 69:
                ch = 5
            v -= 5 if k > 75 else 0
        elif ch == 4:
            if 40 <= t < 56 or 136 <= t < 168 or t >= 216:
                ch = 1 if k > 68 else 5
            v -= 5 if k >= 78 else 0
            d *= .84 if d < .55 else .96
        elif ch == 5:
            ch = 6 if k > 68 else 5
        elif ch == 9:
            if k == 39:
                k, v = 42, v-10
            elif k == 81:
                k, v = 46, v-6
            elif k == 37 and t % 1:
                k = 42
            d = min(d, .16)
        N(ch, t, k, d, v)
    for i, k in enumerate((57, 56, 55, 54, 53, 52)):
        N(2, i+.52, k, .30, 66+i*2)
    # A repeated knock on the muted guitar gets an answer from
    # the horns. Keep the accent a sixteenth ahead the second time.
    for i in range(4):
        a = 8+8*i
        N(9, a, 36, .17, 85)
        N(9, a+4, 36, .17, 83)
        for j, k in enumerate((57, 64, 57, 62, 57, 64, 57, 55)):
            N(2, a+j+(.52 if i % 2 == 0 else .27), k, .25, 73-j % 3*4)
        N(5, a+.04, 45, 1.16, 74)
        N(5, a+3.53, 52, .63, 69)
        if i % 2:
            c.run(0, a+5.53, (69, 64, 60, 57), .50, .32, 66, 74)
    # The same call closes the loop. The first attack after the seam
    # is the answering upbeat in the original cue.
    for start in (40, 216):
        for i in range(4):
            a, root = start+8*i, 46 if i % 2 else 45
            N(5, a+.02, root, .75, 74)
            N(5, a+2.51, root+7, .51, 70)
            N(9, a+.03, 36, .18, 85)
            for j in (0, 2, 4, 6):
                C(2, a+.52+j, (root+12, root+19), .31, 67+j, .03)
            C(6, a+5.05, (root, root+7), .47, 73, .03)
    # Loop verse. Start the keyboard figure below the guitar and
    # extend it to meet the higher half of the same phrase at 104.
    for j, root in enumerate((45, 46, 45, 45)):
        a = 72.5+8*j
        C(5, a+.03, (root, root+7), 1.72, 67, .045)
        N(2, a+1.54, root+12, .31, 70)
        N(2, a+3.03, root+19, .27, 74)
        c.run(0, a+4.02, (root+12, root+19, root+24, root+19, root+12),
              .50, .36, 65, 72)
        N(9, a+6.55, 46, .16, 61)
    for i in range(8):
        a = 104+4*i
        N(5, a+.04, 50 if i < 6 else 45, 1.16, 70)
        N(2, a+.52, 57, .35, 75)
        N(2, a+1.78, 62, .23, 67)
        N(2, a+2.53, 64, .33, 71)
        if i in (0, 2, 4):
            N(9, a, 36, .18, 84)
    for i, root in enumerate((46, 45, 46, 45, 45, 45, 46, 46, 45, 45)):
        a = 136+i*8
        N(4, a+.08, root+12, 1.07, 70)
        N(4, a+1.54, root+19, .61, 67)
        N(4, a+2.51, root+12, .43, 72)
        if i in (5, 7):
            c.run(6, a+4.06, (root, root+7, root+12, root+19), .5, .38, 67, 78)
        else:
            C(2, a+4.52, (root+12, root+19), .37, 72, .03)
            C(2, a+6.55, (root+12, root+19), .36, 70, .03)
        N(9, a+.04, 36, .17, 86)
    for a in (7, 39, 71, 103, 135, 167, 199, 215, 247):
        c.run(9, a+.04, (45, 38, 38, 45), .23, .13, 59, 78)


def kit(c,t,d,k,v,fast):
    if k==39:
        k,v=(38,v+7) if not t%1 else (42,v-12)
    elif k==81:
        k=46
    elif k==37:
        k,v=42,v-7
    elif k==36 and t%(.25 if fast else .5):
        k,v=45,v-13
    elif k==36:
        v+=4 if not t%1 else -3
    c.note(9,t,k,min(d*.84,.10 if fast else .16),v)


def admins(c):
    from .ensemble_bends import phrases, play
    assert (c.loop, c.end) == (40*c.ppq, 216*c.ppq)
    N = c.note
    for src,t,d,k,v,n,beat,sweep,slide,delay in phrases('rocket_admin_battle', c.assembly):
        if src==4:
            kit(c,t,d,k,v-(15 if 87<=t<88 else 0),False)
            continue
        pickup=0
        gate=.92
        if src==3:
            ch=6 if k>58 else 3
            v+=4 if not t%2 else -4
            gate=.90 if slide else .77
            if 87<=t<88:v-=7
        else:
            env=n.env>>4
            v=82+(env-9)*4+(5 if not t%4 else 2 if not t%1 else 0)
            if src==1:
                ch=2
                if t<8:
                    v-=7
                    gate=.90
                elif 8<=t<24:
                    ch=0 if k<64 else 2
                    gate=.89 if d>=1 else .67
                elif 32<=t<40:
                    ch=5 if n.duty==0 else 2
                    v+=5 if not t%.5 else -2
                    gate=.55
                elif 72<=t<104:
                    # Moving guitar. The held high Bb and the three-register
                    # scrape pass directly to the lead break, with an A dive
                    # at its tail. Keep all three pick attacks on one string.
                    v+=6 if 85.5<=t<88 or t==103 else 1
                    if k>90: v-=9
                    if 87<=t<88 and sweep:
                        # A muted string an octave above the same wheel
                        # sharpens the pick; pull the drums back for 320 ms.
                        v={87:107,87.375:110,87.875:116}[t]
                        play(c,5,t,k+12,d*.54,91 if t==87 else 94,n,beat,sweep,None,0)
                    elif sweep: v=106
                    if not sweep and k<53: ch=5
                    if t in (76.75,79,84.75,88,92,100): pickup=-1.4
                    gate=.98 if sweep or d>=.5 else .78
                elif k<55 and not slide:
                    ch=0 if d>=.4 else 5
                    gate=.70
                elif 136<=t<152 and not slide:
                    ch=6 if k>62 else 2
                elif t in (40,56,120,152,168):
                    pickup=-1.3
            else:
                ch=4
                if k>88 or 136<=t<152 and not slide:
                    ch=1
                if d<.30 and k<=62 and not slide:
                    ch=5
                if t<8: v-=7
                if 72<=t<104: v-=8
                gate=.88 if d<.5 else .965
        play(c,ch,t,k,d*gate,v,n,beat,sweep,slide,delay,
             vibrato=ch in (2,4) and d>=.6,pickup=pickup)
    # Answer the clipped opening stabs with palm mutes. Keep the opening
    # rests exposed. A clipped Bb mirrors the A figure four bars later.
    for j in range(3):
        a=8+4*j
        for at,key,vel in ((a,45,81),(a+1.5,45,82),(a+2.5,43,78)):
            N(0,at+.025,key,.24,vel)
        N(5,a+3.48,50,.24,76)
    for a in (24,28,32,36):
        N(0,a+.02,45,.34,78)
        N(0,a+1.52,45,.26,75)
    for i,a in enumerate((40,48,56,64,72,80,88,96,104,112,120,128)):
        root=46 if i in (1,3,5,9) else 45
        for j in (0,4):
            N(0,a+j+.025,root,.88 if a<72 else .62,85 if not j else 79)
            if a+j not in (84,100):
                N(5,a+j+1.55,root+7,.25,70)
                N(0,a+j+2.50,root,.33,75)
        if a not in (80,96):
            N(9,a+3.5,46,.19,61)
        if a in (40,56,88,104):
            N(9,a,49,.27,67)
        if a in (40,48,56,64):
            N(1,a+.09,root+7,1.69,65)
            N(6,a+5.04,root+19,.48,70)
            N(6,a+5.55,root+12,.32,67)
    for a in (7,39,71,135,151,183,199):
        c.run(9,a+.04,(38,45,45,38),.23,.12,61,85)
    for a in range(136,216,8):
        root=46 if a in (136,168,184,192,208) else 45
        N(0,a+.025,root,.70,84)
        N(5,a+2.52,root+12,.35,76)
        N(0,a+4.02,root,.43,81)
        if a<200:
            N(1,a+4.04,root+7,1.15,62)
            N(5,a+5.55,root+7,.23,71)
        else:
            N(0,a+5.52,root,.41,84)


def boss(c):
    from .ensemble_bends import phrases, play
    assert (c.loop, c.end) == (6*c.ppq, 126*c.ppq)
    N = c.note
    for src,t,d,k,v,n,beat,sweep,slide,delay in phrases('rocketboss', c.assembly):
        if src==4:
            kit(c,t,d,k,v,True)
            continue
        pickup=0
        gate=.93
        if src==3:
            ch=6 if k>58 else 3
            v+=5 if t%.5==.25 else -2
            gate=.84 if d<.25 else .71
        else:
            env=n.env>>4
            v=81+(env-9)*4+(5 if not t%2 else 1 if not t%.5 else -1)
            if src==1:
                ch=2
                if 86<=t<102:
                    # The eight-bar low guitar break has written gaps between
                    # open strokes, short stops and deliberately quieter taps.
                    # Give each D-C#-C-Bb descent a single low chord voice.
                    ch=0 if env>=10 else 5
                    v=(94 if d>=.25 else 87) if env>=10 else 69
                    gate=.87 if d>=.25 else .72
                    # The second guitar doubles the open strokes an
                    # octave above the root. Its pick lands 4 ms late.
                    if env>=10:
                        N(2,t+.007,k+12,d*.71,91 if d>=.25 else 82)
                    elif d==.0625:
                        gate=.66
                        N(2,t+.005,k+12,d*.58,63)
                elif 54<=t<70 and not (sweep or slide):
                    ch=6 if env>=8 else 5
                    v-=4
                    gate=.87
                elif (sweep or slide):
                    gate=.98
                    v+=3
                elif k<50 and d<.25:
                    ch=5
                    gate=.61
                elif t in (6,22,38,46,76,102,118):
                    pickup=-1.35
                if t<4:v-=7
            else:
                ch=1 if 22<=t<38 or 54<=t<70 or 94<=t<102 else 4
                if t<4:v-=7
                if 86<=t<102: v-=5
                gate=.78 if d<.2 else .91
        play(c,ch,t,k,d*gate,v,n,beat,sweep,slide,delay,
             vibrato=ch in (2,4) and d>=.35,pickup=pickup)
    # The descending opening stops before the dotted riff. Add weight on
    # the first attack after each rest without covering the pickup.
    for a in (6,10,14,18,102,106,110,114,118,122):
        N(0,a+.025,50,.35,83)
        N(0,a+1.525,45,.26,76)
        N(5,a+2.77,57,.16,72)
        N(5,a+3.29,62,.13,70)
        if a in (6,14,102,118):N(9,a,49,.19,64)
    for i,root in enumerate((45,46,45,46,45,46,45,45)):
        a=22+4*i
        N(0,a+.02,root,.48,83)
        N(5,a+.79,root+12,.16,69)
        N(5,a+1.54,root+19,.17,72)
        N(0,a+2.03,root,.34,76)
    for i,k in enumerate((50,47,44,42)*2):
        a=54+2*i
        N(1,a+.02,k,1.29,60)
        N(5,a+1.30,k+12,.17,64)
    for i in range(8):
        a=70+i*.75
        N(9,a+.17,38,.09,59+i*4)
    for a,k in ((76,50),(78,53),(80,50),(82,52),(84,45)):
        N(0,a+.015,k,.42,80)
        N(5,a+.78,k+12,.20,69)
        N(5,a+1.53,k+7,.19,74)
    for a in (86,90,94,98):
        N(9,a+.01,49,.20,68)


ARRANGEMENTS = {
    'Team-Rocket': (TEAM, team),
    'Rocket-Admins': (ADMINS, admins),
    'Rocket-Boss': (BOSS, boss),
}
