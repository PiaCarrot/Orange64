"""Pack the original current ambience for half-rate streaming at boot."""
from array import array
from pathlib import Path
from struct import iter_unpack
import sys
import wave

ROOT = Path(__file__).resolve().parents[1]


def pack(source):
    with wave.open(str(source), 'rb') as wav:
        spec = wav.getparams()
        if spec[:4] != (1, 2, 11025, 70560) or spec.comptype != 'NONE':
            raise ValueError('Expected 6.4 s of mono 16-bit PCM at 11025 Hz')
        samples = array('h', wav.readframes(spec.nframes))
    if len(samples) != spec.nframes or abs(samples[0]) > 64 or abs(samples[-1]) > 64:
        raise ValueError('Incomplete current or missing fades')
    # The source bytes are little-endian even on a big-endian host.
    samples.byteswap()
    return samples.tobytes()


def encode(pcm):
    """Two signed four-bit changes per byte, with full-range escapes."""
    if len(pcm) != 70560*2:
        raise ValueError('Unexpected number of boot samples')
    out = bytearray()
    last = d1 = d2 = 0
    for i, (sample,) in enumerate(iter_unpack('>h', pcm)):
        first = sample-last
        second = first-d1
        change = (second-d2+32768) % 65536-32768
        last, d1, d2 = sample, first, second
        if i % 2 == 0:
            pos = len(out)
            out.append(0)
        if -7 <= change <= 7:
            code = change+7
        else:
            code = 15
            if -127 <= change <= 127:
                out.append(change & 255)
            else:
                out.append(128)
                out.extend(change.to_bytes(2, 'big', signed=True))
        out[pos] |= code if i % 2 else code << 4
    out.extend(bytes(-len(out) % 16))
    return bytes(out)


if __name__ == '__main__':
    if len(sys.argv) == 1:
        (ROOT / 'filesystem/current.pcm').write_bytes(pack(ROOT / 'art/sounds/DeepCurrent.wav'))
    else:
        src, dst = map(Path, sys.argv[1:])
        dst.write_bytes(encode(src.read_bytes()))
