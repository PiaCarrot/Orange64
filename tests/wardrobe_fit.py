"""Check the tailored skirts against actual leg poses at both detail levels.

Run with Python and NumPy after updating character meshes or the motion bank.
Tests the shipping compressed geometry, including narrow field silhouettes.
"""
from pathlib import Path
import re
import sys

import numpy as np

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from mesh_io import mesh_batches
from pack_ground import expand_lz4
from rig import BONES, CLIPS


def poses():
    # Same interpolation and pivot order as sample() / pose() in actors.c.
    # Check every key and the middle of every blend.
    keys=np.fromfile(ROOT/'art/motion.bin',dtype='>i2').reshape(-1,len(BONES),8)
    start=0
    for name,(_,steps,_) in CLIPS.items():
        first=start
        start+=steps+1
        if name not in {'Breathing','Idle','Walk','Talk','Wave',
                        'Send out','Battle guard','Battle order'}:continue
        for i in range(2*steps+1):
            p=(keys[first+i//2].astype(float)+keys[first+(i+1)//2])*.5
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
    rings=np.rint(np.array([.815,.678,hem+.034,hem])*2048).astype(int)
    fabric=np.isin(y,rings)
    shell=tri[fabric.all(axis=1)&(y.max(axis=1)>rings[-1])]
    leg=((j&31)>=16)|(((j>>5)&31)>=16)
    legs=tri[(~fabric&leg).all(axis=1)&(y.max(axis=1)<=round((hem+.044)*2048))]
    assert len(shell) and len(legs),key
    for frame,mats in frames:
        assert not crosses(skin(shell,mats),skin(legs,mats)),(key,frame)


def main():
    data=(ROOT/'filesystem/coaches.bin').read_bytes()
    listing=(ROOT/'src/coaches.inc').read_text()
    rows=re.findall(r'    \{(\d+),(\d+),(\d+),(\d+),(\d+)\}, // (\w+)',listing)
    near={int(start):(int(size),int(packed)) for start,size,packed,*_ in rows}
    wide=re.findall(r'    \{(\d+),(\d+),(\d+),(\d+)\}, // (\w+)',listing)
    hems={'BugGirl':.519,'Beauty':.467,'Cissy':.298,'Nurse':.505,
          'Twins':.505,'Gran':.357,'Daisy':.357,'FanMom':.357}
    frames=list(poses())
    total=len(hems)
    for first,offset,length,packed,name in wide:
        if name not in hems:continue
        hem=hems.pop(name)
        full,start,size,n=map(int,(first,offset,length,packed))
        for label,addr,raw,count in [('near',full,*near[full]),('wide',start,size,n)]:
            mesh=expand_lz4(data[addr:addr+count],raw)
            check((name,label),mesh,hem,frames)
    assert not hems,hems
    print(f'{total} skirts clear of both legs at two detail levels over {len(frames)} sampled poses')


if __name__=='__main__':
    main()
