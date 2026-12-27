# Editing one creature rig

Use [rig_bank.py](../tools/rig_bank.py) to work on one existing group in a
version 8 bank. Extraction uses Python 3 alone. Rebuilding changed motion
requires NumPy. You can work directly from the four banks in `filesystem/`.

The two-byte lookup stores a 12-bit slot number and a four-bit palette.
Slots through 255 retain their original bytes. Use `read_alias` and
`write_alias` in [monster_compact.py](../tools/formats/monster_compact.py) for
higher slots. Slot zero means no model. The format supports 4,095 slots
per bank, subject to the available lookup IDs and game data. Keep each
expanded model within the 37,152-byte runtime slot. `make check-rigs`
checks the slot 255 crossing and round trips representative edits.

The [static texture filter](rom-compression.md#static-color-deltas) leaves
expression pages on their existing fast path. Run `make check-pages` to
check all model and expression pixels after a lossless repack.

## Extract and check

Run from the repository root. This example selects partner Lapras by its
IslandWalker ID. The tool reports the primary ID 131 and both affected IDs
131 and 419. They share a mesh and motion stream.

```sh
python3 -B tools/rig_bank.py extract filesystem/monsters.bin 419 --output build/work/lapras.iwm
python3 -B tools/rig_bank.py replace filesystem/monsters.bin 131 build/work/lapras.iwm --output filesystem/monsters.bin --check
```

`--check` compares bytes without writing a file. Otherwise every command
requires a new output path and refuses to overwrite existing files.

## Make a replacement

The `.iwm` is a one-slot IWM1 v4 bank. Its keys are absolute, fixed-stride
records. It retains the v4 geometry block, compressed material and expression
pages, timeline and alias table. Page pairs can overlap. To change an image,
rebuild the page data through the model exporter. Avoid patching a palette
stream in place. For the exact record layout see
[monster_compact.py](../tools/formats/monster_compact.py) and
[the model pipeline](stadium-motion.md).

Edit the extracted records with your own rig tooling, or run `extract` on
another compatible v8 export to get a replacement. Keep the primary ID,
lookup size, aliases and color rows intact. Pick the correct source bank
when an ID exists twice. Wingull uses `monsters.bin` in the field and
`pbr.bin` in battle.

```sh
python3 -B tools/rig_bank.py replace filesystem/monsters.bin 131 build/work/lapras.iwm --output build/work/monsters.bin
python3 -B tools/rig_bank.py extract build/work/monsters.bin 419 --output build/work/lapras.iwm --check
python3 -B tests/rig_roundtrip.py
```

The replacement checks the draw prefix budget, encodes the mesh and poses,
retains the supplied texture packets, and verifies the extracted result
against the input. Only the selected group and subsequent file offsets can
change. Review the reported IDs before publishing the bank. Intentional
changes to geometry or poses may also require updates to derived attachment
points and test reference values.

On one development PC, four test edits took 0.2–0.8 seconds each in Python
after startup. Rebuilding all 544 rigs took about four minutes. To verify
a clean checkout against the shipped banks, use the full round trip.

```sh
python3 -B tools/monster_motion.py --expand --output build/work/v4
python3 -B tools/monster_motion.py --tables --check --input build/work/v4 --output filesystem
python3 -B tests/texture_pages.py --check
```
