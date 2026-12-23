# Cartridge checks

Run `./Build.ps1` in PowerShell or `make -j6 check` in WSL. This verifies the cartridge size, region, RTC and FlashRAM flags, linked art, two levels of ground detail, 42 reachable interactions in the original district and 69 MIDI tracks. The host tests cover the clock, controls, movement, story, party format, storage, inventory, encounters, battle rules, battle presentation, progression and rewards. `make -j6 rules` runs the RPG tests separately. These commands need no emulator.

## Through Mikan

See [the route guide](../docs/mikan.md) for the story path, Field trial controls and map regeneration. `make check` runs the journey, shell and outdoor walking checks. The walking test uses equipment and disables random encounters to visit 213 field interactions in 18,796 steps. The story fixture checks the regular and Challenge teams, the Gym puzzle and the return after losing. The conch checks cover both sides of a reload, including the buried pickup at the Shell Box site.

The Route 49 North crossing test covers travel west to Tangelo Island and north to Route 51. In `tests/walk.c`, `test_straits` checks both directions at all 52 open positions on the west edge and 40 on the north edge. Walk, dash and two rotated stick approaches at 8, 20, 30 and 60 Hz give 2,944 crossings. The test checks speed on the crossing frame and follows the camera through the next tick.

To replay the two round trips on the regular ROM with disposable saves, run these commands in the same emulator environment as the other expeditions.

```sh
make build/expedition IslandWalker64.z64
IW_DRAM=4 IW_TIME=46800 /usr/bin/python3 -B tests/expedition.py Tangelo "ride 2 51.5 29.5 -1.570796 1.570796 .16 7.55 419" 26 16,1,4 16,1,4 18,1,4 22,1,4 23 40 16,1,5 22,1,5 18,1,5 18,1,5 16 65
IW_DRAM=4 IW_TIME=46800 /usr/bin/python3 -B tests/expedition.py Route51 "ride 2 82.5 3.5 3.141593 0 .16 7.55 419" 26 16,1,4 16,1,4 18,1,4 17,1,4 27 40 16,1,5 22,1,5 18,1,5 12,1,5 20 66
```

For a timed reversal test, run the following in the same environment.

```sh
make -j6 -f tests/frames.mk Frames.z64 build/expedition
/usr/bin/python3 -B tests/sea_crossings.py
```

The test turns away once near each boundary, crosses and returns twice, and checks the map coordinates at every change. The short and long approaches exercise texture replacement when the player changes direction. It runs both memory configurations by default. Set `IW_DRAM=4` or `IW_DRAM=8` for a single configuration. Timing traces in `build/sea-crossings` use the emulator’s VI counter. They report crossing work separately from the steady camera measurements. A displayed frame can include work that started during the previous refresh.

To replay the walk to the conch from a clean boot, use the regular ROM, the isolated emulator described below and ffmpeg. The `conch` route in `tests/play.txt` uses the default Field trial team and the Sea Map. It finishes when Orange puts the conch in her Shell Box. The video, game sound and 40 native frames go to `build/conch/`.

```sh
IW_TIME=13:00:00 IW_DRAM=4 /usr/bin/python3 -B tests/record.py conch
```

For a controller replay starting at a particular story event, build the small host program that writes isolated saves. The emulator consumes them from `build/expeditions`. Add `IW_FILM=1` with ffmpeg installed to record the game sound and pictures. Each group gives the number of NTSC refreshes followed by any held libretro button IDs.

```sh
make -j6 check build/expedition
IW_DRAM=4 /usr/bin/python3 -B tests/expedition.py conch dig 64 10,0 28 9,0 46 9,0 54 12 12 24 12,0 19 16 15 19 92
IW_DRAM=4 /usr/bin/python3 -B tests/expedition.py senta gym 31 30,4 43 8,0 135
IW_DRAM=4 /usr/bin/python3 -B tests/expedition.py lookout "room 8 19 4 4 3.14" 48 8,0 121 9,1 50 24,5 28
```

The room sweep holds each of 114 views for six frames. It checks repeated visits across a texture bank change, the floor under both lab exits and the edge of the Gym in conversations. It includes the three offline link rooms. The field sweep records 60 day and night views across all six districts. The sight test renders the same instant twice at 1,868 floor positions, including 75 seated positions. The second draw restores Orange while keeping her shadow, the other actors and the whole room unchanged. A difference of fewer than 120 pixels flags possible obstruction. The six gate approaches where furniture or walls once hid her need at least 400 pixels. The test covers the static layout at 13:00. A positive result does not guarantee that every movement or camera transition is unobstructed.

To distinguish a scene change from a sustained slowdown, follow a single location in `pace.py`. This example loads the ranch at 23:00 with six party members and all 600 PC slots filled. Read the last 320 refreshes separately from the initial load.

```sh
make -j6 -f tests/room_view.mk RoomView.z64
IW_DRAM=4 /usr/bin/python3 -B tests/room_view.py
make -j6 -f tests/shores.mk Shores.z64
IW_DRAM=4 /usr/bin/python3 -B tests/shores.py
make -j6 -f tests/room_sight.mk Sight.z64
IW_DRAM=4 /usr/bin/python3 -B tests/room_sight.py
make -j6 -f tests/frames.mk Frames.z64
IW_FULL_PC=1 IW_TIME=82800 build/expedition field 10 85.5 57.5 3 .29 .30 9 >build/ranch-full.flash
IW_DRAM=4 IW_FLASH=build/ranch-full.flash IW_CSV=build/ranch-night.csv /usr/bin/python3 -B tests/pace.py 163 13,0 104 320
```

With the 4 MiB setup and full storage, each location below delivered 160 frames in the final 320 refreshes, one frame every two refreshes. Loading the save took a 14-refresh gap in each run. These are stationary night views from the instrumented emulator. The heap column is the lowest sample across the run.

| Location | Map coordinates | Average frame work | Peak frame work | Free heap |
| --- | --- | ---: | ---: | ---: |
| Mikan Island | 119.5, 72.5 | 30.3 ms | 34.9 ms | 128 KiB |
| Mikan Ranch | 85.5, 57.5 | 30.4 ms | 35.1 ms | 78 KiB |
| Mikan Island | 125.5, 57.5 | 26.5 ms | 31.1 ms | 128 KiB |
| Route 50 | 81.5, 95.5 | 31.3 ms | 36.2 ms | 134 KiB |

## Field travel and transitions

`make rules` runs `tests/rides.c`, `tests/tangelo_walk.c`, `tests/shore_walk.c` and `tests/journey.c`. These cover riding permissions, sample parties, the pre-Surf walk through the shallows, collision along the forest edges, entering a door while pressing A and returning to the field. The ride checks exercise the 12 regular landing areas, both discoveries, reloading and surfacing through a different light well.

Use [the travel guide](../docs/field-travel.md) to test the complete UI with a controller. For a repeatable reef entry on a local ParaLLEl core, run

```sh
make build/expedition IslandWalker64.z64
IW_DRAM=8 IW_TIME=46800 /usr/bin/python3 -B tests/expedition.py Reef "ride 2 91.5 25.5 3.14 4.33 .216 6.4 419" 73 9,0 45 8,0 64 52,12 32,12 45,10 54,10,23 52,10 70,10,20 75,10,21 49 48,4,12 39,4 52,4,23 52,23 48,11 51,11 71,5,11 87,5,11 78,5,11 66,5,11 75,11 68,11 54
```

The `ride` fixture accepts area, X, Z, facing, camera yaw, tilt, distance and a 16-bit species index. Use `IW_DRAM=4` for the smaller memory configuration. The fixture builds disposable cartridge data.

## Save and power-cycle checks

`tests/save.c` exercises the cartridge format, empty and populated teams, status and eggs, all 600 PC slots, backup recovery, rejected writes, menu protections and clock changes. The story test reloads from FlashRAM checkpoints on every starter path.

The host rules also run `tests/save_dump.py` against a complete FlashRAM
image built by the game. It checks both byte orders, 32-bit generation
rollover, invalid sizes, a damaged body, duplicate slots, a bad per-record
checksum under a fresh outer CRC, and refusal to overwrite a backup.
Use [the standalone checker](../tools/verify_save.py) to verify a closed
emulator's FlashRAM file as described in [the save notes](../docs/saves.md).

Use the same isolated ParaLLEl core as the other replays. The power-cycle test starts a separate emulator process for each launch and transfers only the last 128 KiB of the core's frontend save block. The stress pass verifies the 4 MiB trace, the two checksums, and 31,200 bytes of occupied PC records after an N64 write. Files go under `build/power-cycle`.

```sh
make -j6 all build/test_save build/expedition
/usr/bin/python3 tests/cart_restart.py
/usr/bin/python3 tests/cart_restart.py --story
/usr/bin/python3 tests/cart_restart.py --gym
make -j6 -f tests/frames.mk Frames.z64
IW_DRAM=4 IW_TRACE=1 IW_ROM=Frames.z64 /usr/bin/python3 tests/cart_restart.py --stress
```

`--story` starts the regular ROM on a blank 4 MiB setup, plays through
Ivy's lesson, Mom's send-off and the Charmander choice, then saves in
the lab basement. A clean 8 MiB process boots with the test FlashRAM
and the clock set 7.5 hours later. It opens the party and saves again.
Both generations must match except for the play counter and clocks.
The test checks the OT, level and 16-bit Oran Berry and move indices.

`--gym` starts with a generated save in front of Cissy on a 4 MiB setup. It uses a level 100 Dragonite with only Aerial Ace for a repeatable three-turn fight. After the win it saves, reboots the regular cartridge, speaks to Cissy a second time and saves again. Both generations must include the badge, all six Gym trainer flags, one TM49 and a single payout. It also checks the three PP spent and compares all 600 boxed records byte for byte. For the starter balance checks, see `tests/challengers.c`.

The host test interrupts a save at 293 page boundaries while both PC data sectors change. It also tests a partial commit signature, a damaged older generation and temporary or persistent errors on the verification read. To test a ROM upgrade, use a disposable field-test save from the previous ROM with Orange in the field and generations one and two. The source file is read only.

```sh
IW_DRAM=4 IW_ROM=IslandWalker64.z64 /usr/bin/python3 tests/cart_restart.py --upgrade path/to/fixture.flash
```

## Animation and memory checks

`make check` builds `tests/pose_stream.c` and runs the cartridge reader on
all 544 rigs and 79,466 stored keys. It checks forward, reverse and shuffled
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
IW_DRAM=4 IW_TIME=12:00:00 IW_ROM=Features.z64 /usr/bin/python3 tests/animation_sweep.py
IW_DRAM=4 IW_TIME=12:00:00 IW_ROM=Features.z64 /usr/bin/python3 tests/effect_samples.py
IW_DRAM=4 IW_TIME=12:00:00 IW_ROM=Features.z64 /usr/bin/python3 tests/record.py effects
```

The full sweep visits every move ID. The short replay checks singles and doubles in both directions. Add `IW_PICTURE_CHECK=1` for a CRC per picture below the instrumentation strip. Use a distinct `IW_REPLAY_DIR` on each run. The film records 12 moves with a scripted roster and the normal sound engine. The Features test controls are separate from the playtest.

## Original Game Boy calculations

`make -j6 rules` compares deterministic inputs and results with the group hashes in `damage_expected.txt`. To recheck against the original cartridge, build the VibeEmu core in release mode and use the matching `pokeiw.gbc` and `pokeiw.sym` from IslandWalker. The test compiles `iw_damage.rs` in a temporary directory. It runs the original move commands with controlled inputs and supplies the random byte to BattleRandom. The CPU performs the damage roll. No Game Boy code is included in the N64 build.

```sh
make -j6 build/test_damage
python3 tests/damage_compare.py
python3 tests/damage_compare.py --original ~/IslandWalker --emulator ~/vibeemu --jobs 3
python3 tests/damage_compare.py --original ~/IslandWalker --group size --count 128
```

A named group starts its own serial numbers, so its random rolls differ from those in a full run. Use `--write` only when intentionally changing the cases or adopting a new IslandWalker revision. The command requires every standard case to match the original before replacing the hashes.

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
IW_DRAM=4 /usr/bin/python3 tests/model_bank.py
IW_DRAM=8 /usr/bin/python3 tests/model_bank.py
make -j6 -f tests/views.mk Views.z64
IW_DRAM=4 IW_TIME=12:00:00 /usr/bin/python3 tests/field_views.py
```

### Wide camera and sound checks

`tests/field_budget.py` runs 192 camera angles, including the long view
of the Blimp Hangar. It records the frame time and mesh construction
counters. The first frame includes any cold loads after a camera cut.
By frame six, all 192 angles stay under 33.3 ms without rebuilding a
single stationary tree. The worst warm view improved from 60.9 to
25.3 ms. Set `IW_COMPARE` to the previous `render.csv` to compare all
1,152 pictures below the counters.

The extended sweep uses `CoastBudget.z64` with the field renderer's
release optimization flags. It covers 30 locations at 12 bearings each,
including both approaches to the channel, the Mikan Gym and mounted
views with partner Lapras and Gholdengo. The measured span is the field
draw. For full frame timings with input and music, use `tests/pace.py`.
Each run writes screenshots and a CSV to the selected output directory.

`tests/effect_bank.py` uses the real PI transfers and sound mixer. The
53 field cues and 106 move effects use 1,024-sample blocks. They store
first differences modulo 256. The packer uses LZ4 when it saves at least
a 16-byte DMA line. Together the banks occupy 2,168,080 bytes on the
cartridge. The same cues in the uncompressed IWF2 and IWSX formats took
3,072,720 bytes. Both mixers produced `f5f9a7ca` across all 3,066,671
samples, the stereo music under each jingle and 256 extra blocks with
overlapping cues and cries.

```sh
make -j6 -f tests/field_budget.mk FieldBudget.z64 CoastBudget.z64
IW_DRAM=4 IW_TIME=12:00:00 /usr/bin/python3 tests/field_budget.py
for ram in 4 8; do
    IW_DRAM=$ram IW_TIME=12:00:00 IW_ROM=CoastBudget.z64 \
        IW_REPLAY_DIR=build/coast-$ram /usr/bin/python3 -B tests/field_budget.py
done
make -j6 -f tests/effect_bank.mk Sounds.z64
IW_DRAM=4 /usr/bin/python3 tests/effect_bank.py
```

## Safari rules

`tests/safari.c` covers 4,968 factor and mood cases across all 552 source records, plus 1,200 last-Ball turns, full storage and cancellation. `tests/practice.c` takes the four commands through the title, lobby and actual battle menu. An optional check runs the original Game Boy routines with the same inputs and compares all nine outputs and the 21 shake thresholds. Use the same original checkout and emulator as the damage comparison.

```sh
make -j6 build/test_safari
python3 -B tests/safari_compare.py --original ~/IslandWalker
IW_DRAM=4 IW_TIME=12:00:00 /usr/bin/python3 tests/record.py safari
```

## Move art

`tools/capture_moves.rs` records the original OAM graphics and the object pivot of each visible tile in paired `.oam` and `.axis` files. Pass the game directory, `build/fx/anchored` and `1-569 13:1 19:1 76:1 91:1 130:1 143:1 289:1 338:1` to the compiled tool. With the extracted sound sources in `build/fx/raw`, run `python3 tools/move_fx.py ~/IslandWalker --check`.

After the first build, run `python3 tools/move_fx.py --compact --check`. To generate just the move bank in a fresh checkout, run `python3 tools/move_fx.py --compact` first. The 946,976-byte host reference lives in `art/moves.bin`. The cartridge loads 89,968 bytes of indexed timelines with a largest expanded record of 2,208 bytes. The move test replays the original painter on the host and checks the timing, effects, sound, impact and lightning counts for every frame of all 577 timelines. See `docs/move-timelines.md` for the layout.

## Replay on a local ParaLLEl core

Put `parallel_n64_libretro.so` in `.sdk/test` or set `IW_CORE_DIR` to the directory containing the core. The tests run on Linux Python with ctypes, ParaLLEl RSP, single-threaded Angrylion, the dynamic recompiler and a 640 × 240 scanout with doubled horizontal pixels. Use `IW_DRAM=4` or `8`. `IW_TIME` changes the emulator process's time zone for a chosen boot time.

Run these checks on a fresh release build. The first two use only the controller and the visible or audible output. The first compares 40 pairs of models in both palettes. The second checks all 67 song names, track labels, audio output, muting and the return to Battle Practice.

```sh
IW_TIME=12:00:00 IW_DRAM=4 /usr/bin/python3 tests/mega_view.py build/mega
IW_TIME=12:00:00 IW_DRAM=4 /usr/bin/python3 tests/music_room.py
make -j6 -f tests/features.mk Features.z64
IW_DRAM=4 /usr/bin/python3 tests/music_sweep.py
IW_DRAM=4 /usr/bin/python3 tests/animation_sweep.py
```

For the complete Music Room loops and a read-only check of the game's audio queue counter, use `tests/ensemble_capture.py --watch-starves` followed by `tests/ensemble_listen.py`. The commands and album comparison options are in `docs/music-ensemble.md`.

The Features cartridge fills all 600 PC slots. The first sweep plays each score during a doubles battle and checks for silence or clipping in a sample from each. The second plays the move previews in order, checks their frame serials and saves sample images and `build/animation-stress/timings.csv`. The animation run takes much longer. Scores and animation runs share a memory budget with the party, PC and render buffers.

### Field performance and audio

```sh
make -j6 -f tests/frames.mk Frames.z64
IW_DRAM=4 IW_TIME=22:00:00 IW_CSV=build/run.csv /usr/bin/python3 tests/pace.py movement
IW_DRAM=4 IW_TIME=12:00:00 IW_CSV=build/hangar.csv /usr/bin/python3 tests/pace.py hangar
IW_DRAM=4 IW_TIME=12:00:00 IW_CSV=build/duo.csv /usr/bin/python3 tests/pace.py megaduo
IW_DRAM=4 IW_TIME=12:00:00 IW_CSV=build/safari.csv /usr/bin/python3 tests/pace.py safari
IW_DRAM=4 IW_TIME=20:30:00 IW_FLASH=build/power-cycle/story.flash /usr/bin/python3 tests/pace.py 170 270 14,5 22 17,4 76 12,0 95 18,12 28
IW_DRAM=4 IW_TIME=12:00:00 IW_CSV=build/loop.csv IW_AUDIO=build/audio-loop.raw /usr/bin/python3 tests/pace.py loops
IW_DRAM=4 IW_TIME=22:00:00 IW_CSV=build/nightloops.csv IW_AUDIO=build/audio-night.raw /usr/bin/python3 tests/pace.py nightloops
python3 tests/verify_music.py
python3 tests/verify_music.py --night
```

The last two commands need NumPy. They check the audio stream for continuous sound, stereo separation, loop timing and mute recovery. Windows Python can read the same files after the WSL runs. The optional `--clips` flag overwrites the short classic excerpts in `preview/Music/Original/`. For current arrangements use the Music Room capture workflow above.

[Controller replays](play.txt) list NTSC refresh counts and held buttons. The first group includes boot and warmup. The instrumented ROM writes a serial, reported memory size, work time, position, delta and sampled free heap into the displayed image. A gap of two video intervals means one new frame every two NTSC refreshes. The instrumented build also checks for audio starvation.

The release with the CI4 title, 30 resident palms and sideline trainer meshes gave the following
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
export IW_DRAM=4 IW_TIME=12:00:00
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
IW_DRAM=4 /usr/bin/python3 tests/clock_screen.py
IW_DRAM=4 /usr/bin/python3 tests/clock_screen.py long
IW_DRAM=4 /usr/bin/python3 tests/clock_screen.py long-fallback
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

The sky test samples the still camera outside Orange’s house and counts the two small clusters of pulsing stars. Use `tour`, `animation`, `movement`, `foliage` and `idles` at noon for the daytime clips. Output goes to `build/<route>`, with `build/daycycle` for the clock video. The optional `make -f tests/views.mk Views.z64` build supports posed comparisons. D-left from the initial portrait steps through the exteriors. Only the playable and hardware ROMs are full-size cartridges.

## Console diagnostics

```sh
make -j6 -f tests/hardware.mk IslandWalker64-Hardware.z64
python3 tools/check_rom.py IslandWalker64-Hardware.z64
```

The status strip gives RDRAM size, rounded display fps, minimum sampled free heap in KiB, audio starvation count and the source clock. A custom island time leaves the source reading alone. The regular playtest has no diagnostic strip. For a console test, compare a full turn at night, the run into Route 49, the two bridge crossings, map travel, music loops and one time boundary. Record the cartridge, RTC support and memory size with any slow scene.

For the optional Khronos validation install `gltf-validator` under `.sdk/gltf` and run `node tests/check_gltf.cjs` from the root.
