"""Read the final model directories and pack only reachable battle art.

All 552 records keep their two party frames and both palettes. When no
3D mapping exists, the trailing block feeds the same bounded page decoder
as a model material. This runs after generating all model banks.
"""
from pathlib import Path
from struct import unpack_from, pack_into
if "." in __package__:
    from ..formats.monster_compact import MAX_RIGS, read_alias, _align, _pad, _expand, _lz4
else:
    from formats.monster_compact import MAX_RIGS, read_alias, _align, _pad, _expand, _lz4

COUNT = 552
STRIDE = 160
START = (COUNT + 1) * STRIDE
WORKSPACE = 2176


def require(ok, message):
    if not ok:
        raise ValueError("monster.icons: " + message)


def battle_ids(folder):
    """Mirror load_model for a battle, including the special field Wingull."""
    result = set()
    for name in ("forms.bin", "mega.bin", "monsters.bin", "pbr.bin"):
        with (Path(folder) / name).open("rb") as f:
            magic, rows, limit, offset, revision = unpack_from(">4sHHII", f.read(16))
            require(magic == b"IWM1" and revision in (4, 5, 6, 7, 8) and 0 < rows <= MAX_RIGS
                    and limit > COUNT and offset == (rows + 1) * 16, name)
            f.seek(offset)
            ids = f.read(2 * limit)
            require(len(ids) == 2 * limit, name)
        for i in range(1, COUNT + 1):
            if name == "mega.bin" and i < 502:
                continue
            if name == "monsters.bin" and i == 254:
                continue
            slot, _ = read_alias(ids, 2 * i)
            require(slot <= rows, f"{name} slot {slot}")
            if slot:
                result.add(i)
    return result


def encode(raw):
    require(96 <= len(raw) <= 4192 and len(raw) % 16 == 0, "unaligned sprite")
    # The PI decoder may write up to eight more bytes. Copy the last
    # eight literally, exactly as load_page already does for materials.
    block = _lz4(raw[:-8]) + raw[-8:]
    if len(block) <= WORKSPACE and _align(len(block)) < len(raw):
        require(_expand(block[:-8], len(raw) - 8) + block[-8:] == raw, "round trip")
        return 0x4000 | len(block), _pad(block)
    return 0, raw


def read(blob, species):
    raw, offset, mode = unpack_from(">HIH", blob, STRIDE * species + 146)
    if not raw:
        require(not offset and not mode, "absent sprite has data")
        return b""
    require(96 <= raw <= 4192 and raw % 16 == 0 and offset >= START
            and offset % 16 == 0, f"bad sprite {species}")
    width = mode & 0x3fff if mode else raw
    end = offset + _align(width)
    require(end <= len(blob), f"truncated sprite {species}")
    payload = blob[offset:offset + width]
    if not mode:
        return bytes(payload)
    require(mode >> 14 == 1 and 8 < width <= WORKSPACE and _align(width) < raw,
            f"bad encoding {species}")
    return _expand(payload[:-8], raw - 8) + payload[-8:]


def verify(blob, folder):
    require(unpack_from(">4sHH", blob) == (b"IWI2", COUNT, STRIDE), "wrong directory")
    mapped = battle_ids(folder)
    direct = paired = 0
    end = START
    for i in range(1, COUNT + 1):
        pos = i * STRIDE
        require(unpack_from(">H", blob, pos)[0] == i, f"bad party record {i}")
        data = read(blob, i)
        require(bool(data) == (i not in mapped), f"regenerate after rig change at {i}")
        if not data:
            continue
        paired += 1
        _, offset, mode = unpack_from(">HIH", blob, pos + 146)
        require(offset == end, f"non-contiguous sprite {i}")
        end += _align(mode & 0x3fff) if mode else len(data)
        direct += not mode
        cursor = 96
        for view in (64, 80):
            w, h, stride, rows, start = unpack_from(">4BI", data, view)
            require(start == cursor and 0 < w <= stride - 2 and 0 < h <= rows - 2
                    and stride % 16 == rows % 2 == 0 and rows * stride <= 4096,
                    f"bad sprite dimensions {i}")
            cursor += rows * stride // 2
        require(cursor == len(data), f"bad sprite size {i}")
    require(end == len(blob), "unreferenced data")
    return paired, direct


def repack(original, folder):
    """Convert the previous production bank and verify retained artwork."""
    version, count, stride = unpack_from(">4sHH", original)
    require(version in (b"IWI1", b"IWI2") and (count, stride) == (COUNT, STRIDE)
            and len(original) >= START, "expected original")
    out = bytearray(original[:START])
    out[0:4] = b"IWI2"
    mapped = battle_ids(folder)
    for i in range(1, COUNT + 1):
        pos = STRIDE * i + 146
        length, address = unpack_from(">HI", original, pos)
        out[pos:pos + 14] = bytes(14)
        if i not in mapped:
            source = (read(original, i) if version == b"IWI2" else
                      bytes(original[address:address + length]))
            require(source and len(source) == length, f"missing art {i}, regenerate from original sprites")
            mode, block = encode(source)
            pack_into(">HIH", out, pos, length, len(out), mode)
            out.extend(block)
            require(read(out, i) == source, f"changed image {i}")
    verify(out, folder)
    return bytes(out)
