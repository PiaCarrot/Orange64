"""Import IslandWalker field triggers, map trainers, rods and met locations."""
import argparse
from pathlib import Path
import re

from battle_data import FIELD_MAPS, array, flatten, table
from battle_registry import PROJECT, Registry, constants, fixed, tokens
from rivals import parse_stories


def body(text, label):
    return re.split(r"(?m)^\w+:", text.split("\n"+label+":", 1)[1], maxsplit=1)[0]


def fish(r, out):
    # FISHGROUP_JUNGLE is the third row. The data labels it Lake.
    data = r.read("data/wild/fish")
    times = list(tokens(data.split("TimeFishGroups:")[1], "dbwbw"))
    rows = []
    for chance, *rods in list(tokens(data, "fishgroup"))[:4]:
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
    assert len(rows) == 4
    table(out, "FishSlot fish_slots[][3][4]", rows)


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
            assert len(slots) == 5 and cutoff == 100, (tag, slots)
            sets.append(array(slots))
            used[label] = len(sets)
        return used[label]

    landmarks = constants(r.read("constants/landmark_constants"))
    fish_ids = constants(r.read("constants/map_data_constants"), "FISHGROUP_NONE")
    metadata = {row[0]: row for row in tokens(r.read("data/maps/maps"), "map")}
    rows = []
    for key, area, script in FIELD_MAPS:
        record = metadata[script]
        fishing = fish_ids[record[7]]
        assert 1 <= fishing <= 4
        fields = [landmarks[record[3]], fishing]
        fields += [group(tbl.get(area), i == 0) for i, tbl in enumerate(targets)]
        rows.append(f"[{key}] = " + array(fields))
    table(out, "FieldArea field_areas[AREAS]", rows)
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
                spin = 1 + ("SPINRANDOM_SLOW", "SPINRANDOM_FAST", "SPINCLOCKWISE").index(move)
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
    assert len(rows) == 25
    table(out, "EncounterTrainer field_trainers[]", rows)
    table(out, "FieldRange field_ranges[AREAS+1]", ranges)
    rows = []
    for name, cls, trainer, script in (
        ("GRUNT", "GRUNTM", "GRUNTM_1", "TangeloIsland"),
        ("TRACEY", "TRACEY1", "TRACEY_1", "TangeloIsland"),
        ("CROSS", "CROSS1", "CROSS_1", "TangeloJungle"),
        ("CISSY", "CISSY", "CISSY1", "MikanGym"),
    ):
        normal = (cls, trainer)
        assert targets[normal] == script
        alternate = cls, trainer+"_CM"
        change = targets.get(alternate) == script
        assert change == (name in ("CROSS", "CISSY"))
        rows.append(f"[ENCOUNTER_{name}] = " + array([ids[normal], ids[alternate if change else normal]]))
    table(out, "uint8_t story_trainers[ENCOUNTER_STORIES][2]", rows)


def extract(r):
    out = [r.banner.replace("battle_data.py", "encounters.py")]
    for emit in (fish, triggers, trainers):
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
