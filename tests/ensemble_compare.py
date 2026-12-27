"""Verify IslandWalker's assembled sound commands against both MIDI stages.

This optional authoring test consumes the local VibeEmu traces and the
user-supplied assembled CGB image. It contributes no cartridge bytes.
"""
from argparse import ArgumentParser
from hashlib import sha256
import json
from math import log2
from pathlib import Path
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from library import library
from ensemble_scores import mido
from audio import ensemble_yambera
from audio.score_names import DRIVER_CUES as CUES

FRAME = 70224/4194304
PULSE = {0: 0, 2: 1, 3: 2, 9: 3}


def attacks(path):
    """MIDI onsets at exact integer ticks, including independent chip voices."""
    midi = path if isinstance(path, mido.MidiFile) else mido.MidiFile(path)
    assert midi.ticks_per_beat == 480
    conductor, attacks, bends = [], [], 0
    for track in midi.tracks:
        tick = 0
        for m in track:
            tick += m.time
            if m.type == 'set_tempo':
                conductor.append((tick, m.tempo))
            elif m.type == 'pitchwheel':
                bends += 1
            elif m.type == 'note_on' and m.velocity:
                attacks.append((tick, m.channel, m.note))
    tempo, previous, us = 500000, 0, 0
    changes = []
    for t, value in conductor:
        us += (t-previous)*tempo
        changes.append((t, us, value))
        previous, tempo = t, value
    assert changes and changes[0][0] == 0
    clock = dict()
    for tick, _, _ in attacks:
        t, start, step = next(c for c in reversed(changes) if c[0] <= tick)
        clock[tick] = (start+(tick-t)*step)/480e6
    return sorted(attacks), clock, bends, [us/480e6 for _,us,_ in changes]


def timing(deltas, changes):
    """Align the player at tempo changes, leaving the recordings unaltered.

    The CGB schedules commands in whole frames. Losing the fractional part
    at a tempo change can add a small fixed offset to following notes.
    """
    # The fractional remainder survives until a tempo write. Estimate one
    # offset over each such interval. A running median over short windows
    # can instead follow harmless variations at individual note boundaries.
    points = [[0, 0]]
    for t, end in zip(changes, changes[1:]+[float('inf')]):
        values = [error for note,error in deltas if t <= note < end]
        if not values:
            continue
        ms = max(0, round(1000*(float(np.median(values))-FRAME/2)))
        if abs(ms-points[-1][1]) >= 4:
            if t-.10 > points[-1][0]:
                points.append([round(t-.10, 3), points[-1][1]])
            points.append([round(t+.10, 3), ms])
    times, errors = np.asarray(deltas).T
    remaining = errors-FRAME/2-np.interp(times, *np.asarray(points).T)/1000
    assert abs(remaining).max() < FRAME
    return points if len(points)>1 else [], round(float(abs(remaining).max())*1000,1)


def guitar_phrases(title,path,current,when,data):
    """Guard the pitch shapes and octave doubles, in addition to onsets."""
    attacks=set(current)
    if title=='Rocket-Boss':
        # During the stopped guitar break the bright upper pick follows
        # the lower one by 2 or 3 ticks. All hundred pairs should sound.
        low=[(t,k) for t,ch,k in current if ch in (0,5) and 41280<=t<48960]
        assert len(low)==100
        for t,k in low:
            assert any((t+i,2,k+12) in attacks for i in (2,3)),(title,t,k)
        return
    curves=[]
    tick=0
    for m in mido.MidiFile(path).tracks[0]:
        tick+=m.time
        if m.type=='pitchwheel':
            curves.append((tick,m.channel,m.pitch*24/8192))
    if title=='Rocket-Admins':
        length=data[:,5]
        swept=np.flatnonzero(np.r_[True,length[:-1]<=1] & (length>0) & ((data[:,-1]&7)!=0))
        parts=((41760,41940,64),(41940,42180,56),(42180,42240,46),(49440,49920,81))
        assert len(swept)==len(parts)
        for i,(t,end,k) in zip(swept,parts):
            assert abs(data[i,1]/44100-when[t])<.021
            assert (t,2,k) in attacks
            # The first three attacks have muted octave doubles. The
            # final dive is deliberately exposed on the lead string.
            for ch in ((2,5) if t<49440 else (2,)):
                assert (t,ch,k+(12 if ch==5 else 0)) in attacks
                assert any(t<=dt<end and channel==ch and abs(p)>.4
                           for dt,channel,p in curves),(title,t,ch)
        assert min(p for dt,ch,p in curves if ch==2 and 49440<=dt<49920)<-10
    if title=='Leaders-Last-Stand':
        # Read pulse 1 directly for the rising C4 figure. Tick 78720
        # resets the wheel before the new C5 instead of bending it too.
        bends=[(t,v) for t,ch,v in curves if ch==0 and 78480<=t<=78720]
        assert len(bends)==12 and bends[-1]==(78720,0)
        assert (78480,0,60) in attacks and (78720,0,72) in attacks
        for i,(tick,amount) in enumerate(bends[:-1]):
            reg=data[3678+i,3]
            pitch=69+12*log2(131072/(2048-reg)/440)
            assert abs(60+amount-pitch)<.002
            assert abs((tick-78480)*.376711/480-i*FRAME)<.0004


def verify(title, trace, bank, rom, out):
    base = library('music')/'Source'/(title+'.mid')
    if title in ensemble_yambera.ARRANGEMENTS:
        base = ensemble_yambera.source(title)
    elif title == 'Dive':
        from trainer_score import Program, score
        base = score(title, Program(dict(CUES)[title], base.parent), True)
    src, clock, _, changes_at = attacks(base)
    current, when, wheel, arranged_at = attacks(out/'cart'/(title+'.mid'))
    assert changes_at == arranged_at
    # Unisons may share a destination voice. The wave part may move an
    # octave for bass range. Percussion can move between kit pieces.
    key = lambda t, ch, k: (t, -1 if ch == 9 else k%12)
    missing = {key(*i) for i in src} - {key(*i) for i in current}
    assert not missing, (title, missing)
    assert all(clock[t] == when[t] for t in clock), title

    data = np.loadtxt(trace/(title+'.log'), dtype=np.int64)
    assert data.shape[1] == 47 and np.all(np.diff(data[:, 0]) == 1)
    if title in ('Rocket-Admins','Rocket-Boss','Leaders-Last-Stand'):
        guitar_phrases(title,out/'cart'/(title+'.mid'),current,when,data)
    if title=='Heal':
        # Verify each of the five eight-frame glissandi directly from
        # pulse 1. One wheel reset follows each descent.
        mid=mido.MidiFile(out/'cart'/'Heal.mid')
        bends=[m.pitch*24/8192 for m in mid.tracks[0] if m.type=='pitchwheel']
        keys=[k for _,ch,k in current if ch==1]
        assert len(bends)==45 and len(keys)==5
        for i,(frame,drop) in enumerate(zip((13,27,40,81,108),(0,12,24,0,0))):
            for j,reg in enumerate(data[frame:frame+8,3]):
                pitch=69+12*log2(131072/(2048-reg)/440)-drop
                assert abs(keys[i]+bends[9*i+j]-pitch)<.002
            assert bends[9*i+8]==0
    # A rare long slide can finish after its next frame boundary. The
    # recorder independently checks every output sample against CPU time.
    late = data[:, 1]/44100-data[:, 0]*FRAME
    assert -.00005 < late.min() and late.max() < 2*FRAME and abs(late[-1]) < .00005
    gap, aligned, ranges = [], [], []
    noise = changes = shakes = sweeps = 0
    for ch in range(4):
        voice = [(t,k) for t,c,k in src if PULSE[c] == ch]
        addr, frequency, pitch, length, _ = data[:, 2+5*ch:7+5*ch].T
        grace = None
        attacks_now = np.r_[True, length[:-1] <= 1] & (length > 0)
        if title == 'Four-Island' and ch == 1:
            # Pulse 2's four-note chromatic pickup uses one-tick notes.
            # The F sharp sounds for one video frame even though its length
            # rounds to zero. Check its changed pointer and encoded note.
            grace, = np.flatnonzero((length == 0) & np.r_[False, np.diff(addr) != 0])
            assert pitch[grace] == 7 and rom[bank*0x4000+addr[grace]%0x4000-1] == 0x70
            attacks_now[grace] = True
        triggers = np.flatnonzero(attacks_now)
        rows = []
        for i in triggers:
            # The post-command address points just past the packed
            # pitch/length byte. Pitch zero denotes a timed rest.
            command = rom[bank*0x4000 + addr[i]%0x4000-1]
            # A few map scores prime the pitch with an expressly silent
            # envelope at entry or on each return to the top of the loop.
            unvoiced = title in ('Tangelo-Jungle','Mikan-Island','Route-53',
                      'Route-53-Night','Meet-Tracey','Meet-Cross','Crystal-Cave') and ch<3 and data[i,23+6*ch]==0
            if command >> 4 and not unvoiced:
                rows.append((i, (command>>4)-1))
        if title == 'Prima-Theme' and ch in (0, 2):
            # A zero-volume tick sets the hardware state in these channels.
            assert rows[0][0] == 0 and data[0, 23+6*ch] == 0
            rows = rows[1:]
        assert len(rows) >= len(voice), (title,ch)
        duty = None
        for (t,k), (i, raw) in zip(voice, rows):
            start = data[i,1]/44100
            gap.append((clock[t], clock[t]-start))
            # A zero-length command still occupies one interrupt. Pulse 2
            # then stays a frame behind the other voices. Keep that raw
            # offset in the drift report, but align it for the tempo audit.
            extra = FRAME if grace is not None and i > grace else 0
            aligned.append((clock[t], clock[t]-start+extra))
            ranges.append((start, start+max(1,length[i])*FRAME))
            if ch == 3:
                noise += 1
                continue
            # Kanto Trainer and Wild Victory transpose the encoded note.
            # Sweeps/slides can already have altered the frequency register.
            heard = round(69+12*log2(131072/max(1,2048-frequency[i])/440))
            assert k%12 in (raw, heard%12), (title, ch, i, k, raw, heard)
            if ch in (0,1):
                color, env, extent, delay = data[i,22+6*ch:26+6*ch]
                changes += int(duty is not None and duty != color)
                duty = color
                shakes += int(extent and length[i] >= delay+23)
                sweeps += int(ch == 0 and data[i,-1]&7 != 0)
    assert len(gap) == len(src)
    # Largest case is the eight consecutive tempo changes in Orange Gym.
    floor, peak = min(g for _,g in gap), max(g for _,g in gap)
    assert floor >= -2*FRAME and peak < 6*FRAME, (title, floor, peak)
    breaks = []
    last = 0.
    for begin, end in sorted(ranges):
        if begin-last > .075:
            breaks.append((last,begin-last))
        last = max(last, end)
    assert sweeps == {'Red':7, 'Rocket-Admins':4, 'Rocket-Boss':18, 'Poke-Mart':6}.get(title, 0)
    anchors, residual = timing(aligned, changes_at)
    voices=sorted({PULSE[channel] for _,channel,_ in src})
    return dict(source=len(src), drums=noise, voices=voices, duties=changes, vibrato=shakes,
                sweeps=sweeps, wheel=wheel, rests=len(breaks),
                longest=round(max((d for _,d in breaks),default=0),3),
                drift=round(1000*max(peak,-floor),1), anchors=anchors, residual=residual,
                midi=sha256((out/'cart'/(title+'.mid')).read_bytes()).hexdigest())


def main():
    parser = ArgumentParser(description=__doc__)
    from ensemble_gbc import default_source
    parser.add_argument('--rom', type=Path, default=default_source()/'pokeiw.gbc')
    parser.add_argument('--trace', type=Path, default=ROOT/'build/islesound/originals')
    parser.add_argument('--out', type=Path, default=ROOT/'build/islesound/music')
    parser.add_argument('--folder', type=Path, default=library('preview')/'Music/Arranged')
    parser.add_argument('--write', action='store_true')
    args = parser.parse_args()
    rom = args.rom.read_bytes()
    banks = {}
    for row in (args.trace/'capture.log').read_text().splitlines():
        name, idx, entry, addr, samples, _, _ = row.split()
        assert int(samples)*4 == (args.trace/(name+'.raw')).stat().st_size
        bank, pos = (int(v,16) for v in addr.split(':'))
        assert 0x4000 <= pos < 0x8000 and bank*0x4000 < len(rom)
        banks[name] = bank
    assert list(banks) == [title for title,_ in CUES]
    rows = {title:verify(title, args.trace, bank, rom, args.out) for title,bank in banks.items()}
    total = sum(row['source'] for row in rows.values())
    noise = sum(row['drums'] for row in rows.values())
    assert (total,noise) == (76420,20661)
    assert (rows['Yambera']['source'], rows['Yambera']['drums']) == (724,100)
    assert (rows['Yambera-Night']['source'], rows['Yambera-Night']['drums']) == (508,60)
    assert (rows['Raticate-Radio']['source'],rows['Raticate-Radio']['drums']) == (1923,573)
    for title in ('Route-55','Pinkan-Island'):
        day, night = rows[title], rows[title+'-Night']
        assert night['drums'] == 0 and day['drums'] > 0
        assert day['source']-day['drums'] == night['source']
    assert (rows['Dive']['source'],rows['Dive']['drums']) == (1031,277)
    assert (rows['Orange-Encounter']['source'],rows['Orange-Encounter']['drums'])==(343,83)
    assert (rows['Leaders-Last-Stand']['source'],rows['Leaders-Last-Stand']['drums'])==(1285,352)
    assert [rows['Medal-'+t]['source'] for t in ('None','Bronze','Silver','Gold','Platinum')] == [34,14,56,61,112]
    assert rows['Buenas-Password']['vibrato']==6 and rows['Buenas-Password']['wheel']>0
    assert rows['Poke-Mart']['sweeps'] == 6 and rows['Poke-Mart']['wheel'] >= 12
    assert rows['Mikan-Island']['wheel'] > 0 and rows['Heal']['wheel'] >= 40
    stars = rows['Falling-Stars']
    assert (stars['source'],stars['drums'],stars['rests']) == (453,0,35)
    print(f'{len(rows)} complete driver traces, {total-noise:,} pitched notes, {noise:,} drum attacks')
    print(f'Peak CGB to MIDI offset {max(r["drift"] for r in rows.values())} ms')
    print(f'Largest measured residual after position mapping {max(r["residual"] for r in rows.values())} ms')
    print(f'{sum(r["sweeps"] for r in rows.values())} pulse sweeps, {sum(r["wheel"] for r in rows.values())} wheel events')
    output = args.folder/'GBC'/'driver.json'
    encoded = json.dumps(rows,separators=(',',':'))+'\n'
    if args.write:
        output.parent.mkdir(exist_ok=True, parents=True)
        output.write_text(encoded)
    else:
        assert output.read_text() == encoded


if __name__ == '__main__':
    main()
