"""Build Danny's Sea Ruby Badge for Orange's right hand."""
import argparse
from math import cos, sin, tau
import numpy as np

from characters.cast import Model, light
from coral_eye import reach
from formats.mesh_io import mesh_batches
import rig


OUT = rig.BASE / 'art/sea_ruby.mesh'


def sculpt():
    shell = Model()
    shell.joint = rig.JOINT['Hand.R']

    def point(x, y, z, rgb):
        return shell.point((x, y, z), rgb)

    def fan(hub, rim):
        for i, vertex in enumerate(rim):
            shell.triangle(hub, rim[i-1], vertex)

    # Each alternating high point is the crest of a rib. The rolled
    # edge wraps all the way around the scalloped, asymmetric silhouette.
    profile = [(-60, 25), (-56, 30), (-48, 31), (-39, 41), (-29, 43),
               (-17, 38), (-7, 39), (4, 43), (16, 41), (26, 33), (34, 33),
               (43, 24), (55, 19), (61, 10), (59, 6), (52, 4), (55, -3),
               (40, -11), (38, -20), (21, -27), (7, -38), (-7, -43),
               (-18, -41), (-30, -32), (-42, -13), (-52, 6)]
    trough = {2, 6, 10, 12, 15, 17, 19}
    ridge = {0, 4, 8, 11, 13, 16, 18}
    front = []
    outer = []
    back = []
    for i, (x, y) in enumerate(profile):
        crease = i in trough
        high = i in ridge
        color = 0xc58b66 if crease else 0xfff6c5 if high else 0xe5bb8c
        outer.append(point(x, y, 0, 0xb47e58 if i < 15 else 0x955437))
        back.append(point(.91*x, .90*y, -5, 0x8a4e34))
        front.append(point(.956*x, .941*y, 4 if crease else 10 if high else 7, color))
    fan(point(-6, -17, -9, 0xbb7650), back)
    shell.join(back, outer)
    shell.join(outer, front)
    hub = point(-8, -23, 15, 0xffe3a2)
    fan(hub, front)
    # Fluted shell ridges narrow toward the hinge. Keep their edges
    # visible behind the red enamel even at small screen sizes.
    for i in (2, 6, 10, 12, 15, 17):
        x, y = profile[i]
        x *= .91
        y *= .91
        shell.triangle(point(x-1, y, 6, 0x9e644c), point(x+1, y, 6, 0xc5875d),
                       point(-8, -23, 17, 0x8d472f))
    outline = [(-29, 6), (-16, -8), (-12, -7), (-9, 16), (-4, -7),
               (0, -9), (12, 8), (6, -12), (20, -10), (1, -24),
               (-6, -28), (-14, -27), (-21, -20)]
    edge = [point(x, y, 16, 0x681d29) for x, y in outline]
    inset = [point(x*.81-1.55, y*.85-2.45, 19, 0xff3647 if y > -19 else 0xca1027)
             for x, y in outline]
    shell.join(edge, inset)
    fan(point(-8, -17, 20, 0xd91931), inset)
    # A green cabochon with a dark bezel, a small facet and a specular dot.
    def oval(size, height, low, high):
        return [point(-8+size*cos(tau*i/10), -17+size*sin(tau*i/10),
                      height, high if i < 5 else low) for i in range(10)]
    bezel = oval(9.3, 21, 0x39182d, 0x471c2b)
    stone = oval(7.2, 23, 0x07503d, 0x25b761)
    shell.join(bezel, stone)
    fan(point(-9, -16, 27, 0x43d576), stone)
    shell.patch([(-13, -16, 27), (-12, -13, 27), (-8, -12, 27),
                 (-10, -15, 28)], 0xcbffcf)

    # Three fingertips follow the hand transform around the rim so the
    # thumb clears the jewel all the way through the return to idle.
    def grip(path, sizes):
        last = None
        for i, anchor in enumerate(path):
            tangent = np.subtract(path[min(len(path)-1, i+1)], path[max(0, i-1)])
            tangent = tangent / np.linalg.norm(tangent)
            side = np.cross(tangent, [1, 0, 0])
            side /= np.linalg.norm(side)
            normal = np.cross(tangent, side)
            loop = []
            for k in range(5):
                n = normal*cos(tau*k/5) + side*sin(tau*k/5)
                loop.append(shell.point(anchor + n*sizes[i],
                                        light(0xffcd9e, .86+n@[-.072, .18, .15])))
            if last:
                shell.join(last, loop)
            last = loop
        fan(shell.point(path[-1], 0xffdfb2), last)
    grip([(-9, 9, -36), (-12, 36, -12), (-11, 43, 6), (-10, 33, 14)], (10, 9, 9, 6))
    grip([(-23, 2, -36), (-43, 27, -12), (-46, 33, 6), (-44, 23, 14)], (10, 9, 8, 5))
    grip([(7, -22, -34), (26, -31, -13), (34, -28, 5), (35, -16, 15)], (14, 12, 10, 7))
    return shell


def bake():
    _, center, rotation = reach()
    model = sculpt()

    def wrist(vertex):
        local = np.asarray(vertex[:3])/2048 + (0, 7, 32)
        p = center + rotation.T @ (local * .00222)
        return tuple(round(v*2048) for v in p) + vertex[3:]
    model.faces[0] = [tuple(map(wrist, triangle)) for triangle in model.faces[0]]
    binary = model.compile()
    triangles = mesh_batches(binary)[0]
    assert len(triangles) == len(model.faces[0])
    assert all(v[3] == rig.JOINT['Hand.R'] for tri in triangles for v in tri)
    return binary


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    mesh = bake()
    if args.check:
        assert OUT.read_bytes() == mesh
    else:
        OUT.write_bytes(mesh)
    print(OUT.name, len(mesh), 'bytes')
