"""Independent PCM blocks for the 22,050 Hz field and move channels.

A directory entry stores the first payload length and total padded span.
Each payload is followed by the next length and then zero padding to a
PI boundary. All payloads are first differences modulo 256, starting from zero
for each block. Store them literally when LZ4 saves no DMA traffic.
No seeking or second DMA is needed between blocks.
"""
from itertools import accumulate
from struct import pack, pack_into, unpack_from
from monster_compact import _align, _expand, _lz4

STEP = 1024
RATE = 22050
HEADER = 4096
FIELD = b"IWF3"
MOVES = b"IWS3"


def require(ok, message):
    if not ok:
        raise ValueError("Sound bank: " + message)


def encode(data):
    delta = bytes((b-a) & 255 for a,b in zip(b"\0"+data, data))
    payload = _lz4(delta) if len(data) >= 12 else delta
    return payload if _align(len(payload)+2) < _align(len(data)+2) else delta


def decoded(blob, magic):
    """Strict round trip for the authoring tools and the cartridge check."""
    require(len(blob) >= HEADER and not len(blob) % 16, "file size")
    tag, limit, rate, size, count = unpack_from(">4sHHII", blob)
    require(tag == magic and limit == 255 and rate == RATE and size == len(blob), "header")
    cursor = HEADER
    sounds = {}
    for i in range(1, 256):
        key, gain, offset, frames, length, units = unpack_from(">HHIIHH", blob, i*16)
        if not key:
            require(not (gain | offset | frames | length | units), "nonempty unused slot")
            continue
        end = cursor + units*16
        require(key == i and 0 < gain <= 124 and offset == cursor and
                frames and units and end <= size, f"entry {i}")
        pcm = bytearray()
        while frames:
            n = min(frames, STEP)
            stop = cursor + _align(length+2)
            require(0 < length <= n and stop <= end, f"block in {i}")
            block = blob[cursor:cursor+length]
            differences = block if length == n else _expand(block, n)
            pcm.extend(v & 255 for v in accumulate(differences))
            require(not any(blob[cursor+length+2:stop]), "nonzero padding")
            length, = unpack_from(">H", blob, cursor+length)
            cursor = stop
            frames -= n
        require(cursor == end and length == 0, f"terminator in {i}")
        sounds[i] = gain, bytes(pcm)
    require(cursor == size and len(sounds) == count, "directory count or trailing data")
    return sounds


def bank(magic, sounds):
    """Map one-based source IDs to (gain, signed mono PCM bytes)."""
    require(magic in (FIELD, MOVES), "unknown bank type")
    out = bytearray(HEADER)
    for key, (gain, data) in sorted(sounds.items()):
        require(0 < key <= 255 and 0 < gain <= 124 and len(data), "invalid sound")
        start = len(out)
        pcm = bytes(data)
        blocks = [encode(pcm[i:i+STEP]) for i in range(0,len(pcm),STEP)]
        for i, block in enumerate(blocks):
            out.extend(block)
            out.extend(pack(">H", len(blocks[i+1]) if i+1 < len(blocks) else 0))
            out.extend(bytes(-len(out) % 16))
        pack_into(">HHIIHH", out, key*16, key, gain, start, len(pcm),
                  len(blocks[0]), (len(out)-start)//16)
    pack_into(">4sHHII", out, 0, magic, 255, RATE, len(out), len(sounds))
    require(decoded(out, magic) == sounds, "PCM or gain changed")
    return out
