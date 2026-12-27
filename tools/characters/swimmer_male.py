"""Build Swimmer M on the field rig using the Black Belt's head and hair."""
from math import cos, sin, tau

from .cast import channels, clamp, light, mix
from .coach_body import cap
from .coach_parts import donor, page, put_face
from rig import weighted


SKIN = 0xe69f6c
BLUE = 0x286ad6
NAVY = 0x152647
HEAD_SCALE, HEAD_LIFT = .939, .038


def _face(m):
    faces = put_face(m, 'BlackBelt', HEAD_SCALE, HEAD_LIFT, 0xffdcc1)

    # The forehead once sat behind the karate headband. Tuck its upper
    # vertices under the shorter fringe while retaining the expression UVs.
    def tuck(vertex):
        x, y, z, *rest = vertex
        f = clamp((y/2048-1.695)/.125)
        return (round(x*(1-.19*f)), y-round(90*f), round(z*(1-.45*f)), *rest)
    m.faces[1] = [tuple(map(tuck, t)) for t in m.faces[1]]
    return faces


def _hair(m):
    groups, _ = donor('BlackBelt')
    m.material, m.joint = 0, 5
    # Keep the donor's temple and nape seams. Trim the longest spikes,
    # with a cool blue sheen over the close-cropped dark locks.
    for tri in groups[0]:
        if any(v[3] != 5 for v in tri):
            continue
        row = []
        for x, y, z, _, c, _, _ in tri:
            y = (y - 2770) * HEAD_SCALE + 2770 + HEAD_LIFT * 2048
            crop = clamp((y/2048 - 1.727) / .213)
            shade = round(max(channels(c)) / 9) * .18
            row.append(m.point((x/2048*HEAD_SCALE*(1-.11*crop), y/2048-.036*crop,
                                z/2048*HEAD_SCALE*(1-.115*crop)), light(0x192740, shade)))
        m.triangle(*row)


def _goggles(m, wide):
    # The outer eyecups sweep back around the cheekbones. Both straps
    # pass just over the ears and meet behind the crown.
    h = 1.616
    for s in (-1, 1):
        prev = None
        for x, y, z in ((.172, h, .178), (.208, h+.022, .066),
                        (.212, h+.048, -.047), (.159, h+.055, -.156),
                        (.087, h+.053, -.214), (0, h+.050, -.231)):
            if wide and x == .087:
                continue
            edge = [m.point((s*x, y+dy, z), c)
                    for dy, c in ((-.022, 0x10142f), (.024, 0x2a4776))]
            if prev:
                m.join(prev, edge, False)
            prev = edge

        def lens(rx, ry, depth, base, shine):
            row = []
            count = 6 if wide else 8
            for i in range(count):
                a = tau*i/count
                x = .099 + rx*cos(a)
                y = h + ry*sin(a) + .09*(x-.097)
                z = .245 - .46*x + depth
                row.append(m.point((s*x, y, z), mix(base, shine, .5+.5*sin(a))))
            return row
        rim = lens(.097, .070, .017, 0x121634, 0x243554)
        if wide:
            apex = m.point((s*.097, h+.020, .242), 0x86d4ff)
            for i in range(len(rim)):
                m.triangle(rim[i-1], rim[i], apex)
            continue
        gasket = lens(.078, .055, .036, 0x091332, 0x16234b)
        glass = lens(.072, .048, .039, 0x163699, 0x82e4ff)
        m.join(rim, gasket)
        m.join(gasket, glass)
        cap(m, glass)
        m.patch([(s*x, h+y, .289-.46*x) for x, y in
                 ((.048, .016), (.083, .038), (.119, .034), (.076, .006))], 0xe3fdff)
    m.patch([(-.030, h+.017, .267), (.030, h+.017, .267),
             (.030, h-.006, .266), (-.030, h-.006, .266)], NAVY)


def _skin(x, y):
    # The seam is on the spine. The planes of the chest, collarbones and
    # shoulder blades follow the rings below instead of the screen axes.
    a = abs(x-31.5)
    b = 31.5-a

    def highlight(dx, dy):
        return max(0, 1-dx*dx-dy*dy)

    v = 1.
    if a < 16:
        v -= .18*highlight(a/4, (y-3)/2)
        v += .10*highlight((a-5)/5, (y-5+.23*a)/2)
        v += .12*highlight((a-4)/4.5, (y-9)/4.2)
        v -= .17*highlight((a-5)/6, (y-13+.055*(a-4)**2)/1.4)
        v -= .10*highlight(a/1.5, (y-11)/5)
        for h in (16, 20, 24):
            v += .13*highlight((a-3)/3.25, (y-h)/2.2)
        v -= .14*highlight(a/1.2, (y-25)/1.2)
        v -= .07*highlight((a-9)/3, (y-18)/6)
    else:
        v += .13*highlight((b-5)/4, (y-8)/5)
        v -= .10*highlight((b-6)/6, (y-12-.42*b)/2)
        v -= .10*highlight(b/1.6, (y-11)/11)
        v += .06*highlight((b-2.4)/2, (y-19)/9)
    return light(SKIN, v)


def _torso(m, wide):
    m.material = 2
    count = 8 if wide else 12
    prev = None
    for joint, y, rx, front, back, v, brightness in (
        (4, 1.491, .108, .099, .118, 0, .79),
        (weighted(3, 4, .45), 1.368, .111, .106, .128, 2, .83),
        (3, 1.295, .229, .157, .151, 5, 1.04),
        (3, 1.218, .268, .202, .163, 9, 1.06),
        (weighted(2, 3, .78), 1.127, .252, .176, .155, 13, .90),
        (weighted(2, 3, .50), 1.073, .223, .149, .144, 16, .91),
        (2, .947, .187, .142, .124, 23, .99),
        (1, .824, .184, .120, .123, 30, .89),
    ):
        if wide and v in (16, 23):
            continue
        m.joint = joint
        row = []
        for i in range(count+1):
            a = tau*(i/count-.5)
            u, w = sin(a), cos(a)
            z = w * (front if w >= 0 else back)
            if not wide and v in (5, 9, 13):
                # Round the pectorals and cut a shallow central valley.
                if i in (5, 7):
                    z += .017
                if i == 6:
                    z -= .013
            value = brightness*(.91 + .075*w - .09*u)
            row.append(m.point((rx*u, y, z), light(0xffffff, value), 63*i/count, v))
        if prev:
            m.join(prev, row, False)
        prev = row
    m.material = 0


def _arm(m, s, wide):
    shoulder, upper = (8, 10) if s < 0 else (9, 13)
    lower, hand = upper+1, upper+2
    prev = None
    for joint, x, y, z, rx, rz, shade in (
        (shoulder, .182, 1.307, -.022, .054, .070, 1.13),
        (weighted(upper, shoulder, .31), .240, 1.271, -.022, .103, .125, 1.11),
        (upper, .270, 1.210, -.018, .110, .120, 1.06),
        (upper, .279, 1.156, -.015, .098, .105, .96),
        (upper, .288, 1.105, -.010, .090, .111, 1.03),
        (weighted(upper, lower, .47), .298, 1.025, -.023, .075, .078, .88),
        (lower, .310, .963, .005, .080, .088, 1.04),
        (weighted(lower, hand, .40), .322, .855, .049, .051, .057, .92),
        (hand, .334, .792, .093, .058, .072, 1.04),
        (hand, .336, .731, .108, .046, .055, .89),
    ):
        if wide and y in (1.156, 1.105, .963, .792):
            continue
        m.joint = joint
        row = m.loop(s*x, y, z, rx, rz, light(SKIN, shade), 4 if wide else 6,
                     power=.55 if wide else 1, shift=tau/8 if wide else 0)
        if prev:
            m.join(prev, row)
        else:
            cap(m, row)
        prev = row
    cap(m, prev)
    if not wide:
        m.round(s*.291, .791, .146, .032, .054, .035, SKIN, 5)
    if s < 0:
        m.joint = lower
        m.turn([(-.322, .856, .049, .059, .065, NAVY),
                (-.317, .902, .033, .076, .080, 0x234476)], 4 if wide else 6,
               shift=tau/8 if wide else 0, power=.5 if wide else 1)


def _leg(m, s, wide):
    thigh = 16 if s < 0 else 19
    shin, foot = thigh+1, thigh+2
    prev = None
    for joint, y, z, rx, rz, shade in (
        (thigh, .580, .003, .100, .111, .83),
        (thigh, .480, .013, .088, .094, 1.04),
        (weighted(thigh, shin, .49), .421, .006, .074, .081, .93),
        (shin, .335, -.020, .084, .092, 1.04),
        (shin, .237, -.023, .068, .075, .96),
        (weighted(shin, foot, .61), .111, -.013, .055, .066, .94),
        (foot, .066, .035, .076, .119, 1.10),
        (foot, .030, .054, .079, .143, .90),
    ):
        if wide and y in (.480, .335, .237, .030):
            continue
        m.joint = joint
        row = m.loop(s*.106, y, z, rx, rz, light(SKIN, shade), 4 if wide else 7,
                     power=.67 if wide else 1, shift=tau/8 if wide else 0)
        if prev:
            m.join(prev, row)
        prev = row
    # A dark rubber sole, blue instep straps and an open toe.
    m.joint = foot
    sole = m.turn([(s*.106, .005, .050, .091, .160, 0x101a39),
                   (s*.106, .039, .050, .091, .160, 0x244989)], 4 if wide else 8,
                  power=.51 if wide else .78, shift=tau/8 if wide else 0)
    cap(m, sole[0])
    if wide:
        m.join(prev, sole[1])
        return
    cap(m, sole[1])
    a = [(s*x, y, .027) for x, y in
         ((.020, .034), (.047, .109), (.159, .109), (.192, .034))]
    b = [(s*x, y, .126) for x, y in
         ((.028, .034), (.062, .090), (.149, .090), (.184, .034))]
    m.join([m.point(p, 0x173775) for p in a], [m.point(p, 0x286fcd) for p in b], False)


def _trunks(m, wide):
    m.joint = 1
    body = m.turn([(0, .669, -.008, .216, .140, 0x194799),
                   (0, .755, -.007, .231, .167, BLUE),
                   (0, .846, -.005, .198, .146, 0x3679de)], 6 if wide else 10)
    cap(m, body[0])
    m.turn([(0, .804, -.005, .218, .168, NAVY),
            (0, .853, -.005, .205, .161, 0x24417c)], 6 if wide else 10)
    for s in (-1, 1):
        thigh = 16 if s < 0 else 19
        prev = None
        for joint, y, rx, rz, col in (
            (weighted(1, thigh, .41), .759, .115, .138, BLUE),
            (thigh, .672, .123, .146, BLUE),
            (thigh, .557, .113, .137, 0x2357b6),
        ):
            if wide and y == .672:
                continue
            m.joint = joint
            row = m.loop(s*.110, y, 0, rx, rz, col, 4 if wide else 7,
                         shift=tau/8 if wide else 0, power=.47 if wide else 1)
            if prev:
                m.join(prev, row)
            prev = row
        cap(m, prev, NAVY)


def _build(m, wide):
    m.joint = 5
    _goggles(m, wide)
    _torso(m, wide)
    for side in (-1, 1):
        _arm(m, side, wide)
        _leg(m, side, wide)
    _trunks(m, wide)


def swimmer_male(m):
    faces = _face(m)
    _hair(m)
    _build(m, False)
    return faces + page(_skin)


def wide_swimmer(parts):
    """Retain the eyewear, hands and sandals even in distant shots."""
    from .cast import Model
    from .coach_distance import sideline_mesh
    from formats.mesh_io import mesh_batches
    # Simplify the face and hair together. Collapsing the full model loses
    # the goggle rims, wristband, trunks and sandals at shore distances.
    m = Model()
    _hair(m)
    head = mesh_batches(sideline_mesh({0: m.faces[0], 1: parts[1]}, goal=78))
    m.faces[0], m.faces[1] = head[0], head[1]
    _build(m, True)
    return bytes(m.compile())
