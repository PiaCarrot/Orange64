"""Exercise the actual checked-in maps without touching any project files.

Run with python3 -B tools/map_editor/test_terrain.py
"""
import copy
import json
from pathlib import Path
import struct
import unittest

if __package__:
    from .bake import _regions
    from .terrain import Terrain
else:
    from bake import _regions
    from terrain import Terrain


ROOT = Path(__file__).resolve().parents[2]


class MemoryMaps(Terrain):
    """Read the game normally and layer pending source bytes over it in RAM."""

    def __init__(self):
        super().__init__(ROOT)
        self.overlay = {}

    def _sources(self, *names):
        result = super()._sources(*names)
        for name in names:
            if name in self.overlay:
                result[name] = self.overlay[name].decode("utf8")
        return result

    def accept(self, outputs):
        for path, data in outputs.items():
            if not path.is_absolute() or path.parent != ROOT/"src" or not isinstance(data, bytes):
                raise AssertionError(path)
            self.overlay[path.name] = data


def save(engine, doc):
    return engine.render(doc["id"], doc["rev"], doc["blocks"], doc["events"])


def paint(doc, i):
    previous = doc["blocks"][i]
    doc["blocks"][i] = next(p["id"] for p in doc["palette"] if p["id"] != previous)


class TerrainTest(unittest.TestCase):
    def setUp(self):
        self.engine = MemoryMaps()

    def test_catalog_cells_heights_and_links(self):
        data = {m["id"]: self.engine.map(m["id"]) for m in self.engine.catalog()}
        self.assertEqual(len(data), 50)
        self.assertNotIn("HANGAR", data)
        self.assertEqual({m["district"] for m in data.values()}, set(range(len(_regions(ROOT)))))
        self.assertEqual(sum(m["w"] * m["h"] for m in data.values()), 15330)
        self.assertEqual(sum(e.get("trainer", False) for m in data.values() for e in m["events"]), 62)
        self.assertEqual(sum(len(m["connections"]) for m in data.values()), 60)
        opposite = dict(L="R", R="L", U="D", D="U")
        home = (ROOT/"art/ground.ci8").read_bytes()
        for key, doc in data.items():
            with self.subTest(key=key):
                self.assertEqual(save(self.engine, json.loads(json.dumps(doc))), {})
                w, h = doc["w"], doc["h"]
                self.assertEqual(len(doc["blocks"]), w*h)
                self.assertEqual(len(doc["cells"]), 4*w*h)
                self.assertEqual(len(doc["heights"]), (2*w+1)*(2*h+1))
                palette = {p["id"]: p["quads"] for p in doc["palette"]}
                for i, block in enumerate(doc["blocks"]):
                    start = 2*(i % w) + 4*w*(i//w)
                    cells = doc["cells"]
                    self.assertEqual(palette[block], "".join(cells[start:start+2] + cells[start+2*w:start+2*w+2]))
                if doc["district"] == 0:
                    # The home map keeps an independent flat authoring copy.
                    for i, height in enumerate(doc["heights"]):
                        x = doc["x"]//2 + i % (2*w+1)
                        y = doc["z"]//2 + i//(2*w+1)
                        self.assertEqual(height * 128, struct.unpack_from(">h", home, 2080+4*(117*y+x))[0])
                for link in doc["connections"]:
                    reverse = [r for r in data[link["to"]]["connections"] if r["to"] == key]
                    self.assertEqual(len(reverse), 1)
                    self.assertEqual(reverse[0]["side"], opposite[link["side"]])
                    self.assertEqual(reverse[0]["offset"], -link["offset"])
                    self.assertEqual(reverse[0]["length"], link["length"])
                for event in doc["events"]:
                    if "to" in event:
                        self.assertIn(event["to"], data)
        self.assertEqual(data["CRYSTAL_1F"]["cuts"][0], dict(x=25, y=4, heights=[3, 3, 3, 3]))
        self.assertEqual(data["VALENCIA"]["legend"]["T"], "Headbutt tree")
        self.assertEqual(data["PINKAN"]["legend"]["T"], "Horizontal rail")
        boutique = next(e for e in data["KINNOW"]["events"] if e["name"] == "Citrus Boutique")
        self.assertEqual((boutique["x"], boutique["y"], boutique["movable"]), (34, 12, False))

    def test_round_trip_blocks_and_existing_events_on_every_map(self):
        for info in self.engine.catalog():
            with self.subTest(key=info["id"]):
                original = self.engine.map(info["id"])
                changed = copy.deepcopy(original)
                for i in (0, len(original["blocks"])//2, -1):
                    paint(changed, i)
                for event in changed["events"]:
                    if event["movable"]:
                        event["x"] = (event["x"] + 1) % (2*info["w"])
                        event["y"] = (event["y"] + 2) % (2*info["h"])
                files = save(self.engine, changed)
                self.assertTrue(files)
                self.engine.accept(files)
                actual = self.engine.map(info["id"])
                self.assertNotEqual(actual["rev"], original["rev"])
                self.assertEqual(actual["blocks"], changed["blocks"])
                self.assertEqual(actual["events"], changed["events"])
                original["rev"] = actual["rev"]
                restored = save(self.engine, original)
                self.assertEqual(set(files), set(restored))
                for path, contents in restored.items():
                    self.assertEqual(contents, path.read_bytes())
                self.engine.overlay.clear()

    def test_exact_crlf_trainer_replacement(self):
        for name in ("shore_data.inc", "encounter_tables.inc"):
            data = (ROOT/"src"/name).read_bytes().replace(b"\r\n", b"\n")
            self.engine.overlay[name] = data.replace(b"\n", b"\r\n")
        doc = self.engine.map("ROUTE50")
        event = next(e for e in doc["events"] if e.get("trainer"))
        self.assertEqual((event["x"], event["y"]), (0, 29))
        event.update(x=13, y=6)
        files = save(self.engine, doc)
        self.assertEqual(len(files), 2)
        self.assertEqual(files[ROOT/"src/shore_data.inc"], self.engine.overlay["shore_data.inc"].replace(
            b'{69,67,LOCAL,"Youngster"', b'{95,21,LOCAL,"Youngster"', 1))
        self.assertEqual(files[ROOT/"src/encounter_tables.inc"], self.engine.overlay["encounter_tables.inc"].replace(
            b"{0, 29, 2, 3, 0, TRAINER_STORY_FIRST+41,", b"{13, 6, 2, 3, 0, TRAINER_STORY_FIRST+41,", 1))

    def test_reject_stale_save_but_keep_neighbour_changes(self):
        a = self.engine.map("TANGELO")
        b = self.engine.map("ROUTE50")
        paint(a, 0)
        paint(b, 0)
        self.engine.accept(save(self.engine, a))
        with self.assertRaisesRegex(ValueError, "changed"):
            save(self.engine, a)
        self.engine.accept(save(self.engine, b))
        self.assertEqual(self.engine.map("TANGELO")["blocks"], a["blocks"])
        self.assertEqual(self.engine.map("ROUTE50")["blocks"], b["blocks"])

    def test_bad_inputs_and_warning_only_boundary(self):
        with self.assertRaises(ValueError):
            self.engine.map("../world.c")
        doc = self.engine.map("KINNOW")
        for bad in (-1, 255, 256, True, 64.0, "0x40", None, 1):
            broken = copy.deepcopy(doc)
            broken["blocks"][0] = bad
            with self.assertRaises(ValueError):
                save(self.engine, broken)
        for field, bad in (("id", "other"), ("type", "ITEM"), ("x", -1), ("x", 40),
                           ("y", 36), ("x", True), ("name", "Edited")):
            broken = copy.deepcopy(doc)
            broken["events"][0][field] = bad
            with self.assertRaises(ValueError):
                save(self.engine, broken)
        for which in ("events", "blocks"):
            broken = copy.deepcopy(doc)
            broken[which].pop()
            with self.assertRaises(ValueError):
                save(self.engine, broken)
        broken = copy.deepcopy(doc)
        broken["events"].reverse()
        with self.assertRaises(ValueError):
            save(self.engine, broken)
        broken = copy.deepcopy(doc)
        next(e for e in broken["events"] if e["type"] == "DOOR")["x"] = 0
        with self.assertRaises(ValueError):
            save(self.engine, broken)
        paint(doc, 0)
        self.assertTrue(self.engine.warnings("KINNOW", doc["blocks"], doc["events"]))
        self.assertTrue(save(self.engine, doc))


if __name__ == "__main__":
    unittest.main()
