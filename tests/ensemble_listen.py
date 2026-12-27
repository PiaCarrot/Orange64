"""Check and optionally copy Music Room captures to preview/Music/Arranged."""
from argparse import ArgumentParser
from hashlib import sha256
import json
from pathlib import Path
import shutil
import sys
import wave

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from library import library
from ensemble_scores import ARRANGEMENTS, TRACKS, mido
from audio.score_names import ONE_SHOTS


def written_rests(path, rate, first, count):
    """Locate only intervals with no held notes, including the repeat."""
    from math import ceil
    midi = mido.MidiFile(path)
    now = held = 0
    intervals, marks = [], {}
    pickup = off = None
    for msg in midi:
        now += msg.time
        if msg.type == 'marker':
            marks[msg.text] = now
        elif msg.type == 'note_on' and msg.velocity:
            if pickup is None:
                pickup = now
            if not held and off is not None and off < now:
                intervals.append((off, now))
            held += 1
        elif msg.type in ('note_off', 'note_on'):
            held -= 1
            if not held:
                off = now
    assert held == 0 and pickup is not None
    if now > off:
        intervals.append((off, now))
    origin = first - round(rate*pickup)
    assert .061 < origin/rate < .24
    if path.stem in ONE_SHOTS:
        assert not marks
        intro=end=now
        intervals.append((now,count/rate))
    else:
        intro, end = marks['loopStart'], marks['loopEnd']
    period = end-intro
    rest = np.zeros(count, dtype=bool)
    for a, b in intervals:
        # The output can differ from the sample-accurate event by up to
        # one synthesis subdivision at an envelope or MIDI boundary.
        for rep in range(1+ceil(count/(period*rate)) if period else 1):
            if rep and b <= intro:
                continue
            lo = origin + round((max(a, intro if rep else 0)+rep*period)*rate)-64
            hi = origin + round((b+rep*period)*rate)+64
            rest[max(0, lo):hi] = True
    return origin, rest


def matched_take(title, stereo, mono, rate, reference):
    """Match against an earlier capture after aligning the A button press."""
    path = reference/(title+'.wav')
    if not path.exists():
        path = reference/(title+'-Ensemble.wav')
    with wave.open(str(path), 'rb') as w:
        assert w.getnchannels() == w.getsampwidth() == 2 and w.getframerate() == 22048
        old = np.frombuffer(w.readframes(w.getnframes()), '<i2').reshape(-1, 2)
        prior = old.mean(1)

    def alignment(i):
        # Match 8192 samples, allowing +/-4096 for input and buffer phase.
        # A quiet bell decay can have a larger dot product with a nearby
        # loud attack than with itself. Pick a window with signal and
        # normalize every candidate by its own energy before comparing.
        i = max(range(i-rate//2, i+rate//4+1, rate//8),
                key=lambda pos: np.dot(mono[pos:pos+8192],mono[pos:pos+8192]))
        x = mono[i:i+8192]
        y = prior[i-4096:i+12288]
        dot = np.fft.irfft(np.fft.rfft(y) * np.fft.rfft(x, n=len(y)).conjugate())
        power = np.r_[0., np.cumsum(y*y)]
        scale = np.sqrt(np.dot(x,x)*(power[8192:]-power[:-8192]))
        score = dot[:8193]/np.maximum(scale,1.)
        assert score.max()>.80, (title, 'weak timing reference', i, score.max())
        return int(np.argmax(score))-4096

    if title in ONE_SHOTS:
        # Bronze ends after 1.13 s. Anchor both ends in the music so the
        # second window never tries to match a tail of mixer dither.
        last = np.flatnonzero(abs(mono)>32)[-1]
        start = alignment(3*rate//4)
        end = alignment(max(5*rate//4, last-4096))
    else:
        start = alignment(rate*3//2)
        end = alignment(min(len(mono),len(prior))-rate)
    assert abs(start-end) <= 1, (title, 'sample drift', start, end)
    # Ignore the selection latency. Check the remaining take in short
    # windows. A written rest with only dither has no useful correlation.
    first = max(0,-start) if title in ONE_SHOTS else rate
    n = (min(len(mono),len(prior)-start)-first)//4096 * 4096
    x = mono[first:first+n].reshape(-1,4096)
    y = prior[first+start:first+start+n].reshape(-1,4096)
    significant = np.maximum(x.std(1), y.std(1)) > 32
    x, y = x[significant], y[significant]
    similarity = (x*y).sum(1) / np.sqrt((x*x).sum(1)*(y*y).sum(1))
    assert similarity.mean() > .98 and similarity.min() > .60, \
        (title, 'capture mismatch', int(similarity.argmin()), similarity.min(), similarity.mean())
    # A short pop can hide in a highly correlated window. Compare consecutive
    # samples after subtracting the music so drum attacks cancel out.
    jump = 0
    stop = min(len(mono), len(prior)-start)
    for channel in range(2):
        difference = stereo[first:stop,channel]-old[first+start:stop+start,channel]
        jump = max(jump, int(abs(np.diff(difference)).max()))
    assert jump < 2048, (title, 'new transient', jump)
    return dict(startOffset=start, endOffset=end, matchedWindows=len(x),
                residualJump=jump,
                minSimilarity=round(float(similarity.min()),5),
                meanSimilarity=round(float(similarity.mean()),5))


def check(stage, directory, title, rom_hash=None, reference=None):
    meta = json.loads((directory/(title+'.json')).read_text())
    assert meta['title'] == title and meta['number'] == TRACKS.index(title)+1
    if 'rom' in meta and rom_hash:
        assert meta['rom'] == rom_hash, f'{title} was recorded on another ROM'
    if 'starvesBefore' in meta:
        assert meta['starvesBefore'] == meta['starvesAfter'] == 0, \
            (title, 'empty audio queue', meta['starvesBefore'], meta['starvesAfter'])
    for own, filename in [('midi', title+'.mid'), ('bank', 'IslandWalker64.sf64')]:
        assert meta[own] == sha256((stage/'filesystem'/filename).read_bytes()).hexdigest(), \
            f'{title} does not match the current stage {filename}'
    with wave.open(str(directory/(title+'.wav')), 'rb') as w:
        assert w.getnchannels() == 2 and w.getsampwidth() == 2 and w.getnframes() == meta['frames']
        assert w.getframerate() == round(meta['sampleRate'])
        y = np.frombuffer(w.readframes(w.getnframes()), '<i2').reshape(-1, 2).astype(float)
    # n64.timing() gives the physical AI rate. The sequencer uses the
    # integer rate (22047) reported by audio_get_frequency on NTSC.
    rate = int(meta['sampleRate'])
    once = title in ONE_SHOTS
    assert len(y) > (meta['loopEnd']+(1.2 if once else 8.2))*rate and rate == 22047
    peak = int(abs(y).max())
    assert 1000 < peak < 32000, (title, 'peak', peak)
    # The Music Room now starts the selected track at full gain after a
    # silent controller-to-AI delay. Only mixer dither precedes the onset.
    lead = int(np.flatnonzero((abs(y) > 6).any(axis=1))[0])
    origin, rest = written_rests(stage/'filesystem'/(title+'.mid'), rate, lead, len(y))
    assert abs(y[:round(.060*rate)]).max() <= 2, \
        (title, 'unexpected menu or ambient audio', lead)
    # Ignore the selection latency for level measurements, retain the
    # complete WAV for the peak test and musical timing comparisons.
    mono = y.mean(1)
    body = mono[rate//2:]
    rms = int(body.std())
    side = int(np.std(y[:, 1]-y[:, 0]))
    assert 1000 < rms < 5300 and side > 110, (title, rms, side)
    windows = np.lib.stride_tricks.sliding_window_view(body, rate//4)[::rate//16]
    pause = np.lib.stride_tricks.sliding_window_view(rest[rate//2:], rate//4)[::rate//16]
    floor = int(windows.std(1)[pause.mean(1)<.5].min())
    assert floor > 150, (title, 'quiet quarter second', floor)
    # An unplayed AI buffer is much shorter than a musical rest. Check
    # directly for repeated samples and zero-filled sections as well.
    edges = np.flatnonzero(np.r_[True, np.any(y[lead+1:] != y[lead:-1], axis=1), True])
    runs = np.diff(edges)
    for i in np.flatnonzero(runs >= 64):
        section = slice(lead+edges[i], lead+edges[i+1])
        assert rest[section].all() and abs(y[section]).max()<=2, \
            (title, 'unwritten hold', section.start/rate, section.stop/rate)
    frozen = int(runs[runs<64].max())
    assert frozen < 64, (title, 'repeated stereo samples', frozen)
    expected = round((meta['loopEnd']-meta['loopStart'])*rate)
    assert (expected==0) == once
    if once:
        # The fanfare must finish without another attack, even though
        # the Music Room keeps requesting it on every subsequent frame.
        tail=origin+round((meta['loopEnd']+.55)*rate)
        assert tail < len(y)-rate//2 and abs(y[tail:]).max()<=2
    # Match six separate seconds of the repeated phrase. Voice envelopes,
    # echo and stereo pair alignment continue through a repeat.
    matches = []
    for second in range(1, 1 if once else 7):
        a = round((meta['loopStart']+.18+second)*rate)
        b = a+expected
        template = mono[a:a+rate]
        assert len(mono) >= b+rate+5
        match, delta = max((np.corrcoef(template, mono[b+j:b+j+rate])[0, 1], j)
                           for j in range(-5, 6))
        assert match > .90 and abs(delta) <= 2, (title, second, match, delta)
        matches.append((match, delta))
    minimum = round(min((x for x, d in matches),default=1.), 5)
    error = max((abs(d) for x, d in matches),default=0)
    print(f'{title:20s} {len(y)/rate:6.2f}s  peak {peak:5d}  RMS {rms:4d}  '
          f'floor {floor:4d}  stereo {side:4d}  match {minimum:.4f} ±{error}')
    result = dict(peak=peak, rms=rms, floor=floor, side=side, repeated=frozen, lead=lead,
                  periodSamples=expected, correlation=minimum, maxError=error,
                  origin=origin, silentRuns=int((runs>=64).sum()))
    if 'starvesAfter' in meta:
        result['emptyQueues'] = meta['starvesAfter']
    if reference:
        result.update(matched_take(title, y, mono, rate, reference))
    return result


def main():
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('--stage', type=Path, default=ROOT/'build'/'islesound')
    cli.add_argument('--output', type=Path, help='Parent of the tagged recordings directory')
    cli.add_argument('--tag', default='audition')
    cli.add_argument('--preview', action='store_true')
    cli.add_argument('--compare', type=Path, help='Compare with a previous Music Room capture directory')
    cli.add_argument('tracks', nargs='*')
    args = cli.parse_args()
    assert args.tag.isidentifier()
    directory = (args.output or args.stage) / args.tag
    titles = args.tracks or list(ARRANGEMENTS)
    assert all(title in TRACKS for title in titles)
    rom = args.stage/'IslandWalker64.z64'
    digest = sha256(rom.read_bytes()).hexdigest() if rom.is_file() else None
    stats = {title: check(args.stage, directory, title, digest, args.compare) for title in titles}
    (directory/'quality.json').write_text(json.dumps(stats, indent=2))
    if all('emptyQueues' in stats[title] for title in titles):
        print(f'All {len(titles)} captures completed with zero empty audio queues')
    if args.compare:
        drift = max(abs(row['startOffset']-row['endOffset']) for row in stats.values())
        print(f"Compared {sum(row['matchedWindows'] for row in stats.values())} windows. "
              f"Maximum drift {drift} samples.")
    if args.preview:
        out = library('preview')/'Music'/'Arranged'
        out.mkdir(parents=True, exist_ok=True)
        for title in titles:
            filename = title+'-Ensemble.wav'
            shutil.copyfile(directory/(title+'.wav'), out/filename)
            if title in ('Route-49-Night','Orange-Gym'):
                shutil.copyfile(out/filename, out.parent/filename)
            elif title in ('Soaring', 'Dive'):
                shutil.copyfile(out/filename, out.parent/(title+'-N64.wav'))


if __name__ == '__main__':
    main()
