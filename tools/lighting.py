"""Rebuild IslandWalker's seven outdoor color sets for the N64.

Pass --source ~/IslandWalker to reimport the RGB555 values from the GBC
checkout. Normal rebuilds use the included art/outdoor.pal. Each phase has
the 8 background palettes with group 1 roofs plus the red sprite palette.
"""
import argparse
import re
from pathlib import Path
from struct import pack, unpack_from

ROOT=Path(__file__).resolve().parents[1]
ART=ROOT/'art'
NAMES=('dawn','morning','day','afternoon','sunset','dusk','night')
DAY=2

def source_colors(root):
    def rows(name):
        table=[]
        for line in (root/'gfx'/name).read_text().splitlines():
            line=line.partition(';')[0].strip()
            if line.startswith('RGB '):
                nums=list(map(int,re.findall(r'\d+',line)))
                assert len(nums) in (6,12) and max(nums)<=31, (name,line)
                table.append([r|(g<<5)|(b<<10) for r,g,b in zip(*[iter(nums)]*3)])
        return table
    # Refuse to silently keep different clock boundaries after a source change.
    code=(root/'engine/tilesets/outdoor_lighting.asm').read_text()
    values=code.split('GetOutdoorLightingPhaseForHour::',1)[1].split('.Hours\n',2)[-1]
    pairs=list(map(int,re.findall(r'\d+',values.split('db ',1)[1].splitlines()[0])))
    assert pairs==[4,0,6,1,10,2,15,3,17,4,19,5,20,6,24], pairs
    const=(root/'constants/misc_constants.asm').read_text()
    ids=dict(re.findall(r'DEF (\w+)_HOUR\s+EQU (\d+)',const))
    assert [int(ids[key]) for key in ('MORN','DAY','EVE','NITE')]==[4,10,17,20]
    bg=rows('tilesets/bg_tiles.pal')
    roofs=rows('tilesets/roofs.pal')
    obj=rows('overworld/npc_sprites.pal')
    light=rows('tilesets/outdoor_lighting.pal')
    extra=rows('tilesets/outdoor_lighting_roofs.pal')
    actors=rows('overworld/outdoor_lighting.pal')
    assert len(light)==24 and len(extra)==len(roofs)==39 and len(actors)==51 and len(obj)==68
    data=bytearray()
    for phase,index in enumerate((0,0,1,1,3,2,2)):
        if phase in (0,3,5):
            tiles=light[index*8:index*8+8]
            roof=extra[13*index+1]
            sprite=actors[index*17]
        else:
            tiles=bg[index*8:index*8+8]
            roof=roofs[3+(0,0,1,2)[index]]
            sprite=obj[index*17]
        colors=sum(tiles,[])
        colors[25:27]=roof
        data+=pack('<36H',*colors,*sprite)
    return bytes(data)

def expand(data):
    return [tuple((word>>i&31)*255//31 for i in (0,5,10)) for word in data]

def mix(a,b,f):
    return tuple(round(x+(y-x)*f) for x,y in zip(a,b))

def ramp(knots,n):
    for i in range(n):
        f=i*(len(knots)-1)/(n-1)
        k=min(int(f),len(knots)-2)
        yield mix(knots[k],knots[k+1],f-k)

def hex24(rgb):
    return '0x%02x%02x%02x'%tuple(max(0,min(255,i)) for i in rgb)

def ground_ramp(p,c,reference):
    # The six spans in tools/bake_ground.py. Use the native green, water
    # and brown inks at their original shade levels, keeping the console's
    # dappled highlights and bounce light along the palm shadows.
    if p==DAY: return reference
    def rgb(n):
        return (n>>16,n>>8&255,n&255)
    levels=[55,20,0,26,51,68,78]
    amt=levels[p]*.01
    green=(
        (0x244344,0x3b6856,0x649464,0x87ad80,0xc3bf92),
        (0x216650,0x428e51,0x6abc4c,0xa4dc55,0xe0fc7a),
        (),
        (0x375e4c,0x54874a,0x78ad41,0xadd64f,0xf5ec77),
        (0x37314b,0x585538,0x947d39,0xc0a847,0xffcc65),
        (0x232c49,0x29505c,0x4a796b,0x787c82,0xbd9798),
        (0x101d3e,0x143857,0x27537c,0x486e96,0x7b87b8)
    )[p]
    road=(
        (0x775362,0xaa7368,0xd29480,0xe5ad99,0xffddb4),
        (0x895f47,0xdd9d4e,0xfad479,0xffefaa,0xfffbc7),
        (),
        (0x83533e,0xd5924b,0xffc471,0xffe49b,0xfff6c6),
        (0x7d3840,0xc96140,0xf68b4b,0xffb066,0xffd495),
        (0x552e4d,0x884f68,0xac7280,0xc38996,0xf4bca0),
        (0x2a264f,0x4c3b6e,0x675785,0x8173a9,0x9b91c4)
    )[p]
    grass=list(map(rgb,green))
    trail=list(map(rgb,road))
    grass[1]=mix(grass[1],mix(c[10],c[13],.27),amt*.45)
    grass[2]=mix(grass[2],c[9],amt*.48)
    grass[3]=mix(grass[3],mix(c[9],c[8],.46),amt*.5)
    grass[4]=mix(grass[4],c[8],amt*.30)
    trail[1]=mix(trail[1],c[21],amt*.37)
    trail[3]=mix(trail[3],c[0],amt*.46)
    meadow=[mix(g,c[10],.2) for g in grass[:4]]
    sand=[mix(k,c[21],.13) for k in trail]
    soil=[mix(c[23],grass[0],.57),mix(c[22],c[14],.33),c[21],trail[2]]
    foam=[mix(c[13],c[9],.36),c[12],mix(c[12],(255,255,255),.23)]
    bands=[(grass,64),(meadow,32),(trail,48),(sand,48),(soil,32),(foam,31)]
    # Keep land borders in the same color space as the original watercolor.
    result=[0]
    for knots,count in bands:
        for r,g,b in ramp(knots,count):
            result.append((r>>3)<<11 | (g>>3)<<6 | (b>>3)<<1 | 1)
    assert len(result)==256
    # Match the lossless daytime alias table in pack_ground.py. Otherwise
    # identical ink samples split into different colors on near and far pages.
    return [result[reference.index(word)] for word in reference]

# From below the horizon to zenith, then haze, cloud tops and bottoms,
# near island ridge light and shadow, far island base. Day is the original.
SKIES=(
    (0x495589,0xf2a38e,0xffd2a0,0xcf82a3,0x475fa9,0xe4adb0,0xffcfad,0xb77caa,0x94799d,0x775e89,0xe2a8a4),
    (0x398ba8,0xa8eddb,0xfff6c9,0x63cddf,0x3586ce,0xbce3c3,0xfffcce,0xe4ecd8,0x83b7a7,0x669da3,0xb1ddbb),
    (0x508cbb,0x9dd7dd,0xd5edf0,0x528ef0,0x305abc,0xa4d8e2,0xffffff,0xd8ecff,0x85abbc,0x6792b3,0xa9d4cf),
    (0x577caa,0xf5d799,0xffedc3,0x6589df,0x324da1,0xd8d6b3,0xfff2d6,0xffcd9e,0x949ab7,0x7777a1,0xdfd1ac),
    (0x674991,0xf89466,0xffd079,0xf46e65,0x623c97,0xf19977,0xffb162,0xcb5264,0x9d5778,0x714169,0xf29470),
    (0x423975,0xe06a85,0xf68c82,0x703b9e,0x222f6b,0x9c729c,0xe78990,0x684680,0x5d477c,0x433769,0xbe7090),
    (0x14224c,0x494682,0x67568a,0x1e326e,0x080e33,0x34487a,0x58649b,0x303d76,0x333c71,0x202956,0x455486)
)


# Prim multiplier + ambient RGB added after the texture and vertex shading.
# Keep Orange slightly warmer than the environment under low light.
LIGHTS=(
    (0xb88e99,0x0b0416, 0x8cb597,0x040b1b, 0xdc9180,0x110b26, 0xd4a8ad,0x0c0614),
    (0xfff6d4,0x050400, 0xecffdf,0x040300, 0xe4fff3,0x001109, 0xfff5de,0x050400),
    (0xffffff,0,        0xffffff,0,        0xffffff,0,        0xffffff,0),
    (0xffe8d1,0x060300, 0xffe6ac,0x100300, 0xffd2ec,0x0d0102, 0xffeddb,0x060200),
    (0xf79369,0x1a0510, 0xfdae64,0x1a040a, 0xbf5cb7,0x2a0712, 0xffbb8b,0x13030c),
    (0x976b9c,0x10071c, 0x7b8dae,0x0b0931, 0x9349a8,0x1c0618, 0xd596b0,0x0e071b),
    (0x6266ac,0x050725, 0x4d78ac,0x030c3d, 0x49397d,0x020a18, 0xa5a2d3,0x06091a)
)

def generate(data):
    assert len(data)==7*72 and data[144:208]==(ART/'day.pal').read_bytes()
    ref=list(unpack_from('>256H',(ART/'ground.ci8').read_bytes()))
    inks=bytearray()
    samples=[expand(unpack_from('<36H',data,72*p)) for p in range(7)]
    header=['// Generated by tools/lighting.py from art/outdoor.pal.',
            'static const LightSet phases[LIGHT_PHASES]={']
    for p,c in enumerate(samples):
        ink=ground_ramp(p,c,ref)
        inks+=pack('>256H',*ink)
        def color(k):
            return (k>>16,k>>8&255,k&255)
        def ratio(k):
            return tuple(min(255,round(x*255/max(y,1))) for x,y in zip(c[k],samples[DAY][k]))
        env,ambient,plant,leaf,sea,blue,skin,bounce=map(color,LIGHTS[p])
        roof=mix(env,ratio(25),.64)
        sky=list(map(color,SKIES[p]))
        if p!=DAY:
            env=mix(env,ratio(0),.21)
            plant=mix(plant,ratio(8),.20)
            sea=mix(sea,ratio(13),.41)
            skin=mix(skin,ratio(33),.22)
        def line(group):
            return ','.join(map(hex24,group))
        header+=[f'    {{ // {NAMES[p]}',
                 '        '+line(sky[:6])+',',
                 '        '+line(sky[6:])+',',
                 '        '+line([env,ambient,plant,leaf,sea,blue,skin,bounce,roof])+',',
                 '        %d,%d,%d,%d,%d'%((180,0,0,0,48,235,255)[p], (32,0,0,0,0,98,255)[p],
                                         (255,86,0,0,0,0,0)[p], (0,0,0,32,255,0,0)[p],
                                         (28,0,0,0,0,145,255)[p]),
                 '    },']
    header+=['};','']
    assert bytes(inks[1024:1536])==(ART/'ground.ci8').read_bytes()[:512]
    return bytes(inks),'\n'.join(header)

if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    args.add_argument('--source',type=Path)
    args.add_argument('--check',action='store_true')
    options=args.parse_args()
    day=ART/'outdoor.pal'
    data=source_colors(options.source) if options.source else day.read_bytes()
    inks,header=generate(data)
    for path,expected in ((day,data),(ART/'light.rgba16',inks),(ROOT/'src/light_data.h',header.encode('ascii'))):
        if options.check: assert path.read_bytes()==expected, f'Outdated {path.name}'
        elif not path.exists() or path.read_bytes()!=expected: path.write_bytes(expected)
    print('Verified 7 lighting sets, original daytime palette and all 1,792 terrain colors')
