"""Rig the opening cast from the supplied DAE archives and pack the NPC bank.

python tools/people.py /path/to/trainer-archives
python tools/people.py --pack   # refresh bank from existing converted assets
"""
from pathlib import Path
from math import pi, cos, sin, tau
from struct import pack,unpack_from
import sys
import numpy as np
from characters.cast import ART, CAST, Model, BODY, LEG_L, LEG_R, light, channels, clamp, mix
from formats.mesh_io import mesh_batches
from characters.coach_wardrobe import STORY_TRAINERS
from rig import BASE, JOINT, weighted, weights
from trainers import Source, gather, reduce_piece, grey, clothe
from convert_explorer import FIELD, FAR, arms, face_uv, rgba5551

FOLDER=ART/'people'
NEW=(('Professor-Ivy',1.128),('Mom',1.093),('Cross',1.045),('Prima',1.135),('Aide',1.067))
IVY,MOM,CROSS,PRIMA,AIDE=range(6,11)
SKIN={IVY:0xffd3c0,MOM:0xffdcbd,PRIMA:0xffd6bf,AIDE:0xffd2b6,CROSS:0xffcf9e}
HAIR={IVY:0x753775,MOM:0x363335,PRIMA:0x972946,AIDE:0xa55037,CROSS:0xad4c26}
COAT=0xf6f5ff
TOP={IVY:0xfa5a2c,MOM:0xef6f29,PRIMA:0x322538,AIDE:0x76bfd7,CROSS:0xdb4216}
SKIRT={IVY:0x2862a2,MOM:0xffefbd,PRIMA:0x3b2236,AIDE:0x427b94,CROSS:0x393344}

def pigment(c):
    return np.array(channels(c),float)

def face_tex(s,who,expression):
    if who==CROSS:return s.expression(1,expression)
    # The adult female characters have the Lass face coordinates. Keep the
    # supplied skin shading and the ear details outside of the frontal mask.
    p=s.expression(5,expression)
    a=np.frombuffer(p,'>u2').reshape(32,64).astype(int)
    rgb=np.stack([((a>>bit)&31)*255/31 for bit in (11,6,1)],axis=2)
    yy,xx=np.mgrid[:32,:64]
    skin=pigment(SKIN[who])
    flesh=(rgb[:,:,0]-rgb[:,:,2]>20)&(rgb[:,:,0]>132)
    rgb[flesh]*=skin/pigment(0xffd8be)
    # Preserve the mother's own eyes. Give Ivy her half closed upper lid,
    # dark aubergine lashes and very small catchlight even in a 4 KiB page.
    if who in (MOM,AIDE):
        # The face source shades most of the cheeks. Carry its median
        # colour across the previous lip patch with a smooth falloff.
        aa=abs(xx-31.5)
        # Bring the warm neutral texels of the source into the same ramp
        # as the forearms and neckline, keeping the darker lid untouched.
        mid=np.clip((rgb[:,:,0]-139)/81,0,1)*np.clip((rgb[:,:,0]-rgb[:,:,1]-10)/28,0,1)
        rgb+=mid[...,None]*[25,39,48]
        target=skin*np.clip(.925+.046*(1-aa/24),.85,1.)[...,None]
        amount=np.clip((25-aa)/6,0,1)*np.clip((yy-19.8)/2.0,0,1)
        rgb+=amount[...,None]*(target-rgb)
        u=(xx-31.5)/4.35
        ink=np.clip(1.08-abs(yy-25.15+.92*u*u),0,1)*np.clip((1.12-abs(u))*5,0,1)
        rgb+=(pigment(0x7e372b)-rgb)*ink[...,None]
        if expression==2:
            r=u*u+((yy-25)/1.46)**2
            rgb[r<1]=[110,34,42]
            rgb[(r<.66)&(yy>25)]=[229,106,89]
        if who==MOM:
            # Small warm planes on both sides of the ridge. The lower
            # edge stays readable in a 30-pixel face at the kitchen table.
            rgb[20,30:32]=[255,233,205]
            rgb[20,32]=[230,167,126]
            rgb[21,30]=[255,228,192]
            rgb[21,31]=[206,131,90]
            rgb[21,32]=[180,109,80]
            rgb[22,31]=[235,182,140]
        return rgba5551(rgb)
    k=6
    y,x=np.mgrid[:32*k,:64*k]/k+.5/k
    sx=x-32
    x=abs(sx)
    fill=np.clip((26-x)*.29,0,1)
    base=rgb.repeat(k,0).repeat(k,1)
    page=base+(skin-base)*fill[:,:,None]
    def dye(mask,c):page[mask]=pigment(c)
    u=(x-12.1)/6.14
    lid=14.1+.68*u+.39*u*u
    if who==PRIMA:lid-=2.9
    low=18.1+.27*u-1.45*u*u
    brow=9.55-.65*u-1.12*(1-u*u)
    dye((abs(u)<1.06)&(abs(y-brow)<.49),0x502732)
    if expression==1:
        dye((abs(u)<1.03)&(abs(y-16+.68*u*u)<.65),0x48212b)
    else:
        eye=(abs(u)<.99)&(y>=lid)&(y<=low)
        dye(eye,0xfff9ee)
        h=14.6 if who==IVY else 14.24
        r=(x-11.4)**2/8.2+(y-h)**2/14.5
        dye(eye&(r<1.34),0x46242f)
        dye(eye&(r<.97)&(y>15.34),0xa54b48)
        dye(eye&(r<.53),0x291e29)
        dye(eye&((x-12.33)**2+(y-h-.83)**2<.84),0xfffcf5)
        dye((u>-.98)&(u<1.24)&(abs(y-lid)<.66),0x351b30)
        dye((u>.92)&(u<1.13)&(y>lid)&(y<low-.43),0x351829)
        dye((u>.88)&(u<1.28)&(abs(y-lid+(u-.88)*4)<.39),0x59283e)
    if who==IVY:
        # A tiny shaded plane and a warm edge on the underside. Both
        # stay on the bridge across open, speaking and blinking faces.
        ridge=1.0-np.abs(y-20.87)/1.86
        dye((sx>-.54)&(sx<2.14*ridge-.35)&(y<22.44),0xe29777)
        dye((sx<-.32)&(sx>-1.68*ridge-.29)&(y<21.61),0xffead2)
        dye((sx>-1.12)&(sx<1.0)&(abs(y-21.69+.38*sx)<.47),0xb96653)
    if who==PRIMA:
        lens=((x-12.1)/8.65)**2+((y-14.83)/5.38)**2
        dye((lens>.88)&(lens<1.21)|(x<3.9)&(abs(y-14.5)<.57),0x422434)
    # Single gently curved mouth, including during a blink.
    m=x/5.34
    dye((x<10)&(y>22.7)&(y<29),SKIN[who])
    dye((x<5.45)&(abs(y-25.58+1.10*m*m)<.44),0x802d32)
    if expression==2:
        r=m*m+((y-25.64)/1.65)**2
        dye(r<1,0x642038)
        dye((r<.7)&(y>25.56),0xe7847a)
    return rgba5551(page.reshape(32,k,64,k,3).mean((1,3)))

def fabric(who,purple=False):
    # Wrapped cloth charts. The last 8 columns hold separate swatches for
    # the waist trim and folded lapels on the mother's two palettes.
    v,u=np.mgrid[:32,:64]
    c=0xa578cb if purple else TOP[who]
    f=.948+.029*np.cos(u*.47+v*.14)+.044*np.sin(u*.25)
    f+=.041*np.cos(1.06*u-.3*v)*np.clip((v-21)/9,0,1)
    f-=.17*(np.abs(v-18.4+.12*abs(u-28))<.8)
    f-=.20*(np.abs(u-27.5)<1.0)
    page=pigment(c)*f[...,None]
    if who==MOM:
        page[(v-16)**2+(u-27.5)**2<1.3]=pigment(0xfff5ca)
        page[:,55:59]=pigment(c)*.77
        page[:,59:62]=pigment(c)*1.10
        page[:,62:]=pigment(c)*.94
        # The area below the lapel and sleeve swatches holds Mom's
        # folded bandana. Match the knot and purse to the current palette.
        page[15:,56:]=pigment(0x9862c6 if purple else 0xe66c2b)
        page[17:22,56:]=pigment(0xb985e2 if purple else 0xff872d)
        page[23:25,56:]=pigment(0xfff4db)
        page[26:30,56:]=pigment(c)
        page[30:,56:]=pigment(c)*.74
        page[17:29,58:60]*=1.05
        page[22:24,60:62]=pigment(0xffefd2)
        page[16:,56:]=np.minimum(255,page[16:,56:])
    return rgba5551(page)

def cloth_part(m,first):
    # The same unlit cloth sample is used for the bow, bag and strap.
    # Keep the vertex shading but let the costume page supply the hue.
    for tri in m.faces[0][first:]:
        m.faces[2].append(tuple(p[:4]+(grey((p[4]>>16)/255),57*32,19*32) for p in tri))
    del m.faces[0][first:]


def tied_wrap(m,far):
    # Orange's profile, fitted to Mom's smaller head and low side tie.
    # The front clears the eyebrows and her original swept bangs.
    from characters.bandana import BANDANA
    n=10 if far else 14
    m.material=2
    m.joint=JOINT['Head']
    prev=None
    for k in ((0,2,3,5) if far else range(6)):
        j,cx,y,z,w,d,tilt,shade,t=BANDANA[k]
        row=[]
        for i in range(n):
            angle=i*tau/n
            u,v=sin(angle),cos(angle)
            x=(cx+w*u)*(.884 if k==0 else .905)
            yy=y-.032+(tilt+.019*w/.327)*v
            zz=z+d*v*(.835 if v>0 else .965)-.009
            # The border uses a small cream stripe on the costume page.
            tone=.957+.081*v-.118*u+.029*cos(4*angle)-.095*(k==0)
            row.append(m.point((x,yy,zz),grey(tone),57.6+1.2*u+2*(1-v),16+14*t))
        if prev:m.join(prev,row)
        else:
            # Fold the lower rim under the fringe, closing the front gap.
            inner=[(round(x*.76),y-51,round(z*.77),j,grey(.46),a,b)
                   for x,y,z,j,c,a,b in row]
            m.join(inner,row)
        prev=row
    m.material=0
    first=len(m.faces[0])
    m.round(-.207,1.627,-.302,.075,.066,.076,0xf17a28,5)
    lock(m,(-.189,1.638,-.278),(-.244,1.673,-.309),
         (-.398,1.497,-.367),(-.277,1.518,-.283),0xf8892d)
    lock(m,(-.218,1.616,-.288),(-.165,1.587,-.331),
         (-.234,1.406,-.383),(-.287,1.504,-.351),0xf07326)
    cloth_part(m,first)


def face(m,s,role,far):
    # The original adult head is the bind-space reference for all three
    # expressions. UVs remain on the neutral surface when the mesh reduces.
    boy=role==CROSS
    w=.01715 if not boy else .0183
    h=.0160 if not boy else .0181
    def to_head(p):
        x,y,z=p[0]*w,1.374+(p[1]-s.lo)*h,p[2]*w
        if role==IVY and z>.145:
            z+=.021*clamp(1-(x/.061)**2-((y-1.501)/.052)**2)
        return x,y,z
    m.material=1
    m.joint=JOINT['Head']
    t,_,n=reduce_piece(gather(s,'face'),68 if far else 184)
    for a,uv,norm in zip(t,face_uv(s.face_pos(t)).clip(0,1),n):
        m.triangle(*[m.point(to_head(p),grey(.976+.025*max(0,l@[-.35,.61,.68])),63*u,31*(1-v))
                     for p,(u,v),l in zip(a,uv,norm)])
    m.material=0
    if role==IVY:
        ivy_bob(m,far)
        return
    hair=HAIR[role]
    cut=None if not boy else lambda p:p[:,1]<87
    t,_,n=reduce_piece(gather(s,'hair',cut),(72 if far else 198) if role==MOM else (85 if far else 256))
    for a,norm in zip(t,n):
        corners=[]
        for p,l in zip(a,norm):
            x,y,z=to_head(p)
            if role==PRIMA:
                x*=.82 if z<-.03 else .97
                y+=max(0,1.48-y)*.43
            elif role in (MOM,AIDE):
                # Fold the original bun back onto the tie and retain the
                # off-centre forelock and the curve behind the ears.
                if x<-.24 and z<-.115:x=-.24+(x+.24)*.25
                if y>1.90:y=1.9+(y-1.9)*(.54 if role==MOM else .78)
                if role==MOM:
                    # Tuck the hair under the wrap around the temples.
                    # Leave the forward fringe and the nape untouched.
                    band=clamp((.17-abs(z-.029-.84*(y-1.88)))*15)*clamp((y-1.54)*12)
                    x*=1-.116*band
                    y-=max(0,y-1.77)*.183*band
                    back=clamp((y-1.59)*5)*clamp((.036-z)*10)
                    z*=1-.24*back
                    y-=.047*back
            shade=.99+.30*l[1]+.12*l[2]-.16*l[0]
            corners.append(m.point((x,y,z),light(hair,shade)))
        m.triangle(*corners)
    if role in (MOM,AIDE):
        # A curved fall at the nape, hemmed in short upturned points.
        m.turn([(0,1.64,-.226,.106,.121,hair),
                (0,1.47,-.239,.178,.108,0x302d31 if role==MOM else hair),
                (0,1.33,-.211,.224,.127,hair),
                (0,1.30,-.194,.087,.062,light(hair,.74))],7 if far else 10,True)
        for side in (-1,1):
            lock(m,(side*.068,1.52,-.262),(side*.239,1.39,-.193),
                 (side*.306,1.403,-.210),(side*.19,1.344,-.299),hair)
            lock(m,(side*.143,1.46,-.274),(side*.18,1.368,-.162),
                 (side*.261,1.28,-.234),(side*.123,1.33,-.31),light(hair,.88))
        if role==MOM:
            tied_wrap(m,far)
    if role==CROSS:
        # Orange, upswept hair and the spiked silhouette of cross1.png.
        m.turn([(0,1.711,-.035,.281,.246,hair),(0,1.864,-.038,.308,.245,hair),
                (0,1.99,-.055,.18,.167,0xde7334),(0,2.01,0,0,0,hair)],9)
        for j in range(11):
            a=j*tau/11
            b=a+.46
            c=a+.27
            r=.303+(j%5)*.012
            lock(m,(.159*sin(a),1.932,.159*cos(a)-.031),(.247*sin(b),1.81,.247*cos(b)-.038),
               (r*sin(c+.34),1.89+.064*(j%3),r*cos(c+.34)-.10),(.301*sin(a),1.784,.288*cos(a)-.034),hair)

def lock(m,a,b,tip,r,c):
    # Four-sided locks avoid pinholes as the character turns around.
    m.patch([a,b,r],light(c,1.10))
    m.patch([r,b,tip],light(c,.90))
    m.patch([a,r,tip],c)
    m.patch([a,tip,b],light(c,.68))

def ivy_bob(m,far):
    plum=0x783872
    # Smooth crown. The back quarters are carried past the jaw, with the
    # shorter centre strands stopping above the eyes in the front view.
    m.turn([(0,1.781,-.038,.31,.284,plum),
            (0,1.86,-.037,.303,.272,0x873f7e),
            (0,1.959,-.045,.233,.217,0x914a8b),
            (0,2.021,-.049,.116,.124,0xa25196),
            (0,2.036,-.04,0,0,0x93448c)],10 if far else 16)
    n=9 if far else 14
    rows=[]
    for y,w,d,spread,ink in [(1.86,.299,.267,.614,0x88467d),
                              (1.684,.32,.298,.735,plum),
                              (1.406,.288,.273,.826,0x642860),
                              (1.396,.238,.223,.85,0x452047)]:
        row=[]
        for j in range(n+1):
            a=spread+(tau-2*spread)*j/n
            q=cos(a)
            row.append(m.point((w*sin(a),y-.02*q,d*q-.038),
                light(ink,1.04+.072*q-.13*sin(a))))
        if rows:m.join(rows[-1],row,False)
        rows.append(row)
    # Irregular blunt bangs, opening just above the brow at the parting.
    roots=[(-.259,1.841,.126),(-.189,1.862,.203),(-.107,1.875,.236),
           (-.017,1.89,.242),(.068,1.87,.244),(.173,1.85,.203),(.257,1.824,.129)]
    tips=[(-.227,1.588,.188),(-.145,1.66,.237),(-.041,1.608,.262),
          (.055,1.685,.26),(.134,1.656,.239),(.202,1.613,.189)]
    for i,(a,b,p) in enumerate(zip(roots,roots[1:],tips)):
        x,y,z=[(a[j]+b[j])*.5 for j in range(3)]
        lock(m,a,b,p,(x,1.769,z+.041),0x73316f if i%2 else plum)
        if i:m.patch([tips[i-1],a,(p[0],p[1]+.058,p[2])],0x63265e)
    for s in (-1,1):
        lock(m,(s*.204,1.818,.192),(s*.325,1.742,.065),
             (s*.235,1.348,.128),(s*.295,1.47,.098),0x6d2f69)
        m.patch([(s*.311,1.706,.08),(s*.235,1.348,.128),(s*.303,1.389,-.06)],0x652a5c)
        # The three flared points over each shoulder are characteristic
        # of Ivy's outline in the supplied front and three-quarter art.
        for i,(y,x,z) in enumerate([(1.535,.415,-.109),(1.436,.493,-.081),
                                    (1.333,.437,-.097),(1.271,.34,-.163)]):
            lock(m,(s*.19,1.53-i*.023,-.15),(s*.28,1.481-i*.02,.014),
                 (s*x,y,z),(s*(.33-i*.019),1.426-i*.038,-.119),light(plum,1-.094*i))
    m.turn([(0,1.578,-.16,.218,.156,0x72306a),
            (0,1.395,-.17,.246,.172,0x54214f),
            (0,1.38,-.16,.19,.109,0x3c213d)],7 if far else 10,True)

def arm_chains(m,role,far):
    skin=SKIN[role]
    m.material=0
    m.joint=JOINT['Neck']
    m.turn([(0,1.196,-.009,.091,.083,light(skin,.84)),
            (0,1.383 if role==IVY else 1.429,.02,.078,.069,skin)],6 if far else 9)
    long=role in (IVY,AIDE)
    arms(m,FAR if far else FIELD,skin,sleeved=True)
    if role==PRIMA:
        # Strapless cocktail dress, shoulder summer gloves.
        for s in (-1,1):
            m.joint=8+(s>0)
            m.round(s*.194,1.228,-.024,.113,.081,.081,skin,6)
    for side in (-1,1):
        arm=10 if side<0 else 13
        clav=8+(side>0)
        c=COAT if long else TOP[role]
        if role==PRIMA:c=0x40273d
        rows=[(.136,1.294,-.026,.041,.058,clav,1),
              (.213,1.27,-.023,.086,.083,weighted(arm,clav,.61),1.04),
              (.246,1.184,-.021,.096,.094,arm,.99),
              (.256,1.144,-.012,.101,.092,arm,.90),
              (.254,1.131,-.012,.099,.093,arm,1.09)]
        if long or role==PRIMA:
            rows=rows[:3] if long else [(.259,1.105,-.014,.069,.066,arm,1.32)]
            rows.extend([(.269,1.051,-.018,.088,.09,weighted(arm,arm+1,.34),.89),
                         (.27,1.018,-.017,.087,.09,weighted(arm,arm+1,.57),1.),
                         (.281,.932,.013,.078,.079,arm+1,.93),
                         (.283,.907,.024,.082,.081,arm+1,1.08),
                         (.286,.896,.027,.074,.070,arm+1,.89)])
        prev=None
        for k,(x,y,z,w,d,j,l) in enumerate(rows):
            if far and k in (2,len(rows)-2):continue
            n=5 if far else 8
            m.joint=j
            row=m.loop(x*side,y,z,w,d,light(c,l),n,tilt=.10)
            if role==MOM:
                m.material=2
                val=(56 if l<.95 else 60 if l>1.02 else 63)*32
                row=[p[:4]+(grey(.95+.08*cos(i*tau/n)),val,13*32) for i,p in enumerate(row)]
            if prev:m.join(prev,row)
            prev=row
        m.material=0

def body(m,role,far):
    chest=TOP[role]
    skin=SKIN[role]
    n=9 if far else 14
    # Waist, ribcage and fitted shirt. The collar and trim overlap the
    # curved surface by at least two RSP units to keep depth stable.
    rows=[(.812,.134,.115,0.,.86),(.906,.149,.123,0.,.94),(.962,.144,.134,.001,1.),
          (1.049,.163,.149,.012,.84),(1.134,.185,.178,.016,1),
          (1.207,.196,.153,-.002,1.05),(1.255,.184,.113,-.018,1.08),
          (1.288,.096,.083,-.014,1.)]
    prev=None
    for k,(y,w,d,z,strength) in enumerate(rows):
        if far and k in (1,3):continue
        m.material=0 if k>=6 and role!=MOM and role!=CROSS else 2 if role==MOM else 0
        tint=skin if k>=6 and role not in (MOM,CROSS) else chest
        if role==PRIMA and k==4:tint=0x5b2d42
        row=[]
        for i in range(n+1):
            angle=(i/n-.5)*tau
            p=(w*sin(angle),y+.016*cos(angle) if k==6 else y,z+d*cos(angle))
            m.joint=weights('local',p,BODY)
            value=strength*(.94+.073*cos(angle)-.086*sin(angle))
            row.append(m.point(p,light(tint,value) if role!=MOM else grey(value),i/n*54,(1.30-y)*67))
        if prev:m.join(prev,row,False)
        prev=row
    m.material=0
    m.joint=3
    if role in (IVY,AIDE,PRIMA):
        m.turn([(0,1.202,0,.131,.132,skin),(0,1.26,-.01,.182,.11,skin),
                (0,1.3,-.022,.092,.084,light(skin,.86))],n,True)
    else:
        m.patch([(-.092,1.305,.081),(.091,1.305,.081),(0,1.153,.218)],0xfff5de)
        for side in (-1,1):
            if role==MOM:
                m.material=2
                m.triangle(*[m.point(p,c,61,8) for p,c in zip(
                    [(side*.099,1.32,.068),(side*.181,1.209,.14),(0,1.146,.21)],
                    [0xffffff,0xfffaff,0xc6c3ca])])
            else:
                m.patch([(side*.082,1.31,.05),(side*.168,1.201,.144),(0,1.143,.209)],0x2a2433)
        m.material=0
        if role==MOM:
            m.round(0,1.089,.192,.019,.019,.009,0xffedd0,5)

def coat(m,s,far):
    # Adapt the vertical drape of the Scientist's coat, opening its front
    # over the waist of the Beauty base. The sleeve points go on arm bones.
    p=np.unique(gather(s,'tops')[0].reshape(-1,3),axis=0)
    n=9 if far else 15
    bottom=np.percentile(abs(p[p[:,1]<42,0]),96)
    prev=[]
    for k,(y,w,d,z,gap) in enumerate([
        (.424,bottom*.01446,.199,-.014,.92),(.613,.28,.178,-.013,.88),
        (.777,.266,.185,.0,.82),(.946,.217,.151,-.007,.65),
        (1.051,.206,.17,.009,.72),(1.14,.222,.196,.003,.73),
        (1.239,.244,.158,-.01,.54),(1.29,.187,.119,-.021,.38),
        (1.317,.092,.097,-.018,.37)]):
        if far and k in (1,4,6):continue
        row=[]
        for i in range(n+1):
            a=gap+(tau-2*gap)*i/n
            x=w*sin(a)
            xyz=x,y,z+d*cos(a)
            m.joint=weights('local',xyz,BODY)
            if k<2:m.joint=weighted(1,19 if x>=0 else 16,.43 if k==0 else .22)
            val=.95+(.067 if k>4 else .014)*cos(a)-.057*sin(a)
            if k==0:val-=.043
            if i%4==2 and k<3:val-=.065
            row.append(m.point(xyz,light(COAT,val)))
        if prev:m.join(prev,row,False)
        prev=row
    m.joint=3
    for side in (-1,1):
        a=(side*.09,1.33,.055)
        b=(side*.197,1.254,.112)
        c=(side*.143,1.201,.175)
        d=(side*.115,1.127,.162)
        e=(side*.055,1.262,.136)
        m.patch([a,b,e],0xfffcfb)
        m.patch([b,c,e],0xe5dcf4)
        m.patch([e,c,d],0xfffaff)
        m.patch([c,(side*.186,1.186,.146),d],0xd6d0ed)
    m.round(.115,1.252,.158,.038,.034,.017,0x4ba5c1,6)
    if not far:m.round(.106,1.263,.173,.016,.012,.005,0xc3f4ff,5)


def legs(m,s,role,far):
    # Refit the original bent knee and ankle contours to Orange's skeleton.
    m.material=0
    h=[0,6,18,36,55,64,81]
    scale=[0,.094,.211,.414,.608,.733,.87]
    def geometry(source,count,foot):
        surface,_,normal=reduce_piece(source,count)
        for tri,n in zip(surface,normal):
            row=[]
            for (x,y,z),l in zip(tri,n):
                a=x*.01465
                if foot and role==MOM:a=x*.0152
                xyz=(a,float(np.interp(y,h,scale)),z*.0153)
                m.joint=weights('leg',xyz,LEG_L if x<0 else LEG_R)
                base=SKIN[role]
                if foot:
                    base={IVY:0xf08398,MOM:0xe87630,PRIMA:0x653148,AIDE:0x455980}[role]
                    if y<1.3:base=light(base,.57)
                    if role==MOM and y>2.25 and z>4:base=SKIN[role]
                row.append(m.point(xyz,light(base,.956+.103*(l@[-.45,.71,.59]))))
            m.triangle(*row)
    if role==CROSS:
        clothe(m,s,1,'leg',36 if far else 92,raw=True)
        for side in (-1,1):
            m.joint=18 if side<0 else 21
            m.turn([(side*.101,.007,.035,.085,.151,0x261c24),
                    (side*.101,.086,.038,.087,.157,0xa6321c),
                    (side*.101,.174,-.021,.076,.085,0xffbe5f)],6,True)
        return
    p,uv,n,_=s.model['body'][0]
    use=(p[:,:,1].mean(1)<69)
    geometry((p[use],uv[use],n[use]),58 if far else 138,False)
    if role==MOM:
        geometry(s.model['body'][1][:3],44 if far else 101,True)
        for side in (-1,1):
            m.joint=18 if side<0 else 21
            for z,y in ((.101,.095),(.029,.112)):
                m.turn([(side*.102,y-.033,z,.08,.029,0xb35e24),
                        (side*.102,y,z,.069,.026,0xf28d40)],6,True)
    else:
        geometry(gather(s,'shoes'),48 if far else 113,True)

def skirt(m,s,role,far):
    bottom=SKIRT[role]
    m.material=0
    if role==MOM:
        # Rebuild the pleats as a few even rings through the original
        # waist and hem. Decimation alone removed nearly all of the front
        # hem, leaving too few vertices for the cloth to follow both knees.
        prev=None
        n=10 if far else 16
        for k,(y,w,d) in enumerate([(.366,.284,.204),(.399,.286,.218),
                       (.509,.275,.222),(.618,.254,.215),(.718,.222,.188),
                       (.807,.189,.155),(.868,.174,.143)]):
            if far and k in (1,4):continue
            row=[]
            for i in range(n):
                angle=(i+.5)*tau/n
                u,v=sin(angle),cos(angle)
                pleat=.5+.5*cos(angle*6+.4)
                fold=clamp((.814-y)*3)
                # The front follows the thighs. Let the side folds hang
                # lower and keep the back close to the seat.
                x=w*u*(1-.041*fold*pleat)
                z=d*v*(1-.051*fold*pleat)
                weight=clamp((.799-y)*3.04)*clamp(.54+.384*v)
                m.joint=weighted(1,19 if x>0 else 16,weight)
                shade=.974+.069*v-.089*u-.064*pleat*fold-.066*(k==0)
                row.append(m.point((x,y+.022*fold*(1-v),z),light(bottom,shade)))
            if prev:m.join(prev,row)
            prev=row
        m.joint=1
        m.turn([(0,.833,.007,.178,.151,0x926332),
                (0,.849,.007,.186,.164,0xffeaaf),
                (0,.893,.007,.182,.153,0xfff2c0)],12)
        m.round(.027,.866,.171,.033,.035,.014,0xe67322,6)
        # The clasp stays gold in both color schemes.
        first=len(m.faces[0])
        m.joint=1
        m.turn([(-.257,.695,-.066,.068,.125,0xa54a20),
                (-.256,.732,-.066,.082,.151,0xc5531c),
                (-.251,.884,-.069,.079,.143,0xed7726),
                (-.239,.926,-.071,.052,.131,0xb44519)],8,True,power=.71)
        m.patch([(-.34,.881,.042),(-.339,.889,-.189),(-.345,.792,-.152),(-.346,.789,.01)],0xc95524)
        cloth_part(m,first)
        m.round(-.347,.799,-.059,.012,.023,.02,0xf9ba68,6)
        first=len(m.faces[0])
        prev=None
        for x,y,z,j in [(-.264,.88,-.202,1),(-.199,1.04,-.158,2),
                (-.157,1.269,-.114,3),(-.152,1.31,-.021,8),
                (-.158,1.26,.113,3),(-.171,1.155,.162,3),
                (-.227,.957,.111,2),(-.265,.828,.075,1)]:
            m.joint=j
            row=[m.point((x+i,y,z),0x6a351b) for i in (-.022,.022)]
            if prev:m.join(prev,row,False)
            prev=row
        cloth_part(m,first)
    elif role==CROSS:
        for side in (-1,1):
            m.joint=16 if side<0 else 19
            m.turn([(side*.106,.579,.0,.106,.117,0x7c4124),
                    (side*.106,.63,.0,.107,.118,0xc47532),
                    (side*.099,.818,.0,.104,.127,0xc46925)],7)
        m.joint=1
        m.turn([(0,.747,.0,.185,.125,bottom),(0,.883,.0,.168,.135,0x583f2b)],9)
    else:
        last=[]
        for k,(y,w,d) in enumerate([(.573,.228,.154),(.615,.23,.153),(.744,.218,.16),
                                    (.81,.185,.153),(.873,.177,.151)]):
            n=8 if far else 12
            row=[]
            for i in range(n):
                a=i*tau/n
                p=(w*sin(a),y,d*cos(a)-.007)
                m.joint=weighted(1,19 if p[0]>=0 else 16,clamp((.79-y)*1.6)*min(1,abs(p[0])*7))
                row.append(m.point(p,light(bottom,.95+.078*cos(a)-.155*sin(a)-.13*(k==0))))
            if last:m.join(last,row)
            else:
                for j in range(1,n-1):m.triangle(row[0],row[j],row[j+1])
            last=row
        if role==PRIMA:
            m.joint=1
            m.turn([(0,.846,.0,.176,.152,0xb73246),(0,.888,.0,.177,.152,0xe35656)],10)
            m.round(.046,.864,.157,.039,.032,.016,0xffbe5e,6)

def coat_pockets(m,far):
    # Sew a slightly flared patch over each hip. The high corner of the
    # opening catches the cuff when Ivy rests her hand inside.
    m.material=0
    m.joint=1
    for side in (-1,1):
        prev=None
        for i,(y,w,d,shade) in enumerate([
                (.666,.281,.185,.75),(.681,.292,.195,.92),
                (.817,.302,.224,.98),(.837,.303,.230,.69),
                (.843,.312,.232,1.05),(.862,.311,.231,1.06),
                (.862,.246,.162,.53)]):
            if far and i in (1,2,4):continue
            row=[]
            for k in range(4):
                a=.85+k*.272
                v=y+(k/3-.5)*(.052 if i>1 else .022)
                if i<2 and k in (0,3):v+=.022
                row.append(m.point((side*w*sin(a),v,d*cos(a)+.015),light(COAT,shade-.03*k)))
            if prev:m.join(prev,row,False)
            prev=row


def tailor_ivy(m,first):
    # The Scientist's coat was designed for a wider torso. Taper the
    # shoulder seam into the collar, keeping the cuffs clear of her hips.
    # Apply the same rest-space edit to the underlying arm and the lapels.
    # Set the bob, bangs and face down together above the short collar.
    # The speech and throw clips use the same neutral head as the field.
    for faces,i in zip(m.faces,first):
        for j in range(i):
            faces[j]=tuple((p[0],p[1]-111,*p[2:]) for p in faces[j])
    def point(p):
        x,y,z=p[:3]
        shoulder=clamp((y/2048-.912)/.30)
        outer=clamp((abs(x)/2048-.057)/.151)
        x=round(x*(.975-.15*shoulder))
        y-=round(2048*.037*outer*shoulder)
        return (x,y,z,*p[3:])
    for faces,i in zip(m.faces,first):
        for j in range(i,len(faces)):
            faces[j]=tuple(point(p) for p in faces[j])


def convert(folder):
    sources={}
    FOLDER.mkdir(exist_ok=True)
    for tag in ('Mother','Beauty','Scientist','Youngster'):
        path=next(folder.glob('*Eevee*'+tag+'.zip'))
        s=sources[tag]=Source(path)
        if tag in ('Mother','Beauty'):
            s.girl=True
            s.lo=117.75;s.height=24.65;s.width=32.
    for role,(name,scale) in enumerate(NEW,6):
        s=sources['Youngster' if role==CROSS else 'Mother' if role in (MOM,AIDE) else 'Beauty']
        pages=b''.join(face_tex(s,role,i) for i in range(3))+fabric(role)
        if role==MOM:pages+=fabric(role,True)
        (FOLDER/(name+'.rgba16')).write_bytes(pages)
        for far in (False,True):
            m=Model()
            face(m,s,role,far)
            first=list(map(len,m.faces))
            arm_chains(m,role,far)
            body(m,role,far)
            if role in (IVY,AIDE):coat(m,sources['Scientist'],far)
            if role==IVY:
                coat_pockets(m,far)
                tailor_ivy(m,first)
            skirt(m,s,role,far)
            legs(m,sources['Beauty'] if role==AIDE else s,role,far)
            buf=m.compile()
            print(name,'far' if far else 'near',sum(map(len,m.faces)),'tris',len(buf))
            (FOLDER/(name+('_far' if far else '')+'.mesh')).write_bytes(buf)

def entries(templates=False):
    cast=[(ART/(name+'.mesh')).read_bytes() for name in ('cast','cast_far')]
    faces=(ART/'faces.rgba16').read_bytes()
    wardrobe=(ART/'outfit.rgba16').read_bytes()
    for i,(name,scale) in enumerate(CAST[1:]):
        if name=='Fisher':
            # Trainer class 37 already points directly at the field role.
            # Keep one shared copy of the supplied Fisherman for both.
            from characters.coach_distance import sideline_mesh
            data=(ART/'trainers'/'Fisherman.model').read_bytes()
            info={}
            groups=mesh_batches(data,stats=info)
            yield name,scale,data[:info['end']],sideline_mesh(groups),data[-16384:]
            continue
        def take(blob):
            start=unpack_from('>I',blob,i*4)[0]
            end=unpack_from('>I',blob,i*4+4)[0] or len(blob)
            return blob[start:end]
        yield name,scale,take(cast[0]),take(cast[1]),faces[i*12288:(i+1)*12288]+wardrobe[i*4096:(i+1)*4096]
    for role,(name,scale) in enumerate(NEW,6):
        if not templates and role in STORY_TRAINERS:
            from characters.coach_distance import sideline_mesh
            _,trainer,height=STORY_TRAINERS[role]
            data=(ART/'trainers'/(trainer+'.model')).read_bytes()
            near,pages=data[:-16384],data[-16384:]
            yield name,height*.01,near,sideline_mesh(mesh_batches(near)),pages
            continue
        yield (name,scale,*[(FOLDER/(name+s)).read_bytes() for s in ('.mesh','_far.mesh','.rgba16')])

def build_bank():
    bank=bytearray()
    header=['// Generated by tools/people.py. Decoded mesh and texture offsets in people.bin.',
            '#pragma once', 'typedef struct {unsigned near_at,far_at,tex_at; unsigned short near_len,far_len;} ActorAsset;',
            'static const ActorAsset actor_assets[]={ {0},']
    scales=['1.f']
    peak=0
    for role,(name,scale,near,far,pages) in enumerate(entries(templates=True),1):
        assert len(pages)==4096*(5 if role==MOM else 4)
        if role in STORY_TRAINERS:
            # Shared meshes and clothing live in coaches.bin. The legacy
            # expression pages are still used by other trainer classes.
            near=far=b''
            pages=pages[:3*4096]
            scale=STORY_TRAINERS[role][2]*.01
        offsets=[]
        lengths=[]
        for data in (near,far,pages):
            offsets.append(len(bank))
            bank.extend(data)
            bank.extend(bytes(-len(bank)%16))
            lengths.append(len(bank)-offsets[-1])
        for data in (near,far):
            if not data:continue
            stats={}
            mesh_batches(data,0,stats)
            assert stats['end']==len(data)
        peak=max(peak,*lengths[:2])
        scales.append('%.4ff'%scale)
        header.append('    {%d,%d,%d,%d,%d}, // %s'%(*offsets,*lengths[:2],name))
    header+=['};','static const float actor_scale[]={'+','.join(scales)+'};',
             'enum { ACTOR_BYTES=%d, PEOPLE_LENGTH=%d };'%(peak,len(bank))]
    (BASE/'src'/'people_data.h').write_bytes(('\n'.join(header)+'\n').encode('utf8'))
    from people_codec import encode
    bank=encode(bank, '\n'.join(header))
    (BASE/'filesystem'/'people.bin').write_bytes(bank)
    print(len(scales)-1,'people,',len(bank),'bytes ROM, mesh slot',peak)

if __name__=='__main__':
    if len(sys.argv)!=2:raise SystemExit(__doc__)
    if sys.argv[1]!='--pack':convert(Path(sys.argv[1]))
    build_bank()
