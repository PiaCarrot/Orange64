"""IWTC v5. A reversible byte-plane filter for trainer geometry.

Each batch keeps its location, size, vertex order, weights and UVs. Fabric,
padding and portrait pages stay in their original layout. Index tokens use
the same restart flag and delta pairs as the creature model stream.
"""
from struct import pack_into, unpack_from
from .monster_compact import _expand

if "." in __package__:
    from ..monster_mesh import _strip, _unstrip
else:
    from monster_mesh import _strip, _unstrip


def filter_mesh(raw, size, *, restore=False):
    """Transform only the first size bytes of an expanded costume packet."""
    if size < 16 or size % 16 or len(raw)-size not in (0, 4096):
        raise ValueError("invalid trainer mesh size")
    result = bytearray(raw)
    pos = 0
    while pos+8 <= size:
        header = pos
        tag, n, faces, material, count = unpack_from('>BB3H', raw, pos)
        if not n:
            if tag or not pos or size-pos > 16 or any(raw[pos:size]):
                raise ValueError("invalid trainer mesh terminator")
            return bytes(result)
        begin = pos+8
        indices = begin+16*n
        end = indices+2*count
        pos = (end+7) & ~7
        if (n > 54 or not 3 <= count <= 288 or material > 2 or
                not 0 < faces <= count-2 or pos+8 > size or any(raw[end:pos])):
            raise ValueError("invalid trainer mesh batch")
        # Bake prepare()'s joint decision and channel order for the RSP.
        # The unpaired vertex of an odd skinned batch stays in Point format.
        paired = n & ~1
        stop = begin+16*paired
        if tag and (not restore or tag > 22 or paired != n):
            raise ValueError("invalid rigid trainer batch")
        if restore:
            result[header] = 0
            for i in range(16):
                col = i if i < 8 or i >= 12 else 8+(i+1)%4
                result[begin+col:stop:16] = raw[begin+i*paired:begin+(i+1)*paired]
            if result[begin+8:stop:16] != b'\xff'*paired:
                raise ValueError("nonopaque trainer vertex")
            result[begin+8:stop:16] = bytes(paired)
            if tag:
                if any(result[begin+6:stop:16]) or any(result[begin+7:stop:16]):
                    raise ValueError("invalid rigid normal")
                result[begin+7:stop:16] = bytes([tag-1])*paired
            prev = 0
            for i, code in enumerate(_unstrip(raw[indices:end], count)):
                prev = (prev+code) & 63
                if prev >= n:
                    raise ValueError("trainer vertex out of bounds")
                pack_into('>H', result, indices+2*i, prev | ((code & 128) << 8))
        else:
            joint = raw[begin+7]
            rigid = (paired == n and joint < 22 and not any(raw[begin+6:stop:16]) and
                     raw[begin+7:stop:16] == bytes([joint])*paired)
            if rigid:
                result[header] = joint+1
            if any(raw[begin+8:stop:16]):
                raise ValueError("invalid trainer RGB")
            for i in range(16):
                col = i if i < 8 or i >= 12 else 8+(i+1)%4
                plane = raw[begin+col:stop:16]
                if i == 11:
                    plane = b'\xff'*paired
                if rigid and i == 7:
                    plane = bytes(paired)
                result[begin+i*paired:begin+(i+1)*paired] = plane
            codes = bytearray()
            prev = 0
            for word in unpack_from('>%dH' % count, raw, indices):
                index = word & 0x7fff
                if index >= n:
                    raise ValueError("trainer vertex out of bounds")
                codes.append(((word >> 8) & 128) | ((index-prev) & 63))
                prev = index
            result[indices:end] = _strip(codes)
    raise ValueError("missing trainer mesh terminator")


def expand_coach(packet, mesh, fabric=0):
    return filter_mesh(_expand(packet, mesh+fabric), mesh, restore=True)
