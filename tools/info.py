"""Pack IslandWalker's English move, ability and Pokédex records for DFS.

python tools/info.py build/iw_src
python tools/info.py build/iw_src --check

IWI1 stores one 16-byte header, four direct index entries per 16-byte line,
then unique records padded to DMA boundaries. Nothing depends on the GBC's
bank layout or local item/monster handles. The source files are read-only.
"""
import argparse
from pathlib import Path
import re
import struct
from interface.menu_text import menu_case


def read(path):
    return path.read_text(encoding="utf-8-sig")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def constants(root, name, marker):
    path = root / "constants" / (name + "_constants.asm")
    prefix, sep, _ = read(path).partition("DEF " + marker)
    require(sep, f"{path}: cannot find {marker}")
    return re.findall(r"^[ \t]*const\s+(\w+)", prefix, re.M)


def english(parts):
    # A hyphen at the end of a Game Boy line is normally discretionary.
    # Preserve the actual compound words split across lines in these files.
    compounds = {"good-natured", "self-destruct", "maze-like", "high-pitched",
                 "egg-shaped", "head-blade", "upside-down", "first-strike"}
    text = ""
    for part in parts:
        part = (part[:-1] if part.endswith("@") else part).strip()
        if not part:
            continue
        if text.endswith("-"):
            left, right = text.split()[-1].lower(), part.split()[0].lower().rstrip(".,")
            if right != "type" and left + right not in compounds:
                text = text[:-1]
        elif text:
            text += " "
        text += part
    text = re.sub(r"(?:#|POKé)MON", "Pokémon", text, flags=re.I)
    text = text.replace("#DEX", "Pokédex").replace("#BALLS", "Poké Balls")
    text = " ".join(text.split())
    require(text and not any(x in text for x in "#@\0"), f"invalid text {text!r}")
    return menu_case(text)


def sections(source):
    """Parse one- and two-line descriptions and multi-label aliases."""
    pending, lines, out = [], [], {}
    for row in source.splitlines():
        label = re.match(r"^\s*(\.?\w+)::?", row)
        if label:
            require(not lines, f"unterminated description before {row!r}")
            if label[1] != ".IndirectEnd":
                pending.append(label[1])
            continue
        string = re.match(r'^\s*(description|next1?|db)\s+"([^"]*)"', row)
        if not string:
            if row.strip() and not row.lstrip().startswith(";"):
                pending.clear()
            continue
        require(pending, f"description without label {row!r}")
        lines.append(string[2])
        if string[2].endswith("@"):
            for key in pending:
                require(key not in out, f"duplicate label {key}")
                out[key] = tuple(lines)
            pending, lines = [], []
    require(not lines, "unterminated description")
    return out


# Some legacy help text describes a different effect from the one
# implemented in battle_hits.inc or battle_moves.inc. Only update a
# matching old string. A future change in IslandWalker takes precedence.
MOVE_HELP = {
    "SURF": ("Power is based on user's level.", "A wave hits all others, even allies."),
    "ROCK_TOMB": ("An attack that may lower Defense.", "Hits and lowers the target's Speed."),
    "CRUNCH": ("An attack that may lower SPCL.DEF.", "Bites and may lower Defense."),
    "UPROAR": ("Prevents sleep for 2-5 turns.", "Prevents sleep for 3 turns."),
    "ROCK_POLISH": ("Hones the body doubles Speed.", "Sharply raises the user's Speed."),
    "BULLDOZE": ("Slams the ground lowers all Speed.", "Hits all others and lowers Speed."),
    "WATERFALL": ("An aquatic charge attack.", "A charge that may cause flinching."),
    "TAIL_GLOW": ("Sharply raises the user's SPCL.ATK.", "Raises Sp. Atk by three stages."),
    "MAKE_IT_RAIN": ("Coins; harshly cuts own SPCL.ATK.", "Scatters coins. Lowers user's Sp. Atk."),
    "BRINE": ("Power doubles on foes at 1/2 HP.", "Hits twice as hard at half HP or less."),
}


def move_help(name, text):
    if name in {"BIND", "WRAP", "FIRE_SPIN", "CLAMP", "WHIRLPOOL", "SAND_TOMB"}:
        # Grip Claw may extend the normal duration to seven turns.
        return text.replace("2-5 turns", "4-5 turns")
    old, new = MOVE_HELP.get(name, (None, None))
    return new if text == old else text


def descriptions(root, abilities):
    folder, suffix = ("abilities", "Desc") if abilities else ("moves", "Description")
    source = read(root / "data" / folder / "descriptions.asm")
    rows = sections(source)
    pointers = re.findall(r"^[ \t]*dw\s+(\w+)", source, re.M)
    if abilities:
        ids = constants(root, "ability", "NUM_ABILITIES")
        # In the supplied ASM the Innards Out pointer runs into the preceding
        # comment. Its actual text exists. Restore that one slot so Parental
        # Bond through Telepathy keep their original IDs, including ID 208.
        if "InnardsOutDesc" not in pointers:
            at = ids.index("INNARDS_OUT")
            require(pointers[at] == "ParentalBondDesc" and "InnardsOutDesc" in rows,
                    "unexpected missing ability")
            pointers.insert(at, "InnardsOutDesc")
    else:
        ids = constants(root, "move", "NUM_ATTACKS")[1:]  # omit NO_MOVE
    require(len(ids) == len(pointers), f"wrong {folder} count {len(pointers)} != {len(ids)}")
    for name, key in zip(ids, pointers):
        expected = name.replace("_", "").lower()
        require(key.endswith(suffix), f"unexpected description label {key}")
        actual = key[:-len(suffix)].lower()
        # These two IDs point to each other's label at the exact same text.
        shared = {expected, actual} == {"insomnia", "vitalspirit"} and (
            rows["InsomniaDesc"] == rows["VitalSpiritDesc"])
        require(expected == actual or shared, f"{name} points to {key}")
        text = english(rows[key])
        yield text if abilities else move_help(name, text)


def body_data(folder, metric):
    source = read(folder / ("body_data_metric.asm" if metric else "body_data.asm"))
    return [(int(h), int(w)) for h, w in
            re.findall(r"^\s*dw\s+(\d+)\s*,\s*(\d+)", source, re.M)]


def dex_entries(root):
    folder = root / "data" / "pokemon"
    ids = constants(root, "pokemon", "FIRST_MEGA_POKEMON")
    first_mega = ids.index("CHARIZARD_MEGA_X")
    metric, us = body_data(folder, True), body_data(folder, False)
    pointers = re.findall(r"^\s*dba\s+(\w+)", read(folder / "dex_entry_pointers.asm"), re.M)
    includes = dict(re.findall(r'^\s*(\w+)::\s*INCLUDE\s+"([^"]+)"',
                               read(folder / "dex_entries.asm"), re.M))
    require(len(pointers) == len(metric) == len(us) == len(ids), "dex table count mismatch")
    require(set(pointers) == set(includes), "dex include/pointer mismatch")
    standard = {}
    for label, path in includes.items():
        lines = re.findall(r'^\s*(db|description|next|page)\s+"([^"]*)"', read(root / path), re.M)
        require(lines[0][0] == "db" and lines[0][1].endswith("@")
                and lines[1][0] == "description" and lines[-1][1].endswith("@")
                and sum(kind == "page" for kind, _ in lines) == 1, f"malformed dex entry {path}")
        category = lines[0][1][:-1]
        standard[label] = (category if category == "PSI" else category.title(),
                           english(line for _, line in lines[1:]))

    # Mega species inherit the base category pointer but have their own
    # paired description pointers. This table also covers Marshadow Zenith.
    source = read(folder / "mega_dex_entries.asm")
    pages = sections(source)
    mega = re.findall(r"^\s*dw\s+(\.\w+),\s*(\.\w+)", source, re.M)
    require(len(mega) == len(ids)-first_mega, "mega description count mismatch")
    for i, pointer in enumerate(pointers):
        category, text = standard[pointer]
        if i >= first_mega:
            a, b = mega[i-first_mega]
            text = english((*pages[a], *pages[b]))
        yield (*metric[i], *us[i], category, text)


def align(n):
    return (n+15) & ~15


def zstring(value, size):
    data = value.encode("utf-8") + b"\0"
    require(len(data) <= size, f"{value!r} exceeds {size} bytes")
    return data


def generate(root):
    moves = list(descriptions(root, False))
    abilities = list(descriptions(root, True))
    dex = list(dex_entries(root))
    records = [(0, zstring(s, 64)) for s in moves + abilities]
    for h, w, h_us, w_us, category, text in dex:
        name = zstring(category, 24)
        data = struct.pack(">4H", h, w, h_us, w_us) + name + zstring(text, 144)
        records.append((len(name), data))

    bank = bytearray(align(16+4*len(records)))
    first = len(bank)//16
    offsets = {}
    for slot, (category_size, data) in enumerate(records):
        if data not in offsets:
            offsets[data] = len(bank)//16
            bank.extend(data.ljust(align(len(data)), b"\0"))
        struct.pack_into(">HBB", bank, 16+4*slot, offsets[data], len(data), category_size)
    struct.pack_into(">4s4HI", bank, 0, b"IWI1", len(moves), len(abilities), len(dex),
                     first, len(bank))
    for slot, (n, data) in enumerate(records):
        block, length, size = struct.unpack_from(">HBB", bank, 16+4*slot)
        require(first <= block and size == n and length == len(data)
                and bank[16*block:16*block+length] == data, f"bad offset for row {slot}")
    widths = [max(len(t.encode("utf-8")) for t in seq)
              for seq in (moves, abilities, (d[4] for d in dex), (d[5] for d in dex))]
    print(f"{len(moves)} moves, {len(abilities)-1} abilities + none, {len(dex)} species/forms, "
          f"{len(offsets)} distinct rows, {len(bank)} bytes. Max UTF-8 lengths {widths}.")
    return bank


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", nargs="?", type=Path, default=Path("build/iw_src"))
    parser.add_argument("--output", type=Path, default=Path("filesystem/info.bin"))
    parser.add_argument("--check", action="store_true", help="verify without writing")
    args = parser.parse_args()
    bank = generate(args.source)
    if args.check:
        require(args.output.read_bytes() == bank, f"stale asset {args.output}")
    else:
        args.output.parent.mkdir(exist_ok=True, parents=True)
        args.output.write_bytes(bank)


if __name__ == "__main__":
    main()
