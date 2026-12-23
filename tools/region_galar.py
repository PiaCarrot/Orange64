"""Galarian adaptations. Keep the parent rigs and all in-game pose slots."""
import numpy as np
from region_models import hold_shape, ramp, unit


def unicorn(r):
    foal=r.i==438
    coat=ramp('fff6ff','fffcdf')
    mane=ramp('ce91e6','67dddf') if foal else ramp('b986ef','58d9df')
    sheen=ramp('f5c5f9','ceffff')
    sea=ramp('72e3da','f5f6b2')
    wave=ramp('abf6ee','fffeed')
    hoof=ramp('694387','398693')
    horn=ramp('3d3554','314659')
    r.paint(0,coat)
    r.paint((1,2),hoof)
    r.paint(1,coat,lambda a,b,c:(a>188)&(b>175))
    r.paint((15,14) if foal else (8,4),'d877b0')
    face=11 if foal else 5
    r.paint(face,coat,lambda a,b,c:(a>180)&(b>170))
    r.paint(face,hoof,lambda a,b,c:(a>b+29)&(a>c+20))
    r.paint(16 if foal else 9,coat,lambda a,b,c:b>150)
    r.change(lambda k,t,p:None if k==10 else t)
    def shape(j,p):
        x,y,z=p
        if foal and (j==42 or j>=48):
            return (x*1.24,72+(y-72)*1.14,30+(z-30)*1.04)
        if not foal and j==36 and y>86 and z>35:
            return (x,76,32)
    r.deform(shape)
    head=42 if foal else 36
    axis=(0,12 if foal else 26,11 if foal else 21)
    r.tube(head,[np.array([0,78,32])+t*np.array(axis)
                 for t in (0,.17,.34,.51,.68,.85,1)],
           [3.2,3.1,2.9,2.4,1.9,1.2,0],horn,6,
           divisions=lambda j,k:hoof if (k-j)%5<2 else horn)
    for j,x,z in (((18,-7,-24),(26,7,-24),(33,-7,17),(38,7,17)) if foal else
                  ((4,-7,-21),(10,7,-21),(25,-4,15),(30,4,15))):
        r.tube(j,[(x,13,z),(x,9,z),(x,5,z),(x,3.2,z)],
               [2,4.2,5.2,2.5],mane,6,edges=[coat,mane,hoof])
    # Broad curls share the original flame joints. The tip joint keeps
    # the characteristic lag on every stride.
    if foal:
        tail=[8,8,9,10,10,11,11,11]
        fall=[(0,46,-26),(0,53,-34),(-3,57,-43),(-4,55,-53),
              (-3,48,-61),(0,36,-61),(2,29,-54),(3,33,-49)]
        radii=[3,9,13,15,14,11,6,0]
        front=[43,43,44,44,45,45,46,46]
        crest=[(1,80,32),(-1,87,28),(-2,91,20),(-5,92,13),
               (-6,87,5),(-3,78,3),(-1,72,7),(1,71,11)]
        sizes=[3,9,12,14,13,10,6,0]
    else:
        tail=[18,18,19,20,21,21,22,22,22]
        fall=[(0,45,-22),(0,50,-29),(0,50,-42),(3,44,-54),(7,33,-64),
              (11,24,-70),(13,22,-80),(14,27,-85),(12,32,-85)]
        radii=[3,7,11,13,12,10,8,5,0]
        front=[41,41,42,43,44,45,46,46]
        crest=[(1,75,28),(0,82,24),(-2,86,12),(-3,85,0),
               (-4,78,-13),(-2,70,-20),(4,65,-33),(6,68,-48)]
        sizes=[4,8,11,12,11.5,10,6,0]
    def braid(seg,k):
        return (mane,mane,sheen,sea,wave,sea,mane,sheen)[k]
    r.tube(tail,fall,radii,mane,8,divisions=braid,basis=(1,0,0))
    r.tube(front,crest,sizes,mane,8,divisions=braid,basis=(1,0,0))
    for s in (-1,1):
        path=[(s*4,81,24),(s*9,79,21),(s*12,72,16),(s*12,66,17),
              (s*10,63,22),(s*8,67,22)] if foal else [
              (s*3,78,22),(s*8,75,19),(s*11,67,12),(s*12,57,10),(s*12,50,3),(s*11,49,-5)]
        r.tube(head,path,[4,6.6,6.8,5.6,3.1,0],sea,6,
               edges=[mane,sea,wave,mane,sheen])
    # A second lock curves across the nape to cover the shoulder.
    if foal:
        r.tube([4,4,3,2,2],[(0,76,13),(0,71,5),(0,66,-1),(0,61,-7),(0,61,-14)],
               [7,9,8,5,0],mane,6,edges=[sea,mane,sheen,mane])
    else:
        r.tube([16,16,15,14,14,14],[(0,74,11),(0,71,5),(0,65,-5),
                (0,61,-10),(0,57,-21),(0,60,-33)],[7,10,9,7,5,0],sea,7,
               edges=[sea,mane,sea,wave,sea])
    # Stadium flares its flames aggressively on attacks. Let the pastel
    # locks keep their curl, while preserving the tips' follow-through.
    roots=({8:.08,9:.21,10:.36,11:.44},{43:.04,44:.13,45:.21,46:.27}) if foal else (
        {18:.08,19:.20,20:.32,21:.39,22:.45},{41:.07,42:.17,43:.24,44:.28,45:.33,46:.37})
    hold_shape(r,[(1,roots[0]),(head,roots[1])])


def duck(r):
    fur=ramp('664833','586852')
    root=ramp('faf3cf','f8efff')
    green=ramp('437f43','649a75')
    lime=ramp('a6c66d','8cba5d')
    dark=ramp('265b33','306050')
    r.paint((1,9),fur)
    r.paint(0,fur,lambda a,b,c:b<180)
    r.paint(2,fur,lambda a,b,c:(a>85)&(b<165)&(c<140))
    r.paint(11,'efdfbf')
    r.paint((6,8,12),'f2bf4e')
    r.change(lambda k,t,p:None if k==13 else t)
    # The club rests in the same grasp and follows the native swing.
    r.tube([13,13,9,9,10,10,11,11],
           [(0,0,22),(2,5,23),(10,27,21),(18,52,16),(28,67,8),
            (33,78,2),(42,95,-9),(47,102,-14)],
           [3,7,5.3,6.1,7.3,9,7,0],green,7,
           edges=[root,root,root,lime,green,green,dark])
    for s in (-1,1):
        r.tube([10,10,12 if s>0 else 11,12 if s>0 else 11],
               [(26,64,9),(31+s*6,76,3),(37+s*11,86,-9),(42+s*14,94,-15)],
               [4.5,6.4,5,0],green,5,edges=[lime,green,dark])
    # Draw the brows down and give them the two thick side vanes.
    for s in (-1,1):
        r.tube(46,[(-2+s,63,30),(-2+s*6,71,29),(-2+s*15,78,24),(-2+s*20,82,20)],
               [1.3,2.3,2.1,0],'352739',4)


def mime(r):
    cap=ramp('2a355c','35334d')
    ice=ramp('8db9ef','a6b0d7')
    rose=ramp('ffccbe','ffd3dc')
    r.paint((1,3,7),ice)
    r.paint((5,6),cap)
    r.paint((8,9,14),rose,lambda a,b,c:(a>215)&(b>126)&(c>122)&(b<215))
    r.paint(9,ice,lambda a,b,c:(a>140)&(a>b+70))
    r.paint(4,cap)
    r.paint((0,2),'f2f8ff')
    def sweep(j,p):
        x,y,z=p
        if j in (5,6,7,8,10,11,12,13):
            shift=max(0,abs(x)-22)
            return (np.sign(x)*(min(34,abs(x))+.32*max(0,abs(x)-34)),
                    y-1.21*shift,z+shift*.34)
        if j in (38,47):return (x*.87,33+.80*(y-33),z)
        if j in (15,25):return (np.sign(x)*(24+.84*(abs(x)-24)),60+.84*(y-60),z*.9)
    r.deform(sweep)
    for s in (-1,1):
        j=7 if s<0 else 12
        r.spike(j,(s*34,69,16),(s*34,48,24),6,cap)
        r.tube(2,[(0,50,17),(s*8,53,16),(s*14,54,13),(s*19,50,11)],
               [2,5,6,0],ice,5,edges=[cap,ice,'e6faff'])
        for x,z in ((6,17),(13,10),(16,1)):
            r.spike(1,(s*x,31,z-3),(s*x,20,z),5,ice,5)
    r.tube(1,[(0,36,-2),(0,31,-2),(0,28,-2)],
           [16,19,17],cap,10,depth=.9,basis=(1,0,0),edges=[ice,cap])
    r.tube(1,[(0,31,13),(0,41,14),(0,51,13)],[0,8,0],ice,4,
           depth=.60,basis=(1,0,0),divisions=lambda j,k:'c9ebff' if (k+j)%2 else ice)

def industry(r):
    soot=ramp('747174','aa6040')
    steel=ramp('595761','884532')
    brim=ramp('414047','653129')
    smoke=ramp('b2e47e','9be66b')
    light=ramp('d0faa0','c1f882')
    gas=ramp('78c056','55bf5f')
    r.paint(0,soot)
    r.paint((1,2,7,8,9,11,13,14,17),soot,
            lambda a,b,c:(c>b+8)&(a>45)&(a<195))
    r.paint((1,7,8,13,14),'f3ead3',lambda a,b,c:(a>c+12)&(b>c+5))
    # A pair of Victorian chimneys. Both mouths are recessed so the
    # top of each stack is readable in the high rear combat view.
    for j,base,d,w in ((8,(-23,89,-2),(-.15,1.,-.18),23),
                       (6,(34,84,-1),(.56,1.,-.26),15.5)):
        axis=unit(d)
        point=lambda s:base+s*w*axis
        levels=[-.35,.06,.12,.25,.30,.34,2.22,2.36,2.32,2.11]
        rr=[.8,1.15,1.15,1.15,.74,.72,.8,.83,.57,0]
        r.tube(j,[point(k)for k in levels],[w*k for k in rr],steel,8,
               edges=[soot,brim,soot,steel,brim,soot,steel,'beb8ad','2b2433'])
        for n,(u,v,b) in enumerate(((0,2.44,.43),(-.4,2.78,.33),(-.9,2.91,.23),(-1.4,2.81,.13))):
            p=point(v)+np.array([w*u,0,-.2*w])
            r.ball(j,p,(w*b*1.26,w*b*.87,w*b),['deead4','e3f2e4','f8fbf9','edf2ff'][n],5,3)
    for s in (-1,1):
        def local(x,y,z):
            return (-35+s*x*.93-z*.39,y,31+x*.39*s+z*.93)
        r.tube(8,[local(0,71,2),local(11,70,3),local(24,72,0),
                  local(34,77,-3),local(37,83,-6)],
               [4,7,5.6,4.2,0],gas,6,
               edges=[smoke,gas,smoke,light])
        r.tube(6,[(40+3*s,71,21),(40+10*s,69,20-4*s),
                  (40+19*s,70,15-7*s),(40+22*s,74,12-7*s)],
               [4,4.6,3.9,0],gas,5,edges=[smoke,gas,light])
    for x,y,z in ((-45,51,25),(-23,53,39),(-32,48,34)):
        r.ball(8,(x,y,z),(8.7,7.5,6),gas,5,3)


def racer(r):
    black=ramp('26222a','b71f3e')
    white='fffafa'
    pink=ramp('e54f71','42cecc')
    r.paint(0,white)
    r.paint((2,4,5,7,8,10,11,12,14,15),black,lambda a,b,c:(a>50)&(a<197)&(a>b+7))
    r.paint((4,5,7,8,10,11,12,14,15),white,lambda a,b,c:(a>=197)&(b>172))
    r.paint(11,pink,lambda a,b,c:(c>a+17)&(b>a+14),factor=1.24)
    r.paint(1,'938891',factor=.5)
    def dark(k,t,p):
        if k!=0:return t
        x,y,z=p.mean(0)
        # Broad white chest and a slashed stripe over each hip. Color
        # the limbs separately so the claws and feet stay distinct.
        arm=any(v[0]in (3,4,10,11,28,33,35) for v in t)
        if arm or (y<52 and (abs(x)>13 or z<-8)) or y<13:
            r.solid(t,black)
            return
        return t
    r.change(dark)
    r.tube(25,[(.7,79,32),(.7,78,38),(.7,74,41),(.7,70,40),(.7,69,39)],
           [2.8,3.7,3.8,3,0],pink,6,basis=(1,0,0),depth=.40)
    for s in (-1,1):
        r.tube(2,[(s*7,88,29),(s*11,90,25),(s*16,93,15),(s*19,98,5)],
               [1.1,2.6,3.1,0],black,5)
        r.ball(2,(.85+s*6,85,32.85),(1.65,2.15,1.65),pink,6,3)
        r.spike(21,(s*7,95,19),(s*8,106,12),3.4,white,5)
        r.spike(13,(s*8,80,14),(s*24,74,5),6,white,5)
        r.spike(24,(s*10,66,6),(s*20,56,10),7,white,5)
        r.spike(24,(s*10,63,3),(s*20,50,-2),7,white,5)
    r.spike(21,(0,96,15),(0,108,3),5,white,5)


def trap(r):
    steel=ramp('646061','b07d5b')
    moss=ramp('91b74f','ffd464')
    tooth=ramp('49454c','865e41')
    rim=ramp('9f9d97','efd29c')
    r.paint(0,steel,factor=.45)
    r.paint(0,moss,lambda a,b,c:(a>130)&(b>120)&(c<65),factor=.75)
    r.paint(1,steel,lambda a,b,c:a>c+23)
    def jaws(j,p):
        x,y,z=p
        if j in (7,8):
            return (x*.76,y+15,z)
        if j>=9:
            return (x*.98,21+(y-21)*.86,z*.79)
        return (x,y,z)
    r.deform(jaws)
    # Dark semicircular jaws and teeth frame the original pair of eyes.
    for s in (-1,1):
        path=[(s*18,20,96),(s*50,20,76),(s*70,21,35),(s*70,21,-10),
              (s*60,33,-40),(s*48,56,-70),(s*32,70,-96),(s*4,81,-105)]
        bones=[1,1,1,1,9,11,11,13]
        r.tube(bones,path,[4,8,10,10,10,10,11,9],tooth,6,
               divisions=lambda seg,k:rim if k==3 else tooth)
        for n,(j,p) in enumerate(zip(bones[1:],path[1:])):
            p=np.array(p)
            r.spike(j,p,p+(-s*8,26+7*(n%2),3),11,tooth,5)
        side=7 if s>0 else 8
        r.tube(side,[(s*83,27,11),(s*94,37,12),(s*114,64,7)],
               [9,18,0],moss,6,basis=(0,0,1),depth=.5)
        for j,x,y,z,w in ((1,59,25,-7,11),(1,21,20,80,7),(11,29,44,-50,11)):
            r.ball(j,(x*s,y,z),(w,w*.62,w),moss,5,3)
    # A real raised red-and-white lure, visible from the battler's side too.
    r.ball(1,(0,42,24),(19,16,19),'fff7ef',8,4)
    r.tube(1,[(0,42,24),(0,51,24),(0,57,24),(0,59,24)],
           [19.5,16,9,0],'de4440',8)
    r.tube(1,[(0,40,24),(0,44,24)],[20,20],'302931',8)
    r.ball(1,(0,42,44),(6,6,3),'302931',6,3)
    r.ball(1,(0,42,46),(3,3,2),'fafafa',5,3)


def coral(r):
    cloud=ramp('faf5fc','e4d6ff')
    shade=ramp('dfcfe4','c3adf3')
    dusk=ramp('b9aabd','795a9a')
    ink=ramp('52455d','644872')
    r.paint(0,cloud)
    r.paint((1,4),cloud,lambda a,b,c:(a>155)&(a>b+20))
    r.paint(1,'b05e83',lambda a,b,c:(a<90)&(c>30))
    r.paint((7,8,9,10),cloud,lambda a,b,c:(a>150)&(a>b+16))
    r.paint((7,8,9,10),shade,lambda a,b,c:b>210)
    r.paint(11,shade)
    # Flip just the smile texture and lower the eyes' inner corners.
    r.m.textures[4]=r.m.textures[4].transpose(1)
    for j,s in ((2,1),(8,-1)):
        r.tube(j,[(22*s,65,-3),(26*s,78,-5),(32*s,89,-5),(35*s,104,-5)],
               [8,11,9,0],cloud,6,edges=[shade,cloud,cloud])
        for a,h in ((-1,82),(1,73)):
            r.tube(j,[(s*30,h,-5),(s*(30+a*10),h+6,-3),(s*(30+a*13),h+14,-1)],
                   [4,5.5,0],cloud,5,edges=[cloud,shade])
    for s in (-1,1):
        r.tube(1,[(s*7,43,32),(s*10,40.5,33),(s*15,39.8,31)],
               [1.1,1.3,.7],ink,4)
        r.ball(1,(s*17,35,30),(2,1.3,2),dusk,5,3)
        for x,y,z in ((18,51,25),(13,68,2),(21,60,10)):
            r.ball(1,(s*x,y,z),(2.1,2.6,2.2),shade,4,2)


def galar(r):
    if r.i in (438,439):unicorn(r)
    elif r.i==440:duck(r)
    elif r.i==441:mime(r)
    elif r.i==442:industry(r)
    elif r.i==444:racer(r)
    elif r.i==445:trap(r)
    elif r.i==446:coral(r)
    else:raise ValueError(r.i)
