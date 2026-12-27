"""Verify the N64 cartridge envelope and account for its intentional pad."""
import argparse
from pathlib import Path
from struct import unpack_from

MIB=1<<20

def contents(rom):
    # n64tool emits an aligned TOC immediately after the boot code. Use the
    # file sizes, including zeros inside assets, rather than trimming by value.
    toc=rom.index(b'TOC0',4096,16384)
    size,stride,count=unpack_from('>IHH',rom,toc+8)
    assert toc%16==0 and stride==64 and 16+stride*count<=size
    end=toc+size
    files={}
    for j in range(count):
        at,length,name=unpack_from('>II56s',rom,toc+16+j*stride)
        label=name.rstrip(b'\0').decode('ascii')
        assert label not in files and length>0 and end<=at and at+length<=len(rom)
        files[label]=(at,length)
        end=at+length
    assert 'field.dfs' in files and any(n.endswith('.elf.stripped') for n in files)
    assert rom.count(b'\0',end)==len(rom)-end, 'Unaccounted data after TOC assets'
    return files,end

def assets(rom,span):
    """Read the DragonFS 2.1 lookup in the actual ROM, including nested paths.

    See .sdk/rdk/src/dfs_internal.h and create_dfs_lookup in mkdfs.c.
    Return views so checking a large bank doesn't copy it.
    """
    base,size=span
    fs=memoryview(rom)[base:base+size]
    assert len(fs)==size and bytes(fs[12:25])==b'DragonFS 2.1\0','Expected DragonFS 2.1'
    table_size,flags,table=unpack_from('>III',fs)
    assert flags==0xffffffff and 26<=table<=size-8 and table%2==0
    count,paths=unpack_from('>II',fs,table)
    assert 8+count*16==table_size and table+table_size<=paths<size
    found={}
    spans=[]
    prev=0
    for i in range(count):
        key,text,at,n=unpack_from('>IIII',fs,table+8+16*i)
        p,length=paths+(text&0xfffff),text>>20
        assert p%2==0 and length>=2 and p+length<=size and fs[p+length-1]==0
        name=bytes(fs[p:p+length-1])
        h=0
        for c in name:
            h=(h*31+c)&0xffffffff
        assert b'\0' not in name and h==key and key>=prev,'Invalid DFS lookup'
        prev=key
        label=name.decode('ascii')
        assert label not in found and at%2==0 and 26<=at<=table-n,label
        spans.append((at,at+n))
        found[label]=fs[at:at+n]
    end=0
    for start,stop in sorted(spans):
        assert end<=start,'Overlapping DragonFS data'
        end=stop
    return found


GROUPS={
    'Stadium models and motion': ('monsters.bin',),
    'PBR models and motion': ('pbr.bin',),
    'Mega models and motion': ('mega.bin',),
    'Regional and later rigs': ('forms.bin',),
    'Party icons and reference art': ('monster.icons','party.ci4'),
    'Character models and poses': ('coaches.bin','versus.bin','people.bin','motion.bin','outfits.bin'),
    'Map pages': ('field.bin','collision.bin','horizon.ci8','indoors.ci4','floors.ci4','shores.bin','houses.bin','chart.bin','scenery.bin','sight.bin','routes.bin','yambera.bin','indoors.atl','yambera.atl'),
    'Move graphics and actions': ('moves.bin','actions.bin','pbrfx.bin'),
    'Teams, items and text': ('bag.notes','bag.icons','info.bin','island.bin','words.bin'),
    'Cries': ('cries.iwc',),
    'Move and field sounds': ('move.sfx','effects.bin','current.pcm','current.dpc'),
    'Title artwork': ('title.lz4',),
    'MIDI and instruments': ('IslandWalker64.sf64','scores.bin'),
}


def budget(rom,files,end):
    size=files['field.dfs'][1]
    pages=assets(rom,files['field.dfs'])
    groups={k:sum(len(pages.pop(name,b'')) for name in names) for k,names in GROUPS.items()}
    for name,data in pages.items():
        if name.endswith('.mid'):
            groups['MIDI and instruments']+=len(data)
        else:
            groups['Other / '+name]=len(data)
    groups['DragonFS index and alignment']=size-sum(groups.values())
    groups['Boot, program, tables and symbols']=end-size
    assert all(n>=0 for n in groups.values()) and sum(groups.values())==end
    groups['Used']=end
    groups['Available']=len(rom)-end
    return groups


def report(groups,previous=None):
    print(f'{"ROM content":35} {"Bytes":>12} {"MiB":>8}'+('   Change (B)' if previous else ''))
    # A file with no assigned category may exist in only one of the builds.
    extras=sorted(k for k in groups.keys() | (previous or {}).keys() if k.startswith('Other / '))
    names=list(GROUPS)+extras+[k for k in groups if k not in GROUPS and k not in extras]
    for label in names:
        n=groups.get(label,0)
        delta=f'{n-previous.get(label,0):+13,}' if previous else ''
        print(f'{label:35} {n:12,} {n/MIB:8.3f}{delta}')


def terrain_budget(pages):
    """Attribute aligned DMA spans to whole districts, including Valencia."""
    shore=pages["shores.bin"]
    if __package__:
        from .terrain_pages import COLS, ROWS
        from .map_editor.shore_archive import directory
    else:
        from terrain_pages import COLS, ROWS
        from map_editor.shore_archive import directory
    offsets,_=directory(shore)
    n=len(offsets)
    assert offsets[0][0]==16*(1+n)
    result=[]
    for i,(meta,length,near,far) in enumerate(offsets):
        stop=offsets[i+1][0] if i+1<n else len(shore)
        assert length>=512+2*COLS*ROWS and meta+length<=stop<=len(shore)
        ids=unpack_from(f">{COLS*ROWS}H",shore,meta+512)
        sectors=max(ids)
        assert sectors and sorted(x for x in ids if x)==list(range(1,sectors+1))
        if i:
            assert meta+length==near and near<far<stop
            close,distant=far-near,stop-far
        else:
            assert not near and not far and meta+length==stop
            close,distant=len(pages["field.bin"]),len(pages["horizon.ci8"])
        result.append((sectors,length+16,close,distant))
    total=16+sum(sum(row[1:]) for row in result)
    assert total==sum(len(pages[k]) for k in ("field.bin","shores.bin","horizon.ci8"))
    return result


def district_names():
    import re

    # District IDs are append-only save data. Older checkouts can still
    # inspect newer terrain by number even if a label is not known yet.
    world=Path(__file__).resolve().parents[1]/"src/world.h"
    names=[]
    if world.exists():
        enum=re.search(r"enum\s*\{([^{}]*\bDIST_VALENCIA\b[^{}]*\bDISTRICTS\b[^{}]*)\}",world.read_text(encoding="utf8"))
        if enum:
            names=re.findall(r"\bDIST_([A-Z0-9_]+)\b",enum[1])
    return [name.replace("_"," ").title() for name in names]


def terrain_report(rows,previous=None):
    """Only count terrain. Several routes can share one district."""
    from statistics import median
    names=district_names()
    print("\nTerrain in bytes by district (several maps may share a district)")
    print(f"{'ID  District':21} {'Sectors':>7} {'Index/land':>11} {'Near':>10} {'Far':>9} {'Total':>11}"+
          ("    Change (B)" if previous else ""))
    totals=[]
    for i,(sectors,index,near,far) in enumerate(rows):
        name=names[i] if i<len(names) else f"District {i}"
        total=index+near+far
        totals.append(total)
        old=sum(previous[i][1:]) if previous and i<len(previous) else 0
        delta=f"{total-old:+14,}" if previous else ""
        print(f"{i:02}  {name:17} {sectors:7} {index:11,} {near:10,} {far:9,} {total:11,}{delta}")
    count=sum(row[0] for row in rows)
    print(f"{count:,} sectors in {len(rows)} districts, {sum(totals)+16:,} bytes including the 16-byte archive header.")
    print(f"Median district {median(totals)/1024:.1f} KiB. Excludes scenery, buildings, the Fly map, scripts and actors.")



def rig_slots(bank):
    """Return format capacity and capacity with today's alias assignments."""
    if __package__:
        from .formats.monster_compact import _Directory, MAX_RIGS
    else:
        from formats.monster_compact import _Directory, MAX_RIGS
    version=unpack_from('>I',bank,12)[0]
    if version not in range(4,9):
        raise ValueError('Unknown rig format')
    directory=_Directory(bank,version)
    available=directory.slots-1-len(directory.ids)
    return MAX_RIGS, min(MAX_RIGS,len(directory.entries)+available)


def rig_budget(bank):
    """Count each stored rig once, even when multiple form IDs refer to it."""
    if __package__:
        from .monster_motion import _info, motion_index, motion_unit
    else:
        from monster_motion import _info, motion_index, motion_unit

    magic,count,aliases,index,version=unpack_from('>4sHHII',bank)
    maximum,_=rig_slots(bank)
    assert magic==b'IWM1' and version in range(4,9) and 0<count<=maximum
    assert index==16*(count+1)
    cursor=index+2*aliases
    rows=[]
    for j in range(1,count+1):
        ident,_,start,geometry,_=unpack_from('>HHIII',bank,16*j)
        end=unpack_from('>I',bank,16*j+20)[0] if j<count else len(bank)
        assert cursor==start and start<end<=len(bank)
        blob=bytes(bank[start:end])
        packed=unpack_from('>H',blob,12)[0]
        mesh=16+((packed+15)&~15) if packed else geometry
        first,poses,_,stride=_info(blob,geometry)
        if version==4:
            motion=poses*stride
        else:
            at,entries,_=motion_index(blob,geometry)
            motion=at-first+((motion_unit(entries)*entries[-1]+15)&~15)
        assert mesh<=first and first+motion<=len(blob)
        rows.append((ident,poses,mesh,motion,len(blob)-mesh-motion))
        cursor=end
    directory=index+2*aliases
    assert directory+sum(sum(row[2:]) for row in rows)==len(bank)
    return directory,rows


def rig_report(pages):
    from statistics import median

    print("\nCreature banks in bytes, counting aliases once")
    print(f"{'Bank':13} {'Rigs':>4} {'Poses':>7} {'Index':>8} {'Meshes':>10} {'Motion':>11} "
          f"{'Images':>10} {'Total':>11} {'Median':>8} {'Largest':>9}")
    totals=[]
    for name in ('monsters','pbr','mega','forms'):
        bank=pages[name+'.bin']
        directory,rows=rig_budget(bank)
        sizes=[sum(r[2:]) for r in rows]
        totals.extend(sizes)
        poses,mesh,motion,images=map(sum,zip(*(r[1:] for r in rows)))
        print(f"{name:13} {len(rows):4} {poses:7,} {directory:8,} {mesh:10,} {motion:11,} "
              f"{images:10,} {len(bank):11,} {median(sizes):8,.0f} {max(sizes):9,}")
    print(f"{len(totals):,} rigs, median {median(totals)/1024:.1f} KiB per rig excluding the bank index.")
    print("Images include material directories, palettes, textures and expressions.")


def capacity_report(pages,limits):
    # Host limits and the ROM come from the same build. A loose historical
    # image can always be inspected without this optional source report.
    if __package__:
        from .field_packets import scenery
    else:
        from field_packets import scenery

    def line(label,used,total,where=''):
        assert 0<=used<=total, (label,where,used,total)
        print(f"{label:23} {used:8,} {total:8,} {total-used:8,}  {where}".rstrip())

    print("\nContent limits for this build")
    print(f"{'Resource':23} {'Used':>8} {'Limit':>8} {'Free':>8}  Highest use")
    line('Save prefix (bytes)',limits['save_body'],limits['commit'])
    line('Area IDs',limits['areas'],limits['area_limit'])
    line('District save entries',limits['districts'],limits.get('district_limit',limits['districts']))
    if 'world_bytes' in limits:
        line('Progress suffix (bytes)',limits['world_bytes'],limits['world_space'],'v8 and later')
        line('Ordinary trainer wins',limits['trainers'],limits['trainer_limit'])
        line('Rooms',limits['rooms'],limits.get('room_limit',255),'Save IDs only')
        line('Field finds',limits['finds'],65535,'v8 high byte')
    if 'fields' in limits:
        fields=limits['fields']
        catalog=source_landmarks(limits)
        if 'projection' in catalog:
            slots=catalog['projection']
            print(f"All GBC headers, counting gates and interiors as rooms for new slots: "
                  f"{slots['fields']}/{limits['area_limit']} field IDs, "
                  f"{slots['rooms']}/{limits['room_limit']} room IDs.")
        used={r['landmark'] for r in fields}
        line('GBC location IDs',catalog['defined'],254,'254/255 reserved')
        print(f"{len(used-{0})} named field landmarks, {sum(r['fly'] for r in fields)} outdoor Fly targets. "
              'Related maps keep separate visit flags.')
        print(kanto_estimate(terrain_budget(pages),fields,catalog)['description'])

    count=limits['districts']
    names=district_names()
    raw=scenery(bytes(pages['scenery.bin']),expand=True)
    assert unpack_from('>I',raw,4)[0]==count and len(limits['events'])==count
    rows=[]
    for d in range(count):
        start=unpack_from('>I',raw,8+4*d)[0]
        index,props,trees,palms=unpack_from('>4I',raw,start)
        assert index==d
        rows.append((limits['events'][d],props,trees,palms))
    for j,(label,key) in enumerate((('Events','event_limit'),('Props','props'),
                                   ('Trees','woods'),('Palms','palms'))):
        d=max(range(count),key=lambda i:rows[i][j])
        line(label+' per district',rows[d][j],limits[key],names[d] if d<len(names) else str(d))
    line('Fly pages',unpack_from('>I',pages['routes.bin'],8)[0],limits['air'])
    slots=[]
    for name in ('monsters','pbr','mega','forms'):
        bank=pages[name+'.bin']
        n=unpack_from('>H',bank,4)[0]
        maximum,limit=rig_slots(bank)
        line(name+'.bin rigs',n,limit,f'Current lookup, format limit {maximum}')
        for i in range(1,n+1):
            ident,_,_,geometry,images=unpack_from('>HHIII',bank,16*i)
            slots.append((geometry+images,name,ident))
    peak,name,ident=max(slots)
    line('Model slot (bytes)',peak,limits['model'],f'{name}.bin ID {ident}')
    print('Lookup headroom excludes assigned aliases. Additional species also need game data and runtime support.')
    return rows


def notice_room(rom,files):
    """Measure the loaded image, including BSS, rather than compressed file bytes."""
    start,length=next(span for label,span in files.items() if label.endswith('.elf.stripped'))
    return linked_notice_room(memoryview(rom)[start:start+length])


def load_segments(elf):
    """Read the loadable sections of the linked or packed MIPS executable."""
    length=len(elf)
    assert elf[:6]==b'\x7fELF\x01\x02', 'Expected a 32-bit big-endian executable'
    table,=unpack_from('>I',elf,28)
    stride,count=unpack_from('>HH',elf,42)
    assert stride>=32 and table+count*stride<=length
    for i in range(count):
        kind,offset,virtual,address,packed,memory,flags=unpack_from('>7I',elf,table+i*stride)
        if kind==1:
            assert address>=0x80000000 and offset+packed<=length and packed<=memory
            yield address,virtual,memory,flags,elf[offset:offset+packed]


def check_program(path,linked):
    """Validate the exact loader output against the linker before publishing."""
    if __package__:
        from .formats.monster_compact import _expand
    else:
        from formats.monster_compact import _expand
    rom=path.read_bytes()
    files,_=contents(rom)
    start,length=files[linked.name+'.stripped']
    stored=memoryview(rom)[start:start+length]
    original=memoryview(linked.read_bytes())
    assert stored[24:28]==original[24:28], 'Different program entry point'
    before=list(load_segments(original))
    after=list(load_segments(stored))
    assert before and len(before)==len(after)
    total=0
    for (base,_,space,attrs,raw),(dest,src,mem,flags,data) in zip(before,after):
        assert (dest,mem,flags&~0x1000)==(base,space,attrs)
        if flags&0x1000:
            # The boot loader expands in place. Its input, scratch and stack
            # must fit in base RDRAM even when no Expansion Pak is installed.
            assert base<=src and src%8==0 and src+len(data)<=0x80400000-65536
            data=_expand(data,len(raw))
        assert data==raw, f'Wrong executable bytes at {base:#x}'
        total+=len(raw)
    print(f'Verified {total:,} executable bytes against {linked.name}')


def linked_notice_room(elf):
    """Check the one-frame Expansion Pak notice on either linked or packed ELF."""
    high=0
    for address,_,memory,_,_ in load_segments(elf):
        # During expansion the virtual address holds the packed source.
        # The physical destination includes the zero-filled data section.
        high=max(high,address+memory-0x80000000)
    assert high>0
    # libdragon reserves 64 KiB at the top. Keep a little heap space for
    # display, exception, stdio and allocator metadata beyond the picture.
    room=4*MIB-high-65536-320*240*2
    assert room>=32768, f'Expansion Pak notice has only {room:,} bytes for startup. Move cold data out of static memory.'
    return room

def source_landmarks(limits):
    import json
    if __package__:
        from .landmarks import validate_fields, slot_budget
    else:
        from landmarks import validate_fields, slot_budget
    data=json.loads(Path(__file__).with_name('landmarks.json').read_text(encoding='utf8'))
    data['defined']=len(data['ids'])
    validate_fields(limits,data['defined'])
    if 'room_maps' in limits:
        data['projection']=slot_budget(data,limits)
    return data


def kanto_estimate(terrain, fields, catalog):
    """Apply the current outdoor terrain bytes per GBC block, including coastal margins."""
    outdoor={f['district'] for f in fields if f['fly']}
    blocks=sum(f['blocks'] for f in fields if f['district'] in outdoor)
    size=sum(sum(terrain[d][1:]) for d in outdoor)
    requested=sum(r['blocks'] for r in catalog['kanto'].values())
    sections=sum(r['maps'] for r in catalog['kanto'].values())
    if not (blocks and size and sections):
        raise ValueError('A field survey with outdoor areas is required for this estimate')
    estimate=round(requested*size/blocks)
    return dict(size=estimate, blocks=requested, maps=sections, sample=blocks,
                sample_bytes=size, description=(
                    f"Kanto terrain would take about {estimate/MIB:.2f} MiB for {sections} field maps "
                    f"({catalog['kanto_labels']} landmarks, {requested:,} blocks). "
                    "Excludes interiors, scenery, flight, story and new models."))


def planner_file(target, template_path, data):
    """Never replace the template, an unrelated page or a linked file."""
    from tempfile import NamedTemporaryFile
    import json
    marker = '<!-- Orange 64 cartridge planner -->'
    if target.suffix.lower() != '.html' or target.is_symlink():
        raise ValueError('Choose a separate HTML file for the planner')
    if target.exists():
        if not target.is_file() or target.samefile(template_path) or target.stat().st_nlink != 1:
            raise ValueError(f'Refusing to overwrite a linked or source file at {target}')
        with target.open('rb') as f:
            if marker.encode() not in f.read(128):
                raise ValueError(f'Refusing to replace an unrelated file at {target}')
    template = template_path.read_text(encoding='utf8')
    if marker not in template[:128] or template.count('/*ROM_DATA*/null') != 1:
        raise ValueError('Missing planner template or data slot')
    payload = json.dumps(data, separators=(',',':'), allow_nan=False).replace('<', r'\u003c')
    content = template.replace('/*ROM_DATA*/null', payload).encode('utf8')
    target.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile(dir=target.parent, prefix='.planner-', delete=False) as tmp:
        temp_path=Path(tmp.name)
    try:
        temp_path.write_bytes(content)
        temp_path.replace(target)
    finally:
        temp_path.unlink(missing_ok=True)


def write_planner(target, rom, files, end, previous, limits, capacities):
    """Build an offline estimate from map metadata and byte counts, without game assets."""
    from hashlib import sha256
    from statistics import median
    pages = assets(rom, files['field.dfs'])
    names = district_names()
    regions = []
    terrain=terrain_budget(pages)
    for i, (sectors, head, near, far) in enumerate(terrain):
        regions.append(dict(name=names[i] if i<len(names) else f'District {i}',
                            count=sectors, size=head+near+far, near=near, far=far))
    rigs = []
    for name in ('monsters','pbr','forms','mega'):
        bank = pages[name+'.bin']
        _, rows = rig_budget(bank)
        maximum,limit=rig_slots(bank)
        rigs.append(dict(name=name, count=len(rows), size=len(bank),
                         typical=round(median(sum(row[2:]) for row in rows))+16,
                         maximum=maximum, limit=limit))
    data = dict(hash=sha256(rom).hexdigest(), total=len(rom), current=budget(rom,files,end),
                previous=previous, districts=regions, rigs=rigs,
                limits=limits, counts=capacities, air=unpack_from('>I',pages['routes.bin'],8)[0])
    if limits and 'fields' in limits:
        data['catalog']=source_landmarks(limits)
        data['kanto']=kanto_estimate(terrain,limits['fields'],data['catalog'])
    planner_file(target,Path(__file__).with_name('rom_planner.html'),data)
    print(f'Offline cartridge planner written to {target}')


def check(path,detail=False,compare=None,terrain=False,rigs=False,limits=None,planner=None,*,extended=False):
    rom=path.read_bytes()
    assert len(rom)==(128 if extended else 64)*MIB,len(rom)
    assert rom[:4].hex()=='80371240','Expected a big-endian N64 ROM'
    boutique=path.stem=='Boutique'
    title=rom[32:52].rstrip(b' \0')
    if boutique:
        assert title==b'IW64 Citrus Boutique'
        assert not (rom[63]&0xf1), 'Boutique must omit the RTC and save chip'
    else:
        diag=path.stem.endswith('-Hardware')
        assert title==(b'IW64 Hardware' if diag else b'IslandWalker 64')
        assert rom[63]&1, 'Missing RTC header flag'
        assert rom[63]>>4==5, 'Missing FlashRAM header flag'
    assert rom[60:63]==b'EDE' and (rom[63]&2)
    files,end=contents(rom)
    if boutique:
        assert 'Boutique.elf.stripped' in files
    room=notice_room(rom,files)
    print(f'Base console headroom after stack and one notice framebuffer {room:,} bytes.')
    features='test cartridge without RTC or save chip' if boutique else '+ RTC + FlashRAM'
    print(f'{path.name} verified, big-endian NTSC {features}, {len(rom):,} bytes')
    print(f'Cartridge uses {end:,} bytes ({end/MIB:.3f} MiB) with {(len(rom)-end)/MIB:.3f} MiB of padding.')
    print(f"  Boot, program and symbols {(end-files['field.dfs'][1])/MIB:.3f} MiB, filesystem {files['field.dfs'][1]/MIB:.3f} MiB")
    other = capacities = settings = None
    if detail or compare:
        if compare:
            old=compare.read_bytes()
            old_files,old_end=contents(old)
            other=budget(old,old_files,old_end)
            print('Changes relative to',compare)
        report(budget(rom,files,end),other)
        if not boutique:
            print('The 128 KiB of save FlashRAM is separate from the ROM.')

    if terrain or rigs or limits:
        pages=assets(rom,files['field.dfs'])
        if terrain:
            rows=terrain_budget(pages)
            before=terrain_budget(assets(old,old_files['field.dfs'])) if compare else None
            terrain_report(rows,before)
        if rigs:
            rig_report(pages)
        if limits:
            import json
            settings=json.loads(limits.read_text(encoding="utf8"))
            capacities=capacity_report(pages,settings)
    if planner:
        write_planner(planner,rom,files,end,other,settings,capacities)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rom',type=Path)
    parser.add_argument('--budget',action='store_true',help='group assets by their size in the ROM')
    parser.add_argument('--compare',type=Path,metavar='OLD.z64',help='also show byte changes from an earlier build')
    parser.add_argument('--terrain',action='store_true',help='show sector counts and aligned terrain costs by district')
    parser.add_argument('--rigs',action='store_true',help='show mesh, motion and image bytes and sizes per rig')
    parser.add_argument('--limits',type=Path,metavar='FILE',help='compare with the matching field_capacity.json')
    parser.add_argument('--program',type=Path,metavar='ELF',help='check the LZ4 or raw program against its linked ELF')
    parser.add_argument('--extended',action='store_true',help='expect a 128 MiB cartridge (experimental RMG build)')
    parser.add_argument('--planner',type=Path,metavar='OUTPUT.html',help='write an offline ROM growth estimate using this build')
    args=parser.parse_args()
    if args.program:
        check_program(args.rom,args.program)
    check(args.rom,args.budget,args.compare,args.terrain,args.rigs,args.limits,args.planner,extended=args.extended)
