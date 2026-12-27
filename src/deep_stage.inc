// Only the exposed faces of coral shelves get built. Bands of basalt
// turn dark closer to the sand, with a faceted overhang at the top.
static void deep_face(Pt a,Pt b,Pt c,Pt d,Color top,Color foot) {
    if(count>BATCH-4)submit();
    uv_point(b,992,8,top);uv_point(c,992,992,foot);
    uv_point(a,8,8,top);uv_point(d,8,992,foot);
}
static void deep_banks(const Mount *m) {
    int area=m->place;
    bool cave=area==CRYSTAL_B2F;
    float x0=origin_x-m->x,z0=origin_z-m->z;
    float tx=eye_x-x0,tz=eye_z-z0;
    int cx=(int)floorf(tx*.25f),cz=(int)floorf(tz*.25f);
    light_texture(true);
    light_ink(light.stone,light.ambient);
    rdpq_mode_filter(FILTER_BILINEAR);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    atlas_upload(BASALT,NULL);
    for(int j=cz-8;j<=cz+8;j++)for(int i=cx-8;i<=cx+8;i++) {
        float x=x0+i*4+2,z=z0+j*4+2;
        int a=i+deep_cx(area),b=j+deep_cz(area);
        if(!deep_wall(dive_cell(area,a,b)) || !air_visible(x,-7,z,8.65f,31))continue;
        for(int k=0;k<8;k+=2) {
            float u=dx[k],v=dz[k];
            float fx=x+2*u,fz=z+2*v;
            if((eye_x-fx)*u+(eye_z-fz)*v<=0)continue;
            if(deep_wall(dive_cell(area,a+(int)u,b+(int)v)))continue;
            unsigned n=seed(a*13+k,b+93);
            // Keep the outer edges of each four-unit span welded.
            // Stagger a pair of recessed ledges inside the collision
            // plane and turn the middle ridge toward the light.
            float shift=reef_shift(n);
            float left=fx+2*v,near=fz-2*u,right=fx-2*v,far=fz+2*u;
            float upper=reef_ledge(n,false),lower=reef_ledge(n,true);
            const Color chalk=cave?0x9eaafd:0xe0efc7;
            const Color slate=cave?0x7284c8:0x85a8aa;
            Color face=shade(slate,196+((n>>12)&59));
            float inset=.42f+.06f*((n>>21)&15);
            Pt l=P(left,.35f,near),r=P(right,.35f,far),mid=P(fx,.35f,fz);
            Color hi=chalk;
            for(int s=0;s<6;s++) {
                float sy=(float[]){-3.19f,-5.52f,-7.69f,-9.37f,-11.17f,-17.f}[s];
                float my=(float[]){upper+.23f,upper,upper-1.72f,lower+.33f,lower,-17.f}[s];
                float t=(float[]){-inset,.42f,.28f,-inset*.78f,.43f,-.21f}[s];
                float off=shift*(s>2?-1:1);
                Pt ll=P(left,sy,near),rr=P(right,sy,far);
                Pt mm=P(fx+u*t+v*off,my,fz+v*t-u*off);
                Color lo=(Color[]){face,chalk,shade(face,184),shade(face,165),shade(chalk,202),0x122c4b}[s];
                deep_face(l,mid,mm,ll,hi,lo);
                deep_face(mid,r,rr,mm,shade(hi,208),shade(lo,213));
                mid=mm;l=ll;r=rr;hi=lo;
            }
        }
    }
    travel_solid();
}
static void deep_gate(const Mount *m) {
    if(!deep_tunnel(m->place))return;
    Opening p=deep_pass(m->place);
    bool cave=m->place==CRYSTAL_B2F;
    float x=origin_x+p.x-m->x,z=origin_z+p.z-m->z;
    float sign=cave?-1:1;
    // Approaching a passage shows its arch. Once through it the camera
    // can trail behind the portal for a few steps. Never seal the lens.
    if((eye_z-z)*sign<.8f || !air_visible(x,-7,z,7,29))return;
    // Arched stone doorway with light sparkling along the lip.
    Pt mouth=P(x,-8,z-1.58f*sign);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        Pt a=P(x+1.65f*dx[i],-8+5.24f*dz[i],z-.88f*sign);
        Pt b=P(x+1.65f*dx[j],-8+5.24f*dz[j],z-.88f*sign);
        Pt c=P(x+2.13f*dx[j],-8+6.38f*dz[j],z-.36f*sign);
        Pt d=P(x+2.13f*dx[i],-8+6.38f*dz[i],z-.36f*sign);
        tri(a,b,mouth,0x061e3c);
        gradient(a,b,c,d,(i&1)?0x4eaccd:0x7ad4d8,0x102c61);
    }
    for(int i=0;i<9;i++) {
        float h=weather_phase(m->clock*.23f+i*.26f);
        float w=(i&1?1:-1)*(1.19f+.14f*wave_sin(m->clock*3+i));
        crystal_flash(x+w,-11.9f+h*7.64f,z,.105f*(1-h));
    }
    submit();
}

static void deep_objects(const Mount *m) {
    if(deep_tunnel(m->place))return;
    travel_solid();
    for(int i=0;i<DIVE_SITES;i++) {
        bool strike=m->dive_action==DIVE_STRIKE && m->dive_target==i+1;
        if(!strike && !deep_active(m,i))continue;
        const DiveSite *site=dive_sites+i;
        Opening p=deep_site(i);
        float x=origin_x+p.x-m->x,z=origin_z+p.z-m->z;
        float y=reef_bottom(p.x,p.z);
        if(!air_visible(x,y+1,z,2.9f,27))continue;
        float flicker=wave_sin(4.32f*m->clock+2.1f*i);
        if(site->hidden) {
            if(flicker>.14f || m->dive_target==i+1)
                crystal_flash(x,y+1.42f,z,.18f+.078f*flicker);
        } else if(site->item) {
            disc(x,y+.03f,z,.56f,.47f,0x205e79);
            pickup_model(x,y+.69f+.08f*flicker,z,1.82f,site->item);
            if(flicker>.7f)crystal_flash(x+.26f,y+1.21f,z,.59f*(flicker-.7f));
        } else if(strike && m->dive_time<=.55f) {
            float t=1-m->dive_time/.55f;
            for(int n=0;n<8;n++) {
                float d=.43f+t*(1.56f+.31f*(n%3));
                float h=.53f*(1-t)+(6.7f+.82f*(n%4))*t*(1-t);
                float r=.24f*(1-t);
                gem(x+d*dx[n],y+h,z+d*dz[n],r,1.66f*r,r,n&1?0xdbb68b:0xb78356);
            }
        } else {
            cracked_rock(x,y+.11f,z);
            float glow=.11f+.05f*flicker;
            crystal_flash(x+.12f,y+1.1f,z,glow);
        }
    }
    submit();
}

// Orient a school along the largest clear axis within its own patch.
// Species move independently of the camera rather than orbiting Orange.
static void deep_school(const Mount *m) {
    int u=(int)floorf(m->x/16),v=(int)floorf(m->z/16);
    for(int b=v-2;b<=v+2;b++)for(int a=u-2;a<=u+2;a++) {
        unsigned n=seed(a+209,b+497);
        float x=16*a+6,z=16*b+6;
        if(!air_visible(origin_x+x-m->x,-8,origin_z+z-m->z,7,25))continue;
        if(!deep_clear(m->place,x,z,1.56f))continue;
        bool along=(n&1)!=0;
        float w=along?1:0,d=along?0:1;
        float t=m->clock*.47f+.214f*((n>>8)&31);
        float path=4.2f*wave_sin(t);
        for(int j=0;j<4;j++) {
            float lead=path+.8f*(j-1.5f);
            float side=.52f*wave_sin(t*2+j*2)+.38f*(j&1);
            float px=x+lead*w+side*d,pz=z+lead*d-side*w;
            if(!deep_clear(m->place,px,pz,.86f))continue;
            float h=-6.27f-.52f*(n%8)+.54f*wave_sin(t+j*.43f);
            float rx=px-m->x,rz=pz-m->z;
            float avoid=1-(rx*rx+rz*rz+(m->y-h)*(m->y-h))*.061f;
            float turn=atan2f(4.2f*cosf(t),1.02f*cosf(t*2+j*2));
            float yaw=(along?turn:1.5708f+turn)+.13f*wave_sin(t*3.7f+j);
            monster_draw(1,rx,h-1.6f*fmaxf(0,avoid),rz,yaw,.69f-.054f*j,m->clock);
        }
    }
}
