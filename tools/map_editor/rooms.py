"""Map editor adapter for Orange 64's compiled-in room tables.

A movement square is one integer (x,z) in the room. Four squares form a
preview block, in NW/NE/SW/SE order. The game owns the individual collision
tokens, not the preview block numbers. In the two Radio basements the renderer
reads that grid directly. Elsewhere much of the geometry is hand placed.

Like Terrain, this module is read-only. render() returns byte replacements for
the caller to preview, back up and save. No GBC tree or build products required.
"""
from __future__ import annotations

from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import re

if __package__:
    from .terrain import _array, _cells, _validate
else:
    from terrain import _array, _cells, _validate


_IN = "indoors.c"
_PEOPLE = "residents.inc"
_PETS = "island_rooms.inc"
_RADIO = {"ROOM_RADIO_B1", "ROOM_RADIO_B2"}
_DIRECTIONS = ("DOWN", "UP", "LEFT", "RIGHT")
# Preview relief is measured in movement squares, not arbitrary world heights.
# Walls also include furniture footprints in the native collision source.
_STYLE = {
    "FLOOR":             ("=", "Floor", "floor", "#e5bf8c", 0),
    "WALL":              ("#", "Wall or solid prop", "wall", "#877264", 1.15),
    "WARP_CARPET_DOWN":  ("S", "South exit mat", "exit", "#cb6353", 0),
    "WARP_CARPET_LEFT":  ("L", "West exit mat", "exit", "#cb6353", 0),
    "WARP_CARPET_RIGHT": ("R", "East exit mat", "exit", "#cb6353", 0),
    "DOOR":              ("D", "Door", "exit", "#c87642", 0),
    "LADDER":            ("l", "Ladder", "stairs", "#a26842", .18),
    "STAIRCASE":         ("s", "Stairs", "stairs", "#b57945", .36),
    "WARP_PANEL":        ("P", "Warp panel", "panel", "#55bdd2", .03),
    "STOP_SPIN":         ("!", "Spinner brake", "panel", "#ce864b", 0),
    "SPIN_UP":           ("U", "Spin north", "panel", "#6ebcc4", 0),
    "SPIN_DOWN":         ("V", "Spin south", "panel", "#6ebcc4", 0),
    "SPIN_LEFT":         ("[", "Spin west", "panel", "#6ebcc4", 0),
    "SPIN_RIGHT":        ("]", "Spin east", "panel", "#6ebcc4", 0),
    "COUNTER":           ("c", "Counter", "counter", "#bd7253", .85),
    "BOOKSHELF":         ("b", "Bookcase", "shelf", "#a06046", 1.5),
    "PC":                ("p", "Computer", "device", "#5593ad", 1.2),
    "TOWN_MAP":          ("m", "Town map", "decor", "#86aa74", 1.4),
    "MART_SHELF":        ("h", "Merchandise shelf", "shelf", "#62909b", 1.3),
    "TV":                ("t", "Television", "device", "#687e96", 1.1),
    "PC_2F_SIGN":        ("i", "Link desk sign", "decor", "#a66b86", 1.2),
    "SINISTER_MACHINE":  ("M", "Radio machinery", "device", "#686484", 1.6),
    "PERSIAN_STATUE":    ("a", "Persian statue", "decor", "#be9562", 1.3),
    "HOP_RIGHT":         (">", "Jump east", "hop", "#94c48a", .12),
    "HOP_LEFT":          ("<", "Jump west", "hop", "#94c48a", .12),
    "HOP_UP":            ("^", "Jump north", "hop", "#94c48a", .12),
    "HOP_DOWN":          ("v", "Jump south", "hop", "#94c48a", .12),
    "UP_WALL":           ("u", "Bench edge", "bench", "#a07354", .45),
}
_CHARS = {"IN_" + k: row[0] for k, row in _STYLE.items()}
_TOKENS = {c: token for token, c in _CHARS.items()}
_TOKENS["~"] = "IN_WALL"  # Pool water in Mikan Gym blocks walking.
_WALK = {c for c, _, kind, _, _ in _STYLE.values()
         if kind in ("floor", "exit", "stairs", "panel", "hop", "bench")}
_HIDDEN = {
    ("ROOM_TANGELO_MART", 1): "Premier Ball",
    ("ROOM_ROUTE_51_GATE", 3): "Net Ball",
    ("ROOM_RANCH_BARN", 1): "Revive",
    ("ROOM_RADIO_B1", 13): "Ether",
    ("ROOM_RADIO_B2", 1): "BlackGlasses",
}
_COMMENTS = re.compile(r"//[^\r\n]*|/\*.*?\*/", re.S)
_ENTRY = re.compile(r"(?:\[(ROOM_\w+)\]\s*=\s*)?\{([^{}]+)\}\s*,?")
_WORD = re.compile(r"-?\w+")
_DECIMAL = re.compile(r"0|[1-9][0-9]*")


def _clean(text):
    # All tables are numeric literals or C identifiers. Retain character offsets
    # for slicing the original, including comments, CRLF and non-ASCII names.
    return _COMMENTS.sub(lambda m: " " * len(m[0]), text)


def _rows(text, name, count, keyed=False):
    pos, end = _array(text, name)
    for row in _ENTRY.finditer(text, pos, end):
        raw = row[2].strip()
        if (text[pos:row.start()].strip() or bool(row[1]) != keyed
                or not re.fullmatch(r"-?\w+(?:\s*,\s*-?\w+)*", raw)):
            raise ValueError(f"Unsupported record in {name}")
        parts = list(_WORD.finditer(text, row.start(2), row.end(2)))
        if len(parts) != count:
            raise ValueError(f"Wrong field count in {name}")
        yield row[1], [p[0] for p in parts], [p.span() for p in parts]
        pos = row.end()
    if text[pos:end].strip():
        raise ValueError(f"Unsupported trailing data in {name}")


def _number(s):
    if not _DECIMAL.fullmatch(s):
        raise ValueError(f"Expected decimal room coordinate or index, got {s}")
    return int(s)


def _title(key):
    if key.startswith("ROOM_"):
        key = key[5:]
    label = key.replace("_", " ").title()
    return re.sub(r"\b(\d)f\b", r"\1F", label).replace("Pokecenter", "Pokémon Center")


def _catalog(src):
    names = re.search(r"enum IndoorRoom\s*\{(.*?)\bROOM_COUNT\b", src["indoors.h"], re.S)
    if not names:
        raise ValueError("Missing IndoorRoom enum")
    keys = re.findall(r"\bROOM_\w+", names[1])
    if not keys or keys.pop(0) != "ROOM_OUTSIDE" or len(set(keys)) != len(keys):
        raise ValueError("Unsupported room IDs")
    info, records = {}, {}
    layouts = defaultdict(list)
    for key, row, _ in _rows(src[_IN], "rooms", 6, True):
        grid, exits, number, width, depth, count = row
        w, h = _number(width), _number(depth)
        if not w or not h or w % 2 or h % 2 or key in info or key not in keys:
            raise ValueError(f"Invalid layout for {key}")
        info[key] = dict(id=key, name=_title(key), indoor=True, district=-1, x=0, z=0,
                         w=w//2, h=h//2, tileset="rooms", layout=grid,
                         roomIndex=keys.index(key), mapId=int(number, 16))
        records[key] = (exits, _number(count))
        layouts[grid].append(key)
    if set(info) != set(keys):
        raise ValueError("Room layout table and enum disagree")
    for room in info.values():
        room["shared"] = [k for k in layouts[room["layout"]] if k != room["id"]]
    return {k: info[k] for k in keys}, records


def _grid(src, room):
    name = room["layout"]
    a, b = _array(src, name)
    tokens = list(_WORD.finditer(src, a, b))
    if (len(tokens) != 4 * room["w"] * room["h"]
            or not re.fullmatch(r"\s*IN_\w+(?:\s*,\s*IN_\w+)*\s*,?\s*", src[a:b])):
        raise ValueError(f"Malformed floorplan {name}")
    try:
        cells = [_CHARS[m[0]] for m in tokens]
    except KeyError as exc:
        raise ValueError(f"Unknown collision in {name}: {exc}") from exc
    if room["id"] == "ROOM_MIKAN_GYM":
        # Same deck and reef boundaries as the pool in island_rooms.inc.
        for i, c in enumerate(cells):
            y, x = divmod(i, room["w"]*2)
            apron = (y <= 3 or y >= 16 and (y <= 17 or 5 <= x <= 14)
                     or 12 <= y <= 15 and 6 <= x <= 13)
            reef = x in (0, 19) or y in (4, 13) or x in (8, 11) and 4 < y < 13
            if c == "#" and not (apron or reef):
                cells[i] = "~"
    return cells, [m.span() for m in tokens]


def _warps(src, catalog, records, key, cells):
    name, count = records[key]
    if not count:
        if name != "NULL":
            raise ValueError(f"Unexpected empty warp table for {key}")
        return []
    field = {int(n, 16): k for k, n in re.findall(
        r"\[(\w+)\]\s*=\s*\{\s*(0x[\da-fA-F]+),", src["shore_data.inc"].split(
            "const ShoreArea shores[AREAS]=", 1)[-1].split("};", 1)[0])}
    field[0xfe01] = "HANGAR"
    result = []
    for i, (_, row, spans) in enumerate(_rows(src[_IN], name, 5), 1):
        x, y, other, dest, number = row
        x, y, dest, number = _number(x), _number(y), _number(dest), int(number, 16)
        width, height = 2*catalog[key]["w"], 2*catalog[key]["h"]
        if x >= width or y >= height:
            raise ValueError(f"Warp {i} outside {key}")
        label = {}
        if other != "ROOM_OUTSIDE":
            if (other not in catalog or catalog[other]["mapId"] != number
                    or not 1 <= dest <= records[other][1]):
                raise ValueError(f"Invalid room destination on {key} warp {i}")
            target = catalog[other]["name"]
            label["room"] = other
        elif dest == 255:
            target = "Last Pokémon Center"
        else:
            target = _title(field[number]) if number in field else f"Map {number:04X}"
            if number in field and field[number] != "HANGAR":
                label["to"] = field[number]
        at = y*width+x
        # The final B1 warp is activated by radio_collision only after the
        # machinery changes. B2's main entrance anchors a scripted approach.
        panel = (key == "ROOM_RADIO_B1" and 2 <= i <= 11) or (key == "ROOM_RADIO_B2" and i == 2)
        if panel:
            if cells[at] != "P":
                raise ValueError(f"Warp {i} on {key} has no matching panel")
            cells[at] = "="  # The panel rides on the marker, leaving floor beneath.
        note = {
            ("ROOM_LAB", 3): "The ladder stays covered until Professor Ivy opens the basement.",
            ("ROOM_RADIO_LOBBY", 3): "The wall becomes stairs when the basement opens.",
            ("ROOM_RADIO_B1", 12): "A story switch turns this floor tile into a teleport pad.",
            ("ROOM_MIKAN_GYM", 4): "Arrival only. The gym deck fixes this return point.",
            ("ROOM_POKECENTER_2F", 1): "Returns to the last Pokémon Center visited.",
        }.get((key, i), "This exit is tied to a door, stairs or scripted transition.")
        ev = dict(id=f"warp:{key}:{i}", type="WARP", index=i, warp=i, x=x, y=y,
                  movable=panel, name=target, value=str(number), toMap=number, toWarp=dest,
                  note="Moves the teleport pad and its arrival point together." if panel else note,
                  **label)
        result.append((ev, [(_IN, spans[:2])]))
    if len(result) != count:
        raise ValueError(f"Wrong warp count for {key}")
    return result


def _npc_lock(key, index, role):
    # Actors whose script supplies fixed waypoints, partner positions or
    # service counters cannot be treated like ordinary stationary residents.
    if (key in {"ROOM_POKECENTER_2F", "ROOM_TRADE_CENTER", "ROOM_COLOSSEUM",
                "ROOM_RADIO_B2", "ROOM_RADIO_LOBBY", "ROOM_MIKAN_GYM",
                "ROOM_MATEOS_HOUSE", "ROOM_NAVEL_UPPER", "ROOM_NAVEL_LOWER"}
            or key == "ROOM_RADIO_B1" and (index == 6 or index > 8)
            or key == "ROOM_TANGELO_CENTER" and index == 5
            or key == "ROOM_CUT_MASTER_HOUSE" and index == 3
            or key == "ROOM_ROUTE_53_GATE" and index == 4):
        return "This actor has scripted movement or a fixed scene partner."
    if ((role == "ACT_AIDE" and (key.endswith(("_CENTER", "_MART", "_GATE"))
                                 or key == "ROOM_KINNOW_MAIL")) or
            (key in {"ROOM_CURIO_SHOP", "ROOM_KINNOW_SKATE"} and index == 1)):
        return "This position serves a fixed counter or gate."
    return ""


def _cast(src, key):
    if key == "ROOM_RADIO_B1":
        radio = src["north_radio.inc"]
        first, last = _array(radio, "ranges")
        ranges = [_number(n.strip()) for n in radio[first:last].split(",")]
        if len(ranges) != 8:
            raise ValueError("Unexpected number of Radio Tower guards")
    pets = {}
    for _, row, spans in _rows(src[_PETS], "indoor_pets", 9):
        room, x, y, _, species, _, _, level, obj = row
        if room == key:
            pets[_number(x), _number(y)] = (species, int(level), _number(obj), spans[1:3])
    for _, row, spans in _rows(src[_PEOPLE], "residents", 7):
        room, x, y, index, role, direction, periods = row
        if room != key:
            continue
        x, y, i = _number(x), _number(y), _number(index)
        refs = [(_PEOPLE, spans[1:3])]
        attrs = {}
        if role != "ACT_ORANGE":
            typ, value = "LOCAL", role
            name = _title(role[4:])
            lock = _npc_lock(key, i, role)
            attrs.update(facing=_number(direction), periods=_number(periods))
            if key == "ROOM_RADIO_B1" and 1 <= i <= 8:
                # radio_sight chooses a random facing for guards 3 and 8.
                attrs.update(trainer=True, sight=ranges[i-1], spin=2 if i in (3, 8) else 0)
            note = "Move to an open floor tile or an available seat."
        elif (x, y) in pets:
            typ = "CREATURE"
            value, level, obj, pet_spans = pets.pop((x, y))
            if obj and obj != i:
                raise ValueError(f"Creature and script index disagree in {key}")
            name = _title(value[3:])
            refs.append((_PETS, pet_spans))
            attrs.update(baseHeight=level/100)
            lock = ("" if key in {"ROOM_RANCH_BARN", "ROOM_JUNGLE_HOUSE", "ROOM_MIKAN_GYM"}
                    else "Attached to a display, seat or story scene.")
            note = ("Place in open pool water, away from partitions." if key == "ROOM_MIKAN_GYM"
                    else "Moves the 3D model, interaction and collision together.")
        else:
            typ, value = "PROP", str(i)
            name = f"Object {i}"
            lock = "This object has a separately modelled position."
            note = ""
        event = dict(id=f"resident:{key}:{i}", index=i, x=x, y=y, type=typ,
                     value=value, name=name, movable=not lock, note=lock or note, **attrs)
        yield event, refs
    if pets:
        raise ValueError(f"Creature without a matching interaction in {key}")

    # Background script numbers may repeat over the footprint of one prop.
    n = 0
    for _, row, spans in _rows(src[_PEOPLE], "furnishings", 4):
        room, x, y, index = row
        if room != key:
            continue
        n += 1
        i = _number(index)
        item = _HIDDEN.get((key, i))
        desc = "Inspection spot on a fixed piece of scenery."
        if key == "ROOM_CURIO_SHOP" and i in (1, 2):
            desc = "This square opens for walking after the display bed is sold."
        event = dict(id=f"search:{key}:{n}", type="ITEM" if item else "PROP",
                     x=_number(x), y=_number(y), index=i, value=item or str(i),
                     name=f"Hidden {item}" if item else f"Inspect {i}", movable=bool(item),
                     note="Moves the hidden item and its Itemfinder signal." if item else desc)
        yield event, [(_PEOPLE, spans[1:3])]


def _appliances(src):
    names = ("Oven", "Washer", "Fridge", "Table fan", "Mower")
    rows = list(_rows(src[_IN], "home_appliances", 2))
    if len(rows) != len(names):
        raise ValueError("Unexpected number of home appliances")
    for i, (_, row, spans) in enumerate(rows):
        x, y = map(_number, row)
        note = ("The fridge replaces a built-in kitchen cabinet." if i == 2 else
                "Keep the fan on the dining table." if i == 3 else
                "Place a purchased appliance on free floor away from Mom’s route.")
        yield (dict(id=f"delivery:{i}", x=x, y=y, type="PROP", name=names[i], movable=i != 2,
                    note=note, index=i+2, value=names[i]), [(_IN, spans)])


def _scripted(src, key):
    # The six Valencia rooms and hangar cast their actors in enter() and
    # island_cast() instead of using residents.inc.
    if key == "ROOM_HANGAR":
        cast = re.search(r"if\s*\(s->room\s*==\s*ROOM_HANGAR\)\s*\{(.*?)return;",
                         src["island_walk.inc"], re.S)
        if not cast:
            raise ValueError("Cannot locate the hangar cast")
        body = cast[1]
    elif key in {"ROOM_HOME_1F", "ROOM_HOME_2F", "ROOM_LAB", "ROOM_LAB_B1",
                 "ROOM_NEIGHBOR", "ROOM_IVY_HOUSE"}:
        enter = re.search(r"s->room_reveal\s*=\s*room\s*==\s*ROOM_HOME_2F(.*?)if\s*\(dining_left",
                          src["story.c"], re.S)
        if not enter:
            raise ValueError("Cannot locate the Valencia cast")
        matches = re.findall(r"if\s*\(room\s*==\s*" + key + r"\)\s*(\{[^}]*\}|[^;]*;)", enter[1])
        body = "\n".join(matches)
    else:
        return
    actors = re.findall(r"=\s*player\(\s*(\d+),\s*(\d+),\s*(\w+),\s*(ACT_\w+)\)", body)
    if len(actors) != body.count("player("):
        raise ValueError(f"Unsupported actor placement in {key}")
    for i, (x, y, direction, role) in enumerate(actors, 1):
        yield (dict(id=f"cast:{key}:{i}", type="LOCAL", name=_title(role[4:]), value=role,
                    x=int(x), y=int(y), index=i, facing=_DIRECTIONS.index(direction), movable=False,
                    note="This actor starts at a fixed position in the room script."), [])


def _seats(src, key, cells, width):
    """Match dining_left and the seat exceptions in indoor_chair."""
    seats = {}
    table = src["indoors.h"].split("static inline int dining_left", 1)[1].split("default:", 1)[0]
    for cases, x in re.findall(r"((?:case\s+ROOM_\w+:\s*)+)return\s+(\d+);", table):
        if key in re.findall(r"ROOM_\w+", cases):
            for y in (3, 4):
                seats[int(x), y] = "right"
                seats[int(x)+3, y] = "left"

    def row(first, last, y, direction="down"):
        for x in range(first, last+1):
            seats[x, y] = direction

    if key in {"ROOM_TANGELO_NORTH_HOUSE", "ROOM_TANGELO_WEST_HOUSE",
               "ROOM_MANDARIN_HOUSE", "ROOM_CUT_MASTER_HOUSE"}:
        seats[7, 1] = "down"
    elif key == "ROOM_TANGELO_SOUTH_HOUSE":
        seats[2, 2] = "down"
        row(5, 6, 1)
    elif key.endswith("_CENTER") and key != "ROOM_TRADE_CENTER":
        for x in (0, 7):
            for y in (6, 7):
                seats[x, y] = "right"
        row(8, 9, 5)
    elif key == "ROOM_KINNOW_MAIL":
        row(6, 7, 5)
    elif key == "ROOM_HANGAR":
        row(4, 7, 5)
    elif key == "ROOM_POKECENTER_2F":
        row(6, 8, 6)
        row(10, 12, 6)
    elif key.endswith("_GATE_2F"):
        row(4, 7, 7)
        seats[3, 8], seats[8, 8] = "right", "left"
    elif key in {"ROOM_NAVEL_UPPER", "ROOM_NAVEL_LOWER"}:
        for i, c in enumerate(cells):
            if c == "u":
                seats[i % width, i//width] = "down"
    elif key in {"ROOM_ROUTE_56_GATE", "ROOM_ROUTE_59_GATE"}:
        for y in (6, 7, 8):
            seats[2, y] = "right"
        seats[8, 10] = "left"
    elif key in {"ROOM_ROUTE_51_GATE", "ROOM_ROUTE_53_GATE",
                 "ROOM_ROUTE_57_GATE", "ROOM_ROUTE_58_GATE"}:
        if key in {"ROOM_ROUTE_57_GATE", "ROOM_ROUTE_58_GATE"}:
            seats[3, 3] = seats[3, 4] = "left"
        row(4, 7, 9)
    return [dict(x=x, y=y, facing=d) for (x, y), d in seats.items()]


def _protect(key, x, y):
    # Keep scripted routes and spinner chains out of the painting tools.
    if key == "ROOM_RADIO_B1":
        return x < 20 and y < 20 or x >= 28 and y <= 3 or (x, y) == (32, 31)
    if key == "ROOM_RADIO_B2":
        return 4 <= x <= 9 or y <= 3
    return False


def _blocks(room, cells, events):
    key = room["id"]
    editable = key in _RADIO and not room["shared"]
    width, height = 2*room["w"], 2*room["h"]
    # IDs 0..15 are the four solid-square bits. Reserve them even when
    # unused so painting and a reload cannot renumber any other stamps.
    quads = ["".join("#" if mask & 1 << q else "=" for q in range(4)) for mask in range(16)]
    result, editable_at = [], []
    occupied = {(e["x"], e["y"]) for e in events}
    for y in range(0, height, 2):
        for x in range(0, width, 2):
            corners = [(x, y), (x+1, y), (x, y+1), (x+1, y+1)]
            quad = "".join(cells[v*width+u] for u, v in corners)
            if quad not in quads:
                quads.append(quad)
            i = quads.index(quad)
            if editable and i < 16 and not any((u, v) in occupied or _protect(key, u, v)
                                               for u, v in corners):
                editable_at.append(len(result))
            result.append(i)
    palette = [dict(id=i, quads=q, paintable=editable and i < 16)
               for i, q in enumerate(quads) if editable or i in result]
    return result, palette, editable_at


def _merge_events(original, events):
    return [dict(a, x=b["x"], y=b["y"]) for a, b in zip(original, events)]


def _components(cells, width, blocked=()):
    # The basements have separate sectors joined only by warp panels.
    # Cross-room warps themselves are deliberately not graph edges here.
    labels = {}
    for i, c in enumerate(cells):
        if i in labels or i in blocked or c not in _WALK:
            continue
        labels[i] = i
        stack = [i]
        while stack:
            at = stack.pop()
            for other in _adjacent(at, width, len(cells)):
                if other not in labels and other not in blocked and cells[other] in _WALK:
                    labels[other] = i
                    stack.append(other)
    return labels


def _adjacent(at, width, length):
    if at % width:
        yield at-1
    if at % width < width-1:
        yield at+1
    if at >= width:
        yield at-width
    if at+width < length:
        yield at+width


def _sectors(before, after):
    # Distinct chambers must stay separate, and the paint tool cannot
    # leave disconnected floor behind or remove a whole chamber.
    links = {(before[i], after[i]) for i in before.keys() & after.keys()}
    if (len(links) != len(set(before.values())) or len(links) != len(set(after.values()))
            or {a for a, _ in links} != set(before.values())
            or {b for _, b in links} != set(after.values())):
        raise ValueError("Keep the existing passages connected and separate chambers apart.")
    return dict(links)


def _check(room, blocks, incoming, heights):
    if heights is not None and (type(heights) is not list or heights != room["heights"]
                                or any(type(h) not in (int, float) for h in heights)):
        raise ValueError("Room floors have a fixed elevation.")
    incoming, moved = _validate(room, blocks, incoming)
    events = _merge_events(room["events"], incoming)
    palette = {p["id"]: p["quads"] for p in room["palette"]}
    width, key = 2*room["w"], room["id"]
    cells = _cells(blocks, palette, room["w"])
    old = room["cells"]
    edits = [i for i, pair in enumerate(zip(room["blocks"], blocks)) if pair[0] != pair[1]]
    if edits and not room["editableBlocks"]:
        raise ValueError(room["editNote"])
    allowed = set(room["paintable"])
    for i in edits:
        if i not in allowed or blocks[i] >= 16:
            raise ValueError("Paint only open floorplan blocks. Keep events and scripted tiles clear.")

    def pos(e):
        return e["y"]*width+e["x"]

    warnings = []
    seats = {pos(s) for s in room["seats"]}
    occupied = Counter(map(pos, events))
    previous = _components(old, width)
    after = _components(cells, width) if edits else previous
    regions = _sectors(previous, after)
    if edits:
        warnings.append("Check Radio Tower sight lines and the playable puzzle after rebuilding.")
    if edits or any(e["type"] == "WARP" and e["id"] in moved for e in events):
        # Crossing a pad teleports immediately. It cannot be the only
        # route through what looked like a connected stretch of floor.
        def without_pads(rows, grid):
            return _components(grid, width, {pos(e) for e in rows if e["type"] == "WARP"})

        _sectors(without_pads(room["events"], old), without_pads(events, cells))
    for was, e in zip(room["events"], events):
        at = pos(e)
        kind = e["type"]
        if e["id"] not in moved:
            continue
        if occupied[at] > 1:
            raise ValueError(f"{e['name']} overlaps another event.")
        x, y = e["x"], e["y"]
        floor = cells[at] == "=" and at not in seats
        if kind == "WARP":
            if _protect(key, x, y) and not (key == "ROOM_RADIO_B1" and x < 20 and y <= 3):
                raise ValueError("Keep the warp clear of scripted paths and spinner lanes.")
            if not floor or regions.get(previous.get(pos(was))) != after.get(at):
                raise ValueError("Place a teleport pad on open floor in its original chamber.")
            if not any(cells[j] == "=" for j in _adjacent(at, width, len(cells))):
                raise ValueError("Keep one clear step beside the teleport pad.")
            warnings.append("Test both directions of the moved teleport link.")
        elif kind == "LOCAL":
            if not floor and at not in seats:
                raise ValueError(f"{e['name']} needs open floor or a free seat.")
            if key == "ROOM_RADIO_B1" and (_protect(key, x, y)
                                         or regions.get(previous.get(pos(was))) != after.get(at)):
                raise ValueError("Keep the trainer in the original patrol area.")
            if key == "ROOM_TANGELO_CENTER" and 2 <= x <= 4 and y >= 3:
                raise ValueError("Keep Tracey’s departure route clear.")
        elif kind == "ITEM":
            if cells[at] not in "#=" or at in seats:
                raise ValueError("Place a hidden item on reachable floor or beside an accessible wall.")
        elif kind == "CREATURE":
            if key == "ROOM_MIKAN_GYM":
                if cells[at] != "~" or not 5 <= y <= 11:
                    raise ValueError(e["note"])
            elif not floor:
                raise ValueError(f"{e['name']} needs a free floor tile.")
        elif e["id"].startswith("delivery:"):
            if e["index"] == 5:
                if x not in (5, 6) or y not in (3, 4):
                    raise ValueError(e["note"])
            elif not floor or x >= 10 or (x >= 7 and y in (4, 5)):
                raise ValueError(e["note"])

    if edits or moved:
        # Keep existing access to doors and interactable markers. Do not
        # assume every source actor is visible at once (e.g. shift guards).
        def occupied_tiles(rows):
            return {pos(e) for e in rows if e["type"] in ("CREATURE", "LOCAL")
                    or e["id"].startswith(("delivery:", "resident:"))}

        clear_before = _components(old, width, occupied_tiles(room["events"]))
        clear_after = _components(cells, width, occupied_tiles(events))
        def reachable(graph, entry, markers):
            found = set()
            for e in markers:
                at = pos(e)
                # Some long displays expose the same inspection script
                # across several tiles. A single clear approach suffices.
                group = ("inspect", e["index"]) if e["id"].startswith("search:") else e["id"]
                indices = (at,) if e["type"] == "WARP" else _adjacent(at, width, len(cells))
                if any(graph.get(i) == graph[entry] for i in indices):
                    found.add(group)
            return found

        entrances = [(pos(a), pos(b)) for a, b in zip(room["events"], events) if a["type"] == "WARP"]
        for originally, now in entrances:
            if originally not in clear_before:
                continue
            if now not in clear_after:
                raise ValueError("Keep the room entrance open.")
            lost = reachable(clear_before, originally, room["events"]) - reachable(clear_after, now, events)
            if lost:
                name = next((e["name"] for e in events if e["id"] in lost), "the inspection point")
                raise ValueError(f"Leave a clear approach to {name}.")
        if any(e["type"] == "LOCAL" and e["id"] in moved for e in events):
            warnings.append("Check dialogue, facing and any scripted movement in the room.")
    for e in events:
        if e["type"] == "WARP" and e["movable"]:
            cells[pos(e)] = "P"
    return cells, events, list(dict.fromkeys(warnings))


class Rooms:
    """Read the checked-in room data on every request, with no disk writes."""

    def __init__(self, root: Path):
        self.root = Path(root).resolve()

    def _sources(self, *names):
        return {name: (self.root/"src"/name).read_bytes().decode("utf8") for name in names}

    def catalog(self):
        text = self._sources("indoors.h", _IN)
        data, _ = _catalog({k: _clean(v) for k, v in text.items()})
        return list(data.values())

    def _read(self, key):
        text = self._sources("indoors.h", _IN, _PEOPLE, _PETS, "shore_data.inc",
                             "island_walk.inc", "story.c", "north_radio.inc")
        src = {k: _clean(v) for k, v in text.items()}
        catalog, tables = _catalog(src)
        if type(key) is not str or key not in catalog:
            raise ValueError("Unknown room")
        room = catalog[key]
        width, height = room["w"]*2, room["h"]*2
        cells, spans = _grid(src[_IN], room)
        events = _warps(src, catalog, tables, key, cells)
        events.extend(_cast(src, key))
        events.extend(_scripted(src, key))
        if key == "ROOM_HOME_1F":
            events.extend(_appliances(src))
        positions = {e["id"]: refs for e, refs in events}
        if len(events) != len(positions):
            raise ValueError(f"Duplicate event index in {key}")
        markers = [e for e, _ in events]
        if any(e["x"] >= width or e["y"] >= height for e in markers):
            raise ValueError(f"Event outside {key}")
        seats = _seats(src, key, cells, width)
        blocks, palette, paintable = _blocks(room, cells, markers)
        info = {c: dict(name=label, color=color, height=h, kind=kind, walkable=c in _WALK,
                        token="IN_"+token)
                for token, (c, label, kind, color, h) in _STYLE.items() if c in cells or c == "P"}
        if paintable:
            info["="].update(color="#a3abb8")
            info["#"].update(name="Radio wall", color="#4e5870")
        if "~" in cells:
            info["~"] = dict(name="Pool water", kind="water", color="#459ec1", height=0,
                             walkable=False, token="IN_WALL")
        heights = [0]*((width+1)*(height+1))
        if paintable:
            note = "Paint open Radio Tower blocks. Events, machinery and scripted paths are protected."
        elif room["shared"]:
            note = "Several rooms share this grid. Move individual markers without changing their floorplan."
        else:
            note = "The 3D walls and furniture use fixed geometry. Move unlocked markers in Events."
        room.update(blocks=blocks, cells=cells, events=markers, palette=palette,
                    legend={c: v["name"] for c, v in info.items()}, cellInfo=info, seats=seats,
                    editableBlocks=bool(paintable), paintable=paintable, editNote=note,
                    heights=heights, bakedHeights=heights.copy(), heightLocked=list(range(len(heights))),
                    heightBounds=dict(min=0, max=0, step=1), heightEdits=[], cuts=[], shifts=[],
                    connections=[], warnings=[])
        room["rev"] = hashlib.sha256(json.dumps(room, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
        return room, text, spans, positions

    def map(self, id):
        return self._read(id)[0]

    def warnings(self, id, blocks, events=None, heights=None):
        return _check(self.map(id), blocks, events, heights)[2]

    def render(self, id, rev, blocks, events=None, heights=None):
        """Return changed source files only. Each path is absolute, each value bytes."""
        room, text, grid, coords = self._read(id)
        if rev != room["rev"]:
            raise ValueError("Room changed on disk. Reload before saving.")
        cells, events, _ = _check(room, blocks, events, heights)
        edits = defaultdict(list)
        for c, (first, last) in zip(cells, grid):
            if text[_IN][first:last] != _TOKENS[c]:
                edits[_IN].append((first, last, _TOKENS[c]))
        for old, new in zip(room["events"], events):
            for name, spans in coords[old["id"]]:
                for axis, (first, last) in zip(("x", "y"), spans):
                    if old[axis] != new[axis]:
                        edits[name].append((first, last, str(new[axis])))
        changes = {}
        for name, replacements in edits.items():
            parts, pos = [], 0
            for first, last, value in sorted(replacements):
                if first < pos:
                    raise ValueError("Overlapping room edits")
                parts.extend((text[name][pos:first], value))
                pos = last
            parts.append(text[name][pos:])
            changes[self.root/"src"/name] = "".join(parts).encode("utf8")
        return changes
