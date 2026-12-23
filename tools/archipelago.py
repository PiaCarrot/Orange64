"""Regenerate the travel and interaction data for the islands north of Route 49.

Pass an IslandWalker source directory. The map constants, movement quadrant
tables, block files, door indices and item IDs are read together. The game
selects one district at a time and paints its surfaces in the same field grid
used by the Valencia scene. The authoring copy of a map is never a screenshot.
"""
import argparse
import re
import json
from pathlib import Path
from collections import namedtuple, Counter

ROOT = Path(__file__).resolve().parents[1]
Region = namedtuple('Region','key bank name left top')
# Original connections use 32px blocks. In the N64 field those span four units.
# Route 51 sits seven blocks south of Route 50's top. The two return paths
# to Route 49 North each preserve their own offset in the source.
REGIONS = (
    Region('TANGELO', 1, 'TangeloIsland',32,116),
    Region('ROUTE50', 1, 'Route50',68,8),
    Region('ROUTE51', 1, 'Route51',112,36),
    Region('JUNGLE', 2, 'TangeloJungle',76,64),
    Region('ROUTE52', 3, 'Route52',96,76),
    Region('MIKAN', 3, 'MikanIsland',96,8),
    Region('RANCH', 3, 'MikanRanch',56,28),
    Region('THICKET', 4, 'MikanThicket',84,76),
    Region('ALTERING_CAVE',5,'AlteringCave',84,80),
)
BASE = (Region('VALENCIA',0,'ValenciaIsland',132,120),
        Region('ROUTE',0,'Route49',52,112),Region('NORTH',0,'Route49North',48,0))
AREAS = (*BASE,*REGIONS)
FLOOR = dict(WALL='#', HEADBUTT_TREE='W', GRASS_FLOOR='.', TALL_GRASS='g',
             FLOOR='=', SAND=':', WATER='~', PUDDLE=',', WHIRLPOOL='w',
             HOP_RIGHT='>', HOP_DOWN='v', HOP_DOWN_RIGHT='v', CUT_TREE='c',
             ROCK='o', UP_WALL='^', DOOR='D', CAVE='D', HOT_WATER='h',
             CAVE_FLOOR='a', POND_WATER='p', WARP_CARPET_LEFT='L',
             WARP_CARPET_RIGHT='R', WARP_CARPET_DOWN='S', WARP_CARPET_UP='U')

def statements(d,file):
    for line in (d/file).read_text(encoding='utf-8-sig').splitlines():
        yield line.split(';',1)[0].strip()

def commands(d,file,macro):
    for line in statements(d,file):
        if line.split()[:1]==[macro]:
            yield [v.strip() for v in line[len(macro):].strip().split(',')]

def manifest(d):
    group=0
    ids={}
    for row in statements(d,'constants/map_constants.asm'):
        if row.startswith('newgroup '):
            group+=1; slot=0
        if row.split()[:1]==['map_const']:
            slot+=1
            name,w,h=(s.strip() for s in row.split(maxsplit=1)[1].split(','))
            ids[name]=group*256+slot,int(w),int(h)
    table={}
    for name,*rest in commands(d,'data/maps/maps.asm','map'):
        key=next((k for k in ids if k.replace('_','').lower()==name.lower()),None)
        if key is not None: table[name]=(key,re.sub(r'^TILESET_','',rest[0]).lower())
    return ids,table

class Layout:
    def __init__(self,d,r,ids,table):
        self.r=r
        self.key,self.tileset=table[r.name]
        self.id,self.w,self.h=ids[self.key]
        self.data=(d/f'maps/{r.name}.ablk').read_bytes()
        assert len(self.data)==self.w*self.h,(self.key,len(self.data),self.w*self.h)
        self.rules=list(commands(d,f'data/tilesets/{self.tileset}_collision.asm','tilecoll'))
        assert len(self.rules)>max(self.data)
        self.floor=[]
        for z in range(2*self.h):
            cells=''
            for x in range(2*self.w):
                b=self.block(x,z)
                t=FLOOR[self.rules[b][(z%2)*2+x%2]]
                cells+=t
            self.floor.append(cells)
        self.warps=[]; self.events=[]
        for x,y,target,number in commands(d,f'maps/{r.name}.asm','warp_event'):
            self.warps.append((int(x),int(y),ids[target][0],int(number)))
        for kind in 'object_event','bg_event','coord_event':
            for i,args in enumerate(commands(d,f'maps/{r.name}.asm',kind)):
                self.events.append((kind,i+1,int(args[0]),int(args[1]),args[2:]))
    def block(self,x,z):
        return self.data[(z//2)*self.w+x//2]
    def draw(self):
        print(self.r.name, hex(self.id), self.w*2,self.h*2)
        print('   '+''.join(str(i%10) for i in range(self.w*2)))
        for z,line in enumerate(self.floor):
            chars=list(line)
            for k,n,x,y,args in self.events:
                if y!=z or x>=len(line) or x<0:continue
                if k=='object_event':chars[x]='+' if args[0]=='SPRITE_POKE_BALL' else '*' if args[0]=='SPRITE_BERRY_TREE' else 'N'
                if k=='bg_event':chars[x]='?' if 'ITEM' in args[0] or 'DIG' in args[0] else '!'
            for x,y,key,index in self.warps:
                if z==y:chars[x]='@'
            print(f'{z:2} '+''.join(chars).replace('W','%'))

# In each entry, the indicated tiles of a paired door share a single
# structure. Each half still returns to its own indexed warp.
HOUSES = {
    'TANGELO': {1:'CAVE',2:'BEACH',3:'BEACH',4:'HOME',5:'HOME',6:'CENTER',7:'MART'},
    'ROUTE51': {1:'EW_GATE'},
    'JUNGLE': {1:'EW_GATE',3:'TRAD',4:'NS_GATE'},
    'ROUTE52': {1:'NS_GATE',3:'CENTER'},
    'MIKAN': {1:'CENTER',2:'MART',3:'TRAD',4:'BERRY',7:'GYM',9:'TRAD',10:'EW_GATE'},
    'RANCH': {1:'BARN',3:'HOME'},
    'THICKET': {3:'TRAD',4:'CISSY'},
}
SIZES = {'BEACH':(6,4,2), 'HOME':(6,5,2), 'TRAD':(6,5,2),'BERRY':(6,5,2),
         'CENTER':(7,6,2),'MART':(7,6,2),'GYM':(10,6,5),'CISSY':(7,6,2),
         'EW_GATE':(8,6,4),'NS_GATE':(8,6,4),'BARN':(7,6,4),'CAVE':(7,4,3)}

def building(m,index,style):
    x,z,*_=m.warps[index-1]
    side=m.floor[z][x]
    w,h,e=SIZES[style]
    if style=='EW_GATE' or style=='BARN':
        assert side in 'LR'
        u=x*2+(-w if side=='L' else 2)
        v=z*2+2-e
    else:
        u=2*x+(2 if style in ('GYM','NS_GATE') else 1)-e
        v=2*z+(2 if side=='S' else -h)
    return f'    {{{m.r.left+u},{m.r.top+v},{w},{h},{e},{style}_STYLE}},'

ROLES = {
    'YOUNGSTER':('YOUNGSTER','Youngster'), 'LASS':('LASS','Lass'),
    'COOLTRAINER_F':('LASS','Trainer'), 'COOLTRAINER_M':('TRAVELER','Ball Guy'),
    'SWIMMER_GIRL':('LASS','Swimmer'), 'WALKING_SWIMMER_GIRL':('LASS','Swimmer'),
    'SWIMMER_GUY':('FISHER','Swimmer'), 'BUG_MANIAC':('YOUNGSTER','Bug Catcher'),
    'POKEFAN_M':('FISHER','Hiker'), 'KIMONO_GIRL':('LASS','Kimono Girl'),
    'BEAUTY':('MOM','Beauty'), 'TRACEY':('TRAVELER','Tracey'),
    'CLERK':('AIDE','Berry Seller'), 'ROCKET':('FISHER','Rocket Grunt'),
    'BLACK_BELT':('FISHER','Black Belt'), 'GRANNY':('MOM','Granny'),
    'RIVAL':('CROSS','Cross'), 'SIGHTSEER':('LASS','Bug Catcher'),
    'OFFICER_F':('AIDE','Officer'),
}
FRUIT_RE=re.compile(r'dw\s+([A-Z_]+)\s*;\s*(FRUITTREE_\w+)')
def rewards(d):
    trees={k:v for v,k in FRUIT_RE.findall((d/'data/items/fruit_trees.asm').read_text())}
    result={}
    for r in REGIONS:
        label=''
        for line in statements(d,f'maps/{r.name}.asm'):
            if line.endswith(':'):label=line.split(':')[0]
            cols=line.replace(',',' ').split()
            if len(cols)>1 and cols[0] in ('fruittree','itemball','hiddenitem','digspot'):
                result[r.key,label]=trees[cols[1]] if cols[0]=='fruittree' else cols[1]
    return result

def names():
    data=(ROOT/'src/bag_data.inc').read_text(encoding='utf8')
    return {k:n for n,k in re.findall(r'\{"(.+?)", ITEM_NOTE\(.*?\) BAG_(\w+),',data)}

def cstr(s):
    return json.dumps(s,ensure_ascii=False)

def actor(m,index,role):
    if role=='TANGELO_JUNGLE_SCENE':
        return ('CREATURE','ROCKRUFF','Rockruff') if index==8 else ('CREATURE','CATERPIE','Caterpie')
    if role=='MARILL_WALK': return 'CREATURE','MARILL','Marill'
    if role=='SURF':return 'CREATURE','LAPRAS','Lapras'
    if role=='MON_ICON':
        mon='Miltank' if index<4 else 'Tauros'
        return 'CREATURE',mon.upper(),mon.capitalize()
    if role=='SHADOW':return 'DEPTH','0','Rippling water'
    if role=='ROCK':return 'SMASH','0','Cracked rock'
    if m.r.key=='RANCH' and index==5:return 'LOCAL','TRAVELER','Rancher'
    a,b=ROLES[role]
    return 'LOCAL',a,b

def spots(m,items,catalogue):
    r=m.r
    for k,n,x,z,args in m.events:
        if k=='coord_event':continue
        if k=='object_event':
            role=re.sub(r'^SPRITE_','',args[0])
            if r.key=='RANCH' and n>6:continue
            label=args[9]
            kind={'POKE_BALL':'ITEM','BERRY_TREE':'BERRY','SHELL':'SHELL'}.get(role)
        else:
            label=args[1]
            kind='SIGN' if args[0]=='BGEVENT_READ' else 'DIG'
        value='0'; line1=line2=''
        if not kind:
            kind,key,title=actor(m,n,role)
            value={'LOCAL':'ACT_','CREATURE':'BD_'}.get(kind,'')+key
        elif kind=='SIGN':
            title='Map sign'
        elif kind=='SHELL':
            title='Mysterious Shell'; line1='You found a mysterious shell!';line2='It went into the Shell Box.'
        else:
            key=items[r.key,label]
            value='BAG_'+key;title=catalogue[key]
            line1={'ITEM':'You picked up an item!','DIG':'You found a hidden item!','BERRY':'You picked a berry!'}[kind]
            line2=title
            if kind=='DIG' and args[0]=='BGEVENT_DIG_SPOT':
                kind='BURIED'
                line1='You dug up an item!'
        yield (x,z,kind,title,line1,line2,value,n)
    for i,(x,z,*_) in enumerate(m.warps,1):
        yield (x,z,'DOOR','Entrance','','','0',i)
    for z,row in enumerate(m.floor):
        for x,t in enumerate(row):
            if t=='c':yield(x,z,'TREE','Cut','You cut a path through the','trees!','0',0)
            if t=='w':yield(x,z,'WHIRLPOOL','Whirlpool','The whirlpool subsided!','','0',0)

def rows(data,n=16):
    return ['    '+','.join(f'0x{v:02x}' for v in data[i:i+n])+',' for i in range(0,len(data),n)]

def generate(d):
    ids,table=manifest(d)
    layouts=[Layout(d,r,ids,table) for r in AREAS]
    out=['// Generated by tools/archipelago.py from IslandWalker block, event and warp data.']
    keys={}
    for m in layouts[3:]:
        key=m.tileset
        t=keys.setdefault(key,{})
        for value in sorted(set(m.data)):
            t[value]=''.join(FLOOR[v] for v in m.rules[value])
    for i,(key,lookup) in enumerate(keys.items()):
        out.append(f'static const char quadrants_{i}[256][4]={{')
        out.extend(f'    [0x{b:02x}]={{'+','.join(map(repr,q))+'},' for b,q in sorted(lookup.items()))
        out.append('};')
    for m in layouts[3:]:
        tag=m.r.key.lower()
        out.append(f'static const uint8_t blocks_{tag}[]={{')
        out.extend(rows(m.data,m.w));out.append('};')
        if m.warps:
            out.append(f'static const ShoreWarp exits_{tag}[]={{')
            for x,z,key,index in m.warps:
                out.append(f'    {{0x{key:04x},{x},{z},{index},\'{m.floor[z][x]}\'}},')
            out.append('};')
    out.append('const ShoreArea shores[AREAS]={')
    for m in layouts:
        r=m.r;tag=r.key.lower()
        data='NULL,NULL' if not r.bank else f'blocks_{tag},quadrants_{list(keys).index(m.tileset)}'
        gates='exits_'+tag if m.warps and r.bank else 'NULL'
        out.append(f'    [{r.key}]={{0x{m.id:04x},{r.bank},{r.left},{r.top},{4*m.w},{4*m.h},{len(m.warps) if r.bank else 0},{data},{gates}}},')
    out.append('};')
    items=rewards(d);catalogue=names()
    summary=[];mask=[]
    for bank in range(1,6):
        group=[m for m in layouts if m.r.bank==bank]
        homes=[];points=[];data=[];berry=rock=0
        for m in group:
            for index,style in HOUSES.get(m.r.key,{}).items():
                homes.append(building(m,index,style))
            for x,z,k,s,v,w,key,i in spots(m,items,catalogue):
                n=len(points)
                if k=='BERRY':berry|=1<<n
                if k=='SMASH':rock|=1<<n
                u=m.r.left+2*x+1
                t=m.r.top+2*z+1
                # Favour the left half of Tracey's original two-unit tile.
                # Keep the approach to Lapras visible past his shoulder.
                if m.r.key=='TANGELO' and k=='LOCAL' and i==9:u-=1
                points.append(f'    {{{u},{t},{k},{cstr(s)},{cstr(v)},{cstr(w)}}},')
                data.append(f'    {{{key},{m.r.key},{i}}},')
        assert len(homes)<=16 and len(points)<=64,(len(homes),len(points))
        if homes:out+=[f'static const Building coast_homes_{bank}[]={{',*homes,'};']
        out+=[f'static const Spot coast_spots_{bank}[]={{',*points,'};',
              f'static const ShoreEvent coast_events_{bank}[]={{',*data,'};']
        buildings=f'coast_homes_{bank}' if homes else 'NULL'
        summary.append(f'    [{bank}]={{{buildings},{len(homes)},coast_spots_{bank},{len(points)},coast_events_{bank},UINT64_C({berry}),UINT64_C({rock})}},')
    out+=['static const ShoreBank shore_banks[DISTRICTS]={',
          '    [DIST_VALENCIA]={island_homes,BUILDING_COUNT,island_spots,sizeof(island_spots)/sizeof(*island_spots),NULL,UINT64_C(15)<<19,0},',
          *summary,'};']
    return '\n'.join(out)+'\n'

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('source',nargs='?',type=Path,default=Path.home()/'IslandWalker')
    ap.add_argument('--map',choices=[r.key for r in AREAS])
    ap.add_argument('--check',action='store_true')
    opt=ap.parse_args()
    if opt.map:
        Layout(opt.source,next(r for r in AREAS if r.key==opt.map),*manifest(opt.source)).draw()
    else:
        text=generate(opt.source)
        path=ROOT/'src/shore_data.inc'
        if opt.check:
            assert text==path.read_text(encoding='utf8')
        else:
            path.write_bytes(text.encode('utf8'))
        print('Verified',len(REGIONS),'additional fields with original tiles, warps and event IDs')
