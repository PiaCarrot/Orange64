"""Outfits shared by the opening islands' overworld, houses and battles.

Source heads come from the supplied trainer models. Preserve the face
projection and all three expression pages when fitting a hat or hairstyle.
"""
from math import sin, cos, tau
from struct import unpack

from .cast import clamp, channels, color, light, mix
from .coach_body import BONE, SKIN, body, spectacles
from .coach_parts import OUT, donor, fringe, lock, locks, page, put_face
from .coach_wardrobe import KITS, LOCAL_KITS
from coaches import fabric


def tracey(m):
    k=KITS[70]
    body(m,k,'Tracey')
    pages=put_face(m,'AceM',1.017,-.004,0xffedda)
    green=0x24433a
    def tuck(x,y,z):
        f=clamp((y-1.505)/.126) if z<.09 else 0.
        return x*(.97-.22*f),y-.016,z*(.96-.30*f)
    locks(m,'Red',green,28,tuck)
    m.joint=5
    # Red's tufts stop at his cap. Carry the hair over the skull, up
    # through a red sweatband and down over the temples in short bangs.
    m.turn([(0,1.358,-.172,.137,.111,0x142d27),
            (0,1.442,-.119,.216,.188,0x142d27),
            (0,1.594,-.101,.247,.196,0x193532),
            (0,1.739,-.051,.299,.290,green),
            (0,1.819,-.053,.303,.267,green),
            (0,1.942,-.051,.197,.212,0x345f46),
            (0,1.973,-.071,.094,.133,0x37664c)],11,True)
    m.turn([(0,1.625,-.044,.305,.295,0xae2828),
            (0,1.703,-.045,.316,.304,0xff5231)],12,tilt=.156)
    for side in (-1,1):
        lock(m,(.0,1.932,.154),(side*.095,1.834,.237),
             (side*.148,1.91,.082),(side*.059,1.707,.277),green)
        lock(m,(side*.066,1.872,.221),(side*.210,1.808,.175),
             (side*.200,1.883,.110),(side*.185,1.687,.229),green)
        lock(m,(side*.200,1.800,.167),(side*.270,1.720,.096),
             (side*.248,1.801,-.045),(side*.237,1.585,.163),green)
    # A sketchpad held under a broad loop of the field bag.
    m.joint=7
    m.turn([(.025,.874,-.307,.126,.026,0x2a4c47),
            (.015,1.149,-.295,.125,.030,0x367368),
            (.012,1.199,-.282,.123,.026,0xfff2d2)],5,True,power=.41)
    m.patch([(-.175,.965,-.291),(.174,.965,-.291),(.174,1.033,-.291),
             (-.175,1.033,-.291)],0x472f27)
    for side in (-1,1):
        m.joint=3
        m.patch([(side*.12,1.29,.063),(side*.16,1.273,.048),
                 (side*.166,1.263,-.144),(side*.114,1.259,-.151)],0x3b3931)
        m.joint=16 if side<0 else 19
        m.turn([(side*.197,.554,.012,.041,.074,0x613821),
                (side*.197,.664,.011,.040,.076,0xa2663d)],5,True,power=.5)
    def shirt(x,y):
        a=abs(x-31.5)
        if y<4 and a<6-.72*y:return SKIN[k.skin]
        if 8<=a<11:return 0x433c28
        if 11<=a<12:return 0x786345
        if 5<y<10 and a<.7:return 0x436a35
        if y<6 and a<7-.44*y:return 0x517533
        if y>28:return 0x5b8134
        return k.cloth
    return pages+page(shirt)


def kimono(m):
    # Preserve the supplied kimono's long sleeves, full obi and bow.
    # The GBC sprite has an upswept bun and gold hair ornaments.
    g,pages=donor('Erika')
    for material,tris in g.items():
        for tri in tris:
            if material==0 and all(v[3]==5 for v in tri):continue
            m.faces[material].append(tri)
    def edge(x,y,which):
        p=unpack('>H',pages[which*4096+2*(64*y+x):][:2])[0]
        r,g,b=[((p>>shift)&31)*255/31 for shift in (11,6,1)]
        if y<12 and 11<=x<53 and g<173 and r>120:
            return light(0x47303a,clamp(g/125,.55,1.16))
        return color(r,g,b)
    pages=b''.join(page(lambda x,y:edge(x,y,i)) for i in range(3))
    m.joint=5
    dark=0x352734
    m.turn([(0,1.395,-.117,.177,.152,0x1a1722),
            (0,1.551,-.109,.252,.201,0x28202f),
            (0,1.715,-.068,.282,.243,dark),
            (0,1.861,-.047,.236,.224,0x483645),
            (0,1.941,-.075,.151,.123,0x382937)],11,True)
    for sign in (-1,1):
        lock(m,(sign*.047,1.821,.169),(sign*.153,1.795,.181),
             (sign*.231,1.804,.036),(sign*.247,1.512,.118),dark)
        lock(m,(sign*.188,1.758,.121),(sign*.251,1.689,.112),
             (sign*.270,1.756,-.059),(sign*.217,1.335,.072),dark)
    lock(m,(-.053,1.823,.173),(.087,1.810,.163),
         (.048,1.905,.073),(-.150,1.666,.209),dark)
    lock(m,(.009,1.877,.160),(.163,1.796,.174),
         (.187,1.844,.032),(.101,1.669,.211),dark)
    m.round(-.036,1.907,-.206,.195,.171,.153,dark,8)
    m.turn([(0,1.795,-.108,.204,.202,0xba323a),
            (0,1.836,-.107,.205,.202,0xfc6862)],9,tilt=-.48)
    m.turn([(-.306,1.769,.005,.014,.012,0xca9543),
            (.277,2.011,-.171,.016,.015,0xffdd79)],4,True)
    m.round(-.271,1.765,.056,.066,.059,.053,0xef393b,5)
    m.round(-.260,1.777,.100,.028,.027,.026,0xffcf68,4)
    m.patch([(-.282,1.765,.061),(-.293,1.514,.061),
             (-.275,1.508,.061),(-.266,1.766,.062)],0xffdd79)
    cloth=(OUT/'Erika.model').read_bytes()[-4096:]
    def robe(x,y):
        p=unpack('>H',cloth[2*(64*y+x):][:2])[0]
        r,g,b=[((p>>shift)&31)*255/31 for shift in (11,6,1)]
        # Lift the floral print out of the lower red hem, with a
        # contrasting orange sash and a white silk edge at her wrists.
        if g>r and g>b+9:
            return light(0xdd4540,clamp(g/164,.49,1.34))
        if r>g+18 and r>b+8:
            if y>=20 and 11<=x<=49:
                u,v=(x+2*y)%16,(x-y)%12
                if u in (5,9) and v in (5,8):return 0xffdfa7
                if (u-7)**2+(v-6)**2<5:return 0xf59b6a
                return light(0xd84b36,clamp(r/152,.52,1.21))
            return light(0xe88b41,clamp(r/138,.38,1.23))
        return color(r,g,b)
    return pages+page(robe)


def senta(m):
    k=LOCAL_KITS['SENTA']
    pages=put_face(m,1,.996,.002,0xffedda)
    body(m,k,'Senta')
    # A short, nearly black crest with a broad crown and uneven spikes.
    # Keep Blue's lower fringe where it meets the smaller donated face.
    def fringe_fit(x,y,z):
        upper=clamp((y-1.64)/.25)
        return x*(.90-.16*upper),1.511+.83*(y-1.511),z*(.963-.14*upper)
    locks(m,'Blue',k.hair,127,fringe_fit)
    m.joint=5
    m.turn([(0,1.586,-.044,.254,.202,0x13202a),
            (0,1.774,-.043,.267,.242,0x23323d),
            (0,1.902,-.044,.161,.132,0x2d3b43)],9,True)
    for i in range(9):
        a=i*tau/9
        def point(da,r,y):
            return (sin(a+da)*r,y,cos(a+da)*r-.035)
        lock(m,point(-.53,.253,1.740),point(.47,.257,1.738),
             point(0,.074,1.757),point(.09,.316 if i%2 else .258,1.96-.053*(i%3)),k.hair)
    lock(m,(-.119,1.81,.075),(.135,1.814,.062),(0,1.826,-.136),
         (.045,2.078,-.018),0x293845)
    # Flapped pockets sit on the outer thigh, clear of the knee joint.
    for s in (-1,1):
        m.joint=16 if s<0 else 19
        def flap(y,w,x,z,tint):
            m.patch([(s*(x-.009),y,-w),(s*x,y,w),
                     (s*(x-.005),y-z,w-.009),(s*(x-.014),y-z,-w+.009)],tint)
        flap(.65,.079,.225,.151,0x384526)
        flap(.64,.068,.228,.129,0x606f3a)
        flap(.652,.080,.233,.047,0x424c2a)
        flap(.654,.079,.237,.035,0x748447)
    def tee(x,y):
        u=abs(x-31.5)
        if u<5 and y<4-u*.56:return SKIN[k.skin]
        if u<6 and y<5-u*.50:return 0xc29445
        if y>23 and ((x+2*y)%21 in (0,1) or y==29):return 0xd7a348
        return light(k.cloth,.92+.14*clamp((26-y)/18))
    return pages+page(tee)


def guide(m):
    k=LOCAL_KITS['GYM_GUIDE']
    body(m,k,'Guide')
    # The guide sprite has level frames, a high hairline and temple
    # tufts. The clerk's face already has the matching glasses.
    pages=put_face(m,'Clerk',1.,0.,0xffedda)
    locks(m,'Clerk',0x503636,73,lambda x,y,z:(x*.94,y-.015,z))
    m.joint=5
    for sign in (-1,1):
        lock(m,(sign*.226,1.673,.06),(sign*.257,1.614,.006),
             (sign*.219,1.727,-.048),(sign*.231,1.503,.08),0x4a2b25)
    # A simple whistle at the centre of the polo collar.
    def shirt(x,y):
        a=abs(x-31.5)
        if y<5 and a<5-.84*y:return SKIN[k.skin]
        if y<7 and a<7-y*.64:return BONE
        if 8<y<15 and 36<x<42:
            return 0xffce6c if x in (37,41) or y in (9,14) else BONE
        if y<=15 and abs(a-6+.36*y)<.70:return 0x45263a
        if 14<=y<=18 and a<2:return BONE if y<17 else 0x788791
        if y>=27:return 0x93321d
        return k.cloth
    return pages+page(shirt)


def officer(m):
    k=KITS[65]
    body(m,k,'Officer')
    pages=put_face(m,'Giovanni',.998,.002,0xffeddf)
    locks(m,'Giovanni',k.hair,54,lambda x,y,z:(x,1.653+.32*(y-1.653) if y>1.653 else y,z))
    m.joint=5
    # A flat-topped service cap, a short black peak and gold crest.
    navy=0x393778
    m.turn([(0,1.648,-.039,.253,.249,0x1b1d36),
            (0,1.706,-.034,.277,.269,navy),
            (0,1.799,-.041,.304,.288,0x513fa2),
            (0,1.848,-.047,.292,.274,navy)],11,True,tilt=.11)
    m.turn([(0,1.657,-.039,.267,.264,0xc6973f),
            (0,1.694,-.035,.280,.274,0xf6c752)],11,tilt=.11)
    m.turn([(0,1.619,.171,.253,.151,0x15142b),
            (0,1.661,.163,.253,.168,0x24233b)],10,True,tilt=-.16)
    m.patch([(-.055,1.802,.246),(.055,1.802,.246),(.048,1.726,.252),
             (0,1.698,.254),(-.048,1.726,.252)],0xeee47d)
    m.patch([(0,1.789,.251),(.032,1.759,.255),(0,1.721,.258),
             (-.032,1.759,.255)],BONE)
    for sign in (-1,1):
        m.patch([(sign*.006,1.581,.263),(sign*.187,1.582,.197),
                 (sign*.175,1.494,.202),(sign*.053,1.502,.248)],0x151e36)
        m.patch([(sign*.062,1.576,.245),(sign*.112,1.576,.228),
                 (sign*.071,1.539,.243)],0x82aadf)
    m.joint=1
    m.turn([(0,.771,-.007,.222,.159,0x211e30),
            (0,.842,-.007,.213,.151,0x342940)],8)
    m.patch([(-.035,.783,.157),(.035,.783,.157),(.035,.831,.157),(-.035,.831,.157)],0xe3b254)
    def uniform(x,y):
        d=abs(x-31.5)
        if y<7 and d<5-.53*y:return BONE
        if y<20 and d<1.5:return 0x211936
        if y in (10,11,13) and 5<d<9:return 0x342559
        if abs(x-37)+abs(y-10)<3:return 0xffdd57
        if d<6 and y<6:return 0x6a65bd
        return k.cloth
    return pages+page(uniform)


def sailor(m):
    k=KITS[40]
    body(m,k,'Sailor')
    pages=put_face(m,'Fisherman',1.025,.002,0xe4c7ac)
    locks(m,'Giovanni',0x28334c,60,lambda x,y,z:(x*.996,min(y,1.758),z*.991))
    m.joint=5
    navy=0x223d76
    # A round navy cap as on sailor.png. The face turns independently
    # of the broad neckerchief, even during an overhand release.
    m.turn([(0,1.592,-.021,.261,.301,0x10213d),
            (0,1.676,-.026,.270,.312,navy),
            (0,1.763,-.036,.292,.341,0x294c91),
            (0,1.824,-.045,.254,.291,0x254584),
            (0,1.866,-.047,.157,.222,0x285099)],12,True,tilt=.134)
    m.patch([(-.052,1.724,.311),(.052,1.724,.311),(.041,1.683,.306),
             (-.041,1.683,.306)],0xffc759)
    m.joint=3
    for side in (-1,1):
        lock(m,(0,1.174,.193),(side*.064,1.200,.161),(side*.110,1.274,.130),
             (side*.074,1.035,.236),0x254588)
    def uniform(x,y):
        a=abs(x-31.5)
        if y<10 and a<8-y*.82:return SKIN[k.skin]
        if y<12 and a<11-y*.72:return k.trim
        if y<9 and a>19:return k.trim
        if y in (25,26):return 0xd8ccaf
        return k.cloth
    return pages+page(uniform)

def super_nerd(m):
    k=KITS[41]
    body(m,k,'SuperNerd')
    pages=put_face(m,4,1.01,0.,0xffeedd)
    locks(m,'AceM',k.hair,158,lambda x,y,z:(x*1.12,y+.008,z*1.22))
    m.joint=5
    lock(m,(-.145,1.914,.142),(-.031,1.872,.235),(-.12,1.843,.185),(-.244,1.757,.183),k.hair)
    spectacles(m,1.563,.103,.234,0x302a37)
    def shirt(x,y):
        a=abs(x-31.5)
        if a<4-y*.63:return SKIN[k.skin]
        if a<1 and y%6==1 or 5<y<9 and a<5-y*.37:return 0x504346
        if 5<y<11 and x==39:return 0xbe4253
        if 10<y<16 and 35<x<43:
            if y==11 or y==15 or x in (36,42):return 0xa19e93
        if y>28:return 0xbcbea8
        return k.cloth
    return pages+page(shirt)


def happy(pages,elder=False):
    # The Gamer donor supplies a bald scalp and a stern frown. The
    # Berry Master and Pokefans have round brows and smiling eyes.
    def face(x,y,i):
        p=unpack('>H',pages[i*4096+2*(y*64+x):][:2])[0]
        old=color(*(((p>>s)&31)*255/31 for s in (11,6,1)))
        if not (5<=y<=20 and 8<=x<=55):return old
        a=abs(x-31.5)-12.
        if abs(a)>9.5:return old
        mid=unpack('>H',pages[i*4096+2*(y*64+32):][:2])[0]
        neutral=color(*(((mid>>s)&31)*255/31 for s in (11,6,1)))
        skin=mix(old,0xf5ceae,clamp((10-abs(a))*.56)*clamp((y-4)*.42))
        if y<8:skin=mix(skin,neutral,.50)
        if elder and abs(a)<7 and abs(y-9.-.047*a*a)<1.2:
            return 0xad9c8c if y>=10 else 0xe2d0bb
        if not elder and abs(a)<5.7 and abs(y-9.-.043*a*a)<.81:return 0x723830
        lid=16-.036*a*a if i==1 else 14+.054*a*a
        if abs(a)<6 and abs(y-lid)<.9:return 0x592d2a
        if abs(a)<6.25 and abs(y-lid)<1.45:return 0xc68e74
        if elder and 16<y<19 and 5<a<8:return 0xd0a085
        return skin
    return b''.join(page(lambda x,y:face(x,y,i)) for i in range(3))


def elder(m):
    k=LOCAL_KITS['ELDER']
    body(m,k,'Elder')
    pages=happy(put_face(m,'Gamer',1.016,.001),True)
    locks(m,'Gamer',0xdecfc4,156,lambda x,y,z:(x*1.014,y,z*1.016))
    fringe(m,0xcdbeb4,1.016)
    for sign in (-1,1):
        lock(m,(0,1.489,.213),(sign*.062,1.495,.224),
             (sign*.130,1.474,.179),(sign*.146,1.445,.217),0xe0d9d2)
    return pages+bytes(fabric(k))


def gran(m):
    k=LOCAL_KITS['GRAN']
    body(m,k,'Gran')
    pages=put_face(m,10,.99,-.013,0xffebd8,True)
    locks(m,10,0xbeb2ae,157,lambda x,y,z:(x*.97,y*.98+.024,z),True)
    m.joint=5
    m.round(.005,1.937,-.202,.164,.138,.158,0xbeb5ad,7)
    m.turn([(.005,1.905,-.202,.170,.164,0x8e5274),
            (.005,1.946,-.202,.176,.170,0xb46f96)],7)
    spectacles(m,1.549,.091,.227,0x643852)
    return pages+bytes(fabric(k))


def fan_dad(m):
    k=KITS[59]
    body(m,k,'FanDad')
    pages=happy(put_face(m,'Gamer',1.121,-.012))
    fringe(m,0x492a23,1.116)
    def tee(x,y):
        a=abs(x-31.5)
        if y<4 and a<5-y*.65:return SKIN[k.skin]
        if y<7:return k.cloth
        if y<22 and a<8 and (y>12 or y>15-abs(a-2)):
            if 14<=y<=16 and 3<=a<=4.5:return 0x33212d
            if y in (18,19) and a<2:return 0xaa5540
            return 0xffefd0
        return k.cloth
    return pages+page(tee)


def fan_mom(m):
    k=KITS[62]
    body(m,k,'FanMom')
    pages=put_face(m,'Counter',1.05,-.014,0xffebd5)
    locks(m,'Counter',k.hair,71,lambda x,y,z:(x*1.062,y,z*1.07))
    m.joint=5
    m.round(-.199,1.830,-.181,.141,.147,.152,0x593444,7)
    m.round(-.225,1.839,-.079,.071,.067,.068,0xf09eaa,5)
    m.round(-.221,1.841,-.015,.026,.031,.025,0xffc565,4)
    for side in (-1,1):
        lock(m,(side*.215,1.497,-.115),(side*.266,1.454,-.101),
             (side*.225,1.361,-.145),(side*.363,1.420,-.094),k.hair)
    return pages+bytes(fabric(k))

def nurse(m):
    k=LOCAL_KITS['NURSE']
    body(m,k,'Nurse')
    pages=put_face(m,'Counter',1.,-.009)
    def bob(x,y,z):
        return x*.964,min(y,1.834+.278*z),z*.946
    locks(m,'Counter',0xd55971,71,bob)
    m.joint=5
    # Two loops of pink hair curve back up to meet the shoulder of the
    # bob. The white cap fits over the crown instead of hovering above it.
    for sign in (-1,1):
        prev=None
        for i in range(10):
            a=tau*(i-.8)/10
            w=.045+.022*sin(a)+.008*cos(a)
            cx=.292+.110*sin(a)+.019*cos(a)
            cy=1.561+.172*cos(a)
            layer=[]
            for j in range(5):
                b=tau*j/5
                x=sign*(cx+sin(a)*cos(b)*w)
                y=cy+cos(a)*cos(b)*w
                z=-.212-.083*sin(a)+w*sin(b)+.043*cos(a)
                layer.append(m.point((x,y,z),light(0xe15e7a,.87+.19*cos(a)+.13*sin(b))))
            if prev:m.join(prev,layer)
            else:first=layer
            prev=layer
        m.join(prev,first)
    m.turn([(0,1.761,-.078,.271,.224,0xe8d3cf),
            (0,1.927,-.067,.213,.193,BONE),
            (0,1.974,-.077,.143,.146,BONE)],9,True,tilt=.218)
    m.patch([(-.213,1.831,.168),(.213,1.831,.168),(.248,1.958,.165),
             (0,2.034,.198),(-.248,1.958,.165)],0xfffcf1)
    m.patch([(-.211,1.852,.179),(.211,1.852,.179),(.215,1.870,.178),
             (-.215,1.870,.178)],0xf68793)
    for sign in (-1,1):
        m.patch([(0,1.887,.213),(sign*.064,1.946,.213),
                 (sign*.038,1.972,.213),(0,1.948,.213)],0xe22650)
    return pages+bytes(fabric(k))


def daisy(m):
    k=LOCAL_KITS['DAISY']
    body(m,k,'Daisy')
    pages=put_face(m,'Picnicker',.955,-.004)
    locks(m,'Green',0xb76132,94,lambda x,y,z:(x*.92,1.44+.904*(y-1.44),z*.97))
    m.joint=5
    # One yellow daisy pin marks the long hair in the field view.
    for i in range(6):
        a=i*tau/6
        def petal(rad,b):
            x=.223+rad*cos(b)
            return x,1.768+rad*sin(b),.279-.310*x
        m.patch([petal(.013,a),petal(.076,a-.31),petal(.101,a),
                 petal(.076,a+.31)],0xffe694)
    m.round(.223,1.768,.214,.030,.030,.020,0xee8739,4)
    return pages+bytes(fabric(k))


def mechanic(m):
    k=LOCAL_KITS['MECHANIC']
    body(m,k,'Mechanic')
    pages=put_face(m,'Camper',.967,0.,0xce997a)
    locks(m,'Red',0x663528,27,lambda x,y,z:(x*.91,y-.021,z*.85))
    m.joint=5
    m.turn([(0,1.651,-.025,.286,.280,0x673325),
            (0,1.830,-.036,.287,.277,0xe38730),
            (0,1.926,-.039,.213,.238,0xffb944),
            (0,1.956,-.039,.131,.162,0xf8a13d)],11,True,tilt=.09)
    m.turn([(0,1.675,.193,.241,.174,0x313544),
            (0,1.708,.182,.243,.186,0x526378)],10,True,tilt=-.09)
    m.patch([(-.087,1.743,.248),(.087,1.743,.248),(.083,1.845,.241),
             (-.083,1.845,.241)],0xffe397)
    m.patch([(-.068,1.791,.257),(.068,1.791,.257),(.020,1.755,.261),
             (-.020,1.755,.261)],0x325171)
    m.joint=1
    m.turn([(0,.760,-.004,.228,.174,0x262639),
            (0,.826,-.006,.222,.166,0x363345)],8)
    m.turn([(-.217,.631,.037,.055,.088,0x87452a),
            (-.218,.776,.037,.054,.089,0xbf6b35)],6,True,power=.66)
    m.patch([(-.193,.744,.129),(-.228,.754,.129),(-.258,.931,.097),
             (-.225,.939,.097)],0xa3b4c1)
    m.round(-.240,.940,.098,.042,.044,.027,0x9eacb9,5)
    return pages+bytes(fabric(k))


def mateo(m):
    # Both locations in the workshop, the cave entrance and the lake use
    # the same teal-clad glassblower. Keep the short, dark spiked fringe.
    k=LOCAL_KITS['MATEO']
    pages=put_face(m,'AceM',1.017,-.004,0xffedda)
    body(m,k,'Mateo')
    locks(m,'Blue',k.hair,127,lambda x,y,z:(x*.97,1.511+.88*(y-1.511),z*.98))
    m.joint=5
    # Slightly longer hair at the nape than the school-age boys.
    for side in (-1,1):
        lock(m,(side*.037,1.571,-.243),(side*.198,1.561,-.202),
             (side*.112,1.553,-.112),(side*.164,1.336,-.195),k.hair)
    def shirt(x,y):
        a=abs(x-31.5)
        if y<3 and a<6-y:return SKIN[k.skin]
        if y<5 and a<7-y*.65:return 0x217669
        # Leather apron with narrow shoulder straps and brass eyelets.
        if y<12 and abs(a-7-y*.14)<1.7:
            return 0xd78345 if a<6.6+y*.14 else 0x573227
        if y>=11 and a<10+.19*(y-11):
            if (a-8.5)**2+(y-12)**2<1.6:return 0xffd26a
            if y==11 or (y==20 and a<6):return 0xd78c4d
            if 20<y<28 and a<6:return 0x603528 if y==27 or a>5 else 0x945830
            return 0x643620 if a>9+.19*(y-11) else k.trim
        return k.cloth
    return pages+page(shirt)


def twins(m):
    k=KITS[61]
    body(m,k,'Twins')
    pages=put_face(m,3,1.024,.001)
    # The pigtails and double bows are the big silhouette in twins.png.
    locks(m,3,0x4e2c42,65,lambda x,y,z:(x*1.02,y,z*1.024),True)
    m.joint=5
    for sign in (-1,1):
        m.round(sign*.294,1.702,-.128,.124,.130,.121,k.hair,6)
        lock(m,(sign*.200,1.699,-.103),(sign*.363,1.719,-.036),
             (sign*.303,1.601,-.233),(sign*.400,1.399,-.107),k.hair)
        for flank in (-1,1):
            a=(sign*.261,1.841,.086)
            b=(sign*.261,1.891,.092)
            c=(sign*(.261+flank*.160),1.932,.061)
            d=(sign*(.261+flank*.125),2.059,.039)
            e=(sign*(.261+flank*.124),1.944,-.029)
            m.patch([a,b,d,c],0xfc508d)
            m.patch([b,d,e],0xff9db1)
            m.patch([c,a,e,d],0xa72763)
        m.round(sign*.264,1.860,.098,.041,.044,.038,0xffda62,5)
    return pages+bytes(fabric(k))

ISLANDERS={
    'Nurse': nurse,
    'Daisy': daisy,
    'Mechanic': mechanic,
    'Twins': twins,
    'SuperNerd': super_nerd,
    'Elder': elder,
    'Gran': gran,
    'FanDad': fan_dad,
    'FanMom': fan_mom,
    'Guide': guide,
    'Officer': officer,
    'Sailor': sailor,
    'Tracey': tracey, 'Kimono': kimono, 'Senta': senta, 'Mateo': mateo,
}
