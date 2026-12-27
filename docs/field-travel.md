# Riding, flying and diving

## Try the three rides

Choose **Z** at the title for Field Test. The party includes partner Lapras and Pidgeot. Pidgeot holds Pidgeotite. The Bag includes the Mega Charm, Bamboo Rod, Skateboard, Cut, Surf, Fly, Dive, Rock Climb, Strength, Rock Smash, Whirlpool and Waterfall. Use **Start → C-up** for the party. Select a member with **A**, open **Field**, choose a move and advance the message with **A**. The party menu lets you choose the rider even when another member can use the same move.

To try a different team without writing a save, press **R** at the title and edit **My team** in Battle Practice. Select **Field trial** in the lobby. The trial copies your rentals and starts on Route 49. Press **Start → Z** outside, then **C-down → A** from the PC home screen to leave. Changes to the field party, Bag and PC disappear.

In the story, follow [Tracey’s quest in Tangelo](mikan.md) for Lapras and Surf. **Fly and Dive are test features** in this part of the game. Danny gives you Rock Climb after the ascent of Mt. Navel. You can reach Moro without Fly, Dive or your own board.

## Field partners

Face a cuttable tree, a breakable rock, a boulder or a climbing wall and press **A** at the prompt. The Pokémon helping Orange appears beside the obstacle. Watch the tree or rock at contact, follow the partner up the wall, or step behind the boulder for another push. Cut, Strength and Rock Climb require the matching HM. The first Pokémon that knows the move takes the lead. If none know it, the first compatible Pokémon helps. Rock Smash also works if a party member knows the move but you lack the HM. Eggs are skipped.

## At the shore

Face deep water and press **A** at the Surf prompt. A compatible member and the HM suffice. A member that knows the move can use it with the HM too. Eggs cannot be chosen. If a field object is in reach it takes priority over the water prompt. Keep moving to ride over shallow sandbars. Stop in the shallows for a quarter second to hop off, or ride straight onto the beach. Dive is available on the marked dark patches with a corresponding underwater area.

- Orange sits at the front of Lapras’s shell and holds its neck. Some smaller or narrow swimmers tow her through the water. The speed bonus uses the species’ base Speed and caps at 48%.
- Pikachu and partner Eevee ride up front on a shared board. Gholdengo uses a longer coin board. Surf keeps the music of the current area.
- Use the Skateboard from the Bag on a dry, open path. Descents build speed and climbing slows the board. Press **Start → Sea Map**, then **C-right** to cycle through Skateboard, local music and mute. Stop and press **B** to step off, or use the item again. On Pinkan, press **A** at the rail to use your board or borrow one. Hold the direction of travel and press **B** for the gap. [The route guide](pinkan.md) explains the loan.

## In the air or underwater

| Control | Action |
| --- | --- |
| Stick or D-pad | Forward, reverse, turn left or right |
| R / Z | Rise / descend |
| Hold B | Boost |
| C-left / C-right | Look around without steering |
| C-up / C-down | Tilt the camera |
| Hold L | See the rider from the front in flight or from the side underwater |
| Hold L and C-up underwater | Move in for a close-up |
| Start | Offer a return to the point of departure |
| A / B in that prompt | Return / stay |

The compass keeps north at the red mark. The white needle follows the direction of travel. Let go of the camera buttons to return to the chase view.

### Fly

Fly starts facing north and plays *Soaring*. Press **A** when **Land** appears to touch down near the indicated destination. There are 33 regular landing sites, including the Grapefruit Cluster, Navel and Moro. You must visit a place first, even in Field Test. Flying over the marker never unlocks it. Caves have no landing points. The four hidden landings are the only exceptions. Larger partners carry Orange, smaller fliers use a handhold or a suspended glider, and Doduo kicks to stay aloft. Pikachu, partner Eevee and a Smeargle that has sketched Fly use balloons.

To Mega Evolve in flight, turn Mega Evolution on, carry the Mega Charm and give your flier its matching stone. Push forward and hold **B** for about a fifth of a second. At full tilt the top speed rises from 24 field units per second to 43 with a normal boost and 82 with Mega Evolution. Let go to slow down and revert. The party record and the next battle’s Mega Evolution stay available. Field Test starts ready. In **Battle Practice**, enable Mega and edit your rental team before starting Field trial.

Find four Sky Oranges by air. Look behind the Blimp Hangar for Hangar Cove and above the trees near Tangelo Jungle for Canopy Grove. Follow the southwest shore to Sunburst Strand or head toward the cliffs at Pinkan Bluff. Press **A** to land, walk to the orange and press **A** again. Return to your partner to take off. Each one counts once. Land in an ordinary area and save to keep the finds in Field Test. The rental trial stays temporary. The fifth Sky Orange is on [Pinkan’s Sea loop](pinkan.md).

### Dive

In Field Test or a rental trial, Surf to a marked patch on **Route 55, Crystal Cave B2F, Route 56 West, Grapefruit Cluster or Route 58**. Press **A** at the Dive prompt or choose **Field → Dive** from the party. Both controls check for a matching underwater entrance. Route 56 West has some dark surface water without an exit below. Keep surfing until Dive appears.

Dive on Route 56 West to look for five finds. Check both the visible objects and the seabed. The reef beneath Grapefruit Cluster connects to Route 58 on its north side. On the surface, face a whirlpool and press **A** with HM05 and a suitable party member for a shortcut.

Look for pale turquoise on the compass. Swim into the light and hold **R** to surface. Outside those openings you can ascend to about three metres below the surface. Hold **Z** to descend toward the sand. Green kelp on Route 55 can hide wild Pokémon when you swim low.

Hold **L + C-up** underwater to see Orange puff out her cheeks. Watch for four little bubbles as she lets out a breath. Release the camera buttons to see the reef again. Look for Luvdisc during the day and Finneon at night.

Follow the amber passage marker to swim between Route 55 and Crystal Cave. Surfacing in the other map moves you to its corresponding pool. Press **Start** and confirm **Return** to go back to your original entry point. In Field Test you can save after surfacing.

## How the views fit in memory

`src/ride.inc` selects a party slot. `src/expeditions.inc` keeps the local camera and movement state separate from the saved field position. `src/airways.h` supplies landing coordinates, and `src/reef.h` locates the underwater rocks. `src/saddle.inc` and `src/riding.inc` set model height, contact points and hand placement. Surfaces and poses draw through the normal N64 renderer.

The Fly map uses the cartridge’s color and elevation data. Each 16-unit square carries a 32 × 32 indexed texture, 25 height and lighting samples and a list of trees and buildings. Steep pages have a 256-byte extension with 56 more samples and placement data for rock outcrops, clifftop foliage and the Sunburst market. Low flights gain altitude smoothly above the ridges. Millsweet shares the field waterfall, spray and pool textures. Up to 64 squares occupy the borrowed terrain memory. Fly uses simplified scenery at distance. The Expansion Pak enables detailed nearby building models. Landing restores the normal collision and event data. Dive reuses terrain memory for the sand and draws the caustics with the same vertex positions. Both views release their borrowed space before the field is revealed.

Route 49 North shares its west crossing with Tangelo Island and its north channel with Route 51. Route 54 shares the road into Mandarin North. At each open crossing both banks keep their own texture windows. The two sides of the Mandarin approach build their cliff and understory geometry once on entry to the region, then exchange the cached geometry at the district line.

`make check` runs `tests/rides.c` and validates the packed flight and water data. The ride tests cover party changes, HM restrictions, Mega boost and recovery, visited and locked landings, 140 launch cells and 322 reef exits, collecting all five oranges, reloading and returning from a rental trip. [Emulator checks](../tests/README.md) describe the separate controller replays. You can also [generate an offline gallery](../tests/README.md#field-ride-gallery) with three views of every ride.
