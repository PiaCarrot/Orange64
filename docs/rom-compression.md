# Making room on the cartridge

Measure the last byte used inside the ROM. Standard builds are padded to 64 MiB. The optional extended RMG test image is 128 MiB. A smaller distribution ZIP saves download time but does nothing for cartridge capacity.

## Planning new content

Run `make budget` at the root of a normal SDK checkout. Keep a copy of the previous ROM outside the build directory. After adding content, use the following command to see changes, including alignment and code.

```sh
python3 -B tools/check_rom.py IslandWalker64.z64 --compare previous.z64 \
    --terrain --rigs --limits build/field_capacity.json
```

The limits file comes from the matching source checkout. Omit `--limits` for an older ROM. The report uses the actual DragonFS directory, the end of the last file and the terrain and model directories inside the ROM. The image length on disk stays 67,108,864 bytes.

### Planning the remaining campaign

Run `make planner` and open `build/Cartridge.html` in any browser. Everything is inside that file. Supply `COMPARE=/path/to/previous.z64` to the same target for deltas. The planner reads the actual packed files, capacity counts from the compiled field tables and a checked-in [IslandWalker survey](../tools/landmarks.json). Change the example region sizes and the allowance for new scripts, people, music and interiors to see how much still fits. No ROM or save is modified by changing the sliders.

The Red Kanto group in the supplied GBC source has 47 map sections, 36 distinct landmark IDs and 12,691 blocks. At the current outdoor terrain cost per source block that works out to **about 9.70 MiB for ground alone**. The measured range between districts is substantial. This estimate excludes new flight coverage, objects, interiors, story content and battles. The example sizes for the southern islands, northern mountains and remaining challenges are editable planning assumptions.

### Locations, visits and travel

IslandWalker resolves a group and map number through `GetWorldMapLocation` in `home/map.asm`. The header supplies a landmark byte for the catch record. `data/maps/flypoints.asm` separately pairs destinations with visited spawns. The source survey found 375 map slots covering 364 distinct headers and 11 legacy aliases. The headers use 85 of the 128 defined landmark IDs. The GBC has 16 Fly spawns. IDs 254 and 255 are reserved for gifts and events.

In the planner’s **Landmarks** tab, choose Orange 64, IslandWalker GBC or Red Kanto. Search by location, script name, landmark number or hexadecimal GBC map key. For instance, the old Pallet Town slot `08C7` leads to `RedPalletTown` at `0C01`. Both count toward the same landmark, 78. The six Safari Zone maps share the Fuchsia City landmark. If each of the 47 sections receives its own Orange 64 field ID, the total rises from 51 to 98 of 251, leaving 153. All 36 landmark IDs are already defined.

In Orange 64 the field area controls movement and remembers a visit. A district groups the streamed terrain and its persistent event masks. The landmark supplies the catch label used in the summary and on a transferred Pokémon. For example, Route 55 and its cove share landmark 18. Route 49, Route 49 North and the Blimp Hangar share landmark 2. Each outdoor landing checks its own visit. The three Mt. Navel floors preserve the GBC special location value zero. Underwater catches use landmark 127.

The **IslandWalker GBC** view also estimates IDs for the complete source catalogue. It matches 50 field maps and 67 rooms to the 364 distinct headers. It keeps the Hangar exterior, Hangar interior and Kinnow Mail Store in their existing N64 slots. Those three have no GBC header. Existing assignments take priority over the environment type, so the Radio Tower’s dungeon floors still count as rooms and Navel Gym still counts as a field.

If each of the other 247 headers received one slot and only gates and interiors used room slots, the totals would be **183 of 251 fields and 184 of 255 rooms**. That leaves 68 field and 71 room IDs. This estimate includes the 47 Kanto sections. It counts even placeholder headers. A shared underwater layer or separately scripted preview may never need a dedicated field. Areas beyond the current source need their own estimates.

When importing a new area, append its stable field ID and choose the existing GBC landmark where appropriate. Run `make check-landmarks GBC_SOURCE=/path/to/IslandWalker` against the matching checkout. The check covers field sizes, the landmark roster and the generated encounter bindings. After reviewing actual additions, run `python3 -B tools/landmarks.py /path/to/IslandWalker --refresh`. A refresh rejects renumbered or removed IDs, which would silently relabel existing catches. Only the optional comparison and refresh require the GBC source.

### What will the next island cost?

The current 4,569 sectors use 13,675,290 bytes across 20 districts. Districts can hold several areas. The median district costs about 593 KiB for terrain. The range is wide. Kinnow costs 440,656 bytes and Fukuhara Cave costs 1,388,672. Budget separately for scenery, the Sea Map, flight pages, people, buildings, encounters and story scripts. Reusing an existing model or score avoids charging the full asset twice.

Check these constraints before adding content.

- **World layout** — The game currently uses 51 of 251 ordinary field IDs, 20 of 128 district snapshots, 69 room IDs and 68 of 516 ordinary trainer flags. The [extended save record](saves.md#extended-world-record) activates only when needed. Four special landings and open sea have separate IDs. The archive switches from IWS1 to IWS2 above 32 districts so repeated far-tile flags always belong to the right district.
- **Flight** — There are 1,101 current pages. The default layout holds 1,279. The [wide layout](#fly-texture-streaming) holds 4,095. Run `make check-growth` to exercise both layouts and the largest world save.
- **Scenery** — Count the entire district. Valencia has one palm and 103 prop slots left. Mikan has room for 13 more trees and Sunburst has three free event bits. A busy district does not reduce the capacity of another one. Run `make budget` after baking.
- **Creature banks** — The main bank uses 252 rigs with a 537-entry lookup. The packed format allows up to 4,095 rigs per bank. The game also needs matching species data and lookup entries. Other banks count independently. Two IDs that share a rig can use the same geometry and motion. The largest current rig uses all 37,152 bytes of a single runtime slot. Every rig gets to reuse that slot. A larger model needs an explicit memory review. See [editing one rig](rig-bank.md).
- **Recordings** — Preview the intended codec before adding a recording. [Cry previews](legacy-cries.md) show the aligned ROM cost and the editable bank size. DED and IMA remain separate choices. The extra packet compression applied during the build is lossless.

### Cartridge savings since the boutique and Transfer Pak build

The standard playtest used 52,580,433 bytes before this pass. Its current total is 46,366,657 bytes. This leaves 20,742,207 bytes (19.78 MiB) inside the 64 MiB image.

| Group | Bytes recovered |
| --- | ---: |
| Four creature model banks | 3,063,872 |
| Maps and streaming pages | 1,127,632 |
| Score pages and instruments | 429,517 |
| Field sounds and move effects | 399,520 |
| Boot, program, symbols and tables | 285,180 |
| Trainers, clothing and motion | 488,288 |
| Cry packets | 136,416 |
| Text and game data | 134,176 |
| Party icons and reference art | 88,480 |
| Move graphics | 67,856 |
| DragonFS directory and alignment | 5,598 |
| Title artwork moved out of the executable | −12,759 |
| **Net** | **6,213,776** |

The packed streams retain the existing samples, poses, texture detail and collision results. The chart rebuild also updates the Kinnow, Mikan, Thicket and Fukuhara sheets. The executable uses the pinned SDK's host encoder with a longer match window when the required objects are available. The ordinary SDK compressor remains the fallback. Use `--program build/IslandWalker64.elf` to check that the boot loader's compressed payload expands to the linked bytes.

The field renderer handles each open texture page inline. Opening a batch and waiting for the RSP during a spill are shared operations. Size optimization is local to selected scenery routines. The latest 360 warm camera positions cost at most 33.0 ms in the test core. The 2,160 field frames matched the earlier renderer below the counters. These numbers measure rendering alone on the emulator.

### Extended RMG test

Use `make rmg128` for a local `IslandWalker64-RMG128.z64`. This optional image carries the same content and uses the same save storage. Regular builds and playtest packages remain capped at 64 MiB. The checker requires an explicit `--extended` for 128 MiB.

An address probe on RMG 0.9.2 read distinct markers below and above 64 MiB, including the last 16 bytes of a 128 MiB image. DragonFS opened its only test file above 127 MiB. The two actual RMG images also reached the same opening sequence. The local ParaLLEl core accepted the 64 MiB probe and rejected the larger file before boot. Physical cartridge compatibility is unverified. Keep the ordinary build for general testing.

## Earlier menu and animation changes

| Payload | Space recovered |
| --- | ---: |
| Home terrain | 245,383 bytes |
| Other districts, nearby sectors | 996,944 bytes |
| Other districts, distant sectors | 110,448 bytes |
| Stadium textures and expressions | 315,520 bytes |
| PBR textures and expressions | 50,000 bytes |
| Form textures and expressions | 186,544 bytes |
| Mega textures and expressions | 9,760 bytes |
| Fly atlas | 279,808 bytes |
| Distant coasts | 98,576 bytes |
| Pokémon pose alignment and expressions | 953,808 bytes |
| Pokémon joint prediction | 2,552,464 bytes |
| Human character poses | 158,696 bytes |
| Human base cast | 223,504 bytes |
| Sea Map sheets | 171,920 bytes |
| Bag icons | 100,416 bytes |
| Home horizon | 162,288 bytes |
| Pokémon geometry | 1,009,280 bytes |
| Building models | 134,528 bytes |
| District scenery and boundary strips | 132,080 bytes |
| Color party icons | 54,496 bytes |
| Total asset savings | **7,946,463 bytes** |

Before this round of work the playtest used 59,804,817 bytes. The build with the revised Start menu, Pokédex, Mart and TM screens uses 51,956,417 bytes. Net savings are 7,848,400 bytes after new code, text, the zoom cue and alignment. That leaves 15,152,447 bytes (14.450 MiB) free inside the 64 MiB cartridge. Run `python3 tools/check_rom.py IslandWalker64.z64` for current totals.

## What other N64 games do

These are design references from the n64decomp projects. IslandWalker keeps its own data formats and readers.

- Super Mario 64 reads an MIO0 segment and allocates space for the expanded result. The two allocations can overlap in time, which matters whenever a battle starts with scenery still resident. See the [segment loader](https://github.com/n64decomp/sm64/blob/master/src/game/memory.c#L323-L367).
- Mario Kart 64 stores course geometry in a reduced representation. It expands the vertices and reconstructs the drawing commands at load time. This suggests removing repeated fields in data that has known structure before trying a more expensive compressor. See the [course vertex decoder](https://github.com/n64decomp/mk64/blob/master/src/racing/memory.c#L460-L517) and [display list unpacker](https://github.com/n64decomp/mk64/blob/master/src/racing/memory.c#L993-L1039).
- Mario Kart 64 also has a specialized texture decoder using recent colors and neighboring color components. That helped motivate testing color prediction separately for terrain and model pages. See [TKMK00](https://github.com/n64decomp/mk64/blob/master/tools/libtkmk00.c#L90-L176).
- Perfect Dark stores compressed 4 KiB chunks of game code with an offset table and a checksum per chunk. Independent access is useful when an island crossing or animation needs just one piece. See the [ROM packer](https://github.com/n64decomp/perfect_dark/blob/master/tools/mkrom/game.c#L10-L27).

## Scenery, buildings and party icons

Scenery keeps one directory per district. Each prop already belongs to an 8×8 sector, so two local offsets identify its exact tile. A 16-bit token also holds the kind, radius and a height index. An uncommon height follows as a signed 16-bit sample. No height is rounded. For the Mandarin crossing the opposite shore has its own narrow strip of roots. Looking across the water never requires unpacking the whole neighboring district.

Buildings share one expanded atlas between the field and the air map. Each style also has an independent offset for the smaller fallback buffer. Party art keeps both palette choices and sizes together. A 26-slot cache holds a full box plus the team and costs 25,792 bytes of pixel and palette data plus its lookup tables. Long-lived pages avoid repeated transfers.

These savings have a load cost. In the 8 MiB emulator the full building atlas took 38.8 ms to read and expand once, up from 4.1 ms. A cold district block added 0.78 ms on average. A first icon read added 73 µs. Repeating the same 26 icon requests for 12 redraws dropped from 15.35 ms to 0.15 ms total. These measurements isolate data access. They exclude drawing the scene and navigating menus.

Use `python3 -B tools/field_packets.py KIND INPUT OUTPUT --expand` to recover editable records. Choose `houses`, `scenery` or `stamps`. Omit `--expand` to pack and check the decoded bytes. `make facades` rebuilds the building models from the original art. The regular build derives the scenery and its boundary strips from the map source.

## Terrain

The near codec predicts the next palette rank from the preceding CI8 color and represents common runs of water directly. The per-district tables still occupy 4,352 bytes. Distant sectors pair repeated nibbles from two rows and choose a ramp width that fits the original values. Existing sector sizes, texture resolution, edge padding, lighting palettes and collision remain intact.

The N64 test ROMs compared the old and new output across 4,666 near and 4,338 far sectors, including 80,889,856 decoded bytes. Measurements include DMA, decoding and cache writeback in the emulator. The far test waited immediately for the DMA to finish. Actual gameplay overlaps some of that work with drawing preparations.

| Operation | Previous mean | New mean |
| --- | ---: | ---: |
| Open and validate a district | 779 µs | 406 µs |
| Near sector, including retiling | 6.126 ms | 5.415 ms |
| Distant sector | 143.47 µs | 127.70 µs |

These are isolated cartridge operations measured with the emulated CPU timer. They cannot predict whole-frame performance on a physical system. See [near terrain](../tools/world/near_ground.py), [far terrain](../tools/far_ground.py) and the [overworld reader](../src/overworld.c).

## Independently readable model images

The IWM1 v5 texture directory already has a 16-bit mode and size field. Mode 0xc000 uses its lower 14 bits for byte length. A page has a big-endian two-byte offset, up to 256 RGBA5551 colors, an LZ4 block of one-byte palette indices and eight uncompressed indices. The palette follows first appearance in the texture. The packer only accepts a smaller 16-byte aligned page and keeps the original model if the complete rig would grow.

A palette lookup on each literal produces the final pixel. A match copies pixels that have already been expanded. Distances between indices are distances between pixels, even for overlapping matches. The literal tail gives grouped stores room to finish without touching the next image. The decoder uses one PI transfer and the existing 2,176-byte workspace. Materials, shiny variants and facial expressions use the same reader. The pose stream and its bounded seeks stay independent.

The first test decoded indices and then looked up every color. That was 24% slower on the changed pages. Direct expansion plus grouped copies brought the median time for the same 5,211 reads from 2.615 s to 2.332 s across three emulator passes, including DMA and writeback. The harness alternates reader order, compares every pixel and checks sentinels before and after each buffer. These timings describe the batch. Individual pages can vary.

### Static color deltas

Mode `0x6000` predicts RGBA5551 words from adjacent pixels. The [step table](../src/texture_steps.inc) is shared by the packer and runtime. One PI read still fills each page. The filter preserves all channels, including alpha. Pages that can reload during facial expressions keep their existing fast codec. The packer requires a gain of at least 64 bytes after alignment before changing a page.

This pass changed 2,852 of 9,413 pages and saved 845,632 bytes. Three emulator runs compared all 1,123 cold model and color combinations with the previous banks. The same 8,984 reads moved 4,332,608 bytes instead of 5,252,208 bytes. Average time per cold texture set went from 2.657 to 3.485 ms. The slowest new load took 9.295 ms. These are isolated measurements including DMA and writeback.

## Reproduce the checks

`make check-pages` decodes all four shipped banks with an independent Python reader. It checks the original expanded byte counts and CRCs of all 9,413 pages, including expressions. `make check` runs this and the animation checks for 79,474 poses across 544 rigs. A deliberate visual edit needs a reviewed update to the relevant reference values.

To compare a new pass against earlier IWM1 v5 banks, keep those banks in a separate directory. Use a Linux shell with the usual N64 SDK and test core variables set.

```sh
python3 -B tools/texture_pages.py --source /path/to/older/banks --output build/packed-models
/usr/bin/python3 -B tests/texture_pages.py --source /path/to/older/banks --candidate build/packed-models
```

For the static pass, add `--delta 64` to the first command and `--loads` to the second. Use banks from before that pass as the source.

The second command builds a test cartridge from the changed pages. When the input is already compacted and no pages change, there is nothing to benchmark. Neither command overwrites the input. The checked-in banks are ready for an ordinary build.

## Next places to measure

The four rig banks and terrain remain much larger than the game executable. Check repeated joint data, texture sharing and fixed vertex attributes before spending extra RAM on a new loader. Measure transitions into a full double battle and the cost of a cold page read as well as ROM bytes. Check the extended RMG image separately before adopting a project-wide format change.

## Fly texture streaming

The current IWF8 stream keeps 1,101 pages in 699,408 bytes, down from 872,896 in IWF7. The wide IWF9 alternative uses the same textures, 64 resident pages and 118 mesh strips. Its larger directory and grid use spare space in the existing effects allocation. The standard grid measures 68 × 54 cells. Wide mode uses 112 × 96 with additional space on all sides. To adopt it, change the default `AIR_WIDE` in [air_layout.h](../src/air_layout.h) to 1 and rebuild the atlas and game together. The packer reads that same header. The check streams both versions through the C reader, including the 354 reliefs and 121 transparent surfaces.

### Earlier Fly measurements

The IWF4 Fly atlas reduced `filesystem/routes.bin` from 1,195,200 to 915,392 bytes, saving **279,808 bytes** beyond the Start menu figures above. The [packer](../tools/air_routes.py) omits the longer run of all-zero lines at either end of a tile. The [renderer](../src/air_land.inc) restores the omitted lines in the destination slot. A tile keeps its full 32×32 image, description and any extra relief.

The coastlines beyond the surveyed maps brought the atlas past 1,023 pages. IWF5 records offsets in pairs of 16-byte cache lines and stores up to 1,279 pages. The directory grew from 7,456 to 8,224 bytes. Both terrain buffers still hold the same 64 tiles and 118 mesh strips. The [coastline builder](../tools/headlands.py) samples the field heights once at build time and supplies both the ground mesh and the flight atlas. Regenerate the two outputs together with `make build/headland_points.inc filesystem/routes.bin` after editing a profile.

Each visible cell identifies its resident slot directly. On eviction the renderer restores the original page code. The camera visits concentric square perimeters in the same order, reducing a full search from 969 grid visits to 289. If a steep view along a coast admits more than 64 pages, the renderer keeps the 64 nearest in camera depth.

| 8 MB emulator test | Previous mean | New mean |
| --- | ---: | ---: |
| Single uncached page, including placement | 46.43 µs | 55.89 µs |
| Normal flight view preparation, 2,434 frames | 1.279 ms | 0.627 ms |
| Cold view preparation, 48 starts | 3.591 ms | 2.855 ms |
| Alternating rear views, 160 frames | 3.546 ms | 2.803 ms |
| Full Fly scene draw, 210 frames | 28.37 ms | 27.35 ms |

An isolated page costs about 9.5 µs more. The faster search offsets that cost in all three view tests. Across 2,642 camera samples the visible order, 78,540 slot selections and 9,791 cache misses matched the original. A separate rendering pass covered the 33 regular destinations and both hidden clearings. All 210 frame checksums matched outside the three timing scanlines. Peak scene draw time fell from 48.9 to 47.7 ms. These timings use the emulated CPU counter and exclude game logic and display pacing.

Run `python3 -B tools/air_routes.py --check` to regenerate the atlas in memory, expand all 962 tiles and 309 relief records, compare them with their original inputs, and verify the shipped bytes. The check also covers the palette, all 3,672 clearance values and the directory bounds. Run `make build/test_rides build/test_eastern_paths`, then run both executables to check landings and island crossings.

## Views across a shore

The [coast packer](../tools/shore_views.py) now writes 223,584 bytes to `sight.bin`, down from 322,160, saving **98,576 bytes**. Each visible sector reads 25 four-byte ground samples in one transfer. The northern bank ends at the last reachable page. The [eastern packer](../tools/world/east_views.py) shares identical vertex records and writes only the occupied portion of each island's view and scenery arrays. Each entry keeps the original image number in its low nine bits. The other seven bits give the distance back to its vertex record.

The [renderer](../src/east_views.inc) records the visible sectors with split ground while drawing the neighboring terrain. It uses that list for the subsequent cliff pass in the original draw order. The list fits in the existing 3,680-byte coast buffer. The emulated 8 MB test executable shrank by 336 bytes, with unchanged data and BSS sizes.

All 300 field draw checksums matched outside three timing scanlines. The 210 eastern samples averaged 43.45 ms before and 43.13 ms after. The 90 samples at North, Tangelo and Mandarin averaged 52.23 ms in both versions. These timings include forced changes between districts.

`make check` runs [the coast tests](../tests/intercoast.c). They compare 455 northern and 2,004 eastern sector references against the terrain samples in `shores.bin`, check all 904 translated movements at the eastern joins, and validate the 3,729 scenery roots.

## Animation banks

### Alignment and facial expressions in v6

A 16-byte boundary makes sense for a cache line in RAM. The cartridge can read a pose at any even offset into a dedicated aligned destination. IWM1 v6 stores the same rANS symbols, restart points, interpolation data and expression values as v5. It saves **953,808 bytes** across 544 rigs.

| Bank | Previous | New | Saved |
| --- | ---: | ---: | ---: |
| Stadium | 16,283,120 | 15,791,616 | 491,504 |
| PBR | 7,056,608 | 6,820,992 | 235,616 |
| Other forms | 4,506,544 | 4,327,488 | 179,056 |
| Mega | 778,528 | 730,896 | 47,632 |

The first key follows the padded offset table. Its offset tells the reader whether a unit is 2, 4, 8 or 16 bytes. The existing 16-bit index retains one restart bit. The high ten bits of each compressed key header carry three common facial selectors, including the atlas bit of each selector. Tag 1023 stores all three original halfwords explicitly. Full-length literal poses stay intact. The converter runs the entropy decoder to locate the real end of each key, so a zero-valued final word is safe. The [DMA reader](../src/pose_dma.h) invalidates whole cache lines in dedicated storage while transferring only the exact key length. The cache still occupies 4,320 bytes and a cold seek still reads at most four poses.

The [cartridge benchmark](../tests/pose_bench.c) compares all 79,474 poses three times. Median emulated CPU time including PI reads was 42.491 s for v5 and 42.393 s for v6. This difference of 0.23% is small. The purpose of the change is capacity. These figures measure cumulative decode time in an isolated test ROM. See [test instructions](../tests/README.md).

### Joint prediction in v7

Two bones that move together often carry the same rotation change. For each rig the encoder measures which earlier bone best predicts each joint. A short table at the start of the rig records these choices. A reference can point only backward, so the decoder always has the required values by the time it reaches the joint. The table fits in unused space in the 1 KiB index cache and arrives in the same DMA read as the offsets.

The first pose in a group predicts each joint from its reference in that pose. Later poses use the joint’s previous value plus the change in its reference. The encoder stores the exact difference for each bit field. It can skip a matching rotation or an entire joint. It chooses the restart pattern that costs the fewest bytes after alignment, with a maximum of four reads per cold seek. The [reader](../src/pose_stream.h) still supports the older formats.

| Bank | v6 | v7 | Saved |
| --- | ---: | ---: | ---: |
| Stadium | 15,791,616 | 14,352,880 | 1,438,736 |
| PBR | 6,820,992 | 6,069,376 | 751,616 |
| Other forms | 4,327,488 | 4,041,776 | 285,712 |
| Mega | 730,896 | 654,496 | 76,400 |

The same test ROM decoded all 79,474 keys in both layouts. Median time over three passes was 41.790 s for v6 and 41.801 s for v7, a change of +0.03%. The same 4,320-byte cache serves both versions. The test checks every decoded joint and all three expression selectors. Actual console timings may differ.

Expand any shipped bank with standard Python. Only the optional matrix encoders for v6 and v7 require NumPy. Work in a separate directory to keep your original files intact.

```sh
python3 -B tools/monster_motion.py --expand --output build/pose-v4
# Encode a raw v4 bank and compare every byte with the shipped banks.
python3 -B tools/monster_motion.py --input build/pose-v4 --output filesystem --check
# Restore the older formats for legacy tooling and benchmarks.
python3 -B tools/monster_motion.py --v6 --output build/pose-v6
python3 -B tools/monster_motion.py --legacy --input build/pose-v6 --output build/pose-v5
python3 -B tools/monster_motion.py --tight --input build/pose-v5 --output build/pose-v6 --check
```

The current PI reader groups contiguous pose keys within one request when the aligned span fits the existing workspace. Over all 79,474 cold seeks this reduced 174,635 DMA requests to 82,038 with the same total of 29,512,406 bytes. The restart limit remains four keys.

### Geometry in v8

The [geometry encoder](../tools/monster_mesh.py) orders vertices by joint before writing the ROM. A joint that uses an odd number of vertices gets its last vertex alongside its pairs. The encoder remaps triangle strips to that order, preserves every restart flag, and stores the difference from the previous index in six bits. It groups positions with their normals and separates the high and low bytes of texture coordinates. The original singleton order and padding are recoverable. Raw color batches and batches that cannot fit the extra fields keep the older layout.

The high bit of the paired count identifies a filtered batch. The model header, expanded size, palettes, expression pages, flame data and motion stream are unchanged. [The loader](../src/mesh_batch.h) reads the new attributes directly into Tiny3D pairs and converts strip indices to microcode addresses. The partner Lapras adjustments run on the final live vertices. No extra terrain slot or persistent model buffer is required.

| Bank | v7 | v8 | Saved |
| --- | ---: | ---: | ---: |
| Stadium | 14,352,880 | 13,909,696 | 443,184 |
| PBR | 6,069,376 | 5,840,272 | 229,104 |
| Other forms | 4,041,776 | 3,760,608 | 281,168 |
| Mega | 654,496 | 598,672 | 55,824 |

The emulated N64 read and prepared all 544 meshes in **2.527 s** compared with **3.450 s** for v7. That is 26.8% less time for geometry loading. The timing includes PI reads, LZ4, buffer preparation, strip conversion and cache writeback. It excludes texture reads, motion setup and drawing. Three passes alternated read order and checked the finished drawing data. The separate game loader test checked 552 IDs, both palettes, alternate female rigs and field Wingull. See [the test guide](../tests/README.md#mesh-loading).

Use standard Python for a geometry-only round trip. The model exporter runs this step automatically after encoding animations.

```sh
python3 -B tools/monster_mesh.py --expand --output build/mesh-v7
python3 -B tools/monster_mesh.py --input build/mesh-v7 --output filesystem --check
```

## Trainer geometry

IWTC v5 stores positions, blend selectors, colors and UVs by byte column within each batch. The packer computes rigid joints and leaves an unmatched skinned vertex in the original layout. The game writes Tiny3D pairs directly into the existing actor slot. Index deltas use the shared strip codebook. Portrait pages, shirt textures and pose data keep the same contents.

The bank shrank from 1,518,944 to 1,273,056 bytes. The host checks 2,258,208 original bytes across 110 close and 70 distant meshes with their fabric. The emulator compared all 180 buffers after joint selection, pairing and the RSP index conversion. Median cumulative load time over three runs went from 658,814 to 798,615 µs, an extra 0.777 ms per uncached trainer. A cache hit skips this work. The test excludes animation and drawing. Reproduce the [trainer tests](../tests/README.md#trainer-geometry) after changing the filter.

### Battle start timing

[The battle comparison](../tests/battle_intro.py) checks complete introductions with the regular 8 MiB ParaLLEl setup. The reference used 47,621,937 bytes of ROM. The optimized version used 46,366,657 bytes. Both runs used the same input at every video refresh. Each count starts at power-on and includes the scripted wait at prompts.

| First appearance of the command menu | Previous refresh | Optimized refresh |
| --- | ---: | ---: |
| Cissy at Mikan Gym | 1,091 | 1,091 |
| Wild Crystal Onix | 719 | 719 |
| Butch and Cassidy in Battle Practice | 1,247 | 1,247 |

Butch and Cassidy have fixed leads. Blue and Red draw a tournament team at random, which changes the introductions. The menu appeared at the same time in all three comparisons. After refresh 300 the longest repeated frame lasted four refreshes for Cissy and six each for Crystal Onix and Butch and Cassidy in both builds. Individual frames can still differ. In the Cissy comparison, refreshes 305 through 898 matched exactly, including the VS sequence and Cissy’s first throw. Console timing remains unverified.

## Character poses, people and menu images

The ordinary build packs `art/motion.bin`. It already has everything it needs for the other four banks. None of these formats require an external art repository to unpack.

| Game data | Original bytes | Stored bytes | Access unit |
| --- | ---: | ---: | --- |
| motion.bin | 318,560 | 127,560 | One 22-joint pose |
| people.bin | 433,920 | 210,416 | One mesh or one material page |
| chart.bin | 231,360 | 59,792 | One district |
| bag.icons | 192,432 | 92,016 | One item |
| horizon.ci8 | 335,872 | 158,512 | One 32×32 page |

Run these commands from the repository root to inspect and rebuild the data without replacing the checked-in inputs.

```sh
make filesystem/motion.bin
python3 -B tools/menu_pages.py --expand
python3 -B tools/menu_pages.py --pack
python3 -B tools/people_codec.py --expand filesystem/people.bin build/people.raw
python3 -B tools/people_codec.py --pack build/people.raw build/people.bin
cmp build/people.bin filesystem/people.bin
cmp build/menu-packed/chart.bin filesystem/chart.bin
cmp build/menu-packed/bag.icons filesystem/bag.icons
python3 -B tests/stream_packets.py
```

- **Poses**. Edit the original big-endian records in `art/motion.bin` and run make. IWK3 uses two masks per frame. The upper bits select among eight body and arm patterns each, sixteen leg patterns and 32 translation patterns each for the spine and shoulders. Exceptions, including translations, retain their original 64 bits. A frame too large for the masked representation stays literal. Sixteen independently cached poses let adjacent samples reuse the shared endpoint.
- **Cast**. `src/people_data.h` describes offsets in the expanded data. The near and far meshes and up to five 64×32 pages can be read independently. Keep that layout when replacing a packet, or update the generated header along with the data. The game checks the packet lengths against that header at load time.
- **Menus**. Edit `build/menu-pages` between the two commands. A chart record is 11,568 bytes and a Bag icon is 304 bytes. Equal records share a single address. Each compressed record owns its final eight bytes so the console decoder's last word write stays inside the image. A nonzero suffix is copied exactly. Incompressible records stay literal.
- **Horizon**. `unpack_horizon` and `pack_horizon` in [far_ground.py](../tools/far_ground.py) use the same lossless palette ramps as the other islands. The local shore directory travels with the image and fits in the existing terrain allocation.

The host check unpacks and repacks the supplied files and exercises literal frames, duplicated images, empty borders, damaged directories, checksums and the 1,024-frame limit. For a console check after the normal build, run the following with the same core configuration as the animation benchmark.

```sh
make -j8 -f tests/stream_bench.mk StreamBench.z64
IW_DRAM=8 /usr/bin/python3 -B tests/stream_bench.py
```

The test ROM carries the unpacked reference alongside each stream. It compares 904 adjacent pose pairs, 20 Sea Map sheets, 633 icons, 55 individual cast packets, room and Yambera atlases, 2,976 story and menu rows and 20 collision grids. It also checks buffer guards. In the test core a new pose pair cost about 22 microseconds extra and an adjacent update 7 microseconds extra. The average additional cost for a cold Sea Map sheet was 1.42 ms, for an icon 0.057 ms and for a cast packet 1.32 ms. A district collision grid added 0.64 ms at entry. Warm menu frames reuse the decoded images.

## Coastal rendering

On the Expansion Pak, the wide-view coast can use the same memory as the narrow-view ground, the Navel snow mesh and the battle menu. The renderer stores fixed shelves, brambles, ferns and vines there and still tests plant visibility against the current camera. The character loader lays out pairs of vertices once. Animated pairs reuse the colour and UV values while updating both joint transforms.

The coast test visits 30 positions with 12 angles per position. Compare the last of six frames at each angle, after loading and cache warmup. In the ParaLLEl test core, the mean fell from 21.78 to 20.41 ms, the 95th percentile from 31.8 to 28.1 ms and the maximum from 43.2 to 32.9 ms. The count over 33.3 ms fell from 12 to zero. All 2,160 frame hashes matched. The trainer test matched all 424 frames for 106 classes. These timings exclude travel into an area and do not predict physical console performance.

```sh
make -j8 -f tests/field_budget.mk CoastBudget.z64
IW_ROM=CoastBudget.z64 IW_REPLAY_DIR=build/coast /usr/bin/python3 -B tests/field_budget.py
make -j8 -f tests/stage_budget.mk CoachViews.z64
IW_COACH_VIEWS=1 IW_REPLAY_DIR=build/cast /usr/bin/python3 -B tests/stage_budget.py
```

## Startup memory and building textures

Cartridge size alone cannot tell us whether the game can show the Expansion Pak notice on a base console. The loader expands the executable and clears its BSS before entering the game. The build reads the final load addresses and sizes from the packed ELF in the cartridge. It reserves libdragon's 64 KiB stack, one 320 × 240 × 16-bit framebuffer for the still notice and at least 32 KiB for startup allocations. The 8 MiB game still uses three display buffers.

The house atlas contains seven texture pages and the complete set of building meshes. Draw the pages directly from the aligned DMA buffer. Allocate the smaller per-district mesh buffer and its own texture pages only if the atlas cannot be allocated. This reduced static memory use by 52,448 bytes in the standard build. The 360 wide camera poses matched across six frames each. All 108 Sea Map views also matched outside the timing strip.
