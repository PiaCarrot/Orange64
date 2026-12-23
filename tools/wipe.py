"""Compile the original 20 screen wedges to the time each tile turns black."""
from pathlib import Path
import re, sys
out=Path(__file__).resolve().parents[1]/'src'/'wipe.inc'
source=(Path(sys.argv[1])/'engine/battle/battle_transition.asm').read_text(encoding='utf-8')
wedges={k:list(map(int,v.split(','))) for k,v in re.findall(r'\.(wedge\d+): db ([\d, \-]+)',source)}
spin=re.findall(r'spin_quadrant (UPPER_LEFT|UPPER_RIGHT|LOWER_LEFT|LOWER_RIGHT),\s*\.(wedge\d+),\s*(\d+),\s*(\d+)',source)
assert len(spin)==20
tiles=[0]*360
for i,(quad,wedge,x,y) in enumerate(spin,1):
    x,y=int(x),int(y)
    dx=-1 if quad.endswith('RIGHT') else 1
    dy=-1 if quad.startswith('LOWER') else 1
    seq=wedges[wedge]
    assert seq[-1]==-1
    for n,step in zip(seq[::2],seq[1::2]):
        for j in range(n):
            addr=20*y+x-dx*j
            assert 0<=addr<360 and not tiles[addr],(i,quad,x,y,dx,j,addr,tiles[addr])
            tiles[addr]=i
        x+=dx*step
        y+=dy
assert all(tiles)
text='// Generated from engine/battle/battle_transition.asm by tools/wipe.py.\n'
text+='static const uint8_t wipe_time[18][20]={\n'
for j in range(0,360,20):text+='    {'+','.join(str(k) for k in tiles[j:j+20])+'},\n'
text+='};\n'
if '--check' in sys.argv:assert text==out.read_text()
else:out.write_text(text,encoding='ascii')
print('Verified 20 clockwise wedges and all',len(tiles),'tiles')
