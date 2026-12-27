"""Map the original IslandWalker handheld channels onto existing patches."""
from .ensemble_bends import phrases, play
from .ensemble_yambera import SOURCE
from .score_names import DRIVER_CUES, INTRO_CUES


# The first attack after the snare fill is the poster cut.
ROCKET_BEAT = 88


def transcribe(c):
    # Retain both pulse parts, wave, noise, every rest, and the original
    # tempo map. The melodic patches share the existing cartridge bank.
    intro = c.name in INTRO_CUES
    expression = {(t, (0, 2, 3)[src-1]): (n, beat, sweep, slide, delay)
                  for src, t, _, _, _, n, beat, sweep, slide, delay
                  in phrases(dict(DRIVER_CUES)[c.name], SOURCE)
                  if src <= 3 and (intro or n.vib and c.name != 'Fukuhara-Cave')}
    for t, duration, ch, key, velocity in c.original:
        if c.name == 'Fukuhara-Cave' and ch == 9:
            # Use the kit's short metallic and shaker samples for these
            # two Game Boy noise attacks. Keep the source timing.
            key = {46: 78, 81: 82}.get(key, key)
        # Leave the last flute release on its own pitch wheel.
        voice = 6 if c.name == 'Orange-Opening' and ch == 2 and t >= ROCKET_BEAT else ch
        if (t, ch) in expression:
            note, beat, sweep, slide, delay = expression.pop((t, ch))
            if intro and voice == 0:
                c.pan(voice, t, note.pan)
            # A full Game Boy pulse wobble can pull these samples apart
            # by over half a semitone. Leave the actual scoops intact.
            play(c, voice, t, key, duration, velocity, note, beat, sweep, slide, delay,
                 vibrato_scale=.19 if intro else 1.)
        else:
            c.note(voice, t, key, duration, velocity)
    assert not expression


CAVES = {
    0: (11, 'Vibraphone', 83, 94),
    2: (49, 'Legato', 46, 92),
    3: (60, 'Low horns', 64, 86),
    9: (8, 'Island kit', 66, 87),
}
MOUNTAIN = {
    0: (10, 'Music box', 55, 91),
    2: (74, 'Flute', 78, 90),
    3: (49, 'Legato', 64, 101),
    9: (8, 'Island kit', 65, 86),
}
MOON = {
    0: (8, 'Harp echo', 31, 66),
    2: (8, 'Harp', 95, 99),
    3: (49, 'Legato', 64, 95),
}
# Channels 0/2/3/9 retain the source gates, with the second pulse handed to 6.
# The extra voices only double a particular existing part in unison.
OPENING = {
    0: (8, 'Harp', 41, 77),
    2: (74, 'Flute', 64, 72),
    3: (32, 'Finger bass', 64, 106),
    9: (16, 'Arena kit', 64, 110),
    1: (0, 'Piano', 81, 73),
    4: (46, 'Pizzicato', 42, 83),
    5: (79, 'Ocarina', 46, 90),
    6: (27, 'Rocket electric', 60, 103),
}
TITLE = {
    0: (0, 'Piano', 64, 98),
    2: (27, 'Lead electric', 64, 89),
    3: (32, 'Finger bass', 64, 104),
    9: (16, 'Arena kit', 64, 99),
    1: (0, 'Piano treble', 82, 81),
    4: (27, 'Rhythm electric', 35, 71),
    5: (8, 'Harp', 42, 56),
}


def opening(c):
    transcribe(c)
    for t, length, part, key, v in c.original:
        # Let the harp carry the surface shimmer alone. The shorter
        # plucked notes answer the bass as the gull reaches the harbour.
        if part == 0 and 51 <= t < 82 and key <= 71:
            c.note(4, t, key, length, v)
        if part != 2:
            continue
        if key <= 79 and (t < 16 or length >= .5):
            level = .65 if t < 16 else .72 if t >= 96 else 1
            strength = round(v*level)
            c.note(1, t, key, length, strength*(.55 if t >= ROCKET_BEAT else 1))
        # Leave space for the guitar entrance. Ocarina returns quietly
        # under the last sustained notes before the starter montage.
        if key <= 70 and (t < 16 or 54 <= t < 70 or t >= 96):
            c.note(5, t, key, length, v*(.80 if t < 16 else .66 if t >= 96 else 1))


def title(c):
    transcribe(c)
    for t, length, part, key, v in c.original:
        # The guitar takes the second pulse. Let piano pick out the
        # attacks, with a quieter second guitar on the low responses.
        if part == 2 and (t < 16 or length >= .5):
            c.note(1, t, key, length, v*(.88 if t < 16 else 1))
        if part == 0 and 54 <= key <= 68:
            c.note(4, t, key, length, v)
        if part == 2 and key <= 75 and length >= .75:
            c.note(5, t, key, length, v)


ARRANGEMENTS = {
    'Fukuhara-Cave': (CAVES, transcribe),
    'Mt-Navel': (MOUNTAIN, transcribe),
    'Blood-Moon': (MOON, transcribe),
    'Orange-Opening': (OPENING, opening),
    'Orange-Title': (TITLE, title),
}
