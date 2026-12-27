# Asset guide

Run the commands below from the project root. The standard build and `make check` work with the files in this checkout and the build tools in the [setup guide](../README.md#build-the-cartridge).

| Location | What belongs here |
| --- | --- |
| [title/](title/) | The two title graphics. The build packs `orange64.png` and `stadium.svg` into `build/title.lz4`. |
| [elaine/](elaine/) | Original player meshes, texture pages, rig and animation data used when editing Orange. |
| [people/](people/) and [trainers/](trainers/) | Converted character art for model editing, packing and visual checks. |
| [cries/](cries/) | Indexed recordings. See the [cry conversion guide](../docs/legacy-cries.md). |
| [sounds/](sounds/) | Sound effects and ambience sources. |
| [music/](music/) and [instruments/](instruments/) | Sources for [soundtrack authoring](../docs/music-ensemble.md). The cartridge build uses the prepared scores and bank in `filesystem/`. |
| Files directly under `art/` | Game-ready meshes, animation, textures, palettes and source tiles used by the game, asset tools and map editor. |

## Orange and the Elaine rig

Keep the original rig in `art/elaine/` separate from the active player. The mesh generator reads three original meshes from this directory. The face painter also reads the original texture pages for shading. The original `actors.c`, `rig_data.h` and `motion.bin` document how the base rig moves. Edit the live code in `src/` and the active motion bank in `art/`.

To regenerate Orange after a model edit, run `python3 -B tools/orange.py` with NumPy installed. This writes `hero_far.mesh`, `hero.mesh`, `hero_close.mesh` and `hero.rgba16` at the top of `art/`. Run `python3 -B tools/boutique_models.py --check` to compare the [outfit bank](../docs/wardrobe.md) against the current model.

## Optional library

The default library is `../IslandWalker64-Archive` relative to the project. Point `IW_ARCHIVE` at another trusted library to use it. Keep comparison renders, source archives and exported models there. The original Elaine model exports belong in `reference/Elaine/models/` inside that library.

| Optional tool | Directory under the project or library |
| --- | --- |
| ParaLLEl N64 core for [controller tests](../tests/README.md) | `.sdk/test/` containing `parallel_n64_libretro.so`. Set `IW_CORE_DIR` to override discovery. |
| Mesh simplification | `.sdk/mesh/` |
| MIDI and instrument tools | `.sdk/synth/` |
| Khronos glTF validator | `.sdk/gltf/node_modules/gltf-validator/` |

The tools prefer a local installation when both locations contain the same optional package.

## Previews and scratch files

| Folder | Contents |
| --- | --- |
| Library `preview/` | Curated screenshots, clips and the gallery in `index.html`. |
| Library `build/previews/` | Draft cry recordings, room pictures, tile sheets, the battle effect viewer and instrument comparisons. Without a library, those tools write to the project's `build/` folder. |
| Project `build/qa-temp/` | Temporary files on the checkout drive. Use `tools/qa_temp.py` to clean up after each job. |

Use `--output` to choose a different location for a cry preview, `--out` for the effect viewer and `--no-previews` to skip room pictures when rebuilding interiors.
