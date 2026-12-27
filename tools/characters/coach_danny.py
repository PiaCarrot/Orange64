"""Danny's portrait, outfit and hands-on-hips stance from the supplied art."""
from math import sin, cos, pi, tau

from .cast import light, mix, color, channels
from .coach_body import cap, neck, seam
from .coach_parts import lock, page
from .coach_wardrobe import KITS
from rig import weighted


KIT=KITS[3]
SKIN=0xf7b87e
HAIR=KIT.hair
SHIRT=0x5bc6ee
VEST=KIT.cloth
TRIM=KIT.trim
PANTS=KIT.pants


def portrait(x,y,frame):
    # Oversample the brows and the curved line of his smile.
    samples=[channels(ink(x+d,y+e,frame)) for d in (-.25,.25) for e in (-.25,.25)]
    return color(*(sum(row)*.25 for row in zip(*samples)))


def ink(x,y,frame):
    # Rounded brows follow the upper lids. A broad iris stays under
    # each lid and the relaxed smile opens slightly for dialogue.
    u=abs(x-31.5)
    skin=mix(SKIN,0xd98953,(u-21.)/10)
    if y>21:
        a=u/6.50
        if a<1:
            lip=25.17-1.09*a*a-.21*(x-31.5)/6.50
            if frame==2:
                center=24.9-.60*a*a
                if center-.62<y<center+.39+2.53*(1.-a*a)**.70:
                    return 0xe17961 if y>center+1.34 and a<.74 else 0x823839
            elif abs(y-lip)<.69-.14*a:
                return 0x864132
    a=(u-5.0)/11.1
    brow=9.70-.40*a-1.10*sin(pi*a)
    if -.10<a<1.10 and abs(y-brow)<.98-.38*a:return 0x773221
    if 0<=a<1:
        arch=sin(pi*a)
        if frame==1:
            if abs(y-15.95+1.61*arch)<.84:return 0x523129
        else:
            lid=14.56-1.75*arch-.24*a
            base=16.81+.75*arch-.32*a
            if lid-.76<y<base:
                if y<lid+.42:return 0x45251e
                dx=u-10.43
                if (dx/3.64)**2+((y-14.28)/4.45)**2<1:
                    if (x-31.5-(9.55 if x>31 else -11.29))**2+(y-14.)**2<1.18:
                        return 0xfff8e8
                    if abs(dx)<1.95 and y<16.05:return 0x241721
                    return 0x49251f if y<15.4 else 0x874b32
                return 0xf9f2e7 if y>lid+1.16 else 0xe0c5bf
    return skin


def head(m,wide=False):
    m.joint=5
    # Jawline comes in under the cheekbones, then meets the neck.
    # Use the full 64 texels on the front arc. The ears and the little
    # diamond nose keep their profile even when seen from the side.
    prev=None
    for y,r,d,z,v,shade in (
            (1.350,.038,.060,.074,31,.84),
            (1.395,.100,.119,.051,27,.94),
            (1.466,.155,.149,.033,21,1.),
            (1.553,.173,.164,.015,14,1.04),
            (1.633,.176,.157,.011,7,1.08),
            (1.706,.155,.133,.002,1,1.09)):
        if wide and y in (1.395,1.633):continue
        front=[]
        back=[]
        for i in range(9):
            a=(i-4)*pi/8
            x,f=sin(a),cos(a)
            tone=shade*(.87+.135*f-.066*x)
            front.append(m.point((r*x,y,z+d*f),light(0xffffff,tone),i*7.875,v))
            if i%2==0:back.append(m.point((r*x,y,z-d*f),light(SKIN,tone*.89)))
        if wide:front,back=front[::2],back[::2]
        if prev:
            m.material=1
            m.join(prev[0],front,False)
            m.material=0
            if not wide or y<1.7:m.join(prev[1],back,False)
        prev=front,back
    for s in (-1,1):
        if wide:
            edge=m.loop(s*.170,1.487-.049*.25,.046,.034,.037,0xecaa71,5)
            a,b=edge[4 if s>0 else 1],edge[1 if s>0 else 4]
            c=m.point((s*.17,1.536,.046),SKIN)
            d=m.point((s*.17,1.438,.046),0xd58b60)
            m.triangle(a,b,c)
            m.triangle(a,b,d)
            m.triangle(b,c,d)
        else:
            m.round(s*.170,1.487,.046,.034,.049,.037,0xecaa71,5)
            m.patch([(s*.175,1.510,.081),(s*.191,1.500,.079),
                     (s*.182,1.472,.080),(s*.172,1.482,.078)],0xbd7547)
        m.patch([(0,1.533,.175),(s*.021,1.486,.177),
                 (0,1.482,.210)],0xffca88 if s<0 else 0xe49b5a)
        m.patch([(0,1.482,.210),(s*.021,1.486,.177),
                 (0,1.460,.176)],0xcd7a4a if s<0 else 0xad5a38)


def swept(m,root,middle,tip,ink,wide=False):
    """Curve a pointed lock around a ridge facing the light."""
    def section(p,brightness):
        x,y,z,w,h=p
        return [m.point((x+u*w,y,z+v*h),light(ink,l*brightness)) for u,v,l in
                ((-1,0,.89),(-.15,1,1.12),(1,0,.72),(0,-1,.55))]
    a,b=section(root,1.13),section(middle,1.)
    if wide:
        # The outer locks and the cowlick still attach to the crown.
        if tip[1]>1.8:b=a[:3]
        elif tip[0]>.2:b=[a[0],b[1],b[2]]
        elif tip[0]<-.2:b=[b[0],b[1],a[2]]
        else:b=b[:3]
    else:m.join(a,b)
    end=m.point(tip,light(ink,.68))
    for i in range(len(b)):m.triangle(b[i],b[(i+1)%len(b)],end)


def hair(m,wide=False):
    m.joint=5
    rows=[(0,1.422,-.100,.104,.060,0x421211),
          (0,1.514,-.088,.192,.138,0x5d120a),
          (0,1.622,-.049,.215,.189,0x741507),
          (0,1.714,-.015,.201,.195,0x851a09),
          (.013,1.780,-.009,.150,.166,0x901d0b),
          (.022,1.801,-.025,.091,.110,0x99200d)]
    if wide:
        # One sloping ring rises from the nape over the brow.
        rings=[]
        for j in (0,2,4):
            ring=m.loop(*rows[j],10)
            if j==2:
                crown=m.loop(*rows[3],10)
                for i in (0,2,8):ring[i]=crown[i]
            rings.append([ring[i] for i in (0,2,3,5,7,8)])
        for a,b in zip(rings,rings[1:]):m.join(a,b)
    else:rings=m.turn(rows,10)
    cap(m,rings[-1])
    for s in (-1,1):
        if wide:
            m.patch([(s*.128,1.726,.111),(s*.198,1.636,.053),
                     (s*.175,1.497,.088),(s*.110,1.592,.033)],0x781707)
            continue
        lock(m,(s*.073,1.745,-.158),(s*.200,1.661,-.135),(s*.053,1.617,-.118),
             (s*.165,1.472,-.179),HAIR)
        lock(m,(s*.166,1.728,-.059),(s*.208,1.651,.036),(s*.090,1.575,-.004),
             (s*.237,1.478,-.045),0x711207)
        lock(m,(s*.128,1.726,.111),(s*.198,1.636,.053),(s*.110,1.592,.033),
             (s*.175,1.497,.088),0x781707)
    # A short, sharp fringe leaves the brows visible. On the parting
    # side a longer lock flicks out above the ear.
    swept(m,(-.047,1.777,.026,.104,.070),(-.152,1.687,.104,.070,.065),
          (-.227,1.538,.040),0x791305,wide)
    swept(m,(-.049,1.781,.059,.095,.071),(-.102,1.708,.146,.070,.041),
          (-.132,1.620,.140),0x891907,wide)
    swept(m,(.007,1.789,.054,.089,.068),(-.032,1.710,.157,.063,.043),
          (-.071,1.630,.172),0x791506,wide)
    swept(m,(.077,1.777,.066,.074,.067),(.043,1.696,.160,.056,.040),
          (-.005,1.607,.187),0x8b1707,wide)
    swept(m,(.095,1.760,.043,.067,.058),(.188,1.665,.062,.061,.080),
          (.282,1.530,.044),0x7c1106,wide)
    # Separate hooks turn the cowlick up and outward in silhouette.
    swept(m,(.008,1.753,.027,.085,.089),(.079,1.811,.043,.041,.062),
          (.121,1.887,.074),0x891706,wide)
    if wide:return
    lock(m,(-.007,1.800,.040),(.073,1.807,-.037),(.094,1.753,.078),
         (.221,1.770,.070),0x851306)


def sweater(x,y):
    # The dark stripe follows a V across the chest. Leave a pale welt
    # between the stripe and the blue shirt. Rib the elastic hem.
    d=abs(x-31.5)
    if y>=26:
        if y==26:return 0xa09b72
        return 0xb8b38c if x%3==1 else 0xcdc89e
    w=y+1.15*d
    if w<4 and d<4-y:return SKIN
    if w<8.0:return SHIRT
    if 9.25<=w<=11.0:return TRIM
    if 8.0<=w<9.25:return 0xffefc8
    if y>24:return 0xd7d3ab
    return VEST


def shirt(m,wide=False):
    if wide:
        m.joint=4
        a=m.loop(0,1.236,0,.084*1.03,.081,light(SKIN,.78),6)
        b=m.loop(0,1.447,.004,.080*1.03,.088,light(SKIN,.92),6)
        m.join([a[i] for i in (1,2,4,5)],[b[i] for i in (1,2,4,5)])
    else:neck(m,SKIN,1.03)
    # Broad shoulders, tapering to the lower rib. Cross the chest joint
    # above the waist so the V never creases during a throw.
    m.material=2
    prev=None
    for y,rx,rz,z,j,v,shade in (
            (.802,.213,.165,-.004,1,31,.94),
            (.861,.206,.164,-.004,1,27,.94),
            (.894,.211,.159,-.004,2,25,.91),
            (.985,.183,.134,0.,2,20,.94),
            (1.112,.212,.161,.006,3,12,1.),
            (1.265,.240,.139,-.011,3,4,1.04),
            (1.301,.140,.098,.003,3,0,1.10)):
        if wide and v in (27,25,20):continue
        m.joint=j
        ring=[]
        for i in range(11):
            a=(i-5)*tau/10
            x,front=sin(a),cos(a)
            dy=-.014*abs(x) if y>1.22 else 0.
            tone=(.92+.093*front-.08*x)*shade
            ring.append(m.point((x*rx,y+dy,z+rz*front),light(0xffffff,tone),i*6.30,v))
        if wide:ring=[ring[i] for i in (0,2,4,5,6,8,10)]
        if prev:m.join(prev,ring,False)
        prev=ring
    m.material=0
    m.joint=3
    if not wide:
        m.turn([(0,1.252,.002,.111,.093,0x3592bf),
                (0,1.311,.002,.092,.087,SHIRT)],8,tilt=-.27)
    for s in (-1,1):
        peak=(s*.078,1.315,.043)
        throat=(s*.009,1.244,.151)
        point=(s*.133,1.211,.130)
        fold=(s*.087,1.279,.130)
        if wide:
            m.patch([peak,throat,point,(s*.105,1.291,-.030)],SHIRT)
            continue
        m.patch([peak,throat,fold],0x64cdef)
        m.patch([peak,fold,point,(s*.105,1.291,-.030)],SHIRT)
        m.patch([fold,throat,(s*.100,1.252,.151),point],0x3094c2)
        m.patch([peak,fold,(s*.088,1.254,.156),point],0x82ddfe)


def sleeve(m,s,wide=False):
    j=10 if s<0 else 13
    prev=None
    for x,y,z,r,col,bone in [
            (.180,1.275,-.023,.062,0x81dcf9,8+(s>0)),
            (.221,1.227,-.024,.094,SHIRT,j),
            (.252,1.115,-.020,.096,0x50bde7,j),
            (.252,1.114,-.020,.069,0x36687c,j),
            (.266,1.029,-.017,.068,SKIN,weighted(j,j+1,.51)),
            (.280,.964,.010,.063,SKIN,j+1),
            (.287,.859,.043,.045,SKIN,weighted(j+1,j+2,.39)),
            (.296,.796,.063,.058,SKIN,j+2),
            (.299,.752,.080,.051,light(SKIN,.94),j+2),
            (.298,.736,.085,.029,light(SKIN,.82),j+2)]:
        if wide and y in (1.114,.964,.796,.736):continue
        m.joint=bone
        ring=m.loop(s*x,y,z,r,r*(1.14 if y<.86 else 1.08),col,5)
        if wide:
            if y==1.275:
                prev=[ring[0]]*4
                continue
            ring=[ring[i] for i in ((0,1,2,4) if s>0 else (0,1,3,4))]
        if prev:m.join(prev,ring)
        else:cap(m,ring)
        if y==(1.115 if wide else 1.114):ring=seam(ring,light(SKIN,.85))
        prev=ring
    cap(m,prev)
    if wide:return
    m.turn([(s*.271,.839,.080,.029,.036,SKIN),
            (s*.246,.788,.112,.023,.025,light(SKIN,.92)),
            (s*.250,.773,.111,0,0,SKIN)],4)


def trousers(m,s,wide=False):
    leg=16 if s<0 else 19
    # Soft folds flare at the boot top. Keep the shin and the shaft on
    # the same bone, with a rising weight on the instep at ankle height.
    prev=None
    for x,y,z,rx,rz,ink,bone in [
            (.091,.831,-.004,.094,.117,PANTS,1),
            (.094,.729,-.001,.111,.140,PANTS,leg),
            (.103,.606,.001,.104,.117,0x6c7575,leg),
            (.112,.417,.005,.099,.106,0x687373,weighted(leg,leg+1,.49)),
            (.116,.301,-.007,.108,.110,0x798583,leg+1),
            (.116,.274,-.008,.087,.092,0x454b50,leg+1),
            (.115,.122,-.014,.076,.087,0x21212e,weighted(leg+1,leg+2,.39)),
            (.116,.083,.051,.087,.157,0x272934,leg+2),
            (.116,.036,.066,.092,.173,0x141422,leg+2),
            (.116,.011,.066,.093,.175,0x22212d,leg+2)]:
        if wide and y in (.606,.274,.036):continue
        m.joint=bone
        ring=m.loop(s*x,y,z,rx,rz,ink,6,power=.78)
        if wide:
            indices=(1,2,4,5)
            if y==.831:indices=(0,2,3,5) if s>0 else (0,1,3,4)
            if y<.13:indices=(0,1,3,5)
            ring=[ring[i] for i in indices]
        if prev:m.join(prev,ring)
        if y==(.301 if wide else .274):ring=seam(ring,0x161726)
        prev=ring
    cap(m,prev)


def danny(m,wide=False):
    head(m,wide)
    hair(m,wide)
    shirt(m,wide)
    m.joint=1
    hips=[(0,.673,0,.064,.079,0x4e5559),(0,.822,-.005,.154,.118,PANTS)]
    if wide:
        # The side panels are inside the thighs in both stances.
        a,b=[m.loop(*row,6) for row in hips]
        for i,j in ((1,5),(2,4)):m.join([a[i],a[j]],[b[i],b[j]],False)
    else:m.turn(hips,6)
    for side in (-1,1):
        sleeve(m,side,wide)
        trousers(m,side,wide)
    if not wide:
        return b''.join(page(lambda x,y:portrait(x,y,i)) for i in range(3))+page(sweater)


def danny_keys():
    """His right fist drops over the belt while the left settles behind it."""
    import numpy as np
    from rig import pose,pose_arm
    p=pose('Breathing',0.)
    for s in (-1,1):
        hand=((s*.231,.919,.136 if s<0 else -.037),
              (s*.213,.790,.145 if s<0 else -.064),
              (s*.007,.004,.009),(s,.15,.015))
        pose_arm(p,1,s,'ball',tuple(map(np.array,hand)))
    lines=['// Generated by tools/characters/coach_danny.py. Chest-relative arms only.',
           'static const Key danny_hips[]={']
    for q,delta in p[8:16]:
        a=','.join(str(round(v*16384)) for v in q)
        b=','.join(str(round(v*4096)) for v in delta)
        lines.append('    {{%s},{%s},0},'%(a,b))
    return ('\n'.join(lines+['};',''])).encode('ascii')


def wide_danny(parts):
    """The 320-triangle field mesh shares Danny's full joints and atlas."""
    from .cast import Model
    m=Model()
    danny(m,wide=True)
    # Fail at conversion if future edits move a sleeve or stretch a UV seam
    # in one camera distance only. The two views must use the same rig.
    for slot,faces in enumerate(m.faces):
        n=7 if slot else 4
        source={v[:n] for tri in parts[slot] for v in tri}
        assert all(v[:n] in source for tri in faces for v in tri)
    return bytes(m.compile())
