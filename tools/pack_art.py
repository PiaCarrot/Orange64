"""Pack IslandWalker metatiles into 4 KiB N64 texture pages, RGBA5551."""
from tiles import pixel, art, color
from coast import sample
import random
from math import sin,cos,tau,atan2

random.seed(49)
pages=[]
def page():
    pages.append([[(255,255,255)]*64 for _ in range(32)])

def paste(block,left,top,w=32,h=32,s=0,t=0,amount=1):
    for y in range(h):
        for x in range(w):
            p=pixel(block,x+s,y+t)
            base = pixel(block,0,0)
            pages[-1][y+top][x+left]=tuple(round(c*amount+d*(1-amount)) for c,d in zip(p,base))

# Tile 0-7. Path and grass are the very light day palette in the original.
page()
for i,b in enumerate([4,9,8,0x29,0x10,0x3c,7,5]):
    paste(b, i%4*16,i//4*16,16,16,amount=(.43 if i==4 else .65 if i==6 else .36 if i==0 else 1))
for y,row in enumerate(pages[0]):
    for x,c in enumerate(row):
        k=y//16*4+x//16
        if k==0:
            t=.57+.29*sample("grass",x*2,y*2)+.069*sin(y)
            row[x]=tuple(round(a*t+b*(1-t)) for a,b in zip(c,(68,145,52)))
            continue
        if k==7: row[x]=pixel(5,x%16,y%16)
        if k in (0,1,2):
            if k==2:
                c=tuple(int(.6*a+.4*b) for a,b in zip(c,(255,213,132)))
            if k==1 and max(c)<200: c=(200,191,145)
            strength=random.choice([.94,1,1,1,.99,.97,.96])
            row[x]=tuple(int(a*strength) for a in c)
# The right half of the old metatile page is free after the field moved
# to streamed terrain. Keep a single beach tile beside the arena turf.
# Bring the handheld sand and the coast's value pattern close enough in
# tone that the alternating repeats disappear from a low battle camera.
for y in range(32):
    for x in range(32):
        value=sample("sand",x,y)-.5
        grain=sample("grain",x,y)-.5
        c=pixel(8,x,y)
        pages[0][y][x+32]=tuple(max(0,min(255,round(.10*s+.90*b+18*value+10*grain)))
                                   for s,b in zip(c,(251,221,167)))

# 1-5. Split the actual facade inks into material pages. The models cut
# apertures for the windows and doorway. No window is painted on the siding.
def mingle(a,b,t):
    return tuple(round(x+(y-x)*t) for x,y in zip(a,b))
def lit(c,t):
    return tuple(min(255,round(x*t)) for x in c)
plaster=color(0)
for i in range(5): page()
# Palm strips are tied in four courses. Stagger the bunches, leaf ends and
# pitch of the highlights. Only the lowest fringe is alpha tested. All of
# this relief costs the same two roof pages as the old repeated tile art.
reeds=random.Random(81253)
def thatch(dst,red):
    mid=mingle(color(25),(199,48,68),.38) if red else mingle(color(21),(252,175,47),.48)
    shade=mingle(color(26),(87,27,48),.55) if red else mingle(color(22),(110,53,25),.68)
    sun=(255,118,100) if red else (255,230,131)
    base=pages[dst]
    for row in base:
        row[:]=[None]*len(row)
    for course in range(4,-1,-1):
        x=-reeds.randrange(5)
        while x<64:
            n=reeds.randrange(4,8)
            end=(5,10,16,22,29)[course]+reeds.choice([-1,0,0,1])
            end=min(31,end)
            strength=reeds.uniform(.85,1.06)
            for i in range(n):
                if not 0<=x+i<64: continue
                drop=min(31,end+reeds.choice([-1,0,1])) if i else end-1
                glint=reeds.uniform(.56,.97)
                if i==0: glint=.42
                if i==1: glint=1.16
                blade=mingle(mid,sun,max(0,glint-.68)*.94)
                blade=mingle(shade,blade,glint*.88)
                for y in range(max(0,drop-11),drop+1):
                    k=drop-y
                    f=(.64 if k==0 else 1.10 if k==1 else 1.02 if k==2 else .94 if k<5 else .73)
                    if y>=25: f*=1-(y-25)*.048
                    base[y][x+i]=lit(blade,strength*f*reeds.uniform(.95,1.05))
            x+=n
    # The crown uses its own bindings, with the source roof's plum shadows.
    for x in range(64):
        for y in range(3):
            cord=(x+y//2)%10
            base[y][x]=lit(mingle(shade,mid,.74 if y else .51),
                           .53 if cord==0 else 1.45 if cord==1 else 1.12)
    assert not any(p is None for row in base[:26] for p in row)
thatch(4,True)
thatch(5,False)
for y in range(32):
    for x in range(64):
        # Interlaced panels. Reuse the ochre pattern in the original 87
        # block as one side of the weave, and the warm cream as the other.
        p=pixel(0x87,8+x%16,y%8)
        diagonal=(x+y)%8
        reed=1 if ((x//2+y//2)%2)==0 else -1
        c=mingle((255,246,204),p,.22 if p==plaster else .37)
        f=.969+.034*reed+.014*sin(x*.79)+.015*cos(y*.41)
        if diagonal==0:f*=.88
        if y in (2,29):f*=.81
        if y<3: f*=.83
        if x>=56:
            # Bound corner posts. Three wraps, dark on the underside.
            c=mingle((90,42,32),(239,178,81),.7+.27*sin((x-56)*.75))
            f=.82+.11*cos((x-56)*1.16)
            if y in (3,4,5,24,25,26):
                c=(238,189,99) if (x+y*3)%4 else (167,100,49)
                f=1
            if y in (6,27):f=.41
        pages[1][y][x]=lit(c,f)
        # Eight repeating sets of slats directly from the middle lab block.
        p=pixel(0x8d,x%32,8+y%8)
        pages[2][y][x]=mingle(p,(247,191,106),.39)
        # Hardware and joinery. Reserve separate wells for the double
        # window, the single door light and the lab's shaded entrance.
        if x<16:
            c=mingle((198,128,43),(143,78,32),y/32)
            if x in (0,15) or y in (0,31): c=(85,45,34)
            elif x in (1,14) or y in (1,30): c=(242,176,61)
            elif x in (3,12) or y in (5,26): c=(127,73,23)
            elif x in (4,11) or y in (6,25): c=(226,147,43)
            if x in (12,13) and y in (8,9,10,11): c=(85,49,27) if y==11 or x==13 else (255,231,115)
        elif x<32:
            u=x-16
            if y<24:
                v=y%12
                c=mingle((246,198,46),(255,255,193),v/11)
                if 2<=v<=9 and (u+v//2)%8 in (4,5,6): c=(239,255,211)
                if u in (0,15) or v in (0,11) or y<12 and u in (7,8): c=(72,42,35)
                elif v==1: c=(200,133,39)
                elif v==10: c=(255,229,89)
            else:
                c=mingle((50,30,32),(93,56,43),(y-24)/8)
                if u in (0,15): c=(53,24,29)
        elif y<16:
            # Painted timber, including a thin sunlit bevel.
            c=mingle((251,188,80),(153,76,27),y/16)
            if y in (0,3,14,15): c=(96,49,36)
            if y==4: c=(255,219,108)
            c=lit(c,.98+.054*sin(x*.47+y*.51))
        else:
            p=pixel(0x80,9+(x-32)%20,5+(y-16))
            c=mingle(p,(244,176,71),.37)
        pages[3][y][x]=c
page()
paste(0x61,0,0);paste(0x3c,32,0)
# A little end grain along the original boards, with the yellow softened.
for y,row in enumerate(pages[-1]):
    for x in range(32,64):
        t=.12+.32*sample("grain",y,x)
        row[x]=tuple(round(a*(1-t)+b*t) for a,b in zip(row[x],(209,143,75)))
page()
# Feathered leaflets use the three green inks of the original palm.
for y,row in enumerate(pages[-1]):
    for x in range(32):
        band=(x+abs(y-15)*.56)%5
        c=color(8 if band>4 else 9 if y<16 else 10)
        if abs(y-15)<1: c=color(8)
        row[x]=c
        row[x+32]=[(94,58,41),(157,83,46),(203,132,66),(174,105,54),(178,103,52)][int((y+1.7*(x/16-1)**2)%5)]
# 8. The sign in block 4b is a complete sprite, with a post and ground.
# Keep its inks. Give the actual plank, its reverse, and the upright their
# own grain so no view of the model contains a second picture of a sign.
page()
dark,oak,honey,cream=sorted({pixel(0x4b,x,y) for y in range(16,32) for x in range(16,32)})
wood=mingle(honey,(248,163,78),.76)
ink=mingle(dark,(70,32,22),.63)
cut=mingle(cream,(255,204,116),.82)
for y,row in enumerate(pages[8]):
    for x in range(64):
        post=x>=48
        u,v=(y,x-48) if post else (x,y)
        grain=.49+.28*sin(v*1.7+.73*sin(.25*u+v*.075))+.24*sample("grain",u,v)
        c=mingle(wood,cut,.24+.35*grain)
        if post:
            c=mingle(mingle(oak,(115,54,35),.8),wood,.21+.39*grain)
            if v in (1,14):c=mingle(c,cut,.62)
            if v in (0,15):c=ink
        elif y<21:
            # A single golden board with a worn edge and a bevel. Two
            # recessed lines follow the rhythm of the tiny source marks.
            if y in (0,20) or x in (0,45):c=ink
            elif y==1 or x==1:c=cut
            elif y==19 or x==44:c=mingle(wood,ink,.62)
            elif y==18 or x==43:c=wood
            elif 6<=x<=39:
                for start,end,line in ((7,15,6),(18,22,6),(25,38,6),
                                       (7,11,12),(14,22,12),(25,33,12)):
                    if start<=x<=end:
                        if y==line+2:c=cut
                        if y in (line,line+1):c=ink
            # One forged pin at either end.
            if x in (3,4,41,42) and 9<=y<=11:
                c=(255,225,154) if y==9 else (65,47,45)
        else:
            c=mingle(wood,ink,.31-.26*grain)
            if y==22:c=cut
            if y==31:c=mingle(ink,wood,.29)
        row[x]=c

# Transparent outer grass pixels on the original palm and shrub.
page()
for i in range(2):
    for y in range(32):
        for x in range(32):
            rgb=pixel(i+1,x,y)
            pages[-1][y][x+32*i]=None if rgb==color(8) and (x<6 or x>25 or y<5 or y>25) else rgb

# A continuous wave pattern for the ocean. The broad strokes use the
# moving water tile, with a second swell perpendicular to its diagonal.
page()
for y,row in enumerate(pages[-1]):
    for x in range(64):
        a=x/64*tau
        b=y/32*tau
        s=sin(b*3+a*2+.74*sin(a*2-b))+.32*cos(b*4-a*2)
        u=int(x+3.2*sin(b))%32
        v=int(y+2.54*cos(a))%32
        ink=pixel(0x10,u,v)
        k=max(0,s-.39)*.34+(.27 if ink==color(12) else .159 if ink==color(13) else 0)
        caustic=sample("foam",x+1.6*sin(b),y+2.1*sin(a))
        ridge=sample("wave",u,v)
        k=min(1,.77*k+.604*caustic+.137*ridge)
        row[x]=tuple(round(c+(255-c)*k) for c in (138,207,241))


# 11. Two rolling banks of clouds. Masks are cut from a few irregular arcs.
def blend(a,b,k):
    return tuple(round(j+(i-j)*max(0,min(1,k))) for j,i in zip(a,b))

def brighten(c,t):
    return tuple(round(min(255,v*t)) for v in c)

page()
for y,row in enumerate(pages[-1]):
    for x in range(64):
        u=x/64
        v=y/32
        r=2*sin(x*.8+y*.77)+sin(y*2.8-x*.3)
        heights=[]
        for a,b,w,h in [(9,23,8,3),(17,21,9,6),(21,17,6,8),
                         (29,14,9,12),(37,14,6,7),(43,19,7,8),(51,21,6,4),(55,24,8,2)]:
            if abs(x-a)>w:continue
            heights.append(b-h*(1-((x-a)/w)**2)**.5)
        top=min(heights or [36])
        if y<top+.25*r or y>26-.004*(x-32)**2+.25*r:
            row[x]=None
            continue
        k=min((y-top)/14+.42*v,max(0,(y-11)/14+.42*sin(x*.21+y*.1)))
        c=blend((255,255,243),(183,219,244),k)
        if y-top<2.2: c=(255,255,248)
        if y>22.4+1.4*sin(x*.23)+r*.29:c=blend(c,(182,214,239),.71)
        row[x]=c

# 12. Palm canopy cutouts, shaded across the central rib. The colors come
# from the greens of Valencia's original palm and its daytime sky palette.
page()
for y,row in enumerate(pages[-1]):
    t=(y+.2)/32
    for i in range(2):
        for x in range(32):
            u=(x-15.5)/15.5
            v=abs(u)
            width=(1-(2*t-1)**2)**.63 * (.88+.16*(1-t))
            if t<.2: width=max(width,.29)
            if t>.81:width*=1-(t-.81)*1.7
            band=(y-v*4.1+(1 if u>0 else .1))%5.35
            cleft=(band<.66 and v>width*.48) or (band>4.7 and v>width*.76)
            pos=i*32+x
            if v>width or cleft:
                row[pos]=None
                continue
            tone=.33+.38*(u<0)+.084*band-.21*v-.21*t
            c=blend(blend(color(10),(15,96,60),.63),blend(color(8),(137,225,83),.65),tone)
            if v<.06: c=(177,222,84)
            row[pos]=brighten(c,.89 if i else 1.02)
# Replace the bark stripes with broad sunlit rings of tan and rosewood.
for y in range(32):
    for x in range(32):
        level=(y+2.5*((x-16)/16)**2+.33*sin(x))%10.65
        c=blend((126,66,43),(213,151,85),level/13+.12)
        if level<1.55: c=(109,65,46)
        if 1.55<=level<2.45:c=(246,183,102)
        pages[7][y][x+32]=brighten(c,.92+.06*sin(1.7*x)+random.random()*.081)

# 13. Layered tall grass and the scarlet and rose flowers of metatile 05.
page()
for y in range(32):
    for x in range(64):pages[-1][y][x]=None
def blade(ox,oy,x,y,w,tip,root):
    for i in range(oy-y+1):
        t=i/max(1,oy-y)
        xc=ox+(x-ox)*t*t
        spread=(1.0-t*.86)*w
        for j in range(max(0,int(xc-spread)),min(64,int(xc+spread)+1)):
            pages[-1][oy-i][j]=brighten(blend(root,tip,t),.83 if j<xc else 1.)
# Put several overlapping fans on the same quad. A separate seed keeps
# the flowers and all subsequent pages byte-for-byte stable.
tufts=random.Random(490)
for k in range(18):
    x=tufts.randint(2,29)
    blade(x,31,max(1,min(30,x+tufts.randint(-8,8))),tufts.randint(2,16),
          tufts.uniform(1.7,3.3),tufts.choice(((132,200,58),(87,161,47),(147,202,59))),(35,103,40))
for i in range(20):
    x=random.randint(4,27)
    blade(x,31,max(0,min(x+random.randint(-9,9),31)),random.randint(1,19),
          random.random()*1.54+1,blend(color(8),color(9),random.random()),(62,138,57))
# A handful of bright creased tips among the darker root fans.
for k in range(8):
    x=3+k*3
    blade(x,31,max(1,min(30,x+tufts.randint(-6,6))),tufts.randint(6,20),
          tufts.uniform(1.4,2.4),tufts.choice(((165,220,54),(153,206,55),(119,197,53))),(47,116,40))
# Break up the lower contour and let the painted field show through.
# Keep the pattern deterministic without altering the flower palette.
for x in range(32):
    depth=(x*59 ^ (x+11)*87 ^ x*x*11) % 4
    for y in range(32-depth,32):
        pages[-1][y][x]=None
for i,(x,y) in enumerate(((39,18),(46,7),(55,13),(51,23))):
    for j in (-1,1):blade(x,31,x+j*6,min(23,y+11),2,(135,204,64),(35,104,48))
    blade(x,31,x,y,1.19,(125,195,62),(49,104,52))
    for v in range(-5,6):
        for u in range(-5,6):
            if (u*u+v*v)>20+5*sin(5*atan2(v,u)):continue
            c=color(6 if i%2 else 5)
            c=blend(c,(255,223,142),.29 if v<-1 else .04)
            if u*u+v*v<6:c=color(17)
            pages[-1][y+v][x+u]=c

# 14. Coastal sandstone with dark seams made from the source rock pattern.
page()
for y,row in enumerate(pages[-1]):
    for x in range(64):
        t=(y+1.73*sin(x*.11)+.53*sin(x*.51)+.22*cos(x*1.21))
        k=.093*sin(.7*x+.1*t)+.09*cos(t*.92)+.2*(1-y/32)
        base=pixel(0x61,x%32,y%32)
        n=(sum(base)/765-.42)*.46
        f=(t+1.2*sin(x*.34))%11
        k+=.14 if f<1.75 else -.206 if f>10 else .021
        c=blend((93,67,74),(230,170,102),.34+k+n+random.random()*.1)
        tones=sample("stone",x,y)
        c=blend(c,blend((120,71,54),(252,202,139),tones),.51)
        if y<10:
            lip=sample("lip",x,y)
            c=blend(c,blend((67,123,53),(186,217,74),.12+.82*sample("grass",x,y)),(lip-.296)*4)
        row[x]=c

# 15. The laboratory's burgundy and ivory awning. Source 8c/8d/8e.
# Broad vertical stripes with a shadow under the lip. No view-dependent
# billboard version of the door or windows is needed.
page()
for y,row in enumerate(pages[-1]):
    for x in range(64):
        ink=(255,255,218) if x//8%2 else mingle(color(25),(207,33,77),.42)
        fold=.9+.1*sin((x%8+.5)*.393)
        row[x]=lit(ink,fold*(1 if y<20 else .88 if y<29 else .68))

def pack(c):
    if c is None: return 0
    r,g,b=c
    return ((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|1

with (art/'island.rgba16').open('wb') as out:
    for i,p in enumerate(pages):
        # Color the gutters of cutouts. Bilinear RDP samples can reach the
        # transparent neighbor, and black would leave a soot-colored fringe.
        bleed={4:(104,28,53),5:(146,83,31),11:(187,220,245)}.get(i,(81,137,54))
        for row in p:
            for c in row:
                word=pack(c) if c is not None else pack(bleed)&~1
                out.write(word.to_bytes(2,'big'))
