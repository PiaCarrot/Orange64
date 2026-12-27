"""Build the streamed trainer costumes from the supplied IslandWalker cast.

All stunt and standby poses use Orange's 22-bone skeleton. Keep the face
and expressions from the supplied models. One tiny wraparound shirt texture
and a rigid/weighted mesh suffice for each outfit in coach_wardrobe.py.
"""
import argparse
from math import sin
import re
from struct import pack, pack_into

from characters.cast import Model, light, channels
from characters.coach_wardrobe import KITS, FIELD, STORY_TRAINERS, LOCAL_KITS, FEATURED
from characters.coach_body import SKIN, BONE, body as clothes
from characters.coach_parts import DATA, PEOPLE
from characters.coach_heads import head
from characters.coach_distance import sideline_mesh, wardrobe_mesh
from formats.mesh_io import mesh_batches
from rig import BASE
from formats.monster_compact import _lz4 as lz4
from pack_ground import expand_lz4
from formats.coach_stream import filter_mesh, expand_coach

# Nonempty kits with face zero use the independent portrait directory.
UNIQUE={
    **FEATURED,
    'RED':('Red',102),'BLUE':('Blue',105),
    **{key:(name,scale) for key,name,scale in STORY_TRAINERS.values()},
    **{'LORELEI'+str(i):STORY_TRAINERS[9][1:] for i in (2,3)},
    'JESSIE':('Jessie',110),'JAMES':('James',111),'JESSIEJAMES':('Jessie',110),
}


def fabric(k):
    # UV wraps at the spine. The front is the middle half of 64x32.
    # The piping, lapels, fasteners and badge are texture details.
    out = bytearray()
    skin = SKIN[k.skin]
    d = k.details
    for y in range(32):
        for x in range(64):
            u = abs(x - 31.5)
            tone = k.cloth
            if k.coat == 'bare':
                tone = skin
            elif k.coat in ('coat', 'tux', 'vest', 'jacket'):
                w = (6.5 if k.coat in ('coat', 'vest') else 2.5 if k.coat == 'tux' else 1.2)
                w += max(0, (9-y)*.38)
                if 'red' in d:
                    w = 4 + .08*y
                center = (skin if 'kukui' in d else 0x27283d if 'red' in d or 'geeta' in d
                          else BONE if k.coat in ('coat', 'tux') else k.trim)
                if u <= w:
                    tone = skin if y < 5 and u < 4-y*.78 else center
                elif u <= w+1:
                    tone = light(k.cloth, .53)
                elif u < w+3.5 and y < 13:
                    tone = k.trim if k.coat == 'jacket' else light(k.cloth, 1.17)
                elif 19 <= y <= 20 and 6 <= u <= 11:
                    tone = light(k.cloth, .68)
                if 'geeta' in d and (u <= 4.5 and y < 13 or 7 <= u <= 8 and y >= 10):
                    tone = k.trim
                if 'tie' in d and y < 18 and u < (2 if y < 9 else 1.3):
                    tone = k.trim
            elif k.coat == 'rocket':
                r = (0x7c, 0x7e, 0x66, 0x66, 0x7e, 0x7c, 0x6c, 0x66, 0x63)
                if 6 <= y < 24 and 28 <= x <= 35 and r[(y-6)//2] & (128 >> (x-28)):
                    tone = k.trim
            elif k.coat == 'tank' and u > 8 and y < 12:
                tone = skin
            if k.coat != 'bare':
                if 'straps' in d and 7.5 <= u <= 9.5:
                    tone = k.trim
                if 'bag' in d and 10 <= u < 13:
                    tone = 0x312734
                if y == 29 or y == 30:
                    tone = light(k.cloth, .77)
                if y < 4 and u < 5-y:
                    tone = skin
                if 'pendant' in d:
                    if y <= 10 and abs(u-(10-y)*.65) < .8:
                        tone = 0x10101d
                    if abs(y-11)+u*1.6 < 3:
                        tone = 0xffda75
                if 'bow' in d and y < 9 and abs(y-5) < u*.59 and u < 6:
                    tone = 0xcd2747
            if 'apron' in d:
                if y>=7 and u<min(10,7+(y-7)*.3) or 6<=u<9 and y<12 or y>26:
                    tone=BONE if u<6 or y<14 else 0xf3ddda
                if 12<=y<=17 and abs(x-31.5)+abs(y-14.5)<3:
                    tone=0xe46378
            if 'badge' in d or 'constable' in d:
                if y<7 and u<6-.82*y:
                    tone=BONE
                if 'constable' in d:
                    if y<19 and u<=1+y//12:tone=0x283751
                    if 9<=y<=10 and u>=5 and u<10:tone=k.trim
                if 10<=y<=14 and 37<=x<=41:
                    tone=0xf6ca43 if y in (10,11,14) or x in (37,41) else 0xfff5cf
            if 'wavefront' in d:
                if y>21+int(2*sin(x*.34)):
                    tone=k.trim if y>23+int(2*sin(x*.34)) else BONE
            if y in (26, 27) and 4 < u < 12:
                tone = light(tone, .93)
            r,g,b = channels(tone)
            out += pack('>H', ((r>>3)<<11) | ((g>>3)<<6) | ((b>>3)<<1) | 1)
    return out


def check_mesh(blob):
    stats={}
    groups=mesh_batches(blob,stats=stats)
    assert stats['end']==len(blob) and len(blob)<=32560 and set(groups)=={0,1,2}
    for part in groups.values():
        for tri in part:
            for x,y,z,b,c,u,v in tri:
                assert b&31<22 and b>>5&31<22 and c<1<<24
    return sum(map(len,groups.values()))


def pack_coach(raw, fabric=0):
    mesh = len(raw)-fabric
    packet = lz4(filter_mesh(raw, mesh))
    if expand_coach(packet, mesh, fabric) != raw:
        raise ValueError("trainer packet did not round-trip")
    return packet


def build():
    order=re.findall(r', // (\w+)', (BASE/'src/trainer_themes.inc').read_text())
    base=len(order)-1
    assert base==106 and len(LOCAL_KITS)+base<128 and len(LOCAL_KITS)+base+len(DATA)<=255
    order+=['LOCAL_'+key for key in LOCAL_KITS]
    bank=bytearray(16)
    classes={}
    assets={}
    heights=[]
    portraits={}
    surfaces={}
    rows=['// Generated from the IslandWalker trainer class order by tools/coaches.py.',
          'typedef struct {uint32_t at;uint16_t bytes,packed;uint8_t face,scale;} CoachAsset;',
          'static const CoachAsset coach_asset[]={ {0},']
    for i,name in enumerate(order[1:],1):
        if name in UNIQUE:
            key,scale=UNIQUE[name]
            if key not in assets:
                data=(BASE/'art'/'trainers'/(key+'.model')).read_bytes()
                mesh,pages=data[:-16384],data[-16384:]
                stats={}
                mesh_batches(mesh,stats=stats)
                assert len(mesh)%16==0 and not any(mesh[stats['end']:])
                heights.append((check_mesh(mesh[:stats['end']]),name))
                packed=pack_coach(mesh)
                assert len(mesh)+len(packed)+32<=32560
                assets[key]=(len(bank),len(mesh),len(packed),0,scale)
                bank.extend(packed)
                bank.extend(bytes(-len(bank)%16))
                # Identical 64x32 surfaces can be shared across costumes.
                # Store the absolute 16-byte line and byte count minus one
                # so fetching a blink or garment still needs a single DMA.
                descriptors=[]
                for page in range(4):
                    raw=pages[4096*page:4096*(page+1)]
                    if raw in surfaces:
                        descriptors.append(surfaces[raw])
                        continue
                    block=lz4(raw)
                    if len(block)>=len(raw):block=raw
                    else:assert expand_lz4(block,len(raw))==raw
                    assert len(bank)<1<<24 and len(bank)%16==0
                    desc=(len(bank)//16<<12)|(len(block)-1)
                    descriptors.append(desc)
                    surfaces[raw]=desc
                    bank.extend(block)
                    bank.extend(bytes(-len(block)%16))
                portraits[assets[key][0]]=tuple(descriptors)
            row=assets[key]
        elif i in FIELD:
            row=(0,0,0,FIELD[i],0)
        else:
            k=KITS[i] if i<=base else LOCAL_KITS[re.sub(r'^LOCAL_','',name)]
            if k not in assets:
                m=Model()
                face=head(m,k)
                clothes(m,k)
                # The first material is vertex shaded. Keep rigid groups
                # consecutive so the RSP can reuse their matrices.
                m.faces[0].sort(key=lambda tri: tri[0][3] if tri[0][3]<32 and
                                     len({v[3] for v in tri})==1 else 64)
                buf=m.compile()
                faces=check_mesh(buf)
                heights.append((faces,name))
                start=len(bank)
                tex=fabric(k)
                assert len(tex)==4096
                mesh=bytes(buf)+bytes(-len(buf)%16)
                raw=mesh+bytes(tex)
                packed=pack_coach(raw,4096)
                assert len(packed)+len(raw)+32<=32560
                assets[k]=(start,len(mesh),len(packed),face,k.scale)
                bank.extend(packed)
                bank.extend(bytes(-len(bank)%16))
            row=assets[k]
        classes[i]=row
        rows.append('    {%d,%d,%d,%d,%d}, // %s'%(*row,name))
    # Preserve the original offsets for close models and portrait pages.
    # A trainer's wide mesh occupies the spare end of that same RAM slot.
    rows.extend(['};', 'typedef struct {uint32_t full,at;uint16_t bytes,packed;} WideCoach;',
                 'static const WideCoach wide_coaches[]={'])
    for key in sorted({name for name,_ in UNIQUE.values()}):
        start,near,_,face,_=assets[key]
        full=(BASE/'art'/'trainers'/(key+'.model')).read_bytes()
        original=mesh_batches(full)
        mesh=wardrobe_mesh(original,key)
        assert not face and 0<check_mesh(mesh)<=320<sum(map(len,original.values())),key
        raw=mesh+bytes(-len(mesh)%16)
        packed=pack_coach(raw)
        assert near+len(raw)+len(packed)+32<=32560
        rows.append('    {%d,%d,%d,%d}, // %s'%(start,len(bank),len(raw),len(packed),key))
        bank.extend(packed)
        bank.extend(bytes(-len(bank)%16))
    # Only make distant copies of outfits used outdoors. The original
    # UVs still address the same portrait, blink and costume textures.
    source=(BASE/'src/resident_outfits.inc').read_text().split('shore_outfits')[1]
    outdoors=sorted({int(n) for n in re.findall(r'\]=(\d+),',source)})
    distant=set()
    for i in outdoors:
        start,near,used,face,_=classes[i]
        if not near or not face or start in distant:continue
        distant.add(start)
        full=expand_coach(bank[start:start+used],near,4096)
        mesh=sideline_mesh(mesh_batches(full),goal=240)
        assert 0<check_mesh(mesh)<sum(map(len,mesh_batches(full).values()))
        raw=mesh+bytes(-len(mesh)%16)+full[near:]
        packed=pack_coach(raw,4096)
        assert len(raw)+len(packed)+32<=32560
        rows.append('    {%d,%d,%d,%d}, // %s'%(start,len(bank),len(raw)-4096,len(packed),order[i]))
        bank.extend(packed)
        bank.extend(bytes(-len(bank)%16))
    pack_into('>4sHHII',bank,0,b'IWTC',len(order)-1,len(assets),len(bank),5)
    rows.extend(['};','enum { COACH_BANK_BYTES=%d, COACH_COUNT=%d, TRAINER_CLASS_COUNT=%d };'%
                 (len(bank),len(order)-1,base)])
    rows.append('static const uint32_t coach_pages[COACH_COUNT+1][4]={')
    for index,(start,*_) in classes.items():
        if start in portraits:
            rows.append('    [%d]={%d,%d,%d,%d},'%(index,*portraits[start]))
    rows.append('};')
    for name in ('CISSY','DANNY','LOOKER','BUTCH','CASSIDY','BUTCHCASSIDY','SCIENTIST',
                 'LOCAL_NAMBA','LOCAL_QUACKENPOKER'):
        rows.append('enum { COACH_%s=%d };'%(name,order.index(name)))
    for role,(key,name,scale) in STORY_TRAINERS.items():
        assert FIELD[order.index(key)]==role
        rows.append('enum { COACH_%s=%d };'%(name.upper(),order.index(key)))
    print(base,'trainer classes,',len(LOCAL_KITS),'resident roles,',len(assets),'kits,',sum(1 for i in FIELD if order[i] not in UNIQUE),'field roles,',
          len(bank),'bytes, triangles',min(heights),max(heights))
    heroine=mesh_batches((BASE/'art/hero_far.mesh').read_bytes())
    return bank, ('\n'.join(rows)+'\n').encode('utf-8'), sideline_mesh(heroine)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args=parser.parse_args()
    for file,content in zip(('filesystem/coaches.bin','src/coaches.inc','art/hero_wide.mesh'),build()):
        if args.check:
            assert (BASE/file).read_bytes()==content, file
        else:
            (BASE/file).write_bytes(content)
