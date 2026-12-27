"""Route swimmers. Fit a cropped cut, race goggles and two-piece swim kit
to the existing Beauty face, leg sockets and sculling animation.
"""
from math import cos, sin, tau

from .cast import Model, channels, color, light
from .coach_body import SKIN, arm, cap, neck, seam, torso
from .coach_parts import lock, page, put_face, swim_eyes
from .coach_wardrobe import KITS
from rig import weighted

ROYAL = 0x2056bb
NAVY = 0x122f67
TRIM = 0x72e9fa
SKY = 0xe4ffff
SKIN_TONE = SKIN[1]
MASS = .972


def pixie(m):
    # The lower rings dip steeply behind the ears, then change slope
    # at the temples. Leave the forehead clear below the goggle rims.
    m.joint=5
    prev=None
    for x,y,z,w,d,rise,shade in [
            (.005,1.478,-.093,.175,.136,.154,0x92552d),
            (.000,1.540,-.073,.251,.197,.154,0xd99336),
            (.000,1.628,-.046,.283,.248,.082,0xf3b542),
            (.009,1.751,-.046,.286,.268,.034,0xffcd56),
            (.024,1.841,-.040,.257,.244,.010,0xffdb69),
            (.036,1.924,-.050,.157,.159,.003,0xffeb91),
            (.043,1.950,-.074,.032,.054,.000,0xffef98)]:
        row=[]
        for i in range(12):
            a=tau*i/12
            f,u=cos(a),sin(a)
            dy=rise*f+(.012 if i%2 and y<1.630 else 0)
            if y>=1.841:
                # Break up the round cap over the strap.
                dy+=.015*sin(3*a+1.7*y)
                if i%3==1:dy-=.021
            ridge=1.+(.051 if i%2 else -.045) if f<.52 else 1.
            row.append(m.point((x+w*u,y+dy,z+d*f),light(shade,(.95+.09*f-.073*u)*ridge)))
        if prev:m.join(prev,row)
        else:cap(m,row)
        prev=row
    cap(m,prev)
    # Part at her left temple and sweep three short locks across the
    # forehead. Cut the ends at different lengths around the cheek.
    lock(m,(.124,1.794,.165),(.042,1.790,.251),(-.053,1.728,.152),
         (-.162,1.638,.213),0xffcf4f)
    lock(m,(.028,1.766,.217),(-.080,1.750,.236),(-.148,1.715,.112),
         (-.227,1.609,.154),0xffce52)
    lock(m,(.061,1.791,.220),(.175,1.784,.180),(.161,1.675,.083),
         (.225,1.621,.136),0xffd65e)
    lock(m,(.084,1.771,.194),(.058,1.731,.237),(-.015,1.691,.181),
         (-.086,1.656,.217),0xffdc6b)
    for s in (-1,1):
        lock(m,(s*.195,1.726,.184),(s*.277,1.718,.076),
             (s*.222,1.657,.001),(s*.224,1.511,.115),0xffc84d)
        lock(m,(s*.278,1.701,.055),(s*.277,1.656,-.124),
             (s*.223,1.574,-.142),(s*.308,1.547,-.122),0xf5b545)
        lock(m,(s*.273,1.604,-.089),(s*.201,1.585,-.243),
             (s*.201,1.489,-.162),(s*.276,1.433,-.184),0xf8b747)
        lock(m,(s*.203,1.573,-.253),(s*.086,1.518,-.303),
             (s*.095,1.400,-.157),(s*.185,1.364,-.242),0xe5a03f)
        lock(m,(s*.126,1.712,-.252),(s*.258,1.681,-.162),
             (s*.114,1.566,-.173),(s*.237,1.502,-.246),0xffce53)
        lock(m,(s*.145,1.928,-.069),(s*.184,1.859,-.184),
             (s*.122,1.769,-.130),(s*.292,1.811,-.128),0xffdb65)
    lock(m,(-.072,1.931,.030),(.163,1.913,-.018),(.012,1.880,-.160),
         (.233,1.973,-.146),0xffdc69)
    lock(m,(-.042,1.947,-.059),(.077,1.914,-.159),(-.121,1.873,-.176),
         (-.121,1.939,-.254),0xffd061)


def goggles(m):
    # The strap follows the hair down behind the ears. The blue lenses
    # sit above the brows, so the three expression pages stay visible.
    m.joint=5
    m.turn([(0,1.673,-.036,.296,.290,0x13254f),
            (0,1.720,-.037,.300,.294,0x295398)],12,tilt=.271)
    for s in (-1,1):
        def rim(w,h,d,material):
            ring=[]
            for i in range(10):
                a=tau*i/10
                x=.114+w*cos(a)
                y=h*sin(a)
                ring.append(m.point((s*x,1.771+y-.07*x,d-.345*x-.22*y),
                                    light(material,.92+.27*sin(a))))
            return ring
        outside=rim(.113,.079,.296,0x121a3d)
        seal=rim(.091,.059,.315,0x234782)
        ice=rim(.080,.050,.319,0x228cdf)
        m.join(outside,seal)
        m.join(seal,ice)
        cap(m,ice)
        def p(x,y):return s*x,1.771+y-.07*x,.325-.345*x-.22*y
        m.patch([p(.062,.013),p(.095,.042),p(.136,.043),p(.096,.010)],SKY)
        m.patch([p(.131,-.026),p(.178,.005),p(.166,-.018)],TRIM)
    m.patch([(-.034,1.758,.297),(-.037,1.785,.296),(.037,1.785,.296),
             (.034,1.758,.297)],0x172d5a)


def fabric(x,y):
    # The rear straps angle in towards the shoulder blades. A white
    # piping line and aqua stripe carry across the back and waistband.
    a=abs(x-31.5)
    side=abs(a-16.)
    if y>=27:
        return (TRIM,SKY,NAVY,ROYAL,ROYAL)[y-27]
    if y<=7:
        centre=7.6-.20*y if a<16 else 23.4+.74*y
        edge=abs(a-centre)-(1.9+.082*y+max(0,y-4)**2*.51)
        if edge>.5:return SKIN_TONE
        if edge>-.64:return SKY
        return ROYAL
    if y<=14:
        if y==14:return NAVY
        if y>=12.5:return TRIM
        if side<2:return NAVY
        if abs(side-(2.5+1.32*(12-y)))<1.05:return TRIM if y<11 else SKY
        return ROYAL
    return SKIN_TONE


def suit(x,y):
    if y>=13:return fabric(x,y)
    # Subpixel coverage keeps the straps continuous in trainer closeups.
    samples=[channels(fabric(x+u,y+v)) for u in (-.33,0,.33) for v in (-.33,0,.33)]
    return color(*(sum(c)/9 for c in zip(*samples)))


def legs(m):
    # Continue the hip loop exactly where the torso texture ends. Each
    # half splits into its own leg, with the inner seam shared by both.
    m.joint=1
    belt=m.loop(0,.772,-.005,.205*MASS,.139*MASS,ROYAL,8)
    for s in (-1,1):
        thigh=16 if s<0 else 19
        m.joint=weighted(1,thigh,.36)
        rim=m.loop(.102*s,.714,-.004,.103,.128,ROYAL,6)
        # Lift the side hem. The centre of the shared seam stays on the
        # pelvis until the two upper leg joints start moving apart.
        rim=[(x,y+round(66*s*sin(i*tau/6)),z,j,c,u,v)
             for i,(x,y,z,j,c,u,v) in enumerate(rim)]
        m.joint=1
        inner=[m.point((0,.677,z),NAVY) for z in (-.048,.048)]
        top=[belt[i%8] for i in (0,s,2*s,3*s,4)]
        edge=[rim[i%6] for i in (0,s,2*s,3*s)]
        m.join(top[:2],edge[:2],False)
        m.triangle(top[1],top[2],edge[1])
        m.triangle(top[2],edge[1],edge[2])
        m.triangle(top[2],top[3],edge[2])
        m.join(top[3:],edge[2:],False)
        for i,j,q in [(0,-s,1),(3*s,4*s,0)]:
            anchor=top[0 if q else -1]
            m.triangle(anchor,rim[i%6],rim[j%6])
            m.triangle(anchor,rim[j%6],inner[q])
        m.join(inner,[rim[(4*s)%6],rim[(5*s)%6]],False)
        prev=seam(rim,SKIN_TONE)
        for y,z,w,d,j in [
                (.574,.002,.094,.109,thigh),
                (.423,.009,.067,.079,weighted(thigh,thigh+1,.48)),
                (.315,-.009,.076,.078,thigh+1),
                (.122,-.018,.046,.059,thigh+1),
                (.082,-.017,.052,.060,thigh+2)]:
            m.joint=j
            ring=m.loop(s*.102,y,z,w,d,SKIN_TONE,6)
            m.join(prev,ring)
            prev=ring
        sandal(m,.102*s)


def sandal(m,x):
    m.turn([(x,.014,.038,.085,.147,NAVY),(x,.042,.038,.087,.149,TRIM)],
           8,True,power=.72)
    m.turn([(x,.041,.037,.078,.136,light(SKIN_TONE,.81)),
            (x,.071,.052,.076,.118,SKIN_TONE),
            (x,.107,.001,.055,.079,SKIN_TONE)],6,True,power=.78)
    def arc(z,y,col):
        return [m.point((x+.085*sin(a),.042+y*cos(a),z),light(col,1.-.22*abs(sin(a))))
                for a in (-tau/4,-tau/8,0,tau/8,tau/4)]
    rear=arc(.051,.082,ROYAL)
    centre=arc(.105,.063,ROYAL)
    m.join(rear,centre,False)
    m.join(seam(centre,SKY),arc(.123,.055,SKY),False)


def swimmer_female(m):
    pages=swim_eyes(put_face(m,6,.968,.009,0xffe3c3))
    pixie(m)
    goggles(m)
    k=KITS[39]
    neck(m,SKIN_TONE,MASS)
    torso(m,k,'SwimmerF',True,MASS)
    for s in (-1,1):
        arm(m,k,'SwimmerF',s,True,MASS)
    legs(m)
    return pages+page(suit)


def wide_swimmer_female():
    # At shore distance a collapsed wrist or strap costs more than a
    # missing cheek plane. Preserve those silhouettes with simple loops.
    m=Model()
    put_face(m,6,.968,.009,0xffe3c3,far=True)
    m.joint=5
    lower=m.loop(0,1.520,-.078,.227,.198,0xd99439,8,tilt=.87)
    crown=m.loop(.007,1.717,-.05,.288,.273,0xffce4b,8,tilt=.21)
    high=m.loop(.024,1.897,-.047,.227,.199,0xffda66,8)
    peak=m.loop(.041,1.964,-.067,0,0,0xffe685,8)
    m.join(lower,crown)
    m.join(crown,high)
    m.join(high,peak)
    cap(m,lower)
    m.turn([(0,1.673,-.042,.309,.290,0x10264a),
            (0,1.730,-.042,.310,.297,0x284570)],8,tilt=.265)
    for s in (-1,1):
        def glass(x,y):
            return s*x,1.763+y,.323-.34*x-.25*y
        lens=[m.point(glass(.114+.111*cos(i*tau/6),.090*sin(i*tau/6)),
                      0x13316e if i>3 else 0x1a75ba) for i in range(6)]
        cap(m,lens)
        m.patch([(s*.070,1.776,.304),(s*.087,1.811,.290),
                 (s*.143,1.805,.270),(s*.115,1.770,.290)],SKY)
        m.patch([(s*.080,1.797,.231),(s*.264,1.731,.066),
                 (s*.207,1.572,.141)],0xffd963)
        m.patch([(s*.261,1.623,-.104),(s*.095,1.586,-.283),
                 (s*.236,1.399,-.210)],0xf7b441)
    m.joint=4
    m.turn([(0,1.235,0,.082,.087,light(SKIN_TONE,.75)),
            (0,1.434,0,.085,.090,SKIN_TONE)],4)
    m.material=2
    prev=None
    for y,j,w,d in [(.772,1,.199,.135),(.948,2,.151,.132),
                    (1.12,3,.198,.170),(1.241,3,.238,.140),(1.302,3,.099,.085)]:
        m.joint=j
        row=[]
        for i in range(7):
            a=(i-3)*tau/6
            row.append(m.point((w*sin(a),y,d*cos(a)-.006),
                               light(0xffffff,.89+.11*cos(a)-.09*sin(a)),
                               i*10.5,31*(1.304-y)/.532))
        if prev:m.join(prev,row,False)
        prev=row
    m.material=0
    m.joint=1
    lo=m.loop(0,.697,-.006,.195,.122,NAVY,6)
    m.join(lo,m.loop(0,.772,-.006,.199,.135,ROYAL,6))
    cap(m,lo)
    for s in (-1,1):
        arm_j=10 if s<0 else 13
        leg_j=16 if s<0 else 19
        prev=None
        for x,y,z,r,j in [(.172,1.275,-.021,.04,8+(s>0)),
                          (.220,1.204,-.028,.077,arm_j),
                          (.266,1.031,-.019,.056,weighted(arm_j,arm_j+1,.51)),
                          (.285,.868,.046,.040,arm_j+1),
                          (.295,.793,.073,.059,arm_j+2),
                          (.299,.723,.085,0,arm_j+2)]:
            m.joint=j
            row=m.loop(s*x,y,z,r,r*1.18,SKIN_TONE,4)
            if prev:m.join(prev,row)
            prev=row
        prev=None
        for y,z,w,d,j in [(.721,-.004,.095,.115,weighted(1,leg_j,.32)),
                          (.423,.009,.069,.078,weighted(leg_j,leg_j+1,.48)),
                          (.311,-.011,.076,.076,leg_j+1),
                          (.086,-.017,.049,.061,leg_j+1)]:
            m.joint=j
            row=m.loop(s*.102,y,z,w,d,SKIN_TONE,4,shift=tau/8,power=.594)
            if prev:m.join(prev,row)
            prev=row
        m.joint=leg_j+2
        shoe=m.loop(s*.102,.017,.038,.091,.155,NAVY,5,power=.68)
        sole=m.loop(s*.102,.048,.038,.087,.150,0x289dd1,5,power=.68)
        m.join(shoe,sole)
        cap(m,shoe)
        m.join(seam(sole,SKIN_TONE),m.loop(s*.102,.099,.018,.060,.115,SKIN_TONE,5))
        def strap(z):
            return [m.point((s*.102+x,y,z),light(ROYAL,1.14 if x==0 else .89))
                    for x,y in [(-.091,.042),(0,.129),(.091,.042)]]
        m.join(strap(.049),strap(.124),False)
    return bytes(m.compile())
