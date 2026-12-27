"""Art direction for the fields north of Route 49.

All pages use the same CI8 grid, gutter and shared ground samples as Valencia.
The inputs are the actual N64 collision grid plus the original GBC ink masks.
"""
from pathlib import Path
import re
import numpy as np
from terrain_pages import ground_pages

from .field_regions import REGIONS

ROOT=Path(__file__).resolve().parents[2]

def footprints(bank):
    source=(ROOT/'src/shore_data.inc').read_text(encoding='utf8')
    tag=f'static const Building coast_homes_{bank}[]={{'
    if tag not in source:return []
    lines=source.split(tag)[1].split('};')[0]
    return [tuple(map(int,p)) for p in re.findall(r'\{(\d+),(\d+),(\d+),(\d+),',lines)]

def elevation(bank,u,v,distance,occupied,smooth):
    # Broad silhouettes, then level foundations and continuous sloping
    # approaches. A sand lip hugs water at every join in the mesh.
    y=1.32+.28*np.sin(.17*u-.23*v)+.27*np.cos(.27*u+.18*v)
    hills={
        1:[(74,31,12,19,4.5),(105,44,15,12,3.6),(82,106,12,18,4.1),
           (41,124,11,15,5.8),(71,113,12,11,2.2),(70,176,8,6,2.5),
           (130,37,24,12,3.1),(166,41,16,8,2.4)],
        2:[(94,65,18,10,6.4),(114,73,10,16,3.1),(131,65,13,14,5.4),
           (76,92,16,11,4.8),(112,113,10,14,4.5),(82,138,14,14,4.9)],
        3:[(131,16,10,9,3.6),(86,29,19,14,4.5),(73,52,12,13,1.8),
           (116,88,16,13,4.7),(139,112,12,25,3.6),(114,192,13,11,3.5)],
        4:[(121,79,18,11,2.1),(141,105,9,12,4.4),(104,112,14,9,3.4)],
        5:[(107,95,9,12,1.1),(125,105,9,8,.65)],
        6:[(40,89,13,9,1.9),(96,83,8,5,1.7),(134,10,12,16,2.4),
           (105,121,12,17,2.6),(144,145,11,26,4.1),(139,184,12,21,6.2),
           (91,189,12,16,1.8)],
        7:[(96,29,19,10,5.1),(119,33,24,9,3.6),(85,108,12,10,4.8),
           (89,120,10,13,3.5),(126,112,14,12,4.9),(124,146,11,13,3.1),
           (78,156,17,11,1.6)],
        8:[(48,42,12,13,1.5),(172,25,17,9,2.4),(45,175,15,11,1.4)],
        9:[(34,40,22,21,5.5),(66,49,18,10,3.8),(41,77,19,24,3.4),
           (64,160,24,15,2.7),(141,117,13,19,2.4),(174,115,16,14,4.3),
           (166,149,16,13,2.8)]
    }
    for x,z,w,h,a in hills[bank]:y+=a*np.exp(-((u-x)/w)**2-((v-z)/h)**2)
    if bank in (5,8):y=.12*y
    y=np.minimum(y,.33*distance)+.13
    if bank==1:
        from .shore_ridges import grades
        grades(y,u,v,distance,smooth)
    elif bank==7:
        # The return trek above Mandarin starts at the short climb just
        # west of the tower. Keep the south foot and the town at grade.
        shoulder=smooth((84-u)/6)*smooth((v-111)/12)*smooth((136-v)/2)
        y+=shoulder*2.55
    for x,z,w,h in footprints(bank):
        edge=np.maximum(np.maximum(x-u,u-x-w),np.maximum(z-v,v-z-h))
        level=min(y[round((z+h)*.5),round((x+w/2)*.5)],y[round((z+h+1)/2),round((x+w/2)*.5)]+.35)
        weight=smooth((5-edge)/3.7)
        y=y*(1-weight)+np.maximum(.23,level)*weight
    # Ocean-only sectors can all share the same elevation page.
    y=np.where(occupied>0,y,.13)
    if bank==7:
        # Keep both pools flat. One row of the two-unit mesh carries the
        # full drop, matching the water sheet and ride in camp_water.inc.
        rim=smooth((u-96)/4)*smooth((120-u)/6)*smooth((v-22)/8)
        lift=10.5*np.clip((42-v)/2,0,1)
        rim*=smooth((46-v)/2)
        y=y*(1-rim)+(.125+lift)*rim
        y=np.where((u>=104)&(u<=112)&(v>=32)&(v<44),lift-.08,y)
    if bank in (3,4):
        # Mikan and the Thicket use different local grids. Use the same
        # gentle rise, including the vertices on both sides of the bend.
        dx,dz=(u-162,v-8) if bank==3 else (u-114,v-136)
        foot=1.625-.043*dz+.14*np.sin(.33*dx-.14*dz)
        w=smooth((14-abs(dx))*.25)*smooth((12-abs(dz))*.25)
        y=y*(1-w)+foot*w
    if bank==8:
        # Crystal B1F has two four-unit-wide cascades and a matching
        # upper pool. All shared vertices, the water and the mount use
        # the same shelf height. The z=28..36 grade spans both blocks.
        # Flat quarried beds at the gates and in the vault reuse
        # identical ground pages, keeping the bank below 24 KiB.
        y=np.where(((v>78)&(v<138))|((v>=138)&(u>120)),.328125,y)
        y+=np.where(u>=136,6.5*np.clip((36-v)/8,0,1),0)
    return y

def inks(bank):
    """Return 255 source-space colors, grouped by the same remap ranges."""
    if bank==2:
        return (
            ([(21,60,61),(28,101,82),(59,155,75),(135,197,87),(216,228,126)],64),
            ([(16,65,58),(27,106,74),(64,150,84),(130,202,105)],32),
            ([(95,57,47),(172,121,72),(217,173,109),(244,228,168)],48),
            ([(155,99,58),(251,196,119),(253,222,151)],48),
            ([(69,53,48),(115,77,58),(189,128,70),(236,200,107)],32),
            ([(17,119,121),(113,204,175),(232,252,222)],31))
    if bank==5:
        from cavern import inks as cave_inks
        return cave_inks()
    if bank==8:
        return (
            ([(28,26,52),(77,55,79),(146,88,88),(202,139,112),(244,202,162)],64),
            ([(28,26,52),(77,55,79),(146,88,88),(100,144,178),(139,231,246)],32),
            ([(67,46,67),(164,102,75),(241,180,109),(255,222,141)],48),
            ([(21,34,67),(37,93,132),(118,186,206),(190,235,245)],48),
            ([(14,18,40),(52,39,69),(99,74,94),(143,121,142)],32),
            ([(32,110,164),(90,221,225),(224,252,248)],31))
    if bank in (3,4,6,7):
        return (
            ([(38,79,64),(51,131,74),(117,176,73),(164,204,96),(211,227,131)],64),
            ([(23,77,69),(47,123,82),(82,154,73),(140,191,113)],32),
            ([(103,67,62),(180,118,80),(227,177,115),(246,220,154),(255,242,196)],48),
            ([(156,84,65),(228,157,95),(243,192,125),(252,219,156),(253,235,185)],48),
            ([(64,51,54),(112,89,77),(183,130,92),(242,216,161)],32),
            ([(46,151,137),(144,214,182),(252,249,196)],31))
    return None

def stone_joints(x,z,h,warp):
    """Weathered layers of stone. Sample in three dimensions to wrap
    cracks and sunlit edges around the bends of a steep cliff."""
    u=x*.39+.085*warp+.074*np.sin(h*2.7+z)
    v=z*.39+.057*np.sin(x*1.9+h)+.082*warp
    w=h*.78+x*.071-z*.047+.116*warp+.056*np.sin(z*2.2+x*.76)
    p,q,r=(np.floor(a).astype(np.int16) for a in (u,v,w))
    closest=np.full_like(u,12.)
    second=closest.copy()
    shoulder=np.zeros_like(u)
    offsets=np.random.default_rng(193).uniform(.12,.88,(4096,3)).astype('f')
    for i in range(-1,2):
        for j in range(-1,2):
            for k in range(-1,2):
                key=((p+i)*2917+(q+j)*593+(r+k)*137)&4095
                a,b,c=offsets[key].T
                e=u-(p+i)-a; f=v-(q+j)-b; g=w-(r+k)-c
                d=e*e+f*f+g*g
                shoulder=np.where(d<closest,g-.31*e-.27*f,shoulder)
                second=np.minimum(second,np.maximum(d,closest))
                closest=np.minimum(closest,d)
    gap=np.sqrt(second)-np.sqrt(closest)
    rim=np.clip(1.-gap*5.4,0,1)
    return (.123*shoulder-.103*closest-.25*rim**3+
            .128*rim*np.clip(shoulder*3+.5,0,1))


def finish(bank,board,terrain,blocks,x,z,field,members,ripple,cloud,noise,shade,lawn,meadow,trail,beach,soil,froth,heights,patches,objects):
    grain=np.frombuffer((ROOT/'art/shore_tiles.i8').read_bytes(),np.uint8).reshape(-1,32,32)
    def tile(k,u,v):
        a=grain[k].astype(np.float32)
        return (a[v.astype(np.int32)%32,u.astype(np.int32)%32]-a.mean())/3.
    if bank not in (0,1,6,7,9):
        strip=field(members('r'))
        brisk=.36+.115*cloud+.12*noise-.30*shade
        veins=.26*tile(6,x*9,z*10)+.11*tile(8,z*7,x*6)
        board[:]=np.where(strip+ripple>.41,soil(brisk+veins),board)
    if bank==5:
        from cavern import paint
        paint(board,x,z,cloud,noise,shade,field(members('#')),
              field(np.isin(blocks,[2,0x15,0x50]).astype(np.float32)),
              field(members('=')),tile,lawn,meadow,trail,beach,soil)
    if bank==8:
        # The source has rose-coloured beds of slate, with the treasure
        # vault itself carved from blue crystal. Give the mineral clusters
        # a pool of reflected light using the original metatile footprint.
        gravel=.135*tile(6,x*8,z*10)+.087*tile(8,z*6,x*6)
        face=field(members('#'))
        band=np.sin(.84*x+.60*z+.67*cloud+.31*np.cos(1.4*x))
        quartz=(np.abs(band)<.044)&(cloud>.07)
        s=.46*x-.24*z+.17*band
        t=.18*x+.53*z+.11*np.sin(1.1*x+cloud)
        # Fissures in the quartzite and small highlights on their edges.
        seam=np.minimum(np.abs(s-np.rint(s)),np.abs(t-np.rint(t)))
        seam=np.clip(1.-seam*19.,0.,1.)*np.clip(.68+cloud,0.,1.)
        floor=.51+.058*cloud+.041*band+gravel+.052*noise-.195*shade+.116*quartz
        floor-=.16*seam+.123*face
        # Darker bands of quartz on the two east-facing ledge squares.
        floor-=field(members('>'))*(.232+.078*np.sin(x*8+.7*band))
        glow=np.zeros_like(x)
        lode=np.isin(blocks,[0x11,0x12,0x15,0x1e,0x47,0x54])
        for j,i in zip(*np.where(lode[::4,::4])):
            # Restrict each light pool to a small patch of the floor.
            u=i*4+(1 if blocks[j*4,i*4] in (0x11,0x15) else 2)
            v=j*4+2
            area=np.s_[max(0,15*v-93):15*v+94,max(0,15*u-93):15*u+94]
            d=(x[area]-u)**2+(z[area]-v)**2
            glow[area]=np.maximum(glow[area],np.exp(-.118*d))
        vault=(x>150)&(z>140)
        # Both stone ramps begin with the same slate values. Blend out
        # the mineral cast in the local grain instead of ringing the lode.
        stone=np.where(glow>.126+.241*noise,
                       meadow(.94*floor+.561*glow),lawn(floor))
        # The pit rim and the gallery are cut from the same sheet of ice.
        # Shade only the lower floor at its junction with the exposed rock.
        depth=np.minimum(np.minimum(x-170,182-x),np.minimum(z-168,180-z))
        inside=depth>=0
        shade_pit=np.where(inside,.048+.27*np.clip(1-depth/1.67,0,1)**2,0)
        ice=.536+.055*cloud+.065*band+gravel+.054*noise+.078*quartz-.105*seam
        stone=np.where(vault,beach(ice+.083*glow-shade_pit),stone)
        board[:]=np.where(board!=0,stone,0)
        # The waterfall collision blocks carry water instead of a floor.
        falls=(z>27.92)&(z<36.08)&((abs(x-174)<2.014)|(abs(x-190)<2.014))
        board[falls]=0
    if bank in (6,7):
        # Footpaths in the orange islands. The town plaza uses split brick,
        # while the fishing quay gets curved plank grain and dark seams.
        path=field(members('='))+.21*ripple
        u=x*.75;v=z*.96
        brick=np.mod(np.floor(v),2)
        joint=(v%1<.068)|((u+.5*brick)%1<.044)
        paint=.65-.39*shade+.064*cloud+.054*noise-joint*.15+.11*tile(0,x*7,z*9)
        street=(path>.46)&(board!=0)
        port=(x>90)&(x<112)&(z>37)&(z<57) if bank==7 else False
        boards=.52+.055*np.cos(41*np.floor(z/.51))+.045*np.sin(x*17+.6*np.sin(2*z))
        boards+=.056*noise+.086*tile(1,x*7,z*8)-.23*((z%.51)<.065)
        board[:]=np.where(street,np.where(port,soil(boards),trail(paint)),board)
    if bank==9:
        # Kinnow assigns the same collision to turf (04/05), the
        # sandy walk in from the sea (08/0a/0b) and tidal rock.
        # Keep the two sides of the island distinct and carry a
        # narrow pale path inland to the ranger's cottage.
        reserve=(x>=124)&(z>=99)
        sands=field(np.isin(blocks,[0x08,0x09,0x0a,0x0b,0x85,0xbb,0xc6,
                                    *range(0x9e,0xac)]).astype(np.float32))
        glade=field(members('=.g'))+.95*ripple
        canopy=field(np.isin(blocks,[0xf5,0xbb,0xd1]).astype(np.float32))
        walk=(board!=0)&(board<225)&(field(members('=.g#rHu'))>.4)
        lawn_light=.713-.51*shade+.068*cloud+.043*noise+.074*tile(3,x*7,z*7)
        dune=.67+.047*tile(0,x*10,z*9)+.037*noise+.071*cloud-.43*shade
        edge=sands+1.77*ripple+.104*cloud-.27*canopy
        green=np.where(edge>.35,lawn(lawn_light+.128),lawn(lawn_light))
        board[:]=np.where(walk,np.where(edge>.48,beach(dune),green),board)
        # A few fallen petals at the edges of the glades. Three
        # rose shades share the existing 256-entry ground palette.
        board[(board>=142)&(board<=144)]=141
        patch=(np.sin(x*1.85+z*.36)+np.sin(z*1.38-x*.77)+.31*cloud)
        petals=np.sin(x*13.3+z*16.5)+np.sin(z*15.2-x*7.4)+noise*.55
        petal=reserve&walk&(edge<.6)&(patch>.64)&(petals>1.69)&(glade>.59)
        board[petal]=np.where(petals[petal]>1.98,144,np.where(noise[petal]>.15,143,142))
    if bank in (0,1,6,7,9):
        from .relief import cove_rock, shore_rock
        # Every projected band follows the actual diagonal of a terrain
        # triangle. Use the same four heights as Orange's contact point.
        corners=np.stack((heights[:-1,:-1],heights[:-1,1:],
                          heights[1:,:-1],heights[1:,1:]),axis=-1).astype('f')
        for (i,j),changed in patches.items():
            for k,value in changed.items():corners[j//2,i//2,k]=value

        def rock_face(bounds,mask,doors=(),island=False):
            left,north,right,south=bounds
            section=np.s_[north*15:south*15,left*15:right*15]
            u,v=x[section],z[section]
            i=(u*.5).astype(int);j=(v*.5).astype(int)
            a=u*.5-i;b=v*.5-j
            A,B,C,D=np.moveaxis(corners[j,i],-1,0)
            t=A*(1-np.maximum(a,b))+D*np.minimum(a,b)
            t+=C*np.maximum(b-a,0)+B*np.maximum(a-b,0)
            rise=np.where(a>b,np.hypot(D-B,B-A),np.hypot(D-C,C-A))
            hi=np.where(a>b,np.maximum(B,np.maximum(A,D)),np.maximum(C,np.maximum(A,D)))
            slope=rise>.88
            light=cloud[section];mist=ripple[section]
            # Warm exposed limestone, dark eroded cracks and small ledges.
            # Break the sediment lines across a long face instead of
            # repeating a separate patch of grain for each movement square.
            h=t*.72+.076*v-.039*u+.105*light+.042*np.sin(2.4*u+v)
            grit=.064*tile(6,u*7,h*13)+.049*tile(8,h*10,v*6)+.039*noise[section]
            cleft=.501+.109*light+grit+.074*np.cos(6.28*h)+.05*np.sin(.91*h)
            f=h%1
            cleft-=.13*(f<.071)+.074*(f>.938)
            cleft+=.11*((f<.14)&(f>.071))
            # Slope lighting is carried mainly by the RSP. This narrower
            # contrast range leaves the shade side legible on the RDP.
            cleft+=.043*np.clip(rise,0,3)
            q=board[section]
            ridge=mask[j,i]
            exposed=ridge&(q!=0)
            if island:
                # A single bank square can have one flat and one steep
                # triangle. Only colour the exposed portion of that face.
                exposed&=slope
                height=hi-t+mist+.064*light
                cleft=.77*cleft+.17
                cleft[exposed]+=stone_joints(u[exposed],v[exposed],t[exposed],light[exposed])
                cleft-=.15*(height<.26)+.185*np.clip(.61-t,0,.61)
                turf=exposed&(height<.114)
                q[turf]=meadow(.52+grit+.073*light)[turf]
                exposed&=~turf
            else:
                # Ease the talus into the ground. Coverage at each knot
                # comes from the four neighbouring squares, so a high
                # shoulder and a level corner needn't share an outline.
                pad=np.pad(mask.astype('f'),1)
                knots=.25*(pad[1:,1:]+pad[1:,:-1]+pad[:-1,1:]+pad[:-1,:-1])
                cover=((1-b)*(knots[j,i]*(1-a)+knots[j,i+1]*a)+
                       b*(knots[j+1,i]*(1-a)+knots[j+1,i+1]*a))
                exposed=(cover+mist+.087*light>.675)&(q!=0)
                exposed|=slope&ridge&(q!=0)
                # Leave a worn path between the foot of the cliff and
                # the door. The southern Sunburst passage opens on grass.
                for cx,cz in doors:
                    dx=u-cx
                    mouth=(np.hypot(dx*.86,(v-cz)*.86)<4.49+.39*light+mist)&~slope&(q!=0)
                    exposed&=~mouth
                    shade_lip=np.clip((cz+1.5-v)*.57,0,1)
                    dust=np.clip(.72-.106*np.abs(dx)+.18*light+.12*mist,0,1)
                    if cz==191:
                        ledge=lawn(.53+.17*dust+grit-.24*shade_lip)
                    else:
                        ledge=beach(.56+.15*dust+grit-.28*shade_lip)
                    q[mouth]=ledge[mouth]
                # Extend the bedding planes around the rim onto the
                # footpath. The worn stone is paler and less fissured.
                trail_top=(objects[j*2,i*2]==ord('r'))&ridge&~slope
                if bank==7:
                    trail_top&=(u<85)&(v>110)
                exposed|=trail_top&(q!=0)
                cleft=.71*cleft+.24+.041*np.sin(.73*t+light)
                cleft[exposed]+=stone_joints(u[exposed],v[exposed],t[exposed],light[exposed])
                cleft[trail_top]=.71*cleft[trail_top]+.31
                if bank==6:
                    moss=t+.61*light+.18*mist-.39*rise
                    turf=exposed&~trail_top&((moss>8.35)|((moss>4.24)&(rise<1.29+.61*light)))
                else:
                    # Steep and flat triangles often meet in a single
                    # square. Use a continuous height/noise field here
                    # so the diagonal never becomes a bright grass wedge.
                    frost=t+1.12*light+.36*mist+.28*np.sin(.57*u-.62*v)
                    line=12.55 if bank==9 else 11.55 if bank==7 else 7.55
                    turf=exposed&(frost>line)
                    if bank==1 and left>140:
                        turf[:]=False
                    if bank==7:
                        turf&=~((u<85)&(v>110)&(v<137))
                    cleft+=.047*np.sin(u*1.15+v*.76+t*.6)
                    cleft-=.045*np.clip(1.2-t,0,1.2)
                q[turf]=meadow(.56+grit+.11*light)[turf]
                exposed&=~turf
            q[exposed]=soil(cleft)[exposed]

        if bank==0:
            from .relief import valencia_rock
            mask=valencia_rock(objects,blocks)
            rock_face((64,125,112,175),mask)
            rock_face((132,160,192,186),mask)
            rock_face((176,124,196,140),mask)
            return
        if bank==1:
            from .shore_ridges import stone_mask
            mask=stone_mask(objects)
            rock_face((74,6,114,117),mask)
            rock_face((146,34,185,78),mask)
        elif bank==9:
            rock_face((16,24,79,91),cove_rock(blocks)[::2,::2],[(49,79)])
            # The orchard's east and south hops are breaks in the same
            # escarpment. Give them the same stone under the grassy lip.
            rim=np.isin(terrain[::2,::2],list(b'#<>v'))
            rock_face((122,98,208,176),rim,island=True)
        else:
            mask=shore_rock(bank,objects,blocks)
            if bank==6:
                rock_face((74,110,99,131),mask)
                rock_face((120,162,158,214),mask,[(133,175),(141,191)])
            else:
                from .relief import millsweet_rock
                rock_face((62,90,140,155),mask)
                rock_face((78,22,130,45),millsweet_rock(objects,blocks))
    if bank in (6,7):
        # The neighboring bank already fills the far side of this
        # path. Do not paint either edge as a beach.
        u=x if bank==6 else x+32
        v=z-8 if bank==6 else z-172
        joins=((v>=0)&(v<3)) if bank==6 else ((v<0)&(v>-3))
        seam=joins&(u>128)&(u<148)
        # Both pages include a bilinear gutter. Remove the old foam
        # from that gutter and align the joints on a shared grid.
        join=(u>128)&(u<148)&(np.abs(v)<.24)
        cut=(v<-.05) if bank==6 else (v>.05)
        board[join&cut]=0
        seam|=join&~cut
        rows=(v+.5)*.95
        joint=(rows%1<.06)|((u*.75+.5*(np.floor(rows)%2))%1<.043)
        amt=.66-.39*shade+.061*cloud+.041*noise-joint*.15+.11*tile(0,x*7,z*9)
        amt=np.where(join,.66+.028*np.sin(u*13.3)-joint*.15,amt)
        trail_edge=abs(u-134)+.98*ripple<2
        green=.59-.43*shade+.05*cloud+.061*noise+.1*tile(3,x*7,z*8)
        board[:]=np.where(seam,np.where(trail_edge,trail(amt),lawn(green)),board)
    if bank in (3,4):
        # Mikan's tiled avenues and the timber walkway through the springs.
        built=field(np.isin(blocks,[0xcf,0xcd,0xcb,0xc6]).astype(np.float32))
        path=field(members('='))+.28*ripple
        water=field(members('hp'))
        lane=(path>.47)&(built>.4)
        u=x*.68;v=z*.73
        joint=(v%1<.052)|((u+.5*(np.floor(v)%2))%1<.038)
        variation=.032*np.sin(307*np.floor(v)+1.8*np.floor(u+.5*(np.floor(v)%2)))
        paint=.728-.41*shade+.046*cloud+variation+.058*noise-joint*.137
        paint+=.078*tile(0,x*7,z*8)
        board[:]=np.where(lane,trail(paint),board)
        pier=(path>.43)&(x>123.6)&(x<128.4)&(z>27)&(z<44) if bank==3 else False
        boards=.61+.047*np.cos(41*np.floor(z/.57))+.057*np.sin(x*21+.6*np.sin(2*z))
        boards+=.066*noise+.061*tile(1,x*7,z*8)-.26*((z%.57)<.078)
        board[:]=np.where(pier,soil(boards),board)
        board[:]=np.where((water>.23)&(water<.58)&~lane,froth(1.22-1.77*water+noise*.21),board)
        if bank==4:
            carpet=(field(members('g'))>.46)&(board!=0)
            board[:]=np.where(carpet,meadow(.53+.173*tile(3,x*9,z*7)+.1*noise-.45*shade),board)
        # Sand softens into grass at the mouth of the path. Sample the
        # same grain and leaf shadows in both maps' overlapping rows.
        cx,cz=(162,8) if bank==3 else (114,136)
        q=(np.abs(x-cx)<12)&(np.abs(z-cz)<8)&(board!=0)
        du,dv=x[q]-cx,z[q]-cz
        grainy=tile(3,(du+12)*8,(dv+8)*9)
        light=np.sin(du*2+dv*.61)*np.cos(du*.7-dv*1.3)
        side=np.minimum(np.maximum(abs(du)-2,dv-4),np.maximum(du-2,abs(dv-2)-2))
        dirt=np.maximum(side,-dv-2+.44*np.sin(du*1.48))
        edge=dirt+.10*grainy+.11*light
        turf=lawn(.47+.08*grainy+.069*light-.20*np.clip(side,0,1))
        track=trail(.56+.09*grainy+.072*light-.14*np.clip(1+edge,0,1))
        # Blend the shared bend back into the ordinary paved path.
        blend=np.clip(np.minimum(12-abs(du),8-abs(dv))*.36,0,1)
        paint=np.where(edge<0,track,turf)
        board[q]=np.where(grainy*.24+.48<blend,paint,board[q])
    if 1<=bank<=4:
        from town_art import yards
        yards(bank,board,terrain,blocks,x,z)
    if bank in (1,7):
        from .shore_ridges import footholds
        footholds(board,x,z,noise,soil,*( (157,51) if bank==1 else (77,135) ))
    # Reduce near-invisible noise inside woods to keep the cartridge small.
    board[:]=np.where((shade>.70)&(board>1)&(board<96),board&0xfe,board)

def mesh(y,flags):
    """Pack the shared two-unit lattice in GroundSample order."""
    y=np.rint(y*128)/128
    dz,dx=np.gradient(y,2,2)
    light=(.56*dx-.43*dz+.73)/np.sqrt(1+dx*dx+dz*dz)
    light=np.clip(light*.54+.523,.56,1.)
    ao=np.clip((1.0-light)*24,0,11)
    relief=np.zeros((*y.shape,4),np.uint8)
    relief[:,:,0:2]=np.rint(y*128).astype('>i2').view(np.uint8).reshape(*y.shape,2)
    relief[:,:,2]=np.rint(light*255).astype(np.uint8)
    relief[:,:,3]=np.rint(ao).astype(np.uint8)|flags
    print('Terrain mesh',y.shape,'maximum elevation',y.max())
    return relief.tobytes(),y

def pages(board,palette,samples):
    """One shared image supplies the 2 KiB TMEM uploads and far pages."""
    from terrain_pages import COLS, ROWS
    assert board.shape==(ROWS*120+2,COLS*120+4) and board.dtype==np.uint8
    assert len(palette)==256
    values=[0x77fc]+[((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|1 for r,g,b in palette[1:]]
    header=np.array(values,dtype='>u2').tobytes()
    index=np.zeros((ROWS,COLS),dtype='>u2')
    sectors=[]
    lod=[]
    xs=np.rint(np.linspace(0,123,32)).astype(int)
    ys=np.rint(np.linspace(0,121,32)).astype(int)
    for j in range(ROWS):
        for i in range(COLS):
            base=board[j*120:j*120+122,i*120:i*120+124]
            if not base.any():continue
            sectors.append(b''.join(base[y:y+32,x:x+64].tobytes()
                                    for y in range(0,120,30) for x in (0,60)))
            index[j,i]=len(sectors)
            lod.append(base[np.ix_(ys,xs)].tobytes())
    header+=index.tobytes()
    header+=bytes(-len(header)%16)+samples
    header+=bytes(-len(header)%16)
    distant=b''.join(lod)
    data=b''.join(sectors)
    print(f'{len(sectors)} land sectors, {len(data)} near, {len(distant)} far, {len(header)} resident')
    return header,data,distant

def save(bank,header,raw,far,dest=ROOT/'build/survey'):
    packed=ground_pages(header)
    assert len(packed)<=24576, (bank,len(packed))
    dest.mkdir(parents=True,exist_ok=True)
    path=dest/f'bank{bank}'
    path.with_suffix('.raw').write_bytes(raw)
    path.with_suffix('.far').write_bytes(far)
    path.with_suffix('.meta').write_bytes(packed)
    print('District',bank,len(packed),'resident terrain bytes')
