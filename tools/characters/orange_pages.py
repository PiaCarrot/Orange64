"""Paint Orange's texture pages in model space.

The palette was sampled from the supplied Orange2.png. All nine pages
fit one TMEM load each. Coverage is integrated in the final texel grid.
"""
from math import pi
from pathlib import Path
import numpy as np

ELAINE = Path(__file__).resolve().parents[2] / 'art' / 'elaine'

N=8
Y,X=np.mgrid[:32*N,:64*N]/float(N)+.5/N
U,V=X/64,Y/32

def rgb(code):
    return np.array([code>>16,(code>>8)&255,code&255],dtype=float)

def clamp(x):
    return np.clip(x,0.,1.)

def mix(a,b,t):
    t=clamp(t)[...,None]
    return a*(1-t)+b*t

def wash(base,mass):
    return rgb(base)*np.asarray(mass)[...,None]

def paint(page,where,pigment):
    page[where]=rgb(pigment)

def pack(page,ink=0.):
    sample=page.reshape(32,N,64,N,3)
    block=sample.mean((1,3))
    if ink:
        block=(1-ink)*block+ink*sample.min((1,3))
    r,g,b=np.rint(np.clip(block,0,255)).astype(np.uint16).transpose(2,0,1)
    return (((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|1).astype('>u2').tobytes()

def face(shut, sleepy=False, *, rocket=False):
    # Same portrait projection on all three meshes. Keep the white of
    # each eye and the highlights legible at the normal walking distance.
    a=np.abs(X-32)
    page=mix(rgb(0xffe1b9),rgb(0xf0b784),.31*clamp((a-15)/12)+.17*clamp((Y-18)/9))
    cheek=np.exp(-((a-16)/4.6)**2-((Y-20.1)/1.66)**2)
    page=mix(page,rgb(0xff9865),cheek*.33)
    # Warm inner ear visible between the temple and the knot.
    ear=((a-27.35)/2.46)**2+((Y-18.1)/3.4)**2
    paint(page,ear<1.03,0xe69a69)
    paint(page,(ear<.86)&(a>27.15)&(Y>17.3),0xf8c18d)
    # Transfer the original soft nose shading and closed lips relative
    # to the cheek color. All eye frames use the same lower face.
    source=ELAINE/'hero.rgba16'
    pixels=np.fromfile(source,dtype='>u2').reshape(-1,32,64)[9].astype(np.int32)
    colors=np.stack([((pixels>>k)&31)*255//31 for k in (11,6,1)],axis=-1)
    delta=colors[20:27,25:39]-colors[20,32]
    region=page[20*N:27*N,25*N:39*N]
    region+=np.repeat(np.repeat(delta,N,0),N,1)*[1.,1.,.84]
    # The arched brow is independent from the upper eyelid.
    d=(a-11.65)/6.1
    brow=9.19-2.58*d+.59*d*d if rocket else 8.42+1.95*d*d-.43*d
    paint(page,(np.abs(d)<1.04)&(np.abs(Y-brow)<.79-.25*d*d),0x342b27)
    q=(a-11.68)/5.96
    if rocket and not shut:
        # Like the grunt, squint at the inner corners and flick the
        # outer lashes up. Keep Orange's iris colour and single glint.
        lid=12.63-2.64*q+.72*q*q
        lower=19.48-3.82*q*q-1.65*q
        visible=(np.abs(q)<.996)&(Y>lid)&(Y<lower)
        paint(page,visible,0xfffcf0)
        iris=(a-11.05-.08*(14.4-Y))/2.88
        eye=iris*iris+((Y-14.51)/4.61)**2
        paint(page,visible&(eye<1.04),0x191a1c)
        paint(page,visible&(eye<.79)&(Y>15.04),0x504e48)
        paint(page,visible&(eye<.68)&(Y>17.24),0x837e69)
        paint(page,visible&(iris*iris*2.31+((Y-14.41)/3.27)**2<1),0x19191b)
        spark=((X-32-np.sign(X-32)*11.35+.49)/1.13)**2+((Y-14.55)/1.21)**2
        paint(page,visible&(spark<1),0xfffffa)
        paint(page,(abs(q)<1.03)&(np.abs(Y-lid)<.98+.23*q),0x251c22)
        paint(page,(q>.61)&(q<1.27)&(np.abs(Y-11.1+3.39*(q-.84))<.65),0x251c22)
        paint(page,(q>.82)&(q<1.21)&(np.abs(Y-12.26+2.44*(q-.95))<.48),0x251c22)
    elif sleepy:
        # Let the lids droop over the irises. Keep the lower rim and
        # glint so a drowsy look reads differently from a closed blink.
        lid=15.12+.79*q*q+.18*q
        lower=19.19-3.41*q*q
        visible=(np.abs(q)<.982)&(Y>lid)&(Y<lower)
        paint(page,visible,0xfff7e7)
        iris=(a-11.13)/2.96
        paint(page,visible&(abs(iris)<1),0x231f22)
        paint(page,visible&(abs(iris)<.76)&(Y>17.89),0x6b5752)
        paint(page,visible&(((iris+.26)/.36)**2+((Y-16.69)/.79)**2<1),0xfff7e7)
        paint(page,(abs(q)<1.03)&(abs(Y-lid)<.81+.16*q),0x2b2020)
        paint(page,(q>.74)&(q<1.27)&(np.abs(Y-15.93+2.32*(q-.92))<.51),0x332324)
    elif shut:
        paint(page,(np.abs(q)<1.03)&(np.abs(Y-17.51+1.61*q*q+.24*q)<.79),0x2e2522)
        paint(page,(q>.79)&(q<1.29)&(np.abs(Y-15.68+1.65*(q-1))<.49),0x2e2522)
    else:
        white=q*q+((Y-14.72+.40*q)/5.40)**2
        paint(page,white<1.,0xfffcf0)
        lid=14.64-5.38*np.sqrt(np.maximum(0,1-q*q))-.43*q
        paint(page,(abs(q)<1.04)&(Y>lid-1.)&(Y<lid+.70+.27*q),0x24211e)
        paint(page,(q>.60)&(q<1.14)&(np.abs(Y-11.03+3.20*(q-.76))<.62),0x231f1e)
        paint(page,(q>.79)&(q<1.31)&(np.abs(Y-12.69+2.56*(q-.96))<.56),0x231f1e)
        # Dark long oval irises, a small slate reflection and a single glint.
        iris=(a-11.1-.08*(14.4-Y))/2.94
        eye=iris*iris+((Y-14.60)/5.14)**2
        paint(page,eye<1.03,0x191a1c)
        paint(page,(eye<.76)&(Y>15.04),0x504e48)
        paint(page,(eye<.67)&(Y>17.39),0x837e69)
        paint(page,iris*iris*2.31+((Y-14.05)/3.78)**2<1,0x19191b)
        spark=((X-32-np.sign(X-32)*11.04+.47)/1.14)**2+((Y-12.39)/1.56)**2
        paint(page,spark<1,0xfffffa)
    return pack(page,.112)

def bandana():
    # The folded lower edge dips at the back and a darker inset arches
    # over the middle lock of hair. Avoid the old cap's bill and badge.
    s=np.abs(U-.5)
    fold=V-.032*np.sin(9.6*U+.6)
    page=mix(rgb(0xffb762),rgb(0xf26422),.17+V*.81)
    page=mix(page,rgb(0xcf411a),clamp((fold-.63)*3.5)*(.27+1.18*s))
    page=mix(page,rgb(0xffd68c),.34*np.exp(-((U-.34)/.108)**2-((V-.33)/.27)**2))
    for i,phase in enumerate((0.,.14,.32)):
        crease=V-.40-phase-.128*np.sin(8*s+1.3*i+phase)
        amount=clamp((s-.206)*4.8)*clamp((.48-s)*20)
        page=mix(page,rgb(0xaf2b1c),.52*amount*clamp(1-abs(crease)/.042))
    line=.757-.115*np.sqrt(clamp(1-(s/.080)**2))
    form=(s<.082)&(V>line)
    paint(page,form,0x9a3017)
    paint(page,(s<.074)&(V>line+.046),0xf75a24)
    paint(page,V>.944,0xca4019)
    paint(page,V>.979,0x8e3019)
    return pack(page)

def hair():
    # Long tapered locks and a subdued painted highlight, shared by the
    # swept fringe and the ponytail.
    f=5.5*U+.031*np.sin(7*V)
    shine=np.exp(-((V-.35-.045*np.sin(15*U))/.083)**2)
    page=mix(rgb(0x302f2e),rgb(0x625e56),.26+.18*np.cos(f*2*pi)+.41*shine)
    page=mix(page,rgb(0x19191c),.34*clamp((V-.62)*2.47))
    return pack(page)

def shirt():
    # Unwrap one full turn, starting at the middle of the back. Paint
    # the strap into the shirt so the fabric and strap deform together.
    angle=(U-.5)*2*pi
    x=np.sin(angle)
    front=np.cos(angle)>0
    t=V
    folds=.062*np.cos(48*U+5*t)*clamp((V-.56)*3)
    page=wash(0xff7629,1.036+folds-.138*t-.062*x)
    # A shallow opening under the folded collar.
    mid=np.abs(x)
    neck=(V<.226)&(mid<(.226-V)*2.01)&front
    paint(page,(V<.321)&(mid<.268)&front,0xb63612)
    paint(page,(V<.283)&(mid<.199)&front,0xf57523)
    paint(page,neck,0xffd5a0)
    for side in [-1,1]:
        edge=abs(x)-.35
        sel=front&(np.sign(x)==side)
        y=V-.061+.148*edge
        paint(page,sel&(y>.18)&(y<.212)&(edge>-.13)&(edge<.21),0xba401c)
    # The left hip is +X. The back and front meet at the right shoulder.
    cx=-.77+1.79*V
    dist=np.abs(x-cx)
    size=.215+.043*(1-V)
    paint(page,dist<size+.077,0x702f17)
    paint(page,dist<size+.025,0x282522)
    paint(page,dist<size-.059,0x4e4a45)
    paint(page,(x<cx-.076)&(x>cx-size+.055),0x655f53)
    # The short buckle just above the pouch.
    paint(page,front&(V>.781)&(V<.893)&(dist<size+.036),0x24231f)
    paint(page,front&(V>.81)&(V<.863)&(dist<size-.036),0x9f9580)
    return pack(page,.04)

def shorts():
    a=np.abs(U-.5)
    page=mix(rgb(0xf6d08a),rgb(0xd2a052),.067+.3*V+.19*np.sin(19*U+2*V))
    page=mix(page,rgb(0x9a682f),.27*clamp(1-abs(a-.177-.155*V)/.037)*clamp(2-4.*V))
    line=abs(U-.53-.012*np.sin(V*9))
    page=mix(page,rgb(0xb78444),.83*clamp(1-line/.024)*clamp(3.-5.33*V))
    paint(page,V>.927,0xe8bd70)
    paint(page,V>.98,0xb27a3f)
    paint(page,V<.215,0x282320)
    paint(page,(V>.032)&(V<.178),0x48453e)
    paint(page,(V<.162)&(a<.030),0x36332e)
    return pack(page)

def bag():
    page=mix(rgb(0x514e47),rgb(0x393734),V)
    paint(page,(U<.09)|(U>.91)|(V>.89),0x292827)
    paint(page,(V<.42)&(U>.09)&(U<.91),0x5d5850)
    paint(page,(V>.381)&(V<.46),0x262321)
    paint(page,(V>.35)&(V<.676)&(abs(U-.5)<.11),0x272726)
    paint(page,(V>.37)&(V<.504)&(abs(U-.5)<.067),0xc2b69a)
    return pack(page)

def sneakers():
    a=np.abs(U-.5)
    page=mix(rgb(0xff892b),rgb(0xe8641f),.06+.56*V+.18*np.cos(23*U))
    paint(page,(V>.64)&(a<.105),0x423e3b)
    paint(page,V>.805,0x332720)
    paint(page,V>.84,0xfff2d6)
    paint(page,V>.966,0x8a785f)
    paint(page,(V<.68)&(V>.276)&(a>.194)&(a<.218),0xc7471d)
    for y in (.244,.461):
        stripe=V-y-.71*a*a
        paint(page,(abs(stripe)<.083)&(a<.142),0x211f1c)
        paint(page,(abs(stripe)<.033)&(a<.118),0x5d574e)
    paint(page,V<.111,0xff933b)
    paint(page,V<.045,0x993f19)
    return pack(page,.07)

def atlas():
    return b''.join((face(False),face(True),bandana(),hair(),shirt(),shorts(),bag(),sneakers(),face(False,sleepy=True)))
