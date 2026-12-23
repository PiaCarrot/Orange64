"""Fit both turntables against the final, decoded N64 animation poses.

Keep vertex scans and perspective fitting on the host. The idle comparison
and five actions each support normal three-quarter and full yaw inspection.
"""
import argparse
from functools import lru_cache
from math import sin, cos, tan, radians, floor
from struct import unpack_from
import re
import numpy as np
from attack_points import read_model, project
from battle_sizes import model, poses, bank, ROOT


# Default each subject to an inward-facing three-quarter view. Wide
# wings, long weapons, single eyes and coiled tails need different angles.
ANGLES = {
    'VENUSAUR':23, 'SLOWBRO':28, 'GYARADOS':61, 'GYARADOS_MEGA':56,
    'AERODACTYL':49, 'SKARMORY':46, 'DRAGONITE_MEGA':16, 'MEWTWO':11,
    'SHARPEDO':57, 'STEELIX':22, 'STEELIX_CRYSTAL':33, 'STEELIX_MEGA':61,
    'STEELIX_CRYSTAL_MEGA':61, 'DRATINI':20,'DRAGONAIR':20,
    'DRATINI_PARTNER':20,'DRAGONAIR_PARTNER':20,
    'ELECTRODE_HISUI':14, 'VOLTORB_HISUI':15, 'AEGISLASH':22,
    'AEGISLASH_SHIELD':15, 'GIMMIGHOUL':19, 'SANDYGAST':20, 'PALOSSAND':22,
    'FALINKS':24, 'FALINKS_MEGA':15, 'MALAMAR_MEGA':18, 'BARBARACLE_MEGA':20,
    'KANGASKHAN_MEGA':24, 'PANGORO':27, 'BANETTE':19, 'BANETTE_MEGA':21,
    'LATIOS':48, 'LATIAS':48, 'LATIOS_MEGA':48, 'LATIAS_MEGA':48,
    'MIMIKYU':20, 'MIMIKYU_BUSTED':20, 'CHARCADET':18, 'CERULEDGE':21,
    'ARMAROUGE':21, 'MARSHADOW':17, 'MARSHADOW_ZENITH':17, 'CLODSIRE':21,
    'RATICATE_ALOLA':18, 'GEODUDE_ALOLA':16, 'GRAVELER_ALOLA':20,
    'GOLEM_ALOLA':26, 'VULPIX_ALOLA':43, 'NINETALES_ALOLA':52,
    'MAROWAK_ALOLA':12, 'EXEGGUTOR_ALOLA':44,
    'PONYTA_GALAR':47, 'RAPIDASH_GALAR':52, 'FARFETCH_D_GALAR':14,
    'MR__MIME_GALAR':18, 'WEEZING_GALAR':11, 'ZIGZAGOON_GALAR':39,
    'LINOONE_GALAR':28, 'STUNFISK_GALAR':53, 'CORSOLA_GALAR':17,
    'CURSOLA':17, 'OBSTAGOON':24, 'WYRDEER':25,
}
D=4.02
C,S=cos(.102),sin(.102)
F=120/tan(radians(18))
LO,HI=7/F,151/F
UP,DOWN=63/F,53/F


def bounds(x,y,z):
    """Return worst camera-space extents, relative to a stage mark."""
    depth=z*C+y*S
    vert=y*C-z*S
    return (np.max(vert+UP*depth),np.max(-vert+DOWN*depth),
            np.max(-x-LO*depth),np.max(x+HI*depth))


def limit(profiles,lift):
    h=lift-.429
    d=D-S*h
    limits=[1.47]
    for up,down,inner,outer in profiles:
        if up>0:limits.append((UP*d-C*h)/up)
        if down>0:limits.append((DOWN*d+C*h)/down)
        if inner>0:limits.append((1.00-LO*d)/inner)
        if outer>0:limits.append((HI*d-.72)/outer)
        if inner+outer>0:limits.append((HI-LO)*d/(inner+outer))
    size=floor(min(limits)*128)
    assert 12<size<255,size
    # Only nudge the model off the shadow center when the framing
    # requires it. The offset is in outward, rather than world, units.
    def offset(row):
        lo=LO*d-.86+row[2]*size/128
        hi=HI*d-.86-row[3]*size/128
        return round(128*min(max(0,lo),hi))
    return size,[offset(row) for row in profiles]


@lru_cache(None)
def fit(key,angle):
    if key is None:
        return (125,125,0,0,0,0)
    points=poses(key)
    x,y,z=points.reshape(-1,3).T
    a=radians(angle)
    profiles=[bounds(j*x*cos(a)-z*sin(a),y,j*x*sin(a)+z*cos(a)) for j in (-1,1)]
    lift=min(.23,max(0.,-float(y.min())+.004))
    idle,_=limit(profiles,lift)
    # Place short flying and horizontal silhouettes above the platform.
    # Keep grounded bodies and feet attached to their actual contact plane.
    if np.percentile(y,5)>.08:
        lift=max(lift,min(.20,.47-float(np.median(y))*idle/128))
    lift=round(lift*128)
    idle,(left,right)=limit(profiles,lift/128)
    # A conservative analytic envelope for 360 degree manual rotation.
    radius=np.hypot(x,z)
    orbit=(np.max(y*(C+UP*S)+radius*abs(UP*C-S)),
           np.max(y*(-C+DOWN*S)+radius*(S+DOWN*C)),
           np.max(radius*np.hypot(1.,LO*C)-y*LO*S),
           np.max(radius*np.hypot(1.,HI*C)+y*HI*S))
    turn,_=limit([orbit],lift/128)
    d=D-S*(lift/128-.429)
    if orbit[2]>0:turn=min(turn,floor(128*(.86-LO*d)/orbit[2]))
    if orbit[3]>0:turn=min(turn,floor(128*(HI*d-.86)/orbit[3]))
    assert 0<turn<=idle and abs(left)<=19 and abs(right)<=19
    return (idle,turn,angle,lift,left,right)


# The gallery uses every non-idle attack schedule except the stride.
# Keep the order and fallback in sync with monster_play and action_start.
ACTION_END = (27,60,81,123,150)
# HUD ends at row 50 and restarts at 179. Give turns three pixels of
# clearance at the outer borders and on either side of the centre line.
AUP,ADOWN = 66/F,56/F
AIN,AOUT = 3/F,157/F
# The VI's first and last four samples can be masked. In the three
# poses where a narrow extremity touched that mask, leave two more
# pixels inside the visible image. IDs here are original Stadium IDs.
VI_RIM = {(6,1), (42,3), (51,5)}  # tail, Golbat wing, Dugtrio mound


def tail_flame(pose,joint,start,end):
    """Include the separate camera-facing plate in src/monsters.c fire()."""
    origins=np.array([pose(t)[joint,:,3] for t in range(start,end)])
    # The plate turns toward the eye, so cover both ends of its vertical
    # range with a circumscribed ring in the socket's horizontal plane.
    radius=.108/cos(radians(11.25))
    corners=np.array([(radius*cos(a),y,radius*sin(a))
                      for a in np.arange(16)*np.pi/8
                      for y in (-.19*.435,.81*.435)])
    return (origins[:,None,:]+corners).reshape(-1,3)


def action_points(vertices,pose,first,end):
    xyz = np.array([project(vertices,pose(t)) for t in range(first,end)])
    # Some Stadium clips launch a separate prop (Kadabra's spoon,
    # Farfetch'd's leek) multiple body lengths. Keep the actor readable
    # when that happens. Leaps and stretches of the whole rig still count.
    center = np.median(xyz,axis=1,keepdims=True)
    dist = np.linalg.norm(xyz-center,axis=2)
    if dist.max() <= 1.25:
        return xyz.reshape(-1,3)
    ordered = np.sort(dist,axis=1)
    gap = np.diff(ordered,axis=1)
    gap[:,:int(.80*dist.shape[1])] = 0
    cuts = np.min(np.where((gap>.45) & (ordered[:,1:]>1.2),ordered[:,1:],np.inf),axis=1)
    return xyz[dist<cuts[:,None]]


def action_limit(bounds,size,lift,dx,ratio,edge):
    # Solve the four perspective inequalities for the model size.
    # The vertical correction and the side shift scale with the model.
    up,down,inner,outer = bounds
    h = lift/size
    x = dx/size
    d = D+.429*S
    maximum = size
    for n,v in ((AUP*d+.429*C,  up*ratio+h*(C+AUP*S)),
                (ADOWN*d-.429*C,down*ratio+h*(-C+ADOWN*S)),
                (.86-AIN*d,     inner*ratio-x-AIN*S*h),
                (edge*d-.86,    outer*ratio+x+edge*S*h)):
        if v>0:
            maximum=min(maximum,128*n/v)
    return maximum


def action_fit(points,values,ratio,edge=AOUT):
    idle,turn,angle,lift,left,right=values
    x,y,z=points.T
    radius=np.hypot(x,z)
    # With manual yaw, horizontal and depth coordinates describe a
    # circle. The maximum linear projection is the radius times the
    # length of the corresponding two coefficients.
    up=y*(C+AUP*S)
    down=y*(-C+ADOWN*S)
    inner=-y*AIN*S
    outer=y*edge*S
    all_yaws=(np.max(up+radius*abs(AUP*C-S)),
              np.max(down+radius*(S+ADOWN*C)),
              np.max(inner+radius*np.hypot(1.,AIN*C)),
              np.max(outer+radius*np.hypot(1.,edge*C)))
    orbit=action_limit(all_yaws,turn,lift,0,ratio,edge)
    stationary=idle
    # The usual three-quarter angle can often keep a much larger
    # model, particularly for a forward lunge. Check the intermediate
    # angles of the 20-degree handoff to the all-yaw size as well.
    for deg in (0,5,-5,10,-10,15,-15):
        blend=abs(sin(radians(deg)*.5))*5.76
        size=idle+(turn-idle)*blend
        # The second pedestal mirrors yaw and swaps the sign of X.
        a=radians(angle+deg)
        for j,shift in ((-1,left),(1,right)):
            side=j*x*cos(a)-z*sin(a)
            front=j*x*sin(a)+z*cos(a)
            bounds=(np.max(up+front*(AUP*C-S)),
                    np.max(down+front*(S+ADOWN*C)),
                    np.max(inner-side-AIN*C*front),
                    np.max(outer+side+edge*C*front))
            permitted=action_limit(bounds,size,lift,shift*(1-blend),ratio,edge)
            orbit=min(orbit,permitted)
            stationary=max(orbit,min(stationary,(permitted-orbit*blend)/(1-blend)))
    assert 0<orbit<=stationary<=idle,(orbit,stationary,idle,turn)
    return floor(stationary+1.e-6),floor(orbit+1.e-6)


@lru_cache(None)
def action_caps(key,values):
    if key is None:return values[:2]*len(ACTION_END)
    name,slot=key
    data=bank(name)[0]
    species,vertices,pose,idle,frames=read_model(data,slot)
    caps=[]
    first=0
    for action,end in enumerate(ACTION_END,1):
        if end>frames or (action==5 and name=='pbr' and frames==end):
            # The fifth track on these models is a stride. In the
            # gallery, Special replays the first attack instead.
            assert action==5
            caps.extend(caps[:2])
            break
        points=action_points(vertices,pose,idle+first,idle+end)
        edge=AOUT
        if name=='monsters' and (species,action) in VI_RIM:
            edge=154/F
            start=unpack_from('>I',data,slot*16+4)[0]
            joint=data[start+6]
            if joint!=255 and unpack_from('>H',data,start+14)[0]:
                flame=tail_flame(pose,joint,idle+first,idle+end)
                points=np.concatenate((points,flame))
        caps.extend(action_fit(points,values,.87 if action in (3,4) else .91,edge))
        first=end
    return tuple(caps)


def generate():
    names=re.findall(r'^\s*\{"[^"]+", BD_(\w+), ',(ROOT/'src/battle_data_tables.inc').read_text(
        encoding='utf8').partition('static const BdMove')[0],re.M)
    assert len(names)==552
    assert not ANGLES.keys()-set(names),ANGLES.keys()-set(names)
    out=['// Generated by tools/gallery_fit.py from the four cartridge banks.',
         'static const GalleryFit gallery_fit[BD_NUM_POKEMON+1]={','    {0},']
    for i,name in enumerate(names,1):
        values=fit(model(i),ANGLES.get(name,33))
        out.append('    {'+','.join(map(str,values))+'}, // '+name)
    out.append('};')
    out.extend(('#define IW_GALLERY_CAPS 1',
                'static const uint8_t gallery_caps[BD_NUM_POKEMON+1][2*(GALLERY_ACTIONS-1)]={','    {0},'))
    for i,name in enumerate(names,1):
        key=model(i)
        values=action_caps(key,fit(key,ANGLES.get(name,33)))
        assert len(values)==10 and all(0<v<256 for v in values),(name,values)
        out.append('    {'+','.join(map(str,values))+'}, // '+name)
    out.append('};')
    return '\n'.join(out)+'\n'


if __name__=='__main__':
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument('--check',action='store_true')
    args=arg.parse_args()
    text=generate()
    path=ROOT/'src/gallery_fit.inc'
    if args.check:assert text==path.read_text(),path
    else:path.write_text(text,encoding='utf8',newline='\n')
    print('Measured both gallery positions for 552 entries.')
