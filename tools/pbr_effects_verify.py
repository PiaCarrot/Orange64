"""Validate a packaged PFX1 bank with the Python standard library alone.

No source files, game archives, authoring dependencies or metadata are read.
Optional --parts checks which bytes were carried over into a merged bank.
"""
from argparse import ArgumentParser
from pathlib import Path
from struct import unpack_from

STANDARD = dict(enumerate((n for n in range(1,468) if n not in (266,270,382)),1))
STANDARD[569] = 270
PROPS = {
    118:(335,32,8,4), 187:(336,16,6,4), 191:(337,32,1,4),
    268:(338,32,6,4), 569:(339,16,8,8), 319:(340,24,10,8)
}
NO_MASK = {97,104,150,266,270}  # Agility, Double Team, Splash, Nature Power, Role Play
SLOTS = 570
INDEX = 16+16*SLOTS


def verify(data: bytes) -> dict:
    """Check the N64 reader's range and layout assumptions. Raise ValueError on error."""
    if len(data)<INDEX:
        raise ValueError('Truncated move directory')
    magic, count, stride, start, end = unpack_from('>4sHHII',data)
    if (magic,count,stride)!=(b'PFX1',SLOTS,16) or end!=len(data) or end%16:
        raise ValueError('Bad PFX1 header')
    if not INDEX<=start<end or start%16:
        raise ValueError('Invalid image base')
    groups = {}
    rows = {}
    props = set()
    cursor = INDEX
    peak = 0
    for iw in range(SLOTS):
        off = 16+16*iw
        if not any(data[off:off+16]):
            continue
        pos,pbr,kind,n,cam,target,role,flags,*_ = unpack_from('>IH10B',data,off)
        if STANDARD.get(iw)!=pbr or not 1<=kind<=6 or n>6 or cam>55 or target>55:
            raise ValueError(f'Invalid move identity or cue, slot {iw}')
        if role not in (1,2,3,4,6,255) or flags & ~63:
            raise ValueError(f'Invalid motion hints, slot {iw}')
        if (not n and pos) or (n and not (INDEX<=pos<=start-16*n and pos%16==0)):
            raise ValueError(f'Bad layer range, slot {iw}')
        rows[iw] = pos,n
        span = 0
        for i in range(n):
            page,w,h,frames,style,_,_,key,_,_ = unpack_from('>HBBBB3s3sHBB',data,pos+i*16)
            if w not in (16,32) or h not in (8,16,24,32) or not 1<=frames<=30 or style>11:
                raise ValueError(f'Invalid image format, slot {iw} layer {i}')
            size = w*h*2 if style&1 else w*h//2
            a = 16*page
            b = a+size*frames
            if size>2048 or not start<=a<b<=end:
                raise ValueError(f'Invalid texture address, slot {iw} layer {i}')
            span += size
            spec = (a,b,w,h,frames,style&1)
            if groups.setdefault(key,spec)!=spec:
                raise ValueError(f'Conflicting image definitions for key {key}')
            if key>=335:
                if i or w!=32 or PROPS.get(iw)!=(key,h,frames,style):
                    raise ValueError(f'Invalid gesture, slot {iw}')
                props.add(iw)
        peak = max(peak,span)
    if peak>7680:
        raise ValueError('Layer cache overflow')
    # Records are written in source order. Helping Hand maps outside the
    # direct range, so walking the IW slots in order would flag a false gap.
    for _, (at,n) in sorted(rows.items(),key=lambda item:STANDARD[item[0]]):
        if n:
            if at!=cursor:
                raise ValueError('Gap or overlap in layer directory')
            cursor += n*16
    if cursor!=start:
        raise ValueError('Incorrect end of layer directory')
    for a,b,*_ in sorted(groups.values()):
        if a!=cursor:
            raise ValueError('Gap or overlap in image data')
        cursor = b
    if cursor!=end:
        raise ValueError('Unreferenced image data')
    if set(rows)==set(PROPS) and props==set(PROPS) and len(groups)==6:
        variant = 'props'
        missing = set()
    elif set(rows)==set(STANDARD) and (not props or props==set(PROPS)):
        variant = 'merged' if props else 'base'
        missing = NO_MASK if props else NO_MASK|{191,319}
    else:
        raise ValueError('Incomplete move or gesture coverage')
    if {iw for iw,(_,n) in rows.items() if not n}!=missing:
        raise ValueError('Incorrect fallback set')
    return dict(variant=variant,packed_bytes=end,index_bytes=start,record_count=len(rows),
                packed_moves=len(rows)-len(missing),packed_layers=(start-INDEX)//16,
                packed_groups=len(groups),packed_frames=sum(s[4] for s in groups.values()),
                max_layer_bytes=peak)


def _record(data,iw):
    pos = 16+iw*16
    ptr,pbr,kind,n = unpack_from('>IHBB',data,pos)
    layers = []
    for i in range(n):
        at = ptr+16*i
        page,w,h,length,style = unpack_from('>H4B',data,at)
        size = (w*h*2 if style&1 else w*h//2)*length
        layers.append((data[at+2:at+16], data[page*16:page*16+size]))
    return (pbr,kind,data[pos+8:pos+16]),layers


def verify_combination(merged: bytes, base: bytes, overlay: bytes):
    """Confirm all hints, tints, IDs, timings and image data survived packing."""
    if [verify(data)['variant'] for data in (merged,base,overlay)]!=['merged','base','props']:
        raise ValueError('Expected combined bank, base bank, then overlay')
    for iw in STANDARD:
        cue, layers = _record(base,iw)
        if iw in PROPS:
            p, extra = _record(overlay,iw)
            if p!=cue:
                raise ValueError(f'Changed overlay timing, slot {iw}')
            if iw==268:
                if len(layers)!=6 or unpack_from('>H',layers[-1][0],10)[0]!=26:
                    raise ValueError('Unexpected Taunt accent')
                layers.pop()
            layers = extra+layers
        if (cue,layers)!=_record(merged,iw):
            raise ValueError(f'Unexpected merge difference, slot {iw}')


def main():
    cli=ArgumentParser(description=__doc__)
    cli.add_argument('bank',type=Path)
    cli.add_argument('--parts',nargs=2,type=Path,metavar=('BASE','OVERLAY'))
    args=cli.parse_args()
    data=args.bank.read_bytes()
    if args.parts:
        verify_combination(data,*(path.read_bytes() for path in args.parts))
    print(verify(data))


if __name__=='__main__':
    main()
