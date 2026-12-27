"""Validate IWM1 v5 to v8 pose data using the same C reader as the cartridge."""
import argparse
from pathlib import Path
from struct import pack, unpack_from
import subprocess
import sys
import zlib

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from monster_motion import reference_bytes, _align, _info, motion_unit, motion_index, include, NAMES, DEPTH, expand_model

# Rigs, keys and CRC32 of all aligned v4 keys in directory order. See
# tests/README.md for the historical reference and the two rebaked PBR rigs.
EXPECTED={
    'monsters':(252,41391,'21c9a1ab'),
    'pbr':     (121,18969,'3c7b36c1'),
    'mega':    (29,4030,'51017434'),
    'forms':   (142,15084,'e1f36fc5'),
}
PBR_REBAKES={532:(144,12,'2d570c78'),536:(155,19,'85ca8790')}


def verify(program,source,name,ref):
    path=source/(name+'.bin')
    packed=path.read_bytes()
    head=unpack_from('>4sHHII',packed)
    assert head[0]==b'IWM1' and head[4] in (5,6,7,8)
    assert 1<=head[1]<=255 and head[3]==(1+head[1])*16
    first=head[3]+2*head[2]
    files=[program,path]
    if ref is not None:
        files.append(ref/path.name)
        original=files[-1].read_bytes()
        assert unpack_from('>4sHHII',original)==head[:-1]+(4,)
        table=head[3]
        assert original[table:table+2*head[2]]==packed[table:table+2*head[2]]
    lines=[]
    checksum=poses=0
    rebakes={}
    for i in range(1,head[1]+1):
        ident,flags,start,geom,tex=unpack_from('>HHIII',packed,16*i)
        end=unpack_from('>I',packed,16*i+20)[0] if i<head[1] else len(packed)
        assert first<=start<end<=len(packed) and not (start|end)&15
        if i==1:assert start==first
        data=packed[start:end]
        off,index,bones=motion_index(data,geom)
        n=len(index)-1
        unit=motion_unit(index)
        assert (unit==16)==(head[4]==5)
        prefix=reference_bytes(bones) if head[4]>=7 else 0
        off-=prefix
        size=prefix+_align(index[-1]*unit)
        relative=0
        # The forms and rebaked Megas have no matching historical v4
        # record. Keep an independent Python decode as well as their CRCs.
        rebaked=name=='pbr' and ident in PBR_REBAKES
        if ref is not None or name=='forms' or rebaked:
            if ref is not None:
                a,b,base,c,d=unpack_from('>HHIII',original,16*i)
                assert (a,b,c,d)==(ident,flags,geom,tex),(name,i,ident)
                last=unpack_from('>I',original,16*i+20)[0] if i<head[1] else len(original)
                old=original[base:last]
            else:
                old=expand_model(data,geom)
            offset,count,m,stride=_info(old,geom)
            assert (n,bones)==(count,m)
            if ref is not None:
                relative=base+offset
            if head[4]>=8 and ref is not None:
                from monster_mesh import convert_model
                assert convert_model(data,geom,tex,expand=True)[:offset]==old[:offset]
            else:
                assert off==offset and old[:offset]==data[:off]
            assert old[offset+count*stride:]==data[off+size:]
            keys=old[offset:offset+count*stride]
            checksum=zlib.crc32(keys,checksum)
            if rebaked and ref is None:
                rebakes[ident]=(count,m,f'{zlib.crc32(keys):08x}')
        lines.append(f'{start+off} {size} {n} {bones} {relative}\n')
        poses+=n
    proc=subprocess.run(files,input=''.join(lines),text=True,stdout=subprocess.PIPE,check=True)
    count,total,crc,depth=proc.stdout.strip().split()
    assert (int(count),int(total))==(head[1],poses) and int(depth)<=DEPTH
    if ref is not None or name=='forms':
        assert crc==f'{checksum:08x}',(name,crc,f'{checksum:08x}')
    if ref is None:
        if name=='pbr':
            assert rebakes==PBR_REBAKES,(name,rebakes,PBR_REBAKES)
        actual=(int(count),int(total),crc)
        assert actual==EXPECTED[name],(name,actual,EXPECTED[name])
    print(f'{name} | {count} rigs, {total} keys, CRC {crc}, worst seek {depth} records')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reader',type=Path,default=ROOT/'build/test_pose_stream')
    parser.add_argument('--input',type=Path,default=ROOT/'filesystem')
    parser.add_argument('--reference',type=Path)
    parser.add_argument('--names',choices=NAMES,nargs='+',default=NAMES)
    args=parser.parse_args()
    # The old key must be exactly recoverable even with coarse offset
    # units, a literal selector escape or a final payload word of zero.
    from monster_motion import _encode, _face_code, _face_words, _tight_chunk, _unpack_tight, _reindex, ANCHOR, ESCAPE
    for tag in range(ESCAPE+1):
        assert _face_code(_face_words(tag))==tag
    for value in (0,0x8000,0xffff,0x8741):
        for bones in (1,3,8,16,27,36):
            tokens=[v<<15 for v in [10]+[0,0,0,6]*3]*bones
            raw=_encode(tokens,0,pack('>3H',value,value,value))
            small=_tight_chunk(raw,bones)
            for unit in (2,4,8):
                stream=_reindex([small],[ANCHOR,0],unit,_align(12*bones+8))
                first,last=unpack_from('>HH',stream)
                assert _unpack_tight(stream[(first^ANCHOR)*unit:last*unit],bones)==raw
    assert include()==(ROOT/'src/motion_tables.inc').read_text()
    for bank in args.names:
        verify(args.reader,args.input,bank,args.reference)
