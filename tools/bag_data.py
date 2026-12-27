#!/usr/bin/env python3
"""Port IslandWalker's current field items, attributes and nine-tile Bag icons.

Run python3 tools/bag_data.py ~/IslandWalker after building the original
graphics. No ROM is required. --check compares all outputs without writing.
"""
import argparse
import json
from pathlib import Path
import re
import struct
from interface.menu_text import menu_case
from info import descriptions


ROOT = Path(__file__).resolve().parents[1]
# Match the field's labels. Keep the separate GS Ball and quest item's indices.
ENTRIES = {
    "GS_BALL_KEY": "GS Ball",
    "SEA_MAP": "Sea Map",
    "SHELL_BOX": "Shell Box",
    "POKE_BALL": "Poke Ball",
    "GS_BALL": "GS Ball",
    "ORAN_BERRY": "Oran Berry",
    "PECHA_BERRY": "Pecha Berry",
    "DRASH_BERRY": "Drash Berry",
    "MICLE_BERRY": "Micle Berry",
    "SITRUS_BERRY": "Sitrus Berry",
    "POTION": "Potion",
    "FRESH_WATER": "Fresh Water",
    "REVIVE": "Revive",
    "ETHER": "Ether",
    "TINYMUSHROOM": "Tiny Mushroom",
    "BIG_PEARL": "Big Pearl",
    "STAR_PIECE": "Star Piece",
    "BEACH_GLASS": "Beach Glass",
    "TM_FALSE_SWIPE": "TM 54",
}

# Item constants use const_align at each pocket boundary. Comments in the
# source refer to older numbering and are deliberately not parsed.
def constants(source):
    index = 0
    result = {}
    for line in source.splitlines():
        words = line.partition(";")[0].split()
        if len(words) < 2:
            continue
        op, name = words[:2]
        if op == "const_align":
            step = 1 << int(name)
            index = (index + step - 1) & -step
        elif op in ("const", "add_tm", "add_hm") and "\\" not in name:
            name = {"const": "", "add_tm": "TM_", "add_hm": "HM_"}[op] + name
            result[name] = index
            index += 1
    if result["NO_ITEM"] != 0 or result["TM_FALSE_SWIPE"] != 0x635:
        raise ValueError("unexpected item layout")
    return result


def section(data, label):
    # Each imported table has its own .IndirectEnd marker.
    return data.split("\n" + label + ":", 1)[1].split(".IndirectEnd:", 1)[0]


def attributes(data, label):
    return [[s.strip() for s in row.split(",")] for row in
            re.findall(r"^\s*item_attribute ([^;\n]+)", section(data, label), re.M)]


def tidy(text):
    return (text.replace("#MON", "Pokémon").replace("# BALL", "Poké Ball")
            .replace("#", "Poké").replace("ORANGE ISLANDS", "Orange Islands")
            .replace("POKÉMON", "Pokémon").replace("’", "'").replace("…", "..."))


def pretty(name):
    # Expanded English Bag names take precedence over textbox abbreviations.
    aliases = {"TINYMUSHROOM": "TINY MUSHROOM", "THUNDERSTONE": "THUNDER STONE",
               "ENERGYPOWDER": "ENERGY POWDER", "RAGECANDYBAR": "RAGE CANDY BAR",
               "PARLYZ HEAL": "PARALYZE HEAL", "REVIVAL HERB": "REVIVAL HERB"}
    keep = {"GS", "PP", "HP", "TM", "HM", "PC", "XL", "XS", "EV", "S.S."}
    return " ".join(w if w in keep else w.title().replace("'S", "'s") for w in tidy(aliases.get(name, name)).split())


def description(table, label, english):
    # Shared labels often immediately precede the concrete definition.
    start = re.search(r"^" + re.escape(label) + r":\s*(?:\w+:\s*)*", table, re.M)
    if not start:
        raise ValueError(label)
    block = table[start.end():]
    localized = re.match(r"localized_string\s+(\w+)", block)
    if localized:
        return english[localized[1]]
    lines = []
    for line in block.splitlines():
        match = re.match(r'^\s*(?:description|next|db)\s+"([^"]*)"', line)
        if not match:
            break
        lines.append(match[1])
        if lines[-1].endswith("@"):
            return " ".join(lines)[:-1]
    raise ValueError(f"Missing description for {label}: {block[:120]}")


def catalogue(src, ids):
    def read(path):
        return (src / (path + ".asm")).read_text(encoding="utf-8")
    interface = read("data/text/languages/interface") + "\n" + read("data/text/pokescan")
    names = read("data/items/names")
    english = dict(re.findall(r'^(\w+)_english:\s+db\s+"([^"\n]*)@"', interface, re.M))
    english.update(re.findall(r'^(\w+)::\s+(?:dba \.Name\s+)+\.Name:\s+db\s+"([^"\n]*)@"', interface, re.M))
    for label, block in re.findall(r'^(\w+)_english:\s+((?:\s*(?:db|next)\s+"[^"\n]*"\s*)+)', interface, re.M):
        english[label] = " ".join(re.findall(r'"([^"\n]*)"', block)).rstrip("@")
    english.update(re.findall(r'^(\w+):\s+db\s+"([^"\n]*)@"', names, re.M))
    menu = read("data/items/bag_names")
    defaults, _, choices = menu.partition('if !STRCMP("{RESOURCE_LANGUAGE}", "English")')
    overrides = dict(re.findall(r'^\s*item_menu_name\s+(\w+),\s*"([^"]+)"',
                                defaults + choices.split("elif ", 1)[0], re.M))
    descs = read("data/items/descriptions")
    name_keys = re.findall(r"^\s*localized_item_name\s+(\w+)", names, re.M)
    desc_keys = re.findall(r"^\s*dw\s+(\w+)", descs, re.M)
    # Use the same help as Fight and Summary, including the source's
    # continuation hyphens and the N64 corrections for older effects.
    move_notes = list(descriptions(src, False))
    move_titles = {"PSYCHIC_M": "Psychic", "WILL_O_WISP": "Will-O-Wisp",
                   "U_TURN": "U-Turn", "X_SCISSOR": "X-Scissor", "SOLARBEAM": "Solar Beam"}
    moves = re.findall(r"^\s*const\s+(\w+)", read("constants/move_constants"), re.M)[1:]
    move_types = re.findall(r"^\s*move\s+\w+,\s*\w+,\s*(\w+),", read("data/moves/moves"), re.M)
    assert len(name_keys) == len(desc_keys) == sum(0 < v < 0x600 for v in ids.values())
    assert len(move_types) == len(move_notes)
    for idx, (key, code) in enumerate(list(ids.items())[1:]):
        if code < 0x600:
            title = pretty(overrides.get(key) or english[name_keys[idx]])
            text = description(descs, desc_keys[idx], english)
            kind = ""
        else:
            move = key[3:]
            n = moves.index(move)
            text = move_notes[n]
            kind = move_types[n]
            pos = (code - 0x600) % 92 + 1
            display = move_titles.get(move, pretty(move.replace("_", " ")))
            title = f"{key[:2]}{pos:02d} {display}"
        if key == "POKE_BALL":
            text = re.sub(r"\bBALL\b", "Poké Ball", text)
        else:
            text = re.sub(r"\bBALL\b", "Ball", text)
        yield key, title, menu_case(tidy(text)), kind

def pocket_icons(src):
    # DrawPocketGFX substitutes one 8x8 tile in the pocket strip. The last
    # tile comes from the separately loaded HeldPocketGFX at VRAM tile $64.
    pack = (src / "engine/items/pack.asm").read_text(encoding="utf-8")
    draw = pack.split("\nDrawPocketGFX:", 1)[1].split("\nDrawPocketName:", 1)[0]
    entries = re.search(r"^\.icons\s+db\s+([^;\n]+)", draw, re.M)[1]
    numbers = [int(token.strip().replace("$", "0x"), 0) for token in entries.split(",")]
    menu = (src / "gfx/pack/pack_menu.2bpp").read_bytes()
    held = (src / "gfx/pack/held_item.2bpp").read_bytes()
    if len(numbers) != 8:
        raise ValueError("Unexpected pocket icon count")
    for tile in numbers:
        pixels = held if tile == 0x64 else menu[tile*16:tile*16+16]
        if len(pixels) != 16 or pixels[::2] != pixels[1::2]:
            raise ValueError(f"Expected monochrome icon tile {tile:#x}")
        # Keep the foreground silhouette and let the N64 UI supply its tint.
        background = 0 if tile == 0x64 else 0xff
        yield [row ^ background for row in pixels[::2]]


def pack_icon(raw, colors):
    # GBC row-major tiles. The outer color-zero region becomes transparent.
    # Enclosed white regions (e.g. the lower shell of a Ball) stay opaque.
    if len(raw) != 144:
        raise ValueError("Expected nine 8x8 tiles")
    pixels = bytearray(24 * 24)
    edge = []
    for y in range(24):
        for x in range(24):
            pos = 16 * (y // 8 * 3 + x // 8) + 2 * (y % 8)
            lo, hi = raw[pos:pos + 2]
            bit = 7 - x % 8
            c = (lo >> bit & 1) | ((hi >> bit & 1) << 1)
            pixels[y * 24 + x] = c or 4
            if x in (0, 23) or y in (0, 23):
                edge.append((x, y))
    while edge:
        x, y = edge.pop()
        if 0 <= x < 24 and 0 <= y < 24 and pixels[y * 24 + x] == 4:
            pixels[y * 24 + x] = 0
            edge.extend(((x+1, y), (x-1, y), (x, y+1), (x, y-1)))
    rgb = [(r << 11) | (g << 6) | (b << 1) | 1 for r, g, b in colors]
    palette = struct.pack(">8H", 0, *rgb, 1, 0xffff, 0, 0, 0)
    return palette + bytes(a << 4 | b for a, b in zip(pixels[::2], pixels[1::2]))



def held_ids(src):
    data = (src / "constants/item_data_constants.asm").read_text().split("; held item effects")[1]
    result = {}
    count = 0
    for line in data.splitlines():
        tokens = line.partition(";")[0].split()
        if not tokens:
            continue
        if tokens[0] == "const":
            result[tokens[1]] = count
            count += 1
        elif tokens[0] == "const_next":
            count = int(tokens[1])
        elif tokens[0] == "const_skip":
            count += int(tokens[1]) if len(tokens) > 1 else 1
    assert max(result.values()) <= 255
    return result


def identifiers(ids, held):
    rows = ["// Generated by tools/bag_data.py from the original permanent indices.",
            "enum {", "    BAG_NONE = 0,"]
    for name, index in ids.items():
        rows.append(f"    BAG_{name} = 0x{index:04x},")
    rows.extend(["    BAG_TOWN_MAP = BAG_SEA_MAP,", "};", "enum {"])
    for name, index in held.items():
        rows.append(f"    BAG_{name} = {index},")
    rows.append("};")
    return ("\n".join(rows) + "\n").encode()


def palette(text):
    return [tuple(map(int, p)) for p in
            re.findall(r"^\s*RGB\s+(\d+),\s*(\d+),\s*(\d+)", text, re.M)]


def charm_icon(src):
    # Reassemble the four sprite layers over the 3x3 background tiles.
    text = (src / "gfx/items/mega_charm.asm").read_text()
    def data(label):
        part = text.split("." + label + ":")[1].split(".")[0]
        return bytes(int(n, 16) for n in re.findall(r"\$([0-9a-fA-F]{2})", part))
    layers = data("OverlayTiles")
    base = pack_icon(data("BaseTiles"), palette(text)[1:3])
    canvas = [c for b in base[16:] for c in (b >> 4, b & 15)]
    sprites = data("OverlayOAM")
    for i in range(len(sprites)-4, -1, -4):
        y, x, tile, pal = sprites[i:i+4]
        j = (tile - 0x70) * 16
        for dy in range(8):
            a, b = layers[j+dy*2:j+dy*2+2]
            for bit in range(8):
                if ((a | b) >> bit) & 1:
                    # The pocket icon uses eight palette entries.
                    index = (y - 0x58 + dy + 4)*24 + x - 0x18 + 7 - bit + 4
                    canvas[index] = 5 + pal if pal < 3 else (4 if b & (1 << bit) else 2)
    colors = [palette(text)[5+4*i] for i in range(3)]
    rgb = [(r << 11) | (g << 6) | (b << 1) | 1 for r, g, b in colors]
    return base[:10] + struct.pack(">3H", *rgb) + bytes(
        a << 4 | b for a, b in zip(canvas[::2], canvas[1::2]))


def pictures(src, ids):
    gfx = (src / "gfx/items.asm").read_text()
    paths = dict(re.findall(r'^\s*(\w+):\s*INCBIN "([^"]+\.2bpp)\.lzp"', gfx, re.M))
    for aliases, path in re.findall(r'((?:\w+:\s+)+)INCBIN "([^"]+\.2bpp)\.lzp"', gfx):
        for label in re.findall(r"(\w+):", aliases):
            paths[label] = path
    tables = ("ItemIconPointers1", "KeyItemIconPointers", "BallsIconPointers",
              "BerriesIconPointers", "MedicineIconsPointers", "ValuablesIconsPointers")
    palettes = ("ItemIconPalettes1", "KeyItemIconPalettes", "BallsIconPalettes",
                "BerryIconPalettes", "MedicineIconPalettes", "ValuablesIconPalettes")
    labels = [re.findall(r"^\s*dw\s+(\w+)", section(gfx, group), re.M) for group in tables]
    colors = [palette(section(gfx, group)) for group in palettes]
    held = re.findall(r"^\s*dw\s+(\w+)", gfx.split("\nHeldItemIconPointers:")[1], re.M)
    stones = palette((src / "gfx/items/mega_stone.pal").read_text())
    disc = section(gfx, "TMHMTypePalettes")
    def icon(name, move_type):
        code = ids[name]
        page, slot = divmod(code, 256)
        if not page:
            slot -= 1  # slot zero in the first table is item 1
        if name == "MEGA_CHARM":
            return charm_icon(src)
        if ids["CHARIZARDITE_X"] <= code <= ids["ZENITH_ORB"]:
            i = (code - ids["CHARIZARDITE_X"]) * 4
            tile = "zenith_orb" if name == "ZENITH_ORB" else "mega_stone"
            return pack_icon((src / ("gfx/items/" + tile + ".2bpp")).read_bytes(), stones[i+1:i+3])
        if page == 6:
            label = "TmHmIcon"
            colorset = palette(disc.split("; " + move_type.replace("_TYPE", ""))[1])[:2]
        else:
            label = labels[page][slot]
            if ids["ABILITY_SHIELD"] <= code <= ids["SHELL_BELL"]:
                label = held[code-ids["ABILITY_SHIELD"]]
            colorset = colors[page][slot*2:slot*2+2]
        return pack_icon((src / paths[label]).read_bytes(), colorset)
    return icon

def generate(src):
    ids = constants((src / "constants/item_constants.asm").read_text())
    attrs = (src / "data/items/attributes.asm").read_text()
    types = (src / "constants/type_constants.asm").read_text()
    tables = ("ItemAttributes1", "ItemKeyAttributes", "ItemBallAttributes",
              "ItemBerryAttributes", "ItemMedicineAttributes", "ItemValuableAttributes",
              "ItemTMAttributes", "ItemHMAttributes")
    slots = [entry for group in tables for entry in attributes(attrs, group)]
    assert len(slots) == len(ids)-1
    item_effects = (src / "engine/items/item_effects.asm").read_text()
    fx = [key for name in ("1", "KeyItems", "Balls", "Berries", "MedicineItems", "ValuableItems")
          for key in re.findall(r"^\s*dw\s+(\w+)", section(item_effects, "ItemEffects"+name), re.M)]
    fx += ["Teach"] * (len(slots) - len(fx))
    def effect_id(label):
        return "BAG_FX_" + re.sub(r"([a-z])([A-Z])", r"\1_\2", label.removesuffix("Effect")).upper()
    commands = sorted({effect_id(label) for label in fx})
    enums = identifiers(ids, held_ids(src))
    enums += ("enum {\n    " + ",\n    ".join(commands) + "\n};\n").encode()
    pockets = dict(ITEM="ITEMS", KEY_ITEM="KEY", BALL="BALLS", BERRIES="BERRIES",
                   VALUABLE="VALUABLES", MEDICINE="MEDICINE", TM_HM="TMS", HELD_ITEM="HELD")
    actions = {"ITEMMENU_NOUSE": 0, "ITEMMENU_CURRENT": 4, "ITEMMENU_PARTY": 5, "ITEMMENU_CLOSE": 6}
    type_keys = re.findall(r"^\s*const\s+(\w+)", types, re.M)
    type_ids = {name: i if i < 10 else i + 9 for i, name in enumerate(type_keys)}
    # Native held parameters are often different from the field effect.
    # The battle party menu uses the same healing tables as the field.
    manual = {}
    heal = (src / "data/items/heal_hp.asm").read_text()
    for name, amount in re.findall(r"^\s*dw\s+(\w+),\s*(\w+)", heal, re.M):
        manual[name] = 999 if amount == "MAX_STAT_VALUE" else int(amount)
    heal = (src / "data/items/heal_status.asm").read_text()
    masks = {"1 << PSN": 8 | 128, "1 << BRN": 16, "1 << FRZ": 32,
             "1 << PAR": 64, "SLP_MASK": 7, "%11111111": 255}
    for name, mask in re.findall(r"^\s*dwbb\s+(\w+),\s*\w+,\s*([^;\n]+)", heal, re.M):
        if name != "NO_ITEM":
            manual[name] = masks[mask.strip()]
    for item, stat in re.findall(r"^\s*dwb\s+(\w+),\s*MON_(\w+)_EV\s+-\s+MON_EVS", item_effects, re.M):
        manual[item] = ("HP", "ATK", "DEF", "SPD", "SAT", "SDF").index(stat)
    natures = re.findall(r"^\s*const\s+(\w+)", (src / "constants/nature_constants.asm").read_text(), re.M)
    for item, nature in re.findall(r"^\s*dwb\s+(\w+_MINT),\s+(\w+)", item_effects, re.M):
        manual[item] = natures.index(nature)
    candy = re.search(r"\nExpCandyExperience:\s+dw\s+([0-9, ]+)", item_effects)[1]
    for size, gain in zip(("XS", "S", "M", "L", "XL"), candy.split(","), strict=True):
        manual["EXP_CANDY_" + size] = int(gain)
    for points, key in re.findall(r"db HAPPINESS_BERRY_PLUS(\d+) ; (\w+)", item_effects):
        manual[key] = int(points)
    assert manual["FRESH_WATER"] == 30 and manual["BASHFUL_MINT"] == 18
    assert manual["EXP_CANDY_XL"] == 30000 and manual["CARBOS"] == 3
    icon = pictures(src, ids)
    c = ["// Generated by tools/bag_data.py. Order matches filesystem/bag.icons.",
         "static const BagItem items[] = {"]
    icons = bytearray()
    notes = bytearray()
    display = []
    held = bytearray(32)
    def quoted(s):
        return json.dumps(s, ensure_ascii=False)
    for i, (name, title, text, kind) in enumerate(catalogue(src, ids)):
        price, effect, param, flags, pocket, field, battle = slots[i]
        if pocket == "HELD_ITEM":
            held[ids[name] // 8] |= 1 << (ids[name] % 8)
        if param.endswith(" percent"):
            param = int(param.split()[0]) * 255 // 100
        elif param in type_ids:
            param = type_ids[param]
        else:
            param = int(param) & 255
        label = ENTRIES.get(name, title)
        assert title and text and "@" not in text and "#" not in text, (name, text)
        can_hold = "false" if "CANT_TOSS" in flags else "true"
        c.append("    {%s, ITEM_NOTE(%s) BAG_%s, %d, BAG_%s, %d, %s, BAG_%s, %d, %d, %s, %d}," %
                 (quoted(label), quoted(text), name, int(price), pockets[pocket], param, can_hold,
                  effect, actions[field], actions[battle], effect_id(fx[i]), manual.get(name, 0)))
        row = text.encode("utf8")
        assert len(row) < 112, (title, text)
        notes.extend(row.ljust(112, b"\0"))
        display.append(quoted(title))
        icons.extend(icon(name, kind))
    c.extend(["};", "static const char *const display_names[] = {"])
    c.extend("    " + name + "," for name in display)
    c.extend(["};", "static const uint8_t pocket_icons[BAG_POCKETS][8] = {"])
    for rows in pocket_icons(src):
        c.append("    {" + ", ".join(f"0x{row:02x}" for row in rows) + "},")
    c.extend(["};", "static const uint8_t held_items[32] = {"])
    for i in range(0, 32, 8):
        c.append("    " + ", ".join(f"0x{byte:02x}" for byte in held[i:i+8]) + ",")
    c.append("};")
    from menu_pages import encode
    assert len(icons) == len(slots) * 304
    return {"src/bag_data_ids.inc": enums,
            "src/bag_data.inc": ("\n".join(c) + "\n").encode(),
            "filesystem/bag.notes": notes,
            "filesystem/bag.icons": encode(icons, 304)}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    for filename, content in generate(args.source.expanduser()).items():
        path = ROOT / filename
        if args.check:
            if path.read_bytes() != content:
                raise SystemExit(f"Stale file: {filename}")
        else:
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_bytes(content)
        print(f"{filename}: {len(content)} bytes")


if __name__ == "__main__":
    main()
