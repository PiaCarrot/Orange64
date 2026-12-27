"""Inspect 3D effect props from the Battle Revolution move archives.

Geometry and clip timing only. These resources are separate from the particle
image bank. The offline previews use neutral shading to expose the silhouettes.
"""
from __future__ import annotations

from argparse import ArgumentParser
from collections import defaultdict
from io import BytesIO
import json
from pathlib import Path
from struct import unpack_from
from types import SimpleNamespace

import numpy as np
from PIL import Image, ImageDraw

from pbr_effects import Source, members, u32, OUT
from creatures.pbr_geometry import decode, _draw
from creatures.pbr_poses import PoseDecoder


def static_mesh(data, model):
    """Particle mode 1 points directly at GSmodelData. It has no GSobjectData."""
    flags, n, nc, ns, xyz, skin, color, uv, mesh, box = unpack_from('>4H6I', data, model)
    stride = 48 if flags & 32 else 24
    if skin or not n or not mesh or not box or bool(nc) != bool(color):
        raise ValueError('Expected rigid prop geometry')
    pos = np.frombuffer(data, '>f4', n*(stride//4), xyz).reshape(n, -1)[:, :3].astype('f4')
    if not np.isfinite(pos).all():
        raise ValueError('Invalid prop position')
    parts = []
    visited = set()
    while mesh:
        if mesh in visited:
            raise ValueError('Loop in prop draw list')
        visited.add(mesh)
        if not color:
            corners, faces = _draw(data, mesh, ns, stride)
            indices = corners[faces, 0]
        else:
            # Includes GX_VA_CLR0 between NRMs and TEX0. Keep all the
            # source attributes in the record while reading position IDs.
            fmt, ptr, length = unpack_from('>3I', data, mesh+16)
            attrs = [tuple(data[fmt+i:fmt+i+6]) for i in (0,8,16,24)]
            if attrs != [(9,1,4,0,3,stride),
                         (10,0,4,0,3,24) if stride == 24 else (25,1,4,0,3,48),
                         (11,1,5,0,3,4),(13,1,4,0,3,8)] or data[fmt+32]!=255:
                raise ValueError('Unknown indexed prop color layout')
            end = ptr+length
            rows = []
            for _ in range(unpack_from('>H',data,mesh+12)[0]):
                op, count = unpack_from('>BH',data,ptr)
                ptr += 3
                ids = np.frombuffer(data, '>u2', count*4, ptr).reshape(count,4)
                if ids[:,2].max() >= nc:
                    raise ValueError('Invalid prop color index')
                ptr += 8*count
                if op == 0x98:
                    for i in range(count-2):
                        tri = [i,i+1,i+2] if i&1 else [i,i+2,i+1]
                        rows.append(ids[tri,0])
                elif op == 0x90 and count%3 == 0:
                    rows.extend(ids[:,0].reshape(-1,3)[:,::-1])
                elif op == 0x80 and count%4 == 0:
                    rows.extend(ids[:,0].reshape(-1,4)[:,[2,1,0,3,2,0]].reshape(-1,3))
                else:
                    raise ValueError(f'Unknown prop primitive {op:#x}')
            if ptr>end or any(data[ptr:end]):
                raise ValueError('Incorrect prop display list size')
            indices = np.asarray(rows)
            indices = indices[np.all(indices!=np.roll(indices,1,axis=1),axis=1)]
        if indices.max() >= len(pos):
            raise ValueError('Unknown prop vertex index')
        parts.append(indices)
        mesh = u32(data, mesh+28)
    return pos, np.concatenate(parts).astype('i4')


def scene(data):
    """Recover the first active clip. Skip creature-only material channels."""
    poses = PoseDecoder(data)
    clip, = poses.clips
    if poses.name == 'earth':
        # The sphere uses a fourth indexed vertex color. Its model is rigid.
        node, = [i for i, kind in enumerate(poses.kinds) if kind == 3]
        pos, faces = static_mesh(data, u32(data, poses.nodes[node]+0x30))
        matrix = poses.skin(0, 30)[:,node]
        xyz = pos @ matrix[:,:,:3].swapaxes(1,2) + matrix[:,None,:,3]
        show = np.broadcast_to(poses.visibility(0)[:,node,None],(len(xyz),len(faces)))
    else:
        geometry = SimpleNamespace(materials=defaultdict(lambda: SimpleNamespace(layers=())))
        mesh = decode(data, poses=poses, textures=geometry)
        xyz, faces, show = mesh.posed(0), mesh.faces, mesh.visibility(0)
    if not np.isfinite(xyz).all() or len(show)!=len(xyz) or not show.any():
        raise ValueError('Unusable prop clip')
    meta = dict(model=poses.name, action=clip.name, seconds=round(clip.length,6),
                samples=len(xyz), nodes=len(poses.nodes), vertices=xyz.shape[1], triangles=len(faces))
    return meta, (xyz, faces, show)


def embedded(data):
    count, = unpack_from('>H', data, 10)
    rows = [unpack_from('>3I', data, 16+12*i) for i in range(count)]
    for slot, (tag, mode, at) in enumerate(rows):
        if mode == 1:
            end = min([p for _, _, p in rows if p>at]+[len(data)])
            if not at or not at<end or u32(data,at)!=0x01000004:
                raise ValueError('Bad mode 1 header')
            yield slot, data[at:end]


def collect(source, report):
    props, actors = [], []
    seen = {}
    table = [*report['moves'],dict(move=0, name='wzx_extend'),dict(move=0,name='fight_common')]
    for row in table:
        num = row['move']
        if num and not any(e['type']==4 or any(p.get('kind')=='sdr' for p in e.get('pages',()))
                           for e in row['resources']):
            continue
        ident = f'wzx_waza_{num:03d}' if num else row['name']
        for i,(code,kind,b) in enumerate(members(source.read(ident+'.fsys'))):
            ref = dict(pbr=num, island=row.get('island',0), name=row['name'], part=i, code=code)
            if kind==4 and num:
                meta, model = scene(b)
                actors.append(({**ref, **meta},model))
            if kind!=10:
                continue
            for slot, body in embedded(b):
                if body not in seen:
                    pos, faces = static_mesh(body, u32(body,28))
                    meta = dict(vertices=len(pos), triangles=len(faces), references=[])
                    seen[body] = meta
                    props.append((meta, (pos[None],faces,np.ones((1,len(faces)),bool))))
                seen[body]['references'].append(dict(**ref, slot=slot))
    return actors, props

BG = '#112333'
TINT = '#daeff3'
ACCENT = '#7ae3bb'


def crop(model, n):
    """Ignore the collapsed glove in the one-handed motions."""
    vert, faces, show = model
    if n not in (118,269):
        return model
    halves = vert.reshape(len(vert),2,479,3)
    extent = np.ptp(halves,axis=2).max(axis=(0,2))
    active = int(extent.argmax())
    if extent[1-active] > .001 or extent[active] < 1:
        raise ValueError('Unexpected visible glove count')
    lo = active*479
    use = (faces.min(axis=1)>=lo)&(faces.max(axis=1)<lo+479)
    return halves[:,active], faces[use]-lo, show[:,use]


def view(model, size, yaw, pitch, ids):
    """Neutral orthographic study. The views use one scale for a whole clip."""
    pos, faces, show = model
    y, p = np.radians((yaw,pitch))
    cy, sy, cp, sp = np.cos(y),np.sin(y),np.cos(p),np.sin(p)
    matrix = np.asarray(((cy,-sy*sp,-sy*cp),(0,-cp,sp),(sy,cy*sp,cy*cp)),np.float32)
    vert = pos @ matrix
    lo, hi = vert.min(axis=(0,1)),vert.max(axis=(0,1))
    extent = np.max((hi-lo)[:2])
    if not extent>1e-5:
        raise ValueError('Empty projection')
    vert = (vert - (lo+hi)*.5)/extent
    for frame in ids:
        image = Image.new('RGB',(size*3,size*3),BG)
        draw = ImageDraw.Draw(image)
        tri = vert[frame,faces[show[frame]]]
        normal = np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
        normal *= np.sign(normal[:,2:3])/np.maximum(1.e-10,np.linalg.norm(normal,axis=1,keepdims=True))
        z = tri[:,:,2].mean(axis=1)
        light = np.clip(.58 + .43*(normal @ (-.42,-.66,.61)) + z*.2, .22, 1)
        rgb = (light[:,None] * (210,242,246)).astype('i4')
        order = z.argsort(kind='stable')
        points = ((tri[:,:,:2]*.94+.5)*(size*3)).round().astype('i4')
        for corners, color in zip(points[order].reshape(-1,6).tolist(),rgb[order].tolist()):
            draw.polygon(corners,tuple(color))
        yield image.resize((size,size), Image.Resampling.LANCZOS)


def draw(rows, title, stills=None, size=128):
    columns = len(stills) if stills else 7
    height = size+(20 if stills else 40)
    width = size+(10 if stills else 28)
    count = len(rows) if stills else (len(rows)+columns-1)//columns
    left = 242 if stills else 18
    board = Image.new('RGB',(left+columns*width+12,62+count*height),BG)
    labels = ImageDraw.Draw(board)
    labels.text((18,14),title,ACCENT)
    prompt = 'Frames in source order sampled at five points' if stills else 'The first reference identifies each unique SDR page'
    labels.text((18,30),prompt+'   /   Neutral lighting, no material animation',TINT)
    for i,(meta,model) in enumerate(rows):
        first = meta if stills else meta['references'][0]
        label = first['name'].replace('_',' ').title()
        x, y = left, 54+height*(i if stills else i//columns)
        if stills:
            labels.text((18,y+42),f"{meta['pbr']:03d}   {label}",ACCENT)
            labels.text((18,y+60),meta['model']+'   /   '+meta['action'],TINT)
            labels.text((18,y+78),f"{meta['triangles']} triangles   {meta['seconds']:.2f} s",TINT)
            ids = [min(round(k*meta['samples']),meta['samples']-1) for k in stills]
            yaw, pitch = (20,14) if 'hand' not in meta['model'] else (4,8)
            model = crop(model,meta['pbr'])
            if meta['pbr']==269:
                yaw = 135
            if meta['pbr'] in (142,186):
                positions,f,s = model
                model = (positions-positions.mean(axis=1,keepdims=True),f,s)
                labels.text((18,y+96),'Camera follows flight',TINT)
        else:
            x += width*(i%columns)
            labels.text((x,y+size+1),f"{first['pbr']:03d}  {label}",ACCENT)
            text = f"{first['part']}.{first['slot']}   {meta['triangles']} triangles"
            labels.text((x,y+size+16),text,TINT)
            ids = [0]
            yaw, pitch = 34,24
        for col, pic in enumerate(view(model,size,yaw,pitch,ids)):
            board.paste(pic,(x+col*width,y))
    raw = BytesIO()
    board.save(raw,format='PNG')
    return raw.getvalue()


def main():
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('source',type=Path,nargs='?',default=OUT.parent/'wzx')
    cli.add_argument('--report',type=Path,default=OUT/'effects.json')
    cli.add_argument('--out',type=Path,default=OUT.parent/'scenes')
    cli.add_argument('--check',action='store_true')
    args = cli.parse_args()
    report = json.loads(args.report.read_text(encoding='utf8'))
    actors, props = collect(Source(args.source), report)
    total = sum(len(m['references']) for m, _ in props)
    if (len(actors), len(props), total) != (11,57,152):
        raise ValueError('Unexpected effect geometry count')
    results = dict(actors=[m for m,_ in actors], props=[m for m,_ in props])
    payload = {'scenes.json': (json.dumps(results,indent=2)+'\n').encode('utf8'),
               'actors.png':draw(actors,'Battle Revolution    /    Standalone move props',(.07,.28,.49,.70,.91)),
               'shapes.png':draw(props,'Battle Revolution    /    Particle shapes',size=114)}
    if not args.check:
        args.out.mkdir(parents=True,exist_ok=True)
    for key, body in payload.items():
        dest = args.out/key
        if args.check:
            if dest.read_bytes()!=body:
                raise ValueError(f'Scene report changed: {dest}')
        else:
            dest.write_bytes(body)
    verb = 'Verified' if args.check else 'Decoded'
    print(f'{verb} {len(actors)} clips, {total} particle model references and {len(props)} unique shapes')


if __name__ == '__main__':
    main()
