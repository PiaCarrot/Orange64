"""Line-of-sight data at ungated coast crossings.

Only pack elevations and prop roots. Reuse each shore's CI8 horizon pages.
"""
from pathlib import Path
import re
import struct
import sys
if __package__:
    from . import field_packets
    from .world import east_views
    from .map_editor.shore_archive import directory
else:
    from world import east_views
    import field_packets
    from map_editor.shore_archive import directory

ROOT = Path(__file__).resolve().parents[1]
DFS = ROOT / 'filesystem'
COLS, ROWS = 29, 27
TILES = COLS * ROWS
ROOTS = 512
FRINGE = 192
FRINGE_BYTES = (ROWS + 1) * 2 + 8 + FRINGE * 4
HEADER = 16
INDEX = (TILES + 1) * 2 + (ROWS + 1) * 2 + 8 + ROOTS * 4
assert INDEX % 16 == 0


def portion(land, scenery, district, codec):
    meta, size = struct.unpack_from('>II', land, 16 + district * 16)
    grid = struct.unpack_from('>783H', land, meta + 512)
    assert max(grid) <= TILES
    base = meta + 2080

    def vertex(x, z):
        at = base + 2 * ((x >> 3) + (z >> 3) * 30)
        index, = struct.unpack_from('>H', land, at)
        i = index + ((x >> 1) & 3) + 2 * (z & 6)
        off = base + 1680 + 4 * i
        assert off + 4 <= meta + size
        return land[off:off+4]

    def height(x, z):
        return struct.unpack_from('>h', vertex(x, z))[0]

    # The original window ends before the outer ring of canopy. Keep
    # these roots separate so a 4 MiB cartridge still reads one index.
    def reaches(x, z):
        return (x >= 40 and z >= 40) if district else (x <= 132 and z < 128)

    index = bytearray(INDEX)
    pages = bytearray(max(grid) * codec.stride)
    for i, page in enumerate(grid):
        if not page:
            continue
        u, v = i % COLS * 8, i // COLS * 8
        if not district and not reaches(u, v):
            continue
        struct.pack_into('>H', index, 2*i, page)
        start = codec.stride * (page - 1)
        points = b''.join(vertex(x, z)
            for z in range(v, v + 9, 2) for x in range(u, u + 9, 2))
        pages[start:start+codec.stride] = codec.packet(points)

    # The northern approach only exposes a prefix of Valencia's pages.
    # Preserve original texture numbers for both near and far lookups.
    last = max(struct.unpack_from(f'>{TILES}H', index))
    del pages[last*codec.stride:]
    pages += bytes(-len(pages)%16)

    offset, = struct.unpack_from('>I', scenery, 8 + district * 4)
    n, props, trees, palms = struct.unpack_from('>4I', scenery, offset)
    assert n == district
    roots = []
    for start, count, kind in [(800, trees, 1), (2848, palms, 2)]:
        for j in range(count):
            x, z = struct.unpack_from('>BB', scenery, offset+start+4*j)
            if not district and not reaches(x, z):
                continue
            # Ground at the actual half-unit root, on the source diagonal.
            u, v = x & ~1, z & ~1
            a, b = (x-u+.5)/2, (z-v+.5)/2
            h = (height(u, v)*(1-max(a,b)) + height(u+2, v+2)*min(a,b)
                 + height(u+2, v)*max(0, a-b) + height(u, v+2)*max(0,b-a))
            # Q4.4 roots cover high tree stands across the channel and
            # fit the existing four-byte record, within 1/32 of a unit.
            roots.append((x, z, kind, round(h/8)))
    for j in range(props):
        x, z, kind = struct.unpack_from('>BBB', scenery, offset+5072+6*j)
        if kind == 2 and (district or reaches(x, z)):
            roots.append((x, z, 0, 0))
    if district:
        # Outer beach houses, the market, the centre and the west cave.
        for x,z,kind in [(89,126,3),(85,142,3),(65,141,4),(69,177,4),
                          (61,124,5),(73,140,6),(42,126,7)]:
            roots.append((x,z,kind,round(height(x+3,z+2)/8)))
    roots.sort(key=lambda p: (p[1], p[0]))
    fringe = bytearray(FRINGE_BYTES)
    if district:
        far = [(x,z,k,y) for x,z,k,y in roots if k < 3 and not reaches(x,z)]
        roots = [(x,z,k,y) for x,z,k,y in roots if k >= 3 or reaches(x,z)]
        assert len(far) <= FRINGE, len(far)
        for row in range(ROWS+1):
            struct.pack_into('>H', fringe, 2*row, sum(z < row*8 for _,z,_,_ in far))
        for i,(x,z,k,y) in enumerate(far):
            struct.pack_into('>4B', fringe, FRINGE_BYTES-FRINGE*4+i*4, x,z,k,max(0,y))
    assert len(roots) <= ROOTS, len(roots)
    for row in range(ROWS+1):
        struct.pack_into('>H', index, 2*(TILES+1+row), sum(z < row*8 for _,z,_,_ in roots))
    for i, (x,z,kind,h) in enumerate(roots):
        assert 0 <= h < 256
        struct.pack_into('>4B', index, INDEX-ROOTS*4+i*4, x,z,kind,h)
    # Keep these tests paired with peer_crown in src/intercoast.inc.
    # Each side shares the field tree array with its neighbor at runtime.
    def visible_tree(x, z):
        return (x >= 84 and z >= 88) if district else (
            x <= 112 and z < 100 and (x < 76 or z < 28))
    borrowed = sum(k == 1 and visible_tree(x, z) for x, z, k, _ in roots)
    return index + pages, trees, borrowed, fringe


# Optional sector lists for the Expansion Pak. Keep the original two
# indexes and their offsets unchanged for the single-window renderer.
EDGE_ROOTS = 2048
EDGE_BANK = (TILES + 1) * 2 + EDGE_ROOTS * 4


def grids():
    """Unpack the same tile/ground pair dictionary used by the cartridge."""
    data = (ROOT/'build/tile_rows.inc').read_text()
    stream = data.split('shore_rows[]={')[1].split('};')[0]
    items = iter(bytes(int(i) for i in re.findall(r'\d+', stream)))
    for _ in range(2):
        objects, ground = list(range(128)), list(range(128))
        for _ in range(next(items)):
            objects.append(next(items))
            ground.append(next(items))
        row = bytearray(b' ' * 228)
        top, floor = [], []
        for _ in range(216):
            while n := next(items):
                x, value = next(items), next(items)
                assert x+n <= len(row)
                row[x:x+n] = bytes([value]) * n
            top.append(''.join(chr(objects[i]) for i in row))
            floor.append(''.join(chr(ground[i]) for i in row))
        yield top, floor


def block_map(district):
    source = (ROOT/'src'/('shore_data.inc' if district else 'maps.h')).read_text()
    blocks = [[255] * 57 for _ in range(54)]
    maps = [('blocks_tangelo',32,116,80,80), ('blocks_route50',68,8,44,108),
            ('blocks_route51',112,36,80,80)] if district else [('blocks',48,0,180,216)]
    for name,x,z,w,d in maps:
        values = source.split(name+'[')[1].split('};')[0]
        ids = [int(i,16) for i in re.findall(r'0x[0-9a-fA-F]+', values)]
        assert len(ids)==w*d//16
        for j in range(d//4):
            blocks[z//4+j][x//4:(x+w)//4] = ids[j*w//4:(j+1)*w//4]
    return blocks


def edges(district, top, floor):
    # Native bracken, coastal rock and shelf meshes are built just once
    # per visible sector. 0x8000 asks the local renderer to also scan for
    # its own walls and other scenery with no distant copy.
    blocks = block_map(district)
    around = [(0,-1),(1,0),(0,1),(-1,0)]
    def at(grid, x, z):
        return grid[z][x] if 0 <= x < 228 and 0 <= z < 216 else ' '

    def fern(x,z):
        nx = nz = 0
        for u,v in around:
            if at(top,x+u,z+v) not in 'WKP# H':
                nx += u
                nz += v
        h = ((x-48)*317179+z*1203191) & 0xffffffff
        h = ((h ^ (h>>11))*2654435769) & 0xffffffff
        h ^= h>>16
        if ((nx or nz) and ((x+z)%2 or h&7 < 2)) or x%4 == z%4 == 1:
            return (x,z,0,(nx+1)+3*(nz+1))



    page = bytearray(EDGE_BANK)
    roots = []
    for i in range(TILES):
        x0,z0 = i%COLS*8,i//COLS*8
        start = len(roots)
        if not district and x0 < 56 and 128 <= z0 <= 184:
            start |= 0x8000
        for z in range(z0,z0+8):
            for x in range(x0,min(x0+8,228)):
                if at(top,x,z) in 'WK' and (fan := fern(x,z)):
                    roots.append(fan)
                if (x|z)&1 or at(floor,x,z) != '#':
                    continue
                kind = blocks[z//4][x//4]
                # The two coastal walks use the relief grid for the
                # whole cliff. Keep the holds on the HM face and the
                # loose boulders at sea level, including across banks.
                if district and (x,z)==(156,50):
                    roots.append((x,z,2,0))
                elif district and (148<=x<184 and 36<=z<76 or 76<=x<112 and 8<=z<116) and (
                        kind not in (0x9b,0x61) or x>=152 and z<44):
                    continue
                elif kind == 0x61:
                    if district or not ((x|z)&2):
                        roots.append((x,z,1,0))
                elif district:
                    # Exact wall quadrants for Tangelo's railings, market,
                    # planters and ledges, shared across the open channel.
                    assert kind
                    roots.append((x,z,3,kind))
                else:
                    start |= 0x8000
        struct.pack_into('>H',page,2*i,start)
    if len(roots)>EDGE_ROOTS:
        raise ValueError(f'Shore {district} has {len(roots)} edge groups, limit {EDGE_ROOTS}')
    struct.pack_into('>H',page,2*TILES,len(roots))
    for i,root in enumerate(roots):
        struct.pack_into('>4B',page,2*(TILES+1)+4*i,*root)
    return page


# The detail water mesh may extend 32 units past an exit before the
# actual crossing. Merge the two shore samples at each of its vertices.
# Both versions stay in their local grid, including the four-unit bend.
INLET_COLS, INLET_ROWS = 19, 18


def inlet(district, maps):
    left, top = (64,72) if district else (0,-48)
    width, height = 4*INLET_COLS+1, 4*INLET_ROWS+1

    def sample(x,z):
        side = district
        if district and x>=112 and z>=116:
            side = 0
            bend = min(4,max(0,(z-x+4)//4))
            x,z = x-64,z-116-bend
        elif not district and (x<48 or z<0):
            side = 1
            bend = min(4,max(0,(z-x+55)//3))
            x,z = x+64,z+116+bend
        return maps[side][1][z][x] if 0<=x<228 and 0<=z<216 else ' '

    def tint(x,z):
        light = 0
        for v in [z-1,z]:
            for u in [x-1,x]:
                t = sample(u,v)
                if t=='h':
                    return 7
                if t=='p':
                    return 8
                light += 3 if t==',' else 2 if t not in 'hp~ ,o|' else 0
        return light//2

    tones = bytes(tint(left+2*x,top+2*z) for z in range(height) for x in range(width))
    dense = bytes(any(tones[(z*4+v)*width+x*4+u] for v in range(5) for u in range(5))
                  for z in range(INLET_ROWS) for x in range(INLET_COLS))
    data = dense + tones
    assert len(data)==5963
    return data + bytes(-len(data)%16)


def generate():
    land = (DFS/'shores.bin').read_bytes()
    entries, _ = directory(land)
    scenery = field_packets.scenery((DFS/'scenery.bin').read_bytes(), expand=True)
    if len(entries) < 2 or struct.unpack_from('>4sI', scenery) != (b'IWO3', len(entries)):
        raise ValueError('Rebuild terrain and scenery together before shore views')
    off = [entries[i][0] for i in (0, 1)]
    assert land[off[0]:off[0]+512] == land[off[1]:off[1]+512]
    try:
        return assemble(land, scenery, east_views.VertexCodec(True))
    except east_views.ExpandedVertices:
        # Future editor surveys outside the compact range retain all four
        # original bytes per sample in the previous, still readable layout.
        return assemble(land, scenery, east_views.VertexCodec(False))


def assemble(land, scenery, codec):
    (a, local_a, cross_a, _), (b, local_b, cross_b, fringe) = [
        portion(land, scenery, i, codec) for i in range(2)]
    for n, other in ((local_a, cross_b), (local_b, cross_a)):
        if n + other > 512:
            raise ValueError(f'Combined shore needs {n + other} trees, limit is 512')
    start = HEADER + codec.table_size
    size = start + len(a) + len(b)
    maps = list(grids())
    details = b''.join(edges(i,*grid) for i,grid in enumerate(maps))
    extra = fringe + inlet(0,maps) + inlet(1,maps)
    east = east_views.assemble(land, scenery, size+len(details)+len(extra), codec)
    version = b'IWV3' if codec.compact else b'IWV2'
    header = struct.pack('>4s3I', version, start, start+len(a), INDEX)
    # All nine banks have now contributed their required shades.
    terrain = header + codec.table() + a + b
    assert len(terrain)==size
    return terrain + details + extra + east + struct.pack('>4s3I',b'IWE1',size,EDGE_BANK,len(extra))


if __name__ == '__main__':
    path = DFS/'sight.bin'
    data = generate()
    if '--check' in sys.argv:
        assert data == path.read_bytes()
    else:
        path.write_bytes(data)
    print(f'North and eastern sea crossings, {len(data)} bytes, {INDEX} resident, expanded edges {2*EDGE_BANK}, distant roots {FRINGE_BYTES}, shallows {2*5968}')
