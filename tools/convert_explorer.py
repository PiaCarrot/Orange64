"""Retarget the supplied Elaine COLLADA model to the field rig and N64 TMEM.

Usage: python tools/convert_explorer.py [path/to/Elaine.zip]
Writes a scratch reference to build/Elaine, separate from the playable hero.
Requires numpy, Pillow and fast-simplification 0.2.0. This is an offline
asset conversion. Only the packed mesh and N64 textures ship in the ROM.
"""
from io import BytesIO
from pathlib import Path
from library import library, use_sdk_packages
import sys
import xml.etree.ElementTree as ET
from zipfile import ZipFile
import numpy as np
from PIL import Image
from rig import weights,weighted,BONES,JOINT,CHIN,HEAD_SCALE
from characters.cast import Model, ART, BODY, HEAD, TAIL, LEG_L, LEG_R, FOOT_L, FOOT_R

use_sdk_packages('mesh')
import fast_simplification as simplify

# Each page is exactly one TMEM load. The two eye materials use a combined
# version of the socket and pupil passes, which share a surface in the DAE.
PAGES=['eyes','blink','face','cap','hair','tops','bottoms','bag','shoes']
ORIGINAL={'bag':178, 'bottoms':94, 'cap':444, 'face':205, 'hair1':260, 'hair2':204,
        'hand':142, 'leg':118, 'neck':26, 'shoes':148, 'tops':166}
FIELD={'bag':90,'bottoms':64,'cap':112,'face':106,'hair1':120,'hair2':70,
       'hand':70,'leg':60,'neck':14,'shoes':68,'tops':76}
CLOSE={'bag':140,'bottoms':94,'cap':184,'face':174,'hair1':192,'hair2':120,
       'hand':110,'leg':96,'neck':22,'shoes':116,'tops':137}
FAR={'bag':50,'bottoms':36,'cap':70,'face':52,'hair1':64,'hair2':44,
     'hand':36,'leg':42,'neck':12,'shoes':40,'tops':40}
TINTS={'cap':(1.14,.94,.95),'hair':(.89,.77,.73),'bottoms':(.64,.83,1.32)}
HEAD_PARTS={'face','cap','hair1','hair2'}

def rgba5551(p):
    r,g,b=np.clip(np.rint(p),0,255).astype(np.uint16).transpose(2,0,1)
    return (((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|1).astype('>u2').tobytes()

def closed_lip(page,row):
    """A single ink line in final texel space keeps the lips together."""
    yy,xx=np.mgrid[:32,:64]
    u=(xx-31.5)/(4.25 if row==24 else 4.85)
    zone=(abs(xx-31.5)<7.)&(abs(yy-row)<2.15)
    page[zone]=[247,216,202]
    alpha=np.clip(1.-abs(yy-row+.56*u*u),0,1)*np.clip(5*(1.13-abs(u)),0,1)
    alpha=alpha[zone,None]
    page[zone]=page[zone]*(1-alpha)+[131,59,57]*alpha
    return page

def textures(archive,root):
    def source(name):
        path='Elaine/Textures/tr0002_00_'+name+'_99.png'
        return np.array(Image.open(BytesIO(archive.read(path))).convert("RGB"),np.float32)
    atlas=source('eye_col')
    eye=atlas[:256,:512]
    iris=source('eye_lyc')
    eyes=eye*iris/255
    blink=atlas[512:768,:512]
    face=source('skin_col')[:512]
    packed=bytearray()
    for name in PAGES:
        if name=='eyes': page=eyes[:,32:480]
        elif name=='blink': page=blink[:,32:480]
        elif name=='face': page=face
        else: page=source(name+'_col')
        page=page.copy()
        if name=='cap':
            # Retain scarlet panels and the two-part cap emblem in daylight.
            red=page[:,:,0]-page[:,:,1]>44
            page[red]*=np.array([1.06,.61,.76])
        if name=='tops':
            navy=page.max(axis=2)<97
            page[navy]*=np.array([.63,.81,1.37])
        if name in TINTS:
            page*=np.array(TINTS[name])
        # Integrate colors over an N64 texel footprint, preserving dark linework.
        h,w=page.shape[:2]
        samples=page.reshape(32,h//32,64,w//64,3)
        small=samples.mean(axis=(1,3))
        if name in ('face','eyes','blink'):
            ink=samples.min(axis=(1,3))
            small=small*.79+ink*.21
        if name=='face':closed_lip(small,24)
        packed.extend(rgba5551(small))
    assert len(packed)==len(PAGES)*4096
    geom=next(g for g in root.findall('.//geometry') if '00_faceSkin' in g.get('id'))
    face_chart=list(face_groups(geom))
    for iris_pass in (eyes,blink):
        packed.extend(bake_expression(face_chart,face,iris_pass[:,32:480],lip=True))
    (ART/'hero.rgba16').write_bytes(packed)

def unit(vectors):
    return vectors/np.maximum(np.linalg.norm(vectors,axis=-1,keepdims=True),1e-10)

def uv_islands(original,source_uv):
    """Identify UV shells without joining the two sides of an atlas seam."""
    parent=list(range(len(original)))
    def root(i):
        while parent[i]!=i:
            parent[i]=parent[parent[i]]
            i=parent[i]
        return i
    ids={}
    for i,tri in enumerate(np.concatenate([original,source_uv],axis=2).round(4)):
        for v in tri:
            parent[root(i)]=root(ids.setdefault(tuple(v),i))
    return np.array([root(i) for i in range(len(original))])

def weld_uv(pts,coords):
    """Collapse sub-texel differences while retaining true UV cuts."""
    by_pos={}
    for xyz,uv in zip(pts.reshape(-1,3),coords.reshape(-1,2)):
        groups=by_pos.setdefault(tuple(xyz),[])
        for refs in groups:
            if max(abs(refs[0]-uv)*[63,31])<.79:
                refs.append(uv)
                break
        else:groups.append([uv])
    for groups in by_pos.values():
        for refs in groups:
            center=np.mean(refs,axis=0)
            for tex in refs:tex[:]=center
    return coords

def restore_uv(original, source_uv, reduced, respect_shells=False):
    """Reproject each reduced corner to a nearby original triangle.

    Approach the corner from its own triangle's interior. This lets a single
    geometric point have independent UVs on each side of a material seam.
    """
    a,b,c=original.transpose(1,0,2)
    u,v=b-a,c-a
    n=unit(np.cross(u,v))
    inv=np.linalg.pinv(np.stack([u,v],axis=-1))
    center=original.mean(axis=1)
    dest=reduced.mean(axis=1)
    r=unit(np.cross(reduced[:,1]-reduced[:,0],reduced[:,2]-reduced[:,0]))
    if respect_shells:shell=uv_islands(original,source_uv)
    mapped=[]
    for face,mid,normal in zip(reduced,dest,r):
        sample=face*.93+mid*.07
        # On the brim and the crown a single face may otherwise sample
        # three unrelated panels. Use the midpoint to select the shell.
        if respect_shells:sample=np.vstack((sample,mid))
        d=((sample[:,None]-center)**2).sum(axis=-1)
        subset=np.argsort(d,axis=-1)[:,:22]
        delta=sample[:,None]-a[subset]
        weights=np.einsum('ijkl,ijl->ijk',inv[subset],delta)
        weights=np.concatenate([1-weights.sum(axis=-1,keepdims=True),weights],axis=-1)
        weights=np.clip(weights,0,1)
        weights/=np.maximum(1e-9,weights.sum(axis=-1,keepdims=True))
        projected=(original[subset]*weights[...,None]).sum(axis=-2)
        error=((projected-sample[:,None])**2).sum(axis=-1)
        error+=(1-n[subset]@normal)*.36
        if respect_shells:
            chosen=shell[subset[-1,error[-1].argmin()]]
            error=error[:3]+(shell[subset[:3]]!=chosen)*72
            subset=subset[:3]
            for i in range(3):
                if not (shell[subset[i]]==chosen).any():
                    other=np.flatnonzero(shell==chosen)
                    subset[i,0]=other[d[i,other].argmin()]
                    error[i,0]=0
        best=error.argmin(axis=1)
        index=subset[np.arange(3),best]
        # Re-evaluate the exact corner on the selected chart.
        coeff=np.einsum('ijk,ik->ij',inv[index],face-a[index])
        coeff=np.column_stack((1-coeff.sum(axis=1),coeff))
        coeff=np.clip(coeff,-.06,1.06)
        coeff/=coeff.sum(axis=1,keepdims=True)
        mapped.append((source_uv[index]*coeff[:,:,None]).sum(axis=1))
    return np.array(mapped)

def retarget(part,x,y,z):
    side=1 if x>=0 else -1
    if part in HEAD_PARTS:
        # Resize the face, hair and hat together about the chin. Leave
        # the jaw aligned with the neck, even on the low-detail model.
        return ((x*.0203*HEAD_SCALE,CHIN+(z-96)*.01955*HEAD_SCALE,-y*.0203*HEAD_SCALE),
                TAIL if part=='hair2' else HEAD)
    if part=='leg': joint=LEG_L if side<0 else LEG_R
    elif part=='shoes': joint=FOOT_L if side<0 else FOOT_R
    else: joint=BODY
    if part=='tops':
        arc=max(0.,1-abs(z-81.)/16.)
        x*=1.+.01*arc
        y*=1.+.085*arc
    if part=='tops' and abs(x)>12:
        z-=.89*(abs(x)-12)
        x=side*(12+(abs(x)-12)*.731)
    if part in ('tops','bag'):
        # Taper the far end of the collar and the straps to the shoulder.
        # Keep the chest depth and the daypack body in profile.
        shoulder=min(1.,max(0.,(z-70)/13))
        amount=min(1.,max(0.,(abs(x)-5.95)/7.35))*shoulder
        x-=side*2.04*amount
        z-=1.58*amount
    if part=='shoes':
        x=side*(6.09+(abs(x)-6.09)*1.13)
        z*=1.057
    return ((x*.0168,z*.0145,-y*.0168),joint)


def bake_expression(geometry, face, eye, lip=False):
    """Project the original three facial materials onto one TMEM page.

    For the field mesh the eyelids, pupils and lip no longer need individual
    triangle boundaries. Render in face space so a single mesh can cross
    those boundaries and still blink, even after removing the hidden lips.
    """
    r=4
    width,height=64*r,32*r
    result=np.full((height,width,3),[248,216,202],np.float32)
    depth=np.full((height,width),100.)
    for old,uv,is_eye,*extra in geometry:
        page=extra[0] if extra else (eye if is_eye else face)
        for xyz,tex in zip(old,uv):
            p=face_uv(xyz)*[width/64*63,height/32*31]+r*.5
            p[:,1]=height-p[:,1]
            x0,y0=np.maximum(np.floor(p.min(axis=0)),0).astype(int)
            x1,y1=np.minimum(np.ceil(p.max(axis=0)),[width,height]).astype(int)
            if x1<=x0 or y1<=y0: continue
            bc=(p[1:]-p[0]).T
            if abs(np.linalg.det(bc))<1.e-5: continue
            ys,xs=np.mgrid[y0:y1,x0:x1]
            query=np.column_stack([xs.ravel(),ys.ravel()])+.5-p[0]
            coeff=query@np.linalg.inv(bc).T
            weights=np.column_stack([1-coeff.sum(axis=1),coeff])
            dv=weights@xyz[:,1]
            flag=(weights.min(axis=1)>=-.001)&(dv<depth[ys,xs].ravel())
            xx,yy=xs.ravel()[flag],ys.ravel()[flag]
            sample=weights[flag]@tex
            h,w=page.shape[:2]
            u=np.clip((sample[:,0]*(w-1)).round().astype(int),0,w-1)
            v=np.clip(((1-sample[:,1])*(h-1)).round().astype(int),0,h-1)
            result[yy,xx]=page[v,u]
            depth[yy,xx]=dv[flag]
    samples=result.reshape(32,r,64,r,3)
    page=.87*samples.mean(axis=(1,3))+.13*samples.min(axis=(1,3))
    return rgba5551(closed_lip(page,25) if lip else page)

def face_uv(xyz):
    return (xyz[...,[0,2]]-[-16.5,95.55])/[33,25.3]

def source_arrays(geom):
    src=geom.find('mesh').findall('source')
    def array(k):
        return np.fromstring(src[k].findtext('float_array'),sep=' ').reshape(-1,3)
    return array(0),array(-1)[:,:2],array(1)

def face_groups(geom):
    pos,uv,_=source_arrays(geom)
    for group in geom.find('mesh').findall('triangles'):
        eye=group.get('material') in ('Leye','Reye')
        raw=np.fromstring(group.findtext('p'),dtype=np.int32,sep=' ').reshape(-1,3,3)
        t=uv[raw[:,:,2]]
        if eye: t=(t-[32/1024,1.75])*[1024/448,4]
        else: t=(t-[0,.5])*[1,2]
        yield pos[raw[:,:,0]],t,eye

def source_weights(root,part,pos):
    """Collapse the DAE skin to the ROM skeleton before reducing the mesh.

    Retain the leg-to-shorts and shoulder-to-sleeve gradients. Keep seams
    coherent by looking up weights in bind space, independent of UV indices.
    """
    if part not in ('bottoms','tops','bag','leg'): return None
    ctl=next(c for c in root.findall('.//controller') if '_00_'+part+'Skin' in c.get('id'))
    names={n.get('sid'):n.get('name') for n in root.findall('.//node') if n.get('type')=='JOINT'}
    bones=[names[n] for n in ctl.find('.//Name_array').text.split()]
    source=ctl.find('.//vertex_weights')
    refs={i.get('semantic'):i.get('source')[1:] for i in source.findall('input')}
    val=next(s for s in ctl.findall('.//source') if s.get('id')==refs['WEIGHT'])
    values=np.fromstring(val.findtext('float_array'),sep=' ')
    ids=np.fromstring(source.findtext('v'),sep=' ',dtype=int).reshape(-1,2)
    counts=np.fromstring(source.findtext('vcount'),sep=' ',dtype=int)
    assert len(counts)==len(pos) and counts.sum()==len(ids)
    channels={'Hips':'Hips','Spine1':'Spine','Spine2':'Chest','Spine3':'Chest',
              'Bag1':'Daypack','Bag2':'Daypack','Bag3':'Daypack'}
    for side in 'LR':
        for a,b in [('Shoulder','Shoulder'),('Arm','Upper_arm'),('ArmEX','Upper_arm'),
                    ('Thigh','Thigh'),('Leg','Shin'),('Foot','Foot')]:
            channels[side+a]=b+'.'+side
        channels[side+'Bag1']='Shoulder.'+side
        channels[side+'Bag2']='Shoulder.'+side
        channels[side+'Bag3']='Chest'
    rows=np.zeros((len(pos),len(BONES)))
    verts=np.repeat(np.arange(len(counts)),counts)
    for i in np.unique(ids[:,0]):
        chosen=ids[:,0]==i
        joint=bones[i]
        value=values[ids[chosen,1]]
        if joint in ('LBag2','RBag2'):
            np.add.at(rows[:,JOINT['Chest']],verts[chosen],value*.45)
            value=value*.55
        np.add.at(rows[:,JOINT[channels[joint]]],verts[chosen],value)
    assert np.allclose(rows.sum(1),1,atol=.01)
    positions,idx=np.unique(pos.round(4),axis=0,return_inverse=True)
    idx=idx.ravel()
    skin=np.zeros((len(positions),len(BONES)))
    np.add.at(skin,idx,rows)
    skin/=skin.sum(1)[:,None]
    cache={}
    def lookup(point):
        key=tuple(point)
        if key not in cache:
            d=np.sum((positions-point)**2,axis=1)
            nearest=np.argsort(d)[:4]
            w=skin[nearest[0]] if d[nearest[0]]<1e-6 else (1/d[nearest])@skin[nearest]
            a,b=np.argsort(w)[-2:][::-1]
            cache[key]=weighted(int(a),int(b),w[b]/(w[a]+w[b]))
        return cache[key]
    return lookup

def arms(m,budget,skin=0xffdcc6,sleeved=False):
    """Low-poly arm sections from the sleeve to the fingertips.

    The source T-pose has most of its detail in the fingers. Keep complete
    rings at the shoulder, elbow and wrist at every viewing distance.
    """
    count=7 if budget is CLOSE else 5 if budget is FIELD else 4
    m.material=0
    for side,tag in [(-1,'R'),(1,'L')]:
        clav,upper,lower,hand=[JOINT[b+'.'+tag] for b in ('Shoulder','Upper_arm','Forearm','Hand')]
        rows=[
          (.209,1.282,-.027,.057,.059,weighted(upper,clav,.55)),
          (.238,1.215,-.026,.075,.077,upper),
          (.261,1.076,-.019,.064,.065,upper),
          (.266,1.026,-.017,.061,.066,weighted(upper,lower,.48)),
          (.277, .956, .005,.062,.065,lower),
          (.287, .854, .044,.045,.046,weighted(lower,hand,.62)),
          (.297, .801, .061,.064,.070,hand),
          (.300, .747, .078,.042,.049,hand),
          (.300, .723, .084,   0,   0,hand)]
        last=None
        for n,(x,y,z,rx,rz,joint) in enumerate(rows):
            if sleeved and n==0: continue
            if n==2 and budget is not CLOSE: continue
            if n in (4,7) and budget is FAR: continue
            m.joint=joint
            if not sleeved:
                # Draw the deltoid under the strap without thinning the arm.
                x-=(.034,.034,.018,.012,.006,.002,0,0,0)[n]
                y-=(.019,.013,.004,0,0,0,0,0,0)[n]
            ring=m.loop(side*x,y,z,rx,rz,skin,count=count)
            if last is not None: m.join(last,ring)
            last=ring
        if budget is not FAR:
            m.round(side*.256,.798,.114,.032,.043,.034,skin,count=4)

def compile_model(root,budget,filename):
    m=Model()
    m.faces=[[] for _ in range(3+len(PAGES))]
    for geom in root.findall('.//geometry'):
        part=geom.get('id').split('00_')[1].split('Skin')[0]
        if part not in budget: continue
        if part=='hand':
            arms(m,budget)
            continue
        pos,uv,normals=source_arrays(geom)
        skin=source_weights(root,part,pos)
        combined=part=='face' and budget is not CLOSE
        groups=geom.find('mesh').findall('triangles')
        for group in (groups[:1] if combined else groups):
            mat=group.get('material')
            raw=np.fromstring(group.findtext('p'),dtype=np.int32,sep=' ').reshape(-1,3,3)
            if combined:
                raw=np.concatenate([np.fromstring(t.findtext('p'),dtype=np.int32,sep=' ').reshape(-1,3,3) for t in groups])
                mat='combined'
            old=pos[raw[:,:,0]]
            coords=uv[raw[:,:,2]]
            if part=='cap' and budget[part]==444:
                # Keep visor UVs, the cutout above the tie and the cap badge.
                page='cap'
                pts=old
                normal=unit(normals[raw[:,:,1]])
            elif mat in ('Leye','Reye'):
                # Keep the original eye topology right down to the shared edges.
                page='eyes'
                pts=old
                coords=(coords-[32/1024,1.75])*[1024/448,4]
                normal=unit(normals[raw[:,:,1]])
            else:
                page=('face' if part=='face' else mat)
                pts,idx=np.unique(old.reshape(-1,3).round(4),axis=0,return_inverse=True)
                idx=idx.reshape(-1,3).astype(np.int32)
                pts,idx=simplify.simplify(pts,idx,target_count=budget[part],preserve_border=part=='face' and not combined)
                # Smooth the original vertex normals over the simplified silhouette.
                nearest=(((pts[:,None,:]-old.reshape(-1,3))**2).sum(axis=-1)).argmin(axis=1)
                normal=unit(normals[raw[:,:,1].ravel()[nearest]])[idx]
                pts=pts[idx]
                if combined: coords=face_uv(pts)
                elif page!='skin':
                    coords=restore_uv(old,coords,pts,page=="cap")
                    if page=='face': coords=(coords-[0,.5])*[1,2]
                else: coords=np.zeros((*pts.shape[:2],2))
            m.material=11 if combined else 0 if page=='skin' else PAGES.index(page)+2

            coords=np.clip(coords,0,1)
            if page not in ("skin","eyes") and not combined:coords=weld_uv(pts,coords)
            for tri,tex,light in zip(pts,coords,normal):
                points=[]
                for p,(u,v),n in zip(tri,tex,light):
                    xyz,segment=retarget(part,*p)
                    m.joint=skin(p) if skin else weights(part,xyz,segment)
                    value=np.clip(.89+.163*np.dot(n,[-.61,-.36,.701]),.72,1)
                    if part=='face': value=.933+.067*max(0,np.dot(n,[-.63,-.52,.55]))
                    tint=np.array([251,218,200]) if page=='skin' else np.array([255,255,255])
                    r,g,b=map(int,np.clip(tint*value,0,255))
                    points.append(m.point(xyz,r<<16|g<<8|b,63*u,31*(1-v)))
                m.triangle(*points)
    data=m.compile()
    print(filename,sum(map(len,m.faces)),'triangles,',len(data),'bytes')
    (ART/filename).write_bytes(data)

if __name__=='__main__':
    source = sys.argv[1] if len(sys.argv)>1 else library('reference/Elaine/Elaine.zip')
    ART = ART.parent/'build'/'Elaine'
    ART.mkdir(parents=True,exist_ok=True)
    with ZipFile(source) as archive:
        root=ET.fromstring(archive.read('Elaine/tr0002_00_heroine.dae'))
        for tag in root.iter(): tag.tag=tag.tag.split('}')[-1]
        textures(archive,root)
        compile_model(root,CLOSE,'hero_close.mesh')
        compile_model(root,FIELD,'hero.mesh')
        compile_model(root,FAR,'hero_far.mesh')
