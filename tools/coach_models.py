"""Cast-specific trainers for IslandWalker's opening islands.

Use the supplied, rigged art (the Beauty-derived face, Lass, Youngster,
Red, Blue and Lorelei) as donor meshes. Keep the pages and bind pose
together so that the same costume can be used in a room, outdoors and
during the send-out. This runs offline, before tools/coaches.py.
"""
import argparse
from math import sin, cos, tau
from struct import unpack

from cast import Model, clamp, channels, color, light
from coach_body import body, BONE, SKIN, cap, net_and_case
from coach_wardrobe import KITS
from coach_islanders import ISLANDERS
from coaches import check_mesh
from mesh_io import mesh_batches
from monster_codec import lz4
from rig import BASE

from coach_parts import OUT, parts, put_face, page, lock, locks


def folded():
    """Cross forearms around the tank in chest space like the GBC portrait."""
    from rig import pose_arm,pose
    import numpy as np
    p=pose('Breathing',0.)
    for s in (-1,1):
        wrist=np.array([.002*s,1.116 if s<0 else 1.015,.241 if s<0 else .205])
        tip=wrist+[-.124*s,.030,-.053]
        pose_arm(p,1,s,'ball',(wrist,tip,np.array([s*.010,-.005,.057]),
                               np.array([s,-1.03,.46])))
        # Give the lower arm a little more reach in this pose. The hand
        # aligns over the elbow without changing the ball-grip transform.
        hand=12 if s<0 else 15
        p[hand]=p[hand][0],(.005*s,-.038,.013)
    return p[8:16]


def cissy_eyes(pages):
    # Replace Ivy's sleepy eye mask with Cissy's stronger, sloping brows,
    # narrow blue irises and raised upper lashes. Preserve the supplied
    # ear, nose and lip texels, including the dialogue page.
    def pixel(x,y,i):
        old=unpack('>H',pages[i*4096+128*y+2*x:][:2])[0]
        return color(*(((old>>p)&31)*255/31 for p in (11,6,1)))
    def draw(x,y,i):
        if not (5<=y<=18 and 8<=x<=55):
            return pixel(x,y,i)
        u=abs(x-31.5)
        skin=pixel(31,7,i)
        d=(u-12.1)/6.14
        def sub(a,b):
            if abs(a)<1.10 and abs(b-(8.4-1.13*a+.6*a*a))<.51:return 0x74302a
            if i==1:
                return 0x55242b if abs(a)<1.03 and abs(b-16+.67*a*a)<.68 else skin
            lid=11.83-.9*a+1.8*a*a
            if -.99<a<1.28 and abs(b-lid)<.74:return 0x361b25
            if .88<a<1.23 and abs(b-lid+5*(a-.88))<.43:return 0x572329
            if abs(a)>.96 or b>18-.33*a-1.48*a*a or b<lid:return skin
            r=(a+.05)**2/.289+(b-14.4)**2/14.1
            if r>1.25:return 0xfff9ee
            if (a-.131)**2*42+(b-13.96)**2<.94:return 0xfffcf3
            if r<.53:return 0x1d1d30
            return 0x458596 if b>15.6 and r<1.02 else 0x273549
        samples=[channels(sub(d+xoff/6.14,y+.5+yoff))
                 for xoff in (-.33,0,.33) for yoff in (-.33,0,.33)]
        return color(*(sum(a)/9 for a in zip(*samples)))
    return b''.join(page(lambda x,y:draw(x,y,i)) for i in range(3))


def cissy(m):
    # Her IslandWalker portrait has an off-centre part, a high ponytail,
    # a dark tank top, the pocket wrap and white shoes. Fit those to the
    # adult Beauty face from Ivy, keeping her upper and lower lid UVs.
    pages=cissy_eyes(put_face(m,6,.954,.005,0xffefd9))
    k=KITS[1]
    body(m,k,'Cissy')
    m.joint=5
    auburn=0xb83a28
    m.turn([(0,1.445,-.119,.196,.134,0x812620),
            (0,1.580,-.102,.251,.176,0x9a2922),
            (0,1.718,-.037,.283,.246,auburn),
            (.006,1.826,-.052,.268,.243,0xce472e),
            (.021,1.923,-.067,.202,.176,0xe05734),
            (.029,1.957,-.080,.101,.080,0xd3432b)],12,True)
    # Side pieces sweep backwards from just above the brow. The thin
    # longer lock by her right ear is asymmetric in the portrait.
    for s in (-1,1):
        fore=1 if s<0 else 0
        lock(m,(.033,1.906,.135),(s*.136,1.837,.207),(s*.137,1.94,.067),
             (s*.260,1.704,.185),0xd74b32)
        lock(m,(s*.095,1.819,.204),(s*.185,1.749,.181),(s*.214,1.86,.109),
             (s*.266,1.562,.107),0xb83a26)
        lock(m,(s*(.205-.017*fore),1.803,.154+.023*fore),(s*(.249+.015*fore),1.698,.116),(s*.258,1.793,-.029),
             (s*.268,1.458-.167*fore,.061+.109*fore),0xc03923)
        # Tiny round studs stay on the head joint.
        m.round(s*.248,1.482,.025,.021,.024,.021,0xffc342,5)
    lock(m,(-.043,1.838,.194),(.060,1.862,.209),(.156,1.856,.127),
         (-.084,1.724,.240),0xbf3625)
    # The tie, knot and ponytail share the ponytail pivot. The nape
    # stays on the head. A deep root keeps the joint covered in a throw.
    m.joint=6
    m.turn([(.045,1.785,-.238,.09,.096,0x762422),
            (.083,1.875,-.292,.124,.105,0xad3422),
            (.104,1.926,-.318,.101,.085,0x732327)],7,True)
    m.turn([(.103,1.850,-.300,.139,.139,0xc96a30),
            (.118,1.932,-.316,.158,.134,0xfde278)],8)
    m.turn([(.147,1.726,-.398,.080,.085,0x7c201d),
            (.178,1.860,-.423,.174,.156,0xb83323),
            (.159,1.998,-.392,.185,.135,0xde4d2a),
            (.138,2.055,-.355,.095,.082,0xdb4c2a)],9,True)
    for i in range(8):
        a=i*tau/8
        def around(r,y,angle=a):
            return (.158+r*sin(angle),y,-.403+r*cos(angle)*.85)
        lock(m,around(.177,2.000,a-.41),around(.210,1.938,a+.41),around(.125,1.818),
             around(.250+(i%3)*.063,1.651+(i%4)*.053,a+.13),0xc63d27)
    # Patch pockets have a dark underfold and a small brass snap.
    for sign in (-1,1):
        m.joint=19 if sign>0 else 16
        m.turn([(sign*.228,.508,.024,.032,.072,0x852330),
                (sign*.231,.592,.025,.035,.081,0xc9313b),
                (sign*.231,.604,.025,.039,.088,0x851730),
                (sign*.228,.658,.025,.036,.085,0xf75544)],5,True,power=.56)
        m.patch([(sign*.264,.641,.003),(sign*.276,.638,.021),
                 (sign*.272,.616,.028),(sign*.269,.620,.004)],0xffc34a)
    def tank(x,y):
        a=abs(x-31.5)
        # Wide scoop neck, fitted side panels and a soft fold at the waist.
        n=abs(a-16)
        if (a<7-y*.72 and y<6) or (a>24+y*.74 and y<7) or (n<3.5-y*.29 and y<11):
            return SKIN[k.skin]
        if (a<8.2-y*.72 and y<7) or (n<5.3-y*.29 and y<14):
            return 0x454353
        if 22<y<29 and abs(y-26-.34*a)<1.2:return 0x191927
        return 0x2a2b3a if a<12 else 0x20202e
    return pages+page(tank)


def bug_girl(m):
    # A Lass with her own bob, sleeves and pleated trail skirt. Use the
    # supplied Bug Catcher's straw hat above the hair, including its band.
    pages=put_face(m,3,.995,.003)
    k=KITS[72]
    body(m,k,'BugGirl')
    m.joint=5
    hair=k.hair
    for tri in parts(3)[0]:
        if any(v[3]!=5 for v in tri):continue
        out=[]
        for x,y,z,j,col,u,v in tri:
            x,y,z=x/2048,y/2048,z/2048
            over=max(0.,y-1.588-.24*z)
            x*=.985-.25*over
            z*=.966-.22*over
            if z<-.19:z=-.19+(z+.19)*.39
            y-=.28*over
            shade=clamp(max(channels(col))/60,.51,1.44)
            out.append(m.point((x,y,z),light(hair,shade)))
        m.triangle(*out)
    for s in (-1,1):
        lock(m,(s*.166,1.613,-.184),(s*.259,1.531,-.106),(s*.174,1.438,-.194),
             (s*.276,1.334,-.135),hair)
        lock(m,(s*.149,1.601,-.19),(s*.233,1.484,-.173),(s*.145,1.384,-.191),
             (s*.181,1.312,-.237),light(hair,.73))
    # Use the upper half of the page for the shirt. The original straw
    # hat occupies only rows 17..31, so its crown retains the woven UVs.
    m.faces[2]=[tuple(v[:6]+(v[6]//2,) for v in tri) for tri in m.faces[2]]
    boy=(OUT/'BugBoy.model').read_bytes()
    for tri in mesh_batches(boy)[2]:
        if all(v[3]==5 for v in tri):
            out=[]
            for x,y,z,j,c,u,v in tri:
                out.append((round(x*1.049),y+91,round(z*1.049),5,c,u,v))
            m.faces[2].append(tuple(out))
    net_and_case(m,True)
    def shirt(x,y):
        d=abs(x-31.5)
        if y>=17:
            i=2*(y*64+x)
            packed=unpack('>H',boy[-4096+i:][:2])[0]
            r,g,b=(((packed>>shift)&31)*255/31 for shift in (11,6,1))
            if g>r+5 and g>b+5:return light(0xc74268,clamp((r+g+b)/324,.53,1.20))
            return color(r,g,b)
        if y<2 and d<5:return 0xffdab7
        if 7<=d<10:return 0x783345
        if d<6 and y<5 and abs(y-3)<d*.5:return 0xc64368
        if y>13:return 0xbb405c
        return BONE if d<7 else k.cloth
    return pages+page(shirt)


def goggles(m,female):
    m.joint=5
    h=1.752 if female else 1.575
    d=.247 if female else .245
    m.turn([(0,h-.031,-.034,.305,.298,0x0f2540),
            (0,h+.032,-.034,.304,.302,0x264779)],10)
    for s in (-1,1):
        def lens(rx,ry,depth,rgb):
            row=[]
            for j in range(10):
                a=tau*j/10
                x=.114+rx*cos(a)
                row.append(m.point((s*x,h+ry*sin(a),d+depth-.235*x),
                                   light(rgb,.96+.16*sin(a))))
            return row
        outer=lens(.107,.081,.028,0x141b3b)
        inner=lens(.084,.060,.044,0x252b4f)
        glass=lens(.078,.054,.046,0x345797)
        m.join(outer,inner)
        m.join(inner,glass)
        cap(m,glass)
        m.patch([(s*.082,h+.032,d+.032),(s*.127,h+.044,d+.020),
                 (s*.096,h+.008,d+.026),(s*.054,h+.004,d+.037)],0xb3edff)
    m.patch([(-.035,h-.003,d+.031),(.035,h-.003,d+.031),
             (.036,h+.028,d+.030),(-.036,h+.028,d+.030)],0x18244a)


def swimmer(m,female):
    k=KITS[39 if female else 38]
    if female:
        pages=put_face(m,10,.978,-.029,0xffefd9)
        # Navy locks at the nape tuck under a fitted white lap cap.
        m.joint=5
        m.turn([(0,1.399,-.126,.155,.142,0x17263c),
                (0,1.514,-.100,.238,.176,0x243953),
                (0,1.658,-.052,.263,.231,0x26385b),
                (0,1.801,-.052,.200,.182,0x233355)],9,True)
        for s in (-1,1):
            lock(m,(s*.170,1.750,.090),(s*.238,1.706,.083),
                 (s*.246,1.654,-.012),(s*.209,1.516,.108),0x242c4b)
        m.turn([(0,1.610,-.055,.270,.255,0x335699),
                (0,1.680,-.045,.295,.277,0xdfebff),
                (0,1.810,-.033,.285,.268,0xfffcf4),
                (0,1.906,-.042,.199,.180,0xfffcff),
                (0,1.957,-.052,.083,.085,0xfafdff)],11,True,tilt=.265)
    else:
        pages=put_face(m,'Blue',.972,-.004,0xb48773)
        def tuck(x,y,z):
            return x*.84,1.413+.799*(y-1.413),z*1.016
        locks(m,'Blue',0x20354a,122,tuck)
        m.joint=5
        m.turn([(0,1.562,-.058,.259,.198,0x19283b),
                (0,1.749,-.023,.264,.245,0x1e304a),
                (0,1.861,-.047,.206,.220,0x213652),
                (0,1.909,-.049,.080,.087,0x233859)],10,True)
    body(m,k,'SwimmerF' if female else 'Swimmer')
    goggles(m,female)
    m.joint=1
    m.turn([(0,.748,-.004,.224,.163,0x1b325f),
            (0,.806,-.004,.222,.161,0x2768a3)],10)
    def suit(x,y):
        a=abs(x-31.5)
        side=abs(a-16)
        if not female:
            value=SKIN[2]
            if abs(y-(4+.25*a))<.65 and a<10:value=light(value,.85)
            if y>26 and side>6:value=light(value,.91)
            if y>28:return 0x254a85
            return value
        if y<6 and a<7-y*.6 or y<4 and a>25 or side<5-y*.39:
            return SKIN[1]
        if y<7 and a<8-y*.6 or side<1.5+abs(y-16)*.11:
            return 0xf8feff
        if abs(y-(21-.88*side))<1.2 and side<9:return 0x64dcdf
        if y in (11,12,13) and abs(a-6)+abs(y-11)<2:return 0xfffce6
        return 0x2167bb if side>5.5 else 0x1f4994
    return pages+page(suit)


def beauty(m):
    # The team's supplied Beauty face is preserved in the Ivy source.
    # Use its more relaxed eyelids, with long swept hair and a broad
    # two-tone sun hat like the trainer portrait on Route 50.
    pages=put_face(m,6,.979,.004)
    k=KITS[29]
    body(m,k,'Beauty')
    def hair(x,y,z):
        if y<1.53:
            x-=.15*(1.53-y)
            z-=.12*(1.53-y)
        x*=.98
        z*=1.035
        h=y-.32*(z+.047)
        if h>1.58:
            r=(x*x+(z+.047)**2)**.5
            t=min(1.,max(.22,.271/r)) if r else 1.
            s=1.-(1.-t)*clamp((h-1.58)/.087)
            x,z=x*s,(z+.047)*s-.047
            y=min(1.800,h)+.32*(z+.047)
        return x,y,z
    locks(m,'Green',0x22534b,97,hair)
    m.joint=5
    # Keep the underside darker. A slightly dipped rim and slanted
    # crown give the brim thickness even at the field camera angle.
    teal=0x379b7f
    rows=m.turn([(0,1.713,-.047,.292,.295,0x164f50),
                 (0,1.674,-.033,.498,.445,0x27635a),
                 (0,1.694,-.033,.502,.449,0x61c3a2),
                 (0,1.749,-.047,.312,.313,teal),
                 (0,1.825,-.044,.305,.302,teal),
                 (0,1.940,-.059,.224,.214,teal),
                 (0,1.966,-.062,.151,.142,0x56bc9d)],12,tilt=.32)
    cap(m,rows[-1])
    # White hat ribbon and gold fastening, matching her stud earrings.
    m.turn([(0,1.752,-.047,.316,.318,BONE),
            (0,1.811,-.045,.312,.311,0xfffcea)],12,tilt=.32)
    m.round(.254,1.847,.138,.040,.034,.037,0xe3b043,5)
    for s in (-1,1):
        m.round(s*.253,1.466,.022,.021,.027,.024,0xfed255,4)
    def dress(x,y):
        a=abs(x-31.5)
        b=abs(a-16)
        if a<8-.98*y or a>25+y or b<5-.38*y:return SKIN[k.skin]
        if a<9.6-.98*y or b<6-.38*y or y>=28:return BONE
        if 7<y<12 and a<1.6-.62*abs(y-9):return 0xffd55f
        if 23<y<27 and abs(y-27+.32*a)<1:return 0x298375
        return 0x289076 if b<7 else teal
    return pages+page(dress)

SPECIAL={**ISLANDERS,'Cissy':cissy, 'Beauty':beauty, 'BugGirl':bug_girl,
         'Swimmer':lambda m:swimmer(m,False),'SwimmerF':lambda m:swimmer(m,True)}


def make(name):
    m=Model()
    pages=SPECIAL[name](m)
    # Preserve the original vertex cache order within each rigid part.
    m.faces[0].sort(key=lambda tri:tri[0][3] if tri[0][3]<32 and
                    len({v[3] for v in tri})==1 else 64)
    mesh=bytes(m.compile())
    check_mesh(mesh)
    assert len(pages)==16384
    return mesh+bytes(-len(mesh)%16),pages


def stance():
    rows=['// Generated by tools/coach_models.py. Chest-relative arms only.',
          'static const Key cissy_folded[]={']
    for q,offset in folded():
        a=','.join(str(round(v*16384)) for v in q)
        b=','.join(str(round(v*4096)) for v in offset)
        rows.append('    {{%s},{%s},0},'%(a,b))
    rows.append('};')
    return ('\n'.join(rows)+'\n').encode('ascii')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    pose=BASE/'src'/'cissy_pose.inc'
    if args.check:assert pose.read_bytes()==stance(),pose
    else:pose.write_bytes(stance())
    for name in SPECIAL:
        mesh,pages=make(name)
        n=len(lz4(mesh))
        assert len(mesh)+n+32<=32560,(name,len(mesh),n)
        shape=mesh_batches(mesh)
        print('%-12s %4d faces %5d bytes %5d packed'%(name,sum(map(len,shape.values())),len(mesh),n))
        path=OUT/(name+'.model')
        if args.check:assert path.read_bytes()==mesh+pages,path
        else:path.write_bytes(mesh+pages)


if __name__=='__main__':
    main()
