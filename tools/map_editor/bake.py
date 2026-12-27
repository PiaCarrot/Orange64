"""Validate and bake selected Orange 64 districts in an isolated workspace.

Run from the project directory under Linux or WSL. No checkout files change
without --apply. See tools/map_editor/BAKING.md for examples and limitations.
"""
from __future__ import annotations

import argparse
import ast
import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

if __package__:
    from .shore_archive import directory, read_directory, survey_ids
    from .terrain import Terrain
else:
    from shore_archive import directory, read_directory, survey_ids
    from terrain import Terrain


ROOT = Path(__file__).resolve().parents[2]
if __package__ and "." in __package__:
    from ..qa_temp import scratch, scratch_env
else:
    if not __package__:
        sys.path.insert(0, str(ROOT/"tools"))
    from qa_temp import scratch, scratch_env

PATCHES = Path("tools/map_editor/heights")
SHORES = Path("filesystem/shores.bin")
CHART = Path("filesystem/chart.bin")
HOME = ("art/ground.ci8", "art/light.rgba16", "src/light_data.h",
        "filesystem/field.bin", "filesystem/horizon.ci8")

# Stage only the ordinary game data and host code needed for the surveys,
# the material pass and the checks. No source game or build directory needed.
_INPUTS = {
    "art": "attributes.bin coast.bin day.pal metatiles.bin outdoor.pal shore_tiles.i8 tiles0.2bpp tiles1.2bpp",
    "src": """
        bag.h bag_data_ids.inc battle_data.h battle_data_ids.inc effects.def
        island_time.c island_time.h islands.h maps.h mikan.h mountain_walk.inc
        navel_gym.h navel_gym_map.inc navel_gym_walk.inc rail_course.inc
        reef_profile.inc scores.def shore.h shore.inc shore_archive.h shore_data.inc strength.inc
        tile_rows.h world.c world.h visits.h air_layout.h indoors.c encounter_tables.inc
        terrain.c scenery.h overworld.h east_views.h ground_codec.h kinnow_hills.h
        sea_cliffs.inc border.inc
    """,
    "tools": """
        world/__init__.py formats/__init__.py
        field.c tile_rows.c cave_walls.c scenery.c
        bake_ground.py world/banks.py coast.py tiles.py world/shore_surface.py world/field_regions.py
        world/east_surface.py world/east_relief.py world/shore_ridges.py world/relief.py cavern.py town_art.py
        navel_gym.py world/kinnow.py terrain_pages.py lighting.py sea_chart.py menu_pages.py
        pack_ground.py world/near_ground.py far_ground.py pack_shores.py formats/monster_compact.py
        field_packets.py shore_views.py world/east_views.py air_routes.py world/air_relief.py
        headlands.py qa_temp.py map_editor/terrain.py map_editor/bake.py map_editor/shore_archive.py
    """,
}


def _inputs(root):
    paths = {SHORES, CHART, *map(Path, HOME)}
    for folder, names in _INPUTS.items():
        paths.update(Path(folder)/name for name in names.split())
    for d, pattern in ((Path("src"), "ground_cuts_*.inc"), (PATCHES, "*.json")):
        paths.update(d/path.name for path in (root/d).glob(pattern))
    for path in sorted(paths):
        full = root/path
        if not full.is_file() or full.resolve() != full:
            raise ValueError(f"Missing or linked bake input {path}")
    return paths


def _check_banks(previous, count, banks, append_from):
    if append_from is not None and not 1 <= append_from < count:
        raise ValueError("--append-from must be smaller than the new district count")
    if previous != (count if append_from is None else append_from):
        raise ValueError(f"Unexpected original district count: {previous}")
    if len(banks) != len(set(banks)) or set(banks) - set(range(count)):
        raise ValueError("Invalid or duplicate district IDs")
    if set(range(previous, count)) - set(banks):
        raise ValueError("Select every new district for an append")


def _selected(root, ids, everything=False, *, append_from=None):
    if bool(ids) == bool(everything):
        raise ValueError("Specify one or more field IDs or --all")
    engine = Terrain(root)
    areas = {v["id"]: v for v in engine.catalog()}
    regions = _regions(root)
    # The survey tool uses the first area ID in each district. The enum
    # includes the procedural hangar, which is absent from the editor.
    world = (root/"src/world.h").read_text(encoding="utf8")
    names = re.search(r"enum\s*\{\s*(VALENCIA,\s*ROUTE,[^}]+),\s*AREAS\s*}", world)
    if not names:
        raise ValueError("Missing field area enum")
    first = {}
    for index, name in enumerate(names[1].split(",")):
        if name.strip() in areas:
            first.setdefault(areas[name.strip()]["district"], index)
    if first != dict(enumerate(regions)):
        raise ValueError("District survey IDs disagree with the field catalog")
    unknown = sorted(set(ids)-set(areas))
    if unknown:
        raise ValueError("Unknown map ID " + ", ".join(unknown))
    banks = sorted({areas[key]["district"] for key in (areas if everything else ids)})
    with (root/SHORES).open("rb") as stream:
        previous = len(read_directory(stream)[0])
    _check_banks(previous, len(regions), banks, append_from)
    with (root/CHART).open("rb") as stream:
        if stream.read(6) != struct.pack(">4sH", b"IWP2", previous):
            raise ValueError("Sea Map and terrain counts disagree")
    for key, m in areas.items():
        # A new district has no heights to inspect until the isolated
        # archive exists. _products then parses every one of its maps.
        if m["district"] in banks and m["district"] < previous:
            engine.map(key)  # Validate the entire shared bank, including event pairs and heights.
    return banks


def _outputs(banks):
    paths = {SHORES, CHART}
    if 0 in banks:
        paths.update(map(Path, HOME))
    # All the remaining products are make targets, regenerated from the
    # changed inputs. Only the split-corner headers are source assets.
    for n in banks:
        if n in (8, 9, 10, 11, 12, 13, 14, 15, 17):
            paths.add(Path(f"src/ground_cuts_{n}.inc"))
    return sorted(paths)


def _python(root, work, chosen=None):
    # Windows Python can use WSL's UNC path for the isolated working tree.
    choices = (chosen,) if chosen else (
        sys.executable, str(root/".venv/bin/python3"), "/usr/bin/python3",
        "python3", "python.exe" if os.environ.get("WSL_DISTRO_NAME") else None)
    tried = set()
    for name in choices:
        exe = name and shutil.which(name)
        if not exe or exe in tried:
            continue
        tried.add(exe)
        test = subprocess.run([exe, "-B", "-c", "import numpy"], env=scratch_env(work),
                              stdin=subprocess.DEVNULL,
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if test.returncode == 0:
            return exe
    raise ValueError("No Python with NumPy found. Pass --python /path/to/python.")


def _digest(path):
    return hashlib.sha256(path.read_bytes()).digest()


def _stage(root, work):
    snapshot = {}
    for name in sorted(_inputs(root)):
        data = (root/name).read_bytes()
        dest = work/name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        snapshot[name] = hashlib.sha256(data).digest()
    (work/"build/survey").mkdir(parents=True)
    return snapshot


def _check_snapshot(root, snapshot):
    if _inputs(root) != set(snapshot):
        raise ValueError("The set of map files changed during the bake. Try again.")
    for path, value in snapshot.items():
        if _digest(root/path) != value:
            raise ValueError(f"{path} changed during the bake. No updates applied.")


def _charts(banks, append_from=None):
    # Runs in the NumPy subprocess with tools on sys.path. Updating the
    # selected sheets alone protects other maps that are awaiting a bake.
    if __package__ and "." in __package__:
        from ..world.field_regions import REGIONS
        from ..menu_pages import decode, encode
        from ..sea_chart import SIZE, sheet
    else:
        from world.field_regions import REGIONS
        from menu_pages import decode, encode
        from sea_chart import SIZE, sheet

    with SHORES.open("rb") as stream:
        previous = len(read_directory(stream)[0])
    _check_banks(previous, len(REGIONS), banks, append_from)
    original = decode(CHART.read_bytes(), previous, SIZE)
    pages = bytearray(original)
    pages.extend(bytes((len(REGIONS)-previous)*SIZE))
    for district in banks:
        path = Path(f"build/survey/d{REGIONS[district]}.dat")
        page = sheet(path, district)
        if len(page) != SIZE:
            raise ValueError(f"Incomplete Sea Map sheet for district {district}")
        pages[district*SIZE:(district+1)*SIZE] = page
    for i in range(len(REGIONS)):
        if struct.unpack_from(">4sH", pages, i*SIZE) != (b"IWC1", i):
            raise ValueError(f"Misplaced Sea Map sheet for district {i}")
    if pages != original:
        CHART.write_bytes(encode(pages, SIZE))


def _regions(work):
    tree = ast.parse((work/"tools/world/field_regions.py").read_text(encoding="utf8"))
    for stmt in tree.body:
        if isinstance(stmt, ast.Assign) and getattr(stmt.targets[0], "id", "") == "REGIONS":
            return survey_ids(ast.literal_eval(stmt.value))
    raise ValueError("Missing district survey area IDs")


def _bake(work, banks, numpy, cc, *, append_from=None):
    env = dict(scratch_env(work), PYTHONDONTWRITEBYTECODE="1", OPENBLAS_NUM_THREADS="1",
               OMP_NUM_THREADS="1", PYTHONUNBUFFERED="1")
    env.pop("PYTHONOPTIMIZE", None)  # The packers rely on their round-trip checks.

    def run(*args, out=None):
        if out:
            with (work/out).open("wb") as stream:
                subprocess.run(args, cwd=work, env=env, stdout=stream, check=True)
        else:
            subprocess.run(args, cwd=work, env=env, check=True)

    def build(tool, *args):
        run(cc, "-std=c11", "-O2", "-Isrc", f"tools/{tool}.c", *args, "src/island_time.c",
            "-lm", "-o", f"build/{tool}")

    def py(script, *args, art=False):
        run(numpy if art else sys.executable, "-B", "-X", "utf8", f"tools/{script}.py", *args)

    print("Checking the field and compressed collision rows...", flush=True)
    build("field", "src/world.c")
    build("tile_rows")
    run("build/tile_rows", out="build/tile_rows.inc")
    build("cave_walls", "-DIW_PACKED_SHORES")
    run("build/cave_walls", out="build/cave_walls.inc")
    regions = _regions(work)
    for bank in banks:
        area = str(regions[bank])
        path = f"build/survey/d{area}.dat"
        run("build/field", path, area)
        grid = (work/path).read_bytes()
        if grid[:2] != bytes([228, 216]) or len(grid) != 2+3*228*216:
            raise ValueError(f"Incomplete field survey for district {bank}")
        print(f"Baking terrain for district {bank}...", flush=True)
        if bank == 0:
            shutil.copyfile(work/path, work/"build/field.dat")
            py("bake_ground", art=True)
            py("pack_ground")
            py("lighting")
        else:
            py("bake_ground", "--shore", str(bank), art=True)
    print("Updating the selected Sea Map sheets...", flush=True)
    run(numpy, "-B", "-X", "utf8", "-c",
        "import sys;sys.path.insert(0,'tools');from map_editor.bake import _charts;"
        "_charts([int(k) for k in sys.argv[2:]], int(sys.argv[1]) if sys.argv[1] else None)",
        "" if append_from is None else str(append_from), *map(str, banks))
    print("Verifying and replacing the selected terrain banks...", flush=True)
    grow = [] if append_from is None else ["--append-from", str(append_from)]
    py("pack_shores", *grow, "--replace", *map(str, banks))
    print("Checking scenery, visibility and flight data...", flush=True)
    build("scenery", "src/terrain.c")
    run("build/scenery", out="build/scenery.raw")
    py("field_packets", "scenery", "build/scenery.raw", "filesystem/scenery.bin")
    py("shore_views")
    py("headlands", "build/headland_points.inc")
    py("air_routes")


def _unchanged_banks(old, new, banks, *, count=None, append_from=None):
    """Directory pointers can move. Every untouched bank must remain identical."""
    if count is None:
        count = len(_regions(ROOT))
    old_entries, old_flags = directory(old)
    new_entries, new_flags = directory(new)
    previous = len(old_entries)
    _check_banks(previous, count, banks, append_from)
    if len(new_entries) != count:
        raise ValueError(f"Expected a terrain archive with {count} districts")

    def piece(data, entries, flags, i):
        a, n, near, far = entries[i]
        b = entries[i+1][0] if i+1 < len(entries) else len(data)
        return n, near and near-a, far and far-a, flags>>i & 1, memoryview(data)[a:b]

    sizes = {}
    for i in range(count):
        before = piece(old, old_entries, old_flags, i) if i < previous else None
        after = piece(new, new_entries, new_flags, i)
        if i not in banks and before != after:
            raise ValueError(f"Bake changed an unrelated district ({i})")
        if i in banks:
            # Each district owns a 16-byte index entry. Valencia keeps
            # its near and far pages outside the shared shore archive.
            sizes[i] = (16 + len(before[-1]) if before else 0, 16 + len(after[-1]))
    return sizes


def _report_cost(root, work, sizes):
    """Use packed game files only. Art and host-side surveys stay off the cart."""
    delta = 0
    for bank, (old, new) in sorted(sizes.items()):
        if bank == 0:
            for name in ("filesystem/field.bin", "filesystem/horizon.ci8"):
                old += (root/name).stat().st_size
                new += (work/name).stat().st_size
        delta += new - old
        print(f"District {bank} terrain {new:,} bytes ({new-old:+,})")
    chart = (work/CHART).stat().st_size - (root/CHART).stat().st_size
    print(f"Terrain and Sea Map change {delta+chart:+,} bytes (Sea Map {chart:+,}).")
    print("Run make budget after building for scenery, Fly pages and total ROM usage.", flush=True)


def _products(root, work, banks, *, append_from=None):
    sizes = _unchanged_banks((root/SHORES).read_bytes(), (work/SHORES).read_bytes(), banks,
                             count=len(_regions(work)), append_from=append_from)
    _report_cost(root, work, sizes)
    engine = Terrain(work)
    for area in engine.catalog():
        added = append_from is not None and area["district"] >= append_from
        if added or (area["district"] in banks and (work/PATCHES/(area["id"]+".json")).exists()):
            doc = engine.map(area["id"])
            if doc["heights"] != doc["bakedHeights"]:
                raise ValueError(f"Height patch missing from the baked mesh on {area['id']}")
    outputs = {}
    for name in _outputs(banks):
        data = (work/name).read_bytes()
        previous = (root/name).read_bytes()
        if name.suffix in (".inc", ".h"):
            ending = b"\r\n" if b"\r\n" in previous else b"\n"
            data = data.replace(b"\r\n", b"\n").replace(b"\n", ending)
        outputs[name] = data
    return outputs


def _write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, prefix=".bake-", delete=False) as f:
        temp = Path(f.name)
    try:
        temp.write_bytes(data)
        if path.exists():
            shutil.copymode(path, temp)
        os.replace(temp, path)
    finally:
        if temp.exists():
            temp.unlink()


def _apply(root, products, snapshot):
    _check_snapshot(root, snapshot)
    changed = [p for p, data in products.items() if snapshot[p] != hashlib.sha256(data).digest()]
    if not changed:
        print("No changes to apply.")
        return
    base = root/"build/map_editor/backups"
    base.mkdir(parents=True, exist_ok=True)
    backup = Path(tempfile.mkdtemp(prefix="terrain-", dir=base))
    print("Backup:", backup, flush=True)
    for name in changed:
        original = (root/name).read_bytes()
        if hashlib.sha256(original).digest() != snapshot[name]:
            raise ValueError(f"Concurrent edit to {name}")
        _write(backup/name, original)
    replaced = []
    try:
        for name in changed:
            if _digest(root/name) != snapshot[name]:
                raise ValueError(f"Concurrent edit to {name}")
            _write(root/name, products[name])
            replaced.append(name)
    except BaseException:
        for name in reversed(replaced):
            if (root/name).read_bytes() == products[name]:
                _write(root/name, (backup/name).read_bytes())
        raise
    print("Updated", len(changed), "files. The next ordinary game build refreshes derived data.")


def _check_export(output):
    if output.exists() and (not output.is_dir() or any(output.iterdir())):
        raise ValueError("--output needs a new or empty directory")


def run(args):
    root = args.root.resolve()
    banks = _selected(root, args.maps, args.all, append_from=args.append_from)
    inputs = _inputs(root)
    cc = shutil.which(args.cc)
    if not cc:
        raise ValueError("Missing host C compiler. Run in Linux or WSL with cc available.")
    output = args.output.resolve() if args.output else None
    if output:
        _check_export(output)
    with scratch("orange64-bake-", root=root) as temp:
        work = Path(temp)
        numpy = _python(root, work, args.python)
        print("Districts:", ", ".join(map(str, banks)))
        print("Compiler:", cc, "  NumPy Python:", numpy)
        print("Bake inputs:", len(inputs))
        print("Planned outputs:", ", ".join(map(str, _outputs(banks))), flush=True)
        if args.dry_run:
            return
        snapshot = _stage(root, work)
        _bake(work, banks, numpy, cc, append_from=args.append_from)
        products = _products(root, work, banks, append_from=args.append_from)
        for name, data in products.items():
            label = "same" if hashlib.sha256(data).digest() == snapshot[name] else "changed"
            print(f"{name}: {len(data):,} bytes ({label})", flush=True)
        if args.apply:
            _apply(root, products, snapshot)
        elif output:
            # A long bake can outlive another export to the same directory.
            _check_export(output)
            for path, data in products.items():
                target = output/path
                target.parent.mkdir(parents=True, exist_ok=True)
                with target.open("xb") as f:
                    f.write(data)
            print("Verified outputs:", output)
        else:
            print("Verified in isolation. Use --output DIRECTORY or --apply to keep the results.")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("maps", metavar="MAP", nargs="*", help="Field IDs such as ROUTE50 or OVALE")
    parser.add_argument("--all", action="store_true", help="Bake every district")
    parser.add_argument("--append-from", type=int, metavar="COUNT",
                        help="Grow an existing COUNT-district archive. Select every new district.")
    parser.add_argument("--root", type=Path, default=ROOT, help="Orange 64 project root")
    parser.add_argument("--python", help="Python interpreter with NumPy")
    parser.add_argument("--cc", default="cc", help="Host C compiler")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--dry-run", action="store_true", help="Validate inputs and list outputs only")
    mode.add_argument("--output", type=Path, help="Export to a new or empty directory")
    mode.add_argument("--apply", action="store_true", help="Back up and update this checkout")
    try:
        run(parser.parse_args(argv))
    except (OSError, ValueError, subprocess.CalledProcessError, struct.error) as exc:
        parser.exit(1, f"Bake failed: {exc}\n")


if __name__ == "__main__":
    main()
