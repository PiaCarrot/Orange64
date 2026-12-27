"""Compare a pair of unmodified playtest ROMs from boot to the first battle menu.

Run /usr/bin/python3 -B tests/battle_intro.py previous.z64 after building
build/expedition. The two emulator processes share the same initial save.
Only a few frames are in flight at a time. No captures or saves go to disk.
"""
import argparse
from contextlib import contextmanager
import multiprocessing
import os
from pathlib import Path
import subprocess

# Leave the command menu up. No move needs to run to time either send-out.
SCENES = {
    "gym": "156 12,0 96 " + "8,0 16 " * 32 + "168",
    "wild": "156 12,0 62 72 10,0 42 10,0 78 10,0 82 10,0 216",
    # The default Blue & Red tournament team is drawn at boot. Two steps
    # left on Opponent select Butch & Cassidy with fixed starting species.
    "doubles": ("156 12,1 66 12,11 32 10,7 20 10,5 20 10,6 20 10,6 20 12,3 160 "
                + "10,0 32 " * 15 + "150"),
}
FRAME_BYTES = 320 * 240 * 4


def play(path, fixture, inputs, output):
    os.environ.update(IW_DRAM='8', IW_TIME='14:00:00')
    import n64
    from cart_restart import install_flash
    n64.start(path)
    try:
        if fixture is not None:
            install_flash(fixture)
        for command in inputs.split():
            length, *keys = map(int, command.split(','))
            for _ in range(length):
                raw, w, h, pitch = n64.advance(set(keys))
                assert (w, h, pitch, n64.pix) == (640, 240, 2560, 1)
                # Same sampling as record.save_picture, including repeated frames.
                output.send_bytes(memoryview(raw).cast('I')[::2].tobytes())
    finally:
        n64.finish()
        output.close()


@contextmanager
def replay(path, fixture, inputs):
    # A fresh core for each cartridge. Back pressure bounds memory even
    # when one core boots much faster or the caller is inspecting a frame.
    ctx = multiprocessing.get_context('spawn')
    channel, output = ctx.Pipe(duplex=False)
    child = ctx.Process(target=play, args=(path, fixture, inputs, output))
    child.start()
    output.close()
    try:
        yield channel
        child.join(15)
        if child.exitcode != 0:
            raise RuntimeError(f'{path} exited with code {child.exitcode}')
    finally:
        channel.close()
        if child.is_alive():
            child.terminate()
            child.join()


def command_visible(frame):
    # The right edge of the selected Battle command alternates between
    # two shades of gold. The darker row below it rules out a yellow flash.
    def pixel(x, y):
        offset = (320*y+x)*4
        return frame[offset:offset+3]
    return (all(pixel(x, y) in (b'\x20\xd0\xf8', b'\x38\xe0\xf8')
                for x, y in ((283, 138), (292, 150), (300, 155), (305, 141))) and
            pixel(300, 164)[2] < 100)


def compare(reference, current, view=None, *, scene='gym'):
    from cart_restart import gym_fixture
    inputs = SCENES[scene]
    count = sum(int(group.split(',')[0]) for group in inputs.split())
    fixture = None  # Doubles starts at Battle Practice on a fresh cartridge.
    if scene == 'gym':
        fixture = gym_fixture()
    elif scene == 'wild':
        fixture = subprocess.check_output(['build/expedition', 'register'])
    arrival = [None, None]
    consecutive = [0, 0]
    previous = [None, None]
    run = [0, 0]
    longest = [0, 0]
    differences = []
    with replay(reference, fixture, inputs) as left, replay(current, fixture, inputs) as right:
        for vi in range(1, count+1):
            frames = []
            for i, source in enumerate((left, right)):
                if not source.poll(60):
                    raise TimeoutError(f'No scanout from core {i} at refresh {vi}')
                frame = source.recv_bytes(FRAME_BYTES)
                assert len(frame) == FRAME_BYTES
                # Ignore the cold boot and the initial wait at the title.
                if vi > 300 and arrival[i] is None and not consecutive[i]:
                    run[i] = run[i]+1 if frame == previous[i] else 1
                    longest[i] = max(longest[i], run[i])
                    previous[i] = frame
                if arrival[i] is None:
                    consecutive[i] = consecutive[i]+1 if command_visible(frame) else 0
                    if consecutive[i] == 4:
                        arrival[i] = vi-3
                frames.append(frame)
            if frames[0] != frames[1]:
                differences.append(vi)
            if view:
                view(vi, *frames)
    print(f'{scene} | {count-len(differences)} / {count} identical native scanouts')
    print(f'First Battle command at refresh {arrival[0]} before and {arrival[1]} after')
    print(f'Longest repeated frame after refresh 300: {longest[0]} refreshes before and {longest[1]} after')
    if None in arrival or min(arrival) < 400:
        raise AssertionError('Expected the Battle command after the introduction')
    if arrival[1] > arrival[0]:
        raise AssertionError(f'Battle menu {arrival[1]-arrival[0]} refreshes later')
    if longest[1] > longest[0]:
        raise AssertionError(f'Longest hold increased by {longest[1]-longest[0]} refreshes')
    return differences


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference', type=Path)
    parser.add_argument('candidate', type=Path, nargs='?', default=Path('IslandWalker64.z64'))
    parser.add_argument('--scene', choices=tuple(SCENES), help='run only one encounter')
    args = parser.parse_args()
    for scene in ([args.scene] if args.scene else SCENES):
        compare(args.reference, args.candidate, scene=scene)
