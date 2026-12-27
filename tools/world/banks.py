"""Fit the field's one-way steps to the continuous, two-meter terrain mesh."""
import numpy as np
from coast import data as source

def runs(terrain):
    """Native field coordinates, inclusive endpoints on the high rim."""
    for axis,grid,symbol in ((0,terrain,'v'),(1,terrain.T,'>'),(2,terrain.T,'<')):
        for row in range(0,len(grid),2):
            side=(grid[row,::2]==ord(symbol)).astype(int)
            for start,end in np.flatnonzero(np.diff(np.r_[0,side,0])).reshape(-1,2)*2:
                # A convex join projects two faces from one high vertex.
                inward=row+(2 if axis==2 else -2)
                turn=axis and 0<=inward<len(grid) and grid[inward,end-2]==ord('v')
                yield axis,row,start,end-2 if turn else end,turn

def smooth(t):
    t=np.clip(t,0,1)
    return t*t*(3-2*t)

def sculpt(y,terrain):
    """Lift the approach, feather the side trails, and narrow the steep
    strip by 5/8 units at each edge. No separate rock geometry or LOD."""
    flags=np.zeros_like(y,dtype=np.uint8)
    lift=np.zeros_like(y)
    lower=np.zeros_like(y)
    # Bottom terrace first, then the second tread above it.
    steps=sorted(runs(terrain),key=lambda a:-a[1])
    for axis,row,start,end,turn in steps:
        height=y.T if axis else y
        up=lift.T if axis else lift
        low=lower.T if axis else lower
        edges=flags.T if axis else flags
        grid=terrain.T if axis else terrain
        x,z=np.mgrid[:height.shape[1],:height.shape[0]]*2
        x=x.T;z=z.T
        # On a westward drop the high side is the eastern vertex.
        side=-1 if axis==2 else 1
        top=row+(2 if axis==2 else 0)
        d=(z-top)*side
        i,j,r=start//2,end//2,top//2
        ledge=np.arange(i,j+1)
        # Vary the rise around the edges where the old path climbs back.
        strength=np.ones_like(ledge,dtype=float)
        for left,k in ((True,0),(False,-1)):
            u=start-2 if left else end
            if grid[row,u]==ord('.') and not (turn and not left):
                strength[k]=.39
        house_end=not axis and row==130
        if house_end:
            strength[0]=0
            strength[-1]=.85
        if turn:strength[-1]=1.
        level=(height[r+side,ledge]+up[r+side,ledge]-low[r+side,ledge])
        base=height[r,ledge]+up[r,ledge]
        rise=1.29+.077*np.sin(ledge*1.94+row)
        correction=np.maximum(0,(level+rise-base)*strength)
        if turn:
            correction[-1]=0 # shared south vertex is already raised
        amount=np.interp(x,ledge*2,correction)
        width=smooth((x-start+5.9)/5.9)*smooth((end+5.9-x)/5.9)
        if house_end:width*=smooth((x-start)/1.9)
        rear=4.9 if house_end else 9.9
        add=amount*width*smooth((d+rear)/rear)*(d<=0)
        # At the Z-shaped pair the upper tread begins on the lower one.
        # At the L-shaped bend take the higher of the two shoulders.
        if not axis:
            up+=add*.83
        else:
            up[:]=np.maximum(up,(amount+np.interp(x,ledge*2,up[r,ledge]))*
                             width*smooth((d+rear)/rear)*(d<=0)*.84)
        low[:]=np.maximum(low,amount*.17*width*smooth((7-d)/5)*(d>0))
        for k,w in zip(ledge,strength):
            if w<.5:continue
            edges[row//2,k]|=16 if axis else 64
            edges[row//2+1,k]|=32 if axis else 128
    # Protect house walls, footpaths below a corner, and the tide line.
    y+=lift-lower
    for axis,row,start,end,turn in steps:
        if turn:
            high=row//2+(axis==2)
            low=row//2+(axis==1)
            y[end//2+1,high]=y[end//2+1,low]-.06
    assert not np.any(((flags&48)==48)|((flags&192)==192))
    return flags

def paint(board,x,z,terrain,west,step,lawn,soil,trail,grain):
    """Layer turf, exposed roots, shaded sandstone, and a grassy toe on the
    same CI8 pages as the path. Detail follows the face in both directions."""
    stone=np.frombuffer(source['stone'],np.uint8).reshape(32,32)/255.
    lip=np.frombuffer(source['lip'],np.uint8).reshape(32,32)/255.
    for axis,row,start,end,turn in runs(terrain):
        right=end+(2 if turn else 0)
        along=slice((start-1)*step,(right+1)*step)
        across=slice((row-2)*step,(row+4)*step)
        region=(along,across) if axis else (across,along)
        field=board[region]
        a,b=(z[region],x[region]+west) if axis else (x[region]+west,z[region])
        d=row+2-b if axis==2 else b-row
        if turn:d=np.maximum(d,a-end)
        s=(a*11.64+.67*np.sin(b*4)).astype(int)%32
        f=grain[region]
        stagger=.026*np.sin(3.46*a)+.033*np.cos(7.2*a)+f*.067
        height=d*.5
        t=(height*31).astype(int)%32
        cap=lip[(t*2)%32,s]
        value=stone[t,s]
        mask=(a>=start)&(a<right)&(field!=0)
        high=height+stagger
        turf_top=mask&(high>-.143)&(high<.032)
        field[turf_top]=lawn(.8+.11*np.cos(3.5*a)+f*.39)[turf_top]
        rock=mask&(height>=.0)&(height<1)
        lines=(high*2.43+.094*np.cos(a*3.52)+.039*np.sin(a*8.3))%1
        ledge=.132*(lines<.15)-.147*(lines>.91)
        cleft=.126*np.sin(a*3+high*.57)+.053*np.cos(a*7.7)
        light=.52+.47*(value-.46)+cleft+ledge+.075*f
        light-=.25*smooth((.41-high)*8)+.24*smooth((high-.69)*3)
        color=soil(light)
        # A few roots hang past the rim into the shadow.
        edge=.16+.073*np.sin(a*3.52)+.056*np.cos(12.95*a)+.163*(cap-.43)
        color=np.where(high<edge,lawn(.58+.17*value-.45*smooth(high*3.55)+.15*f),color)
        color=np.where((high>=edge)&(high<edge+.060),soil(light*.56),color)
        color=np.where((height>.91+stagger)&(value>.45),lawn(.22+.24*value),color)
        field[rock]=color[rock]
        # Recessed dark seam, followed by the landing's original surface.
        contact=mask&(height>=1)&(height<1.41+stagger)
        depth=smooth((1.38+stagger-height)*3.2)
        for lo,hi,darken in ((1,64,26),(65,96,11),(97,144,14),(145,192,15)):
            patch=contact&(field>=lo)&(field<=hi)
            field[patch]=np.maximum(lo,field[patch]-np.rint(depth[patch]*darken))
