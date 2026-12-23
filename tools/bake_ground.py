"""Paint sparse CI8 ground pages from the live game's terrain and the GB tiles.

Make build/field.dat with tools/field.c first. Numpy is used here at authoring
time only. Each 4 by 2 tile page has a one-texel gutter for hardware filtering.
"""
from pathlib import Path
import math
import numpy as np
import coast
import banks
from tiles import pixel, color, art

BASE = art.parent
STEP = 15
W,H = 64,32
import shore_surface
import sys
district=int(sys.argv[2]) if __name__=='__main__' and sys.argv[1:2]==['--shore'] else 0
raw=(BASE/'build'/(f'survey/d{shore_surface.REGIONS[district]}.dat' if district else 'field.dat')).read_bytes()
width,height=raw[:2]
WEST=width-180
assert WEST==48, "Regenerate build/field.dat from src/world.c"
terrain,objects,blocks=np.frombuffer(raw[2:],dtype=np.uint8).reshape(3,height,width)
nr,nc=((height+7)//8)*4,((width+7)//8)*2
rows,cols=nr*STEP*2+2,nc*STEP*4+4
z,x=np.mgrid[:rows,:cols].astype(np.float32)
x=(x-1.5-WEST*STEP)/STEP  # Keep the original islands in source space.
z=(z-.5)/STEP
rng=np.random.default_rng(49)

def members(chars):
    return np.isin(terrain,list(map(ord,chars))).astype(np.float32)

def clip(t):
    return np.clip(t,0,1)

def smooth(t):
    t=clip(t)
    return t*t*(3-2*t)

def field(a):
    """Reconstruct a soft coverage mask from the movement grid."""
    a=np.pad(a,7)
    u=x+WEST+6.5
    v=z+6.5
    i=u.astype(np.int32)
    j=v.astype(np.int32)
    k=u-i
    l=v-j
    return ((a[j,i]*(1-k)+a[j,i+1]*k)*(1-l) +
            (a[j+1,i]*(1-k)+a[j+1,i+1]*k)*l).astype(np.float32)

def diffuse(a,r=1):
    t=np.pad(a,r,mode='edge')
    return sum(t[i:i+height,j:j+width] for i in range(2*r+1) for j in range(2*r+1))/(2*r+1)**2

def tones(b):
    """Decode the source ink values. Vary the repeat interval subtly."""
    tile=np.array([[pixel(b,x,y) for x in range(32)] for y in range(32)],dtype=np.float32)
    lum=tile[:,:,0]*.38+tile[:,:,1]*.48+tile[:,:,2]*.14
    lum=(lum-lum.mean())/max(1,float(lum.max()-lum.min()))
    return lum[(z*11.2+np.sin(x*2)*.48).astype(int)%32,
               (x*11.2+np.sin(z*1.7)*.61).astype(int)%32]

def coast_tones(key,freq):
    tile=np.frombuffer(coast.data[key],np.uint8).astype(np.float32).reshape(32,32)
    tile=(tile-tile.mean())/255.
    return tile[(z*freq+np.sin(x*1.39)*.84).astype(np.int32)%32,
                (x*freq+np.sin(z*1.7)*.71).astype(np.int32)%32]

def shade(occlusion):
    """Diffuse contact marks, with the palms' broken frond shadows."""
    for tx,tz in zip(*np.where(np.isin(objects,list(map(ord,'TPFKb'))))[::-1]):
        palm=objects[tz,tx] in (ord('T'),ord('P'))
        grove=objects[tz,tx] in (ord('F'),ord('K'))
        r=2.77 if grove else 2.25 if palm else .96
        section=np.s_[max(0,int((tz-r)*STEP)):int((tz+r+1)*STEP),
                      max(0,int((tx-r)*STEP)):int((tx+r+1)*STEP)]
        dx=x[section]+WEST-tx-.5
        dz=z[section]-tz-.5
        d=dx*dx+dz*dz
        base=.54*np.exp(-d*2.1)
        if grove:base+=.43*smooth((2.61-np.hypot(dx-.32,dz-.21))*.9)
        u=dx-(.61 if palm else .19)
        v=dz-(.35 if palm else .13)
        l=np.hypot(u,v)
        if palm:
            a=np.arctan2(v,u)+.3*(tx+tz)
            edge=1.34+.443*np.cos(7*a)+.143*np.sin(3*a)
            base+=.223*smooth((edge-l)*4.25+.5)
        else:
            base+=.24*smooth((.69-l)*4)
        occlusion[section]+=base
    return clip(occlusion)

def dye(a,b,t):
    return tuple(round(i*(1-t)+j*t) for i,j in zip(a,b))

# Start with the actual daytime green and pale-yellow inks. Mix in the blue
# reflected light, warm white sun and the original golden brown of the sand.
leaf=color(8)
grass=color(9)
forest=color(10)
chalk=color(0)
honey=color(21)
sand=color(22)
sea=color(14)
shore=color(13)
pale=color(12)
sun=(255,245,180)

palette=[(0,0,0)]
def ramp(knots,count):
    offset=len(palette)
    for i in range(count):
        n=i*(len(knots)-1)/(count-1)
        j=min(int(n),len(knots)-2)
        palette.append(dye(knots[j],knots[j+1],n-j))
    def get(t):
        return offset+np.rint(clip(t)*(count-1)).astype(np.int16)
    return get

lawn=ramp([(37,101,79),dye(forest,shore,.36),(100,179,77),
           dye(dye(grass,leaf,.43),pale,.26),dye(leaf,sun,.36)],64)
meadow=ramp([(31,96,65),(53,132,77),(82,165,74),dye(leaf,sea,.21)],32)
trail=ramp([(128,99,79),(217,161,95),(250,210,145),dye(sun,chalk,.30),(255,251,217)],48)
beach=ramp([(169,92,58),dye(sand,sun,.48),(255,205,129),(255,223,157),sun],48)
soil=ramp([(76,68,63),dye(sand,sea,.36),honey,(237,194,119)],32)
froth=ramp([dye(shore,(14,195,169),.52),pale,(246,255,244)],31)
inks=shore_surface.inks(district)
if inks:
    palette[:]=[(0,0,0)]
    lawn,meadow,trail,beach,soil,froth=(ramp(*pair) for pair in inks)
assert len(palette)==256

# Terrain boundaries are recovered from each tile center. The small deviations
# soften corners without shifting doors, shore access or collision features.
rng_noise=np.empty_like(x)
rng_noise[:,WEST*STEP:]=rng.random((rows,cols-WEST*STEP),dtype=np.float32)-.5
rng_noise[:,:WEST*STEP]=rng.random((rows,WEST*STEP),dtype=np.float32)-.5
long=.39*np.sin(x*1.6+z*.81)+.25*np.cos(z*2.5-x*.69)+.23*np.sin(4.7*x-z*3.1)
cloud=.42*np.cos(x*.71-z*.49)+.28*np.sin(x*1.01+z*1.02)+.31*np.cos(z*.38-x*.37)
ripple=long*.084+rng_noise*.082
dry=1-members(' ~,|oph')
land=field(dry)+ripple*.43
house=members('H')
rock=members('#')
road=members('=')
path=field(road)*.63+field(diffuse(road))*.37+ripple+.104*cloud
sand_mask=members(':')
dune=field(sand_mask)+ripple*1.6
tall=field(members('g'))+ripple
woods=np.isin(objects,list(map(ord,'WKP'))).astype(np.float32)
canopy=field(diffuse(woods))
margin=clip(.78*field(woods)+.47*canopy+.84*ripple)
tall=np.maximum(tall,margin)
shade_mask=shade(.66*field(house)+.45*field(diffuse(house))+.47*field(rock)+.12*field(diffuse(rock)))
# The coast gets a small pool of shadow beneath each overhanging eave.
# Keep the porch and paths open. The canopy shadow uses the revised lab pad.
if not district:
    for u,v,w,d in [(113,127,6,5),(121,147,6,5),(93,156,6,4),(5,163,6,5),
                    (141,142,5,6),(137,142,4,4.7),(146,142,2,3.2),
                    (10-WEST,143,19,8),(29-WEST,143,3,7)]:
        bounds=(slice((v-3)*STEP,int((v+d+3)*STEP)),slice((WEST+u-3)*STEP,(WEST+u+w+3)*STEP))
        a,b=x[bounds]-.29,z[bounds]-.21
        edge=np.maximum(np.maximum(u-a,a-u-w),np.maximum(v-b,b-v-d))
        shade_mask[bounds]+=.30*smooth((1.04-edge)/.78)
shade_mask=clip(shade_mask+.24*canopy)
# Extend a path right under the threshold so that the doorway reads in sunlight.
near_door=field((np.isin(blocks,[0x87,0x8f,0x8c])&(terrain==ord('H'))).astype(np.float32))
path=np.maximum(path,near_door*.86)
# A little sunlit soil leads under the trees, including the new spur
# from the grass on Route 49 down to the western lookout and the airfield.
if not district:
    for center,start,end,wide in [(101.5,150,161,1.00),(169.5,164,179,1.04),
                                   (82,167,183,.90),(63,140,170,1.28)]:
        area=np.s_[(start-1)*STEP:(end+1)*STEP,int((center-9)*STEP):int((center+5)*STEP)]
        a,b=x[area]+WEST,z[area]
        lane=center+.31*np.sin(b*1.12)
        if center==63:
            lane-=.48*np.clip(b-149,0,15)
            lane+=.062*np.maximum(b-164,0)**2
        soil_line=smooth((wide+.33-abs(a-lane))*1.4)*smooth(b-start)*smooth(end-b)
        uncovered=1-clip(margin[area]*3)
        path[area]=np.maximum(path[area],(.51*soil_line+.59*ripple[area])*uncovered)
edge=clip((.9-land)*2.1)
grass_light=.635+.080*cloud+.037*long+.146*tones(4)+rng_noise*.064
grass_light+=.184*coast_tones("grass",9.58)
grass_light-=shade_mask*.66+edge*.29+smooth((path-.19)*4)*.09
board=lawn(grass_light)
# Reuse the tiny tufts and sand dots of the handheld. Clustered clear ground
# between the accents prevents long, high-frequency patterns at a distance.
dress=.56+.124*cloud+.086*tones(7)+.065*long-shade_mask*.53
board=np.where(tall>.406,meadow(dress),board)
beach_light=.706+.067*cloud+.15*tones(8)+rng_noise*.05-.57*shade_mask-.37*edge
beach_light+=.315*coast_tones("sand",12.3)
beach_light+=.02*np.sin(14*land+x*.53+z*1.72)
board=np.where(dune>.31,beach(beach_light),board)
fine=.224*tones(9)+.038*long+.043*cloud+rng_noise*.025
path_light=.719+fine-.29*smooth((.74-path)*2.3)-shade_mask*.59
board=np.where(path>.414,trail(path_light),board)
board=np.where((path>.359)&(path<=.414)&(dune<.31),lawn(grass_light+.18),board)
# A narrow grass lip, soil face and tideline run continuously around the banks.
board=np.where((land<.69)&(dune<.29)&(path<.46),lawn(grass_light+.17),board)
board=np.where((land<.59)&(dune<.29),soil(.27+(land-.39)*2.31+fine),board)
board=np.where((land<.555)&(dune>=.29),beach(.35+(land-.4)*1.36+fine),board)
board=np.where(land<.39,froth(.27+(land-.24)*5.75+rng_noise*.12),board)
board=np.where(land<.27,0,board).astype(np.uint8)

# The covered side entrance has a few inset paving stones. Bake both the
# joints and the shadow into the field so there is no floor overlay at Z=0.
if not district:
    porch=(x>=145.7)&(x<147.54)&(z>=145.08)&(z<147.73)
    u=x[porch]-145.8
    v=z[porch]-145.18
    shade=clip((1.36-u)*3.5)*clip((2.29-v)*5)
    joint=np.minimum((u+.09)%.60,(v+.08)%.64)<.062
    tile=.67+.043*np.cos(np.floor(v/.64)+1.9*np.floor(u/.6))-.20*joint
    board[porch]=trail(tile+fine[porch]*.44-.245*shade-.18*shade_mask[porch])

def mooring_field():
    """Mown grass, chalk lines and a curving terminal road, in the CI8 pages.

    All markings follow the regular field triangles, including the distant
    level. They cannot flicker through the turf or add a second render pass.
    """
    region=np.s_[120*STEP:186*STEP,:WEST*STEP]
    a,b=x[region]+WEST,z[region]
    turf=board[region]
    detail=fine[region]
    shade=shade_mask[region]
    edge=np.maximum(abs(a-23.5)-15.6,abs(b-162.6)-13.2)
    light=.675+.068*np.sin(a*.41+b*.53)+.056*np.cos(a*.33-b*.46)
    light+=.022*np.cos(a*1.93)+.44*detail+.06*cloud[region]
    light-=.71*shade+.09*smooth(edge+1.5)
    inside=(edge<.1)&(land[region]>.82)
    turf[inside]=lawn(light)[inside]
    # The rectangle is open at the terminal, with slim corner returns.
    line=np.maximum(abs(a-23.5)-13.9,abs(b-162.6)-11.6)
    chalk=(abs(line)<.091+.037*rng_noise[region]) & ((b>151.2)|(a<10.5)|(a>36.5))
    turf[chalk]=trail(.9+detail-.33*shade)[chalk]
    # Passenger forecourt and dark square sockets at the mooring points.
    walk=(a>10)&(a<32)&(b>149.75)&(b<151.55)
    seams=(np.mod(a,1.14)<.063)|(np.mod(b,1.12)<.063)
    turf[walk]=trail(.66+.46*detail-.102*seams-.61*shade)[walk]
    # Recessed tow line, with a narrow sunlit lip along the track.
    offset=a-(11.5+(b-152.5)*5/21)
    line=(b>=152.5)&(b<=173.5)&(abs(offset)<.115)
    turf[line]=soil(.17+.48*(offset[line]>.045)+detail[line])
    for u,v in [(16.5,173.5),(33.5,151.5),(11.5,152.5)]:
        d=np.maximum(abs(a-u),abs(b-v))
        pad=d<.71
        turf[pad]=soil(.18+.28*(d>.53)+.18*detail)[pad]
        shadow=np.hypot(a-u-.23,b-v-.14)<.46
        turf[shadow]=soil(.055+detail)[shadow]
    # The westbound trail turns up the east edge of the field, skirts
    # the annex and disappears into the trees behind the terminal.
    approach=np.hypot(np.maximum(0,45-a),np.maximum(0,b-164.9))
    bend=(a<=45)&(b>=164.9)&(abs(approach-5.05)<1.03+detail)
    lane=(b<164.9)&(b>146)&(abs(a-40+.19*(164.9-b))<1.02+detail)
    rear=(b<=146)&(a>20.3)&(a<37.45)&(abs(b-141.25-.26*np.sin(.44*a)-.089*np.maximum(a-30,0)**2)<.91+detail)
    back=(b<145)&(b>129.3)&(abs(a-21.1-1.23*np.sin(.48*b))<.87+detail)
    road=(bend|lane|rear|back) & (land[region]>.75) & ~((b>143)&(b<151)&(a<32))
    turf[road]=trail(.68+detail-.5*shade)[road]
    # At the high shore the index buffer ends exactly at the stone face.
    # Bleed opaque grass over the boundary, including each outside corner
    # and the descending neck on Route 49. Leave a filter gutter in both
    # the 15 px/unit near pages and the 3.875 px/unit distant pages.
    coast=np.s_[129*STEP:185*STEP,:55*STEP]
    a,b=x[coast]+WEST,z[coast]
    fringe=np.zeros(a.shape,dtype=bool)
    for dx in (-.56,.56):
        for dz in (-.56,.56):
            i,j=np.floor(a+dx).astype(int),np.floor(b+dz).astype(int)
            fringe|=(i>=0)&(i<54)&(j>=130)&(j<184)&(dry[j,i]>0)
    rim=fringe & (land[coast]<.70)
    board[coast][rim]=lawn(.55+fine[coast]-.18*shade_mask[coast])[rim]

if not district:mooring_field()
else:shore_surface.finish(district,board,terrain,blocks,x+WEST,z,field,members,ripple,cloud,rng_noise,shade_mask,lawn,meadow,trail,beach,soil,froth)
banks.paint(board,x,z,terrain,WEST,STEP,lawn,soil,trail,rng_noise)

def relief():
    """Elevation samples every two meters. A single mesh continues through
    the joins. House pads, bridges and the sea constrain the main hills."""
    size=(nr+1,nc*2+1)
    v,u=np.mgrid[:size[0],:size[1]]*2.0
    land=np.pad(dry,((2,size[0]*2-height),(2,size[1]*2-width)))
    def footprint(a):
        return (a[1::2,1::2]+a[0::2,1::2]+a[1::2,0::2]+a[0::2,0::2])[:size[0],:size[1]]*.25
    # Sample the four cells around each mesh vertex.
    occupied=footprint(land[1:,1:][:size[0]*2,:size[1]*2])
    distance=np.where(occupied<.99,0.,40.)
    for i in range(14):
        window=np.pad(distance,1)
        for du,dv in ((0,-1),(0,1),(1,0),(-1,0),(1,-1),(1,1),(-1,1),(-1,-1)):
            neighbor=window[1+dv:size[0]+1+dv,1+du:size[1]+1+du]
            distance=np.minimum(distance,neighbor+2*math.hypot(du,dv))
    def hill(tx,tz,r,s,amplitude):
        return amplitude*np.exp(-((u-tx)/r)**2-((v-tz)/s)**2)
    # High western ridge, sheltered valley road, sunny southern headland.
    if district:y=shore_surface.elevation(district,u,v,distance,occupied,smooth)
    else:
        u-=WEST
        y=1.12+.42*np.cos(u*.21+v*.136)+.36*np.sin(u*.278-v*.11)
        y+=hill(73,119,17,9,8.71)+hill(42,121,13,12,5.28)
        y+=hill(40,148,21,12,3.31)+hill(84,151,16,14,6.42)
        y+=hill(28,173,15,10,3.35)+hill(66,157,13,16,3.41)
        y+=hill(102,130,11,8,2.28)+hill(104,170,14,9,2.94)
        y+=hill(121,173,10,9,2.6)+hill(132,132,12,8,2.58)
        y+=hill(57,105,11,11,3.33)+hill(32,74,8,9,1.2)
        # Maximum slope is bounded near water. Flat samples just above the
        # sea continue under the painted tideline on all sides of a sector.
        y=np.minimum(np.maximum(.16,y),.305*distance)+.13
        y+=.034*np.sin(.67*u+.91*v)*np.minimum(distance,1)
        # A flat grass apron, a wooded ridge at the back and a sharper
        # coastline at the south tip. Taper down to the old road in the east.
        head=6.50+hill(15-WEST,136,7,4,3.65)+hill(33-WEST,137,6,5,3.2)
        head+=hill(7-WEST,154,3,12,1.22)
        skirt=np.maximum(abs(u+WEST-23)-14.5,abs(v-158.5)-16.5)
        head=6.5+(head-6.5)*smooth(skirt/3)
        # The old road is at x=4 in source space. Climb over the full neck,
        # then keep the field flat right up to its shared cliff vertices.
        grade=smooth((5-u)/16)*smooth((v-116)/8)*smooth((194-v)/8)
        plateau=np.where(occupied>0,.13+(head-.13)*smooth((v-129)/13),.13)
        y=y*(1-grade)+plateau*grade
        # The old west pad at (5,163) is now a level cliff lookout.
        for tx,tz,w,d,level in [(113,127,6,5,.66),(121,147,6,5,.39),
                                (93,156,6,4,.93),(137,142,11,6,.39),(5,163,6,5,.79),
                                (104,156,8,4,.33),(128,152,8,4,.33)]:
            edge=np.maximum(np.maximum(tx-u,u-tx-w),np.maximum(tz-v,v-tz-d))
            weight=smooth((4.8-edge)/3.7)
            y=y*(1-weight)+level*weight
    flags=banks.sculpt(y,terrain)
    y=np.rint(y*128)/128
    # Diffuse light, with cool shadow on the east side of the ridge.
    dz,dx=np.gradient(y,2,2)
    light=(.56*dx-.43*dz+.73)/np.sqrt(1+dx*dx+dz*dz)
    light=np.clip(light*.54+.523,.56,1.)
    ao=np.clip((1.0-light)*24,0,11)
    brightness=np.rint(light*255).astype(np.uint8)
    warmth=np.rint(ao).astype(np.uint8)
    relief=np.zeros((*size,4),np.uint8)
    relief[:,:,0:2]=np.rint(y*128).astype('>i2').view(np.uint8).reshape(*size,2)
    relief[:,:,2]=brightness
    relief[:,:,3]=warmth|flags
    print('Terrain mesh',size, 'maximum elevation', y.max())
    return relief.tobytes()

def store():
    values=[0x77fc]+[((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|1 for r,g,b in palette[1:]]
    header=np.array(values,dtype='>u2').tobytes()
    index=np.zeros((nr//4,nc//2),dtype='>u2')
    sectors=[]
    lod=[]
    for j in range(nr//4):
        for i in range(nc//2):
            base=board[j*120:j*120+122,i*120:i*120+124]
            if not base.any(): continue
            assert base.shape==(122,124)
            # A section has eight 4x2 high-detail pages, contiguous in ROM.
            parts=[base[y:y+32,x:x+64].tobytes() for y in range(0,120,30) for x in (0,60)]
            sectors.append(b''.join(parts))
            index[j,i]=len(sectors)
            # Directly addressable 1 KiB distant tiles on the cartridge.
            xs=np.rint(np.linspace(0,123,32)).astype(int)
            ys=np.rint(np.linspace(0,121,32)).astype(int)
            lod.append(base[np.ix_(ys,xs)].tobytes())
    header+=index.tobytes()
    header+=bytes(-len(header)%16)
    header+=relief()
    header+=bytes(-len(header)%16)
    distant=b''.join(lod)
    data=b''.join(sectors)
    print(f'{len(sectors)} land sectors, {len(data)} near, {len(distant)} far, {len(header)} resident')
    if district: return shore_surface.save(district,header,data,distant)
    (art/'ground.ci8').write_bytes(header)
    (BASE/'filesystem/horizon.ci8').write_bytes(distant)
    (BASE/'build'/'field.raw').write_bytes(data)
    print('Run make terrain under WSL to pack the stream.')

if __name__=='__main__': store()
