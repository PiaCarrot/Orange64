"""The outdoor towns share one 64x32 CI8 page on the ledge pass.

The fence's two rails fit a single quadrant. Trim, uprights, flowers,
fruit and the striped stall roof use the same page and alpha threshold.
The 2 KiB of pixels plus the 512-byte TLUT fit ordinary indexed TMEM.
"""
from pathlib import Path
import argparse

ROOT=Path(__file__).resolve().parents[1]

def paint():
    image=[[0]*64 for _ in range(32)]
    def pixel(x,y,c):
        if c:image[y][x]=c
    def rect(l,t,r,b,c):
        for y in range(t,b):
            for x in range(l,r):pixel(x,y,c)
    # Whitewashed rails worn back to the warm heartwood in a few spots.
    for v in [0,10]:
        rows=(0xfff5c9,0xffe9ad,0xf8d297,0xf5c990,0xb17a47,0x754137)
        for j,c in enumerate(rows):rect(0,v+j,32,v+j+1,c)
        for a,b,j,c in [(4,10,3,0xf3b868),(1,4,1,0xfff8d7),(12,16,2,0xffdea2),
                          (23,29,2,0xf6ca82),(17,19,3,0xe7b670),(27,32,1,0xfff3c9)]:
            rect(a,v+j,b,v+j+1,c)
        for x in (2,28):
            rect(x,v+1,x+2,v+4,0x975938)
            pixel(x,v+1,0xffd55d)
            pixel(x,v+2,0xecaa48)
    # Hardwood upright with a sunlit cap and two dark bindings.
    post=(0x88482e,0xc78142,0xeaae54,0xf1bd68,0xe8a758,0xd98c46,0xb76d3e,0x793b2e)
    for i,c in enumerate(post):rect(32+i,0,33+i,16,c)
    rect(32,0,40,2,0xffecaa)
    rect(32,2,40,3,0xe3aa5f)
    for v in (3,11):
        rect(32,v,40,v+2,0x603433)
        rect(33,v,39,v+1,0xae6b43)
        rect(35,v,37,v+1,0xf9be61)
    # Glazed trough around a darker planting bed. A repeating lozenge
    # is based on the band around the woven hut's ridge.
    for j,c in enumerate((0xffefd0,0xfce7b6,0xf1cd96,0xb87551,0x8d4635,
                          0xf9d8a9,0xfae1b8,0xffe8bc,0xe4bf91,0xffe8bc,0xfae1b8,
                          0xf9d8a9,0xb76e4e,0xedbd80,0xbb7453,0x783f38)):
        rect(40,j,64,j+1,c)
    for i in [43,51]:
        for y in range(-3,4):
            for x in range(-3,4):
                d=abs(x)+abs(y)
                if d<=3:pixel(i+x,8+y,(0xffde78,0xf6a850,0xb46149,0xc27950)[d])
    # Paired banks of heliconia and frangipani seen across a low wall.
    # The upper leaf tips and lower ragged edge stay transparent.
    dark=0x165347
    leaves=(0x24633e,0x357939,0x499232,0x6fb636,0xa5d248,0xcce35b)
    for i in range(32):
        v=17+(i*37%23)//4
        for y in range(v,32):
            pixel(i,y,dark if y>27 else leaves[(i+y)%2])
    def leaf(x,y,d,h,c):
        for j in range(h):
            u=x+(d*j)//h
            r=min(2,1+j*4//h,2*(h-j)//h+1)
            for n in range(-r,r+1):
                v=u+n
                if v<0 or v>=32 or y-j<16:continue
                if j==h-1 and n:continue
                pixel(v,y-j,leaves[max(0,min(5,c+int(n<=0)+int(n==0)+j*2//h-1))])
    for i in range(16):
        leaf(1+2*i,28-((i*3)%4),5-(i*13)%11,6+(i*37)%6,2+i%3)
    for i in range(13):
        leaf(2+i*5//2,31,4-(i*7)%9,4+(i*31)%4,1+i%3)
    for x,y,p in ((3,22,0),(8,19,1),(13,24,0),(6,26,1),(19,23,2),(24,20,2),(28,24,1),(22,27,2)):
        light,mid,deep=((0xfff7d3,0xfef9df,0xffb76a),(0xffef74,0xffb834,0xe46e30),
                        (0xffaa8b,0xfa5955,0xc51f3e))[p]
        for i,j in [(-1,-1),(1,-1),(-1,1),(1,1),(0,-2),(-2,0),(2,0),(0,2)]:
            pixel(x+i,y+j,light if j<0 else mid if j==0 else deep)
        for i,j in [(-1,0),(1,0),(0,1),(0,-1)]:pixel(x+i,y+j,mid)
        pixel(x,y,0xffdf57)
    # Four alternating awning stripes, with a short scalloped valance.
    for i in range(4):
        for j in range(4):
            u=32+4*i+j
            c=((0xf4d09e,0xffecbe,0xffe8b0,0xe6bb87) if i&1 else
               (0xa72946,0xe43a50,0xf0514b,0xca2b43))[j]
            rect(u,16,u+1,30+int(j in (1,2)),c)
            pixel(u,17,0xffebba if i&1 else 0xf5785f)
            pixel(u,26,0xc09271 if i&1 else 0xa92742)
            pixel(u,27,0xfff1b6 if i&1 else 0xfd7b65)
    # Vitamin jar, repellent and incense. Their caps and gem facets
    # sample only the bright two rows at the top of the same swatch.
    for i, shade in enumerate((0x676477,0xbbb8c9,0xfff9ff,0xd9d9e0,
                               0xe6e5f2,0xc8c8dc,0x9e9aad,0x545263)):
        rect(56+i,0,57+i,16,shade)
    rect(57,0,63,2,0xffffff)
    rect(56,2,64,4,0x534954)
    rect(57,4,63,5,0x93909c)
    rect(57,7,63,13,0xfffbf3)
    rect(58,9,62,11,0x8b748d)
    rect(59,8,61,12,0x766578)
    rect(56,15,64,16,0x453c49)
    # Neutral fruit highlights take the exact dyes from Sunburst's
    # quadrant palette. Close-packed rows leave the crate rim visible.
    rect(48,16,64,32,0x986953)
    rect(49,17,63,31,0xffdeae)
    rect(50,18,62,30,0x543c38)
    for i in range(3):
        for j in range(3):
            x=51+4*i;y=19+4*j
            rect(x-1,y,x+3,y+2,0x9a747a)
            rect(x,y-1,x+2,y+3,0xcca59c)
            rect(x,y,x+2,y+2,0xffeeea)
            pixel(x,y,0xffffff)
            pixel(x+1,y-1,0xe5f2af)
            pixel(x+2,y-1,0x779542)
    return image

def pinkan(image):
    # The reserve has no fabric awnings or produce stalls. Use that part
    # of the town sheet for low, windblown grass with a few fallen petals.
    colors=(0x446d37,0x56872e,0x709939,0x81b440,0x97c84e,0xb2cf57,0xc9df62)
    def patch(x,y,c):
        image[16+y%16][32+x%32]=c
    for y in range(16):
        for x in range(32):
            d=(x+2*y+((x*11+y*13)^(x*y*3))//4)%7
            patch(x,y,colors[2+(d>1)+(d>4)])
    for n in range(43):
        x=(n*19+n*n*2)%32
        y=(n*31+(n*n)//3)%16
        v=1+(x+y)%3
        patch(x,y,colors[v-1])
        patch(x+1,y-1,colors[v+2])
        patch(x+1,y-2,colors[v+3])
        if n%3:patch(x-1,y-1,colors[v+1])
    for x,y in ((3,6),(11,9),(5,5),(24,12),(8,14)):
        patch(x,y,0xe0719a)
        patch(x+1,y-1,0xffbec8)


def make():
    palette=[0]
    def encode(image):
        out=[]
        for row in image:
            for c in row:
                w=((c>>8)&0xf800)|((c>>5)&0x7c0)|((c>>2)&0x3e)|int(c!=0)
                if w not in palette:palette.append(w)
                out.append(palette.index(w))
        return out
    image=paint()
    pixels=encode(image)
    pinkan(image)
    reserve=encode(image)
    assert len(palette)<=256 and len(pixels)==2048
    palette.extend([0]*(256-len(palette)))
    lines=['// Generated by tools/town_art.py. CI8 with a shared RGBA16 palette.']
    for name,num,vals in [('yard_color',16,palette),('yard_texels',8,pixels),('yard_reserve',8,reserve)]:
        lines.append(f'static const uint{num}_t {name}[{len(vals)}] __attribute__((aligned(16)))={{')
        for i in range(0,len(vals),16):
            lines.append('    '+''.join(f'0x{x:0{num//4}x},' for x in vals[i:i+16]))
        lines.append('};')
    return '\n'.join(lines)+'\n'


def yards(bank,board,terrain,blocks,x,z):
    """Bake the threshold stones, rail shadows and pen wear in-world.

    All work happens on small patches of the existing source grid. Keep
    the palette, terrain samples, shore cutoffs and sector IDs unchanged.
    """
    import re
    import numpy as np
    source=(ROOT/'src/shore_data.inc').read_text(encoding='utf8')
    homes=source.split(f'static const Building coast_homes_{bank}[]={{')[1].split('};')[0]

    def patch(l,t,r,b):
        i,j=np.searchsorted(x[0],(l,r))
        m,n=np.searchsorted(z[:,0],(t,b))
        return board[m:n,i:j],x[m:n,i:j],z[m:n,i:j]
    def tint(q,dark):
        # Preserve palette families when shading the sand, turf and paving.
        for low,high,strength in ((1,64,1),(65,96,.57),(97,144,.91),(145,192,.85),(193,224,.68)):
            a=(q>=low)&(q<=high)
            q[a]=np.maximum(low,q[a].astype('i2')-np.rint(dark[a]*strength))
    def trail(t):
        return 97+np.rint(47*np.clip(t,0,1)).astype('u1')
    def soil(t):
        return 193+np.rint(31*np.clip(t,0,1)).astype('u1')
    def edge(u,v,w,h,c):
        return np.hypot(np.maximum(abs(u)-w+c,0),np.maximum(abs(v)-h+c,0))-c
    def terrace(l,t,r,b,trim=0):
        # Staggered sandstone blocks with a slim, inset clay edging. Joints
        # are sub-tile detail, including across the CI8 filter gutter.
        q,u,v=patch(l-.25,t-.25,r+.25,b+.25)
        d=edge(u-(l+r)*.5,v-(t+b)*.5,(r-l)*.5,(b-t)*.5,.536)
        u0=(u-l)*.761
        v0=(v-t)*1.124
        uk=u0+.5*(np.floor(v0)%2)
        tile=np.floor(uk)*12.23+np.floor(v0)*5.481
        light=.618+.036*np.sin(tile)+.014*np.cos(7.52*u+4.47*v)
        light+=.022*np.sin(u*10.67+np.cos(v*7.38))
        light+=.018*np.cos(v*31-5*u)
        light-=.174*((v0%1<.088)|(uk%1<.049))
        light+=.057*((v0%1>.925)|(uk%1>.947))
        alpha=(q!=0)&(q<225)&(d<=0)
        if trim:
            rim=(d>-.18)&(d<=0)
            light=np.where(rim,.36+.09*(d<-.06)+.036*np.cos(u*7.3+v*4.3),light)
            light=np.where((d<-.18)&(d>-.265),.784,light)
        q[alpha]=trail(light[alpha])

    # Mikan's two adjoining public services share a small tiled square.
    if bank==3:
        terrace(107.8,65.56,128.24,71.86,1)
    for data in re.findall(r'\{(\d+),(\d+),(\d+),(\d+),(\d+),([A-Z_]+)_STYLE\}',homes):
        x0,z0,w,h,at=map(int,data[:5])
        style=data[5]
        f=z0+h
        if style in ('GYM','EW_GATE','NS_GATE','CAVE'):continue
        shop=style in ('CENTER','MART')
        barn=style=='BARN'
        if barn:
            terrace(x0+w-.1,z0+1,x0+w+2.56,f-.94,1)
            continue
        # The source blocks extend one unit to the left and, for homes,
        # one to the right. Cover those blocked corners, not the roadway.
        l=x0-1
        r=x0+w+int(w%2==0)
        if shop:
            if bank!=3 or f>100:terrace(l-.084,f-.64,r+.129,f+2.697,1)
        else:
            terrace(l-.066,f-.104,r+.101,f+1.681)
            terrace(x0+at-1.173,f-.272,x0+at+1.173,f+2.319,1)
        q,u,v=patch(l-1,f-1,r+1,f+2.13)
        left=edge(u-(l+1.131),v-f-.769,.946,.655,.207)
        right=edge(u-(r-1.92),v-f-.814,1.895,.661,.258)
        ripple=.025*np.sin(u*12+v*8)
        shade=14*np.clip(.72-2.04*(np.minimum(left,right)+ripple),0,1)
        shade+=10*np.clip((f+.86-v)*1.11,0,1)*((u>l+.69)&(u<r))
        tint(q,shade)
    if bank in (1,3):
        # Market awning and crates rest on the same worn paving.
        l,t=(68,136) if bank==1 else (112,52)
        r=l+(6 if bank==1 else 4)
        terrace(l-.22,t-.12,r+.18,t+4.964)
        q,u,v=patch(l-.5,t-.4,r+.961,t+5.23)
        d=edge(u-l-2.3,v-t-2.35,2.06,2.083,.285)
        if bank==1:
            d=np.minimum(d,edge(u-r+1.07,v-t-2.233,.92,1.957,.216))
        tint(q,17*np.clip(.84-d*1.57,0,1))

    # Fence lines cast a short diagonal shadow. The posts are worn down
    # to brown dirt. No extra transparent decals or runtime geometry.
    rail=[0x3d,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x4c,0x4d,0x4e,0xb4,0xb8]
    if bank==3:rail.extend((0x5b,0x6b,0x73))
    ids=np.isin(blocks,rail)&(terrain==ord('#'))
    for j,i in zip(*np.where(ids[::2,::2])):
        a=2*i+1;b=2*j+1
        q,u,v=patch(a-1.3,b-1.3,a+2.93,b+2.93)
        d=np.hypot(u-a,v-b)
        x0=u-a-.368;z0=v-b-.276
        shade=np.maximum(17*np.clip((.626-d)*2.46,0,1),
                         9*np.clip((.559-np.hypot(x0,z0))*3.28,0,1))
        if ids[b-1,a+1]:
            shade=np.maximum(shade,11*np.clip((.229-abs(z0))*7,0,1)*((x0>=0)&(x0<2)))
        if ids[b+1,a-1]:
            shade=np.maximum(shade,11*np.clip((.229-abs(x0))*7,0,1)*((z0>=0)&(z0<2)))
        tint(q,shade)

    if bank==3:
        # Flattened grass and a broken strip of earth near the barn and
        # troughs distinguish the pens from the shaded paths outside.
        for left,right,back in ((65,71,37),(81,87,41)):
            q,u,v=patch(left,back,right,56.0)
            bend=1.09*np.sin(v*.467+left)
            off=u-(left+right)*.5-bend
            scuff=.12*np.sin(u*12.48+v*4.71)+.16*np.sin(v*2.25+u*6.24)
            d=np.abs(off)+scuff
            k=np.clip((1.58-d)*.87,0,1)*np.clip((v-back-1)*.74,0,1)*np.clip((56-v)*.737,0,1)
            grass=(q>=1)&(q<=64)
            q[grass]=np.minimum(64,q[grass]+np.rint(10*k[grass]))
            # Two gently wandering trails of small cloven tracks.
            for step in range(8):
                dv=v-(back+3.4+step*1.36)
                du=off+.26*(-1 if step&1 else 1)+.086*np.cos(step*2.56+left)
                footprint=np.hypot(abs(du)-.074+.027*np.sin(v*18),dv*.551)
                dust=(footprint<.063)&grass&(k>.25)
                q[dust]=soil(.522+.066*np.sin(20*v[dust]))
        q,u,v=patch(117.31,69.95,120.19,72.29)
        tint(q,14*np.clip((.51-np.hypot(u-119.04,v-71.11))*3,0,1))
    if bank in (3,4):
        # Dark waterline around boulders in the springs. Keep the water
        # mesh and all transparent texels completely intact.
        rock=((blocks==0xd4)|(blocks==0xdf))&(terrain==ord('#'))
        for j,i in zip(*np.where(rock[::2,::2])):
            q,u,v=patch(2*i-.2,2*j-.2,2*i+2.2,2*j+2.2)
            d=np.hypot(u-2*i-1,v-2*j-1)
            rim=(q>0)&(q<225)&(d<1.32)
            q[rim]=soil(.34+.065*np.cos(v[rim]*7+u[rim]*13))

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--check',action='store_true')
    args=p.parse_args()
    path=ROOT/'src/town_art.inc'
    result=make()
    if args.check:
        assert result==path.read_text(encoding='ascii'),"Regenerate with tools/town_art.py"
    else:
        path.write_bytes(result.encode('ascii'))
