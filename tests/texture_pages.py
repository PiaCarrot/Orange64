"""Compare packed and reference images via the cartridge page reader.

For trainer geometry, prepare tests/coach_stream.py --prepare and make
-f tests/texture_pages.mk TexturePages.z64 before using --run.
For human pages use --outfits or --coaches with --candidate filesystem.
Both regenerate reference packets from the original project art.
"""
from pathlib import Path
from struct import pack, unpack_from
from statistics import median
import argparse
import re
import zlib
import sys
import subprocess

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from formats.monster_compact import _Bank, _pad, _expand
from monster_motion import expand_bank
from texture_pages import BANKS


# Decoded RGBA5551 bytes, including blinks and expression changes. Captured
# from the original v5 banks before changing the on-cartridge page format.
PIXELS = {
    "monsters": (6698, 12572528, 0xc5b13cd4),
    "pbr":      (1500,  3623616, 0x728f0bb9),
    "forms":    (1098,  2533568, 0xb8e3476c),
    "mega":     ( 117,   366592, 0x802e6467),
}


def check(source):
    for name in BANKS:
        data = (source / (name+".bin")).read_bytes()
        bank = _Bank(expand_bank(data))
        pages = size = crc = 0
        for i in bank.entries:
            model = bank.model(i)
            check_pairs(model)
            for _, page in sorted(model.pages.items()):
                pages += 1
                size += len(page.pixels)
                crc = zlib.crc32(page.pixels, crc)
        assert (pages, size, crc) == PIXELS[name], (name, pages, size, hex(crc))
        print(f"{name}: {pages} texture pages, {size:,} bytes, RGBA5551 CRC {crc:08x}", flush=True)


def check_pairs(model):
    for address in model.expression_pages:
        assert model.pages[address].mode & 0xf000 != 0x6000, 'Delta image in animation path'
    # Independently check the physical overlap. The two decoders must see
    # byte-identical streams, each with its own palette and one aligned read.
    last = None
    pairs = 0
    for address, page in sorted(model.pages.items()):
        if page.mode & 0xe000 == 0xe000:
            assert last is not None and last.mode & 0xe000 == 0xc000
            assert not (last.mode ^ page.mode) & 0x1000
            split = unpack_from('>H', last.code)[0]
            n = unpack_from('>H', page.code, len(page.code)-2)[0]
            assert last_address + split == address and not split & 15
            assert last.code[split:] == page.code[:n]
            assert 8 < n <= 2176-512 and len(last.pixels) == len(page.pixels)
            assert len(page.code) <= 2176 and len(last.code) <= 2176
            pairs += 1
        last_address, last = address, page
    return pairs


def compare(source, candidate, *, loads=False):
    for name in BANKS:
        a, b = (_Bank(expand_bank((base / (name+'.bin')).read_bytes()))
                for base in (source, candidate))
        assert a.aliases == b.aliases and a.ids == b.ids and a.entries.keys() == b.entries.keys()
        pages = size = crc = pairs = 0
        for i in a.entries:
            original, test = a.model(i), b.model(i)
            original.verify(test, list(range(a.entries[i][1])))
            assert original.steps == test.steps and original.frames == test.frames
            assert len(original.pages) == len(test.pages)
            pairs += check_pairs(test)
            for (_,old),(_,new) in zip(sorted(original.pages.items()), sorted(test.pages.items())):
                assert old.pixels == new.pixels, (name, i, pages)
                crc = zlib.crc32(new.pixels, crc)
                size += len(new.pixels)
                pages += 1
                if not loads and (old.mode != new.mode or old.code != new.code):
                    yield old, new
            if loads:
                # Follow build_model's exact order and repetitions. Each
                # colour is an independent cold load, including closed eyes.
                assert list(original.rows) == list(test.rows)
                for color in range(a.entries[i][1]):
                    for k, key in enumerate(original.rows, 1):
                        old = original.pages[original.rows[key][color]]
                        new = test.pages[test.rows[key][color]]
                        assert old.pixels == new.pixels
                        yield old, new, k == len(original.rows)
        assert (pages, size, crc) == PIXELS[name], (name, pages, size, hex(crc))
        print(f'{name}: {pages} byte-identical images, {pairs} shared streams, CRC {crc:08x}', flush=True)


def fixtures(source, candidate, output, loads=False):
    output.parent.mkdir(exist_ok=True, parents=True)
    count, before, after = 0, 0, 0
    with output.open('wb') as file:
        file.write(bytes(16))
        for old, new, *final in compare(source, candidate, loads=loads):
            data, packed = _pad(old.code), _pad(new.code)
            size = len(old.pixels) | (0x80000000 if loads and final[0] else 0)
            file.write(pack('>IHHII', size, old.mode, new.mode, len(data), len(packed)))
            file.write(data)
            file.write(packed)
            count += 1
            before += len(data)
            after += len(packed)
    if not count:
        raise ValueError('No page changes to benchmark')
    with output.open('r+b') as file:
        file.write(pack('>4I', count, before, after, 2 if loads else 0))
    print(f'Compared all rigs. {count} {"cold reads" if loads else "changed pages"}, '
          f'total read traffic {before:,} -> {after:,} bytes')


def outfits(candidate, output=None):
    from outfit_pages import packets
    raw = (ROOT/'art/outfits.bin').read_bytes()
    data = (candidate/'outfits.bin').read_bytes()
    if data == raw and not output:
        print('Outfits match the original uncompressed rack')
        return
    packet_fixtures('Outfits', list(packets(raw, data)), output)


def coaches(candidate, output=None):
    """Time the previous greedy LZ4 encoder against the cartridge packets."""
    from formats.monster_codec import lz4
    data = (candidate/'coaches.bin').read_bytes()
    listing = (ROOT/'src/coaches.inc').read_text()
    assert f'COACH_BANK_BYTES={len(data)},' in listing
    names = dict(re.findall(r'    \{(\d+),\d+,\d+,\d+\}, // (\w+)', listing))
    rows = re.findall(r'    \{(\d+),\d+,\d+,\d+,\d+\}, //', listing)
    seen, items = set(), []
    for i, descriptors in re.findall(r'    \[(\d+)\]=\{([\d,]+)\},', listing):
        start = rows[int(i)-1]
        if start in seen:
            continue
        seen.add(start)
        pages = (ROOT/'art/trainers'/(names[start]+'.model')).read_bytes()[-16384:]
        for k, desc in enumerate(map(int, descriptors.split(','))):
            raw = pages[k*4096:(k+1)*4096]
            old = lz4(raw)
            pos, n = (desc >> 12)*16, (desc & 4095)+1
            new = data[pos:pos+n]
            assert (new if n == 4096 else _expand(new, 4096)) == raw
            items.append((old if len(old) < 4096 else raw, new))
    assert len(items) == 4*len(seen)
    packet_fixtures('Trainers', items, output)


def packet_fixtures(label, items, output):
    assert items
    before = sum(len(_pad(old)) for old, _ in items)
    after = sum(len(_pad(new)) for _, new in items)
    print(f'{label}: {len(items)} byte-identical pages, total read traffic {before:,} -> {after:,} bytes')
    if output:
        output.parent.mkdir(exist_ok=True, parents=True)
        with output.open('wb') as file:
            file.write(pack('>4I', len(items), before, after, 1))
            for old, new in items:
                a, b = (len(x) if len(x) < 4096 else 0 for x in (old, new))
                file.write(pack('>IHHII', 4096, a, b, len(_pad(old)), len(_pad(new))))
                file.write(_pad(old))
                file.write(_pad(new))


def run():
    import n64
    n64.start('TexturePages.z64')
    passes = {}
    try:
        for _ in range(5000):
            frame = n64.advance(set())
            if not frame:
                continue
            raw, _, _, pitch = frame
            def word(j):
                return sum((raw[(12+10*j)*pitch + 8*(27+i*8)+2] > 127) << i for i in range(32))
            if word(0) != 0xb521:
                continue
            n, done, old, packed, count, error = [word(i) for i in range(1,7)]
            if n in passes:
                continue
            assert 1 <= n <= 3 and done == count and not error, (n, done, count, error)
            passes[n] = old, packed
            print(f'Pass {n}, {count} packets including PI DMA: {old:,} -> {packed:,} us')
            loads, worst, peak = (word(i) for i in (7,8,9))
            if loads:
                assert 0 < loads <= count and worst <= peak
                print(f'  {loads:,} cold loads, mean {old/loads:.1f} -> {packed/loads:.1f} us, '
                      f'slowest {peak:,} us, largest increase {worst:,} us')
            if len(passes)==3:
                break
    finally:
        n64.finish()
    assert len(passes) == 3
    t0,t1 = map(median, zip(*passes.values()))
    print(f'Median {t0:,} -> {t1:,} us ({(t1/t0-1)*100:+.2f}%)')


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--source', type=Path, default=ROOT/'filesystem')
    cli.add_argument('--candidate', type=Path, default=ROOT/'build/packed-models')
    cli.add_argument('--check', action='store_true', help='Validate all shipped texture and expression pixels')
    cli.add_argument('--compare', action='store_true', help='Compare all source and candidate pixels without a ROM build')
    human = cli.add_mutually_exclusive_group()
    human.add_argument('--loads', action='store_true', help='Benchmark full cold loads in material order')
    human.add_argument('--outfits', action='store_true', help='Compare boutique pages with the original art/outfits.bin')
    human.add_argument('--coaches', action='store_true', help='Compare trainer pages with art/trainers')
    cli.add_argument('--run', action='store_true', help='Reuse the compiled test ROM')
    cli.add_argument('--prepare', action='store_true', help='Write the comparison corpus only')
    opts = cli.parse_args()
    packet_test = outfits if opts.outfits else coaches if opts.coaches else None
    if packet_test and (opts.check or opts.compare):
        packet_test(opts.source if opts.check else opts.candidate)
        sys.exit(0)
    if opts.check:
        check(opts.source)
        sys.exit(0)
    if opts.compare:
        changed = traffic = biggest = 0
        for old, new in compare(opts.source, opts.candidate):
            delta = len(_pad(new.code)) - len(_pad(old.code))
            traffic += delta
            biggest = max(biggest, delta)
            changed += 1
        print(f'{changed} changed packets, aligned PI byte delta {traffic:+,}, maximum extra {biggest:,}')
        sys.exit(0)
    if not opts.run:
        fixture = ROOT/'build/page-fixture/pages.bin'
        if packet_test:
            packet_test(opts.candidate, fixture)
        else:
            fixtures(opts.source, opts.candidate, fixture, opts.loads)
        if not opts.prepare:
            subprocess.run(['make','-f','tests/texture_pages.mk','TexturePages.z64'], check=True)
    if not opts.prepare:
        run()
