"""Pack the supplied IslandWalker title tiles as one transparent CI4 mark."""
from pathlib import Path
from struct import pack

ROOT = Path(__file__).resolve().parents[1]
# Original bank 1 palettes, with zero for the parts showing the island.
COLORS = (
    (0, 0x849c39, 0x5a8c94, 0x4a7310),
    (0, 0, 0, 0),
    (0, 0xd69c00, 0xffd608, 0x0810ce),
    (0xffffff, 0xffad08, 0xad5a10, 0),
    (0, 0xffd608, 0xad5a10, 0x0810ce),
)
# Port name in the original six-pixel ribbon. Keep the leaves on each side.
RIBBON = (
    (14,4,4,4,4,14), (15,24,28,7,3,30), (24,24,24,24,24,31),
    (14,27,27,31,27,27), (17,25,29,23,19,17), (30,27,27,27,27,30),
    (17,17,21,21,31,10), (14,27,27,31,27,27), (24,24,24,24,24,31),
    (27,27,30,30,27,27), (31,24,30,24,24,31), (30,27,30,28,30,27),
    (0,0,0,0,0,0), (14,24,30,27,27,14), (6,14,22,31,6,6),
)


def rgba16(c):
    if c == 0:
        return 0
    return ((c >> 8) & 0xf800) | ((c >> 5) & 0x7c0) | ((c >> 2) & 0x3e) | 1


def pixels(root):
    folder = root/"reference"/"title"
    glyphs = (folder/"logo.2bpp").read_bytes()
    tiles = (folder/"orangetitle.tilemap").read_bytes()[240:400]
    flags = (folder/"orangetitle.attrmap").read_bytes()[240:400]
    result = [0]*(160*64)
    for i, attr in enumerate(flags):
        if not attr & 8:
            continue
        for y in range(8):
            row = 16*tiles[i] + 2*(7-y if attr & 64 else y)
            for x in range(8):
                bit = x if attr & 32 else 7-x
                p = ((glyphs[row] >> bit) & 1) + 2*((glyphs[row+1] >> bit) & 1)
                u = (i%20)*8+x
                if i >= 140 and 38 <= u < 123:
                    index, col = divmod(u - (112 if u >= 112 else 38), 6)
                    if u >= 112:
                        index += 13
                    ink = 0 < y < 7 and col < 5 and RIBBON[index][y-1] & (16 >> col)
                    p = (1 if y == 6 else 0) if ink else 2
                result[(8*(i//20)+y)*160+u] = rgba16(COLORS[attr & 7][p])
    return result


def build(root):
    image = pixels(root)
    palette = sorted(set(image))
    if len(palette) > 16 or palette[0] != 0:
        raise ValueError("CI4 needs transparent index zero and up to 15 opaque inks")
    codes = [palette.index(c) for c in image]
    data = bytes((a << 4) | b for a,b in zip(codes[::2],codes[1::2]))
    if [palette[n] for byte in data for n in (byte >> 4, byte & 15)] != image:
        raise ValueError("Title palette round trip failed")
    return pack(">16H", *(palette+[0]*(16-len(palette)))) + data


if __name__ == "__main__":
    target = ROOT/"build"/"title.ci4"
    target.parent.mkdir(exist_ok=True)
    target.write_bytes(build(ROOT))
