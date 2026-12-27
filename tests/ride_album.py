"""Publish a self-contained folder of original VI shots and an offline index."""
import argparse
import csv
from collections import defaultdict
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct
import zipfile


def organize(roster, frames, dest):
    with roster.open(encoding='utf8') as f:
        data=list(csv.DictReader(f,delimiter='\t'))
    with (frames/'views.csv').open(encoding='utf8') as f:
        photos=defaultdict(dict)
        for r in csv.DictReader(f):
            key=(r['move'],r['id'])
            assert r['view'] not in photos[key],(key,r['view'])
            photos[key][r['view']]=r
    assert len(photos)==len(data)
    records=[]
    for r in data:
        move=r['move']
        name=r['name']
        i=int(r['id'])
        via=int(r['via'])
        key=(move,r['id'])
        group=photos.pop(key)
        assert sorted(group)==['1','2','3'],key
        rig=group['1']['rig']
        assert all(int(pic['via'])==via and pic['rig']==rig for pic in group.values())
        file=re.sub(r'[^0-9A-Za-z]+','-',name).strip('-')
        images=[]
        (dest/move).mkdir(exist_ok=True,parents=True)
        unique=set()
        for view,pic in sorted(group.items()):
            source=frames/pic['image']
            target=Path(move)/f'{i:03d}-{file}-{view}.png'
            buf=source.read_bytes()
            assert buf.startswith(b'\x89PNG\r\n\x1a\n')
            assert struct.unpack('>II',buf[16:24])==(320,240),source
            unique.add(hashlib.sha256(buf).digest())
            shutil.copyfile(source,dest/target)
            images.append(target.as_posix())
        assert len(unique)==3,key
        entry={'move':move,'id':i,'name':name,'rig':rig,'source':{
            1:'HM',2:'Level up',3:'HM or level up',4:'Field only',
            8:'Evolution',16:'Sketch'}[via],
            'previous':r['from'],'mega':int(r['mega']),'shots':images}
        records.append(entry)
    assert not photos
    return records


def publish(records,dest,archive):
    template=Path(__file__).with_suffix('.html').read_text(encoding='utf8')
    text=json.dumps(records,ensure_ascii=False,separators=(',',':')).replace('<',r'\u003c')
    (dest/'index.html').write_text(template.replace('/*RECORDS*/[]',text),encoding='utf8')
    with (dest/'Rides.csv').open('w',encoding='utf-8-sig',newline='') as f:
        table=csv.writer(f)
        table.writerow(['Move','IslandWalker ID','Species or form','Ride','Access','Learn before evolving',
                        'Mega','View 1','View 2','View 3'])
        for r in records:
            table.writerow([r[k] for k in ('move','id','name','rig','source','previous')]+
                           ['Yes' if r['mega'] else 'No']+r['shots'])
    if archive:
        out=dest.with_suffix('.zip')
        with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_STORED) as z:
            for fn in ['index.html','Rides.csv']+[p for r in records for p in r['shots']]:
                z.write(dest/fn,fn)
        with zipfile.ZipFile(out) as z:
            assert len(z.namelist())==2+3*len(records) and not z.testzip()
    print(len(records),'rides across',len(set(r['id'] for r in records)),
          'species and form IDs,',3*len(records),'screenshots in',dest)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('roster',type=Path)
    parser.add_argument('frames',type=Path)
    parser.add_argument('dest',type=Path)
    parser.add_argument('--zip',action='store_true')
    args=parser.parse_args()
    publish(organize(args.roster,args.frames,args.dest),args.dest,args.zip)
