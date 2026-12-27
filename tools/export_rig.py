"""Export editable, self-contained glTF 2.0 skins from the actual N64 data."""
from formats.mesh_io import mesh_batches
from pathlib import Path
from library import library
import struct
import json
import zlib
import numpy as np
from rig import BASE, BONES, CLIPS, JOINT, peace_mesh
from people import entries, MOM

ART=BASE/'art'
OUT=library('models')
MATERIALS=['Skin','Face','Face and eyes','Blink','Bandana','Hair','Polo',
           'Shorts','Satchel','High-tops']

def png(page,w,h):
    # Pack a glTF texture directly from the N64 RGBA5551 stream.
    values=np.frombuffer(page,dtype='>u2').astype(np.uint32).reshape(h,w)
    data=np.stack([((values>>n)&31)*255//31 for n in (11,6,1)],axis=-1).astype(np.uint8)
    def chunk(k,s):
        return struct.pack('>I',len(s))+k+s+struct.pack('>I',zlib.crc32(k+s))
    payload=zlib.compress(b''.join(b'\0'+line.tobytes() for line in data))
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>2I5B',w,h,8,2,0,0,0))+chunk(b'IDAT',payload)+chunk(b'IEND',b'')

def gltf(name,groups,role=0,scale=1.0,pages=None):
    blob=bytearray()
    doc={key:[] for key in ('bufferViews','accessors','animations','materials','textures','images','nodes')}
    doc.update(asset={'version':'2.0','generator':'IslandWalker 64 rig exporter'},
               extensionsUsed=['KHR_materials_unlit'],scene=0,
               scenes=[dict(name=name,nodes=[0,len(BONES)])],
               samplers=[dict(magFilter=9729,minFilter=9729,wrapS=33071,wrapT=33071)])
    def view(data,target=None):
        blob.extend(bytes(-len(blob)%4))
        item=dict(buffer=0,byteOffset=len(blob),byteLength=len(data))
        blob.extend(data)
        if target:item['target']=target
        doc['bufferViews'].append(item)
        return len(doc['bufferViews'])-1
    def accessor(values,kind='VEC3',ctype=5126,target=None,bounds=False):
        array=np.array(values,dtype={5126:'<f4',5123:'<u2',5121:'u1'}[ctype])
        item=dict(type=kind,count=len(array),componentType=ctype,bufferView=view(array.tobytes(),target))
        if bounds:
            rows=array.reshape(len(array),-1)
            item.update(min=rows.min(axis=0).tolist(),max=rows.max(axis=0).tolist())
        doc['accessors'].append(item)
        return len(doc['accessors'])-1

    inverse=[]
    bind=[]
    for j,(label,parent,center) in enumerate(BONES):
        translation=np.array(center)-(np.array(BONES[parent][2]) if parent>=0 else np.zeros(3))
        translation*=scale
        bind.append(translation)
        node=dict(name=label,translation=translation.tolist())
        children=[i for i,b in enumerate(BONES) if b[1]==j]
        if children:node['children']=children
        doc['nodes'].append(node)
        ibm=np.eye(4)
        ibm[3,:3]=-np.array(center)*scale
        inverse.append(ibm)
    doc['skins']=[dict(joints=list(range(len(BONES))),skeleton=0,name='Field rig',
                       inverseBindMatrices=accessor(inverse,'MAT4'))]
    doc['nodes'].append(dict(name=name,mesh=0,skin=0))
    def material(label,page=None):
        pbr=dict(metallicFactor=0,roughnessFactor=1)
        if page is not None:
            assert len(page)==4096
            image=png(page,64,32)
            index=len(doc['images'])
            doc['images'].append(dict(name=label,bufferView=view(image),mimeType='image/png'))
            doc['textures'].append(dict(sampler=0,source=index))
            pbr.update(baseColorTexture=dict(index=index))
        doc['materials'].append(dict(name=label,doubleSided=True,pbrMetallicRoughness=pbr,
                                     extensions={'KHR_materials_unlit':{}}))
        return len(doc['materials'])-1

    # glTF has no core keyframed texture swaps. Keep the facial
    # states as named variants, independently of the 22 skeletal channels.
    ext='KHR_materials_variants'
    doc['extensionsUsed'].append(ext)
    variants=['Eyes shut']+(['Speaking'] if role else ['Sleepy'])
    eyes=variants.copy()
    if role==MOM:
        variants+=['Indigo outfit']+['Indigo outfit, '+v.lower() for v in eyes]
    doc['extensions']={ext:{'variants':[{'name':v} for v in variants]}}
    if not role:pages=(ART/'hero.rgba16').read_bytes()
    else:assert len(pages)==(5 if role==MOM else 4)*4096
    primitives=[]
    for slot,triangles in groups.items():
        label='Outfit' if role and slot==2 else MATERIALS[slot]
        rows={}
        inds=[rows.setdefault(p,len(rows)) for tri in triangles for p in tri]
        pos=[];rgb=[];joints=[];weights=[];tex=[]
        w,h=64,32
        for x,y,z,code,c,u,v in rows:
            pos.append([v*scale/2048 for v in [x,y,z]])
            rgb.append([(((c>>k)&255)/255)**2.2 for k in [16,8,0]])
            joints.append([code&31,(code>>5)&31,0,0])
            blend=(code>>10)/64
            weights.append([1-blend,blend,0,0])
            tex.append([(u/32+.5)/w,(v/32+.5)/h])
        attributes={
            'POSITION':accessor(pos,target=34962,bounds=True),
            'COLOR_0':accessor(rgb,target=34962),
            'JOINTS_0':accessor(joints,'VEC4',5121,34962),
            'WEIGHTS_0':accessor(weights,'VEC4',5126,34962)
        }
        primitive=dict(indices=accessor(inds,'SCALAR',5123,34963),attributes=attributes)
        if slot:
            attributes['TEXCOORD_0']=accessor(tex,'VEC2',target=34962)
            is_face=slot==(1 if role else 2)
            start=(0 if is_face else 3) if role else slot-2
            def page(i):
                return pages[(start+i)*4096:(start+i+1)*4096]
            primitive['material']=material(label,page(0))
            if is_face:
                mappings=[dict(material=material(v,page(8 if not role and i==1 else i+1)),variants=[i,i+3] if role==MOM else [i])
                          for i,v in enumerate(eyes)]
                primitive['extensions']={ext:dict(mappings=mappings)}
            elif role==MOM:
                alternate=dict(material=material('Indigo outfit',page(1)),variants=[2,3,4])
                primitive['extensions']={ext:dict(mappings=[alternate])}
        else:
            primitive['material']=material(label)
        primitives.append(primitive)
    doc['meshes']=[dict(name=name,primitives=primitives)]
    if not role:
        # Attach the optional finger tips to Hand.R in the same local
        # space used in actors.c. They retract into the closed hand.
        pivot,points,colors,faces=peace_mesh()
        hand=JOINT['Hand.R']
        node=len(doc['nodes'])
        doc['nodes'][hand].setdefault('children',[]).append(node)
        doc['nodes'].append(dict(name='Peace sign',mesh=1,scale=[0,0,0],
                                 translation=(pivot-BONES[hand][2]).tolist()))
        ink=[[(((c>>k)&255)/255)**2.2 for k in (16,8,0)] for c in colors]
        attrs=dict(POSITION=accessor(points-pivot,target=34962,bounds=True),
                   COLOR_0=accessor(ink,target=34962))
        index=accessor(np.ravel(faces),'SCALAR',5123,34963)
        finger=dict(indices=index,attributes=attrs,material=material('Fingers'))
        doc['meshes'].append(dict(name='Right index and middle fingers',primitives=[finger]))

    # Decode the quantized ROM keys so the export previews the same motion,
    # including the small translations of the clavicles and foot plants.
    motion=np.frombuffer((ART/'motion.bin').read_bytes(),dtype='>i2').reshape(-1,len(BONES),8)
    first=0
    for clip,(seconds,count,loop) in CLIPS.items():
        keys=motion[first:first+count+1].astype(np.float64)
        first+=count+1
        times=accessor(np.linspace(0,seconds,count+1),'SCALAR',bounds=True)
        channels=[];samplers=[]
        for j in range(len(BONES)):
            rot=keys[:,j,:4]
            rot/=np.linalg.norm(rot,axis=1)[:,None]
            delta=keys[:,j,4:7]*scale/4096
            for path,kind,values in [('rotation','VEC4',rot),('translation','VEC3',bind[j]+delta)]:
                if path=='rotation' and not np.any(rot[:,:3]):continue
                if path=='translation' and not np.any(delta):continue
                channels.append(dict(sampler=len(samplers),target=dict(node=j,path=path)))
                samplers.append(dict(input=times,interpolation='LINEAR',output=accessor(values,kind)))
        if clip=='Peace sign' and not role:
            t=np.linspace(0,1,count+1)
            amount=np.clip(np.minimum(t-.208,.818-t)*15,0,1)
            channels.append(dict(sampler=len(samplers),target=dict(node=node,path='scale')))
            samplers.append(dict(input=times,interpolation='LINEAR',output=accessor(np.column_stack([amount]*3))))
        doc['animations'].append(dict(name=clip,channels=channels,samplers=samplers,extras=dict(loop=loop)))
    assert first==len(motion)
    doc['buffers']=[dict(byteLength=len(blob))]
    raw=json.dumps(doc,separators=(',',':'),allow_nan=False).encode()
    raw+=b' '*(-len(raw)%4)
    blob.extend(bytes(-len(blob)%4))
    container=struct.pack('<4sIII4s',b'glTF',2,28+len(raw)+len(blob),len(raw),b'JSON')+raw
    container+=struct.pack('<I4s',len(blob),b'BIN\0')+blob
    OUT.mkdir(exist_ok=True)
    (OUT/(name+'.glb')).write_bytes(container)
    print(name,sum(len(t) for t in groups.values()),'triangles,',len(container),'bytes')

if __name__=='__main__':
    for suffix,source in [('','hero'),('-Close','hero_close'),('-Far','hero_far')]:
        gltf('Orange'+suffix,mesh_batches((ART/(source+'.mesh')).read_bytes(),0))
    for i,(name,scale,near,far,pages) in enumerate(entries(),1):
        for suffix,data in (('',near),('-Far',far)):
            gltf(name.replace(' ','-')+suffix,mesh_batches(data),i,scale,pages)
