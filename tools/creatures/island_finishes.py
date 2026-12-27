"""Small hand-painted material details at battle resolution.

Use the supplied mesh coordinates for the shape of the fur and the
existing diffuse colours for the two palettes. No extra runtime pass.
"""
import numpy as np
from PIL import Image

from mega_models import Piece
from .island_materials import band, mix, page, coords


def clodsire(src):
    # The supplied eye albedo is a flat white mask; the dark dot is a
    # separate tint in the full renderer. Give it one small catchlight.
    for p in src.parts:
        if p.name=='eye':
            center=p.p.reshape(-1,3).mean(axis=0)
            p.p=(p.p-center)*1.15+center
            # In a 320-wide view, moving it by a fraction of a texel is
            # enough to keep the near edge clear of the eyelid.
            p.p[:,:,2]+=.001
            v=p.p
            u,v=v[:,:,0],v[:,:,1]
            u=(u-u.min())/np.ptp(u)
            v=(v.max()-v)/np.ptp(v)
            coords(p,'dot-eye',u,v)
    def bead(u,v,alt):
        edge=np.hypot(u-.5,v-.5)
        dark=mix((26,17,18),(80,59,56),band(edge,.52,.12))
        return mix(dark,(246,225,194),band(u,.36,.14)*band(v,.28,.12))
    page(src,'dot-eye',bead)
    # Give the mouth its shadow, the main diffuse keeps both rows of
    # pale poison glands intact. The shiny form uses its own violet dye.
    for bank in (src.pages,src.alternate):
        for key,im in list(bank.items()):
            if '_body_a_' not in key:continue
            a=np.array(im)
            rgb=a[:,:,:3].astype(float)
            luma=rgb.mean(2)
            tint=np.interp(luma,[20,65,78,94,110,165,190],[0,-5,-5,6,15,23,22])
            rgb+=tint[:,:,None]
            a[:,:,:3]=rgb.clip(0,255)
            bank[key]=Image.fromarray(a)


def pangoro(src):
    # Give each sleeve its own wrap rather than a few square pixels of
    # the coat chart. Put the seam under the arm. The cap fur, wrists
    # and glove stay on the same authored joints.
    def sleeve(u,v,alt):
        t=2*np.pi*(1.25*u-.125)
        light=.47+.20*np.cos(t-.47)+.13*np.cos(v*5)
        nap=.043*np.cos(9*t+4*v)+.084*np.sin(4*t+v*2)
        fur=light+nap
        fur+=.14*band(v,.20+np.cos(t*5)*.022,.08)
        fur-=.28*band(v,.41+.045*np.cos(3*t),.050)
        rim=.825+.052*np.cos(6*t+.82*v)+.029*np.sin(11*t)
        fur-=.31*band(v,rim+.054,.077)
        fur+=.16*band(v,rim-.021,.047)
        fur-=.20*band(v,.97,.038)
        fur+=.033*np.sin(23*t+.57*v)*np.sin(12*v)
        a,b=((47,28,23),(137,93,72)) if alt else ((31,38,47),(136,142,145))
        return mix(a,b,fur)
    page(src,'overcoat',sleeve)
    body=next(p for p in src.parts if 'body_a' in p.page)
    keep=np.ones(len(body.p),bool)
    for side,sign in [('left_',1),('right_',-1)]:
        shoulder,elbow,hand=(src.bones[side+k][:3,3] for k in ('arm_01','arm_02','hand'))
        take=np.isin(body.bone,[side+'arm_01',side+'arm_02']).sum(axis=1)>=2
        keep&=~take
        p=Piece('arms','overcoat',body.p[take],body.uv[take],body.n[take],body.bone[take])
        direction=(hand-shoulder)/np.linalg.norm(hand-shoulder)
        along=(p.p-shoulder)@direction
        axis=np.cross(direction,[0,0,sign])
        axis/=np.linalg.norm(axis)
        radial=np.cross(direction,axis)
        axis*=sign
        local=p.p-elbow
        u=np.arctan2(local@radial,local@axis)/(2*np.pi)+.5
        u+=((np.ptp(u,axis=1)>.5)[:,None] & (u<.5))
        v=(along-along.min())/np.ptp(along)
        coords(p,'overcoat',(.125+u)/1.25,v)
        src.parts.append(p)
    for k in ('p','uv','n','bone'):
        setattr(body,k,getattr(body,k)[keep])
    leaf=next(q for q in src.parts if q.name=='leaf')
    # Retain the thin branch and green blade of the original between
    # silvery muzzle and charcoal collar.
    anchor=np.array([-.05,1.78,.50])
    base=leaf.p[:,:,2]<.735
    center=leaf.p.copy()
    center[:,:,0]=-.063-.625*(center[:,:,2]-.42)
    center[:,:,1]=1.76
    # Keep the stem connected at N64 resolution. Its original diameter
    # projects to less than a pixel even in a close view.
    leaf.p[base]+=(leaf.p-center)[base]*[1.04,1.58,0]
    leaf.p=(leaf.p-anchor)*[1.27,1.42,1.07]+anchor
    for bank in (src.pages,src.alternate):
        for key,im in list(bank.items()):
            if '_body_a_' in key:
                col=np.array(im)
                a=col[:,:,:3].astype(float)
                col[:,:,:3]=(a*[.88,.88,.91]).clip(0,255)
                bank[key]=Image.fromarray(col)
            elif key==leaf.page:
                col=np.array(im)
                a=col[:,:,:3].astype(float)
                g=(a[:,:,1]>1.3*a[:,:,0])&(a[:,:,1]>1.2*a[:,:,2])
                col[g,:3]=((46,171,77) if bank is src.pages else (167,180,55))
                bank[key]=Image.fromarray(col)
