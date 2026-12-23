"""Reduce an animated SDR to an indexed list of original corners.

Use directed edge collapses on the welded surface. A corner can cross an
edge only if the remaining endpoint has its own original attributes on
the same chart. Position copies at seams follow the same collapse on
every chart. This matters at wrist stripes, eyes and hinged jaws.
"""
from collections import defaultdict
import numpy as np


def normalized(v):
    return v/np.maximum(1.e-10, np.linalg.norm(v, axis=-1, keepdims=True))


def rows(a):
    """Return sorted unique row indices and inverse, independent of numpy 1/2."""
    raw=np.ascontiguousarray(a)
    raw=raw.view(np.dtype((np.void, raw.itemsize*raw.shape[1]))).ravel()
    _, ix, inv=np.unique(raw,return_index=True,return_inverse=True)
    return ix,inv.reshape(-1)


def reduce(mesh, poses, count):
    live=mesh.visibility('idle')[0]
    faces=mesh.faces[live]
    materials=mesh.materials[live]
    # Work in normalized world space. The GSmodel indices alone do not
    # identify stitched vertices shared between neighboring objects.
    points=poses[0]
    h=max(float(np.ptp(points[faces],axis=(0,1)).max()),.0001)
    samples=poses/h
    positions=np.rint(samples[[0,len(samples)//2,-1]].transpose(1,0,2).reshape(len(points),-1)*30000)
    indices,group=rows(positions.astype('i4'))
    v=samples[0,indices].astype('f8')
    smooth=mesh.posed('idle',fps=1,normals=True)[0]
    corners=faces.ravel()
    mat=materials.repeat(3)
    # Keep normal splits as shading, without artificially protecting
    # every sharp edge as an atlas boundary.
    uv=mesh.uvs.reshape(len(group),-1)[corners]
    _,attr=rows(np.column_stack([group[corners],mat,np.rint(uv*16000)]).astype('i4'))
    _,inv=rows(np.column_stack([attr,np.rint(smooth[corners]*127)]).astype('i4'))
    rep=np.zeros(inv.max()+1,'i4')
    rep[inv]=corners
    faces=rep[inv].reshape(-1,3)
    chart=np.empty(len(points),'i4')
    # One SDR vertex may be drawn through several materials. Keep the
    # face's actual material in the selector even in that case.
    chart[corners]=attr
    p=group[faces]
    area=np.cross(v[p[:,1]]-v[p[:,0]],v[p[:,2]]-v[p[:,0]])
    good=np.linalg.norm(area,axis=1)>1.e-10
    faces,materials=faces[good],materials[good]
    if len(faces)<=count:
        return faces,materials
    p=p[good]
    area=area[good]
    normal=normalized(area)
    plane=np.column_stack((normal,-np.sum(normal*v[p[:,0]],axis=1)))
    quad=np.zeros((len(v),4,4))
    outer=plane[:,:,None]*plane[:,None,:]
    for i in range(3):np.add.at(quad,p[:,i],outer)
    homogeneous=np.column_stack((v,np.ones(len(v))))
    sample=np.ascontiguousarray(samples[:,indices].transpose(1,0,2))
    protected=np.zeros(len(v))
    # Independent small parts need representation even if flat. Otherwise
    # the smooth face of Lairon's helmet collapses before its rear spikes.
    minimum={}
    for k,total in zip(*np.unique(materials,return_counts=True)):
        minimum[k]=min(total,max(10,int(total*(.60 if total<100 else .42)*min(1,count*2/len(faces)))))
    # Areas with changing UVs contain expressions. Keep these contours
    # sharper when the same error would remove a feature on the back.
    for k in set(materials):
        m=mesh.textures.materials[k]
        if 'eye' in m.name.lower() or m.image.height>=m.image.width*3:
            protected[p[materials==k]]=1
    while len(faces)>count:
        p=group[faces]
        a,b,c=v[p.T]
        norm=np.cross(b-a,c-a)
        # Six directed possibilities per face, with a source wedge
        # counted only once for each neighboring destination.
        left=np.r_[faces[:,0],faces[:,1],faces[:,2]]
        right=np.r_[faces[:,1],faces[:,2],faces[:,0]]
        mat=np.tile(materials,3)
        x,y=group[left],group[right]
        pair=np.minimum(x,y)*len(v)+np.maximum(x,y)
        _,edge,edge_count=np.unique(pair,return_inverse=True,return_counts=True)
        boundary=np.zeros(len(v),bool)
        border=edge_count[edge]==1
        boundary[x[border]]=True
        boundary[y[border]]=True
        src,dst=np.r_[left,right],np.r_[right,left]
        m=np.tile(mat,2)
        n=len(v)
        code=group[src]*n+group[dst]
        src_wedge=chart[src].astype('i8')*65536+m
        dst_wedge=chart[dst].astype('i8')*65536+m
        k,inv=rows(np.column_stack([code,src_wedge,dst_wedge]))
        code,src,dst,m,src_wedge=code[k],src[k],dst[k],m[k],src_wedge[k]
        order=np.argsort(code,kind='stable')
        code,src,dst,m=code[order],src[order],dst[order],m[order]
        uniq,at,support=np.unique(code,return_index=True,return_counts=True)
        fr,to=uniq//n,uniq%n
        arity=np.bincount(group[src[np.unique(src_wedge[order],return_index=True)[1]]],minlength=n)
        # Source wedges cannot be orphaned, and boundary vertices
        # cannot slide to the interior of a fin or an open mouth.
        eligible=(arity[fr]==support)&((~boundary[fr])|boundary[to])
        constrained=np.zeros(len(v),bool)
        for k,total in zip(*np.unique(materials,return_counts=True)):
            if total<=minimum[k]:constrained[p[materials==k]]=True
        eligible&=~constrained[fr]
        if not eligible.any():break
        costs=np.einsum('ni,nij,nj->n',homogeneous[to],quad[fr],homogeneous[to]).clip(0)
        delta=sample[fr]-sample[to]
        sq=np.einsum('ntk,ntk->nt',delta,delta)
        edge_len=sq[:,0]
        costs+=.025*edge_len+.024*sq.max(1)+.12*np.ptp(sq,axis=1)
        costs*=1+1.8*protected[fr]+2.2*boundary[fr]+.15*(support-1)
        costs[~eligible]=np.inf
        around=defaultdict(list)
        for j,(i0,i1,i2) in enumerate(p.tolist()):
            around[i0].append(j);around[i1].append(j);around[i2].append(j)
        stop=min(len(faces)-count,max(8,int(len(faces)*.19)))
        busy=set()
        select=[]
        gone=0
        for q in costs.argsort(kind='stable'):
            if not eligible[q] or gone>=stop:break
            frm,dest=int(fr[q]),int(to[q])
            if frm in busy or dest in busy:continue
            ids=around[frm]
            pp=p[ids]
            changed=np.where(pp==frm,dest,pp)
            keep=~(pp==dest).any(1)
            ns=len(ids)-int(keep.sum())
            if not ns or ns>2 or not keep.any():continue
            # Reject folds and long, nearly zero area triangles. Preserve
            # open lines when the border turns through a sharp angle.
            i,j,k=changed[keep].T
            candidate=np.cross(v[j]-v[i],v[k]-v[i])
            base=norm[ids][keep]
            if (np.sum(base*candidate,axis=1)<.06*np.linalg.norm(base,axis=1)*
                np.maximum(np.linalg.norm(base,axis=1),np.linalg.norm(candidate,axis=1))).any():continue
            successors={}
            for t in range(at[q],at[q]+support[q]):
                successors[int(m[t]),int(chart[src[t]])]=int(dst[t])
            if len(successors)!=support[q]:continue
            select.append((frm,dest,ids,successors))
            gone+=ns
            busy.update(pp.flat)
        if not select:break
        for frm,dest,ids,succ in select:
            quad[dest]+=quad[frm]
            for j in ids:
                for k in range(3):
                    if p[j,k]==frm:
                        faces[j,k]=succ[int(materials[j]),int(chart[faces[j,k]])]
        p=group[faces]
        keep=(p[:,0]!=p[:,1])&(p[:,0]!=p[:,2])&(p[:,1]!=p[:,2])
        faces,materials=faces[keep],materials[keep]
    return faces,materials


def ordered(triangles):
    """Group connected triangles to reuse vertices within each Tiny3D load."""
    adjacent=defaultdict(list)
    for j,tri in enumerate(triangles):
        for v in tri:adjacent[v].append(j)
    remaining=set(range(len(triangles)))
    while remaining:
        used=set()
        candidates=set()
        for _ in range(96):
            if not remaining:break
            if not candidates:q=min(remaining)
            else:
                q=max(candidates,key=lambda i:(sum(v in used for v in triangles[i]),-i))
            tri=triangles[q]
            if len(used.union(tri))>54:break
            remaining.remove(q)
            candidates.discard(q)
            for v in tri:
                used.add(v)
                candidates.update(i for i in adjacent[v] if i in remaining)
            yield tri
