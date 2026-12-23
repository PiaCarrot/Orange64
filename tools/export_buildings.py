"""Export the real, quantized Tiny3D building surfaces as self-contained GLBs.

Run 'make buildings' first. The hall is authored from the same mesh constructor
as the placed cottages and remains available without occupying a map tile.
"""
from pathlib import Path
from library import library
from collections import defaultdict
from struct import pack,iter_unpack
import zlib
import json

BASE=Path(__file__).resolve().parents[1]
MATS={0:'Trim',1:'Woven walls',2:'Bamboo siding',3:'Timber',4:'Plum palm thatch',
      5:'Straw thatch',15:'Striped awning',16:'Warm panes',17:'Balcony rail',
      18:'Blue glazing',19:'White plaster',20:'Terra cotta',21:'Barrel roof',
      22:'Airship doors',23:'Terminal trim',24:'Terminal windows'}
NAMES=['Valencia-House','Bayview-Cottage','Route-49-House','Island-Hall','Ivy-Research','Blimp-Hangar']

def png16(page):
    def chunk(kind,buf):
        return pack('>I',len(buf))+kind+buf+pack('>I',zlib.crc32(kind+buf))
    data=bytearray()
    for i,(pixel,) in enumerate(iter_unpack('>H',page)):
        if not i%64:data.append(0)
        data.extend((pixel>>n&31)*255//31 for n in (11,6,1))
        data.append((pixel&1)*255)
    header=pack('>IIBBBBB',64,32,8,6,0,0,0)
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+chunk(b'IDAT',zlib.compress(data))+chunk(b'IEND',b'')

def export(name):
    lines=(BASE/f'build/{name}.geometry').read_text().splitlines()
    assert lines and not len(lines)%4
    by_mat=defaultdict(list)
    def point(line):
        mat,x,y,z,u,v,rgb=line.split()
        xyz=tuple(int(q)/128 for q in (x,y,z))
        uv=((float(u)+.5)/64,(float(v)+.5)/32)
        color=tuple((int(rgb,16)>>s&255)/255 for s in (16,8,0))
        return int(mat),(xyz,uv,color)
    for start in range(0,len(lines),4):
        vertices=[point(line) for line in lines[start:start+4]]
        mat=vertices[0][0]
        # Native quad order is upper right, lower right, upper left, lower left.
        for tri in [(2,1,0),(2,3,1)]:
            if len({vertices[i][1][0] for i in tri})==3:
                by_mat[mat].extend(vertices[i][1] for i in tri)
    doc={k:[] for k in ('accessors','bufferViews','materials','textures','images')}
    binary=bytearray()
    def view(data,target=None):
        binary.extend(bytes(-len(binary)%4))
        v=dict(buffer=0,byteOffset=len(binary),byteLength=len(data))
        if target:v['target']=target
        binary.extend(data)
        doc['bufferViews'].append(v)
        return len(doc['bufferViews'])-1
    def accessor(rows,positions=False):
        n=len(rows[0])
        buf=b''.join(pack('<'+'f'*n,*r) for r in rows)
        item=dict(bufferView=view(buf,34962),componentType=5126,count=len(rows),type=f'VEC{n}')
        if positions:
            item.update(min=list(map(min,zip(*rows))),max=list(map(max,zip(*rows))))
        doc['accessors'].append(item)
        return len(doc['accessors'])-1
    primitives=[]
    for mid,vertices in sorted(by_mat.items()):
        props=dict(metallicFactor=0,roughnessFactor=1)
        material=dict(name=MATS[mid],doubleSided=True,pbrMetallicRoughness=props,
                      extensions={'KHR_materials_unlit':{}})
        attrib=dict(POSITION=accessor([v[0] for v in vertices],True),
                    COLOR_0=accessor([v[2] for v in vertices]))
        if mid:
            # As in houses.c, emissive windows reuse the trim page.
            if mid>=21:
                asset,page='hangar',2 if mid==24 else mid-21
            elif mid>=17:
                asset,page='ivy',mid-17
            else:
                asset,page='island',3 if mid==16 else mid
            src=(BASE/'art'/f'{asset}.rgba16').read_bytes()[page*4096:page*4096+4096]
            assert len(src)==4096
            idx=len(doc['textures'])
            doc['images'].append(dict(mimeType='image/png',bufferView=view(png16(src))))
            doc['textures'].append(dict(sampler=0,source=idx))
            props['baseColorTexture']=dict(index=idx)
            attrib['TEXCOORD_0']=accessor([v[1] for v in vertices])
            if mid in (4,5,17):material.update(alphaMode='MASK',alphaCutoff=108/255)
        primitives.append(dict(attributes=attrib,material=len(doc['materials'])))
        doc['materials'].append(material)
    doc.update(asset={'version':'2.0','generator':'IslandWalker 64 architecture'},
               extensionsUsed=['KHR_materials_unlit'],
               samplers=[dict(magFilter=9729,minFilter=9729,wrapS=33071,wrapT=33071)],
               scene=0,scenes=[dict(name=name,nodes=[0])],nodes=[dict(name=name,mesh=0)],
               meshes=[dict(name=name,primitives=primitives)],buffers=[dict(byteLength=len(binary))])
    header=json.dumps(doc,separators=(',',':')).encode()
    header+=b' '*(-len(header)%4)
    binary.extend(bytes(-len(binary)%4))
    glb=pack('<4sIII4s',b'glTF',2,28+len(header)+len(binary),len(header),b'JSON')
    glb+=header+pack('<I4s',len(binary),b'BIN\0')+binary
    (library('models')/f'{name}.glb').write_bytes(glb)
    print(name,sum(len(rows)//3 for rows in by_mat.values()),'triangles',len(glb),'bytes')

if __name__=='__main__':
    for name in NAMES:export(name)
