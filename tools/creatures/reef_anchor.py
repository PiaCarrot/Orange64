"""Dhelmise, based on the supplied USUM helm and IslandWalker palettes.

The wheel is open between the spokes. The compass, weed-bound spindle,
flukes and wheel are separate pieces with their own material or motion.
"""
from math import cos, sin, pi
import numpy as np

from .reef_rig import Rig, Motion, base, ease, unit

HUB = np.array([-.027, .766, -.056])


def compass(x, y, c, blink):
    frame = base(x, c['hole'])
    r = np.hypot(x, y)
    frame[(r > .68) & (np.cos(12*np.arctan2(y, x)) > .70)] = c['brass']
    if not blink:
        # A red needle inside the brass east ring, never on the spindle.
        w = abs(x-.24*y)
        frame[w < .35*(1-abs(y))] = c['eye']
        frame[(w < .18*(1-abs(y))) & (x > .24*y)] = c['lit']
    else:
        frame[abs(y) < .068] = c['eye']
    return frame


def oxide(x, y, c, blink):
    plate = base(x, c['rust'])
    grime = np.sin(8*x+4*y)+np.cos(24*x-11*y)+np.sin(15*y+31*x)
    plate[grime > 1.73] = c['pit']
    plate[grime < -2.05] = c['wear']
    return plate*(.84+.16*(y+1)/2)[:, :, None]


def beard(x, y, c, blink):
    color = oxide(x, y, c, blink)
    saw = 2*abs(((4*x+.51) % 1)-.5)
    wrapped = (abs(x) < .835+.048*np.sin(9*y)) & (y < -.25+1.14*saw)
    color[wrapped] = c['kelp']
    color[wrapped & (y > -.40+.91*saw)] = c['new']
    color[wrapped & ((y < -.72+.08*np.cos(6*x)) | (np.sin(25*x+2*y) < -.80))] = c['deep']
    return color


def rim(x, y, c, blink):
    color = base(x, c['wood'])
    color[y < -.36] = c['gold']
    scuff = np.sin(26*x+5*y)+np.cos(15*x-6*y)
    color[(scuff > 1.5) & (y > -.36)] = c['old']
    return color


def ring(m, center, outer, inner, depth, segments, color, trim):
    # Square-section rim. The wheel's outer band is worn lavender and the
    # inside bevel is yellow, as are both round sockets within the wheel.
    prev = None
    for i in range(segments+1):
        a = 2*pi*i/segments
        d = np.array([cos(a), sin(a), 0])
        row = (center+d*outer+[0,0,depth], center+d*outer-[0,0,depth],
               center+d*inner-[0,0,depth*.63], center+d*inner+[0,0,depth*.63])
        if prev is not None:
            for k, shade in enumerate((color, color, trim, trim)):
                q = prev[k-1], prev[k], row[k], row[k-1]
                if k in (0, 2):
                    normals = [(0, 0, 1 if k == 0 else -1)]*4
                    if color == 'wood':
                        uv = [((i-1)/segments,1), ((i-1)/segments,0),
                              (i/segments,0), (i/segments,1)]
                        m.face('wheel', q, 'rim', normals, uv if k == 0 else [(u,1-v) for u,v in uv])
                    else:
                        m.face('wheel', q, shade, normals)
                else:
                    normals = [unit((p-center)*[1,1,0])*(1 if k == 1 else -1) for p in q]
                    m.face('wheel', q, shade, normals)
        prev = row


def helm(m):
    m.joint('wheel', HUB)
    ring(m, HUB, .272, .207, .033, 18, 'wood', 'brass')
    for j in range(6):
        a = j*pi/3
        d = np.array([cos(a), sin(a), 0])
        def at(r):
            return HUB+d*r
        if j % 3:
            m.tube('wheel', [at(.032), at(.182), at(.265), at(.33), at(.36)],
                   [.026,.019,.024,.027,0], ['brass','brass','gold','brass'], 5,
                   axis=(0,0,1))
        else:
            m.tube('wheel', [at(.036),at(.095)], [.019,.019], 'brass', 4)
            m.tube('wheel', [at(.25),at(.29),at(.30)], [.026,.022,0], 'wood', 5)
            ring(m, at(.153), .073, .052, .029, 10, 'gold', 'brass')
            if j == 0:
                center = at(.153)
                m.joint('dial', center, 'wheel')
                # Map the needle across a shallow convex cap, with the same
                # dial visible down the reverse sightline in a player battle.
                for n in range(10):
                    angles = np.array([n, n+1])*pi/5
                    rc = np.stack((np.cos(angles), np.sin(angles), np.zeros(2)), axis=1)
                    for side in (1,-1):
                        pts = [center+[0,0,.030*side], *(center+rc*.058+[0,0,.017*side])]
                        uv = [(.5,.5), *(rc[:,:2]*[.5,-.5]+.5)]
                        m.face('dial', pts, 'dial', [(0,0,side)]*3, uv)
    m.tube('wheel', [HUB+[0,0,-.075], HUB+[0,0,-.06], HUB+[0,0,.07]],
           [0,.058,.059], 'brass', 7)


def hull(m):
    # The front and rear share the same toothed edge and pit locations.
    row = ((-.408,.465),(-.372,.345),(-.299,.242),(-.166,.158),(0,.084),
           (.166,.158),(.299,.242),(.372,.345),(.408,.465))
    top = ((-.318,.478),(-.265,.409),(-.193,.366),(-.092,.341),(0,.343),
           (.092,.341),(.193,.366),(.265,.409),(.318,.478))
    prior = None
    for lo, hi in zip(row, top):
        points = np.array([(*lo,.069),(*hi,.060),(*hi,-.058),(*lo,-.062)])
        if prior is not None:
            for k in range(4):
                q = np.array([prior[k-1], points[k-1], points[k], prior[k]])
                if k % 2:
                    uv = np.column_stack((.5+q[:,0]*1.18, (1,1,0,0) if k == 1 else (0,0,1,1)))
                    m.face('body', q, 'wrap', [(0,0,1 if k == 1 else -1)]*4, uv)
                else:
                    shade = 'kelp' if k == 0 and abs(lo[0]) < .36 else 'rust'
                    m.face('body', q, shade)
        prior = points
    for sign in (-1,1):
        # Hooked flukes, thinner at the sharpened edge.
        outer = np.array([[.288,.352,0],[.265,.438,0],[.321,.616,0],
                          [.458,.466,0],[.405,.476,0],[.386,.365,0]])*[sign,1,1]
        for side in (-1,1):
            tip = (sign*.360,.447,.080*side)
            for k in range(len(outer)):
                tri = np.array([tip,outer[k-1],outer[k]])
                uv = (tri[:,:2]*[sign,-1]-[.244,-.63])*[4.4,3.2]
                m.face('body', tri, 'oxide', [(sign*.13,.31,side)]*3, uv)
    m.tube('body', [(0,.268,0),(-.008,.429,.021),(-.027,.59,.028),(-.027,.769,.03)],
           [.061,.048,.038,.043], ['deep','kelp','deep'], 6)
    for s in (-1,1):
        m.tube('body', [(s*.148,.201,.035),(s*.156,.131,.072),(s*.193,.057,.084)],
               [(.069,.026),(.036,.014),0], 'kelp', 4, axis=(1,0,0))


def weeds(m):
    center = HUB+[0,0,.117]
    m.oval('body', center, (.077,.067,.047), 'kelp', 7, 3)
    # Five lengths of kelp wrap the spindle. Their loose ends trail the
    # anchor and move independently of the turning wheel behind them.
    tips = ((-.305,.886),(-.237,1.064),(-.027,1.012),(.042,.897),(-.25,.567))
    for j, (x,y) in enumerate(tips):
        joint = 'frond'+str(j)
        edge = np.array([x,y,.053])
        axis = unit(edge-center)
        across = unit(np.cross(axis,[0,0,1]))
        bend = .042 if j % 2 else -.035
        start = center+.017*axis
        mid = center+.60*(edge-center)+bend*across+[0,0,.026]
        m.joint(joint, start)
        curl = center+.80*(edge-center)-.30*bend*across+[0,0,.012]
        m.tube(joint, [start, mid, curl, edge], [(.028,.016),(.042,.018),(.024,.013),0],
               'kelp' if j in (0,2,4) else 'new', 4, axis=across)


def drift(m, role):
    a = Motion(m, role, 72)
    c, p, h, d, cast = a.coil, a.strike, a.hurt, a.drop, a.cast
    wave = a.wave()*(1-d)
    swing = a.wave(2)*(1-d)
    twist = p-.7*c
    arc = ease(a.t, .118, .825)
    a.set('body', x=4*wave-33*twist-16*h+8*cast+41*d,
          y=-3+6*wave+(49 if role == 2 else -37)*twist+9*h,
          z=-4+6*wave+9*h+17*c-19*p+11*cast-59*d,
          dx=.032*wave+.041*p, dz=.19*p-.075*c-.06*h)
    spin = 360*arc*(role in (2, 5))
    a.set('wheel', z=7+17*wave+7*swing+spin+34*twist+54*h-17*d)
    a.set('dial', z=8*swing-17*wave-32*twist+37*h-26*cast)
    for j in range(5):
        sway = a.wave(2, j*.72)*(1-d)
        a.set('frond'+str(j), x=7*sway+18*p, z=(6+j)*sway+15*c-17*p+21*cast)
    return a.finish(.045+.034*wave+.045*c+.085*cast+.067*p, airborne=True)


def create():
    m = Rig(382, 'Dhelmise', HUB, drift)
    m.ink('kelp', m.sheet['427b73'], m.iw[1,3]*.81)
    m.ink('new', m.sheet['4aa59c'], 'fa6741')
    m.ink('deep', '285b58', '972522')
    m.ink('gold', m.sheet['dece4a'], 'e8c059')
    m.ink('brass', m.sheet['b59c4a'], 'c68c4d')
    m.ink('wood', m.sheet['bd949c'], 'ac878e')
    m.ink('old', m.sheet['946b73'])
    m.ink('rust', m.sheet['9c7342'])
    m.ink('pit', '543e30')
    m.ink('wear', 'b48d62')
    m.ink('hole', '281d27')
    m.ink('eye', m.sheet['e74239'])
    m.ink('lit', 'ff9741')
    m.page('dial', 24, 24, compass, blink=True)
    m.page('rim', 32, 12, rim)
    m.page('wrap', 64, 22, beard)
    m.page('oxide', 16, 16, oxide)
    helm(m)
    hull(m)
    weeds(m)
    return m.finish()
