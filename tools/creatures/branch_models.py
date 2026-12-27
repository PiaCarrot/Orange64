"""Two evolutions adapted from the supplied Stadium 2 and Bloodmoon rigs.

Both conversions use the source's actual idle-space skin and UVs. Rebind
the changed silhouette before authoring the two-segment and four-foot gaits.
"""
from collections import defaultdict
from struct import pack

from types import SimpleNamespace

import numpy as np
from PIL import Image

import stadium_models as sm
from mega_models import rotations
from .reef_rig import Motion, ease, unit
from .pbr_reduction import reduce
from region_models import Region, cartridge, ramp

PRIMARY = (393, 410)


def rest_points(m):
    m.raw = np.array(sorted({v[:4] for group in m.tris.values() for tri in group for v in tri}))
    m.used = sorted(set(m.raw[:,0].astype(int)))


def trim(m, budget, eyes):
    """Consider the fitted, moving skin while collapsing original edges."""
    if sum(map(len, m.tris.values())) <= budget:
        return
    pages = sorted(m.tris)
    corners = [v for k in pages for tri in m.tris[k] for v in tri]
    data = np.asarray(corners)
    tri = np.arange(len(corners)).reshape(-1,3)
    material = np.repeat(np.arange(len(pages)), [len(m.tris[k]) for k in pages])
    mesh = SimpleNamespace(faces=tri, materials=material, uvs=data[:,4:6]/1024,
        visibility=lambda role: np.ones((1,len(tri)),dtype=bool),
        posed=lambda *args, **kwargs: data[None,:,6:9]/127,
        textures=SimpleNamespace(materials=[SimpleNamespace(
            image=m.textures[k], name='eye' if k in eyes else '') for k in pages]))
    sample = np.stack([m.poses(clip)[frame] for clip,frame in ((0,0),(0,14),(1,18),(2,21),(3,7))])
    world = np.einsum('fvij,vj->fvi', sample[:,data[:,0].astype(int)],
                      np.c_[data[:,1:4],np.ones(len(data))])
    selected, slots = reduce(mesh, world, budget)
    m.tris = {k: sm.cluster_triangles([tuple(corners[j] for j in t)
              for t in selected[slots == i]]) for i,k in enumerate(pages)}
    rest_points(m)


def bind(r, name, joints, place, motion):
    """Convert the original local transforms to a common rest pose once."""
    m = r.m
    m.name = name
    m.ids = {label: j for j,(label,_,_) in enumerate(joints)}
    m.parents = [-1 if parent is None else m.ids[parent] for _,parent,_ in joints]
    m.pivots = [np.asarray(p, dtype=float) for _,_,p in joints]
    groups = defaultdict(list)
    for key, faces in m.tris.items():
        for tri in faces:
            points = np.array([r.world(v) for v in tri])*.01
            normals = np.array([unit(r.inverse[v[0]].T@v[6:9]) for v in tri])
            for page, names, xyz, uv, n in place(key, tri, points, normals):
                if np.linalg.norm(np.cross(xyz[1]-xyz[0], xyz[2]-xyz[0])) < 1.e-7:
                    continue
                face = []
                for label, p, st, normal in zip(names, xyz, uv, n):
                    face.append((m.ids[label], *np.round(p, 6), *np.rint(st).astype(int),
                                 *np.rint(unit(normal)*127).astype(int)))
                groups[page].append(tuple(face))
    m.tris = {key: sm.cluster_triangles(v) for key,v in groups.items()}
    rest_points(m)
    m.species = r.i
    m.actions = [(k, 255) for k in range(1, 6)]
    m.stride = True
    m.stride_clip = (6, 0, 12)
    m.poses = lambda clip=0: motion(m, clip)
    m.shiny = r.shiny
    keep = m.tris.pop(241, [])
    if keep:
        # The short, repeated peat blocks lose their squared tops during a
        # generic edge collapse. Preserve those and the mantle silhouette.
        top = m.tris.pop(51)
        trim(m, 936-len(keep)-len(top), (2,3))
        m.tris[51] = top
        m.tris[240] = sm.cluster_triangles(m.tris[240]+keep)
        rest_points(m)
    else:
        trim(m, 792, (4,))
    return r


def burrow(m, role):
    a = Motion(m, role, 76)
    coil,p,cast,h,f = a.coil, a.strike, a.cast, a.hurt, a.drop
    thrust = p-.67*coil
    wave = a.wave()*(1-f)
    turn = a.wave(2)*(1-f)
    flutter = a.wave((5,3,4,2,3,3,2)[role])*(1-f)
    delayed = a.wave((5,3,4,2,3,3,2)[role],-.72)*(1-f)
    # The back segment follows the one in front. The tail cap spins
    # independently when driving the drill into a heavy attack.
    a.set('body', x=4*turn-22*coil+8*p-17*h-12*cast,
          y=-6+5*wave-18*thrust, z=3*turn+7*h-89*f,
          dz=.41*p-.22*coil-.11*h)
    a.set('head', x=-7+4*turn-16*cast-11*h, y=-7*wave+9*thrust, z=5*wave)
    a.set('rear', x=24+5*wave+17*thrust+11*cast-21*f,
          y=-34+8*turn-14*thrust+12*h, z=7*turn-12*cast)
    spin = 360*ease(a.t,.13,.81)*(role == 2)
    a.set('tail', x=6+7*turn+13*cast, y=9*wave+13*coil, z=spin+7*wave)
    for side,s in (('l',1),('r',-1)):
        a.set(side+'wing', x=-7*turn, z=s*(16*flutter+17*cast+11*p-24*f))
        a.set(side+'rear', x=5*turn, z=s*(15*delayed+13*cast+9*coil-19*f))
    return a.finish(.046*turn**2+.11*p+.081*cast+.086*h)


def shrink(m,size):
    for key, box in size.items():
        scale = np.array(box)/m.textures[key].size
        m.textures[key] = m.textures[key].resize(box,Image.Resampling.LANCZOS)
        if key in m.closed:
            m.closed[key] = m.closed[key].resize(box,Image.Resampling.LANCZOS)
        m.tris[key] = [tuple((*v[:4],*np.rint(v[4:6]*scale).astype(int),*v[6:])
                             for v in tri) for tri in m.tris[key]]


def snake():
    r = Region(393, sm.Model(cartridge(True), 206))
    m = r.m
    gold, blue = ramp('ffe667','ffde42'), ramp('50ccdd','eb81de')
    for key in (0,1,2,3,4,7,8,10):
        r.paint(key, gold, lambda x,y,z: (x > z+38) & (x > 98), factor=.83)
        r.paint(key, blue, lambda x,y,z: (z > x+19) & (y > x+18), factor=.85)
    r.spike(11, (0,16,151), (0,-6,157), 7.5, blue, 5)
    # The original side-eye material supplies the rim. Open a thin slit
    # across the lid and keep the source closed page for a real blink.
    eye = np.asarray(m.textures[4]).copy()
    m.closed[4] = m.textures[4]
    y,x = np.mgrid[:eye.shape[0],:eye.shape[1]]
    u,v = (x-31.5)/20, (y-15.5)/2.8
    eye[(u*u+v*v) < 1,:3] = (47,56,62)
    eye[(u*u+v*v) < .30,:3] = (255,255,251)
    m.textures[4] = Image.fromarray(eye)
    # Cap the original screw and retain the wraps and taper below it.
    tip = np.asarray(m.textures[10]).copy()
    tip[:9,:,:3] = (70,163,190)
    m.textures[10] = Image.fromarray(tip)
    # The new body borrows all three skin bands. Retain the markings but
    # trim the mostly flat swatches before fitting the two expression pages.
    size = {1:(24,44),2:(16,16),3:(16,16),4:(36,22),9:(12,24),10:(12,24)}
    shrink(m, size)
    r.finish()

    def extra(k, image, shiny):
        m.textures[k] = image
        r.shiny[k] = shiny
        r.texture_data[k,image.tobytes()] = shiny
    # Blue spiral on the leading belly only.
    y,x = np.mgrid[-1:1:32j, -1:1:32j]
    radius = np.hypot(x,y)
    spiral = (np.cos(np.arctan2(y,x)-radius*13) > .53) & (radius < .81)
    def belly(alt):
        a = np.empty((32,32,3),dtype=np.uint8)
        a[:] = tuple(bytes.fromhex(blue[alt]))
        a[spiral] = (183,81,151) if alt else (35,144,170)
        return Image.fromarray(a).convert('RGBA')
    extra(70, belly(0), belly(1))

    def place(key,tri,pts,n):
        bones = np.array([v[0] for v in tri])
        uv = np.array([v[4:6] for v in tri],dtype=float)
        def group(j):
            return 'head' if 9 <= j <= 11 else 'tail' if j >= 21 else 'body'
        front = [group(j) for j in bones]
        center = pts + [0,0,.37]
        rear = pts*[.96,1,.94]+[0,.056,-.73]
        if key == 9:
            s = 1 if pts[:,0].mean() > 0 else -1
            wing = 'l' if s > 0 else 'r'
            yield key,[wing+'wing']*3,center,uv,n
            pivot = np.array([s*.37,.59,.855])
            rot = rotations(-11, s*17, -s*27)[0]
            skirt = pivot+(center-pivot)@rot.T*.8
            yield key,[wing+'wing']*3,skirt,uv,n@rot.T
            yield key,[wing+'rear']*3,rear,uv,n
            return
        if bones.min() < 19:
            cap = center.copy()
            w = 1-.19*np.clip((-pts[:,2]-.19)/.45,0,1)
            cap[:,0] *= w
            cap[:,1] = .43+(cap[:,1]-.43)*w
            cap[bones == 19] = [0,.46,-.28]
            if key == 3 and not np.any((bones >= 9) & (bones <= 11)):
                st = np.clip((pts[:,[0,2]]-[0,.05])/[1.06,1.33]+.5, 0, 1)
                yield 70,front,cap,st*31*32+16,n
            else:
                yield key,front,cap,uv,n
        if np.all((bones >= 9) & (bones <= 11)):
            return
        if np.any((bones >= 9) & (bones <= 11)):
            rear[bones == 9] = [0,.46,.018]
        w = 1-.22*np.clip((pts[:,2]-.23)/.43,0,1)
        rear[:,0] *= w
        rear[:,1] = .45+(rear[:,1]-.45)*w
        if key == 1:
            uv[:,1] = uv[:,1]*.478+32
        yield key,['tail' if j >= 21 else 'rear' for j in bones],rear,uv,n

    joints = [('body',None,(0,.37,.39)),('head','body',(0,.43,1.02)),
              ('rear','body',(0,.45,-.19)),('tail','rear',(.087,.574,-1.51))]
    for prefix,s in (('l',1),('r',-1)):
        joints.append((prefix+'wing','body',(s*.37,.59,.855)))
        joints.append((prefix+'rear','rear',(s*.355,.646,-.274)))
    return bind(r, 'Dudunsparce', joints, place, burrow)

def lumber(m, role):
    a = Motion(m, role, 76)
    c,p,h,d,cast = a.coil, a.strike, a.hurt, a.drop, a.cast
    walk = a.run
    effort = p-.63*c
    tick = a.wave()*(1-d)
    breath = a.wave(2)*(1-d)
    a.set('body', x=.64*breath+9*effort-9*h-11*cast,
          y=2*tick+14*effort-4*cast, z=3*walk+6*h-72*d, dz=.22*p-.083*c-.044*h)
    a.set('head', x=3*tick-7*cast-3*effort+11*c+8*d, y=-7*tick-16*effort+13*h)
    a.set('jaw', x=2+4*breath+25*cast+14*c)
    a.set('tail', y=14*tick+22*cast, x=6*breath)
    for name,s in (('l',1),('r',-1)):
        paw = p if s == 1 else c*.43
        a.set(name+'arm', x=-21*walk*s-37*paw+12*c, z=s*(12*paw+6*cast))
        a.set(name+'foot', x=9*walk*s+8*paw)
        a.set(name+'hind', x=17*walk*s+8*effort)
    return a.finish(.025*walk**2+.034*p+.021*h)


def block(r, bone, origin, direction, radius, length, color):
    axis = unit(direction)
    u = unit(np.cross(axis,[0,0,1]))
    v = np.cross(axis,u)
    rims = []
    for depth in (-radius, length):
        row = []
        for x,z in ((-1,-1),(-1,1),(1,1),(1,-1)):
            n = u*x + v*z
            row.append((origin+axis*depth+n*radius, unit(n+(.38 if depth>0 else -.1)*axis)))
        rims.append(row)
    def quad(points):
        for tri in ((0,1,2),(0,2,3)):
            xyz, normal = zip(*(points[k]for k in tri))
            r.face(bone,xyz,color,normal)
    for k in range(4):
        quad([rims[0][k-1],rims[0][k],rims[1][k],rims[1][k-1]])
    quad(rims[1])


def plates(r):
    fur = ramp('59413a','742c25')
    dark = ramp('44302f','592522')
    clay = ramp('978a86','a18c7e')
    ash = ramp('867a76','927865')
    tusk = ramp('fff7dd')
    cream = ramp('f2ddad')
    coal = ramp('32292d')
    # A shaggy grey mantle bridges the old shoulder and hip silhouettes.
    sections = ((-54,12,12),(-34,35,29),(1,39,37),
                (19,38,35),(34,32,29),(44,21,14))
    last = None
    for row,(z,w,h) in enumerate(sections):
        points = []
        for angle in np.linspace(-1.84,1.84,9):
            x,y = np.sin(angle),np.cos(angle)
            p = np.array([w*x,43+h*y-6*(row%2)*x*x,z])
            normal = unit(np.array([x,y,.014*z]))
            points.append((p,normal))
        if last:
            for j in range(8):
                q = last[j],last[j+1],points[j+1],points[j]
                for use in ((0,1,2),(0,2,3)):
                    xyz,n = zip(*(q[k] for k in use))
                    r.face(1,xyz,ash if j in (0,7) else clay,n)
        last=points
    mantle = {id(t) for t in r.generated}
    # Nine broad rectangular peat blocks replace the Bloodmoon horns.
    for a in np.linspace(-1.36,1.36,9):
        dx,dy = np.sin(a),np.cos(a)
        p = np.array([38*dx,42+36*dy,1+13*dx*dx])
        block(r, 1, p, np.array([dx,dy,.18*dx]), 4.2, 6.2, fur)
    pinned = list(r.generated)
    r.ball(11,(0,39,-60),(10,11,11),clay,7,3)
    r.ball(5,(0,38,40),(25,22,18),fur,9,4)
    mark = len(r.generated)
    r.ball(5,(0,48,55),(8.8,8.8,4.0),cream,9,3)
    r.ball(5,(0,29,63),(13,8,10),cream,7,3)
    r.ball(5,(0,32,72),(5.2,3.2,2.7),coal,5,3)
    pinned.extend(r.generated[mark:])
    for sign,arm,paw,rear in ((1,7,8,13),(-1,9,10,15)):
        mark = len(r.generated)
        r.tube([3,rear,rear], [(sign*19,39,-34),(sign*23,23,-40),(sign*25,8,-40)],
               [14,16,9],fur,6)
        r.tube([3,arm,paw], [(sign*24,44,18),(sign*28,27,26),(sign*31,7,42)],
               [13,12,9],fur,6)
        r.ball(paw,(sign*31,8,41),(12,8,14),clay,6,3)
        pinned.extend(r.generated[mark:])
        r.ball(5,(sign*16,54,42),(6.4,6.7,6),dark,6,3)
        r.ball(5,(sign*16,54,46),(3.8,4,2.5),ash,5,3)
        mark = len(r.generated)
        r.spike(5,(sign*9,26,67),(sign*10,18,68),2.8,tusk,5)
        r.tube(5, [(sign*2,42,59),(sign*8,43,58),(sign*15,46,52)],
               [2.1,3.1,0],clay,5)
        for j in range(4):
            axis = np.array([sign*(.63+.07*j), .11-j*.14, .46])
            p = np.array([sign*(17-j),44-j*5,45])
            block(r,5,p,axis,2.55,7,dark)
        pinned.extend(r.generated[mark:])
    return mantle, {id(t) for t in pinned}

def bear():
    import variant_models
    r = Region(410, variant_models.create(483))
    m = r.m
    coat = ramp('533a36', '773124')
    peat = ramp('968780','9d8b7d')
    r.paint(0,coat,factor=.9)
    r.paint(1,peat,lambda r,g,b: (r-g < 25) & (r < 176),factor=.86)
    m.textures[50] = m.textures[1]
    m.tris[50] = [t for t in m.tris[1] if any(v[0] == 5 for v in t)]
    m.tris[1] = [t for t in m.tris[1] if all(v[0] != 5 for v in t)]
    r.paint(50,coat,lambda r,g,b: (r-g < 25) & (r < 176),factor=.77)
    eyes = np.asarray(m.textures[2]).copy()
    yy, xx = np.mgrid[:eyes.shape[0],:eyes.shape[1]]
    pupils = (xx-17)**2/3.7**2+(yy-14)**2/5.9**2 < 1
    eyes[pupils,:3] = (30,22,20)
    eyes[(xx-18)**2+(yy-11)**2 < 1.9,:3] = 255
    eyes[yy<9,:3] = (70,47,43)
    for k in (2,3):
        m.textures[k] = Image.fromarray(eyes)
        m.closed[k] = Image.new('RGBA',m.textures[k].size,(77,51,39,255))
    mantle, pinned = plates(r)
    shrink(m, {0:(28,28),1:(24,24),50:(28,28),2:(16,16),3:(16,16)})
    r.finish()
    # Carry the lighter pelt around the upper shoulder with a scalloped
    # edge. Project over the new curved surface from above, in rest space.
    y,x = np.mgrid[-1:1:24j,-1:1:32j]
    tufts = np.sin(11*y+5*np.cos(4*x)) + .58*np.sin(21*y-7*x)
    shade = .93+.12*(1-x*x)+.029*tufts-.105*(abs(x) > .77+.039*tufts)
    for k, dest in enumerate((m.textures, r.shiny)):
        pixels = np.array(tuple(bytes.fromhex(peat[k])))*shade[:,:,None]
        dest[51] = Image.fromarray(np.rint(pixels).astype(np.uint8)).convert('RGBA')
    r.texture_data[51,m.textures[51].tobytes()] = r.shiny[51]
    names = {1:'body',3:'body',4:'body',5:'head',6:'jaw',7:'larm',8:'lfoot',
             9:'rarm',10:'rfoot',11:'tail',12:'lhind',13:'lhind',14:'rhind',15:'rhind'}
    def fit(j, p):
        x,y,z = p
        if j in (1,3,4):
            return x*1.26, .35+.68*(y-.26)-.73*(z+.04), -.35+.73*(y-.26)+.68*(z+.04)
        if j in (5,6):
            return x*1.38,.376+(y-.61)*1.23,.452+(z-.51)*1.17
        if j in (7,8,9,10):
            return x*.81, .024+.85*(y-.16)-.29*(z-.4), .45+.94*(z-.36)-.56*(y-.28)
        if j == 11:
            return x, .38+(y-.30), -.532+(z+.27)
        return x, y*1.25,z-.46
    turn = rotations(47,0,0)[0]
    def place(key, tri, pts, n):
        uv = [v[4:6] for v in tri]
        joints = [v[0] for v in tri]
        if id(tri) in mantle:
            st = ((pts[:,[0,2]]+[.4,.54])/[.8,1.0])*[31,23]*np.array([32,32])+16
            yield 51, ['body']*3, pts, st, n
            return
        if key == r.patch:
            yield 241 if id(tri) in pinned else key,[names[j] for j in joints],pts,uv,n
            return
        if set(joints) <= {1,3,4} and pts[:,1].min() > .54:
            return
        if key == 0 and set(joints) <= {7,8,9,10} and pts[:,1].min() > .22:
            return
        if key == 50 and np.all((pts[:,1] < .568) & (pts[:,2] > .528)):
            return
        xyz = np.array([fit(j,p) for j,p in zip(joints,pts)])
        normals = np.array([turn@v if j in (1,3,4) else v for j,v in zip(joints,n)])
        yield key,[names[j] for j in joints],xyz,uv,normals
    joints = [('body',None,(0,.42,0)),('head','body',(0,.42,.346)),
              ('jaw','head',(0,.318,.537)),('tail','body',(0,.39,-.472))]
    for side,s in (('l',1), ('r',-1)):
        joints.extend([(side+'arm','body',(s*.26,.413,.277)),
                       (side+'foot',side+'arm',(s*.34,.172,.366)),
                       (side+'hind','body',(s*.196,.319,-.342))])
    return bind(r, 'Ursaluna', joints, place, lumber)

def build(i):
    if i == 393:
        return snake()
    if i == 410:
        return bear()
    raise ValueError(f'Unknown branch {i}')


def create(i):
    return build(i).m


def encode(i):
    rig = build(i)
    payload, copies, mesh, page = sm.encode_model(rig.m, rig.alternate)
    assert copies == 2 and len(payload) % 16 == 0 and mesh + page <= sm.SLOT_BYTES
    return pack('>HHIII', i, copies, len(payload), mesh, page) + payload
