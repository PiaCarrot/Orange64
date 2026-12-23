"""Read the clock from the *displayed* game chart on a 4 MiB ParaLLEl core.

The host's clock is never set. IW_TIME sets a process-local POSIX timezone
at cartridge load. The game does the rest, including RTC detection.
"""
from pathlib import Path
import os,re,sys
from subprocess import run
import n64
from record import save_picture

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/clocktests'
OUT.mkdir(exist_ok=True)
PHASES=['Dawn','Morning','Day','Afternoon','Sunset','Dusk','Night']
START=[4,6,10,15,17,19,20]
def advance(count,*keys):
    for _ in range(count):frame=n64.advance(set(keys))
    return frame

def read(frame,x,y,text):
    code=(ROOT/'src/hud.c').read_text().split('letters[][5]={')[1].split('};')[0]
    font=re.findall(r'\{([\d, ]+)\}',code)
    charset="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!.,'/-+ :"
    masks={tuple(map(int,c.split(','))):key for key,c in zip(charset,font)}
    raw,w,h,pitch=frame
    assert (w,h,pitch)==(640,240,2560)
    seen=''
    for i in range(len(text)):
        bits=tuple(sum(1<<row for row in range(7) if
                       raw[(y+row)*pitch+8*(x+i*6+col)+1]<146) for col in range(5))
        seen+=masks.get(bits,'?')
    assert seen==text.upper(),(seen,text)
    return seen

def chart(frame,time,phase,mode='LIVE RTC'):
    title=read(frame,211,191,f'{time} {phase}')
    read(frame,246,208,mode)
    return title

def quick_chart():
    # Z takes the title-screen field test path. Leave enough time for
    # the first scene to be ready before opening the chart.
    advance(138)
    advance(12,12)
    advance(36)
    return advance(20,3)

def boundary(hour):
    idx=START.index(hour) if hour else 6
    before=PHASES[idx-1] if hour else PHASES[-1]
    after=PHASES[idx]
    prev=f'{(hour+23)%24:02d}:59'
    dest=f'{hour:02d}:00'
    os.environ['IW_TIME']=prev+':55'
    n64.start('IslandWalker64.z64')
    try:
        first=quick_chart()
        title=chart(first,prev,before)
        save_picture(OUT/('%02d-before.png'%hour),first)
        # Time must keep moving while the player is on the paused chart.
        for _ in range(9):
            now=advance(53)
            try:
                became=chart(now,dest,after)
                break
            except AssertionError:
                chart(now,prev,before)
        else:raise AssertionError('The clock stopped on the chart')
        save_picture(OUT/('%02d-after.png'%hour),now)
        advance(14,1)
        frame=advance(140)
        save_picture(OUT/('%02d-field.png'%hour),frame)
        print(title,'->',became,flush=True)
    finally:n64.finish()

def prolonged(hardware=True):
    # A minute can appear to work in a short test, then jump backwards
    # when a signed CPU count changes sign. Cover two complete rollovers.
    os.environ['IW_TIME']='23:59:50'
    n64.start('IslandWalker64.z64' if hardware else 'NoRTC.z64')
    try:
        first=quick_chart()
        label='LIVE RTC' if hardware else 'SESSION'
        phase='Night' if hardware else 'Day'
        start=23*60+59 if hardware else 12*60
        def check(frame,n):
            h,m=divmod((start+n)%1440,60)
            return chart(frame,f'{h:02d}:{m:02d}',phase,label)
        last=0
        print(check(first,0),flush=True)
        for group in range(1,101):
            frame=advance(120)
            try: check(frame,last)
            except AssertionError:
                last+=1
                print(check(frame,last),'at',group*2,'s',flush=True)
        assert 3<=last<=4,last
    finally:n64.finish()

def fallback():
    n64.start('NoRTC.z64')
    try:
        f=quick_chart()
        chart(f,'12:00','Day','SESSION')
        save_picture(OUT/'session.png',f)
        advance(14,22)
        advance(16,7)
        advance(80)
        advance(14,0)
        chart(advance(16,3),'15:00','Afternoon','CUSTOM')
        advance(14,22)
        advance(14,12)
        chart(advance(14,1),'15:00','Afternoon','CUSTOM')
        advance(14,22)
        advance(14,12)
        advance(14,0)
        chart(advance(14,3),'12:00','Day','SESSION')
        print('RTC absent, running noon fallback, override, cancel and resync verified')
    finally:n64.finish()

if __name__=='__main__':
    if len(sys.argv)==1:
        for arg in [*START,0,'fallback']:
            run([sys.executable,__file__,str(arg)],check=True,timeout=120)
    elif sys.argv[1] in ('long','long-fallback'):prolonged(sys.argv[1]=='long')
    elif sys.argv[1]=='fallback':fallback()
    else:boundary(int(sys.argv[1]))
