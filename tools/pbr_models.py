"""Convert IslandWalker's supplied Hoenn and Sinnoh SDRs to the N64 body bank.

Decode only the working copies in the archive's build/model-sources. Keep the exact input
records, lossless conversions and cartridge models in separate directories.
"""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from struct import pack_into, unpack_from
import json
import os
import re
import sys

import numpy as np
from cry_bank import SPECIES
from library import library
from creatures.pbr_geometry import decode
from creatures.pbr_pages import windows, bake
from creatures.pbr_reduction import reduce, rows, normalized, ordered
from stadium_models import ROOT, encode_model, idle, mesh as packed_mesh

SOURCE=library('build/model-sources/Battle-Revolution')
CACHE=ROOT/'build/pbr/cartridge'
SPEC={i:d for i,d in SPECIES.items() if 252<=d<=493}
SPEC[501]=421                       # Sunshine Cherrim has its own mesh
# Rendering aliases only. Keep these out of party, move and trade records.
FEMALE={key:560+i for i,key in enumerate(sorted(i for i,d in SPEC.items() if
             d in (322,323,350,369,403,404,405,424,453,454,456,457,461,464,465,473)))}
PARENT={v:k for k,v in FEMALE.items()}
SPEC.update({v:SPEC[k] for k,v in FEMALE.items()})
NAMES={int(i):k for k,i in re.findall(r'BD_([A-Z_0-9]+) = (\d+),',
       (ROOT/'src/battle_data_ids.inc').read_text().split('BD_MARSHADOW_ZENITH')[0])}
ROLES=('idle','attack','critical','hit','faint')
ACTIONS=[(i,255) for i in range(1,5)]


def blend_skin(m,ix,frames):
    # The draw transform after skinning is normally identity, but a few
    # bones use a differently scaled outer attachment (e.g. Swablu).
    result=sum(frames[:,m.joints[ix,k]]*m.weights[ix,k,None,None] for k in range(4))
    for node,post in m.post.items():
        which=np.flatnonzero(m.vertex_nodes[ix]==node)
        if len(which):
            outer=frames[:,node,:,:3]@post
            outer[:,:,3]+=frames[:,node,:,3]
            result[:,which]=outer[:,None,:,:3]@result[:,which]
            result[:,:,:,3][:,which]+=outer[:,None,:,3]
    return result


def group_skin(m,ix,samples,positions,bones):
    """Approximate a weighted rig with a palette of animated affine parts.

    Compare the *motion* at each point over the real clips. A quiet accessory
    can share its driver's matrix, while a feather tip and the lip of a jaw
    receive independent transforms. The N64 applies just one per vertex.
    """
    start=positions[0]
    scale=max(.0001,np.ptp(start,axis=0).max())
    # Give duplicate seam vertices identical transforms.
    same,group=rows(np.rint(positions[::3].transpose(1,0,2).reshape(len(ix),-1)*
                            (20000/scale)).astype('i4'))
    start=start[same]
    want=positions[:,same]
    normals=blend_skin(m,ix[same],samples)[:,:,:,:3]
    inv=np.linalg.pinv(normals[0],rcond=.015)
    base=normals@inv
    # Very small sub-parts can be invisible by scale in the first pose.
    # Use the nearest rotation for the initial guess in that case.
    u,s,v=np.linalg.svd(base)
    prior=(u*np.minimum(s,2.5)[:,:,None,:])@v
    indices=[]
    label=np.zeros(len(same),'i4')
    errors=np.full(len(same),1.e20)
    next_i=int(np.sum((start-start.mean(axis=0))**2,axis=1).argmin())
    for step in range(min(bones,len(same))):
        indices.append(next_i)
        # One candidate acts about its own anchor in the first frame.
        out=np.einsum('fij,pj->fpi',prior[:,next_i],start-start[next_i])
        err=out+want[:,next_i,None,:]-want
        sq=np.einsum('fvi,fvi->fv',err,err)/scale**2
        score=.83*sq.mean(0)+.17*sq.max(0)
        update=score<errors
        label[update]=step
        errors[update]=score[update]
        next_i=errors.argmax()
        if errors[next_i]<.0026**2:break
    return label[group],np.array(indices),same,inv


class Model:
    pbr=True
    fire=None
    channels={}
    mirror=set()
    mirror_t=set()
    variants=()
    def __init__(self,species,budget=810,bones=40,source=SOURCE,variant=0,dex=None):
        self.species=species
        base=PARENT.get(species,species)
        self.name=NAMES.get(base,str(base)).title()+(' F' if species!=base else '')
        dex=SPEC[species] if dex is None else dex
        self.dex=dex
        if species==501 or species in PARENT:variant=2
        data=(source/f'{dex:03}-{variant}.sdr').read_bytes()
        shiny=(source/f'{dex:03}-{variant+1}.sdr').read_bytes()
        m=decode(data)
        # The aura is an additive, nearly coincident shell on top of
        # Rotom. Manaphy's antenna lights are camera-facing glow quads.
        # Their diffuse layers must not write opaque depth.
        skip={479:(2,),490:(0,1)}.get(dex,())
        if skip:
            keep=~np.isin(m.materials,[m.textures.by_index[j].offset for j in skip])
            m.faces,m.materials,m.nodes,m.cull=(a[keep] for a in (m.faces,m.materials,m.nodes,m.cull))
        roles=list(ROLES)
        if 'run' in m.poses.clip_names and m.poses.clips[m.poses.clip_id('run')].length>=.2:
            roles.append('run')
        self.actions=[(i,255) for i in range(1,len(roles))]
        motions=[m.poses.skin(role) for role in roles]
        pick=[np.linspace(0,len(mats)-1,min(len(mats),9),dtype=int) for mats in motions]
        sample=np.concatenate([mats[sel] for mats,sel in zip(motions,pick)])
        preview=m.deform(sample)
        faces,mats=reduce(m,preview,budget)
        ix,idx=np.unique(faces.ravel(),return_inverse=True)
        back=idx.reshape(-1,3)
        self.original=int(m.visibility('idle')[0].sum())
        self.triangles=len(faces)
        self.fit(m,motions,roles,ix,sample,preview[:,ix],bones)
        normal=m.deform(motions[0][0],True)[ix]
        if dex in (262,305,306,323):
            # The original armour and fur contain hard normal splits even
            # within one continuous UV island. Reuse those corner loads.
            _,idx2=rows(np.rint(np.column_stack((preview[0,ix]*1000,
                        m.uvs[ix,0]*4096))).astype('i4'))
            summed=np.zeros((idx2.max()+1,3))
            np.add.at(summed,idx2,normal)
            smoothed=normalized(summed[idx2])
            normal=np.where((np.linalg.norm(smoothed,axis=1)>.5)[:,None],smoothed,normal)
        normal=np.rint(normal*127).astype('i4')
        cols=windows(m,shiny)
        self.tris=defaultdict(list)
        self.closed={}
        self.cull=set()
        self.textures={}
        self.rare={}
        from creatures.mega_finish import PBR_FINISH
        finish=PBR_FINISH.get(species)
        for slot,k in enumerate(np.unique(mats)):
            selected=mats==k
            if np.all(m.cull[m.materials==k]==2):self.cull.add(slot)
            st,pairs,blink=bake(m,cols,k,faces[selected])
            if finish is not None:
                st,pairs=finish(slot,st,pairs,preview[0,faces[selected]])
            reg,alt=pairs
            self.textures[slot]=reg[0]
            if blink:self.closed[slot]=reg[1]
            self.rare[slot]=alt
            uv=np.rint(st*np.array(reg[0].size)*32).astype('i4')
            xyz=self.origin
            entries=[]
            for tri,tex in zip(back[selected],uv):
                entries.append(tuple((int(self.groups[v]),*xyz[v].tolist(),*t.tolist(),*normal[v].tolist())
                                  for v,t in zip(tri,tex)))
            self.tris[slot]=list(ordered(entries))
        self.used=list(range(len(self.keys[0][0])))
        self.roles=[m.poses.clips[m.poses.clip_id(r)].name for r in roles]

    def fit(self,m,motions,roles,ix,sample,preview,bones):
        labels,seeds,unique,inv=group_skin(m,ix,sample,preview,bones)
        # Every part is anchored at its own centroid. This keeps fixed-point
        # translation error small even on Wailord and stretched wings.
        q=preview[0]
        scale=np.ptp(q,axis=0).max()
        active=np.unique(labels)
        self.groups=np.searchsorted(active,labels)
        clusters=[np.flatnonzero(labels==g) for g in active]
        anchors=np.array([q[c].mean(0) for c in clusters])
        self.origin=q-anchors[self.groups]
        # Regularize against each seed's own blended skin matrix. This
        # prevents flat/line parts from losing their normals during motion.
        params=[]
        for use in clusters:
            local=self.origin[use].astype('f8')
            cov=local.T@local
            strength=(scale*.041)**2
            params.append((local@np.linalg.inv(cov+strength*np.eye(3))).astype('f4'))
        centers=seeds[active]
        self.keys=[]
        self.deviation=[]
        for role,mat in zip(roles,motions):
            target=m.deform(mat)[:,ix]
            default=blend_skin(m,ix[unique[centers]],mat)[:,:,:,:3]@inv[centers]
            u,s,v=np.linalg.svd(default)
            default=(u*np.minimum(s,2.75)[:,:,None,:])@v
            result=np.empty((len(mat),len(active),3,4),np.float32)
            for j,c in enumerate(clusters):
                local=self.origin[c]
                mean=target[:,c].mean(axis=1)
                res=target[:,c]-mean[:,None]-local@default[:,j].transpose(0,2,1)
                result[:,j,:,:3]=default[:,j]+res.transpose(0,2,1)@params[j]
                result[:,j,:,3]=mean
            result[:,:,:,:3]=result[:,:,:,:3].clip(-6.8,6.8)
            diff=np.einsum('nvij,vj->nvi',result[:,self.groups,:,:3],self.origin)
            diff+=result[:,:,:,3][:,self.groups]-target
            error=np.linalg.norm(diff,axis=2)/scale
            self.deviation.append([round(float(np.sqrt((error**2).mean())),5),round(float(error.max()),5)])
            if role=='run':
                # A short planted running cycle for walking back after a hit.
                # Anchor to the idle pelvis instead of transporting the
                # creature twice when the field also supplies a root path.
                path=target.mean(axis=1)
                correction=q.mean(axis=0)-path
                correction[:,1]=q[:,1].min()-target[:,:,1].min(1)
                result[:,:,:,3]+=correction[:,None,:]
            self.keys.append(result)

    def poses(self,clip=0):
        return self.keys[clip].copy()

    def recolor(self,species,form,shiny,k,img):
        return self.rare[k][int(bool(img.info.get('closed')))] if shiny else img


def convert(arg):
    species,budget,bones,cache=arg
    if species not in SPEC:
        from creatures.pbr_mega import convert as convert_mega
        return convert_mega(arg)
    name=f'{species:03}'
    out=cache/(name+'.body')
    info=cache/(name+'.json')
    error=None
    if species in (265,266,267):
        budget=min(budget,670 if species==266 else 705)
    if species==251:budget=min(budget,690)
    if species in (315,280,281,287):
        bones=max(bones,54)
    for target in [budget,int(budget*.89),int(budget*.73),int(budget*.60)]:
        try:
            model=Model(species,target,bones)
            message=StringIO()
            with redirect_stdout(message):
                blob,colors,common,pages=encode_model(model,model.recolor)
            if int(unpack_from('>H',blob,2)[0])>1000 and target>budget*.74:continue
            report=dict(species=species,dex=model.dex,name=model.name,source=model.original,
                        triangles=model.triangles,pages=pages,common=common,colors=colors,
                        bytes=len(blob),roles=model.roles,bones=len(model.used),
                        blink=bool(model.closed),deviation=model.deviation,
                        vertices=unpack_from('>H',blob,2)[0])
            out.write_bytes(blob)
            info.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
            return species,message.getvalue().strip()
        except (AssertionError,OverflowError) as ex:
            import traceback
            error=traceback.format_exc()
    raise ValueError(f'{species} failed:\n{error}')


def assemble(which,cache):
    from formats.monster_compact import write_alias
    lookup=16*(1+len(which))
    packed=bytearray(lookup+2*576)
    pack_into('>4sHHII',packed,0,b'IWM1',len(which),576,lookup,3)
    table=[]
    for j,i in enumerate(which):
        item=json.loads((cache/f'{i:03}.json').read_text())
        blob=(cache/f'{i:03}.body').read_bytes()
        assert item['species']==i and item['bytes']==len(blob)
        assert 0<i<576
        write_alias(packed,lookup+2*i,j+1,0)
        pack_into('>HHIII',packed,16+16*j,i,item['colors'],len(packed),item['common'],item['pages'])
        packed.extend(blob)
        table.append(item)
    print(f"{len(which)} forms, {len(packed):,} bytes, "
          f"{sum(x['source'] for x in table):,} -> {sum(x['triangles'] for x in table):,} triangles, "
          f"peak {max(x['common']+x['pages'] for x in table):,} resident bytes")
    from stadium_models import cartridge_bank
    return cartridge_bank(packed)


if __name__=='__main__':
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('species',type=int,nargs='*',help='IslandWalker IDs, default all available Gen 3/4 species')
    parser.add_argument('--jobs',type=int,default=2)
    parser.add_argument('--budget',type=int,default=810)
    parser.add_argument('--bones',type=int,default=40)
    parser.add_argument('--reuse',action='store_true',help='use complete records already in --cache')
    parser.add_argument('--check',action='store_true')
    parser.add_argument('--cache',type=Path,default=CACHE)
    parser.add_argument('--output',type=Path,default=ROOT/'filesystem/pbr.bin')
    args=parser.parse_args()
    from creatures.pbr_mega import BASE as MEGA
    available=set(SPEC)|set(MEGA)
    ids=sorted(set(args.species or available))
    if not set(ids)<=available:parser.error('No supplied SDR or reference for some requested IDs')
    if args.species and args.output==ROOT/'filesystem/pbr.bin':
        parser.error('Set an alternate --output for a partial bank')
    args.cache.mkdir(exist_ok=True,parents=True)
    pending=[(i,args.budget,args.bones,args.cache) for i in ids
             if not (args.reuse and (args.cache/f'{i:03}.json').exists() and (args.cache/f'{i:03}.body').exists())]
    os.environ['OPENBLAS_NUM_THREADS']='1'
    if args.jobs==1:
        for i,message in map(convert,pending):print(i,message,flush=True)
    elif pending:
        with ProcessPoolExecutor(max_workers=args.jobs) as worker:
            for i,message in worker.map(convert,pending):
                print(i,message,flush=True)
    data=assemble(ids,args.cache)
    if not args.species and args.output==ROOT/'filesystem/pbr.bin':
        header=ROOT/'src/pbr_gender.inc'
        text='// Render aliases only. Generated by tools/pbr_models.py.\n'
        text+='static const uint16_t female_models[16]={'+','.join(map(str,FEMALE))+'};\n'
        if args.check:assert header.read_text()==text,header
        else:header.write_text(text,newline='\n')
    if args.check:assert args.output.read_bytes()==data,args.output
    else:args.output.write_bytes(data)
