"""Shared articulation controls for the Orange Islands regional score."""
from bisect import bisect_right
from math import sin,pi

from .ensemble_bends import phrases, play
from .score_names import CUES


# Each unlooped voice has a fixed time budget from the existing compact
# bank. Entries are highest key, root, usable recording (s), release and
# encoding margin (s). This keeps new scores independent of the previous
# build directory and avoids growing the base bank for one held note.
LIMITS = {
    0: ((58,55,1.511,.271), (66,65,1.239,.271), (75,75,.771,.271), (127,85,2.341,.271)),
    8: ((70,65,1.016,.316), (127,79,.813,.316)),
    11: ((127,79,1.968,.270),),
    13: ((55,52,.614,.235), (65,60,.900,.235), (127,72,.881,.235)),
    25: ((47,45,.692,.284), (52,50,1.296,.284), (57,55,1.597,.284),
         (62,60,1.782,.284), (127,65,1.974,.284)),
    27: ((70,68,1.620,.157), (127,78,2.240,.157)),
    28: ((127,60,.388,.174),),
    29: ((127,48,.961,.101),),
    32: ((127,52,1.520,.199),),
    44: ((127,68,.938,.217),),
    46: ((55,54,.708,.234),(61,57,.668,.234),(69,66,.691,.234),
         (75,72,.645,.234),(127,78,.294,.234)),
    47: ((127,44,1.759,.264),),
    49: ((59,56,2.437,.284),(127,66,1.827,.284)),
    74: ((64,63,1.50,.183),(69,65,1.579,.183),(76,73,2.233,.183),
         (84,80,1.649,.183),(127,88,.359,.183)),
    114: ((51,48,.804,.277),(57,54,1.111,.277),(63,60,2.694,.277),
          (69,66,1.618,.277),(75,72,1.606,.277),(81,78,1.618,.277),
          (87,84,1.275,.277),(127,90,.655,.277)),
}


class Band:
    """Keep all three voices and noise hits. Fill only inside written phrases."""
    def __init__(self, chart):
        self.c=chart
        self.lines=list(phrases(dict(CUES)[chart.name], chart.assembly))
        self.beat=self.lines[0][6]
        assert all(r[6]==self.beat for r in self.lines)
        self.start=[]
        self.stop=[]
        for _,t,d,*_ in sorted(self.lines,key=lambda r:r[1]):
            if self.stop and self.stop[-1]+.00001>=t:
                self.stop[-1]=max(self.stop[-1],t+d)
            else:
                self.start.append(t)
                self.stop.append(t+d)

    def length(self,ch,k,d):
        if ch==9:
            # Keep the two kits' pre-existing recorded tails unchanged.
            kit=self.c.parts[ch][0]
            cap=({39:.088,45:.088} if kit==8 else
                 {36:.085,39:.049,45:.085,46:.067}).get(k,.105)
            return min(d,cap/self.beat)
        zones=LIMITS.get(self.c.parts[ch][0],())
        for hi,root,length,release in zones:
            if k<=hi:
                cap=(length*2**((root-k)/12)-release-.004)/self.beat
                assert cap>.018,(self.c.name,ch,k,cap)
                return min(d,cap)
        return d

    def part(self,row,ch,velocity,gate=.9,bend=False,vib=False):
        src,t,d,k,_,n,beat,sweep,slide,delay=row
        length=self.length(ch,k,d*gate)
        if bend or vib:
            play(self.c,ch,t,k,length,velocity,n,beat,sweep if bend else None,
                 slide if bend else None,delay,vibrato=vib)
        else:
            self.c.note(ch,t,k,length,velocity)

    def add(self,ch,t,key,d,v):
        i=bisect_right(self.start,t+.000001)-1
        if i<0 or self.stop[i]-t<.025 or t>=self.c.end/self.c.ppq:
            return
        d=min(d,self.stop[i]-t)
        self.c.note(ch,t,key,self.length(ch,key,d),v)

    def singing(self,row,ch,velocity,depth=.22):
        """Sustained solo. Keep the original vibrato rate and delayed onset."""
        from island_music import REFRESH
        _,t,d,k,_,n,beat,_,_,delay=row
        length=self.length(ch,k,d*.96)
        self.c.note(ch,t,k,length,velocity)
        if not n.vib: return
        onset=delay/REFRESH
        period=2*((n.vib&15)+1)/REFRESH
        width=length*beat-onset
        # Linearize the pulse changes with four wheel updates per period.
        for j in range(int(4*width/period)):
            dt=(j+1)*period/4
            shape=min(1,dt/.085,(width-dt)/.08)
            self.c.wheel(ch,t+(onset+dt)/beat,depth*shape*sin(2*pi*dt/period))
        self.c.wheel(ch,t+length,0)

    def chord(self,ch,t,keys,d,v,rake=.026):
        for i,key in enumerate(keys):
            self.add(ch,t+i*rake,key,d-i*rake,v-2*i)

    def hit(self,row,key,v):
        self.c.note(9,row[1],key,self.length(9,key,.74*row[2]),v)


def pulse(row, loud, base=10):
    """Accent actual dynamic and metrical changes in the pulse line."""
    _,t,_,_,_,n,*_=row
    return loud + ((n.env >> 4)-base)*3 + (6 if t%4==0 else 3 if t%1==0 else 0)


def down(row, strong=6):
    return strong if row[1]%2==0 else 3 if row[1]%1==0 else 0
