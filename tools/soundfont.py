"""Small offline RIFF writer for mono SF2 instruments and looped WAVs."""
from dataclasses import dataclass
from struct import pack
from math import log2
from array import array
from sys import byteorder

def chunk(tag,raw):
    return tag+pack('<I',len(raw))+raw+bytes(len(raw)&1)

def group(tag,items):
    return chunk(b'LIST',tag+b''.join(chunk(label,data) for label,data in items))

def text(name):
    s=name.encode('ascii')+b'\0'
    return s+bytes(len(s)&1)

def label(name):
    return name.encode('ascii')[:19].ljust(20,b'\0')

def pcm16(values):
    raw=array('h',values)
    if byteorder=='big':raw.byteswap()
    return raw.tobytes()

def tc(t):
    return min(8000,max(-12000,round(1200*log2(max(t,.0001)))))

@dataclass
class Sample:
    name:str
    pcm:list
    root:int
    correction:int=0
    loop:tuple=()
    rate:int=32000

@dataclass
class Zone:
    sample:Sample
    lo:int=0
    hi:int=127
    release:float=.24
    attack:float=.002
    attenuation:int=0
    decay:float=0
    sustain:int=0
    loop:bool=True
    fixed:bool=False

def wav(sample):
    """Use a RIFF smpl chunk with inclusive loop end for sampler import."""
    rate=sample.rate
    header=pack('<HHIIHH',1,1,rate,2*rate,2,16)
    root=sample.root-sample.correction/100.
    meta=pack('<9I',0,0,round(1e9/rate),int(root),round((root-int(root))*(2**32)),0,0,
              int(bool(sample.loop)),0)
    if sample.loop:meta+=pack('<6I',0,0,sample.loop[0],sample.loop[1]-1,0,0)
    return chunk(b'RIFF',b'WAVE'+chunk(b'fmt ',header)+chunk(b'smpl',meta)+chunk(b'data',pcm16(sample.pcm)))

def write_bank(file,title,programs):
    """A preset contains zones with key ranges, envelopes and sample links.
    Program keys are (bank, zero-based program). Bank 128 is percussion.
    """
    info=group(b'INFO',[(b'ifil',pack('<HH',2,1)),(b'isng',text('EMU8000')),
                        (b'INAM',text(title)),(b'ISFT',text('IslandWalker 64'))])
    samples=bytearray()
    pd={tag:bytearray() for tag in 'phdr pbag pmod pgen inst ibag imod igen shdr'.split()}
    ids={}
    def sample_id(s):
        if id(s) in ids:return ids[id(s)]
        index=len(ids)
        ids[id(s)]=index
        start=len(samples)//2
        n=len(s.pcm)
        lo,hi=s.loop if s.loop else (8,n-8)
        assert 0<=lo<hi<=n and n>=48 and 0<=s.root<=127 and -99<=s.correction<=99
        pd['shdr'].extend(pack('<20s5IBbHH',label(s.name),start,start+n,start+lo,start+hi,
                               s.rate,s.root,s.correction,0,1))
        samples.extend(pcm16(s.pcm))
        samples.extend(bytes(46*2))
        return index
    for i,((bank,prog),(name,zones)) in enumerate(sorted(programs.items())):
        pd['phdr']+=pack('<20sHHHIII',label(name),prog,bank,i,0,0,0)
        pd['pbag']+=pack('<HH',i,0)
        pd['pgen']+=pack('<HH',41,i)
        pd['inst']+=pack('<20sH',label(name),len(pd['ibag'])//4)
        for zone in zones:
            s=zone.sample
            pd['ibag']+=pack('<HH',len(pd['igen'])//4,0)
            pd['igen']+=pack('<HBB',43,zone.lo,zone.hi)
            for op,value in [(34,tc(zone.attack)),(38,tc(zone.release)),(48,zone.attenuation)]:
                pd['igen']+=pack('<Hh',op,value)
            if zone.decay:
                pd['igen']+=pack('<HhHh',36,tc(zone.decay),37,zone.sustain)
            if zone.fixed:pd['igen']+=pack('<Hh',56,0)
            if zone.loop and s.loop:pd['igen']+=pack('<Hh',54,1)
            pd['igen']+=pack('<HH',53,sample_id(s))
    n=len(programs)
    pd['phdr']+=pack('<20sHHHIII',label('EOP'),0,0,n,0,0,0)
    pd['pbag']+=pack('<HH',n,0)
    pd['pmod']+=bytes(10)
    pd['pgen']+=bytes(4)
    pd['inst']+=pack('<20sH',label('EOI'),len(pd['ibag'])//4)
    pd['ibag']+=pack('<HH',len(pd['igen'])//4,0)
    pd['imod']+=bytes(10)
    pd['igen']+=bytes(4)
    pd['shdr']+=label('EOS')+bytes(26)
    data=group(b'sdta',[(b'smpl',samples)])
    defs=group(b'pdta',[(tag.encode(),value) for tag,value in pd.items()])
    file.parent.mkdir(exist_ok=True,parents=True)
    file.write_bytes(chunk(b'RIFF',b'sfbk'+info+data+defs))
    print(file.name,n,'programs,',len(ids),'samples')
