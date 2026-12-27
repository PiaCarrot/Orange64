"""Pack the original big-endian, 22-joint character animation bank for PI reads."""
from collections import Counter
from pathlib import Path
from struct import iter_unpack, pack, unpack_from

BONES = 22
STRIDE = BONES * 16
CAPACITY = 1024

# IWK3 uses the ten spare bits in each mask for independent rest-pose
# selections. Word indices in the uncompressed frame alternate q, p.
# Rotations: body, arms, legs. Translations: spine, pack and shoulders.
GROUPS = (
    (range(0, 16, 2), 8, 54),
    (range(16, 32, 2), 8, 57),
    (range(32, 44, 2), 16, 60),
    (range(5, 10, 2), 32, 22),
    (range(15, 20, 2), 32, 27),
)


def _profiles(frames, rest):
    # Row zero preserves the original per-joint prediction. Keep row order
    # stable on ties by counting in source frame order.
    for words, count, shift in GROUPS:
        default = tuple(rest[j] for j in words)
        groups = Counter(tuple(frame[j] for j in words) for frame in frames)
        groups.pop(default, None)
        rows = [default] + [row for row, _ in groups.most_common(count-1)]
        yield words, shift, rows + [default] * (count-len(rows))


def _pack(frames, rest, profiles):
    offsets = [0]
    body = bytearray()
    for frame in frames:
        expected = rest.copy()
        flags = 0
        for words, shift, rows in profiles:
            # One matching word saves eight bytes, even for a partial match.
            best = max(range(len(rows)), key=lambda i: sum(
                frame[j] == value for j, value in zip(words, rows[i])))
            flags |= best << shift
            for j, value in zip(words, rows[best]):
                expected[j] = value
        literals = []
        for j, (value, default) in enumerate(zip(frame, expected)):
            if value != default:
                flags |= 1 << (j//2 + (0 if j%2 else 32))
                literals.append(value)
        # The last word tells the console how to expand in reverse into the
        # DMA buffer. Fully literal frames are identified by their length.
        packet = frame if len(literals)+1 >= 2*BONES else literals+[flags]
        body.extend(pack(f'>{len(packet)}Q', *packet))
        offsets.append(len(body)//8)
    table = ([v for _, _, rows in profiles for row in rows for v in row]
             if profiles else rest[::2])
    directory = pack(f'>{len(table)}Q{len(offsets)}H', *table, *offsets)
    directory += bytes(-len(directory) % 16)
    base = 16 + len(directory)
    magic = b'IWK3' if profiles else b'IWK2'
    return pack('>4sHHII', magic, BONES, len(frames), base, base+len(body)) + directory + body


def encode(raw):
    if not raw or len(raw) % STRIDE or len(raw) > CAPACITY * STRIDE:
        raise ValueError("Expected 1 to 1024 complete 22-joint frames")
    frames = list(iter_unpack(f'>{2*BONES}Q', raw))
    rest = [0 if j%2 else Counter(col).most_common(1)[0][0]
            for j, col in enumerate(zip(*frames))]
    # Short or unusual banks may be smaller with one default per joint.
    profiles = list(_profiles(frames, rest))
    return min(_pack(frames, rest, []), _pack(frames, rest, profiles), key=len)


def decode(blob):
    if len(blob) < 16:
        raise ValueError("Truncated actor bank header")
    magic, bones, n, base, length = unpack_from('>4sHHII', blob)
    if magic not in (b'IWK2', b'IWK3') or bones != BONES or not 0 < n <= CAPACITY:
        raise ValueError("Unsupported actor bank")
    size = BONES if magic == b'IWK2' else sum(len(words)*count for words, count, _ in GROUPS)
    expected = (16 + size*8 + 2*(n+1) + 15) & ~15
    if length != len(blob) or base != expected or base > length:
        raise ValueError("Incorrect actor bank size")
    offsets = unpack_from(f'>{n+1}H', blob, 16+size*8)
    if offsets[0] or base + offsets[-1]*8 != length:
        raise ValueError("Incorrect actor bank directory")
    raw = bytearray()
    for f in range(n):
        start, end = (base + v*8 for v in offsets[f:f+2])
        if not 0 < end-start <= STRIDE:
            raise ValueError(f"Bad actor frame length at {f}")
        if end-start == STRIDE:
            raw.extend(blob[start:end])
            continue
        flags, = unpack_from('>Q', blob, end-8)
        frame = [0]*(2*BONES)
        if magic == b'IWK2':
            if ((flags >> 32) | (flags & 0xffffffff)) >> BONES:
                raise ValueError(f"Unexpected rest selector at frame {f}")
            frame[::2] = unpack_from(f'>{BONES}Q', blob, 16)
        else:
            at = 16
            for words, count, shift in GROUPS:
                row = (flags >> shift) & (count-1)
                stride = len(words)*8
                frame[words.start:words.stop:2] = unpack_from(f'>{len(words)}Q', blob, at+row*stride)
                at += count*stride
        for j in range(BONES):
            for k, mask in ((j*2, flags >> 32), (j*2+1, flags)):
                if mask & (1 << j):
                    if start >= end-8:
                        raise ValueError(f"Missing actor literals at frame {f}")
                    frame[k], = unpack_from('>Q', blob, start)
                    start += 8
        if start != end-8:
            raise ValueError(f"Unused actor literals at frame {f}")
        raw.extend(pack(f'>{2*BONES}Q', *frame))
    return bytes(raw)


if __name__ == '__main__':
    root = Path(__file__).resolve().parents[1]
    source = (root / 'art/motion.bin').read_bytes()
    bank = encode(source)
    if decode(bank) != source:
        raise ValueError("Failed lossless character pose check")
    (root / 'filesystem/motion.bin').write_bytes(bank)
    print(f'Actor poses: {len(source)//STRIDE} frames, {len(source):,} -> {len(bank):,} bytes')
