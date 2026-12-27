"""Read the music instrument directory from a user-supplied Stadium cartridge.

File layout follows 373A0.c and libnumus/player.c in the decompilation
project. USA Rev 2 places the audio directory earlier than USA Rev 0.
Neither the input ROM nor its program code is included in the N64 build.
"""
from dataclasses import dataclass
from pathlib import Path
from library import library
from struct import unpack_from
from zipfile import ZipFile
import sys

def u32(data,where):
    return unpack_from('>I',data,where)[0]

def yay0(data,where):
    magic,total,links,payload=unpack_from('>4s3I',data,where)
    if magic!=b'Yay0' or total>0x100000 or not 16<=links<=payload:
        raise ValueError('Bad Yay0 stream')
    ctrl=where+16
    links+=where
    payload+=where
    out=bytearray()
    bits=0
    while len(out)<total:
        if not bits:
            mask=u32(data,ctrl)
            ctrl+=4
            bits=32
        bits-=1
        if mask>>bits&1:
            out.append(data[payload])
            payload+=1
        else:
            run=unpack_from('>H',data,links)[0]
            links+=2
            dist=1+(run&4095)
            span=run>>12
            if span:span+=2
            else:
                span=data[payload]+18
                payload+=1
            if len(out)<dist or len(out)+span>total:raise ValueError('Bad back-reference')
            for _ in range(span):out.append(out[-dist])
    return bytes(out)

def read_rom(path):
    if path.suffix.lower()=='.zip':
        with ZipFile(path) as z:
            name=next(s for s in z.infolist() if s.filename.lower().endswith('.z64') and s.file_size==33554432)
            data=z.read(name)
    else:data=path.read_bytes()
    if data[:4]!=b'\x80\x37\x12\x40' or data[59:63]!=b'NPOE':raise ValueError('Expected a US Stadium Z64')
    return data

def music_bank(data):
    # Find a complete archive header with a matching embedded bank, instead
    # of assuming absolute ROM offsets from a different revision.
    for start in range(0x1000000,len(data)-0x1000,4096):
        size,first,second,*others=unpack_from('>7I',data,start)
        if first!=32 or start+size>len(data) or not first<second<size:continue
        base=start+first
        ctl,tbl,n=unpack_from('>3I',data,base)
        if not 0<n<512 or not 12+4*n<=ctl<tbl<second-first:continue
        if data[base+ctl:base+ctl+4]!=b'Yay0':continue
        raw=yay0(data,base+ctl)
        if not raw.startswith(b'N64 PtrTablesV2'):continue
        waves=base+tbl
        end=base+u32(data,base+12)
        if not waves<end<=start+second:raise ValueError('Invalid wave directory')
        return raw,data[waves:end],start
    raise ValueError('Cannot identify music bank')

@dataclass
class Wave:
    index:int
    pcm:list
    shift:int
    tune:int
    loop:tuple
    state:tuple

def decode_vadpcm(stream,coeffs):
    """N64 4-bit, order-2 VADPCM. A frame holds two predicted vectors."""
    if len(stream)%9:raise ValueError('Short VADPCM frame')
    pcm=[]
    older=newer=0
    for start in range(0,len(stream),9):
        shift,mode=divmod(stream[start],16)
        if mode>=len(coeffs) or shift>12:raise ValueError('Invalid VADPCM frame header')
        a,b=coeffs[mode]
        for offset in (start+1,start+5):
            residual=[]
            for octet in stream[offset:offset+4]:
                for nibble in (octet>>4,octet&15):
                    residual.append(((nibble^8)-8)<<shift)
            for i,x in enumerate(residual):
                acc=a[i]*older+b[i]*newer
                for j in range(i):acc+=residual[j]*b[i-j-1]
                pcm.append(min(32767,max(-32768,x+(acc>>11))))
            older,newer=pcm[-2:]
    return pcm

def waves(data):
    ctl,tbl,_=music_bank(data)
    count,base,detune,waves=unpack_from('>4I',ctl,32)
    assert tbl[:15]==b'N64 WaveTables ' and count==83
    for i in range(count):
        desc=u32(ctl,waves+4*i)
        pos,length,kind,flags,repeat,book=unpack_from('>IIBB2xII',ctl,desc)
        if kind!=0 or flags!=0 or pos+length>len(tbl):raise ValueError('Bad instrument')
        order,n=unpack_from('>II',ctl,book)
        assert order==2 and 0<n<=16
        coeffs=[(unpack_from('>8h',ctl,book+8+j*32),unpack_from('>8h',ctl,book+24+j*32)) for j in range(n)]
        decoded=decode_vadpcm(tbl[pos:pos+length],coeffs)
        shift=unpack_from('>b',ctl,base+i)[0]
        tune=unpack_from('>b',ctl,detune+4*i)[0]
        loop=state=()
        if repeat:
            a,b,repeats=unpack_from('>III',ctl,repeat)
            assert 0<=a<b<=len(decoded) and repeats==0xffffffff
            loop=(a,b)
            state=unpack_from('>16h',ctl,repeat+12)
        yield Wave(i,decoded,shift,tune,loop,state)


# The pointer table only names the bank. These are audition labels, not
# names claimed to be stored in the ROM. Preserve the original index order.
LABELS="""String A|String B|String C|String D|Low strings|String high|String upper|Crash|Reed E|Reed high
Soft kick|Picked bass|Closed hat|Open hat|Kit snare|Bright brass|Brass low|Short horn|Deep kick|Low brass
Bass reed|Bright horn|Tick|Wash|Air flute|French horn|High horn|Trumpet|Horn high|Wood mallet
Nasal reed|Rim snare|Snare roll|Shaker|Timpani|Brass stab|Tremolo string|Bass trombone|Bowed bass|Cello
Tutti strings|Struck bell|String pluck|Muted guitar|Mellow horn|Trumpet high|Bright pluck|Round mallet|Legato flute|Warm strings
Round reed|Nylon string|Pizzicato|Pizz bass|Pizz cello|Soft mallet|Recorder|Piccolo|March snare|Pipe
Low timpani|High pipe|Metal wash|Chime|Claves|Triangle|Bell|High tap|High string|Plucked harp
Nylon guitar|Hat short|Hat long|Snare soft|Bell mallet|Side stick|Electric bass|Bell tree|Square reed|Tenor sax
Baritone sax|Tom hit|Synth bass""".replace('\n','|').split('|')

def checked_samples(data):
    from audio.soundfont import Sample
    bank=[]
    for wave in waves(data):
        if wave.loop:
            # The cartridge stores the history of the exact codec block
            # containing the loop head. This is a lossless decoder check.
            k=wave.loop[0]&~15
            if tuple(wave.pcm[k:k+16])!=wave.state:
                raise ValueError(f'Loop history mismatch in instrument {wave.index}')
        # libmus uses (basenote-48)+cents/100 as pitch offset. Map its
        # C=48 normal speed to MIDI C5. Some patches have octave doubles.
        key=72-wave.shift-wave.tune/100
        s=Sample('%02d %s'%(wave.index,LABELS[wave.index]),wave.pcm,round(key),
                 round((round(key)-key)*100),wave.loop)
        bank.append((wave,s))
    return bank

def export(path):
    from audio.soundfont import write_bank,Zone,wav
    from zipfile import ZIP_DEFLATED
    from csv import writer
    from io import StringIO
    out=library('music')/'Stadium'
    out.mkdir(parents=True,exist_ok=True)
    data=read_rom(path)
    bank=checked_samples(data)
    assert len(bank)==len(LABELS)==83
    print('Music directory',hex(music_bank(data)[2]),'version',data[63],
          'loop states checked',sum(bool(s.loop) for _,s in bank))
    rows=StringIO()
    table=writer(rows,lineterminator='\n')
    table.writerow(['Slot','Program (1-128)','Listening label','Rate','Samples','Start','End (exclusive)',
                    'Bank shift','Bank cents','SF2 key','SF2 pitch correction'])
    programs={}
    with ZipFile(out/'Stadium-samples.zip','w',ZIP_DEFLATED) as archive:
        for w,s in bank:
            table.writerow([w.index,w.index+1,LABELS[w.index],s.rate,len(s.pcm),*(s.loop or ('','')),
                            w.shift,w.tune,s.root,s.correction])
            file=s.name.replace(' ','-')+'.wav'
            archive.writestr(file,wav(s))
            programs[0,w.index]=(s.name,[Zone(s,release=.16 if w.loop else .8)])
        archive.writestr('Index.csv',rows.getvalue())
    (out/'Index.csv').write_text(rows.getvalue(),encoding='ascii')
    write_bank(out/'Stadium-83.sf2','Stadium BGM - 83 source slots',programs)

if __name__=='__main__':
    export(Path(sys.argv[1]))
