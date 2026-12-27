# IslandWalker 64 cartridge saves

Choose **Start → Save**, press **Start → L**, or use **Z → L** from the PC indoors. Press A to confirm. Wait for the original IslandWalker save sound and confirmation text. On the next boot press A or Start to continue.

The game checks each stored Pokémon before it offers Continue. It unpacks the chosen bank into the active PC and uses the idle battle model buffer for the save image.

This build reads versions 1 through 8. New fields fit inside the existing control sector. Both banks and their boxed Pokémon stay at their original addresses. Make a backup before downgrading. An older build may load an earlier generation or be unable to read either bank.

Keep the emulator's cartridge file when updating the ROM. In ares it has a `.flash` extension. Close the emulator normally so it can flush the file. In an emulator that requests a save device, select **128 KiB FlashRAM**. The clock uses the separate RTC flag. See the pinned driver (`.sdk/rdk/include/flashram.h` after bootstrap) and [ares cartridge header reader](https://github.com/ares-emulator/ares/blob/v148/mia/medium/nintendo-64.cpp).

The lab replay saves a new story with the Expansion Pak enabled
and reopens it at a later time. The game kept
Orange's location in Ivy's Lab B1F and Charmander's Oran Berry. The test
compares the complete story record before and after that second save.

## Checking an emulator backup

Close the emulator and keep the original file. From the project folder,
substitute your actual save path and a new backup filename in this command.

```powershell
python tools/verify_save.py "IslandWalker64.flash" --backup "Orange-backup.flash"
```

[The checker](../tools/verify_save.py) uses only the Python standard library.
Omit `--backup` for a read-only report. It checks each bank's CRC, party
header, island data, box pointers and individual boxed records. It marks the newest intact
generation and prints the trainer ID, play time and party and PC counts.
The game checks additional rules when it loads. If one bank is damaged, the
other can still pass. A new backup includes both banks exactly as found,
even when a core stores the bytes of each word in reverse order. It never
overwrites an existing file or repairs the source. It exits with an error
if neither bank passes or the requested copy could not be verified.

## What survives a reset

- The trainer ID and name, story flags, current room or outdoor position, direction, surf state, camera, collected items, Cut and Whirlpool passages, daily berries, island time, weekday, music preference and play time.
- Visits across 51 field maps, pickups in 20 districts, trainer victories, gifts, the last healing Center, blocks at both feeders, Senta’s best score, the best Wave Race time and Jump Dex patterns. On Continue, residents and room music follow the restored time of day.
- All six party slots and the original 16-bit indices, nicknames, original trainers, Eggs, HP, PP, ailments, held items, caught Balls, personality and form flags. The original storage format heals a boxed member on withdrawal.
- Your registered Key Item, Berry Log, dialogue speed, battle style, challenge settings and zoom sound preference.
- The Pokédex, inventory, PC items, TMs and HMs, shells, money, savings, coins, automatic savings choice, unclaimed items, lure, repel, chain and care counters.
- Thirty boxes of twenty Pokémon, including names, themes and the active box.
- A Z Field Test keeps the oranges from Hangar Cove and Canopy Grove once you return to the ordinary map and save. They use two island flags. Finish a flight, hidden landing or dive before saving. These flags are reserved for the test with Fly.

Existing saves use Mega rules on load and retain their Bag contents. The game keeps byte 24 of the save record reserved for compatibility with earlier builds.

Saving is manual. Finish a battle, scripted event, Gym jump, shopping trip, minigame, fishing cast, rail grind or seated interaction before saving. Choosing New Game keeps the previous data until a separate Replace confirmation. A field test started with Z cannot overwrite a story adventure. Rental edits, Battle Practice and its temporary field trial do not save.

With a working RTC at both ends, elapsed time advances the chosen weekday, island hour, daily fruit and Pokérus. Missing or rolled-back time resumes at the saved island time. The game never writes a chosen island hour to the system clock.

## Versions 1 through 8

The game writes the earliest format that can hold the current progress. A version 1 load marks Valencia and the saved area as visited. Other visits through Mikan or enabling Challenge Mode can select version 2. Visits from the Mandarin stretch through Pinkan, a Wave Race record or the rail Sky Orange can select version 3. Visiting a new map beyond Pinkan, finding an underwater item, or saving a cave entrance for Dig can select version 4. Registering an item, saving menu preferences, discovering berries in the Berry Log or seeing a form without its base can select version 5. Using any extended option below can select version 6. Buying an outfit selects version 7, even after Orange changes back to Classic. Version 8 stores progress beyond the first 51 areas, 20 districts, 69 rooms and 68 ordinary trainers. The current story still fits versions 1–7. Each bank carries its own version. Keep a backup before updating if you plan to run the old ROM again.

Challenge Mode defaults to Off. The flag uses bit 29 of the island event word in the 68-byte extension at offset `0x1066`. It stays with the adventure across area changes and reloads. A field trial uses the separate Training menu. Toggling the option back off can restore version 1 eligibility when there is no other extended progress.

Two independent 65,536-byte banks live at `0x00000` and `0x10000`. Each starts with a 16 KiB control sector. The next two sectors hold boxed records. The fourth sectors hold a [Transfer Pak recovery log and lock](transfer-pak.md). Generations alternate and the driver checks the cartridge again before programming. A valid save with a newer format on the other bank blocks writes.

| Bank offset | Bytes | Contents |
| --- | ---: | --- |
| `0x0000` | 4,198 | Game state, two Pokédex bit sets, 434 party bytes, 72 index bytes, 1,861 inventory bytes and 1,500 bytes of box metadata |
| `0x1066` | 68 | Versions 2–8. Island progress, active district, visited areas and six 64-bit district snapshots |
| `0x10aa` | 148 | Versions 3–8. Four more district snapshots, extended visit and win flags, Wave Race, Mandarin, Millsweet, Crystal Cave and Pinkan data |
| `0x113e` | 90 | Versions 4–8. Ten district snapshots, visit bits 32–63, 32 trainer results, underwater finds and local state |
| `0x1198` | 14 | Versions 5–8. Registered item, options and Berry Log |
| `0x11a6` | 2 | Versions 6–8. Gameplay, sound, frame and challenge settings |
| `0x11a8` | 4 | Versions 7–8. Wardrobe format, owned outfit mask and equipped outfit |
| `0x1200` | 128 | Commit page with `IW64SAVE`, version, length, generation, database byte count and CRC-32 |
| `0x1280` | 952 | Version 8 only. Extended world record |
| `0x4000` | 0 to 32,656 | Four logical IslandWalker database banks of up to 157 entries of 52 bytes each |
| `0xc000` | 16,384 | Trade recovery log in the first bank, activation marker in the second |

| Format | Control body | Total with 600 consecutive slots | Maximum per generation |
| --- | ---: | ---: | ---: |
| Version 1 | 4,198 | 35,526 | 36,982 |
| Version 2 | 4,266 | 35,594 | 37,050 |
| Version 3 | 4,414 | 35,742 | 37,198 |
| Version 4 | 4,504 | 35,832 | 37,288 |
| Version 5 | 4,518 | 35,846 | 37,302 |
| Version 6 | 4,520 | 35,848 | 37,304 |
| Version 7 | 4,524 | 35,852 | 37,308 |
| Version 8 | 5,476 | 36,804 | 38,260 |

Totals are in bytes and include the commit page. Six hundred consecutive slots use 31,200 database bytes. The remaining 28 database indices preserve sparse original allocations. The unused tail of a database is implicitly zero. Versions 7 and 8 leave 84 unused bytes before the commit page. Version 8 leaves 10,696 bytes after the extended record in the same sector.

Version 4 appends to the previous 4,414 bytes. It keeps the original six district slots and the next four in place. The new fields start at offsets 4,414 (80 bytes for districts), 4,494 (visits), 4,498 (trainer wins), 4,502 (five underwater items) and 4,503 (local state). In Navel Gym the last byte holds the two active switch colors. In Crystal Cave, Fukuhara and Mt. Navel it records the entrance to use for Dig or an Escape Rope. Zero means use the default. The loader verifies that the entrance and exit connect in both directions. Earlier saves start with empty new fields.

Version 5 uses a two-byte permanent item ID at 4,504, an options byte at 4,506 and 81 discovery bits in 11 bytes at 4,507. Bits 0–1 of the options byte store text speed. Bits 2, 3 and 4 select Set style, muted zoom and Oak Challenge. The remaining bits must be zero. Both readers reject an unknown shortcut or an item missing from Key Items. A zero ID clears the shortcut.

Version 6 appends a big-endian word at offset 4,518. From the low bit up, bits 0 through 8 set Auto Run, automatic Repel or Lure renewal, skip nickname prompts, level limits, inverse battles, skip attack scenes, mute battle effects, mute text advances and enable the low HP warning. The remaining seven bits store the dialogue frame from 0 through 4. Higher values fail validation. A zero word needs no extension. Each bank still has its own CRC and independent generation counter.

Starting in version 5, the game interprets the original Pokédex bit sets as exact sightings and catches. Earlier saves sometimes set a base bit automatically for a form. That history cannot be distinguished from an actual catch of both, so the loader preserves the recorded progress. Counting by family keeps each main entry worth one point out of 400.

### Extended world record

The version 8 body consists of the original 4,524 bytes at offset zero and a second 952-byte span at `0x1280`. The 128-byte commit remains at `0x1200`. A single read of 5,476 contiguous bytes would include the commit and miss the end of the world record.

| Bank offset | Bytes | Field |
| --- | ---: | --- |
| `0x1280` | 3 | Counts of field areas, districts and rooms in the writing build |
| `0x1283` | 1 | Upper byte of the field pickup count |
| `0x1284` | 2 | Ordinary trainer count |
| `0x1286` | 2 | Cave return, with exit index in the high byte and area in the low byte |
| `0x1288` | 24 | Three big-endian visit words covering areas 64–250. The top five bits stay clear |
| `0x12a0` | 864 | One big-endian 64-bit event mask for each district from 20 to 127 |
| `0x1600` | 56 | Win flags for 448 more ordinary trainers in low-bit-first order |

Visits 0–63 and the first 20 district masks keep their existing offsets. A visit to area 51 already selects version 8 because older builds have only 51 areas numbered 0–50. The new record also supports a pickup count above 255 and cave returns beyond the old 6-bit area and 2-bit exit fields. Unused bits must be clear. A valid record with larger counts than the running build supports blocks writes, preserving the newer generation.

### Checksums and write order

The control fields are explicit big-endian values. The imported source blocks preserve their own byte order. The checksum covers the first 18 header bytes, the complete control body for that version and the stored database prefix. The active district's current pickup mask remains in the original record. The district masks hold snapshots from the last exits. No native pointers or controller state go to FlashRAM. The [Transfer Pak](transfer-pak.md) uses the original record data. It cannot be loaded directly by the Game Boy version.

Before a write the game validates both banks, serializes the active party and storage and checks that they can be read back. It writes changed PC sectors, then the control sector in page order with the commit page last, and checks the result from FlashRAM. Separate audio service between groups of four 128-byte programs keeps the mixer supplied. The pinned RDK exports the two low-level page and erase helpers declared in `src/cartridge.c`. Check those declarations when changing the SDK.

If a checksum or record check fails, the older valid generation is available. If power was lost during the erase and the commit is blank, Continue can open the remaining generation directly. If the intact generation is newer and the damaged copy has its preceding counter, the title still offers Continue. Saving again restores two copies. If programming or verification fails at the last step, the game reads both slots again. It accepts only the expected slot, generation and checksum. A persistent error shows a warning. The next attempt rechecks storage and asks for permission to replace a changed save. A missing device or a failed write never displays the success message.

[Host and power-cycle tests](../tests/README.md) exercise all 69 interiors, 20 districts, mixed-version banks, all six starter routes, a full PC and recovery from corruption. The Pinkan replay checks the feeder across power cycles. The Mikan Gym replay checks the badge and Scald with all 600 PC slots in use. The eastern replay upgrades a version 3 Pinkan file on Route 56, then checks Mt. Navel’s cave exit and Gym switches in separate full-PC saves.

A separate story test moved the lab FlashRAM file from ParaLLEl to an
isolated ares v148 installation. Two separate launches used scripted
controller inputs to Continue, open the PC and save, first to generation
three and then to four. Each kept the other 65,536 bytes unchanged.
Only time fields changed in the 4,198-byte story record. The trainer ID,
lab floor, Charmander, Oran Berry, Scratch and Growl all matched.
The backup checker copied both banks and refused to reuse the filename.

An earlier version 2 test used a disposable FlashRAM image in four independent
4 MiB ParaLLEl sessions before the Expansion Pak became required. Orange resumed in Mikan Gym with six party members
and 600 boxed Pokémon. The PC wrote generation four, a party check on
another boot left both banks unchanged, and a later save wrote generation
five after eight hours on the test clock. The Pokémon records and island
extension matched byte for byte. Corrupting one byte of the newest
extension brought up **Load backup**. Saving from the recovered game
restored two valid generations and preserved the other bank.

Physical cartridge timing and power-loss behavior remain unverified.
