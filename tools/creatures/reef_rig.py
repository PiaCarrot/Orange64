"""Texture and joint helpers shared by the five IslandWalker extract rigs.

Positions use character space (+Y up, +Z forward). All rigid weights, normal
vectors, highlights and both palette variants are baked on the host.
"""
from collections import defaultdict
from math import cos, sin, pi

import numpy as np
from PIL import Image

import party_icons as icons
import stadium_models as sm
from mega_models import rotations
from .variant_motion import beat, ease


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1.e-10)


def rgb(v):
    if isinstance(v, str):
        v = bytes.fromhex(v.lstrip('#'))
        return np.frombuffer(v, dtype=np.uint8).astype(float)
    return np.asarray(v, dtype=float)


def base(x, ink):
    return np.broadcast_to(ink, (*x.shape, 3)).copy()


def quantize(v):
    c = np.asarray(v)
    return np.rint(c).clip(0, 255).astype(np.uint8)


class Rig:
    pbr = stride = True
    stride_clip = (6, 0, 12)
    variants = mirror = mirror_t = cull = ()
    fire = None
    channels = {}

    def __init__(self, species, name, pivot, motion):
        self.species, self.name, self.motion = species, name, motion
        self.ids, self.parents, self.pivots = {}, [], []
        self.joint('body', pivot, None)
        self.actions = [(i, 255) for i in range(1, 6)]
        self.tris = defaultdict(list)
        self.closed, self.shiny, self.blink = {}, {}, {}
        self.textures = {0: None}
        self.paints, self.pages = {}, {}
        self.pairs = [{}, {}]
        # In addition to the front and rear pose guides, use both original
        # GBC ink banks and the supplied party sheet for the in-between tones.
        _, self.iw = icons.from_game(species)
        tile = icons.tile(*icons.mapping()[species])
        self.sheet = {bytes(c).hex(): rgb(c) for c in tile[tile[:, :, 3] > 0, :3]}

    def joint(self, name, center, parent='body'):
        assert name not in self.ids
        self.ids[name] = len(self.ids)
        self.parents.append(-1 if parent is None else self.ids[parent])
        self.pivots.append(np.asarray(center, dtype=float))

    def ink(self, name, normal, shiny=None):
        if shiny is None:
            shiny = normal
        assert name not in self.paints and len(self.paints) < 64
        self.paints[name] = len(self.paints)
        for dest, color in zip(self.pairs, (normal, shiny)):
            dest[name] = rgb(color)

    def page(self, name, width, height, paint, blink=False):
        # Procedural UV markings with a single prefilter before RGBA5551.
        # Nothing from the icon sheet is drawn as a screen-facing image.
        assert width*height <= 2048 and width % 4 == height % 2 == 0
        y, x = np.mgrid[:height*3, :width*3]
        x, y = (x+.5)*2/(width*3)-1, 1-(y+.5)*2/(height*3)
        key = self.pages[name] = len(self.textures)
        for alt, dest in enumerate((self.textures, self.shiny)):
            def make(shut):
                pixels = paint(x, y, self.pairs[alt], shut)
                pixels = pixels.reshape(height, 3, width, 3, 3).mean(axis=(1, 3))
                return Image.fromarray(quantize(pixels)).convert('RGBA')
            dest[key] = make(False)
            if blink:
                (self.blink if alt else self.closed)[key] = make(True)

    def vertex(self, joint, p, ink, n, uv):
        if ink in self.paints:
            i = self.paints[ink]
            st = (32*(2+4*(i % 8)), 32*(2+4*(i // 8)))
        else:
            size = np.array(self.textures[self.pages[ink]].size)
            st = tuple(np.rint((np.clip(uv, 0, 1)*(size-1)+.5)*32).astype(int))
        normal = tuple(np.rint(unit(n)*127).astype(int))
        return self.ids[joint], *np.round(p, 6), *st, *normal

    def face(self, joints, pts, ink, normals=None, uv=None):
        if isinstance(joints, str):
            joints = [joints]*len(pts)
        if normals is None:
            p = np.array(pts)
            normals = [unit(np.cross(p[1]-p[0], p[-1]-p[0]))]*len(pts)
        if uv is None:
            assert ink in self.paints
            uv = [(0, 0)]*len(pts)
        v = [self.vertex(j, p, ink, n, t) for j, p, n, t in zip(joints, pts, normals, uv)]
        assert len(v) == len(pts)
        for k in range(1, len(v)-1):
            tri = v[0], v[k], v[k+1]
            if len({p[1:4] for p in tri}) == 3:
                self.tris[self.pages.get(ink, 0)].append(tri)

    def oval(self, joint, center, r, ink, steps=8, rows=4, tilt=None):
        """A closed ellipsoid with its front UV projected over the curvature."""
        turn = np.eye(3) if tilt is None else rotations(*tilt)[0]
        lat = np.linspace(-pi/2, pi/2, rows+1)
        lon = np.linspace(-pi, pi, steps+1)
        last = None
        for a in lat:
            n = np.array([[sin(b)*cos(a), sin(a), cos(b)*cos(a)] for b in lon])
            xyz = (n*r)@turn.T + center
            normals = unit(n/r)@turn.T
            uv = n[:, :2]*[.5, -.5] + .5
            if last is not None:
                for k in range(steps):
                    q = (last[k], last[k+1], (xyz[k+1], normals[k+1], uv[k+1]),
                         (xyz[k], normals[k], uv[k]))
                    pts, ns, st = map(np.array, zip(*q))
                    if cos((lon[k]+lon[k+1])*.5) < 0:
                        st[:, 0] = 0
                    self.face(joint, pts, ink, ns, st)
            last = list(zip(xyz, normals, uv))

    def tube(self, joints, points, radii, ink, steps=6, axis=None, phase=0, flat=False):
        """Join a run of circular or elliptical cross sections around a curve."""
        p = np.asarray(points, dtype=float)
        r = np.array([(v, v) if np.isscalar(v) else v for v in radii], dtype=float)
        if isinstance(joints, str):
            joints = [joints]*len(p)
        assert len(joints) == len(p) == len(r)
        u = None if axis is None else np.array(axis)
        last = None
        for k, (o, width) in enumerate(zip(p, r)):
            a, b = max(0, k-1), min(k+1, len(p)-1)
            d = unit(p[b]-p[a])
            if u is None or abs(d@u) > .98:
                u = np.eye(3)[np.argmin(abs(d))]
            u = unit(u-d*(d@u))
            v = np.cross(d, u)
            grad = (r[b]-r[a])/max(.0001, np.linalg.norm(p[b]-p[a]))
            ring = []
            for j in range(steps+1):
                angle = phase+2*pi*j/steps
                x, y = cos(angle), sin(angle)
                xyz = o + u*width[0]*x + v*width[1]*y
                aspect = width[0]/width[1] if width[1] else 1
                normal = unit(x*u+y*v*aspect-d*(x*x*grad[0]+y*y*grad[1]*aspect))
                if not flat and not np.any(width):
                    normal = d if k else -d
                ring.append((joints[k], xyz, normal, (j/steps, k/(len(p)-1))))
            if last is not None:
                for j in range(steps):
                    color = ink[k-1] if not isinstance(ink, str) else ink
                    q = last[j], last[j+1], ring[j+1], ring[j]
                    bones, pts, normals, uv = zip(*q)
                    if flat:
                        normal = unit(np.sum(normals, axis=0))
                        normals = [normal]*4
                    self.face(bones, pts, color, normals, uv)
            last = ring

    def finish(self):
        for i, bank in enumerate((self.textures, self.shiny)):
            height = 4*((len(self.paints)+7)//8)
            palette = np.zeros((height, 32, 3), dtype=np.uint8)
            for name, slot in self.paints.items():
                x, y = 4*(slot % 8), 4*(slot // 8)
                palette[y:y+4, x:x+4] = quantize(self.pairs[i][name])
            bank[0] = Image.fromarray(palette).convert('RGBA')
        assert set(self.textures) == set(self.tris)
        for k, faces in self.tris.items():
            self.tris[k] = sm.cluster_triangles(faces)
        self.raw = np.array(sorted({v[:4] for faces in self.tris.values() for tri in faces for v in tri}))
        self.used = sorted(set(self.raw[:, 0].astype(int)))
        self.height = np.ptp(self.raw[:, 2])
        self.low = self.raw[:, 2].min()
        return self

    def alternate(self, species, form, alt, key, image):
        if key in self.closed and image.tobytes() == self.closed[key].tobytes():
            return self.blink[key]
        return self.shiny[key]

    def poses(self, clip=0):
        return self.motion(self, clip)


class Motion:
    def __init__(self, rig, role, period=60):
        self.rig, self.role = rig, role
        self.frames = (period, 35, 45, 27, 49, 37, 13)[role]
        self.t = t = np.linspace(0, 1, self.frames, endpoint=bool(role))
        self.phase = 2*pi*t
        self.mats = np.tile(np.eye(4), (self.frames, len(rig.ids), 1, 1))
        self.coil = beat(t, 0, .21, .43)*(role in (1, 2))
        self.strike = beat(t, .25, .53 if role == 2 else .47, .93)*(role in (1, 2))
        self.cast = beat(t, .07, .46, .93)*(role == 5)
        self.hurt = (beat(t, 0, .18, .75)-.14*beat(t, .54, .81, 1))*(role == 3)
        self.drop = ease(t, .18, .83)*(role == 4)
        self.run = self.wave()*(role == 6)

    def wave(self, frequency=1, phase=0):
        return np.sin(frequency*self.phase+phase)-sin(phase)

    def set(self, name, x=0, y=0, z=0, dx=0, dy=0, dz=0, scale=None):
        joint = self.rig.ids[name]
        origin = self.rig.pivots[joint]
        rot = rotations(x, y, z)
        if scale is not None:
            rot = rot*np.stack(np.broadcast_arrays(*scale), axis=-1).reshape(-1, 1, 3)
        self.mats[:, joint, :3, :3] = rot
        delta = np.stack(np.broadcast_arrays(dx, dy, dz), axis=-1)
        self.mats[:, joint, :3, 3] = origin - rot@origin + delta

    def finish(self, lift=0, airborne=False):
        m = self.rig
        for joint, parent in enumerate(m.parents):
            if parent >= 0:
                self.mats[:, joint] = self.mats[:, parent]@self.mats[:, joint]
        joints = m.raw[:, 0].astype(int)
        points = np.c_[m.raw[:, 1:], np.ones(len(joints))]
        low = np.einsum('fvj,vj->fv', self.mats[:, joints, 1, :], points).min(axis=1)
        rise = lift-low
        if airborne:
            rise = np.maximum(.006-low, lift)
            rise += self.drop*(-low-rise)
        self.mats[:, :, 1, 3] += rise[:, None]
        return self.mats[:, :, :3].copy()
