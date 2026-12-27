"""Pack PFX1 battle images into directly addressable PFX2 texture groups."""
from pathlib import Path
from struct import pack_into, unpack_from

from formats.monster_compact import _expand, _lz4
from pbr_effects_verify import INDEX, SLOTS, verify

# Match the frame cache in src/stage_pages.inc. Each move may bind six
# layers. Decoding a short sequence once avoids extra work during playback.
MAX_GROUP = 4608
MARGIN = 48
WORK = 11264


def _packet(raw):
    if len(raw) > MAX_GROUP:
        return 0, raw
    block = _lz4(raw)
    units = (len(block) + 2 + 15) // 16
    if units > 127 or units * 16 >= len(raw):
        return 0, raw
    # Put all PI alignment padding before the block so the end of the
    # compressed stream always leaves the full in-place margin available.
    return units, len(block).to_bytes(2, 'big') + block.rjust(units*16-2, b'\0')


def _frame(data, at):
    page, w, h, frames, style = unpack_from('>H4B', data, at)
    key, = unpack_from('>H', data, at+12)
    size = w*h*2 if style & 1 else w*h//2
    return page*16, size, frames, key


def cache_peak(data):
    """Largest simultaneous layer allocation in a verified PFX2 bank."""
    peak = 0
    for row in range(16, INDEX, 16):
        start, = unpack_from('>I', data, row)
        total = 0
        for i in range(data[row+7]):
            _, size, frames, key = _frame(data, start+16*i)
            total += MARGIN + size * (frames if key >> 9 else 1)
        peak = max(peak, total)
    return peak


def _convert(data, unpack):
    expected = b'PFX2' if unpack else b'PFX1'
    if len(data) < INDEX:
        raise ValueError('Truncated particle directory')
    magic, count, stride, start, end = unpack_from('>4sHHII', data)
    if (magic, count, stride, end) != (expected, SLOTS, 16, len(data)):
        raise ValueError('Invalid particle header')
    if not INDEX <= start < end or (start | end) & 15:
        raise ValueError('Invalid particle directory')

    # Each key may be used by many moves. Preserve every cue, layer order,
    # tint and timing byte. Only the image page and upper key bits change.
    refs = {}
    for at in range(INDEX, start, 16):
        refs.setdefault(_frame(data, at), []).append(at)
    result = bytearray(data[:start])
    result[:4] = b'PFX1' if unpack else b'PFX2'
    cursor = start
    for (offset, size, frames, key), layers in sorted(refs.items()):
        raw = size * frames
        packet = (key >> 9) * 16
        if not 0 < size <= 2048 or size & 15 or not 1 <= frames <= 30:
            raise ValueError('Invalid particle frame')
        if packet and (not unpack or packet >= raw or raw > MAX_GROUP):
            raise ValueError('Invalid packed particle size')
        stored = packet or raw
        if offset != cursor or cursor + stored > end:
            raise ValueError('Invalid particle range')
        cursor += stored
        group = data[offset:cursor]
        if not unpack:
            units, group = _packet(group)
            key |= units << 9
        elif packet:
            key &= 511
            n, = unpack_from('>H', group)
            if not n or n > packet-2 or any(group[2:packet-n]):
                raise ValueError('Invalid particle packet')
            group = _expand(group[-n:], raw)
        for at in layers:
            pack_into('>H', result, at, len(result) // 16)
            pack_into('>H', result, at+12, key)
        result += group
    if cursor != end:
        raise ValueError('Unused particle data')
    pack_into('>I', result, 12, len(result))
    return bytes(result)


def expand(data):
    raw = _convert(data, True)
    verify(raw)
    if cache_peak(data) > WORK:
        raise ValueError('Particle layers exceed the stage cache')
    return raw


def build(data):
    verify(data)
    result = _convert(data, False)
    if expand(result) != data:
        raise ValueError('Particle round trip mismatch')
    return result


if __name__ == '__main__':
    import argparse
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('source', type=Path)
    cli.add_argument('output', type=Path)
    args = cli.parse_args()
    data = args.source.read_bytes()
    packet = build(data)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(packet)
    print(f'PFX2 {len(data):,} -> {len(packet):,} bytes, peak cache {cache_peak(packet):,} bytes')
