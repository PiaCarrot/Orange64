"""IWM1 v8. Group vertex attributes and predict strip indices before LZ4.

The model directory still describes the expanded Tiny3D slot. Batches keep
their byte offsets, so the loader can restore one at a time. A batch that
uses custom vertex colors can always retain its original representation.
"""
import argparse
from pathlib import Path
from struct import pack, pack_into, unpack_from

if __package__:
    from .formats.monster_compact import MAX_RIGS, _align, _check, _expand, _lz4, _pad
else:
    from formats.monster_compact import MAX_RIGS, _align, _check, _expand, _lz4, _pad

NAMES = ('monsters', 'pbr', 'forms', 'mega')
FILTERED = 0x8000
MIRROR_X, MIRROR_Z = 0x4000, 0x2000
MIRROR = MIRROR_X | MIRROR_Z
TAG = 160

# Two common strip deltas per token, including their restart bits. Use
# the cartridge's table directly so both directions agree on every code.
_pair_text = (Path(__file__).resolve().parents[1]/'src/mesh_pairs.inc').read_text('ascii')
PAIRS = tuple(int(word, 16) for word in _pair_text.split(',') if word.strip())
_check(len(set(PAIRS)) == len(PAIRS) == 128 and
       all(0 <= p <= 0xffff and not p & 0x4040 for p in PAIRS), 'bad strip pair table')
PAIR_CODES = {p: 64 | (i & 63) | ((i & 64) << 1) for i, p in enumerate(PAIRS)}


def _strip(codes):
    """Bit 6 is unused by the six-bit delta and high restart flag."""
    packed = bytearray()
    i = 0
    while i < len(codes):
        if i+1 < len(codes):
            pair = PAIR_CODES.get((codes[i] << 8) | codes[i+1])
            if pair is not None:
                packed.append(pair)
                i += 2
                continue
        packed.append(codes[i])
        i += 1
    saved = len(codes)-len(packed)
    # At most 144 pairs. Keep the right edge fixed for in-place reads.
    return bytes([saved]) + bytes(len(codes)+saved-1) + packed


def _unstrip(packet, count):
    saved = packet[0]
    _check(saved <= count//2 and not any(packet[1:count+saved]), 'bad index padding')
    codes = bytearray()
    for code in packet[count+saved:]:
        if code & 64:
            codes.extend(pack('>H', PAIRS[(code & 63) | ((code & 128) >> 1)]))
        else:
            codes.append(code)
    _check(len(codes) == count, 'wrong strip pair count')
    return codes


def _reflect(spatial, axis, mask=None):
    """Fold symmetric positions and their 5-bit normals for LZ4.

    Keep a bit per row so signed minima and asymmetric details stay exact.
    A zero coordinate can still have a normal pointing to the other side.
    """
    n = len(spatial)//8
    flags = bytearray((n+7)//8)
    out = bytearray(spatial)
    pos, shift = (0, 11) if axis == MIRROR_X else (4, 0)
    for i in range(n):
        k = 8*i
        value = unpack_from('>h', spatial, k+pos)[0]
        normal = unpack_from('>H', spatial, k+6)[0]
        field = (normal >> shift) & 31
        bit = 128 >> (i & 7)
        flip = mask[i//8] & bit if mask is not None else value < 0 or (not value and field >= 16)
        if flip:
            flags[i//8] |= bit
            pack_into('>H', out, k+pos, -value & 0xffff)
            pack_into('>H', out, k+6, normal ^ ((field ^ (-field & 31)) << shift))
    return out, flags


def _filter(vertices, paired, bones, mirror):
    """Order the live vertices as the RSP will see them, folding in odd tails."""
    spatial, uv, runs = (bytearray() for _ in range(3))
    n = len(vertices)//16
    tails = {vertices[16*i+11]: i for i in range(paired, n)}
    _check(len(tails) == n-paired and all(j < bones for j in tails), 'invalid singletons')
    order = []

    def singleton(i):
        order.append(i)
        spatial.extend(vertices[16*i:16*i+8])
        uv.extend(vertices[16*i+12:16*i+16])

    start = 0
    while start < 16*paired:
        joint, length = vertices[start+19], vertices[start+23]
        count = length - TAG
        _check(TAG <= joint < TAG+bones and count > 0 and not count & 1
               and start + count*16 <= paired*16, 'invalid joint run')
        tag = bytes((255, 255, 255, joint, 255, 255, 255, length))
        for i in range(start, start + count*16, 32):
            if vertices[i+16:i+24] != tag:
                return None
            spatial.extend(vertices[i:i+16])
            uv.extend(vertices[i+24:i+32])
            order.extend((i//16, i//16+1))
        last = tails.pop(joint-TAG, None)
        runs.extend((joint, length + int(last is not None)))
        if last is not None:
            singleton(last)
        start += count*16
    for joint, i in tails.items():
        runs.extend((joint+TAG, TAG+1))
        singleton(i)
    # Preserve the original order and unused bytes for lossless authoring.
    literal = b''.join(vertices[i+8:i+12] for i in range(start, len(vertices), 16))
    free = len(vertices) - (12*n + len(runs) + len(literal))
    if free < 0:
        return None
    flags = b''
    if mirror and n >= 2 and free >= (n+7)//8:
        spatial, bits = _reflect(spatial, mirror)
        if any(bits):
            flags = bits
    result = spatial + uv[::2] + uv[1::2] + flags + runs + literal
    remap = [0]*n
    for new, old in enumerate(order):
        remap[old] = new
    return result.ljust(len(vertices), b'\0'), remap, mirror if flags else 0


def _restore(vertices, paired, bones, mirror):
    n = len(vertices)//16
    uv = bytearray(4*n)
    uv[::2] = vertices[8*n:10*n]
    uv[1::2] = vertices[10*n:12*n]
    out = bytearray()
    order, odd = [], {}
    k = 12*n
    if mirror:
        _check(mirror in (MIRROR_X, MIRROR_Z) and n >= 2, 'bad mirror axis')
        size = (n+7)//8
        bits = vertices[k:k+size]
        spatial, used = _reflect(vertices[:8*n], mirror, bits)
        _check(used == bits, 'nonzero mirror padding')
        vertices = spatial + vertices[8*n:]
        k += size
    i = 0
    while i < n:
        joint, length = vertices[k:k+2]
        k += 2
        count = length - TAG
        _check(TAG <= joint < TAG+bones and 0 < count <= n-i, 'bad filtered joint run')
        tag = bytes((255, 255, 255, joint, 255, 255, 255, length - (count & 1)))
        for j in range(i, i+count-1, 2):
            order.extend((len(out)//16, len(out)//16+1))
            out.extend(vertices[8*j:8*j+16] + tag + uv[4*j:4*j+8])
        i += count
        if count & 1:
            _check(joint-TAG not in odd, 'repeated singleton')
            odd[joint-TAG] = i-1
            order.append(None)
    _check(len(out) == 16*paired and k+4*len(odd) <= len(vertices), 'wrong tail size')
    for _ in range(n-paired):
        joint = vertices[k+3]
        _check(joint in odd, 'missing tail')
        j = odd.pop(joint)
        order[j] = len(out)//16
        out.extend(vertices[8*j:8*j+8] + vertices[k:k+4] + uv[4*j:4*j+4])
        k += 4
    _check(not any(vertices[k:]), 'bad filtered vertex padding')
    return out, order


def transform(body, pos, limit, bones, *, expand, mirror=0):
    """Transform just the batches in the LZ4 output, excluding the 16-byte header."""
    _check(0 <= pos < limit <= len(body) and not pos & 7, 'invalid geometry bounds')
    out = bytearray(body)
    while pos + 8 <= limit:
        n, tagged, _, count = unpack_from('>4H', body, pos)
        if not n:
            return bytes(out)
        paired = tagged & ~(FILTERED | MIRROR)
        start = pos + 8
        strip = start + 16*n
        end = strip + 2*count
        _check(n <= 54 and paired <= n and not paired & 1 and 0 < count <= 288
               and (tagged & FILTERED or tagged == paired)
               and end+8 <= limit, 'invalid mesh batch')
        verts = body[start:strip]
        if expand and tagged & FILTERED:
            pack_into('>H', out, pos+2, paired)
            out[start:strip], order = _restore(verts, paired, bones, tagged & MIRROR)
            prev = 0
            for i, value in enumerate(_unstrip(body[strip:end], count)):
                prev = (prev+value) & 63
                _check(not value & 64 and prev < n, 'invalid predicted strip index')
                pack_into('>H', out, strip+2*i, order[prev] | ((value & 128) << 8))
        elif not expand:
            _check(tagged == paired, 'already filtered mesh')
            filtered = _filter(verts, paired, bones, mirror)
            if filtered is not None:
                out[start:strip], remap, axis = filtered
                pack_into('>H', out, pos+2, paired | FILTERED | axis)
                codes = bytearray(count)
                prev = 0
                for i, word in enumerate(unpack_from(f'>{count}H', body, strip)):
                    cur = word & 0x7fff
                    _check(cur < n, 'invalid source strip index')
                    cur = remap[cur]
                    codes[i] = ((cur-prev) & 63) | ((word >> 8) & 128)
                    prev = cur
                out[strip:end] = _strip(codes)
        pos = (end+7) & ~7
    raise ValueError('missing geometry end marker')


def read_geometry(blob, size):
    packed = unpack_from('>H', blob, 12)[0]
    stored = 16+_align(packed) if packed else size
    _check(16 < stored <= size <= 37152 and stored <= len(blob), 'invalid mesh size')
    raw = _expand(blob[16:16+packed], size-16) if packed else blob[16:size]
    return stored, raw


def _store(blob, new, textures):
    block = _lz4(new)
    pad = _align(len(block))
    if pad >= len(new) or textures < 32 + (len(block) >> 8) + pad-len(block):
        prefix = blob[:12] + b'\0\0' + blob[14:16] + new
    else:
        prefix = blob[:12] + pack('>H', len(block)) + blob[14:16] + _pad(block)
    return prefix


def convert_model(blob, size, textures, *, expand, repack=False):
    stored, body = read_geometry(blob, size)
    _, _, bones, _, _, _, first, _, fire = unpack_from('>HH4BIHH', blob)
    args = first-16, (fire or size)-16, bones
    if expand or repack:
        original = transform(body, *args, expand=True)
        if expand:
            return blob if original == body else _store(blob, original, textures) + blob[stored:]
        body = original
    # Choose per model after real LZ4, including the cartridge alignment.
    # Always keep the original representation if all alternatives grow.
    prefix = blob[:stored]
    for axis in (0, MIRROR_X, MIRROR_Z):
        new = transform(body, *args, expand=False, mirror=axis)
        if new == body:
            continue
        candidate = _store(blob, new, textures)
        if len(candidate) < len(prefix):
            _check(transform(new, *args, expand=True) == body, 'mesh round trip changed data')
            prefix = candidate
    return prefix + blob[stored:]


def convert_bank(data, *, expand=False, repack=False):
    magic, n, slots, index, version = unpack_from('>4sHHII', data)
    _check(not (expand and repack), 'select one geometry conversion')
    _check(magic == b'IWM1' and version == (8 if expand or repack else 7) and
           1 <= n <= MAX_RIGS and index == (n+1)*16, 'unexpected source bank')
    out = bytearray(data[:index+slots*2])
    pack_into('>I', out, 12, 7 if expand else 8)
    for i in range(1, n+1):
        a, geometry, textures = unpack_from('>III', data, i*16+4)
        b = unpack_from('>I', data, i*16+20)[0] if i < n else len(data)
        _check(index+2*slots <= a < b <= len(data) and (i > 1 or a == len(out))
               and not (a | b | geometry | textures) & 15, 'bad mesh bank span')
        pack_into('>I', out, i*16+4, len(out))
        out.extend(convert_model(data[a:b], geometry, textures, expand=expand, repack=repack))
    return bytes(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--input', type=Path, default=Path(__file__).resolve().parents[1]/'filesystem')
    ap.add_argument('--output', type=Path, required=True)
    ap.add_argument('--names', choices=NAMES, nargs='+', default=NAMES)
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument('--expand', action='store_true', help='restore the v7 geometry')
    mode.add_argument('--repack', action='store_true', help='optimize the geometry of an existing v8 bank')
    ap.add_argument('--check', action='store_true')
    args = ap.parse_args()
    if not args.check:
        args.output.mkdir(parents=True, exist_ok=True)
    for name in args.names:
        src, dst = (folder/(name+'.bin') for folder in (args.input, args.output))
        _check(src.resolve() != dst.resolve(), 'choose a separate output directory')
        raw = src.read_bytes()
        result = convert_bank(raw, expand=args.expand, repack=args.repack)
        if args.check:
            _check(dst.read_bytes() == result, 'stale ' + dst.name)
        else:
            dst.write_bytes(result)
        print(f'{name} {len(raw):,} -> {len(result):,} bytes', flush=True)


if __name__ == '__main__':
    main()
