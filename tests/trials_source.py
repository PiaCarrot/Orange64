"""Compare the Shooting Gallery's wave and Medal Case art tables to IslandWalker.

Optional cross-check with the supplied source tree. A portable controller and
timing replay lives in tests/trials.c and runs without the assembly project.
"""
import re
import sys
from pathlib import Path

src = Path(__file__).resolve().parents[1] / "src"
home = Path(sys.argv[1]) if len(sys.argv)>1 else Path.home()/"IslandWalker"
read = lambda path: path.read_text(encoding="utf-8")
asm = read(home/"engine/games/target_practice.asm")
gfx = read(home/"gfx/target_practice.asm")
case = read(home/"engine/items/medal_case.asm")
core = read(src/"trials.c")
view = read(src/"trials_view.inc")
waves = core.split("Wave waves[]={")[1].split("};")[0]

def split(s):
    return [a.strip() for a in s.split(",")]

expected = []
edges = [0]
for name, n in (("Open",10),("Walls",15),("Fast",20)):
    raw = asm.split("."+name+":")[1].split("assert practice_targets")[0]
    total = 0
    for line in re.findall(r"^\s*practice_wave\s+([^;\n]+)", raw, re.M):
        wave = split(line)
        assert len(wave) in (6,7)
        total += len(wave)-4
        if len(wave)==6:wave.append("0")
        expected.append(wave)
    assert total==n, (name,total)
    edges.append(len(expected))

assert expected==[split(s) for s in re.findall(r"\{([^{}]+)\}", waves)]
assert list(map(int,split(core.split("first_wave[]={")[1].split("};")[0])))==edges
arcs = [(0,0)]
for arc in ("OVERHAND","UNDERHAND","LOB","LOW"):
    pair = re.search(r"DEF PRACTICE_"+arc+r" EQU\s+(\d+) \| \((\d+) << 8\)",asm)
    arcs.append(tuple(map(int,pair.groups())))
assert arcs==[tuple(map(int,p)) for p in re.findall(r"\{(\d+),(\d+)\}",core.split("apex[]={")[1].split("};")[0])]
assert "(x ** 2 + 168) / 336" in asm and "(d*d+168)/336" in core
for key in ("COOLDOWN","GRIP","PULL","CAN_Y","FOLLOWUP"):
    value = re.search(r"DEF PRACTICE_"+key+r" EQU (\d+)",asm)[1]
    assert re.search(r"\b"+key+"="+value+r"\b",core)

# The cabinet has two scrollable rows but stores each game's own best result.
names = case.split(".Games:")[1].split("DEF CASE_LAST_TOP")[0]
for k,tag in enumerate(re.findall(r"dw \.(\w+),",names)):
    text = case.split("."+tag+":")[1].split('"')[1].rstrip("@")
    assert view.split("games[]={")[1].split("};")[0].split('"')[1+k*2]==text
assert k==6
pixels = []
for row in gfx.splitlines():
    if "; medal " in row:
        pixels.extend(int(bits,4) for bits in re.findall("[0-3]{8}", row))
assert len(pixels)==24
actual = re.findall("0x[0-9a-f]{4}",view.split("image[]={")[1].split("};")[0])
assert pixels==[int(n,16) for n in actual]
print("Verified 19 waves / 45 targets, all four flight arcs, timers, medals and seven case entries")
