"""Exercise the production Music Room through the controller only."""
from array import array
from math import ceil
import os
from pathlib import Path
import sys
from zlib import crc32
import n64
from record import save_picture
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from library import use_sdk_packages
use_sdk_packages('synth')
import mido
from audio.score_names import ONE_SHOTS, TRACKS


def hold(vi, *buttons):
    for _ in range(vi):
        frame = n64.advance(set(buttons))
    return frame


def strip(frame, x0, x1, y0, y1):
    data, w, h, pitch = frame
    assert (w, h, pitch) == (640, 240, 2560)
    return crc32(b"".join(data[y*pitch+8*x0:y*pitch+8*x1] for y in range(y0, y1)))


def run():
    out = Path(os.getenv("IW_REPLAY_DIR", "build/music-room"))
    out.mkdir(parents=True, exist_ok=True)
    raw = out/"game.raw"
    n64.start(os.getenv("IW_ROM", "IslandWalker64.z64"), raw)
    names, numbers, clips, tails = {}, {}, [], []
    try:
        hold(182)
        hold(12, 11)  # R from the title
        start = hold(34)
        lobby = strip(start, 16, 300, 9, 28)
        hold(11, 21)  # C-down
        header = strip(hold(18), 16, 162, 9, 28)
        assert header != strip(start, 16, 162, 9, 28)
        for i in range(len(TRACKS)):
            track = (TRACKS.index("Ivy-Lab")+i) % len(TRACKS)
            if i:
                hold(7, 5)
                hold(6)
                hold(7, 0)
            hold(42)
            begin = n64.audio_out.tell()
            shot = hold(32)
            name = strip(shot, 20, 190, 34, 50)
            number = strip(shot, 222, 310, 11, 24)
            assert strip(shot, 16, 162, 9, 28) == header
            assert name not in names and number not in numbers, (track, names.get(name), numbers.get(number))
            names[name] = track
            numbers[number] = track
            save_picture(out/(TRACKS[track]+".png"), shot)
            hold(33)
            clips.append((track, begin, n64.audio_out.tell()))
            if TRACKS[track] in ONE_SHOTS:
                # The opening plays for nearly fifty seconds. Wait for
                # this score's actual end before measuring a silent tail.
                duration = mido.MidiFile(Path('filesystem')/(TRACKS[track]+'.mid')).length
                # Leave the one-shot selected after its end, replay it on
                # the same row, then interrupt a third performance early.
                for _ in range(2):
                    hold(ceil(duration*60))
                    start_tail = n64.audio_out.tell()
                    hold(38)
                    tails.append((start_tail, n64.audio_out.tell()))
                    hold(7, 0)
                    hold(12)
                    begin = n64.audio_out.tell()
                    hold(53)
                    clips.append((track, begin, n64.audio_out.tell()))
                hold(7, 0)
                hold(9)
            if i % 8 == 0:
                print(i+1, TRACKS[track], flush=True)
        hold(9, 5)
        hold(8)
        hold(9, 0)
        assert names[strip(hold(41), 20, 190, 34, 50)] == TRACKS.index("Ivy-Lab")
        hold(10, 12)
        hold(65)
        quiet = n64.audio_out.tell()
        off = strip(hold(59), 237, 305, 34, 50)
        end = n64.audio_out.tell()
        hold(10, 12)
        assert strip(hold(60), 237, 305, 34, 50) != off
        hold(10, 1)
        assert strip(hold(29), 16, 300, 9, 28) == lobby
    finally:
        n64.finish()
    data = raw.read_bytes()
    def rms(a, b):
        pcm = array("h", data[a:b])
        assert pcm and max(map(abs, pcm)) < 32767
        return (sum(x*x for x in pcm)/len(pcm))**.5
    noise = rms(quiet, end)
    assert noise < 150, ("mute noise", noise)
    assert len(tails)==2*len(ONE_SHOTS) and max(rms(a,b) for a,b in tails)<3
    for track, a, b in clips:
        level = rms(a, b)
        assert level > max(120, noise * 2), (track, TRACKS[track], level, noise)
    print(f"{len(names)} distinct track names and number labels, music audible, mute RMS {noise:.1f}, exit OK")


if __name__ == "__main__":
    run()
