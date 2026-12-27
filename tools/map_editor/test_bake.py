"""Offline, standard-library checks for the editor's private baking workflow.

    python3 -B tools/map_editor/test_bake.py

These tests use temporary copies and do not build the game or require NumPy.
"""
from contextlib import ExitStack, redirect_stderr, redirect_stdout
from io import BytesIO, StringIO
import json
from pathlib import Path
import struct
import sys
import unittest
from unittest.mock import MagicMock, patch

if __package__:
    from . import bake
    from .shore_archive import directory, read_directory, FAR_PACKED
    from .terrain import Terrain, apply_heights
else:
    import bake
    from shore_archive import directory, read_directory, FAR_PACKED
    from terrain import Terrain, apply_heights


class ArchiveTest(unittest.TestCase):
    """Tiny one-sector banks exercise the real codecs without copying game data."""

    def setUp(self):
        folder = bake.scratch("archive-test-")
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        if __package__ and "." in __package__:
            from .. import menu_pages, pack_shores, sea_chart, terrain_pages
            from ..world import field_regions
        else:
            with patch.object(sys, "path", [str(bake.ROOT/"tools"), *sys.path]):
                from world import field_regions
                import menu_pages, pack_shores, sea_chart, terrain_pages
        self.pack = pack_shores
        self.regions = field_regions
        self.menu = menu_pages
        self.chart = sea_chart
        self.dest = self.root/"shores.bin"
        self.maps = self.root/"chart.bin"
        stack = ExitStack()
        self.addCleanup(stack.close)
        stack.enter_context(patch.object(self.pack, "ROOT", self.root))
        stack.enter_context(patch.object(self.pack, "DISTRICTS", 4))
        stack.enter_context(patch.object(field_regions, "REGIONS", (0, 4, 7, 8)))
        stack.enter_context(patch.object(bake, "SHORES", self.dest))
        stack.enter_context(patch.object(bake, "CHART", self.maps))
        stack.enter_context(redirect_stdout(StringIO()))
        size = terrain_pages.START + 4*terrain_pages.WIDTH*terrain_pages.HEIGHT
        raw = bytearray((size+15) & ~15)
        struct.pack_into(">H", raw, 512, 1)
        (self.root/"art").mkdir()
        (self.root/"art/ground.ci8").write_bytes(raw)
        meta = terrain_pages.ground_pages(raw)
        for i in (1, 2, 3):
            (self.root/f"bank{i}.meta").write_bytes(meta)
            (self.root/f"bank{i}.raw").write_bytes(bytes(self.pack.SIZE))
            (self.root/f"bank{i}.far").write_bytes(bytes([i])*1024)
        with patch.object(self.pack, "DISTRICTS", 2):
            self.pack.archive(survey=self.root, dest=self.dest)
        self.original = self.dest.read_bytes()

    def grow(self, banks=(2, 3), previous=2):
        self.pack.archive(banks, survey=self.root, dest=self.dest, append_from=previous)
        return self.dest.read_bytes()

    def test_append_preserves_last_old_bank_and_charges_new_entries(self):
        new = self.grow()
        sizes = bake._unchanged_banks(self.original, new, [2, 3], count=4, append_from=2)
        self.assertEqual(set(sizes), {2, 3})
        self.assertEqual(sum(old for old, _ in sizes.values()), 0)
        self.assertEqual(sum(after for _, after in sizes.values()), len(new)-len(self.original))
        for i in (1, 2, 3):
            self.assertEqual(self.pack.distant_pages(new, i), bytes([i])*1024)
        for i in (0, 4):
            with self.assertRaises(ValueError):
                self.pack.distant_pages(new, i)
        changed = bytearray(new)
        changed[struct.unpack_from(">I", new, 32)[0]] ^= 1
        with self.assertRaisesRegex(ValueError, "unrelated district"):
            bake._unchanged_banks(self.original, changed, [2, 3], count=4, append_from=2)
        # Even selected entries past the end of the old directory must be inspected.
        struct.pack_into(">I", changed, 64, len(changed))
        with self.assertRaisesRegex(ValueError, "directory for district 3"):
            bake._unchanged_banks(self.original, changed, [1, 2, 3], count=4, append_from=2)

    def test_legacy_boundary_and_128_district_round_trip(self):
        # Reuse a single-sector survey for every district. Exercise the real
        # page decoders and the directory rebasing without a full game bake.
        survey = MagicMock()
        survey.__truediv__.return_value = self.root/"bank1"
        near = self.pack.pack_sectors(bytes(self.pack.SIZE), (self.root/"bank1.meta").read_bytes(),
                                      self.pack.SHORE)
        previous, old = 2, self.original
        for count in (32, 33, 128):
            added = range(previous, count)
            with patch.object(self.pack, "DISTRICTS", count), \
                    patch.object(self.pack, "pack_sectors", return_value=near):
                self.pack.archive(added, survey=survey, dest=self.dest, append_from=previous)
                new = self.dest.read_bytes()
                sizes = bake._unchanged_banks(old, new, added, count=count, append_from=previous)
                self.assertEqual(sum(n for _, n in sizes.values()), len(new)-len(old))
                entries, flags = directory(new)
                self.assertEqual(read_directory(BytesIO(new)), (entries, flags))
                self.assertEqual(flags, (1 << count)-2)
                if count == 32:
                    self.assertEqual(new[:16], struct.pack(">4sIII", b"IWS1", count, 0xfffffffe, 0))
                else:
                    self.assertEqual(new[:16], struct.pack(">4sI8x", b"IWS2", count))
                for i in (1, 31, count-1):
                    serialized = struct.unpack_from(">I", new, 16*(1+i)+12)[0]
                    self.assertEqual(serialized, entries[i][3] | (FAR_PACKED if count > 32 else 0))
                    self.assertEqual(self.pack.distant_pages(new, i), bytes([1])*1024)
                self.pack.archive([], dest=self.dest)
                self.assertEqual(self.dest.read_bytes(), new)
            previous, old = count, new
        # Leave one distant page literal among its packed neighbours.
        with patch.object(self.pack, "DISTRICTS", 128), \
                patch.object(self.pack, "pack_far", side_effect=lambda raw, _: (b"", raw)):
            self.pack.archive([3], survey=self.root, dest=self.dest)
        mixed = self.dest.read_bytes()
        self.assertEqual(directory(mixed)[1], flags ^ (1 << 3))
        self.assertEqual(self.pack.distant_pages(mixed, 3), bytes([3])*1024)
        bake._unchanged_banks(old, mixed, [3], count=128)

    def test_reject_incompatible_headers_and_offsets(self):
        for magic, count, mask, reserved in [(b"IWS1", 0, 0, 0), (b"IWS1", 33, 0, 0),
                                             (b"IWS2", 32, 0, 0), (b"IWS2", 129, 0, 0),
                                             (b"IWS2", 33, 2, 0), (b"IWS1", 2, 1, 0),
                                             (b"IWS1", 2, 4, 0), (b"IWS1", 2, 0, 1)]:
            header = struct.pack(">4sIII", magic, count, mask, reserved)
            with self.subTest(header=header), self.assertRaisesRegex(ValueError, "header|count"):
                directory(header + self.original[16:])
        for offset in (28, 44):  # No far tag in an IWS1 entry or on district zero.
            bad = bytearray(self.original)
            bad[offset] |= 128
            with self.assertRaises(ValueError):
                directory(bad)

    def test_128_scenery_packets_and_reserved_area_ids(self):
        with patch.object(sys, "path", [str(bake.ROOT/"tools"), *sys.path]):
            from field_packets import scenery
        data = bytearray(16*((8+4*128+15)//16))
        struct.pack_into(">4sI", data, 0, b"IWO3", 128)
        for i in range(128):
            struct.pack_into(">I", data, 8+i*4, len(data))
            data += struct.pack(">I", i) + bytes(5072-4)
        data += b"IWJ1" + bytes(12)
        self.assertEqual(scenery(scenery(data), expand=True), data)
        (self.root/"tools/world").mkdir(parents=True)
        source = self.root/"tools/world/field_regions.py"
        valid = (*range(127), 250)
        source.write_text(f"REGIONS = {valid}", encoding="utf8")
        self.assertEqual(bake._regions(self.root), valid)
        for bad in ((*range(127), 251), tuple(range(129))):
            source.write_text(f"REGIONS = {bad}", encoding="utf8")
            with self.assertRaises(ValueError):
                bake._regions(self.root)

    def test_reject_unexpected_counts_and_incomplete_selection(self):
        with self.assertRaises(ValueError):
            self.pack.archive(survey=self.root, dest=self.dest)  # No implicit resize on full bake.
        for banks, previous in [([2, 3], None), ([2, 3], 1), ([2], 2), ([3], 2),
                                ([2, 3, 3], 2), ([2, 3, 4], 2), ([-1, 2, 3], 2)]:
            with self.subTest(banks=banks, previous=previous), self.assertRaises(ValueError):
                self.grow(banks, previous)
            self.assertEqual(self.dest.read_bytes(), self.original)
        with self.assertRaises(ValueError):
            self.pack.verify(self.original)
        new = self.grow()
        with self.assertRaises(ValueError):
            bake._unchanged_banks(self.original, new, [2, 3], count=4)
        with self.assertRaises(ValueError):
            bake._unchanged_banks(new, self.original, [2, 3], count=4)
        with self.assertRaises(ValueError):
            bake._unchanged_banks(self.original, new, [2], count=4, append_from=2)

    def test_selection_needs_matching_catalog_and_explicit_growth(self):
        (self.root/"src").mkdir()
        (self.root/"tools/world").mkdir(parents=True)
        world = "enum { VALENCIA, ROUTE, NORTH, HANGAR, TANGELO, FIVE, SIX, SEVEN, EIGHT, AREAS };"
        (self.root/"src/world.h").write_text(world, encoding="utf8")
        regions = self.root/"tools/world/field_regions.py"
        regions.write_text("REGIONS = (0, 4, 7, 8)", encoding="utf8")
        catalog = [dict(id=name, district=i)
                   for i, name in enumerate(("VALENCIA", "TANGELO", "SEVEN", "EIGHT"))]
        self.maps.write_bytes(struct.pack(">4sH", b"IWP2", 2))
        with patch.object(Terrain, "catalog", return_value=catalog), patch.object(Terrain, "map") as read:
            with self.assertRaises(ValueError):
                bake._selected(self.root, ["SEVEN", "EIGHT"])
            self.assertEqual(bake._selected(self.root, ["TANGELO", "SEVEN", "EIGHT"], append_from=2),
                             [1, 2, 3])
            read.assert_called_once_with("TANGELO")
            regions.write_text("REGIONS = (0, 4, 6, 8)", encoding="utf8")
            with self.assertRaisesRegex(ValueError, "catalog"):
                bake._selected(self.root, ["SEVEN", "EIGHT"], append_from=2)

    def test_reject_partial_bank_and_corrupt_original_before_writing(self):
        for suffix in ("meta", "raw", "far"):
            path = self.root/f"bank3.{suffix}"
            complete = path.read_bytes()
            path.write_bytes(complete[:-16])
            with self.subTest(suffix=suffix), self.assertRaises(ValueError):
                self.grow()
            self.assertEqual(self.dest.read_bytes(), self.original)
            path.write_bytes(complete)
        bad = bytearray(self.original)
        near = struct.unpack_from(">I", bad, 32+8)[0]
        bad[near+8] ^= 1  # IWG2 CRC in the bank being retained.
        self.dest.write_bytes(bad)
        with self.assertRaises(AssertionError):
            self.grow()
        self.assertEqual(self.dest.read_bytes(), bad)

    def test_chart_growth_validates_old_sheets_and_new_coverage(self):
        size = self.chart.SIZE
        pages = [struct.pack(">4s6H", b"IWC1", i, 1, 1, 1, 160, 144) + bytes(size-16)
                 for i in range(4)]
        old = self.menu.encode(b"".join(pages[:2]), size)
        self.maps.write_bytes(old)
        with self.assertRaises(ValueError):
            bake._charts([3], 2)
        with patch.object(self.chart, "sheet", return_value=pages[2][:-1]), self.assertRaises(ValueError):
            bake._charts([2, 3], 2)
        self.assertEqual(self.maps.read_bytes(), old)
        with patch.object(self.chart, "sheet", side_effect=lambda _, i: pages[i]):
            bake._charts([3, 2], 2)
        self.assertEqual(self.menu.decode(self.maps.read_bytes(), 4, size), b"".join(pages))
        with self.assertRaises(ValueError):
            bake._charts([2, 3], 2)  # Shore archive still describes two districts.
        self.maps.write_bytes(old)
        pages.extend(struct.pack(">4s6H", b"IWC1", i, 1, 1, 1, 160, 144) + bytes(size-16)
                     for i in range(4, 128))
        with patch.object(self.regions, "REGIONS", (*range(127), 250)), \
                patch.object(self.chart, "sheet", side_effect=lambda _, i: pages[i]) as make_sheet:
            bake._charts(range(2, 128), 2)
            self.assertEqual(make_sheet.call_args.args, (Path("build/survey/d250.dat"), 127))
        self.assertEqual(self.menu.decode(self.maps.read_bytes(), 128, size), b"".join(pages))


class BakeTest(unittest.TestCase):
    def setUp(self):
        folder = bake.scratch("bake-test-")
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()
        self.snapshot = bake._stage(bake.ROOT, self.root)
        self.engine = Terrain(self.root)

    def test_plan_without_running_builds(self):
        self.assertEqual(bake._selected(self.root, ["OVALE", "ROUTE57", "VALENCIA"]), [0, 12])
        self.assertEqual(bake._selected(self.root, [], True), list(range(len(bake._regions(self.root)))))
        for ids, all_maps in [([], False), (["OVALE"], True), (["../src"], False)]:
            with self.assertRaises(ValueError):
                bake._selected(self.root, ids, all_maps)
        with patch.object(bake, "_bake") as build, patch.object(bake, "_python", return_value="python"), \
                patch.object(bake.shutil, "which", return_value="cc"), redirect_stdout(StringIO()) as output:
            bake.main(["--root", str(self.root), "OVALE", "--dry-run"])
            build.assert_not_called()
        self.assertIn("Districts: 12", output.getvalue())
        self.assertNotIn("field.bin", output.getvalue())
        bake._check_snapshot(self.root, self.snapshot)

    def test_cartridge_cost_matches_terrain_and_chart_bytes(self):
        # The host art and surveys are larger than the game data.
        # Only the home district stores its images outside shores.bin.
        data = (self.root/bake.SHORES).read_bytes()
        sizes = bake._unchanged_banks(data, data, range(len(bake._regions(self.root))))
        self.assertEqual(sum(n for _, n in sizes.values()) + 16, len(data))
        home = sizes[0][1]
        for name in ("filesystem/field.bin", "filesystem/horizon.ci8"):
            home += (self.root/name).stat().st_size
        with (self.root/"filesystem/field.bin").open("ab") as f:
            f.write(bytes(80))
        with (self.root/bake.CHART).open("ab") as f:
            f.write(bytes(16))
        with redirect_stdout(StringIO()) as report:
            bake._report_cost(bake.ROOT, self.root, {0: sizes[0], 12: sizes[12]})
        self.assertIn(f"District 0 terrain {home+80:,} bytes (+80)", report.getvalue())
        self.assertIn(f"District 12 terrain {sizes[12][1]:,} bytes (+0)", report.getvalue())
        self.assertIn("change +96 bytes (Sea Map +16)", report.getvalue())
        with redirect_stdout(StringIO()) as report:
            bake._report_cost(self.root, bake.ROOT, {12: sizes[12]})
        self.assertIn("change -16 bytes", report.getvalue())

    def test_sparse_absolute_patch_and_reload(self):
        doc = self.engine.map("OVALE")
        n = 5*(doc["w"]*2+1)+8
        args = ("OVALE", doc["rev"], doc["blocks"], doc["events"])
        self.assertEqual(self.engine.render(*args, doc["heights"]), {})
        changed = doc["heights"].copy()
        changed[n] = 4.001
        files = self.engine.render(*args, changed)
        self.assertTrue(self.engine.warnings("OVALE", doc["blocks"], doc["events"], changed))
        dest = self.root / bake.PATCHES / "OVALE.json"
        self.assertEqual(set(files), {dest})
        self.assertEqual(json.loads(files[dest])["vertices"], [[8, 5, 512]])
        self.assertFalse(dest.exists())
        bake._write(dest, files[dest])
        reloaded = self.engine.map("OVALE")
        self.assertEqual(reloaded["heights"][n], 4.0)
        self.assertEqual(reloaded["bakedHeights"], doc["bakedHeights"])
        self.assertEqual(self.engine.render("OVALE", reloaded["rev"], doc["blocks"], None,
                                            reloaded["heights"]), {})
        with self.assertRaisesRegex(ValueError, "changed"):
            self.engine.render(*args, changed)
        mesh = {}
        for _ in range(2):
            apply_heights(self.root, 12, mesh, None, {})
        vertex = (doc["z"]//2+5, doc["x"]//2+8)
        self.assertEqual(mesh, {vertex: 4.0})
        with self.assertRaisesRegex(ValueError, "Fixed"):
            apply_heights(self.root, 12, mesh, None, {(vertex[1]*2, vertex[0]*2): {}})
        with self.assertRaisesRegex(ValueError, "changed"):
            bake._check_snapshot(self.root, self.snapshot)

    def test_fly_upper_height_rounding(self):
        with patch.object(sys, "path", [str(bake.ROOT/"tools"), *sys.path]):
            from air_routes import _field_height

        # Kinnow vertex (17, 33) lands on the Fly grid. The first height
        # that formerly rounded to byte 256 is a valid Q7 editor value.
        doc = self.engine.map("KINNOW")
        heights = doc["heights"].copy()
        heights[33*(doc["w"]*2+1)+17] = 2040/128
        files = self.engine.render("KINNOW", doc["rev"], doc["blocks"], None, heights)
        for path, data in files.items():
            bake._write(path, data)
        mesh = {}
        apply_heights(self.root, 11, mesh, None, {})
        sample = mesh[98//2, 146//2]
        self.assertEqual(sample, 15.9375)
        self.assertEqual(_field_height(sample, 11, 146, 98), 254)
        for q in range(2040, 2048):
            self.assertEqual(_field_height(q/128, 11, 146, 98), 254)
        with self.assertRaisesRegex(ValueError, r"district 11 \(146, 98\)"):
            _field_height(16, 11, 146, 98)

    def test_guard_sensitive_or_invalid_heights(self):
        doc = self.engine.map("CRYSTAL_1F")
        cut = doc["cuts"][0]
        n = cut["y"]*(doc["w"]*2+1)+cut["x"]
        self.assertIn(n, doc["heightLocked"])
        args = ("CRYSTAL_1F", doc["rev"], doc["blocks"], None)
        for i, value in [(0, 12), (n, 72), (50, 256), (50, -257), (50, True),
                         (50, float("nan")), (50, float("inf")), (50, "1.0")]:
            heights = doc["heights"].copy()
            heights[i] = value
            with self.assertRaises(ValueError):
                self.engine.render(*args, heights)
        with self.assertRaises(ValueError):
            self.engine.render(*args, doc["heights"][:-1])

    def test_archive_scope(self):
        data = (self.root/bake.SHORES).read_bytes()
        edit = bytearray(data)
        start = struct.unpack_from(">I", data, 16+16*12)[0]
        edit[start] ^= 1
        bake._unchanged_banks(data, edit, [12])
        with self.assertRaisesRegex(ValueError, "unrelated district"):
            bake._unchanged_banks(data, edit, [0])

    def test_rollback_after_first_output(self):
        products = {bake.CHART: b"first", bake.SHORES: b"second"}
        original = bake._write

        def fail_second(path, data):
            if path == self.root/bake.SHORES:
                raise OSError("test failure")
            original(path, data)

        with patch.object(bake, "_write", side_effect=fail_second), redirect_stdout(StringIO()):
            with self.assertRaisesRegex(OSError, "test failure"):
                bake._apply(self.root, products, self.snapshot)
        bake._check_snapshot(self.root, self.snapshot)
        backups = list((self.root/"build/map_editor/backups").iterdir())
        self.assertEqual(len(backups), 1)
        for name in products:
            self.assertEqual(bake._digest(backups[0]/name), self.snapshot[name])

    def test_abort_on_concurrent_source_edit(self):
        (self.root/"src/maps.h").write_bytes(b"concurrent edit")
        with self.assertRaisesRegex(ValueError, "changed"):
            bake._apply(self.root, {bake.CHART: b"candidate"}, self.snapshot)
        self.assertEqual(bake._digest(self.root/bake.CHART), self.snapshot[bake.CHART])

    def test_export_rechecks_destination(self):
        export = self.root/"preview"

        def concurrent_write(*args, **kwargs):
            self.assertEqual(args[0].parent, self.root/"build"/"qa-temp")
            export.mkdir()
            (export/"readme").write_bytes(b"occupied")

        args = ["--root", str(self.root), "OVALE", "--output", str(export)]
        with patch.object(bake, "_bake") as build, patch.object(bake, "_python", return_value="python"), \
                patch.object(bake.shutil, "which", return_value="cc"), redirect_stdout(StringIO()):
            build.side_effect = concurrent_write
            with redirect_stderr(StringIO()) as err, self.assertRaises(SystemExit):
                bake.main(args)
            self.assertIn("empty directory", err.getvalue())
            self.assertFalse(build.call_args.args[0].exists())
            self.assertEqual([p.name for p in export.iterdir()], ["readme"])
            build.side_effect = None
            args[-1] = str(self.root/"fresh")
            bake.main(args)
            for path in bake._outputs([12]):
                self.assertEqual(bake._digest(self.root/"fresh"/path), self.snapshot[path])
        bake._check_snapshot(self.root, self.snapshot)


if __name__ == "__main__":
    unittest.main()
