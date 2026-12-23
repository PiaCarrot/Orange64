"""Arrange the four starter scene scores for the shared IslandWalker64 bank.

Run python tools/intro_score.py. The source checkout is IslandWalker
1e5e31b8ff7adea24c2ee4111c36d29d61c0054b. mom.asm and showmearound.asm
come from audio/music. The other two sources are in audio/music/orange.
"""
from battle_score import CartridgeScore, SOURCE, TICKS, decode, save

# engine/menus/intro_menu.asm selects the original Route 24 cue for Ivy's
# opening speech. Both lab floors and the menu use Riding Lapras.
# Boundaries are in quarter notes. Some channels repeat earlier than others.
SCENES = (
    ("Ivy Intro", "route24gbs", 4, 56, 443, (4, 4)),
    ("Mom", "mom", 2, 8, 45, (4, 4)),
    ("Ivy Lab", "ridinglapras", 12, 21, 176, (3, 4)),
    ("Ivy Tour", "showmearound", 8, 48, 308, (4, 4)),
)

# Bring the sparser arrangements close to the level of Valencia's theme,
# keeping the original dynamics and the same CC7 mix as the outdoor scores.
VELOCITY = {"route24gbs": 6, "mom": 9, "ridinglapras": 7, "showmearound": 9}


def percussion(note):
    # audio/drumkits.asm. Distinguish the three snare attacks during
    # Ivy's speech, the two closed hats in the lab, and the tour's hand drums.
    key, vel = {
        0: {4: (37, 50), 9: (38, 61), 10: (39, 65)},
        1: {5: (42, 47), 6: (42, 63)},
        3: {3: (38, 66), 4: (36, 78), 7: (64, 66), 8: (37, 61)},
    }[note.duty][note.pitch]
    return "kit", key, vel + (4 if note.start % TICKS == 0 else 0), .78


def scene_voice(song, channel, note):
    if channel == 4:
        return percussion(note)
    key = note.pitch
    accent = VELOCITY[song] + (5 if note.start % TICKS == 0 else 0)
    if song == "route24gbs":
        if channel == 1:
            return ("pizz" if note.duty == 0 else "nylon"), key, 77 + accent, .90
        if channel == 2:
            if note.span >= 24:
                return "flute", key, 76 + accent, .97
            return "pan", key, 80 + accent, .91
        # The wave part trades its low ostinato for quick high arpeggios
        # under the middle phrases. Keep these pitches in their source octave.
        if key >= 76:
            return "bells", key, 63 + accent, .73
        if key >= 48:
            return "mallets", key, 72 + accent, .86
        return "bass", key, 77 + accent, .87
    if song == "mom":
        # Mom has three channels. Keep the two opening flourishes on
        # opposing sides of the stereo field, then follow the melody down.
        if channel == 2:
            if note.start < 24:
                return "bells", key, 83 + accent, .91
            if note.span >= 48:
                return "flute", key, 80 + accent, .94
            return "nylon", key, 85 + accent, .90
        if key < 48:
            return "bass", key - 12, 76 + accent, .88
        return "mallets", key, 82 + accent, .85
    if song == "ridinglapras":
        if channel == 1:
            if note.duty == 1:
                return "flute", key, 64 + accent, .96
            return "pizz", key, 76 + accent, .87
        if channel == 2:
            return ("pan" if note.span >= 48 else "nylon"), key, 82 + accent, .91
        return "bass", key - 12, 78 + accent, .84
    assert song == "showmearound"
    if channel == 1:
        return ("bells" if note.start < 8 * TICKS else "pizz"), key, 76 + accent, .89
    if channel == 2:
        if key >= 79 or note.span >= 48:
            return "flute", key, 68 + accent, .93
        return "pan", key, 82 + accent, .87
    if key >= 60:
        return "mallets", key, 76 + accent, .79
    return "bass", key - 12, 81 + accent, .85


def export():
    for title, source, intro, repeat, count, meter in SCENES:
        score = CartridgeScore(SOURCE / (source + ".asm"))
        start, period = intro * TICKS, repeat * TICKS
        notes = decode(score, start, period)
        assert sum(map(len, notes.values())) == count
        save(title, score, start, period, notes,
             lambda ch, n: scene_voice(source, ch, n), meter)


if __name__ == "__main__":
    export()
