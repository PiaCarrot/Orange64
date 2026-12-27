"""Fit Cross to Blue's supplied face, hands, trousers, shoes and joint map.

Build with "python tools/cross_model.py" followed by "python tools/coaches.py".
The outfit, crossed fringe and short tail use the same three materials and
portrait pages as the other unique trainers. Blue's archive stays intact.
"""
import argparse
from math import cos, sin, tau

import numpy as np
from characters.cast import Model, light
from convert_explorer import face_uv, rgba5551
from formats.mesh_io import mesh_batches
from rig import weighted, weights
from rival_models import Fit, LIGHT, OUT, order_faces, q555
from trainers import gather, grey, reduce_piece

SKIN = 0xffd3bb
INK = 0x35343d
RUST = 0xc55d21


class Cross(Fit):
    def __init__(self):
        super().__init__('Blue')

    def expression(self, mode):
        face = q555(super().expression(mode))
        y, x = np.mgrid[:32, :64]
        # Keep Blue's narrowed eyes and change the iris to warm amber.
        iris = (abs(abs(x-31.5)-11.5) < 3.8) & (y > 11) & (y < 20)
        iris &= (face[..., 0] > 70) & (face[..., 0] > face[..., 2]+20)
        if mode != 1:
            face[iris] = np.minimum(255, face[iris]*[1.23, 1.09, .74])
        u = (x-31.5)/5.65
        lip = (abs(x-31.5) < 9.5) & (y >= 23) & (y <= 28)
        face[lip] = .5*(face[25, 21]+face[25, 42])
        bend = 24.97 + .75*u*u + .15*u
        if mode == 2:
            amount = np.clip((1-np.hypot(u, (y-bend)/1.86))*3.9, 0, 1)
            tone = np.where((y>25)[..., None], [229, 110, 107], [93, 45, 48])
        else:
            amount = np.clip(.95-abs(y-bend), 0, 1)*np.clip((1.07-abs(u))*7, 0, 1)
            tone = np.array([107, 49, 49])
        face += (tone-face)*amount[..., None]
        return rgba5551(face)

    def base(self, m):
        for part, count in (('face', 128), ('skin', 88), ('bottoms', 116), ('shoes', 112)):
            keep = (lambda p: abs(p[:, 0]) > 32) if part == 'skin' else None
            p, t, n = reduce_piece(gather(self.s, part, keep), count)
            m.material = int(part == 'face')
            if m.material:
                t = face_uv(self.face_space(p)).clip(0, 1)
            for tri, uv, normals in zip(p, t, n):
                verts = []
                for pt, (u, v), normal in zip(tri, uv, normals):
                    xyz, m.joint = self.place(pt, part)
                    x, y, z = xyz
                    sun = float(normal@LIGHT)
                    if part == 'face':
                        rgb = grey(.976+.025*sun)
                    elif part == 'skin':
                        # Curl the long pointing fingers around the ball grip.
                        side = 1 if x>0 else -1
                        x = max(.239, abs(x)) if y<.82 else abs(x)
                        xyz = side*x, y, .063+(z-.063)*.80
                        rgb = light(SKIN, .96+.074*sun)
                    elif part == 'bottoms':
                        # Straight-cut legs with a crease below each knee.
                        seam = abs(x) > .166
                        shade = .86+.18*sun-.07*seam+.065*sin(y*26)
                        x += (.006 if x>0 else -.006)*min(1, max(0, (.55-y)*4))
                        xyz = x, y, z
                        rgb = light(0xb4383c, shade)
                    else:
                        xyz = x, y*1.132, z*.917
                        color = 0x23212b if y<.05 else 0x484750 if y>.20 else 0x373743
                        rgb = light(color, .94+.38*sun)
                    verts.append(m.point(xyz, rgb, u*63, (1-v)*31))
                m.triangle(*verts)

    def hair(self, m):
        m.material, m.joint = 0, 5
        # The hairline is high at the temples and tucked behind the ears.
        # The two converging forelocks have their own depths and ridges.
        prev = None
        for k, (y, rx, rz, offset, rgb) in enumerate((
                (1.591, .235, .201, -.009, 0x783729),
                (1.758, .265, .271, -.033, 0xab4820),
                (1.879, .228, .214, -.056, 0xe27726),
                (1.943, .112, .110, -.059, 0xf59838))):
            ring = []
            for i in range(10):
                a = i*tau/10
                s, c = sin(a), cos(a)
                h = y+.158*c if not k else y+.026*c if k==1 else y
                x = rx*s*(.84 if not k and c<0 else 1.)
                z = offset+rz*c
                if not k and c>0:
                    z += .036*c
                ring.append(m.point((x, h, z), light(rgb, .965-.105*s+.04*c)))
            if prev:
                m.join(prev, ring)
            else:
                # The back of the face mesh is open behind the jaw.
                bottom = m.point((0, 1.418, -.014), 0x7c3824)
                for i in range(10):
                    m.triangle(bottom, ring[i-1], ring[i])
            prev = ring
        peak = m.point((0, 1.975, -.024), 0xed8835)
        for i in range(10):
            m.triangle(peak, prev[i-1], prev[i])

        def lock(root, mid, tip, width, normal, shade=1.):
            # A diamond section with a light ridge and shaded underside.
            a, b, c, w, n = map(np.asarray, (root, mid, tip, width, normal))
            color = light(RUST, shade)
            base = m.point(a, light(color, .73))
            end = m.point(c, light(color, 1.13 if c[1]>b[1] else .97))
            belt = [m.point(b+v, light(color, l)) for v, l in
                    ((w,.84), (n,1.22), (-w,.95), (-n,.55))]
            for i in range(4):
                m.triangle(base, belt[i], belt[i-1])
                m.triangle(end, belt[i-1], belt[i])

        # Swept crown, fan behind both ears, and diverging nape tufts.
        for s in (-1, 1):
            lock((s*.03,1.819,0), (s*.13,1.898,-.055), (s*.207,1.993,-.202),
                 (s*.087,-.044,.022), (.008,.046,.122), 1.02)
            lock((s*.11,1.766,.066), (s*.219,1.839,-.049), (s*.314,1.936,-.284),
                 (s*.058,-.079,0), (s*.03,.039,.123), 1.05)
            lock((s*.146,1.71,.054), (s*.23,1.755,-.06), (s*.31,1.823,-.346),
                 (0,.074,.018), (s*.053,-.004,.084), .93)
            lock((s*.095,1.534,-.014), (s*.172,1.574,-.127), (s*.225,1.588,-.313),
                 (0,.075,.016), (s*.059,-.003,.047), .76)
            lock((s*.027,1.507,-.077), (s*.113,1.492,-.165), (s*.215,1.41,-.291),
                 (0,.061,0), (s*.073,-.009,.049), .85)
            lock((s*.124,1.721,.033), (s*.215,1.678,.093), (s*.19,1.551,.083),
                 (s*.044,-.027,-.034), (s*.009,0,.051), .82)
        lock((0,1.73,-.053), (-.038,1.91,-.048), (-.093,2.072,-.106),
             (.119,0,0), (0,.012,.113), 1.12)
        lock((0,1.675,-.093), (.026,1.787,-.207), (.094,1.951,-.421),
             (.132,.015,0), (0,.092,.065), .93)
        lock((0,1.542,-.099), (.005,1.501,-.226), (.148,1.283,-.336),
             (.112,0,.021), (0,.071,-.059), .76)
        lock((-.08,1.5,-.072), (-.064,1.416,-.199), (-.156,1.285,-.285),
             (.076,0,0), (0,.03,-.071), .88)
        # Draw the X as full wedges so it reads equally well in profile.
        lock((.002,1.815,.073), (-.137,1.847,.205), (-.285,1.952,.192),
             (-.06,-.071,.008), (0,.022,.089), 1.06)
        lock((-.191,1.894,.209), (-.052,1.751,.234), (.117,1.601,.222),
             (-.065,-.057,-.001), (0,.021,.061), 1.01)
        lock((.018,1.835,.077), (.084,1.912,.175), (.19,2.077,.097),
             (.091,-.024,-.023), (0,0,.092), 1.08)
        lock((.146,2.015,.161), (.009,1.805,.241), (-.143,1.568,.199),
             (.086,-.049,.002), (0,.019,.052), 1.09)

    @staticmethod
    def vest_tex():
        y, x = np.mgrid[:32, :64]
        side = abs(x-31.5)
        base = np.full(x.shape, 0x39393e)
        base[side>14] = 0x33333c
        base[(side>11)&(side<13)] = 0x303036
        base[y>=30] = 0x27272f
        base[(side>6)&(side<12)&(y>=19)&(y<27)] = 0x45454b
        base[(side>6)&(side<12)&((y==20)|(y==27))] = 0x24242c
        base[(side==8.5)&(y==22)] = 0x1c1c23
        inner = 3.95+.039*y+.23*np.maximum(5-y,0)
        base[side<inner+1.] = 0x191b24
        base[side<inner] = 0xf9f7f0
        base[(side<inner)&(y>=27)] = 0x973139
        base[(side<inner)&(y==27)] = 0x30222b
        base[(side<inner)&(y<3)&(side<5-y)] = SKIN
        # The neck chain and the X are centered on the white panel.
        base[(y<8)&(abs(side-(4.7-.61*y))<.54)] = 0x57505a
        base[(y>=7)&(y<=12)&(side<2)] = 0xa8a6ae
        base[(y>=8)&(y<=11)&(abs(side-abs(y-9.5))<.55)] = 0x942437
        return rgba5551((base[...,None]>>[16,8,0])&255)

    @staticmethod
    def outfit(m):
        m.material=2
        prev=None
        for y, rx, rz, z0, v in ((.718,.216,.156,0,31),(.818,.208,.161,0,25),
                                  (1.096,.188,.138,-.004,10),(1.213,.219,.14,-.01,4),
                                  (1.285,.18,.102,-.012,0),(1.29,.058,.075,-.006,0)):
            row=[]
            for k in range(11):
                a=tau*(k-5)/10
                s,c=sin(a),cos(a)
                xyz=(rx*s,y,z0+rz*c)
                m.joint=weights('local',xyz,0)
                row.append(m.point(xyz,grey(.93+.065*c-.086*s-.065*(v>26)),6.3*k,v))
            if prev:m.join(prev,row,False)
            prev=row
        m.material=0
        m.joint=4
        m.turn([(0,1.257,0,.089,.082,SKIN),(0,1.443,0,.075,.073,0xd3967a)],7)
        m.joint=3
        prev=None
        for y,r,d,rgb in [(1.232,.143,.093,0x20202a),(1.354,.126,.103,0x4c4b52)]:
            ring=[]
            for i in range(8):
                a=.79+i*(tau-1.58)/7
                ring.append(m.point((r*sin(a),y-max(0,cos(a))*.047,d*cos(a)-.013),rgb))
            if prev:m.join(prev,ring,False)
            prev=ring

        # Each upper arm grows out of a rolled, white shirt edge.
        for side in (-1,1):
            arm=10 if side<0 else 13
            shoulder=8 if side<0 else 9
            prev=None
            rows=[(.157,1.27,-.023,.050,.075,0xeee9e5,weighted(3,shoulder,.61)),
                  (.213,1.249,-.024,.066,.094,0xfffcf2,weighted(shoulder,arm,.62)),
                  (.231,1.211,-.023,.070,.086,0xe7e3de,arm),
                  (.254,1.125,-.028,.066,.067,SKIN,arm),
                  (.267,1.026,-.017,.058,.062,0xf4c6ac,weighted(arm,arm+1,.5)),
                  (.279,.937,.019,.057,.054,SKIN,arm+1),
                  (.287,.861,.045,.052,.05,SKIN,weighted(arm+1,arm+2,.3))]
            for i,(x,y,z,w,d,rgb,m.joint) in enumerate(rows):
                ring=[]
                for k in range(6):
                    a=k*tau/6
                    h=cos(a)*(.04 if i<3 else .011)
                    rgb0=light(rgb,.96+.069*sin(a)-.062*side*cos(a))
                    ring.append(m.point((side*(x+w*cos(a)),y+h,z+d*sin(a)),rgb0))
                if prev:
                    if i==3:
                        prev=[(*p[:4],light(SKIN,.97),0,0) for p in prev]
                    m.join(prev,ring)
                prev=ring
            m.joint=arm+1
            m.turn([(side*.279,.938,.019,.074,.074,0x4b4952),
                    (side*.286,.858,.05,.067,.074,0x272631)],8,True,shift=tau/16)

        # The bag sits over his right shoulder only. The strap follows
        # the chest while the pouch swings on the existing daypack joint.
        m.joint=7
        m.turn([(-.107,.824,-.165,.089,.069,0x77712e),
                (-.092,.874,-.186,.121,.093,0xcac33b),
                (-.089,1.12,-.165,.102,.077,0x9e962c),
                (-.106,1.192,-.13,.068,.065,0xf5eb61)],6,True,power=.66)
        m.joint=3
        prev=None
        for x,y,z,tone in [(-.116,1.093,-.196,.72),(-.125,1.25,-.155,.81),
                           (-.141,1.324,-.061,.99),(-.145,1.32,.065,1.12),
                           (-.157,1.21,.119,1.),(-.165,1.114,.106,.95),
                           (-.19,1.015,.068,.89),(-.207,.938,-.063,.78),
                           (-.172,.928,-.165,.67)]:
            row=[m.point((x+dx,y,z+dz), light(0xe5d941,tone*shade)) for dx,dz,shade in
                 [(-.03,-.012,.81),(.023,.016,1.)]]
            if prev:m.join(prev,row,False)
            prev=row

    def make(self):
        m=Model()
        self.base(m)
        self.outfit(m)
        self.hair(m)
        order_faces(m)
        data=bytes(m.compile())
        pages=b''.join(self.expression(i) for i in range(3))+self.vest_tex()
        assert len(pages)==16384
        return data+bytes(-len(data)%16),pages


if __name__=='__main__':
    from formats.monster_codec import lz4
    from characters.coach_distance import sideline_mesh
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    data,pages=Cross().make()
    file=OUT/'Cross.model'
    far=sideline_mesh(mesh_batches(data))
    wide=far+bytes(-len(far)%16)
    budget=len(data)+max(len(lz4(data)),len(wide)+len(lz4(wide)))+32
    print('Cross',sum(map(len,mesh_batches(data).values())),'triangles,',len(data),'mesh bytes,',
          len(lz4(data)),'compressed,',len(wide),'distant,',budget,'worst case')
    if args.check:assert file.read_bytes()==data+pages
    else:file.write_bytes(data+pages)
    assert budget<=32560
