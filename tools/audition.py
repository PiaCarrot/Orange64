"""Write a two-second example for each of the 83 exported BGM programs."""
import csv
import sys
from pathlib import Path
from island_music import OUT,BASE
sys.path.insert(0,str(BASE/'.sdk'/'synth'))
from tinysoundfont import Synth
from mido import MidiFile,MidiTrack,Message,MetaMessage
from music_render import write_wav
import numpy as np

BANK=OUT/'Stadium'
RATE=32000
BEAT=480

def main():
    with (BANK/'Index.csv').open(newline='') as f:
        rows=list(csv.DictReader(f))
    assert len(rows)==83
    midi=MidiFile(type=0,ticks_per_beat=BEAT)
    tr=MidiTrack()
    midi.tracks.append(tr)
    tr.extend([MetaMessage('track_name',name='Stadium BGM - Listen by program'),
               MetaMessage('set_tempo',tempo=500000),
               MetaMessage('time_signature',numerator=4,denominator=4)])
    sound=Synth(samplerate=RATE,gain=-8)
    sf=sound.sfload(str(BANK/'Stadium-83.sf2'))
    demo=[]
    clock=0
    for i,row in enumerate(rows):
        assert int(row['Slot'])==i
        root=int(row['SF2 key'])
        title='%02d %s'%(i,row['Listening label'])
        tr.append(MetaMessage('marker',text=title,time=4*i*BEAT-clock))
        tr.append(Message('program_change',program=i))
        clock=4*i*BEAT
        sound.program_select(0,sf,0,i)
        def play(ticks):
            a=sound.generate(ticks*RATE//(2*BEAT))
            return np.frombuffer(a,dtype='<f4').reshape(-1,2).mean(axis=1)
        sounds=[]
        # First note at the bank root. For sustained patches play a small
        # phrase. Let one-shot cymbals and drum transients decay naturally.
        if row['Start']:
            phrase=[(root,432,48),(root+4,432,48),(root+7,648,312)]
        else:
            phrase=[(root,1440,480)]
        rest=0
        for key,length,tail in phrase:
            tr.append(Message('note_on',note=key,velocity=94,time=rest))
            sound.noteon(0,key,94)
            sounds.append(play(length))
            tr.append(Message('note_off',note=key,velocity=0,time=length))
            sound.noteoff(0,key)
            sounds.append(play(tail))
            clock+=rest+length
            rest=tail
        clip=np.concatenate(sounds)
        level=np.max(abs(clip))
        assert len(clip)==2*RATE and .0001<level<2, (title,level)
        # Audition-only gain. The SF2 and the sample archive keep the
        # original levels. No clicks when skipping from one slot to another.
        clip*=.70/level
        clip[-1600:]*=np.linspace(1,0,1600)
        demo.append(clip)
    tr.append(MetaMessage('end_of_track',time=len(rows)*4*BEAT-clock))
    midi.save(BANK/'Audition.mid')
    assert abs(MidiFile(BANK/'Audition.mid').length-2*len(rows))<.0001
    write_wav(BANK/'Audition.wav',np.concatenate(demo),RATE)
    with (BANK/'Listening-guide.csv').open('w',newline='') as f:
        w=csv.writer(f)
        w.writerow(['Start time','Slot','Program (1-128)','Listening label','Looped','First MIDI note'])
        for i,r in enumerate(rows):
            w.writerow(['%d:%02d'%divmod(i*2,60),i,i+1,r['Listening label'],
                        'yes' if r['Start'] else 'no',r['SF2 key']])
    print('83 presets played, 166 s. Load Audition.mid with Stadium-83.sf2.')

if __name__=='__main__':main()
