"""Millsweet's professor, fitted to the shared field skeleton."""
from math import cos, pi, sin
from .cast import Model, light, mix
from .coach_body import cap, seam
from .coach_parts import lock, page
from rig import weighted


HAIR = 0x484957
SKIN = 0xf2b48d
KHAKI = 0xe0c287
TRIM = 0x5d6035
LEATHER = 0x442922


def portrait(x, y, frame):
    # Half a page wraps from the nose to each ear. Keep the narrowed
    # eyes, fine lines and speaking mouth visible through the wire rims.
    u = abs(x-31.5)
    skin = mix(0xffc9a0, 0xdf946d, (u-14)/19)
    ink = 0x492524
    a = (u-10.4)/5.8
    if abs(a) < 1:
        lid = 12.6-1.45*a+.85*a*a
        if frame == 1:
            if abs(y-lid-1.8+a*a) <= .83:
                return ink
        elif lid-.87 < y < lid+3.15*(1-a*a):
            if y < lid+.7 or abs(a+.06) < .25:
                return ink
            return 0xfff6d9
        if abs(y-16.9+.7*a*a) < .5:
            return 0xcb785a
    if 16 < u < 22 and abs(y-13.8+.29*(u-16)) < .55:
        return 0xba6f55
    if u < 9 and abs(y-19.8+.018*u*u) < 1.05:
        return 0xbe6e55
    if u < 6.8:
        lip = 24.1+.025*u*u
        if frame == 2 and lip-1.6 < y < 27.5-.067*u*u:
            return 0x782d2b if y < 26 else 0xe47465
        if abs(y-lip) < .86:
            return ink
        if u < 4.65 and y == 28:
            return 0xbc7153
    return skin


def glasses(m):
    # The rims sit just ahead of the eye sockets. Open centres let the
    # eyelids animate without swapping the gold frames or temple arms.
    frame = 0x824623
    for s in (-1, 1):
        rims = []
        for w in (.071, .054):
            ring = []
            for i in range(10):
                a = i*pi/5
                x = .103+w*cos(a)
                ring.append(m.point((s*x, 1.548+.88*w*sin(a), .282-.332*x),
                                    mix(frame, 0xffcf72, max(0., sin(a)*.81))))
            rims.append(ring)
        m.join(*rims)
        m.patch([(s*.167,1.558,.226),(s*.208,1.569,.134),
                 (s*.216,1.562,.028),(s*.218,1.545,.028),
                 (s*.205,1.551,.133),(s*.167,1.544,.226)],frame)
        m.patch([(s*.135,1.594,.24),(s*.148,1.582,.237),
                 (s*.122,1.569,.245)],0xfffbd8)
    m.patch([(-.046,1.565,.271),(.046,1.565,.271),(.045,1.547,.273),
             (-.045,1.547,.273)],frame)


def band(m,rows,count,wide,levels,indices,closed=False):
    if not wide:
        m.turn(rows,count,closed)
        return
    last = None
    for i in levels:
        ring = m.loop(*rows[i],count)
        row = [ring[t] for t in indices]
        if last:
            m.join(last,row)
        last = row
    if closed:
        cap(m,last)


def head(m,wide):
    m.joint = 5
    last = None
    for y, w, d, z, v, lum in (
            (1.296,.060,.071,.082,31,.83),
            (1.336,.108,.129,.066,29,.92),
            (1.419,.139,.171,.051,23,.96),
            (1.501,.187,.197,.034,18,1.),
            (1.584,.199,.191,.026,11,1.),
            (1.716,.217,.188,.015,2,1.02),
            (1.777,.188,.160,.016,0,1.)):
        if wide and y not in (1.336,1.501,1.584,1.716):
            continue
        front, back = [], []
        for i in range(7):
            a = (i-3)*pi/6
            x, f = sin(a), cos(a)
            front.append(m.point((w*x,y,z+d*f),light(0xffffff,lum*(.87+.14*f-.06*x)),10.5*i,v))
            back.append(m.point((w*x,y,z-d*f),light(SKIN,lum*(.84-.11*f-.06*x))))
        if wide:
            front = [front[i] for i in (0,2,3,4,6)]
            back = [back[i] for i in (0,3,6)]
        if last:
            m.material = 1
            m.join(last[0],front,False)
            m.material = 0
            m.join(last[1],back,False)
        last = front,back
    # Broad swept-up crest. The locks begin below the crown so its
    # silhouette stays solid in profile and from the gallery above.
    band(m,[(0,1.457,-.103,.132,.11,0x292933),
            (0,1.584,-.074,.216,.166,0x353440),
            (0,1.741,-.029,.252,.257,HAIR),
            (0,1.899,-.063,.257,.214,0x575b6e),
            (0,1.931,-.09,.145,.136,0x636779)],10,wide,(0,2,3),(0,2,3,5,7,8),True)
    for i,(x,h,z) in enumerate(((-.261,2.035,-.01),(-.141,1.996,-.072),
                                (.038,2.07,-.026),(.198,2.04,-.085),(.293,1.956,-.03))):
        u = -.207+.102*i
        a,b,c = ((u-.101,1.836,.161-abs(u)*.40),(u+.098,1.816,.17-abs(u)*.39),(u,1.86,-.257))
        if wide:
            m.patch([a,b,(x,h,z)],0x525366)
            if i%2==0:
                m.patch([a,c,(x,h,z)],0x414554)
        else:
            lock(m,a,b,c,(x,h,z),0x545969)
    for s in (-1,1):
        if not wide:
            m.round(s*.201,1.508,.054,.047,.067,.046,SKIN,5)
            m.patch([(s*.214,1.549,.087),(s*.232,1.512,.089),
                     (s*.205,1.472,.092)],0xbe704d)
            lock(m,(s*.175,1.753,.142),(s*.234,1.635,.068),
                 (s*.205,1.663,-.133),(s*.313,1.888,-.139),HAIR)
            lock(m,(s*.139,1.719,.159),(s*.234,1.697,.088),
                 (s*.196,1.634,-.008),(s*.192,1.51,.09),0x393846)
        # A raised brow and one thick, drooping lobe on each cheek.
        brow = [(s*.034,1.622,.235),(s*.109,1.706,.204),
                (s*.218,1.713,.117),(s*.193,1.675,.148),
                (s*.225,1.651,.113),(s*.156,1.626,.176)]
        m.patch(brow[::2] if wide else brow,0x34323e)
        band(m,[(s*.174,1.323,.207,.036,.047,0x242330),
                (s*.152,1.354,.220,.088,.092,0x373744),
                (s*.108,1.430,.235,.081,.091,HAIR),
                (s*.049,1.482,.250,.057,.078,0x626371),
                (s*.036,1.503,.238,.03,.051,HAIR)],6,wide,(1,3),(0,2,4),True)
    if not wide:
        glasses(m)
    band(m,[(0,1.437,.291,.039,.044,0xac5d49),
            (0,1.467,.303,.076,.073,0xe39a72),
            (0,1.521,.292,.069,.073,0xffce9e),
            (0,1.551,.251,.031,.041,0xffd2a8)],8,wide,(1,2),(0,2,4,6),True)


def shirt(x, y):
    u = abs(x-31.5)
    # Open collar, two flapped pockets, placket and tucked folds.
    if y < 14 and u < 9.4-.674*y:
        return 0xac6042 if y < 4 or u > 8.2-.674*y else SKIN
    if y <= 14:
        edge = 15+.45*y if y <= 5 else 11+.952*(14-y)
        if u < edge:
            if u > edge-1.5 or u < 10.5-.674*y or (y == 6 and u > 12):
                return 0x855933
            return 0xf4d99c
    if 6 <= u <= 18 and 14 <= y <= 21:
        if (u < 7 or u > 17 or y == 14 or abs(y-18+.17*abs(u-12)) < .6):
            return 0x85663b
        if y in (16,17) and abs(u-12) <= 1:
            return 0x342722
        return 0xf4db9e if y < 18 else 0xc5a66b
    if u < 1.1 and y >= 13:
        return 0x624428 if y in (15,16,23,24) else 0xa7804a
    if y > 26 and (abs(u-10-(y-26)*1.7) < 1 or abs(u-19+y-27) < 1):
        return 0xb18b51
    return KHAKI


def torso(m,wide):
    m.joint = 4
    band(m,[(0,1.23,.01,.092,.093,0xb16548),(0,1.402,.018,.10,.089,SKIN)],6,wide,(0,1),(0,2,4))
    last = None
    for y, w, d, z, joint, v in (
            (.823,.205,.165,.012,1,31),
            (.878,.236,.199,.022,2,28),
            (1.022,.224,.186,.023,weighted(2,3,.67),19),
            (1.174,.245,.157,.014,3,9),
            (1.259,.255,.145,-.022,3,4),
            (1.304,.093,.090,.004,3,0)):
        if wide and y not in (.823,1.022,1.259):
            continue
        m.joint = joint
        front, back = [], []
        for i in range(7):
            a = (i-3)*pi/6
            x, f = sin(a),cos(a)
            h = y-(.023*abs(x) if y > 1.24 else 0)
            front.append(m.point((x*w,h,z+f*d),light(0xffffff,.87+.135*f-.061*x),10.5*i,v))
            back.append(m.point((x*w,h,z-f*d),light(KHAKI,.864-.052*f-.082*x)))
        if wide:
            front = [front[i] for i in (0,2,3,4,6)]
            back = [back[i] for i in (0,3,6)]
        if last:
            m.material = 2
            m.join(last[0],front,False)
            m.material = 0
            m.join(last[1],back,False)
        last = front,back
    if wide:
        cap(m,front+[back[1]],KHAKI)
    m.joint = 1
    band(m,[(0,.622,0,.209,.161,0xb08e56),(0,.713,.007,.252,.184,KHAKI),
            (0,.791,.01,.214,.172,KHAKI)],10,wide,(0,2),(0,2,3,5,7,8),not wide)
    band(m,[(0,.767,.009,.236,.197,0x2d1d18),(0,.842,.009,.231,.192,LEATHER)],
         10,wide,(0,1),(0,2,3,5,7,8))
    m.patch([(-.069,.768,.216),(.069,.768,.216),(.069,.835,.216),(-.069,.835,.216)],0xb2c6c4)
    if wide:
        return
    for s in (-1,1):
        m.patch([(s*.123,.770,.175),(s*.156,.77,.149),
                 (s*.156,.85,.149),(s*.123,.85,.175)],0xcba667)


def arm(m, s, wide):
    j = 10 if s < 0 else 13
    last = None
    for x,y,z,w,d,joint,c in (
            (.141,1.255,-.014,.092,.094,8+(s>0),KHAKI),
            (.218,1.209,-.022,.109,.125,j,KHAKI),
            (.252,1.156,-.021,.109,.119,j,KHAKI),
            (.256,1.102,-.017,.118,.122,j,TRIM),
            (.256,1.101,-.017,.071,.078,j,TRIM),
            (.303,1.002,-.017,.081,.083,weighted(j,j+1,.57),SKIN),
            (.276,.943,.008,.067,.066,j+1,SKIN),
            (.287,.856,.042,.048,.051,j+1,SKIN),
            (.293,.796,.062,.054,.058,j+2,SKIN),
            (.300,.694,.083,.038,.047,j+2,0xd89170)):
        if wide and y in (1.101,.943,.796):
            continue
        m.joint = joint
        row = m.loop(s*x,y,z,w,d,c,6)
        if wide:
            if not last:
                last=[row[3]]*3
                continue
            row = [row[i] for i in (1,3,5)]
        if last:
            if c == TRIM:
                last = seam(last,TRIM)
            m.join(last,row)
        else:
            cap(m,row)
        last = row
    if not wide:
        cap(m,last)
        m.round(s*.261,.79,.108,.029,.039,.026,SKIN,4)


def leg(m, s, wide):
    j = 16 if s < 0 else 19
    last = None
    for x,y,z,w,d,joint,c in (
            (.109,.748,.007,.124,.152,1,0xb99862),
            (.145,.634,.00,.143,.163,weighted(1,j,.47),KHAKI),
            (.186,.568,.009,.162,.16,j,KHAKI),
            (.198,.478,.006,.164,.168,j,TRIM),
            (.198,.478,.006,.091,.101,j,0x995f43),
            (.221,.401,.009,.096,.105,weighted(j,j+1,.69),SKIN),
            (.207,.278,.004,.081,.083,j+1,SKIN),
            (.206,.27,.002,.094,.098,j+1,0xfff6d7),
            (.195,.171,-.007,.092,.096,weighted(j+1,j+2,.56),0xf4edd7),
            (.204,.159,.011,.117,.133,j+2,LEATHER),
            (.236,.093,.064,.182,.181,j+2,0x54312a),
            (.238,.037,.067,.185,.187,j+2,0x40251f),
            (.238,.012,.067,.184,.185,j+2,0x26181c)):
        if wide and y in (.634,.278,.159,.037):
            continue
        if wide and y==.478 and c!=TRIM:
            last=seam(last,SKIN)
            continue
        m.joint = joint
        row = m.loop(s*x,y,z,w,d,c,6,power=.71 if y < .2 else .90)
        if wide:
            row = [row[i] for i in ((0,1,3,5) if y < .20 else (1,3,5))]
        if last:
            if c in (TRIM,LEATHER) or (wide and y==.093):
                last = seam(last,TRIM if c==TRIM else LEATHER)
            if wide and y==.171:
                last=seam(last,0xfff5da)
                last=[last[0],last[0],last[1],last[2]]
            m.join(last,row)
        last = row
    if not wide:
        cap(m,last,0x251720)


def quackenpoker(m,wide=False):
    head(m,wide)
    torso(m,wide)
    for s in (-1,1):
        arm(m,s,wide)
        leg(m,s,wide)
    if not wide:
        return b''.join(page(lambda x,y: portrait(x,y,i)) for i in range(3))+page(shirt)


def wide_professor():
    """Keep each cuff, wrist and shoe connected in the field view."""
    m=Model()
    quackenpoker(m,wide=True)
    return m


def clasped_keys():
    """Bend the elbows outward and overlap the hands behind the shirt."""
    import numpy as np
    from rig import pose, pose_arm
    p = pose('Breathing',0.)
    for s in (-1,1):
        wrist = (.128*s,.936+.019*s,-.261-.012*s)
        tip = (-.032*s,.925+.024*s,-.264-.019*s)
        shoulder = (.061*s,-.024,-.025)
        elbow = (s,-.46,.145)
        pose_arm(p,1,s,'ball',tuple(map(np.array,(wrist,tip,shoulder,elbow))))
    lines = ['// Generated by tools/characters/coach_quackenpoker.py. Chest-relative arms.',
             'static const Key quackenpoker_clasped[]={']
    for q,delta in p[8:16]:
        a = ','.join(str(round(v*16384)) for v in q)
        b = ','.join(str(round(v*4096)) for v in delta)
        lines.append('    {{%s},{%s},0},'%(a,b))
    return ('\n'.join(lines+['};',''])).encode('ascii')
