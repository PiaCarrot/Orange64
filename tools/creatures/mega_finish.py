"""Native-size accents for a few supplied rigs.

The accents are painted at export. Both palettes share the same atlas
footprint and skeleton across the original motion tracks.

From the project root with the supplied model sources staged, rebuild
all 121 PBR records into an isolated bank and compare the result with
the cartridge bank. No additional game files are needed by the renderer.

    python -B tools/pbr_models.py --jobs 2 --cache build/pbr/rebake --output build/pbr/rebake.bin
    python -B tools/pbr_models.py --reuse --check --cache build/pbr/rebake

The eight PBR records with dedicated paint are 255, 277, 296, 306, 307,
414 and the Mega rigs 532 and 536. Rebuild 457 via the separate form bank.
Only use --reuse after baking fresh records for any altered source or hook.
"""
import numpy as np
from PIL import Image


def _ramp(d,w):
    return np.exp(-np.square(d/w))


def _image(rgb,original):
    raw=np.array(original)
    raw[:,:,:3]=np.rint(rgb).clip(0,255).astype('u1')
    out=Image.fromarray(raw)
    out.info.update(original.info)
    return out


def electrode(parts,normal,shiny):
    """Retain the source's tiny, black pupils beneath carved wood brows."""
    for part in parts:
        if '_eye_' in part.name:
            # In the supplied rig the pupil is a recess with a dark
            # inner lip. The simplifier closes most of the slit. Bring
            # its near end to the opening, keeping the far wall inside.
            x,y,z=part.p.transpose(2,0,1)
            front=np.clip((z-.43)/.10,0,1)
            x+=front*(x-.117*np.sign(x))*.78
            z+=front*.027
        if '_body_b_' not in part.name:continue
        # Open the rim as well as the recessed ink. The native crop can
        # otherwise collapse the dark pupil into a single dotted line.
        x,y,z=part.p.transpose(2,0,1)
        dx=x-.117*np.sign(x)
        rim=_ramp(dx,.044)*_ramp(y-.68,.065)*np.clip((z-.50)*20,0,1)
        x+=.89*rim*dx
        base=normal[part.page]
        u,v=np.meshgrid((np.arange(base.width)+.5)/base.width,(np.arange(base.height)+.5)/base.height)
        # The upper material is one radial-grain island. The brows
        # run from the nose towards the outer upper corners.
        a=np.abs(u-.5)
        t=np.clip((a-.024)/.112,0,1)
        brow=.906-.106*t**1.4
        mask=np.clip((.168-a)*33,0,1)*np.clip((a-.006)*58,0,1)
        shadow=_ramp(v-brow,.014)*mask
        bevel=_ramp(v-brow+.026,.019)*mask
        for dest in (normal,shiny):
            old=dest[part.page]
            rgb=np.array(old,dtype=float)[:,:,:3]
            rgb+=(-shadow*81+bevel*32)[:,:,None]*np.array([.97,.92,.75])
            dest[part.page]=_image(rgb,old)


def _manaphy(slot,uv,pairs,xyz):
    """Keep the existing title's face maps, extend the tiny fin islands."""
    if slot!=1:return uv,pairs
    size=pairs[0][0].size
    assert size==(36,56)
    uv=uv.copy()
    a,b=(uv*size).mean(axis=1).T
    fins=(a>22)&(a<28)&(((b>26)&(b<31))|((b>44)&(b<48)))
    assert fins.any() and xyz[fins,:,1].max()<1.2
    # Source UVs squeeze each flipper into 4 by 2 pixels. The lower
    # right of the same page is free, even including filter margins.
    assert not np.any(((uv[~fins]*size)>[15.5,47.75]).all(axis=-1))
    u=np.clip((27.25-uv[fins,:,0]*36)/3.83,0,1)
    v=np.clip((.91-xyz[fins,:,1]-.25*np.sin(3*u))/.82,0,1)
    uv[fins]=np.stack((17.1+17.9*u,48.7+6.45*v),axis=-1)/size

    def finish(im):
        rgb=np.array(im,dtype=float)[:,:,:3]
        x,y=np.meshgrid(np.arange(36)+.5,np.arange(56)+.5)
        # Small warm reflection on the jewel, sharper than the soft
        # wet glint that travels with the upper edge of each flipper.
        jewel=(rgb[:,:,0]>156)&(rgb[:,:,1]<145)&(y<13)
        shine=_ramp(x-12,1.6)*_ramp(y-6,1.4)
        rgb[jewel]+=((8-y)*6+104*shine)[jewel,None]*[.58,1,.96]
        u=(x[48:,16:]-17.1)/17.9
        v=(y[48:,16:]-48.7)/6.45
        wave=.28+.117*np.sin(3*u)
        glint=_ramp(v-wave,.137)*_ramp(u-.72,.254)
        edge=_ramp(u-.993,.14)*_ramp(v-.37,.39)
        tide=(.49-v)*61+glint*62+edge*42
        shift=tide*(u*4).clip(0,1)
        rgb[48:,16:]=rgb[0,0]+shift[:,:,None]*[1,.88,.65]
        return _image(rgb,im)

    return uv,[tuple(finish(im) for im in pair) for pair in pairs]


def _paint(pairs,finish):
    result=[]
    for pair in pairs:
        row=[]
        for original in pair:
            image=finish(original)
            image.info.update(original.info)
            row.append(image)
        result.append(tuple(row))
    return result


def _plane(xyz,size):
    values=xyz[:,:,:2]*[1,-1]
    values-=values.min((0,1))
    values/=values.max((0,1)).clip(.001)
    return (.62+values*(np.array(size)-1.24))/size


def _swatch(pairs,size,shade):
    x,y=np.meshgrid(*(np.linspace(0,1,n) for n in size))
    def finish(original):
        # Promote a uniform 4x4 diffuse swatch, preserving the original
        # color for that palette and expression under the lighting.
        assert len(original.getcolors(2))==1
        rgb=shade(x,y,np.array(original.getpixel((0,0))[:3],dtype=float))
        return Image.fromarray(np.rint(rgb).clip(0,255).astype('u1')).convert('RGBA')
    return _paint(pairs,finish)


def _pelipper(slot,uv,pairs,xyz):
    if slot not in (9,10):return uv,pairs
    w,h=pairs[0][0].size
    u,v=np.meshgrid((np.arange(w)+.5)/w,(np.arange(h)+.5)/h)
    # The pouch unwraps from the midline at U=0. A fine sweep of
    # light sits above tapered folds, fading into its amber lower edge.
    if slot==10:
        folds=2*np.pi*(4.7*u+u*v-.09*v)
        shade=-32*v**1.3+8*np.cos(folds)*_ramp(v-.54,.41)
        sheen=49*_ramp(v-.122-.20*u,.057)*_ramp(u-.18,.19)
        sheen+=33*_ramp(v-.05,.047)
    else:
        sheen=36*_ramp(v-.21,.12)*_ramp(u-.5,.29)
        shade=-8*v
    def finish(im):
        rgb=np.array(im,dtype=float)[:,:,:3]
        # Exclude the mouth interior and rear plumage.
        gold=((rgb[:,:,0]-182)/43).clip(0,1)*((119-rgb[:,:,2])/66).clip(0,1)
        rgb+=gold[:,:,None]*(shade[:,:,None]*[.61,1,.17]+sheen[:,:,None]*[.56,.90,1.27])
        return _image(rgb,im)
    return uv,_paint(pairs,finish)


def _trapinch(slot,uv,pairs,xyz):
    if slot!=0:return uv,pairs
    def shade(u,v,color):
        # A matte shell, with a warmer upper plane and a soft band
        # above the zigzag bite. Its teeth and eye are separate pages.
        edge=abs(2*u-1)
        roll=17-33*v-14*edge**2
        gleam=31*_ramp(u-.37,.265)*_ramp(v-.22,.13)
        ridge=12*_ramp(v-.41-.08*edge,.063)
        return color+(roll+gleam+ridge)[:,:,None]*[.91,1,.83]
    size=(24,16)
    return _plane(xyz,size),_swatch(pairs,size,shade)


def _spheal(slot,uv,pairs,xyz):
    if slot not in (1,10):return uv,pairs
    def shade(u,v,color):
        # Leave the muzzle clear. Warm the lower edge where the
        # belly rolls away from the light, softening toward the center.
        shadow=(v**1.52*31+(2*u-1)**2*15)[:,:,None]
        pearl=_ramp(v-.34,.28)*_ramp(u-.46,.37)
        return color-shadow*[.51,.78,.98]+pearl[:,:,None]*[20,19,26]
    if slot==10:
        # The source's blue/cream seam has a separate material. Carry
        # the belly light across the boundary without tinting the fur.
        from .variant_materials import _surface
        field,live=_surface(uv,xyz,np.zeros_like(xyz),40,50)
        u=(field[0]/8.2+.5).clip(0,1)
        v=((5.45-field[1])/5.7).clip(0,1)
        def flank(im):
            rgb=np.array(im,dtype=float)[:,:,:3]
            weight=live*((rgb[:,:,0]-172)/53).clip(0,1)
            return _image(rgb+(shade(u,v,rgb)-rgb)*weight[:,:,None],im)
        return uv,_paint(pairs,flank)
    size=(8,8)
    return _plane(xyz,size),_swatch(pairs,size,shade)


def _cherubi(slot,uv,pairs,xyz):
    if slot==3:
        def leaf(u,v,color):
            t=13-31*v+10*_ramp(u-.52,.20)
            return color+t[:,:,None]*[.47,1,.37]
        return _plane(xyz,(8,8)),_swatch(pairs,(8,8),leaf)
    if slot!=1:return uv,pairs
    from mega_models import shells
    size=pairs[0][0].size
    assert size==(44,46)
    # Leave the sleeping fruit on its own printed face island. The
    # awake fruit's eyes and smile are independent decals.
    uv=uv.copy()
    indices=max(shells(xyz),key=len)
    uv[indices]=(np.array([8,0])+24*_plane(xyz[indices],(24,24)))/size
    u,v=np.meshgrid(np.arange(24)/23,np.arange(24)/23)
    roll=19-35*v-24*((u-.5)*2)**2
    shine=86*_ramp(u-.31,.091)*_ramp(v-.21,.069)
    shine+=43*_ramp(u-.43,.054)*_ramp(v-.16,.054)
    vein=-27*_ramp(u-.49+.019*np.sin(v*8),.032)*_ramp(v-.11,.21)
    def finish(im):
        rgb=np.array(im,dtype=float)[:,:,:3]
        color=np.median(rgb.reshape(-1,3),axis=0)
        rgb[:24,8:32]=color+(roll+vein)[:,:,None]*[1,.78,.65]+shine[:,:,None]*[.45,1,1]
        return _image(rgb,im)
    return uv,_paint(pairs,finish)


def _cherrim(slot,uv,pairs,xyz):
    if slot!=0:return uv,pairs
    size=pairs[0][0].size
    assert size==(44,46)
    # The folded purple petals occupy the top twelve lines. Keep the
    # sleeping face, stem and leaves in the lower islands untouched.
    uv=uv.copy()
    petals=(uv[:,:,1]*46).max(axis=1)<13
    assert petals.any() and (uv[~petals,:,1]*46).min()>12
    uv[petals]=_plane(xyz[petals],(32,12))*[32,12]/size
    u,v=np.meshgrid(np.arange(32)/31,np.arange(12)/11)
    side=np.abs(u-.50)
    bend=side-.125*np.sin(2.85*v)
    light=20-22*v-18*side**1.4
    light+=19*_ramp(bend-.145,.089)*_ramp(v-.29,.32)
    light-=28*_ramp(bend+.051,.035)
    light-=13*_ramp(bend-.29,.047)
    def finish(im):
        rgb=np.array(im,dtype=float)[:,:,:3]
        rgb[:12,:32]=rgb[3,4]+light[:,:,None]*[1,.79,.91]
        return _image(rgb,im)
    return uv,_paint(pairs,finish)


# Explicit opt-in per IslandWalker model. The hooks receive cropped UVs,
# both palettes with eyelids, and first idle positions by triangle corner.
PBR_FINISH={255:_pelipper,277:_trapinch,296:_spheal,306:_cherubi,307:_cherrim,414:_manaphy}


def eye(iw,piece):
    # Keep the eyelids attached to their original head joint. Thin
    # facial decals can disappear into the forehead after reduction.
    c=piece.p.mean((0,1))
    sign=np.sign(c[0])
    if iw==532:
        piece.p=(piece.p-c)*[1.18,1.07,1.1]+c+[-.011*sign,-.032,.027]
    else:
        piece.p=(piece.p-c)*[1.36,1.24,1.15]+c+[.002*sign,0,.009]


def plumage(iw,body,atlas,uv,patches):
    """Map the skirt folds and cloud volumes into spare atlas rows."""
    top=4*((patches+7)//8)
    h=48-top
    assert h>=20
    u,v=np.meshgrid(np.linspace(0,1,32),np.linspace(0,1,h))
    if iw==532:
        # A mirrored panel around the gathered waist. The long pleats
        # taper towards the top of the dress and spread into the train.
        phase=2*np.pi*(4.55*u+.16*np.sin(u*10.1)+.24*v*(u-.75))
        folds=(.79*np.cos(phase)-.21*np.cos(2*phase))*(.30+.70*v)
        ridge=_ramp(np.sin(phase*.50-.39),.34)*_ramp(v-.64,.39)
        satin=27*folds+24*ridge+20*_ramp(v-.945,.041)-18*_ramp(v-.055,.125)
        cool=((1-folds)*.48+v*.26)[:,:,None]
        base=np.array([214,218,222])+cool*[-19,-16,0]
        dark=np.array([69,69,79])+cool*[-8,-5,1]
        fabric=np.concatenate((base,dark),axis=2)+satin[:,:,None]*[1,1,.96,.95,1,1.14]
        pages={'body'}
    else:
        # Pale ivory highlights on top of each cotton lobe and lavender
        # in the hollow underneath. Bias toward the central light to
        # avoid baking a second, competing light into the turntable.
        lift=1-v
        light=np.clip((lift-.10)*1.39,0,1)
        edge=.12*np.cos(2*np.pi*(u*2.4+v*.46))+.035*np.sin(u*27)
        crest=_ramp(v-(.24+edge),.115)
        depth=_ramp(v-(.82+edge*.43),.142)
        pearl=np.array([171,181,211])+light[:,:,None]*[79,69,43]
        pearl+=(crest*18-depth*14)[:,:,None]*[1,.91,.58]
        fabric=np.concatenate((pearl,pearl),axis=2)
        pages={'bigfeather','wing','neckfeather','hat'}
    atlas[top:48]=np.rint(fabric).clip(0,255).astype('u1')
    at=0
    for piece in body:
        dest=uv[at:at+len(piece.p)]
        at+=len(piece.p)
        if piece.name not in pages:continue
        x,y,z=piece.p.transpose(2,0,1)
        if iw==532:
            if '_body_b_' not in piece.page:continue
            u=np.arctan2(np.abs(x),z+.18)/np.pi
            v=(1.04-y-.09*np.maximum(-z,0))/.99
        else:
            nx,ny,nz=piece.n.transpose(2,0,1)
            u=.5+.31*nx+.16*nz
            v=.59-.40*ny-.111*nz-.047*y
        dest[:,:,0]=.61+30.78*u.clip(0,1)
        dest[:,:,1]=top+.61+(h-1.22)*v.clip(0,1)
