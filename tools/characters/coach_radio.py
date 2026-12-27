"""Dedicated Raticate Radio officer costumes for Butch and Cassidy.

Both use the supplied adult Rocket face meshes, fitted here to the
centre-parted haircuts and uniforms in Radio/Butch-Cassidy.png.
Faces, trim and insignia occupy the same four pages as every other
named trainer. The shared tag is a class alias for the lead in singles.
"""
from math import cos, sin, tau
from struct import unpack_from

from .cast import channels, clamp, color, light, mix
from rig import weighted
from .rocket_mark import STEM, edges


RADIO_OUTFITS = {
    'BUTCH': ('Butch', 113), 'CASSIDY': ('Cassidy', 110),
    'BUTCHCASSIDY': ('Butch', 113),
}

NAVY = 0x211d32
CARMINE = 0xde124c
SNOW = 0xe4f6fa


def _faces(m, cassidy):
    # Keep the jaw, ears, nose and dialogue UVs of Jessie and James.
    # The radio team has different brows, eyelids, irises and expressions.
    from .coach_parts import page, put_face

    pages = put_face(m, 'Jessie' if cassidy else 'James', .972, .009)
    def old(x, y, i):
        v = unpack_from('>H', pages, 4096*i + 128*y + 2*x)[0]
        return color(*(((v >> s) & 31)*255/31 for s in (11, 6, 1)))

    def ink(a, y, lid, blink, skin):
        brow = 6.36 - 2.06*a + .43*a*a
        if abs(a) < 1.12 and abs(y-brow) < (.53 if cassidy else .69)*(1-.34*a):
            return 0x86432e if cassidy else 0x2d212f
        if blink:
            if -.92 < a < 1.10 and abs(y-16.7+.68*a+1.04*a*a) < .79:
                return 0x4a2030
            return skin
        if -1.04 < a < 1.19 and abs(y-lid) < (.80 if cassidy else .68):
            return 0x301526
        if cassidy and .77 < a < 1.31 and abs(y-lid+4.6*(a-.77)) < .54:
            return 0x331525
        bottom = 18.11-.36*a-.67*a*a
        if abs(a) > .93 or y > bottom or y < lid:
            if abs(a) < .61 and abs(y-bottom) < .46:
                return 0x87443b
            return skin
        r = ((a+.15)/(.443 if cassidy else .36))**2 + ((y-15.41)/3.56)**2
        if r > 1.0:
            return 0xfffaf4
        if (a+.076)**2*38 + (y-14.10)**2 < .94:
            return 0xffffff
        if r < .47 or y < 15:
            return 0x221729
        if y > 15.43:
            return 0x9169bd if cassidy else 0x914841
        return 0x5a337a if cassidy else 0x542630

    def pixel(x, y, i):
        d = abs(x-31.5)
        if 22 <= y <= 28 and d < 7 and i != 2:
            # A single fine line stays closed at a distance. Soften the
            # corners instead of stair-stepping the smile on a 64x32 page.
            lip = 0x8e3341 if cassidy else 0x7d3e39
            middle = 25 + (.07-.017*d*d if cassidy else .047*(x-32))
            opacity = clamp(1.05-abs(y-middle))*clamp((4.1 if cassidy else 3.6)-d)
            return mix(old(24, y, i), lip, opacity)
        if y < 5 and d < 22:
            return mix(old(31, 8, i), old(x, y, i), (d-15)/7)
        if not (5 <= y < 20 and 3 < d < 23):
            return old(x, y, i)
        # Carry the donor's shading around the cheek and temple. The
        # centre of each eye stays under the game's reaction animation.
        skin = mix(old(31, 8, i), old(x, 19, i), max((d-15)/7, (y-14)/5))
        if y < 7 and d > 16:
            skin = mix(skin, old(x, y, i), (d-16)/6)
        a = (d-12.1)/7.0
        samples = []
        for dx in (-.045, 0, .045):
            u = a+dx
            lid = 12.31-(2.04 if cassidy else 1.28)*u+1.05*u*u
            for dy in (.17, .50, .83):
                samples.append(channels(ink(u, y+dy, lid, i == 1, skin)))
        return color(*(sum(c)/9 for c in zip(*samples)))
    return b''.join(page(lambda x, y: pixel(x, y, i)) for i in range(3))


def _uniform(x, y, cassidy):
    # Left 42 columns wrap the torso. The R is broader than the old
    # generic badge and follows the chest through a command or throw.
    # The right hand bands let the gloves and boots use sparse geometry
    # without losing the two sharply defined edges of the red stripe.
    if x >= 44:
        if x >= 55:
            return NAVY if y < 13 else CARMINE if y < 23 else SNOW
        return CARMINE if 9 <= y < 20 else SNOW
    u = (x-21.1)/(13.55 if cassidy else 13.04)
    t = (y-5.2)/19. if cassidy else (y-3.8)/16.7
    base = NAVY
    if y < 3 and abs(u) < .7:
        base = 0x13101d
    if 22 <= y <= 29 and 1.1 < abs(u) < 1.17+.023*(y-22):
        base = 0x171524
    if y == 27 and abs(u) < .78:
        base = 0x2c263c

    def ribbon(a, b):
        if b < 0 or b > 1:
            return False
        # The supplied R has a deep bowl and a short leg that branches
        # from its right edge. Compensate for the taper of the waist.
        a /= 1 + max(0., b-.46)*(.24 if cassidy else .18)
        if a < -1:
            return False
        left,right=edges(b)
        u=(a+1)*.5
        return u<STEM or left<=u<right

    coverage = sum(ribbon(u+dx,t+dy) for dx in (-.026,0,.026) for dy in (-.018,0,.018))
    return mix(base, 0xf40c21, coverage/9)


def _bodice(m, cassidy):
    # Shared shoulder width at the upper arm joints, then two distinct
    # profiles. The dress tapers into the top ring of the skirt.
    m.material = 2
    prev = None
    for y, w, r, z, j, v in (
            (.775, .198 if cassidy else .200, .140, -.004, 1, 31),
            (.931, .145 if cassidy else .167, .109 if cassidy else .123, 0, 2, 25),
            (1.115, .190 if cassidy else .204, .164 if cassidy else .147, .008, 3, 13),
            (1.239, .219 if cassidy else .244, .138, -.019, 3, 4),
            (1.302, .099, .077, .002, 3, .1)):
        m.joint = j
        row = []
        for i in range(11):
            a = (i-5)*tau/10
            x, f = sin(a), cos(a)
            p = (x*w, y-.019*abs(x) if y > 1.225 else y, z+r*f*(.83 if f < 0 and j == 3 else 1))
            strength = (.88+.113*f-.098*x)*(.87 if y < .93 else 1)
            row.append(m.point(p, light(0xffffff, strength), (.3,1,2,4,9,21,33,38,40,41,42)[i], v))
        if prev:
            m.join(prev, row, False)
        prev = row
    m.material = 0
    m.joint = 4
    m.turn([(0, 1.26, -.003, .126, .123, 0x95aace),
            (0, 1.352, .003, .113, .115, SNOW),
            (0, 1.371, .003, .090, .093, 0xb1c8d7)], 8)
    m.turn([(0, 1.355, .004, .085, .084, 0xd79c8b),
            (0, 1.449, .005, .079, .085, 0xffc4a4)], 6)
    if not cassidy:
        m.joint = 1
        rows = m.turn([(0, .691, -.005, .187, .132, 0x141223),
                (0, .771, -.005, .219, .158, NAVY)], 8, power=.64)
        from .coach_body import cap
        cap(m, rows[0])
        m.turn([(0, .767, -.005, .220, .159, 0xbdcfda),
                (0, .821, -.005, .211, .154, 0xeaf9fb)], 8, power=.68)
        m.patch([(-.057,.767,.165),(.057,.767,.165),(.057,.824,.162),(-.057,.824,.162)], 0x817493)
        m.patch([(-.04,.776,.167),(.04,.776,.167),(.04,.815,.165),(-.04,.815,.165)], 0xb8aecd)

def _band(row, u, v):
    return [p[:5]+(u*32, v*32) for p in row]


def _arm(m, s, cassidy):
    from .coach_body import cap

    # Cassidy has white opera gloves and a short gathered sleeve. Butch
    # wears a broad, squared shoulder and a stripe at the wrist only.
    j = 10 if s < 0 else 13
    n = 5 if cassidy else 6
    elbow = weighted(j, j+1, .52)
    wrist = weighted(j+1, j+2, .47)
    upper = [(.174, 1.276, -.024, .054, 8+(s>0), 1.35),
             (.224, 1.235, -.023, .083 if cassidy else .092, j, 1.11)]
    if cassidy:
        upper.append((.239, 1.153, -.021, .073, j, .77))
        glove = [(.239, 1.153, -.021, .073, j, 1),
                 (.266, 1.029, -.017, .054, elbow, 30)]
    else:
        upper += [(.266, 1.026, -.017, .080, elbow, .96),
                  (.275, .962, .001, .076, j+1, .73)]
        glove = [(.275, .962, .001, .076, j+1, 0),
                 (.287, .856, .044, .054, wrist, 31)]
    prev = None
    for x, y, z, r, bone, shade in upper:
        m.joint = bone
        row = m.loop(s*x, y, z, r, r*1.07, light(NAVY, shade), n)
        if prev:
            m.join(prev, row)
        else:
            cap(m, row)
        prev = row
    # His left wrist is shaded by the other glove in the crossed pose.
    shade = 0xb8d1e4 if not cassidy and s > 0 else 0xffffff
    hand = 0xaac1d8 if not cassidy and s > 0 else SNOW
    m.material = 2
    prev = None
    for x, y, z, r, bone, v in glove:
        m.joint = bone
        row = _band(m.loop(s*x, y, z, r, r*1.07, shade, n), 49, v)
        if prev:
            m.join(prev, row)
        prev = row
    m.material = 0
    prev = [p[:4]+(hand, 0, 0) for p in prev]
    lower = []
    if cassidy:
        lower = [(.287, .856, .044, .042, wrist, .91)]
    for x, y, z, r, bone, shade in lower+[
            (.293, .797, .065, .056, j+2, 1.0),
            (.299, .747, .081, .044, j+2, .92),
            (.297, .726, .085, 0., j+2, .75)]:
        m.joint = bone
        row = m.loop(s*x, y, z, r, r*1.19, light(hand, shade), n)
        m.join(prev, row)
        prev = row
    m.turn([(s*.271, .836, .079, .026, .033, hand),
            (s*.246, .789, .112, .022, .024, light(hand,.85)),
            (s*.250, .777, .112, 0, 0, hand)], 4)


def _skirt(m):
    from .coach_body import cap

    prev = None
    m.material = 2
    for y, radius, depth, v in ((.840,.193,.142,3), (.713,.217,.165,3),
                                 (.634,.228,.198,5), (.563,.238,.216,31)):
        row = []
        for i in range(10):
            a = i*tau/10
            x, z = sin(a), cos(a)
            # The front centre follows the pelvis. The outer corners
            # inherit a little of each thigh so the hem flexes on a step.
            m.joint = weighted(1, 19 if x >= 0 else 16,
                               clamp((.790-y)*1.67)*clamp(2.1*abs(x)))
            rgb = light(0xffffff, .87+.13*z-.105*x)
            p = (x*radius, y, -.003+z*depth)
            row.append(m.point(p, rgb, 59, v))
        if prev:
            m.join(prev, row)
        prev = row
    m.material = 0
    cap(m, row, 0x15101f)


def _leg(m, s, cassidy):
    leg = 16 if s < 0 else 19
    knee = weighted(leg, leg+1, .51)
    ankle = weighted(leg+1, leg+2, .36)
    prev = None
    n = 5 if cassidy else 6
    if cassidy:
        skin = 0xffd2ba
        rows = [(.60, .0, .082, .081, weighted(1, leg, .29), light(skin, .82)),
                (.535, .005, .085, .088, weighted(1, leg, .37), skin),
                (.474, .005, .081, .083, weighted(1, leg, .77), skin)]
        band = [(.474, .005, .081, .083, weighted(1, leg, .77), 0),
                (.424, .006, .077, .082, knee, 12),
                (.365, .003, .076, .080, leg+1, 31)]
    else:
        rows = [(.79, .0, .104, .130, 1, NAVY),
                (.669, .0, .109, .128, leg, 0x1c192b),
                (.424, .006, .099, .108, knee, 0x171526),
                (.301, .001, .101, .099, leg+1, 0x13101f)]
        band = [(.301, .001, .101, .099, leg+1, 0),
                (.194, -.010, .083, .084, leg+1, 31)]
    for y, z, w, r, bone, ink in rows:
        m.joint = bone
        row = m.loop(s*.102, y, z, w, r, ink, n)
        if prev:
            m.join(prev, row)
        prev = row
    m.material = 2
    prev = None
    for y, z, w, r, bone, v in band:
        m.joint = bone
        row = _band(m.loop(s*.102, y, z, w, r, 0xffffff, n), 49, v)
        if prev:
            m.join(prev, row)
        prev = row
    m.material = 0
    prev = [p[:4]+(SNOW,0,0) for p in row]
    boot = []
    if cassidy:
        boot.append((.223, -.010, .071, .076, leg+1, 0xd5e5f2))
    for y, z, w, r, bone, ink in boot+[
            (.131, -.016, .057 if cassidy else .069, .068, ankle, 0xbccee1),
            (.103, .006, .073, .096, leg+2, SNOW),
            (.052, .050, .076, .166, leg+2, 0xd9ebfa),
            (.011, .060, .074, .163, leg+2, 0xa0b4cd)]:
        m.joint = bone
        row = m.loop(s*.103, y, z, w, r, ink, n, power=.80)
        if cassidy and y == .011:
            row = [p if p[2] > 20 else (p[0], 102, p[2], *p[3:]) for p in row]
        m.join(prev, row)
        prev = row
    from .coach_body import cap
    cap(m, prev, 0x51586d)
    if cassidy:
        m.turn([(s*.104, .008, -.047, .044, .047, 0x929fb8),
                (s*.104, .069, -.047, .055, .066, 0xe0eef4)], 4, power=.78)


def _hair(m, cassidy):
    # Each side is a single curved shell. A dark channel starts at the
    # widow's peak, follows the centre part and separates the two bangs.
    # Staggered highlights are baked into the forehead fringe itself.
    m.joint = 5
    if cassidy:
        shadow, mid, bright, glint = 0x9d321f, 0xe46711, 0xffa01e, 0xffdc79
    else:
        shadow, mid, bright, glint = 0x102849, 0x11676d, 0x1c9291, 0x9addd0
    # bottom edge, upper sweep, variable front highlight
    arcs = [
        ((0,1.700,.261),     (0,1.870,.218), .015),
        ((.043,1.747,.259),  (.036,1.921,.210), .005),
        ((.088,1.768,.240),  (.095,1.932,.205), -.016),
        ((.124,1.591,.232),  (.147,1.927,.194), .023),
        ((.156,1.662,.215),  (.190,1.921,.185), -.021),
        ((.173,1.546,.189),  (.221,1.911,.153), -.004),
        ((.218,1.640,.153),  (.249,1.893,.117), .019),
        ((.264,1.539,.122),  (.264,1.871,.072), -.037),
        ((.266,1.620,.031),  (.270,1.834,-.018), -.018),
        ((.243,1.650,-.071), (.245,1.819,-.149), -.035),
        ((.208,1.486,-.108), (.199,1.827,-.217), -.045),
        ((.112,1.433,-.163), (.114,1.841,-.266), -.035),
        ((0,1.416,-.172),    (0,1.848,-.277), -.02)]
    if cassidy:
        arcs[2] = ((.098,1.726,.245), (.098,1.937,.206), -.018)
        arcs[3] = ((.139,1.594,.229), (.146,1.935,.203), .017)
        arcs[4] = ((.172,1.661,.215), (.189,1.931,.188), -.026)
        arcs[5] = ((.215,1.568,.196), (.242,1.929,.164), -.003)
        arcs[6] = ((.257,1.614,.151), (.273,1.906,.132), .024)
        arcs[7] = ((.314,1.558,.104), (.287,1.899,.080), -.042)
        arcs[8] = ((.283,1.649,.013), (.281,1.860,-.017), -.034)
    for sign in (-1, 1):
        prev = None
        for i, (tip, cap, stripe) in enumerate(arcs):
            x, y, z = tip
            if 1 <= i <= 5:
                x += .024 if i >= 3 else .015
                y += .045 if i < 4 else .014
            elif i == 0:
                y += .044
            if cassidy and 2 <= i <= 7:
                # The two locks of the fringe fan out and a single
                # longer strand frames the outer corner of each eye.
                x += (.008, .009, .004, .003, .004, .016)[i-2]
                y += (.003, -.020, -.012, -.038, -.020, .015)[i-2]
            u, v, w = cap
            arc = sin(i*tau/(2*(len(arcs)-1)))
            d = -.013 if sign > 0 and cassidy and 0 < i < 9 else 0.
            v += d
            f = .94 if sign > 0 else 1.
            def point(x,y,z,col):
                bend_x = .017*clamp((z+.03)/.18) if cassidy else 0
                return m.point((sign*x+bend_x, y, z), light(col, f))
            # Turn the lower edge behind the temples and connect it to
            # the face under the fringe. Keep the ear outside the seam.
            under = point(.80*x, y+(.092 if 2 <= i <= 8 else .019), .69*z, shadow)
            end = point(x,y,z,shadow)
            def bend(t, col):
                swell = sin(t*3.14159)
                dz = .044 if i < 4 else .025 if i < 9 else -.047
                return point(x+(u-x)*t+.029*arc*swell, y+(v-y)*t,
                             z+(w-z)*t+dz*swell, col)
            t = clamp((1.802+stripe+d-y)/(v-y),.35,.87)
            if 2 <= i < 9:
                lit = glint
                base = mid if i < 6 else mix(mid, shadow, .24)
            else:
                lit = mid if i else shadow
                base = mix(mid, shadow, .64)
            row = [under, end, bend(t-.105, base), bend(t, lit),
                   bend(t+.109, bright if 1 < i < 9 else mid),
                   point(u, v, w, bright if i else mid)]
            if prev:
                m.join(prev, row, False)
            prev = row
        # A second curved strip and a fan close each half over the skull.
        rim = []
        for i, (_, (x,y,z), _) in enumerate(arcs):
            d = -.013 if sign > 0 and cassidy and 0 < i < 9 else 0.
            rim.append(point(x,y+d,z,bright if i else mid))
        midline = []
        for i, p in enumerate(rim):
            x, y, z = (a/2048 for a in p[:3])
            h = 1.973-.033*abs(i-3)/8 if i < 8 else 1.946
            if i == 0:
                h = 1.915
            if i == 12:
                h = 1.946
            midline.append(point(abs(x)*.66 if 0 < i < 12 else 0,h,z*.52,bright if i < 8 else mid))
        m.join(rim, midline, False)
        crown = point(0,1.946,-.025,mid)
        for a, b in zip(midline, midline[1:]):
            m.triangle(a, b, crown)


def _ribbons(m, s):
    # The base sits below Cassidy's ear. The locks are attached to
    # the head at the root and follow the ponytail joint further down.
    root = []
    for h, x, z, width, depth, tone, amount in [
            (1.639, .133, -.136,.080,.062,0xa4381d,0.),
            (1.445, .194, -.206,.087,.086,0xe8690e,.14),
            (1.149, .331, -.324,.120,.108,0xff9b16,.49),
            (1.036, .395, -.353,.135,.094,0xe46711,.67)]:
        m.joint = weighted(5, 6, amount)
        row = m.loop(s*x,h,z,width,depth,tone,6)
        if root:
            m.join(root, row)
        root = row
    m.joint = weighted(5,6,.79)
    outer = m.point((s*.609, 1.040,-.365), 0xff981b)
    middle = m.point((s*.435,.856,-.347), 0xb43716)
    inner = m.point((s*.303,.919,-.381), 0xb73c17)
    # Three pointed, closed volumes share the last row. Front and rear
    # planes continue the broad orange highlight without a dark end cap.
    centre = m.point((s*.396,.981,-.351), 0xab341c)
    for j, tip in ((1,outer), (3,inner), (5,middle)):
        a, b, c = (root[((j+k)*s) % 6] for k in range(3))
        for p, q in ((a,b), (b,c), (c,centre), (centre,a)):
            m.triangle(p,q,tip)

    # Pointed crystal earrings, a tiny bright bevel on the front facet.
    m.joint = 5
    a = m.point((s*.199,1.567,.006), 0xf35699)
    b = m.point((s*.275,1.550,.012), 0xfe77ba)
    c = m.point((s*.237,1.549,.064), 0xffb5dd)
    d = m.point((s*.241,1.355,.054), 0xd0166c)
    e = m.point((s*.235,1.494,.070), 0xff7dbb)
    for tri in [(a,b,c),(a,b,d),(a,c,e),(c,b,e),(e,b,d),(e,d,a)]:
        m.triangle(*tri)


def _officer(m, cassidy):
    from .coach_parts import page

    pages = _faces(m, cassidy)
    _bodice(m, cassidy)
    if cassidy:
        _skirt(m)
    for s in (-1, 1):
        _arm(m, s, cassidy)
        _leg(m, s, cassidy)
        if cassidy:
            _ribbons(m, s)
    _hair(m, cassidy)
    return pages + page(lambda x,y: _uniform(x, y, cassidy))


def butch(m):
    return _officer(m, False)


def cassidy(m):
    return _officer(m, True)


RADIO_MODELS = {'Butch': butch, 'Cassidy': cassidy}
