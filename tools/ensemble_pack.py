"""Write a local, editable MIDI + SF2 audition set from the ensemble build."""
from argparse import ArgumentParser
from hashlib import sha256
import json
from pathlib import Path
from library import library
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

from ensemble_scores import ARRANGEMENTS, ROOT, TRACKS, mido, source_score


README = f"""IslandWalker 64
Ensemble edition

Load IslandWalker64.sf2 in your MIDI synthesizer and open a file from MIDI.
Use this soundfont as the only active bank. The program numbers correspond
to the IslandWalker instruments. A General MIDI fallback changes the sound.
Channel 10 uses the percussion bank (128) with program 8 or 16, numbered
from zero. Preserve the program, volume, pan and pitch-wheel messages.
The expressive parts set pitch sensitivity with RPN 0 at the beginning
of their track. Use a synth that supports RPN or set the bending parts
to a 24-semitone range. The sample bank is shared by all {len(TRACKS)} songs.

Each editor MIDI is a type 1 file with separate named parts and a conductor
track at 480 ticks per quarter. Set your sequencer to repeat from loopStart
to loopEnd. Heal, the five Medal scores, Orange-Opening and Orange-Title
play once and have no loop markers.
Players which ignore markers play the introduction and one pass.

Cues.tsv follows Music Room order. All {len(TRACKS)} tracks use the same compact bank.
The ride tracks come from Soaring.mid and IslandWalker's Dive score.
Ho-Oh preserves both tempo passes of the supplied Battle! Ho-Oh MIDI.
For the actual N64 balance, play the Music Room captures. A desktop synth
can interpret the envelopes and stereo mix differently.
"""


def package(source, folder, filename):
    rows = json.loads((folder/'score_details.json').read_bytes())
    assert [r['name'] for r in rows] == list(TRACKS)
    items = {'README.txt': README.encode('ascii'),
             'IslandWalker64.sf2': (folder/'IslandWalker64.sf2').read_bytes()}
    index = ['Room\tCue\tArrangement\tIntro seconds\tLoop seconds\tAttacks']
    for number, row in enumerate(rows, start=1):
        name = row['name']
        assert row['ensemble'] and name in ARRANGEMENTS
        editor = folder/(name+'.mid')
        cart = folder/'cart'/editor.name
        assert sha256(cart.read_bytes()).hexdigest() == row['sha256']
        midi = mido.MidiFile(editor)
        assert midi.type == 1 and midi.ticks_per_beat == 480
        original, _ = source_score(name, source)
        assert midi.tracks[0] == original.tracks[0]
        assert abs(midi.length - (row['introClock']+row['loopClock'])/480e6) < 1e-6
        items['MIDI/'+editor.name] = editor.read_bytes()
        index.append(f'{number}\t{name}\tEnsemble\t{row["introClock"]/480e6:.6f}\t'
                     f'{row["loopClock"]/480e6:.6f}\t{row["notes"]}')
    items['Cues.tsv'] = ('\n'.join(index)+'\n').encode('ascii')
    filename.parent.mkdir(exist_ok=True, parents=True)
    with ZipFile(filename, 'w') as output:
        for path, data in sorted(items.items()):
            entry = ZipInfo(path)  # stable epoch, no host-specific timestamps
            entry.create_system = 3
            entry.external_attr = 0o100644 << 16
            output.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(filename) as check:
        assert check.namelist() == sorted(items)
        for path, data in items.items():
            assert check.read(path) == data
    print(filename, filename.stat().st_size, 'bytes', sha256(filename.read_bytes()).hexdigest())


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, default=library('music'))
    parser.add_argument('--out', type=Path, default=ROOT/'build'/'islesound'/'ensemble')
    parser.add_argument('--zip', type=Path,
                        default=library('preview')/'Music'/'IslandWalker64-Ensemble.zip')
    args = parser.parse_args()
    package(args.source, args.out, args.zip)
