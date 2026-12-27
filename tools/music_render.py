"""Make optional desktop listening copies. The N64 plays these MIDI scores live."""
import numpy as np
import sys,wave
from arrange import OUT,NAMES
from library import library, preview_root
from tinysoundfont import Synth
import mido

RATE=44100
def render(path,bank):
    player=Synth(samplerate=RATE,gain=-10)
    sfid=player.sfload(str(bank))
    sections={}
    clip=[]
    sec=0.
    frame=0
    score=mido.MidiFile(path)
    events=[]
    for msg in score:
        sec+=msg.time
        instant=round(sec*RATE)
        if msg.type=='marker':sections[msg.text]=instant
        else:events.append((instant,msg))
    last=sections.setdefault('loopEnd',instant)
    first=sections.get('loopStart',last)
    # Continue past the boundary. Key releases at the end of the piece
    # precede fresh note-ons, including those on the same channel.
    events+=[(stop+last-first,msg) for stop,msg in events if (first<last and first<=stop<=first+6*RATE
             and msg.type=='note_on') or (first<stop<=first+6*RATE and msg.type=='note_off')]
    for stop,msg in events:
        if stop>frame:
            data=player.generate(stop-frame)
            clip.append(np.frombuffer(data,dtype='<f4').reshape(-1,2).copy())
            frame=stop
        if msg.type=='program_change':
            player.program_select(msg.channel,sfid,128 if msg.channel==9 else 0,msg.program,msg.channel==9)
        elif msg.type=='control_change':
            player.control_change(msg.channel,msg.control,msg.value)
        elif msg.type=='note_on' and msg.velocity:
            player.noteon(msg.channel,msg.note,msg.velocity)
        elif msg.type=='note_off' or (msg.type=='note_on' and not msg.velocity):
            player.noteoff(msg.channel,msg.note)
    clip.append(np.frombuffer(player.generate(2*RATE),dtype='<f4').reshape(-1,2).copy())
    return np.concatenate(clip),sections

def write_wav(path,sig,rate):
    channels=sig.shape[1] if sig.ndim==2 else 1
    with wave.open(str(path),'wb') as w:
        w.setparams((channels,2,rate,len(sig),'NONE',''))
        w.writeframes(np.rint(np.clip(sig,-.999,.999)*32767).astype('<i2').tobytes())

def audition():
    print('A: Stadium bank. B: original instruments. C: mixed set.')
    drafts=preview_root()
    drafts.mkdir(parents=True,exist_ok=True)
    for choice in ('stadium','original','mix'):
        bank=drafts/(choice+'.sf2') if choice!='mix' else OUT/'IslandWalker64.sf2'
        if choice!='mix' and not bank.is_file():
            bank=library('build/'+choice+'.sf2')
        for i,name in enumerate(NAMES):
            mix,marks=render(OUT/(name+'.mid'),bank)
            mix/=np.sqrt(np.mean(mix**2))/.144
            sample=np.concatenate([mix[int(t*RATE):int((t+4.)*RATE)] for t in [0,11,30]])
            out=np.convolve(sample.mean(axis=1),np.hanning(7)/3,mode='same')[::3]
            print(choice,name,marks,round(abs(mix).max(),3))
            write_wav(drafts/f'{choice}{i}.wav',out,RATE//3)
    print('Listening copies in',drafts)

def room(sig):
    """Early reflections, followed by a soft, diffuse room around the lead."""
    rng=np.random.default_rng(46)
    dry=sig.astype(np.float64)
    out=dry.copy()
    for ms,gain in [(21,.108),(39,.084),(56,.072),(89,.056),(136,.041),(231,.031)]:
        samples=round(RATE*ms/1000)
        out[samples:]+=dry[:-samples,::-1]*gain
    # Darken the diffuse tail so that the high drum transients stay dry.
    for ch in range(2):
        kernel=rng.normal(size=RATE)
        t=np.arange(len(kernel))/RATE
        kernel*=np.exp(-6.8*t)*np.clip(20*t-.59,0,1)
        k=np.hanning(17)
        kernel=np.convolve(kernel,k/k.sum(),'same')
        kernel*=.097/np.linalg.norm(kernel)
        block=2**17
        impulse=np.fft.rfft(kernel,n=block*2)
        mono=.77*dry[:,ch]+.23*dry[:,1-ch]
        for start in range(0,len(mono),block):
            n=min(len(mono)-start,block*2)
            out[start:start+n,ch]+=np.fft.irfft(
                np.fft.rfft(mono[start:start+block],n=block*2)*impulse)[:n]
    return out

def preview(only=()):
    from audio.score_names import GBC_TRACKS as TRACKS
    for i,name in enumerate(TRACKS):
        if only and name not in only:continue
        mix,sections=render(OUT/(name+'.mid'),OUT/'IslandWalker64.sf2')
        y=room(mix)
        y-=np.mean(y,axis=0)
        # Fixed per-song trims preserve the backing mix when MIDI CC7
        # changes the flute fader. No automatic make-up gain on the master.
        trims=(6.3362128452,5.7677395832,6.2,6.,6.,6.,6.,5.7,5.7,5.7,6.2,6.2)
        y*=trims[i] if i<len(trims) else 5.7
        y=.83*np.tanh(y/.83)
        y[:2205]*=np.linspace(0,1,2205)[:,None]
        end=sections['loopEnd']
        # Give the full listening copy a natural final release.
        listen=y[:end+2*RATE].copy()
        listen[end:]*=np.cos(np.linspace(0,np.pi/2,2*RATE))[:,None]**2
        write_wav(OUT/(name+'.wav'),listen,RATE)
        print(name,'desktop preview,',len(listen),'stereo frames')

if __name__=='__main__':
    if '--compare' in sys.argv:audition()
    else:preview()
