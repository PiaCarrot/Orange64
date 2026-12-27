"""Pack 64 x 32 RGBA5551 source pages for the RDP, without quantization.

The page directory stores offsets in sixteen-byte units. Every color,
including transparent RGB, must survive the build's inverse lookup.
"""
from pathlib import Path
from struct import Struct, pack, unpack
from world import navel_fir

ROOT = Path(__file__).resolve().parents[1]
GROUPS = (("island", 16), ("border", 5), ("ivy", 4), ("hangar", 4), ("hero", 9), ("bamboo", 2))
PAGE = 64 * 32
ENTRY = Struct(">HHHBB")
COUNT = sum(n for _, n in GROUPS) + 6


def fruit_crown(raw, groups):
    """Pinkan variant. Preserve the color key and the edge of each crown."""
    ink = list(unpack(">2048H", raw))

    def paint(u, v, rgb):
        if 0 <= u < 64 and 0 <= v < 32 and ink[v*64+u] & 1:
            ink[v*64+u] = ((rgb >> 8) & 0xf800) | ((rgb >> 5) & 0x7c0) | ((rgb >> 2) & 62) | 1

    colors = {'g': 0x94df37, 'l': 0xd3f267, 's': 0x375d38,
              'h': 0xffecd9, 'p': 0xff99cc, 'r': 0xff428f,
              'b': 0xc01866, 'a': 0xff69ad}
    # Half a crown is just 46 texels wide. A single glint and a dark
    # underside survive filtering much better than an outline this small.
    shapes = (
        ("..lg.", ".ps..", "hrb..", "arb..", ".s..."),
        ("...gll", ".gs...", ".ppr..", "hparb.", "parrb.", ".rbb..", "..ss.."),
        ("...gll..", ".ls..gl.", ".phr.ps.", "paabrhrb", "arrsarrb",
         ".bb..bb.", "...ss..."),
        (".glg....", "..s..lg.", ".pra.s..", ".arb.hpr", "..ps.arr",
         ".harb.bs", ".prrb...", "..bb...."),
    )
    for x, y, shape in groups:
        for j, row in enumerate(shapes[shape]):
            for i, mark in enumerate(row):
                if mark in colors:
                    paint(x+i, y+j, colors[mark])
    return pack(">2048H", *ink)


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
    # Reuse the existing bark, broadleaf and silhouette UVs. Keeping berry
    # clusters on the far page avoids a flash of green at the LOD change.
    pages.append(fruit_crown(pages[18], [
        (6, 7, 2), (19, 2, 0), (34, 6, 1), (16, 13, 1), (25, 16, 3),
        (3, 20, 0), (35, 21, 2), (10, 23, 2), (22, 25, 0)]))
    pages.append(fruit_crown(pages[19], [
        (8, 7, 0), (18, 9, 0), (40, 8, 0), (48, 2, 0),
        (45, 12, 0), (52, 9, 1), (54, 4, 0)]))
    pages.append(fruit_crown(pages[28], [
        (8, 6, 1), (19, 10, 2), (41, 23, 0), (51, 17, 3)]))
    pages.append(fruit_crown(pages[18], [
        (22, 5, 0), (34, 12, 2), (5, 18, 1), (19, 22, 0)]))
    pages.extend((navel_fir.fir(),navel_fir.frost()))
    assert len(pages)==COUNT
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
