"""IslandWalker music on the way to Mikan. Positions in quarter notes."""
from ensemble_regional import Band, down, pulse


FIFTY={
    0:(25,'Upstroke guitar',86,107), 1:(114,'Tenor pans',45,105),
    2:(0,'High piano',78,108), 3:(32,'Popping bass',64,116),
    4:(13,'Wooden keys',39,107), 5:(62,'Brass answers',64,96),
    6:(27,'Clean guitar',75,93), 9:(8,'Hand drums',61,106),
}
FIFTY_NIGHT={
    0:(8,'Harp',82,109), 1:(11,'Moonlit vibraphone',43,110),
    2:(0,'Felt piano',77,106), 3:(35,'Round bass',63,107),
    4:(25,'Nylon guitar',36,110), 5:(74,'Flute',63,86),
    6:(49,'Strings',69,92),
}


def fifty(c):
    b=Band(c)
    night=c.parts is FIFTY_NIGHT
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        a=t-96 if t>=96.5 else t
        if src==1:
            # The figure over the last sixteen beats reaches high C.
            # Although fast, it is a distant pulse, not the new lead.
            if a>=81 and k>=81:
                b.part(row,2,pulse(row,63),.72)
            elif 49<=a<81 and k>=58:
                b.part(row,0 if night else 6,pulse(row,86),.88,
                       vib=(not night and d>=1 and k>=65))
            else:
                b.part(row,2 if k>78 else 0,pulse(row,86),.79)
        elif src==2:
            if night:
                ch=5 if 17<=a<33 or 65<=a<81 else 1 if a>=1 else 4
            else:
                ch=4 if a<1 else 5 if 17<=a<33 or 65<=a<81 else 1
            b.part(row,ch,pulse(row,92,12),.94 if night else .85,
                   vib=(ch==5 and d>=1.25))
            if a in (1,5,9,13,33,37,45,49,53,61,65,69,73,81,85,89):
                b.add(4,t,k-12,.36,70)
        elif src==3:
            b.part(row,3,89+down(row),.88 if night else .76)
            if t%4==1 and t>=1:
                b.add(3,t,k-12,.5,63)
        else:
            key,level={1:(82,65),2:(38,79),3:(63,68),4:(45,75),
                       5:(39,72),12:(36,86)}[n.pitch]
            b.hit(row,key,level+down(row))
    for i,keys in enumerate([(60,63),(60,65),(61,65),(58,63),
                             (58,63),(55,63),(60,65),(60,65),
                             (61,65),(58,63),(59,64),(58,63),
                             (60,63),(61,66),(60,65),(60,65),
                             (61,65),(58,65),(58,63),(58,63),
                             (55,63),(60,67),(60,67),(58,65)]):
        t=1+4*i
        if night:
            if i in (0,2,4,6,8,9,10,11,12,13,14,16,18,20,23):
                b.chord(6,t,keys,2.33,61,0)
            b.chord(4,t+.75,keys,.4,69)
            b.add(0,t+2.5,keys[i%2]+12,.42,63)
        else:
            b.chord(2,t+.75,keys,.26,69)
            b.chord(0,t+(2.75 if i%2 else 2.5),keys,.25,71)
            if i%4==3:
                b.add(9,t+3.5,78,.14,69)
    if night:
        # Night has a longer pickup. The first sixteen beats are
        # sounded again at the end, with exactly the same voicing.
        for i,keys in enumerate([(60,63),(60,65),(61,65),(58,63)]):
            t=97+4*i
            if i%2==0:
                b.chord(6,t,keys,2.33,61,0)
            b.chord(4,t+.75,keys,.4,69)
            b.add(0,t+2.5,keys[i%2]+12,.42,63)


JUNGLE={
    0:(13,'Hard mallet',87,110), 1:(114,'Answering pans',37,109),
    2:(74,'Bird calls',42,86), 3:(34,'Picked bass',63,107),
    4:(25,'Nylon guitar',83,104), 5:(50,'Low strings',60,90),
    6:(44,'Plucked echoes',69,100), 9:(8,'Skins and wood',67,111),
}


def jungle(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=4 if 24<=t<32 or t>=96 else 1 if k>78 else 0
            b.part(row,ch,pulse(row,86),.84)
        elif src==2:
            ch=2 if (t<32 or 80<=t<108) and k<85 else 1
            b.part(row,ch,pulse(row,90,11),.78 if d<1 else .94,
                   vib=(ch==2 and d>=1.5))
            if d<.5 and (t<24 or 96<=t<108) and t%4!=.5:
                b.add(0,t+.11,k-12,.09,63)
        elif src==3:
            b.part(row,3,91+down(row),.91 if d>=1 else .76)
            if d>=4:
                b.add(5,t,k,3.66,70)
                b.add(5,t+.25,k+12,3.44,55)
            elif t<16 or t>=112:
                b.add(0,t,k+12,min(.35,d),79)
        else:
            key,level={9:(36,83),4:(45,77),3:(63,72)}[n.pitch]
            b.hit(row,key,level+down(row))
    # Keep the long spaces between wood and bird calls in the intro.
    # Layer a 3+3+2 hand pattern only once the bass starts moving.
    for t in range(16,96,4):
        if t==92: continue
        for off,key,vel in ((.5,76,63),(2,64,78),(3.5,76,72)):
            b.add(9,t+off,key,.14,vel)
        if 32<=t<80:
            b.chord(4,t+.5,(53,60),.35,68)
            b.add(6,t+2.75,65,.26,76)
            b.add(6,t+3.25,68 if t<64 else 67,.23,68)
    for t,keys in ((24,(52,59)),(28,(52,59)),(60,(52,60)),
                   (80,(53,61)),(84,(52,60)),(88,(53,61)),(92,(55,60))):
        b.chord(5,t,keys,1.8,59,0)


MIKAN={
    0:(27,'Slide guitar',81,99), 1:(114,'Lead pans',46,106),
    2:(25,'Acoustic guitar',39,111), 3:(32,'Finger bass',64,119),
    4:(0,'Piano',82,112), 5:(50,'Wave melody',62,92),
    6:(11,'Harbor bells',74,98), 9:(8,'Island kit',67,105),
}


def mikan(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,_,_,slide,_=row
        a=t-106 if t>=106 else t
        if src==1:
            # The opening C# rises a half tone. Its second appearance
            # is in the copy of the pickup at the very end of the loop.
            if slide:
                assert a==15 and slide==(0,1)
                b.part(row,0,94,.99,bend=True)
            elif a<32 or 48<=a<72:
                b.part(row,0,pulse(row,85),.85,vib=(d>=1.5))
            else:
                b.part(row,2 if n.pan<64 else 4,pulse(row,87),.79)
        elif src==2:
            if a<32:
                b.part(row,2,pulse(row,89),.79)
            elif n.pan!=64:
                b.part(row,4 if n.pan>64 else 2,pulse(row,92),.81)
            else:
                b.part(row,1 if n.duty==3 else 6,pulse(row,93),.89)
        elif src==3:
            if a<32 or k>60:
                # The long wave-channel solo has its own attack and
                # tremolo. Reflect its first note in the vibraphone.
                b.singing(row,5,86 if d>=1 else 80,.25)
                if d>=1:
                    b.add(6,t,k,.81,81)
                    b.add(4,t+.04,k-12,.44,65)
            else:
                b.part(row,3,90+down(row),.83)
        else:
            key,level={1:(36,86),2:(39,78),3:(82,66),4:(45,84),
                       5:(64,75),8:(49,76),9:(37,69)}[n.pitch]
            b.hit(row,key,level+down(row))
    for origin in (0,106):
        for j,(root,third,fifth) in enumerate([(39,54,58),(37,53,56),(35,51,54),(37,53,56),
                                               (39,54,58),(37,53,56),(35,51,54),(37,53,56)]):
            t=origin+4*j
            b.add(3,t,root,1.41,81)
            b.chord(4,t+.5,(third,fifth),.49,71)
            b.add(2,t+2.75,fifth+12,.37,65)
            if j>=4:
                b.add(9,t,36,.16,71)
    for t,keys in ((32,(59,66)),(36,(61,68)),(40,(63,70)),(44,(58,66)),
                   (48,(59,66)),(52,(58,66)),(60,(59,66)),(68,(61,68)),
                   (72,(58,66)),(76,(59,66)),(80,(61,68)),(84,(63,70))):
        b.chord(2,t+.75,keys,.25,71)
        b.chord(4,t+2.5,keys,.31,68)
        b.add(9,t+3.5,78,.16,66)


THICKET={
    0:(8,'Harp',83,109), 1:(50,'Singing strings',55,95),
    2:(0,'Piano',36,113), 3:(32,'Finger bass',63,116),
    4:(74,'Flute',66,85), 5:(11,'Mallets',75,101),
    6:(25,'Nylon guitar',90,111), 9:(8,'Brush kit',72,94),
}


def thicket(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=0 if t<48.5 or d<.48 and t<96.5 else 6 if k<75 else 5
            b.part(row,ch,pulse(row,85,8),.82)
        elif src==2:
            if t<96.5:
                b.part(row,2,pulse(row,90),.89)
                if k<55:
                    b.add(3,t,k-12,.75,73)
            else:
                b.part(row,1 if d>=1 else 5,pulse(row,93),.91)
        elif src==3:
            # The source actually swaps melody and bass for the last
            # eight measures. Keep the fourth-octave leap intact.
            if t>=96.5:
                b.part(row,3,89+down(row),.85)
            else:
                ch=4 if 48.5<=t<80.5 and k<85 and d<2 else 1
                b.singing(row,ch,85 if k<85 else 78,.18 if ch==1 else .14)
                if d>=1:
                    b.add(5,t,k-12,.68,74)
                    b.add(2,t+.035,k-12,.45,63)
        else:
            key,level={8:(82,65),11:(37,66),3:(36,78),12:(49,69),4:(45,73)}[n.pitch]
            b.hit(row,key,level+down(row))
    for origin in (16.5,32.5,64.5,80.5,96.5,112.5):
        for j,keys in enumerate(((58,61),(57,61),(56,60),(58,62))):
            t=origin+4*j
            b.chord(6 if origin<48 else 2,t+1,keys,.52,68)
            if origin>=48:
                b.add(0,t+2.5,keys[0]+12,.32,72)
                b.add(0,t+3,keys[1]+12,.3,65)


GYM={
    0:(27,'Lead guitar',84,102), 1:(62,'High brass',57,97),
    2:(60,'Marching horns',45,96), 3:(34,'Picked bass',64,107),
    4:(0,'Piano breaks',36,108), 5:(50,'High strings',70,95),
    6:(47,'Timpani',76,96), 9:(16,'Arena kit',59,105),
}


def gym(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=2 if k<=72 and t<40 else 0
            b.part(row,ch,pulse(row,86,11),.91,vib=(ch==0 and d>=1.5))
        elif src==2:
            ch=3 if k<60 else 4
            b.part(row,ch,pulse(row,90,12),.77)
            if k<53 and t%2==0:
                b.add(6,t,k,.31,75)
        elif src==3:
            ch=5 if t>=56 and d>=.5 else 1
            b.part(row,ch,85+down(row),.93)
            if d>=1:
                b.add(4,t,k-12,.36,79)
                if t>=40 and k<90:
                    b.add(2,t,k-12,d*.91,64)
        else:
            key,level={2:(36,86),3:(42,64),4:(38,81),7:(45,72),
                       12:(49,78),11:(46,74)}[n.pitch]
            b.hit(row,key,level+down(row))
    for t,keys in ((8,(57,66)),(12,(55,64)),(16,(57,66)),(20,(55,64)),
                   (24,(57,66)),(28,(55,64)),(32,(57,66)),(36,(55,64)),
                   (40,(57,66)),(44,(55,64)),(48,(54,62)),(52,(53,62)),
                   (56,(57,66)),(60,(55,64)),(64,(54,62)),(68,(57,66))):
        b.chord(4,t+.5,keys,.32,76)
        b.chord(4,t+1.5,keys,.31,70)
        b.add(6,t+2,keys[0]-12,.74,70)
        if t%16==12:
            b.add(9,t+3.5,45,.14,74)
            b.add(9,t+3.75,45,.13,83)


RANCH={
    0:(25,'Nylon guitar',83,114), 1:(11,'Vibraphone',47,108),
    2:(0,'Piano',37,111), 3:(32,'Finger bass',64,120),
    4:(74,'Flute',64,90), 5:(50,'Bowed strings',72,93),
    6:(8,'Harp',90,103),
}


def ranch(c):
    b=Band(c)
    # The ranch is two pulses in three. Keep the gaps between the
    # phrases, with a second and third beat picked by the guitar.
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            b.part(row,3,pulse(row,90,8),.94)
            if t%3==0 or d>=1.5:
                b.add(0,t,k+12,min(d,.96),81)
                b.add(2,t+.025,k+12,.37,67)
        else:
            ch=1 if t<24 or t>=96 else 4 if k<85 and t<48 else 5
            b.part(row,ch,pulse(row,92,9),.94,vib=(ch==4 and d>=1.5))
            if d>=1 or t%3==0:
                b.add(2,t,k-12,min(.67,d),77)
            if t>=48 and d>=2:
                b.add(6,t,k-12,.5,78)
                b.add(6,t+.5,k-24,.7,74)
    verse=[(60,64),(57,64),(57,65),(55,62),(55,64),(55,62),(57,65),(55,62)]
    response=[(57,60),(59,60),(57,62),(57,65),(57,62),(55,62),(55,64),(57,65),
              (57,65),(55,62),(56,63),(58,65),(58,65),(57,65),(55,62),(55,64)]
    for j,keys in enumerate(verse*2+response+verse):
        t=3*j
        b.chord(0,t+1,keys,.44,74)
        b.chord(6 if j%2 else 0,t+2,keys,.34,65)


GATE={
    0:(25,'Rhythm guitar',85,106), 1:(114,'Lead pan',43,105),
    2:(0,'Piano run',77,101), 3:(32,'Finger bass',64,114),
    4:(13,'Marimba',32,100), 5:(27,'Clean guitar',61,102),
    6:(62,'Brass',74,90), 9:(8,'Island drums',58,105),
}
GATE_NIGHT={
    0:(8,'Harp',83,110), 1:(11,'Vibraphone',41,107),
    2:(0,'Felt piano',75,107), 3:(35,'Soft bass',63,110),
    4:(25,'Nylon guitar',36,109), 5:(74,'Flute',66,89),
    6:(49,'Strings',72,90),
}


def gate(c):
    b=Band(c)
    night=c.parts is GATE_NIGHT
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        a=t-88 if t>=89 else t
        if src==1:
            if 77<=a<81:
                # Falling six-note figure at the loop marker. Retain
                # both velocities as the second flourish recedes.
                b.part(row,2,pulse(row,66,6),.76)
            else:
                ch=0 if k<77 and (night or a<41) else 2
                b.part(row,ch,pulse(row,86,11),.88 if night else .76)
        elif src==2:
            ch=5 if 33<=a<61 and k<85 else 1 if k>=55 else 4
            if not night and (61<=a<77 or 81<=a<89):
                ch=6
            b.part(row,ch,pulse(row,91,12),.94 if night else .86,
                   vib=(ch==5 and 1.5<=d and k<=83))
            if d>=1 and a>1:
                b.add(4,t,k-12,.37,70)
        elif src==3:
            ch=3 if k<56 else 4
            b.part(row,ch,85+down(row),.86 if night else .77)
            if t%4==1:
                b.add(3,t,k-12,.68,68)
        else:
            key,level={11:(82,62),12:(36,85),6:(63,69),2:(38,78),10:(76,58),
                       4:(45,72),7:(64,68),9:(49,76)}[n.pitch]
            b.hit(row,key,level+down(row))
    changes=[(55,64),(55,64),(58,62),(55,62),
             (55,64),(55,64),(58,62),(55,62),
             (60,64),(55,62),(60,64),(59,65),
             (55,64),(56,63),(56,63),(57,65),
             (56,60),(56,61),(57,65),(57,65),(55,64),(55,64)]
    for i,keys in enumerate(changes+changes[:19]):
        t=1+i*4
        if night:
            b.chord(4,t+.75,keys,.46,69)
            b.add(0,t+2.5,keys[1]+12,.32,64)
            if i%22 in (0,2,8,10,13,14,15,16,18,19,21):
                b.chord(6,t,keys,2.57,60,0)
        else:
            b.chord(2,t+.75,keys,.31,67)
            b.chord(0,t+2.5,keys,.26,67)
            if i%22 in (3,7,12,18):
                b.add(9,t+3.5,78,.14,69)


ARRANGEMENTS={
    'Route-50':(FIFTY,fifty),
    'Route-50-Night':(FIFTY_NIGHT,fifty),
    'Tangelo-Jungle':(JUNGLE,jungle),
    'Mikan-Island':(MIKAN,mikan),
    'Mikan-Thicket':(THICKET,thicket),
    'Mikan-Gym':(GYM,gym),
    'Mikan-Ranch':(RANCH,ranch),
    'Route-53':(GATE,gate),
    'Route-53-Night':(GATE_NIGHT,gate),
}
