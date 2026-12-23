"""Packed rigged mesh batches for the Tiny3D 70-entry vertex cache.

Each batch is an aligned header, 16-byte vertex records and triangle strips.
The high bit of a strip index restarts the winding. Signed conversions to
actual RSP DMEM addresses happen once, after loading the ROM.
"""
from collections import defaultdict
from struct import unpack_from,pack

def stripify(tris):
    """Grow oriented strips along a shared edge, preserving seam vertices."""
    edges=defaultdict(list)
    for i,(a,b,c) in enumerate(tris):
        for x,y,z in ((a,b,c),(b,c,a),(c,a,b)):
            edges[x,y].append((i,z))
    live=set(range(len(tris)))
    result=[]
    for i,(a,b,c) in enumerate(tris):
        if i not in live:continue
        best=[]
        for order in ((a,b,c),(b,c,a),(c,a,b)):
            row=list(order)
            used={i}
            while True:
                x,y=row[-2:]
                if len(row)%2:x,y=y,x
                match=next(((k,z) for k,z in edges[x,y] if k in live and k not in used),None)
                if not match:break
                k,z=match
                row.append(z)
                used.add(k)
            if len(row)>len(best):
                best=row
                visited=used
        if result:best[0]|=0x8000
        result.extend(best)
        live.difference_update(visited)
    return result

def encode(tris,points,slot):
    indices=stripify(tris)
    assert len(indices)<=18*(70-((len(points)+1)&~1))
    # A rigid batch is converted in place to Tiny3D's paired format on
    # startup. Reserve its final partner without changing strip indices.
    if len(points)%2 and len({p[3] for p in points})==1 and next(iter(points))[3]<32:
        points=list(points)
        points.append(points[-1])
    header=pack('>4H',len(points),len(tris),slot,len(indices))
    verts=b''.join(pack('>hhhHIhh',*p) for p in points)
    return header+verts+pack('>%dH'%len(indices),*indices)

def mesh_batches(blob,offset=0,stats=None):
    parts=defaultdict(list)
    while True:
        assert offset%8==0
        n,nt,slot,count=unpack_from('>4H',blob,offset)
        if not n:
            assert (nt,slot,count)==(0,0,0)
            if stats is not None:stats['end']=offset+8
            break
        assert n<=64 and count>=3 and ((count+3)&~3) <=18*(70-((n+1)&~1))
        offset+=8
        v=[unpack_from('>hhhHIhh',blob,offset+i*16) for i in range(n)]
        offset+=16*n
        row=[]
        drawn=0
        for index in unpack_from('>%dH'%count,blob,offset):
            if index&0x8000:
                assert len(row)>=3
                row=[]
                index&=0x7fff
            assert index<n
            row.append(index)
            if len(row)>=3:
                a,b,c=row[-3:]
                if len(row)%2==0:a,b=b,a
                assert len({a,b,c})==3
                parts[slot].append((v[a],v[b],v[c]))
                drawn+=1
        assert nt==drawn
        if stats is not None:
            for key,value in [('batches',1),('vertices',n),('indices',count)]:
                stats[key]=stats.get(key,0)+value
        offset=(offset+count*2+7)&~7
    return parts
