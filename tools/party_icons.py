"""Bake the user's party sheets into indexed menu graphics for IslandWalker 64.

Keep the 3D asset mappings, party save IDs and National numbers separate.
An entry identifies an exact source tile. No title-screen, battle or party
operation has to translate between these numbering schemes on the console.
"""
from pathlib import Path
from library import library
from hashlib import sha256
from functools import lru_cache
from collections import Counter
from struct import unpack_from, pack, pack_into
from io import BytesIO
import argparse
import json
import zlib
import numpy as np
from PIL import Image

from model_guide import roster, ROOT

ART=library('reference/Party-Icons')


def read_sheet(key):
    row=next(r for r in json.loads((ART/'manifest.json').read_text(encoding='utf8'))
             if r['file']==key+'.png')
    data=(ART/row['file']).read_bytes()
    if sha256(data).hexdigest()!=row['sha256']:
        raise ValueError(f"Unexpected {key} sheet. Check the original and tile layout.")
    if key=='Gen8':
        # The supplied PNG has an invalid embedded ICC profile checksum.
        # Leave the original bytes untouched and skip only that metadata.
        pos=8
        valid=bytearray(data[:pos])
        while pos<len(data):
            size,chunk=unpack_from('>I4s',data,pos)
            end=pos+12+size
            assert end<=len(data)
            if chunk!=b'iCCP':
                assert zlib.crc32(data[pos+4:end-4])==unpack_from('>I',data,end-4)[0]
                valid.extend(data[pos:end])
            pos=end
        data=BytesIO(valid).getvalue()
    return np.asarray(Image.open(BytesIO(data)).convert('RGBA'))


@lru_cache(None)
def sheet(key):
    data=read_sheet(key)
    size={'USUM':(5202,976),'Gen8':(419,479),'Gen9':(416,384),'ZA':(192,256)}
    assert data.shape[:2]==size[key],(key,data.shape)
    return data


@lru_cache(None)
def tile(key,index):
    source=sheet(key)
    if key=='USUM':
        # The upper grid is the full contrast palette. The bottom grid
        # repeats those designs in a second, slightly different palette.
        r,c=divmod(index,15)
        assert 0<=r<78
        data=source[33*r+1:33*(r+1),65*c+1:65*(c+1)].copy()
        data[np.all(data[:,:,:3]==[101,141,209],axis=2)]=0
    else:
        w,h=(40,30) if key=='Gen8' else (32,32)
        r,c=divmod(index,8 if key=='ZA' else 12)
        data=source[r*h:(r+1)*h,c*w:(c+1)*w].copy()
        data[data[:,:,3]<128]=0
    ext=np.nonzero(data[:,:,3])
    if not len(ext[0]):return None
    y,x=ext
    return data[y.min():y.max()+1,x.min():x.max()+1]


# Source slots count left to right in the original sheets. The first two
# regions are contiguous apart from asymmetric art, female, cap and form
# alternates. The remaining regions are listed in IslandWalker's order.
EXTRA={3:1,6:2,9:1,15:1,18:1,19:1,20:1,25:9,26:1,27:1,28:1,35:1,36:1,
       37:1,38:1,39:1,40:1,50:1,51:2,52:1,53:1,61:1,62:1,65:1,74:1,75:1,
       76:1,80:1,88:1,89:2,94:1,99:1,103:1,105:1,115:1,127:1,130:1,142:1,
       150:2,159:1,173:1,174:1,181:1,186:1,201:45,208:1,212:1,214:1,215:1,
       216:1,229:1,248:1}
GEN8={383:72,384:71,387:30,388:31,389:32,402:57,403:56,404:58,405:59,
      406:55,415:130,416:131,438:111,439:112,440:115,441:117,442:116,
      443:123,444:124,445:129,446:122,447:110,448:113,449:114,450:121,
      451:118,452:119,453:120}
GEN9={390:93,391:94,392:73,393:76,394:75,395:77,396:107,397:113,398:29,
      399:30,400:31,401:74,465:135,466:132,467:133,468:134,483:136,492:146}
ZA={508:0,509:1,510:2,512:3,516:4,520:5,523:6,524:7,529:8,538:9,
    543:13,545:14,546:30,547:31,548:32,549:41}
HISUI=(*range(407,412),*range(454,465))
LOCAL={550:526,551:512}


def mapping():
    rows=list(roster())
    dex={}
    for begin,end,pos,limit in [(1,151,0,202),(152,251,210,367)]:
        for n in range(begin,end+1):
            dex[n]=pos
            pos+=1+EXTRA.get(n,0)
        assert pos==limit
    us={m['id']:dex[m['dex']] for m in rows[:418] if m['dex']<=251}
    us.update(enumerate((
        387,388,389,390,404,405,406,407,408,412,413,417,418,419,425,433,
        434,435,451,452,454,455,456,457,460,461,462,463,464,465,468,469,
        473,474,487,488,494,495,496,498,499,500,501,506,507,508,510,511,
        512,516,517,530,532),250))
    us.update(enumerate((
        572,573,574,595,596,602,608,609,612,617,618,619,620,626,627,628,
        634,635,636,637,638,639,643,644,645,646,647,648,650,651,653,654,
        655,656,657,658,659,662,663,664),303))
    us.update(enumerate((
        816,817,841,849,850,778,779,989,990,992,993,1001,960,961,984,
        985,1017,1018,976,977,978,1006,1007,1008,1061,1062,1059,1060,
        1045,1046,1047,1116,1092,1093,1077,1078,1067,1068,1114,1119),343))
    us.update({385:986,386:987,412:1149,413:681,414:682,490:1063,491:1064,
               494:667,495:669,496:668,497:666,498:665,499:979,500:1115,501:597,
               502:7,503:8,504:3,505:12,506:19,507:23,511:98,513:117,514:135,
               515:160,517:173,518:177,519:190,521:199,522:200,525:243,
               526:317,527:322,528:325,530:343,531:363,532:409,533:436,
               534:453,535:458,536:470,537:497,539:509,540:531,541:533,
               542:629,544:660,552:1150})
    for m in rows[419:437]:
        us[m['id']]=us[m['parent']]+1
    out={}
    for key,src in [('USUM',us),('Gen8',GEN8),('Gen9',GEN9),('ZA',ZA)]:
        for i,k in src.items():
            assert i not in out and tile(key,k) is not None
            out[i]=(key,k)
    for m in rows:
        i=m['id']
        if i in out:continue
        if i in HISUI:out[i]=('Hisui',i)
        else:
            assert m['group'] in ('Crystal','Valencia','Partners') or i in (*LOCAL,489)
            out[i]=out[LOCAL.get(i,m['parent'])]
    assert set(out)==set(range(1,553))
    return out


def rgb555(values):
    v=np.asarray(values).astype('i4')
    return np.stack([(v>>j)&31 for j in (11,6,1)],-1)*255//31


def from_game(i,back=False):
    # Direct export from IslandWalker's GBC front/back tiles + paired ink
    # palettes. These source records stay available after the model has
    # replaced the corresponding portrait on the cartridge.
    raw=(ART/'IslandWalker'/f'{i}.ci4').read_bytes()
    w,h,s,t,pos=unpack_from('>4BI',raw,80 if back else 64)
    assert w<=s-2 and h<=t-2 and pos+s*t//2<=len(raw)
    px=np.frombuffer(raw[pos:pos+s*t//2],dtype=np.uint8)
    idx=np.stack([px>>4,px&15],1).reshape(t,s)[1:h+1,1:w+1]
    pal=np.frombuffer(raw[:64],dtype='>u2').reshape(2,16).astype('i4')
    return idx,rgb555(pal[:,:5])


@lru_cache(None)
def directory(name):
    data=(ROOT/'filesystem'/(name+'.bin')).read_bytes()
    tag,count,limit,offset,v=unpack_from('>4sHHII',data)
    assert tag==b'IWM1' and v in (4,5,6,7,8) and limit>=553 and offset==16*(count+1)
    return data,offset


def samples(i,base=None):
    """Corresponding RGB texels from the same triangle in both palettes.

    Only open-eye material pages are needed. No pose stream is expanded.
    """
    from formats.monster_compact import _Page,_expand,_align,read_alias
    for bank in ('forms','mega','monsters','pbr'):
        if (bank=='mega' and i<502) or (bank=='monsters' and i==254):continue
        data,at=directory(bank)
        row,first=read_alias(data,at+2*i)
        if row:break
    else:
        _,pal=from_game(i)
        return pal[0,2:4],pal[1,2:4],np.ones(2)
    _,n,start,geom,_=unpack_from('>HHIII',data,16*row)
    buf=memoryview(data)[start:]
    nm=buf[5]
    field=unpack_from('>H',buf,12)[0]
    if field:
        body=_expand(buf[16:16+field],geom-16)
        store=16+_align(field)
    else:
        body=buf[16:geom]
        store=geom
    first_target=first+(n>1)
    if base:
        ix,choice=unpack_from('>BB',data,at+2*base)
        if ix!=row:return None
        first,first_target=choice,first
    assert first_target<n
    reg=[]
    alt=[]
    for k in range(nm):
        w,h=unpack_from('>HH',body,16*k)
        def read_page(q):
            addr,mode=unpack_from('>HH',buf,store+q*_align(nm*8)+k*8)
            p=16*addr-geom+store
            size=2*w*h
            length=_Page.encoded_size(mode,size)
            tex=_Page.read(bytes(buf[p:p+length]),mode,size)
            return np.frombuffer(tex.pixels,dtype='>u2').astype('i4')
        reg.append(read_page(first))
        alt.append(read_page(first_target))
    if not reg:return None
    orig,other=map(np.concatenate,(reg,alt))
    live=((orig&other)&1)>0
    if not live.any():return None
    keys,count=np.unique((orig[live].astype('i8')<<16)|other[live],return_counts=True)
    return rgb555(keys>>16),rgb555(keys&65535),count


# Small colour zones that don't survive a global closest-ink transfer.
# Prototype albedos, not section-wide tints. A common outline and whites
# stay legible on the highlighted party row and the dark storage grid.
LOCAL_INKS={
    469:'69bf48:70bd39:f05b84 f76d52:f15c83:71ba36',
    470:'8bce39:82ec41:fd6c99',
    471:'bbb5cc:4657b0:814970 d6f5fa:ffeba9:fff0a5 52c4ed:37aec7:ff9c33 f15a64:e32531:d14365',
    481:'a4a4bd:9be2fa:fc5873',482:'9c9eaf:93dbf8:eb4565',
    550:'a3a5b6:93dbf8:eb4565 9b84bc:8bcede:d44367',
    551:'ffdf35:e9781a:ff9a34 77cb55:a4a32a:ad255c f47973:b3a132:d04772',
    552:'535267:535267:535267 232330:232330:232330'
}


def dist(color):
    # Differences in chroma carry more weight than intensity so shadows
    # follow their parent hue, including the underbelly and wing undersides.
    c=np.asarray(color,dtype='f8')
    light=(c @ np.array([.32,.5,.18]))[:,None]
    return (c-light)*1.32+light*.55


def palette_for(i,pal):
    out=pal.astype('f8').copy()
    if i in LOCAL_INKS:
        q=np.array([[list(bytes.fromhex(k)) for k in row.split(':')]
                    for row in LOCAL_INKS[i].split()])
        before=q[:,0]
        after=q[:,1:]
        count=np.ones(len(q))
    else:
        bank=samples(i)
        if bank is None:return np.stack([pal,out],1)
        before,mapped,count=bank
        after=np.stack([before,mapped],1)
    diff=np.linalg.norm(dist(pal)[:,None]-dist(before),axis=2)
    pair=[]
    for color,d in zip(pal,diff):
        # Preserve common charcoal, fresh white, pupils and fine outlines.
        if color.max()<57 or color.min()>239 or (color.max()-color.min()<15 and color.max()<86):
            pair.append((color,color))
            continue
        choice=np.argmin(d-3*np.log(count))
        old=before[choice].astype(float)
        new=after[choice].astype(float)
        if i in LOCAL_INKS:
            ratio=np.clip((color@old)/max(1,old@old),.3,1.6)
            result=new*min(ratio,1)+(255-new)*max(0,ratio-1)
            if color.min()>197 and i not in (471,481,482,550):
                result=np.stack([color]*2)
        else:
            if np.array_equal(new[0],new[1]) or d[choice]>141:
                result=np.stack([color]*2)
            else:
                result=new+np.clip(color-old,-65,65)*.70
                result[0]=color
        pair.append(result)
    return np.asarray(pair).round().clip(0,255).astype(int)


# Hand-fit the sixteen Hisui portraits to the contrast of the 3DS icons.
# 0 transparent, 1 highlight, 2 light, 3 dark, 4 outline/detail.
HISUI_INKS={
    407:('efe2d5 f15fad 444267','fff7f7 6644a9 b0afce'),
    408:('ede6f6 a19fce 6c5c89','ffedb7 d5cb6d 988b43'),
    409:('ffdb9d d69546 55372a','e2d58a 889d42 533d34'),
    410:('ffd798 998077 553632','ffe2bc b69981 8e3e2a'),
    411:('f4f4ef c1bbcd 805532','eaffdc a2d760 804840'),
    454:('fff5de d5b888 dc5632','fff9dc d6c593 e5a339'),
    455:('ffe7af e55939 5f5759','ffefbf f2c353 6a6763'),
    456:('fff9dc cd8f44 e8442d','fff7da c59256 524647'),
    457:('ffe8a6 e49653 da422b','ffda95 de985c 4f4946'),
    458:('eadce0 ed60ac 4f4868','fff7f7 7041ad a7a2c1'),
    459:('ebdef6 b2a6d3 705788','f9efcc c7bc8c dba638'),
    460:('fff9f7 b4b4cd d63e55','fefafa bcb9d1 51b3e2'),
    461:('fef7f2 aaa5b1 d8445b','fffbfc bbb6cc 9155d6'),
    462:('f6eef5 b696d8 7aad5c','ffe7c8 deae76 b678bb'),
    463:('f9ecf1 d0b0d3 837a95','fff3d7 e2b375 a56ca5'),
    464:('ffe8ad ef70c6 a54291','fff0d6 84afd4 643ea4')
}


def portrait(i):
    idx,_=from_game(i)
    pair=np.array([[list(bytes.fromhex(c)) for c in ('000000 '+ink+' 232430').split()]
                   for ink in HISUI_INKS[i]],dtype=int).transpose(1,0,2)
    # Give the charcoal portions of Typhlosion and its flames distinct inks.
    if i==464:
        y,x=np.indices(idx.shape)
        idx[(idx==4)&(y<idx.shape[0]*.61)&(x<idx.shape[1]*.56)]=5
        pair=np.concatenate([pair,[[[59,47,80],[62,60,99]]]])
    return idx,pair


def merge_palette(idx,colors):
    # CI4 has fifteen opaque inks. On the small number of fan tiles with
    # more than fifteen, merge only the closest low-impact pair, measuring
    # both colour sets together rather than dropping the least common ink.
    counts=np.bincount(idx.ravel(),minlength=len(colors)).astype(float)
    colors=colors.astype(float)
    groups=np.arange(len(colors))
    while len(colors)>16:
        d=colors.reshape(len(colors),-1)
        weight=counts[:,None]*counts/(counts[:,None]+counts+1e-6)
        loss=((d[:,None]-d)**2).sum(2)*np.sqrt(weight)
        loss[np.tril_indices(len(colors))]=np.inf
        loss[0]=np.inf
        a,b=divmod(int(loss.argmin()),len(colors))
        n=counts[a]+counts[b]
        colors[a]=(counts[a]*colors[a]+counts[b]*colors[b])/n
        counts[a]=n
        counts=np.delete(counts,b)
        colors=np.delete(colors,b,axis=0)
        groups[groups==b]=a
        groups[groups>b]-=1
    return groups[idx].astype('uint8'),colors.round().astype(int)


# Fine markings such as eye highlights and a few
# isolated body colours differ substantially between sheet and model.
# Explicit pairs also keep the shiny choice visible at 5 bits per channel.
ACCENT={
    1:'7bce7b:9ad762 639c63:78ab41 6bad52:c2d53c 427339:616b21',
    4:'f79429:f9c134 d66342:d18b33 ad5242:a36831',
    7:'73c6f7:82cdf5 529c9c:478dda 8c5229:537336 bd6b21:6fa23c d68c29:88bf4b',
    46:'c67352:d6863a f79429:ffb74d f77bad:d48354 944a63:904629',
    58:'f79c42:f6d34a d67b4a:d8a844 efce84:ffe9a5 b56342:ae8339',
    118:'ef7352:f39740 bd4242:c06a39 ff9494:ffbc76',
    128:'b58c52:91be41 debd73:cbdd80 7b6352:7a8c52 9c846b:99b758',
    135:'ffef4a:c6e442 dec642:abd038 bd9c39:859b29',
    182:'7bc6f7:48dc69 4a84ce:35ae5d 63a5e7:41cc60 addeff:a0f9a5',
    183:'63bdf7:ffde21 4284ce:c49820 52a5e7:f1bf19 addeff:fff9ad',
    382:'427b73:c14337 4aa59c:e96930',
    391:'d3631d:41737b e84c6e:5262bd',  # Retain Gholdengo's hand-fit shiny highlights.
    398:'2299ff:59c9ff ff76d5:55a5ff',
    415:'ffd562:ed8541 b49c5a:ab5635 ffeeb4:ffd6a4 83735a:854431',
    418:'848484:325ab8 6b6b6b:29489c a5a5a5:5b83cd 525252:1e3980',
    466:'848484:56515a 525252:777276 a8a8a8:7b787b',
    467:'848484:56515a 525252:777276 a8a8a8:7b787b',
    468:'848484:56515a 525252:777276 a8a8a8:7b787b'
}


# The Valencian flowers share inks with eyes and cheeks on the USUM
# sheet. Restrict the changed pixels to the parts marked on each tile.
# Each entry maps the source ink to regular and shiny inks respectively.
PITCHER_INKS = """
    f7ef4a:ff9c29:ff9c29 f7e75a:ff9c29:ff9c29
    cebd52:cd6318:cd6318 cec66b:cd6318:cd6318
    a59452:ffcd4a:ffcd4a b5a539:ffcd4a:ffcd4a
    63ad4a:9dbd31:b43969 73bd5a:9dbd31:b43969
    8cce7b:d6e75a:d66b94 8cde73:d6e75a:d66b94
    427b42:638431:7b2152 4a9c4a:638431:7b2152
    f7b5b5:ffad84:de5284 f79cad:ffad84:de5284
    d68c9c:d67b52:9c3152 bd7b84:d67b52:9c3152"""
VALENCIA_INKS = {
    472: '7b94bd:7b94bd:4aca63 5a7394:5a7394:318c42',
    473: '6badc6:6badc6:ffad42 4a8494:4a8494:ef8421 426b73:426b73:bd6310',
    474: '6b8cce:6b8cce:ffb552 5a73a5:5a73a5:ef8421 425a84:425a84:bd6310',
    475: '84b539:84b539:e77b31 94f74a:94f74a:ffad4a 318421:318421:b56321 4ac631:4ac631:ef9429 52ef52:52ef52:ffb542',
    476: PITCHER_INKS, 477: PITCHER_INKS, 478: PITCHER_INKS,
    479: 'f77bad:ff5284:bd296b 944a63:941839:630831 bd637b:ce3152:841852 '
         'f79429:ff2942:ff9c31 c67352:c61021:d66b21 ad5a39:9c0818:ad5218',
    480: 'a54a4a:941839:630831 ef7b84:ff5284:bd296b bd6363:ce3152:841852 '
         'f79429:ff2942:ff9c31 d66342:c61021:d66b21 ad5a39:9c0818:ad5218',
}


def valencia_icon(i, data):
    pairs = {}
    for spec in VALENCIA_INKS[i].split():
        src,normal,shiny = spec.split(':')
        pairs[src] = normal, shiny
    # Centers of the one-pixel rings. A hole keeps the flower or cap ink.
    rings = {
        473: ((8,5), (13,4)),
        474: ((5,3), (7,7), (13,8), (16,3), (17,6)),
        475: ((5,3), (11,5)),
        479: ((11,2), (18,6)),
        480: ((12,3), (9,6), (14,6), (16,9)),
    }.get(i, ())
    h,w = data.shape[:2]
    idx = np.zeros((h,w),dtype='uint8')
    inks = {('000000','000000'):0}
    for y,x in np.argwhere(data[:,:,3] != 0):
        src = data[y,x,:3].tobytes().hex()
        pair = pairs.get(src, (src, src))
        if i == 472 and src in ('4a7b42','639c4a','9cce4a'):
            # Exactly two leaves get the brighter color.
            index = ('4a7b42','639c4a','9cce4a').index(src)
            if x < 5 or (x >= 7 and y <= 5):
                pair = (('bd5210','ad8410'),('ff8c21','efbd21'),('ffbd52','ffde63'))[index]
            else:
                pair = src, ('4a7310','84ad21','bdd642')[index]
        elif rings and src not in ('212121','525252'):
            bud = i == 473 and 5 <= x <= 16 and y < 9
            petal = i == 474 and y < 11 and src not in ('f7ad31','bd8c42')
            flower = i == 475 and y < 9 and src in ('bd2929','ef8463','e74a29')
            cap = i == 479 and (y < 4 or (x >= 16 and y < 9)) or i == 480 and y < 12
            if bud or petal or flower:
                dark = src in ('8c4a31','9c6352','bd2929')
                pair = ('d65a10','841852') if dark else ('ff9421','bd296b')
            if cap and src in ('f7d64a','bda542','f7de42','f7ad63','bd8452'):
                pair = 'ff5284', 'bd296b'
            if (bud or petal or flower or cap) and any(abs(x-u)+abs(y-v)==1 for u,v in rings):
                pair = ('ffbd31','ffbd31') if cap else ('bd1810','ffbd31')
        idx[y,x] = inks.setdefault(pair,len(inks))
    return merge_palette(idx,np.array([[list(bytes.fromhex(c)) for c in p] for p in inks]))


def reindex(i,data):
    if i in VALENCIA_INKS:
        return valencia_icon(i,data)
    rgb=data[:,:,:3].copy()
    live=data[:,:,3]>0
    pal,ix=np.unique(rgb[live],axis=0,return_inverse=True)
    idx=np.zeros(live.shape,dtype='uint8')
    idx[live]=ix.reshape(-1)+1
    pair=np.zeros((len(pal)+1,2,3),dtype=int)
    pair[1:]=palette_for(i,pal.astype(int))
    shared={419:131,484:147,485:133,486:25,487:148,488:149,489:367,493:52}
    key=shared.get(i,i)
    if key in ACCENT:
        for item in ACCENT[key].split():
            c,d=item.split(':')
            for j in np.where(np.all(pal==list(bytes.fromhex(c)),axis=1))[0]:
                pair[j+1,1]=list(bytes.fromhex(d))
                if key==398:pair[j+1,0]=(255,169,61)
    if i==471:
        # The Valencia wing tips keep dark venation and two red markings.
        cols={'bdbdc6':'f0d283','848473':'a17d4e','ffffff':'fff3b5',
              '6b63c6':'4657ac','8c7bce':'7289e0','63bdad':'48b3cd','429494':'307dba'}
        for j,c in enumerate(pal,1):
            if c.tobytes().hex() in cols:
                pair[j,0]=list(bytes.fromhex(cols[c.tobytes().hex()]))
        pair=np.concatenate([pair,[[[230,61,37],[211,66,56]]]])
        h,w=idx.shape
        for x,y in [(4,9),(5,8),(5,11),(w-5,9),(w-6,10),(w-5,12)]:
            if y<h and idx[y,x] and pair[idx[y,x],0,0]>135:idx[y,x]=len(pair)-1
    elif i==552:
        # The supplied sheet has left and right views of the base pose.
        # Keep the body and pick out the green/yellow Zenith fire.
        y,x=np.indices(idx.shape)
        pair=np.concatenate([pair,[[[41,184,162],[181,68,197]],[[160,220,97],[247,135,185]]]])
        ink=rgb[:,:,0]
        flame=(y<7)&live&(ink>=75)&(ink<164)
        idx[flame]=len(pair)-2
        idx[flame&(y<4)]=len(pair)-1
        common=idx<len(pair)-2
        pair[:-2,1]=pair[:-2,0]
        idx[(y>14)&(x<7)&common&(ink>89)&live]=len(pair)-2
    return merge_palette(idx,pair)


def resize(idx,pal,max_w,max_h):
    h,w=idx.shape
    f=min(max_w/w,max_h/h,1)
    if f>=1:return idx
    nh,nw=round(h*f),round(w*f)
    # Integrate pixel coverage. Nearest-neighbour alone removes the dark
    # edging from diagonals such as antennae and the thin parts of wings.
    def overlap(fr,to):
        a=np.arange(to)[:,None]*fr/to
        b=np.arange(fr)
        return np.maximum(0,np.minimum(a+fr/to,b+1)-np.maximum(a,b))*to/fr
    a,b=overlap(h,nh),overlap(w,nw)
    mask=a@(idx>0).astype(float)@b.T
    nearest=idx[np.floor((np.arange(nh)+.5)*h/nh).astype(int)[:,None],
                np.floor((np.arange(nw)+.5)*w/nw).astype(int)]
    # Reserve a narrow high-contrast edge. In the interior use sharp
    # centre-weighted samples, choosing from the original indexed palette.
    live=mask>.345
    p=np.pad(live,1)
    edge=live&~(p[1:-1,:-2]&p[1:-1,2:]&p[:-2,1:-1]&p[2:,1:-1])
    weights=np.stack([a@(idx==c).astype(float)@b.T for c in range(1,len(pal))],-1)
    weights+=(nearest[:,:,None]==np.arange(1,len(pal)))*.19
    ink=pal[1:,0].mean(axis=1)
    weights*=np.where(edge[:,:,None],1+np.clip((140-ink)/118,0,1)*1.55,1)
    reduced=(weights.argmax(2)+1).astype('uint8')
    reduced[~live]=0
    if f<.76:
        outline=1+ink.argmin()
        reduced[edge&(ink[np.maximum(0,reduced.astype('i4')-1)]>128)&(mask<.68)]=outline
    return reduced


def image_data(i,ref):
    if ref[0]=='Hisui':
        idx,pair=portrait(i)
        idx=resize(idx,pair,32,29)
    else:
        idx,pair=reindex(i,tile(*ref))
    assert idx.shape[0]<=32 and idx.shape[1]<=40,(i,idx.shape)
    assert 0<idx.max()<len(pair)<=16
    small=resize(idx,pair,26,21)
    return idx,pair,small


def ci4(idx):
    pixels=idx.flatten()
    if pixels.size&1:pixels=np.append(pixels,np.uint8(0))
    return ((pixels[::2]<<4)|pixels[1::2]).astype('uint8').tobytes()


def record(i,ref):
    idx,pal,compact=image_data(i,ref)
    h,w=idx.shape
    y,x=compact.shape
    shades=np.zeros((2,15,3),dtype=int)
    shades[:,:len(pal)-1]=pal[1:].transpose(1,0,2)
    words=((shades>>3)@np.array([2048,64,2]))|1
    body=pack('>4B30H',w,h,x,y,*words.ravel())+ci4(idx)
    if idx.shape!=compact.shape:body+=ci4(compact)
    return body+bytes(-len(body)%16)


def build():
    slots=mapping()
    payload=bytearray(16+4*556)
    seen={}
    peak=0
    for i in range(1,553):
        item=record(i,slots[i])
        peak=max(peak,len(item))
        if item not in seen:
            seen[item]=len(payload)
            payload.extend(item)
        pack_into('>HH',payload,16+4*i,seen[item]//16,len(item)//16)
    pack_into('>4sHHII',payload,0,b'IWP1',552,peak,len(payload),len(seen))
    from field_packets import encode, stamps
    return encode(stamps, bytes(payload))


def main():
    from field_packets import stamps
    from interface.icon_verify import verify
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--output',type=Path,default=ROOT/'filesystem/party.ci4')
    ap.add_argument('--check',action='store_true')
    args=ap.parse_args()
    buf=build()
    n,total,peak=verify(stamps(buf,expand=True))
    if args.check:
        assert args.output.read_bytes()==buf,'Rebuild party.ci4'
    else:
        args.output.write_bytes(buf)
    print(f'{n} slots, {total} distinct icons in both palettes, {peak} B largest read, {len(buf):,} B')


if __name__=='__main__':main()
