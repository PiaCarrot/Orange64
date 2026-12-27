"""Pick a launch point on each reduced battle rig, in that bone's local space.

Read the final cartridge data so changes in vertex ordering, rig reduction
or Mega proportions are visible. One eight-byte record serves every move,
action, color and alternate costume using the same mesh.
"""
from pathlib import Path
from struct import unpack_from
import argparse
import numpy as np
from pack_ground import expand_lz4
from formats.monster_compact import read_alias
from monster_motion import expand_bank

ROOT=Path(__file__).resolve().parents[1]
BANKS=("monsters","pbr","mega","forms")
FACTORS=(65,88,117,155,205,282,390,521)

def read_model(bank,n):
    ident,_,start,size,_=unpack_from(">HHIII",bank,n*16)
    header=bank[start:start+16]
    idle,_,bones,mats,_,actions,at,packed,_=unpack_from(">HH4BIHH",header)
    if packed:
        body=header+expand_lz4(bank[start+16:start+16+packed],size-16)
        start-=size-16-((packed+15)&~15)
    else:
        body=bank[start:start+size]
    offset=16*(1+mats)
    motion,_,total,*extent=unpack_from(">II4H",body,offset)
    steps=unpack_from(f">{idle+actions}H",body,offset+16)
    points=set()
    while True:
        count,paired,_,ns=unpack_from(">4H",body,at)
        if not count:break
        at+=8
        for i in range(0,paired,2):
            j=body[at+19]-160
            points.update((j,*unpack_from(">3h",body,at+p)) for p in (0,8))
            at+=32
        for i in range(paired,count):
            points.add((body[at+11],*unpack_from(">3h",body,at)))
            at+=16
        at=(at+2*ns+7)&~7
    verts=np.asarray(sorted(points),dtype=np.int32)
    stride=(12*bones+8+15)&~15
    assert len(verts) and 0<=verts[:,0].min() and verts[:,0].max()<bones
    def frame(i):
        assert i<total
        buf=np.frombuffer(bank,dtype=">u4",count=3*bones,offset=start+motion+i*stride)
        words=buf.astype(np.int64).reshape(bones,3)
        factor=np.array(FACTORS)[(words&1)@np.array([1,2,4])]
        translation=np.array([((b&0xfff0)^32768)-32768 for b in extent])
        matrix=np.empty((bones,3,4),dtype=np.int32)
        matrix[:,:,3]=translation+(((words>>1)&1023)<<(np.array(extent)&15))
        for k in range(3):
            matrix[:,:,k]=((((words>>(25-7*k))&127)^64)-64)*factor[:,None]
        return matrix.astype(np.int16).astype(np.int32)
    def pose(tick):
        i,blend=divmod(steps[tick],128)
        a=frame(i)
        if blend:a+=((frame(i+1)-a)*blend+64)>>7
        return a/4096.
    return ident,verts,pose,idle,actions

def project(verts,pose):
    m=pose[verts[:,0]]
    return (m[:,:,:3]@(verts[:,1:,None]/8192.))[:,:,0]+m[:,:,3]

def report(bank,n):
    ident,v,pose,idle,actions=read_model(bank,n)
    w=project(v,pose(0))
    print('index',n,'id',ident,'vertices',len(w),'height',round(w[:,1].max(),2),'median',w.mean(0).round(2))
    for j in np.unique(v[:,0]):
        a=w[v[:,0]==j]
        if a[:,2].max()<.03 or a[:,1].max()<.21:continue
        print(f'{j:2d} {len(a):3d}',a.mean(0).round(2),a.min(0).round(2),a.max(0).round(2))


def attachment(bank,n):
    ident,verts,pose,idle,actions=read_model(bank,n)
    m=pose(0)
    pts=project(verts,m)
    x,y,z=pts.T
    # The +Z face is the attack direction in both console rigs. Use a
    # patch of central, forward-facing vertices so a stray whisker, tail
    # or outstretched arm cannot easily become the mouth. Joint numbers
    # are local to each reduced skeleton, including the female variants.
    # The crown of the long-necked form sits above the battle frame.
    # Emit from the heads, but aim at the exposed body and tail below.
    score=z-1.9*np.abs(x)-1.4*(y-.57)**2
    if ident==435:score=z-1.15*np.abs(x)-4.5*(y-.78)**2
    first=np.argsort(-score,kind="stable")[:5]
    dist=np.bincount(verts[first,0],weights=[5,4,3,2,1])
    joint=int(np.argmax(dist))
    origin=pts[first].mean(axis=0)
    origin[0]*=.5
    origin[2]-=.016
    if abs(np.linalg.det(m[joint,:,:3]))>.00002:
        local=np.rint(np.linalg.solve(m[joint,:,:3],origin-m[joint,:,3])*8192).astype(np.int64)
    else:
        local=None
    if local is None or np.abs(local).max()>32767:
        local=verts[first[0],1:]
        joint=int(verts[first[0],0])
    # Middle of the target's body. Tall tails and wings can put the
    # half-height mark in the air (notably on the route's Rattata).
    center=41 if ident==435 else int(np.clip(round(np.median(y)*256),67,185))
    assert joint<len(m) and 0<center<256
    p=np.array([*local,8192])/8192.
    # Entry 252 is the original Wingull perch and takeoff. Battles load
    # a separate PBR rig, so only test its field sequence here.
    if not actions:assert ident==254 and n==252
    for k in ((0,idle+11,idle+26,idle+45,idle+59) if actions else (0,idle-1)):
        assert k<idle+actions
        launch=pose(k)[joint]@p
        assert np.isfinite(launch).all() and np.linalg.norm(launch)<4,(n,ident,joint,launch)
    return ident,joint,center,tuple(int(v) for v in local)


def generate():
    out=["// Generated by tools/attack_points.py from the packed IWM1 rigs."]
    total=0
    for name in BANKS:
        bank=expand_bank((ROOT/"filesystem"/(name+".bin")).read_bytes())
        magic,count,_,_,version=unpack_from(">4sHHII",bank)
        assert magic==b"IWM1" and version==4
        if name=="forms":
            lookup=unpack_from(">I",bank,8)[0]
            bits=bytearray(552//8+1)
            for species in range(1,553):
                if read_alias(bank,lookup+species*2)[0]:bits[species//8]|=1<<(species%8)
            out.append("static const uint8_t form_models[]={"+",".join(map(str,bits))+"};")
        out.append(f"static const AttackPoint {name}_points[]={{")
        for i in range(1,count+1):
            ident,joint,center,(x,y,z)=attachment(bank,i)
            out.append(f"    {{{joint},{center},{{{x},{y},{z}}}}}, // {ident}")
        out.append("};")
        total+=count
    print("Checked launch points on",total,"rigs in idle and both attacks")
    return "\n".join(out)+"\n"


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check",action="store_true")
    parser.add_argument("--show",type=int,help="Print a bank slot's idle joints")
    parser.add_argument("--bank",choices=BANKS,default=BANKS[0])
    args=parser.parse_args()
    if args.show:
        report(expand_bank((ROOT/"filesystem"/(args.bank+".bin")).read_bytes()),args.show)
    else:
        path=ROOT/"src"/"attack_points.inc"
        text=generate()
        if args.check:
            assert path.read_text()==text,"Regenerate with python tools/attack_points.py"
        else:
            with path.open("w",newline="\n") as f:
                f.write(text)
