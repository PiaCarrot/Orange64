"""Compile IslandWalker's battle, victory, evolution and weather scores.

The source player has independent program counters and loop/return state for
each channel. Derive the steady-state periods, find a shared release point
and keep tempo commands inside the music, including inside the repeat.
"""
from collections import defaultdict
from dataclasses import dataclass, replace
from math import lcm
from pathlib import Path
import argparse
import re

from island_music import BASE, OUT, NOTES, TICKS, PPQ, Note, REFRESH, number
from battle_score import SOURCE, instructions, make_midi
from arrange import MidiFile, MetaMessage
from audio.score_names import ONE_SHOTS, ONE_SHOT_STEMS, SFX_STEMS, SCORES

ADDITIONAL = SCORES[12:]
REGIONAL = frozenset(stem for _,_,stem in SCORES[42:])


@dataclass
class Line:
    events: list
    tempos: list
    intro: int
    repeat: int

    def expand(self, end):
        attacks = self.events.copy()
        changes = self.tempos.copy()
        for offset in range(self.repeat, end-self.intro, self.repeat):
            attacks.extend(replace(n, start=n.start+offset) for n in self.events
                           if n.start >= self.intro and n.start+offset < end)
            changes.extend((t+offset, v) for t,v in self.tempos
                           if t >= self.intro and t+offset < end)
        return attacks, changes


class Program:
    def __init__(self, name, source=SOURCE):
        self.name = name
        self.source = source
        self.code = []
        self.labels = {}
        self.channels = {}
        self.controls = defaultdict(list)
        if name == "greentowerbattle":
            self.link("seviitrainerbattle", False)
        elif name == "orangewildnight":
            self.link("orangewild", False)
        elif name == "loreleiaftercatch":
            self.link("lorelei", False)
        elif name == "routeorangeexnight":
            self.link("routeorangeex", False)
        elif name == "routeextranight":
            self.link("routeextra", False)
        elif name in ("squishynight", "pinkanislandnight"):
            self.link(name[:-5], False)
        elif name == "rockettheme":
            self.link("lookrocket", False)
        self.link(name, True)
        self.lines = {ch:self.play(ch) for ch in self.channels}

    def link(self, name, header):
        scope = ""
        for op, args in instructions(self.source / (name+".asm")):
            # The five target-practice fanfares run the same music commands
            # on the audio engine's SFX channels, using a separate noise kit.
            if name in SFX_STEMS:
                if op in ('assert','toggle_sfx'):
                    continue
                if op == 'channel':
                    args[0] = str(number(args[0]) - 4)
                if op == 'sfx_toggle_noise':
                    op = 'togglenoise'
            if op == "label":
                self.labels[args[0]] = len(self.code)
                scope = args[0].split(".")[0]
            elif op.startswith(".") and not args:
                self.labels[scope+op] = len(self.code)
            elif op == "channel":
                if header:
                    self.channels[number(args[0])] = args[1]
            elif op not in ("channel_count", "db"):
                self.code.append((op, args))

    def play(self, ch):
        pc = self.labels[self.channels[ch]]
        stack, left, seen = [], {}, {}
        notes, tempos = [], []
        t = octave = shift = env = duty = vib = kit = 0
        width, pan = 12, 64
        for _ in range(50000):
            state = (pc,tuple(stack),tuple(sorted(left.items())),width,octave,shift,env,duty,vib,kit,pan)
            if state in seen:
                first = seen[state]
                assert first < t, (self.name, ch, pc, first)
                return Line(notes, tempos, first, t-first)
            seen[state] = t
            op, a = self.code[pc]
            if op in ('pitch_sweep','pitch_slide','slidepitchto','vibrato','tone','dutycycle',
                      'stereopanning','stereo_panning'):
                self.controls[ch].append((t,op,tuple(a)))
            pc += 1
            if op == "sound_call":
                stack.append(pc)
                pc = self.labels[a[0]]
            elif op == "sound_ret":
                if not stack and self.name in ONE_SHOT_STEMS:
                    return Line(notes, tempos, t, 0)
                pc = stack.pop()
            elif op == "sound_jump":
                pc = self.labels[a[0]]
            elif op == "sound_loop":
                count = number(a[0])
                if count:
                    remain = left.get(pc, count) - 1
                    if not remain:
                        left.pop(pc, None)
                        continue
                    left[pc] = remain
                pc = self.labels[a[1]]
            elif op == "octave":
                octave = number(a[0])
            elif op == "transpose":
                # The command stores 8-octave. A positive octave offset
                # shifts down, the chromatic offset shifts up.
                shift = number(a[1])-12*number(a[0])
            elif op == "intensity":
                env = number(a[0])
            elif op == "vibrato":
                vib = number(a[1])
            elif op == "dutycycle":
                duty = number(a[0])
            elif op == "stereopanning":
                p = number(a[0])
                pan = 41 if p==240 else 87 if p==15 else 64
            elif op == "stereo_panning":
                pan = {("TRUE","FALSE"):41, ("FALSE","TRUE"):87, ("TRUE","TRUE"):64}[tuple(a)]
            elif op == "notetype":
                width = number(a[0])
                if len(a) > 1:
                    env = number(a[1])
            elif op == "togglenoise":
                kit = number(a[0]) if a else 0
            elif op == "note":
                span = number(a[1])*width
                assert span > 0
                if a[0] != "__":
                    key = NOTES.index(a[0])
                    pitch = key+1 if ch == 4 else key+12*octave+shift+(12 if ch==3 else 24)
                    notes.append(Note(t, span, pitch, env, kit if ch==4 else duty, pan, vib))
                t += span
            elif op == "tempo":
                tempos.append((t, number(a[0])))
            elif op not in ("tone", "volume", "pitch_sweep", "pitch_slide", "slidepitchto"):
                raise ValueError((self.name, ch, op, a))
        raise ValueError("No repeat in "+self.name)

    def decode(self):
        period = lcm(*(line.repeat for line in self.lines.values()))
        if self.name in ONE_SHOT_STEMS:
            assert all(line.repeat==0 for line in self.lines.values())
            (tick,tempo), = [x for line in self.lines.values() for x in line.tempos]
            assert tick==0
            self.us_per_quarter=round(1.e6*TICKS*tempo/256/REFRESH)
            self.tempos = [(0,self.us_per_quarter)]
            end=max(l.intro for l in self.lines.values())
            return end, 0, {ch: line.events for ch,line in self.lines.items()}
        intro = max(1, *(l.intro for l in self.lines.values()))
        # Union Cave's 113-beat melody and 10-beat percussion realign
        # after 10 and 113 passes respectively. Keep the full cycle.
        max_beats = 1130 if self.name == 'unioncave' else 1000
        assert period <= max_beats*TICKS, (self.name, [l.repeat for l in self.lines.values()])
        limit = intro+period*3
        events, tempos = {}, {}
        for ch,line in self.lines.items():
            events[ch], changes = line.expand(limit)
            for time, value in changes:
                if time in tempos:
                    assert tempos[time] == value
                tempos[time] = value
        assert 0 in tempos
        if self.name == 'ruinsofalphinterior':
            # Pulse 1 echoes pulse 2 a sixteenth late, so neither part
            # ever rests on the other's boundary. Its 4/4 decay reaches
            # zero within 250 ms. Trim only the silent part at the seam
            # (36 ticks are over 500 ms), leaving every attack intact.
            assert period == 576 and intro == 12
            for i, note in enumerate(events[1]):
                if note.start % period == 12:
                    assert note.span == 48 and note.env == 0x44
                    events[1][i] = replace(note, span=36)
            intro = 48
        # The second pass sometimes inherits a note or duty from the
        # previous one. Place the marker at the first safe attack after that.
        candidates = {n.start for line in events.values() for n in line
                      if intro<=n.start<intro+period}
        for line in events.values():
            for n in line:
                if intro < n.start+n.span and n.start<intro+period:
                    candidates.difference_update(range(n.start+1, n.start+n.span))
        assert candidates, self.name
        start = min(candidates)
        end = start + period
        for ch,line in events.items():
            def phrase(t):
                return [replace(n,start=n.start-t) for n in line if t<=n.start<t+period]
            assert phrase(start) == phrase(end), (self.name,ch)
            # Some channels prime a silent pitch before joining the phrase.
            # Their full duration belongs to the score, their attack does not.
            events[ch] = [n for n in line if n.start<end and
                          not (self.name in REGIONAL and ch!=4 and not n.env)]
            assert all(n.start+n.span<=end for n in events[ch])
        self.tempos = [(time, round(1.e6*TICKS*v/256/REFRESH)) for time,v in sorted(tempos.items())
                       if time < end]
        self.us_per_quarter = self.tempos[0][1]
        return start, period, events


# Each source voice owns a small group of patches. A change of register or
# articulation can change instruments, but the group never plays in unison
# with itself. Even the championship themes need only four held notes.
DRUMS = {
    0:(38,37,39,36,45,81,81,42,37,38,39,46),
    1:(42,37,38,38,42,46,38,81,81,37,38,39),
    2:(38,37,39,36,64,81,81,42,37,38,39,46),
    3:(38,37,39,36,81,64,45,42,37,45,36,49),
    4:(64,37,39,36,45,81,45,38,37,45,36,49),
    5:(37,38,39,45,42,64,45,81,49,39,38,36),
}
DRUMS[9] = DRUMS[3]
DRUMS[10] = DRUMS[4]  # Soft kit 4, used by Yellow.
HITS = {36:93,37:65,38:80,39:72,42:62,45:81,46:70,49:70,64:79,81:64}
BRIGHT = {"orangetrainerbattle","traceybattle","crossbattle","imakunitheme","wildpokemonvictory"}
AIRY = {"evolution","wildpokemonvictory","lati_battle","suicunebattle","traceybattle"}
ROCK = {"rocketbattle","rocket_admin_battle","rocketboss","marshadowbattle","sm-legendred",
        "PWTfinalorange","rival_champion","championbattle","kantogymbattle","greentowerbattle"}


def ensemble(name):
    from arrange import PARTS
    if name in REGIONAL:
        # Each pitch remains in its original register. No pulse, wave or
        # percussion part shares a channel with another chip voice.
        table = dict(PARTS)
        table['strings'] = (1,48,"Stadium strings",52,92)
        del table["flute"]
        return table, 'strings', 'pan'
    # Ch1 triad of choices, ch2 pair, ch3 pair and a single drum channel.
    pulse = ("pan" if name in BRIGHT else "brass")
    harmony = "flute" if name in AIRY else "strings"
    table = dict(PARTS)
    if harmony == "strings":
        del table["flute"]
        table["strings"] = (1,48,"Stadium strings",52,92)
    if pulse == "brass":
        del table["pan"]
        table["brass"] = (4,61,"Stadium brass",72,94)
    if name in ROCK:
        table["bass"] = (3,34,"Picked bass",64,103)
    return table, harmony, pulse


def arrange(program):
    instruments, backing, lead = ensemble(program.name)
    def voice(ch, n):
        pitch = n.pitch
        accent = 7 if n.start % 192 == 0 else 4 if n.start % TICKS == 0 else 0
        if ch == 4:
            key = DRUMS[n.duty][pitch-1]
            return "kit",key,HITS[key]+accent,.78
        if program.name in REGIONAL:
            if ch==1:
                if program.name == 'healpokemon':
                    # Pulse 1 starts in an unset octave. These are bend
                    # centers, never five low bass notes. The performance
                    # follows each original slide in ensemble_visits.py.
                    pitch = {24:59,48:71,72:76,144:76,192:71}[n.start]
                return "strings",pitch,74+accent,.91
            if ch==2:
                return ("pan" if pitch>=52 else "nylon"),pitch,82+accent,.93
            part = "bass" if pitch<59 else "mallets" if pitch<89 else "bells"
            return part,pitch,83+accent,.88
        if program.name == "fallingstars":
            # Both pulses join in unison before separating by an octave.
            # Keep the upper D-sharp and the low B in their own registers.
            if ch == 1:
                return "strings",pitch,70+accent,.94
            if ch == 2:
                return ("bells" if pitch>=64 else "nylon"),pitch,78+accent,.88
            return ("mallets" if pitch>=58 else "bass"),pitch,80+accent,.93
        if program.name == "kantotrainerbattle":
            # Its wave channel carries the tune through the main loop.
            ch = {1:1,2:3,3:2}[ch]
        strong = 1 if n.env >> 4 >= 10 else -5 if n.env >> 4 < 6 else -1
        short = n.span <= 18 or n.span <= 24 and (n.env & 7) <= 2
        if ch == 1:
            if pitch < 54 or short and pitch < 68 and n.duty != 1:
                part, vel, gate = "pizz",82,.78
            elif short and pitch <= 88 or program.name in BRIGHT and pitch<=85 and n.duty == 0:
                part, vel, gate = "mallets",82,.80
            else:
                part, vel, gate = backing,(72 if backing=="flute" else 77),.96
        elif ch == 2:
            if short and pitch <= 72 and (n.duty in (0,3) or pitch < 58):
                part, vel, gate = "nylon",85,.82
            else:
                part, vel, gate = lead,(88 if lead=="pan" else 84),(.90 if short else .97)
        elif pitch >= 61:
            part, vel, gate = "bells",76,.82
        else:
            part, vel, gate = "bass",(89 if program.name in ROCK else 86),.86
            if pitch >= 48 and program.name != "kantotrainerbattle":
                pitch -= 12
        # Stay inside libdragon's 60 kHz mixer allocation, and avoid very
        # low piccolo/tremolo transpositions on the few chromatic runs.
        low, high = {"mallets":(45,89),"pizz":(33,78),"flute":(59,103),
                     "strings":(39,101),"nylon":(42,92),"brass":(43,102),
                     "pan":(44,100),"bells":(64,93),"bass":(26,58)}[part]
        while pitch < low: pitch += 12
        while pitch > high: pitch -= 12
        return part,pitch,vel+accent+strong-(6 if pitch>=85 else 0),gate
    return voice, instruments


def score(title, program, native):
    start, period, notes = program.decode()
    voice, instruments = arrange(program)
    mid = make_midi(title.replace("-"," "), program, start, period, notes,
                    native, voice, instruments=instruments)
    # MIDI tempos are absolute microseconds per quarter, including ramps
    # from the opening flourish and changes within the source's main loop.
    conductor = mid.tracks[0]
    time = 0
    rows = []
    for event in conductor:
        time += event.time
        if title in ONE_SHOTS and event.type=="marker":
            continue
        if event.type != "set_tempo":
            rows.append((time,1,event))
    for tick, tempo in program.tempos:
        rows.append((tick*(PPQ//TICKS),0,MetaMessage("set_tempo", tempo=tempo)))
    conductor.clear()
    last = 0
    for tick, _, msg in sorted(rows, key=lambda row:row[:2]):
        conductor.append(msg.copy(time=tick-last))
        last = tick
    return mid


def export(check=False):
    count = 0
    for _,title,name in ADDITIONAL:
        p = Program(name)
        for native in (True, False):
            mid = score(title,p,native)
            path = (SOURCE if native else OUT)/(title+".mid")
            if not check:
                mid.save(path)
            assert MidiFile(path).tracks == mid.tracks, title
        count += sum(1 for tr in mid.tracks for msg in tr if msg.type=="note_on")
    print(len(ADDITIONAL),"battle, growth, weather and regional scores,",count,"notes checked")
    score_tests(check)


def score_tests(check):
    """An independent absolute-time oracle for the cartridge MIDI parser."""
    lines = ["// Generated by tools/trainer_score.py from the type 1 editor MIDIs.",
             "// (song, note count, intro and loop lengths in PPQ * microseconds)."]
    for _,title,_ in ADDITIONAL:
        midi = MidiFile(OUT/(title+".mid"))
        assert midi.ticks_per_beat == 480
        time = 0
        tempo = 500000
        at = {}
        for message in midi.tracks[0]:
            time += message.time*tempo
            if message.type == "set_tempo":
                tempo = message.tempo
            if message.type == "marker":
                at[message.text] = time
        count = sum(1 for line in midi.tracks for msg in line if msg.type=="note_on")
        if title in ONE_SHOTS:
            assert not at
            start, length = time, 0
        else:
            start = at["loopStart"]
            length = at["loopEnd"]-start
        lines.append(f'EXTRA("{title}",{count},{start}LL,{length}LL)')
    path = BASE/"tests"/"score_cases.inc"
    result = "\n".join(lines)+"\n"
    if not check:
        path.write_text(result,encoding="utf-8",newline="\n")
    assert path.read_text(encoding="utf-8")==result


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--check",action="store_true")
    export(parser.parse_args().check)
