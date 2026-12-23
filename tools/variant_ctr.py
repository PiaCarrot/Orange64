"""Normalize the four COLLADA export conventions in the supplied 3DS ZIPs."""
from pathlib import Path
import re
import xml.etree.ElementTree as ET
import numpy as np
from PIL import Image

import mega_models as za


def bone(name):
    """Keep the child on its own chain, even where the names differ only by a 2."""
    side=''
    if re.match('^[LR][A-Z]',name):
        side='left_' if name[0]=='L' else 'right_'
        name=name[1:]
    second=name in ('Arm2','ForeArm2','Thigh2','Leg2','Foot2','Shoulder2')
    base=name[:-1] if second else name
    if base in ('Arm','Thigh','ForeArm','Leg'):
        stem={'Arm':'arm_01','Thigh':'leg_01','ForeArm':'arm_02','Leg':'leg_02'}[base]
    else:
        stem=re.sub('([a-z])([A-Z])',r'\1_\2',base).lower()
        stem=re.sub(r'(\d+)$',lambda m:'_%02d'%int(m[1]),stem)
    return ('child_' if second else '')+side+stem


def convert(root,i):
    # Pikipek and the ColladaMax rigs store vertex coordinates in Z-up
    # space, with the corresponding X rotation on the root bone.
    z_up=i in (371,515,533,539,540,541)
    rotate=za.rotation((-90,0,0)) if z_up else np.eye(3)
    units=.01 if i>345 else 1.
    materials=root.find('library_materials')
    for q in list(materials):
        if q.get('id')=='shadow_w':materials.remove(q)
    for g in root.findall('library_geometries/geometry'):
        label=re.sub(r'^_\d+_pm\d+_\d+_', '', g.get('name'))
        g.set('name','ctr_reference'+label.split('Skin_')[0].lower())
        mesh=g.find('mesh')
        vertices=mesh.find('vertices')
        for t in mesh.findall('polylist'):
            if set(t.findtext('vcount').split())!={'3'}:raise ValueError(g.get('id'))
            t.tag='triangles'
        for t in mesh.findall('triangles'):
            if t.find('input[@semantic="NORMAL"]') is None:
                for name in ('NORMAL','TEXCOORD'):
                    child=vertices.find('input[@semantic="%s"]'%name)
                    ET.SubElement(t,'input',offset='0',source=child.get('source'),semantic=name)
        for semantic in ('POSITION','NORMAL'):
            ref=mesh.find(f'.//input[@semantic="{semantic}"]').get('source')[1:]
            arr=mesh.find(f'source[@id="{ref}"]/float_array')
            pts=np.fromstring(arr.text,sep=' ').reshape(-1,3)@rotate.T
            if semantic=='POSITION':pts*=units
            arr.text=' '.join(map(str,pts.ravel()))
    by_sid={}
    names=set()
    def walk(node,parent):
        for joint in node.findall('node'):
            if joint.get('type')!='JOINT':
                walk(joint,parent)
                continue
            sid=joint.get('sid')
            key=bone(joint.get('name'))
            if key in names:
                key=key+'_'+str(len(names))
            names.add(key)
            if sid:by_sid[sid]=key
            joint.set('sid',key)
            m=joint.find('matrix')
            if m is not None:
                x=np.fromstring(m.text,sep=' ').reshape(4,4)
            else:
                x=np.eye(4)
                for child in joint:
                    if child.tag not in ('translate','rotate','scale'):continue
                    a=np.fromstring(child.text,sep=' ')
                    d=np.eye(4)
                    if child.tag=='translate':d[:3,3]=a
                    elif child.tag=='scale':d[:3,:3]=np.diag(a)
                    else:
                        u,v,w=za.normalize(a[:3])
                        axis=np.array([[0,-w,v],[w,0,-u],[-v,u,0]])
                        angle=np.deg2rad(a[3])
                        d[:3,:3]+=np.sin(angle)*axis+(1-np.cos(angle))*axis@axis
                    x=x@d
                m=ET.SubElement(joint,'matrix')
            x[:3,3]*=units
            if parent is None:x[:3]=rotate@x[:3]
            m.text=' '.join(map(str,x.ravel()))
            walk(joint,key)
    walk(root.find('library_visual_scenes/visual_scene'),None)
    for arr in root.findall('.//skin/source/Name_array'):
        arr.text=' '.join(by_sid[name] for name in arr.text.split())


def pages(src,archive,files,read):
    """The 3DS shiny pages use identical filenames in a parallel directory."""
    import io
    shiny={Path(q).name:q for q in archive.namelist() if 'shiny' in q.lower() and q.lower().endswith('.png')}
    for page in sorted(set(src.materials.values())):
        normal=read(page)
        src.pages[page]=normal
        other=shiny.get(page)
        src.alternate[page]=Image.open(io.BytesIO(archive.read(other))).convert('RGBA') if other else normal
        src.paths[page]=other or page


def pose_track(src,archive):
    """Read the local joint matrices in the three Pokédex 3D Pro takes."""
    root=ET.fromstring(archive.read('anim.dae'))
    for node in root.iter():node.tag=node.tag.split('}')[-1]
    curves={}
    for a in root.findall('.//animation'):
        name=bone(a.find('channel').get('target').split('/')[0])
        t,m=[np.fromstring(q.text,sep=' ') for q in a.findall('source/float_array')[:2]]
        assert name in src.bones and len(m)==16*len(t) and np.allclose(t,np.arange(len(t))/60,atol=2e-6)
        curves[name]=m.reshape(-1,4,4)
    global_pose={}
    for name,bind in src.bones.items():
        parent=src.parents[name]
        if parent is None:global_pose[name]=np.broadcast_to(bind,(len(t),4,4))
        else:
            local=curves.get(name,np.linalg.inv(src.bones[parent])@bind)
            global_pose[name]=global_pose[parent]@local
    return {name:a@np.linalg.inv(src.bones[name]) for name,a in global_pose.items()}


def colors(src,archive,read):
    # Inks from IslandWalker's normal and shiny OBJ palettes. The Pokédex
    # archives have one color set. Preserve the original highlights and eyes.
    i=src.iw
    for key,image in src.pages.items():
        if 'eye' in key.lower():continue
        if i in (343,344,345):
            data=np.array(image)
            a=data[:,:,:3].astype('float32')
            r,g,b=a.transpose(2,0,1)
            out=a.copy()
            if i==345:
                gold=(g>r*.70)&(r>b*1.5+22)
                brown=(r>g*1.12)&(g>b*.92)&~gold
                out[gold]=(r[gold,None]/235)*[49,156,206]
                out[brown]=(r[brown,None]/205)*[239,197,99]
            else:
                green=(g>r+20)&(g>b+6)
                body=(g>32)&(np.ptp(a,axis=2)<28)
                out[green]=(g[green,None]/140)*np.array([49,115,197] if i==343 else [181,66,99])
                out[body]=(g[body,None]/168)*np.array([173,189,206] if i==343 else [206,197,107])
            data[:,:,:3]=np.rint(out).clip(0,255)
            src.alternate[key]=Image.fromarray(data)
        if i in (412,552) and 'BodyA1' in key:
            # The Zenith mask has different RGB versions for both palettes.
            for bank,shiny in ((src.pages,False),(src.alternate,True)):
                mask=read('pm0883_00_BodyA2'+('.tga' if shiny else '')+'.png')
                if i==552:
                    hue=np.asarray(mask.resize(image.size))[:,:,:3]
                else:
                    hue=np.array([91,85,111] if shiny else [80,79,91])
                rgb=np.asarray(image)[:,:,:3].astype(float)/255
                bank[key]=Image.fromarray(np.rint(rgb*hue).clip(0,255).astype('uint8')).convert('RGBA')
        if i in (412,552) and 'BodyB1' in key:
            rare=np.array(image)
            rare[:,:,:3]=np.rint(rare[:,:,:3]*[1.05,.99,1.10]).clip(0,255)
            src.alternate[key]=Image.fromarray(rare)


def pose_from_take(src,archive):
    track=pose_track(src,archive)
    # The mesh reducer needs the silhouette from the take, in particular
    # the hanging tripod and outward-facing thorns of Ferrothorn.
    start={343:0,344:300,345:16}[src.iw]
    src.neutral={k:m[start] for k,m in track.items()}
    for k,m in track.items():
        src.bones[k]=m[start]@src.bones[k]
    src.take={k:m@np.linalg.inv(m[start]) for k,m in track.items()}
