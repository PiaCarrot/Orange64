"""Material accents on the Stadium-driven Mega reductions.

The lower sixteen lines of the tiny body atlas include sixty-four flat paint
swatches. Most models use under a quarter of them. Reuse the unreferenced
lines for a few small, continuous material maps. Each entry matches a paint
on the regular and rare page together, so e.g. the gold and silver versions
of one steel segment keep the very same seams.
"""
import numpy as np


# (normal swatch, treatment, source Stadium material, strength)
# Null slots use painted falloff where the parent surface has solid ink.
# For wings and armor the original low-res artwork supplies the creases.
MATERIALS={
    502:[('535152','wing',13,.75),('83c3e4','pearl',0,.46),('1f5d8b','sail',11,.72)],
    503:[('d89236','leather',0,.49),('00637e','sail',13,.73),('d6cb97','pearl',0,.34)],
    504:[('66b0b6','pearl',0,.41),('e0748f','flower',12,.61),
         ('336d71','leaf',14,.59),('5a903c','leaf',14,.48)],
    505:[('876c50','turtle',0,.86),('d5c8a0','belly',1,.66),
         ('7fa0df','leather',9,.32),('c6c9c8','barrel',7,.51)],
    506:[('b1b5b7','barrel',4,.55),('d5a83d','horn',4,.46),('cdd6df','veins',5,.44)],
    507:[('bebb8f','barbs',14,.61),('d9d6a4','barbs',14,.52),('d08451','plume',13,.46)],
    508:[('eeca59','pearl',16,.39),('383838','horn',17,.42),('faaa30','volt',16,.52)],
    509:[('f2a500','pearl',16,.40),('fad800','volt',17,.52)],
    510:[('f993a3','flower',16,.47),('dcbeaf','pearl',2,.35),('c35b7a','silk',16,.39)],
    511:[('ddd561','pearl',0,.39),('d2d2d2','plume',11,.57),('72534c','hide',1,.32)],
    512:[('ded13e','melon',1,.54),('9cbd4f','leaf',2,.58),('9d6b42','leaf',5,.44)],
    513:[('b0bfc6','coral',11,.78),('82697b','coral',11,.64),
         ('e0908e','pearl',12,.37),('d2d2d2','horn',None,.40)],
    514:[('4d4270','shade',None,.62),('493e6b','shade',None,.58),
         ('453a65','shade',None,.54),('3e345b','shade',None,.47)],
    516:[('797cbb','gem',3,.39),('8286c9','gem',3,.48),
         ('af9a2d','gilt',2,.60),('9f0923','ruby',1,.87)],
    517:[('947366','hide',0,.51),('9c9f9e','horn',2,.50),('ca6312','silk',1,.52)],
    518:[('1683ac','scale',7,.60),('c8be7e','belly',4,.47),('55524c','scale',0,.53)],
    519:[('9890a0','stone',9,.45),('5a5c5d','stone',1,.48),('704f79','sail',10,.48)],
    520:[('d0c6a3','barbs',1,.43),('d69d56','leather',15,.45),('00d3db','pearl',11,.49)],
    521:[('d4d0d9','pearl',11,.49),('a5768e','silk',17,.54)],
    522:[('d4d0d9','pearl',11,.44),('a5778e','silk',17,.54)],
    523:[('a5d574','leaf',11,.34),('d6a4b7','flower',11,.57),
         ('c9cac8','flower',10,.45),('ce3f3f','flower',9,.55)],
    524:[('cb4f60','fin',11,.51),('62bfe8','scale',0,.47),('57839b','scale',0,.40)],
    525:[('dadada','plume',10,.48),('d4c449','pearl',10,.44),('f20912','ruby',11,.87)],
    526:[('9eb2cc','steel',4,.76),('465365','gem',4,.53),
         ('97abc3','steel',4,.72),('899bb2','steel',4,.57)],
    527:[('b75048','enamel',14,.66),('424548','enamel',12,.47),
         ('bebebe','barrel',1,.49),('cee3e6','veins',9,.44)],
    528:[('3f5878','enamel',8,.66),('3c5473','enamel',8,.55),('bb865d','horn',1,.45)],
    529:[('e5c300','steel',9,.64),('374d6f','steel',10,.65),('384d6f','steel',10,.54)],
    530:[('5f5850','hide',11,.48),('b7b2ac','horn',12,.49),
         ('aba6a0','horn',12,.45),('9b9792','horn',12,.40)],
    531:[('a7c280','stone',1,.54)],
}


def parent_map(image,u,v,kind):
    # Tap the inner plastron or membrane without baking unrelated paint
    # (white silhouette margins, claws, etc.) into the new material.
    page=np.asarray(image).astype(float)
    if kind=='belly':
        u=.334+.34*u
        v=.08+.84*v
    elif kind=='sail':
        u=.11+.70*u
        v=.13+.77*v
    elif kind=='steel':
        u=.12+.76*u
    h,w=page.shape[:2]
    rgb=page[np.rint(v*(h-1)).astype(int),np.rint(u*(w-1)).astype(int)]
    lum=rgb[:,:,:3] @ [.30,.59,.11]
    if rgb.shape[2]>3:
        valid=rgb[:,:,3]>=128
        if np.any(valid):
            lum[~valid]=np.median(lum[valid])
    lo,mid,hi=np.percentile(lum,[4,53,96])
    return np.clip((lum-mid)/max(hi-mid,mid-lo,8),-1,1)


def paint(color,kind,page,strength,w,h):
    u,v=np.meshgrid(np.linspace(0,1,w),np.linspace(0,1,h))
    art=parent_map(page,u,v,kind) if page is not None else np.zeros((h,w))
    def flash(x,y,width,height):
        return np.exp(-((u-x)/width)**2-((v-y)/height)**2)
    # Soft painted falloff on round surfaces, sharp reflections on metal.
    side=1-2*np.abs(u-.47)
    local=.86*flash(.34,.28,.22,.21)+.29*side-.50*v**2
    contour=np.maximum(np.abs(2*u-1),np.abs(2*v-1))**2
    if kind=='steel':
        # Keep Stadium's original dark horizon against the bright lower rim.
        light=.87*art+.64*flash(.29,.57,.17,.095)+.13*side-.07
    elif kind in ('ruby','gilt','enamel'):
        light=.72*art+.81*flash(.31,.27,.18,.17)-.39*contour+.063
        if kind=='ruby':
            light+=.49*flash(.62,.82,.19,.14)
    elif kind=='gem':
        light=.55*art+.32*side+.35*(u>v)-.32*contour+.21-v*.52
    elif kind=='stone':
        slope=np.abs(2*u-1)+.54*v
        light=.22*art+.69*local+.36*(slope<.51)-.17*(slope>1.02)-.12
    elif kind=='coral':
        light=.65*art+.43*local
    elif kind=='barrel':
        light=.64*art+.54*flash(.34,.49,.13,1.6)-.40*contour+.19
    elif kind=='belly':
        # The tiny source plastron's single-pixel grooves can fall between
        # samples. Give the three boundaries a shadow and a narrow light lip.
        seam=np.cos((v+.064*(u-.5)**2)*3.5*2*np.pi)
        light=.62*art+.32*local-.27*seam
    elif kind=='turtle':
        light=.94*art+.39*local+.08
    elif kind in ('leaf','barbs','veins','fin'):
        vein=abs(2*u-1)
        stalk=np.exp(-58*vein**2)
        ribs=np.cos(24*v+vein*4.5)
        if kind=='barbs':
            light=.66*art+.19*ribs+.51*(.71-v)
        elif kind=='leaf':
            light=.70*art+.24*stalk+.16*ribs-.22*v
        elif kind=='veins':
            light=.80*art-.095*ribs-.16*v
        else:
            light=.55*art+.59*(.69-v)+.11*np.cos(9*vein)
    elif kind=='plume':
        light=.50*art+.44*local+.11*np.cos(u*31+(v-.5)**2*6)
    elif kind=='flower':
        light=.65*art+.51*flash(.47,.24,.35,.27)-.26*v
    elif kind in ('wing','sail'):
        rib=np.cos(16*u+2*v+3*u*v)
        light=.52*art+.51*local-.16*contour
        if kind=='wing':
            light+=np.clip((u-.36)*3,0,1)*(.24*rib+.36)
        else:
            light+=.28*(.68-v)+.22*rib
    elif kind=='melon':
        light=.52*local+.49*art-.08*np.cos(19*u)
    elif kind=='shade':
        # Cool reflected light along the upper edge of Gengar's spines.
        light=.75*(.47-v)+.66*flash(.33,.20,.43,.23)-.40*flash(.57,.68,.26,.21)
    elif kind=='scale':
        light=.48*art+.56*local+.14*np.cos(15*v+np.abs(2*u-1)*2)
    elif kind=='silk':
        light=.68*art+.51*local
    elif kind in ('hide','leather'):
        light=.57*art+.51*local
    elif kind in ('pearl','horn','volt'):
        light=.67*art+.64*local
    else:
        raise ValueError(kind)
    weight=(strength*np.clip(light,-1,1))[:,:,None]
    # Use the same surface relief for each palette and retain deep colors.
    low=np.maximum(color*.14,color-148)
    high=color+.22*(255-color)+np.minimum(color*.58,80)
    if kind in ('ruby','gem','steel','enamel','barrel'):
        high=color+.71*(255-color)
    elif kind=='shade':
        high=color+[69,41,104,76,52,100]
    elif kind=='wing':
        high=color+[36,62,98,54,83,81]
    return np.rint(color+np.maximum(weight,0)*(high-color)+np.minimum(weight,0)*(color-low)).clip(0,255)


def projection(p,n,kind):
    # One coordinate pair for each bind vertex. Keep those coordinates
    # constant over the animation, including the seams between bones.
    if kind in ('turtle','belly','barbs','leaf','wing','veins','sail',
                'fin','flower','plume','coral','gem'):
        x,y,z=p.transpose(2,0,1)
        if kind in ('wing','barbs','leaf','sail','veins','fin','flower'):
            x=np.abs(x)
        elif kind=='turtle':
            x=x-.56*z
        elif kind=='coral':
            x=x+.40*z
        else:
            x=x+.16*z
        lo=np.stack([x,-y],axis=-1)
        lower,upper=np.percentile(lo,[2,98],axis=(0,1))
        mapped=np.clip((lo-lower)/np.maximum(upper-lower,1.e-6),0,1)
        if kind in ('turtle','coral','flower','gem'):
            mapped=mapped*.89+.11*(.5+.5*n[:,:,:2]*[1,-1])
        return mapped
    return np.clip(.5+.48*n[:,:,:2]*[1,-1],0,1)


def decorate(parent,iw,body,atlas,uv,labels,centers,active):
    if iw not in MATERIALS:
        return
    recipes=MATERIALS[iw]
    # Preserve the whole first forty-eight rows, including original
    # per-triangle markings, and never write a referenced palette entry.
    first=48+2*((len(centers)+7)//8)
    assert first<=56 and len(recipes)<=4
    # Eight painted texels survive the source projection without storing
    # sub-pixel detail that disappears on the 320-pixel display.
    w=h=8
    p=np.concatenate([piece.p for piece in body]).round(6)
    n=np.rint(np.concatenate([piece.n for piece in body])*127)/127
    palette=centers.astype(float)
    flat=np.ones(len(labels),bool)
    flat[active]=False
    candidates=np.stack([np.frombuffer(bytes.fromhex(key),dtype='u1') for key,*_ in recipes])
    d=((palette[:,None,:3]-candidates)**2).sum(axis=2)
    for j,(name,kind,slot,amount) in enumerate(recipes):
        # Quantization moves individual swatches by a few RGB values. Only
        # shade a close match, leaving all other swatches untouched.
        label=d[:,j].argmin()
        if d[label,j]>12**2 or d[label].argmin()!=j:
            continue
        indices=np.flatnonzero((labels==label)&flat)
        if len(indices)==0:
            continue
        page=parent.textures[slot] if slot is not None else None
        target=paint(palette[label],kind,page,amount,w,h)
        left=j*w
        atlas[first:first+h,left:left+w]=target
        st=projection(p[indices],n[indices],kind)
        uv[indices]=[left+.5,first+.5]+np.rint(st*[w-1,h-1])
