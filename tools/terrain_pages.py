"""Intern exact 4 by 4 height/brightness/shore blocks for the N64.

The artist-facing ground.ci8 is left untouched. Indirection is by block
offset rather than by individual pixel, with no quantization or DMA on a
floor query. The colour palette and tile directory remain at byte zero.
"""
from pathlib import Path
from struct import pack, unpack_from

COLS, ROWS = 29, 27
WIDTH, HEIGHT = COLS * 4 + 1, ROWS * 4 + 1
START = (512 + COLS * ROWS * 2 + 15) & ~15
ACROSS, DOWN = (WIDTH + 3) // 4, (HEIGHT + 3) // 4
WORDS = (ACROSS * DOWN + 1) & ~1


def ground_pages(raw):
    assert len(raw) == (START + WIDTH * HEIGHT * 4 + 15) & ~15
    tiles = {}
    table = bytearray(WORDS * 2)
    for z in range(DOWN):
        for x in range(ACROSS):
            block = bytearray(64)
            for v in range(4):
                for u in range(4):
                    sx, sz = x * 4 + u, z * 4 + v
                    if sx >= WIDTH or sz >= HEIGHT:
                        continue
                    i, j = START + 4 * (sz * WIDTH + sx), (v * 4 + u) * 4
                    block[j:j+4] = raw[i:i+4]
            offset = tiles.setdefault(bytes(block), 16 * len(tiles))
            pos = 2 * (z * ACROSS + x)
            table[pos:pos+2] = pack(">H", offset)
    packed = raw[:START] + table + b"".join(tiles.keys())
    # Verify every sample independently, including padded edge pages.
    for z in range(HEIGHT):
        for x in range(WIDTH):
            off = START + 2 * ((z >> 2) * ACROSS + (x >> 2))
            first, = unpack_from(">H", packed, off)
            index = first + 4 * (z & 3) + (x & 3)
            pos = START + WORDS * 2 + index * 4
            old = START + (z * WIDTH + x) * 4
            assert packed[pos:pos+4] == raw[old:old+4], (x, z)
    return packed


if __name__ == "__main__":
    root = Path(__file__).resolve().parents[1]
    raw = (root / "art/ground.ci8").read_bytes()
    out = root / "build/terrain.bin"
    packed = ground_pages(raw)
    out.parent.mkdir(exist_ok=True)
    out.write_bytes(packed)
    print(f"Terrain {WIDTH*HEIGHT} samples, {len(raw)} to {len(packed)} bytes")
