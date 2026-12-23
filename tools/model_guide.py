"""Regenerate the battle model inventory and in-game form comparisons.

The packed model directories are authoritative. The 552 IslandWalker
records include alternate shapes, recolors and aliases. This script never
counts the 16 female render aliases or the field-only Wingull as species.

Run python3 tools/model_guide.py --measure to regenerate the gallery
scale table without publishing a guide. This uses a host C compiler and
discards the executable. Windows builds can reuse the table made in WSL.
"""
from argparse import ArgumentParser
from base64 import b64encode
from collections import Counter
from functools import lru_cache
import csv
import hashlib
from io import StringIO
import json
import os
from pathlib import Path
from library import library
import re
import struct
import subprocess
from tempfile import TemporaryDirectory
import zlib

from cry_bank import SPECIES

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT/'build/gallery-captures/Forms'
SCALES = ROOT/'build/gallery-captures/gallery-scales.csv'
# Complete the legacy sound index with later National numbers. The order
# is the game's internal order, not the Orange Dex display sequence.
# See https://pokemondb.net/pokedex/national for the National numbering.
NATIONAL = dict(SPECIES)
NATIONAL.update(enumerate((
    690,691,692,693,700,674,675,686,687,714,715,679,680,681,704,705,706,
    744,745,742,743,731,732,733,778,769,770,757,758,747,748,776,781,871,
    870,688,689,840,841,842,999,1000,979,982,981,983,1011,1019,935,936,
    937,980,864,863,865,866,862,904,903,900,901,899,802,
),350))
NATIONAL.update({415:808,416:809})
assert sorted(NATIONAL)==list(range(1,419)) and len(set(NATIONAL.values()))==418
GROUPS = [(419,419,'Partners'),(420,437,'Alola'),(438,453,'Galar'),
          (454,464,'Hisui'),(465,468,'Paldea'),(469,480,'Valencia'),
          (481,482,'Crystal'),(483,483,'Special'),(484,488,'Partners'),
          (489,492,'Special'),(493,493,'Partners'),(494,498,'Rotom'),
          (499,501,'Special'),(502,551,'Mega'),(552,552,'Special')]
EXTRA = {363:'Blade',368:'Midday',374:'Disguised',390:'Chest',410:'Standard',
         489:'Own Tempo',490:'Midnight',491:'Dusk',492:'Roaming',499:'Shield',
         500:'Busted',501:'Sunshine',466:'Combat Breed',467:'Blaze Breed',468:'Aqua Breed'}


def directory():
    index={}
    for source in ('forms','mega','monsters','pbr'):
        with (ROOT/'filesystem'/(source+'.bin')).open('rb') as f:
            magic,count,n,start,version=struct.unpack('>4sHHII',f.read(16))
            assert magic==b'IWM1' and start==16*(count+1) and n>=553 and version in (4,5)
            f.seek(start)
            table=f.read(2*n)
        for i in range(1,553):
            row,color=table[i*2:i*2+2]
            assert row<=count
            if not row or (source=='monsters' and i==254) or (source=='mega' and i<502):
                continue
            index.setdefault(i,(source,row,color))
    return index


def title(i,name,key,group):
    if key=='DUDUNSPARCE':return 'Dudunsparce'
    if i in EXTRA:
        return f'{name} ({EXTRA[i]})'
    if i==493:return 'Rocket '+name
    if i==483:return 'Bloodmoon '+name
    if i==552:return 'Zenith '+name
    if group=='Rotom':return key.split('_')[1].title()+' '+name
    if group=='Mega':
        prefix={550:'Crystal ',551:'Valencian '}.get(i,'')
        suffix=key.partition('_MEGA')[2].replace('_',' ')
        return 'Mega '+prefix+name+suffix
    adjective={'Partners':'Partner','Alola':'Alolan','Galar':'Galarian','Hisui':'Hisuian',
               'Paldea':'Paldean','Crystal':'Crystal','Valencia':'Valencian'}
    return (adjective[group]+' ' if group in adjective else '')+name


def roster():
    source=(ROOT/'src/battle_data_tables.inc').read_text(encoding='utf8')
    names=re.findall(r'^\s*\{"([^"]+)", BD_(\w+),',source.split('};',1)[0],re.M)
    links=source.split('form_parent[',1)[1].split('{',1)[1].split('};',1)[0]
    parents=dict(enumerate(map(int,re.findall(r'\d+',links)),419))
    assert len(names)==552 and len(parents)==134
    bank=directory()
    refs=json.loads((library('reference/Full-Poly')/'Mega/manifest.json').read_text(encoding='utf8'))
    supplied={m['islandwalker'] for m in refs if (library('reference/Full-Poly')/m['file']).is_file()}
    from keep_variants import catalog
    arrivals=catalog()
    pending={parents[i] for i in supplied if i not in bank and parents[i] not in arrivals}
    meshes={}
    for i,(name,key) in enumerate(names,1):
        group=next((g for lo,hi,g in GROUPS if lo<=i<=hi),'Base')
        label=title(i,name,key,group)
        parent=parents.get(i,i)
        dex=NATIONAL[parents.get(parent,parent)]
        gen=1+sum(dex>n for n in (151,251,386,493,649,721,809,905))
        if i in bank:
            # Crystal and Valencian Megas compare with the regional parent
            # in the gallery but reuse the corresponding Mega skeleton.
            source=meshes.setdefault(bank[i][:2],i)
            if source!=i:
                kind='Shared model' if bank[i]==bank[source] else 'Recolor'
            else:
                kind='3D'
        else:kind='Sprite'
        action='Ready'
        note=''
        if kind=='Sprite':
            if i in arrivals:
                action='On file'
                org=arrivals[i][0]
                note=f"Source saved in {org['file']}. Conversion pending."
            elif i in pending:
                action='Start here'
                note='Regular model needed. Its Mega reference is on file.'
            elif i in supplied:
                action='On file'
                note=('Both base and Mega sources saved.' if parent in arrivals
                      else 'Mega reference on file. Waiting for the regular model.')
            elif group=='Base':
                action='Base'
                note={367:'Also covers Own Tempo.',412:'Include Zenith materials if available.',
                      363:'Include the shield pose or separate shield.',
                      374:'Include the busted head pose if available.'}.get(i,'')
            elif group=='Mega':
                action='Mega'
                note='Base model on file.'
            elif i in (489,499,500,552):
                action='Reuse'
                note={489:'Use the regular Rockruff mesh.',499:'Use the shield pose from the base rig.',
                      500:'Use the busted pose from the base rig.',552:'Use the Zenith materials with the base rig.'}[i]
            else:
                action='Variant'
                if group=='Rotom':note='Appliance form. Regular Rotom is already in 3D.'
        elif i==515 and kind!='3D':
            if i in arrivals:
                action='On file'
                note='Separate Mega child saved with its mother in 3DS/515.zip.'
            else:
                action='Mega'
                note='Currently a recolor. Need the separate child and its pose.'
        elif kind=='Shared model':
            note='Uses the same mesh and colors as its base.'
        elif kind=='Recolor':
            note={550:'Uses Mega Steelix’s model with the Crystal palette.',
                  551:'Uses Mega Victreebel’s model with the Valencian palette.'}.get(
                      i,'Uses the base model with its own color palette.')
        elif bank[i][0]=='forms' and i not in arrivals and i not in supplied:
            # The N64 model works independently of whether a matching source
            # archive is on file. A later source can retire this request.
            action='Optional original'
            note='Custom 3D model built for IslandWalker 64.'
        if i in supplied:assert dex==next(m['national'] for m in refs if m['islandwalker']==i)
        yield dict(id=i,key=key,name=label,parent=parent,dex=dex,gen=gen,
                   group=group,kind=kind,action=action,note=note,
                   new=bank.get(i,('',))[0]=='forms')


def inventory(data):
    """Report runtime model coverage separately from the source wishlist."""
    kinds=Counter(m['kind'] for m in data)
    optional=[m for m in data if m['action']=='Optional original']
    out=StringIO()
    w=csv.writer(out,lineterminator='\n')
    w.writerow(['Action','National','IW ID','Name','Group','In game','Notes'])
    for m in data:
        w.writerow([m['action'],f"#{m['dex']:04}",m['id'],m['name'],m['group'],m['kind'],m['note']])
    count=sum(m['group']=='Mega' for m in data)
    md=['# IslandWalker 64 battle models','',
        f"**All {len(data)} battle entries render in 3D**, including all {count} Mega Evolutions. "
        f"The game uses {kinds['3D']} distinct model records. {kinds['Recolor']} entries use a separate color palette "
        f"and {kinds['Shared model']} share both the model and its colors.",'',
        "[Full CSV inventory](models-needed.csv). The optional local archive contains the comparison galleries in `preview/Battles/Forms/` and `preview/Battles/Mega/`.",'',
        'The [Kingambit (SV) model](https://sketchfab.com/3d-models/kingambit-sv-2a77f29e48c144cda86e49969d48ceec) by [Mariokart07](https://sketchfab.com/Mariokart07) is licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The cartridge uses a simplified, recolored mesh with adapted motion.','',
        f"## Optional original models ({len(optional)})",'']
    if optional:
        md+=['These entries already have custom 3D models. An original archive could help refine their '
             'shapes or motion in a future update. Textures, skeletons and animation clips are useful when available.', '',
             'The first number is the National Pokédex number. IW identifies the exact entry in IslandWalker.', '']
    for group in dict.fromkeys(m['group'] for m in optional):
        subset=[m for m in optional if m['group']==group]
        heading={'Base':'Base species','Alola':'Alolan forms','Galar':'Galarian forms'}.get(group,group)
        md+=[f'### {heading} ({len(subset)})','']
        for m in sorted(subset,key=lambda r:(r['dex'],r['id'])):
            md.append(f"- [ ] #{m['dex']:04} {m['name']} · IW {m['id']}")
        md+=['']
    return '\n'.join(md),out.getvalue()


def request_sheet(data):
    rows=[m for m in data if m['action'] not in ('Ready','Optional original')]
    if not rows:
        return inventory(data)
    rows.sort(key=lambda m:(['Start here','Base','Variant','Mega','Reuse','On file'].index(m['action']),
                            m['gen'] if m['group']=='Base' else 0,m['id']))
    out=StringIO()
    w=csv.writer(out,lineterminator='\n')
    w.writerow(['Request','National','IW ID','Name','Group','In game','Notes'])
    for m in rows:
        w.writerow([m['action'],f"#{m['dex']:04}",m['id'],m['name'],m['group'],m['kind'],m['note']])
    counts=Counter(m['action'] for m in rows)
    n=sum(m['kind']=='Sprite' for m in rows)
    needed=len(rows)-counts['On file']-counts['Reuse']
    md=['# IslandWalker 64 model checklist','',
        f"{len(data)-n} of {len(data)} battle entries display a 3D model. {n} still use sprites. "
        "Some entries share a rig or need a new pose, so one archive can cover several entries.",'',
        f"**{needed} remaining requests** for models and alternate forms. "
        + (f"{counts['On file']} entries have source material on file awaiting conversion."
           if counts['On file'] else "All 50 Mega Evolutions have models."),'',
        "[Sortable CSV](models-needed.csv). Form comparisons live in the optional archive under `preview/Battles/Forms/`.",'',
        "The numbers below follow the [National Pokédex](https://pokemondb.net/pokedex/national). "
        "The CSV also includes IslandWalker’s internal IDs. Keep textures and skeletons with the original models. "
        "Idle, attack, hit and faint clips are useful when present. Separate shiny meshes are unnecessary.",'']
    for label,heading in [('Start here','Start with these regular models'),('Mega','Mega references'),
                          ('Base','Base species'),('Variant','Alternate models and parts'),
                          ('Reuse','Include with the base rig if available'),('On file','Already supplied')]:
        if not counts[label]:continue
        md += [f"## {heading} ({counts[label]})",'']
        if label=='Start here':md+=["Their Mega references are already here.",'']
        if label=='Mega':md+=["Mega Kangaskhan currently uses the regular model with a color change. Its child needs a separate pose.",'']
        if label=='Reuse':md+=["The remaining variants in this section may only need pose or material changes.",'']
        last=''
        for r in rows:
            if r['action']!=label:continue
            g=f"Generation {r['gen']}" if label=='Base' else r['group'] if label=='Variant' else ''
            if last!=g:
                if last:md+=['']
                md += ['### '+g,'']
                last=g
            md.append(f"- {'[x]' if label=='On file' else '[ ]'} #{r['dex']:04} {r['name']}")
        md+=['']
    return '\n'.join(md),out.getvalue()


def _capture(path):
    # tests/record.py writes one unfiltered RGB IDAT. Verify the complete
    # frame before embedding it verbatim in the standalone viewer.
    png=path.read_bytes()
    assert png[:8]==b'\x89PNG\r\n\x1a\n' and png[37:41]==b'IDAT',path
    assert struct.unpack_from('>IIBBBBB',png,16)==(320,240,8,2,0,0,0),path
    raw=zlib.decompress(png[41:41+struct.unpack_from('>I',png,33)[0]])
    assert len(raw)==240*961 and not any(raw[::961]),path
    return 'data:image/png;base64,'+b64encode(png).decode(),raw


def _measurement_key():
    # Identify the inputs so stale measurements cannot silently outlive a
    # change to a model, species mapping or composition rule.
    digest=hashlib.sha256()
    for path in ('tests/gallery_scales.c','src/gallery_ruler.h','src/gallery_fit.inc',
                 'src/battle_sizes.inc','src/duel_size.inc','src/battle_data.c',
                 'src/battle_data.h','src/battle_data_ids.inc','src/battle_data_tables.inc'):
        data=(ROOT/path).read_bytes().replace(b'\r\n',b'\n')
        # Battle camera positioning follows the two size functions in
        # this include. Camera-only edits do not affect either pedestal.
        if path=='src/duel_size.inc':data=data.split(b'\nvoid duel_position(',1)[0]
        digest.update(data)
    return '# '+digest.hexdigest()+'\n'


def _measure(check=False):
    key=_measurement_key()
    SCALES.parent.mkdir(parents=True,exist_ok=True)
    compiler=os.getenv('HOST_CC','gcc.exe' if os.name=='nt' else 'cc')
    with TemporaryDirectory(dir=SCALES.parent) as tmp:
        program=Path(tmp)/('probe.exe' if os.name=='nt' else 'probe')
        try:
            subprocess.run([compiler,'-Isrc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                            'tests/gallery_scales.c','src/battle_data.c','-lm','-o',
                            program.relative_to(ROOT).as_posix()],cwd=ROOT,check=True)
            contents=subprocess.check_output([program],cwd=ROOT,encoding='ascii')
        except (OSError,subprocess.CalledProcessError) as exc:
            raise RuntimeError('Run python3 tools/model_guide.py --measure with a host C '
                               'compiler. The resulting CSV also works on Windows.') from exc
        assert key==_measurement_key(),'Inputs changed during measurement'
        output=(key+contents).encode('ascii')
        if check:
            assert SCALES.read_bytes()==output,'Refresh the measurements with --measure'
        else:
            target=Path(tmp)/'measured.csv'
            target.write_bytes(output)
            target.replace(SCALES)
    _scales.cache_clear()


@lru_cache(maxsize=1)
def _scales():
    # A wing flap or blink can change hundreds of pixels without a zoom.
    # Use the renderer's actual idle magnifications for these two slots.
    key=_measurement_key()
    text=SCALES.read_text(encoding='ascii') if SCALES.exists() else ''
    if not text.startswith(key):
        _measure()
        text=SCALES.read_text(encoding='ascii')
    rows={}
    for r in csv.DictReader(StringIO(text[len(key):])):
        values=float(r['base_fit']),float(r['form_fit'])
        assert all(0<v<=1 for v in values)
        rows[int(r['form'])]=int(r['base']),min(values)
    assert sorted(rows)==list(range(1,553))
    return rows


def _inspect(base,form):
    parent,smallest=_scales()[form]
    assert parent==base,(form,parent,base)
    return smallest<.98


def captures(folder,stem,base,form,versions=('regular','shiny')):
    """Keep the Start-key view for a visible change in subject scale."""
    images,detail={},{}
    visible=False
    for version in versions:
        name=f'{stem}-{version}.png'
        images[version],size=_capture(folder/name)
        detail[version],fit=_capture(folder/'Inspect'/name)
        assert size[7*961:51*961]==fit[7*961:51*961],(name,'different pair')
        assert size[213*961:]!=fit[213*961:],(name,'Start toggle did not change')
        visible |= size[51*961:179*961]!=fit[51*961:179*961]
    if _inspect(base,form):
        assert visible,(stem,'identical viewport')
        images['inspect']=detail
    return images


def page(data):
    pairs=[]
    for m in data:
        b=data[m['parent']-1]
        row=dict(m,base=b['name'],baseKind=b['kind'])
        versions=('pair',) if m['id']==m['parent'] else ('regular','shiny')
        row.update(captures(ART,m['id'],m['parent'],m['id'],versions))
        pairs.append(row)
    template=(ROOT/'tools/forms_gallery.html').read_text(encoding='utf8')
    assert len(pairs)==552 and template.count('/*PAIRS*/')==1
    if not any(m['kind']=='Sprite' for m in data):
        template=template.replace('<option>Sprite</option>','')
    return template.replace('/*PAIRS*/',json.dumps(pairs,separators=(',',':')).replace('</','<\\/'))


def main():
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    mode=parser.add_mutually_exclusive_group()
    mode.add_argument('--list-only',action='store_true')
    mode.add_argument('--measure',action='store_true',help='Measure the live gallery scales only')
    args=parser.parse_args()
    if args.measure:
        _measure(args.check)
        print(len(_scales()),'paired measurements',SCALES)
        return
    rows=list(roster())
    md,csv_text=request_sheet(rows)
    output={ROOT/'docs/models-needed.md':md,ROOT/'docs/models-needed.csv':csv_text}
    if not args.list_only:output[library('preview')/'Battles/Forms/index.html']=page(rows)
    for target,content in output.items():
        if args.check:assert target.read_bytes()==content.encode('utf8'),target
        else:target.write_bytes(content.encode('utf8'))
    print('Battle entries',dict(Counter(r['kind'] for r in rows)))
    print('Source inventory',dict(Counter(r['action'] for r in rows)))


if __name__=='__main__':main()
