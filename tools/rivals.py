"""Import story and World Tournament opponents from the original RGBDS project.

Usage: python3 tools/rivals.py ~/IslandWalker [--check]
The N64 reads the compact variable-width records directly. No ROM needed.
"""
import argparse
from collections import deque
from dataclasses import dataclass, replace
from pathlib import Path
import re

from battle_registry import PROJECT, Registry, display, fixed, tokens
from battle_data import array, flatten, table

MOVES, ITEM, ABILITY, EVS, FORM, USE_ITEMS, HAPPINESS, MEGA = (1 << i for i in range(8))


def label(s):
    """Map the English font's controls and compact names to the N64 font."""
    text = display(s)
    return (text.replace("<Pkmn>", "Pokémon").replace("#Mon", "Pokémon")
            .replace("#", "Poké").replace("Lt.Surge", "Lt. Surge"))


def fields(data):
    """Split records independent of indentation, preserving the db/dw widths."""
    for line in data.splitlines():
        match = re.match(r'^\s*(db|dw)\s+(.+)', line.partition(';')[0])
        if match:
            for v in match[2].strip().split(','):
                yield (1 if match[1] == "db" else 2), v.strip()


def flags(expression):
    # Source aliases like TRAINERTYPE_ITEM_MOVES_ABILITY_EVS combine four
    # fields. TRAINERTYPE_USE_ITEMS is a team header and has its own bit.
    bits = dict(MOVES=MOVES, ITEM=ITEM, ABILITY=ABILITY, EVS=EVS, FORM=FORM,
                USE_ITEMS=USE_ITEMS, HAPPINESS=HAPPINESS, MEGA=MEGA, NORMAL=0)
    value = 0
    for word in expression.split("|"):
        word = word.strip()
        assert word.startswith("TRAINERTYPE_"), word
        word = word[len("TRAINERTYPE_"):]
        for bit in ([word] if word in bits else word.split("_")):
            value |= bits[bit]
    return value


def pop(queue, width):
    actual, value = queue.popleft()
    assert width == actual, (width, actual, value)
    return value


def mon(r, queue, kind):
    """One ReadTrainerPartyMon record, with little-endian 16-bit IDs."""
    lv = int(pop(queue, 1))
    assert 1 <= lv <= 100
    data = bytearray([lv])

    def add_word(symbols):
        value = symbols[pop(queue, 2)]
        data.extend(value.to_bytes(2, "little"))
        return value

    add_word(r.species)
    if kind & ITEM:
        add_word(r.items)
    if kind & MOVES:
        moves = [add_word(r.moves) for _ in range(4)]
        assert moves[0]
    if kind & ABILITY:
        slot = int(pop(queue, 1))
        assert 1 <= slot <= 3
        data.append(slot)
    if kind & EVS:
        evs = [int(pop(queue, 1)) for _ in range(6)]
        assert sum(evs) <= 510 and max(evs) <= 252
        data.extend(evs)
    if kind & FORM:
        form = pop(queue, 1)
        value = (r.traits[form] if form in r.traits else
                 fixed(r.read("constants/pokemon_constants"), form))
        assert value <= r.traits["FORM_MASK"]
        data.append(value)
    if kind & HAPPINESS:
        data.append(int(pop(queue, 1)))
    return bytes(data)


@dataclass
class Team:
    cls: int
    number: int
    name: str
    kind: int
    roster: list
    items: tuple = (0, 0)
    challenge: bool = False
    double: bool = False

    def record(self):
        return bytes([self.kind]) + b"".join(self.roster)


def parse_stories(r):
    # Group pointer order is authoritative. Several old labels and comments
    # still refer to another gym leader, e.g. MortyGroup contains Luana.
    parts = re.split(r"(?m)^\s*trainerclass\s+(\w+).*?$", r.read("constants/trainer_constants"))
    classes = {key: i for i, key in enumerate(parts[1::2])}
    names = {key: flatten(block, "const") for key, block in zip(parts[1::2], parts[2::2])}
    titles = [""] + [label(v) for v in flatten(r.read("data/trainers/class_names"), "li")]
    groups = re.split(r"(?m)^(\w+Group):", r.read("data/trainers/parties"))
    source = dict(zip(groups[1::2], groups[2::2]))
    pointers = [a if op == "dba" else None for op, a in re.findall(
        r'(?m)^\s*(db|dba)\s+([^;\n\s]+)', r.read("data/trainers/party_pointers"))]
    assert len(pointers)+1 == len(classes) == len(titles)
    assert set(source) == set(v for v in pointers if v)
    assert classes["TRAINER_NONE"] == 0
    empty, stories = [], {}
    for key, cls in classes.items():
        if cls == 0 or not pointers[cls-1]:
            continue
        blocks = re.split(r'(?m)^\s*next_list_item\b.*$', source[pointers[cls-1]])[1:]
        labels = names[key] or [f"{key}_{n}" for n in range(1, len(blocks)+1)]
        assert len(blocks) == len(labels)
        for number, (symbol, block) in enumerate(zip(labels, blocks), 1):
            queue = deque(fields(block))
            name = label(pop(queue, 1))
            kind = flags(pop(queue, 1))
            items = tuple(r.items[pop(queue, 2)] for _ in range(2)) if kind & USE_ITEMS else (0, 0)
            assert queue.pop() == (1, '-1')
            roster = []
            while queue:
                roster.append(mon(r, queue, kind))
            if not roster:
                empty.append(symbol)
                continue
            assert len(roster) <= 6
            if name == "?":  # Player-named rival. Use their class in the exhibition list.
                name = titles[cls]
            if name.startswith('& '):
                name = titles[cls] + " " + name
            # Luana is set by ResolveStoryTrainerBattle. Route 34 explicitly
            # calls loaddoubletrainer for the first COOLTRAINERM party.
            single_owner_double = symbol in ("LUANA1", "OVALE_DOUBLES")
            stories[(key, symbol)] = Team(cls, number, name, kind, roster, items,
                                          symbol.endswith("_CM"), single_owner_double)
    # Both source records are reserved placeholders with no Pokémon.
    assert empty == ["NASTINA_1", "MODEL_1"]
    return classes, titles, source, stories


def parse_tournament(r, groups, stories):
    source = r.read("data/trainers/world_tournament")
    loader = r.read("engine/battle/read_trainer_party")
    for filename in ["blue_tournament_singles", "world_tournament_doubles"]:
        parts = re.split(r"(?m)^(\w+):{1,2}.*$", r.read("data/trainers/" + filename))
        groups.update(zip(parts[1::2], parts[2::2]))

    # Expand the original two-row Blue macro for both formats. Challenge
    # replaces Rhyperior with Tyranitar but preserves the rest of the pool.
    template = source.split("MACRO blue_tournament_teams")[1].split("ENDM")[0]
    body = source.split("MACRO tournament_trainers")[1].split("ENDM")[0]
    records = list(tokens(body, "tournament_trainer"))
    for args in tokens(body + "\n" + loader, "blue_tournament_teams"):
        expanded = template
        for i, value in enumerate(args, 1):
            expanded = expanded.replace("\\" + str(i), value)
        records.extend(tokens(expanded, "tournament_trainer"))

    pools = {}
    for key, cls, number, _, typ, group, *labels in records:
        kind = flags(typ)
        assert kind & ~MEGA == MOVES | ITEM | ABILITY | EVS
        chunks = re.split(r"(?m)^(\.\w+):.*$", groups[group])
        sets = dict(zip(chunks[1::2], chunks[2::2]))
        roster = []
        for symbol in labels:
            raw = deque(fields(sets["." + symbol]))
            row = mon(r, raw, kind)
            assert not raw or list(raw) == [(1, "-1")]
            assert int.from_bytes(row[1:3], "little") == r.species[symbol] and len(row) == 20
            roster.append(bytes([100]) + row[1:])
        assert len(roster) == 6 and len(set(labels)) == 6
        team = stories[(cls, number)]
        pools[key] = replace(team, kind=kind, roster=roster, items=(0, 0),
                             challenge=key.endswith("Challenge"))

    single = loader.split("TournamentSinglesOpponent:")[1].split("ReadTournamentSinglesOpponent:")[0]
    singles = re.findall(r"ld hl, TournamentTrainer(\w+)", single)
    pairs = list(tokens(source, "tournament_pair"))
    assert singles == ["Kukui", "BlueSingles"]
    assert [p[:2] for p in pairs] == [["Kukui", "Geeta"], ["Blue", "Red"]]
    result = []
    for name in singles:
        result.append((pools[name], None))
        if name+"Challenge" in pools:
            result.append((pools[name+"Challenge"], None))
    for left, right, _ in pairs:
        result.append((pools[left], pools[right]))
        if left+"Challenge" in pools:
            result.append((pools[left+"Challenge"], pools[right]))
    assert len(result) == 6
    return result


def emit(r):
    classes, titles, groups, stories = parse_stories(r)
    tournament = parse_tournament(r, groups, stories)
    output = [f"// Generated by tools/rivals.py from IslandWalker {r.revision}.", ""]
    ivs = [tuple(map(int, row)) for row in tokens(r.read("data/trainers/ivs"), "ivs")]
    genders = flatten(r.read("data/trainers/genders"), "db")
    reward = list(map(int, flatten(r.read("data/trainers/attributes"), "db")))
    assert len(genders) == len(reward) == len(ivs) == len(classes)-1
    assert all(len(iv) == 6 and min(iv) >= 0 and max(iv) <= 31 for iv in ivs)
    assert set(genders) == {"MALE", "FEMALE"}
    unique = list(dict.fromkeys(ivs))
    assert len(unique) < 128
    table(output, "uint8_t trainer_ivs[][6]", map(array, unique))
    table(output, "uint8_t class_traits[]",
          [unique.index(iv) + (128 if g == 'FEMALE' else 0) for iv, g in zip(ivs, genders)], 14)
    table(output, "uint8_t class_rewards[]", reward, 14)

    # Share identical team records. An owner pair costs two 16-bit offsets
    # into the same pool, so Kukui and Geeta each need just one copy.
    parties, records = bytearray(), {}
    strings, length = {}, 0
    rows = []

    def intern(raw):
        if raw not in records:
            records[raw] = len(parties)
            parties.extend(raw)
        return records[raw]

    def string(text):
        nonlocal length
        assert '"' not in text and "\\" not in text and len(text.encode()) <= 24
        if text not in strings:
            strings[text] = length
            length += len(text.encode())+1
        return f"trainer_labels+{strings[text]}"

    def add(left, right=None, tournament=False):
        offset = intern(left.record())
        title = titles[left.cls]
        name = left.name
        split = 0
        count = len(left.roster)
        level = max(mon[0] for mon in left.roster)
        mask = (1 << count)-1 if left.kind & MEGA else 0
        if right:
            pair = offset.to_bytes(2, "little") + intern(right.record()).to_bytes(2, "little")
            offset = intern(pair)
            name += " & " + right.name
            if title != titles[right.cls]:
                title += " & " + titles[right.cls]
            level = max(level, max(mon[0] for mon in right.roster))
            split, size = (3, 3) if tournament else (count, len(right.roster))
            assert 1 <= split <= 3 and 1 <= size <= 3
            count = split+size
            mask &= (1 << split) - 1
            if right.kind & MEGA:
                mask |= ((1 << size)-1) << split
        if name.startswith(title + " & "):
            title = ""
        assert 0 < count <= 6 and offset <= 65535
        fields = [string(name), string(title), array(left.items), offset, left.cls, left.number,
                  level, right.cls if right else 0, count, split, int(left.double or bool(right)),
                  int(tournament), int(left.challenge), mask, int(bool(mask))]
        rows.append(array(fields))

    for left, right in tournament:
        add(left, right, True)
    for (cls, symbol), team in stories.items():
        if cls == "JESSIEJAMES":
            # ResolveStoryTrainerBattle remaps the combined alias into a
            # one-plus-one pair, even if an older map requested the alias.
            left = stories["JESSIE", "JESSIE_DUO"]
            right = stories["JAMES", "JAMES_DUO"]
            assert team.roster == left.roster + right.roster
            add(left, right)
        else:
            add(team)
    # The radio event is a 3+3 team, distinct from the older Drowzee party.
    assert "loadtrainerpair BUTCH, BUTCH_RADIO, CASSIDY, CASSIDY_RADIO" in r.read("maps/RaticateRadioB2F")
    assert "loaddoubletrainer COOLTRAINERM, OVALE_DOUBLES" in r.read("maps/Route34")
    add(stories["BUTCH", "BUTCH_RADIO"], stories["CASSIDY", "CASSIDY_RADIO"])
    # Map opponents use 16-bit roster indices. Reserve 0xffff for misses.
    assert len(parties) < 65536
    assert 193 <= len(rows) == len(tournament) + len(stories) + 1 <= 65535
    table(output, "uint8_t party_records[]", parties, 20)
    output.append("static const char trainer_labels[] =")
    output.extend('    "' + text + '\\0"' for text in strings)
    output[-1] += ";"
    output.append("")
    table(output, "Trainer trainers[]", rows)
    print(f"{len(tournament)} tournament matchups, {len(stories)} assigned story parties "
          f"({sum(len(t.roster) for t in stories.values())} members), one radio pair")
    print(f"{len(parties)} party bytes, {length+1} label bytes, {len(unique)} class IV spreads")
    return "\n".join(output).encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, nargs="?", default=Path.home() / "IslandWalker")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    r = Registry(args.source)
    if (PROJECT / "src/battle_data_ids.inc").read_bytes() != r.header().encode("ascii"):
        raise SystemExit("Regenerate the matching battle IDs with tools/battle_data.py first")
    data = emit(r)
    path = PROJECT / "src/trainers_data.inc"
    if args.check:
        if path.read_bytes() != data:
            raise SystemExit(f"Source mismatch in {path}")
    else:
        path.write_bytes(data)


if __name__ == "__main__":
    main()
