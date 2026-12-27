"""Dr Namba's radio-lab outfit and behind-the-back stance, in field bind space."""
from math import cos, sin, pi

from .cast import light, mix
from .coach_parts import lock, page
from rig import weighted


HAIR = 0xcd6847
SKIN = 0xffce9e
COAT = 0xfffdf8
PANTS = 0x93799e
SHOE = 0x282337


def portrait(x, y, frame):
    # The middle of the 64x32 page faces the camera. The sides turn
    # around the temples. Keep the brow sharp on all three face pages.
    u = abs(x-31.5)
    ink = 0x4e2922
    skin = 0xffdbac
    if u > 23:
        return mix(skin, 0xf8b986, (u-23)/9)
    if y > 21:
        a = u/10.25
        if a < 1:
            lip = 23.5 - 1.20*a*a
            if frame == 2 and lip-.48 < y < lip+5.2*(1-a*a)**.5:
                if y < lip+.94:
                    return 0xfff8de
                return 0xe37068 if y > lip+2.55 else 0x701f2c
            if lip-.37 < y < lip+2.44*(1-a*a):
                return 0xfff9e2 if a < .79 and y < lip+1.86 else 0x652b2b
    a = (u-3.6)/13.3
    brow = 16.1-6.65*a
    if .03 < a < 1.16 and brow-1.9+.32*a < y <= brow:
        return 0x95462f if y > brow-.86 else HAIR
    if 0 <= a < 1:
        base = 18.8-.59*a+.49*sin(pi*a)
        if frame == 1:
            if abs(y-base+1.65*sin(pi*a)) < .84:
                return ink
        elif brow < y < base:
            if y < brow+.75 or y > base-.64 or a > .95:
                return 0x64382c
            if ((u-9.75)/1.33)**2+((y-16.)/2.74)**2 < 1:
                return 0x251d26
            return 0xfffff4
    if 16 < u < 21 and 18.7 < y < 19.6:
        return 0xd38565
    return skin


def head(m):
    m.joint = 5
    # A high bare dome, inset temples and a tapering jaw. Wrap the
    # portrait only over the front half so the nape needs no texture.
    last = None
    for y, r, d, z, v, shade in (
            (1.346, .057, .061, .051, 31, .81),
            (1.383, .108, .134, .043, 28, .90),
            (1.462, .181, .178, .022, 22, 1.00),
            (1.568, .209, .199, .013, 15, 1.03),
            (1.664, .205, .198, .003, 8, 1.04),
            (1.748, .145, .148, -.004, 3, 1.09),
            (1.790, .068, .081, -.001, .4, 1.13),
            (1.799, 0, 0, .000, 0, 1.13)):
        arc = []
        back = []
        for i in range(7):
            a = (i-3)*pi/6
            x, f = sin(a), cos(a)
            tone = (.87+.117*f-.056*x)*shade
            arc.append(m.point((r*x, y, z+d*f), light(0xffffff, tone), i*10.50, v))
            back.append(m.point((r*x, y, z-d*f), light(SKIN,(.83-.09*f-.06*x)*shade)))
        if last:
            m.material = 1
            m.join(last[0], arc, False)
            m.material = 0
            m.join(last[1], back, False)
        last = arc, back

    for s in (-1, 1):
        m.round(s*.203,1.501,.057,.043,.061,.041,0xf4b082,5)
        m.patch([(s*.207,1.536,.095),(s*.228,1.506,.095),
                 (s*.205,1.478,.097)],0xd78c63)
        # Side whiskers sweep down across the cheeks. Place the tips
        # ahead of the ears, and leave the grin free to animate.
        for i,(x,y,z) in enumerate(((.244,1.410,.172),(.239,1.373,.166),(.207,1.393,.184))):
            u = .02*i
            lock(m,(s*.010,1.503-.019*i,.225),
                 (s*(.111+u),1.513-.039*i,.222-.010*i),
                 (s*.028,1.456-.006*i,.202),
                 (s*x,y,z),light(HAIR,1.16-.14*i))
        # Sweep the hair back in three broad, stepped fans. A shared
        # temple fills the valleys between tips in front and profile.
        m.turn([(s*.166,1.468,-.028,.042,.075,0x8e392d),
                (s*.202,1.559,-.052,.100,.151,0xb65438),
                (s*.224,1.650,-.063,.107,.158,HAIR),
                (s*.228,1.726,-.055,.051,.112,0xdf865c)],6)
        for i,(tx,ty,tz) in enumerate(((.285,1.761,-.081),(.376,1.720,-.053),
                                      (.341,1.611,-.113),(.294,1.538,-.175))):
            a = (s*.160,1.707-.046*i,.095-.012*i)
            b = (s*.220,1.580-.029*i,.117-.012*i)
            c = (s*.190,1.532-.012*i,-.178)
            lock(m,a,b,c,(s*tx,ty,tz),light(HAIR,1.11-.053*i))
        # Short swept tufts on the back of the head.
        lock(m,(s*.174,1.690,-.113),(s*.183,1.505,-.114),
             (.0,1.535,-.174),(s*.300,1.633,-.227),0xbf593c)
        lock(m,(0.,1.61,-.182),(s*.157,1.65,-.146),
             (s*.138,1.47,-.126),(s*.194,1.478,-.199),0xaf4c32)
    # A rounded projecting nose over the junction of the two whiskers.
    m.turn([(0,1.461,.211,.019,.016,0xbe6a51),
            (0,1.483,.227,.042,.036,0xf0ab79),
            (0,1.511,.224,.037,.031,0xffdfac),
            (0,1.55,.197,.015,.012,SKIN)],6,True)


def shirt(x, y):
    # Texture the open front, including a small shadow under each lapel.
    u = abs(x-31.5)
    spread = 10.4 + .12*y
    if u > spread:
        lapel = 16.6+.38*min(y,7) if y < 9 else 23.8-.46*y
        if u < lapel and y < 23:
            if u > lapel-1.4 or y == 8 and u > 15:
                return 0xa2a1b3
            return 0xfafaff
        if y >= 21 and y <= 23 and 21 < u < 29:
            return 0xd4cdd7 if y == 23 else 0xfffbf8
        return 0xedeffa
    if u > spread-1:
        return 0xb4b6c6
    if y >= 28:
        if 4 <= u <= 5:
            return 0x675773
        return 0xc64a0b if u < 4 else 0x1e1828
    if (y < 6 and u < 4.65-abs(y-2)*.7) or (5 <= y <= 25 and u < min(2.4+.102*y, (26-y)*1.6)):
        return 0xc64913 if y == 5 or x > 34 else 0xf4640b
    if y < 6 and abs(u-1.25*y) < 1:
        return 0x58525d
    return 0x252332


def coat(m):
    m.joint = 4
    m.turn([(0,1.257,.002,.092,.077,0x1f1a2b),
            (0,1.335,.002,.090,.081,0x383643),
            (0,1.346,.008,.081,.074,0xd88c69),
            (0,1.409,.008,.075,.068,SKIN)],7)
    front = None
    rear = None
    for y,w,d,z,j,v in ((.785,.196,.150,-.003,1,31),(.874,.183,.135,-.006,2,27),
                        (1.105,.203,.149,.002,3,13),(1.234,.245,.135,-.012,3,5),
                        (1.292,.109,.093,.001,3,0)):
        m.joint = j
        a,b = [],[]
        for i in range(7):
            arg = (i-3)*pi/6
            u,f = sin(arg),cos(arg)
            p = (u*w, y-(.020*abs(u) if y>1.22 else 0), z+d*f)
            a.append(m.point(p, light(0xffffff,.90+.123*f-.075*u), i*10.5,v))
            b.append(m.point((p[0],p[1],z-d*f),light(COAT,.86-.033*f-.069*u)))
        if front:
            m.material = 2
            m.join(front,a,False)
            m.material = 0
            m.join(rear,b,False)
        front,rear = a,b
    m.joint = 1
    m.turn([(0,.688,-.001,.18,.133,0x816b8b),
            (0,.791,-.001,.181,.133,PANTS)],8,True)
    # The coat skirts open toward the knees. Weight each flap towards
    # the thigh underneath and keep the centre seam on the hips.
    last = None
    for y, w, d, a0, k, ink in ((.797,.211,.157,.55,0,COAT),
                                (.660,.247,.209,.55,.38,0xf7f5fc),
                                (.391,.295,.265,.55,.59,0xeee9f5)):
        row = []
        for i in range(11):
            a = a0+(2*pi-2*a0)*i/10
            u,f = sin(a), cos(a)
            wgt = k*min(1,2.5*abs(u))
            thigh = 16 if u<0 else 19
            m.joint = weighted(1,thigh,wgt) if k else 1
            if f<-.08 and y<.6:
                m.joint = weighted(1,thigh+1,.58*min(1,2.5*abs(u)))
            row.append(m.point((w*u,y,d*f),
                               light(ink,.925+.076*f-.103*u)))
        if last:
            m.join(last,row,False)
        last = row


def arm(m, s):
    bone = 10 if s < 0 else 13
    prev = None
    for x,y,z,w,d,j,col in (
            (.167,1.268,-.016,.058,.066,8+(s>0),COAT),
            (.221,1.221,-.021,.085,.102,bone,COAT),
            (.265,1.04,-.021,.081,.090,weighted(bone,bone+1,.48),0xe8e8ed),
            (.268,1.006,-.010,.085,.091,bone+1,0xd7d5dd),
            (.286,.861,.042,.071,.074,weighted(bone+1,bone+2,.40),COAT),
            (.287,.842,.050,.070,.072,bone+2,0xdcd8de),
            (.287,.842,.050,.044,.047,bone+2,0xc9a28c),
            (.293,.794,.065,.049,.059,bone+2,SKIN),
            (.297,.742,.083,.044,.050,bone+2,0xf4b687),
            (.302,.728,.088,0,0,bone+2,0xd88e6f)):
        m.joint = j
        row = m.loop(s*x,y,z,w,d,col,6)
        if prev:
            m.join(prev,row)
        prev = row
    m.turn([(s*.265,.824,.080,.025,.035,SKIN),
            (s*.246,.781,.119,.021,.023,0xf5af7b),
            (s*.249,.772,.12,0,0,0xcc8362)],4)


def leg(m,s):
    j = 16 if s<0 else 19
    ankle = weighted(j+1,j+2,.35)
    prev = None
    for y,x,z,w,d,bone,c in (
            (.776,.094,.000,.089,.096,1,PANTS),
            (.674,.103,.000,.092,.101,weighted(1,j,.34),0xa58da9),
            (.514,.103,.004,.084,.093,weighted(1,j,.475),PANTS),
            (.423,.103,.006,.076,.080,weighted(1,j,.64),PANTS),
            (.328,.103,-.005,.078,.085,weighted(1,j+1,.78),0x907597),
            (.225,.112,-.005,.087,.097,weighted(1,j+1,.92),0x7b6785),
            (.180,.118,-.013,.098,.108,weighted(1,j+1,.95),0xa086a4),
            (.126,.106,.002,.091,.112,ankle,0x8a7296),
            (.122,.106,-.006,.078,.096,ankle,SHOE),
            (.077,.110,.048,.093,.169,j+2,0x392e48),
            (.026,.111,.058,.097,.170,j+2,SHOE),
            (.009,.111,.058,.096,.170,j+2,0x141223)):
        m.joint = bone
        row = m.loop(s*x,y,z,w,d,c,6,power=.82 if y<.4 else 1.)
        if prev:
            m.join(prev,row)
        prev = row
    from .coach_body import cap
    cap(m,prev,0x15121a)


def namba(m):
    head(m)
    coat(m)
    for s in (-1,1):
        arm(m,s)
        leg(m,s)
    return b''.join(page(lambda x,y: portrait(x,y,i)) for i in range(3))+page(shirt)


def namba_keys():
    """Fold the wrists behind the waist without changing the throwing rig."""
    import numpy as np
    from rig import pose, pose_arm
    p = pose('Breathing',0.)
    for s in (-1,1):
        wrist = (.067*s,.972+.017*s,-.217)
        tip = (-.068*s,.956+.012*s,-.224-.022*s)
        shoulder = (-.004*s,0,-.026)
        elbow = (.83*s,-.88,-.59)
        pose_arm(p,1,s,'ball',tuple(map(np.array,(wrist,tip,shoulder,elbow))))
    lines = ['// Generated by tools/characters/coach_namba.py. Chest-relative arms only.',
             'static const Key namba_clasped[]={']
    for q,delta in p[8:16]:
        a = ','.join(str(round(v*16384)) for v in q)
        b = ','.join(str(round(v*4096)) for v in delta)
        lines.append('    {{%s},{%s},0},'%(a,b))
    return ('\n'.join(lines+['};',''])).encode('ascii')
