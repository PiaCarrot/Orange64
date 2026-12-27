"""Orange 64's checked-in field maps, with lossless, write-free edits.

Map dimensions and connection offsets use four-unit blocks. Events and cells use
two-unit movement squares. Heights include the last border of shared vertices.
A revision covers the actual map, not the file containing all its neighbours.
"""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import re
import struct

if __package__:
    from .shore_archive import read_directory, MAX_AREAS, MAX_DISTRICTS
else:
    from shore_archive import read_directory, MAX_AREAS, MAX_DISTRICTS


_HOME = {"V": "VALENCIA", "R": "ROUTE", "N": "NORTH"}
_WORLD = "world.c"
_SHORE = "shore_data.inc"
_TRAINERS = "encounter_tables.inc"
_ARRAY = r"\b%s(?:\[[^\]]*\])+\s*=\s*\{"
_BLOCK = re.compile(r"0x[0-9a-fA-F]{2}\b")
_QUAD = re.compile(r"""\[0x([a-fA-F\d]{2})\]\s*=\s*(?:"(.{4})"|\{('.'[,]?){4}\})""")
_LEGEND = {
    "#": "Wall", ".": "Grass", "g": "Tall grass", "=": "Floor", ":": "Sand",
    "~": "Water", ",": "Puddle", "w": "Whirlpool", "c": "Cut tree",
    ">": "Hop right", "v": "Hop down", "]": "Hop down or right", "[": "Hop down or left",
    "r": "Rock climb", "C": "Climb", "s": "Snow", "u": "Pit", "I": "Ice",
    "W": "Headbutt tree", "F": "Waterfall", "d": "Down wall", "^": "Up wall",
    "l": "Ladder", "i": "Dive down", "j": "Dive up", "t": "Rail", "T": "Horizontal rail",
    "V": "Rail hop", "o": "Rock", "D": "Entrance", "h": "Hot water", "a": "Cave floor",
    "p": "Pond", "L": "Exit left", "R": "Exit right", "S": "Exit down", "U": "Exit up",
}

# Edges that cross banks, plus the Route 57 gate. Other continuous edges
# touch in district space. Positive offsets place the neighbour right/down.
_LINKS = (
    ("NORTH", "U", "ROUTE51", 0), ("NORTH", "L", "TANGELO", -1),
    ("ROUTE54", "U", "MANDARIN", -4), ("MIKAN", "U", "THICKET", 9),
    ("PINKAN", "R", "ROUTE56_WEST", 0), ("FUKUHARA", "R", "ROUTE56_EAST", 0),
    ("KINNOW", "R", "ROUTE57", -24), ("ROUTE57", "R", "GRAPEFRUITS", 5),
    ("OVALE", "R", "ROUTE58", 0), ("GRAPEFRUITS", "U", "ROUTE58", 0),
    ("GRAPEFRUITS", "U", "ROUTE58_EAST", 13), ("GRAPEFRUITS", "D", "ROUTE59", 4),
)


def _connections(areas):
    result = {key: [] for key in areas}

    def join(a, side, b, offset):
        opposite = {"U": "D", "D": "U", "L": "R", "R": "L"}[side]
        axis = "w" if side in "UD" else "h"
        start, stop = max(0, offset), min(areas[a][axis], offset + areas[b][axis])
        if stop <= start:
            return
        for src, dest, direction, shift in ((a, b, side, offset), (b, a, opposite, -offset)):
            result[src].append(dict(to=dest, side=direction, offset=shift, start=max(0, shift),
                                    length=stop-start, gate={a, b} == {"KINNOW", "ROUTE57"}))

    for a, left in areas.items():
        for b, right in areas.items():
            if left["district"] != right["district"]:
                continue
            dx, dz = right["x"] - left["x"], right["z"] - left["z"]
            if dx == 4*left["w"]:
                join(a, "R", b, dz//4)
            if dz == 4*left["h"]:
                join(a, "D", b, dx//4)
    for link in _LINKS:
        join(*link)
    # Only one block of the bamboo walk is traversable across this join.
    for key, dest, start in (("MIKAN", "THICKET", 16), ("THICKET", "MIKAN", 7)):
        next(row for row in result[key] if row["to"] == dest).update(start=start, length=1)
    return result


def _array(text, name):
    start = re.search(_ARRAY % re.escape(name), text)
    if not start:
        raise ValueError(f"Missing map table {name}")
    return start.end(), text.index("};", start.end())


def _rows(text, name):
    """Yield original character positions, including CR in a CRLF file."""
    start, stop = _array(text, name)
    for hit in re.compile(r"(?m)^[ \t]*(\S[^\r\n]*)").finditer(text, start, stop):
        if not hit[1].startswith("//"):
            yield hit.start(1), hit[1]


def _blocks(text, name, count):
    a, b = _array(text, name)
    if re.sub(_BLOCK, "", text[a:b]).strip(" \n\r\t{},"):
        raise ValueError(f"Unexpected syntax in {name}")
    values = list(_BLOCK.finditer(text, a, b))
    if len(values) != count:
        raise ValueError(f"Wrong number of blocks in {name}")
    return values


def _palette(text, name):
    result = {}
    for _, row in _rows(text, name):
        m = _QUAD.match(row)
        if not m or int(m[1], 16) in result:
            raise ValueError(f"Invalid {name} quadrant row {row}")
        result[int(m[1], 16)] = m[2] or "".join(re.findall(r"'(.)'", row))
    return result


def _cells(blocks, palette, width):
    out = []
    for start in range(0, len(blocks), width):
        line = [palette[b] for b in blocks[start:start+width]]
        for q in (0, 2):
            for chars in line:
                out.extend(chars[q:q+2])
    return out


def _tables(text):
    catalog, keys, info = {}, {}, {}
    for _, line in _rows(text[_SHORE], "shores"):
        key, body = line.split("]={", 1)
        key = key[1:]
        code, district, x, z, width, depth, exits, grid, kind, warps = body.rstrip(",}").split(",")
        if not 0 <= int(district) < MAX_DISTRICTS:
            raise ValueError(f"Invalid terrain district for {key}")
        x, z, w, h = map(int, (x, z, width, depth))
        if (x | z | w | h) & 3 or x+w > 228 or z+h > 216 or not w or not h:
            raise ValueError(f"Invalid field bounds for {key}")
        keys[int(code, 16)] = key
        info[key] = (grid, int(exits), warps)
        catalog[key] = dict(id=key, district=int(district), x=x, z=z, w=w//4, h=h//4,
                            tileset=kind if int(district) else "home")

    # The enum contains one additional field, the procedural Blimp Hangar.
    world = text[_WORLD]
    first, end = _array(world, "names")
    labels = re.findall(r'"([^"]+)"', world[first:end])
    first, end = _array(world, "landing")
    coords = re.findall(r"\{(WEST\+)?(\d+),(\d+)\}", world[first:end])
    names = re.search(r"enum\s*\{\s*(VALENCIA,\s*ROUTE,[^}]+),\s*AREAS\s*}", text["world.h"])
    if not names:
        raise ValueError("Missing field area enum")
    keys_ordered = [s.strip() for s in names[1].split(",")]
    if len(keys_ordered) > MAX_AREAS:
        raise ValueError("Field area IDs overlap reserved Fly destinations")
    if len(coords) != len(labels) or len(labels) != len(keys_ordered) or set(keys_ordered) != set(catalog) | {"HANGAR"}:
        raise ValueError("Map names, landings and area enum have diverged")
    landings = {}
    for key, label, (west, x, z) in zip(keys_ordered, labels, coords):
        if key == "HANGAR":
            continue
        m = catalog[key]
        m["name"] = label
        landings[key] = ((int(x) + (48 if west else 0) - m["x"])//2, (int(z) - m["z"])//2)
    return catalog, info, keys, landings


def _relief(root, area):
    """Follow the same 4x4-page indirection as src/terrain.c:sample_at."""
    district = area["district"]
    with (root/"filesystem/shores.bin").open("rb") as stream:
        entries, _ = read_directory(stream)
        if not 0 <= district < len(entries):
            raise ValueError("Missing terrain bank")
        address, size, _, _ = entries[district]
        stream.seek(address)
        meta = stream.read(size)
    heights, shifts, cuts = [], [], []
    for y in range(2*area["h"]+1):
        for x in range(2*area["w"]+1):
            i, j = area["x"]//2 + x, area["z"]//2 + y
            # 512-byte TLUT, 29x27 aligned sector map, 30x28 block indices.
            first = struct.unpack_from(">H", meta, 2080 + 2*(30*(j//4) + i//4))[0]
            address = 3760 + 4*(first + 4*(j % 4) + i % 4)
            h, _, flags = struct.unpack_from(">hBB", meta, address)
            heights.append(h/128)
            if flags & 240:
                dx = bool(flags & 16) - bool(flags & 32)
                dz = bool(flags & 64) - bool(flags & 128)
                shifts.append(dict(x=x, y=y, dx=dx*80/128, dz=dz*80/128))

    path = root/"src"/f"ground_cuts_{district}.inc"
    if path.exists():
        for line in path.read_text(encoding="utf8").splitlines():
            if not line.lstrip().startswith("{"):
                continue
            u, v, nw, ne, sw, se = map(int, re.findall(r"-?\d+", line))
            x, y = (u-area["x"])//2, (v-area["z"])//2
            if 0 <= x < area["w"]*2 and 0 <= y < area["h"]*2:
                cuts.append(dict(x=x, y=y, heights=[q/128 for q in (nw, ne, sw, se)]))
    return dict(heights=heights, shifts=shifts, cuts=cuts)


def _trainers(text, key):
    # The interaction position and the sight origin must move together.
    rows = list(_rows(text, "field_trainers"))
    for _, row in _rows(text, "field_ranges"):
        m = re.match(rf"\[{key}\]\s*=\s*\{{(\d+),\s*(\d+)\}}", row)
        if not m:
            continue
        start, count = map(int, m.groups())
        trainers = {}
        for pos, entry in rows[start:start+count]:
            x, y, sight, face, spin, _, index, periods = entry.strip("{},").split(",")
            trainers[int(index)] = (pos, entry, dict(sight=int(sight), facing=int(face),
                                                      spin=int(spin), periods=int(periods)))
        if len(trainers) != count:
            raise ValueError(f"Invalid trainer rows for {key}")
        return trainers
    return {}


def _warps(text, exits, name, keys, catalog):
    if not exits:
        return {}
    rooms = {int(n, 16): k for k, n in re.findall(
        r"\[(ROOM_\w+)\]\s*=\s*\{[^,]+,[^,]+,\s*(0x[\da-fA-F]+),", text["indoors.c"])}
    result = {}
    for number, (_, line) in enumerate(_rows(text[_SHORE], name), 1):
        code, x, y, dest, side = line.strip("{},").split(",")
        value = int(code, 16)
        record = dict(warp=number, x=int(x), y=int(y), side=side.strip("'"),
                      toWarp=int(dest), toMap=value)
        if value in keys:
            record.update(to=keys[value], name=catalog[keys[value]]["name"])
        elif value in rooms:
            room = rooms[value]
            record.update(room=room, name=room[5:].replace("_", " ").title())
        else:
            record.update(name=f"Exit {number}")
        result[number] = record
    if exits != len(result):
        raise ValueError(f"Wrong number of exits in {name}")
    return result


_COORD = re.compile(r"\{(?P<x>\d+),\s*(?P<y>\d+),\s*")
_BASE_EVENT = re.compile(
    r'\{(?P<map>[VRN])\((?P<x>\d+),\s*(?P<y>\d+)\),\s*(?P<type>\w+),\s*"(?P<name>[^"]*)"')
_HOME_RAW = re.compile(
    r'\{WEST\+(?P<x>\d+),\s*(?P<y>\d+),\s*(?P<type>\w+),\s*"(?P<name>[^"]*)"')
_FIXED = {"DOOR", "TREE", "WHIRLPOOL", "DEPTH", "BOULDER", "MONUMENT"}


def _location(filename, pos, match, scale=1):
    # Reapply the delta, so story-specific half-square offsets survive.
    return [(filename, pos + match.start(axis), pos + match.end(axis),
             axis, int(match[axis]), scale) for axis in ("x", "y")]


def _home_events(world, area):
    result, positions = [], {}
    key = area["id"]
    rooms = {30: "ROOM_HOME_1F", 31: "ROOM_NEIGHBOR", 32: "ROOM_IVY_HOUSE",
             33: "ROOM_LAB", 34: "ROOM_LAB"}
    for i, (pos, line) in enumerate(_rows(world, "island_spots")):
        m = _BASE_EVENT.search(line)
        if m:
            if _HOME[m["map"]] != key:
                continue
            x, y = int(m["x"]), int(m["y"])
            spans = _location(_WORLD, pos, m)
        else:
            m = _HOME_RAW.search(line)
            if not m:  # Two literal-coordinate doors on the procedural Hangar.
                if re.match(r'\{\d+,\d+,DOOR,"Blimp Hangar"', line):
                    continue
                raise ValueError(f"Unsupported home event {line}")
            x, y = (48+int(m["x"])-area["x"])//2, (int(m["y"])-area["z"])//2
            if not (0 <= x < area["w"]*2 and 0 <= y < area["h"]*2):
                continue
            spans = _location(_WORLD, pos, m, 2)
        uid = f"spot:0:{i}"
        event = dict(id=uid, type=m["type"], index=i, x=x, y=y, name=m["name"],
                     value=m["name"], movable=m["type"] not in _FIXED)
        if i in rooms:
            event.update(room=rooms[i])
        if event["movable"]:
            positions[uid] = spans
        result.append(event)
    return result, positions


def _shore_events(text, area, warps):
    result, positions = [], {}
    key, bank = area["id"], area["district"]
    spot = list(_rows(text[_SHORE], f"coast_spots_{bank}"))
    info = list(_rows(text[_SHORE], f"coast_events_{bank}"))
    if len(spot) != len(info) or len(spot) > 64:
        raise ValueError(f"Invalid spot table for district {bank}")
    trainers = _trainers(text[_TRAINERS], key)
    for i, ((pos, line), (_, raw)) in enumerate(zip(spot, info)):
        value, zone, number = raw.strip("{},").rsplit(",", 2)
        if zone != key:
            continue
        index, uid = int(number), f"spot:{bank}:{i}"
        coords = _COORD.match(line)
        if not coords:
            raise ValueError(f"Invalid map event {line}")
        kind, title = line[coords.end():].split(",", 1)
        name = json.JSONDecoder().raw_decode(title)[0]
        x, y = (int(coords["x"]) - area["x"])//2, (int(coords["y"]) - area["z"])//2
        event = dict(id=uid, type=kind, x=x, y=y, name=name, index=index,
                     value=value, movable=kind not in _FIXED)
        spans = _location(_SHORE, pos, coords, 2)
        if kind == "DOOR":
            door = warps.pop(index)
            if (x, y) != (door["x"], door["y"]):
                raise ValueError(f"Door position disagrees with exit {index} on {key}")
            event.update(door)
        if kind == "LOCAL" and index in trainers:
            start, source, attributes = trainers.pop(index)
            m = _COORD.match(source)
            if not m or (int(m["x"]), int(m["y"])) != (x, y):
                raise ValueError(f"Trainer origin disagrees with spot {uid}")
            spans.extend(_location(_TRAINERS, start, m))
            event.update(trainer=True, **attributes)
        if event["movable"]:
            positions[uid] = spans
        result.append(event)
    if trainers:
        raise ValueError(f"Trainer without a matching spot on {key}")
    for number, record in warps.items():
        # The bamboo walk and pit transitions have no door Spot.
        result.append(dict(id=f"warp:{key}:{number}", type="WARP", movable=False,
                           index=number, value=str(record["toMap"]), **record))
    if key == "KINNOW" and not any(e["type"] == "DOOR" and (e["x"], e["y"]) == (34, 12) for e in result):
        result.append(dict(id="script:KINNOW:boutique", type="DOOR", x=34, y=12,
                           movable=False, name="Citrus Boutique", value="CITRUS_BOUTIQUE"))
    return result, positions


# Author a sparse absolute lattice. Repeated baking must never add the brush
# height a second time. Keep the physical border and non-shared cliff corners
# in the hands of the original district baker.
_HEIGHTS = Path("tools/map_editor/heights")


def _locked(w, h, cuts, shifts):
    stride, rows = 2*w+1, 2*h+1
    locked = {i for j in (0, rows-1) for i in range(j*stride, (j+1)*stride)}
    locked.update(j*stride+i for j in range(rows) for i in (0, stride-1))
    for x, y in cuts:
        locked.update((y+j)*stride+x+i for j in (0, 1) for i in (0, 1))
    locked.update(y*stride+x for x, y in shifts)
    return locked


def _vertices(path, area, locked):
    if not path.exists():
        return {}
    record = json.loads(path.read_bytes())
    if (not isinstance(record, dict) or record.get("version") != 1 or
            record.get("area") != area["id"] or not isinstance(record.get("vertices"), list)):
        raise ValueError(f"Invalid height patch {path.name}")
    result = {}
    width = 2*area["w"] + 1
    for item in record["vertices"]:
        if type(item) is not list or len(item) != 3 or any(type(v) is not int for v in item):
            raise ValueError(f"Invalid height vertex in {path.name}")
        x, y, q = item
        i = y*width + x
        if not (0 <= x < width and 0 <= y <= area["h"]*2 and -32768 <= q <= 32767):
            raise ValueError(f"Height vertex out of range in {path.name}")
        if i in locked or i in result:
            raise ValueError(f"Fixed or duplicate vertex ({x}, {y}) in {path.name}")
        result[i] = q
    return result


def _triples(width, values):
    return [[i % width, i//width, q] for i, q in sorted(values.items())]


def _height_layer(root, area):
    relief = _relief(root, area)
    locked = _locked(area["w"], area["h"],
                     [(p["x"], p["y"]) for p in relief["cuts"]],
                     [(p["x"], p["y"]) for p in relief["shifts"]])
    patch = _vertices(root/_HEIGHTS/(area["id"]+".json"), area, locked)
    relief.update(bakedHeights=relief["heights"].copy(), heightLocked=sorted(locked),
                  heightEdits=_triples(2*area["w"]+1, patch),
                  heightBounds=dict(min=-256, max=32767/128, step=1/128))
    for i, q in patch.items():
        relief["heights"][i] = q/128
    return relief


def _height_edit(area, heights):
    if heights is None:
        return None, []
    width, base = 2*area["w"] + 1, area["heights"]
    if type(heights) is not list or len(heights) != len(base):
        raise ValueError("Keep the original terrain vertex dimensions")
    locked = set(area["heightLocked"])
    patch = {y*width+x: q for x, y, q in area["heightEdits"]}
    changed = []
    for i, v in enumerate(heights):
        if type(v) not in (int, float) or not -256 <= v <= 32767/128:
            raise ValueError(f"Invalid vertex height at index {i}")
        q = round(v*128)
        if q/128 == base[i]:
            continue
        if i in locked:
            raise ValueError(f"Fixed seam or cliff vertex ({i % width}, {i//width})")
        changed.append(i)
        if q/128 == area["bakedHeights"][i]:
            patch.pop(i, None)
        else:
            patch[i] = q
    if not changed:
        return None, []
    warnings = ["Rebake to apply edited heights to the ground, lighting and scenery."]
    if any(abs(heights[i]-heights[i+d]) > 1 for i in changed for d in (-1, 1, -width, width)):
        warnings.append("Steep height changes can clip actors or leave doors above their approaches.")
    record = dict(version=1, area=area["id"], vertices=_triples(width, patch))
    return (json.dumps(record, separators=(",", ":"))+"\n").encode("ascii"), warnings


def apply_heights(root, bank, y, flags, cuts):
    """Apply authored Q7 heights only at shared, unshifted, interior vertices.

    Called by the native terrain generators before computing lighting and
    packing the mesh. Validate against the new geometry, as a block edit
    can introduce a ledge where a height was previously allowed.
    """
    directory = Path(root)/_HEIGHTS
    if not directory.is_dir():
        return
    for area in Terrain(root).catalog():
        if area["district"] != bank:
            continue
        path = directory/(area["id"]+".json")
        if not path.exists():
            continue
        x0, z0 = area["x"]//2, area["z"]//2
        w, h = area["w"], area["h"]
        split = [(x//2 - x0, z//2 - z0) for x, z in cuts
                 if 0 <= x//2-x0 < 2*w and 0 <= z//2-z0 < 2*h]
        shifted = [] if flags is None else [
            (u, v) for v in range(2*h+1) for u in range(2*w+1)
            if int(flags[z0+v, x0+u]) & 240]
        patch = _vertices(path, area, _locked(w, h, split, shifted))
        for i, q in patch.items():
            v, u = divmod(i, 2*w+1)
            y[z0+v, x0+u] = q/128


def _validate(area, blocks, events):
    if type(blocks) is not list or len(blocks) != area["w"] * area["h"]:
        raise ValueError("Keep the original map dimensions")
    allowed = {row["id"] for row in area["palette"]}
    for i, block in enumerate(blocks):
        if type(block) is not int or block not in allowed:
            raise ValueError(f"Unknown block for {area['tileset']} at index {i}")
    if events is None:
        events = area["events"]
    if type(events) is not list or len(events) != len(area["events"]):
        raise ValueError("Keep all existing events in their original order")
    moved = {}
    for old, new in zip(area["events"], events):
        if type(new) is not dict or new.get("id") != old["id"]:
            raise ValueError("Event IDs and order are fixed")
        for key, value in new.items():
            if key not in ("x", "y") and (key not in old or value != old[key]):
                raise ValueError(f"Only event positions can change ({old['id']})")
        for axis, length in (("x", area["w"]), ("y", area["h"])):
            v = new.get(axis)
            if type(v) is not int or not 0 <= v < 2*length:
                raise ValueError(f"Invalid {axis} position for {old['id']}")
        if (new["x"], new["y"]) != (old["x"], old["y"]):
            if not old["movable"]:
                raise ValueError(f"{old['name']} is a fixed event")
            moved[old["id"]] = {q: new[q]-old[q] for q in ("x", "y")}
    return events, moved


def _warnings(area, blocks, events, moved):
    notices = []
    width, height = area["w"], area["h"]
    modified = {i for i, (old, new) in enumerate(zip(area["blocks"], blocks)) if old != new}
    palette = {v["id"]: v["quads"] for v in area["palette"]}
    if modified:
        notices.append("Rebake this district to update textures, elevation and the Sea Map.")
        if any(i % width in (0, width-1) or i // width in (0, height-1) for i in modified):
            notices.append("Check the map boundary and both sides of nearby connections.")
        if area["id"] == "KINNOW":
            notices.append("Kinnow's native buildings and street layout are defined separately.")
        if any(set(palette[blocks[i]] + palette[area["blocks"][i]]) & set("cwDljituV[]>v^d") for i in modified):
            notices.append("Check the affected passage, ledge or scripted movement in the game.")
    if any(e["type"] in {"LOCAL", "CREATURE"} and e["id"] in moved for e in area["events"]):
        notices.append("Check any scripted paths or sight lines that use the moved characters.")
    counts = {}
    for p in events:
        pair = p["x"], p["y"]
        counts[pair] = counts.get(pair, 0) + 1
    for old, new in zip(area["events"], events):
        x, y = new["x"], new["y"]
        i = y//2 * width + x//2
        if old["id"] not in moved and i not in modified:
            continue
        if old["id"] in moved and counts[x, y] > 1:
            notices.append(f"{old['name']} overlaps another event at ({x}, {y}).")
        if not old["movable"]:
            notices.append(f"Check the fixed {old['name']} at ({x}, {y}).")
        elif palette[blocks[i]][2*(y % 2) + x % 2] in "#WT~wF^ci":
            notices.append(f"Check access to {old['name']} at ({x}, {y}).")
    return notices


class Terrain:
    """Read the current checkout on each request. No temporary or output files."""

    def __init__(self, root: Path):
        self.root = Path(root).resolve()

    def _sources(self, *names):
        # read_text would normalize CRLF and invalidate source token offsets.
        return {name: (self.root/"src"/name).read_bytes().decode("utf8") for name in names}

    def catalog(self):
        areas, _, _, _ = _tables(self._sources(_WORLD, _SHORE, "world.h"))
        return list(areas.values())

    def _read(self, key):
        text = self._sources(_WORLD, _SHORE, "world.h", "maps.h", "indoors.c", _TRAINERS)
        catalog, info, keys, landing = _tables(text)
        if type(key) is not str or key not in catalog:
            raise ValueError("Unknown field map")
        area = catalog[key]
        width, height = area["w"], area["h"]
        legend = _LEGEND.copy()
        if not area["district"]:
            source = "maps.h"
            grid = _blocks(text[source], "blocks", 45*54)
            x0, y0 = (area["x"]-48)//4, area["z"]//4
            tokens = [grid[(y0+y)*45 + x0+x] for y in range(height) for x in range(width)]
            palette = _palette(text[source], "collision")
            legend.update(T="Headbutt tree", H="Door")
            events, positions = _home_events(text[_WORLD], area)
        else:
            source = _SHORE
            grid, count, exits = info[key]
            tokens = _blocks(text[source], grid, width*height)
            palette = _palette(text[source], area["tileset"])
            warps = _warps(text, count, exits, keys, catalog)
            events, positions = _shore_events(text, area, warps)

        blocks = [int(t[0], 16) for t in tokens]
        if any(b not in palette for b in blocks):
            raise ValueError(f"Missing collision data on {key}")
        x, y = landing[key]
        events.append(dict(id=f"landing:{key}", type="LANDING", x=x, y=y,
                           movable=False, name="Arrival point", value=key))
        connections = _connections(catalog)[key]
        used = set("".join(palette.values()))
        data = dict(area, blocks=blocks, cells=_cells(blocks, palette, width),
                    palette=[dict(id=b, quads=q) for b, q in sorted(palette.items())],
                    legend={c: legend[c] for c in sorted(used)}, events=events,
                    connections=connections, warnings=[], **_height_layer(self.root, area))
        data["rev"] = hashlib.sha256(json.dumps(data, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
        return data, text, source, tokens, positions

    def map(self, id):
        return self._read(id)[0]

    def warnings(self, id, blocks, events=None, heights=None):
        area = self.map(id)
        events, moved = _validate(area, blocks, events)
        _, notices = _height_edit(area, heights)
        return _warnings(area, blocks, events, moved) + notices

    def render(self, id, rev, blocks, events=None, heights=None):
        """Produce complete UTF-8 file contents for changed paths only.

        Events may be the full original list or its id/x/y projection, in
        source order. The caller owns preview, backup and atomic replacement.
        """
        data, text, filename, tokens, positions = self._read(id)
        if rev != data["rev"]:
            raise ValueError("Map changed on disk. Reload before saving.")
        _, moved = _validate(data, blocks, events)
        height_patch, _ = _height_edit(data, heights)
        changes = {}
        for old, new, token in zip(data["blocks"], blocks, tokens):
            if old != new:
                changes.setdefault(filename, []).append((*token.span(), f"0x{new:02x}"))
        for uid, delta in moved.items():
            for name, first, last, axis, old, scale in positions[uid]:
                if delta[axis]:
                    value = old + scale*delta[axis]
                    changes.setdefault(name, []).append((first, last, str(value)))
        result = {}
        if height_patch is not None:
            result[self.root/_HEIGHTS/(id+".json")] = height_patch
        for name, edits in changes.items():
            parts, pos = [], 0
            for first, last, replacement in sorted(edits):
                if first < pos:
                    raise ValueError("Overlapping map edits")
                parts.extend((text[name][pos:first], replacement))
                pos = last
            parts.append(text[name][pos:])
            result[self.root/"src"/name] = "".join(parts).encode("utf8")
        return result
