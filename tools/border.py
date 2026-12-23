"""Small RGBA5551 texture pages for Valencia's reefs and forest margins."""
from math import atan2,cos,sin,hypot,pi
from struct import pack
from tiles import color,art,pixel
from coast import sample
from ivy import mix,rgb
from hangar import grove

TARGET=art/'border.rgba16'

def basalt(u,v):
    """Streaked basalt and a broken foam ring in one TMEM page."""
    if u<32:
        # The IslandWalker block supplies the fractures, the supplied
        # coastal value map supplies the softer mottling on the cut faces.
        ink=pixel(0x03,u,v)
        t=sample('stone',u,v)
        crack=(u*.73+3*sin(v*.15)+1.3*cos(v*.27))%18
        vein=(v+1.7*cos(.29*u)+.42*sin(1.4*u)-.12*u)%13
        tone=.42+.39*t+.19*(sum(ink)/765-.6)
        tone+=.06*cos(v*1.13+.23*u)-.14*(vein<1.1)+.08*(vein<2.1)
        tone-=.13*(crack>17 and v>10)
        tone+=.14*(v<2)
        return mix(0x574f63,0xf0e8d2,tone)
    x,z=(u-47.5)/15.7,(v-15.5)/15.7
    a=atan2(x,z)
    s=sample('foam',u,v)
    d=hypot(x,z)+.042*cos(6*a)+.031*sin(9*a)+.107*(s-.55)
    if d>.94 or d<.34:return None
    if d>.78:
        if s<.43 or cos(3*a+d*3)<-.42:return None
        return mix(0x96e5f2,0xedfffe,s)
    if d>.639 and s>.48:return mix(0x9adee9,0xebfcf5,s)
    return mix(0x347999,0xa4f2e8,.14+s*.58+.51*(d-.55))

def plant(u,v):
    # Two split leaves with a visible smooth midrib. The second half
    # also carries a small group of ferns on either side of a new shoot.
    if u<32:
        t=(v+.5)/32
        x=(u-15.5)/15.5
        curve=sin(t*pi)
        broad=curve**.77*.89
        x+=sin(t*5.8)*.073
        w=abs(x)
        line=(v+w*4.1+.4*cos(.43*v)+1.78*(x>0))%4.8
        if w>broad or (line<.62 and w>.59*broad):return None
        sun=.35+.36*(x<0)+.155*curve-.19*w+.046*line
        c=mix(mix(color(10),0x105743,.84),mix(color(9),0x8bd63c,.91),sun)
        if w<.052:c=mix(0x95cb54,0xffef83,1-t)
        return c
    x,y=u-47.5,30.5-v
    ink=None
    tips=[(-15,8),(-12,19),(-8,24),(-1,29),(11,23),(15,14),(14,4),(-7,9),(4,14)]
    for j,(dx,dy) in enumerate(tips):
        length=hypot(dx,dy)
        t=(x*dx+y*dy)/(length*length)
        if not 0<t<1:continue
        offset=(y*dx-x*dy)/length-1.22*sin(pi*t)
        width=2.7*sin(pi*t)**.76
        w=abs(offset)
        if w>width or ((t*length-w*1.59)%3.39<.54 and w>1):continue
        ink=mix(0x005038,0xa6d742,.18+.48*t+.22*(offset>0)+.055*(j%3))
        if w<.38:ink=mix(ink,0xd4f376,.52)
    return ink

def crown(u,v):
    if u>=48:
        # Slim, striated trunks and the root flare share this edge.
        a=u-48+1.17*cos(v*.245)
        band=(a-.73*sin(v*.12)+.15*sin(v*.77))%6
        grain=sample('grain',u,v)
        return mix(0x402f39,0xd99a58,.37+.33*grain+.07*cos(a)-.21*(band<1.2)+.14*(band>5))
    # Use the same canopies as the woods behind the blimp hangar.
    # Sharing a page with the bark saves an upload on the RDP.
    return grove(u*4//3,v)

def treeline(u,v):
    """Two distant views with the same three-ring outline and leaf ink."""
    side,u=divmod(u,32)
    x=(u-15.5)*.165
    y=5.57-(v+.5)*.1875
    tilt=.27 if side else -.22
    if y<2.18:
        x-=tilt*y*.23
        if abs(x)>.342-.052*y:return None
        return mix(0x422f2a,0x9e6947,.52+.7*x+.106*y)
    x-=tilt
    y+=.117*sin(2.62*x+side*1.9)+.083*x
    if y>5.38:return None
    if y>3.81:
        w=2.32-.77*(y-3.81)
    else:
        w=2.32-.54*(3.81-y)
    if abs(x)>w:return None
    a=grove((u+17*side)%64,v*2%32)
    r,g,b=rgb(a)
    lit=min(1,.42+.19*(y-2.18)-.04*x)
    return (int(r*lit)<<16)|(int(g*lit)<<8)|int(b*(lit+.04))

def vortex(u,v):
    # Unwrap the two counterposed curls in block 27 around the funnel.
    # 'u' winds once per ring, 'v' follows the flow down to the throat.
    inks=sorted({pixel(0x27,i,j) for i in range(16) for j in range(16,32)})
    deep,pale,foam=inks[0],inks[-2],inks[-1]
    r=v/31
    angle=u*pi/32
    turn=angle-5*r-.79*r*r+.05*sin(3*angle+v)
    wave=sin(2*turn+.38)+.13*sin(7*angle-v*.7)
    detail=cos(4*turn-1.8*r)+.21*sin(11*angle+.71*v)
    edge=min(1,r*6)
    blue=mix(deep,0x05214e,max(0,(r-.4)*1.5))
    water=mix(blue,pale,.075+.11*detail+.094*sin(8*angle+v*.9))
    if wave>.41:water=mix(water,pale,.74)
    if wave>.76 or (wave<-.84 and detail>.31):water=mix(foam,0xffffff,.70)
    if 5<=v<9 and sin(3*angle+v*.91)>.26:water=0xf6fffd
    return mix(0x6bcfeb,water,edge)

def build():
    data=bytearray()
    for paint in (basalt,plant,crown,treeline,vortex):
        for v in range(32):
            for u in range(64):
                ink=paint(u,v)
                if ink is None:
                    # Avoid black fringes where a filtered leaf meets air.
                    data+=pack('>H',0x444c if paint in (plant,treeline) else 0)
                else:
                    r,g,b=rgb(ink)
                    data+=pack('>H',((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|1)
    return bytes(data)

if __name__=='__main__':TARGET.write_bytes(build())
