# Checking route collision

The reference is IslandWalker's GBC movement grid. A 32-pixel block contains four 16-pixel movement squares, ordered northwest, northeast, southwest and southeast. Each of those squares covers two by two field units in 3D. All coordinates below start at zero on the named GBC map.

## Reproduce the audit

Run the first two commands with a host C11 compiler and Python 3. The full `make check` also needs the N64 SDK.

```sh
make route-test
make route-test ROUTE_SOURCE="$HOME/IslandWalker" ROUTE_REPORT=build/route-collision.tsv
make check
```

The second command compares against the supplied source checkout. It reads map dimensions, tilesets, connections, `.ablk` bytes and `tilecoll` entries independently of the import tools. It checks the land, water and wall assignments in `data/collision/collision_permissions.asm` and the jump directions in `engine/overworld/player_movement.asm`. Without the source, the test verifies a recorded digest of the block and collision token at every square before testing movement.

The host probe reads the cartridge's compressed rows and calls `tile`, `ground_at`, `clear`, `move_local`, `shore_edge` and `update` from the production field code. Its fixed layout leaves Cut and Whirlpool closed and permits testing water as Surf terrain. Dynamic actors are omitted so a trainer cannot conceal a bad tile. `tests/shore_walk.c` separately walks with the live actors and story flags, including the Surf and Dive gates.

The report records the four field cells, each physical centre's open bit (1, 2, 4, 8), and cardinal movement in down, up, left, right order. `+` enters the next square, `#` meets an obstacle, `-` starts on an obstructed centre and `J` launches a two-square hop. `_` marks an outside edge or a town boundary. The probe checks 14 open joins from both sides. This includes the district handoff from Route 49 North to Route 51 and both halves of the northern edge of the Grapefruit Cluster. Gatehouse warps and the blank Kinnow crossing run separately in `tests/eastern_paths.c`.

| Map | GBC squares | Adjusted footprints | Directed edges | Adjusted edges | Jump directions |
| --- | ---: | ---: | ---: | ---: | ---: |
| Route 49 | 1,920 | 130 | 7,534 | 343 | 26 |
| Route 49 North | 1,792 | 10 | 7,054 | 19 | 0 |
| Route 50 | 1,188 | 4 | 4,640 | 27 | 15 |
| Route 51 | 1,600 | 4 | 6,312 | 26 | 0 |
| Route 52 | 1,664 | 3 | 6,476 | 22 | 8 |
| Route 53 | 1,116 | 3 | 4,326 | 20 | 5 |
| Route 54 | 748 | 1 | 2,902 | 8 | 0 |
| Route 68 South | 1,000 | 5 | 3,860 | 31 | 3 |
| Route 55 | 3,120 | 11 | 12,308 | 64 | 14 |
| Route 55 Cove | 1,040 | 0 | 4,068 | 0 | 0 |
| Route 56 West | 1,600 | 1 | 6,280 | 8 | 0 |
| Fukuhara No. 4 | 2,400 | 2 | 9,480 | 14 | 0 |
| Route 56 East | 2,400 | 2 | 9,440 | 13 | 0 |
| Route 57 | 1,536 | 3 | 6,036 | 21 | 6 |
| Ovale | 576 | 1 | 2,256 | 8 | 6 |
| Grapefruit Cluster | 3,520 | 33 | 13,958 | 162 | 0 |
| Route 58 | 884 | 0 | 3,500 | 0 | 0 |
| Route 58 East | 884 | 2 | 3,476 | 15 | 0 |
| Navel Island | 1,296 | 4 | 5,040 | 28 | 0 |
| Route 59 | 1,080 | 1 | 4,218 | 8 | 0 |
| Moro Island | 832 | 22 | 3,212 | 106 | 0 |
| **Total** | **32,196** | **242** | **126,376** | **943** | **83** |

The edge counts include 928 directed transitions across joins and cases with blocked starting squares. Every entry in [the adjustment list](../tests/route_adjustments.tsv) pins the footprint, occupancy and movement in both directions. A change to the mask, a neighbour's entry direction or any jump requires review.

## How the ledges work

The GBC checks the collision of the square under the player. The `.TryJump` face table allows a down-left corner to launch west or south and a down-right corner to launch east or south. The N64 keeps those origins walkable and marks the neighbouring steep faces as solid. A diagonal with equal components prefers the south face. Landing checks keep the player's sideways offset, and holding the reverse direction during the animation cannot climb the same bank. An `UP_WALL` or `DOWN_WALL` is different. Its horizontal edge blocks entry from either side, following `GetMovementPermissions` in `home/map.asm`.

Four lateral directions had been lost on routes. Route 50 now drops east from (12,46). Route 55 drops west from (31,34) and (41,44), and east from (44,44). The restored (39,46) tree on Route 55 closes the diagonal beach bypass. From the Soft Sand pickup at (46,46), go west to (42,46), north through the grassy gap at (42,45), then west at (42,44). The corner at (41,44) leads across to (39,44). A verified older island save inside the tree resumes on (39,45). A partial foot overlap is moved clear on its original side. Neither case writes to the save device.

The same corner rules apply in Mikan Thicket and on Pinkan Island. The floor test samples both shoulders and the centre of each outlying drop, including the two Crystal Cave 1F east ledges. The first district has its own triangle and tidal-reef tests. Movement checks use walking, running, the board, diagonal inputs and 20–60 Hz update rates.

## Why some footprints differ

- Route 49 and Route 49 North have 53 verge clearances, 59 Hangar approach squares and 16 southern trail squares. The Cut tree spans two squares and two more block a shortcut around it.
- Thirty-one signs, eighteen berry trees and two residents use their 3D footprints. The gate on Route 55 occupies four squares along its north wall.
- Route 51 keeps two summit treads at (27,15) and (28,15) for Rock Climb. Route 68 South keeps two short channels at (14–15,6) and (22–23,7) around the missing northern approach.
- Route 55 keeps one metatile of open water at (40–41,4). With both reefs solid, the GBC grid around Gyro Ball contains 399 connected squares without a warp or Dive square. The channel connects the beach to the eastern surfacing patch. The source comparison checks that this still leaves the gate entrance disconnected. The story test checks that the Cove becomes reachable after diving.
- Twenty-eight rail and hop squares in the Grapefruit Cluster require the board. The rail tests ride the actual paths, including the free loan for players who arrive without one.
- On Moro, eight squares trim the museum footprint around the entrance. Eleven more use solid borders by the gate and behind the cottage. The imported tileset labels those squares as water, including an edge of the pavement.

## Rebuilding the assets

A normal build uses the checked-in maps, terrain and Sea Map. After saving field block or height edits, [bake the affected district](../tools/map_editor/BAKING.md) before building the game. For example, run `python3 -B tools/map_editor/bake.py KINNOW --apply` from the project root in Linux or WSL. The baker updates that district's terrain, Sea Map sheet and any changed cliff tables. The next game build refreshes packed collision rows, scenery, sight lines and Fly data.

Use `make check-chart` to compare all 20 Sea Map sheets against fresh field surveys. This host check runs without the N64 SDK and leaves the game assets unchanged. Use `make chart` only when you intend to replace **all** the sheets. It reads the current map sources, including edits awaiting a terrain bake.

To retain the raw surveys for inspection, run the commands below. `tools/world/field_regions.py` provides the current representative area IDs.

```sh
(
    set -e
    out=build/chart-survey
    mkdir -p "$out"
    cc -std=c11 -O2 -Isrc tools/field.c src/world.c src/island_time.c -lm -o "$out/field"
    areas=$(python3 -B -c 'from tools.field_regions import REGIONS; print(*REGIONS)')
    for area in $areas
    do
        "$out/field" "$out/d$area.dat" "$area"
    done
    python3 -B tools/sea_chart.py --survey "$out" --check
)
```

### Reimporting GBC maps

Use a separate copy of Orange 64 for this operation. The importers overwrite `src/maps.h`, `src/shore_data.inc`, `src/kinnow_lots.inc` and `src/cave_details.inc`, including local block and event edits. Review differences against your working copy before bringing any changes back. See [source art checks](mikan.md#checking-the-source-art) for the reference revision.

```sh
(
    set -e
    SOURCE="$HOME/IslandWalker"
    python3 -B tools/import_maps.py "$SOURCE"
    python3 -B tools/archipelago.py "$SOURCE"
    python3 -B tools/map_editor/bake.py --all --apply
    make -j6 check
)
```
