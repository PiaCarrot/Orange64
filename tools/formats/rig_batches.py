"""Read the original IWM1 mesh and check its N64 joint packing budget."""
from struct import unpack_from
from .monster_compact import _expand

if "." in __package__:
    from ..monster_mesh import transform
else:
    from monster_mesh import transform


def batches(blob, offset, size):
    _, expected, bones, materials, _, _, pos, packed, fire = unpack_from(
        ">HH4BIHH", blob, offset)
    end = offset + 16
    body = (_expand(blob[end:end+packed], size-16) if packed else blob[end:offset+size])
    pos -= 16
    limit = (fire or size) - 16
    body = transform(body, pos, limit, bones, expand=True)
    count = 0
    while 0 <= pos <= limit-8:
        total, paired, mat, indices = unpack_from(">4H", body, pos)
        if not total:
            if count != expected:
                raise ValueError("wrong mesh vertex count")
            return
        if (total > 54 or paired > total or paired & 1 or not 1 <= indices <= 288 or
                (mat != 0xffff and mat >= materials)):
            raise ValueError("invalid mesh batch header")
        count += (total+1) & ~1
        start = pos + 8
        ptr = start + 16*total
        next_pos = (ptr + 2*indices + 7) & ~7
        if next_pos > limit-8:
            raise ValueError("mesh exceeds geometry region")
        # (joint, xyz, packed normal, RGB, uv). The alpha bytes of each
        # run's first pair are command tags and change when a run grows.
        vertices = []
        while len(vertices) < paired:
            joint, length = body[start+19]-160, body[start+23]-160
            if (not 0 <= joint < bones or length & 1 or
                    not 0 < length <= paired-len(vertices)):
                raise ValueError("invalid joint run")
            for _ in range(length//2):
                p = body[start:start+32]
                for i in (0, 1):
                    vertices.append(bytes([joint]) + p[8*i:8*i+8] + p[16+4*i:19+4*i]
                                    + p[24+4*i:28+4*i])
                start += 32
        tails = set()
        for _ in range(total - paired):
            joint = body[start+11]
            if joint >= bones or joint in tails:
                raise ValueError("invalid single vertex")
            tails.add(joint)
            vertices.append(bytes([joint]) + body[start:start+8] + b"\xff\xff\xff"
                            + body[start+12:start+16])
            start += 16
        strip = unpack_from(f">{indices}H", body, ptr)
        if any(i & 0x7fff >= total for i in strip):
            raise ValueError("strip index out of range")
        yield mat, vertices, strip, next_pos-pos, (total-paired)*16
        pos = next_pos
    raise ValueError("missing final batch marker")


def check_prefix(blob, offset, size):
    """Whole initial batches cover total growth. Include the end marker."""
    batches_size = [(n+pad, pad) for _, _, _, n, pad in batches(blob, offset, size)]
    growth = sum(pad for _, pad in batches_size)
    prefix = 0
    for n, _ in batches_size:
        if prefix >= growth:
            break
        prefix += n
    if prefix+8 > 2560:
        raise ValueError(f"joint prefix requires {prefix+8} bytes, limit is 2560")
    return prefix+8
