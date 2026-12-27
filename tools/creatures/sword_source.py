"""Read the user's Sword/Shield rigs in the variant mesh coordinate system.

Keep the supplied bind pivots, even where Max has optimized nonweighted
parents away. All skinned geometry and joints end up in metres, Y-up, +Z
forward. Textures and their shiny alternates always share UVs.
"""
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile
from hashlib import sha256
import re
import xml.etree.ElementTree as ET
from urllib.parse import unquote

import numpy as np
from PIL import Image

from .variant_source import Source as Parent,sources
from keep_variants import WORK


def joint_name(s):
    if s.startswith('pm'):return s.lower()
    prefix=''
    if re.match('^[LR][A-Z]',s):
        prefix='left_' if s[0]=='L' else 'right_'
        s=s[1:]
    s=re.sub('([a-z])([A-Z])',r'\1_\2',s).lower()
    s=re.sub(r'(\d+)$',lambda m:'_%02d'%int(m[1]),s)
    if prefix:s={'arm':'arm_01','fore_arm':'arm_02','thigh':'leg_01','leg':'leg_02'}.get(s,s)
    return prefix+s


def triangles(node):
    # Legacy Blender DAE calls even a triangulated face list a polylist.
    sizes=np.fromstring(node.findtext('vcount'),dtype=int,sep=' ')
    if (sizes!=3).any():
        assert sizes.min()>=3
        width=1+max(int(i.get('offset')) for i in node.findall('input'))
        src=np.fromstring(node.findtext('p'),dtype=int,sep=' ').reshape(-1,width)
        assert len(src)==sizes.sum()
        out=[]
        k=0
        for n in sizes:
            for i in range(1,n-1):out.extend((src[k],src[k+i],src[k+i+1]))
            k+=n
        node.find('p').text=' '.join(map(str,np.ravel(out)))
        node.set('count',str(len(out)//3))
    node.remove(node.find('vcount'))
    node.tag='triangles'


def transform(node):
    world=np.eye(4)
    for mat in node:
        if mat.tag not in ('matrix','rotate','translate','scale'):continue
        v=np.fromstring(mat.text,sep=' ')
        a=np.eye(4)
        if mat.tag=='matrix':a=v.reshape(4,4)
        elif mat.tag=='translate':a[:3,3]=v[:3]
        elif mat.tag=='scale':a[:3,:3]=np.diag(v)
        elif mat.tag=='rotate':
            x,y,z=v[:3]/np.linalg.norm(v[:3])
            theta=np.deg2rad(v[3])
            cross=np.array([[0,-z,y],[z,0,-x],[-y,x,0]])
            a[:3,:3]+=np.sin(theta)*cross+(1-np.cos(theta))*(cross@cross)
        world=world@a
    return world


class Source(Parent):
    def __init__(self,iw,target=570):
        self.iw=iw
        self.face_target=target
        self.parents={}
        self.bones={}
        self.original={}
        self.parts=[]
        self.pages={}
        self.alternate={}
        self.paths={}
        self.split=set()
        self.ctr=False
        r,scene=sources()[iw]
        self.label=r['original'].split('#')[-1].removesuffix('.zip')
        data=(WORK/r['file']).read_bytes()
        if sha256(data).hexdigest()!=r['sha256']:raise ValueError('Changed source '+r['file'])
        with ZipFile(BytesIO(data)) as archive:
            root=ET.fromstring(archive.read(scene))
            for node in root.iter():node.tag=node.tag.split('}')[-1]
            self.axis=np.eye(3)
            if iw in (432,443):
                self.axis=np.array([[1.,0,0],[0,0,1.],[0,-1.,0]])
            self.skeleton(root)
            self.neutral={name:np.eye(4) for name in self.bones}
            self.read_pages(root,archive)
            for n in root.findall('.//mesh/polylist'):triangles(n)
            for geo in root.findall('library_geometries/geometry'):
                key=re.sub(r'^(_\d+_)?pm\d+_\d+(_\d+|_fi)?_','',geo.get('name'))
                key=key.split('Skin')[0].split('_OptMesh')[0]
                geo.set('name','pm0000_00_00_'+joint_name(key))
            self.read_mesh(root)
            for part in self.parts:
                part.p=(part.p@self.axis.T)/100
                part.n=part.n@self.axis.T
                part.uv=part.uv[:,:,:2]
                lo,hi=part.uv.min((0,1)),part.uv.max((0,1))
                part.uv-=np.floor((hi+lo)*.5)
            if not self.parts:raise ValueError(('no skinned parts',iw))

    def skeleton(self,root):
        ids={}
        inverse={}
        for skin in root.findall('.//controller/skin'):
            shape=skin.findtext('bind_shape_matrix')
            if shape:assert np.allclose(np.fromstring(shape,sep=' ').reshape(4,4),np.eye(4),atol=1e-4)
            def data(semantic):
                source=skin.find(f'joints/input[@semantic="{semantic}"]').get('source')[1:]
                return skin.find(f'source[@id="{source}"]')
            names=data('JOINT').findtext('Name_array').split()
            bind=data('INV_BIND_MATRIX').findtext('float_array')
            poses=np.linalg.inv(np.fromstring(bind,sep=' ').reshape(-1,4,4))
            assert len(names)==len(poses)
            inverse.update(zip(names,poses))
        space=np.eye(4)
        space[:3,:3]=self.axis
        def descend(node,parent,world):
            name=node.get('name','')
            ident=node.get('sid') or name
            active=(node.get('type')=='JOINT' or ident in inverse or
                    name in ('Origin','Waist','LShoulder','RShoulder','LThigh','RThigh','LLeg','RLeg'))
            if active:
                world=inverse.get(ident,world@transform(node))
                key=joint_name(name)
                if key in self.parents:key+='_joint'
                ids[ident]=key
                self.parents[key]=parent
                self.original[name]=key
                local=space@world
                local[:3,3]/=100
                self.bones[key]=local
                parent=key
            for child in node.findall('node'):descend(child,parent,world)
        descend(root.find('library_visual_scenes/visual_scene'),None,np.eye(4))
        for node in root.findall('.//skin/source/Name_array'):
            node.text=' '.join(ids[k] for k in node.text.split())

    def read_pages(self,root,archive):
        png={Path(s).name.casefold():Path(s).name for s in archive.namelist() if s.lower().endswith('.png')}
        for img in root.findall('library_images/image/init_from'):
            key=Path(unquote(img.text).replace('\\','/')).name.casefold()
            img.text=png.get(key,key)
        super().read_pages(root,archive)
        files={Path(s).name:s for s in archive.namelist()}
        for key,name in self.paths.items():
            filename=key.split('#')[0]
            lower=filename.casefold()
            alt=png.get(lower.replace('_col.','_col_rare.'))
            if alt and alt!=filename:
                self.paths[key]=alt
                self.alternate[key]=Image.open(BytesIO(archive.read(files[alt]))).convert('RGBA')
