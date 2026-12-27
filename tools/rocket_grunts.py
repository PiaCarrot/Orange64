"""Retarget the two supplied Let's Go Rocket grunts to the 22-joint cast.

Run with numpy, Pillow and fast-simplification 0.2.0. Set IW_ARCHIVE
to the directory holding reference/people/Radio/Rocket-{Male,Female}.zip.
The game's packed coach bank only needs the two generated .model files.
"""
import argparse
from math import cos, sin, tau

import numpy as np
from PIL import Image

from characters.cast import Model, channels, color as rgb24, light
from characters.coach_distance import wardrobe_mesh
from convert_explorer import face_uv, rgba5551
from library import library
from formats.mesh_io import mesh_batches
from formats.monster_codec import lz4
from rival_models import Fit, OUT, LIGHT, order_faces, q555
from rig import weighted
from trainers import gather, grey, reduce_piece

OUTFITS = {'GruntM': 'Male', 'GruntF': 'Female'}


class Grunt(Fit):
    def __init__(self, key):
        archive=library('reference/people/Radio')/('Rocket-'+OUTFITS[key])
        super().__init__(str(archive))
        self.name=key
        self.female=key=='GruntF'
        self.headscale=.536/self.width
        self.smile=.58 if self.female else -.24

    def emblem(self):
        # Give the R one TMEM page of its own. Its fine black outline
        # survives even on the smaller of the two uniforms.
        fabric=self.s.tex['body'].astype(np.uint8)
        r,g,b=fabric[:260].transpose(2,0,1)
        y,x=np.where((r>127)&(r>1.65*g))
        tile=Image.fromarray(fabric).crop((x.min()-14,y.min()-14,x.max()+15,y.max()+15))
        tile=tile.resize((34,24),Image.Resampling.LANCZOS)
        rgba=np.empty((32,64,3),float)
        rgba[:]=[66,66,82]
        swatch=np.array(tile,dtype=float)
        red=np.clip((swatch[:,:,0]-swatch[:,:,1])/150,0,1)
        # Extend the charcoal shirt around the ink, without a printed patch.
        black=np.clip((56-swatch[:,:,0])/34,0,1)
        ink=(np.maximum(red,black))[:,:,None]
        rgba[4:28,15:49]+=ink*(swatch+red[:,:,None]*[38,9,-1]-rgba[4:28,15:49])
        return rgba5551(rgba)

    def expression(self, mode):
        rgb=q555(super().expression(mode))
        # Ease the baked hat shadow and strengthen the small pupil highlight
        # under the brim so the expression holds at cartridge resolution.
        face=rgb[6:21]
        warm=np.clip((face[:,:,0]-face[:,:,1]-8)/28,0,1)
        face+=warm[:,:,None]*np.maximum(0,[224,175,135]-face)*.21
        c=face.copy()
        face[1:-1,1:-1]+=.45*(c[1:-1,1:-1]-.25*(
            c[1:-1,:-2]+c[1:-1,2:]+c[:-2,1:-1]+c[2:,1:-1]))
        # The upper six rows are under the cap. Give its lining the same
        # charcoal tone as the brim to prevent skin-coloured edge pixels.
        rgb[:6]=[32,32,40]
        return rgba5551(rgb.clip(0,255))

    def arm(self,x,y,z,side):
        (a,b,c),j=super().arm(x,y,z,side)
        # The supplied mesh has fingers fully spread in T pose. Relax
        # the thumb against the palm to keep it clear of the belt.
        if x>self.wrist:
            tuck=(self.arm_y-y)*np.clip((x-self.wrist)/6,0,1)
            a+=side*(.011 if self.female else .007)*tuck
            b+=.0012*tuck
            c-=.0017*tuck
            curl=np.clip((x-self.wrist)*self.handscale/.124,0,1)
            bent=np.clip((curl-.48)*2.5,0,1)
            a+=side*(.021*sin(curl*tau*.5)-.044*bent)
            b+=.028*bent
            c+=(.06-c)*(.404 if self.female else .286)*min(1,4*curl)-.015*bent
        return (a,b,c),j

    def place(self, point, part):
        xyz,j=super().place(point,part)
        if part=='face' and xyz[1]>1.69:
            # Tuck the covered crown inside the visor after decimation.
            x,y,z=xyz
            h=y-1.69
            return (x*(1-.38*h),y-.18*h,z-.54*h),j
        if part=='hat':
            x,y,z=xyz
            return (1.013*x,y+.053*max(0,z-.018),z*1.032),j
        if part=='skin' and point[1]>90:
            x,y,z=xyz
            return (x*.9,y+.021+max(0,y-1.31)*.74,z*.885+.003),4
        if part=='body' and .738<xyz[1]<.91 and abs(point[0])<22:
            x,y,z=xyz
            squeeze=min(1,(y-.738)*26,(.91-y)*16)
            return (x*(1-.088*squeeze),y,z*(1-.1*squeeze)),j
        if part=='body' and not self.female and point[1]<29.37:
            x,y,z=xyz
            return (.105*np.sign(x)+.81*(x-.105*np.sign(x)),y,z*.81-.005),j
        if part=='skin' and point[1]<80:
            x,y,z=xyz
            return (x*.93,y,z*.91),j
        return xyz,j

    def add(self,m,part,count,mask=None,glove=False):
        raw=gather(self.s,part)
        if mask is not None:
            choose=mask(raw[0].mean(1),raw[1].mean(1))
            raw=[v[choose] for v in raw]
        face=part=='face'
        p,t,n=reduce_piece(raw,count,part=='hair')
        if face:t=face_uv(self.face_space(p)).clip(0,1)
        for tri,uv,normals in zip(p,t,n):
            cx,cy,cz=tri.mean(0)
            front=(part=='body' and abs(cx)<12.7 and cz>2 and
                   abs(cy-(102 if self.female else 105))<14)
            m.material=1 if face else 2 if front else 0
            out=[]
            for point,(u,v),normal in zip(tri,uv,normals):
                x,y,z=point
                pos,m.joint=self.place(point,part)
                sun=normal@LIGHT
                if face:
                    ink=grey(.977+.024*sun)
                elif front:
                    u=np.clip(.5+pos[0]/.389,0,1)
                    v=np.clip(.5+(pos[1]-1.148)/.224,0,1)
                    # Match the adjacent vertex-shaded fabric after the RDP
                    # multiplies this colour by the 5-bit shirt texel.
                    r,g,b=channels(light(0x3b3c47,.89+.265*sun))
                    ink=rgb24(r*31/8,g*31/8,b*31/10)
                elif part=='hair':
                    hair=self.s.tex['hair']
                    h,w=hair.shape[:2]
                    c=hair[round((1-v)*(h-1)),round(u*(w-1))]
                    ink=int(np.rint((.954+.165*sun)*c).clip(0,255).astype(int)@[65536,256,1])
                elif part=='hat':
                    color=0x21212b if (normal[1]<-.4 or z>14.) else 0x393942
                    ink=light(color,.91+.36*sun)
                elif part=='skin':
                    ink=light(0xfbd0b2,.95+.092*sun)
                elif part=='shoes':
                    color=0xda6441 if y<2.45 else 0xe8e6ee
                    ink=light(color,.869+.18*sun)
                elif glove:
                    ink=light(0xe4e2ec,.873+.158*sun)
                else:
                    ink=light(0x3b3c47,.89+.265*sun)
                if not m.material:u,v=0,1
                out.append(m.point(pos,ink,u*63,(1-v)*31))
            m.triangle(*out)

    def tailoring(self,m):
        # A single closed hem follows the original pencil skirt. Blend
        # gently into each thigh without splitting the centre seam.
        m.material=0
        if self.female:
            prev=None
            for h,rx,rz,ink in ((.641,.261,.200,0x242433),
                                (.658,.26,.196,0x3b3b48),
                                (.736,.247,.182,0x40404c),
                                (.774,.245,.177,0x3b3c47)):
                row=[]
                for i in range(12):
                    angle=i*tau/12
                    x=rx*sin(angle)
                    m.joint=weighted(1,19 if x>0 else 16,max(0,.774-h)*5.6*min(1,abs(x)*10))
                    row.append(m.point((x,h,rz*cos(angle)-.002),
                                       light(ink,.9+.115*cos(angle)-.18*sin(angle))))
                if prev:m.join(prev,row)
                else:
                    for i in range(1,11):m.triangle(row[0],row[i],row[i+1])
                prev=row
        # White utility belt and the original off-centre red buckle.
        m.joint=1
        w=.245 if self.female else .226
        lower,upper=m.turn([(0,.774,-.002,w,.177,0xb2b1c4),
                (0,.842,-.002,w*.954,.163,0xe3e4ed)],12)
        for ring in ([upper] if self.female else [lower,upper]):
            for i in range(1,11):m.triangle(ring[0],ring[i],ring[i+1])
        m.patch([(.036,.775,.177),(.107,.775,.161),(.104,.843,.15),
                 (.036,.843,.164)],0x9f391c)
        m.patch([(.048,.787,.179),(.095,.787,.167),(.093,.831,.159),
                 (.048,.831,.168)],0xf36a28)

    def make(self):
        m=Model()
        self.add(m,'face',126)
        self.add(m,'hair',144 if self.female else 90)
        self.add(m,'hat',156)
        self.add(m,'skin',24,lambda p,t:p[:,1]>90)
        if self.female:self.add(m,'skin',82,lambda p,t:p[:,1]<90)
        self.add(m,'shoes',178)
        def gloves(p,t):return (abs(p[:,0])>36)&(t[:,1]<.411)
        def core(p,t):
            belt=(t[:,1]<.532)&(t[:,1]>.419)&(p[:,1]<90)
            return ~(gloves(p,t)|belt)&(p[:,1]>67 if self.female else True)
        self.add(m,'body',142,gloves,True)
        self.add(m,'body',196 if self.female else 292,core)
        self.tailoring(m)
        order_faces(m)
        mesh=bytes(m.compile())
        pages=b''.join(self.expression(i) for i in range(3))+self.emblem()
        assert len(pages)==16384
        return mesh+bytes(-len(mesh)%16),pages


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    for name in OUTFITS:
        model=Grunt(name)
        geo,pages=model.make()
        near=mesh_batches(geo)
        packed=lz4(geo)
        far=wardrobe_mesh(near,name)
        far+=bytes(-len(far)%16)
        print(name,sum(len(p) for rows in model.s.model.values() for p,*_ in rows),'original,',
              sum(map(len,near.values())),'near,',sum(map(len,mesh_batches(far).values())),'wide,',
              len(geo),'mesh,',len(packed),'compressed,',
              len(geo)+max(len(packed),len(far)+len(lz4(far)))+32,'peak')
        assert len(geo)+max(len(packed),len(far)+len(lz4(far)))+32<=32560
        dst=OUT/(name+'.model')
        if args.check:assert dst.read_bytes()==geo+pages,dst
        else:dst.write_bytes(geo+pages)


if __name__=='__main__':
    main()
