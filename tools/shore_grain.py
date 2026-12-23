"""Extract the movement tile ink patterns for Mikan stonework and Altering Cave."""
from pathlib import Path
import sys

ROOT=Path(__file__).resolve().parents[1]
TILES=[('mikan_island', n) for n in (0xcf,0x09,0xc6,0x37,0xca,0x08)]
TILES.extend(('cave_1', n) for n in (2,3,9,0x50))
def make(d):
    data=bytearray()
    for name,block in TILES:
        base=d/'data/tilesets'
        chars=[(d/f'gfx/tilesets/{name}.2bpp.vtiles{i}').read_bytes() for i in (2,5)]
        ids=(base/f'{name}_metatiles.bin').read_bytes()
        attrs=(base/f'{name}_attributes.bin').read_bytes()
        for y in range(32):
            for x in range(32):
                i=block*16+4*(y//8)+x//8
                a=attrs[i]
                n=ids[i]*16+2*(y%8^(7 if a&64 else 0))
                lo,hi=chars[(a>>3)&1][n:n+2]
                b=x%8^(0 if a&32 else 7)
                data.append(3-((lo>>b&1)+2*(hi>>b&1)))
    return data

if __name__=='__main__':
    root=Path(sys.argv[1]) if len(sys.argv)>1 else Path.home()/'IslandWalker'
    out=make(root)
    assert len(out)==len(TILES)*1024
    (ROOT/'art/shore_tiles.i8').write_bytes(out)
    print('Decoded',len(TILES),'metatiles, including VRAM bank, flip bits and quadrant order')
