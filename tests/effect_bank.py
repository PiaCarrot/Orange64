"""Fingerprint signed mixer output through the N64 PI and CPU."""
import os
from pathlib import Path

import n64
from music_sweep import read
from record import save_picture


def main():
    records = {}
    n64.start(os.getenv("IW_ROM", "Sounds.z64"))
    try:
        for _ in range(3000):
            frame = n64.advance(set())
            if not frame:
                continue
            mark, step, *row = read(frame)
            if mark not in (0x681, 0x682) or step != 256:
                continue
            records[mark] = row
            if len(records) == 2:
                break
        else:
            if frame:
                save_picture(Path("build/sound-loader-failure.png"), frame)
            raise AssertionError(records)
    finally:
        n64.finish()
    hits, lo, mid, hi, key = records[0x681]
    samples, upper, worst, average, ticks = records[0x682]
    length = samples | upper << 12
    digest = lo | mid << 12 | hi << 24
    print(f"{hits} sounds, {length} samples + 256 mixed blocks, hash {digest:08x}. "
          f"Mean {average} us, worst effects block {worst} us.")
    # Captured from the independent uncompressed IWF2/IWSX mixer.
    assert (hits, key, length, digest) == (159, 255, 3066671, 0xf5f9a7ca)


if __name__ == "__main__":
    main()
