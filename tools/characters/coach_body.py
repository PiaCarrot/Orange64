"""Fit the wardrobe to the retargeted trainer skeleton, in bind space.

The shoulders end on the arm joint, and each cuff shares a ring of
positions with the skin underneath. The skirt lining hides the upper
thighs. Its hem follows both leg bones even when the trainer takes a step.
"""
from math import cos, sin, tau

from .cast import clamp, light, mix
from rig import weighted

INK = 0x27243a
BONE = 0xfffaeb
SKIN = (0xffd9bb, 0xfbc293, 0xb87654)
GIRLS = {'long','pony','tails','side','bob','capf'}


def cap(m, ring, color=None):
    if color is not None:
        ring = [v[:4]+(color,0,0) for v in ring]
    for i in range(1,len(ring)-1):
        m.triangle(ring[0],ring[i],ring[i+1])


def spectacles(m, height=1.57, width=.096, depth=.259, tint=INK, shade=None):
    # Narrow rims arch around the cheeks. Leave the lenses open so
    # blinking and dialogue expressions are still readable through them.
    m.joint=5
    for sign in (-1,1):
        def rim(factor,ink):
            row=[]
            for i in range(10):
                a=i*tau/10
                x=.108+width*factor*cos(a)
                row.append(m.point((sign*x,height+width*.84*factor*sin(a),
                                    depth-.277*x),light(ink,.91+.23*sin(a))))
            return row
        outer,inner=rim(1.,tint),rim(.81,tint)
        m.join(outer,inner)
        if shade is not None:
            cap(m,inner,shade)
            m.patch([(sign*.062,height+.041,depth-.013),(sign*.122,height+.044,depth-.029),
                     (sign*.086,height+.016,depth-.021)],0x8ab4ce)
        m.patch([(sign*.192,height+.017,depth-.055),(sign*.236,height+.027,-.015),
                 (sign*.242,height+.003,-.015),(sign*.192,height-.002,depth-.055)],tint)
    m.patch([(-.041,height+.011,depth-.003),(.041,height+.011,depth-.003),
             (.041,height-.009,depth-.003),(-.041,height-.009,depth-.003)],tint)


def seam(row, rgb):
    return [v[:4]+(light(rgb,.86+.14*cos(i*tau/len(row))-.13*sin(i*tau/len(row))),0,0)
            for i,v in enumerate(row)]


def neck(m,skin,mass):
    m.joint=4
    m.turn([(0,1.236,0,.084*mass,.081,light(skin,.78)),
            (0,1.447,.004,.080*mass,.088,light(skin,.92))],6)


def torso(m,k,variant,girl,mass):
    # 64 x 32 fabric. A centre seam along the back avoids stretching
    # the placket, bib or collar across the side of the ribcage.
    chest=.173 if girl else .156
    slim=.147 if girl else .163
    shoulder=.23 if girl else .24
    if 'heavy' in k.details:
        slim=.194
        chest=.175
    if variant=='SwimmerF':
        shoulder=.245
    if variant=='Cissy':
        slim=.154
        chest=.183
    section=[(.772,.205,.139,-.005,1),(.943,slim,.122,-.004,2),
             (1.111,.198,chest,.005,3),(1.231,shoulder,.134,-.018,3),
             (1.290,.146,.095,-.002,3),(1.304,.075,.078,0.,3)]
    m.material=2
    prev=None
    for y,rx,rz,z,j in section:
        row=[]
        m.joint=j
        for i in range(9):
            a=(i-4)*tau/8
            x,front=sin(a),cos(a)
            dy=-.024*abs(x) if y>1.23 else 0.
            depth=rz*mass*front
            if front<0 and j==3:
                depth*=.83 if y<1.17 else .96
            p=(x*mass*rx,y+dy,z+depth)
            intensity=.916+.092*front-.071*x
            if y<.96:intensity*=.89
            row.append(m.point(p,light(0xffffff,intensity),i*7.875,31*(1.304-y)/.532))
        if prev:m.join(prev,row,False)
        prev=row
    m.material=0


def arm(m,k,variant,s,girl,mass):
    d=k.details
    skin=SKIN[k.skin]
    sleeve=k.cloth
    covered=k.coat in ('jacket','coat','tux','tunic','rocket')
    bare=k.coat in ('bare','tank')
    if k.coat=='vest':sleeve=BONE
    if bare:sleeve=skin
    hand=0x302c37 if 'gloves' in d else BONE if 'whitegloves' in d else skin
    under=k.cloth if covered else skin
    cuff=k.trim if 'cuffs' in d or 'bands' in d else under
    # Keep the deltoid close to the joint. The upper ring, elbow, wrist
    # and thumb all follow the same pose as the supplied trainer models.
    outer=(.88 if girl else 1.02) * (1.10 if 'heavy' in d else 1.)
    top=outer*(1. if bare else 1.16)
    j=10 if s<0 else 13
    cissy=variant=='Cissy'
    prev=None
    for x,y,z,r,col,bone in [
            (.185,1.276,-.024,.047*top,light(sleeve,1.08),8+(s>0)),
            (.219,1.213,-.024,.081*top,sleeve,j),
            (.251,1.101,-.020,(.068 if bare else .079)*top,sleeve,j),
            (.266,1.029,-.017,.060*outer*(1.2 if covered else 1.),under,weighted(j,j+1,.51)),
            (.284,.910,.023,.052*outer*(1.3 if covered else 1.),cuff,j+1),
            (.287,.859,.043,.044*outer*(1.38 if covered else 1.),cuff,weighted(j+1,j+2,.46)),
            (.296,.796,.063,.060*outer,hand,j+2),
            (.299,.741,.082,.044*outer,light(hand,.90),j+2),
            (.298,.723,.085,0.,light(hand,.80),j+2)]:
        if cissy:
            if y==1.029:col=light(col,.86)
            elif .85<y<1.0:col=light(col,1.02 if s<0 else .78)
            elif y<.85:col=light(col,.95 if s<0 else .76)
        m.joint=bone
        if variant=='SwimmerF' and y==1.276:
            x=.169
            y=1.273
            r=.049
        if variant=='Emily':
            # Gather the puff sleeve into a narrow band above the elbow.
            if y==1.213:r*=1.39
            if y==1.101:
                puff=m.loop(s*.245,1.153,z,.109,.113,light(sleeve,.98),5)
                m.join(prev,puff)
                prev=puff
                r*=.87
        ring=m.loop(s*x,y,z,r,r*(1.18 if y<.86 else 1.08),col,5)
        if prev:m.join(prev,ring)
        else:cap(m,ring)
        if y==1.101 and not covered and not bare:
            ring=seam(ring,light(skin,.87))
        if y==.859:ring=seam(ring,light(hand,.84 if cissy else 1.))
        prev=ring
    # A little offset thumb makes the hand read as a fist on the N64.
    m.joint=j+2
    if cissy:hand=light(hand,.88)
    m.turn([(s*.271,.839,.080,.029,.036,hand),
            (s*.246,.788,.112,.023,.025,light(hand,.92)),
            (s*.250,.773,.111,0,0,hand)],4)


def belt(m,k,mass):
    d=k.details
    col=k.trim if 'sash' in d or 'cargo' in d else 0x2a2636
    m.joint=1
    m.turn([(0,.750,-.005,.236*mass,.178*mass,col),
            (0,.836,-.005,.220*mass,.164*mass,light(col,1.06))],12 if 'sash' in d else 10)
    if 'sash' not in d:
        m.patch([(-.034,.771,.186*mass),(.034,.771,.186*mass),
                 (.034,.813,.186*mass),(-.034,.813,.186*mass)],0xc9d5ce if 'cargo' in d else 0xffc768)


def skirt(m,k,variant,mass):
    d=k.details
    coat=k.coat=='coat' and k.legs!='skirt'
    cloth=k.cloth if coat else k.pants
    if variant=='Cissy':length=.298
    elif variant=='BugGirl':length=.519
    elif variant=='Emily':length=.565
    elif variant=='Beauty':length=.467
    elif 'sash' in d:length=.357
    elif 'boots' in d:length=.565
    else:length=.505
    if coat and k.scale>105:length=.37
    flare=.266 if length<.4 else .290 if 'boots' in d else .304
    depth=.239 if length<.4 else .236
    n=12 if variant else 10
    prev=None
    for y,rx,rz,shade in [(.815,.205,.151,1.),(.678,.239,.177,.96),
                          (length+.034,flare-.004,depth-.004,.9),
                          (length,flare,depth,.76)]:
        # The centreline splits the difference. Use one shared projection
        # for lining, piping and skirt so the dark hem never floats.
        row=[]
        for i in range(n):
            a=i*tau/n
            x,z=sin(a),cos(a)
            if y>=.8:m.joint=1
            elif y>.65:m.joint=weighted(1,19 if x>=0 else 16,.34*abs(x))
            else:
                limb=19 if x>=0 else 16
                if not coat and length<.4:limb+=1
                m.joint=weighted(1,limb,.34*clamp(2.5*abs(x)))
            rgb=cloth
            pleat=1.
            if variant in ('BugGirl','Emily'):
                pleat=1.025 if i%2==0 else .964
                if variant=='Emily':
                    if i%2:rgb=light(rgb,.79)
                elif y==length:rgb=k.trim
            if variant=='Beauty':
                if y==length:rgb=BONE
                elif i%3==2:rgb=light(rgb,.90)
            if 'apron' in d and z>.43 and y>length:rgb=BONE
            if variant=='Cissy':
                if i==2 and y<.66:
                    rgb=0x862335
                    z*=.87
                if i in (1,9,11) and y<.66:rgb=0xe2333d
            flash=(.886+.135*z-.156*x)*shade
            if pleat<1:flash*=.77
            if y<.66:z=(1 if z>=0 else -1)*abs(z)**.78
            row.append(m.point((x*rx*mass*pleat,y,-.009+z*rz*mass*pleat),light(rgb,flash)))
        if prev:
            if coat:m.join(prev[1:],row[1:],False)
            else:m.join(prev,row)
        prev=row
    if not coat:
        cap(m,prev,light(cloth,.48))
    return length


def leg(m,k,variant,s,hem):
    d=k.details
    skin=SKIN[k.skin]
    shorts=k.legs=='shorts'
    exposed=shorts or k.legs=='skirt'
    shin=skin if exposed else k.pants
    boot=INK if 'boots' in d else BONE if shorts or k.scale<95 else shin
    leg=16 if s<0 else 19
    long=k.legs=='skirt' and hem<.4
    if variant in ('Cissy','Beauty'):boot=skin
    prev=None
    rows=[(.773,.00,.100,.112,k.pants,1),
          (.685,-.003,.109,.124,k.pants,leg),
          (.514,.004,.093,.104,k.pants,leg),
          (.423,.006,.077,.080,shin,weighted(leg,leg+1,.51)),
          (.325,-.005,.077,.085,boot if 'boots' in d else shin,leg+1),
          (.194,-.016,.063,.073,boot if 'boots' in d else shin,leg+1),
          (.103,-.015,.052,.060,boot,leg+1)]
    if 'cargo' in d:
        # Loose knees bunch up over a rolled boot top. Duplicate the cuff
        # ring so there is no skin-coloured interpolation above the boot.
        rows[2:6]=[(.52,.003,.106,.121,k.pants,leg),
                   (.427,.006,.101,.104,light(k.pants,.83),weighted(leg,leg+1,.51)),
                   (.366,.002,.109,.100,k.pants,leg+1),
                   (.350,.002,.090,.084,light(k.pants,.75),leg+1),
                   (.350,.002,.090,.084,0x172332,leg+1),
                   (.304,.000,.086,.092,0x2b3540,leg+1),
                   (.194,-.016,.070,.081,0x1b2635,leg+1)]
    if k.legs=='skirt':
        rows=rows[4 if long else 3:]
        while rows and rows[0][0]>hem-.049:rows.pop(0)
        # Blend the buried leg into the hem, then release it over several
        # rings. The long wrap follows the shin and limits the heel lift.
        limb=leg+1 if long else leg
        rows[:0]=[(hem+.044,.0,.078,.076,skin,weighted(1,limb,.19)),
                  (hem-.028,.0,.081,.082,skin,weighted(1,limb,.37))]
    for y,z,rx,rz,rgb,bone in rows:
        m.joint=bone
        if k.legs=='skirt' and y==.423:m.joint=weighted(1,leg,.68)
        if long and y==.194:m.joint=weighted(1,leg+1,.55)
        if long and y==.103:m.joint=weighted(1,leg+1,.68)
        if 'heavy' in d:
            rx*=1.103
            rz*=1.098
        ring=m.loop(s*.102,y,z,rx,rz,rgb,6 if variant else 5)
        if prev:m.join(prev,ring)
        if (y==.514 and shorts) or y==.194:
            ring=seam(ring,boot if y==.194 else skin)
        prev=ring
    m.joint=weighted(1,leg+2,.68) if long else leg+2
    if variant in ('Cissy','Beauty','Nurse','Daisy'):shoe=BONE
    elif variant in ('BugGirl','BugBoy','Tracey'):shoe=k.trim
    elif 'boots' in d:shoe=INK
    else:shoe=k.trim if k.scale<95 or 'red' in d else 0x392e40
    sole=0x162030 if 'cargo' in d else light(BONE,.84)
    a,b,c,d=m.turn([(s*.103,.147,-.016,.065,.081,shoe),
                    (s*.105,.080,.050,.082,.152,light(shoe,1.10)),
                    (s*.106,.037,.056,.086,.160,light(shoe,.80)),
                    (s*.106,.011,.057,.085,.160,sole)],6,True,power=.72)


def net_and_case(m,girl):
    """Stow the net across the back. Both hands are free to throw."""
    m.material=0
    rim=0xbf4266 if girl else 0x47763a
    # Preserve the donor hat's continuous curved ribbon across the eight
    # independent UV islands, using its measured brim slope in bind space.
    m.joint=5
    f=1.049 if girl else 1.
    h=.0445 if girl else 0.
    m.turn([(0,1.683+h,.005,.352*f,.368*f,light(rim,.81)),
            (0,1.782+h,.005,.344*f,.360*f,light(rim,1.12))],14,tilt=.304/f)
    m.joint=7
    ink=0x674231
    # A red/green field case with a contrasting clasp and wicker ribs.
    m.turn([(0,.831,-.204,.164,.082,light(rim,.77)),
            (0,.873,-.209,.172,.091,rim),
            (0,1.059,-.209,.177,.087,0xdfad67),
            (0,1.096,-.211,.181,.091,rim),
            (0,1.148,-.202,.157,.080,light(rim,1.22))],6,True,power=.43)
    for x in (-.089,-.031,.031,.089):
        m.patch([(x-.009,.878,-.299),(x+.009,.878,-.299),
                 (x+.009,1.063,-.298),(x-.009,1.063,-.298)],ink)
    m.patch([(-.032,1.03,-.311),(.032,1.03,-.311),(.032,1.129,-.309),(-.032,1.129,-.309)],0xf6d76a)
    for s in (-1,1):
        m.joint=3
        m.patch([(s*.097,1.292,.047),(s*.153,1.282,.037),
                 (s*.196,1.249,-.105),(s*.125,1.237,-.131)],ink)
    # Short wooden handle and the light net hoop just beyond the hair.
    m.joint=7
    m.turn([(.235,.650,-.19,.019,.019,ink),(-.555,1.379,-.411,.022,.021,0xc08a44)],4,True)
    def ring(r,a):
        return -.684+r*sin(a),1.512+r*cos(a),-.423-.23*r*cos(a)+.22*r*sin(a)
    for i in range(12):
        a=i*tau/12
        b=a+tau/12
        m.patch([ring(.193,a),ring(.193,b),ring(.169,b),ring(.169,a)],light(0xe3bd7e,1.+.17*cos(a)))
    for i in range(0,12,2):
        a=i*tau/12
        m.patch([ring(.183,a),ring(.183,a+.075),(-.797,1.383,-.634),
                 (-.806,1.383,-.634)],0xf7e7c5)


def body(m,k,variant=''):
    d=k.details
    girl=k.head in GIRLS and 'masculine' not in d
    mass=1.17 if 'heavy' in d else .938 if girl else 1.
    neck(m,SKIN[k.skin],mass)
    torso(m,k,variant,girl,mass)
    if 'belt' in d or 'sash' in d or k.coat in ('rocket','vest'):
        belt(m,k,mass)
    elif k.legs!='skirt' and k.coat!='coat' and variant not in ('Mechanic','Officer'):
        # Cover the two leg openings with one waistband so the shirt
        # stays tucked through a stride. No skin or background gap.
        m.joint=1
        m.turn([(0,.725,-.006,.205,.133,light(k.pants,.91)),
                (0,.805,-.004,.218*mass,.153*mass,k.pants)],8,power=.59)
    elif variant=='Beauty':
        m.joint=1
        m.turn([(0,.756,-.005,.238*mass,.182*mass,0xe6e6d3),
                (0,.837,-.005,.222*mass,.165*mass,BONE)],12)
    hem=0.
    if k.legs=='skirt' or k.coat=='coat':
        hem=skirt(m,k,variant,mass)
    for s in (-1,1):
        arm(m,k,variant,s,girl,mass)
        leg(m,k,variant,s,hem)
    if 'bag' in d:
        m.joint=7
        m.turn([(0,.795,-.178,.156,.098,0x60422f),(0,.91,-.192,.179,.113,0x935037),
                (0,1.097,-.197,.186,.114,0x805239),(0,1.225,-.176,.143,.078,0xc37b4b)],6,True,power=.74)
    if 'cape' in d:
        m.joint=3
        cape=light(k.trim,.72)
        m.patch([(-.23,1.286,-.088),(.23,1.286,-.088),(.404,.30,-.54),(-.461,.28,-.51)],cape)
        for s in (-1,1):
            m.patch([(s*.236,1.28,-.08),(s*.473,.427,-.21),(s*.384,.30,-.54)],k.trim)
    if 'scarf' in d:
        m.joint=3
        m.turn([(0,1.251,0,.176,.161,k.trim),(0,1.355,0,.141,.13,light(k.trim,.89))],6)
