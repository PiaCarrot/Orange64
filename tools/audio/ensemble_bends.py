"""Translate IslandWalker pulse sweeps, note slides and delayed vibrato.

The CGB pitch sweep advances a frequency register at 128 Hz. A linear
semitone ramp loses the quick opening curl. Follow the register instead
and center each MIDI channel before reusing it for another attack.
"""
from math import log2, pi, sin


def phrases(name, assembly=None):
    # Delay this import so the WSL audition tool can read the catalogue
    # independently of the Python interpreter used by the arranger.
    from trainer_score import Program, arrange, number, NOTES
    song = Program(name, assembly) if assembly is not None else Program(name)
    _, _, notes = song.decode()
    voice, _ = arrange(song)
    for source, attacks in notes.items():
        changes = song.controls[source]
        line = song.lines[source]
        cursor = 0
        sweep = slide = None
        delay = 0
        for n in attacks:
            at = n.start
            if at >= line.intro + line.repeat:
                at = line.intro + (at-line.intro) % line.repeat
                cursor = 0
            while cursor < len(changes) and changes[cursor][0] <= at:
                tick, command, args = changes[cursor]
                if command == 'pitch_sweep':
                    sweep = tuple(map(number,args)) if number(args[0]) and number(args[1]) else None
                if command in ('pitch_slide','slidepitchto') and tick == at:
                    octave = number(args[1])
                    # macros/legacy.asm inverts the octave for slidepitchto.
                    if command == 'slidepitchto':
                        octave = 8 - octave
                    target = NOTES.index(args[2]) + 12*octave + (12 if source==3 else 24)
                    slide = number(args[0])-1, target-n.pitch
                if command == 'vibrato':
                    delay = number(args[0])
                cursor += 1
            _, key, velocity, _ = voice(source,n)
            us = next(v for start,v in reversed(song.tempos) if start<=n.start)
            yield (source, n.start/48, n.span/48, key, velocity, n, us/1e6, sweep, slide, delay)
            slide = None


def gestures(c, name):
    """Find pulse or wave notes with an explicit pitch gesture in the ASM."""
    return {(t,k): (d,n,beat,sweep,slide,delay)
            for src,t,d,k,v,n,beat,sweep,slide,delay in phrases(name, c.assembly)
            if sweep or slide}


# Solo phrases, keyed by destination part and source quarter note. The
# waves and pads already carry their own motion. On a long pulse answer
# we can recover the original vibrato without bending a backing chord.
SOLOS = {
    'Valencia-Island': {1: (17.5, 21.5, 25.5, 33.5, 37.5, 41.5, 44)},
    'Route-49-Night': {1: (64.25, 126.5, 163, 167, 171)},
    'Ivy-Lab': {1: (12, 16.5, 18, 21)},
    'Prima-Theme': {1: (.5, 80)},
    'Prima-After': {1: (78,)},
    'Wild-Battle': {1: (112, 116, 120, 124, 128, 132)},
    'Wild-Battle-Night': {1: (112, 116, 120, 124, 128, 132)},
    'Wild-Battle-High': {5: (116, 124, 132)},
    'Orange-Trainer': {4: (96, 100, 107.5, 115.5, 123.5)},
    'Orange-Gym': {4: (14, 30, 36)},
    'Cross': {4: (48, 64, 68), 5: (80, 96, 136, 164)},
    'Kanto-Leader': {4: (164, 168)},
    'Elite-Four': {4: (90, 98, 113)},
    'Red': {1: (128,), 4: (128,), 2: (164, 168)},
    'Team-Rocket': {4: (124, 128, 132)},
    'Tracey': {1: (136, 140, 144)},
    'Lawrence': {4: (128, 132, 148, 152, 156)},
    'Green-Tower': {2: (165.5, 173.5, 181.5, 283.5)},
    'Imakuni': {1: (57.5,)},
    'Wild-Mega': {2: (200, 204, 208, 212)},
    'Eon-Duo': {4: (369, 510.75, 518.75, 522.75, 526.75)},
    'Trainer-Victory': {4: (2, 28, 32)},
    'Leader-Victory': {4: (4, 44, 52, 68, 76, 84)},
}


def solo_vibrato(c):
    """Six points per wave at most. Preserve each source delay and rate."""
    if c.name not in SOLOS:
        return
    from island_music import REFRESH
    from .score_names import CUES
    score = dict(CUES)[c.name]
    pending = {(ch, at) for ch, beats in SOLOS[c.name].items() for at in beats}
    for source, t, _, k, _, note, beat, sweep, slide, delay in phrases(score, c.assembly):
        if source > 2 or sweep or slide or not note.vib:
            continue
        for ch in SOLOS[c.name]:
            if (ch, t) not in pending:
                continue
            at = round(t*c.ppq)
            line = [row for (voice, key), row in c.output.items()
                    if ch == voice and key % 12 == k % 12 and at in row]
            if not line:
                continue
            row, = line
            end, _ = row[at]
            for (voice, key), notes in c.output.items():
                if voice == ch and notes is not row:
                    assert all(a >= end or b <= at for a,(b,_) in notes.items()), (c.name, t, key)
            assert not any(at < a < end for a in c.wheels[ch])
            pending.remove((ch, t))
            duration = (end-at)*beat/c.ppq
            onset = max(.12, delay/REFRESH)
            period = 2*((note.vib & 15)+1)/REFRESH
            # Narrow the old square-wave deviation for natural instruments.
            # Bowed strings and flutes need less width than electric guitar.
            depth = min(.26, .07+.042*(note.vib>>4))
            if c.parts[ch][0] == 27:
                depth *= 1.24
            assert duration > onset+.18
            steps = int((duration-onset)*6/period)
            for i in range(steps):
                dt = (i+.5)*period/6
                weight = min(1., dt/.115, (duration-onset-dt)/.086)
                c.wheel(ch, t+(onset+dt)/beat, depth*weight*sin(2*pi*dt/period))
            c.wheel(ch, end/c.ppq, 0)
    assert not pending, (c.name, pending)


def play(c, ch, start, key, length, velocity, note, beat, sweep, slide, delay,
         vibrato=True, pickup=0, vibrato_scale=1.):
    """One voice. Positions use quarter notes, beat is seconds per quarter."""
    c.note(ch,start,key,length,velocity)
    duration = length*beat
    changed = False
    def bend(time,amount):
        nonlocal changed
        if 0<=time<duration:
            c.wheel(ch, start+time/beat, amount)
            changed = True

    if sweep:
        pace, shift = sweep
        # NR13/14 = 2048 - 131072/f for pulse channel 1.
        reg = round(2048-131072/(440*2**((note.pitch-69)/12)))
        initial = reg
        for i in range(1,1+int(duration*128/pace)):
            reg += (reg >> abs(shift)) * (1 if shift>0 else -1)
            if reg>=2048 or reg<=0:
                break
            amount = 12*log2((2048-initial)/(2048-reg))
            if abs(amount)>23.98:
                break
            bend(i*pace/128, amount)
    elif slide:
        wait, delta = slide
        for j in range(1,1+int(duration*60)):
            t = j/60
            if t>wait/60:
                a = min(1,(t-wait/60)/max(.001,duration-wait/60-.015))
                bend(t, -12*log2(1-a*(1-2**(-delta/12))))
    else:
        # Small slides into selected phrases. Keep the melodic attack
        # at its original onset and finish the pickup inside that note.
        if pickup:
            for i in range(6):
                bend(.010*i, pickup*(1-i/5)**2)
        if vibrato and note.vib and duration>delay/60+.088:
            onset = max(delay/60,.062)
            period = max(.11, min(.25, 2*((note.vib&15)+1)/60))
            depth = min(.42,.14+.083*(note.vib>>4))*vibrato_scale
            for j in range(1,1+int((duration-onset)*60)):
                t = j/60
                bend(onset+t,depth*min(1,t/.08)*sin(2*pi*t/period))
    if changed:
        c.wheel(ch,start+length,0)
