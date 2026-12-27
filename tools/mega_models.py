"""Low-poly battle forms derived from the supplied individual Mega reference ZIPs."""
from collections import Counter, defaultdict
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path
from zipfile import ZipFile
from urllib.parse import unquote
from itertools import chain
import argparse
import io
import math
import re
import xml.etree.ElementTree as ET

import numpy as np
from PIL import Image,ImageDraw

from stadium_models import ROOT, bank, idle, read_rom, read_stadium2, Model, GS_ARCHIVE, FORMS, cluster_triangles
from library import library, use_sdk_packages
use_sdk_packages('mesh')
import fast_simplification as simplify

SOURCE=library('build/model-sources/Mega')
BASE={form:base for base,variants in FORMS.items() for form in variants if 502<=form<=531 and form!=515}


def normalize(v):
    return v/np.maximum(1.e-8,np.linalg.norm(v,axis=-1,keepdims=True))


def array(node):
    stride=int(node.find('technique_common/accessor').get('stride'))
    return np.fromstring(node.findtext('float_array'),sep=' ').reshape(-1,stride)


@dataclass
class Piece:
    name: str
    page: str
    p: np.ndarray
    uv: np.ndarray
    n: np.ndarray
    bone: np.ndarray


def rotation(degrees):
    x,y,z=np.deg2rad(degrees)
    a,b,c=np.cos([x,y,z])
    s,t,u=np.sin([x,y,z])
    return np.array([[b*c,s*t*c-a*u,a*t*c+s*u],[b*u,s*t*u+a*c,a*t*u-s*c],[-t,s*b,a*b]])


def neutral(source):
    """Pose the export's bind skeleton before mesh simplification.

    Angles are in character axes: +Y upward, +Z toward the opponent.
    Separate closed/attack layers are handled by HIDE below.
    """
    i=source.iw
    angles={}
    def both(part,x=0,y=0,z=0):
        angles['left_'+part]=(x,y,z)
        angles['right_'+part]=(x,-y,-z)
    def chain(stem,items):
        for k,value in enumerate(items,1):
            angles[stem+'_%02d'%k]=value
    if i in (502,503,508,509,510,520,524,525,527,528,531):
        both('arm_01',y=-13,z=-30 if i in (508,509,524,525,527) else -17)
    if i==502:
        chain('tail',[(11,-6,0),(6,-11,0),(7,-12,0),(6,-10,0),(4,-8,0)])
        both('wing_a_01',z=15)
    if i==503:
        chain('tail',[(6,-7,0),(5,-9,0),(4,-7,0),(4,-8,0),(3,-9,0)])
        both('wing_01',z=12)
    if i==504:
        both('feeler_a_02',z=-19)
        both('feeler_b_02',x=18,z=-9)
        both('feeler_c_02',x=-18,z=-9)
    if i==506:
        both('arm_01',y=-30,z=-43)
        both('wing_a',y=-34)
        both('wing_b',y=-27)
        both('wing_c',y=-27)
    if i==507:
        both('wing_a_01',x=-18,y=15,z=46)
        angles['hair_c_04']=(23,6,0)
        angles['hair_c_08']=(19,8,0)
        angles['hair_c_11']=(19,-24,0)
    if i==508:
        both('tail_01',x=3,y=-58)
        both('tail_03',x=16,y=-12)
    if i==509:
        chain('tail',[(3,-22,0),(-5,-28,0),(-5,-33,0),(12,-25,0),(22,-19,0),
                      (19,-17,0),(18,-8,0),(34,-6,0),(26,-5,0),(4,-7,0)])
    if i==510:
        both('wing',y=21,z=5)
        both('ear_01',z=22)
        angles['head']=(12,0,0)
    if i==512:
        angles['feeler_b_01']=(23,0,-16)
        angles['feeler_b_07']=(-15,0,-9)
        chain('feeler_c',[(4,1,17)]*29)
        angles['root_jaw_b']=(39,0,0)
    if i==513:
        angles['head']=(11,0,0)
    if i==518:
        chain('spine_a',[(-58,0,0),(-12,0,0),(10,0,0),(23,0,0)])
        angles['head']=(27,0,0)
        chain('tail_a',[(0,-29,0),(10,-22,0),(8,-24,0),(13,-26,0)])
    if i==519:
        both('shoulder',z=24)
    if i==520:
        chain('tail',[(2,-21,0),(0,-22,0),(2,-31,0),(5,-25,0),(7,-24,0),(13,-19,0)])
        both('wing_a_01',y=24,z=-61)
        both('wing_a_02',z=-30)
        both('wing_a_04',z=-26)
    if i==521:
        both('arm_01',y=-14,z=-9)
        chain('tail',[(8,19,0),(13,18,0),(18,12,0),(19,5,0)])
    if i==522:
        chain('tail',[(-7,11,0),(-10,13,0),(-12,14,0),(-14,10,0),(-13,9,0),(-7,8,0),
                      (3,10,0),(15,12,0),(14,6,0)])
    if i==524:
        angles['cloth_01']=(-30,0,0)
        angles['cloth_02']=(-10,0,0)
        angles['jaw']=(47,0,0)
    if i==526:
        chain('spine',[(-66,-15,0),(-19,8,0),(2,17,0),(28,8,0)])
        angles['jaw']=(4,0,0)
        chain('tail',[(4,-34,0),(8,-35,0),(10,-28,0)])
    if i in (527,528):
        both('arm_01',y=-32,z=-21)
    if i==529:
        both('shoulder',z=9)
    if i==530:
        chain('tail',[(5,-14,0),(14,-6,0),(14,0,0),(13,0,0),(13,0,0),(14,0,0)])
    deform={None:np.eye(4)}
    for name,pivot in source.bones.items():
        matrix=np.eye(4)
        scale=1.
        if i==502 and name=='tail_01':scale=.84
        if i==503 and name=='tail_01':scale=.62
        if i==504 and name=='feeler_b_03':scale=1.38
        if i==504 and name=='feeler_a':scale=.83
        if i==507 and name=='hair_c_03':scale=.67
        if i==508 and name.endswith('tail_01'):scale=.61
        if i==509 and name=='tail_01':scale=.81
        if i==511 and name.endswith(('feeler_b','feeler_c')):scale=1.28
        if i==512 and name=='root_feeler':scale=.58
        if i==512 and name=='root_jaw_b':scale=1.68
        if i==520 and name=='tail_01':scale=.72
        if name in angles or scale!=1:
            matrix[:3,:3]=rotation(angles.get(name,(0,0,0)))*scale
            matrix[:3,3]=pivot[:3,3]-matrix[:3,:3]@pivot[:3,3]
        if i==512 and name=='root_feeler':
            matrix[:3,3]+=[.18,-.37,.58]
        deform[name]=deform[source.parents[name]]@matrix
        if i==509 and name=='tail_10':
            # Present the flat face of the bolt toward the opponent.
            point=(deform[name]@pivot)[:3,3]
            turn=rotation((-25,48,-25))
            deform[name][:3,:3]=turn@deform[name][:3,:3]
            deform[name][:3,3]=point+turn@(deform[name][:3,3]-point)
        if i==526 and name=='head':
            # Keep the jaw horizontal even when the spine is tightly coiled.
            point=(deform[name]@pivot)[:3,3]
            deform[name][:3,:3]=rotation((-3,-7,0))
            deform[name][:3,3]=point-deform[name][:3,:3]@pivot[:3,3]
        if i==518 and re.match(r'(left|right)_feeler_a_0[1-7]$',name):
            # The export has four-metre straight barbels. Guide each link
            # around the cheek and curl the tip below the mouth.
            directions=[(1,-.08,.5),(.71,-.56,.48),(.12,-.94,.31),(-.5,-.94,.24),
                        (-.46,-.82,.42),(.2,-.77,.26),(.63,-.12,-.44)]
            aim=np.array(directions[int(name[-1])-1])
            if name.startswith('right'):
                aim[0]*=-1
            origin=(deform[name]@pivot)[:3,3]
            child=name[:-1]+str(1+int(name[-1]))
            axis=normalize(source.bones[child][:3,3]-pivot[:3,3])
            target=normalize(aim)
            x,y,z=np.cross(axis,target)
            k=np.array([[0,-z,y],[z,0,-x],[-y,x,0]])
            deform[name][:3,:3]=.64*(np.eye(3)+k+k@k/(1+axis@target))
            deform[name][:3,3]=origin-deform[name][:3,:3]@pivot[:3,3]
    for name in source.bones:
        source.bones[name]=deform[name]@source.bones[name]
    return deform


class Source:
    """Read just the authored triangles, material images and bind skeleton."""
    def __init__(self,iw,root=SOURCE):
        self.iw=iw
        self.parents={}
        self.bones={}
        self.parts=[]
        self.pages={}
        self.alternate={}
        with ZipFile(root/f'{iw}.zip') as archive:
            dae,=(q for q in archive.namelist() if q.endswith('.dae'))
            data=ET.fromstring(archive.read(dae))
            for node in data.iter():
                node.tag=node.tag.split('}')[-1]
            self.skeleton(data)
            self.neutral=neutral(self)
            self.read_pages(data,archive)
            self.read_mesh(data)
            self.details()

    def details(self):
        # The smallest features of the high-resolution references would
        # otherwise disappear at the cartridge's 320x240 output resolution.
        if self.iw==502:
            # Lift the blue membrane out of the charcoal silhouette at 240p.
            for key,image in self.pages.items():
                if '_body_b_' not in key:continue
                tex=np.array(image)
                r,g,b=tex[:,:,:3].astype(float).transpose(2,0,1)
                mask=(b-r>44)&(b>g+19)&(r<60)
                tex[mask,:3]=np.rint(b[mask,None]*np.array([.29,.88,1.31])).clip(0,255)
                self.pages[key]=Image.fromarray(tex)
        if self.iw==518:
            for part in self.parts:
                for side in ('left','right'):
                    names=[f'{side}_feeler_a_{j:02d}' for j in range(1,9)]
                    mask=np.isin(part.bone,names)
                    if not mask.any():
                        continue
                    line=np.array([self.bones[n][:3,3] for n in names])
                    edge=np.diff(line,axis=0)
                    rel=part.p[mask][:,None]-line[:-1]
                    t=(np.einsum('ijk,jk->ij',rel,edge)/(edge**2).sum(axis=1)).clip(0,1)
                    r=rel-edge*t[:,:,None]
                    off=r[np.arange(len(r)),(r*r).sum(axis=-1).argmin(axis=1)]
                    part.p[mask]+=.048*normalize(off)
        if self.iw==526:
            # The satellite pieces are stored as a sheet of flat shards
            # on the floor. Mount the six large and six smaller fragments
            # on a tilted orbit using the original root pivot.
            origin=np.array([0.,2.,-1.25])
            self.bones['root_feeler_02'][:3,3]=origin
            for part in self.parts:
                if part.name!='feeler':
                    continue
                keep=np.isin(part.bone[:,0],[f'feeler_{q}_0{j}' for q in 'gikmoq' for j in (1,3)])
                part.p,part.n,part.bone,part.uv=part.p[keep],part.n[keep],part.bone[keep],part.uv[keep]
                for n in sorted(set(part.bone.flat)):
                    mask=part.bone==n
                    q='gikmoq'.index(n[7])
                    small=n.endswith('3')
                    angle=(q+(.17 if small else 0))*math.pi/3
                    r=2.25 if small else 2.12
                    loc=origin+[r*math.cos(angle),.54*math.cos(angle)+(.3 if small else 0),r*math.sin(angle)]
                    turn=rotation((69,math.degrees(angle)-36,29 if small else -18))
                    part.p[mask]=(part.p[mask]-part.p[mask].mean(axis=0))@turn.T*(.66 if small else .54)+loc
                    part.n[mask]=part.n[mask]@turn.T

    def skeleton(self,root):
        def walk(parent,node,transform):
            if node.get('type')=='JOINT':
                name=node.get('sid') or node.get('name')
                local=np.fromstring(node.findtext('matrix'),sep=' ').reshape(4,4)
                transform=transform@local
                self.bones[name]=transform
                self.parents[name]=parent
                parent=name
            for child in node.findall('node'):
                walk(parent,child,transform)
        walk(None,root.find('library_visual_scenes/visual_scene'),np.eye(4))

    def read_pages(self,root,archive):
        filenames={q.get('id'):Path(unquote(q.findtext('init_from'))).name
                   for q in root.findall('.//library_images/image')}
        effects={q.get('id'):filenames[q.findtext('.//surface/init_from')]
                 for q in root.findall('.//library_effects/effect') if q.find('.//surface/init_from') is not None}
        self.materials={q.get('id'):effects[q.find('instance_effect').get('url')[1:]]
                        for q in root.findall('library_materials/material')}
        files={Path(q).name:q for q in archive.namelist()}
        def read(filename):
            return Image.open(io.BytesIO(archive.read(files[filename]))).convert('RGBA')
        for filename in sorted(set(self.materials.values())):
            self.pages[filename]=read(filename)
            alternate=filename.replace('_alb','_rare_alb')
            if alternate not in files:
                match=alternate.partition(' (')[0]
                alternate=next((p for p in files if match in p and p.endswith('.png')),filename)
            self.alternate[filename]=read(alternate)

    def read_mesh(self,root):
        skin={node.get('source')[1:]:node for node in root.findall('library_controllers/controller/skin')}
        for g in root.findall('library_geometries/geometry'):
            if g.get('name').endswith('_uv1'):
                continue
            name=g.get('name')[13:].split('_mesh_shape')[0]
            mesh=g.find('mesh')
            arrays={src.get('id'):array(src) for src in mesh.findall('source')}
            vertex=mesh.find('vertices/input[@semantic="POSITION"]')
            positions=arrays[vertex.get('source')[1:]]
            joints=skin[g.get('id')]
            sources={src.get('id'):src for src in joints.findall('source')}
            weights=joints.find('vertex_weights')
            joint_list=sources[weights.find('input[@semantic="JOINT"]').get('source')[1:]]
            names=joint_list.findtext('Name_array').split()
            assert set(names)<=self.bones.keys(),(g.get('id'),set(names)-self.bones.keys())
            weight_list=sources[weights.find('input[@semantic="WEIGHT"]').get('source')[1:]]
            values=array(weight_list)[:,0]
            idx=np.fromstring(weights.findtext('v'),dtype=int,sep=' ').reshape(-1,2)
            counts=np.fromstring(weights.findtext('vcount'),dtype=int,sep=' ')
            deform=np.stack([self.neutral[n] for n in names])
            skinning=np.zeros((len(counts),4,4))
            np.add.at(skinning,np.repeat(np.arange(len(counts)),counts),
                      deform[idx[:,0]]*values[idx[:,1],None,None])
            skinning[counts==0]=np.eye(4)
            positions=np.einsum('vij,vj->vi',skinning[:,:3,:3],positions)+skinning[:,:3,3]
            influences=[]
            at=0
            for count in counts:
                row=idx[at:at+count]
                j=0 if not count else row[values[row[:,1]].argmax(),0]
                influences.append(names[j])
                at+=count
            influences=np.array(influences,dtype=object)
            assert len(influences)==len(positions)
            for tri in mesh.findall('triangles'):
                page=self.materials[tri.get('material')]
                inputs=tri.findall('input')
                width=1+max(int(q.get('offset')) for q in inputs)
                triples=np.fromstring(tri.findtext('p'),dtype=np.int32,sep=' ').reshape(-1,3,width)
                def attr(semantic):
                    spec=next(q for q in inputs if q.get('semantic')==semantic)
                    indices=triples[:,:,int(spec.get('offset'))]
                    if semantic=='VERTEX':
                        return indices
                    return arrays[spec.get('source')[1:]][indices]
                vi=attr('VERTEX')
                uv=attr('TEXCOORD')
                uv[:,:,1]=1-uv[:,:,1]
                normal=np.einsum('fvij,fvj->fvi',skinning[vi,:,:][:,:,:3,:3],attr('NORMAL'))
                self.parts.append(Piece(name,page,positions[vi],uv,normalize(normal),influences[vi]))


# Select visible variants. The supplied archives also include mutually
# exclusive folded wings, closed cannons and alternate mouth models.
HIDE={
    # Billboard flames follow the same joints instead of baking stiff meshes.
    502:{'fire_a','fire_b'},503:{'fire'},
    505:{'right_armclosed','left_armclosed','closed'},
    507:{'leg_b','r_wing_b','l_wing_b'},
    508:{'tail_c','tail_b'},
    509:{'rip_b','rip_c'},
    510:{'eyelash'},
    512:{'eye_a','mouth_a','teeth_a'},
    513:{'eye_b','eyelid'},
    524:{'arm_b'},
}
FACES={502:735,503:660,504:815,505:668,506:560,507:590,511:670,512:689,
       513:678,518:765,524:730,526:790,527:695,530:650}


def samples(original,query):
    """Index nearest surface samples in small batches, bounding peak RAM."""
    # Squared-distance query in the original export's units.
    old=np.asarray(original,dtype=np.float32)
    norm=(old*old).sum(axis=1)
    d=np.asarray(query,dtype=np.float32)
    indices=[]
    for q in np.array_split(d,len(d)//96+1):
        score=np.einsum('ij,kj->ik',q,old)
        score*=-2
        score+=norm
        indices.append(score.argmin(axis=1))
    return np.concatenate(indices)


def budget(parts,target):
    values=np.zeros((len(parts),3))
    for j,part in enumerate(parts):
        a,b,c=part.p.transpose(1,0,2)
        surface=np.linalg.norm(np.cross(b-a,c-a),axis=1).sum()
        values[j]=(surface**.64,len(a)**.78,1)
    ideal=(values/np.maximum(1e-8,values.sum(axis=0)))@np.array([.52,.39,.09])*target
    weights=np.array([min(len(p.p),max(8,round(v)))for v,p in zip(ideal,parts)])
    for k,p in enumerate(parts):
        if 'eye' in p.page:
            weights[k]=min(len(p.p),max(14,min(30,round(len(p.p)*.27))))
        elif len(p.p)==60 and str(p.bone[0,0]).endswith(('feeler_b','feeler_c')):
            weights[k]=36
    return weights


def reduce(part,count,edges=False):
    src=part.p.reshape(-1,3)
    points,ids=np.unique(src.round(6),axis=0,return_inverse=True)
    indices=ids.reshape(-1,3).astype(np.int32)
    if count<len(indices):
        scale=100./max(.00001,np.ptp(points,axis=0).max())
        points,indices=simplify.simplify(points*scale,indices,target_count=int(count),preserve_border=edges)
        points=points/scale
    if not len(indices):
        return None
    nearest=samples(src,points)
    p=points[indices]
    n=normalize(part.n.reshape(-1,3)[nearest])[indices]
    bone=part.bone.flatten()[nearest][indices]
    if 'eye' in part.page:
        uv=part.uv.reshape(-1,2)[nearest][indices]
    else:
        # Each reduced face samples the original surface, so a texture
        # chart boundary cannot streak across an unrelated limb.
        idx=samples(part.p.mean(axis=1),p.mean(axis=1))
        uv=part.uv[idx].mean(axis=1)[:,None,:].repeat(3,axis=1)
    return Piece(part.name,part.page,p,uv,n,bone)


def read_inks(image,uv):
    pixels=np.asarray(image)
    points=(uv*[image.width,image.height]).astype(int).clip(0,[image.width-1,image.height-1])
    return pixels[points[:,1],points[:,0],:3]


def cluster(inks,limit=60):
    """Quantize normal/rare colors together so they share UVs and geometry."""
    data=inks.astype(float)
    centers=[data[0]]
    error=np.full(len(data),np.inf)
    for _ in range(limit-1):
        error=np.minimum(error,((data-centers[-1])**2).sum(axis=1))
        if error.max()<28**2:
            break
        centers.append(data[error.argmax()])
    centers=np.stack(centers)
    for _ in range(4):
        labels=((data[:,None]-centers)**2).sum(axis=2).argmin(axis=1)
        for j in range(len(centers)):
            if (labels==j).any():
                centers[j]=data[labels==j].mean(axis=0)
    return labels,centers.round().clip(0,255).astype('uint8')


def shells(faces):
    """Separate disconnected pieces, especially the small props and eyes."""
    points,ix=np.unique(faces.reshape(-1,3).round(5),axis=0,return_inverse=True)
    ids=ix.reshape(-1,3)
    labels=np.arange(len(points))
    while True:
        before=labels.copy()
        minima=labels[ids].min(axis=1)
        for j in range(3):
            np.minimum.at(labels,ids[:,j],minima)
        labels=labels[labels]
        if np.array_equal(labels,before):
            break
    groups=labels[ids[:,0]]
    return [np.flatnonzero(groups==g) for g in np.unique(groups)]

def separate(parts):
    src=joined(parts)
    out=[]
    for ids in shells(src.p):
        if len(ids)<3:
            continue
        idx=0
        group=[]
        for p in parts:
            keep=ids[(ids>=idx)&(ids<idx+len(p.p))]-idx
            if len(keep):
                group.append(Piece(p.name,p.page,p.p[keep],p.uv[keep],p.n[keep],p.bone[keep]))
            idx+=len(p.p)
        out.append(group)
    return out

def joined(parts):
    data=[np.concatenate([getattr(p,key) for p in parts]) for key in ('p','uv','n','bone')]
    return Piece(parts[0].name,parts[0].page,*data)


def reduce_body(parts,count):
    source=joined(parts)
    low=reduce(source,count,source.name in ('wing_front','wing_back'))
    if low is None:
        return []
    ids=samples(source.p.mean(axis=1),low.p.mean(axis=1))
    reduced=[]
    first=0
    for part in parts:
        mask=(ids>=first)&(ids<first+len(part.p))
        first+=len(part.p)
        if mask.any():
            reduced.append(Piece(part.name,part.page,low.p[mask],low.uv[mask],low.n[mask],low.bone[mask]))
    return reduced


def surface_patches(original,piece,pages):
    """Bake tiny per-face texture patches across the source UV seams."""
    src=original.p
    # Search the closest points on nearby source faces, accounting for
    # both sides of thin wings. Neighboring probes remain on the same material.
    query=piece.p.mean(axis=1).astype('float32')
    pos=src.mean(axis=1).astype('float32')
    dist=(pos*pos).sum(axis=1)-2*np.einsum('ij,kj->ik',query,pos)+(query*query).sum(axis=1)[:,None]
    k=min(24,len(src))
    candidates=np.argpartition(dist,k-1,axis=1)[:,:k]
    a,b,c=src[candidates].transpose(2,0,1,3)
    u,v=b-a,c-a
    x,y=np.meshgrid(np.arange(4)/3,np.arange(4)/3)
    take=x+y<=1.001
    bary=np.stack((1-x-y,x,y),axis=2)[take]
    probe=np.einsum('iv,fvj->fij',bary,piece.p)
    r=probe[:,:,None,:]-a[:,None,:,:]
    def dot(a,b):
        return np.einsum('...i,...i->...',a,b)
    uu,uv,vv=dot(u,u),dot(u,v),dot(v,v)
    ru,rv=dot(r,u[:,None]),dot(r,v[:,None])
    det=np.maximum(1.e-17,uu*vv-uv*uv)
    t=(ru*vv[:,None]-rv*uv[:,None])/det[:,None]
    w=(rv*uu[:,None]-ru*uv[:,None])/det[:,None]
    # Closest projected barycentric position, sliding back to the edges
    # for samples that cross the far side of a source triangle.
    far=t+w>1
    along=((rv-ru+(uu-uv)[:,None])/np.maximum(1.e-17,(uu+vv-2*uv))[:,None]).clip(0,1)
    s=np.where(far,1-along,np.where(w<0,ru/np.maximum(1.e-17,uu)[:,None],t)).clip(0,1)
    z=np.where(far,along,np.where(t<0,rv/np.maximum(1.e-17,vv)[:,None],w)).clip(0,1)
    error=r-u[:,None]*s[:,:,:,None]-v[:,None]*z[:,:,:,None]
    scale=np.mean(((piece.p-piece.p.mean(axis=1)[:,None])**2).sum(axis=2),axis=1)
    facing=dot(normalize(piece.n.mean(axis=1))[:,None],normalize(original.n.mean(axis=1))[candidates])
    score=dot(error,error)+(.12*scale[:,None]*(1-facing)**2)[:,None]
    f,h=np.indices(score.shape[:2])
    q=score.argmin(axis=2)
    bc=np.stack([1-s-z,s,z],axis=3)[f,h,q]
    tex=original.uv[candidates[f,q]]
    uv=np.einsum('fmi,fmij->fmj',bc,tex).clip(0,1)
    inks=np.concatenate([read_inks(bank[piece.page],uv.reshape(-1,2)) for bank in pages],axis=1)
    return inks.reshape(len(piece.p),10,6)


def painted_atlas(source,body,stadium=None):
    # A single 4 KiB RGBA16 page per actor, shared UVs for both palettes.
    # Flat faces use one of 64 swatches. Spend 4x4 patches on the largest
    # details such as stripes, spots, teeth, cuffs and wing gradients.
    raw=defaultdict(list)
    for p in source.parts:
        raw[p.name,p.page].append(p)
    groups={k:joined(group) for k,group in raw.items()}
    dots=np.concatenate([surface_patches(groups[p.name,p.page],p,(source.pages,source.alternate))
                         for p in body])
    center=dots[:,5].astype(float)
    area=np.concatenate([np.linalg.norm(np.cross(p.p[:,1]-p.p[:,0],p.p[:,2]-p.p[:,0]),axis=1)
                         for p in body])
    score=area*((dots-center[:,None,:])**2).mean(axis=(1,2))
    cells={505:78,507:62,518:69,526:55}.get(source.iw,84)
    active=np.argsort(-score,kind='stable')[:cells]
    active=active[score[active]>area.mean()*16**2]
    labels,centers=cluster(center,64)
    atlas=np.zeros((64,32,6),dtype='uint8')
    palette=np.zeros((64,6),dtype='uint8')
    palette[:len(centers)]=centers
    atlas[48:]=palette.reshape(8,8,6).repeat(2,axis=0).repeat(4,axis=1)
    flat=np.column_stack([labels%8*4+2,labels//8*2+49])
    uv=flat[:,None,:].repeat(3,axis=1).astype(float)
    points=np.array([[.58,.58],[3.42,.58],[.58,3.42]])
    index=np.array([[0,1,2,3],[4,5,6,3],[7,8,6,6],[9,8,8,6]])
    for j,pos in enumerate(active):
        x,y=j%8*4,j//8*4
        atlas[y:y+4,x:x+4]=dots[pos,index]
        uv[pos]=[x,y]+points
    if stadium is not None:
        from creatures.mega_materials import decorate
        decorate(stadium,source.iw,body,atlas,uv,labels,centers,active)
    elif source.iw in (532,536):
        from creatures.mega_finish import plumage
        plumage(source.iw,body,atlas,uv,len(active))
    at=0
    for piece in body:
        piece.uv=uv[at:at+len(piece.p)]/[32,64]
        piece.page=0
        at+=len(piece.p)
    return tuple({0:Image.fromarray(atlas[:,:,i:i+3]).convert('RGBA')} for i in (0,3))


def low(source,stadium=None):
    iw=source.iw
    parts=[p for p in source.parts if p.name not in getattr(source,'exclude',HIDE.get(iw,()))]
    if iw==510:
        parts=[p for p in parts if p.name!='eye' or 'eye' in p.page]
    grouped=defaultdict(list)
    for j,p in enumerate(parts):
        key=j if 'eye' in p.page else p.name
        grouped[key].append(p)
    groups=[]
    for key,group in grouped.items():
        split=not isinstance(key,int) and iw in (504,505,506,510,511,512,513,517,518,524,526,527,528)
        groups.extend(separate(group) if split or key in getattr(source,'split',()) else (group,))
    counts=budget([joined(g) for g in groups],getattr(source,'face_target',FACES.get(iw,620)))
    pieces=[]
    for group,n in zip(groups,counts):
        name=group[0].name
        size=sum(len(p.p) for p in group)
        if iw==504:
            if name=='body' and size>2000:n=380
            elif name in ('smallflower','ivy','leaf','palm'):n=max(8,round(n*.72))
        elif iw==505 and name=='canon':n=90
        elif iw==518:
            if name=='body' and size>3000:n=350
            elif size in (644,318):n=max(20,round(n*.71))
            if name=='body' and size==318:n=50
        elif iw==526:
            if name=='head':n=315
            if name=='feeler':n=8
            if name in ('bodydia','body'):n=max(10,round(n*.72))
        if 'eye' in group[0].page:
            p=reduce(group[0],n)
            if p is not None:
                center=source.bones.get('head',np.eye(4))[:3,3]
                side=normalize(p.p.mean(axis=(0,1))-center)
                p.p+=(.08*np.ptp(p.p.reshape(-1,3),axis=0).max())*side
                if iw==510:
                    c=p.p.mean(axis=(0,1))
                    p.p=(p.p-c)*[1.96,1.5,1.5]+c+[.031*np.sign(c[0]),-.016,.045]
                if iw==512:
                    c=p.p.mean(axis=(0,1))
                    p.p=(p.p-c)@rotation((-27,0,0)).T+c+[.009*np.sign(c[0]),-.118,.082]
                if iw in (532,536):
                    from creatures.mega_finish import eye
                    eye(iw,p)
                pieces.append(p)
        else:
            pieces.extend(reduce_body(group,n))
    body=[p for p in pieces if 'eye' not in p.page]
    eyes=[p for p in pieces if 'eye' in p.page]
    if iw in BASE or getattr(source,'atlas',False):
        normal,shiny=painted_atlas(source,body,stadium)
    else:
        inks=np.concatenate([np.column_stack([read_inks(bank[p.page],p.uv[:,0]) for bank in
                             (source.pages,source.alternate)])for p in body])
        labels,centers=cluster(inks)
        first=0
        for p in body:
            ids=labels[first:first+len(p.p)]
            uv=(np.column_stack([ids%8,ids//8])+.5)/8
            p.uv=uv[:,None,:].repeat(3,axis=1)
            p.page=0
            first+=len(p.p)
        normal={}
        shiny={}
        for offset,table in ((0,normal),(3,shiny)):
            rgb=np.zeros((64,4),dtype='uint8')
            rgb[:,:3]=centers[0,offset:offset+3]
            rgb[:len(centers),:3]=centers[:,offset:offset+3]
            rgb[:,3]=255
            tex=Image.fromarray(rgb.reshape(8,8,4))
            table[0]=tex.resize((32,32),Image.Resampling.NEAREST)
    lookup={}
    for eye in eyes:
        name=eye.page
        if name not in lookup:
            j=lookup[name]=1+len(lookup)
            normal[j]=source.pages[name].resize((32,32),Image.Resampling.LANCZOS)
            shiny[j]=source.alternate[name].resize((32,32),Image.Resampling.LANCZOS)
        eye.page=lookup[name]
    return pieces,normal,shiny

def rotations(x,y,z):
    """Vectorized intrinsic rotations around the posed reference pivots."""
    a,b,c=np.deg2rad(np.broadcast_arrays(x,y,z))
    ca,cb,cc=np.cos([a,b,c])
    sa,sb,sc=np.sin([a,b,c])
    return np.stack([cb*cc,sa*sb*cc-ca*sc,ca*sb*cc+sa*sc,
                     cb*sc,sa*sb*sc+ca*cc,ca*sb*sc-sa*cc,
                     -sb,sa*cb,ca*cb],axis=-1).reshape(-1,3,3)


class Guide:
    """Extract the aggregate motion of the low-poly Stadium base rig.

    The Mega skeletons have different bone layouts and proportions. Use
    the nearest rigid fit of the base skin to carry their timing, direction
    and vertical movement. Local gestures follow the actual new pivots.
    """
    def __init__(self,model):
        self.model=model
        self.points=np.array(sorted({v[:4] for group in model.tris.values()
                                     for t in group for v in t}))
        idle=self.pose(0)
        self.height=np.ptp(idle[:,:,1])
        self.still=idle[0]
        self.center=self.still.mean(axis=0)

    def pose(self,clip):
        matrices=self.model.poses(clip)
        p=self.points
        joints=p[:,0].astype(int)
        xyz=np.einsum('fvij,vj->fvi',matrices[:,joints,:,:3],p[:,1:])
        return xyz+matrices[:,:,:,3][:,joints]

    def sample(self,clip):
        xyz=self.pose(clip)
        center=xyz.mean(axis=1)
        covariance=np.einsum('fvi,vj->fij',xyz-center[:,None,:],self.still-self.center)
        u,_,v=np.linalg.svd(covariance)
        u[:,:,2]*=np.linalg.det(u@v)[:,None]
        orientation=u@v
        offsets=(center-self.center)/self.height
        return orientation,offsets


def drivers(src):
    # Collapse redundant subchains into articulated roots on the actual
    # source armature. A single packed matrix then serves a whole segment.
    keep={'waist','spine','spine_01','head','jaw','lower_jaw','root_jaw_b',
          'neck','neck_01','tail','tail_01','tail_03','tail_06','tail_10',
          'hair_c_04','hair_c_09','cloth_01','root_feeler','feeler_b_05'}
    for side in ('left_','right_'):
        keep.update(side+n for n in ('leg','leg_a','leg_01','leg_02','arm','arm_01','arm_02',
                                     'wing','wing_01','wing_a','wing_a_01','wing_b','wing_c',
                                     'wing_a_03','ear_01','tail_01'))
    if src.iw==511:
        keep.update({'left_feeler_b','left_feeler_c','right_feeler_b','right_feeler_c','center_feeler_b'})
    if src.iw in (518,526):
        keep.update('spine_%s%02d'%('a_' if src.iw==518 else '',n)for n in range(1,5))
        keep.update(f'tail_a_{n:02d}'for n in (1,3,5,7))
    if src.iw==526:
        keep.add('root_feeler_02')
    if hasattr(src,'links'):
        keep=set(src.links)
    names=['origin']
    parents=[-1]
    mapping={None:0}
    for name,parent in src.parents.items():
        j=mapping[parent]
        if name in keep:
            parents.append(j)
            j=len(names)
            names.append(name)
        mapping[name]=j
    return names,parents,mapping


def local_angles(i,name,t,cycle,action,drive):
    side=1 if name.startswith('left') else -1
    stem=re.sub('^(left|right)_','',name)
    attack=action in (1,2,5)
    recoil=action==3
    faint=action==4
    lift=np.sin(cycle)
    swing=np.sin(cycle+.84)
    pulse=drive if attack else -drive*.48 if recoil else drive*.5
    x,y,z=0.,0.,0.
    if stem=='head' or stem=='root_jaw_b':
        x=-3*lift+11*pulse
        y=3*swing+(13 if action==2 else 3)*pulse
        if faint:x=x+16*drive
    elif stem.startswith('neck'):
        x=2.2*swing-6*pulse
        y=3*lift
    elif stem in ('jaw','lower_jaw'):
        x=(18 if attack else 4)*drive
    elif stem.startswith('spine'):
        x=1.7*lift+6*pulse
        y=2.2*swing-5*pulse
        if i in (518,526):
            n=int(stem[-2:])
            x=2*np.sin(cycle+n*.6)+1.5*pulse
            y=4*np.sin(cycle+n*.44)+3*pulse
    elif stem.startswith('tail') or stem.startswith('hair_c'):
        n=int(stem[-2:]) if stem[-2:].isdigit() else 0
        x=4*np.sin(cycle-.46*n)+6*pulse
        y=(10 if i not in (518,526) else 6)*np.sin(cycle-.31*n)-9*pulse
        if i==508:y=y*side
    elif stem.startswith('ear'):
        z=side*(3*lift+8*pulse)
    elif stem.startswith('arm'):
        x=-10*lift+(20 if side==1 else -14)*pulse
        y=-side*(4*swing+(43 if side==1 else 9)*pulse)
        z=side*(4*lift+8*pulse)
        if stem=='arm_02':
            x=x*.55
            y=y*.36
            z=-z*.85
        if i==511:
            z=side*(4*lift+22*pulse)
    elif stem.startswith('leg'):
        if recoil:
            steps=np.sin(t*4*math.pi)*np.sin(math.pi*t)
            x=side*18*steps
            if stem=='leg_02':x=-x*.9
        elif i in (506,507,510,511,517,519,520,522,527):
            x=side*6*lift+5*pulse
        elif attack:
            x=side*7*pulse
    elif stem.startswith('wing'):
        fast=i in (506,517,527)
        beats=4 if fast else 2 if i in (507,519) else 1
        spread=28 if fast else 22 if i in (502,503,507,519) else 12
        z=side*(spread*np.sin(beats*cycle)+17*pulse)
        y=side*5*swing
        if stem.endswith('03'):
            z=side*12*np.sin(beats*cycle-.55)
    elif i==526 and name=='root_feeler_02':
        y=25*lift+72*pulse
        z=8*swing
    elif stem.startswith('cloth') or stem.startswith('feeler') or name=='root_feeler':
        x=5*swing+6*pulse
        y=side*(5*lift+7*pulse)
    return rotations(x,y,z)


class Mega:
    reduce_mesh=staticmethod(low)
    pbr=True
    mirror=()
    mirror_t=()
    closed={}
    channels={}
    fire=None
    def __init__(self,src,model):
        self.species=src.iw
        self.name='mega_'+str(src.iw)
        self.variants={512:[551],526:[550]}.get(src.iw,[])
        self.guide=Guide(model) if model else None
        self.actions=[(row[0],255) for row in model.actions] if model else []
        self.names,self.parents,mapping=drivers(src)
        self.pivots=np.array([src.bones.get(n,np.eye(4))[:3,3] for n in self.names])
        # This class also fits several unrelated rigs. Only the original
        # Stadium-backed Mega sources have a matching parent material set.
        if type(self) is Mega and type(src) is Source and src.iw in BASE and getattr(model,'species',0)==BASE[src.iw]:
            pieces,self.textures,self.shiny=low(src,model)
        else:
            pieces,self.textures,self.shiny=self.reduce_mesh(src)
        self.tris=defaultdict(list)
        all_points=np.concatenate([p.p.reshape(-1,3) for p in pieces])
        self.height=np.ptp(all_points[:,1])
        self.center=all_points.mean(axis=0)
        for part in pieces:
            page=self.textures[part.page]
            for points,ns,uvs,bs in zip(part.p,part.n,part.uv,part.bone):
                tri=[]
                for p,n,uv,b in zip(points,ns,uvs,bs):
                    xyz=tuple(np.round(p,6))
                    normal=tuple(np.rint(n*127).astype(int))
                    st=tuple(np.rint(uv*np.array(page.size)*32).astype(int))
                    tri.append((mapping[b],*xyz,*st,*normal))
                self.tris[part.page].append(tuple(tri))
        if src.iw in BASE or getattr(src,'atlas',False):
            for k,tris in self.tris.items():
                self.tris[k]=cluster_triangles(tris)
        self.raw=np.array(sorted({v[:4] for group in self.tris.values() for t in group for v in t}))
        self.used=sorted(set(self.raw[:,0].astype(int)))
        self.floor=self.raw[:,2].min()

    def poses(self,clip=0):
        # The reference mesh is already in world-space bind coordinates.
        # Apply the original base body path, then articulate the details
        # around the supplied shoulder, neck, tail and wing pivots.
        base,offset=self.guide.sample(clip)
        frames=len(base)
        t=np.linspace(0,1,frames,endpoint=bool(clip))
        phase=2*math.pi*t
        action=next((k+1 for k,a in enumerate(self.actions) if a[0]==clip),0)if clip else 0
        if not clip:
            drive=np.zeros(frames)
        elif action==4:
            drive=np.clip((t-.13)/.64,0,1)
            drive=drive*drive*(3-2*drive)
        else:
            strength=np.linalg.norm(offset-offset[0],axis=1)
            drive=.52*np.sin(math.pi*t)**1.3+.48*strength/max(.001,strength.max())
            drive[[0,-1]]=0
        # Very different proportions should not copy the base's scale
        # distortion or barrel roll. Limit a large turn by blending the
        # rigid fit toward upright then projecting back onto SO(3).
        weight=.3 if action else .25
        u,_,v=np.linalg.svd(base*weight+(1-weight)*np.eye(3))
        turn=u@v
        if action==4:
            turn=rotations(9*drive,3*drive,-73*drive)@turn
        elif action in (1,2,5):
            turn=rotations((18 if action==1 else 13)*drive,
                           (26 if action==2 else -8)*drive,-5*drive)@turn
        elif action==3:
            turn=rotations(-19*drive,0,5*drive)@turn
        travel=offset*self.height
        travel[:,0]*=.66
        travel[:,1]=np.clip(travel[:,1],-.15*self.height,.4*self.height)
        if action==3:
            travel[:,2]=np.clip(travel[:,2],-.12*self.height,.04*self.height)
        elif action in (1,2,5):
            travel[:,2]=np.maximum(travel[:,2],drive*self.height*(.18 if action==1 else .24))
        if clip and action!=4:
            travel*=np.minimum(1.,np.minimum(t,1-t)*10)[:,None]
        mats=np.tile(np.eye(4),(frames,len(self.names),1,1))
        mats[:,0,:3,:3]=turn
        mats[:,0,:3,3]=travel+self.center-turn@self.center
        for i in range(1,len(self.names)):
            pivot=self.pivots[i]
            local=local_angles(self.species,self.names[i],t,phase,action,drive)
            mats[:,i,:3,:3]=local
            mats[:,i,:3,3]=pivot-local@pivot
            mats[:,i]=mats[:,self.parents[i]]@mats[:,i]
        p=self.raw
        ground=np.einsum('fvj,vj->fv',mats[:,p[:,0].astype(int),1,:],np.c_[p[:,1:],np.ones(len(p))]).min(axis=1)
        airborne=self.species in (506,507,510,511,514,516,517,518,519,522,527)
        desired=self.floor
        if airborne and action!=4:
            desired+=self.height*(.05+.025*np.sin(phase))
        if action in (1,2,5):
            desired+=np.clip(travel[:,1],0,self.height*.20)
        mats[:,:,1,3]+=(desired-ground)[:,None]
        return mats[:,:,:3,:]

def form_image(m,form,shiny,k,image):
    if shiny:
        image=m.shiny[k].copy()
    if k or form not in (550,551):
        return image
    # Preserve the local forms' own inks in the armor and vine pages.
    tex=np.array(image)
    rgb=tex[:,:,:3].astype(float)
    r,g,b=rgb.transpose(2,0,1)
    if form==550:
        base=np.array([255.,89.,126.] if shiny else [155.,225.,255.])
        low=np.array([112.,12.,40.] if shiny else [51.,93.,158.])
        reference=np.asarray(m.textures[0])[:,:,:3]
        lum=np.clip(((reference@np.array([.299,.587,.114]))-58)/170,0,1)[:,:,None]
        rgb=low*(1-lum)+base*lum
    else:
        # Classify regions on the normal page. The supplied shiny bulb is
        # green, which otherwise mixes it up with the leaves and stems.
        r,g,b=np.asarray(m.textures[0])[:,:,:3].astype(float).transpose(2,0,1)
        fruit=(r>143)&(r>g*.98)&(g>104)&(b<g*.74)
        leaves=(g>r)&(g>b)|(r>76)&(r<=197)&(g>101)&(b<g*.68)&~fruit
        rgb[fruit]=np.array([255,151,12]if shiny else[251,137,21])*(r[fruit,None]/235)
        rgb[leaves]=np.array([181,30,100]if shiny else[164,165,44])*(g[leaves,None]/175)
    tex[:,:,:3]=np.rint(rgb).clip(0,255).astype('uint8')
    return Image.fromarray(tex)


def flame_assets(src,model,base):
    """Keep the reference flame roots in the same reduced bind as the body."""
    _,peak=idle(model)
    names=[('tail_06','feeler_01')]
    if src.iw==502:
        names.extend(('head',d+'_feeler_a_'+str(i).zfill(2))
                     for d in ('left','right') for i in (1,3,5))
    rows=[]
    for joint,socket in names:
        bone=model.used.index(model.names.index(joint))
        v=np.rint(src.bones[socket][:3,3]*(8192/peak)).astype(int)
        assert max(abs(v))<32768
        rows.append('    {%d,0,{%d,%d,%d}},'%(bone,*v))
    code='static const AttackPoint flame_%d[]={\n'%src.iw+'\n'.join(rows)+'\n};\n'
    # Derive the hinges from the reduced bind used by both flame sockets.
    # Only the upper body participates in the grounded evolution call.
    wing='wing_a_01' if src.iw==502 else 'wing_01'
    hinges=[('spine_01',16 if src.iw==502 else 10),('neck_01',3),('head',2),('jaw',1)]
    hinges.extend((d+wing,4 if src.iw==502 else 1) for d in ('left_','right_'))
    hinges.extend((d+'arm_01',2) for d in ('left_','right_'))
    rows=[]
    for name,length in hinges:
        start=model.used.index(model.names.index(name))
        v=np.rint(src.bones[name][:3,3]*(8192/peak)).astype(int)
        for i in model.used[start:start+length]:
            while model.names[i]!=name:
                i=model.parents[i]
                assert i>=0,(name,length)
        rows.append('    {%d,%d,{%d,%d,%d}},'%(start,length,*v))
    code+='static const Hinge call_%d[]={\n'%src.iw+'\n'.join(rows)+'\n};\n'
    # One shared 16 x 32 I4 loop, resampled from the base Charizard.
    texture=bytearray()
    for at in base.fire[1]:
        a=np.frombuffer(base.data,dtype=np.uint8,count=2048,offset=at).reshape(32,2,16,2)
        b=(a.mean((1,3))/17).round().astype(np.uint8).reshape(-1)
        texture.extend(((b[::2]<<4)|b[1::2]).tobytes())
    assert len(texture)==2048
    return code,bytes(texture)


def make_bank(models):
    table={m.species:m for m in models}
    def recolor(i,form,alt,k,image):
        return form_image(table[i],form,alt,k,image)
    return bank(list(table.values()),recolor,pbr=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cartridge',type=Path,help='Stadium (USA) cartridge or ZIP')
    parser.add_argument('--stadium2',type=Path)
    parser.add_argument('--source',type=Path,default=SOURCE,help='Folder of supplied <IslandWalker ID>.zip files')
    parser.add_argument('--output',type=Path,default=ROOT/'filesystem/mega.bin')
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    red=read_rom(args.cartridge)
    gold=read_stadium2(args.stadium2 or args.cartridge.with_name(GS_ARCHIVE))
    models=[]
    mounts='// Generated by tools/mega_models.py from the supplied flame joints.\n'
    for iw,species in sorted(BASE.items()):
        data=Source(iw,args.source)
        base=Model(red if species<152 else gold,species)
        models.append(Mega(data,base))
        if iw in (502,503):
            code,mask=flame_assets(data,models[-1],base)
            mounts+=code
    sockets=ROOT/'src/mega_fire.inc'
    texture=ROOT/'art/mega_fire.i4'
    if args.check:
        assert sockets.read_text()==mounts and texture.read_bytes()==mask
    elif args.output==ROOT/'filesystem/mega.bin':
        sockets.write_text(mounts,newline='\n')
        texture.write_bytes(mask)
    packed=make_bank(models)
    if args.check:
        if args.output.read_bytes()!=packed:
            raise SystemExit('Mega model bank is out of date.')
    else:
        args.output.write_bytes(packed)
    print(f'{len(models)} models plus two local forms, {len(packed):,} bytes')
