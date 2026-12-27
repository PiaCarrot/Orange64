"""Decode timing and equality reports from a cartridge in our N64 test core."""
from statistics import median


def run(rom, labels=('poses',)):
    import n64
    n64.start(rom)
    passes = {}
    counts = {}
    try:
        for _ in range(35000):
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
            assert 1 <= n <= 3*len(labels) and done == count and not error, (n, done, count, error)
            passes[n] = old, packed
            counts[(n-1)//3] = count
            print(f'Pass {(n-1)%3+1}, {count} {labels[(n-1)//3]} including PI DMA: {old:,} -> {packed:,} us')
            if len(passes)==3*len(labels):
                break
    finally:
        n64.finish()
    assert len(passes) == 3*len(labels)
    for j, label in enumerate(labels):
        t0,t1 = map(median, zip(*(passes[3*j+i] for i in (1,2,3))))
        print(f'{label}: median {t0:,} -> {t1:,} us ({(t1/t0-1)*100:+.2f}%), '
              f'{(t1-t0)/counts[j]:+.2f} us per lookup')
