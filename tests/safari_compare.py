"""Check the N64 rules with the user's original Safari routines."""
from damage_compare import original_runner
import argparse
from pathlib import Path
import re
import struct
import subprocess
from tempfile import TemporaryDirectory

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--original", type=Path,required=True)
    ap.add_argument("--emulator", type=Path,default=Path.home()/"vibeemu")
    ap.add_argument("--exe",type=Path,default=Path("build/test_safari"))
    opt=ap.parse_args()
    rows=[line.split(b"|") for line in subprocess.check_output([opt.exe,"--rows"]).splitlines()]
    assert len(rows)==552*9
    with TemporaryDirectory() as tmp:
        actual=original_runner(opt.original,opt.emulator,Path(tmp))(rows)
    assert len(rows)==len(actual)
    for i,((raw,result),received) in enumerate(zip(rows,actual)):
        expected=[i,*map(int,result.split())]
        assert list(map(int,received.split()))==expected,(i,raw,expected,received)
    labels=(opt.original/"pokeiw.sym").read_text()
    hit=re.search(r"^([0-9a-f]+):([0-9a-f]+) CheckCaptureShake\.safari_thresholds$",labels,re.M|re.I)
    bank,addr=(int(x,16) for x in hit.groups())
    source=(opt.original/"pokeiw.gbc").read_bytes()
    original=struct.unpack_from("<21H",source,bank*0x4000+addr%0x4000)
    table=Path("src/battle_safari.inc").read_text().split("safari_thresholds[21]={",1)[1].split("}",1)[0]
    assert tuple(map(int,re.findall(r"\d+",table)))==original
    print("GBC matched",len(rows),"Safari cases with nine outputs each plus all 21 shake thresholds.")

if __name__=="__main__":
    main()
