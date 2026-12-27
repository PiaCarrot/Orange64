"""The two cues on either side of IslandWalker's trainer battles."""
from math import log2

from .ensemble_regional import Band, down, pulse
from island_music import REFRESH


ENCOUNTER = {
    0:(27,'Picked electric',45,106), 1:(13,'Racing marimba',84,96),
    2:(62,'Short brass',51,98), 3:(32,'Popping bass',64,114),
    4:(114,'Answering pans',78,104), 5:(25,'Offbeat guitar',35,98),
    6:(60,'Low horns',59,106), 9:(8,'Island kit',65,109),
}


def encounter(c):
    """Rising chromatic stabs, then a low melody against rapid pulse 1."""
    b=Band(c)
    assert (c.loop,c.end)==(5*c.ppq,37*c.ppq)
    for row in b.lines:
        src,t,d,k,_,n,*_=row
        if src==1:
            if t<4:
                b.part(row,0,pulse(row,94),.69)
            else:
                # CGB pulse 1 drops to volumes 5 and 4. Leave the racing
                # figure on the right, with pans accenting just the top.
                b.part(row,1,pulse(row,67,5),.61)
                if k>=84 and t<36:
                    b.add(4,t+.023,k-12,.17,65)
        elif src==2:
            if t<4.5:
                b.part(row,4 if n.duty==0 else 2,pulse(row,95,12),.75)
            elif t<5:
                b.part(row,0,89+int((t-4.5)*14),.91)
            elif 12<=t<20 or t>=28:
                b.singing(row,6,pulse(row,98),.16)
                if d>=1:
                    b.add(4,t+.025,k+12,.33,78)
            else:
                b.part(row,0,pulse(row,97),.83)
                if t>=21 or d>=1:
                    b.add(2,t+.018,k,.26,77)
        elif src==3:
            b.part(row,3,88+down(row,10)+(3 if n.env==22 else 0),.74)
        else:
            key={1:45,2:42,3:38,4:36,7:49}[n.pitch]
            b.hit(row,key,{36:91,38:87,42:61,45:80,49:74}[key]+down(row))
    # The opening beat at 4 is repeated after the 32-beat loop. Let the
    # original four-note turnaround make both entries into the main riff.
    for t in (0,1.5,3):
        b.add(6,t,53+int(t/1.5),.35,84)
    for t,chord in ((4,(53,60,69)),(8,(53,60,69)),(12,(56,63,72)),(16,(58,65,74)),
                    (20,(53,60,69)),(24,(53,60,69)),(28,(51,58,67)),(32,(49,56,65))):
        for j in (1.5,3.5):
            b.chord(5,t+j,chord,.28,70,.015)
        if t in (12,16,28,32):
            b.add(9,t+2.75,63,.12,69)
    for t in (3,11,19,27,35):
        b.add(9,t+.25,76,.13,58)


LAST = {
    0:(27,'Singing electric',79,107), 1:(50,'Arena strings',42,99),
    2:(62,'Trumpet line',56,100), 3:(35,'Electric bass',64,112),
    4:(29,'Power chords',40,95), 5:(60,'French horns',69,104),
    6:(47,'Kettledrums',73,92), 9:(16,'Arena kit',65,107),
}


def octave_slide(b,row):
    # Music_DrakeBattle_Ch1, slidepitchto 1, 4, C#. The driver adds
    # 23 to the C4 frequency register at the first eleven updates. It
    # holds the last value for one frame, then strikes C5 on the beat.
    _,t,d,k,_,_,beat,_,slide,_=row
    assert (t,d,k,slide)==(163.5,.5,60,(0,13))
    b.part(row,0,107,1.)
    for i in range(11):
        reg=1547+23*(i+1)
        b.c.wheel(0,t+i/(REFRESH*beat),69-k+12*log2(131072/(2048-reg)/440))
    b.c.wheel(0,t+d,0)


def last_stand(c):
    """The leader's final switch. Brass and guitar trade the two pulses."""
    b=Band(c)
    assert (c.loop,c.end)==(24*c.ppq,200*c.ppq)
    for row in b.lines:
        src,t,d,k,_,n,*_=row
        breaks=144<=t<176
        if src==1:
            if row[8]:
                octave_slide(b,row)
            elif breaks:
                # Keep the short, low chops separate from the two high
                # runs so the returning C5 can ring after the slide.
                b.part(row,0,pulse(row,96 if k>=69 else 89,9),.96 if k>=69 else .59)
            elif t<8 or 40<=t<56 or 72<=t<88 or 120<=t<144:
                b.part(row,0,pulse(row,86,11),.88,vib=d>=1.)
            elif 88<=t<120:
                b.part(row,5,pulse(row,82),.84)
            else:
                b.part(row,1,pulse(row,89),.97)
        elif src==2:
            if t<24 or 40<=t<56 or 72<=t<88 or t>=176:
                b.singing(row,2,pulse(row,92,12),.24)
            elif breaks:
                b.part(row,2,pulse(row,92,12),.67 if d<=.5 else .9,vib=d>=1.)
            elif 88<=t<104:
                b.singing(row,1,pulse(row,98,12),.17)
            else:
                b.singing(row,0,pulse(row,93,12),.29)
            if t in (0,2,4,8,16,40,44,48,52,72,76,80,84,136,176,180,184,188):
                b.add(5,t+.018,k-12,min(1.35,d),78)
        elif src==3:
            b.part(row,3,88+down(row,10),.6 if breaks else .86)
            if t%2==0 and (24<=t<88 or 120<=t<144):
                b.add(4,t+.025,k,.43,72 if t<56 else 79)
            if breaks and t%1==0:
                b.add(4,t+.01,k,.25,83)
            if t in (0,2,4,6,8,16,24,56,88,120,128,136,144,152,160,168,176,178,180,182,184,188,192,196):
                b.add(6,t,k-12 if k>=48 else k,.59,87 if t%8==0 else 78)
        else:
            key={1:38,2:42,3:45,4:36,5:45,6:46,8:42,9:49,10:38,11:38}[n.pitch]
            b.hit(row,key,{36:91,38:84,42:61,45:81,46:58,49:75}[key]+down(row))
            if n.pitch==9 and t%2==0:
                b.add(9,t,36,.18,92)
    # Chromatic brass introduction and the descending bass at 176.
    # The long final held notes decay into the exact downbeat at 24.
    for t,key in ((0,60),(2,58),(4,57),(6,57),(7,59),(120,56),(124,54),
                  (176,65),(178,64),(180,63),(182,61)):
        b.add(1,t,key,.94 if t>=6 and t<8 else 1.67,74)
    for t in (23,39,55,71,87,119,143,175,199):
        for j in range(3):
            b.add(9,t+.25*j,45 if j else 38,.16,69+6*j)


ARRANGEMENTS = {'Orange-Encounter':(ENCOUNTER,encounter),
                'Leaders-Last-Stand':(LAST,last_stand)}
