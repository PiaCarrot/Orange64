"""Music from Mandarin North through Pinkan, in original quarter-note positions."""
from .ensemble_regional import Band, down, pulse


MANDARIN = {
    0:(8,'Harp',37,100), 1:(74,'Flute',63,91), 2:(25,'Nylon guitar',83,104),
    3:(32,'Finger bass',64,110), 4:(0,'Piano',79,110),
    5:(50,'Bowed strings',56,87), 6:(11,'Vibraphone',44,100),
}


def mandarin(c):
    # The three voices open in different registers, with no drum track.
    # Leave the gaps between the grace notes. Move the tune to the guitar
    # when pulse one breaks into sixteenths, then bring back the flute.
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            if 48<=t<104 and d<=.5:
                b.part(row,0 if int(t*2)%2 else 4,pulse(row,70),.82)
            else:
                b.part(row,5,pulse(row,78),.94)
        elif src==2:
            ch=1 if t<48 or t>=104 else 2 if t<80 else 6
            b.part(row,ch,pulse(row,89),.94,vib=ch==1 and d>=1 and k<=84)
            if d>=1.5 and k>=67:
                b.add(5,t+.075,k-12,d-.11,58)
        elif k>=54:
            b.part(row,4 if t<48 else 2,80+down(row),.91)
        else:
            b.part(row,3,84+down(row),.84)
            if t%4==0 and t not in (32,40,84):
                b.add(2,t+.04,k+12,.62,65)
    for t in (0,4,8,16,32,108,112,116):
        b.add(0,t+.72,61,.59,64)
        b.add(0,t+1.24,66,.68,58)
    for t in (48,80):
        for i,(lo,hi) in enumerate(((59,66),(59,68),(58,65),(63,70),
                                   (56,63),(61,68),(54,61))):
            b.chord(5,t+4*i,(lo,hi),2.9,57,.06)


RADIO = {
    0:(28,'Muted guitar',75,103), 1:(60,'Low horns',43,97),
    2:(27,'Electric guitar',69,106), 3:(35,'Electric bass',62,110),
    4:(0,'Piano',83,101), 5:(62,'Brass',56,99),
    6:(50,'Strings',35,86), 9:(16,'Arena kit',64,102),
}


def radio(c):
    # The wave channel jumps two octaves for the high solo. Give it the
    # electric guitar, while the two lower riffs take over bass and rhythm.
    b=Band(c)
    kit={1:(42,62),2:(37,64),3:(36,83),6:(38,78),7:(45,70),
         8:(46,62),9:(39,70),10:(45,76),11:(42,58),12:(49,70)}
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        a=t%192
        if src==1:
            ch=3 if 160<=a<184 and k<55 else 0 if k<61 and d<=.5 else 1 if d>=1 else 4
            b.part(row,ch,pulse(row,82),.73 if d<=.5 else .91)
        elif src==2:
            ch=2 if a<32 or 64<=a<96 else 4 if 160<=a<184 else 5
            b.part(row,ch,pulse(row,89,12),.87,vib=ch==2 and d>=1.5)
        elif src==3:
            if k>=74:
                b.part(row,2,88+down(row),.97)
            elif k>=59:
                b.part(row,6 if d>=1 else 0,75+down(row),.85)
            else:
                b.part(row,3,92+down(row),.81)
            if a%4==0 and k<=55 and a not in (84,136):
                b.add(3,t,k-12,.36,66)
        else:
            key,level=kit[n.pitch]
            b.hit(row,key,level+down(row))
    for t in (0,8,16,192,200,208):
        b.chord(6,t+.5,(55,59),2.48,61)
        b.add(4,t+3.24,71,.25,60)
    for t in (32,48,224,240):
        b.chord(1,t,(47,54),1.2,72)
        b.add(4,t+1.46,59,.31,70)
    for t in (64,72,80,88):
        b.chord(6,t,(59,67 if t==64 else 66),1.22,57)
    for i,k in enumerate((45,45,47,49,45,48,50,51)):
        b.add(0,128+4*i+.5,k+12,.36,78)
        b.add(0,128+4*i+2.5,k+12,.41,68)


SOUTH = {
    0:(13,'Marimba',38,105), 1:(114,'Tenor pans',55,100),
    2:(25,'Acoustic guitar',79,103), 3:(32,'Finger bass',62,115),
    4:(62,'Brass',70,94), 5:(74,'Flute',62,88),
    6:(0,'Piano',80,105), 9:(8,'Island kit',68,105),
}


def south(c):
    # The low guitar doubles the opening bass on offbeats. The two high
    # calls after beat 80 leave space for the bass to climb underneath.
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=2 if t<16 or t>=88 else 4 if 80<=t else 6 if t<48 else 0
            b.part(row,ch,pulse(row,80),.71 if ch==2 else .85)
        elif src==2:
            ch=0 if t<16 else 1 if t<48 else 5 if t<80 else 4 if t<88 else 1
            b.part(row,ch,pulse(row,90,11),.9,vib=ch==5 and d>=1)
            if t%4==0 and 16<=t<48 and k!=79:
                b.add(2,t+.03,k-12,.27,66)
        elif src==3:
            b.part(row,3,88+down(row),.81)
        else:
            key,level={4:(36,83),6:(45,70),8:(82,69),9:(38,82)}[n.pitch]
            b.hit(row,key,level+down(row))
    for i,pair in enumerate(((60,63),(58,68),(58,65),(60,63))*2):
        t=16+i*4
        b.chord(2,t+.5,pair,.35,74)
        b.chord(2,t+2.75,pair,.31,68)
        b.add(9,t+3.5,63,.12,61)
    for i,k in enumerate((51,50,51,53)*2):
        t=48+i*4
        b.add(6,t+.75,k+12,.33,67)
        b.add(6,t+2.5,k+19,.22,72)
    for t in (0,4,8,12,88,92,96,100,104,108,112,116):
        b.add(9,t+1.5,64,.14,64)
        b.add(9,t+3.5,63,.14,69)

SUNBURST = {
    0:(11,'Vibraphone',42,99), 1:(25,'Acoustic guitar',82,106),
    2:(74,'Flute',58,89), 3:(32,'Finger bass',64,110),
    4:(114,'Steel pan',75,98), 5:(49,'Warm strings',43,86),
    6:(10,'Music box',79,96), 9:(8,'Hand percussion',66,99),
}


def sunburst(c):
    # Sound the glassy glissando on the music box and let the pan
    # take the reply. The wave line changes to walking bass at bar nine.
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=6 if k>=78 else 0 if 32<=t<80 else 1
            b.part(row,ch,pulse(row,77),.84)
            if d>=2:
                b.add(5,t+.05,k,d-.1,61)
        elif src==2:
            ch=2 if t<32 or 64<=t<81 else 4
            b.part(row,ch,pulse(row,89),.93,vib=ch==2 and d>=1.5)
            if d>=1 and t>=40:
                b.add(6,t+.49,k+12,.36,48)
        elif src==3:
            b.part(row,3 if k<57 else 1,83+down(row),.82)
        else:
            key,level={2:(37,69),3:(63,71),4:(36,80),6:(64,65),
                       8:(82,58),9:(39,68)}[n.pitch]
            b.hit(row,key,level+down(row))
    # D major. The second eight bars take a detour through E minor
    # and F sharp dominant before returning to the G pedal.
    voicings=((54,57),(54,61),(59,62),(57,64),(55,62),(59,66),(55,62),(59,62),
              (54,57),(54,61),(55,59),(55,64),(54,61),(56,62),(55,62),(57,64))
    for i,pair in enumerate(voicings):
        t=i*4
        b.chord(5,t+.08,pair,2.1,55,.062)
        if i>=8:
            b.chord(1,t+2.5,pair,.39,68)
    for t in (68,76,84,92):
        b.add(9,t+.5,78,.15,59)
        b.add(9,t+1.5,78,.14,53)


CAVE = {
    0:(8,'Harp',37,102), 1:(11,'Vibraphone',79,103),
    2:(0,'High piano',44,106), 3:(35,'Round bass',64,100),
    4:(50,'Bowed strings',63,86), 5:(10,'Music box',79,96),
    6:(46,'Pizzicato',47,94), 9:(8,'Cave percussion',64,95),
}


def cave(c):
    # Each phrase climbs higher until the piano touches C7. Keep the
    # bass ostinato light and spread the echoes across the two sides.
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            b.part(row,4 if d>=.75 else 0,pulse(row,73),.94)
        elif src==2:
            ch=2 if k>91 else 5 if k>=81 else 1 if k>=64 else 0
            b.part(row,ch,pulse(row,83,11),.89)
            if t%2==0 and 32<=t<128:
                b.add(0,t+.625,k-12,.36,55)
                if t%4==2:
                    b.add(1,t+1.25,k-12,.26,44)
        elif src==3:
            b.part(row,6 if t%1 else 3,77+down(row),.77)
            if t%4==0:
                b.add(4,t+.03,k+12,2.4,52)
        else:
            key,level={6:(45,63),7:(64,65),11:(82,48)}[n.pitch]
            b.hit(row,key,level+down(row))
    for t in (0,8,16,24,128,136,144):
        b.add(1,t+.75,67,.52,51)
        b.add(5,t+1.5,79,.42,47)


COVE = {
    0:(25,'Nylon guitar',81,104), 1:(114,'Tenor pans',60,104),
    2:(13,'Marimba',43,103), 3:(32,'Finger bass',64,115),
    4:(74,'Flute',55,87), 5:(49,'Warm strings',40,88),
    6:(0,'Piano',76,101), 9:(8,'Island kit',66,103),
}
COVE_NIGHT = {
    0:(8,'Harp',81,103), 1:(11,'Vibraphone',51,103),
    2:(25,'Acoustic guitar',39,109), 3:(35,'Round bass',64,104),
    4:(74,'Flute',63,85), 5:(50,'Soft strings',42,82),
    6:(0,'Piano',79,104),
}


def cove(c):
    # The night score reuses the three pitched lines at a slower tempo
    # and drops the noise voice. Preserve the quiet approach to the cove.
    b=Band(c)
    night=c.parts is COVE_NIGHT
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=0 if t<32 or t>=80 else 2 if t<55 else 5
            b.part(row,ch,pulse(row,79,11),.86 if night else .75)
        elif src==2:
            ch=1 if t<32 or 64<=t<80 else 4 if t<64 else 6
            b.part(row,ch,pulse(row,89,12),.95,vib=ch==4 and d>=1)
            if d>=1.5:
                b.add(0,t+.625,k-12,.48,62)
        elif src==3:
            ch=2 if k>=59 else 3
            b.part(row,ch,83+down(row),.86 if night else .77)
            if t%4==0:
                b.add(6,t+.5,k+12,.51,69)
        else:
            key,level={8:(42,63),9:(36,82),11:(38,74),12:(82,61)}[n.pitch]
            b.hit(row,key,level+down(row))
    for i,pair in enumerate(((57,64),(57,64),(57,61),(55,62),
                             (54,61),(57,61),(55,62),(55,62))):
        t=4*i
        b.chord(5,t+.03,pair,2.44,54)
        b.chord(6 if night else 0,t+2.5,pair,.41,63)
    for t in (34,42,50,58):
        b.add(0,t+.75,64,.26,58)
        b.add(6,t+1.5,69,.42,56)


PINKAN = {
    0:(13,'Marimba',38,97), 1:(114,'Steel pan',73,101),
    2:(25,'Acoustic guitar',81,101), 3:(32,'Finger bass',63,108),
    4:(74,'Flute',58,89), 5:(46,'Pizzicato',47,98),
    6:(0,'Piano',76,107), 9:(8,'Hand percussion',68,103),
}
PINKAN_NIGHT = {
    0:(8,'Harp',40,100), 1:(11,'Vibraphone',77,105),
    2:(25,'Nylon guitar',80,105), 3:(35,'Round bass',64,104),
    4:(74,'Flute',54,83), 5:(49,'Warm strings',46,87),
    6:(0,'Felt piano',68,110),
}


def pinkan(c):
    # Eighth notes carry the pulse here. Preserve the two-beat turnaround
    # and its pickup in the original 34-beat loop.
    b=Band(c)
    night=c.parts is PINKAN_NIGHT
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=2 if t<8 else 0 if t<24 or k>72 else 6
            b.part(row,ch,pulse(row,80),.83 if night else .75)
        elif src==2:
            ch=4 if 8<=t<20 and k<=83 else 1
            b.part(row,ch,pulse(row,88,12),.93,vib=ch==4 and d>=.5)
            if k>=84 and d>=.5:
                b.add(6,t+.02,k-12,min(d,.36),65)
        elif src==3:
            ch=2 if k>=60 else 3
            b.part(row,ch,83+down(row),.78)
            if t%2==0 and 8<=t<22:
                b.add(5,t+.06,k+12,1.32 if night else .23,60)
        else:
            key,level={5:(82,58),6:(63,72),8:(78,65)}[n.pitch]
            b.hit(row,key,level+down(row))
    for i in range(7):
        t=8+2*i
        b.add(6,t+.75,62 if i%2==0 else 63,.27,60)
        b.add(0,t+1.375,69 if i%2==0 else 70,.22,55)
    for t in (0,2,4,6):
        b.chord(5,t+.5,(57,62),.88 if night else .21,56)
    for t in (24,32):
        b.add(5,t+.5,59,.87 if night else .22,62)
        b.add(5,t+2.5,57,.87 if night else .22,58)

LOOKER = {
    0:(46,'Pizzicato',41,101), 1:(62,'Brass',66,95), 2:(27,'Clean guitar',81,101),
    3:(35,'Round bass',64,111), 4:(60,'Horns',46,96),
    5:(0,'Piano',79,104), 6:(50,'Bowed strings',61,90), 9:(16,'Arena kit',65,102),
}


def looker(c):
    # A four-beat entrance, two short questions, then descending bass.
    # Let the strings and horns sustain under the clipped guitar reply.
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=0 if d<=.5 and k<=77 else 4 if k<=69 else 5
            b.part(row,ch,pulse(row,80),.73 if d<=.5 else .91)
        elif src==2:
            ch=1 if t<32 or t>=76 else 2
            b.part(row,ch,pulse(row,88,12),.91,vib=ch==2 and d>=1.5)
            if t%4==0 and t!=84:
                b.add(6,t+.03,k-12,.93,62)
        elif src==3:
            b.part(row,3,89+down(row),.76)
        else:
            key,level={1:(42,59),3:(36,83),5:(46,61),6:(45,74),
                       8:(49,66),10:(38,79),12:(39,64)}[n.pitch]
            b.hit(row,key,level+down(row))
    for t in (4,8,28,32):
        b.chord(5,t+.5,(62,65),.24,67)
        b.chord(5,t+2.75,(62,69),.34,64)
    for t in (60,76):
        for i,k in enumerate((50,48,46,45)):
            b.add(6,t+4*i,k+12,1.53,63)
            b.add(4,t+4*i+1.5,k+(18 if i==2 else 19),.42,68)


YELLOW = {
    0:(8,'Harp',43,110), 1:(74,'Flute',65,92), 2:(0,'Piano',80,107),
    3:(32,'Finger bass',64,111), 4:(11,'Vibraphone',38,98),
    5:(50,'Bowed strings',54,92), 6:(62,'Trumpets',70,91),
    9:(8,'Light kit',67,98),
}


def yellow(c):
    # The two pulses harmonize very high. Use the piano's low register
    # to answer the trumpet rather than double the upper notes in unison.
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=0 if t<9 or 40<=t<56 else 5 if d>=.75 else 2
            b.part(row,ch,pulse(row,77,8),.83)
        elif src==2:
            ch=1 if k<=84 and (t<25 or 57<=t<73) else 6 if 25<=t<57 else 4
            b.part(row,ch,pulse(row,83,11),.92,vib=ch==1 and d>=1)
            if t%2==1 or d>=1.25:
                b.add(2,t+.05,k-24,min(d,.85),68)
        elif src==3:
            b.part(row,3,85+down(row),.79)
        else:
            key,level={2:(37,62),4:(36,82),5:(38,72),7:(45,71),
                       8:(82,61),9:(63,70),11:(49,59),12:(39,63)}[n.pitch]
            b.hit(row,key,level+down(row))
    for i,k in enumerate((40,50,48,47,40,50,45,47)):
        t=8+i*4
        b.add(0,t+.5,k+24,.46,60)
        b.add(0,t+1.25,k+31,.36,57)
        b.add(5,t+2,k+(7 if i==2 else 12),.92,57)


FOUR = {
    0:(25,'Nylon guitar',80,104), 1:(114,'Steel pans',59,105), 2:(13,'Marimba',41,101),
    3:(32,'Finger bass',64,109), 4:(74,'Flute',64,88),
    5:(49,'Warm strings',46,91), 6:(11,'Vibraphone',72,98),
    9:(8,'Island kit',67,104),
}


def four_island(c):
    # Prima's approach on Route 55 and her return after the battle.
    # Flute takes the melody from the steel pan on the second pass.
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=6 if k>=80 or t<8 else 2 if t<40 else 0
            b.part(row,ch,pulse(row,79),.8)
        elif src==2:
            ch=1 if t<40 or t>=80 else 4
            b.part(row,ch,pulse(row,90,12),.93)
            if d>=1.5:
                b.add(5,t+.05,k-12,d-.1,62)
        elif src==3:
            b.part(row,3,88+down(row),.82)
            if t%4==0 and t not in (8,12,44):
                b.add(0,t+.5,k+12,.34,69)
        else:
            key,level={1:(49,65),2:(37,69),3:(36,79),5:(45,69),
                       7:(63,69),8:(82,58),9:(38,76),11:(64,67)}[n.pitch]
            b.hit(row,key,level+down(row))
    for t in (8.5,40.5):
        for i,pair in enumerate(((57,61),(52,61),(54,62),(52,64),
                                 (59,62),(52,61),(54,59),(56,59))):
            b.chord(5,t+4*i+.08,pair,1.66,55,.048)
            b.chord(2,t+4*i+2.5,pair,.23,60)


MAGIKARP = {
    0:(25,'Nylon guitar',86,103), 1:(114,'Steel pans',57,109),
    2:(13,'Marimba',36,101), 3:(32,'Finger bass',64,111),
    4:(74,'Flute',68,87), 5:(44,'Pizzicato',76,93),
    6:(11,'Vibraphone',54,97), 9:(8,'Hand percussion',67,103),
}


def magikarp(c):
    # Keep the two-note pickup outside the loop. The repeated call on
    # bars 5 and 6 climbs to high F and falls in a single triplet.
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            ch=1 if t<8 or 16<=t<24 else 4 if t<16 else 6
            b.part(row,ch,pulse(row,89),.90,vib=ch==4 and d>1)
            if d>1:
                b.add(5,t+.256,k-12,.37,66)
                b.add(2,t+1.5,k-12,.29,65)
        elif src==2:
            b.part(row,3,pulse(row,90),.59 if d>=1 else .87)
            if t>=1:
                b.add(5,t+1.26,k+12,.28,67)
        elif src==3:
            b.part(row,2 if t<16 else 0,83+down(row),.72)
            chord=(60,64,67) if (t-1)%8<4 else (60,65,69)
            b.chord(0,t+.57,chord,.28,62,.027)
        else:
            b.hit(row,36 if n.pitch==4 else 37,71+down(row))
            if n.pitch==12:
                b.add(9,t+.72,82,.08,62)
    for t in (6,14,30):
        for j,k in enumerate((65,69,72,69)):
            b.add(2,t+.25*j,k,.20,67-3*j)


SKATEBOARD = {
    0:(25,'Rhythm guitar',42,99), 1:(27,'Lead guitar',68,107),
    2:(13,'Marimba',81,94), 3:(32,'Finger bass',63,111),
    4:(114,'Steel pan',54,102), 5:(28,'Muted guitar',84,96),
    6:(0,'Piano',45,102), 9:(8,'Island kit',64,99),
}


def skateboard(c):
    b=Band(c)
    # The opening is a pickup. The downbeats all fall a half beat after
    # the grid, including the return to the first tune at the loop tail.
    for row in b.lines:
        src,t,d,k,_,n,*_=row
        beat=(t-.5)%4
        middle=36.5<=t<52.5
        build=52.5<=t<76.5
        if src==1:
            ch=2 if middle else 6 if 16.5<=t<36.5 or build else 0
            b.part(row,ch,pulse(row,77),.84)
        elif src==2:
            ch=4 if middle or 16.5<=t<28.5 else 1
            b.part(row,ch,pulse(row,91,12),.94,vib=d>=1)
            if d>=1.5:
                b.add(2,t+.75,k-12,.34,60)
        elif src==3:
            # Keep the quick wave arpeggio intact, with its high answers
            # on marimba and a lower guitar accent between bass attacks.
            ch=2 if k>=60 else 3
            b.part(row,ch,(76 if ch==2 else 89)+(8 if beat in (0,2) else 0),.95)
            if ch==3 and beat in (0,2):
                b.add(5,t+.5,k,.20,76)
                b.add(3,t,k-12,.55,79)
        else:
            if n.pitch==1:
                b.hit(row,42,57 if beat%1 else 65)
            else:
                b.hit(row,39 if middle else 38,73 if beat%1 else 81)
    # Chopped offbeats leave the fast runs clear. Drop the rhythm guitar
    # for the pan break, then rebuild into the final two held notes.
    for i,pair in enumerate(((58,61),(59,63),(59,63),(58,61),
                             (59,63),(58,61),(59,63),(60,65),(61,65),
                             None,None,None,None,(59,63),(58,61),
                             (56,59),(59,63),(60,65),(61,65),
                             (58,61),(59,63),(59,63),(58,61))):
        t=.5+4*i
        for j in (0,2):
            b.add(9,t+j,36,.24,82 if j==0 else 75)
            if pair:
                b.chord(0 if i<17 else 6,t+j+.5,pair,.26,65)
            b.add(9,t+j+1,38,.18,70)
        if i in (3,8,12,18):
            for j,k in enumerate((45,42,45)):
                b.add(9,t+3.25+j*.25,k,.16,65+6*j)


ARRANGEMENTS={
    'Mandarin-North':(MANDARIN,mandarin),
    'Raticate-Radio':(RADIO,radio),
    'Route-68-South':(SOUTH,south),
    'Sunburst-Island':(SUNBURST,sunburst),
    'Crystal-Cave':(CAVE,cave),
    'Route-55':(COVE,cove),
    'Route-55-Night':(COVE_NIGHT,cove),
    'Pinkan-Island':(PINKAN,pinkan),
    'Pinkan-Island-Night':(PINKAN_NIGHT,pinkan),
    'Meet-Looker':(LOOKER,looker),
    'Meet-Yellow':(YELLOW,yellow),
    'Four-Island':(FOUR,four_island),
    'Magikarp':(MAGIKARP,magikarp),
    'Skateboard':(SKATEBOARD,skateboard),
}
