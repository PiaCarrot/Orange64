"""Compare the 320x240 frames from the paired room visibility sweep."""
import csv
import os
from pathlib import Path
import n64
from record import save_picture


def run():
    out = Path(os.getenv('IW_REPLAY_DIR', 'build/sight'))
    out.mkdir(parents=True, exist_ok=True)
    seen = {}
    worst = {}
    # The lower side doors (Routes 51 and 53) and both positions at
    # the Route 52 reception desk should show the whole character.
    doors = {(r, x, 7) for r in (16, 32) for x in (0, 11)}
    doors.update({(18, 8, 5), (18, 9, 5)})
    doors.update((r,x,7) for r,start in ((65,2),(66,3),(67,4),(68,3)) for x in (start,start+1))
    count = 0
    prior = -1
    n64.start(os.getenv('IW_ROM', 'Sight.z64'))
    try:
        with (out / 'visible.csv').open('w', newline='', buffering=1) as fp:
            log = csv.writer(fp)
            log.writerow(('room', 'x', 'z', 'seat', 'pixels'))
            for _ in range(49000):
                frame = n64.advance(set())
                if not frame:
                    continue
                data, w, h, pitch = frame
                magic, idx, room, cell, state, seat = [
                    sum((data[8*(13+k*48+i*4)+2] > 127) << i for i in range(12))
                    for k in range(6)]
                if magic != 0x9c1:
                    continue
                idx |= (state >> 2) << 12
                state &= 3
                if state == 2:
                    rooms = room
                    assert idx == count and prior == 2*count-1
                    break
                if prior == 2*idx+state:
                    continue
                assert prior+1 == 2*idx+state, (prior, idx, state)
                prior += 1
                assert w == 640 and h == 240 and pitch == 2560
                colors = memoryview(data)[pitch:].cast('I')[::2]
                if state == 0:
                    empty = colors
                    continue
                x, z = cell % 64, cell // 64
                pixels = sum(a != b for a, b in zip(empty, colors))
                log.writerow((room, x, z, seat, pixels))
                if room not in worst or pixels < worst[room][0]:
                    worst[room] = (pixels, x, z)
                    save_picture(out/f'room-{room:02}.png', frame)
                if (room, x, z) in doors and pixels >= 400:
                    doors.remove((room, x, z))
                if pixels < 260:
                    save_picture(out/f'{room:02}-{x:02}-{z:02}.png', frame)
                seen[room] = seen.get(room, 0) + 1
                count += 1
                if count % 200 == 0:
                    print(count, 'positions through room', room, flush=True)
            else:
                raise AssertionError((prior, count))
    finally:
        n64.finish()
    print(count, 'positions in', len(seen), 'rooms', sorted((v, r) for r, v in worst.items())[:8])
    assert count >= 4100 and rooms >= 69 and set(seen) == set(range(rooms))
    assert not doors, ('obstructed or missing route views', sorted(doors))
    assert min(v[0] for v in worst.values()) >= 120, worst


if __name__ == '__main__':
    run()
