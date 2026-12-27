"""Convert the supplied Let's Go cast to rigged IslandWalker NPCs.

Run python tools/island_trainers.py before tools/coach_models.py and
tools/coaches.py. Only the packed, retargeted .model files are needed
to build a cartridge. The original zip files are resolved by rival_models
under reference/Full-Poly/Trainers in the artist archive (IW_ARCHIVE).
"""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image

from characters.cast import Model, channels, clamp, color, light
from characters.coach_distance import wardrobe_mesh
from characters.coach_body import net_and_case
from convert_explorer import face_uv, rgba5551
from formats.mesh_io import mesh_batches
from formats.monster_codec import lz4
from rival_models import Fit, LIGHT, OUT, order_faces, q555
from trainers import gather, grey, reduce_piece
from rig import weighted, weights


# Piece names come directly from the supplied DAE. Keep accessories on
# their real joints. Do not attach a rod, cane or net to the throwing hand.
SOURCES={
    'AceF':'Ace Trainer (Female)','AceM':'Ace Trainer (Male)',
    'Jenny':'Officer Jenny','BugBoy':'Bug Catcher','BlackBelt':'Black Belt',
    'Clerk':'Poke Mart Clerk (Male) _ Go Park Staff','Counter':'Poke Mart Clerk (Female)',
    'BirdKeeper':'Bird Keeper','Surge':'Lt. Surge',
}

BUDGET={
    'BugBoy':dict(face=112,hair=118,hat=128,body=158,tops=98,bottoms=75,
                  leg=68,shoes=76),
    'AceF':dict(face=120,hair=194,body=475,skin=140),
    'AceM':dict(face=120,hair=177,body=382,shirt=46,skin=151),
    'Jenny':dict(face=116,hair=151,cap=111,skin=124,body=208,glove=95,shoe=72,bag=54),
    'Clerk':dict(face=116,hair=140,body=138,tops=230,bottoms=131,shoes=72),
    'Counter':dict(face=118,hair=155,body=139,tops=222,bottoms=131,shoes=68,barrette=18),
    'Gentleman':dict(face=120,hair=104,mustache=58,hat=88,skin=113,body=303,shoes=70),
    'BlackBelt':dict(face=112,hair=169,body=214,top=32,wear=187,pant=133,handband=37),
    'Picnicker':dict(face=114,hair=170,hat=86,skin=172,shoes=137,body=195,ribbon=44),
    'Camper':dict(face=114,hair=150,hat=98,skin=172,shoes=131,body=200,ribbon=44),
    'Fisherman':dict(face=126,hair=92,body=447,skin=173),
    'Hiker':dict(face=108,hair=117,hat=60,skin=143,tops=134,bottom=104,shoes=72,objA=82),
    'BirdKeeper':dict(face=122,hair=125,skin=113,body=455),
    'Burglar':dict(face=108,hair=56,skin=24,body=509,glass=65),
    'Juggler':dict(face=112,hair=134,hairband=30,body=118,tops=160,collar=42,
                   mantA=58,bottoms=100,shoes=62),
    'Brock':dict(face=117,hair=148,body=166,tops=153,bottoms=129,shoes=74),
    'Erika':dict(face=120,hair=168,base=140,cloth=164,skirt=117,lowerribon=47,
                 upperribon=48,leg=70),
    'Misty':dict(face=120,hair1=159,hair2=74,skin=162,tops=94,bottoms=87,leg=72,shoes=73),
    'Green':dict(face=122,hair1=146,hair2=64,skin=149,body=142,bottoms=80,bag=62,shoes=69),
    'Surge':dict(face=120,hair=149,skin=127,tops=248,bottoms=166),
    'Koga':dict(face=120,hair=173,skin=124,body=226,facecloth=54,neck=47,bottoms=144),
    'Agatha':dict(face=120,hair=134,arm=63,hand=80,cape=98,neck=14,leg=42,
                  tops=61,ribbon=31,skirt=117,shoes=70,bottomribbon=24),
    'Sabrina':dict(face=115,hair=165,fronthair=66,body=163,base=209,part=25,boot=78),
    'Lance':dict(face=116,hair=173,tops=159,body=124,mantA=123,bottoms=91,shoes=89),
    'Gamer':dict(face=125,hair=67,skin=250,body=367),
    'Giovanni':dict(face=129,hair=112,skin=132,body=378,ring00=25,ring01=25),
    'Bruno':dict(face=115,hair1=115,hair2=81,skin=218,leg=101,bottoms=151,belt=45,ring=38),
}
HAIR={'hair','hair1','hair2','fronthair','hairband','mustache'}
HEAD=HAIR|{'face','facecloth','hat','cap','barrette','glass','top'}
FEMALE={'AceF','Jenny','Counter','Picnicker','Erika','Misty','Green','Agatha','Sabrina'}
CHILD={'BugBoy','Picnicker','Camper','Misty','Green'}
STRONG={'Hiker','BlackBelt','Bruno','Surge','Burglar'}
CUT={'Clerk','Counter'}


class IslandFit(Fit):
    def __init__(self,role):
        super().__init__(SOURCES.get(role,role),first_variant=True)
        self.role=role
        self.child=role in CHILD
        self.strong=role in STRONG
        self.girl=role in FEMALE
        self.smile=-.42 if role in ('Koga','Surge','Bruno','BlackBelt','Burglar') else .65
        self.headscale=(.569 if self.child else .504 if self.girl else .512)/self.width
        # Some accessories in the raw mesh extend well beyond a finger.
        # Fit lengths from the arm chain, excluding props and cape panels.
        reach=max(p[...,0].max() for part in BUDGET[role]
                  if part not in ('objA','mantA')
                  for p,*_ in self.s.model[part])
        self.handscale=.133/max(reach-self.wrist,.5)
        self.mass=1.09 if self.strong else .97 if self.girl else 1.
        if role=='Hiker':self.mass=1.23
        if 'skin' not in self.s.tex:self.s.tex['skin']=self.s.tex['skina']
        self.portraits=b''.join(self.expression(i) for i in range(3))
        sheet=q555(self.portraits[:4096])
        cheek=sheet[19:22,25:39].reshape(-1,3)
        self.skin=color(*np.median(cheek,axis=0))

    def head(self,p,part):
        x,y,z=p
        scale=self.headscale
        rel=(y-self.chin)*scale
        if rel<0 and part in HAIR:
            # Long hair stays clear of moving shoulders and backpacks.
            if self.role in ('Sabrina','Green','AceF','Picnicker'):
                rel*=.71
                z-=max(0.,-rel)*8
        x,y,z=x*scale,1.34+rel,z*scale+.012
        if self.role in ('Camper','Picnicker') and part=='hair':
            over=max(0.,y-1.621)
            y-=.25*over
            x*=1-.17*over
            z*=1-.19*over
        if self.role=='BugBoy':
            if part=='hat':
                x*=1.038
                y+=.056-.076*z
                z*=1.025
            elif part=='hair':
                over=max(0.,y-(1.589+.28*z))
                y-=.26*over
                x*=1-.29*over
                z*=1-.33*over
        return (x,y,z),5

    def place(self,p,part):
        x,y,z=p
        if (part in HEAD or
            part=='body' and y>self.j['Head'][1]+1 and
            self.role in ('Fisherman','AceF','BirdKeeper','Burglar')):
            return self.head(p,part)
        sx=abs(x)
        side=1 if x>0 else -1
        h=np.interp(y,self.y,[0,.109,.424,.745,.812,.958,1.12,1.245,1.313,1.412])
        rib=clamp((h-.8)/.35)
        width=self.across*(1-rib)+self.torso*rib
        depth=self.across*(1-rib)+self.torso*.9*rib
        if self.child:
            depth=self.across*(.88-.06*rib)
        width*=self.mass
        if self.role=='Hiker':depth*=1.13
        xyz=x*width,h,z*depth
        if part in ('objA','mantA','cape','bag','bugbasket','lowerribon',
                    'upperribon','bottomribbon','ribbon','collar','belt','shirt'):
            if part=='bugbasket':
                return (x*.019,h,z*.020),7 if h>.85 else 1
            if part=='mantA':return (x*.015,h,z*.015-.038),3
            return xyz,7 if z<0 and h>.85 else weights('local',xyz,0)
        # Separate trouser legs but deform skirt hems continuously.
        # The Ace coat's duplicate inward-facing lining is omitted. Fit
        # the remaining surface as one hem instead of one per leg.
        skirt=(part=='skirt' or part=='body' and self.role in ('Jenny','Sabrina')
               or part=='body' and self.role=='AceF' and y>=45.5
               or part=='tops' and self.role in CUT)
        if skirt and h<.846:
            s=clamp(abs(x)*.38)
            weight=min(.39,max(0.,(.816-h)*1.36))*s
            if self.role=='Erika':weight*=.48
            if self.role in CUT:
                xyz=xyz[0],h,xyz[2]*(1+.24*clamp((.804-h)*4))
            return xyz,weighted(1,19 if side>0 else 16,weight)
        # Weight covered parts of the thigh to the pelvis with the same
        # influence as the skirt or apron. Let the exposed knee bend.
        hem=(.55 if self.role in ('AceF','Jenny') else
             .507 if self.role in CUT else .63 if self.role=='Sabrina' else 0)
        if hem and hem-.228<h<.82:
            t=clamp((h-hem+.228)/.183)
            xyz=xyz[0]*(1-.12*t),h,xyz[2]*(1-.34*t)
            return xyz,weighted(1,19 if side>0 else 16,1-.79*t)
        if self.role=='Erika' and part=='leg':
            # Her long kimono leaves only the sandals exposed.
            return xyz,weighted(1,19 if side>0 else 16,.21)
        if h<.78:return xyz,weights('leg',xyz,5 if side<0 else 6)
        if abs(y-self.arm_y)<self.sleeve*1.37 and sx>.68*self.sleeve:
            arm,link=self.arm(sx,y,z,side)
            amount=clamp((sx/self.sleeve-.68)/.48)
            xyz=tuple(np.array(xyz)+(np.array(arm)-xyz)*amount)
            if amount>.34:return xyz,link
            return xyz,weighted(3,8+(side>0),amount*2.65)
        return xyz,weights('local',xyz,0)

    def arm(self,x,y,z,side):
        # Accommodate differently proportioned children and adult trainers.
        arm=13 if side>0 else 10
        u=[self.sleeve,self.elbow,self.wrist,self.wrist+.133/self.handscale]
        pivot=np.interp(x,u,[.216,.266,.287,.301])
        h=np.interp(x,u,[1.245,1.026,.854,.733])
        depth=np.interp(x,u,[-.028,-.017,.044,.084])
        radius=(.073 if self.girl else .080) * (1.11 if self.strong else 1.)
        scale=radius/(.415*self.sleeve)
        if x>self.elbow:
            scale*=1-.15*clamp((x-self.elbow)/(self.wrist-self.elbow))
        if x>=self.wrist:scale*=1.16
        base=np.interp(x,u,[self.j[k][2] for k in ('LArm','LForeArm','LHand','LHand')])
        lift=(y-self.arm_y)*scale
        xyz=side*(pivot+lift),h+lift*.19,depth+(z-base)*scale
        if x<self.sleeve+.09*(self.elbow-self.sleeve):
            joint=weighted(8+(side>0),arm,.58+(x-self.sleeve)*.16)
        elif x<self.elbow+5:joint=weighted(arm,arm+1,.5+(x-self.elbow)/10)
        else:joint=weighted(arm+1,arm+2,.64+(x-self.wrist)/5)
        return xyz,joint

    def fabrics(self):
        tex=self.s.tex['body'].copy()
        y,x=np.mgrid[:tex.shape[0],:tex.shape[1]]/tex.shape[0]
        r,g,b=tex.transpose(2,0,1)
        def pigment(mask,value,base):
            l=tex[mask].mean(axis=1,keepdims=True)
            tex[mask]=np.minimum(255,np.clip(l/base,.40,1.40)*channels(value))
        if self.role=='BugBoy':
            pigment((y<.35)&(g>r+8),0xfff4d7,110)
            pigment((y>.35)&(y<.549)&(x>.15)&(x<.85),0x45883a,74)
            pigment((y>.55)&(y<.88)&(x>.30)&(x<.70)&(g>r+5),0xe6c58b,93)
            pigment((y>.55)&((x<.20)|(x>.80))&(b>r+9),0x518342,74)
        if self.role in ('AceF','AceM'):
            pigment((b>r+6)&(y<(.417 if self.role=='AceM' else .63)),0xa43d2a,76)
        return tex

    def reduce(self,part,budget):
        records=self.s.model[part]
        total=sum(len(p) for p,*_ in records)
        for p,t,n,kind in records:
            count=max(10,round(budget*len(p)/total))
            kind=kind.split('-')[0].lower()
            face=part=='face'
            if face:
                if p is not records[0][0]:continue
                p,t,n=reduce_piece(gather(self.s,part),budget)
                t=face_uv(self.face_space(p)).clip(0,1)
            else:
                if self.role=='Erika' and part=='leg':
                    keep=p.mean(1)[:,1]<=19
                    p,t,n=p[keep],t[keep],n[keep]
                    if not len(p):continue
                if kind.startswith('skin'):
                    if self.role=='Jenny' and part=='skin':
                        keep=(p.mean(1)[:,1]<50)|(p.mean(1)[:,1]>77)
                        p,t,n=p[keep],t[keep],n[keep]
                    if self.role=='BlackBelt' and part=='body':
                        keep=(p.mean(1)[:,1]<16)|(p.mean(1)[:,1]>77)
                        p,t,n=p[keep],t[keep],n[keep]
                p,t,n=reduce_piece((p,t,n),count,not kind.startswith('skin'))
            yield p,t,n,kind

    def model(self,ratio=1.):
        m=Model()
        for part,budget in BUDGET[self.role].items():
            count=max(12,round(budget*ratio))
            for p,t,n,kind in self.reduce(part,count):
                face=part=='face'
                m.material=1 if face else 2 if kind=='body' else 0
                tex=self.s.tex.get('obj' if kind=='bag' else kind)
                for tri,uv,norm in zip(p,t,n):
                    verts=[]
                    for pt,(u,v),normal in zip(tri,uv,norm):
                        xyz,m.joint=self.place(pt,part)
                        sun=float(normal@LIGHT)
                        if face:rgb=grey(.973+.023*sun)
                        elif m.material:rgb=grey(.938+.137*sun)
                        elif kind.startswith('skin'):rgb=light(self.skin,.966+.089*sun)
                        else:
                            h,w=tex.shape[:2]
                            rgb=light(color(*tex[round((1-v)*(h-1)),round(u*(w-1))]),
                                      .949+.163*sun)
                            if self.role=='AceM' and part=='hair':
                                lum=clamp(sum(channels(rgb))/369,.54,1.12)
                                rgb=light(0xddd1c1,lum)
                        if not m.material:u,v=0.,1.
                        verts.append(m.point(xyz,rgb,u*63,(1-v)*31))
                    m.triangle(*verts)
        if self.role=='BugBoy':net_and_case(m,False)
        order_faces(m)
        mesh=bytes(m.compile())
        fabric=Image.fromarray(self.fabrics().astype(np.uint8)).resize(
                (64,32),Image.Resampling.LANCZOS)
        return mesh+bytes(-len(mesh)%16),self.portraits+rgba5551(np.asarray(fabric))


def pack_trainer(key):
    fitter=IslandFit(key)
    for ratio in (1.,.95,.89,.82,.75):
        mesh,pages=fitter.model(ratio)
        n=len(lz4(mesh))
        if len(mesh)+n+32>32560:continue
        parts=mesh_batches(mesh)
        far=wardrobe_mesh(parts,key)
        if len(mesh)+len(far)+len(lz4(far))+48>32560:continue
        print(f'{key:<12} {sum(map(len,parts.values())):4} faces {len(mesh):5} bytes {n:5} packed',flush=True)
        return mesh+pages
    raise ValueError(f'{key} exceeds the actor cache')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    parser.add_argument('--out',type=Path,default=OUT)
    parser.add_argument('names',nargs='*')
    args=parser.parse_args()
    for name in args.names or BUDGET:
        path=args.out/(name+'.model')
        data=pack_trainer(name)
        if args.check:assert path.read_bytes()==data,path
        else:path.write_bytes(data)


if __name__=='__main__':
    main()
