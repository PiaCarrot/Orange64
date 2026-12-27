# Orange’s wardrobe

In Kinnow City, look for the **Citrus Boutique** sign, striped awning and two dresses in the windows. Walk north through the glass doors or press **A** when the Boutique prompt appears. The entrance faces the sidewalk at field coordinates **(181, 57)**.

## Try on, buy and change

| Control | At the rack |
| --- | --- |
| Up / Down | Preview the next or previous outfit on Orange. |
| Left / Right or L / R | Turn Orange in 30° steps. |
| Start | Switch between the list and a larger view. |
| Z | Switch between the full shop and the outfits you own. |
| A | Buy the selected outfit, wear an owned one, or change pose if Orange is already wearing it. |
| B | Back out of a prompt or the larger view. Press B at the rack to leave. |

Browsing is free. At **Buy this outfit?**, check the price and remaining balance. **A** confirms the purchase and **B** cancels. If you are short, the shop shows how much more you need. After purchase, **A** puts the outfit on and **B** keeps it for later. Changing back to an outfit you own is free.

Save your adventure after leaving the shop. Continue restores your money, purchases and the outfit Orange was wearing. The [separate fitting-room test cartridge](../tests/README.md#citrus-boutique) uses a disposable wallet and starts fresh at each boot.

## Catalogue and save IDs

The shop starts with Seifuku and puts Classic last. The IDs below are the stable values in [outfits.h](../src/outfits.h). Prices come from [boutique.c](../src/boutique.c).

| ID | Outfit | Price | Model |
| ---: | --- | ---: | --- |
| 0 | Classic | Owned at start | Original |
| 1 | Seifuku | 2,400 | Sailor uniform |
| 2 | Santa Suit | 3,800 | Winter coat and hat |
| 3 | Indigo | 2,900 | Jacket and cargo shorts |
| 4 | Rocket Black | 5,600 | Black uniform, white gloves and boots |
| 5 | Rocket White | 5,600 | White uniform, dark gloves and boots |
| 6 | Lagoon | 1,800 | Classic in turquoise and teal |
| 7 | Blossom | 1,800 | Classic in rose and plum |
| 8 | Citrus | 1,800 | Classic in lemon and green |
| 9 | Midnight | 2,100 | Classic in indigo and lavender |

The first purchase selects [save version 7](saves.md). Switching back to Classic keeps every purchase. Earlier saves load with Classic owned and equipped. The four bytes at offset `0x11a8` in each version 7 bank hold format byte `1`, a big-endian 16-bit ownership mask and the equipped ID. Bit 0 must be set, every set bit must identify a known outfit and the equipped outfit must be owned. For example, `01 00 11 04` means Classic and Rocket Black are owned, with Rocket Black equipped.

## How the models share space

[boutique_models.py](../tools/boutique_models.py) builds four distances per outfit on Orange’s 22-joint rig. They correspond to `hero_close.mesh`, `hero.mesh`, `hero_far.mesh` and `hero_wide.mesh` in `art/`. Five outfits use tailored geometry. The four dyes reuse Classic geometry at every distance. [boutique_art.py](../tools/characters/boutique_art.py) supplies garment colors and texture pages.

The generator compares complete Tiny3D draw batches with vertex colors masked out. A matching batch reuses the Classic mesh at that distance or a previously stored garment batch. Each assembly entry records the source offset, byte length and number of color changes. The high offset bit selects Classic. Each change holds a vertex index and three RGB bytes. A zero-length entry ends the list. The generator reassembles each mesh and checks it byte for byte before writing the bank.

The generated pair is `art/outfits.bin` and `src/outfit_bank.inc`. The Makefile copies the binary into the cartridge filesystem. The directory gives four assembly offsets and eight optional material offsets per outfit. Identical 64 × 32 RGBA16 pages share storage. A zero material offset keeps Orange’s usual texture. Both Rocket uniforms use the same open-eye and blink pages.

The current bank occupies **318,624 bytes**. [outfit_mesh.inc](../src/outfit_mesh.inc) allocates **107,008 bytes** on the first non-Classic selection, covering 80,176 bytes for four meshes, six 4,096-byte texture pages and 2,256 bytes for the longest assembly list. It reuses that memory when Orange changes clothes. Returning to Classic uses the original meshes immediately.

## Rendering paths

* [main.c](../src/main.c) selects the saved outfit before drawing the adventure. The title sequence uses Classic. [boutique_scene.inc](../src/boutique_scene.inc) selects the preview independently, so browsing leaves the equipped ID alone.
* [actors.c](../src/actors.c) selects Orange’s detail level, substitutes the corresponding dressed mesh and applies any texture overrides. The same actor code handles walking, indoor scenes, riding, reflections and the fitting pose. NPCs and opponents have separate roles.
* [versus_stage.inc](../src/versus_stage.inc) draws the VS introduction, Trainer Card and badge case. [stage_trainers.inc](../src/stage_trainers.inc) and [stage.inc](../src/stage.inc) use the actor for battle entrances, sidelines and throws. [rooms.inc](../src/rooms.inc) handles the Gym reward presentation. The badge follows the hand pose.

## Verify changes

From the repository root, use a Python environment with NumPy to verify the generated pair. Omit `--check` to regenerate both files after changing the meshes or fabrics.

```sh
python3 -B tools/boutique_models.py --check
```

With the [controller test setup](../tests/README.md), run the Kinnow purchase and cold-restart test against the regular cartridge. It buys Rocket Black, saves, boots again and changes back to Classic while checking ownership and the wallet.

```sh
make -j4 all build/expedition
IW_SAVE_TEST=build/boutique-story /usr/bin/python3 -B tests/cart_restart.py --boutique
```

For a quick outfit comparison, the following isolated Gym fixture starts in front of Cissy with a full party and 600 boxed Pokémon. Set `id` to any catalogue ID from `0` to `9`. The fixture grants and equips that outfit. The replay writes only to the selected test folder.

```sh
id=4
export IW_SAVE_TEST="build/wardrobe-$id"
mkdir -p "$IW_SAVE_TEST"
IW_FULL_PC=1 IW_OUTFIT="$id" IW_TIME=50400 build/expedition cissy >"$IW_SAVE_TEST/start.flash"
IW_DRAM=8 IW_TIME=14:00:00 /usr/bin/python3 -B tests/cart_restart.py intro start \
    156 12,0 96 $(printf '8,0 16 %.0s' $(seq 1 30))
```

Compare `intro-23.png` for the VS close-up, `intro-33.png` for the trainer entrance and `intro-58.png` for the throw. The standard `--gym` regression uses Classic and checks legacy save versions. Leave `IW_OUTFIT` unset for that test.
