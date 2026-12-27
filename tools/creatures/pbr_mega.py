"""Retarget the supplied Hoenn/Sinnoh base clips to the supplied Mega designs.

The joint names and bone lengths differ between titles. Drive the low-poly
skin at its own pivots, with rigid rotations sampled from the corresponding
base joints. Unmatched details follow their closest animated parent.
"""
from contextlib import redirect_stdout
from io import StringIO
import io
from PIL import Image
from struct import unpack_from
import json
import numpy as np
import mega_models as za
from .pbr_poses import PoseDecoder
from stadium_models import encode_model

BASE={532:258,534:269,535:273,536:281,538:292,542:318,543:318,544:339,545:341}
FACES={532:655,534:625,535:730,536:805,538:720,542:765,543:790,544:745,545:725}
EXCLUDE={534:{'eye_b'},544:{'eff','right_mantle2','right_arm2'},545:{'cold'}}
SPLIT={532:{'body'},534:{'body'},535:{'body_a','body_b'},536:{'bigfeather','body'},
       538:{'horn','child','metal'},542:{'body','hair'},543:{'head','arm','leg'},
       544:{'body'},545:{'body'}}
HOVER={534:.11,536:.08,538:.13,545:.11}


def joints(i):
    table={}
    def pair(**names):
        for a,b,c in [('left','l','L'),('right','r','R')]:
            for src,key in names.items():
                table[a+'_'+src]=key.format(a=a,b=b,c=c,d=a.title())
    if i==532:
        table.update(waist='hip',spine_01='waist',spine_02='chest',head='head',
                     hips='hip')
        pair(arm_01='arm_{b}01',arm_02='arm_{b}02',hand='hand_{b}',
             leg_01='foot_{b}01',leg_02='foot_{b}02',foot='foot_{b}03')
    elif i==534:
        table.update(waist='body_f',jaw_01='ago1',jaw_02='ago2',tail='body_b3')
        pair(arm='hire_{b}1',hand='hire_{b}2')
    elif i==535:
        table.update(waist='koshi_body',spine='body_mune',neck='mune_head',
                     head='head_uago',lower_jaw='head_sago1',tail_01='koshi_o1')
        pair(arm='arm1_{b}',hand='arm2_{b}',leg='leg1_{b}',foot='leg2_{b}')
    elif i==536:
        table.update(waist='KosiN',neck_01='NeckAJnt',neck_02='NeckBJnt',
                     neck_03='NeckCJnt',head='HeadJnt',lower_jaw='BeakLN',
                     tail_01='OMAN',tail_04='OMBN')
        pair(leg_01='Leg{c}AJnt',leg_02='Leg{c}BJnt',foot='Foot{c}Jnt',
             wing_01='Wing{c}AN',wing_02='Wing{c}BN',wing_03='Wing{c}CN')
    elif i==538:
        table.update(waist='center',spine='head1',tail_01='o1',tail_02='o2',
                     tail_03='o3',tail_05='o4')
        pair(shoulder='{b}_leg',feeler_a_02='hip',feeler_b_02='hip',feeler_c_02='hip')
    elif i in (542,543):
        table.update(waist='hips',spine_01='chest',neck='neck',head='head',jaw='jaw',
                     tail_01='tail1',tail_02='tail2',tail_03='tail3',tail_04='tail4')
        pair(arm_01='{a}_arm',arm_02='{a}_fore',hand='{a}_hand',shoulder='{a}_shoulder',
             leg_01='{a}_upleg',leg_02='{a}_leg',foot='{a}_foot',toe='{a}_ball',
             ear_01='{a}_ear1',feeler_a_01='{a}_tassel_a1',feeler_b_01='{a}_tassel_b1')
    elif i==544:
        table.update(waist='hips',spine_01='spine1',spine_02='spine3',neck='neck',head='head')
        pair(arm_01='{d}_Arm',arm_02='{d}_ForeArm',hand='{d}_Hand',shoulder='{d}_Shoulder',
             leg_01='{d}_UpLeg',leg_02='{d}_Leg',foot='{d}_Foot')
    elif i==545:
        table.update(waist='hips',spine_01='spine1',spine_02='spine2',neck='neck',
                     head='head',tail_01='suso')
        pair(arm_01='{d}_Arm1',arm_02='{d}_Arm3',hand='{d}_Hand',cloth_a_01='{d}_Sode1')
    return table


class Source(za.Source):
    atlas=True

    def details(self):
        super().details()
        if self.iw==536:
            # Preserve the reference's pale sky-blue hue while separating
            # the small neck from similarly bright clouds on an NTSC frame.
            for key,image in self.pages.items():
                if '_body_' not in key:continue
                tex=np.array(image)
                r,g,b=tex[:,:,:3].astype(float).transpose(2,0,1)
                mask=(b>r+27)&(g>r+18)
                clouds=(abs(r-b)<9)&(r>=176)
                for bank,sky in ((self.pages,[98,176,212]),(self.alternate,[237,191,81])):
                    out=np.array(bank[key])
                    out[mask,:3]=np.rint(b[mask,None]*(np.array(sky)/200)).clip(0,255)
                    out[clouds,:3]=np.rint(r[clouds,None]*np.array([1.07,1.07,1.11])).clip(0,255)
                    bank[key]=Image.fromarray(out)
        if self.iw==535:
            # The diffuse texture on the volcano is solid black. Its light
            # comes from a separate scrolling lava map in the supplied ZIP.
            with za.ZipFile(za.SOURCE/'535.zip') as archive:
                for bank,variant in ((self.pages,''),(self.alternate,'_rare')):
                    name=next(key for key in bank if '_body_c_' in key)
                    path=name.split('_alb')[0]+variant+'_emn.png'
                    bank[name]=Image.open(io.BytesIO(archive.read(path))).convert('RGBA')
        for part in self.parts:
            xyz=part.p
            x,y,z=xyz.transpose(2,0,1)
            if self.iw==532 and '_body_b_' in part.page:
                # Fan the train back out of its straight-down bind pose.
                spread=np.clip((1.0-y)/1.34,0,1)
                x*=1+.47*spread
                y+=(-z*.52+.09)*spread
                z-=(.14-.18*z)*spread
                part.bone[:]='hips'
            if self.iw==536 and part.name=='bigfeather':
                # The two plumes attach at the back of the neck and tail.
                # Fold the upright fan backward so neither obscures the face.
                if '_body_b_' in part.page:
                    pivot=np.array([0,.62,.02])
                    r=za.rotation((-39,0,0))
                    part.p=(xyz-pivot)@r.T*[.86,.77,.77]+pivot
                    part.n=part.n@r.T
                else:
                    part.p=(xyz-[0,.5,-.25])*[.87,.76,.85]+[0,.5,-.25]
            if self.iw==536 and part.name in ('body','eye','hat','neckfeather'):
                if '_body_b_' in part.page:
                    z[:]=-.5+(z+.5)*.79
                    y[:]+=.44*np.sin((z+.50)*2.4)
                else:
                    height=np.clip((y-.47)/.38,0,1)
                    x*=1+height*.18
                    z+=height*.12
                    y+=height*.15
            if self.iw==538 and part.name=='metal':
                # Keep the arch and the attachment rings continuous. Only
                # the hanging chimes should swing with the base tail.
                part.bone[:]='spine'
            if self.iw in (542,543) and (part.name=='hair' and self.iw==542 or 'feeler' in part.name):
                # Curl the straight bind strands around the neck in two
                # separate arcs. Keep the secondary movement of the tassels.
                length=np.maximum(-z-.06,0)
                u=np.clip(length/(.50 if self.iw==542 else .92),0,1)
                x*=1+.22*np.sin(u*2.6)
                y-=length*(.27+.57*u)
                z+=length*(.10+.31*u*u)
            if self.iw==544 and 'mantle1' in part.name:
                weight=np.clip((1.16-y)/1.12,0,1)
                x*=.77
                z-=weight*(.51+.18*np.abs(x))
                y+=weight*.14

    def __init__(self,i,target):
        self.links=joints(i)
        self.face_target=target
        self.exclude=EXCLUDE.get(i,())
        self.split=SPLIT[i]
        super().__init__(i)
        assert self.links.keys()<=self.bones.keys(), (i,self.links.keys()-self.bones.keys())


def aim(line,target):
    a,b=za.normalize(line),za.normalize(target)
    x,y,z=np.cross(a,b)
    k=np.array([[0,-z,y],[z,0,-x],[-y,x,0]])
    return np.eye(3)+k+k@k/(1+a@b)


class Model(za.Mega):
    def __init__(self,src,folder,dex):
        super().__init__(src,None)
        self.dex=dex
        self.name=f'Mega {src.iw}'
        self.original=sum(len(p.p) for p in src.parts if p.name not in src.exclude)
        self.triangles=sum(map(len,self.tris.values()))
        p=self.decoder=PoseDecoder((folder/f'{dex:03}-0.sdr').read_bytes())
        names={n.rsplit(':',1)[-1]:j for j,n in enumerate(p.names)}
        assert set(src.links.values())<=names.keys(),(src.iw,set(src.links.values())-names.keys())
        self.tracks=[names[src.links[n]] for n in self.names[1:]]
        self.waist=self.tracks[0]
        assert self.names[1]=='waist'
        self.bind=p.bind_pose()[:,:,3]
        self.roles=['idle','attack','critical','hit','faint']
        if 'run' in p.clip_names and p.clips[p.clip_id('run')].length>=.2:
            self.roles.append('run')
        self.actions=[(n,255) for n in range(1,len(self.roles))]
        self.idle_point=self.path(p.skin('idle'))[0]
        self.rest=np.tile(np.eye(3),(len(self.names),1,1))
        # Gallade's reference forearms point toward the camera. Correct
        # their bind once before copying the sword strike from the base.
        if src.iw==544:
            for side in ('left','right'):
                a=self.names.index(side+'_arm_02')
                b=self.names.index(side+'_hand')
                self.rest[a]=aim(self.pivots[b]-self.pivots[a],
                        self.bind[self.tracks[b-1]]-self.bind[self.tracks[a-1]])
        self.min_y=self.raw[:,2].min()
        self.floor0=self.min_y-HOVER.get(src.iw,0)*self.height

    def path(self,skin):
        return skin[:,self.waist,:,:3]@self.bind[self.waist]+skin[:,self.waist,:,3]

    def poses(self,clip=0):
        # Use the polar rotation. Copying the original scale would stretch
        # the sleeves, dress and spikes whenever a limb changes length.
        skin=self.decoder.skin(self.roles[clip])
        a=skin[:,self.tracks,:,:3]
        u,_,v=np.linalg.svd(a)
        u[:,:,:,2]*=np.linalg.det(u@v)[:,:,None]
        orient=u@v@self.rest[1:]
        result=np.tile(np.eye(4)[:3],(len(skin),len(self.names),1,1))
        result[:,1:,:,:3]=orient
        path=self.path(skin)-self.idle_point
        path*=({536:.13,538:.13,545:.165}.get(self.species,.10))
        # Carry the base motion through the new proportions. Every child
        # pivots at its own joint in the parent's animated coordinate frame.
        result[:,0,:,3]=path
        for k in range(1,len(self.names)):
            parent=result[:,self.parents[k]]
            center=parent[:,:,:3]@self.pivots[k]+parent[:,:,3]
            result[:,k,:,3]=center-orient[:,k-1]@self.pivots[k]
        ground=np.einsum('fvj,vj->fv',result[:,self.raw[:,0].astype(int),1,:],
                         np.c_[self.raw[:,1:],np.ones(len(self.raw))]).min(axis=1)
        if self.species in HOVER and clip!=4:
            level=self.min_y+np.clip(path[:,1],-.06*self.height,.42*self.height)
        elif clip in (1,2,5):
            level=self.floor0+np.clip(path[:,1]-.08*self.height,0,.28*self.height)
        else:
            level=self.floor0
        result[:,:,1,3]+=(level-ground-self.floor0)[:,None]
        return result


def convert(arg):
    from pbr_models import SOURCE,SPEC
    i,requested,_,cache=arg
    budget=min(FACES[i],requested)
    for factor in (1,.9,.8,.68):
        try:
            src=Source(i,round(budget*factor))
            m=Model(src,SOURCE,SPEC[BASE[i]])
            message=StringIO()
            with redirect_stdout(message):
                blob,colors,common,pages=encode_model(m,lambda _,form,alt,k,image:
                                          za.form_image(m,form,alt,k,image))
            vertices=unpack_from('>H',blob,2)[0]
            if vertices>990 and factor>.8:continue
        except (AssertionError,OverflowError):
            if factor==.68:raise
            continue
        doc=dict(species=i,base=BASE[i],dex=m.dex,name=m.name,source=m.original,
                 triangles=m.triangles,pages=pages,common=common,colors=colors,
                 bytes=len(blob),roles=m.roles,bones=len(m.used),vertices=vertices)
        (cache/f'{i:03}.body').write_bytes(blob)
        (cache/f'{i:03}.json').write_text(json.dumps(doc,indent=2)+'\n',encoding='utf-8')
        return i,message.getvalue().strip()
