"""Cutiefly and Ribombee. The wings have a cambered cross section and
hinged tips, with the wing patterns laid over the actual opening span.
"""
import numpy as np

from .reef_rig import Rig, Motion, base, unit


def portrait(x, y, c, blink):
    adult = 'scarf' in c
    # Lower white mask and the two round lobes above the eyes.
    u = abs(x)
    cream = ((u-.29)/.44)**2 + ((y+.08)/.57)**2 < 1
    cream |= (u/.65)**2 + ((y+.32)/.53)**2 < 1
    fringe = .025*np.sin(x*36) + .034*np.sin(x*23)
    cream |= ((u/.65)**2 + ((y+.30+fringe)/.59)**2 < 1) & (y < -.31)
    color = base(x, c['gold'])
    color[cream] = c['cream']
    center = .41 if adult else .38
    height = .011 if adult else .027
    dx = (u-center)/(.178 if adult else .159)
    dy = (y-height)/(.248 if adult else .215)
    eye = dx*dx + dy*dy
    if blink:
        color[(abs(dy + .29-.24*dx**2) < .21) & (abs(dx) < 1.06)] = c['dark']
    else:
        color[eye < 1.12] = c['dark']
        color[(eye < .77) & (dy < -.36)] = c['iris']
        glint = (dx+.24)**2 + (dy-.32)**2 < .32**2
        glint |= ((dx-.33)**2 + (dy+.36)**2 < .16**2)
        color[glint] = c['white']
        if adult:
            # Small tufts over the compound eyes, plus the raised outer lash.
            color[(dx > .49) & (dx < 1.47) & (abs(dy-.38-.51*(dx-.5)) < .20)] = c['dark']
            color[(dx > .76) & (dx < 1.41) & (abs(dy-.03-.19*dx) < .13)] = c['dark']
    if adult:
        lip = (x/.108)**2 + ((y+.308)/.088)**2
        color[lip < 1] = c['dark']
        color[(lip < .52) & (y < -.31)] = c['mouth']
        for n in (-1, 1):
            color[(u-.435+.040*n)**2 + (y+.302)**2 < .022**2] = c['iris']
    color *= (.88+.12*np.clip(.68*y+.84, 0, 1))[:, :, None]
    return color


def pattern(x, y, c, blink):
    # The large oval on the little fly develops into a double loop.
    color = base(x, c['wing'])
    if 'scarf' in c:
        arc = np.hypot((x+.45+.14*y)/.55, (y-.32)/.43)
        inner = np.hypot((x+.23-.12*y)/.66, (y+.29)/.41)
        color[(abs(arc-1) < .20) | (abs(inner-1) < .21)] = c['trim']
    else:
        arc = np.hypot((x+.33-.12*y)/.54, (y+.09)/.54)
        color[abs(arc-1) < .22] = c['trim']
    color *= (.84+.16*np.clip(1.02-.7*abs(y)+.38*x, 0, 1))[:, :, None]
    return color


def wing(m, side, s, adult):
    start = np.array((s*.074, .545 if adult else .576, -.093))
    span = np.array((s*(.47 if adult else .49), .33 if adult else .29, -.222))
    axis = unit(span)
    up = unit(np.cross((0., 0., float(s)), axis))
    normal = np.cross(axis, up)*s
    joint = side+'wing'
    m.joint(joint, start)
    m.joint(side+'tip', start+.53*span, joint)
    last = None
    for pos, width in ((0, 0), (.115, .52), (.345, .82), (.615, 1),
                       (.82, .91), (.948, .55), (1, 0)):
        center = start + pos*span + up*(.029*np.sin(np.pi*pos))
        ring = []
        for a, z in ((-1, 0), (0, .019), (1, 0), (0, -.014)):
            bend = width*(.012*a*a+.019*np.sin(np.pi*pos))
            p = center + up*(a*width*(.209 if adult else .154)) + normal*(z*width-bend)
            n = unit(normal*(1 if z >= 0 else -1) + up*.33*a + axis*(pos-.52)*.38)
            bone = joint if pos < .55 else side+'tip'
            ring.append((bone, p, n, (pos, .5-.5*width*a)))
        if last is not None:
            for k in range(4):
                bones, points, normals, uv = zip(last[k-1], last[k], ring[k], ring[k-1])
                m.face(bones, points, 'span', normals, uv)
        last = ring


def flight(m, role):
    adult = m.species == 370
    a = Motion(m, role, 60 if adult else 54)
    c, p, h, f, spell = a.coil, a.strike, a.hurt, a.drop, a.cast
    surge = p - .58*c
    strong = role == 2
    flutter = a.wave((6, 3, 4, 2, 2, 3, 2)[role])*(1-f)
    drag = a.wave((6, 3, 4, 2, 2, 3, 2)[role], -.52)*(1-f)
    tick = a.wave(2)*(1-f)
    sway = a.wave()*(1-f)
    tilt = 16*surge - 18*h - 8*spell + 3*tick + 6*a.run
    a.set('body', x=tilt, y=(21 if strong else -12)*surge+7*sway,
          z=4*sway+13*h+8*spell-72*f, dx=.024*sway, dz=.208*p-.095*c-.046*h)
    if adult:
        a.set('head', x=-.48*tilt+7*f, y=-6*sway+7*spell, z=-4*tick-5*spell)
    for side, s in (('l', 1), ('r', -1)):
        phase = a.wave(2, .43*s)
        a.set(side+'wing', x=-7*flutter-13*f,
              y=s*(23*flutter+15*surge+7*h-12*spell+34*f),
              z=s*(12*flutter+6*c+16*spell-29*f))
        a.set(side+'tip', x=-6*drag, y=s*(15*drag-9*flutter), z=s*6*drag)
        a.set(side+'feel', x=5*phase-9*p+7*h, z=s*(3*tick+9*spell-9*f))
        if adult:
            a.set(side+'arm', x=-56*surge-43*spell+12*phase,
                  z=s*(16*phase+19*c+18*h-34*spell+9*f))
            a.set(side+'leg', x=18*phase+26*surge-13*spell, z=s*(4*tick+13*f))
            a.set(side+'tail', x=16*phase+31*surge-22*spell+18*h, z=s*9*sway)
            a.set(side+'fringe', x=8*phase-19*c+21*p, z=s*9*tick)
        else:
            a.set(side+'front', x=13*phase-39*surge-34*spell, z=s*(8*tick+9*h))
            a.set(side+'rear', x=-12*phase+26*surge, z=s*(6*sway+12*spell))
    lift = .066+.04*tick+.011*flutter+.083*spell+.031*h+.041*c-.035*p
    return a.finish(lift, airborne=True)


def create(i):
    adult = i == 370
    m = Rig(i, 'Ribombee' if adult else 'Cutiefly', (0, .49, 0), flight)
    m.ink('gold', m.iw[0, 2]*.6+m.sheet['f7de5a']*.4, m.iw[1, 2])
    m.ink('light', 'ffe87c', 'ffc7df')
    m.ink('cream', 'fff9eb')
    m.ink('wing', 'fffdf7')
    m.ink('white', 'ffffff')
    m.ink('dark', '382a2d', '38212b')
    m.ink('iris', '704331', '8f3349')
    m.ink('trim', m.sheet['846b42']*1.19, 'c14d71')
    if adult:
        m.ink('scarf', m.iw[0, 3]*.83, m.iw[1, 3]*.91)
        m.ink('shadow', '673c2b', '7b253c')
        m.ink('mouth', 'ef8779')
    m.page('face', 48, 42, portrait, blink=True)
    m.page('span', 32, 24, pattern)
    head = 'head' if adult else 'body'
    if adult:
        m.joint('head', (0, .545, .017))
        m.oval(head, (0, .713, .023), (.222, .202, .207), 'face', 12, 7)
        # The scarf and the bell-shaped hem are separate closed surfaces.
        m.tube('body', [(0,.251,0),(0,.31,0),(0,.37,0),(0,.498,0),(0,.539,0)],
               [0,.139,.101,.065,0], ['cream','light','gold','gold'], 9)
        m.tube('body', [(0,.455,0),(0,.486,0),(0,.528,0),(0,.582,0),(0,.621,0)],
               [0,.173,.204,.19,0], ['shadow','scarf','scarf','trim'], 10)
    else:
        m.oval('body', (0,.472,0), (.258,.237,.261), 'face', 12, 7)
        m.tube('body', [(0,.456,.243),(0,.443,.296),(0,.404,.442)],
               [.031,.021,0], 'dark', 5)
        m.oval('body', (0,.482,-.198), (.158,.145,.172), 'cream', 7, 4)
        m.tube('body', [(0,.525,-.223),(0,.545,-.294),(0,.598,-.374)],
               [.095,.068,0], 'cream', 6)
    for side, s in (('l', 1), ('r', -1)):
        wing(m, side, s, adult)
        if adult:
            root = (s*.072,.862,.05)
            m.joint(side+'feel', root, head)
            m.tube(side+'feel', [root,(s*.113,.955,.047),(s*.159,1.06,.07),
                   (s*.16,1.085,.079)], [.019,.026,.024,0], 'dark', 5)
            root = (s*.063,.474,.04)
            m.joint(side+'arm', root)
            m.tube(side+'arm', [root,(s*.167,.411,.094),(s*.231,.331,.105),
                   (s*.269,.297,.119)], [.032,.024,.028,0], ['gold','dark','dark'], 5)
            root = (s*.048,.308,.014)
            m.joint(side+'leg', root)
            m.tube(side+'leg', [root,(s*.071,.18,-.014),(s*.08,.104,.006),
                   (s*.086,.081,.047)], [.023,.016,.024,0], 'dark', 5)
            root = (s*.072,.544,-.116)
            m.joint(side+'tail', root)
            m.joint(side+'fringe', (s*.151,.367,-.229), side+'tail')
            section = [root,(s*.112,.445,-.198),(s*.151,.367,-.229),
                       (s*.212,.254,-.28),(s*.29,.19,-.298)]
            m.tube([side+'tail']*3+[side+'fringe']*2, section,
                   [(.061,.026),(.064,.033),(.054,.023),(.072,.021),0],
                   'scarf', 5, axis=(1,0,0))
        else:
            root = (s*.069,.667,.093)
            m.joint(side+'feel', root)
            m.tube(side+'feel', [root,(s*.091,.751,.11),(s*.108,.786,.13)],
                   [.017,.018,0], 'cream', 4)
            for tag, z, sign in (('front', .127, 1), ('rear', -.108, -1)):
                root = (s*.104,.352,z)
                m.joint(side+tag, root)
                m.tube(side+tag, [root,(s*.124,.239,z+.013*sign),
                       (s*.141,.148,z+.079*sign),(s*.159,.12,z+.111*sign),
                       (s*.179,.127,z+.128*sign)], [.014,.013,.021,.026,0], 'dark', 4)
            m.tube('body', [(s*.028,.585,-.111),(s*.038,.654,-.101),
                   (s*.052,.731,-.133)], [.069,.053,0], 'cream', 5)
    return m.finish()
