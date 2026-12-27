"""Three IslandWalker evolutions posed on the supplied regional families."""
from __future__ import annotations

from argparse import ArgumentParser
from math import cos, sin, pi
from pathlib import Path
from struct import pack

import numpy as np
from PIL import Image

import stadium_models as sm
from region_models import Region, cartridge, hold_shape, ramp

PRIMARY=(402,406,411)


def reindeer(r):
    white=ramp('f5f2ef','eaffda')
    fur=ramp('cec8d5','aadd62')
    shade=ramp('968e9e','85b640')
    horn=ramp('efd18b','ffdf91')
    ring=ramp('e9ba6c','ebc65e')
    hooves=ramp('684638','674735')
    r.paint(0,fur)
    r.paint((1,3),white)
    r.paint(2,fur,lambda a,b,c:a>b+9)
    r.paint(5,fur,lambda a,b,c:(a>b+14)&(a>70))
    r.paint(9,'784235')
    r.paint(12,hooves)
    r.change(lambda k,t,p:None if k in (10,11) else t)
    def fleece(j,p):
        x,y,z=p
        if j in (1,8):return (x*1.28,y,z)
        if j in (2,3,9,14,30,31):
            s=np.sign(x)
            base=(x-s*6)
            return (x+base*.3,y,z)
        if j==37:return ((x-5)*1.22+5,y,z)
    r.deform(fleece)
    # Both open, rectilinear antlers are modeled around a suspended
    # psychic orb. The wide front view also exposes both orbs at a glance.
    for s in (-1,1):
        def branch(points,radii):
            r.tube(20,[(s*x,y,z)for x,y,z in points],radii,horn,5,
                   divisions=lambda seg,j:ring if j in (1,2)else horn)
        branch([(4,72,17),(8,79,17),(8,95,16),(9,104,15)],[1.3,1.7,1.7,1.3])
        branch([(7,79,17),(21,80,15),(22,94,14),(24,103,14)],[1.8,2,1.95,1.35])
        branch([(21,88,15),(27,88,14),(31,90,14)],[1.7,1.65,.5])
        branch([(21,96,14),(29,96,13),(31,98,13)],[1.8,1.6,.4])
        branch([(9,94,16),(17,95,15),(23,95,14)],[1.65,1.65,1.5])
        branch([(8,101,15),(12,103,14),(15,105,14)],[1.5,1.45,.5])
        r.ball(20,(14.8*s,86.9,15.5),(4.9,5,4.8),'32223d',7,4)
        r.ball(20,(14.8*s-1.7,89,19.6),(1.15,1.15,.7),'bda4dc',4,2)
        # Flared white ruff running continuously from the throat to the chest.
        r.tube(20,[(3*s,61,19),(6*s,55,23),(7*s,47,23),(4*s,39,24)],
               [3.5,6.4,5.8,0],white,6)
        r.spike(20,(8*s,54,22),(15*s,49,25),4.5,white,5)
        r.spike(20,(7*s,50,23),(13*s,42,28),5.2,white,5)
        r.spike(20,(4*s,44,28),(7*s,35,33),4.4,white,5)
    r.tube(20,[(0,57,24),(0,52,26),(0,45,28),(0,40,30),(0,34,36)],
           [4,7.5,9,6,0],white,7)
    r.ball(19,(0,49,17),(10,13,9),white,7,4)
    for j,x,z in ((4,-6.9,-19.8),(32,6.7,-24.6),(10,-7.1,14.5),(15,7.1,14.5)):
        r.tube(j,[(x,15,z),(x,11,z),(x,6,z),(x,4,z)],
               [2.1,3.9,4.7,2.7],white,6,edges=[shade,white,white])
        r.spike(j,(x,8,z-1.5),(x,5,z-6),2.9,white,5)
    r.ball(37,(5,45,-32),(10,10,10),white,6,3)
    r.tube(37,[(5,45,-34),(5,52,-38),(5,57,-36),(5,58,-30)],
           [6,7.5,4.8,0],white,6)


def specter(r):
    white=ramp('fbf6ff','e7e6eb')
    cloud=ramp('e5dcfb','b6c0ca')
    lilac=ramp('baa4ce','79838f')
    shell=ramp('95879f','55545e')
    pink=ramp('fc7b9b','cf87ad')
    ink='514659'
    # Retain the four little feet and the base of Galarian Corsola's
    # original shell. At evolution it opens into a short, jagged cup.
    def socket(k,t,p):
        if k!=11:return
        return t
    r.change(socket)
    r.paint(11,lilac)
    r.tube(1,[(0,6,0),(0,13,0),(0,20,0),(0,18,0)],
           [19,26,29,0],shell,14,edges=[lilac,shell,shell])
    crack=(32,28,25,29,22,27,30,26,33,24,28,30,23,29)
    for j in range(14):
        a,b=j*pi/7,(j+1)*pi/7
        lo=[(29*cos(t),20,29*sin(t)) for t in (a,b)]
        hi=[(31*cos(t),crack[(j+k)%14],31*sin(t)) for k,t in enumerate((a,b))]
        inner=[(25*cos(t),crack[(j+k)%14]-.6,25*sin(t)) for k,t in enumerate((a,b))]
        r.face(1,[lo[0],hi[0],lo[1]],shell)
        r.face(1,[lo[1],hi[0],hi[1]],shell)
        r.face(1,[hi[0],inner[0],hi[1]],lilac)
        r.face(1,[hi[1],inner[0],inner[1]],lilac)
    # Only a thin wisp connects the hovering, pink-eyed spirit to its shell.
    r.tube(1,[(0,20,0),(0,27,0),(-2,36,0),(0,45,0)],
           [6,4,7,13],cloud,7)
    r.tube(1,[(0,35,0),(0,39,0),(0,50,0),(0,61,0),(0,74,0),
              (0,84,0),(0,93,0)],
           [6,20,28,30,27,20,0],white,10,
           edges=[cloud,cloud,white,white,white,cloud])
    # Transparent tips are represented by rim-lit opaque facets at SD.
    for s,bone,rear in ((1,2,16),(-1,8,5)):
        def coral(j,path,width,c=white):
            r.tube(j,[(s*x,y,z)for x,y,z in path],width,c,5,
                   divisions=lambda k,col:cloud if col in (1,2)else c)
        coral(bone,[(14,72,0),(18,87,-1),(24,99,-3),(27,112,-5),(33,125,-7)],
              [10,10,8,8,0])
        coral(bone,[(19,91,0),(12,98,3),(10,111,4)],[6,6,0])
        coral(bone,[(25,103,-2),(37,111,-4),(43,120,-6)],[6,7,0])
        coral(bone,[(24,94,-5),(31,93,-13),(39,96,-20)],[6,5,0])
        coral(rear,[(19,53,-3),(32,56,-4),(45,64,-4),(53,74,-4),(59,87,-4)],
              [9,8,7,8,0])
        coral(rear,[(38,61,-4),(42,77,-2),(40,89,1)],[5,5,0])
        coral(rear,[(47,66,-4),(56,64,-4),(68,68,-3)],[6,6,0])
        coral(rear,[(32,58,0),(42,49,2),(52,50,4)],[6,5,0])
        coral(1,[(17,48,13),(21,41,19),(23,37,24)],[7,6,0])
        # The dark face patch is completely in front of the pale core.
        r.ball(1,(s*10.3,63,27.6),(4.7,7,2.2),pink,7,4)
        r.ball(1,(s*10.3,62,29.4),(2.1,4.2,1.2),ink,5,3)
        r.ball(1,(s*10.3-1.2,65,30.3),(1.4,1.4,.9),'fffcff',4,2)
        r.tube(1,[(s*6,70,28),(s*11,69,27.5),(s*17,66,24)],
               [1,1.15,0],lilac,4)
    r.ball(1,(0,53,28.1),(4.1,3.6,2.1),ink,6,3)
    r.ball(1,(0,52.1,29.7),(2.9,1.7,.8),pink,5,3)
    for x,y,z,w in ((0,102,27,2.8),(38,91,-8,3.5),(-36,87,1,2.7),(0,118,7,2.2)):
        r.ball(1,(x,y,z),(w,w*1.4,w),cloud,4,2)

def blockade(r):
    # Keep the supplied Stadium brawler's bendable elbows, fists and feet.
    # Galarian Zigzagoon supplies the skull, eyes, ears and dark eye mask.
    ink=ramp('28252e','c22749')
    coat=ramp('59545e','842953')
    stripe=ramp('fcfbff','fff7f9')
    collar=ramp('948f96','7aa6ad')
    tongue=ramp('ea5480','40c5cb')
    def silhouette(k,t,p):
        if any(v[0] in (26,27)for v in t):return
        if k in (-1,11,15,16,17):return
        x,y,z=p.mean(0)
        if k in (9,10):c=ink if abs(x)<21 and z>19 else stripe
        elif k in (18,19,20):c=coat if y<56 or y>72 else ink
        elif k in (3,5):c=coat
        elif k==8 and y>72:c=stripe
        elif k==2 and y<26:c=collar
        else:c=ink
        r.solid(t,c)
    r.change(silhouette)
    # Shoulder ruff, jagged diagonal bib and bands above the wrists.
    for s in (-1,1):
        a,b=(8,10) if s<0 else (18,20)
        r.spike(7,(s*18,78,20),(s*38,94,13),10,collar,5)
        r.spike(7,(s*26,75,14),(s*47,82,8),8,collar,5)
        r.spike(a,(s*30,74,13),(s*43,70,12),7,coat,5)
        r.spike(7,(s*18,78,8),(s*24,99,-4),10,coat,5)
        r.tube(7,[(s*16,70,29),(s*11,60,32),(s*6,57,30),(s*9,54,28),(0,43,19)],
               [3,6,4,4,0],stripe,5,basis=(1,0,0),depth=.49)
        r.spike(7,(s*20,61,25),(s*24,52,29),6,stripe,5)
        x=36*s
        y=41 if s<0 else 47
        z=21 if s<0 else 24
        r.tube(b,[(x,y+7,z-1),(x,y+2,z),(x-s*3,y-6,z+1)],
               [10,11,7.5],collar,6,edges=[stripe,collar])
        r.spike(b,(x,y+5,z+4),(x+s*13,y+11,z+5),6,collar,5)
        foot=4 if s<0 else 32
        for off in (-5,1,6):
            r.spike(foot,(s*28+off,5,16),(s*28+off,1,24),3.4,'bfb9c2',4)
    # Keep the head visibly canine with a long muzzle and forks in its
    # white cheek ruff. The tongue follows the original jaw on every pose.
    for s in (-1,1):
        r.spike(26,(s*8,84,37),(s*15,103,28),6.5,ink,5)
        r.spike(26,(s*12,82,36),(s*25,87,30),6,stripe,5)
        r.spike(26,(s*12,80,35),(s*26,78,32),6,stripe,5)
        r.spike(26,(s*10,92,36),(s*16,100,19),5,ink,5)
        r.spike(26,(s*3,95,38),(s*7,108,25),6,ink,5)
        r.ball(26,(1+s*7,82,52.5),(1.85,2.4,1.8),ramp('fd4865','23edeb'),6,3)
        r.ball(26,(1+s*7,83,53.9),(.75,.83,.7),stripe,4,2)
    r.tube(27,[(1,72,53),(1,72,62),(1,68,67),(1,59,67),(1,57,65)],
           [3,4.7,4.9,4,0],tongue,6,basis=(1,0,0),depth=.43)
    # Close the palate across the two jaw joints. In the original fox
    # mesh a much shorter tongue filled the space during the roar.
    r.tube([26,26,27,27],[(1,78,51),(1,75,50),(1,70,50),(1,68,49)],
           [3,7.8,7,2],'672437',7,basis=(1,0,0),depth=.7)
    hold_shape(r,[(26,{27:.58})])
    from creatures.sword_source import Source
    from variant_models import charts
    src=Source(443,267)
    keep=[]
    for part in src.parts:
        if part.name=='tongue':continue
        mask=np.any(np.isin(part.bone,['head','nose','jaw','hair_a','left_ear_01','right_ear_01']),axis=1)
        if not mask.any():continue
        for k in ('bone','p','n','uv'):setattr(part,k,getattr(part,k)[mask])
        keep.append(part)
    src.parts=keep
    pieces,normal,shiny=charts(src)
    for part in pieces:
        k=60+part.page
        image=normal[part.page]
        r.m.textures[k]=image
        for points,ns,st,bs in zip(part.p,part.n,part.uv,part.bone):
            tri=[]
            for p,n,uv,bone in zip(points,ns,st,bs):
                x,y,z=p
                pos=(1+102*x,80+(y-.2)*102,41+(z-.35)*128)
                uv=tuple(map(int,np.rint(uv*np.array(image.size)*32)))
                tri.append(r.vertex(27 if bone=='jaw' else 26,pos,n,uv))
            r.m.tris[k].append(tuple(tri))
        r.m.tris[k]=sm.cluster_triangles(r.m.tris[k])
    r.mask={60+k:img for k,img in shiny.items()}

def build(i):
    if i not in PRIMARY:raise ValueError(i)
    species={402:222,406:67,411:234}[i]
    model=sm.Model(cartridge(species>151),species)
    r=Region(i,model)
    model.name={402:'Cursola',406:'Obstagoon',411:'Wyrdeer'}[i]
    {402:specter,406:blockade,411:reindeer}[i](r)
    r.finish()
    for k,page in getattr(r,"mask",{}).items():
        r.shiny[k]=page
        r.texture_data[k,r.m.textures[k].tobytes()]=page
    return r


def encode(i):
    r=build(i)
    payload,n,mesh,page=sm.encode_model(r.m,r.alternate)
    if n!=2 or len(payload)%16 or mesh+page>sm.SLOT_BYTES:raise ValueError('Actor exceeds slot')
    return pack('>HHIII',i,n,len(payload),mesh,page)+payload


def main():
    ap=ArgumentParser(description=__doc__)
    ap.add_argument('ids',type=int,nargs='*')
    ap.add_argument('--out',type=Path,default=sm.ROOT/'build/isleproof/regions')
    ap.add_argument('--check',action='store_true')
    args=ap.parse_args()
    if not args.check:args.out.mkdir(exist_ok=True,parents=True)
    for i in args.ids or PRIMARY:
        data=encode(i)
        dest=args.out/f'{i}.iwm'
        if args.check:
            if dest.read_bytes()!=data:raise SystemExit(f'Stale record {dest}')
        else:dest.write_bytes(data)


if __name__=='__main__':
    main()
