"""Movement grid, source map IDs and warp links for the islands through Moro."""
import re
from . import eastern_maps
from . import kinnow_rooms
from . import room_finishes

# Ordered to agree with enum IndoorRoom. IDs in this list are local to the
# renderer. The stable map ID for a save or an event comes from map_constants.
ISLANDS = {
    'POKECENTER_2F': 'Pokecenter2F',
    'TRADE_CENTER': 'TradeCenter',
    'COLOSSEUM': 'Colosseum',
    'TIME_CAPSULE': 'TimeCapsule',
    'TANGELO_NORTH_HOUSE': 'TangeloIslandNorthHouse',
    'TANGELO_EAST_HOUSE': 'TangeloIslandEastHouse',
    'TANGELO_WEST_HOUSE': 'TangeloIslandWestHouse',
    'TANGELO_SOUTH_HOUSE': 'TangeloIslandSouthHouse',
    'TANGELO_CENTER': 'TangeloIslandPokecenter1F',
    'TANGELO_MART': 'TangeloIslandPokemart',
    'ROUTE_51_GATE': 'TangeloJungleRoute51Gate',
    'ROUTE_51_GATE_2F': 'TangeloJungleRoute51Gate2F',
    'ROUTE_52_GATE': 'TangeloJungleRoute52Gate',
    'ROUTE_52_GATE_2F': 'TangeloJungleRoute52Gate2F',
    'JUNGLE_HOUSE': 'TangeloJungleHouse',
    'ROUTE_52_CENTER': 'Route52Pokecenter1F',
    'MIKAN_CENTER': 'MikanIslandPokecenter1F',
    'MIKAN_MART': 'MikanIslandPokemart',
    'MIKAN_HOUSE': 'MikanIslandHouse',
    'BERRY_MASTER_HOUSE': 'MikanIslandBerryMasterHouse',
    'MIKAN_GYM': 'MikanGym',
    'RANCH_BARN': 'MikanRanchBarn',
    'RANCH_HOUSE': 'MikanRanchHouse',
    'ARIAS_HOUSE': 'AriasHouse',
    'THICKET_HOUSE': 'MikanThicketHouse',
    'CISSYS_HOUSE': 'CissysHouse',
    'ROUTE_53_GATE': 'MikanIslandRoute53Gate1F',
    'ROUTE_53_GATE_2F': 'MikanIslandRoute53Gate2F',
    'ABANDONED_HOUSE': 'AbandonedHouse',
    'MANDARIN_HOUSE': 'MandarinNorthHouse',
    'CUT_MASTER_HOUSE': 'MandarinNorthCutMasterHouse',
    'NAME_RATER_HOUSE': 'MandarinNorthNameRaterHouse',
    'MANDARIN_CENTER': 'MandarinNorthPokecenter1F',
    'MANDARIN_MART': 'MandarinNorthPokemart',
    'RADIO_B1': 'RaticateRadioB1F',
    'RADIO_B2': 'RaticateRadioB2F',
    'RADIO_LOBBY': 'RaticateRadioLobby',
    'MILLSWEET_LAB': 'MillsweetLab',
    'MAGIKARP_HOUSE': 'MillsweetMagikarpHouse',
    'SUNBURST_CENTER': 'SunburstIslandPokecenter1F',
    'MATEOS_HOUSE': 'MateosHouse',
    'GLASSBLOWERS_HOUSE_1': 'GlassBlowersHouse1',
    'GLASSBLOWERS_HOUSE_2': 'GlassBlowersHouse2',
    'CURIO_SHOP': 'CurioShop',
    'SUNBURST_HOUSE': 'SunburstHouse',
    'ROUTE_55_MANIACS_HOUSE': 'Route55ManiacsHouse',
    'PINKAN_HOUSE': 'PinkanHouse',
}


def map_codes(source):
    constants = (source / 'constants/map_constants.asm').read_text()
    codes = {}
    group = 0
    for line in constants.splitlines():
        command = line.partition(';')[0].strip().split(None, 1)
        if len(command) != 2:
            continue
        if command[0] == 'newgroup':
            group += 1
            number = 0
        elif command[0] == 'map_const':
            number += 1
            symbol = command[1].split(',')[0].strip()
            assert 1 <= number < 255 and symbol not in codes
            codes[symbol] = group * 256 + number
    return codes


def extend(source, rooms):
    codes = map_codes(source)
    symbols = {s.replace('_', '').lower(): s for s in codes}
    for key, name in ISLANDS.items():
        rooms[key] = (name, symbols[name.lower()])
    # Radio is a dungeon on the GBC, but uses the same room-scale cells
    # as the interiors. Crystal Cave's gate and underwater level are fields.
    expected = []
    for line in (source / 'data/maps/maps.asm').read_text().splitlines():
        fields = re.match(r'\s*map\s+(\w+),\s*\w+,\s*(\w+),', line)
        if not fields:
            continue
        if fields[1] == 'Route56West':
            break
        if fields[1].startswith('CrystalCave'):
            continue
        if fields[2] in ('INDOOR', 'GATE') or fields[1].startswith('RaticateRadio'):
            expected.append(fields[1])
    assert expected == [v[0] for k,v in rooms.items() if k not in eastern_maps.ROOMS]
    for key,name in eastern_maps.ROOMS.items():
        rooms[key]=(name,symbols[name.lower()])
    return codes


# Trigger a new direction at each arrow, including arrows reached while
# already moving. Plain ground keeps the momentum until a brake or wall.
SPIN = {'SPIN_LEFT': (-1, 0), 'SPIN_RIGHT': (1, 0), 'SPIN_UP': (0, -1), 'SPIN_DOWN': (0, 1)}


def radio_paths(room, walkable):
    warps = room.events['warp_event']
    locations = [(int(x), int(z)) for x, z, *_ in warps]
    links = {locations[i]: locations[int(n)-1] for i, (_, _, dest, n) in enumerate(warps)
             if dest == room.symbol}
    assert all(links[v] == k for k, v in links.items())
    # Validate every cell modified by changeblock, including the two
    # visually different machine covers that have identical collisions.
    changes = {}
    for x, z, code in commands_change(room.asm):
        cells = room.ts.collisions[code]
        for i, value in enumerate(cells):
            cell = x+i%2, z+i//2
            if room.collision(*cell) != value:
                changes[cell] = value
    expected = {'RADIO_LOBBY': {(11, 10): 'STAIRCASE'}, 'RADIO_B1': {(32, 31): 'WARP_PANEL'}}
    assert changes == expected.get(room.key, {})

    def tile(p):
        x, z = p
        if not (0 <= x < room.w and 0 <= z < room.h):
            return 'WALL'
        return changes.get(p, room.cells[z][x])

    def land(p):
        direction, spinning = None, set()
        while tile(p) != 'STOP_SPIN':
            direction = SPIN.get(tile(p), direction)
            if not direction:
                break
            assert (p, direction) not in spinning, (room.key, 'endless spinner', p)
            spinning.add((p, direction))
            dest = p[0]+direction[0], p[1]+direction[1]
            if tile(dest) not in walkable:
                break
            p = dest
        return links.get(p, p)

    todo = [locations[0]]
    seen = set(todo)
    while todo:
        x, z = todo.pop()
        for dx, dz in SPIN.values():
            p = x+dx, z+dz
            if tile(p) in walkable:
                end = land(p)
                if end not in seen:
                    todo.append(end)
                    seen.add(end)
    for p in locations:
        assert tile(p) in ('STAIRCASE', 'WARP_PANEL', 'WARP_CARPET_DOWN')
        assert p in seen, (room.name, 'unreachable warp', p)
    for x, z, *_ in room.events['coord_event']:
        assert (int(x), int(z)) in seen, (room.name, 'unreachable event', x, z)
    for z in range(room.h):
        for x in range(room.w):
            if tile((x, z)) in SPIN:
                land((x, z))


def commands_change(asm):
    for x, z, code in re.findall(r'(?m)^\s*changeblock\s+(\d+),\s*(\d+),\s*\$([\da-fA-F]+)', asm):
        yield int(x), int(z), int(code, 16)


def emit(rooms):
    """Emit shared layouts once, keeping independent warp tables per map."""
    targets = {r.symbol: r for r in rooms.values()}
    lines = [
        'typedef struct {',
        '    const uint8_t *cells;',
        '    const IndoorWarp *warps;',
        '    uint16_t map;',
        '    uint8_t width, height, warp_count;',
        '} Layout;', '',
    ]
    known = {}
    layouts = []
    for r in (*rooms.values(),*kinnow_rooms.layouts(rooms)):
        lines.append(f'// {r.name}, {r.w} by {r.h} movement tiles.')
        grid = tuple(map(tuple, r.cells))
        if grid not in known:
            known[grid] = r.name
            lines.append(f'static const uint8_t {r.name}[] = {{')
            for row in r.cells:
                lines.append('    ' + ', '.join('IN_' + c for c in row) + ',')
            lines.append('};')
        warps = r.events['warp_event']
        table = r.name + 'Warps' if warps else 'NULL'
        if warps:
            lines.append(f'static const IndoorWarp {table}[] = {{')
            for x, z, dest, idx in warps:
                index = eastern_maps.destination(dest, int(idx))
                other = targets.get(dest)
                code = r.codes[dest]
                if index == -1:
                    assert r.key == 'POKECENTER_2F' and dest == r.symbol
                    index, code, other = 255, 0, None
                elif other:
                    assert 1 <= index <= len(other.events['warp_event'])
                target = other.key if other else 'OUTSIDE'
                lines.append(f'    {{{x}, {z}, ROOM_{target}, {index}, 0x{code:04x}}},')
            lines.append('};')
        layouts.append(f'    [ROOM_{r.key}] = {{{known[grid]}, {table}, '
                       f'0x{r.codes[r.symbol]:04x}, {r.w}, {r.h}, {len(warps)}}},')
        lines.append('')
    # The western headland and terminal are an N64 extension. Keep both
    # outside the source catalog and allocate a separate map group for them.
    terminal = (
        '##############',
        '##############',
        '#CCCC#########',
        '.............#',
        '..............',
        '........#...##',
        '..............',
        '..VV......VV..',
    )
    cells = {'#': 'WALL', '.': 'FLOOR', 'C': 'COUNTER', 'V': 'WARP_CARPET_DOWN'}
    lines += ['// Blimp Hangar (N64), passenger hall and service bay.',
              'static const uint8_t BlimpHangar[] = {']
    for row in terminal:
        assert len(row) == 14
        lines.append('    ' + ', '.join('IN_' + cells[c] for c in row) + ',')
    lines += ['};', 'static const IndoorWarp BlimpHangarWarps[] = {']
    for x, tile in enumerate(terminal[-1]):
        if tile == 'V':
            lines.append(f'    {{{x}, 7, ROOM_OUTSIDE, {1 if x < 5 else 2}, 0xfe01}},')
    lines += ['};', '']
    layouts.append('    [ROOM_HANGAR] = {BlimpHangar, BlimpHangarWarps, 0xfe02, 14, 8, 4},')
    return lines + ['static const Layout rooms[ROOM_COUNT] = {'] + layouts

# The same 64x32 CI4 format and texture rectangle convention as the lab.
# Each pair of 32-square swatches stays in the same 16-entry TLUT slice.
# Color-keyed floor patterns come directly from the decompressed maps.
# The larger front elevations supply the depth hidden by a top-down view.
def materials(rooms, atlas, crop, source):
    def color(rgb):
        return (rgb >> 8 & 0xf800) | (rgb >> 5 & 0x07c0) | (rgb >> 2 & 0x3e) | 1

    def tile(room, x, z, w=32, h=32, remap=None):
        src = crop(rooms[room].colors, x * 16, z * 16, w, h)
        if remap:
            return [[color(remap[c]) for c in row] for row in src]
        return src

    bank, ink = 0, []

    def art(page, values):
        nonlocal bank, ink
        bank = page
        ink = [color(int(c, 16)) for c in values.split()]
        assert len(ink) <= 16

    def panel(w=32, h=32, fill=0):
        return [[ink[fill]] * w for _ in range(h)]

    def line(pic, x, y, w, h, k):
        assert x >= 0 and y >= 0 and x+w <= len(pic[0]) and y+h <= len(pic)
        for row in pic[y:y+h]:
            row[x:x+w] = [ink[k]] * w

    def edge(pic, x, y, w, h, k, face):
        line(pic, x, y, w, h, k)
        line(pic, x+1, y+1, w-2, h-2, face)

    def stow(name, x, y, pixels):
        atlas.put('IS_' + name, bank, x, y, pixels)

    def planks(vertical=False):
        pic = panel(fill=2)
        for k in range(0, 32, 8):
            line(pic, 0, k, 32, 1, 0)
            line(pic, 0, k+1, 32, 1, 4)
            line(pic, 0, k+7, 32, 1, 1)
            for x in range(32):
                seed = (x*17 + k*29) % 47
                if seed < 7:
                    line(pic, x, k+2+seed % 5, min(32-x, seed+3), 1, 1+seed//3)
            for x in (2, 29):
                line(pic, x, k+3, 1, 2, 0)
                line(pic, x, k+5, 1, 1, 4)
        return list(zip(*pic)) if vertical else pic

    # Checker diamonds, soft cream plaster and the original horizontal stripe.
    art(0, '583146 b24253 e26d73 fc8e8a ffd5b1 fff9e8 ffe9d2 e2d5c8 f6dbb9 c29d88')
    stow('CLINIC_TILE', 0, 0, room_finishes.ceramic(
        32, 32, 'd8988d f8d6c6 ffe4d0 c6706a', accent=True))
    wall = panel(fill=5)
    for y, h, k in ((0, 2, 6), (3, 1, 8), (4, 1, 2), (5, 2, 3), (7, 1, 4),
                    (22, 1, 7), (23, 1, 9), (24, 6, 6), (30, 2, 9)):
        line(wall, 0, y, 32, h, k)
    for u in (0, 16):
        line(wall, u, 24, 1, 6, 7)
        line(wall, u+1, 24, 1, 6, 5)
    # A narrow glazed dado tucks under the light strip. Keep the center
    # free of loud repeats behind the crest and the nurse's face.
    for y in (8, 21):
        line(wall, 0, y, 32, 1, 6)
    for x in (0, 16):
        line(wall, x, 9, 1, 12, 6)
    stow('CLINIC_WALL', 32, 0, wall)

    art(1, '26304a 596889 a8b7cb d7e0df fff7d9 b02b40 ef4e4e ef8569 4b96ae 7aeadc e2bb72')
    machine = panel(fill=2)
    edge(machine, 0, 0, 32, 32, 0, 3)
    edge(machine, 1, 1, 30, 5, 5, 6)
    line(machine, 2, 2, 28, 1, 7)
    edge(machine, 3, 7, 26, 13, 1, 0)
    for i in range(6):
        x = 5 + i*4
        line(machine, x, 8, 2, 1, 9 if i < 5 else 10)
        line(machine, x-1, 11, 3, 2, 6)
        line(machine, x-1, 14, 3, 2, 4)
        line(machine, x, 12, 1, 1, 4)
        line(machine, x-1, 17, 3, 1, 8)
    edge(machine, 2, 21, 28, 9, 1, 2)
    for x in (4, 23):
        for y in (23, 25, 27):
            line(machine, x, y, 5, 1, 1)
    edge(machine, 11, 23, 10, 5, 0, 8)
    line(machine, 13, 24, 5, 1, 9)
    line(machine, 14, 25, 4, 1, 9)
    stow('RESTORE', 0, 0, machine)

    counter = panel(h=16, fill=2)
    for y, h, k in ((0, 1, 1), (1, 1, 4), (2, 1, 7), (3, 8, 6), (11, 1, 5),
                    (12, 1, 4), (13, 1, 3), (14, 2, 1)):
        line(counter, 0, y, 32, h, k)
    for x in (0, 16):
        line(counter, x, 3, 1, 8, 5)
        line(counter, x+1, 3, 1, 8, 7)
    for x in (4, 20):
        line(counter, x, 8, 8, 1, 7)
        line(counter, x+2, 4, 4, 1, 4)
    stow('RED_COUNTER', 32, 0, counter)
    emblem = panel(16, 16, 5)
    for y in range(16):
        for x in range(16):
            r = (x-7.5)**2 + (y-7.5)**2
            key = (4 if r < 4 else 0 if r < 10 or (7 <= y <= 8 and r < 45) else
                   (6 if y < 8 else 4) if r < 36 else 0 if r < 50 else 5)
            emblem[y][x] = ink[key]
    line(emblem, 4, 4, 3, 1, 4)
    stow('CENTER_SEAL', 32, 16, emblem)
    monitor = panel(16, 16, 3)
    edge(monitor, 0, 0, 16, 16, 1, 0)
    for x, y in enumerate((9, 9, 9, 6, 6, 10, 12, 5, 3, 8, 9, 9, 9, 9)):
        line(monitor, x+1, y, 1, 2, 9)
    for x in range(3, 14, 3):
        line(monitor, x, 13, 1, 1, 8)
    stow('PULSE', 48, 16, monitor)

    art(2, '1d2245 343e6e 59689d 758ccd 86cdf8 adf4fc ffffe9 fbe9c2 c49c6b ff9044 fd5451 48f3ae')
    gate = panel()
    edge(gate, 0, 0, 32, 32, 0, 3)
    edge(gate, 2, 3, 28, 29, 2, 0)
    for x in (4, 17):
        line(gate, x, 5, 11, 27, 1)
        edge(gate, x+1, 7, 9, 11, 3, 2)
        for n in range(6):
            line(gate, x+2+n, 13-n, 2, 2, 4)
        line(gate, x+1, 21, 9, 1, 0)
        line(gate, x+1, 22, 9, 1, 2)
    line(gate, 10, 1, 12, 1, 5)
    stow('LINK_DOOR', 0, 0, gate)
    frame = panel(16, 32, 1)
    edge(frame, 0, 0, 16, 32, 0, 6)
    edge(frame, 1, 2, 14, 13, 2, 0)
    edge(frame, 2, 3, 12, 10, 3, 1)
    for y in range(4, 10, 2):
        line(frame, 3, y, 6+y%5, 1, 4)
    edge(frame, 1, 15, 14, 6, 2, 7)
    for j in range(5):
        line(frame, 3+j*2, 16, 1, 3, 8)
    edge(frame, 1, 22, 14, 9, 1, 2)
    line(frame, 3, 24, 7, 1, 0)
    line(frame, 12, 24, 1, 1, 11)
    line(frame, 3, 28, 9, 1, 3)
    stow('TERMINAL', 32, 0, frame)
    for i, (title, k) in enumerate((('ARROW', 6), ('STAIRS', 9))):
        icon = panel(16, 16, 0)
        edge(icon, 0, 0, 16, 16, 3, 1)
        if i:
            for x in range(4):
                line(icon, 2+x*3, 11-x*2, 3, 2, k)
        else:
            line(icon, 7, 4, 2, 7, k)
            for u in range(5):
                line(icon, 3+u, 7+u, 10-u*2, 1, k)
        stow(title, 48, i*16, icon)

    # A cooler glazed tile with a soft blue joint. This stays separate
    # from the coolers and products that share the palette.
    art(3, '182442 243151 475181 606d99 96a2cc add8ed fbfacd f8c271 ef4e51 7ad1b8 54b4ed 8f68bf')
    stow('MARKET_TILE', 0, 0, room_finishes.ceramic(
        32, 32, '8a9eb8 c8dbe5 d7e5ed 5891b3', accent=True))
    jars = panel(fill=1)
    for j in range(3):
        y = 1 + 10*j
        line(jars, 0, y+7, 32, 1, 5)
        line(jars, 0, y+8, 32, 1, 3)
        line(jars, 0, y+9, 32, 1, 0)
        for i in range(6):
            x = 2 + i*5
            k = 7+(i//2+3*j) % 5
            if j == 0:
                line(jars, x+1, y+1, 2, 2, 5)
                line(jars, x, y+3, 4, 4, k)
                line(jars, x+1, y+4, 2, 1, 6)
            elif j == 1:
                line(jars, x, y+1, 4, 6, k)
                line(jars, x, y+1, 4, 1, 6)
                line(jars, x+1, y+3, 2, 2, 6)
            else:
                line(jars, x, y+3, 4, 1, 8)
                line(jars, x+1, y+2, 2, 1, 8)
                line(jars, x, y+4, 4, 1, 0)
                line(jars, x, y+5, 4, 1, 6)
                line(jars, x+1, y+6, 2, 1, 6)
    stow('MARKET_STOCK', 32, 0, jars)

    art(4, '1b295a 28427a 3e70ab 74a2ca a2e3ff e5f1f7 fdfaee c8d0d9 98b4c4 55bcb9 f6bc4c ff7550')
    steel = panel(fill=5)
    for y, h, k in ((0, 1, 6), (2, 1, 4), (3, 2, 2), (5, 8, 1), (13, 1, 2),
                    (14, 2, 4), (16, 1, 6), (23, 1, 7), (29, 2, 7), (31, 1, 8)):
        line(steel, 0, y, 32, h, k)
    for x in (0, 16):
        line(steel, x, 17, 1, 14, 7)
        line(steel, x+1, 17, 1, 14, 6)
    stow('STEEL', 0, 0, steel)
    door = panel(16, 32, 1)
    edge(door, 0, 0, 16, 32, 0, 5)
    edge(door, 1, 2, 14, 27, 2, 3)
    # Products in the cold case have contrasting bottle caps and labels
    # like the jars on the room-facing shelves. Retain the glass streak.
    line(door, 2, 3, 12, 25, 1)
    for j, y in enumerate((9, 15, 21, 27)):
        for i, x in enumerate((2, 6, 10)):
            k = (10, 9, 11, 4)[(i+j) % 4]
            line(door, x+1, y-5, 1, 1, 6)
            line(door, x, y-4, 3, 4, k)
            line(door, x, y-3, 2, 1, 5)
            line(door, x, y-1, 3, 1, 3)
        line(door, 2, y, 12, 1, 8)
    line(door, 2, 3, 12, 1, 4)
    for j in range(10):
        line(door, 2+j, 17-j, 2, 2, 5)
        line(door, 2+j, 20-j, 1, 1, 4)
    line(door, 13, 12, 2, 7, 1)
    line(door, 13, 12, 1, 6, 6)
    stow('MARKET_GLASS', 32, 0, door)
    shop = panel(16, 16, 1)
    line(shop, 3, 6, 10, 7, 10)
    line(shop, 4, 7, 8, 5, 6)
    line(shop, 5, 5, 1, 6, 2)
    line(shop, 7, 6, 2, 5, 2)
    line(shop, 10, 5, 1, 6, 2)
    line(shop, 2, 5, 12, 2, 10)
    line(shop, 5, 3, 6, 2, 10)
    line(shop, 6, 4, 4, 1, 1)
    stow('BASKET', 48, 0, shop)
    desk = panel(16, 16, 7)
    edge(desk, 0, 0, 16, 16, 1, 8)
    edge(desk, 2, 2, 12, 5, 0, 1)
    line(desk, 5, 4, 7, 1, 9)
    for j in range(2):
        for k in range(4):
            line(desk, 2+k*3, 8+j*3, 2, 2, 6 if k < 3 else 10+j)
    stow('TILL', 48, 16, desk)


    # Gate halls keep the original staggered parquet and gold dado. The
    # shorter panes in this wall leave the real opening to the renderer.
    art(5, '663e30 935538 c08247 d89d52 f7cd80 fff3c2 f7e6b5 e1cea8 8f896e 47605e')
    stow('PARQUET', 0, 0, tile('ROUTE_51_GATE_2F', 5, 4, remap={
        0x39cf: 0x825130, 0x8347: 0x9d5935, 0xac4f: 0xbf8449, 0xd623: 0xdcaa66}))
    cabin = panel(fill=6)
    for y, h, k in ((0, 2, 0), (2, 1, 2), (3, 1, 7), (18, 1, 5), (19, 1, 3),
                    (20, 1, 0), (21, 10, 2), (31, 1, 0)):
        line(cabin, 0, y, 32, h, k)
    for x in range(0, 32, 8):
        line(cabin, x, 21, 1, 10, 1)
        line(cabin, x+1, 21, 1, 10, 3)
        line(cabin, x+3, 24, 1, 6, 3)
    # Transom slats and knot marks break up the repeated gatehouse walls.
    for x in range(0, 32, 4):
        line(cabin, x, 3, 4, 4, 0)
        line(cabin, x+1, 3, 2, 3, 3)
        line(cabin, x+1, 3, 2, 2, 1)
    line(cabin, 0, 7, 32, 1, 3)
    line(cabin, 0, 8, 32, 1, 7)
    for x in (5, 23):
        line(cabin, x, 21+(x & 3), 1, 3, 1)
    stow('CABIN', 32, 0, cabin)

    art(6, '1d233e 49577a 7989bd acb6cf f6edd8 90f1d5 b2bd54 647a33 f34b49 f39e52 ffffff 26778e 4eafc7')
    stow('LINK_TILE', 0, 0, room_finishes.ceramic(
        16, 16, '92a2ad c4ccc9 e7e4ce 7989bd'))
    chart = panel(h=16, fill=4)
    edge(chart, 1, 1, 30, 14, 11, 12)
    for y in (4, 8, 12):
        for x in range(2, 30, 4):
            line(chart, x, y, 1, 1, 5)
    # Project labels from the real map table. Group the tiny islands by
    # shore instead of copying the incomplete background character sheet.
    labels = (source/'data/maps/landmarks.asm').read_text(encoding='utf8')
    coords = {k:(2+int(x)*26//160, 2+(int(y)-16)*11//128) for x,y,k in
              re.findall(r'^\s*landmark\s+(\d+),\s*(\d+),\s*([A-Za-z0-9]+)Name', labels,re.M)}
    isles = ('Pummelo Trifoliate Rind Tarroco Hamlin Kumquat Butwal Ascorbia '
             'Shamouti Cleopatra Sunburst Mikan Pinkan Kinnow Ovale Navel '
             'Tangelo Valencia Trovita Golden Moro Murcott')
    for name in isles.split():
        x, y = coords[name+'Island']
        line(chart, x-1, y, 3, 1, 4)
        line(chart, x, y-1, 1, 1, 5)
        line(chart, x, y, 1, 1, 7)
        if name in ('Mikan', 'Shamouti', 'Kumquat', 'Navel', 'Tangelo'):
            line(chart, x+1, y-1, 1, 2, 6)
    for k in ('MandarinPort', 'MandarinDesert'):
        x,y=coords[k]
        line(chart, x-2, y, 5, 1, 6)
    x,y=coords['TangeloIsland']
    line(chart, x, y-1, 1, 2, 8)
    stow('NAV_CHART', 0, 16, chart)
    # The retired Time Capsule uses a sand timer, not the trade arrows.
    clock = panel(16, 16, 1)
    edge(clock, 0, 0, 16, 16, 0, 1)
    for i in range(5):
        for y in (3+i, 12-i):
            line(clock, 3+i, y, 10-2*i, 1, 5)
            if i<4:
                line(clock, 4+i, y, 8-2*i, 1, 11)
        if i<3:
            line(clock, 4+i, 4+i, 8-2*i, 1, 9)
            line(clock, 4+i, 12-i, 8-2*i, 1, 9)
    line(clock,7,7,2,5,9)
    for y in (2,13):
        line(clock, 2, y, 12, 1, 4)
    stow('CLOCK', 16, 0, clock)
    link = panel(h=16, fill=6)
    edge(link, 0, 0, 32, 16, 7, 6)
    for x in (1, 22):
        edge(link, x, 2, 9, 12, 1, 0)
        line(link, x+1, 3, 7, 1, 2)
        line(link, x+1, 11, 7, 2, 3)
    edge(link, 12, 4, 8, 8, 1, 0)
    line(link, 13, 5, 6, 2, 5)
    line(link, 13, 8, 3, 2, 8)
    line(link, 17, 8, 2, 2, 9)
    stow('LINK_MACHINE', 32, 0, link)
    for i, src in enumerate(('TRADE_CENTER', 'COLOSSEUM')):
        pic = panel(16, 16, 1)
        if i == 0:
            for x, k in ((3, 5), (10, 9)):
                line(pic, x, 5, 3, 6, k)
            line(pic, 4, 3, 9, 1, 5)
            line(pic, 3, 12, 9, 1, 9)
            line(pic, 3, 10, 1, 2, 9)
            line(pic, 12, 4, 1, 2, 5)
        else:
            for x in range(10):
                line(pic, 3+x, x+3, 2, 2, 9)
                line(pic, 12-x, x+3, 2, 2, 5)
        stow('LINK_' + src, 32+16*i, 16, pic)

    art(7, '8f5442 b77950 db9b67 f4c48a ffdbab ffedc4 fff6db f1dabc')
    stow('PINK_WEAVE', 0, 0, room_finishes.weave())
    stow('TATAMI', 32, 0, tile('JUNGLE_HOUSE', 0, 2, remap={
        0xa351: 0xbf8a58, 0xd5a1: 0xe7b579, 0xff77: 0xffedc4}))
    stow('TATAMI_SMALL', 0, 16, room_finishes.rush_mat())

    art(8, '492d33 77402c b16b3f d8945c ffc27a ffe4ad fff6d3 fb6a59 438571 61ae86 2b4d69 8cd8ef 6578a6 c0898d f6c2b6')
    cupboard = panel(16, 32, 1)
    edge(cupboard, 0, 0, 16, 32, 0, 2)
    line(cupboard, 1, 1, 14, 1, 4)
    for j in range(3):
        y = 3+7*j
        line(cupboard, 2, y, 12, 6, 0)
        for k in range(5):
            h = 3+(k+j)%3
            line(cupboard, 3+2*k, y+6-h, 2, h, (7, 10, 4, 8, 12)[(k+j)%5])
            line(cupboard, 3+2*k, y+7-h, 1, 1, 6)
        line(cupboard, 1, y+6, 14, 1, 4)
    edge(cupboard, 2, 24, 12, 6, 1, 3)
    line(cupboard, 6, 26, 4, 1, 0)
    stow('BOOKS', 0, 0, cupboard)
    dresser = panel(16, 32, 1)
    for i in range(3):
        y = i*10+1
        edge(dresser, 1, y, 14, 9, 0, 3)
        line(dresser, 2, y+1, 12, 1, 4)
        line(dresser, 5, y+4, 6, 2, 1)
        line(dresser, 6, y+4, 4, 1, 5)
    stow('DRESSER', 16, 0, dresser)
    top = planks()
    edge(top, 1, 1, 30, 30, 1, 4)
    edge(top, 2, 2, 28, 28, 3, 4)
    for j in range(5, 30, 6):
        line(top, 3, j, 26, 1, 3)
        line(top, 4, j+1, 22-j//3, 1, 5)
        line(top, 3+j%9, j-2, 8, 1, 3)
    stow('KOA', 32, 0, top)

    art(9, '553321 814422 a6662d bf8139 f9b660 e2a443 fcc454 f9d779 fff0ae 825626 835135')
    stow('BARN_TILE', 0, 0, room_finishes.straw_floor())
    bale = panel(fill=6)
    for k in range(210):
        x, y = (k*7+k*k) % 31, (k*23+k//11) % 32
        line(bale, x, y, min(32-x, 2+k%7), 1, (4, 5, 7, 8)[k%4])
    for x in (6, 24):
        line(bale, x, 0, 2, 32, 2)
        line(bale, x, 0, 1, 32, 3)
        for y in range(0, 32, 4):
            line(bale, x, y, 1, 2, 7)
    stow('HAY', 32, 0, bale)

    art(10, '603732 84452e b9763c dd9e56 f7c672 195188 2177a4 2d97c0 3fa9ce 60cee4 99f0df d9faef 3576b2')
    stow('DECK', 0, 0, planks())
    pool = panel(fill=7)
    for y in range(32):
        for x in range(32):
            s = ((x+4*y//5) % 16) - 8
            t = ((y-2*x//5) % 16) - 8
            r = s*s+t*t
            pool[y][x] = ink[6 if r < 9 else 7 if r < 35 else 8 if r < 58 else 9]
    for x, y in ((2, 9), (14, 2), (22, 22), (3, 29), (12, 18)):
        line(pool, x, y, 5, 1, 10)
        line(pool, x+5, y-1, 3, 1, 9)
        line(pool, x+1, y-1, 1, 3, 11)
    stow('POOL', 32, 0, pool)

    art(11, '283453 486184 7388a4 8e9cae 94b7c9 efe7c3 ffc46c 956241 1b907c 53dbb2 e4fff9 126b93 63c5da 94d06a eec680 863f2e')
    # The narrow edge beneath the bath needs only one cell of the
    # original stone. Use the other three for its cut stepping stones
    # and two pictures specific to the people living on Mikan.
    stow('CLIFF', 0, 0, tile('MIKAN_GYM', 2, 1, 16, 16, remap={
        0x4a95: 0x424f65, 0x639f: 0x556884, 0xa56d: 0x7489a1}))
    stone = panel(16, 16, 0)
    for y in range(16):
        for x in range(16):
            u, v = abs(x-7.5), abs(y-7.5)
            if u+v > 11:
                stone[y][x] = 0
            elif u+v < 10 and max(u, v) <= 6.5:
                stone[y][x] = (ink[5] if y <= 2 or (y <= 6 and x == 1) else
                               ink[1] if y >= 13 or x == 14 else color(0x7489a1))
                if x+y < 6 or x+y > 22:
                    stone[y][x] = ink[1]
                if max(u, v) < 5.5 and u+v < 8:
                    stone[y][x] = ink[5]
    stow('STONE', 16, 0, stone)
    # A rack of binding-wrapped bamboo rods and two cork floats in
    # the house of the Old Rod maker.
    rods = panel(16, 16, 15)
    edge(rods, 1, 1, 14, 14, 14, 7)
    for x in (4, 8, 11):
        line(rods, x, 1, 1, 14, 15)
        for j in range(3):
            line(rods, x-1, 2+j*4, 1, 3, 14)
    for y in (4, 11):
        line(rods, 1, y, 14, 1, 15)
    line(rods, 12, 2, 1, 7, 5)
    line(rods, 11, 8, 3, 2, 10)
    line(rods, 11, 9, 3, 1, 15)
    line(rods, 5, 3, 1, 4, 5)
    line(rods, 5, 7, 2, 2, 9)
    stow('RODS', 0, 16, rods)
    # Aria talks about the constellations and shooting stars.
    chart = panel(16, 16, 0)
    for i in range(8):
        line(chart, i+3, 10-i//2, 1, 1, 1)
    for x,y in ((2,3), (6,6), (8,2), (2,12), (9,13), (11,5), (12,8), (6,12)):
        line(chart, x, y, 1, 1, 12)
    for x,y in ((5,9), (12,4)):
        line(chart, x, y-2, 1, 5, 14)
        line(chart, x-2, y, 5, 1, 14)
        line(chart, x, y, 1, 1, 10)
    stow('STARS', 16, 16, chart)
    tv = panel(h=16, fill=12)
    line(tv, 0, 8, 32, 8, 11)
    line(tv, 0, 9, 32, 1, 9)
    line(tv, 20, 2, 8, 1, 10)
    line(tv, 22, 1, 3, 1, 10)
    for i in range(3):
        line(tv, 4-i, 10+i, 13+i*2, 1, 14)
        line(tv, 7-i, 9+i, 7+i*2, 1, 13)
    for x in (8, 13):
        line(tv, x, 5, 1, 5, 15)
        line(tv, x-1, 6, 1, 3, 7)
        line(tv, x-4, 4, 8, 1, 8)
        line(tv, x-3, 3, 6, 1, 13)
        line(tv, x-4, 5, 2, 1, 8)
        line(tv, x+2, 5, 2, 1, 8)
    for x in (2, 7, 19, 26):
        line(tv, x, 12+x%4, 3, 1, 12)
    line(tv, 20, 10, 9, 1, 8)
    line(tv, 23, 8, 1, 5, 10)
    for j in range(5):
        line(tv, 24, 4+j, 1+j, 1, 10)
    # Let the warm beach and the sail fill the tiny screens.
    for x in range(1, 21):
        n = min(3, x//3, (21-x)//3)
        line(tv, x, 11, 1, n, 14)
    for x in (8, 13):
        for j in range(3):
            line(tv, x-3+j, 4-j, 2, 1, 13)
            line(tv, x+1+j, 4+j, 2, 1, 8)
        line(tv, x, 4, 3, 1, 8)
    for j in range(6):
        line(tv, 22, 4+j, 1, 1, 7)
        line(tv, 23, 4+j, j+1, 1, 10)
    line(tv, 19, 10, 11, 1, 15)
    line(tv, 20, 11, 9, 1, 5)
    line(tv, 21, 12, 6, 1, 12)
    stow('TV', 32, 0, tv)
    pad = panel(16, 16, 1)
    for y in range(16):
        for x in range(16):
            r = (x-7.5)**2+(y-7.5)**2
            pad[y][x] = ink[10 if r < 8 else 9 if r < 14 else 8 if r < 36 else 0 if r < 50 else 1]
    stow('GATEWAY', 32, 16, pad)
    sign = panel(16, 16, 0)
    for y, n in enumerate((0,0,1,1,2,3,4,4,5,5,5,4,3,2,0),1):
        line(sign, 7-n, y, 2*n+2, 1, 10)
        if y>2 and y<14:
            line(sign, 8-n, y, 2*n, 1, 11 if y>10 else 8 if y>8 else 9)
    line(sign, 4, 8, 1, 3, 10)
    line(sign, 5, 7, 1, 1, 10)
    stow('WATER_SEAL', 48, 16, sign)

    art(12, '5d3536 855044 b2744f d5936a f3c479 f8dcab fff2ce ffffed bd6b73 eb9294 f5c3ac 44698a 75aed2 a6e2e1')
    timber = panel(fill=5)
    for k in range(4):
        x = 8*k
        line(timber, x, 0, 1, 32, 4)
        line(timber, x+1, 0, 1, 32, 6)
    for y in (1, 20):
        line(timber, 0, y, 32, 4, 1)
        line(timber, 0, y+1, 32, 1, 3)
        line(timber, 0, y+2, 32, 1, 2)
    for x in (0, 30):
        line(timber, x, 0, 2, 32, 1)
        line(timber, x, 0, 1, 32, 2)
    stow('TIMBER', 0, 0, timber)
    for i, title in enumerate(('ROSE_RUG', 'SKY_RUG')):
        stow(title, 32, i*16, room_finishes.mat(i == 0))
