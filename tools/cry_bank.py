"""Build the N64 cry bank from the original files in art/cries.

    python3 tools/cry_bank.py --preview WINGULL
    python3 tools/cry_bank.py --preview 254 --recording example.wav --codec ded
    python3 tools/cry_bank.py --check

See docs/legacy-cries.md for the input index and cartridge format.
"""
import argparse
import csv
import io
import math
import os
import re
import shutil
import subprocess
import sys
import wave
from array import array
from concurrent.futures import ProcessPoolExecutor
from hashlib import sha256
from pathlib import Path
from struct import pack, pack_into, unpack_from
from tempfile import TemporaryDirectory
from typing import NamedTuple
from zipfile import ZipFile

from audio import cry_ded
from qa_temp import scratch, scratch_env

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ROOT/'art/cries'
INDEX = SOURCES/'index.csv'
CACHE = ROOT/'build/cry-cache'
RATE = 22050
DED_RATES = (10512, 13379, 16000, RATE)
TARGET = 3920


class Cry(NamedTuple):
    id: int
    species: str
    national: int
    file: str
    codec: str


def read_index(path):
    entries = {}
    with path.open(encoding='utf-8-sig', newline='') as f:
        rows = csv.DictReader(f)
        if rows.fieldnames != list(Cry._fields):
            raise ValueError(f'{path} needs columns {", ".join(Cry._fields)}')
        for row in rows:
            if None in row or not all(row.values()):
                raise ValueError(f'{path} row {rows.line_num} has missing or extra fields')
            cry = Cry(int(row['id']), row['species'], int(row['national']), row['file'], row['codec'])
            file = Path(cry.file)
            if (cry.id in entries or not 0 < cry.id <= 65535 or not 0 < cry.national <= 65535
                    or cry.codec not in ('ded', 'ima') or file.is_absolute() or '..' in file.parts
                    or ':' in cry.file or '\\' in cry.file or file.suffix.lower() not in ('.ogg', '.wav')):
                raise ValueError(f'{path} row {rows.line_num} is invalid or repeated: {cry}')
            entries[cry.id] = cry
    return dict(sorted(entries.items()))


CRIES = read_index(INDEX)
NATIONAL = {i: c.national for i, c in CRIES.items()}
# Keep the original Gen I-V mapping used by the model authoring tools
# independent of which codec or file a contributor assigns to a cry.
SPECIES = {i: dex for i, dex in NATIONAL.items() if dex <= 649}
DIRECTORY = 16*(1+max(CRIES))


def check_roster():
    text = (ROOT/'src/battle_data_ids.inc').read_text(encoding='utf-8')
    count = int(re.search(r'BD_NUM_DEX_POKEMON\s*=\s*(\d+)', text)[1])
    roster = text.split('BD_NO_SPECIES = 0,')[1].split('};')[0]
    names = {int(i): s for s, i in re.findall(r'BD_(\w+)\s*=\s*(\d+),', roster)}
    if list(CRIES) != list(range(1, count+1)):
        raise ValueError(f'{INDEX} must contain exactly one row per base ID from 1 to {count}')
    for i, entry in CRIES.items():
        if names[i] != entry.species:
            raise ValueError(f'Cry {i} should be {names[i]}, found {entry.species}')


def decode(raw, codec):
    """Read the original recording once. Preserve native rates for DED."""
    # Use the Vorbis end granule to discard trailing decoder padding.
    # The archive labels Meltan and Melmetal as OGG, but both are MP3.
    mp3 = raw.startswith(b'\xff\xfb') and b'Xing' in raw[:64]
    if raw.startswith(b'OggS'):
        frequency = unpack_from('<I', raw, raw.index(b'\x01vorbis')+12)[0]
        granule = unpack_from('<Q', raw, raw.rindex(b'OggS')+6)[0]
    elif raw.startswith(b'RIFF') and raw[8:12] == b'WAVE':
        with wave.open(io.BytesIO(raw)) as wav:
            frequency, granule = wav.getframerate(), wav.getnframes()
    elif mp3:
        frequency, granule = RATE, 0
    else:
        raise ValueError('Expected a PCM WAV or Vorbis OGG recording')
    if not frequency or granule > 30*frequency:
        raise ValueError('Invalid recording rate or duration')
    rate = RATE if codec == 'ima' else next(hz for hz in DED_RATES if hz >= min(frequency, RATE))
    command = [
        'ffmpeg','-nostdin','-hide_banner','-v','error','-threads','1',
        '-filter_threads','1','-cpuflags','0','-fflags','+bitexact',
        '-flags','+bitexact','-i','pipe:0','-map','0:a:0','-ac','1',
        '-ar',str(rate),'-f','f32le','pipe:1',
    ]
    if mp3:
        # FFmpeg needs a seekable input for precise Xing padding removal.
        with scratch("cry-mp3-") as tmp:
            path = Path(tmp)/'cry.mp3'
            path.write_bytes(raw)
            command[command.index('pipe:0')] = str(path)
            pcm = subprocess.run(command, stdout=subprocess.PIPE, env=scratch_env(tmp), check=True).stdout
        granule = len(pcm)//4
    else:
        pcm = subprocess.run(command, input=raw, stdout=subprocess.PIPE, check=True).stdout
    samples = array('f', pcm)
    if sys.byteorder != 'little':
        samples.byteswap()
    frames = (granule*RATE + frequency//2)//frequency
    count = (frames*rate + RATE//2)//RATE
    if frames < 512 or not count <= len(samples) < count+4096:
        raise ValueError(f'Unexpected recording length ({len(samples)} samples, expected {count})')
    return samples[:count], rate, frames


def level(samples):
    # Apply a gentle high shelf for metering only. A bright call needs a
    # little less gain than a low growl at the same unweighted RMS.
    low = 0.
    windows = []
    for start in range(0,len(samples),1102):
        block = samples[start:start+1102]
        energy = 0.
        for x in block:
            low += .36*(x-low)
            weighted = x+.72*(x-low)
            energy += weighted*weighted
        windows.append((energy,len(block)))
    # Ignore 50 ms windows more than 20 dB below the whole recording.
    gate = .01*sum(e for e,n in windows)/len(samples)
    active = [(e,n) for e,n in windows if e>gate*n]
    return math.sqrt(sum(e for e,n in active)/sum(n for e,n in active))


# Mono IMA WAV uses a 4-byte predictor header and 2 samples per byte.
# 256 bytes are 505 frames (~23 ms): one cache-line aligned PI read.
BLOCK = 256
SAMPLES = 1+2*(BLOCK-4)
STEPS = (7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,
         50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,
         253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,
         1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,
         3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,
         10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,
         27086,29794,32767)
CHANGE = (-1,-1,-1,-1,2,4,6,8)


def decompress(data):
    samples=[]
    for start in range(0,len(data),BLOCK):
        value,idx=unpack_from('<hB',data,start)
        samples.append(value)
        for byte in data[start+4:start+BLOCK]:
            for code in (byte&15,byte>>4):
                diff=STEPS[idx]*(2*(code&7)+1)>>3
                value=max(-32768,min(32767,value+(-diff if code&8 else diff)))
                idx=max(0,min(88,idx+CHANGE[code&7]))
                samples.append(value)
    return samples


def encode(samples):
    dc=sum(samples)/len(samples)
    values=[x-dc for x in samples]
    peak=max(map(abs,values))
    # Reserve a little headroom for the adaptive predictor.
    pcm=array('h')
    for i,x in enumerate(values):
        edge=min(1.,i/128,(len(values)-1-i)/240)
        fade=edge*edge*(3-2*edge)
        pcm.append(round(x*(30720/peak)*fade))
    command=['ffmpeg','-nostdin','-hide_banner','-v','error','-threads','1',
             '-filter_threads','1','-cpuflags','0','-fflags','+bitexact',
             '-f','s16le','-ac','1','-ar',str(RATE),'-i','pipe:0',
             '-c:a','adpcm_ima_wav','-block_size',str(BLOCK),'-trellis','3',
             '-flags','+bitexact','-f','wav','pipe:1']
    for _ in range(4):
        raw=pcm[:]
        if sys.byteorder!='little':
            raw.byteswap()
        wave=subprocess.run(command,input=raw.tobytes(),stdout=subprocess.PIPE,check=True).stdout
        data=wave[wave.index(b'data')+8:]
        assert len(data)==(len(values)+SAMPLES-1)//SAMPLES*BLOCK
        decoded=decompress(data)[:len(values)]
        if max(map(abs,decoded))<32767:
            break
        pcm=array('h',(round(v*.90) for v in pcm))
    assert max(map(abs,decoded))<32767
    gain=min(124,max(1,round(TARGET*256/level(decoded))))
    return data,gain,decoded


def encode_ded(samples, rate, frames):
    dc = sum(samples)/len(samples)
    values = [x-dc for x in samples]
    # Signed wave RAM has eight steps below center and seven above.
    scale = min(7/max(values), -8/min(values))
    wave_values = []
    for i, x in enumerate(values):
        edge = min(1., i*RATE/(128*rate), (len(values)-1-i)*RATE/(240*rate))
        wave_values.append(round(x*scale*edge*edge*(3-2*edge)))
    data = cry_ded.encode(wave_values)
    decoded = cry_ded.decode(data)
    if decoded[:len(samples)] != wave_values:
        raise ValueError('DED encoding did not round-trip')
    pcm = cry_ded.playback(decoded, rate, frames)
    if not any(pcm):
        raise ValueError('DED quantization produced silence')
    gain = min(124, max(1, round(TARGET*256/level(pcm))))
    data += bytes(-len(data) % 16)
    if len(data) > 4095*16:
        raise ValueError('DED payload exceeds the 4095-block entry limit')
    tag = ((DED_RATES.index(rate)+1) << 12) | (len(data)//16)
    return data, gain, pcm, tag


def convert(cry, raw):
    try:
        samples, rate, frames = decode(raw, cry.codec)
        if max(samples) == min(samples):
            raise ValueError('Silent recording')
        if cry.codec == 'ded':
            return encode_ded(samples, rate, frames)
        return (*encode(samples), 0)
    except Exception as error:
        raise ValueError(f'{cry.species} ({cry.file}): {error}') from error


def packed(task):
    cry, raw, version = task
    # A cache record is only valid for this recording, codec, encoder
    # and FFmpeg build. An incomplete or changed record is a cache miss.
    if version:
        path = CACHE/f'{cry.id}.bin'
        key = sha256(version+cry.codec.encode()+raw).digest()
        if path.is_file():
            record = path.read_bytes()
            if len(record) > 40 and record[:32] == sha256(key+record[32:]).digest():
                gain, frames, tag = unpack_from('>HIH', record, 32)
                return cry, record[40:], gain, frames, tag, False
    data, gain, pcm, tag = convert(cry, raw)
    if version:
        record = pack('>HIH', gain, len(pcm), tag)+data
        path.write_bytes(sha256(key+record).digest()+record)
    return cry, data, gain, len(pcm), tag, True


def recordings(source, entries):
    """A normal checkout only needs art/cries. The old ZIP is optional."""
    if source.is_dir():
        for cry in entries:
            yield cry, (source/cry.file).read_bytes()
    else:
        with ZipFile(source) as archive:
            for cry in entries:
                yield cry, archive.read('cries-main/cries/pokemon/'+cry.file)


def validate(blob):
    """Check the roster, contiguous PI reads, DED trees and IMA packets."""
    check_roster()
    assert unpack_from('>4sHHII', blob) == (b'IWC4', max(CRIES), RATE, len(blob), len(CRIES))
    offset = DIRECTORY
    for i, cry in CRIES.items():
        key, gain, start, frames, dex, tag = unpack_from('>HHIIHH', blob, 16*i)
        assert (key, dex, start) == (i, cry.national, offset), (i, dex, start)
        assert 0 < gain <= 124 and 512 <= frames <= 30*RATE and start % 16 == 0, i
        if tag:
            assert 1 <= tag >> 12 <= len(DED_RATES) and tag & 4095, i
            rate = DED_RATES[(tag >> 12)-1]
            offset += 16*(tag & 4095)
            samples = (frames*rate + RATE//2)//RATE
            decoded = cry_ded.decode(blob[start:offset])
            assert len(decoded) == (samples + 31)//32*32 and decoded[0] == decoded[-1] == 0, i
        else:
            offset += (frames+SAMPLES-1)//SAMPLES*BLOCK
            assert all(blob[k+2] <= 88 and not blob[k+3] for k in range(start, offset, BLOCK)), i
        assert offset <= len(blob), i
    assert offset == len(blob)
    return len(CRIES)


def bank(source, jobs, cache=False):
    check_roster()
    output = bytearray(DIRECTORY)
    version = None
    if cache:
        CACHE.mkdir(parents=True, exist_ok=True)
        version = sha256(Path(__file__).read_bytes()+Path(cry_ded.__file__).read_bytes()+
                         sys.version.encode()+subprocess.check_output(['ffmpeg','-version'])).digest()
    tasks = ((cry, raw, version) for cry, raw in recordings(source, CRIES.values()))
    changed = 0
    with ProcessPoolExecutor(jobs) as pool:
        for cry, data, gain, frames, tag, fresh in pool.map(packed, tasks):
            pack_into('>HHIIHH', output, 16*cry.id, cry.id, gain, len(output), frames, cry.national, tag)
            output.extend(data)
            changed += fresh
    if cache:
        print(f'Converted {changed} recordings, reused {len(CRIES)-changed}')
    pack_into('>4sHHII', output, 0, b'IWC4', max(CRIES), RATE, len(output), len(CRIES))
    validate(output)
    return output


def preview(args):
    from library import preview_root
    match = args.preview.upper()
    cry = next((c for c in CRIES.values() if match in (str(c.id), c.species)), None)
    if not cry:
        raise ValueError('Choose a base species or IslandWalker ID from art/cries/index.csv')
    if args.codec:
        cry = cry._replace(codec=args.codec)
    if args.recording:
        cry = cry._replace(file=str(args.recording))
        raw = args.recording.read_bytes()
    else:
        raw = next(recordings(args.source, [cry]))[1]
    data, gain, pcm, tag = convert(cry, raw)
    output = args.output or preview_root()/'cries'/f'{cry.species.lower()}-{cry.codec}.wav'
    if output.suffix.lower() != '.wav' or SOURCES in output.resolve().parents or (
            args.recording and output.resolve() == args.recording.resolve()):
        raise ValueError('Choose a separate WAV output outside art/cries')
    output.parent.mkdir(parents=True, exist_ok=True)
    values = array('h', (x*gain >> 8 for x in pcm))
    if sys.byteorder != 'little':
        values.byteswap()
    with wave.open(str(output), 'wb') as wav:
        wav.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
        wav.writeframes(values.tobytes())
    rate = DED_RATES[(tag >> 12)-1] if tag else RATE
    packed = data
    if not tag:
        from ima_packets import pack_call
        packed, _ = pack_call(data)
    print(f'{cry.species} {cry.codec.upper()} at {rate} Hz, {len(packed):,} bytes on cartridge, '
          f'{len(data):,} bytes in editable bank, '
          f'{len(pcm)/RATE:.3f} s -> {output}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, nargs='?', default=SOURCES)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--jobs', type=int, default=min(4, os.cpu_count() or 1))
    parser.add_argument('--cache', action='store_true', help='reuse unchanged conversions under build/')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--make-inputs', action='store_true', help=argparse.SUPPRESS)
    mode.add_argument('--check', action='store_true', help='rebuild and compare all bytes')
    mode.add_argument('--preview', metavar='SPECIES', help='audition a base species name or game ID')
    parser.add_argument('--recording', type=Path, help='try a WAV or OGG with --preview')
    parser.add_argument('--codec', choices=('ded', 'ima'), help='override the codec with --preview')
    args = parser.parse_args()
    if args.make_inputs:
        # Let Make see the same filenames as the CSV reader, including
        # quoted fields. Escaped spaces keep a path a single prerequisite.
        for cry in CRIES.values():
            print('art/cries/'+cry.file.replace(' ', '\\ '))
        return
    if not shutil.which('ffmpeg'):
        parser.error('Install FFmpeg in the build environment (Ubuntu/WSL: sudo apt install ffmpeg)')
    if args.preview:
        return preview(args)
    if args.recording or args.codec:
        parser.error('--recording and --codec require --preview')
    target = args.output or ROOT/'filesystem/cries.iwc'
    payload = bank(args.source, args.jobs, args.cache and not args.check)
    if args.check:
        if target.read_bytes() != payload:
            raise SystemExit('The cry bank is out of date.')
    else:
        target.parent.mkdir(parents=True, exist_ok=True)
        with TemporaryDirectory(dir=target.parent) as tmp:
            path = Path(tmp)/'cries.iwc'
            path.write_bytes(payload)
            path.replace(target)
    ded = sum(c.codec == 'ded' for c in CRIES.values())
    print(f'{len(CRIES)} cries ({ded} DED, {len(CRIES)-ded} IMA), {len(payload):,} bytes in editable IWC4 bank')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError) as error:
        sys.exit(f'Cry build failed: {error}')
