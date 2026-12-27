"""Render all twenty districts twice. Check the memory left for field Pokémon."""
from pathlib import Path
import csv
import os
import zlib
import n64
from record import save_picture


def run():
    out = Path(os.getenv("IW_REPLAY_DIR", "build/shores"))
    out.mkdir(parents=True, exist_ok=True)
    last = (-1, -1)
    rows = []
    frames = []
    n64.start(os.getenv("IW_ROM", "Shores.z64"))
    try:
        with (out / "render.csv").open("w", newline="", buffering=1) as f:
            log = csv.writer(f)
            log.writerow(("shot", "tick", "tenths_ms", "free_kib", "area", "district",
                          "extra", "extra2", "picture"))
            for _ in range(9600):
                frame = n64.advance(set())
                if not frame:
                    continue
                data, _, _, pitch = frame
                words = [sum((data[(6 + 5 * (k // 6)) * pitch + 8 * (13 + (k % 6) * 48 + 4 * i) + 2]
                              > 127) << i for i in range(12)) for k in range(9)]
                mark, tick, ms, free_kib, area, district, wood, far, count = words
                shot = mark - 2048
                if not 0 <= shot < count <= 1024 or not 0 <= tick < 6 or last == (shot, tick):
                    continue
                if last != (-1, -1):
                    assert 6 * shot + tick == 6 * last[0] + last[1] + 1, (shot, tick, last)
                last = (shot, tick)
                image = zlib.crc32(memoryview(data)[14 * pitch:])
                frames.append((shot, tick, image))
                log.writerow((shot, tick, ms, free_kib, area, district, wood, far, image))
                if tick == 5:
                    rows.append((ms, shot, free_kib, area, district, wood, far))
                    save_picture(out / f"{shot:03d}.png", frame)
                    if not shot % 16:
                        print(rows[-1], flush=True)
                    if shot == count - 1:
                        break
            else:
                if frame:
                    save_picture(out / "failure.png", frame)
                raise AssertionError(last)
    finally:
        n64.finish()
    assert len(rows) == count and len(frames) == count * 6

    assert count%2==0
    for start in (0,count//2):
        half=rows[start:start+count//2]
        assert {row[4] for row in half}==set(range(20))
        assert {row[3] for row in half}==set(range(51))
    print(f'{len(frames)} frames, minimum free heap {min(row[2] for row in rows)} KiB')
    print('Worst warm frame (0.1 ms, shot, free KiB, area, district):', max(rows)[:5])
    print('Warm frames above budget:',[row[:5] for row in rows if row[0]>333])

if __name__=='__main__':
    run()
