"""Distill move-specific 3D props into an optional, independently indexed PFX1 overlay.

Use the original staged FSYS files and the packed report. No creature animations
or event data are modified. For the ABI and timing guidance see docs/pbr-effects.md.
"""
from __future__ import annotations

from argparse import ArgumentParser
from copy import deepcopy
from dataclasses import dataclass
import json
from pathlib import Path
from struct import pack_into, unpack_from

import numpy as np
from PIL import Image, ImageDraw

from pbr_effects import OUT, SLOTS, Source, members, u32, save
from pbr_effects_scenes import crop, embedded, scene, static_mesh
from formats.pbr_effects_textures import STAGES, encode, verify_bank


@dataclass(frozen=True)
class Recipe:
    pbr: int
    stage: str
    yaw: int
    pitch: int
    height: int
    ticks: int
    frames: tuple[int, ...]
    start: int
    stop: int


# Active loop samples in source order at 30 Hz. Entrance/exit scale and
# optional hold times stay with the N64 presentation. Slot IDs are stable.
RECIPES = (
    Recipe(118,'launch',  0, 4,32,20,(9,11,14,16,19,21,24,26),30,80),
    Recipe(187,'launch',  0, 9,16,13,(8,10,12,14,16,18),39,90),
    Recipe(191,'launch', 34,23,32, 0,(0,),45,255),
    Recipe(269,'launch',136, 9,32,10,(11,13,14,15,17,19),45,95),
    Recipe(270,'hit',     0, 9,16,10,(12,13,14,15,16,18,19,20),45,95),
    Recipe(321,'hit',     0, 8,24,50,(8,13,18,22,25,30,35,41,46,50),0,70),
)
FIRST_KEY = 335


def extract(reader, r):
    files = members(reader.read(f'wzx_waza_{r.pbr:03d}.fsys'))
    next(files)
    code, kind, data = next(files)
    if r.pbr==191:
        if kind != 10:
            raise ValueError('Missing Spikes particle')
        (slot, body), = embedded(data)
        if slot:
            raise ValueError('Spikes resource moved')
        pos, faces = static_mesh(body, u32(body,28))
        meta = dict(model='Spikes',action='static',triangles=len(faces))
        mesh = (pos[None],faces,np.ones((1,len(faces)),bool))
        tint = bytes.fromhex('c1d7ee')
    else:
        if kind != 4:
            raise ValueError('Missing standalone hand prop')
        meta, mesh = scene(data)
        mesh = crop(mesh,r.pbr)
        # Preserve the slight ivory bias of the common hand diffuse color.
        material = u32(data,20)
        if not material:
            raise ValueError('Missing glove material table')
        at = u32(data,material)
        diffuse = data[at+0x64:at+0x67]
        if diffuse!=bytes.fromhex('cccbbe'):
            raise ValueError('Unexpected glove diffuse color')
        tint = bytes(round(c*255/max(diffuse)) for c in diffuse)
    return code, meta, mesh, tint


def raster(mesh, r):
    """Orthographic 8x supersampling with an independent fixed light."""
    xyz, faces, show = mesh
    yaw, pitch = np.radians((r.yaw,r.pitch))
    cy, sy, cp, sp = np.cos(yaw),np.sin(yaw),np.cos(pitch),np.sin(pitch)
    mat = np.asarray(((cy,-sy*sp,-sy*cp),(0,-cp,sp),(sy,cy*sp,cy*cp)),np.float64)
    xyz = xyz[list(r.frames)] @ mat
    show = show[list(r.frames)]
    lo, hi = xyz.min(axis=(0,1)),xyz.max(axis=(0,1))
    width, height = 32, r.height
    extent = np.asarray((width,height))
    scale = np.min((extent-1.5)/np.maximum((hi-lo)[:2],.001))
    xyz = (xyz - (lo+hi)*.5)*scale
    for positions, visible in zip(xyz, show):
        pic = Image.new('L',(8*width,8*height))
        draw = ImageDraw.Draw(pic)
        tri = positions[faces[visible]]
        norm = np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
        norm *= np.sign(norm[:,2:3])/np.maximum(1.e-9,np.linalg.norm(norm,axis=1,keepdims=True))
        z = tri[:,:,2].mean(axis=1)
        brightness = 165+93*(norm @ (-.34,-.71,.61)) + z*2.75
        shade = np.rint(np.clip(brightness,76,255)).astype('i4')
        order = z.round(4).argsort(kind='stable')
        poly = np.rint((tri[:,:,:2] + extent*.5)*8-.5).astype('i4')
        for points, color in zip(poly[order].reshape(-1,6).tolist(),shade[order].tolist()):
            draw.polygon(points,color)
        mask = pic.resize((width,height),Image.Resampling.LANCZOS)
        if not 32 < np.count_nonzero(np.asarray(mask)>=80) < width*height*.85:
            raise ValueError(f'Unusable prop mask for {r.pbr}')
        yield encode(mask,32)


def pack_overlay(reader, bank, report):
    magic, count, stride, _, length = unpack_from('>4sHHII',bank)
    if (magic,count,stride,length)!=(b'PFX1',SLOTS,16,len(bank)):
        raise ValueError('Invalid base bank')
    metadata = {m['move']:m for m in report['moves']}
    if any(k>=FIRST_KEY for m in metadata.values() for _,_,k in m.get('selected',())):
        raise ValueError('Source prop IDs collide with effect bank')
    start = 16+16*SLOTS
    pages = start+16*len(RECIPES)
    dest = bytearray(pages)
    moves = []
    for j,r in enumerate(RECIPES):
        m = metadata[r.pbr]
        iw = m['island']
        key = FIRST_KEY+j
        code, details, mesh, tint = extract(reader,r)
        if m['resources'][1]['code']!=code:
            raise ValueError('Move resource mismatch')
        selected = [[1,0,key]]
        resources = [dict(),dict(code=code,pages=[dict(image=key,slot=0)])]
        details.update(key=key,loop_ticks=r.ticks,frames=r.frames,yaw=r.yaw,pitch=r.pitch,
                       width=32,height=r.height,stage=r.stage,start=r.start,stop=r.stop,
                       bytes=len(r.frames)*16*r.height)
        moves.append(dict(m,selected=selected,resources=resources,prop=details))
        rec = start+16*j
        pos = 16+16*iw
        dest[pos:pos+16] = bank[pos:pos+16]
        pack_into('>I',dest,pos,rec)
        dest[pos+7] = 1
        fmt = STAGES.index(r.stage)<<2
        pack_into('>HBBBB3s3sHBB',dest,rec,len(dest)//16,32,r.height,len(r.frames),
                  fmt,tint,tint,key,r.start,r.stop)
        frames = list(raster(mesh,r))
        if len(set(frames))!=len(frames):
            raise ValueError(f'Duplicate prop pose for {r.pbr}')
        for image in frames:
            if len(image)!=16*r.height:
                raise ValueError('Unexpected mask span')
            dest.extend(image)
    pack_into('>4sHHII',dest,0,b'PFX1',SLOTS,16,pages,len(dest))
    verify_bank(dest,moves)
    if len(dest)>24*1024:
        raise ValueError('Prop budget exceeded')
    summary = dict(packed_groups=len(moves), packed_bytes=len(dest), index_bytes=pages,
                   packed_frames=sum(len(r.frames) for r in RECIPES),
                   camera_names=report['summary']['camera_names'])
    return bytes(dest), dict(summary=summary,moves=moves)


def merge_banks(bank, report, overlay, manifest):
    """Rebase both image arenas. Keep one index, up to six ordered layers per cue."""
    verify_bank(bank,report['moves'])
    verify_bank(overlay,manifest['moves'])
    merged = deepcopy(report)
    props = {m['move']:m for m in manifest['moves']}
    start = 16+16*SLOTS
    result = bytearray(bank[:start])
    first_base = u32(bank,8)
    first_aux = u32(overlay,8)
    records = manifest['summary']['packed_groups']-1  # Taunt gives up one accent
    pages = first_base+16*records
    second = pages+len(bank)-first_base
    masks = {}
    kept = 0
    max_span = 0
    for m in merged['moves']:
        if not m['island']:
            continue
        pos = 16+16*m['island']
        count = bank[pos+7]
        rows = []
        extra = props.get(m['move'])
        if extra:
            if bank[pos+4:pos+7]!=overlay[pos+4:pos+7] or bank[pos+8:pos+16]!=overlay[pos+8:pos+16]:
                raise ValueError('Mismatched overlay timing')
            if count==6:
                if m['move']!=269 or m['selected'][-1][2]!=26:
                    raise ValueError('Only the final Taunt accent can be omitted')
                m['selected'].pop()
                count -= 1
            at = u32(overlay,pos)
            rows.append((overlay,at,second-first_aux))
            details = extra['prop']
            m['prop'] = details
            m['selected'].insert(0,extra['selected'][0])
            resource = m['resources'][1]
            if resource['type']==4 and 'pages' not in resource:
                resource['pages']=[dict(slot=0,kind='sdr')]
            source, = resource['pages']
            if source.get('kind')!='sdr' or 'image' in source or source['slot']!=0:
                raise ValueError('Invalid prop alias')
            source.update(image=details['key'],width=details['width'],height=details['height'],
                          frames=len(details['frames']),derived=True)
        for j in range(count):
            rows.append((bank,u32(bank,pos)+16*j,pages-first_base))
        if not rows:
            continue
        pack_into('>I',result,pos,len(result))
        result[pos+7] = len(rows)
        span = 0
        kept += 1
        for data, at, shift in rows:
            group = bytearray(data[at:at+16])
            src,w,h,length,style = unpack_from('>HBBBB',group)
            key, = unpack_from('>H',group,12)
            size = w*h*2 if style&1 else w*h//2
            span += size
            offset = src*16+shift
            pack_into('>H',group,0,offset//16)
            stamp = offset, w, h, length, style&1
            if masks.setdefault(key,stamp)!=stamp:
                raise ValueError('Non-unique group ID')
            result.extend(group)
        max_span = max(max_span,span)
    if len(result)!=pages or max_span>7680:
        raise ValueError('Overlay footprint changed')
    result.extend(bank[first_base:])
    result.extend(overlay[first_aux:])
    pack_into('>II',result,8,pages,len(result))
    verify_bank(result,merged['moves'],limit=272*1024)
    merged['summary'].update(index_bytes=pages, packed_groups=len(masks),
        large_groups=sum(max(w,h)==32 for _,w,h,*_ in masks.values()), packed_bytes=len(result),
        packed_frames=sum(length for _,_,_,length,_ in masks.values()),
        packed_layers=(pages-start)//16, packed_moves=kept, max_layer_bytes=max_span)
    return bytes(result), merged


def main():
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('source',type=Path,nargs='?',default=OUT.parent/'wzx')
    cli.add_argument('--report',type=Path,default=OUT)
    cli.add_argument('--out',type=Path,default=OUT.parent/'props')
    cli.add_argument('--merged',type=Path,help='Also emit a combined bank in a separate directory')
    cli.add_argument('--check',action='store_true')
    args = cli.parse_args()
    if args.report.resolve()==args.out.resolve():
        raise ValueError('The overlay must stay separate from the base bank')
    if args.merged and args.merged.resolve() in {args.out.resolve(),args.report.resolve()}:
        raise ValueError('Use an independent output directory for the merged bank')
    source = Source(args.source)
    bank = (args.report/'pbrfx.bin').read_bytes()
    report = json.loads((args.report/'effects.json').read_text(encoding='utf8'))
    data, manifest = pack_overlay(source,bank,report)
    if not args.check:
        args.out.mkdir(parents=True,exist_ok=True)
    save(args.out/'pbrfx.bin',data,args.check)
    save(args.out/'effects.json',(json.dumps(manifest,indent=2)+'\n').encode('utf8'),args.check)
    verb = 'Verified' if args.check else 'Packed'
    print(f"{verb} {manifest['summary']['packed_frames']} pose masks, {len(data)} bytes")
    if args.merged:
        combined, merged = merge_banks(bank, report, data, manifest)
        if not args.check:
            args.merged.mkdir(parents=True,exist_ok=True)
        save(args.merged/'pbrfx.bin',combined,args.check)
        save(args.merged/'effects.json',(json.dumps(merged,sort_keys=True,separators=(',',':'))+'\n').encode('utf8'),args.check)
        print(f"{verb} {merged['summary']['packed_moves']} layered moves, {len(combined)} bytes")


if __name__=='__main__':
    main()
