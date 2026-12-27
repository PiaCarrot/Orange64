# Cartridge checks

For a quick test on Linux or WSL, run `make -j6 check-practice` to play through the Battle Practice menus and print the wild lineups. Run `make -j6 rules` for all gameplay checks or `make check-cries` for the source recordings and audio mixer. These commands use GNU Make, a native C compiler and Python 3. The audio check also uses FFmpeg. Each command works on a fresh checkout before installing the N64 SDK.

Run `./Build.ps1` in PowerShell or `make -j6 check` in WSL. This verifies the cartridge size, region, RTC and FlashRAM flags, linked art, two levels of ground detail, 42 reachable interactions in the original district and 91 MIDI tracks. The host tests cover the clock, controls, movement, story, party format, storage, inventory, encounters, battle rules, battle presentation, progression and rewards. `make -j6 rules` runs the RPG tests separately. These commands need no emulator.

## Checking a content change

Run `make budget` for the current ROM and [growth limits](../docs/rom-compression.md#planning-new-content). For a focused check, `make route-test` walks the imported collision data, `make check-chart` regenerates Sea Map sheets in memory and `make check-rigs` verifies the creature bank round trip. The full rig test needs NumPy. Run `make check-cries check-pages check-sounds check-text` to verify the voice, texture, effect and dialogue streams.

After building the regular game, `make -j4 -f tests/stream_bench.mk StreamBench.z64` builds the comparison cartridge. With the test core configured, run `IW_DRAM=8 /usr/bin/python3 -B tests/stream_bench.py` for console-side integrity and timing. The benchmark includes raw fixtures, so keep its ROM out of the size comparison.

### Room for new areas

Run `make check-growth` for the world limits, save layout, cartridge planner and wide Fly map. This covers shared landmark names, independent visits, 251 areas, 128 districts, 516 ordinary trainers, the original order of save entries and the commit page. The wider Fly grid streams through a pipe, keeping a single copy of the current atlas on disk.

For the optional GBC comparison use `make check-landmarks GBC_SOURCE=/path/to/IslandWalker`. It compares every imported field map against that checkout. The separate source is unnecessary for normal builds. See [location and travel rules](../docs/rom-compression.md#locations-visits-and-travel).

Run the isolated 64 MiB PI and DragonFS probe with the test core installed.

```sh
make -j2 -f tests/rom_window.mk CartWindow.z64 CartWindowRMG.z64
/usr/bin/python3 -B tests/rom_window.py 64
```

To test a frontend that supports a larger file, use `/usr/bin/python3 -B tests/rom_window.py 128 --rmg --export build/Window128.z64` and load the exported diagnostic there. The local ParaLLEl core rejects 128 MiB before the probe begins. `make rmg128` builds a separate copy of the game for extended RMG testing. The larger target is excluded from the standard playtest package.

## Map editor

Run `make check-editor` with Python 3.8 or newer. The standard library suite loads every supported map and room, checks the source patches, exercises the loopback API, and verifies backup and rollback behavior on temporary files. The [bake guide](../tools/map_editor/BAKING.md) includes a non-writing check for generated scenery.

## Transfer Pak

The [RMG setup](../release/RMG.txt) uses `make -j6 rmg`. The compatibility build keeps the same game and FlashRAM layout. Its private SDK objects adapt uncached PI access, interrupt handling, RSP queue completion and depth clears for RMG 0.9.2. The build reads the pinned SDK source from `.sdk/rdk` or `RDK_SRC` and writes adaptations only under `build/`. Keep this ROM off real hardware.

For an integration check, use throwaway copies of both saves. Trade boxed members carrying two different items, exit cleanly and select Continue after restarting. Verify both names, trainers, held items and neighbors. With a separate pair of files, copy a noncontiguous box to an empty destination and compare the entire 65,536-byte GBC save with its original. The test on Windows used the RMG 0.9.2 core, its media loader and input and audio plugins, paraLLEl video and RSP, scripted key events and a silent audio device. The host driver suite below also exercises failures.

Run `make -j4 build/test_transfer build/test_transfer_device build/test_gbc_cart` and run each binary from the checkout root. The tests use disposable in-memory saves. For the [controller replay](../docs/transfer-pak.md), build the isolated test cartridge and launch the following commands under WSL.

```sh
make -j4 all build/expedition
make -j4 -f tests/transfer.mk
IW_SAVE_TEST=build/pak-test /usr/bin/python3 -B tests/cart_restart.py --transfer
IW_SAVE_TEST=build/boutique-story /usr/bin/python3 -B tests/cart_restart.py --boutique
```

The first replay checks the ordinary game with no Pak, then trades and copies a box using a synthetic Game Boy cartridge built into `TransferTest.z64`. Keep this fixture out of playtest packages. The second buys Rocket Black from the Kinnow storefront and changes back to Classic across two power cycles.

## Citrus Boutique

`Boutique.z64` is a separate 64 MiB test cartridge titled **IW64 Citrus Boutique**. It opens straight into the fitting room. The regular game uses the Kinnow tower entrance and your saved wardrobe. The test cartridge has no save chip or real-time clock. Each boot starts with the Classic outfit and 8,500 in the test wallet.

Run the first command for a native shopping and wardrobe test. The second builds the cartridge and checks its header, size and startup memory. The final two commands use the ParaLLEl setup to check the 8 MiB shop and the 4 MiB Expansion Pak notice. Both replays verify that the emulator’s FlashRAM stays unchanged.

```sh
make -f tests/boutique.mk boutique-test
make -j6 -f tests/boutique.mk boutique-check
IW_DRAM=8 IW_REPLAY_DIR=build/boutique-view /usr/bin/python3 -B tests/boutique_view.py
IW_ROM=Boutique.z64 timeout 45 /usr/bin/python3 -B tests/expansion_notice.py
```

Use **Up/Down** to browse the ten outfits, **L/R** to turn Orange and **Start** for a larger view. Press **A** to see the price, **A** again to buy, then **A** to wear the outfit or **B** to keep it for later. Press **Z** to switch between the shop and your wardrobe. On an owned outfit, **A** equips it. On the outfit Orange is wearing, **A** changes her pose.

Rocket Black and Rocket White each have a tied bandana and share a pair of alternate eye textures. Turn Orange to check the knot from behind. Wait for a blink, then switch to a different outfit to check that her usual eyes return. To rebuild the four mesh distances and the outfit bank, run `python3 -B tools/boutique_models.py`. Add `--check` to compare without writing.

Press **B** to cancel a prompt or return to the list. From the list, **B** leaves the shop and shows the equipped outfit. On that screen, **Z** refills the test wallet and **A** reopens the shop. Purchases last until the cartridge restarts.

## Through Pinkan

See the [Mikan](../docs/mikan.md) and [Pinkan](../docs/pinkan.md) guides for the story and controls. The walking test checks 379 field interactions, return paths, rail gaps, real Surf approaches after Tangelo and the submerged passages. It uses controlled teams and suppresses random encounters. The story fixtures separately check the battle outcomes and rewards.

For gameplay use the **8 MiB Expansion Pak** setting. The 4 MiB boot displays the expansion instructions and stops before a save can load. The 4 MiB frame rates and memory readings below are historical measurements from earlier builds.

Run `timeout 45 /usr/bin/python3 -B tests/expansion_notice.py` on a ParaLLEl test setup to verify the 4 MiB request screen. Repeat with `IW_ROM=IslandWalker64-Hardware.z64` for the hardware test build. The timeout also catches a boot that stalls before returning a frame. The test confirms that input leaves the notice visible and that the emulated FlashRAM is unchanged.

The host checks cover all three games, including retries and temporary parties. For a closer look, run the game at the title and press L. For a controller replay with a disposable story file, the two fixtures below start at the Route 53 pier and at Crystal Onix after Brock.

```sh
make -j6 IslandWalker64.z64 build/expedition
export IW_DRAM=8
IW_TIME=46800 /usr/bin/python3 -B tests/expedition.py dock "shore 13 84.5 96.5 -1.57 1.57 .34 7" 48 16 12,0 34 8,0 12 20 14,4 14,4 14,4 25
IW_TIME=46800 /usr/bin/python3 -B tests/expedition.py lake "shore 20 182.4 55.5 3.14 0 .39 7.2" 48 18,4 18,4 18,4 18 9,0 33 9,0 13 18 14,4 14,4 14,4 14,4 13,4 13,4 10,4 10,4 10,4 10,4 17,4 9 9,0 65 9,0 36 9,0 27 9,0 29 12,0 22 17 17 24 24 24,0 21 12 13 22 26 18 22 33 28 24 18
```

The `pond` replay holds on the Millsweet selector, enters a temporary game, casts, then alternates reeling and easing off. Run the frame counter from a fresh boot. The 360-refresh preview and the 420-refresh aim are steady camera checks. Look for a two-refresh interval at 30 fps. Check the initial school load and the selector change separately. Which fish bites can vary.

```sh
make -j6 -f tests/frames.mk Frames.z64
IW_DRAM=8 IW_CSV=build/pond.csv /usr/bin/python3 -B tests/pace.py pond
```

To inspect the markings, the `jumpdex` fixture starts on the Millsweet bank with all 32 patterns recorded. The following replay opens the Jump Dex and turns the fish. The host test also checks the two mask palettes, Calico Or/Gold, transparency, and the texture pages skipped during load.

```sh
IW_DRAM=8 IW_TIME=46800 /usr/bin/python3 -B tests/expedition.py jump jumpdex 32 12,3 32 10,12 20 10,4 18 10,0 23 12,23 18 9,5 17
```

The Route 49 North crossing test covers travel west to Tangelo Island and north to Route 51. In `tests/walk.c`, `test_straits` checks both directions at all 52 open positions on the west edge and 40 on the north edge. Walk, dash and two rotated stick approaches at 8, 20, 30 and 60 Hz give 2,944 crossings. The test checks speed on the crossing frame and follows the camera through the next tick.

To replay the two round trips on the regular ROM with disposable saves, run these commands in the same emulator environment as the other expeditions.

```sh
make build/expedition IslandWalker64.z64
IW_DRAM=8 IW_TIME=46800 /usr/bin/python3 -B tests/expedition.py Tangelo "ride 2 51.5 29.5 -1.570796 1.570796 .16 7.55 419" 26 16,1,4 16,1,4 18,1,4 22,1,4 23 40 16,1,5 22,1,5 18,1,5 18,1,5 16 65
IW_DRAM=8 IW_TIME=46800 /usr/bin/python3 -B tests/expedition.py Route51 "ride 2 82.5 3.5 3.141593 0 .16 7.55 419" 26 16,1,4 16,1,4 18,1,4 17,1,4 27 40 16,1,5 22,1,5 18,1,5 12,1,5 20 66
```

For a timed reversal test, run the following in the same environment.

```sh
make -j6 -f tests/frames.mk Frames.z64 build/expedition
/usr/bin/python3 -B tests/sea_crossings.py
```

The test turns away once near each boundary, crosses and returns twice, and checks the map coordinates at every change. The short and long approaches exercise texture replacement when the player changes direction. The Mandarin run adds the open shore on Route 54 and checks for an audio queue underrun. Timing traces in `build/sea-crossings` use the emulator’s VI counter. They report crossing work separately from the steady camera measurements. A displayed frame can include work that started during the previous refresh.

To replay the walk to the conch from a clean boot, use the regular ROM, the isolated emulator described below and ffmpeg. The `conch` route in `tests/play.txt` uses the default Field trial team and the Sea Map. It finishes when Orange puts the conch in her Shell Box. The video, game sound and 40 native frames go to `build/conch/`.

```sh
IW_TIME=13:00:00 IW_DRAM=8 /usr/bin/python3 -B tests/record.py conch
```

For a controller replay starting at a particular story event, build the small host program that writes isolated saves. The emulator consumes them from `build/expeditions`. Add `IW_FILM=1` with ffmpeg installed to record the game sound and pictures. Each group gives the number of NTSC refreshes followed by any held libretro button IDs.

```sh
make -j6 check build/expedition
IW_DRAM=8 /usr/bin/python3 -B tests/expedition.py conch dig 64 10,0 28 9,0 46 9,0 54 12 12 24 12,0 19 16 15 19 92
IW_DRAM=8 /usr/bin/python3 -B tests/expedition.py senta gym 31 30,4 43 8,0 135
IW_DRAM=8 /usr/bin/python3 -B tests/expedition.py lookout "room 8 19 4 4 3.14" 48 8,0 121 9,1 50 24,5 28
```

The Sea Map test draws 106 views, including all 51 destinations in story mode and Field Test. The room sweep holds each of 204 views for six frames. It checks repeated visits across texture bank changes, the floor under both lab exits, seams around doors and stairs, unmarked rugs and Gym stones, and the edge of the Gym in conversations. It covers the three offline link rooms, two conversation angles with Professor Quackenpoker (views 173 and 174) and all four shops and services in Kinnow City (views 175 through 197). Views 198 through 200 check that the clean carpet appears only after the Pikachu bed sells and that the original carpet returns when the shop resets. The field sweep records the same 92 views by day and by night across 51 areas in twenty districts. The sight test renders the same instant twice at 4,183 floor positions in 69 rooms, including 155 seated positions. The second draw restores Orange while keeping her shadow, the other actors and the whole room unchanged. A difference of fewer than 120 pixels flags possible obstruction. The six gate approaches and all eight Kinnow exit tiles need at least 400 pixels. The test covers the static layout at 13:00. A positive result does not guarantee that every movement or camera transition is unobstructed.

To distinguish a scene change from a sustained slowdown, follow a single location in `pace.py`. This example loads the ranch at 23:00 with six party members and all 600 PC slots filled. Read the last 320 refreshes separately from the initial load.

```sh
make -j6 -f tests/room_view.mk RoomView.z64
IW_DRAM=8 /usr/bin/python3 -B tests/room_view.py
make -j6 -f tests/shores.mk Shores.z64
IW_DRAM=8 /usr/bin/python3 -B tests/shores.py
make -j6 -f tests/room_sight.mk Sight.z64
IW_DRAM=8 /usr/bin/python3 -B tests/room_sight.py
make -j6 -f tests/chart_view.mk ChartView.z64
IW_DRAM=8 /usr/bin/python3 -B tests/chart_view.py
make -j6 -f tests/frames.mk Frames.z64
IW_FULL_PC=1 IW_TIME=82800 build/expedition field 10 85.5 57.5 3 .29 .30 9 >build/ranch-full.flash
IW_DRAM=8 IW_FLASH=build/ranch-full.flash IW_CSV=build/ranch-night.csv /usr/bin/python3 -B tests/pace.py 163 13,0 104 320
```

On an earlier build with 4 MiB and full storage, each location below delivered 160 frames in the final 320 refreshes, one frame every two refreshes. Loading the save took a 14-refresh gap in each run. These are stationary night views from the instrumented emulator. The heap column is the lowest sample across the run.

| Location | Map coordinates | Average frame work | Peak frame work | Free heap |
| --- | --- | ---: | ---: | ---: |
| Mikan Island | 119.5, 72.5 | 30.3 ms | 34.9 ms | 128 KiB |
| Mikan Ranch | 85.5, 57.5 | 30.4 ms | 35.1 ms | 78 KiB |
| Mikan Island | 125.5, 57.5 | 26.5 ms | 31.1 ms | 128 KiB |
| Route 50 | 81.5, 95.5 | 31.3 ms | 36.2 ms | 134 KiB |

## Routes and the Yambera preview

`make route-test` checks directed movement, diagonals, jump landings and boundary crossings. To compare against your own IslandWalker GBC source, see the [route collision audit](../docs/route-collision.md).

`IW_SAVE_TEST=build/yambera-boot python3 tests/cart_restart.py --yambera` runs two visits on a disposable full-PC Pinkan fixture and verifies the FlashRAM before and after Continue. Build the ROM and `build/test_save` first.

`make build/test_yambera && build/test_yambera` checks walking and running, both chase orders and wrong turns, the reunion and TM45, the two families and their pets, and the fifth shake from either side of the tree. It also covers the bridges, Cut, ledge, Rock Climb, Surf, hidden items, the other TM, the six overlooks, time of day and returning to the title.

For the playable cartridge, build `IslandWalker64.z64` and keep its matching `build/IslandWalker64.elf`. Use the same Linux environment as `tests/cinema.py`, with `N64_INST` set to the toolchain. The tour reads player and quest state using the ELF and drives the game entirely with controller input.

```sh
IW_DRAM=8 IW_TIME=12:22:13 /usr/bin/python3 -B tests/yambera_tour.py --route chase --folder build/y-chase
IW_DRAM=8 IW_TIME=12:22:13 /usr/bin/python3 -B tests/yambera_tour.py --route maria-first --folder build/y-maria
IW_DRAM=8 IW_TIME=22:22:13 /usr/bin/python3 -B tests/yambera_tour.py --route birds --folder build/y-birds
```

Each run saves stills and a controller log. Add `--movie` with FFmpeg installed to record the visit with game audio. Use `--route entry` for just the opening.

The normal build already includes the map and scripts. Use `python3 -B tools/import_yambera.py /path/to/IslandWalker --check` to verify the imported blocks, collision quadrants, trees and event text against the GBC source. Use `python3 -B tools/yambera_art.py --check` to verify the 16 material pages.

## Field travel and transitions

See the [eastern route](../docs/eastern.md) for the controller shortcuts and the map tests. Run `python3 -B tests/wardrobe_fit.py` with NumPy after changing Orange's rig. It checks that the underwater loop closes, both shoes stay clear of the ground and each other, and the two feet take turns leading the kick. At both levels of detail it checks the skirts of ten trainers and verifies that Professor Quackenpoker keeps his hands clasped behind his shirt through idle, breathing and talking poses.

`tests/kinnow_rooms.c` uses a disposable in-memory cartridge. It visits the four storefronts, talks to each resident, checks the PC and upstairs return, and saves and resumes inside every building. It also tests all eight exits and seated conversations at the couch, waiting-room table and writing desk. The purchase tests cover 12 Mart rows, all 16 Mail designs, the Premier Ball bonus, five deck finishes, free refits and restoration of the selected deck. They check that canceling, changing a quote, lacking funds or filling a pocket leaves the wallet and inventory intact.

For the rendered cast, run the following on the same ParaLLEl setup. The test draws each outfit at four angles, compares the decoded texture pages to the source models and checks that each of Kinnow's nine street residents has a distance model.

```sh
make -j6 -f tests/wardrobe_view.mk Wardrobe.z64
IW_DRAM=8 IW_REPLAY_DIR=build/wardrobe /usr/bin/python3 -B tests/wardrobe_view.py
```

`make rules` runs `tests/rides.c`, `tests/tangelo_walk.c`, `tests/shore_walk.c` and `tests/journey.c`. These cover riding permissions, sample parties, the pre-Surf walk through the shallows, collision along the forest edges, entering a door while pressing A and returning to the field. The ride checks exercise all 33 regular landing areas, the visited-map rule and Mega boost, all four hidden landings, reloading and surfacing through a different light well.

Use [the travel guide](../docs/field-travel.md) to test the complete UI with a controller. For a repeatable reef entry on a local ParaLLEl core, run

```sh
make build/expedition IslandWalker64.z64
IW_DRAM=8 IW_TIME=46800 IW_LEAD=222 /usr/bin/python3 -B tests/expedition.py Reef "deep 24 61 123 3.14159 0 .216 6.4" 52 7,0 32 6,0 70 47,12 49,4,12 28,4 62,4,23 33,23 57,10,20 66,10,20 25,10 45
```

The `deep` fixture puts a rental Dive team at a mapped dive spot. It accepts area, X, Z, facing, camera yaw, tilt and distance. The `ride` fixture adds a 16-bit species index for Surf. Use `IW_DRAM=8` for the Expansion Pak configuration. Both use disposable cartridge data.

For an underwater battle, the final arguments select the lead Pokémon and set a fixed encounter seed with a Lure in effect. The replay starts over Route 55's dive spot, finds a wild Skrelp in the kelp, focuses on Orange and orbits the camera. Check the throw, sculling, alternating kicks, closed mouth and return to the floating pose when ordering an attack.

```sh
IW_DRAM=8 IW_TIME=46800 /usr/bin/python3 -B tests/expedition.py ReefBattle \
  "deep 24 61.5 113.5 3.14159 0 .26 8 419 8" \
  66 9,0 20 9,0 64 130,12 84,8,200200 80,8,200200 100,8,200200 112 105 88 98 74 \
  7,11 14 7,11 14 7,11 46 12,10 124,10,172100 72,10 24,10,200130 64,10 136,10,237100 60,10 18,10,200064 26,10 52 12,0 39 10,0 9 11 10 10 110
```

## Save and power-cycle checks

`tests/save.c` exercises the cartridge format, empty and populated teams, status and eggs, all 600 PC slots, backup recovery, rejected writes, menu protections and clock changes. The story test reloads from FlashRAM checkpoints on every starter path.

The host rules also run `tests/save_dump.py` against a complete FlashRAM
image built by the game. It checks both byte orders, 32-bit generation
rollover, invalid sizes, a damaged body, duplicate slots, a bad per-record
checksum under a fresh outer CRC, and refusal to overwrite a backup.
Use [the standalone checker](../tools/verify_save.py) to verify a closed
emulator's FlashRAM file as described in [the save notes](../docs/saves.md).

Use the same isolated ParaLLEl core as the other replays. The power-cycle test starts a separate emulator process for each launch and transfers only the last 128 KiB of the core's frontend save block. The stress pass verifies the 8 MiB trace, the two checksums, and 31,200 bytes of occupied PC records after an N64 write. Files go under `build/power-cycle`.

```sh
make -j6 all build/test_save build/expedition
/usr/bin/python3 tests/cart_restart.py
/usr/bin/python3 tests/cart_restart.py --story
/usr/bin/python3 tests/cart_restart.py --gym
IW_DRAM=8 /usr/bin/python3 tests/cart_restart.py --pinkan
IW_DRAM=8 /usr/bin/python3 tests/cart_restart.py --eastern
make -j6 -f tests/frames.mk Frames.z64
IW_DRAM=8 IW_TRACE=1 IW_ROM=Frames.z64 /usr/bin/python3 tests/cart_restart.py --stress
```

`--story` starts the regular ROM on a blank 8 MiB setup, plays through
Ivy's lesson, Mom's send-off, Wingull's takeoff and the starter choice, then saves in
the lab basement. A clean 8 MiB process boots with the test FlashRAM
and the clock set 7.5 hours later. It opens the party and saves again.
Both generations must match except for the play counter and clocks.
The test checks the OT, level and 16-bit Oran Berry and move indices.

`--gym` starts with a generated save in front of Cissy on an 8 MiB setup. It uses a level 100 Dragonite with only Aerial Ace for a repeatable three-turn fight. After the win it saves, reboots the regular cartridge, speaks to Cissy a second time and saves again. Both generations must include the badge, all six Gym trainer flags, one TM49 and a single payout. It also checks the three PP spent and compares all 600 boxed records byte for byte. For the starter balance checks, see `tests/challengers.c`.

To check loading time in the regular game, keep the previous ROM on the project drive and run `/usr/bin/python3 -B tests/battle_intro.py previous.z64 IslandWalker64.z64`. You can select `--scene gym`, `--scene wild` or `--scene doubles`. These cover Cissy, Crystal Onix and Butch and Cassidy. Each test replays identical input on two independent ParaLLEl cores, counts identical native scanouts and fails if the first Battle command appears later or never appears. It also checks for a longer freeze after the initial 300 refreshes. It detects the gold Battle row for four consecutive refreshes and reports the first. Update `command_visible` if you change the command layout or colors. The test compares frames through a bounded pipe without writing frame dumps or save files.

`--eastern` starts with a full PC and checks the cartridge across power cycles. It takes a v3 save east from Pinkan and reloads the v4 result, checks a mountain return on 1F and reloads the Sea Ruby Badge in the Gym. The fixtures use isolated test FlashRAM.

`--pinkan` starts with a full PC and a v3 story save over a v2 backup. It checks that trying all three Island Games from the title leaves both banks unchanged. After a save in Pinkan and a restart, it compares the eastern story flags, race record, feeder, prizes and all 600 PC slots. A separate boot in Sunburst presses Start during the Continue fade and verifies that saving from the Sea Map writes a valid second bank.

The host test interrupts a save at 293 page boundaries while both PC data sectors change. It also tests a partial commit signature, a damaged older generation and temporary or persistent errors on the verification read. To test a ROM upgrade, use a disposable field-test save from the previous ROM with Orange in the field and generations one and two. The source file is read only.

```sh
IW_DRAM=8 IW_ROM=IslandWalker64.z64 /usr/bin/python3 tests/cart_restart.py --upgrade path/to/fixture.flash
```

## Animation and memory checks

`make check` builds `tests/pose_stream.c` and runs the cartridge reader on
all 544 rigs and 79,474 stored keys. It checks forward, reverse and shuffled
seeks, cache hits, the four-record seek limit and the CRC32 of the decoded
keys in directory order, including expression selectors and alignment bytes.

| Current bank | Rigs | Keys | Decoded CRC32 |
| --- | ---: | ---: | --- |
| `monsters` | 252 | 41,391 | `21c9a1ab` |
| `pbr` | 121 | 18,969 | `3c7b36c1` |
| `mega` | 29 | 4,030 | `51017434` |
| `forms` | 142 | 15,084 | `e1f36fc5` |

The original three-bank archive predates `forms` and the material pass.
The old `pbr` CRC was `2be50bb5`. Rebuilding eight PBR models from source
changed joint words only for Mega Gardevoir (532, 103 of 144 keys) and Mega
Altaria (536, 88 of 155). Their reduced meshes changed. The exporter fits
each pose to the mesh and quantizes translations around each part's
centroid. Both kept their key schedules, translation bounds, expression
selectors and padding. The other 119 PBR rigs and all 29 rigs in the
separate `mega` bank kept identical animation bytes. The default test also
decodes the two changed rigs and all of `forms` in Python and checks their
CRCs against fixed values.

To compare every key byte against the independent Python decoder after
`make check`, expand the current banks in a separate directory. A matching
v4 export from before compression can also serve as the reference.

```sh
python3 tools/monster_motion.py --tables --check
python3 tools/monster_motion.py --expand --output build/pose-v4
python3 tests/pose_stream.py --reference build/pose-v4
```

To compare the current pose encoding with v6 in the same emulator, use the normal SDK and N64
test core environment. The optional benchmark uses NumPy to reconstruct
the previous banks from the shipped data. If you have a v6 snapshot, you
can skip this dependency by running `python3 -B tests/pose_bench.py
--reference path/to/v6/filesystem` just before the build.

```sh
make -j8 -f tests/pose_bench.mk PoseBench.z64
IW_DRAM=8 /usr/bin/python3 -B tests/pose_bench.py --run
```

Each run tests every pose three times with alternating read order. It checks
the decoded words and expression selectors and guard bytes around the DMA
scratch buffers. The timer covers the reads and decoding. It excludes the
comparison and the display of results. [ROM compression](../docs/rom-compression.md)
lists the measurements and conversion commands.

With the archived inputs available, compare the three original v5 banks
to their matching v4 exports. The optional repack test starts one step
earlier with raw v4 model output.

```sh
python3 tests/pose_stream.py --input build/datasizes/v5 --reference build/datasizes/v4-checked --names monsters pbr mega
IW_CHECK_MODEL_BANKS=build/datasizes/v4-original python3 tests/test_monster_compact.py
```

Run the in-game animation sweep and sample replays separately.

```sh
make -j6 -f tests/features.mk Features.z64
IW_DRAM=8 IW_TIME=12:00:00 IW_ROM=Features.z64 /usr/bin/python3 tests/animation_sweep.py
IW_DRAM=8 IW_TIME=12:00:00 IW_ROM=Features.z64 /usr/bin/python3 tests/effect_samples.py
IW_DRAM=8 IW_TIME=12:00:00 IW_ROM=Features.z64 /usr/bin/python3 tests/record.py effects
```

The full sweep visits every move ID. The short replay checks singles and doubles in both directions. Add `IW_PICTURE_CHECK=1` for a CRC per picture below the instrumentation strip. Use a distinct `IW_REPLAY_DIR` on each run. The film records 12 moves with a scripted roster and the normal sound engine. The Features test controls are separate from the playtest.

## Field ride gallery

Use the N64 toolchain and the [ParaLLEl core](#replay-on-a-local-parallel-core) for this optional capture. Only the test cartridge sets up the parties and camera. It has no save chip. The command writes the raw frames and their index in `build/ride-frames`. Open `build/ride-gallery/index.html` locally or share the adjacent ZIP.

```sh
make -j6 -f tests/ride_gallery.mk ride-gallery
```

To keep the pictures outside the checkout, pass `RIDE_FRAMES=/path/to/raw` and `RIDE_ALBUM=/path/to/gallery`. Use fresh directories for a new roster. The album includes `Rides.csv`, with the internal form ID, move access, previous stage if needed, pose and all three filenames. Search by name or number, filter by move, or select a rider and press **1**, **2** or **3**. Each 320 × 240 PNG comes from a clean game frame. The capture reads its ID from a separate frame. The first two views allow a closer lens. The third uses the normal field of view.

| Action | Location | Entries | Frames |
| --- | --- | ---: | ---: |
| Fly | Valencia | 59 | 177 |
| Surf | Route 52 | 154 | 462 |
| Dive | Route 55 | 83 | 249 |

The two builds of `tests/ride_roster.h` must agree on the complete roster. There are 202 distinct species and form IDs across 296 pairings. The list includes explicitly allowed field partners, Smeargle with Sketch, and moves learned before evolving. It also shows Mega boost forms in flight and preview-only Mega models on the water. A water preview does not unlock an evolution in the story. The publisher checks access, pose, dimensions and three distinct views before testing the ZIP.

## Original Game Boy calculations

`make -j6 rules` runs the host tests and checks the standard damage and capture cases against `damage_expected.txt` and `capture_expected.txt`. Run `build/test_battle_full 8192` afterward to play an additional 8,192 randomized battles. It also exercises all 193 trainer teams including seven doubles lineups.

For a direct comparison, build IslandWalker with a matching `pokeiw.gbc` and `pokeiw.sym`, and compile the VibeEmu core in release mode. Use a native C compiler, Python 3 and Rust. This check works without the N64 SDK.

```sh
make -j6 check-gbc GBC_SOURCE="$HOME/IslandWalker" VIBEEMU="$HOME/vibeemu" GBC_JOBS=3
```

The first two checks compare data tables and 65,136 TM, HM and tutor decisions with the Game Boy source. The next check runs 29,818 paired command cases, including Speed, priority, accuracy, held items, status effects, Substitute and survival. It runs individual routines in VibeEmu, skipping text and animation.

The 10,816 accuracy cases cover 32 setups on both sides at all 169 combinations of accuracy and evasion stages. They compare the original staged accuracy and item calculation with all 256 possible roll bytes in the port. The port must also skip the random draw at the automatic hit threshold. The ordinary host test replays 30 complete turns at the boundaries with Thunder, Hurricane, Zap Cannon and Sing.

A separate medicine probe runs 1,557 uses of 59 Bag items through the original item dispatcher and checks the SRAM inventory. It supplies menu selections directly. In 60 cases, it verifies the original misplaced live PP write separately from the unchanged party comparison and the port’s independent live PP check.

A separate PP Max check covers all 424 legal combinations of current PP and PP Ups for Tackle, Hyper Beam, Splash and Sketch. The GBC dispatcher restores up to 10 PP. The port adds all remaining PP Ups while preserving spent PP. Each side is checked independently, including consumption and the other three move slots. They agree only in the four cases where neither effect is possible.

The final two checks run 30,720 damage and 10,240 capture calculations with controlled random inputs. The original CPU calculates the expected results. The N64 cartridge contains no Game Boy code.

To increase the sample size, run these from the same checkout after the standard check. The counts apply to each of 15 damage groups and 40 Ball types. The results overlap the standard run. The third command shows how to isolate a group.

```sh
python3 -B tests/damage_compare.py --original ~/IslandWalker --emulator ~/vibeemu --jobs 6 --count 16384
python3 -B tests/damage_compare.py --original ~/IslandWalker --emulator ~/vibeemu --jobs 6 --balls --count 2048
python3 -B tests/damage_compare.py --original ~/IslandWalker --group size --count 128
```

A named group starts its own serial numbers, so its random rolls differ from those in a full run. Use `--write` only when intentionally changing the cases or adopting a new IslandWalker revision. The command requires every standard case to match the original before replacing the hashes. See [battle test coverage](../docs/wild-battles.md#direct-comparison-with-islandwalker) for the known differences and limits.

## Cartridge art and loader

The build packs 40 original 64 by 32 RGBA5551 pages as 7 CI4 and 33 CI8
pages. `tools/field_atlas.py` checks every source texel including the RGB
of transparent pixels. The packed atlas takes 79,904 bytes and saves 83,936 bytes. In the original atlas conversion, all 143 fixed field views matched the previous
renderer exactly at noon and again at 22:00. The 101-scene comparison
in `tests/effect_samples.py` also matched for all 9,818 battle frames.

The model loader test performs cartridge DMA, decodes each sprite and
checks all 552 IDs in both colorways in the N64 core. The host compares
the two-frame icons and both battle views with the actual loaded bytes.
It also checks all 16 female model variants and field Wingull. During Dive,
Luvdisc and Finneon take turns in a borrowed part of the terrain buffer.
The test checks that neither touches the live pose matrices and that a
return to the overworld releases the buffer. The rig
sweep reads converted Tiny3D strip addresses and walks the vertices in
draw order. It checks the joint index, position, normal, RGB, UVs, material
and restart flags against an independent reader of the original bank.
Only pair padding and the alpha bytes used as command tags are excluded.
`make check` also verifies the space required by each of the 544 rigs.

```sh
make -j6 -f tests/model_bank.mk Models.z64
IW_DRAM=8 /usr/bin/python3 tests/model_bank.py
make -j6 -f tests/views.mk Views.z64
IW_DRAM=8 IW_TIME=12:00:00 /usr/bin/python3 tests/field_views.py
```

### Mesh loading

The portable test in `make check` exercises the v8 decoder with overlapping buffers, a restart, odd joint counts, a singleton and invalid packets. To compare the final Tiny3D output against the previous loader for every batch, run the test cartridge below. It reconstructs the previous v7 meshes locally using Python. To use your own archived files, run `python3 -B tests/mesh_bench.py --reference path/to/v7/filesystem` just before the build.

```sh
make -j8 -f tests/mesh_bench.mk MeshBench.z64
IW_DRAM=8 /usr/bin/python3 -B tests/mesh_bench.py --run
```

The test compares material numbers, joint and color tags, padded pairs, UVs and converted triangle strips after in-place expansion. Three passes change which layout is read first. The model bank test above also fills every terrain loan to its limit, checks that the indoor atlas stays intact, and verifies that all four battle slots can hold the largest supported model. It then tests the actual model and icon selectors.

### Trainer geometry

`make check-pages` runs the host trainer packet tests with a known checksum of the expanded v4 data. The C test independently checks every paired vertex and strip, the intact fabric tail, invalid batch lengths and output bounds. To compare the original and filtered geometry in the emulator, use the same page test ROM with trainer input.

```sh
python3 -B tools/coaches.py --check
python3 -B tests/coach_stream.py --prepare
make -f tests/texture_pages.mk TexturePages.z64
/usr/bin/python3 -B tests/texture_pages.py --run
```

The generator rebuilds the original LZ4 packets from the shipped meshes. The ROM loads both representations in alternating order over three passes and compares results after the actual Tiny3D index conversion. `tests/wardrobe_fit.py` and `tests/friends_fit.py` check the costumes in motion using NumPy. The test input in `build/page-fixture` is shared with the texture benchmark. Finish one benchmark before preparing another.

### Wide camera and sound checks

`tests/field_budget.py` runs 192 camera angles, including the long view
of the Blimp Hangar. It records the frame time and mesh construction
counters. The first frame includes any cold loads after a camera cut.
By frame six, all 192 angles stay under 33.3 ms without rebuilding a
single stationary tree. The worst warm view took 26.3 ms in the
latest run, compared with 60.9 ms before the original optimizations. Set `IW_COMPARE` to the previous `render.csv` to compare all
1,152 pictures below the counters.

The extended sweep uses `CoastBudget.z64` with the field renderer's
release optimization flags. It covers 30 locations at 12 bearings each,
including both approaches to the channel, the Mikan Gym and mounted
views with partner Lapras and Gholdengo. The measured span is the field
draw. For full frame timings with input and music, use `tests/pace.py`.
Each run writes screenshots and a CSV to the selected output directory.

`make check-cries` runs `tests/cry_mixer.c` against the packed [cry bank](../docs/legacy-cries.md).
It runs separately without the N64 SDK and as part of `make check`.
It checks each DMA range, form lookup, interruption between codecs and
truncated packet handling. `tests/cry_audio.py` compares every output
frame against the desktop decoder. `python3 tools/cry_bank.py --check`
also rebuilds the bank from its recordings without using the cache.

`tests/effect_bank.py` uses the real PI transfers and sound mixer. The
59 field cues and 106 move effects use 1,024-sample blocks. They store
first differences modulo 256. The packer uses LZ4 when it saves at least
a 16-byte DMA line. The field and move banks occupy 715,888 and 1,545,184
bytes respectively. The camera cue adds 7,191 samples and changes the
block count before the overlap test.
The sound-effect fingerprint `6c4ef5fb` covers 3,279,520 samples, the
stereo backing under each jingle and 256 extra blocks with overlapping
cues. The test also streams every cry on the emulated N64 and compares
its output against the current authored bank. Editing one recording
changes that reference automatically.

```sh
make -j6 -f tests/field_budget.mk FieldBudget.z64 CoastBudget.z64
IW_DRAM=8 IW_TIME=12:00:00 /usr/bin/python3 tests/field_budget.py
IW_DRAM=8 IW_TIME=12:00:00 IW_ROM=CoastBudget.z64 \
    IW_REPLAY_DIR=build/coast-8 /usr/bin/python3 -B tests/field_budget.py
make -j6 -f tests/effect_bank.mk Sounds.z64
IW_DRAM=8 /usr/bin/python3 tests/effect_bank.py
```

## Safari rules

`tests/safari.c` covers 4,968 factor and mood cases across all 552 source records, plus 1,200 last-Ball turns, full storage and cancellation. `tests/practice.c` takes the four commands through the title, lobby and actual battle menu. An optional check runs the original Game Boy routines with the same inputs and compares all nine outputs and the 21 shake thresholds. Use the same original checkout and emulator as the damage comparison.

```sh
make -j6 build/test_safari
python3 -B tests/safari_compare.py --original ~/IslandWalker
IW_DRAM=8 IW_TIME=12:00:00 /usr/bin/python3 tests/record.py safari
```

## Move art

`tools/capture_moves.rs` records the original OAM graphics and the object pivot of each visible tile in paired `.oam` and `.axis` files. Pass the game directory, `build/fx/anchored` and `1-569 13:1 19:1 76:1 91:1 130:1 143:1 289:1 338:1` to the compiled tool. With the extracted sound sources in `build/fx/raw`, run `python3 tools/move_fx.py ~/IslandWalker --check`.

After the first build, run `python3 tools/move_fx.py --compact --check`. To generate just the move bank in a fresh checkout, run `python3 tools/move_fx.py --compact` first. The 946,976-byte host reference lives in `art/moves.bin`. The cartridge loads 89,968 bytes of indexed timelines with a largest expanded record of 2,208 bytes. The move test replays the original painter on the host and checks the timing, effects, sound, impact and lightning counts for every frame of all 577 timelines. See `docs/move-timelines.md` for the layout.

## Replay on a local ParaLLEl core

The tests look for `parallel_n64_libretro.so` in `.sdk/test/` under the project, then under the [optional library](../art/README.md#optional-library). Set `IW_CORE_DIR` to the directory containing the core to override both locations. The tests run on Linux Python with ctypes, ParaLLEl RSP, single-threaded Angrylion, the dynamic recompiler and a 640 × 240 scanout with doubled horizontal pixels. Use `IW_DRAM=8` or leave it unset. `IW_TIME` changes the emulator process's time zone for a chosen boot time.

Run these checks on a fresh release build. The first two use only the controller and the visible or audible output. The first compares 40 pairs of models in both palettes. The second checks all 67 song names, track labels, audio output, muting and the return to Battle Practice.

```sh
IW_TIME=12:00:00 IW_DRAM=8 /usr/bin/python3 tests/mega_view.py build/mega
IW_TIME=12:00:00 IW_DRAM=8 /usr/bin/python3 tests/music_room.py
make -j6 -f tests/features.mk Features.z64
IW_DRAM=8 /usr/bin/python3 tests/music_sweep.py
IW_DRAM=8 /usr/bin/python3 tests/animation_sweep.py
```

For the complete Music Room loops and a read-only check of the game's audio queue counter, use `tests/ensemble_capture.py --watch-starves` followed by `tests/ensemble_listen.py`. The commands and album comparison options are in `docs/music-ensemble.md`.

The Features cartridge fills all 600 PC slots. The first sweep plays each score during a doubles battle and checks for silence or clipping in a sample from each. The second plays the move previews in order, checks their frame serials and saves sample images and `build/animation-stress/timings.csv`. The animation run takes much longer. Scores and animation runs share a memory budget with the party, PC and render buffers.

### Field performance and audio

```sh
make -j6 -f tests/frames.mk Frames.z64
IW_DRAM=8 IW_TIME=22:00:00 IW_CSV=build/run.csv /usr/bin/python3 tests/pace.py movement
IW_DRAM=8 IW_TIME=12:00:00 IW_CSV=build/hangar.csv /usr/bin/python3 tests/pace.py hangar
IW_DRAM=8 IW_TIME=12:00:00 IW_CSV=build/duo.csv /usr/bin/python3 tests/pace.py megaduo
IW_DRAM=8 IW_TIME=12:00:00 IW_CSV=build/safari.csv /usr/bin/python3 tests/pace.py safari
IW_DRAM=8 IW_TIME=20:30:00 IW_FLASH=build/power-cycle/story.flash /usr/bin/python3 tests/pace.py 170 270 14,5 22 17,4 76 12,0 95 18,12 28
IW_DRAM=8 IW_TIME=12:00:00 IW_CSV=build/loop.csv IW_AUDIO=build/audio-loop.raw /usr/bin/python3 tests/pace.py loops
IW_DRAM=8 IW_TIME=22:00:00 IW_CSV=build/nightloops.csv IW_AUDIO=build/audio-night.raw /usr/bin/python3 tests/pace.py nightloops
python3 tests/verify_music.py
python3 tests/verify_music.py --night
```

The last two commands need NumPy. They check the audio stream for continuous sound, stereo separation, loop timing and mute recovery. Windows Python can read the same files after the WSL runs. The optional `--clips` flag overwrites the short classic excerpts in `preview/Music/Original/`. For current arrangements use the Music Room capture workflow above.

[Controller replays](play.txt) list NTSC refresh counts and held buttons. The first group includes boot and warmup. The instrumented ROM writes a serial, reported memory size, work time, position, delta and sampled free heap into the displayed image. A gap of two video intervals means one new frame every two NTSC refreshes. The instrumented build also checks for audio starvation.

The earlier release with the CI4 title, 30 resident palms and sideline trainer meshes gave the following
results in ParaLLEl N64 with 4 MiB. All four replays kept audio queued.

| Replay | Frames | Display fps | Minimum sampled free heap |
| --- | ---: | ---: | ---: |
| Night movement | 642 | 29.95 | 228 KiB |
| Hangar | 998 | 30.00 | 224 KiB |
| Mega doubles | 1,494 | 30.00 | 186 KiB |
| Safari | 731 | 30.00 | 186 KiB |

Of the 642 night frames, 641 arrived after two video intervals. Entry into
the field took four. All frames in the other three runs arrived after two.
In ares v148 at SD quality, a separate 4 MiB measurement using cartridge
ticks read 29.92 fps outside Orange's house and 29.77 to 29.92 around the
hangar. Entry into the field peaked at 89 ms. The game detected no empty audio buffers.
Both sets of timings are emulator measurements. A physical console test
is still pending.

### Doubles cameras

```sh
make -j6 -f tests/stage_budget.mk StageBudget.z64 CoachViews.z64
export IW_DRAM=8 IW_TIME=12:00:00
IW_REPLAY_DIR=build/stage-before /usr/bin/python3 tests/stage_budget.py
IW_COACH_VIEWS=1 IW_REPLAY_DIR=build/coach-views /usr/bin/python3 tests/stage_budget.py
# After rebuilding, compare the frames if no artwork or camera change is intended.
IW_COMPARE=build/stage-before/render.csv IW_REPLAY_DIR=build/stage-after /usr/bin/python3 tests/stage_budget.py
```

`StageBudget` takes four samples per view, with fixed clocks at noon,
19:00 and 22:30. It alternates field and arena buffers, visits grass,
sand and five terrain states, changes the battle menu and plays eight
moves. The 1,024 displayed frames below the telemetry matched an
independent build. `CoachViews` exercises all 106 trainer classes. Each
visit returns to the same close shot after two distinct wide angles.
All 106 returned with identical pixels.

The last sample of each sideline view gave 15.5 ms median and 18.7 ms
maximum for the scene and HUD across 96 views. The earlier pass before
caching, grouping vertex transfers and switching to smaller distant
trainer meshes gave 28.7 ms and 32.0 ms. These measurements cover
submission of the scene and HUD only. The full gameplay counters above
also cover simulation, audio and frame pacing.

In two further ares v148 SD runs, a 4 MiB test build played the `megaduo`
controller sequence with cartridge ticks recorded in an isolated test
file. The script used the release camera, assets and animation code.
These are mean rates per interval. They measure emulated time and
cannot detect a Windows audio driver underrun.

| Sequence | Frames | Run 1 fps | Run 2 fps |
| --- | ---: | ---: | ---: |
| Entrance and send-out | 315 | 29.73 | 29.82 |
| Main command view | 195 | 29.90 | 29.90 |
| Sideline pan | 130 | 29.91 | 29.90 |
| Commands and Mega Evolution | 330 | 29.22 | 29.23 |
| Initial attacks | 130 | 28.81 | 29.92 |
| Remaining turns | 369 | 28.87 | 28.77 |

The previous version averaged 24.58 fps at the main command view and
22.44 fps during the sideline pan in the same setup. Neither new run
exhausted the game's queued audio. The longest single intervals in
the two replays were 54.35 and 52.12 ms.

## Clock and lighting

```sh
make -j6 -f tests/no_rtc.mk NoRTC.z64
IW_DRAM=8 /usr/bin/python3 tests/clock_screen.py
IW_DRAM=8 /usr/bin/python3 tests/clock_screen.py long
IW_DRAM=8 /usr/bin/python3 tests/clock_screen.py long-fallback
```

The short test reads the letters and digits on the actual chart before and after all seven boundaries and midnight. It also checks session mode, custom time, cancel and resync. The long tests leave the chart open for 200 seconds to catch backwards jumps across CPU counter boundaries. The fallback ROM substitutes a missing Joybus clock at detection. The release ROM contains no such override.

## Native captures

With FFmpeg available, these commands record the uninstrumented `IslandWalker64.z64` and retain a native frame for every controller group.

```sh
IW_TIME=12:00:00 /usr/bin/python3 tests/record.py patio
IW_TIME=04:00:00 /usr/bin/python3 tests/record.py clock
IW_TIME=22:00:00 /usr/bin/python3 tests/record.py night
/usr/bin/python3 tests/sky.py
```

The sky test samples the still camera outside Orange’s house and counts the two small clusters of pulsing stars. Use `tour`, `animation`, `movement`, `foliage` and `idles` at noon for the daytime clips. Output goes to `build/<route>`, with `build/daycycle` for the clock video. The optional `make -f tests/views.mk Views.z64` build supports posed comparisons. D-left from the initial portrait steps through the exteriors. The standard, hardware diagnostics and RMG cartridges each occupy 64 MiB.

## Console diagnostics

```sh
make -j6 -f tests/hardware.mk IslandWalker64-Hardware.z64
python3 tools/check_rom.py IslandWalker64-Hardware.z64
```

The status strip gives RDRAM size, rounded display fps, minimum sampled free heap in KiB, audio starvation count and the source clock. A custom island time leaves the source reading alone. The regular playtest has no diagnostic strip. For a console test, compare a full turn at night, the run into Route 49, the two bridge crossings, map travel, music loops and one time boundary. Record the cartridge, RTC support and memory size with any slow scene.

For optional Khronos validation, install `gltf-validator` under `.sdk/gltf/` in the project or the optional library. Run `node tests/check_gltf.cjs` from the project root to check the library's model exports.

## First catches and collection totals

Build `IslandWalker64.z64` and `build/expedition`. These replays use separate FlashRAM fixtures. One catches Crystal Onix with two party members. The other has a full party and nickname prompts disabled. Both turn the model, switch units, play the cry, then save, restart and save again. The checks cover both Dex flags, the catch destination, the Master Ball and the backup bank.

```sh
IW_ROM=IslandWalker64.z64 IW_SAVE_TEST=build/capture /usr/bin/python3 -B tests/cart_restart.py --capture
IW_ROM=IslandWalker64.z64 IW_SAVE_TEST=build/capture-box /usr/bin/python3 -B tests/cart_restart.py --capture-box
```

The host tests cover repeated and regional catches, temporary battle forms, a missing Pokédex, the Trainer Card totals and both measurement systems. `python3 -B tests/dex_labels.py` measures the full English descriptions and the measurements for every entry against the game font.

## PC item and research checks

Run `make -j8 build/test_boxes build/test_records build/test_progression` and run those three programs. They test storage checksums, cursor cancellation, all 600 occupied slots, party and box item exchanges, Eggs, Mail, full pockets and Professor Ivy's research gifts. The research tests check all nine HM moves and all 552 species and form IDs.

With the emulator environment configured, use separate FlashRAM fixtures for controller tests.

```sh
make -j8 IslandWalker64.z64 build/expedition
IW_ROM=IslandWalker64.z64 IW_SAVE_TEST=build/pc-storage /usr/bin/python3 tests/cart_restart.py --storage
IW_ROM=IslandWalker64.z64 IW_SAVE_TEST=build/pc-item /usr/bin/python3 tests/cart_restart.py --handoff
IW_ROM=IslandWalker64.z64 IW_SAVE_TEST=build/pc-box /usr/bin/python3 tests/cart_restart.py --cabinet
IW_ROM=IslandWalker64.z64 IW_SAVE_TEST=build/pc-ivy /usr/bin/python3 tests/cart_restart.py --research
```

## Mart and TM checks

Run these with the emulator core configured, using a separate save for each test.

```sh
make -j8 IslandWalker64.z64 build/expedition
IW_ROM=IslandWalker64.z64 IW_SAVE_TEST=build/mart-test /usr/bin/python3 -B tests/cart_restart.py --checkout
IW_ROM=IslandWalker64.z64 IW_SAVE_TEST=build/tm-test /usr/bin/python3 -B tests/cart_restart.py --lesson
```

The Mart test starts 530 below the wallet limit. Z sells three Repels for 525. After a cold boot the warning defaults to No, leaving the balance and all nine remaining Repels intact. The TM test replaces Water Pulse with Thunderbolt, protects Surf and checks the PP Up count and reusable discs across two boots.

## Field packet timing and fidelity

Run the following in a configured development tree with the emulator core available.

```sh
make -j8 -f tests/packet_bench.mk PacketBench.z64
IW_DRAM=8 /usr/bin/python3 -B tests/packet_bench.py --run
```

The fixture recovers the flat data from the shipped banks. To validate the fixture against an earlier export first run `python3 -B tests/packet_bench.py --reference path/to/old/filesystem`. This compares the original IWH1 buildings, IWP1 party images and IWO3 districts before the new opposite-shore strips. The test cartridge uses the actual N64 readers, compares expanded bytes and reports medians for 37 building styles, 36 scenery blocks, 552 party IDs, a complete building atlas and repeated access to a full PC page. Cold lookups and warm redraws are separate measurements.
