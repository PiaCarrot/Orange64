"""Orchestrate the existing IslandWalker cues without shifting their loop markers."""
from collections import defaultdict
from pathlib import Path
from library import library, use_sdk_packages

ROOT = Path(__file__).resolve().parents[1]
use_sdk_packages('synth')

import mido
from cart_audio import merge
from audio.ensemble_battles import ARRANGEMENTS as BATTLE_SCORES
from audio.ensemble_fanfare import ARRANGEMENTS as FANFARES
from audio.ensemble_kanto import ARRANGEMENTS as KANTO
from audio.ensemble_champions import ARRANGEMENTS as CHAMPIONS
from audio.ensemble_rocket import ARRANGEMENTS as ROCKET
from audio.ensemble_rivals import ARRANGEMENTS as RIVALS
from audio.ensemble_finals import ARRANGEMENTS as FINALS
from audio.ensemble_legend import ARRANGEMENTS as LEGEND
from audio.ensemble_story import ARRANGEMENTS as STORY_SCORES
from audio.ensemble_stars import ARRANGEMENTS as WEATHER
from audio.ensemble_visits import ARRANGEMENTS as VISITS
from audio.ensemble_coast import ARRANGEMENTS as COAST
from audio.ensemble_practice import ARRANGEMENTS as PRACTICE
from audio.ensemble_challenges import ARRANGEMENTS as CHALLENGES
from audio.ensemble_rides import RIDES, ride_source
from audio.ensemble_pinkan import ARRANGEMENTS as PINKAN
from audio import ensemble_hooh
from audio import ensemble_yambera
from audio import ensemble_east
from audio.score_names import ONE_SHOTS, TRACKS

# Zero-based program, part, pan, volume. The N64 plays two groups of
# eight channels during a segue. Chords share their instrument's channel.
NIGHT = {
    0: (11, "Vibraphone", 40, 103),
    1: (74, "Moon flute", 65, 88),
    2: (25, "Acoustic guitar", 83, 108),
    3: (32, "Fingerstyle", 63, 116),
    4: (114, "Steel pan", 60, 110),
    5: (49, "Warm strings", 50, 88),
    6: (46, "Plucked strings", 46, 99),
    9: (8, "Island percussion", 67, 106),
}
VALENCIA = {
    0: (13, "Marimba", 38, 101),
    1: (74, "Flute", 65, 91),
    2: (25, "Acoustic guitar", 85, 99),
    3: (35, "Round bass", 63, 109),
    4: (114, "Steel pans", 56, 102),
    5: (0, "Piano", 77, 102),
    6: (49, "Soft strings", 45, 85),
    9: (8, "Island percussion", 69, 103),
}
DAY = {
    0: (13, "Marimba", 42, 95),
    1: (74, "Flute", 65, 87),
    2: (25, "Acoustic guitar", 81, 100),
    3: (32, "Fingerstyle", 64, 119),
    4: (114, "Steel pans", 58, 98),
    5: (50, "Bowed strings", 52, 92),
    6: (46, "Pizzicato", 88, 98),
    9: (8, "Island percussion", 67, 106),
}
GYM = {
    0: (13, "Wooden mallets", 39, 97),
    1: (50, "String ensemble", 51, 95),
    2: (60, "Low horns", 41, 98),
    3: (35, "Electric bass", 64, 111),
    4: (62, "Brass", 74, 97),
    5: (47, "Timpani", 74, 98),
    6: (44, "Short strings", 88, 96),
    9: (16, "Arena kit", 65, 98),
}


def source_score(name, source):
    """Read the editor MIDI or decode a score supplied directly with the game."""
    if name == ensemble_hooh.TITLE:
        return ensemble_hooh.source()
    if name in RIDES:
        return ride_source(name, source)
    if name in ensemble_yambera.ARRANGEMENTS or name in ensemble_east.ARRANGEMENTS:
        return ensemble_yambera.source(name), []
    return mido.MidiFile(source / (name + ".mid")), []


class Chart:
    """Positions are in original quarter notes, including fractional pickups."""
    def __init__(self, name, parts, source):
        self.name = name
        self.parts = parts
        self.assembly = source/'Source'
        mid, self.original = source_score(name, source)
        self.ppq = mid.ticks_per_beat
        self.conductor = mid.tracks[0].copy()
        self.output = defaultdict(dict)
        self.wheels = defaultdict(dict)
        self.pans = defaultdict(dict)
        marks = {}
        for track in mid.tracks:
            t = 0
            held = {}
            for m in track:
                t += m.time
                if m.type == "marker":
                    marks[m.text] = t
                elif m.type in ("note_on", "note_off"):
                    k = m.channel, m.note
                    if m.type == "note_on" and m.velocity:
                        assert k not in held
                        held[k] = t, m.velocity
                    else:
                        start, v = held.pop(k)
                        self.original.append((start/self.ppq, (t-start)/self.ppq, *k, v))
            assert not held
        self.original.sort()
        if name in ONE_SHOTS:
            assert not marks
            self.loop = self.end = sum(m.time for m in self.conductor)
        else:
            self.loop, self.end = marks["loopStart"], marks["loopEnd"]

    def note(self, channel, t, key, length, velocity):
        assert channel in self.parts and 0 <= key < 128 and length > 0
        a = round(t*self.ppq)
        b = min(self.loop if a < self.loop else self.end, round((t+length)*self.ppq))
        assert 0 <= a < b <= self.end, (channel, t, key, length)
        # Keep a coincident melody note when a chord doubles it.
        line = self.output[channel, key]
        end, old = line.get(a, (0, 0))
        line[a] = max(end, b), max(old, min(127, max(1, round(velocity))))

    def chord(self, ch, t, keys, length, velocity, roll=0):
        for j, key in enumerate(keys):
            self.note(ch, t+j*roll, key, length-j*roll, velocity-2*j)

    def run(self, ch, t, keys, step, length, start, end):
        for i, key in enumerate(keys):
            self.note(ch, t+i*step, key, length, start+(end-start)*i/(len(keys)-1))

    def wheel(self, ch, position, semitones):
        # Two octaves leave space for Game Boy frequency-register sweeps.
        assert ch in self.parts and ch!=9 and -24 <= semitones <= 24
        tick=round(position*self.ppq)
        assert 0<=tick<=self.end
        self.wheels[ch][tick]=min(8191,round(semitones*8192/24))

    def pan(self, ch, position, value):
        tick = round(position*self.ppq)
        assert ch in self.parts and 0 <= value <= 127 and 0 <= tick < self.end
        self.pans[ch][tick] = value

    def save(self, out):
        from audio.ensemble_bends import solo_vibrato
        solo_vibrato(self)
        events = defaultdict(list)
        for (channel, key), row in self.output.items():
            times = sorted(row)
            for a, next_on in zip(times, times[1:] + [self.end]):
                b, v = row[a]
                # Shorten a previous sustain on a repeated key. Different
                # pitches on the same part can continue to ring together.
                events[channel].extend([(a, 1, key, v), (min(b, next_on), 0, key, 0)])
        mid = mido.MidiFile(type=1, ticks_per_beat=self.ppq)
        mid.tracks.append(self.conductor)
        for ch, (program, title, pan, volume) in self.parts.items():
            assert events[ch], title
            track = mid.add_track(title)
            track.append(mido.Message("program_change", channel=ch, program=program))
            for cc, value in [(7, volume), (10, pan), (91, 22)]:
                track.append(mido.Message("control_change", channel=ch, control=cc, value=value))
            stream = [(t,3 if on else 0,k,v) for t,on,k,v in events[ch]]
            # Move the pulse after the previous release and before the
            # next attack. The initial CC10 comes from the part header.
            for t, value in sorted(self.pans[ch].items()):
                if value != pan:
                    assert t > 0
                    stream.append((t,2,10,value))
                    pan = value
            if self.wheels[ch]:
                # Registered parameter 0 is pitch wheel sensitivity.
                for cc, value in ((101,0),(100,0),(6,24),(38,0)):
                    track.append(mido.Message("control_change", channel=ch, control=cc, value=value))
                prev=0
                for t,value in sorted(self.wheels[ch].items()):
                    if value!=prev:
                        stream.append((t,1,value,0))
                    prev=value
                assert prev==0
            previous = 0
            for t, kind, key, v in sorted(stream):
                if kind==2:
                    track.append(mido.Message("control_change",time=t-previous,channel=ch,control=key,value=v))
                elif kind==1:
                    track.append(mido.Message("pitchwheel",time=t-previous,channel=ch,pitch=key))
                else:
                    track.append(mido.Message("note_on" if kind else "note_off",time=t-previous,
                                              channel=ch,note=key,velocity=v))
                previous = t
            track.append(mido.MetaMessage("end_of_track", time=self.end-previous))
        out.mkdir(parents=True, exist_ok=True)
        path = out / (self.name + ".mid")
        mid.save(path)
        assert mido.MidiFile(path).tracks[0] == self.conductor
        merge(path, out / "cart" / path.name)
        sounding = busiest = 0
        for t, on, _, _ in sorted(e for line in events.values() for e in line):
            sounding += 1 if on else -1
            busiest = max(busiest, sounding)
        assert sounding == 0 and busiest <= 9, (self.name,busiest)
        print(self.name, "peak held notes", busiest, "source notes", len(self.original))


def valencia(c):
    # E-flat and A-flat, the flat-six colour of the B major response,
    # then back to E-flat over B-flat. The first phrase arrives halfway
    # through the pickup at the repeat, with the steelpan over the guitar.
    assert (c.loop, c.end) == (12*c.ppq, 92*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, key, v in c.original:
        if ch == 0:
            d *= .75 if t % 1 else .88
            v += 4 if t % 4 == 0 else -3 if t % 1 else 0
        elif ch == 6:
            # This is the old exact unison doubling of the pan's attack.
            ch, v = 5, v+7
        elif ch == 1:
            # Hand the lower pickup to the piano. Let the higher flute
            # solo linger a little less at the top of a phrase.
            if key < 64:
                ch, v = 5, v-3
            else:
                d *= .96 if d > .75 else .91
                v -= 5 if key > 80 else 1
        elif ch == 2:
            if d < .18:
                # The 32nd-note channel trill becomes a quiet two-hand
                # tremolo, alternating the guitar with left-hand marimba.
                ch = 0 if round(t*8) & 1 else 2
                v -= 11 if ch == 0 else 6
                d *= .79
            else:
                v -= 3
        elif ch == 3:
            if key >= 54:
                ch, v = 5, v-15
            else:
                d *= .88 if d < .5 else .94
                v += 3 if t % 4 == 0 else -3
        elif ch == 5:
            v -= 5
        elif ch == 9:
            v -= 7 if key == 39 else 2
            d = min(d, .16)
        N(ch, t, key, d, v)

    # A three-stroke guitar pattern on the open water. The reprise trades
    # the last two strokes for a piano answer to the marimba.
    for a in (0, 4, 8, 12, 80, 84, 88):
        low, high = ((55, 63) if a % 8 == 0 else (54, 60))
        C(2, a+.54, (low, high), .36, 67, .037)
        C(2, a+1.78, (low+3, high+3), .31, 62, .033)
        if a >= 80:
            c.run(5, a+2.28, (high, high+3 if low == 54 else 67, 70), .46, .40, 63, 57)
        elif a < 12:
            C(2, a+2.56, (low, high), .68, 64, .036)
        if a in (4, 8, 80, 84):
            C(6, a+.15, (low, high), 2.82, 57)
        if a in (12, 88):
            c.run(2, a+3.02, (58, 61, 63, 65) if a == 12 else (67, 65, 63, 61),
                  .235, .34, 60, 71)

    # Answer the flute in thirds and sixths. Hold the guide tones of
    # each change quietly underneath the two busy tremolo phrases.
    changes = [(16, 56, 63), (20, 54, 63), (24, 55, 63), (28, 55, 61),
               (32, 56, 63), (36, 54, 59), (40, 55, 63), (44, 54, 63),
               (48, 55, 63), (52, 53, 61), (56, 56, 60), (60, 54, 63),
               (64, 55, 58), (68, 53, 61), (72, 55, 63), (76, 54, 59)]
    for i, (a, lo, hi) in enumerate(changes):
        if i not in (0, 3, 5, 10, 15):
            C(6, a+.05, (lo, hi), 3.04 if i % 4 != 3 else 2.11, 60 if i < 8 else 66)
        if i in (2, 6, 7):
            N(5, a+1.53, hi+7, .67, 62)
            N(5, a+3.28, hi+12, .47, 68)
        elif a < 48:
            C(5, a+.59, (lo, hi), .49, 68, .032)
            N(5, a+2.57, hi+12, .58, 63)
        else:
            C(5, a+.54, (lo+12, hi+12), .58, 62, .04)
            N(5, a+2.77, lo+12, .46, 62)
            if i in (8, 10, 12):
                c.run(0, a+3.03, (hi+12, lo+12, hi), .31, .28, 69, 57)
    for a, line in [(18.46, (68, 67, 65)), (22.53, (66, 65, 63)),
                    (34.51, (63, 65, 68)), (38.51, (66, 63, 59)),
                    (46.76, (59, 63, 66, 70)), (74.51, (67, 70, 75))]:
        c.run(4, a, line, .46 if len(line) == 3 else .28, .36, 71, 61)
    c.run(2, 78.04, (54, 59, 63, 66, 70, 66), .31, .48, 64, 73)
    N(5, 79.72, 75, .84, 76)
    # Soft offbeat shaker and the paired high/low congas. No loud kit on
    # Valencia, and no shaker underneath the final rest before the reprise.
    for i in range(23):
        a = i*4
        if i == 19:
            continue
        for j in range(4):
            N(9, a+j+.535, 82, .10, (47, 59, 48, 57)[(j+2*(i%2)) % 4])
        if i % 4 in (1, 2):
            N(9, a+2.26, 63, .16, 57)
            N(9, a+2.77, 64, .16, 68)
        if 4 <= i < 19:
            N(9, a+.012, 36, .25, 64)


def day(c):
    # A bright counterpart to Night. Keep the original syncopated hook,
    # and bring the flute in over finger-picked guitar rather than doubling
    # the exact line with a louder sound.
    assert (c.loop, c.end) == (12*c.ppq, 92*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, key, v in c.original:
        if ch == 0:
            v -= 9 if d <= .25 else 5
            d *= .88
        elif ch == 1:
            v -= 5 if key < 77 else 9
            d *= .95
        elif ch == 2:
            v += -3 if t % 1 == 0 else -8
        elif ch == 3:
            v += 3 if t % 4 == 0 else -2
        elif ch == 4:
            v -= 4 if t < 16 else 6
        elif ch == 9:
            # The two source noise hits become a kick, dry rim, and
            # congas. Preserve the little 16th pickups into the next bar.
            on = t % 4
            key = 36 if on in (0, 2.5) else 38 if on == 3 and t >= 16 else (
                37 if on in (1, 3) else 63 if on in (.5, 2) else 64)
            v += {36: 3, 38: -1, 37: -3, 63: -17, 64: -12}[key]
            d = min(d, .23)
        N(ch, t, key, d, v)
    for a in (0, 4, 8, 12, 80, 84, 88):
        if a not in (0, 88):
            N(6, a+.03, 67, .32, 74)
            N(6, a+1.53, 64, .22, 67)
            N(6, a+2.78, 62, .29, 64)
        if a in (4, 12, 84):
            c.run(0, a+2.02, (67, 64, 62, 60), .475, .31, 67, 75)
        if a in (8, 12, 80, 88):
            C(5, a+.1, (55, 64), 2.25, 61)
            C(5, a+2.68, (53, 62), 1.06, 58)
    # The two eight-bar flute statements have different cadences. Keep
    # the second half of the first phrase open and lead into the F section
    # with descending chromatic pizzicato on the second.
    changes = [(16, 55, 64), (20, 57, 60), (24, 55, 64), (28, 57, 65),
               (30, 55, 62), (32, 55, 64), (36, 57, 60), (40, 55, 64),
               (44, 57, 65), (46, 55, 64), (48, 57, 65), (52, 55, 64),
               (56, 57, 65), (60, 55, 62), (64, 57, 65), (68, 55, 64),
               (72, 57, 65), (76, 55, 62), (80, 55, 64)]
    for i, ((a, lo, hi), (b, _, _)) in enumerate(zip(changes, changes[1:])):
        span = b-a
        if i not in (1, 3, 8, 11, 13):
            C(5, a+.04, (lo, hi), span-.46, 60 if a < 48 else 65)
        if span < 3:
            continue
        N(6, a+.55, hi, .27, 73)
        N(6, a+1.53, lo, .30, 65)
        N(6, a+3.52, hi+7 if a < 48 else hi, .21, 70)
        if a >= 48:
            C(2, a+.79, (lo, hi), .36, 73, .04)
            C(2, a+2.76, (lo, hi), .54, 65, .045)
        elif i in (0, 2, 5, 7):
            N(0, a+2.78, hi, .39, 66)
    for a, line in [(18.50, (67, 64, 60)), (22.53, (65, 62, 60)),
                    (26.5, (60, 64, 67)), (34.5, (67, 64, 60)),
                    (42.5, (64, 67, 72)), (58.48, (69, 72, 69)),
                    (74.48, (69, 72, 76))]:
        c.run(4, a, line, .475, .37, 74, 65)
    c.run(6, 46.02, (58, 57, 56, 55), .49, .31, 75, 67)
    c.run(2, 78.02, (55, 59, 62, 65, 67, 71), .30, .42, 64, 75)
    for i in range(23):
        a = i*4
        for j in range(4):
            N(9, a+j+.52, 82, .11, (49, 63, 52, 65)[j])
        if i in (3, 7, 11, 15, 19):
            c.run(9, a+3.25, (45, 63, 64), .25, .17, 62, 79)
        if i in (4, 12, 20):
            N(9, a, 49, .22, 59)


def night(c):
    # Melody and the two answering plucks stay on their own sides.
    # Keep the pan exposed until the flute enters. The original music
    # box punctuation moves up to the vibraphone's high register.
    assert (c.loop, c.end) == (10*c.ppq, 177*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, key, v in c.original:
        if ch == 5:
            ch, v = 0, v-3
        elif ch == 9:
            v -= 6 if key == 36 else 11
            d = min(d, .17)
        elif ch == 3:
            v += 4 if d > .8 else -2
        elif ch == 2:
            v += 3 if t < 33 else 0
        elif ch == 1:
            v += 3
        N(ch, t, key, d, v)

    # The first eight beats return across the loop. No sustained chord
    # may straddle the point where the cartridge seeks back to beat ten.
    for i, a in enumerate((0, 8, 16, 24, 167, 175)):
        last = a == 175
        # Thumb, fingers, then the offbeat answer. Let the original low
        # guitar line breathe when it takes over from the pizzicato.
        C(2, a+.53, (55, 64), .72, 61 if i else 55, .035)
        if last:
            N(9, a+1.5, 82, .11, 55)
            continue
        C(2, a+2.57, (58, 64), .36, 59, .028)
        C(2, a+4.54, (57, 65), .74, 61, .04)
        if i in (0, 2, 4):
            N(0, a+3.51, 79, .5, 61)
            N(0, a+4.06, 76, .49, 56)
        if i in (1, 2):
            N(3, a+5.97, 31, .54, 71)
            C(2, a+6.54, (55, 62), .55, 62, .031)
        if i in (1, 2, 3):
            C(5, a+.24, (55, 64), 2.42, 49+3*i)
            C(5, a+3.02, (53, 62), 2.89, 51+3*i)
        if i != 3:
            N(9, a+6.51, 63, .21, 63)
            N(9, a+7.52, 64, .20, 70)
        for j in range(1 if i == 0 else 0, 6 if i == 3 else 8):
            N(9, a+j+.53, 82, .11, (47, 62, 43, 58)[j%4])
    for t, key, length, vel in [(14.51, 72, .36, 64), (15, 74, .43, 68),
                                (15.51, 76, .38, 61), (22.52, 69, .39, 64),
                                (23, 67, .71, 67), (30.57, 67, .48, 64),
                                (31.08, 72, .55, 68), (31.61, 76, .55, 66),
                                (32.25, 79, 1.21, 74)]:
        N(0, t, key, length, vel)
    N(3, 31.5, 31, .45, 68)
    N(3, 32.25, 35, 1.31, 70)

    # Harmonic changes follow the bass pickups, including the 1 1/2
    # extra beats before the second statement and the short final bars.
    # Each guide-tone pair is also the guitar voicing for that change.
    changes = [
        (34, 55, 64), (38, 59, 62), (42, 53, 60), (45, 55, 62),
        (50, 55, 62), (53, 55, 61), (58, 53, 60), (61, 55, 62),
        (64, 53, 59), (67.5, 55, 64), (71.5, 59, 62), (75.5, 53, 60),
        (78.5, 55, 62), (83.5, 55, 62), (86.5, 55, 61), (91.5, 53, 62),
        (94.5, 55, 64), (99.5, 57, 64), (103.5, 59, 65), (107.5, 55, 60),
        (110.5, 55, 64), (114, 53, 60), (115.5, 57, 64), (119.5, 57, 60),
        (123.5, 55, 64), (128.5, 53, 60), (131.5, 57, 64), (135.5, 57, 62),
        (139.5, 55, 60), (142.5, 55, 61), (149, 53, 60), (153, 57, 62),
        (157, 53, 60), (160, 55, 62), (163, 53, 59), (167, 55, 64),
    ]
    for i, ((a, low, high), (b, _, _)) in enumerate(zip(changes, changes[1:])):
        span = b-a
        if span < 2:
            continue
        if i % 4 != 2 or a >= 149:
            # In the last three calls every voice releases one beat
            # before the next downbeat. Let the pad tail out as well.
            C(5, a+.04, (low, high), span-(1.31 if a>=157 else .36), 54 if a<99 else 58)
        if a >= 157:
            continue
        C(2, a+.55, (low+12, high+12), .47, 60, .04)
        if span >= 4:
            N(2, a+2.58, high, .37, 61)
            N(2, a+3.05, low, .40, 56)
        if i % 2 == 0:
            N(9, b-.48, 64, .23, 64)
        for j in range(int(span)):
            if a+j < 155:
                N(9, a+j+.54, 82, .13, (50, 63, 48, 57)[(i+j)%4])

    # Pan replies in the flute rests. Keep the descending turnaround
    # sparse so the final sustained notes carry into the first measure.
    for a, line in [(40, (67, 64)), (56, (64, 67)), (73.5, (67, 64)),
                    (88.5, (69, 67, 64)), (152, (69, 65, 64, 62))]:
        for j, k in enumerate(line):
            N(4, a+j*.5, k, .35, 59+(j==0)*7)
    for a, line in [(63, (55, 59, 62, 65)), (97.5, (55, 60, 64, 67)),
                    (146, (64, 61, 57, 55)), (163, (55, 59, 62, 65, 67, 71))]:
        for j, k in enumerate(line):
            N(2, a+j*.49, k, .38 if a==163 and j>=4 else .78, 58+2*j)


def gym(c):
    # The chromatic pickup slows in eight steps. The 40-bar loop starts
    # after the two statements a semitone apart. Keep the tempo track.
    assert (c.loop, c.end) == (38*c.ppq, 198*c.ppq)
    N, C = c.note, c.chord
    for t, d, ch, key, v in c.original:
        if ch == 5:
            ch = 0
        if ch == 3 and t >= 6:
            # Break up the repeated bass pulse into downbeats and short
            # muted upbeats. A few octave jumps lead into the accents.
            beat = (t-6) % 4
            if beat in (1.5, 3.5) and t < 134 and key <= 45:
                key += 12
                v -= 6
            elif beat == 0:
                v += 5
            d *= .90 if beat%1 == 0 else .67
        if ch == 4 and t < 6:
            v -= 5
        if ch == 9:
            if key == 49 and 134 <= t < 166 and (t-134)%8:
                key, v = 46, v-9
            if key == 37:
                v -= 6
            d = min(d, .14)
        N(ch, t, key, d, v)

    # Answer the two high falling lines with a low brass figure on
    # their accents, then leave a hole for the first trumpet pickup.
    for j, key in enumerate([49, 47, 46, 45, 43, 42, 41, 42]):
        a = j*.75
        N(2, a, key, .46, 84-j)
        if j in (0, 3, 6):
            N(5, a, key, .61, 88-j)
        if j in (0, 4):
            N(9, a, 49, .25, 84)
    for j in range(4):
        N(9, 5+j*.25, 45, .15, 62+8*j)

    # In the first 16 bars, bowed eighths and brass carry the tune.
    # Horn stabs outline the roots and fifths in the gaps, answered by
    # short strings. Keep the first half relatively light.
    for i in range(8):
        a = 6+4*i
        k = 49+(i>=4)
        if i in (0, 4):
            N(9, a, 49, .28, 82)
        for at, key, dur, v in [(.03, k, .81, 73), (1.5, k+7, .35, 66),
                                (2, k+3, .88, 72), (3.5, k+7, .32, 63)]:
            if i == 7 and at >= 2:
                continue
            N(2, a+at, key, dur, v+2*(i%4))
        if i%4 in (2, 3):
            for j, key in enumerate((k+12, k+7, k+15, k+10)):
                N(6, a+j+.51, key, .26, (70, 61, 73, 67)[j])
        if i in (0, 2, 4, 6):
            N(5, a, k-12, .88, 82)
        for j in range(4):
            N(9, a+j+.5, 46 if j==3 and i%2 else 42, .18, 55+7*(j%2))

    # Main D minor call and response. Articulate the lower voices against
    # the syncopated lead. The octave reprise adds a two-note fanfare.
    roots = [(50, 57), (50, 57), (53, 60), (48, 55),
             (50, 57), (50, 57), (55, 62), (55, 59)]
    for i in range(16):
        a = 38+i*2
        low, high = roots[i%8]
        N(2, a+.02, low, 1.16 if i%4==0 else .62, 76)
        N(2, a+1.51, high, .37, 70)
        if i%4 in (0, 2):
            N(5, a, low-12, .72, 78)
        if i >= 8:
            N(1, a+.07, low+12, 1.5, 61)
        if i%8 in (1, 5):
            for j, pitch in enumerate((69, 74, 77, 76)):
                N(0, a+.5+.35*j, pitch, .24, 61+3*j)
        N(9, a+.51, 42, .14, 60)
        if i%4 < 3:
            N(9, a+1.51, 42, .14, 54)
        else:
            N(9, a+1.49, 45, .26, 78)
    # The woodwind-like marimba runs over an open, slow string response.
    # Let the percussion thin out for eight beats before building again.
    for i in range(4):
        a = 70+8*i
        jump = 55 if i%2 else 53
        for offset, keys, gate in [(0, (55, 59), 1.78), (2, (53, 57), 1.67),
                                   (4, (jump+4 if jump==55 else 57, 62), 1.71),
                                   (6, (57, 62), 1.55)]:
            C(1, a+offset, keys, gate, 63+i*2)
        if i > 0:
            for t, k in [(0, 40), (4, jump-12), (6, 38)]:
                N(5, a+t, k, .94, 78)
        if i >= 2:
            N(2, a+3.5, 59, .38, 77)
            N(2, a+4, jump, .72, 80)
            N(2, a+6, 50, 1.42, 81)
            for j in range(4):
                N(9, a+j*2+.5, 42, .15, 60)
    # A minor pedal. Play a displaced horn ostinato, vary the response
    # after eight bars and pull it back for the high brass refrain.
    for i in range(8):
        a = 102+4*i
        N(2, a, 52, .68, 76)
        N(2, a+1.51, 57, .34, 70)
        N(2, a+2.05, 55 if i%2 else 60, .52, 71)
        if not i%2:
            N(5, a, 45, .75, 75)
        for j in range(4):
            N(9, a+j+.51, 42, .12, (55, 64, 53, 61)[j])
        if i >= 4:
            for j, k in enumerate((57, 64, 60, 64)):
                N(6, a+j+.03, k, .33, 68 if j%2 else 72)
    # A longer breath at the top, then the brass drops by an octave.
    for i, bass in enumerate([45, 43, 41, 43]*3+[45, 43, 41, 40]):
        a = 134+2*i
        C(2, a+.02, [bass+7, bass+12], 1.31 if i%2==0 else .81, 75)
        N(5, a, bass, .85, 83 if i%2==0 else 72)
        if i%2:
            N(9, a+1.55, 45, .21, 68)
        if i >= 8:
            for j, key in enumerate((bass+24, bass+31, bass+24)):
                N(0, a+.5+j*.5, key, .31, 63+4*j)
    for i, k in enumerate((48, 50, 52, 55, 48, 50, 57, 53)):
        a = 166+4*i
        N(2, a+.035, k, 1.52, 74)
        N(2, a+2.02, k+7 if i<6 else (55 if i==6 else 48), 1.32, 69)
        if i in (1, 3, 5, 7):
            N(5, a+2, k-12, .87, 80)
        if i in (0, 1, 4, 5):
            C(1, a, (k+7, k+12), 2.73, 61)
        for j in range(4):
            if i != 7 or j < 2:
                N(9, a+j+.51, 42, .12, 60 if j%2 else 55)
    for a in (21, 37, 69, 101, 133, 165, 197):
        for j in range(4):
            N(9, a+.25*j, (38, 45, 45, 38)[j], .12, (68, 72, 79, 89)[j])


ARRANGEMENTS = {"Valencia-Island": (VALENCIA, valencia), "Route-49": (DAY, day),
                "Route-49-Night": (NIGHT, night), "Orange-Gym": (GYM, gym),
                **BATTLE_SCORES, **STORY_SCORES, **KANTO, **CHAMPIONS, **ROCKET,
                **RIVALS, **FINALS, **LEGEND, **FANFARES, **WEATHER, **VISITS, **COAST, **PRACTICE,
                **CHALLENGES, **RIDES, **PINKAN,
                ensemble_hooh.TITLE: (ensemble_hooh.PARTS, ensemble_hooh.arrange),
                **ensemble_yambera.ARRANGEMENTS, **ensemble_east.ARRANGEMENTS}


def prepare(out, source=library('music')):
    """Regenerate all cartridge cues from the editor MIDI directory."""
    assert set(ARRANGEMENTS) == set(TRACKS), 'Every cue needs an arrangement'
    for name in TRACKS:
        parts, arrange = ARRANGEMENTS[name]
        chart = Chart(name, parts, source)
        arrange(chart)
        chart.save(out)
    return [out/'cart'/(name+'.mid') for name in TRACKS]


if __name__ == "__main__":
    prepare(ROOT/"build"/"islesound"/"ensemble")
