"""Compare packed N64 fields with each GBC movement quadrant and directed edge.

No importer dependencies. With --source, read the original GBC tables. A
digest per map keeps the same test runnable in a cartridge-only checkout.
See docs/route-collision.md for the 3D exceptions and movement conventions.
"""
import argparse
import csv
from hashlib import sha256
from pathlib import Path
import re
import subprocess


# Map number, width and height in 16-pixel squares, and the source block +
# collision token for each square, NW NE SW SE within each 32-pixel block.
ROUTES = {
    "Route49":      (1, 40, 48, "3510dbe734fe46881da21e817f789f3fff5799ac19f1a101931c7429e5503049"),
    "Route49North": (2, 32, 56, "cc4dfdabf91a4498a8b5317c5d63e9e4c6d979ac4681c8a5263cef10c0bd55a3"),
    "Route50":      (5, 22, 54, "5afc58b820b46a245e2ae856b06127dcd9fdc09cf62a307a0a57f42b7ad23943"),
    "Route51":      (6, 40, 40, "e35416b31c70a7586d2d0f74fba3abd5a701a2f4602b658c80aefdf61789016e"),
    "Route52":      (8, 26, 64, "2aca56223d1bb77e801ae1049e73da55f502dba9fa1f1be2504fb1735bc585bc"),
    "Route53":      (13, 62, 18, "1d0041c287f58599bf39d22ef3925b98af56e3a9009757ff5ce35e5494c7453d"),
    "Route54":      (14, 22, 34, "50ce0b5bc24114369389239de5c203b93a32dbfbbdd6376fed5e8cc32cd1462d"),
    "Route68South": (16, 50, 20, "41a9770f4ce4447c6ed076f1632ce26a5eeb370868c39333b3614bbee1a229ab"),
    "Route55":      (24, 52, 60, "decf4f55eddfff5ea855ddd637a3e35e071ed14c147be94bc5b09a770d72a5b3"),
    "Route55Cove":  (25, 52, 20, "b555139b3fa036185b9b4e67ab8d1831c7fa68b40d9546987862e672c1d3e56b"),
    "Route56West":      (27, 40, 40, "356c4cf527e99fd2757a7d21f68a7ca80955ca367a9d7835ad8f55d051444639"),
    "FukuharaNo4":      (28, 60, 40, "c0a8f9cea9448279b628e8478cc3e401118e3a3f82df950fdaa4a432dfddaaf3"),
    "Route56East":      (29, 60, 40, "93a0f8fd91c89c30945849d3d9d81b157df12bb64b3ead688bf154b08d7f8cc8"),
    "Route57":          (31, 24, 64, "d7fa9a5b21509c622dc7e045bac8d378b2d76b3c23f1d09baa631e827d39964e"),
    "UnnamedIsland1":   (32, 24, 24, "b439f0166cdc9e109a39f565419d5143f5b72bc6056325f6e5eed870375495d3"),
    "SevenGrapefruits": (33, 80, 44, "0fd7bc434c0a7b1e63fd1a12199f6f5aeb90820b7dc7c4c227e55c3a108a50a2"),
    "Route58":          (34, 26, 34, "d570b8cc267c555890878af96c47d8f2fc99d1e1d1a269ecfc35d0bbfdbc0824"),
    "Route58East":      (35, 26, 34, "59140a015f181b79de46b36ae2f1718b9e949055bb225a4b4998f8abd85a048d"),
    "NavelIsland":      (36, 36, 36, "3323d41a33e746cbf3a4f7b94837bfdfd8614f4e7d0e9dff17b69e2ac978d33e"),
    "Route59":          (37, 30, 36, "04b5e9f484d9fa136dd5c56e61fd0df028199b73234f078c1eec30fe39d318a1"),
    "MoroIsland":       (38, 32, 26, "9691ccd458a27ad5d8d749ba6d121ef48034698d52721a83541fbc366aba28e4"),
}
SYMBOLS = {
    "WALL": "#", "HEADBUTT_TREE": "W", "CUT_TREE": "c", "WHIRLPOOL": "w",
    "WATER": "~", "DIVE_DOWN": "i", "PUDDLE": ",", "ROCK": "o", "GRASS_FLOOR": ".",
    "FLOOR": "=", "SAND": ":", "TALL_GRASS": "g", "CAVE": "D", "DOOR": "D",
    "WARP_CARPET_DOWN": "S", "WARP_CARPET_LEFT": "L", "UP_WALL": "^", "DOWN_WALL": "d",
    "ROCK_CLIMB": "r", "WARP_CARPET_RIGHT": "R", "SNOW": "s",
    "RAIL": "t", "RAIL_HOP": "V", "HRAIL": "T",
    "HOP_RIGHT": ">", "HOP_DOWN": "v", "HOP_DOWN_LEFT": "[", "HOP_DOWN_RIGHT": "]",
}
LABELS = {v: k for k, v in SYMBOLS.items()}
LABELS.update(T="HEADBUTT_TREE", D="DOOR/CAVE")
BLOCKED = "#TWcwr"  # Whirlpool blocks until cleared by the field move.
WATER = "~i"
FACES = {"v": "D", ">": "R", "[": "DL", "]": "DR"}
DIRS = ((0, 1, "D"), (0, -1, "U"), (-1, 0, "L"), (1, 0, "R"))


# Open connections within the audited maps, offsets in GBC blocks.
# Gatehouses are scripted warps, tested separately in eastern_paths.
# Every join is tested in both directions.
JOINS = (
    ("Route49", "north", "Route49North", -1),
    ("Route49North", "north", "Route51", 0),
    ("Route50", "east", "Route51", 7),
    ("Route53", "north", "Route54", 20),
    ("Route55", "north", "Route55Cove", 0),
    ("Route56West", "east", "FukuharaNo4", 0),
    ("FukuharaNo4", "east", "Route56East", 0),
    ("Route57", "north", "UnnamedIsland1", 0),
    ("Route57", "east", "SevenGrapefruits", 5),
    ("UnnamedIsland1", "east", "Route58", 0),
    ("SevenGrapefruits", "north", "Route58", 0),
    ("Route58East", "south", "SevenGrapefruits", -13),
    ("Route58", "east", "Route58East", 0),
    ("Route59", "north", "SevenGrapefruits", -4),
)


def joins(source):
    links = {}
    if source:
        attrs = (source / "data/maps/attributes.asm").read_text(encoding="utf-8")
    for origin, side, target, offset in JOINS:
        if source:
            row = attrs.split(f"map_attributes {origin},", 1)[1].split("map_attributes", 1)[0]
            assert re.search(rf"\bconnection {side},\s*{target},\s*\w+,\s*{offset}\b", row)
        _, w, h, _ = ROUTES[origin]
        _, u, v, _ = ROUTES[target]
        d = {"north": 1, "south": 0, "east": 3}[side]
        for i in range(h if d == 3 else w):
            j = i - 2 * offset
            if not 0 <= j < (v if d == 3 else u):
                continue
            a = (origin, w - 1, i) if d == 3 else (origin, i, 0 if d else h - 1)
            b = (target, 0, j) if d == 3 else (target, j, v - 1 if d else 0)
            assert (a, d) not in links and (b, d ^ 1) not in links
            links[a, d] = b
            links[b, d ^ 1] = a
    assert len(links) == 928
    return links


def check_rules(source):
    perms = (source / "data/collision/collision_permissions.asm").read_text(encoding="utf-8")
    jumps = (source / "engine/overworld/player_movement.asm").read_text(encoding="utf-8")
    for label, symbol in SYMBOLS.items():
        perm = "WALL" if symbol in "#Wcr" else "WATER" if symbol in "~iw" else "LAND"
        assert re.search(rf"\bdb\s+{perm}_TILE[^;\n]*;\s*COLL_{label}\b", perms), label
        if symbol in FACES:
            line = re.search(rf"\bdb\s+([^;\n]+);\s*COLL_{label}\b", jumps)
            faces = re.findall(r"FACE_([UDLR])", line[1])
            assert sorted(faces) == sorted(FACES[symbol]), label


def source_cells(source, name, area, width, height):
    sizes = (source / "constants/map_constants.asm").read_text(encoding="utf-8")
    refs = (source / "data/maps/maps.asm").read_text(encoding="utf-8")
    key = re.sub(r"(?<=[a-z])(?=\d|[A-Z])|(?<=\d)(?=[A-Z])", "_", name).upper()
    size = re.search(rf"\bmap_const\s+{key},\s*(\d+),\s*(\d+)", sizes)
    assert (2 * int(size[1]), 2 * int(size[2])) == (width, height), name
    tileset = re.search(rf"\bmap\s+{name},\s*TILESET_([A-Z_0-9]+),", refs)[1].lower()
    table = source / f"data/tilesets/{tileset}_collision.asm"
    entries = [tuple(k.strip() for k in row.split(",")) for row in
               re.findall(r"^\s*tilecoll\s+([^;\n]+)", table.read_text(encoding="utf-8"), re.M)]
    blocks = (source / f"maps/{name}.ablk").read_bytes()
    assert len(blocks) * 4 == width * height, name
    # The first two routes have an older legend in maps.h.
    symbols = dict(SYMBOLS)
    if area in (1, 2):
        symbols.update(HEADBUTT_TREE="T", WARP_CARPET_LEFT="=")
    for y in range(height):
        for x in range(width):
            block = blocks[(y // 2) * (width // 2) + x // 2]
            label = entries[block][(y & 1) * 2 + (x & 1)]
            yield (x, y), (block, symbols[label], label)


def edge(grid, where, dest, dx, dy, face):
    if dest not in grid:
        return "_"  # Outer boundary or a town, covered in the journeys.
    src, dst = grid[where][1], grid[dest][1]
    if src in BLOCKED:
        return "-"
    if face in FACES.get(src, ""):
        name, x, y = where
        assert dst == "#" and grid[name, x + 2*dx, y + 2*dy][1] not in BLOCKED
        return "J"
    # GetMovementPermissions checks both the departure and the arrival.
    if dst in BLOCKED or (dy > 0 and (src == "d" or dst == "^")) or (
            dy < 0 and (src == "^" or dst == "d")):
        return "#"
    return "+"


def check_cove(grid, links):
    # The raw component around Gyro Ball has neither a warp nor a
    # surfacing tile. Two rock quadrants open the one-block Dive return.
    def reach(cells):
        todo = [("Route55Cove", 19, 4)]
        seen = set(todo)
        for where in todo:
            name, x, y = where
            for d, (dx, dy, face) in enumerate(DIRS):
                dest = links.get((where, d), (name, x + dx, y + dy))
                way = edge(cells, where, dest, dx, dy, face)
                if way == "J":
                    dest = name, x + 2*dx, y + 2*dy
                if way in "+J" and dest not in seen:
                    seen.add(dest)
                    todo.append(dest)
        return seen

    original = reach(grid)
    assert len(original) == 399 and all(grid[p][1] not in "iDSL" for p in original)
    opened = grid.copy()
    for x in (40, 41):
        key = "Route55", x, 4
        assert grid[key][:2] == (0x17, "#")
        opened[key] = 0x17, "~", "WATER"
    play = reach(opened)
    assert ("Route55", 44, 4) in play and ("Route55", 14, 6) not in play


def load(name, probe, source, grid, rows):
    area, width, height, digest = ROUTES[name]
    if source:
        for (x, y), item in source_cells(source, name, area, width, height):
            grid[name, x, y] = item
    seen = bytearray()
    for y in range(height):
        for x in range(width):
            n, i, j, b, symbol, field, ground, mask, actual = next(probe).split()
            where = name, x, y
            assert (int(n), int(i), int(j)) == (area, x, y), where
            if source:
                assert grid[where][:2] == (int(b), symbol), (where, grid[where], b, symbol)
            else:
                grid[where] = int(b), symbol, LABELS[symbol]
            # Two old maps encode a tree with the eastern horizontal
            # rail token. Keep the raw digest, separate the semantics.
            if symbol == "T" and name == "SevenGrapefruits":
                grid[where] = int(b), "H", "HRAIL"
            seen.extend((int(b), ord(symbol)))
            rows[where] = field, ground, mask, actual
    assert sha256(seen).hexdigest() == digest, f"{name} changed, verify with --source"

def audit(name, grid, rows, links, exceptions, report):
    count = changes = edges = different = jumps = 0
    _, width, height, _ = ROUTES[name]
    for y in range(height):
        for x in range(width):
            where = name, x, y
            block, code, label = grid[where]
            field, ground, mask, actual = rows[where]
            rule = exceptions.get(where)
            changed = mask != ("0" if code in BLOCKED else "f") or (
                field.count("~") != (4 if code in WATER else 0))
            assert bool(rule) == changed, (where, label, field, mask, rule)
            if rule:
                assert (field, mask, actual) == rule[:3], (where, rule, rows[where])
            reference = ""
            for d, (dx, dy, face) in enumerate(DIRS):
                dest = links.get((where, d), (name, x + dx, y + dy))
                wanted = edge(grid, where, dest, dx, dy, face)
                reference += wanted
                if wanted == "_":
                    continue
                jumps += wanted == "J"
                edges += 1
                different += wanted != actual[d]
                target = exceptions.get(dest)
                if target:
                    assert actual[d] == target[3][d ^ 1], (where, face, target, actual)
                if not (rule or target) or "J" in (wanted, actual[d]):
                    assert wanted == actual[d], (where, face, label, wanted, actual[d])
            if report:
                report.writerow((name, x, y, f"{block:02x}", label, field, ground, mask,
                                 reference, actual, rule[-1] if rule else ""))
            count += 1
            changes += changed
    print(f"{name:13} {count:4} quadrants, {changes:3} adjusted, {edges:5} edges, "
          f"{different:3} adjusted, {jumps:2} jumps")
    return count, changes, edges, different, jumps


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--source", type=Path, help="IslandWalker GBC source checkout")
    ap.add_argument("--probe", type=Path, default=Path("build/route_tiles"))
    ap.add_argument("--report", type=Path, help="write a row per movement square (TSV)")
    args = ap.parse_args()
    if args.source:
        check_rules(args.source)
    exceptions = {}
    with Path(__file__).with_name("route_adjustments.tsv").open(encoding="utf-8") as f:
        rows = csv.reader(f, delimiter="\t")
        next(rows)
        for name, x, y, *rule in rows:
            key = name, int(x), int(y)
            assert name in ROUTES and key not in exceptions and len(rule) == 5, key
            exceptions[key] = tuple(rule)
    probe = iter(subprocess.check_output([args.probe], text=True).splitlines())
    links = joins(args.source)
    grid, rows = {}, {}
    for name in ROUTES:
        load(name, probe, args.source, grid, rows)
    check_cove(grid, links)
    out = args.report.open("w", encoding="utf-8", newline="") if args.report else None
    try:
        report = csv.writer(out, delimiter="\t", lineterminator="\n") if out else None
        if report:
            report.writerow(("map", "x", "y", "block", "source", "field", "ground", "mask",
                             "GBC_DULR", "N64_DULR", "adjustment"))
        results = [audit(name, grid, rows, links, exceptions, report) for name in ROUTES]
    finally:
        if out:
            out.close()
    assert next(probe, None) is None
    total = tuple(map(sum, zip(*results)))
    assert total == (32196, len(exceptions), 125448 + len(links), 943, 83), total
    print(f"{total[0]} quadrants, {total[2]} edges incl. {len(links)} across joins, all {total[4]} jumps verified")


if __name__ == "__main__":
    main()
