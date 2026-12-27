"""Load the working copies of the Switch references into the low-poly baker.

Both exporters place the skinned vertices in the armature's local Y-up frame.
The Blender files carry their Z-up conversion on the armature object, outside
that frame. Keep vertices, pivots and weights in the same local coordinates.
"""
from functools import lru_cache
from hashlib import sha256
from pathlib import Path
from urllib.parse import unquote
from zipfile import ZipFile
import io
import json
import re
import xml.etree.ElementTree as ET

import numpy as np
from PIL import Image

import mega_models as za
from keep_variants import KEEP, WORK, catalog

# These are separate posed meshes. The two Rockruff records share everything.
ALIASES={489:367}

@lru_cache(None)
def sources():
    table=catalog()
    for row in json.loads((KEEP/'Mega/manifest.json').read_text(encoding='utf8')):
        i=row['islandwalker']
        if i in (546,547,548,549):
            table[i]=(row,row['scene'])
    return table


def max_export(root):
    """Zoroark's scene uses split transforms, centimeter skin and jointN IDs."""
    geos=root.find('library_geometries')
    for g in list(geos):
        if '_lod' in g.get('name'):
            geos.remove(g)
        else:
            g.set('name',re.sub(r'^_\d{3}_','',g.get('name')))
            positions=g.find('mesh/vertices/input[@semantic="POSITION"]').get('source')[1:]
            a=g.find(f'mesh/source[@id="{positions}"]/float_array')
            a.text=' '.join(map(str,np.fromstring(a.text,sep=' ')/100))
    names={}
    for node in root.findall('.//node[@type="JOINT"]'):
        names[node.get('sid')]=name=node.get('name')
        node.set('sid',name)
        local=np.eye(4)
        if not name.startswith('pm'):
            for child in node:
                if child.tag not in ('translate','rotate','scale'):continue
                t=np.fromstring(child.text,sep=' ')
                mat=np.eye(4)
                if child.tag=='translate':
                    mat[:3,3]=t/100
                elif child.tag=='scale':
                    mat[:3,:3]=np.diag(t)
                else:
                    x,y,z=za.normalize(t[:3])
                    skew=np.array([[0,-z,y],[z,0,-x],[-y,x,0]])
                    a=np.deg2rad(t[3])
                    mat[:3,:3]+=np.sin(a)*skew+(1-np.cos(a))*skew@skew
                local=local@mat
        ET.SubElement(node,'matrix').text=' '.join(map(str,local.flat))
    for arr in root.findall('.//skin/source/Name_array'):
        arr.text=' '.join(names[key] for key in arr.text.split())


def rare(filename,files):
    """Resolve the linked diffuse or composite, never a normal or mask map."""
    stem=Path(filename).stem
    choices=[filename.replace('_alb','_rare_alb'),stem+'_rare.png',
             filename.replace('_lym','_rare_lym'),filename.replace('_alb','_rare_alb').split(' (')[0]+'.png']
    choices.append(filename.replace('_emn','_rare_emn'))
    for name in choices:
        if name!=filename and name in files:return name
    base=stem.split('_alb')[0]
    names=[k for k in files if k.startswith(base+'_rare_alb') and k.endswith('.png')]
    return min(names,key=len) if names else filename


def tint(image,shader,read,files):
    """Flatten layer colours, masks and highlights onto the authored UVs.

    The console samples this once, with no second material pass. The
    fourth layer is a separate grayscale map, even on opaque RGB masks.
    """
    mask=shader.get('LayerMaskMap')
    if not mask or mask+'.png' not in files:return image
    def color(key):
        value=shader.get(key)
        return np.fromstring(value.strip('()'),sep=',',dtype=np.float32)[:3] if value else np.ones(3,dtype=np.float32)
    colors=np.stack([color(f'BaseColorLayer{n}') for n in range(1,5)])
    eye='eye' in mask
    fire='fire' in mask
    if not (eye or fire or np.any((colors.min(axis=1)<.9)&(colors.max(axis=1)>.05))):
        return image
    layer=read(mask+'.png')
    w,h=layer.size
    ratio=min(1,512/max(w,h))
    size=max(1,round(w*ratio)),max(1,round(h*ratio))
    def field(name):
        return np.array(read(name).convert('L').resize(size,Image.Resampling.BILINEAR),dtype=np.float32)[:,:,None]/255
    rgb=np.asarray(layer.convert('RGB').resize(size,Image.Resampling.BILINEAR),dtype=np.float32)/255
    base=image.resize(size,Image.Resampling.LANCZOS)
    a=np.array(base)
    # Slightly softer than linear-to-sRGB on eyes so dark pupils remain
    # legible after filtering and the final 5-bit colour quantization.
    gamma=.68 if eye else .62 if fire else .60
    colors=colors.clip(0,1)**gamma
    weights=rgb.sum(axis=2,keepdims=True)
    mix=rgb@colors[:3]/np.maximum(1,weights)+(1-weights).clip(0,1)
    if mask+'_layer4.png' in files:
        alpha=field(mask+'_layer4.png')
        mix+=alpha*(colors[3]-mix)
    out=mix*a[:,:,:3]
    if eye and mask[:-4]+'_msk.png' in files and any(t.get('EnableHighlight')=='True' for t in shader.get('layers',())):
        highlight=field(mask[:-4]+'_msk.png')
        out+=highlight*(255-out)
    a[:,:,:3]=np.rint(out).clip(0,255)
    return Image.fromarray(a)


def bake_layers(source,archive,files,read):
    """Material identities can differ even when the base page is identical."""
    scene=sources()[source.iw][1]
    def shaders(suffix):
        filename=Path(scene).stem+suffix+'.txt'
        path=next((f for f in archive.namelist() if Path(f).name==filename),None)
        return {m['name']:m for m in json.loads(archive.read(path))} if path else {}
    regular=shaders('_mat')
    if not regular:return
    shiny=shaders('_mat_shiny')
    original=source.materials.copy()
    for name,shader in regular.items():
        if not shader.get('LayerMaskMap') or name not in original:continue
        other=shiny.get(name,shader)
        filename=original[name]
        page=filename+'#'+shader['LayerMaskMap']
        if page not in source.pages:
            day=tint(source.pages[filename],shader,read,files)
            alt=tint(source.alternate[filename],other,read,files)
            if day is source.pages[filename] and alt is source.alternate[filename]:continue
            source.pages[page]=day
            source.alternate[page]=alt
            source.paths[page]=source.paths[filename]
        source.materials[name]=page
    active=set(source.materials.values())
    for bank in source.pages,source.alternate,source.paths:
        for k in list(bank):
            if k not in active:del bank[k]


class Source(za.Source):
    atlas=True
    def __init__(self,iw,target=620,*,bind=False):
        self.iw=iw
        self.face_target=target
        self.parents={}
        self.bones={}
        self.parts=[]
        self.pages={}
        self.alternate={}
        self.paths={}
        self.split=set()
        r,scene=sources()[iw]
        self.label=r.get('original',r.get('reference','')).split('#')[-1].removesuffix('.zip')
        data=(WORK/r['file']).read_bytes()
        if sha256(data).hexdigest()!=r['sha256']:raise ValueError('Changed source '+r['file'])
        with ZipFile(io.BytesIO(data)) as archive:
            root=ET.fromstring(archive.read(scene))
            for node in root.iter():node.tag=node.tag.split('}')[-1]
            geos=root.find('library_geometries')
            for geo in list(geos):
                if re.search(r'_lod[1-9]',geo.get('name','').lower()):geos.remove(geo)
            self.ctr=r['file'].startswith('3DS/')
            if self.ctr:
                from .variant_ctr import convert
                convert(root,iw)
            if iw==349:max_export(root)
            self.skeleton(root)
            self.neutral={name:np.eye(4) for name in self.bones}
            if not bind and iw in (343,344,345):
                from .variant_ctr import pose_from_take
                pose_from_take(self,archive)
            elif not bind:
                from .variant_pose import prepare
                prepare(self)
            self.read_pages(root,archive)
            self.read_mesh(root)
            # Several UV islands are authored two whole rows up on a
            # repeating sampler. Restore them before fitting the TMEM pages.
            for part in self.parts:
                part.uv=part.uv[:,:,:2]
                lo,hi=part.uv.min(axis=(0,1)),part.uv.max(axis=(0,1))
                part.uv-=np.floor((hi+lo)*.5)
            if not bind:
                from .variant_pose import finish
                finish(self)

    def read_pages(self,root,archive):
        files={Path(q).name:q for q in archive.namelist() if q.lower().endswith('.png') and 'shiny' not in q.lower()}
        links={q.get('id'):Path(unquote(q.findtext('init_from')).replace('\\','/')).name
               for q in root.findall('library_images/image')}
        effects={}
        for effect in root.findall('library_effects/effect'):
            tex=effect.find('.//diffuse/texture')
            surf=effect.findtext('.//surface/init_from')
            if tex is not None:
                ref=tex.get('texture')
                target=effect.findtext(f'.//newparam[@sid="{ref}"]/sampler2D/source')
                if target:
                    surf=effect.findtext(f'.//newparam[@sid="{target}"]/surface/init_from',surf)
                elif ref in links:surf=ref
            if surf in links:effects[effect.get('id')]=links[surf]
        if self.iw==386:
            # The DAE's small palm-eye material has no diffuse link.
            # Its authored colour comes from its own emissive atlas.
            effects['eye_d-effect']='pm0748_00_00_eye_d_emn.png'
        self.materials={}
        for q in root.findall('library_materials/material'):
            ident=q.get('id')
            linked=q.find('instance_effect').get('url')[1:]
            self.materials[ident]=effects[linked]
        for q in root.findall('.//instance_material'):
            self.materials[q.get('symbol')]=self.materials[q.get('target')[1:]]
        def read(filename):
            return Image.open(io.BytesIO(archive.read(files[filename]))).convert('RGBA')
        if self.ctr:
            from .variant_ctr import pages,colors
            pages(self,archive,files,read)
            return colors(self,archive,read)
        for filename in sorted(set(self.materials.values())):
            if filename not in files:raise KeyError((self.iw,filename))
            alt=rare(filename,files)
            self.pages[filename]=read(filename)
            self.alternate[filename]=read(alt) if alt!=filename else self.pages[filename]
            self.paths[filename]=alt
        bake_layers(self,archive,files,read)
        # The ambient-colour composites omit the separate glow pass.
        # Fold those painted texels into the diffuse page for the RDP.
        for key in list(self.pages):
            stem=key.split('_alb')[0]
            if self.iw in (398,399,400):
                path=stem+'_emn.png'
                if path not in files:continue
                for bank,alt in [(self.pages,False),(self.alternate,True)]:
                    other=stem+'_rare_emn.png'
                    pixels=read(other if alt and other in files else path)
                    if 'eye' in key:
                        bank[key]=pixels
                    else:
                        a=np.array(bank[key])
                        highlight=np.asarray(pixels.resize(bank[key].size))
                        a[:,:,:3]=np.maximum(a[:,:,:3],highlight[:,:,:3])
                        bank[key]=Image.fromarray(a)
            if self.iw==357 and 'body' in key:
                mask=read(stem+'_00_lym.png').getchannel('B')
                for bank in self.pages,self.alternate:
                    base=bank[key]
                    bank[key]=Image.composite(Image.new('RGBA',base.size,(255,249,219,255)),base,mask.resize(base.size))
