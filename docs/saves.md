# IslandWalker 64 cartridge saves

Orange can save from the sea chart with **Start, L**, or from the PC with **Z, L** indoors. Press A to confirm. Wait for the original IslandWalker save sound and confirmation text. On the next boot press A or Start to continue.

On a 4 MiB system the save code uses the empty battle model buffer while writing or loading a slot. Before offering Continue, it checks each PC record in place. Only the chosen save is unpacked into the active PC.

Existing saves still work. The first save that needs the expanded island data adds 68 bytes inside the existing control sector. The backup bank and the boxed Pokémon stay at their original addresses. Keep a copy of your earlier file before using an older ROM again. It cannot load the newer island data.

Keep the emulator's cartridge file when updating the ROM. In ares it has a `.flash` extension. Close the emulator normally so it can flush the file. In an emulator that requests a save device, select **128 KiB FlashRAM**. The clock uses the separate RTC flag. See the pinned driver (`.sdk/rdk/include/flashram.h` after bootstrap) and [ares cartridge header reader](https://github.com/ares-emulator/ares/blob/v148/mia/medium/nintendo-64.cpp).

The lab test saves a new story on the 4 MiB configuration
and reopens it with 8 MiB at a later time. The game kept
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

- The trainer ID and name, timeline, story flags, current room or outdoor position, direction, surf state, camera, collected items, Cut and Whirlpool passages, daily berries, island time, weekday, music preference and play time.
- Visits across the 13 outdoor and cave maps, pickups in all six districts, trainer victories, gifts, last healing Center, cave feeder, unclaimed block and Senta's best score. On Continue, residents and room music follow the restored time of day.
- All six party slots and the original 16-bit indices, nicknames, original trainers, Eggs, HP, PP, ailments, held items, caught Balls, personality and form flags. The original storage format heals a boxed member on withdrawal.
- The Pokédex, inventory, PC items, TMs and HMs, shells, money, savings, coins, automatic savings choice, unclaimed items, lure, repel, chain and care counters.
- Thirty boxes of twenty Pokémon, including names, themes and the active box.
- A Z Field Test keeps the oranges from Hangar Cove and Canopy Grove once you return to the ordinary map and save. They use two island flags. Finish a flight, hidden landing or dive before saving. These flags are reserved for the test with Fly.

Saving is manual. Finish a battle, scripted event, Gym jump, shopping trip, shooting game or seated interaction before saving. Choosing New Game keeps the previous data until a separate Replace confirmation. A field test started with Z cannot overwrite a story adventure. Rental edits, Battle Practice and its temporary field trial do not save.

With a working RTC at both ends, elapsed time advances the chosen weekday, island hour, daily fruit and Pokérus. Missing or rolled-back time resumes at the saved island time. The game never writes a chosen island hour to the system clock.

## Versions 1 and 2

The game reads both versions, including a bank of each. It continues to write version 1 when the original record can represent the current progress. A version 1 load starts with Valencia and the saved area marked as visited. Other visits, new island progress or enabling Challenge Mode select version 2 on the next save. Keep a backup before returning to a build that reads only version 1.

Challenge Mode defaults to Off. The flag uses bit 29 of the island event word in the 68-byte extension at offset `0x1066`. It stays with the adventure across area changes and reloads. A field trial uses the separate Training menu. Toggling the option back off can restore version 1 eligibility when there is no other extended progress.

Two independent 65,536-byte banks live at `0x00000` and `0x10000`. Each starts with a 16 KiB control sector. The next two sectors hold boxed records. A fourth sector in each bank is reserved. Generations alternate and the driver checks the cartridge again before programming. A valid save with a newer format on the other bank blocks writes.

| Bank offset | Bytes | Contents |
| --- | ---: | --- |
| `0x0000` | 4,198 | Game state, two Pokédex bit sets, 434 party bytes, 72 index bytes, 1,861 inventory bytes and 1,500 bytes of box metadata |
| `0x1066` | 68 | Version 2 only. Island progress, active district, visited areas and six 64-bit district snapshots |
| `0x1200` | 128 | Commit page with `IW64SAVE`, version, length, generation, database byte count and CRC-32 |
| `0x4000` | 0 to 32,656 | Four logical IslandWalker database banks of up to 157 entries of 52 bytes each |
| `0xc000` | 16,384 | Reserved |

| Format | Control body | Total with 600 consecutive slots | Maximum per generation |
| --- | ---: | ---: | ---: |
| Version 1 | 4,198 | 35,526 | 36,982 |
| Version 2 | 4,266 | 35,594 | 37,050 |

Totals are in bytes and include the commit page. Six hundred consecutive slots use 31,200 database bytes. The remaining 28 database indices preserve sparse original allocations. The unused tail of a database is implicitly zero. Version 2 leaves 342 bytes between the control body and commit page, plus the reserved sector.

The control fields are explicit big-endian values. The imported source blocks preserve their own byte order. The checksum covers the first 18 header bytes, the complete control body for that version and the stored database prefix. The active district's current pickup mask remains in the original record. The six extra masks hold the snapshots from the last district exits. No native pointers or controller state go to FlashRAM. This format preserves the source data needed for future trade support. It cannot be loaded directly by the Game Boy version.

Before a write the game validates both banks, serializes the active party and storage and checks that they can be read back. It writes changed PC sectors, then the control sector in page order with the commit page last, and checks the result from FlashRAM. Separate audio service between groups of four 128-byte programs keeps the mixer supplied. The pinned RDK exports the two low-level page and erase helpers declared in `src/cartridge.c`. Check those declarations when changing the SDK.

If a checksum or record check fails, the older valid generation is available. If power was lost during the erase and the commit is blank, Continue can open the remaining generation directly. If the intact generation is newer and the damaged copy has its preceding counter, the title still offers Continue. Saving again restores two copies. If programming or verification fails at the last step, the game reads both slots again. It accepts only the expected slot, generation and checksum. A persistent error shows a warning. The next attempt rechecks storage and asks for permission to replace a changed save. A missing device or a failed write never displays the success message.

[Host and power-cycle tests](../tests/README.md) exercise a full PC, all six starter routes and recovery after corruption. The host tests also cover all 35 interiors, the six districts, mixed-version banks, time-dependent residents and corruption of every byte in the new extension. An isolated ares run with the same executable as the local installation also wrote two version 1 generations across two launches. The first slot survived unchanged. A copy of the two-generation ares fixture loaded in the new ROM. The new cartridge wrote generation three and launched again with the same trainer and a byte-identical generation two.

A separate story test moved the lab FlashRAM file from ParaLLEl to an
isolated ares v148 installation. Two separate launches used scripted
controller inputs to Continue, open the PC and save, first to generation
three and then to four. Each kept the other 65,536 bytes unchanged.
Only time fields changed in the 4,198-byte story record. The trainer ID,
lab floor, Charmander, Oran Berry, Scratch and Growl all matched.
The backup checker copied both banks and refused to reuse the filename.

A version 2 test used a disposable FlashRAM image in four independent
4 MiB ParaLLEl sessions. Orange resumed in Mikan Gym with six party members
and 600 boxed Pokémon. The PC wrote generation four, a party check on
another boot left both banks unchanged, and a later save wrote generation
five after eight hours on the test clock. The Pokémon records and island
extension matched byte for byte. Corrupting one byte of the newest
extension brought up **Load backup**. Saving from the recovered game
restored two valid generations and preserved the other bank.

Physical cartridge timing and power-loss behavior remain unverified.
