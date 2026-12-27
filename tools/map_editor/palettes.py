"""Export the editor's 16 x 16 metatile sheets from an IslandWalker GBC tree.

    python3 -B tools/map_editor/palettes.py ~/IslandWalker [--check]

Use the built GBC graphics (.2bpp). No N64 build, imaging library or emulator
is needed. Each map key in tiles/index.json selects a relative PNG filename.
The 32 px square at (byte % 16, byte // 16) is that block, with transparent
cells for absent blocks. A movement tile is one 16 px quadrant.
"""
import argparse
import json
import re
import sys
import zlib
from pathlib import Path
from struct import pack

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import archipelago


def colors(gfx, name):
    """Flatten RGB macro arguments, including palettes stored one color per line."""
    numbers = []
    for row in (gfx / (name + '.pal')).read_text(encoding='utf-8-sig').splitlines():
        command = row.partition(';')[0].split(None, 1)
        if command[:1] == ['RGB']:
            numbers.extend(int(i) for i in command[1].split(','))
    if not numbers or len(numbers) % 3 or min(numbers) < 0 or max(numbers) > 31:
        raise ValueError(f'Bad RGB values in {name}.pal')
    # OldSeaMap's RGB5C expansion.
    return bytes(n * 33 // 4 for n in numbers)


def palette(root, name, key, group, header):
    gfx = root / 'gfx/tilesets'
    if name in ('crystal_cave', 'mt_navel_ice', 'navel_gym'):
        return colors(gfx, name)
    # engine/overworld/fukuhara_blood_moon.asm forces the event palettes
    # in the past even when the present-day event flag is clear.
    if key == 'FUKUHARA_2F_PAST':
        return colors(gfx, 'fukuhara_blood_moon')
    # Noon, clear weather. A few underground maps and the past force the
    # night palette even by day. Show terrain under the clearable fog.
    phase = 2 if header[6] == 'PALETTE_NITE' else 1
    outdoor = header[2] in ('TOWN', 'ROUTE')
    if key in ('NAVEL', 'ROUTE58_EAST'):
        # Seven outdoor lighting phases, starting with dawn and morning.
        ink = bytearray(colors(gfx, 'navel_island')[192:288])
    elif key == 'FUKUHARA_PAST':
        ink = bytearray(colors(gfx, 'fukuhara_blood_moon_night'))
    else:
        rows = 'OutdoorColors' if outdoor else 'DungeonColors'
        table = (root / 'data/maps/environment_colors.asm').read_text(encoding='utf-8')
        indices = re.findall(r'(?m)^\s*db\s+([^;\n]+)', table.split('.'+rows+':', 1)[1])[phase]
        base = colors(gfx, 'bg_tiles')
        ink = bytearray()
        for id_ in re.findall(r'\$([\da-f]+)', indices, re.I):
            at = 12 * int(id_, 16)
            ink += base[at:at+12]
    if name == 'kinnow_city':
        # The engine replaces all four roof colors with glass and concrete.
        ink[72:84] = colors(gfx, name)[24:36]
    elif outdoor:
        # Each group stores two colors for day, night and evening respectively.
        start = group*18 + (6 if phase == 2 else 0)
        ink[75:81] = colors(gfx, 'roofs')[start:start+6]
    return bytes(ink)


def roof_name(root, group):
    text = (root / 'data/maps/roofs.asm').read_text(encoding='utf-8')
    table, files = text.split('MapGroupRoofs:', 1)[1].split('\nRoofs:', 1)
    names = re.findall(r'(?m)^\s*const\s+(\w+)', text)
    chosen = re.findall(r'(?m)^\s*db\s+([-\w]+)', table)[group]
    if chosen != '-1':
        return re.findall(r'INCBIN\s+"([^"]+)"', files)[names.index(chosen)]


def graphics(root, name, group):
    """Restore the roof swap and freeze the shore, rail and plant animations."""
    gfx = root / 'gfx/tilesets'
    data = bytearray((gfx / (name + '.2bpp')).read_bytes())

    def replace(slot, raw, n):
        if len(raw) != n*16 or (slot+n)*16 > len(data):
            raise ValueError(f'Invalid {name} animation at {slot:02x}')
        data[slot*16:(slot+n)*16] = raw

    if name in ('valencia_mandarin_north', 'mikan_island'):
        roof = roof_name(root, group)
        if roof:
            replace(0x0a, (root / roof).read_bytes(), 9)
    if name in ('mt_navel_ice', 'navel_gym'):
        return data

    # The third two-tile frame matches the N64 project's coastal water.
    # Slot numbers come from engine/tilesets/tileset_anims.asm.
    waves = {0x16:'rse', 0x26:'dive'}
    if name != 'crystal_cave':
        waves.update({0x06:'shore', 0x29:'rocktops', 0x39:'rockleft', 0x49:'rockright',
                      0x58:'rockbotleft', 0x5a:'rockbotright'})
        for slot, side in ((0x14, 'top'), (0x24, 'bottom')):
            replace(slot, (gfx / 'whirlpool' / (side+'.2bpp')).read_bytes()[64:96], 2)
        if name != 'cave_1':
            replace(3, (gfx / 'flower/cgb_1.2bpp').read_bytes(), 1)
        if name == 'mikan_island':
            replace(0x2c, (gfx / 'steam/2.2bpp').read_bytes(), 1)
            replace(0x3f, (gfx / 'steam/4.2bpp').read_bytes(), 1)
        else:
            scroll = 0x7e if name == 'cave_1' else 0x13
            raw = data[16*scroll:16*(scroll+1)]
            replace(scroll, raw[-4:]+raw[:-4], 1)
    if name in ('kinnow', 'kinnow_city', 'navel'):
        waves.update({0x34:'rail_top', 0x44:'rail_bottom',
                      0x5e:'rail_top_open', 0x4e:'rail_bottom_open'})
    for slot, tile in waves.items():
        replace(slot, (gfx / 'water' / (tile+'.2bpp')).read_bytes()[64:96], 2)
    return data


def decode(root, name, group):
    """Decode 4 by 4 GBC tiles per block. Palette index zero is reserved for holes."""
    data = graphics(root, name, group)
    lookup = root / 'data/tilesets'
    ids = (lookup / (name+'_metatiles.bin')).read_bytes()
    attrs = (lookup / (name+'_attributes.bin')).read_bytes()
    if len(ids) != len(attrs) or len(ids) % 16 or not 0 < len(ids) <= 4096:
        raise ValueError(f'Invalid metatile or attribute count for {name}')
    cache = {}
    blocks = {}
    for pos, (tile, attr) in enumerate(zip(ids, attrs)):
        key = (tile, attr)
        if key not in cache:
            # File order is vTiles2, vTiles5, vTiles4. High indices in
            # bank one continue into the third region on Kinnow City.
            i = tile + (128 if attr & 8 else 256 if tile >= 128 else 0)
            raw = data[16*i:16*(i+1)]
            if len(raw) != 16:
                raise ValueError(f'{name} block {pos//16:#04x} needs tile {i:#05x}')
            pixels = []
            for y in range(8):
                row = (7-y if attr & 64 else y)*2
                lo, hi = raw[row:row+2]
                order = range(8) if attr & 32 else range(7, -1, -1)
                start = 1 + (attr & 7)*4
                pixels.append(bytes(start + ((lo >> b) & 1) + 2*((hi >> b) & 1)
                                    for b in order))
            cache[key] = tuple(pixels)
        blocks.setdefault(pos//16, []).append(cache[key])
    return blocks


def png(blocks, ink):
    if len(ink) != 96:
        raise ValueError('A GBC map must have eight palettes of four colors')
    rows = [bytearray(513) for _ in range(512)]
    for block, tiles in blocks.items():
        if len(tiles) != 16 or not 0 <= block < 256:
            raise ValueError(f'Malformed block {block}')
        for i, tile in enumerate(tiles):
            x = 1 + (block % 16)*32 + (i % 4)*8
            y = (block//16)*32 + (i//4)*8
            for dy, line in enumerate(tile):
                rows[y+dy][x:x+8] = line

    def chunk(kind, content):
        return pack('>I', len(content)) + kind + content + pack('>I', zlib.crc32(kind+content))

    return (b'\x89PNG\r\n\x1a\n'
            + chunk(b'IHDR', pack('>IIBBBBB', 512, 512, 8, 3, 0, 0, 0))
            + chunk(b'PLTE', bytes(3)+ink) + chunk(b'tRNS', b'\0')
            + chunk(b'IDAT', zlib.compress(b''.join(rows), 9)) + chunk(b'IEND', b''))


def city_blocks(tiles, rules):
    """Kinnow's N64 lots assign block IDs from the four movement squares.

    Use pavement, office windows, water, trees, exits and doors from the
    source city at their actual positions in each newly assigned block.
    The contiguous rows of trees are two movement squares tall.
    """
    source = {'FLOOR': 0x3c, 'WALL': 0x65, 'WATER': 0x10, 'HEADBUTT_TREE': 0x02,
              'WARP_CARPET_RIGHT': 0xda, 'DOOR': 0x87}
    out = {}
    for block, cells in rules.items():
        parts = []
        for i in range(16):
            q = (i//8)*2 + (i%4)//2
            kind = cells[q]
            sheet, at = source[kind], i
            # The shop and the single shrub are at bottom right in the GBC art.
            if kind == 'DOOR' or (kind == 'HEADBUTT_TREE' and cells[q ^ 2] != kind):
                if kind == 'HEADBUTT_TREE':
                    sheet = 0x3e
                at = 10 + (i//4 % 2)*4 + i%2
            parts.append(tiles[sheet][at])
        out[block] = parts
    return out


def generate(root):
    ids, maps = archipelago.manifest(root)
    headers = {row[0]:row for row in archipelago.commands(root, 'data/maps/maps.asm', 'map')}
    sheets, variants, index = {}, {}, {}
    for region in archipelago.AREAS:
        layout = archipelago.Layout(root, region, ids, maps)
        name, group, key = layout.tileset, layout.id >> 8, region.key
        header = headers[region.name]
        ink = palette(root, name, key, group, header)
        suffix = ''
        if name == 'valencia_mandarin_north':
            suffix = f'_g{group:02}'
        elif key == 'ROUTE58_EAST':
            suffix = '_snow'
        elif key == 'FUKUHARA_2F_PAST':
            suffix = '_blood_moon'
        elif name in ('kinnow', 'cave_1') and header[6] == 'PALETTE_NITE':
            suffix = '_nite'
        filename = name + suffix + '.png'
        if filename not in sheets:
            blocks = decode(root, name, group)
            if key == 'KINNOW':
                blocks = city_blocks(blocks, layout.rules)
            sheets[filename] = png(blocks, ink)
            variants[filename] = ink, blocks.keys()
        expected, supported = variants[filename]
        if expected != ink:
            raise ValueError(f'{key} requires a different palette in {filename}')
        missing = set(layout.data) - supported
        if missing:
            raise ValueError(f'{key} needs absent blocks {sorted(missing)}')
        index[key] = filename
    return sheets, index


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', nargs='?', type=Path, default=Path.home()/'IslandWalker')
    parser.add_argument('--check', action='store_true', help='compare without writing files')
    args = parser.parse_args()
    sheets, index = generate(args.source.expanduser())
    target = HERE / 'tiles'
    files = {**sheets, 'index.json':(json.dumps(index, indent=2)+'\n').encode()}
    if args.check:
        stale = [name for name, data in files.items()
                 if not (target/name).is_file() or (target/name).read_bytes() != data]
        if stale:
            parser.error('Missing or stale editor tiles: ' + ', '.join(stale))
    else:
        target.mkdir(exist_ok=True)
        for name, data in files.items():
            (target/name).write_bytes(data)
    print(f'{"Checked" if args.check else "Exported"} {len(sheets)} sheets for {len(index)} maps')


if __name__ == '__main__':
    main()
