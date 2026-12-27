"""Import IslandWalker field triggers, map trainers, rods and met locations."""
import argparse
from pathlib import Path
import re

from battle_data import DIVE_MAPS, FIELD_MAPS, array, flatten, table
from battle_registry import PROJECT, Registry, constants, fixed, tokens
from landmarks import check_locations, symbols
from rivals import parse_stories


def body(text, label):
    return re.split(r"(?m)^\w+:", text.split("\n"+label+":", 1)[1], maxsplit=1)[0]


def fish(r, out):
    # FISHGROUP_JUNGLE is the third row. The data labels it Lake.
    data = r.read("data/wild/fish")
    times = list(tokens(data.split("TimeFishGroups:")[1], "dbwbw"))
    rows = []
    groups = list(tokens(data, "fishgroup"))
    carp = next(i for i,g in enumerate(groups) if g[1] == ".Magikarp_Old")
    for chance, *rods in (*groups[:4], groups[carp]):
        assert chance == "50 percent + 1"
        entries = []
        for j, rod in enumerate(rods):
            src = data.split("\n" + rod + ":", 1)[1].split("\n.", 1)[0]
            slots = []
            for threshold, level, name in tokens(src, "dbbw"):
                # Inclusive cumulative bytes from the RGBDS 'percent' macro.
                n, plus = re.fullmatch(r"(\d+) percent( \+ 1)?", threshold).groups()
                limit = int(n)*255//100 + bool(plus)
                day = night = name
                if name == "TIME_GROUP":
                    level, day, night_level, night = times[int(level)]
                    assert level == night_level
                assert day in r.species and night in r.species
                slots.append(array(["BD_"+day, "BD_"+night, level, limit]))
            assert limit == 255 and len(slots) == (3 if not j else 4)
            entries.append(array(slots))
        assert len(entries) == 3
        rows.append("{\n        " + ",\n        ".join(entries) + "\n    }")
    assert len(rows) == 5
    table(out, "FishSlot fish_slots[][3][4]", rows)


def met_locations(r, out):
    # Caught data retains the index into Landmarks, not the area or the
    # current trainer's destination. Keep even the routes outside the build.
    lines = r.read("data/maps/landmarks")
    entries = list(tokens(lines, "landmark"))
    names = dict(re.findall(r'(?m)^(\w+):\s+db\s+"([^@"]+)@', lines))
    def display(key):
        name = names[key].replace("<BSP>", " ").title()
        return (name.replace("'S ", "'s ").replace("Mt.Moon", "Mt. Moon")
                .replace("No.4", "No. 4").replace("Interpol Hq", "Interpol HQ")
                .replace("#Ball", r"Pok\303\251 Ball"))
    labels = ['"Unknown"'] + [f'"{display(row[2])}"' for row in entries[1:]]
    check_locations(r.source)
    if len(labels) != len(symbols(r.source)):
        raise ValueError('A location name is missing from the IslandWalker landmark table')
    table(out, "char *const met_names[]", labels, 4)


def triggers(r, out):
    data = r.read("data/wild/treemons")
    names = flatten(data.split("assert_table_length")[0], "dw")
    ids = constants(r.read("constants/pokemon_data_constants"), "TREEMON_SET_NONE")
    maps = r.read("data/wild/treemon_maps")
    targets = [dict(tokens(maps.split(name+"MonMaps:")[1].split("db -1", 1)[0], "treemon_map"))
               for name in ("Tree", "Rock", "Sky", "Depths")]
    used = {}
    sets = []
    tree_species = set()

    def group(label, tree):
        if not label:
            return 0
        if label not in used:
            tag = names[ids[label]]
            slots = []
            cutoff = 0
            for weight, level, name in tokens(body(data, tag), "dbbw"):
                assert name in r.species
                if tree:
                    tree_species.add(name)
                cutoff += int(weight)
                slots.append(array(["BD_"+name, level, cutoff]))
            # Navel has three tree species and the two underwater rock
            # maps have only two slots. The last limit always ends a roll.
            assert 0 < len(slots) <= 5 and cutoff == 100, (tag, slots)
            sets.append(array(slots))
            used[label] = len(sets)
        return used[label]

    landmarks = constants(r.read("constants/landmark_constants"))
    fish_ids = constants(r.read("constants/map_data_constants"), "FISHGROUP_NONE")
    metadata = {row[0]: row for row in tokens(r.read("data/maps/maps"), "map")}
    rows = []
    for key, area, script in FIELD_MAPS:
        record = metadata[script]
        fishing = 5 if record[7] == "FISHGROUP_MAGIKARP" else fish_ids[record[7]]
        assert 0 <= fishing <= 5
        fields = [landmarks[record[3]], fishing]
        fields += [group(tbl.get(area), i == 0) for i, tbl in enumerate(targets)]
        rows.append(f"[{key}] = " + array(fields))
    table(out, "FieldArea field_areas[AREAS]", rows)
    rocks = [f"[{key}] = {group(targets[1][area], False)}"
             for key, area in DIVE_MAPS if area in targets[1]]
    table(out, "uint8_t submerged_rocks[AREAS]", rocks)
    out.append(f"enum {{ DIVE_LANDMARK={landmarks['LANDMARK_UNDERWATER']} }};\n")
    table(out, "FieldSlot field_slots[][5]", sets)

    asleep = r.read("data/wild/treemons_asleep")
    sleepers = {}
    for period, mask in (("Morn", 1), ("Day", 2), ("Nite", 12)):
        for name in flatten(body(asleep, "AsleepTreeMons"+period), "dw"):
            if name in tree_species:
                sleepers[name] = sleepers.get(name, 0) | mask
    table(out, "TreeSleep tree_sleep[]", [array(["BD_"+key, mask]) for key, mask in sleepers.items()])
    turns = fixed(r.read("constants/battle_constants"), "TREEMON_SLEEP_TURNS")
    out.append(f"enum {{ TREE_SLEEP_TURNS={turns} }};\n")


def dive_sites(r, out):
    # Surface callbacks give the negative of these underwater offsets.
    # Item bits keep GBC ball order followed by the two hidden treasures.
    # Rocks have only temporary state and follow the five permanent bits.
    rows = []
    for area, name, x, z in (("ROUTE56_WEST","Route56West",0,0),
                            ("GRAPEFRUITS","SevenGrapefruits",22,-2),
                            ("ROUTE58","Route58",18,4)):
        above = r.read("maps/" + name)
        below = r.read("maps/" + name + "Underwater")
        for src, dx, dz in ((above,-x,-z), (below,x,z)):
            [row] = tokens(src, "divemap")
            assert list(map(int, row[1:] or (0,0))) == [dx,dz]
        for obj in tokens(below, "object_event"):
            script = body(below, obj[11])
            if obj[9] == "OBJECTTYPE_ITEMBALL":
                [[item]] = tokens(script, "itemball")
                assert item in r.items
                item = "BAG_" + item
            else:
                assert obj[3] == "SPRITEMOVEDATA_SMASHABLE_ROCK" and "jumpstd SmashRockScript" in script
                item = 0
            rows.append(array([area, *obj[:2], 0, item]))
        for i, j, kind, label in tokens(below, "bg_event"):
            [[item, _]] = tokens(body(below, label), "hiddenitem")
            assert kind == "BGEVENT_ITEM" and item in r.items
            rows.append(array([area, i, j, 1, "BAG_" + item]))
    assert len(rows) == 10 and all(("BAG_" in row) == (i < 5) for i,row in enumerate(rows))
    out.append("const DiveSite dive_sites[DIVE_SITES] = {")
    out.extend(f"    {row}," for row in rows)
    out.append("};\n")


def trainers(r, out):
    # The same ordered dictionary drives tools/rivals.py. Do not change the
    # exhibition roster or duplicate its team records in the map tables.
    _, _, _, teams = parse_stories(r)
    ids = {key: f"TRAINER_STORY_FIRST+{i}" for i, key in enumerate(teams)}
    targets = {}
    seen = set()
    rows = []
    ranges = []
    for key, _, script in (*FIELD_MAPS, ("ENCOUNTER_MIKAN_GYM", "", "MikanGym")):
        source = r.read("maps/"+script)
        first = len(rows)
        for pair in tokens(source, "loadtrainer"):
            targets[tuple(pair)] = script
        for obj, fields in enumerate(tokens(source.split("def_object_events", 1)[-1], "object_event"), 1):
            if fields[9] != "OBJECTTYPE_TRAINER":
                continue
            x, y = fields[:2]
            move = fields[3].split("SPRITEMOVEDATA_", 1)[1]
            face = spin = 0
            if move.startswith("STANDING_"):
                face = ("DOWN", "UP", "LEFT", "RIGHT").index(move[9:])
            else:
                spin = 1 + ("SPINRANDOM_SLOW", "SPINRANDOM_FAST", "SPINCLOCKWISE",
                            "RUN_SQUARE", "RUN_LEFT_RIGHT", "SPINCOUNTERCLOCKWISE").index(move)
            periods = fields[7]
            mask = 15 if periods == "-1" else sum(1 << r.times.index(t.strip()) for t in periods.split("|"))
            sight, label = fields[10:12]
            script_block = source.split("\n"+label+":", 1)[1]
            pair = tuple(next(tokens(script_block, "trainer"))[:2])
            assert pair in ids and pair not in seen
            seen.add(pair)
            rows.append(array([x, y, sight, face, spin, ids[pair], obj, mask]))
        if first < len(rows):
            ranges.append(f"[{key if key != 'ENCOUNTER_MIKAN_GYM' else 'AREAS'}] = " +
                          array([first, len(rows)-first]))
    # encounter.c checks the exact active count against CH_ORDINARY.
    assert 68 <= len(rows) <= 516
    table(out, "EncounterTrainer field_trainers[]", rows)
    table(out, "FieldRange field_ranges[AREAS+1]", ranges)
    rows = []
    for name, cls, trainer, script in (
        ("GRUNT", "GRUNTM", "GRUNTM_1", "TangeloIsland"),
        ("TRACEY", "TRACEY1", "TRACEY_1", "TangeloIsland"),
        ("CROSS", "CROSS1", "CROSS_1", "TangeloJungle"),
        ("CISSY", "CISSY", "CISSY1", "MikanGym"),
        ("BROCK", "BROCK", "BROCK1", "CrystalCaveB1F"),
        ("PRIMA", "LORELEI1", "LORELEI_1", "Route55"),
        ("FUKUHARA_TRACEY", "TRACEY1", "TRACEY_2", "FukuharaNo41F"),
        ("NAVEL_CROSS", "CROSS1", "CROSS_MT_NAVEL", "MtNavel2F"),
        ("DANNY", "DANNY", "DANNY1", "NavelGym"),
    ):
        normal = (cls, trainer)
        assert targets[normal] == script
        alternate = cls, trainer+"_CM"
        change = targets.get(alternate) == script
        assert change == (name not in ("GRUNT", "TRACEY", "BROCK"))
        rows.append(f"[ENCOUNTER_{name}] = " + array([ids[normal], ids[alternate if change else normal]]))
    table(out, "uint16_t story_trainers[ENCOUNTER_STORIES][2]", rows)


def extract(r):
    out = [r.banner.replace("battle_data.py", "encounters.py")]
    for emit in (fish, triggers, trainers, dive_sites, met_locations):
        emit(r, out)
    return "\n".join(out).encode("ascii")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", nargs="?", type=Path, default=Path.home() / "IslandWalker")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    output = PROJECT / "src/encounter_tables.inc"
    content = extract(Registry(args.source))
    if args.check:
        if output.read_bytes() != content:
            raise SystemExit("Source mismatch in " + output.name)
    else:
        output.write_bytes(content)
    print(output.name, len(content), "bytes")
