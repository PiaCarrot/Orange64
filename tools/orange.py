"""Build Orange directly on the preserved Elaine field rig.

The three silhouettes use the same 22 joint IDs as every other islander.
Coordinates are Y up, +Z forward and +X the character's left. Read only
from art/elaine and write only the active playable hero under art/.
"""
from math import pi, tau, sin, cos

from characters.cast import ART, Model, light, clamp
from formats.mesh_io import mesh_batches
from rig import JOINT, weighted
from characters.orange_pages import ELAINE as BASE, atlas
from characters.bandana import BANDANA

FACE, WRAP, HAIR, POLO, KHAKI, BAG, SHOE=2,4,5,6,7,8,9
HEAD=JOINT['Head']
TAIL=JOINT['Ponytail']
DARK=0x36332e

class Orange(Model):
    def __init__(self,level):
        super().__init__()
        self.faces=[[] for i in range(SHOE+1)]
        self.level=level
        self.close=level==2
        self.far=level==0

    def detail(self,far,field,close):
        return (far,field,close)[self.level]

    def vertex(self,xyz,j,base=0xffffff,u=.5,v=.5):
        self.joint=j
        return self.point(xyz,base,clamp(u)*63,clamp(v)*31)

    def cylinder(self,rows,n,mat,power=1.,phase=0.,shine=.1,sole=False):
        """Lit strips with a split at the UV seam down the back."""
        self.material=mat
        last=None
        for j,x,y,z,rx,rz,tilt,shade,t in rows:
            ring=[]
            for i in range(n+1):
                u=i/n
                a=tau*(u-.5)+phase
                s,c=sin(a),cos(a)
                k,l=(abs(v)**power*(1 if v>=0 else -1) for v in (s,c))
                rgb=light(shade,1-shine*(.68+.69*s-.37*c))
                ring.append(self.vertex((x+rx*k,y+tilt*c,z+rz*l),j,rgb,u,t))
            if last:self.join(last,ring,False)
            elif sole:
                # Reuse the exact foot-joint rim and the dark rubber row
                # of the shoe page. The last vertex duplicates the heel
                # seam. Wind the underside down, with no extra centre fan.
                tread=[v[:4]+(0x908a91 if i in (0,n//2) else 0x665f6c,)+v[5:]
                       for i,v in enumerate(ring[:-1])]
                for i in range(1,n-1):
                    self.triangle(tread[0],tread[i+1],tread[i])
            last=ring

    def base_mesh(self,source):
        # Carry over the face, corrected shoulder and elbow contours, hands,
        # legs, shorts, bangs and sneaker contact points from Elaine. Preserve
        # the joint code on each vertex, including the blend at the shorts.
        for group,triangles in source.items():
            if group not in (0,2,4,6,8,11):continue
            for tri in triangles:
                j=tri[0][3]&31
                if group==6 and j!=HEAD:continue
                if group==0 and all(10<=(v[3]&31)<16 and v[1]/2048>1.14 for v in tri):
                    continue
                if group==0 and all(v[1]/2048<.198 for v in tri): continue
                self.material={0:0,2:FACE,4:FACE,6:HAIR,8:KHAKI,11:FACE}[group]
                points=[]
                for ix,iy,iz,joint,col,us,vs in tri:
                    x,y,z=ix/2048,iy/2048,iz/2048
                    role=joint&31
                    side=1 if x>=0 else -1
                    u,v=us/(32*63),vs/(32*31)
                    if self.material==0:
                        # Keep the same gentle face/arm shading in warm light.
                        val=clamp((col>>16)/251)
                        col=light(0xffdfb7,.42+.58*val)
                        if role in (10,13) and y>1.14:
                            # The donor's bare shoulders used to extend up
                            # through the cap when the clavicle rolled. Tuck
                            # the last skin ring just inside the rigid cuff.
                            x=side*.243+(x-side*.204)*.64
                            y=1.115
                            z=-.021+(z+.026)*.64
                        if role in (4,5):
                            x*=.86
                            z=z*.85+.024
                            y-=clamp((1.41-y)/.105)*.079
                    elif self.material==FACE:
                        # Use a single portrait even on the close mesh to
                        # avoid a blink or a mouth change when zooming.
                        u=.5+x/.60693
                        v=1-(y-1.356)/.4481
                        col=light(0xffffff,.967+.033*(col>>16)/255)
                    elif self.material==HAIR:
                        # Bring the two long locks up to the ears. Keep the
                        # diagonal fringe at the forehead and add a small
                        # outward turn on Orange's left.
                        if y<1.654 and abs(x)>.158:
                            y+=(1.654-y)*(.84 if z>.002 else .28)
                            if x<0 and z>.04:x*=.91
                        if z>.086 and y>1.648:
                            lift=clamp((y-1.648)*10)
                            x+=.025*clamp(x*6)*lift
                            y+=.023*lift
                        val=.80+.20*(col>>16)/255
                        col=light(0xffffff,val)
                        u=.5+x/.75
                        v=(1.938-y)/.57
                    elif self.material==KHAKI:
                        # A straight, longer hem and pockets below the belt.
                        drop=clamp((.82-y)/.167)
                        x*=1-.068*drop
                        if abs(x)>.107:
                            x+=side*.016*drop**3
                        y-=.078*drop
                        u=.5+x/.545
                        v=(.872-y)/.299
                        col=light(0xffffff,.44+.56*(col>>16)/255)
                    points.append(self.vertex((x,y,z),joint,col,u,v))
                self.triangle(*points)

    def bandana(self):
        # The front sits above the bangs and the rear gathers at the nape.
        rows=BANDANA
        self.cylinder([rows[i] for i in self.detail((0,2,3,5),(0,1,2,3,5),(0,1,2,3,4,5))],
                      self.detail(8,12,14),WRAP,shine=.164)
        # The knot sits on the head's center line, above the hair tie.
        # The ends fan out from that same point. Their ridges are three
        # dimensional so both folds remain visible in profile.
        self.material=0
        self.joint=HEAD
        self.round(0,1.765,-.394,.093,.087,.089,0xdf4817,self.detail(4,5,7))
        def leaf(root,wide,tip,d):
            x,y,z=wide
            a=(x+d[0],y+d[1],z+d[2])
            b=(x-d[0],y-d[1],z-d[2])
            ridge=(x+.001,y+.024,z-.037)
            self.patch([root,a,ridge],0xff822d)
            self.patch([root,ridge,b],0xcd4016)
            self.patch([a,tip,ridge],0xff9b44)
            self.patch([ridge,tip,b],0xf66220)
            if self.close:
                self.patch([root,b,tip],0xc64014)
                self.patch([root,tip,a],0xf3702b)
        leaf((-.018,1.766,-.419),(-.123,1.812,-.538),(-.239,1.784,-.666),(.017,.081,.009))
        leaf((.017,1.78,-.411),(.108,1.863,-.464),(.176,1.991,-.49),(-.055,.032,-.058))

    def ponytail(self):
        # A low, long ponytail with a curved, tapered tip. Rotation about
        # the tie comes from the existing secondary motion on the head.
        rings=[
            (TAIL,0,1.701,-.335,.073,.057,0,0xb7afa6,0.),
            (TAIL,0,1.59,-.404,.144,.111,.024,0xffffff,.186),
            (TAIL,-.018,1.466,-.431,.170,.135,.014,0xffffff,.385),
            (TAIL, .007,1.284,-.408,.148,.103,.018,0xfff9ea,.62),
            (TAIL, .044,1.151,-.379,.092,.068,.018,0xeee5d8,.819),
            (TAIL, .081,1.064,-.412,.042,.046,.017,0xe6dfdc,.939),
            (TAIL, .121,1.056,-.473,0,0,0,0xe6dfdc,1.)]
        subset=self.detail((0,2,3,6),(0,1,2,3,4,6),(0,1,2,3,4,5,6))
        self.cylinder([rings[i] for i in subset],self.detail(5,7,10),HAIR,shine=.21)
        self.material=0
        self.joint=HEAD
        # Sculpt two angular wisps above the brow. Front lighting gives
        # a short highlight along the swept edge rather than an outline.
        def fringe(start,a,r,b,tip):
            self.patch([start,a,r],0x47433e)
            self.patch([start,r,b],0x373533)
            self.patch([a,tip,r],0x373432)
            self.patch([r,tip,b],0x262529)
        fringe((.082,1.894,.253),(-.036,1.79,.264),(.035,1.774,.289),
               (.106,1.799,.249),(-.022,1.683,.253))
        fringe((.138,1.874,.203),(.178,1.828,.208),(.285,1.788,.167),
               (.322,1.82,.063),(.293,1.624,.11))
        if not self.far:
            self.joint=TAIL
            self.patch([(-.12,1.50,-.463),(-.094,1.28,-.462),(-.012,1.094,-.433)],0x2a292a)
            self.patch([(.030,1.327,-.462),(.14,1.309,-.435),(.175,1.121,-.469)],0x383634)
            self.patch([(.030,1.327,-.462),(.175,1.121,-.469),(.058,1.153,-.405)],0x2d2a29)

    def polo(self):
        # Fitted to the rib, waist and shoulder centers of the base.
        # The dark crossbody strap is continuous over the shoulder.
        rows=[
            (1,0,.865,0,.206,.148,0,0xf6c19c,1),
            (weighted(1,2,.53),0,.909,0,.211,.154,0,0xfff7e4,.874),
            (2,0,.974,0,.166,.121,0,0xffd8b3,.751),
            # Keep the back seam at the base rig's depth. Ease the polo
            # forward under the collar without spreading the shoulders.
            (weighted(2,3,.46),0,1.066,.006,.190,.150,.008,0xffebcc,.571),
            (weighted(2,3,.87),0,1.139,.019,.211,.172,.001,0xfffae2,.40),
            (3,0,1.195,.012,.209,.167,.002,0xfffff8,.287),
            (3,0,1.264,-.016,.184,.120,.002,0xfffdeb,.135),
            (3,0,1.309,-.023,.073,.073,0,0xffffee,0)]
        sub=self.detail((0,2,4,6,7),(0,2,3,4,6,7),(0,1,2,3,4,5,6,7))
        self.cylinder([rows[i] for i in sub],self.detail(6,8,12),POLO,.89,shine=.14)
        self.material=0
        self.joint=3
        # Stand collar, the inner placket, then the two folded points.
        self.patch([(-.059,1.155,.193),(.061,1.155,.193),(.051,1.239,.167),
                    (-.056,1.239,.167)],0x983b16)
        self.patch([(-.045,1.174,.194),(.046,1.174,.194),(.041,1.235,.172),
                    (-.045,1.235,.172)],0xec601c)
        self.patch([(-.071,1.311,.071),(0,1.202,.191),(.071,1.311,.071)],0xffdab0)
        for side in (-1,1):
            p=(side*.081,1.329,.014)
            q=(side*.012,1.209,.194)
            a=(side*.151,1.215,.146)
            b=(side*.153,1.288,.061)
            c=(side*.079,1.251,.151)
            self.patch([p,b,a,c],0xff9138 if side<0 else 0xff8429)
            self.patch([p,c,q],0xffae53 if side<0 else 0xff9b3a)
            self.patch([a,c,q,(side*.074,1.226,.172)],0xa53716)
            self.patch([p,(side*.081,1.323,-.088),b],0xcc511b)
        for side in (-1,1):
            arm=13 if side>0 else 10
            collar=8+(side>0)
            # Keep the cuff on the arm. Wrap the cap over the shoulder,
            # then end inside the chest even when the clavicle lifts.
            sleeve=[
              (arm,.243,1.076,-.021,.077,.082,0x962d12),
              (arm,.246,1.100,-.021,.084,.088,0xf76924),
              (arm,.243,1.134,-.020,.089,.090,0xff8733),
              (arm,.239,1.146,-.020,.085,.086,0xc34419),
              (weighted(arm,collar,.25),.216,1.219,-.022,.094,.104,0xf87324),
              (weighted(collar,3,.32),.146,1.233,-.017,.041,.099,0xff8831),
              (weighted(collar,3,.95),.090,1.261,-.013,0,0,0xff942d)]
            sub=self.detail((0,4,6),(0,2,4,6),(0,1,2,3,4,5,6))
            last=None
            sides=self.detail(4,5,6)
            for i in sub:
                joint,x,y,z,r,d,c=sleeve[i]
                self.joint=joint
                if not i:
                    # The inscribed cuff radius must clear the elbow side
                    # of the arm even at the two lower levels of detail.
                    r=self.detail(.098,.089,.084)
                    d=max(r,d)
                if i in (4,5):
                    # Turn the two rings toward the side of the torso.
                    # A horizontal cap folds flat in the high V pose.
                    rise=.047 if i==4 else .080
                    ring=[]
                    for k in range(sides):
                        u,v=sin(k*tau/sides),cos(k*tau/sides)
                        xyz=side*x+r*u,y+rise*u*side-.036*d*v,z+d*v
                        ring.append(self.point(xyz,light(c,.89+.11*v-.145*u+.065*side*u)))
                else:
                    ring=self.loop(side*x,y,z,r*.96,d,c,sides,tilt=-.036)
                if not i:
                    center=self.point((side*x,y+.012,z),0x77290f)
                    for k in range(sides):
                        self.triangle(center,ring[k],ring[k-1])
                if last:self.join(last,ring)
                last=ring
            self.joint=arm+1
            # A charcoal terry band on each wrist.
            self.turn([(side*.286,.858,.045,.059,.062,0x272522),
                       (side*.282,.929,.017,.069,.072,0x555045)],
                      self.detail(4,5,6),tilt=.35)

    def equipment(self):
        # Sling bag hanging just behind the left hip, leaving the front of
        # the leg free. Partly follow the waist to avoid cutting the shorts.
        self.material=BAG
        rows=[(.666,.231,-.137,.078,.058,.98),(.71,.247,-.128,.11,.079,.819),
              (.885,.239,-.100,.097,.077,.19),(.931,.202,-.079,.074,.052,.02)]
        last=None
        count=self.detail(4,5,7)
        for k in self.detail((0,2,3),(0,1,2,3),(0,1,2,3)):
            y,x,z,w,d,t=rows[k]
            j=weighted(1,7,.28+.047*k)
            ring=[]
            for i in range(count):
                a=tau*i/count+pi/4
                u,v=sin(a),cos(a)
                u,v=(abs(q)**.61*(1 if q>0 else -1) for q in (u,v))
                ring.append(self.vertex((x+w*u*.81-d*v*.58,y+.014*u,z+d*v*.81+w*u*.58),
                                        j,light(0xffffff,.87-.17*u+.062*v),.5+.48*u,t))
            if last:self.join(last,ring)
            if k in (0,3):
                for i in range(1,count-1):self.triangle(ring[0],ring[i],ring[i+1])
            last=ring
        self.material=0
        self.joint=weighted(1,7,.48)
        self.patch([(.119,.945,.107),(.169,.963,.042),(.254,.876,-.057),(.233,.852,-.020)],DARK)
        self.patch([(.109,.972,-.108),(.175,.946,-.071),(.262,.885,-.12),(.171,.879,-.157)],DARK)
        for side in (-1,1):
            shin=17 if side<0 else 20
            foot=shin+1
            x=side*.103
            # Keep the contact points of the original rig but replace the
            # open sandals with solid high tops. Separate the sock from
            # the boot so the cuff can bend at the ankle.
            boot=[(foot,x,.002,.050,.094,.166,0,0xf6e1ce,1),
                  (foot,x,.041,.050,.102,.174,.004,0xffffff,.797),
                  (foot,x,.105,.044,.101,.169,-.025,0xffffff,.612),
                  (foot,x,.150,.004,.093,.139,-.025,0xfffdf1,.33),
                  (foot,x,.172,-.019,.080,.103,.019,0xffffff,.022)]
            seq=self.detail((0,1,4),(0,1,2,4),(0,1,2,3,4))
            n=self.detail(5,6,8)
            self.cylinder([boot[i] for i in seq],n,SHOE,.81,shine=.148,sole=True)
            self.material=0
            self.joint=foot
            low=self.loop(x,.138,-.026,.075,.091,0xe4d4c7,n)
            self.joint=shin
            high=self.loop(x,.243,-.037,.074,.089,0xfff9eb,n)
            self.join(low,high)

def build(level):
    name=('hero_far.mesh','hero.mesh','hero_close.mesh')[level]
    m=Orange(level)
    m.base_mesh(mesh_batches((BASE/name).read_bytes()))
    m.bandana()
    m.ponytail()
    m.polo()
    m.equipment()
    sizes=list(map(len,m.faces))
    data=m.compile()
    print(name,sum(sizes),'triangles,',len(data),'bytes, materials',sizes)
    return name,data

def main():
    models=[build(level) for level in range(3)]
    pages=atlas()
    assert len(pages)==9*4096
    for name,data in models:
        (ART/name).write_bytes(data)
    (ART/'hero.rgba16').write_bytes(pages)

if __name__=='__main__':
    main()
