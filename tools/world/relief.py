"""Height plans in native field units.

One movement square is one two-unit mesh quad. A stair joins two level
components. A wall may instead have two floors at the same X/Z. The shared
grid stores the majority height, with just the exceptions sent to the RSP.
"""
from collections import Counter
from pathlib import Path
import numpy as np

# North-west corner of a flight. Each goes down to the south.
STAIRS = {
    8: [(16,22),(60,26),(72,34),(40,46),(156,42),(52,182),(44,186),
        (172,166),(178,166)],
    9: [(152,118),(184,118),(164,130),(172,158)],
}


def connected(cells, start):
    """Only flood the intended side of a wall. Never step across a hop."""
    x,z = start
    assert cells[z//2,x//2] in b'.a=gu'
    inside = np.zeros_like(cells, bool)
    pending = [(x//2,z//2)]
    inside[z//2,x//2] = True
    for x,z in pending:
        for i,j in ((x-1,z),(x+1,z),(x,z-1),(x,z+1)):
            if j<0 or i<0 or j>=len(cells) or i>=cells.shape[1] or inside[j,i]:
                continue
            if cells[j,i] not in b'.a=gu':
                continue
            if j!=z and (cells[max(j,z),i]==ord('u') or cells[min(j,z),i]==ord('d')):
                continue
            inside[j,i] = True
            pending.append((i,j))
    return inside


def cove_rock(blocks):
    """Bare-rock blocks on both sides of the Route 55 / Cove boundary."""
    z,x = np.indices(blocks.shape)
    slate = ((blocks>=0x54)&(blocks<=0x5f)) | np.isin(blocks, [
        0x61,0x62,0x63,0x69,0x71,0x72,0x76,0x79,0x7a,0xef,0xf2,0xfd,0xfe])
    # The 57 block includes two floor squares leading into Crystal Cave.
    return (x>=20)&(x<76)&(z>=28)&(z<88)&slate


def millsweet_rock(objects,blocks):
    z,x=np.indices(blocks[::2,::2].shape)*2
    stone=np.isin(blocks[::2,::2],[0x64,0x66,0x6c,0x6e,0x70,0x72,0x74,0x76,
                                   0x77,0x78,0x79,0x7a,0xcb,0xdd,0xc1])
    return stone&(x>=80)&(x<128)&(z>=24)&(z<44)&(objects[::2,::2]==ord('#'))


def millsweet(y,objects,blocks,x,z):
    """Give the waterfall its own valley, from the ravine to the pond.

    Counterforts touch down at different points on the two shores. Leave
    the headwater, the island, both buildings and the climb profile intact.
    """
    cells=objects[::2,::2]
    v,u=np.indices(cells.shape)*2
    crest=(v>=20)&(v<30)&(u>=80)&(u<128)
    stone=millsweet_rock(objects,blocks)
    shoulder=stone|crest|((v>=30)&(v<36)&(u>=96)&(u<120)&np.isin(cells,list(b'WKP')))
    inside=(inner_knots(shoulder,y)>0)&(z>=24)
    shoulder_y=8.3+1.16*np.cos(.52*x+.18*z)+.65*np.sin(.38*x-.9*z)
    shoulder_y+=3.27*np.exp(-((x-108)/12)**2)+np.clip((32-z)*.36,0,2.3)
    shoulder_y+=2.3*np.exp(-((x-92)**2+(z-33)**2)/27)
    y[inside]=shoulder_y[inside]
    # Stepped granite at the sides of the spill. The lip overhangs
    # the pond, with a narrow waterline at the foot.
    for i,k,h in ((98,42,3.3),(100,42,2.6),(102,42,1.5),(114,42,1.1),
                  (116,42,3.6),(118,42,2.3),(94,38,4.6),(98,40,6.6),
                  (118,40,7.1),(116,38,9.2),(92,36,7.7)):
        y[k//2,i//2]=h
    y[(x>=100)&(x<=104)&(z>=32)&(z<=36)]=10.625


def shore_rock(bank, objects, blocks):
    """Dry rock behind the narrow canyon road and the two Sunburst cuts.

    Upper blockers along the north edges of the original blocks have
    ordinary soil underneath them. They belong to the ridge as well.
    Keep hotel crates, fences, flowers and all paths out of this mask.
    """
    cells=objects[::2,::2]
    b=blocks[::2,::2]
    z,x=np.indices(b.shape)*2
    rock=((b>=0x54)&(b<=0x5f))|np.isin(b,[0x61,0x62,0x63,0xb8,0xf2,0xfd,0xfe])
    if bank==6:
        site=((z>=164)&(x>=124))|((x<96)&(z>=112)&(z<128))
        # The crest uses mixed forest/stone corner blocks, a sunken
        # waterline and the reverse edges of the same ledge. Use their
        # individual collision squares. A block number misses the petal
        # of rock at the inside of each bend in the escarpment.
        rock|=(x>=124)&(x<156)&(z>=164)&(z<212)
    else:
        site=(z>=92)&(z<152)&(x>=64)&(x<140)
        rock|=(b>=0xe7)&(b<=0xef)
    # The cave entrance occupies a building footprint in the collision
    # map. The buried part still belongs to the surrounding stone ridge.
    covered=(bank==6)&(z>=168)&(x>=130)&(cells==ord('H'))
    return site&(rock&np.isin(cells,list(b'#u'))|(cells==ord('r'))|covered)


def inner_knots(mask,y):
    a=np.zeros_like(y)
    a[1:mask.shape[0],1:mask.shape[1]]=(mask[1:,1:]&mask[1:,:-1]&
                                         mask[:-1,1:]&mask[:-1,:-1])
    return a


def weathered(a,x,z,peaks):
    """Draw the silhouette from joined, eroded masses of stone."""
    rim=a.copy()
    out=a*2.67
    for height in (1.69,1.2,.97,.6):
        rim=(4*rim+np.roll(rim,-1,0)+np.roll(rim,1,0)+
             np.roll(rim,-1,1)+np.roll(rim,1,1))/8
        out+=rim**3*height
    for u,v,w,h,rise in peaks:
        out+=rise*rim*np.exp(-((x-u)/w)**2-((z-v)/h)**2)
    out+=a*(.35*np.sin(x*1.17+z)+.51*np.sin(z*1.48-x*.41))
    return out


def valencia_rock(objects,blocks):
    """Stone aprons, with the enclosed woodland as the upper floor.

    Only the wall sections are rock. Keep the jumping banks, the
    isolated boulders, the hangar cliffs and all fences independent.
    """
    cells=objects[::2,::2]
    z,x=np.indices(cells.shape)*2
    wall=np.isin(blocks[::2,::2],[0x69,0x6f,0x70,0x72,0x74,0x78,0x7a,0xc0])
    wall|=(x>=180)&(x<192)&(z>=128)&(z<136)
    return wall&(cells==ord('#'))&(x>=68)&(z>=120)


def valencia(y,objects,blocks):
    rock=valencia_rock(objects,blocks)
    timber=np.isin(objects[::2,::2],list(b'WKP'))
    interior=inner_knots(rock|timber,y)>0
    z,x=np.indices(y.shape)*2
    # Keep both rims of every footpath fixed, even on the tight turns
    # around the tree pockets. The highest knobs are on the northern
    # watershed, with lower outcrops bordering the starter meadows.
    out=np.zeros_like(y)
    for a,b,w,h,rise in [
        (104,101,7,7,5.1),(94,112,10,9,4.7),(117,119,10,8,4.3),
        (100,131,4,5,5.5),(80,144,5,6,4.6),(73,152,7,5,5.3),
        (72,168,5,5,4.5),(100,168,5,6,5.4),
        (142,178,6,6,4.9),(181,171,6,8,6.3),(186,132,7,5,6.4)]:
        out+=rise*np.exp(-((x-a)/w)**2-((z-b)/h)**2)
    jagged=.46*np.sin(.93*x+.32*z)+.46*np.cos(1.17*z+.67*x)
    y+=np.where(interior,out+np.minimum(out*.5,1.)*jagged,0)


def sunburst(y,objects,rock,x,z):
    """The forest behind Sunburst's escarpment is the top of the massif.

    A band of wall tiles is a change of grade. The same high surface
    carries on across the trees and embedded rocks, right to the border.
    Neither the beach nor the flower bed between the spurs is on that cap.
    """
    v,u=np.indices(rock.shape)*2
    southeast=(u>=124)&(u<156)&(v>=172)&(v<212)
    woods=southeast&np.isin(objects[::2,::2],list(b'WKP'))
    # Fill the isolated boulders among the trees. Border cells need their
    # outer corners too, or the last row of roots dips toward sea level.
    woods|=southeast&(((u>=152)&(v<=196))|((v>=204)&(u>=134)))
    forest=np.zeros_like(y,bool)
    for a in range(2):
        for b in range(2):
            forest[a:a+woods.shape[0],b:b+woods.shape[1]]|=woods
    # Shared points along the foot stay at the approach height. Inside
    # the rock, interpolate a continuous series of shoulders up to the cap.
    # The far face continues past the edge of the playable map.
    solid=rock|woods
    solid[(u==156)&(v>=164)&(v<212)]=True
    solid[(v==212)&(u>=124)&(u<=156)]=True
    ridge=inner_knots(solid,y)>0
    area=(x>=122)&(x<=156)&(z>=164)&(z<=212)
    def rise(t):
        t=np.clip(t,0,1)
        return t*t*(3-2*t)
    # Sand and flowers stay low even where the island is wide. Distance
    # from the sea alone would lift the small forecourt in front of 1F.
    pad=.29+1.13*rise((x-122)/12)+.09*np.sin(.48*z+.36*x)
    fade=rise((z-162)/6)*rise((x-122)/6)
    base=np.where(area,y+(pad-y)*fade,y)
    high=9.31+1.23*np.sin((z-163)*.067)+.38*np.sin(.46*x+.1*z)+.3*np.cos(.51*z)
    high+=.75*rise((x-143)/9)+.92*rise((z-196)/8)
    anchors=np.where(forest,high,base)
    inside=area&ridge&~forest
    # Lower fingers of rock point out to sea. They rise again towards
    # the unbroken wooded shelf, leaving a second line of exposed stone
    # behind the front lip.
    inland=rise((x-128)/21)
    target=high*(.41+.29*inland)+.46*np.sin(x*.78+z*.32)+.53*np.sin(.74*z)
    for i,j,h in [(133,170,1.8),(129,186,1.32),(139,183,.78),
                  (144,196,-.86),(137,202,1.03),(127,206,.67)]:
        target+=h*np.exp(-((x-i)**2+(z-j)**2)/16)
    surface=np.where(inside,target,anchors)
    for _ in range(8):
        around=(np.roll(surface,1,0)+np.roll(surface,-1,0)+
                np.roll(surface,1,1)+np.roll(surface,-1,1))*.25
        surface=np.where(inside,.68*target+.32*around,anchors)
    y[area]=surface[area]
    for i,j in ((133,175),(141,191)):
        sill=.97 if j==175 else 1.32
        # Keep both sides of the warp level. The covered walk projects
        # into the hillside. Its crown joins the stone behind each door.
        y[(abs(x-i)<=1)&(z>=j-3)&(z<=j+1)]=sill
        y[(abs(x-i)<=3)&(z==j-5)]=sill+4.84
        y[(abs(x-i)==3)&(z==j-3)]=sill+2.32
        y[(abs(x-i)==3)&(z==j-1)]=sill


def headlands(bank,y,objects,blocks):
    """The public paths take precedence over inaccessible rocky plateaux."""
    mask=shore_rock(bank,objects,blocks)
    z,x=np.indices(y.shape)*2
    if bank==6:
        a=inner_knots(mask,y)
        a[z>=164]=0
        y+=.66*weathered(a,x,z,[(91,119,5,7,1.75)])
        sunburst(y,objects,mask,x,z)
    else:
        # Rock Climb opens a winding shelf that runs behind the tower.
        # Form a separate upper walkway with one short, steep approach.
        cells=objects[::2,::2].copy()
        cells[cells==ord('r')]=ord('.')
        path=connected(cells,(77,133))
        assert path.sum()==33
        a=inner_knots(mask&~path,y)
        a[(x==64)&(z>=106)&(z<=122)]=1
        a[(x==136)&(z>=106)&(z<=148)]=1
        out=weathered(a,x,z,[(74,103,6,8,3),(91,100,9,6,3.2),(122,103,6,8,4.5),
                              (130,128,7,13,4),(68,118,4,7,3)])
        y+=.64*out
        # Shoulder breaks cut across both sides of the road on Route 68.
        # The broad shelves at the north end sit below two wooded peaks.
        y+=a*(.76*np.sin(.77*z-.34*x)+.69*np.cos(.61*x+.25*z))
        for u,v,h in ((94,96,2.6),(118,100,2.9),(127,116,1.73),(70,112,2.8)):
            y+=a*h*np.exp(-((x-u)**2+(z-v)**2)/26)
        # Exact endpoints of the climb stay unchanged while walking either
        # direction. The landing shares all vertices with the upper trail.
        shelf=y[68,38]+2.69
        for j,i in zip(*np.where(path)):
            y[j:j+2,i:i+2]=shelf
        y[67,38:40]=shelf
        y[68,38:40]=shelf-2.69
        # Blend raised city streets into their original downhill hops.
        # Avoid moving any of the foundations on the approach to the camp.
        street=np.clip((x-78)/6,0,1)*np.clip((126-x)/8,0,1)*np.clip((z-90)/9,0,1)
        y+=street*(np.clip((136-z)/2,0,1)*.51+np.clip((120-z)/2,0,1)*.54)
        millsweet(y,objects,blocks,x,z)


def cove(y, blocks):
    """Build one ridge with spurs and a narrow, low opening at the beach."""
    rock = cove_rock(blocks)[::2,::2]
    a = inner_knots(rock,y)
    z,x = np.indices(y.shape)*2
    # A hanging lip above the cave, with the dry cut left open all the way
    # south to the water. Extend the ridge behind the north and west border.
    a[(x>=44)&(x<=54)&(z>=72)&(z<=74)] = 1
    a[(x>=46)&(x<=52)&(z>=76)&(z<=88)] = 0
    a[(x==20)&(z>=30)&(z<=42)] = 1
    a[(z==28)&(x>=20)&(x<=30)] = 1
    out=weathered(a,x,z,[(24,36,7,12,5),(40,52,6,10,3.8),(58,70,10,9,6.3),
                         (32,76,8,6,4.6),(46,64,10,8,2.5)])
    # Recess the cave facade. Its entrance sits on the beach and the
    # crown of the portal intersects the hill, never the other way around.
    y += .75*out
    # The thick band of canopy at the western edge is the east rim of
    # Sunburst's forest. Extend it over the hollows between the spurs.
    woods=(x>=20)&(x<=34)&(z>=48)&(z<=78)
    floor=10.67+.83*np.sin(.41*x+.11*z)+.45*np.cos(.72*z)
    y[woods]=np.maximum(y[woods],floor[woods])
    y[(x>=46)&(x<=52)&(z>=76)&(z<=82)] = 1.5
    y[(x>=46)&(x<=52)&(z==74)] = 4.2
    y[(x>=48)&(x<=50)&(z==84)] = 1.5


def corner_grid(y, cells, levels, stairs):
    """Flatten play surfaces. Don't pull the floor up under a water tile."""
    # Walkable quads own corners over wall/decoration quads. Where two
    # walkable floors meet at a cut, keep a second height for just that quad.
    choices = {}
    def prescribe(x,z,north,south):
        for i,j,y0 in ((0,0,north),(1,0,north),(0,1,south),(1,1,south)):
            choices.setdefault((z+j,x+i), {})[z,x] = y0

    for z,x in zip(*np.isfinite(levels).nonzero()):
        prescribe(x,z,levels[z,x],levels[z,x])
    for x,z in stairs:
        i,j = x//2,z//2
        north,south = levels[j-1,i],levels[j+1,i]
        assert np.isfinite(north+south) and north>south, (x,z,north,south)
        prescribe(i,j,north,south)

    patches = {}
    for (z,x), owners in choices.items():
        # Use the low side on a tie. The cliff cap always covers the join.
        top = min(Counter(owners.values()).items(),key=lambda p:(-p[1],p[0]))[0]
        y[z,x] = top
        for (j,i),value in owners.items():
            if value!=top:
                patches.setdefault((i*2,j*2),{})[2*(z-j)+x-i] = value
    return patches


def crystal(y, objects):
    cells = objects[::2,::2].copy()
    for x,z in STAIRS[8]:cells[z//2,x//2] = ord('#')
    z,x = np.indices(cells.shape)*2
    # Keep the flooded chambers and the approach to the twin waterfalls.
    # Upper and lower galleries share the same slate palette and mesh rate.
    base = .125
    floors = np.full(cells.shape,np.nan)
    valid = np.isin(cells,list(b'.agu='))
    local = ((x<80)&(z<72)) | ((x<76)&(z>=148)) | ((x>=164)&(z>=156))
    local |= ((x>=96)&(x<136)&(z>=84)&(z<124)) | ((x>=144)&(z>=36)&(z<64))
    floors[valid&local] = base
    # A lake keeps its shoreline at pool level even beside a raised gallery.
    floors[(cells==ord('~'))&local] = base
    for start,rise in [
        # 1F. The eastern stair lands in a second, intermediate room.
        ((30,14),2.375), ((60,24),2.875), ((40,44),2.375), ((72,36),1.375),
        # Gallery behind the falls, B2F lookout, then the vault ring.
        ((158,38),2.375), ((48,180),2.375), ((174,182),2.625),
        # Both doorways of the mine overlook the enclosed return chamber.
        ((102,94),2.375), ((130,114),2.375)
    ]:
        region = connected(cells,start)
        assert np.count_nonzero(region)<120, (start,np.count_nonzero(region))
        floors[region] = base+rise
    # Shelf beyond the temporary rockfall, and floor under the exit arches.
    floors[(x>=114)&(x<122)&(z>=88)&(z<=90)] = base+2.375
    # A loose mineral on the rim is part of the upper floor. Extend
    # the edge under the obstruction up to the next blocked drop.
    beside_drop=(np.roll(cells,-1,axis=0)==ord('u'))&(cells==ord('#'))
    for j,i in zip(*np.where(beside_drop&local)):
        sides=floors[j,i-1:i+2]
        if np.any(sides>base):floors[j,i]=np.nanmax(sides)
    # Continue the rock bed under pillars and crystals. A shared corner
    # surrounded entirely by blocked squares otherwise keeps a sample
    # from the old rolling ground, leaving a sinkhole under the deposit.
    # Only fill the interior. corner_grid gives every path, landing and
    # pool absolute priority over this supporting rock.
    stone = (cells==ord('#'))&local
    for i,j in STAIRS[8]:stone[j//2,i//2] = False
    filled = floors.copy()
    for _ in range(2):
        edge = np.pad(filled,1,constant_values=np.nan)
        adjacent = np.fmax.reduce([edge[2:,1:-1],edge[:-2,1:-1],
                                   edge[1:-1,2:],edge[1:-1,:-2]])
        filled = np.where(stone&np.isnan(filled),adjacent,filled)
    support = np.pad(filled,1,constant_values=np.nan)
    inside = np.maximum.reduce([support[1:,1:],support[:-1,1:],
                                support[1:,:-1],support[:-1,:-1]])
    np.copyto(y[:inside.shape[0],:inside.shape[1]], inside, where=np.isfinite(inside))
    # In a plan view the side of a cliff occupies a whole square. That
    # square is the *foot* of the wall in 3D, not a second raised slab.
    # Carry the upper rock bed continuously under the surrounding columns.
    vault=(x>=164)&(x<188)&(z>=156)&(z<188)
    floors[vault] = base+2.625
    floors[(x>=170)&(x<182)&(z>=168)&(z<180)] = base
    floors[83,86] = floors[83,89] = np.nan
    y[78:95,82:95] = base+2.625
    patches=corner_grid(y,cells,floors,STAIRS[8])
    # Above the two 1F east hops, the walkable approach narrows to an
    # elevated lip. The exit to Sunburst sits one step below it, still
    # high enough to expose the UP_WALL edge at z=56. Ease both paths
    # back to floor level without moving the door or the crystal beds.
    profile=[0,.25,.875,1.625,2.125,2.125,.875,.875,.875,.875]
    y[24:29,10:20]+=np.outer([0,.5,1,1,1],profile)
    for u in range(30,38,2):
        assert cells[28,u//2]==ord('u')
        patches[u,56]={0:base,1:base}
    return patches


def pinkan(y,terrain,objects,blocks):
    cells = objects[::2,::2].copy()
    z,x = np.indices(cells.shape)*2
    island = (x>=124)&(x<204)&(z>=100)&(z<172)
    for i,j in STAIRS[9]:cells[j//2,i//2] = ord('#')
    # The two approaches from sea level are joined by the cut tree.
    # The high, narrow saddle carries both rails over open water.
    floors = np.full(cells.shape,np.nan)
    beach,shelf,orchard,saddle = .375,2.75,4.125,5.5
    playable = island&np.isin(cells,list(b'.=gu'))
    floors[playable] = shelf
    for start,level in [((152,120),beach),((184,120),beach),
                        ((164,132),orchard),((164,128),saddle)]:
        region = connected(cells,start)
        assert not (region&~island).any()
        floors[region] = level
    # The cabin and palm groves sit on the same plate as their paths.
    grove = island&np.isin(cells,list(b'HPWKc'))
    floors[grove] = shelf
    floors[grove&(x<152)&(z>=112)&(z<128)] = beach
    floors[grove&(x>=184)&(z>=120)&(z<128)] = beach
    floors[grove&(x>=168)&(x<184)&(z>=132)&(z<148)] = orchard
    floors[grove&(x>=156)&(x<172)&(z>=144)&(z<160)] = saddle
    # Environmental trees surround solid walls. Don't turn their bases
    # into separate ledges if they are accessible from the lower side.
    for i,j in zip(*np.where(grove)):
        adj = floors[i-1:i+2,j-1:j+2][playable[i-1:i+2,j-1:j+2]]
        if len(adj):floors[i,j] = max(set(adj),key=lambda n:(np.count_nonzero(n==adj),n))
    # Keep the surf plane under the exposed rail decks. The rail decks
    # sample an absolute support height independent of the water below.
    wet = island&(terrain[::2,::2]==ord('~'))
    floors[wet] = .125
    # The rails run over open water between narrow tongues of rock.
    # Give each abutment a level bed. A joint shared by two shelves
    # and the channel mustn't form a diagonal ramp to sea level.
    rock = (terrain[::2,::2]==ord('#'))&(x>=154)&(x<=178)&(z>=128)&(z<158)
    for j,i in zip(*np.where(rock)):
        if not wet[j-1:j+2,i-1:i+2].any():continue
        u,v=2*i,2*j
        level=saddle
        if u<=156 and v<=146:level=shelf
        if u==162 and v<148:level=orchard
        if u==166 and v<148:level=orchard
        floors[j,i]=level
    # Only beach and the tidal flats front the two northern stairways.
    floors[(x==134)&(z>=112)&(z<118)] = beach
    floors[(x==196)&(z>=112)&(z<116)] = beach
    # Fill the hidden interiors of the solid banks before setting the
    # exact heights at walkable corners. Hop squares keep their own slope.
    area = np.s_[50:86,62:102]
    a = floors[area].copy()
    for _ in range(4):
        buf = np.pad(a,1,constant_values=np.nan)
        near = np.stack([buf[1+j:1+j+a.shape[0],1+i:1+i+a.shape[1]]
                         for i,j in ((1,0),(-1,0),(0,1),(0,-1))])
        fill = np.nansum(near,axis=0)/np.maximum(1,np.isfinite(near).sum(axis=0))
        a = np.where(np.isnan(a)&(fill>0),fill,a)
    # Samples are at vertices, not cell centres. A direct copy biased
    # every free corner to its southeast cell and left sharp triangles
    # along the rail channels and at the bends of the beach cliffs.
    pad=np.pad(np.nan_to_num(a,nan=.125),1,constant_values=.125)
    y[50:87,62:103]=.25*(pad[1:,1:]+pad[1:,:-1]+pad[:-1,1:]+pad[:-1,:-1])
    patches=corner_grid(y,cells,floors,STAIRS[9])
    # Both sides of the small western drop above the grass are reachable
    # via the opening at x=176. The flood fill puts them on the same shelf.
    # Lift the high rim, easing back into the northern trail and eastern stairs.
    ledge=np.outer([.125,.625,1.125,1.125],[1,1,1,1,.5])
    ledge[2,0]=.75  # the shared foot of the little scarp behind the jump
    y[56:60,87:92]+=ledge
    return patches


def paint_heights(bank,y,terrain,objects,blocks):
    if bank==0:valencia(y,objects,blocks)
    if bank in (6,7):headlands(bank,y,objects,blocks)
    if bank==8:return crystal(y,objects)
    if bank==9:
        cove(y,blocks)
        return pinkan(y,terrain,objects,blocks)
    return {}


def write_cuts(path,y,patches):
    """The common mesh stays indexed. Patch only squares sharing a hard edge."""
    output = ['// Generated by tools/world/relief.py with bake_ground.py. Heights in 1/128 units.']
    for x,z in sorted(patches,key=lambda p:(p[1]//8,p[0]//8,p[1],p[0])):
        corners = y[z//2:z//2+2,x//2:x//2+2].flatten()
        for i,v in patches[x,z].items():corners[i] = v
        heights = ','.join(str(round(v*128)) for v in corners)
        output.append(f'    {{{x},{z},{{{heights}}}}},')
    Path(path).write_text('\n'.join(output)+'\n',encoding='utf8')
    print(f'{len(patches)} split squares for {path.name}')
