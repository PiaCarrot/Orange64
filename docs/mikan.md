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
| Mikan Island | The shop and Pokémon Center face the town square. Walk west to the ranch, north to the thicket or cross the long bridge to the Gym. The Route 53 gate has two accessible floors. Travel beyond the gate is outside this build. |
| Mikan Ranch and Mikan Thicket | Visit the barn, look for a hidden item, stop at the houses and follow the bamboo trails. Keep an open party slot for gifts. |

Both floors of the route gates display their number next to the stairs. On Route 52 the reception desk is on the right, just past the planter.

## The bamboo path

As Orange enters the overgrowth on the Mikan approach, the camera rises to a fixed overhead view. Use the gaps in the bamboo to trace a route under the canopy. The normal camera returns when you enter Mikan Thicket or turn back out of the passage.

## The blue conch

The blue conch is a small 3D field model. Watch for its blue spiral in the sand.

Pick up the **Shell Box** at the sparkle in the sand south of Ivy Research. There are four conches among the Sea Map’s 76 field finds. One lies on the west side of Valencia. Two more are on Route 49 North and Route 52. The last is buried at the Shell Box site. Press A to use Dig there, then A again to collect it after it lands. A failed pickup leaves the find available.

### Try it with the rental team

1. Press **R → Up → A** at the title. Leave the team unchanged and press **A** to dismiss the Field trial message.
2. On Route 49, press **Start → Up → A** to travel to Valencia. Press **Z** outside Orange’s house to face the camera north.
3. Go left to the road, then down along the river. Cross the wooden bridge to the right. Pass the fisherman and take the narrow path south between the trees.
4. Press **A** to cut the sapling. Continue down to the beach, skirt the bushes on their right and cross the shallows going east. Stay near the water until **A Dig** appears.
5. Press **A**, choose **Yes** and advance the message about Charizard. Wait for the shell to land, then press **A** when **Take** appears.

The trial includes the Shell Box, TM28 and HM09. If you change your team, bring a Pokémon that knows Dig or can use TM28. To end the trial, press **Start → Z** to open the PC and **C-down → A** to return to Practice. Trial progress is temporary. The regular Z field start has its own supplies.

### Where the Shell Box comes from

The GBC source has the buried shell at Valencia tile (26, 32). I kept the N64 prototype’s Shell Box pickup at the same spot because this stretch of the source has no event that awards the box. After the box is collected, the buried shell becomes available. Its progress bit is separate so a returning player can still collect it. Dig and Rock Climb normally come from later parts of the adventure.

## The Coral-Eye Badge

The raised bridge leads to the hot spring bathhouse. Senta is inside. Beyond the baths, the Gym arena has water, stone platforms and waterfalls. Before the first send-out, Cissy’s challenge waits for a button press.

Follow the gold arrows over the stones. They show the direction a jump can take. Use the returns at the pool’s edge and battle the trainers as you go. Defeat Cissy to earn the badge. If the TM pocket is full, clear a slot and speak to her again for Scald. Talk to Senta by the entrance after the win, then visit Cissy’s house. In target practice, aim with the stick or D-pad, press A to shoot and press Start to finish early.

**Challenge Mode** is off initially. Open the PC with Start then Z outdoors, or Z indoors. Press Up from the first entry, then A to switch modes. Trainer teams have perfect IVs with Challenge on. Cross and Cissy also use stronger teams. Their story battles are singles. For doubles, choose Battle Practice from the title. The Center link rooms are offline.

Use **Start → L** outdoors or **Z → L** indoors and confirm to save. New progress can switch an older cartridge save to version 2. See [the save guide](saves.md) before downgrading.

## Rebuilding map data

A normal `make -j6 check` uses the included assets. The following commands are for work on the map sources. Use a separate build directory or keep a copy of the packed assets before editing them. The nine additional fields and the 34 source interiors use the local IslandWalker checkout at `dc2ab13c3a1f7d349097b45c83136dbdfd1a9dcd`. The Blimp Hangar and its terminal are N64 additions. The first district keeps the Valencia layout and 48-unit extension.

The importer reads original movement quadrants, blocks, events, warp indices and text. The six districts reuse one active 228 × 216 grid. Each movement tile spans two N64 field units. The selected Sea Map sheet follows the menu cursor independently of the currently loaded district. The binoculars use the field renderer with a different camera and restore the active district when the conversation ends.

Run these checks from the project root under Linux or WSL. Set `SOURCE` to your local GBC project. The source checks read the project without changing it.

```sh
SOURCE="$HOME/IslandWalker"
for tool in archipelago island_text residents indoors; do
    python3 -B "tools/$tool.py" "$SOURCE" --check || exit 1
done
for tool in house_art bamboo sea_chart pack_shores coaches conch; do
    python3 -B "tools/$tool.py" --check || exit 1
done
```

Omit `--check` for an intentional change. After editing terrain or collision, regenerate the grids with the host compiler. Use a Python environment with NumPy for the ground baker. The checked build used Python 3.12 and NumPy 1.26.4 for this step. With WSL, `python.exe` from the working tree can supply those packages for the baking commands.

```sh
mkdir -p build/survey
cc -O2 -std=c11 -Wall -Wextra -Werror -Isrc tools/field.c src/world.c src/island_time.c -lm -o build/field
for id in 0 4 7 8 11 12; do
    build/field "build/survey/d$id.dat" "$id" || exit 1
done
cp build/survey/d0.dat build/field.dat
python3 -B tools/sea_chart.py
python3 -B tools/bake_ground.py
make terrain
for bank in 1 2 3 4 5; do
    python3 -B tools/bake_ground.py --shore "$bank" || exit 1
done
python3 -B tools/pack_shores.py
make -j6 check
```

`tools/conch.py` generates `src/conch_mesh.inc` from the spiral, rib and lip profiles. The mesh uses compact coordinates and vertex colors. Its pickup follows the same hand joint as the other field finds. `tools/house_art.py` supplies the four facade pages for `make facades`. `tools/indoors.py` emits the room map and paired 4-bit atlases. The 35 interiors share 111 texture regions across 3,440 movement tiles. `tools/residents.py` assigns the source objects to outfits. `tools/coaches.py` packs the outfits and their geometry.

For the individual checks, see [cartridge tests](../tests/README.md). Physical console performance and link play remain unverified.
