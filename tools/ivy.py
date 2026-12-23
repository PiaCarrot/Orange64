"""Four TMEM pages for the Bayview research station.

The arched reveals, curved apron, tiled roofs and balcony are modeled in
src/ivy_lab.inc. These small pages carry the detail of the two supplied
angles, with painted glass and reflections instead of layered polygons.
"""
from math import cos, pi
from pathlib import Path
from struct import pack

TARGET=Path(__file__).resolve().parents[1]/'art'/'ivy.rgba16'

def rgb(c): return (c>>16,c>>8&255,c&255) if isinstance(c,int) else c
def mix(a,b,n):
    t=max(0,min(1,n))
    return tuple(round(x+(y-x)*t) for x,y in zip(rgb(a),rgb(b)))

def railing(u,v):
    if v in (0,1):return 0xf8f4e5
    if v<4:return 0x8587a1
    if v>27:return 0xf7eff0 if v<30 else 0x8484a1
    k=u%4
    if k==0:return 0xfaf7ef
    return None

def glass(u,v):
    # Twin blue panels with a darker transom on the entrance.
    if u<24:
        if u in (0,1,22,23) or v in (0,1,8,31):return 0x213357
        if u in (11,12):return 0x314772 if u==11 else 0x7197b1
        if v==9 or u in (2,21):return 0x8fbbd5
        if v<8:
            return mix(0x112849,0x427aa2,v/9)
        d=(u-12)*.71+(v-16)*.47
        c=mix(0x3877a6,0x77c8e4,(v-10)*.085)
        c=mix(c,0x24597c,(v-21)*.093)
        c=mix(c,0xe0ffff,.69*max(0,1-abs(d-1)/3.3)**1.45)
        c=mix(c,0xc7e9fc,.33*max(0,1-abs(d+5)/2.0))
        if v==30:return 0x456486
        if u in (10,13) and 17<=v<=20:return 0xc5dced
        return c
    # Large, arched second-floor window. Blue mullions are painted into
    # the glass, so even the narrowest bars share its exact depth.
    x=u-24
    if v<25:
        k=x%8
        c=mix(0x163358,0x225696,v/12)
        if v>8:c=mix(0x193452,0x4074a3,(v-8)/18)
        if v>15:c=mix(c,0x162d51,.47*(v-15)/10)
        if v==0 or x in (0,39) or v in (8,24):return 0x152349
        if v==9:return 0x8399bd
        if v>9 and k in (0,7):return 0x192b4d if k else 0x556d96
        if (x+v*.85)%17<2.4:c=mix(c,0x6aa3d3,.26)
        return c
    # Shallow glazed canopy looking down from above.
    if v==25 or v==31 or x%8==0:return 0xd7d9ee
    return mix(0x18325c,0x6382ac,(v-25)/7)

def white(u,v):
    # Light stucco in open shade and recessed sash windows.
    if u<20:
        # Smaller punched openings on the set-back two-storey wing.
        if 6<=u<=13 and 9<=v<=19:
            if u in (6,13) or v in (9,19):return 0x555e80
            if v in (10,15) or u==9:return 0x222c49
            return mix(0x26395f,0x829ac0,(v-10)/9)
        if v==20 and 5<=u<=14:return 0xb8b4be
        return mix(0xe6e7f4,0xfffcf4,v/18)
    if u<24:
        return mix(0xe1e6fa,0xfffaf1,v/17)
    if u>=56:
        k=u-56
        if k in (0,7):return 0x262e59
        if k in (1,6):return 0x415689
        return mix(0x436194,0x98c5de,v/32)
    x=u-24
    base=mix(0xe4e6fc,0xfff9ed,min(1,v/10))
    if 10<=x<=21 and 5<=v<=25:
        if x in (10,21) or v in (5,25):return 0x62688c
        if x in (11,20) or v in (6,24):return 0x182850
        if v in (11,18) or x in (15,16):return 0x2c3963
        return mix(0x34578d,0x97bedf,(v-6)/18)
    if 9<=x<=22 and v in (26,27):return 0xdad6ce if v==26 else 0xa7a5b1
    return base

def roof(u,v):
    # Half-round clay tiles. A restrained row shadow keeps the pyramid
    # legible at small size without a shimmering grid.
    light=.43+.28*cos((u+.7)*pi*.5)+(.06 if v%8==1 else -.13 if v%8==0 else 0)
    if v==31:light=.08
    return mix(0x9c3321,0xff8750,light)

def build():
    buf=bytearray()
    for fn in (railing,glass,white,roof):
        for v in range(32):
            for u in range(64):
                c=fn(u,v)
                r,g,b=rgb(c if c is not None else 0xc3c2d1)
                word=((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|int(c is not None)
                buf+=pack('>H',word)
    return bytes(buf)

if __name__=='__main__':
    TARGET.write_bytes(build())
