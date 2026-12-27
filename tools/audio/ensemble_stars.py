"""IslandWalker's three-part weather score, Music_FallingStars."""
from math import pi, sin

from .ensemble_bends import phrases


# No noise channel or added drum track. The pulses sometimes share a
# pitch, separate by an octave, or miss one another by one sixteenth.
STARS = {
    0: (11, 'Vibraphone', 38, 97),
    1: (50, 'Bowed strings', 69, 70),
    2: (8, 'Harp', 85, 101),
    3: (49, 'Low strings', 57, 108),
    4: (10, 'Music box', 90, 96),
    5: (0, 'Felt piano', 56, 101),
    6: (74, 'Flute', 69, 72),
}


def falling_stars(c):
    from island_music import REFRESH
    # There is no composed intro. Beat seven is the first safe splice
    # after the initial long wave note. Reprise those seven beats verbatim.
    assert (c.loop, c.end) == (7*c.ppq, 143*c.ppq)
    score = list(phrases('fallingstars', c.assembly))
    assert len(score) == len(c.original) == 453
    assert {row[0] for row in score} == {1, 2, 3}
    assert sorted((t,k) for _,t,_,k,*_ in score) == sorted((t,k) for t,_,_,k,_ in c.original)
    assert all(n.pitch == k and not sweep and not slide and beat == .951195
               for _,_,_,k,_,n,beat,sweep,slide,_ in score)

    # Keep the spaces between the little calls, especially the high
    # unanswered G-sharp at 30 and the low B pedal just before the return.
    intervals = []
    for a, b in sorted((t,t+d) for _,t,d,*_ in score if t<136):
        if intervals and a <= intervals[-1][1]:
            intervals[-1][1] = max(intervals[-1][1], b)
        else:
            intervals.append([a,b])
    assert len(intervals) == 36 and intervals[-1] == [132.25,136]

    def note(part, t, k, d, v, vibrato=None):
        stop = next(b for a,b in intervals if a <= t < b)
        d = min(d, stop-t)
        for start in ((t, t+136) if t<7 else (t,)):
            c.note(part, start, k, d, v)
            # The chip waits 18, 20 or 22 frames depending on the voice.
            # Only the monophonic instruments bend. The piano, harp and
            # the low string harmonies remain in tune below the soloist.
            if vibrato:
                delay, shape = vibrato
                onset = delay/REFRESH
                period = 2*((shape & 15)+1)/REFRESH
                run = d*.951195-onset
                if run < .12:
                    continue
                depth = (.050 if part==0 else .068)*(shape>>4)
                for i in range(int(6*run/period)):
                    x = (i+.5)*period/6
                    amp = min(1., x/.10, (run-x)/.10)
                    c.wheel(part, start+(onset+x)/.951195, depth*amp*sin(2*pi*x/period))
                c.wheel(part,start+d,0)

    def roll(part, at, keys, length, strength, step):
        for j, k in enumerate(keys):
            note(part, at+j*step, k, length-j*step, strength-2*j)

    # Two distant bells and a single bowed note at first. When pulse 1
    # climbs above the music box's range, hand the line to the very top
    # of the piano, keeping even the delayed B6 and D-sharp7 attacks.
    for src, t, d, k, _, n, _, _, _, delay in score:
        if t>=136:
            continue
        a = 4 if t%4==0 else 1 if t%1==0 else -3
        vib = (delay,n.vib)
        if src == 1:
            if t==30:
                note(4,t,k,d*.97,74)
            elif t<32:
                note(0,t,k,d*.97,82+a-(7 if k>=87 else 0),vib)
            elif 32<=t<64:
                if k>=94:
                    note(5,t,k,d*.94,73+a)
                else:
                    note(4,t,k,d*.96,83+a-(8 if k>=89 else 0))
            elif t<80:
                note(0,t,k,d*.91,82+a,vib)
            elif t<96:
                if k>=88:
                    note(4,t,k,d*.88,74+a)
                else:
                    note(0,t,k,d*.94,86+a,vib)
            elif t==109:
                note(1,t,k,d*.96,75+a,vib)
            elif t<120:
                note(6,t,k,d*.96,78+a,vib)
            else:
                note(0,t,k,d*.93,81+a,vib)
        elif src == 2:
            if t<20:
                note(4,t,k,d*.86,73+a-(6 if k>=85 else 0))
            elif t<32:
                note(5,t,k,min(.52,d*.95),81+a)
            elif t<64:
                note(1,t,k,d*.95,75+a-(11 if k>=80 else 0),vib)
            elif t<80:
                note(5,t,k,min(.53,d*.90),87+a)
            elif t<96:
                note(1,t,k,d*.90,79+a,vib)
            elif t<128:
                note(5,t,k,min(.52 if 67<=k<76 else .93,d*.93),84+a)
            else:
                note(1,t,k,d*.96,77+a,vib)
        else:
            # Wave is the lone sustaining voice between the opening
            # chimes. It becomes the rippling arpeggio and finally drops
            # two octaves to an exposed B. Mirror its envelope change.
            if t<16 or t>=128:
                note(1 if t<16 else 3,t,k,d,(63 if t<16 else 80)+a,vib if t<16 else None)
            elif t<32:
                note(5 if k<55 else 2,t,k,min(.50,d*.93),89+a)
            elif t<64:
                note(2,t,k,min(.48,d*.91),91+a)
            elif t<80:
                note(2,t,k,d*.89,90+a)
            elif t<96:
                note(2 if k>=54 else 5,t,k,d*.92,88+a+(8 if n.env>>4==1 else 0))
            elif t<128:
                note(2,t,k,min(.72,d*.92),91+a)

    # The first phrase rocks from C-sharp minor to B. Quiet harp replies
    # hang behind the unison. The ascending motif gradually spreads out.
    for t, bass, third, fifth in ((0,49,64,68), (8,47,63,66)):
        note(3,t+.07,bass,3.21,74)
        note(5,t,bass,.97,82)
        note(3,t+.18,third,1.48,64)
        note(2,t+.55,fifth,.52,68)
        note(2,t+1.55,third,.54,71)
        roll(5,t+2.04,(bass+12,fifth),.58,71,.045)
        note(3,t+3.18,bass+7,2.08,64)
        note(5,t+4,bass,.85,77)
        note(2,t+4.56,third,.50,70)
        note(2,t+5.53,fifth,.45,68)
        note(2,t+6.36,bass+24,.34,63)
        # Three tiny points of light follow the sustained answer. Leave
        # room for the little D-sharp pickup before the next chord.
        for j,k in enumerate((fifth+12,third+12,bass+24)):
            note(5,t+2.42+j*.245,k+12,.40,53-j*3)
            note(4,t+2.65+j*.245,k,.40,59-j*3)
        note(3,t+1.44,third-12,1.47,63)
        note(3,t+4.05,bass,2.52,66)
        note(6,t+4.55,bass+12,1.25,59)
        note(3,t+5.12,third,1.18,65)
    for a,k in ((16,45),(17,54),(19.75,40),(21,52),(24,42),(26,54),(27.75,44)):
        note(3,a,k,1.82,68)
    for a,k in ((16,73),(17,75),(18,78),(19,75),(21,80),(24,85),(27,88),(28,87)):
        note(4,a+.13,k,.29,60)
    for a,k in ((17,81),(18,85),(21,80),(26,87),(28,87)):
        note(4,a+.33,k,.42,66)
        note(5,a+.59,k-12,.35,62)
    for a,lo,hi in ((17,57,66),(21,59,64),(26,57,66),(27.75,56,63)):
        roll(3,a+.08,(lo,hi),1.32,66,.085)
    for a,k in ((32,68),(34,76),(38,71),(40,66),(42,71),(46,68),
                (48,69),(52,68),(56,67),(58,70),(60,68),(62,72)):
        note(6,a+(.22 if a==62 else .025),k,.73 if a in (34,42) else .92,64)

    # Under the climbing octave duet, move the bass along with the harp
    # changes. The piano answers the upper pulse between its attacks.
    for t,lo,mid in ((32,45,57),(36,49,56),(40,44,54),(44,44,63),(48,42,49),
                     (52,40,52),(56,39,58),(60,44,56),(64,49,56),(68,47,54),
                     (72,45,52),(76,40,52)):
        note(3,t+.04,lo,3.48,72 if t<48 else 77)
        note(5,t,lo,1.09,83)
        note(3,t+(1.02 if t in (72,76) else .52),mid,1.68 if mid<60 else 1.20,64)
    for t,pitches in ((34.55,(76,80,85)), (42.55,(71,75,78)), (53.51,(76,80,83))):
        for j,k in enumerate(pitches):
            note(5,t+.28*j,k,.43,70-j*2)
    for t,k in ((45,80),(46,81),(47,83),(48,85),(49,87),(50,90),(51,92)):
        note(5,t+.24,k,.24,65)
    for t,k in ((58,85),(59,87),(60.25,85),(61,84),(62,85),(63,87)):
        note(4,t+.09,k,.31,70)

    # Soft answering thirds resolve into the bright D-sharp and G-sharp
    # major chords. Each echo moves in from the opposite stereo side.
    for t,low,high in ((32,57,64),(36,61,68),(40,59,66),(44,56,63),
                       (48,57,66),(52,59,64),(56,58,67),(60,60,68),
                       (64,61,68),(68,59,66),(72,57,64),(76,59,68)):
        roll(3,t+2.03,(low, high),1.32,68,.09)
        if t<64:
            note(0,t+1.12,high+12,.68,65)
            note(0,t+2.66,low+12,.66,69)
    for t,keys in ((36.55,(80,85,87)),(49.43,(90,85,81)),
                   (55.02,(83,80,76)),(61.42,(87,84,80))):
        for j,k in enumerate(keys):
            note(5,t+j*.20,k,.23,65-j*2)
            note(0,t+.22+j*.20,k-12,.17,59-j*3)

    # Let the close-set reply accelerate on its own. No rhythmic layer
    # under the two sixteenth-note calls, only a lower bow and an echo.
    for t,k in ((67,88),(71,87),(75,85),(79,76)):
        note(4,t+.17,k,.37,67)
    for t,k in ((66,76),(69,78),(74,76),(77,80),(78,71)):
        note(4,t+.24,k+12,.40,63)
    for t,lo in ((80,45),(82,42),(84,47),(86.5,49),(88,40),(92,44)):
        note(3,t,lo,2.27,74)
    for t,lo,hi in ((80,57,61),(82,54,61),(84,54,59),(86.5,54,61),
                    (88,56,64),(90,59,64),(92,56,63)):
        roll(3,t+.08,(lo,hi),1.55,66,.09)
    for t,k in ((81,73),(83,76),(84,75),(87,76),(88,80),(91,78),(92,75),(95,75)):
        note(5,t+.03,k,.38,71)

    # The descending answer leaves the original unison at the front.
    # Bass notes fall by step. The bright instruments recede in reverse
    # order until the low B has the last two beats to itself.
    for t,lo,mid in ((96,40,56),(100,39,54),(104,37,52),(108,40,59),
                     (112,42,57),(116,40,56),(120,38,57),(124,37,56)):
        note(3,t+.05,lo,3.42,76)
        note(3,t+.58,mid,1.53,63)
        note(5,t+.04,lo,.83,82)
        note(3,t+2.05,lo+12,1.61,67)
    for t,k in ((99,88),(103,87),(107,85),(111,80),(115,85),(119,78)):
        note(4,t+.18,k,.48,58)
        note(0,t+.46,k-12,.48,66)
    for t,k in ((121.5,57),(122,66),(123,64),(124.25,64),(125,63),(126,59)):
        note(1,t,k,.40,66)
    for t,k,d in ((128,35,.46),(129,35,.87),(131,35,.46),(132.25,35,1.42)):
        note(5,t,k,d,82)
    for t,k in ((128,73),(129,75),(131,76),(132.25,78)):
        note(4,t+.065,k,.29,61)


ARRANGEMENTS = {'Falling-Stars': (STARS, falling_stars)}
