"""Check bounds, mapping and palette data for the IWP1 DMA menu bank."""
from struct import unpack_from


def entry(data,i):
    units,count=unpack_from('>HH',data,16+4*i)
    return 16*units,16*count


def verify(data):
    tag,n,peak,length,total=unpack_from('>4sHHII',data)
    assert tag==b'IWP1' and n==552 and length==len(data) and peak<=992
    assert entry(data,0)==(0,0)
    end=16+4*556
    seen={}
    known={419:131,484:147,485:133,486:25,487:148,488:149,489:367,493:52}
    maxsize=0
    for i in range(1,n+1):
        start,size=entry(data,i)
        if i in known:
            assert (start,size)==entry(data,known[i])
            continue
        assert start==end and 64<size<=peak
        assert start+size<=len(data)
        item=data[start:start+size]
        assert item not in seen, (i,seen.get(item))
        seen[item]=i
        end+=size
        maxsize=max(maxsize,size)
        w,h,x,y=unpack_from('>4B',item)
        assert 0<x<=min(w,26) and 0<y<=min(h,21) and w<=40 and h<=32
        c=unpack_from('>30H',item,4)
        assert all(col&1 for col in c)
        cursor=64
        for q,r in ([(w,h),(x,y)] if (x,y)!=(w,h) else [(w,h)]):
            pixels=q*r
            run=(pixels+1)//2
            assert cursor+run<=size
            used={k>>4 for k in item[cursor:cursor+run]}
            used.update(k&15 for k in item[cursor:cursor+run])
            assert len(used-{0})>1,(i,'blank icon')
            assert any(c[j-1]!=c[j+14] for j in used if j),(i,'missing shiny palette')
            if pixels&1:assert not item[cursor+run-1]&15
            cursor+=run
        assert cursor<=size<cursor+16 and not any(item[cursor:])
    assert end==len(data) and maxsize==peak and total==len(seen)==n-len(known)
    return n,total,peak
