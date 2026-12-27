"""Build the prompt and battle sound bank for streamed PCM playback.

The WAV masters in art/sounds/iw come from the original PlaySFX routine.
The edited camera recording lives separately under art/sounds/.
Use tools/capture_sfx.rs and --capture to regenerate them from the source. The cartridge runs at 22,050 Hz with 8-bit signed PCM.
Only the Python standard library is needed.
"""
import argparse
from array import array
import math
import re
from pathlib import Path
from audio import sound_blocks
import mega_rescore
import sys
import wave

ROOT = Path(__file__).resolve().parents[1]
RATE = 22050
FOLDER = ROOT / 'art/sounds/iw'
rows = re.findall(r'^(LOCAL_)?EFFECT\((\w+), (0x[0-9a-f]+), (\d+)\)',
                  (ROOT/'src/effects.def').read_text(), re.M)
SOUNDS = [(name,int(number,16),int(gain)) for _,name,number,gain in rows]
LOCAL = {name for local,name,_,_ in rows if local}
assert 0 < len(SOUNDS) <= 255
assert len({key for _,key,_ in SOUNDS}) == len(SOUNDS)


def capture(source):
    FOLDER.mkdir(exist_ok=True,parents=True)
    for name,_,_ in SOUNDS:
        if name in LOCAL:
            continue
        data = array('h', (source/f'{name}.raw').read_bytes())
        if sys.byteorder!='little':
            data.byteswap()
        # Discard ten frames of power-up and the DC transient when the
        # driver switches off the DAC after its last active refresh.
        data = data[7400:-3200]
        onset = next(i for i,x in enumerate(data) if abs(x)>55)
        tail = next(i for i,x in enumerate(reversed(data)) if abs(x)>55)
        data = data[max(0,onset-36):len(data)-max(0,tail-245)]
        if sys.byteorder!='little':
            data.byteswap()
        with wave.open(str(FOLDER/f'{name}.wav'), 'wb') as out:
            out.setparams((1,2,44100,0,'NONE',''))
            out.writeframes(data.tobytes())


def load(name):
    folder = FOLDER.parent if name in LOCAL else FOLDER
    with wave.open(str(folder/f'{name}.wav'), 'rb') as source:
        assert source.getnchannels()==1 and source.getsampwidth()==2
        data = array('h', source.readframes(source.getnframes()))
        if sys.byteorder != 'little':
            data.byteswap()
        return data, source.getframerate()


def convert(samples, rate):
    # A small windowed-sinc polyphase filter prevents aliasing on the
    # Game Boy square-wave harmonics and the short broadband bursts.
    radius = 24
    cutoff = .945 * RATE / rate
    taps = range(1-radius,radius+1)
    kernels = {}
    for i in range(round(len(samples)*RATE/rate)):
        base, phase = divmod(i*rate,RATE)
        if phase not in kernels:
            weights = []
            for j in taps:
                t = math.pi*(j-phase/RATE)
                sinc = math.sin(t*cutoff)/t if t else cutoff
                weights.append(sinc*(.42+.5*math.cos(t/radius)+.08*math.cos(2*t/radius)))
            total = sum(weights)
            kernels[phase] = [w/total for w in weights]
        yield sum(samples[base+j]*w for j,w in zip(taps,kernels[phase]) if 0<=base+j<len(samples))


def encode(name):
    values = list(convert(*load(name)))
    peak = max(map(abs,values))
    tail = round(RATE*.015)
    pcm = bytearray()
    error = 0.
    for i,value in enumerate(values):
        fade = min(1., i/20, (len(values)-1-i)/tail)
        sample = (value*(126/peak)+.6*error)*fade*fade*(3-2*fade)
        q = round(sample)
        error = sample-q
        assert -126<=q<=126
        pcm.append(q&255)
    assert pcm[0]==pcm[-1]==0
    return pcm


def bank():
    sounds = {}
    for name,key,scale in SOUNDS:
        pcm = encode(name)
        if key == mega_rescore.KEY:
            pcm = mega_rescore.retime(pcm)
        sounds[key] = scale, pcm
        print(f'{name:12}  {len(pcm):5} frames  {len(pcm)/RATE:.3f} s  peak {126*scale}')
    return sound_blocks.bank(sound_blocks.FIELD, sounds)


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--output', type=Path, default=ROOT/'filesystem/effects.bin')
    parser.add_argument('--capture', type=Path, help='Directory of Game Boy driver recordings')
    args = parser.parse_args()
    if args.capture:
        capture(args.capture)
    data = bank()
    if args.check:
        if args.output.read_bytes()!=data:
            raise SystemExit('Regenerate the effect bank using tools/effects.py')
    else:
        args.output.write_bytes(data)
    print(f'{len(data):,} bytes in the source bank')
