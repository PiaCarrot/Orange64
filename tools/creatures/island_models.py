"""Prepare the last six IslandWalker family members for the 4 MiB build.

The full-resolution sources stay in the working archive. This only poses
the rendering copies used by the one-at-a-time model bank.
"""
from pathlib import Path
import struct
from PIL import Image
import numpy as np
import variant_models as rig
from . import variant_motion as motion
import mega_models as za
import stadium_models as sm
from . import sword_source
from . import variant_source
from . import island_gltf
from . import island_materials as paint

TARGET={387:448,388:735,389:690,395:731,396:490,415:414}
PRIMARY=tuple(TARGET)


def rigid(piece,center,target,angle=(0,0,0),scale=1,bone=None):
    """Rebind a separate shell part without baking motion into the source."""
    rot=za.rotations(*angle)[0]
    piece.p=(piece.p-np.asarray(center))*scale@rot.T+np.asarray(target)
    piece.n=piece.n@rot.T
    if bone:piece.bone[:]=bone


def open_apple(src):
    # The bind pose is a closed apple. Anchor both panels to the hands
    # and bring the lower cup down under the tail for free flight.
    for p in src.parts:
        if p.name=='lower_apple':
            pivot=(0,-.062,-.055)
            rigid(p,(0,.021,0),pivot,(24,0,0),.99,'feeler')
            src.bones['feeler'][:3,3]=pivot
        elif p.name=='upper_apple':
            rigid(p,(0,.215,0),(0,.257,.015),(12,0,0),1.01,'hair')
    # Pose the arms away from the body. The hand and wing fold together.
    for prefix,sign in [('left',1),('right',-1)]:
        joint=prefix+'_arm_01'
        pivot=src.bones[joint][:3,3].copy()
        rot=za.rotations(0,0,sign*58)[0]
        active=[k for k in src.bones if k.startswith(tuple(prefix+'_'+tag
                for tag in ('arm','fore_','hand','finger','feeler_a')))]
        active=[k for k in active if 'feeler_a_' not in k]
        for p in src.parts:
            if p.name!='body':continue
            sel=np.isin(p.bone,active)
            p.p[sel]=(p.p[sel]-pivot)@rot.T+pivot
            p.n[sel]=p.n[sel]@rot.T
        for k in active:
            src.bones[k][:3,3]=(src.bones[k][:3,3]-pivot)@rot.T+pivot
        # Plant the inner lip of the wing at the gripped end of the hand.
        joint=prefix+'_feeler_01'
        hand=src.bones[prefix+'_hand'][:3,3].copy()
        pieces=[p for p in src.parts if p.name==prefix+'_wing']
        for p in pieces:
            rigid(p,(0,.13,0),(0,0,0),(-17,sign*57,sign*18),.85,joint)
        q=np.vstack([p.p.reshape(-1,3) for p in pieces])
        lip=q[np.argmin(sign*q[:,0]+.58*np.abs(q[:,1]+.037)+.63*np.abs(q[:,2]))]
        src.bones[joint][:3,3]=hand
        src.parents[joint]=prefix+'_arm_02'
        for p in pieces:p.p+=hand-lip+[sign*.001,0,.003]
    # Tilt the stalks slightly apart, turning the eye marks to the front.
    for p in src.parts:
        if 'Eye' not in p.page:continue
        sign=1 if p.p[:,:,0].mean()>0 else -1
        shift=(.012*sign,.20,.012)
        rigid(p,shift,shift,(-5,-39*sign,7*sign),1.04)


def source(i,count):
    if i==395:
        src=island_gltf.Source(count)
        src.materials_enabled=True
        paint.cleaver(src)
        src.surface={'armor':'steel','hair':'coat'}
        return src
    if i==415:
        src=variant_source.Source(i,count)
        src.label='Meltan'
        # The seven interchangeable eye expressions occupy exactly the
        # same space. Keep the open one and omit the molten drops.
        src.parts=[p for p in src.parts if not p.name.startswith('tubu') and
                   (not p.name.startswith('eye') or p.name=='eye_a')]
        src.links=set('waist hips spine neck head eyeball_a eyeball_b left_arm_01 right_arm_01 tail_01 tail_02 tail_04 tail_05'.split())
    else:
        src=sword_source.Source(i if i!=396 else 387,count)
        src.links=rig.drivers(src)
        if i==388:
            open_apple(src)
            src.links.update('hips lower_jaw_01 upper_jaw hair horn_01 left_feeler_01 right_feeler_01 feeler left_feeler_c_01 right_feeler_c_01'.split())
        elif i==389:
            root=src.bones['head'][:3,3].copy()
            family={'head','jaw','feeler_b'}
            family.update(k for k in src.bones if '_ear_' in k)
            for p in src.parts:
                face=np.isin(p.bone,list(family))
                p.p[face]=(p.p[face]-root)*1.26+root+[0,.011,.01]
            for k in family:
                m=src.bones[k]
                m[:3,3]=(m[:3,3]-root)*1.26+root+[0,.011,.01]
            src.links.update('hips neck_02 left_ear_06 right_ear_06 left_feeler_a_01 right_feeler_a_01 feeler_b feeler_a'.split())
        else:
            src.links.update('hips tail_05 tail_08 left_horn_01 right_horn_01 left_horn_02 right_horn_02 left_tail_01 right_tail_01'.split())
            paint.fruit(src,i==396)
            if i==396:paint.dipplin(src)
    if i==415:paint.metal(src)
    if i in (388,389):
        paint.orchard(src)
        src.materials_enabled=True
        src.surface={'gloss':'glaze','lattice':'earth'}
    src.atlas=True
    return src


class Action(motion.Performance):
    def body(self):
        super().body()
        if self.i==388:
            self.jump+=(.185+.045*np.sin(self.cycle*2)-.07*self.swing)*(1-self.fall)

    def secondary(self):
        w,s,hit,fall=self.wave,self.swing,self.stun,self.fall
        if self.i==388:
            self.turn('head',x=-7+5*w*self.rest+10*s-18*hit,y=-17*s)
            self.turn('lower_jaw_01',x=19*self.press+12*self.spell+15*hit)
            self.turn('hair',x=13+4*self.sway*self.rest-8*s)
            for j,n in enumerate((1,3,6)):
                self.turn('tail_%02d'%n,x=-4+5*np.sin(self.cycle-j*.59)-10*s+7*hit,y=7*w)
            self.turn('feeler',x=-6+6*w*self.rest-8*s+18*hit,y=6*self.sway*self.rest)
        elif self.i==389:
            # The long eye stalks fold down over the cheeks while resting.
            self.turn('neck_02',x=-12+1.8*w*self.rest+9*s-11*hit-10*self.spell+19*fall)
            self.turn('head',x=-1+3*w*self.rest-11*s+12*hit+5*fall,y=-8*s)
            self.turn('jaw',x=15*self.press+9*hit+18*self.spell)
            self.turn('tail_01',y=13*w-19*hit)
            self.turn('feeler_b',x=4*w*self.rest-8*s)
        elif self.i==415:
            self.turn('neck',x=12*s+5*w*self.rest-18*hit+12*fall)
            self.turn('head',z=8*self.sway*self.rest-19*s-22*hit+8*fall,y=13*w*self.rest-22*s)
            self.move('eyeball_b',x=.043*w*self.rest,y=.015*self.sway*self.rest-.043*hit)
            self.turn('tail_02',x=12*w+25*self.press,y=10*self.sway)
            self.turn('tail_05',x=8*self.sway-12*hit)
        else:
            self.turn('head',x=5*w*self.rest+13*s+18*hit+7*fall)
            self.turn('tail_01',x=-18+5*w+12*hit,y=-61+10*w-14*s)
            self.turn('tail_05',x=4+9*self.sway,y=-12-8*s)
            self.turn('tail_08',x=9*w)
            self.jump+=(.12*self.press+.055*self.spell)*(1-fall)
            self.move('head',y=-.029*hit+.013*w*self.rest)

    def limbs(self):
        w,s,hit,fall=self.wave,self.swing,self.stun,self.fall
        for side,sign in [('left_',1),('right_',-1)]:
            if self.i==388:
                beat=np.sin(self.cycle*2.0-.27)*(1-fall)
                self.turn(side+'arm_01',z=sign*(13*beat-12*s+8*hit-24*fall),
                          y=-sign*(9*s+13*hit+12*fall))
                self.turn(side+'feeler_01',z=sign*(13*np.sin(2*self.cycle-.56)+8*s),
                          y=sign*(18*s-14*hit-8*fall),x=7*beat)
                self.turn(side+'feeler_c_01',z=-sign*(3*w+18*hit))
            elif self.i==389:
                self.turn(side+'ear_01',x=3*w,y=-sign*24,
                          z=-sign*(115-104*self.press-103*self.spell+6*w+12*fall))
                self.turn(side+'ear_06',z=-sign*(9+4*w+12*hit))
                self.turn(side+'arm_01',x=sign*16*self.step-11*s,z=sign*7)
                self.turn(side+'leg_01',x=-sign*18*self.step-9*s,z=sign*7)
                self.turn(side+'feeler_a_01',z=sign*(9*w+18*hit-17*s))
            elif self.i==415:
                self.turn(side+'arm_01',z=-sign*(37+4*w-72*self.press-24*self.spell-49*hit),
                          y=-sign*(23+23*s-16*hit))
            else:
                self.turn(side+'horn_01',z=sign*(4+2*w+13*s-19*hit-12*fall))
                self.turn(side+'horn_02',x=3*self.sway*self.rest+6*s-9*hit)
                self.turn(side+'tail_01',z=sign*10*w)

    def special(self):pass


class Model(rig.Model):
    def __init__(self,src):
        self.source=src
        self.take=None
        za.Mega.__init__(self,src,None)
        self.ground=self.floor
        self.name=src.label.lstrip('#0123456789 ')
        self.actions=[(j,255) for j in range(1,6)]

    def poses(self,clip=0):
        if self.species==395:return self.source.poses(self,clip)
        return Action(self,clip).output()


def create(i,target=None):
    return Model(source(i,target or TARGET[i]))


def encode(i):
    model=create(i)
    payload,n,mesh,page=sm.encode_model(
        model,lambda species,form,alt,k,img:model.shiny[k] if alt else img)
    assert n==2 and len(payload)%16==0 and mesh+page<=sm.SLOT_BYTES
    return struct.pack('>HHIII',i,n,len(payload),mesh,page)+payload
