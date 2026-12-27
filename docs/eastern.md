# From Pinkan to Moro

The story route continues east from [Pinkan Island](pinkan.md). Bring a team that can Surf and Cut. You can get to Moro without Dive, Whirlpool, Fly or a skateboard in your bag.

## Quick visits

Press **Z** at the title for Field Test, then choose **Start → Sea Map** outside. Start each shortcut on Valencia Island, move the Sea Map cursor as shown, and press **A**.

| Destination | From Valencia | What to try |
| --- | --- | --- |
| Grapefruit Cluster | Left seven times | Visit the orchard and follow the rails between the islands. |
| Navel Island | Left six times | Meet Danny, watch for breath in the cold and climb the mountain. |
| Moro Island | Left five times | Walk from the gate to the museum steps. |
| Mt. Navel 1F | Up four times | Look through the ice for the trapped Poké Ball and Slowpoke. |
| Navel Gym | Up once | Test the switches and climbing lanes. |

A Sea Map jump skips the walk. For the full sequence with the encounters in order, start at Pinkan. Fly still checks the places Orange has visited.

## The crossing

1. **Route 56 West and Fukuhara.** Surf east to Fukuhara No. 4. There’s a Pokémon Center by the mountain. Enter 1F and follow the passage to Tracey. He heals your party after the battle and tells you where to meet him.
2. **Route 56 East.** Leave Fukuhara through the east passage. Surf to the north gate and follow the path into Kinnow.
3. **Kinnow and Route 57.** The city has a Pokémon Center, a Poké Mart, a skateboard shop and a mail store. Follow the street southeast to see the Showboat at the concrete pier. The east gate takes you to Route 57. Visit Ovale to the north or continue to the Grapefruit Cluster.
4. **Grapefruit Cluster.** Cut the tree on the northern path to Route 58. The route east leads into the snow at the Navel gate. Return to the cluster for the rails toward Route 59. You can borrow a skateboard at the rails.
5. **Route 59 and Moro.** Take the southern gate into town. The playable area ends at the town exterior. The museum, houses and shops have façades. The gate and signs work. The source has no interior events for the other doors yet.

The branch to Route 57 North and Cleopatra Island is closed while those maps are unfinished.

## Danny’s challenge

Talk to Danny outside the cave. The climb goes through 1F, down to B1F, back to a different section of 1F and up to 2F. Watch for Cross before the summit exit.

- **Ice** · The camera lines up with the lanes. Tap the D-pad or push the stick in one direction. Orange keeps sliding along that axis until she hits an obstacle or reaches ordinary ground. Choose the next direction when she stops. Some gaps on 2F drop her to the floor below.
- **Snow** · Walk or run across eastern Route 58 and Navel Island. The trail follows your turns and fills in over a few seconds. Watch Danny’s footsteps when he heads for the Gym.
- **Cold** · Stand still for a few seconds on Navel Island or inside Mt. Navel. Orange folds her arms and shivers. Walking or talking breaks the pose. People breathe out little clouds, including in the caves.
- **Summit** · Speak to Danny for HM09, Rock Climb. His introduction opens the Gym and the cable car. Ask at the counter inside either station for the ride back.
- **Gym** · Each switch swaps two colors. If exactly one of its colors is active, pressing **A** exchanges the available climbing lanes. A switch with both colors active or both inactive stays locked. Use Rock Climb on the exposed lanes. Beat Danny for the Sea Ruby Badge and TM Avalanche. If the TM pocket was full, make room and speak to him again. The Gym has its own return lift.

## Optional stops

- Search Fukuhara B3F for the Old Amber. Taking it changes the wild encounters under the Blood Moon. With Celebi in your party, investigate the clearing on 2F for a trip into the past. Save before the level 70 encounter there. Run is blocked. A Poké Doll gets you back to the present and marks the trip complete.
- In Field Test, try [Dive](field-travel.md) on Route 56 West. There are five underwater finds. A second reef connects the Grapefruit Cluster and Route 58. In a reef battle press **R** to focus on Orange, then hold **L** and move the stick to watch her tread water.
- Rangi’s upper station appearance still requires 20 Mysterious Shells. The current story has fewer than 20 available, so this event is covered by a test save.

## Source and tests

The 24 eastern field maps share ten terrain banks. The 11 rooms from Fukuhara through Route 59 and the four Kinnow stores use the same interior system. The [collision audit and rebuild commands](route-collision.md) cover the source tiles, ledges, route joins and terrain. Three deliberate placement corrections keep the new pickups and dive exits usable. The Rare Candy on Fukuhara B2F is on the accessible ledge at (17, 19). One cell opens the enclosed Brine trench. The western Route 56 surf tiles without a valid underwater landing stay on the surface.

| Work | Where to start |
| --- | --- |
| Field layout, warps, events and ice details | [archipelago.py](../tools/archipelago.py) and [shore.inc](../src/shore.inc) |
| Dialogue, story actions and saved events | [island_text.py](../tools/island_text.py), [eastern.inc](../src/eastern.inc) and [save format](saves.md) |
| Terrain, mountain walls and ice | [east_surface.py](../tools/world/east_surface.py), [mountain_walls.inc](../src/mountain_walls.inc), [ice_mirror.inc](../src/ice_mirror.inc) and [mountain_walk.inc](../src/mountain_walk.inc) |
| Summit and Gym | [navel_ropeway.inc](../src/navel_ropeway.inc), [navel_gym.inc](../src/navel_gym.inc) and [navel_gym_stage.inc](../src/navel_gym_stage.inc) |

Run `make check` for the host tests. Set `ROUTE_SOURCE` to your IslandWalker checkout to compare the route tiles directly with that checkout. To repeat just the three eastern drivers, run these commands from the project directory.

```sh
make -j6 build/test_eastern build/test_eastern_paths build/test_navel_gym
build/test_eastern
build/test_eastern_paths
build/test_navel_gym
```

The [path replay](../tests/eastern_paths.c) walks from Pinkan to Moro and back, checking objects, pickups and trainers along the route. It marks ordinary trainers defeated after checking their interactions. The [story driver](../tests/eastern.c) handles the event battles, ice, rails, footprints and cold idle. The [Gym driver](../tests/navel_gym.c) checks the switches, Danny’s battle, the badge presentation and the reward retry. See the [emulator tests](../tests/README.md) for the FlashRAM restart checks.
