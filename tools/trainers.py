"""Make the five outdoor NPCs from the supplied trainer models and IW palettes.

python tools/trainers.py /path/to/Youngster.zip /path/to/Lass.zip

The near and distant meshes share one bind pose. Each person uses a 64x32
clothing page and 64x32 neutral, blinking and speaking expressions. The three
expressions share a projection, so the mouth never changes the eye direction.
"""
from functools import lru_cache
from io import BytesIO
from math import sin,cos,tau
from pathlib import Path
import re
from struct import pack
import sys
import xml.etree.ElementTree as ET
from zipfile import ZipFile
import numpy as np
from PIL import Image

from library import library
from rig import BASE, JOINT, weighted, weights, CHIN
from characters.cast import Model, CAST, ART, light, channels, color, BODY, LEG_L, LEG_R, FOOT_L, FOOT_R
from convert_explorer import (FIELD, FAR, arms, simplify, unit, restore_uv, weld_uv,
                              bake_expression, face_uv, rgba5551)

SOURCE=library('reference/islanders')
WHITE=0xfff8ec


@lru_cache(maxsize=1)
def read_colors():
    palettes={}
    for name in ('youngster','lass','cooltrainer_m','fisher'):
        a=np.fromfile(SOURCE/(name+'.gbcpal'),dtype='<u2').astype(int)
        palettes[name]=np.column_stack([((a>>bit)&31)*255//31 for bit in (0,5,10)])
    day=(SOURCE/'npc_sprites.pal').read_text().split('; day')[1].split('; nite')[0]
    for row in day.splitlines():
        if 'RGB' in row:
            values,tag=row.split(';')
            palettes[tag.strip()]=np.array([int(v) for v in re.findall(r'\d+',values)]).reshape(-1,3)*255//31
    return palettes
SKIN=[0,0xffd2b3,0xe6a075,0xffdac5,0xf0b698,0xffd8be]
HAIR=[0,0x292335,0x422d2c,0x202340,0x3c2426,0x202033]

class Source:
    def __init__(self,path,*,first_variant=False):
        with ZipFile(path) as z:
            # The standard DAE in both archives is Y-up and already in bind pose.
            file=next(n for n in z.namelist() if n.endswith('.dae') and 'OpenCollada' not in n)
            root=ET.fromstring(z.read(file))
            for el in root.iter(): el.tag=el.tag.split('}')[-1]
            self.bind={}
            skin=root.find('.//skin')
            if skin is not None:
                aliases={n.get('sid'):n.get('name') for n in root.findall('.//node') if n.get('type')=='JOINT'}
                joint_sources={s.get('semantic'):s.get('source') for s in skin.findall('joints/input')}
                lists={'#'+s.get('id'):list(s)[0].text for s in skin.findall('source')}
                names=lists[joint_sources['JOINT']].split()
                matrices=np.fromstring(lists[joint_sources['INV_BIND_MATRIX']],sep=' ').reshape(-1,4,4)
                for key,mat in zip(names,matrices):
                    self.bind[aliases.get(key,key)]=np.linalg.solve(mat[:3,:3],-mat[:3,3])
            self.girl='miniskirt' in file
            self.tex={}
            for n in z.namelist():
                if n.endswith('_col.png'):
                    key=n.rsplit('_',2)[-2]
                    # Several trainer archives contain alternate hair and
                    # uniform palettes. Retain the requested paired set.
                    if first_variant and key in self.tex:continue
                    self.tex[key]=np.asarray(Image.open(BytesIO(z.read(n))).convert('RGB'),np.float32)
        self.model={}
        for g in root.findall('.//geometry'):
            name=g.get('id').split('00_')[1].split('Skin')[0]
            m=g.find('mesh')
            # Different Collada exporters may put a second UV stream ahead
            # of map 1, or export the UVs as three-component vectors.
            arrays={'#'+s.get('id'):np.fromstring(s.findtext('float_array'),sep=' ').reshape(
                -1,int(s.find('.//accessor').get('stride'))) for s in m.findall('source')}
            vertices=m.find('vertices')
            arrays['#'+vertices.get('id')]=arrays[vertices.find("input[@semantic='POSITION']").get('source')]
            self.model[name]=[]
            for q in m.findall('polylist')+m.findall('triangles'):
                if q.tag=='polylist':assert set(q.findtext('vcount').split())=={'3'}
                stride=1+max(int(s.get('offset')) for s in q.findall('input'))
                idx=np.fromstring(q.findtext('p'),dtype=np.int32,sep=' ').reshape(-1,3,stride)
                def stream(attr):
                    field=q.find("input[@semantic='%s']"%attr)
                    return arrays[field.get('source')][idx[:,:,int(field.get('offset'))]]
                self.model[name].append((stream('VERTEX'),stream('TEXCOORD')[:,:,:2],stream('NORMAL'),
                                          q.get('material').split('_')[0]))
        self.lo=117.6 if self.girl else 66.
        self.height=24.6 if self.girl else 22.8
        self.width=32.0 if self.girl else 31.

    def face_pos(self,p):
        x,y,z=p.transpose(2,0,1)
        return np.stack((x*33/self.width,-z,95.55+(y-self.lo)*25.3/self.height),axis=2)

    def expression(self,role,state):
        # Use the top (neutral) pair and the shut pair. Do not use the
        # brows and reactions from the alternate rows in the atlas.
        row=2 if state==1 else 0
        eye=self.tex['eye'][row*256:row*256+256,:512]
        chart=[]
        for xyz,tex,n,material in self.model['face']:
            if material=='eye':tex=(tex-[0,1.75])*[2,4]
            chart.append((self.face_pos(xyz),tex,material=='eye'))
        buf=bake_expression(chart,self.tex['skin'],eye)
        data=np.frombuffer(buf,'>u2').reshape(32,64).astype(int)
        rgb=np.stack([((data>>bit)&31)*255/31 for bit in (11,6,1)],axis=2)
        yy,xx=np.mgrid[:32,:64]
        # Color the facial skin without tinting sclera or pupils.
        source=np.array([248,216,200] if self.girl else [255,211,180])
        target=np.array(channels(SKIN[role]))
        flesh=(rgb[:,:,0]-rgb[:,:,2]>14)&(rgb[:,:,0]>99)
        rgb[flesh]*=target/source
        if self.girl:
            iris=(rgb[:,:,0]-rgb[:,:,1]>7)&(rgb[:,:,2]-rgb[:,:,1]>2)&(rgb[:,:,0]<171)
            rgb[iris]*=([.76,.92,1.19] if role==3 else [1.12,1.06,.92])
        # Replace the sub-texel separation of the model's lips with a single
        # curve. At field scale it stays readable even from a profile.
        u=(xx-31.5)/(5.0 if self.girl else 5.45)
        lip=25 if self.girl else 24
        clean=(abs(u)<2.01)&(abs(yy-lip)<3.05)
        rgb[clean]=target*.974
        d=yy-lip+.59*u*u
        mask=np.clip(1.-abs(d),0,1)*np.clip((1.10-abs(u))*6,0,1)
        rgb=rgb*(1-mask[...,None])+[115,53,51]*mask[...,None]
        if role in (2,4):
            # Smaller eyes, squarer brows and a little stubble on the fisher.
            l=abs(xx-31.5)
            lids=(l>6)&(l<21)&(yy>=9)&(yy<22)
            sy=(np.rint(15.+(yy-15.)*(1.31 if role==4 else 1.45))).astype(int)
            rgb[lids]=rgb[sy[lids],xx[lids]]
            if role==2:
                stubble=((abs(xx-31.5)*.40+yy>26)&(yy>23)&(l<14)&(abs(u)>1.2))|((yy>27)&(l<8))
                rgb[stubble]*=.83
                rgb[stubble&((xx+yy*3)%5==1)]*=.77
        if state==2:
            mouth=(u*.794)**2+((yy-lip)/1.96)**2
            rgb[mouth<1]=[89,30,47]
            rgb[(mouth<.76)&(yy>lip)]=[234,113,100]
        return rgba5551(rgb)

    def fabric(self,role):
        """Keep the woven shading and seams in the supplied UV atlas."""
        palette=read_colors()
        t=self.tex['body'].copy()
        r,g,b=t.transpose(2,0,1)
        y,x=np.mgrid[:1024,:1024]/1024
        def dye(mask,pigment,base):
            l=t[mask].mean(axis=-1,keepdims=True)
            t[mask]=np.clip(l/base,0.,1.46)*np.asarray(pigment)
        if self.girl:
            # White blouse with a blue pinafore and ribbon, as in the GBC
            # Lass portrait. Use the overworld blue on the northern skirt.
            navy=palette['lass'][2]
            blue=navy if role==3 else .80*navy+.20*palette['blue'][2]
            strap=(g-r>4)&(g-b>-6)
            bow=(r-g>37)&(y<.57)
            dye(strap,blue*.89,105)
            dye(bow,blue*1.17,128)
            dye((y>.61)&(x>.06)&(x<.94)&(y<.99),blue,113)
            dye((y<.41)&(abs(x-.5)<.222)&(~strap),[236,242,251],220)
            t[(y>.862)&(y<.90)]=blue*.80
            t[y>.903]=blue*.55
        else:
            # Youngster: forward blue cap, white tee, dark shorts, white
            # socks and the original blue trainers.
            cap=(y>.492)&(b-r>15)
            blue=palette['youngster'][2]
            dye(cap,blue,117)
            dye((y<.32)&(r-b>62),[226,232,250],199)
            t[(y<.318)&(x>.23)&(x<.694)] = [244,245,248]
            dye((y>.329)&(y<.503)&(r-b>8),blue*.84,147)
        t=t.reshape(32,32,64,16,3)
        return rgba5551(.91*t.mean((1,3))+.09*t.min((1,3)))

def gather(src,part,subset=None):
    rows=[]
    for p,uv,n,kind in src.model[part]:
        if subset is not None:
            keep=subset(p.mean(1))
            p,uv,n=p[keep],uv[keep],n[keep]
        rows.append((p,uv,n))
    return [np.concatenate(q) for q in zip(*rows)]

def reduce_piece(data,count,uv_chart=False):
    """Reduce each garment separately. Keep the original UV chart boundaries."""
    source,tex,normals=data
    points,indices=np.unique(source.reshape(-1,3).round(4),axis=0,return_inverse=True)
    indices=indices.reshape(-1,3).astype(np.int32)
    points,indices=simplify.simplify(points,indices,target_count=min(count,len(indices)))
    if not len(points):raise ValueError('Part was simplified to zero vertices')
    old=source.reshape(-1,3)
    nearest=np.concatenate([np.square(q[:,None]-old).sum(2).argmin(1)
                            for q in np.array_split(points,len(points)//72+1)])
    n=unit(normals.reshape(-1,3)[nearest])[indices]
    p=points[indices]
    if uv_chart:
        t=restore_uv(source,tex,p,True)
        t=weld_uv(p,t.clip(0,1))
    else:t=np.zeros((*p.shape[:2],2))
    return p,t,n

def grey(v):
    a=int(min(255,max(0,v*255+.5)))
    return a*0x010101

def add_head(m,src,role,far):
    """Project a single expression over a decimated jaw, brow and ears."""
    p,t,n=reduce_piece(gather(src,'face'),51 if far else 122)
    t=face_uv(src.face_pos(p)).clip(0,1)
    girl=src.girl
    w=.0184 if girl else .01865
    h=.0168 if girl else .0183
    if role==2:w*=1.066
    if role==4:w*=.947
    def head(point):
        x,y,z=point
        return (x*w,CHIN+(y-src.lo)*h-(.025 if role>0 else 0),z*w)
    m.material=1
    m.joint=JOINT['Head']
    for tri,uv,lights in zip(p,t,n):
        v=[]
        for point,(s,r),l in zip(tri,uv,lights):
            # Keep the skin even across the triangle boundaries. The cheek
            # shadow and nose come from the expression page.
            shade=grey(.97+.03*max(0,l@[-.35,.61,.68]))
            v.append(m.point(head(point),shade,63*s,31*(1-r)))
        m.triangle(*v)
    m.material=0
    # The Youngster's cap was worn backwards. Exclude the separate lock
    # that originally protruded through its front opening.
    cut=None if girl else lambda c:c[:,1]<87.
    p,t,n=reduce_piece(gather(src,'hair',cut),(58 if girl else 38) if far else (167 if girl else 118))
    hair=HAIR[role]
    for tri,normals in zip(p,n):
        verts=[]
        for q,l in zip(tri,normals):
            x,y,z=head(q)
            if girl:
                # Pull the bob into the tie at the back. Keep the temple
                # locks and bangs clear of the expressive area.
                taper=max(0,1.658-y)
                x*=1.-.92*taper
                if z<-.025:z=-.025+(z+.025)*(1.-.53*taper)
                # The source bob also has two strands over the collar.
                # Sweep those around the temples, clear of the mouth.
                if y<1.592 and z>0:
                    side=-1 if x<0 else 1
                    x=side*max(abs(x),.251-max(0,1.56-y)*.127)
                    z=min(z,.112)
                y+=taper*(.529 if z<.065 else .443)
            if role==2 and y>1.75:y=1.75+(y-1.75)*.53
            tone=light(hair,1.13+.27*l[1]+.19*l[2]-.156*l[0])
            verts.append(m.point((x,y,z),tone))
        m.triangle(*verts)
    if role==1:
        m.material=2
        p,t,n=reduce_piece(gather(src,'cap'),36 if far else 98,True)
        for tri,uv,normals in zip(p,t,n):
            verts=[]
            for q,(u,v),l in zip(tri,uv,normals):
                x,y,z=head(q)
                # The GBC Youngster wears the bill to the front.
                verts.append(m.point((-x,y+.019,-z-.102),grey(.88+.19*l[1]+.09*l[0]),u*63,(1-v)*31))
            m.triangle(*verts)
    if girl: ponytail(m,role,far)
    else: crown(m,role,far)

def ponytail(m,role,far):
    """Large tied fall of dark hair and the Lass portrait's blue ribbon."""
    m.material=0
    m.joint=JOINT['Head']
    hair=HAIR[role]
    tie=0x405bdb if role==3 else 0x5471e6
    # A ribbon that follows the crown from temple to temple.
    def band(i,dz):
        a=(i-5)*.282
        return (.324*sin(a),1.65+.349*cos(a),-.037+dz)
    if not far:
        for i in range(10):
            m.patch([band(i,-.037),band(i+1,-.037),band(i+1,.037),band(i,.037)],light(tie,1+.13*cos(i)))
    m.round(0,1.857,-.336,.132,.132,.112,tie,count=4 if far else 6)
    m.joint=JOINT['Ponytail']
    q=.091 if role==3 else -.087
    n=6 if far else 9
    # The fall thickens just past the tie and then bends out above the tip.
    rings=[(.34*q,2.006,-.457,0,0,light(hair,1.55)),
           (.53*q,1.961,-.461,.172,.168,light(hair,1.51)),
           (.70*q,1.826,-.501,.239,.215,light(hair,1.18)),
           (.82*q,1.581,-.573,.228,.184,hair),
           (.93*q,1.369,-.586,.183,.131,light(hair,.89)),
           (q,1.245,-.528,.105,.08,light(hair,1.1)),
           (q,1.189,-.409,0,0,light(hair,.71))]
    m.turn([rings[i] for i in (0,2,4,6)] if far else rings,n)
    if not far:
        for s in [-1,1]:
            m.turn([(.68*q+s*.152,1.635,-.54,.091,.154,light(hair,1.22)),
                    (q+s*.135,1.413,-.593,.091,.115,hair),
                    (q+s*.079,1.22,-.469,0,0,light(hair,.75))],5)
        m.joint=JOINT['Head']
        m.round(.082,1.94,-.348,.072,.063,.058,light(tie,1.47),4)

def crown(m,role,far):
    # Add the crown under the cut-out cap, plus a swept fringe on the
    # traveler. These replace the portions the source hid under its cap.
    m.material=0
    m.joint=JOINT['Head']
    hair=HAIR[role]
    w=1.06 if role==2 else .957 if role==4 else 1.
    shape=[(0,1.594,-.111,.265*w,.174,hair),
           (0,1.70,-.071,.314*w,.312,hair),
           (0,1.826,-.067,.293*w,.307,light(hair,1.25)),
           (0,1.949,-.055,.242*w,.258,light(hair,1.39)),
           (0,2.008,-.056,0,0,light(hair,1.51))]
    if role!=4:
        shape=[(x,1.609+(y-1.609)*.79,z,r*.982,d*.96,c) for x,y,z,r,d,c in shape]
    m.turn(shape[::2] if far else shape,6 if far else 10)
    if role!=4:return
    # Swept rectangular locks follow the dark hair in the overworld sprite.
    def lock(a,b,t,y):
        def p(angle,y,r,lit):
            return m.point((r*sin(angle),y,r*cos(angle)-.052),light(hair,lit))
        top=p(b,1.926,.274,1.63)
        low=p(b,1.776,.332,1.34)
        back=p(a,1.801,.315,1.06)
        tip=p(t,y,.307,.85)
        mid=p((a+b)*.5,1.793,.372,1.55)
        for tri in [(top,mid,low),(low,mid,tip),(tip,mid,back),(top,mid,back)]:
            m.triangle(*tri)
    for args in [(-1.32,-.86,-1.20,1.535),(-1.14,-.375,-.99,1.64),
                 (-.67,.207,-.73,1.681),(-.234,.592,-.202,1.635),
                 (.335,.837,.272,1.694),(.64,1.265,1.21,1.532)]:
        lock(*args)
    if not far:
        for x,z,a,b in [(-.108,.069,-.273,.165),(.072,.074,.013,.218),(.157,-.085,.279,-.13)]:
            m.turn([(x,1.885,z,.139,.127,light(hair,1.28)),(a,2.044,z+b*.3,0,0,light(hair,1.6))],5)

def clothe(m,src,role,part,count,selector=None,raw=False):
    """Adapt T-pose clothing to the relaxed shoulder and elbow pivots."""
    girl=src.girl
    p,t,n=reduce_piece(gather(src,part,selector),count,not raw)
    m.material=0 if raw else 2
    levels=([0,8,16.31,36,56,64,79,106,117.7,124] if girl else
            [0,4.3,8.78,17,24.5,27.1,37,59.5,66,70])
    heights=([0,.10,.199,.424,.61,.69,.866,1.227,1.364,1.45] if girl else
             [0,.099,.191,.423,.553,.613,.857,1.227,1.364,1.45])
    coords=np.interp(p[:,:,1],levels,heights)
    for tri,uv,normals,heights in zip(p,t,n,coords):
        corners=[]
        for (x,y,z),(u,v),l,b in zip(tri,uv,normals,heights):
            side=-1 if x<0 else 1
            index=16 if x<0 else 19
            if girl:
                a=x*(.016 if y<80 else .017)
                c=z*.0167
                if y>=95 and abs(x)>11:
                    a=side*(.177+(abs(x)-11)*.006)
                    b-=.095*(abs(x)-11)/8
                if y<20:a=x*.0172
            else:
                a=x*.0211
                c=z*.0202
                if y>51 and abs(x)>10:
                    a=side*(.196+.006*(abs(x)-10))
                    b-=.088*(abs(x)-10)/5.76
            if .859<b<1.34:
                # A shallow ribcage arc behind the sleeve heads.
                rib=max(0.,1-abs(1.174-b)*3.7)
                a*=1+(.136 if girl else .05)*rib
                c+=max(0,c)*rib*(.10 if girl else .045)
                if b>1.242:b+=.024
            xyz=(a,b,c)
            if b<.161: m.joint=index+2
            elif raw or part in ('socks','leg'):
                m.joint=weights('leg',xyz,LEG_L if a<0 else LEG_R)
            elif b>1.061 and abs(a)>.164:
                arm=10 if a<0 else 13
                clav=8+(a>0)
                m.joint=weighted(clav,arm,.58+(abs(a)-.225)*3.5+(1.194-b)*2.4)
            elif b<.86 and not girl:
                m.joint=weighted(index,1,(b-.655)/.152)
            elif b<.822 and girl:
                # Keep the pleats attached to the waist with a little
                # influence from the outer thighs at the bottom edge.
                m.joint=weighted(1,index,max(0,.789-b)*min(1,abs(a)*5)*1.54)
            else:m.joint=weights('local',xyz,BODY)
            lum=l@[-.47,.69,.55]
            if girl and .545<b<.82:
                v=max(.132,min(.325,v))
                u=max(.14,min(.86,u))
            tint=light(SKIN[role],.972+.045*lum) if raw else grey(.886+.119*lum)
            corners.append(m.point(xyz,tint,63*u,31*(1-v)))
        m.triangle(*corners)

def limbs(m,role,far):
    m.material=0
    m.joint=JOINT['Neck']
    m.turn([(0,1.19,0,.078,.076,light(SKIN[role],.9)),
            (0,1.444,.012,.081,.082,SKIN[role])],5 if far else 7)
    # Use the same ring layout as the explorer to keep the elbows and wrists
    # round even after most of the source finger geometry has been removed.
    arms(m,FAR if far else FIELD,SKIN[role],sleeved=True)

def base_actor(src,role,far):
    m=Model()
    add_head(m,src,role,far)
    limbs(m,role,far)
    def piece(part,near,away,subset=None,raw=False):
        clothe(m,src,role,part,away if far else near,subset,raw)
    if role==1:
        piece('tops',154,46)
        piece('bottoms',80,30)
        piece('leg',66,27,raw=True)
        piece('socks',30,16)
        piece('shoes',72,29)
    elif src.girl:
        piece('tops',229,64,lambda c:c[:,1]>24)
        # The lining duplicates the skirt hem. Preserve the fitted outer
        # mesh and let its final edge carry the darker hem color.
        piece('tops',88,29,lambda c:c[:,1]<24)
        piece('body',90,32,lambda c:c[:,1]<84,True)
    else:
        grown_up(m,role,far)
    if role in (1,3,5): shirt_details(m,role,far)
    return m


def shirt_details(m,role,far):
    girl=role!=1
    m.material=0
    blue=0x293c87 if girl else 0x224ba5
    cotton=0xfffefa
    for side in (-1,1):
        arm=10 if side<0 else 13
        collar=8+(side>0)
        lower=1.122 if girl else 1.074
        wrist=side*(.256 if girl else .261)
        sleeves=[
            (arm,(wrist,lower,-.023,.076,.08,blue)),
            (arm,(wrist,lower+.018,-.023,.084,.087,light(blue,1.31))),
            (arm,(side*.246,lower+.024,-.022,.087,.093,light(cotton,.91))),
            (weighted(arm,collar,.26),(side*.226,1.217,-.017,.094,.113,cotton)),
            (weighted(arm,collar,.74),(side*.187,1.275,-.01,.076,.091,cotton)),
            (collar,(side*.14,1.299,-.007,.045,.055,cotton)),
            (collar,(side*.126,1.306,-.003,0,0,light(cotton,.9)))]
        last=None
        for j,(joint,row) in enumerate(sleeves):
            if (far and j in (1,3,4,5)) or (not far and j==5):continue
            m.joint=joint
            strip=m.loop(*row,count=4 if far else 5,tilt=.075)
            if last:m.join(last,strip)
            last=strip
    m.joint=JOINT['Chest']
    if girl:
        for side in (-1,1):
            m.patch([(0,1.173,.207),(side*.113,1.311,.047),
                     (side*.19,1.268,.072),(side*.14,1.204,.14)],blue)
            m.patch([(0,1.165,.209),(side*.183,1.24,.103),(side*.13,1.174,.153)],0x3956c4)
            m.patch([(side*.138,1.307,.045),(side*.191,1.286,-.059),
                     (side*.132,1.131,-.153),(0,1.113,-.161),(0,1.278,-.097)],blue)
        if not far:
            # The blouse is deepest at the base of the collar. Lay the
            # two ribbon tails on its slope so no isolated tips poke out.
            for side in (-1,1):
                m.patch([(0,1.180,.211),(side*.032,1.171,.208),
                         (side*.060,1.098,.182),(side*.017,1.113,.191)],
                        0x354cb8 if side<0 else 0x293c87)
            m.patch([(-.027,1.179,.214),(0,1.201,.194),(.027,1.179,.214),(0,1.154,.215)],WHITE)
    else:
        # Crew neck and solid white tee above the blue shorts.
        m.turn([(0,1.249,.003,.119,.12,blue),(0,1.29,-.002,.116,.106,0x3860b5),
                (0,1.297,-.005,.076,.078,0x1c326d)],6 if far else 8)
        if not far:
            m.patch([(.068,1.143,.18),(.129,1.143,.143),(.129,1.09,.149),
                     (.101,1.067,.171),(.067,1.09,.181)],0x2d4d98)

def grown_up(m,role,far):
    """Wardrobe for the fisher and the red-jacketed Route 49 trainer."""
    fisher=role==2
    skin=SKIN[role]
    palette=read_colors()
    top=color(*(palette['fisher'][2] if fisher else palette['cooltrainer_m'][2]*.79+palette['red'][2]*.21))
    pants=0x3b5167 if fisher else 0x75323a
    m.material=0
    ns=5 if far else 10
    if fisher:
        m.joint=JOINT['Head']
        # Dark watch cap with a turned-up edge.
        m.turn([(0,1.738,-.034,.334,.318,0x162e42),
                (0,1.768,-.034,.354,.344,top),
                (0,1.851,-.045,.354,.339,0x4b7993),
                (0,1.866,-.046,.329,.311,0x1a3f54),
                (0,1.976,-.045,.256,.231,top),
                (0,2.02,-.032,0,0,0x6792a9)],ns+2,tilt=.063)
        m.patch([(-.073,1.792,.313),(.073,1.792,.313),(.073,1.85,.308),(-.073,1.85,.308)],WHITE)
    m.joint=JOINT['Hips']
    def rings(rows,n=ns,cap=False):
        prev=None
        for joint,row in rows:
            m.joint=joint
            ring=m.loop(*row,count=n,shift=tau/(2*n),power=.84)
            if prev:
                m.join(prev,ring)
            elif cap:
                for k in range(1,n-1):m.triangle(ring[0],ring[k],ring[k+1])
            prev=ring
    width=.24 if fisher else .201
    rings([(1,(0,.748,0,width,.148,0x334852 if fisher else pants)),
           (1,(0,.821,0,width*.94,.148,0x3c2b39)),
           (2,(0,.846,0,width*1.1,.153,top)),
           (weighted(2,3,.37),(0,1.027,.008,width*1.096,.162,light(top,1.22))),
           (3,(0,1.207,0,.249,.137,light(top,1.21))),
           (3,(0,1.284,-.018,.184,.108,light(top,1.4))),
           (3,(0,1.301,0,.061,.077,WHITE))])
    half=.086 if fisher else .057
    m.joint=JOINT['Chest']
    m.patch([(-half,1.27,.097),(half,1.27,.097),(half,1.15,.151),(-half,1.15,.151)],WHITE)
    m.patch([(-half,1.15,.151),(half,1.15,.151),(half,1.025,.18),(-half,1.025,.18)],0xfff5e9)
    m.joint=JOINT['Spine']
    m.patch([(-half,1.025,.18),(half,1.025,.18),(half,.84,.155),(-half,.84,.155)],0xfce2c4)
    m.joint=JOINT['Chest']
    for side in (-1,1):
        m.patch([(0,1.211,.139),(side*.115,1.31,.087),(side*.188,1.236,.102),
                 (side*.076,1.154,.162)],light(top,1.6))
        if fisher and not far:
            m.joint=2
            m.patch([(side*.101,1.013,.168),(side*.208,.981,.13),(side*.203,.89,.134),
                     (side*.114,.903,.177)],light(top,1.48))
            m.joint=3
    for side in (-1,1):
        x=side*.103
        arm=10 if side<0 else 13
        thigh=16 if side<0 else 19
        shin,foot=thigh+1,thigh+2
        sleeve=WHITE if fisher else top
        rings([(arm,(side*.264,1.083,-.019,.084,.093,0xc0b8b4 if fisher else 0x683335)),
               (arm,(side*.255,1.119,-.021,.096,.098,sleeve)),
               (arm,(side*.224,1.226,-.028,.101,.104,sleeve)),
               (weighted(arm,8+(side>0),.7),(side*.184,1.278,-.031,.049,.06,light(sleeve,1.11))),
               (8+(side>0),(side*.167,1.29,-.031,0,0,sleeve))],4 if far else 6)
        if not fisher:
            rings([(arm+1,(side*.284,.88,.036,.061,.064,0x722332)),
                   (arm+1,(side*.278,.93,.006,.077,.075,top)),
                   (weighted(arm,arm+1,.47),(side*.266,1.04,-.017,.08,.08,top)),
                   (arm,(side*.259,1.118,-.02,.084,.088,light(top,1.19)))],4 if far else 6)
        tr=WHITE if fisher else light(pants,1.32)
        rows=[(shin,(x,.116,-.005,.099,.102,0x392b37 if fisher else pants)),
              (shin,(x,.293,-.008,.102,.097,0x624735 if fisher else pants)),
              (shin,(x,.302,-.008,.108,.102,0xa76f35 if fisher else top)),
              (shin,(x,.325,-.008,.099,.10,skin if fisher else top)),
              (weighted(shin,thigh,.55),(x,.425,.005,.092,.089,skin if fisher else top)),
              (thigh,(x,.514,0,.108,.111,tr)),
              (thigh,(x,.589,0,.12,.138,tr)),
              (weighted(thigh,1,.72),(x,.779,0,.124,.135,tr))]
        if far: rows=rows[::3]+rows[-1:]
        rings(rows,4 if far else 6)
        shoe=0x744832 if fisher else 0x472738
        rings([(foot,(x,.004,.048,.099,.177,0x342333)),
               (foot,(x,.052,.048,.105,.183,shoe if fisher else WHITE)),
               (foot,(x,.111,.026,.101,.164,shoe)),
               (foot,(x,.148,-.018,.087,.101,light(shoe,1.23))),
               (foot,(x,.151,-.018,0,0,shoe))],5 if far else 7,True)

def main():
    if len(sys.argv)!=3: raise SystemExit(__doc__)
    assets={s.girl:s for s in [Source(arg) for arg in sys.argv[1:]]}
    if len(assets)!=2:raise ValueError('Supply both the Youngster and the Lass')
    models=[bytearray(),bytearray()]
    offsets=[[0]*6 for _ in models]
    faces=bytearray()
    fabrics=bytearray()
    for role,(name,scale) in enumerate(CAST[1:],1):
        src=assets[role in (3,5)]
        for state in range(3):
            faces.extend(src.expression(role,state))
        fabrics.extend(src.fabric(role))
        for level in (0,1):
            m=base_actor(src,role,bool(level))
            offsets[level][role-1]=24+len(models[level])
            mesh=m.compile()
            models[level].extend(mesh)
            print('%-14s %s %4d tris %6d bytes'%(name,'far' if level else 'near',sum(map(len,m.faces)),len(mesh)))
    for data,index,name in zip(models,offsets,('cast','cast_far')):
        (ART/(name+'.mesh')).write_bytes(pack('>6I',*index)+data)
    (ART/'faces.rgba16').write_bytes(faces)
    (ART/'outfit.rgba16').write_bytes(fabrics)
    (BASE/'src'/'cast_data.h').write_text('// Generated by tools/trainers.py\n#pragma once\n'+
        'static const float actor_scale[]={1.f,'+','.join('%.4ff'%s for _,s in CAST[1:])+'};\n')

if __name__=='__main__':main()
