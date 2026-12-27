"""Audition staged songs with controller input and the actual N64 Music Room.

Run under /usr/bin/python3 in WSL. IW_CORE_DIR overrides core discovery.
No memory patches or alternate music driver. Each capture includes a short
silent cue before the real fade-in. See ensemble_listen.py for loop checks.
"""
import argparse
import ctypes
import hashlib
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import wave

ROOT = Path(__file__).resolve().parents[1]
STAGE = ROOT / 'build' / 'islesound'
sys.path.insert(0, str(ROOT / 'tools'))
from library import use_sdk_packages
use_sdk_packages('synth')
import mido
import n64
from check_rom import contents, assets
from ensemble_scores import ARRANGEMENTS
from music_room import hold, strip
from record import save_picture
from audio.score_names import ONE_SHOTS, TRACKS


def timeline(path):
    song = mido.MidiFile(path)
    now = 0.
    marks = {}
    for msg in song:
        now += msg.time
        if msg.type == 'marker':
            marks[msg.text] = now
    if path.stem in ONE_SHOTS:
        assert not marks and now>0
        return {'loopStart':now,'loopEnd':now}
    assert 0 < marks['loopStart'] < marks['loopEnd'] == now
    return marks


def tap(button):
    hold(7, button)
    hold(6)


def verify_rom(stage, tracks):
    """Check the *packed* MIDI and bank against the files used for timing."""
    rom = (stage/'IslandWalker64.z64').read_bytes()
    toc, _ = contents(rom)
    cart = assets(rom, toc['field.dfs'])
    from score_pages import cartridge_scores
    cart.update(cartridge_scores(cart, TRACKS))
    names = ['IslandWalker64.sf64'] + [title+'.mid' for title in tracks]
    for name in names:
        assert cart[name] == (stage/'filesystem'/name).read_bytes(), 'ROM differs from '+name
    return hashlib.sha256(rom).hexdigest()


def starve_counter(stage):
    """Read the game's cumulative count of empty audio queues, without writes."""
    tools = Path(os.getenv('N64_INST', ROOT/'.sdk/cross/opt/libdragon'))/'bin'
    elf = stage/'build/IslandWalker64.elf'
    symbols = subprocess.check_output([tools/'mips64-elf-nm', elf], text=True)
    address, = re.findall(r'^([0-9a-f]+) b starving$', symbols, re.M)
    offset = int(address, 16) & 0xffffff
    n64.lib.retro_get_memory_data.restype = ctypes.c_void_p
    ram = n64.lib.retro_get_memory_data(2)
    assert ram and offset+4 <= n64.lib.retro_get_memory_size(2) and not offset % 4
    # ParaLLEl exposes native byte order inside each 32-bit word.
    return lambda: ctypes.c_uint32.from_address(ram+offset).value


def capture(stage, output, tracks, extra, watch=False):
    assert n64.memory == 8 and n64.options[b'parallel-n64-gfxplugin'] == b'angrylion'
    rom_hash = verify_rom(stage, tracks)
    print('Cartridge', rom_hash, flush=True)
    output.mkdir(parents=True, exist_ok=True)
    raw = output / 'room.raw'
    n64.start(stage / 'IslandWalker64.z64', raw)
    try:
        hold(182)
        # ParaLLEl allocates RDRAM during the first retro_run.
        starves = starve_counter(stage) if watch else None
        hold(12, 11)  # R at title
        hold(34)
        hold(11, 21)  # C-down in lobby
        header = strip(hold(24), 16, 162, 9, 28)
        refresh, rate = n64.timing()
        assert 22000 < rate < 22100
        row = TRACKS.index('Ivy-Lab')
        marks = set()
        for title in tracks:
            if watch:
                initial = starves()
            target = TRACKS.index(title)
            if row == target:
                tap(5)
                tap(0)
                hold(45)
                row = (row+1) % len(TRACKS)
            for _ in range(abs(target-row)):
                tap(4 if target < row else 5)
            row = target
            # Mute the old song before starting the new one. Confirm
            # automatically unmutes, preserving the complete opening.
            tap(12)
            hold(64)
            midi = stage / 'filesystem' / (title+'.mid')
            timings = timeline(midi)
            start = n64.audio_out.tell()
            tap(0)
            shot = hold(52)
            ident = strip(shot, 20, 190, 34, 50)
            assert ident not in marks and strip(shot, 16, 162, 9, 28) == header
            marks.add(ident)
            save_picture(output / (title+'.png'), shot)
            first = n64.audio_out.tell()
            # Capture a longer repeat of the two ride scores for the Music Room.
            repeat = max(extra, 10.) if title in ('Soaring', 'Dive') else extra
            tail = 1.0 if title in ONE_SHOTS else repeat
            seconds = timings['loopEnd'] + tail + .75
            hold(math.ceil((seconds-1) * refresh))
            stop = n64.audio_out.tell()
            assert (stop-start)/4/rate >= timings['loopEnd']+tail+.22
            assert (first-start)/4/rate > .8
            n64.audio_out.flush()
            with raw.open('rb') as fp, wave.open(str(output/(title+'.wav')), 'wb') as wav:
                fp.seek(start)
                wav.setparams((2, 2, round(rate), 0, 'NONE', ''))
                wav.writeframes(fp.read(stop-start))
            manifest = dict(title=title, number=target+1, display=ident, rom=rom_hash,
                            midi=hashlib.sha256(midi.read_bytes()).hexdigest(),
                            bank=hashlib.sha256((stage/'filesystem'/'IslandWalker64.sf64').read_bytes()).hexdigest(),
                            sampleRate=rate, videoRate=refresh, frames=(stop-start)//4,
                            extra=tail, **timings)
            if watch:
                manifest.update(starvesBefore=initial, starvesAfter=starves())
            (output / (title+'.json')).write_text(json.dumps(manifest, indent=2))
            print(title, round(timings['loopEnd'], 3), 's +', tail, 's, display', ident,
                  'empty audio queues '+str(starves()) if watch else '', flush=True)
    finally:
        n64.finish()


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--stage', type=Path, default=STAGE)
    cli.add_argument('--output', type=Path, help='Parent for the tagged recordings directory')
    cli.add_argument('--tag', default='audition')
    cli.add_argument('--extra', type=float, default=8.)
    cli.add_argument('--watch-starves', action='store_true',
                     help='Read the audio queue counter via the matching build/IslandWalker64.elf')
    cli.add_argument('tracks', nargs='*', help='Cues in Music Room order. Default is every ensemble cue.')
    args = cli.parse_args()
    assert args.tag.isidentifier() and args.extra >= 8.
    tracks = args.tracks or [title for title in TRACKS if title in ARRANGEMENTS]
    if len(tracks) != len(set(tracks)) or not all(title in TRACKS for title in tracks):
        cli.error('Expected distinct Music Room titles')
    capture(args.stage, (args.output or args.stage) / args.tag, tracks, args.extra, args.watch_starves)
