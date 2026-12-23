"""Validate the packed cartridge assets with the standard library alone."""
from pathlib import Path
from struct import iter_unpack,unpack_from
import sys,re
from rig import BASE,BONES,CLIPS
from mesh_io import mesh_batches
from pack_ground import unpack as unpack_ground
from check_rom import contents,assets

art=BASE/'art'
def mesh(path):
    data=(art/path).read_bytes()
    cast=path.startswith('cast')
    bounds=list(unpack_from('>6I',data)[:5]) if cast else [0]
    bounds.append(len(data))
    counts=[]
    for begin,end in zip(bounds,bounds[1:]):
        stats={}
        parts=mesh_batches(data,begin,stats)
        assert stats['end']==end and stats['vertices']<=4096
        counts.append(sum(map(len,parts.values())))
        if not cast: assert sorted(parts)==[0,2,4,5,6,7,8,9]
        for material,tris in parts.items():
            if cast: assert material in (0,1,2)
            for tri in tris:
                for x,y,z,j,rgb,u,v in tri:
                    assert (j&31)<len(BONES) and ((j>>5)&31)<len(BONES)
                    assert rgb<1<<24
        p=begin
        while p<end-8:
            nv,nt,material,count=unpack_from('>4H',data,p)
            assert 0<nv<=54 and 0<count<=288
            if not cast and material==5:
                joints={unpack_from('>H',data,p+14+16*i)[0] for i in range(nv)}
                assert nv%2==0 and len(joints)==1 and max(joints)<len(BONES), \
                    'Head and ponytail need separate rigid hair batches in '+path
            p=(p+8+16*nv+2*count+7)&~7
        assert p==end-8
    return counts

def animation():
    buf=(art/'motion.bin').read_bytes()
    stride=16*len(BONES)
    off=0
    for clip,(_,steps,loop) in CLIPS.items():
        seq=buf[off:off+stride*(steps+1)]
        assert len(seq)==stride*(steps+1)
        if loop:assert seq[:stride]==seq[-stride:],clip
        prev=[None]*len(BONES)
        for i,record in enumerate(iter_unpack('>8h',seq)):
            q=record[:4]
            j=i%len(BONES)
            assert abs(sum(v*v for v in q)/2**28-1)<.001 and record[-1]==0
            if prev[j]:assert sum(a*b for a,b in zip(prev[j],q))>0,(clip,i)
            prev[j]=q
        off+=len(seq)
    assert off==len(buf)
    # Confirm a blink changes the eyes without shifting the smile.
    faces=(art/'hero.rgba16').read_bytes()
    opened,shut=faces[:4096],faces[4096:8192]
    sleepy=faces[8*4096:]
    assert len({opened,shut,sleepy})==3
    for y in range(32):
        for x in range(64):
            if 7<=y<=20 and 4<=abs(x-31.5)<=21:continue
            pos=2*(64*y+x)
            assert opened[pos:pos+2]==shut[pos:pos+2]==sleepy[pos:pos+2], ('Blink outside eyes',x,y)
    # Standing gestures must still include the original hair fix.
    assert {'Long idle','Hands on hips','Wristband','Spin','Peace sign'}<=CLIPS.keys()
    assert (art/'hero.rgba16').stat().st_size==9*64*32*2
    assert (art/'faces.rgba16').stat().st_size==5*3*64*32*2
    assert (art/"outfit.rgba16").stat().st_size==5*64*32*2
    hero=[mesh(name+'.mesh')[0] for name in ('hero_far','hero','hero_close')]
    assert 0<mesh('hero_wide.mesh')[0]<hero[0]<hero[1]<hero[2] and hero[1]<1000
    close=mesh('cast.mesh')
    far=mesh('cast_far.mesh')
    assert all(0<a<b for a,b in zip(far,close))
    print('Verified',len(BONES),'bones,',len(CLIPS),'motions,',off//stride,
          'poses, hero triangles',hero,'and',len(close),'locals at both levels')

def embedded(path):
    # n64tool compresses the ELF in the cartridge. Verify incbin data
    # just before compression so a stale actor object cannot pass silently.
    linked=Path(path).read_bytes()
    for suffix in ('', '16', '32', '64'):
        name = '__wrap_sys_hw_memset' + suffix
        assert name.encode()+b'\0' in linked, f'Missing display initialization wrapper {name}'
    from title_mark import build as title_mark
    pos=linked.find(title_mark(BASE))
    assert pos>=0 and pos%16==0, 'Relink the title mark'
    from field_atlas import pack_atlas
    atlas=pack_atlas(art)
    pos=linked.find(atlas)
    assert pos>=0 and pos%16==0, 'Relink the lossless field texture atlas'
    for name in ('hero.mesh','hero_far.mesh','hero_close.mesh',
                 'light.rgba16','dialogue.bin','plants.bin','mega.fx'):
        pos=linked.find((art/name).read_bytes())
        assert pos>=0 and pos%16==0, 'Relink the cartridge with art/'+name
    print('Verified the linked player, title, lighting, foliage and field atlas')

def district_assets(files):
    # The Valencia height grid moved to the first streamed district.
    # Validate the actual DFS bytes, including each compressed near page.
    from pack_shores import verify as verify_banks
    for name in ('shores.bin','chart.bin','houses.bin','island.bin'):
        assert files[name]==(BASE/'filesystem'/name).read_bytes(),f'Rebuild the filesystem with {name}'
    verify_banks(bytes(files['shores.bin']))
    chart=files['chart.bin']
    stride=48+160*144//2
    assert len(chart)==6*stride
    for i in range(6):
        magic,d,x,z,scale,w,h=unpack_from('>4s6H',chart,i*stride)
        assert (magic,d,w,h)==(b'IWC1',i,160,144) and scale>0 and x and z
    bank=files['houses.bin']
    magic,length,styles,pages,capacity,_=unpack_from('>4sI4H',bank)
    assert magic==b'IWH1' and length==len(bank) and styles==17 and pages==4
    first=16+styles*16+pages*1056
    for i in range(styles):
        off,size,quads,eave,peak,w,d,entry,runs=unpack_from('>I4H2BbB',bank,16+i*16)
        assert off>=first and off%16==0 and off+size<=length and size>0
        assert 0<quads<=capacity and w and d and runs and eave<=peak
    text=files['island.bin']
    magic,lines,data,length=unpack_from('>4sHHI',text)
    assert magic==b'IWT1' and lines>0 and data>=(16+4*lines) and length==len(text)
    for i in range(lines):
        start,size=unpack_from('>2H',text,16+i*4)
        assert data<=2*start and 2*start+size<=length and size
    print(f'Checked six chart sheets, {styles} streamed buildings and {lines} passages')

def dialogue():
    """Check the exact ink, origins and advance widths used by the HUD."""
    data=(art/'dialogue.bin').read_bytes()
    offset=2*96*8
    widths=[]
    for face,(cap,small) in enumerate(((8,6),(10,7))):
        step={}
        for n in range(96):
            ch=chr(32+n) if n<95 else "\u00e9"
            at,left,top,w,h,dx,pad=unpack_from('>HbbBBBB',data,8*(face*96+n))
            assert at==offset and left==pad==0 and 1<=dx<=20 and 0<=w<=dx
            step[ch]=dx
            if ch==' ':
                assert w==h==0
                continue
            offset+=(w*h+1)//2
            assert h>0 and w>0 and offset<=len(data)
            ink=[(data[at+j//2]>>(4 if j%2==0 else 0))&15 for j in range(w*h)]
            assert max(ink)>0 and any(ink[:w]) and any(ink[-w:]),(ch,face)
            if ch.isalnum():
                # The painted rows set the baseline, including curved letters.
                rise=small if ch in 'acegmnopqrsuvwxyz' else cap-1 if ch=='t' else cap
                assert top==-rise and top+h==(3 if ch in 'gjpqy' else 0),(ch,face,top,h)
        widths.append(step)
    assert offset==len(data)<65536
    src=(BASE/'src/story_font.inc').read_text().splitlines()[1:]
    actual=list(map(int,re.findall(r"\d+",' '.join(src))))
    assert actual==list(widths[1].values()),"Story wrapping does not match cartridge font"
    def width(s,face=1):
        return sum(widths[face][ch] for ch in s)
    world=(BASE/'src/world.c').read_text()
    names=world.split('names[] = {',1)[1].split('};',1)[0]
    destinations=re.findall(r'"([^"]*)"',names)
    assert destinations and all(width(name)<=102 for name in destinations)
    events=world.split('const Spot island_spots[] = {',1)[1].split('};',1)[0]
    coast=(BASE/'src/shore_data.inc').read_text(encoding='utf8')
    events+=''.join(re.findall(r'const Spot coast_spots_\d+\[\]=\{(.*?)\};',coast,re.S))
    labels=re.findall(r'"([^"]*)"',events)
    assert len(labels)==3*events.count('{') and labels
    for title,line1,line2 in zip(*[iter(labels)]*3):
        assert width(title,0)+24<=244 and max(width(line1),width(line2))<=212,title
    print('Verified 192 English masks, shared baselines and widths of',len(labels)//3,
          'messages and',len(destinations),'destinations')

def field(files):
    data=(art/'ground.ci8').read_bytes()
    from ivy import build as lab_pages
    assert (art/'ivy.rgba16').read_bytes()==lab_pages()
    from hangar import build as hangar_pages
    assert (art/'hangar.rgba16').read_bytes()==hangar_pages()
    from border import build as border_pages
    assert (art/'border.rgba16').read_bytes()==border_pages()
    dialogue()
    assert (art/'island.rgba16').stat().st_size==16*64*32*2
    section=(BASE/'filesystem'/'field.bin').read_bytes()
    cols,rows=29,27  # 8x8 sectors in the 228 x 216 field
    ids=unpack_from(f'>{cols*rows}H',data,512)
    count=max(ids)
    assert sorted(i for i in ids if i)==list(range(1,count+1))
    pixels=unpack_ground(section)
    assert len(pixels)==count*16384
    start=(512+len(ids)*2+15)&~15
    end=(start+(4*cols+1)*(4*rows+1)*4+15)&~15
    assert len(data)==end
    distant=(BASE/'filesystem'/'horizon.ci8').read_bytes()
    assert len(distant)==count*1024
    assert distant==files['horizon.ci8'],'Repack distant sector pages'
    assert section==files['field.bin'],'Rebuild the terrain filesystem'
    # The distant images sample the same sectors. Verify their colors all
    # the way through the stream decoder, including the filtering gutters.
    colors=unpack_from('>256H',data)
    xs=[round(i*123/31) for i in range(32)]
    ys=[round(i*121/31) for i in range(32)]
    indices=[]
    for y in ys:
        sy=min(3,y//30)
        for x in xs:
            sx=min(1,x//60)
            indices.append((sy*2+sx)*2048+(y-sy*30)*64+x-60*sx)
    for j in range(count):
        assert all(colors[pixels[16384*j+v]]==colors[distant[1024*j+k]]
                   for k,v in enumerate(indices)),('near/far color mismatch',j)
    print('Verified',count,'LZ4 sectors and matching distant textures')

def score(files):
    fs=BASE/'filesystem'
    assert not list(fs.glob('*.pcm')), 'The cartridge should only contain sequences and a bank'
    total=0
    from score_names import TRACKS,ONE_SHOTS
    for name in [*(cue+'.mid' for cue in TRACKS),'IslandWalker64.sf64']:
        data=(fs/name).read_bytes()
        assert data==files[name], 'Cartridge music out of date: '+name
        if name.endswith('.mid'):
            assert data[:12]==b'MThd\0\0\0\6\0\0\0\1' and data[14:18]==b'MTrk'
            if name[:-4] in ONE_SHOTS:
                assert b'loopStart' not in data and b'loopEnd' not in data
            else:
                assert data.index(b'loopStart')<data.index(b'loopEnd')
            assert data.endswith(b'\xff\x2f\0') and len(data)==22+unpack_from('>I',data,18)[0]
        else:
            magic,version,_,patches,zones,samples=unpack_from('>4sBBHHH',data)
            assert magic==b'SF64' and version==4 and patches==23 and zones>=patches
            assert samples==data.count(b'WV64') and 8<=samples<=zones
        total+=len(data)
    print('Verified',len(TRACKS),'Standard MIDI scores and one shared SF64 bank,',total,'bytes')

if __name__=='__main__':
    image=Path(sys.argv[1]).read_bytes()
    files=assets(image,contents(image)[0]['field.dfs'])
    animation()
    if len(sys.argv)>2:embedded(sys.argv[2])
    field(files)
    district_assets(files)
    score(files)
    sound_ids=set()
    for name in ('motion.bin','people.bin','coaches.bin','monsters.bin','pbr.bin','pbrfx.bin','mega.bin','forms.bin','monster.icons','party.ci4','moves.bin','actions.bin','move.sfx','versus.bin','bag.notes','info.bin','bag.icons','cries.bin','effects.bin','indoors.ci4'):
        blob=(BASE/'filesystem'/name).read_bytes()
        if name in ('motion.bin','indoors.ci4'):assert blob==(art/name).read_bytes()
        if name=='indoors.ci4':assert len(blob)==2*13*(32+1024)
        expected={'monsters.bin':252,'pbr.bin':121,'mega.bin':29,'forms.bin':142}
        if name in expected:
            from rig_batches import check_prefix
            largest_prefix=0
            magic,count,limit,lookup,version=unpack_from('>4sHHII',blob)
            assert magic==b'IWM1' and version==5 and count==expected[name]
            assert lookup==16*(count+1) and limit in (560,576)
            end=lookup+2*limit
            modes=[]
            for index in range(count):
                species,colors,start,geo,tex=unpack_from('>HHIII',blob,16+16*index)
                assert end<=start<len(blob) and not start%16
                end=start+16
                assert 0<species<limit and 0<colors<=16
                modes.append(colors)
                frames,vertices,bones=unpack_from('>HHB',blob,start)
                assert geo+tex<=37152,(species,"exceeds terrain loan")
                assert 0<vertices<=2044 and frames and 0<bones<=90,(species,"invalid pose")
                largest_prefix=max(largest_prefix,check_prefix(blob,start,geo))
            print(name,"largest resident joint prefix",largest_prefix,"bytes")
            for i in range(limit):
                slot,palette=unpack_from('>BB',blob,lookup+2*i)
                if slot:assert slot<=count and palette<modes[slot-1],(name,i,slot,palette)
        if name=='versus.bin':assert len(blob)==1600 and any(blob[16:400]) and any(blob[800:])
        if name=='bag.notes':
            assert len(blob)==633*112 and all(blob[i]==0 for i in range(111,len(blob),112))
        if name=='party.ci4':
            from icon_verify import verify as check_stamps
            ids,drawings,peak=check_stamps(blob)
            print('Checked',ids,'party slots,',drawings,'unique images, largest stamp',peak,'bytes')
        if name=='monster.icons':
            from sprite_bank import verify as verify_sprites
            pairs,raw=verify_sprites(blob,BASE/'filesystem')
            assert pairs==raw==0 and len(blob)==160*553
            print('Verified 552 party icons and complete 3D battle coverage')
        if name=='bag.icons':assert len(blob)==633*304
        if name=='pbrfx.bin':
            from pbr_effects_verify import verify
            assert verify(blob)['variant']=='merged'
        if name=='info.bin':
            assert unpack_from('>4sHHHHI',blob)==(b'IWI1',569,209,552,334,len(blob))
        if name=='moves.bin':
            from move_fx import compact
            assert blob==compact((art/name).read_bytes()),'Rebuild the move timelines'
        headers={'coaches.bin':(b'IWTC',116,105),'moves.bin':(b'IWM3',569,8),'actions.bin':(b'IWAC',251,251),
                 'cries.bin':(b'IWC3',418,22050)}
        if name in ('effects.bin','move.sfx'):
            import sound_blocks
            from effects import SOUNDS
            field_cue=name=='effects.bin'
            sounds=sound_blocks.decoded(blob, sound_blocks.FIELD if field_cue else sound_blocks.MOVES)
            assert not sound_ids.intersection(sounds)
            sound_ids.update(sounds)
            if field_cue:
                assert {k:v[0] for k,v in sounds.items()}=={k:g for _,k,g in SOUNDS}
            else:
                assert len(sounds)==106
            print(name, len(sounds), 'sounds,',sum(len(v) for g,v in sounds.values()),'PCM samples')
        if name in headers:
            assert unpack_from('>4sHHI',blob)==(*headers[name],len(blob)),name
        if name=='cries.bin':
            from cry_bank import validate
            print(name, validate(blob), 'base species cries')
        assert blob and blob==files[name], 'Rebuild the cartridge with '+name
    from people_check import check_people
    check_people(BASE)
    print('Checked streamed motion keys, monster models and item icons')
