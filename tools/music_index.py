"""Index the editable scores and listening copies in cartridge order."""
from argparse import ArgumentParser
from pathlib import Path
from library import library
import wave
from audio.score_names import BANK_TRACKS, CUES

MUSIC = library('music')
# The classic desktop release ends at the original instrument bank.
# Later cartridge arrangements don't have a corresponding desktop export.
CLASSIC_CUES = tuple((title, asm) for title, asm in CUES if title in BANK_TRACKS)

def clock(seconds):
    minutes, seconds = divmod(seconds, 60)
    return f"{minutes}:{seconds:02d}"

def catalogue():
    entries, total = [], 0
    for number, (name, source) in enumerate(CLASSIC_CUES, 1):
        with wave.open(str(MUSIC / (name + ".wav"))) as preview:
            assert (preview.getnchannels(), preview.getframerate(), preview.getsampwidth()) == (2, 44100, 2), name
            total += preview.getnframes()
            duration = clock(round(preview.getnframes() / preview.getframerate()))
        for path in (name + ".mid", "Source/" + name + ".mid", "Source/" + source + ".asm"):
            assert (MUSIC / path).stat().st_size > 0, path
        title = name.replace("-", " ")
        entries.append(f"| {number:02d} | [{title}]({name}.wav) | {duration} | [MIDI]({name}.mid) | "
                       f"[MIDI](Source/{name}.mid) · [ASM](Source/{source}.asm) |")
    return "\n".join([
        "# Classic score archive",
        "",
        f"{len(entries)} tracks · {clock(round(total / 44100))} of desktop previews · "
        "[SoundFont](IslandWalker64.sf2) · [Instrument and playback notes](README.md)",
        "",
        "Select a title for the classic desktop mix. The source column contains the original score and its MIDI transcription. "
        "The current cartridge uses a new ensemble arrangement of each track in the same order. "
        "Press **R** at the title and **C-down** in Battle Practice to hear them.",
        "",
        "| No. | Title | Time | Arrangement | Source |",
        "| ---: | --- | ---: | --- | --- |",
        *entries, ""
    ])

def music_index(check=False):
    path = MUSIC / "Tracks.md"
    text = catalogue()
    if check:
        assert path.read_text(encoding="utf8") == text, "Run python tools/music_index.py"
    else:
        path.write_bytes(text.encode("utf8"))
    print(text.splitlines()[2].split("[")[0].strip(" ·"))

if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("--check", action="store_true")
    music_index(cli.parse_args().check)
