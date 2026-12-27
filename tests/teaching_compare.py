"""Check N64 teaching, evolution items and ride paths against a built IslandWalker GBC checkout."""
import argparse
from collections import defaultdict
from pathlib import Path
import re
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "tools"))
from battle_registry import constants, tokens

# tests/ride_roster.h
DISC, LEVEL, FIELD, EVO, SKETCH = 1, 2, 4, 8, 16


def original(root):
    def source(name):
        return (root / (name + ".asm")).read_text(encoding="utf-8")

    rom = (root / "pokeiw.gbc").read_bytes()
    symbols = (root / "pokeiw.sym").read_text(encoding="utf-8")
    offset = {key: int(bank, 16)*0x4000 + int(addr, 16) % 0x4000 for bank, addr, key in
              re.findall(r"(?mi)^([0-9a-f]+):([0-9a-f]+) (\S+)$", symbols)}

    def groups(name):
        for _, key in tokens(source("data/pokemon/" + name), "indirect_entries"):
            yield offset[key], offset[key + ".IndirectEnd"]

    species = constants(source("constants/pokemon_constants"))
    moves = constants(source("constants/move_constants"))
    methods = constants(source("constants/pokemon_data_constants"), "EVOLVE_LEVEL")
    size = len(species)
    # TMHMMoves is a word table. BaseData ends each record with its packed flags.
    items = source("constants/item_constants")
    discs = [mv for cmd in ("add_tm", "add_hm") for [mv] in tokens(items, cmd)]
    tutors = [mv for [mv] in tokens(items, "add_mt")]
    script = source("engine/events/move_tutor")
    scripted = [mv for reg, mv in tokens(script, "ld") if reg == "hl" and mv in moves]
    table = discs + tutors
    ids = struct.unpack_from(f"<{len(table)}H", rom, offset["TMHMMoves"])
    assert ids == tuple(moves[m] for m in table), "GBC move constants and cartridge differ"
    stats = b"".join(rom[a:b] for a, b in groups("base_stats"))
    stride, remainder = divmod(len(stats), size)
    width = (len(table) + 7) // 8
    assert not remainder and stride >= width, "Unexpected BaseData layout"
    masks = [int.from_bytes(stats[end-width:end], "little") for end in range(stride, len(stats)+1, stride)]
    allowed = {m: {i for i, bits in enumerate(masks, 1) if bits & (1 << bit)}
               for bit, m in enumerate(ids)}

    # EvolutionRecordLengths counts bytes after the method, including the
    # target word. Learnsets follow a zero terminator in the same bank.
    links, rules = [], []
    learned = defaultdict(set)
    lengths = offset["EvolutionRecordLengths"]
    method_names = {index: name for name, index in methods.items()}
    number = 0
    for start, end in groups("evos_attacks"):
        for (ptr,) in struct.iter_unpack("<H", rom[start:end]):
            number += 1
            assert 0x4000 <= ptr < 0x8000, (number, ptr)
            at = (start & ~0x3fff) + (ptr & 0x3fff)
            while rom[at]:
                code = rom[at]
                method = method_names[code]
                at += 1
                stop = at + rom[lengths + code - 1]
                target = int.from_bytes(rom[stop-2:stop], "little")
                args, at = rom[at:stop-2], stop
                if method == "EVOLVE_NEVER" or method.endswith("_LANDMARK") and args[-1] == 255:
                    continue
                links.append((number, target))
                if method.startswith("EVOLVE_ITEM") or method in ("EVOLVE_HOLD", "EVOLVE_TRADE"):
                    params = struct.unpack("<HHB", args.ljust(5, b"\0"))
                    rules.append((number, code, *params, target))
            at += 1
            while rom[at]:
                learned[int.from_bytes(rom[at+1:at+3], "little")].add(number)
                at += 3
    assert number == size
    # These tables currently add no ride moves. Flag any new acquisition route.
    data = root / "data/pokemon"
    for file in [*data.glob("egg_moves*.asm"), data / "evolution_moves.asm"]:
        text = re.sub(r";[^\n]*", "", file.read_text(encoding="utf-8"))
        assert not re.search(r"\b(?:FLY|SURF|DIVE|SKETCH)\b", text), ("Check new ride path in", file)
    return species, moves, discs + scripted + tutors, allowed, rules, learned, links


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--original", type=Path, required=True)
    parser.add_argument("--exe", type=Path, default=ROOT / "build/test_party_teaching")
    opt = parser.parse_args()
    if not __debug__:
        parser.error("Run without -O to keep checks enabled")
    if not opt.exe.is_file():
        parser.error("Run make build/test_party_teaching first or pass --exe")
    try:
        species, moves, lessons, allowed, rules, learned, links = original(opt.original.expanduser())
    except OSError as exc:
        parser.error(str(exc))
    rows = subprocess.check_output([opt.exe.resolve(), "--rows"], text=True).splitlines()
    machines = [line.split()[1:] for line in rows if line.startswith("M ")]
    assert len(machines) == len(lessons), "Missing machine or tutor entries"
    for name, (index, bits) in zip(lessons, machines):
        move = moves[name]
        assert move == int(index) and len(bits) == len(species) and set(bits) <= {"0", "1"}, (name, index)
        observed = {i for i, bit in enumerate(bits, 1) if bit == "1"}
        assert observed == allowed[move], (name, "different species IDs", sorted(allowed[move] ^ observed))
    actual = [tuple(map(int, line.split()[1:])) for line in rows if line.startswith("E ")]
    assert len(actual) == len(rules), ("Evolution record count", len(actual), len(rules))
    for position, (n64, gbc) in enumerate(zip(actual, rules), 1):
        assert n64 == gbc, ("Evolution record", position, "N64", n64, "GBC", gbc)
    print("GBC matched", len(lessons)*len(species), "teaching decisions and", len(rules), "evolution rules.")

    rides, fields = defaultdict(dict), defaultdict(set)
    for line in rows:
        if line.startswith("R "):
            move, who, path, parent = map(int, line.split()[1:])
            assert who not in rides[move], ("Duplicate ride", move, who)
            rides[move][who] = path, parent
        elif line.startswith("F "):
            _, move, who = line.split()
            fields[int(move)].add(int(who))
    for name in ("FLY", "SURF", "DIVE"):
        move = moves[name]
        expected = {s: ((DISC if s in allowed[move] else 0) | (LEVEL if s in learned[move] else 0), 0)
                    for s in allowed[move] | learned[move]}
        while True:
            extra = {dest: (EVO, src) for src, dest in links if src in expected and dest not in expected}
            if not extra:
                break
            expected.update(extra)
        for s in learned[moves["SKETCH"]]:
            expected.setdefault(s, (SKETCH, 0))
        # Only the separately tested N64 field exceptions may extend this set.
        assert not fields[move].intersection(expected), ("Obsolete ride exception", name)
        expected.update({s: (FIELD, 0) for s in fields[move]})
        assert expected == rides[move], (name, "different paths", expected.items() ^ rides[move].items())
        print(name, len(expected), "rides including", len(fields[move]), "N64 field-only exceptions.")


if __name__ == "__main__":
    main()
