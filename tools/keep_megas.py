"""Index the supplied visual references by the full IslandWalker form index."""
import json
from hashlib import sha256
from argparse import ArgumentParser
from pathlib import Path
from zipfile import ZipFile
from keep_models import KEEP, WORK, same_or_new

# Explicit allow list. Other files in Downloads are unrelated.
SOURCES = {
    502:(6,"Charizard X"),503:(6,"Charizard Y"),504:(3,"Venusaur"),505:(9,"Blastoise"),
    506:(15,"Beedrill"),507:(18,"Pidgeot"),508:(26,"Raichu X"),509:(26,"Raichu Y"),
    510:(36,"Clefable"),511:(65,"Alakazam"),512:(71,"Victreebel"),513:(80,"Slowbro"),
    514:(94,"Gengar"),516:(121,"Starmie"),517:(127,"Pinsir"),518:(130,"Gyarados"),
    519:(142,"Aerodactyl"),520:(149,"Dragonite"),521:(150,"Mewtwo X"),522:(150,"Mewtwo Y"),
    523:(154,"Meganium"),524:(160,"Feraligatr"),525:(181,"Ampharos"),526:(208,"Steelix"),
    527:(212,"Scizor"),528:(214,"Heracross"),529:(227,"Skarmory"),530:(229,"Houndoom"),
    531:(248,"Tyranitar"),532:(282,"Gardevoir"),534:(319,"Sharpedo"),535:(323,"Camerupt"),
    536:(334,"Altaria"),538:(358,"Chimecho"),542:(448,"Lucario"),543:(448,"Lucario Z"),
    544:(475,"Gallade"),545:(478,"Froslass"),546:(687,"Malamar"),547:(689,"Barbaracle"),
    548:(691,"Dragalge"),549:(870,"Falinks"),
}

def main():
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("sources",nargs="?",type=Path,default=Path.home()/"Downloads")
    cli.add_argument("--check",action="store_true")
    args=cli.parse_args()
    records=[]
    for iw,(dex,mon) in SOURCES.items():
        file=f"Mega/{iw}.zip"
        if args.check:
            src=KEEP/file
        else:
            src,=args.sources.glob(f"Nintendo Switch - Pokemon Legends_ Z-A - Pokemon (*) - #{dex:04d} Mega {mon}.zip")
        with ZipFile(src) as z:
            dae,=(k for k in z.namelist() if k.lower().endswith(".dae"))
            assert z.testzip() is None,src.name
        data=src.read_bytes()
        if not args.check:
            same_or_new(KEEP/file,data)
            same_or_new(WORK/file,data)
        records.append(dict(islandwalker=iw,national=dex,reference=mon,file=file,
                            retained_for_later=dex>493,scene=dae,size=len(data),sha256=sha256(data).hexdigest()))
    manifest=KEEP/'Mega/manifest.json'
    if args.check:
        assert json.loads(manifest.read_text())==records
    else:
        same_or_new(manifest,(json.dumps(records,indent=2)+"\n").encode())
    print(f"{len(records)} reference archives, {sum(r['national']<=493 for r in records)} with base model sources.")

if __name__=='__main__':
    main()
