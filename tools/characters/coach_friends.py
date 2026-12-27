"""The Radio Tower party, the field artist and Sunburst's glassblower.

Retarget the supplied Green, Lance, Camper and Ace Trainer onto the same
22-joint skeleton used by the field, dialogue and battle cameras. Each model
has a single 64x32 garment and the standard open, blink and speech pages.
"""
from math import cos, sin, tau
from struct import unpack_from

from .cast import channels, clamp, color, light, mix
from .coach_body import BONE, SKIN, arm, cap, neck, torso
from .coach_parts import lock, page, put_face
from .coach_wardrobe import KITS, LOCAL_KITS
from rig import weighted


def portrait(m, donor, size, style):
    """Keep the donor topology and speech, ink the eyes in the same UV space."""
    pages = put_face(m, donor, size)
    warm = {'Mateo':0xfdbc93, 'Looker':0xffdbbc, 'Tracey':0xffca9f, 'Yellow':0xffe5cf}[style]
    p = unpack_from('>H', pages, 2*(27+64*20))[0]
    ratio = tuple(a/max(1,(p>>i)&31) for a,i in zip(channels(warm),(11,6,1)))
    def base(x,y,frame):
        old = unpack_from('>H', pages, frame*4096+(64*y+x)*2)[0]
        return color(*(((old>>i)&31)*r for i,r in zip((11,6,1),ratio)))

    # Inner to outer brow rise, iris width and eyelid arch distinguish the
    # four silhouettes even at the size of the 320x240 conversation shot.
    detective = style=='Looker'
    glass = style=='Mateo'
    yellow = style=='Yellow'
    brow, radius, lid, iris = {
        'Looker':(2.48,.432,12.85,0x47515a),
        'Mateo':(2.38,.373,12.7,0x61331e),
        'Tracey':(.68,.424,11.3,0x895731),
        'Yellow':(1.18,.558,11.49,0x986522),
    }[style]
    ink = 0x291e28
    def eye(x,y,closed):
        u=(abs(x-32)-12.25)/6.25
        if abs(u)>1.35:return warm
        v=9.25-brow*u+.98*u*u
        if yellow:v-=.84
        if -.99<u<1.19 and abs(y-v)<(.96 if detective else .72):
            return 0x795025 if yellow else 0x37272b
        if closed:
            return ink if abs(u)<1.05 and abs(y-16+.88*u*u)<.76 else warm
        arch=lid-brow*.68*u+(1.76 if glass or detective else 2.53 if yellow else 3.49)*u*u
        if -.99<u<1.11 and abs(y-arch)<(.89 if yellow else .72):return ink
        if yellow and .89<u<1.32 and abs(y-14.1+3.5*(u-.89))<.67:return ink
        bottom=18.59-1.23*u*u
        if abs(u)>1 or y<arch or y>bottom:return warm
        d=(u+.084)**2/radius**2+((y-15.1)/4.12)**2
        if d>1.23:return 0xe7e1db if y<arch+1.38 else 0xfffcf1
        if (u-.035)**2*33+(y-(13.23 if yellow else 13.95))**2<1.40:return 0xfffdef
        if d<.48 or d>.98 or y<15:return 0x211b24
        return iris
    def pixel(x,y,i):
        if 8<=x<=55 and y<=(20 if yellow else 19):
            if y<4:return light(warm,.87+.03*y)
            samples=[channels(eye(x+u,y+v,i==1)) for u in (.2,.5,.8) for v in (.2,.5,.8)]
            return color(*(sum(c)/9 for c in zip(*samples)))
        if i!=2 and 24<=x<=39 and 22<=y<=28:
            n=abs(x-31.5)
            if n<(4.9 if glass or detective else 5.8):
                offset=(.54 if glass or detective else -.82)*(n/4.9)**2
                return mix(warm,0x60302b,clamp(1.1-abs(y-25-offset)))
            return warm
        return base(x,y,i)
    return b''.join(page(lambda x,y:pixel(x,y,i)) for i in range(3))


def crown(m,ink,width,depth,height,part=0):
    """Continuous shell under the bangs. Cut high in front, low at the nape."""
    m.joint=5
    prev=None
    for layer,(rx,rz,shift,tint) in enumerate([
            (.588,.570,-.046,.64),(.918,.938,-.039,.76),
            (1,1,-.019,.97),(.86,.857,-.017,1.09),
            (.47,.475,-.016,1.23),(.00,.00,-.022,1.18)]):
        row=[]
        for n in range(12):
            a=n*tau/12
            s,c=sin(a),cos(a)
            y=[1.411+.315*max(0,c)+.053*s*s,
               1.521+.207*max(0,c)+.065*s*s,
               1.687+.087*c,1.795+.052*c+(height-1.96)*.44,height-.032,height][layer]
            if part and layer>=3:y-=.059*(1-clamp(abs(s)*1.9))
            if part and layer==4:y+=.022
            x=rx*width*s+part*clamp(layer-2)*.33
            row.append(m.point((x,y,shift+c*rz*depth),light(ink,(.98-.106*s+.048*c)*tint)))
        if prev:m.join(prev,row)
        else:cap(m,row,light(ink,.57))
        prev=row


def strand(m,ink,start,mid,tip):
    """A curved hair clump with an unbroken highlight and a shaded underside."""
    def cross(p):
        x,y,z,w,h,d=p
        return [m.point((x-w,y-h,z),light(ink,.89)),
                m.point((x,y,z+d),light(ink,1.22)),
                m.point((x+w,y+h,z),light(ink,.99)),
                m.point((x,y,z-d),light(ink,.69))]
    a,b=cross(start),cross(mid)
    m.join(a,b)
    m.join(b,[m.point(tip,light(ink,.85))]*4)


def weave(pixel):
    # Prefilter narrow straps and the V collar once, before RGBA16 packing.
    def texel(x,y):
        samples=[channels(pixel(x+u,y+v)) for u in (-.34,0,.34) for v in (-.34,0,.34)]
        return color(*(sum(c)/9 for c in zip(*samples)))
    return page(texel)


def shirt(m,k,style,border,loose=1.):
    """Sleeve bands follow the upper arm. Leave the elbow free for a throw."""
    # Seat each complete head on the neck socket, including the hair joint.
    drop={'Yellow':.026,'Tracey':.024,'Looker':.021,'Mateo':.025}[style]
    for material in (0,1):
        m.faces[material]=[tuple((x,y-round(2048*drop),z,*tail) for x,y,z,*tail in tri)
                            for tri in m.faces[material]]
    girl=style=='Yellow'
    mass=.939 if girl else loose
    neck(m,SKIN[k.skin],mass)
    torso(m,k,style,girl,mass)
    if border:
        # Work shirts hang straight from the chest. Leave a little ease
        # beside the arm seam so a bent elbow doesn't pull the hem in.
        def loose_tee(v):
            x,y,z,j,*tail=v
            return (round(x*(1.225 if j==2 else 1.04 if j==3 else .98)),y,
                    round(z*(1.134 if j==2 else 1.052)),j,*tail)
        m.faces[2]=[tuple(map(loose_tee,t)) for t in m.faces[2]]
    for s in (-1,1):
        arm(m,k,style,s,girl,mass)
        if not border:continue
        # Preserve the original seam vertices. Trim is built into a turned
        # cuff that runs flush with the shoulder surface in the bind pose.
        j=10 if s<0 else 13
        m.joint=j
        size=1.099 if style=='Mateo' else 1.045
        m.turn([(s*.244,1.154,-.022,.094*size,.103*size,border),
                (s*.255,1.101,-.020,.096*size,.105*size,light(border,.95)),
                (s*.255,1.089,-.020,.084,.091,light(border,.64))],5)


def trousers(m,k,s,style):
    """Give the knee a little room inside the moving coat and tunic panels."""
    thigh=16 if s<0 else 19
    shin=thigh+1
    foot=thigh+2
    c=k.pants
    if style=='Tracey':
        rows=[(.754, .092,0,.085,.089,c,1),
              (.642, .104,.002,.111,.127,c,weighted(1,thigh,.53)),
              (.492, .108,.004,.114,.128,c,thigh),
              (.460, .108,.004,.113,.124,light(c,.81),thigh),
              (.460, .108,.004,.076,.080,SKIN[k.skin],thigh),
              (.423, .102,.006,.074,.079,SKIN[k.skin],weighted(thigh,shin,.51)),
              (.309, .102,-.005,.077,.085,SKIN[k.skin],shin),
              (.175, .102,-.016,.060,.071,SKIN[k.skin],shin),
              (.175, .102,-.016,.066,.078,BONE,shin),
              (.101, .102,-.015,.056,.060,BONE,shin)]
        shoe=k.trim
    elif style=='Yellow':
        rows=[(.765,.094,.000,.086,.096,c,1),
              (.64,.104,.000,.085,.093,c,weighted(1,thigh,.35)),
              (.415,.104,.004,.081,.080,c,weighted(1,thigh,.51)),
              (.410,.104,.004,.094,.102,0xd7c7d2,weighted(1,thigh,.51)),
              (.321,.104,-.008,.094,.092,0xaf97b3,weighted(1,shin,.65)),
              (.319,.104,-.008,.079,.085,0x786377,weighted(1,shin,.66)),
              (.117,.102,-.016,.066,.075,0x9f849b,shin)]
        shoe=0xab90a6
    else:
        rows=[(.776,.094,.00,.089,.096,c,1),
              (.674,.103,0,.092,.101,c,weighted(1,thigh,.34)),
              (.514,.103,.004,.084,.093,c,weighted(1,thigh,.475)),
              (.423,.103,.006,.076,.080,c,weighted(1,thigh,.64)),
              (.328,.103,-.005,.078,.085,c,weighted(1,shin,.78)),
              (.176,.103,-.016,.073,.083,light(c,.81),shin),
              (.116,.103,-.015,.066,.072,c,shin)]
        shoe=0x443743
    prev=None
    for y,x,z,rx,rz,tint,joint in rows:
        m.joint=joint
        row=m.loop(s*x,y,z,rx,rz,tint,6,power=.72)
        if prev:m.join(prev,row)
        prev=row
    m.joint=foot
    x=s*.103
    sole=0xd4d5d5 if style=='Tracey' else 0x443147 if style=='Yellow' else 0x201f32
    m.turn([(x,.146,-.016,.071,.084,shoe),(x,.082,.05,.085,.156,light(shoe,1.09)),
            (x,.038,.056,.087,.160,light(shoe,.86)),(x,.011,.057,.087,.16,sole)],6,True,power=.72)
    if style=='Tracey':
        m.patch([(x-.034,.151,.025),(x+.034,.151,.025),
                 (x+.026,.093,.202),(x-.027,.093,.202)],0xffca48)
    if style=='Yellow':
        for a in (-1,1):
            m.patch([(x,.153,.065),(x+a*.076,.102,.081),
                     (x+a*.061,.105,.136),(x,.132,.139)],0x695062)
        m.patch([(x+s*.047,.089,.158),(x+s*.012,.126,.146),(x+s*.047,.151,.112),
                 (x+s*.079,.114,.127)],0xffce6b)
        m.patch([(x+s*.047,.109,.15),(x+s*.031,.125,.144),(x+s*.047,.135,.131),
                 (x+s*.064,.116,.137)],0x775062)


def tracey(m):
    k=KITS[70]._replace(cloth=0x9fdb84,pants=0xb13951,trim=0x636dcb)
    pages=portrait(m,'Camper',.983,'Tracey')
    ink=0x61724d
    crown(m,ink,.283,.301,1.988,.021)
    m.turn([(0,1.673,-.015,.288,.281,0xb94544),
            (0,1.695,-.017,.301,.298,0xfe7360),
            (0,1.784,-.015,.302,.311,0xff806a)],12,tilt=.027)
    for s in (-1,1):
        # Two parted wings tuck behind the band. The three successive
        # points fan out over the temple, leaving the ears visible.
        strand(m,ink,(.039*s,1.948,.062,.069*s,.051,.107),
               (.172*s,1.841,.218,.075*s,.043,.08),(.211*s,1.535,.181))
        strand(m,ink,(.103*s,1.943,.079,.081*s,.024,.094),
               (.252*s,1.782,.169,.072*s,.052,.059),(.349*s,1.535,.067))
        strand(m,ink,(.131*s,1.916,.059,.06*s,.031,.111),
               (.273*s,1.768,.093,.068*s,.061,.117),(.425*s,1.622,-.013))
        lock(m,(s*.204,1.76,.151),(s*.314,1.689,.089),
             (s*.234,1.618,-.091),(s*.279,1.518,.086),ink)
        lock(m,(s*.217,1.79,-.126),(s*.308,1.645,-.033),
             (s*.174,1.61,-.205),(s*.314,1.571,-.17),ink)
    shirt(m,k,'Tracey',0x318464,1.035)
    m.joint=3
    m.turn([(0,1.248,.001,.145,.116,0x22694e),
            (0,1.303,.001,.107,.097,0x40936e)],9)
    m.joint=1
    hem=m.turn([(0,.728,-.006,.229,.167,0x719953),
                (0,.781,-.005,.221,.156,k.cloth)],8,power=.53)
    # A raised camera can see the top of the hem on the reduced shirt.
    cap(m,hem[-1],k.cloth)
    for s in (-1,1):trousers(m,k,s,'Tracey')
    def tee(x,y):
        u=abs(x-31.5)
        if y<3 and min(u,31.5-u)<4:return 0x318464
        if y>28:return light(k.cloth,.94)
        return k.cloth
    return pages+weave(tee)


def mateo(m):
    k=LOCAL_KITS['MATEO']._replace(cloth=0x38bae0,pants=0x324361,trim=0xffd07d)
    pages=portrait(m,'AceM',1.044,'Mateo')
    ink=0x392725
    crown(m,ink,.292,.294,2.038)
    for s in (-1,1):
        strand(m,ink,(.069*s,1.903,.125,.086*s,.018,.055),
               (.182*s,1.783,.157,.065*s,.038,.063),(.206*s,1.516,.101))
        # A swept pair of points curves up from each ear.
        strand(m,ink,(.162*s,1.693,.012,.012*s,.176,.165),
               (.284*s,1.667,.009,.071*s,.112,.145),(.437*s,1.868,-.013))
        lock(m,(s*.225,1.807,.144),(s*.319,1.726,.096),
             (s*.295,1.672,-.056),(s*.382,1.883,.041),ink)
        lock(m,(s*.167,1.817,-.17),(s*.295,1.677,-.064),
             (s*.119,1.528,-.191),(s*.414,1.820,-.134),ink)
    strand(m,ink,(-.073,1.936,.106,.089,.035,.076),
           (-.057,1.823,.208,.083,.054,.057),(.033,1.618,.238))
    lock(m,(-.035,1.863,.227),(.063,1.861,.202),(.026,1.822,.14),
         (.073,1.635,.232),ink)
    shirt(m,k,'Mateo',0x75cfe9,1.064)
    m.joint=1
    m.turn([(0,.717,-.006,.22,.142,0x40313b),
            (0,.785,-.005,.221,.152,0x664029)],8,True,power=.71)
    for s in (-1,1):trousers(m,k,s,'Mateo')
    # The asymmetrical bib wraps across the belt into a split leather apron.
    prev=None
    for y,rx,rz,shade in [(.785,.225,.167,1.),(.649,.243,.203,1.01),
                          (.498,.263,.237,.94),(.477,.266,.242,.78)]:
        row=[]
        for i in range(-3,4):
            a=tau*i/14
            x=sin(a)
            m.joint=weighted(1,16 if i<0 else 19,0.48*clamp(2.4*abs(x))) if y<.7 else 1
            row.append(m.point((rx*x,y,rz*cos(a)+.011),light(k.trim,shade*(.965-.17*x))))
        if prev:m.join(prev,row,False)
        prev=row
    def tee(x,y):
        a=x-31.5
        u=abs(a)
        if u>15:
            if a<0 and abs(a+22+.33*y)<1.26:return 0x292333
            if a>0 and abs(a-23-.28*y)<1.11:return BONE
            return k.cloth
        if u<6.75-y*.76:return 0xfabc94
        if u<7.85-y*.74:return 0x237eac
        rgb=k.cloth
        if y<=12 and abs(a-8+.14*y)<1.09:rgb=BONE
        if y>17-a*1.13 and a<8+y*.166:
            rgb=k.trim if y>18-a*1.13 else 0xa8663c
            if (a-6.6)**2+(.68*(y-12))**2<3.7:rgb=0x58352b
            if (a-6.6)**2+(.68*(y-12))**2<1.17:rgb=BONE
            if 12<y<16 and abs(a-6.6)<.86:rgb=BONE
        if abs(a+10-.44*y)<1.26:rgb=0x231c2b
        return rgb
    return pages+weave(tee)

def looker(m):
    k=KITS[77]._replace(cloth=0xb57e4c,pants=0x463440,trim=0x543c30,skin=0)
    pages=portrait(m,'Lance',.981,'Looker')
    ink=0x453839
    crown(m,ink,.252,.271,1.924)
    # The part is on his left. Sweep separate slim locks to the right side.
    strand(m,ink,(.099,1.849,.089,.061,-.007,.083),
           (-.057,1.825,.18,.079,.026,.041),(-.212,1.647,.155))
    for n in range(4):
        x=.200-.066*n
        z=.239-.064*(x/.22)**2
        lock(m,(x-.092,1.828,z-.045),(x+.021,1.827,z-.074),
             (x-.042,1.765,z-.052),(x-.082,1.759-.024*n,z+.019),ink)
    for s in (-1,1):
        lock(m,(s*.172,1.786,.134),(s*.241,1.726,.044),
             (s*.212,1.674,-.051),(s*.206,1.538,.068),ink)
    lock(m,(-.134,1.861,.085),(-.227,1.765,.097),(-.224,1.723,-.041),
         (-.293,1.707,.087),ink)
    # Keep the hairline closed where the swept fringe meets Lance's temple.
    m.patch([(-.154,1.781,.177),(.013,1.814,.223),(.135,1.756,.184),
             (-.082,1.747,.223)],0x463637)
    shirt(m,k,'Looker',None)
    for s in (-1,1):
        trousers(m,k,s,'Looker')
        m.joint=11 if s<0 else 14
        m.turn([(s*.287,.869,.041,.069,.074,0x684330),
                (s*.283,.906,.027,.072,.079,k.cloth),
                (s*.279,.927,.013,.076,.08,0x755035)],5)
        m.round(s*.306,.902,.112,.021,.021,.011,0x563931,4)
    # The closed jacket is continuous beneath the open coat front.
    m.joint=1
    m.turn([(0,.676,-.002,.200,.146,0x372734),
            (0,.792,-.002,.185,.129,0x473440)],8,power=.78)
    prev=None
    for y,rx,rz,shade in [(.797,.211,.154,.97),(.66,.247,.209,1.),
                          (.411,.291,.262,.9),(.391,.295,.265,.75)]:
        row=[]
        for i in range(11):
            a=.55+(tau-1.10)*i*.1
            x,z=sin(a),cos(a)
            m.joint=1 if y>.79 else weighted(1,19 if x>0 else 16,(.38 if y>.6 else .59)*clamp(2.5*abs(x)))
            if z<-.08 and y<.6:m.joint=weighted(1,20 if x>0 else 17,.58*clamp(2.5*abs(x)))
            f=(.94+.077*z-.121*x)*shade
            if i in (0,10):f*=.77
            row.append(m.point((rx*x,y,rz*z),light(k.cloth,f)))
        if prev:m.join(prev,row,False)
        prev=row
    for s in (-1,1):
        # Large outside pockets are attached to the corresponding coat flap.
        thigh=16 if s<0 else 19
        prev=None
        for y,r,f,shade in [(.675,.247,.38,.61),(.65,.254,.395,1.11),(.461,.288,.55,.92)]:
            m.joint=weighted(1,thigh,f)
            row=[m.point((s*(r-.012*abs(i)),y+.022*i,-.056*i),
                         light(k.cloth,shade*(.905-.123*s-.083*i))) for i in (-1,0,1)]
            if prev:m.join(prev,row,False)
            prev=row
        m.joint=3
        # The two planes of the collar sit deliberately above the shoulders.
        a=(s*.074,1.282,.096)
        b=(s*.147,1.361,-.068)
        c=(s*.29,1.249,.026)
        d=(s*.147,1.218,.132)
        e=(s*.197,1.163,.112)
        f=(s*.097,1.061,.146)
        m.patch([a,b,c,d],0xc69154 if s<0 else 0xac7041)
        m.patch([d,c,e],0x704332)
        m.patch([d,e,f,a],0xb47a43 if s<0 else 0x946039)
        m.patch([a,f,(s*.109,1.059,.145)],0x643922)
    m.joint=3
    for s in (-1,1):
        m.patch([(s*.147,1.361,-.068),(s*.29,1.249,.026),
                 (s*.123,1.203,-.17),(0,1.208,-.184),(0,1.366,-.127)],0x8b5838)
    for y,x,z in [(.928,-.110,.09),(.775,-.129,.132),(.620,-.153,.149)]:
        m.joint=2 if y>.85 else 1
        m.round(x,y,z,.025,.025,.013,0x473337,4)
    # The folded collar and the knot stand clear of the outer lapels.
    m.joint=3
    for s in (-1,1):
        m.patch([(s*.048,1.286,.094),(s*.093,1.258,.109),
                 (s*.051,1.18,.155),(s*.022,1.239,.133)],0xfff6e9)
    m.patch([(-.033,1.236,.137),(.033,1.236,.137),
             (.018,1.19,.161),(-.018,1.19,.161)],0xe6b1dc)
    m.patch([(-.016,1.189,.161),(.016,1.189,.161),(.033,1.116,.171),
             (.001,1.057,.163)],0xc28cb5)
    m.patch([(-.016,1.189,.161),(-.033,1.116,.171),
             (.001,1.057,.163)],0xa26f96)
    def coat(x,y):
        u=abs(x-31.5)
        if u>23 and y==9:return 0x8c5d3c
        if u>23 and y<9:return 0xbd8a59
        if u>5.9:return k.cloth if u>7.2 else 0x724635
        if u<5.7-y*.40:
            if y<4 and u<4-y:return SKIN[0]
            if u<1.5 and y>2:return 0xe6afe4 if y<6 else 0xc794c2
            return 0xfff5f4
        if u<1.54 and y<14:return 0xac739f
        if u>4.5-y*.21 and y<18:return 0x563c4e
        if min(abs(y-21),abs(y-25))<.8 and u<.99:return 0xdba86d
        return 0x382738
    return pages+weave(coat)


def yellow(m):
    k=KITS[82]._replace(cloth=0x3a3029,pants=0xc3b0c2,skin=0)
    pages=portrait(m,'Green',1.,'Yellow')
    ink=0xffe879
    crown(m,ink,.287,.304,1.984)
    # The upper locks sweep from an off-centre part over the right ear.
    strand(m,ink,(.12,1.916,.125,.089,.02,.078),
            (-.069,1.815,.235,.132,.057,.068),(-.363,1.555,.195))
    strand(m,ink,(.14,1.847,.172,.050,.013,.06),
            (.055,1.77,.25,.081,.015,.053),(-.073,1.637,.24))
    strand(m,ink,(.19,1.837,.121,.054,-.018,.061),
            (.166,1.744,.205,.054,.027,.046),(.048,1.617,.23))
    strand(m,ink,(.201,1.835,.129,.048,-.047,.053),
            (.239,1.708,.15,.057,-.008,.047),(.199,1.466,.169))
    strand(m,ink,(.109,1.876,.101,.057,-.029,.058),
            (.175,1.977,.139,.038,-.013,.039),(.126,2.066,.149))
    strand(m,ink,(.158,1.845,.135,.021,-.061,.042),
            (.288,1.795,.133,.041,-.045,.055),(.349,1.659,.123))
    lock(m,(-.147,1.871,.179),(-.24,1.776,.131),(-.211,1.719,.052),
         (-.341,1.610,.096),ink)
    lock(m,(-.115,1.490,-.186),(-.184,1.56,-.13),(-.144,1.595,-.197),
         (-.235,1.326,-.179),ink)
    # The ponytail shares Orange's moving joint and follows her head turn.
    m.round(0,1.829,-.265,.118,.099,.098,0xc93421,6)
    m.joint=6
    m.turn([(0,1.838,-.271,.079,.068,0xc99138),
            (-.039,1.937,-.38,.108,.121,ink),
            (-.063,1.904,-.471,.145,.119,0xffef83),
            (-.064,1.628,-.488,.151,.111,0xfbe06a),
            (.041,1.359,-.445,.109,.092,0xefbd4c),
            (.203,1.158,-.399,.084,.066,0xffdf68),
            (.272,.829,-.404,0,0,0xe1ac40)],7)
    lock(m,(-.107,1.64,-.482),(-.157,1.65,-.518),(.021,1.41,-.524),
         (-.082,1.271,-.412),ink)
    lock(m,(-.022,1.847,-.293),(.044,1.896,-.264),
         (.025,1.891,-.361),(-.019,2.079,-.361),ink)
    # The taller rig gives Yellow a longer stride and limbs. Scale the
    # whole head, tie and ponytail together about the base of the jaw.
    def mature(v):
        x,y,z,*tail=v
        return (round(x*.90),round(2770+(y-2770)*.936),round(z*.934),*tail)
    for material in (0,1):
        m.faces[material]=[tuple(map(mature,tri)) for tri in m.faces[material]]
    shirt(m,k,'Yellow',None)
    m.joint=4
    m.turn([(0,1.268,0,.112,.108,0x322e28),
            (0,1.338,-.009,.103,.097,0x504635)],8)
    for s in (-1,1):trousers(m,k,s,'Yellow')
    gold=0xffcd64
    trim=0x65997b
    for d in (1,-1):
        # Leave the side slits open to reveal the lilac trousers. The front
        # and rear panels follow both thighs, with the piping in the mesh.
        prev=None
        for y,rx,rz,shade in [(.797,.208,.146,.83),(.661,.242,.181,1.),
                              (.451,.331,.254,.96),(.416,.342,.263,.94)]:
            row=[]
            for n in (-4,-3,-2,-1,0,1,2,3,4):
                a=n*.362 if abs(n)<4 else n*.33
                x=sin(a)
                m.joint=1 if y>.76 else weighted(1,16 if n<0 else 19,.45*clamp(2*abs(x)))
                rgb=trim if y<.42 else gold
                lit=(.938-.129*x+.086*d*cos(a))*shade
                row.append(m.point((rx*x,y,d*rz*cos(a)),light(rgb,lit)))
            if prev:
                # Two vertex colors at a common seam keep the sage binding
                # crisp without allocating a second clothing texture.
                def border(r):
                    return [v[:4]+(light(trim,.94-.13*clamp(v[0]/512)),0,0) for v in r]
                a,b=border(prev),border(row)
                if y<.42:m.join(a,b,False)
                else:
                    m.join(a[:2],b[:2],False)
                    m.join(prev[1:-1],row[1:-1],False)
                    m.join(a[-2:],b[-2:],False)
            prev=row
    m.joint=1
    m.turn([(0,.747,0,.229,.178,0x52301e),
            (0,.83,0,.211,.167,0x80502d)],10)
    m.patch([(-.061,.754,.189),(.052,.754,.189),
             (.047,.819,.175),(-.056,.819,.175)],0xe1d7be)
    m.patch([(-.054,.772,.193),(.029,.772,.193),
             (.027,.802,.184),(-.053,.802,.184)],0x64371f)
    m.round(-.191,.784,-.092,.041,.064,.06,0xc13624,5)
    def tunic(x,y):
        u=abs(x-31.5)
        if y<4 and u<6-.61*y:return k.cloth
        if y<12 and 10+y*.19<u<22-y*.19:return k.cloth
        if abs(y-8)+u<2.5:return 0xfff3b2 if abs(y-8)+u<1.6 else 0x79552d
        return gold
    return pages+weave(tunic)


FRIENDS={'Looker':looker,'Yellow':yellow,'Tracey':tracey,'Mateo':mateo}

def friend_seams(name,points):
    """Keep the lower panels clear of the walking legs in the wide outfit."""
    def at(y):return round(y*2048)
    if name=='Yellow':
        return {p for p in points if p[1] in (at(.416),at(.747)) or
                (p[1]==at(.661) and abs(p[0])<=180)}
    if name=='Tracey':
        return {p for p in points if p[1] in (at(.728),at(.642),at(.781))}
    if name in ('Mateo','Looker'):
        hem=at(.477 if name=='Mateo' else .391)
        return {p for p in points if p[1]==hem and (p[3]&31)==1}
    return set()

def thinking():
    """Eight chest-relative keys for Looker's hand-to-chin dialogue pose."""
    import numpy as np
    from rig import pose_arm, pose
    p=pose('Breathing',0.)
    for side,wrist,tip,shoulder,elbow in (
        (-1,(-.052,1.255,.237),(.068,1.351,.212),(.008,0,.020),(-.32,-1.,.64)),
        ( 1,(-.075,1.005,.209),(-.216,1.052,.19),(-.029,-.024,.054),(.77,-1.12,.22))):
        pose_arm(p,1,side,'ball',tuple(map(np.array,(wrist,tip,shoulder,elbow))))
    return p[8:16]


def looker_keys():
    rows=['// Generated by tools/characters/coach_friends.py. Chest-relative arms only.',
          'static const Key looker_thinking[]={']
    for q,offset in thinking():
        a=','.join(str(round(v*16384)) for v in q)
        b=','.join(str(round(v*4096)) for v in offset)
        rows.append('    {{%s},{%s},0},'%(a,b))
    rows.append('};')
    return ('\n'.join(rows)+'\n').encode('ascii')
