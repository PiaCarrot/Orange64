"""Regenerate the travel and interaction data for the islands north of Route 49.

Pass an IslandWalker source directory. The map constants, movement quadrant
tables, block files, door indices and item IDs are read together. The game
selects one district at a time and paints its surfaces in the same field grid
used by the Valencia scene. The authoring copy of a map is never a screenshot.
"""
import argparse
from world import eastern_maps
from world import kinnow
import re
import json
from pathlib import Path
from collections import namedtuple, Counter
from itertools import zip_longest
from world.field_regions import REGIONS as SURVEYS
from map_editor.shore_archive import MAX_AREAS, survey_ids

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
    Region('ROUTE53',6,'Route53',32,76),
    Region('ROUTE54',6,'Route54',112,8),
    Region('MANDARIN',7,'MandarinNorth',64,104),
    Region('ROUTE68_SOUTH',7,'Route68South',68,64),
    Region('MILLSWEET',7,'MillsweetCamp',76,24),
    Region('SUNBURST',6,'SunburstIsland',76,112),
    Region('CRYSTAL_1F',8,'CrystalCave1F',8,8),
    Region('CRYSTAL_B1F',8,'CrystalCaveB1F',144,8),
    Region('CRYSTAL_GATE',8,'CrystalCaveGate',96,84),
    Region('CRYSTAL_B2F',8,'CrystalCaveB2F',16,148),
    Region('CRYSTAL_TREASURE',8,'CrystalCaveB2FTreasureRoom',164,156),
    Region('ROUTE55',9,'Route55',20,68),
    Region('ROUTE55_COVE',9,'Route55Cove',20,28),
    Region('PINKAN',9,'PinkanIsland',124,100),
    Region('ROUTE56_WEST',10,'Route56West',12,68),
    Region('FUKUHARA',10,'FukuharaNo4',92,68),
    Region('ROUTE56_EAST',11,'Route56East',32,104),
    Region('KINNOW',11,'KinnowIsland',112,32),
    Region('ROUTE57',12,'Route57',88,84),
    Region('OVALE',12,'UnnamedIsland1',88,36),
    Region('GRAPEFRUITS',13,'SevenGrapefruits',32,64),
    Region('ROUTE58',14,'Route58',24,88),
    Region('ROUTE58_EAST',14,'Route58East',76,88),
    Region('NAVEL',14,'NavelIsland',128,56),
    Region('ROUTE59',15,'Route59',92,44),
    Region('MORO',15,'MoroIsland',68,116),
    Region('FUKUHARA_1F',16,'FukuharaNo41F',8,8),
    Region('FUKUHARA_TUNNEL',16,'Fukuhara1FTunnel',88,8),
    Region('FUKUHARA_2F',16,'FukuharaF2',152,8),
    Region('FUKUHARA_B1F',16,'FukuharaNo4BF1',8,64),
    Region('FUKUHARA_B2F',16,'FukuharaNo4BF2',104,64),
    Region('FUKUHARA_B3F',16,'FukuharaNo4BF3',8,160),
    Region('FUKUHARA_PAST',17,'FukuharaNo4Past',32,40),
    Region('FUKUHARA_2F_PAST',17,'Fukuhara2FPast',116,40),
    Region('NAVEL_1F',18,'MtNavel1F',12,24),
    Region('NAVEL_2F',18,'MtNavel2F',88,24),
    Region('NAVEL_B1F',18,'MtNavelB1F',48,120),
    Region('NAVEL_GYM',19,'NavelGym',64,64),
)
BASE = (Region('VALENCIA',0,'ValenciaIsland',132,120),
        Region('ROUTE',0,'Route49',52,112),Region('NORTH',0,'Route49North',48,0))
AREAS = (*BASE,*REGIONS)
FLOOR = dict(ROCK_CLIMB='r', CLIMB='C', SNOW='s', PIT='u', ICE='I', EXIT='D',
             WALL='#', HEADBUTT_TREE='W', GRASS_FLOOR='.', TALL_GRASS='g',
             FLOOR='=', SAND=':', WATER='~', PUDDLE=',', WHIRLPOOL='w',
             HOP_RIGHT='>', HOP_DOWN='v', HOP_DOWN_RIGHT=']', CUT_TREE='c',
             WATERFALL='F', DOWN_WALL='d', LADDER='l', DIVE_DOWN='i', DIVE_UP='j',
             HOP_DOWN_LEFT='[', RAIL='t', HRAIL='T', RAIL_HOP='V',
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
        if r.key=='KINNOW':
            kinnow.layout(self,ids)
        else:
            self.data=(d/f'maps/{r.name}.ablk').read_bytes()
            self.rules=list(commands(d,f'data/tilesets/{self.tileset}_collision.asm','tilecoll'))
            assert len(self.rules)>max(self.data)
        assert len(self.data)==self.w*self.h,(self.key,len(self.data),self.w*self.h)
        self.floor=[]
        for z in range(2*self.h):
            cells=''
            for x in range(2*self.w):
                b=self.block(x,z)
                t=FLOOR[self.rules[b][(z%2)*2+x%2]]
                cells+=t
            self.floor.append(cells)
        if r.key=='KINNOW':return
        self.warps=[]; self.events=[]
        for x,y,target,number in commands(d,f'maps/{r.name}.asm','warp_event'):
            if r.key=='ROUTE56_EAST' and (int(x),int(y))==(12,14):
                continue
            self.warps.append((int(x),int(y),ids[target][0],eastern_maps.destination(target,int(number))))
        for kind in 'object_event','bg_event','coord_event':
            for i,args in enumerate(commands(d,f'maps/{r.name}.asm',kind)):
                # Keep the one-based object numbers of the remaining scripts.
                if r.key=='ROUTE56_EAST' and (i==0 or kind=='coord_event'):continue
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
    'ROUTE53': {1:'EW_GATE'},
    'MANDARIN': {1:'ABANDONED',2:'MANDARIN_HOME',3:'MANDARIN_HOME',4:'MANDARIN_HOME',5:'CENTER',6:'MART',7:'RADIO'},
    'MILLSWEET': {1:'FISH_LAB',2:'LODGE'},
    'SUNBURST': {1:'CENTER',2:'GLASS',3:'GLASS',4:'GLASS',5:'CAVE',6:'CAVE',7:'CURIO',8:'BEACH'},
    'ROUTE55': {1:'CAVE',2:'LODGE'},
    'PINKAN': {1:'RANGER'},
    'FUKUHARA': {1:'CAVE',2:'CENTER',3:'CAVE',4:'CAVE'},
    'ROUTE56_EAST': {1:'CAVE',4:'NS_GATE'},
    'ROUTE57': {1:'EW_GATE'},
    'ROUTE58_EAST': {1:'EW_GATE',3:'LODGE'},
    'NAVEL': {1:'LODGE',2:'LODGE',5:'HOME',6:'CAVE',7:'CAVE',8:'GYM',10:'CENTER',11:'MART'},
    'MORO': {1:'NS_GATE'},
    'FUKUHARA_PAST': {1:'CAVE'},
}
SIZES = {'BEACH':(6,4,2), 'HOME':(6,5,2), 'TRAD':(6,5,2),'BERRY':(6,5,2),
         'CENTER':(7,6,2),'MART':(7,6,2),'GYM':(10,6,5),'CISSY':(7,6,2),
         'EW_GATE':(8,6,4),'NS_GATE':(8,6,4),'BARN':(7,6,4),'CAVE':(7,4,3),
         'RADIO':(12,8,6),'ABANDONED':(7,6,2),'FISH_LAB':(9,6,2),'LODGE':(7,6,3),
         'GLASS':(7,6,2),'CURIO':(9,6,4),'RANGER':(7,6,3),'MANDARIN_HOME':(6,5,2)}

def building(m,index,style):
    x,z,*_=m.warps[index-1]
    side=m.floor[z][x]
    w,h,e=SIZES[style]
    if style=='EW_GATE' or style=='BARN':
        assert side in 'LR'
        u=x*2+(-w if side=='L' else 2)
        v=z*2+2-e
    else:
        u=2*x+(2 if style in ('GYM','NS_GATE','RADIO') else 1)-e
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
    'OFFICER_F':('AIDE','Officer Jenny'), 'OFFICER':('AIDE','Officer'),
    'LOOKER':('TRAVELER','Looker'), 'FISHER':('FISHER','Fisher'), 'SUPER_NERD':('AIDE','Trainer'),
    'SCIENTIST':('AIDE','Scientist'), 'POKEFAN_F':('MOM','Granny'), 'TEACHER':('MOM','Teacher'),
    'BROCK':('TRAVELER','Brock'), 'MATEO':('TRAVELER','Mateo'), 'YELLOW':('LASS','Yellow'),
    'LORELEI':('PRIMA','Prima'), 'SAILOR':('FISHER','Sailor'),
    'DIVER_MALE_SWIM':('FISHER','Diver'), 'BOARDER':('YOUNGSTER','Boarder'),
    'DANNY':('TRAVELER','Danny'), 'LASS_NAVEL':('LASS','Lass'),
    'TWIN':('LASS','Twin'), 'GYM_GUIDE':('AIDE','Gym Guide'),
    'BUG_CATCHER':('YOUNGSTER','Bug Catcher'),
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
            elif cols[:1]==['shelldigspot']:
                # Unlike digspot this is a READ script with an event flag,
                # not a sign or a hidden item carrying the Shell Box.
                result[r.key,label]='shelldigspot'
    return result

def names():
    data=(ROOT/'src/bag_data.inc').read_text(encoding='utf8')
    return {k:n for n,k in re.findall(r'\{"(.+?)", ITEM_NOTE\(.*?\) BAG_(\w+),',data)}

def cstr(s):
    return json.dumps(s,ensure_ascii=False)

def shadow_path(m,index,args):
    # The source object can wander anywhere clear inside its rectangle.
    # Use the largest centered clear lane so rendering and contact can
    # follow the same smooth path without a runtime obstacle search.
    shadows=[(n,x,z) for k,n,x,z,a in m.events if k=='object_event' and a[0]=='SPRITE_SHADOW']
    slot=next(j for j,(n,x,z) in enumerate(shadows) if n==index)
    _,x,z=shadows[slot]
    assert len(shadows)<=2 and args[7]=='OBJECTTYPE_CONTACT'
    assert args[1] in ('SPRITEMOVEDATA_WANDER','SPRITEMOVEDATA_SWIM_WANDER')
    sky=args[1]=='SPRITEMOVEDATA_WANDER'
    kind='SHADOW_SKY' if sky else 'SHADOW_DEPTHS'
    allowed='=.g:' if sky else '~i'
    def clear(w,h):
        return all(0<=v<len(m.floor) and 0<=u<len(m.floor[v]) and m.floor[v][u] in allowed
                   for v in range(z-h,z+h+1) for u in range(x-w,x+w+1))
    _,dx,dz=max(((2*w+1)*(2*h+1),w,h) for w in range(int(args[2])+1)
                for h in range(int(args[3])+1) if clear(w,h))
    assert 0<max(dx,dz)<16
    return 'DEPTH',f'SHADOW_PATH({kind},{slot},{dx},{dz})','Winged shadow' if sky else 'Rippling water'

def actor(m,index,role,args):
    if role=='TANGELO_JUNGLE_SCENE':
        return ('CREATURE','ROCKRUFF','Rockruff') if index==8 else ('CREATURE','CATERPIE','Caterpie')
    if role=='MARILL_WALK': return 'CREATURE','MARILL','Marill'
    if role=='SURF':return 'CREATURE','LAPRAS','Lapras'
    if role=='BOULDER':return 'BOULDER','0','Boulder'
    if role=='BIG_ONIX':
        if m.r.key=='SUNBURST':return 'MONUMENT','0','Onix Rock'
        return 'CREATURE','ONIX_CRYSTAL','Crystal Onix'
    if role=='BIG_SNORLAX':return 'CREATURE','SNORLAX','Snorlax'
    if role=='SIGHTSEER' and m.r.bank>=10:return 'LOCAL','LASS','Sightseer'
    if role=='COOLTRAINER_M' and m.r.bank>=10:return 'LOCAL','TRAVELER','Ace Trainer'
    if role=='MON_ICON':
        if re.fullmatch('[A-Z_]+',args[3]):
            return 'CREATURE',args[3],args[3].title()
        mon='Miltank' if index<4 else 'Tauros'
        return 'CREATURE',mon.upper(),mon.capitalize()
    if role=='SHADOW':return shadow_path(m,index,args)
    if role=='ROCK':return 'SMASH','0','Cracked rock'
    if m.r.key=='RANCH' and index==5:return 'LOCAL','TRAVELER','Rancher'
    a,b=ROLES[role]
    return 'LOCAL',a,b

def spots(m,items,catalogue):
    r=m.r
    for k,n,x,z,args in m.events:
        if k=='coord_event':continue
        # Paired switches and the six pieces of the cable car form a
        # single moving model and ten interactive mechanisms in the Gym.
        if r.key=='NAVEL_GYM' and (k!='object_event' or n>7):continue
        if k=='object_event':
            role=re.sub(r'^SPRITE_','',args[0])
            if r.key=='RANCH' and n>6:continue
            label=args[9]
            kind={'POKE_BALL':'ITEM','BERRY_TREE':'BERRY','SHELL':'SHELL'}.get(role)
        else:
            label=args[1]
            kind='SIGN' if args[0]=='BGEVENT_READ' else 'DIG'
            if items.get((r.key,label))=='shelldigspot':kind='SHELL'
        value='0'; line1=line2=''
        if not kind:
            kind,key,title=actor(m,n,role,args)
            value={'LOCAL':'ACT_','CREATURE':'BD_'}.get(kind,'')+key
        elif kind=='SIGN':
            title='Map sign'
        elif kind=='SHELL':
            if k=='bg_event':value='SHELL_DIG'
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
    if r.key=='KINNOW':yield from kinnow.locals_at_port()
    for i,(x,z,*_) in enumerate(m.warps,1):
        # Keep the original warp numbers for returning interiors, but let
        # the two ends of the bamboo walk meet as an open field seam.
        if (m.r.key=='MIKAN' and i in (5,6)) or (m.r.key=='THICKET' and i in (1,2)):
            continue
        # The last three entries on 1F are fall targets only, not
        # doors back up through the ceiling. Pits on 2F are step events.
        if (m.r.key=='NAVEL_1F' and i>=5) or (m.r.key=='NAVEL_2F' and i>=3):
            continue
        yield (x,z,'DOOR','Entrance','','','0',i)
    for z,row in enumerate(m.floor):
        for x,t in enumerate(row):
            if t=='c':yield(x,z,'TREE','Cut','You cut a path through the','trees!','0',0)
            if t=='w':yield(x,z,'WHIRLPOOL','Whirlpool','The whirlpool subsided!','','0',0)

def rows(data,n=16):
    return ['    '+','.join(f'0x{v:02x}' for v in data[i:i+n])+',' for i in range(0,len(data),n)]

def validate_layouts(layouts,world,surveys):
    """Reject ambiguous rectangles or mismatched IDs before emitting shore_data.inc."""
    def enum(first,end):
        match=re.search(r'enum\s*\{\s*('+first+r'\b[^}]+),\s*'+end+r'\s*\}',world)
        if not match:
            raise ValueError(f'Cannot find {end} in src/world.h')
        return [key.strip() for key in match[1].split(',')]

    surveys=survey_ids(surveys)
    districts=enum('DIST_VALENCIA','DISTRICTS')
    keys=enum('VALENCIA','AREAS')
    if len(districts)!=len(surveys):
        raise ValueError(f'src/world.h names {len(districts)} districts but tools/world/field_regions.py lists {len(surveys)}')
    if len(keys)>MAX_AREAS:
        raise ValueError(f'{len(keys)} areas exceed {MAX_AREAS} field IDs reserved before Fly destinations')
    source=[m.r.key for m in layouts]
    source.insert(len(BASE),'HANGAR') # Procedural field with no source block grid.
    for i,(key,actual) in enumerate(zip_longest(keys,source)):
        if key!=actual:
            raise ValueError(f'Area {i} differs between src/world.h ({key}) and archipelago.py ({actual})')
    taken={}
    groups=[[] for _ in districts]
    for m in layouts:
        r=m.r
        if not 0<=r.bank<len(groups) or (r.bank==0)!=(r in BASE):
            raise ValueError(f'{r.key} references invalid district {r.bank}')
        if not 1<=m.id<=65535:
            raise ValueError(f'{r.key} has invalid source map ID {m.id:#06x}')
        if m.id in taken:
            raise ValueError(f'{r.key} and {taken[m.id]} share source map ID {m.id:#06x}')
        taken[m.id]=r.key
        # Four field units per block, matching the grid in src/world.h.
        x,z,w,h=r.left,r.top,4*m.w,4*m.h
        if min(x,z)<0 or (x|z)&3 or min(w,h)<=0 or x+w>228 or z+h>216:
            raise ValueError(f'{r.key} rectangle ({x}, {z}, {w}, {h}) must fit the 228x216 grid on four-unit boundaries')
        for key,u,v,right,bottom in groups[r.bank]:
            if x<right and x+w>u and z<bottom and z+h>v:
                raise ValueError(f'District {r.bank} maps {key} and {r.key} overlap at ({max(x,u)}, {max(z,v)})')
        if not groups[r.bank] and keys.index(r.key)!=surveys[r.bank]:
            raise ValueError(f'{districts[r.bank]} starts at {r.key} (area {keys.index(r.key)}) '
                             f'but tools/world/field_regions.py selects {surveys[r.bank]}')
        groups[r.bank].append((r.key,x,z,x+w,z+h))
        if not r.bank:continue # The home region owns its original door tables.
        if len(m.warps)>255:
            raise ValueError(f'{r.key} has {len(m.warps)} exits (limit 255)')
        for i,(u,v,target,index) in enumerate(m.warps,1):
            if not (0<=u<2*m.w and 0<=v<2*m.h and 1<=target<=65535 and 1<=index<=255):
                raise ValueError(f'{r.key} warp {i} has invalid position ({u}, {v}) or target {target:#06x} door {index}')
    for bank,group in enumerate(groups):
        if not group:
            raise ValueError(f'{districts[bank]} has no imported maps')

def validate_bank(bank,homes,points):
    if homes>16 or points>64:
        raise ValueError(f'District {bank} has {homes} buildings (limit 16) and {points} events (limit 64)')

def generate(d):
    ids,table=manifest(d)
    layouts=[Layout(d,r,ids,table) for r in AREAS]
    validate_layouts(layouts,(ROOT/'src/world.h').read_text(encoding='utf8'),SURVEYS)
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
    for bank in range(1,1+max(r.bank for r in REGIONS)):
        group=[m for m in layouts if m.r.bank==bank]
        homes=[];points=[];data=[];berry=rock=0
        for m in group:
            for index,style in HOUSES.get(m.r.key,{}).items():
                homes.append(building(m,index,style))
            # A facade can be present before its interior has a working
            # warp. Its footprint remains the exact original wall tiles.
            if m.r.key=='GRAPEFRUITS':
                homes.append('    {84,100,8,6,3,LODGE_STYLE},')
            if m.r.key=='MORO':
                for x,z,w,h,e,style in ((12,0,18,11,9,'HALL'),(32,12,8,2,3,'FLAT'),
                        (24,20,7,6,3,'CENTER'),(32,20,7,6,3,'MART'),
                        (12,24,7,6,3,'HOME'),(24,36,7,6,3,'HOME'),(32,40,8,2,3,'FLAT')):
                    homes.append(f'    {{{m.r.left+x},{m.r.top+z},{w},{h},{e},{style}_STYLE}},')
            if m.r.key=='MANDARIN':
                # The mint-roofed storefront has no warp in the source.
                homes.append('    {104,128,8,8,-1,CLOSED_STYLE},')
            for x,z,k,s,v,w,key,i in spots(m,items,catalogue):
                if not (0<=i<=255 and 0<=x<2*m.w and 0<=z<2*m.h):
                    raise ValueError(f'{m.r.key} {k} event {i} at ({x}, {z}) needs a byte index and an in-map position')
                n=len(points)
                if k=='BERRY':berry|=1<<n
                if k=='SMASH':rock|=1<<n
                # The source marks the BF2 items as temporary. Move the
                # candy out of the sealed UP_WALL pocket onto its north rim.
                if m.r.key=='FUKUHARA_B2F' and k=='ITEM' and (x,z)==(17,25):z=19
                u=m.r.left+2*x+1
                t=m.r.top+2*z+1
                # Favour the left half of Tracey's original two-unit tile.
                # Keep the approach to Lapras visible past his shoulder.
                if m.r.key=='TANGELO' and k=='LOCAL' and i==9:u-=1
                points.append(f'    {{{u},{t},{k},{cstr(s)},{cstr(v)},{cstr(w)}}},')
                data.append(f'    {{{key},{m.r.key},{i}}},')
        validate_bank(bank,len(homes),len(points))
        if homes:out+=[f'static const Building coast_homes_{bank}[]={{',*homes,'};']
        out+=[f'static const Spot coast_spots_{bank}[]={{',*points,'};',
              f'static const ShoreEvent coast_events_{bank}[]={{',*data,'};']
        buildings=f'coast_homes_{bank}' if homes else 'NULL'
        summary.append(f'    [{bank}]={{{buildings},{len(homes)},coast_spots_{bank},{len(points)},coast_events_{bank},UINT64_C({berry}),UINT64_C({rock})}},')
    out+=['static const ShoreBank shore_banks[DISTRICTS]={',
          '    [DIST_VALENCIA]={island_homes,BUILDING_COUNT,island_spots,sizeof(island_spots)/sizeof(*island_spots),NULL,UINT64_C(15)<<19,0},',
          *summary,'};']
    # A dive keeps the launch district intact. These grids are small
    # enough to live alongside each other even when the tunnel is crossed.
    for key,base,dx,dz in (('route','Route55',0,0),('cave','CrystalCaveB2F',8,18),
                           ('west','Route56West',0,0),('grape','SevenGrapefruits',22,-2),
                           ('strait','Route58',18,4)):
        name='CrystalCaveUnderwater' if key=='cave' else base+'Underwater'
        surface=next(m for m in layouts if m.r.name==base)
        below=Layout(d,Region('D',0,name,0,0),ids,table)
        cells=list(below.floor)
        # Only real deep water can receive a Surf mount. Preserve the
        # wider light pools where the source also allows ascent.
        for j,line in enumerate(cells):
            for i,c in enumerate(line):
                if c=='j' and (not (0<=j+dz<2*surface.h and 0<=i+dx<2*surface.w)
                               or surface.floor[j+dz][i+dx] not in 'i~'):
                    cells[j]=cells[j][:i]+'='+cells[j][i+1:]
        out.append(f'static const char dive_{key}[{2*below.h}][{2*below.w+1}]={{')
        out.extend(f'    "{line}",' for line in cells)
        out.append('};')
    return '\n'.join(out)+'\n'

def cave_details(d):
    # A collision quadrant says only "solid". Its four 8px tiles distinguish
    # traversable ice's bumpers and crystal beds from the enclosing rock.
    def quadrants(tileset):
        path=d/'data/tilesets'
        t=(path/f'{tileset}_metatiles.bin').read_bytes()
        a=(path/f'{tileset}_attributes.bin').read_bytes()
        assert len(t)==len(a) and len(t)%16==0
        for i in range(len(t)//16):
            for q,o in enumerate((0,2,8,10)):
                idx=[16*i+o+j for j in (0,1,4,5)]
                yield i,q,tuple(t[j] for j in idx),tuple(a[j]&15 for j in idx)

    navel=bytearray(256)
    for b,q,t,a in quadrants('mt_navel_ice'):
        if set(a)=={10} and t[0]<0x50:navel[b]|=1<<q
        if set(a)&{5,13}:navel[b]|=16<<q
    amber=bytearray(256)
    for b,q,t,a in quadrants('cave_1'):
        if (a[0]&8) and t in ((0,1,16,17),(14,15,30,31)):
            amber[b]|=(1 if t[0]==0 else 16)<<q

    lines=['// Generated from the GBC tiles and palette attributes by tools/archipelago.py.',
           '// One bit per quadrant. Low = bumper, high = luminous ice.']
    for name,mask in [('ice_quadrants',navel),('basalt_quadrants',amber)]:
        if name=='basalt_quadrants':lines.append('// At Fukuhara the small rocks and the darker broken rock use bank 1.')
        lines.append(f'static const uint8_t {name}[256]={{')
        for i in range(0,256,16):
            lines.append('    '+','.join('0x%02x'%n for n in mask[i:i+16])+',')
        lines.append('};')

    tables=manifest(d)
    curtains=[]
    # The trapped objects are tiles inside a block, not events or items.
    # Their centers can be between four movement squares (Slowpoke), or
    # at the center of a single quadrant (the ball). One 8px tile = 1 unit.
    glass={'SLOW':(0x4c,0x4d,0x5c,0x5d),'BALL':(0x6c,0x6d,0x7c,0x7d)}
    tile_data=(d/'data/tilesets/mt_navel_ice_metatiles.bin').read_bytes()
    attr_data=(d/'data/tilesets/mt_navel_ice_attributes.bin').read_bytes()
    embedded={name:[] for name in glass}
    for r in REGIONS:
        if r.key!='NAVEL_1F':continue
        m=Layout(d,r,*tables)
        for z in range(0,len(m.floor),2):
            for x in range(0,len(m.floor[z]),2):
                start=m.block(x,z)*16
                for dz in range(3):
                    for dx in range(3):
                        indices=[start+dz*4+dx+s for s in (0,1,4,5)]
                        if not all(attr_data[i]&15==3 for i in indices):continue
                        sprite=tuple(tile_data[i] for i in indices)
                        for name,pattern in glass.items():
                            if sprite!=pattern:continue
                            assert all(m.floor[z+j//2][x+i//2]=='I'
                                       for j in (dz,dz+1) for i in (dx,dx+1))
                            embedded[name].append((r.left+x*2+dx+1,r.top+z*2+dz+1))
    lines.append('// Centers of the two objects beneath the ice on Mt. Navel 1F.')
    for name,coords in embedded.items():
        assert len(coords)==1,(name,coords)
        x,z=coords[0]
        lines.append(f'enum {{ {name}_X={x}, {name}_Z={z} }};')
    # Locate the bottom course so the icicles overhang the wall face.
    pendants={(b,q) for b,q,t,a in quadrants('mt_navel_ice')
              if set(a)=={10} and t[2] in (0x5e,0x5f)}
    lines.append('static const IceBed ice_beds[]={')
    for r in REGIONS:
        if r.key not in ('NAVEL_1F','NAVEL_2F','NAVEL_B1F'):continue
        m=Layout(d,r,*tables)
        assert m.tileset=='mt_navel_ice' and (r.left|r.top)%4==0
        gems=set()
        for z,line in enumerate(m.floor):
            for x,c in enumerate(line):
                v=navel[m.block(x,z)]>>((x&1)+2*(z&1))
                if v&17:assert c=='#',(r.key,x,z)
                if v&16:gems.add((x,z))
            edge={x for x in range(len(line)) if (m.block(x,z),(x&1)+2*(z&1)) in pendants}
            for start in sorted(edge):
                if start-1 in edge:continue
                end=start+1
                while end in edge:end+=1
                curtains.append((r.key,r.left+2*start,r.top+2*z+2,2*(end-start)))
        while gems:
            group=[min(gems)]
            gems.remove(group[0])
            for x,z in group:
                for cell in ((x+1,z),(x-1,z),(x,z+1),(x,z-1)):
                    if cell in gems:
                        gems.remove(cell)
                        group.append(cell)
            xs,zs=zip(*group)
            x=r.left+min(xs)+max(xs)+1
            z=r.top+min(zs)+max(zs)+1
            lines.append('    {%s,%d,%d,%d},'%(r.key,x,z,len(group)))
    lines.append('};')
    lines.append('static const IceFall ice_falls[]={')
    lines.extend('    {%s,%d,%d,%d},'%c for c in curtains)
    lines.append('};')
    # The shell in the north wall above Tracey also appears on pillars
    # further down. Keep its relief on the exposed faces only.
    shells={(b,q) for b,q,t,a in quadrants('cave_1')
            if a[0]&8 and t==(6,7,22,23)}
    lines.append('static const BuriedShell buried_shells[]={')
    for r in REGIONS:
        if r.bank!=16:continue
        m=Layout(d,r,*tables)
        assert m.tileset=='cave_1'
        for z,row in enumerate(m.floor):
            for x,c in enumerate(row):
                if c!='#' or (m.block(x,z),(x&1)+2*(z&1)) not in shells:continue
                for side in (1,-1):
                    if 0<=z+side<len(m.floor) and m.floor[z+side][x]!='#':
                        lines.append('    {%s,%d,%d,%d},'%(
                            r.key,r.left+2*x+1,r.top+2*z+1,side))
    lines.append('};')
    return '\n'.join(lines)+'\n'


if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('source',nargs='?',type=Path,default=Path.home()/'IslandWalker')
    ap.add_argument('--map',choices=[r.key for r in AREAS])
    ap.add_argument('--check',action='store_true')
    opt=ap.parse_args()
    if opt.map:
        Layout(opt.source,next(r for r in AREAS if r.key==opt.map),*manifest(opt.source)).draw()
    else:
        try:
            data=generate(opt.source)
        except ValueError as exc:
            ap.error(str(exc))
        for name,text in [('shore_data.inc',data),
                          ('kinnow_lots.inc',kinnow.lots()),
                          ('cave_details.inc',cave_details(opt.source))]:
            path=ROOT/'src'/name
            if opt.check:
                assert text==path.read_text(encoding='utf8'),path
            else:
                path.write_bytes(text.encode('utf8'))
        print('Verified',len(REGIONS),'additional fields with original tiles, warps and event IDs')
