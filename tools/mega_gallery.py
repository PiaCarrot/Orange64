"""Make an offline field guide using native captures from tests/mega_view.py."""
from pathlib import Path
from library import library
from argparse import ArgumentParser
import re
import json
from model_guide import captures

ROOT=Path(__file__).resolve().parents[1]
ART=ROOT/'build/gallery-captures/Mega'
TEMPLATE=ROOT/'tools/mega_gallery.html'
def get(name):
    return (ROOT/'src'/name).read_text(encoding='utf8')

def entries():
    # Work from the game data, including the regional parent for the
    # last two pairs. Using dex numbers here would collapse both forms.
    data=get("battle_data_tables.inc")
    ids={k:int(v) for k,v in re.findall(r'\b(BD_\w+) = (\d+),',get("battle_data_ids.inc"))}
    ordered=re.findall(r'BD_\w+',get("practice.c").split("showcases[]={",1)[1].split("};",1)[0])
    rules={form:(base,item) for base,item,form in re.findall(
        r'\{(BD_\w+), (BD_\w+), (BD_\w+)\}',data.split("MegaRule mega_rules[]",1)[1].split("};",1)[0])}
    abilities=re.findall(r'"([^"]+)"',data.split('ability_names[',1)[1].split("};",1)[0])
    types=dict(re.findall(r'\[(BD_\w+)\] = "([^"]+)"',data.split('type_names[]',1)[1].split('};',1)[0]))
    items={'BD_'+k:name for name,k in re.findall(r'\{"([^"]+)", ITEM_NOTE\(.+?\) BAG_(\w+),',get('bag_data.inc'))}
    records={}
    for line in data.split('};',1)[0].splitlines():
        row=re.match(r'\s*\{"(.+?)", (BD_\w+), \d+, ([\d, ]+), \{[^}]+\}, \{([^}]+)\}, [^{]+\{([^}]+)\}',line)
        if not row:continue
        name,key,stats,t,ab=row.groups()
        hp,atk,df,sp,sa,sd=map(int,stats.split(', '))
        records[key]=dict(name=name,code=ids[key],types=list(dict.fromkeys(types[a] for a in t.split(', '))),
                          stats=[hp,atk,df,sa,sd,sp],ability=abilities[ids[ab.split(', ')[0]]])
    assert len(records)==552 and len(ordered)==len(set(ordered))==50
    for n,form in enumerate(ordered,1):
        base,stone=rules[form]
        old,new=records[base],records[form]
        i=new['code']
        assert 502<=i<=551
        region=i>=550
        label={550:'Crystal Steelix',551:'Valencian Victreebel'}.get(i,old['name'])
        variant=form.partition('_MEGA')[2].lstrip('_')
        title=f'{label} {variant}'.strip()
        group='Islands' if region else 'Kanto' if i<523 else 'Johto' if i<532 else 'Hoenn' if i<542 else 'Sinnoh' if i<546 else 'Kalos' if i<549 else 'Galar'
        # Chimecho is in the Hoenn group even though its form ID is late.
        assert new['ability']!='???' and min(old['stats']+new['stats'])>0
        yield dict(no=n,name=title,group=group,item=items[stone],base=old,mega=new,
                   **captures(ART,f'{n:02d}',old['code'],new['code']))

def main():
    arg=ArgumentParser(description=__doc__)
    arg.add_argument('--check',action='store_true')
    args=arg.parse_args()
    page=TEMPLATE.read_text(encoding='utf8')
    rows=list(entries())
    payload=json.dumps(rows,ensure_ascii=False,separators=(',',':')).replace('</','<\\/')
    assert page.count('/*PAIRS*/')==1
    output=page.replace('/*PAIRS*/',payload).encode('utf8')
    file=library('preview')/'Battles/Mega/index.html'
    if args.check:assert file.read_bytes()==output, 'Run tools/mega_gallery.py to rebuild the field guide.'
    else:file.write_bytes(output)
    print(len(rows),'pairs,',sum(4 if 'inspect' in r else 2 for r in rows),
          'cartridge renders,',len(output),'bytes')
if __name__=='__main__':main()
