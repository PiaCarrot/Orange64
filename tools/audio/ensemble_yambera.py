"""Revoice the two original four-channel Yambera scores for the compact bank."""
from pathlib import Path

from .ensemble_bends import phrases, play
from .score_names import DRIVER_CUES

SOURCE = Path(__file__).resolve().parents[2] / 'art' / 'music'


def source(title):
    # The native export keeps both pulse parts, wave and noise separate.
    # It expands the source calls and nested loops, including the long
    # rests before the noise channel enters in each version.
    from trainer_score import Program, score
    return score(title, Program(dict(DRIVER_CUES)[title], SOURCE), True)


def arrange(c):
    # Preserve every source gate. Only the night lead requests vibrato.
    vibrato = {(t, n.pitch): (n, beat, delay)
               for src, t, _, _, _, n, beat, _, _, delay
               in phrases(dict(DRIVER_CUES)[c.name], SOURCE) if src == 1 and n.vib}
    for t, duration, ch, key, velocity in c.original:
        if ch == 0 and (t, key) in vibrato:
            note, beat, delay = vibrato.pop((t, key))
            play(c, ch, t, key, duration, velocity, note, beat, None, None, delay)
        else:
            c.note(ch, t, key, duration, velocity)
    assert not vibrato


DAY = {
    0: (114, 'Steel pan', 53, 96),
    2: (25, 'Acoustic guitar', 85, 103),
    3: (32, 'Finger bass', 64, 115),
    9: (8, 'Island kit', 69, 94),
}
NIGHT = {
    0: (79, 'Ocarina', 53, 92),
    2: (8, 'Harp', 85, 112),
    3: (32, 'Finger bass', 64, 110),
    9: (8, 'Island kit', 69, 86),
}
ARRANGEMENTS = {'Yambera': (DAY, arrange), 'Yambera-Night': (NIGHT, arrange)}
