"""Art direction for the five fields north of Route 49.

All pages use the same CI8 grid, gutter and shared ground samples as Valencia.
The inputs are the actual N64 collision grid plus the original GBC ink masks.
"""
from pathlib import Path
import re
import numpy as np
from terrain_pages import ground_pages

REGIONS=(0,4,7,8,11,12)
ROOT=Path(__file__).resolve().parents[1]

def footprints(bank):
    source=(ROOT/'src/shore_data.inc').read_text(encoding='utf8')
    tag=f'static const Building coast_homes_{bank}[]={{'
    if tag not in source:return []
    lines=source.split(tag)[1].split('};')[0]
    return [tuple(map(int,p)) for p in re.findall(r'\{(\d+),(\d+),(\d+),(\d+),',lines)]

def elevation(bank,u,v,distance,occupied,smooth):
    # Broad silhouettes, then level foundations and continuous sloping
    # approaches. A sand lip hugs water at every join in the mesh.
    y=1.32+.28*np.sin(.17*u-.23*v)+.27*np.cos(.27*u+.18*v)
    hills={
        1:[(74,31,12,19,4.5),(105,44,15,12,3.6),(82,106,12,18,4.1),
           (41,124,11,15,5.8),(71,113,12,11,2.2),(70,176,8,6,2.5),
           (130,37,24,12,3.1),(166,41,16,8,2.4)],
        2:[(94,65,18,10,6.4),(114,73,10,16,3.1),(131,65,13,14,5.4),
           (76,92,16,11,4.8),(112,113,10,14,4.5),(82,138,14,14,4.9)],
        3:[(131,16,10,9,3.6),(86,29,19,14,4.5),(73,52,12,13,1.8),
           (116,88,16,13,4.7),(139,112,12,25,3.6),(114,192,13,11,3.5)],
        4:[(121,79,18,11,2.1),(141,105,9,12,4.4),(104,112,14,9,3.4)],
        5:[(107,95,9,12,1.1),(125,105,9,8,.65)]
    }
    for x,z,w,h,a in hills[bank]:y+=a*np.exp(-((u-x)/w)**2-((v-z)/h)**2)
    if bank==5:y=.12*y
    y=np.minimum(y,.33*distance)+.13
    if bank==1:
        from shore_ridges import grades
        grades(y,u,v,distance,smooth)
    for x,z,w,h in footprints(bank):
        edge=np.maximum(np.maximum(x-u,u-x-w),np.maximum(z-v,v-z-h))
        level=min(y[round((z+h)*.5),round((x+w/2)*.5)],y[round((z+h+1)/2),round((x+w/2)*.5)]+.35)
        weight=smooth((5-edge)/3.7)
        y=y*(1-weight)+np.maximum(.23,level)*weight
    # Ocean-only sectors can all share the same elevation page.
    return np.where(occupied>0,y,.13)

def inks(bank):
    """Return 255 source-space colors, grouped by the same remap ranges."""
    if bank==2:
        return (
            ([(21,60,61),(28,101,82),(59,155,75),(135,197,87),(216,228,126)],64),
            ([(16,65,58),(27,106,74),(64,150,84),(130,202,105)],32),
            ([(95,57,47),(172,121,72),(217,173,109),(244,228,168)],48),
            ([(155,99,58),(251,196,119),(253,222,151)],48),
            ([(69,53,48),(115,77,58),(189,128,70),(236,200,107)],32),
            ([(17,119,121),(113,204,175),(232,252,222)],31))
    if bank==5:
        from cavern import inks as cave_inks
        return cave_inks()
    if bank in (3,4):
        return (
            ([(38,79,64),(51,131,74),(117,176,73),(164,204,96),(211,227,131)],64),
            ([(23,77,69),(47,123,82),(82,154,73),(140,191,113)],32),
            ([(103,67,62),(180,118,80),(227,177,115),(246,220,154),(255,242,196)],48),
            ([(156,84,65),(228,157,95),(243,192,125),(252,219,156),(253,235,185)],48),
            ([(64,51,54),(112,89,77),(183,130,92),(242,216,161)],32),
            ([(46,151,137),(144,214,182),(252,249,196)],31))
    return None

def finish(bank,board,terrain,blocks,x,z,field,members,ripple,cloud,noise,shade,lawn,meadow,trail,beach,soil,froth):
    grain=np.frombuffer((ROOT/'art/shore_tiles.i8').read_bytes(),np.uint8).reshape(-1,32,32)
    def tile(k,u,v):
        a=grain[k].astype(np.float32)
        return (a[v.astype(np.int32)%32,u.astype(np.int32)%32]-a.mean())/3.
    strip=field(members('r'))
    # Charcoal stone on the high path with mineral flecks and sparse seams.
    brisk=.36+.115*cloud+.12*noise-.30*shade
    veins=.26*tile(6,x*9,z*10)+.11*tile(8,z*7,x*6)
    board[:]=np.where(strip+ripple>.41,soil(brisk+veins),board)
    if bank==5:
        from cavern import paint
        paint(board,x,z,cloud,noise,shade,field(members('#')),
              field(np.isin(blocks,[2,0x15,0x50]).astype(np.float32)),
              field(members('=')),tile,lawn,meadow,trail,beach,soil)
    if bank in (3,4):
        # Mikan's tiled avenues and the timber walkway through the springs.
        built=field(np.isin(blocks,[0xcf,0xcd,0xcb,0xc6]).astype(np.float32))
        path=field(members('='))+.28*ripple
        water=field(members('hp'))
        lane=(path>.47)&(built>.4)
        u=x*.68;v=z*.73
        joint=(v%1<.052)|((u+.5*(np.floor(v)%2))%1<.038)
        variation=.032*np.sin(307*np.floor(v)+1.8*np.floor(u+.5*(np.floor(v)%2)))
        paint=.728-.41*shade+.046*cloud+variation+.058*noise-joint*.137
        paint+=.078*tile(0,x*7,z*8)
        board[:]=np.where(lane,trail(paint),board)
        pier=(path>.43)&(x>123.6)&(x<128.4)&(z>27)&(z<44) if bank==3 else False
        boards=.61+.047*np.cos(41*np.floor(z/.57))+.057*np.sin(x*21+.6*np.sin(2*z))
        boards+=.066*noise+.061*tile(1,x*7,z*8)-.26*((z%.57)<.078)
        board[:]=np.where(pier,soil(boards),board)
        board[:]=np.where((water>.23)&(water<.58)&~lane,froth(1.22-1.77*water+noise*.21),board)
        if bank==4:
            carpet=(field(members('g'))>.46)&(board!=0)
            board[:]=np.where(carpet,meadow(.53+.173*tile(3,x*9,z*7)+.1*noise-.45*shade),board)
    if 1<=bank<=4:
        from town_art import yards
        yards(bank,board,terrain,blocks,x,z)
    if bank==1:
        from shore_ridges import route_texels
        route_texels(board,x,z,cloud,noise,tile,soil)
    # Reduce near-invisible noise inside woods to keep the cartridge small.
    board[:]=np.where((shade>.70)&(board>1)&(board<96),board&0xfe,board)

def save(bank,header,raw,far):
    packed=ground_pages(header)
    dest=ROOT/'build/survey'
    path=dest/f'bank{bank}'
    path.with_suffix('.raw').write_bytes(raw)
    path.with_suffix('.far').write_bytes(far)
    path.with_suffix('.meta').write_bytes(packed)
    print('District',bank,len(packed),'resident terrain bytes')
