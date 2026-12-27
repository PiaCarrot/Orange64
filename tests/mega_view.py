"""Render both colorways through the cartridge's public Practice controls.
IW_DRAM=8 /usr/bin/python3 tests/mega_view.py [output folder]
IW_DRAM=8 IW_INSPECT=1 /usr/bin/python3 tests/mega_view.py [output folder]
"""
from pathlib import Path
import os
import sys
import n64
from record import save_picture

def run(output):
    inspect=os.environ.get('IW_INSPECT')=='1'
    if inspect:output=output/'Inspect'
    output.mkdir(parents=True,exist_ok=True)
    n64.start(os.getenv("IW_ROM","IslandWalker64.z64"))
    def wait(ticks,buttons=()):
        for _ in range(ticks):
            frame=n64.advance(set(buttons))
        return frame
    def press(*buttons,ticks=11):
        wait(9,buttons)
        return wait(ticks)
    try:
        wait(181)
        press(11,ticks=40)           # R at title
        current=press(20,ticks=23)   # C-Up at Practice
        if inspect:current=press(3,ticks=23)
        seen=set()
        for k in range(50):
            for shiny in (False,True):
                if shiny:current=press(12,ticks=23)
                suffix="shiny" if shiny else "regular"
                save_picture(output/f"{k+1:02}-{suffix}.png",current)
                # A frozen VI, CPU exception or stale model would leave
                # a repeated header or an identical view in both halves.
                row=current[0][7*2560:51*2560]
                if not shiny:
                    assert row not in seen,(k,"duplicate header")
                    seen.add(row)
                else:
                    assert row in seen,(k,"header changed with palette")
                assert len(set(current[0][60*2560:170*2560:8]))>22,k
            if k%4==0:print(k+1,flush=True)
            current=press(12,7,ticks=23) # Normal colors, next species
        save_picture(output/"loop.png",current)
        assert current[0][7*2560:51*2560] in seen
        for j in range(4):
            press(5)
            for moment in range(3):
                save_picture(output/("motion-%d-%d.png"%(j,moment)),wait(12))
        press(1)
        save_picture(output/"practice.png",wait(24))
    finally:
        n64.finish()
    print("Compared",len(seen),"pairs in normal and shiny colors.")

if __name__=="__main__":
    run(Path(sys.argv[1] if len(sys.argv)>1 else 'build/gallery-captures/Mega'))
