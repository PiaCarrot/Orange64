"""Ralph and Emily in their Nidoran-era outfits.

The Youngster and Bay Girl supply the head meshes, expression UVs and
speech pages. Both use Orange's standing height, armature and hand sockets.
"""
from math import cos, sin, tau
from struct import unpack_from

from .cast import channels, clamp, color, light, mix
from .coach_body import BONE, SKIN, arm, cap, neck, seam, skirt, torso
from .coach_friends import weave
from .coach_parts import lock, page, put_face
from .coach_wardrobe import LOCAL_KITS
from rig import weighted


def face(m,girl):
    source=put_face(m,3 if girl else 1,.958)
    skin=0xffddc8 if girl else 0xffd4ad
    iris=0x4f8cac if girl else 0x497f94
    ink=0x301c27
    brow=0x985835 if girl else 0x552522
    def eye(x,y,closed):
        # Tall, narrow irises with the catchlight high in the pupil.
        u=(abs(x-32)-12.2)/5.6
        ridge=(7.2 if girl else 7.65)+1.26*u*u-(.33 if girl else 1.07)*u
        if abs(u)<1.07 and abs(y-ridge)<(.58 if girl else .96):return brow
        if closed:
            return ink if abs(u)<1.02 and abs(y-16.3+1.28*u*u)<.76 else skin
        lid=10.18+3.61*u*u-.55*u
        if -.98<u<1.1 and abs(y-lid)<(.89 if girl else .74):return ink
        if girl and .78<u<1.34 and abs(y-12.45+3.8*(u-.78))<.69:return ink
        if abs(u)>1. or y<lid or y>19.26-1.68*u*u:return skin
        r=((u+.04)/.5)**2+((y-14.92)/4.96)**2
        if r>1.1:return 0xfffdf6 if y>lid+1.85 else 0xdfddde
        if (u-.09)**2*32+(y-12.78)**2<1.85:return 0xffffff
        if r>.91 or r<.415 or y<14.:return 0x211b2b
        return iris if y>15.62 else 0x304357

    def texel(x,y,frame):
        if 8<=x<=55 and y<=19:
            if y<5:return light(skin,.78+.043*y)
            samples=[channels(eye(x+i,y+j,frame==1))
                     for i in (.17,.5,.83) for j in (.17,.5,.83)]
            return color(*(sum(c)/9 for c in zip(*samples)))
        if frame!=2 and 24<=x<=39 and 22<=y<=28:
            d=abs(x-31.5)
            smile=.94*(d/4.7)**2
            return mix(skin,0x803a35,clamp(1.16-abs(y-25+smile))) if d<4.8 else skin
        # Preserve the supplied mouth positions and the shading on the ears.
        p=unpack_from('>H',source,4096*frame+128*y+2*x)[0]
        rgb=color(*(((p>>i)&31)*255/31 for i in (11,6,1)))
        if frame==2 and 24<=x<=39 and 22<=y<=28:return rgb
        if y==20 and x in (31,32):return 0xeaac8d
        if girl and (y>19 or y<9):return skin
        return mix(rgb,skin,.62 if girl else .28)
    return b''.join(page(lambda x,y:texel(x,y,i)) for i in range(3))


def hair(m,ink,girl):
    # The lower edge cuts up over each ear. In front the two sweeps part
    # above the brow. One ring carries the uneven band of reflected light.
    m.joint=5
    prev=None
    for layer,(rx,rz,lit) in enumerate([
            (.117,.115,.57),(.233,.215,.78),(.293,.316,.85),
            (.317,.36,.96),(.302,.333,.99),(.29,.318,1.09),
            (.276,.30,1.02),(.215,.237,1.06),(.112,.127,1.08),(0,0,.97)]):
        row=[]
        for i in range(16):
            a=i*tau/16
            s,c=sin(a),cos(a)
            front=max(0,c)
            part=clamp(1-abs(s)*3)
            side=s*s
            band=1.855+.047*front+.019*sin(5*a+.41)
            y=(1.388+.36*front+.076*side,
               1.487+.204*front+.114*side,
               1.626+.078*front+.044*side,
               1.768+.044*front,band-.031,band,1.936+.015*front,
               2.004+.006*front,2.061,2.067)[layer]
            y+=part*front*(.096,.091,.074,.031,-.019,-.024,-.033,-.036,-.031,0)[layer]
            x=s*rx-.047*front*(1.-layer*.056)
            z=c*rz-.033+.021*front-.042*front*part
            if layer==9:x,z=0.,-.064
            rgb=light(ink,lit*(.964-.122*s+.035*c))
            if layer==5:rgb=mix(rgb,0xfff9d1 if girl else 0xf49a84,.72 if girl else .63)
            if layer in (2,3,4,5,6) and part*front>.5:rgb=light(rgb,.72)
            row.append(m.point((x,y,z),rgb))
        if prev:m.join(prev,row)
        else:cap(m,row,light(ink,.57))
        prev=row
    for s in (-1,1):
        # Short sideburns leave the outer edge of the ear exposed.
        lock(m,(s*.148,1.791,.197),(s*.26,1.725,.122),(s*.209,1.596,-.01),
             (s*.197,1.561,.101),light(ink,.88))


def curls(m,ink):
    # Roll the fringe back on itself. Each cross section has a bright
    # middle rib and a darker underside below the hairline.
    def curl(rows):
        prev=None
        for x,y,z,w,h,d,brightness in rows:
            row=[m.point((x+u*w,y+u*h,z+v*d),light(ink,brightness*l))
                 for u,v,l in ((1,0,.79),(0,1,1.07),(-1,0,.87),(0,-1,.63))]
            if prev:m.join(prev,row)
            prev=row
    curl([(-.066,1.86,.217,.044,-.01,.051,1.08),
          (.018,1.809,.284,.049,.064,.044,1.03),
          (.068,1.737,.317,.047,.008,.049,1.03),
          (.055,1.676,.32,.032,-.023,.037,.96),
          (.011,1.651,.309,.001,-.023,.024,.97),
          (-.031,1.671,.308,-.017,-.016,.025,.96),
          (-.033,1.704,.317,-.016,.009,.015,.92),
          (-.006,1.725,.322,-.004,.012,.014,.8),
          (.022,1.7,.312,0,0,0,.72)])
    for s in (-1,1):
        x=.173
        curl([(s*x,1.856,.162,.075,-s*.016,.071,1.05),
              (s*(x+.031),1.752,.217,.074,-s*.032,.053,1.01),
              (s*(x+.011),1.671,.217,.048,s*.033,.048,.94),
              (s*(x-.031),1.667,.228,.012,s*.019,.021,.9),
              (s*(x-.034),1.725,.244,0,0,0,1.08)])


def pigtail(m,s):
    # The bows are fixed to the skull. Blend in the ponytail motion only
    # below the tie, so both curls swing without opening a gap at the root.
    m.joint=5
    prev=None
    for x,y,z,rx,rz,c,t in (
            (.199,1.57,-.142,.063,.068,0xca882d,0),
            (.279,1.444,-.134,.134,.124,0xffdd83,0),
            (.308,1.346,-.167,.144,.175,0xfff6b9,.10),
            (.305,1.252,-.184,.125,.154,0xffde88,.22),
            (.34,1.192,-.123,.076,.087,0xfaea90,.28),
            (.381,1.145,-.183,.047,.052,0xffcf6a,.29),
            (.409,1.182,-.267,0,0,0xf4bc52,.28)):
        m.joint=weighted(5,6,t)
        row=m.loop(s*x,y,z,rx,rz,c,6)
        if prev:m.join(prev,row)
        prev=row
    m.joint=5
    for d in (-1,1):
        # Two folded loops with a pinched seam, visible front and back.
        def point(x,y,z,c):
            return m.point((s*(.284+.82*x+.58*z),1.517+y,-.057-.58*x+.82*z),c)
        knot=point(0,0,-.038,0x174227)
        edge=[point(x,y,z,c) for x,y,z,c in [
            (.066*d,.087,.028,0x55a934),(.121*d,.087,-.031,0x35782a),
            (.119*d,-.032,-.023,0x164822),(.067*d,-.064,.039,0x22632a)]]
        tuck=point(.058*d,.018,.062,0x2a6d27)
        for i,u in enumerate(edge):
            v=edge[(i+1)%4]
            m.triangle(knot,u,v)
            m.triangle(tuck,u,v)
    m.round(s*.306,1.511,-.021,.053,.048,.056,0x377e2e,4)


def shoes(m,k,s,girl):
    x=s*.103
    m.joint=21 if s>0 else 18
    c=k.trim
    sole=0x89192b if girl else 0x171527
    top=m.loop(x,.138 if girl else .119,-.013,.064,.078,c,8,power=.71)
    toe=m.loop(x,.075,.048,.086,.156,light(c,1.2),8,power=.71)
    cap(m,top)
    if girl:
        # Shared instep edges form the sock opening between the red
        # Mary Jane strap and toe. Keep the seam on the foot joint.
        m.join(top[1:],toe[1:],False)
        strap=[m.point((x+u*.063,.114+.01*(1-abs(u)),.10-.04*abs(u)),light(c,1.09))
               for u in (-1,0,1)]
        instep=[m.point((x+u*.061,.088+.006*(1-abs(u)),.16-.038*abs(u)),c)
                for u in (-1,0,1)]
        m.join([top[-1],top[0],top[1]],strap,False)
        def sock(row):
            return [v[:4]+(light(BONE,.937-.12*(i-1)),0,0) for i,v in enumerate(row)]
        m.join(sock(strap),sock(instep),False)
        m.join(instep,[toe[-1],toe[0],toe[1]],False)
        for i in (-1,1):
            m.triangle(top[i],strap[i+1],toe[i])
            m.triangle(strap[i+1],instep[i+1],toe[i])
    else:
        m.join(top,toe)
    bottom=m.turn([(x,.031,.055,.087,.162,light(c,.91)),
                   (x,.003,.055,.086,.161,sole)],8,power=.71)
    m.join(toe,bottom[0])
    cap(m,bottom[1])


def legs(m,k,s,girl,hem):
    thigh=19 if s>0 else 16
    shin=thigh+1
    skin=SKIN[k.skin]
    if girl:
        rows=[(hem+.044,.0,.078,.076,skin,weighted(1,thigh,.19)),
              (hem-.028,.0,.081,.082,skin,weighted(1,thigh,.37)),
              (.423,.006,.071,.073,skin,weighted(1,thigh,.68))]
    else:
        rows=[(.797,.0,.095,.107,k.pants,1),
              (.709,.0,.112,.129,k.pants,weighted(1,thigh,.49)),
              (.556,.001,.109,.126,k.pants,thigh),
              (.556,.001,.083,.085,skin,thigh),
              (.423,.006,.076,.079,skin,weighted(thigh,shin,.51))]
    ankle=.373 if girl else .237
    rows.extend([(ankle,-.004,.074,.082,skin,shin),
                 (.119,-.015,.059,.066,BONE,shin),
                 (.081,-.014,.055,.06,BONE,thigh+2)])
    prev=None
    for y,z,w,d,c,j in rows:
        m.joint=j
        row=m.loop(s*.102,y,z,w,d,c,6,power=.74)
        if prev:m.join(prev,row)
        prev=seam(row,BONE) if y==ankle else row
    shoes(m,k,s,girl)


def outfit(m,k,girl):
    style='Emily' if girl else 'Ralph'
    mass=.938 if girl else 1.
    neck(m,SKIN[k.skin],mass)
    torso(m,k,style,girl,mass)
    for s in (-1,1):arm(m,k,style,s,girl,mass)
    m.joint=1
    if girl:
        hem=skirt(m,k,style,mass)
        m.joint=1
        m.turn([(0,.77,-.005,.21,.166,0x251320),
                (0,.836,-.005,.201,.151,0x391627)],12)
        m.round(0,.804,.16,.038,.033,.013,0xff8d97,6)
    else:
        hem=0
        # A continuous yoke covers the split between the moving shorts.
        m.turn([(0,.663,-.002,.191,.118,k.pants),
                (0,.754,-.002,.217,.143,k.pants),
                (0,.788,-.003,.209,.143,0x161624)],8,True,power=.57)
    for s in (-1,1):legs(m,k,s,girl,hem)

    def fabric(x,y):
        u=abs(x-31.5)
        if y<4 and u<5.2-.9*y:return SKIN[k.skin]
        if girl:
            if u<4.67 and abs(y-4.93)<.92+.36*u:return 0x571829
            if (u-3.46)**2+(y-3.74)**2<11.5:return BONE
            if u<1.42 and y<=8:return 0x6c1329
            if u<1.2 and (y-7.4)**2<1.43:return 0xffdf73
            if y<3 and u>25:return BONE
            if abs(u-7.05+.064*y)<.81 and y>7:return 0xc4203e
        else:
            if y<13 and u<7.44-y*.57:
                if abs(y-5.58+u*.66)<.73:return 0x654654
                return BONE
            if u<8.8-y*.57:return 0x132d67
            if y>29:return 0x183685
            if u>25 and y<=2:return 0x19347c
        if abs(u-15.9)<2.58-.22*y:return BONE
        if abs(u-15.9)<3.87-.22*y:return light(k.cloth,.66)
        return light(k.cloth,1.02-.127*clamp((u-7)/8))
    return weave(fabric)


def ralph(m):
    k=LOCAL_KITS['RALPH']
    pages=face(m,False)
    hair(m,k.hair,False)
    # The short tuft at the nape turns out over his white collar.
    m.turn([(0,1.538,-.173,.16,.11,0x512023),
            (0,1.439,-.129,.135,.104,0x552522),
            (0,1.368,-.141,.093,.063,0x512127),
            (0,1.349,-.217,.039,.042,0x4a1e24),
            (0,1.391,-.292,0,0,0x34131b)],7)
    return pages+outfit(m,k,False)


def emily(m):
    k=LOCAL_KITS['EMILY']
    pages=face(m,True)
    hair(m,k.hair,True)
    curls(m,k.hair)
    for s in (-1,1):pigtail(m,s)
    return pages+outfit(m,k,True)


CHILDREN={'Ralph':ralph,'Emily':emily}


def child_surfaces(parts):
    """Omit the separate thumbs and belt jewel below a pixel in width."""
    thumb={round(y*2048) for y in (.839,.788,.773)}
    def visible(tri):
        if all(v[3] in (12,15) and v[1] in thumb for v in tri):return False
        if all(v[3]==1 and abs(v[0])<120 and v[2]>.138*2048 for v in tri):return False
        return True
    return {**parts,0:[t for t in parts[0] if visible(t)]}


def child_seams(name,points):
    """Silhouette and colour changes that a distant collapse must keep."""
    fixed=set()
    ankle=round((.373 if name=='Emily' else .237)*2048)
    for x,y,z,j in points:
        if y==ankle or y==round(.556*2048):fixed.add((x,y,z,j))
        if j==1 and y in (round(.77*2048),round(.836*2048)) and (abs(x)<250 or abs(x)>390):
            fixed.add((x,y,z,j))
    # Pin the jaw and the widest points of the sleeves, fists and shoes.
    fixed.add(min((v for v in points if v[3]==5 and v[2]>0),key=lambda v:v[1]))
    for s in (-1,1):
        hand=[v for v in points if v[3]==(12 if s<0 else 15)]
        fixed.add(min(hand,key=lambda v:v[1]))
        for dx,dz in ((1,0),(-1,0),(0,1)):
            fixed.add(max(hand,key=lambda v:v[0]*dx+v[2]*dz))
        arm=[v for v in points if v[3]==(10 if s<0 else 13) and v[1]>1.165*2048]
        fixed.add(max(arm,key=lambda v:s*v[0]))
        foot=[v for v in points if v[3]==(18 if s<0 else 21)]
        fixed.add(max(foot,key=lambda v:v[2]+v[1]*.5))
        fixed.add(max(foot,key=lambda v:v[1]))
        shoe=[v for v in points if s*v[0]>0 and v[1]<25]
        for dx,dz in ((1,1),(-1,1),(1,-1),(-1,-1)):
            fixed.add(max(shoe,key=lambda v:dx*v[0]+.58*dz*v[2]))
        if name=='Emily':
            ties=[v for v in points if v[3]==5 and v[0]*s>.29*2048 and 1.437*2048<v[1]<1.62*2048]
            for axis,sign in ((0,s),(1,1),(1,-1),(2,1)):
                fixed.add(max(ties,key=lambda v:v[axis]*sign))
            tails=[v for v in points if v[3]&31==5 and v[1]<1.45*2048 and s*v[0]>.23*2048]
            fixed.add(max(tails,key=lambda v:v[0]*s))
            fixed.add(min(tails,key=lambda v:v[1]))
    return fixed
