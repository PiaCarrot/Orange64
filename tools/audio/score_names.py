"""Cartridge cue IDs and source names used by the build, tests and importer."""
from pathlib import Path
import re

DEFINITION = Path(__file__).resolve().parents[2] / "src" / "scores.def"
CARTRIDGE = re.findall(r'^CUE\((\w+), "([\w-]+)", "([\w.-]+)"\)$',
                    DEFINITION.read_text(encoding="utf-8"), re.M)
# The comparison album pairs GBC editor exports with their N64 versions.
# Source filenames with extensions bypass the archived editor MIDI stage.
TRACKS = tuple(cue for _, cue, _ in CARTRIDGE)
SCORES = [row for row in CARTRIDGE if "." not in row[2]]
CUES = tuple((cue, asm) for tag, cue, asm in SCORES)
GBC_TRACKS = tuple(cue for cue, _ in CUES)
# Keep the established sample set and its trim points fixed. Later
# arrangements stay inside these instruments' original key ranges.
BANK_TRACKS = TRACKS[:TRACKS.index("Soaring")]
PINKAN_TRACKS = TRACKS[TRACKS.index("Mandarin-North"):TRACKS.index("Ho-Oh")]
# Dive, Yambera, the eastern caves and the opening cues read assembly
# directly. Soaring and Ho-Oh come from MIDI files and have no GBC take.
DRIVER_CUES = tuple((title, Path(stem).stem) for _, title, stem in CARTRIDGE
                    if not stem.endswith('.mid'))
MEDALS = tuple(title for tag,title,_ in SCORES if tag.startswith('MEDAL_'))
INTRO_CUES = tuple(title for tag,title,_ in CARTRIDGE if tag in ('OPENING','TITLE'))
ONE_SHOTS = frozenset(('Heal', *MEDALS, *INTRO_CUES))
SFX_STEMS = frozenset(stem for _,title,stem in SCORES if title in MEDALS)
ONE_SHOT_STEMS = frozenset(stem for title,stem in DRIVER_CUES if title in ONE_SHOTS)
assert TRACKS[60:65] == MEDALS
assert len(TRACKS) == len(set(TRACKS)) == len(set(row[0] for row in CARTRIDGE))
assert SCORES[0][0] == "VALENCIA" and SCORES[12][0] == "ORANGE_TRAINER_BATTLE"
