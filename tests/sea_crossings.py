"""Cross the two open channels and Mandarin's south road twice each.

Use 'make -j6 -f tests/frames.mk Frames.z64 build/expedition' first.
Run on the 8 MiB configuration. Each pass uses a
fresh core and a disposable FlashRAM image on the regular gameplay loop.
"""
import csv
import os
from pathlib import Path
import subprocess
import sys


# First turn away near the edge. Cross, reverse, then cross again after a
# longer approach. Route 51 tests a north/south row, Tangelo an east/west one.
INPUT = ("156 12,0 62 50 12,1,4 22,1,5 50,1,4 48 70,1,5 70 "
         "134,1,4 90 157,1,5 58").split()
CASES = {
    "Tangelo": "ride 2 51.5 29.5 -1.570796 1.570796 .16 7.55 419",
    "Route51": "ride 2 82.5 3.5 3.141593 0 .16 7.55 419",
    "Mandarin": "field 14 133.5 11.5 3.141593 0 .16 7.55",
}


def verify(where, trace):
    with trace.open() as f:
        frames = [(float(r["x"]), float(r["z"]), float(r["work_ms"]))
                  for r in csv.DictReader(f) if int(r["vi"]) >= 230]
    assert frames, (trace, "no movement trace")
    west = where == "Tangelo"
    start = tuple(map(float, CASES[where].split()[2:4]))
    assert frames[0][:2] == start, (trace, frames[0])
    times = []
    for (x, z, _), (u, v, cost) in zip(frames, frames[1:]):
        if abs(u-x) < 1 and abs(v-z) < 1:
            continue
        # The map origins translate by 64 and 120/116 units respectively.
        # Crossing the edge also moves Orange half a stride onto the new bank.
        sign = 1 if len(times) % 2 == 0 else -1
        if where == "Mandarin":
            assert (u-x)*sign == -32 and 163 <= (v-z)*sign <= 164, (trace, x,z,u,v)
        elif west:
            assert (v-z)*sign == 120 and 62 <= (u-x)*sign <= 64, (trace, x,z,u,v)
        else:
            assert (u-x)*sign == 64 and 114 <= (v-z)*sign <= 116, (trace, x,z,u,v)
        # Budget five 60 Hz fields including the page window handoff. The
        # timing ROM also asserts continuous audio during the whole replay.
        assert cost < 1000 * 5 / 60, (trace, "slow crossing", x, z, cost)
        times.append(cost)
    assert len(times) == 4, (trace, "expected two round trips", times)
    assert frames[-1][0 if west else 1] > start[0 if west else 1], (trace, frames[-1])
    print(trace.stem, "crossings (ms)", *times, "peak", max(f[2] for f in frames), flush=True)


def replay(where, ram, root):
    stem = root / f"{where}-{ram}"
    flash = stem.with_suffix(".flash")
    trace = stem.with_suffix(".csv")
    env = dict(os.environ, IW_DRAM=str(ram), IW_TIME="46800", IW_ROM="Frames.z64",
               IW_FLASH=str(flash), IW_CSV=str(trace))
    image = subprocess.check_output(["build/expedition", *CASES[where].split()], env=env)
    assert len(image) == 128 * 1024
    flash.write_bytes(image)
    env.pop("IW_TIME")
    with stem.with_suffix(".log").open("w") as log:
        subprocess.run([sys.executable, "-B", "tests/pace.py", *INPUT],
                       env=env, stdout=log, check=True)
    verify(where, trace)


if __name__ == "__main__":
    folder = Path(os.getenv("IW_REPLAY_DIR", "build/sea-crossings"))
    folder.mkdir(parents=True, exist_ok=True)
    for name in CASES:
        replay(name, 8, folder)
