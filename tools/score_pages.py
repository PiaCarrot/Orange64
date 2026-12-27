"""Build the cartridge's seekable score archive without changing the source MIDI.

Scores and pages follow scores.def order. Every cue has a single 16-byte
directory record (tag, raw size, file offset, end). An aligned table of
(offset, payload length) pairs precedes its independently readable pages.
All offsets are absolute. Literal and LZ4 pages share the existing DMA path.
"""
from pathlib import Path
from struct import pack, pack_into, unpack_from
from formats.monster_compact import _align, _expand, _lz4, _pad

PAGE = 4096
MAGIC = b'IWQ1'


def require(valid, why):
    if not valid:
        raise ValueError('Score archive: ' + why)


def encode(files):
    require(files and all(files), 'empty score')
    result = bytearray(len(files) * 16)
    for cue, data in enumerate(files):
        start = len(result)
        pages = (len(data) + PAGE - 1) // PAGE
        result.extend(bytes(_align(pages * 8)))
        for i in range(pages):
            raw = data[i * PAGE:(i + 1) * PAGE]
            packed = _lz4(raw) if len(raw) >= 12 else raw
            if _align(len(packed)) >= _align(len(raw)):
                packed = raw
            pack_into('>II', result, start + i * 8, len(result), len(packed))
            result.extend(_pad(packed))
        pack_into('>4sIII', result, cue * 16, MAGIC, len(data), start, len(result))
    require(decode(result, len(files)) == files, 'round trip failed')
    return bytes(result)


def decode(bank, count):
    """Expand and validate the whole directory, including last-page padding."""
    data = memoryview(bank)
    end = count * 16
    require(count > 0 and end <= len(data) and len(data) % 16 == 0, 'size')
    files = []
    for cue in range(count):
        tag, size, start, stop = unpack_from('>4sIII', data, 16 * cue)
        require(tag == MAGIC and size and start == end and start < stop <= len(data),
                f'cue {cue} header')
        pages = (size + PAGE - 1) // PAGE
        end = start + _align(pages * 8)
        require(end < stop and not any(data[start + pages * 8:end]), 'page table')
        output = bytearray()
        for i in range(pages):
            at, used = unpack_from('>II', data, start + i * 8)
            raw = min(PAGE, size - i * PAGE)
            require(at == end and 0 < used <= raw and at + used <= stop,
                    f'cue {cue} page {i}')
            payload = data[at:at + used]
            output.extend(payload if used == raw else _expand(payload, raw))
            end = at + _align(used)
            require(end <= stop and not any(data[at+used:end]), 'page padding')
        require(end == stop and len(output) == size, f'cue {cue} length')
        files.append(bytes(output))
    require(end == len(data), 'unclaimed bytes')
    return files


def cartridge_scores(files, titles):
    """Read current and earlier cartridge layouts for the verification tools."""
    names = [name + '.mid' for name in titles]
    if 'scores.bin' not in files:
        return {name: files[name] for name in names}
    require(not any(name.endswith('.mid') for name in files), 'duplicate unpacked scores')
    return dict(zip(names, decode(files['scores.bin'], len(names))))


if __name__ == '__main__':
    import argparse
    from audio.score_names import TRACKS

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--source', type=Path, default=Path('filesystem'))
    args = parser.parse_args()
    scores = [(args.source / (name + '.mid')).read_bytes() for name in TRACKS]
    bank = encode(scores)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    temp = args.output.with_suffix('.tmp')
    temp.write_bytes(bank)
    temp.replace(args.output)
    print(f'{len(scores)} scores verified, {sum(map(len, scores)):,} -> {len(bank):,} bytes')
