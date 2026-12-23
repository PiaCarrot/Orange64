"""Check the actual AI stream from the 'loops' replay. Use --clips to
save two short, unprocessed excerpts of the cartridge in preview/Music/Original/.
"""
from pathlib import Path
import sys
import wave
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from library import library
# NTSC AI sample clock returned to the score player by this pinned RDK.
RATE=2*48681818//(2*48681818//22050+1)
night='--night' in sys.argv
audio=np.fromfile(ROOT/'build'/('audio-night.raw' if night else 'audio-loop.raw'),'<i2').reshape(-1,2)
assert len(audio)>RATE*122
assert np.abs(audio.astype(np.int32)).max()<32000
y=audio.mean(axis=1)
assert np.std(audio[:,0].astype(float)-audio[:,1])>150
route=('Route-49-Night',351597,61,167) if night else ('Route-49',502281,61,80)
for name,tempo,t0,period in [('Valencia-Island',568206,0,80),route]:
    # Match a phrase with its next appearance one complete loop later.
    # Per-note starts are quantized to stereo pairs by the hardware mixer.
    # The procedural surf and drum/reverb tails keep playing.
    expected=round(RATE*tempo*period/1000000)
    # The first track fades across the area switch after 60 s. Leave
    # margin for the whole six-second comparison, including the last bar.
    pos=(t0+7)*RATE
    size=2*RATE
    template=y[pos:pos+size]
    a=pos+expected-1000
    window=y[a:a+size+2000]
    n=65536
    scores=np.fft.irfft(np.fft.rfft(window,n=n)*np.fft.rfft(template,n=n).conj())
    observed=int(scores[:2001].argmax())+a-pos
    assert abs(observed-expected)<=2,(observed,expected)
    correlations=[]
    for duration in range(1,6):
        i=pos+duration*RATE
        c=np.corrcoef(y[i:i+RATE],y[i+observed:i+RATE+observed])[0,1]
        correlations.append(c)
    print(name,'repeat',observed,'samples, min correlation',round(min(correlations),4))
    assert min(correlations)>.90
    # No dropped buffers or dead air near the area transition or loop.
    track=y[(t0+1)*RATE:(t0+54)*RATE]
    assert 1900<np.std(track)<5000
    assert min(np.std(chunk) for chunk in np.array_split(track,212))>220
    if '--clips' in sys.argv:
        start=0 if not t0 else 79
        with wave.open(str(library('preview')/'Music'/'Original'/(name+'-N64.wav')),'wb') as f:
            f.setparams((2,2,RATE,0,'NONE',''))
            f.writeframes(audio[start*RATE:(start+20)*RATE].tobytes())

quiet=np.std(y[-int(4.05*RATE):-int(3.57*RATE)])
loud=np.std(y[-RATE:])
print('Mute / resume RMS',int(quiet),int(loud))
assert 10<quiet<loud*.14 and loud>1500
