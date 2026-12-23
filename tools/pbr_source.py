"""Read local, already-unpacked Battle Revolution RVZ archive data.

This handles the specific Zstandard format and four-sector groups in the
supplied RPBE01 dump. No ISO output, executable extraction or disc keys.
The directory locates assets by name rather than assuming PAL offsets.
Compression layout: Dolphin docs/WiaAndRvz.md. Padding is never exported.
"""
from argparse import ArgumentParser
import ctypes
from functools import lru_cache
from pathlib import Path
from struct import unpack_from
import re
import sys

def unpack_zstd(raw, limit):
    try:
        from compression import zstd
    except ImportError:
        try:
            import zstandard
        except ImportError:
            lib=ctypes.CDLL("libzstd.so.1")
            size=ctypes.c_size_t
            buf=ctypes.create_string_buffer(limit)
            lib.ZSTD_decompress.argtypes=(ctypes.c_void_p,size,ctypes.c_void_p,size)
            lib.ZSTD_decompress.restype=size
            n=lib.ZSTD_decompress(buf,limit,raw,len(raw))
            if n>limit:raise ValueError("Zstandard group error")
            return buf.raw[:n]
        return zstandard.ZstdDecompressor().decompress(raw,max_output_size=limit)
    return zstd.decompress(raw)

def u32(data,i):
    return unpack_from(">I",data,i)[0]


class Disc:
    def __init__(self,filename):
        self.fp=Path(filename).open("rb")
        h=self.fp.read(0x120)
        if h[:4]!=b"RVZ\x01" or h[0x58:0x5e]!=b"RPBE01" or u32(h,0x4c)!=5 or u32(h,0x54)!=0x20000:
            raise ValueError("Expected supplied RPBE01 Zstandard RVZ")
        n,stride,table=unpack_from(">IIQ",h,0xd8)
        if n!=2 or stride!=48:raise ValueError("Unexpected partition list")
        self.fp.seek(table+stride+16)
        self.regions=list(unpack_from(">4I",self.fp.read(16)) for _ in range(2))
        n,table,compressed=unpack_from(">IQI",h,0x10c)
        if n>65536 or compressed>2**21:raise ValueError("Unexpected compression table")
        self.fp.seek(table)
        self.groups=unpack_zstd(self.fp.read(compressed),12*n)
        if len(self.groups)!=12*n:raise ValueError("Incorrect group count")
        self.files={}
        self._directory()

    @lru_cache(16)
    def block(self,index):
        at,size,packed=unpack_from(">3I",self.groups,12*index)
        n=size&0x7fffffff
        if n>0x40000:raise ValueError("Oversized group")
        if n==0:return bytes(0x1f000)
        self.fp.seek(at*4)
        data=self.fp.read(n)
        if size>>31:data=unpack_zstd(data,0x40000)
        # Skip optional per-block metadata before the literal payload.
        off=2+22*unpack_from(">H",data)[0]
        if not size>>31:off=(off+3)&~3
        if not packed:return data[off:]
        out=bytearray()
        while off<len(data):
            k=u32(data,off)
            off+=4
            if k&0x80000000:
                # The padding between files is never read as asset data.
                # Leave that interval blank, keeping byte offsets intact.
                gap=k&0x7fffffff
                if len(out)+gap>0x1f000:raise ValueError("Invalid padding run")
                out.extend(bytes(gap))
                off+=68
                continue
            if off+k>len(data) or len(out)+k>0x1f000:raise ValueError("Invalid literal run")
            out.extend(data[off:off+k])
            off+=k
        return bytes(out)

    def read(self,address,length):
        out=bytearray()
        base=self.regions[0][0]
        for start,count,idx,groups in self.regions:
            first=(start-base)*0x7c00
            end=first+count*0x7c00
            while first<=address<end and length>0:
                block,inner=divmod(address-first,0x1f000)
                if block>=groups:raise ValueError("Group index outside region")
                chunk=self.block(idx+block)
                n=min(length,len(chunk)-inner,end-address)
                if n<=0:raise ValueError("Truncated group")
                out.extend(chunk[inner:inner+n])
                address+=n
                length-=n
        if length:raise ValueError("File extends beyond data")
        return bytes(out)

    def _directory(self):
        boot=self.read(0,0x440)
        if boot[:6]!=b"RPBE01":raise ValueError("Unexpected Game ID")
        at,n=unpack_from(">II",boot,0x424)
        if n>0x1000000:raise ValueError("Oversize directory")
        fst=self.read(at*4,n*4)
        total=u32(fst,8)
        if total*12>len(fst):raise ValueError("No room for directory")
        stack=[(total,"")]
        for i in range(1,total):
            while stack[-1][0]<=i:stack.pop()
            tag,start,length=unpack_from(">III",fst,i*12)
            k=total*12+(tag&0xffffff)
            name=fst[k:fst.index(0,k)].decode('ascii')
            if not re.fullmatch(r'[a-zA-Z0-9 _\-+.()]+',name) or name in ('.','..'):
                raise ValueError(f"Unexpected filename {name!r}")
            path=stack[-1][1]+name
            if tag>>24:stack.append((length,path+"/"))
            else:self.files[path]=(start*4,length)

    def asset(self,name):
        if not name.lower().endswith('.fsys'):raise ValueError("Expected an asset archive")
        return self.read(*self.files[name])

if __name__=="__main__":
    parser=ArgumentParser(description=__doc__)
    parser.add_argument("rvz",type=Path)
    parser.add_argument("--list",default=r'\.fsys$')
    args=parser.parse_args()
    disc=Disc(args.rvz)
    for name,(offset,length) in disc.files.items():
        if re.search(args.list,name,re.I):print(name,length)
