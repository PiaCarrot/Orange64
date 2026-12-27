"""Cloth and leather for Orange's standalone fitting room, in 64x32 pages."""
from math import pi
from struct import pack_into, unpack_from
import numpy as np

from .cast import ART, channels, light
from orange import FACE, WRAP, POLO, KHAKI, SHOE
from .orange_pages import U, V, clamp, face, mix, pack, paint, rgb, wash
from .rocket_mark import edges, STEM

# Wrap, shirt, shorts, trim. These are material dyes, not screen tints.
DYES={
    'LAGOON':   (0x25dec8,0x10afbb,0x175679,0xffc04c),
    'BLOSSOM':  (0xff8dad,0xef557f,0x673f69,0xffe6bf),
    'CITRUS':   (0xffd742,0x69bb43,0x284876,0xffd546),
    'MIDNIGHT': (0x675bad,0x393c7c,0xa892d7,0x70e9cb),
}


def dye(code,base):
    r,g,b=channels(code)
    amount=(.62*r+.38*g)/202
    return light(base,amount)


def dye_mesh(data,palette):
    # Change only the solid-colour bow, sleeves, collar and wristbands.
    # Keep the original strips, skin, joint selectors and shoe contacts.
    wrap,shirt,_,trim=palette
    data=bytearray(data)
    at=0
    while True:
        n,_,material,count=unpack_from('>4H',data,at)
        if not n:break
        for i in range(n if not material else 0):
            p=at+8+16*i
            joint,code=unpack_from('>HI',data,p+6)
            j=joint&31
            r,g,b=channels(code)
            if j in (3,5,8,9,10,13) and g<r*.71:
                tint=dye(code,wrap if j==5 else shirt)
            elif j in (11,14) and r<115 and r-g<12:
                tint=light(trim,(r+g)/136)
            else:continue
            pack_into('>I',data,p+8,tint)
        at=(at+8+16*n+2*count+7)&~7
    return bytes(data)


def dye_pages(palette):
    wrap,shirt,shorts,trim=palette
    pages=np.fromfile(ART/'hero.rgba16',dtype='>u2').reshape(-1,32,64).astype(int)
    result={}
    for mat,ink in ((WRAP,wrap),(POLO,shirt),(KHAKI,shorts),(SHOE,trim)):
        source=pages[mat-2]
        r,g,b=[((source>>i)&31)*255//31 for i in (11,6,1)]
        warm=(r>g*1.12)&(g>b*1.17)&(r>89)
        if mat==KHAKI:warm=r>112
        if mat==SHOE:warm&=g<r*.82
        strength=(.62*r+.38*g)/(213 if mat==KHAKI else 202)
        new=np.clip(wash(ink,strength),0,255).astype(int)
        r,g,b=new.transpose(2,0,1)
        tinted=((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|1
        result[mat]=np.where(warm,tinted,source).astype('>u2').tobytes()
    return result


def indigo_wrap():
    # Indigo's large light fold is visible even in his 56-pixel GBC sprite.
    theta=2*pi*(U-.5)
    dip=V-.055*np.sin(theta+.4)-.039*np.cos(2*theta)
    page=mix(rgb(0xbd8de5),rgb(0x56347a),.28+.85*V+.12*np.sin(2*theta))
    crease=np.abs(np.sin(theta))**3*np.cos(14*dip)
    page*=1+.092*crease[...,None]
    paint(page,dip>.59,0x3c2859)
    paint(page,dip>.617,0xffefd1)
    paint(page,dip>.851,0xe8cdb0)
    paint(page,dip>.907,0x46265e)
    return pack(page)


def rocket_wrap(white):
    """Gathered twill, folded hem and a small embroidered R above the temple."""
    theta=2*pi*(U-.5)
    fold=V+.042*np.sin(theta-.6)+.03*np.cos(2*theta)
    side=np.sin(theta)**2
    page=mix(rgb(0xfffdf8 if white else 0x545362),
             rgb(0xc9c8d6 if white else 0x222231),.12+.79*V+.16*np.sin(theta))
    page*=1+(.07*np.cos(17*fold)*side-.14*np.exp(-((fold-.72)/.034)**2))[...,None]
    paint(page,(fold>.878)&(fold<.921),0x353447 if white else 0xe3e1ed)
    # Keep the mark upright on the sloping crown above the eyebrow.
    u=(U-.330)/.101
    v=(V-.298)/.455
    bounds=np.array([edges(float(t)) for t in np.clip(v[:,0],0,1)])
    mask=(v>=0)&(v<=1)&(u>=0)&(u<=bounds[:,1,None])&((u<STEM)|(u>=bounds[:,0,None]))
    paint(page,mask,0xf31531 if white else 0xff2c40)
    return pack(page)


def shirt(name):
    # The torso is a cylindrical unwrap with the seam on the spine.
    # Centre the supplied badge in *projected* space, not along the arc.
    theta=2*pi*(U-.5)
    x=np.sin(theta)
    a=np.abs(x)
    front=np.cos(theta)>0
    pearl=name=='ROCKET_WHITE'
    base={'SEIFUKU':0xfff9e9,'SANTA':0xe61f36,'INDIGO':0x8351b1,
          'ROCKET':0x3a3947,'ROCKET_WHITE':0xfffbf4}[name]
    folds=.042*np.cos(46*U+4*V)*clamp((V-.53)*3)
    page=wash(base,1.045+folds-.094*V-.039*x)
    if name=='SEIFUKU':
        y=V+.39*a
        bib=np.where(front,y,V+.06*a)
        paint(page,bib<.54,0x202849)
        paint(page,(bib>.425)&(bib<.467),0xd5e9ff)
        paint(page,(bib>.343)&(bib<.372),0xd5e9ff)
        paint(page,front&(y<.32),0xfff5df)
        paint(page,V>.935,0x32395c)
    elif name=='SANTA':
        paint(page,front&(a<.125),0xa40f2c)
        paint(page,front&(a<.091),0xfff4d9)
        for y in (.347,.574,.781):
            button=((a-.28)/.084)**2+((V-y)/.042)**2
            paint(page,front&(button<1.4),0x802725)
            paint(page,front&(button<1.),0xfec449)
            paint(page,front&(button<.46)&(V<y),0xffefaa)
    elif name=='INDIGO':
        paint(page,a>.832,0x483569)
        paint(page,(a>.769)&(a<.843),0xce9cdd)
        paint(page,front&(a<.088),0x452755)
        paint(page,front&(a<.041),0xffe6ce)
        paint(page,front&(V+.48*a<.30),0xfce9c9)
        paint(page,(V>.904),0x4a3767)
        # The strap follows the supplied trainer's opposite hip pouch.
        strap=np.abs(x+.809-1.81*V)
        paint(page,strap<.265,0x242239)
        paint(page,strap<.195,0x464356)
        paint(page,(strap<.22)&(V>.697)&(V<.798)&front,0xf9c66e)
        paint(page,(strap<.128)&(V>.723)&(V<.772)&front,0x282037)
    else:
        if pearl:
            # A raised white jacket above the charcoal underlayer.
            cut=V-.050*a
            paint(page,cut>.733,0xbec0d9)
            paint(page,cut>.796,0x252437)
            paint(page,cut>.872,0x383746)
        else:
            paint(page,(a>.89)&(V>.31),0x2d2d3a)
            paint(page,V>.922,0x585566)
        u=x/.993+.5
        v=(V-.238)/.459
        # rocket_mark uses the exact outline of the supplied red R.
        bounds=np.array([edges(float(t)) for t in np.clip(v[:,0],0,1)])
        mask=front&(v>=0)&(v<=1)&(u>=0)&(u<=bounds[:,1,None])&(
            (u<STEM)|(u>=bounds[:,0,None]))
        for axis,radius in ((0,4),(1,5)):
            for direction in (-1,1):
                paint(page,np.roll(mask,radius*direction,axis=axis),0x741331 if pearl else 0x181422)
        paint(page,mask,0xff2139)
        paint(page,mask&(v<.11),0xff555a)
        paint(page,mask&(v>.89),0xe7142e)
    return pack(page)


def skirt(name):
    theta=2*pi*(U-.5)
    if name=='SEIFUKU':
        crease=np.cos(theta*12)
        page=wash(0x364777,.94+.204*crease-.088*np.sin(theta*12)-.094*V)
        paint(page,(V>.791)&(V<.846),0xe1ecff)
        paint(page,(V>.884)&(V<.94),0x97b2dd)
    elif name=='SANTA':
        page=wash(0xe52635,1-.103*V+.113*np.sin(theta*8))
        paint(page,V>.716,0xb31225)
        edge=V+.019*np.cos(16*theta)
        paint(page,edge>.75,0xfffbe6)
        paint(page,edge>.928,0xe4d9ca)
    elif name=='INDIGO':
        page=wash(0x373247,.986+.078*np.cos(theta*6+V*3))
        paint(page,V>.81,0x524762)
        paint(page,V>.947,0x221e38)
        paint(page,V<.196,0x261f32)
    else:
        pearl=name=='ROCKET_WHITE'
        page=wash(0xfaf7f4 if pearl else 0x3f3d50,1-.126*V+.046*np.sin(theta*7))
        paint(page,V>.931,0xb1b5cd if pearl else 0x242437)
    return pack(page)


def footwear(name):
    # The toe occupies the middle two twelfths. The sole and upper meet
    # around both sides of the foot, so no light lace crosses the heel.
    a=np.abs(U-.5)
    if name=='SEIFUKU':
        page=mix(rgb(0x97543b),rgb(0x492c2c),.41+.5*V+.14*np.sin(17*U))
        paint(page,(a<.207)&(V<.44),0x402126)
        paint(page,(a<.219)&(V>.29)&(V<.414),0x864532)
        paint(page,(a<.071)&(V>.286)&(V<.387),0xf7c56d)
    else:
        snowy=name=='SANTA'
        pearl=name=='ROCKET'
        page=wash(0xeee9ed if pearl else 0x362c38,1.01-.23*V+.058*np.cos(18*U))
        paint(page,(a<.21)&(V>.448)&(V<.538),0xd7d9e4 if pearl else 0x292532)
        if snowy:
            paint(page,(V>.094)&(V<.291),0xaa2532)
            paint(page,(a<.070)&(V>.081)&(V<.327),0xffc74b)
            paint(page,(a<.029)&(V>.137)&(V<.262),0x6d302d)
    paint(page,V>.779,0x352735)
    paint(page,V>.831,0x514150)
    paint(page,V>.925,0x231e29)
    return pack(page)


def collection(name):
    result={POLO:shirt(name),KHAKI:skirt(name)}
    if name=='INDIGO':
        result[WRAP]=indigo_wrap()
        result[SHOE]=dye_pages((0,0,0,0x8952ba))[SHOE]
    else:
        if name in ('ROCKET','ROCKET_WHITE'):
            result[FACE]=face(False,rocket=True)
            result[FACE+1]=face(True,rocket=True)
            result[WRAP]=rocket_wrap(name=='ROCKET_WHITE')
        result[SHOE]=footwear(name)
    return result
