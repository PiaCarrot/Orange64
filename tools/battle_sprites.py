"""Pack IslandWalker's party icons and fallback front and back battle sprites.

Run with Python 3 + Pillow: python3 tools/battle_sprites.py ~/IslandWalker
The party uses PartyMenuOBPals. The separate Pokégear icon palette has a
different order, and the grayscale PNGs alone do not show the in-game colors.
"""
from pathlib import Path
from struct import pack, unpack, pack_into
import argparse
import re
from PIL import Image
from interface import sprite_bank

ROOT = Path(__file__).resolve().parents[1]
# Source entries whose battle pages currently contain literal question
# marks. Use the real species icon for a missing front and turn the front
# around for a missing back, so another species is never substituted.
ICON_ONLY={357,358,382,415,492,546,548,549}
NO_BACK=ICON_ONLY|{284,300,383,384,387,396,398,399,400,441,462,538,542,543,544,545,547}


def decode(path,w,h,columns=False):
    # RGBDS front and icon assets are in rows, back assets in columns.
    raw=path.read_bytes()
    assert len(raw)>=w*h//4 and w%8==h%8==0,path
    pixels=[]
    for y in range(h):
        for x in range(w):
            tile=(x//8)*(h//8)+y//8 if columns else (y//8)*(w//8)+x//8
            offset=16*tile+(y%8)*2
            shift=7-x%8
            pixels.append(((raw[offset]>>shift)&1) | (((raw[offset+1]>>shift)&1)<<1))
    return pixels


def inks(path):
    if path.suffix=='.gbcpal':
        return tuple(((c&31)<<11)|(((c>>5)&31)<<6)|(((c>>10)&31)<<1)|1
                     for c in unpack('<4H',path.read_bytes()[:8])[1:3])
    text=path.read_text()
    colors=tuple((int(r)<<11)|(int(g)<<6)|(int(b)<<1)|1 for r,g,b in
                 re.findall(r'^\s*RGB\s+(\d+)\s*,\s*(\d+)\s*,\s*(\d+)',text,re.M))
    assert len(colors)==2,(path,colors)
    return colors


def cutout(folder,side,icon,mirror):
    if icon:
        n=16
        values=[v if v else -1 for v in icon[:256]]
    else:
        with Image.open(folder/(side+'.png')) as image:
            n=image.width
        values=decode(folder/(side+'.2bpp'),n,n,side=='back')
    # OBJ transparency cannot be used for the battle art. Index zero is
    # white inside the outline, including teeth and eye highlights.
    # The back view of the shoulders often ends at the bottom edge. Its
    # white feathers or shirt can run right off the canvas.
    todo=[i for i in range(n*n) if i%n in (0,n-1) or i<n or (i>=n*(n-1) and side=='front')]
    while todo:
        i=todo.pop()
        if values[i]!=0:
            continue
        values[i]=-1
        x,y=i%n,i//n
        if x:todo.append(i-1)
        if y:todo.append(i-n)
        if x<n-1:todo.append(i+1)
        if y<n-1:todo.append(i+n)
    xs=[i%n for i,v in enumerate(values) if v>=0]
    ys=[i//n for i,v in enumerate(values) if v>=0]
    x0,y0=min(xs),min(ys)
    w,h=max(xs)+1-x0,max(ys)+1-y0
    # Add one transparent texel at each boundary. CI4 uploads need
    # multiples of 16 texels in width and a 16-byte-aligned DMA length.
    stride=(w+17)&~15
    height=(h+3)&~1
    assert stride<=64 and height<=64
    texels=bytearray(stride*height//2)
    for y in range(h):
        for x in range(w):
            val=values[(y0+y)*n+x0+(w-1-x if mirror else x)]+1
            texels[((y+1)*stride+x+1)//2]|=val<<(4*(x&1))
    return w,h,stride,height,texels


def sprite(folder,colors,species,icon):
    if folder.name=='unown':
        folder=folder.parent.parent/'unown/unown_a'
    data=bytearray(96)
    for i in range(2):
        pack_into('>5H',data,32*i,0,65535,*colors[2*i:2*i+2],1)
    for i,side in enumerate(('front','back')):
        mirror=i and species in NO_BACK
        w,h,stride,height,texels=cutout(folder,'front' if mirror else side,icon,mirror)
        pack_into('>4BI',data,64+16*i,w,h,stride,height,len(data))
        data+=texels
    assert len(data)%16==0 and len(data)<=4192
    return data


def party_icons(source, banks=ROOT/'filesystem'):
    table = (source/'data/pokemon/menu_icon_pals.asm').read_text(encoding='utf-8')
    rows = re.findall(r'^\s*icon_pals\s+(\w+),\s*(\w+)\s*;\s*(\w+)',
                      table.split('MonMenuIconPals:')[1], re.M)
    palettes = {}
    for line in (source/'gfx/stats/party_menu_ob.pal').read_text().splitlines():
        if 'RGB' not in line:
            continue
        data, name = line.split(';')
        levels = [int(n) for n in re.findall(r'\d+', data)]
        assert len(levels) == 12 and all(c in range(32) for c in levels)
        palettes[name.strip().upper()] = (0,) + tuple(
            (r << 11) | (g << 6) | (b << 1) | 1
            for r,g,b in (levels[i:i+3] for i in (3, 6, 9)))
    assert len(palettes) == 8
    asm = (source/'data/pokemon/icon_pointers.asm').read_text().split('IconPointers:')[1]
    pointers = re.findall(r'^\s*dw\s+(\w+Icon)\b',asm,re.M)
    labels = dict(re.findall(r'^(\w+Icon)::\s+INCBIN\s+"([^"]+)"',
                             (source/'gfx/icons.asm').read_text(),re.M))
    mon = (source/'data/pokemon/palettes.asm').read_text().split('PokemonPalettes:')[1]
    paths=re.findall(r'^\s*IN(?:CBIN|CLUDE)\s+"(gfx/pokemon/[^"]+)"',mon,re.M)
    assert len(pointers)==len(rows)+1==553 and len(paths)>=len(rows)*2,(len(rows),len(pointers))
    out=bytearray(160*len(pointers))
    pack_into('>4sHH',out,0,b'IWI1',len(rows),160)
    for species,(normal,shiny,name) in enumerate(rows,1):
        pixels=decode(source/labels[pointers[species]],16,32)
        # Party OBJs treat index zero as transparent.
        bits=bytes(sum(pixels[i+j]<<(6-2*j) for j in range(4)) for i in range(0,512,4))
        a,b=[source/s for s in paths[2*species-2:2*species]]
        colors=inks(a)+inks(b)
        # Keep the original intermediate layout for regression checks.
        # The final packer looks up every rig and discards unused pairs.
        if species in ICON_ONLY:
            colors=palettes[normal][1:3]+palettes[shiny][1:3]
        extra=(sprite(a.parent,colors,species,pixels if species in ICON_ONLY else None)
               if species>150 and species!=417 else b'')
        pack_into('>H8H128sHI4H',out,160*species,species,*palettes[normal],*palettes[shiny],
                  bits,len(extra),len(out) if extra else 0,*colors)
        out+=extra
    return sprite_bank.repack(out,banks)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--output',type=Path,default=ROOT/'filesystem/monster.icons')
    parser.add_argument('--banks',type=Path,default=ROOT/'filesystem')
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    target = args.output
    packed = party_icons(args.source,args.banks)
    if args.check:
        assert target.read_bytes() == packed
    else:
        target.write_bytes(packed)
    pairs,direct=sprite_bank.verify(packed,args.banks)
    print(552, 'two-frame icons and',pairs,'pairs,',pairs-direct,'compressed,',len(packed),'bytes')
