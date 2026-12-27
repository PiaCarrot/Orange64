"""Exercise the room editor with private source overlays, never live writes.

    python3 -B tools/map_editor/test_rooms.py
"""
import copy
from collections import Counter
import json
from pathlib import Path
import unittest

if __package__:
    from .rooms import Rooms, _check
else:
    from rooms import Rooms, _check


ROOT = Path(__file__).resolve().parents[2]


class MemoryRooms(Rooms):
    def __init__(self):
        super().__init__(ROOT)
        self.overlay = {}

    def _sources(self, *names):
        text = super()._sources(*names)
        for name in names:
            if name in self.overlay:
                text[name] = self.overlay[name].decode("utf8")
        return text

    def accept(self, changes):
        for path, payload in changes.items():
            if (path.parent != ROOT/"src" or path.name not in
                    {"indoors.c", "residents.inc", "island_rooms.inc"} or type(payload) is not bytes):
                raise AssertionError(f"Unexpected output {path}")
            self.overlay[path.name] = payload


def project(doc):
    return [{k: e[k] for k in ("id", "x", "y")} for e in doc["events"]]


def save(engine, doc, events=None):
    return engine.render(doc["id"], doc["rev"], doc["blocks"],
                         doc["events"] if events is None else events, doc["heights"])


def move(doc, uid, x, y):
    event = next(e for e in doc["events"] if e["id"] == uid)
    event.update(x=x, y=y)


def nearest_move(doc, index):
    # Search only for a candidate. All changes, reloads and reversals go
    # through the public API and its independent source parser.
    e = doc["events"][index]
    choices = ((x, y) for y in range(doc["h"]*2) for x in range(doc["w"]*2)
               if (x, y) != (e["x"], e["y"]))
    events = doc["events"].copy()
    for x, y in sorted(choices, key=lambda p: abs(p[0]-e["x"]) + abs(p[1]-e["y"])):
        events[index] = dict(e, x=x, y=y)
        try:
            _check(doc, doc["blocks"], events, None)
        except ValueError:
            continue
        return events
    raise AssertionError(f"No valid destination for {e['id']}")


class RoomTests(unittest.TestCase):
    def setUp(self):
        self.engine = MemoryRooms()

    def test_all_real_sources_and_dimensions(self):
        catalog = self.engine.catalog()
        self.assertEqual([m["roomIndex"] for m in catalog], list(range(69)))
        rooms = {m["id"]: self.engine.map(m["id"]) for m in catalog}
        self.assertEqual(len({m["layout"] for m in catalog}), 37)
        self.assertEqual(sum(len(m["cells"]) for m in rooms.values()), 8240)
        self.assertEqual(rooms["ROOM_HANGAR"]["roomIndex"], 34)
        self.assertEqual(rooms["ROOM_KINNOW_MAIL"]["mapId"], 0xfe03)
        self.assertEqual(rooms["ROOM_TIME_CAPSULE"]["events"], [])
        self.assertEqual(rooms["ROOM_HOME_1F"]["events"][0]["to"], "VALENCIA")
        self.assertEqual(rooms["ROOM_HOME_1F"]["events"][2]["room"], "ROOM_HOME_2F")
        self.assertEqual({k for k, d in rooms.items() if d["editableBlocks"]},
                         {"ROOM_RADIO_B1", "ROOM_RADIO_B2"})
        warps = 0
        for k, d in rooms.items():
            with self.subTest(room=k):
                self.assertEqual(save(self.engine, json.loads(json.dumps(d))), {})
                w, h = d["w"], d["h"]
                self.assertEqual((len(d["blocks"]), len(d["cells"])), (w*h, 4*w*h))
                self.assertEqual(len(d["heights"]), (w*2+1)*(h*2+1))
                self.assertEqual(d["heightLocked"], list(range(len(d["heights"]))))
                palette = {p["id"]: p["quads"] for p in d["palette"]}
                for i, block in enumerate(d["blocks"]):
                    p = 2*(i % w) + 4*w*(i//w)
                    self.assertEqual(palette[block], "".join(d["cells"][j] for j in (p, p+1, p+2*w, p+2*w+1)))
                for c in set(d["cells"]):
                    self.assertEqual(d["cellInfo"][c]["name"], d["legend"][c])
                for other in d["shared"]:
                    self.assertIn(k, rooms[other]["shared"])
                for e in d["events"]:
                    self.assertTrue(e["note"])
                    if e["type"] == "WARP":
                        warps += 1
                        if "room" in e:
                            target = rooms[e["room"]]
                            self.assertEqual(target["mapId"], e["toMap"])
                            targets = {p["index"] for p in target["events"] if p["type"] == "WARP"}
                            self.assertIn(e["toWarp"], targets)
        self.assertEqual(warps, 174)

    def test_each_movable_marker_round_trips_exact_bytes(self):
        moved = Counter()
        for info in self.engine.catalog():
            original = self.engine.map(info["id"])
            for i, e in enumerate(original["events"]):
                if not e["movable"]:
                    continue
                with self.subTest(event=e["id"]):
                    target = nearest_move(original, i)
                    doc = dict(original, events=target)
                    files = save(self.engine, doc, project(doc))
                    self.assertTrue(files)
                    self.engine.accept(files)
                    actual = self.engine.map(doc["id"])
                    self.assertNotEqual(actual["rev"], doc["rev"])
                    self.assertEqual(actual["events"], target)
                    self.assertEqual(actual["blocks"], original["blocks"])
                    restored = save(self.engine, dict(original, rev=actual["rev"]))
                    self.assertEqual(set(files), set(restored))
                    for path, payload in restored.items():
                        self.assertEqual(payload, path.read_bytes())
                    moved[e["type"]] += 1
                self.engine.overlay.clear()
        self.assertEqual(moved, dict(WARP=11, CREATURE=8, LOCAL=71, PROP=4, ITEM=5))

    def test_dynamic_room_geometry_and_locked_blocks(self):
        for key, b, brush in [("ROOM_RADIO_B1", 11, 7), ("ROOM_RADIO_B2", 15, 1)]:
            old = self.engine.map(key)
            doc = copy.deepcopy(old)
            self.assertIn(b, doc["paintable"])
            doc["blocks"][b] = brush
            self.assertTrue(self.engine.warnings(key, doc["blocks"]))
            changes = save(self.engine, doc)
            self.assertEqual(set(changes), {ROOT/"src"/"indoors.c"})
            self.engine.accept(changes)
            new = self.engine.map(key)
            self.assertEqual(new["blocks"], doc["blocks"])
            self.assertEqual(new["events"], old["events"])
            self.assertEqual(sum(x != y for x, y in zip(new["cells"], old["cells"])), 1)
            with self.assertRaisesRegex(ValueError, "changed on disk"):
                save(self.engine, doc)
            undo = save(self.engine, dict(old, rev=new["rev"]))
            self.assertEqual(next(iter(undo.values())), (ROOT/"src"/"indoors.c").read_bytes())
            self.engine.overlay.clear()

        for b, brush in [(10, 14), (0, 0), (11, 16)]:
            doc = self.engine.map("ROOM_RADIO_B1")
            doc["blocks"][b] = brush
            with self.assertRaises(ValueError):
                save(self.engine, doc)

    def test_warp_moves_the_pad_and_preserves_link_identity(self):
        key = "ROOM_RADIO_B1"
        doc = self.engine.map(key)
        uid = f"warp:{key}:2"
        move(doc, uid, 24, 2)
        changes = save(self.engine, doc)
        edited = changes[ROOT/"src"/"indoors.c"]
        self.assertIn(b"{24, 2, ROOM_RADIO_B1, 3, 0x040c}", edited)
        grid = edited.split(b"uint8_t RaticateRadioB1F[] = {", 1)[1].split(b"};", 1)[0]
        tokens = [v.strip() for v in grid.split(b",")]
        self.assertEqual(tokens[40*2+24], b"IN_WARP_PANEL")
        self.assertEqual(tokens[40*3+24], b"IN_FLOOR")
        for xy in [(32, 2), (8, 35), (0, 3), (32, 31)]:
            move(doc, uid, *xy)
            with self.assertRaises(ValueError):
                save(self.engine, doc)

    def test_model_and_occupant_stay_in_sync(self):
        room = "ROOM_MIKAN_GYM"
        doc = self.engine.map(room)
        self.assertEqual(doc["cells"][9*20+1], "~")
        move(doc, f"resident:{room}:13", 8, 5)
        with self.assertRaises(ValueError):
            save(self.engine, doc)
        move(doc, f"resident:{room}:13", 2, 9)
        changes = save(self.engine, doc)
        self.assertEqual({p.name for p in changes}, {"island_rooms.inc", "residents.inc"})
        for p, data in changes.items():
            self.assertEqual(data, p.read_bytes().replace(b"{ROOM_MIKAN_GYM,1,9,", b"{ROOM_MIKAN_GYM,2,9,"))
        self.engine.accept(changes)
        del self.engine.overlay["residents.inc"]
        with self.assertRaisesRegex(ValueError, "matching interaction"):
            self.engine.map(room)

    def test_shared_footprint_does_not_change_siblings_or_formatting(self):
        name = "residents.inc"
        first = (ROOT/"src"/name).read_bytes().decode().replace("\r\n", "\n").replace("\n", "\r\n")
        needle = "{ROOM_TANGELO_NORTH_HOUSE,2,3,1,ACT_TRAVELER"
        with_note = "{ROOM_TANGELO_NORTH_HOUSE, /* décor */ 2, 3,1,ACT_TRAVELER"
        raw = first.replace(needle, with_note).encode()
        self.engine.overlay[name] = raw
        before = self.engine.map("ROOM_MANDARIN_HOUSE")
        doc = self.engine.map("ROOM_TANGELO_NORTH_HOUSE")
        move(doc, "resident:ROOM_TANGELO_NORTH_HOUSE:1", 2, 2)
        files = save(self.engine, doc)
        self.assertEqual(files, {ROOT/"src"/name: raw.replace(with_note.encode(), with_note.replace("2, 3,", "2, 2,").encode())})
        self.engine.accept(files)
        self.assertEqual(self.engine.map("ROOM_MANDARIN_HOUSE"), before)
        doc = self.engine.map("ROOM_TANGELO_NORTH_HOUSE")
        doc["blocks"][0] = next(p["id"] for p in doc["palette"] if p["id"] != doc["blocks"][0])
        with self.assertRaisesRegex(ValueError, "share"):
            save(self.engine, doc)

    def test_paired_moves_keep_their_script_and_render_slots(self):
        room = "ROOM_RANCH_BARN"
        doc = self.engine.map(room)
        move(doc, f"resident:{room}:1", 9, 2)
        with self.assertRaisesRegex(ValueError, "overlaps"):
            save(self.engine, doc)
        move(doc, f"resident:{room}:2", 3, 1)
        changes = save(self.engine, doc)
        self.engine.accept(changes)
        self.assertEqual(self.engine.map(room)["events"], doc["events"])
        self.assertIn(b"{ROOM_RANCH_BARN,9,2,0,BD_MILTANK,", self.engine.overlay["island_rooms.inc"])
        self.assertIn(b"{ROOM_RANCH_BARN,3,1,1,BD_MILTANK,", self.engine.overlay["island_rooms.inc"])
        self.assertIn(b"{ROOM_RANCH_BARN,9,2,1,ACT_ORANGE,", self.engine.overlay["residents.inc"])
        self.assertIn(b"{ROOM_RANCH_BARN,3,1,2,ACT_ORANGE,", self.engine.overlay["residents.inc"])

    def test_story_and_preview_metadata(self):
        radio = self.engine.map("ROOM_RADIO_B1")
        guards = [e for e in radio["events"] if e.get("trainer")]
        self.assertEqual([g["sight"] for g in guards], [4, 4, 4, 4, 2, 2, 4, 4])
        self.assertEqual([g["index"] for g in guards if g["spin"]], [3, 8])
        self.assertFalse(guards[5]["movable"])
        basement = next(e for e in radio["events"] if e.get("room") == "ROOM_RADIO_B2")
        self.assertFalse(basement["movable"])
        home = self.engine.map("ROOM_HOME_1F")
        self.assertEqual(len(home["seats"]), 4)
        self.assertIn(dict(x=7, y=4, facing="left"), home["seats"])
        self.assertFalse(next(e for e in home["events"] if e["name"] == "Mom")["movable"])
        self.assertEqual(sum(len(self.engine.map(r["id"])["seats"]) for r in self.engine.catalog()), 213)

    def test_reject_bad_edits(self):
        for key in ("../invalid", "HANGAR", [], None):
            with self.assertRaises(ValueError):
                self.engine.map(key)
        base = self.engine.map("ROOM_HOME_1F")
        for edit in (
                lambda d: d["events"].pop(),
                lambda d: d["events"].reverse(),
                lambda d: d["heights"].__setitem__(0, 1),
                lambda d: d["blocks"].__setitem__(1, False),
                lambda d: d["events"][0].update(toWarp=255),
                lambda d: d["events"][0].update(x=1),
                lambda d: move(d, "delivery:0", 4, 1),
                lambda d: move(d, "delivery:1", 10, 4),
                lambda d: move(d, "delivery:3", 8, 2),
                lambda d: move(d, "delivery:0", -1, 1),
                lambda d: move(d, "delivery:0", True, 1)):
            doc = copy.deepcopy(base)
            edit(doc)
            with self.assertRaises(ValueError):
                save(self.engine, doc)


if __name__ == "__main__":
    unittest.main()
