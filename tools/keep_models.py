"""Preserve the user's untouched native character records before conversion.

Run after pbr_archives.py. No reduction, frame sampling, re-encoding or
palette edits happen here. Conversions work on copies under the archive’s build directory.
Running again validates earlier snapshots and refuses to replace changed data.
"""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
from library import library
from zipfile import ZipFile
import json
from stadium_models import read_rom, read_stadium2, gs_segment, island_species, SPECIES, JOHTO
from cry_bank import SPECIES as IW_DEX
from creatures.wingull import ARCHIVE

ROOT=Path(__file__).resolve().parents[1]
KEEP=library('reference/Full-Poly')
WORK=library('build/model-sources')


def same_or_new(path,data):
    path.parent.mkdir(exist_ok=True,parents=True)
    if path.is_file():
        if path.read_bytes()!=data:
            raise ValueError(f"{path} differs. Leaving previous snapshot untouched.")
    else:
        with path.open("xb") as fp:fp.write(data)


def check(working=False):
    records=json.loads((KEEP/"inventory.json").read_text(encoding="utf-8"))
    for item in records:
        for folder in ([KEEP,WORK] if working else [KEEP]):
            name=folder/item["file"]
            assert name.stat().st_size==item["size"] and sha256(name.read_bytes()).hexdigest()==item["sha256"],name
    print(f"Verified {len(records)} records for {len({i['national'] for i in records})} species"
          f" ({sum(i['size'] for i in records):,} original bytes).")


def main():
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("sources",nargs="?",type=Path,default=Path.home()/"Downloads")
    cli.add_argument("--pbr",type=Path,default=library('build/pbr'))
    cli.add_argument("--check",action="store_true")
    args=cli.parse_args()
    if args.check:
        check()
        return
    labels={**SPECIES,**JOHTO}
    records=[]
    def write(dex,iw,source,filename,data):
        same_or_new(KEEP/filename,data)
        same_or_new(WORK/filename,data)
        records.append(dict(national=dex,islandwalker=iw,source=source,file=filename,
                            size=len(data),sha256=sha256(data).hexdigest()))
    one=args.sources/"Pokemon Stadium (USA).zip"
    two=args.sources/"Pokemon Stadium 2 (USA).zip"
    a=read_rom(one)
    b=read_stadium2(two)
    assert a[63]==0
    for dex in range(1,252):
        iw=island_species(dex)
        folder="Stadium" if dex<=151 else "Stadium-2"
        prefix=f"{folder}/{dex:03}-{labels[dex]}"
        if dex<=151:
            write(dex,iw,one.name,prefix+".model",gs_segment(a,0x920000,dex))
            start=0x70d3a0+(dex-1)*0xb90
            write(dex,iw,one.name,prefix+".moves",a[start:start+0xb90])
        else:
            write(dex,iw,two.name,prefix+".model",gs_segment(b,0x27ed000,dex+1))
            write(dex,iw,two.name,prefix+".motion",gs_segment(b,0x2d7d000,dex+1))
        write(dex,iw,two.name,f"Stadium-2/{dex:03}-{labels[dex]}.moves",gs_segment(b,0x1718000,dex))
    for iw,dex in IW_DEX.items():
        if not 252<=dex<=493:continue
        records_for_dex=sorted(args.pbr.glob(f"{dex:03}-*.sdr"))
        if not records_for_dex:raise FileNotFoundError(f"Expected models for {dex}")
        for f in records_for_dex:
            write(dex,iw,"Pokemon Battle Revolution (USA).zip","Battle-Revolution/"+f.name,f.read_bytes())
    source_file=args.sources/ARCHIVE
    if source_file.is_file():
        with ZipFile(source_file) as z:
            assert any(n.endswith(".dae") for n in z.namelist())
        write(278,254,ARCHIVE,"Wingull/278-original.zip",source_file.read_bytes())
    same_or_new(KEEP/"inventory.json",(json.dumps(records,indent=2)+"\n").encode())
    check(working=True)


if __name__=="__main__":
    main()
