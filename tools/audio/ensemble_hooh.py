"""Reduce the supplied multi-port Battle! Ho-Oh MIDI for the cartridge player.

Events come from the file. Ports are reused by different instruments and the
oboe is even on channel 10, so identify parts by track, never by MIDI channel.
"""
from bisect import bisect_left, bisect_right
from collections import Counter
from pathlib import Path

from cart_audio import mido


SOURCE = Path(__file__).resolve().parents[2]/'art/music/Ho-Oh.mid'
TITLE = 'Ho-Oh'
PARTS = {
    0: (77, 'Shakuhachi', 66, 87),
    1: (106, 'Shamisen', 45, 111),
    2: (107, 'Koto', 84, 105),
    3: (34, 'Picked bass', 64, 104),
    4: (50, 'Strings', 72, 84),
    5: (27, 'Electric guitar', 51, 94),
    6: (47, 'Timpani', 62, 92),
    9: (8, 'Festival drums', 64, 90),
}

# Keys for the non-GM percussion staves in this particular score. The source
# tracks have full drums, but the ROM has one shared 12-sample kit.
DRUMS = {
    'Suspended Cymbal': {49: 49}, 'Claves': {75: 76},
    'Sleigh Bells': {83: 82}, 'Clap': {39: 39},
    'Bongo Drums': {60: 63, 61: 63, 63: 64, 64: 64},
    'Tsuzumi': {60: 78}, 'Shime-daiko': {47: 45, 48: 38, 50: 37},
    'O-daiko': {45: 36, 47: 45}, 'Toms': {45: 45, 47: 45, 48: 63, 50: 64},
    'Drum Set': {36: 36, 38: 38, 42: 42, 43: 45, 45: 45, 46: 42,
                 47: 45, 48: 63, 50: 64, 52: 49, 55: 49, 57: 49},
}

# Keep the characteristic lines first. Doubled orchestral colors and
# decorative percussion yield to the pitched parts in dense passages.
LANES = {
    0: ('Oboe 1', 'Clarinet', 'Oboe 2'),
    1: ('Shamisen 1', 'Shamisen 2'),
    2: ('Koto', 'Harp', 'Marimba', 'Kalimba', 'Electric Piano'),
    3: ('Slap Bass', 'Electric Bass', 'Synth Bass', 'Bassoon'),
    4: ('Organ 1', 'Organ 2', 'Violin', 'Viola', 'Cello I', 'Cello II'),
    5: ('Electric Guitar', 'Chimes', 'Piano'),
    6: ('Timpani 1', 'Timpani 2'),
    9: tuple(DRUMS),
}
LANE = {name: ch for ch, names in LANES.items() for name in names}


def source():
    original = mido.MidiFile(SOURCE)
    assert original.type == 1 and original.ticks_per_beat == 480
    tempos, notes, end = [], [], 0
    for track in original.tracks:
        name = track.name.rstrip('\0')
        tick, active = 0, {}
        for msg in track:
            tick += msg.time
            if msg.type == 'set_tempo':
                tempos.append((tick, msg))
            if msg.type not in ('note_on', 'note_off'):
                continue
            if msg.type == 'note_on' and msg.velocity:
                assert msg.note not in active
                active[msg.note] = tick, msg.velocity
            else:
                start, velocity = active.pop(msg.note)
                if start < tick:
                    notes.append((start, tick-start, name, msg.note, velocity))
        assert not active
        end = max(end, tick)
    # The last 52 bars repeat the preceding 52. Their initial tempo is
    # different. Keep both passes, then loop only the final performance.
    ppq = original.ticks_per_beat
    span = 52*4*ppq
    loop = end-span
    def phrase(at):
        return Counter((a-at, d, name, k, v) for a,d,name,k,v in notes if at <= a < at+span)
    assert phrase(loop-span) == phrase(loop) and not any(a < loop < a+d for a,d,*_ in notes)
    score = mido.MidiFile(type=1, ticks_per_beat=ppq)
    conductor = score.add_track(TITLE)
    previous = 0
    for mark, tick in [('loopStart', loop), ('loopEnd', end)]:
        tempos.append((tick, mido.MetaMessage('marker', text=mark)))
    for tick, msg in sorted(tempos, key=lambda pair: pair[0]):
        conductor.append(msg.copy(time=tick-previous))
        previous = tick
    conductor.append(mido.MetaMessage('end_of_track'))
    return score, sorted(notes)


def output_key(name, key):
    if name in DRUMS:
        return 9, DRUMS[name][key]
    return LANE[name], key


def priority(name, key):
    if name in ('Shamisen 1', 'Shamisen 2', 'Koto', 'Oboe 1', 'Clarinet'):
        return 0
    if name in ('Slap Bass', 'Synth Bass', 'Electric Bass', 'Electric Guitar',
                'Organ 1', 'Organ 2') or (name == 'Drum Set' and key in (36, 38)):
        return 1
    if name in ('Timpani 1', 'Shime-daiko', 'O-daiko', 'Violin', 'Oboe 2'):
        return 2
    return 4 if name in DRUMS else 3


def arrange(chart):
    """Reserve the nine held voices and account for tails on every attack."""
    tempos, clocks, tick, clock, tempo = [], [], 0, 0, 500000
    for msg in chart.conductor:
        clock += msg.time*tempo
        tick += msg.time
        if msg.type == 'set_tempo':
            tempo = msg.tempo
            tempos.append(tick)
            clocks.append((clock, tempo))

    def seconds(t):
        i = bisect_right(tempos, t)-1
        base, speed = clocks[i]
        return (base+(t-tempos[i])*speed)/(chart.ppq*1e6)

    # Merge unisons of the same sample and ignore the sparse glockenspiel
    # doubling above the top playable key of these seven pitched patches.
    lines = {}
    for a, d, name, k, v in chart.original:
        if name == 'Glockenspiel':
            continue
        ch, pitch = output_key(name, k)
        rank = priority(name, k)
        slot = (a, ch, pitch)
        prev = lines.get(slot)
        if prev is None or (rank, -v) < (prev[0], -prev[2]):
            lines[slot] = (rank, a+d, v)
    attacks = sorted({a for a, ch, k in lines})
    times = list(map(seconds, attacks))
    held, busy = [0]*len(times), [0]*len(times)
    first = bisect_left(attacks, chart.loop)
    loop = seconds(chart.end)-seconds(chart.loop)
    # Upper bounds on release times in ensemble_bank plus one mixer block.
    tails = {0: .147, 1: .135, 2: .197, 3: .076, 4: .136, 5: .093, 6: .201, 9: .156}
    for (a, ch, k), (rank, end, velocity) in sorted(lines.items(), key=lambda p: (p[1][0], p[0])):
        i = bisect_left(attacks, a)
        j = bisect_left(attacks, end)
        tail = .421 if ch == 9 and k == 49 else tails[ch]
        release = seconds(end)+tail+512/22047
        stop = bisect_left(times, release)
        # A tail can still be ringing when the reader jumps to loopStart.
        wrap = bisect_left(times, release-loop, lo=first)
        if max(held[i:j]) >= 9 or max(busy[i:stop]+busy[first:wrap]) >= 17:
            continue
        for idx in range(i, j):
            held[idx] += 1
        for idx in range(i, stop):
            busy[idx] += 1
        for idx in range(first, wrap):
            busy[idx] += 1
        chart.note(ch, a/chart.ppq, k, (end-a)/chart.ppq, velocity)
