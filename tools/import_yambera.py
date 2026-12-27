"""Refresh the standalone town from an Island Walker GBC checkout.

Only this authoring step needs the checkout. The generated collision tables, dialogue and event paths
are versioned so the field test works directly in an ordinary build.
"""
import argparse
from pathlib import Path

from archipelago import commands, manifest
from world.yambera_events import export_events

TILES = {
    'HEADBUTT_TREE': 'T', 'FLOOR': '.', 'ROCK': 'M', 'WALL': '#',
    'GRASS_FLOOR': 'g', 'TALL_GRASS': 'w', 'POND_WATER': '~', 'DYNA_TREE': 'Y',
    'CAVE': 'C', 'ROCK_CLIMB': 'R', 'HOP_DOWN': 'v', 'UP_WALL': 'u',
    'DOWN_WALL': 'd', 'DOOR': 'D', 'CUT_TREE': 'x', 'STAIRCASE': 'S',
    'WARP_CARPET_DOWN': 'E', 'TV': 'V', 'BOOKSHELF': 'B'
}


def read(gb, name):
    ids, maps = manifest(gb)
    key, sheet = maps[name]
    _, w, h = ids[key]
    blocks = (gb / 'maps' / (name + '.ablk')).read_bytes()
    rules = list(commands(gb, f'data/tilesets/{sheet}_collision.asm', 'tilecoll'))
    assert w * h == len(blocks)
    rows = [''.join(TILES[rules[blocks[(z // 2) * w + x // 2]][(z % 2) * 2 + x % 2]]
                    for x in range(w * 2)) for z in range(h * 2)]
    return blocks, rows


def planting(gb, blocks, rows):
    """Locate tree roots from the GBC artwork, keeping collision independent."""
    art = (gb / 'data/tilesets/yambera_metatiles.bin').read_bytes()
    trees = []
    covered = set()
    roof = set()
    for k, block in enumerate(blocks):
        x, z = k % 30 * 2, k // 30 * 2
        ink = art[16*block:16*block+16]
        # The corner of a canopy printed over the gable isn't a trunk.
        if block in (0x09, 0x0a, 0x1c):
            roof.add((x + (block == 0x0a), z))
            continue
        # Either a visible root or a broad canopy continuing to the south.
        if (rows[z][x] == 'T' and
                ink[12:] in (bytes.fromhex('1e1f2021'), bytes.fromhex('08091819'))):
            trees.append((2*x+2, 2*z+2, 0))
            covered.update((x+a, z+b) for a in (0, 1) for b in (0, 1))
            continue
        # A 16px garden crown has a pair of leaf tiles on its lower edge.
        # Stacked crowns overlap by one movement square. At the arbor the
        # last half is a continuation over a post, with no root below.
        for a in (0, 1):
            for b in (0, 1):
                ix, iz = x+a, z+b
                offset = b*8 + a*2
                if rows[iz][ix] != 'T' or ink[offset+4:offset+6] != b'\x28\x2b':
                    continue
                if iz+1 >= len(rows) or rows[iz+1][ix] != 'T':
                    continue
                trees.append((2*ix+1, 2*iz+2, 1))
                covered.update(((ix, iz), (ix, iz+1)))
    solid = {(x, z) for z, row in enumerate(rows) for x, c in enumerate(row) if c == 'T'}
    assert covered == solid - roof and roof <= solid, 'Check the Yambera tree artwork'
    assert len(set(trees)) == len(trees)
    return trees


def mountain(blocks, rows):
    # ROCK is land in IslandWalker. Only the component beyond the climb
    # can be reached. The others are the tops of the enclosing mountains.
    face, = [(x, z) for z, row in enumerate(rows) for x, tile in enumerate(row) if tile == 'R']
    assert face == (32, 5)
    start = face[0], face[1]-1
    trail, todo = {start}, [start]
    for x, z in todo:
        for i, j in ((x-1,z), (x+1,z), (x,z-1), (x,z+1)):
            if not (0 <= i < 60 and 0 <= j < 60):
                continue
            if (i,j) not in trail and rows[j][i] in 'MC':
                trail.add((i,j))
                todo.append((i,j))
    assert len(trail) == 34 and (50,7) in trail and (26,5) not in trail
    assert all(30 <= x < 55 and 4 <= z <= 14 for x, z in trail)
    masks = [sum(1 << (x-30) for x, z in trail if z == j) for j in range(4,15)]
    lines = ['// Eastward trail from the Rock Climb landing at (32,4).',
             'static const uint32_t yam_path[11]={',
             '    ' + ','.join(f'0x{mask:08x}' for mask in masks) + ',', '};']

    def rock(i, j):
        tile = blocks[max(0, j//2)*30 + min(29, i//2)]
        return tile == 0x2a or 0x40 <= tile <= 0x4f and tile != 0x4b

    # A shared vertex every two field units. All four corners of a
    # tread lie on one gentle grade. The outer faces meet the valley
    # at the exact lower edge, including the inlet and both cave mouths.
    lines += ['// Extra height in sixteenths above the valley, starting at column 24.',
              'static const uint16_t yam_heights[17][37]={']
    for z in range(17):
        row = []
        for x in range(24, 61):
            neighbors = [(i,j) for j in (z-1,z) for i in (x-1,x)]
            altitude = 0
            if any(p in trail for p in neighbors):
                altitude = 85 + (x-32)*3 - (z-5)*2
            elif all(rock(i,j) for i,j in neighbors):
                # Exposed crags at the back of the shelf. Group the
                # peaks by spur, with smaller changes inside a spur.
                depth = min(6, min(max(abs(i-x+.5),abs(j-z+.5))
                                   for i, j in trail))
                crest = (x//3 * 137 + z//4 * 47) % 41
                chip = (x*733 + z*457 + z*x*201) % 17
                altitude = 145 + int(depth*12) + crest + chip
                # The west end recedes into woods behind the low cave.
                if x < 30:
                    altitude = min(altitude, 64 + 27*(x-24) + chip)
                if z >= 14:
                    altitude = max(0, altitude - (z-14)*39)
            row.append(altitude)
        if z == 16:
            for i in range(1, 36, 2):
                row[i] = (row[i-1]+row[i+1])//2
        lines.append('    {' + ','.join(map(str, row)) + '},')
    return lines + ['};']


def export(gb):
    blocks, rows = read(gb, 'Yambera')
    assert len(blocks) == 900 and len(rows) == len(rows[0]) == 60
    lines = ['// Generated by tools/import_yambera.py. Two field units per GBC step.',
             'static const uint8_t yam_blocks[30][30]={']
    for i in range(0, len(blocks), 30):
        lines.append('    {' + ','.join(f'0x{b:02x}' for b in blocks[i:i+30]) + '},')
    lines.append('};')
    for name, cells in [('field', rows), ('ground', read(gb, 'YamberaEmilyHouse1F')[1]),
                        ('upper', read(gb, 'YamberaEmilyHouse2F')[1])]:
        if name != 'field':
            floor = '1F' if name == 'ground' else '2F'
            assert cells == read(gb, 'YamberaRalphHouse' + floor)[1]
        lines.append(f'static const char yam_{name}[{len(cells)}][{len(cells[0]) + 1}]={{')
        lines.extend(f'    "{row}",' for row in cells)
        lines.append('};')
    trees = planting(gb, blocks, rows)
    lines += ['// Trunk centres, sorted by row. The third byte marks a narrow crown.',
              'const YamPlant yam_plantings[]={']
    trees.sort(key=lambda p: (p[1], p[0]))
    for i in range(0, len(trees), 8):
        lines.append('    ' + ''.join('{%d,%d,%d},' % p for p in trees[i:i+8]))
    lines += ['};', 'const int yam_tree_count=sizeof(yam_plantings)/sizeof(*yam_plantings);']
    lines.extend(mountain(blocks, rows))
    return '\n'.join(lines) + '\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    for name, generate in [('yambera_data.inc', export), ('yambera_events.inc', export_events)]:
        dst = Path(__file__).resolve().parents[1] / 'src' / name
        data = generate(args.source)
        if args.check:
            if dst.read_text(encoding='utf-8') != data:
                raise SystemExit(f'{dst} differs from the supplied GBC map')
        else:
            dst.write_bytes(data.encode('utf-8'))
