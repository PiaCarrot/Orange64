"""Keep the original supplied monster ZIPs separate from working copies.
Use --add with the IslandWalker ID and a local ZIP, or --check to verify
the saved archives. The manifest tracks the original names and COLLADA scenes.
"""
import argparse
from hashlib import sha256
from pathlib import Path
from library import library
import json
import re
from zipfile import ZipFile

ROOT=Path(__file__).resolve().parents[1]

KEEP=library('reference/Full-Poly')
WORK=library('build/model-sources')
SYSTEMS=('Scarlet-Violet','Legends-ZA','3DS','Other','Sword-Shield','glTF')
# A single source sometimes includes multiple posed scenes or one rig
# used by multiple gameplay entries. Indices refer to the scenes in the ZIP.
# Rotom's first scene is the unmodified form already supplied in PBR.
SCENES={494:{494:1,495:2,496:3,497:4,498:5},
        466:{466:0,467:1,468:2},367:{367:0,489:0},368:{368:0,490:1,491:2},
        374:{374:0,500:1},390:{390:0,492:1},363:{363:0,499:0},
        343:{343:1},344:{344:1},345:{345:1},537:{537:1},412:{412:0,552:0}}


def archives(system):
    manifest=KEEP/system/'manifest.json'
    return json.loads(manifest.read_text(encoding='utf8')) if manifest.is_file() else []


def install(data,path):
    path.parent.mkdir(exist_ok=True,parents=True)
    if not path.exists():
        with path.open('xb') as f:f.write(data)
    if path.read_bytes()!=data:
        raise ValueError(f'{path} differs. Existing archive preserved.')


def record(i,path):
    with ZipFile(path) as z:
        assert z.testzip() is None,path.name
        scenes=[s for s in z.namelist() if s.lower().endswith('.dae')
                and '_lod' not in s.lower() and '_uvchannel' not in s.lower()]
        if not scenes:
            scenes=[s for s in z.namelist() if s.lower().endswith(('.gltf','.glb'))]
    assert scenes and len(scenes)>max(SCENES.get(i,{i:0}).values()),path
    return scenes


def add(i,path):
    from model_guide import roster
    system='Legends-ZA' if 'Legends_ Z-A' in path.name else 'Scarlet-Violet'
    if path.name.startswith('3DS - '):system='3DS'
    if 'Sword _ Shield' in path.name:system='Sword-Shield'
    data=path.read_bytes()
    scenes=record(i,path)
    code=re.search(r'#(\d+)',path.name)
    if scenes[0].lower().endswith('.gltf'):
        system='glTF'
        with ZipFile(path) as z:
            scene=json.loads(z.read(scenes[0]))
        asset=scene['asset'].get('extras',{})
        title=asset.get('title','').casefold()
        expected=list(roster())[i-1]
        if expected['name'].casefold().split(' (')[0] not in title:
            raise ValueError('Unexpected scene title for '+path.name)
        nat=expected['dex']
    elif code:
        nat=int(code[1])
    else:
        # Numeric filenames only give the archive index. Read and validate
        # the species number inside the original, e.g. #0808 Meltan.
        system='Other'
        ids={int(x[1]) for s in scenes if (x:=re.search(r'#(\d+)',s))}
        if len(ids)!=1:raise ValueError('Ambiguous species in '+path.name)
        nat=ids.pop()
    assert list(roster())[i-1]['dex']==nat
    filename=f'{system}/{i}.zip'
    entry=dict(islandwalker=i,national=nat,original=path.name,file=filename,
               size=len(data),sha256=sha256(data).hexdigest(),scenes=scenes)
    if system=='glTF':
        entry['credit']=asset
    rows=archives(system)
    for r in rows:
        if r['islandwalker']==i:assert r==entry
    if i in catalog() and catalog()[i][0]!=entry:
        raise ValueError(f'Original already preserved for {i}. Keep the new source separate.')
    install(data,KEEP/filename)
    install(data,WORK/filename)
    if entry not in rows:
        rows.append(entry)
        manifest=KEEP/system/'manifest.json'
        tmp=manifest.with_suffix('.tmp')
        tmp.write_bytes((json.dumps(rows,indent=2)+'\n').encode('utf8'))
        tmp.replace(manifest)
    return entry


def catalog():
    result={}
    for system in SYSTEMS:
        for r in archives(system):
            i=r['islandwalker']
            for slot,n in SCENES.get(i,{i:0}).items():
                assert slot not in result,slot
                result[slot]=(r,r['scenes'][n])
    return result


def restore():
    """Recreate missing working ZIPs. Never overwrite a modified copy."""
    for system in (*SYSTEMS,'Mega'):
        for r in archives(system):
            data=(KEEP/r['file']).read_bytes()
            if len(data)!=r['size'] or sha256(data).hexdigest()!=r['sha256']:
                raise ValueError('Changed original '+r['file'])
            install(data,WORK/r['file'])


def check(working=False):
    from model_guide import roster
    rows=list(roster())
    for system in SYSTEMS:
        receipts=archives(system)
        for r in receipts:
            for folder in ([KEEP,WORK] if working else [KEEP]):
                p=folder/r['file']
                assert p.stat().st_size==r['size'] and sha256(p.read_bytes()).hexdigest()==r['sha256'],p
            assert r['scenes']==record(r['islandwalker'],KEEP/r['file'])
        print(system,len(receipts),'verified originals,',sum(r['size'] for r in receipts),'bytes')
    items=catalog()
    for i,(r,_) in items.items():assert r['national']==rows[i-1]['dex']
    print(len(items),'species and form records')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--add',nargs=2,action='append',metavar=('ID','ZIP'))
    p.add_argument('--check',action='store_true')
    p.add_argument('--working',action='store_true')
    p.add_argument('--restore',action='store_true',help='Restore missing working copies from the project archive.')
    opt=p.parse_args()
    for i,path in opt.add or ():
        print(add(int(i),Path(path))['file'])
    if opt.restore:restore()
    if opt.check or not opt.add:check(opt.working or opt.restore)
