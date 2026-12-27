"""The N64 prototype orchestra. ROM instruments and original voices share
the same GM program numbers for A/B playback of the editor MIDI files."""
from pathlib import Path
import sys
import numpy as np
from island_music import OUT
from library import preview_root
from stadium_audio import checked_samples,read_rom
from audio.soundfont import Sample,Zone,write_bank
from arrange import PARTS

RATE=32000
PI=np.pi
def envelope(t,decay,attack=.002):
    return np.exp(-t*decay)*(1-np.exp(-t/attack))
def unit(pcm,target=.21):
    a=np.array(pcm,dtype=float)
    a-=np.mean(a)
    n=min(len(a),int(.165*RATE))
    peak=np.max(abs(a))
    scale=min(.87/peak,target/np.sqrt(np.mean(a[:n]**2)))
    return np.rint(a*scale*32767).astype(np.int16)

def original(kind,root):
    """Generate multisampled instruments at source tuning without relying
    on an installed General MIDI library or on a specific operating system.
    """
    rng=np.random.default_rng(640000+root+sum(ord(c) for c in kind))
    f=440.*2**((root-69)/12)
    span={'flute':4.2,'bass':2.5,'nylon':2.1,'pan':2.7,'mallets':1.75,
          'pizz':.87,'bells':3.0,'kit':1.1}[kind]
    t=np.arange(round(span*RATE),dtype=float)/RATE
    p=2*PI*f*t
    y=np.zeros_like(t)
    noise=rng.normal(size=len(p))
    def band(width):
        filtered=np.convolve(noise,np.hanning(width),mode='same')
        return filtered/np.std(filtered)
    def harmonics(freqs,weights,damping,phase=p,attack=.003):
        for k,w,s in zip(freqs,weights,damping):
            if f*k>RATE*.44:continue
            y[:]+=w*np.sin(k*phase+rng.uniform(-.6,.6))*envelope(t,s,attack)
    if kind=='flute':
        # A delayed vibrato, a small scoop at the mouth of the note and a
        # breath layer through the same slowly opening amplitude envelope.
        wind=band(39)-band(141)
        phase=p+.082*np.sin(2*PI*t*5.4)*np.minimum(t*3,1)+.49*np.exp(-t*34)+.024*band(171)
        harmonics([1,2,3,4,5],[.89,.26,.098,.048,.024],[.12,.47,.32,.41,.39],phase,.018)
        y+=(.043*np.exp(-14*t)+.012)*wind*(1-np.exp(-t*360))
        y*=.94+.034*np.sin(2*PI*t*5.4-.19)
    elif kind=='bass':
        phase=p-.59*np.exp(-56*t)
        harmonics([1,2,3.002,4.008,5.017,6.025,8.06,10.14],
                  [1,.48,.26,.096,.068,.031,.026,.034],[1.96,3,4.8,5.9,7,9,21,25],phase,.0034)
        y+=.23*band(21)*envelope(t,95,.0008)
        y=np.tanh(y*1.26)
    elif kind in ('nylon','pizz'):
        for n in range(1,18):
            if n*f>RATE*.43:break
            center=n*(1+.000136*n*n)
            weight=.94*np.sin(.226*PI*n)/n**1.36
            decay=(2.14 if kind=='nylon' else 6.8)+.88*n
            y+=weight*envelope(t,decay,.0011)*(.73*np.sin(center*p)+.27*np.sin(center*p*.9985))
        y+=.06*band(24)*envelope(t,64,.001)+.039*band(7)*envelope(t,128,.001)
        if kind=='pizz':y+=.22*band(88)*envelope(t,38)
    elif kind=='mallets':
        harmonics([1,4.018,9.83,15.31],[1,.37,.19,.055],[4.3,17,29,48],p,.0006)
        y+=.26*band(9)*envelope(t,158,.0002)
    elif kind=='pan':
        phase=p+.153*np.exp(-t*42)
        harmonics([1,1.003,1.996,2.008,2.988,3.908,5.02,6.02,6.74,8.018],
                  [.72,.29,.43,.12,.21,.14,.1,.053,.07,.039],
                  [2.27,3.4,4.5,5,4.7,11,17,19,29,22],phase,.0019)
        y+=.12*band(10)*envelope(t,103,.0009)
    elif kind=='bells':
        harmonics([1,2.003,3.996,5.41,8.12],[.77,.33,.29,.14,.06],[2.4,2.85,6.2,5.1,12])
    elif kind=='kit':
        if root==36:
            y=np.sin(2*PI*(68*t-3.3*np.exp(-t*40)))*envelope(t,13,.0006)
            y+=.17*band(12)*envelope(t,110)
        elif root==38:
            y=.48*np.sin(2*PI*(204*t-.37*np.exp(-t*100)))*envelope(t,28)
            y+=.53*(noise-.53*band(9))*envelope(t,21,.0009)
        elif root==42:
            y=(noise-np.roll(noise,2)+.29*np.sin(2*PI*t*7071))*envelope(t,49,.004)
        elif root==64:
            y=np.sin(2*PI*(318*t-.44*np.exp(-t*53)))*envelope(t,23)
            y+=.43*np.sin(2*PI*501*t)*envelope(t,31)
            y+=.11*band(10)*envelope(t,91)
        elif root==37:
            y=np.sin(2*PI*t*1243)*envelope(t,74)+.59*band(6)*envelope(t,96)
        else:
            for k in [0,.012,.025]:
                y+=band(12)*np.exp(-31*abs(t-k))*np.minimum(1,np.maximum(0,(t-k)*950))
    y*=np.clip((span-t)/.057,0,1)
    return Sample('IW '+kind+' '+str(root),unit(y),root)

# Studio patches use one sample every few semitones. The BGM entries keep
# the music player's tuning except for two octave-displaced bass attacks.
SLOTS={
    'flute':[(56,72),(24,80),(57,93)],
    'nylon':[(51,64),(70,64),(46,74)],
    'bass':[(76,40),(11,52)],
    'pan':[(55,62),(69,74)],
    'mallets':[(29,65),(47,72),(74,79)],
    'bells':[(63,83)],
    'pizz':[(53,38),(54,50),(52,69)],
    'kit':[(10,36),(64,37),(31,38),(58,39),(71,42),(81,64)]
}
SYNTH_ROOTS={
    'flute':range(60,94,6),'mallets':range(54,92,6),'pan':range(48,91,6),
    'nylon':range(43,87,5),'bass':range(28,52,5),'pizz':range(49,80,6),
    'bells':range(66,93,6),'kit':[36,37,38,39,42,64]
}

def programs(source,mapping):
    patches={}
    for kind,(ch,prog,name,pan,volume) in PARTS.items():
        custom=kind in mapping
        if custom:
            voices=[(root,original(kind,root)) for root in SYNTH_ROOTS[kind]]
        else:
            voices=[]
            for index,root in SLOTS[kind]:
                _,s=source[index]
                voices.append((root,Sample(s.name,unit(s.pcm),root,0,s.loop)))
        zones=[]
        for i,(root,sample) in enumerate(voices):
            lo=(root+voices[i-1][0])//2+1 if i else 0
            hi=(root+voices[i+1][0])//2 if i+1<len(voices) else 127
            if kind=='kit':
                zones.append(Zone(sample,root,root,attack=.0001,release=.95,loop=False,fixed=True))
                continue
            # Additional damping for sustained cartridge samples, to keep
            # marimba rolls compact and the repeating arpeggios distinct.
            decay,sustain={'flute':(0,0),'nylon':(1.58,200),'mallets':(1.37,310),
                           'bells':(2.6,250),'bass':(1.85,159),'pan':(1.97,242),
                           'pizz':(.83,310)}[kind]
            rel={'flute':.114,'nylon':.32,'bass':.161,'pan':.36,'mallets':.27,
                 'bells':.64,'pizz':.216}[kind]
            zones.append(Zone(sample,lo,hi,release=rel,attack=.009 if kind=='flute' else .0007,
                              decay=0 if custom else decay,sustain=sustain))
        patches[128 if ch==9 else 0,prog]=(name,zones)
    return patches

def add_battle_instruments(bank,source):
    """Keep original Stadium loop points and tune each zone for SF64.

    Dedicated strings and trumpets replace selected pulse phrases. They
    share the eight-channel player with the field presets. Percussion keys
    below are unused by the outdoor arrangements.
    """
    for prog,name,slots,attack,release in (
        (48,"String ensemble",(2,1,0,6,5),.006,.139),
        (61,"Brass section",(19,25,21,26,15),.003,.103),
        (34,"Picked bass",(11,),.001,.075),
    ):
        zones=[]
        for i,slot in enumerate(slots):
            s=source[slot][1]
            assert s.loop
            lo=1+(s.root+source[slots[i-1]][1].root)//2 if i else 0
            hi=(s.root+source[slots[i+1]][1].root)//2 if i+1<len(slots) else 127
            # SF64 has a root key and sample rate, but no SF2 fine-tune.
            rate=round(s.rate*2**(s.correction/1200))
            wave=Sample(s.name,unit(s.pcm),s.root,0,s.loop,rate)
            zones.append(Zone(wave,lo,hi,attack=attack,release=release))
        bank[0,prog]=(name,zones)
    kit=bank[128,0][1]
    for root,slot,release in ((45,81,.30),(46,13,.30),(49,7,.72),(81,65,.43)):
        sample=source[slot][1]
        assert not sample.loop
        wave=Sample(sample.name,unit(sample.pcm),root)
        kit.append(Zone(wave,root,root,attack=.0001,release=release,loop=False,fixed=True))
    kit.sort(key=lambda zone:zone.lo)
    return bank

if __name__=='__main__':
    selection=sys.argv[2] if len(sys.argv)>2 else 'mix'
    source=checked_samples(read_rom(Path(sys.argv[1]))) if selection!='original' else None
    custom={'mix':{'pan','kit','bass','nylon'},'stadium':set(),'original':set(PARTS)}[selection]
    filepath=OUT/'IslandWalker64.sf2' if selection=='mix' else preview_root()/(selection+'.sf2')
    filepath.parent.mkdir(parents=True,exist_ok=True)
    bank=programs(source,custom)
    if selection=='mix':add_battle_instruments(bank,source)
    write_bank(filepath,'IslandWalker 64 - '+selection,bank)
