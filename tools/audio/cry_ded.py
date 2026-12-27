"""Prism DED bitstream for the N64 cry bank. All codes are MSB first.

Each recording has its own Huffman tree over the sixteen differences
between consecutive wave samples. Prism's bytecode contains LR35902
branch distances. Emit real distances even though the N64 only needs
the shape of the tree. See docs/legacy-cries.md for the bank wrapper.
"""
from collections import Counter
from heapq import heapify, heappop, heappush
from struct import pack, unpack_from


def _tree(deltas):
    counts = Counter(deltas)
    queue = [(counts[i], i, i) for i in range(16)]
    heapify(queue)
    for tie in range(16, 31):
        a, _, left = heappop(queue)
        b, _, right = heappop(queue)
        heappush(queue, (a+b, tie, (left, right)))
    return queue[0][2]


def _prefixes(node):
    """Return serialized tree, compiled size in Prism, and symbol codes."""
    if isinstance(node, int):
        return b'', 0, {node: (0, 0)}
    left, right = map(_prefixes, node)
    # DED has no short form for a leaf followed by a branch. For two
    # branches the smaller goes first so the relative jump always fits.
    if not left[1] or 0 < right[1] < left[1]:
        left, right = right, left
    ldata, lsize, lcodes = left
    rdata, rsize, rcodes = right
    if not lsize:
        header = bytes((0xc0 | next(iter(rcodes)), next(iter(lcodes))))
        size = 12
    elif not rsize:
        header = bytes((0x80 | next(iter(rcodes)),))
        size = 9
    else:
        assert lsize < 128
        header = bytes((lsize,))
        size = 8
    codes = {i: (bits, n+1) for i, (bits, n) in lcodes.items()}
    codes.update({i: (bits | (1 << n), n+1) for i, (bits, n) in rcodes.items()})
    return header+ldata+rdata, size+lsize+rsize, codes


def encode(samples):
    """Encode centered wave values (-8..7), padding only the last block."""
    if not 0 < len(samples) <= 32*65535 or min(samples) < -8 or max(samples) > 7:
        raise ValueError('Invalid DED wave data')
    deltas = bytearray()
    last = 0
    for value in samples:
        deltas.append((value-last) & 15)
        last = value
    deltas.extend(bytes(-len(deltas) % 32))
    tree, _, codes = _prefixes(_tree(deltas))
    out = bytearray(tree + pack('<BH', 255, len(deltas)//32))
    bits = have = 0
    for delta in deltas:
        code, width = codes[delta]
        bits = (bits << width) | code
        have += width
        while have >= 8:
            have -= 8
            out.append(bits >> have)
            bits &= (1 << have)-1
    if have:
        out.append((bits << (8-have)) | (255 >> have))
    return bytes(out)


def decode(data):
    """Independent bit-at-a-time reader. Return all 32-sample blocks."""
    pos = 0
    symbols = []

    def tree(depth):
        nonlocal pos
        if depth >= 15 or pos >= len(data):
            raise ValueError('Incomplete DED tree')
        header = data[pos]
        pos += 1
        if header < 128:
            left, jump = tree(depth+1)
            right, size = tree(depth+1)
            if header != jump:
                raise ValueError('Invalid DED branch')
            return (left, right), 8+jump+size
        right = header & 15
        symbols.append(right)
        if header < 144:
            left, size = tree(depth+1)
            return (left, right), 9+size
        if 192 <= header < 208 and pos < len(data):
            left = data[pos]
            pos += 1
            symbols.append(left)
            return (left, right), 12
        raise ValueError('Invalid DED leaf')

    root, _ = tree(0)
    if sorted(symbols) != list(range(16)) or pos+3 > len(data) or data[pos] != 255:
        raise ValueError('Invalid DED header')
    count = 32 * unpack_from('<H', data, pos+1)[0]
    node = root
    result = []
    level = 8
    for i in range(pos+3, len(data)):
        byte = data[i]
        for shift in range(7, -1, -1):
            node = node[(byte >> shift) & 1]
            if isinstance(node, tuple):
                continue
            level = (level + node) & 15
            result.append(level-8)
            node = root
            if len(result) == count:
                pad = (1 << shift)-1
                if byte & pad != pad or any(data[i+1:]) or len(data)-1-i > 15:
                    raise ValueError('Invalid DED padding')
                return result
    raise ValueError('Truncated DED stream')


def playback(wave, rate, frames, output_rate=22050):
    """Match the cartridge's integer linear interpolation exactly."""
    pcm = []
    # Rounding from the source rate can leave one extra output frame.
    wave = wave + [wave[-1]]*2
    phase = index = 0
    for _ in range(frames):
        a = wave[index]
        b = wave[index+1]
        pcm.append((a*output_rate+(b-a)*phase)*4096//output_rate)
        phase += rate
        if phase >= output_rate:
            phase -= output_rate
            index += 1
    return pcm
