"""Lossless texture packing for IWM1 v4 to v8. Keep poses independently seekable.

Each texture competes against its current representation, including 16-byte
DMA rounding, with a palette followed by LZ4 indices. The in-game format
retains a single PI read per texture, including animated expressions.
"""
from pathlib import Path
from struct import pack, pack_into, unpack_from
import argparse
from collections import Counter
if __package__:
    from .formats.monster_compact import MAX_RIGS, _Model, _Page, _align, _pad, _lz4, _check
    from .monster_motion import expand_model
else:
    from formats.monster_compact import MAX_RIGS, _Model, _Page, _align, _pad, _lz4, _check
    from monster_motion import expand_model

ROOT = Path(__file__).resolve().parents[1]
BANKS = ('monsters', 'pbr', 'forms', 'mega')


def indexed(page, *, compact=False):
    old = page.mode, _pad(page.code)
    if page.mode & 0xc000 == 0xc000 and (not compact or page.mode & 0x1000):
        return old
    if len(old[1]) <= 16 or len(page.pixels) < 64:
        return old
    # Encounter order gives deterministic, endian-independent indices.
    colors = {}
    indices = bytearray()
    for i in range(0, len(page.pixels), 2):
        value = page.pixels[i:i+2]
        index = colors.setdefault(value, len(colors))
        if index >= 256:
            return old
        indices.append(index)
    split = 2 + 2 * len(colors)
    if split + 8 >= min(len(old[1]), 2176):
        return old
    indices = bytes(indices)
    stream = _lz4(indices[:-8], short=compact) + indices[-8:]
    data = pack('>H', split) + b''.join(colors) + stream
    if len(data) > 2176 or _align(len(data)) >= len(old[1]):
        return old
    mode = (0xd000 if compact else 0xc000) | len(data)
    _check(_Page.read(data, mode, len(page.pixels)).pixels == page.pixels, 'palette mismatch')
    return mode, _pad(data)


def paired(left, right, before, *, compact=False):
    """One LZ4 stream with a different palette at each end.

    Reading either image still takes one transfer. A pair of source colors
    identifies each index, so even a many-to-many recoloring is lossless.
    """
    if len(left) != len(right) or len(left) < 64:
        return None
    colors = {}
    indices = bytearray()
    for i in range(0, len(left), 2):
        key = left[i:i+2], right[i:i+2]
        index = colors.setdefault(key, len(colors))
        if index >= 256:
            return None
        indices.append(index)
    # The trailing page starts on the next cache line after palette A.
    split = _align(2 + 2*len(colors))
    if split > 514:
        return None
    indices = bytes(indices)
    stream = _lz4(indices[:-8], short=compact) + indices[-8:]
    if len(stream) > 2176 - 512:
        return None
    head = _pad(pack('>H', split) + b''.join(a for a, _ in colors))
    tail = stream + bytes(len(stream) & 1) + b''.join(b for _, b in colors) + pack('>H', len(stream))
    sizes = _align(split + len(stream)), _align(len(tail))
    if max(sizes) >= len(left) or max(sizes) > 2176:
        return None
    saved = sum(before) - split - sizes[1]
    # Give priority to cheap reads. Reject a larger transfer than 256
    # extra bytes or a pair saving under twice the additional PI traffic.
    extra = [new - old for new, old in zip(sizes, before)]
    if saved <= 0 or max(extra) > 256 or saved < 2*sum(extra):
        return None
    flag = 0x1000 if compact else 0
    return saved, split, flag | 0xc000 | (split + len(stream)), flag | 0xe000 | len(tail), head + _pad(tail)


def layout(pages, single, pair, compact=False):
    """Pick a maximum-saving set of disjoint adjacent pairs in page order."""
    n = len(pages)
    best = [0]*(n+1)
    choices = {}
    if pair:
        for i in range(n-2, -1, -1):
            best[i] = best[i+1]
            # Bound PI traffic against the original pages, then optimize
            # physical space against the best standalone representation.
            lengths = tuple(_align(len(p.code)) for p in pages[i:i+2])
            option = paired(pages[i].pixels, pages[i+1].pixels, lengths, compact=compact)
            if not option:
                continue
            gain = len(single[i][1]) + len(single[i+1][1]) - len(option[-1])
            if gain + best[i+2] > best[i]:
                best[i] = gain + best[i+2]
                choices[i] = option
    i = 0
    while i < n:
        if i in choices:
            _, split, a, b, block = choices[i]
            yield a, block[:split]
            yield b, block[split:]
            i += 2
        else:
            yield single[i]
            i += 1


def delta_layout(model, ordered, minimum):
    """Keep shared index streams and in-battle expression loads untouched."""
    if __package__:
        from .formats.texture_delta import encode, MODE
    else:
        from formats.texture_delta import encode, MODE
    for i, address in enumerate(ordered):
        page = model.pages[address]
        following = ordered[i+1] if i+1 < len(ordered) else model.motion
        span = following-address
        start = address+model.stored-model.geometry
        old = model.blob[start:start+span]
        if (address not in model.expression_pages and
                span >= minimum+16 and len(page.pixels) >= 64 and
                len(page.code) <= span and page.mode & 0xe000 != 0xe000 and
                page.mode & 0xf000 != MODE):
            stream = encode(page.pixels, model.widths[address])
            if len(stream) <= 2176 and _align(len(stream)) <= span-minimum:
                mode = MODE | len(stream)
                _check(_Page.read(stream, mode, len(page.pixels)).pixels == page.pixels, 'delta mismatch')
                yield mode, _pad(stream)
                continue
        yield page.mode, old


def encoded(blob, variants, geometry, textures, counts, *, pair=False, compact=False, raw=False, delta=0):
    model = _Model(blob if raw else expand_model(blob, geometry), variants, geometry, textures)
    ordered = sorted(model.pages)
    original = [model.pages[k] for k in ordered]
    counts['pages'] += len(original)
    counts['pixels'] += sum(len(p.pixels) // 2 for p in original)
    if not delta and any(p.mode & 0xe000 == 0xe000 for p in original):
        return blob
    directory = bytearray(blob[model.stored:model.stored + model.stride * variants])
    address = geometry + len(directory)
    pages = bytearray()
    table = {}
    if delta:
        blocks = delta_layout(model, ordered, delta)
    else:
        single = [indexed(p, compact=compact) for p in original]
        blocks = layout(original, single, pair or compact, compact)
    changed = 0
    pairs = 0
    for old, (mode, data) in zip(ordered, blocks):
        changed += model.pages[old].mode != mode
        pairs += mode & 0xe000 == 0xe000
        table[old] = pack('>HH', (address + len(pages)) // 16, mode)
        pages.extend(data)
    if not changed and (delta or not pairs):
        return blob
    for (material, closed), row in model.rows.items():
        for variant, old in enumerate(row):
            pos = model.stride * variant + 8 * material + 4 * closed
            directory[pos:pos + 4] = table[old]
    faces = bytearray(model.face)
    for selector, row in model.atlas.items():
        pos = 16 * (selector & 0x7fff)
        for old in row:
            faces[pos:pos + 4] = table[old]
            pos += 4
    motion = address + len(pages)
    body = bytearray(model.body)
    pack_into('>II', body, model.timing - 16, motion, motion + len(model.frames) * model.frame_size)
    prefix = model._geometry_block(bytes(body))
    pose_start = model.motion + model.stored - geometry
    pose_end = len(blob) - len(model.face)
    candidate = b''.join((prefix, directory, pages, blob[pose_start:pose_end], faces))
    # Changing the two offsets can occasionally grow an LZ4 mesh by a block.
    if len(candidate) >= len(blob):
        return blob
    new = _Model(candidate if raw else expand_model(candidate, geometry), variants, geometry, textures)
    model.verify(new, list(range(variants)))
    _check(model.frames == new.frames and model.steps == new.steps, 'changed pose or time')
    counts['delta' if delta else 'changed'] += changed
    counts['pairs'] += pairs
    counts['dma_delta'] += sum(_align(len(p.code)) for p in new.pages.values()) - sum(
        _align(len(p.code)) for p in original)
    counts['saved'] += len(blob) - len(candidate)
    return candidate


def rebuild(data, counts, *, pair=False, compact=False, delta=0):
    magic, n, slots, index, version = unpack_from('>4sHHII', data)
    _check(magic == b'IWM1' and version in (4,5,6,7,8) and index == (n+1)*16 and 1 <= n <= MAX_RIGS,
           'expected v4-v8 rig bank')
    out = bytearray(data[:index + 2*slots])
    for i in range(1, n+1):
        _, variants, start, geometry, textures = unpack_from('>HHIII', data, i*16)
        end = unpack_from('>I', data, i*16+20)[0] if i < n else len(data)
        _check(start < end <= len(data) and (i != 1 or start == len(out)) and not (start | end) & 15,
               'invalid model span')
        pack_into('>I', out, i*16+4, len(out))
        out.extend(encoded(data[start:end], variants, geometry, textures, counts,
                           pair=pair, compact=compact, raw=version == 4, delta=delta))
        counts['models'] += 1
    return bytes(out)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('banks', nargs='*', help='monsters, pbr, forms, mega (default all)')
    cli.add_argument('--source', type=Path, default=ROOT/'filesystem')
    cli.add_argument('--output', type=Path, default=ROOT/'build/packed-models')
    cli.add_argument('--pair', action='store_true', help='Share a stream between neighboring pages')
    cli.add_argument('--compact', action='store_true', help='Pair pages and use short texture offsets')
    cli.add_argument('--delta', nargs='?', const=64, type=int, default=0, metavar='BYTES',
                     help='Repack static RGBA pages saving at least BYTES each (default 64)')
    args = cli.parse_args()
    if args.delta and (args.delta < 16 or args.delta % 16 or args.compact or args.pair):
        cli.error('Use --delta alone with a positive multiple of 16 bytes')
    if args.source.resolve() == args.output.resolve():
        cli.error('Use a separate output directory for comparison')
    args.output.mkdir(parents=True, exist_ok=True)
    total = Counter()
    for name in args.banks or BANKS:
        if name not in BANKS:
            cli.error(f'Unknown model bank {name}')
        counts = Counter()
        path = args.source / (name + '.bin')
        data = path.read_bytes()
        result = rebuild(data, counts, pair=args.pair, compact=args.compact, delta=args.delta)
        _check(len(data) - len(result) == counts['saved'], 'bank size')
        (args.output/path.name).write_bytes(result)
        print(f'{name}: {dict(counts)}', flush=True)
        total.update(counts)
    print(f'Total: {dict(total)}')


if __name__ == '__main__':
    main()
