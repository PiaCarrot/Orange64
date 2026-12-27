"""Bake battle actions for the additional rigs, at the game's 30 Hz.

All movement is on the original character-space bones. Timings and weapon
arcs are authored here, then keyframe selection takes place on the final
skinned vertices. No character-specific interpreter is needed on console.
"""
import re
import numpy as np
from numpy import sin,cos,pi
from mega_models import rotations

FOUR={348,354,367,368,377,394,401,437,448,454,455,460,466,467,468,491}
FLAP={359,360,371,372,373,451,453}
FLY=FLAP|{540,541}
FLOAT=FLY|{350,351,352,353,357,358,361,362,363,392,407,422,458,499,537,539,546,548}
SLIDE={364,365,375,376,379,380,385,390,397,425,426,427,428,462}
HEAVY={344,356,376,386,397,401,409,416,428,449,450,455,463,466,467,468,483,515,533,539,547}
ORB={343,407,456,457,458,539}
FIGHT={346,347,349,355,356,386,392,398,399,400,403,408,409,412,447,459,461,483,490,515,533,547}
SWORDS={361,362,363,499}
FOLLOW=515


def ease(t,a,b):
    u=((t-a)/(b-a)).clip(0,1)
    return u*u*(3-2*u)


def beat(t,a,b,c):
    return ease(t,a,b)*(1-ease(t,b,c))


def arc(t,a,b):
    return (1-((t-a)*2/(b-a)-1)**2).clip(0,1)


class Performance:
    def __init__(self,m,role):
        self.m=m
        i=self.i=m.species
        self.role=role
        self.strong=role==2
        frames=(self.period(),42,52,30,54,42,13)[role]
        self.t=t=np.linspace(0,1,frames,endpoint=bool(role))
        self.r=np.zeros((len(m.names),3,frames))
        self.d=np.zeros_like(self.r)
        self.lookup={n:j for j,n in enumerate(m.names)}
        self.step=sin(2*pi*t) if role==6 else np.zeros_like(t)
        self.cycle=w=2*pi*t
        self.wave=sin(w)
        self.sway=sin(w+.8)-sin(.8)
        self.rest=1. if role==0 else 0.
        # Pressure builds in the rear foot. At impact the shoulder and hip
        # swing through, then the body follows the weight back.
        atk=role in (1,2)
        self.coil=beat(t,.0,.215,.42)*atk
        self.press=beat(t,.245,.47 if role==1 else .52,.91)*atk
        self.swing=self.press-.68*self.coil
        self.spell=beat(t,.06,.46,.89)*(role==5)
        self.stun=(beat(t,0,.18,.82)-.18*beat(t,.56,.81,1))*(role==3)
        self.fall=ease(t,.115,.765)*(role==4)
        self.fold=ease(t,.02,.49)*(role==4)
        self.jump=np.zeros_like(t)
        self.unit=max(m.height,np.ptp(m.raw[:,1])*.55,np.ptp(m.raw[:,3])*.55)
        self.low=m.ground
        self.anchor=m.pivots.copy()
        hull=m.raw[:,1:]
        self.anchor[0]=(hull.max(0)+hull.min(0))*.5
        self.base=None

    def period(self):
        if self.i in (343,344,345):return 76
        if self.i in FLAP:return 68 if self.i in (359,371,372) else 78
        if self.i in HEAVY:return 78+self.i%6*3
        if self.i in FIGHT:return 48+self.i%7*2
        return 58+self.i%8*3

    def turn(self,joint,x=0,y=0,z=0):
        ix=self.lookup.get(joint)
        if ix is None:return
        row=self.r[ix]
        row[0]+=x
        row[1]+=y
        row[2]+=z

    def move(self,joint,x=0,y=0,z=0):
        ix=self.lookup.get(joint)
        if ix is None:return
        row=self.d[ix]
        row[0]+=self.unit*x
        row[1]+=self.unit*y
        row[2]+=self.unit*z

    def body(self):
        i,role,t=self.i,self.role,self.t
        strike,coil,p=self.swing,self.coil,self.press
        hit,fall,spell=self.stun,self.fall,self.spell
        big=self.strong
        r=i in HEAVY
        w=self.cycle
        bob=sin(w)*self.rest
        mounted=i in SLIDE or i in (384,549,344)
        rolling=i in ORB
        grounded=i not in FLOAT
        if not grounded:
            hover=.155 if i in FLY else .135 if i in SWORDS else .104
            self.jump+=(hover+(.038 if not r else .024)*sin(2*w if role==0 else w))*(1-fall)
        # Travel in world space and recoil slide are applied by stage.inc.
        # Here we add only the body's own thrust, takeoff and landing.
        forward=(.17 if big else .22)*p-(.094 if not r else .062)*coil
        if mounted:forward*=.21
        if not grounded:forward+=.025*bob
        if i in FOUR or i in (347,392,400,408,409,412,459,461,490):
            self.jump+=arc(t,.255,.70)*p*(.11 if big else .067)
        if role==3:
            forward-=.042*hit
            self.jump+=arc(t,.02,.52)*(.026 if r else .072)
        if role==5 and i!=FOLLOW:
            self.jump+=arc(t,.23,.68)*(.026 if r or mounted else .119)
        if role==6 and i not in FLY:
            self.jump+=self.step**2*(.021 if r else .044)
        lean=9*strike-16*hit-5*spell+1.35*bob
        yaw=(17 if big else 9)*strike+2.6*self.sway*self.rest+6*hit
        bank=6*hit+2.2*self.sway*self.rest
        if i in FOUR:
            lean*=.54
            yaw*=.50
            bank*=.39
        if i in SWORDS:
            lean=24*strike-18*hit+3*bob
            bank+=(-50 if big else 35)*strike
        if i in FLAP:
            lean+=13*strike-6*coil
            bank+=(-20 if big else 12)*p
        if i in (540,541):
            lean+=8*strike
            bank+=(-49 if big else 25)*p
        if r or mounted:
            lean*=.52
            bank*=.48
        if i in (456,457):
            lean+=-21*coil+20*hit
            yaw+=19*spell
            if role==1:
                lean+=360*ease(t,.16,.84)
                self.jump+=.10*arc(t,.22,.77)
            if role==2:
                self.jump+=.19*arc(t,.25,.70)
                bank+=17*sin(4*w)*p
            if role==6:lean+=360*t
        if role==5 and i!=FOLLOW:
            bank+=sin(2*w)*spell*(5 if r else 12)
            yaw-=14*spell
        if role==6:
            lean+=7*sin(pi*t)
            yaw+=self.step*(2 if i in FOUR else 6)
            bank-=self.step*3
        if role==4:
            if i==FOLLOW:lean=5*fall;bank*=.1
            elif i in FOUR:lean+=8*fall; bank+=78*fall
            elif i in SWORDS:bank+=89*fall
            elif i in (375,376,425,426,390,397):lean+=7*fall
            elif i in (384,549):lean-=13*fall
            elif i in FLY:bank+=76*fall;lean+=14*fall
            elif rolling:lean-=101*fall;bank+=18*fall
            elif mounted:bank-=46*fall
            else:lean+=(-71 if i in FIGHT else 69)*fall;bank+=14*fall
            bank-=5*beat(t,.67,.79,.91)
            self.jump+=.043*arc(t,.773,.934)
        self.turn('origin',lean,yaw,bank)
        self.move('origin',.023*hit,0,forward)

    def spine(self):
        i=self.i
        w,t=self.cycle,self.t
        hit,fall,casting=self.stun,self.fold,self.spell
        swing,p=self.swing,self.press
        breathe=sin(w)*self.rest
        rooted=i in (375,376,390,425,426,427,428)
        if i in SWORDS or i in (456,457,345,344,343,384,549):return
        hinge='spine' if 'spine' in self.lookup else 'spine_01'
        neck='neck' if 'neck' in self.lookup else 'neck_01'
        head='head' if 'head' in self.lookup else 'head_01'
        # A short weight shift and slower neck follow keep the eyes on
        # the opponent while the rib cage twists away from a punch.
        twist=(21 if i in FIGHT else 7)*swing
        tilt=6*swing-7*hit+2*breathe
        if i in FOUR:twist*=.38;tilt*=.36
        if rooted:tilt*=.6
        self.turn(hinge,tilt-8*casting+18*fall,twist+2*breathe,3*hit)
        self.turn('spine_02',1.2*breathe+3*p-4*hit+4*fall,.18*twist)
        self.move(hinge,0,.008*breathe-.017*self.coil)
        self.turn(neck,-1.5*breathe-2*swing+5*hit,1.4*self.rest*sin(w-.45))
        peek=beat(t,.30,.49,.77)*self.rest
        glance=5*peek*(-1 if i%2 else 1)
        aim=3*sin(w-.68)*self.rest
        self.turn(head,aim-7*swing-6*hit-7*casting+19*fall,
                  glance-.83*twist-8*hit,1.2*breathe+3*peek+4*hit)
        if i in FOUR and i not in (377,401):
            self.turn(head,(-18 if self.strong else 10)*p+8*self.coil)
        if i in (466,467,468):self.turn(head,17*p)
        if i in (355,356,392,403,447,461):self.turn(head,2*peek,-6*peek,-3*peek)
        jaw='lower_jaw' if 'lower_jaw' in self.lookup else 'jaw'
        self.turn(jaw,(21 if i!=539 else 8)*(p+.64*hit+.6*casting)+.9*breathe+4*fall)
        for side,sign in (('left_',1),('right_',-1)):
            ear=side+('ear' if side+'ear' in self.lookup else 'ear_01')
            flick=beat(t,.15 if sign>0 else .64,.22 if sign>0 else .71,.34 if sign>0 else .82)*self.rest
            self.turn(ear,-8*p-18*hit-15*fall+9*flick,0,sign*(3*breathe+8*flick-6*p))


    def limbs(self):
        i=self.i
        w=self.cycle
        hit,fall=self.stun,self.fold
        p,s=self.press,self.swing
        star=self.spell
        if i in SWORDS or i in (343,344,345,384,549,385,386,547):return
        for prefix,h in (('left_',1),('right_',-1)):
            step=self.step*h
            upper=prefix+('arm_01' if prefix+'arm_01' in self.lookup else 'arm')
            lower=prefix+'arm_02'
            side=sin(w+.55*h)*self.rest
            # Counterphase front and rear paws, with a short swing phase.
            if i in FOUR:
                chase=(13 if i in HEAVY else 21)
                self.turn(upper,-6*p+chase*step+11*fall+3*hit)
                self.turn(lower,10*p-14*step.clip(0,1)-18*fall)
                self.turn(prefix+'leg_01',-chase*step+8*p+6*hit-14*fall)
                self.turn(prefix+'leg_02',13*(-step).clip(0,1)-9*p+24*fall)
                continue
            if i not in (422,390):
                crouch=7*self.coil+7*hit+13*fall
                high=17 if i in HEAVY else 26
                self.turn(prefix+'leg_01',-crouch-high*step+4*h*p,4*h*s,5*h*hit)
                self.turn(prefix+'leg_02',1.72*crouch+19*(-step).clip(0,1)-3*h*p)
            if i in FLAP:
                arm=prefix+'wing_a_01' if i not in (371,372,373) else upper
                wrist=prefix+'wing_a_03' if i not in (371,372,373) else prefix+'hand'
                turns=(4 if i in (359,371,372) else 2) if self.role==0 else (1 if self.role==6 else 2)
                a=w*turns
                factor=1-.50*hit-.75*p-.28*star
                if self.role==4:factor=1-self.fall
                slope=(23 if i==451 else 31)*sin(a)*factor
                self.turn(arm,8*s, h*(7*cos(a)*factor+19*p+18*fall),
                          h*(slope+19*self.coil-18*p-22*hit+14*star-39*fall))
                self.turn(wrist,0,h*12*sin(a-.6)*factor,h*(19*sin(a-1.24)*factor-8*fall))
                self.turn(prefix+'leg_01',6*sin(a-.2)*factor+22*p)
                continue
            if i in (540,541):
                self.turn(upper,8*self.rest*sin(w)-17*s+12*hit,h*(-17*s+4*side),
                          h*(7*side-17*p-14*hit-23*fall))
                self.turn(lower,8*side+15*s,0,0)
                continue
            if i in (350,351,352,353,357,358,546,548):
                fan=3 if i!=357 else 11
                self.turn(upper,4*side,-h*(24*s+8*star),h*(fan*side+16*s-6*hit-12*fall))
                self.turn(lower,0,h*(5*side+13*s),h*(4*side-7*hit))
                for k in (4,6,8,10):
                    self.turn(prefix+'arm_%02d'%k,0,h*6*side,h*(6*sin(w-k*.45)*self.rest+10*s))
                continue
            if i in (379,380,422):
                self.turn(upper,4*side-7*hit,h*7*s,h*(3*side+8*p+6*star))
                continue
            if i in (375,376):
                self.turn(upper,0,-h*5*s,h*(4*self.rest*side+9*p-6*fall))
                continue
            if i==405 and h>0:
                # The cane stays planted. Rotate around the hand while
                # the other arm conducts and the lead foot marks time.
                self.turn(upper,1.5*side,0,2*self.step)
                self.turn(lower,0,0,-2*self.step)
                continue
            # Hand arcs are around the actual shoulder, and then around
            # the elbow, never a translation of a detached fist.
            lead=h==(-1 if self.strong else 1)
            energy=1 if lead else -.43
            if i in (416,483,515,533):energy=1 if lead else .38
            if i==404:energy=1 if h<0 else -.27
            if i==449:energy=1 if h>0 else -.16
            if i in (427,428,537):energy=.82
            thrust=s*energy
            guard=1 if i in FIGHT else .60
            gait=(12 if i in HEAVY else 25)*step
            self.turn(upper,-guard*29*thrust+gait+13*hit+7*fall,-h*(16*thrust+5*side),
                      h*(3*side+9*self.coil+14*star+10*hit-13*fall+guard*17*thrust))
            self.turn(lower,-11*thrust+9*hit-8*fall-9*abs(step),
                      -h*(6*thrust+9*self.coil+5*star),h*(1.8*side+3*p-4*hit))
            if i in (346,347,400,408,409,459):
                self.turn(upper,-9*thrust,h*28*thrust,h*14*thrust)
                self.turn(lower,3*self.coil,-h*23*thrust,h*16*thrust)
            if i in (399,449) and self.strong:
                self.turn(upper,-21*thrust,0,3*h*thrust)
                self.turn(lower,-14*thrust,0,2*h*thrust)
            if i==404 and h<0:self.turn(upper,47*s if self.strong else 24*s,-9*s,4*s)
            if i==416:self.turn(prefix+'shoulder',-12*thrust,0,h*4*side)

    def secondary(self):
        i,w=self.i,self.cycle
        if i==391:
            from .coin_model import follow
            follow(self)
        s,p=self.swing,self.press
        hit,fall=self.stun,self.fold
        for name in self.m.names[1:]:
            h=-1 if name.startswith('right_') else 1
            root=re.sub(r'^(left|right)_','',name)
            tail=root.startswith('tail') or name=='center_tail_01'
            f=re.search(r'_(\d+)$',name)
            k=int(f[1]) if f else 1
            wave=self.rest*sin(w-.32*k+(h*.6 if '_a_' in name else 0))
            if tail:
                if i in (390,422,492,515,345):continue
                # Tail tips lag the base and swing out during a strong hit.
                scale=.44 if i in (451,453,548) else .76 if i in HEAVY else 1.
                self.turn(name,scale*(4*wave-9*s+6*hit+4*fall),
                          scale*(8*wave+(18 if self.strong else 7)*s-7*hit+6*self.step),0)
            elif i not in (363,499) and root.startswith(('hair','feeler','center_feeler')):
                if i in SWORDS or i in (344,345,375,376,379,380,405,416,426):continue
                jiggle=4*wave+7*s-8*hit-7*fall
                if i in (398,399,400):self.turn(name,jiggle,4*wave,3*wave)
                else:self.turn(name,jiggle,h*3*wave,h*(5*wave+6*s+3*self.spell))
            elif root.startswith('cloth_') and i in (361,362):
                self.turn(name,6*wave+13*s-4*hit,5*h*wave,h*(8*wave+11*s))
            elif i in (363,499) and 'feeler_a_' in name:
                size=1. if i==363 else .23
                turn=s*(27 if self.strong else 11) if h<0 else 14*self.coil-11*p
                self.turn(name,0,h*size*(turn+4*wave),h*size*(3*wave+4*s-7*hit))
            elif i==452 and root=='wing_a':
                self.turn(name,4*wave,h*6*s,h*(9*s+4*wave))

    def special(self):
        i,t,w=self.i,self.t,self.cycle
        hit,fall=self.stun,self.fold
        s,p=self.swing,self.press
        if i in (375,376):
            self.turn('feeler_h_01' if i==375 else 'feeler_b_01',14*s-11*hit,
                      52*sin(w)*self.rest+82*p,6*self.wave*self.rest+16*hit)
            self.move('head',0,-.085*fall+.027*p-.012*hit)
        elif i in (379,380):
            self.turn('feeler_a_01' if i==380 else 'feeler_g_01',-9*p+7*hit,6*self.wave*self.rest)
            for n,c in enumerate('abcdefghij'):
                a=2*pi*n/10
                lift=4*sin(2*w+a)*self.rest+16*s+7*self.spell-8*hit-11*fall
                self.turn('hair_'+c+'_01',-lift*cos(a),0,lift*sin(a))
        elif i in (384,549):
            for n,c in enumerate('abcdef'):
                name='waist_'+c
                side=-1 if n in (1,3,4) else 1
                if i==384:
                    delay=n*.036
                    surge=beat(t,.19+delay,.40+delay,.79+delay)*(self.role in (1,2))
                    march=sin(w*(2 if self.role==0 else 1)-n*1.1)*(self.role in (0,6))
                    self.move(name,0,.045*(march+1)+.126*surge,.12*surge)
                    self.turn(name,9*march+19*surge-12*hit,9*side*surge,7*march+56*side*fall)
                elif n in (1,2):
                    # Lance thrust on the right, broad shield parry on the left.
                    lead=(n==2)==self.strong
                    a=(1 if lead else -.32)*s
                    self.turn(name,(-33 if n==1 else 8)*a+9*hit,side*13*a,side*(11*a+4*self.rest*sin(w)))
                    self.move(name,0,.05*a,.20*a)
                elif n>=4:
                    self.move(name,0,.08*(self.step*side).clip(0,1),.09*self.step*side)
                else:self.turn(name,3*sin(w)*self.rest+5*s,5*s)
        elif i in (385,386,547):
            for side,h in (('left_',1),('right_',-1)):
                for j,c in enumerate('abcd' if i==547 else 'ab' if i==386 else 'a'):
                    a=side+'arm_'+(c+'_' if i!=385 else '')
                    delay=.046*j
                    pulse=beat(t,.17+delay,.42+delay,.77+delay)*(self.role in (1,2))
                    thrust=pulse*(1 if self.strong or h>0 else .20)-.45*self.coil
                    u=sin(w-.7*j)*self.rest
                    self.turn(a+'01',(-33 if j>=2 or i==386 else 28)*thrust+9*hit,
                              -h*32*thrust,h*(5*u+9*p-9*hit-14*fall))
                    self.turn(a+'02',7*u+21*thrust,-h*16*thrust,h*5*thrust)
        elif i==390:
            self.turn('cloth_a_05',5*sin(w)*self.rest-16*p+31*hit+85*fall)
            self.move('waist_sub',0,.034*sin(w)*self.rest+.09*p-.12*hit-.21*fall,-.019*fall)
            self.turn('head',-18*fall)
        elif i==397:
            for n,c in enumerate('abcde'):
                a=sin(w-.71*n)*self.rest
                nod=(1 if n==0 else .67)*s
                self.turn('neck_'+c+'_01',3*a+11*nod-5*hit+14*fall,0,3*a)
                self.turn('neck_'+c+'_05',-4*a-2*nod+6*hit+23*fall,4*a,-6*a)
                self.turn('head_'+c,-9*nod+11*fall,6*a,2*a)
        elif i==426:
            for j,c in enumerate('abc'):
                lift=sin(w-j*2.08)*self.rest
                self.move('spine_'+c+'_01',0,.052*lift+.062*p-.10*hit-.13*fall)
                self.turn('head_'+c,4*lift+9*p,6*lift)
        elif i==515:
            # Two independent crouches, keeping the long tail clear of
            # the floor and falling to the side away from the child.
            self.turn('waist_a',38*self.fall,-9*self.fall,21*self.fall)
            self.turn('tail_01',-46*self.fall)
            self.turn('waist_b',24*self.fall,0,-69*self.fall)
            # Action five is played on the actual second Parental Bond hit.
            follow=beat(t,.015,.36,.87)*(self.role==5)
            self.move('waist_b',0,.083*follow+.016*sin(2*w)*self.rest,.27*follow)
            self.turn('waist_b',17*follow+3*sin(2*w)*self.rest,-19*follow,3*hit)
            self.turn('head_b',-8*follow-5*hit,6*sin(w)*self.rest)
            for side,h in (('child_left_',1),('child_right_',-1)):
                self.turn(side+'arm_01',-h*42*follow+12*h*self.step,-h*16*follow,h*7*self.rest*sin(2*w))
                self.turn(side+'arm_02',-h*24*follow)
                self.turn(side+'leg_01',h*(11*follow-26*self.step))
                self.turn(side+'leg_02',20*abs(self.step))


    def from_take(self):
        # Extract the spin, vine vault and upright flip from the supplied
        # single takes. Keep their joint timing. The stage owns the floor
        # and the distance between opponents, so remove long camera travel.
        i,role,t=self.i,self.role,self.t
        ranges={
            343:((222,374),(59,92),(89,127),(181,218),(229,255),(233,304),(235,291)),
            344:((300,450),(4,82),(84,184),(192,247),(181,222),(311,390),(289,365)),
            345:((258,401),(10,84),(28,243),(210,267),(192,263),(102,192),(8,49)),
        }
        a,b=ranges[i][role]
        samples=np.rint(a+(b-a)*t).astype(int)
        keys=np.stack([self.m.take[name][samples] for name in self.m.names],axis=1)
        waist=keys[:,self.lookup['waist']]
        point=self.m.pivots[self.lookup['waist']]
        v=waist[:,:3,:3]@point+waist[:,:3,3]-point
        keys[:,:,:,3][:,:,:3]-=v[:,None,:]*[.76,1.,.88]
        if i==344:
            self.jump+=v[:,1].clip(0,.35)*self.press*.23
        if i==343:
            self.jump+=v[:,1].clip(0,1.55)*.12*self.press
        if i==345:
            self.jump+=v[:,1].clip(0,.36)*.24
        if role:
            mix=ease(t,0,.16)
            if role!=4:mix*=1-ease(t,.78,1)
            keys=np.eye(4)+(keys-np.eye(4))*mix[:,None,None,None]
        self.base=keys

    def output(self):
        self.body()
        if self.m.take is not None:self.from_take()
        else:
            self.spine()
            self.limbs()
            self.secondary()
            self.special()
        count=len(self.t)
        m=self.m
        world=np.zeros((count,len(m.names),4,4))
        world[:,:,3,3]=1
        for j,parent in enumerate(m.parents):
            rot=rotations(*self.r[j])
            origin=self.anchor[j]
            world[:,j,:3,:3]=rot
            world[:,j,:3,3]=origin-rot@origin+self.d[j].T
            if parent>=0:world[:,j]=world[:,parent]@world[:,j]
        if self.base is not None:world=world@self.base
        p=m.raw
        joints=p[:,0].astype(int)
        heights=np.einsum('fvj,vj->fv',world[:,joints,1,:],np.c_[p[:,1:],np.ones(len(p))])
        floor=heights.min(axis=1)
        if self.i==FOLLOW:
            # Never use a single minimum across two actors. The child
            # has a different stance and a separate leap during hit two.
            child=np.zeros(len(m.names),bool)
            for j,parent in enumerate(m.parents):
                child[j]=m.names[j]=='waist_b' or (parent>=0 and child[parent])
            feet=child[joints]
            floor=heights[:,~feet].min(axis=1)
            hop=.083*beat(self.t,.015,.36,.87)*(self.role==5)
            lift=floor-heights[:,feet].min(axis=1)+self.unit*hop
            world[:,child,1,3]+=lift[:,None]
        y=self.unit*self.jump-floor
        if self.i in FLY and self.role!=4:
            # Judge air height by the torso. Downbeats need only enough
            # extra lift for the lowest wing tip to clear the ground.
            y=np.maximum(self.unit*.015-floor,self.unit*self.jump-self.low)
        world[:,:,1,3]+=y[:,None]
        return world[:,:,:3].copy()


def animate(model,clip):
    return Performance(model,clip).output()
