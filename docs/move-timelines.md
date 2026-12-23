# Battle move timelines

The cartridge uses `filesystem/moves.bin` for timing, camera motion, cries,
sound triggers and contact with the target. Battle art comes from the 3D
renderer. The original host reference and its tile painter live in
`art/moves.bin` and `tests/move_fx.c`.

| Measure | IWM2 host reference | IWM3 cartridge |
| --- | ---: | ---: |
| Indexed timelines | 577 | 577 |
| Distinct blocks | 568 | 559 |
| Bank bytes | 946,976 | 89,968 |
| Largest payload transfer | 8,256 | 560 |
| Largest decoded block | 19,520 | 2,208 |
| Largest terrain loan with in-place margin | 19,584 | 2,256 |

The change saves 857,008 bytes in the cartridge filesystem. Each load still
reads a 16-byte directory entry and one aligned payload. The loan uses
the existing terrain cache, so its smaller maximum leaves more of the
cache intact without changing the preallocated heap size.

## Rebuild and verify

Run these commands from the project root with the usual build environment.

```sh
python3 -B tools/move_fx.py --compact
python3 -B tools/move_fx.py --compact --check
make build/test_move_fx
./build/test_move_fx
```

These commands need the committed host reference. To verify the entire
capture chain with the original IslandWalker sources, keep the paired
`.oam` and `.axis` captures from `tools/capture_moves.rs` in
`build/fx/anchored` and the captured sound masters in `build/fx/raw`.
Then run `python3 -B tools/move_fx.py ~/IslandWalker --check`. Omit
`--check` to regenerate both banks, `src/move_times.inc` and
`filesystem/move.sfx`. The `--prepare` mode writes the sound capture
list before the sound masters are available.

The host test replays all 569 move IDs and eight charge phases. It checks
69,766 source display intervals, 35,026 paired frames, 13,780 frames with
palette 2, 2,975 sound triggers including six cries, contact timing, and
the original painter checksum. It checks both uninterrupted audio and
the case where a frame hitch skips the entire animation.

## IWM3 layout

All integers use big endian. The 16-byte header carries the magic, move
count, charge count, byte length and largest decoded block as `4s HH II`.
The first 569 directory entries correspond to move IDs 1 through 569.
The eight remaining entries are the charge phases of IDs 13, 19, 76, 91,
130, 143, 289 and 338 in that order. Each entry is `I 6H`.

| Offset | Value |
| --- | --- |
| 0 | Payload offset, aligned to 16 bytes |
| 4 | Decoded length with zero padding to 16 bytes |
| 6 | Original CGB display interval count |
| 8 | Format and frame size, 0x030c |
| 10 | IslandWalker move ID |
| 12 | Phase, 0 for release and 1 for charge |
| 14 | High bit set and low 15 bits giving LZ4 length, zero for raw |

Each decoded block holds one 12-byte record for every pair of source
intervals, rounded up. Records have no pointers and can be indexed directly.

| Byte | Value |
| --- | --- |
| 0–1 | Signed horizontal and vertical scroll |
| 2 | Original brightness |
| 3–7 | Original five background effect IDs, including empty slots |
| 8 | Sound ID, 0 for silence and 255 for the actor's cry |
| 9 | Object count |
| 10 | Object count with palette index 2 |
| 11 | Object count in the target region, X 105–159 and Y 13–75 inclusive |

The two final counts come from the original OAM coordinates and flags.
They let the lightning arcs and the impact calculation follow the exact
same frames without loading object positions, anchors, tiles or palettes.
The timing curve and long-animation cap are unchanged.
