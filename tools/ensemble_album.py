"""Generate the offline Music Room player from the complete N64 captures."""
from argparse import ArgumentParser
import hashlib
import json
from pathlib import Path
from library import library
import wave

import numpy as np

from ensemble_scores import ARRANGEMENTS, ROOT, TRACKS, mido
from audio.score_names import DRIVER_CUES

DEST = library('preview')/'Music'/'Arranged'
GROUPS = (
    ('Island', 1, 7),
    ('Encounters', 8, 15),
    ('Leaders', 16, 23),
    ('Rivals', 24, 33),
    ('Legends', 34, 37),
    ('Fanfares', 38, 41),
    ('Island', 42, 55),
    ('Encounters', 56, 58),
    ('Fanfares', 59, 59),
    ('Island', 60, 60),
    ('Fanfares', 61, 65),
    ('Encounters', 66, 66),
    ('Leaders', 67, 67),
    ('Rides', 68, 69),
    ('Island', 70, 78),
    ('Encounters', 79, 81),
    ('Island', 82, 82),
    ('Rides', 83, 83),
    ('Legends', 84, 84),
    ('Island', 85, 86),
)

# Seconds on the Music Room timeline. Windows include the approach and
# the reply so a bend or a stop can be judged against the surrounding line.
PASSAGES = {
    'Valencia-Island': [(8, 13, 'Flute entrance'), (23, 27, 'High answer')],
    'Route-49': [(0, 4, 'Offbeat rests'), (23, 28, 'Change of colour')],
    'Route-49-Night': [(17, 22, 'Plucked reply'), (55, 60, 'Three breaks')],
    'Ivy-Intro': [(8, 13, 'Rising run'), (23, 28, 'Pulse duet')],
    'Mom': [(0, 4, 'Opening call')],
    'Ivy-Lab': [(7, 11, 'Bass answer'), (17, 21, 'Long flute notes')],
    'Ivy-Tour': [(3, 7, 'Snare replies')],
    'Wild-Battle': [(1, 5, 'Opening run'), (33, 38, 'Held strings')],
    'Wild-Battle-Night': [(1, 5, 'Opening run'), (35, 40, 'Flute response')],
    'Wild-Battle-High': [(1, 5, 'Opening run'), (31, 36, 'Horn response')],
    'Prima-Theme': [(0, 4, 'Long pickup'), (16, 20, 'Pulse exchange')],
    'Prima-After': [(0, 4, 'Drum pickup'), (15, 19, 'Pulse exchange')],
    'Orange-Trainer': [(25, 29, 'Brass entrance'), (39, 44, 'Long answer')],
    'Orange-Gym': [(0, 4, 'Slowing pickup'), (17, 22, 'Counterpoint')],
    'Cross': [(2, 6, 'First reply'), (55, 60, 'Sustained lead')],
    'Kanto-Leader': [(43, 47, 'Short stops'), (53, 57, 'Upper brass')],
    'Elite-Four': [(30, 34, 'Held melody'), (58, 62, 'Clipped reply')],
    'Kanto-Trainer': [(8, 12, 'Syncopated hits'), (46, 50, 'Melody change')],
    'Red': [(22, 25, 'High sweep'), (31, 36, 'Second dive'), (41, 45, 'Half time')],
    'Drake-Champion': [(0, 5, 'Opening stabs'), (25, 29, 'Pan entrance')],
    'Geeta': [(8, 12, 'Drop and run'), (31, 35, 'Second stop')],
    'Kukui': [(9, 13, 'Four-beat break'), (29, 33, 'Band return')],
    'Blue': [(4, 8, 'Descending runs')],
    'Team-Rocket': [(23, 27, 'Duty change'), (41, 45, 'Guitar response')],
    'Rocket-Admins': [(26, 30, 'Three sweeps'), (31, 34, 'Guitar dive'), (43, 46, 'Bass slides')],
    'Rocket-Boss': [(57, 62, 'Guitar stops'), (64, 69, 'Low riff')],
    'Tracey': [(45, 50, 'Flute exchange'), (51, 55, 'Held reply')],
    'Lawrence': [(9, 14, 'Fast retorts'), (48, 53, 'Brass sustain')],
    'Green-Tower': [(11, 15, 'Chromatic run'), (56, 60, 'Lead guitar')],
    'Sevii-Trainer': [(9, 13, 'Chromatic run'), (62, 66, 'High answer')],
    'Imakuni': [(0, 4, 'Percussion calls'), (36, 40, 'Long note')],
    'Tournament-Final': [(0, 5, 'Sliding bass'), (23, 27, 'Lead response')],
    'Blue-and-Red': [(0, 4, 'Two-note pickup'), (11, 15, 'Offbeat chords')],
    'Wild-Mega': [(12, 16, 'Guitar dive'), (69, 73, 'Lead return')],
    'Suicune': [(15, 19, 'Rising answer')],
    'Legendary-Birds': [(2, 6, 'Short calls'), (37, 41, 'String break')],
    'Eon-Duo': [(51, 55, 'Duet'), (88, 92, 'Second break')],
    'Trainer-Victory': [(1, 5, 'Offbeat replies'), (11, 15, 'Brass cadence')],
    'Leader-Victory': [(2, 6, 'Opening exchange'), (35, 39, 'Cadence')],
    'Wild-Victory': [(0, 4, 'High pickup')],
    'Evolution': [(0, 4, 'Four pulses')],
    'Falling-Stars': [(0, 6, 'Opening chimes'), (54, 60, 'High reply'), (121, 129, 'Low B pedal')],
    'Tangelo-Island': [(0, 6, 'Descending pickup'), (19, 25, 'Flute answer'), (34, 40, 'Piano bridge')],
    'Pokemon-Center': [(0, 5, 'Welcome chime'), (15, 21, 'Steel pans')],
    'Poke-Mart': [(0, 6, 'Six chirps and the spill'), (28, 34, 'Guitar break')],
    'Altering-Cave': [(0, 6, 'Half-beat echo'), (41, 48, 'Flute entry'), (230, 236, 'Cycles meet')],
    'Route-50': [(0, 5, 'Four-note pickup'), (29, 35, 'Guitar answer'), (48, 54, 'High pulse')],
    'Route-50-Night': [(0, 5, 'Nylon pickup'), (11, 17, 'Flute response'), (53, 59, 'High pulse')],
    'Tangelo-Jungle': [(0, 6, 'Bird calls'), (15, 21, 'Hand drums'), (45, 52, 'Rising bass')],
    'Mikan-Island': [(6, 11, 'Half-step slide'), (15, 21, 'Pans take over'), (60, 65, 'Slide reprise')],
    'Mikan-Thicket': [(0, 6, 'Harp and strings'), (15, 20, 'High solo'), (57, 64, 'Voices trade places')],
    'Mikan-Gym': [(0, 6, 'Brass pickup'), (31, 37, 'Staircase and turnaround')],
    'Mikan-Ranch': [(0, 6, 'Two pulses in three'), (30, 36, 'Bowed reply'), (57, 63, 'Return home')],
    'Route-53': [(0, 6, 'Drum roll'), (22, 28, 'Guitar solo'), (35, 40, 'Six-note figure')],
    'Route-53-Night': [(0, 6, 'Drumless pickup'), (23, 29, 'Flute solo'), (40, 45, 'Six-note figure')],
    'Rocket-Overture': [(0, 5, 'Opening octaves'), (18, 24, 'Electric sustain'), (36, 41, 'Descending run')],
    'Meet-Tracey': [(0, 6, 'Percussion pickup'), (28, 34, 'Rising strings'), (54, 59, 'Flute reply')],
    'Meet-Cross': [(0, 6, 'Electric entrance'), (14, 20, 'Upper line')],
    'Heal': [(0, 2.6, 'Five short slides')],
    'Buenas-Password': [(0, 5, 'Drum pickup'), (6, 11, 'Pan takes the lead'),
                        (13, 18, 'Brass answer'), (21, 27, 'Bridge')],
    'Medal-None': [(0, 3.25, 'Marimba descent')],
    'Medal-Bronze': [(0, 1.45, 'Triplet pickup')],
    'Medal-Silver': [(0, 3.5, 'Vibraphone and strings')],
    'Medal-Gold': [(0, 3.6, 'Horn triplets')],
    'Medal-Platinum': [(0, 6.2, 'Roll into the final chord')],
    'Orange-Encounter': [(0, 3, 'Opening call'), (5.4, 8.1, 'Horn and pan response')],
    'Leaders-Last-Stand': [(8, 13, 'First refrain'), (54, 59, 'Guitar breaks'),
                           (60.5, 63.5, 'Octave slide')],
    'Soaring': [(4.5, 10.5, 'Takeoff'), (19, 25, 'Flute runs'), (60, 66, 'Harp and strings')],
    'Dive': [(0, 5, 'Descent'), (31, 37, 'Vibraphone lead'), (52, 58, 'Harp echoes')],
    'Mandarin-North': [(3, 9, 'Flute'), (37, 43, 'Guitar handoff'), (52, 58, 'Vibraphone')],
    'Raticate-Radio': [(3, 9, 'Electric riff'), (40, 46, 'Brass'), (90, 96, 'Guitar solo')],
    'Route-68-South': [(10, 16, 'Tenor pans'), (21, 27, 'Marimba'), (34, 40, 'Brass reply')],
    'Sunburst-Island': [(2, 8, 'Flute'), (18, 24, 'Vibes and pan'), (44, 50, 'Guitar')],
    'Crystal-Cave': [(4, 10, 'Harp and pizzicato'), (22, 28, 'Vibraphone'), (48, 54, 'Music box')],
    'Route-55': [(1, 7, 'Guitar and pans'), (16, 22, 'Flute and marimba'), (29, 35, 'Strings')],
    'Route-55-Night': [(1, 7, 'Harp and vibes'), (19, 25, 'Flute and guitar'), (36, 42, 'Harp return')],
    'Pinkan-Island': [(1, 7, 'Guitar pickup'), (12, 18, 'Marimba and flute'), (28, 34, 'Steel pan')],
    'Pinkan-Island-Night': [(1, 7, 'Nylon guitar'), (12, 18, 'Harp and flute'), (28, 34, 'Vibraphone')],
    'Meet-Looker': [(0, 6, 'Brass'), (13, 19, 'Clean guitar'), (22, 28, 'Pizzicato')],
    'Meet-Yellow': [(0, 6, 'Harp and flute'), (12, 18, 'Trumpets'), (26, 32, 'Piano and vibes')],
    'Four-Island': [(1, 7, 'Pans'), (12, 18, 'Marimba'), (28, 34, 'Guitar and flute')],
    'Magikarp': [(0, 4, 'Pan pickup'), (6, 10, 'Flute reply'), (14, 18, 'Triplet turn')],
    'Skateboard': [(0, 4, 'Pickup'), (9, 14, 'Piano reply'), (20, 26, 'Steel pan and marimba')],
    'Ho-Oh': [(0, 6, 'Shamisen and winds'), (50, 58, 'Koto'), (83, 91, 'Return')],
    'Yambera': [(0, 6, 'Guitar and steel pan'), (60, 66, 'Loop return')],
    'Yambera-Night': [(0, 6, 'Harp and ocarina'), (64, 70, 'Loop return')],
}


def waveform(path):
    """One envelope per capture, binned offline so the browser loads one song."""
    with wave.open(str(path), 'rb') as fp:
        frames = fp.getnframes()
        assert fp.getframerate() == 22048 and fp.getnchannels() == fp.getsampwidth() == 2
        data = np.frombuffer(fp.readframes(frames), '<i2').reshape(frames, 2)
    assert 2*22048 < frames and np.abs(data.astype(np.int32)).max() < 32000
    bars = 152
    ticks = np.linspace(0, frames, bars+1, dtype=np.int32)
    power = np.add.reduceat(np.mean(data.astype(float)**2, axis=1), ticks[:-1])
    amplitudes = np.sqrt(power/np.diff(ticks))
    scale = 93/np.quantile(amplitudes, .98)
    return round(frames/22048, 4), np.clip(np.rint(amplitudes*scale), 2, 100).astype(int).tolist()


def playlist(out, folder):
    rows = json.loads((out/'score_details.json').read_bytes())
    assert [r['name'] for r in rows] == list(TRACKS)
    assert list(PASSAGES) == list(TRACKS)
    captures = json.loads((folder/'GBC'/'tracks.json').read_bytes())
    audit = json.loads((folder/'GBC'/'driver.json').read_bytes())
    # Allow the N64 ride capture while the optional CGB comparison
    # is absent. If a CGB take exists, audit both versions as usual.
    expected = [name for name, _ in DRIVER_CUES if name != 'Skateboard' or name in captures]
    assert list(captures) == list(audit) == expected
    result = []
    for i, row in enumerate(rows, 1):
        name = row['name']
        assert row['ensemble']
        midi = out/'cart'/(name+'.mid')
        assert row['sha256'] == hashlib.sha256(midi.read_bytes()).hexdigest()
        # Show the actual MIDI part names. Duration weights bring out the
        # sustained melody even when another line has more individual notes.
        parts, _ = ARRANGEMENTS[name]
        active, durations = {}, dict.fromkeys(parts, 0.)
        now = 0.
        for msg in mido.MidiFile(midi):
            now += msg.time
            if msg.type == 'note_on' and msg.velocity:
                active[msg.channel, msg.note] = now, msg.velocity
            elif msg.type in ('note_on', 'note_off'):
                at, velocity = active.pop((msg.channel, msg.note))
                durations[msg.channel] += (now-at)*velocity
        assert not active
        bass = 5 if name == 'Soaring' else 3
        ordered = sorted((ch for ch in parts if ch not in (bass, 9)), key=durations.get, reverse=True)
        n64 = folder/(name+'-Ensemble.wav')
        gbc = folder/'GBC'/(name+'.mp3')
        duration, envelope = waveform(n64)
        if name in captures:
            take, checks = captures[name], audit[name]
            assert checks['midi'] == row['sha256']
            assert take['gbc'] == hashlib.sha256(gbc.read_bytes()).hexdigest()
            assert take['n64'] == hashlib.sha256(n64.read_bytes()).hexdigest()
            assert abs(take['samples']/24000-duration) < .0021
            comparison = dict(chip=take['envelope'], voices=checks['voices'],
                              delta=take['loudnessDelta'], offset=take['offset'],
                              drift=checks['anchors'])
        else:
            assert name in ('Soaring', 'Skateboard', 'Ho-Oh')
            comparison = dict(chip=None, delta=0)
        assert all(0 <= a < b < duration for a,b,_ in PASSAGES[name])
        intro, period = row['introClock']/480e6, row['loopClock']/480e6
        tail = duration-intro-period
        # The two ride captures include ten seconds of the repeated section.
        expected_tail = 10 if name in ('Soaring', 'Dive') else 8
        assert (expected_tail < tail < expected_tail + 1.5 if period else 1 < tail < 2.5), name
        section, = [group for group, lo, hi in GROUPS if lo <= i <= hi]
        result.append(dict(id=name, group=section, duration=duration, envelope=envelope,
                           intro=round(intro, 2), loop=round(period, 2),
                           **comparison, cues=PASSAGES[name],
                           parts=[parts[ch][1] for ch in ordered+[bass, 9] if ch in parts]))
    return result


def render(out, folder):
    data = playlist(out, folder)
    template = Path(__file__).with_suffix('.html').read_text(encoding='utf-8')
    contents = json.dumps(data, separators=(',', ':'), ensure_ascii=True).replace('</', '<\\/')
    assert template.count('/*PLAYLIST*/') == 1
    return template.replace('/*PLAYLIST*/', contents).encode('utf-8')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=ROOT/'build'/'islesound'/'music')
    parser.add_argument('--folder', type=Path, default=DEST)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    page = render(args.out, args.folder)
    filename = args.folder/'index.html'
    if args.check:
        assert filename.read_bytes() == page, 'Run tools/ensemble_album.py'
    else:
        filename.write_bytes(page)
    print(f'{len(TRACKS)} Music Room recordings, {len(page):,} bytes in {filename}')
