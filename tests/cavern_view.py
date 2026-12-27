"""Check player visibility at wall joins, stairways, doors and tall ladders."""
from pathlib import Path
import csv
import os
import zlib
import n64
from record import save_picture


def check_walls(data, pitch, shot):
    # Sample small patches in the final native frame, well clear of Orange,
    # the UI and glints. The old shelf holes showed dark ground through the
    # rock. The gap at the dead end in Altering Cave went right to the sky.
    def patch(x, y):
        for row in range(y - 5, y + 6):
            for col in range(x - 7, x + 8):
                i = row * pitch + col * 8
                yield data[i + 2], data[i + 1], data[i]

    if shot == 10:
        assert sum(g > 105 for r, g, b in patch(146, 73)) < 20, "Open end of Altering Cave"
    elif shot == 40:
        assert sum(r for r, g, b in patch(54, 130)) > 112 * 165, "Open Crystal 1F stair landing"
    elif shot == 48:
        assert sum(r for r, g, b in patch(173, 68)) > 71 * 165, "Missing wall behind B1F ladder"
    elif shot == 52:
        # Looking past the gate once exposed a blue outcrop in the next aisle.
        assert sum(b > r + 20 for r, g, b in patch(77, 94)) < 24, "Gap at Crystal Cave Gate"
    elif shot == 64:
        assert sum(b > r + 20 for r, g, b in patch(143, 102)) > 125, "Exposed Treasury stair side"


def run():
    out = Path(os.getenv("IW_REPLAY_DIR", "build/cavern_view"))
    out.mkdir(parents=True, exist_ok=True)
    last = (-1, -1)
    rows = []
    frames = []
    hidden = []
    empty = None
    n64.start(os.getenv("IW_ROM", "CavernView.z64"))
    try:
        with (out / "render.csv").open("w", newline="", buffering=1) as f:
            log = csv.writer(f)
            log.writerow(("shot", "tick", "tenths_ms", "free_kib", "area", "district",
                          "distance", "skip_hero", "picture", "visible_pixels"))
            for _ in range(6400):
                frame = n64.advance(set())
                if not frame:
                    continue
                data, _, _, pitch = frame
                words = [sum((data[(6 + 5 * (k // 6)) * pitch + 8 * (13 + (k % 6) * 48 + 4 * i) + 2]
                              > 127) << i for i in range(12)) for k in range(9)]
                mark, tick, ms, free_kib, area, district, zoom, skip, count = words
                shot = mark - 2048
                if not 0 <= shot < count <= 1024 or not 0 <= tick < 6 or last == (shot, tick):
                    continue
                if last != (-1, -1):
                    assert 6 * shot + tick == 6 * last[0] + last[1] + 1, (shot, tick, last)
                last = (shot, tick)
                image = zlib.crc32(memoryview(data)[14 * pitch:])
                frames.append((shot, tick, image))
                distance = zoom / 100
                assert 4 <= distance <= 18 and skip == (tick == 4), words
                pixels = None
                if tick == 4:
                    empty = memoryview(data)[64 * pitch:188 * pitch].cast("I")[::2]
                if tick == 5:
                    assert empty is not None
                    visible = memoryview(data)[64 * pitch:188 * pitch].cast("I")[::2]
                    pixels = sum(a != b for a, b in zip(empty, visible))
                    empty = None
                    # The apparent area of Orange's silhouette scales with
                    # the inverse square of the chosen camera distance.
                    if pixels * distance**2 < 17000:
                        hidden.append((shot, area, distance, pixels))
                    rows.append((ms, shot, free_kib, area, district, distance, pixels))
                    save_picture(out / f"{shot:03d}.png", frame)
                    check_walls(data, pitch, shot)
                    if not shot % 16:
                        print(rows[-1], flush=True)
                log.writerow((shot, tick, ms, free_kib, area, district, distance, skip, image, pixels))
                if tick == 5 and shot == count - 1:
                    break
            else:
                if frame:
                    save_picture(out / "failure.png", frame)
                raise AssertionError(last)
    finally:
        n64.finish()
    assert len(rows) == count and len(frames) == count * 6

    assert {row[4] for row in rows} == {5, 8, 16, 17, 18}
    assert {row[3] for row in rows} == {12, *range(19, 24), *range(39, 45), *range(46, 50)}
    assert frames[5][2] == frames[-1][2], "Opening shot changed after reloading the cave"
    print(f'{len(frames)} frames, {count} paired views, minimum free heap {min(row[2] for row in rows)} KiB')
    print('Worst warm frame (0.1 ms, shot, free KiB, area, district):', max(rows)[:5])
    print('Warm frames above budget:', [row[:5] for row in rows if row[0] > 333])
    assert not hidden, ("Possible camera obstructions", hidden)

if __name__ == '__main__':
    run()
