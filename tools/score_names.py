"""Cartridge cue IDs and source names used by the build, tests and importer."""
from pathlib import Path
import re

DEFINITION = Path(__file__).resolve().parents[1] / "src" / "scores.def"
CARTRIDGE = re.findall(r'^CUE\((\w+), "([\w-]+)", "([\w.-]+)"\)$',
                    DEFINITION.read_text(encoding="utf-8"), re.M)
# The comparison album pairs GBC editor exports with their N64 versions.
# The two ride cues are arranged directly from the files in scores.def.
TRACKS = tuple(cue for _, cue, _ in CARTRIDGE)
SCORES = [row for row in CARTRIDGE if "." not in row[2]]
CUES = tuple((cue, asm) for tag, cue, asm in SCORES)
GBC_TRACKS = tuple(cue for cue, _ in CUES)
# Dive also has a CGB performance, although its arrangement reads assembly
# directly. The MIDI-only Soaring has no second recording to compare.
DRIVER_CUES = tuple((title, Path(stem).stem) for _, title, stem in CARTRIDGE
                    if not stem.endswith('.mid'))
MEDALS = tuple(title for tag,title,_ in SCORES if tag.startswith('MEDAL_'))
ONE_SHOTS = frozenset(('Heal', *MEDALS))
SFX_STEMS = frozenset(stem for _,title,stem in SCORES if title in MEDALS)
ONE_SHOT_STEMS = frozenset(stem for _,title,stem in SCORES if title in ONE_SHOTS)
assert TRACKS[60:65] == MEDALS
assert len(TRACKS) == len(set(TRACKS)) == len(set(row[0] for row in CARTRIDGE))
assert SCORES[0][0] == "VALENCIA" and SCORES[12][0] == "ORANGE_TRAINER_BATTLE"
