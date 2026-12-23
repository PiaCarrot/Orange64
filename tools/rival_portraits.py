"""Export the original GBC trainer portraits for offline reference only."""
from argparse import ArgumentParser
from pathlib import Path
from struct import pack_into
import re
from battle_sprites import decode, inks

ROOT=Path(__file__).resolve().parents[1]
FRAME=16+56*56//2

def picture(path,palette):
    src=decode(path,56,56,True)
    todo=[i for i in range(56*56) if i%56 in (0,55) or i//56 in (0,55)]
    # Exterior white is transparent. Keep glints and the insides of clothes.
    while todo:
        j=todo.pop()
        if src[j]!=0:continue
        src[j]=-1
        if j%56:todo.append(j-1)
        if j%56<55:todo.append(j+1)
        if j>=56:todo.append(j-56)
        if j<55*56:todo.append(j+56)
    frame=bytearray(FRAME)
    pack_into('>5H',frame,0,0,65535,*inks(palette),1)
    for j,c in enumerate(src):
        frame[16+j//2]|=(c+1)<<(4*(1-(j&1)))
    return frame

def build(source):
    def read(p):return (source/p).read_text(encoding="utf8")
    symbols=re.findall(r'(?m)^\s*dba\s+(\w+)',read('data/trainers/pic_pointers.asm'))
    files=dict(re.findall(r'(?m)^(\w+)::?\s+INCBIN\s+"(.+?)\.2bpp\.lzp"',read('gfx/pics.asm')))
    palettes=re.findall(r'(?m)^INCBIN\s+"(gfx/trainers/.+?)"',read('data/trainers/palettes.asm'))
    assert len(symbols)==len(palettes)==106
    data=bytearray(16*(len(symbols)+1))
    frames=0
    for i,(sym,pal) in enumerate(zip(symbols,palettes),1):
        path=source/files[sym]
        still=path.with_suffix('.2bpp')
        files_for_pose=sorted(path.glob("frame*.2bpp"),key=lambda f:int(f.stem[5:]))
        if not files_for_pose or files_for_pose[0].read_bytes()!=still.read_bytes():files_for_pose=[still]
        pack_into(">IHH",data,16*i,len(data),len(files_for_pose),i)
        for f in files_for_pose:
            data.extend(picture(f,source/pal))
            frames+=1
    pack_into(">4sHHII",data,0,b'IWTP',len(symbols),FRAME,len(data),frames)
    print(f"{len(symbols)} trainer classes, {frames} frames, {len(data):,} bytes")
    return data

if __name__=='__main__':
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("source",type=Path)
    cli.add_argument("--check",action="store_true")
    args=cli.parse_args()
    bank=build(args.source)
    dest=ROOT/'build/portraits/trainers.bin'
    dest.parent.mkdir(parents=True,exist_ok=True)
    if args.check:assert dest.read_bytes()==bank
    else:dest.write_bytes(bank)
