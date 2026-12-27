"""Town, indoor, cave and script music between Valencia and Mikan."""
from math import log2

from .ensemble_regional import Band, down, pulse


TANGELO={
    0:(25,'Nylon offbeats',87,109), 1:(114,'Tenor pans',44,106),
    2:(0,'Piano',74,107), 3:(32,'Finger bass',63,116),
    4:(13,'Marimba',34,105), 5:(49,'Strings',56,92),
    6:(74,'Flute response',66,83), 9:(8,'Clave and skins',68,103),
}


def tangelo(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            # The falling line leads for eight beats, then becomes a
            # syncopated second voice under the pans.
            ch=2 if t<8 or 72<=t<88 else 4 if 40<=t<56 else 0
            b.part(row,ch,pulse(row,97 if t<8 else 86),.79)
        elif src==2:
            ch=4 if t<8 else 6 if 40<=t<56 or 88<=t<104 else 1
            b.part(row,ch,pulse(row,86 if t<8 else 93,12),.93,vib=(ch==6 and d>=2))
            if d>=1.5 and t>=8:
                b.add(2,t,k-12,.5,61)
        elif src==3:
            b.part(row,3,87+down(row),.79)
            if t>=8 and t%4==0:
                b.add(3,t,k-12,.8,72)
        else:
            b.hit(row,63 if n.pitch==6 else 37 if t%1 else 64,65+down(row))
    # Each pair traces the changing thirds and sevenths. Leave the
    # chromatic bass walk in the pickup uncovered.
    pairs=[(57,65),(60,65),(58,65),(62,65),(57,65),(54,62),(58,62),(58,64),
           (57,65),(60,65),(58,65),(58,65),(61,64),(54,62),(58,62),(58,64),
           (56,65),(58,67),(60,64),(54,62),(58,62),(60,64),(61,64),(54,62),
           (58,65),(61,65),(57,65),(60,65)]
    for i,keys in enumerate(pairs):
        t=8+4*i
        ch=0 if 8<=i<12 else 2
        b.chord(ch,t+.5,keys,.29,74)
        b.chord(ch,t+(2.5 if i%2==0 else 3),keys,.31,68)
        if i in (0,2,8,10,16,17,18,20,21,24,26):
            b.chord(5,t,keys,3.42,66,0)
        b.add(9,t,36,.17,71)
        b.add(9,t+2.5,78,.13,58)


CENTER={
    0:(0,'Countermelody',86,109), 1:(11,'Vibraphone',49,107),
    2:(44,'Pizzicato',31,108), 3:(35,'Round bass',63,111),
    4:(25,'Guitar',80,110), 5:(114,'Steel pans',70,103),
    6:(10,'Chimes',59,96), 9:(8,'Brushes',67,108),
}


def center(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        # The first pulse changes sides between the A and B phrases.
        if src==1:
            b.part(row,2 if n.pan<64 else 0,pulse(row,84),.72)
        elif src==2:
            b.part(row,5 if 33.5<=t<49.5 else 1,pulse(row,94,12),.83)
            if t<2 or d>=1.5 or t>=61:
                b.add(6,t,k,.27,67)
        elif src==3:
            b.part(row,3,89+down(row),.96)
            if t%2>=1 and t>1:
                b.add(2,t,k+12,.24,61)
        else:
            # One noise voice, changing the weight of the backbeat.
            b.hit(row,82 if d<1 else 42,63+down(row))
    for i,chord in enumerate([(62,66),(61,64),(61,69),(62,66),
                              (62,66),(61,64),(61,69),(62,66),
                              (59,67),(59,64),(62,66),(61,64),
                              (59,67),(59,64),(62,66),(61,64)]):
        t=1.5+i*4
        b.chord(4,t+.5,chord,.35,74)
        b.chord(4,t+2.5,chord,.32,70)
        b.add(9,t,36,.19,67)
        b.add(9,t+2,37,.12,58)


MART={
    0:(28,'Scratch guitar',69,115), 1:(0,'Honky tonk runs',40,114),
    2:(114,'Pan answers',83,105), 3:(35,'Slap bass',65,107),
    4:(27,'Clean guitar',68,104), 5:(13,'Marimba',38,101),
    6:(62,'Brass punches',77,98), 9:(8,'Swing kit',56,111),
}


def mart(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1 and t<6:
            # soundinput $6b on the middle of each count-in beat.
            assert row[7]==(6,-3)
            b.part(row,0,104,.99,bend=True)
        elif src in (1,2) and (6<=t<8 or 62<=t<64):
            # The chromatic two-part spill is 22 notes per second
            # per hand. Stagger the colors, leave every attack intact.
            b.part(row,1 if src==1 else 2,pulse(row,75,7),.76)
        elif src==1:
            b.part(row,5 if k<76 else 1,pulse(row,84,7),.83)
        elif src==2:
            ch=4 if 40<=t<58 or n.duty==3 else 6 if d>=.5 else 2
            b.part(row,ch,pulse(row,90,8),.89,vib=(ch==4 and d>=1))
        elif src==3:
            b.part(row,3 if k<60 else 5,89+down(row),.79)
            if t%1==0 and k<53:
                b.add(0,t+.025,k+12,.16,74)
        else:
            key,level={9:(42,78 if t<6 else 60),1:(38,90),12:(49,77),
                       4:(45,81),2:(37,73),7:(36,84)}[n.pitch]
            b.hit(row,key,level+down(row,10))
    for t in (0,1,2,3,4,5,8,10,14,18,22,26,30,34,38,42,46,50,54,58):
        b.add(9,t,36,.14,82)
    for t,keys in ((10,(63,71)),(14,(63,71)),(18,(61,64)),(22,(61,66)),
                   (26,(63,71)),(30,(63,71)),(34,(61,64)),(38,(61,66))):
        b.chord(6,t+.5,keys,.24,66,0)
        b.chord(6,t+2.5,keys,.19,58,0)


CAVE={
    0:(11,'Left reflection',28,89), 1:(10,'Crystal call',90,106),
    2:(8,'Harp ostinato',50,116), 3:(50,'Cellos',63,94),
    4:(74,'Distant flute',73,94), 5:(13,'Hollow wood left',21,94),
    6:(44,'Hollow wood right',105,87), 9:(8,'Droplets',64,86),
}


def cave(c):
    b=Band(c)
    # The augmented ostinato changes root every sixteen beats. The
    # independent eleven-beat pulse moves through it eleven times
    # before all the voices return together at the loop marker.
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        phrase=int(t//32)%11
        if src==1:
            b.part(row,0,62 if phrase in (3,8) else 55,.78)
        elif src==2:
            flute=phrase in (2,3,7,9) and k<85
            b.part(row,4 if flute else 1,86 if flute else 78,.86)
        elif src==3:
            b.part(row,2,83+down(row),.72)
            if t%4==0:
                b.add(3,t,k-12,3.63,66)
                if phrase in (1,3,4,6,8,9):
                    b.add(3,t+.31,k+4,3.24,53)
            if t%8==1 and phrase in (0,5,6,10):
                b.add(0,t+.23,k+12,1.74,51)
        else:
            # The GBC drum actually pans L/R. Shadow it with two
            # panned wood attacks so the kit can stay on channel 10.
            b.hit(row,76,54)
            b.add(5 if n.pan<64 else 6,t,63,.112,62)


HEAL={
    0:(11,'Healing chime',53,112), 1:(27,'Pulse glissando',76,90),
    2:(0,'Felt piano',81,112), 3:(8,'Harp',39,110),
    4:(10,'Music box',65,96),
}


def heal(c):
    from island_music import REFRESH
    b=Band(c)
    # The octave on pulse 1 is unspecified. Use the actual first
    # eight CGB register values at each chirp (volume 8, decay 1).
    # Fold the second and third starts by octaves to fit the mixer.
    slides={
        .5:(0,(1893,1747,1601,1455,1308,1162,1016,869)),
        1:(12,(2009,1979,1949,1919,1888,1857,1827,1797)),
        1.5:(24,(2021,2007,1993,1979,1965,1950,1936,1922)),
        3:(0,(1959,1883,1807,1731,1654,1578,1501,1425)),
        4:(0,(1963,1887,1811,1735,1658,1581,1504,1428)),
    }
    for row in b.lines:
        src,t,d,k,*_=row
        if src==1:
            drop,registers=slides[t]
            b.add(1,t,k,.061/b.beat,62)
            for i,reg in enumerate(registers):
                heard=69+12*log2(131072/(2048-reg)/440)
                c.wheel(1,t+i/(REFRESH*b.beat),heard-k-drop)
            c.wheel(1,t+.18/b.beat,0)
        elif src==2:
            b.part(row,0,98,.8)
            b.add(4,t,k,1.82 if t==3 else .47,78)
        else:
            b.part(row,2,92,.92)
            b.add(3,t+.026,k+12,.37,79)
    b.chord(3,3.10,(59,64,68,71),.52,70,.089)


ROCKET={
    0:(60,'Low horns',83,97), 1:(27,'Solo electric',56,103),
    2:(29,'Overdrive',76,95), 3:(35,'Prowling bass',62,109),
    4:(62,'High brass',42,97), 5:(28,'Muted guitar',40,111),
    6:(50,'String runs',70,89), 9:(16,'Arena kit',63,108),
}


def rocket(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=6 if k>=78 or n.duty==3 else 5 if d<=.25 and k<=66 else 0
            b.part(row,ch,pulse(row,85,11),.84)
        elif src==2:
            # The opening octave snap returns as a single descending
            # run. Give the long high notes their own delayed shake.
            ch=4 if t<4.5 or (n.duty==3 and d<1) else 1
            if ch==1 and d>=1.5:
                b.singing(row,ch,pulse(row,92,12),.36)
            else:
                b.part(row,ch,pulse(row,92,12),.81)
            if d>=1.5:
                b.add(4,t,k-12,.39,71)
        elif src==3:
            b.part(row,3,88+down(row),.81)
            if k<=60 and (d>=.5 or t%4==.5):
                b.add(2,t,k-12,min(.59,d*.81),70)
        else:
            key,level={1:(38,82),2:(36,88),3:(42,67),
                       4:(38,79),7:(45,73),11:(46,65)}[n.pitch]
            b.hit(row,key,level+down(row))
    for t in (4.5,8.5,12.5,16.5,36.5,40.5,44.5,48.5,52.5,56.5,60.5,64.5):
        # Alternate C minor and its flattened fifth. Release on the
        # figure's written cuts, including the stop before the scale.
        low=51 if (t-4.5)%8==0 else 54
        b.chord(5,t+.5,(48,low),.19,73,0)
        b.add(9,t,36,.16,83)
        b.add(9,t+2,36,.14,75)
    for t in (20.5,36.5,52.5,68.5,84.5,100.5):
        b.add(9,t,49,.14,72)


TRACEY={
    0:(25,'Nylon guitar',88,105), 1:(114,'Sketchbook pans',45,105),
    2:(0,'Piano',34,111), 3:(32,'Walking bass',64,117),
    4:(13,'Wooden keys',77,102), 5:(49,'Swell strings',80,101),
    6:(74,'Flute replies',60,87), 9:(8,'Hand kit',70,109),
}


def tracey(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            # Volume envelopes $0f/$0d swell from silence on this
            # pass. Keep the rising sustained voice behind the pans.
            if n.env in (15,13):
                b.part(row,5,82,.97)
            else:
                b.part(row,4 if d<=.25 else 0,pulse(row,84),.79)
        elif src==2:
            ch=6 if 36<=t<60 or 132<=t<156 else 2 if n.duty==2 else 1
            b.part(row,ch,pulse(row,91,12),.87,vib=(ch==6 and d>=1.5))
        elif src==3:
            b.part(row,3,88+down(row),.79)
            if t%4==0 and d<=.5:
                b.add(3,t,k-12,.57,64)
        else:
            key,level={2:(82,65),1:(36,80),4:(39,76),3:(64,70)}[n.pitch]
            if t<3.5: level+=12
            b.hit(row,key,level+down(row))
    for start in (4,68,100):
        for j,keys in enumerate(((60,64),(58,65),(57,64),(56,60),
                                 (60,64),(58,65),(57,64),(56,60))):
            t=start+j*4
            b.chord(2,t+.75,keys,.25,71)
            b.chord(0,t+2.5,keys,.27,69)
            b.add(9,t+1.5,63,.12,62)
    for t in (36,40,44,48,52,56,132,136,140,144,148,152):
        b.add(9,t+2.75,76,.15,65)
        b.add(9,t+3.5,64,.15,72)


CROSS={
    0:(62,'Brass figures',84,92), 1:(27,'Electric lead',52,107),
    2:(29,'Power chords',39,94), 3:(34,'Picked bass',63,106),
    4:(50,'High strings',66,89), 5:(28,'Muted guitar',86,112),
    6:(0,'Percussive piano',40,103), 9:(16,'Arena kit',64,108),
}


def cross(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=4 if n.duty==3 or d>=2 else 0
            b.part(row,ch,76 if t==2 else pulse(row,86,11),.87)
        elif src==2:
            if d>=1.5:
                b.singing(row,1,pulse(row,94,12),.30)
            else:
                b.part(row,1 if n.duty==3 else 4,pulse(row,93,12),.84)
            if t>=32 and d>=.75:
                b.add(6,t,k-12,.34,73)
        elif src==3:
            b.part(row,3,89+down(row),.8)
            if k<=50 and t%2==0:
                b.add(2,t,k,.54,73)
            elif k>=49 and t%1==.5:
                b.add(5,t,k,.21,73)
        else:
            key,level={1:(36,89),4:(38,78),2:(45,72),7:(46,65),
                       12:(49,74),3:(42,67),9:(37,67),5:(39,70),8:(46,66)}[n.pitch]
            b.hit(row,key,level+down(row))
    for t in range(4,100,8):
        b.add(9,t,36,.16,82)
        b.add(9,t+3.5,45,.14,69)
        b.add(9,t+4,36,.16,80)
        if t<36 or t>=68:
            b.add(9,t+7,45,.13,72)
            b.add(9,t+7.5,45,.14,79)


ARRANGEMENTS={
    'Tangelo-Island':(TANGELO,tangelo),
    'Pokemon-Center':(CENTER,center),
    'Poke-Mart':(MART,mart),
    'Altering-Cave':(CAVE,cave),
    'Rocket-Overture':(ROCKET,rocket),
    'Meet-Tracey':(TRACEY,tracey),
    'Meet-Cross':(CROSS,cross),
    'Heal':(HEAL,heal),
}
