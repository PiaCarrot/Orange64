"""Build a two-page N64 material for the Mikan Thicket from shared leaf strokes.

The near page combines 16 columns of jointed cane with an open cutout bough.
The far page projects the same pair of culms for the four-vertex woods.
Each CI4 page fits in 1,024 bytes plus a 16-entry RGBA5551 palette.
"""
from pathlib import Path
from struct import pack

ROOT = Path(__file__).resolve().parents[1]
COLORS = (0x194f39, 0x163e36, 0x1a5938, 0x216b38, 0x328744, 0x50a541,
          0x78c741, 0xb6da4e, 0xe9f571, 0x58782a, 0x788c32, 0xa2ad42,
          0xc6ce5b, 0xdee887, 0x42865a, 0x356539)

def page():
    return [[0]*64 for _ in range(32)]

def emit(p):
    def texel(i):
        v=COLORS[i]
        return ((v>>8)&0xf800)|((v>>5)&0x7c0)|((v>>2)&0x3e)|int(i!=0)
    return pack('>2048H',*(texel(i) for row in p for i in row))

# A node sends out two lateral branches. Drooping lance-shaped blades
# leave gaps against the sky. The dark second edge helps at oblique views.
LEAVES=(
    (6,15,0,22,-2,5),(7,15,2,11,-1,7),(9,15,7,26,-3,4),
    (12,15,5,6,-2,6),(14,15,12,23,-1,6),(17,16,14,5,-4,7),
    (20,17,18,28,-1,5),(22,18,20,9,-2,6),
    (24,19,33,26,-2,4),(27,15,25,3,-2,7),(30,13,36,20,-1,5),
    (32,12,32,1,-2,8),(35,11,42,2,-2,8),(37,11,42,19,-2,6),
    (40,11,47,14,-2,7),(39,11,47,8,0,7)
)

def bough(p):
    def stroke(x,y,a,b,bend,c,thick):
        span=max(abs(x-a),abs(y-b))*3
        for j in range(span+1):
            t=j/span
            u=round(x+(a-x)*t)
            v=round(y+(b-y)*t+4*bend*t*(1-t))
            if thick and .12<t<.78:
                p[v+int(abs(a-x)>=abs(b-y))][16+u+int(abs(a-x)<abs(b-y))]=max(1,c-2)
            p[v][16+u]=c if .15<t<.67 else c-1
    for leaf in reversed(LEAVES):
        stroke(*leaf,True)
    stroke(23,20,6,15,-2,4,True)
    stroke(23,20,40,11,-3,6,True)

def build():
    near,far=page(),page()
    for y,row in enumerate(near):
        for x in range(16):
            nx=x%8
            c=(9,10,11,12,13,12,11,10)[nx] if x<8 else (3,4,5,6,7,6,5,4)[nx]
            if y%5==3:c=9 if x<8 else 2
            elif y%5==4:c=13 if x<8 else 7
            elif nx==1 and y%5==1:c=9 if x<8 else 3
            row[x]=c
    bough(near)
    for side in range(2):
        base=side*32
        for j in range(2):
            root=10+11*j
            head=8+15*j
            top=(5 if side==j else 9)
            for y in range(top,32):
                x=base+round(head+(root-head)*(y-top)/(31-top))
                far[y][x-1]=3 if y%4==2 else 4
                far[y][x]=5 if y%4==2 else 11 if side==j else 6
            for off in (8,0):
                left=base+head-12
                for y in range(16):
                    for x in range(24):
                        ix=(23-x if j else x)*2
                        c=max(near[2*y+row][16+ix+col] for row in range(2) for col in range(2))
                        u=left+x
                        v=top-5+off+y
                        if c and base<=u<base+32 and v<32:
                            far[v][u]=max(1,c-1-(off!=0))
    return emit(near)+emit(far)

if __name__=='__main__':
    import sys
    dest=ROOT/'art/bamboo.rgba16'
    if '--check' in sys.argv:assert dest.read_bytes()==build()
    else:dest.write_bytes(build())
