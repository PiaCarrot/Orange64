"""Pack neighboring CI8 colors into a fixed 4,352-byte IWG2 book."""
from collections import Counter
from fractions import Fraction
from struct import pack

DEPTH = 10
TABLE = 4 << DEPTH

# Each code predicts two colors. Either prediction can be replaced
# by a literal rank in the side stream. A span of sea has its own code.
ESC = 128
LITERAL = (ESC, ESC)
SEA = (129, 0)
# Copy pairs at the same horizontal offset in the preceding scanline.
# Lengths 1..7 have their own prefixes. A zero column reads a length byte.
ABOVE = (130, 0)
INLINE = 7


def transitions(triples):
    """Rank left-to-right transitions between actual CI8 colors."""
    freq = [Counter() for _ in range(256)]
    colors = {0}
    for (prev, a, b), n in triples.items():
        colors.update((a, b))
        freq[prev][a] += n
        freq[a][b] += n

    # Reserve rank zero for water. The first 128 ranks have a row of
    # sixteen predictions each. Rare colors use the literal stream and
    # share the row of a common color with a similar neighborhood.
    counts = [max(1, sum(row.values())) for row in freq]
    order = [0]+sorted(colors-{0}, key=lambda x: (-counts[x], x))
    inks = bytearray(order[:128]).ljust(256, b'\0')
    rank = {x: i for i, x in enumerate(order[:128])}
    for x in order[128:]:
        def overlap(i):
            y = inks[i]
            shared = sum(min(n*counts[y], freq[y][k]*counts[x]) for k, n in freq[x].items())
            return Fraction(shared, counts[y])
        i = max((i for i in range(128) if not inks[128+i]), key=overlap)
        inks[128+i] = x
        rank[x] = 128+i
        freq[inks[i]].update(freq[x])

    # Ties use the lower palette index, independent of hash seed.
    rows, choices = bytearray(), []
    for x in inks[:128]:
        direct = [k for k in freq[x] if rank[k] < 128]
        order = sorted(direct, key=lambda k: (-freq[x][k], k))[:16]
        rows += bytes(rank[c] for c in order).ljust(16, b'\0')
        choices.append({c: i for i, c in enumerate(order)})
    return inks, rank, rows, choices


def lengths(counts):
    """Binary package-merge gives a Huffman table limited to ten bits."""
    keys = sorted(counts, key=lambda key: (counts[key], key))
    if len(keys) == 1:
        return {keys[0]: 1}
    leaves = [(counts[k], i) for i, k in enumerate(keys)]
    level, nodes = leaves, []
    limit = 2*len(keys)-2
    for _ in range(DEPTH-1):
        merged = leaves.copy()
        for i in range(1, len(level), 2):
            a, b = level[i-1], level[i]
            merged.append((a[0]+b[0], len(keys)+len(nodes)))
            nodes.append((a[1], b[1]))
        level = sorted(merged)[:limit]
    stack = [i for _, i in level]
    bits = Counter()
    while stack:
        i = stack.pop()
        if i < len(keys):
            bits[keys[i]] += 1
        else:
            stack.extend(nodes[i-len(keys)])
    assert len(bits) == len(keys) and sum(1 << (DEPTH-n) for n in bits.values()) == 1 << DEPTH
    return bits


def fit(freq, runs):
    """Allocate short codes to common pairs and their one-literal escapes."""
    choices = {(a, b): ((a, b), (a, ESC), (ESC, b), LITERAL) for a, b in freq}
    full = {k: n for k, n in freq.items() if ESC not in k}
    extra = {s: 8*s.count(ESC) for row in choices.values() for s in row}
    best = None
    for capacity in (160, 208, 256):
        score = full
        direct = set()
        for _ in range(5):
            # Refit the edge codes to the pairs still requiring a literal.
            marginal = Counter()
            for key, n in freq.items():
                if key not in direct:
                    for s in choices[key][1:3]:
                        if s != LITERAL:
                            marginal[s] += n
            edges = sorted(marginal, key=lambda s: (-marginal[s], s))[:32]
            active = set(sorted(score, key=lambda s: (-score[s], s))[:capacity])
            allowed = active.union(edges, [LITERAL])
            cost = {s: DEPTH+extra[s] if s in allowed else 100 for s in extra}
            for _ in range(3):
                pick = {k: min(row, key=cost.get) for k, row in choices.items()}
                counts = Counter()
                for k, n in freq.items():
                    counts[pick[k]] += n
                if runs:
                    counts[SEA] = runs
                bits = lengths(counts)
                size = sum(n*(bits[s]+extra.get(s, 0)) for s, n in counts.items())
                if best is None or size < best[0]:
                    best = size, bits, pick
                updated = {s: bits.get(s, DEPTH)+extra[s] if s in allowed else 100 for s in extra}
                if updated == cost:
                    break
                cost = updated
            if active == direct:
                break
            direct = active
            # Give priority to pairs whose fallback is especially costly.
            score = {k: n*(min(cost[s] for s in choices[k][1:])-DEPTH) for k, n in full.items()}
    return best


def span_codes(freq, pick, runs):
    """Common water spans, such as one tile row, fit in the column byte."""
    counts = Counter()
    for k, n in freq.items():
        counts[pick[k]] += n
    common = sorted((k for k in runs if k <= 255), key=lambda k: (-runs[k], k))
    # Longer spans always use the existing one-or-three byte literal.
    # Price up to sixteen fixed lengths against the larger prefix table.
    counts[SEA] = sum(runs.values())
    best = None
    for length in [0]+common[:16]:
        if length:
            counts[SEA] -= runs[length]
            counts[SEA[0], length] = runs[length]
        if not counts[SEA]:
            del counts[SEA]
        bits = lengths(counts)
        size = sum(n*bits[k] for k, n in counts.items()) + 8*counts[SEA]
        if best is None or size < best[0]:
            best = size, bits
    return best[1]


def codebook(bits):
    # The high bit of control[0] distinguishes transition books from the
    # older signed-delta layout. The fast path needs only a prefix length
    # and the two four-bit columns. Escapes use the high bit as a flag.
    control, pairs = bytearray(1 << DEPTH), bytearray(1 << DEPTH)
    words = {}
    prefix = previous = 0
    for key in sorted(bits, key=lambda k: (bits[k], k)):
        n = bits[key]
        prefix <<= n-previous
        words[key] = prefix, n
        a, b = key
        kind = 5 if a == ABOVE[0] else 4 if a == SEA[0] else (a == ESC) + 2*(b == ESC)
        ctrl = n | (kind << 4) | (128 if kind else 0)
        pair = b if kind >= 4 else ((a & 15) << 4) | (b & 15)
        size = 1 << (DEPTH-n) if len(bits) > 1 else 1 << DEPTH
        control[prefix*size:(prefix+1)*size] = bytes([ctrl])*size
        pairs[prefix*size:(prefix+1)*size] = bytes([pair])*size
        previous = n
        prefix += 1
    control[0] |= 128
    return words, control+pairs


def tokens(plane, rank, codes, words, *, width=0):
    prev = i = 0
    symbols, extra = [], bytearray()
    matches = []
    while i < len(plane):
        a, b = plane[i], plane[i+1]
        i += 2
        if a or b:
            if width and i>width and a==plane[i-width-2] and b==plane[i-width-1]:
                if matches and matches[-1][1]==len(symbols):
                    matches[-1][1] += 1
                else:
                    matches.append([len(symbols), len(symbols)+1])
            key = codes[prev, a, b]
            symbols.append(key)
            if key[0] == ESC:
                extra.append(rank[a])
            if key[1] == ESC:
                extra.append(rank[b])
        else:
            start = i
            while i < len(plane) and plane[i] == plane[i+1] == 0:
                i += 2
            n = (i-start)//2
            inline = SEA[0], n+1
            if inline in words:
                symbols.append(inline)
            else:
                symbols.append(SEA)
                if n < 255:
                    extra.append(n)
                else:
                    extra.extend(pack('<BH', 255, n))
        prev = b
    if width:
        return symbols, extra, matches
    return symbols, extra


def _select(symbols, matches, price, copy, limit):
    """Minimum bit cost over each independent group of matching pairs."""
    selected = []
    for start, end in matches:
        # Zero spans never enter a group. One token always covers two pixels.
        cost = [0]*(end-start+1)
        take = [0]*(end-start)
        for i in range(end-start-1, -1, -1):
            best = price[symbols[start+i]] + cost[i+1]
            for n in range(1, min(limit, end-start-i)+1):
                candidate = copy[n] + cost[i+n]
                if candidate < best:
                    best, take[i] = candidate, n
            cost[i] = best
        i = 0
        while i < end-start:
            n = take[i]
            if n:
                selected.append((start+i,n))
            i += n or 1
    return selected


def _splice(stream, selected, copies):
    """Replace complete tokens, preserving the original ranks of all literals."""
    symbols, extra, _ = stream
    if not selected:
        return symbols, extra
    bits, side = [], bytearray()
    i = lit = 0
    for start, n in selected:
        begin = lit
        bits.extend(symbols[i:start])
        for key in symbols[i:start]:
            if key == SEA:
                lit += 3 if extra[lit]==255 else 1
            elif key[0] != SEA[0]:
                lit += key.count(ESC)
        side.extend(extra[begin:lit])
        for key in symbols[start:start+n]:
            lit += key.count(ESC)
        bits.append(copies[n])
        if n > INLINE:
            side.append(n)
        i = start+n
    bits.extend(symbols[i:])
    side.extend(extra[lit:])
    return bits, side


def row_copies(planes, width, book, words, rank, codes):
    """Refit the same ten-bit directory after substituting vertical repeats."""
    streams = [tokens(p, rank, codes, words, width=width) for p in planes]
    original = Counter(s for symbols, _, _ in streams for s in symbols)
    limit = width//2
    copies = [(ABOVE[0], n) if n <= INLINE else ABOVE for n in range(limit+1)]
    literal = {s: 8*s.count(ESC) for s in original if s[0]!=SEA[0]}
    bits = {s:n for s,(_,n) in words.items()}
    best = sum(n*(bits[k]+literal.get(k,0)) for k,n in original.items())
    result = None
    # The choice of copies affects code lengths. Keep the best complete pass.
    for _ in range(5):
        price = {s: bits.get(s, DEPTH)+cost for s,cost in literal.items()}
        copy = [bits.get(k, DEPTH)+(8 if i>INLINE else 0) for i,k in enumerate(copies)]
        freq = original.copy()
        selections = []
        for symbols, _, matches in streams:
            use = _select(symbols, matches, price, copy, limit)
            selections.append(use)
            for start, n in use:
                freq[copies[n]] += 1
                for s in symbols[start:start+n]:
                    freq[s] -= 1
        new = lengths(+freq)
        size = sum(freq[k]*(n+literal.get(k,0)) for k,n in new.items()) + 8*freq[ABOVE]
        if size < best:
            best, result = size, (new, selections)
        if new == bits:
            break
        bits = new
    if result is None:
        return book, words, [s[:2] for s in streams]
    bits, selections = result
    words, table = codebook(bits)
    packed = [_splice(s,u,copies) for s,u in zip(streams,selections)]
    return table+book[len(table):], words, packed


def prepare(planes):
    """Build one fixed-size prediction table shared by all pages of a district."""
    triples = Counter()
    runs = Counter()
    for plane in planes:
        empty = 0
        prev = 0
        for a, b in zip(plane[::2], plane[1::2]):
            if a or b:
                triples[prev, a, b] += 1
                if empty:
                    runs[empty] += 1
                    empty = 0
            else:
                empty += 1
            prev = b
        if empty:
            runs[empty] += 1
    inks, rank, rows, choices = transitions(triples)
    freq = Counter()
    pairs = {}
    for key, n in triples.items():
        p, a, b = key
        pair = choices[rank[p] & 127].get(a, ESC), choices[rank[a] & 127].get(b, ESC)
        pairs[key] = pair
        freq[pair] += n
    _, bits, pick = fit(freq, sum(runs.values()))
    if runs:
        bits = span_codes(freq, pick, runs)
    codes = {k: pick[s] for k, s in pairs.items()}
    words, table = codebook(bits)
    return table+rows+inks, words, rank, codes
