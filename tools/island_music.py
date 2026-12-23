"""Decode the outdoor themes from the supplied IslandWalker source.

Timing follows audio/engine.asm SetNoteDuration. The folded octave is
8-octave and the wavetable channel runs at half the pulse frequency.
"""
from pathlib import Path
from library import library
from dataclasses import dataclass
from collections import Counter
import sys

BASE=Path(__file__).resolve().parents[1]
OUT=library('music')
REFRESH=4194304/70224
PPQ=480
TICKS=48
SCORE_NAMES=['valenciatown','starterorangeroute','starterorangeroute-night']
NOTES='C_ C# D_ D# E_ F_ F# G_ G# A_ A# B_'.split()
def number(s):
    return int(s.replace('$','0x'),0)

@dataclass(frozen=True)
class Note:
    start:int
    span:int
    pitch:int
    env:int
    duty:int
    pan:int
    vib:int

class Score:
    def __init__(self,file):
        self.name=file.stem
        self.code=[]
        self.labels={}
        self.channels={}
        for raw in file.read_text(encoding='utf-8-sig').splitlines():
            line=raw.partition(';')[0].strip()
            if not line:continue
            if line.endswith(':'):
                self.labels[line.rstrip(':')]=len(self.code)
                continue
            op,*args=line.replace(',',' ').split()
            self.code.append((op,args))
            if op=='channel':self.channels[number(args[0])]=args[1]
            if op=='tempo':self.tempo=number(args[0])
        assert set(self.channels)=={1,2,3,4}
        self.us_per_quarter=round(1.e6*TICKS*self.tempo/256/REFRESH)

    def channel(self,ch,loops=3):
        time=0
        raw=[]
        returns=[]
        pc=self.labels[self.channels[ch]]
        starts=[]
        visits=[]
        width=12
        octave=env=kit=duty=vib=0
        pan=64
        for _ in range(50000):
            op,a=self.code[pc]
            visits.append((pc,time))
            pc+=1
            if op=='sound_call':
                returns.append(pc)
                pc=self.labels[a[0]]
            elif op=='sound_ret':
                pc=returns.pop()
            elif op=='sound_loop':
                assert number(a[0])==0 and not returns
                pc=self.labels[a[1]]
                if not starts:starts.append(next(t for p,t in visits if p==pc))
                starts.append(time)
                if len(starts)>loops:break
            elif op=='octave':octave=number(a[0])
            elif op=='vibrato':vib=number(a[1])
            elif op=='notetype':
                width=number(a[0])
                if len(a)>1:env=number(a[1])
            elif op=='intensity':env=number(a[0])
            elif op=='dutycycle':duty=number(a[0])
            elif op=='stereopanning':
                p=number(a[0])
                pan=41 if p==240 else 87 if p==15 else 64
            elif op=='stereo_panning':
                # macros/scripts/audio.asm takes left, right enable flags.
                pan={('TRUE','FALSE'):41,('FALSE','TRUE'):87,('TRUE','TRUE'):64}[tuple(a)]
            elif op=='togglenoise':kit=number(a[0])
            elif op=='note':
                span=width*number(a[1])
                if a[0]!='__':
                    name=NOTES.index(a[0])
                    pitch=name+12*octave+(12 if ch==3 else 24) if ch!=4 else name+1
                    raw.append(Note(time,span,pitch,env,duty if ch!=4 else kit,pan,vib))
                time+=span
            elif op not in ('volume','tempo','tone'):raise ValueError((op,a))
        else:raise RuntimeError('Infinite loop')
        return raw,starts

def source_file(source,name):
    path=source/'audio'/'music'/'orange'/(name+'.asm')
    return path if path.is_file() else source/(name+'.asm')

if __name__=='__main__':
    source=Path(sys.argv[1]) if len(sys.argv)>1 else OUT/'Source'
    for name in SCORE_NAMES:
        score=Score(source_file(source,name))
        print(name,'tempo',round(6.e7/score.us_per_quarter,3))
        for ch in score.channels:
            raw,marks=score.channel(ch,4)
            print(ch,'loop',marks,'period',marks[2]-marks[1],'units',
                  'range',min(n.pitch for n in raw),max(n.pitch for n in raw),
                  'duty',Counter(n.duty for n in raw),
                  'hits' if ch==4 else '',Counter(n.pitch for n in raw) if ch==4 else '')
