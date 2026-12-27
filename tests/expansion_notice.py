"""Run this base-memory boot check under a timeout in case the IPL stalls."""
import ctypes
import os
from pathlib import Path

os.environ['IW_DRAM']='4'
import n64
from cart_restart import install_flash, size
from record import save_picture


def check(frame):
    data,w,h,pitch=frame
    assert (w,h,pitch)==(640,240,2560) and n64.pix==1
    # The VI doubles horizontally. Sample inside the orange title bar,
    # gold heading and both sets of instructions. A crash can also leave
    # a motionless page of text on screen.
    def pixels(x0,x1,y0,y1):
        for y in range(y0,y1):
            for x in range(x0,x1):
                p=y*pitch+x*8
                yield data[p+2],data[p+1],data[p]
    assert all(r>140 and r>2*g and g>b for r,g,b in pixels(181,232,27,35))
    assert sum(r>174 and g>125 and b<112 for r,g,b in pixels(75,245,98,115))>80
    for y in (130,146,184):
        assert sum(min(rgb)>148 for rgb in pixels(24,296,y-1,y+13))>120


def main():
    rom=Path(os.getenv('IW_ROM','IslandWalker64.z64'))
    n64.start(str(rom))
    try:
        flash=install_flash()
        before=ctypes.string_at(flash,size)
        for i in range(155):
            frame=n64.advance({0,3} if 110<=i<124 else set())
            if i in (96,120,154):
                check(frame)
        assert before==ctypes.string_at(flash,size)
        save_picture(Path('build')/(rom.stem+'-4MiB.png'),frame)
        print(rom.name,'4 MiB notice stayed visible through input. FlashRAM unchanged.')
    finally:
        n64.finish()


if __name__=='__main__':
    main()
