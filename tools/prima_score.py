"""Arrange the Route 49 encounter with Aunt Prima for IslandWalker64.

Run python tools/prima_score.py [path-to-IslandWalker] or add --check.
The two originals are audio/music/orange/lorelei{,aftercatch}.asm in
IslandWalker 1e5e31b8ff7adea24c2ee4111c36d29d61c0054b. The second cue
calls into all four channels of the first. maps/Route49.asm resumes that
shorter pickup only when the player chose the catch demonstration.
"""
import argparse
from pathlib import Path

from battle_score import CartridgeScore, SOURCE, OUT, TICKS, decode, make_midi, MidiFile

TITLES = ("Prima Theme", "Prima After")
INTRO_BEATS = (4, 2)
LOOP_BEATS = 80


def read_cues(source):
    music = source / "audio/music/orange"
    if not music.is_dir():
        music = source
    theme = CartridgeScore(music / "lorelei.asm")
    after = CartridgeScore(music / "loreleiaftercatch.asm", shared=theme)
    for index, score in enumerate((theme, after)):
        assert score.us_per_quarter == 445775
        start = INTRO_BEATS[index]*TICKS
        notes = decode(score, start, LOOP_BEATS*TICKS)
        if not index:
            # Two envelope $00 commands prime pulse 1 and the wave channel
            # at t=0. They occupy time but produce no sound. The other pulse
            # and the noise kit start immediately.
            for ch in (1, 3):
                muted = notes[ch].pop(0)
                assert muted.start == 0 and muted.env == 0 and muted.span == 12
        counts = tuple(len(notes[ch]) for ch in (1, 2, 3, 4))
        assert counts == ((142, 128, 213, 250), (134, 125, 208, 245))[index]
        yield TITLES[index], score, start, notes


def voice(ch, note, intro):
    """Keep the melody, bass, percussion and stereo answers in four voices."""
    p = note.pitch
    t = note.start - intro
    accent = 6 if t % (4*TICKS) == 0 else 3 if t % TICKS == 0 else 0
    if ch == 4:
        # Drumkit3's Snare12, Snare13, Snare14, Kick1 and Drum28.
        assert note.duty == 3
        key, level = {1:(38, 76), 2:(37, 57), 3:(39, 68), 4:(36, 88), 8:(42, 66)}[p]
        return "kit", key, level + accent, .78
    if ch == 3:
        # The wave sample is $9 throughout both bodies. The after-catch
        # pickup omits the duty-cycle write, which only affects pulse audio.
        assert note.env == 0x19
        return "bass", p - 12, 85 + accent, .84
    if ch == 1:
        # The lower line jumps from right to left, then closes in unison.
        if note.duty == 0:
            return ("bells" if note.pan == 87 else "mallets"), p, 81 + accent, .85
        if note.pan == 41:
            return "mallets", p, 89 + accent, .86
        if note.pan == 87:
            return "nylon", p, 87 + accent, .89
        return "pizz", p, 81 + accent, .90
    # Keep the high sustained notes on bamboo flute. The fast figures and
    # the second pulse's contrasting duty use music box and steel drums.
    assert ch == 2
    if note.span == 6:
        return "bells", p, 67 + (note.env >> 4) + accent, .86
    if note.duty == 2 or note.span <= 24:
        return "pan", p, 83 + accent, .90
    return "flute", p, (68 if p > 80 else 74) + accent, .96


def export(source, check=False):
    common = None
    for title, score, start, channels in read_cues(source):
        # Check equivalent sounding events at the same loop-relative tick
        # for the shared 80 beats, including the timbre and gate decisions.
        body = [(ch, n.start - start, n.span, voice(ch, n, start))
                for ch, notes in channels.items() for n in notes if n.start >= start]
        assert len(body) == 708 and (common is None or body == common)
        common = body
        for original, folder in ((True, SOURCE), (False, OUT)):
            mid = make_midi(title, score, start, LOOP_BEATS*TICKS, channels, original,
                            lambda ch, n: voice(ch, n, start))
            path = folder / (title.replace(" ", "-") + ".mid")
            if not check:
                mid.save(path)
            stored = MidiFile(path)
            assert (stored.type, stored.ticks_per_beat, stored.tracks) == (
                mid.type, mid.ticks_per_beat, mid.tracks), path
            print(path.name, len(mid.tracks) - 1, "parts,", sum(map(len, channels.values())),
                  "notes,", start // TICKS, "+", LOOP_BEATS, "beats,", round(mid.length, 3), "s")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, nargs="?", default=SOURCE)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    export(args.source, args.check)
