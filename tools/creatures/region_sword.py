"""Fit the supplied Sword/Shield Alolan foxes and Galarian Zigzagoon."""
import re
from zipfile import ZipFile

import numpy as np
from PIL import Image

from keep_variants import WORK
from .sword_source import Source
from .variant_source import sources
from . import variant_motion as vm
import variant_models as rig

TARGET={432:645,433:821,443:735}


def motion(text):
    names=[];parents=[]
    for i,name,p in re.findall(r'^(\d+) "([^"]+)" (-?\d+)',text,re.M):
        assert int(i)==len(names)
        names.append(name);parents.append(int(p))
    lines=text.split("skeleton",1)[1].split('end',1)[0]
    blocks=re.split(r'time \d+',lines)[1:]
    values=np.array([np.fromstring(b,sep=' ').reshape(-1,7)for b in blocks])
    assert (values[:,:,0]==np.arange(len(names))).all()
    x,y,z=values[:,:,4:].transpose(2,0,1)
    sx,sy,sz=np.sin((x,y,z))
    cx,cy,cz=np.cos((x,y,z))
    a=np.zeros((*x.shape,4,4))
    a[:,:,0,:3]=np.stack((cz*cy,cz*sy*sx-sz*cx,cz*sy*cx+sz*sx),2)
    a[:,:,1,:3]=np.stack((sz*cy,sz*sy*sx+cz*cx,sz*sy*cx-cz*sx),2)
    a[:,:,2,:3]=np.stack((-sy,cy*sx,cy*cx),2)
    a[:,:,3,3]=1
    a[:,:,:3,3]=values[:,:,1:4]/100
    for j,p in enumerate(parents):
        if p>=0:a[:,j]=a[:,p]@a[:,j]
    return names,a


def vulpix(src):
    # The SMD files are in Y-up centimetres, even when the COLLADA
    # exporter has written a Z-up bind mesh. Match the original pivots.
    archive=WORK/sources()[432][0]['file']
    takes={}
    with ZipFile(archive) as z:
        for path in z.namelist():
            if not path.endswith('.smd'):continue
            key=path.split('/')[-1].split('.')[0]
            names,a=motion(z.read(path).decode('utf8'))
            internal=[src.original[s]for s in names]
            if key.startswith('anim_'):takes[int(key[5:])]=a
            else:
                bind=a[0]
                joints=internal
    assert max(np.linalg.norm(src.bones[n][:3,3]-p[:3,3])for n,p in zip(joints,bind))<1.e-4
    out={}
    for k in (0,2,7,30,31,76):
        skin=takes[k]@np.linalg.inv(bind)
        out[k]={n:skin[:,j]for j,n in enumerate(joints)}
    return out


def recolor(src):
    # The supplied fox archives carry only the ordinary diffuse maps.
    # Retain luminance and detail, then move the cool fur into the
    # lavender and rose colors of IslandWalker's shiny sprite.
    for k,img in src.pages.items():
        pix=np.array(img.convert('RGBA'))
        rgb=pix[:,:,:3].astype('f8')
        red,green,blue=rgb.transpose(2,0,1)
        tone=np.maximum(0,blue-red)
        change=rgb.copy()
        change[:,:,0]+=tone*1.34
        change[:,:,1]-=tone*.64
        change[:,:,2]-=tone*.14
        change[:,:,0]+=8*(blue>190)
        if src.iw==433:
            change[:,:,1]-=3*(blue>190)
            change[:,:,0]-=13*(blue>190)
            change[:,:,2]+=4*(blue>175)
        else:
            change[:,:,1]-=8*(blue>190)
        pix[:,:,:3]=np.rint(change).clip(0,255).astype('u1')
        src.alternate[k]=Image.fromarray(pix)


def eyelids(src,actor):
    actor.closed={}
    actor.blink_alt={}
    for k,key in enumerate(sorted({p.page for p in src.parts})):
        if 'eye' not in key.lower():continue
        uv=np.concatenate([p.uv for p in src.parts if p.page==key])
        img=src.pages[key]
        box,size=rig.page_shape(img,uv,True,0)
        lo=np.array(box[:2])
        local=((uv*img.size-lo)/(np.array(box[2:])-lo)).clip(0,1)
        dy=img.height*(3 if src.iw==443 else 2)//4
        region=box[0],box[1]+dy,box[2],box[3]+dy
        for origin,target in ((src.pages,actor.closed),(src.alternate,actor.blink_alt)):
            target[k]=rig.make_tile(origin[key],local,region,size)


class Motion(vm.Performance):
    def period(self):
        if self.i==432:return 40
        return 65 if self.i==433 else 46

    def body(self):
        p,coil,spell=self.press,self.coil,self.spell
        hit,fall=self.stun,self.fall
        step=self.step
        bob=self.rest*self.wave
        strength=1.45 if self.strong else 1.
        bend=8*coil-6*spell-7*hit+4*step+10*fall
        self.turn('origin',bend,9*self.swing-5*hit,79*fall+.9*bob)
        self.move('origin',0,0,.18*strength*p-.082*hit-.063*coil)
        self.jump+=.095*strength*p+.028*(step**2)
        if self.i==432:
            self.base=self.m.fox_poses(self.role,self.t)

    def from_take(self):
        # The supplied native idles and strides already include ear and
        # tail motion. Only add the weight transfers for battle motions.
        self.turn('head',-14*self.swing+12*self.stun-16*self.spell)
        self.turn('spine_02',-10*self.swing+8*self.stun)
        for side,h in (('left_',1),('right_',-1)):
            self.turn(side+'arm_01',-22*self.press+6*self.coil,0,h*4*self.press)
            self.turn(side+'leg_01',19*self.press-8*self.coil)

    def spine(self):
        self.turn('spine_02',2*self.rest*self.wave-10*self.swing+9*self.stun)
        self.turn('neck_01',-1.4*self.wave*self.rest-8*self.spell)
        self.turn('head',-2*self.wave*self.rest-10*self.swing+15*self.stun-16*self.spell,
                  5*self.sway*self.rest-6*self.swing,4*self.stun-10*self.fall)
        self.turn('jaw',13*self.press+12*self.spell)

    def limbs(self):
        for side,h in (('left_',1),('right_',-1)):
            self.turn(side+'arm_01',h*28*self.step-21*self.press+9*self.coil+18*self.fall)
            self.turn(side+'arm_02',11*self.press+10*np.abs(self.step))
            self.turn(side+'leg_01',-h*29*self.step+22*self.press-8*self.coil-18*self.fall)
            self.turn(side+'leg_02',-12*self.press-16*np.abs(self.step))

    def secondary(self):
        for n,j in enumerate(self.m.names):
            phase=.16*(n%11)
            wave=np.sin(self.cycle+phase)-np.sin(phase)
            if 'ear' in j:
                self.turn(j,5*wave-15*self.stun,4*wave)
            elif 'tail' in j:
                amount=.7 if self.i==433 else 1.
                self.turn(j,amount*(5*wave+11*self.press+6*self.spell),
                          amount*(4*wave-10*self.swing),2.3*wave)
            elif 'hair' in j:
                self.turn(j,1.7*wave-5*self.press+8*self.stun,2*wave)
            elif 'tongue' in j:
                self.turn(j,5*wave-11*self.stun)

    def special(self):
        # Groom the neutral bind locks into the long, overhanging crest
        # and fan visible in Alolan Ninetales' IslandWalker art.
        if self.i==433:
            self.turn('hair_c_01',45)
            self.turn('hair_c_03',-34)
            self.turn('hair_c_05',-42)
            self.turn('hair_c_07',-26)
            self.turn('hair_c_09',26)
            self.turn('hair_d_01',4)
            self.turn('tail_a_01',39)
            self.turn('tail_a_02',-27)
            self.turn('tail_b_01',-5)
            self.turn('tail_b_03',38)
            for side,h in (('left_',1),('right_',-1)):
                self.turn(side+'hair_01',3,0,-h*30)
                self.turn(side+'hair_05',12,-h*10,h*31)
                self.turn(side+'hair_09',-20,-h*45,h*83)
                for j,t in enumerate('abcd'):
                    self.turn(side+'tail_'+t+'_01',-4-j*9,-h*(20+j*8))
                    self.turn(side+'tail_'+t+'_03',84,h*14)
                    self.turn(side+'tail_'+t+'_05',50,h*18)
        elif self.i==443:
            self.turn('head',-11)
            self.turn('tongue_01',18)
            for s,h in (('left_',1),('right_',-1)):
                self.move(s+'arm_01',0,.079,.023)
                self.turn(s+'arm_01',-15,0,h*6)
                self.turn(s+'leg_01',4)


class Model(rig.Model):
    def __init__(self,src):
        src.atlas=True
        src.links=rig.drivers(src)
        if src.iw==432:
            self.take=vulpix(src)
            src.links={n for n in src.bones if not n.startswith(('pm','loc_')) and n!='origin'}
        else:
            self.take=None
            src.links.update(n for n in src.bones if not n.startswith(('pm','eff_')) and (
                ('tail' in n and (n=='tail_a_02' or n.endswith(('_01','_03','_05')))) or
                ('hair' in n and n.endswith(('_01','_05','_09'))) or
                n in ('hair_c_03','hair_c_07') or
                n in ('tongue_01','tongue_03','neck_02','left_ear','right_ear')))
        if src.iw in (432,433):recolor(src)
        rig.za.Mega.__init__(self,src,None)
        eyelids(src,self)
        self.actions=[(k,255) for k in range(1,6)]
        self.ground=self.floor
        self.name=src.label.lstrip('#0123456789 ')

    def fox_poses(self,clip,t):
        take=self.take[(0,30,31,7,0,76,2)[clip]]
        samples=np.rint((len(take['origin'])-1)*t).astype(int)
        if clip in (0,6):samples=np.arange(len(t)) % len(take['origin'])
        frames=np.stack([take[n][samples]for n in self.names],axis=1)
        if clip in (1,2,3,5):
            idle=np.stack([self.take[0][n][0] for n in self.names])
            mix=vm.ease(t,0,.21)*(1-vm.ease(t,.77,1))
            frames=idle+mix[:,None,None,None]*(frames-idle)
        return frames

    def poses(self,clip=0):
        return Motion(self,clip).output()

    def alternate(self,species,form,alt,key,image):
        if key in self.closed and image.tobytes()==self.closed[key].tobytes():
            return self.blink_alt[key]
        return self.shiny[key]


def create(i):
    return Model(Source(i,TARGET[i]))
