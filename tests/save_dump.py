"""Exercise the independent host checker with an actual full game fixture."""
from contextlib import redirect_stdout
import io
from pathlib import Path
import struct
import subprocess
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from qa_temp import scratch
from verify_save import BANK, BODY, BOXES, COMMIT, SECTOR, ISLANDS, EAST, OUTER, FLY, check, verify, transfer_pending


def update_crc(bank):
    size = int.from_bytes(bank[COMMIT+16:COMMIT+18], "big")
    length = int.from_bytes(bank[COMMIT+10:COMMIT+12], "big")
    body = bank[:4524]+bank[4736:5688] if length == 5476 else bank[:length]
    raw = bank[COMMIT:COMMIT+18] + body + bank[SECTOR:SECTOR+size]
    struct.pack_into(">I", bank, COMMIT+18, zlib.crc32(raw))


def main():
    full = subprocess.check_output(["build/test_save", "--full-fixture"])
    (a, b), chosen = check(full)
    assert (a.state, b.state, chosen) == ("ok", "empty", 0)
    assert (a.generation, a.party, a.boxed) == (1, 6, 600)
    assert check(bytes(2*BANK))[1] is None
    assert check(b"\xff"*(2*BANK))[1] is None
    for size in (2*BANK-1, 2*BANK+1):
        try:
            check(bytes(size))
        except ValueError:
            continue
        raise AssertionError("bad size accepted")
    for cut in range(8,12):
        interrupted = full[:COMMIT+cut] + b"\xff"*(BANK-COMMIT-cut)
        assert check(interrupted+full[:BANK])[0][0].state == "damaged"
    locked = bytearray(full)
    locked[2*BANK-SECTOR+120:2*BANK-SECTOR+128] = b"IW64LINK"
    assert not transfer_pending(full) and transfer_pending(locked)
    assert transfer_pending(b"".join(locked[i:i+4][::-1] for i in range(0, len(locked), 4)))
    assert check(locked)==check(full)
    previous = bytearray(full[:BANK])
    struct.pack_into(">I", previous, COMMIT+12, 0xffffffff)
    update_crc(previous)
    current = bytearray(full[:BANK])
    struct.pack_into(">I", current, COMMIT+12, 0)
    update_crc(current)
    data = bytes(previous + current)
    assert check(data)[1] == 1 and check(current+previous)[1] == 0
    reversed_words = b"".join(data[i:i+4][::-1] for i in range(0, len(data), 4))
    assert check(reversed_words) == check(data)
    for offset, why in [(SECTOR, "individual checksum"), (BODY-BOXES+1, "duplicate")]:
        bad = bytearray(current)
        if offset == SECTOR:
            bad[offset] ^= 1
        else:
            bad[offset] = bad[offset-1]
            bad[offset+20] = bad[offset+19]
        assert "CRC-32" in check(previous+bad)[0][1].reason
        update_crc(bad)
        slots, chosen = check(previous+bad)
        assert chosen == 0 and why in slots[1].reason
    current[COMMIT+9] = 2
    assert check(previous+current)[0][1].state == "incompatible"
    mixed = subprocess.check_output(["build/test_save", "--island-fixture"])
    assert mixed[:BANK] == full[:BANK]
    assert struct.unpack_from(">HH", mixed, BANK+COMMIT+8) == (2, 4266)
    assert ISLANDS.size == 68
    (a, b), chosen = check(mixed)
    assert (a.state, b.state, chosen) == ("ok", "ok", 1)
    assert (b.generation, b.party, b.boxed) == (2, 6, 600)
    payload = ISLANDS.unpack_from(mixed, BANK+BODY)
    assert payload[:11] == ((1 << 30)-1, (1 << 25)-1, 0x7a, 0x7b, 2, 21, 22, 45, 7, 5, 8191)
    assert payload[11] & (3 << 40) == 3 << 40 and payload[16] == 0
    assert mixed[BANK+118:BANK+126][-1] & 63 == 63
    assert mixed[BANK+BODY-BOXES:BANK+BODY] == mixed[BODY-BOXES:BODY]
    swapped = b"".join(mixed[i:i+4][::-1] for i in range(0, len(mixed), 4))
    assert check(swapped) == check(mixed)
    # Challenge mode is independent of the two Fly collectibles.
    assert mixed[BANK+23] and not mixed[BANK+FLY]
    for bit in (29, 30, 31):
        changed = bytearray(mixed[BANK:])
        changed[BODY] ^= 1 << (bit-24)
        update_crc(changed)
        slots, chosen = check(mixed[:BANK]+changed)
        assert chosen == (1 if bit == 29 else 0)
        if bit > 29:
            assert "invalid island progress" in slots[1].reason
            changed[FLY] = 1
            update_crc(changed)
            assert check(mixed[:BANK]+changed)[1] == 1
            changed[23] = 0
            update_crc(changed)
            assert check(mixed[:BANK]+changed)[1] == 0
    for offset, why in [(BODY, "progress"), (BODY+17, "island"), (BODY+20, "objects"),
                        (118, "objects"), (SECTOR, "individual checksum")]:
        bad = bytearray(mixed[BANK:])
        bad[offset] ^= 0x80
        slots, chosen = check(mixed[:BANK]+bad)
        assert chosen == 0 and "CRC-32" in slots[1].reason
        update_crc(bad)
        slots, chosen = check(mixed[:BANK]+bad)
        assert chosen == 0 and why in slots[1].reason
    for finish in range(1, 8):
        deck = bytearray(mixed[BANK:])
        deck[114] = finish << 1
        update_crc(deck)
        slots, chosen = check(mixed[:BANK]+deck)
        assert chosen == 0 and "skateboard" in slots[1].reason
        if finish <= 4:
            deck[114] |= 1 << (finish+3)
            update_crc(deck)
            assert check(mixed[:BANK]+deck)[1] == 1
    pinkan = subprocess.check_output(["build/test_save", "--pinkan-fixture"])
    assert pinkan[BANK:] == mixed[BANK:]
    assert struct.unpack_from(">HH", pinkan, COMMIT+8) == (3, 4414)
    assert EAST.size == 148
    base = BODY + ISLANDS.size
    (a, b), chosen = check(pinkan)
    assert (a.state, b.state, chosen) == ("ok", "ok", 0), (a, b, chosen)
    assert (a.generation, a.party, a.boxed) == (3, 6, 600)
    assert ISLANDS.unpack_from(pinkan, BODY)[5:7] == (39, 46)
    assert EAST.unpack_from(pinkan, base)[4:10] == (2047, 15, 0x2fc, 4706, 0x409, 0x7a)
    swapped = b"".join(pinkan[i:i+4][::-1] for i in range(0, len(pinkan), 4))
    assert check(swapped) == check(pinkan)
    # First reject a torn bank, then check the field itself after repairing CRC.
    for offset, mask, why in [(0, 0x80, "objects"), (32, 0x80, "visit"), (32, 4, "visit"),
                              (37, 16, "progress"), (39, 1, "eastern"), (43, 2, "eastern"),
                              (46, 1, "progress"), (49, 64, "Radio"), (59, 1, "Jump Dex"),
                              (63, 1, "Jump Dex"), (71, 7, "Radio"), (79, 1, "tank"),
                              (82, 129, "Magikarp"), (147, 2, "boulder")]:
        bad = bytearray(pinkan[:BANK])
        bad[base+offset] ^= mask
        slots, chosen = check(bad+pinkan[BANK:])
        assert chosen == 1 and "CRC-32" in slots[0].reason
        update_crc(bad)
        slots, chosen = check(bad+pinkan[BANK:])
        assert chosen == 1 and why in slots[0].reason, (offset, slots)
    # A v3 Pinkan ride token uses the 17th bit of the eastern word.
    rail = bytearray(pinkan[:BANK])
    rail[base+43] |= 1
    update_crc(rail)
    assert check(rail+pinkan[BANK:])[1] == 0
    outer = subprocess.check_output(["build/test_save", "--outer-fixture"])
    assert outer[:BANK] == pinkan[:BANK]
    assert struct.unpack_from(">HH", outer, BANK+COMMIT+8) == (4, 4504)
    assert OUTER.size == 90
    base += EAST.size
    (a, b), chosen = check(outer)
    assert (a.state, b.state, chosen) == ("ok", "ok", 1), (a, b, chosen)
    assert (b.generation, b.party, b.boxed) == (4, 6, 600)
    assert ISLANDS.unpack_from(outer, BANK+BODY)[5:7] == (54, 62)
    assert OUTER.unpack_from(outer, BANK+base)[10:] == (0x7ffff, 0xffffffff, 31, 0)
    swapped = b"".join(outer[i:i+4][::-1] for i in range(0, len(outer), 4))
    assert check(swapped) == check(outer)
    for offset, mask, why in [(0, 128, "objects"), (72, 1, "objects"),
                              (80, 128, "visit"), (88, 32, "reef"), (89, 3, "gym")]:
        bad = bytearray(outer[BANK:])
        bad[base+offset] ^= mask
        assert "CRC-32" in check(outer[:BANK]+bad)[0][1].reason
        update_crc(bad)
        slots, chosen = check(outer[:BANK]+bad)
        assert chosen == 0 and why in slots[1].reason, (offset, slots)
    menu = subprocess.check_output(["build/test_save", "--menu-fixture"])
    assert menu[BANK:] == outer[BANK:]
    assert struct.unpack_from(">HH", menu, COMMIT+8) == (5, 4518)
    assert struct.unpack_from(">HB", menu, 4504) == (0x102, 31)
    assert menu[4507] == menu[4517] == 1
    (a, b), chosen = check(menu)
    assert (a.state, b.state, chosen) == ("ok", "ok", 0), (a, b, chosen)
    assert (a.generation, a.party, a.boxed) == (5, 6, 600)
    assert check(b"".join(menu[i:i+4][::-1] for i in range(0, len(menu), 4))) == check(menu)
    for pos, mask, why in [(4504, 4, "shortcut"), (4506, 32, "settings"),
                           (4517, 2, "Berry Log"), (331+434+72+0x334, menu[331+434+72+0x334], "missing")]:
        bad = bytearray(menu[:BANK])
        bad[pos] ^= mask
        assert "CRC-32" in check(bad+menu[BANK:])[0][0].reason
        update_crc(bad)
        slots, chosen = check(bad+menu[BANK:])
        assert chosen == 1 and why in slots[0].reason, (pos, slots)
    options = subprocess.check_output(["build/test_save", "--options-fixture"])
    assert options[:BANK] == menu[:BANK]
    assert struct.unpack_from(">HH", options, BANK+COMMIT+8) == (6, 4520)
    assert struct.unpack_from(">H", options, BANK+4518) == (0x9ff,)
    (a, b), chosen = check(options)
    assert (a.state, b.state, chosen, b.generation, b.boxed) == ("ok", "ok", 1, 6, 600)
    for pos, mask, why in [(4517, 2, "Berry Log"), (4518, 2, "frame"), (4518, 128, "frame")]:
        bad = bytearray(options[BANK:])
        bad[pos] ^= mask
        assert "CRC-32" in check(options[:BANK]+bad)[0][1].reason
        update_crc(bad)
        slots, chosen = check(options[:BANK]+bad)
        assert chosen == 0 and why in slots[1].reason, (pos, slots)
    wardrobe = subprocess.check_output(["build/test_save", "--wardrobe-fixture"])
    assert wardrobe[BANK:] == options[BANK:]
    assert struct.unpack_from(">HH", wardrobe, COMMIT+8) == (7, 4524)
    assert struct.unpack_from(">BHB", wardrobe, 4520) == (1, 0x231, 5)
    assert wardrobe[4504:4520] == options[BANK+4504:BANK+4520]
    (a, b), chosen = check(wardrobe)
    assert (a.state, b.state, chosen, a.generation, a.boxed) == ("ok", "ok", 0, 7, 600)
    assert check(b"".join(wardrobe[i:i+4][::-1] for i in range(0, len(wardrobe), 4))) == check(wardrobe)
    for pos, mask in ((4520, 3), (4521, 128), (4522, 1), (4523, 4), (4523, 250)):
        bad = bytearray(wardrobe[:BANK])
        bad[pos] ^= mask
        assert "CRC-32" in check(bad+wardrobe[BANK:])[0][0].reason
        update_crc(bad)
        slots, chosen = check(bad+wardrobe[BANK:])
        assert chosen == 1 and "wardrobe" in slots[0].reason, (pos, slots)
    world = subprocess.check_output(["build/test_save", "--world-fixture"])
    assert world[:4524] == wardrobe[:4524] and world[SECTOR:] == wardrobe[SECTOR:]
    assert struct.unpack_from(">HH", world, COMMIT+8) == (8, 5476)
    assert struct.unpack_from(">4BHH", world, 4736) == (51, 20, 69, 0, 68, 0)
    assert check(world) == check(wardrobe)
    assert check(b"".join(world[i:i+4][::-1] for i in range(0, len(world), 4))) == check(world)
    for pos in (0, 1, 2, 3, 4, 5, 6, 7, 8, 31, 32, 895, 896, 951):
        bad = bytearray(world[:BANK])
        bad[4736+pos] += 1
        assert "CRC-32" in check(bad+world[BANK:])[0][0].reason
        update_crc(bad)
        slots, chosen = check(bad+world[BANK:])
        assert chosen == 1
        assert slots[0].state == ("incompatible" if pos in (0, 1, 2, 4, 5) else "damaged")
    future = bytearray(outer)
    future[BANK+COMMIT+9] = 8
    assert check(future)[0][1].state == "incompatible"
    with scratch("save-dump-") as folder, redirect_stdout(io.StringIO()):
        src = Path(folder) / "source.flash"
        dst = Path(folder) / "backup.flash"
        src.write_bytes(reversed_words)
        verify(src, dst)
        assert src.read_bytes() == dst.read_bytes() == reversed_words
        for existing in (src, dst):
            try:
                verify(src, existing)
            except FileExistsError:
                continue
            raise AssertionError("backup overwrote a file")
        assert src.read_bytes() == dst.read_bytes() == reversed_words
        src.write_bytes(swapped)
        latest = Path(folder) / "island-backup.flash"
        verify(src, latest)
        assert src.read_bytes() == latest.read_bytes() == swapped
    print("Independent FlashRAM checks passed for v1 through v8, 600 records, torn banks, rollover and backups.")


if __name__ == "__main__":
    main()
