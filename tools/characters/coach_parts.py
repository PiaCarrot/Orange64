"""Shared donor surfaces for the NPC model converters."""
from functools import lru_cache
from math import sin, cos, tau
from struct import pack, unpack
import re
from .cast import clamp, channels, color, light
from .coach_wardrobe import STORY_TRAINERS
from formats.mesh_io import mesh_batches
from rig import BASE

OUT=BASE/'art'/'trainers'


from people_codec import decode
PEOPLE = decode((BASE/'filesystem/people.bin').read_bytes())
DATA = [(0, 0, 0, 0, 0)] + [tuple(map(int, r)) for r in re.findall(
    r'{(\d+),(\d+),(\d+),(\d+),(\d+)}', (BASE/'src/people_data.h').read_text())]
assert len(DATA) == 11


@lru_cache(maxsize=None)
def parts(role):
    # These older heads remain templates for other classes. They have
    # their original face UVs but no standalone geometry on the cart.
    if role in STORY_TRAINERS:
        name={8:'Cross',9:'Prima'}[role]
        return mesh_batches((BASE/'art'/'people'/(name+'_far.mesh')).read_bytes())
    return mesh_batches(PEOPLE, DATA[role][1])


def donor(name,far=False):
    if isinstance(name,int):
        offset=DATA[name][2]
        if name in STORY_TRAINERS:far=True
        return (parts(name) if far else mesh_batches(PEOPLE,DATA[name][0]),
                PEOPLE[offset:offset+12288])
    asset=(OUT/(name+'.model')).read_bytes()
    return mesh_batches(asset),asset[-16384:-4096]


def put_face(m,source,scale=1.,lift=0.,tone=0xffffff,far=False):
    g,pages=donor(source,far)
    for tri in g[1]:
        out=[]
        for x,y,z,j,c,u,v in tri:
            col=color(*(a*b/255 for a,b in zip(channels(c),channels(tone))))
            out.append((round(x*scale),round((y-2770)*scale+2770+lift*2048),
                        round(z*scale),5,col,u,v))
        m.faces[1].append(tuple(out))
    return pages


def page(fn):
    out=bytearray()
    for y in range(32):
        for x in range(64):
            r,g,b=channels(fn(x,y))
            out+=pack('>H',((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|1)
    return bytes(out)


def swim_eyes(pages,leader=False):
    # The Beauty UVs separate the eyelids from the ears and lips.
    # Give the swimmers a round, open eye and Cissy a sharper brow.
    def pixel(x,y,i):
        old=unpack('>H',pages[i*4096+128*y+2*x:][:2])[0]
        return color(*(((old>>p)&31)*255/31 for p in (11,6,1)))
    def draw(x,y,i):
        if not (5<=y<=18 and 8<=x<=55):
            return pixel(x,y,i)
        u=abs(x-31.5)
        skin=pixel(31,7,i)
        d=(u-12.1)/6.14
        def sub(a,b):
            arch=8.4-1.13*a+.6*a*a if leader else 7.54+.28*a+1.06*a*a
            if abs(a)<1.10 and abs(b-arch)<.51:return 0x74302a if leader else 0x8c4726
            if i==1:
                return 0x55242b if abs(a)<1.03 and abs(b-16+.67*a*a)<.68 else skin
            lid=11.83-.9*a+1.8*a*a if leader else 10.54-.36*a+2.25*a*a
            if -.99<a<1.28 and abs(b-lid)<.74:return 0x361b25
            if .88<a<1.23 and abs(b-lid+5*(a-.88))<.43:return 0x572329
            if abs(a)>.96 or b>18-.33*a-1.48*a*a or b<lid:return skin
            r=((a+.05)**2/.289+(b-14.4)**2/14.1 if leader else
               (a+.052)**2/.321+(b-14.07)**2/16.5)
            if r>1.25:return 0xfff9ee
            if (a-.131)**2*42+(b-13.96)**2<.94:return 0xfffcf3
            if not leader:
                if (a+.17)**2*44+(b-12.46)**2<1.51:return 0xfaffff
                if .42<r<1.06 and b>14.81:return 0x418fbd
                return 0x172537 if r<.62 else 0x234867
            if r<.53:return 0x1d1d30
            return 0x458596 if b>15.6 and r<1.02 else 0x273549
        samples=[channels(sub(d+xoff/6.14,y+.5+yoff))
                 for xoff in (-.33,0,.33) for yoff in (-.33,0,.33)]
        return color(*(sum(a)/9 for a in zip(*samples)))
    return b''.join(page(lambda x,y:draw(x,y,i)) for i in range(3))


def lock(m,a,b,c,tip,ink):
    # Facet the spine separately from the two edges for a streak of light.
    ridge=tuple(.37*x+.28*y+.35*z for x,y,z in zip(a,b,tip))
    p,q,r,t,h=[m.point(v,light(ink,d)) for v,d in
               zip((a,b,c,tip,ridge),(.94,.82,.62,.73,1.28))]
    m.triangle(p,q,h)
    m.triangle(q,t,h)
    m.triangle(t,p,h)
    m.triangle(r,p,t)
    m.triangle(q,r,t)


def locks(m,source,ink,lightness,place,far=False):
    # Preserve the donated hair's clumps and baked light, including the
    # highlight on the fringe. Fit it to the new cap or band in bind space.
    groups,_=donor(source,far)
    for tri in groups[0]:
        if any(v[3]!=5 for v in tri):continue
        out=[]
        for x,y,z,j,c,u,v in tri:
            shade=clamp(max(channels(c))/lightness,.51,1.50)
            m.joint=j
            out.append(m.point(place(x/2048,y/2048,z/2048),light(ink,shade)))
        m.triangle(*out)


def fringe(m,ink,scale):
    # Leave the crown clear. A concave line from the temples to the
    # nape keeps the two older men's profiles round from behind.
    m.joint=5
    prev=None
    for rx,rz,y,l in ((.202,.152,1.429,.71),(.250,.221,1.522,.91),
                      (.258,.237,1.658,1.),(.230,.206,1.689,1.19)):
        row=[]
        for i in range(13):
            a=tau*(i-6)/21
            x=rx*sin(a)
            z=-.025-rz*cos(a)
            h=y+.085*(1.-cos(a))-(.052 if i%2 and y>1.590 else 0.)
            if i==0 or i==12:x*=.88
            row.append(m.point((x*scale,(h-1.353)*scale+1.353,z*scale),
                               light(ink,l-.14*sin(a))))
        if prev:m.join(prev,row,False)
        prev=row
