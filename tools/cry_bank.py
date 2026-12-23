"""Pack the supplied recordings into the cartridge's mono cry bank.

Run with Python 3 and FFmpeg in WSL:
    /usr/bin/python3 tools/cry_bank.py /path/to/cries-main.zip
Keep the legacy recording for every species that has one. The remaining
base species use their own national numbers in the supplied latest folder.
Pass --check to compare a fresh conversion with the existing bank.
"""
import argparse
import math
import subprocess
import sys
from array import array
from pathlib import Path
from struct import pack_into, unpack_from
from tempfile import TemporaryDirectory
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
# Index by IslandWalker's base IDs, not Orange Dex display numbers. Mew
# and Unown occur at the very end of the source's base species, and only
# selected Hoenn and later species exist here. Legacy files use National
# numbers. There are no legacy recordings for generations after Gen V.
_NATIONAL = (
    0, *range(1,151), *range(152,201), *range(202,252),
    # Poochyena through Latios (IW 250..302).
    261,262,263,264,278,279,280,281,282,285,286,290,291,292,298,
    304,305,306,318,319,320,321,322,323,325,326,327,328,329,330,
    333,334,335,336,349,350,352,353,354,355,356,357,358,360,361,
    362,363,364,365,369,370,380,381,
    # Shinx through Rotom (303..342), then seven Unova species.
    403,404,405,420,421,424,429,430,433,438,439,440,441,446,447,448,
    453,454,455,456,457,458,461,462,463,464,465,466,467,468,469,
    470,471,472,473,474,475,477,478,479,597,598,618,624,625,570,571,
)
assert len(_NATIONAL)==350 and _NATIONAL[254]==278 and _NATIONAL[303]==403
SPECIES = {**dict(enumerate(_NATIONAL[1:],1)),413:489,414:490,417:151,418:201}
RATE = 22050
DIRECTORY = 16*(1+max(SPECIES))
TARGET = 3920


def decode(archive, species, collection='legacy'):
    ogg = archive.read(f'cries-main/cries/pokemon/{collection}/{species}.ogg')
    command = [
        'ffmpeg','-nostdin','-hide_banner','-v','error','-threads','1',
        '-filter_threads','1','-cpuflags','0','-fflags','+bitexact',
        '-flags','+bitexact','-i','pipe:0','-map','0:a:0','-ac','1',
        '-ar',str(RATE),'-f','f32le','pipe:1',
    ]
    if ogg.startswith(b'OggS'):
        pos = ogg.index(b'\x01vorbis')
        frequency = unpack_from('<I',ogg,pos+12)[0]
        granule = unpack_from('<Q',ogg,ogg.rindex(b'OggS')+6)[0]
        count = (granule*RATE + frequency//2)//frequency
        pcm = subprocess.run(command,input=ogg,stdout=subprocess.PIPE,check=True).stdout
    elif collection == 'latest' and species in (808,809) and ogg.startswith(b'\xff\xfb') and b'Xing' in ogg[:64]:
        # Meltan and Melmetal's .ogg files contain MP3. FFmpeg needs a
        # seekable input for accurate Xing encoder padding removal.
        with TemporaryDirectory() as tmp:
            path = Path(tmp)/'cry.mp3'
            path.write_bytes(ogg)
            command[command.index('pipe:0')] = str(path)
            pcm = subprocess.run(command,stdout=subprocess.PIPE,check=True).stdout
        count = len(pcm)//4
    else:
        raise ValueError(f'Invalid {collection} recording for {species}')
    samples = array('f',pcm)
    if sys.byteorder != 'little':
        samples.byteswap()
    # A pipe decoder can return the final Vorbis block's trailing padding.
    # Trim that padding at the file's end granule, retaining the entire cry.
    if not 512 <= count <= len(samples) < count+4096:
        raise ValueError(f'Unexpected {collection} recording length for {species}')
    return samples[:count]


def level(samples):
    # Apply a gentle high shelf for metering only. A bright call needs a
    # little less gain than a low growl at the same unweighted RMS.
    low = 0.
    windows = []
    for start in range(0,len(samples),1102):
        block = samples[start:start+1102]
        energy = 0.
        for x in block:
            low += .36*(x-low)
            weighted = x+.72*(x-low)
            energy += weighted*weighted
        windows.append((energy,len(block)))
    # Ignore 50 ms windows more than 20 dB below the whole recording.
    gate = .01*sum(e for e,n in windows)/len(samples)
    active = [(e,n) for e,n in windows if e>gate*n]
    return math.sqrt(sum(e for e,n in active)/sum(n for e,n in active))


# Mono IMA WAV uses a 4-byte predictor header and 2 samples per byte.
# 256 bytes are 505 frames (~23 ms): one cache-line aligned PI read.
BLOCK = 256
SAMPLES = 1+2*(BLOCK-4)
STEPS = (7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,
         50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,
         253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,
         1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,
         3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,
         10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,
         27086,29794,32767)
CHANGE = (-1,-1,-1,-1,2,4,6,8)


def decompress(data):
    samples=[]
    for start in range(0,len(data),BLOCK):
        value,idx=unpack_from('<hB',data,start)
        samples.append(value)
        for byte in data[start+4:start+BLOCK]:
            for code in (byte&15,byte>>4):
                diff=STEPS[idx]*(2*(code&7)+1)>>3
                value=max(-32768,min(32767,value+(-diff if code&8 else diff)))
                idx=max(0,min(88,idx+CHANGE[code&7]))
                samples.append(value)
    return samples


def encode(samples):
    dc=sum(samples)/len(samples)
    values=[x-dc for x in samples]
    peak=max(map(abs,values))
    # Reserve a little headroom for the adaptive predictor.
    pcm=array('h')
    for i,x in enumerate(values):
        edge=min(1.,i/128,(len(values)-1-i)/240)
        fade=edge*edge*(3-2*edge)
        pcm.append(round(x*(30720/peak)*fade))
    command=['ffmpeg','-nostdin','-hide_banner','-v','error','-threads','1',
             '-filter_threads','1','-cpuflags','0','-fflags','+bitexact',
             '-f','s16le','-ac','1','-ar',str(RATE),'-i','pipe:0',
             '-c:a','adpcm_ima_wav','-block_size',str(BLOCK),'-trellis','3',
             '-flags','+bitexact','-f','wav','pipe:1']
    for _ in range(4):
        raw=pcm[:]
        if sys.byteorder!='little':
            raw.byteswap()
        wave=subprocess.run(command,input=raw.tobytes(),stdout=subprocess.PIPE,check=True).stdout
        data=wave[wave.index(b'data')+8:]
        assert len(data)==(len(values)+SAMPLES-1)//SAMPLES*BLOCK
        decoded=decompress(data)[:len(values)]
        if max(map(abs,decoded))<32767:
            break
        pcm=array('h',(round(v*.90) for v in pcm))
    assert max(map(abs,decoded))<32767
    gain=min(124,max(1,round(TARGET*256/level(decoded))))
    return data,gain,decoded


def validate(blob):
    """Match every base slot to its National number and exact ADPCM range."""
    from model_guide import NATIONAL
    assert unpack_from('>4sHHII',blob)==(b'IWC3',max(NATIONAL),RATE,len(blob),len(NATIONAL))
    spans = []
    for species,national in NATIONAL.items():
        key,gain,start,frames,dex,pad = unpack_from('>HHIIHH',blob,16*species)
        assert key==species and dex==national and not pad, (species,dex)
        assert 0<gain<=124 and 512<=frames<=0x7fffffff and start%16==0, species
        spans.append((start,start+(frames+SAMPLES-1)//SAMPLES*BLOCK))
    offset = DIRECTORY
    for start,end in sorted(spans):
        assert start==offset and end<=len(blob), (offset,start,end)
        offset = end
    assert offset==len(blob)
    return len(spans)


def bank(source):
    # The model reference already maintains the canonical map for the
    # later base species. Keep its dependency on SPECIES acyclic.
    from model_guide import NATIONAL
    output = bytearray(DIRECTORY)
    with ZipFile(source) as archive:
        files=set(archive.namelist())
        # Preserve the original bank order and its 353 recordings.
        for species,national in NATIONAL.items():
            folder='legacy' if species in SPECIES else 'latest'
            if folder=='latest':
                assert f'cries-main/cries/pokemon/legacy/{national}.ogg' not in files
            data,gain,pcm = encode(decode(archive,national,folder))
            pack_into('>HHIIH',output,16*species,species,gain,len(output),len(pcm),national)
            output.extend(data)
            weighted = level([x*gain>>8 for x in pcm])
            print(f'IW {species:3}  file {national:3}  {len(pcm):5} frames  {len(pcm)/RATE:.3f} s  '
                  f'gain {gain:3}  weighted RMS {weighted:.0f}')
    pack_into('>4sHHII',output,0,b'IWC3',max(NATIONAL),RATE,len(output),len(NATIONAL))
    validate(output)
    return output


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive',type=Path)
    parser.add_argument('--output',type=Path,default=ROOT/'filesystem/cries.bin')
    parser.add_argument('--check',action='store_true')
    args = parser.parse_args()
    payload = bank(args.archive)
    if args.check:
        if args.output.read_bytes()!=payload:
            raise SystemExit('The cry bank is out of date.')
    else:
        args.output.write_bytes(payload)
    print(f'{unpack_from(">I",payload,12)[0]} cries, {len(payload):,} bytes on cartridge')
