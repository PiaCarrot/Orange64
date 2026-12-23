"""Profile the wide camera across the route and both headlands."""
from pathlib import Path
import csv
import os
import zlib
import n64
from record import save_picture


def run():
    out = Path(os.getenv("IW_REPLAY_DIR", "build/field-budget"))
    out.mkdir(parents=True, exist_ok=True)
    last = (-1, -1)
    rows = []
    frames = []
    n64.start(os.getenv("IW_ROM", "FieldBudget.z64"))
    try:
        with (out / "render.csv").open("w", newline="", buffering=1) as f:
            log = csv.writer(f)
            log.writerow(("shot", "tick", "tenths_ms", "palms", "palm_builds", "woods",
                          "wood_builds", "far_loads", "picture"))
            for _ in range(9000):
                frame = n64.advance(set())
                if not frame:
                    continue
                data, _, _, pitch = frame
                words = [sum((data[(6 + 5 * (k // 6)) * pitch + 8 * (13 + (k % 6) * 48 + 4 * i) + 2]
                              > 127) << i for i in range(12)) for k in range(9)]
                mark, tick, ms, palms, bake, woods, wood, far, count = words
                shot = mark - 2048
                if not 0 <= shot < count <= 1024 or not 0 <= tick < 6 or last == (shot, tick):
                    continue
                if last != (-1, -1):
                    assert 6 * shot + tick == 6 * last[0] + last[1] + 1, (shot, tick, last)
                last = (shot, tick)
                image = zlib.crc32(memoryview(data)[14 * pitch:])
                frames.append((shot, tick, image))
                log.writerow((shot, tick, ms, palms, bake, woods, wood, far, image))
                if tick == 5:
                    rows.append((ms, shot, palms, bake, woods, wood, far))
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
    if reference := os.getenv("IW_COMPARE"):
        with Path(reference).open(newline="") as stream:
            expected = [(int(r["shot"]), int(r["tick"]), int(r["picture"]))
                        for r in csv.DictReader(stream)]
        assert len(expected) == len(frames)
        for old, current in zip(expected, frames):
            assert old == current, (old, current)
        print(len(frames), "matching field images below the counters")
    print("Wide camera renders", len(rows), "warm frames over 33.3 ms", sum(r[0] > 333 for r in rows))
    print("Worst (0.1ms, camera, palms/builds, trees/builds, distant)", sorted(rows, reverse=True)[:6])
    assert not [r for r in rows if r[3] or r[5] or r[6]], "Repeated stationary mesh construction"
    assert max(r[0] for r in rows) <= 333, "Warm field camera exceeded the frame budget"


if __name__ == "__main__":
    run()
