"""Arrange IslandWalker's three Orange Islands wild battle cues for SF64.

Run python tools/battle_score.py from the N64 project. Original sources
come from audio/music/orange in IslandWalker revision 1e5e31b8ff7adea24c2ee4111c36d29d61c0054b.
The selection rule is PlayBattleMusic in engine/battle/start_battle.asm.
"""
from collections import defaultdict

from island_music import BASE, OUT, NOTES, PPQ, REFRESH, TICKS, Score, number
from arrange import PARTS, SOURCE_PARTS, MidiFile, MidiTrack, MetaMessage, Message, header

SOURCE = OUT / "Source"
FILES = ("orangewild", "orangewildnight", "orangewildhighlvl")
TITLES = ("Wild Battle", "Wild Battle Night", "Wild Battle High")


def packed(hi, lo):
    # macros/scripts/audio.asm note_type, volume_envelope and vibrato.
    hi, lo = number(hi), number(lo)
    return str((hi << 4) | (lo if lo >= 0 else (8 | -lo)))


def instructions(path):
    """Normalize RGBDS spelling variants before using the field score decoder."""
    aliases = {"callchannel": "sound_call", "loopchannel": "sound_loop",
               "endchannel": "sound_ret", "toggle_noise": "togglenoise",
               "duty_cycle": "dutycycle", "drum_speed": "notetype", "pitch_offset": "tone"}
    scope = ""
    for line in path.read_text(encoding="utf-8-sig").splitlines():
        line = line.partition(";")[0].strip()
        if not line:
            continue
        if line.endswith(":"):
            name = line.rstrip(":")
            if not name.startswith("."):
                scope = name
            yield "label", [scope + name if name.startswith(".") else name]
            continue
        op, *args = line.replace(",", " ").split()
        op = aliases.get(op, op)
        args = [scope + arg if arg.startswith(".") else arg for arg in args]
        if op == "musicheader":
            op, args = "channel", args[1:]
        elif op == "note_type":
            op, args = "notetype", [args[0], packed(*args[1:])]
        elif op == "volume_envelope":
            op, args = "intensity", [packed(*args)]
        elif op == "soundinput":
            # Legacy spelling in the Mart intro. NR10 bit 3 lowers pitch.
            value = number(args[0])
            shift = value & 7
            op, args = "pitch_sweep", [str((value >> 4) & 7),
                                       str(-shift if value & 8 else shift)]
        elif op == "vibrato" and len(args) == 3:
            args = [args[0], packed(*args[1:])]
        elif op == "drum_note":
            op, args = "note", [NOTES[number(args[0]) - 1], args[1]]
        elif op == "rest":
            op, args = "note", ["__", args[0]]
        elif op == "sound_duty":
            # An alternating pulse shape affects timbre, not MIDI pitch.
            op, args = "dutycycle", [str(int(args[0].replace("%", ""), 2))]
        yield op, args


class CartridgeScore(Score):
    """Link shared subroutines and local labels into Score.channel's stream."""
    def __init__(self, path, tune=None, shared=None):
        self.name = path.stem
        self.code = list(shared.code) if shared else []
        self.labels = dict(shared.labels) if shared else {}
        headers = defaultdict(dict)
        tempos = {}
        repeat = []
        for op, args in instructions(path):
            if op == "label":
                label = args[0]
                self.labels[label] = len(self.code)
            elif op == "channel":
                headers[label][number(args[0])] = args[1]
            elif op == "channel_count":
                continue
            elif op == "tempo":
                tempos[label] = number(args[0])
            elif op == "rept":
                repeat.append((len(self.code), number(args[0])))
            elif op == "endr":
                start, n = repeat.pop()
                self.code.extend(self.code[start:] * (n - 1))
            elif op == "sound_loop" and number(args[0]):
                self.code.extend(self.code[self.labels[args[1]]:] * (number(args[0]) - 1))
            elif op == "sound_loop" and args[1].endswith(".body"):
                # Night's four channel headers jump to the daytime bodies.
                # Preserve the new duty, tempo, panning and soft noise kit.
                self.link_body(args[1])
            elif op == "sound_call" and args[0] in self.labels and args[0].endswith("_loop") and (
                    label in headers[tune or next(iter(headers))].values()):
                self.link_body(args[0])
            else:
                self.code.append((op, args))
        assert not repeat
        self.channels = headers[tune or next(iter(headers))]
        self.tempo, = (tempos[label] for label in self.channels.values() if label in tempos)
        self.us_per_quarter = round(1.e6 * TICKS * self.tempo / 256 / REFRESH)

    def link_body(self, label):
        first = self.labels[label]
        end = next(i + 1 for i in range(first, len(self.code))
                   if self.code[i][0] == "sound_loop")
        offset = len(self.code) - first
        for key, pos in list(self.labels.items()):
            if first <= pos < end:
                self.labels[key] += offset
        self.code.extend(self.code[first:end])


def battle_scores():
    day = CartridgeScore(SOURCE / (FILES[0] + ".asm"))
    night = CartridgeScore(SOURCE / (FILES[1] + ".asm"), shared=day)
    high = CartridgeScore(SOURCE / (FILES[2] + ".asm"))
    return day, night, high


def decode(score, start, period):
    """Require a note boundary on every channel and a second identical pass."""
    channels = {}
    stop = start + period
    for ch in score.channels:
        _, initial = score.channel(ch, 2)
        span = initial[1] - initial[0]
        assert span > 0 and period % span == 0 and start >= initial[0], (ch, initial)
        notes, marks = score.channel(ch, (stop + period) // span + 2)
        assert all(b - a == span for a, b in zip(marks, marks[1:]))
        assert all(not n.start < t < n.start + n.span for t in (start, stop) for n in notes)
        def phrase(base):
            return [(n.start - base, n.span, n.pitch, n.env, n.duty, n.pan, n.vib)
                    for n in notes if base <= n.start < base + period]
        assert phrase(start) == phrase(stop), (score.name, ch)
        channels[ch] = [n for n in notes if n.start < stop]
    assert any(n.start == start for notes in channels.values() for n in notes)
    return channels


def make_midi(title, score, start, period, notes, original, arrange, meter=(4, 4), instruments=None):
    """One Note On per audible source note. Leave tails to the SoundFont."""
    scale, remainder = divmod(PPQ, TICKS)
    assert not remainder
    end = (start + period) * scale
    mid = MidiFile(type=1, ticks_per_beat=PPQ)
    conductor = header(title, score, start * scale, end)
    conductor[1] = MetaMessage("time_signature", numerator=meter[0], denominator=meter[1])
    mid.tracks.append(conductor)
    parts = defaultdict(list)
    for ch, events in notes.items():
        for n in events:
            part, key, velocity, gate = arrange(ch, n)
            if original:
                part = SOURCE_PARTS[ch]
                if ch != 4:
                    key = n.pitch
                    velocity = 78 + 3 * (n.env >> 4)
            # Keep releases exactly on the markers. The type-0 converter
            # moves these releases before the marker and subsequent attacks.
            on = n.start * scale
            duration = n.span * scale
            if not original and on + duration not in (start * scale, end):
                duration = min(duration - 1, max(1, round(duration * gate)))
            assert 0 <= key < 128 and 1 <= velocity < 128 and duration > 0
            parts[part].extend(((on, 1, key, velocity), (on + duration, 0, key, 0)))
    for part, (channel, program, name, pan, volume) in (PARTS if original or instruments is None else instruments).items():
        if part not in parts:
            continue
        if original:
            source = next(k for k, v in SOURCE_PARTS.items() if part == v)
            name = ("", "Pulse 1", "Pulse 2", "Wave", "Noise")[source]
        tr = MidiTrack()
        mid.tracks.append(tr)
        tr.append(MetaMessage("track_name", name=name))
        tr.append(Message("program_change", channel=channel, program=program))
        for ctrl, value in ((7, volume), (10, pan), (91, 22)):
            tr.append(Message("control_change", channel=channel, control=ctrl, value=value))
        clock = 0
        held = set()
        for t, attack, key, velocity in sorted(parts[part]):
            if attack:
                assert key not in held, (name, key, t)
                held.add(key)
            else:
                held.remove(key)
            tr.append(Message("note_on" if attack else "note_off", channel=channel, note=key,
                              time=t - clock, velocity=velocity))
            clock = t
        assert not held and clock <= end
        tr.append(MetaMessage("end_of_track", time=end - clock))
    assert len(mid.tracks) == len(parts) + 1
    return mid


def save(title, score, start, period, notes, arrange, meter=(4, 4)):
    for original in (True, False):
        mid = make_midi(title, score, start, period, notes, original, arrange, meter)
        path = (SOURCE if original else OUT) / (title.replace(" ", "-") + ".mid")
        mid.save(path)
        assert MidiFile(path).tracks == mid.tracks
        print(path.relative_to(BASE), len(mid.tracks) - 1, "parts,",
              sum(map(len, notes.values())), "notes,", score.us_per_quarter, "us/qn,",
              start / TICKS, "+", period / TICKS, "beats,", round(mid.length, 3), "seconds")


def wild_voice(song, ch, note):
    """Split the pulse lines at their duty, envelope and phrase changes."""
    night = song == 1
    pitch, beat = note.pitch, note.start // TICKS
    accent = 7 if note.start % 192 == 0 else 4 if note.start % 48 == 0 else 0
    if ch == 4:
        # audio/drumkits.asm kits 3 and 9 have the same instruments. Our
        # kit maps the three snare timbres to snare, side stick and clap.
        assert note.duty == (9 if night else 3)
        key, strength = {1: (38, 78), 2: (37, 62), 3: (39, 66),
                         4: (36, 91), 12: (42, 86)}[pitch]
        return "kit", key, strength + accent - (15 if night else 0), .82
    if ch == 3:
        return "bass", pitch - 12, (79 if night else 86) + accent, .82
    if ch == 1:
        # Pulse 1 starts with the chromatic cascade, drops to the lower
        # harmony, then takes over the lead while the second pulse answers.
        if beat < 8:
            part = "bells" if night or pitch >= 89 else "mallets"
            return part, pitch, 87 + accent, .78
        if 104 <= beat < 136:
            return "flute", pitch, 70 + accent, .95
        if 40 <= beat < 104:
            part = "nylon" if night and pitch <= 75 else "mallets"
            return part, pitch, 85 + accent, .87
        part = "pizz" if pitch <= 79 else "mallets"
        return part, pitch, (63 if note.env >> 4 == 3 else 78) + accent, .87
    if beat < 8:
        return "pan", pitch, (73 if night else 80) + accent, .81
    if 104 <= beat < 136:
        return "nylon", pitch, 84 + accent, .94
    if night:
        part = "bells" if note.span <= 24 else "flute"
    elif 40 <= beat < 104:
        part = "flute" if note.span >= 48 else "pan"
    else:
        part = "nylon" if pitch <= 75 and note.span <= 24 else "pan"
    velocity = {"pan": 87, "flute": 74, "nylon": 85, "bells": 78}[part]
    return part, pitch, velocity + accent - (7 if pitch > 82 else 0), .92


def export():
    # Pulse 1 and Wave each inherit a different octave on the first note
    # of the second pass. Put the seam one bar after the assembly labels.
    start, period = 12 * TICKS, 160 * TICKS
    for index, score in enumerate(battle_scores()):
        notes = decode(score, start, period)
        assert [len(notes[ch]) for ch in range(1, 5)] == [172, 174, 344, 395]
        save(TITLES[index], score, start, period, notes, lambda ch, n: wild_voice(index, ch, n))


if __name__ == "__main__":
    export()
