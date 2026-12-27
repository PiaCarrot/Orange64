// Vapor is attached to the posed lips only on emission. Keep each bead
// in field space after that, even through an orbit or a turn on the ice.
// No battle RNG, saved state or particle texture bank is involved.
enum { COLD_WISPS=4 };
typedef struct {
    int role;
    float seen,x,z,next,release,pace;
    Pt start[COLD_WISPS],forward[COLD_WISPS];
    unsigned emitted;
    bool present,huddled;
} Exhale;
static Exhale breaths[ACTOR_CAPACITY];
static int breath_area=-1;

static void cold_start(int area) {
    if(area!=breath_area) {
        memset(breaths,0,sizeof(breaths));
        breath_area=area;
    }
    if(area>=0)for(unsigned i=0;i<ACTOR_CAPACITY;i++)breaths[i].present=false;
}

static __attribute__((noinline,optimize("Os"))) void cold_breath(const Character *a,const float lips[6]) {
    // Slot order can change as a bystander enters or leaves the frustum.
    // Match nearby speakers by costume and last position instead.
    Exhale *b=NULL,*free_slot=NULL;
    for(unsigned i=0;i<ACTOR_CAPACITY;i++) {
        Exhale *c=breaths+i;
        if(c->present)continue;
        if(!free_slot || c->seen<free_slot->seen)free_slot=c;
        if(c->role==a->role && c->pace && clock_s>=c->seen && clock_s-c->seen<.26f &&
           fabsf(c->x-a->x)<1.8f && fabsf(c->z-a->z)<1.8f) {b=c;break;}
    }
    if(!b) {
        b=free_slot;
        if(!b)return;
        unsigned h=seed((int)a->x+a->role,(int)a->z);
        *b=(Exhale){.role=a->role,.release=clock_s-2,.pace=a->role?2.72f+(h&7)*.094f:3.52f,
                    .next=clock_s+(a->role?.16f+((h>>4)&15)*.11f:.61f)};
    }
    bool shake=!a->role && game->idle_variant==COLD_IDLE && game->long_idle_mix>.8f &&
               game->long_idle>.26f && game->long_idle<.69f;
    if((shake && !b->huddled && clock_s-b->release>.95f) || clock_s>=b->next) {
        b->release=clock_s;b->emitted=0;
        bool moving=a->role?a->step>0:game->speed>3 || game->ice_balance>.7f;
        b->next=clock_s+(shake?2.22f:moving?1.76f:a->speaking?1.97f:b->pace);
    }
    b->seen=clock_s;b->x=a->x;b->z=a->z;b->present=true;b->huddled=shake;
    if(clock_s-b->release>1.3f)return;
    while(b->emitted<COLD_WISPS && clock_s-b->release>=b->emitted*.073f) {
        int j=b->emitted++;
        b->start[j]=P(lips[0]+origin_x,lips[1],lips[2]+origin_z);
        b->forward[j]=P(lips[3],lips[4],lips[5]);
    }
}

static __attribute__((noinline,optimize("Os"))) void cold_clouds(void) {
    bool drawing=false;
    for(unsigned i=0;i<ACTOR_CAPACITY;i++) {
        Exhale *b=breaths+i;
        if(!b->present)continue;
        float age=clock_s-b->release;
        if(age>=1.21f)continue;
        for(unsigned j=0;j<b->emitted;j++) {
            float t=(age-j*.073f)/(.97f-j*.092f);
            if(t<=0 || t>=1)continue;
            Pt v=b->forward[j],p=b->start[j];
            // A narrow jet opens, rises, curls sideways and disappears.
            // The outside wind pushes it a little further down the slope.
            float open=t*(2-t);
            float range=.038f+open*(.617f-.081f*j);
            float side=(j==1?.12f:j==2?-.095f:.008f)*open+.058f*t*wave_sin(6*t+b->release);
            p.x+=v.x*range+v.z*side+open*(breath_area==NAVEL?.21f:.086f)+t*t*.11f;
            p.y+=(v.y*.52f-.29f)*range+.09f*t+.36f*t*t+(j==1?.069f:0)*open;
            p.z+=v.z*range-v.x*side+.08f*t*t;
            float depth=ct*((eye_x-p.x)*sn+(eye_z-p.z)*cs)+st*(eye_y-p.y);
            if(depth<1 || depth>19)continue;
            float density=ease(t,0,.141f)*(1-ease(t,.22f,1))*(1-ease(depth,11,19));
            // Looking into a plume, the four beads overlap the mouth and
            // each other. Thin them out a little for those views.
            density*=1-.47f*ease(v.x*sn+v.z*cs,.62f,.98f);
            int alpha=(int)((178-15*j)*density);
            if(alpha<6)continue;
            if(!drawing) {
                submit();
                rdpq_mode_push();
                rdpq_mode_tlut(TLUT_NONE);
                rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
                rdpq_mode_zbuf(true,false);
                weather_texture(true);
                rdpq_mode_combiner(RDPQ_COMBINER1((0,0,0,SHADE),(TEX0,0,SHADE,0)));
                drawing=true;
            }
            float w=.056f+open*(.341f-.031f*j),h=w*(j==2?.98f:.78f);
            float u=h*sn*st,d=h*cs*st;
            Pt top=P(p.x-u,p.y+h*ct,p.z-d),bot=P(p.x+u,p.y-h*ct,p.z+d);
            weather_quad(top,bot,w*cs,-w*sn,48,80,63,103,0xffffff,0xd0ebff,alpha);
        }
    }
    if(drawing){submit();rdpq_mode_pop();}
}
