"""Four native 64x32 RGBA16 pages for the Route 49 airfield.

The arched skin wraps the shed from eave to eave. The bay and terminal
use their own painted detail, so panel seams never share depth with trim.
"""
from pathlib import Path
from struct import pack
from ivy import mix, rgb
from tiles import color
from math import sin,cos

TARGET=Path(__file__).resolve().parents[1]/'art'/'hangar.rgba16'

def roof(u,v):
    # Standing seams run from one eave over the barrel to the other.
    q=u%16
    sheen=(.56,.64,.65,.63,.62,.60,.59,.56)[(u//2)%8]
    sheen+=.023*((u*23+v*19)%5-2)
    if q in (0,15):sheen-=.29
    if q==1:sheen+=.27
    if v%8==0:sheen-=.06
    if v in (0,31):sheen-=.19
    return mix(0xa02c1e,0xff9151,sheen)

def doors(u,v):
    # Recessed folding panels. The clerestory reflects the sky.
    x=min(u,63-u)
    k=x%8
    if x==31:return 0x26354d
    if x==30:return 0x7485a0
    if v<=1:return 0x404962
    if v>=30:return 0x48556d
    if 4<=v<=10:
        if k in (0,7) or v in (4,10):return 0x6b8095
        if k==1 or v==5:return 0x193757
        c=mix(0x387094,0x99d2e0,(v-5)/4)
        return mix(c,0xf2fcff,.5) if (u+v)%14<3 else c
    if 25<=x<=27 and 18<=v<=22:
        return 0xb2c3c9 if x==26 and v==20 else 0x354667
    if v>=27 and x<10:return 0xffb948 if (u-v)%6<3 else 0x3e4659
    if k==0:return 0x75839a
    if k==1:return 0xf0f7fc
    if v in (12,26):return 0x8798aa
    c=mix(0xb4c4d7,0xf7f7ee,min(1,v/9))
    return mix(c,0x8090aa,.14*(k-1)/6+.3*max(0,v-20)/10)

def trim(u,v):
    if v<12:
        # The three continuous ribbons of windows on the long wing.
        if v in (0,11) or u%8==0:return 0x334261
        if v==1 or u%8==1:return 0x223957
        if v==10:return 0xbde1ef
        c=mix(0x23547d,0x78bce1,(v-1)/9)
        if (u+v*.8)%19<3:c=mix(c,0xdaf5ff,.36)
        return c
    if v<22:
        # Painted louvers, metal fascia and service panels.
        if u<28:
            return (0x435271,0x8297ab)[v%2] if 1<u<26 else 0xaebcd0
        if u<40:return mix(0xadb4ca,0xfffcf6,(v-12)/8)
        if u in (40,63) or v in (12,21):return 0x627084
        if u%6==5:return 0x8999a9
        return 0xcad4dc if v%3==0 else 0xdde3ea
    # Blue tail and orange gas bag on the terminal fascia.
    x=u-31
    z=v-26
    if -10<=x<=-6 and abs(z)<=3 and abs(z)>=x+8:return 0xffc168
    if -8<=x<=8 and 9*x*x+55*z*z<=540:
        return 0xff9a36 if z>=0 else 0xffcd69
    if -3<=x<=3 and 3<=z<=4:return 0xfff9d3
    if 12<abs(x)<28-max(0,z+2)*2 and z in (-2,0,2):return 0xe4faff
    return mix(0x224576,0x2678a2,(v-22)/10)

def grove(u,v):
    # Overlapping rounded leaf clusters in the original greens. The mesh
    # provides the large light gradient, this page supplies smaller leaves.
    a=mix(color(10),0x184c34,.53)
    b=mix(color(8),0x9dcf45,.71)
    tone=.36+.088*cos(.53*u+.26*v)+.082*sin(u-.27*v)
    for j in range(4):
        y=(v+3*j)%12-5.5
        x=(u+7*j+int(1.5*sin(v*.21+j*.8)))%16-7.5
        radius=(x+.44*y)**2/19+y*y/7
        if radius<1:
            tone=.58+.078*j-.063*y-.11*radius
    return mix(a,b,tone)

def build():
    buf=bytearray()
    for fn in (roof,doors,trim,grove):
        for v in range(32):
            for u in range(64):
                r,g,b=rgb(fn(u,v))
                buf+=pack('>H',((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|1)
    return bytes(buf)

if __name__=='__main__':
    TARGET.write_bytes(build())
    print(TARGET,TARGET.stat().st_size,'bytes')
