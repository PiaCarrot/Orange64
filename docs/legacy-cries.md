# Editing a Pokémon cry

The source files live in [art/cries](../art/cries). A checkout includes
all 418 recordings needed to build the game. You can preview a change
with Python 3 and FFmpeg alone. The cartridge also needs the
[N64 toolchain](../README.md#build-the-cartridge).

## Try a recording

Run these commands at the root of the checkout in Linux or WSL.
On Ubuntu the audio dependency is available with `sudo apt install ffmpeg`.

```sh
python3 tools/cry_bank.py --preview WINGULL
python3 tools/cry_bank.py --preview 254 --recording ~/my-call.wav --codec ded
python3 tools/cry_bank.py --preview 254 --recording ~/my-call.wav --codec ima
```

Open the paths printed for `wingull-ded.wav` and `wingull-ima.wav`.
They go in `build/cries/` by default. With the [optional library](../art/README.md#previews-and-scratch-files),
they go in its `build/previews/cries/` directory.
The first two commands use the same output name. Pass `--output build/before.wav`
to the first command to keep a separate copy. The preview includes the
in-game gain and resampling and leaves out background music. It reports
the number of bytes this sound will occupy in the ROM.

### Keep the change

1. Put the recording at `art/cries/wingull.wav`. Use a standard PCM WAV
   or a Vorbis OGG. Mono and stereo inputs work. Keep a short margin of
   silence at each end for the attack and release ramps.
2. Find Wingull in [index.csv](../art/cries/index.csv). Change only the
   filename and, if desired, the codec. This example uses DED.

   ```csv
   id,species,national,file,codec
   254,WINGULL,278,wingull.wav,ded
   ```

3. Run `python3 tools/cry_bank.py --preview WINGULL` to hear the new row.
   Use `make cries` to build the bank, or `make check-cries` to also
   compare every call with the game mixer. The latter uses a host C
   compiler. Both work without an N64 SDK. With the SDK installed,
   `make -j6 check` runs the same tests and builds the game.
4. Start the new ROM. Press **R** at the title, then **C-up** for the form
   viewer. Choose a group with **C-up/C-down** and a pair with **Left/Right**.
   At **Idle**, press **A** to play the call. A party member's summary
   also plays its cry.

Commit the recording and its index edit. Keep a copy of your original
recording if you experiment with compression. All output files under
`build/` and the generated `filesystem/cries.iwc` are ignored by Git.

## How IDs work

The first number is the game's base species ID. The third is the National
Pokédex number. Wingull is 254 in the game and 278 nationally. Mew is
417 in the game and 151 nationally. Installing another recording doesn't
require changing either ID. The species label must match the constant
in [battle_data_ids.inc](../src/battle_data_ids.inc) without the `BD_` prefix.

A new base species needs its own game data and a matching row here.
The CSV supplies the cry and the National mapping used by the model tools.
It does not register battle stats, moves, encounters or models.
Regional forms, partners and Megas follow `bd_base_species` back to
their base row. The current 418 recordings cover all 552 playable IDs.

## Choosing a codec

| Codec | Best starting point | What the N64 reads |
| --- | --- | --- |
| `ded` | Short, bright, handheld-style calls | Four-bit wave values with Huffman-coded differences |
| `ima` | Noisy, layered or quiet recordings that lose detail in DED | 22,050 Hz IMA ADPCM with 505 samples per 256-byte packet |

Both are lossy. Switch the last column to compare choices without
transcoding an already packed clip. Always build from the source file.

The supplied `cries-main.zip` contributed 353 files from `legacy` and
65 from `latest`, copied byte for byte. Two files named `808.ogg` and
`809.ogg` contain MP3 data. The importer honors their Xing padding.
The original ZIP and a Prism checkout are optional. The editable IWC4
bank occupies 2,029,696 bytes. Lossless IMA packet packing brings the
cartridge copy down to 1,893,280 bytes, including its directory and
alignment. The earlier all-IMA bank used 4,245,296 bytes.

Each preview prints the aligned payload size in both banks. Replacing
one call keeps its 16-byte directory entry. Subtract the old cartridge
size from the new one to estimate the change. A new slot needs a
directory entry too. Run `make budget` for the full build total.

Make caches conversions under `build/cry-cache/` and invalidates them
when the input bytes, codec, converter, Python version or FFmpeg build
change. MP3 decoding uses a private folder under `build/qa-temp/` that
the converter removes after each recording. To check a build independently
of its cache, run

```sh
python3 tools/cry_bank.py --check
```

A local rebuild with the same tools should match byte for byte.
FFmpeg versions can differ. The reference conversion used FFmpeg 4.4.2.
For an unchanged index, the original ZIP can also be checked directly
with `python3 tools/cry_bank.py /path/to/cries-main.zip --check`.

## Build and cartridge formats

The first pass produces `filesystem/cries.iwc` in IWC4 format for editing
and comparison. The build then runs [ima_packets.py](../tools/ima_packets.py)
to produce the cartridge copy, `build/cries.iwc` in IWC5 format. All 353
DED recordings pass through unchanged. The 65 IMA recordings use the same
sample data with a lossless packing pass, saving 136,416 bytes in total.

Both files start with a 16-byte big-endian header followed by one 16-byte
entry per base ID. Entry `i` starts at `16 * i`. Payloads follow in ID order.

| Structure | Fields in order |
| --- | --- |
| Header | `IWC4` or `IWC5`, highest base ID (u16), output Hz (u16), file bytes (u32), entry count (u32) |
| Entry | ID (u16), gain in 1/256 units (u16), byte offset (u32), output frames (u32), National number (u16), tag (u16) |

A zero tag means literal IMA. In IWC5, a set high bit means a packed IMA
record. The remaining 15 bits give the length in 16-byte units. Each
505-frame block restarts its own decoder. A zero fourth byte keeps the
literal block, while other values select the rANS table. A whole call
stays literal when the padded result would take as much space.

For a DED record, the high four bits select 10,512, 13,379,
16,000 or 22,050 Hz (codes 1 through 4). The low twelve bits count
16-byte DMA units. DED keeps the closest supported sample rate at or
above the input rate, up to the output rate. The mixer interpolates to
22,050 Hz using an integer phase accumulator. It stops at the recorded
output length, including when a wave block is partly filled.

[cry_ded.py](../tools/audio/cry_ded.py) implements the DED stream format
described by Pokémon Prism's `utils/dedenc.c` and `audio/ded.asm`.
After centering and fading the input, the converter quantizes to
16 levels with a silent center at 8. The stream holds the prefix tree,
a 0xff terminator, the little-endian count of 32-sample blocks and the
MSB-first delta codes. The N64 builds an eight-bit lookup table once per
call and follows the tree for longer codes. IMA packets begin with a
little-endian signed predictor, step index and reserved byte, then
504 four-bit samples, low nibble first.

[cries.c](../src/cries.c) streams either codec through the same
256-byte buffer. A replacement fades out the previous call over 128
frames before reusing the buffer. The backing music falls about 3 dB
over 96 frames and returns to its original gain over 1,920 frames.
No extra MIDI voice is needed. The [test guide](../tests/README.md)
covers the emulator sweep.
