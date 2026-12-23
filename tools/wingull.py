"""Prepare the supplied Battle Revolution Wingull for the roof departure."""
import io
import math
import xml.etree.ElementTree as ET
from collections import Counter, defaultdict
from zipfile import ZipFile

import numpy as np
from PIL import Image


ARCHIVE = 'Wii - Pokemon Battle Revolution - Pokemon (3rd Generation) - #0278 Wingull.zip'


def geometry(node):
    """Weld each COLLADA part in first face order, preserving its source UVs."""
    def array(source):
        stride = int(source.find('technique_common/accessor').get('stride'))
        return np.fromstring(source.find('float_array').text, sep=' ').reshape(-1,stride)
    v,n,t = map(array,node.findall('mesh/source'))
    triples = np.fromstring(node.find('mesh/triangles/p').text,dtype=int,sep=' ')
    points,indices = [],{}
    def index(a,b,c):
        key = tuple(v[a].round(4))
        if key not in indices:
            indices[key] = len(points)
            points.append((v[a],n[b],t[c]))
        return indices[key]
    faces = [tuple(index(*corner) for corner in tri) for tri in triples.reshape(-1,3,3)]
    return points,faces


def pivots(root):
    result = {}
    def visit(node, parent):
        block = node.find('matrix')
        if block is None:
            return
        world = parent @ np.fromstring(block.text,sep=' ').reshape(4,4)
        result[node.get('sid')] = world[:3,3]
        for child in node.findall('node'):
            visit(child,world)
    visit(root.find('library_visual_scenes/visual_scene/node'),np.eye(4))
    return result


# Artist-directed edge collapses for camome.dae. Numbers are local welded
# vertex IDs. Each row retains its first source vertex. Mirror the left side
# after reduction so the shoulder, stripe and forked tips line up on both.
BODY = [
    (6,0), (2,51), (7,1), (5,3), (8,174), (12,10), (19,14), (25,23),
    (26,24), (58,29), (59,31), (34,33), (41,42), (43,44), (180,52),
    (132,61,129), (135,68,137),
    # One cross section at the wrist in place of five bevel loops.
    (128,119,120,121,122,123,124,125,126,127,131,160,161,162,163),
    (164,130,159), (166,134,136,138,156,157,158,165,167), (168,133,155),
    (154,141,152), (146,144,148), (153,139,151), (145,143,147),
]
STRIPE = [(30,16,28), (31,18,29), (22,20,24), (23,21,25)]
TAIL = [(1,0,8), (25,2,7), (26,10,15), (27,12,16), (28,17,21), (29,19,22)]
BEAK = [
    (21,20,49,51,53), (0,2), (23,1,4,6), (3,5),
    (19,14,15,16,17,18,50,52,54,55,56,67), (57,24,25,58,59,61,64,65,66),
    (46,48),
]
FEET = [(6,4,5,7,8,9), (1,3,14), (10,11), (33,0,2,32), (35,12,13,34)]


def rotate(axis, degrees, center):
    sine,cosine = math.sin(math.radians(degrees)),math.cos(math.radians(degrees))
    i,j = (axis+1)%3,(axis+2)%3
    result = np.eye(4)
    result[i,i] = result[j,j] = cosine
    result[i,j],result[j,i] = -sine,sine
    result[:3,3] = center-result[:3,:3]@center
    return result


def ease(t):
    t = min(1,max(0,t))
    return t*t*(3-2*t)


class Wingull:
    species = 278
    name = 'wingull'
    fire = None
    actions = ()
    channels = {}
    closed = {}
    mirror = set()
    used = range(8)

    def __init__(self, path):
        with ZipFile(path) as archive:
            root = ET.fromstring(archive.read('camome.dae'))
            for el in root.iter():
                el.tag = el.tag.rsplit('}',1)[-1]
            self.joints = pivots(root)
            def page(filename):
                return Image.open(io.BytesIO(archive.read(filename))).convert('RGBA')
            eye = page('Texture_6_I8.png').crop((0,0,64,64)).getchannel('R')
            # Keep the blue band visible at two to three pixels across,
            # where filtering would wash it out against the white feathers.
            band = page('Texture_2_RGB565.png').resize((16,4))
            r,g,b,a = band.split()
            band = Image.merge('RGBA',(r.point(lambda x:1.3*x-75),
                                       g.point(lambda x:1.4*x-100),b,a))
            self.textures = {
                2:band,
                3:page('Texture_3_RGB565.png').resize((16,16)),
                5:page('Texture_5_RGB565.png'),
                6:eye.resize((16,16)).convert('RGBA'),
            }
        parts = root.findall('library_geometries/geometry')
        self.tris = defaultdict(list)
        mouth = {}
        # The beak stays closed. Skip the two inner mouth parts and tongue.
        for part,slot,rows,expected in [(0,-1,BODY,187),(2,2,STRIPE,32),(3,2,TAIL,30),
                                        (4,3,BEAK,68),(7,5,FEET,40),(8,6,[],14)]:
            points,faces = geometry(parts[part])
            if len(points)!=expected:
                raise ValueError('Expected the supplied Battle Revolution camome.dae')
            if part==0:
                # Weld the closed beak directly to the face. The original
                # uses a small overlap for movement of the upper/lower jaw.
                mouth = {k:points[i][0] for k,i in [(22,21),(0,22),(21,170),(47,25),(45,26)]}
            if part==4:
                for k,position in mouth.items():
                    points[k] = position,*points[k][1:]
            collapse = {v:row[0] for row in rows for v in row}
            seen = set()
            for face in faces:
                if part!=3 and any(points[i][0][0]<-.0001 for i in face):
                    continue
                tri = tuple(collapse.get(i,i) for i in face)
                key = tuple(sorted(tri))
                if len(set(tri))<3 or key in seen:
                    continue
                if part==3:
                    # Keep only one surface of each double-sided feather.
                    a,b,c = (points[i][0] for i in tri)
                    if np.cross(b-a,c-a)[1]>=0:
                        continue
                seen.add(key)
                for sign in ((1,) if part==3 else (1,-1)):
                    order = tri if sign>0 else tri[::-1]
                    self.tris[slot].append(tuple(self.vertex(part,slot,points[i],sign) for i in order))
        # The wing stripes, eyes and beak must share positions *and* joints
        # with the adjoining white geometry or a moving seam will appear.
        edges = Counter()
        for faces in self.tris.values():
            for tri in faces:
                if tri[0][0]==5:  # flat tail feathers
                    continue
                for a,b in zip(tri,tri[1:]+tri[:1]):
                    edges[tuple(sorted((a[:4],b[:4])))] += 1
        if len(edges)!=309 or any(n!=2 for n in edges.values()):
            raise ValueError('Unexpected Wingull topology after edge collapse')
        self.flight_span = 2*max(v[1] for tri in self.tris[-1] for v in tri)

    def vertex(self, part, slot, point, sign):
        (x,y,z),(a,b,c),(u,v) = point
        if abs(x)<.0001:
            x = a = 0
        joint = 0
        if part in (0,2) and x>1:
            joint = (1 if sign>0 else 3) + int(x>4.4)
        elif part==3:
            joint = 5
            # Three thin tail feathers share the stripe material.
            a,b,c = 0,1,0
        elif part==7:
            joint = 6 if sign>0 else 7
        if slot in (-1,5):
            s = t = 0
        else:
            if part==8:
                # Enlarge the open eye stroke within its original panel.
                u = .5+(u-.5)*.46
                v = 1-(1-v)*352/64
            elif part==2:
                u = .1 if x<4.4 else .9
            w,h = self.textures[slot].size
            s,t = round(u*w*32),round((1-v)*h*32)
        normal = tuple(round(127*n) for n in (a*sign,b,c))
        return joint,x*sign,y,z,s,t,*normal

    def poses(self, clip=0):
        # The archive has a bind skeleton and no animation clips. Animate
        # the original pivots here, sampled every other 60 Hz game tick.
        p = self.joints
        frames = []
        for f in range(55):
            opened = ease(f/4)
            flap = 1-ease((f-17)/6)+ease((f-33)/6)
            phase = (f-1)*math.pi/4
            lift = flap*math.sin(phase)
            flex = flap*math.sin(phase-.64)
            body = rotate(0,-opened*(3+2*lift+6*ease((f-37)/10)),p['kosi'])
            body[1,3] -= .08*opened*lift
            pose = [body]
            for side,sign in [('l',1),('r',-1)]:
                root,wrist = p[side+'hane1'],p[side+'hane4']
                sweep = (1-opened)*76 + opened*(5-4*lift)
                inner = rotate(1,sign*sweep,root) @ rotate(2,sign*opened*(9+37*lift),root)
                outer = rotate(1,sign*((1-opened)*-81+opened*(10-7*flex)),wrist)
                outer = outer @ rotate(2,sign*opened*(-2+60*flex),wrist)
                if opened<1:
                    # Tuck extensions and roll the feathers beside the body.
                    for matrix,pivot,reach in [(inner,root,.78),(outer,wrist,.56)]:
                        fold = rotate(0,57*(1-opened),pivot)
                        fold[0,0] = reach+(1-reach)*opened
                        fold[0,3] = pivot[0]*(1-fold[0,0])
                        matrix[:] = matrix @ fold
                outer[:3,3] += inner[:3,:3]@wrist+inner[:3,3]-wrist
                pose.extend((body@inner,body@outer))
            pose.append(body@rotate(0,opened*(2-6*flex),p['o1']))
            for leg in ('lleg','rleg'):
                pose.append(body@rotate(0,113*ease((f-2)/6),p[leg]))
            frames.append(np.array(pose)[:,:3])
        return np.array(frames)
