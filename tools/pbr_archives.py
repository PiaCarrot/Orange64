"""Convert only the requested local Battle Revolution model archives.

Read directly from the supplied Zstd RVZ (or a local folder of pkx_NNN.fsys).
This is an offline authoring step. It never ships Wii files on the cartridge.
The FSYS layout follows the supplied decomp's GSfsys.hpp / GSfsys.cpp.
"""
from pathlib import Path
from argparse import ArgumentParser
from struct import unpack_from
from cry_bank import SPECIES
from pbr_source import Disc, u32


def lzss(raw):
    if raw[:4]!=b'LZSS' or len(raw)!=u32(raw,8):raise ValueError("Expected LZSS block")
    size=u32(raw,4)
    if size>16*1024*1024:raise ValueError("Unexpected model size")
    # Preceding 4K of zeros models the initial ring. Overlapping copies
    # may refer to a byte just emitted by the same run.
    out=bytearray(4096)
    cursor=16
    stop=size+4096
    while len(out)<stop:
        bits=raw[cursor]
        cursor+=1
        for _ in range(8):
            if bits&1:
                out.append(raw[cursor])
                cursor+=1
            else:
                lo,hi=raw[cursor],raw[cursor+1]
                cursor+=2
                pos=lo+((hi&0xf0)<<4)
                back=((len(out)-18-pos-1)&4095)+1
                for _ in range((hi&15)+3):out.append(out[-back])
            if len(out)>=stop:break
            bits>>=1
    if len(out)!=stop:raise ValueError("LZSS stream exceeds header")
    return bytes(out[4096:])


def files(data):
    if data[:4]!=b"FSYS" or len(data)!=u32(data,32):raise ValueError("Broken FSYS")
    table=u32(data,u32(data,24))
    for i in range(u32(data,12)):
        at=u32(data,table+4*i)
        code,loc,size,flags,_,bytes_=unpack_from(">6I",data,at)
        if code>>8&255!=4:continue
        compressed=flags>>31
        raw=data[loc:loc+(bytes_ if compressed else size)]
        body=lzss(raw) if compressed else raw
        if len(body)!=size:raise ValueError("Incorrect SDR length")
        yield body


def main():
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("source",type=Path)
    cli.add_argument("--out",type=Path,default=Path("build/pbr"))
    cli.add_argument("--only",type=int,nargs="+")
    args=cli.parse_args()
    disc=None if args.source.is_dir() else Disc(args.source)
    args.out.mkdir(exist_ok=True,parents=True)
    total=0
    for iw,dex in sorted(SPECIES.items()):
        if not 252<=dex<=493 or args.only and dex not in args.only:continue
        name=f"pkx_{dex:03}.fsys"
        source=disc.asset(name) if disc else (args.source/name).read_bytes()
        count=0
        for i,body in enumerate(files(source)):
            (args.out/f"{dex:03}-{i}.sdr").write_bytes(body)
            count+=1
        if not count:raise ValueError(name)
        print(f"{dex:03} (IW {iw}), {count} variants")
        total+=count
    print(f"{total} local model records.")


if __name__=="__main__":
    main()
