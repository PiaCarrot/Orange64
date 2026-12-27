"""Boundary tests for the reversible score archive used by DragonFS."""
from pathlib import Path
from struct import pack_into
import random
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from score_pages import PAGE, cartridge_scores, decode, encode


def rejected(blob, count):
    try:
        decode(blob, count)
    except ValueError:
        return
    raise AssertionError('Accepted malformed archive')


def test():
    rng = random.Random(64)
    raw = bytes(rng.randrange(256) for _ in range(PAGE + 15))
    scores = [raw[:1], raw[:11], raw[:PAGE], raw, raw + raw, b'abcdef' * 805]
    bank = encode(scores)
    count = len(scores)
    assert decode(bank, count) == scores
    assert bank == encode(scores)
    assert len(bank) < sum(map(len, scores))
    names = list(map(str, range(count)))
    files = {key+'.mid': data for key, data in zip(names, scores)}
    assert cartridge_scores({'scores.bin': bank}, names) == files
    assert cartridge_scores(files, names) == files
    try:
        cartridge_scores({**files, 'scores.bin': bank}, names)
    except ValueError:
        pass
    else:
        raise AssertionError('Two copies of the same score')
    rejected(bank[:-1], count)
    rejected(bank[:-16], count)
    rejected(bank + bytes(16), count)
    rejected(bank, count - 1)
    rejected(bank, count + 1)
    # Header fields, descriptor, unused row padding and first literal tail.
    for offset in (0, 4, 8, 12, count*16, count*16+4, count*16+8, count*16+17):
        bad = bytearray(bank)
        pack_into('>I', bad, offset, 0xffffffff)
        rejected(bad, count)
    print('Verified literal, compressed, odd and malformed score pages')


if __name__ == '__main__':
    test()
