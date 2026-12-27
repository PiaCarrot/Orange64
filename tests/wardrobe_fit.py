"""Check fitted clothing, swimming shoes and clasped hands in motion.

Run with Python and NumPy after updating character meshes or the motion bank.
Tests the shipping compressed geometry, including narrow field silhouettes.
"""
from pathlib import Path
import re
import sys

import numpy as np

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from formats.mesh_io import mesh_batches
from formats.coach_stream import expand_coach
from rig import BONES, CLIPS, JOINT


def poses(clips=('Breathing','Idle','Walk','Talk','Wave',
                 'Send out','Battle guard','Battle order'),arms=None):
    # Same interpolation and pivot order as sample() / pose() in actors.c.
    # Check every key and the middle of every blend.
    keys=np.fromfile(ROOT/'art/motion.bin',dtype='>i2').reshape(-1,len(BONES),8)
    start=0
    for name,(_,steps,_) in CLIPS.items():
        first=start
        start+=steps+1
        if name not in clips:continue
        for i in range(2*steps+1):
            p=(keys[first+i//2].astype(float)+keys[first+(i+1)//2])*.5
            if arms is not None:
                # Mirror chest_pose at full weight while idle or talking.
                p[JOINT['Shoulder.R']:JOINT['Hand.L']+1]=arms
            mats=[]
            for key,(_,parent,pivot) in zip(p,BONES):
                x,y,z,w=key[:4]/np.linalg.norm(key[:4])
                m=np.eye(4)
                m[:3,:3]=[
                    [1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],
                    [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],
                    [2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]]
                m[:3,3]=pivot+key[4:7]/4096.-m[:3,:3]@pivot
                mats.append(mats[parent]@m if parent>=0 else m)
            yield (name,i*.5),np.array(mats)
    assert start==len(keys)


def skin(triangles,mats):
    xyz=triangles[:,:,:3]/2048.
    j=triangles[:,:,3]
    a=mats[j&31]
    b=mats[(j>>5)&31]
    m=a+((j>>10)/64.)[:,:,None,None]*(b-a)
    return np.einsum('ntij,ntj->nti',m[:,:,:3,:3],xyz)+m[:,:,:3,3]


def crosses(a,b):
    # Möller–Trumbore test on candidate triangle pairs, in both directions.
    def dot(u,v):
        return (u*v).sum(axis=-1)
    lo=(a.min(axis=1)[:,None,:]<=b.max(axis=1))
    hi=(a.max(axis=1)[:,None,:]>=b.min(axis=1))
    i,j=np.where((lo&hi).all(axis=-1))
    if not len(i):return False
    for edge,face in ((a[i],b[j]),(b[j],a[i])):
        base,v,w=face.transpose(1,0,2)
        v=v-base
        w=w-base
        for k in range(3):
            p=edge[:,k]
            u=edge[:,(k+1)%3]-p
            q=np.cross(u,w)
            det=dot(q,v)
            valid=np.abs(det)>1e-9
            div=np.where(valid,det,1.)
            r=p-base
            g=np.cross(r,v)
            x,y,t=dot(r,q)/div,dot(u,g)/div,dot(w,g)/div
            if (valid&(x>=0)&(y>=0)&(x+y<=1)&(t>0)&(t<1)).any():return True
    return False


def check(key,mesh,hem,frames):
    # The inside cap is intentionally pierced by both legs. Only the
    # outer fabric and piping must stay clear throughout the stride.
    tri=np.array(mesh_batches(mesh)[0])
    y=tri[:,:,1]
    j=tri[:,:,3]
    # The short Rocket uniform is stitched to the bottom of the utility
    # belt. Include the complete thigh up to the hip for this skirt.
    rocket=key[0]=='GruntF'
    heights=[.774,.736,.658,hem] if rocket else [.815,.678,hem+.034,hem]
    rings=np.rint(np.array(heights)*2048).astype(int)
    fabric=np.isin(y,rings)
    shell=tri[fabric.all(axis=1)&(y.max(axis=1)>rings[-1])]
    leg=((j&31)>=16)|(((j>>5)&31)>=16)
    limit=.79 if rocket else hem+.044
    legs=tri[(~fabric&leg).all(axis=1)&(y.max(axis=1)<=round(limit*2048))]
    assert len(shell) and len(legs),key
    for frame,mats in frames:
        assert not crosses(skin(shell,mats),skin(legs,mats)),(key,frame)


def check_kicks():
    frames=list(poses({'Tread water'}))
    assert frames and np.allclose(frames[0][1],frames[-1][1],atol=.001)
    for name in ('hero','hero_close','hero_wide','hero_far'):
        soles=np.array(mesh_batches((ROOT/'art'/f'{name}.mesh').read_bytes())[9])
        boots=[soles[(soles[:,:,3]==JOINT['Foot.'+side]).all(axis=1)] for side in 'RL']
        assert all(map(len,boots)),name
        strokes=[]
        for frame,mats in frames:
            r,l=(skin(b,mats) for b in boots)
            assert min(r[:,:,1].min(),l[:,:,1].min())>0,(name,frame)
            assert not crosses(r,l),(name,frame)
            strokes.append(r[:,:,2].mean()-l[:,:,2].mean())
        assert min(strokes)<-.25 and max(strokes)>.25,name
    print(f'Swimming shoes clear through {len(frames)} poses at all four detail levels')


def check_clasp(mesh,detail):
    # Quackenpoker holds one hand over the other behind his waist.
    # Both meshes must keep the same contact, clear of the shirt and belt.
    source=(ROOT/'src/quackenpoker_pose.inc').read_text()
    arms=np.array([list(map(int,re.findall(r'-?\d+',line)))
                   for line in source.splitlines() if '{{' in line])
    assert arms.shape==(8,8)
    tri=np.asarray(mesh_batches(mesh)[0])
    j=tri[:,:,3]
    hands=[tri[np.isin(j,[JOINT['Forearm.'+s],JOINT['Hand.'+s]]).all(axis=1)] for s in 'RL']
    shirt=tri[np.isin(j&31,[JOINT['Hips'],JOINT['Spine'],JOINT['Chest']]).all(axis=1)]
    assert len(shirt) and all(map(len,hands))
    for frame,mats in poses(('Idle','Breathing','Talk'),arms):
        r,l=(skin(hand,mats) for hand in hands)
        assert crosses(r,l),('separated hands',detail,frame)
        assert not crosses(np.concatenate((r,l)),skin(shirt,mats)),('hand inside shirt',detail,frame)


def main():
    check_kicks()
    data=(ROOT/'filesystem/coaches.bin').read_bytes()
    listing=(ROOT/'src/coaches.inc').read_text()
    rows=re.findall(r'    \{(\d+),(\d+),(\d+),(\d+),(\d+)\}, // (\w+)',listing)
    near={int(start):(int(size),int(packed)) for start,size,packed,*_ in rows}
    wide=re.findall(r'    \{(\d+),(\d+),(\d+),(\d+)\}, // (\w+)',listing)
    hems={'BugGirl':.519,'Beauty':.467,'Cissy':.298,'Nurse':.505,
          'Twins':.505,'Gran':.357,'Daisy':.357,'FanMom':.357,'GruntF':.641,'Emily':.565}
    frames=list(poses())
    total=len(hems)
    clasped=False
    for first,offset,length,packed,name in wide:
        if name not in hems and name!='Quackenpoker':continue
        hem=hems.pop(name,None)
        full,start,size,n=map(int,(first,offset,length,packed))
        for label,addr,raw,count in [('near',full,*near[full]),('wide',start,size,n)]:
            mesh=expand_coach(data[addr:addr+count],raw)
            if name=='Quackenpoker':
                check_clasp(mesh,label)
                clasped=True
            else:
                check((name,label),mesh,hem,frames)
    assert not hems and clasped,hems
    print(f'{total} skirts clear of both legs at two detail levels over {len(frames)} sampled poses')
    print('Quackenpoker keeps his hands clasped behind the shirt at both detail levels')


if __name__=='__main__':
    main()
