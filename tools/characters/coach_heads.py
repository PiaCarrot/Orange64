"""Small modular trainer heads for later islands.

Match each face mesh to its expression bank. The donated hair can change
independently, so borrowing a bob never forces glasses onto a new wearer.
"""
from functools import lru_cache

from .cast import light, channels, clamp
from .coach_body import BONE, spectacles, cap
from .coach_distance import sideline_mesh
from .coach_parts import donor, fringe, lock, locks, put_face
from .coach_wardrobe import KITS
from formats.mesh_io import mesh_batches

# Donor head, donor hair, scale relative to that donor's chin. Use the
# game's trainer identifiers here so a role's silhouette is unambiguous.
HEADS = {
    2:(4,'Blue',.960), 3:(2,'AceM',.964), 4:(10,'Green',.971),
    5:(2,'Brock',.970), 6:(3,3,.988), 7:(6,None,1.025),
    8:(6,'AceF',.974), 9:(4,'James',.955), 11:(4,'Clerk',.973),
    12:(1,'Red',.978), 14:(6,'Green',.972), 20:(4,'Clerk',.922),
    23:(1,'Blue',.986), 26:(6,'AceF',.964), 30:(8,'James',1.),
    31:(4,'Red',.944), 33:(10,'Counter',.972), 34:(10,'Erika',.965),
    42:(8,'James',.978), 43:(4,'Green',.960), 45:(2,'Surge',1.),
    46:(7,None,.999), 48:(2,'Brock',1.), 51:(8,'AceM',.968), 52:(4,'Counter',.970),
    55:(6,'Counter',.964), 56:(6,None,.998), 57:(6,'Erika',.957),
    58:(1,'Red',.984), 66:(6,'Picnicker',.961), 73:(4,'Brock',.963),
    74:(8,'AceM',.972), 75:(6,'AceF',.984), 77:(2,'Clerk',.960),
    81:(7,None,1.020), 82:(3,'Picnicker',.997), 83:(4,'Blue',.966),
    84:(1,'Red',.970), 85:(3,3,.982), 86:(4,'Red',.965),
    87:(6,None,1.042), 88:(8,'Blue',.994), 89:(3,3,.987),
    90:(4,'James',.940), 91:(1,'Red',.975), 93:(1,'Red',.975),
    95:(8,'Clerk',.975), 96:(3,3,.982), 97:(4,'Red',.986),
    98:(10,'Green',.969), 99:(4,'Red',.967), 100:(6,'Erika',.967),
    102:(6,'Green',.968), 103:(2,'Red',.960), 104:(10,'Green',.971)
}
# Shared portrait classes deliberately use the same kit object.
SOURCES={KITS[key]:source for key,source in HEADS.items()}


@lru_cache(maxsize=None)
def hair_piece(name):
    tris=[tri for tri in donor(name,True)[0][0] if all(v[3]==5 for v in tri)]
    if len(tris)>135:
        tris=mesh_batches(sideline_mesh({0:tris},goal=124))[0]
    samples=sorted(max(channels(v[4])) for t in tris for v in t)
    return tris,max(1,samples[len(samples)//2])


def waves(m,k,source,hat):
    tris,base=hair_piece(source)
    m.joint=5
    for tri in tris:
        out=[]
        for x,y,z,_,col,*_ in tri:
            x,y,z=x/2048,y/2048,z/2048
            if source in ('Clerk','AceM','Brock','Surge','Counter','James'):
                x*=1.085
                z*=1.112
            if source=='Blue':y=1.412+.92*(y-1.412)
            if hat:
                # Pull only the crown under a hat. A constant scale on
                # the whole mesh would put the fringe inside the forehead.
                above=clamp((y-1.610-.111*z)/.145)
                r=(x*x+(z+.05)**2)**.5
                if r>.266:
                    f=1.-(1.-.266/r)*above
                    x,z=x*f,(z+.05)*f-.05
                y=min(y,1.833+.111*z)
            value=clamp(max(channels(col))/base,.52,1.40)
            out.append(m.point((x,y,z),light(k.hair,value)))
        m.triangle(*out)
    if source=='Red':
        m.turn([(0,1.502,-.116,.219,.197,k.hair),
                (0,1.716,-.041,.269,.254,k.hair),
                (0,1.827,-.049,.217,.204,k.hair)],9,True)
    if k.head=='tails':
        for side in (-1,1):
            m.round(side*.234,1.812,-.159,.084,.081,.075,k.trim,5)
            m.turn([(side*.219,1.817,-.159,.060,.065,k.hair),
                    (side*.363,1.741,-.182,.116,.120,light(k.hair,1.14)),
                    (side*.382,1.572,-.231,.105,.119,k.hair),
                    (side*.413,1.410,-.216,0,0,k.hair)],6)
    if 'geeta' in k.details:
        for side in (-1,1):
            lock(m,(side*.26,1.83,-.118),(side*.21,1.39,-.168),
                 (side*.29,1.13,-.181),(side*.52,.77,-.135),light(k.hair,1.25))


def headdress(m,k,shape):
    m.joint=5
    d=k.details
    ink=0xe6b452 if shape=='straw' else BONE if 'kukui' in d else k.cloth
    if shape in ('sunhat','straw','brim'):
        r={'sunhat':.494,'straw':.458,'brim':.377}[shape]
        rings=m.turn([(0,1.702,-.045,.277,.280,light(ink,.68)),
                      (0,1.674,-.048,r,r*.942,light(ink,.73)),
                      (0,1.702,-.048,r,r*.942,ink),
                      (0,1.753,-.050,.306,.304,ink),
                      (0,1.833,-.050,.301,.301,k.trim),
                      (0,1.963,-.054,.245,.241,ink),
                      (0,2.002,-.062,.147,.149,light(ink,1.09))],11,tilt=.178)
        cap(m,rings[-1])
        return
    if shape in ('swim','beanie') or 'ears' in d:
        m.turn([(0,1.660,-.048,.301,.286,light(k.trim,.71)),
                (0,1.753,-.041,.316,.315,ink),
                (0,1.901,-.058,.283,.275,light(ink,1.06)),
                (0,2.014,-.062,.179,.184,ink),
                (0,2.050,-.068,.066,.065,ink)],9,True,tilt=.184)
        if 'ears' in d:
            for side in (-1,1):m.round(side*.244,1.951,-.099,.130,.141,.108,ink,5)
        return
    # A forward-sloping peak with a real underside, sharing a curved
    # outline with the lower part of the crown.
    if k.coat=='rocket':ink=0x38343d
    visor=k.trim if 'kukui' in d else light(ink,.82)
    m.turn([(0,1.679,-.044,.306,.301,light(ink,.76)),
            (0,1.846,-.052,.300,.294,ink),
            (0,1.983,-.052,.210,.198,light(ink,1.18)),
            (0,2.013,-.057,.112,.119,ink)],10,True,tilt=.146)
    m.turn([(0,1.676,.204,.253,.201,light(visor,.55)),
            (0,1.708,.190,.261,.212,visor)],10,True,tilt=-.172)
    if k.coat!='rocket':
        m.patch([(-.081,1.772,.267),(.081,1.772,.267),(.075,1.873,.253),
                 (-.075,1.873,.253)],BONE)
        m.patch([(-.061,1.825,.273),(.061,1.825,.273),(0,1.780,.278)],k.trim)


def head(m,k):
    face,source,scale=SOURCES[k]
    ink=k.hair
    d=k.details
    hat=next((h for h in ('straw','sunhat','brim','beanie','swim','cap') if h in d),
             'cap' if k.head in ('cap','capf') or 'ears' in d else '')
    put_face(m,face if source else 'Gamer',tone=(0xffffff,0xffedd9,0xbc8d78)[k.skin],far=True)
    m.joint=5
    if source:waves(m,k,source,hat)
    else:
        if 'beard' in d:
            locks(m,'Gamer',ink,145,lambda x,y,z:(x,y,z))
        # The donor has an entire skull. Keep the exposed rear on a
        # plain patch of skin when borrowing a different face projection.
        m.faces[1]=[tuple(v if v[2]>=0 else v[:5]+(31*32,4*32) for v in tri)
                    for tri in m.faces[1]]
        fringe(m,ink,1.)
    if hat:headdress(m,k,hat)
    if 'band' in d:
        m.turn([(0,1.682,-.051,.310,.326,light(k.trim,.78)),
                (0,1.768,-.053,.312,.330,k.trim)],11,tilt=.146)
    if 'glasses' in d or 'shades' in d or 'mask' in d:
        y=1.560 if not source else 1.536 if face in (2,6) else 1.575 if face==10 else 1.557
        tint=0x2e3658 if 'shades' in d else 0x483960 if 'mask' in d else None
        spectacles(m,y,.096,.265 if face==2 or not source else .240,0x28213a,tint)
    if 'kukui' in d or source and 'beard' in d:
        width=.072 if 'kukui' in d else .128
        m.patch([(-width,1.416,.204),(width,1.416,.204),(0,1.298,.156)],ink)
    # Adult proportions vary slightly. Scale all clipped and attached
    # head pieces together so ear and cap edges stay sealed.
    for i in (0,1):
        m.faces[i]=[tuple((round(x*scale),round(2770+(y-2770)*scale),round(z*scale),*v)
                          for x,y,z,*v in tri) for tri in m.faces[i]]
    return face
