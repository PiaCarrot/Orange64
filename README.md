# IslandWalker 64

Wake up in Professor Ivy’s class, choose a starter on Valencia Island and follow Orange through Tangelo Jungle to Cissy’s Gym on Mikan Island. This Nintendo 64 playtest covers **the first badge**, with 12 outdoor areas, Altering Cave and 35 interiors.

[Controls](release/Playtest.txt) · [Story route](docs/mikan.md) · [Surf, Fly and Dive](docs/field-travel.md) · [Battle rules](docs/wild-battles.md) · [Build and tests](#build-the-cartridge)

**Building from Orange64?** [Build the cartridge](#build-the-cartridge) to create `IslandWalker64.z64`. The repository includes the packed game assets. You can build and run the tests without the original games or the optional authoring archive.

## Start playing

Open `IslandWalker64.z64` as an NTSC cartridge. Use an emulator with low-level RSP and RDP support. The automated replays use ParaLLEl N64 with the ParaLLEl RSP and single-threaded Angrylion. The game targets 30 fps at 320 × 240. Physical console testing is pending.

**8 MiB of RDRAM is recommended.** The Expansion Pak gives the landscape a longer view, holds more of the next coast near crossings and lets you see detailed buildings from the air. The 4 MiB path uses a shorter view and simpler buildings in flight. Both run the same 64 MiB cartridge.

| Title button | Where it takes you |
| --- | --- |
| A or Start | Continue or start the story. Set the time and weekday, meet Mom and visit Ivy Research. |
| Z | Field Test outside Orange’s house. Try the Sea Map, partner Lapras, Pidgeot and the field moves. |
| R | Battle Practice. Edit a rental team, test moves or take your team outside with Field trial. |

To visit Mikan directly, press **Z** at the title, then **Start → Right three times → Down → A** outside. In the story, Tracey’s quest in Tangelo unlocks Surf. Fly and Dive are available in the two test modes. See [field travel](docs/field-travel.md) for takeoff, landings, underwater controls and the two hidden oranges.

## On foot

| Action | Control |
| --- | --- |
| Walk or run relative to the camera | Tilt the stick a little or a lot. With the D-pad, hold B to run. |
| Spin and pose | Circle the stick for about two seconds, then release. |
| Talk, inspect, collect, enter a door or use a field move | A |
| Orbit / tilt / face north | C-left and C-right / C-up and C-down / Z |
| Close or high view | Hold R or L |
| Advance a message | A or B |
| Open the sea chart | Start |

On the chart, left and right change districts. Up, down or R select a destination. A travels when the route and map permit it. C-up opens the party, C-down the Bag and Z the PC. C-right toggles the music. B or Start resumes play. Open the PC and press Up once, then A to toggle Challenge Mode.

- **Try the reef.** Start Field Test. Face open water and press A for Surf. Swim into deep water and use Dive. Hold L for a side view, or L and C-up to see Orange holding her breath. Rise with R inside a shaft of light to surface.
- **Look behind the Blimp Hangar.** Choose Pidgeot from the party and use Fly. The stick steers, R climbs and Z descends. Press A when you see Land. Start offers a return to the departure point.
- **Find the Shell Box** on the beach south of Ivy Research. Look for four blue conches on Valencia, Route 49 North and Route 52. Dig helps with the buried shell.
- **Visit the bathhouse** across the Mikan bridge. Walk the bamboo path under the overhead camera. In the Thicket you can take control of the camera again.

### Island time

Press **Start → C-left** for the island clock. Left and right preview dawn (04:00), morning (06:00), day (10:00), afternoon (15:00), sunset (17:00), dusk (19:00) and night (20:00). L and R adjust hours. Up and down adjust minutes. C-up and C-down change the [weather](docs/field-weather.md). Try Falling Stars after dark, then enter a battle under the shower.

Press A to apply, B to cancel or Z then A to return to the source clock. Save to keep a custom time. With a working real-time clock the game reads local time on startup. Without one, a new game starts at noon and Continue resumes the saved hour and weekday. The island clock advances during menus and dialogue. Custom time changes the game’s offset. The SDK can start a stopped cartridge clock during detection.

## Battles

For doubles, press **R** at the title, then **Right → A** for Blue and Red. Choose Battle. Use Z to arm Mega Evolution for an eligible partner, choose a move and target, then give the other partner an order. B backs up one selection. The story through Mikan uses singles.

At a command prompt, press R to change focus. Hold L to hide the menu. Move left or right to orbit and up or down to zoom. Press C-up for status or move information. In trainer fights, A advances the challenge, EXP and prize messages.

| Practice option | How to use it |
| --- | --- |
| Form viewer | C-up in the lobby. Switch groups with C-up and C-down, change pairs with left and right, select motions with up and down, turn with C-left and C-right, or press Z for shiny colors. |
| Music Room | C-down in the lobby. Choose one of 69 arrangements and press A. |
| Move viewer | Choose a move with the D-pad. Z and C-right change the attacker and target. C-up switches sides. |
| Safari | Left once on the first row, then A. Pick a wild species and try catching it with 30 Safari Balls. |
| Field trial | Take a copy of My team to Route 49. Return via the PC with C-down then A. |

The cartridge includes 193 trainer teams, 569 moves, 208 named abilities, 633 items and 51 Mega or Zenith entries plus Partner Dragonite. All 552 species and form records render in 3D. Some share geometry. See the [model inventory](docs/models-needed.md), [battle rules](docs/wild-battles.md) and [move effects](docs/pbr-effects.md) for coverage.

## Saving and updating

Press **Start → L** outside or **Z → L** indoors. Choose Save and wait for confirmation. Starting over leaves the existing save in place until you confirm Replace. The Z field test can be saved on an empty cartridge and cannot overwrite a story save. Rentals and their Field trial are temporary.

The [save format](docs/saves.md) uses 128 KiB of FlashRAM separate from the ROM. It keeps the party and 30 boxes of 20 slots. Party records use the original 49-byte layout with separate 16-bit species, item and move indices. Trading and link rooms are offline.

Close ares normally and keep the `.flash` and `.rtc` files when replacing the ROM. Boot the new game and select Continue. Old emulator states can restore earlier program code. The [backup checker](docs/saves.md#checking-an-emulator-backup) verifies both banks. If a write fails, choose Load backup and save again.

## Build the cartridge

Use x86-64 Linux or WSL with Git, a native C/C++ toolchain, GNU Make, curl, Python 3, tar and dpkg-deb. Choose a path without spaces for the SDK Makefiles.

```sh
git clone https://github.com/PiaCarrot/Orange64.git
cd Orange64
```

On Windows with WSL installed, run `.\Build.ps1` from PowerShell in the cloned folder. On Linux or inside WSL, run

```sh
bash tools/bootstrap.sh
make -j6 check
python3 tools/check_rom.py IslandWalker64.z64 --budget
```

The first build downloads and verifies the compiler, Reality Dev Kit and Tiny3D under `.sdk/`. The resulting `IslandWalker64.z64` appears at the root of the checkout. `make check` verifies the ROM, exercises game rules and checks the packed assets. The [test guide](tests/README.md) covers controller replays, frame timing, sound and the optional hardware diagnostics build.

Git tracks the inputs in `art/` and `filesystem/`. Make generates seven more files in `filesystem/` for effects, interiors, motion, moves, flight routes, scenery and shoreline views. [The ignore rules](.gitignore) cover those outputs, the SDK, `build/`, ROMs, playtest archives and emulator saves. A normal build leaves the checkout clean.

For a release comparison, build in a fresh checkout. The SDK setup and the game Makefile normalize paths in the cartridge's debug symbols. Prebuilt SDK libraries from an older setup can retain absolute paths, which change the checksum even if the game code and assets match. To check both release images after `make -j6 check`, run

```sh
make -j6 -f tests/hardware.mk IslandWalker64-Hardware.z64
sha256sum -c release/SHA256SUMS.txt
```

### Authoring files

The optional local library lives in `IslandWalker64-Archive` beside the project. Override it with `IW_ARCHIVE`. It holds full-resolution source files, music exports, emulator recordings and earlier revisions. Open `preview/index.html` inside that library for the local gallery. The source tree excludes SDK installations, the library, personal saves and compiled ROMs.

- [Map generation](docs/mikan.md#rebuilding-map-data) covers the six districts, terrain banks, room tiles and buildings. The [ride notes](docs/field-travel.md) describe the flight tiles and underwater mesh.
- [Elaine](reference/Elaine/README.md) remains a separate reference for Orange. `tools/orange.py` reads the frozen base. See [Stadium motion](docs/stadium-motion.md), [Battle Revolution conversion](docs/pbr-motion.md) and [cries](docs/legacy-cries.md) for the Pokémon assets.
- [Music and instruments](docs/music-ensemble.md) covers the arrangements, instrument bank and playback checks. [Save data](docs/saves.md) covers the cartridge format and recovery.

## Sources and credits

The original Valencia layout uses IslandWalker revision `125ef2ba6598a145ee359628b11f4cbc867c0582`. Tangelo through Mikan, the new events and indoor data use `dc2ab13c3a1f7d349097b45c83136dbdfd1a9dcd`. The earlier battle and story import uses revision `1e5e31b8ff7adea24c2ee4111c36d29d61c0054b`. Orange is based on the supplied illustration, game sprites and adjusted Elaine model. The islanders use the supplied trainer models and IslandWalker’s trainer art. Outdoor lighting uses seven palette sets from IslandWalker. The in-game day colors are the reference for all blends.

Terrain traversal and the sliding tile window adapt the supplied Junkrunner64 work by James Lambert. See [Junkrunner64’s MIT license](Junkrunner64-LICENSE.md). [Tiny3D](https://github.com/HailToDodongo/tiny3d) uses revision `53a1965050bf95237671896316f90897822b1337`. See [Tiny3D’s license](Tiny3D-LICENSE.txt). The project uses [Reality Dev Kit](https://github.com/n64brew/realitydevkit) preview revision `69b2092cd429fdd4184dd3c9a7caf8a12a99ec1b` and the [libdragon MIPS64 compiler](https://github.com/DragonMinded/libdragon/releases).

The supplied Stadium decompilation provided instrument layout information. The [music notes](docs/music-ensemble.md) identify the instrument sources. The [Kingambit model](https://sketchfab.com/3d-models/kingambit-sv-2a77f29e48c144cda86e49969d48ceec) by Mariokart07 is licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The N64 adaptation simplifies the mesh and palette and adds material lighting and motion.

The supplied models, illustrations, textures and audio are prototype assets. Keep their provenance with the project. The included engine licenses cover their respective code.
