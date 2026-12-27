"""Compare the bytes loaded in N64 memory with all live party and sprite records."""
from pathlib import Path
from struct import pack, unpack_from
import os
import sys

import n64
from music_sweep import read
from record import save_picture
sys.path.insert(0, "tools")
from formats.rig_batches import batches
from formats.monster_compact import read_alias
from interface.icon_verify import entry,verify as verify_icons
from interface.sprite_bank import COUNT, STRIDE, read as read_pair, verify
from lapras_partner import vertex as partner_head


def coin_tint(v):
    # Gholdengo's reflected gold stores the belt shadow in S. The ROM
    # applies that tint after packing the joint runs in its model slot.
    depth = unpack_from(">h", v, 12)[0]
    if not 0 < depth <= 160:
        return v
    rgb = bytes((255-depth//2, 255-depth, 255-depth-depth//3))
    return v[:9] + rgb + v[12:]


def geometry(banks, species, field=False):
    for name in ("forms", "mega", "monsters", "pbr"):
        if (name == "mega" and species < 502) or (name == "monsters" and species == 254 and not field):
            continue
        blob = banks[name]
        limit, lookup = unpack_from(">HI", blob, 6)
        if species >= limit:
            continue
        index, _ = read_alias(blob, lookup+2*species)
        if not index:
            continue
        start, size = unpack_from(">II", blob, 16*index + 4)
        out = bytearray()
        for material, vertices, strip, _, _ in batches(blob, start, size):
            if species == 419:
                vertices = [partner_head(v, material) for v in vertices]
            elif species == 391 and material == 0:
                vertices = [coin_tint(v) for v in vertices]
            out += pack(">HH", material, len(strip))
            for code in strip:
                out.append(code >> 15)
                out += vertices[code & 32767]
        return out
    return b""


def main():
    folder = Path("filesystem")
    blob = (folder / "monster.icons").read_bytes()
    pairs, raw = verify(blob, folder)
    assert pairs == raw == 0
    menu = (folder / "party.ci4").read_bytes()
    from field_packets import stamps
    menu = stamps(menu, expand=True)
    verify_icons(menu)
    banks = {k: (folder / (k + ".bin")).read_bytes() for k in ("monsters", "pbr", "mega", "forms")}
    fingerprint = 2166136261
    for i in range(1, COUNT + 1):
        original = blob[STRIDE * i:STRIDE * i + 146]
        start, size = entry(menu, i)
        for byte in original + menu[start:start + size] + geometry(banks, i):
            fingerprint = ((fingerprint ^ byte) * 16777619) & 0xffffffff
    for i in [*range(560, 576), 254]:
        mesh = geometry(banks, i, field=(i == 254))
        assert mesh
        for byte in mesh:
            fingerprint = ((fingerprint ^ byte) * 16777619) & 0xffffffff
    done = 0
    n64.start(os.getenv("IW_ROM", "Models.z64"))
    try:
        for _ in range(6000):
            frame = n64.advance(set())
            if not frame:
                continue
            marker, index, rigs, sprites, low, mid, high = read(frame)
            if marker != 0x567:
                continue
            done = index
            if done == COUNT + 1:
                assert (rigs, sprites) == (COUNT, 0)
                actual = low | mid << 12 | high << 24
                assert actual == fingerprint, (hex(actual), hex(fingerprint))
                print(f"{COUNT} native and compact icon pairs, {rigs} rig IDs, {pairs} sprite pairs ({raw} raw), "
                      f"both colorways, female variants and field Wingull. Match {actual:08x}.")
                return
        save_picture(Path("build/model-loader-failure.png"), frame)
        raise AssertionError(f"Model sweep stopped after record {done}")
    finally:
        n64.finish()


if __name__ == "__main__":
    main()
