"""Exercise the streaming formats, including layouts rare in current content."""
from pathlib import Path
from struct import unpack_from
import sys

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/'tools'))
import actor_keys as keys
import far_ground as far
import menu_pages as pages
import people_codec as people


def rejected(decoder, *args):
    try:
        decoder(*args)
    except (AssertionError, ValueError):
        return
    raise AssertionError(f'{decoder.__module__}.{decoder.__name__} accepted invalid data')


def altered(data, offset):
    return data[:offset] + bytes([data[offset] ^ 128]) + data[offset+1:]


def motion():
    rest = bytes(keys.STRIDE)
    full = b'\x05' * keys.STRIDE
    # One changed quaternion and one displacement, at opposite ends.
    ends = full[:8] + rest[8:-8] + full[-8:]
    raw = rest*2 + full + ends
    packed = keys.encode(raw)
    assert packed[:4] == b'IWK2'
    assert unpack_from('>5H', packed, 16+8*keys.BONES) == (0, 1, 2, 46, 49)
    assert keys.decode(packed) == raw
    rejected(keys.decode, packed[:-1])
    rejected(keys.decode, altered(packed, len(packed)-8))
    limit = rest*keys.CAPACITY
    assert keys.decode(keys.encode(limit)) == limit
    for invalid in (b'', rest[:-1], limit+rest):
        rejected(keys.encode, invalid)

    # Exercise every selector, then a frame that requires the raw fallback.
    # All other frames consist of the masks alone, even when every row
    # selector is at its maximum and both flag words have the sign bit set.
    poses = bytearray()
    for i in range(32):
        for j in range(keys.BONES):
            q = i % (8 if j < 16 else 16)
            p = i if j in (2, 3, 4, 7, 8, 9) else 0
            poses.extend(bytes([q])*8 + bytes([p])*8)
    poses.extend(b'\xff' * keys.STRIDE)
    packed = keys.encode(poses)
    base, = unpack_from('>I', packed, 8)
    assert packed[:4] == b'IWK3' and len(packed) == base+32*8+keys.STRIDE
    assert unpack_from('>II', packed, base+31*8) == (0xffc00000, 0xffc00000)
    assert keys.decode(packed) == poses
    for i in (0, 8, 12, base+7):
        rejected(keys.decode, altered(packed, i))
    rejected(keys.decode, packed[:15])
    rejected(keys.decode, packed[:-1])
    source = (root/'art/motion.bin').read_bytes()
    assert keys.decode((root/'filesystem/motion.bin').read_bytes()) == source
    assert keys.decode(keys.encode(source)) == source


def menu():
    literal = bytes(range(240))
    blank = bytes(240)
    tail = blank[:-8] + b'12345678'
    raw = literal + blank + tail + blank + literal
    data = pages.encode(raw, 240)
    entries = [unpack_from('>HH', data, 16+4*i) for i in range(5)]
    assert entries[0] == entries[4] and entries[0][1] == 240
    assert entries[1] == entries[3] and entries[1][1] & 0x8000
    assert 8 < entries[2][1] <= 224
    assert pages.decode(data, 5, 240) == raw
    for i in (0, 12, 16, 18):
        rejected(pages.decode, altered(data, i), 5, 240)
    for bad in (0, -16, 15, 32768):
        rejected(pages.encode, raw, bad)
    for file, (count, stride) in pages.MENUS.items():
        bank = (root/'filesystem'/file).read_bytes()
        assert pages.encode(pages.decode(bank, count, stride), stride) == bank


def characters():
    header = '{0,16,16,16,0}'
    raw = bytes(range(16)) + bytes(people.PAGE)*3
    data = people.encode(raw, header)
    assert people.verify(data, header) == raw
    assert data[28:34] == data[34:40] == data[40:46]
    for i in (0, 12, 16, 18, 20):
        rejected(people.decode, altered(data, i))
    rejected(people.verify, data, '')
    bank = (root/'filesystem/people.bin').read_bytes()
    layout = (root/'src/people_data.h').read_text()
    assert people.encode(people.verify(bank, layout), layout) == bank


def horizon():
    # All literal pages should automatically bypass the directory.
    noise = bytes(range(256))*4
    pale = bytes(1024)
    assert far.pack_horizon(noise)[16:] == noise
    for page in (noise, pale, pale*7 + noise):
        data = far.pack_horizon(page)
        assert far.unpack_horizon(data) == page
        rejected(far.unpack_horizon, data[:-1])
    compressed = far.pack_horizon(pale*7 + noise)
    assert unpack_from('>I', compressed, 8)[0] != 0
    rejected(far.unpack_horizon, altered(compressed, 16))
    bank = (root/'filesystem/horizon.ci8').read_bytes()
    assert far.pack_horizon(far.unpack_horizon(bank)) == bank


if __name__ == '__main__':
    motion()
    menu()
    characters()
    horizon()
    print('Streaming packets passed literal, shared, guarded, maximum, corrupt and repack checks.')
