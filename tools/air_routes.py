"""Bake a compact, streaming view of the outdoor groups for the Fly camera.

The ground is sampled from the cartridge CI8 horizon pages, not the GBC
block editor. One 16-unit square has 25 shared heights, a 32x32 tile, and
up to twelve tree groups, palms and buildings. No underwater cave map or
off-screen frame buffer is loaded for this view.
"""
import argparse
import math
from collections import defaultdict
from functools import lru_cache
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[1]
FS = ROOT/'filesystem'
SIDE = 16
W, H = 20, 45
X0, Z0 = -64, -480
PAGE = 1152
PROPS = 12
# Match sky_offset. The south part of Tangelo's column is displaced by
# one source block. The two coasts meet through the open sea.
# district, origin in its field, far edge, translation to flying coordinates
GROUPS = (
    (0,48,0,112,112,0,0), (0,0,112,132,212,0,0), (0,132,120,228,216,0,0),
    (1,32,116,112,196,-64,-120), (1,68,8,112,116,-64,-116),
    (1,112,36,192,116,-64,-116), (2,76,64,156,144,-62,-254),
    (3,56,28,96,68,-58,-394), (3,96,8,168,76,-58,-394),
    (3,96,76,148,204,-58,-394), (4,84,76,144,136,-10,-522),
)


def field(x, z):
    for d, l, t, r, b, u, v in GROUPS:
        if l+u <= x < r+u and t+v <= z < b+v:
            return d, x-u, z-v
    return -1, 0, 0


def forest_edges():
    """Grow outside the same land borders the walkers see at ground level."""
    text = (ROOT/'src/border.inc').read_text(encoding='utf-8')
    segments = re.findall(
        r'\{DIST_([A-Z]+),(\d+),(\d+),(\d+),(-?\d+),(-?\d+)\}', text)
    districts = ('VALENCIA', 'TANGELO', 'JUNGLE', 'MIKAN', 'THICKET')
    assert segments and set(s[0] for s in segments) == set(districts[1:])
    ridge = {}
    for name, *spec in segments:
        d = districts.index(name)
        x,z,length,nx,nz = map(int, spec)
        ox,oz = next(g[-2:] for g in GROUPS if g[0] == d)
        # The entire northern apron of Tangelo shares Route 51's grid.
        if d == 1:
            oz = -116
        for t in range(-14, length+14):
            u = x+ox+(t if nz else 0)
            v = z+oz+(t if nx else 0)
            width = 15.6 + 2.8*math.cos(.12*u+.06*v) + 3.2*math.sin(.29*v-.22*u)
            if d == 1 and nz>0:
                width *= .61
            end = max(0, -t, t-length)
            for j in range(24):
                # Negative normals include the previous integer cell.
                i,k = u+(j+(nx<0))*nx, v+(j+(nz<0))*nz
                extent = width - math.hypot(end, j)
                if extent<=0 or field(i+.5,k+.5)[0] >= 0:
                    continue
                level = max(0., min(extent, j+1.0))
                height = int(5+level*(4.1+1.15*math.sin(i*.22+k*.25)))
                ridge[i,k] = max(height, ridge.get((i,k),0))
    return ridge


def rgb(c):
    return c >> 11, (c >> 6) & 31, (c >> 1) & 31


def generate():
    shores = (FS/'shores.bin').read_bytes()
    coast = (FS/'horizon.ci8').read_bytes()
    roots = (FS/'scenery.bin').read_bytes()
    assert shores[:4] == b'IWS1' and roots[:4] == b'IWO2'
    palettes, pages, bases, tables = [], [], [], []
    for d in range(5):
        meta, size, _, start = struct.unpack_from('>4I', shores, 16+16*d)
        palettes.append([rgb(c) for c in struct.unpack_from('>256H', shores, meta)])
        pages.append(struct.unpack_from('>783H', shores, meta+512))
        bases.append((coast if not d else shores, start))
        tables.append(meta+2080)

    @lru_cache(maxsize=None)
    def tone(r, g, b):
        return min(range(1,256), key=lambda i:
                   sum((a-c)**2 for a,c in zip(palettes[0][i], (r,g,b))))

    colors = [bytes([0]+[tone(*c) for c in palette[1:]]) for palette in palettes]
    lime = [tone(10+i,19+i,6+i) for i in range(5)]
    woods = [tone(4+i,13+i,5+i) for i in range(5)]
    sand = [tone(26+i,22+i,13+i) for i in range(5)]
    ridges = forest_edges()
    shadows = {}
    def pixel(x,z):
        noise = (int(x*13.1)^int(z*29.1)) % 5
        # A hidden shelf behind the hangar and a clearing within the
        # jungle canopy. Their entrances are below a safe glide height.
        cove = (x-12)**2+(z-119)**2
        grove = (x-27)**2+(z+141)**2
        if cove < 78+math.sin(.9*x+.56*z)*6:
            return sand[noise]
        if grove < 61:
            return lime[noise]
        d, a, b = field(x,z)
        if d>=0:
            p = pages[d][int(a//8)+int(b//8)*29]
            if p:
                data, start = bases[d]
                idx = start+(p-1)*1024+int(a%8*3.75+1)+32*int(b%8*3.75+.5)
                color = colors[d][data[idx]]
                # Dappled shade belongs to the atlas, so it cannot pop
                # or float above a slope when a tree drops a detail level.
                shade = shadows.get((int(2*x),int(2*z)))
                if shade and color:
                    r,g,b = palettes[0][color]
                    return tone(r*shade//16, g*shade//16, (b*shade+4)//16)
                return color
        level = ridges.get((math.floor(x),math.floor(z)))
        if level:
            return (woods if level>10 else lime)[noise]
        return 0

    def ground(d,x,z):
        u, v = min(227,max(0,int(x))),min(215,max(0,int(z)))
        table = tables[d]
        idx, = struct.unpack_from('>H', shores, table+2*((u>>3)+(v>>3)*30))
        cell = idx+((u>>1)&3)+2*(v&6)
        y, value = struct.unpack_from('>hB', shores, table+1680+4*cell)
        return y/128, value

    @lru_cache(maxsize=None)
    def elevation(x,z):
        if (x-12)**2+(z-119)**2 < 80:
            return 9,246
        d,a,b = field(x,z)
        if d<0:
            h = ridges.get((x,z), 0)
            return (h,218) if h else (2,211)
        y, value = ground(d,a,b)
        return min(255,max(2,round(y*12))),value

    def project(d,x,z):
        for group,l,t,r,b,u,v in GROUPS:
            if group==d and l<=x<r and t<=z<b:
                return x+u,z+v
        return None
    props = defaultdict(list)
    def insert(d,x,z,kind,w=0,h=0):
        pt = project(d,x,z)
        if pt is None:
            return
        a,b = pt
        if kind<4 and ((a-27)**2+(b+141)**2 < 56 or (a-12)**2+(b-119)**2 < 64):
            return
        i,j = int((a-X0)//SIDE), int((b-Z0)//SIDE)
        assert 0<=i<W and 0<=j<H
        y = min(255,max(2,round(ground(d,x,z)[0]*12)))
        props[j*W+i].append((round((a-X0-i*SIDE)*8),round((b-Z0-j*SIDE)*8),y,kind,w,h))

    for d in range(5):
        start, = struct.unpack_from('>I',roots,8+4*d)
        _, n, trees, palms = struct.unpack_from('>4I',roots,start)
        for at, count, kind in [(800,trees,1),(2848,palms,2)]:
            for i in range(count):
                x,z = struct.unpack_from('>BB',roots,start+at+i*4)
                insert(d,x+.5,z+.5,kind,((x*37)^(z*51))&255)
        for i in range(n):
            x,z,kind = struct.unpack_from('>BBB',roots,start+4768+i*6)
            if kind==2 and ((x^z)&3)==0:
                insert(d,x+.5,z+.5,0)
    # Reuse the exact footprint for every building with a 3D roof.
    text = (ROOT/'src/shore_data.inc').read_text(encoding='utf-8')
    world = (ROOT/'src/world.h').read_text(encoding='utf-8')
    names = re.findall(r'([A-Z_]+)_STYLE',world[world.index("enum { HOME_STYLE"):].split("};",1)[0])
    assert len(names)==len(set(names)) and names[-1]=='CISSY'
    styles = {name: 4+i for i,name in enumerate(names)}
    buildings = 0
    for d in range(5):
        source = (ROOT/'src/world.c').read_text(encoding='utf-8') if not d else text
        name = 'island_homes' if not d else f'coast_homes_{d}'
        contents = source.split('Building '+name+'[',1)[1].split('};',1)[0]
        for west,x,z,w,h,style in re.findall(
                r'\{(WEST\+)?(\d+),(\d+),(\d+),(\d+),\d+,([A-Z_]+)_STYLE\}', contents):
            x,z,w,h = map(int,(x,z,w,h))
            insert(d,x+bool(west)*48+w/2,z+h/2,styles[style],w,h)
            buildings+=1
    assert buildings>=29

    # Vary the silhouettes outside the field without baking a large
    # additional tree list. Keep both hidden landing circles clear.
    for (x,z), h in sorted(ridges.items()):
        if h<11 or (x-27)**2 + (z+141)**2<61:
            continue
        seed = (x//5*21757 ^ z//5*37397) & 0xffffffff
        if x%5!=1+seed%3 or z%5!=1+(seed>>3)%3:
            continue
        i,j = (x-X0)//SIDE,(z-Z0)//SIDE
        if 0<=i<W and 0<=j<H:
            props[j*W+i].append((8*(x%16)+4,8*(z%16)+4,h,1,seed&255,0))
    for x,z in [(6,115),(18,116),(5,119),(19,120)]:
        i,j=(x-X0)//SIDE,(z-Z0)//SIDE
        props[j*W+i].append((8*(x%16),8*(z%16),9,2,(x*23+z)&255,0))
    for key, local in props.items():
        for a,b,_,kind,w,_ in sorted(local, key=lambda p:(-p[3],p[4]))[:PROPS]:
            if kind not in (1,2):
                continue
            x = 2*(X0 + key%W*SIDE)+a//4-1
            z = 2*(Z0 + key//W*SIDE)+b//4+1
            radius = 5 if kind==1 else 4
            for u in range(-radius,radius+1):
                for v in range(-radius,radius+1):
                    d2 = u*u+v*v
                    if d2<radius*radius:
                        point = (x+u,z+v)
                        shadow = 10 + d2*6//(radius*radius)
                        shadows[point] = min(shadow,shadows.get(point,16))

    index = [0]*(W*H)
    raw = bytearray()
    seen = 0
    for j in range(H):
        for i in range(W):
            idx = j*W+i
            x,z = X0+i*SIDE,Z0+j*SIDE
            texels = bytes(pixel(x+(u+.5)/2,z+(v+.5)/2) for v in range(32) for u in range(32))
            group = sorted(props[idx], key=lambda p:(-p[3],p[4]))[:PROPS]
            if not any(texels) and not group:
                continue
            # A duplicated edge sample has the same height on both pages.
            verts = [elevation(x+4*a,z+4*b) for b in range(5) for a in range(5)]
            body = bytes(h for h,v in verts)+bytes(v for h,v in verts)+bytes([len(group)])+bytes(5)
            body += b''.join(bytes(p) for p in group)+bytes(6*(PROPS-len(group)))
            seen += sum(p[3]>=4 for p in group)
            assert len(body)==128
            index[idx] = len(raw)//PAGE+1
            raw.extend(texels+body)
    assert seen==buildings
    header = struct.pack('>4sHHII900H',b'IWF2',W,H,len(raw)//PAGE,PAGE,*index)
    meta, = struct.unpack_from('>I', shores, 16)
    return header+bytes(-len(header)%16)+shores[meta:meta+512]+raw


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    path=FS/'routes.bin'
    data=generate()
    if args.check:
        assert data==path.read_bytes(), 'Fly atlas is stale'
    else:
        path.write_bytes(data)
    print(f'Fly atlas covers 12 maps, {(len(data)-2336)//PAGE} streaming pages, {len(data):,} bytes')
