// Presentation only. The room/warp script runs exactly once, then waits
// while the outgoing view closes. The RTC and audio keep ticking throughout.
typedef struct {
    enum { PASS_NONE, PASS_LEAVE, PASS_LOAD, PASS_REVEAL, PASS_CONTINUE } phase;
    float elapsed,seconds;
    bool outside,approach,glow;
    Game from;
    surface_t *previous;
} Passage;

static float passage_ease(const Passage *p) {
    float k=fminf(1.f,p->elapsed/p->seconds);
    return k*k*(3-2*k);
}

static void passage_copy(surface_t *dest,const surface_t *src) {
    rdpq_attach(dest,NULL);
    rdpq_set_mode_copy(false);
    rdpq_tex_blit(src,0,0,NULL);
    rdpq_detach_wait();
}

static void passage_begin(Passage *p,Adventure *a,bool approach) {
    p->elapsed=0;
    p->outside=a->mode==PLAY_FIELD;
    p->approach=approach;p->glow=false;
    p->phase=PASS_LEAVE;
    p->seconds=approach?.30f:.19f;
    a->story.fade=0;
    if(approach) {
        p->from.title_time=0;
        p->from.speed=p->from.stride=0;
    } else if(p->previous) {
        // The outgoing depth buffer is idle until the next scene renders.
        // Freeze only the color image here, never a second set of assets.
        passage_copy(display_get_zbuf(),p->previous);
    } else p->phase=PASS_LOAD;
}

static void passage_tint(surface_t *frame,float k,bool glow) {
    if(k<=0)return;
    rdpq_attach(frame,NULL);
    color_t tint=glow?RGBA32(217,255,230,255):RGBA32(0,0,0,255);
    if(k>=.999f)rdpq_clear(tint);
    else {
        rdpq_set_mode_standard();
        rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
        rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
        tint.a=(uint8_t)(k*255+.5f);
        rdpq_set_prim_color(tint);
        rdpq_fill_rectangle(0,0,320,240);
    }
    rdpq_detach_wait();
}

static void passage_shade(surface_t *frame,float k) {
    passage_tint(frame,k,false);
}

static void passage_close(Passage *p,const Game *g,surface_t *frame,float dt,bool resumed) {
    if(p->phase==PASS_LOAD) {
        // At least one black frame has reached the VI before any tile loads.
        passage_tint(frame,1,p->glow);
        if(resumed) {
            // The title has faded out. Finish the cold read while black
            // and let the player move as soon as the first view appears.
            if(p->outside)while(!scene_prime(g))sound_service();
            p->elapsed=0;p->seconds=.22f;p->phase=PASS_CONTINUE;
            return;
        }
        p->elapsed+=dt;
        if((!p->outside || scene_prime(g)) && p->elapsed>=.048f) {
            p->elapsed=0;p->seconds=p->glow?.49f:.285f;p->phase=PASS_REVEAL;
        }
        return;
    }
    p->elapsed+=dt;
    float k=passage_ease(p);
    if(k<1) {
        if(p->approach) {
            Game shot=p->from;
            // A small orbit toward the doorway, respecting the player's zoom.
            float arc=.18f;
            if(shot.nearby>=0 && spots[shot.nearby].type==DOOR) {
                const Spot *door=&spots[shot.nearby];
                float end=atan2f(shot.x-spot_x(door),shot.z-spot_z(door));
                float turn=atan2f(sinf(end-shot.yaw),cosf(end-shot.yaw));
                arc=fmaxf(-.32f,fminf(.32f,turn));
                shot.facing+=k*atan2f(sinf(end+3.14159f-shot.facing),cosf(end+3.14159f-shot.facing));
            }
            shot.yaw+=arc*k;
            shot.distance-=fminf(2.4f,(shot.distance-3.8f)*.33f)*k;
            shot.time+=p->elapsed;
            scene_draw(&shot,frame);
        } else passage_copy(frame,display_get_zbuf());
    }
    passage_shade(frame,k);
    if(k>=1) {p->phase=PASS_LOAD;p->elapsed=0;}
}
