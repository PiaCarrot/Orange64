"""Check an IslandWalker 64 FlashRAM dump without opening it for writing.

This checks v1 and v2 storage independently of src/save.c. The game also
validates story rules and looks up species, items and moves in its own tables.
"""
import argparse
from dataclasses import dataclass
from pathlib import Path
import struct
import sys
import zlib


BANK, SECTOR, COMMIT = 65536, 16384, 0x1200
HEADER = struct.Struct(">8sHHIHI")
MAGIC = b"IW64SAVE"
BODY, PARTY, BOXES = 4198, 331, 1500
ISLANDS = struct.Struct(">IIHH6BH6Q")
DISTRICT = (0, 0, 0, 0, 1, 1, 1, 2, 3, 3, 3, 4, 5)
OBJECTS = (42, 56, 27, 62, 18, 9)
MON_SIZE, ENTRIES = 52, 157


@dataclass(frozen=True)
class Slot:
    state: str
    reason: str = ""
    generation: int = 0
    trainer: int = 0
    played: int = 0
    party: int = 0
    boxed: int = 0
    name: str = ""

    def __str__(self):
        if self.state != "ok":
            return self.state + (" - " + self.reason if self.reason else "")
        hours, minutes = divmod(self.played // 60, 60)
        return (f"generation {self.generation}, {self.name} #{self.trainer:05d}, "
                f"{hours}h {minutes:02d}m, party {self.party}/6, PC {self.boxed}/600, "
                "checksums OK")


def boxes(metadata, db):
    used = set()
    for i in range(30):
        row = metadata[50*i:50*(i+1)]
        if row[49] >= 29:
            raise ValueError(f"box {i+1} has an invalid theme")
        for j, (entry, bank) in enumerate(zip(row[:20], row[20:40])):
            if not (entry or bank):
                continue
            label = f"box {i+1}, slot {j+1}"
            if not 1 <= entry <= ENTRIES or not 1 <= bank <= 4:
                raise ValueError(f"{label} has an invalid pointer")
            offset = ((bank-1)*ENTRIES + entry-1) * MON_SIZE
            if offset in used or offset+MON_SIZE > len(db):
                raise ValueError(f"{label} points to a duplicate or missing record")
            used.add(offset)
            # IslandWalker's checksum is embedded in the high bits of the
            # 17 name bytes. The last of those bits is reserved and clear.
            raw = db[offset:offset+MON_SIZE]
            total = 127 + sum((k+1)*b for k, b in enumerate(raw[:35]))
            total += sum((k+2)*(b & 127) for k, b in enumerate(raw[35:], 35))
            stored = sum((b >> 7) << (16-k) for k, b in enumerate(raw[35:]))
            if stored != (total & 65535) << 1:
                raise ValueError(f"{label} failed its individual checksum")
    return len(used)


def island_data(body):
    (flags, wins, cave, held, marill, center, heal, score, gifts,
     district, visited, *stored) = ISLANDS.unpack_from(body, BODY)
    area = body[79]
    clinics = (0, 14, 21, 22)
    if (area >= len(DISTRICT) or DISTRICT[area] != district or
            visited >> len(DISTRICT) or not visited & (1 << area)):
        raise ValueError("invalid island or visit mask")
    if any(value >> bits for value, bits in zip(stored, OBJECTS)) or (
            int.from_bytes(body[118:126], "big") >> OBJECTS[district]):
        raise ValueError("invalid district objects")
    if (flags >> 30 or wins >> 25 or marill > 2 or gifts > 7 or score > 45 or
            center not in clinics or heal not in clinics or
            any(block and not 0x76 <= block <= 0x7b for block in (cave, held))):
        raise ValueError("invalid island progress")


def inspect(bank):
    page = bank[COMMIT:COMMIT+128]
    magic, version, length, generation, size, crc = HEADER.unpack_from(page)
    if magic != MAGIC:
        if page in (bytes(128), b"\xff"*128):
            return Slot("empty")
        return Slot("damaged", "unrecognized commit page")
    if (version, length) not in ((1, BODY), (2, BODY+ISLANDS.size)):
        return Slot("incompatible", f"format {version}, body {length} bytes")
    if size % MON_SIZE or size > 4*ENTRIES*MON_SIZE:
        return Slot("damaged", "invalid database length")
    body, db = bank[:length], bank[SECTOR:SECTOR+size]
    if zlib.crc32(page[:HEADER.size-4] + body + db) != crc:
        return Slot("damaged", "CRC-32 mismatch")
    name, end, _ = body[:8].partition(b"\0")
    party = body[PARTY]
    if not name or not end or party > 6 or body[PARTY+1+party] != 255:
        return Slot("damaged", "invalid trainer or party header")
    try:
        # v2 appends after the existing box metadata.
        count = boxes(body[BODY-BOXES:BODY], db)
        if version == 2:
            island_data(body)
    except ValueError as error:
        return Slot("damaged", str(error))
    return Slot("ok", generation=generation, trainer=int.from_bytes(body[8:10], "big"),
                played=int.from_bytes(body[18:22], "big"), party=party, boxed=count,
                name="".join(chr(c) if 32 <= c < 127 else "?" for c in name))


def check(data):
    if len(data) != 2*BANK:
        raise ValueError(f"expected 131072 FlashRAM bytes, got {len(data)}")
    commits = [data[i+COMMIT:i+COMMIT+8] for i in (0, BANK)]
    swapped = MAGIC[3::-1] + MAGIC[:3:-1]
    if MAGIC not in commits and swapped in commits:
        # Some cores expose each 32-bit word in reverse order.
        data = b"".join(data[i:i+4][::-1] for i in range(0, len(data), 4))
    a, b = inspect(data[:BANK]), inspect(data[BANK:])
    delta = (b.generation - a.generation) & 0xffffffff
    if b.state == "ok" and (a.state != "ok" or 0 < delta < 0x80000000):
        newest = 1
    else:
        newest = 0 if a.state == "ok" else None
    return (a, b), newest


def verify(path, backup=None):
    with path.open("rb") as src:
        data = src.read(2*BANK+1)
    slots, newest = check(data)
    for i, slot in enumerate(slots):
        print(f"Bank {'AB'[i]}  {slot}" + ("  [newest intact]" if i == newest else ""))
    if any(s.state == "incompatible" for s in slots):
        print("Keep the original. An unrecognized version blocks in-game saving.")
    if newest is None:
        raise ValueError("no intact save generation found")
    if backup is not None:
        with backup.open("xb") as out:
            out.write(data)
        if backup.read_bytes() != data:
            raise OSError("could not verify backup")
        print(f"Verified an exact copy of both banks in {backup}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("save", type=Path, help="128 KiB FlashRAM file, with the emulator closed")
    parser.add_argument("--backup", type=Path, help="create a verified copy at a new path")
    args = parser.parse_args()
    try:
        verify(args.save, args.backup)
    except (OSError, ValueError) as exc:
        print(f"Save check failed - {exc}", file=sys.stderr)
        sys.exit(1)
