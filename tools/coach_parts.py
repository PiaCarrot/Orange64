"""Shared donor surfaces for the NPC model converters."""
from functools import lru_cache
from math import sin, cos, tau
from struct import pack
import re
from cast import clamp, channels, color, light
from coach_wardrobe import STORY_TRAINERS
from mesh_io import mesh_batches
from rig import BASE

OUT=BASE/'art'/'trainers'


PEOPLE = (BASE/'filesystem/people.bin').read_bytes()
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
