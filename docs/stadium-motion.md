# Stadium models and battle motion

The two supplied US Stadium cartridges provide 251 base models, their
body clips, and their separate expression tracks. IslandWalker64 selects
an imported motion when a move resolves. Accuracy, damage, move category
and the critical roll remain in the battle engine.

## Species and forms

Pass **IslandWalker IDs** to `monster_load`, `monster_load_gender`,
`monster_load_field`, `monster_icon`, and `cry_start`. There are 552
gameplay IDs. National numbers are used inside the archive importers.
Mew and Unown have IslandWalker IDs 417 and 418. The national range
152–200 maps to IDs 151–199, and 202–251 maps to 200–249.
The partner starters keep IDs 484, 485, and 486 when they use the
Dratini, Eevee, and Pikachu rigs.

| Cartridge file | Contents of the [v8 build](rom-compression.md#geometry-in-v8) | Bytes |
| --- | --- | ---: |
| `monsters.bin` | 251 Stadium rigs, one field Wingull, 274 mappings including partners and forms | 12,435,904 |
| `mega.bin` | 29 dedicated low-poly models covering 31 form IDs | 541,088 |
| `pbr.bin` | 105 playable ID mappings and 16 female model variants | 5,454,528 |
| `forms.bin` | 142 model records for regional forms and later species | 3,459,488 |
| `party.ci4` | Color party icons with both sizes and palettes | 199,600 |

All 552 gameplay IDs, including the 50 Mega Evolutions, have 3D models.
The [inventory](models-needed.md) lists shared models and palettes.
`tools/interface/sprite_bank.py` checks all four model directories in battle
lookup order. The 88,480-byte `filesystem/monster.icons` reference stays
in the source tree. The ROM builder verifies the 552 color icon mappings
against the available rigs and ships only `party.ci4`. Regenerate the
reference after a lookup change. The [rig guide](rig-bank.md) explains
how to replace one rig, including its aliases.

The Stadium importer applies material-specific normal, shiny and form
palettes from `tools/creatures/stadium_shiny.py`. Valencia Butterfree uses ID 471.
The nine Valencian forms at IDs 472–480 also use `tools/creatures/stadium_valencia.py`.
Oddish keeps its blue body and two of its five leaves turn orange. A second
material groups those two joint chains so the color follows each leaf
throughout the animation. Gloom, Vileplume and Bellossom have red rings
on their flowers. Paras and Parasect carry the markings on pink caps.
The Bellsprout line shares amber bodies, pale peach lips and yellow-green
leaves. The shiny variants keep the markings with their own colors.
`tools/party_icons.py` maps the same patterns onto the original party tiles.

The separate Mega file takes priority
for IDs 502–531 except 515 and includes 550 and 551 for the local Steelix
and Victreebel forms. These meshes come from the user's supplied Mega
archives, with reduced geometry, small texture atlases, and motion adapted
from the corresponding Stadium species. Mega Kangaskhan, ID 515, loads its own mother and child
from `forms.bin`. The mother uses the warm Stadium colors and shading.

For the 16 supported female Battle Revolution variants,
`monster_load_gender` maps the original ID to a private lookup slot
560–575. The gameplay ID stays unchanged in saves, icons and cries.
The mapping lives in `src/pbr_gender.inc`. The renderer reserves these
slots exclusively for the model bank.

## How the supplied game chooses a motion

The first US cartridge stores **a move table for each species**. The first 165
records correspond to move IDs 1 through 165. Each 16-byte record selects a
skeletal clip, a face script and timing data. Clip IDs are local to a model.
The table can reuse the same motion for several moves.

For example, Charmander uses clip 3 for Scratch, 4 for Tackle and 5 for
Quick Attack. Ember and Growl both use its clip 6. Rattata uses clip 3
for both Tackle and Quick Attack. Classifying a move as physical or special
would lose those distinctions.

The address of a move record in the two supplied images is
`base + (dex - 1) * 0xB90 + (move_id - 1) * 16`. The base is
`0x70D3A0` in US revision 0 and `0x70E6B0` in US revision 2.
The two images contain matching data for the 151 ordinary species here.
The separate model archive begins at `0x920000` and `0x919000`,
respectively.

These references are paths in the supplied `pokestadium-master.zip`.

| Evidence | What it establishes |
| --- | --- |
| `src/2E460.c` line 635, `D_80075BD0` | Species table offsets start at 0 and advance by 0xB90. |
| `src/fragments/62/fragment62.h` lines 171–204 | The first 165 records occupy 0xA50 bytes. Additional records follow. |
| `src/fragments/62/fragment62_2EC3C0.c` lines 356–376 | The species number selects the data block. Stadium has an alternate Pikachu branch. This prototype uses ordinary Pikachu. |
| Same file, `func_843033E0`, lines 646–669 | The move index is the move ID minus one. Byte 0 selects the skeletal clip, byte 1 the face script, and byte 6 the starting frame in this path. Face value 255 means no script. |
| Same file, `func_843037CC`, lines 742–795 | A hit can select the opponent's record 168 at +0xA80. The original logic can also choose idle or a special state. |
| `src/fragments/62/fragment62_2F3CB0.c` lines 1604–1619 and `fragment62_2EC3C0.c` lines 150–162, 1173–1217 | The collapse sequence dispatches record 167 at +0xA70. |
| `src/fragments/62/fragment62_309ED0.c` lines 913–937 | The collapse handler stops advancement near the end of the selected record. |
| `src/1C720.c` lines 71–96, `src/17300.c` and `src/18140.c` lines 7–16, 76–85 | The model descriptor has independent skeletal and texture-animation tables. The latter selects texture pages by frame and channel. |

The pose checks agree with the tables. Charmander's record 168 is a
backward tumble followed by a recovery. Its record 167 ends in a face-down
collapse. Butterfree uses clip 4 for the hit and 5 for the collapse, whereas
Rattata uses 5 and 4. Assuming a fixed ordering of the last two clips would
reverse these reactions for some species.

## Stadium 2 and Johto

The supplied `NP3E` revision 0 cartridge stores each species' 270
records as 20-byte rows. For national number N, read two big-endian
32-bit words at `0x1718000 + 16*N`. They give a relative offset from
`0x1718000` and a length of `0x1530`. Rows 0–250 select the first
251 moves. The importer uses row 254 for hit and 253 for faint.
Those two clip IDs agree with the earlier game's reaction and collapse
records for all 151 Kanto species. The Johto interpretation follows
that shared layout and animation inspection.

The geometry and motion archives start at `0x27ED000` and `0x2D7D000`.
Both use directory index N+1. `gs_fragment` expands the compressed
fragment and rebases its motion pointers before reading joint tracks
and texture scripts.

## The IslandWalker64 selection

`tools/stadium_actions.py` records three-bit body cues for 251 species
and 251 moves. For a Kanto actor, moves 1–165 come from the first game
and 166–251 from Stadium 2. All Johto selectors use Stadium 2. A cue
requests the primary, alternate or extra attack, a still pose, or an
automatic fallback. The importer preserves a signature motion where it
can, then favors the most widely used unrepresented animation.
The table has 63,001 entries. Of those, 58,755 retain the source body
selector or still cue and 4,246 use the automatic fallback.

These examples show the source clip numbers, which are local to each
species. Most idles use clip 0. The extra attack is stored when available.

| Species | Primary | Alternate | Extra | Hit | Faint |
| --- | ---: | ---: | ---: | ---: | ---: |
| Bulbasaur | 2 | 3 | 5 | 7 | 6 |
| Charmander | 4 | 5 | 6 | 8 | 7 |
| Squirtle | 3 | 5 | 4 | 9 | 8 |
| Butterfree | 2 | 3 | — | 4 | 5 |
| Pidgey | 2 | 4 | 3 | 6 | 5 |
| Rattata | 2 | 3 | — | 5 | 4 |
| Pikachu | 6 | 5 | 4 | 12 | 11 |
| Nidoran ♀ | 2 | 3 | — | 5 | 4 |
| Nidoran ♂ | 2 | 3 | — | 5 | 4 |
| Bellsprout | 3 | 4 | 2 | 6 | 5 |
| Gyarados | 2 | 4 | 3 | 6 | 5 |
| Eevee | 2 | 4 | 5 | 7 | 6 |
| Dratini | 2 | 3 | — | 5 | 4 |
| Chikorita | 2 | 5 | 6 | 3 | 4 |
| Cyndaquil | 6 | 5 | 2 | 3 | 4 |
| Totodile | 6 | 5 | 2 | 3 | 4 |
| Celebi | 2 | 2 | — | 3 | 4 |

Thirteen Johto species use a single attack clip for all moves. Across
the two games, 159 species have a third distinct attack. Moves beyond
the table or missing an imported selector go through `move_action` and
the automatic handling in `src/duel.c`. That path normally chooses the
primary gesture for physical moves, the alternate for special moves,
and a small sway, hop or still pose for status moves. The battle scene
handles explicit exceptions and move effects separately. If a caller
asks the renderer for an unavailable extra attack, it uses the primary.

### Battle stances

Blastoise's 59-frame clip 0 closes the shoulder plates and retracts
the four barrel sections. Clip 1 has the same breathing cycle with
the plates open and cannons deployed. `blastoise_idle` uses clip 1
and adjusts the torso, head, shoulders and gun mounts so the head
and both barrels clear the shell in the rear doubles camera.
The original recoil, firing and collapse animations still control
the cannons during those moves.

The Johto fire starters have unlit resting poses in Stadium 2.
`fire_starter_idle` attaches each flame mesh to its original socket
and samples a lit portion of the corresponding attack. The importer
removes the attacker's body movement from those joints and overlaps
five samples to fit two flickers into each breathing cycle.

| Species | Source clip | Source frames, inclusive | Standby flame scale |
| --- | ---: | ---: | ---: |
| Cyndaquil | 5 | 32–56 | 61% |
| Quilava | 6 | 55–89 | 84% |
| Typhlosion | 7 | 13–47 | 85% |

The four rigs ease into their revised stances over the last three
recovery samples. Cyndaquil also dims and relights its spikes during
its run back. All four keep the original faint poses. These changes
cost 39,712 bytes on the cartridge with no additional actor memory.

## Timing and recovery

Call `monster_play(side, motion, seconds)` once at the event boundary
with the same seconds clock passed to `monster_draw`. The call returns
the duration and never waits for playback. A new event can interrupt
the current motion.

| Motion | Samples | Duration | End |
| --- | ---: | ---: | --- |
| `MONSTER_ATTACK` | 27 | 0.9 s | Resume idle |
| `MONSTER_CRITICAL` (alternate) | 33 | 1.1 s | Resume idle |
| `MONSTER_HIT` | 21 | 0.7 s | Resume idle |
| `MONSTER_FAINT` | 42 | 1.4 s | Hold last pose |
| `MONSTER_EXTRA` | 27 | 0.9 s | Resume idle |
| `MONSTER_RETURN` | 13 Stadium or 27 Battle Revolution | 0.42 s | Resume idle |
| `MONSTER_IDLE` | Source loop | 0 returned | Reset to idle |

The 30 Hz timeline limits extreme camera-dependent root motion,
shortens repeated rolls, and preserves the original expressions and
tail flame. The renderer blends from the previous pose over the first
three frames of a new action. The model selector named
`MONSTER_CRITICAL` can also be chosen for an ordinary move.

Stadium clip 1 aliases idle for 235 of the 251 species. The importer
extracts recognizable strides from charges or recoveries on 47 rigs.
`STRIDES` lists the local clip and the two source frame numbers for each
one. Charmander uses clip 4 frames 66–74, Bulbasaur uses clip 7 frames
87–93, and the two Nidoran use clip 5 frames 87–99 and 86–93. The
importer centers the gait, keeping vertical footwork. The battle scene
supplies the horizontal return from knockback. Stadium rigs with a stride
use 163 action frames, and other Stadium rigs use 123 or 150.
Battle Revolution uses the fifth track for a run when available.
An unavailable return leaves the current motion intact and returns zero.

## Cartridge and memory

The three model files use **24,457,072 bytes** including motion.
The v5 encoder removes 10,401,824 bytes from the previous
34,858,896-byte set without changing a decoded pose or model. No
resolution, timing, color or character changes are part of that saving.
The source models and conversion intermediates stay off the cartridge.

### Meshes and textures

The intermediate v4 writer in `tools/formats/monster_codec.py` packs already-built model
records. Temporary v3 model caches remain reusable. The geometry is
reordered into Tiny3D joint pairs with the same winding, UVs, normals,
joint ownership and singleton vertices. The raw header and resident
sizes remain readable. The upper half of the flame offset records the
LZ4 block length. A zero length denotes a verbatim mesh. The loader
expands the block in place using part of the still-empty texture area.

Each material and expression page uses the most compact of exact
RGBA5551, indexed colors or an independent LZ4 block, with a 2,176-byte
scratch limit for compressed data. The final eight bytes of an LZ4 page
are stored separately to absorb the SDK decoder's possible eight-byte
overcopy. Expression changes update the active face texture in place.
The finalizer in `tools/formats/monster_compact.py` shares identical pages
and removes the 31 redundant Stadium mappings that the separate Mega
bank already supplies. An extra field rig in `monsters.bin` and a
separate battle rig in `pbr.bin` both refer to Wingull.

### Seeking animation

`tools/monster_motion.py` encodes 79,474 samples. A compact index
identifies the offset of each key and whether it starts a group.
Each joint has a reference chosen for that rig. Between checkpoints,
the decoder uses the previous pose and the motion of that reference
to predict the current joint. It then applies exact corrections.
The fixed integer rANS tables in `src/motion_tables.inc` are shared
across the four banks. Unprofitable keys stay uncompressed.

`src/pose_stream.h` holds two adjacent poses for interpolation and
a separate outgoing sample for the three frames of action blending.
A cold request reads at most four records. Nearby requests can reuse
both decoded keys without another transfer. Four 4,320-byte caches
sit after the 32 KiB matrix and vertex ring in a 64 KiB terrain buffer
that is idle during battle. The effect masks have a separate 7,680-byte
area at offset 51,200. The buffers return to the terrain when the
battle ends. A field model takes its own cache from the heap.

`make check` tests forward, reverse and random seeks in C. To check
every byte against an archived v4 set, point the verifier at those
four files. The expansion command writes a fresh directory and
leaves the playable v8 set alone.

```sh
python3 tools/monster_motion.py --tables --check
python3 tools/monster_motion.py --expand --output build/expanded
python3 tests/pose_stream.py --reference build/expanded
```

### Drawing the actors

Load or replace actors between completed frames. Four independent slots
use 37,152 bytes each. Two slots fit in each 74,304-byte terrain
loan. The effects buffer starts in the gap after the room atlas. Call `monsters_begin` with the
shared vertex ring and `monsters_eye` for the current camera, then
`monster_draw` for each loaded slot. Capacity is measured in individual
vertices. The first 22 KiB of this 32 KiB buffer hold matrices, billboards
and flames. If the next draw cannot fit, the game waits for the RSP before
reusing the beginning of the buffer. The remaining 10 KiB hold four small
mesh prefixes. The v8 encoder groups odd vertices with their joints and remaps
the strip indices before compression. The loader supports older
batches by doing that work on demand. It pads odd runs
to full pairs for DMA. The next run overwrites the unused vertex on the
RSP. The first few whole batches go into the prefix so the rest of the
model can expand safely in place. The largest prefix in the four banks
uses 2,464 bytes of its 2,560-byte allowance, including the terminator.
The four initial rigs in the doubles replay use 298 vertex loads per
frame, down from 394.
Complete the frame before reusing the ring or expression pages.
Call `monsters_unload` after the last completed frame. A same-slot,
same-species, same-color load is cached. Use `MONSTER_IDLE` to restart
an identical actor after a faint.

### Reusing draw commands

For staged slots, the renderer can record the repeated Tiny3D mesh and
texture commands into an RSPQ block. The skeleton segment points to the
current slot's freshly transformed matrices. The padded vertex pairs stay
in place for the lifetime of the model.
The block retains no poses. A separate expression page, a change in
lighting mode, or a failed memory check uses direct drawing. Replacing
an actor, entering the field, or unloading the scene frees the blocks.
Field actors allocate no command cache.

The cache cap is 40 KiB across all actors. A recording requires 17 KiB
of spare space in the cap, enough unfragmented memory, and a further
48 KiB of free heap. The largest individual recording for the current
roster was 16,480 bytes across both lighting modes. The largest total
in the eight distinct doubles teams tested was 33,056 bytes. Check the
maximum recording again when adding much larger rigs.

An idle can skip rendering when its whole bounding sphere is outside
the current view. The current maximum vertex distance from half-height
is 1.731 heights across all idle keys, including flame extents. The
runtime allows 1.84 heights plus 0.03 world units. Verify that bound
when adding a new model. Attacks, recoil and collapse can extend
farther and always follow the normal draw path.

### Cartridge tests

The isolated 4 MiB test loaded four matching actors in both colors
for all 552 gameplay IDs and 16 female variants. The motion sweeps
also exercised turns, attacks, hits, returns and form swaps. Across
those 5,438 frames the optimized output matched the previous renderer
pixel for pixel outside the test counters. Three more 240-frame runs
checked distinct teams, a forced 64,000-byte free heap, and changing
light. All matched the original pixels. The low-heap run used direct
drawing throughout. Repeated field transitions and explicit unloads
returned the heap to its starting level.

After those renderer checks, a separate 1,056-frame run compared
the four revised battle stances with their prior poses from the
front and rear. It covered both colors in the command camera, the
attack and hit transitions, recovery, faint and return to idle.

In the 2,066-frame roster sweep, rendering and cry mixing averaged
8.44 ms and peaked at 17.22 ms. A separate test used eight different
four-actor teams with the battle camera and the same stage positions.

| Camera or event | Before command caching and matrix changes | After |
| --- | ---: | ---: |
| First draw including capture | 6.83 ms | 7.75 ms |
| Command view after the first frame | 7.42 ms | 4.40 ms |
| Attack | 7.24 ms | 4.05 ms |
| Reaction camera | 3.75 ms | 2.07 ms |
| Close-up | 7.15 ms | 3.19 ms |

These figures cover the isolated renderer on an emulator. They exclude
cold mesh loads, scenery, battle UI, music and move effects. Physical
console performance is unverified.

## Wingull on the roof

IslandWalker 254 (National 278) comes from the supplied Battle Revolution archive. It contains
the rigged `camome.dae` bind pose and textures, without animation clips.
`tools/creatures/wingull.py` collapses redundant wing loops, keeps the forked tips,
closes the beak against the face, and omits the tongue and inner mouth.
The 686-triangle source becomes 218 triangles with eight joint transforms.
It costs 5,888 bytes on the cartridge, including 55 streamed poses, and
12,576 bytes of actor heap including the seek cache and joint prefix. This field actor has one color set and no battle
actions. Staged Wingull uses its separate Battle Revolution battle rig.

The departure animation uses the supplied shoulder, wrist, tail and foot
pivots. An eight-frame cycle at 30 Hz gives a half-stroke every eight
original 60 Hz ticks. The wings unfold, flap, glide and beat again for the climb.
Pass elapsed seconds from 0 through 1.8 to `monster_draw`. Time zero holds
the perch and time at or after 1.8 holds the last flight pose. The field
script moves the body center and controls yaw, with +Z pointing toward
the beak. Full wingspan is three times the height argument. While perched,
the feet are 0.151 times that argument below the center.

## Regeneration

Use the supplied US cartridge archives, the Wingull ZIP and the Mega
source directory. The Stadium command looks for the other cartridge and
Wingull beside its first argument. `--stadium2` and `--wingull` can
override their paths. The Stadium and Mega commands use Python, NumPy,
Pillow and the project's local mesh simplifier.

```powershell
python tools/stadium_models.py "$HOME/Downloads/Pokemon Stadium (USA).zip" --check
python tools/mega_models.py "$HOME/Downloads/Pokemon Stadium (USA).zip" --source reference/Full-Poly/Mega --check
python tools/stadium_actions.py "$HOME/Downloads/Pokemon Stadium (USA).zip" "$HOME/Downloads/Pokemon Stadium 2 (USA).zip" --check
```

The Stadium importer also accepts the preserved `Full-Poly` directory
containing `Stadium`, `Stadium-2` and `Wingull`. Check the 3D bank first
because the party icon generator samples its palettes. The second command
also needs the original party sheets in `reference/Party-Icons` under
the archive root.

```powershell
python tools/stadium_models.py ../IslandWalker64-Archive/reference/Full-Poly --check
python tools/party_icons.py --check
```

The Battle Revolution assembler uses the same `cartridge_bank` finalizer.
Run the icon check with WSL system Python, Pillow and the original IslandWalker
checkout. Omitting `--check` regenerates the corresponding file.

```sh
/usr/bin/python3 tools/battle_sprites.py ~/IslandWalker --check
```

The [cry bank](legacy-cries.md) covers all 418 base species and their forms.
