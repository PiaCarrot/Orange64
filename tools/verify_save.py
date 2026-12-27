"""Check an IslandWalker 64 FlashRAM dump without opening it for writing.

This checks v1 through v8 storage independently of src/save.c. The game also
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
# Quantities for discs 0x600..0x664 precede the four shell bytes.
FLY = BODY - BOXES - 4 - 101 + (0x65d - 0x600)
ISLANDS = struct.Struct(">IIHH6BH6Q")
EAST = struct.Struct(">4QHIHHIH86s14s")
OUTER = struct.Struct(">10QIIBB")
WORLD = struct.Struct(">4BHH3Q108Q56s")
WORLD_OFFSET = COMMIT + 128
LENGTHS = (0, BODY, BODY+ISLANDS.size, BODY+ISLANDS.size+EAST.size,
           BODY+ISLANDS.size+EAST.size+OUTER.size, BODY+ISLANDS.size+EAST.size+OUTER.size+14,
           BODY+ISLANDS.size+EAST.size+OUTER.size+16, BODY+ISLANDS.size+EAST.size+OUTER.size+20)
LENGTHS += (LENGTHS[7] + WORLD.size,)
DISTRICT = (0, 0, 0, 0, 1, 1, 1, 2, 3, 3, 3, 4, 5,
            6, 6, 7, 7, 7, 6, 8, 8, 8, 8, 8, 9, 9, 9,
            10, 10, 11, 11, 12, 12, 13, 14, 14, 14, 15, 15,
            16, 16, 16, 16, 16, 16, 17, 17, 18, 18, 18, 19)
OBJECTS = (42, 56, 27, 60, 16, 9, 61, 40, 34, 35,
           24, 30, 20, 22, 33, 13, 34, 3, 14, 9)
# v4–7 use the original islands even after the live catalogue grows.
# These reference counts are kept independent of the C serializer.
LEGACY_AREAS, LEGACY_BANKS, LEGACY_ROOMS, LEGACY_TRAINERS = 51, 20, 69, 68
ACTIVE_ROOMS, ACTIVE_TRAINERS, ACTIVE_FINDS = 69, 68, 180
# Save byte 4503 encodes a two-colour switch mask inside the gym.
# In caves it encodes the arrival floor (low 6 bits) and exit number.
# The Celebi chamber is cut off from Fukuhara's other floors.
RETURNS = {**dict.fromkeys(range(19, 24), (83, 85, 213)),
           **dict.fromkeys(range(39, 45), (103, 104, 167)), 41: (105,),
           **dict.fromkeys(range(47, 50), (111, 176)), 50: (3, 5, 6, 9, 10, 12)}
WORLD_RETURNS = {area: tuple((v & 63) | ((v >> 6) << 8) for v in exits)
                 for area, exits in RETURNS.items() if area != 50}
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


def checksum_valid(raw):
    # IslandWalker's checksum uses the high bits of the 17 name bytes.
    # The last of those bits is reserved and clear.
    total = 127 + sum((k+1)*b for k, b in enumerate(raw[:35]))
    total += sum((k+2)*(b & 127) for k, b in enumerate(raw[35:], 35))
    stored = sum((b >> 7) << (16-k) for k, b in enumerate(raw[35:]))
    return stored == (total & 65535) << 1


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
            if not checksum_valid(db[offset:offset+MON_SIZE]):
                raise ValueError(f"{label} failed its individual checksum")
    return len(used)


def island_data(body):
    (flags, wins, cave, held, marill, center, heal, score, gifts,
     district, visited, *stored) = ISLANDS.unpack_from(body, BODY)
    area = body[79]
    clinics = (0, 14, 21, 22)
    areas, trainers, rooms, pinkan = 13, 25, 35, 0
    if len(body) > BODY + ISLANDS.size:
        *districts, high, more, shops, _, east, pinkan, north, stones = EAST.unpack_from(body, BODY+ISLANDS.size)
        visited |= high << 16
        wins |= more << 32
        stored.extend(districts)
        clinics += (39, 46)
        areas, trainers, rooms = 27, 36, 54
        if len(body) >= LENGTHS[7]:
            format_id, owned, equipped = struct.unpack_from(">BHB", body, LENGTHS[6])
            if (format_id != 1 or not owned & 1 or owned >> 10 or
                    equipped >= 10 or not owned & (1 << equipped)):
                raise ValueError("invalid wardrobe")
        if len(body) >= LENGTHS[6] and struct.unpack_from(">H", body, LENGTHS[5])[0] >> 9 >= 5:
            raise ValueError("invalid dialogue frame")
        if len(body) >= LENGTHS[5]:
            item, options = struct.unpack_from(">HB", body, LENGTHS[4])
            if item not in (0, 0x100, 0x102, 0x103, 0x104, 0x105, 0x122) or options & ~31 or body[LENGTHS[5]-1] & ~1:
                raise ValueError("invalid shortcut, settings or Berry Log")
            keys = PARTY + 434 + 72 + 0x334
            count = body[keys]
            if count > 64 or (item and (item & 255) not in body[keys+1:keys+1+count]):
                raise ValueError("registered item missing from Key Items")
        if len(body) >= LENGTHS[4]:
            *districts, top, later_wins, dive, local = OUTER.unpack_from(body, LENGTHS[3])
            if later_wins >> (LEGACY_TRAINERS - trainers):
                raise ValueError("invalid eastern trainer progress")
            visited |= top << 32
            stored.extend(districts)
            clinics += (54, 62, 65)
            areas, rooms, banks = LEGACY_AREAS, LEGACY_ROOMS, LEGACY_BANKS
            high = 0
            if len(body) == LENGTHS[8]:
                areas, banks, rooms, high, count, dig, *tail = WORLD.unpack_from(body, LENGTHS[7])
                for i in range(3):
                    visited |= tail[i] << (64*(i+1))
                stored.extend(tail[3:-1])
                if (any(stored[banks:]) or
                        int.from_bytes(tail[-1], 'little') >> (count - LEGACY_TRAINERS)):
                    raise ValueError("invalid world progress")
                if area == 50:
                    if dig:
                        raise ValueError("invalid gym return")
                elif local or (dig and ((dig & 255) >= areas or dig not in WORLD_RETURNS.get(area, ()))):
                    raise ValueError("invalid Dig return")
            if district >= banks or (high << 8 | body[117]) > ACTIVE_FINDS:
                raise ValueError("invalid district or field finds")
            if dive & ~31 or (local and local not in RETURNS.get(area, ())):
                raise ValueError("invalid reef, gym or cave progress")
        elif east >> 17:
            raise ValueError("invalid eastern island progress")
        if shops & ~0x2fc or (cave and pinkan):
            raise ValueError("invalid eastern island progress")
        if (any(n & 1 for n in stones) or (area != 22 and any(stones[:2])) or
                (area != 23 and any(stones[2:]))):
            raise ValueError("invalid Crystal Cave boulder offsets")
        if (north[1] & 0xc0 or north[2] & 0x80 or north[3] & 0x80 or north[4] & 0xe0 or
                north[6] & 0xc0 or (north[15] and not 12 <= north[15] <= 105) or north[30] or
                any(c < 32 or c > 126 for c in north[23:31].partition(b"\0")[0]) or
                any(north[i+4] & ~north[i] for i in range(7, 11))):
            raise ValueError("invalid Radio or Jump Dex progress")
        growth, tank = int.from_bytes(north[31:34], "big"), north[34:]
        if tank[0]:
            if (tank[0] != 129 or tank[33] or not checksum_valid(tank) or
                    growth < int.from_bytes(tank[8:11], "big")):
                raise ValueError("invalid Magikarp in the lab tank")
        elif growth or any(tank):
            raise ValueError("unexpected data in empty lab tank")
    deck, owned = (body[114] >> 1) & 7, body[114] >> 4
    if deck > 4 or (deck and not owned & (1 << (deck-1))):
        raise ValueError("invalid skateboard finish")
    if (area >= areas or body[80] > rooms or DISTRICT[area] != district or
            visited >> areas or not visited & (1 << area)):
        raise ValueError("invalid island or visit mask")
    if any(value >> bits for value, bits in zip(stored, OBJECTS)) or (
            int.from_bytes(body[118:126], "big") >> OBJECTS[district]):
        raise ValueError("invalid district objects")
    if ((flags >> 30 and not (body[23] and body[FLY])) or wins >> trainers or marill > 2 or gifts > 7 or score > 45 or
            center not in clinics or heal not in clinics or
            any(block and not 0x76 <= block <= 0x7b for block in (cave, held, pinkan))):
        raise ValueError("invalid island progress")


def inspect(bank):
    page = bank[COMMIT:COMMIT+128]
    magic, version, length, generation, size, crc = HEADER.unpack_from(page)
    if magic != MAGIC:
        if page in (bytes(128), b"\xff"*128):
            return Slot("empty")
        return Slot("damaged", "unrecognized commit page")
    if not 1 <= version < len(LENGTHS) or length != LENGTHS[version]:
        # A power cut may leave just a prefix of a supported commit.
        prefix = page[8:].rstrip(b"\xff")
        if len(prefix) < 4 and any(struct.pack(">HH", v, LENGTHS[v]).startswith(prefix)
                                   for v in range(1, len(LENGTHS))):
            return Slot("damaged", "interrupted commit page")
        return Slot("incompatible", f"format {version}, body {length} bytes")
    if size % MON_SIZE or size > 4*ENTRIES*MON_SIZE:
        return Slot("damaged", "invalid database length")
    body = (bank[:LENGTHS[7]] + bank[WORLD_OFFSET:WORLD_OFFSET+WORLD.size]
            if version == 8 else bank[:length])
    db = bank[SECTOR:SECTOR+size]
    if zlib.crc32(page[:HEADER.size-4] + body + db) != crc:
        return Slot("damaged", "CRC-32 mismatch")
    if version == 8:
        areas, banks, rooms, _, trainers = struct.unpack_from(">4BH", body, LENGTHS[7])
        if not (LEGACY_AREAS <= areas <= 251 and LEGACY_BANKS <= banks <= 128 and
                rooms >= LEGACY_ROOMS and LEGACY_TRAINERS <= trainers <= 516):
            return Slot("damaged", "invalid world counts")
        if (areas > len(DISTRICT) or banks > len(OBJECTS) or rooms > ACTIVE_ROOMS or
                trainers > ACTIVE_TRAINERS):
            return Slot("incompatible", "save needs a larger world catalog")
    name, end, _ = body[:8].partition(b"\0")
    party = body[PARTY]
    if not name or not end or party > 6 or body[PARTY+1+party] != 255:
        return Slot("damaged", "invalid trainer or party header")
    try:
        # v2 and later append after the existing box metadata.
        count = boxes(body[BODY-BOXES:BODY], db)
        if version >= 2:
            island_data(body)
    except ValueError as error:
        return Slot("damaged", str(error))
    return Slot("ok", generation=generation, trainer=int.from_bytes(body[8:10], "big"),
                played=int.from_bytes(body[18:22], "big"), party=party, boxed=count,
                name="".join(chr(c) if 32 <= c < 127 else "?" for c in name))


def normalized(data):
    if len(data) != 2*BANK:
        raise ValueError(f"expected 131072 FlashRAM bytes, got {len(data)}")
    commits = [data[i+COMMIT:i+COMMIT+8] for i in (0, BANK)]
    swapped = MAGIC[3::-1] + MAGIC[:3:-1]
    if MAGIC not in commits and swapped in commits:
        # Some cores expose each 32-bit word in reverse order.
        data = b"".join(data[i:i+4][::-1] for i in range(0, len(data), 4))
    return data


def transfer_pending(data):
    """A live lock is separate from the two generations and their CRCs."""
    at = 2*BANK-SECTOR+120
    return normalized(data)[at:at+8] == b"IW64LINK"


def check(data):
    data = normalized(data)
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
    if transfer_pending(data):
        print("Transfer Pak recovery pending. Keep both saves and reconnect the same GBC cartridge before playing.")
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
