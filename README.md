# IslandWalker 64

Wake up in Professor Ivy’s class on Valencia Island, choose a starter and take on Cissy and Danny for the first two Orange League badges. The story route runs through Pinkan, the Grapefruit Islands and Mt. Navel to **Moro Island**. Explore 51 field maps and 69 interiors. In Kinnow, walk from the skate shop past the Pokémon Center and Mart to the mail store and the Showboat pier. Moro has its town exterior, gate and signs. Press **C-up at the title** to visit Yambera Town in a separate preview.

[Controls](release/Playtest.txt) · [First badge](docs/mikan.md) · [Pinkan and the minigames](docs/pinkan.md) · [Grapefruit, Navel and Moro](docs/eastern.md) · [Surf, Fly and Dive](docs/field-travel.md) · [Battle rules](docs/wild-battles.md) · [Build and tests](#build-the-cartridge)

**Building from Orange64?** [Build the cartridge](#build-the-cartridge) to create `IslandWalker64.z64`. The repository includes the packed game assets. You can build and run the tests without the original games or the optional authoring archive.

**Making your own game?** Try [changing a practice opponent](#first-battle-edit) or [replacing its cry](docs/legacy-cries.md). Both work on your computer before you install the N64 development tools.

## Start playing

Open `IslandWalker64.z64` as an NTSC cartridge. Use an emulator with low-level RSP and RDP support. The automated replays use ParaLLEl N64 with the ParaLLEl RSP and single-threaded Angrylion. The game targets 30 fps at 320 × 240. Physical console testing is pending.

**8 MiB of RDRAM is required.** Enable the Expansion Pak before booting. The extra memory keeps both coasts ready at the open crossings and supports the longer view from the air. The cartridge is 64 MiB. A 4 MiB system displays a message explaining how to start.

Press **B** during the Team Protostar or island sequence to skip to the title. **A** or **Start** goes straight into the current save or a new game. From the title, a second press skips Dragonite's flyby.

New Game follows Orange through the Mega storyline. You can name her in Ivy's classroom. Press **B** at the first wake-up prompt to return to the title.

| Title button | Where it takes you |
| --- | --- |
| A or Start | Continue or start the story. Set the time and weekday, meet Mom and visit Ivy Research. |
| L | Island Games. Play Wave Race, Millsweet Fishing and Shooting Gallery in a temporary session. |
| Z | Field Test outside Orange’s house. Try the Sea Map, partner Lapras, Mega Pidgeot, fishing and the field moves. |
| R | Battle Practice. Edit a rental team, test moves or take your team outside with Field trial. |
| C-up | Explore Yambera Town on a separate map. Press Z for the overlooks and Start to return to the title. |

**Yambera Town** · Follow the path south under the first arch to meet Emily and Ralph. Hold **B** to run. Approach each Nidoran from the side opposite the way you want it to go, then press **A**. Visit both families after the reunion. For the Dyna Tree, walk south of the church and face north at the trunk. Press **A** to shake it and again to advance each message. Try five shakes in one visit. The tree lights the garden after dark, and the town has separate day and night music.

Press **Z** to see the overlooks, **A** for the next view and **Z** to resume walking. **Start** returns to the title. The quest, items and bird event last for this visit only. Your story save stays untouched.

Three partners can help during your visit. Scyther opens the two Cut paths. Partner Lapras can take you across the pond to the yellow TM. At the handholds north of the church, press **A** to climb with Machoke. Follow the ledge east to the high cave, then take the bend above the water. At the tip, face south and press **A** to search the rock. Press **A** again after the messages for a panorama of the valley. Press **A** back at the handholds to descend. The other buildings and both caves have exterior views only. The two patches of soft ground give a hint about Dig. None of the three visiting partners knows it.

**Try the new islands** · Press **Z** at the title, then choose **Start → Sea Map** outside. From Valencia, press **Left** seven times for Grapefruit Cluster, six for Navel Island or five for Moro Island. Press **A** to go. For the ice, press **Up** four times from Valencia for Mt. Navel 1F. On ice, choose one direction and let Orange slide to a stop.

To visit Mikan directly, press **Z** at the title, then **Start → Right three times → Down → A** outside. In the story, Tracey’s quest in Tangelo unlocks Surf. Fly and Dive are available in the two test modes. See [field travel](docs/field-travel.md) for takeoff, landings, underwater controls and the five Sky Oranges. The [ride gallery instructions](tests/README.md#field-ride-gallery) cover every compatible partner.

## On foot

| Action | Control |
| --- | --- |
| Walk or run relative to the camera | Tilt the stick a little or a lot. With the D-pad, hold B to run. |
| Spin and pose | Circle the stick for about two seconds, then release. |
| Talk, inspect, collect, enter a door or use a field move | A |
| Orbit / tilt / face north | C-left and C-right / C-up and C-down / Z |
| Close or high view | Hold R or L |
| Advance a message | A or B |
| Open the menu | Start |
| Fast travel | Start → Sea Map outdoors |
| Use your registered Key Item | Press L + R together |

The [Start menu](docs/start-menu.md) has your Pokédex, Pokémon, Pack, phone, Sea Map, trainer card, Save and Options. Entries appear as you reach them in the story. Choose **Pack → Key Items → Register** to bind one item to **L + R**. Z still faces north. In Options, use L or R to switch tabs. Turn off the close-up cue under **Sound → Zoom sound**.

Use **Pack → TMs & HMs** to [check compatibility and compare moves](docs/start-menu.md#teaching-a-tm-or-hm). When [shopping](docs/start-menu.md#shopping), **Z** selects the largest quantity that fits in your Bag and budget.

**Sea Map** keeps fast travel. Left and right change districts. Up, down or R select a destination. A travels when the route and map permit it. B returns to the menu and Start resumes play. Pressing left or right on the outdoor Start list opens the chart and moves one district in that direction. C-up opens your party, C-down the Pack and Z the PC. The Jump Dex appears in the PC once you have it. On the Trainer Card, Z shows separate totals for the numbered Pokédex, Black Stars, White Stars, other forms and Mega sightings. First catches have a [registration page](docs/start-menu.md#pokédex) before the nickname prompt. In the Pokédex, Start searches exact forms and C-down shows habitats on visited maps. In Pokémon Boxes, C-up opens Summary, C-down manages held items and C-left opens box settings. See the [controls for Party and Pokémon Boxes](docs/start-menu.md#party).

- **Try the reef.** In Field Test, Surf to a dark patch on Route 55 or in Crystal Cave B2F. Press A when Dive appears. Hold L for a side view, or L and C-up to see Orange holding her breath. Rise with R inside a shaft of light to surface.
- **Look behind the Blimp Hangar.** Choose **Pidgeot → Field → Fly** from the party. The stick steers, R climbs and Z descends. Hold B while flying forward to Mega Evolve, then release it to slow down. Press A when you see Land. Only visited destinations and the four hidden landings accept a landing. Start offers a return to the departure point.
- **Find the Shell Box** on the beach south of Ivy Research. Look for four blue conches on Valencia, Route 49 North and Route 52. Dig helps with the buried shell.
- **Visit the bathhouse** across the Mikan bridge. Walk the bamboo path under the overhead camera. In the Thicket you can take control of the camera again.

### Island time

Press **Start → C-left** for the island clock. Left and right preview dawn (04:00), morning (06:00), day (10:00), afternoon (15:00), sunset (17:00), dusk (19:00) and night (20:00). L and R adjust hours. Up and down adjust minutes. C-up and C-down change the [weather](docs/field-weather.md). Try Falling Stars after dark, then enter a battle under the shower.

Press A to apply, B to cancel or Z then A to return to the source clock. Save to keep a custom time. With a working real-time clock the game reads local time on startup. Without one, a new game starts at noon and Continue resumes the saved hour and weekday. The island clock advances during menus and dialogue. Custom time changes the game’s offset. The SDK can start a stopped cartridge clock during detection.

## Battles

For doubles, press **R** at the title, then **Right → A** for Blue and Red. Choose Battle. Use Z to arm Mega Evolution for an eligible partner, choose a move and target, then give the other partner an order. B backs up one selection. The Radio Tower story includes a double battle with a guest partner.

At a command prompt, press R to change focus. Hold L to hide the menu. Move left or right to orbit and up or down to zoom. Press C-up for status or move information. In trainer fights, A advances the challenge, EXP and prize messages.

| Practice option | How to use it |
| --- | --- |
| Form viewer | C-up in the lobby. Switch groups with C-up and C-down, change pairs with left and right, select motions with up and down, turn with C-left and C-right, or press Z for shiny colors. Press A during Idle to hear the cry. |
| Music Room | Press C-down in the Battle Practice lobby. Pick one of 91 tracks and press A. Tracks 90 and 91 are the opening and title. Press A again to replay either one. |
| Move viewer | Choose a move with the D-pad. Z and C-right change the attacker and target. C-up switches sides. |
| Safari | Left once on the first row, then A. Pick a wild species and try catching it with 30 Safari Balls. |
| Field trial | Take a copy of My team to Route 49. Return via the PC with C-down then A. |

The cartridge includes 193 trainer teams, 569 moves, 208 named abilities, 633 items and 51 Mega or Zenith entries plus Partner Dragonite. All 552 species and form records render in 3D. Some share geometry. See the [model inventory](docs/models-needed.md), [battle rules](docs/wild-battles.md) and [move effects](docs/pbr-effects.md) for coverage.

## Saving and updating

Choose **Start → Save** or press **Start → L**. **Z → L** also works indoors. Choose Save and wait for confirmation. Starting over leaves the existing save in place until you confirm Replace. The Z field test can be saved on an empty cartridge and cannot overwrite a story save. Island Games and Battle Practice, including its Field trial, are temporary.

The game reads versions 1–8. Keep a backup if you may return to an older build. The [save format](docs/saves.md) uses 128 KiB of FlashRAM separate from the ROM. It keeps the party and 30 boxes of 20 slots. Party records use the original 49-byte layout with separate 16-bit species, item and move indices. Press **R** on the PC home screen for [Transfer Pak trades and box imports](docs/transfer-pak.md). The multiplayer link rooms remain offline. See [PKHeX-Orange adapter notes](docs/pkhex-orange.md) for the FlashRAM layout.

Close ares normally and keep the `.flash` and `.rtc` files when replacing the ROM. Boot the new game and select Continue. Old emulator states can restore earlier program code. The [backup checker](docs/saves.md#checking-an-emulator-backup) verifies both banks. If a write fails, choose Load backup and save again.

## Map editor

On Windows, double-click [Map Editor.cmd](tools/Map%20Editor.cmd). On Linux or WSL, run `python3 -B tools/map_editor/run.py`. Open a field or room and inspect the 3D terrain, collision, elevation and story markers. On imported outdoor maps, each landscape brush paints one source block covering two by two movement squares. The preview shows its terrain in context. Alt-click the map to sample a brush. Elevation, objects and scripts live in separate layers. The [editor guide](tools/map_editor/README.md) lists keyboard controls and editable layers. Save writes source files with backups. After changing outdoor blocks or elevation, choose **File → Bake district** before building.

## Build the cartridge

Use x86-64 Linux or WSL with Git, a native C/C++ toolchain, GNU Make, curl, Python 3, FFmpeg, tar and dpkg-deb. On Ubuntu or WSL, install the cry converter’s audio dependency with `sudo apt install ffmpeg`. Choose a path without spaces for the SDK Makefiles.

```sh
git clone https://github.com/PiaCarrot/Orange64.git
cd Orange64
```

On Windows with WSL installed, run `.\Build.ps1` from PowerShell in the cloned folder. On Linux or inside WSL, run

```sh
bash tools/bootstrap.sh
make -j6 check
make budget
```

The first build downloads and verifies the compiler, Reality Dev Kit and Tiny3D under `.sdk/`. The resulting `IslandWalker64.z64` appears at the root of the checkout. `make check` verifies the ROM, exercises game rules and checks the packed assets. The [test guide](tests/README.md) covers controller replays, frame timing, sound and the optional hardware diagnostics build.

Use `make budget` to see the bytes left inside the padded cartridge, terrain costs by district, the size of each creature bank and the busiest content slots. Compare against a saved build with `python3 -B tools/check_rom.py IslandWalker64.z64 --compare previous.z64 --terrain --rigs`. The [growth notes](docs/rom-compression.md#planning-new-content) explain which limits apply to an island, a model and a save. Run `python3 -B tools/package.py --playtest` for the standard playtest ZIP.

Run `make planner` to generate a regional breakdown in `build/Cartridge.html`. Open the file in a browser to try different map counts, compare terrain costs and look up shared landmarks by map name, GBC slot or location ID. Use `make planner COMPARE=/path/to/previous.z64` to see where the ROM changed. Build and test scratch space lives under `build/qa-temp` on the checkout drive.

**Rosalie’s Mupen GUI** has a separate Windows compatibility build. After bootstrap, run `make -j6 rmg` and open `IslandWalker64-RMG.z64` with the [RMG setup guide](release/RMG.txt). For an optional local ZIP, run `python3 -B tools/package.py --rmg`. Use the ordinary cartridge for ares or physical hardware.

**Citrus Boutique** is open on the ground floor of a Kinnow City tower. Look for the striped awning and two dresses. Walk into the doorway or press **A** at the glass doors. Browse with **Up/Down**, turn with **L/R**, and press **Z** to switch between the shop and [Orange’s wardrobe](docs/wardrobe.md). The wardrobe, purchase price and worn outfit persist when you save.

The [separate fitting-room cartridge](tests/README.md#citrus-boutique) starts with a disposable wallet and ten looks. Build it with `make -j6 -f tests/boutique.mk boutique-check`.

Git tracks the [art and sound sources](art/README.md) and the prepared inputs in `filesystem/`. Make generates eleven additional files in `filesystem/` for cries, deep-sea ambience, effects, interior textures, outfits, room floors, motion, moves, flight routes, scenery and shoreline views. [The ignore rules](.gitignore) cover those outputs, the SDK, `build/`, ROMs, playtest archives and emulator saves. A normal build leaves the checkout clean.

For a release comparison, build in a fresh checkout. The SDK setup and the game Makefile normalize paths in the cartridge's debug symbols. Prebuilt SDK libraries from an older setup can retain absolute paths, which change the checksum even if the game code and assets match. To check all three release images after `make -j6 check`, run

```sh
make -j6 rmg
make -j6 -f tests/hardware.mk IslandWalker64-Hardware.z64
sha256sum -c release/SHA256SUMS.txt
```

### First battle edit

You can test this change on Linux or WSL with GNU Make, a native C compiler and Python 3. No N64 SDK, emulator, save or external asset folder is needed.

1. From the project root, run `make -j6 check-practice`. The test enters Battle Practice through the title screen and prints the opponents it sees in both wild battle formats.
2. In [practice_enter](src/practice.c), change `.wild={BD_RATTATA,BD_PIDGEY}` to `.wild={BD_WINGULL,BD_PIDGEY}`. Pick other species from [the ID list](src/battle_data_ids.inc). Keep the existing IDs so older saves still refer to the same species.
3. Run `make -j6 check-practice` again. Look for `Wild practice: Wingull in singles, Wingull and Pidgey in doubles`. This changes the starting practice choices only. The story and wild encounters on the islands stay the same.
4. To see it on the cartridge, [build the ROM](#build-the-cartridge), press **R** at the title, then **Right** twice and **A**. To try the pair, select **Wild doubles** instead.

Run `make -j6 rules` to test the rest of the game logic on your computer. See [battle rules](docs/wild-battles.md) and [the test guide](tests/README.md) for broader changes.

### Try changing a Pokémon cry

Run `python3 tools/cry_bank.py --preview WINGULL` from the checkout and open the [printed preview path](art/README.md#previews-and-scratch-files). Try `make check-cries` to check all 418 recordings with the game mixer. Both work before installing the N64 toolchain. The [cry guide](docs/legacy-cries.md) walks through editing the [species index](art/cries/index.csv), trying your own WAV or OGG, comparing DED and IMA, and checking the result in Battle Practice.

See [ROM compression and measurement](docs/rom-compression.md) for the terrain and model formats, reference checks and cartridge benchmarks. The [rig editing guide](docs/rig-bank.md) covers changing a single model without rebuilding the rest of the bank. The [animation guide](docs/rom-compression.md#joint-prediction-in-v7) shows how to extract raw poses with ordinary Python and check a repack byte for byte. The [mesh guide](docs/rom-compression.md#geometry-in-v8) covers vertex ordering and model loading. The [packet editing instructions](docs/rom-compression.md#character-poses-people-and-menu-images) explain how to open and rebuild chart sheets, Bag icons and character banks without the original conversion environment.

### Authoring files

The [tools guide](tools/README.md) lists the main commands, the map editor and the helper modules for each part of the game.

The ROM and `make check` build from the checkout using the compiler in `.sdk/cross`, Reality Dev Kit in `.sdk/rdk` and Tiny3D in `.sdk/tiny3d-main`. Keep those three installations together when updating the SDK.

The optional library lives in `IslandWalker64-Archive` beside the project. Set `IW_ARCHIVE` to use a different location. It holds original references, model exports, music exports and earlier revisions. Open `preview/index.html` there for the local gallery. Model conversion, sound authoring and emulator tests look first in the project's `.sdk/` for their optional packages and then in the library's `.sdk/`. See the [asset guide](art/README.md) for the folder layout.

- [Map generation](docs/mikan.md#rebuilding-map-data) covers the first ten districts, terrain banks, room tiles and buildings. [Eastern islands](docs/eastern.md) covers the ten additional districts and the new scripts. The [ride notes](docs/field-travel.md) describe the flight tiles and underwater mesh.
- [Orange and the Elaine rig](art/README.md#orange-and-the-elaine-rig) explains how to rebuild the player and check the outfits. See [Stadium motion](docs/stadium-motion.md), [Battle Revolution conversion](docs/pbr-motion.md) and [cries](docs/legacy-cries.md) for the Pokémon assets.
- [Music and instruments](docs/music-ensemble.md) covers the arrangements, instrument bank and playback checks. [Save data](docs/saves.md) covers the cartridge format and recovery.

## Sources and credits

The original Valencia layout uses IslandWalker revision `125ef2ba6598a145ee359628b11f4cbc867c0582`. Tangelo through Mikan, the new events and indoor data use `dc2ab13c3a1f7d349097b45c83136dbdfd1a9dcd`. The earlier battle and story import uses revision `1e5e31b8ff7adea24c2ee4111c36d29d61c0054b`. Orange is based on the supplied illustration, game sprites and adjusted Elaine model. The islanders use the supplied trainer models and IslandWalker’s trainer art. Outdoor lighting uses seven palette sets from IslandWalker. The in-game day colors are the reference for all blends.

Terrain traversal and the sliding tile window adapt the supplied Junkrunner64 work by James Lambert. See [Junkrunner64’s MIT license](Junkrunner64-LICENSE.md). [Tiny3D](https://github.com/HailToDodongo/tiny3d) uses revision `53a1965050bf95237671896316f90897822b1337`. See [Tiny3D’s license](Tiny3D-LICENSE.txt). The project uses [Reality Dev Kit](https://github.com/n64brew/realitydevkit) preview revision `69b2092cd429fdd4184dd3c9a7caf8a12a99ec1b` and the [libdragon MIPS64 compiler](https://github.com/DragonMinded/libdragon/releases).

The supplied Stadium decompilation provided instrument layout information. The [music notes](docs/music-ensemble.md) identify the instrument sources. The [Kingambit model](https://sketchfab.com/3d-models/kingambit-sv-2a77f29e48c144cda86e49969d48ceec) by Mariokart07 is licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The N64 adaptation simplifies the mesh and palette and adds material lighting and motion.

The supplied models, illustrations, textures and audio are prototype assets. Keep their provenance with the project. The included engine licenses cover their respective code.
