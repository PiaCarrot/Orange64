"""Paint room-wide floor finishes and pack them for the N64.

One 16-colour palette per room. Each 64x64 CI4 page has the same
two-texel overlap on all four sides. The RDP can filter across page
boundaries without sampling a different material or reversing the grain.
Coordinates passed to the paint routines are movement-cell centres.
"""
import math
import random
import struct
import sys
from pathlib import Path

from world.room_finishes import palette

PAGE, BORDER, SIDE = 64, 2, 3
STEP = PAGE - 2 * BORDER
SIZE = SIDE * STEP


def clamp(x):
    return max(0., min(1., x))


def blend(t):
    return t * t * (3 - 2 * t)


def haze(rng, n):
    """Smooth noise sampled in room coordinates, independent of the pages."""
    table = [[rng.uniform(-1, 1) for _ in range(n + 1)] for _ in range(n + 1)]
    def field(x, y):
        u, v = x * n / SIZE, y * n / SIZE
        i, j = int(u), int(v)
        a, b = blend(u - i), blend(v - j)
        t = table[j][i] * (1 - a) + table[j][i + 1] * a
        f = table[j+1][i] * (1 - a) + table[j+1][i+1] * a
        return t + (f - t) * b
    return field


def dist(x, z, a, b, rx, rz):
    return ((x-a)/rx)**2 + ((z-b)/rz)**2


def dab(rows, x, y, ink):
    if 0 <= x < SIZE and 0 <= y < SIZE:
        rows[y][x] = ink


def barn():
    # The high values are sunlit chaff. The middle values carry the
    # earth, from damp soil near the troughs to loose ochre at the walls.
    rgb = ('75422f 864d34 955a3c a36846 af734b ba8051 c38956 cc955d '
           'd59f64 deb074 9b622c bf8133 dc9f41 eeb653 ffce69 ffe19c')
    rng = random.Random(91153)
    soft, clay, grit = [haze(rng, n) for n in (5, 12, 38)]
    rows = []
    for j in range(SIZE):
        row = []
        z = (j+.5)*8/SIZE - .5
        for i in range(SIZE):
            x = (i+.5)*10/SIZE - .5
            a, b, c = soft(i,j), clay(i,j), grit(i,j)
            # The gap in the rail feeds a path which turns towards
            # the east door. Smaller tracks fork into the stalls.
            u = x + .23*b + .14*c
            v = z + .27*a + .13*b
            lane = min(dist(u,v,4.55,4.5,1.24,3.6),
                       dist(u,v,7.18,6.6,3.44,.76),
                       dist(u,v,3.4,2.75,3.4,.99))
            trough = min(dist(u,v,t,1.55,1.24,.68) for t in (.5,4.5,8.5))
            shade = 2.4*clamp(1 - min(x+.48,9.48-x,z-.28)*1.4)
            tone = (6.25 + 1.42*a + .99*b + .82*c + rng.uniform(-.87,.87)
                    - 2.03*math.exp(-lane) - 2.85*math.exp(-trough) - shade)
            row.append(max(0, min(9, round(tone))))
        rows.append(row)

    # Break up a handful of clods with an offset fleck of light.
    for _ in range(126):
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        k = rows[y][x]
        rows[y][x] = max(0, k-2)
        if rng.random()<.45:
            dab(rows, x-1, y, min(k+1,9))
            dab(rows, x, y+1, max(0,k-1))

    def stalk(x,z,angle,length):
        u, v = (x+.5)*SIZE/10, (z+.5)*SIZE/8
        dx, dz = math.cos(angle), 1.25*math.sin(angle)
        bend = rng.uniform(-.8,.8)
        spots = []
        for j in range(2*length+1):
            t = j/(2*length)
            h = bend*4*t*(1-t)
            spot = round(u + length*t*dx - h*dz), round(v + length*t*dz + h*dx)
            if not spots or spot != spots[-1]:
                spots.append(spot)
        light = rng.choices([12,13,14,15], weights=[5,6,4,2])[0]
        for i, j in spots:
            dab(rows,i,j+1,10 if light<14 else 11)
        for n,(i,j) in enumerate(spots):
            dab(rows,i,j,light if n else light-1)

    # Fan the bedding out from the edges of each rack, the bales and
    # the posts. Leave long stretches between them almost bare.
    for x,z,rx,rz,count in (
            (.55,1.65,.72,.32,38),(4.5,1.62,.71,.34,31),(8.38,1.5,.74,.31,29),
            (.3,3.9,.46,.46,43),(1.4,4.74,.92,.29,36),(3.11,5.1,.36,.3,18),
            (7.92,3.49,.66,.32,26),(7.22,4.8,.98,.29,45),(5.8,5.24,.28,.3,13),
            (.94,6.03,.61,.46,55),(1.64,7.05,.48,.38,33),(2.2,2.32,.48,.25,13)):
        for _ in range(count):
            stalk(rng.gauss(x,rx),rng.gauss(z,rz),rng.uniform(-1.32,1.31),rng.randrange(2,7))
    for _ in range(49):
        stalk(rng.uniform(0,9),rng.uniform(1,7.4),rng.uniform(-1.42,1.42),rng.randrange(1,4))
    return palette(rgb), rows


def cottage():
    # Greyed floorboards slowly disappearing under windblown plaster.
    # The room light applies the violet night tint, including in battle.
    rgb = ('544950 64565a 756568 806f71 8b7a79 998584 a4908b af9d97 '
           'b6a9a1 c3b3ab cabfb4 d3c8bc dcd3c6 e3dcd4 eae4df f7efe9')
    rng = random.Random(55019)
    salt, dust, sand = [haze(rng, n) for n in (4, 14, 42)]
    rows = []
    for j in range(SIZE):
        row = []
        z = (j+.5)*8/SIZE-.5
        v = (j+2)%10
        joint = ((j+2)//10*37+48)%71
        for i in range(SIZE):
            x = (i+.5)*8/SIZE-.5
            a,b,c = salt(i,j),dust(i,j),sand(i,j)
            leak = min(dist(x,z,t,.47,1.41,2.1) for t in (.36,6.62))
            pile = clamp(.56+.54*a+.28*b+.14*c)
            wall = clamp(1-min(x+.47,7.47-x,z+.46))
            u = (i-joint)%71
            timber = ((-3.9 if not v or not u else 1.6 if v==1 else 0)
                      + (1 if (j+2)//10%3==0 else 0) + math.cos(.25*i+1.8*j)*.48)
            tone = (5.2 + timber*(1-.86*pile) + 2.4*pile - 2.7*wall + .82*b
                    + .45*c + 2.3*math.exp(-leak) + rng.uniform(-.64,.64))
            row.append(max(0,min(13,round(tone))))
        rows.append(row)
    # Loose flakes and splinters blown in through the two broken panes,
    # leaving the central path almost bare.
    for a,b,n in ((.38,.7,45),(6.62,.75,39),(6.76,5.87,19),(1.12,4.8,26),(4.1,3,14)):
        for _ in range(n):
            i,j = (round((rng.gauss(t,.68)+.5)*SIZE/8) for t in (a,b))
            k = rng.randrange(7,13)
            dab(rows,i,j+1,rng.randrange(2,5))
            dab(rows,i,j,k)
            if rng.random()<.27:
                dab(rows,i+1,j,k-1)
    return palette(rgb),rows


def curio():
    # A faded carpet with a pressed lane in front of the long counter.
    # The one strip under the bed retains the original rose and cream.
    rgb = ('64474d 745352 795d54 896956 907362 997e6b a18a78 ad9881 '
           'b8a48c c4af95 cebda0 dac8ab e1cfb5 eeddbd f5e5ce fff0d9')
    rng = random.Random(5454)
    wear, stipple = [haze(rng,n) for n in (5,25)]
    rows = []
    for j in range(SIZE):
        row = []
        z = (j+.5)/18-.5
        for i in range(SIZE):
            x = (i+.5)/18-.5
            a,b = wear(i,j),stipple(i,j)
            path = min(dist(x,z,2,5.6,3.9,.86),dist(x,z,4.5,7.6,.93,2.1))
            tufts = (.59 if (i+j)%2 else -.59) + rng.uniform(-.52,.52)
            tone = 6.9 + .88*a + .47*b + tufts - 2.4*math.exp(-path)
            tone -= 1.8*clamp(1-min(x+.48,9.48-x,z-.38))
            if rng.random()<.013:
                tone -= rng.uniform(1,2.5)
            row.append(max(0,min(10,round(tone))))
        rows.append(row)
    return palette(rgb),rows


def soft_edge(x,z,w,d):
    return clamp(1-min(x+.47,w-.53-x,z-.42,d-.54-z))


def civic(room, w):
    """Polished floors with inlays fitted around the local furniture."""
    clinic = room == 'clinic'
    counter = room == 'link'
    if clinic:
        rgb = ('b97170 c7817b d99083 eaa194 f6b3a1 f7c1ae f8cebb fcdac5 '
               'fbe1cf fde7d5 fff0df fff6e8 ffeab5 df9b6d f6c884 fffff7')
    else:
        rgb = ('52688c 5f7e9e 6994b3 81abc3 93bdd1 aacae0 bcd8e5 c9dfeb '
               'd7e7ed e4f0f2 eaf8fb f7ffff 4d9ea9 72cacf bce8dd f9d287')
    rng = random.Random(552)
    cloud = haze(rng,7)
    rows = []
    for j in range(SIZE):
        row=[]
        z=(j+.5)*8/SIZE-.5
        for i in range(SIZE):
            x=(i+.5)*w/SIZE-.5
            # Long soft highlights below the strip lights. Give the
            # outer walls a contact shadow independent of page edges.
            glint = (x+.64*z)%6.82
            gloss = .84*clamp(1-abs(glint-2.5)) + .43*clamp(1-7*abs(glint-3.79))
            tone = 7.6+gloss+.59*cloud(i,j)+rng.uniform(-.42,.42)
            edge = soft_edge(x,z,w,8)
            if clinic:
                # Double coral band centred on the nurse's desk. The
                # entrance runner and two lounges sit above the inlay.
                r=math.hypot(x-2.5,z-2.05)
                tone+=1.07 if r<2.93 else 0
                if 2.93<=r<3.12:tone-=3.2
                if 3.20<=r<3.28:tone-=2.6
                if r<2.16:tone-=1.62
                if z<2.60:tone-=1.11
                tone-=2.03*clamp(1-dist(x,z,6.01,1.18,1.18,1.21))
            elif counter:
                # A cool upstairs gallery. The tables read as one
                # service area, with a continuous stripe below them.
                near=min(math.hypot(x-u,z-2) for u in (5,9,13))
                tone+=.9 if near<2.18 else -.52
                if 2.18<=near<2.31 and z>2:tone-=3
                if z>=5.36:tone-=1.4
                if 5.36<z<5.48:tone-=2.25
            else:
                # Recessed slate under the endcaps separates the
                # merchandise from the walkable aisle. The line turns
                # around the ends of each low cabinet in plan view.
                near=min(math.hypot(max(0,abs(x-u)-.77),max(0,abs(z-4.5)-.73))
                         for u in ((4.5,7.5,10.5) if w==12 else (4.5,7.5)))
                till=math.hypot(max(0,abs(x-1)-1.16),max(0,abs(z-3)-.74))
                a=min(near,till)
                tone-=3.86*clamp(1.4-a*2.1)
                if .43<a<.53:tone-=2.4
                if z<1.83:tone-=1.46
                if z<1.24:tone-=1.53
                r=math.hypot(x-3.5,z-8.14)
                if r<2.08:tone-=1.5
                if 2.08<=r<2.22:tone-=3.6
            tone-=edge*2.4
            tone-=1 if z>7.12 or x<-.21 or x>w-.79 else 0
            if rng.random()<.024:
                tone+=rng.choice((-1.59,-1.25,1.74))
            row.append(max(0,min(11,round(tone))))
        rows.append(row)
    return palette(rgb),rows


def page(rows, x, y):
    def at(u,v):
        return rows[min(SIZE-1,max(0,v))][min(SIZE-1,max(0,u))]
    u0,v0 = STEP*x-BORDER, STEP*y-BORDER
    return bytes(at(u,v)*16 + at(u+1,v)
                 for v in range(v0,v0+PAGE) for u in range(u0,u0+PAGE,2))


PAINTERS = (barn, cottage, curio, lambda: civic('clinic',10), lambda: civic('link',16),
            lambda: civic('mart',10), lambda: civic('mart',12))
STRIDE = 32 + PAGE*PAGE//2
COUNT = SIDE*SIDE*len(PAINTERS)+1


def pack():
    from menu_pages import encode
    result = bytearray()
    for paint in PAINTERS:
        colors,rows = paint()
        ink = struct.pack('>16H', *colors)
        for y in range(SIDE):
            for x in range(SIDE):
                result.extend(ink + page(rows,x,y))
        if paint == curio:
            # Only the south-east page changes on delivery. Original
            # event $54 exposes just the column beneath the bed.
            for j in range(8*18,SIZE):
                for i in range(9*18,SIZE):
                    rows[j][i] = 13+((i+j)&1) - int((i+3*j)%17<2)
            clean = ink + page(rows,2,2)
    result.extend(clean)
    return encode(result,STRIDE)


if __name__ == '__main__':
    Path(sys.argv[1]).write_bytes(pack())
