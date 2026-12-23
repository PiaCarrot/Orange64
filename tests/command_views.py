"""Test battle HUD palettes, live alpha, masks and control hints on the N64."""
import os
from pathlib import Path
import sys
import n64
from record import save_picture

NAMES=([f'{group}-{i}' for group in ('field','trainer','safari','doubles') for i in range(4)] +
       ['move-0','move-1'] + [f'type-{i}' for i in range(9)] +
       ['sea','night','long','primed','info','info-pair','primed-pair','aim','struggle',
        'rivals','last-pair','last-single','enemy-mega','enemy-mega-pair'])


def rgb(frame,x,y):
    k=(640*y+2*x)*4
    return frame[k+2],frame[k+1],frame[k]


def block(frame,x,y,w,h):
    return tuple(rgb(frame,i,j) for j in range(y,y+h) for i in range(x,x+w))


def gold(pixel):
    r,g,b=pixel
    return r>=224 and g>=168 and b<92


def verify(shots):
    # Each palette must reach the framebuffer after moving the cursor.
    # Inspect the blank gutter to avoid the new edge watermark.
    icons=set()
    for i,image in enumerate(shots[:16]):
        for row in range(4):
            selected=i%4==row
            color=rgb(image,241,147+23*row)
            assert (gold(color) if selected else max(color)<145),(i,row,color)
            tile=block(image,222,139+23*row,16,16)
            assert len(set(tile))>=7,(i,row)
            icons.add(tile)
    assert len(icons)==7,len(icons)
    # A fixed C-Up label accompanies both the commands and all move lists,
    # except when reading the actual information or choosing the target.
    def key(i,x,y):
        return block(shots[i],x+10,y+3,28,11)
    reference=key(0,218,118)
    assert sum(map(gold,reference))>12
    for i in range(len(shots)):
        if i in (8,9,10,11,31,32,34):continue
        main=i<16 or i in (27,28,33) or i>=36
        assert key(i,218 if main else 196,118 if main else 184 if i==35 else 106)==reference,NAMES[i]
    # The two fixtures have identical HP, name and menu choice. Water
    # changes through the upper, lower and right hand panels at night.
    for x,y,w,h in ((296,12,8,23),(94,177,10,21),(293,141,13,12)):
        noon=block(shots[27],x,y,w,h)
        night=block(shots[28],x,y,w,h)
        diff=sum(a!=b for a,b in zip(noon,night))
        assert diff>len(noon)//2 and max(max(c) for c in noon)<159,(x,y,diff)
    for i in (27,28):
        assert gold(rgb(shots[i],241,170))
        # One HP must leave a rib on an otherwise empty bar.
        r,g,b=rgb(shots[i],23,207)
        assert r>=168 and g<56 and b<56,(i,r,g,b)
    # Do not sample the very first column of the type tile (cursor tip).
    def emblem(image,slot):
        return block(image,186,126+26*slot,13,14)
    types=[emblem(shots[18+i//4],i%4) for i in range(18)]
    assert len(set(types))==18
    for i in range(23,27):
        assert [emblem(shots[i],j) for j in range(4)]==[types[7]]*2+[types[11]]*2,i
        for j in range(4):
            assert gold(rgb(shots[i],302,132+26*j))==(j==i-23),(i,j)
    # Weather Ball in rain must display Water in both the C-Up card
    # and the corresponding move, for singles and doubles.
    for i,y in ((31,30),(32,76)):
        assert emblem(shots[i],0)==types[10],NAMES[i]
        assert block(shots[i],20,y,13,14)==types[10],NAMES[i]
    # The helix stays put while the keycap turns gold. Its extra row on
    # the doubles card used to fall just outside the cached copy region.
    assert block(shots[16],139,161,8,8)==block(shots[30],139,161,8,8)
    assert block(shots[16],139,161,8,8)!=block(shots[29],139,161,8,8)
    assert not gold(rgb(shots[16],122,187)) and gold(rgb(shots[30],122,187))
    assert all(gold(rgb(shots[i],43,163)) for i in (12,13,14,15,17,32,33))
    assert gold(rgb(shots[34],175,6))
    assert gold(rgb(shots[35],302,208))
    # Team indicators occupy a dedicated translucent rail aligned with
    # the top-right menu edge. Losing the right partner may not hide it.
    def team(i):
        step=8 if i in (12,36,37) else 9
        return tuple(rgb(shots[i],304,10+j*step) for j in range(6))
    def red(c):
        return c[0]>155 and c[1]<135 and c[2]<140
    for i in (4,36,37,38):
        # The centers, cores and backing match the reflected player
        # strip including its one-pixel gutters in both formats.
        step,base=(8,168) if i in (36,37) else (9,177)
        if i in (4,36):
            for j in range(6):
                # The four outer corners are intentionally translucent.
                for row,w in enumerate((1,2,3,3,3,2,1)):
                    assert block(shots[i],12-w,base+step*j-3+row,2*w+1,1)==block(shots[i],304-w,8+step*j+row,2*w+1,1),i
            for k in range(4,step*5):
                sky=rgb(shots[i],298,k+6)
                assert max(sky)>max(rgb(shots[i],299,k+6)),(i,k)
        assert sum(map(red,team(i)))==(6 if i in (4,36) else 1),(i,team(i))
        rail=block(shots[i],299,10,2,38)
        assert len(set(rail))>1 and max(max(c) for c in rail)<156,i
    for i in (0,12,16,27):
        assert not any(map(red,team(i))),i
    # Cache coordinates beyond the 255th column need all nine bits.
    # A wrap used to draw an orphaned translucent rectangle on the left.
    for i,x,y,k in ((39,274,8,2),(40,288,12,1)):
        prism=block(shots[i],x,y,7*k,8*k)
        assert len(set(prism))==4,(i,set(prism))
        assert len(set(block(shots[i],x-256,y,7*k,8*k)))!=4,i
    print('Checked 41 HUD scenes, 7 commands, 18 move types, C-Up, rain, Mega, one HP, target and day/night alpha.')


def run(dest):
    dest.mkdir(exist_ok=True,parents=True)
    def wait(ticks,*buttons):
        for _ in range(ticks):
            frame=n64.advance(set(buttons))
        return frame
    n64.start(os.getenv('IW_ROM','Features.z64'))
    shots=[]
    try:
        wait(152)
        wait(10,12)
        wait(9)
        for name in NAMES:
            wait(9,5,20)
            frame=wait(12)
            save_picture(dest/(name+'.png'),frame)
            shots.append(bytes(frame[0]))
            print(name,flush=True)
    finally:
        n64.finish()
    verify(shots)


if __name__=='__main__':
    run(Path(sys.argv[1]))
