"""Capture every fixed exterior view and compare unscaled frames.

Run with a fixed IW_TIME and IW_DRAM in two clean processes. A reference
directory from a previous build can be passed as IW_COMPARE. We wait
through the full triple buffer so distant-sector loads finish on cuts.
"""
from pathlib import Path
from zlib import crc32
import os
import re
import n64
from record import save_picture


def main():
    scene = Path("tests/views.c").read_text().split("shots[]={", 1)[1].split("};", 1)[0]
    declarations = re.sub(r"//[^\n]*", "", scene)
    count = len(re.findall(r"\b(?:PORTRAIT|AIR|FIELD|OVER)\(|\{", declarations))
    assert count > 100
    out = Path(os.environ.get("IW_REPLAY_DIR", "build/field-views"))
    out.mkdir(parents=True, exist_ok=True)
    compare = os.environ.get("IW_COMPARE")
    prior = Path(compare) if compare else None
    changed = []
    seen = set()
    n64.start(os.getenv("IW_ROM", "Views.z64"))
    try:
        for _ in range(154):
            n64.advance(set())
        for shot in range(count):
            if shot:
                for _ in range(5):
                    n64.advance({7})
            for _ in range(10):
                frame = n64.advance(set())
            crc = crc32(frame[0])
            assert crc not in seen or shot > 5, ("stuck at portrait", shot)
            seen.add(crc)
            name = f"{shot:03d}.png"
            save_picture(out / name, frame)
            if prior and (prior / name).read_bytes() != (out / name).read_bytes():
                changed.append(shot)
            if shot % 25 == 0:
                print(shot + 1, "of", count, "changed", len(changed), flush=True)
    finally:
        n64.finish()
    assert len(seen) >= count * .96, ("views not advancing", len(seen), count)
    print(count, "exterior captures,", len(seen), "distinct")
    if prior:
        assert not changed, ("different frames", changed)
        print("All native pixels match", prior)


if __name__ == "__main__":
    main()
