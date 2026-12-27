"""Play IslandWalker's assembled CGB sound driver and make local A/B companions.

Run this offline in WSL with the same local VibeEmu core as the SFX captures.
The uncompressed source, one register trace per cue and all intermediate files
stay under --work. Only the compressed comparisons go into the album.
"""
from argparse import ArgumentParser
from hashlib import sha256
import json
import math
from pathlib import Path
from library import library, use_sdk_packages
import re
from shutil import which
from subprocess import check_output, run, PIPE, DEVNULL
import wave

from audio.score_names import DRIVER_CUES as CUES
from qa_temp import scratch, scratch_env

ROOT = Path(__file__).resolve().parents[1]
use_sdk_packages('synth')
import mido
RATE = 44100
ENCODED = 24000


def default_source():
    """The archived album build contains the Mikan Island score and labels."""
    for folder in (library('build/islesound/mikan/gbc'), Path.home()/'IslandWalker',
                   library('build/iw_src')):
        if (folder/'pokeiw.gbc').is_file() and (folder/'pokeiw.sym').is_file():
            return folder
    return Path.home()/'IslandWalker'


def jobs(captures, source):
    """Look up the entry points by their checked-in assembly labels.

    A later song can shift numeric constants without changing any source
    labels. ensemble_gbc.rs resolves each label in the ROM's pointer table.
    """
    rows = []
    for title, stem in CUES:
        local = ROOT/'art'/'music'/(stem+'.asm')
        path = local if local.is_file() else source/(stem+'.asm')
        text = path.read_text(encoding='utf-8-sig')
        entry = re.search(r'^((?:Music|Sfx)_[A-Za-z0-9_]+):', text, re.M)[1]
        with wave.open(str(recording(captures, title)), 'rb') as wav:
            duration = wav.getnframes()/wav.getframerate()
        rows.append(f'{entry} {title} {math.ceil(duration)+1}\n')
    assert len(set(row.split()[0] for row in rows)) == len(CUES)
    return ''.join(rows)


def recording(path, title):
    for name in (title+'.wav', title+'-Ensemble.wav'):
        wav = path/name
        if wav.is_file():
            return wav
    raise FileNotFoundError(f'No Music Room recording for {title} in {path}')


def capture(work, source, core, track_list):
    # Fail before starting a long capture if the source labels are newer
    # than the assembled image. Early IslandWalker builds omit Mikan.
    symbols = (source/'pokeiw.sym').read_text(encoding='utf-8').split()
    entries = {line.split()[0] for line in track_list.splitlines() if line.strip()}
    missing = entries.difference(symbols)
    if missing:
        raise ValueError(f'{source}/pokeiw.sym lacks {", ".join(sorted(missing))}')
    deps = core/'target'/'release'/'deps'
    rlib = max(deps.glob('libvibe_emu_core-*.rlib'), key=lambda p: p.stat().st_mtime_ns)
    tool = work/'record'
    with scratch('ensemble-gbc-') as tmp:
        env = scratch_env(tmp)
        run([which('rustc') or Path.home()/'.cargo/bin/rustc', '--edition=2021', '-O',
             Path(__file__).with_suffix('.rs'), '-L', 'dependency='+str(deps),
             '--extern', 'vibe_emu_core='+str(rlib), '-o', tool], env=env, check=True)
        (work/'jobs.tsv').write_text(track_list)
        with (work/'capture.log').open('w') as log:
            run([tool, source, work, work/'jobs.tsv'], stdout=log, env=env, check=True)


def levels(pcm):
    # WSL Python 3.10 has audioop. Newer interpreters can use the same
    # NumPy dependency as tools/ensemble.py.
    try:
        import audioop
    except ImportError:
        import numpy as np
        samples = np.frombuffer(pcm, '<i2').astype(float).reshape(-1, 2)
        return (int(np.sqrt(np.mean(samples**2))), int(np.max(np.abs(samples))),
                int(np.sqrt(np.mean(((samples[:, 0]-samples[:, 1])*.5)**2))))
    return audioop.rms(pcm, 2), audioop.max(pcm, 2), audioop.rms(audioop.tomono(pcm, 2, .5, -.5), 2)


def lead_silence(pcm, rate, midi):
    """Capture starts on controller input, before the synth's first attack."""
    import struct
    frames = next(i for i, (left, right) in enumerate(struct.iter_unpack('<hh', pcm))
                  if max(abs(left), abs(right)) > 6)
    # A written upbeat or initial rest belongs to both recordings.
    pickup = 0.
    for msg in mido.MidiFile(midi):
        pickup += msg.time
        if msg.type == 'note_on' and msg.velocity:
            break
    lead = frames/rate-pickup
    # No selection blip or tail from scrolling. The N64 dither is ±1.
    assert .061 < lead < .24 and levels(pcm[:int(.060*rate)*4])[1] <= 2, lead
    return lead


def envelope(pcm, bars=152):
    n = len(pcm)//4
    rms = [levels(pcm[(i*n//bars)*4:((i+1)*n//bars)*4])[0] for i in range(bars)]
    scale = 93/max(1, sorted(rms)[-4])
    return [max(2, min(100, round(v*scale))) for v in rms]


def integrated_lufs(base, path, mono=False):
    # Compare stereo with the dual-mono playback a browser will use.
    chain = 'pan=stereo|c0=c0|c1=c0,' if mono else ''
    args = [base[0], '-hide_banner', '-nostdin', '-nostats', '-i', path,
            '-af', chain+'ebur128=framelog=verbose', '-f', 'null', '-']
    log = run(args, stdout=DEVNULL, stderr=PIPE, text=True, check=True).stderr
    return float(re.findall(r'I:\s*(-?[\d.]+) LUFS', log)[-1])


def encode(title, wav_path, raw_path, dest, ffmpeg, midi):
    with wave.open(str(wav_path), 'rb') as f:
        samples, rate = f.getnframes(), f.getframerate()
        assert rate == 22048 and f.getnchannels() == f.getsampwidth() == 2
        reference = f.readframes(samples)
    lead = lead_silence(reference, rate, midi)
    rms = levels(reference)[0]
    n = round(samples*RATE/rate)
    pad = round(lead*RATE)
    with raw_path.open('rb') as f:
        data = b'\x00'*(pad*4) + f.read((n-pad)*4)
    assert len(data) == 4*n
    source_rms, peak, _ = levels(data)
    assert peak < 32767 and source_rms > 100
    # The CGB DAC power-up transient dephases the channels briefly.
    # Determine stereo from the music, excluding its first 100 ms.
    _, _, side = levels(data[4*(pad + RATE//10):])
    channels = 2 if side else 1
    # Keep every panned part. Give the encoder room for intersample peaks.
    # One constant gain covers the entire performance, including its rests.
    # Yambera's peak is the DAC startup at 5 ms, nearly twice the
    # loudest attack. Keep the transient and check decoded peaks below.
    ceiling = 28500 if title in ('Yambera', 'Yambera-Night') else 24900
    gain = min(rms/source_rms, ceiling/peak)
    output = dest/(title+'.mp3')
    base = [ffmpeg, '-hide_banner', '-loglevel', 'error', '-nostdin']
    filters = ('pan=mono|c0=0.5*c0+0.5*c1,' if channels == 1 else '') + f'volume={gain:.9f}'
    run(base + ['-f', 's16le', '-ar', str(RATE), '-ac', '2', '-i', '-',
                '-af', filters, '-ar', str(ENCODED), '-ac', str(channels),
                '-codec:a', 'libmp3lame', '-b:a', ('64k' if channels == 2 else '48k'),
                '-write_xing', '1', '-map_metadata', '-1', '-y', output],
        input=data, check=True)
    # Check the actual MP3 including priming/padding metadata and seek length.
    duplicate = ['-af', 'pan=stereo|c0=c0|c1=c0'] if channels == 1 else []
    decoded = check_output(base + ['-i', output] + duplicate + ['-f', 's16le', '-ac', '2', '-'])
    # LAME can retain up to 47 additional end samples where the last
    # MPEG-2 frame is almost empty (e.g. the Legendary Birds capture).
    extra = len(decoded)//4 - n*ENCODED/RATE
    assert -1.5 <= extra <= 48, (title, extra)
    loudness, high, stereo = levels(decoded)
    assert high < 32767 and .5 < loudness/rms < 1.14, (title, high, loudness, rms)
    assert not side or stereo > 15, title
    assert levels(decoded[:round((lead-.02)*ENCODED)*4])[1] <= 4, title
    # Player trim affects audition only. Keep both recordings uncompressed
    # in dynamics and attenuate the louder side at playback.
    delta = round(integrated_lufs(base, wav_path) -
                  integrated_lufs(base, output, channels == 1), 1)
    assert abs(delta) < 7, (title, delta)
    print(f'{title:<20} {channels}ch  offset {lead:5.3f}s  delta {delta:4.1f} LU'
          f'  peak {high:5}  {output.stat().st_size:7} B', flush=True)
    return dict(channels=channels, offset=round(lead, 5), samples=len(decoded)//4,
                loudnessDelta=delta,
                envelope=envelope(decoded), n64=sha256(wav_path.read_bytes()).hexdigest(),
                gbc=sha256(output.read_bytes()).hexdigest())


def main():
    parser = ArgumentParser(description=__doc__)
    home = Path.home()
    album = library('preview')/'Music'/'Arranged'
    parser.add_argument('--source', type=Path, default=default_source())
    parser.add_argument('--core', type=Path, default=home/'vibeemu')
    parser.add_argument('--work', type=Path, default=ROOT/'build'/'islesound'/'originals')
    parser.add_argument('--asm', type=Path, default=library('music')/'Source')
    parser.add_argument('--captures', type=Path, default=album)
    parser.add_argument('--album', type=Path, default=album)
    parser.add_argument('--scores', type=Path, default=ROOT/'filesystem')
    parser.add_argument('--reuse', action='store_true', help='Use uncompressed .raw files already in --work')
    parser.add_argument('--ffmpeg', default='ffmpeg')
    parser.add_argument('titles', nargs='*', help='Trial encodes from --reuse. No album index is written.')
    args = parser.parse_args()
    tracks = args.titles or [title for title, _ in CUES]
    if args.titles and (not args.reuse or not set(tracks) <= {title for title, _ in CUES}):
        parser.error('Partial checks need --reuse and valid titles')
    work = args.work.resolve()
    work.mkdir(parents=True, exist_ok=True)
    dest = args.album/'GBC'
    dest.mkdir(parents=True, exist_ok=True)
    if not args.reuse:
        capture(work, args.source.resolve(), args.core.resolve(), jobs(args.captures, args.asm))
    rows = {}
    for title in tracks:
        rows[title] = encode(title, recording(args.captures, title), work/(title+'.raw'),
                             dest, args.ffmpeg, args.scores/(title+'.mid'))
    size = sum((dest/(title+'.mp3')).stat().st_size for title in tracks)
    assert size < 40*1024*1024  # Separate browser album only. No MP3s on the cartridge.
    print(f'{len(tracks)} CGB recordings, {size:,} B, {sum(v["channels"]==2 for v in rows.values())} stereo')
    if not args.titles:
        (dest/'tracks.json').write_text(json.dumps(rows, separators=(',', ':'))+'\n')


if __name__ == '__main__':
    main()
