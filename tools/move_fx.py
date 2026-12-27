"""Build the cartridge timelines from art/moves.bin with --compact.

To refresh the reference art, first run capture_moves.rs on pokeiw.gbc
and pokeiw.sym, then provide the IslandWalker source directory. Only the
host tests draw this art. Cartridge battles use 3D geometry.
"""
import argparse
from array import array
from collections import Counter
from pathlib import Path
import re
import struct
import sys

from formats.monster_codec import lz4
from pack_ground import expand_lz4

ROOT = Path(__file__).resolve().parents[1]
COUNT = 569
CHARGE = [13, 19, 76, 91, 130, 143, 289, 338]
NAMES = [(i, 0) for i in range(1, COUNT+1)] + [(i, 1) for i in CHARGE]
STRIDE = 12
# These scripts return immediately. The move ultimately called by the
# core or the environment determines the visual in each case.
RELAY = {119, 266, 288}


def trace(path):
    src = path.read_bytes()
    axis = iter(path.with_suffix('.axis').read_bytes())
    i = 0
    while i < len(src):
        n = src[i]
        sounds = src[i+1:i+1+n]
        i += 1 + n
        state = src[i:i+40]
        n = src[i+40]
        i += 41
        assert n <= 40
        objs = [src[i+28*j:i+28*(j+1)] + bytes([next(axis)]) for j in range(n)]
        i += 28*n
        yield sounds, state, objs
    assert i == len(src) and next(axis, None) is None


def compile_move(path, sounds):
    frames = list(trace(path))
    tiles, data, offsets, repeated = {}, bytearray(), [], {}
    for group in range(0,len(frames),2):
        # One game frame per pair of original 59.73 Hz display intervals.
        # Prefer a non-empty frame at a boundary. Never drop a one-frame hit.
        pair = frames[group:group+2]
        snd = [s for fx, _, _ in pair for s in fx]
        sounds.update(snd)
        events = list(dict.fromkeys(snd))
        _, state, objs = max(pair, key=lambda x: len(x[2]))
        if len(pair)==2 and pair[1][1][0:2] != b"\0\0":
            state = pair[1][1]
        sprite, anchors = bytearray(), bytearray()
        for t in objs:
            x, y, _, flags = t[:4]
            art = t[4:20]
            if not any(art):
                continue
            colors = struct.unpack_from("<3H", t, 22)
            # Convert CGB BGR555 into N64 RGBA5551. Index 0 is transparent.
            rgba = [((v & 31) << 11) | ((v >> 5 & 31) << 6) | ((v >> 10 & 31) << 1) | 1 for v in colors]
            key = art + struct.pack(">4H", 0, *rgba)
            tile = tiles.setdefault(key, len(tiles))
            sprite.extend((x, y, flags, tile))
            # OAM X wraps at 256. Use the image of the object pivot nearest
            # the visible tile. Store one camera interpolation weight per tile.
            pivot = x + 4 + ((t[28] - x - 4 + 128) % 256 - 128)
            anchors.append(max(0, min(64, pivot - 58)))
        # Retain shake, brightness, and the five original BG effect IDs.
        # Do not replay the original LCD flashes at full contrast.
        bg = bytes(state[6:26:4])
        packet = state[:3] + bg + bytes((events[-1] if events else 0, len(anchors))) + sprite + anchors
        if packet not in repeated:
            repeated[packet] = len(data)
            data.extend(packet)
        offsets.append(repeated[packet])
    blob = bytearray(b"".join(tiles)) + struct.pack(f">{len(offsets)}H", *offsets) + data
    blob.extend(bytes(-len(blob)%16))
    assert len(blob) <= 32768 and len(tiles) < 256 and len(frames)<=650, path
    return blob, len(frames), len(tiles)


def bank(magic, clips, limit):
    """Share identical clips, preserving each move's timing and phase."""
    out = bytearray((len(NAMES)+1)*16)
    records = {}
    largest = idx = 0
    for idx,((move,variant),(clip,frames,fmt)) in enumerate(zip(NAMES,clips),1):
        assert not len(clip)%16 and 0<len(clip)<=limit
        largest = max(largest, len(clip))
        key = bytes(clip)
        if key not in records:
            block = lz4(key)
            pad = -len(block) % 16
            margin = 32 + (len(block) >> 8) + pad
            packed = len(block) + pad < len(key) and len(key) + margin <= limit
            records[key] = (len(out), len(block) if packed else 0)
            if packed:
                assert expand_lz4(block, len(key)) == key
                out.extend(block + bytes(pad))
            else:
                out.extend(key)
        start, packed_size = records[key]
        struct.pack_into(">I6H",out,idx*16,start,len(clip),frames,fmt,move,variant,0x8000|packed_size)
    assert idx==len(NAMES)
    struct.pack_into(">4sHHII",out,0,magic,COUNT,len(CHARGE),len(out),largest)
    return out


def cues(reference):
    """IWM2 -> IWM3. Keep one event per displayed pair of CGB intervals."""
    assert struct.unpack_from(">4sHHI",reference)==(b"IWM2",COUNT,len(CHARGE),len(reference))
    for idx,identity in enumerate(NAMES,1):
        off,size,frames,tiles,move,phase,tag=struct.unpack_from(">I6H",reference,16*idx)
        assert (move,phase)==identity and 0<frames<=650 and tiles<256
        assert not (off|size)&15 and off>=16*(1+len(NAMES)) and size<=32768 and tag&0x8000
        packed=tag&0x7fff
        assert packed<size and off+(packed or size)<=len(reference)
        raw=expand_lz4(reference[off:off+packed],size) if packed else reference[off:off+size]
        count=(frames+1)//2
        start=24*tiles+2*count
        assert start<=size
        cue=bytearray()
        for offset in struct.unpack_from(f">{count}H",raw,24*tiles):
            pos=start+offset
            assert pos+10<=size
            n=raw[pos+9]
            assert n<=40 and pos+10+n*5<=size
            # Keep scroll, brightness, five BG IDs, sound/cry and object count.
            # Scan the same coordinates as the original move_fx_impact. The
            # lightning arcs also need the palette-2 count, independently.
            cue.extend(raw[pos:pos+10])
            core=contact=0
            for j in range(n):
                i=pos+10+4*j
                x,y,flags,tile=raw[i:i+4]
                assert tile<tiles and raw[pos+10+4*n+j]<=64
                core += (flags & 7)==2
                contact += 105<=x<160 and 13<=y<76
            cue.extend((core,contact))
        assert len(cue)==count*STRIDE
        cue.extend(bytes(-len(cue)%16))
        yield cue,frames,0x0300|STRIDE


def compact(reference):
    return bank(b"IWM3",cues(reference),4096)


def moves(src):
    sounds = Counter()
    clips = [compile_move(src / f"{move:03}-{variant}.oam", sounds) for move,variant in NAMES]
    clip_frames = [frames for _,frames,_ in clips]
    assert all(frames>1 or move in RELAY for frames,(move,_) in zip(clip_frames,NAMES))
    out = bank(b"IWM2",clips,32768)
    text = ["// Original length in CGB video intervals. Index 0 is no action.",
            "static const uint16_t lengths[]={0,"]
    for j in range(0, len(NAMES), 16):
        text.append("    " + ",".join(map(str,clip_frames[j:j+16])) + ",")
    text.extend(["};","static const uint16_t first_turn[]={"+",".join(map(str,CHARGE))+"};",""])
    print(f"{len(NAMES)} clips ({sum(t>0 for _,_,t in clips)} use tiles), {sum(clip_frames)} original frames")
    print(f"{len(sounds)-int(255 in sounds)} sound effects, {sounds[255]} cry cues")
    return out, "\n".join(text).encode(), sorted(set(sounds)-{255,0})


def sound_names(source, selected):
    import effects
    symbols = re.findall(r"^\s*const SFX_(\w+)", (source/"constants/sfx_constants.asm").read_text(), re.M)
    existing = {id for _,id,_ in effects.SOUNDS}
    return {k:symbols[k] for k in selected if k not in existing}


def pack_sounds(folder, lookup):
    import effects
    from audio import sound_blocks
    # Use a direct index with one aligned directory line per source ID.
    sounds = {}
    for key,name in lookup.items():
        src = array('h',(folder/(name+".raw")).read_bytes())
        if sys.byteorder!="little":
            src.byteswap()
        src = src[7400:-3200]
        start = next(i for i,x in enumerate(src) if abs(x)>55)
        end = next(i for i,x in enumerate(reversed(src)) if abs(x)>55)
        src = src[max(0,start-36):len(src)-max(0,end-245)]
        values = list(effects.convert(src,44100))
        peak = max(map(abs,values))
        pcm = bytearray()
        err = 0.
        for i,v in enumerate(values):
            t = min(1., i/20, (len(values)-1-i)/330)
            signed = (v*126/peak+.6*err)*t*t*(3-2*t)
            q = round(signed)
            err = signed-q
            pcm.append(q&255)
        assert peak and pcm[0]==pcm[-1]==0, name
        sounds[key] = 34, pcm
    return sound_blocks.bank(sound_blocks.MOVES, sounds)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path,nargs="?")
    p.add_argument("--traces",type=Path,default=ROOT/"build/fx/anchored")
    p.add_argument("--sounds",type=Path,default=ROOT/"build/fx/raw")
    mode=p.add_mutually_exclusive_group()
    mode.add_argument("--prepare", action="store_true")
    mode.add_argument("--compact", action="store_true",help="use art/moves.bin without source captures")
    p.add_argument("--check", action="store_true")
    args=p.parse_args()
    products={}
    if args.compact:
        reference=(ROOT/"art/moves.bin").read_bytes()
    else:
        if not args.source:
            p.error("provide the IslandWalker source path, or use --compact")
        reference,times,wanted=moves(args.traces)
        ids=sound_names(args.source,wanted)
        products={"art/moves.bin":reference, "src/move_times.inc":times}
        if args.prepare:
            records="".join(f"EFFECT({name}, 0x{k:02x}, 34)\n" for k,name in ids.items())
            products[args.traces.parent/"sound.def"]=records.encode("ascii")
        else:
            products["filesystem/move.sfx"]=pack_sounds(args.sounds,ids)
    products["filesystem/moves.bin"]=compact(reference)
    for name,data in products.items():
        path=ROOT/name
        if args.check:
            assert path.read_bytes()==data,name
        else:
            path.write_bytes(data)
        print(name,len(data))

if __name__=="__main__":
    main()
