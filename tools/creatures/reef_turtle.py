"""Turtonator. The stance in the supplied IslandWalker front tiles presents
the carapace to the opponent and turns the face back over one shoulder.
"""
from math import cos, sin, pi
import numpy as np

from .reef_rig import Rig, Motion, base, unit, beat

SHELL = np.array([-.061,.517,0])
HEAD = np.array([.289,1.056,.027])


def guard(x, y, c, blink):
    # Broad sulfur-yellow rays between the four raised basal scutes.
    a = np.arctan2(y, x)
    r = np.hypot(x, y)
    extent = .51+.39*np.maximum(0, np.cos(4*a))**1.6
    color = base(x, c['red'])
    color[r < extent+.055] = c['orange']
    color[r < extent] = c['gold']
    color += np.clip(1-r/.44, 0, 1)[:, :, None]*(c['lemon']-c['gold'])
    color[(r > .78+.052*np.cos(8*a)) & (np.cos(4*a) < .94)] = c['edge']
    return color


def underside(x, y, c, blink):
    color = base(x, c['red'])
    r = np.hypot(x, y)
    a = np.arctan2(y, x)
    points = .32+.147*np.sin(5*a)
    color[r < points+.084] = c['gold']
    color[r < points] = c['coal']
    return color


def face(x, y, c, blink):
    u = abs(x)
    color = base(x, c['hide'])
    # The black arc follows the lower eyelid, under the star-shaped crest.
    v = y+.061-.20*(u-.55)
    color[(u > .265) & (u < .90) & (v > -.142) & (v < .34)] = c['coal']
    eye = ((u-.573)/.268)**2+((v-.134)/.215)**2
    if not blink:
        color[(eye < 1.) & (v > .004-.29*(u-.55))] = c['white']
        color[((u-.519)/.107)**2+((v-.164)/.163)**2 < 1.] = c['coal']
        color[(u-.519)**2+(v-.21)**2 < .00142] = c['white']
    else:
        color[(u > .27) & (v > .017) & (v < .287)] = c['hide']
    jaw = -.267 - .097*np.cos(12*u)
    color[(y < jaw+.026) & (u < .81)] = c['coal']
    color[(y < jaw-.055) & (u < .81)] = c['gold']
    color[(y < jaw-.216) & (u < .81)] = c['hide']
    return color


def shell(m):
    m.joint('shell', SHELL)
    # The points on the outside turn into a smooth shell near the center.
    # Separate front and back UVs leave the underside's star aperture intact.
    def ring(radius, inset, depth, n):
        a = pi*n/8
        d = np.array([cos(a),sin(a),0])*(radius if n % 2 == 0 else inset)
        pos = SHELL+d*[.463,.439,0]+[0,0,depth]
        return pos, d

    bands = [(0,0,.238),(.484,.454,.193),(.786,.684,.127),
             (1,.79,.049),(.915,.756,-.089),(.534,.534,-.157),(0,0,-.201)]
    for j in range(16):
        for k in range(1, len(bands)):
            part = [ring(*bands[a],b) for a,b in ((k-1,j),(k,j),(k,j+1),(k-1,j+1))]
            pts, d = map(np.array, zip(*part))
            if k == 4:
                n = unit(d.mean(axis=0)+[0,0,-.12])
                m.face('shell', pts, 'edge', [n]*4)
            else:
                front = k < 4
                uv = d[:,:2]*[.5,-.5]+.5
                normals = unit(d*[.81,.81,0]+[0,0,1 if front else -1])
                m.face('shell', pts, 'guard' if front else 'inside', normals, uv)

    # Four iron-tipped charges and four smaller cones interrupt the profile.
    for j in range(8):
        a = j*pi/4
        d = np.array([cos(a),sin(a),0])
        if j % 2:
            root = SHELL+d*.224+[0,0,.153]
            axis = unit(d*.76+[0,0,.81])
            m.tube('shell', [root,root+.085*axis,root+.245*axis],
                   [.132,.098,0], ['red','horn'], 6)
        else:
            root = SHELL+d*.320+[0,0,.104]
            axis = unit(d*.875+[0,0,.66])
            m.tube('shell', [root,root+.181*axis], [.077,0], 'horn', 5)


def crown(m):
    # A second, smaller angular guard caps the turning head.
    top = HEAD+[0,.073,-.013]
    def ring(k, i):
        angle = 2*pi*i/14
        radius, dy = ((0,.124),(.091,.087),(.154,.044),
                      (.262,.017) if i % 2 == 0 else (.157,-.026),
                      (.146,-.031))[k]
        return top+[radius*cos(angle),dy,radius*sin(angle)]
    for k,color in enumerate(('coal','gold','red','edge')):
        for j in range(14):
            points = [ring(u,v) for u,v in ((k,j),(k,j+1),(k+1,j+1),(k+1,j))]
            n = unit(np.array(points)-top+[0,.131 if k < 3 else -.145,0])
            m.face('head',points,color,n)


def neck(m):
    base = (.042,.691,-.091)
    mid = (.222,.843,-.075)
    m.joint('neck',base)
    m.joint('throat',mid,'neck')
    m.joint('head',HEAD,'throat')
    m.tube(['body','neck','throat','throat','throat'],
           [base,(.154,.733,-.102),mid,(.258,.948,-.027),HEAD],
           [.153,.124,.110,.090,.094], 'hide', 7)
    for sign in (-1,1):
        for p in (np.array(mid),np.array([.253,.936,-.027])):
            m.tube('throat',[p+[sign*.064,0,0],p+[sign*.168,-.041,-.023]],
                   [.052,0], 'light',4)
    m.oval('head',HEAD,(.178,.142,.169),'face',12,6)
    # Extrude the hollow snout with a raised yellow rim and dark bore.
    m.tube('head',[HEAD+[0,-.026,.128],HEAD+[0,-.033,.219],
           HEAD+[0,-.027,.265],HEAD+[0,-.027,.270],HEAD+[0,-.027,.271]],
           [(.097,.061),(.065,.049),(.076,.052),(.054,.039),0],
           ['gold','gold','lemon','coal'],7,axis=(1,0,0))
    crown(m)


def extremities(m):
    for side,s in (('l',1),('r',-1)):
        x = s*.225-.048
        root = (x*.63,.347,-.056)
        m.joint(side+'leg',root)
        ankle = (x,.13,-.055)
        m.tube(side+'leg',[root,(x,.235,-.041),ankle], [.126,.115,.087],
               ['hide','light'],6)
        m.joint(side+'foot',ankle,side+'leg')
        m.tube(side+'foot',[ankle,(x,.078,-.082),(x,.017,-.083),(x,.014,-.083)],
               [.083,.122,.123,0], ['orange','red','edge'],6)
        for j in (-1,0,1):
            start = np.array([x+.073*j,.056,-.125])
            m.tube(side+'foot',[start,start+[.076*j,-.024,-.133+.031*abs(j)]],
                   [.067,0], 'red',4,flat=True)
        root = (s*.202-.033,.641,-.101)
        m.joint(side+'arm',root)
        p = np.array([s*.328-.028,.378,-.174])
        m.tube(side+'arm',[root,(s*.318-.021,.564,-.145),p+[0,.063,0],
               p,p+[0,-.097,.004]], [.087,.074,.052,.083,0],
               ['hide','hide','light','light'],5)
        m.tube(side+'arm',[p,p+[s*.073,.054,.051]],[.055,0],'light',4)
    root = (-.067,.289,.027)
    end = (-.265,.12,.415)
    m.joint('tail',root)
    m.joint('tip',end,'tail')
    m.tube(['tail','tail','tail','tip','tip'],
           [root,(-.162,.222,.203),(-.209,.143,.332),end,(-.301,.088,.636)],
           [.094,.085,.091,.112,0], ['hide','red','edge','red'],6)
    for sign in (-1,1):
        start = np.array(end)
        m.tube('tip',[start,start+[sign*.174,-.018,.053]],[.073,0],'red',4,flat=True)
    m.tube('tip',[end,(-.26,.252,.51)],[.069,0],'orange',4,flat=True)


def battle(m,role):
    a = Motion(m, role, 84)
    coil, p, hit, drop, cast = a.coil, a.strike, a.hurt, a.drop, a.cast
    tick = a.wave()*(1-drop)
    breath = a.wave(2)*(1-drop)
    shove = p-.62*coil
    burst = (1.35 if role == 2 else 1)*p+cast
    swing = beat(a.t,.2,.52,.89)*(role == 1)
    a.set('body', x=6*shove+2.1*breath-18*hit+66*drop,
          y=-8+4*tick+23*shove-9*hit, z=2*tick+8*hit-29*drop+4*a.run,
          dz=.216*p-.098*coil-.05*hit)
    a.set('shell', x=-12+8*shove+3*breath-9*cast, y=-9-7*coil,
          z=-11+3*tick, dz=.039*burst)
    a.set('neck', x=-5*coil+19*shove+4*tick-14*cast, y=6*tick-6*hit, z=3*breath+8*coil)
    a.set('throat', x=11*hit-18*cast+.8*breath, z=9*hit+4*cast)
    a.set('head', x=3+6*coil-14*shove-11*hit+12*cast, y=-29+7*tick-14*shove+24*cast,
          z=3*breath+11*drop-5*cast)
    for name, s in (('l',1),('r',-1)):
        a.set(name+'leg',x=21*a.run*s+9*s*shove,z=s*(3*breath+7*coil-8*drop))
        a.set(name+'foot', x=-14*a.run*s-4*shove, y=15*s)
        a.set(name+'arm',x=-12*tick*s-44*shove-21*cast+11*a.run*s,
              z=s*(8+7*breath-14*coil+26*cast+13*hit))
    a.set('tail', x=-4*tick-19*coil-27*swing+12*hit, y=12*tick+47*swing-20*coil)
    a.set('tip', x=-6*breath-9*burst, y=11*tick+31*swing-9*hit)
    return a.finish(.025*hit+.014*a.run**2)


def create():
    m = Rig(381,'Turtonator', (.0,.356,0), battle)
    m.ink('hide',m.iw[0,2],m.iw[1,2])
    m.ink('light',m.sheet['c6c6a5'],'edb461')
    m.ink('red',m.iw[0,3]*.55+m.sheet['f75a5a']*.45,m.iw[1,3]*1.23)
    m.ink('edge',m.sheet['bd5252'],'614127')
    m.ink('orange','f88941','af6d31')
    m.ink('gold',m.sheet['ffe742'],'ffc353')
    m.ink('lemon','fff184','ffdf7c')
    m.ink('coal','35272a','322a28')
    m.ink('horn','574047','3c464b')
    m.ink('white','fff6df')
    m.page('guard',44,44,guard)
    m.page('inside',32,32,underside)
    m.page('face',40,32,face,blink=True)
    shell(m)
    neck(m)
    extremities(m)
    return m.finish()
