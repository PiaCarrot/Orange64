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
    'Character models and poses': ('coaches.bin','versus.bin','people.bin','motion.bin'),
    'Map pages': ('field.bin','horizon.ci8','indoors.ci4','shores.bin','houses.bin','chart.bin','scenery.bin','sight.bin','routes.bin'),
    'Move graphics and actions': ('moves.bin','actions.bin','pbrfx.bin'),
    'Teams, items and text': ('bag.notes','bag.icons','info.bin','island.bin'),
    'Cries': ('cries.bin',),
    'Move and field sounds': ('move.sfx','effects.bin'),
    'MIDI and instruments': ('IslandWalker64.sf64',),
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
    print('The 128 KiB of save FlashRAM is separate from the ROM.')


def check(path,detail=False,compare=None):
    rom=path.read_bytes()
    assert len(rom)==64*MIB,len(rom)
    assert rom[:4].hex()=='80371240','Expected a big-endian N64 ROM'
    diag=path.stem.endswith('-Hardware')
    assert rom[32:52].rstrip(b' \0')==(b'IW64 Hardware' if diag else b'IslandWalker 64')
    assert rom[63]&1, 'Missing RTC header flag'
    assert rom[63]>>4==5, 'Missing FlashRAM header flag'
    assert rom[60:63]==b'EDE' and (rom[63]&2)
    files,end=contents(rom)
    print(f'{path.name} verified, big-endian NTSC + RTC + FlashRAM, {len(rom):,} bytes')
    print(f'Cartridge uses {end:,} bytes ({end/MIB:.3f} MiB) with {(len(rom)-end)/MIB:.3f} MiB of padding.')
    print(f"  Boot, program and symbols {(end-files['field.dfs'][1])/MIB:.3f} MiB, filesystem {files['field.dfs'][1]/MIB:.3f} MiB")
    if detail or compare:
        other=None
        if compare:
            old=compare.read_bytes()
            other=budget(old,*contents(old))
            print('Changes relative to',compare)
        report(budget(rom,files,end),other)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rom',type=Path)
    parser.add_argument('--budget',action='store_true',help='group assets by their size in the ROM')
    parser.add_argument('--compare',type=Path,metavar='OLD.z64',help='also show byte changes from an earlier build')
    args=parser.parse_args()
    check(args.rom,args.budget,args.compare)
