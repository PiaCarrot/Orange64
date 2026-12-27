"""Capture every stance on an 8 MiB console via the Features ROM."""
from pathlib import Path
import os
import re
import sys

import n64
from record import save_picture


def run(dest):
    dest.mkdir(exist_ok=True,parents=True)
    cases=(Path(__file__).with_name('size_replay.inc').read_text()
           .split('static const uint16_t lineup[][4]={')[1].split('};')[0])
    groups=re.findall(r'\{(BD_.*?)\}',cases)
    def wait(ticks,*buttons):
        for _ in range(ticks):view=n64.advance(set(buttons))
        return view
    n64.start(os.getenv('IW_ROM','Features.z64'))
    try:
        wait(140)
        wait(9,12)
        wait(12)
        for i,name in enumerate(groups):
            wait(9,5)
            frame=wait(14)
            save_picture(dest/('%02d.png'%i),frame)
            print(i,name,flush=True)
    finally:n64.finish()


if __name__=='__main__':run(Path(sys.argv[1]))
