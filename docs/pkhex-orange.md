# Adapting PKHeX-Orange to Orange 64

**A read-only party and PC viewer is a modest port.** PKHeX-Orange already
understands the boxed records, text, sprites and learnsets. Safe editing also
requires generation handling, game-specific validation and trade recovery.

## First C# adapter

In `PKHeX.IslandWalker/Program.cs`, branch before the 64 KiB size check.
Keep `PKHeX.Core/Saves/IslandWalkerSave.cs` for GBC SRAM with its 101/129
markers and mirrored little-endian additive checksums. Extract its private
`SealRecord` into a shared codec. Add an `Orange64Save` reader for 128 KiB
FlashRAM using `ReadOnlySpan<byte>` and `BinaryPrimitives`.

The controls in `PKHeX.WinForms/Controls/IslandWalker/` use absolute SRAM
addresses and call setters directly. Give their grids read-only trainer,
party and PC access. Disable imports, edits and save export.

## Choosing a generation

Use [save.c](../src/save.c) (`read_slot`, `image_crc`, `unpack`, `best`) and
[save.h](../src/save.h). Bank bases are A `0x00000` and B `0x10000`.
N64 fields use big-endian integers and IEEE-754 singles. If only word-reversed
signatures match, reverse each four-byte word in a working copy first.

1. Read the 128-byte commit at bank offset `0x1200`. Expect ASCII `IW64SAVE`
   (+0), version u16 (+8), body length u16 (+10), generation u32 (+12),
   PC byte count u16 (+16) and CRC-32 u32 (+18). An all-zero or all-FF page
   is empty. Require the exact version/length pair and a PC length divisible
   by 52 from 0 through 32,656.
2. Compute reflected CRC-32 (polynomial `0xEDB88320`, initial and final XOR
   `0xFFFFFFFF`) over the first 18 commit bytes, the logical control body
   and the declared PC prefix at `0x4000`, in that order. Versions 1–7
   have a contiguous body at zero. For version 8 concatenate `[0,4524)`
   and `[4736,5688)`. Exclude padding. The unused PC tail is logically zero.
3. Check the party, boxes and extensions as in `unpack`. Select the sole
   valid bank or stop if neither passes. If both pass,
   choose B when `unchecked(genB - genA)` as a uint is in `1..0x7FFFFFFF`,
   otherwise A. Either `IW64SAVE` commit with an unsupported version or
   length blocks writes.

| Version | Exact body bytes | Added data |
| --- | ---: | --- |
| 1 | 4,198 | Base record |
| 2 | 4,266 | Island flags and six district snapshots |
| 3 | 4,414 | Four snapshots, eastern story and boulders |
| 4 | 4,504 | Ten snapshots, visits, trainers and local state |
| 5 | 4,518 | Registered item, options, Berry Log and exact Dex semantics |
| 6 | 4,520 | Two-byte settings word |
| 7 | 4,524 | Wardrobe format byte, u16 ownership mask and equipped byte |
| 8 | 5,476 | 4,524-byte prefix plus the 952-byte world record at `0x1280` |

For version 8 read the [extended world record](saves.md#extended-world-record)
after the commit page. Validate its counts before interpreting any area,
district, room or trainer bit. Treat a newer roster as incompatible and
leave both banks intact. The caught location is still a GBC landmark byte.
Several floors or route segments can share it while keeping independent
visits in the N64 save.

Each save uses the earliest sufficient version. Read only its declared
extensions. Keep all unrelated bytes, including reserved byte 24.

## Reusable data

| Body offset | Bytes | Interpretation |
| --- | ---: | --- |
| `0x0000` | 10 | NUL-terminated trainer name in eight bytes, then u16 trainer ID |
| `0x00BE` | 141 | Zero-based active box, 70 seen bytes, 70 owned bytes |
| `0x014B` | 434 | Party count, seven list bytes, six 49-byte members, six 11-byte OT names, six 11-byte nicknames |
| `0x02FD` | 72 | Per slot, six **little-endian** u16 IDs for species, held item and four moves |
| `0x0345` | 1,861 | 1,756 inventory bytes, 101 TM/HM quantities and four shell bytes |
| `0x0A8A` | 1,500 | Thirty 50-byte box headers |

Resolve [party](../src/party.c) IDs from the 72-byte list. The first six
member bytes are local handles. PKHeX's IWPK v2 lacks stable move and item
IDs. Its GBC `PartyTable(1)` also uses `0x1100` for primary items, while
`SaveIndexTables` keeps SRAM bank 1 selected, yielding `0x3100` in
[gbc_cart.c](../src/gbc_cart.c).

Each box header contains 20 entry numbers, 20 bank numbers, nine name bytes
and a theme (0–28). A zero pair is empty. For bank 1–4 and entry 1–157,
read 52 bytes at bank offset `0x4000 + 52 * ((bank - 1) * 157 + entry - 1)`. Reject
duplicates and records outside the declared prefix. The four logical banks
are contiguous. GBC SRAM inserts 28 bytes of padding per bank.

Boxed records carry six ID low bytes at 0–5. Species and item high bytes are
at 33–34. Move high bits occupy the lower six bits of bytes 23–26, leaving
two bits per move for PP Ups.

[boxes.c](../src/boxes.c) uses the same record checksum as `SealRecord`.
Start at 127, add `(i+1) * byte[i]` for indices 0–34 and
`(i+2) * (byte[i] & 127)` for 35–51. The low 16 bits occupy the high bits
of bytes 35–50, most significant first. Byte 51's high bit must be clear.
Verify before unpacking names. Preserve the original sealed bytes for export.

## Before allowing writes

**Refuse writes if absolute bytes `0x1C078..0x1C07F` contain `IW64LINK`.**
Let the game recover the trade first. Preserve the GBC journal at
`0x0C000..0x0FFFF` and lock sector at `0x1C000..0x1FFFF` intact.

On a backup, follow `write_new`. Stage generation + 1 in the opposite bank,
write the PC and body before the commit, then reopen. Check with
[verify_save.py](../tools/verify_save.py) and Continue in-game for additional
party, item, location and story checks. Test mixed versions, sparse and full
PCs, counter wraparound, corruption, interrupted trades and reversed dumps.
