"""Fit the supplied trainers to the wide shot, keeping the bind pose and atlases."""
from collections import defaultdict
from heapq import heappop, heappush
from math import sqrt, sin, cos, tau
from .cast import Model


def _normal(a, b, c):
    x,y,z = (b[i]-a[i] for i in range(3))
    u,v,w = (c[i]-a[i] for i in range(3))
    m,n,t = y*w-z*v,z*u-x*w,x*v-y*u
    length = sqrt(m*m+n*n+t*t)
    return (m/length,n/length,t/length) if length else (0.,0.,0.)


def _joint_weights(j):
    k = (j >> 10)/64
    return {j & 31: 1-k, (j>>5)&31: k} if k else {j:1.}


def _ordered_sum(values):
    # Keep the cartridge collapse order stable across Python 3.12's change
    # to float summation. A last-bit tie can change every subsequent edge.
    total=0.
    for value in values:
        total+=value
    return total


def _cost(a,b,planes):
    dx,dy,dz = (b[i]-a[i] for i in range(3))
    size=dx*dx+dy*dy+dz*dz
    if a[3]!=b[3]:
        x,y=_joint_weights(a[3]),_joint_weights(b[3])
        distance=sum(abs(x.get(i,0)-y.get(i,0)) for i in x.keys()|y.keys())
        if distance>1.72:return None
        size *= 1+distance*distance*4
    error=_ordered_sum((x*b[0]+y*b[1]+z*b[2]+w)**2 for x,y,z,w in planes)
    return error + size*.11


def swimmer_proxy(parts,name):
    """The swimmers have purpose-built rings and UVs at shore distance."""
    from formats.mesh_io import mesh_batches
    if name=='Swimmer':
        from .swimmer_male import wide_swimmer
        return mesh_batches(wide_swimmer(parts))
    if name=='SwimmerF':
        from .swimmer_female import wide_swimmer_female
        return mesh_batches(wide_swimmer_female())
    return None


def wardrobe_mesh(parts,name):
    """Retain the brim, net hoop and skirt outline in distant shots.

    Thin rings are nearly planar. Their collapse costs approach zero even
    when losing the ring would change the entire screen silhouette.
    """
    fixed=set()
    shore=swimmer_proxy(parts,name)
    if shore is not None:
        # Protect the face chart, hair and goggles in the final reduction.
        fixed={p[:4] for mat,tris in shore.items() for tri in tris for p in tri
               if mat==1 or (p[3]&31)==5}
        return sideline_mesh(shore,goal=320,fixed=fixed)
    if name=='Danny':
        from .coach_danny import wide_danny
        return wide_danny(parts)
    if name=='Quackenpoker':
        from .coach_quackenpoker import wide_professor
        return bytes(wide_professor().compile())
    if name in ('Ralph','Emily'):
        from .coach_children import child_surfaces,child_seams
        parts=child_surfaces(parts)
    points=sorted({v[:4] for group in parts.values() for tri in group for v in tri})
    from .coach_friends import friend_seams
    fixed.update(friend_seams(name,points))
    if name in ('Ralph','Emily'):
        fixed.update(child_seams(name,points))
    if name=='Namba':
        # Keep the swept tufts, projecting nose and split whiskers legible
        # at battle distance. Preserve the tie panel and open coat hem.
        fixed.update(v for v in points if v[3]==5 and
                     (abs(v[0])>=.242*2048 or v[2]>.214*2048 or v[1]>1.78*2048))
        fixed.update(v for v in points if v[1] in (round(.797*2048),round(.391*2048)))
        # Preserve the knuckles and both heels in the distant pose.
        for side in (-1,1):
            hand=[v for v in points if v[3]==(12 if side<0 else 15)]
            fixed.add(min(hand,key=lambda v:v[1]))
            shoe=[v for v in points if side*v[0]>0 and v[1]<=25]
            for x,z in ((1,1),(-1,1),(1,-1),(-1,-1)):
                fixed.add(max(shoe,key=lambda v:v[0]*x+v[2]*z))
        fixed.update(v[:4] for tri in parts[2] for v in tri if abs(v[0])<.13*2048)
    if name in ('BugBoy','BugGirl','Beauty'):
        for x,y,z,j in points:
            if j==5 and x*x+z*z>875**2 and y>2920:
                fixed.add((x,y,z,j))
    if name in ('BugBoy','BugGirl'):
        # Protect a few meridians on the straw crown as well as the
        # perimeter so the brim cannot fold into the hair behind it.
        girl=name=='BugGirl'
        hat=sorted({v[:4] for tri in parts[2] for v in tri if v[3]==5})
        for i in range(8):
            a=tau*i/8
            x,z=sin(a)*.313,cos(a)*.327
            f=1.049 if girl else 1.
            y=1.817+.304*z+(.0445 if girl else 0.)
            fixed.add(min(hat,key=lambda v:_ordered_sum((v[j]/2048-p)**2
                                             for j,p in enumerate((x*f,y,z*f)))))
        hoop=[v for v in points if v[3]==7 and v[0]<-925 and v[1]>2480]
        for i in range(6):
            for r in (.169,.193):
                a=tau*i/6
                x,y=-.684+r*sin(a),1.512+r*cos(a)
                fixed.add(min(hoop,key=lambda v:(v[0]/2048-x)**2+(v[1]/2048-y)**2))
    skirts={'Cissy':.298,'Beauty':.467,'BugGirl':.519,'Nurse':.505,
            'Daisy':.357,'Twins':.505,'Gran':.357,'FanMom':.357,'GruntF':.641,'Emily':.565}
    if name in skirts:
        hem=[v for v in points if abs(v[1]-2048*skirts[name])<2]
        # The above-knee .505 hem lines up with the widest leg ring in
        # a walk. An octagonal approximation cuts the two front corners.
        count=12 if name in ('Nurse','Twins','GruntF') else 8
        for i in range(count):
            a=tau*i/count
            fixed.add(max(hem,key=lambda v:sin(a)*v[0]+cos(a)*v[2]))
    if name in ('GruntM','GruntF'):
        # Belt, cap and boot soles. Retain the matching upper skirt
        # vertices so the cloth also clears the stride at a distance.
        belt={round(h*2048) for h in (.774,.842)}
        for x,y,z,j in points:
            if j==1 and y in belt:fixed.add((x,y,z,j))
            if name=='GruntF' and y==round(.736*2048) and 220<abs(x)<300:
                fixed.add((x,y,z,j))
        fixed.add(max(points,key=lambda v:v[2]))
        if name=='GruntM':
            # Keep the bright cuff wrapped around the dark tucked trousers.
            for tri in parts[0]:
                fixed.update(v[:4] for v in tri if .318*2048<v[1]<.325*2048 and v[4]>>16>144)
            fixed.update(v for v in points if v[3]==5 and v[1]<1.66*2048 and v[2]<-.25*2048)
        for side in (-1,1):
            shoe=[v for v in points if side*v[0]>0 and v[1]<32]
            for dx,dz in ((1,1),(-1,1),(1,-1),(-1,-1)):
                fixed.add(max(shoe,key=lambda v:dx*v[0]+.62*dz*v[2]))
    return sideline_mesh(parts,goal=320 if name in ('Ralph','Emily') else 300,fixed=fixed)


def sideline_mesh(parts, goal=300, fixed=frozenset()):
    """Collapse edges to original endpoints on the rig, before strip packing.

    The error metric measures displacement from incident planes. A length
    term protects thin features and a joint penalty keeps elbows and knees.
    Reject inverted triangles, non-manifold links and UV chart crossings.
    The original material, joint weights and atlas coordinates stay in use.
    """
    # Mesh vertices with distinct palette and UV corners can share a joint
    # and position. Move all copies as a unit to keep seams sealed in motion.
    if goal < 1:
        raise ValueError("triangle budget must be positive")
    faces={}
    link=defaultdict(set)
    planes=defaultdict(list)
    normals={}
    queue=[]
    revision=defaultdict(int)
    for group,tris in parts.items():
        for tri in tris:
            keys=tuple(p[:4] for p in tri)
            if len(set(keys))<3:continue
            i=len(faces)
            faces[i]=(group,tuple(tri))
            n=_normal(*tri)
            normals[i]=n
            d=-_ordered_sum(n[j]*tri[0][j] for j in range(3))
            for k in keys:
                planes[k].append((*n,d))
                link[k].add(i)

    def ring(a):
        return {p[:4] for i in link[a] for p in faces[i][1]} - {a}

    # Lazy revision numbers keep stale edges out of the heap selection.
    def enqueue(a,b):
        if a==b or a in fixed:return
        error=_cost(a,b,planes[a])
        if error is not None:heappush(queue,(error,a,b,revision[a],revision[b]))

    for a in link:
        for b in ring(a):enqueue(a,b)
    while len(faces)>goal and queue:
        _,a,b,s,t=heappop(queue)
        if s!=revision[a] or t!=revision[b]:continue
        common=link[a]&link[b]
        if not common or len(common)>2 or len(common)==len(link[a]):continue
        # Keep boundary edges on their original path.
        neighbors=ring(a)
        if len(common)>1 and any(len(link[a]&link[c])==1 for c in neighbors):continue
        if len(neighbors&ring(b))>len(common):continue
        # For a textured face the replacement corner must come from
        # the same chart. Keep strong vertex color boundaries on clothing.
        replace={}
        for i in sorted(common):
            mat,tri=faces[i]
            src=next(p for p in tri if p[:4]==a)
            dst=next(p for p in tri if p[:4]==b)
            replace[mat,src[5:]]=dst
        update={}
        for i in sorted(link[a]-common):
            mat,tri=faces[i]
            src=next(p for p in tri if p[:4]==a)
            dst=replace.get((mat,src[5:]))
            if not dst:
                if mat:break
                dst=b+src[4:]
            if not mat and src[4]!=dst[4]:
                color_delta=sum(((src[4]>>s&255)-(dst[4]>>s&255))**2 for s in (0,8,16))
                if color_delta>9500:dst=b+src[4:]
            new=tuple(dst if p[:4]==a else p for p in tri)
            n=_normal(*new)
            if _ordered_sum(x*y for x,y in zip(n,normals[i]))<.20:break
            update[i]=(mat,new)
        else:
            # Every surviving face passed the fold and seam checks.
            for i in common:
                _,tri=faces.pop(i)
                for p in tri:link[p[:4]].remove(i)
            faces.update(update)
            link[b].update(link[a])
            link[a].clear()
            planes[b].extend(planes.pop(a))
            revision[a]+=1
            revision[b]+=1
            for x in ring(b):
                enqueue(x,b)
                enqueue(b,x)

    grouped=defaultdict(list)
    for mat,tri in faces.values():grouped[mat].append(tri)
    out=Model()
    out.faces=[grouped[k] for k in range(max(parts)+1)]
    return bytes(out.compile())
