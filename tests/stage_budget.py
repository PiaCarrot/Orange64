"""Replay fixed clocks in doubles, alternating the field and stage buffers."""
import csv
import os
from pathlib import Path
from statistics import median
import zlib

import n64
from record import save_picture


def main():
    out = Path(os.getenv("IW_REPLAY_DIR", "build/stage-budget"))
    out.mkdir(parents=True, exist_ok=True)
    rows = []
    trainers = bool(os.getenv("IW_COACH_VIEWS"))
    reference = os.getenv("IW_COMPARE")
    expected = []
    if reference:
        with Path(reference).open(newline="") as stream:
            expected = [int(r["picture"]) for r in csv.DictReader(stream)]
    n64.start(os.getenv("IW_ROM", "CoachViews.z64" if trainers else "StageBudget.z64"))
    try:
        with (out / "render.csv").open("w", newline="", buffering=1) as file:
            log = csv.writer(file)
            log.writerow(("shot", "tick", "tenths_ms", "heap_kib", "picture"))
            for _ in range(6000):
                frame = n64.advance(set())
                if not frame:
                    continue
                data, _, _, pitch = frame
                fields = [sum((data[6 * pitch + 8 * (13 + k * 48 + 4 * i) + 2] > 127)
                              << i for i in range(12)) for k in range(6)]
                marker, tick, ms, heap, count, steps = fields
                shot = marker - 2048
                if not (0 <= shot < count <= 1024 and 0 <= tick < steps <= 8):
                    continue
                serial = shot * steps + tick
                if serial + 1 == len(rows):
                    continue
                assert serial == len(rows), (shot, tick, len(rows))
                picture = zlib.crc32(memoryview(data)[12 * pitch:])
                log.writerow((shot, tick, ms, heap, picture))
                rows.append((shot, tick, ms, heap, picture))
                if trainers or tick == steps - 1 or os.getenv("IW_ALL_IMAGES") or (
                        expected and picture != expected[serial]):
                    save_picture(out / f"{shot:03d}-{tick}.png", frame)
                if len(rows) == count * steps:
                    break
            else:
                if frame:
                    save_picture(out / "failure.png", frame)
                raise AssertionError(len(rows))
    finally:
        n64.finish()
    if trainers:
        assert len(rows) == 106*4
        for j in range(0, len(rows), 4):
            close, left, right, back = [row[4] for row in rows[j:j+4]]
            assert close == back and len({left, right, close}) == 3, (j//4+1, rows[j:j+4])
        assert len(set(row[4] for row in rows[::4])) > 90
        print("All 106 trainer classes returned to identical close views after both wide angles.")
        return
    assert len(rows) == 1024
    for label, which in (("field", lambda k: k % 16 == 0), ("home", lambda k: 0 < k < 9),
                         ("wide", lambda k: 9 <= k < 43 and k % 16),
                         ("other", lambda k: k >= 43 and k % 16)):
        samples = [v[2] for v in rows if v[0] < 192 and which(v[0] % 64) and v[1] == steps - 1]
        print(label, "frames", len(samples), "median/peak ms", median(samples)/10, max(samples)/10)
    print("Attack frames", len(rows) - 192*steps)
    print("Minimum free heap (KiB)", min(v[3] for v in rows))
    if expected:
        assert len(expected) == len(rows)
        diff = [(shot, tick) for (shot, tick, _, _, crc), old in zip(rows, expected) if old != crc]
        assert not diff, (len(diff), diff[:10])
        print("Matched", len(rows), "displayed images below the counters.")


if __name__ == "__main__":
    main()
