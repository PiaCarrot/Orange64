"""Join the additional districts and the Valencia height map in a single DMA archive."""
from pathlib import Path
from struct import pack, pack_into, unpack_from
import argparse
if __package__:
    from .world.field_regions import REGIONS
    from .terrain_pages import ground_pages, COLS, ROWS, START, WORDS
    from .pack_ground import pack_sectors, repack_near, unpack, HEADER, STRIDE, SHORE, SIZE
    from .far_ground import pack_far, unpack_far, table_size
    from .map_editor.shore_archive import directory, signature, survey_ids, FAR_PACKED
else:
    from world.field_regions import REGIONS
    from terrain_pages import ground_pages, COLS, ROWS, START, WORDS
    from pack_ground import pack_sectors, repack_near, unpack, HEADER, STRIDE, SHORE, SIZE
    from far_ground import pack_far, unpack_far, table_size
    from map_editor.shore_archive import directory, signature, survey_ids, FAR_PACKED

ROOT=Path(__file__).resolve().parents[1]
DEST=ROOT/'filesystem/shores.bin'
DISTRICTS=len(survey_ids(REGIONS))
CAP=24576

def _sector_count(meta, compressed):
    # A short index can otherwise borrow bytes from the next bank. Check
    # both directories against the actual extent of this bank's metadata.
    start=START+2*WORDS
    if not start<len(meta)<=CAP or len(meta)%16:
        raise ValueError('Invalid terrain metadata size')
    pages=unpack_from(f'>{COLS*ROWS}H',meta,512)
    count=max(pages)
    if not 1<=count<=len(pages) or sorted(p for p in pages if p)!=list(range(1,count+1)):
        raise ValueError('Incomplete terrain sector index')
    size=len(meta)-start-(table_size(count) if compressed else 0)
    heights=unpack_from(f'>{WORDS}H',meta,START)
    if size<=0 or size%64 or set(heights)!=set(range(0,size//4,16)):
        raise ValueError('Incomplete terrain height blocks')
    return count

def distant_pages(blob, i):
    """Obtain the original CI8 texels for Fly and other offline views."""
    entries,flags=directory(blob)
    if not 0<i<len(entries):
        raise ValueError(f'Missing distant terrain for district {i}')
    meta,length,near,far=entries[i]
    count=_sector_count(blob[meta:meta+length],flags&(1<<i))
    limit=entries[i+1][0] if i+1<len(entries) else len(blob)
    if flags&(1<<i):
        raw,end=unpack_far(blob,near,far,count)
    else:
        end=far+count*1024
        raw=blob[far:end]
    if end!=limit:
        raise ValueError(f'Incomplete distant terrain for district {i}')
    return raw

def verify(blob, *, check_home=True, districts=None):
    if not __debug__:
        raise ValueError('Terrain codecs need Python assertions enabled')
    entries,flags=directory(blob)
    n=len(entries)
    if n!=(DISTRICTS if districts is None else districts):
        raise ValueError(f'Unexpected terrain district count: {n}')
    for i,(meta,length,near,far) in enumerate(entries):
        count=_sector_count(blob[meta:meta+length],flags&(1<<i))
        end=meta+length
        if i:
            assert near==end and near+HEADER+count*STRIDE<far<=len(blob) and far%16==0
            last,size=unpack_from('>II',blob,near+HEADER+(count-1)*STRIDE)
            assert 0<=far-near-last-size<16
            assert not any(blob[near+last+size:far])
            assert len(unpack(blob[near:near+last+size],SHORE))==SIZE*count
            if flags&(1<<i):
                _,end=unpack_far(blob,near,far,count)
            else:
                end=far+count*1024
        else:
            assert not near and not far
            if check_home:
                assert blob[meta:end]==ground_pages((ROOT/'art/ground.ci8').read_bytes())
        assert end==(entries[i+1][0] if i+1<n else len(blob))
        print(f'District {i}: {length:5} bytes resident, {count:3} sectors, {end-meta:9,} bytes in archive')
    # Route 54 and Mandarin North draw in the same pass with a shared TLUT.
    if n>=8:
        west,east=entries[6][0],entries[7][0]
        assert blob[west:west+512]==blob[east:east+512], 'Mandarin approach palettes differ'

def archive(replace=None, *, survey=ROOT/'build/survey', dest=DEST, compact=False, compact_near=False,
            append_from=None):
    # A lighting or height edit to a single island shouldn't require the
    # original art workspaces for every other bank. Copy their packed bytes
    # intact, rebasing only the three absolute offsets in the directory.
    magic=signature(DISTRICTS)
    if append_from is not None and (replace is None or not 1<=append_from<DISTRICTS):
        raise ValueError('--append-from needs --replace and a smaller original district count')
    if compact or compact_near:
        if compact and compact_near or replace is not None:
            raise ValueError('Select only one repacking mode')
        replace=()
    if replace is None and dest.is_file() and dest.stat().st_size:
        # A full rebake may target a fresh file or the current layout.
        # It must not silently shrink or grow an existing directory.
        verify(dest.read_bytes(),check_home=False)
    if replace is not None:
        replace=tuple(replace)
        if len(set(replace))!=len(replace) or any(i not in range(DISTRICTS) for i in replace):
            raise ValueError('Invalid or duplicate district IDs')
        original=dest.read_bytes()
        entries,old_flags=directory(original)
        previous=len(entries)
        # Never infer an expansion from a short or stale archive.
        if previous!=(DISTRICTS if append_from is None else append_from):
            raise ValueError(f'Unexpected original district count: {previous}')
        if not set(range(previous,DISTRICTS))<=set(replace):
            raise ValueError('Supply all new district banks')
        # When rebaking Valencia, ground.ci8 already contains the NEW
        # grid. Check its exact bytes against the completed archive below.
        verify(original,check_home=0 not in replace,districts=previous)
    blob=bytearray(pack('>4sI8x',magic,DISTRICTS)+bytes(16*DISTRICTS))
    def push(data):
        at=len(blob)
        blob.extend(data)
        blob.extend(bytes(-len(blob)%16))
        return at
    flags=0
    for i in range(DISTRICTS):
        if replace is not None and i not in replace:
            start,length,a,b=entries[i]
            end=entries[i+1][0] if i+1<previous else len(original)
            if compact_near and i:
                flags|=old_flags&(1<<i)
                meta=push(original[start:a])
                near=push(repack_near(original[a:b]))
                far=push(original[b:end])
                pack_into('>4I',blob,16+i*16,meta,length,near,far)
                print(f'District {i}: {b-a:,} -> {far-near:,} close-up bytes')
                continue
            if not compact or not i:
                flags|=old_flags&(1<<i)
                base=push(original[start:end])
                delta=base-start
                pack_into('>4I',blob,16+i*16,base,length,a+delta if a else 0,b+delta if b else 0)
                continue
            contents=original[start:a]
            packed=original[a:b]
            if old_flags&(1<<i):
                distant=distant_pages(original,i)
                # Replace the offset table at the end of this district's
                # height map instead of appending a second one.
                contents=contents[:-table_size(len(distant)//1024)]
            else:
                distant=original[b:end]
        elif not i:
            contents=ground_pages((ROOT/'art/ground.ci8').read_bytes())
        else:
            base=survey/f'bank{i}'
            contents=base.with_suffix('.meta').read_bytes()
            count=_sector_count(contents,False)
            raw=base.with_suffix('.raw').read_bytes()
            distant=base.with_suffix('.far').read_bytes()
            if len(raw)!=SIZE*count or len(distant)!=1024*count:
                raise ValueError(f'Incomplete terrain pages for district {i}')
            packed=pack_sectors(raw,contents,SHORE)
        if i:
            toc,distant=pack_far(distant,CAP-len(contents))
            if toc:
                flags|=1<<i
                contents+=toc
        meta=push(contents)
        near=push(packed) if i else 0
        far=push(distant) if i else 0
        pack_into('>4I',blob,16+i*16,meta,len(contents),near,far)
    if magic==b'IWS1':
        pack_into('>I',blob,8,flags)
    else:
        # Tag only after copying and rebasing all bank offsets. Existing
        # payload bytes stay identical across the 32 -> 33 transition.
        for i in range(1,DISTRICTS):
            if flags&(1<<i):
                at=16*(i+1)+12
                far,=unpack_from('>I',blob,at)
                pack_into('>I',blob,at,far|FAR_PACKED)
    verify(blob)
    dest.write_bytes(blob)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--survey',type=Path,default=ROOT/'build/survey')
    parser.add_argument('--output',type=Path,default=DEST)
    parser.add_argument('--append-from',type=int,metavar='COUNT',
                        help='with --replace, grow a verified COUNT-district archive using all new banks')
    mode=parser.add_mutually_exclusive_group()
    mode.add_argument('--check',action='store_true')
    mode.add_argument('--compact',action='store_true',
                      help='losslessly pack existing distant pages, preserving all near data and maps')
    mode.add_argument('--compact-near',action='store_true',
                      help='repack IWG2 sectors using color transitions, preserving all distant pages and maps')
    mode.add_argument('--replace',type=int,nargs='+',choices=range(DISTRICTS),
                      help='repack only these baked banks, keeping the other banks byte-identical')
    args=parser.parse_args()
    if args.append_from is not None and not args.replace:
        parser.error('--append-from requires --replace')
    if args.check:verify(args.output.read_bytes())
    else:archive(args.replace,survey=args.survey,dest=args.output,compact=args.compact,
                 compact_near=args.compact_near,append_from=args.append_from)
