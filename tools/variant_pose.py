"""Bind each supplied armature into a battle-ready rest pose before reduction.

Rotations are around the bind pivot in character space, in degrees. Local
shifts inherit the parent's motion. The cartridge sees only the short chains
that remain after baking.
"""
from math import sin,cos,pi
import numpy as np
from PIL import Image
from mega_models import rotation,normalize

# Alternative expressions, closed parts and attack-only attachments shouldn't
# all appear at the same time on the battle floor.
HIDDEN={
    371:'beakopene wingclose',373:'rclosewing',400:'r_longblade l_longblade',
    416:'bodydown eye_b eye_c eye_d eye_e',
    355:'teeth_b eyebrow_b',356:'tooth_b tooth_c',357:'bodyafront',
    361:'eye_b eyelid_b',362:'eye_b_02 eye_a_02 eyelid_a_02 eyelid_b_02',
    375:'body_b',376:'body_b',456:'inner',457:'eye',
    374:'left_feeler right_feeler eff_l eff_r',500:'left_feeler right_feeler eff_l eff_r',
    377:'fire',378:'fire_a fire_b',
    392:'hair',450:'d',464:'flame_a_04',391:'board coin_b coin_c coin_d coin_e eye_b',
    394:'fur_b outerhead_b outereye_b',401:'horn',403:'right_claw_b left_claw_b tooth_b eye_b',
    404:'wingclose_r wingclose_l',405:'eye_b eye_c',407:'eye_b',409:'eye_b',
    447:'tooth_b',490:'openteeth',491:'eye_b'
}

def prepare(src):
    i=src.iw
    angles={}
    shift={}
    scale={}
    def both(name,x=0,y=0,z=0):
        angles['left_'+name]=(x,y,z)
        angles['right_'+name]=(x,-y,-z)
    def chain(name,ax=(),ay=(),az=(),sides=False,start=1):
        for k in range(max(len(ax),len(ay),len(az))):
            key=name+'_%02d'%(k+start)
            a=tuple(row[k] if k<len(row) else 0 for row in (ax,ay,az))
            if sides:both(key,*a)
            else:angles[key]=a
    def arms(drop,forward=0,bend=0):
        both('arm_01',0,-forward,-drop)
        both('arm_02',0,-bend,6 if bend else 0)
    def stance(spread,crouch,twist=0):
        both('leg_01',-crouch,twist,spread)
        both('leg_02',2*crouch,0,-spread*.48)
        both('foot',-crouch,0,-spread*.52)
    if i in (371,372,373):
        both('arm_01',-3,15,16 if i!=373 else 7)
        both('arm_02',-10,7,-6)
        both('hand',0,7,-14)
        both('leg_01',18,0,4)
        angles.update(head=(-12,0,0),tail_01=(18,0,0))
    elif i==400:
        both('arm_01',-9,15,8)
        both('arm_02',-13,-10,4)
        stance(2,10)
        angles.update(spine_01=(8,-17,0),head=(-16,17,0),right_arm_01=(-21,50,-6))
    elif i in (412,552):
        arms(48,19,28);stance(10,13)
        angles.update(spine=(8,16,0),head=(-9,-16,0),right_arm_02=(-23,56,9))
    elif i==416:
        both('shoulder',0,0,-12)
        arms(51,7,13)
        stance(6,12)
        angles.update(spine_01=(7,2,0),head=(-8,0,0))
    elif i==515:
        arms(44,15,13);stance(4,8)
        angles.update(spine=(12,10,0),head=(-13,-10,0))
        shift['waist_b']=(.45,0,-.23)
        angles['waist_b']=(0,-13,0)
        both('arm_02',0,-33,-4)
        for sign,side in ((1,'left'),(-1,'right')):
            angles['child_'+side+'_arm_01']=(-10,-18*sign,-23*sign)
            angles['child_'+side+'_arm_02']=(-20,-31*sign,11*sign)
            angles['child_'+side+'_leg_01']=(-8,0,sign*4)
            angles['child_'+side+'_leg_02']=(11,0,-sign*4)
    elif i==533:
        angles.update(spine_01=(-42,0,0),spine_02=(-21,0,0),neck=(23,0,0),head=(21,0,0))
        both('arm_01',0,24,-54)
        both('arm_02',0,4,-17)
        chain('tail',(3,1,0,3,7),ay=(9,8,3,-4,-19))
    elif i==537:
        arms(30,12,10)
        angles.update(head=(-7,0,3),spine=(6,-7,0))
        chain('feeler_a',(-6,-7,-9,-11,-7,-6),ay=(4,8,12,12,11,7))
    elif i in (540,541):
        both('arm_01',20,0,7)
        both('arm_02',54,0,4)
        angles.update(neck_01=(-15,0,0),head=(-2,0,0))
    elif i==346:
        arms(62,13,22);stance(12,10)
        angles.update(spine=(5,-9,0),head=(-4,9,0))
    elif i==347:
        arms(66,8,16);stance(8,12,6)
        angles.update(spine_01=(7,12,0),head=(-7,-12,0),right_arm_01=(5,24,50))
    elif i in (348,367,368,437,448,454,455,460,491):
        both('arm_01',-5,0,3)
        both('leg_01',4,0,3)
        angles['head']=(-5 if i!=448 else 2,0,0)
        if i==437:chain('tail',(-54,-23,-6,13,18,28,17))
        if i==448:chain('tail',(8,9,4,-6))
        if i==460:chain('hair',(-22,-18,-6))
    elif i in (349,461):
        # Low, forward shoulders and bent knees, with the mane streaming aft.
        if i==349:
            arms(40,6,12)
            angles.update(spine_01=(23,0,0),spine_02=(8,0,0),neck=(-9,0,0),head=(-21,0,0))
            chain('hair',(-10,-10,-8,-6,-4,6,9,12,9,10))
        else:
            angles.update(spine_01=(15,0,0),neck=(-12,0,0),head=(-14,0,0))
            arms(38,12,18)
        stance(3,9)
    elif i==350:
        both('feeler_c_01',0,22,-31)
        angles.update(neck=(7,0,0),head=(-13,0,0),tail_01=(12,0,0))
    elif i==351:
        both('arm_01',0,34,-51)
        both('arm_02',0,8,-13)
        both('arm_03',0,-9,14)
        angles.update(head=(-7,0,0),tail_01=(-8,0,0),tail_03=(23,0,0),tail_04=(22,0,0))
    elif i==352:
        arms(8,39,8)
        angles.update(tail_01=(-21,0,0),right_arm_01=(0,45,-5))
    elif i==353:
        both('arm_01',-4,-16,-6)
        angles.update(waist=(4,0,0),tail_01=(-17,0,0),tail_03=(23,0,0))
    elif i==354:
        # Sylveon's short bows stay at their anchors. Drape the free
        # ribbons away from the eyes, winding back past the shoulders.
        chain('feeler_a',ay=(3,32,33,21,-22,-22,18,16),az=(-42,-22,8,24,24,-8,-16),sides=True)
        chain('feeler_c',ay=(0,22,6,-20,0),az=(8,-12,-22,-12,14))
        chain('feeler_d',ay=(-54,-18,-12,4,-2),az=(-11,9,22,16,-6))
        angles['feeler_c_06']=(0,17,8)
        chain('tail',(-33,-13,-16,6))
    elif i==355:
        arms(61,11,15);stance(10,7)
        angles.update(head=(-4,-6,4))
    elif i==356:
        arms(24,12,32)
        angles.update(spine_01=(7,0,0),head=(-7,0,0))
    elif i==357:
        both('arm_01',-8,0,21)
        shift['feeler_a_01']=(0,-.049,.019)
        angles['feeler_a_01']=(2,0,0)
    elif i==358:
        arms(39,5,11)
        both('arm_04',0,0,-18)
        both('arm_06',0,0,20)
        both('leg_01',-3,0,11)
        both('leg_02',8,0,-12)
    elif i in (359,360):
        both('wing_a_01',0,10,7 if i==359 else -2)
        both('wing_a_03',0,9,-12)
        both('leg_01',21,0,0)
        both('leg_02',17,0,0)
        both('foot',18,0,0)
        angles.update(spine_01=(15,0,0),head=(-19 if i==360 else -6,0,0))
        chain('tail',(18,23,21,5,0))
    elif i==361:
        # Wrap the cloth around the sheathed blade instead of letting it
        # extend straight out of the hilt in the export pose.
        chain('cloth_a',(-15,-6,0,0,0,0,0,8,4,3),
              az=(15,14,19,31,29,27,28,16,7,-18,-21))
        angles['waist']=(6,0,-14)
    elif i==362:
        for side,sign in [('a',1),('f',-1)]:
            chain('cloth_'+side,(-14,-7,0,-2,0,0,0,2,5),
                  az=[sign*n for n in (9,12,14,19,24,17,21,24,25,-7,-28)])
    elif i in (365,366,462,463):
        arms(33,0,14)
        both('feeler_a_01',-23,0,7)
        both('feeler_b_01',-18,0,8)
    elif i in (374,500):
        angles['head']=(8,4,-9) if i==374 else (43,12,-54)
        angles['tail_b']=(-12,0,0)
        both('ear_01',-7,0,5)
    elif i in (375,376):
        root='feeler_h_01' if i==375 else 'feeler_b_01'
        shift[root]=(0,-.134 if i==375 else -.407,-.026)
        scale[root]=1 if i==375 else 1.31
        angles[root]=(9,0,9)
    elif i==377:
        angles.update(neck_01=(-23,5,0),head=(-10,0,0),spine_02=(-8,0,0))
        both('arm_01',-9,0,3)
        both('leg_01',8,0,-7)
        chain('tail',(4,4,4,1,-7,-7),ay=(16,17,14,6,-2,-17))
    elif i==378:
        arms(45,6,19)
        both('leg_01',-21,-6,-48)
        both('leg_02',16,40,-21)
        both('foot',30,-69,64)
        angles.update(spine_01=(8,0,0),head=(-10,0,0),neck_02=(7,0,0))
        chain('tail',(52,27,16,6,2,-10,-11),ay=(-3,1,9,12,9,-5,-7))
    elif i in (379,380):
        # Peel the front fringe back to reveal the face.
        for n in 'abcdefghij':
            key='hair_'+n+'_01'
            a=src.bones[key][:3,3]
            f=max(0,a[2]/max(.01,np.linalg.norm(a[::2])))
            yaw=1 if a[0]>=0 else -1
            angles[key]=(-f*(54 if i==379 else 10),0,yaw*f*(24 if i==379 else 6))
        if i==380:
            both('arm_01',-111,3,13)
            both('arm_02',14,0,4)
            shift['feeler_a_01']=(0,0,.078)
            scale['feeler_a_01']=1.18
        else:
            angles['hair_a_01']=(-75,0,0)
            shift['feeler_g_01']=(0,-.016,.045)
    rest_pose(src,angles,shift,scale,arms,stance,both,chain)
    assemble(src,angles,shift,scale)


def assemble(src,angles,shift,scale):
    deform={None:np.eye(4)}
    for name,bind in src.bones.items():
        local=np.eye(4)
        anchor=bind[:3,3]
        local[:3,:3]=rotation(angles.get(name,(0,0,0)))*scale.get(name,1.)
        local[:3,3]=anchor-local[:3,:3]@anchor+shift.get(name,0)
        deform[name]=deform[src.parents[name]]@local
        src.bones[name]=deform[name]@bind
    src.neutral=deform


def rest_pose(src,angles,shift,scale,arms,stance,both,chain):
    i=src.iw
    if i==384:
        # Offset the rear ranks into a wedge. Keep all six units visible.
        for k,c in enumerate('abcdef'):
            key='waist_'+c
            x,z=[(0,.52),(-.40,.14),(.40,.14),(-.74,-.29),(0,-.33),(.74,-.29)][k]
            shift[key]=(x,0,z+k*.50)
            angles[key]=(0,[-5,-8,8,-18,3,18][k],0)
    elif i==385:
        both('arm_01',0,0,-5)
    elif i==386:
        stance(6,9)
        angles.update(spine_01=(8,0,0),spine_02=(-6,0,0))
    elif i in (390,492):
        if i==390:
            shift['waist_sub']=(0,.092,0)
            # Raise the lid from the rear lip, clear of the face.
            shift['cloth_a_05']=(0,-.14,0)
            angles['cloth_a_05']=(-87,0,0)
            # Let both elbows hang inside the lid and reach over the coins.
            arms(49,18,30)
        else:
            arms(56,15,14);stance(6,8)
    elif i==391:
        arms(59,8,11);stance(6,9)
        angles.update(spine_01=(-4,10,0),head=(4,-10,4),left_arm_01=(0,8,-47))
    elif i==392:
        arms(32,17,30);stance(9,14,6)
        angles.update(spine_01=(12,-9,0),head=(-10,9,0))
        both('ear_a_01',-15,0,-8)
    elif i==394:
        angles.update(neck_01=(4,0,0),head=(-14,0,0))
    elif i==397:
        # The five neck chains are packed in a row along -Z in the ZIP.
        # Gather them inside the same apple, then fan them around the leader.
        for n,x,y,z,angle in [('a',0,-.16,.02,0),('b',.17,-.33,-.08,-18),
                              ('c',-.17,-.33,-.08,18),('d',.04,-.47,-.15,-36),
                              ('e',-.04,-.47,-.15,36)]:
            key='neck_'+n+'_01'
            shift[key]=(x,y,z-src.bones[key][2,3])
            if n=='a':
                chain('neck_a',(-16,-13,-7,17,31,32,12,-8),az=(8,6,4,-3,-6,-11,-4,6))
                angles['head_a']=(-46,5,0)
            else:
                scale[key]=.55 if n in 'bc' else .53
                chain('neck_'+n,(-9,-10,11,19,22,7,-9,-7),az=(angle*.86,angle*.60,angle*.24,-angle*.24,-angle*.50,-angle*.52,-angle*.35))
                scale['head_'+n]=1.45
                angles['head_'+n]=(-24,-angle*.22,-angle*.09)
        for n,d in [('a',1),('b',-1)]:
            angles['tail_'+n+'_01']=(6,d*39,0)
            shift['tail_'+n+'_01']=(0,0,.12)
    elif i==398:
        arms(62,10,16);stance(7,7)
        angles.update(spine_01=(3,12,0),head=(-21,-12,0))
    elif i==399:
        arms(-2,6,12);stance(4,11)
        angles.update(spine_01=(6,-15,0),head=(-10,15,0),center_feeler_a=(22,0,0))
    elif i==401:
        angles.update(head=(-3,0,0),tail_01=(0,20,0))
    elif i==403:
        arms(51,9,21);stance(12,12)
        angles.update(spine_01=(6,7,0),head=(-4,-7,0))
    elif i==404:
        arms(8,43,18)
        angles.update(head=(-3,0,0))
    elif i==405:
        angles.update(left_arm_01=(0,-18,-46),left_arm_02=(0,-24,18),
                      right_arm_01=(0,32,62),right_arm_02=(0,18,8),
                      head_01=(0,9,-7))
        stance(5,6)
    elif i==407:
        angles.update(tail_01=(0,23,0))
    elif i in (408,459):
        arms(47,9,14);stance(8,13,4)
        angles.update(head=(-6,-9,0),spine_01=(9,11,0))
        if i==408:chain('feeler',(-31,-15,-13,-23,-6,17))
    elif i==409:
        arms(39,29,13);stance(8,17)
        angles.update(neck=(-7,0,0),spine_01=(7,0,0))
    elif i==422:
        # Curl the lead behind Raichu. The last joint holds the bolt flat
        # below the feet, leaving a broad surfboard silhouette.
        arms(2,6,7)
        angles.update(spine=(6,-17,0),head=(-6,17,0))
        stance(14,18,9)
    elif i in (425,426):
        angles.update(head=(-3,0,0))
    elif i in (427,428):
        both('arm_01',0,-10,-29 if i==427 else -38)
        both('arm_02',0,4,-7)
    elif i in (436,447):
        arms(44,4,23);stance(8,5)
        angles.update(head=(-3,-9,3),spine=(4,9,0))
        chain('tail',(-23,-8,4),ay=(-18,-15,4))
    elif i==449:
        angles.update(left_arm_01=(-15,-14,4),left_arm_02=(-8,-9,8))
    elif i==450:
        arms(24,15,6)
    elif i==451:
        both('wing_a_01',0,13,7)
        both('leg_01',21,0,0)
        chain('tail',(8,6,6,3,3,-9,-9,-10,-7,-6,-5,1,7,14,18,21,10,5,-2),ay=(10,8,10,7,12,12,6,-5,-9,-15,-11,-9,-11,6,8))
    elif i==453:
        both('wing_a_01',0,14,-14)
        both('leg_01',22,0,0)
        angles.update(head=(9,0,0),neck_01=(16,0,0),spine_01=(14,0,0))
        both('tail_a_01',27,0,0)
        both('tail_c_01',21,0,0)
    elif i==458:
        angles['tail_01']=(0,14,0)
    elif i==462:
        shift['spine_01']=(0,-.195,-.135)
        angles['neck_01']=(9,0,0)
    elif i==464:
        arms(9,3,6);stance(6,10)
        angles.update(neck_01=(-13,0,0),head=(5,0,0))
    elif i in (466,467,468):
        angles['head']=(-9,0,0)
        # The bind tails run straight back at hip height. Hinge up
        # first, then open the three tips in their breed's silhouette.
        if i==466:
            chain('tail',(8,5))
            chain('tail',(13,19,-4,-15,-10,-9),ay=(-4,4,6,-2,3,3),sides=True)
            chain('center_tail',(25,12,-11,-13,-17,-27))
        elif i==467:
            # One braided shaft, with a close three-pronged flame tip.
            chain('tail',(5,2,14,25,11,-14,-11),ay=(-4,-9,8,13,3,-7,-3))
            chain('tail_a',(1,-2,-15),ay=(-15,-11,10))
            chain('tail_b',(8,6,-8),ay=(19,11,-5))
            chain('tail_c',(26,18,5))
        else:
            # A short common shaft opens into three curling water jets.
            chain('tail',(2,11,9,5,9,13))
            chain('tail_a',(-3,-8,-6,-24,-25,-21),ay=(25,6,-16,-8))
            chain('tail_b',(1,5,-8,-18,-17,-21),ay=(-27,-9,12,7))
            chain('tail_c',(16,19,4,-18,-24,-18,-23))
    elif i==483:
        angles.update(spine_01=(9,0,0),head=(-6,0,0))
        arms(11,4,7);stance(3,9)
    elif i==490:
        arms(37,21,26);stance(8,11,8)
        angles.update(spine_01=(11,7,0),neck=(-10,0,0),head=(-7,-8,3),
                      feeler_a_01=(-14,0,0),feeler_a_02=(-16,0,-32))
    elif i==546:
        # Giant tentacles leave the collar, sweep outward and curl back up.
        chain('arm',ax=(-10,0,6,3,0,-3,0,4,8,10),az=(18,19,-3,-16,-18,12,32,42,39,32,9),sides=True)
    elif i==547:
        stance(15,15,8)
        # The eight arms and two alternative punch meshes are stored
        # upright on a rail in front of the feet. Align the open quartet
        # with the arm sockets on each side of the rock.
        for c,x,y,z,angle,lean in [('a',.10,1.70,-.21,24,0),('b',.25,1.64,-.08,55,-6),
                                  ('c',.34,1.39,.21,108,7),('d',.18,1.26,.23,146,16)]:
            for sign,side in ((1,'left_'),(-1,'right_')):
                key=side+'arm_'+c+'_01'
                shift[side+'shoulder_'+c]=[sign*x,y,z]-src.bones[key][:3,3]
                angles[key]=(lean,0,-sign*angle)
                angles[side+'arm_'+c+'_02']=(15 if angle<90 else -21,0,sign*12)
    elif i==548:
        both('arm_01',0,17,-25)
        both('arm_02',0,8,-6)
        both('hair_a_01',-10,0,-18)
        both('hair_b_01',-21,0,-24)
        both('hair_c_01',-7,0,-16)
        chain('tail',(-9,-23,-18,-9,8,4),ay=(0,0,-12,-12,-13))
    elif i==549:
        # Brass, two arm troopers, supporting trooper and the two feet.
        # Each unit keeps its own rigid animation channel.
        for n,x,y,z in [('a',0,1.08,0),('b',-.73,1.04,.01),('c',.73,1.04,.01),
                        ('d',0,.57,0),('e',-.23,.18,0),('f',.23,.18,0)]:
            key='waist_'+n
            shift[key]=[x,y,z]-src.bones[key][:3,3]
        angles['waist_b']=(34,0,13)
        angles['waist_c']=(3,0,-12)
        both('arm_b_01',0,0,46)


def finish(src):
    i=src.iw
    hidden=set(HIDDEN.get(i,'').split())
    src.parts=[p for p in src.parts if p.name not in hidden]

    def attach(name,joint,anchor,target,turn=(0,0,0),scale=1.0):
        # Loose props occupy their own space and are not children of the
        # corresponding hands. Rigidly rebind around the actual grip.
        matrix=rotation(turn)
        for p in src.parts:
            if p.name!=name:continue
            p.p=(p.p-anchor)@matrix.T*scale+target
            p.n=p.n@matrix.T
            p.bone[:]=joint

    def hand(side):
        return src.bones[side+'_hand'][:3,3]

    if i in (412,552):
        # The extra streams under Marshadow's feet are shadow effects.
        for p in src.parts:
            if p.name=='mesh2':
                keep=p.p[:,:,1].mean(1)>.002
                p.p,p.n,p.uv,p.bone=p.p[keep],p.n[keep],p.uv[keep],p.bone[keep]
    if i==355:
        for p in src.parts:
            if p.name=='leaf':
                p.p+=[0,.056,-.003]
                p.bone[:]='head'
    if i in (363,499):sword_guard(src)
    if i==456:
        for p in src.parts:
            if p.name=='eye':
                p.p=(p.p-[0,.25,0])*.934+[0,.25,0]
                # The black pupils are hollow rings, open at the back.
                # Cap the recessed end with the same ink. Leave the eye
                # whites and the sphere around their sockets untouched.
                ink=p.uv[:,:,1].mean(1)<.25
                points=p.p[ink]
                rim=points[:,:,2]>.19
                sign=np.sign(points[:,:,0])
                points[:,:,0]=sign*np.where(rim,.056+(abs(points[:,:,0])-.046)*1.62,.056)
                points[:,:,1]=np.where(rim,.299+(points[:,:,1]-.299)*1.20,.299)
                points[:,:,2]=np.sqrt(.23**2-points[:,:,0]**2-(points[:,:,1]-.25)**2)
                p.p[ink]=points
    if i in (466,467,468):
        for p in src.parts:
            if p.name=='tail':
                # One-pixel whips need a little section left after
                # reduction. Keep the three original pommel contours.
                p.p+=p.n*(.016 if i==468 else .010)
    if i==390:
        src.parts=[p for p in src.parts if p.name not in ('belt_b','belt_a')]
        # The reference lid is tied to a long segmented strap. Put its
        # hinge directly at the back edge and rotate around the same point.
        hinge=np.array([0,.105,-.073])
        lip=(src.neutral['cloth_a_05']@[0,.219,-.078,1])[:3]
        for p in src.parts:
            if p.name=='box_a':p.p=(p.p-lip)*[.93,.97,.84]+hinge
            if p.name=='coin_a':
                # The coin pile's two dozen overlapping UV islands are
                # all the same gold. Collapse the seams to one gold texel.
                p.uv[:]=[.5103,.5444]
                p.bone[:]='waist'
        src.bones['cloth_a_05'][:3,3]=hinge
    if i==375:
        # The sand tunnel has an opening at both ends. Give the low-poly
        # interior its own recessed shadow so sky cannot read as teeth.
        from mega_models import Piece
        from PIL import Image
        for bank in (src.pages,src.alternate):
            bank['shadow']=Image.new('RGBA',(16,16),(39,26,29,255))
        ring=np.linspace(0,np.pi*2,11)
        rim=np.stack((.091*np.cos(ring),.147+.092*np.sin(ring),np.zeros(11)),axis=1)
        pos=np.stack((np.tile([0,.14,-.02],(10,1)),rim[:-1],rim[1:]),axis=1)
        src.parts.append(Piece('shade','shadow',pos,np.full((10,3,2),.5),
                              np.broadcast_to([0.,0.,1.],pos.shape),np.full((10,3),'head')))
    if i==457:
        # Preserve the printed grimace at gameplay size. Isolate its UV
        # island from the rest of the hemisphere before downsampling.
        for p in list(src.parts):
            if 'body_a_alb' not in p.page:continue
            zone=((abs(p.uv[:,:,0]-.49)<.15)&(p.uv[:,:,1]<.19)).any(axis=1)
            for bank in (src.pages,src.alternate):bank['mouth']=bank[p.page]
            from mega_models import Piece
            src.parts.append(Piece(p.name,'mouth',p.p[zone],p.uv[zone],p.n[zone],p.bone[zone]))
            p.p,p.uv,p.n,p.bone=p.p[~zone],p.uv[~zone],p.n[~zone],p.bone[~zone]
    if i==390 or i==492:
        src.parts=[p for p in src.parts if not p.name.startswith(('eye_','coin_')) or p.name in ('eye_a','coin_a')]
    if i==391:
        src.parts=[p for p in src.parts if not p.name.startswith('coin_')]
    if i==397:
        src.parts=[p for p in src.parts if not p.name.startswith(('eye_close','tongue')) and
                   (not p.name.startswith('eye_') or p.name.endswith(('_01','_02')))]
    if i==399:
        src.parts=[p for p in src.parts if p.name!='shoulderarmor_b']
    if i==404:
        attach('shield','left_hand',[0,.36,-1.08],hand('left'),(0,19,-5),.84)
        attach('lance','right_hand',[0,.33,-.46],hand('right'),(26,-11,12),.86)
    if i==405:
        grip=hand('left')
        attach('stick','left_hand',[0,.93,-.79],grip,(0,0,12),grip[1]/.90)
    if i==422:
        # Fold the cable into a wave behind the body and aim the broad,
        # flattened tip forward, under Raichu's feet.
        for p in src.parts:
            if 'tail_10' in p.bone or 'tail_02' in p.bone:
                bolt=(p.bone=='tail_10') & (p.p[:,:,2]<-1.318)
                front=rotation((0,180,90))
                p.p[bolt]=(p.p[bolt]-[0,.17,-1.32])@front.T+[0,-.031,-.35]
                p.n[bolt]=p.n[bolt]@front.T
                p.bone[bolt]='waist'
                mask=np.isin(p.bone,[f'tail_{k:02d}'for k in range(1,11)])
                v=p.p[mask]
                t=((-v[:,2]-.12)/1.20).clip(0,1)
                v[:,0]+=.18*np.sin(2*pi*t)*np.sin(pi*t)
                v[:,1]+=.25*np.sin(2*pi*t)*np.sin(pi*t)-.201*t*t
                v[:,2]=-.12-.23*t-.51*np.sin(pi*t)
                p.p[mask]=v
                p.bone[mask]='waist'
    if i==449:
        attach('body_b','left_hand',[0,-.50,-.48],hand('left')-[.06,.01,.08],(4,16,0),.88)
    if i==450:src.parts=[p for p in src.parts if p.name!='d']
    if i==547:
        src.parts=[p for p in src.parts if '_closed_arm_' not in p.name and
                   '_twist_arm_' not in p.name and p.name!='eye_01']
    if i==549:
        # Left trooper carries the round shield, right trooper the lance.
        def center(name):
            points=next(p.p for p in src.parts if p.name==name)
            return (points.min((0,1))+points.max((0,1)))*.5
        attach('shield_a','waist_c',center('shield_a'),[.77,1.07,.41],(87,14,0),1.18)
        attach('shield_b','waist_c',center('shield_b'),[.80,1.07,.52],(87,14,0),1.07)
        src.parts=[p for p in src.parts if p.name!='horn_b']


def sword_guard(src):
    """Bind the two long ribbon grips around the rim in either stance."""
    shield=src.iw==499
    for side,sign in (('left',1),('right',-1)):
        if shield:
            knots=[(.24,1.15,0),(.39,1.06,.05),(.48,.87,.17),(.43,.68,.26),
                   (.28,.56,.29),(.08,.55,.33),(-.12,.59,.36),(-.28,.68,.36),(-.45,.76,.30)]
        elif sign>0:
            knots=[(.24,1.15,0),(.47,1.13,.02),(.68,1.16,.03),(.92,1.13,.06),
                   (1.12,.99,.10),(1.16,.78,.13),(1.04,.65,.15),(.85,.62,.18),(.69,.69,.19)]
        else:
            knots=[(.24,1.15,0),(.42,1.04,.05),(.58,.87,.08),(.75,.74,.11),
                   (.95,.71,.15),(1.15,.74,.17),(1.32,.83,.23),(1.49,.93,.27),(1.72,.97,.24)]
        points=np.array(knots)
        if shield and sign<0:points[:,2]*=.76
        def curve(t):
            scaled=(t*4.75).clip(0,7.999)
            j=scaled.astype(int)
            a,b,c,d=points[np.maximum(j-1,0)],points[j],points[j+1],points[np.minimum(j+2,8)]
            u=(scaled-j)[...,None]
            return b+.5*u*((c-a)+u*((2*a-5*b+4*c-d)+u*(3*(b-c)+d-a)))
        def warp(p):
            u=p[...,0]*sign-.24
            v=p[...,1]-1.15
            t=u*.866-v*.5
            off=u*.5+v*.866
            scale=.85 if shield else 1
            tangent=normalize(curve(t+.015)-curve(t-.015))
            sideway=normalize(np.stack((-tangent[...,1],tangent[...,0],np.zeros_like(t)),axis=-1))
            a=curve(t)+sideway*(off*scale)[...,None]
            a[...,2]+=p[...,2]
            a[...,0]*=sign
            return np.where(t[...,None]>.04,a,p)
        for p in src.parts:
            if p.name!='cloth':continue
            ids=p.p[:,:,0]*sign>0
            p.p[ids]=warp(p.p[ids])
        for k,v in src.bones.items():
            if k.startswith(side+'_feeler_'):v[:3,3]=warp(v[:3,3])
    for p in src.parts:
        if p.name=='eye':
            p.p=(p.p-[0,1.07,.082])*1.32+[0,1.067,.104]
        if shield or p.name not in ('shield','hole'):continue
        matrix=rotation((0,-14,5))
        p.p=(p.p-[0,.64,.05])@matrix.T+[.91,.68,.215]
        p.n=p.n@matrix.T
        p.bone[:]='left_feeler_a_08'
