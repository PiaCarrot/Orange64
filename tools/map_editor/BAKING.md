# Baking Orange 64 maps

Save edits in the editor first. The game reads movement data from source, but
uses baked terrain, lighting and Sea Map art. For a block or height edit, bake
the affected field before building the game. An event-only move normally
needs just the next game build.

## Open the local editor

On Windows, double-click `tools/Map Editor.cmd`. From a terminal with
Python 3.8 or newer, run `python -B tools/map_editor/run.py` from the
project root. The editor uses only the standard library. It opens a browser
at a free port on `127.0.0.1`. Press Ctrl+C in the terminal to stop it.

- `--no-browser` prints the address without opening a browser.
- `--port 8765` picks a specific port. The default `0` chooses a free one.
- `--root PATH` points at a different Orange 64 checkout. Use a trusted
  copy, since Bake runs the tools in that checkout.

**Save** validates the revision and writes only the changed source files.
Each save backs up the originals under `build/map_editor/backups/MAP-*/`
and reparses the result. To undo a save, restore the backed-up files at
their original relative paths. If present, `created.json` lists new files
that had no previous copy. Review those paths separately before removing
them. Reopen the map after an external change.

**Bake** applies a separate terrain bake to the selected field's district.
On Windows it uses WSL automatically. The editor pauses other writes until
the bake finishes. A forced shutdown can leave an empty reservation folder at
`build/map_editor/writing`. After confirming all editor and bake processes
have stopped, check the backups and remove that empty folder to resume.

## Reading the bake log

Open **File → View bake log**. The district terrain line counts packed
near and far pages plus the district index and terrain metadata. It
includes the two separate Valencia images. The line below includes
the change in the shared Sea Map archive. Positive values use more
cartridge space and negative values free space. Run `make budget`
for the full build with Fly pages, collision, scenery and code.

## Run the baker from the project root

Use Linux or WSL with Python 3, a host C11 compiler and a Python interpreter
with NumPy. The script tries the current interpreter, a project virtual
environment, system Python and, on WSL, Windows Python. Use `--python PATH`
or `--cc PATH` to choose explicitly. Only files already in Orange 64 are
needed. The process runs offline and does not invoke the N64 toolchain.

```sh
python3 -B tools/map_editor/bake.py OVALE VALENCIA --dry-run
python3 -B tools/map_editor/bake.py OVALE VALENCIA
python3 -B tools/map_editor/bake.py OVALE VALENCIA --output build/ovale-valencia
python3 -B tools/map_editor/bake.py OVALE VALENCIA --apply
```

Choose one mode per run. The dry run validates inputs and lists districts,
tools and output paths. With no mode flag, the script runs the full bake
and checks in a temporary copy, then discards the results. `--output` keeps
verified products in a new or empty directory for inspection. `--apply`
updates only changed products in the checkout. You can replace field IDs
with `--all` to select all 20 districts.

Each run stages its inputs and compiler scratch in a private folder under
`build/qa-temp/` in the selected checkout. The baker removes this folder on
exit, including when a check fails. A force-stopped process may leave an
`orange64-bake-*` folder there. Confirm that the bake has stopped before
removing its folder. Cleanup preserves the directory selected with
`--output` and the backups in `build/map_editor/backups/`.

Selection works by district. A map and its neighbors can share one mesh and
Sea Map sheet, so all saved changes in the same district bake together.
The script checks packed collision rows, cave masks, terrain sizes, authored
heights, scenery, visibility and flight data. It verifies that other
districts' terrain bytes survive packing. It publishes the selected banks in
`filesystem/shores.bin`, the corresponding sheets in `filesystem/chart.bin`
and any required `src/ground_cuts_*.inc` updates. The home district can also
update `art/ground.ci8`, `art/light.rgba16`, `src/light_data.h`,
`filesystem/field.bin` and `filesystem/horizon.ci8`. The next ordinary game
build regenerates intermediate files.

Avoid editing or building during `--apply`. It rechecks source hashes, backs
up files it will replace under `build/map_editor/backups/terrain-*/` and uses
atomic replacement per file. If a write fails it tries to roll back. After a
power loss, restore the backup by copying its contents over the project root
before retrying. These backups cover baked products only. Keep a separate
copy of map edits before reimporting source maps or cleaning `build`.

## Authoring and verification

- One block covers four movement squares. Raw collision follows the block's
  northwest, northeast, southwest and southeast quadrants. Game scripts can
  apply additional movement rules. Doors, landings and transitions are fixed.
- Optional `tools/map_editor/heights/AREA.json` files contain absolute heights.
  For example, `{"version":1,"area":"OVALE","vertices":[[8,5,512]]}`
  sets vertex (8, 5) to 4 game units. Coordinates count movement squares from
  the map's northwest corner. Heights are signed 16-bit values divided by 128.
  Edges, shifted vertices and split cliff corners are locked. If a block change
  introduces a cliff through an existing edit, reconcile that height before
  retrying. To restore procedural heights, remove the corresponding triples
  and bake again.
- Fly rounds outdoor field samples to eighths of a unit, up to 15.875 units.
  Keep vertices visible from the air below 16 units. A higher sample stops
  the bake and reports its district and field coordinates.
- Reload after baking and play through changed connections, sight lines,
  door approaches, surf transitions and puzzle paths. Check native structures
  such as Kinnow buildings separately. Existing route tests also pin the
  original map data and may flag intentional layout changes.

Run the backend tests without NumPy or a game build using
`python3 -B -m unittest discover -s tools/map_editor`. The server tests use
loopback HTTP, disposable copies and a simulated bake process.
