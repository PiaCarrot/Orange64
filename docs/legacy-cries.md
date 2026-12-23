# Pokémon cries

The supplied `cries-main.zip` is the only audio source for this bank.
All 418 base species have a recording. The game uses `bd_base_species`
to resolve regional forms, partners and Megas, so all 552 IslandWalker
species and form IDs can play their base species’ cry.

`tools/cry_bank.py` uses the National Pokédex number for the filename
under `cries-main/cries/pokemon/`. Wingull is IslandWalker 254 and
uses recording 278. Mew is 417 and uses recording 151.

| IslandWalker base IDs | Source folder | Calls |
| --- | --- | ---: |
| 1–349, 413–414, 417–418 | `legacy` | 353 |
| 350–412, 415–416 | `latest` | 65 |

The second group has no legacy recording in the archive. The packer
checks this before using the newer audio. It appends the new calls after
the original 353 so their packet offsets, gains and audio remain unchanged.

To rebuild with Python 3 and FFmpeg in WSL, run the following from the
project root. The second invocation verifies the packed bytes. The local
conversion used FFmpeg 4.4.2.

```sh
/usr/bin/python3 tools/cry_bank.py /path/to/cries-main.zip
/usr/bin/python3 tools/cry_bank.py /path/to/cries-main.zip --check
```

The packer resamples to mono at 22,050 Hz. It trims the Vorbis recordings
to the Ogg end granule. Meltan and Melmetal use MP3 inside files named
`808.ogg` and `809.ogg`. FFmpeg reads these as seekable MP3 files to
remove the encoder padding using their Xing headers.

The packer measures active windows with a high shelf to balance bright
calls against lower growls. The shelf only affects the level measurement.
Fades cover the first 128 and last 240 samples. Each clip has its own gain.
FFmpeg encodes mono IMA ADPCM with trellis search. The packer decodes
every packet to check for clipping, reduces the input gain if needed and
measures the final playback level. The bank occupies 4,245,296 bytes
including the directory and packet padding.

Call `cry_start(species)` once per event. New requests fade out an existing
cry over 128 samples. Unsupported IDs leave playback alone. Pass the
cached stereo buffer to `cry_mix(music, frames)` immediately after
`mixer_poll`, before room reflections and other effects. Music falls
about 3 dB over 96 frames and returns to its original gain over 1,920
frames. The MIDI cursor and channel allocation continue unchanged.

The 16-byte big-endian header stores `IWC3`, the highest IslandWalker base
ID, sample rate, file size and clip count. Entry `16 * species` contains
the 16-bit base ID and gain, 32-bit byte offset and frame count, 16-bit
National number and two zero padding bytes. `tools/check_assets.py`
checks all 418 entries and verifies that their packet ranges fill the
bank without overlaps or gaps.

The N64 fetches a single 256-byte packet at a time. A packet begins with a
little-endian signed predictor, step index and reserved byte. The remaining
252 bytes carry 504 codes, low nibble first. Including the initial predictor
gives 505 audio frames. The mixer stops at the true frame count even for a
partly filled final block. The decoder uses a precomputed delta table and
one predictor, with no allocation or seek per sample.
