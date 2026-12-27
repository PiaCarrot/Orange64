"""Convert the two supplied outdoor prop archives to Tiny3D batches.

python tools/plants.py <folder containing the two ZIPs>
Only the open sapling in iaigiri_tree01.dae is used for Cut. The other
archive provides the fruit, bark, canopy and surrounding sprays of leaves.
Coordinates in these exports already have Y up in the common bind space.
"""
from io import BytesIO
from pathlib import Path
from struct import pack
from xml.etree import ElementTree as ET
from zipfile import ZipFile
import sys

import numpy as np
from PIL import Image
from convert_explorer import simplify, unit, restore_uv, weld_uv
from formats.mesh_io import stripify

BASE=Path(__file__).resolve().parents[1]

def dae(archive,file):
    model=ET.fromstring(archive.read(file))
    for e in model.iter():e.tag=e.tag.split('}')[-1]
    for shape in model.findall('.//geometry'):
        mesh=shape.find('mesh')
        arrays={}
        for a in mesh.findall('source'):
            size=int(a.find('.//accessor').get('stride'))
            arrays[a.get('id')]=np.fromstring(a.findtext('float_array'),sep=' ').reshape(-1,size)
        position=mesh.find('vertices/input').get('source')[1:]
        for faces in list(mesh.findall('triangles'))+list(mesh.findall('polylist')):
            if 'shadow' in faces.get('material'):continue
            inputs=faces.findall('input')
            stride=1+max(int(x.get('offset')) for x in inputs)
            ix=np.fromstring(faces.findtext('p'),sep=' ',dtype=np.int32).reshape(-1,3,stride)
            assert len(ix)==int(faces.get('count'))
            fields={}
            for value in inputs:
                key=value.get('semantic')
                if key not in ('VERTEX','NORMAL','TEXCOORD','COLOR') or value.get('set','0')!='0':continue
                name=position if key=='VERTEX' else value.get('source')[1:]
                fields[key]=arrays[name][ix[:,:,int(value.get('offset'))]]
            p=fields['VERTEX']
            uv=fields['TEXCOORD'][:,:,:2].copy()
            uv[:,:,1]=1-uv[:,:,1]
            ao=fields.get('COLOR',np.ones(p.shape))[:,:,:1]
            yield shape.get('name'),faces.get('material'),np.concatenate([p,uv,fields['NORMAL'],ao],axis=-1)

def simplified(source,count):
    pts,idx=np.unique(source[:,:,:3].reshape(-1,3).round(3),axis=0,return_inverse=True)
    pts,idx=simplify.simplify(pts,idx.reshape(-1,3).astype(np.int32),target_count=count)
    assert len(idx)>0
    p=pts[idx]
    unit_uv=source[:,:,3:5]/[64,32]
    uv=weld_uv(p,restore_uv(source[:,:,:3],unit_uv,p,True))*[64,32]
    old=source.reshape(-1,9)
    nearest=np.concatenate([((a[:,None]-old[:,:3])**2).sum(2).argmin(1)
                             for a in np.array_split(pts,len(pts)//32+1)])
    return np.concatenate([p,uv,old[nearest[idx],5:]],axis=-1)

def pixels(z,name):
    return np.asarray(Image.open(BytesIO(z.read(name))).convert('RGBA'))

def page():
    return np.zeros((32,64,4),dtype=np.uint8)

def region(data,box,atlas,dest,cutoff=104):
    """Integrate one material's albedo into its RGBA5551 TMEM rectangle.
    Alpha-weight color samples so keyed texels don't make a dark halo.
    """
    l,t,r,b=box
    x,y,w,h=dest
    for j in range(h):
        for i in range(w):
            a=data[round(t+j*(b-t)/h):round(t+(j+1)*(b-t)/h),
                   round(l+i*(r-l)/w):round(l+(i+1)*(r-l)/w)].reshape(-1,4)
            rgb=np.average(a[:,:3],axis=0,weights=np.maximum(a[:,3],1))
            atlas[y+j,x+i,:3]=np.rint(rgb)
            atlas[y+j,x+i,3]=255 if a[:,3].mean()>=cutoff else 0

def map_uv(patch,source,dest):
    l,t,r,b=source
    x,y,w,h=dest
    unit=np.clip((patch[:,:,3:5]-(l,t))/(r-l,b-t),0,1)
    patch[:,:,3:5]=(x+.24,y+.24)+unit*(w-1.48,h-1.48)

def shade(vertices,leaf):
    pos=vertices[:,:,:3]
    normals=unit(vertices[:,:,5:8])
    sun=normals@unit(np.array([-.42,.74,.43]))
    if leaf:
        level=.72+.23*np.clip(pos[:,:,1]/1.85,0,1)+.083*sun
        level*=.75+.25*vertices[:,:,8]
        tint=[1.,1.,.94]
    else:
        level=.84+.21*sun+.07*np.clip(pos[:,:,1],0,1)
        tint=[1.,.97,.90]
    return np.concatenate([pos,vertices[:,:,3:5],(level[:,:,None]*tint).clip(.18,1)],axis=-1)

def cut(z):
    stem,leaf=list(dae(z,'Chop Down Bushes/iaigiri_tree01.dae'))
    assert stem[1]=='iaigiri_tree03' and leaf[1]=='iaigiri_tree02'
    wood=stem[2].copy()
    fronds=leaf[2].copy()
    # The source supplies both the narrow leaves and a curved spray.
    # Keep all the little branches and their original leaf arrangements.
    atlas=page()
    bark=pixels(z,'Chop Down Bushes/iaigiri_tree01.png')
    greens=pixels(z,'Chop Down Bushes/iaigiri_tree02.png')
    region(bark,(74,0,126,128),atlas,(0,0,16,32))
    region(greens,(16,3,102,123),atlas,(16,0,26,32),82)
    region(greens,(165,17,209,67),atlas,(42,0,22,28),88)
    wood[:,:,4]-=1.45
    wood[:,:,4]*=1.32
    map_uv(wood,(.597,0,.95,1),(0,0,16,32))
    big=fronds[:,:,3].mean(1)<.55
    for mask,box,slot in [(big,(16,3,102,123),(16,0,26,32)),
                          (~big,(165,17,209,67),(42,0,22,28))]:
        a=fronds[mask]
        map_uv(a,np.array(box)/256,slot)
        fronds[mask]=a
    result=[]
    for far in (False,True):
        trunk=simplified(wood,82 if far else 168)
        sprays=fronds[big]
        single=fronds[~big]
        if far:
            # Each spray is a curved 3 x 4 grid of vertices. Span the
            # middle with one quad per half at long range.
            groups=sprays.reshape(-1,36,9).round(4)
            coarse=[]
            for g in groups:
                u,v=np.unique(g[:,3]),np.unique(g[:,4])
                assert len(u)==3 and len(v)==4
                def at(i,j):return g[(g[:,3]==u[i])&(g[:,4]==v[j])][0]
                for j in (0,1):
                    a,b,c,d=at(j,0),at(j+1,0),at(j+1,3),at(j,3)
                    coarse.extend([[a,b,c],[a,c,d]])
            sprays=np.array(coarse)
            cards=single.reshape(-1,2,3,9)
            top=cards[:,:,:,1].max((1,2))>143
            single=cards[top | (np.arange(len(cards))%3==0)].reshape(-1,3,9)
        foliage=np.vstack([sprays,single])
        for part in (trunk,foliage):
            part[:,:,:3]*=.01235
            part[:,:,1]-=.087
        result.append(np.vstack([shade(trunk,False),shade(foliage,True)]))
    return atlas,result

def sample_sprays(patches,count):
    # Decimate complete alpha cards, preserving the silhouette all
    # around the tree. Cutting individual triangles tears their leaves.
    cards=patches.reshape(-1,6,9)
    center=cards[:,:,:3].mean(axis=1)
    rad=np.linalg.norm(center[:,[0,2]],axis=1)
    extent=np.linalg.norm(np.ptp(cards[:,:,:3],axis=1),axis=1)
    quality=rad*.54+extent+np.maximum(0,center[:,1]-410)*.78
    closest=np.ones(len(cards))*1e5
    selected=[]
    for i in range(count):
        k=int((quality*closest).argmax())
        selected.append(k)
        closest=np.minimum(closest,np.linalg.norm(center-center[k],axis=1))
    return cards[selected].reshape(-1,3,9)

def berry(z):
    prefix='Berry Tree/unit_obj_kinomitree01'
    atlas=page()
    leaves=pixels(z,prefix+'_leaves01_alb.png')
    bark=pixels(z,prefix+'_trunk01_alb.png')
    region(leaves,(384,0,512,512),atlas,(0,0,18,32))
    region(leaves,(0,0,128,128),atlas,(18,0,22,16),75)
    region(leaves,(0,128,128,256),atlas,(18,16,22,16),85)
    region(bark,(130,76,250,249),atlas,(40,0,24,32))
    core=[];sprays=[];fruit=[]
    for name,_,part in dae(z,prefix+'.dae'):
        if 'berries' in name:
            fruit.append(part)
        elif 'trunk' in name:trunk=part
        elif name=='leaves01_09':tip=part
        else:
            mask=part[:,:,3].mean(1)>.75
            core.extend(part[mask])
            sprays.extend(part[~mask])
    core=np.array(core)
    sprays=np.array(sprays)
    map_uv(core,(.75,0,1,1),(0,0,18,32))
    map_uv(tip,(.525,0,.60,.24),(0,0,18,10))
    # Favor the knot in the bark on the path side of the trunk.
    map_uv(trunk,(0,0,1,1),(40,0,24,32))
    for a in sprays:
        u,v=np.floor(a[:,3:5].mean(axis=0)*4).astype(int)
        a[:,8]*=(.82 if v>=2 else 1.)*(.94 if u==1 else 1.)
        map_uv(a[None,:],np.array([u,v,u+1,v+1])*.25,(18,16*(v%2),22,16))
    result=[]
    for far in (False,True):
        wood=simplified(trunk,28 if far else 54)
        canopy=simplified(core,72 if far else 154)
        detail=sample_sprays(sprays,11 if far else 62)
        canopy=np.vstack([canopy,detail,simplified(tip,8 if far else 18)])
        for part in (wood,canopy):
            part[:,:,:3]*=(.00564,.00496,.00564)
            part[:,:,1]-=.045
        result.append(np.vstack([shade(wood,False),shade(canopy,True)]))
    return atlas,result,fruit

def fruit_data(fruit):
    # The fruit has five latitude rings with eight points each. Recover
    # the original poles and two staggered rings for a 16-triangle fruit.
    src=fruit[0][:,:,:3].reshape(-1,3)
    p,idx=np.unique(src.round(3),axis=0,return_inverse=True)
    pole=p[np.bincount(idx.ravel())==8]
    assert len(pole)==2
    axis=unit(pole[1]-pole[0])
    u=unit(np.cross(axis,[0,0,1]))
    v=np.cross(axis,u)
    node=unit(p-pole.mean(0))
    rings=[]
    for y in (.5,-.5):
        ring=node[np.abs(node@axis-y)<.01]
        assert len(ring)==8
        rings.append(ring[np.argsort(np.arctan2(ring@v,ring@u))])
    node=np.vstack([axis,rings[0][::2],rings[1][1::2],-axis])
    tris=[]
    for i in range(4):
        a,b,c,d=1+i,1+(i+1)%4,5+i,5+(i+1)%4
        tris.extend([(0,a,b),(a,c,b),(b,c,d),(c,9,d)])
    out=['static const int8_t berry_geo[10][4]={']
    for x,y,z in node:
        intensity=round(78+43*(.79*y-.44*x+.33*z))
        out.append('    {%d,%d,%d,%d},'%(round(x*127),round(y*127),round(z*127),intensity))
    out+=['};','static const uint8_t berry_faces[16][3]={']
    out+=['    {%d,%d,%d},'%f for f in tris]
    out+=['};',f'enum {{ FRUIT_COUNT={len(fruit)} }};','static const float fruit_joints[FRUIT_COUNT][3]={']
    for f in fruit:
        a=f[:,:,:3]
        x,y,z=(a.max((0,1))+a.min((0,1)))*.5
        # Offset centers slightly outwards so fruit remains visible
        # below the simplified cards and within reach at ground level.
        out.append('    {%.4ff,%.4ff,%.4ff},'%(x*.00608,y*.00496-.077,z*.00608))
    return out+['};']

def encode_page(atlas):
    r,g,b,a=atlas.astype(np.uint16).transpose(2,0,1)
    return (((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|(a&1)).astype('>u2').tobytes()

def packed(model):
    """Native paired Tiny3D vertices, with strip indices in RSP-safe batches."""
    def point(v):
        x,y,z=np.rint(v[:3]*512).astype(int)
        uv=np.rint(v[3:5]*32).astype(int)
        rgb=np.rint(v[5:]*255).astype(int)
        return (x,y,z,*uv,*rgb)
    def write(points,faces):
        if len(points)%2:points.append(points[-1])
        strips=stripify(faces)
        assert ((len(strips)+3)&~3)<=18*(70-len(points))
        data=bytearray(pack('>4H',len(points),len(strips),len(faces),0))
        for i in range(0,len(points),2):
            a,b=points[i:i+2]
            data.extend(pack('>3hH3hH4B4B4h',*a[:3],0,*b[:3],0,*a[5:],255,*b[5:],255,*a[3:5],*b[3:5]))
        data.extend(pack('>%dH'%len(strips),*strips))
        data.extend(bytes(-len(data)%8))
        return data
    data=bytearray()
    table={}; batch=[];total=0
    for tri in model:
        pts=[point(p) for p in tri]
        a,b,c=np.array([v[:3] for v in pts])
        if not np.any(np.cross(b-a,c-a)):continue
        if len(set(pts)|table.keys())>56 or len(batch)>=72:
            data.extend(write(list(table),batch))
            table={};batch=[]
        batch.append(tuple(table.setdefault(v,len(table)) for v in pts))
        total+=1
    if batch:data.extend(write(list(table),batch))
    data.extend(bytes(8))
    data.extend(bytes(-len(data)%16))
    return data,total

def export(folder):
    folder=Path(folder)
    with ZipFile(next(folder.glob('Nintendo Switch*Chop Down Bushes.zip'))) as archive:
        greens,bush=cut(archive)
    with ZipFile(next(folder.glob('Nintendo Switch*Berry Tree.zip'))) as archive:
        leaves,tree,fruit=berry(archive)
    data=bytearray(encode_page(greens)+encode_page(leaves))
    info=['// Generated by tools/plants.py from the two supplied outdoor archives.',
          '#pragma once','#include <stdint.h>','enum {']
    for name,mesh in zip(('CUT_NEAR','CUT_FAR','BERRY_NEAR','BERRY_FAR'),bush+tree):
        raw,n=packed(mesh)
        print(name,n,'triangles',len(raw),'bytes')
        info.append(f'    {name}={len(data)},')
        data.extend(raw)
    info+=['    PLANT_BYTES=%d'%len(data),'};']+fruit_data(fruit)
    print(len(data),'bytes including both RGBA16 pages')
    (BASE/'art/plants.bin').write_bytes(data)
    (BASE/'src/plants_data.h').write_bytes(('\n'.join(info)+'\n').encode('utf8'))

if __name__=='__main__':export(sys.argv[1])
