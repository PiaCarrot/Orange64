"""Export four-channel transcriptions and arrangements for the N64 bank."""
from pathlib import Path
import sys
from collections import defaultdict
from island_music import Score,BASE,OUT,SCORE_NAMES,source_file,TICKS,PPQ
sys.path.insert(0,str(BASE/'.sdk'/'synth'))
import mido
from mido import Message,MetaMessage,MidiTrack,MidiFile

NAMES=['Valencia-Island','Route-49','Route-49-Night']
TITLES=['Valencia Island','Route 49','Route 49 at night']
# Each pulse or wave channel can change role mid-piece. Programs are
# zero-based General MIDI numbers, including dedicated percussion on ch10.
PARTS={
    'mallets':(0,12,'Marimba',41,100),
    'flute':(1,73,'Bamboo flute',66,88),
    'nylon':(2,24,'Nylon strings',79,94),
    'bass':(3,33,'Finger bass',64,108),
    'pan':(4,114,'Steel drums',60,98),
    'bells':(5,10,'Music box',85,86),
    'pizz':(6,45,'Pizzicato',52,91),
    'kit':(9,0,'Beach kit',65,91),
}
SOURCE_PARTS={1:'mallets',2:'nylon',3:'bass',4:'kit'}
DRUMS={2:{2:37,3:37,4:64,6:36,8:42,9:39},4:{3:36,8:38}}

def orchestrate(song,ch,n):
    """Follow the original transfers of melody, accompaniment and bass."""
    p=n.pitch
    beat=n.start%3840
    strength=n.env>>4
    if ch==4:
        hit=DRUMS[n.duty][p]
        if song==2:return 'kit',hit,{36:77,37:61,39:58,42:64,64:67}[hit]
        return 'kit',hit,{36:87,38:79,37:70,39:70,42:65,64:77}[hit]
    if song==2:
        # At night the first pulse bounces between the two speakers.
        # Hand those phrases to nylon and pizzicato on opposite sides.
        # The answering pulse moves up an octave in the middle section.
        if ch==1:
            part={41:'pizz',87:'nylon',64:'mallets'}[n.pan]
            return part,p,round(78+(strength-8)*3+(4 if part=='pizz' else 0))
        if ch==2:
            if p<72:return 'pan',p,81
            if n.span<=48:return 'bells',p,85
            return 'flute',p,73
        return 'bass',p-12,82
    if song==0:
        if ch==1:
            if n.duty==1:part='bells'
            elif n.duty==0:part='flute'
            elif 2232<=beat<3840:part='nylon'
            else:part='mallets'
        elif ch==2:
            if n.duty==3:part='bass'
            elif n.duty==1:part='bells'
            elif 816<=beat<2232:part='nylon'
            else:part='pan'
        else:part='bass' if p<65 else 'flute'
    else:
        if ch==1:part='nylon' if n.duty==1 else 'mallets'
        if ch==2:
            if n.duty==2:part='pan'
            else:part='flute' if beat>=768 else 'pan'
        if ch==3:part='bass'
    loud=84 if ch==3 else round(55+3.7*(strength if strength else 7))
    if part=='bass':p-=12
    elif part=='flute':
        loud+=2
        if p>82:loud-=9
    if part=='nylon' and n.span<=6:loud-=7
    if n.start%48==0:loud+=5
    if n.start%192==0:loud+=3
    if part in ('bells','mallets'):loud+=8
    return part,p,max(39,min(115,loud))

def header(name,score,start,end):
    track=MidiTrack()
    track.append(MetaMessage('track_name',name='IslandWalker - '+name))
    track.append(MetaMessage('time_signature',numerator=4,denominator=4))
    track.append(MetaMessage('set_tempo',tempo=score.us_per_quarter))
    track.append(MetaMessage('marker',text='Intro'))
    track.append(MetaMessage('marker',text='loopStart',time=start))
    track.append(MetaMessage('marker',text='loopEnd',time=end-start))
    track.append(MetaMessage('end_of_track'))
    return track

def midi(song,score,original=False):
    decoded={ch:score.channel(ch,4) for ch in range(1,5)}
    # Use the first common bar line after every channel has started its
    # loop. Confirm each note and rest through a second complete period.
    start,period=(480,8016) if song==2 else (576,3840)
    factor=PPQ//TICKS
    assert PPQ==factor*TICKS
    end=start+period
    mid=MidiFile(type=1,ticks_per_beat=PPQ)
    mid.tracks.append(header(TITLES[song],score,start*factor,end*factor))
    parts=defaultdict(list)
    for ch,(notes,marks) in decoded.items():
        assert marks[0]<=start and all(b-a==period for a,b in zip(marks,marks[1:]))
        for t in [start,end]:
            assert not any(n.start<t<n.start+n.span for n in notes)
        def phrase(a):
            return [(n.start-a,n.span,n.pitch) for n in notes if a<=n.start<a+period]
        assert phrase(start)==phrase(end)
        for n in notes:
            if n.start>=end:break
            part,pitch,velocity=orchestrate(song,ch,n)
            if original:
                part=SOURCE_PARTS[ch]
                if ch<4:pitch=n.pitch
                velocity=(78+3*(n.env>>4) if ch!=4 else velocity)
            duration=n.span*factor
            if not original:
                if part=='bass':duration=round(duration*.883)
                if part in ('flute','pan'):duration=max(1,duration-9)
            parts[part].append((n.start*factor,duration,pitch,velocity))
            if not original and part=='pan' and n.span>=48 and song==0:
                # Pizzicato doubles just the attack of the longer notes.
                parts['pizz'].append((n.start*factor,150,pitch,49))
    for part,(ch,program,title,pan,vol) in PARTS.items():
        if part not in parts:continue
        if original:
            gb=next(k for k,v in SOURCE_PARTS.items() if v==part)
            title=['','Pulse 1','Pulse 2','Wave','Noise'][gb]
        elif song==2 and part!='flute':
            # The slower response phrases leave more room at night.
            # Lift the accompaniment under the flute using CC7.
            vol=min(124,round(vol*1.14))
        tr=MidiTrack()
        tr.append(MetaMessage('track_name',name=title))
        tr.append(Message('program_change',channel=ch,program=program))
        for cc,val in [(7,vol),(10,pan),(91,22)]:
            tr.append(Message('control_change',channel=ch,control=cc,value=val))
        events=[]
        for t,duration,pitch,vel in parts[part]:
            events.append((t,1,pitch,vel))
            events.append((t+duration,0,pitch,0))
        clock=0
        held=set()
        for t,on,key,v in sorted(events):
            if on:
                assert key not in held, (title,key,t)
                held.add(key)
            else:held.remove(key)
            tr.append(Message('note_on' if on else 'note_off',channel=ch,note=key,velocity=v,time=t-clock))
            clock=t
        assert not held and clock<=end*factor
        tr.append(MetaMessage('end_of_track',time=end*factor-clock))
        mid.tracks.append(tr)
    folder=OUT/'Source' if original else OUT
    folder.mkdir(parents=True,exist_ok=True)
    path=folder/(NAMES[song]+'.mid')
    mid.save(path)
    result=MidiFile(path)
    assert len(result.tracks)==len(parts)+1
    print(path.relative_to(BASE),len(parts),'parts,',sum(map(len,parts.values())),
          'note events,',round(result.length,3),'seconds,',round(6e7/score.us_per_quarter,3),'bpm')

if __name__=='__main__':
    source=Path(sys.argv[1]) if len(sys.argv)>1 else OUT/'Source'
    for song,name in enumerate(SCORE_NAMES):
        score=Score(source_file(source,name))
        midi(song,score,True)
        midi(song,score)
