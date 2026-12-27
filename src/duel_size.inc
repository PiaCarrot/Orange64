// The actors use one physical scale on both teams. A meter is 1.4 stage
// units, with a little help below starter size for the 320x240 picture.
// Above two meters the dex often measures a long, coiled or swimming
// body from end to end. Ease those lengths toward a stage-sized maximum.
typedef struct {
    uint8_t pose,top,lift,center,left,right,far_left,far_right,shadow,reach;
} Silhouette;
#include "battle_sizes.inc"

unsigned duel_stature(uint16_t id) {
    const BdSpecies *s=bd_species(id);
    if(!s)return 0;
    // The two regional/form rows below repeat their parents' measurements.
    if(id==BD_GIMMIGHOUL_ROAMING)return 1;
    if(id==BD_EXEGGUTOR_ALOLA)return 109;
    // Several Sinnoh entries have the same provisional height and weight
    // as Pikachu in both source tables. Fill just those silhouettes here.
    // The registry remains authoritative for weight-based moves and saves.
    static const uint8_t stature[BD_FROSLASS-BD_SHINX+1]={
        [BD_SHINX-BD_SHINX]=5, [BD_LUXIO-BD_SHINX]=9, [BD_LUXRAY-BD_SHINX]=14,
        [BD_CHERRIM-BD_SHINX]=5, [BD_AMBIPOM-BD_SHINX]=12, [BD_MISMAGIUS-BD_SHINX]=9,
        [BD_HONCHKROW-BD_SHINX]=9, [BD_CHINGLING-BD_SHINX]=2, [BD_MUNCHLAX-BD_SHINX]=6,
        [BD_RIOLU-BD_SHINX]=7, [BD_LUCARIO-BD_SHINX]=12, [BD_CROAGUNK-BD_SHINX]=7,
        [BD_TOXICROAK-BD_SHINX]=13, [BD_CARNIVINE-BD_SHINX]=14, [BD_LICKILICKY-BD_SHINX]=17,
        [BD_RHYPERIOR-BD_SHINX]=24, [BD_TANGROWTH-BD_SHINX]=20, [BD_ELECTIVIRE-BD_SHINX]=18,
        [BD_MAGMORTAR-BD_SHINX]=16, [BD_TOGEKISS-BD_SHINX]=15, [BD_YANMEGA-BD_SHINX]=19,
        [BD_LEAFEON-BD_SHINX]=10, [BD_GLACEON-BD_SHINX]=8, [BD_GLISCOR-BD_SHINX]=20,
        [BD_MAMOSWINE-BD_SHINX]=25, [BD_PORYGON_Z-BD_SHINX]=9, [BD_GALLADE-BD_SHINX]=16,
        [BD_DUSKNOIR-BD_SHINX]=22, [BD_FROSLASS-BD_SHINX]=13,
    };
    unsigned h=s->height;
    if(h==4 && s->weight==59) {
        if(id==BD_CHERRIM_SUNSHINE)h=5;
        else if(id>=BD_SHINX && id<=BD_FROSLASS && stature[id-BD_SHINX])h=stature[id-BD_SHINX];
    }
    return h;
}

// The battle rig can be grounded even when the species can fly. Follow
// the visible form (including Illusion) and keep the floor through ability
// changes. This is independent of battle immunities and terrain effects.
DuelFooting duel_footing(uint16_t id) {
    const BdSpecies *s=bd_species(id);
    if(!s)return DUEL_REEF;
    if(id==BD_WINGULL)return DUEL_HOVER;
    if(id==BD_ONIX_CRYSTAL || s->type[0]==BD_WATER || s->type[1]==BD_WATER)
        return DUEL_SWIM;
    if(s->ability[0]==BD_LEVITATE)return DUEL_HOVER;
    if(s->type[0]!=BD_FLYING && s->type[1]!=BD_FLYING)return DUEL_REEF;
    switch(id) {
    // These idle loops plant their feet or rest directly on the ground.
    case BD_CHARIZARD:case BD_CHARIZARD_MEGA_Y:case BD_GOLBAT:
    case BD_FARFETCH_D:case BD_DODUO:case BD_DODRIO:case BD_SCYTHER:
    case BD_ARTICUNO:case BD_MOLTRES:case BD_ZAPDOS_GALAR:
    case BD_DRAGONITE:case BD_DRAGONITE_PARTNER:case BD_DRAGONITE_MEGA:
    case BD_HOOTHOOT:case BD_NOCTOWL:case BD_TOGETIC:case BD_NATU:case BD_XATU:
    case BD_HOPPIP:case BD_SKIPLOOM:case BD_MURKROW:case BD_DELIBIRD:
    case BD_SKARMORY:case BD_SKARMORY_MEGA:case BD_LUGIA:
    case BD_SWABLU:case BD_ALTARIA:case BD_TROPIUS:case BD_HONCHKROW:case BD_CHATOT:
        return DUEL_REEF;
    default:return DUEL_HOVER;
    }
}

static float stage_height(float h) {
    // Keep actors as small as a coin visible from the far lane. Ease
    // into the ordinary metre scale by the size of a starter.
    return h<6?.23f+.108f*h:
           h<=20?.14f*h+.04f:2.84f+(h-20)*.067f/(1+.046f*(h-20));
}

static float body_scale(unsigned id,unsigned dm) {
    // Use the brass at the front of the column. The 3 m Pokédex
    // measurement runs along all six troopers. Standing on the shields
    // of the other five changes its elevation, not its diameter.
    if(id==BD_FALINKS)return 2.12f;
    float scale=stage_height(dm)*silhouettes[id].pose/96.f;
    if(id==BD_RAICHU)scale*=1.08f;
    return fminf(4.24f,scale);
}

DuelSize duel_size(uint16_t id) {
    unsigned h=duel_stature(id);
    if(!h)return (DuelSize){0};
    const Silhouette *p=&silhouettes[id];
    // Wings and tails set camera margins only. The number of vertices,
    // projected width and material budget cannot reduce the model scale.
    float scale=body_scale(id,h);
    if(id>=BD_FIRST_MEGA_POKEMON && id<=BD_VICTREEBEL_VALENCIA_MEGA) {
        uint16_t parent=bd_parent_species(id);
        unsigned before=duel_stature(parent);
        if(h>=before && parent && p->top) {
            // Flapping or hovering poses can have a higher top than
            // their measured span. Share an upright reference across
            // both models when an equally tall form switches stance.
            float high=body_scale(parent,before)*silhouettes[parent].top/p->top;
            scale=fmaxf(scale,high);
        }
    }
    // Match features shared by the two meshes in neutral poses. The
    // back flower accounts for most of Venusaur's extra height. The
    // base and Mega heads are .880 and .629 model units wide. Raichu's
    // whip tail reaches well above its ears partway through the loop.
    if(id==BD_VENUSAUR_MEGA)
        scale=body_scale(BD_VENUSAUR,duel_stature(BD_VENUSAUR))*1.43f;
    // On the crouched turtle only the cannon reaches the old brow
    // line. Split the difference between matching the skull and shell.
    if(id==BD_BLASTOISE_MEGA)
        scale=body_scale(BD_BLASTOISE,duel_stature(BD_BLASTOISE))*1.30f;
    if(id==BD_RAICHU_MEGA_X || id==BD_RAICHU_MEGA_Y)
        scale=body_scale(BD_RAICHU,duel_stature(BD_RAICHU))*(id==BD_RAICHU_MEGA_X?.90f:.86f);
    // The open chest and the carried coin have different bounds. Measure
    // the same character inside them. The two source bodies are 135 and
    // 134 mm tall. The reduced whole meshes are 273.664 and 149.350 mm.
    if(id==BD_GIMMIGHOUL_ROAMING)
        scale=body_scale(BD_GIMMIGHOUL,duel_stature(BD_GIMMIGHOUL))*(149.350f/273.664f);
    // The source copies Kanto stature to this regional form. Keep
    // its tall crown for portraits and let it pass above the battle HUD.
    if(id==BD_EXEGGUTOR_ALOLA) {
        scale=8.90f;
        return (DuelSize){.height=scale,.top=scale*p->top/96.f,.lift=p->lift/96.f,
                          .center=.161f,.shadow=.073f,.reach=.073f};
    }
    float top=id==BD_RAICHU?.76f:p->top/96.f;
    return (DuelSize){.height=scale,.top=top*scale,.lift=p->lift/96.f,
        .center=p->center/96.f,.shadow=p->shadow/96.f,.reach=p->reach/96.f};
}

void duel_position(const Duel *d,int side,float *x,float *z) {
    static const float depths[]={1.27f,-2.32f,.83f,-1.88f};
    *z=d->battle.doubles?depths[side]:side&1?-2.13f:1.49f;
    if(side&1)*z-=d->back;
    *x=d->mark[side];
}

static float between(float x,float left,float right) {
    return left>right?(left+right)*.5f:fminf(right,fmaxf(left,x));
}

// Frame the physical body. A thin animated outlier, particularly the
// end of a bird's tail close to the lens, can project past the fighter
// on the other side of the arena. Retain asymmetry without making every
// other participant smaller just to include the last few vertices.
static void command_width(float *left,float *right,float high,bool far,bool duo) {
    float w=high*(far?(duo?1.36f:1.72f):(duo?1.20f:1.26f));
    w=fminf(w,duo?3.62f:4.84f);
    float l=fminf(*left,.65f*w),r=fminf(*right,.65f*w);
    float trim=w/fmaxf(w,l+r);
    *left=l*trim;
    *right=r*trim;
}

// The high point and the projected left/right edges come from the
// actual idle vertices. Only recompute staging on event boundaries.
// Set all marks in world space so hits, wakes and the Ball land in
// the same spot as their target, even with a moving camera.
void duel_arrange(Duel *d) {
    bool duo=d->battle.doubles;
    float l[4]={0},r[4]={0},top[2]={0},span[2]={0};
    for(int i=0;i<(duo?4:2);i++) {
        uint16_t id=duel_species(d,i);
        if(!id || id>BD_NUM_POKEMON)continue;
        DuelSize size=duel_size(id);
        const Silhouette *p=&silhouettes[id];
        float h=size.height/96.f;
        l[i]=h*(i&1?p->far_left:p->left);
        r[i]=h*(i&1?p->far_right:p->right);
        if(!(i&1) && bd_base_species(id)==BD_CHARIZARD) {
            // All three player-side rigs pose at 2.201 radians.
            l[i]=(id==BD_CHARIZARD?(duo?.70f:.61f):.75f)*size.height;
            r[i]=fminf(r[i],.48f*size.height);
        }
        float high=size.top;
        // Reserve the same room for the flower before and after the
        // transformation. Auto-fitting each canopy shrinks the body
        // on screen even when world-space head widths are identical.
        if(id==BD_VENUSAUR)high=duel_size(BD_VENUSAUR_MEGA).top;
        if(id==BD_BLASTOISE)high=duel_size(BD_BLASTOISE_MEGA).top;
        // The trailing soldiers extend towards the camera. Frame the
        // column at the same distance as the assembled formation.
        if(id==BD_FALINKS)high=duel_size(BD_FALINKS_MEGA).top;
        if(id==BD_EXEGGUTOR_ALOLA) {
            // Compose around the legs, tail and lower trunk in both lanes.
            high=2.39f;
            l[i]=fminf(l[i],1.16f);
            r[i]=fminf(r[i],1.16f);
        }
        if((d->battle.surfing || d->battle.fishing || d->battle.environment==BENV_WATER)
           && bd_base_species(id)==BD_GYARADOS)high*=.73f;
        command_width(&l[i],&r[i],high,i&1,duo);
        top[i&1]=fmaxf(top[i&1],high);
        span[i&1]+=fminf(high,3.30f);
    }
    if(d->battle.safari.active) {
        top[0]=1.96f;
        l[0]=r[0]=.65f;
    }
    float near,far;
    d->back=0;
    if(!duo) {
        // The left lane is clear up to the move list; the other team
        // sits between its HP ribbon and the top of the command stack.
        near=fmaxf(4.32f,2.51f*top[0]);
        far=4.80f*top[1];
        d->back=between(.57f*(fmaxf(near,far-3.62f)-6.6f),0,2.8f);
        near=fmaxf(near,far-3.62f-d->back);
        far=near+3.62f+d->back;
        float x=between(.212f*near,.010f*near+r[0],.491f*near-.875f*l[0]);
        d->mark[0]=-x;
        // Tall opponents stand in the open space just inside the HP
        // card. A trainer has a taller card and needs that space sooner.
        float cut=d->battle.trainer?.118f:.154f;
        float wide=between((top[1]/far-cut)*21.f,0,1);
        float place=.211f-wide*(d->battle.trainer?.121f:.089f);
        d->mark[1]=between(place*far,-.031f*far+.55f*l[1],.482f*far-r[1]);
    } else {
        // Widths position the four marks, while the two bodies in a
        // lane set its viewing distance. A newly spread wing should
        // never pull the lens back from its partner.
        near=fmaxf(5.34f,fmaxf(3.20f*top[0],1.82f*span[0]));
        far=fmaxf(4.95f*top[1],2.47f*span[1]);
        d->back=between(.50f*(fmaxf(near,far-3.59f)-6.1f),0,2.87f);
        near=fmaxf(near,far-3.59f-d->back);
        far=near+3.59f+d->back;
        // Stagger the inner pair in depth. Allow a tail or the tips of
        // a wing to cross a lane edge before pulling the whole shot back.
        float x0=fmaxf(-.338f*near,l[0]*.91f-.496f*near);
        float x3=fminf(.346f*far,.49f*(far-.44f)-r[3]);
        d->mark[0]=x0;
        d->mark[2]=between(-.080f*near,x0+.87f*(r[0]+l[2]),.094f*near-r[2]);
        d->mark[1]=between(.121f*far,.051f*far+l[1],x3-.92f*(r[1]+l[3]));
        d->mark[3]=x3;
    }
    float floor=duo?.103f:.119f;
    if(duel_species(d,0)==BD_FALINKS)floor-=.024f;
    // Leave the top row to the enemy cards. The higher of the two
    // far marks sets the angle. Short teams retain the familiar pitch.
    float upper=between(.218f-top[1]/far,.018f,.048f);
    float pitch=between((floor*near+upper*far)/(far-near),.17f,.384f);
    float depth=duo?1.27f:1.49f;
    float focus=near*floor-pitch*depth;
    d->home=(Lens){0,focus,0,0,pitch,near+depth};
}

static Lens portrait_view(const Duel *d,int side,float yaw,float pitch,float minimum) {
    float x,z;
    duel_position(d,side,&x,&z);
    uint16_t id=duel_species(d,side);
    const Silhouette *p=&silhouettes[id];
    DuelSize size=duel_size(id);
    float w=size.height*fmaxf(p->left+p->right,p->far_left+p->far_right)/96.f;
    float distance=fmaxf(minimum,fmaxf(size.top*2.12f,fminf(w*1.40f,size.top*2.44f)));
    return (Lens){x,size.top*.465f,z,yaw,pitch,distance};
}
