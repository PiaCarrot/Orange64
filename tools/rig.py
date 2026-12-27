"""Author the field skeleton and animation clips used by Tiny3D and glTF.

Bind coordinates are Y-up, +Z forward. Rotations are local quaternions.
A joint's neutral rotation is identity. The ROM uses Q14 rotations and
Q12 translation deltas, with up to two weights per vertex.
"""
from math import sin,cos,pi,tau,sqrt,hypot,acos,atan2
from pathlib import Path
from struct import pack
import re

BASE=Path(__file__).resolve().parents[1]
HEAD_SCALE=.906
CHIN=1.364
BONES=[
    ('Root',-1,(0,0,0)),
    ('Hips',0,(0,.798,0)),
    ('Spine',1,(0,.858,0)),
    ('Chest',2,(0,1.096,-.009)),
    ('Neck',3,(0,1.295,.003)),
    ('Head',4,(0,1.417,.006)),
    ('Ponytail',5,(0,CHIN+(1.75-CHIN)*HEAD_SCALE,-.368*HEAD_SCALE)),
    ('Daypack',3,(0,1.21,-.151)),
    ('Shoulder.R',3,(-.064,1.273,-.036)),
    ('Shoulder.L',3,(.064,1.273,-.036)),
]
for side,tag in [(-1,'R'),(1,'L')]:
    j=len(BONES)
    BONES.extend([
        ('Upper_arm.'+tag,8+(side>0),(side*.216,1.245,-.028)),
        ('Forearm.'+tag,j,(side*.266,1.026,-.017)),
        ('Hand.'+tag,j+1,(side*.287,.854,.044))
    ])
for side,tag in [(-1,'R'),(1,'L')]:
    j=len(BONES)
    BONES.extend([
        ('Thigh.'+tag,1,(side*.102,.746,0)),
        ('Shin.'+tag,j,(side*.102,.424,.004)),
        ('Foot.'+tag,j+1,(side*.101,.109,-.02))
    ])
JOINT={name:i for i,(name,*_) in enumerate(BONES)}
assert len(JOINT)==len(BONES)<=32

def limit(t):
    return min(1,max(0,t))

def smooth(t):
    t=limit(t)
    return t*t*(3-2*t)

def plateau(t,a,b,c,d):
    return smooth((t-a)/(b-a))*smooth((d-t)/(d-c))

def weighted(a,b,t):
    q=round(limit(t)*64)
    if q==0:return a
    if q==64:return b
    return a | b<<5 | q<<10

def weights(part,xyz,legacy):
    """Keep the same joint IDs at every LOD regardless of triangle budget."""
    x,y,z=xyz
    side=x>0
    if legacy==1:return JOINT['Head']
    if legacy==2:return JOINT['Ponytail']
    if legacy in (3,4):
        first=13 if side else 10
        if y>1.206:return weighted(first,8+side,(y-1.206)*3.8)
        if y>.917:return weighted(first,first+1,(1.104-y)/.153)
        return weighted(first+1,first+2,(.897-y)/.073)
    if legacy in (5,6,7,8):
        first=19 if side else 16
        if legacy in (7,8): return first+2
        if y>.642:return weighted(first,1,(y-.642)/.142)
        if y>.219:return weighted(first,first+1,(.488-y)/.139)
        return weighted(first+1,first+2,(.17-y)/.088)
    if part=='neck' or y>1.32:
        if y<1.286:return 3
        return weighted(4,5,(y-1.32)/.117)
    if y<.73:return 1
    if y>.98:return weighted(2,3,(y-.98)/.195)
    return weighted(1,2,(y-.817)/.154)

def quaternion(x,y,z):
    a,b,c=x/2,y/2,z/2
    sx,sy,sz=sin(a),sin(b),sin(c)
    cx,cy,cz=cos(a),cos(b),cos(c)
    return (sx*cy*cz-cx*sy*sz,cx*sy*cz+sx*cy*sz,cx*cy*sz-sx*sy*cz,cx*cy*cz+sx*sy*sz)

# duration, sample intervals, looping
CLIPS={
    'Breathing':(3.0,24,True),
    'Idle':(6.,54,True),
    'Long idle':(5.,70,False),
    'Walk':(.75,24,True),
    'Run':(.625,24,True),
    'Jump':(.475,18,False),
    'Surf':(2.64,32,True),
    'Talk':(2.,32,True),
    'Wave':(1.84,33,False),
    'Found':(1.12,24,False),
    'Hands on hips':(5.0,64,False),
    'Wristband':(5.0,64,False),
    'Spin':(.60,12,True),
    'Peace sign':(1.68,40,False),
    'Pick up':(1.,32,False),
    'Pick berry':(1.,32,False),
    'Surf ride':(2.64,32,True),
    'Send out':(3.,90,False),
    'Wake at desk':(1.46,32,False),
    'Ivy toss':(1.36,40,False),
    'Ivy pocket':(.86,24,False),
    'Sit down':(.5,16,False),
    'Battle guard':(2.8,20,True),
    'Battle order':(1.08,27,False),
    'Tread water':(2.36,20,True),
}

def pose_arm(channels,amount,side=-1,goal='forehead',pull=0.):
    """Solve the wrist and fingers in chest space at bake time."""
    import numpy as np
    def unit(v):
        return v/max(np.linalg.norm(v),1.e-8)
    def rotate(q,v):
        q=np.asarray(q)
        a=2*np.cross(q[:3],v)
        return v+q[3]*a+np.cross(q[:3],a)
    def align(a,b):
        a,b=unit(a),unit(b)
        return unit(np.r_[np.cross(a,b),1+a@b])
    def mix(a,b):
        sign=1 if np.dot(a,b)>=0 else -1
        return tuple(unit(np.asarray(a)*(1-amount)+b*(sign*amount)))
    sign=np.array([-1.,-1.,-1.,1.])
    arm=JOINT['Upper_arm.R' if side<0 else 'Upper_arm.L']
    shoulder,elbow,wrist=[np.array(BONES[arm+i][2]) for i in range(3)]
    upper=elbow-shoulder
    if goal=='ball':
        lower=wrist-elbow
        target,fingers,shrug,pole=pull
    elif goal in ('tuck','peace'):
        lower=wrist-elbow
        shrug=np.array([side*.011,.009,.031])
        pole=np.array([side*.81,-1.,.29])
        if goal=='peace':
            shrug=np.array([-.022,.049,.027])
            # Reach past the fully straight position. The solver keeps a
            # tiny elbow bend and the arm's original segment lengths.
            target=shoulder+shrug+[-.345,.271,.090]
            fingers=target+[-.074,.127,.018]
            pole=np.array([-.58,-1.,.31])
        elif side>0:
            target=np.array([.012,1.175,.246])
            fingers=np.array([-.137,1.187,.198])
        else:
            target=np.array([-.037,1.012,.246])
            fingers=np.array([.103,1.037,.214])
    elif goal=='cuff':
        # The left forearm comes up first. Bend the right wrist to put
        # the fingertips over the outside of the band and give it a tug.
        if side>0:
            target=np.array([.078+.012*pull,1.054+.019*pull,.275])
            fingers=target+[-.108,-.044-.026*pull,.063]
        else:
            target=np.array([-.030+.016*pull,1.18+.044*pull,.291])
            fingers=np.array([.104+.018*pull,1.092+.043*pull,.259])
        lower=wrist-elbow
        shrug=np.array([-.009*side,.004,.022])
        pole=np.array([.87*side,-1.,.14])
    elif goal=='hip':
        # Both targets are fixed on the belt, in pelvic space. Undo the
        # spine sway so the arms stay planted while the weight shifts.
        target=np.array([side*.276,.965,.102])
        fingers=np.array([side*.184,.867,.112])
        for j in (2,3):
            pivot=np.array(BONES[j][2])
            q,d=channels[j]
            target=pivot+rotate(q*sign,target-pivot-d)
            fingers=pivot+rotate(q*sign,fingers-pivot-d)
        lower=wrist-elbow
        shrug=np.array([.001*side,.006,-.014])
        pole=np.array([side,.12,-.165])
    else:
        target=np.array([-.298,.51,.259])*HEAD_SCALE+[0,CHIN,0]
        for j in (5,4):
            pivot=np.array(BONES[j][2])
            q,d=channels[j]
            target=pivot+rotate(q,target-pivot)+d
        lower=np.array([-.299,.731,.097])-elbow
        shrug=np.array([-.016,.071,.017])
        pole=np.array([-1.,-.31,.58])
    l0,l1=map(np.linalg.norm,(upper,lower))
    origin=shoulder+shrug
    axis=unit(target-origin)
    distance=min(np.linalg.norm(target-origin),l0+l1-.001)
    plane=unit(pole-(pole@axis)*axis)
    u=(distance*distance+l0*l0-l1*l1)/(2*distance)
    toward_elbow=axis*u+plane*sqrt(max(0,l0*l0-u*u))
    q=align(upper,toward_elbow)
    v=align(lower,rotate(q*[-1,-1,-1,1],axis*distance-toward_elbow))
    end=np.array([0,0,0,1])
    if goal!='forehead':
        aim=rotate(v*sign,rotate(q*sign,fingers-target))
        end=align(np.array([side*.300,.723,.084])-wrist,aim)
    channels[8+(side>0)]=(0,0,0,1),tuple(shrug*amount)
    channels[arm]=mix(channels[arm][0],q),channels[arm][1]
    channels[arm+1]=mix(channels[arm+1][0],v),channels[arm+1][1]
    channels[arm+2]=mix(channels[arm+2][0],end),channels[arm+2][1]

# One leg, one cycle, at every second sample. Each control is the ankle's
# forward position, the clearance of the sole, and the shoe pitch in radians.
# Heel strike precedes the weight transfer. The toe leaves the ground last.
WALK=[
    (-.063,.080,.434),(.117,.091,.12),(.274,.058,-.137),(.321,.006,-.237),
    (.259,.000,-.105),(.137,.000,.00),(.003,.000,.00),(-.131,.000,.078),
    (-.248,.001,.358),(-.321,.005,.775),(-.349,.043,1.013),(-.234,.077,.826),
]
RUN=[
    (-.149,.161,.919),(.045,.18,.49),(.246,.206,.083),(.418,.205,-.143),
    (.439,.119,-.224),(.289,.003,-.107),(-.053,.000,.034),(-.441,.020,.814),
    (-.552,.132,1.187),(-.546,.209,1.37),(-.449,.252,1.46),(-.311,.207,1.214),
]

def stride(t,side,run,up,roll,turn):
    """Solve the leg for the authored sole path at bake time, in hip space."""
    keys=RUN if run else WALK
    t=((t+(.5 if side<0 else 0))%1)*len(keys)
    i=int(t)
    v=t-i
    def cubic(a,b,c,d):
        return b+.5*v*(c-a+v*(2*a-5*b+4*c-d+v*(3*(b-c)+d-a)))
    z,y,pitch=(cubic(*values) for values in zip(*(keys[j%len(keys)] for j in range(i-1,i+3))))
    # The ankle pivot is 0.109 above the sole. Use heel or toe as the
    # contact according to pitch. The other shoe is half a cycle ahead.
    sole=.109*cos(pitch)+max(-.095*sin(pitch),.217*sin(pitch))
    down=.746+up+.102*side*sin(roll)-sole-max(0,y)
    forward=z+.102*side*sin(turn)-.020
    a,b=hypot(.322,.004),hypot(.315,.024)
    bend=acos(min(.993,max(-.94,(down*down+forward*forward-a*a-b*b)/(2*a*b))))
    theta=atan2(-forward,down)-atan2(b*sin(bend),a+b*cos(bend))
    angle=theta+atan2(.004,.322)
    knee=bend-atan2(.004,.322)-atan2(.024,.315)
    return angle,knee,pitch-angle-knee

def spin_pose(t,finish):
    """A pivot over the left forefoot, then a step and a two-hand finish."""
    # The pose begins at the same key as the looping pivot and finishes
    # in a neutral stance. Time the free shoe ahead of the wrist.
    a=0. if finish else tau*t
    twirl=1-smooth(t/.178) if finish else 1.
    step=plateau(t,.048,.182,.766,.933) if finish else 0.
    lift=plateau(t,.028,.096,.118,.189)+plateau(t,.75,.809,.855,.93) if finish else 0.
    hold=plateau(t,.113,.275,.751,.945) if finish else 0.
    wave=sin(a+.18)*twirl
    stretch=sin(pi*limit(t/.25)) if finish else 0.
    bounce=.017*sin(2*a)*twirl+.011*hold*cos(t*10)
    result=[None]*len(BONES)
    def put(j,x=0,y=0,z=0,dx=0,dy=0,dz=0):
        result[j]=quaternion(x,y,z),(dx,dy,dz)
    put(0,dx=-.065*twirl-.035*step,dy=.043*twirl-.018*step+bounce)
    put(1,.051*twirl,.18*twirl+.173*step,-.035*twirl-.054*step)
    put(2,.054*twirl,-.153*twirl-.122*step,.065*step)
    put(3,-.051*hold,-.102*twirl-.076*step,.06*step)
    put(4,-.08*twirl-.084*hold,.041*step,.078*hold)
    put(5,-.11-.023*hold+.028*wave,.093*twirl-.049*step,.058*wave+.041*hold)
    put(6,(.95+.12*cos(a))*twirl+.34*stretch+.18*hold,
        -.62*twirl+.27*stretch,-.45*twirl-.086*hold)
    put(7,-.205*twirl,-.19*twirl,.15*twirl+.044*step,dz=-.034*twirl)
    for side in (-1,1):
        first=10 if side<0 else 13
        put(8+(side>0))
        put(first,.14-.74*stretch,.09*side,side*(.096+.54*stretch))
        put(first+1,-.35,.096*side,-.18*side)
        put(first+2,.115,.053*side)
        pose_arm(result,twirl,side,'tuck')
        if hold:pose_arm(result,hold,side,'peace' if side<0 else 'hip')
        j=16 if side<0 else 19
        if side<0:
            thigh=-.046-.164*twirl-.271*step-.38*lift
            knee=.092+.834*twirl+.122*step+.72*lift
            opening=-.036+.353*twirl-.159*step
            pitch=.46*twirl+.31*lift
        else:
            thigh=-.046+.032*twirl+.07*step
            knee=.092+.062*step
            opening=.036-.123*twirl+.137*step
            pitch=.277*twirl
        put(j,thigh,side*(.06+.12*step),opening)
        put(j+1,knee)
        put(j+2,-thigh-knee+pitch,side*.051,-.87*opening+.039*step)
    return result

def surf_pose(t,fast):
    """Left foot forward. Both shoes stay fixed in board space while
    the hips travel with the swell and the shoulders open toward the nose."""
    import numpy as np
    def unit(v):
        return v/max(1.e-8,np.linalg.norm(v))
    def rotate(q,v):
        uv=2*np.cross(q[:3],v)
        return v+q[3]*uv+np.cross(q[:3],uv)
    def align(a,b):
        a,b=unit(a),unit(b)
        return unit(np.r_[np.cross(a,b),1+a@b])
    def compose(q,r):
        return np.r_[q[3]*r[:3]+r[3]*q[:3]+np.cross(q[:3],r[:3]),
                     q[3]*r[3]-q[:3]@r[:3]]
    inv=np.array([-1.,-1.,-1.,1.])
    a=t*tau
    swell=.74*sin(2*a)+.26*cos(a)
    balance=sin(a+.57)
    x=.029*balance+.015
    y=-.107-.067*fast+(.020+.019*fast)*swell
    z=.019+.058*fast+.036*sin(a-.71)
    root=np.array([x,y,z])
    value=[None]*len(BONES)
    def put(j,pitch=0,yaw=0,roll=0,shift=(0,0,0)):
        value[j]=np.array(quaternion(pitch,yaw,roll)),shift
    put(0,shift=root)
    put(1,0,-.984+.067*balance,-.047*balance)
    tilt=.136+.136*fast-.063*swell
    put(2,.64*tilt,.212+.053*balance,-.12*fast+.044*balance)
    put(3,.36*tilt,.211+.041*sin(a-.35),-.07-.064*balance)
    put(4,-.061-.076*fast,.248-.061*balance,.018*balance)
    put(5,-.11+.053*fast-.043*sin(2*a-.48),.294-.065*balance,.066+.053*balance)
    put(6,.165+.61*fast+.107*sin(2*a-.9),.207+.14*balance,.114*cos(a))
    put(7,-.18*fast+.06*swell,.072*balance,-.095*balance,(0,0,-.04*fast))
    # The leading arm guides the board. The trailing hand stays nearer
    # the back knee, rising on the opposite half of the wave.
    put(8,.034,.109,-.051*balance,(-.004,-.017,-.026))
    put(9,-.09,.126,.068*balance,(.009,.014,.032))
    put(10,.36+.217*fast,-.12,-.55-.235*fast+.13*balance)
    put(11,-.63+.126*balance,-.091,.136)
    put(12,.126,-.037,.19+.053*cos(a-.77))
    put(13,-.314-.13*fast,.09,.636+.228*fast+.147*sin(a+.32))
    put(14,-.566-.146*swell,.069,-.104)
    put(15,.24+.09*cos(a-.12),-.082,-.18)
    for side,j in ((-1,16),(1,19)):
        # Solve each knee on its own pole, then undo the parent rotations
        # at the ankle. There is no per-frame inverse kinematics on console.
        hip=value[1][0]
        thigh,shin,foot=[np.array(BONES[i][2]) for i in range(j,j+3)]
        upper,lower=shin-thigh,foot-shin
        ankle=np.array([.032*side,.109,.32*side-.027])
        pivot=np.array(BONES[1][2])
        delta=pivot+rotate(hip*inv,ankle-root-pivot)-thigh
        reach=np.linalg.norm(delta)
        axis=unit(delta)
        pole=np.array([.32*side,0.,1.])
        plane=unit(pole-(pole@axis)*axis)
        A,B=map(np.linalg.norm,(upper,lower))
        assert abs(A-B)<reach<A+B
        u=(reach*reach+A*A-B*B)/(2*reach)
        knee=axis*u+plane*sqrt(max(0,A*A-u*u))
        q=align(upper,knee)
        r=align(lower,rotate(q*inv,delta-knee))
        level=np.array(quaternion(0,-.56 if side>0 else -1.32,0))
        shoe=compose(compose(compose(hip,q),r)*inv,level)
        value[j]=(q,(0,0,0))
        value[j+1]=(r,(0,0,0))
        value[j+2]=(shoe,(0,0,0))
    return value

def squat_pose(t,berry=False):
    """Sink back with planted shoes, reach, then lift the hand on standing."""
    low=plateau(t,.015,.365,.53,.914)
    grab=plateau(t,.121,.408,.517,.80)
    hold=plateau(t,.484,.762,.833,1.)
    look=plateau(t,0,.241,.62,.949)
    settle=sin(pi*limit((t-.81)/.19))
    up=-(.154 if berry else .332)*low+.013*settle
    back=-(.063 if berry else .116)*low
    lean=(.33 if berry else .734)*low
    result=[None]*len(BONES)
    def put(j,x=0.,y=0.,z=0.,dx=0.,dy=0.,dz=0.):
        result[j]=quaternion(x,y,z),(dx,dy,dz)
    put(0,dy=up,dz=back)
    put(1,0,0,-.009*low)
    put(2,.56*lean,.082*low,.026*low)
    put(3,.44*lean,.142*low,-.021*low)
    put(4,-.39*lean+.136*look,-.11*low)
    put(5,-.11-.29*lean+.209*look+.053*hold,-.04*low-.108*hold,.048*hold)
    put(6,.051+.49*low-.164*hold+.113*settle,.23*low,.068*hold)
    put(7,.277*low,.16*low,.144*low,dz=-.029*low)
    for side in (-1,1):
        arm=10 if side<0 else 13
        put(8+(side>0),y=.075*low,dy=-.033*grab if side<0 else .021*low,
            dz=.047*grab if side<0 else -.016*low)
        if side<0:
            # Extend toward the top of the item, then fold it in toward
            # the strap as her hips rise. Pick berries from higher up.
            arc=1.09 if berry else 1.106
            put(arm,.12-.58*low+(.46-arc)*grab-.16*hold,.01+.06*grab,
                -.102+.197*grab-.08*hold)
            put(arm+1,-.29+.185*grab-.97*hold,-.07,-.008+.096*grab)
            put(arm+2,.115-.209*grab-.094*hold)
        else:
            put(arm,.16+.291*low,.068-.17*low,.095+.36*low)
            put(arm+1,-.39-.48*low,.09,-.18*low)
            put(arm+2,.115+.14*low)
        thigh=16 if side<0 else 19
        a,b=hypot(.322,.004),hypot(.315,.024)
        down=.746+up-.109
        forward=-back-.02
        bend=acos(min(.993,max(-.94,(down*down+forward*forward-a*a-b*b)/(2*a*b))))
        hip=atan2(-forward,down)-atan2(b*sin(bend),a+b*cos(bend))+atan2(.004,.322)
        knee=bend-atan2(.004,.322)-atan2(.024,.315)
        # Let the knees open without sliding the two soles sideways.
        opening=.105*low
        put(thigh,hip,side*opening,side*(.036+.013*low))
        put(thigh+1,knee)
        put(thigh+2,-hip-knee,side*.055,-side*.028)
    return result


def send_out(t):
    """Left hand at the satchel, hand-off, arm cock, release and follow-through.

    Solve the two chains in chest space. The Ball itself uses the two
    resulting palm sockets in the runtime, so the key poses and every
    blended frame carry it through the same arc as the character.
    """
    import numpy as np
    s=t*3
    p=pose('Breathing',t)
    reach=plateau(s,.25,.58,.98,1.35)
    pull=plateau(s,.82,1.23,1.92,2.21)
    coil=plateau(s,1.84,2.18,2.20,2.43)
    sweep=plateau(s,2.21,2.48,2.52,3.16)
    late=plateau(s,2.32,2.66,2.70,3.17)
    def put(j,pitch=0,yaw=0,roll=0,shift=(0.,0.,0.)):
        p[j]=(quaternion(pitch,yaw,roll),shift)
    put(1,-.036*coil+.067*late,.07*reach-.15*coil+.20*sweep,.03*reach-.05*late,
        (.02*coil-.035*late,-.023*coil-.018*sweep,-.032*coil+.061*late))
    put(2,.065*reach-.042*coil+.075*sweep,.14*reach-.12*coil+.17*sweep)
    put(3,.04*reach-.065*coil+.083*sweep,.21*reach+.105*pull-.22*coil+.24*sweep,
        -.048*reach-.092*coil+.075*late)
    put(4,.082*reach,.044*reach+.11*coil-.17*sweep)
    put(5,.128*reach+.034*pull-.05*coil-.045*sweep,-.067*reach+.083*pull+.28*coil-.35*sweep,
        .035*reach+.05*coil-.06*sweep)
    put(6,.12*reach-.15*coil+.29*late,.13*reach-.19*coil+.48*late,-.05*pull+.14*sweep)
    put(7,-.025*reach-.08*late,-.065*pull+.11*coil-.21*sweep,.058*reach+.071*late,
        (.016*reach,.012*reach,-.016*late))
    for sign,j in ((-1,16),(1,19)):
        put(j,-.105*coil+.04*sweep+sign*(.062+.077*sweep),-.07*reach+.15*coil-.20*sweep,sign*.07)
        put(j+1,.16*coil+.11*sweep)
        put(j+2,-.068*coil-.12*sweep)
    def solve(side,keys):
        # Each row has time, wrist centre and the point just beyond the
        # middle fingers. Shape-preserving interpolation avoids overshoot
        # near the hand-off, where the two fingertips are coincident.
        at=np.array(keys)
        # Monotone piecewise cubic with zero velocity at a local extremum.
        width=np.diff(at[:,0])
        slopes=np.diff(at[:,1:],axis=0)/width[:,None]
        tangent=np.zeros_like(at[:,1:])
        a,b=slopes[:-1],slopes[1:]
        v=(2*width[1:]+width[:-1])[:,None]
        w=(2*width[:-1]+width[1:])[:,None]
        np.divide((v+w)*a*b,v*b+w*a,out=tangent[1:-1],where=(a*b)>0)
        i=max(0,min(len(width)-1,int(np.searchsorted(at[:,0],s))-1))
        r=(s-at[i,0])/width[i]
        target=at[i,1:]*(1-smooth(r))+at[i+1,1:]*smooth(r)
        target+=width[i]*r*(1-r)*((1-r)*tangent[i]-r*tangent[i+1])
        shoulder=np.array([.008*side,.014*reach,.017*reach])
        if side<0:
            shoulder+=np.array([.008*pull-.051*coil+.027*late,.025*pull+.073*coil+.035*sweep,
                                .023*pull-.036*coil+.073*sweep])
            pole=np.array([-.72-.45*coil,-1+.31*coil,-.15-.56*coil])
        else:
            pole=np.array([.92,-.6,-.61])
        pose_arm(p,1,side,'ball',(target[:3],target[3:],shoulder,pole))
    solve(1,[
        (0,.30,.877,.043,  .31,.74,.08),
        (.28,.312,.92,-.024, .31,.80,-.039),
        (.55,.307,1.018,-.105, .244,.916,-.092),
        (.66,.31,1.015,-.108, .244,.916,-.092),
        (.82,.34,1.083,.047, .30,1.036,.18),
        (1.04,.113,1.15,.295, .005,1.154,.357),
        (1.11,.113,1.15,.295, .005,1.154,.357),
        (1.38,.254,1.03,.203, .276,.921,.275),
        (1.74,.285,.959,.122, .264,.841,.177),
        (2.16,.29,1.164,.309, .21,1.182,.434),
        (2.42,.30,.945,.088, .28,.83,.118),
        (2.61,.36,.961,-.098, .39,.85,-.185),
        (3,.27,.942,.077, .25,.83,.143)])
    solve(-1,[
        (0,-.295,.898,.055, -.304,.774,.124),
        (.63,-.277,.959,.16, -.23,.881,.26),
        (.88,-.21,1.078,.264, -.134,1.122,.352),
        (1.04,-.11,1.13,.296, .005,1.154,.357),
        (1.11,-.11,1.13,.296, .005,1.154,.357),
        (1.39,-.304,1.151,.245, -.31,1.258,.33),
        (1.81,-.304,1.151,.245, -.31,1.258,.33),
        (1.99,-.427,1.21,.198, -.434,1.338,.246),
        (2.17,-.54,1.438,-.13, -.52,1.55,-.195),
        (2.26,-.50,1.581,-.059, -.475,1.70,-.09),
        (2.34,-.433,1.577,.171, -.428,1.685,.272),
        (2.43,-.307,1.43,.381, -.275,1.424,.51),
        (2.61,-.104,1.137,.355, -.007,1.058,.41),
        (2.8,-.15,1.026,.312, -.102,.933,.39),
        (3,-.25,.952,.224, -.217,.854,.322)])
    return p

def trainer_pose(t,order):
    """Feet apart, weight forward. Telegraph an instruction with
    the chest, then extend the right arm and settle back into guard."""
    import numpy as np
    breath=sin(t*tau)
    load=plateau(t,.005,.113,.138,.255) if order else 0
    point=plateau(t,.121,.27,.593,.91) if order else 0
    ease=plateau(t,.241,.402,.518,.78) if order else 0
    follow=plateau(t,.34,.64,.76,.966) if order else 0
    p=pose('Breathing',t)
    def put(j,pitch=0,yaw=0,roll=0,dx=0,dy=0,dz=0):
        p[j]=quaternion(pitch,yaw,roll),(dx,dy,dz)
    put(1,.023,.022-.075*load+.084*point,.016-.048*load+.042*point,
        -.015-.024*load+.026*point,-.025-.016*load-.006*point,.014+.034*point)
    put(2,.022-.009*breath-.066*load+.076*point,.051-.184*load+.181*point,
        -.009+.035*point,dy=.006*breath)
    put(3,.025-.014*breath-.056*load+.063*point,.041-.111*load+.105*point,
        -.011+.052*point,dy=.008*breath)
    put(4,-.014-.041*point,-.029+.104*load-.154*point,dy=.005*breath)
    put(5,-.094+.024*breath+.065*load+.035*point-.063*ease,
        -.062+.164*load-.207*point,-.041*point)
    put(6,.058*cos(2*tau*t)+.28*point-.19*follow,.04*breath+.23*ease-.10*point)
    put(7,-.034-.036*point,-.063*load+.036*follow,.022*breath-.045*point)
    for sign,j in ((-1,16),(1,19)):
        put(j,-.151-sign*.146-point*.052,-.035+.13*sign,-.015+.126*sign)
        put(j+1,.227+.083*point+.048*load)
        put(j+2,-.118+sign*.13-.066*point-.035*load)
    wrist=np.array([-.262+.056*load+.011*point,1.036+.216*load+.305*point-.037*ease,
                    .209-.124*load+.309*point])
    tip=wrist+np.array([.096-.096*point,.033+.113*load-.041*point,.118+.055*point])
    pose_arm(p,1,-1,'ball',(wrist,tip,
            np.array([-.011-.044*load,.012+.041*load+.032*point,.025+.057*point]),
            np.array([-.92,-.82+.29*load,-.4])))
    wrist=np.array([.267+.078*point,.949+.127*load+.026*ease,.136-.257*point])
    pose_arm(p,1,1,'ball',(wrist,wrist+[-.095,-.095,.05],
            np.array([.012,.005,.016-.037*point]),np.array([.95,-.52,-.54])))
    return p


def tread_water(t):
    """Two lazy flutter kicks per scull, with no contact with the floor."""
    import numpy as np
    a=t*tau
    lift=sin(a-.64)
    sway=sin(2*a-.55)
    drift=cos(a)
    p=[(quaternion(0,0,0),(0.,0.,0.))]*len(BONES)
    def put(j,pitch=0,yaw=0,roll=0,dx=0,dy=0,dz=0):
        p[j]=quaternion(pitch,yaw,roll),(dx,dy,dz)
    # Float up after the outward sweep. The hips turn with the knees,
    # the shoulders counter and the eyes stay level with the opponent.
    put(0,dx=.024*sway,dy=.184+.066*lift+.011*cos(4*a),dz=.038*drift)
    put(1,.075+.026*drift,-.111*sway,.051*cos(2*a))
    put(2,.052+.027*drift,.049*sway,-.029*cos(2*a))
    put(3,.048-.031*lift,.068*sway,-.034*cos(2*a))
    put(4,-.053-.02*drift)
    put(5,-.176+.033*lift-.022*drift,.034*cos(a-.43),.025*drift)
    put(6,.53+.214*sin(a-1.37),.18*sin(2*a-1.22),.081*drift)
    put(7,-.04+.032*drift,-.04*sway,.025*lift)
    for side,tag in ((-1,'R'),(1,'L')):
        j=JOINT['Thigh.'+tag]
        k=side*sin(2*a)
        trail=side*sin(2*a-1.08)
        # A knee comes forward as the opposite foot presses back.
        # The ankle relaxes late in the downstroke and the toes trail.
        put(j,-.494-.443*k,side*(.153+.076*trail),side*(.173+.073*trail))
        put(j+1,.931+.506*side*sin(2*a+1.16))
        put(j+2,.538+.21*trail,side*.076,-side*.057)
        # A broad, low sweep, then gather the hands near the chest.
        b=a+side*.17
        wrist=np.array([side*(.361+.208*sin(b)),1.063+.097*cos(b),.165+.143*cos(b)-.076*sin(b)])
        fingers=wrist+[side*(.067*cos(b)-.04),-.055-.076*sin(b),.097-.064*sin(b)]
        shrug=np.array([side*.012,.008+.027*cos(b),.023+.029*cos(b)])
        pole=np.array([side*.81,-.89,-.24])
        pose_arm(p,1,side,'ball',(wrist,fingers,shrug,pole))
    return p


def sit_down(t):
    """A small forward lean, then a seated rest. Reverse for standing."""
    import numpy as np
    p=pose('Breathing',0)
    def joint(j,x=0,y=0,z=0,dy=0):
        p[j]=quaternion(x,y,z),(0,dy,0)
    lower=smooth((t-.16)/.7)
    lean=sin(pi*smooth(t/.92))
    settle=sin(pi*smooth((t-.64)/.33))
    # The chair origin is the centre of the cushion. Keep a little
    # room at the back while both feet stay beyond its leading edge.
    p[0]=quaternion(0,0,0),(0,-.222*lower-.017*settle,.077*lower)
    joint(1,-.031*lean)
    joint(2,.166*lean+.038*lower)
    joint(3,.13*lean-.017*lower)
    joint(4,-.113*lean)
    joint(5,-.096-.119*lean+.057*lower)
    joint(6,-.28*lean+.093*settle)
    joint(7,-.16*lower)
    for side in (-1,1):
        thigh=16 if side<0 else 19
        # The knee goes forward as the hips drop. Solve the shin to
        # keep the sole on the ground throughout the weight transfer.
        foot=.32*lower+side*.021*lower
        target_y=.637-.222*lower-.017*settle
        dist=hypot(foot,target_y)
        angle=atan2(foot,target_y)
        a=angle+acos(min(1,(dist*dist+.322**2-.315**2)/(2*dist*.322)))
        b=angle-acos(min(1,(dist*dist+.315**2-.322**2)/(2*dist*.315)))
        joint(thigh,-a,side*.078*lower,side*.029*lower)
        joint(thigh+1,a-b)
        joint(thigh+2,b,side*.056*lower)
        wrist=np.array([side*.158,.939+side*.012,.237+side*.014])
        fingers=np.array([side*.087,.86,.314])
        shrug=np.array([side*.006,.001,.023])
        pole=np.array([side*.68,-1.,-.63])
        pose_arm(p,smooth((t-.03)/.88),side,'ball',(wrist,fingers,shrug,pole))
    return p


def desk_pose(t):
    """Rise from folded arms to an attentive seat with both elbows on the desk."""
    import numpy as np
    value=[((0.,0.,0.,1.),(0.,0.,0.)) for _ in BONES]
    def set_bone(i,x=0,y=0,z=0,dx=0,dy=0,dz=0):
        value[i]=quaternion(x,y,z),(dx,dy,dz)
    up=smooth((t-.055)/.855)
    delay=smooth((t-.23)/.77)
    look=smooth(t/.52)
    lift=sin(pi*up)
    set_bone(0,dy=-.216+.016*lift)
    # The chair and feet remain planted. Unroll the spine after the
    # head starts moving, with a small counter-swing at the hair tie.
    set_bone(2,.435-.372*up,-.062+.067*up,-.043*(1-up))
    set_bone(3,.306-.29*up,.094*up,-.064*(1-up))
    set_bone(4,.049-.16*look,.081*up)
    set_bone(5,.39-.46*look-.105*lift,.61-.67*up,-.238+.185*delay)
    set_bone(6,-.83+.94*delay+.182*lift,-.16*(1-delay))
    set_bone(7,-.41*(1-up),.04,0)
    for side in (-1,1):
        thigh=16 if side<0 else 19
        set_bone(thigh,-1.52,side*.071,side*.045)
        set_bone(thigh+1,1.73+side*.15)
        set_bone(thigh+2,.2-side*.11,side*.12)

        # The rig baker solves in torso space. Transform the desktop
        # targets back into it to avoid sliding or hovering hands.
        def invert(point,vector=False):
            point=np.array(point,dtype=float)
            for j in range(4):
                q,d=value[j]
                a=-np.array(q[:3])
                pivot=np.zeros(3) if vector else np.array(BONES[j][2])
                if not vector:point-=d
                local=point-pivot
                v=2*np.cross(a,local)
                point+=q[3]*v+np.cross(a,v)
            return point
        height=.927+.014*side+.104*lift
        wrist=invert((side*(.066+.118*delay),height,.445-.143*delay+side*.053))
        fingers=invert((side*(-.060+.178*delay),height-.006,.455-.038*delay+side*.065))
        pole=invert((side*.79,-1.,-.36),True)
        shrug=np.array([.009*side,.024-.015*up,.025])
        pose_arm(value,1,side,'ball',(wrist,fingers,shrug,pole))
    return value


def ivy_pose(t,pocket=0):
    """The left palm presents the Ball. A short scoop launches it.
    Match the asymmetrical stance in gfx/trainers/oak.png."""
    import numpy as np
    value=[((0.,0.,0.,1.),(0.,0.,0.)) for _ in BONES]
    def set_bone(i,x=0,y=0,z=0,dx=0,dy=0,dz=0):
        value[i]=quaternion(x,y,z),(dx,dy,dz)
    # Release and contact are at .27 and .77, parameterized to match
    # the two sockets used by the prop in the cartridge renderer.
    dip=plateau(t,0,.116,.128,.27)+.84*plateau(t,.765,.85,.866,1.)
    lift=plateau(t,.128,.31,.338,.595)+.48*plateau(t,.555,.716,.759,.86)
    air=plateau(t,.19,.405,.606,.805)
    height=.122*lift-.064*dip
    set_bone(0,dy=-.008*dip+.005*lift)
    set_bone(1,0,.13,-.046)
    set_bone(2,.031+.029*dip,-.082,.112)
    set_bone(3,-.064*lift,.077,-.023)
    set_bone(4,.052-.062*air,-.036,-.055)
    set_bone(5,.061-.28*air,.015+.38*air,-.086+.064*air)
    set_bone(16,.02,-.136,-.062)
    set_bone(19,-.129,.153,-.101)
    set_bone(20,.246)
    set_bone(21,-.105)
    wrist=np.array([.419+.033*lift,.991+height,.146+.026*lift])
    fingers=wrist+np.array([.104,.004+.033*lift,.066])
    pole=np.array([.01,-.92,-.39])
    shrug=np.array([-.008,.012*lift,.012])
    if pocket:
        # Arc above the welt. Roll the hand palm-in and tuck the fingers
        # first, then let the elbow settle away from the pocket seam.
        move=smooth(pocket/.74)
        drop=smooth((pocket-.53)/.47)
        turn=smooth(pocket/.67)
        flex=plateau(pocket,0,.45,.57,1)
        wrist=(1-move)*wrist+move*np.array([.24,.991,.071])
        wrist+=np.array([-.016*drop,.018*flex-.104*drop,.037*flex-.024*drop])
        fingers=wrist+(1-turn)*np.array([.104,.004,.066])+turn*np.array([-.01,-.127,-.026])
        pole=(1-move)*pole+move*np.array([.88,-.03,-.326])
        shrug+=np.array([-.004*move,.008*flex,-.018*drop])
    pose_arm(value,1,1,'ball',(wrist,fingers,shrug,pole))
    # Right cuff stops at the slanted welt. The fingers travel down
    # behind the cloth, with the elbow cocked out as in the trainer art.
    wrist=np.array([-.225,.893,.044])
    pose_arm(value,1,-1,'ball',(wrist,wrist+[.004,-.124,-.022],np.array([.012,0.,-.007]),np.array([-.84,-.02,-.32])))
    return value


def pose(name,t):
    """Return local transforms at a normalized time from 0 to 1."""
    if name=='Wake at desk':return desk_pose(t)
    if name=='Sit down':return sit_down(t)
    if name=='Ivy toss':return ivy_pose(t)
    if name=='Ivy pocket':return ivy_pose(0,t)
    if name=='Send out':return send_out(t)
    if name=='Tread water':return tread_water(t)
    if name in ('Battle guard','Battle order'):return trainer_pose(t,name=='Battle order')
    if name in ('Spin','Peace sign'):return spin_pose(t,name=='Peace sign')
    if name in ('Pick up','Pick berry'):return squat_pose(t,name=='Pick berry')
    if name in ('Surf','Surf ride'):return surf_pose(t,name=='Surf ride')
    a=t*tau
    breath=sin(a*(2 if name in ('Idle','Long idle') else 1))
    walk=name in ('Walk','Run')
    run=name=='Run'
    long=name=='Long idle'
    idle=name in ('Idle','Long idle')
    stance=name=='Hands on hips'
    cuff=name=='Wristband'
    check=plateau(t,.086,.244,.679,.87) if cuff else 0
    pull=(plateau(t,.353,.42,.454,.512)+.63*plateau(t,.521,.568,.593,.638)) if cuff else 0
    planted=plateau(t,.056,.216,.76,.954) if stance else 0
    air=sin(t*pi) if name=='Jump' else 0
    talk=name=='Talk'
    wave=plateau(t,.012,.21,.71,.981) if name=='Wave' else 0
    cheer=plateau(t,.02,.24,.64,.988) if name=='Found' else 0
    if walk or air: breath=0
    glance=0
    reach=0
    if long:
        # Bend toward the brim, settle the right hand on its side and look
        # from the ridge to the shore before letting the hand fall again.
        reach=plateau(t,.074,.223,.602,.793)
        glance=.61*plateau(t,.13,.309,.422,.604)-.58*plateau(t,.457,.67,.814,.965)
    elif cuff:
        glance=.16*check-.15*plateau(t,.724,.809,.877,.988)
    elif stance:
        glance=.275*plateau(t,.19,.337,.435,.557)-.208*plateau(t,.491,.622,.739,.862)
    elif idle:
        glance=.34*plateau(t,.252,.366,.462,.631)-.18*plateau(t,.667,.798,.849,.97)
    weight=(sin(a)*.024 if idle else 0)-.029*reach
    up=-.030-.063*cos(2*a-.28) if run else -.040+.033*cos(2*a) if walk else 0
    if stance:
        weight=.018*planted*sin(a-.47)
        up=-.017*planted
    if name=='Found':up=.142*sin(pi*limit((t-.115)/.281))
    # Jump height follows the game ledge. The portable clip also includes
    # the takeoff and landing flex so it works in place.
    if air:up=.048*air
    step=sin(a) if walk else 0
    roll=-.045*step if walk else weight*1.2
    hip_turn=(-.206 if run else -.113)*step if walk else .19*air if air else -.035*glance
    root_shift=weight+(-.035*cos(a) if walk else 0)
    value=[None]*len(BONES)
    def set_pose(i,x=0,y=0,z=0,dx=0,dy=0,dz=0):
        value[i]=(quaternion(x,y,z),(dx,dy,dz))
    set_pose(0,dx=root_shift,dy=up)
    set_pose(1,.062*air,hip_turn,roll)
    # Transfer weight through the pelvis, waist and rib cage. The chest
    # counter-rotates ahead of the elbow. Stabilize the gaze on the horizon.
    drive=sin(a+.14) if walk else 0
    lean=.372+.021*cos(2*a-.47) if run else .078+.012*cos(2*a) if walk else .102*air
    lean+=.084*check
    turn=(.239 if run else .128)*drive if walk else -.80*hip_turn
    rock=(.049 if run else .043)*sin(a+.52) if walk else .25*roll
    twist=turn-hip_turn
    set_pose(2,.57*lean-.009*breath-.055*cheer,.44*twist+.07*glance,
             .53*(rock-roll)-.033*reach+.026*wave,dy=.006*breath)
    set_pose(3,.43*lean-.009*breath-.055*cheer,.56*twist+.15*glance,
             .47*(rock-roll)-.038*reach+.037*wave,dy=.008*breath)
    set_pose(4,-.027*breath-.38*lean+.115*reach,.29*glance-.48*turn,
             .047*glance-.39*rock,dy=.007*breath-.025*reach)
    nod=.052*sin(3*a) if talk else .019*cos(2*a-.31) if walk else 0
    if cuff:
        nod=.359*check+.068*pull
    if stance:
        nod=-.066*planted+.081*plateau(t,.086,.168,.203,.268)
    set_pose(5,-.11-.25*lean+nod+(.076 if run else .043 if walk else 0)+.198*reach-.13*cheer,
             .75*glance+.042*step-.32*turn-(.234+.37*glance)*reach,
             .032*breath+.11*wave+.081*reach-.41*rock)
    set_pose(6,(.357 if run else .168 if walk else .054)*cos(2*a-.68)+(.33 if run else .065 if walk else 0)+.59*air,
             .28*step+.13*breath,-.26*step+.082*sin(a+.46))
    pack=1 if run else .45 if walk else 0
    set_pose(7,-.047*pack*cos(2*a-.56),-.081*pack*sin(a-.39),.051*pack*cos(a+.211),
             dy=.023*pack*sin(2*a+.24),dz=-.012*pack*(1+cos(2*a-.74)))
    for side in (-1,1):
        first=10 if side<0 else 13
        # Move the socket before swinging the humerus. Upper arm, elbow
        # and wrist reach their extremes at separate points in the stride.
        shoulder=sin(a+.22)*side if walk else 0
        swing=sin(a-.113)*side if walk else 0
        lift=(.027 if run else .023)*shoulder
        set_pose(8+(side>0),-.012*breath,(.119 if run else .071)*drive,
                 side*(lift+.029*breath+.092*(wave+cheer)*(side>0)),
                 dy=.013*shoulder+.006*breath,dz=-(.018 if run else .009)*shoulder)
        arm=-.114+.519*swing if run else .058+.433*swing if walk else .149+.029*side+.029*breath
        elbow=-1.302+.208*side*sin(a-.64) if run else -.345+.129*side*sin(a-.53) if walk else -.339-.052*side-.047*breath
        flare=.162+.073*swing if run else .103+.054*swing if walk else .096+.021*breath+air*.759
        twist=side*(-.118 if run else -.04 if walk else .081)
        shrug=0
        wrist=-.116*side*sin(a-.82) if walk else .115
        if talk:
            elbow-=.29+.31*sin(a*2+side)
            flare+=.181
        if side<0 and reach:
            arm-=.47*reach
            flare+=.61*reach
            elbow-=.57*reach
        if side>0 and (wave or cheer):
            arm-=1.74*wave+2.16*cheer
            flare+=.548*wave+.448*cheer
            elbow-=1.073*wave+.572*cheer
            wrist+=.192*wave
            shrug=.054*(wave+cheer)
        set_pose(first,arm,twist,flare*side,dy=shrug)
        inward=.12 if run else .061 if walk else .198+.025*breath
        if wave or cheer:inward=0
        set_pose(first+1,elbow,.096*side,side*(.14*reach-inward))
        set_pose(first+2,wrist,side*.053,.473*wave*sin(4*a) if side>0 else .013*breath)
        thigh=16 if side<0 else 19
        if walk:
            angle,knee,foot=stride(t,side,run,up,roll,hip_turn)
            ankle_drop=0
        else:
            angle=-.046-.48*air*(1+.521*side)-weight*side
            knee=.092+.693*air
            foot=-angle-knee+.465*air
            ankle_drop=.024*air
        spread=0
        if stance:
            # Stagger the two foot plants and counter-roll each ankle.
            offset=.061 if side>0 else 0
            spread=.194*plateau(t,.058+offset,.136+offset,.766+offset,.853+offset)
            raise_foot=plateau(t,.046+offset,.085+offset,.113+offset,.157+offset)
            raise_foot+=plateau(t,.747+offset,.783+offset,.819+offset,.88+offset)
            angle-=.263*raise_foot
            knee+=.526*raise_foot
            foot-=.263*raise_foot
        set_pose(thigh,angle,side*(.06+.52*spread),-.66*roll+(.036+spread)*side,
                 dy=-.49*ankle_drop)
        set_pose(thigh+1,knee,dy=-.27*ankle_drop)
        set_pose(thigh+2,foot,side*.051,-side*spread,dy=-.24*ankle_drop)
        if stance:
            offset=.066 if side>0 else 0.
            amount=plateau(t,.043+offset,.201+offset,.744+offset,.906+offset)
            if amount>0:pose_arm(value,amount,side,'hip')
        elif cuff:
            amount=plateau(t,.048,.237,.713,.914) if side>0 else plateau(t,.148,.328,.632,.81)
            if amount>0:pose_arm(value,amount,side,'cuff',pull)
    if reach>0:pose_arm(value,reach)
    return value

def frames(clip):
    count=CLIPS[clip][1]
    prev=None
    for n in range(count+1):
        bones=pose(clip,n/count)
        if prev is not None:
            for i,(q,d) in enumerate(bones):
                if sum(a*b for a,b in zip(q,prev[i][0]))<0:
                    bones[i]=(tuple(-k for k in q),d)
        yield bones
        prev=bones

def identifier(s):
    return re.sub('[^A-Z0-9]','_',s.upper())

def peace_mesh():
    """Two tapered fingers in the right hand's local bind space.
    The fist under them is shared by every motion and detail level."""
    import numpy as np
    key=spin_pose(.5,True)
    # Solve in chest space at the held pose, then undo arm, elbow, wrist.
    def local(v):
        for j in (10,11,12):
            q=np.array(key[j][0])
            a=2*np.cross(-q[:3],v)
            v=v+q[3]*a+np.cross(-q[:3],a)
        return v
    pivot=np.array([-.298,.776,.068])
    verts=[];colors=[];faces=[]
    for sign in (-1,1):
        start=len(verts)
        base=np.array([sign*.014,.013,.005])
        tip=np.array([sign*.051-.040,.106 if sign<0 else .126,.010])
        axis=tip-base
        normal=np.array([axis[1],-axis[0],0])
        normal/=np.linalg.norm(normal)
        for center,r in ((base,.018),(tip,.014)):
            for i,(a,b) in enumerate([(-1,-1),(1,-1),(1,1),(-1,1)]):
                verts.append(pivot+local(center+normal*a*r+[0,0,r*b]))
                colors.append((0xc17b50,0xdb9561,0xffce9c,0xffe8c8)[i])
        for i in range(4):
            j=(i+1)%4
            faces.extend([(start+i,start+j,start+4+i),(start+4+i,start+j,start+j+4)])
        faces.extend([(start+4,start+5,start+6),(start+6,start+7,start+4)])
    return pivot,np.array(verts),colors,faces

def grip_path(clip):
    """Bake the carried item's center using the same 22 joints. Avoid a
    second skeleton evaluation while the field is drawing the pickup."""
    import numpy as np
    for bones in frames(clip):
        point=np.array([-.31,.544,.150])
        j=JOINT['Hand.R']
        while j>=0:
            _,parent,pivot=BONES[j]
            q,d=bones[j]
            axis=2*np.cross(q[:3],point-pivot)
            point+=q[3]*axis+np.cross(q[:3],axis)+d
            j=parent
        yield point

def save():
    data=bytearray()
    header=['// Generated by tools/rig.py. Joint order is part of the vertex format.',
            '#pragma once','enum {']
    header.extend('    BONE_'+identifier(b[0])+',' for b in BONES)
    header.append('    BONES\n};\nenum {')
    header.extend('    MOTION_'+identifier(k)+',' for k in CLIPS)
    header.extend(['    MOTIONS\n};','static const struct {int parent; float x,y,z;} rig[BONES]={'])
    for _,parent,xyz in BONES:
        header.append('    {%d,%.6ff,%.6ff,%.6ff},'%(parent,*xyz))
    header.extend(['};','static const struct {int first,steps;float seconds;} clips[MOTIONS]={'])
    offset=0
    for name,(seconds,count,_) in CLIPS.items():
        header.append('    {%d,%d,%.5ff},'%(offset,count,seconds))
        offset+=count+1
        for sample in frames(name):
            for q,delta in sample:
                data.extend(pack('>8h',*[round(v*16384) for v in q],
                                 *[round(v*4096) for v in delta],0))
    header.append('};')
    pivot,points,colors,faces=peace_mesh()
    header.append('static const int16_t finger_base[3]={%d,%d,%d};'%tuple(round(a*2048) for a in pivot))
    header.append('static const struct {int16_t x,y,z; uint32_t color;} fingers[]={')
    for pos,color in zip(points,colors):
        header.append('    {%d,%d,%d,0x%06x},'%(*[round(a*2048) for a in pos-pivot],color))
    header.extend(['};','static const uint8_t finger_faces[][3]={'])
    header.extend('    {%d,%d,%d},'%f for f in faces)
    header.append('};')
    header.append('static const int16_t held_item[2][33][3]={')
    for name in ('Pick up','Pick berry'):
        assert CLIPS[name]==(1.,32,False)
        header.append('    {')
        for point in grip_path(name):
            header.append('        {%d,%d,%d},'%tuple(round(v*4096) for v in point))
        header.append('    },')
    header.append('};')
    (BASE/'art'/'motion.bin').write_bytes(data)
    (BASE/'src'/'rig_data.h').write_text('\n'.join(header)+'\n')
    print(len(BONES),'joints,',len(CLIPS),'clips,',offset,'poses,',len(data),'bytes')

if __name__=='__main__':
    save()
