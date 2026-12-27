"""Rebuild the N64 battle registry directly from the IslandWalker RGBDS sources.

Run python3 tools/battle_data.py ~/IslandWalker or append --check to verify the
checked-in tables without writing anything. No Game Boy ROM or assembler needed.
"""
import argparse
from collections import Counter
from pathlib import Path
import re

from battle_registry import PROJECT, Registry, display, fixed, tokens


def array(values):
    return "{" + ", ".join(map(str, values)) + "}"


def ids(values):
    return array("BD_" + v for v in values)


def table(out, declaration, values, width=1):
    rows = list(map(str, values))
    out.append("static const " + declaration + " = {")
    out.extend("    " + ", ".join(rows[i:i+width]) + "," for i in range(0, len(rows), width))
    out.extend(["};", ""])


def flatten(data, command):
    return [value for row in tokens(data, command) for value in row]


def strings(strings_in):
    for text in strings_in:
        assert text and '"' not in text and '\\' not in text and text.isascii(), text
        yield '"' + text + '"'


def emit_species(r, out):
    # Follow the include order of BaseData, including regional and Mega forms.
    def includes(source):
        return re.findall(r'(?m)^\s*INCLUDE "([^"]+)\.asm"', source)
    paths = [path for index in includes(r.read("data/pokemon/base_stats"))
             for path in includes(r.read(index))]
    # The 16-bit BaseExpTable is used by home/pokemon.asm instead of the old
    # one-byte base stat field. Body data is already in dm and hectograms.
    exp = flatten(r.read("data/pokemon/base_exp"), "dw")
    body = list(tokens(r.read("data/pokemon/body_data_metric"), "dw"))
    # GetSpeciesWeight reads the other table directly. Reconstructing it
    # from rounded Pokedex kg changes Low Kick after two weight reductions.
    original = list(tokens(r.read("data/pokemon/body_data"), "dw"))
    hidden = flatten(r.read("data/pokemon/hidden_abilities"), "db")
    regional = dict(pair for pair in tokens(r.read("data/items/orange_wild_berries"), "dw")
                    if len(pair) == 2)
    size = len(r.species)
    assert len(paths) == len(exp) == len(body) == len(original) == len(hidden) == size
    machine_id = {name: i for i, name in enumerate(r.machines)}
    stride = (len(machine_id) + 7) // 8
    rows, compatibility = [], []
    for key, index in r.species.items():
        i = index - 1
        data = r.read(paths[i])
        zero, stats, types, catch, _, gender, hatch, ability, growth = tokens(data, "db")
        held, drop = tokens(data, "dw")
        [ev] = tokens(data, "evs")
        [eggs] = tokens(data, "dn")
        height, weight = body[i]
        _, battle_weight = original[i]
        assert 1 <= int(battle_weight) <= 65535
        assert zero == ["0"] and len(stats) == len(ev) == 6 and 1 <= sum(map(int, ev)) <= 3
        assert len(types) == len(held) == len(ability) == len(eggs) == 2
        assert all(v in r.types for v in types) and all(v in r.eggs for v in eggs)
        assert all(v in r.abilities for v in ability + [hidden[i]])
        assert all(v in r.items for v in held + drop) and len(drop) == 1
        assert gender[0] in r.genders and growth[0] in r.growth
        assert all(0 <= int(n) <= 255 for n in stats + ev + catch + hatch)
        assert all(0 <= int(n) <= 65535 for n in body[i] + [exp[i]])
        fields = ['"' + r.names[index] + '"', 'BD_' + key, exp[i], *stats, array(ev), ids(types),
                  catch[0], 'BD_' + growth[0], 'BD_' + gender[0], ids(ability + [hidden[i]]),
                  ids(regional.get(v, v) for v in held), 'BD_' + drop[0], weight, height, battle_weight,
                  'BD_BASE_HAPPINESS', hatch[0], ids(eggs)]
        rows.append(array(fields))
        bits = [0] * stride
        assert len(re.findall(r'(?m)^\s*tmhm\b', data)) == 1
        for move in flatten(data, 'tmhm'):
            bit = machine_id[move]
            bits[bit // 8] |= 1 << (bit % 8)
        compatibility.append(array(f'0x{x:02x}' for x in bits))
    table(out, "BdSpecies roster[BD_NUM_POKEMON]", rows)
    table(out, "uint16_t form_parent[BD_NUM_POKEMON-BD_FORM_POKEMON+1]", r.base[r.form_first:], 16)
    dex_order = flatten(r.read("data/pokemon/dex_order_new"), "dw")
    assert len(dex_order) == size and set(dex_order) == set(r.species)
    stars = {"★": 65535, "☆": 65534}
    dex = [stars[s] if s in stars else int(s) for s in r.dex[1:]]
    table(out, "uint16_t dex_numbers[BD_NUM_POKEMON]", dex, 16)
    table(out, "uint16_t dex_order[BD_NUM_POKEMON]", (r.species[s] for s in dex_order), 16)
    # Use the same stable order as the gallery. Equal spellings keep
    # the regional family order with base first and increasing form ID.
    order = {r.species[s]: i for i, s in enumerate(dex_order)}
    assert set(list(order)[:r.form_first - 1]) == set(range(1, r.form_first))
    regional_order = sorted(order, key=lambda i: (order[r.root(i)], i))
    alphabetic = sorted(regional_order, key=lambda i: r.names[i].encode("utf8"))
    table(out, "uint16_t dex_alpha[BD_NUM_POKEMON]", alphabetic, 16)

    # Each entry holds the next alternate in its family, relative to the
    # first form ID. Zero ends the chain. No per-cartridge save data.
    assert size - r.form_first + 1 <= 255
    links = [0] * (size + 1)
    for i in range(size, r.form_first-1, -1):
        family = r.root(i)
        links[i] = links[family]
        links[family] = i - r.form_first + 1
    table(out, "uint8_t dex_next[BD_NUM_POKEMON+1]", links, 20)
    table(out, "uint16_t machines[BD_NUM_TMS+BD_NUM_HMS+BD_NUM_TUTORS]",
          ("BD_" + s for s in machine_id), 6)
    table(out, "uint8_t machine_bits[BD_NUM_POKEMON][(BD_NUM_TMS+BD_NUM_HMS+BD_NUM_TUTORS+7)/8]",
          compatibility)
    names = flatten(r.read("data/abilities/names"), "db")
    assert len(names) == len(r.abilities)
    table(out, "char *const ability_names[BD_NUM_ABILITIES+1]", strings(map(display, names)), 5)


def emit_growth(r, out):
    data = r.read("data/growth_rates")
    coeff = list(tokens(data, "growth_rate"))
    assert len(coeff) == len(r.growth)
    table(out, "Growth growth_rates[]", map(array, coeff))
    for curve in ["Erratic", "Fluctuating"]:
        section = data.split(curve + "Experience:", 1)[1].split("Experience:", 1)[0]
        values = list(map(int, flatten(section, "dt")))
        assert len(values) == 100 and values == sorted(values) and not values[0]
        table(out, "uint32_t " + curve.lower() + "_xp[BD_LEVEL_CAP]", values, 10)


def emit_types(r, out):
    names = [(f'[BD_{k}] = "' + (k.replace('_TYPE', '').title() if k != 'CURSE_TYPE' else "???")
              + '"') for k in r.types]
    table(out, "char *const type_names[]", names)
    # Preserve sparse type IDs. Only non-neutral matchups cost storage.
    entries = [row for row in tokens(r.read('data/types/type_matchups'), 'db') if len(row) == 3]
    assert len({(a, b) for a, b, _ in entries}) == len(entries)
    constants = r.read("constants/battle_constants")
    offsets, pairs = [], []
    for i in range(max(r.types.values()) + 1):
        offsets.append(len(pairs))
        for attack, defense, factor in entries:
            if r.types[attack] == i:
                pairs.append(array(["BD_" + defense, fixed(constants, factor)]))
    offsets.append(len(pairs))
    assert len(pairs) == len(entries) < 256
    table(out, "Match matchup[]", pairs, 4)
    table(out, "uint8_t match_offset[]", offsets, 15)


def terminated(data, command="dw", end="-1"):
    values = flatten(data, command)
    return values[:values.index(end)]


def emit_moves(r, out):
    def source(name):
        return r.read("data/moves/" + name)

    # These lists are hand-curated in the game. Do not infer contact, bullet,
    # sound, bite or punch by the displayed name or the move's damage class.
    flags = {}
    for flag, path in (("CONTACT", "contact_moves"), ("SOUND", "sound_moves"),
                       ("BULLET", "bulletproof_moves"), ("HIGH_CRIT", "critical_hit_moves")):
        flags[flag] = set(terminated(source(path)))
    for verb in ("metronome", "assist", "sleep_talk", "mirror_move", "copycat"):
        flags["NO_" + verb.upper()] = set(terminated(source(verb + "_exception_moves")))
    boost = source("ability_boost_moves")
    for flag, label in (("PUNCH", "Punching"), ("BITE", "Biting"), ("PULSE", "Pulse"),
                        ("SLICE", "Slicing"), ("RECKLESS", "RecklessBoost")):
        flags[flag] = set(terminated(boost.split(label + "Moves:")[1]))
    flags["WIND"] = set(terminated(r.read("engine/abilities/wind_power").split("\n.Moves:")[1]))
    flags["POWDER"] = set(terminated(r.read("engine/abilities/weather_effects").split("\n.PowderMoves")[1]))
    # CheckHit calls ModernMoveAlwaysHits separately from the EFFECT_ALWAYS_HIT
    # comparison. Conditional overrides (Minimize, Poison-type Toxic) are
    # evaluated by battle.c because they depend on the current field state.
    hit = r.read("engine/battle/move_effects/modern_accuracy").split("ModernMoveAlwaysHits:")[1]
    flags["ALWAYS_HIT"] = set(terminated(hit.split("\n.Moves")[1]))
    snatch = set(terminated(source("snatchable_effects"), "db"))
    assert snatch <= r.effects.keys()
    assert all(values <= r.moves.keys() for values in flags.values())
    pairs = flatten(source("targets"), "dn")  # NO_MOVE is the first high nibble
    assert len(pairs) == len(r.moves) and pairs[0] == "MOVE_TARGET_SELECTED"
    names = flatten(source("names"), "li")
    data = list(tokens(source("moves"), "move"))
    assert len(data) == len(names) == len(pairs)-1
    priorities = dict(tokens(source("effects_priorities"), "move_priority"))
    assert priorities.keys() <= r.moves.keys()
    rows = []
    for key, index in r.moves.items():
        if not index:
            continue
        effect, power, kind, category, accuracy, pp, chance = data[index-1]
        assert effect in r.effects and kind in r.types and category in r.categories
        assert pairs[index] in r.targets
        bits = [flag for flag, members in flags.items() if key in members]
        if category == "STATUS" and effect in snatch:
            bits.append("SNATCHABLE")
        if effect in ("EFFECT_RECOIL_HIT", "EFFECT_FLARE_BLITZ", "EFFECT_VOLT_TACKLE"):
            bits.append("RECOIL")
        if effect == "EFFECT_ALWAYS_HIT" and key not in flags["ALWAYS_HIT"]:
            bits.append("ALWAYS_HIT")
        name = display(names[index-1])
        # Expand the Game Boy's single-word abbreviations for the wider
        # N64 tiles. tests/move_labels.py measures the same font as Fight.
        if key in {
            "DAZZLING_GLEAM", "GRASSY_TERRAIN", "MISTY_TERRAIN", "ELECTRIC_TERRAIN",
            "PSYCHIC_TERRAIN", "PSYSHIELD_BASH", "PHANTOM_FORCE", "SHELL_SIDE_ARM",
            "STRANGE_STEAM", "FREEZING_GLARE", "THUNDEROUS_KICK", "INFERNAL_PARADE",
            "CHILLY_RECEPTION", "BITTER_MALICE", "BANEFUL_BUNKER", "SPECTRAL_THIEF",
            "DOUBLE_IRON_BASH", "METEOR_ASSAULT", "MISTY_EXPLOSION", "KOWTOW_CLEAVE",
            "DRAINING_KISS", "DISARMING_VOICE", "HEADLONG_RUSH", "DRAGON_HAMMER",
            "PSYCHIC_FANGS",
        }:
            name = key.replace("_", " ").title()
        elif key == "SOLARBEAM":
            name = "Solar Beam"
        elif key == "BABY_DOLL_EYES":
            name = "Baby-Doll Eyes"
        rows.append(array(['"' + name + '"', 'BD_' + key, 'BD_' + effect, power,
                           'BD_' + kind, 'BD_' + category, accuracy, pp, chance,
                           priorities.get(key, 0), 'BD_' + pairs[index],
                           " | ".join("BD_MOVE_" + v for v in bits) or "0"]))
    table(out, "BdMove techniques[BD_NUM_ATTACKS]", rows)


def evo_value(r, text):
    if "|" in text:
        return " | ".join(evo_value(r, field.strip()) for field in text.split("|"))
    if text == "-1":
        return "UINT16_MAX"
    if text.isdigit():
        return text
    assert any(text in ids for ids in (r.items, r.species, r.triggers, r.moves, r.types)), text
    return "BD_" + text


def learnsets(r):
    for suffix in ("kanto", "johto", "hoenn", "form"):
        data = r.read("data/pokemon/evos_attacks_" + suffix)
        labels = re.split(r"(?m)^\s*(\w+):{1,2}.*$", data)
        blocks = dict(zip(labels[1::2], labels[2::2]))
        # A pointer may be shared, notably by Mega Charizard X and Y.
        for [label] in tokens(data, "dw"):
            evo, moves, _ = re.split(r"(?m)^\s*db\s+0\b.*$", blocks[label], maxsplit=2)
            rows = []
            for raw in evo.splitlines():
                line = raw.partition(";")[0].strip()
                if not line:
                    continue
                cmd, args = line.split(None, 1)
                assert cmd in ("evolve", "dbbw", "dbww"), line
                method, *params, target = re.split(r"\s*,\s*", args)
                assert method in r.methods and target in r.species and len(params) <= 3
                args = [evo_value(r, v) for v in params] + ["0"] * (3-len(params))
                rows.append(array(["BD_" + target, *args, "BD_" + method]))
            attacks = tuple((int(lv), r.moves[m]) for lv, m in tokens(moves, "dbw"))
            assert attacks and all(1 <= lv <= 100 and move > 0 for lv, move in attacks)
            assert all(count <= 4 for lv, count in Counter(lv for lv, _ in attacks).items() if lv > 1)
            yield rows, attacks


def emit_evolution(r, out):
    # A 16-bit word fits a source level (1..100) and move (1..569)
    # combined in base NUM_ATTACKS+1. Deduplicate whole identical lists
    # rather than deduplicating moves inside them. FillMoves is order-sensitive.
    width = len(r.moves)
    assert 101 * width <= 65536
    lessons, offsets, unique = [], [], {}
    evolution, starts = [], [0]
    num_lessons = 0
    for rows, attacks in learnsets(r):
        evolution.extend(rows)
        starts.append(len(evolution))
        num_lessons += len(attacks)
        if attacks not in unique:
            unique[attacks] = len(lessons)
            lessons.extend(lv * width + move for lv, move in attacks)
            lessons.append(0)
        offsets.append(unique[attacks])
    assert len(offsets) == len(r.species) and len(lessons) < 65536 and len(evolution) < 65536
    table(out, "uint16_t learn_start[BD_NUM_POKEMON]", offsets, 12)
    table(out, "uint16_t learn_words[]", lessons, 12)
    table(out, "uint16_t evo_start[BD_NUM_POKEMON+1]", starts, 14)
    table(out, "BdEvolution evolutions[]", evolution)

    data = r.read("data/pokemon/evolution_moves")
    pointers = flatten(data.split('assert_table_length')[0], 'dw')
    assert len(pointers) == len(r.species)
    parts = re.split(r"(?m)^(\.\w+):.*$", data)
    moves, lists = [], {}
    for label, block in zip(parts[1::2], parts[2::2]):
        row = terminated(block, end="NO_MOVE")
        assert len(row) <= 4 and all(v in r.moves for v in row)
        lists[label] = len(moves)
        moves.extend([r.moves[v] for v in row] + [0])
    assert len(moves) < 65536
    table(out, "uint16_t evo_moves_start[BD_NUM_POKEMON]", (lists[p] for p in pointers), 16)
    table(out, "uint16_t evo_moves[]", moves, 16)

    mega = r.read("engine/battle/mega_evolution").split("MegaEvolutionTable:")[1]
    pairs = list(tokens(mega.split("FindMegaEvolution:")[0], "dw"))
    assert pairs.pop() == ["0"]
    assert len(set(tuple(t[:2]) for t in pairs)) == len(pairs)
    assert "cphl16 DRAGONITE_PARTNER" in mega and "ld hl, DRAGONITE" in mega
    assert all(s in r.species and i in r.items and v in r.species for s, i, v in pairs)
    table(out, "MegaRule mega_rules[]", map(ids, pairs))
    print(f"{num_lessons} level moves, {len(unique)} unique lists, "
          f"{len(evolution)} evolution rules, {len(pairs)} Mega rules")


# Designated C initializer, original encounter ID, original object script.
# The Hangar extension has no corresponding GBC encounter table.
FIELD_MAPS = (
    ("VALENCIA", "VALENCIA_ISLAND", "ValenciaIsland"),
    ("ROUTE", "ROUTE_49", "Route49"),
    ("NORTH", "ROUTE_49_NORTH", "Route49North"),
    ("TANGELO", "TANGELO_ISLAND", "TangeloIsland"),
    ("ROUTE50", "ROUTE_50", "Route50"),
    ("ROUTE51", "ROUTE_51", "Route51"),
    ("JUNGLE", "TANGELO_JUNGLE", "TangeloJungle"),
    ("ROUTE52", "ROUTE_52", "Route52"),
    ("MIKAN", "MIKAN_ISLAND", "MikanIsland"),
    ("RANCH", "MIKAN_RANCH", "MikanRanch"),
    ("THICKET", "MIKAN_THICKET", "MikanThicket"),
    ("ALTERING_CAVE", "ALTERING_CAVE", "AlteringCave"),
    ("ROUTE53", "ROUTE_53", "Route53"),
    ("ROUTE54", "ROUTE_54", "Route54"),
    ("MANDARIN", "MANDARIN_NORTH", "MandarinNorth"),
    ("ROUTE68_SOUTH", "ROUTE_68_SOUTH", "Route68South"),
    ("MILLSWEET", "MILLSWEET_CAMP", "MillsweetCamp"),
    ("SUNBURST", "SUNBURST_ISLAND", "SunburstIsland"),
    ("CRYSTAL_1F", "CRYSTAL_CAVE_1F", "CrystalCave1F"),
    ("CRYSTAL_B1F", "CRYSTAL_CAVE_B1F", "CrystalCaveB1F"),
    ("CRYSTAL_GATE", "CRYSTAL_CAVE_GATE", "CrystalCaveGate"),
    ("CRYSTAL_B2F", "CRYSTAL_CAVE_B2F", "CrystalCaveB2F"),
    ("CRYSTAL_TREASURE", "CRYSTAL_CAVE_B2F_TREASURE_ROOM", "CrystalCaveB2FTreasureRoom"),
    ("ROUTE55", "ROUTE_55", "Route55"),
    ("ROUTE55_COVE", "ROUTE_55_COVE", "Route55Cove"),
    ("PINKAN", "PINKAN_ISLAND", "PinkanIsland"),
    ("ROUTE56_WEST", "ROUTE_56_WEST", "Route56West"),
    ("FUKUHARA", "FUKUHARA_NO_4", "FukuharaNo4"),
    ("ROUTE56_EAST", "ROUTE_56_EAST", "Route56East"),
    ("KINNOW", "KINNOW_ISLAND", "KinnowIsland"),
    ("ROUTE57", "ROUTE_57", "Route57"),
    ("OVALE", "UNNAMED_ISLAND_1", "UnnamedIsland1"),
    ("GRAPEFRUITS", "SEVEN_GRAPEFRUITS", "SevenGrapefruits"),
    ("ROUTE58", "ROUTE_58", "Route58"),
    ("ROUTE58_EAST", "ROUTE_58_EAST", "Route58East"),
    ("NAVEL", "NAVEL_ISLAND", "NavelIsland"),
    ("ROUTE59", "ROUTE_59", "Route59"),
    ("MORO", "MORO_ISLAND", "MoroIsland"),
    ("FUKUHARA_1F", "FUKUHARA_NO_4_1F", "FukuharaNo41F"),
    ("FUKUHARA_TUNNEL", "FUKUHARA_1F_TUNNEL", "Fukuhara1FTunnel"),
    ("FUKUHARA_2F", "FUKUHARA_F2", "FukuharaF2"),
    ("FUKUHARA_B1F", "FUKUHARA_NO_4_BF1", "FukuharaNo4BF1"),
    ("FUKUHARA_B2F", "FUKUHARA_NO_4_BF2", "FukuharaNo4BF2"),
    ("FUKUHARA_B3F", "FUKUHARA_NO_4_BF3", "FukuharaNo4BF3"),
    ("FUKUHARA_PAST", "FUKUHARA_NO_4_PAST", "FukuharaNo4Past"),
    ("FUKUHARA_2F_PAST", "FUKUHARA_2F_PAST", "Fukuhara2FPast"),
    ("NAVEL_1F", "MT_NAVEL_1F", "MtNavel1F"),
    ("NAVEL_2F", "MT_NAVEL_2F", "MtNavel2F"),
    ("NAVEL_B1F", "MT_NAVEL_B1F", "MtNavelB1F"),
    ("NAVEL_GYM", "NAVEL_GYM", "NavelGym"),
)

# A dive keeps the surface area's position and uses the original submerged
# map's kelp and rock tables. The Crystal Cave crossing has neither.
DIVE_MAPS = (
    ("ROUTE55", "ROUTE_55_UNDERWATER"),
    ("ROUTE56_WEST", "ROUTE_56_WEST_UNDERWATER"),
    ("ROUTE58", "ROUTE_58_UNDERWATER"),
    ("GRAPEFRUITS", "SEVEN_GRAPEFRUITS_UNDERWATER"),
)


def emit_wild(r, out):
    probabilities = r.read("data/wild/probabilities")
    for medium in ("Grass", "Water"):
        def weights(prefix):
            name = prefix + medium + "MonProbTable:"
            section = probabilities.split("\n" + name)[1].split("assert_table_length")[0]
            values = list(map(int, flatten(section, "db")))
            assert sum(values) == 100 and all(v > 0 for v in values)
            return values
        plain, lure = weights(""), weights("Lure")
        assert len(lure) < len(plain)
        kind = medium.lower()
        data = r.read("data/wild/johto_" + kind)
        periods, slots, known = [], [], {}
        blocks = {}
        for key, area, _ in FIELD_MAPS:
            parts = re.split(r'(?m)^\s*def_' + kind + r'_wildmons\s+' + area + r'\b', data)
            if len(parts) > 1:
                assert len(parts) == 2
                blocks[key] = parts[1].split("end_" + kind + "_wildmons", 1)[0]
        assert len(blocks) == (27 if kind == "grass" else 28), (kind, list(blocks))
        if kind == "grass":
            # The six Blocks select the ordinary and five alternate swarms.
            swarms = r.read("data/wild/swarm_grass") + "\n" + r.read("data/wild/swarm_grass_alt")
            for offset, area in ((0, "ALTERING_CAVE"), (6, "PINKAN_ISLAND")):
                pieces = re.split(r'(?m)^\s*map_id\s+' + area + r'\b', swarms)[1:]
                assert len(pieces) == 6
                for i, block in enumerate(pieces):
                    blocks[f"AREAS+{offset+i}"] = re.split(r'(?m)^\s*(?:db\s+-1|map_id\b)', block)[0]
            for i, (_, area) in enumerate(DIVE_MAPS, 12):
                dive = data.split("def_grass_wildmons " + area, 1)[1]
                blocks[f"AREAS+{i}"] = dive.split("end_grass_wildmons", 1)[0]
            table(out, "uint8_t dive_maps[]", [key for key, _ in DIVE_MAPS], len(DIVE_MAPS))
        # Preserve species repeats, levels and source order. Index distinct
        # groups instead of individual slots so an 8-bit offset still fits.
        for key, block in blocks.items():
            # Newer surf tables share one list across the three periods.
            block = re.sub(r'(?ms)^[ \t]*rept\s+3\b[^\n]*\n(.*?)^[ \t]*endr\b',
                           lambda match: match[1] * 3, block)
            [rates] = tokens(block, "db")
            entries = tuple((int(lv), mon) for lv, mon in tokens(block, "dbw"))
            assert len(rates) == 3 and len(entries) == len(plain)*3, (key, rates, len(entries))
            assert all(1 <= lv <= 100 and mon in r.species for lv, mon in entries)
            phases = []
            for t, rate in enumerate(rates):
                assert rate.endswith(" percent")
                group = entries[t*len(plain):(t+1)*len(plain)]
                if group not in known:
                    known[group] = len(known)
                    slots.extend(array(["BD_" + mon, lv]) for lv, mon in group)
                phases.append(array([int(rate.split()[0]), known[group]]))
            periods.append(f"[{key}] = " + array(phases))
        assert len(known) <= 256
        size = f"AREAS+{12+len(DIVE_MAPS)}" if kind == "grass" else "AREAS"
        table(out, f"WildPeriod {kind}_periods[{size}][3]", periods)
        table(out, f"BdEncounter {kind}_slots[]", slots, 3)
        table(out, f"uint8_t {kind}_weights[2][{len(plain)}]",
              [array(plain), array([0] * (len(plain)-len(lure)) + lure)])


def extract(r):
    out = [r.banner, '_Static_assert(BD_LEVEL_CAP == 100, "level-up tables");', ""]
    for emit in (emit_species, emit_growth, emit_types, emit_moves, emit_evolution, emit_wild):
        emit(r, out)
    return {"battle_data_ids.inc": r.header(), "battle_data_tables.inc": "\n".join(out)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", nargs="?", type=Path, default=Path.home() / "IslandWalker")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    registry = Registry(args.source)
    for filename, body in extract(registry).items():
        output = PROJECT / "src" / filename
        content = body.encode("ascii")
        if args.check:
            if output.read_bytes() != content:
                raise SystemExit(f"Source mismatch in {filename}")
        else:
            output.write_bytes(content)
        print(filename, len(content), "bytes")
    if not args.check:
        registry.write_index()


if __name__ == "__main__":
    main()
