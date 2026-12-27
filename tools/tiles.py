"""Decode IslandWalker's two VRAM tile banks with the in-game daytime palettes."""
from pathlib import Path
from struct import unpack

art = Path(__file__).resolve().parents[1]/'art'
banks = [(art/f'tiles{i}.2bpp').read_bytes() for i in [0, 1]]
pal = unpack('<32H', (art/'day.pal').read_bytes())
tiles = (art/'metatiles.bin').read_bytes()
attr = (art/'attributes.bin').read_bytes()

def color(idx):
    return tuple((pal[idx] >> i & 31) * 255 // 31 for i in (0,5,10))

def pixel(b,x,y):
    idx = b*16 + y//8*4 + x//8
    a = attr[idx]
    k = tiles[idx]*16 + (y%8 ^ (7 if a&64 else 0))*2
    lo,hi = banks[(a>>3)&1][k:k+2]
    bit = x%8 ^ (0 if a&32 else 7)
    ink = (lo>>bit&1) + (hi>>bit&1)*2
    return color((a&7)*4+ink)

if __name__ == '__main__':
    from PIL import Image
    from library import preview_root
    image=Image.new('RGB',(512,512))
    for b in range(255):
        for y in range(32):
            for x in range(32):
                image.putpixel((b%16*32+x,b//16*32+y),pixel(b,x,y))
    output = preview_root()/'tiles.png'
    output.parent.mkdir(parents=True, exist_ok=True)
    image.save(output)
    print(output)
