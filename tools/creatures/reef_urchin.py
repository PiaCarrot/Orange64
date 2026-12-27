"""Pincurchin. Raised lips, six feet and a fan of independently flexed
dorsal, flank and tail spines use the supplied Gen 8 and game palettes.
"""
from math import sin, cos, radians
import numpy as np

from .reef_rig import Rig, Motion, base, unit, ease


def mask(x, y, c, blink):
    color = base(x, c['body'])
    # The lower face tucks under the broad forehead.
    color *= (.73+.32*np.clip(.82+y, 0, 1))[:, :, None]
    u = (abs(x)-.536)/.171
    v = (y-.012)/.157
    if blink:
        color[(np.abs(v+.10+.26*u) < .20) & (abs(u) < .93)] = c['coal']
    else:
        triangle = (v < .76-.23*u) & (v > -1.06+1.62*abs(u))
        color[(v < 1-.21*u) & (v > -1.45+1.62*abs(u))] = c['coal']
        color[triangle] = c['gold']
        color[(v < .65-.19*u) & (v > -.61+1.96*abs(u))] = c['coal']
    return color


def spines(x, y, c, blink):
    # The joint ring at V=.5 sits 71 percent along each spine. Paint in
    # physical distance so the gold points from the IslandWalker artwork
    # survive texture filtering even on the short spikes. A warmer ridge
    # catches the light above a cool, shadowed root.
    t = 1-np.where(y > 0, .29+.71*y, .29*(1+y))
    angle = np.pi*(x+.12)
    ridge = np.maximum(0, np.cos(angle))**6
    edge = np.clip((t-.21)*3.6, 0, 1)
    value = .74+.41*edge+.115*np.cos(angle+.72)
    color = value[:, :, None]*c['body']
    # A narrow ash streak follows one facet. Its taper leaves a dark
    # crease beside the neighbouring spike instead of a continuous band.
    gleam = ridge*edge*np.clip((.86-t)*6, 0, 1)
    color += gleam[:, :, None]*(c['tip']*.83)
    cap = t-.774+.047*np.cos(angle)+.026*np.cos(2*angle+.4)
    color[(cap > -.078) & (cap <= 0)] = c['tip']
    bright = c['gold']*(.89+.12*np.cos(angle))[:, :, None]
    bright += np.clip((cap-.12)*7, 0, 1)[:, :, None]*(255-c['gold'])*.64
    color[cap > 0] = bright[cap > 0]
    return color


def prick(m, role):
    a = Motion(m, role, 57)
    c, p, h, d, glow = a.coil, a.strike, a.hurt, a.drop, a.cast
    pulse = a.wave(2)*(1-d)
    s = a.wave()*(1-d)
    ready = .013*pulse + .091*glow - .145*c - .113*h - .061*d
    roll = 360*ease(a.t,.143,.824) if role == 2 else 0
    a.set('body', x=roll+17*p-12*c-13*h+3*s, y=6*glow+8*c,
          z=5*a.run+2*s+13*h-67*d, dz=.18*p-.09*c-.042*h,
          scale=(1-.47*ready, 1+ready, 1-.47*ready))
    a.set('lips', x=7*c-13*p+8*pulse, dy=.009*pulse, dz=.029*p-.011*c)
    a.set('crest', x=-5*s+13*p+22*d, z=3*pulse-8*h,
          scale=(1, 1+.12*glow-.19*c+.04*s, 1))
    a.set('tail', x=-8*pulse-17*glow+16*h)
    for side, sign in (('l', 1), ('r', -1)):
        a.set(side+'high', x=6*s+19*p, z=sign*(5*s-13*c+12*glow-22*d))
        a.set(side+'low', x=3*pulse+11*p, z=sign*(4*pulse+10*glow-14*h-12*d))
        a.set(side+'feet', x=sign*(14*a.run+9*s), dy=.028*a.run*sign,
              dz=.057*a.run*sign)
    hop = .044*p+(.137*p if role == 2 else 0)+.042*h+.024*a.run**2
    return a.finish(hop)


def create():
    m = Rig(383, 'Pincurchin', (0,.30,0), prick)
    m.ink('body', m.sheet['524b62']*1.10, m.iw[1,3]*1.24)
    m.ink('coal', '261f30', '19181f')
    m.ink('feet', m.sheet['393249'], '302f37')
    m.ink('tip', m.sheet['8c7b7c'], '737373')
    m.ink('gold', m.iw[0,2], m.iw[1,2])
    m.ink('amber', m.sheet['ffbd47'], 'fb7a2c')
    m.page('mask', 48, 36, mask, blink=True)
    m.page('spines', 12, 32, spines)
    center = np.array([0,.312,-.03])
    span = np.array([.361,.283,.409])
    m.oval('body', center, span, 'mask', 12, 7)
    m.joint('lips', (0,.199,.307))
    m.joint('crest', (0,.52,-.066))
    m.joint('tail', (0,.327,-.285))
    for side, s in (('l', 1), ('r', -1)):
        m.joint(side+'feet', (s*.178,.109,-.045))
        m.joint(side+'high', (s*.161,.48,-.036))
        m.joint(side+'low', (s*.256,.295,-.036))
        m.oval('lips', (s*.085,.166,.343), (.102,.099,.088), 'gold', 7, 4, (4,0,-16*s))
        for row, pos in enumerate((.148, -.048, -.238)):
            x = s*(.188 if row != 1 else .248)
            m.tube(side+'feet', [(x,.133,pos),(x,.069,pos+.005),
                   (x+s*.014,.021,pos+.019),(x+s*.017,.014,pos+.023)],
                   [.046,.064,.075,0], ['feet','feet','coal'], 5)

    def spike(joint, azimuth, incline, length, radius):
        a, t = radians(azimuth), radians(incline)
        direction = np.array([sin(a)*sin(t), cos(t), cos(a)*sin(t)])
        origin = center + .79*span*direction
        tip = origin+length*direction
        bend = unit(direction+[0,.135,-.095])
        centers = [origin, tip-.29*length*bend, tip]
        m.tube(joint, centers, [radius, radius*.36, 0],
               'spines', 5, phase=a)

    spike('crest', 180, 5, .413, .126)
    spike('tail', 180, 68, .333, .124)
    for side, s in (('l', 1), ('r', -1)):
        for angle, tilt, length, width in ((38,34,.345,.133), (99,40,.379,.129),
                                           (151,38,.338,.121)):
            spike(side+'high', s*angle, tilt, length, width)
        for angle, tilt, length, width in ((50,66,.288,.103), (81,67,.352,.109),
                                           (128,69,.311,.114), (161,82,.268,.089),
                                           (78,98,.223,.087), (119,99,.212,.081)):
            spike(side+'low', s*angle, tilt, length, width)
    return m.finish()
