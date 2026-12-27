"""Check both measurement systems and every native-size Pokédex description."""
from pathlib import Path
import struct
font=Path('art/dialogue.bin').read_bytes()

def measure(s,b=0):
    def code(c):
        assert 32<=ord(c)<128 or c=="é", c
        return 127 if c=="é" else ord(c)
    return sum(font[(96*b+code(c)-32)*8+6] for c in s)

def lines(text,limit):
    result=[]
    line=''
    for word in text.split():
        x=(line+' '+word).strip()
        if measure(x)>limit:
            result.append(line)
            line=word
        else:line=x
    return result+[line]

bank=Path('filesystem/info.bin').read_bytes()
magic,moves,abilities,count=struct.unpack_from('>4s3H',bank)

def entries():
    for i in range(count):
        off,size,cat=struct.unpack_from('>HBB',bank,16+4*(moves+abilities+i))
        info=bank[16*off:16*off+size]
        h,w,ft,lb=struct.unpack_from('>4H',info)
        yield (i+1,info[8:8+cat-1].decode(),info[8+cat:-1].decode(),
                f"{h//10}.{h%10} m      {w//10}.{w%10} kg",
                f"{ft//100} ft {ft%100} in     {lb//10}.{lb%10} lb")

assert magic==b'IWI1' and count==552
# The side-by-side lesson cards use the smaller of the move help boxes.
for i in range(moves):
    off,size,cat=struct.unpack_from('>HBB',bank,16+4*i)
    text=bank[16*off:16*off+size-1].decode()
    wrapped=lines(text,136)
    assert not cat and len(wrapped)<=5 and all(measure(s)<=136 for s in wrapped), (i+1,text)

longest=0
for n,category,text,metric,us in entries():
    assert measure(category,True)<=144, (n,category)
    assert measure(metric)<=144 and measure(us)<=144, (n,metric,us)
    body=lines(text,144)
    longest=max(longest,len(body))
    assert len(body)<=7 and all(measure(s)<=144 and len(s.encode())<72 for s in body), (n,body)
assert measure('New Pokédex entry',True)+33+6+measure('Caught  400 / 400')<=306
assert measure('New form registered',True)+33+6+measure('Caught  400 / 400')<=306
assert measure('C-Up List   Z Units   C Rotate')+14+26+measure('Cry')<=239
assert measure('C-Up Cry     Z Units     C Rotate')+14+26+measure('Next')<=292
print(f'Dex text fits all {count} entries, up to {longest} lines, metric and US.')
