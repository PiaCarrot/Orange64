"""Common geometric primitives and cache-aware rigged mesh encoder."""
from math import sin,cos,tau
from pathlib import Path
from formats.mesh_io import encode

ART = Path(__file__).resolve().parents[2] / 'art'
BODY, HEAD, TAIL, LARM, RARM, LEG_L, LEG_R, FOOT_L, FOOT_R = range(9)

def clamp(x, low=0., high=1.):
    return max(low, min(high, x))

def channels(rgb):
    return rgb >> 16, (rgb >> 8) & 255, rgb & 255

def color(r, g, b):
    return (round(clamp(r,0,255)) << 16) + (round(clamp(g,0,255)) << 8) + round(clamp(b,0,255))

def mix(a, b, t):
    t = clamp(t)
    return color(*(x+(y-x)*t for x,y in zip(channels(a),channels(b))))

def light(rgb, strength):
    # Keep shadows warm and the highlights clear even at five bits per color.
    r,g,b = channels(rgb)
    return color(r*strength, g*strength, b*strength+max(0,1-strength)*21)

# Asset display names are stable across the game and GLB exporter.
CAST=[None,('Youngster',.917),('Fisher',1.104),('Bay girl',1.0),
      ('Traveler',1.054),('North girl',.977)]

class Model:
    def __init__(self):
        self.faces = [[],[],[]]
        self.joint = BODY
        self.material = 0

    def point(self, xyz, rgb, u=0, v=0):
        return (tuple(round(a*2048) for a in xyz) + (self.joint, rgb, round(u*32), round(v*32)))

    def triangle(self, a, b, c):
        if len({p[:3] for p in (a,b,c)}) == 3:
            self.faces[self.material].append((a,b,c))

    def join(self, a, b, closed=True):
        assert len(a)==len(b)
        for i in range(len(a) if closed else len(a)-1):
            j=(i+1)%len(a)
            self.triangle(a[i],a[j],b[i])
            self.triangle(b[i],a[j],b[j])

    def loop(self, x, y, z, rx, rz, rgb, count=8, shift=0, tilt=0, power=1.):
        ring=[]
        for i in range(count):
            angle=i*tau/count+shift
            u,v=sin(angle),cos(angle)
            lit=.88+.125*v-.155*u
            u,v=(abs(t)**power*(1 if t>=0 else -1) for t in (u,v))
            ring.append(self.point((x+rx*u,y+tilt*rz*v,z+rz*v),light(rgb,lit)))
        return ring

    def turn(self, rows, count=8, cap=False, **kw):
        rings = [self.loop(*r,count=count,**kw) for r in rows]
        for a,b in zip(rings,rings[1:]):
            self.join(a,b)
        if cap:
            for ring in (rings[0],rings[-1]):
                for i in range(1,count-1): self.triangle(ring[0],ring[i],ring[i+1])
        return rings

    def round(self,x,y,z,w,h,d,rgb,count=6,**kw):
        self.turn([(x,y-h,z,0,0,light(rgb,.55)),
                   (x,y-h*.25,z,w,d,light(rgb,.88)),
                   (x,y+h*.53,z,w*.88,d*.88,light(rgb,1.12)),
                   (x,y+h,z,0,0,light(rgb,1.28))], count, **kw)

    def patch(self, pts, col):
        p=[self.point(v,col) for v in pts]
        for i in range(1,len(p)-1): self.triangle(p[0],p[i],p[i+1])

    def compile(self):
        # Each batch can DMA into the full RSP vertex cache at once.
        data=bytearray()
        for material,triangles in enumerate(self.faces):
            ids={}
            idx=[]
            def emit():
                if not idx:return
                data.extend(encode(idx,ids,material))
                while len(data)%8:data.append(0)
                ids.clear()
                idx.clear()
            # A rigid mesh must use one transform path across a shared edge.
            # Mixing ponytail and head in one cache load formerly rounded the
            # last lock on the CPU while its neighbour stayed on the RSP.
            rigid=all(a[3]==b[3]==c[3] and a[3]<32 for a,b,c in triangles)
            joint=None
            for tri in triangles:
                if rigid and tri[0][3]!=joint:
                    emit()
                    joint=tri[0][3]
                # Leave at least 16 DMEM slots free for 288 strip indices.
                if len(set(tri)-ids.keys())+len(ids)>54 or len(idx)==96:emit()
                idx.append(tuple(ids.setdefault(p,len(ids)) for p in tri))
            emit()
        data.extend(bytes(8))
        return data
