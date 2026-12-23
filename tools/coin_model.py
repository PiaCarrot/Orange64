"""Gholdengo's four flexible coin stacks and compact environment reflection."""
import numpy as np
from PIL import Image


def metal():
    # A curved strip of skylight and a warmer, dimmer reflected horizon.
    # Tiny3D indexes this by the animated camera-space normals.
    y,x=np.mgrid[-.975:1:40j,-.975:1:40j]
    def band(d,width):
        return np.exp(-(d/width)**2)
    u=x-.16*y+.11*y*y
    v=y+.18*x*x
    q=.64-.21*v+.105*np.sin(5*u+.35)
    q+=.52*band(u+.36,.118)+.28*band(u-.77,.09)
    q+=.29*band(v+.50,.18)-.32*band(v-.31,.095)
    q+=.36*band(u+.33,.042)+.18*band(u-.02,.18)*band(v+.38,.18)
    q-=.33*band(u+.71,.14)+.19*band(u-.32,.14)
    q+=.42*band(x*x+y*y-.99,.115)
    levels=[.0,.27,.45,.69,.84,1.0,1.17]
    stops=[[94,43,15],[164,84,18],[218,138,19],[255,198,32],[255,229,93],
           [255,244,162],[255,255,244]]
    rgb=np.dstack([np.interp(q,levels,channel) for channel in zip(*stops)])
    return Image.fromarray(np.rint(rgb).astype('u1')).convert('RGBA')


def inlay(tri,s,t):
    return tuple((*v[:4],32*s,32*t,*v[6:]) for v in tri)


def gild(tri):
    # Metal doesn't use atlas UVs. Store the soft occlusion in the S channel
    # so the renderer can tint the vertices once, before the first draw.
    out=[]
    for v in tri:
        joint,x,y,z=v[:4]
        if joint==14:
            depth=35+int(max(0,.58-y)*475)
        elif joint in (1,10,11,12,13):
            depth=round(np.interp(y,[.06,.16,.31,.41,.468],[30,0,16,68,126]))
        elif joint==3:
            depth=max(0,round((.8-y)*390))
        else:depth=0
        out.append((*v[:4],depth,0,*v[6:]))
    return tuple(out)


def smile(m):
    # The thin recessed lips collapse into a slit on the reduced mesh.
    # Keep the original crown tilt and curve the smile around the chin.
    profile=[(-.058,1.072,1.064,.069),(-.039,1.067,1.043,.075),
             (-.017,1.068,1.039,.077),(.009,1.073,1.049,.075),
             (.025,1.080,1.071,.069)]
    def line(x,y,z,s):return (5,x,y,z,s*32,2*32,0,-18,126)
    top=[line(x,y,z,3) for x,y,_,z in profile]
    lip=[line(x,y,z-.003,6) for x,_,y,z in profile]
    for i in range(1,len(profile)):
        m.tris[3].extend([(top[i-1],lip[i-1],top[i]),(lip[i-1],lip[i],top[i])])


def belt(m):
    # The reduced black belt was a diamond, exposing a strip of body
    # through each side. Taper the strap to the actual waist. Reuse the
    # original satchel's cloth joint, including the small silver buckle.
    joint=m.names.index('root_cloth')
    cloth=m.tris[3]
    sides=12
    angles=np.arange(sides)*(2*np.pi/sides)
    def point(p,n,u,v):
        return (joint,*np.round(p,6),round(32*u),round(32*v),*np.rint(n*127).astype(int))
    def wrap(a,b):
        for j in range(len(a)):
            cloth.extend([(a[j-1],a[j],b[j]),(a[j-1],b[j],b[j-1])])
    sleeve=None
    for y,w,d,v in ((.492,.167,.098,1),(.494,.215,.135,1),(.572,.187,.130,2),(.574,.134,.083,2)):
        ring=[point([w*np.sin(a),y,d*np.cos(a)-.004],
                    np.array([np.sin(a),0,np.cos(a)]),11,v) for a in angles]
        if sleeve:wrap(sleeve,ring)
        sleeve=ring
    normal=np.array([-.61,0,.792])
    tangent=np.array([.792,0,.61])
    center=np.array([-.155,.533,.093])
    rim=[]
    front=[]
    for a in np.arange(8)*(np.pi/4):
        u,v=np.cos(a),np.sin(a)
        radial=u*tangent+[0,v,0]
        rim.append(point(center-.021*normal+.063*radial,radial,14,1))
        front.append(point(center+.013*normal+.056*radial,normal,8+7*u,12-7*v))
    wrap(rim,front)
    for i in range(2,len(front)):
        cloth.append((front[0],front[i-1],front[i]))


def details():
    face=np.empty((20,16,4),'u1')
    face[:4,:4]=[65,25,4,255]
    face[:4,4:8]=[189,63,19,255]
    face[:4,8:13]=[31,25,31,255]
    face[:4,13:]=[91,95,119,255]
    y,x=np.mgrid[-1:1:16j,-1:1:16j]
    metal=np.interp(.6*x+y,[-1.4,-.45,.0,.48,1.25],[150,214,255,164,110])
    metal[(x*x+y*y)>.75]=145
    arc=((x*x+y*y)<.41)&((x*x+y*y)>.19)&((x<0)|(y>0)|(y<-.3))
    metal[arc|((x>0)&(x<.58)&(abs(y)<.09))]=99
    face[4:,:,:3]=np.dstack((metal*.93,metal*.97,np.minimum(255,metal+16)))
    face[4:,:,3]=255
    return Image.fromarray(face)


def paint(m):
    # Separate the recessed face and cloth from the metal. Keep the original
    # satchel panels and the different eye rings on the shiny variant.
    for k in (0,1):
        page=np.array(m.textures[k])
        tris=m.tris[k]
        m.tris[k]=[]
        for tri in tris:
            points=np.array(tri)
            _,_,y,z,u,v=points.mean(axis=0)[:6]
            u,v=int(u/32),int(v/32)
            r,g,b=map(int,page[v,u,:3])
            if k==1:
                if r>95 and g>.58*r and b<.79*g:
                    m.tris[0].append(gild(tri))
                elif r>2*g:
                    # Share the face page with both red satchel panels.
                    m.tris[3].append(tuple((*q[:4],q[4]+16*32,q[5]-7*32,*q[6:]) for q in tri))
            elif points[:,2].max()>1.255:
                continue  # Stock hair, replaced below with four curved stacks.
            elif r<150:
                m.tris[3].append(inlay(tri,2,2))
            elif 1.04<y<1.1 and z>.03 and (15<=u<=17 and 19<=v<=21 or 11<=u<=13 and 7<=v<=10):
                m.tris[3].append(inlay(tri,6,2))
            else:m.tris[0].append(gild(tri))
    smile(m)
    belt(m)
    m.tris[1]=m.tris.pop(3)
    face=np.asarray(details())
    gold=metal()
    for alt,pages in enumerate((m.textures,m.shiny)):
        pages[0]=gold
        fabric=np.asarray(pages[1])[7:27,:20]
        pages[1]=Image.fromarray(np.hstack((face,fabric)))
        eye=np.array(pages[2])
        y,x=np.mgrid[-1:1:complex(eye.shape[0]),-1:1:complex(eye.shape[1])]
        radius=x*x+(.82*y)**2
        eye[:,:,:3]=[14,58,92] if alt else [80,34,6]
        eye[(radius<.40),:3]=[255,216,65]
        eye[(radius<.115),:3]=[34,123,169] if alt else [171,74,4]
        eye[((x+.155)**2+(y+.34)**2)<.055,:3]=[255,255,215]
        pages[2]=Image.fromarray(eye)


# From the face outwards. Front and rear tufts reach different heights,
# with staggered bends so all four tips read from a three-quarter view.
LOCKS=('left_hair_a','right_hair_a','left_hair_b','right_hair_b')


def unit(v):
    return v/np.linalg.norm(v)


def stack(m,src,n,name):
    root=src.bones[name+'_01'][:3,3]
    h=1 if name.startswith('left') else -1
    if n<2:
        arc=[[0,-.012,0],[.009,.055,-.007],[.033,.134,-.031],
             [.066,.207,-.072],[.110,.255,-.117],[.117,.260,-.122]]
    else:
        arc=[[0,-.012,0],[.036,.039,.005],[.102,.078,.004],
             [.182,.077,-.012],[.243,.047,-.046],[.250,.042,-.050]]
    centers=np.array(arc)*[h,1.,1.]
    if h<0:
        centers[1:,1]-=np.linspace(0,.026 if n<2 else -.028,5)
        centers[1:,2]+=np.linspace(0,.059,5)
    centers+=root
    start=len(m.names)
    head=m.names.index('head')
    for j in range(4):
        m.names.append('coin_'+name+'_%02d'%(j+1))
        m.parents.append(head if j==0 else start+j-1)
    m.pivots=np.vstack((m.pivots,centers[:4]))
    joints=[head,start,start+1,start+2,start+3,start+3]
    rings=[]
    sides=6
    angles=np.arange(sides)*(2*np.pi/sides)
    def point(j,p,normal):
        return (j,*np.round(p,6),0,0,*np.rint(normal*127).astype(int))
    for j,(p,r,joint) in enumerate(zip(centers,[.014,.021,.031,.043,.052,.046],joints)):
        axis=unit(centers[min(5,j+1)]-centers[max(0,j-1)])
        side=unit(np.cross(axis,[0,0,1]))
        front=np.cross(axis,side)
        ring=[]
        for angle in angles:
            radial=np.cos(angle)*side+np.sin(angle)*front
            normal=unit(radial+axis*(1.4 if j==5 else .22 if j==4 else -.13))
            ring.append(point(joint,p+r*radial,normal))
        rings.append(ring)
    for a,b in zip(rings,rings[1:]):
        for j in range(sides):
            m.tris[0].extend([(a[j-1],a[j],b[j]),(a[j-1],b[j],b[j-1])])
    cap=[point(joints[-1],v[1:4],axis) for v in rings[-1]]
    for j in range(2,sides):
        m.tris[0].append((cap[0],cap[j-1],cap[j]))


def finish(m,src):
    paint(m)
    for n,name in enumerate(LOCKS):
        stack(m,src,n,name)
    m.raw=np.array(sorted({v[:4] for group in m.tris.values() for t in group for v in t}))
    m.used=sorted(set(m.raw[:,0].astype(int)))
    assert m.used.index(m.names.index('head'))==2 and len(m.used)==27


def follow(p):
    # A wave starts at the crown, then rolls out through the coins. Stagger
    # the release after each attack and hit so the tips settle last.
    for n,name in enumerate(LOCKS):
        h=1 if n%2==0 else -1
        for k in range(4):
            w=p.cycle-.48*k+1.22*n
            idle=p.rest*np.sin(w)
            ripple=p.rest*np.sin(2*w+.73*k)
            lag=np.clip(p.t-.045*k,0,1)
            envelope=1-np.clip((p.t-.84)/.16,0,1)
            force=np.interp(lag,p.t,8*p.swing-11*p.stun+5*p.spell+4*p.step)*envelope
            p.turn('coin_'+name+'_%02d'%(k+1),
                   5.5*idle+3*ripple+force-7*p.fold,
                   h*(2.7*idle-1.5*ripple+.22*force),
                   h*(4*idle-2.1*ripple-.5*force+4*p.fold))
