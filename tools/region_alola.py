"""Alolan shape edits in IslandWalker pose space."""
from math import pi, cos, sin
import numpy as np
from region_models import ramp, unit


def rat(r):
    small=r.i==420
    coat=ramp('474654','8e374c') if small else ramp('514c46','9e4424')
    hair=ramp('272334','4f1b30') if small else ramp('282421','642118')
    ivory=ramp('ffeccc','fff1e1')
    if small:
        r.paint((0,2),coat)
        r.paint(1,ivory)
        r.paint((6,10,12),coat,lambda a,b,c:(c>b+8)&(c>a-10))
        r.paint(10,'ca7a87',lambda a,b,c:a>55)
        r.paint(6,'b22f43',lambda a,b,c:(a>b+35)&(a>c+15))
        r.change(lambda k,t,p:None if any(v[0] in (26,27,28,29)for v in t) else t)
        for s in (-1,1):
            r.tube(22,[(-.4,27,61),(7*s,26,59),(15*s,27,53),(22*s,32,48),(23*s,39,46)],
                   [2,3.8,3.4,2.5,0],hair,6,basis=(0,1,0),depth=.75)
            r.spike(22,(15*s,26,53),(24*s,30,48),2.4,hair,5)
        return
    r.paint(0,coat)
    r.paint(1,ivory)
    r.paint(5,coat,lambda a,b,c:(a>c+24)&(a>b+16))
    r.paint(9,coat,lambda a,b,c:(a>c+55)&(a>b+28))
    r.paint(10,hair)
    r.paint(11,ramp('deb999','e8b595'))
    r.paint(13,'f2dfc0')
    r.change(lambda k,t,p:None if k==10 else t)
    def stout(j,p):
        x,y,z=p
        if y<55 and z>-36:return (x*(1+.16*min(1,(55-y)*.04)),y,z*1.06)
    r.deform(stout)
    for s in (-1,1):
        r.ball(23,(s*23-1,51,34),(18,16,18),ivory,8,5)
        r.tube(23,[(-2,64,58),(s*10-1.7,60,57),(s*23-1,61,52),
                   (s*33-1,65,47),(s*38-1,71,42),(s*37-1,77,37)],
               [2,4.2,4.8,3.9,2.7,0],hair,6,basis=(0,1,0),depth=.7)
        r.spike(23,(s*23-1,59,51),(s*42-1,64,44),3.1,hair,5)


def pangolin(r):
    if r.i==423:
        snow=ramp('d9ecff','c0ffd5')
        blue=ramp('91bde4','7ccfa2')
        r.paint((0,1,3,4,5,7,8,13,14,15,16,17,18,19,20),snow,factor=.77)
        r.paint((0,8,13),snow,lambda a,b,c:(a>b-10)&(a>c+14),factor=.71)
        r.paint((0,8,13),'f8e6c2',lambda a,b,c:(a<c+13)&(b<c+12))
        r.paint((2,6),'ffebc6')
        r.paint(9,blue,lambda a,b,c:a>c+15)
        r.paint(9,'875630',lambda a,b,c:(c>a+28)&(c>b+28))
        r.deform(lambda j,p:(p[0]*.80,86+(p[1]-86)*.4,p[2]) if j in (17,18) else None)
        # A rim of interlocking glacis blocks around the face.
        for side in (-1,1):
            r.tube(16,[(0,91,41),(side*10,89.5,40),(side*18,86,34),
                       (side*22,79,27),(side*23,68,20)],
                   [5,5.4,5.1,4.5,1.2],snow,6,basis=(0,1,0),
                   divisions=lambda seg,j:blue if j in (3,4) else snow)
        r.tube(16,[(0,90,29),(0,98,26),(0,102,24)],
               [17,12,0],snow,8,basis=(1,0,0),depth=.90)
    else:
        ice=ramp('8acaee','aada89')
        deep=ramp('478fc8','669b5b')
        r.paint((0,2,3,5,6,11,14),'eff7ff')
        r.paint(7,'e8f7ff',lambda a,b,c:(a>c+15)&(b>c+12))
        r.paint(4,'545062')
        r.paint((1,13),ice,factor=.56)
        r.paint(12,ice,factor=.45)
        # Lengthen the individual quills along their local radial directions.
        def facets(key,t,pts):
            if key not in (12,13):return t
            out=[]
            for v,p in zip(t,pts):
                ray=p-(1,53,-9)
                rad=np.linalg.norm(ray)
                extra=min(23,max(0,(rad-33)*1.2))
                out.append(r.shift(v,p+unit(ray)*extra*([.73,1.1,.77] if key==13 else [.47,.95,.5])))
            return out
        r.change(facets)
        # Facets of pale ice catch the light along the crown.
        for j,s in ((33,-1),(34,1)):
            c=np.array([3+s*17,82,15])
            r.tube(j,[c,c+[4*s,12,-2],c+[12*s,36,-9]],
                   [7,7.5,0],ice,5,divisions=lambda seg,k:(deep,ice,ice,'e5f8ff',ice)[k])
        r.tube(31,[(1,78,23),(1,88,24),(0,110,24)],[4.8,5,0],ice,5,
               divisions=lambda seg,k:'e5f8ff' if k==1 else ice)

def lodestone(r):
    stone=ramp('888e95','b67550')
    ore=ramp('5d6571','835138')
    iron=ramp('313039','472517')
    sheen=ramp('45495a','5f3323')
    fleck=ramp('ffc579','ffe06d')
    if r.i==429:
        r.paint((0,5,6),stone,factor=1.3)
        r.paint(1,stone,lambda a,b,c:(a<150)&(b<150)&(a>35)&(a<c+28))
        def elbow(k,t,p):
            joint=t[0][0]
            if k==0 and joint in (3,16) and p[:,1].mean()<44:
                r.solid(t,iron)
                return
            return t
        r.change(elbow)
        for s in (-1,1):
            r.tube(1,[(4*s,30,42),(12*s,34,39),(24*s,40,32),(31*s,49,23)],
                   [4.1,5.3,6,0],iron,5)
            for x,y,z,w in ((14,62,16,7),(5,69,19,7),(21,57,3,6),(10,71,-1,6)):
                r.spike(1,(x*s,y-7,z),((x+4)*s,y+14,z-3),w,iron,4)
            joint=4 if s<0 else 17
            for x,h in ((90,91),(100,86),(109,81)):
                r.spike(joint,(x*s,h-8,10),((x+12)*s,h+11,12),5,sheen,5)
    elif r.i==430:
        r.paint((0,1,2,4,5,9,10,12,13,14,15,16),stone,
                lambda a,b,c:(a<193)&(a>40),factor=1.1)
        r.paint((1,2,9,10,14,15,16),ore)
        for s in (-1,1):
            r.tube(1,[(1*s,54,46),(14*s,57,44),(27*s,65,37),(40*s,75,26)],
                   [4.1,5.3,7,0],iron,5)
            for x,y,z,w in ((13,84,16,8),(24,77,13,6),(27,74,4,9),(34,66,0,6),(6,85,22,6)):
                r.spike(1,(s*x,y-8,z),(s*(x+7),y+19,z+2),w,iron,5)
            for x,y,z in ((29,58,41),(32,43,35),(28,35,36),(16,26,36)):
                r.ball(1,(x*s,y,z),(3,3,3),fleck,4,2)
        r.tube(1,[(0,85,3),(0,97,3),(0,106,5)],[15,11,0],iron,6)
        for j,x,y,z in ((4,-64,71,54),(21,70,61,40)):
            s=np.sign(x)
            r.tube(j,[(x,y-7,z),(x,y+1,z),(x+6*s,y+7,z)],
                   [10,11,5],iron,6,edges=[iron,sheen])
            for a,b in ((5,0),(-3,5),(-4,-6)):
                r.spike(j,(x+a,y+4,z+b),(x+a+s*6,y+18,z+b),5,iron,4)
            r.ball(j,(x,y+1,z+11),(3.2,3.2,2.5),fleck,4,2)
    else:
        r.paint((1,2,3,4,5),ramp('6a6b65','985233'),factor=1.26)
        r.paint((6,11,15,16,18,19,21,22,23),ramp('928b78','e07e48'))
        r.paint(10,'f32a25',lambda a,b,c:(a>b+24)&(a>c+12))
        # Inclined paired magnetic rails. The orange studs stay in the
        # same pose space as the housing through roll and recoil.
        r.tube(1,[(1,82,-3),(1,96,-7),(1,107,-9)],[28,25,11],ore,8,
               edges=[iron,ore],basis=(1,0,0),depth=1.33)
        rail=ramp('252734','452022')
        glint=ramp('3a404b','673429')
        r.tube(1,[(1,96,-7),(1,106,-7),(1,114,-6)],[13,12,6],ore,6,edges=[ore,glint])
        for s in (-1,1):
            axis=unit((s*.05,.82,.57))
            axis0=np.array([1+15*s,86,-19])
            p=lambda k:axis0+axis*k
            r.tube(1,[p(0),p(18),p(47),p(52),p(53)],
                   [12,13,12,10,0],rail,4,edges=[rail,rail,glint,ore],basis=(1,0,0),
                   phase=pi/4,depth=1.94)
            for k in (22,32,42):
                r.ball(1,p(k)+(s*9,-5,8),(2.5,2.8,2.8),'ffab58',4,2)
            r.tube(15,[(1+s*3,56,53),(1+s*10,59,47),(1+s*18,64,39)],
                   [2,4.6,0],iron,5)
            r.tube(15,[(1+s*13,54,43),(1+s*15,45,45),(1+s*9,31,40)],
                   [4,6,0],iron,5)
        r.tube(15,[(1,45,46),(1,39,46),(1,23,39)],[11,16,0],rail,6,
               basis=(1,0,0),depth=.6)


def dancer(r):
    dark=ramp('52425e','72479f')
    violet=ramp('31283d','462067')
    fire=ramp('78fdbd','5ffb9e')
    blue=ramp('3bbfc1','35b7d1')
    r.paint(0,ramp('b99584','c1a5cc'))
    r.paint(1,dark)
    r.paint(7,'f4eee9')
    r.paint(4,fire,lambda a,b,c:(a>b+25)&(a>c+20))
    r.paint(8,'d7e4e0')
    r.paint(3,fire,lambda a,b,c:(a>b+20))
    # The two burning ends of the club share one bone, including when
    # Marowak sweeps that arm behind its back.
    for s,tip in ((1,(-42,53,11)),(-1,(-23,61,-41.5))):
        p=np.asarray(tip)
        d=np.array([-.33,.04,1])*s
        r.tube(36,[p-d*6,p,p+(1,10,1),p+(6,16,0),p+(4,24,-1)],
               [5,11,8,5,0],fire,7,
               divisions=lambda k,j:('ceffc2' if k<=1 and j in (2,3,4) else blue if k==3 else fire))
        for u in (-1,1):
            r.tube(36,[p+(u*4,1,0),p+(u*10,8,0),p+(u*14,12,-3),p+(u*14,18,-4)],
                   [4.5,5,3,0],blue,5,edges=[fire,fire,blue])
    # Skull chevron. Skin the marking over the existing forehead faces.
    def crown(k,t,p):
        if k!=7:return t
        x,y,z=p.mean(0)
        if y>80 and abs(x*.71+z*.70-7)<6 and z-x>9:
            r.solid(t,violet)
            return
        return t
    r.change(crown)


def palm_bark(r,joints,path,radii,edges,rows,steps=7,**kw):
    """Map the Kanto trunk's 32 x 64 bark onto each new ring."""
    first=len(r.generated)
    r.tube(joints,path,radii,edges[0],steps,edges=edges,**kw)
    section=iter(r.generated[first:])
    del r.generated[first:]
    # Reverse the grain on adjacent facets so the edge UVs stay
    # welded. The extra seam falls behind the trunk.
    horizontal=(1,31,2,30,1,31,14)
    for n,(bottom,top) in enumerate(rows):
        for j in range(steps):
            u,v=horizontal[(j-1)%steps],horizontal[j]
            coords=((u,bottom),(v,bottom),(v,top),(u,top))
            for pick in ((0,1,2),(0,2,3)):
                if not radii[n+(pick[1]==2)]:continue
                tri=next(section)
                r.m.tris[0].append(tuple((*vertex[:4],int(coords[k][0]*32),
                                           int(coords[k][1]*32),*vertex[6:])
                                          for vertex,k in zip(tri,pick)))
    assert next(section,None) is None


def coconut(r):
    # The supplied 525x1000 reference has a 490px crown, 210px row of
    # heads, 40–48px parallel neck, 144px hips and 84px feet. Position all
    # four parts relative to a neutral height of 226 Stadium pose units.
    r.paint(0,ramp('b28e6e','d89c2c'),factor=1.22)
    r.paint((1,2),ramp('4f8c43','d36725'),factor=.6)
    r.paint(3,'ffe096')
    bark=ramp('ba946d','daa340')
    waist=ramp('906849','ad7119')
    shade=ramp('77553f','884b16')
    green=ramp('4f9545','c85622')
    def taper(j,p):
        if j==16:return p*(.33,1,.33)
        if j==18:return p*(.96,1,.96)
        if j<16:return p*(.778,1,.86)
        if 20<=j<=64:return (p-(0,63,0))*(.957,1.224,.957)+(0,63,0)
        if j>=65:return p*(1.077,1,1.077)
    r.deform(taper)
    r.change(lambda k,t,p:None if k==0 and all(v[0] in (1,16,18)for v in t) else t)
    growth=118.
    original=r.m.poses
    low=r.local(1,(0,60,0))
    high=r.local(16,(0,36.6,0))
    center=107.3
    span=94.6*r.scale
    def length(v):
        return np.maximum(np.linalg.norm(v,axis=1,keepdims=True),1.e-6)
    def taller(*args,**kw):
        frames=original(*args,**kw).copy()
        d=frames[:,16,:,3]-frames[:,1,:,3]
        rise=d/length(d)*(r.scale*growth)
        frames[:,16:,:,3]+=rise[:,None,:]
        # Align the thin part to the two moving collars. Copying the
        # hip rotation up the entire trunk produces steps during swings.
        a=frames[:,1,:,:3]@low+frames[:,1,:,3]
        b=frames[:,16,:,:3]@high+frames[:,16,:,3]
        up=(b-a)/length(b-a)
        z=np.cross(frames[:,1,:,0],up)
        z/=length(z)
        frames[:,7]=np.stack((np.cross(up,z),(b-a)/span,z,(a+b)*.5),axis=2)
        return frames
    r.m.poses=taller
    r.bones[7]=np.eye(3,4)
    r.bones[7,:,3]=r.origin+[0,center*r.scale,0]
    r.inverse[7]=np.eye(3)
    # Place every ring in final neutral space before converting it back
    # to its source joint. Use a single continuous skin through the hips,
    # parallel-sided neck and upper flare to prevent seams on a headbutt.
    r.bones[16,1,3]+=r.scale*growth
    pts=[];joints=[];radii=[];mats=[]
    def ring(j,y,w,c,curve=0.):
        pts.append((-1.75*curve,y,-3.8*curve))
        joints.append(j)
        radii.append(w)
        mats.append(c)
    for y,w,c in ((12,0,waist),(14,8,waist),(20,13.4,waist),(28,16.2,shade),
                  (29.2,16.45,bark),(37.5,15.6,shade),(38.6,15.42,bark),
                  (46,12.8,bark),(54,8.4,bark),(60,5.25,shade)):
        ring(1,y,w,c)
    for n in range(10):
        for q,c in ((.09,bark),(.98,shade)):
            t=(n+q)/10.
            y=60+94*t
            ring(7,y,4.83,c,sin(t*pi))
    for y,w,c in ((154.6,4.95,waist),(158,7.3,waist),(164,11.3,waist),(171,10.8,waist)):
        ring(16,y,w,c)
    # The darker lower growth, light strip, and shadow at rows 40–43
    # all come from Stadium's own trunk page. Slightly different starts
    # across the bands keep the vertical streaks from lining up.
    rows=[(45,48),(48,54),(54,39),(39,43),(4,39),(39,43),
          (5,20),(20,34),(34,39),(39,43)]
    for k in range(10):
        rows.append(((k*7)%12+1,39))
        rows.append((39,43))
    rows.extend(((49,59),(59,48),(48,43)))
    palm_bark(r,joints,pts,radii,mats,rows,basis=(1,0,0))
    r.bones[16,1,3]-=r.scale*growth
    # The fourth head rides an upturned tail with two arching leaves.
    palm_bark(r,1,[(0,19,-11),(3,19,-21),(9,21,-30),(13,28,-38),(15,39,-44)],
              [5.2,5,4.5,3.5,2],[waist,shade,waist,bark],[(44,61),(2,41),(8,40),(6,37)],6)
    r.ball(1,(15,37,-44),(6.2,7.6,6.5),'ffdf8e',7,4)
    for s in (-1,1):
        r.ball(1,(15+s*2.5,38,-49.7),(.95,1.4,.87),'3d2a37',4,2)
        r.tube(1,[(15,44,-44),(15+s*5,49,-44-s*4),(15+s*9,49,-44-s*8),
                  (15+s*12,45,-44-s*10)],[1,2.65,2.4,0],green,4)


def alola(r):
    if r.i in (420,421):rat(r)
    elif r.i in (423,424):pangolin(r)
    elif r.i in (429,430,431):lodestone(r)
    elif r.i==434:dancer(r)
    elif r.i==435:coconut(r)
    else:raise ValueError(r.i)
