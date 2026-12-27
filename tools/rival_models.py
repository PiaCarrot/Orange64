"""Retarget the supplied individual trainer archives to the battle skeleton.

Run locally to regenerate art/trainers/*.model from copies of the originals
under reference/Full-Poly/Trainers in the artist archive (IW_ARCHIVE).
Only the small packed files are needed
to rebuild the trainer bank. Every model shares the existing gesture, throw
and guard clips and skinning code. No DAE or FBX data goes into the ROM.
"""
import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from PIL import Image
from characters.cast import Model, light
from library import library
from convert_explorer import bake_expression, face_uv, rgba5551
from trainers import Source, gather, grey, reduce_piece
from rig import BASE, CHIN, weighted, weights

OUT=BASE/'art'/'trainers'
ARCHIVES=library('reference/Full-Poly/Trainers')
BUDGET={
    'Red':dict(face=110,hair=110,hat=100,tops=148,body=146,bag=74,bottoms=106,shoes=80),
    'Blue':dict(face=114,hair=234,skin=116,tops=135,parts=30,bag=60,bottoms=102,shoes=80),
    'Lorelei':dict(face=124,hair=82,lsidehair=50,rsidehair=47,pony=63,ribbon=23,antenna=16,
                   collar=40,body=190,tops=118,shoes=74),
    'James':dict(face=118,hair1=152,hair2=27,neck=18,body1=269,body2=202),
    'Jessie':dict(face=118,hair=226,earring=32,body=74,tops=268,shoes=98),
}
# Leave the jaw clear of Prima's high collar when she turns her head.
PRIMA_RISE=.038
HEAD={'face','hat','hair','hair1','hair2','lsidehair','rsidehair','antenna','ribbon','earring','pony'}
# The leg seam inside the hem must stay covered when the hips rotate.
SKIRTS={'Lorelei':('skirt','tops'),'Jessie':('bottoms',)}
LIGHT=np.array([-.45,.68,.58])


def q555(buf):
    code=np.frombuffer(buf,'>u2').reshape(32,64)
    return np.stack([((code>>i)&31)*255./31 for i in (11,6,1)],axis=2)


def order_faces(m):
    """Keep neighbors together in a 54-vertex batch after QEM simplification."""
    for group in m.faces:
        around=defaultdict(set)
        for i,tri in enumerate(group):
            for v in tri:around[v].add(i)
        live=set(range(len(group)))
        order=[]
        verts=set()
        start=0
        candidates=set()
        while live:
            candidates.intersection_update(live)
            if not candidates or len(order)-start>=96:
                idx=min(live)
            else:
                idx=max(candidates,key=lambda i:(sum(v in verts for v in group[i]),-i))
            if len(verts.union(group[idx]))>54 or len(order)-start>=96:
                verts.clear()
                candidates.clear()
                start=len(order)
            live.remove(idx)
            order.append(group[idx])
            for v in group[idx]:
                candidates.update(around[v])
                verts.add(v)
        group[:]=order


class Fit:
    def __init__(self,role,*,first_variant=False):
        self.name=role
        self.s=src=Source(ARCHIVES/(role+'.zip'),first_variant=first_variant)
        self.j=src.bind
        # One of the exporters writes the mesh itself in Blender Z-up
        # coordinates while keeping the same joint labels.
        if self.j['Waist'][2]>self.j['Waist'][1]:
            def flip(a):return a[...,[0,2,1]]*[1,1,-1]
            self.j={n:flip(p) for n,p in self.j.items()}
            for group in src.model.values():
                for p,uv,n,k in group:p[:]=flip(p);n[:]=flip(n)
        f=gather(src,'face')[0]
        self.chin=f[:,:,1].min()
        self.width=2*max(abs(f[:,:,0].min()),abs(f[:,:,0].max()))
        self.high=np.clip(f[:,:,1].max()-self.chin,23.,29.5)
        self.headscale=(.537 if role in ('Lorelei','Jessie','James') else .553)/self.width
        self.across=.103/self.j['LThigh'][0]
        self.torso=.206/self.j['LArm'][0]
        self.y=[0]+[self.j[n][1] for n in ('LFoot','LLeg','LThigh','Waist','Spine2','Spine3','LArm','Neck','Head')]
        assert all(x<y for x,y in zip(self.y,self.y[1:])),self.y
        self.wrist=self.j['LHand'][0]
        self.sleeve=self.j['LArm'][0]
        self.elbow=self.j['LForeArm'][0]
        self.arm_y=self.j['LArm'][1]
        self.handscale=.125/(max(p[...,0].max() for v in src.model.values() for p,*_ in v)-self.wrist)

    def face_space(self,p):
        x,y,z=p.transpose(2,0,1)
        return np.stack((x*33/self.width,-z,95.55+(y-self.chin)*25.3/self.high),axis=2)

    def expression(self,mode):
        # Retain the neutral and closed eye pages, ignoring battle reactions.
        chart=[]
        for p,t,n,kind in self.s.model['face']:
            eye=kind.startswith('eye')
            chart.append((self.face_space(p),(t-[0,1.75])*[2,4] if eye else t,eye))
        for p,t,n,kind in self.s.model.get('glasses',[]):
            chart.append((self.face_space(p),t,False,self.s.tex['body']))
        eye=self.s.tex['eye']
        height,width=eye.shape[:2]
        start=height//2 if mode==1 else 0
        page=eye[start:start+height//4,:width//2]
        rgb=q555(bake_expression(chart,self.s.tex['skin'],page))
        # Collapse lip geometry to a continuous line. Retain each trainer's
        # own skin color and expression, including the small side smile.
        y,x=np.mgrid[:32,:64]
        row=26 if self.name in ('Lorelei','Jessie','James') else 25
        u=(x-31.5)/(5.75 if self.name in ('Blue','James') else 4.75)
        patch=(abs(x-31.5)<10.0)&(abs(y-row)<2.98)
        a=rgb[row,21].copy()
        b=rgb[row,42].copy()
        skin=(a+b)*.5
        rgb[patch]=skin
        slope={'Red':-.26,'Blue':1.2,'Lorelei':.7,'Jessie':.79,'James':.51}.get(self.name,getattr(self,'smile',.56))
        bend=slope*u*u+(.54*u if self.name=='Blue' else 0)
        color=[123,53,59] if self.name!='Jessie' else [180,30,64]
        if mode==2:
            r=np.sqrt(u*u+((y-row+.16+bend*.39)/1.92)**2)
            ink=np.clip((1.-r)*3.5,0,1)
            color=np.where((y>row)[...,None],[235,115,110],[108,42,59])
        else:ink=np.clip(1-abs(y-row+bend),0,1)*np.clip((1.1-abs(u))*6,0,1)
        rgb=rgb+(np.array(color)-rgb)*ink[:,:,None]
        return rgba5551(rgb)

    def head(self,p,part):
        x,y,z=p
        scale=self.headscale
        rel=(y-self.chin)*scale
        if part=='pony' or (part=='hair' and self.name=='Jessie' and y<self.chin-2):
            rel*=.86
            z*=.85
        h=CHIN-.012+rel
        if self.name=='Lorelei':h+=PRIMA_RISE
        return (x*scale,h,z*scale+.014),5

    def neckline(self,m):
        # The source neck is a separate, short cap entirely behind the
        # collar after retargeting. Fit a tapered sleeve of skin between
        # chest and jaw. The bottom follows the jacket and the top turns
        # with the head so neither end pulls away during a throw.
        last=None
        for y,z,rx,rz,bone,tone in (
            (1.294,-.065,.080,.054,3,0xf4c0ae),
            (1.342,-.049,.069,.051,weighted(3,4,.85),0xffdbc3),
            (CHIN+PRIMA_RISE-.010,-.037,.061,.057,weighted(4,5,.8),0xeaa995),
            (CHIN+PRIMA_RISE+.063,-.023,.069,.072,5,0xbc746a)):
            ring=[]
            m.joint=bone
            for i in range(8):
                a=i*np.pi/4
                shade=.93+.07*np.cos(a)-.11*np.sin(a)
                ring.append(m.point((rx*np.sin(a),y,z+rz*np.cos(a)),light(tone,shade)))
            if last is not None:m.join(last,ring)
            last=ring

    def arm(self,x,y,z,side):
        arm=13 if side==1 else 10
        at=[self.sleeve,self.elbow,self.wrist,self.wrist+.125/self.handscale]
        pivot=np.interp(x,at,[.216,.266,.287,.301])
        h=np.interp(x,at,[1.245,1.026,.854,.733])
        depth=np.interp(x,at,[-.028,-.017,.044,.084])
        wrist=np.clip((x-self.elbow)/(self.wrist-self.elbow),0,1)
        r=(.078-.010*wrist)/(.413*self.sleeve)
        if x>=self.wrist:r*=1.21
        base=np.interp(x,at,[self.j[k][2] for k in ('LArm','LForeArm','LHand','LHand')])
        lift=(y-self.arm_y)*r
        xyz=(side*(pivot+lift),h+lift*.16,depth+(z-base)*r)
        if x<self.sleeve+.09*(self.elbow-self.sleeve):
            joint=weighted(8+(side>0),arm,.6+(x-self.sleeve)*.16)
        elif x<self.elbow+6:joint=weighted(arm,arm+1,.5+(x-self.elbow)/10)
        else:joint=weighted(arm+1,arm+2,.64+(x-self.wrist)/5)
        return xyz,joint

    def place(self,p,part):
        if part in HEAD:return self.head(p,part)
        x,y,z=p
        sign=1 if x>0 else -1
        sx=abs(x)
        h=np.interp(y,self.y,[0,.109,.424,.745,.812,.964,1.12,1.245,1.313,1.412])
        rib=np.clip((h-.82)/.28,0,1)
        width=self.across*(1-rib)+self.torso*rib
        depth=self.across*(1-rib)+(.0167 if self.name!='James' else .015)*rib
        if self.name in ('Lorelei','Jessie'):width*=.945
        xyz=(x*width,h,z*depth)
        if part in ('bag','parts'):
            return (x*width,h,z*depth),7 if z<0 else 3
        if part in ('collar','neck'):return xyz,3 if part=='collar' else 4
        if part in SKIRTS.get(self.name,()) and h<.84:
            return xyz,weighted(1,19 if sign>0 else 16,max(0,.805-h)*.82)
        if part=='shoes' or (h<.78 and part not in ('tops','body1')):
            return xyz,weights('leg',xyz,5 if sign<0 else 6)
        if abs(y-self.arm_y)<self.sleeve*1.3 and sx>.72*self.sleeve:
            arm,link=self.arm(sx,y,z,sign)
            blend=np.clip((sx/self.sleeve-.74)/.49,0,1)
            # Converge at the shoulder cap before turning the sleeve down.
            xyz=tuple(np.array(xyz)+(np.array(arm)-xyz)*blend)
            if blend>.34:return xyz,link
            return xyz,weighted(3,8+(sign>0),blend*2.65)
        return xyz,weights('local',xyz,0)

    def hem(self,m):
        # Multiple coplanar inner/outer layers cross after independent
        # simplification. Fit one continuous, closed hem around both thighs.
        long=self.name=='Lorelei'
        ink=0x272638 if long else 0xe6e7f0
        lower=.498 if long else .668
        bands=[(lower,.272,.174,ink), (lower+.026,.273,.175,ink),
               (.771,.247,.166,ink),(.817,.21,.136,ink),
               (.85,.182,.129,ink)] if long else [
               (lower,.259,.185,ink),(.79,.249,.16,ink),
               (.828,.214,.141,ink),(.828,.216,.142,0x30313a),(.862,.198,.134,0x2a2937)]
        m.material=0
        last=None
        for y,rx,rz,color in bands:
            ring=[]
            for j in range(12):
                a=j*np.pi/6
                x=rx*np.sin(a)
                # Small hip deformation preserves the volume through the pitch
                # of the step, without letting the upper leg escape the hem.
                m.joint=weighted(1,19 if x>0 else 16,min(.62,max(0,.821-y)*1.9)*min(1,abs(x)*10))
                ring.append(m.point((x,y,rz*np.cos(a)-.012),light(color,.94-.11*np.sin(a)+.08*np.cos(a))))
            if last is not None:m.join(last,ring)
            else:
                for j in range(1,11):m.triangle(ring[0],ring[j],ring[j+1])
            last=ring

    def rocket(self):
        # Reserve the whole TMEM page for the original chest insignia.
        # The uniforms, boots, gloves and belt can use Gouraud shading.
        body=self.s.tex['body']
        r,g,b=body.transpose(2,0,1)
        y,x=np.where((r>123)&(r>1.6*g))
        box=(x.min()-6,y.min()-6,x.max()+7,y.max()+7)
        source=Image.fromarray(body.astype(np.uint8)).crop(box)
        patch=source.resize((44,26),Image.Resampling.LANCZOS)
        out=Image.new('RGB',(64,32),(232,231,240))
        out.paste(patch,(10,3))
        return out

    def uniform(self,part,mid):
        jessie=self.name=='Jessie'
        if part=='shoes':return 0x2d2c39
        if part=='earring':return 0x91dc61
        x,y,z=mid
        if part in ('body1','tops'):
            if abs(x)>self.sleeve+6:return 0x2e2b39
            if z>0 and abs(x)<self.sleeve+2:return -1
            return 0xe8e7ec
        if part=='body2':
            if y<28:return 0x262531
            if y>77:return 0x413449 if y<82 else 0x292435
            return 0xe0e0eb
        raise ValueError(part)

    def make(self):
        model=Model()
        rocket=self.name in ('Jessie','James')
        if self.name in SKIRTS:self.hem(model)
        if self.name=='Lorelei':self.neckline(model)
        for part,count in BUDGET[self.name].items():
            kind=self.s.model[part][0][-1].split('-')[0]
            body=kind=='body'
            face=part=='face'
            sampled=kind in ('hair','obj')
            keep=None
            if self.name=='Lorelei':
                if part=='tops':keep=lambda p:p[:,1]>66
                if part=='body':keep=lambda p:(p[:,1]<50)|(p[:,1]>82)
            p,t,n=reduce_piece(gather(self.s,part,keep),count,(body and not rocket) or sampled)
            if face:t=face_uv(self.face_space(p)).clip(0,1)
            model.material=1 if face else 2 if body else 0
            for tri,uv,normals in zip(p,t,n):
                verts=[]
                ink=None
                if body and rocket:
                    ink=self.uniform(part,tri.mean(0))
                    model.material=2 if ink==-1 else 0
                for pt,(u,v),normal in zip(tri,uv,normals):
                    coord,model.joint=self.place(pt,part)
                    sun=float(normal@LIGHT)
                    if face:rgb=grey(.976+.025*sun)
                    elif ink==-1:
                        hero=self.name=='Jessie'
                        u=np.clip(.50+pt[0]/(19.8 if hero else 25.),0,1)
                        v=np.clip(.50+(pt[1]-(99.7 if hero else 100.))/(15.8 if hero else 20.),0,1)
                        rgb=grey(.93+.125*sun)
                    elif ink is not None:rgb=light(ink,.88+.16*sun)
                    elif body:rgb=grey(.937+.125*sun)
                    elif sampled:
                        image=self.s.tex[kind]
                        h,w=image.shape[:2]
                        col=image[round((1-v)*(h-1)),round(u*(w-1))]
                        col=np.clip(col*(.944+.168*sun),0,255).astype(int)
                        rgb=int(col@[65536,256,1])
                    else:rgb=light(0xf9d4bc if self.name!='Lorelei' else 0xffddc9,.969+.065*sun)
                    if not model.material:u,v=0,1
                    verts.append(model.point(coord,rgb,u*63,(1-v)*31))
                if self.name=='Lorelei' and part=='body' and all(v[3]&31==4 for v in verts):
                    continue
                model.triangle(*verts)
        order_faces(model)
        mesh=bytes(model.compile())
        body=self.rocket() if rocket else Image.fromarray(
            self.s.tex['body'].astype(np.uint8)).resize((64,32),Image.Resampling.LANCZOS)
        pages=b''.join(self.expression(i) for i in range(3))+rgba5551(np.asarray(body))
        assert len(pages)==16384
        return mesh+bytes(-len(mesh)%16),pages


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('names',nargs='*')
    ap.add_argument('--check',action='store_true')
    args=ap.parse_args()
    from formats.monster_codec import lz4
    from formats.mesh_io import mesh_batches
    OUT.mkdir(exist_ok=True)
    for name in args.names or BUDGET:
        actor=Fit(name)
        data,pages=actor.make()
        original=sum(len(p) for v in actor.s.model.values() for p,*_ in v)
        compact=sum(map(len,mesh_batches(data).values()))
        packed=len(lz4(data))
        print(name, original,'->',compact,'faces,',len(data),'geometry,',packed,
              'compressed, combined',packed+len(data)+32,flush=True)
        path=OUT/(name+'.model')
        if args.check:assert path.read_bytes()==data+pages
        else:path.write_bytes(data+pages)


if __name__=='__main__':main()
