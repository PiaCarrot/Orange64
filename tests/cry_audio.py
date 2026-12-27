"""Compare every frame of the cartridge mix against a reference reader."""
from array import array
from pathlib import Path
from random import Random
from struct import unpack_from
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from cry_bank import CRIES, DED_RATES, RATE, decompress
from audio import cry_ded


def exercise_codec():
    # Include a degenerate tree, byte and wave block boundaries, saturated
    # wraparound, and a skewed histogram that needs codes longer than 8 bits.
    rnd = Random(213)
    cases = [[0]*32, [-8,7]*513, [1]*4097+[2,4,7,0]]
    cases.extend([rnd.randrange(-8, 8) for _ in range(n)] for n in (1,31,32,33,505,8821))
    for values in cases:
        packet = cry_ded.encode(values)
        assert packet == cry_ded.encode(values)
        out = cry_ded.decode(packet)
        assert out[:len(values)] == values
        assert out[len(values):] == [values[-1]]*(-len(values) % 32)
        for corrupt in (packet[:-1], b'\xff'+packet[1:], packet+b'\x7f'):
            try:
                cry_ded.decode(corrupt)
            except ValueError:
                continue
            raise AssertionError('Accepted malformed DED data')


def reference():
    bank = Path('filesystem/cries.iwc').read_bytes()
    for i, cry in CRIES.items():
        _, gain, start, frames, _, tag = unpack_from('>HHIIHH', bank, 16*i)
        end = unpack_from('>I', bank, 16*i+20)[0] if i < len(CRIES) else len(bank)
        data = bank[start:end]
        assert bool(tag) == (cry.codec == 'ded'), cry
        if tag:
            wave = cry_ded.decode(data)
            pcm = cry_ded.playback(wave, DED_RATES[(tag >> 12)-1], frames, RATE)
        else:
            pcm = decompress(data)[:frames]
        assert len(pcm) == frames
        yield cry, array('h', (v*gain >> 8 for v in pcm))


def compare():
    mix = subprocess.check_output(['build/test_cries'])
    offset = 0
    for cry, samples in reference():
        expected = samples.tobytes()
        assert mix[offset:offset+len(expected)] == expected, cry
        offset += len(expected)
    assert offset == len(mix)
    print(f'Cry mixer matched {len(CRIES)} previews, {offset//2:,} stereo frames, forms and interrupts OK')


if __name__ == '__main__':
    exercise_codec()
    compare()
