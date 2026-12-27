"""Lossless cartridge packing for IslandWalker64 monster banks.

Inputs are reusable v3 build caches. The packed file keeps the same slot
sizes, 16-byte model header, skinning data and random-access pose stream.
The libdragon decoder expands each mesh into its own loan at load time.
Each texture and alternate expression can be read independently.
"""
from collections import defaultdict
from struct import pack, pack_into, unpack_from
from .monster_compact import MAX_RIGS


def lz4(raw):
    """Write an independent LZ4 block with a bounded match search."""
    n=len(raw)
    assert n<=65535
    data=bytearray()
    recent={}
    def extend(x):
        if x>=15:
            q,r=divmod(x-15,255)
            data.extend(b'\xff'*q)
            data.append(r)
    begin=p=0
    while p<=n-12:
        key=raw[p:p+4]
        history=recent.setdefault(key,[])
        best=3
        best_offset=0
        limit=n-5-p
        for idx in reversed(history[-10:]):
            if raw[idx+best]!=raw[p+best]:continue
            k=4
            while k+8<=limit and raw[p+k:p+k+8]==raw[idx+k:idx+k+8]:
                k+=8
            while k<limit and raw[p+k]==raw[idx+k]:k+=1
            if k>best:
                best=k
                best_offset=p-idx
                if k>=64 or k==limit:break
        history.append(p)
        if best==3:
            p+=1
            continue
        literals=p-begin
        data.append((min(15,literals)<<4)|min(15,best-4))
        extend(literals)
        data+=raw[begin:p]
        data+=pack('<H',best_offset)
        extend(best-4)
        end=p+best
        for i in range(max(p+1,end-30),end):
            recent.setdefault(raw[i:i+4],[]).append(i)
        begin=p=end
    size=n-begin
    data.append(min(15,size)<<4)
    extend(size)
    data+=raw[begin:]
    return bytes(data)


def _pad(data):
    return data+bytes((-len(data))%16)


def _expand(raw,mode,n):
    if not mode:
        return raw[:n]
    assert (mode&32767)==len(raw)
    size=n//(4 if mode&32768 else 2)
    code=raw[-size:]
    indices=[x for a in code for x in (a>>4,a&15)] if mode&32768 else code
    return b''.join(raw[2*i:2*i+2] for i in indices)


def _batch(body, start):
    """Pair vertices by joint exactly as required by Tiny3D's RSP loads."""
    vertices, _, _, count=unpack_from('>4H',body,start)
    assert 0<vertices<=54 and 0<count<=288
    end=start+8+16*vertices
    groups=defaultdict(list)
    for i in range(vertices):
        x,y,z,j,nx,ny,nz,_,u,v=unpack_from('>3hH4b2h',body,start+8+16*i)
        # Match the existing signed 5/6/5 normal conversion.
        rx=min(15,(nx+4)>>3)&31
        ry=min(31,(ny+2)>>2)&63
        rz=min(15,(nz+4)>>3)&31
        normal=(rx<<11)|(ry<<5)|rz
        assert j<body[4]
        groups[j].append((i,pack('>3hH',x,y,z,normal),pack('>2h',u,v)))
    data=bytearray()
    order=[]
    single=[]
    for joint,rows in sorted(groups.items()):
        n=len(rows)&~1
        # The old alpha bytes carry joint and run length. Both stay above
        # the alpha threshold used by the solid-color draw path.
        tags=pack('>II',0xffffffa0+joint,0xffffffa0+n)
        for a,b in zip(rows[:n:2],rows[1:n:2]):
            order.extend((a[0],b[0]))
            data+=a[1]+b[1]+tags+a[2]+b[2]
        if len(rows)>n:
            i,coord,uv=rows[-1]
            single.append((i,coord+bytes([0,0,0,joint])+uv))
    pack_into('>H',body,start+2,len(order))
    for i,record in sorted(single):
        order.append(i)
        data+=record
    assert len(data)==vertices*16 and sorted(order)==list(range(vertices))
    body[start+8:end]=data
    remap={idx:i for i,idx in enumerate(order)}
    strip=unpack_from(f'>{count}H',body,end)
    pack_into(f'>{count}H',body,end,*(remap[v&32767]|(v&32768) for v in strip))
    return (end+count*2+7)&~7


def _model(blob, colors, geometry, texbytes, compact):
    body=bytearray(blob[:geometry])
    _,_,bones,materials,_,_,at,fire=unpack_from('>HH4BII',body)
    assert len(body)==geometry and 32<=geometry<=37152-texbytes and fire<65536
    while unpack_from('>H',body,at)[0]:
        at=_batch(body,at)
    timing=16*(1+materials)
    motion_at,expression_at,poses=unpack_from('>IIH',body,timing)
    stride=(materials*8+15)&~15
    pages=bytearray(stride*colors)
    index={}

    def add(raw, packed=None):
        if raw not in index:
            # libdragon may copy eight bytes past the end of a block.
            # Store the final eight bytes as literals outside the block
            # so the decoder only writes inside this texture allocation.
            block=lz4(raw[:-8])+raw[-8:]
            data,mode=packed if packed and packed[1] else compact(raw)
            if len(block)<=2176 and len(_pad(block))<=len(data) and len(_pad(block))<len(raw):
                data,mode=_pad(block),len(block)|0x4000
            assert len(data)%16==0
            index[raw]=((geometry+len(pages))//16,mode)
            pages.extend(data)
        return index[raw]

    sizes={}
    for k in range(materials):
        w,h,_,closed,_,channel,_=unpack_from('>HHIIHBB',body,16+16*k)
        size=w*h*2
        assert size%16==0
        if channel:
            assert channel-1 not in sizes
            sizes[channel-1]=size
        for i in range(colors):
            for blink in range(1+bool(closed)):
                p=stride*i+8*k+4*blink
                src,mode=unpack_from('>HH',blob,geometry+p)
                data=blob[src*16:src*16+((mode&32767) if mode else size)]
                raw=_expand(data,mode,size)
                assert len(raw)==size
                pack_into('>HH',pages,p,*add(raw,(data,mode)))

    # Keep the original selector meanings for default and blink. Each
    # other selector now points to a row of up to four (page, mode) pairs
    # per PI read. Variants only carry unique pages, even across scripts.
    motion=bytearray(blob[motion_at:expression_at])
    original=blob[expression_at:]
    atlas=bytearray(32) if sizes else bytearray()
    lookup={}
    step=(12*bones+23)&~15
    assert len(motion)==step*poses
    for i in range(poses):
        pointer=step*i+12*bones
        for channel in range(3):
            loc=pointer+2*channel
            sel=unpack_from('>H',motion,loc)[0]
            if sel<2:
                continue
            if sel not in lookup:
                count=colors if sel&0x8000 else 1
                start=(sel&0x7fff)*16
                size=sizes[channel]
                directory=bytearray()
                for j in range(count):
                    data=original[start+size*j:start+size*(j+1)]
                    assert len(data)==size
                    directory+=pack('>HH',*add(data))
                lookup[sel]=(len(atlas)//16)|(sel&0x8000)
                atlas.extend(_pad(directory))
            pack_into('>H',motion,loc,lookup[sel])
    pack_into('>II',body,timing,geometry+len(pages),geometry+len(pages)+len(motion))

    # The header stays readable without decompression. The upper half
    # of the flame offset carries compressed length, with zero meaning
    # verbatim geometry. Page and motion offsets always assume expansion.
    block=lz4(bytes(body[16:]))
    padding=(-len(block))%16
    if len(_pad(block))<geometry-16 and texbytes>=32+(len(block)>>8)+padding:
        pack_into('>I',body,12,fire|(len(block)<<16))
        body=body[:16]+_pad(block)
    return body+pages+motion+atlas


def pack_bank(raw, compact):
    magic,count,_,_,version=unpack_from('>4sHHII',raw)
    assert magic==b'IWM1' and version==3 and 1<=count<=MAX_RIGS
    first=unpack_from('>I',raw,20)[0]
    packed=bytearray(raw[:first])
    pack_into('>I',packed,12,4)
    for j in range(1,count+1):
        _,colors,start,geometry,texbytes=unpack_from('>HHIII',raw,16*j)
        end=unpack_from('>I',raw,16*j+20)[0] if j<count else len(raw)
        model=_model(bytes(raw[start:end]),colors,geometry,texbytes,compact)
        assert len(model)%16==0
        pack_into('>I',packed,16*j+4,len(packed))
        packed.extend(model)
    return packed
