# Riding, flying and diving

## Try the three rides

Choose **Z** at the title for Field Test. The party includes partner Lapras and Pidgeot. The Bag holds Surf, Fly, Dive and the Skateboard. Use **Start → C-up** for the party. Select a member with **A**, choose a field move and advance the message with **A**. The party menu lets you choose the rider even when another member can use the same move.

To try a different team without writing a save, press **R** at the title and edit **My team** in Battle Practice. Select **Field trial** in the lobby. The trial copies your rentals and starts on Route 49. Press **Start → Z** outside, then **C-down → A** from the PC home screen to leave. Changes to the field party, Bag and PC disappear.

In the story, follow [Tracey’s quest in Tangelo](mikan.md) for Lapras and Surf. **Fly and Dive are test features** in this part of the game. Starting a story preserves the original order of HM rewards.

## At the shore

Face deep water and press **A** at the Surf prompt. A compatible member and the HM suffice. A member that knows the move can use it with the HM too. Eggs cannot be chosen. If a field object is in reach it takes priority over the water prompt. Keep moving to ride over shallow sandbars. Stop in the shallows for a quarter second to hop off, or ride straight onto the beach. Dive is available only in deep water.

- Orange sits at the front of Lapras’s shell and holds its neck. Some smaller or narrow swimmers tow her through the water. The speed bonus uses the species’ base Speed and caps at 48%.
- Pikachu and partner Eevee ride up front on a shared board. Gholdengo uses a longer coin board. Surf keeps the music of the current area.
- Use the Skateboard from the Bag on a dry, open path. Stop and press **B** to step off, or use the item again.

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

Fly starts facing north and plays *Soaring*. Press **A** when **Land** appears to touch down near the indicated destination. All twelve outdoor areas through Mikan have landing points. There is no landing inside Altering Cave. Larger partners carry Orange, smaller fliers use a handhold or a suspended glider, and Doduo kicks to stay aloft. Pikachu and partner Eevee use balloons.

Two places can only be reached by air. Look over the sea behind the Blimp Hangar and for a gap in the canopy near Tangelo Jungle. Land, walk to the orange and press **A**. Return to your partner and press **A** to take off. Each orange counts once. Land in an ordinary area and save to keep the finds in Field Test. The rental trial stays temporary.

### Dive

Surf out into unobstructed water. Press **A** at the Dive prompt or choose Dive from the party. The local reef has a shaft of light below the entry point and can have up to two more above reachable water. Swim into a beam and hold **R** to surface at that location. Dark water stops the ascent about three metres below the surface. The seabed limits the descent. The ride uses the *Dive* arrangement until you surface.

Hold **L + C-up** underwater to see Orange puff out her cheeks. Watch for four little bubbles as she lets out a breath. Release the camera buttons to see the reef again. Look for Luvdisc during the day and Finneon at night.

This reef tests swimming before the story reaches a dedicated Dive map. The sand, rocks and corals are generated locally. Alternate openings are checked against the active surface map. No sea floor is saved. Use the return prompt to get back to the original water tile even if the light is out of view.

## How the views fit in memory

`src/ride.inc` selects a party slot. `src/expeditions.inc` keeps the local camera and movement state separate from the saved field position. `src/airways.h` supplies landing coordinates, and `src/reef.h` locates the underwater rocks. `src/saddle.inc` and `src/riding.inc` set model height, contact points and hand placement. Surfaces and poses draw through the normal N64 renderer.

The Fly map uses the cartridge’s color and elevation data. Each 16-unit square packs a 32 × 32 indexed texture, 25 height and lighting samples and a small list of trees and buildings. Up to 64 squares occupy the borrowed terrain memory. Fly uses simplified scenery at distance. The Expansion Pak enables detailed nearby building models. Landing restores the normal collision and event data. Dive reuses terrain memory for the sand and draws the caustics with the same vertex positions. Both views release their borrowed space before the field is revealed.

On Route 49 North the west approach leads to Tangelo Island and the north channel leads to Route 51. With 4 MiB, the two districts keep separate indices into the same sixteen near texture slots. After the current view claims its pages, the next bank can load one texture into an unused slot per frame. Rooms, battle models and effects invalidate the actual slots they occupy. With 8 MiB, each bank has its own texture window. The renderer can also retain the treeline, reef geometry and the nearby Marill across a turn. A cold approach may still take longer than a regular gameplay frame.

`make check` runs `tests/rides.c` and validates the packed flight and water data. The ride tests cover party changes, HM restrictions, landing and resurfacing, collecting both oranges, reloading and returning from a rental trip. [Emulator checks](../tests/README.md) describe the separate controller replays.
