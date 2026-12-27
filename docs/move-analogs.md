# 3D move effects for IslandWalker

The battle registry has 569 moves. The supplied Battle Revolution effects
cover 465 of those IDs. Five of these are original actor gestures without
particle layers. The remaining 104 IslandWalker moves span Work Up through
Wave Crash (465 through 568). Helping Hand at 569 already has its own slot.

`tools/move_analogs.py` describes the choice for every missing move. Each
choice references a live descriptor with particle layers. There are 94
distinct donors. The generated `src/move_analogs.inc` uses 208 bytes of
table data. It leaves all other IDs unchanged.

Call `move_analog(f->move)` at visual asset selection. Keep `f->move` for
targeting, camera, actor motion, charging, damage timing and sound. The
function returns an **IslandWalker** move ID. The corresponding particle
descriptor already contains the Wii index. For instance, Chloroblast can
use SolarBeam's release beam in a single turn. Phantom Force borrows
Shadow Force as in IslandWalker's original fallback. Draining Kiss borrows
Sweet Kiss's hearts but keeps the contact and drain of the real attack.

Of the 104 pairs, 102 match the contact flag, 98 match target, 98 match
category and 64 match type. The role checks in `tests/move_analogs.py`
enumerate the deliberate differences. Multiple targets need their own
visual passes or a single scene spanning the affected slots. The CSV
includes the move roles, native texture indices and rationale for review.

## Geometry on the field

Dedicated geometry takes precedence over the donor lookup. The wind,
shield and field passes share the battle scene's depth and camera.
`src/stage_fields.inc` uses 12 short-lived effects on the move clock.
The ordinary arena state continues to render persistent conditions.

* Electric Terrain forks across the floor. Grassy Terrain lifts leaves.
  Psychic Terrain pulses outwards. Misty Terrain has low pink banks.
* Mist rises on the user's side. Haze covers both parties. Aromatherapy
  sends petals up around allies.
* Trick Room exchanges the corners of two linked boxes and reverses when
  recast. Gravity drives dark rings and streaks downwards.
* Make It Rain throws spinning embossed coins, then drops a second shower
  on the opposing side. Water Sport and Mud Sport throw arcs and leave
  expanding ripples at their landing points.

No extra texture pages or heap allocations are required by this pass.
In an isolated 4 MiB emulator run the 12 effects rendered on land and sea
in doubles at six points per effect. A host sweep covered 59,328 scenes,
including singles, both teams, actor sizes and the time endpoints. The
largest batch used 64 vertices and 240 indices within budgets of 64 and
384. The largest single frame used 704 vertices for Electric Terrain.
Make It Rain reached 792 triangles.

## Rebuild and verify

Run from the project root with Python 3 and a C11 host compiler. Omit
`--source` if the local IslandWalker source tree is unavailable. Omit
`--check` when intentionally regenerating the include. The test compiles
its host probe under `build/qa-temp/` and removes it on exit.

```sh
python3 -B tools/move_analogs.py --check --source build/iw_src --report build/move-analogs.csv
python3 -B tests/move_analogs.py --source build/iw_src
```

The test verifies the generated include, the packed effect file, all
65,536 possible 16-bit IDs plus UINT_MAX, and 416 actor/target cue starts.
These checks cover asset references and timing dispatch. They do not
establish that every synthesized animation looks identical to a native
animation in a different game.
