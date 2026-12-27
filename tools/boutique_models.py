"""Build the swappable garment rack for Orange and the fitting room."""
import argparse
from math import sin, cos, tau
from struct import pack, unpack_from

from characters.cast import ART, clamp, light
from characters.coach_distance import sideline_mesh
from formats.mesh_io import mesh_batches
from orange import BASE, HEAD, FACE, WRAP, HAIR, POLO, KHAKI, SHOE, Orange
from rig import weighted
from characters.boutique_art import DYES, collection, dye, dye_mesh, dye_pages
from check_assets import check_soles

MODELS=('hero_close.mesh','hero.mesh','hero_far.mesh','hero_wide.mesh')
STYLES=('SEIFUKU','SANTA','INDIGO','ROCKET','ROCKET_WHITE')
NAVY,SCARLET,PEARL,GOLD=0x29375b,0xe82536,0xfffaea,0xffc44f
INK,GRAPHITE,PLUM=0x2b273a,0x424051,0x8855ad


def shade(point,rgb):
    return (*point[:4],rgb,*point[5:])


class Tailor(Orange):
    """Orange's own face, hands, stride and ponytail on the 22-joint rig."""
    def __init__(self,name,level):
        super().__init__(level)
        self.name=name
        self.sailor=name=='SEIFUKU'
        self.winter=name=='SANTA'
        self.indigo=name=='INDIGO'
        self.white=name=='ROCKET_WHITE'
        self.rocket=name in ('ROCKET','ROCKET_WHITE')
        self.shirt={'SEIFUKU':PEARL,'SANTA':SCARLET,'INDIGO':PLUM,
                    'ROCKET':GRAPHITE,'ROCKET_WHITE':0xfffaf6}[name]
        self.base_mesh(mesh_batches((BASE/MODELS[2-level]).read_bytes()))
        self.faces[0]=[tuple(self.sleeves(v) for v in t) for t in self.faces[0]]
        self.ponytail()
        self.headwear()
        self.jacket()
        if self.indigo:
            self.equipment()
            self.cargo()
        else:
            self.skirt()
            self.shoes()

    def sleeves(self,v):
        _,y,_,j,c,_,_=v
        j&=31
        dye=None
        if j in (10,11,12,13,14,15):
            if self.winter:dye=SCARLET if j in (10,11,13,14) and y>1800 else PEARL
            if self.rocket:
                if self.white:dye=INK if j not in (10,13) or y<2150 else PEARL
                else:dye=PEARL if j not in (10,13) or y<2150 else GRAPHITE
        if j>=16 and self.winter:dye=0x413143
        if dye is not None:return shade(v,light(dye,(c>>16)/249))
        return v

    def headwear(self):
        self.material=0
        self.joint=HEAD
        n=self.detail(8,12,16)
        if self.indigo or self.rocket:
            # Keep Orange's bangs and her soft two-ended nape knot.
            # The crown is textured separately from the solid tie.
            first=len(self.faces[0])
            self.bandana()
            cloth=PLUM if self.indigo else PEARL if self.white else 0x716e81
            for i in range(first,len(self.faces[0])):
                self.faces[0][i]=tuple(shade(v,dye(v[4],cloth)) for v in self.faces[0][i])
            return
        if self.winter:
            # The slouch follows a tapered arc to Orange's left. Its tip
            # sits clear of the brow and carries a separate ivory pom.
            self.turn([(0,1.794,-.044,.312,.317,0x9b1832),
                       (0,1.925,-.060,.330,.316,SCARLET),
                       (.046,2.078,-.063,.261,.247,0xf22c3a),
                       (.171,2.181,-.070,.166,.167,0xf1373e),
                       (.235,2.228,-.086,.064,.069,0xff4e48),
                       (.234,2.239,-.095,0,0,0xff6856)],n,tilt=.246)
            self.turn([(.422,1.954,-.094,.051,.055,0xa51730),
                       (.368,2.083,-.089,.108,.109,SCARLET),
                       (.301,2.176,-.082,.106,.124,0xf23f43),
                       (.238,2.227,-.077,.075,.075,0xff5750),
                       (.219,2.24,-.075,0,0,0xff6c57)],self.detail(5,7,9))
            self.turn([(0,1.732,-.037,.325,.335,0xbbabad),
                       (0,1.761,-.037,.364,.372,0xffeed2),
                       (0,1.846,-.042,.368,.367,0xfffffa),
                       (0,1.878,-.048,.331,.330,PEARL)],n,tilt=.32)
            self.round(.426,1.893,-.098,.116,.120,.116,PEARL,self.detail(5,7,9))
            return
        # The sailor cut uses a ribbon over a closed crown of hair.
        self.cylinder([(HEAD,0,1.756,-.041,.315,.320,.109,0xd3cec6,.78),
                       (HEAD,0,1.854,-.047,.329,.317,.078,0xffffff,.57),
                       (HEAD,0,1.957,-.054,.269,.267,.020,0xffffff,.31),
                       (HEAD,0,2.013,-.054,.156,.152,0,0xfffaf5,.16),
                       (HEAD,0,2.031,-.050,0,0,0,0xfffaf5,0)],n,HAIR,shine=.145)
        self.material=0
        self.joint=HEAD
        tint=SCARLET
        self.round(0,1.718,-.381,.082,.067,.087,tint,6)
        for side in (-1,1):
            self.bow(side,1.724,-.418,tint,.181)

    def bow(self,side,y,z,tint,width):
        p=(0,y,z)
        x=side*width
        front=1 if z>0 else -1
        a=(x,y+width*.50,z-.024*front)
        b=(x*.89,y-width*.45,z-.024*front)
        ridge=(x*.75,y+.009,z+.034*front)
        self.patch([p,a,ridge],light(tint,1.20))
        self.patch([a,b,ridge],light(tint,.72))
        self.patch([p,b,ridge],tint)
        self.patch([p,a,b],light(tint,.56))

    def jacket(self):
        # Preserve the base sleeve weights, shoulder cap and moving cuff.
        # Replace the original placket, collar and forearm bands.
        shirt=Orange(self.level)
        shirt.polo()
        def neutral(v):
            return shade(v,light(0xffffff,((v[4]>>16)+((v[4]>>8)&255))/503))
        self.faces[POLO].extend(tuple(map(neutral,t)) for t in shirt.faces[POLO])
        for tri in shirt.faces[0]:
            if any((v[3]&31) in (3,11,14) for v in tri):continue
            self.faces[0].append(tuple(shade(v,dye(v[4],self.shirt)) for v in tri))
        self.material=0
        for side in (-1,1):
            arm=10 if side<0 else 13
            self.joint=arm
            n=self.detail(5,6,8)
            if self.sailor or self.indigo:
                tint=NAVY if self.sailor else 0x503367
                self.turn([(side*.247,1.074,-.021,.086,.092,tint),
                           (side*.245,1.095,-.021,.090,.095,PEARL),
                           (side*.243,1.116,-.021,.093,.098,tint)],n,tilt=-.036)
            elif self.winter:
                self.joint=arm+1
                self.turn([(side*.288,.84,.051,.067,.071,0xd4c8b6),
                           (side*.284,.857,.044,.083,.086,PEARL),
                           (side*.277,.919,.022,.081,.085,0xfff8ec),
                           (side*.276,.938,.019,.063,.067,0xeee2cf)],n,tilt=.35)
            else:
                glove=INK if self.white else 0xf9f6f5
                self.joint=weighted(arm,arm+1,.85)
                self.turn([(side*.274,.964,-.002,.065,.075,glove),
                           (side*.267,1.006,-.014,.076,.081,light(glove,.83)),
                           (side*.265,1.026,-.017,.078,.083,glove)],n,tilt=.24)
        self.joint=3
        if self.sailor:
            for side in (-1,1):
                self.bow(side,1.178,.21,SCARLET,.125)
                self.patch([(side*.016,1.18,.216),(side*.069,1.109,.208),
                            (side*.037,1.042,.171),(0,1.083,.194)],0xbf1430)
            self.round(0,1.176,.224,.045,.039,.035,0xff3346,6)
        elif self.indigo:
            for side in (-1,1):
                self.patch([(side*.072,1.316,.057),(side*.163,1.265,.114),
                            (side*.104,1.16,.184),(side*.019,1.207,.185)],PEARL)
                self.patch([(side*.104,1.16,.184),(side*.019,1.207,.185),
                            (side*.106,1.197,.192)],0xcfabd4)
        elif self.winter:
            self.turn([(0,1.204,.004,.196,.171,0xcabaaf),
                       (0,1.233,.001,.222,.183,PEARL),
                       (0,1.28,-.007,.196,.15,0xfffdf2),
                       (0,1.321,-.021,.103,.096,0xffeed4)],self.detail(6,9,12),tilt=-.13)
        else:
            self.turn([(0,1.241,-.003,.182,.155,INK),
                       (0,1.299,-.014,.120,.102,INK),
                       (0,1.332,-.014,.104,.093,GRAPHITE)],self.detail(6,8,10),tilt=-.09)

    def skirt(self):
        # The short lining stays on the original hip/thigh blend. Each
        # side of the hem follows the nearer knee, meeting at centre.
        def lining(v):
            x,y,z,j,c,u,w=v
            return (round(x*.843),round(1780+(y-1780)*.774),round(z*.816),j,INK,0,0)
        self.faces[0].extend(tuple(map(lining,t)) for t in self.faces[KHAKI])
        self.faces[KHAKI]=[]
        self.material=KHAKI
        n=self.detail(8,12,24) if self.sailor else self.detail(8,10,14)
        hem=.545 if self.sailor else .578 if self.winter else .614
        flare=.303 if self.sailor else .289 if self.winter else .261
        last=None
        for t,y,rx,rz in [(0,.881,.200,.147),(.36,.762,.245,.177),
                          (.72,hem+.061,flare-.014,.207),(1,hem,flare,.222)]:
            if t==.72 and (not self.winter or self.far):continue
            row=[]
            for i in range(n+1):
                u=i/n
                x,z=sin(tau*(u-.5)),cos(tau*(u-.5))
                side=19 if x>0 else 16
                k=clamp((.787-y)/.201)
                j=weighted(1,side,k*.72)
                if abs(x)<.01 and t>.6:j=weighted(16,19,.5)
                fold=(.015 if self.close and self.sailor and i%2 else 0)*t
                c=light(0xffffff,.916+.086*z-.072*x-.113*(fold>0))
                row.append(self.vertex((x*(rx-fold),y,z*(rz-fold)),j,c,u,t))
            if last:self.join(last,row,False)
            last=row
        self.material=0
        self.joint=1
        if self.sailor:return
        tint=0x382633 if self.winter else 0x413644 if self.white else 0xe8e3de
        self.turn([(0,.811,0,.231,.172,light(tint,.78)),
                   (0,.890,0,.219,.169,tint)],self.detail(8,10,12))
        a=.066 if self.winter else .049
        for w,h,z,c in ((a,.047,.178,GOLD),(.53*a,.022,.184,tint)):
            self.patch([(-w,.851-h,z),(w,.851-h,z),(w,.851+h,z),(-w,.851+h,z)],c)

    def cargo(self):
        # Knee-length, split indigo shorts over the original thighs.
        self.faces[KHAKI]=[]
        n=self.detail(5,7,9)
        for side in (-1,1):
            thigh=16 if side<0 else 19
            hip=weighted(1,thigh,.26)
            self.cylinder([(thigh,side*.109,.449,.005,.111,.125,0,0xf6effb,1),
                           (thigh,side*.109,.502,.005,.121,.132,0,0xffffff,.808),
                           (hip,side*.110,.692,.005,.136,.149,0,0xffffff,.455),
                           (1,side*.089,.876,.002,.119,.140,0,0xebebfa,0)],
                          n,KHAKI,power=.72)
            self.material=0
            self.joint=thigh
            self.patch([(side*.246,.665,-.070),(side*.246,.671,.069),
                        (side*.238,.547,.059),(side*.238,.541,-.062)],0x50445d)
            self.patch([(side*.249,.671,-.072),(side*.25,.673,.074),
                        (side*.25,.619,.004)],0x77678b)
        self.joint=1
        self.turn([(0,.793,0,.226,.163,0x252135),
                   (0,.881,0,.211,.154,0x343044)],n+3)

    def shoes(self):
        for side in (-1,1):
            shin=17 if side<0 else 20
            foot=shin+1
            x=side*.103
            n=self.detail(5,6,8)
            heel=.113 if self.sailor else .171
            h=heel/.171
            upper=[(foot,x,.002,.046,.093,.163,0,0xf8f3ff,1),
                   (foot,x,.035,.046,.099,.173,.003,0xffffff,.786),
                   (foot,x,.104*h,.042,.098,.166,-.019,0xffffff,.530),
                   (foot,x,.145*h,.001,.088,.130,-.019,0xffffff,.270),
                   (foot,x,heel,-.018,.079,.100,.012,0xffffff,.012)]
            order=self.detail((0,1,4),(0,1,2,4),(0,1,2,3,4))
            self.cylinder([upper[i] for i in order],n,SHOE,.81,shine=.135,sole=True)
            tint=NAVY if self.sailor else INK if self.white or self.winter else 0xfff7f9
            self.material=0
            self.joint=foot
            lower=self.loop(x,heel-.035,-.021,.075,.089,tint,n)
            self.joint=shin
            high=.343 if self.sailor else .301 if self.winter else .389
            shaft=self.turn([(x,.207,-.034,.074,.090,tint),
                             (x,high-.039,-.029,.082,.094,tint),
                             (x,high,-.023,.082,.096,light(tint,.80)),
                             (x,high+.006,-.021,.052,.055,light(tint,.71))],n)
            self.join(lower,shaft[0])
            if self.winter:
                self.turn([(x,.244,-.034,.086,.098,0xb9acac),
                           (x,.286,-.028,.094,.108,PEARL),
                           (x,.332,-.021,.091,.102,0xfffff5)],n)


def garments(name):
    if name in DYES:
        palette=DYES[name]
        return [dye_mesh((ART/f).read_bytes(),palette) for f in MODELS],dye_pages(palette)
    models=[bytes(Tailor(name,level).compile()) for level in (2,1,0)]
    far=mesh_batches(models[-1])
    keep={v[:4] for t in far[SHOE] for v in t if v[1]<8}
    keep.update(v[:4] for t in far[KHAKI] for v in t if v[6]==31*32)
    # The wide sleeve needs all four cuff corners around the bare arm.
    # Dropping a corner exposes the upper skin ring on the Santa coat.
    keep.update(v[:4] for t in far[0] for v in t
                if v[3] in (10,13) and abs(v[1]/2048-1.076)<.005)
    models.append(sideline_mesh(far,goal=350,fixed=keep))
    return models,collection(name)


def validate(name,meshes,texture):
    """Catch a broken batch, changed portrait or open heel at any distance."""
    assert len(meshes)==len(MODELS)
    cloth={WRAP,POLO,KHAKI,SHOE}
    if name in ('ROCKET','ROCKET_WHITE'):
        assert set(texture)==cloth|{FACE,FACE+1}
        assert texture[FACE]!=texture[FACE+1]
    else:
        assert set(texture)<=cloth
    previous=2400
    for i,mesh in enumerate(meshes):
        stats={}
        parts=mesh_batches(mesh,stats=stats)
        assert stats['end']==len(mesh) and stats['vertices']<=2200
        triangles=sum(map(len,parts.values()))
        assert 250<triangles<previous,(name,i,triangles)
        previous=triangles
        check_soles(parts[SHOE],name)
        base=mesh_batches((ART/MODELS[i]).read_bytes())
        if i<3:assert parts[FACE]==base[FACE],name
        if name in DYES:
            def shape(groups):
                return [(m,v[:4],v[5:]) for m,triangles in groups.items()
                        for t in triangles for v in t]
            assert shape(parts)==shape(base)
        for material,triangles in parts.items():
            assert material in (0,2,4,5,6,7,8,9)
            for tri in triangles:
                for x,y,z,j,c,u,v in tri:
                    assert (j&31)<22 and ((j>>5)&31)<22 and c<0x1000000
                    assert 0<=u<=63*32 and 0<=v<=31*32
        at=0
        while at<len(mesh)-8:
            n,_,material,count=unpack_from('>4H',mesh,at)
            assert 0<n<=54 and 0<count<=288
            if material==HAIR:
                bones={unpack_from('>H',mesh,at+14+16*k)[0] for k in range(n)}
                assert n%2==0 and len(bones)==1
            at=(at+8+16*n+2*count+7)&~7


# A piece is one T3D draw batch. Preserve its index order, joints and UVs.
# A high source bit selects the corresponding Classic mesh at this distance.
CLASSIC=1<<31


def pieces(mesh):
    at=0
    while at<len(mesh)-8:
        n,_,_,count=unpack_from('>4H',mesh,at)
        end=(at+8+16*n+2*count+7)&~7
        assert n and count and end<=len(mesh)-8
        yield at,mesh[at:end]
        at=end
    assert mesh[at:]==bytes(8)


def shape(part):
    data=bytearray(part)
    for v in range(unpack_from('>H',part)[0]):
        data[16+16*v:20+16*v]=bytes(4)
    return bytes(data)


def dress(classic,bank,recipe):
    """Reassemble an unconverted mesh as an independent byte-for-byte check."""
    data=bytearray()
    at=0
    while True:
        src,length,dyes=unpack_from('>IHH',recipe,at)
        at+=8
        if not length:
            assert at==len(recipe)
            return bytes(data)+bytes(8)
        source=classic if src&CLASSIC else bank
        start=src&~CLASSIC
        part=bytearray(source[start:start+length])
        for _ in range(dyes):
            v=recipe[at]
            assert v<unpack_from('>H',part)[0]
            part[16+v*16:20+v*16]=b'\0'+recipe[at+1:at+4]
            at+=4
        data.extend(part)


def build():
    originals=[(ART/f).read_bytes() for f in MODELS]
    base=[{shape(b):(CLASSIC|at,b) for at,b in pieces(m)} for m in originals]
    bank=bytearray()
    shared={}
    pages={}
    looks={}
    capacity=0
    for name in (*STYLES,*DYES):
        meshes,texture=garments(name)
        validate(name,meshes,texture)
        recipes=[]
        capacity=max(capacity,sum((len(m)+15)&~15 for m in meshes))
        for lod,mesh in enumerate(meshes):
            recipe=bytearray()
            for _,part in pieces(mesh):
                key=shape(part)
                source=base[lod].get(key) or shared.get(key)
                if source is None:
                    source=shared[key]=(len(bank),part)
                    bank.extend(part)
                offset,donor=source
                # A recolour must be made entirely from the original parts.
                if name in DYES:assert offset&CLASSIC
                changes=bytearray()
                for i in range(unpack_from('>H',part)[0]):
                    at=16+16*i
                    if part[at:at+4]!=donor[at:at+4]:
                        changes.extend(bytes([i])+part[at+1:at+4])
                recipe.extend(pack('>IHH',offset,len(part),len(changes)//4))
                recipe.extend(changes)
            recipe.extend(bytes(8))
            assert dress(originals[lod],bank,recipe)==mesh,(name,lod)
            recipes.append(recipe)
        looks[name]=recipes,texture
    rows=[]
    longest=max((len(r)+15)&~15 for recipes,_ in looks.values() for r in recipes)
    fabrics=max(len(t) for _,t in looks.values())

    def add(data):
        bank.extend(bytes(-len(bank)%16))
        at=len(bank)
        bank.extend(data)
        return at

    for name,(recipes,texture) in looks.items():
        offsets=[add(recipe) for recipe in recipes]
        end=add(b'')
        for page in texture.values():
            assert len(page)==64*32*2
            if page not in pages:pages[page]=add(page)
        cloth=[pages.get(texture.get(mat),0) for mat in range(FACE,SHOE+1)]
        rows.append('    [OUTFIT_'+name+']={{'+','.join(map(str,offsets))+'},{'+','.join(map(str,cloth))+'},'+str(end)+'},')
    rows.append('};')
    bank.extend(bytes(-len(bank)%16))
    rows[:0]=['// Generated by tools/boutique_models.py.',
              f'enum {{ OUTFIT_BYTES={capacity}, OUTFIT_BANK_BYTES={len(bank)},',
              f'       OUTFIT_LIST={longest}, OUTFIT_PAGES={fabrics} }};',
              'static const Outfit outfits[OUTFIT_COUNT]={']
    assert all((ART/f).read_bytes()==m for f,m in zip(MODELS,originals))
    return bytes(bank),('\n'.join(rows)+'\n').encode('ascii')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    bank,directory=build()
    for path,data in ((ART/'outfits.bin',bank),(ART.parent/'src/outfit_bank.inc',directory)):
        if args.check:assert path.read_bytes()==data,path
        else:path.write_bytes(data)
    print(f'{len(STYLES)} cuts and {len(DYES)} dyes at four distances, {len(bank):,} bytes')


if __name__=='__main__':
    main()
