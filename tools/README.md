# Orange 64 tools

Run commands from the project root. Start with [the build guide](../README.md#build-the-cartridge) for the toolchain and [the asset guide](../art/README.md) for source files.

## Common tasks

| Task | Command or starting point |
| --- | --- |
| Build the game and check its assets | `make -j6 check` or `.\Build.ps1` on Windows |
| Check cartridge size | `make budget` for the report or `make planner` for the interactive view |
| Edit a map | Open [Map Editor.cmd](Map%20Editor.cmd) on Windows or run `python3 -B tools/map_editor/run.py` |
| Test a terrain edit | `python3 -B tools/map_editor/bake.py NAVEL` builds in a temporary copy. See [applying map changes](map_editor/BAKING.md) to update the checkout. |
| Check the editor | `make check-editor` |
| Work on a creature | [Rig bank guide](../docs/rig-bank.md) and [rig_bank.py](rig_bank.py) |
| Work on Orange | [Base rig and outfit checks](../art/README.md#orange-and-the-elaine-rig) |
| Audition a cry | `python3 -B tools/cry_bank.py --preview WINGULL` prints the WAV path. See [cry editing](../docs/legacy-cries.md). |
| Check a save | Close the emulator, then use [verify_save.py](verify_save.py) as described in the [save guide](../docs/saves.md). |
| Make a playtest ZIP | `python3 -B tools/package.py --playtest` after building the standard cartridge |
| Package optional exports | `python3 -B tools/package.py --models` for model exports or `python3 -B tools/package.py --music` for the classic desktop album. Both use the optional library. |

## Where the code lives

Commands stay directly under `tools/`. They import the modules below. Keep the files together when copying a checkout, including small tables like [field_regions.py](world/field_regions.py), which tells the packers where each district starts.

| Folder | What to edit there |
| --- | --- |
| [map_editor/](map_editor/) | 3D editor, height patches, terrain baking and editor tests |
| [world/](world/) | Districts, coastlines, mountains, rooms, furniture and field events |
| [characters/](characters/) | Orange, clothing, trainer models, expressions and poses |
| [creatures/](creatures/) | Creature models, alternate forms, textures and animation |
| [audio/](audio/) | Cry encoding, effects, instruments and score arrangements |
| [interface/](interface/) | Menu text, sprite banks and icon checks |
| [formats/](formats/) | Mesh, texture, animation and effect data formats |

[The Makefile](../Makefile) lists build inputs. Many authoring commands regenerate assets already present in `art/` or `filesystem/`. Run them when editing the corresponding source. Game and hardware checks live in [tests/](../tests/README.md).

Some commands share an implementation. For example, [distant_cast.py](distant_cast.py) calls [trainers.py](trainers.py) to build the near and far models together.

## Local files

[Library lookup](library.py) finds the optional authoring archive next to the checkout or at `IW_ARCHIVE`. See [preview locations](../art/README.md#previews-and-scratch-files) for generated drafts and the curated gallery. Use [qa_temp.py](qa_temp.py) for temporary work on the checkout drive.
