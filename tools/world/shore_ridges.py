"""Two climbs cut into the coastal escarpments of Routes 50 and 51.

All coordinates are shared between the field, ground baker and the collision
grid. A barrier occupies a two-unit strip between its upper and lower rims.
"""
import numpy as np


def stone_mask(objects):
    cells=objects[::2,::2]
    z,x=np.indices(cells.shape)*2
    head=(148<=x)&(x<184)&(36<=z)&(z<76)
    climb=(76<=x)&(x<112)&(8<=z)&(z<116)
    return ((head&np.isin(cells,list(b'#ru')))|(climb&np.isin(cells,list(b'#r'))))


def grades(y,u,v,distance,smooth):
    # The three flights descend east off the same forest shelf. Trace
    # the uphill *edge* through each turn, including the short landings.
    brink=np.select((v<=10,v<=26,v<=36,v<=42,v<=60,v<=90,v<=100),
                    (110,102,86,90,82,86,78),default=86)
    blend=smooth((v-3)/8)*smooth((116-v)/11)*smooth((112-u)/8)*smooth((u-54)/12)
    high=u<=brink
    coast=.13+np.minimum(.296*distance,1.05+.38*np.sin(.099*v+.19*u))
    ridge=2.48+.47*np.sin(v*.103)+.35*np.cos(v*.207)+.16*np.cos(u*.37+v*.15)
    ridge+=.9*smooth((brink-u)/8)
    y+=blend*(coast+high*ridge-y)
    for x,z in ((88,26),(84,42),(80,90)):
        # Continue into the approach on the *high* side of the bank.
        # Leave the landing, the trainer and the grass below in place.
        lane=(u>=x)&(u<=x+2)
        toe=coast[z//2+1,x//2]+.22
        amount=2.375 if z==42 else 2.625
        for i in range(3):
            y[lane&(v==z+2-2*i)]=toe+amount*i/2
        # Roll the bank into the sides of the upper flight. The shoulder
        # to the east is also a standing tile, right up to the brink.
        east=(u==x+4)
        y[east&(v==z-2)]=toe+amount
        y[east&(v==z)]=toe+amount*.69
        if z==42:
            y[(u==x-2)&(v==z)]=toe+amount*.73

    # Two nested ridges on Route 51. The narrow outer walk gains height
    # towards the north. It reaches the upper spine at the south saddle.
    lower=(((u>=154)&(u<=178)&(v>=36)&(v<=40)) |
           ((u>=150)&(u<=182)&(v>=40)&(v<=46)&((u>152)|(v>40))) |
           ((u>=154)&(u<=182)&(v>=46)&(v<=50)) |
           ((u>=162)&(u<=174)&(v>=50)&(v<=70)) |
           ((u>=166)&(u<=174)&(v>=70)&(v<=74)))
    upper=(((u>=158)&(u<=174)&(v>=42)&(v<=46)) |
           ((u>=166)&(u<=170)&(v>=46)&(v<=66)))
    # Hold the strand, the Rock Climb approach and both ends of the
    # bridge near sea level. Keep the forest on the inland shoulder.
    fade=smooth((u-142)/6)*smooth((192-u)/8)*smooth((v-27)/9)*smooth((82-v)/6)
    apron=.13+np.minimum(.29*distance,.59+.08*np.sin(.45*u+.59*v))
    base=4.18+1.28*smooth((69-v)/24)+.26*np.cos(.26*u+.127*v)
    base+=.17*np.sin(.47*u-.24*v)
    cap=base+2.59+1.95*smooth((67-v)/23)+.28*np.cos(.45*v+.11*u)
    # An UP_WALL closes its north edge only. Its southern side is part
    # of the upper walk, so the escarpment must start behind that cell.
    upper|=(v==40)&(u>=158)&(u<=174)
    lower|=(v==40)&(u>=150)&(u<=154)
    shape=np.where(upper,cap,np.where(lower,base,apron))
    # Buttresses on either side of the top of the T, and the wooded
    # back of the formation beyond its high northern parapet.
    for x,z,rise in ((154,42,3.55),(178,42,3.24)):
        shape[(u==x)&(v==z)]+=rise
    back=(v<=36)&(u>=154)&(u<=178)
    shape[back]=base[back]+2.34+.69*np.cos(.79*u[back])
    shoulder=(v==38)&(u>=158)&(u<=174)
    shape[shoulder]=cap[shoulder]-.54+.36*np.sin(.72*u[shoulder])
    y+=fade*(shape-y)
    # Route 51's 'r' cells are bare rock, including the inside of the
    # hairpin. Rise gently from both sides of the bend to the TM, with
    # a level patch at the pickup and a second rise to the summit.
    y+=.68*lower*~upper*smooth((v-58)/10)*smooth((76-v)/6)
    for i,level in enumerate((7.64,7.125,7.125,6.47,5.64,5.03,4.71,4.52)):
        y[30+i,83:86]=level
    y[34,82]=y[34,86]=5.32


def footholds(board,x,z,noise,soil,u,v):
    """Staggered handholds cut into both Rock Climb faces."""
    box=np.s_[(v-2)*15:(v+2)*15,(u-1)*15:(u+1)*15]
    a,b=x[box]-u,z[box]-v
    # Shallow sockets sit just behind the protruding grips. Leave the
    # original stone grain intact all the way between holds.
    rung=(b+.76)/.291
    a=a-.37*np.where(np.rint(rung)%2,1.,-1.)
    depth=np.square(a/.31)+np.square((rung-np.rint(rung))/.54)
    wall=(depth<1.08)&(rung>-.52)&(rung<5.53)
    shade=np.where(rung>np.rint(rung),.28,.74)+.054*noise[box]-.09*depth
    q=board[box]
    q[wall]=soil(shade)[wall]
