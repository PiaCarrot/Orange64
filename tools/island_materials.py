"""Low resolution material charts for the small island battle actors.

All coordinates here are in the working rig's original metres. The actor
exporter reduces the charts to 2 KiB or smaller pages before compression.
No added draw passes, specular lighting or changing TLUTs are needed.
"""
import numpy as np
from PIL import Image
from mega_models import Piece


def mix(a,b,t):
    return np.asarray(a)+(np.asarray(b)-np.asarray(a))*np.clip(t,0,1)[...,None]


def band(x,c,w):
    return np.exp(-((x-c)/w)**2)


def spot(u,v,x,y,w,h):
    return band(u,x,w)*band(v,y,h)


def page(src,key,painter):
    y,x=np.mgrid[0:128,0:160]
    for bank,alt in ((src.pages,False),(src.alternate,True)):
        rgb=painter((x+.5)/160,(y+.5)/128,alt)
        bank[key]=Image.fromarray(np.rint(rgb.clip(0,255)).astype(np.uint8)).convert('RGBA')


def coords(piece,key,u,v):
    piece.uv=np.stack([u,v],axis=-1).clip(0,1)
    piece.page=key


def cylinder(piece,key,y0,height):
    x,y,z=piece.p.transpose(2,0,1)
    u=np.arctan2(x,z)/(2*np.pi)+.5
    # Seam triangles use an overlap at the back, away from the eyes.
    u+=((np.ptp(u,axis=1)>.5)[:,None] & (u<.5))
    coords(piece,key,(u+.125)/1.25,1-(y-y0)/height)


def fruit(src,syrup):
    def skin(u,v,alt):
        u=np.mod(1.25*u-.125,1)
        rad=u*np.pi*2
        # Thin dark strip below the peel keeps the scallops readable.
        edge=.61+.024*np.cos(7*rad)+.019*np.sin(10*rad)
        if syrup:
            edge-=.17
            for x,l,w in ((.016,.25,.028),(.141,.13,.012),(.223,.31,.024),
                          (.36,.20,.033),(.524,.32,.023),(.664,.23,.026),
                          (.744,.13,.014),(.913,.23,.021)):
                edge+=l*band(u,x,w)
        else:
            edge+=.055*np.cos(4*rad+.3)
        t=.42+.38*np.cos((v-.22)*np.pi*1.55)+.11*np.cos(rad-2.27)
        t+=.021*np.sin(31*rad+v*4)+.019*np.sin(17*rad+7*v)
        a,b=(119,12,34),(255,53,62)
        if syrup:a,b=(122,11,13),(255,60,36)
        if alt:a,b=((163,66,5),(255,203,21)) if syrup else ((24,102,39),(122,223,65))
        rind=mix(a,b,t)
        rind=mix(rind,(78,19,10) if not alt else a,.51*band(v,edge-.008,.034))
        pulp=mix((173,97,51),(255,225,157),1.15-2.18*(v-.58))
        if syrup:
            pulp=mix((247,90,32),(255,202,126),.85+.14*np.sin(rad*9)-v*.45)
            if alt:pulp=mix((146,94,12),(255,211,66),.88-.43*v)
            pulp=mix(pulp,(255,224,159),band(v,.72+.046*np.sin(rad*5),.053))
            rind=mix(rind,(255,172,76),.80*band(v,edge-.066,.025))
            pulp=mix(pulp,rind,(v-.77)*20)
        col=mix(rind,pulp,(v-edge)*65+.5)
        for s in (.0,.5):
            for x,y,w,h in ((.394,.229,.030,.086),(.439,.163,.012,.041),
                            (.624,.32,.015,.042),(.258,.355,.009,.114)):
                a=spot(u,v,(x+s)%1,y,w,h)
                col=mix(col,(255,247,205),a*1.88)
        return col
    page(src,'peel',skin)
    src.parts=[q for q in src.parts if q.name!='tail']
    if syrup:
        body=src.parts[0]
        rear=body.p[:,:,2].mean(1)<-.045
        tail=Piece('body','leaf',body.p[rear],body.uv[rear],body.n[rear],body.bone[rear])
        for bank in (src.pages,src.alternate):bank['leaf']=bank[body.page]
        for k in ('p','uv','n','bone'):setattr(body,k,getattr(body,k)[~rear])
        src.parts.append(tail)
    for p in src.parts:
        if p.name=='apple':
            cylinder(p,'peel',0,.120)
        else:
            for bank in (src.pages,src.alternate):
                arr=np.asarray(bank[p.page])
                rgb=arr[:,:,:3].astype(float)
                light=rgb[:,:,1]
                # The eye patch and the underlying leaf share the same ink.
                base,tip=(41,104,37),(174,232,76)
                if syrup and p.page!='leaf':base,tip=(79,139,33),(252,231,99)
                ink=mix(base,tip,(light-108)/102)
                ink=mix(rgb,ink,(light-65)/50)
                out=arr.copy()
                out[:,:,:3]=ink.clip(0,255)
                bank[p.page]=Image.fromarray(out)


def lathe(src,name,joint,rings,steps=9):
    """Small elliptic ring strips. Values are (centre, radius x/z, texture v)."""
    def vertex(j,k):
        x,y,z,w,h,v=rings[j]
        angle=2*np.pi*k/steps
        s,c=np.sin(angle),np.cos(angle)
        last=max(0,j-1)
        after=min(j+1,len(rings)-1)
        up=rings[after][3]-rings[last][3]
        slope=rings[after][1]-rings[last][1]
        n=np.array([s*slope,-up,c*slope])
        return (np.array([x+w*s,y,z+h*c]),np.array([(k/steps+.125)/1.25,v]),
                n/max(1.e-7,np.linalg.norm(n)))
    triangles=[]
    for j in range(len(rings)-1):
        for k in range(steps):
            a,b=vertex(j,k),vertex(j,k+1)
            c,d=vertex(j+1,k),vertex(j+1,k+1)
            if rings[j][3]:triangles.append((a,b,c))
            if rings[j+1][3]:triangles.append((c,b,d))
    p,uv,n=(np.array([[v[i] for v in tri] for tri in triangles]) for i in range(3))
    src.parts.append(Piece(name,name,p,uv,n,np.full(p.shape[:2],joint,dtype=object)))


def dipplin(src):
    src.iw=396
    src.label='Dipplin'
    # The two small faces sit lower than the leaf eyes of the unevolved
    # one. Preserve the pivots so a flinch also moves the eye markings.
    def rescale(xyz):
        return (xyz-[0,.11,0])*[.85,.64,1.12]+[0,.111,.006]
    for p in src.parts:
        horn=np.char.find(p.bone.astype(str),'horn')>=0
        p.p[horn]=rescale(p.p[horn])
        if p.name=='apple':p.p[:,:,1]*=.97
    for k,m in src.bones.items():
        if 'horn' in k:m[:3,3]=rescale(m[:3,3])
    def green(u,v,alt):
        tip=mix((39,93,31),(165,245,42),.28+.5*(1-v)+.21*np.sin(8*u))
        return mix(tip,(255,250,176),.85*band(u,.471,.048))
    page(src,'stem',green)
    lathe(src,'stem','head',[
        (0,.093,-.005,.010,.009,.98),(0,.143,-.005,.007,.006,.66),
        (-.001,.186,-.010,.0046,.004,.22),(-.007,.222,-.014,0,0,.01)],6)
    # Collar of pooled syrup just above the feet. Flare the silhouette
    # in three directions instead of piling flat disks on the ground.
    lathe(src,'peel','waist',[(0,.001,.002,0,0,.99),(0,.002,.002,.079,.071,.82),
         (0,.009,.001,.080,.072,.36),(0,.015,.001,.059,.052,.22),
         (0,.023,.001,.048,.044,.12)],14)
    skirt=src.parts[-1]
    x,_,z=skirt.p.transpose(2,0,1)
    a=np.arctan2(x,z)
    skirt.p[:,:,[0,2]]*=(1+.11*np.sin(a*5)+.09*np.cos(3*a))[:,:,None]
    # Glaze runs over the other end of the worm.
    lathe(src,'peel','tail_08',[(0,.058,-.119,.014,.019,.47),
         (0,.069,-.119,.010,.013,.22),(0,.076,-.119,0,0,.09)],8)
    lathe(src,'stem','tail_08',[(0,.063,-.118,.004,.005,.95),
         (.006,.088,-.123,.012,.008,.41),(.022,.105,-.143,0,0,.05)],6)


def metal(src):
    def brass(u,v,alt):
        # Contrast the flat faces and the bevel with a diagonal reflected
        # band and two warm glints. Compute once in local coordinates.
        x,y=(u-.5)*2,(v-.5)*2
        q=np.maximum(abs(y),.866*abs(x)+.50*abs(y))
        k=.60-.24*y+.14*x+.23*band(y-.49*x,-.38,.18)-.24*band(y-.49*x,.33,.25)
        k+=.42*band(y-.52*x,-.52,.056)+.19*band(y-.5*x,.65,.16)
        gold=mix((134,63,9),(255,219,61),k*1.19)
        if alt:gold=mix((122,40,21),(248,151,92),k*1.19)
        gold=mix(gold,(255,255,187),.78*band(y-.52*x,-.52,.10)+.54*band(q,.85,.035))
        return mix(gold,(90,49,22),.48*band(q,.49,.09))
    def silver(u,v,alt):
        k=.62+.16*np.cos(9*u)+.16*np.cos(14*u-4*v)
        k+=.29*band(v+.24*u,.37,.19)-.19*band(v-.32*u,.52,.07)
        k-=.46*band(v,.97,.15)
        color=mix((54,62,78),(217,220,223),k)
        return mix(color,(255,253,240),1.51*spot(u,v,.41,.35,.045,.14)+
                   .82*spot(u,v,.65,.46,.029,.06)+.69*spot(u,v,.12,.51,.036,.08))
    page(src,'brass',brass)
    page(src,'silver',silver)
    for p in src.parts:
        if p.name=='head':
            x,y,z=p.p.transpose(2,0,1)
            coords(p,'brass',.5+x/.153,.5-(y-.136)/.151)
        if p.name=='body':
            cylinder(p,'silver',0,.072)


def orchard(src):
    def shell(u,v,alt):
        rim=np.minimum(np.minimum(u,1-u),np.minimum(v,1-v))
        t=.25+.55*(1-v)+.23*np.sin(u*4.5-.26)+.10*np.sin(v*5)
        lo,hi=((37,96,26),(171,237,78)) if alt else ((109,12,19),(248,48,54))
        c=mix(lo,hi,t)
        c=mix(c,lo,.41*band(rim,.03,.06))
        c=mix(c,(255,226,160),.47*band(rim,.036,.018))
        return mix(c,(255,240,218),1.32*spot(u,v,.32,.23,.11,.105)+.96*spot(u,v,.47,.17,.043,.049))
    page(src,'gloss',shell)
    # Separate rind from cut surface in each hinged part. Atlas all
    # outside panels to the same page, including the two wing edges.
    for name in ('upper_apple','lower_apple','left_wing','right_wing','apple'):
        parts=[q for q in src.parts if q.name==name]
        if not parts:continue
        p=parts[-1]
        x,y,z=p.p.transpose(2,0,1)
        v=-y+z*(.38 if name in ('upper_apple','apple') else -.23)
        u=-x if name=='right_wing' else x
        coords(p,'gloss',.02+.96*(u-u.min())/np.ptp(u),.02+.96*(v-v.min())/np.ptp(v))
    for bank in (src.pages,src.alternate):
        for k in list(bank):
            if 'Body' not in k:continue
            tex=np.array(bank[k])
            rgb=tex[:,:,:3].astype(float)
            # Preserve the original shade boundaries in the filling.
            light=rgb.mean(axis=2)
            col=(rgb-light[:,:,None])*1.31+light[:,:,None]*1.07
            tex[:,:,:3]=col.clip(0,255)
            bank[k]=Image.fromarray(tex)
    if src.iw==389:
        def baked(u,v,alt):
            x,z=(u-.5)*2,(v-.5)*2
            r=np.hypot(x,z)
            a=np.arctan2(z,x)
            # Darker baked creases follow the pastry basket weave.
            seam=np.maximum(band(np.mod(x*.71+z*.71+.25,.68),.35,.15),
                            band(np.mod(x*.71-z*.71+.25,.68),.35,.15))
            shade=.07*np.cos(8*a)+.06*np.cos(17*a+r*12)-.24*seam-.36*band(r,.92,.13)
            lo,hi=((103,143,30),(247,231,74)) if alt else ((157,74,19),(255,217,123))
            color=mix(lo,hi,.97+shade)
            return mix(color,(255,237,148),.58*band(r,.8,.09)+.32*(1-seam))
        page(src,'lattice',baked)
        for p in src.parts:
            if p.name=='pie':
                x,y,z=p.p.transpose(2,0,1)
                coords(p,'lattice',x/.461+.5,z/.461+.5)


def cleaver(src):
    """One shared 32x64 brass ramp on both sides of the tall blade."""
    def sword(u,v,alt):
        k=.33+.31*(1-u)+.21*(1-v)+.36*band(v-.25*u,.42,.094)
        k-=.27*band(v-.25*u,.25,.036)
        gold=mix((139,68,17),(255,216,76),k)
        return mix(gold,(255,255,196),.83*band(v-.25*u,.49,.027)+.82*band(u,.09,.058))
    page(src,'edge',sword)
    p=next(p for p in src.parts if p.p[:,:,1].max()>1.8)
    blade=p.p[:,:,1].max(1)>1.3
    ext=Piece('blade','edge',p.p[blade],p.uv[blade],p.n[blade],p.bone[blade])
    x,y,z=ext.p.transpose(2,0,1)
    u=.932*z-.361*y
    coords(ext,'edge',.32+.36*(u-u.min())/np.ptp(u),.02+.96*(y.max()-y)/np.ptp(y))
    src.parts.append(ext)
    for k in ('p','uv','n','bone'):
        setattr(p,k,getattr(p,k)[~blade])
