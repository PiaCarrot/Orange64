"""Compare the field catalogue with IslandWalker's map and caught-location IDs.

Landmarks are shared labels. A map key identifies one floor or route segment,
and a Fly point pairs a landmark with a particular visited spawn. A new map
does not need a new caught-location byte. Ordinary builds need no GBC files.
"""
import argparse
import json
import re
from pathlib import Path

if __package__:
    from .battle_registry import constants, tokens
else:
    from battle_registry import constants, tokens

CATALOG = Path(__file__).with_name('landmarks.json')
RESERVED = 0xfe  # Gift and Event


def symbols(source):
    names = constants((source/'constants/landmark_constants.asm').read_text(encoding='utf8'))
    if (not names or len(names) > RESERVED or names.get('LANDMARK_SPECIAL') != 0 or
            list(names.values()) != list(range(len(names)))):
        raise ValueError('Expect consecutive landmark IDs from SPECIAL through at most 253')
    return list(names)


def compatible(before, after):
    """Prevent a table refresh from silently renaming existing catches."""
    for i, expected in enumerate(before):
        if i >= len(after) or after[i] != expected:
            raise ValueError(f'Caught-location ID {i} was {expected}. Existing saves and '
                             'Transfer Pak records need a migration before renumbering.')


def check_locations(source):
    expected = json.loads(CATALOG.read_text(encoding='utf8'))['ids']
    compatible(expected, symbols(source))


def validate_fields(limits, count):
    """Field map keys are unique. Their shared landmark IDs need not be."""
    fields = limits['fields']
    result = {row['source']: row for row in fields}
    if not fields or len(result) != limits['areas'] or len(fields) != len(result):
        raise ValueError('Duplicate or missing field ID')
    if not 0 < limits['areas'] <= limits['area_limit']:
        raise ValueError('Too many areas for the visit flags')
    for row in fields:
        # The Blimp Hangar has no GBC block footprint.
        minimum = 1 if row['source'] else 0
        if (not 0 <= row['source'] <= 0xffff or not 0 <= row['landmark'] < count or
                not 0 <= row['district'] < limits['districts'] or row['blocks'] < minimum):
            raise ValueError(f"Unknown source, location, district or size for {row['name']}")
    return result


def slot_budget(catalog, limits):
    """Model one slot per GBC header, retaining existing N64 assignments.

    Groups such as dives can share a field in the actual game. Conversely
    the N64 can have extra rooms or fields with no corresponding GBC slot.
    """
    directory = {name: slot for group in catalog['headers'].values()
                 for name, slot in group.items()}
    aliases = {int(old, 16): directory[script] for old, script in catalog['legacy'].items()}
    types = catalog['environments']
    kinds = {slot: kind for kind, slots in types.items() for slot in slots}
    if (len(kinds) != sum(map(len, types.values())) or len(kinds) != catalog['maps'] or
            set(kinds) != set(directory.values()) or aliases.keys() & kinds.keys()):
        raise ValueError('Map types must cover each canonical header once')
    rooms = limits['room_maps']
    if len(rooms) != limits['rooms'] or len(rooms) > limits['room_limit']:
        raise ValueError('Room count disagrees with the indoor directory or save capacity')
    if len(set(rooms)) != len(rooms) or any(not 0 < key <= 0xffff for key in rooms):
        raise ValueError('Invalid or duplicate room map key')
    assigned = set()
    for slot in rooms + [r['source'] for r in limits['fields']]:
        canonical = aliases.get(slot, slot)
        if canonical in kinds:
            assigned.add(canonical)
    remaining = kinds.keys() - assigned
    new_rooms = sum(kinds[slot] in ('INDOOR', 'GATE') for slot in remaining)
    return dict(assigned=len(assigned), fields=limits['areas']+len(remaining)-new_rooms,
                rooms=len(rooms)+new_rooms)


def map_headers(text):
    """Follow local RGBDS aliases (DEF legacy_... EQUS "map") until PURGE."""
    aliases = set()
    for line in text.splitlines():
        line = line.partition(';')[0].strip()
        definition = re.fullmatch(r'DEF\s+(\w+)\s+EQUS\s+"map"', line)
        if definition:
            aliases.add(definition[1])
            continue
        command, *tail = line.split(None, 1) or ['']
        if command == 'PURGE' and tail:
            aliases.discard(tail[0])
        if command == 'map' or command in aliases:
            row, = tokens(line, command)
            if len(row) != 8:
                raise ValueError(f'Malformed map header {line}')
            yield row, command != 'map'


def map_directory(layout, headers, names):
    """Pair slots in assembler order. A legacy slot points to a canonical header."""
    if len(headers) != len(layout):
        raise ValueError('The header and map constant tables have different lengths')
    canonical, aliases, groups = {}, {}, {}
    slots = set()
    for (key, (slot, _, _)), (row, legacy) in zip(layout.items(), headers):
        script = row[0]
        if not (0 < slot <= 0xffff and slot & 0xff and slot >> 8) or slot in slots:
            raise ValueError(f'Invalid or duplicate map slot {slot:04X}')
        slots.add(slot)
        if legacy != key.startswith('LEGACY_'):
            raise ValueError(f'Mismatched legacy header for {key} at {slot:04X}')
        if legacy:
            aliases[f'{slot:04X}'] = row
            continue
        expected = 'MurcottDayCare' if key == 'DAYCARE' else key.replace('_', '')
        if script.upper() != expected.upper() or script in canonical:
            raise ValueError(f'Map slot {slot:04X} expected {key}, found {script}')
        canonical[script] = row
        groups.setdefault(str(names.index(row[3])), {})[script] = slot
    for slot, row in aliases.items():
        if row[0] not in canonical or canonical[row[0]][3] != row[3]:
            raise ValueError(f'Legacy slot {slot} has no matching landmark for {row[0]}')
    return groups, {slot: row[0] for slot, row in aliases.items()}


def survey(source, limits=None):
    from archipelago import manifest
    from battle_data import FIELD_MAPS
    names = symbols(source)
    def rows(file, macro):
        return list(tokens((source/'data/maps'/file).read_text(encoding='utf8'), macro))
    labels = rows('landmarks.asm', 'landmark')
    if len(names) != len(labels):
        raise ValueError('Landmark name/coordinate table does not match its constants')
    headers = list(map_headers((source/'data/maps/maps.asm').read_text(encoding='utf8')))
    layout, _ = manifest(source)
    directory, aliases = map_directory(layout, headers, names)
    # Retain the GBC environment as a planning hint. For a map already in
    # the game the compiled N64 assignment always takes precedence.
    environments = {}
    for row, legacy in headers:
        if not legacy:
            slot = directory[str(names.index(row[3]))][row[0]]
            environments.setdefault(row[2], []).append(slot)
    maps = {name: int(key) for key, group in directory.items() for name in group}
    fly = [(names.index(row[0]), row[1]) for row in rows('flypoints.asm', 'db')
           if row[0].startswith('LANDMARK_')]
    if not fly or any(not spawn.startswith('SPAWN_') for _, spawn in fly):
        raise ValueError('Expected landmark and spawn pairs in Flypoints')
    spawns = {name: code for code, name in fly}
    if len(spawns) != len(fly):
        raise ValueError('Duplicate spawn in Flypoints')
    if limits:
        fields = validate_fields(limits, len(names))
        if set(fields) != {0, *(layout[key][0] for _, key, _ in FIELD_MAPS)}:
            raise ValueError('The field roster differs from IslandWalker plus the Blimp Hangar')
        for key, constant, script in FIELD_MAPS:
            ident, width, depth = layout[constant]
            row = fields[ident]
            if row['landmark'] != maps[script] or row['blocks'] != width * depth:
                raise ValueError(f'{key}: size or landmark differs from {script}')
        if fields[0]['landmark'] != maps['Route49']:
            raise ValueError('Blimp Hangar should share the Route 49 landmark')
        active = {f['landmark'] for f in fields.values()} - {0}
        print(f"Field survey: {len(fields)} areas, {len(active)} named landmarks, "
              f"{sum(f['fly'] for f in fields.values())} outdoor Fly targets")
    # Use the Red Kanto group. The two RedsHouse maps in another group
    # aren't part of its outdoor footprint.
    group = layout['RED_PALLET_TOWN'][0] >> 8
    kanto = [(name, w*h) for name, (idx, w, h) in layout.items() if idx >> 8 == group]
    scripts = {slot: name for rows in directory.values() for name, slot in rows.items()}
    kanto_sizes = {scripts[layout[key][0]]: size for key, size in kanto}
    kanto_labels = {maps[name] for name in kanto_sizes}
    def category(name):
        if name.startswith('RED_SAFARI_ZONE_'):
            return 'safari'
        if name.startswith('RED_ROUTE_'):
            return 'routes'
        if name.endswith(('_CITY', '_TOWN', '_ISLAND', '_PLATEAU')):
            return 'towns'
        return 'other'
    parts = {}
    for name, size in kanto:
        part = parts.setdefault(category(name), dict(maps=0, blocks=0))
        part['maps'] += 1
        part['blocks'] += size
    return dict(ids=names, maps=len(maps), assigned=len(set(maps.values())),
                flypoints=len(fly), kanto_labels=len(kanto_labels), kanto=parts,
                slots=len(layout), legacy=aliases, headers=directory, kanto_blocks=kanto_sizes,
                spawns=spawns, environments=environments)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('source', type=Path, nargs='?', default=Path.home()/'IslandWalker')
    cli.add_argument('--limits', type=Path, help='Compare with a freshly compiled field_capacity.json')
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument('--check', action='store_true')
    mode.add_argument('--refresh', action='store_true', help='Refresh the map directory and append new landmark IDs')
    args = cli.parse_args()
    limits = json.loads(args.limits.read_text(encoding='utf8')) if args.limits else None
    data = survey(args.source, limits)
    if CATALOG.exists():
        check_locations(args.source)
    if limits and 'room_maps' in limits:
        report = slot_budget(data, limits)
        print(f"Source-wide slot estimate: {report['fields']} of {limits['area_limit']} fields, "
              f"{report['rooms']} of {limits['room_limit']} rooms, "
              f"{report['assigned']} canonical headers already have slots")
    if args.refresh:
        CATALOG.write_bytes((json.dumps(data, indent=2)+'\n').encode('ascii'))
    elif args.check and json.loads(CATALOG.read_text(encoding='utf8')) != data:
        raise SystemExit('IslandWalker landmark or map directory changed. Review before --refresh.')
    print(f"IslandWalker: {data['slots']} slots, {len(data['legacy'])} aliases, "
          f"{data['maps']} distinct headers using {data['assigned']} of "
          f"{len(data['ids'])} defined location IDs, with {data['flypoints']} Fly spawns")
    parts = list(data['kanto'].values())
    print(f"Red Kanto: {sum(p['maps'] for p in parts)} maps, {data['kanto_labels']} landmarks, "
          f"{sum(p['blocks'] for p in parts):,} blocks")


if __name__ == '__main__':
    main()
