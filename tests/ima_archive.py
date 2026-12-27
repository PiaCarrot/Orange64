"""Exercise lossless IMA packets independently of the current game roster."""
import random
from pathlib import Path
from struct import pack, unpack_from
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import ima_packets as ima


def reject(fn, *args):
    try:
        fn(*args)
    except ValueError:
        return
    raise AssertionError('Accepted an invalid IMA packet')


def pad(b):
    return b.ljust((len(b)+15) & ~15, b'\0')


def run():
    assert (Path('build/ima_lookup.inc').read_bytes() == ima.lookup())
    before = Path('filesystem/cries.iwc').read_bytes()
    bank = Path('build/cries.iwc').read_bytes()
    assert ima.convert(bank, True) == before
    count = unpack_from('>H', before, 4)[0]
    for i in range(1, count + 1):
        old, frames, _, tag = unpack_from('>IIHH', before, 16*i + 4)
        at, size, _, flags = unpack_from('>IIHH', bank, 16*i + 4)
        assert frames == size
        if tag:
            assert tag == flags
            span = 16*(tag & 4095)
            assert bank[at:at+span] == before[old:old+span]
        else:
            payload, expected = ima.pack_call(before[old:old+256*((frames+504)//505)])
            assert flags == expected and payload == bank[at:at+len(payload)]
    reject(ima.pack_call, b'')
    reject(ima.pack_call, bytes(255))
    reject(ima.convert, bank[:-16], True)
    reject(ima.convert, bank[:-1], True)

    rng = random.Random(2092)
    random_block = b'\x80\xff\x58\0' + bytes(rng.randrange(256) for _ in range(252))
    quiet = bytes(256)
    literal = ima.packet(random_block)
    compressed = ima.packet(quiet)
    assert len(literal) == 256 and not literal[3]
    assert len(compressed) < 256 and compressed[3]
    stream = pad(compressed + literal + compressed)
    assert ima.restore(stream, 3) == quiet + random_block + quiet
    for bad in (b'', stream[:4], stream[:-16], stream + bytes(16),
                b'\0\0\x59\0' + stream[4:], b'\0\0\0\xff' + stream[4:],
                stream[:4] + b'\0\x02' + stream[6:], stream[:-1] + b'\xff'):
        reject(ima.restore, bad, 3)

    # An all-literal call must keep the original tag and packet alignment.
    raw = pack('>4sHHIIHHIIHH', b'IWC4', 1, 22050, 544, 1, 1, 90, 32, 900, 1, 0) + random_block*2
    packed = ima.convert(raw, False)
    assert packed[4:] == raw[4:] and ima.convert(packed, True) == raw
    print(f'{count} cry streams restored exactly, DED bytes, literals and malformed packets checked')


if __name__ == '__main__':
    run()
