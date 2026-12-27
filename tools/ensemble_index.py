"""Compute exact C test vectors and polyphony including sample releases."""
import hashlib
import json
from pathlib import Path

from audio.ensemble_bank import unpack_bank
from ensemble_scores import ARRANGEMENTS, TRACKS, mido
from audio.score_names import INTRO_CUES, ONE_SHOTS


def instruments(bank_path):
    voices = {}
    for preset, (_, parts) in unpack_bank(bank_path).items():
        for z in parts:
            sm = z.sample
            for key in range(z.lo, z.hi+1):
                speed = 1. if z.fixed else 2**((key-sm.root)/12)
                slot = (*preset, key)
                assert slot not in voices
                # An unlooped note cannot play after the sample ends.
                # Account for a full VADPCM frame at the end of a clip.
                rate = sm.rate*speed
                span = float('inf') if z.loop else (len(sm.pcm)+15)/rate
                voices[slot] = rate, span, z.release
    return voices


def inspect(path, voices):
    song = mido.MidiFile(path)
    assert song.type == 0 and song.ticks_per_beat == 480
    # Ho-Oh keeps both performances with their distinct tempo maps.
    # The hardware reader still uses one 1 KiB page per score.
    assert path.stat().st_size < (48 if path.stem == 'Ho-Oh' else 32)*1024
    note_count = ticks = clock = held_peak = 0
    tempo = 500000
    voices_peak = 0
    fingerprint = 2166136261
    programs, active, marks, setup = {}, {}, {}, {}
    events = []
    wheel, released = {}, []
    max_rate = 0.
    for m in song.tracks[0]:
        clock += m.time*tempo  # PPQ multiplied by microseconds, no floating drift
        ticks += m.time
        if m.is_meta:
            if m.type == 'set_tempo':
                tempo = m.tempo
            elif m.type == 'marker':
                assert not active and not any(wheel.values())
                assert m.text in ('loopStart', 'loopEnd') and m.text not in marks
                marks[m.text] = (ticks, clock)
            else:
                assert m.type == 'end_of_track'
            continue
        status, key, value = (m.bytes()+[0])[:3]
        fingerprint = ((fingerprint ^ (status << 16 | key << 8 | value))*16777619) & 0xffffffff
        ch = m.channel
        assert ch in (0, 1, 2, 3, 4, 5, 6, 9)
        if m.type == 'program_change':
            assert not clock and ch not in programs
            programs[ch] = (128 if ch == 9 else 0, m.program)
            setup[ch] = {'program': m.program}
        elif m.type == 'control_change':
            if clock:
                assert path.stem in INTRO_CUES and m.channel==0 and m.control==10
                assert 'CC10' in setup[ch] and all(chan!=ch for chan,_ in active)
                continue
            assert m.control in (7,10,91,101,100,6,38)
            assert f'CC{m.control}' not in setup[ch]
            if m.control in (101,100):
                assert m.value==0
            if m.control in (6,38):
                assert setup[ch]['CC101']==setup[ch]['CC100']==0
            setup[ch][f'CC{m.control}'] = m.value
        elif m.type == 'pitchwheel':
            assert ch!=9 and setup[ch]['CC6']==24 and setup[ch]['CC38']==0
            wheel[ch] = m.pitch
            ratio = 2**(m.pitch*24/8192/12)
            # Releasing voices respond to a channel bend as well.
            released = [v for v in released if v[0]>clock]
            rates = [r for _,chan,r in released if chan==ch]
            rates += [voices[(*programs[ch],k)][0] for chan,k in active if chan==ch]
            peak = max(rates,default=0.)*ratio
            assert peak<=60000, (path, ticks, 'bent voice', peak)
            max_rate = max(max_rate,peak)
        else:
            assert m.type in ('note_on', 'note_off') and ch in programs
            address = ch, m.note
            if m.type == 'note_on' and m.velocity:
                assert address not in active
                initial = voices[(*programs[ch],m.note)][0]*2**(wheel.get(ch,0)*24/8192/12)
                assert initial<=60000, (path,ticks,ch,'bend at attack')
                max_rate=max(max_rate,initial)
                active[address] = clock
                held_peak = max(held_peak, len(active))
                note_count += 1
            else:
                start = active.pop(address)
                rate, span, release = voices[(*programs[ch], m.note)]
                assert rate <= 60000 and start < clock, (path, m.note, rate)
                max_rate = max(max_rate, rate)
                # One extra full audio block for mixer envelope advancement.
                end = min(clock+release*480e6, start+span*480e6)+(512/22047)*480e6
                if 'CC6' in setup[ch]:
                    end = clock+(release+512/22047)*480e6
                    released.append((end,ch,rate))
                events.append((start, end))
    assert not active and 0 < held_peak <= 9
    if path.stem in ONE_SHOTS:
        assert ticks > 0 and clock > 0 and not marks
        intro_tick = end_tick = ticks
        intro = end = clock
    else:
        intro_tick, intro = marks['loopStart']
        end_tick, end = marks['loopEnd']
        assert 0 < intro < end == clock and end_tick == ticks
    repeat = end-intro
    # Two complete passes also cover release spill over loopEnd.
    timeline = []
    for a, b in events:
        assert not repeat or b-a < repeat
        timeline.extend(((a, 1), (b, -1)))
        if a >= intro:
            timeline.extend(((a+repeat, 1), (b+repeat, -1)))
    total = 0
    for _, change in sorted(timeline):
        total += change
        voices_peak = max(voices_peak, total)
    assert not total and voices_peak <= 18, (path, 'voices including release', voices_peak)
    return dict(name=path.stem, ensemble=path.stem in ARRANGEMENTS, notes=note_count,
                held=held_peak, includingReleases=voices_peak, peakHz=round(max_rate, 2),
                channels=setup, introTicks=intro_tick, loopTicks=end_tick-intro_tick,
                introClock=intro, loopClock=repeat, eventHash=f'{fingerprint:08x}',
                sha256=hashlib.sha256(path.read_bytes()).hexdigest())


def catalogue(out):
    voices = instruments(out/'IslandWalker64.sf2')
    checks = ['// Generated by tools/ensemble.py from the complete cartridge MIDIs.',
              '// Title, attacks, peak held, intro and loop (ticks * us), MIDI event fingerprint.']
    entries = []
    for name in TRACKS:
        row = inspect(out/'cart'/(name+'.mid'), voices)
        entries.append(row)
        checks.append('SCORE("{name}", {notes}, {held}, {introClock}LL, {loopClock}LL, '
                      '0x{eventHash}u)'.format(**row))
    return entries, '\n'.join(checks)+'\n'


def write(out):
    entries, text = catalogue(out)
    (out/'score_expectations.inc').write_bytes(text.encode())
    (out/'score_details.json').write_bytes((json.dumps(entries, indent=2)+'\n').encode())
    print('Peaks:', max(r['held'] for r in entries), 'held,',
          max(r['includingReleases'] for r in entries), 'incl. release and a mixer block')


if __name__ == '__main__':
    write(Path(__file__).resolve().parents[1]/'build'/'islesound'/'ensemble')
