"""Capture moves on the playable cartridge via the public practice controls.

Use from the project root, with the same N64_INST, IW_CORE_DIR and ELF as
the build. Reads the selected ID, actor, and animation clock to catch lost
D-pad inputs. No game state is written. Press A to replay once per clip.
"""
import argparse
import ctypes as ct
import os
from pathlib import Path
import re
import struct
import subprocess as sp
import sys
from record import n64, save_picture

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from qa_temp import scratch, scratch_env


class Film:
    """Read-only offsets for the current cartridge, including its ABI padding."""
    members = {'move':'practice.demo_move','menu':'practice.menu',
        'page':'practice.screen','actor':'practice.actor','target':'practice.target',
        'reverse':'practice.reverse','time':'duel.elapsed','duration':'duel.duration',
        'offset':'duel.fx_offset','id':'duel.fx.move','length':'duel.fx.seconds',
        'kind':'duel.battle.event.kind','charge':'duel.fx.charge','strike':'duel.fx.strike',
        'show':'duel.showcase','serial':'duel.serial','seed':'seed','ram':'mode'}

    def __init__(self,elf):
        prefix = os.getenv('N64_INST','/opt/libdragon')+'/bin/mips64-elf-'
        symbols = sp.check_output([prefix+'nm',elf],text=True)
        self.base = int(re.search(r'^([\da-f]+) b journey(?:\.\d+)?$',symbols,re.M)[1],16)&0xffffff
        # Emit the compiler's own offsets without executing a helper ROM.
        src = '#include <stddef.h>\n#include "adventure.h"\n'
        src += '\n'.join(f'char iw_{k}[1+offsetof(Adventure,{v})];' for k,v in self.members.items())
        with scratch("cinema-") as tmp:
            env = scratch_env(tmp)
            obj = tmp+'/offsets.o'
            sp.run([prefix+'gcc','-march=vr4300','-mabi=o64','-Isrc','-x','c','-c','-','-o',obj],
                   input=src,text=True,env=env,check=True)
            symbols = sp.check_output([prefix+'nm','-S',obj],text=True,env=env)
        self.offsets = {k:int(v,16)-1 for v,k in re.findall(r' ([0-9a-f]+) B iw_(\w+)',symbols)}
        assert len(self.offsets)==len(self.members),symbols
        n64.lib.retro_get_memory_data.restype=ct.c_void_p
        self.memory=n64.lib.retro_get_memory_data(2)
        assert self.memory and self.base+max(self.offsets.values())<n64.lib.retro_get_memory_size(2)

    def __call__(self,key):
        fmt='f' if key in ('time','duration','length','offset','strike') else (
            'H' if key in ('id','move') else 'I' if key in ('seed','kind','serial','ram') else 'B')
        n=struct.calcsize(fmt)
        # ParaLLEl keeps natively ordered 32-bit words.
        addr=self.base+self.offsets[key]
        return struct.unpack('<'+fmt,ct.string_at(self.memory+(addr^(4-n)),n))[0]

    def status(self):
        return {k:round(self(k),3) for k in self.members}


def tick(n, *keys):
    for _ in range(n):
        frame=n64.advance(set(keys))
    return frame


def tap(film,key,field,value):
    for retry in range(4):
        for k in range(15):
            n64.advance({key})
            if film(field)==value:
                tick(7)
                return
        tick(7)
    raise RuntimeError(f'No response to {key} for {field}={value}, got {film.status()}')


def go(film,move):
    for _ in range(42):
        m=film('move')
        delta=(move-m+284)%569-284
        if not delta:return
        step=10 if abs(delta)>5 else 1
        if delta<0:step=-step
        tap(film,{1:7,-1:6,10:5,-10:4}[step],'move',1+(m-1+step)%569)
    raise RuntimeError(film.status())


def start(film):
    tick(178)
    tick(14,11)
    tick(34)
    assert film('move')==53 and film('menu')==0,film.status()
    for i in range(1,4):tap(film,5,'menu',i)
    tap(film,0,'page',5)
    tick(13)
    assert film('show') and film('move')==film('id'),film.status()


def capture(film,path,move,raw,seconds=None,step=3,check=True):
    path.mkdir(parents=True,exist_ok=True)
    go(film,move)
    assert film('move')==move and film('page')==5,film.status()
    tick(12)
    print(f'Capturing {move}',film.status(),flush=True)
    first=n64.audio_out.tell()
    video=path/'frames.mp4'
    timer=film('serial')
    refresh,rate=n64.timing()
    proc=sp.Popen(['ffmpeg','-nostdin','-loglevel','error','-y','-f','rawvideo','-pixel_format','bgr0',
        '-framerate','30','-video_size','640x240','-i','pipe:0','-vf',
        'scale=960:720:flags=neighbor,setsar=1,format=yuv420p','-c:v','libx264',
        '-preset','veryfast','-crf','13',str(video)],stdin=sp.PIPE)
    launched=False
    n=0
    series=[]
    try:
        for i in range(round(30*(seconds or 9.5))):
            frame=tick(2,*([0] if i<4 else []))
            current=film('serial')
            if not launched and current!=timer:
                launched=True
                timer=current
                assert film('show') and film('move')==move and film('page')==5,film.status()
            series.append((i,current,film('kind'),film('time'),film('offset'),film('duration')))
            n+=1
            proc.stdin.write(frame[0])
            if step and i%step==0:save_picture(path/f'p{i:03d}.png',frame)
            if launched and not seconds and film('kind')!=4 and film('time')>=film('duration')+.21:
                break
        if check:assert launched and (seconds or n<285),film.status()
    finally:
        proc.stdin.close()
        assert proc.wait()==0
    (path/'timing.csv').write_text('tick,serial,event,time,offset,duration\n' +
        ''.join('%d,%d,%d,%.4f,%.4f,%.4f\n'%v for v in series))
    hz=round(rate*60/refresh)
    length=n/30
    n64.audio_out.flush()
    drift=(n64.audio_out.tell()-first)/4/hz-length
    assert abs(drift)<.12,(drift,hz)
    sp.run(['ffmpeg','-nostdin','-loglevel','error','-y','-i',str(video),'-f','s16le',
        '-ar',str(hz),'-ac','2','-skip_initial_bytes',str(first),'-i',str(raw),'-c:v','copy',
        '-c:a','aac','-b:a','128k','-ar','44100','-af','apad','-t',str(length),
        '-movflags','+faststart',str(path/'move.mp4')],check=True)
    print(f'Finished {move} in {n} frames, audio offset {drift:.3f} s',flush=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('moves',type=int,nargs='+')
    parser.add_argument('-o','--output',type=Path,default=Path('build/cinema'))
    parser.add_argument('--seconds',type=float)
    parser.add_argument('--step',type=int,default=3)
    parser.add_argument('--reverse',action='store_true')
    parser.add_argument('--actor',type=int,default=0,choices=range(6))
    parser.add_argument('--target',type=int,default=1,choices=range(6))
    parser.add_argument('--rom',default='IslandWalker64')
    args=parser.parse_args()
    args.output.mkdir(parents=True,exist_ok=True)
    pcm=args.output/'audio.raw'
    n64.start(args.rom+'.z64',pcm)
    try:
        tick(2)
        session=Film('build/'+args.rom+'.elf')
        start(session)
        if args.reverse:tap(session,20,'reverse',1)
        for k in range(args.actor):tap(session,12,'actor',k+1)
        for k in range((args.target-1)%6):tap(session,23,'target',(k+2)%6)
        for move in args.moves:
            if not 1<=move<=569:raise ValueError(move)
            capture(session,args.output/f'{move:03d}',move,pcm,args.seconds,args.step)
    finally:
        n64.finish()
