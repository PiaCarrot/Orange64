"""Merge each editor MIDI into a Standard MIDI File (type 0) for the cart.

One event cursor per score is enough on the console. Keep the tempo, program,
volume, pan, notes and loop markers intact. Never render a song to PCM here.
Run `make music` for the full ensemble build. Invoking this module directly
stages the classic editor scores for comparison with their original bank.
"""
from pathlib import Path
from library import library, use_sdk_packages
from audio.score_names import INTRO_CUES, ONE_SHOTS, GBC_TRACKS as TRACKS
import sys
from array import array
from collections import defaultdict
from math import ceil
from struct import iter_unpack,unpack_from
from audio.soundfont import Sample,Zone,write_bank

BASE=Path(__file__).resolve().parents[1]
use_sdk_packages('synth')
import mido

def ordered_events(src):
    # Some of the original parts end a note exactly on a loop point.
    # A conductor track sorts before the parts. Release old voices before
    # writing a marker and trigger the new phrase after the marker.
    absolute=[]
    now=0
    for msg in mido.merge_tracks(src.tracks):
        now+=msg.time
        off=msg.type=='note_off' or (msg.type=='note_on' and not msg.velocity)
        # A centred wheel can share a release tick with a loop marker.
        center=msg.type=='pitchwheel' and msg.pitch==0
        absolute.append((now,-2 if off else -1 if center else 0,msg))
    # At all simultaneous handoffs, release first. The night arrangement
    # can otherwise momentarily request five voices for four source parts.
    previous=0
    for now,_,msg in sorted(absolute,key=lambda row:row[:2]):
        yield msg.copy(time=now-previous)
        previous=now

def merge(source,dest):
    src=mido.MidiFile(source)
    assert src.type in (0,1) and 0<src.ticks_per_beat<=4095
    out=mido.MidiFile(type=0,ticks_per_beat=src.ticks_per_beat)
    tr=out.add_track()
    tick=previous=0
    held=set()
    markers={}
    pitch={}
    setup={}
    tempo=None
    count=0
    for msg in ordered_events(src):
        tick+=msg.time
        if msg.is_meta:
            if msg.type=='marker' and msg.text in ('loopStart','loopEnd'):
                assert not held and not any(pitch.values()) and msg.text not in markers and tempo
                markers[msg.text]=tick
            elif msg.type=='set_tempo':
                assert 0<msg.tempo<4000000
                tempo=msg.tempo
            elif msg.type!='end_of_track':
                continue
        else:
            assert msg.type in ('program_change','control_change','note_on','note_off','pitchwheel')
            assert msg.channel in (0,1,2,3,4,5,6,9)
            if msg.type=='control_change':
                assert msg.control in (7,10,91,101,100,6,38)
                if tick:
                    assert source.stem in INTRO_CUES and msg.channel==0 and msg.control==10
                    assert msg.channel in setup and all(ch!=msg.channel for ch,_ in held)
            elif msg.type=='pitchwheel':
                assert msg.channel in setup and 'loopEnd' not in markers and msg.channel!=9
                pitch[msg.channel]=msg.pitch
            elif msg.type=='program_change':
                assert tick==0
                setup[msg.channel]=msg.program
            else:
                assert msg.channel in setup and 'loopEnd' not in markers
                key=msg.channel,msg.note
                if msg.type=='note_on' and msg.velocity:
                    assert key not in held
                    held.add(key)
                    count+=1
                else:
                    held.remove(key)
        assert 0<=tick-previous<=65535
        tr.append(msg.copy(time=tick-previous))
        previous=tick
    assert not held and not any(pitch.values())
    if source.stem in ONE_SHOTS:
        assert tick>0 and not markers and tempo
    else:
        assert 0<markers['loopStart']<markers['loopEnd']==tick
    dest.parent.mkdir(exist_ok=True,parents=True)
    out.save(dest)
    assert list(out.tracks[0])==list(mido.MidiFile(dest).tracks[0])
    assert abs(src.length-out.length)<1e-6
    print(dest.name,count,'notes,',len(setup),'parts,',dest.stat().st_size,'bytes')


def played(scores):
    """Budget enough sample frames for each attack, including upward bends."""
    lengths=defaultdict(dict)
    for score in scores:
        start={}
        patches={}
        extra={}
        ranges=defaultdict(lambda: 2.)
        ratios=defaultdict(lambda: 1.)
        now=0.
        for msg in mido.MidiFile(score):
            # Never shorten the nominal sustain on downward bends. The
            # final sound bank also budgets the release at centered pitch.
            if msg.time:
                for k in start:
                    if ratios[k[0]]>1:
                        extra[k]+=msg.time*(ratios[k[0]]-1)
            now+=msg.time
            if msg.type=='program_change':
                patches[msg.channel]=(128 if msg.channel==9 else 0,msg.program)
            elif msg.type=='control_change' and msg.control==6:
                ranges[msg.channel]=msg.value
            elif msg.type=='control_change' and msg.control==38:
                ranges[msg.channel]+=msg.value/100
            elif msg.type=='pitchwheel':
                ratios[msg.channel]=2**(msg.pitch*ranges[msg.channel]/(8192*12))
            if msg.type not in ('note_on','note_off'):continue
            key=msg.channel,msg.note
            if msg.type=='note_on' and msg.velocity:
                start[key]=now
                extra[key]=0.
            else:
                length=now-start.pop(key)+extra.pop(key)
                ns=lengths[patches[msg.channel]]
                ns[msg.note]=max(ns.get(msg.note,0),length)
        assert not start
    return lengths

def tables(s):
    """Walk the RIFF and LIST sizes. Sample data can contain any fourcc."""
    assert s[:4]==b'RIFF' and s[8:12]==b'sfbk'
    def chunks(buf):
        p=0
        while p<len(buf):
            tag,size=unpack_from('<4sI',buf,p)
            payload=buf[p+8:p+8+size]
            assert len(payload)==size
            if tag==b'LIST':yield from chunks(payload[4:])
            else:yield tag.decode('ascii'),payload
            p+=8+size+(size&1)
    return dict(chunks(s[12:]))

def compact_bank(source,dest,scores):
    """Read the SF2 subset written by soundfont.py. Only drop unused zones
    and samples beyond each note's *pitched* release, including mix margins.
    Preserve the actual waves, sample rates, loop points, programs and CCs.
    """
    lengths=played(scores)
    data=tables(source.read_bytes())
    def records(label,fmt):
        return list(iter_unpack('<'+fmt,data[label]))
    def name(text):
        return text.split(b'\0')[0].decode('ascii')
    samples=records('shdr','20s5IBbHH')
    patches=records('phdr','20sHHHIII')
    inst=records('inst','20sH')
    zones=records('ibag','HH')
    gen=records('igen','Hh')
    assert len(inst)==len(patches)
    assert records('pgen','HH')[:-1]==[(41,i) for i in range(len(inst)-1)]
    assert len(data['pmod'])==len(data['imod'])==10
    used={}
    for i,(label,program,bank,bag,*_) in enumerate(patches[:-1]):
        assert bag==i and inst[i][0]==label
        key=(bank,program)
        if key not in lengths:continue
        parts=[]
        coverage=set()
        for j in range(inst[i][1],inst[i+1][1]):
            g=dict(gen[zones[j][0]:zones[j+1][0]])
            assert set(g)<={34,36,37,38,43,48,53,54,56} and g.get(54,0) in (0,1)
            lo,hi=g[43]&255,(g[43]>>8)&255
            notes=[k for k in lengths[key] if lo<=k<=hi]
            if not notes:continue
            assert not coverage.intersection(notes)
            coverage.update(notes)
            title,a,b,ls,le,rate,root,corr,link,mono=samples[g[53]]
            assert mono==1 and corr==0 and link==0
            fixed=g.get(56,100)==0
            loop=(ls-a,le-a) if g.get(54) else ()
            release=2**(g[38]/1200)
            def speed(k):return 1. if fixed else 2**((k-root)/12)
            assert max(speed(k)*rate for k in notes)<=60000,(key,root,max(notes))
            if not loop:
                # A full mixer block of slack on both sides of note-off
                # plus padding for the interpolation filter.
                duration=max((lengths[key][k]+release+.060)*speed(k) for k in notes)
                b=min(b,a+ceil(rate*duration)+128)
            wave=array('h')
            wave.frombytes(data['smpl'][2*a:2*b])
            if sys.byteorder!='little':wave.byteswap()
            if fixed and not loop:
                # Only discard silence within two quantization steps of the tail
                # after the percussion transient and a short guard interval.
                last=len(wave)-1
                while last>0 and abs(wave[last]-wave[-1])<=2:last-=1
                del wave[last+rate//30+128:]
            sample=Sample(name(title),wave,root,corr,loop,rate)
            parts.append(Zone(sample,lo,hi,attack=2**(g[34]/1200),release=release,
                              attenuation=g[48],fixed=fixed,loop=bool(loop),
                              decay=2**(g[36]/1200) if 36 in g else 0,sustain=g.get(37,0)))
        assert coverage==set(lengths[key])
        used[key]=(name(label),parts)
    assert used.keys()==lengths.keys()
    write_bank(dest,'IslandWalker 64 - cartridge',used)

if __name__=='__main__':
    # An old set of scores under the new shared bank can select missing
    # instruments. Keep comparisons outside the default cartridge tree.
    out=BASE/'build'/'islesound'/'classic'
    scores=[]
    for name in TRACKS:
        path=out/'cart'/(name+'.mid')
        merge(library('music')/path.name,path)
        scores.append(path)
    compact_bank(library('music')/'IslandWalker64.sf2',out/'IslandWalker64.sf2',scores)
    print('Classic bank and scores staged in',out,'(make music builds the game soundtrack)')
