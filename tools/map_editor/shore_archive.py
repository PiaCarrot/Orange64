"""Shared IWS terrain directory for authoring, baking and ROM inspection.

Up to 32 districts retain IWS1 exactly. IWS2 keeps the same 16-byte
directory entries and places each compression flag in the high bit of
its far offset. Offsets returned here are always untagged.
"""
from struct import unpack_from

MAX_DISTRICTS = 128
MAX_AREAS = 251
FAR_PACKED = 1 << 31


def survey_ids(values):
    """First area of each district. IDs 251–254 and 255 belong to Fly."""
    if (not isinstance(values, (tuple, list)) or not 1 <= len(values) <= MAX_DISTRICTS
            or any(type(v) is not int or not 0 <= v < MAX_AREAS for v in values)
            or values[0] != 0 or sorted(set(values)) != list(values)):
        raise ValueError("Invalid district survey area IDs")
    return tuple(values)


def signature(count):
    if not 1 <= count <= MAX_DISTRICTS:
        raise ValueError(f"Unsupported terrain district count: {count}")
    return b"IWS1" if count <= 32 else b"IWS2"


def district_count(data):
    if len(data) < 16:
        raise ValueError("Missing terrain header")
    magic, count, flags, reserved = unpack_from(">4sIII", data)
    if (magic != signature(count) or reserved or flags & 1 or flags >> count
            or (count > 32 and flags)):
        raise ValueError("Invalid terrain archive header")
    return count


def directory(data, *, size=None):
    """Read a whole archive, or just its directory with the known file size."""
    count = district_count(data)
    if size is None:
        size = len(data)
    start = 16*(count+1)
    if len(data) < start or not start < size < FAR_PACKED:
        raise ValueError("Invalid terrain directory size")
    flags, = unpack_from(">I", data, 8)
    entries = []
    for i in range(count):
        meta, length, near, far = unpack_from(">4I", data, 16*(i+1))
        end = unpack_from(">I", data, 16*(i+2))[0] if i+1 < count else size
        if count > 32 and i and far & FAR_PACKED:
            flags |= 1 << i
            far &= ~FAR_PACKED
        if (meta != start or not 3760 < length <= 24576 or not meta+length <= end <= size
                or (meta | length | end | far) & 15
                or (i == 0 and (near or far or meta+length != end))
                or (i > 0 and not meta+length == near < far < end)):
            raise ValueError(f"Invalid terrain directory for district {i}")
        entries.append((meta, length, near, far))
        start = end
    return entries, flags


def read_directory(stream):
    """Inspect at most 2,064 bytes even when a map is backed by a large ROM."""
    stream.seek(0)
    header = stream.read(16)
    records = stream.read(16*district_count(header))
    return directory(header + records, size=stream.seek(0, 2))
