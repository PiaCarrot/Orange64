"""Read selected tone maps from the supplied Aqua Star 1 archive.

Run with the path to the zip to rebuild art/coast.bin. Other art tools
can then use the compact archive without any dependency on Pillow.
"""
from pathlib import Path
import sys
import zlib
import struct

ART=Path(__file__).resolve().parents[1]/'art'
SOURCES={'stone':'1885FE2F','sand':'268B518A','grass':'28D73D4B',
         'wave':'3BDD98B2','lip':'4BFFE65B','foam':'63D82AE','grain':'79D9C8CF'}
def save(source):
    from io import BytesIO
    from zipfile import ZipFile
    from PIL import Image
    data=bytearray()
    with ZipFile(source) as z:
        for name,code in SOURCES.items():
            f=next(p for p in z.namelist() if Path(p).name==code+'_c.png')
            img=Image.open(BytesIO(z.read(f))).convert('RGB')
            assert img.width==32 and img.height in (16,32)
            # Only the value pattern survives. Preserve the exact shape of
            # the grass border in the lip tile with the color difference.
            raw=[(g-r if name=='lip' else 3*r+6*g+b) for r,g,b in img.getdata()]
            lo,hi=min(raw),max(raw)
            sample=bytes(round((r-lo)*255/(hi-lo)) for r in raw)
            print(name,code,img.size)
            data.extend(sample*(32//img.height))
    (ART/'coast.bin').write_bytes(zlib.compress(data,9))

def read():
    raw=zlib.decompress((ART/'coast.bin').read_bytes())
    assert len(raw)==len(SOURCES)*1024
    return {key:raw[j*1024:(j+1)*1024] for j,key in enumerate(SOURCES)}

if __name__=='__main__':
    save(sys.argv[1])
else:
    data=read()
    def sample(key,x,y):
        return data[key][(int(y)%32)*32+int(x)%32]/255.
