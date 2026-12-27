"""Read the supplied animated Kingambit glTF directly from the working ZIP.

The asset credit and license are in docs/island-models.md. Source nodes,
skin and animations stay in the archive. Only seven sampled takes and
the reduced, rigidly skinned mesh are passed on to the IWM1 exporter.
"""
import hashlib
import io
import json
import re
from zipfile import ZipFile

import numpy as np
from PIL import Image

from mega_models import Piece
from .variant_source import sources, WORK


def interpolate(times, values, frame, quaternion):
    """glTF LINEAR means spherical interpolation on quaternion tracks."""
    if len(values)==1:
        return np.broadcast_to(values[0],(len(frame),len(values[0])))
    j=np.clip(np.searchsorted(times,frame),1,len(times)-1)
    a,b=values[j-1],values[j]
    u=np.clip((frame-times[j-1])/(times[j]-times[j-1]),0,1)[:,None]
    if not quaternion:return a+(b-a)*u
    dot=(a*b).sum(axis=1,keepdims=True)
    b=np.where(dot>=0,b,-b)
    arc=np.arccos(np.clip(np.abs(dot),0,1))
    # sinc has a finite limit for repeated and near-identical keys.
    v=a*(1-u)*np.sinc((1-u)*arc/np.pi)+b*u*np.sinc(u*arc/np.pi)
    return v/np.linalg.norm(v,axis=1,keepdims=True)


def rotation(q):
    q=q/np.linalg.norm(q,axis=-1,keepdims=True)
    x,y,z,w=q.T
    return np.stack((1-2*(y*y+z*z),2*(x*y-w*z),2*(x*z+w*y),
                    2*(x*y+w*z),1-2*(x*x+z*z),2*(y*z-w*x),
                    2*(x*z-w*y),2*(y*z+w*x),1-2*(x*x+y*y)),axis=-1).reshape(-1,3,3)


def blue_armor(image):
    """Replace red lacquer and leave steel edges, gold and eyes unchanged."""
    pixels=np.array(image)
    r,g,b=pixels[:,:,:3].astype(float).transpose(2,0,1)
    red=np.clip((r-np.maximum(g,b)-7)/24,0,1)*np.clip((b+11-g*.75)/18,0,1)
    steel=np.stack((.43*r+.20*g,.59*r+.15*b,1.07*r+.29*b),axis=-1)
    pixels[:,:,:3]=np.rint(np.clip(pixels[:,:,:3]*(1-red[:,:,None])+red[:,:,None]*steel,0,255))
    return Image.fromarray(pixels)


class Source:
    iw=395
    label='Kingambit'
    atlas=True

    def __init__(self,target):
        self.face_target=target
        row,scene=sources()[self.iw]
        payload=(WORK/row['file']).read_bytes()
        if hashlib.sha256(payload).hexdigest()!=row['sha256']:
            raise ValueError('The glTF working copy has changed')
        self.parts=[]
        self.pages={}
        self.alternate={}
        with ZipFile(io.BytesIO(payload)) as source:
            self.data=d=json.loads(source.read(scene))
            self.raw=source.read(d['buffers'][0]['uri'])
            for k,entry in enumerate(d['images']):
                page=('hair','armor','eye')[k]
                self.pages[page]=im=Image.open(io.BytesIO(source.read(entry['uri']))).convert('RGBA')
                self.alternate[page]=blue_armor(im) if page=='armor' else im
        self.nodes=d['nodes']
        self.parent={c:i for i,node in enumerate(self.nodes) for c in node.get('children',())}
        assert all(c>p for c,p in self.parent.items())
        skin=d['skins'][0]
        self.joints=skin['joints']
        self.bind=self.array(skin['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1)
        self.slots={v:i for i,v in enumerate(self.joints)}
        names=[re.sub(r'_0\d+$','',self.nodes[i]['name']) for i in self.joints]
        assert len(set(names))==len(names)
        self.names=names
        self.bones=dict(zip(names,np.linalg.inv(self.bind)))
        self.parents={}
        for j,node in enumerate(self.joints):
            parent=self.parent.get(node)
            self.parents[names[j]]=None if parent not in self.slots else names[self.slots[parent]]
        self.mesh=next(i for i,node in enumerate(self.nodes) if 'mesh' in node)
        self.links={n for n in names if re.fullmatch(
            r'waist|spine_0[12]|neck|head|jaw|hips|hair_0[1-4]|feeler_0[1457]|'
            r'(left|right)_(shoulder|arm_0[12]|hand|leg_0[12]|foot|cloth_b|claw_[abcd]_01)',n)}
        for mesh in d['meshes']:
            for p in mesh['primitives']:
                assert p.get('mode',4)==4
                attrs=p['attributes']
                faces=self.array(p['indices']).reshape(-1,3)
                def read(k):return self.array(attrs[k])
                ij=read('JOINTS_0')
                weights=read('WEIGHTS_0')
                bones=np.asarray(names,object)[ij[np.arange(len(ij)),weights.argmax(axis=1)]]
                page=('hair','armor','armor','eye','eye')[p['material']]
                uv=read('TEXCOORD_0')
                self.parts.append(Piece(mesh['name'],page,read('POSITION')[faces],
                                        uv[faces],read('NORMAL')[faces],bones[faces]))

    def array(self,index):
        a=self.data['accessors'][index]
        v=self.data['bufferViews'][a['bufferView']]
        assert not v.get('buffer',0) and 'sparse' not in a and not a.get('normalized')
        n={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']]
        kind=np.dtype({5126:'<f4',5123:'<u2',5125:'<u4'}[a['componentType']])
        start=a.get('byteOffset',0)+v.get('byteOffset',0)
        data=np.ndarray((a['count'],n),kind,self.raw,start,
                        (v.get('byteStride',kind.itemsize*n),kind.itemsize))
        return data.astype(np.float64) if kind.kind=='f' else data

    def sample(self,index,t):
        tracks={}
        if index is not None:
            anim=self.data['animations'][index]
            samples=anim['samplers']
            end=max(self.array(x['input'])[-1,0] for x in samples)
            for channel in anim['channels']:
                dst=channel['target']
                desc=samples[channel['sampler']]
                assert desc.get('interpolation','LINEAR')=='LINEAR'
                tracks[dst['node'],dst['path']]=interpolate(
                    self.array(desc['input'])[:,0],self.array(desc['output']),
                    t*end,dst['path']=='rotation')
        world=np.tile(np.eye(4),(len(t),len(self.nodes),1,1))
        for i,node in enumerate(self.nodes):
            mat=world[:,i]
            if 'matrix' in node:
                mat[:]=np.reshape(node['matrix'],(4,4)).T
            else:
                def component(key,base):
                    return tracks.get((i,key),np.asarray(node.get(key,base),float))
                mat[:,:3,:3]=rotation(component('rotation',[0,0,0,1]))*component('scale',[1,1,1]).reshape(-1,1,3)
                mat[:,:3,3]=component('translation',[0,0,0])
            if i in self.parent:mat[:]=world[:,self.parent[i]]@mat
        # The outer scene's centimetre and axis conversions are common
        # to every mesh. The skin is in mesh-local coordinates.
        return np.linalg.inv(world[:,self.mesh])[:,None]@world[:,self.joints]@self.bind

    def poses(self,model,clip):
        take=(1,27,28,33,38,29,7)[clip]
        n=(60,42,52,30,54,42,13)[clip]
        t=np.linspace(0,1,n,endpoint=clip not in (0,6))
        keys=self.sample(take,t)
        subset=keys[:,[self.names.index(k) for k in model.names]].copy()
        subset[:,0]=np.eye(4)
        raw=model.raw
        low=np.einsum('fvk,vk->fv',subset[:,raw[:,0].astype(int),1,:],
                      np.c_[raw[:,1:],np.ones(len(raw))]).min(axis=1)
        subset[:,:,1,3]-=low[:,None]
        return subset[:,:,:3].copy()
