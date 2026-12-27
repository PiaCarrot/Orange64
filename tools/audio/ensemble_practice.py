"""Target Practice. Keep the radio groove and all five fanfare voices."""
from .ensemble_regional import Band, down, pulse


RADIO={
    0:(0,'Piano',78,110), 1:(114,'Tenor pan',52,110),
    2:(62,'Brass',68,98), 3:(34,'Pick bass',64,110),
    4:(27,'Clean guitar',39,104), 5:(25,'Nylon upstrokes',92,106),
    6:(13,'Wooden keys',34,102), 9:(8,'Radio kit',63,111),
}


def radio(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        # The two opening bars recur as the last eight beats of the loop.
        # The guitar chugs answer the pan in verse one and the horns in two.
        a=t-80 if t>=82 else t
        if src==1:
            if a<16:
                b.part(row,0,pulse(row,82,8),.78)
            elif a<50:
                b.part(row,0 if k>72 or d<.25 else 4,pulse(row,88,9),.85)
            else:
                b.part(row,0 if a<66 else 4,pulse(row,88,9),.91)
        elif src==2:
            # Keep the four-beat sustains and the sudden cut to the
            # chromatic flourish before each change of soloist.
            ch=4 if a<16 else 1 if a<32 or 50<=a<66 else 2
            if a>=81:
                ch=0
            if d>=1:
                b.singing(row,ch,pulse(row,96,10),.18 if ch==1 else .14)
                b.add(0,t,k-12,.38,69)
            else:
                b.part(row,ch,pulse(row,96 if ch!=2 else 91,10),.87)
            if 2<=a<16 and a%2==0:
                b.add(6,t,k+12,.22,65)
        elif src==3:
            b.part(row,3,91+down(row,9),.84)
            if a%2==0 and 50<=a<82:
                b.add(6,t,k+12,.22,71)
        else:
            key,level={3:(38,77),4:(36,88),8:(42,63)}[n.pitch]
            b.hit(row,key,level+down(row))
            if a%4==0 and n.pitch==8:
                b.add(9,t,36,.19,79)
            if a in (10,18,34,50,66):
                b.add(9,t,49,.20,68)
    # Leave the kit count-in exposed. Change the comping pattern at the
    # bridge, and break off before each pair of descending runs.
    for t in (2,6,10,14,18,22,26,30,34,38,42,46,82,86):
        b.chord(5,t+.5,(59,63,66),.23,77)
        b.chord(5,t+1.25,(63,66),.23,69)
        if t not in (14,30,46):
            b.chord(5,t+2.5,(59,61,65),.25,76)
            b.chord(5,t+3.25,(56,61),.21,67)
    for t,keys in zip(range(50,82,4),[(58,61,66),(59,63,68),(58,63,68),(58,61,67),
                                      (59,63,66),(59,61,65),(59,63,68),(59,63,68)]):
        b.chord(5,t+.75,keys,.38,76)
        b.chord(5,t+2.75,keys,.29,71)


MISS={0:(44,'Plucked strings',42,114), 1:(13,'Marimba',80,115),
      2:(0,'Lower piano',68,105), 3:(32,'Finger bass',64,111), 9:(8,'Wood block',55,112)}
BRONZE={0:(0,'Piano',37,111), 1:(114,'Tenor pan',77,108),
        2:(11,'Vibraphone',59,103), 3:(50,'Strings',66,92), 9:(8,'Island kit',61,108)}
SILVER={0:(0,'Piano',41,112), 1:(11,'Vibraphone',80,109), 2:(32,'Finger bass',63,111),
        3:(50,'Upper strings',55,96), 4:(8,'Harp',87,105), 9:(16,'Snare',59,109)}
GOLD={0:(60,'Horns',40,102), 1:(62,'Trumpets',78,102), 2:(0,'Grand piano',55,112),
      3:(47,'Timpani',64,109), 4:(50,'Upper strings',85,96), 9:(16,'Rolls',69,111)}
PLATINUM={0:(60,'Horns',44,107), 1:(62,'Trumpets',76,103), 2:(49,'Cellos',69,105),
          3:(47,'Timpani',55,112), 4:(50,'Upper strings',84,97),
          5:(0,'Grand piano',38,108), 9:(16,'Rolls',65,114)}


def miss(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,*_=row
        if src==1:
            b.part(row,0,91+down(row),.62)
        elif src==2:
            b.part(row,1,91 if d<1 else 95,.76)
            if t in (0,1,3,4,6):
                b.add(2,t,k-12,.37,68)
        elif src==3:
            b.part(row,2,85+down(row),.65)
            if t%1==0:
                b.add(3,t,k-12,.43,87)
        else:
            b.hit(row,76,86)


def bronze(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,*_=row
        if src==1:
            b.part(row,0,94+down(row),.82)
        elif src==2:
            b.part(row,1,89+down(row),.87)
        elif src==3:
            b.part(row,2,80+down(row),.79)
            b.add(0,t,k-24,.21 if t<1 else .48,82)
        else:
            b.hit(row,36,85)
    b.chord(3,1,(64,68,71),1.79,72)
    b.add(9,1,49,.23,73)


def silver(c):
    b=Band(c)
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src==1:
            b.part(row,0,88+down(row),.87)
            if t in (1,3,5,7):
                b.add(4,t+.06,k,.56,78)
        elif src==2:
            b.part(row,1,91+down(row),.92)
            if t>=3:
                b.singing(row,3,71+down(row),.15)
        elif src==3:
            b.part(row,2,87+down(row),.85)
        else:
            key,level={1:(36,79),2:(38,62),3:(49,71)}[n.pitch]
            b.hit(row,key,level+down(row))


def podium(c):
    b=Band(c)
    final=c.parts is PLATINUM
    for row in b.lines:
        src,t,d,k,v,n,*_=row
        if src in (1,2):
            # Chord stabs, the alternating rests between brass phrases,
            # then the long delayed vibrato of the final chord.
            b.singing(row,src-1,pulse(row,86 if src==1 else 90,11),.16)
            if src==2 and d>=1.5:
                b.add(4,t+.05,k-12,d-.1,81)
                if final:
                    b.add(5,t,k,.54,87)
        elif src==3:
            b.part(row,2,91+down(row),.89)
            if t%1==0 and k<=61:
                b.add(3,t,k-12,.54,84+down(row))
            if final and d>=1:
                b.add(5,t,k-12,.59,88)
        else:
            if n.pitch==2:
                b.hit(row,38,63+int((t%1)*11)+down(row))
            elif n.pitch==12 or d>=1:
                b.hit(row,49,80+down(row))
            else:
                b.hit(row,45 if final else 36,76+down(row))


ARRANGEMENTS={'Buenas-Password':(RADIO,radio), 'Medal-None':(MISS,miss),
              'Medal-Bronze':(BRONZE,bronze), 'Medal-Silver':(SILVER,silver),
              'Medal-Gold':(GOLD,podium), 'Medal-Platinum':(PLATINUM,podium)}
