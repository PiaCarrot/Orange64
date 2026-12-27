"""Compare deterministic battle calculations with IslandWalker's GBC routines.

The default test needs only the normal C build and Python. Pass --original
to rerun the original commands in VibeEmu, in independent emulator processes.
No ROM bytes or emulator libraries are needed by the N64 game.
"""
import argparse
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/"tools"))
from qa_temp import scratch, scratch_env

DAMAGE_CASES = 2048
CATCH_CASES = 256
CAPTURE = ("rate", "threshold", "critical")
DAMAGE = ("attack", "defense", "power", "level", "initial", "matchup", "adjusted", "rolled")


def original_runner(root, emulator, work):
    for ext in ("gbc", "sym"):
        if not (root / ("pokeiw." + ext)).is_file():
            raise SystemExit(f"Missing pokeiw.{ext} under {root}")
    deps = emulator / "target/release/deps"
    libs = sorted(deps.glob("libvibe_emu_core-*.rlib"), key=lambda p: p.stat().st_mtime_ns)
    if not libs:
        raise SystemExit(f"Build VibeEmu's core with --release first. No core library in {deps}")
    exe = work / "iw_damage"
    rustc = shutil.which("rustc") or str(Path.home() / ".cargo/bin/rustc")
    env = scratch_env(work)
    subprocess.run([rustc, "--edition=2021", "-O", HERE / "iw_damage.rs", "-L",
                    f"dependency={deps}", "--extern", f"vibe_emu_core={libs[-1]}", "-o", exe],
                   env=env, check=True)

    def replay(chunk):
        data = b"\n".join(row[0] for row in chunk) + b"\n"
        return subprocess.run([exe, root], input=data, stdout=subprocess.PIPE, env=env,
                              check=True).stdout.splitlines()
    return replay


def read_cases(exe, count, fields, select):
    groups = Counter()
    rows = []
    data = subprocess.check_output([exe, str(count)] + ([select] if select else []))
    for serial, line in enumerate(data.splitlines()):
        raw, info = line.split(b"|", 1)
        values = info.split(None, len(fields) + 1)
        group = values[-2].decode("ascii")
        groups[group] += 1
        numbers = tuple(map(int, raw.split()))
        if len(numbers) not in ((26,) if fields == CAPTURE else (37, 50)) or numbers[0] != serial or len(values) != len(fields) + 2:
            raise SystemExit(f"Invalid damage case {serial}")
        rows.append((raw.strip(), tuple(map(int, values[:-2])), group, values[-1].decode()))
    if not rows or set(groups.values()) != {count}:
        raise SystemExit(f"Incomplete damage case groups {groups}")
    return rows


def compare(rows, reference, fields):
    if reference is not None and len(reference) != len(rows):
        raise SystemExit(f"Expected {len(rows)} GBC results, received {len(reference)}")
    grouped = defaultdict(hashlib.sha256)
    errors = Counter()
    moves = set()
    for i, (raw, actual, group, name) in enumerate(rows):
        moves.add(name)
        expected = actual
        if reference is not None:
            index, *expected = map(int, reference[i].split())
            if index != i or len(expected) != len(fields):
                raise SystemExit(f"Invalid GBC result for {i}")
            differences = [f"{key} {a} (GBC {b})" for key, a, b in zip(fields, actual, expected)
                           if a != b]
            if differences:
                if errors[group] < 3:
                    print(i, group, name, ", ".join(differences), "\n ", raw.decode("ascii"))
                errors[group] += 1
        grouped[group].update(raw + b" | " + b" ".join(str(v).encode("ascii") for v in expected) + b"\n")
    if errors:
        raise SystemExit(f"Rule mismatches in {dict(errors)}")
    return {key: h.hexdigest() for key, h in grouped.items()}, len(moves)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", type=Path, default=Path("build/test_damage"))
    parser.add_argument("--original", type=Path, help="Directory with matching pokeiw.gbc and pokeiw.sym")
    parser.add_argument("--emulator", type=Path, default=Path.home() / "vibeemu")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--count", type=int, help="Cases per group")
    parser.add_argument("--balls", action="store_true", help="Test all Ball bonuses, shake thresholds and critical capture")
    parser.add_argument("--write", action="store_true", help="Refresh hashes after a full direct match")
    parser.add_argument("--group", help="Run a single group against --original")
    args = parser.parse_args()
    count = CATCH_CASES if args.balls else DAMAGE_CASES
    fixture = HERE / ("capture_expected.txt" if args.balls else "damage_expected.txt")
    fields = CAPTURE if args.balls else DAMAGE
    title = "Ball" if args.balls else "Damage"
    if args.group == "balls" or (args.group and args.balls):
        parser.error("Use --balls separately from --group")
    if args.count is None:
        args.count = count
    if args.count <= 0 or args.jobs <= 0:
        parser.error("--jobs and --count must be positive")
    if args.write and (args.count != count or not args.original or args.group):
        parser.error("--write requires --original and the standard count")
    if not args.original and (args.count != count or args.group):
        parser.error("Nonstandard counts require --original")
    rows = read_cases(args.host.resolve(), args.count, fields, "balls" if args.balls else args.group)
    reference = None
    if args.original:
        print(f"Running {len(rows):,} original {title.lower()} calculations", flush=True)
        with scratch("damage-") as tmp, ThreadPoolExecutor(args.jobs) as pool:
            replay = original_runner(args.original.resolve(), args.emulator.resolve(), Path(tmp))
            size = (len(rows) + args.jobs - 1) // args.jobs
            chunks = (rows[i:i + size] for i in range(0, len(rows), size))
            reference = [line for batch in pool.map(replay, chunks) for line in batch]
    hashes, moves = compare(rows, reference, fields)
    if args.write:
        fixture.write_bytes("".join(f"{k} {v}\n" for k, v in hashes.items()).encode("ascii"))
    if args.count == count and not args.group:
        saved = dict(line.split() for line in fixture.read_text().splitlines())
        changed = sorted(k for k in hashes.keys() | saved.keys() if hashes.get(k) != saved.get(k))
        if changed:
            raise SystemExit(f"{title} fixtures changed in {changed}. Compare with --original before updating.")
    method = "GBC commands" if args.original else "GBC fixtures"
    tested = f"{len(hashes)} Balls" if args.balls else f"{len(hashes)} groups, {moves} attacks"
    print(f"{title} results matched {method} in {len(rows):,} cases, {tested} and {len(fields)} checks per case")


if __name__ == "__main__":
    main()
