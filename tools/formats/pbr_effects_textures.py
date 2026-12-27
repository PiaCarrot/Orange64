"""Decode PBR particle-linked texture sequences and pack N64 intensity layers."""
from __future__ import annotations

from collections import Counter, defaultdict
from dataclasses import dataclass
from struct import pack, pack_into, unpack_from

import numpy as np
from PIL import Image, ImageChops

from pbr_source import u32
from creatures.pbr_textures import decode_texture

NODE_SIZE = (344, 92, 100, 56, 128)
FRAME_BUDGET = 256 * 1024
FAMILIES = ('none', 'phased', 'contact', 'cast', 'press', 'aerial', 'toss')
STAGES = ('other', 'launch', 'hit')


def texture(raw, at, end):
    """Particle GStexture omits the SDR mipmap size. Supply a bounded copy."""
    w, h, bits, fmt = unpack_from('>HHB3xI', raw, at)
    offset = u32(raw, at+40)
    size = w*h*bits//8
    if not (0 < w <= 1024 and 0 < h <= 1024 and bits in (4,8,16,32)
            and offset >= 128 and at+offset+size <= end):
        raise ValueError(f'Truncated texture at {at:x}')
    tex = bytearray(raw[at:at+offset+size])
    pack_into('>I', tex, 76, size)
    im = decode_texture(tex, 0)
    if fmt in (0x40,0x42):
        return im.getchannel('R')
    if fmt in (0x41,0x43):
        return ImageChops.multiply(im.getchannel('R'), im.getchannel('A'))
    return im


def rgb_track(raw, at, limit):
    """Read the RGB key values and normalized key times. Ignore padding."""
    if not 0 < at < limit:
        return []
    keys = raw[at]
    if not 2 <= keys <= 32 or at+12+8*keys > limit:
        raise ValueError(f'Invalid color keys at {at:x}')
    positions = unpack_from(f'>{keys}f', raw, at+12+4*keys)
    return [[round(time,5), raw[at+12+i*4:at+15+i*4].hex()]
            for i,time in enumerate(positions)]


def particles(raw, move, part, side, sink):
    if raw[:8] != b'\x01\xf0V\xda\x00\x03\x00\x09':
        raise ValueError('Unrecognized particle header')
    nodes, nres = unpack_from('>HH', raw, 8)
    records = [unpack_from('>3I', raw, 16+i*12) for i in range(nres)]
    start = 16+nres*12
    end = records[0][2] if records else len(raw)
    offsets = [unpack_from('>HHIII', raw, start+16*i) for i in range(nodes)]
    resources = {tag>>24: k for tag,k,at in records}
    if len(resources) != nres:
        raise ValueError('Repeated particle slot')
    links = defaultdict(list)
    for i, (node, _, kind, pos, _) in enumerate(offsets):
        if i != node or kind >= len(NODE_SIZE) or pos < start+16*nodes:
            raise ValueError('Invalid particle node')
        after = pos+NODE_SIZE[kind]
        if after > end or i+1 < nodes and after != offsets[i+1][3]:
            raise ValueError('Invalid particle node size')
        if kind not in (1,3):
            continue
        # Billboard and ribbon records store the texture slot in different
        # fields. The first RGB curve is always present on these records.
        slot = u32(raw, pos+(84 if kind==1 else 28))
        if slot not in resources:
            raise ValueError('Invalid particle resource reference')
        base = pos+(64 if kind==1 else 8)
        color = rgb_track(raw, u32(raw, base), end)
        accent = rgb_track(raw, u32(raw, base+4), end)
        links[slot].append([node, kind, color, accent])

    result = []
    for j,(tag, mode, off) in enumerate(records):
        slot = tag>>24
        limit = records[j+1][2] if j+1<nres else len(raw)
        if not 0 < off < limit <= len(raw):
            raise ValueError('Invalid resource offset')
        row = dict(slot=slot, mode=mode, links=links[slot])
        if mode in (0,2):
            frames = [off]
            if mode == 2:
                count = u32(raw, off)
                if not 1 <= count <= 120:
                    raise ValueError('Invalid particle sequence')
                frames = [off+u32(raw,off+4+4*f) for f in range(count)]
            images = [texture(raw, p, q) for p,q in zip(frames, frames[1:]+[limit])]
            key = sink.add(images, move, part, side, slot, links[slot])
            row.update(image=key, width=images[0].width, height=images[0].height, frames=len(images))
        elif mode == 1 and raw[off:off+4] == b'\x01\0\0\x04':
            row['kind'] = 'sdr'
        elif mode == 3 and raw[off:off+4] == b'rp\0\0':
            row['kind'] = 'rp'
        else:
            raise ValueError(f'Unknown particle resource type {mode}')
        result.append(row)
    return dict(nodes=nodes, pages=result)


@dataclass(frozen=True)
class Layer:
    key: int
    part: int
    slot: int
    side: str
    ribbon: bool
    color: bytes
    final: bytes


class Library:
    def __init__(self):
        self.frames = []
        self.unique = {}
        self.keys = {}
        self.moves = defaultdict(list)
        self.pages = []
        self.refs = Counter()
        self.stats = Counter()

    def add(self, images, move, part, side, slot, links):
        group = 'move' if move else 'common'
        self.stats[group+'_textures'] += len(images)
        self.stats[group+'_sequences'] += int(len(images)>1)
        ids = []
        for image in images:
            ident = (image.mode, image.size, image.tobytes())
            index = self.unique.get(ident)
            if index is None:
                index = self.unique[ident] = len(self.frames)
                self.frames.append(image)
            ids.append(index)
        ident = tuple(ids)
        if ident not in self.keys:
            self.keys[ident] = len(self.pages)
            self.pages.append(ident)
        key = self.keys[ident]
        if move:
            self.link(key,move,part,side,slot,links)
        return key

    def link(self,key,move,part,side,slot,links):
        # Shadows often use a second copy of the same light mask. Prefer
        # the brighter colored track on that actual node for the N64 layer.
        choices = [(bytes.fromhex(track[0][1]), bytes.fromhex(track[-1][1]), kind==3)
                   for _,kind,track,_ in links if track]
        if choices:
            color, final, ribbon = max(choices,key=lambda p: max(p[0])+max(p[1]))
            self.moves[move].append(Layer(key,part,slot,side,ribbon,color,final))
            self.refs[key] += 1

    def statistics(self):
        return dict(self.stats, distinct_images=len(self.frames), distinct_groups=len(self.pages),
                    linked_moves=len(self.moves), linked_groups=len(self.refs))

# IDs refer to first occurrence of an exact source image or sequence
# in ascending move, archive entry and slot order. The table prioritizes
# recognizable silhouettes over the many generic halos and light spots.
PRIORITY = {
    1:(2,0), 7:(11,23,22), 8:(29,28), 9:(30,31), 10:(39,2), 14:(48,47),
    19:(51,19), 22:(30,56), 33:(72,70,53), 44:(85,27),
    52:(11,104,23,22), 53:(11,23,105,22), 55:(109,108,85,25,110),
    56:(111,109,110,85), 57:(117,109,116), 58:(29,119,118,120,122),
    63:(48,137,101,114,139,141), 75:(151,154,152), 76:(11,157,124,156,158),
    84:(30,31,166,168), 85:(30,31,166,168,36), 87:(30,31,168),
    88:(54,53), 89:(171,170), 92:(103,173,76), 94:(156,175,174),
    98:(10,35), 126:(191,23,190,192), 145:(80,25), 196:(84,65),
    247:(242,163,159,95), 250:(45,109,25), 307:(11,23,191), 337:(104,242,51),
    344:(30,31,168), 352:(85,280,212,25), 394:(11,51,192),
    396:(11,23,159,216,39), 407:(54,158), 434:(286,215,59),
    459:(232,56,156,147), 467:(157,158,232),
}


def pick(move, sink):
    """Represent both ends of split attacks, then fill with distinctive art."""
    n = move['move']
    wanted = PRIORITY.get(n, ())
    def score(layer):
        k = layer.key
        value = 100 - wanted.index(k) if k in wanted else 0
        sequence = len(sink.pages[k]) > 1
        # First choose a characteristic motif. Preserve its brightest copy.
        # Rare texture groups usually convey the individual move's identity.
        return (value, sequence, -sink.refs[k], max(layer.color),
                max(layer.final), -layer.part, -layer.slot)
    pool = sorted(sink.moves.get(n, ()), key=score, reverse=True)
    selected = []
    used = set()
    for side in ('launch','hit',None):
        for layer in pool:
            if layer.key in used or side and layer.side != side:
                continue
            selected.append(layer)
            used.add(layer.key)
            if len(selected) == 6:
                return selected
            if side:
                break
    return selected


def dimensions(image, size):
    # Two texel widths with 8-byte aligned I4 rows, both efficient to DMA.
    w,h = image.size
    if w < h:
        return (16, size)
    return (size, max(8, min(size, round(size*h/w/8)*8)))


def bytes_per_frame(w,h,rgba):
    return w*h*2 if rgba else w*h//2


def encode(image, size):
    w,h = dimensions(image, size)
    pic = image.resize((w,h),Image.Resampling.LANCZOS)
    if image.mode == 'RGBA':
        pixels = np.asarray(pic,dtype=np.uint16)
        r,g,b,a = pixels.transpose(2,0,1)
        valid = (a >= 128) & (pixels[:,:,:3].max(axis=2) >= 13)
        return ((r>>3)<<11 | (g>>3)<<6 | (b>>3)<<1 | valid).astype('>u2').tobytes()
    # Retain fine, bright streaks when a 256-wide flash becomes a 32px
    # strip. The color and alpha are supplied separately by the renderer.
    raw = np.asarray(pic,dtype=np.uint16)
    if image.width > w*2:
        hi = np.asarray(image.resize((w*2,h*2),Image.Resampling.LANCZOS),dtype=np.uint16)
        raw = (raw*3+hi.reshape(h,2,w,2).max(axis=(1,3))+2)//4
    packed = ((raw.reshape(-1)*15+127)//255).astype(np.uint8)
    return (packed[::2]*16+packed[1::2]).tobytes()


def select_sizes(sink, refs, space):
    # Keep every original flipbook frame. A highly reused halo or a hero
    # motif gets its 32px version before infrequently used decoration.
    priority = {k for seq in PRIORITY.values() for k in seq}
    def cost(k, size):
        first = sink.frames[sink.pages[k][0]]
        return len(sink.pages[k])*bytes_per_frame(*dimensions(first,size),first.mode=='RGBA')
    def score(k):
        return (int(k in priority), refs[k], -len(sink.pages[k]), -k)
    sizes = {k:16 for k in refs}
    space -= sum(cost(k,16) for k in sizes)
    if space < 0:
        raise ValueError('Even minimum-size particle frames exceed the cartridge target')
    for k in sorted(sizes, key=score, reverse=True):
        more = cost(k,32)-cost(k,16)
        if more <= space and max(sink.frames[sink.pages[k][0]].size) > 16:
            sizes[k] = 32
            space -= more
    return sizes


def frame(time):
    return 255 if time is None or time<0 or time>254/30 else round(time*30)


def cue_times(m):
    if 'seconds' in m:
        return [frame(t) for t in m['seconds']]
    return [frame(m.get('prepare_seconds')),255,255,frame(m.get('wait_seconds'))]


def local_times(m, layer):
    resource = m['resources'][layer.part]['code']
    slots = {index for index, code in m['slots'] if code == resource}
    times = {}
    for thread, timeline in m['threads'].items():
        if ('dmg' in thread) != (layer.side == 'hit'):
            continue
        for _, op, slot, at in timeline:
            if slot in slots and op not in times:
                times[op] = frame(at)
    return times.get('play',255), times.get('stop',255)


def preferred(cameras):
    # Prefer the single-target branch for the compact hint. The report
    # contains every selected function, including the doubles alternatives.
    return next((c for c in cameras if 'double' not in c and 'split' not in c),
                cameras[0] if cameras else '')


def pack_bank(moves, sink, slots):
    camera_names = ['']+sorted({c for m in moves for k in
                                ('attack_cameras','damage_cameras') for c in m[k]})
    choices = {m['move']:pick(m,sink) for m in moves if m['island']}
    refs = Counter(l.key for layers in choices.values() for l in layers)
    start = 16 + slots*16
    pages = start+16*sum(refs.values())
    dest = bytearray(pages)
    sizes = select_sizes(sink,refs,FRAME_BUDGET-pages)
    offsets = {}
    for key in sorted(sizes):
        group = sink.pages[key]
        size = sizes[key]
        first = sink.frames[group[0]]
        w,h = dimensions(first,size)
        rgb = int(first.mode=='RGBA')
        offsets[key] = len(dest)//16,w,h,len(group),rgb
        for i in group:
            # One fragment sequence alternates 32px and 64px source
            # images. Its packed frame dimensions must be identical.
            if dimensions(sink.frames[i],size) != (w,h) or sink.frames[i].mode != first.mode:
                raise ValueError('Inconsistent texture sequence')
            raw = encode(sink.frames[i], size)
            if len(raw) != bytes_per_frame(w,h,rgb) or len(raw)%16:
                raise ValueError('Misaligned texture')
            dest.extend(raw)
    pack_into('>4sHHII',dest,0,b'PFX1',slots,16,pages,len(dest))
    for m in moves:
        if not m['island']:
            continue
        n = m['move']
        atk = camera_names.index(preferred(m['attack_cameras']))
        dmg = camera_names.index(preferred(m['damage_cameras']))
        layers = choices[n]
        pack_into('>IH10B',dest,16+16*m['island'],start if layers else 0,n,
                  FAMILIES.index(m['family']),len(layers),atk,dmg,m['role'],m['flags'],*cue_times(m))
        m['selected'] = []
        for layer in layers:
            offset,w,h,frames,rgba = offsets[layer.key]
            style = rgba | (int(layer.ribbon)<<1) | (STAGES.index(layer.side)<<2)
            pack_into('>HBBBB3s3sHBB',dest,start,offset,w,h,frames,style,
                      layer.color,layer.final,layer.key,*local_times(m, layer))
            m['selected'].append([layer.part,layer.slot,layer.key])
            start += 16
    assert start==pages and len(dest)<=FRAME_BUDGET
    return bytes(dest), dict(camera_names=camera_names, packed_bytes=len(dest),
                             index_bytes=pages, packed_moves=sum(bool(x) for x in choices.values()),
                             packed_groups=len(refs), packed_frames=sum(len(sink.pages[k]) for k in refs),
                             packed_layers=sum(refs.values()), large_groups=sum(x==32 for x in sizes.values()))


def verify_bank(bank, moves, *, limit=FRAME_BUDGET):
    magic,slots,stride,pages,size = unpack_from('>4sHHII',bank)
    if magic != b'PFX1' or size != len(bank) or size > limit or stride != 16:
        raise ValueError('Bad effect bank header')
    by_id = {m['island']:m for m in moves if m['island']}
    ranges = set()
    next_record = 16+stride*slots
    for m in moves:
        if not m['island']:
            continue
        pos = 16+stride*m['island']
        at,n,family,count,atk,dmg,role,flags,*times = unpack_from('>IH10B', bank,pos)
        assert n==m['move'] and FAMILIES[family]==m['family'] and times==cue_times(m)
        assert role==m['role'] and flags==m['flags'] and count==len(m['selected'])<=6
        assert at==(next_record if count else 0)
        next_record += count*16
        for j,(part,slot,key) in enumerate(m['selected']):
            offset,w,h,frames,style,_,_,ident,t0,t1 = unpack_from('>HBBBB3s3sHBB',bank,at+j*16)
            assert key==ident and any(p['image']==key for p in m['resources'][part]['pages']
                                      if p['slot']==slot)
            span = bytes_per_frame(w,h,style&1)
            assert w in (16,32) and h in (8,16,24,32) and span%16==0 and span<=2048
            offset *= 16
            assert frames and pages<=offset and offset+frames*span<=len(bank)
            ranges.add((offset,offset+frames*span))
    assert next_record==pages
    for i in range(slots):
        if i not in by_id:
            assert not any(bank[16+i*16:32+i*16])
    for lo,hi in sorted(ranges):
        assert lo==next_record
        next_record=hi
    assert next_record==len(bank)
