"""Verify the cartridge's two opening cues directly from the supplied ASM."""
from pathlib import Path

from ensemble_assets import EAST, ROOT, mido, source_score, stream
from qa_temp import scratch
from ensemble_scores import Chart
from audio.ensemble_yambera import SOURCE
from audio.score_names import DRIVER_CUES, INTRO_CUES, ONE_SHOTS, TRACKS
from trainer_score import PPQ, TICKS, Program, number


def verify(out):
    assert INTRO_CUES == TRACKS[89:91] == ('Orange-Opening', 'Orange-Title')
    for title in INTRO_CUES:
        first = title == 'Orange-Opening'
        assert title in ONE_SHOTS
        # Each source channel returns independently. The conductor must
        # wait for the last return, including any trailing rests.
        program = Program(dict(DRIVER_CUES)[title], SOURCE)
        end, repeat, channels = program.decode()
        assert not repeat and set(channels) == {1, 2, 3, 4}
        assert all(not line.repeat for line in program.lines.values())
        scale = PPQ // TICKS
        expected_ticks = 51840 if first else 24480
        assert end * scale == expected_ticks
        assert sum(map(len, channels.values())) == (576 if first else 299)

        original, _ = source_score(title, out)
        parts, arrange = EAST[title]
        chart = Chart(title, parts, out)
        arrange(chart)
        chart.save(out)
        name = title + '.mid'
        editor = mido.MidiFile(out/name)
        path = out/'cart'/name
        cart = mido.MidiFile(path)
        assert cart.type == 0 and editor.type == 1
        assert editor.ticks_per_beat == cart.ticks_per_beat == PPQ == 480
        assert original.tracks[0] == editor.tracks[0]
        events = list(stream(cart))
        assert list(stream(editor)) == events
        assert not any(m.type == 'marker' for _, m in events)
        assert events[-1][0] == expected_ticks and events[-1][1].type == 'end_of_track'

        def performance(mid):
            return [(t, m) for t, m in stream(mid)
                    if m.type in ('note_on', 'note_off', 'set_tempo', 'end_of_track')]
        # Piano, ocarina, harp and guitar layers can only double the
        # matching pulse. Verify the entire interval, not just the onset.
        extra = {1: 2, 4: 0, 5: 2}
        lead = []
        for t, m in performance(cart):
            if getattr(m, 'channel', None) in extra:
                continue
            if first and getattr(m, 'channel', None) in (2, 6):
                start = m.type == 'note_on' and m.velocity
                # Release the last wind note before the first guitar attack.
                assert m.channel == (6 if t > 88*PPQ or (start and t == 88*PPQ) else 2)
                m = m.copy(channel=2)
            lead.append((t, m))
        # MIDI interleaving at the same tick follows output channel number.
        # Compare in source-channel order and preserve each channel's order.
        by_part = lambda event: (event[0], getattr(event[1], 'channel', -1))
        assert sorted(performance(original), key=by_part) == sorted(lead, key=by_part)

        def intervals(perf):
            playing = {}
            for tick, m in performance(perf):
                if m.type == 'note_on' and m.velocity:
                    assert (m.channel, m.note) not in playing
                    playing[m.channel, m.note] = tick
                elif m.type in ('note_on', 'note_off'):
                    yield m.channel, m.note, playing.pop((m.channel, m.note)), tick
            assert not playing

        gates = set(intervals(original))
        layers = [(ch, key, a, b) for ch, key, a, b in intervals(cart) if ch in extra]
        assert len(layers) == (173 if first else 122)
        assert all((extra[ch], key, a, b) in gates for ch, key, a, b in layers)
        # Compare handoff times to the actual stereo opcodes, including
        # the first channel setup during the rest before the title.
        panning = {0xf0: 41, 0x0f: 87, 0x77: 64}
        moves = [(tick*scale, panning[number(args[0])])
                 for tick, op, args in program.controls[1] if op == 'stereopanning']
        assert len(moves) == (6 if first else 7)
        for ch in (0, 2, 3, 9):
            pans = [(t, m.value) for t, m in events
                    if m.type == 'control_change' and m.control == 10 and m.channel == ch]
            assert pans == (moves if ch == 0 else [(0, 64)])
        programs = {m.channel: m.program for _, m in events if m.type == 'program_change'}
        assert programs == ({0: 8, 2: 74, 3: 32, 9: 16, 1: 0, 4: 46, 5: 79, 6: 27} if first else
                            {0: 0, 2: 27, 3: 32, 9: 16, 1: 0, 4: 27, 5: 8})
        for ch in ((0, 2, 6) if first else (0, 2)):
            bends = [m.pitch for _, m in events if m.type == 'pitchwheel' and m.channel == ch]
            assert bends and any(bends) and bends[-1] == 0
            if not first and ch == 0:
                assert max(bends) == 1024  # first title slide, three semitones at ±24
        assert path.read_bytes() == (ROOT/'filesystem'/name).read_bytes()


if __name__ == '__main__':
    with scratch("score-opening-") as folder:
        verify(Path(folder))
    print('Verified both one-shot cues, 875 source attacks, 295 unison doublings and 11 stereo changes')
