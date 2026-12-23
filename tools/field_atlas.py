"""Pack 64 x 32 RGBA5551 source pages for the RDP, without quantization.

The page directory stores offsets in sixteen-byte units. Every color,
including transparent RGB, must survive the build's inverse lookup.
"""
from pathlib import Path
from struct import Struct, pack, unpack

ROOT = Path(__file__).resolve().parents[1]
GROUPS = (("island", 16), ("border", 5), ("ivy", 4), ("hangar", 4), ("hero", 9), ("bamboo", 2))
PAGE = 64 * 32
ENTRY = Struct(">HHHBB")
COUNT = sum(n for _, n in GROUPS)


def encode_page(raw):
    words = unpack(f">{PAGE}H", raw)
    table = dict.fromkeys(words)
    if len(table) > 256:
        return 16, b"", raw
    index = {color: i for i, color in enumerate(table)}
    palette = pack(f">{len(table)}H", *table)
    palette += bytes(-len(palette) % 16)
    indices = bytes(index[color] for color in words)
    if len(table) > 16:
        return 8, palette, indices
    pairs = bytes((a << 4) | b for a, b in zip(indices[::2], indices[1::2]))
    return 4, palette, pairs


def decode_page(blob, page):
    image, lut, count, bits, _ = ENTRY.unpack_from(blob, page * ENTRY.size)
    length = bits * PAGE // 8
    data = blob[16 * image:16 * image + length]
    assert len(data) == length
    if bits == 16:
        assert not count
        return bytes(data)
    assert bits in (4, 8) and 0 < count <= 1 << bits
    assert count % 8 == 0 and lut * 16 + count * 2 == image * 16
    palette = unpack(f">{count}H", blob[lut * 16:image * 16])
    if bits == 4:
        data = [i for b in data for i in (b >> 4, b & 15)]
    return pack(f">{PAGE}H", *(palette[i] for i in data))


def pack_atlas(art=ROOT / "art"):
    pages = []
    for name, count in GROUPS:
        raw = (art / (name + ".rgba16")).read_bytes()
        assert len(raw) == count * PAGE * 2, name
        pages.extend(raw[i:i + PAGE * 2] for i in range(0, len(raw), PAGE * 2))
    out = bytearray((COUNT * ENTRY.size + 15) & ~15)
    for page, raw in enumerate(pages):
        bits, lut, pixels = encode_page(raw)
        offset = len(out)
        assert offset % 16 == 0
        out.extend(lut)
        ENTRY.pack_into(out, page * ENTRY.size, len(out) // 16, offset // 16,
                        len(lut) // 2, bits, 0)
        out.extend(pixels)
    for i, raw in enumerate(pages):
        assert decode_page(out, i) == raw, i
    return bytes(out)


if __name__ == "__main__":
    path = ROOT / "build" / "field-atlas.bin"
    path.parent.mkdir(exist_ok=True)
    atlas = pack_atlas()
    path.write_bytes(atlas)
    bits = [ENTRY.unpack_from(atlas, n * ENTRY.size)[3] for n in range(COUNT)]
    print(f"Verified {len(bits)} pages, {bits.count(4)} CI4, {bits.count(8)} CI8, "
          f"{bits.count(16)} RGBA16. {len(atlas)} bytes, saved {COUNT * PAGE * 2 - len(atlas)}")
