# Battle Revolution effects on IslandWalker64

The supplied US Battle Revolution game contains a separate archive for
every move from Pound (1) through Shadow Force (467). The particle art,
camera calls and timing markers live alongside the move scripts. Creature
animation lives in the distinct SDR model archives. A projectile can use
the same creature gesture as a different move while changing nearly every
visual cue.

The optional local gallery includes `Battles/Island-Moves.mp4` with game audio. The `build/pbrfx/` paths below refer to earlier experiments in the separate archive.

The cartridge includes the 277,232-byte **combined bank** under
`filesystem/pbrfx.bin`. It supplies textures and props for 460 of
IslandWalker's 569 move IDs. Five more use actor or camera cues. The
other 104 use [3D effects with similar motion](move-analogs.md) on their own IslandWalker schedules. Each preview runs on the same
clock as an ordinary battle and holds HP constant. Damage, targeting,
sound, multi-turn attacks and status changes stay under IslandWalker
control. These are adaptations of selected effects for the N64.
They do not execute the Wii game's effect scripts.

### Early experiments

The 36-second motion study is `build/pbrfx/Move-study.mp4`. The
silent test includes six projectile shots, six prop examples and five
camera or actor effects. Each of the 17 moves has a chapter marker.
All shots came from isolated 4 MiB N64 emulator tests. Run
`/usr/bin/python3 reel.py` from `build/pbrfx` in WSL to join the three
verified clips again with FFmpeg.

## What was recovered

| Input | Verified contents |
| --- | --- |
| `wzx_waza_001.fsys` through `wzx_waza_467.fsys` | 73,501,760 bytes. Each has one TCOD script. Altogether these archives contain 955 particle bundles, 11 standalone SDR entries and 5 ancillary records. |
| Per-move particle resources | 4,880 individual textures, 159 sequences, 134 nested SDR resources and 479 resources with the `rp` header. The individual textures and sequences contain 7,087 image frames. |
| `wzx_extend.fsys` and `fight_common.fsys` | 120 more particle bundles and 992 more image frames. |
| All decoded textures | 8,079 frame occurrences reduce to 552 distinct pixel images. |
| IslandWalker lookup | 465 moves have a corresponding script. The base bank includes 458 moves with texture layers. The combined option covers 460. |
| `report/pbrfx.bin` | 262,048 bytes. 326 image groups store 565 frame positions, including all frames of each selected sequence. Some groups reuse the same source pixels. The 2,383 layer records reuse those groups. |

The five mapped moves without a visual layer in either version are
Agility, Double Team, Splash, Nature Power and Role Play. Their actor
and camera handling is in `src/stage_gestures.inc`. Spikes and Tickle
use geometry in the Wii game. Their N64 layers are in the combined bank.

For Rollout, Present, Spit Up, Weather Ball, Gyro Ball, Trump Card and
Grass Knot the scripts call `loadresourcefromextend`. Their source file
IDs resolve into `wzx_extend.fsys`. The report retains alternative loads
for each slot. The compact bank uses the first ordinary case, except that
Weather Ball uses its no-weather case and Grass Knot uses size class 3.

### Move numbers

Indices are **IslandWalker move IDs**. The names come
from the move enum in `src/battle_data_ids.inc`. All 95 positive move
constants in the supplied decomp's `include/ds/constants/moves.hpp`
agree after normalizing underscores and excluding subscript IDs.

| Battle Revolution move ID | IslandWalker ID |
| --- | --- |
| 1–265 | Same number |
| 266 Follow Me | Unmapped |
| 267–269 | Subtract 1 |
| 270 Helping Hand | 569 |
| 271–381 | Subtract 2 |
| 382 Me First | Unmapped |
| 383–467 | Subtract 3 |

Use the existing game effects for later moves without a mapping. For
example, IslandWalker 465 is Work Up. Looking up raw Battle Revolution
465 would incorrectly select Seed Flare.

## Evidence and limits

The work-in-progress decomp has useful resource layouts and part of the
battle dispatch code. It does not provide a complete visual player.

* `include/gs/GSfsys.hpp` at line 134 defines the FSYS entry file ID.
  `src/gs/fsys/GSfsys.cpp` at lines 761–878 describes its LZSS window.
  The importer uses the project's existing local FSYS and LZSS readers.
* `src/ds/battle/battle_controller.cpp` at lines 797–816 prepares a move
  animation with the move ID, attacker and defender. The IO command in
  `src/ds/battle/battle_io_command.cpp` at lines 318–320 forwards it.
  `src/ds/battle/battle_display.cpp` at lines 1192–1212 and 2261–2269
  queues the task and clears the command. Those routines alone do not
  describe what appears on screen.
* `include/gs/render/GStexture.hpp` at lines 39–53 gives image dimensions
  and mip pointers. The particle files omit the SDR mip byte count, so
  the importer bounds each image by its containing texture or frame and
  computes its length from the pixel depth. The GX decoder handles I4,
  I8, IA4, IA8, RGB565, RGBA8 and CMPR in this set.
* `src/gs/scene/GSparticle.cpp` shows particles tracking a scene node's
  position, rotation, scale and velocity. The script opcodes and emitter
  fields below are interpretations verified against the supplied data.
  They are not official API names.

### Script controls

`tools/pbr_effects.py` walks TCOD chunks without running any imported
code. FTBL supplies names and program counters in 32-bit words. HEAD
repeats the counters. CODE contains instructions. Identical duplicate
declarations appear in some tables. An ordered unique function map
handles those declarations.

An opcode 0x10 carries a source line, 0x02 supplies typed literals,
0x13 supplies a small signed integer, 0x04 writes a variable, 0x07 calls
a named function, and 0x09 calls a numbered service. Literal arguments
are pushed in reverse order. The combination of explicit function names,
resource IDs, cross-references and wait patterns supports the following
interpretation.

| Script family | Count | Evidence |
| --- | ---: | --- |
| Phased | 253 | `setting`, `phaseatk`, plus an explicit `phasedmg` call on 207 scripts. Source and target effects can run on separate threads. |
| Contact | 130 | `actwazastart`, `actstartrun`, `actendrunattack` and `phasecamera`. |
| Cast | 68 | `strsetting`, `streffect` and a normal or prayer camera. |
| Press | 12 | `initpressparam` and related squeeze handling. |
| Aerial | 3 | Fly, Bounce and Shadow Force use the sky-up path. |
| Toss | 1 | Seismic Toss has its own camera and contact handling. |

For phased moves, `battlemain` writes the usual attack alignment marker
to global 15, the attack-phase wait to 16, the delay **after the camera
cut** to 20, and a damage-camera span to 21. `phaseatk` waits on global 16.
`damage` waits on global 20 before triggering the target reaction.
`setatkmotionparam` uses the creature's own motion marker to calculate
a start offset from global 15. `thmotionatk` either waits or starts a clip
partway through. Camera templates are selected by the script in globals
3 and 4. The report lists actual references assigned to those variables,
including split and double-target alternatives.

| Move | IW ID | Attack camera | Target camera | Attack marker | Cut | Target delay | Nominal contact |
| --- | ---: | --- | --- | ---: | ---: | ---: | ---: |
| Ember | 52 | shoot 02 | shoot 02 | 1.50 | 2.70 | 1.10 | 3.80 |
| Flamethrower | 53 | breath 01 | breath 01 | 1.50 | 2.70 | 1.00 | 3.70 |
| Water Gun | 55 | shoot 01 | shoot 01 | 1.50 | 2.30 | 0.50 | 2.80 |
| Ice Beam | 58 | beam 01 | beam 01 | 1.50 | 2.50 | 1.40 | 3.90 |
| Hyper Beam | 63 | beam 01 | beam 01 | 1.50 | 2.50 | 1.00 | 3.50 |
| Razor Leaf | 75 | homing 01 | homing 01 | 1.50 | 2.10 | 0.60 | 2.70 |
| Thunderbolt | 85 | homing 01 | homing 01 | 1.50 | 2.60 | 0.30 | 2.90 |
| Shadow Ball | 247 | shoot 02 | shoot 02 | 1.50 | 2.50 | 0.65 | 3.15 |
| Water Pulse | 350 | shoot 02 | shoot 02 | 1.50 | 2.30 | 1.00 | 3.30 |
| Aura Sphere | 393 | shoot 02 | shoot 02 | 1.50 | 2.20 | 0.80 | 3.00 |

Times are interpreted as seconds within the attack and target phases.
Nominal contact adds the cut and target delay. Actual playback can also
wait on messages, synchronize threads or take conditional branches.
The 30 Hz compact table rounds each marker separately.

For example, **Flamethrower** sets its markers on TCOD lines 155–158,
starts effect and camera threads on lines 176–177, then starts the
target threads on lines 184–185. The four particle slots refer to FSYS
IDs `002a0a00`, `002e0a00`, `002d0a00` and `002c0a00`. Their playback
order is different from the order in which the entries occur in the
archive. Lines 99 and 107 start the warm-up and stream after 0.5 and 1.5
seconds. The target thread stops the stream at its start, plays the
incoming effect, then launches a separate impact one second later.
Service 0x2D.16 behaves as play and 0x2D.17 as stop. Wait 0x00.11 is
observed in these sequences. Unknown or branch-dependent waits remain
unassigned.

### Creature roles

Motion-role numbers are semantic requests. For instance, the names
`kime`, `damage` and `tackle` occur at different raw clip indices on
Bulbasaur and Charmander. Tackle's `setpokeparam` calls `setmotion(2,
11, 10)`, Scratch uses `(3, 12, 10)` on its ordinary path, and Mega Kick
uses `(4, 13, 10)`. The latter two arguments feed attachment queries.
Phased scripts usually start at role 1. Some test a model number before
calling `setatkmotionparam`. There are 166 direct equality checks of
this kind in 78 scripts. Thunderbolt requests role 5 for Pikachu, and
Aura Sphere requests role 5 for Lucario and Mewtwo. The model numbers in
those conditions are PBR's species numbers.

The actual role-to-clip resolver is not present in the supplied decomp.
Keep the cartridge's current model-specific body selectors and treat
these roles as hints. Complex species tests, the full particle simulation,
the RP resources, the complete camera paths, and Wii audio are outside
this importer. The separate scene reader handles nested SDR geometry.

## Cartridge layout

All integers are big-endian. Offsets are relative to the beginning of
the file. Each move and layer record occupies 16 bytes. The bank's
16-byte header contains magic `PFX1`, a 16-bit count of 570 move
slots, a 16-bit stride of 16, a 32-bit image offset and a 32-bit file
length. In the base version the two offsets are 47,264 and 262,048.
The combined version uses 47,344 and 277,232. Always read these fields
from the header.

Read a move at `16 + 16 * island_move`. An all-zero slot means no source
match. A valid move with zero layers can still provide script hints.

| Offset | Size | Move field |
| ---: | ---: | --- |
| 0 | 4 | Absolute offset to layer records, or zero |
| 4 | 2 | PBR move ID |
| 6 | 1 | Family in the order none, phased, contact, cast, press, aerial, toss |
| 7 | 1 | Layer count, 0–6 |
| 8, 9 | 1 each | Attack and target camera indices in `summary.camera_names`, zero if unavailable |
| 10 | 1 | Motion role, 255 when unavailable or conditional |
| 11 | 1 | Flags. 1 calls the target phase, 2 selects among camera alternatives, 4 has a still-motion condition, 8 has motion branches, 16 loads the extension archive, 32 adjusts timing in `setting`. |
| 12–15 | 1 each | Phased attack marker, cut, target delay and camera span in 30 Hz ticks. 255 means unavailable. |

For other families offset 12 can hold a pre-action wait, and 15 the cast
script's minimum wait. Neither conveys a hit time in those families.
Some scripts use a camera or motion conditional. The compact camera
selection prefers a single-target template. All recorded assignments,
overrides, slot IDs and individual particle events are in `effects.json`.

| Offset | Size | Layer field |
| ---: | ---: | --- |
| 0 | 2 | Image offset in 16-byte units |
| 2, 3 | 1 each | Width and height |
| 4 | 1 | Frame count. Successive images are contiguous. |
| 5 | 1 | Bit 0 selects RGBA5551 over I4. Bit 1 marks a strip. Bits 2–3 are 0 for unspecified, 1 for attacker or 2 for target. |
| 6–8 | 3 | First RGB color key |
| 9–11 | 3 | Last RGB color key |
| 12 | 2 | Source image-group identifier in the report |
| 14, 15 | 1 each | Explicit play and stop ticks relative to that layer's phase, 255 if unavailable |

Most layers are intensity masks. Set alpha from the I4 texel and use
the recorded tint as primitive color. Colored layers retain RGBA5551
art. The original particle record's fourth color byte is not treated as
alpha. The report retains all observed key colors and normalized key
positions, including the second color track. The compact layer chooses
a bright readable node when several use the same image. Some masks are
quadrants. Rotating four copies of image 95 around the lower-right
texture corner produces the ring used in the Shadow Ball example.

An image frame has `w*h/2` bytes for I4 or `2*w*h` for RGBA5551. DMA
from `(page16 << 4) + frame_index * frame_bytes` after validating the
directory and ordinal. A frame is at most 2,048 bytes. At most 7,680
bytes are needed for one frame of every selected layer of a move. The
average over the 458 textured moves is 2,847 bytes. Reuse pages that
have not changed. As with the actor mesh, finish the draw before reusing
a DMA buffer that the graphics processor may still read.

## Integration

`src/stage_pages.inc` reads a cue and up to six layer descriptors when the
move changes. It fetches the active image for each visible layer by DMA.
The renderer keeps repeated frames and ignores pages it doesn't draw.
The 7,680-byte cache sits in terrain memory freed for the battle.
Entering the field invalidates the pointers before a ground tile is reused.

`src/stage_particles.inc` draws after the opaque models have written depth.
The masks use the same depth test without updating it. Trails can disappear
behind an arm. Strikes attach to a target in either lane and a spread move
can show impacts on several targets. The actor's posed joint supplies the
launch point. The subject's body center and shadow range set the other end.

The original attack clock drives each effect. A phased projectile can use
the ratio of the recorded ready cue to the target delay plus cut. Its hit
still lines up with `MoveFx.strike`. Charge phases and moves without a
mapped layer keep the original paths. The small models in
`src/stage_shapes.inc` give Swords Dance, Wrap and Thunder a clear
silhouette even at 320 by 240. Prop and camera gestures use the same
viewpoint and animation time as the body.

## Rebuild and verification

Only the compact bank needs to ship. The JSON report, game archives and
decoder are offline authoring inputs or diagnostics. The Python tools use
NumPy, Pillow and the existing local Battle Revolution readers. Reading
an RVZ additionally needs Zstandard support.

With all dependencies in one environment, run these from the project root.

```sh
python tools/pbr_effects.py build/pbr/models.rvz
python tools/pbr_effects.py build/pbr/models.rvz --check
```

The tested local setup splits Zstandard support in WSL from the Windows
Python image tools. The first pass only reads the 469 named asset files.
The second pass can run without access to the RVZ.

```powershell
wsl.exe --exec bash -lc '/usr/bin/python3 tools/pbr_effects.py build/pbr/models.rvz --stage build/pbrfx/wzx'
wsl.exe --exec bash -lc '/usr/bin/python3 tools/pbr_effects.py build/pbr/models.rvz --stage build/pbrfx/wzx --check'
python tools/pbr_effects.py build/pbrfx/wzx
python tools/pbr_effects.py build/pbrfx/wzx --check
```

The generated files are `build/pbrfx/report/pbrfx.bin` and
`build/pbrfx/report/effects.json`. The importer verifies texture and
sequence boundaries, opcode references in the analyzed functions, all
slot-to-page references, zero fallback records, and complete, gap-free
image coverage. Both local checks passed byte for byte.

Run `python tools/pbr_effects_preview.py` to regenerate the
offline layer catalogue from those
two files with Pillow. Search by name or append `#m53` to the page address
for Flamethrower. Add `--moves 53 55 85 --out build/pbrfx/three.html`
to inspect just those IslandWalker move IDs. The catalogue shows each
mask at its initial tint and loops the stored frames at 15 Hz for
comparison. Hover over a card for its source, dimensions and end tint.

An isolated 4 MiB libdragon test in `build/pbrfx/qa.c` loaded every move
slot and exercised all 565 stored frames. The first 795 frames checked
the layer gallery, including the multi-frame groups. A second 360-frame
pass used six live Stadium attackers, projected strips and billboards
on a diagnostic stage. It fitted the imported marker ratios to two-second
test shots and applied representative paths and tints. The gallery
averaged 0.635 ms per frame. The two-actor tests averaged 3.47 ms
excluding asset-load frames, peaking at 5.43 ms. Including model loads,
the peak was 26.45 ms. These figures exclude the full field, HUD, and
sound. Real N64 performance remains unverified.

The study in `build/pbrfx/` includes six native samples and a silent clip.

## Motion props and the combined bank

A separate reader handles geometry that the particle image importer skips.
`tools/pbr_effects_scenes.py` reads all 11 standalone SDR clips and all
152 particle model references. The latter include 134 references in move
archives and 18 more in the two support archives. Their binary payloads
reduce to 57 distinct pages. These mesh studies
and motion samples use neutral lighting.
The report `build/pbrfx/scenes/scenes.json` names the move, FSYS entry,
slot, face count and original clip where available.

* Standalone type 4 uses GSobjectData, model nodes, bones and animated
  visibility. Hand gestures include both model nodes even when a whole
  glove has collapsed to zero size. The Metronome and Taunt masks omit
  the collapsed one. The standalone scenes also include Substitute,
  the two flying mascots of Lovely Kiss and Sweet Kiss, and the space
  and planet spheres of Seismic Toss.
* Particle mode 1 starts with the same version word but stores a rigid
  GSmodelData pointer at byte 28. Parsing it like a character reads
  texture dimensions as strings. The static reader follows the actual
  display lists and checks corner indices. This recovers Spikes, both
  sides of Bite, sword parts, the wave surfaces and other effects.
* The optional overlay rasterizes the active glove loops and a single
  four-point Spikes mesh into I4 masks. It uses the original vertices,
  normals derived from the posed triangles, a fixed orthographic camera
  and an adapted light. The glove tint scales the shared ivory material
  from `#cccbbe` to `#fffeee`. Spikes uses a cool steel tint `#c1d7ee`.
  The overlay bakes the gestures and leaves their placement to the game.

| Standalone output in `build/pbrfx` | Bytes | Mapped slots with layers | Image groups | Frames | Layer records |
| --- | ---: | ---: | ---: | ---: | ---: |
| `report/pbrfx.bin` | 262,048 | 458 | 326 | 565 | 2,383 |
| `props/pbrfx.bin` | 24,336 | 6 | 6 | 39 | 6 |
| `merged/pbrfx.bin` | 277,232 | 460 | 332 | 604 | 2,388 |

Use **one combined bank** to save 9,152 bytes over the separate pair.
Its PFX1 lookup is unchanged. The first image begins at byte 47,344.
A prop occupies layer 0 for each of the six moves below. The original
Taunt drops its last dark accent, key 26, to keep the six-layer cap.
That image remains available for other moves. All other layers preserve
their order, keys and image data. The merged bank retains the 7,680-byte
maximum for all layers of any one move. Prop keys are 335–340 inclusive.
A direct key-indexed cache needs at least 341 entries.

### tiny3D placement guide

The dimensions in the last column are 320×240 screen pixels for the
two-actor study. Project the actor's center after posing, using
`t3d_viewport_calc_viewspace_pos` and the viewport with which the actor
was drawn. The world point is `(x, y + h*monster_center_height(slot), z)`,
scaled by `SCALE` for the viewport. In the study, a positive X offset
points toward the other actor. Reverse it for the other side. Positive Y
points down. Scale the dimensions with the projected body height in
wider shots. Keep the hands near their assigned actor in doubles. Skip
billboards behind the camera and clip rectangles to the active viewport.

| IW ID and use | PBR ID | Key | I4 dimensions × frames | Loop ticks at 30 Hz | Placement in the test |
| --- | ---: | ---: | --- | ---: | --- |
| 118 Metronome | 118 | 335 | 32×32 × 8 | 20 | Above caster, Y −70, width 81. Key 97 gives fingertip sparkles. |
| 187 Belly Drum | 187 | 336 | 32×16 × 6 | 13 | Caster, X +13 and Y +6, width 95. Animate the notes from 93 and mirror the rim from 98 on alternating beats. |
| 191 Spikes | 191 | 337 | 32×32 × 1 | Static | Draw five copies, widths 16–19, starting three ticks apart. Arc each for 22 ticks to the opposing ground plane. |
| 268 Taunt | 269 | 338 | 32×32 × 6 | 10 | Caster, X +41 and Y −43, width 49. Ring 279 follows the hand. Accent 267 appears above the target. |
| 569 Helping Hand | 270 | 339 | 32×16 × 8 | 10 | Above the **ally**, Y −67, width 94. Pulse rim 98 at the clap. |
| 319 Tickle | 321 | 340 | 32×24 × 10 | 50 | Target, Y +5, width 108. The compact test fits this cycle into 43 ticks. |

All props preserve texture aspect. For each loop, use
`frame = (elapsed_ticks * frames / loop_ticks) % frames`. Sample
Spikes at frame zero. These cycles exclude the entrance and exit. The
test ramps size up and down over six ticks. The timings and hand
placements fit the shortened N64 shots. The original cast timelines
allow species-specific offsets.

The reference role and local time fields remain in their original
30 Hz units. The prop start/stop values describe the standard branch.
Metronome's `streffect` (TCOD lines 103–163) waits 0.6 s plus 0.4 s
before starting its glove for most species. Belly Drum (lines 95–127)
uses 0.8 s plus 0.5 s. Helping Hand (lines 83–114) uses 1.0 s plus
0.5 s in the usual case. Taunt starts the prop in `threadeftatk`
(lines 96–111) after global 15. Tickle instead attaches to
`gethitmodel` in `threadeftdmg` (lines 102–112), then waits for the
clip length before hiding it. Spikes starts its launch bundle in
`threadeftatk` at line 98. The overlay's 255 stop for Spikes leaves
trajectory and lifetime with the runtime. No clip timing changes an
IslandWalker battle result.

Use one aligned frame buffer per currently visible layer. The largest
prop mask is 512 bytes. Hold repeated frames, then upload a new one
only when the source index changes. The test uses bilinear filtering,
a dark offset silhouette at approximately (+1,+1.4) pixels, and an
ivory foreground. `RDPQ_COMBINER1((PRIM,ENV,TEX0,ENV),(TEX0,0,PRIM,0))`
uses half-strength foreground color as the environment, preserving
interior light and avoiding dark edges. The six arrangements are in
the archived `build/pbrfx/merged/qa.c`. See its
`shot`, `prop`, `accents`, and `ring` functions.

### Reproducing the optional props

Run these after the ordinary report build. The scene report and layer
catalogues are optional inspection steps. The combined bank only needs
the baseline report and the six relevant local archives for generation.

```powershell
python tools/pbr_effects_scenes.py
python tools/pbr_effects_scenes.py --check
python tools/pbr_effects_props.py --merged build/pbrfx/merged
python tools/pbr_effects_props.py --merged build/pbrfx/merged --check
python tools/pbr_effects_preview.py --source build/pbrfx/props --out build/pbrfx/props/Hands.html
python tools/pbr_effects_preview.py --source build/pbrfx/merged --out build/pbrfx/merged/Battle-layers.html
```

Run the standard-library check below on a packaged bank with no other
assets available. It verifies all direct move IDs, fallback rows, gesture
keys, image formats, references, contiguous ranges and the 7,680-byte
cache bound. The optional `--parts` comparison checks that all clocks,
selected layers, tints and individual image bytes survived the merge.

```powershell
python -S tools/pbr_effects_verify.py build/pbrfx/merged/pbrfx.bin
python -S tools/pbr_effects_verify.py build/pbrfx/merged/pbrfx.bin --parts build/pbrfx/report/pbrfx.bin build/pbrfx/props/pbrfx.bin
```

The original report and both optional banks passed byte comparisons.
The standalone prop ROM verified 39 masks. The merged 4 MiB test
verified all 604 image frames in 828 gallery frames and rendered 360
more frames with live actors. It averaged 0.647 ms per gallery frame
and 3.584 ms per two-actor frame after asset loads. The peak after
loading was 5.49 ms. The largest frame including asset load took
26.52 ms. These are isolated emulator measurements. The overlay
adapts the original gestures to new shots. It omits full Wii material
playback, scene cameras, sound, and the game interface.

The combined examples and silent clips are in `build/pbrfx/merged/` and `build/pbrfx/props/`.

### Five script-only moves

Agility, Double Team, Splash, Nature Power and Role Play each have a lone
TCOD resource in the move archive. Their merged records correctly have
zero texture layers. The following actions come from the source
`threadeftatk` functions. Timings are virtual script waits. Platform
scheduling can quantize them. Names for obscured engine calls are
inferred from their arguments.

| IslandWalker move | Source evidence | Native adaptation |
| --- | --- | --- |
| 97 Agility | PBR 97, lines 93–128. Five position vectors describe home and the four signed horizontal directions. A five-step loop targets the next point and wraps to home. Both motion duration and additional pause use 0.15 s. | Follow the route on XZ with a short echo at departure. Return to the exact actor root. |
| 104 Double Team | PBR 104, lines 118–165. After a 0.5 s wait, the position loop expands for 60 steps, then contracts for 60. Index modulo three selects center, positive displacement or negative displacement. The wait operand is 0.01 s. | Draw two translucent offsets from the same rig and one fully opaque center. This keeps the three positions visible at 30 Hz. |
| 150 Splash | PBR 150, lines 110–159. The standard branch pairs three 0.3 s rises and falls. Scale vectors are (0.95, 1.10, 0.95), (1.05, 0.90, 1.05), then (1, 1, 1) on landing. | Wrap the posed body in a temporary parent matrix. Use a parabola for each hop and scale around the feet. |
| 266 Nature Power | PBR 267, lines 70–77. The sole effect thread invokes visibility setup and camera calls with a 2.7 s transition. | Sweep toward the caster. Resolve any follow-up attack using the combat engine's actual choice. |
| 270 Role Play | PBR 272, lines 78–116. The script aligns the target to the caster, starts a gray color ramp using 128-valued channels, then fades back. The waits are 1 s, 1 s and 1.5 s. | Draw a fading target over the caster while keeping the live target at its own root. |

The isolated renderer in `build/pbrfx/actors/qa.c` demonstrates these
adaptations without new actor slots. `echo` uses
`RDPQ_BLENDER_MULTIPLY_CONST` with a constant alpha from
`rdpq_set_fog_color`. Its push and pop restore the caller's mode. Draw
the persistent actor last so its most recent launch socket stays valid.
Keep repeated draws of the same slot on the same seconds value to avoid
changing pose buffers under the RSP. For Splash, keep the fixed-point
parent matrix alive until the draw completes. The test uses one matrix
and waits every frame.

The 4 MiB run rendered five 72-frame samples. Warm two-actor frames
averaged 3.23 ms for Agility, 3.41 ms for Double Team, 3.05 ms for
Splash, 2.82 ms for Nature Power, and 3.80 ms for Role Play. The peak
after loading was 5.29 ms. The actor gestures add no image bytes.
The production implementation shares the actor slots and time stamp
used by the rest of the arena.

The archived `build/pbrfx/actors/` folder includes the shot study and silent test clip.
