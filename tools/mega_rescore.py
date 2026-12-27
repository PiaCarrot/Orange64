"""Cut IslandWalker's original D8 to the 3.50 s Mega / Zenith sequence.

The Game Boy sound driver waits on thirteen calls to SetMegaSoundPhase.
Keep capture_sfx.rs and the master intact. In effects.bank, pass the
encoded PCM to retime() for KEY only. The CLI also supports rebuilding a
copy of an existing IWF3 bank and a gain-matched mono WAV for audition.
"""
import argparse
import math
import wave
from array import array
from pathlib import Path
from struct import pack

from audio import sound_blocks

ROOT = Path(__file__).resolve().parents[1]
KEY = 0xD8
RATE = sound_blocks.RATE

# Measured attacks in the trimmed, encoded capture. The Game Boy updates
# the two channels independently, sometimes one VI later than the phase
# write. Start each cut slightly before its attack to retain the transient.
# The first 20 ms contain a DAC power-on step, so take the static after it.
ATTACK_MS = (None, 20, 1069, 1407, 2492, 2815, 3882, 4233, 4719,
             5120, 5438, 5723, 6141)


def frames(ms):
    return round(ms * RATE / 1000)


def retime(pcm):
    """Use the original signed 8-bit D8 master at unity speed throughout."""
    if abs(len(pcm) - frames(7041)) > frames(2):
        raise ValueError("Expected the full 13-phase Mega Transformation capture")
    src = array('b', pcm)
    mix = [0.] * frames(3500)

    def cue(at, phase, duration, gain, fade_in=0.65, fade_out=8, slip=0):
        start, target = frames(ATTACK_MS[phase] + slip), frames(at)
        n, rise, fall = frames(duration), frames(fade_in), frames(fade_out)
        if start < 0 or target < 0 or start+n > len(src) or target+n > len(mix):
            raise ValueError(f"Invalid cut in phase {phase} at {at} ms")
        for i in range(n):
            x = min(1., i/rise, (n-i-1)/fall)
            mix[target+i] += src[start+i] * gain * x*x*(3.-2.*x)

    # Trainer charge. Keep the three stepped noise sweeps under the
    # original rising ring tones, then punctuate the white flash.
    cue(0,    1, 530, 1.60, 18, 105)
    cue(120,  2, 233, 1.68)
    cue(330,  4, 245, 1.58)
    cue(476,  3, 342, 1.18, 65, 58, 134)
    cue(540,  6, 221, 1.62)
    cue(780,  6, 295, 1.83)
    cue(780,  5, 393, 1.12, 2, 120, 181)

    # Fold into a shell. Keep the two-part crunch on each crack, letting
    # the second noise note decay just before the next pulse strikes.
    cue(1170, 7, 117, 1.99)
    cue(1200, 5, 308, 1.60, 40, 30, 137)
    cue(1480, 8,  63, 4.20)
    cue(1514, 8,  63, 1.48)
    for at, phase, gain in ((1640, 9, 1.36), (1760, 10, 1.25), (1880, 11, 1.48)):
        cue(at, phase, 120, gain, fade_out=17)

    # Reveal. The independent cry starts at 2.38 s. Pull the noise tail
    # back for it and leave only three quieter ring tones over the prism.
    cue(2000, 12, 416, 1.98, 0.65, 116)
    cue(2012, 11, 108, 1.35, 0.65, 34, 79)
    cue(2300, 12, 578, 0.44, 116, 264, 300)
    cue(2520,  2, 238, 0.70)
    cue(2720,  4, 253, 0.77)
    cue(2920,  6, 282, 0.91)
    cue(3120,  6, 285, 0.35, 5, 198)

    if max(map(abs, mix)) >= 127:
        raise ValueError("Mega rescore exceeds signed PCM headroom")
    return array('b', map(round, mix)).tobytes()


def rebuild(bank, master):
    """Repack with the gain, IDs and PCM of every other sound unchanged."""
    sounds = sound_blocks.decoded(bank, sound_blocks.FIELD)
    gain = sounds[KEY][0]
    sample = retime(master)
    sounds[KEY] = gain, sample
    output = sound_blocks.bank(sound_blocks.FIELD, sounds)
    return output, sample, gain


def main():
    import effects
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bank', type=Path, default=ROOT/'filesystem/effects.bin')
    parser.add_argument('--out', type=Path, default=ROOT/'build/islesound')
    args = parser.parse_args()
    bank = args.bank.read_bytes()
    output, sample, gain = rebuild(bank, effects.encode('MEGA_TRANSFORMATION'))
    args.out.mkdir(exist_ok=True, parents=True)
    (args.out/'effects.bin').write_bytes(output)
    audio = [x*gain for x in array('b', sample)]
    with wave.open(str(args.out/'Mega-Transformation.wav'), 'wb') as wav:
        wav.setparams((1, 2, RATE, 0, 'NONE', ''))
        wav.writeframes(pack(f'<{len(audio)}h', *audio))
    rms = math.sqrt(sum(x*x for x in audio) / len(audio))
    print(f'IWF3 {len(bank):,} -> {len(output):,} bytes; D8 {len(audio):,} samples, '
          f'{len(audio)/RATE:.3f}s, peak {max(map(abs, audio))}, RMS {rms:.1f}')


if __name__ == '__main__':
    main()
