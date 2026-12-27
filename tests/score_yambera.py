"""Check the two Yambera scores from local ASM without the optional library."""
from pathlib import Path

from ensemble_assets import ROOT, YAMBERA, mido, source_score, stream, yambera_notes
from qa_temp import scratch
from ensemble_scores import Chart
from audio.score_names import TRACKS


def verify(out):
    assert TRACKS[84:86] == tuple(YAMBERA) == ('Yambera', 'Yambera-Night')
    for title, (parts, arrange) in YAMBERA.items():
        # An empty source directory ensures these never require archived MIDIs.
        original, _ = source_score(title, out)
        chart = Chart(title, parts, out)
        arrange(chart)
        chart.save(out)
        name = title + '.mid'
        editor = mido.MidiFile(out/name)
        cart = mido.MidiFile(out/'cart'/name)
        assert editor.type == 1 and cart.type == 0
        assert editor.ticks_per_beat == cart.ticks_per_beat == 480
        assert editor.tracks[0] == original.tracks[0]
        assert list(stream(editor)) == list(stream(cart))
        # Check the packed program numbers independently of the arrangement.
        programs = {m.channel: m.program for _, m in stream(cart) if m.type == 'program_change'}
        assert programs == ({0: 79, 2: 8, 3: 32, 9: 8} if title == 'Yambera-Night'
                            else {0: 114, 2: 25, 3: 32, 9: 8}), (title, programs)
        assert yambera_notes(title, original, cart) == len(chart.original)
        assert (out/'cart'/name).read_bytes() == (ROOT/'filesystem'/name).read_bytes(), name


if __name__ == '__main__':
    with scratch("score-yambera-") as folder:
        verify(Path(folder))
    print('Verified both Yambera cartridge scores against the four original channels')
