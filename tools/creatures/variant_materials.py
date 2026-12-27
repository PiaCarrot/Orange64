"""Small-surface lighting for the supplied variant rigs.

Sample the original detailed shell into its original UV islands before
padding. The two colours share relief, not RGB, and export exactly the
same texture dimensions. No lighting maps are needed on the console.
"""
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile
import re

import numpy as np
from PIL import Image

from .variant_source import WORK, sources


# Default finish for the largest surfaces. Local exceptions below let
# the tooth, shell, coin, wick or stone use a different treatment.
FINISH = {
    'steel': (343,344,346,347,361,362,363,384,390,391,398,399,400,416,499,533,540,541,549),
    'coat': (348,349,354,355,356,359,360,367,368,392,394,403,408,422,436,437,447,
             454,455,459,460,461,464,466,467,468,483,490,491),
    'feather': (371,372,373,404,451,452,453),
    'shell': (352,353,379,380,385,386,407,458,547),
    'hide': (345,350,351,448,449,450,548),
    'earth': (425,426),
    'scales': (377,378),
    'glaze': (357,358,364,365,366,397,401,427,428,462,463,465,546),
    'fabric': (374,405,500,537),
    'sand': (375,376),
    'wood': (456,457),
    'stone': (409,539),
}
# Marshadow's shadow and zenith mask, the roaming coin carrier's
# printed eyes, and the two original parental skins stay as authored.
SURFACE = {i:k for k,ids in FINISH.items() for i in ids}
EXCEPTIONS = {
    (354,'body_b'):'fabric', (385,'body_b'):'stone', (390,'body_a'):'wood',
    (391,'body_a'):'coins', (392,'body_b'):'hide', (403,'body_b'):'steel', (404,'body_b'):'leaf',
    (405,'ice'):'stone', (425,'body_b'):'stone', (426,'body_b'):'stone',
    (428,'body_b'):'stone', (449,'body_b'):'shell', (450,'body_b'):'shell',
    (462,'body_b'):'shell', (463,'body_b'):'shell', (463,'body_c'):'shell',
}


def _surface(uv, position, normal, width, height):
    """Supersample the pre-reduction surface. Average mirrored UVs."""
    tri = uv * [width,height]
    lo = np.floor(tri.min(1)).astype(int).clip(0,[width,height])
    span = np.ceil(tri.max(1)).astype(int).clip(0,[width,height])-lo
    area = span[:,0]*span[:,1]
    count = np.cumsum(area)
    index = np.repeat(np.arange(len(tri)),area)
    offsets = np.arange(len(index)) - (count-area)[index]
    x = lo[index,0] + offsets % span[index,0]
    y = lo[index,1] + offsets // span[index,0]
    a = tri[:,0]
    b,c = tri[:,1]-a,tri[:,2]-a
    def cross(p,q):
        return p[:,0]*q[:,1]-p[:,1]*q[:,0]
    det = cross(b,c)[index]
    at = np.column_stack((x,y))+.5-a[index]
    with np.errstate(divide='ignore',invalid='ignore'):
        v = cross(at,c[index])/det
        w = cross(b[index],at)/det
        u = 1-v-w
    live = (u>=0)&(v>=0)&(w>=0)
    weights = np.column_stack((u[live],v[live],w[live]))
    data = np.concatenate((position,normal),axis=2)
    values = np.einsum('ij,ijk->ik',weights,data[index[live]])
    values[:,3] *= np.sign(values[:,0])
    values[:,0] = abs(values[:,0])
    at = y[live]*width+x[live]
    pixels = np.column_stack([np.bincount(at,v,width*height) for v in values.T])
    samples = np.bincount(at,minlength=width*height)
    # A constant-colour UV can contain no texel centres at this scale.
    pixels = pixels / np.maximum(1,samples[:,None])
    pixels[:,3:] /= np.linalg.norm(pixels[:,3:],axis=1,keepdims=True).clip(.1)
    return pixels.T.reshape(6,height,width), (samples>0).reshape(height,width)


def _maps(src):
    # Some of the later archives name their albedo after a composite
    # layer. The occlusion and tangent normals keep the mesh prefix.
    result = {}
    with ZipFile(WORK/sources()[src.iw][0]['file']) as archive:
        for name in archive.namelist():
            stem = Path(name).stem.lower()
            if not stem.startswith('pm') or not stem.endswith(('_ao','_nrm')):continue
            if 'eye' in stem or 'rare' in stem or 'fire' in stem:continue
            result[stem] = archive.read(name)
    return result


def _relief(maps,page,box,shape,size):
    name = re.split('_alb|_lym',page.lower())[0]
    name = name.replace('pm0923_51_body','pm0923_51_00_body')
    if name=='pm0727_51_00_body_a':name='pm0727_51_00_body_01'
    def sample(suffix,mode):
        data = maps.get(name+suffix) or maps.get(re.sub('_[01][01]$','',name)+suffix)
        if not data:return None
        im = Image.open(BytesIO(data)).convert(mode)
        rect = np.array(box).reshape(2,2)*np.array(im.size)/shape
        return np.asarray(im.resize(size,Image.Resampling.BOX,box=tuple(rect.ravel())),float)
    ao,nrm = sample('_ao','L'),sample('_nrm','RGB')
    # A little of the cavity shadow survives the five-bit palette.
    # Limit deep cracks, as the original diffuse often carries ink too.
    shade = 0 if ao is None else -.42*(255-ao).clip(0,44)
    if nrm is not None:
        # These are the two signed tangent channels. Leave object-space
        # maps in older exports alone and use their posed shell instead.
        shade += (.34*(nrm[:,:,0]-128)-.46*(nrm[:,:,1]-128)).clip(-11,11)
    return shade


def _finish(kind,field):
    x,y,z,u,v,w = field
    # A broad light from above and a weaker reflected light underneath.
    tone = 7*v + 5*(y-.5)
    def band(q,center,width):
        return (1-abs(q-center)/width).clip(0,1)
    if kind in ('steel','coins'):
        # A strip of reflected sky with a dark bevel underneath.
        a = .78*v+.28*w+.21*u
        tone += 26*band(a,.50,.24)-13*band(a,.11,.23)+10*band(a,-.68,.18)
        if kind=='coins':
            # Gholdengo is a stack of coins, including the forearms.
            stack = (y*14.5+.17*x+.29*z)%1
            tone += 12*band(stack,.26,.26)-12*band(stack,.54,.24)
    elif kind=='shell':
        tone += 18*band(.83*v+.36*w,.39,.18) - 9*band(v,-.19,.15)
    elif kind=='glaze':
        wave = y+.011*np.sin(14*x+3*w)+.021*z
        tone += 16*band(.67*v+.55*w,.72,.16)+6*np.sin(28*wave)
    elif kind in ('earth','hide','scales'):
        tone += 11*band(.75*v+.41*w,.52,.22)
        if kind=='earth':
            # Shade up from the rocks, leaving the shine near the nose.
            tone += 10*band(y,.54,.18)-10*band(y,.24,.12)
        elif kind=='scales':
            arc = ((x*9+z*8+.65*y)%1-.5)**2
            row = (y*5.4+arc)%1
            tone += 11*band(row,.33,.23)-9*band(row,.57,.21)
    elif kind=='coat':
        # Like the supplied Stadium Growlithe and Tauros coats, use a
        # broad highlight over the pelt and a darker broken lower edge.
        # The tufts only scallop the transition into the undercoat.
        grain = x+.43*z
        h = .60*y+.20*(1+v)
        tips = .070*np.sin(33*grain+5*y)+.044*np.cos(12*grain-6*y)
        tone = np.interp(h+tips,[0,.20,.38,.56,.76,1],[-15,-10,-7,5,9,11])
        tone += 5*band(h+tips,.51,.10)
    elif kind in ('feather','leaf'):
        # The vanes run along the spread wing rather than the UVs.
        along = x+z*.64 if kind=='feather' else y+z*.32
        across = z-.23*y if kind=='feather' else x-.51*z
        h = 3.3*along+.14*np.sin(14*across)
        tip = .48*abs(((6*across+.4*h)%1)-.5)+.15
        tone += 11*band(h%1,tip,.24)-8*band(h%1,tip+.28,.25)
    elif kind=='wood':
        # Undulating growth rings follow the wooden hemispheres.
        rings = y+.043*np.sin(x*12+2*z)+.023*np.sin(z*21-3*y)
        tone += 6*np.cos(43*rings)+3*np.sin(81*rings)
    elif kind=='stone':
        tone += 16*band(v-.33*u,.32,.20)-10*band(v,-.40,.19)
    elif kind=='sand':
        # Wind-deposited bands across the castle's turrets.
        layers = y+.018*np.cos(z*29)+.012*np.sin(x*22)
        tone += 7*np.sin(34*layers)+5*band((15*layers)%1,.42,.22)
    elif kind=='fabric':
        tone += 8*np.sin(25*(x+.42*y-.22*z))*band(v,0,.92)
    return tone


def brushes(src):
    palette=getattr(src,'surface',{})
    if src.iw not in SURFACE and not palette:return None
    pts = np.vstack([part.p.reshape(-1,3) for part in src.parts])
    height = np.ptp(pts[:,1])
    base = np.array([0,pts[:,1].min(),0])
    maps = _maps(src)
    def page_brush(page,uv,box,size):
        name = page.lower()
        # Eyes, mouths and separately glowing or shadow pages retain
        # their source colour, including their alternate expression.
        if not ('body' in name or '_ice_' in name or page in palette) or 'eye' in name:return None
        if len(uv)<160:return None
        material = re.search('body_[abc]|ice',name)
        part = material.group() if material else ''
        finish = palette.get(page) or EXCEPTIONS.get((src.iw,part),SURFACE.get(src.iw,'hide'))
        parts = [part for part in src.parts if part.page==page]
        normal = np.concatenate([part.n for part in parts])
        position = (np.concatenate([part.p for part in parts])-base)/height
        w,h = size
        samples = 3
        field,mask = _surface(uv,position,normal,w*samples,h*samples)
        relief = _relief(maps,page,box,src.pages[page].size,(w*samples,h*samples))
        if finish=='coat':relief *= .72
        value = (_finish(finish,field)+relief)*mask
        def lower(a):
            return a.reshape(h,samples,w,samples).sum((1,3))
        tone = (lower(value)/lower(mask).clip(1)).clip(-24,24)
        def paint(pixels):
            rgb = pixels[:,:,:3].astype(float)
            peak = rgb.max(axis=2)
            live = pixels[:,:,3]>0
            if not live.any() or np.ptp(rgb[live],axis=0).max()<4:return
            # A small edge correction puts definition back into masks
            # like Mimikyu's ink, after area filtering into 2K texels.
            pad = np.pad(peak,1,mode='edge')
            neighbors = np.stack((pad[:-2,1:-1],pad[2:,1:-1],pad[1:-1,:-2],pad[1:-1,2:]))
            valid = np.pad(live,1,mode='edge')
            covered = np.stack((valid[:-2,1:-1],valid[2:,1:-1],valid[1:-1,:-2],valid[1:-1,2:]))
            edge = np.where(covered,peak-neighbors,0).mean(0)
            # Work in actual 5-bit steps. Keep the colour relationships
            # of both palettes and roll off near black and pure white.
            vivid = 1.14 if finish=='wood' else 1.43
            power = np.sqrt((peak/186).clip(.34,1))*((peak-5)*.055).clip(0,1)
            sharp = .68 if src.iw in (374,500) else .24
            shift = (vivid*tone+(sharp*edge).clip(-7,7))*power*live
            pigment = rgb/peak[:,:,None].clip(1)
            ink = np.where(shift[:,:,None]>0,.53,.75)
            steps = np.rint(shift[:,:,None]*(1-ink+ink*pigment)/8).clip(-3,3)
            pixels[:,:,:3] = (rgb+8*steps).clip(0,255)
        return paint
    return page_brush
