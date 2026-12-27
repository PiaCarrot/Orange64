"""Bake the supplied regional and later rigs into IslandWalker N64 actors.

One body atlas, small facial pages, the same skeleton for both palettes,
and short matrix clips compatible with the other IWM1 banks.
"""
from pathlib import Path
import argparse
import struct

import numpy as np
from PIL import Image

from creatures.variant_source import Source, ALIASES, sources
import mega_models as za
import stadium_models as sm

TARGET={
    343:454,344:673,345:373,371:469,372:503,373:595,400:623,412:527,416:669,
    515:792,533:747,537:620,539:649,540:592,541:592,552:527,
    346:460,347:580,348:510,349:670,350:426,351:632,352:490,353:565,
    354:680,355:474,356:568,357:450,358:562,359:551,360:680,361:432,
    362:590,363:563,364:346,365:463,366:599,367:501,368:604,374:487,
    375:377,376:563,377:447,378:536,379:572,380:666,384:770,385:448,
    386:694,390:616,391:554,392:629,394:690,397:753,398:525,399:645,
    401:480,403:563,404:609,405:613,407:541,408:560,409:595,422:543,
    425:354,426:603,427:462,428:557,436:496,437:575,447:514,448:465,
    449:630,450:668,451:680,452:651,453:723,454:531,455:717,456:419,
    457:383,458:453,459:524,460:531,461:661,462:463,463:616,464:689,
    465:379,466:637,467:638,468:638,483:696,490:634,491:608,492:407,
    499:565,500:483,546:622,547:760,548:736,549:758,
}


def page_shape(image,uv,eye,faces):
    # Select just the active part of a multi-expression page, especially
    # the 3DS atlases where the normal eye occupies only 1/8 of the bitmap.
    bounds=np.array([uv.min((0,1)),uv.max((0,1))])*image.size
    left,top=np.floor(bounds[0]-1).astype(int).clip(0,np.array(image.size)-1)
    right,bottom=np.ceil(bounds[1]+1).astype(int).clip([left+1,top+1],image.size)
    aspect=(right-left)/(bottom-top)
    if eye:
        size=(32,28)
        if aspect>=1.5:size=(44,20)
        elif aspect<.6:size=(20,36)
    elif faces<28:size=(16,16)
    else:
        size=(48,42)
        if aspect>=1.35:size=(64,32)
        if aspect<.72:size=(32,64)
    return (left,top,right,bottom),size


def make_tile(image,uv,box,size,paint=None,*,precise=False):
    # The unused area between UV charts often contains pure black.
    # Downsample only covered texels. Pad the edge by propagating the
    # nearest valid colour so the N64's 3-tap filter won't outline seams.
    from PIL import ImageDraw
    im=image.crop(box).convert('RGB')
    mask=Image.new('L',im.size)
    painter=ImageDraw.Draw(mask)
    points=np.floor(uv*im.size).astype(int)
    for tri in points.reshape(-1,6).tolist():painter.polygon(tri,fill=255)
    im.putalpha(mask)
    pixels=np.array(im.resize(size,Image.Resampling.BOX))
    if precise:
        # At a one-pixel seam, 8-bit premultiply / unpremultiply can
        # turn a dark gray texel into pure red or blue. Keep coverage
        # and weighted channels in floating point until the final mix.
        def lower(values):
            return np.array(Image.fromarray(values).resize(size,Image.Resampling.BOX))
        covered=np.array(mask,dtype='f4')*(1/255.)
        alpha=lower(covered)
        low=(alpha>0)&(alpha<.99999)
        for channel in range(3):
            rgb=lower(np.array(im.getchannel(channel),dtype='f4')*covered)
            pixels[low,channel]=np.rint(rgb[low]/alpha[low]).clip(0,255)
        pixels[low,3]=np.maximum(pixels[low,3],1)
    active=pixels[:,:,3]>0
    if paint:paint(pixels)
    # A chart may be a single texel wide, so keep even partial cells.
    if not active.any():
        return image.crop(box).convert('RGB').resize(size,Image.Resampling.BOX).convert('RGBA')
    for _ in range(2):
        p=np.pad(pixels[:,:,:3].astype(float),((1,1),(1,1),(0,0)))
        a=np.pad(active.astype(float),1)
        top=p[:-2,1:-1];bottom=p[2:,1:-1]
        cnt=a[:-2,1:-1]+a[2:,1:-1]+a[1:-1,:-2]+a[1:-1,2:]
        fill=(top+bottom+p[1:-1,:-2]+p[1:-1,2:])/np.maximum(1,cnt[:,:,None])
        pixels[~active,:3]=np.rint(fill[~active]).clip(0,255)
        active|=cnt>0
    pixels[:,:,3]=255
    return Image.fromarray(pixels)


def charts(src):
    """Keep the original UV corners, including both sides of a seam."""
    from types import SimpleNamespace
    from creatures.pbr_reduction import reduce
    pages=sorted({p.page for p in src.parts})
    def flat(key):
        data=np.concatenate([getattr(p,key) for p in src.parts])
        return data.reshape(-1,*data.shape[2:])
    xyz,n,uv,b=map(flat,('p','n','uv','bone'))
    material=np.repeat([pages.index(p.page) for p in src.parts],[len(p.p) for p in src.parts])
    # Several ribbons and jagged manes have coincident reversed faces.
    # Tiny3D already draws these pieces two-sided. Keep one side before
    # welding so each edge has two incident faces rather than four.
    from creatures.pbr_reduction import rows
    _,welded=rows(np.rint(xyz*30000/np.ptp(xyz,axis=0).max()).astype('i4'))
    take,_=rows(np.sort(welded.reshape(-1,3),axis=1))
    live=np.zeros(len(material),bool)
    live[take]=True
    mesh=SimpleNamespace(
        visibility=lambda role: live[None],
        posed=lambda *args,**kwargs: n[None],
        faces=np.arange(len(xyz)).reshape(-1,3),
        uvs=uv,materials=material,
        textures=SimpleNamespace(materials=[SimpleNamespace(name=q,image=src.pages[q]) for q in pages]))
    if src.iw==456:
        # Keep the tiny paired pupil rings intact. An unconstrained
        # reduction collapses each dark oval to a single triangle.
        eye=next(k for k,name in enumerate(pages) if 'eye' in name)
        pupil=(material==eye)&(uv[mesh.faces,1].max(1)<.25)
        welded_tri=np.sort(welded.reshape(-1,3),axis=1)
        cap=pupil & live & (np.diff(welded_tri,axis=1)>0).all(1)
        live[pupil]=False
        faces,indices=reduce(mesh,xyz[None],src.face_target-int(cap.sum()))
        faces=np.concatenate((faces,mesh.faces[cap]))
        indices=np.concatenate((indices,material[cap]))
    elif src.iw==390:
        # Coin relief is denser than the character and the lid combined.
        # Reserve the rim and both eyes separately so they retain their UVs.
        names=np.repeat([p.name for p in src.parts],[len(p.p) for p in src.parts])
        all_faces,all_materials=[],[]
        for masks,count in ((('box_a',),148),(('box_b',),109),(('coin_a',),66),
                            (('eye_a',),77),(('body','feeler'),216)):
            current=live & np.isin(names,masks)
            mesh.visibility=lambda role: current[None]
            f,k=reduce(mesh,xyz[None],count)
            all_faces.append(f)
            all_materials.append(k)
        faces,indices=np.concatenate(all_faces),np.concatenate(all_materials)
    else:
        faces,indices=reduce(mesh,xyz[None],src.face_target)
    brush=None
    if getattr(src,'materials_enabled',False):
        from creatures.variant_materials import brushes
        brush=brushes(src)
    parts=[]
    normal={}
    shiny={}
    for key in np.unique(indices):
        ix=faces[indices==key]
        page=pages[key]
        reg=src.pages[page]
        eye='eye' in page.lower()
        coords=uv[mesh.faces[material==key]]
        box,size=page_shape(reg,coords,eye,len(ix))
        if page=='mouth':size=(48,24)
        def local(st):
            return ((st*reg.size-box[:2])/(np.array(box[2:])-box[:2])).clip(0,1)
        island=local(coords)
        paint=brush(page,island,box,size) if brush else None
        palette_pairs=[(src.pages,normal),(src.alternate,shiny)]
        if src.iw==412:palette_pairs.extend(zip(src.zenith,src.extra))
        for origin,dest in palette_pairs:
            image=origin[page]
            # UVs refer to the full page in both palettes. Some supplied
            # shiny material masks (e.g. Alolan Raichu) are half-size.
            # A regular pixel crop of the smaller page reads black padding.
            if image.size!=reg.size:
                image=image.resize(reg.size,Image.Resampling.BILINEAR)
            dest[key]=make_tile(image,island,box,size,paint,precise=src.iw!=515 or 'A1.' in page)
        p=xyz[ix]
        if eye and src.iw not in (456,457):
            p+=n[ix]*.0075*np.ptp(xyz,axis=0).max()
        part=za.Piece(page,key,p,local(uv[ix]),n[ix],b[ix])
        parts.append(part)
    if src.iw==457 and getattr(src,'materials_enabled',False):
        from creatures.mega_finish import electrode
        electrode(parts,normal,shiny)
    return parts,normal,shiny


def reduce_mesh(src):
    return charts(src)


def drivers(src):
    names=set('waist spine spine_01 spine_02 neck neck_01 head head_01 jaw lower_jaw '
              'tail tail_01 tail_03 tail_06 tail_10 tail_15 tail_19'.split())
    for side in ('left_','right_'):
        names.update(side+k for k in ('arm','arm_01','arm_02','leg_01','leg_02','wing','wing_a_01',
                                     'wing_a_03','ear','ear_01','feeler_a_01','feeler_a_04'))
    extra={
        344:' '.join('feeler_%s_%02d'%(k,n)for k in 'abc'for n in (1,3,5,7,9)),
        345:'tail_02 jaw_a jaw_b jaw_d jaw_e left_feeler right_feeler feeler_a feeler_b feeler_c',
        349:'hair_01 hair_05 hair_09 hair_12',
        354:'feeler_c_06 feeler_c_03 feeler_d_01 feeler_d_04 left_feeler_a_07 right_feeler_a_07',
        358:'left_arm_04 right_arm_04 left_arm_06 right_arm_06',
        361:'cloth_a_01 cloth_a_04 cloth_a_07 cloth_a_10',
        362:'cloth_a_01 cloth_a_04 cloth_a_07 cloth_f_01 cloth_f_04 cloth_f_07',
        363:'feeler_b left_feeler_a_08 right_feeler_a_08',
        374:'tail_b',375:'feeler_h_01',376:'feeler_b_01',
        371:'left_hand right_hand hair',372:'left_hand right_hand hair',373:'left_hand right_hand',
        379:'feeler_g_01',380:'feeler_a_01',
        386:' '.join('%s_arm_%s_0%d'%(side,k,n)for side in ('left','right')for k in 'ab' for n in (1,2)),
        390:'waist_sub cloth_a_05',391:'root_cloth',392:'left_ear_a_01 right_ear_a_01',
        398:'center_feeler_a',399:'center_feeler_a center_feeler_c_01',400:'center_feeler_a center_feeler_b_01',
        405:'feeler_c_01',408:'feeler_01 feeler_04',412:'hair hair_a_01',
        416:'waist_sub left_shoulder right_shoulder',426:'spine_a_01 spine_b_01 spine_c_01 head_a head_b head_c',
        452:'left_wing_a right_wing_a',
        453:'left_tail_a_01 right_tail_a_01 hair_a_01',
        461:'hair_01 hair_05 hair_09',
        464:'left_hair_c_01 right_hair_c_01 center_feeler_01',
        466:'center_tail_01 left_tail_01 right_tail_01',
        499:'feeler_b',500:'tail_b',
        515:('waist_a waist_b spine_b head_b tail_b_01 lower_jaw_02 '+
              ' '.join('child_%s_%s_0%d'%(side,part,n)for side in ('left','right') for part in ('arm','leg') for n in (1,2))),
        537:'feeler_a_01 feeler_a_04',
        548:'left_hair_a_01 right_hair_a_01 left_hair_b_01 right_hair_b_01 left_hair_c_01 right_hair_c_01',
    }
    i=src.iw
    names.update(extra.get(i,'').split())
    if i in (379,380):names.update('hair_'+l+'_01' for l in 'abcdefghij')
    if i in (384,549):
        names.update('waist_'+l for l in 'abcdef')
        names.update(side+part for side in ('left_','right_') for part in ('arm_a','arm_b_01'))
    if i==397:
        for l in 'abcde':names.update(('neck_'+l+'_01','neck_'+l+'_05','head_'+l))
    if i==546:
        for side in ('left_','right_'):names.update(side+'arm_%02d'%k for k in (4,6,8,10))
    if i==547:
        for side in ('left_','right_'):
            for c in 'abcd':
                names.update(side+'arm_'+c+'_'+s for s in ('01','02'))
    if i in (456,457):return {'waist'}
    return names & src.bones.keys()


class Model(za.Mega):
    reduce_mesh=staticmethod(reduce_mesh)
    stride=True
    stride_clip=(6,0,12)

    def __init__(self,src):
        src.links=drivers(src)
        if src.iw==412:
            other=Source(552,src.face_target)
            src.zenith=other.pages,other.alternate
            src.extra={},{}
        super().__init__(src,None)
        self.name=src.label.lstrip('#0123456789 ')
        self.actions=[(k,255) for k in (1,2,3,4,5)]
        self.ground=self.floor
        self.take=getattr(src,'take',None)
        if src.iw==391:
            from creatures.coin_model import finish
            finish(self,src)
        if src.iw==412:
            self.variants=[552]
            self.zenith=src.extra

    def poses(self,clip=0):
        from creatures.variant_motion import animate
        return animate(self,clip)


def create(i,target=None,*,materials=False):
    # Leave unpainted bases available to regional derivatives.
    src=Source(i,target or TARGET[i])
    src.materials_enabled=materials
    if materials and i in (356,401):
        from creatures.island_finishes import clodsire,pangoro
        (clodsire if i==401 else pangoro)(src)
    if materials and i==515:
        from creatures import kangaskhan_materials as mother
        src.armor_mask=next(im.copy() for name,im in src.pages.items() if 'BodyA' in name)
        mother.hide(src,mother.reference())
        model=Model(src)
        mother.armor(model,src)
        return model
    return Model(src)


REUSE={552:(412,2),**{i:(base,0) for i,base in ALIASES.items()}}
PRIMARY=tuple(sorted(set(TARGET)-set(REUSE)))


def encode(i):
    m=create(i,materials=True)
    def color(species,form,alt,k,page):
        assert species==m.species
        if form==552:return m.zenith[alt][k]
        return m.shiny[k] if alt else page
    payload,n,mesh,page=sm.encode_model(m,color)
    assert n==(4 if i==412 else 2)
    assert len(payload)%16==0 and mesh+page<=sm.SLOT_BYTES
    return struct.pack('>HHIII',i,n,len(payload),mesh,page)+payload


def pack(models,primary=None):
    from formats.monster_compact import MAX_RIGS, read_alias, write_alias
    if primary is None:primary=PRIMARY
    assert len(set(primary))==len(primary) and len(primary)<=MAX_RIGS
    lookup=16*(1+len(primary))
    packed=bytearray(lookup+2*560)
    struct.pack_into('>4sHHII',packed,0,b'IWM1',len(primary),560,lookup,3)
    for j,record in enumerate(models,1):
        iw,n,length,mesh,page=struct.unpack_from('>HHIII',record)
        assert iw==primary[j-1] and length+16==len(record)
        struct.pack_into('>HHIII',packed,16*j,iw,n,len(packed),mesh,page)
        packed.extend(record[16:])
        for entry,(base,k) in {iw:(iw,0),**REUSE}.items():
            if base!=iw:continue
            assert 0<entry<560 and k+1<n and not read_alias(packed,lookup+2*entry)[0]
            write_alias(packed,lookup+2*entry,j,k)
    assert sum(bool(read_alias(packed,lookup+2*i)[0]) for i in range(560))==len(primary)+len(REUSE)
    return sm.cartridge_bank(packed)


def cache_record(i,folder,force=False):
    # Rebuilding one reference should not require processing 100 rigs.
    # Invalidate automatically on input, exporter or animation changes.
    from hashlib import sha256
    p=folder/f'{i}.iwm'
    r,scene=sources()[i]
    from keep_variants import WORK
    if sha256((WORK/r['file']).read_bytes()).hexdigest()!=r['sha256']:
        raise ValueError('Changed working copy '+r['file'])
    digest=sha256((r['sha256']+scene+str(i)).encode())
    here=Path(__file__).resolve().parent
    for name in ['variant_models','creatures/variant_source','creatures/variant_pose','creatures/variant_motion','creatures/variant_ctr','creatures/variant_materials',
                 'stadium_models','mega_models','creatures/pbr_reduction','formats/mesh_io']:
        digest.update((here/(name+'.py')).read_bytes())
    if i in (356,401):
        for name in ('creatures/island_finishes','creatures/island_materials'):
            digest.update((here/(name+'.py')).read_bytes())
    if i==391:digest.update((here/'creatures/coin_model.py').read_bytes())
    if i==457:digest.update((here/'creatures/mega_finish.py').read_bytes())
    if i==515:
        for name in ('creatures/kangaskhan_materials','region_models','creatures/stadium_shiny'):
            digest.update((here/(name+'.py')).read_bytes())
    key=digest.digest()
    if not force and p.exists():
        data=p.read_bytes()
        if data[:32]==key and sha256(data[64:]).digest()==data[32:64]:return data[64:]
    record=encode(i)
    tmp=p.with_suffix('.tmp')
    tmp.write_bytes(key+sha256(record).digest()+record)
    tmp.replace(p)
    return record


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--cache',type=Path,default=sm.ROOT/'build/variant-cache')
    ap.add_argument('--force',action='store_true')
    ap.add_argument('--part',type=int,nargs=2,metavar=('INDEX','TOTAL'),
                    help='Build only this zero-based partition of the per-rig cache.')
    ap.add_argument('--output',type=Path,default=sm.ROOT/'filesystem/forms.bin')
    ap.add_argument('--check',action='store_true')
    args=ap.parse_args()
    if missing:=set(PRIMARY)-sources().keys():ap.error(f'Missing references: {sorted(missing)}')
    args.cache.mkdir(parents=True,exist_ok=True)
    if args.part:
        idx,count=args.part
        if not 0<=idx<count:ap.error('Invalid partition')
        import traceback
        failed=[]
        for i in PRIMARY[idx::count]:
            try:cache_record(i,args.cache,args.force)
            except Exception:
                failed.append(i)
                traceback.print_exc()
        if failed:raise SystemExit(f'Failed on {failed}')
        return
    import form_bank
    bank=form_bank.generate(args.cache,args.force)
    if args.check:
        if args.output.read_bytes()!=bank:raise SystemExit('Outdated form bank.')
    else:
        tmp=args.output.with_suffix('.tmp')
        tmp.write_bytes(bank)
        tmp.replace(args.output)
    print(f'{len(form_bank.PRIMARY)} rigs, {len(form_bank.PRIMARY)+len(REUSE)} entries, {len(bank):,} bytes')


if __name__=='__main__':main()
