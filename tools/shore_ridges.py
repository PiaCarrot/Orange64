"""Align Route 50's three stairways and Route 51's basalt walk with their walls.

The mesh and the player's Y coordinate read the same even-grid samples.
Coordinates below are field units, converted from the source quadrants.
"""
import numpy as np


def grades(y, u, v, distance, smooth):
    # The tree line on Route 50 is a retaining wall. Its western path
    # stays above the beach. Stepping down the centre of a stair tile
    # follows the same slope as the surrounding ground.
    limit = np.select((v<=26, v<=34, v<=42, v<=58, v<=90, v<=98),
                      (102,   86,    90,    82,    86,    78), default=86)
    west = (u<=limit).astype(float)
    for x,z in ((88,26),(84,42),(80,90)):
        tread = (u>=x)&(u<=x+2)&(v>=z)&(v<=z+2)
        west[tread] = .78 - .28*(v[tread]-z)
    weight = smooth((v-7)/9)*smooth((116-v)/11)*smooth((112-u)/10)
    shelf = np.minimum(.70*y + 1.39*west, .41*distance+.13)
    y += weight*(shelf-y)

    # The walk to Focus Blast is two nested rock platforms. Connect them
    # at their south tip, leaving the approach beside the Hiker steep.
    lower = (((u>=154)&(u<=178)&(v>=36)&(v<=40)) |
             ((u>=150)&(u<=182)&(v>=40)&(v<=46)) |
             ((u>=154)&(u<=182)&(v>=46)&(v<=50)) |
             ((u>=162)&(u<=174)&(v>=50)&(v<=70)) |
             ((u>=166)&(u<=174)&(v>=70)&(v<=74)))
    upper = (((u>=158)&(u<=174)&(v>=36)&(v<=46)) |
             ((u>=166)&(u<=170)&(v>=46)&(v<=66)))
    # Ease the original hills back beneath the rock formation. This also
    # leaves a natural landing by the surf and the two southern sandbars.
    alpha = smooth((u-142)/8)*smooth((192-u)/8)*smooth((v-27)/9)*smooth((82-v)/8)
    apron = .13+np.minimum(.30*distance,.61+.042*np.sin(.45*u+.59*v))
    y += alpha*(apron-y)
    plateau = 2.57 + .087*np.sin(.22*u+.41*v)+.055*np.cos(.46*u-.14*v)
    y[lower] = plateau[lower]
    step = .20 + .80*smooth((68-v)/4)
    y[upper] += 1.61*step[upper]


def route_texels(board,x,z,cloud,noise,grain,soil):
    # The narrow climb has the same rock grain as the shore, cut into
    # rounded, cool charcoal plates. The existing palette is unchanged.
    region = np.s_[34*15:77*15,146*15:185*15]
    a,b=x[region],z[region]
    strip = (((a>153.92)&(a<178.1)&(b<40.1)) |
             ((a>149.88)&(a<182.1)&(b>=40)&(b<46.1)) |
             ((a>153.94)&(a<182.08)&(b>=46)&(b<50.1)) |
             ((a>161.93)&(a<174.1)&(b>=50)&(b<70)) |
             ((a>165.93)&(a<174.04)&(b>=70)&(b<74)))&(b>=35.93)
    q=board[region]
    u=a+.062*np.sin(5.48*b)+.063*cloud[region]
    v=b+.06*np.cos(4.08*a)
    row=v*.792
    col=u*.552+.37*np.floor(row)
    seam=(row%1<.061)|(col%1<.043)
    value=.34+.114*grain(6,a*8,b*7)+.128*noise[region]+.046*cloud[region]
    value+=.06*np.sin(208*np.floor(col)+1.91*np.floor(row))-.155*seam
    lip=np.minimum(np.abs(a-162.1),np.abs(a-173.89))
    value+=.168*((b>50)&(b<70)&(lip<.155))
    q[strip]=soil(value)[strip]

    # The pale leading edge of each tread is painted into the mesh, so
    # contact never flickers on the near/distant sector transition.
    for u,v,w in ((88,26,2),(84,42,2),(80,90,2),(166,66,4)):
        region=np.s_[(v-1)*15:(v+3)*15,(u-1)*15:(u+w+1)*15]
        q=board[region]
        a=x[region]-u;b=z[region]-v
        tread=(a>-.04)&(a<w+.04)&(b>-.17)&(b<2.17)
        side=(a<.13)|(a>w-.13)
        run=(b+.16)%.465
        face=.389+.051*noise[region]+.247*(run<.091)-.19*(run>.364)
        lip=.061+.314*(a%1<.036)
        q[tread]=soil(np.where(side,lip,face))[tread]
