"""Ride scores. Read the original two-port MIDI and the GBC Dive channels.

Use the same quarter-note positions and named ensemble parts as the other
cartridge cues. All the instruments are in the existing compact bank.
"""
from collections import defaultdict

from cart_audio import mido
from .score_names import CARTRIDGE


# Soaring opens with a one-beat pickup and four bars. Its next 43 bars
# repeat exactly once in the file, followed by an incomplete third pass.
INTRO = 17*480
END = INTRO + 43*4*480
# Two ports reuse channels. Map the fifteen original staves separately.
PARTS = (0, 1, 2, 2, 1, 1, 9, 3, 4, 4, 9, 5, 6, 6, 6)
FLY = {
    0: (74, 'Flute', 44, 92),
    1: (60, 'Low horns', 44, 94),
    2: (62, 'Trumpets', 84, 92),
    3: (0, 'Piano', 72, 105),
    4: (8, 'Harp', 82, 116),
    5: (35, 'Bass', 64, 116),
    6: (50, 'Strings', 59, 82),
    9: (16, 'Arena kit', 66, 111),
}


def conductor(name, intro, end, tempo):
    song = mido.MidiFile(type=1, ticks_per_beat=480)
    track = song.add_track(name)
    track.append(mido.MetaMessage('set_tempo', tempo=tempo))
    track.append(mido.MetaMessage('marker', text='loopStart', time=intro))
    track.append(mido.MetaMessage('marker', text='loopEnd', time=end-intro))
    track.append(mido.MetaMessage('end_of_track'))
    return song


def soaring_source(path):
    song = mido.MidiFile(path)
    assert song.ticks_per_beat == 480 and len(song.tracks) == len(PARTS)
    assert {m.tempo for t in song.tracks for m in t if m.type == 'set_tempo'} == {400000}
    events = []
    for part, track in enumerate(song.tracks):
        tick = 0
        held = {}
        for m in track:
            tick += m.time
            if m.type == 'note_on' and m.velocity:
                if PARTS[part] == 9:
                    # Both drum tracks contain missing note-offs.
                    events.append((tick, 60, part, m.note, m.velocity))
                else:
                    held[m.note] = tick, m.velocity
            elif m.type in ('note_on', 'note_off') and m.note in held:
                start, vel = held.pop(m.note)
                if tick > start:
                    events.append((start, tick-start, part, m.note, vel))
    first = sorted(row for row in events if INTRO <= row[0] < END)
    repeat = END - INTRO
    assert first == sorted((t-repeat, d, ch, k, v) for t,d,ch,k,v in events
                           if END <= t < END+repeat)
    notes = [(t/480, d/480, part, k, v) for t,d,part,k,v in events if t < END]
    return conductor('Soaring', INTRO, END, 400000), notes


def kit(tick, key, vel):
    beat = tick % 480
    if key == 38:
        # The source snare has a single velocity. Pull the short rolls
        # behind the beat and reinforce the attacks on the bass accents.
        return 38, 46, (74,39,52,39,66,39,52,39)[beat//60]
    if key == 93:
        # The two suspended-cymbal crescendos end in an open crash.
        return (42 if beat < 300 else 46 if beat < 420 else 49), 45, vel*4//5
    assert key in (72, 74)
    return 49, 90, vel+14


def orchestration(notes):
    unison = defaultdict(list)
    for t, d, part, key, vel in notes:
        unison[round(t*480), key, PARTS[part] == 9].append((part, round(d*480), vel))
    for (tick, key, drum), group in unison.items():
        if drum:
            key, length, vel = kit(tick, key, group[0][2])
            yield tick, tick+length, 9, key, vel
            continue
        # Keep the lead in the first violins and the doubling octave in
        # piano. Split shared brass chords between horns and trumpets.
        brass = (1,4,5,3,2,13) if key < 64 else (3,2,13,1,4,5)
        priority = (12,0,8,9,11,7,14) + brass
        part, _, vel = min(group, key=lambda n: priority.index(n[0]))
        ch = PARTS[part]
        if ch == 2:
            vel = (vel + max(v for _, _, v in group)) // 2
        if ch == 6 and key >= 85:
            vel -= 6
        if ch == 3 and key >= 88:
            vel -= 14
        # Allow for each patch's release. The 32nd-note harp run needs
        # an earlier lift to leave room for the cymbal tail and tutti.
        duration = max(d for _, d, _ in group)
        release = (7, 176, 170, 285, 150, 70, 46)[ch]
        gate = 22 if ch == 4 and duration <= 60 else max(duration*7//12, duration+1-release)
        yield tick, tick+gate, ch, key, vel


def soaring(c):
    # Clear an existing sustain before its key is struck again. Let the
    # longest-held accompaniment decay first at dense crescendos.
    ready = []
    active = {}
    for start, end, ch, key, vel in sorted(orchestration(c.original)):
        active = {k:n for k,n in active.items() if n[1] > start}
        if (ch, key) in active:
            active.pop((ch, key))[1] = start
        if len(active) == 9:
            old = min(active, key=lambda k: active[k][0])
            active.pop(old)[1] = start
        note = [start, end, ch, key, vel]
        active[ch, key] = note
        ready.append(note)
    for start, end, ch, key, vel in ready:
        c.note(ch, start/c.ppq, key, (end-start)/c.ppq, vel)


DIVE = {
    0: (11, 'Vibraphone', 54, 105),
    1: (74, 'Flute', 68, 79),
    2: (8, 'Harp', 41, 114),
    3: (32, 'Finger bass', 64, 103),
    4: (10, 'Music box', 92, 87),
    5: (0, 'Felt piano', 79, 100),
    6: (50, 'Strings', 60, 74),
    9: (8, 'Island kit', 73, 99),
}


def ride_source(name, source):
    file = next(stem for _, title, stem in CARTRIDGE if title == name)
    if name == 'Soaring':
        return soaring_source(source/file)
    # The wave, noise and pulse 2 channels repeat sixteen beats before
    # pulse 1. Expand them to the first shared loop point in the driver.
    from trainer_score import Program
    assert name == 'Dive'
    p = Program(file[:-4] if file.endswith('.asm') else file, source/'Source')
    intro, loop, lines = p.decode()
    assert (intro, loop) == (2304, 8064) and p.tempos == [(0, 401825)]
    notes = [(n.start/48, n.span/48, ch, n.pitch, n.env)
             for ch,line in lines.items() for n in line]
    return conductor(name, intro*10, (intro+loop)*10, p.tempos[0][1]), notes


def dive(c):
    # The bass and tune switch between pulse 2 and wave. Keep that handoff,
    # and follow the native 48-tick quarter down to the noise-channel fills.
    N = c.note
    for t, d, source, k, _ in c.original:
        strong = 8 if not t%4 else 3 if not t%1 else 0
        if source == 4:
            drum, level = {2:(63,56), 3:(82,49), 4:(36,71), 6:(45,55),
                           10:(64,59), 12:(78,62)}[k]
            N(9,t,drum,.18,level+strong)
        elif t < 32:
            if source == 1:
                N(2,t,k,.88,79+strong)
            elif source == 2:
                N(0,t,k,max(.58,d-.25),87+strong)
                if d>=2:
                    N(1,t+.08,k,min(2.3,d-.36),72)
                if t < 8 and not t%2:
                    N(4,t+.75,k,.28,51)
            else:
                N(6,t,k,d-.12,65+strong)
        elif (source == 3 and (t<64 or 96<=t<112 or t>=184)
              or source == 2 and 64<=t<96):
            N(3,t,k,.39 if not t%1 else .27,72+strong)
        elif source == 1 and t < 112:
            N(2,t,k,.42,70+strong)
            if t%2 == .5 or (t%2 == 1.5 and 80 <= t < 112):
                N(5,t+.035,k+12,.62,59+strong)
        elif t < 112:
            # The high motif returns in a new register in each verse.
            ch = 0 if t<64 or 80<=t<96 else 1
            N(ch,t,k,max(.34,d-.16),88+strong)
            if 32<=t<48:
                N(6,t+.04,k+12,d*.79,64)
            elif d>=1.25:
                N(6,t+.07,k-12,d-.22,59)
                N(4,t+.75,k,.57,53)
            elif t>=80 and not t%2:
                N(4,t+.75,k,.42,58)
        elif t < 128:
            if source == 1:
                N(6,t,k,d-.1,73)
            elif source == 2:
                N(5,t,k,d*.81,81+strong)
                if t%2==0:
                    N(0,t+.5,k+12,.69,61)
            else:
                N(3,t,k,d*.83,77)
        elif t < 176:
            if source == 1:
                if k<50:
                    N(3,t,k,2.66,84)
                else:
                    N(2,t,k,.38,65+strong)
                    if not t%2:
                        N(4,t+.75,k,.35,54)
            elif source == 2:
                N(5,t,k,min(d*.9,1.84),87+strong)
                if d>=1:
                    N(6,t+.04,k,d*.85,65)
            else:
                N(1,t,k,min(d*.94,2.16),84+strong)
                N(0,t,k,d*.66,74)
        elif t<184:
            N((0,1,6,3)[source],t,k,min(d-.25,2.6),81)
        elif source==1:
            N(6,t,k,d*.93,67+strong)
            N(2,t,k+12,d*.46,71)
        else:
            N(0,t,k,d*.79,83+strong)
            if not t%2:
                N(4,t+.75,k+12,.3,55)

    # Quiet sustained pedals under the changing pulse, with space around
    # the break at beat 112. Repeated section starts on the high answer.
    for t,k in [(0,42),(4,44),(8,46),(16,44),(24,47),(28,38)]:
        N(6,t,k,3.81,56)
    for t in range(32,112,4):
        bass = {76:45,88:38,92:40,104:38,108:40}.get(t,42)
        N(6,t+.06,bass+12,3.54,56)
        if t>=48:
            N(5,t,bass+7,.56,69)
            if not t%8:
                N(4,t+2.75,bass+31,.34,55)
    for i,k in enumerate((35,34,35,34,32,38)):
        t=128+i*8
        N(6,t+.06,k,7.6,69)
        N(3,t+4,k,1.35,69)
    for t in range(184,216,4):
        N(5,t+1.5,61,.56,67)
        N(2,t+3,54,.8,63)


RIDES = {'Soaring': (FLY, soaring), 'Dive': (DIVE, dive)}
