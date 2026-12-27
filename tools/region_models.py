"""Adapt supplied Kanto, Johto, Hoenn and Unova rigs for the twenty island forms.

A region model retains the source skin, motions, facial UVs and available
blinks. All new silhouettes and material choices refer to the user's own
USUM and Gen8 icon sheets and the IslandWalker front, back and shiny art.
The placement coordinates below use 100 units per original posed height.
"""
from __future__ import annotations

from argparse import ArgumentParser
from collections import defaultdict
from functools import lru_cache
from math import cos, sin, pi
from pathlib import Path
import os
from struct import pack

import numpy as np
from PIL import Image
import stadium_models as sm

PRIMARY=(420,421,423,424,*range(429,436),*range(438,447))
# National IDs for the first two generations. Other values are IW IDs.
GUIDE=dict(zip(PRIMARY,(19,20,27,28,74,75,76,37,38,105,103,77,78,83,122,110,252,253,345,222)))
SHEETS={'USUM':dict(zip(PRIMARY[:11],(25,27,45,47,108,110,112,59,61,149,146))),
        'Gen8':dict(zip(PRIMARY[11:],(111,112,115,117,116,123,124,129,122)))}


@lru_cache(None)
def cartridge(johto):
    default=Path.home()/'Downloads'
    folder=Path(os.environ.get('IW_STADIUM_DIR',default))
    if johto:
        return sm.read_stadium2(folder/'Pokemon Stadium 2 (USA).zip')
    return sm.read_rom(folder/'Pokemon Stadium (USA).zip')


def parent(i):
    name=GUIDE[i]
    if name==345:
        from variant_models import create
        return create(name)
    if name>251:
        from pbr_models import Model
        return Model(name,budget=660)
    return sm.Model(cartridge(name>151),name)


def unit(x):
    x=np.asarray(x,dtype='f8')
    return x/max(np.linalg.norm(x),1e-8)


def rgb(s):
    return np.frombuffer(bytes.fromhex(s),dtype='u1').astype('f8')


def ramp(color,shiny=None):
    return color,shiny or color


class Region:
    """Edit a parent in the original idle pose, then return to its local bones."""
    patch=240
    def __init__(self,i,model=None):
        self.i=i
        m=self.m=model if model is not None else parent(i)
        m.pbr=True
        m.variants=[]
        if not hasattr(m,'name'):m.name=sm.SPECIES[m.species]
        m.name=f'{i} {m.name}'
        self.bones=m.poses()[0].astype('f8')
        self.inverse=np.linalg.pinv(self.bones[:,:,:3])
        points=np.array([v[:4]for faces in m.tris.values()for tri in faces for v in tri])
        mat=self.bones[points[:,0].astype(int)]
        coords=np.einsum('ijk,ik->ij',mat[:,:,:3],points[:,1:])+mat[:,:,3]
        self.origin=np.array([0.,coords[:,1].min(),0.])
        self.scale=np.ptp(coords[:,1])/100.
        self.ink={}
        self.colors={}
        self.generated=[]
        self.shiny={}
        self.texture_data={}
        # Per-attack expression pages baked for the base body can carry
        # skin colors. Keep the paired eye atlas and its independent blink.
        m.actions=[(row[0],255)for row in m.actions]
        m.channels={}
        m.closed=dict(m.closed)
        m.tris=defaultdict(list,m.tris)
        m.textures=dict(m.textures)

    def world(self,v):
        a=self.bones[v[0]]
        return (a[:,:3]@v[1:4]+a[:,3]-self.origin)/self.scale

    def local(self,bone,xyz):
        return self.inverse[bone]@(np.asarray(xyz)*self.scale+self.origin-self.bones[bone,:,3])

    def shift(self,v,xyz):
        return (v[0],*map(float,self.local(v[0],xyz)),*v[4:])

    def change(self,fn):
        """fn(material, triangle, points) may remove or reshape a source face."""
        for key in list(self.m.tris):
            faces=[]
            for tri in self.m.tris[key]:
                new=fn(key,tri,np.array([self.world(v) for v in tri]))
                if new is not None:faces.append(tuple(new))
            self.m.tris[key]=faces

    def deform(self,fn):
        saved={}
        def edit(key,tri,points):
            for v,xyz in zip(tri,points):
                if v[:4] not in saved:
                    new=fn(v[0],xyz)
                    saved[v[:4]]=v[1:4] if new is None else tuple(self.local(v[0],new))
                yield (v[0],*saved[v[:4]],*v[4:])
        self.change(edit)

    def paint(self,keys,colors,pick=None,factor=.8,reference=None):
        """Preserve tonal detail, including ear folds and individual scales."""
        if isinstance(keys,int):keys=(keys,)
        if isinstance(colors,str):colors=ramp(colors)
        for key in keys:
            if key not in self.m.textures:continue
            self.ink.setdefault(key,[]).append((colors,pick,factor,reference))

    def painted(self,key,image,alt):
        rgba=np.asarray(image.convert('RGBA')).copy()
        raw=rgba[:,:,:3].astype('f8')
        source=raw.transpose(2,0,1)
        lum=raw@np.array([.29,.57,.14])
        for colors,pick,factor,reference in self.ink.get(key,()):
            mask=(rgba[:,:,3]>0)
            if pick is not None:mask &= pick(*source)
            if not mask.any():continue
            mid=float(np.median(lum[mask])) if reference is None else reference
            tint=rgb(colors[alt])
            # Preserve the relief on bright and dark material patches.
            gain=np.maximum(.26,tint/np.maximum(40,mid))
            val=tint+factor*(lum[mask,None]-mid)*gain
            rgba[:,:,:3][mask]=np.rint(val).clip(0,255).astype('u1')
        return Image.fromarray(rgba)

    def swatch(self,color):
        if isinstance(color,str):color=ramp(color)
        if color not in self.colors:self.colors[color]=len(self.colors)
        j=self.colors[color]
        if j>=16:raise ValueError('Palette full')
        return 32*(2+4*(j%4)),32*(2+4*(j//4))

    def solid(self,tri,color):
        st=self.swatch(color)
        self.generated.append(tuple((v[0],*v[1:4],*st,*v[6:])for v in tri))

    def vertex(self,bone,xyz,normal,uv):
        p=self.local(bone,xyz)
        n=np.rint(unit(self.bones[bone,:,:3].T@normal)*126).astype('i4')
        return (int(bone),*map(float,p),*uv,*map(int,n))

    def face(self,bone,tri,color,normals=None):
        tri=np.asarray(tri,dtype='f8')
        if normals is None:
            n=unit(np.cross(tri[1]-tri[0],tri[2]-tri[0]))
            normals=[n]*3
        uv=self.swatch(color)
        bones=[bone]*3 if np.isscalar(bone) else bone
        self.generated.append(tuple(self.vertex(j,p,n,uv)for j,p,n in zip(bones,tri,normals)))

    def tube(self,bone,points,radii,color,steps=6,*,edges=None,depth=1.,basis=None,
             divisions=None,phase=0.):
        """Tapered rings along a short centerline. Zero radii give sealed ends."""
        points=np.asarray(points,dtype='f8')
        bones=[bone]*len(points) if np.isscalar(bone) else bone
        if len(points)!=len(radii) or len(points)!=len(bones):raise ValueError('bad section count')
        prev=None
        u=np.asarray(basis) if basis is not None else None
        for k,(origin,radius) in enumerate(zip(points,radii)):
            start=max(0,k-1)
            end=min(len(points)-1,k+1)
            d=points[end]-points[start]
            axis=unit(d)
            if u is None or abs(np.dot(axis,u))>.98:
                u=np.eye(3)[int(np.argmin(abs(axis)))]
            u=unit(u-axis*np.dot(axis,u))
            v=np.cross(axis,u)
            slope=(radii[end]-radii[start])/max(np.linalg.norm(d),1e-6)
            section=[]
            for j in range(steps):
                a=2*pi*j/steps+phase
                dp=cos(a)*u+depth*sin(a)*v
                n=unit(cos(a)*u+sin(a)*v/depth-slope*axis)
                section.append((bones[k],origin+radius*dp,n))
            if prev is not None:
                for j in range(steps):
                    mat=divisions(k-1,j)if divisions else edges[k-1]if edges else color
                    corners=prev[j-1],prev[j],section[j],section[j-1]
                    for use in ((0,1,2),(0,2,3)):
                        if (use[1]==1 and not radii[k-1]) or (use[1]==2 and not radius):continue
                        idx,p,n=zip(*(corners[c]for c in use))
                        self.face(idx,p,mat,n)
            prev=section

    def ball(self,bone,center,r,color,steps=7,rings=4):
        c=np.array(center,dtype='f8')
        y=np.linspace(-pi/2,pi/2,rings+1)
        self.tube(bone,c+np.outer(np.sin(y),[0,r[1],0]),
                  [0,*list(r[0]*np.cos(y[1:-1])),0],color,steps,
                  basis=(1,0,0),depth=r[2]/r[0])

    def spike(self,bone,root,tip,r,color,steps=6,**kw):
        self.tube(bone,[root,tip],[r,0],color,steps,**kw)

    def finish(self):
        m=self.m
        m.tris={k:v for k,v in m.tris.items() if v}
        m.textures={k:v for k,v in m.textures.items()if k in m.tris}
        m.closed={k:v for k,v in m.closed.items()if k in m.tris}
        for k,page in m.textures.items():
            for alt,target in ((0,m.textures),(1,self.shiny)):
                img=self.painted(k,page,alt)
                target[k]=img
                self.texture_data[k,img.tobytes()]=img
        for k,blink in list(m.closed.items()):
            normal,shiny=(self.painted(k,blink,i)for i in (0,1))
            m.closed[k]=normal
            self.texture_data[k,normal.tobytes()]=shiny
        if self.generated:
            m.tris[self.patch]=sm.cluster_triangles(self.generated)
            for alt,target in ((0,m.textures),(1,self.shiny)):
                tile=Image.new('RGBA',(16,16),(0,0,0,255))
                for color,j in self.colors.items():
                    x,y=j%4*4,j//4*4
                    tile.paste(tuple(map(int,rgb(color[alt])))+(255,),(x,y,x+4,y+4))
                target[self.patch]=tile
        for k,page in m.textures.items():self.texture_data[k,page.tobytes()]=self.shiny[k]
        m.used=sorted({v[0]for faces in m.tris.values()for tri in faces for v in tri})
        return m

    def alternate(self,species,form,alt,key,image):
        return self.texture_data[key,image.tobytes()]


def hold_shape(r,chains):
    """Limit motion inherited from a longer or differently shaped attachment.

    Each entry gives the root and original-motion fraction per joint.
    The rest follows that root with the original idle offset intact.
    """
    source=r.m.poses
    binds=np.repeat(np.eye(4)[None],len(r.bones),axis=0)
    binds[:,:3]=r.bones
    locks=[]
    for root,links in chains:
        rel=np.linalg.inv(binds[root])
        for j,amount in links.items():
            locks.append((root,j,amount,rel@binds[j]))
    def adjusted(*args,**kwargs):
        world=source(*args,**kwargs).copy()
        for root,j,amount,local in locks:
            world[:,j]=amount*world[:,j]+(1-amount)*(world[:,root]@local)
        return world
    r.m.poses=adjusted


def build(i):
    if i in (432,433,443):
        from creatures.region_sword import create
        from types import SimpleNamespace
        m=create(i)
        return SimpleNamespace(m=m,shiny=m.shiny,alternate=m.alternate)
    if i<438:from creatures.region_alola import alola as adapt
    else:from creatures.region_galar import galar as adapt
    r=Region(i)
    adapt(r)
    r.finish()
    return r


def encode(i):
    if i not in GUIDE:raise ValueError(f'Unknown regional model {i}')
    r=build(i)
    payload,n,mesh,page=sm.encode_model(r.m,r.alternate)
    if n!=2 or len(payload)%16 or mesh+page>sm.SLOT_BYTES:raise ValueError('Actor exceeds slot')
    return pack('>HHIII',i,n,len(payload),mesh,page)+payload


def main():
    ap=ArgumentParser(description=__doc__)
    ap.add_argument('ids',type=int,nargs='*')
    ap.add_argument('--out',type=Path,default=sm.ROOT/'build/isleproof/regions')
    ap.add_argument('--check',action='store_true')
    args=ap.parse_args()
    if not args.check:args.out.mkdir(exist_ok=True,parents=True)
    for i in args.ids or PRIMARY:
        data=encode(i)
        dest=args.out/f'{i}.iwm'
        if args.check:
            if dest.read_bytes()!=data:raise SystemExit(f'Stale record {dest}')
        else:dest.write_bytes(data)


if __name__=='__main__':
    main()
