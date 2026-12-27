"""Extract IslandWalker's rooms through Moro for the N64 scene renderer.

Run python3 tools/indoors.py ~/IslandWalker from the project. The decoded
images use 5-bit channels throughout, so the palette never makes an RGB8
round trip. Use --no-previews to skip the separate PNG export.
"""
from pathlib import Path
from struct import pack
import argparse
import re
import subprocess
import zlib
from world import room_import
from world import room_finishes
from world import eastern_maps
from world import indoor_workshops
from world import kinnow_rooms
from library import preview_root

BASE = Path(__file__).resolve().parents[1]
PREVIEW = preview_root() / 'indoor'
ART = BASE / 'art' / 'indoors.ci4'
ROOMS = {
    'HOME_1F': ('PlayersHouse1F', 'PLAYERS_HOUSE_1F'),
    'HOME_2F': ('PlayersHouse2F', 'PLAYERS_HOUSE_2F'),
    'LAB': ('IvysLab', 'IVYS_LAB'),
    'LAB_B1': ('IvysLabB1', 'IVYS_LAB_B1'),
    'NEIGHBOR': ('ValenciaNeighborHouse', 'VALENCIA_NEIGHBOR_HOUSE'),
    'IVY_HOUSE': ('IvysHouse', 'IVYS_HOUSE'),
}
SYMBOLS = {'FLOOR': '.', 'WALL': '#', 'COUNTER': '=', 'WARP_CARPET_DOWN': 'D',
           'STAIRCASE': 'S', 'LADDER': 'L', 'BOOKSHELF': 'B', 'TOWN_MAP': 'M', 'TV': 'T'}
SYMBOLS.update({'DOOR': '^', 'WARP_CARPET_LEFT': '<', 'WARP_CARPET_RIGHT': '>',
                'WARP_PANEL': '@', 'HOP_RIGHT': 'r', 'HOP_LEFT': 'l', 'HOP_UP': 'u',
                'HOP_DOWN': 'd', 'UP_WALL': '_', 'PC': 'P', 'PC_2F_SIGN': '!',
                'MART_SHELF': 's', 'SPIN_UP': 'U', 'SPIN_DOWN': 'V',
                'SPIN_LEFT': '[', 'SPIN_RIGHT': ']', 'STOP_SPIN': 'o',
                'SINISTER_MACHINE': '%', 'PERSIAN_STATUE': '$'})
WALKABLE = ('FLOOR', 'WARP_CARPET_DOWN', 'STAIRCASE', 'LADDER', 'DOOR',
            'WARP_CARPET_LEFT', 'WARP_CARPET_RIGHT', 'WARP_PANEL', 'HOP_RIGHT',
            'HOP_LEFT', 'HOP_UP', 'HOP_DOWN', 'UP_WALL', 'SPIN_UP', 'SPIN_DOWN',
            'SPIN_LEFT', 'SPIN_RIGHT', 'STOP_SPIN')


def commands(asm, op):
    for line in asm.splitlines():
        cmd = line.partition(';')[0].strip().split(None, 1)
        if len(cmd) == 2 and cmd[0] == op:
            yield [v.strip() for v in cmd[1].split(',')]


def palette(file):
    result = []
    for rgb in commands(file.read_text(encoding='utf-8'), 'RGB'):
        row = list(map(int, rgb))
        assert len(row) == 12 and 0 <= min(row) <= max(row) <= 31
        result.append([(r << 11) | (g << 6) | (b << 1) | 1
                       for r, g, b in zip(row[::3], row[1::3], row[2::3])])
    return result


def image(w, h, color=0):
    return [[color] * w for _ in range(h)]


def crop(src, x, y, w=16, h=16):
    assert x >= 0 and y >= 0 and x+w <= len(src[0]) and y+h <= len(src)
    return [row[x:x+w] for row in src[y:y+h]]


def blit(dst, src, x, y):
    for j, row in enumerate(src, y):
        for i, color in enumerate(row, x):
            if color and 0 <= j < len(dst) and 0 <= i < len(dst[0]):
                dst[j][i] = color


def png(file, pixels, zoom=1):
    """Nearest-neighbor RGBA previews without any imaging dependencies."""
    def chunk(tag, data):
        return pack('>I', len(data)) + tag + data + pack('>I', zlib.crc32(tag+data))
    def rgba(pixel):
        return bytes([(pixel >> shift & 31) * 255 // 31 for shift in (11, 6, 1)]
                     + [(pixel & 1) * 255])
    header = pack('>IIBBBBB', len(pixels[0])*zoom, len(pixels)*zoom, 8, 6, 0, 0, 0)
    raw = b''.join((b'\0' + b''.join(rgba(p)*zoom for p in row))*zoom for row in pixels)
    file.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) +
                     chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))


def decode_tile(data, palette_row, flip=0):
    assert len(data) == 16
    pixels = image(8, 8)
    for y, (lo, hi) in enumerate(zip(data[::2], data[1::2])):
        for x in range(8):
            bit = x ^ (0 if flip & 0x20 else 7)
            ink = (lo >> bit & 1) + (hi >> bit & 1) * 2
            pixels[y ^ (7 if flip & 0x40 else 0)][x] = palette_row[ink]
    return pixels


class Tileset:
    def __init__(self, source, name):
        self.name = name
        gfx = source / 'gfx/tilesets'
        tables = source / 'data/tilesets'
        self.collisions = list(commands((tables / (name + '_collision.asm')).read_text(encoding='utf-8'), 'tilecoll'))
        self.tiles = (tables / (name + '_metatiles.bin')).read_bytes()
        self.attrs = (tables / (name + '_attributes.bin')).read_bytes()
        assert len(self.tiles) == len(self.attrs) == len(self.collisions) * 16
        # Signed BG indices 00..7f address vTiles2 and vTiles5 in the two
        # banks. These tilesets use no vTiles4 or negative indices.
        gfx_data = (gfx / (name + '.2bpp')).read_bytes()
        self.banks = [bytearray(gfx_data[:2048]), bytearray(gfx_data[2048:])]
        if name == 'lab':
            self.palette = palette(gfx / 'lab.pal')
            # TilesetLabAnim writes the two water tiles in vTiles2.
            for k, key in enumerate(('wall_water', 'lab_water'), 0x22):
                frame = (gfx / 'lab' / (key + '.2bpp')).read_bytes()[:16]
                self.banks[0][16*k:16*k+16] = frame
        elif name in ('beach_house', 'mikan_gym', 'rocket_hideout', 'mateos_house', 'cable_station'):
            self.palette = palette(gfx / (name + '.pal'))
        else:
            assert name in ('players_house', 'players_room', 'gate', 'pokecenter', 'mart')
            env = (source / 'data/maps/environment_colors.asm').read_text(encoding='utf-8')
            day = list(commands(env.split('.IndoorColors:', 1)[1], 'db'))[1]
            bg = palette(gfx / 'bg_tiles.pal')
            self.palette = [bg[int(idx[1:], 16)] for idx in day]

    def render(self, block):
        result = image(32, 32)
        for i in range(16):
            at = block*16 + i
            attr, num = self.attrs[at], self.tiles[at]
            assert num < 128
            bank = self.banks[(attr >> 3) & 1]
            tile = decode_tile(bank[num*16:num*16+16], self.palette[attr & 7], attr)
            blit(result, tile, i%4*8, i//4*8)
        return result


def room_decoration(source, name):
    init = (source / 'engine/overworld/decorations.asm').read_text(encoding='utf-8').split('ret', 1)[0]
    assert 'DECO_' + name in init
    attrs = (source / 'data/decorations/attributes.asm').read_text(encoding='utf-8')
    [block] = [line[-1] for line in commands(attrs, 'decoration')
               if line[1] == ('TOWN_MAP_POSTER' if name == 'TOWN_MAP' else name)]
    return int(block[1:], 16)


class Room:
    def __init__(self, source, key, tilesets):
        self.key = key
        self.name, self.symbol = ROOMS[key]
        maps = (source / 'data/maps/maps.asm').read_text(encoding='utf-8')
        [meta] = [args for args in commands(maps, 'map') if args[0] == self.name]
        assert meta[2] in ('INDOOR', 'GATE') or (key.startswith('RADIO_') and meta[2] == 'DUNGEON')
        assert meta[6] == {'ABANDONED_HOUSE': 'PALETTE_NITE', 'ROUTE_55_MANIACS_HOUSE': 'PALETTE_EVE'}.get(key, 'PALETTE_DAY')
        ts = meta[1][len('TILESET_'):].lower()
        if ts not in tilesets:
            tilesets[ts] = Tileset(source, ts)
        self.ts = tilesets[ts]
        constants = (source / 'constants/map_constants.asm').read_text(encoding='utf-8')
        [dims] = [args for args in commands(constants, 'map_const') if args[0] == self.symbol]
        self.w, self.h = (int(d)*2 for d in dims[1:])
        # Several houses share a layout. Follow the block label through to
        # the actual INCBIN instead of assuming the layout has the map name.
        blocks = (source / 'data/maps/blocks.asm').read_text(encoding='utf-8').split(self.name + '_Blocks:', 1)[1]
        file = re.search(r'INCBIN\s+"([^"]+\.ablk)\.lzp"', blocks)[1]
        self.blocks = bytearray((source / file).read_bytes())
        assert len(self.blocks)*4 == self.w*self.h
        if key == 'HOME_2F':
            # ToggleMaptileDecorations replaces the stored empty bedroom.
            self.blocks[2*(self.w//2)] = room_decoration(source, 'FEATHERY_BED')
            self.blocks[3] = room_decoration(source, 'TOWN_MAP')
        self.asm = eastern_maps.map_script(source, self.name)
        retail = re.sub(r'(?ms)^if DEF\(_DEBUG\).*?^endc', '', self.asm.split('_MapEvents:', 1)[1])
        self.events = {op: list(commands(retail, op)) for op in
                       ('warp_event', 'coord_event', 'bg_event', 'object_event')}
        self.colors = self.render()
        self.cells = [[self.collision(x, z) for x in range(self.w)] for z in range(self.h)]
        assert all(c in SYMBOLS for row in self.cells for c in row)

    def collision(self, x, z):
        block = self.blocks[z//2*(self.w//2) + x//2]
        return self.ts.collisions[block][2*(z%2) + x%2]

    def render(self):
        out = image(self.w*16, self.h*16)
        for i, num in enumerate(self.blocks):
            row, col = divmod(i, self.w//2)
            blit(out, self.ts.render(num), col*32, row*32)
        return out


def load_rooms(source):
    tilesets = {}
    codes = room_import.extend(source, ROOMS)
    rooms = {key: Room(source, key, tilesets) for key in ROOMS}
    for r in rooms.values():
        r.codes = codes
    return rooms


class Sprites:
    def __init__(self, source):
        self.source = source
        pal = source / 'gfx/overworld/npc_sprites.pal'
        names = re.findall(r'RGB [^;\n]+; ([^\n]+)', pal.read_text(encoding='utf-8').split('; day\n')[1])[:17]
        self.colors = dict(zip([name.upper().replace(' ', '_') for name in names], palette(pal)[17:34]))

    def get(self, name, color, frame=0, mirror=False):
        folder = 'icons/kanto' if name in ('GYARADOS', 'PIKACHU', 'EEVEE') else 'sprites'
        raw = (self.source / 'gfx' / folder / (name.lower() + '.2bpp')).read_bytes()
        result = image(16, 16)
        for i in range(4):
            start = frame*64+i*16
            tile = decode_tile(raw[start:start+16], [0] + self.colors[color][1:])
            blit(result, tile, i%2*8, i//2*8)
        return [row[::-1] for row in result] if mirror else result

    def scene(self, room):
        # Single frame of the first visit. Mom's callback changes her
        # palette for Orange. Rotom purchases and PC decorations start off.
        out = [row.copy() for row in room.colors]
        for fields in room.events['object_event']:
            x, z, sprite, movement, _, kind, _, _, pal = fields[:9]
            if sprite.startswith('SPRITE_ROTOM_') or room.key == 'HOME_2F':
                continue
            name = sprite[len('SPRITE_'):] if sprite != 'SPRITE_MON_ICON' else kind
            color = pal[len('PAL_NPC_'):] if pal != '0' else {'POKE_BALL':'POKE_BALL', 'POKEDEX':'BROWN'}[name]
            if name == 'MOM':
                color = 'ORANGE'
            frame = 2 if movement.endswith(('_LEFT', '_RIGHT')) else int(movement.endswith('_UP'))
            shape = self.get(name, color, frame, movement.endswith('_RIGHT'))
            blit(out, shape, int(x)*16, int(z)*16 - 4)
        return out


def silhouette(pixels, widths):
    """Cut the source floor out of a piece of freestanding furniture."""
    assert len(pixels) == len(widths)
    for row, width in zip(pixels, widths):
        start = (len(row) - width)//2
        for x in range(len(row)):
            if not start <= x < start + width:
                row[x] = 0
    return pixels


class Atlas:
    def __init__(self, pages=14):
        self.pages = [image(64, 32) for _ in range(pages)]
        self.rects = {}

    def put(self, key, page, x, y, pixels):
        w, h = len(pixels[0]), len(pixels)
        assert key not in self.rects and 0 <= x <= 64-w and 0 <= y <= 32-h, key
        for prev, (p, u, v, a, b) in self.rects.items():
            if p == page:
                assert u+a <= x or v+b <= y or x+w <= u or y+h <= v, (key, prev)
        self.rects[key] = (page, x, y, w, h)
        blit(self.pages[page], pixels, x, y)

    def binary(self):
        # All material pages share one TLUT upload. Neither a nearest-color
        # approximation nor a runtime decompression buffer is needed.
        assert len(self.pages) <= 16
        palettes, texels = bytearray(), bytearray()
        for page in self.pages:
            colors = sorted({pixel for row in page for pixel in row})
            assert len(colors) <= 16, colors
            lut = {c: i for i, c in enumerate(colors)}
            palettes.extend(pack('>16H', *colors, *([0] * (16 - len(colors)))))
            for row in page:
                texels.extend(lut[a] << 4 | lut[b] for a, b in zip(row[::2], row[1::2]))
        return bytes(palettes + texels)

    def sheet(self):
        pixels = image(64*2+6, 34*((len(self.pages)+1)//2)+2, 0x214b)
        for i, page in enumerate(self.pages):
            blit(pixels, page, (i%2)*66+2, (i//2)*34+2)
        return pixels


def study_details(put):
    """Front elevations for the loft and classroom. One 16-ink page."""
    inks = (0x302634, 0x593f3f, 0x8b6050, 0xa38a7e, 0xc9b7a4, 0xf3d9af,
            0xfff0ce, 0x254565, 0x3f8492, 0x7ec2b7, 0x923735, 0xe45c39,
            0xf79b3f, 0xffcf59, 0x654676, 0x819451)
    colors = [((c >> 8) & 0xf800) | ((c >> 5) & 0x07c0) | ((c >> 2) & 0x3e) | 1 for c in inks]

    def rect(dst, x, y, w, h, ink):
        assert x >= 0 and y >= 0 and x+w <= len(dst[0]) and y+h <= len(dst)
        for row in dst[y:y+h]:
            row[x:x+w] = [colors[ink]] * w

    case = image(24, 32, colors[1])
    rect(case, 0, 0, 24, 31, 3)
    rect(case, 1, 1, 22, 29, 4)
    rect(case, 2, 1, 20, 29, 0)
    rect(case, 0, 0, 24, 1, 5)
    rect(case, 0, 1, 1, 28, 5)
    # Vary the height, thickness and gilt labels. Leave dark gaps at the
    # back of each shelf, with a little stack on the second shelf.
    shelves = [[(2, 5, 8), (2, 5, 7), (3, 4, 11), (2, 5, 12), (2, 4, 14), (3, 5, 8)],
               [(2, 4, 15), (3, 5, 7), (2, 5, 8), (2, 4, 11)],
               [(3, 5, 10), (3, 5, 11), (2, 4, 13), (2, 5, 7), (2, 5, 8), (2, 4, 15)]]
    for row, spines in enumerate(shelves):
        base = 7 + 7*row
        x = 2
        for i, (w, h, ink) in enumerate(spines):
            rect(case, x, base-h, w, h, ink)
            rect(case, x, base-h+1, w-1, 1, 5 if i%2 else 13)
            if w == 3:
                rect(case, x, base-1, 2, 1, 2 if ink == 11 else 3)
            x += w+1
        rect(case, 1, base, 22, 1, 5)
        rect(case, 2, base+1, 20, 1, 2)
    for i, ink in enumerate((8, 5, 10, 12)):
        rect(case, 15 + i%2, 13-i, 6, 1, ink)
    for x in (2, 12):
        rect(case, x, 23, 9, 6, 3)
        rect(case, x, 23, 9, 5, 4)
        rect(case, x, 23, 9, 1, 5)
        rect(case, x, 23, 1, 5, 5)
        rect(case, x+3, 25, 4, 2, 2)
        rect(case, x+3, 25, 3, 1, 13)
    rect(case, 1, 30, 22, 1, 5)
    put('LOFT_BOOKCASE', 11, 0, 0, case)

    # The small reference books by each window are a single bound set.
    books = image(40, 12, colors[0])
    for i, ink in enumerate((8, 10, 12, 7, 15, 11, 14, 8)):
        x = 5*i
        rect(books, x, 0, 4, 12, ink)
        rect(books, x, 0, 4, 1, 4)
        rect(books, x, 2, 4, 1, 13)
        rect(books, x+1, 4, 2, 2 + i%3, 5 if i%2 else 3)
        rect(books, x, 10, 4, 1, 2 if i%2 else 13)
    put('BINDINGS', 11, 24, 0, books)

    journal = image(40, 20, colors[7])
    rect(journal, 1, 2, 38, 17, 3)
    for x in (2, 20):
        rect(journal, x, 1, 17, 17, 5)
        rect(journal, x+1, 1, 15, 16, 6)
        for i, w in enumerate((8, 12, 10, 12, 11, 7, 9)):
            rect(journal, x+2, 3+2*i, w, 1, 11 if not i else 3)
    rect(journal, 18, 14, 1, 6, 11)
    put('JOURNAL', 11, 24, 12, journal)


def interior_finishes(put):
    """Cutaway elevations. Use narrow wood panels and the lab's orange trim."""
    inks = (0x523031, 0x7e4230, 0xa55934, 0xc77b44, 0xe69a53, 0xffc073,
            0xffd69b, 0xffe6bc, 0xfff0cb, 0x39546a, 0x398486, 0x7bb9b9,
            0xaeccd5, 0xd2e4e0, 0xf7f7e9, 0xf7763a)
    c = [((v >> 8) & 0xf800) | ((v >> 5) & 0x07c0) | ((v >> 2) & 0x3e) | 1 for v in inks]
    wood, lab = image(16, 32), image(16, 32)
    for y in range(32):
        for x in range(16):
            if y < 19:
                w = 8 if y < 11 else 7
                if y < 2 or y >= 17:
                    w -= 1
                if x in (0, 15):
                    w = 6
                if x == 0:
                    w = 3
            else:
                w = (4, 5, 1, 3, 4, 3, 2, 3, 3, 2, 1, 2, 0)[y-19]
                if y in (23, 24, 26, 27) and x in (2, 3, 4, 9, 10):
                    w += 1
            wood[y][x] = c[w]
            if y < 20:
                a = 14 if 2 <= y < 12 else 13
                if x == 0:
                    a = 12
            else:
                a = (12, 15, 5, 9, 11, 11, 11, 11, 11, 10, 9, 9)[y-20]
                if y in range(24, 29) and x == 1:
                    a = 12
            lab[y][x] = c[a]
    put('COTTAGE_WALL', 12, 0, 0, wood)
    put('RESEARCH_WALL', 12, 16, 0, lab)
    rug = image(32, 32, c[10])
    for y in range(32):
        for x in range(32):
            edge = min(x, 31-x, y, 31-y)
            if edge < 3:
                rug[y][x] = c[(1, 5, 9)[edge]]
    for x in (5, 10, 15, 20, 25):
        for y in (4, 27):
            rug[y][x] = rug[y][x+1] = c[8 if x%2 else 5]
    # The centre is a faint, woven island sun. No extra geometry.
    for y in range(8, 24):
        for x in range(9, 23):
            u, v = abs(x-15.5), abs(y-15.5)
            if 16 < u*u + v*v*.62 < 23 or min(u, v) < 1 and 4 < u+v < 8:
                rug[y][x] = c[11]
    put('WOVEN_RUG', 12, 32, 0, rug)


def home_furnishings(put):
    """Orthographic faces for the 3D furniture. One CI4 page per material family."""
    def palette(inks):
        return [((v >> 8) & 0xf800) | ((v >> 5) & 0x07c0) | ((v >> 2) & 0x3e) | 1 for v in inks]

    def rect(dst, x, y, w, h, ink):
        assert 0 <= x and x+w <= len(dst[0]) and 0 <= y and y+h <= len(dst)
        for row in dst[y:y+h]:
            row[x:x+w] = [c[ink]]*w

    # Varnished koa, pale cane and a sea-green woven runner.
    c = palette((0x46282a, 0x6e3725, 0x995132, 0xb7693b, 0xd58348, 0xe9a45f,
                 0xffc47a, 0xffde99, 0xffefc3, 0x235054, 0x247675, 0x429990,
                 0x86c9ad, 0xf9b739, 0xe26b32, 0x773e2c))
    top = image(32, 32, c[5])
    for y, row in enumerate(top):
        for x in range(32):
            edge = min(x, 31-x, y, 31-y)
            grain = ((x//6 + 3*y + x//13) % 19 == 0)
            ink = 5 + ((y//7) & 1) - grain
            if y in (5, 12, 19, 26):
                ink = 4
            if edge < 2:
                ink = (6 if x == 0 or y == 0 else 3) if edge == 0 else 4
            # Stop the runner a little short of the bevel on each end.
            if 11 <= x <= 20 and 0 < y < 31:
                ink = (9, 7, 10, 11, 11, 11, 11, 10, 7, 9)[x-11]
                if y in (2, 29):
                    ink = 8
                if y in (1, 30):
                    ink = 4 if x%2 else 7
                if x in range(13, 19):
                    d = abs(x-15.5)+min(abs(y-j) for j in (7, 16, 24))
                    if 1 < d < 2:
                        ink = 8
                    elif d < 1:
                        ink = 13
            row[x] = c[ink]
    put('TABLE_TOP', 3, 0, 0, top)
    drawer = image(32, 16, c[1])
    for y in (0, 5, 10):
        rect(drawer, 1, y, 30, 5, 2)
        rect(drawer, 2, y, 28, 4, 4)
        rect(drawer, 2, y, 28, 1, 6)
        rect(drawer, 2, y+1, 1, 3, 5)
        rect(drawer, 11, y+1, 10, 3, 1)
        rect(drawer, 12, y+1, 8, 1, 7)
        rect(drawer, 12, y+2, 8, 1, 13)
    put('DRAWERS', 3, 32, 0, drawer)
    seat = image(16, 16, c[3])
    for y in range(1, 15):
        for x in range(1, 15):
            edge = min(x, 15-x, y, 15-y)
            seat[y][x] = c[(5, 2, 6)[edge-1] if edge <= 3 else 7-((x//2+y//2) & 1)]
    put('CHAIR_SEAT', 3, 32, 16, seat)
    grain = image(16, 16, c[4])
    for y in range(16):
        for x in range(16):
            grain[y][x] = c[(4, 5, 5, 5, 4, 4, 5, 5)[(y+(x//8 if y>6 else 0))%8]]
    put('KOA', 3, 48, 16, grain)

    # A 64 by 32 enamel and steel page. The fridge occupies the full
    # height. Oven, cooktop, double doors and sink fit on the right.
    c = palette((0x192d40, 0x344c61, 0x577484, 0x79979e, 0xa2bcb8, 0xc5d7cd,
                 0xe0e6d7, 0xfff7df, 0xfffff3, 0x98512e, 0xd68043, 0xf1af5f,
                 0xffcf75, 0xca4432, 0x42a3a0, 0x347375))
    fridge = image(20, 32, c[2])
    for y,h in ((0,10),(11,19)):
        rect(fridge,0,y,20,h,5)
        rect(fridge,1,y,17,h-1,7)
        rect(fridge,1,y,1,h-1,8)
        rect(fridge,16,y+1,2,h-2,6)
        rect(fridge,1,y+h-1,17,1,4)
    # A scrap pinned up with a small red magnet and a maker's badge.
    rect(fridge,13,2,4,1,2)
    rect(fridge,9,14,6,6,5)
    rect(fridge,8,13,6,6,12)
    rect(fridge,9,15,4,1,10)
    rect(fridge,9,17,3,1,10)
    rect(fridge,10,12,2,2,13)
    for x in range(2,19,2):
        rect(fridge,x,30,1,2,1)
    put('FRIDGE', 4, 0, 0, fridge)
    oven = image(22,16,c[5])
    rect(oven,0,0,22,4,6)
    for x in (1,5,15,19):
        rect(oven,x,1,2,2,1)
    rect(oven,8,1,6,2,0)
    rect(oven,9,1,4,1,14)
    rect(oven,1,4,20,1,2)
    rect(oven,2,6,18,8,3)
    rect(oven,3,7,16,6,0)
    rect(oven,4,8,14,4,1)
    rect(oven,4,11,14,1,2)
    for j in range(4):
        rect(oven,7-j,8+j,2,1,3)
    rect(oven,0,15,22,1,1)
    put('STOVE',4,20,0,oven)
    iron = image(22,16,c[6])
    for y,row in enumerate(iron):
        for x in range(22):
            if x in (0,21) or y in (0,15):
                row[x]=c[4]
            for a in (5,16):
                for b in (4,11):
                    r=(x-a)**2+1.6*(y-b)**2
                    if r<16:
                        row[x]=c[0 if r>8 or r<4 or x==a else 3]
    put('HOB',4,20,16,iron)
    doors = image(22,16,c[9])
    for x in (0,11):
        rect(doors,x+1,1,10,13,11)
        rect(doors,x+2,2,8,11,10)
        for y in range(5,13,2):
            rect(doors,x+3,y,6,1,9)
    for x in (8,12):
        rect(doors,x,2,2,2,1)
    put('SINK',4,42,0,doors)
    bowl = image(22,16,c[5])
    for x,y,w,h,ink in ((1,1,20,14,7),(2,3,14,11,3),(3,4,12,9,1),
                        (4,5,10,7,2),(5,6,9,6,3),(6,7,7,4,4),(8,8,2,2,1)):
        rect(bowl,x,y,w,h,ink)
    for y in range(3,14,2):
        rect(bowl,17,y,3,1,4)
    put('BASIN',4,42,16,bowl)


def build_atlas(source, rooms, sprites):
    home = rooms['HOME_1F'].colors
    loft = rooms['HOME_2F'].colors
    lab = rooms['LAB'].colors
    cellar = rooms['LAB_B1'].colors
    atlas = Atlas()
    put = atlas.put

    glazes = room_finishes.ceramic
    put('TILE_FLOOR', 0, 0, 0, glazes(32,16,'879891 c0d2d0 f2e8d8 95bcca',checker=True))
    put('BLUE_CARPET', 0, 32, 0, crop(home, 160, 16))
    put('LAB_FLOOR', 0, 48, 0, glazes(16,16,'879891 b5cccf c0d2d0 6a99a8',accent=True))
    put('WOOD_WALL', 0, 0, 16, crop(loft, 16, 0))
    put('LAB_WALL', 0, 16, 16, crop(lab, 32, 0))
    put('POOL_FLOOR', 0, 32, 16, glazes(16,16,'6a99a8 95bcca b5cccf 6a99a8'))
    put('LAB_DARK', 0, 48, 16, crop(lab, 160, 16, 16, 8)*2)

    put('HOME_RUG', 1, 0, 0, crop(home, 32, 112, 32, 16))
    put('LAB_RUG', 1, 32, 0, crop(lab, 32, 112, 32, 16))
    put('STAIRS_UP', 1, 0, 16, crop(home, 176, 0))
    put('STAIRS_DOWN', 1, 16, 16, crop(loft, 112, 0))
    put('HATCH', 1, 32, 16, crop(lab, 0, 80))
    opened = rooms['LAB'].ts.render(0x1d)
    put('LADDER_DOWN', 1, 48, 16, crop(opened, 0, 16))

    put('PALM', 2, 0, 0, silhouette(crop(home, 0, 96, 16, 32), [16]*16+[10]*10+[8]*5+[0]))
    put('BED', 2, 16, 0, crop(loft, 0, 64, 16, 32))
    put('BOOKCASE', 2, 32, 0, crop(home, 80, 0, 16, 32))
    put('GREY_SHELF', 2, 48, 0, crop(loft, 80, 0, 16, 32))

    home_furnishings(put)

    put('HEALER', 5, 0, 0, crop(lab, 0, 16, 32, 32))
    put('LAB_PC', 5, 32, 0, crop(lab, 32, 16, 32, 16))
    put('BASEMENT_PC', 5, 32, 16, crop(cellar, 0, 16))
    put('BIN', 5, 48, 16, silhouette(crop(lab, 224, 16),
                                    [0, 4, 8, 10, 12, 12, 12, 12, 12, 12, 10, 10, 10, 10, 8, 6]))
    put('RADAR', 6, 0, 0, crop(lab, 64, 0, 32, 32))
    put('SERVER', 6, 32, 0, crop(lab, 96, 0, 16, 32))
    put('SERVER_ALT', 6, 48, 0, crop(lab, 112, 0, 16, 32))
    put('LAB_BOOKCASE', 7, 0, 0, crop(lab, 128, 0, 16, 32))
    put('PLANTER', 7, 16, 0, crop(lab, 0, 96, 16, 32))
    put('LAB_WINDOW', 7, 32, 0, crop(lab, 48, 0))
    put('NOTES', 7, 48, 0, crop(lab, 194, 82, 12, 12))
    put('POOL_STAIRS', 7, 32, 16, crop(lab, 144, 80))
    put('LADDER_UP', 7, 48, 16, crop(cellar, 0, 80))

    put('STARTER_COUNTER', 8, 0, 0, crop(lab, 176, 16, 48, 16))
    put('GS_COUNTER', 8, 0, 16, crop(cellar, 16, 16, 48, 16))
    put('POOL_EDGE', 8, 48, 0, crop(lab, 160, 128, 8, 8))
    put('POOL_WATER', 8, 48, 16, crop(lab, 176, 136, 16, 16))

    put('BALL', 9, 0, 0, sprites.get('POKE_BALL', 'POKE_BALL'))
    put('GS_BALL', 9, 16, 0, sprites.get('GS_BALL', 'YELLOW'))
    put('SEA_MAP', 9, 32, 0, sprites.get('POKEDEX', 'BROWN'))
    put('TOWN_MAP', 9, 48, 0, crop(loft, 96, 0, 16, 14))
    put('PIKACHU_DOLL', 9, 0, 16, sprites.get('PIKACHU', 'YELLOW'))
    put('EEVEE_DOLL', 9, 16, 16, sprites.get('EEVEE', 'BROWN'))
    put('GYARADOS_A', 9, 32, 16, sprites.get('GYARADOS', 'BLUE'))
    put('GYARADOS_B', 9, 48, 16, sprites.get('GYARADOS', 'BLUE', 1))

    put('COUNTER_EDGE', 10, 0, 0, crop(lab, 176, 32, 48, 6))
    # Preserve each sheet's dark outline and writing. Cut out the old
    # floor between them so the notes can sit anywhere on the new grid.
    src = crop(cellar, 64, 72, 32, 24)
    papers = image(32, 24)
    for left, right, top, bottom in ((0, 10, 1, 8), (0, 16, 11, 22), (16, 30, 1, 15)):
        for v in range(top, bottom):
            border = [u for u in range(left, right) if src[v][u] == 0x6b5b]
            a, b = min(border), max(border) + 1
            papers[v][a:b] = src[v][a:b]
    put('PAPERS', 10, 0, 8, papers)
    for row, (kind, name) in enumerate((('WATER', 'lab_water'), ('WATERLINE', 'wall_water'))):
        frames = (source / 'gfx/tilesets/lab' / (name + '.2bpp')).read_bytes()
        assert len(frames) == 64
        for frame, letter in enumerate('ABCD'):
            tile = decode_tile(frames[16*frame:16*frame+16], rooms['LAB'].ts.palette[3])
            put(kind + '_' + letter, 10, 32+8*frame, 8+8*row, tile)

    # A tread and its shadowed riser fit below the four waterline frames.
    # Reuse the two blues of PlayersHouse1F. The gold binding follows the
    # runner over the step nose, leaving exposed oak at either end.
    carpet = crop(home, 160, 16)
    step = image(32, 8)
    for y in range(8):
        for x in range(32):
            edge = min(x, 31-x)
            pixel = carpet[(2*y+(x//8)*2)%16][x%16]
            if y == 4:
                pixel = 0xbebf
            if y >= 5:
                pixel = (0x210f, 0x329b, 0x431f)[y-5]
            if edge < 4:
                pixel = (0xa30f, 0xd495, 0xd495, 0xd495, 0xfe23, 0x69c9, 0xa30f, 0xa30f)[y]
            elif edge in (4, 6):
                pixel = 0x210f
            elif edge == 5:
                pixel = 0xfe23 if y < 5 else 0xd495
            step[y][x] = pixel
    put('CARPET_TREAD', 10, 32, 24, step[:5])
    put('CARPET_RISER', 10, 32, 29, step[5:])

    study_details(put)
    interior_finishes(put)

    return atlas


def validate(source, rooms, banks):
    header = (BASE / 'src/indoors.h').read_text(encoding='utf-8')
    expected = set(re.findall(r'\bIT_(\w+)', header)) - {'COUNT'}
    assert len(banks) == int(re.search(r'INDOOR_BANKS = (\d+)', header)[1])
    keys = [key for bank in banks for key in bank.rects]
    assert len(keys) == len(set(keys)) and set(keys) == expected, expected ^ set(keys)
    for bank in banks:
        validate_bank(bank, header)


    # Guard against changes in either the source constants or C enum.
    constants = (source / 'constants/collision_constants.asm').read_text(encoding='utf-8')
    for key in SYMBOLS:
        num = re.search(r'DEF COLL_' + key + r'\s+EQU\s+\$([\da-f]+)', constants)[1]
        value = re.search(r'\bIN_' + key + r' = 0x([\da-f]+)', header)[1]
        assert int(num, 16) == int(value, 16)
    assert rooms['HOME_2F'].collision(3, 3) == 'FLOOR'
    assert rooms['HOME_2F'].collision(0, 4) == 'WALL'
    assert rooms['HOME_2F'].collision(6, 0) == 'TOWN_MAP'
    assert rooms['LAB'].collision(0, 5) == 'FLOOR'
    assert rooms['LAB'].ts.collisions[0x1d] == ['FLOOR', 'FLOOR', 'LADDER', 'FLOOR']
    # Buying the bed clears both southern cells along the east wall.
    shop = rooms['CURIO_SHOP']
    assert list(room_import.commands_change(shop.asm)) == [(8, 8, 0x54)]*2
    assert shop.ts.collisions[0x54] == ['FLOOR']*4
    assert [shop.collision(9, z) for z in (8, 9)] == ['WALL', 'WALL']
    for room in rooms.values():
        if room.key.startswith('RADIO_'):
            room_import.radio_paths(room, WALKABLE)
            continue
        for op in ('coord_event', 'warp_event'):
            for x, z, *_ in room.events[op]:
                assert room.collision(int(x), int(z)) in WALKABLE
        # Every trigger must still be connected to the entry before any
        # dynamic NPCs or scene-specific movement restrictions are applied.
        if not room.events['warp_event']:
            assert room.key == 'TIME_CAPSULE' and not room.events['coord_event']
            continue
        start = tuple(map(int, room.events['warp_event'][0][:2]))
        frontier, reached = [start], {start}
        while frontier:
            x, z = frontier.pop()
            # Gym stepping stones can jump one tile of water in the
            # indicated direction. Check the landing tile, not the gap.
            jumps = {'HOP_UP': (0, -2), 'HOP_DOWN': (0, 2),
                     'HOP_RIGHT': (2, 0), 'HOP_LEFT': (-2, 0)}
            moves = [(x-1, z), (x+1, z), (x, z-1), (x, z+1)]
            if room.collision(x, z) in jumps:
                dx, dz = jumps[room.collision(x, z)]
                moves.append((x+dx, z+dz))
            for a, b in moves:
                if not (0 <= a < room.w and 0 <= b < room.h) or (a, b) in reached:
                    continue
                if room.collision(a, b) in WALKABLE:
                    reached.add((a, b))
                    frontier.append((a, b))
        for op in ('coord_event', 'warp_event'):
            for x, z, *_ in room.events[op]:
                assert (int(x), int(z)) in reached, (room.key, op, x, z)


def validate_bank(atlas, header):
    assert len(atlas.pages) == int(re.search(r'INDOOR_PAGES = (\d+)', header)[1])
    blob = atlas.binary()
    assert len(blob) == len(atlas.pages)*1056 <= 16*1024
    # Check both nibble order and every transparent/opaque RGBA5551 value.
    for i, page in enumerate(atlas.pages):
        colors = [int.from_bytes(blob[j:j+2], 'big') for j in range(i*32, (i+1)*32, 2)]
        start = 32*len(atlas.pages) + i*1024
        pixels = [colors[n] for b in blob[start:start+1024] for n in (b >> 4, b & 15)]
        assert pixels == [pixel for row in page for pixel in row]
def c_source(rooms, banks):
    lines = ['// Generated by tools/indoors.py from IslandWalker map data.',
             '#include "indoors.h"', '#include <stddef.h>', '',
             'const IndoorTexture indoor_tex[IT_COUNT] = {']
    for bank in banks:
        for name, uv in bank.rects.items():
            lines.append(f'    [IT_{name}] = ' + '{' + ', '.join(map(str, uv)) + '},')
    lines += ['};', '', 'const HomeAppliance home_appliances[5] = {']
    names = ['OVEN', 'WASHER', 'FRIDGE', 'FAN', 'MOWER']
    for key in ('HOME_1F', 'CURIO_SHOP'):
        found = [(i+1, x, z, kind[13:]) for i, (x, z, kind, *_) in enumerate(
            rooms[key].events['object_event']) if kind.startswith('SPRITE_ROTOM_')]
        assert [kind for i, x, z, kind in found] == names
        if key == 'HOME_1F':
            lines += ['    {' + x + ', ' + z + '}, // ' + kind for i, x, z, kind in found]
        else:
            assert [i for i, x, z, kind in found] == list(range(2, 7))
    lines += ['};', ''] + room_import.emit(rooms)
    lines.append('''};

uint16_t indoor_map(int room) {
    return (unsigned)room < ROOM_COUNT ? rooms[room].map : 0;
}

int indoor_by_map(uint16_t map) {
    for (int i = 0; i < ROOM_COUNT; i++)
        if (rooms[i].map == map) return i;
    return ROOM_OUTSIDE;
}

const IndoorWarp *indoor_at(int room, int index) {
    if ((unsigned)room >= ROOM_COUNT || index < 1 || index > rooms[room].warp_count) return NULL;
    return &rooms[room].warps[index-1];
}

int indoor_width(int room) {
    return (unsigned)room < ROOM_COUNT ? rooms[room].width : 0;
}

int indoor_height(int room) {
    return (unsigned)room < ROOM_COUNT ? rooms[room].height : 0;
}

int indoor_chair(int room,int x,int z) {
    int left=dining_left(room);
    if(left>=0 && (z==3 || z==4)) {
        if(x==left)return 1;
        if(x==left+3)return -1;
    }
    switch(room) {
        case ROOM_TANGELO_NORTH_HOUSE:case ROOM_TANGELO_WEST_HOUSE:
        case ROOM_MANDARIN_HOUSE:case ROOM_CUT_MASTER_HOUSE:
            return x==7 && z==1?2:0;
        case ROOM_TANGELO_SOUTH_HOUSE:
            return (x==2 && z==2) || ((x==5 || x==6) && z==1)?2:0;
        case ROOM_TANGELO_CENTER:case ROOM_MIKAN_CENTER:case ROOM_ROUTE_52_CENTER:
        case ROOM_FUKUHARA_CENTER:case ROOM_NAVEL_CENTER:case ROOM_KINNOW_CENTER:
        case ROOM_MANDARIN_CENTER:case ROOM_SUNBURST_CENTER:
            if((x==0 || x==7) && (z==6 || z==7))return 1;
            return z==5 && (x==8 || x==9)?2:0;
        case ROOM_KINNOW_MAIL:return z==5 && (x==6 || x==7)?2:0;
        case ROOM_HANGAR:return z==5 && x>=4 && x<=7?2:0;
        case ROOM_POKECENTER_2F:
            return z==6 && x>=6 && x<=12 && x!=9?2:0;
        case ROOM_ROUTE_51_GATE_2F:case ROOM_ROUTE_52_GATE_2F:case ROOM_ROUTE_53_GATE_2F:
            if(z==7 && x>=4 && x<=7)return 2;
            if(z==8)return x==3?1:x==8?-1:0;
            return 0;
        case ROOM_NAVEL_LOWER:case ROOM_NAVEL_UPPER:
            return indoor_collision(room,x,z)==IN_UP_WALL?2:0;
        case ROOM_ROUTE_56_GATE:case ROOM_ROUTE_59_GATE:
            if(x==2 && z>=6 && z<=8)return 1;
            return x==8 && z==10?-1:0;
        case ROOM_ROUTE_57_GATE:case ROOM_ROUTE_58_GATE:
            if(x==3 && (z==3 || z==4))return -1;
            return z==9 && x>=4 && x<=7?2:0;
        case ROOM_ROUTE_51_GATE:case ROOM_ROUTE_53_GATE:
            return z==9 && x>=4 && x<=7?2:0;
        default:return 0;
    }
}

int indoor_collision(int room, int x, int z) {
    if ((unsigned)room >= ROOM_COUNT) return IN_WALL;
    const Layout *layout = &rooms[room];
    if ((unsigned)x >= layout->width || (unsigned)z >= layout->height) return IN_WALL;
    return layout->cells[x + layout->width*z];
}

int radio_collision(int room,int x,int z,unsigned layout) {
    if(room==ROOM_RADIO_LOBBY && x==11 && z==10 && (layout&RADIO_STAIRS))return IN_STAIRCASE;
    if(room==ROOM_RADIO_B1 && x==32 && z==31 && (layout&RADIO_PANEL))return IN_WARP_PANEL;
    return indoor_collision(room,x,z);
}

bool indoor_walkable(int room, int x, int z) {
    if(room==ROOM_CURIO_SHOP && x==9 && (z==8 || z==9))return true;
    switch (radio_collision(room,x,z,RADIO_STAIRS|RADIO_PANEL)) {
        case IN_FLOOR: case IN_WARP_CARPET_DOWN: case IN_STAIRCASE: case IN_LADDER:
        case IN_DOOR: case IN_WARP_CARPET_LEFT: case IN_WARP_CARPET_RIGHT:
        case IN_WARP_PANEL: case IN_HOP_RIGHT: case IN_HOP_LEFT:
        case IN_HOP_UP: case IN_HOP_DOWN: case IN_UP_WALL:
        case IN_STOP_SPIN: case IN_SPIN_UP: case IN_SPIN_DOWN:
        case IN_SPIN_LEFT: case IN_SPIN_RIGHT:
            return true;
        default:
            return false;
    }
}

const IndoorWarp *indoor_warp(int room, int x, int z) {
    if ((unsigned)room >= ROOM_COUNT) return NULL;
    const Layout *layout = &rooms[room];
    for (int i = 0; i < layout->warp_count; i++) {
        const IndoorWarp *w = &layout->warps[i];
        if (w->x == x && w->z == z) return w;
    }
    return NULL;
}
''')
    return '\n'.join(lines).encode()


def notes(rooms, atlas, revision):
    lines = ['IslandWalker indoor references', revision, '',
             'The grid uses zero-based (x,z) source tiles. Each tile spans 16 native pixels.',
             'Preview PNGs are at 3x. Files ending in -objects add the first-visit sprites.',
             'The unmarked images show only the map and its initial decoration callbacks.',
             'A randomly turning sprite faces the camera in this still. The player is omitted.',
             '',
             'Home starts upstairs at (3,3) with a Feathery Bed and Town Map. Room upgrades',
             'and dolls begin inactive. Downstairs Mom changes palette for Orange.',
             'The 1F arrival checks are (10,4) and (11,4). Stools are walkable.',
             'Solid characters and visible objects are the responsibility of scene control.',
             '',
             'The lab offers the beach walk at (6,2) and (6,3). The (9,5) trigger guards',
             'the stairs to the pool. The basement warp at (0,5) is inactive while covered.',
             'Opening the door changes the block at (0,4) from $1c to $1d, leaving the',
             'area walkable and replacing just (0,5) with a ladder. The B1 return guards',
             'are (2,3) and (1,2). The pool edge is a counter for talking to Gyarados.',
             'Warp indices are one-based on the destination. Carpets activate facing south.',
             '', '   '.join(v + ' ' + k for k, v in SYMBOLS.items())]
    for r in rooms.values():
        lines += ['', r.name + f' ({r.w} by {r.h})', '    ' + ''.join(str(i%10) for i in range(r.w))]
        for z, row in enumerate(r.cells):
            lines.append(f'{z:2}  ' + ''.join(SYMBOLS[c] for c in row))
        for op, events in r.events.items():
            for row in events:
                x, z = row[:2]
                if op == 'object_event':
                    desc = ' '.join((row[2], row[-2], row[-1]))
                else:
                    desc = ' '.join(row[2:])
                lines.append(f'  {op:<14} ({int(x):2},{int(z):2})  {desc}')
    lines += ['', 'Atlas rectangles in pixels', '', 'Material                   Page   U   V   W   H']
    for name, uv in sorted(atlas.rects.items(), key=lambda item: item[1][:3]):
        lines.append(f'IT_{name:<25}' + ''.join(f'{n:4}' for n in uv))
    return '\n'.join(lines) + '\n'


def previews(rooms, sprites, atlas, revision):
    PREVIEW.mkdir(parents=True, exist_ok=True)
    for r in rooms.values():
        png(PREVIEW / (r.name + '.png'), r.colors, 3)
        if r.key not in room_import.ISLANDS:
            png(PREVIEW / (r.name + '-objects.png'), sprites.scene(r), 3)
    lab = rooms['LAB']
    opened = [row.copy() for row in lab.colors]
    blit(opened, lab.ts.render(0x1d), 0, 64)
    png(PREVIEW / 'IvysLab-open.png', opened, 3)
    png(PREVIEW / 'atlas.png', atlas.sheet(), 5)
    (PREVIEW / 'notes.txt').write_bytes(notes(rooms, atlas, revision).encode())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', nargs='?', type=Path, default=Path.home() / 'IslandWalker')
    parser.add_argument('--check', action='store_true', help='Compare generated assets without writing')
    parser.add_argument('--sprite-source', type=Path, help='Built IslandWalker checkout to supply 2bpp sprite files for a maps-only source')
    parser.add_argument('--no-previews', action='store_true', help='Only update the packed room assets')
    args = parser.parse_args()
    root = args.source
    revision = (subprocess.check_output(['git', '-C', root, 'rev-parse', 'HEAD'], text=True).strip()
                if (root / '.git').exists() else 'map data')
    rooms = load_rooms(root)
    sprites = Sprites(args.sprite_source or root)
    atlas = build_atlas(root, rooms, sprites)
    islands = Atlas()
    room_import.materials(rooms, islands, crop, root)
    workshops = Atlas()
    indoor_workshops.materials(rooms, workshops, islands, crop)
    # Curio deliveries keep the same faces downstairs and in the shop.
    atlas.pages[13] = workshops.pages[13]
    # Keep common timber once with the other permanent field materials.
    # The three streamed banks must fit alongside the largest battle loans.
    timber=Atlas(1)
    timber.put('ASH', 0, 0, 0, room_finishes.planks())
    assert len(timber.binary()) == 1056
    banks = (atlas, islands, workshops)
    validate(root, rooms, banks)
    for path, data in ((BASE / 'src/indoors.c', c_source(rooms, banks)),
                       (BASE / 'art/floor.ci4', timber.binary()),
                       (ART, b''.join(bank.binary() for bank in banks))):
        if args.check:
            if path.read_bytes() != data:
                raise SystemExit('Source mismatch in ' + str(path))
        else:
            path.write_bytes(data)
    if not args.check and not args.no_previews:
        previews(rooms, sprites, atlas, revision)
        png(PREVIEW / 'islands.png', islands.sheet(), 5)
        png(PREVIEW / 'workshops.png', workshops.sheet(), 5)
        print('Room previews in', PREVIEW)
    layouts=(*rooms.values(),*kinnow_rooms.layouts(rooms))
    print(len(layouts)+1, 'rooms,', sum(r.w*r.h for r in layouts)+14*8, 'movement tiles,',
          1+sum(len(bank.rects) for bank in banks), 'texture regions,',
          len(timber.binary())+sum(len(bank.binary()) for bank in banks), 'atlas bytes')
