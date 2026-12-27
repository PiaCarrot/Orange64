"""Offline checks for the source importers. No GBC checkout or disk fixtures needed."""
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import patch

with patch.object(sys, "path", [str(Path(__file__).resolve().parents[1]), *sys.path]):
    import archipelago as shore
    import residents


class CastLimits(unittest.TestCase):
    def test_period_slots(self):
        slots = {}
        day = residents.period_mask("ROOM_A", 1, "MORN | DAY | DAY")
        self.assertEqual(day, 3)
        for i in range(1, 14):
            residents.resident(slots, "ROOM_A", i, 1, 2, "LASS", "DOWN", day)
        residents.resident(slots, "ROOM_A", 14, 2, 3, "LASS", "DOWN", 12)
        residents.resident(slots, "ROOM_B", 1, 1, 1, "LASS", "DOWN", 15)
        residents.resident(slots, "ROOM_A", 31, 1, 2, "SLOWPOKE", "DOWN", 15)
        with self.assertRaisesRegex(ValueError, "ROOM_A object 15.*14 actors during DAY"):
            residents.resident(slots, "ROOM_A", 15, 1, 1, "LASS", "DOWN", 2)

    def test_source_indices(self):
        with self.assertRaisesRegex(ValueError, "ROOM_A prop 32"):
            residents.resident({}, "ROOM_A", 32, 1, 2, "SLOWPOKE", "LEFT", 15)
        with self.assertRaisesRegex(ValueError, "ROOM_A object 256"):
            residents.check_object("ROOM_A", 256, 3, 4)
        with self.assertRaisesRegex(ValueError, "ROOM_A object 2.*DAWN"):
            residents.period_mask("ROOM_A", 2, "DAWN")
        # The Route 52 Center's third sprite is a creature in this room.
        self.assertIn("ACT_ORANGE", residents.resident(
            {}, "ROOM_ROUTE_52_CENTER", 3, 8, 5, "LASS", "UP", 15))


class ShoreLimits(unittest.TestCase):
    def setUp(self):
        self.world = ("enum { VALENCIA, ROUTE, NORTH, HANGAR, EAST, WEST, AREAS };"
                      "enum { DIST_VALENCIA, DIST_NEW, DISTRICTS };")
        regions = [*shore.BASE, shore.Region("EAST", 1, "East", 16, 8),
                   shore.Region("WEST", 1, "West", 8, 8)]
        self.maps = [SimpleNamespace(r=r, w=2, h=2, id=i, warps=[])
                     for i, r in enumerate(regions, 1)]
        self.west = self.maps[-1]

    def check(self):
        shore.validate_layouts(self.maps, self.world, (0, 4))

    def test_map_edges(self):
        self.check()  # East and West share the boundary at x=16.
        self.west.r = self.west.r._replace(left=12)
        with self.assertRaisesRegex(ValueError, "District 1.*EAST.*WEST.*overlap"):
            self.check()
        self.west.r = self.west.r._replace(left=224)
        with self.assertRaisesRegex(ValueError, "WEST rectangle"):
            self.check()

    def test_identifiers(self):
        self.west.r = self.west.r._replace(bank=2)
        with self.assertRaisesRegex(ValueError, "WEST.*invalid district 2"):
            self.check()
        self.west.r = self.west.r._replace(bank=1)
        self.west.id = self.maps[-2].id
        with self.assertRaisesRegex(ValueError, "WEST and EAST share source map ID"):
            self.check()

    def test_exit_and_event_caps(self):
        self.west.warps = [(3, 3, 0x0701, 255)]
        self.check()
        self.west.warps = [(4, 3, 0x0701, 255)]
        with self.assertRaisesRegex(ValueError, "WEST warp 1"):
            self.check()
        shore.validate_bank(1, 16, 64)
        for buildings, events in ((17, 64), (16, 65)):
            with self.assertRaisesRegex(ValueError, "District 1.*limit"):
                shore.validate_bank(1, buildings, events)


if __name__ == "__main__":
    unittest.main()
