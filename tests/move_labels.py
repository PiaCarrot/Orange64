"""Check the two lines of every attack tile against the actual cartridge font."""
import re
from pathlib import Path
font=Path('art/dialogue.bin').read_bytes()
def measure(s,b=0):return sum(font[(96*b+(ord(c) if 32<=ord(c)<128 else 63)-32)*8+6] for c in s)
src=Path('src/battle_data_tables.inc').read_text(encoding='utf8').split('static const BdMove techniques')[1].split('};')[0]
names=re.findall(r'\{"([^"]+)"',src)

assert len(names)==569
for name in names:
    assert name.isascii() and 21+measure(name,1)<=128-3,name
    assert measure("Choose target    "+name)+20<=296,name
    assert measure(name+"   64 PP",1)<=164-14,name
    assert measure("Forget "+name+"?",1)<=240,name
for n in ("No effect","Effective","Resisted","Super effective"):
    assert 13+measure(n)<128-39,n
for n in ("1/4x  /  1/2x","Unavailable","No PP left","Physical","Special","Status"):
    assert 5+measure(n)<128-39,n
assert max(measure(f"{n}/{n}") for n in range(1,65))<=33
print(f"{len(names)} move labels at one font size. Widest {max(measure(s,1) for s in names)} pixels. Matchups and PP fit.")
