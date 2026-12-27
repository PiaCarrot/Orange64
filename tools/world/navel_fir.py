"""Two 64 x 32 CI4 pages for the Navel snow line.

The left panel of the fir is its distant silhouette. The right panel
wraps six snow-laden boughs and a bark strip around the walking mesh.
The other page supplies frosted grass and the bright face of the ice.
"""
from struct import pack


def grain(x, y):
    n = ((x+43)*317179 + (y+23)*1203191) & 0xffffffff
    n = ((n ^ (n >> 11))*2654435769) & 0xffffffff
    return n ^ (n >> 16)


def pixels(colors, paint):
    ink = [0] + [((rgb >> 8) & 0xf800) | ((rgb >> 5) & 0x7c0) |
                 ((rgb >> 2) & 62) | 1 for rgb in colors]
    assert len(ink) == 16
    return pack('>2048H', *(ink[paint(x, y)] for y in range(32) for x in range(64)))


def fir():
    colors = (0x193743, 0x20525a, 0x236969, 0x2c8375, 0x53a789,
              0x74adbf, 0x98c7df, 0xb9deeb, 0xd7effb, 0xf2fcff, 0xffffff,
              0x492e3b, 0x6c4238, 0x915c47, 0xba8666)

    def pixel(x, y):
        n = grain(x, y)
        if x >= 56:
            return (12, 13, 14, 13, 14, 15, 13, 12)[x-56] - (n%7 == 0)
        if x >= 32:
            # The white band follows inclined sprays of pine needles,
            # breaking up the otherwise straight lip of each polygon.
            u = x-32
            edge = (8,9,10,12,14,16,16,15,15,14,16,19,
                    20,19,17,15,14,16,17,15,13,12,11,8)[u]
            spine = abs(u-12)
            vein = (y-spine+grain(u//4, y//5)%3) % 5
            if y > edge:
                if y-edge <= 2:return 1 + (u%3 == 0)
                if y >= 30:return 1
                return min(5, 2+(vein<2)+(vein==1)+(n%7==0)) if y<27 else 1+(n%3!=0)
            if y == edge:return 6
            if y >= edge-2:return 7 + (n&1)
            if y <= 3:return 10 + (n&1)
            return min(11, 8+(vein<=2)+(u<13)+(n%6==0))

        # Small stepped notches keep the three tiers apart as the
        # camera orbits. Trunk extends below ground on a rising slope.
        color = (12, 14, 15, 13)[x-14] if 14<=x<=17 and y>=21 else 0
        for top, span, depth, bend in [(11,14,15,0), (6,11,14,1), (1,8,12,0)]:
            v = y-top
            if v < 0 or v > depth+1:
                continue
            u = x-15-bend
            side = abs(u)
            edge = v*span//depth + (1 if v%4==1 else 0)
            skirt = depth - (side*3//span) + (grain(x//2,top)%3-1)
            if side>edge or v>skirt:
                continue
            snow = (depth*2//3+1) + side*2//span - (side%4==1) + (n%6==0)
            shade = (u>0) + (u>4)
            if v<=snow:
                color = (8 if v>=snow-1 else 11)-shade-(n%5==1)
            else:
                color = max(1, 4-shade-(v==skirt)-(n%3!=0))
        return color
    return pixels(colors, pixel)


def frost():
    colors = (0x234559, 0x365f66, 0x397772, 0x509186, 0x77ad9a,
              0x779cbd, 0x8db6d4, 0xa7cbe2, 0xbad7e9, 0xc6e5f6,
              0xd2edfe, 0xe0f3ff, 0xeaf9ff, 0xf6fbff, 0xffffff)
    # A bristled evergreen rosette, also used by the tall grass under
    # the summit. Lay the farther sprays down before the brighter tips.
    fan = [[0]*32 for _ in range(32)]
    for i,(x,y) in enumerate([(1,9),(5,6),(13,2),(25,2),(30,10),
                              (8,9),(18,4),(23,9),(1,17),(29,16),
                              (4,19),(11,13),(17,10),(20,13),(26,18)]):
        root = 10+i*7%11
        for v in range(y,32):
            side = (v-y)/(32-y)
            mid = int(x+(root-x)*side*side)
            w = min(3, (v-y+1)//2)
            for u in range(max(0,mid-w), min(32,mid+w+1)):
                n = grain(u, v)
                if v-y < 3 + int(i%4==0):
                    color = 11+n%5
                elif v-y < 5 or (u==mid-1 and v-y<7):
                    color = 7+n%4
                else:
                    color = min(5,1+(u<=mid)+(u==mid)+(i%2)+(n%4==1))
                fan[v][u] = color

    def pixel(x, y):
        if x < 32:
            return fan[y][x]
        # Rime on the lip of a riser, then longer veins in blue ice.
        n = grain(x, y)
        if y<6:return 13+n%3
        if y<8:return 12+n%3
        line = (3*x+2*y+grain(x//3, y//5)%4)%29
        ridge = (x+2*y)%17
        ice = 9 + grain(x//4, y//3)%4 + (n%4==0)
        return max(6, min(15, ice+3*(line<3)-2*(ridge==1)-(y>27)))
    return pixels(colors, pixel)
