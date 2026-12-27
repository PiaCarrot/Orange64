"""Bake the five supplied Rotom appliances into single-slot IWM1 actors.

The source uses inward-facing energy shells. Keep their winding and the
real appliance pivots, including the individual joints on the washer hose.
The cartridge only needs normal textured draw calls and its existing clips.
"""
from copy import copy
import struct

import numpy as np
from PIL import Image

import mega_models as za
import stadium_models as sm
from variant_models import charts
from .variant_motion import beat, ease
from .variant_source import Source

PRIMARY = tuple(range(494, 499))
HEAT, WASH, FROST, FAN, MOW = PRIMARY
# IslandWalker order. Separate budgets keep the smooth outline cheap without
# losing the tiny eyes, teeth or hinges when simplifying the actual appliance.
FORMS = {
    HEAT:  ('Heat',  500, 122, ('aura_b',)),
    WASH:  ('Wash',  529, 168, ('aura_a', 'aura_d')),
    FROST: ('Frost', 465, 120, ('firemask', 'aura')),
    FAN:   ('Fan',   470, 148, ('firemask',)),
    MOW:   ('Mow',   492, 166, ('firemask',)),
}


def energy(page, uv):
    """Bake the supplied material's emissive ink for the N64 ambient light."""
    xy = (uv.reshape(-1, 2)*page.size).astype(int)
    x, y = np.clip(xy, 0, np.array(page.size)-1).T
    ink = np.median(np.asarray(page)[y, x, :3], axis=0)
    light = np.rint(ink*(248/max(1, ink.max())) + 6).clip(0, 255)
    return Image.new('RGBA', (4, 4), tuple(light.astype(int)) + (255,))


def hose(src):
    # Reducing the straight export hose first would discard its interior
    # joints. Pose it around the supplied four pivots before edge collapse.
    world = np.eye(4)
    for j, (y, z) in enumerate(((4, 11), (8, -36), (16, -62), (56, 47)), 1):
        joint = 'feeler_b_%02d' % j
        p = src.bones[joint][:3, 3].copy()
        local = np.eye(4)
        local[:3, :3] = za.rotation((0, y, z))
        local[:3, 3] = p - local[:3, :3]@p
        world = world@local
        src.bones[joint] = world@src.bones[joint]
        for part in src.parts:
            mask = part.bone == joint
            part.p[mask] = part.p[mask]@world[:3, :3].T + world[:3, 3]
            part.n[mask] = part.n[mask]@world[:3, :3].T


def surfaces(src):
    # A second oven shell is the closed-door alternative, and two of the
    # washer masks are for different hinge states. Draw only moving versions.
    _, _, halo_budget, layers = FORMS[src.iw]
    if src.iw == WASH:
        hose(src)
    body, halo, arms = [], [], []
    source = next(p for p in src.parts if 'arm' in p.name)
    for attr in ('pages', 'alternate'):
        pages = getattr(src, attr)
        pages['current'] = pages['shell'] = energy(pages[source.page], source.uv)
    for part in src.parts:
        if part.name.startswith(('aura', 'firemask')):
            if part.name not in layers:
                continue
            part.page = 'shell'
            halo.append(part)
        elif 'arm' in part.name:
            part.page = 'current'
            arms.append(part)
        else:
            body.append(part)
            continue
        # The arm and shell materials have a single layer tint each. The UV
        # seams of the displacement masks don't need to cost extra vertices.
        part.uv.fill(.5)

    def group(parts, target):
        selected = copy(src)
        selected.parts, selected.face_target = parts, target
        return charts(selected)

    arm_budget = (112, 67, 45, 124, 50)[src.iw-HEAT]
    pieces, normal, shiny = group(body, max(260, src.face_target-arm_budget))
    for name, parts, budget in (('current', arms, arm_budget), ('shell', halo, halo_budget)):
        outlines, _, _ = group(parts, budget)
        key = max(normal) + 1
        normal[key], shiny[key] = src.pages[name], src.alternate[name]
        for p in outlines:
            p.page = key
        pieces.extend(outlines)
    return pieces, normal, shiny


class Appliance(za.Mega):
    stride = True
    stride_clip = (6, 0, 12)
    reduce_mesh = staticmethod(surfaces)

    def __init__(self, src):
        # Keep the authored pivots of the moving parts. Collapse the small
        # mouth interior to the torso except for the mower's snapping jaws.
        src.links = {k for k in src.bones if k.startswith(('left_', 'right_', 'feeler'))}
        if src.iw == MOW:
            src.links.update(('upper_jaw', 'lower_jaw'))
        super().__init__(src, None)
        self.name = 'Rotom ' + FORMS[src.iw][0]
        self.cull = {max(self.textures)}
        self.actions = [(k, 255) for k in range(1, 6)]
        self.ground = self.floor
        self.pivots[0] = (0, self.floor + .45*self.height, 0)

    def poses(self, clip=0):
        i = self.species
        frames = ((56, 68, 72, 60, 54)[i-HEAT], 35, 43, 27, 48, 34, 13)[clip]
        t = np.linspace(0, 1, frames, endpoint=bool(clip))
        w = 2*np.pi*t
        def wave(phase=0):
            return np.sin(w + phase) - np.sin(phase)
        coil = beat(t, .0, .21, .43)*(clip in (1, 2))
        rush = beat(t, .24, .53 if clip == 2 else .47, .92)*(clip in (1, 2))
        spark = beat(t, .05, .43, .88)*(clip == 5)
        recoil = (beat(t, 0, .18, .78) - .18*beat(t, .54, .79, 1))*(clip == 3)
        drop = ease(t, .13, .77)*(clip == 4)
        flutter = wave()*(1-drop)
        strike = rush - .68*coil
        power = (1.28 if clip == 2 else 1)*rush + spark
        tilt = (1.4, 2.5, 1.2, 2.2, 3.6)[i-HEAT]
        unit = self.height

        local = {}
        def drive(name, x=0, y=0, z=0, dx=0, dy=0, dz=0):
            local[name] = (x, y, z), (dx, dy, dz)

        # Keep the rotor and the rigid case on different joints. All rotation
        # totals on looping clips are integer turns, including the wheel pair.
        if i == FAN:
            spins = (2*t, t, t, t, ease(t, 0, .79), t+.12*wave(-.4), t)[clip]
            drive('feeler', z=-360*spins)
        elif i == HEAT:
            drive('feeler_a', x=3 + 2*flutter + 64*power + 16*recoil + 12*drop)
        elif i == WASH:
            drive('feeler_a', y=-5-3*flutter-71*power-19*recoil)
            for j in range(1, 5):
                # Arc the hose upward, then whip the end forward in sequence.
                curl = wave(-j*.41)*(1-drop)
                surge = beat(t, .13+.035*j, .35+.046*j, .80+.03*j)*(clip in (1, 2, 5))
                drive('feeler_b_%02d' % j, y=9*surge+2*curl,
                      z=4*curl+(6-j)*surge+6*recoil)
            drive('left_feeler', y=-9-36*strike, z=-21+7*flutter+15*power-35*drop)
            drive('right_feeler', y=17+26*strike, z=-98-7*flutter-11*power+32*drop)
        elif i == MOW:
            bite = beat(t, .02, .26, .49)*(clip in (1, 2))
            gape = 4 + 2*flutter + 27*bite + 19*spark + 12*recoil
            drive('upper_jaw', x=-.41*gape)
            drive('lower_jaw', x=.78*gape)
            drive('feeler', x=4+3*flutter+8*coil-10*power, dz=.028)
        for side, sign in (('left_', 1), ('right_', -1)):
            tick = wave(sign*.48)*(1-drop)
            if i == FROST:
                drive(side+'feeler_a', y=sign*(3+2*tick+69*power+19*recoil))
            if i in (HEAT, FROST):
                drive(side+'arm_01', y=-sign*(18+5*tick+31*strike-12*recoil),
                      z=sign*((13 if i == HEAT else 8)+7*tick+4*power-38*drop))
                drive(side+'arm_02', y=-sign*(4+15*power), z=sign*((11 if i == HEAT else 25)+7*flutter-12*recoil))
                drive(side+'hand', x=4*tick, y=sign*6*flutter,
                      z=sign*(5*tick+12*power-16*drop))
            elif i == FAN:
                drive(side+'hand', y=-sign*(11+24*strike),
                      z=sign*(22+7*tick+16*power-12*recoil-26*drop))
            elif i == MOW:
                spin = 360*t*(clip in (1, 2, 6)) + 12*flutter
                drive(side+'foot', x=spin, dx=-sign*.024)
                drive(side+'arm', y=-sign*(9+26*strike), dx=-sign*.034, dy=.005,
                      z=sign*(36+8*tick+11*power-37*drop))
                drive(side+'hand', z=sign*(21+6*tick+11*power))

        drive('origin', x=9*strike-16*recoil-6*spark+1.5*flutter+13*drop,
              y=(18 if clip == 2 else 10)*strike+3*flutter+7*recoil,
              z=tilt*wave(.6)*(1-drop)+7*recoil+4*power-75*drop,
              dz=unit*(.20*rush-.09*coil-.08*recoil+.018*flutter))
        world = np.tile(np.eye(4), (frames, len(self.names), 1, 1))
        for j, (name, parent) in enumerate(zip(self.names, self.parents)):
            angles, delta = local[name]
            rot = za.rotations(*angles)
            pivot = self.pivots[j]
            world[:, j, :3, :3] = rot
            world[:, j, :3, 3] = pivot - rot@pivot + np.stack(np.broadcast_arrays(*delta), axis=-1)
            if parent >= 0:
                world[:, j] = world[:, parent]@world[:, j]
        joints = self.raw[:, 0].astype(int)
        points = np.c_[self.raw[:, 1:], np.ones(len(joints))]
        low = np.einsum('fvj,vj->fv', world[:, joints, 1, :], points).min(axis=1)
        lift = (.132+.039*flutter+.065*power+.036*recoil)*(1-drop)
        # The case floats. Let the bolts sweep underneath without pushing
        # the whole actor up unless they would actually cross the floor.
        rise = np.maximum(unit*lift - self.ground, .009*unit-low)
        rise += drop*(-low-rise)
        world[:, :, 1, 3] += rise[:, None]
        return world[:, :, :3].copy()


def create(i, target=None):
    return Appliance(Source(i, target or FORMS[i][1]))


def encode(i):
    model = create(i)
    assert len(model.used) == len(model.names), 'Lost appliance joint'
    payload, copies, mesh, page = sm.encode_model(
        model, lambda species, form, alt, k, image: model.shiny[k] if alt else image)
    assert copies == 2 and len(payload) % 16 == 0 and mesh + page <= sm.SLOT_BYTES
    return struct.pack('>HHIII', i, copies, len(payload), mesh, page) + payload
