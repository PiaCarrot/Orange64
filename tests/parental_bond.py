"""Replay the Mega Kangaskhan practice battle with only controller inputs.

Run IW_DRAM=4 /usr/bin/python3 -B tests/parental_bond.py after a normal build.
Both the native inspection images and the clip go under build/parental/.
"""
import os
import subprocess
from pathlib import Path

from record import n64, save_picture


def play(n, *buttons):
    for _ in range(n):
        frame = n64.advance(set(buttons))
    return frame


def press(*buttons):
    for key in buttons:
        play(8, key)
        play(14)


def select_pair(out):
    play(183)
    press(11)
    play(20)
    press(7, 7, 5, 0, 11, 11, 7, 7, 7, 0)
    save_picture(out/'target.png', play(1))
    press(5, 0, 0, 0, 11, 11, 7, 5, 0)
    save_picture(out/'user.png', play(1))
    press(1, 1)
    save_picture(out/'lobby.png', play(1))
    press(3)
    save_picture(out/'ready.png', play(825))
    press(12, 0)
    save_picture(out/'move.png', play(1))


def record():
    os.environ.setdefault('IW_TIME', '12:30:00')
    out = Path('build/parental')
    out.mkdir(parents=True, exist_ok=True)
    sound, video, clip = out/'game.raw', out/'video.mp4', out/'Parental-Bond.mp4'
    n64.start(os.getenv('IW_ROM', 'IslandWalker64.z64'), sound)
    process = None
    try:
        select_pair(out)
        process = subprocess.Popen([
            'ffmpeg', '-loglevel', 'error', '-y', '-f', 'rawvideo', '-pixel_format', 'bgr0',
            '-framerate', '30', '-video_size', '640x240', '-i', 'pipe:0', '-vf',
            'scale=960:720:flags=neighbor,setsar=1,format=yuv420p',
            '-c:v', 'libx264', '-preset', 'veryfast', '-crf', '14', str(video)
        ], stdin=subprocess.PIPE)
        skip = n64.audio_out.tell() // 4
        frames = 0
        for vi in range(772):
            # A confirms Outrage. Advance through both hits without skipping.
            frame = n64.advance({0} if vi < 8 else set())
            if vi % 2:
                continue
            data, width, height, pitch = frame
            assert (width, height, pitch, n64.pix) == (640, 240, 2560, 1)
            if vi % 20 == 0 or 408 <= vi <= 466 or 636 <= vi <= 776:
                save_picture(out/f'{vi:03d}.png', frame)
            process.stdin.write(data)
            frames += 1
        refresh, rate = n64.timing()
    finally:
        if process:
            process.stdin.close()
        n64.finish()
    assert process.wait() == 0
    assert 59 < refresh < 61 and 22000 < rate < 22100
    hz = round(rate * 60 / refresh)
    duration = frames / 30
    drift = (sound.stat().st_size // 4 - skip) / hz - duration
    assert abs(drift) < .12, drift
    subprocess.run([
        'ffmpeg', '-loglevel', 'error', '-y', '-i', str(video),
        '-f', 's16le', '-ar', str(hz), '-ac', '2',
        '-skip_initial_bytes', str(skip*4), '-i', str(sound), '-codec:v', 'copy',
        '-c:a', 'aac', '-b:a', '128k', '-ar', '44100', '-af', 'apad',
        '-t', f'{duration:.6f}', '-movflags', '+faststart', str(clip)
    ], check=True)
    print(clip, n64.memory, 'MiB', frames, 'frames', duration, 'seconds', 'drift', drift)


if __name__ == '__main__':
    record()
