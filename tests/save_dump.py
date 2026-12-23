"""Exercise the independent host checker with an actual full game fixture."""
from contextlib import redirect_stdout
import io
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from verify_save import BANK, BODY, BOXES, COMMIT, SECTOR, ISLANDS, check, verify


def update_crc(bank):
    size = int.from_bytes(bank[COMMIT+16:COMMIT+18], "big")
    length = int.from_bytes(bank[COMMIT+10:COMMIT+12], "big")
    raw = bank[COMMIT:COMMIT+18] + bank[:length] + bank[SECTOR:SECTOR+size]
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
    # Old v2 files have bit 29 clear. Only the two high bits are reserved.
    for bit in (29, 30, 31):
        changed = bytearray(mixed[BANK:])
        changed[BODY] ^= 1 << (bit-24)
        update_crc(changed)
        slots, chosen = check(mixed[:BANK]+changed)
        assert chosen == (1 if bit == 29 else 0)
        if bit > 29:
            assert "invalid island progress" in slots[1].reason
    for offset, why in [(BODY, "progress"), (BODY+17, "island"), (BODY+20, "objects"),
                        (118, "objects"), (SECTOR, "individual checksum")]:
        bad = bytearray(mixed[BANK:])
        bad[offset] ^= 0x80
        slots, chosen = check(mixed[:BANK]+bad)
        assert chosen == 0 and "CRC-32" in slots[1].reason
        update_crc(bad)
        slots, chosen = check(mixed[:BANK]+bad)
        assert chosen == 0 and why in slots[1].reason
    future = bytearray(mixed)
    future[BANK+COMMIT+9] = 3
    assert check(future)[0][1].state == "incompatible"
    with TemporaryDirectory() as folder, redirect_stdout(io.StringIO()):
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
    print("Independent FlashRAM checks passed for v1/v2, 600 records, torn banks, rollover and backups.")


if __name__ == "__main__":
    main()
