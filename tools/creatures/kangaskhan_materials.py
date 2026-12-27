"""Dress only the mother in Mega Kangaskhan with her Stadium 1 materials.

The child and both skeletons keep their supplied UVs, palettes, proportions,
actions and pose keys. A second (64x32) material holds the shell, plates
and crest. The normal and shiny pages share all vertex records.
"""
from functools import lru_cache
import numpy as np
from PIL import Image

from .variant_materials import _surface
from region_models import cartridge
import stadium_models
from . import stadium_shiny


@lru_cache(maxsize=1)
def reference():
    base=stadium_models.Model(cartridge(False),115)
    return [base.textures,{i:stadium_shiny.variant(115,115,True,i,im)
                           for i,im in base.textures.items()}]


def sample(tex,x,y):
    a=np.array(tex,dtype=float)[:,:,:3]
    u=np.clip(x,0,1)*(a.shape[1]-1)
    v=np.clip(y,0,1)*(a.shape[0]-1)
    ix=np.minimum(a.shape[1]-2,u.astype(int))
    iy=np.minimum(a.shape[0]-2,v.astype(int))
    def lerp(a,b,t):return a+(b-a)*t[...,None]
    return lerp(lerp(a[iy,ix],a[iy,ix+1],u-ix),
                lerp(a[iy+1,ix],a[iy+1,ix+1],u-ix),v-iy)


def color(im):
    return np.array(im,dtype=float)[:,:,:3]


def hide(src,table):
    # Apply paint before the rasterizer averages across the small UV
    # islands. In particular, the eye page has its own facial skin.
    for tag in ('BodyA','EyeA'):
        p=next(p for p in src.parts if tag in p.page)
        base=src.pages[p.page]
        a=color(base)
        r,g,b=a.transpose(2,0,1)
        h,w=a.shape[:2]
        field,mask=_surface(p.uv,p.p,p.n,w,h)
        x,y,z,nx,ny,nz=field
        gloss=.32*nx+.89*ny+.25*nz
        light=27*np.exp(-((gloss-.73)/.32)**2)+7*ny
        light+=5*np.cos(12*y+2.2*z)-9*np.exp(-((y-.15)/.18)**2)
        light-=14*np.exp(-((y-1.52)/.09)**2)*(z>.17)
        brown=(r>g+10)&(g>b+6)
        if tag=='EyeA':
            # Do not touch sclera, pupil or the red iris.
            brown&=(r-g<70)&(r>82)&(g>=60)
        for pages,texture in zip((src.pages,src.alternate),table):
            cloth=color(pages[p.page])
            new=cloth.copy()
            skin=np.median(color(texture[11]),axis=(0,1))
            shade=(.60*(r-181)+light*mask)
            if tag=='EyeA':shade=(r-181)*.80-6
            new[brown]=(skin+shade[:,:,None]*[1,.90,.75])[brown]
            if tag=='BodyA':
                # The jaw reads as a dark seam at small sizes. Keep
                # highlights on the teeth and blush on the tongue.
                mouth=(g<b+7)&(r>g+35)
                new[mouth]=(a*[.68,.42,.40]-[2,5,2])[mouth]
                bone=(r>211)&(g>209)&(b>194)
                new[bone]=np.clip((cloth+[8,1,-15])[bone],0,255)
                # Dark shoulders connect to the rows of dorsal plates.
                shoulder=(x>.36)&(y>1.32)&(y<1.62)&(z<.36)&mask&brown
                armor=sample(texture[10],np.abs(z+.05)*2.4,1-(y-1.27)*2.95)
                new[shoulder]=armor[shoulder]
                tail=(z<-.52)&mask&brown
                trail=sample(texture[6],(z*1.9)%1,1.15-y*1.58)
                new[tail]=(.37*new+.63*trail)[tail]
                # Soft falloff on the knee and ring of the forearm.
                thigh=mask&brown&(x>.35)&(y>.12)&(y<.70)&(z>-.36)
                knee=sample(texture[24],(x-.30)/.50,(.67-y)*1.62)
                new[thigh]=(.28*new+.72*knee)[thigh]
            rgba=np.array(pages[p.page])
            rgba[:,:,:3]=np.rint(new).clip(0,255)
            pages[p.page]=Image.fromarray(rgba)


def atlas(t):
    # Atlas extents (x,y,w,h) are repeated in the emission mapping.
    rgb=np.zeros((32,64,3))
    y,x=np.mgrid[0:32,0:32]
    rgb[:,:32]=sample(t[5],1-np.abs((x-15.5)/15.5),y/31)
    y,x=np.mgrid[0:18,0:18]
    rgb[:18,32:50]=sample(t[13],.15+.7*x/17,.09+.74*y/17)
    y,x=np.mgrid[0:18,0:14]
    rgb[:18,50:]=sample(t[19],x/13,y/17)
    y,x=np.mgrid[0:14,0:16]
    rgb[18:,32:48]=sample(t[12],x/15,y/13)
    rgb[18:,48:]=sample(t[24],x/15,y/13)
    return Image.fromarray(np.rint(rgb).clip(0,255).astype(np.uint8)).convert('RGBA')


def armor(m,src):
    # Triangles stay on their original joints. Split only the mother's
    # material and reuse the same launch point, animation and blink data.
    from variant_models import page_shape
    from mega_models import cluster_triangles
    pages=sorted({p.page for p in src.parts})
    p=next(p for p in src.parts if 'BodyA' in p.page)
    parent=pages.index(p.page)
    chart=src.armor_mask
    box,size=page_shape(chart,p.uv,False,len(m.tris[parent]))
    a=color(chart)
    key=max(m.textures)+1
    tex=reference()
    m.textures[key],m.shiny[key]=map(atlas,tex)
    # A tiled shoulder-to-tail plate strip. Repeat mirrored sampling
    # across the rigid spine so its markings bend with the tail.
    for palette,source in zip((m.textures,m.shiny),tex):
        y,x=np.mgrid[0:32,0:16]
        plate=sample(source[6],x/15,y/31)
        palette[key+1]=Image.fromarray(np.rint(plate).astype(np.uint8)).convert('RGBA')
    def sample_face(tri):
        centre=np.mean(tri,axis=0)
        u,v=(centre[4:6]/(32*np.array(size))*(np.array(box[2:])-box[:2])+box[:2]).astype(int)
        r,g,b=a[np.clip(v,0,a.shape[0]-1),np.clip(u,0,a.shape[1]-1)]
        x,y,z=centre[1:4]
        if r>180 and g>154 and b<189 and y<1.52 and z>0:return 'belly'
        if 80<r<130 and abs(g-r)<13 and y>1.78:return 'helmet'
        if r>132 and b<153:
            if abs(x)<.52 and z<-.24 and y>.35 and z<.24*y-.62 and y>1.05+.35*z:
                return 'plates'
            if abs(x)<.35 and z<-.65 and y>.24 and y>.04*z+.39:
                return 'tail'
            if y>1.68 and y<1.81 and z>.71:return 'nose'
            if y>.75 and y<1.08 and abs(x)>.59 and z>.39:return 'fist'
            if y<.20 and abs(x)>.30 and z>-.05:return 'foot'
        return None
    def paint(v,region):
        x,y,z=v[1:4]
        if region=='plates':left,top,w,h,u,t=0,0,16,32,.5+.94*x,(1.71-y)/.94
        if region=='tail':left,top,w,h,u,t=0,0,16,32,.5+1.68*x,(-.55-z)/1.16
        if region=='belly':left,top,w,h,u,t=0,0,32,32,.50+x*.91,(1.54-y)/1.37
        if region=='helmet':left,top,w,h,u,t=32,0,18,18,.5+(x-.090*z)/.54,(z-.05)/.69
        if region=='nose':left,top,w,h,u,t=50,0,14,18,.5+(x-.075)/.39,(1.85-y)/.19
        if region=='fist':left,top,w,h,u,t=32,18,16,14,(abs(x)-.60-.095*z)/.39,(1.17-y)/.4
        if region=='foot':left,top,w,h,u,t=48,18,16,14,(abs(x)-.30)/.49,(.23-y)/.25
        a=left+.65+(w-1.3)*np.clip(u,0,1)
        b=top+.65+(h-1.3)*np.clip(t,0,1)
        return (*v[:4],int(round(32*a)),int(round(32*b)),*v[6:])
    plain,plates,spine=[],[],[]
    for tri in m.tris[parent]:
        region=sample_face(tri)
        if not region:plain.append(tri)
        elif region in ('plates','tail'):spine.append(tuple(paint(v,region) for v in tri))
        else:plates.append(tuple(paint(v,region) for v in tri))
    m.tris[parent]=cluster_triangles(plain)
    m.tris[key]=cluster_triangles(plates)
    m.tris[key+1]=cluster_triangles(spine)
