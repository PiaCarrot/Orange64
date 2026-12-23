"""Pack each 8x8 field sector independently with the pinned SDK's LZ4 tool.

One land sector is eight CI8 pages. Only the ground palette's final RGBA16
words matter on the RDP. Aliasing *identical* entries before compression
saves almost half a megabyte without changing a single displayed texel.
"""
import os
from pathlib import Path
from struct import pack,pack_into,unpack_from
from subprocess import run
from tempfile import TemporaryDirectory
from zlib import crc32

BASE=Path(__file__).resolve().parents[1]
SIZE=16384
HEADER=12
STRIDE=8
MARGIN=128

def expand(blob):
    """Decode an RDK DCA5 LZ4 asset independently on the build host."""
    assert blob[:4]==b'DCA5' and blob[4]>>4==1
    p=5
    def varint():
        nonlocal p
        n=shift=0
        while True:
            b=blob[p]
            p+=1
            n|=(b&127)<<shift
            if b<128:return n
            shift+=7
            assert shift<=28
    compressed,original,margin=varint(),varint(),varint()
    p+=p&1
    assert original==SIZE and compressed+p==len(blob)
    assert ((margin+8+3+15)&~15)<=MARGIN
    return expand_lz4(blob[p:], original)


def expand_lz4(blob, original):
    # Also used by the rig attachment exporter for raw IWM1 blocks.
    p=0
    def length(n):
        nonlocal p
        if n==15:
            while True:
                x=blob[p]
                p+=1
                n+=x
                if x!=255:break
        return n
    out=bytearray()
    while p<len(blob):
        token=blob[p]
        p+=1
        n=length(token>>4)
        out+=blob[p:p+n]
        p+=n
        if p==len(blob):break
        distance=blob[p]+256*blob[p+1]
        p+=2
        n=length(token&15)+4
        assert 0<distance<=len(out) and len(out)+n<=original
        j=len(out)-distance
        if n<=distance:out+=out[j:j+n]
        else:out+=(out[j:]*((n+distance-1)//distance))[:n]
    assert p==len(blob) and len(out)==original
    return out

def unpack(data):
    magic,count,check=unpack_from('>4sII',data)
    assert magic==b'IWG1' and 0<count<=32*32
    previous=HEADER+STRIDE*count
    result=bytearray()
    for i in range(count):
        offset,length=unpack_from('>II',data,HEADER+STRIDE*i)
        assert offset%8==0 and 0<=offset-previous<8
        previous=offset+length
        assert 16<=length<=SIZE and previous<=len(data)
        result+=expand(data[offset:previous])
    assert previous==len(data) and crc32(result)==check
    return result

def pack_sectors(raw,palette):
    assert 0<len(raw) and len(raw)%SIZE==0
    colors=unpack_from('>256H',palette)
    lut=bytes(colors.index(word) for word in colors)
    assert all(colors[k]==colors[lut[k]] for k in range(256))
    pixels=raw.translate(lut)
    count=len(pixels)//SIZE
    archive=bytearray(pack('>4sII',b'IWG1',count,crc32(pixels))+bytes(STRIDE*count))
    inst=Path(os.getenv('N64_INST',str(BASE/'.sdk/cross/opt/libdragon')))
    with TemporaryDirectory() as temp:
        root=Path(temp)
        dest=root/'packed'
        dest.mkdir()
        names=[]
        for i in range(count):
            path=root/('%03d.bin'%i)
            names.append(path)
            path.write_bytes(pixels[i*SIZE:(i+1)*SIZE])
        run([str(inst/'bin/mkasset'),'-o',str(dest),'-c','1','-w','16',*map(str,names)],check=True)
        for i,path in enumerate(names):
            sector=(dest/path.name).read_bytes()
            archive+=bytes(-len(archive)%8)
            pack_into('>II',archive,HEADER+STRIDE*i,len(archive),len(sector))
            archive+=sector
    assert unpack(archive)==pixels
    print(f'{count} sectors. {len(pixels):,} texels verified against the RGBA16 palette.')
    print(f'Ground stream {len(raw):,} -> {len(archive):,} bytes ({100*len(archive)/len(raw):.1f}%)')
    return archive

if __name__=='__main__':
    data=pack_sectors((BASE/'build/field.raw').read_bytes(),(BASE/'art/ground.ci8').read_bytes())
    (BASE/'filesystem/field.bin').write_bytes(data)
