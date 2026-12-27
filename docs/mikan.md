# Valencia to Mikan

[Controls](../release/Playtest.txt) · [Field travel](field-travel.md) · [Music](music-ensemble.md)

The route covers the first badge. The two open connections at Route 49 North let the camera see into the next district. With the Expansion Pak, the game keeps a second terrain window at the crossing. Gatehouses and interiors switch under a short fade.

## Two ways to get there

**For a quick look**, press **Z** at the title. When Orange appears outside her house, press **Start → Right three times → Down → A**. On the Sea Map, left and right jump districts. Up and down or R move one row. The yellow diamond marks the selected destination. This team starts at level 5. Use a story party if you want to be ready for the Gym.

**For the story**, choose New Game and head downstairs after the opening. Meet Mom and visit Professor Ivy. Choose one of the three balls or walk left for Ivy's other offer. Inspect the GS Ball downstairs, use the ladder, visit the neighbor for the Sea Map and meet Prima on Route 49.

| Along the way | Where to go |
| --- | --- |
| Route 49 | Take the western hill to the Blimp Hangar. The shutter leads to the passenger hall. Return to the route and head north. |
| Route 49 North | Follow the shallows west to Tangelo before you have Surf. Deeper water blocks you. The northern crossing goes to Route 51. |
| Tangelo Island | Follow Marill to the beach. After the Rocket encounter, speak to Tracey inside the Pokémon Center. Look for Tracey and Lapras at the water outside. |
| Altering Cave | Take the northwest exit from Tangelo. The food in the feeder affects the cave's encounters. |
| Routes 50 and 51 | Go north from Tangelo, turn east onto Route 51 and look for the jungle gate. |
| Tangelo Jungle | Meet Cross and Rockruff, then continue to the other gate. Upstairs, face north at the binoculars and press A. Look through both sets at different times. |
| Route 52 | Follow the water north to Mikan Island. Stop at the Pokémon Center if your party needs a rest. |
| Mikan Island | The shop and Pokémon Center face the town square. Walk west to the ranch, north to the thicket or cross the long bridge to the Gym. The Route 53 gate has two accessible floors. The Coral-Eye Badge opens the [route to Pinkan](pinkan.md). |
| Mikan Ranch and Mikan Thicket | Visit the barn, look for a hidden item, stop at the houses and follow the bamboo trails. Keep an open party slot for gifts. |

Both floors of the route gates display their number next to the stairs. On Route 52 the reception desk is on the right, just past the planter.

## The bamboo path

As Orange enters the overgrowth on the Mikan approach, the camera rises to a fixed overhead view. Use the gaps in the bamboo to trace a route under the canopy. The normal camera returns when you enter Mikan Thicket or turn back out of the passage.

## The blue conch

The blue conch is a small 3D field model. Watch for its blue spiral in the sand.

Pick up the **Shell Box** at the sparkle in the sand south of Ivy Research. There are four conches among the Sea Map’s 123 field finds. One lies on the west side of Valencia. Two more are on Route 49 North and Route 52. The last is buried at the Shell Box site. Press A to use Dig there, then A again to collect it after it lands. A failed pickup leaves the find available.

### Try it with the rental team

1. Press **R → Up → A** at the title. Leave the team unchanged and press **A** to dismiss the Field trial message.
2. On Route 49, press **Start → Sea Map → Up → A** to travel to Valencia. Press **Z** outside Orange’s house to face the camera north.
3. Go left to the road, then down along the river. Cross the wooden bridge to the right. Pass the fisherman and take the narrow path south between the trees.
4. Press **A** to cut the sapling. Continue down to the beach, skirt the bushes on their right and cross the shallows going east. Stay near the water until **A Dig** appears.
5. Press **A**, choose **Yes** and advance the message about Charizard. Wait for the shell to land, then press **A** when **Take** appears.

The trial includes the Shell Box, TM28 and HM09. If you change your team, bring a Pokémon that knows Dig or can use TM28. To end the trial, press **Start → Z** to open the PC and **C-down → A** to return to Practice. Trial progress is temporary. The regular Z field start has its own supplies.

### Where the Shell Box comes from

The GBC source has the buried shell at Valencia tile (26, 32). I kept the N64 prototype’s Shell Box pickup at the same spot because this stretch of the source has no event that awards the box. After the box is collected, the buried shell becomes available. Its progress bit is separate so a returning player can still collect it. Dig and Rock Climb normally come from later parts of the adventure.

## The Coral-Eye Badge

The raised bridge leads to the hot spring bathhouse. Senta is inside. Beyond the baths, the Gym arena has water, stone platforms and waterfalls. Before the first send-out, Cissy’s challenge waits for a button press.

Cross the pool on the stones and wooden bridges. Orange jumps automatically when she reaches a jump point. Use the returns at the pool’s edge and battle the trainers as you go. Defeat Cissy to earn the badge. If the TM pocket is full, clear a slot and speak to her again for Scald. Talk to Senta by the entrance after the win, then visit Cissy’s house. In target practice, aim with the stick or D-pad, press A to shoot and press Start to finish early. You can also return to Cissy for Wave Race once she gives you Scald. Both games and Millsweet Fishing are available for practice from **L** at the title.

**Challenge Mode** is off initially. Open the PC with Start then Z outdoors, or Z indoors. Choose Challenge Mode and press A. The Jump Dex appears below this option once you receive it. Trainer teams have perfect IVs with Challenge on. Cross and Cissy also use stronger teams. Their story battles are singles. For doubles, choose Battle Practice from the title. The Center link rooms are offline.

Use **Start → L** outdoors or **Z → L** indoors and confirm to save. New progress can switch an older cartridge save to version 2 or 3. See [the save guide](saves.md) before downgrading.

## Rebuilding map data

The editor covers 50 field maps in 20 districts. The Blimp Hangar and its terminal are N64 additions. Each movement tile spans two N64 field units. The Sea Map sheet follows the menu cursor independently of the active district.

A normal `make -j6` uses the included assets. After saving a block or height edit, use **Bake** in the [map editor](../tools/map_editor/BAKING.md) or run the following from the project root on Linux or WSL. The baker needs a host C11 compiler and Python with NumPy. It can use Windows Python from WSL. The dry run lists inputs and outputs. The second command bakes and validates the district in a temporary copy before updating changed products.

```sh
python3 -B tools/map_editor/bake.py ROUTE51 --dry-run
python3 -B tools/map_editor/bake.py ROUTE51 --apply && make -j6
```

This choice updates Tangelo and Routes 50 and 51 together, preserving the other 19 districts. Use `--all` in place of `ROUTE51` when the change affects every district. Event moves and room edits normally need only a game build.

### Checking the source art

The original import used IslandWalker revision `dc2ab13c3a1f7d349097b45c83136dbdfd1a9dcd`. With a prepared copy of that project, these optional checks compare the included data to the source. An intentional edit can cause a difference. Keep `--check` in place to preserve local work.

```sh
(
    set -e
    SOURCE="$HOME/IslandWalker"
    for tool in archipelago island_text indoors residents
    do
        python3 -B "tools/$tool.py" "$SOURCE" --check
    done
    for tool in house_art bamboo conch coaches pack_shores
    do
        python3 -B "tools/$tool.py" --check
    done
)
```

The [Sea Map check](route-collision.md#rebuilding-the-assets) uses fresh collision surveys from all 20 districts.

### Shaping a mountain

Use Sunburst and Route 55 as the reference for a continuous ridge. Start with the walkable shelves, cave mouths, stair landings and one-way edges. The trees inside the upper contour root on the high shelf. The flower clearing in front of the southern cave stays at beach level. A wall along one side of a tile leaves its floor usable.

- `tools/world/relief.py` sets the elevations. `tools/world/shore_ridges.py` follows the upper edge of the three flights on Route 50 and the rock trail around Route 51. Keep the two sides of the Rock Climb face separate.
- `tools/world/shore_surface.py` shades rock using the heights of the same two triangles used for movement. `src/sea_cliffs.inc` adds exposed stone, ferns and hanging ivy. Place the base of an outcrop against a slope and check the view from both sides of the trail.
- Where a floor drops vertically, `corner_grid` gives neighboring squares separate heights at the same horizontal position. The baker writes `src/ground_cuts_8.inc` and `src/ground_cuts_9.inc`. The renderer, collision sampler and scenery packer share them. Commit any changed tables with the bank.
- An edit to the heights also affects trees and the Fly map. Run `make -j6 check` after packing to rebuild the views and check the standing surfaces. The test in `tests/terrain.c` visits every reachable cell above Route 51's climb. The `climb` scenario in `tests/expedition.c` lends Rhydon and HM09 to an isolated save.

Bank 0 covers Valencia and Route 49, 6 covers Sunburst, 7 covers Mandarin North, Route 68 South and Millsweet, 8 covers Crystal Cave, and 9 covers Route 55, the cove and Pinkan. Choosing `VALENCIA` also rebuilds the home district's ground, lighting and horizon.

### Other map assets

`tools/conch.py` generates `src/conch_mesh.inc` from the spiral, rib and lip profiles. The mesh uses compact coordinates and vertex colors. Its pickup follows the same hand joint as the other field finds. `tools/house_art.py` supplies the seven facade pages for `make facades`.

The 69 interiors through Kinnow share 147 texture regions across 8,240 movement tiles. A normal build packs the three CI4 atlases from `art/indoors.ci4` into `build/indoors.atl`. Each atlas uses 14,784 bytes when loaded. The 1,056-byte wood page lives in the program so all three atlases still fit beside the battle models. Edit the material patterns in `tools/world/room_finishes.py` and their scale and placement in `src/flooring.inc`. `tools/world/kinnow_rooms.py` adds furniture, people and exit links for the three empty source maps and the new Mail Store.

For a deliberate room reimport, work in a separate copy and run `tools/indoors.py` followed by `tools/residents.py`, each with the GBC source directory. Review the differences before copying any changes back. Even with `--no-previews`, the indoor importer replaces `src/indoors.c` and the room art. The resident importer replaces the resident and outfit tables. Regenerate the distant trainer models with `tools/coaches.py` after changing outdoor outfits.

The barn, abandoned house, Curio Shop, Pokémon Centers and Marts also use room-wide floor art. Make runs `tools/room_floors.py` to produce `filesystem/floors.ci4`. It paints each 180 × 180 surface in room coordinates and splits it into nine 64 × 64 pages with a two-texel border on each edge. The overlap keeps filtering continuous across all nine quads. Seven finishes share a cache that holds one room at a time. Buying the Pikachu bed replaces only the southeast page, revealing the clean carpet.

For the individual checks, see [cartridge tests](../tests/README.md). Physical console performance and link play remain unverified.
