"""Visit all 134 form pairs and 418 side-by-side palettes with the public Practice controls.

IW_DRAM=4 /usr/bin/python3 tests/form_view.py build/gallery-captures/Forms
IW_DRAM=4 IW_INSPECT=1 /usr/bin/python3 tests/form_view.py build/gallery-captures/Forms
"""
import os
from pathlib import Path
import re
import sys
import n64
from record import save_picture


def order():
    src = Path(__file__).resolve().parents[1]/'src'
    code = (src/'practice.c').read_text()
    ids = {k:int(v) for k,v in re.findall(r'\b(BD_\w+) = (\d+),', (src/'battle_data_ids.inc').read_text())}
    def table(name):
        items = code.split(name+'[]={',1)[1].split('};',1)[0]
        return [ids[t] for t in re.findall(r'\bBD_\w+',items)]
    pages = [table('showcases'),range(469,483),range(420,438),range(438,454),
             range(454,465),range(465,469),table('special_forms')]
    assert sorted(i for group in pages for i in group)==list(range(419,553))
    pages.extend([range(1,86),range(86,171),range(171,256),range(256,343),range(343,419)])
    assert sorted(i for group in pages for i in group)==list(range(1,553))
    return pages


def occupied(frame,species=None):
    # Check each raised platform against the empty strip at its edge.
    data=frame[0]
    for x in (80,240):
        solid=0
        for y in range(64,149,3):
            row=data[y*2560:(y+1)*2560]
            background=row[8*8:8*8+3]
            for u in range(x-49,x+50,3):
                if any(abs(row[u*8+j]-background[j])>23 for j in range(3)):
                    solid+=1
        if solid<12:
            # The shared ruler can shrink a partner to 16 pixels next
            # to its relative. Check a dense block entirely above the
            # plinth so the sparse scan cannot miss such a small actor.
            ink=0
            for y in range(100,151):
                row=data[y*2560:(y+1)*2560]
                for u in range(x-22,x+23):
                    if any(abs(row[u*8+j]-row[8*8+j])>23 for j in range(3)):
                        ink+=1
            assert ink>=32,(species,x,solid,ink)


def run(output):
    inspect=os.environ.get('IW_INSPECT')=='1'
    if inspect:output=output/'Inspect'
    output.mkdir(parents=True,exist_ok=True)
    n64.start(os.getenv("IW_ROM","IslandWalker64.z64"))
    def wait(ticks,buttons=()):
        for _ in range(ticks):
            frame=n64.advance(set(buttons))
        return frame
    def press(*buttons,ticks=18):
        wait(8,buttons)
        return wait(ticks)
    pages=order()
    try:
        wait(181)
        press(11,ticks=40)                  # R at title
        press(20,ticks=23)                  # C-Up at Practice
        if inspect:press(3,ticks=23)        # Start fits each model independently
        seen=set()
        quick=os.getenv('IW_NEW_ONLY')
        for group in ([pages[-1],pages[0]] if quick else pages[1:]+pages[:1]):
            frame=press(21 if quick and group is pages[-1] else 20,ticks=23)
            first=frame[0][7*2560:51*2560]
            for species in group:
                row=frame[0][7*2560:51*2560]
                assert row not in seen,(species,'frozen header')
                seen.add(row)
                try:
                    occupied(frame,species)
                except AssertionError:
                    save_picture(output/f'{species}-probe.png',frame)
                    raise
                if species<419:
                    save_picture(output/f'{species}-pair.png',frame)
                    frame=press(7)
                    continue
                save_picture(output/f'{species}-regular.png',frame)
                frame=press(12)             # Z switches palette
                assert frame[0][7*2560:51*2560]==row,(species,'changed header')
                occupied(frame,species)
                save_picture(output/f'{species}-shiny.png',frame)
                frame=press(12,7)           # Z + right
            assert first==frame[0][7*2560:51*2560],('group failed to wrap',group[0])
            print(group[0],len(group),'pairs',flush=True)
        assert len(seen)==(len(pages[-1])+len(pages[0]) if quick else 552)
        press(21)                          # C-Down goes back a group
        press(6)                           # Unown
        for button in (5,5,5,5,5,5,12,0,23,3):
            press(button)
        save_picture(output/'return.png',press(1,ticks=32))
    finally:
        n64.finish()


if __name__=='__main__':
    run(Path(sys.argv[1] if len(sys.argv)>1 else 'build/gallery-captures/Forms'))
