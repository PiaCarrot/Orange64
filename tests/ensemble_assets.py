"""Cross-check the orchestrated editor MIDIs, cartridge MIDIs and SF64.

No archive or running emulator needed. Run after tools/ensemble.py and
audioconv64. Optional --filesystem also checks a staged or installed set.
"""
from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path
import re
from struct import unpack_from
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from library import library

from cart_audio import ordered_events
from ensemble_scores import ARRANGEMENTS, TRACKS, mido, source_score
from audio.ensemble_rides import PARTS, RIDES
from audio.ensemble_yambera import ARRANGEMENTS as YAMBERA
from audio.ensemble_east import ARRANGEMENTS as EAST
from audio import ensemble_hooh
from audio.score_names import GBC_TRACKS, BANK_TRACKS, PINKAN_TRACKS, INTRO_CUES


def stream(midi):
    """Keep only messages the cartridge understands, at absolute ticks."""
    now = 0
    for event in ordered_events(midi):
        now += event.time
        if (not event.is_meta or event.type in ('set_tempo', 'end_of_track')
                or event.type == 'marker' and event.text in ('loopStart', 'loopEnd')):
            yield now, event.copy(time=0)


def hooh_notes(notes, midi):
    """Every attack must be present in the uploaded multi-port performance."""
    source = {(a, *ensemble_hooh.output_key(name, k), v)
              for a, d, name, k, v in notes if name != 'Glockenspiel'}
    heard = {(a, m.channel, m.note, m.velocity) for a, m in stream(midi)
             if m.type == 'note_on' and m.velocity}
    assert heard <= source
    pitched = {(a,k) for a,ch,k,v in heard if ch != 9}
    strings = {(a,k) for a,ch,k,v in heard if ch == 1}
    for a, d, name, k, v in notes:
        if name.startswith('Shamisen'):
            assert (a,k) in strings
        if name in ('Koto', 'Oboe 1', 'Clarinet'):
            assert (a,k) in pitched
    raw = mido.MidiFile(ensemble_hooh.SOURCE)
    assert abs(raw.length - midi.length) < 1e-6
    assert [m.tempo for m in midi if m.type == 'set_tempo'] == [
        m.tempo for m in raw if m.type == 'set_tempo']


def falling_stars(original, arranged):
    """Preserve the three pitched lines, even when both pulses double up."""
    def phrase(song):
        starts, held, spans = Counter(), {}, []
        for tick, event in stream(song):
            if event.type not in ('note_on', 'note_off'):
                continue
            assert event.channel != 9
            key = event.channel, event.note
            if event.type == 'note_on' and event.velocity:
                assert key not in held
                held[key] = tick
                starts[tick,event.note] += 1
            else:
                spans.append((held.pop(key), tick))
        assert not held
        return starts, sorted(spans)

    wanted, written = phrase(original)
    heard, played = phrase(arranged)
    assert sum(wanted.values()) == 453 and not (wanted-heard)
    # The source begins straight at the loop. The MIDI places the marker
    # seven beats later, repeating the opening at the end of the file.
    period = 136*480
    attacks = [(t,p) for t,p in wanted if t<period]
    assert sum(wanted[k] for k in attacks) == 439
    assert {(t,p):n for (t,p),n in heard.items() if t<7*480} == {
        (t-period,p):n for (t,p),n in heard.items() if t>=period}
    gaps, end = [], 0
    for a,b in written:
        if a>end:
            gaps.append((end,a))
        end = max(end,b)
    assert len(gaps) == 35
    # Natural sample releases may ring out. No new attacks or sustained
    # chords may bridge one of the rests shared by all three voices.
    for a,b in gaps:
        assert all(y<=a or x>=b for x,y in played), (a,b)


def original_attacks(title, original, current):
    """Compare each source pitch and onset, plus every drum onset.

    Unison parts may share an attack. The first arrangements deliberately
    moved a few high and low lines by one octave. All 22 opponent themes
    added in the second round retain their exact source pitches.
    """
    def onsets(midi):
        melody, drums = set(), set()
        for track in midi.tracks:
            tick = 0
            for msg in track:
                tick += msg.time
                if msg.type == 'note_on' and msg.velocity:
                    if msg.channel == 9:
                        drums.add(tick)
                    else:
                        melody.add((tick, msg.note))
        return melody, drums

    melody, drums = onsets(original)
    enhanced, rhythm = onsets(current)
    assert drums <= rhythm, (title, 'lost percussion attack')
    moved = melody-enhanced
    expected = {'Wild-Battle-High': 8, 'Orange-Gym': 64, 'Trainer-Victory': 7,
                'Leader-Victory': 72, 'Wild-Victory': 14}
    assert len(moved) == expected.get(title, 0), (title, 'changed source pitches')
    for tick, key in moved:
        assert (tick, key-12) in enhanced or (tick, key+12) in enhanced, (title, tick, key)


def yambera_notes(title, original, merged):
    """Compare all four channels, including every rest and release tick."""
    def events(song):
        return [(tick, m.type, m.channel, m.note, m.velocity) for tick, m in stream(song)
                if m.type in ('note_on', 'note_off')]

    native = events(original)
    assert native == events(merged), title
    night = title == 'Yambera-Night'
    counts = Counter(ch for _, kind, ch, _, _ in native if kind == 'note_on')
    assert counts == {0: 204, 2: 104 if night else 280, 3: 140, 9: 60 if night else 100}
    assert [(t, m.tempo) for t, m in stream(merged) if m.type == 'set_tempo'] == [
        (0, 640409 if night else 596459)]
    assert [(t, m.text) for t, m in stream(merged) if m.type == 'marker'] == [
        (8*480, 'loopStart'), (104*480, 'loopEnd')]
    wheels = {m.channel for _, m in stream(merged) if m.type == 'pitchwheel' and m.pitch}
    assert wheels == ({0} if night else set())
    return sum(counts.values())


def ride_attacks(title, notes, arranged):
    """No missing pitches, and no doubled or missing percussion hits."""
    wanted, drums = set(), Counter()
    for t, _, part, key, _ in notes:
        tick = round(t*480)
        drum = PARTS[part] == 9 if title == 'Soaring' else part == 4
        if drum:
            drums[tick] += 1
        else:
            wanted.add((tick, key))
    heard, kit = Counter(), Counter()
    for tick, event in stream(arranged):
        if event.type != 'note_on' or not event.velocity:
            continue
        if event.channel == 9:
            kit[tick] += 1
        else:
            heard[tick, event.note] += 1
    assert drums == kit and wanted <= heard.keys()
    if title == 'Soaring':
        # Every pitch shared between staves needs just one N64 voice.
        assert len(wanted) == 1398 and sum(drums.values()) == 489
        assert Counter(wanted) == heard
    else:
        assert len(wanted) == 692 and sum(drums.values()) == 277
        assert sum(kit.values()) + sum(heard.values()) > len(notes)


def regional_rests(source, arranged):
    """No new line may bridge a rest taken by every original channel."""
    def gaps(song):
        held = set()
        start = None
        for t,m in stream(song):
            if m.type not in ('note_on', 'note_off'):
                continue
            k=m.channel,m.note
            if m.type=='note_on' and m.velocity:
                if not held and start is not None and start<t:
                    yield start,t
                held.add(k)
            else:
                held.remove(k)
                if not held:
                    start=t
        assert not held

    original=list(gaps(mido.MidiFile(source)))
    updated=list(gaps(arranged))
    for a,b in original:
        assert any(c<=a and b<=d for c,d in updated), (source.stem,a,b)
    return len(original)


def leb128(data, ptr):
    value = 0
    for shift in range(0, 35, 7):
        byte = data[ptr]
        ptr += 1
        value |= (byte & 127) << shift
        if not byte & 128:
            return value, ptr
    raise ValueError('Invalid DCA5 size')


def sf64(path):
    """Lower bound on persistent bank storage with our 32-bit libdragon.

    The MIPS layout is sf64_bank_t=28, wav64_t=64, wav64_state_t=48.
    Count the pointer, aligned extra header, and 32 B waveform name for
    each streamed sample. Allocator overhead and the synth are separate.
    """
    data = path.read_bytes()
    magic, version, options, patches, zones, samples, meta, size, start = unpack_from('>4sBB3H3I', data)
    assert (magic, version, options, start) == (b'SF64', 4, 0, 24)
    assert patches == 27 and patches < samples <= zones
    assert meta + size == len(data) <= 1024*1024
    assert data[meta:meta+4] == b'DCA5'
    packed, ptr = leb128(data, meta+5)
    decoded, _ = leb128(data, ptr)
    assert 0 < packed < size < decoded
    required = 28 + decoded
    waves = [m.start() for m in re.finditer(b'WV64', data)]
    assert len(waves) == samples and waves[0] == start
    for pos, stop in zip(waves, waves[1:]+[meta]):
        assert data[pos+4:pos+8] == b'\x0a\x01\x01\x10'  # v10, VADPCM, mono, 16-bit
        rate, frames, loopstart, loopend, payload = unpack_from('>5I', data, pos+8)
        assert 0 < rate <= 60000 and 0 < frames
        assert loopstart == loopend == 0 or loopstart < loopend <= frames
        assert 32 < payload < stop-pos
        flags = unpack_from('>H', data, pos+34)[0]
        assert flags == 0 and data[pos+38] == 4 and data[pos+39] == 0  # no attack preload
        required += 4 + 64 + 48 + 32 + ((payload-32+15) & -16)
    assert required <= 42*1024
    print(f'SF64 {len(data):,} bytes, {patches} patches, {zones} zones, '
          f'{samples} waves, {required:,} B persistent before allocator overhead')
    return len(data)


def verify(source, out, filesystem=None):
    from ensemble_index import catalogue
    rests=0
    rows, vectors = catalogue(out)
    assert len(rows) == len(TRACKS) == 91 and set(ARRANGEMENTS) == set(TRACKS)
    assert TRACKS == BANK_TRACKS + ('Soaring', 'Dive') + PINKAN_TRACKS + ('Ho-Oh',) + tuple(YAMBERA) + tuple(EAST)
    assert GBC_TRACKS == BANK_TRACKS + PINKAN_TRACKS
    assert TRACKS[41] == 'Falling-Stars'
    assert (out/'score_details.json').read_text() == json.dumps(rows, indent=2)+'\n'
    assert (out/'score_expectations.inc').read_text() == vectors
    cart = out/'cart'
    audio = cart/'IslandWalker64.sf64'
    size = sf64(audio)
    if filesystem:
        assert audio.read_bytes() == (filesystem/audio.name).read_bytes()
    east_size = yambera_size = hooh_size = pinkan_size = ride_size = midi_size = before = after = 0
    for row in rows:
        title = row['name']
        file = title+'.mid'
        original, notes = source_score(title, source)
        current = mido.MidiFile(out/file)
        merged = mido.MidiFile(cart/file)
        assert original.type == current.type == 1 and merged.type == 0
        assert original.ticks_per_beat == current.ticks_per_beat == merged.ticks_per_beat
        assert original.tracks[0] == current.tracks[0], title
        assert list(stream(current)) == list(stream(merged)), title
        assert abs(original.length-merged.length) < 1e-6
        if title in EAST:
            # Compare every gate in the uploaded GBC source. Two noise
            # voices use the compact kit's metallic and shaker keys.
            def performance(midi, native):
                for tick, ev in stream(midi):
                    if ev.type not in ('note_on', 'note_off'):
                        continue
                    key = ev.note
                    if native and ev.channel == 9 and title == 'Fukuhara-Cave':
                        key = {46: 78, 81: 82}.get(key, key)
                    yield tick, ev.type, ev.channel, key, ev.velocity
            expected = list(performance(original, True))
            heard = list(performance(merged, False))
            attacks = len(expected) // 2
            if title in INTRO_CUES:
                doubles = {1: 2, 4: 0, 5: 2}
                base = [(tick, kind, 2 if ch == 6 and title == 'Orange-Opening' else ch, k, v)
                        for tick, kind, ch, k, v in heard if ch not in doubles]
                by_part = lambda event: (event[0], event[2])
                assert sorted(expected, key=by_part) == sorted(base, key=by_part), title
                source_gates = {(t, kind, ch, k) for t, kind, ch, k, v in expected}
                for t, kind, ch, k, v in heard:
                    if ch in doubles:
                        assert (t, kind, doubles[ch], k) in source_gates, (title, t, ch, k)
                assert len(heard) > len(expected)
            else:
                assert expected == heard, title
            # The flute and Rocket guitar take turns on one melody.
            simultaneous = len(EAST[title][0]) - int(title == 'Orange-Opening')
            assert len(heard) == 2*row['notes'] and row['held'] == simultaneous
            east_size += (cart/file).stat().st_size
        elif title in YAMBERA:
            attacks = yambera_notes(title, original, merged)
            assert attacks == row['notes'] and row['held'] == 4
            yambera_size += (cart/file).stat().st_size
        elif title == ensemble_hooh.TITLE:
            hooh_notes(notes, merged)
            attacks = len(notes)
            hooh_size = (cart/file).stat().st_size
            assert 0 < row['notes'] <= attacks and hooh_size < 48*1024
        elif title in RIDES:
            ride_attacks(title, notes, merged)
            attacks = len(notes)
            ride_size += (cart/file).stat().st_size
        else:
            original_attacks(title, original, current)
            if title == 'Falling-Stars':
                falling_stars(mido.MidiFile(source/'Source'/file), merged)
            if title in GBC_TRACKS[42:]:
                rests+=regional_rests(source/'Source'/file, merged)
            if title in PINKAN_TRACKS:
                pinkan_size += (cart/file).stat().st_size
            attacks = sum(1 for tr in original.tracks for m in tr if m.type == 'note_on' and m.velocity)
            assert row['notes'] > attacks, title
        assert row['ensemble'], title
        assert len(row['channels']) == len(ARRANGEMENTS[title][0]), title
        before += attacks
        after += row['notes']
        if filesystem:
            assert (cart/file).read_bytes() == (filesystem/file).read_bytes(), title
        midi_size += (cart/file).stat().st_size
    assert rests == 116
    # The Mikan woodwinds and strings have six VADPCM samples. Reserve
    # 56 KiB for them, keeping the original bank and scores on budget.
    assert midi_size - ride_size - pinkan_size - hooh_size - yambera_size - east_size + size <= 1650000 + 56*1024
    assert 0 < east_size <= 72*1024
    assert yambera_size <= 16*1024
    assert pinkan_size <= 96*1024
    assert ride_size <= 26*1024
    print(f'{len(rows)} event streams and conductors matched. '
          f'{len(ARRANGEMENTS)} arrangements, {before:,} → {after:,} attacks.')
    print(f'{midi_size:,} B MIDI, {midi_size+size:,} B total. '
          f'Peak {max(r["held"] for r in rows)} held, '
          f'{max(r["includingReleases"] for r in rows)} with releases and one mixer block.')


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('--source', type=Path, default=library('music'))
    cli.add_argument('--out', type=Path, default=ROOT/'build'/'islesound'/'ensemble')
    cli.add_argument('--filesystem', type=Path)
    args = cli.parse_args()
    verify(args.source, args.out, args.filesystem)
