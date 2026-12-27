# IslandWalker Transfer Pak

**Experimental.** The N64 game can trade one boxed Pokémon for another or
copy an IslandWalker box to Orange 64. Both games have 30 boxes of 20 slots.
The Windows build was tested with RMG 0.9.2, the IslandWalker GBC ROM and
disposable saves. Physical cartridges and a physical Pak still need testing.

## Rosalie’s Mupen GUI

Follow the [RMG setup guide](../release/RMG.txt) with the separate
`IslandWalker64-RMG.z64`. In the ROM list, right-click **Edit Game Settings**.
Choose **8 MB**, **Flash RAM** and **Transfer Pak → Yes** in **Game → Game**.
In **Game → Core**, enable **Override core settings** and select **Cached
Interpreter**. Choose **paraLLEl** video and **paraLLEl RSP** in **Game →
Plugins**. See the [per-game controls in RMG 0.9.2](https://github.com/Rosalie241/RMG/blob/v0.9.2/Source/RMG/UserInterface/Dialog/SettingsDialog.ui#L2059-L2532).

In **Settings → Input**, select port 1 and **Options**. Set **Controller Pak**
to **Transfer**. In the [Transfer Pak tab](https://github.com/Rosalie241/RMG/blob/v0.9.2/Source/RMG-Input/UserInterface/OptionsDialog.ui#L38-L158)
choose your IslandWalker `.gbc` and a private working copy of its 64 KiB
`.sav`. Close the GBC emulator first. Back up both saves as a pair and
stop RMG normally before reopening the Game Boy file. The N64 `.fla` file
uses 128 KiB. A save state can roll one side of a trade back in time.

## In the game

1. Save IslandWalker normally on the Game Boy. Back up both games. Fit the
   cartridge in the Transfer Pak. Connect it to a controller before power-on.
2. Load Orange 64 and open the PC with **Start → Z**. **L** saves your current adventure.
   **R** opens Transfer Pak from the PC home screen. Choose Auto or a
   controller port with Left/Right, then press **A**. No write happens here.
3. The left grid is the GBC save. The right grid is Orange 64. Use **L/R**
   to cycle boxes on the active side and the stick or D-pad to inspect a
   slot. From GBC Box 1, press **L** for a read-only party view.
4. For a **trade**, select a Game Boy Pokémon, then an Orange 64 offer.
   Both slots must be occupied. Check the names, levels, original trainers
   and held items. The selection starts on Cancel. Move to Yes and press
   **A** to update both games.
5. For **Import Box**, press **Z**. Choose a GBC box, then an empty Orange
   64 box. The first empty box is suggested. Confirm to copy the box name
   and occupied slots, including gaps. The destination keeps its wallpaper.
   This saves Orange 64 and leaves IslandWalker untouched. Repeat with
   another empty box to import more. Copying the same box again duplicates
   its contents.
6. Keep both cartridges connected until the result appears. An accepted
   transfer also saves your current Orange 64 adventure. Imports and swaps
   register received species in the Pokédex. Reconnect to see both results.

Temporary rentals, Eggs, Mail, battle-only forms, unknown IDs and damaged
records are excluded. An unsupported member stops a whole box import. Move
party members into storage with the original game's PC first. A trade
exchanges the stored forms as they are. It doesn't trigger a link evolution.
This feature is independent of multiplayer link rooms.

## After an interruption

Leave both saves alone. Reconnect the **same** Game Boy cartridge and start
Orange 64. Confirm Recovery at boot, or open the PC and press **R**. If
the N64 committed the trade, recovery completes it. Otherwise it restores the
GBC pages from before the trade. If a cartridge changed, the repair refuses
to overwrite it. Keep backups of both files together. Don't clear the marker
manually, play the Game Boy game or load an earlier emulator state in between.

## Storage and implementation

[Cartridge identification and the SRAM codec](../src/gbc_cart.c) target
the 64 KiB IslandWalker MBC30 layout at source revision dc2ab13c. Earlier
32 KiB saves use a different layout. The [driver](../src/transfer_device.c)
checks accessory type, cartridge header, power, reset, Joybus status and
readback. It accesses the eight SRAM banks through 32-byte pages. No ROM
data, clock registers or party bytes are used as destinations.

The [transaction](../src/transfer.c) reads the complete GBC save twice and
compares every page. The native game prepares a new independently owned PC,
checks its save and chooses the next N64 generation. For trades, it reserves a
fresh GBC record and journals the affected pages in the FlashRAM sector
at `0x0c000`. A separate activation record in the sector at `0x1c000`
includes the log CRC and the marker `IW64LINK` at `0x1c078`. A live marker
blocks ordinary saves. Only after both sectors verify does the game write
GBC pages in order, checking each change before committing the new N64
generation. Clearing the activation sector completes the trade. An inactive
log can remain until the next transaction. Keep the full 128 KiB when
backing up [Orange 64 saves](saves.md).

## Reproducing the checks

See [controller replays](../tests/README.md#transfer-pak). The host suite
uses synthetic FlashRAM and SRAM. It tests interrupted writes, recovery
after reboot, new saves after recovery, failed acknowledgements, an altered
neighboring slot, unsupported records and a different save on reconnect.
`TransferTest.z64` uses a volatile synthetic GBC cartridge and belongs only
in isolated tests. All three playable builds use the real driver.
