"""Replay player-used medicines and battle Bag effects against IslandWalker GBC.

Run python3 tests/medicine_probe.py --original ~/IslandWalker --emulator ~/vibeemu
with matching pokeiw.gbc and pokeiw.sym plus a release build of VibeEmu's core.
Host tools use a private directory under build/qa-temp. Replays the
item dispatcher with party and move choices supplied directly, skipping UI.
PP Max has separate predictions per game. Party PP is compared directly. The port's
live PP is checked independently of the GBC active-battler mirror defect.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/"tools"))
from qa_temp import scratch, scratch_env


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--original", type=Path, required=True)
    parser.add_argument("--emulator", type=Path, default=Path.home() / "vibeemu")
    args = parser.parse_args()
    for ext in ("gbc", "sym"):
        path = args.original / ("pokeiw." + ext)
        if not path.is_file():
            parser.error(f"Missing {path}")
    deps = (args.emulator / "target/release/deps").resolve()
    libs = list(deps.glob("libvibe_emu_core-*.rlib"))
    if not libs:
        parser.error(f"Build VibeEmu's core with --release first. No core library in {deps}")
    core = max(libs, key=lambda path: path.stat().st_mtime_ns)
    rustc = shutil.which("rustc") or str(Path.home() / ".cargo/bin/rustc")
    with scratch("medicine-") as work:
        env = scratch_env(work)
        host = Path(work) / "medicine"
        original = Path(work) / "iw_medicine"
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
                        "-O2", "-Isrc", "tests/medicine_probe.c", "src/battle_data.c",
                        "src/party.c", "src/bag.c", "src/care.c", "-lm", "-o", host],
                       cwd=ROOT, env=env, check=True)
        subprocess.run([rustc, "--edition=2021", "-O", "tests/iw_medicine.rs", "-L",
                        f"dependency={deps}", "--extern", f"vibe_emu_core={core}", "-o", original],
                       cwd=ROOT, env=env, check=True)
        cases = subprocess.check_output([host], env=env)
        result = subprocess.run([original, args.original], input=cases, env=env)
        if result.returncode:
            raise SystemExit(result.returncode)


if __name__ == "__main__":
    main()
