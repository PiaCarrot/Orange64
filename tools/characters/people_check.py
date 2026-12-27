"""Check the resident-size limit and packed directory without artist dependencies."""
import re
from struct import unpack_from
from formats.mesh_io import mesh_batches

def check_coaches(base,peak):
    from pack_ground import expand_lz4
    from formats.coach_stream import expand_coach
    data=(base/'filesystem/coaches.bin').read_bytes()
    listing=(base/'src/coaches.inc').read_text()
    rows=re.findall(r'    \{(\d+),(\d+),(\d+),(\d+),(\d+)\}, // (\w+)',listing)
    magic,roles,kits,size,version=unpack_from('>4sHHII',data)
    assert magic==b'IWTC' and roles==121 and len(rows)==roles and len(data)==size and version==5
    assert [row[-1] for row in rows[118:]]==['LOCAL_RALPH','LOCAL_EMILY','LOCAL_QUACKENPOKER']
    assert 'COACH_BANK_BYTES=%d, COACH_COUNT=%d'%(size,roles) in listing
    assert 'TRAINER_CLASS_COUNT=106' in listing
    assert all(r[-1].startswith('LOCAL_')==(i>=106) for i,r in enumerate(rows))
    assert len({r[0] for r in rows[106:]})==roles-106
    linked={}
    for label,trainer in [('LORELEI1','Lorelei'),('CROSS1','Cross')]:
        i=int(re.search(r'COACH_'+trainer.upper()+r'=(\d+)',listing).group(1))
        assert rows[i-1][-1]==label and rows[i-1][3]=='0'
        start=int(rows[i-1][0])
        assert start and start not in linked
        linked[start]=trainer
    assert all(row[:5]==rows[next(i for i,r in enumerate(rows) if r[-1]=='LORELEI1')][:5]
               for row in rows if row[-1] in ('LORELEI2','LORELEI3'))
    pages={int(i):tuple(map(int,p)) for i,*p in re.findall(
        r'    \[(\d+)\]=\{(\d+),(\d+),(\d+),(\d+)\},',listing)}
    assert set(pages)=={i for i,row in enumerate(rows,1) if int(row[0]) and row[3]=='0'}
    owners={start:name for start,name in re.findall(r'    \{(\d+),\d+,\d+,\d+\}, // (\w+)',listing)}
    seen={}
    pages_at={}
    physical={}
    end=16
    for index,(start,mesh,packed,face,scale,label) in enumerate(rows,1):
        start,mesh,packed,face,scale=map(int,(start,mesh,packed,face,scale))
        if not mesh:
            assert not (start or packed or scale) and 1<=face<=10
            continue
        if start in seen:
            assert seen[start]==(mesh,packed,face,scale) and pages_at[start]==pages.get(index)
            continue
        assert start==end and mesh%16==0 and 0<=face<=10 and 80<=scale<=140,label
        seen[start]=(mesh,packed,face,scale)
        pages_at[start]=pages.get(index)
        raw=mesh+(4096 if face else 0)
        dma=(packed+15)&~15
        assert raw+dma+16<=peak and (start&15)==0
        body=expand_coach(data[start:start+packed],mesh,raw-mesh)
        stats={}
        groups=mesh_batches(body,stats=stats)
        assert set(groups)=={0,1,2} and mesh-15<=stats['end']<=mesh and not any(body[stats['end']:mesh])
        for tris in groups.values():
            for tri in tris:
                for *_,v,rgb,s,t in tri:
                    assert (v&31)<22 and (v>>5&31)<22 and rgb<=0xffffff
        end=start+dma
        assert end<=size
        if not face:
            source=(base/'art'/'trainers'/(owners[str(start)]+'.model')).read_bytes()
            surfaces=[]
            for desc in pages[index]:
                addr,length=(desc>>12)*16,(desc&4095)+1
                span=(length+15)&~15
                assert 0<length<=4096 and addr+span<=size
                assert 64+length-span >= (length>>8)+32
                if addr not in physical:
                    assert addr==end
                    physical[addr]=length
                    end+=span
                assert physical[addr]==length
                block=data[addr:addr+length]
                surfaces.append(block if length==4096 else expand_lz4(block,4096))
                assert not any(data[addr+length:addr+span])
            assert body+b''.join(surfaces)==source,label
            # The Hiker smiles with closed eyes and the Burglar wears dark glasses.
            assert surfaces[0]!=surfaces[1] or label in ('HIKER','BURGLAR'),label
            assert surfaces[0]!=surfaces[2],label
    # Wide doubles views must coexist with both full meshes in the two
    # fixed trainer slots. Validate the compressed DMA workspace as well.
    entries=re.findall(r'    \{(\d+),(\d+),(\d+),(\d+)\}, // (\w+)',listing)
    pending={start for start,(_,_,face,_) in seen.items() if not face}
    resident=(base/'src/resident_outfits.inc').read_text().split('shore_outfits')[1]
    for id in set(map(int,re.findall(r'\]=(\d+),',resident))):
        row=rows[id-1]
        if int(row[1]) and int(row[3]):pending.add(int(row[0]))
    for full,start,mesh,packed,label in entries:
        full,start,mesh,packed=map(int,(full,start,mesh,packed))
        assert full in pending and start==end and not (mesh|start)&15,label
        pending.remove(full)
        if full in linked:assert linked[full]==label
        end=start+((packed+15)&~15)
        near,npacked,portrait,_=seen[full]
        fabric=4096 if portrait else 0
        # An islander's distant mesh carries the same cloth texture.
        # Battle trainers retain the close-up mesh in the slot as well.
        extra=fabric if portrait else near
        assert end<=size and extra+mesh+end-start+16<=peak,label
        body=expand_coach(data[start:start+packed],mesh,fabric)
        if portrait:
            master=expand_coach(data[full:full+npacked],near,fabric)
            assert body[mesh:]==master[near:]
            body=body[:mesh]
        else:
            master=(base/'art'/'trainers'/(label+'.model')).read_bytes()
        stats={}
        groups=mesh_batches(body,stats=stats)
        assert set(groups)=={0,1,2} and mesh-15<=stats['end']<=mesh and not any(body[stats['end']:])
        source=mesh_batches(master)
        # Hand-authored shore rings can use new UV corners. Check their
        # reduced endpoints against that source, including the face chart.
        from .coach_distance import swimmer_proxy
        proxy=swimmer_proxy(source,label)
        if proxy is not None:
            assert 320<sum(map(len,proxy.values()))<sum(map(len,source.values())),label
            assert set(proxy)==set(source)
            assert all((p[3]&31)<22 and ((p[3]>>5)&31)<22
                       for tris in proxy.values() for tri in tris for p in tri),label
            source=proxy
        assert 0<sum(map(len,groups.values()))<=320<sum(map(len,source.values())),label
        joints={p[:4] for tris in source.values() for tri in tris for p in tri}
        for material,tris in groups.items():
            original={p for tri in source[material] for p in tri}
            for tri in tris:
                assert all(p[:4] in joints for p in tri),label
                if material:
                    assert all(p in original for p in tri),label
    assert not pending and end==size and len(seen)==kits
    print('Verified',roles,'battle trainer mappings and',kits,'compressed outfits in',size,'bytes')


def check_people(base):
    folder=base/'art'
    header=(base/'src'/'people_data.h').read_text()
    rows=re.findall(r'    {(\d+),(\d+),(\d+),(\d+),(\d+)}, // (.+)',header)
    assert len(rows)==10
    from people_codec import verify
    bank=verify((base/'filesystem'/'people.bin').read_bytes(),header)
    peak,total=map(int,re.search(r'ACTOR_BYTES=(\d+), PEOPLE_LENGTH=(\d+)',header).groups())
    assert total==len(bank) and peak<=32768
    check_coaches(base,peak)
    at=0
    for i,(near,far,tex,n,f,name) in enumerate(rows):
        near,far,tex,n,f=map(int,(near,far,tex,n,f))
        assert at==near and near+n==far and far+f==tex and max(n,f)<=peak
        counts=[]
        for start,size,suffix in ((near,n,''),(far,f,'_far')):
            assert start%16==size%16==0
            if name in ('Cross','Prima'):
                assert not size
                continue
            if name=='Fisher':
                from .coach_distance import sideline_mesh
                source=(folder/'trainers'/'Fisherman.model').read_bytes()
                stats={}
                groups=mesh_batches(source,stats=stats)
                mesh=sideline_mesh(groups) if suffix else source[:stats['end']]
            elif i<5:
                data=(folder/('cast'+suffix+'.mesh')).read_bytes()
                a,b=unpack_from('>II',data,i*4)
                mesh=data[a:b or len(data)]
            else:
                mesh=(folder/'people'/(name+suffix+'.mesh')).read_bytes()
            assert bank[start:start+size]==mesh+bytes(-len(mesh)%16)
            stats={}
            parts=mesh_batches(mesh,stats=stats)
            assert 1 in parts and all(0<=k<=2 for k in parts) and stats['end']==len(mesh)
            for tris in parts.values():
                for tri in tris:
                    for x,y,z,j,rgb,u,v in tri:
                        assert (j&31)<22 and (j>>5&31)<22 and not rgb>>24
            counts.append(sum(map(len,parts.values())))
        if name not in ('Cross','Prima'):assert counts[1]<counts[0]<=2048
        if name=='Fisher':
            pages=(folder/'trainers'/'Fisherman.model').read_bytes()[-16384:]
        elif i<5:
            pages=(folder/'faces.rgba16').read_bytes()[12288*i:12288*(i+1)]
            pages+=(folder/'outfit.rgba16').read_bytes()[4096*i:4096*(i+1)]
        else:pages=(folder/'people'/(name+'.rgba16')).read_bytes()
        assert len(pages)==(20480 if name=='Mom' else 16384)
        assert pages[:4096]!=pages[4096:8192] and pages[:4096]!=pages[8192:12288]
        if name=='Mom':assert pages[-4096:]!=pages[-8192:-4096]
        if name in ('Cross','Prima'):pages=pages[:12288]
        at=tex+len(pages)
        assert bank[tex:at]==pages
    assert at==total
    print('Verified',len(rows),'NPCs, two LODs, three expressions and both Mom palettes,',peak,'bytes per mesh slot')
