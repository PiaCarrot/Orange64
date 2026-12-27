"""Lossless scanline packets for individual RGBA5551 material pages.

Pixels are 16-bit integers, including alpha. Signed steps describe the
most frequent color changes from the left, above, or a pair from the
same left neighbor. The vocabulary is part of the file format. Do not
regenerate it when adding models.
"""
from pathlib import Path
from struct import pack, unpack


MODE = 0x6000
STEPS = tuple(int(v) for v in (Path(__file__).resolve().parents[2] /
              'src/texture_steps.inc').read_text(encoding='ascii').split(',') if v.strip())
assert len(STEPS) == 256
LEFT = {x & 65535: i for i, x in enumerate(STEPS[:96])}
ABOVE = {x & 65535: i for i, x in enumerate(STEPS[96:128], 96)}
PAIRS = {(STEPS[i] & 65535, STEPS[i+1] & 65535): i//2+64 for i in range(128, 256, 2)}


def decode(data, size):
    if not 64 <= size <= 4096 or size % 16 or not 1 < len(data) <= 2176:
        raise ValueError('invalid delta page size')
    width = data[0]
    if not 1 <= width <= 64 or size % (2*width):
        raise ValueError('invalid delta page width')
    cur = 1
    pixels = []
    while cur < len(data):
        op = data[cur]
        cur += 1
        if op < 96:
            prev = pixels[-1] if pixels else 0
            pixels.append((prev + STEPS[op]) & 65535)
        elif op < 128:
            if len(pixels) < width:
                raise ValueError('missing previous row')
            pixels.append((pixels[-width] + STEPS[op]) & 65535)
        elif op < 192:
            prev = pixels[-1] if pixels else 0
            k = 2*op-128
            pixels.extend(((prev+STEPS[k]) & 65535, (prev+STEPS[k+1]) & 65535))
        elif op < 208:
            n = op-191
            if cur+2*n > len(data):
                raise ValueError('truncated literal')
            pixels.extend(unpack(f'>{n}H', data[cur:cur+2*n]))
            cur += 2*n
        else:
            if op < 240 or op == 255:
                end = cur + (2 if op in (239, 255) else 1)
                if end > len(data):
                    raise ValueError('truncated match')
                if op == 255:
                    key = data[cur]*256 + data[cur+1]
                    n, distance = 2+(key>>11), 1+(key & 2047)
                else:
                    distance = data[cur]+1
                    n = 33+data[cur+1] if op == 239 else op-206
                cur = end
            elif op < 248:
                n, distance = op-238, 1
            else:
                n, distance = op-246, width
            if distance > len(pixels):
                raise ValueError('missing match source')
            for _ in range(n):
                pixels.append(pixels[-distance])
        if len(pixels)*2 > size:
            raise ValueError('delta page overflow')
    if len(pixels)*2 != size:
        raise ValueError('incomplete delta page')
    return pack(f'>{len(pixels)}H', *pixels)


def encode(raw, width):
    """Choose a low-cost parse with a bounded search for repeated pairs."""
    n = len(raw)//2
    if not 64 <= len(raw) <= 4096 or len(raw) % 16 or not 1 <= width <= 64 or n % width:
        raise ValueError('invalid texture dimensions')
    x = unpack(f'>{n}H', raw)
    # One reverse link per matching start. The maximum distance equals
    # the largest legal page. No matches cross DMA boundaries.
    head = {}
    links = [-1]*n
    for i in range(n-1):
        key = (x[i], x[i+1])
        links[i] = head.get(key, -1)
        head[key] = i
    cost = [0]*(n+1)
    path = [None]*n
    for i in range(n-1, -1, -1):
        prev = x[i-1] if i else 0
        step = (x[i]-prev) & 65535
        symbol = LEFT.get(step)
        if symbol is None and i >= width:
            symbol = ABOVE.get((x[i]-x[i-width]) & 65535)
        if symbol is not None:
            best, length, op = 1+cost[i+1], 1, symbol
        else:
            best, length = 3+cost[i+1], 1
            for k in range(2, min(16, n-i)+1):
                price = 1+2*k+cost[i+k]
                if price < best:
                    best, length = price, k
            op = 191+length
        if i+1 < n:
            pair = PAIRS.get((step, (x[i+1]-prev) & 65535))
            if pair is not None and 1+cost[i+2] <= best:
                best, length, op = 1+cost[i+2], 2, pair
        # The previous line may be cheaper than a nearer match.
        distance = 0
        if i >= width:
            for k in range(1, min(n-i, 8)+1):
                if x[i+k-1] != x[i+k-1-width]:
                    break
                if k >= 2 and 1+cost[i+k] <= best:
                    best, length, op = 1+cost[i+k], k, 246+k
        p, covered, probes = links[i], 1, 0
        while p >= 0 and probes < 48:
            d = i-p
            cap = min(n-i, 288 if d <= 256 else 33)
            if covered >= cap:
                break
            if x[p+covered] == x[i+covered]:
                run = 2
                while run < cap and x[p+run] == x[i+run]:
                    run += 1
                for k in range(covered+1, run+1):
                    if d == 1 and k <= 9:
                        code, size = 238+k, 1
                    elif d > 256:
                        code, size = 255, 3
                    elif k <= 32:
                        code, size = 206+k, 2
                    else:
                        code, size = 239, 3
                    if size+cost[i+k] <= best:
                        best, length, op, distance = size+cost[i+k], k, code, d
                covered = max(covered, run)
            p, probes = links[p], probes+1
        cost[i], path[i] = best, (length, op, distance)
    out = bytearray([width])
    i = 0
    while i < n:
        length, op, distance = path[i]
        out.append(op)
        if 192 <= op < 208:
            out.extend(raw[2*i:2*(i+length)])
        elif 208 <= op < 240:
            out.append(distance-1)
            if op == 239:
                out.append(length-33)
        elif op == 255:
            out.extend(pack('>H', ((length-2)<<11) | (distance-1)))
        i += length
    assert len(out) == cost[0]+1
    return bytes(out)
