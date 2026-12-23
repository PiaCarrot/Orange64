"""Join the five northern districts and the Valencia height map in a single DMA archive."""
from pathlib import Path
from struct import pack, pack_into, unpack_from
import sys
from terrain_pages import ground_pages, COLS, ROWS
from pack_ground import pack_sectors, unpack

ROOT=Path(__file__).resolve().parents[1]
DEST=ROOT/'filesystem/shores.bin'
DISTRICTS=6
CAP=24576

def verify(blob):
    signature,n=unpack_from('>4sI',blob)
    assert signature==b'IWS1' and n==DISTRICTS
    end=16+n*16
    for i in range(n):
        meta,length,near,far=unpack_from('>4I',blob,16+i*16)
        assert meta==end and (length&15)==0 and length<=CAP and length>512
        count=max(unpack_from(f'>{COLS*ROWS}H',blob,meta+512))
        end=meta+length
        if i:
            assert near==end and far>near and far%16==0
            last,size=unpack_from('>II',blob,near+12+(count-1)*8)
            assert 0<=far-near-last-size<16
            assert len(unpack(blob[near:near+last+size]))==16384*count
            end=far+count*1024
        else:
            assert not near and not far
            assert blob[meta:end]==ground_pages((ROOT/'art/ground.ci8').read_bytes())
        print(f'District {i}: {length:5} bytes resident, {count:3} sectors, {end-meta:9,} bytes in archive')
    assert end==len(blob)

def archive():
    blob=bytearray(pack('>4sI8x',b'IWS1',DISTRICTS)+bytes(16*DISTRICTS))
    def push(data):
        at=len(blob)
        blob.extend(data)
        blob.extend(bytes(-len(blob)%16))
        return at
    for i in range(DISTRICTS):
        base=ROOT/'build/survey'/f'bank{i}'
        contents=base.with_suffix('.meta').read_bytes() if i else ground_pages((ROOT/'art/ground.ci8').read_bytes())
        meta=push(contents)
        near=far=0
        if i:
            near=push(pack_sectors(base.with_suffix('.raw').read_bytes(),contents))
            far=push(base.with_suffix('.far').read_bytes())
        pack_into('>4I',blob,16+i*16,meta,len(contents),near,far)
    verify(blob)
    DEST.write_bytes(blob)

if __name__=='__main__':
    if '--check' in sys.argv:verify(DEST.read_bytes())
    else:archive()
