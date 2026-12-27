"""Fingerprint signed mixer output through the N64 PI and CPU."""
import os
from pathlib import Path

import n64
from music_sweep import read
from record import save_picture
from cry_audio import reference


def main():
    records = {}
    n64.start(os.getenv("IW_ROM", "Sounds.z64"))
    try:
        for _ in range(8000):
            frame = n64.advance(set())
            if not frame:
                continue
            mark, step, *row = read(frame)
            if mark not in (0x681, 0x682, 0x683, 0x684) or step != 256:
                continue
            records[mark] = row
            if len(records) == 4:
                break
        else:
            if frame:
                save_picture(Path("build/sound-loader-failure.png"), frame)
            raise AssertionError(records)
    finally:
        n64.finish()
    hits, lo, mid, hi, key = records[0x681]
    samples, upper, worst, average, worst_hi = records[0x682]
    worst |= worst_hi << 12
    assert 0 < average <= worst, (average, worst)
    length = samples | upper << 12
    digest = lo | mid << 12 | hi << 24
    print(f"{hits} sounds, {length} samples + 256 mixed blocks, hash {digest:08x}. "
          f"Mean {average} us, worst effects block {worst} us.")
    count, a, b, c, _ = records[0x683]
    low, high, top, slow, slower = records[0x684]
    actual = a | b << 12 | c << 24
    expected, frames, calls = 2166136261, 0, 0
    for _, pcm in reference():
        calls += 1
        frames += len(pcm)
        for value in pcm:
            expected = ((expected ^ (value & 65535)) * 16777619) & 0xffffffff
    print(f'{count} cries, {frames} frames, hash {actual:08x}, peak {slow | slower << 12} us.')
    assert (count, low | high << 12 | top << 24, actual) == (calls, frames, expected)
    # 59 field cues (including CAMERA_CLOSE) and 106 move effects. The
    # alternating block lengths and backing signal depend on playback order.
    measured = hits, key, length, digest
    assert measured == (165, 255, 3279520, 0x6c4ef5fb), measured


if __name__ == "__main__":
    main()
