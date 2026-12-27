"""Check shared map labels, the storage forecast and its offline export."""
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / 'tools'
sys.path.insert(0, str(TOOLS))

import check_rom as rom
import landmarks
from map_editor.shore_archive import MAX_AREAS, MAX_DISTRICTS
from qa_temp import scratch
import verify_save as save


def reject(fn, *args):
    try:
        fn(*args)
    except ValueError:
        return
    raise AssertionError(f"{fn.__name__} accepted an incompatible input")


def read_report(path):
    text = path.read_text(encoding='utf8')
    assert text.count('<script>') == text.count('</script>') == 1
    assert '/*ROM_DATA*/null' not in text
    return json.JSONDecoder().raw_decode(text.split('const data=', 1)[1])[0]


def export_guards(folder):
    template = folder / 'template.html'
    template.write_bytes((TOOLS/'rom_planner.html').read_bytes())
    target = folder / 'export.html'
    payload = {'label': '</script><script>error()</script>'}
    reject(rom.planner_file, template, template, payload)
    reject(rom.planner_file, target.with_suffix('.z64'), template, payload)
    target.write_bytes(b'another file')
    reject(rom.planner_file, target, template, payload)
    assert target.read_bytes() == b'another file'
    target.unlink()
    rom.planner_file(target, template, payload)
    assert read_report(target) == payload
    reject(rom.planner_file, target, template, {'value': float('nan')})
    assert read_report(target) == payload
    rom.planner_file(target, template, {'new': True})
    assert read_report(target) == {'new': True}
    link = folder / 'alias.html'
    try:
        link.symlink_to(target.name)
    except (OSError, NotImplementedError):
        pass  # Some Windows profiles cannot create symlinks.
    else:
        reject(rom.planner_file, link, template, payload)
        assert link.is_symlink() and read_report(target) == {'new': True}
    assert not list(folder.glob('.planner-*'))


def check_inventory(limits):
    # The FlashRAM reader is intentionally independent of the game.
    assert limits['world_bytes'] == save.WORLD.size
    assert limits['world_space'] == save.SECTOR-save.WORLD_OFFSET
    assert limits['save_body'] == save.LENGTHS[7] and limits['commit'] == save.COMMIT
    assert limits['area_limit'] == MAX_AREAS and limits['district_limit'] == MAX_DISTRICTS
    assert limits['trainer_limit'] == save.LEGACY_TRAINERS+56*8
    assert limits['trainers'] == save.ACTIVE_TRAINERS and limits['rooms'] == save.ACTIVE_ROOMS
    assert limits['finds'] == save.ACTIVE_FINDS
    assert tuple(limits['events']) == save.OBJECTS
    fields = limits['fields']
    assert tuple(f['district'] for f in fields) == save.DISTRICT
    ids = json.loads(landmarks.CATALOG.read_text(encoding='utf8'))['ids']
    assert ids[0] == 'LANDMARK_SPECIAL' and len(ids) <= landmarks.RESERVED
    landmarks.compatible(ids, ids+['LANDMARK_ANOTHER_MAP'])
    reject(landmarks.compatible, ids, ids[:-1])
    reject(landmarks.compatible, ids, ids[:1]+ids[2:3]+ids[1:2]+ids[3:])
    labels = {f['name']: ids[f['landmark']] for f in fields}
    assert labels['Route 55'] == labels['Route 55 Cove'] == 'LANDMARK_ROUTE_55'
    assert labels['Route 49'] == labels['Route 49 North'] == labels['Blimp Hangar']
    assert labels['Mt. Navel 1F'] == labels['Mt. Navel B1F'] == 'LANDMARK_SPECIAL'
    landmarks.validate_fields(limits, len(ids))
    reject(landmarks.validate_fields, dict(limits, fields=fields[:-1]), len(ids))
    for change in [dict(source=fields[1]['source']), dict(landmark=-1), dict(landmark=len(ids)),
                   dict(district=limits['districts']), dict(blocks=0)]:
        bad = [dict(fields[0], **change)] + fields[1:]
        reject(landmarks.validate_fields, dict(limits, fields=bad), len(ids))


def check_aliases():
    # A slot can precede its new destination. DAYCARE and DAY_CARE are
    # separate GBC maps, even though both spellings collapse to DayCare.
    layout = dict(LEGACY_PALLET_TOWN=(0x08c7, 10, 9), RED_PALLET_TOWN=(0x0c01, 10, 9),
                  DAYCARE=(0x0863, 6, 4), DAY_CARE=(0x060b, 4, 5))
    names = ['LANDMARK_SPECIAL', 'LANDMARK_PALLET_TOWN', 'LANDMARK_MURCOTT']
    rows = list(landmarks.map_headers("""
        DEF old EQUS "map"
        old RedPalletTown, A, TOWN, LANDMARK_PALLET_TOWN, M, F, P, G ; compatibility
        PURGE old
        old NotAMap
        map RedPalletTown, A, TOWN, LANDMARK_PALLET_TOWN, M, F, P, G
        map MurcottDayCare, I, INDOOR, LANDMARK_MURCOTT, M, F, P, G
        map DayCare, I, INDOOR, LANDMARK_SPECIAL, M, F, P, G
    """))
    directory, legacy = landmarks.map_directory(layout, rows, names)
    assert legacy == {'08C7': 'RedPalletTown'}
    assert directory == {'1': {'RedPalletTown': 0x0c01}, '0': {'DayCare': 0x060b},
                         '2': {'MurcottDayCare': 0x0863}}
    reject(landmarks.map_directory, layout, rows[:-1], names)
    reject(landmarks.map_directory, layout, rows[1:2]+rows[0:1]+rows[2:], names)
    reject(landmarks.map_directory, dict(layout, DAYCARE=layout['DAY_CARE']), rows, names)
    for index, replacement in [(0, 'UnknownMap'), (3, names[0])]:
        row = list(rows[0][0])
        row[index] = replacement
        reject(landmarks.map_directory, layout, [(row, True)]+rows[1:], names)
    reject(list, landmarks.map_headers('map Broken, Header'))


def check_directory(data):
    catalog, estimate = data['catalog'], data['kanto']
    groups, legacy = catalog['headers'], catalog['legacy']
    codes = {name: int(code) for code, group in groups.items() for name in group}
    slots = [slot for group in groups.values() for slot in group.values()]
    assert len(groups) == catalog['assigned']
    assert len(codes) == len(slots) == catalog['maps']
    assert len(set(slots + [int(s, 16) for s in legacy])) == catalog['slots'] == len(slots)+len(legacy)
    assert set(legacy.values()) <= codes.keys()
    assert legacy['0805'] == 'NavelIsland' and legacy['08C7'] == 'RedPalletTown'
    assert codes['RedPalletTown'] == catalog['spawns']['SPAWN_PALLET'] == 78
    assert codes['Route55ManiacsHouse'] == codes['Route55'] == codes['Route55Cove'] == 18
    assert codes['DayCare'] != codes['MurcottDayCare']
    assert len(catalog['spawns']) == catalog['flypoints']
    blocks = catalog['kanto_blocks']
    assert len(blocks) == estimate['maps'] == sum(r['maps'] for r in catalog['kanto'].values())
    assert sum(blocks.values()) == estimate['blocks'] and min(blocks.values()) > 0
    assert len({codes[name] for name in blocks}) == catalog['kanto_labels']
    assert {codes[name] for name in blocks if name.startswith('RedSafariZone')} == {codes['RedFuchsiaCity']}


def check_slots():
    catalog = dict(maps=5, headers={'2': {'Cave': 513, 'Tower': 514, 'Gate': 515,
                                        'Town': 516, 'House': 517}},
                   legacy={'0101': 'Cave'},
                   environments={'CAVE': [513], 'DUNGEON': [514], 'GATE': [515],
                                 'TOWN': [516], 'INDOOR': [517]})
    # Cave is already available under an old key. Tower already uses a
    # room, even though its source header is a dungeon. Keep custom rooms.
    limits = dict(areas=2, fields=[dict(source=257), dict(source=0)], rooms=2,
                  room_limit=255, room_maps=[514, 0xfe02])
    assert landmarks.slot_budget(catalog, limits) == dict(assigned=2, fields=3, rooms=4)
    reject(landmarks.slot_budget, catalog, dict(limits, room_maps=[514, 514]))
    reject(landmarks.slot_budget, catalog, dict(limits, room_limit=1))
    bad = dict(catalog, environments=dict(catalog['environments'], CAVE=[513, 515]))
    reject(landmarks.slot_budget, bad, limits)
    reject(landmarks.slot_budget, dict(catalog, environments={}), limits)


def check_estimate():
    # A cave in its own district is out of scope. Two routes in a shared
    # district count one copy of its bytes and both GBC map footprints.
    fields = [dict(district=0, blocks=9, fly=True), dict(district=0, blocks=3, fly=True),
              dict(district=1, blocks=50, fly=False)]
    catalog = dict(kanto={'towns': dict(maps=3, blocks=24)}, kanto_labels=2)
    terrain = [(20, 100, 90, 10), (1, 550, 340, 100)]
    result = rom.kanto_estimate(terrain, fields, catalog)
    assert result['sample_bytes'] == 200 and result['sample'] == 12
    assert result['size'] == 400 and result['maps'] == 3
    reject(rom.kanto_estimate, terrain, fields[2:], catalog)


def check_current(folder):
    limits = json.loads((ROOT/'build/field_capacity.json').read_bytes())
    check_inventory(limits)
    image = (ROOT/'IslandWalker64.z64').read_bytes()
    files, end = rom.contents(image)
    output = folder/'current.html'
    pages = rom.assets(image, files['field.dfs'])
    counters = rom.capacity_report(pages, limits)
    rom.write_planner(output, image, files, end, None, limits, counters)
    data = read_report(output)
    assert data['hash'] == hashlib.sha256(image).hexdigest()
    assert data['total'] == end + data['current']['Available'] == len(image)
    assert data['current']['Used'] == end and data['limits'] == limits
    assert len(data['districts']) == len(counters) == limits['districts']
    assert data['air'] <= limits['air']
    check_directory(data)
    assert limits['rooms'] == save.ACTIVE_ROOMS == len(limits['room_maps'])
    assert limits['room_limit'] == 255 and limits['room_maps'][0] == 0x0101
    projection = data['catalog']['projection']
    assert projection == landmarks.slot_budget(data['catalog'], limits)
    assert (projection['fields']+projection['rooms'] ==
            limits['rooms']+limits['areas']+data['catalog']['maps']-projection['assigned'])
    assert all(0 < rig['count'] <= rig['limit'] <= rig['maximum'] for rig in data['rigs'])
    rom.write_planner(output, image, files, end, None, None, None)
    assert 'kanto' not in read_report(output)


if __name__ == '__main__':
    check_aliases()
    check_slots()
    check_estimate()
    with scratch('planner-') as directory:
        export_guards(Path(directory))
        check_current(Path(directory))
    print("Planner, landmark compatibility, current save layout and export guards passed")
