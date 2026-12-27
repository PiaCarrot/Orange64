"""Per-material palettes for the supplied Stadium meshes.

Use IslandWalker's shiny inks to anchor each hue. Keep the original value
gradients, normals, transparent edges, highlights, teeth, toes and pupils.
Regional and Mega colors use full IslandWalker IDs. Valencia Butterfree
keeps its hand-painted wing markings separately from a shiny Butterfree.
"""
from functools import lru_cache

import numpy as np
from PIL import Image

def tint(rgb,base,paint):
    # Project shading along the sampled albedo. Bright details approach
    # white instead of clipping an entire channel at once.
    s=sum(x*y for x,y in zip(rgb,base))/sum(y*y for y in base)
    if s>1:
        return tuple(min(255,round(y+(255-y)*min(1.,(s-1)*1.44))) for y in paint)
    return tuple(round(y*s) for y in paint)

def pigment(species,k,rgb,x,y,w,h):
    r,g,b=rgb
    if species==1:
        # Leaf-green skin, darker markings, warm lime bud.
        if k==14 and g>r+9:return tint(rgb,(90,189,57),(176,210,43))
        if k not in (12,13) and g>r+12 and g>b-9:
            return tint(rgb,(82,189,156),(142,211,79))
    elif species==4:
        # Preserve the cream belly, pink soles, turquoise iris and flame.
        if r>g+40 and g>b+34 and g>.44*r:
            if k==1 and g>r*.68:return tint(rgb,(255,190,95),(255,239,178))
            return tint(rgb,(246,139,41),(253,194,43))
    elif species==7:
        if k==1 and r>g+22 and g>b+14:
            return tint(rgb,(222,123,32),(109,181,64))
        if k not in (1,2,4) and b>=g-13 and g>r+10:
            return tint(rgb,(172,255,255),(132,209,246))
    elif species==16:
        # The neck feathers on the same page as the wings are lighter.
        if k not in (2,3,11,21,22) and r>b+29 and g>b+21:
            if g<.79*r:return tint(rgb,(197,123,49),(207,174,49))
            return tint(rgb,(255,230,164),(255,239,158))
    elif species==19:
        if b>g+15 and b>=r+4:return tint(rgb,(156,106,197),(174,191,93))
    elif species==25:
        if r>g+29 and g>2*b and r>141 and g<.69*r:
            return tint(rgb,(182,98,41),(137,53,47))
        if g>=.69*r and r>b+48 and g>b+33:
            return tint(rgb,(255,222,49),(255,159,21))
    elif species==29:
        if k==6:return rgb
        if k==8 and g>r+24 and b<g+25:
            return tint(rgb,(65,131,131),(51,135,81))
        if k in (0,1) and r>g+16:
            return tint(rgb,(139,98,123),(151,66,154))
        if b>r+6 and b>g+5 and g>r-12:
            return tint(rgb,(213,222,246),(225,147,233))
    elif species==32:
        if k in (7,10):return rgb
        if k==8 and g>r+19:return tint(rgb,(57,148,131),(139,70,121))
        if r>g+18 and b>g+17:
            if g<.47*r:return tint(rgb,(172,57,131),(93,88,162))
            return tint(rgb,(246,148,213),(152,179,247))
    elif species==130:
        if k not in (4,6,24,25,30) and b>r+14 and g>r+9 and b>g-9:
            return tint(rgb,(98,189,238),(219,36,43))
    elif species==133:
        if k==10 and g>b+16:return tint(rgb,(246,230,172),(245,243,227))
        if r>g+12 and g>b+8 and b<.84*g and g>.42*r:
            return tint(rgb,(189,123,74),(192,195,180))
    elif species==147:
        if b>r+22 and b>g+15 and g>r-12:
            return tint(rgb,(148,164,230),(233,149,192))
    elif species==12:
        # The Valencian butterfly in the supplied cel has a blue body,
        # warm ivory wings and an oblique scarlet dash above a round dot.
        # Keep the original transparent wing edge, veins and black tips.
        if k in (7,8,9,10,11,12) and g>54:
            u,v=(x+.5)/w,(y+.5)/h
            if k==8:
                dash=((u-.51+.83*(v-.24))/.112)**2+((v-.24)/.130)**2
                dot=((u-.363)/.078)**2+((v-.45)/.042)**2
                if min(dash,dot)<1:
                    return tint(rgb,(213,246,246),(236,54,29))
            # Restore the dark ink on the translucent grey vein lines.
            amount=max(0.,min(1.,(g-113)/121))
            return tuple(round(d+(a-d)*amount) for d,a in zip((32,20,11),(255,235,169)))
        if k==1 and r>g+20:return tint(rgb,(182,48,84),(227,37,49))
        if k in (4,13,14):return tint(rgb,(106,197,205),(55,174,199))
        if k in (0,6) or (k==1 and b>=r and b>=g):
            return tint(rgb,(123,115,139),(70,87,176))
    return rgb

def shiny(species,texture_number,image):
    width,height=image.size
    pixels=image.load()
    for y in range(height):
        for x in range(width):
            r,g,b,a=pixels[x,y]
            if not a:continue
            c=pigment(species,texture_number,(r,g,b),x,y,width,height)
            pixels[x,y]=(*c,a)
    return image


# Starting inks sampled from the original Stadium pages, paired by hand
# with targets from IslandWalker normal.gbcpal and shiny.pal. Some inks
# have a comma-separated list of texture numbers to keep the same hue on
# other parts of the model (notably eyes, fire, and the inside of mouths).
SHINY = {
    2:'6ac5c5:98cf5c 396210:7d962f ac3941:efb139@8 4a7b18:789629',
    3:'6abdcd:98c355 e65a73:ffb31a@10,11,12,13 396210:796827 4a7b18:968c31',
    5:'d54a6a:f6b638 ffd583:fff2af',
    6:'f68b29:4b4d58 186262:8c1d31 9c4a4a:732238',
    8:'8b9cff:b097f9 8ba4e6:a495ee de7b20:7caf4f',
    9:'7b9cbd:976ccd 945218:638f32',
    10:'629441:f0cb31 d57373:ec724e 83836a:ae9442',
    11:'acf662:ff9a43 7bac4a:dd671d',
    12:'41838b:c94f69 6ac5cd:f783a3 7b738b:674974 b43152:52ad53@1',
    13:'e67331:eed529 b41039:bd39de',
    14:'decd31:9ad642 cdac20:6da632',
    15:'ffb44a:8fda36 9c2939:2865cf@11',
    17:'deac73:d1a745 bd8b5a:b3942a e6948b:eed329@4,10,11 a44a4a:d59a26@10',
    18:'eeac41:e3b939 bd8b5a:a99132 ee9c94:ffdb32@11 f6de62:ffad37@4',
    20:'d5944a:c3cd69 ffd5ac:ffe6bb',
    21:'a47b18:8c9626 cd9c73:cfbd52 cd6a62:f0c823',
    22:'b28319:9ca12c ee9179:ffc23a',
    23:'ac7bbd:b4bc60 f6cd31:7e8e43',
    24:'a48bbd:d4ad35 ee7b7b:577baf',
    26:'f6a429:e46625 ffde31:e2cf9a 6a3910:642713',
    27:'94834a:79b43a aca452:9bca4b',
    28:'623900:c01e31 cdbd08:e3c455',
    30:'9cd5de:ec8eb1 525262:38744a',
    31:'7b9cbd:75af59 cdb494:f3a2bb eeffff:feccdd',
    33:'e68bcd:9db7fb b46a9c:7b72bb',
    34:'b47bbd:67a4ed c58bcd:91bcf5 83bdbd:875ea9',
    35:'ffc5c5:ffd0e1 5a4110:45972d@13',
    36:'ffd5cd:ffcee3 521000:428025@15 e68b9c:e784ac@16',
    37:'cd9c8b:eab35a d57b73:f2b632 6a5241:947135',
    38:'ffeeb4:e1dfeb ffac39:828bcd',
    39:'ffcdde:ffb6ea 4a8b83:57b63c@1 6a9c9c:60c443@1',
    40:'ffcdde:ffb6ea 4a8b83:57b63c 6a9c9c:60c443',
    41:'7bdef6:86c848 8362ac:cfac4e',
    42:'29ace6:7cbb36 73206a:cb477a b473bd:ef779e',
    43:'626a83:54ae51 103108:749413@9 4a8318:9bd843@9',
    44:'626a83:718c53 625a7b:647b49 8b3939:cf822e 390000:724315@5',
    45:'626a83:508762 8b314a:cb7229 e63952:ff9d25 945a52:c27532',
    46:'ee5200:f79a2e c50000:974c27',
    47:'ee5231:e8912a de394a:b3422f',
    48:'4a3952:523465 c53a5a:447ae3 e84a62:5492e9',
    49:'ac94ac:7baffe 947394:548ace 735273:4778b2',
    50:'bd6239:9d5925 ac3941:275bb0@8',
    51:'bd6239:9d5925 ac3941:275bb0@8',
    52:'f6eeac:ffce87 de8b4a:d6488d@3',
    53:'ffe6bd:ffdc8a f6627b:d64399',
    54:'ffde29:60c3ff cdb48b:6e8ec5',
    55:'8b9cac:5793e5 ded5ac:e76785 a48320:ad5f74',
    56:'ffeeac:d6e58c 7b6231:89653c',
    57:'e6bd8b:dab25e 7b5a39:77712f',
    58:'eeb420:efcf38 ff8318:e8be21',
    59:'ee9420:eac628 f6de83:fff0b4',
    60:'6a7ba4:389ad9 ee627b:e04791',
    61:'6a7ba4:4daced 41526a:346bbf',
    62:'6a7ba4:80bd61',
    63:'d5a420:e8c855 836262:b34c98',
    64:'d5a429:f1bf48 836a6a:ad4b98',
    65:'d5a429:f0c440 836a6a:c44594',
    66:'acd5bd:b2bb82 b49c73:7c8157',
    67:'949cbd:75b987 5a5a83:524990',
    68:'acd5bd:85c246',
    69:'c5ee5a:d5c754 ffff18:ffe25b ffa483:bc69b9@7,8',
    70:'ffff62:bde855 bdff83:accd54 ffbdbd:bb5cb8@8',
    71:'ffff62:c6df4a bdff7b:86bb3a f68b8b:5788ec@4',
    72:'4ac5c5:9c9fee 941839:3c9a64 8b2041:3b875c',
    73:'4ac5c5:8598ed 941839:399c42 8b2041:288338',
    74:'73735a:cf9e26',
    75:'525239:8b5b1b 73735a:c48827',
    76:'73734a:a47b34 836a52:c68b42',
    77:'ffff83:fff1c8 ffd500:64baff@10 ff5a00:2866c5@10',
    78:'ffff83:fff4cf ffd500:c6b2f6@10 ff5a00:7765cd@10',
    79:'ff8b94:dda0e6 ff7b62:bd86cf',
    80:'ff8b94:b07ade 9ca49c:b39664',
    81:'ffffff:c9ba86 5a5a5a:493f36',
    82:'ffffff:c9ba86 5a5a5a:493f36',
    83:'b4946a:d999a4',
    84:'e6b483:c3d350 ac5200:82b520 bd6200:99bd24',
    85:'e6b483:c3d350 ac5200:82b520 bd6200:99bd24',
    86:'f6ffee:f6e7cb',
    87:'f6ffee:f6e7cb',
    88:'5a4a5a:6ba248 7b6a7b:83bc55',
    89:'5a4a5a:589647 7b6a7b:78af5d',
    90:'8b73c5:ed9a20 836ab4:dc8424',
    91:'837ba4:517dd2 5a5273:374da0',
    92:'201029:342056 c53939:368ad7',
    93:'6a418b:663194 835aa4:8244ad ee4a4a:4773d6',
    94:'5a3962:715d89 f6624a:ed3597',
    95:'a4a4bd:a3ac58',
    96:'ffbd00:e7a2b4 624139:7a364a',
    97:'e6bd18:e36da9',
    98:'d5a48b:eac37b f63100:cf9a26 ac8362:bf9031',
    99:'f6cd94:d2de8b cd5a08:7f9b35 bd6a31:8ca341',
    100:'8b3939:275ad6 8b3131:2258cf',
    101:'bd4a4a:2967ce',
    102:'f6b4bd:f9d451',
    103:'b4947b:da8552 103100:786a12 c5b452:ddb534 448b20:c69422',
    104:'deac39:86a550 e6decd:d0ced3',
    105:'deac39:76a33f ded5c5:b7b995',
    106:'cdac7b:9fba4f 94524a:764e75',
    107:'a4836a:9aa55e c5414a:3576e2 5a5273:674881',
    108:'f6a4a4:e6c631 de736a:d68251',
    109:'73418b:37ac9f',
    110:'836a83:438e8d',
    111:'9ca4b4:c48256 737b8b:9a5435',
    112:'9c9ca4:bfb183 b4b4bd:d5ca9f 62626a:7d7454',
    113:'ffd5e6:e7d7ae ffb4c5:c4cb76',
    114:'5a5ac5:50b332 7b7bff:76db3d acacff:b1ee74',
    115:'836a4a:a09971 4a4131:4c6134',
    116:'83b4de:60c8b6 eecd9c:e7a28f',
    117:'5ab4de:7558ed eecd9c:e9908c',
    118:'ac0000:e57700 e63110:ff9526',
    119:'b43918:ed8b12 e64a29:fd9b24',
    120:'d58b41:d3d0a6 e14254:3dbede 7b107b:205db5',
    121:'ac94ac:4176d9 ff3888:e55364 52106a:254b99',
    122:'ff5273:65a33a 20527b:2d692e',
    123:'83c562:7cc94a f6eec5:e99b93 d8ae7a:d8746f',
    124:'eeac00:c6a2b8 cd3939:ec4dc0 de6262:dc72b2',
    125:'ffee00:ffab14',
    126:'e63918:e5518b ffde31:ff9ca9',
    127:'836a62:5653a9 a49c9c:b3ae70',
    128:'c59429:87b438 523110:8ea239',
    129:'e64a31:e8c523 b43920:b99913',
    131:'398bcd:955fe8 9ca4ac:aa92b0',
    132:'ac6294:61bfeb',
    134:'6abdc5:b27bdc 00296a:493388',
    135:'ffff00:bcce25',
    136:'cd6252:e8a543 ffffb4:fce391',
    137:'bde6ee:edc3d9 eec5c5:6778d8',
    138:'52b4ac:b281c6',
    139:'73cdbd:b375c5 5aa494:8f5fa9',
    140:'945a20:60c037 a46220:7ed741',
    141:'94735a:81b749 8b6a5a:69a03d',
    142:'a49cb4:c47acb bdb4c5:dda1dd',
    143:'39524a:37499c',
    144:'62bdee:aae1ff 7b94cd:959edb 299ccd:7bc8ed',
    145:'eeee31:ffcd26 ff9c41:f46526',
    146:'c55a08:ef6076 ffd500:ffbc45',
    148:'4183bd:ea84b4 314194:b04d91',
    149:'e6ac5a:7cad69 dea45a:70a85c 4aa48b:974782',
    150:'e6e6ff:ddeace 392052:416525 31184a:405b19 a452bd:74c243',
    151:'f6eef6:9ed0fa d55aac:589fda',
    152:'cdf683:eee462 419c29:d57816 7be662:e3a537',
    153:'f6f683:e6bd94 6a7b39:b28213 7b9441:c78d20',
    154:'e6ff83:f1f468 ff6acd:ff8b47 cd5294:e86c34',
    155:'005a52:843477 f6de7b:eebd62 c80000:b4009c',
    156:'005a52:813472 f6de7b:eebd62 c80000:b4009c',
    157:'005a52:823678 f6de7b:eebd62 ffff00:ffba6a',
    158:'7bbdf6:7bd5a4 cd5a73:415ade ac5a6a:3f58c8',
    159:'7bbdf6:7bd5a4 cd5a73:415ade',
    160:'7bbdf6:7bd5a4 cd5a73:415ade',
    161:'a48373:e6cf74 5a5252:ac204a',
    162:'d5bd8b:eec5de 734139:bd4a83',
    163:'946241:bdb431 d59473:deb53e 7b1018:b410c5',
    164:'a46a41:b5cc47 9c835a:94bd20 523120:bd5231 b4945a:ced343',
    165:'e63918:ff8b00 ffee7b:ffff52',
    166:'c51841:ff8b00 ffd583:ffff52',
    167:'ffe64a:ff62ff a4de7b:496bff ff8b73:ff57b1',
    168:'ff7b94:c136ce d5bd41:5c85f4 5241d5:294aee',
    169:'ac8bff:ff8bde 6231a4:6a9420',
    170:'62bdf6:4e97da f6cd52:acee41 ffeec5:ccff61',
    171:'627bd5:9441bd ffe67b:b4d541 a4b4e6:cf92e4',
    172:'ffee52:ffae23 ff8bc5:d54642',
    173:'ffbdbd:f6bde6 4a3118:419400',
    174:'f6bde6:ff8bff 9c0041:4ac518',
    175:'ffffb4:fad36f 316aac:cd4549 a41818:417bff',
    176:'ffffff:fff3c9 316aac:d04039 a41818:1083ff',
    177:'9cff73:b4ee41 ff73d5:e2a52c',
    178:'9cff73:b4ee41 ff526a:d58b08',
    179:'ffffc5:ff9cf3 f6eeb4:ff83ff',
    180:'ee9cbd:f6acff 00d5ff:2ad763@3 acb4c5:cab1cc',
    181:'f6e65a:d58be6 c7001e:085aac',
    182:'52b44a:c353c7 d53929:f66acd c5f65a:b44ac5 ffde31:ffb153',
    183:'0094de:18d55a',
    184:'0094de:eed508',
    185:'8b6252:83a441 624139:62782e 9c7362:a9b653 297b39:ee3118',
    186:'8bff73:649ae4 83ff7b:4c89e7 ffff8b:de9cff e6acbd:d076d4',
    187:'e66294:a3e63b 316a18:419400',
    188:'7ba462:d510d5 b47b39:f6c518',
    189:'5a62b4:ee6a9c 5967b6:ee6a9c 10bd52:edadc6',
    190:'ac73c5:d33b88 ffe6c5:f6da8d',
    191:'ffff41:ffbd00 9cde4a:98ad34',
    192:'ffff83:eeee5a 6abd31:a5ab42 529c20:9c9431',
    193:'cd4139:008bee 5a5273:435b9d',
    194:'83b4bd:f6b4cd c59cb4:e97854',
    195:'bdf6ff:e673de 003952:8308c5',
    196:'e6cdf6:89e946 e6c5f6:7bde4a',
    197:'a48331:00a4ee@7 b48b29:05bff5@7 f6e600:05c7ff@7 00005a:163840@6',
    198:'18394a:a410b4 294a5a:b323c8 ffee8b:eeff18',
    199:'ff8b94:ff72e5 b40000:4a29ff',
    200:'577e86:a49322 b40041:ffcd18',
    201:'323232:255dcc@7 101010:105aff',
    202:'9cdee6:ce5bd9 a4dede:cd5bd6',
    203:'ffcd39:ffa51f 313139:3535b4 003131:2920ff',
    204:'528b83:e3b322 29524a:bd6a20',
    205:'39394a:b7a544@9 ac4141:9d8732@10',
    206:'e6c552:f6e64a 6ab4bd:e639a4',
    207:'ac62e6:7b83cd 52a4d5:3131ff',
    208:'313139:b49b45@4 626a62:d9bc45@4',
    209:'ffb4b4:94acc5 94bdf6:d500d5',
    210:'9c8bb4:c5a47b 392020:946262',
    211:'39739c:ac39b4 628bac:c15fc8 eeffcd:dea4e6',
    212:'9c3939:95ba26 b45a52:accd20 314a5a:317339',
    213:'ac2052:315aff',
    214:'2962ac:c541c5 316ab4:c541c5 3173b4:d35ad2',
    215:'838bac:ff7bac 413962:d95c97 bd206a:ffd539',
    216:'f68b5a:a4ee52',
    217:'735a52:658f28 eeeeac:dede5a',
    218:'b45218:848484 9c3100:737373',
    219:'a43941:ac62c5 738b9c:aa6550 bd5252:bf7ad3',
    220:'ac6a52:94c5ac d58b73:b1d6c0 291820:417362',
    221:'8b5a39:b2c636 cd836a:bed452',
    222:'ff9cac:52c5f6',
    223:'b4dede:ce77ce dee6ee:d6bbe2',
    224:'de4129:a49418 b43120:968422',
    225:'ee6294:d508d5 def6ee:f6dcb7',
    226:'004a5a:318bff eedeff:c5deff',
    227:'576c7a:b49c5a 414a62:7a7656 73205a:208b20 622029:347c26',
    228:'001820:3831a5@11 101829:4139c5@11 de6239:ac9c94 293931:4431a4',
    229:'001820:39368b@11 101829:4139a4@11 de6239:9c94a4 29292c:4139a4',
    230:'a4f6f6:b985c8 94e6e6:b580c4 9cf6f6:c380d1',
    231:'9ccdd5:b6c8ce de5839:c50831',
    232:'accdc5:acc583 39414a:ac6218 414a52:9a561b',
    233:'de0062:3952c5 0083ff:cd8b94',
    234:'cd9c7b:8bd520 ffde94:b6e651 523962:ac3110',
    235:'943131:417331 625a4a:536337',
    236:'d5bde6:b9c8ca 834a52:4a6aee',
    237:'debd83:b4bdac 528be6:c54ad5',
    238:'ffff73:f6f65a cd4abd:ff62cd f794b5:ff85bf',
    239:'ffbd00:ffc529 524121:7b7b8b',
    240:'e63918:ff8300 ffde31:f6d54a',
    241:'c59c9c:8bacde cda4a4:8bacde 292931:672d27',
    242:'ffb4d5:ffcfde',
    243:'fff631:ff7b00 8b83ac:cdac00',
    244:'9c7352:ac5231 e6c520:394a73',
    245:'83c5f6:94def6 cd9cf6:3b75d9 49e6ff:94def6',
    246:'94bd73:b4e610 b4315a:a439bd',
    247:'acb4cd:b878df',
    248:'bdd583:cbba65 0083a4:9c08ff',
    249:'cdd5f6:f4d5de 4a41bd:de0073 738bff:ec45a2',
    250:'7bbd20:ff4120 f60008:ddaa19 d5deac:ede3ce',
    251:'deffac:ffbcdc acee29:e683c5 bdf652:ed92cd bdeeff:99dfba',
}


# Separate normal and shiny IslandWalker palettes. These reuse the base
# Stadium rig, including for Mega forms. Body shape stays unchanged.
FORMS = {
    475:('','52b44a:f49725 d53929:a4105a c5f65a:ff8b00'),
    482:('313139:7394b4@4 626a62:9ce6ff@4','313139:9c1029@4 626a62:ff526a@4'),
    523:('e6ff83:9bdd57 ff6acd:e6316a cd5294:f44283','e6ff83:e3db4c ff6acd:e66220 cd5294:d55219'),
    524:('7bbdf6:4a6aee cd5a73:ac2910','7bbdf6:41c594 cd5a73:4162d5'),
    525:('f6e65a:ffff10 c7001e:ee2920','f6e65a:ee7bd5 c7001e:417bd5'),
    526:('313139:624162@4 626a62:8b7bd5@4','313139:835220@4 626a62:eebd39@4'),
    527:('9c3939:d53939 b45a52:e54747 314a5a:31396a','9c3939:7bcd29 b45a52:8fda49 314a5a:526a29'),
    528:('2962ac:4a20d5 316ab4:4a20d5 b48300:cd2918','2962ac:ee52bd 316ab4:ee52bd b48300:bd7b41'),
    529:('576c7a:62799a 414a62:203952 73205a:ffc500','576c7a:bdbdac 414a62:939381 73205a:18b408'),
    530:('001820:221b3a@11 de6239:ff6200','001820:315aa4@11 101829:315aa4@11 de6239:52a4e6'),
    531:('bdd583:99dd40 0083a4:ac0800','bdd583:c5a44a 0083a4:7b29b4'),
    550:('313139:7394b4@4 626a62:9ce6ff@4','313139:9c1029@4 626a62:ff526a@4'),
    469:('629441:70bd39 d57373:f15c83','629441:f05b84 d57373:71ba36'),
    470:('acf662:82ec41 7bac4a:557d19','acf662:fd6c99 7bac4a:ca3987'),
    471:('', '41838b:da5c52 6ac5cd:ff9c33 7b738b:7f456b d5f6f6:fff0a5'),
    472:('','626a83:3bb35a 103108:7ea311'),
    473:('','626a83:fa9132 8b3939:a6215e'),
    474:('','626a83:fc9229 8b314a:a4275e'),
    476:('', 'ffff18:ff9429 c5ee5a:a63b68 ffa483:b63567'),
    477:('','ffff62:f99528 bdff83:a52a5d ffbdbd:cd4a75'),
    478:('','ffff62:f99528 bdff7b:a52a5d f68b8b:c83468'),
    479:('','ee5200:f48b2c c50000:a8195b'),
    480:('','ee5231:f78e25 de394a:aa2159'),
    481:('a4a4bd:9be2fa','a4a4bd:fc5873'),
    502:('f68b29:40434c 186262:36a4db 9c4a4a:4cabef ffee7b:6b8aad',
         'f68b29:449876 186262:8dd5f0 9c4a4a:74baf0 ffee7b:bbe4ea'),
    503:('f68b29:ff781e 186262:34557b','f68b29:524a6a 186262:ae324a'),
    504:('6abdcd:6ec996 e65a73:e45370@10,11,12,13','6abdcd:a1cf49 e65a73:f3b132@10,11,12,13'),
    505:('7b9cbd:5675c9 945218:865a3e','7b9cbd:995dda 945218:63914a'),
    506:('ffb44a:ffd23e 9c2939:e93d26@11','ffb44a:86d331 9c2939:3171dd@11'),
    507:('eeac41:d49845 ee9c94:d64330@11 f6de62:3679c5@4','eeac41:eda533 ee9c94:c99235@11 f6de62:9052ab@4'),
    508:('f6a429:ffc524 6a3910:924121','f6a429:f5902a 6a3910:803021'),
    509:('f6a429:ff772a ffde31:ffdf42','f6a429:d74722 ffde31:edaf44'),
    510:('ffd5cd:f992a6 521000:e8c765@15','ffd5cd:f1a4d5 521000:489d6c@15'),
    511:('d5a429:ecac30 836a6a:73465f','d5a429:f9a72c 836a6a:a53e91'),
    512:('ffff62:efd858 bdff7b:a7c855','ffff62:9bd667 bdff7b:438698 f68b8b:519cb1'),
    513:('ff8b94:f784e8 9ca49c:89a379','ff8b94:b277e9 9ca49c:b09366'),
    514:('5a3962:522563 f6624a:ea4737','5a3962:c0b1cf f6624a:e952af'),
    515:('836a4a:995f41 4a4131:703820','836a4a:aaa780 4a4131:695687'),
    516:('ac94ac:a84fa1 ffff6a:dfbe21','ac94ac:4183cd ffff6a:d93b51'),
    517:('836a62:855334 a49c9c:b9a98f','836a62:7053ac a49c9c:bda2ce'),
    518:('62bdee:4a73dc e6f6f6:ffe1d0','62bdee:d8303c e6f6f6:faeac2'),
    519:('a49cb4:aca9a6 bdb4c5:957e72','a49cb4:ba58c1 bdb4c5:8656ad'),
    520:('e6ac5a:f69427 4aa48b:226b69','e6ac5a:6ab845 4aa48b:8549b6'),
    521:('e6e6ff:c5c1dc 392052:55256e','e6e6ff:d0d8bf 392052:628942 a452bd:6abe30'),
    522:('e6e6ff:c8c5df 392052:622b84','e6e6ff:ccdcbc 392052:68a43d a452bd:69bc30'),
    551:('ffff62:e9781a bdff7b:a4a32a f68b8b:b3a132','ffff62:ff9a34 bdff7b:ad255c f68b8b:d04772'),
}


@lru_cache(None)
def swatches(spec):
    pairs=[]
    for pair in spec.split():
        colors,_,indices=pair.partition('@')
        inks=[np.array(list(bytes.fromhex(color)),dtype=float) for color in colors.split(':')]
        slots=tuple(map(int,indices.split(','))) if indices else ()
        pairs.append((*inks,slots))
    return pairs


def paint(image,slot,spec):
    # Separate lightness from hue. A pixel belongs to the closest original
    # swatch within its color family. Preserve the lighting on that swatch.
    result=np.array(image)
    rgb=result[:,:,:3].astype(float)
    distance=np.full(rgb.shape[:2],39.**2)
    mask=(result[:,:,3]!=0)&(rgb.max(axis=2)>18)
    for src,dst,slots in swatches(spec):
        if slots and slot not in slots:
            continue
        strength=np.sum(src*rgb,axis=2,keepdims=True)/np.sum(src*src)
        error=np.sum((rgb-src*strength)**2+.11*(rgb-src)**2,axis=2)
        selected=mask&(error<distance)
        if (src.max()-src.min())>35:
            selected&=(rgb.max(axis=2)-rgb.min(axis=2))>12
        if selected.any():
            s=strength[selected]
            shade=np.where(s<1,dst*s,dst+(255-dst)*np.minimum(1,(s-1)*1.65))
            result[selected,:3]=np.rint(shade).astype(np.uint8)
            distance[selected]=error[selected]
    return Image.fromarray(result)


REFLECTIONS={
    197:{6:'243547',7:'00b4ff'},198:{9:'9826aa'},200:{13:'a3972b'},
    201:{7:'2157c8'},205:{9:'e2ce6b',10:'7f713f'},208:{4:'d9b44b'},
    212:{14:'8bbb26'},214:{8:'c541c5'},215:{16:'ef82b2'},
    218:{7:'888686'},219:{18:'b473c7'},227:{9:'b4a061',10:'827f5d',11:'248a30'},
    228:{11:'39439a'},229:{11:'3f4697'},233:{5:'cd8b94',6:'445ac4'},
}
FORM_REFLECTIONS={
    482:{4:('93dbf8','eb4565')},526:{4:('8b7bd5','eebd39')},
    527:{14:('d53939','7bcd29')},528:{8:('4a20d5','ee52bd')},
    529:{9:('62799a','bdbdac'),10:('203952','91918b'),11:('ffc500','18b408')},
    530:{11:('30344a','315aa4')},550:{4:('93dbf8','eb4565')},
}


def reflection(image,tone):
    # Metallic environment maps span a much larger range of values than
    # the painted skin swatches. Recolor the entire continuous highlight.
    pix=np.array(image)
    rgb=pix[:,:,:3].astype(float)
    lum=rgb@np.array([.299,.587,.114])
    median=max(1.,float(np.median(lum)))
    base=np.array(list(bytes.fromhex(tone)),float)
    shade=np.maximum(.23,lum/median)
    highlight=np.maximum(0.,lum-median)/max(1,255-median)
    result=base*np.minimum(1,shade[:,:,None])+(255-base)*highlight[:,:,None]*.75
    pix[:,:,:3]=np.rint(result).clip(0,255).astype('u1')
    return Image.fromarray(pix)


def variant(species,form,alternate,k,image):
    if 472<=form<=480 or (form==43 and alternate and k in (9,10)):
        from .stadium_valencia import paint_form
        alt=None
        if alternate:
            alt=image.copy() if form==43 else paint(image,k,FORMS[form][1])
        return paint_form(form,k,image,alt)
    if k in FORM_REFLECTIONS.get(form,{}):
        return reflection(image,FORM_REFLECTIONS[form][k][alternate])
    if alternate and k in REFLECTIONS.get(species,{}):
        return reflection(image,REFLECTIONS[species][k])
    if form==471 and not alternate:
        return shiny(12,k,image)
    if form in FORMS:
        return paint(image,k,FORMS[form][alternate])
    if species in SHINY:
        return paint(image,k,SHINY[species])
    return shiny(species,k,image)
