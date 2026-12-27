"""Lossless offline repacking of IslandWalker64 IWM1 v4 model banks.

Call after monster_codec.pack_bank. In a complete game build only the
Stadium bank can use shadowed=bank_species(mega_data). The renderer checks
the standalone Mega bank first for those IDs. A standalone Stadium build
must leave shadowed empty. No model, attack-point or live alias is renumbered.

This module requires only Python's standard library. It keeps the cartridge
format, texture workspace, resident model sizes and one- or two-key DMA
schedule. verify_bank compares the expanded data including animation ticks.
"""
from collections import Counter
from dataclasses import dataclass
from struct import pack, pack_into, unpack_from

MAX_RIGS = 0xfff


def _check(ok, message):
    # The build may be running with -O. Never skip format or fidelity checks.
    if not ok:
        raise ValueError("IWM1: " + message)


def read_alias(data, offset):
    """IWM1 stores the upper four slot bits in the palette byte's spare nibble."""
    low, color = unpack_from('>BB', data, offset)
    return low | ((color & 0xf0) << 4), color & 15


def write_alias(data, offset, slot, palette):
    """Keep slots 1..255 byte-identical and reserve (0, 0) for missing rigs."""
    _check(0 <= slot <= MAX_RIGS and 0 <= palette < 16 and (slot or not palette),
           "alias out of range")
    pack_into('>BB', data, offset, slot & 255, ((slot >> 8) << 4) | palette)


def _align(n):
    return (n + 15) & ~15


def _pad(data):
    return data + bytes((-len(data)) % 16)


def _expand(data, size, *, short=False):
    """Read one bounded LZ4 block, including overlapping matches."""
    out = bytearray()
    cursor = 0

    def length(n):
        nonlocal cursor
        if n == 15:
            while True:
                _check(cursor < len(data), "short LZ4 length")
                byte = data[cursor]
                cursor += 1
                n += byte
                if byte < 255:
                    break
        return n

    while cursor < len(data):
        token = data[cursor]
        cursor += 1
        count = length(token >> 4)
        _check(cursor + count <= len(data) and len(out) + count <= size, "invalid literals")
        out += data[cursor:cursor + count]
        cursor += count
        if cursor == len(data):
            break
        distance = data[cursor]
        cursor += 1
        if not short or distance >= 248:
            _check(cursor < len(data), "short LZ4 match")
            if short:
                distance = (distance & 7) << 8 | data[cursor]
            else:
                distance |= data[cursor] << 8
            cursor += 1
        count = length(token & 15) + 4
        _check(0 < distance <= len(out) and len(out) + count <= size, "invalid LZ4 match")
        start = len(out) - distance
        if count <= distance:
            out += out[start:start + count]
        else:
            out += (out[start:] * ((count + distance - 1) // distance))[:count]
    _check(len(out) == size, "incorrect decoded block size")
    return bytes(out)


def _lz4(data, *, short=False):
    """Parse backwards, costing literal runs and alternative match lengths.

    Output uses standard LZ4 block tokens, without an external length field.
    Only the optional texture variant shortens distances below 248 pixels.
    Leave five literal bytes and start the last match at least twelve bytes
    before the end. The loader handles the extra PI/in-place safety margin.
    """
    size = len(data)
    _check(size <= 65535, "oversized LZ4 input")
    _check(not short or size <= 2048, "oversized compact texture")
    heads = {}
    links = []
    for i in range(size - 11):
        key = data[i:i + 4]
        links.append(heads.get(key, -1))
        heads[key] = i

    cost = [0] * (size + 1)
    take = [0] * len(links)
    offset = [0] * len(links)
    for i in range(max(0, size - 11), size + 1):
        cost[i] = 1 + size - i
    first = size
    distance = run = 0
    for i in range(size - 12, -1, -1):
        # Prefer extending the next run of literals in a tie.
        extra = first - i - 15
        cost[i] = cost[i + 1] + 1 + (extra >= 0 and extra % 255 == 0)
        match = links[i]
        if match < 0:
            run = 0
            continue
        limit = size - i - 5
        # A long match starting at i+1 usually extends to i, too.
        if run and i >= distance and data[i] == data[i - distance]:
            run += 1
        else:
            run = 3
        depth = 0
        while match >= 0 and run < limit and depth < 24:
            if data[match + run] == data[i + run]:
                k = 4
                while k + 16 <= limit and data[match+k:match+k+16] == data[i+k:i+k+16]:
                    k += 16
                while k < limit and data[match + k] == data[i + k]:
                    k += 1
                if k > run:
                    run = k
                    distance = i - match
            match = links[match]
            depth += 1
            if depth >= 4 and run >= 24:
                break

        # Cost prefixes of the longest match. Lengths 4..18 cost one
        # token plus the offset, then one more byte per 255 lengths.
        last = i + run
        lo, hi = i + 4, min(i + 19, last + 1)
        near = short and distance < 248
        price = 2 if near else 3
        while lo <= last:
            tail = min(cost[lo:hi])
            if price + tail < cost[i]:
                cost[i] = price + tail
                take[i] = cost.index(tail, lo, hi) - i
            if last - lo > 272:
                # Avoid a quadratic scan over long, uniform texture fills.
                full = cost[last] + 4 - near + (run - 19) // 255
                if full < cost[i]:
                    cost[i] = full
                    take[i] = run
                break
            lo, hi = hi, min(hi + 255, last + 1)
            price += 1
        if take[i]:
            first = i
            offset[i] = distance

    out = bytearray()

    def extend(n):
        if n >= 15:
            q, r = divmod(n - 15, 255)
            out.extend(b'\xff' * q)
            out.append(r)

    start = i = 0
    while i < len(take):
        if not take[i]:
            i += 1
            continue
        length = take[i] - 4
        out.append(min(i - start, 15) << 4 | min(length, 15))
        extend(i - start)
        out += data[start:i]
        if not short:
            out += pack('<H', offset[i])
        elif offset[i] < 248:
            out.append(offset[i])
        else:
            out.extend((248 | (offset[i] >> 8), offset[i] & 255))
        extend(length)
        i += take[i]
        start = i
    out.append(min(size - start, 15) << 4)
    extend(size - start)
    out += data[start:]
    _check(len(out) == cost[0], "LZ4 parse cost mismatch")
    return bytes(out)


def _keys(frames, steps, collapse=None):
    """Share identical packed keys without breaking any Q7 interpolation.

    A fractional tick requires both endpoint keys to be adjacent on ROM.
    Treat each distinct ordered pair as an edge. In each connected component
    add a temporary vertex to balance surplus starts/ends, take an Euler
    circuit and split at that vertex. The resulting trails use the smallest
    possible number of key records. An isolated direct key needs one record.
    """
    ids = {}
    source = [ids.setdefault(f, len(ids)) for f in frames]
    if len(ids) == len(frames):
        return frames, steps
    records = list(ids)
    edges = [set() for f in records]
    adjacent = [set() for f in records]
    for step in steps:
        if not step & 127:
            continue
        i = step >> 7
        a, b = source[i], source[i + 1]
        if a != b or (collapse and not collapse(records[a])):
            edges[a].add(b)
            adjacent[a].add(b)
            adjacent[b].add(a)

    order = []
    seen = set()
    for root in range(len(records)):
        if root in seen:
            continue
        if not adjacent[root]:
            order.append(root)
            continue
        component = set()
        todo = [root]
        while todo:
            v = todo.pop()
            if v not in component:
                component.add(v)
                todo.extend(adjacent[v])
        seen.update(component)
        graph = {v: sorted(edges[v], reverse=True) for v in sorted(component)}
        excess = Counter({v: len(row) for v, row in graph.items()})
        for row in graph.values():
            excess.subtract(row)
        graph[-1] = []
        for v in sorted(component, reverse=True):
            n = excess[v]
            if n > 0:
                graph[-1].extend([v] * n)
            elif n < 0:
                graph[v].extend([-1] * -n)
        stack = [-1 if graph[-1] else root]
        circuit = []
        while stack:
            row = graph[stack[-1]]
            if row:
                stack.append(row.pop())
            else:
                circuit.append(stack.pop())
        order.extend(v for v in reversed(circuit) if v != -1)

    _check(len(order) <= len(frames), "pose count increased")
    if len(order) == len(frames):
        return frames, steps
    single = {v: k for k, v in enumerate(order)}
    pair = {v: k for k, v in enumerate(zip(order, order[1:]))}
    remapped = []
    for step in steps:
        i, alpha = divmod(step, 128)
        a = source[i]
        if alpha and source[i + 1] in edges[a]:
            remapped.append(128 * pair[a, source[i + 1]] + alpha)
        else:
            remapped.append(128 * single[a])
    return [records[v] for v in order], remapped


@dataclass(frozen=True)
class _Page:
    mode: int
    code: bytes
    pixels: bytes

    @staticmethod
    def encoded_size(mode, raw_size):
        # Match src/texture_page.h. Indexed LZ4 uses bits 12 and 13
        # for short match offsets and the trailing palette of a pair.
        if not mode:
            return raw_size
        return mode & (0xfff if mode & 0xc000 == 0xc000 or mode & 0xf000 == 0x6000 else 0x3fff)

    @classmethod
    def read(cls, data, mode, size):
        # src/texture_page.h load_page. The last eight RGBA bytes are literal
        # so the fast decoder's end copy remains inside the allocation.
        _check(len(data) == cls.encoded_size(mode, size), "incorrect texture payload length")
        if not mode:
            pixels = data
        elif mode & 0xc000 == 0xc000:
            # On cartridge, literals select a color and matches copy
            # prior RGBA pixels. Decode in two stages for an independent check.
            _check(size >= 64 and not size & 15 and _align(len(data)) < size and
                   13 <= len(data) <= 2176,
                   "invalid indexed block size")
            if mode & 0x2000:
                length = unpack_from('>H', data, len(data) - 2)[0]
                split = (length + 1) & ~1
                _check(not len(data) & 1 and length > 8 and split <= 2176 - 512 and
                       4 <= len(data) - split <= 514, "invalid trailing palette")
                colors, stream = data[split:-2], data[:length]
            else:
                split = unpack_from('>H', data)[0]
                _check(4 <= split <= 514 and not split & 1 and split + 8 < len(data),
                       "invalid palette span")
                colors, stream = data[2:split], data[split:]
            palette = [colors[i:i + 2] for i in range(0, len(colors), 2)]
            indices = _expand(stream[:-8], size // 2 - 8, short=bool(mode & 0x1000)) + stream[-8:]
            _check(max(indices) < len(palette), "bad compressed palette index")
            pixels = b''.join(palette[i] for i in indices)
        elif mode & 0xf000 == 0x6000:
            from .texture_delta import decode
            _check(_align(len(data)) < size, "invalid delta span")
            pixels = decode(data, size)
        elif mode & 0x4000:
            _check(8 < len(data) and _align(len(data)) < size, "invalid LZ4 page")
            pixels = _expand(data[:-8], size - 8) + data[-8:]
        else:
            four = mode & 0x8000
            split = len(data) - size // (4 if four else 2)
            _check(0 < split and len(data) % 16 == 0, "invalid indexed page")
            palette = [data[i:i + 2] for i in range(0, split, 2)]
            indices = data[split:]
            if four:
                indices = [i for pair in indices for i in (pair >> 4, pair & 15)]
            _check(max(indices) < len(palette), "palette overflow")
            pixels = b''.join(palette[i] for i in indices)
        _check(len(pixels) == size, "incorrect texture dimensions")
        return cls(mode, data, pixels)

    def compress(self):
        if len(self.code) > 16:
            block = _lz4(self.pixels[:-8]) + self.pixels[-8:]
            if len(block) <= 2176 and _align(len(block)) < min(_align(len(self.code)), len(self.pixels)):
                return 0x4000 | len(block), _pad(block)
        return self.mode, _pad(self.code)


class _Model:
    """A single slot. ROM offsets assume geometry is already expanded."""

    def __init__(self, blob, colors, geometry, textures):
        self.blob = blob
        self.colors = colors
        self.geometry = geometry
        self.textures = textures
        _check(len(blob) >= 32 and len(blob) % 16 == 0, "short model")
        _check(0 < colors <= 16 and geometry >= 32 and geometry + textures <= 37152
               and not (geometry | textures) & 15, "invalid slot size")
        idle, vertices, bones, materials, joint, actions, batches, packed, fire = unpack_from(
            '>HH4BIHH', blob)
        _check(idle and vertices <= 2044 and 0 < bones <= 90 and actions in (0, 123, 150, 163),
               "invalid mesh header")
        _check(not fire or (not fire & 15 and fire + 8192 <= geometry and joint < bones),
               "invalid fire attachment")
        self.timing = 16 * (1 + materials)
        self.ticks = idle + actions
        _check(batches == self.timing + 16 + _align(self.ticks * 2) and batches + 8 <= geometry,
               "bad schedule offset")
        stored = 16 + _align(packed) if packed else geometry
        _check(stored <= len(blob), "geometry exceeds ROM slot")
        self.head = blob[:16]
        if packed:
            _check(stored < geometry and textures >= 32 + (packed >> 8) + _align(packed) - packed,
                   "unsafe in-place LZ4 margin")
            self.body = _expand(blob[16:16 + packed], geometry - 16)
        else:
            self.body = blob[16:geometry]
        self.stored = stored
        self.stride = _align(materials * 8)
        self.frame_size = _align(bones * 12 + 8)
        self.motion, self.expressions, poses, *bounds = unpack_from('>II4H', self.body, self.timing - 16)
        _check(0 < poses < 512 and all((x & 15) <= 7 for x in bounds), "invalid motion bounds")
        self.bounds = [(v if v < 32768 else v - 65536, v & 15) for v in bounds]
        first = geometry + self.stride * colors
        shift = stored - geometry
        _check(first <= self.motion and not self.motion & 15 and
               self.expressions == self.motion + self.frame_size * poses and
               self.expressions + shift <= len(blob), "invalid motion address")
        self.steps = unpack_from(f'>{self.ticks}H', self.body, self.timing)
        _check(max(self.steps) <= (poses - 1) * 128, "motion key out of range")
        self.frames = [blob[i:i + self.frame_size] for i in
                       range(self.motion + shift, self.expressions + shift, self.frame_size)]
        self.face = blob[self.expressions + shift:]

        self.pages = {}
        self.widths = {}

        def page(directory, pos, size, width):
            units, mode = unpack_from('>HH', directory, pos)
            offset = units * 16
            length = _Page.encoded_size(mode, size)
            _check((not mode or 0 < length <= 2176) and first <= offset and
                   offset + _align(length) <= self.motion, "texture address out of range")
            if offset not in self.pages:
                start = offset + shift
                self.pages[offset] = _Page.read(blob[start:start + length], mode, size)
                self.widths[offset] = width
            p = self.pages[offset]
            _check(p.mode == mode and len(p.pixels) == size, "inconsistent shared page")
            return offset

        # Directory maps (material, open/closed) to one page per color.
        channels = {}
        self.rows = {}
        # expression() may reload the base material as well as any atlas
        # choice while a move is running. Closed eyes are already resident.
        self.expression_pages = set()
        for k in range(materials):
            w, h, normal, closed, _, channel, _ = unpack_from('>HHIIHBB', self.body, 16 * k)
            size = 2 * w * h
            _check(0 < w <= 64 and 0 < h <= 64 and size <= 4096 and size % 16 == 0,
                   "invalid texture size")
            if channel:
                _check(channel <= 3 and channel not in channels, "invalid expression channel")
                channels[channel] = size, w
            for blink, dest in enumerate((normal, closed)):
                if blink and not dest:
                    continue
                _check(geometry <= dest and dest + size <= geometry + textures and not dest & 15,
                       "invalid texture destination")
                pos = stored + 8 * k + 4 * blink
                self.rows[k, blink] = tuple(page(blob, pos + c * self.stride, size, w)
                                            for c in range(colors))
            if channel:
                self.expression_pages.update(self.rows[k, 0])
        self.atlas = {}
        for key in self.frames:
            for channel, sel in enumerate(unpack_from('>3H', key, 12 * bones), 1):
                if sel < 2:
                    continue
                _check(channel in channels, "unknown expression channel")
                count = colors if sel & 0x8000 else 1
                pos = 16 * (sel & 0x7fff)
                _check(32 <= pos and pos + _align(4 * count) <= len(self.face),
                       "invalid expression selector")
                if sel not in self.atlas:
                    self.atlas[sel] = tuple(page(self.face, pos + 4 * c, *channels[channel])
                                            for c in range(count))
                    self.expression_pages.update(self.atlas[sel])
                _check(len(self.pages[self.atlas[sel][0]].pixels) == channels[channel][0],
                       "inconsistent expression selector")

    def _geometry_block(self, body):
        block = _lz4(body)
        size = _align(len(block))
        if body == self.body and self.stored <= 16 + size:
            return self.blob[:self.stored]
        if size >= len(body) or self.textures < 32 + (len(block) >> 8) + size - len(block):
            return self.head[:12] + b'\0\0' + self.head[14:] + body
        return self.head[:12] + pack('>H', len(block)) + self.head[14:] + _pad(block)

    def compact(self, colors):
        rows = {key: [row[c] for c in colors] for key, row in self.rows.items()}
        atlas = {s: [row[c] for c in colors] if s & 0x8000 else row
                 for s, row in self.atlas.items()}
        used = {addr for table in (rows, atlas) for row in table.values() for addr in row}
        directory = bytearray(self.stride * len(colors))
        pages = bytearray()
        remap = {}
        for old in sorted(used):
            mode, data = self.pages[old].compress()
            address = self.geometry + len(directory) + len(pages)
            remap[old] = pack('>HH', address // 16, mode)
            pages += data
        for (k, blink), row in rows.items():
            for color, old in enumerate(row):
                start = self.stride * color + 8 * k + 4 * blink
                directory[start:start + 4] = remap[old]
        # Keep selector numbers and the complete pose bytes unchanged.
        # Unused color cells in an expression directory become padding.
        face = bytearray(len(self.face))
        for sel, row in atlas.items():
            start = 16 * (sel & 0x7fff)
            for old in row:
                face[start:start + 4] = remap[old]
                start += 4
        keys, steps = _keys(self.frames, self.steps, self._can_collapse)
        motion = self.geometry + len(directory) + len(pages)
        expr = motion + self.frame_size * len(keys)
        body = bytearray(self.body)
        pack_into('>IIH', body, self.timing - 16, motion, expr, len(keys))
        pack_into(f'>{len(steps)}H', body, self.timing, *steps)
        return b''.join((self._geometry_block(bytes(body)), directory, pages, b''.join(keys), face))

    def _can_collapse(self, frame):
        # read_pose truncates the first sample to int16 before blending the
        # next signed int32 sample. Even two identical packed records may
        # therefore still need both reads if a component overflows int16.
        for pos in range(0, 12 * self.head[4], 12):
            words = unpack_from('>3I', frame, pos)
            # Only scale 7 (521) can overshoot at either signed 7-bit limit.
            large = all(v & 1 for v in words)
            for word, (base, shift) in zip(words, self.bounds):
                if (base & ~15) + (((word >> 1) & 1023) << shift) > 32767:
                    return False
                if large and any((word >> k) & 127 in (63, 64) for k in (25, 18, 11)):
                    return False
        return True

    def sample(self, step):
        i, alpha = divmod(step, 128)
        a = self.frames[i]
        b = self.frames[i + 1] if alpha else a
        return a, b, 0 if alpha and a == b and self._can_collapse(a) else alpha

    def verify(self, new, colors):
        # Only the two ROM offsets, pose count, timeline and compressed
        # length can change in expanded geometry. All other bytes must match.
        t = self.timing
        stop = t + 2 * self.ticks
        _check(self.head[:12] == new.head[:12] and self.head[14:] == new.head[14:] and
               self.body[:t - 16] == new.body[:t - 16] and self.body[t - 6:t] == new.body[t - 6:t]
               and self.body[stop:] == new.body[stop:], "mesh, bounds or material metadata changed")
        _check(set(self.frames) == set(new.frames) and len(new.frames) <= len(self.frames),
               "changed animation key data")
        _check(len(self.steps) == len(new.steps) and
               all(self.sample(a) == new.sample(b) for a, b in zip(self.steps, new.steps)),
               "animation tick changed")
        for old_table, new_table in ((self.rows, new.rows), (self.atlas, new.atlas)):
            _check(old_table.keys() == new_table.keys(), "changed texture selectors")
            for key, old_row in old_table.items():
                expected = [old_row[c] for c in colors] if len(old_row) > 1 else old_row
                actual = new_table[key]
                _check(len(expected) == len(actual) and
                       all(self.pages[a].pixels == new.pages[b].pixels for a, b in zip(expected, actual)),
                       "changed RGBA5551 pixels")


class _Directory:
    """Validate the slot ranges and aliases shared by IWM1 banks."""

    def __init__(self, data, expected):
        self.data = data
        _check(len(data) >= 32 and not len(data) & 15, "unaligned bank")
        magic, count, slots, lookup, version = unpack_from('>4sHHII', data)
        _check(magic == b'IWM1' and version == expected and 0 < count <= MAX_RIGS and
               lookup == 16 * (count + 1) and slots and not slots & 7, f"expected IWM1 v{expected}")
        self.slots = slots
        self.lookup = lookup
        self.first = lookup + 2 * slots
        _check(self.first <= len(data), "truncated lookup")
        self.entries = {}
        self.aliases = {}
        self.ids = {}
        for n in range(1, count + 1):
            species, colors, start, geom, tex = unpack_from('>HHIII', data, n * 16)
            _check(1 <= colors <= 16, "invalid variant count")
            end = unpack_from('>I', data, n * 16 + 20)[0] if n < count else len(data)
            _check((n != 1 or start == self.first) and start < end <= len(data) and
                   not (start | end) & 15, "invalid entry range")
            self.entries[n] = species, colors, start, end, geom, tex
            self.aliases[n] = {}
        for index in range(slots):
            n, color = read_alias(data, lookup + index * 2)
            if n:
                _check(index and n <= count, "bad alias index")
                colors = self.entries[n][1]
                _check(color + (colors > 1) < colors, "missing color or shiny row")
                self.ids[index] = n, color
                self.aliases[n][index] = color
        for n, (species, *_) in self.entries.items():
            _check(self.ids.get(species) == (n, 0), "missing primary lookup")


class _Bank(_Directory):
    def __init__(self, data):
        super().__init__(data, 4)

    def model(self, n):
        _, colors, start, end, geom, tex = self.entries[n]
        return _Model(self.data[start:end], colors, geom, tex)

    def layout(self, shadowed):
        # Only 502..552 start with mega.bin in load_model. Wingull (254)
        # has two deliberate rigs and 560..575 are gender display aliases.
        shadowed = frozenset(shadowed)
        _check(all(502 <= i <= 552 for i in shadowed), "only standalone Megas can shadow Stadium")
        header = bytearray(self.data[:self.first])
        rows = {}
        for n, (base, count, *_) in self.entries.items():
            _check(base not in shadowed, "cannot remove a primary model")
            obsolete, keep = set(), set()
            for species, c in self.aliases[n].items():
                group = obsolete if species in shadowed else keep
                group.add(c)
                if count > 1:
                    group.add(c + 1)
            rows[n] = [c for c in range(count) if c in keep or c not in obsolete]
            pack_into('>H', header, n * 16 + 2, len(rows[n]))
            for species, c in self.aliases[n].items():
                entry = (0, 0) if species in shadowed else (n, rows[n].index(c))
                write_alias(header, self.lookup + 2 * species, *entry)
        return header, rows


def bank_species(data):
    """Return the lookup IDs present in the supplied v4 bank, including aliases."""
    if len(data)>=16 and unpack_from('>I',data,12)[0] in (5,6,7,8):
        if "." in __package__:
            from ..monster_motion import expand_bank
        else:
            from monster_motion import expand_bank
        data = expand_bank(data)
    return frozenset(_Bank(bytes(data)).ids)


def verify_bank(original, candidate, *, shadowed=()):
    """Raise ValueError on altered slots, live aliases, pixels or animation."""
    old, new = _Bank(bytes(original)), _Bank(bytes(candidate))
    expected, colors = old.layout(shadowed)
    _check(old.first == new.first and old.entries.keys() == new.entries.keys(), "slot count changed")
    for n in old.entries:
        pack_into('>I', expected, n * 16 + 4, new.entries[n][2])
    _check(expected == new.data[:new.first], "unexpected lookup or slot change")
    for n in old.entries:
        old.model(n).verify(new.model(n), colors[n])


def compact_bank(data, *, shadowed=()):
    """Return checked v4 bytes. No file access, source changes or external codecs.

    Pass the complete, packed bank bytes. For the base Stadium bank only,
    shadowed may be bank_species(mega_bytes) from the same cartridge build.
    This removes only those aliases and their otherwise unreferenced pages.
    """
    shadowed = frozenset(shadowed)
    source = _Bank(bytes(data))
    packed, colors = source.layout(shadowed)
    for n in source.entries:
        model = source.model(n)
        blob = model.compact(colors[n])
        if len(blob) >= len(model.blob) and len(colors[n]) == model.colors:
            blob = model.blob
        pack_into('>I', packed, n * 16 + 4, len(packed))
        packed.extend(blob)
    result = bytes(packed)
    _check(len(result) <= len(source.data), "bank grew")
    verify_bank(source.data, result, shadowed=shadowed)
    return result
