"""Pack the supplied lettering and Orange 64 render for the N64 RDP."""
from collections import Counter
from math import ceil
from pathlib import Path
from struct import pack, unpack_from
from xml.etree.ElementTree import parse
from zlib import decompress

ROOT = Path(__file__).resolve().parents[1]
WIDTH, HEIGHT = 288, 135
RIM = (9, 21, 57)


def mix(a, b, t):
    if t <= 0:
        return a
    if t >= 1:
        return b
    return tuple(i+(j-i)*t for i, j in zip(a, b))


def segments(path):
    """Read the absolute M/L/Q/C/Z commands used in the traced lettering."""
    values = iter(path.split())

    def point():
        return complex(float(next(values)), float(next(values)))

    start = here = 0j
    for op in values:
        if op == "M":
            here = start = point()
        elif op in ("L", "Z"):
            end = point() if op == "L" else start
            yield here, end
            here = end
        elif op in ("Q", "C"):
            a, b = point(), point()
            end = b if op == "Q" else point()
            origin = here
            for step in range(1, 17):
                t = step/16
                u = 1-t
                if op == "Q":
                    pos = u*u*origin + 2*u*t*a + t*t*b
                else:
                    pos = u**3*origin + 3*u*u*t*a + 3*u*t*t*b + t**3*end
                yield here, pos
                here = pos
        else:
            raise ValueError(f"Unsupported title curve {op}")


def coverage(svg, path):
    """Integrate each scanline horizontally with 16 subpixel rows per pixel."""
    x, y, w, h = map(float, svg.get("viewBox").split())
    rows = int(svg.get("height"))
    if int(svg.get("width")) != WIDTH or not 0 < rows <= HEIGHT or min(w, h) <= 0:
        raise ValueError("Unexpected title dimensions")
    edges = [[] for _ in range(rows*16)]
    for a, b in segments(path):
        if a.imag > b.imag:
            a, b = b, a
        top, bottom = (a.imag-y)*len(edges)/h, (b.imag-y)*len(edges)/h
        if top < 0 or bottom > len(edges):
            raise ValueError("Title curve exceeds the view box")
        for i in range(ceil(top-.5), ceil(bottom-.5)):
            x0 = a.real+(b.real-a.real)*(i+.5-top)/(bottom-top)
            edges[i].append((x0-x)*WIDTH/w)
    result = [0.]*(rows*WIDTH)
    for j, xx in enumerate(edges):
        if len(xx) % 2:
            raise ValueError("Open title contour")
        xx.sort()
        for left, right in zip(xx[::2], xx[1::2]):
            if left < 0 or right > WIDTH:
                raise ValueError("Title curve exceeds the view box")
            for i in range(int(left), ceil(right)):
                result[(j//16)*WIDTH+i] += (min(right, i+1)-max(left, i))/16
    return result


def wordmark(folder):
    """Rasterize the three ink layers of the supplied Stadium lettering."""
    svg = parse(folder / "stadium.svg").getroot()
    rgb = [RIM]*(WIDTH*HEIGHT)
    alpha = [0.]*len(rgb)
    # Only the underside defines the silhouette. Repeatedly blending the
    # same opening on the next layer would make the counters shrink.
    for k, path in enumerate(svg):
        ink = bytes.fromhex(path.get("fill")[1:])
        for i, a in enumerate(coverage(svg, path.get("d"))):
            if a > 0:
                rgb[i] = mix(rgb[i], ink, a)
                if k == 0:
                    alpha[i] = a
    return rgb, alpha


def subtitle(folder, rgb, alpha):
    # Our Orange 64 render is baked at display size, as a single unfiltered
    # RGBA8 PNG. Decode this small resource without any imaging packages.
    data = (folder / "orange64.png").read_bytes()
    w, h = unpack_from(">II", data, 16)
    if (data[24:29] != bytes((8, 6, 0, 0, 0)) or data[37:41] != b'IDAT'
            or w > WIDTH or h > HEIGHT):
        raise ValueError("Expected a native-size RGBA8 Orange 64 mark")
    compressed, = unpack_from(">I", data, 33)
    rows = decompress(data[41:41+compressed])
    stride = 4*w+1
    if len(rows) != stride*h or any(rows[::stride]):
        raise ValueError("Expected unfiltered rows in the Orange 64 mark")
    for y in range(h):
        for x in range(w):
            j = y*stride+1+x*4
            a = rows[j+3]/255
            if a == 0:
                continue
            i = (HEIGHT-h+y)*WIDTH + (WIDTH-w)//2 + x
            rgb[i] = mix(rgb[i], rows[j:j+3], a)
            alpha[i] += (1-alpha[i])*a


def indexed(pixels):
    """Median cut in the RDP's 5-bit color space. Reserve zero for clear."""
    counts = Counter(pixels)
    del counts[None]

    def box(colors):
        spans = [max(v)-min(v) for v in zip(*colors)]
        axis = spans.index(max(spans))
        weight = sum(counts[c] for c in colors)
        return (spans[axis]**2*weight, axis, weight, colors)

    if not counts:
        raise ValueError("Empty title mark")
    boxes = [box(list(counts))]
    while len(boxes) < min(255, len(counts)):
        largest = max(boxes, key=lambda item: item[0])
        boxes.remove(largest)
        _, axis, weight, colors = largest
        colors.sort(key=lambda c: c[axis])
        for j, c in enumerate(colors[:-1], 1):
            weight -= 2*counts[c]
            if weight <= 0:
                break
        boxes.extend((box(colors[:j]), box(colors[j:])))
    pal = [0]
    codes = {None: 0}
    for _, _, weight, colors in boxes:
        r, g, b = ((sum(c[i]*counts[c] for c in colors)+weight//2)//weight for i in range(3))
        for c in colors:
            codes[c] = len(pal)
        pal.append((r << 11) | (g << 6) | (b << 1) | 1)
    return pack(">256H", *(pal+[0]*(256-len(pal)))) + bytes(codes[c] for c in pixels)


def build(root):
    folder = root / "art" / "title"
    rgb, alpha = wordmark(folder)
    subtitle(folder, rgb, alpha)
    # A separate four-bit silhouette blends the dark rim against live sky.
    # The two marks can then use all 255 opaque indices.
    coverage = [round(15*a) for a in alpha]
    mask = bytes((a << 4) | b for a, b in zip(coverage[::2], coverage[1::2]))
    pixels = [tuple(round(k*31/255) for k in c) if a == 15 else None
              for c, a in zip(rgb, coverage)]
    return indexed(pixels) + mask


if __name__ == "__main__":
    import argparse
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--packed', type=Path, help='Write a single LZ4 block for DragonFS')
    args = cli.parse_args()
    target = args.packed or ROOT / "build" / "title.ci8"
    data = build(ROOT)
    if args.packed:
        from formats.monster_compact import _lz4
        data = _lz4(data)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(data)
