"""Bake active SDR texture windows into N64-sized RGBA5551 page sources.

A single Wii material often references one expression in a tall image or
a tiny region of a shared body atlas. Crop in transformed texture space,
with the file's clamp/repeat/mirror rules, before fitting N64 TMEM.
"""
import numpy as np
from PIL import Image
from .pbr_textures import TextureDecoder, _pixel


def pages(data, mesh):
    tex=TextureDecoder(data,poses=mesh.poses)
    normal=tex.by_index
    if 'tx_sleep' in mesh.poses.clip_names:
        tex.set_pose('tx_sleep',.11)
    # Unlit surfaces use GSmaterial's ambient source. Duskull's single
    # iris and Rotom's aura have a black diffuse coefficient. Preserve
    # their own colors when baking a single opaque N64 material.
    for mat in (*normal,*tex.by_index):
        if not data[mat.offset+0x5d]&1 and mat.layers[0].texture and max(mat.diffuse[:3])==0:
            mat.layers[0].image=tex.texture(mat.layers[0].texture)
    return normal,tex.by_index


def windows(mesh,shiny):
    # Shiny files have the same vertex/UV topology, but independent image
    # offsets. Resolve the material by its file-table index in each color.
    return pages(mesh.textures.data,mesh),pages(shiny,mesh)


def sample_one(layer,u,v):
    x=_pixel(u,layer.image.width,layer.wrap[0])
    y=_pixel(v,layer.image.height,layer.wrap[1])
    return np.asarray(layer.image)[y,x]


def coords(uv,faces,channel,main):
    """Bake a multi-layer material by rasterizing its other UV channels."""
    height,width=uv.shape[:2]
    out=np.zeros((height,width,faces.shape[2],2),np.float32)
    out[:,:,channel]=uv
    # Work in the primary raw chart, so offsets of multiple independent
    # decals such as Spinda's spots remain meaningful.
    origin=uv[0,0]
    step=np.array([uv[0,1,0]-origin[0],uv[1,0,1]-origin[1]])
    if (np.abs(step)<1.e-8).any():return out
    drawn=np.full((height,width),-1.e5)
    for tri in faces:
        pts=(tri[:,channel]-origin)/step
        lo=np.maximum(0,np.floor(pts.min(0)).astype(int)-3)
        hi=np.minimum([width,height],np.ceil(pts.max(0)).astype(int)+4)
        if (hi<=lo).any():continue
        a,b,c=pts
        r,s=b-a,c-a
        det=r[0]*s[1]-r[1]*s[0]
        if abs(det)<1.e-7:continue
        y,x=np.mgrid[lo[1]:hi[1],lo[0]:hi[0]]
        p=((x-a[0])*s[1]-(y-a[1])*s[0])/det
        q=((y-a[1])*r[0]-(x-a[0])*r[1])/det
        weights=np.stack([1-p-q,p,q],axis=-1)
        rank=weights.min(2)
        use=rank>drawn[y,x]
        drawn[y[use],x[use]]=rank[use]
        out[y[use],x[use]]=np.einsum('ji,ikl->jkl',weights[use],tri)
    return out


def bake(mesh,all_pages,offset,faces):
    original=mesh.textures.materials[offset]
    k=original.index
    mats=[(normal[k],closed[k]) for normal,closed in all_pages]
    channel=original.channel
    raw=mesh.uvs[faces]
    uv=original.apply(raw[:,:,channel])
    low=uv.min((0,1))
    high=uv.max((0,1))
    scale=np.array(original.image.size)
    # Snap cropping to actual pixel edges. Extra texels provide a guard
    # on mirrored or wrapped seams in the N64 three-point filter.
    lo=np.floor(low*scale-.01)
    hi=np.maximum(lo+1,np.ceil(high*scale+.01))
    span=hi-lo
    st=(uv*scale-lo)/span
    # Bake at up to 4x final resolution; one uniform color uses 4x4.
    w,h=np.maximum(4,np.minimum(256,span)).astype(int)
    u=(np.arange(w,dtype=np.float32)+.5)*(span[0]/w)+lo[0]
    v=(np.arange(h,dtype=np.float32)+.5)*(span[1]/h)+lo[1]
    u,v=np.meshgrid(u/scale[0],v/scale[1])
    raw_uv=np.stack([u,v],axis=-1).astype('f4')
    inv=np.linalg.pinv(original.uv[:,:2])
    raw_uv=(raw_uv-original.uv[:,2])@inv.T
    multi=len(original.layers)>1
    if multi:all_uv=coords(raw_uv,raw,channel,original)

    def paint(mat):
        if multi:
            pixels=mat.sample(all_uv)
        else:
            xy=mat.apply(raw_uv)
            pixels=sample_one(mat.layers[0],xy[:,:,0],xy[:,:,1])
        if mesh.poses.name=='tekkanin' and k in (8,9):
            # Semi-transparent wing membranes need a cut-out threshold.
            # The lower wings never reach 50% opacity in the original.
            pixels=pixels.copy()
            pixels[:,:,3]=np.minimum(255,pixels[:,:,3].astype('u2')*4)
        if mesh.poses.name=='rotom' and k in (3,4,5):
            pixels=pixels.copy()
            pixels[:,:,3]=np.where(pixels[:,:,3]>32,255,0)
        return Image.fromarray(pixels.astype('u1'))

    result=[]
    blink=False
    for regular,closed in mats:
        page=paint(regular)
        different=any(a.texture!=b.texture or not np.allclose(a.uv,b.uv,atol=.0001)
                      for a,b in zip(regular.layers,closed.layers))
        shut=paint(closed) if different else page
        if different and page.tobytes()!=shut.tobytes():blink=True
        result.append((page,shut))
    # Promote tiny color blocks if the rare palette or eyelid has detail.
    if all(im.getcolors(1) for pair in result for im in pair):
        target=(4,4)
    else:
        bounded=np.minimum(64,span)
        # Prefer a 2:1 footprint on a wide surface and its reverse on
        # tall maps. Enforce 4x2 multiples for aligned palette expansion.
        if max(span)>64 and min(span)>0:
            bounded=np.maximum(bounded*.60,np.minimum(64,span*64/max(span)))
        if bounded.prod()>2048:bounded*=np.sqrt(2048/bounded.prod())
        w=max(4,4*round(bounded[0]/4))
        h=max(4,2*round(bounded[1]/2))
        while w*h>2048:
            if w>h:w-=4
            else:h-=2
        target=(w,h)
    pairs=[]
    for pair in result:
        norm,shut=[im.resize(target,Image.Resampling.LANCZOS) for im in pair]
        shut.info['closed']=True
        pairs.append((norm,shut))
    return st,pairs,blink
