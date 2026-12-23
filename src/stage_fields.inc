// Short attacks and field changes. The sustained battle state is drawn
// separately by arena_conditions. This pass follows the original IW clock,
// tests the actors' depth, and borrows the wind pass's shaded vertex setup.
static bool field_move(unsigned move) {
    switch(move) {
        case BD_GRASSY_TERRAIN:case BD_ELECTRIC_TERRAIN:
        case BD_MISTY_TERRAIN:case BD_PSYCHIC_TERRAIN:
        case BD_TRICK_ROOM:case BD_GRAVITY:case BD_MIST:case BD_HAZE:
        case BD_AROMATHERAPY:case BD_MAKE_IT_RAIN:
        case BD_MUD_SPORT:case BD_WATER_SPORT:return true;
        default:return false;
    }
}

// One end of the segment can be farther away than the other. Keep the
// width perpendicular to its projection as the lens travels around it.
static void field_line(Pt a,Pt b,float w,Color edge,Color center,int alpha) {
    float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
    float right=st*(sn*x+cs*z)-ct*y,up=cs*x-sn*z;
    float k=w/sqrtf(.00001f+right*right+up*up);
    right*=k;up*=k;
    if(count>BATCH-4)submit();
    int n=count;
    air_vert(facing_point(a,-right,-up,0),edge,alpha);
    air_vert(facing_point(b,-right,-up,0),edge,alpha);
    air_vert(facing_point(b,right,up,0),center,alpha);
    air_vert(facing_point(a,right,up,0),center,alpha);
    face(n,n+1,n+2);face(n,n+2,n+3);
}

// Two 12-sided paths share vertices along their seams. The leading rim
// is slightly higher so it stays visible at the low battle camera angle.
static void field_ripple(Pt p,float r,float w,Color lo,Color hi,int alpha) {
    if(r<.05f || alpha<5)return;
    if(count>BATCH-26)submit();
    float x=1,z=0;
    for(int j=0;j<=12;j++) {
        int n=count;
        air_vert(P(p.x+x*r,p.y,p.z+z*r),lo,alpha>>4);
        air_vert(P(p.x+x*(r+w),p.y+w*.29f,p.z+z*(r+w)),hi,alpha);
        if(j) {face(n-2,n-1,n);face(n,n-1,n+1);}
        float u=x*.8660254f-z*.5f;
        z=x*.5f+z*.8660254f;x=u;
    }
}

// Haze rolls outward over the whole field. Mist climbs only the user's
// side. Misty Terrain stays low, tinted by the incoming terrain colour.
static void field_fog(Pt p,float r,float height,float t,float fade,unsigned move) {
    bool pink=move==BD_MISTY_TERRAIN,dark=move==BD_HAZE;
    Color base=pink?0xfc82c6:dark?0x594675:0x78baff;
    Color light=pink?0xffd0ed:dark?0x776995:0xe3ffff;
    for(int j=0;j<3;j++) {
        if(count>BATCH-33)submit();
        float u=unit_cycle(t*(pink?1.24f:1.69f)+j/3.f);
        float power=fade*u*(1-u);
        float spin=t*(dark?-4.7f:5.2f)+2.094395f*j;
        float width=r*(.78f+u*(dark?.93f:.53f));
        float y=p.y+.05f+height*u*(pink?.35f:dark?.57f:.88f);
        for(int i=0;i<=10;i++) {
            float v=i*.1f,a=spin+v*4.7f;
            float x=p.x+width*cosf(a),z=p.z+width*sinf(a);
            float rise=y+height*(.076f*sinf(a*2)+.13f*v);
            float w=(.16f+.23f*height)*(pink?.83f:1.f);
            int alpha=(int)(v*(1-v)*power*(dark?2380:2580));
            int n=count;
            air_vert(P(x,rise-w,z),base,0);
            air_vert(P(x,rise,z),light,alpha);
            air_vert(P(x,rise+w,z),base,0);
            if(i)for(int k=n;k<n+2;k++) {
                face(k-3,k-2,k);face(k,k-2,k+1);
            }
        }
    }
}

// Rotate two linked, nested cubes in opposite directions. Their corners
// trade places as the room turns inside out. Recasting reverses the motion.
static void field_room(Pt p,float r,float t,float fade) {
    float turn=ease(t,.21f,.80f);
    Pt prev[8];
    for(int pass=0;pass<2;pass++) {
        float a=(pass?-1:1)*(.22f+turn*1.5707963f);
        float size=r*(.31f+.63f*(pass?turn:1-turn))*fade;
        float x=cosf(a)*size,z=sinf(a)*size;
        Pt box[8];
        for(int j=0;j<8;j++) {
            float u=dx[(j&3)*2],v=dz[(j&3)*2];
            Pt pt=P(p.x+x*u-z*v,p.y+(j<4?-.7f:.7f)*size,p.z+x*v+z*u);
            box[j]=pt;
            if(pass && !(j&1))
                field_line(prev[j],pt,.012f*r,0xb85eff,0xffc7ef,(int)(127*fade));
        }
        for(int j=0;j<8;j++) {
            Color glow=pass?0xecacff:0x93f8ff;
            field_line(box[j],box[(j&4)|((j+1)&3)],r*.022f,0x802be9,glow,(int)(220*fade));
            if(j<4)field_line(box[j],box[j+4],r*.016f,0xbf3feb,glow,(int)(187*fade));
            if(!pass)prev[j]=box[j];
        }
        glint(box[(pass?2:6)],r*.109f*fade,.23f,0xffe3ff);
    }
}

// A raised, spinning octagonal coin. Draw the bevel before the face and
// choose the visible side from the eye direction. There is no texture page.
static void field_coin(Pt p,float r,float a) {
    if(r<.017f)return;
    float x=cosf(a),z=sinf(a);
    float facing=ct*(sn*z+cs*x)*.94f+st*.34f;
    float rim=(facing>0?.119f:-.119f)*r;
    Pt front=P(p.x+rim*z,p.y+rim*.34f,p.z+rim*x);
    if(count>BATCH-25)submit();
    int n=count;
    vertex(front,0xffca26);
    for(int j=0;j<8;j++) {
        float u=r*dx[j],v=r*dz[j];
        float ox=x*u-.34f*z*v,oy=.94f*v,oz=-z*u-.34f*x*v;
        Color shine=j>0 && j<4?0xfffad1:j>4?0xe47a0a:0xffca32;
        vertex(P(front.x+ox,front.y+oy,front.z+oz),shine);
        vertex(P(p.x+ox-rim*z,p.y+oy-.34f*rim,p.z+oz-rim*x),j>4?0x813408:0xde740a);
    }
    for(int j=0;j<8;j++) {
        int i=n+1+j*2,k=n+1+((j+1)&7)*2;
        face(i,i+1,k);face(k,i+1,k+1);
    }
    for(int j=0;j<8;j++)face(n,n+1+j*2,n+1+((j+1)&7)*2);
    if(fabsf(facing)>.34f) {
        // The diamond-shaped stamp rotates with the metal face.
        int start=count;
        for(int j=0;j<4;j++) {
            float u=r*dx[2*j]*.42f,v=r*dz[2*j]*.59f;
            Pt edge=P(front.x+x*u-.34f*z*v,front.y+.94f*v,front.z-z*u-.34f*x*v);
            vertex(edge,j<2?0xc76a06:0xfffc95);
            vertex(line_point(front,edge,.51f),0xa6530e);
        }
        for(int j=0;j<4;j++) {
            int i=start+2*j,k=start+2*((j+1)&3);
            face(i,i+1,k);face(k,i+1,k+1);
        }
    }
    if(fabsf(facing)>.84f)glint(P(front.x,front.y+r*.82f,front.z),r*.53f,.21f,0xffef89);
}

static void field_rain(Pt src,Pt foot,float r,float height,float t,float hit,int slot) {
    // The IW cue opens with five charge sparks, then throws coins and
    // lets the second shower fall onto each opponent. Match the last
    // impacts to the original animation's damage frame.
    for(int j=0;j<11;j++) {
        unsigned s=seed(j+11,slot+39);
        float a=(s&255)*.024544f;
        float start=.147f+.037f*j;
        float end=hit+.16f*(j*.1f-.63f);
        if(t<=start || t>=end+.15f)continue;
        float arc=(t-start)/(end-start);
        float u=fminf(1,arc);
        float bounce=fmaxf(0,(t-end)/.15f);
        float rad=r*(.41f+(s>>8&15)*.047f+.43f*bounce);
        Pt goal=P(foot.x+cosf(a)*rad,foot.y+.12f,foot.z+sinf(a)*rad);
        Pt at;
        if(j<5) {
            at=line_point(src,goal,u);
            at.y+=u*(1-u)*(height+3.15f+.32f*j);
        } else {
            at=goal;
            at.y+=(1-u*u)*(height+1.56f);
            at.x+=cosf(a)*(1-u)*r*.62f;
        }
        at.y+=bounce*(1-bounce)*1.31f;
        float size=.173f*r*ease(u,0,.12f)*(1-bounce*bounce);
        field_coin(at,size,a+u*11.3f+bounce*5);
    }
}

static void field_scene(const Duel *d,const float x[4],const float y[4],const float z[4],
                        const float h[4],const DuelSize dims[4]) {
    const MoveFx *f=&d->fx;
    unsigned move=f->move;
    int a=f->actor;
    if(a>=4 || !field_move(move) || f->charge || f->seconds<=0)return;
    float t=duel_fx_time(d)/f->seconds;
    if(!(t>0 && t<1))return;
    float fade=ease(t,0,.15f)*(1-ease(t,.78f,1));
    float hit=fminf(.84f,fmaxf(.713f,f->strike/f->seconds));
    bool sea=d->battle.surfing || d->battle.fishing || d->battle.environment==BENV_WATER;
    float floor=sea?REEF_Y+.093f:.047f;
    Pt src=P(origin_x+x[a],y[a]+h[a]*.56f,origin_z+z[a]);
    air_begin();
    if(move==BD_MAKE_IT_RAIN && t<.235f) {
        float q=ease(t,0,.23f);
        for(int j=0;j<5;j++) {
            float v=6.28f*q+1.256637f*j;
            float r=(1-q)*1.16f;
            Pt p=facing_point(src,cosf(v)*r,sinf(v)*r,h[a]*.48f);
            glint(p,.20f*fade,.29f,0xffcf29);
        }
    }
    for(int i=0;i<(d->battle.doubles?4:2);i++) {
        if(h[i]<.02f)continue;
        bool ally=(i&1)==(a&1);
        if((move==BD_MIST || move==BD_AROMATHERAPY) && !ally)continue;
        if(move==BD_MAKE_IT_RAIN && ally)continue;
        float r=fminf(1.42f,fmaxf(.89f,.47f+dims[i].shadow*h[i]));
        float height=fminf(2.42f,fmaxf(1.01f,h[i]));
        Pt p=P(origin_x+x[i],floor,origin_z+z[i]);
        float phase=t*5.7f+i*1.38f;
        if(move==BD_MAKE_IT_RAIN) {
            field_rain(src,p,r,height,t,hit,i);
        } else if(move==BD_TRICK_ROOM) {
            p.y+=height*.55f;
            field_room(p,r*1.26f,d->battle.trick_room?1-t:t,fade);
        } else if(move==BD_MIST || move==BD_MISTY_TERRAIN || move==BD_HAZE) {
            field_fog(p,r,height,t,fade,move);
            if(move==BD_MISTY_TERRAIN)
                field_ripple(p,r*(.31f+t),.36f,0xf378c4,0xffdceb,(int)(188*fade));
        } else if(move==BD_GRAVITY || move==BD_PSYCHIC_TERRAIN) {
            bool down=move==BD_GRAVITY;
            for(int j=0;j<3;j++) {
                float u=unit_cycle(t*(down?1.47f:1.17f)+j/3.f);
                Pt q=p;
                q.y+=down?height*(1-u*u):.14f*u;
                int strength=(int)(fade*980*u*(1-u));
                field_ripple(q,r*(down?1.29f-.40f*u:.27f+u*1.24f),down?.35f:.26f,
                             down?0x2b1144:0xbc25ec,down?0xb05cff:0xffc8ff,strength);
            }
            for(int j=0;j<6;j++) {
                float v=phase+j*1.0472f,u=unit_cycle(t*1.67f+j*.38197f);
                Pt q=P(p.x+r*cosf(v),p.y+height*(down?1-u:.66f*u),p.z+r*sinf(v));
                if(down) {
                    field_line(q,P(q.x,q.y+.39f*height,q.z),.052f,0x46229d,0xe39cff,
                               (int)(957*u*(1-u)*fade));
                    air_fleck(q,fade*.43f*u*(1-u),1.57f,0x541682,false);
                } else air_fleck(q,fade*.61f*u*(1-u),v,0xf287ff,false);
            }
        } else if(move==BD_ELECTRIC_TERRAIN) {
            field_ripple(p,r*(.37f+.84f*t),.24f,0xff8c12,0xffed42,(int)(194*fade));
            for(int j=0;j<6;j++) {
                Pt end=p;
                float v=phase*.26f+j*1.0472f;
                for(int k=0;k<5;k++) {
                    float u=r*(.22f+.32f*k);
                    unsigned bits=seed(i*43+j,k+11*(int)(t*14));
                    float b=v+((int)(bits&31)-16)*.017f;
                    Pt q=P(p.x+u*cosf(b),p.y+.013f*(bits>>5&15),p.z+u*sinf(b));
                    field_line(end,q,.041f,0xff9211,0xffffa3,(int)(fade*(244-15*k)));
                    end=q;
                }
                if(!(j&1))glint(end,.107f*fade,.23f,0xffdd12);
            }
        } else if(move==BD_GRASSY_TERRAIN || move==BD_AROMATHERAPY) {
            bool floral=move==BD_AROMATHERAPY;
            field_ripple(p,r*(.37f+.84f*t),.37f,0x087949,floral?0xffcced:0xf3ff67,(int)(231*fade));
            for(int j=0;j<14;j++) {
                float v=phase+j*2.39996f,u=unit_cycle(t*(floral?1.54f:1.15f)+j*.38197f);
                float radius=r*(.61f+.78f*u);
                Pt q=P(p.x+radius*cosf(v),p.y+height*(floral?1.09f:.58f)*u,p.z+radius*sinf(v));
                float w=1.02f*u*(1-u)*fade;
                if(floral && !(j%3))glint(q,w,.44f,j&1?0xff8fbc:0xfffb73);
                else air_fleck(q,w,v*1.75f,j&1?0xcaf739:0x13934b,true);
            }
        } else {
            bool mud=move==BD_MUD_SPORT;
            Color core=mud?0xd69555:0x8eeaff,edge=mud?0x7c411f:0x218de4;
            for(int j=0;j<9;j++) {
                float u=unit_cycle(t*1.62f+j*.382f),v=phase*.33f+j*2.40f;
                Pt end=P(p.x+r*cosf(v),p.y+.015f,p.z+r*sinf(v));
                Pt q=line_point(src,end,u);
                q.y+=5.56f*u*(1-u);
                air_fleck(q,fade*(.10f+u*.118f),u*11+j,edge,false);
                if(u>.73f)field_ripple(end,(u-.73f)*1.55f,.144f,edge,core,(int)(210*fade));
            }
        }
    }
    submit();
    rdpq_mode_pop();
}
