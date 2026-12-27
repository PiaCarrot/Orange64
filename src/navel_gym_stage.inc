// The climb is a single continuous 45-unit rise. Deck corners and the
// strips cut into the rock use the same samples as Orange's feet.
#pragma GCC push_options
#pragma GCC optimize ("Os")
static const Color gym_ink[4]={0xff5042,0x418bff,0x35d071,0xffcc30};
static const Color gym_dark[4]={0x8d2936,0x24458b,0x155f45,0x946218};

static float gym_level(const Game *g,int color) {
    unsigned bit=1u<<color;
    float t=g->gym_pair&bit?ease(g->time-g->gym_time,0,.29f):1;
    return navel_gym_colors(g)&bit?t:1-t;
}

static bool gym_visible(float x,float y,float z,float radius) {
    // At a side-on angle the general field frustum extends well beyond
    // the last visible climbing lane. Cull once a whole object is in fog.
    float a=eye_x-x,b=eye_z-z,c=eye_y-y,far=cam_dist+31+radius;
    return a*a+b*b+c*c<far*far && in_view(x,y,z,radius);
}

static void gym_light(void) {
    full_daylight=false;
    light.fog=0x17283a;
    light.stone=0xf5f8ff;
    light.ambient=0x03050a;
    light.actor=0xfff4ea;
    light.bounce=0x040714;
}

static float gym_lens(float pitch,float talk,float *lead) {
    // Back out for the puzzle. A reverse orbit looks down the incline,
    // so raise the eye above the steepest pitch of the three-square run.
    float tight=ease(cam_dist,CLOSE_DISTANCE,DEFAULT_DISTANCE);
    float far=ease(cam_dist,DEFAULT_DISTANCE,HIGH_DISTANCE);
    cam_dist+=(1-talk)*(1.49f+5.52f*tight+1.46f*far);
    float behind=fmaxf(0,-cs);
    float safe=.49f+.10f*tight+.24f*far+.54f*behind;
    *lead*=1+.36f*(1-talk);
    return fminf(1.29f,fmaxf(pitch,safe+(.30f+.83f*behind-safe)*talk));
}

static float gym_show_angle(const Game *g) {
    // Offset the portrait from the line through Danny and Orange. Turn a
    // little further at short range so Danny stays over Orange's left
    // shoulder, opposite the raised shell, from any of the four approaches.
    float x=g->x-shore_x(NAVEL_GYM,24)-.5f,z=g->z-shore_z(NAVEL_GYM,2)-.5f;
    return atan2f(x,z)+.415f+.59f/fmaxf(.79f,hypotf(x,z));
}

static float gym_close_up(const Game *g,float yaw,float pitch,float floor_y,float target) {
    float k=ease(navel_gym_presentation(g),.08f,.965f);
    if(k<=0)return target;
    float angle=gym_show_angle(g);
    float delta=angle-yaw;
    yaw+=atan2f(sinf(delta),cosf(delta))*k;
    pitch+=(.049f-pitch)*k;
    cs=cosf(yaw);sn=sinf(yaw);ct=cosf(pitch);st=sinf(pitch);
    cam_dist+=(1.82f-cam_dist)*k;
    focus_x+=(g->x+.063f*cosf(angle)-focus_x)*k;
    focus_z+=(g->z-.063f*sinf(angle)-focus_z)*k;
    return target+(floor_y+1.329f-target)*k;
}

static void gym_celebrate(const Game *g) {
    float k=navel_gym_presentation(g);
    if(k<=0)return;
    for(unsigned j=0;j<actors;j++)if(cast[j].role==ACT_ORANGE) {
        float delta=gym_show_angle(g)-cast[j].dir;
        cast[j].dir+=atan2f(sinf(delta),cosf(delta))*ease(k,.034f,.62f);
        actor_badge(ease(k,.36f,.91f));
    } else if(g->gym_badge>0) {
        // The receipt is narration. Danny starts speaking again as
        // Orange lowers the badge and he explains the TM.
        cast[j].speaking=false;
    }
}

// A raised hold has a pale upper facet and a dark undercut. Recessed
// holds remain in the same sockets with the shadow color of their group.
static void gym_hold(float x,float y,float z,float slope,float w,float level,
                     Color ink,Color recess,bool near) {
    float h=.036f+level*.226f;
    float d=w*.44f;
    float f=y-slope*d,b=y+slope*d;
    Color face_color=color_mix(recess,ink,(unsigned)(256*level));
    Color hi=color_mix(face_color,0xfffde0,(unsigned)(36+level*86));
    if(!near) {
        gradient(P(x-w,b+h,z-d),P(x+w,b+h,z-d),P(x+w,f+h,z+d),P(x-w,f+h,z+d),
                 hi,face_color);
        return;
    }
    if(count>BATCH-8)submit();
    int j=count;
    // Slightly asymmetric facets give the grips a direction up the face.
    vertex(P(x-w,b+.022f,z-d),recess);
    vertex(P(x+.76f*w,b+.022f,z-d),recess);
    vertex(P(x+w,f+.022f,z+d),shade(recess,127));
    vertex(P(x-.82f*w,f+.022f,z+d),shade(recess,153));
    vertex(P(x-.78f*w,y+.8f*slope*d+h,z-.8f*d),hi);
    vertex(P(x+.54f*w,y+.8f*slope*d+h,z-.8f*d),hi);
    vertex(P(x+.76f*w,y-.62f*slope*d+h,z+.62f*d),face_color);
    vertex(P(x-.56f*w,y-.62f*slope*d+h,z+.62f*d),face_color);
    for(int i=0;i<4;i++) {
        int a=j+i,b=j+((i+1)&3);
        face(a,b,b+4);face(a,b+4,a+4);
    }
    face(j+4,j+5,j+6);face(j+4,j+6,j+7);
}

static void gym_route(const uint8_t *r,const float *lift) {
    float x=shore_x(NAVEL_GYM,r[0]);
    float z=shore_z(NAVEL_GYM,r[1])-1;
    float y=vertex_y((int)x-1,z);
    int length=r[2],color=r[3];
    float grade=(y-vertex_y((int)x-1,z+SPAN*length))/(SPAN*length);
    if(!gym_visible(x,y-grade*length,z+length,7.25f))return;
    float level=lift[color];
    float u=eye_x-x,v=eye_z-z-length,h=eye_y-y+grade*length;
    bool near=u*u+v*v+h*h<24*24;
    // Three staggered handholds per original square. A stopped climber
    // can turn around at either landing without a special dismount step.
    for(int i=0;i<3*length;i++) {
        float t=(i+.5f)*(2.f/3);
        float a=x+(i&1?-.246f:.246f),b=z+t;
        if(!in_view(a,y-grade*t,b,.83f))continue;
        float w=i%3==1?.344f:.408f;
        gym_hold(a,y-grade*t,b,grade,w,level,gym_ink[color],gym_dark[color],near);
    }
}

// A single open cylinder, built as an indexed ring. Both the cap and
// the eight bevels fit in the same RSP batch.
static void gym_button(float x,float y,float z,unsigned color,float lift) {
    const float radius=.725f;
    float h=y+.245f+.49f*lift;
    Color bright=color_mix(gym_dark[color],gym_ink[color],(unsigned)(24+232*lift));
    Color edge=shade(bright,162);
    box(x-.87f,y+.009f,z-.87f,1.74f,.162f,1.74f,0x587282);
    disc(x,y+.185f,z,.826f,.826f,0x111f30);
    if(count>BATCH-25)submit();
    int j=count;
    for(int i=0;i<8;i++) {
        float a=x+dx[i]*radius,b=z+dz[i]*radius;
        vertex(P(a,y+.19f,b),shade(edge,142));
        vertex(P(a,h-.054f,b),shade(edge,i<3?215:248));
        vertex(P(x+dx[i]*.62f,h,z+dz[i]*.62f),
               color_mix(bright,0xfff8dd,i>=4?88:17));
    }
    vertex(P(x,h+.015f,z),bright);
    for(int i=0;i<8;i++) {
        int a=j+i*3,b=j+((i+1)&7)*3;
        face(a,b,b+1);face(a,b+1,a+1);
        face(a+1,b+1,b+2);face(a+1,b+2,a+2);
        face(a+2,b+2,j+24);
    }
    // Keep the same light/dark center ring as the source button.
    disc(x,h+.028f,z,.313f,.313f,edge);
    disc(x,h+.038f,z,.247f,.247f,color_mix(bright,0xfffdf0,182));
    disc(x,h+.051f,z,.148f,.148f,bright);
}

static void gym_console(const uint8_t *p,const float *lift) {
    float x=shore_x(NAVEL_GYM,p[0]),z=shore_z(NAVEL_GYM,p[1]);
    float y=vertex_y((int)x-1,(int)z-1);
    if(!gym_visible(x+2,y+.48f,z,3.73f))return;
    bool free=(lift[p[2]]>.5f)!=(lift[p[3]]>.5f);
    // Keep the center square clear. A short recessed lamp links the two
    // buttons, even when the player approaches from between them.
    floor_rect(x+.85f,y+.026f,z-.095f,2.3f,.19f,free?0xfbffde:0x486173);
    gym_button(x,y,z,p[2],lift[p[2]]);
    gym_button(x+4,y,z,p[3],lift[p[3]]);
}

static void gym_deck(const uint8_t *p) {
    float x=shore_x(NAVEL_GYM,p[0])-1,z=shore_z(NAVEL_GYM,p[1])-1;
    float y=vertex_y(x,z),w=SPAN*p[2];
    if(!gym_visible(x+w*.5f,y,z+3,w*.5f+2))return;
    // Low, chamfered kick plates stop at each grip opening. The narrow
    // arrival gaps on the two offset decks stay just as wide.
    for(int i=0;i<2;i++) {
        float u=x+(i?w:0);
        if(!in_view(u,y+.35f,z+3,3.56f))continue;
        box(u-.086f,y-.036f,z+.03f,.172f,.267f,5.94f,0x47758a);
        box(u-.081f,y+.608f,z+.106f,.162f,.106f,5.79f,0xc7dfe4);
        for(int j=0;j<3;j++) {
            float v=z+.18f+j*2.82f;
            box(u-.084f,y+.222f,v-.08f,.168f,.418f,.16f,0x396379);
            box(u-.105f,y+.629f,v-.11f,.21f,.132f,.22f,0xf6ab35);
        }
    }
    // A retracted grip still interrupts the plate. The only other gap
    // in a lower edge is the pair of warp carpets at the entrance.
    unsigned openings=1u<<p[2];
    for(int j=0;j<GYM_ROUTES;j++) {
        const uint8_t *r=navel_routes[j];
        unsigned i=r[0]-p[0];
        if(r[1]==p[1]+3 && i<p[2])openings|=1u<<i;
    }
    if(p[0]==19 && p[1]==36)openings|=3u<<4;
    float left=x;
    for(int i=0;i<=p[2];i++) {
        if(!(openings&(1u<<i)))continue;
        float right=x+i*SPAN;
        if(right>left) {
            box(left,y-.069f,z+5.86f,right-left,.185f,.202f,0x4e7b8b);
            wall(left,y-.066f,z+6.073f,right-left,.082f,0x23374c);
        }
        left=right+SPAN;
    }
}

static void gym_cabin(float x,float y,float z) {
    if(!gym_visible(x,y+2,z,5.4f))return;
    // Hide only a cabin directly in the camera's path on a reverse orbit.
    if(eye_z<z+1.8f && game->z>=z+1.8f) {
        float u=(game->z-z-1.8f)/(game->z-eye_z);
        if(fabsf(game->x+u*(eye_x-game->x)-x)<3.13f &&
           (1-u)*1.45f+u*(eye_y-y)<3.9f)return;
    }
    // Blue glass and a mauve car body use GymCableCarPal. Two sliding
    // doors meet on the seam below the overhead travelling block.
    floor_rect(x-2.93f,y+.021f,z-1.64f,5.86f,3.6f,0x493141);
    box(x-2.67f,y+.15f,z-1.55f,5.34f,.39f,3.15f,0x283243);
    box(x-2.88f,y+.39f,z-1.75f,5.76f,1.16f,3.48f,0xc8779d);
    box(x-2.80f,y+1.53f,z-1.66f,5.60f,1.64f,3.31f,0x253648);
    box(x-2.95f,y+3.12f,z-1.76f,5.90f,.25f,3.54f,0xe398b6);
    box(x-2.59f,y+3.37f,z-1.36f,5.18f,.21f,2.72f,0x874765);
    box(x-.23f,y+3.58f,z-.19f,.46f,1.02f,.38f,0x31445c);
    box(x-1.38f,y+4.42f,z-.39f,2.76f,.48f,.78f,0x9daeb9);
    for(int i=-1;i<=1;i+=2) {
        float a=x+i*.71f;
        box(a-.68f,y+.36f,z+1.73f,1.36f,2.78f,.13f,0x7b4869);
        wall(a-.6f,y+.48f,z+1.874f,1.2f,2.58f,0xd18fb0);
        wall(a-.6f,y+1.36f,z+1.889f,1.2f,1.64f,0x26364a);
        for(int k=0;k<2;k++) {
            float b=x+i*(.71f+1.38f*k);
            float f=z+(k?1.68f:1.91f),bottom=y+(k?1.71f:1.47f);
            gradient(P(b-.49f,y+2.92f,f),P(b+.49f,y+2.92f,f),
                     P(b+.49f,bottom,f),P(b-.49f,bottom,f),0xc1efff,0x5688b4);
            quad(P(b+.19f,y+2.92f,f+.019f),P(b+.413f,y+2.92f,f+.019f),
                 P(b-.25f,bottom,f+.019f),P(b-.472f,bottom,f+.019f),0xe0f9ff);
        }
        float side=x+i*2.83f;
        gradient(P(side,y+2.93f,z-1.39f),P(side,y+2.93f,z+1.39f),
                 P(side,y+1.71f,z+1.39f),P(side,y+1.71f,z-1.39f),0xaadcf6,0x4c739a);
        box(a-.12f-.38f*i,y+.94f,z+1.93f,.24f,.11f,.09f,0xf8df8d);
        box(a-.29f,y+4.18f,z-.46f,.58f,.69f,.92f,0x263448);
        wall(a-.16f,y+4.39f,z+.473f,.32f,.30f,0xfbbb59);
    }
}

static void gym_sides(float x,float z) {
    // Follow the actual incline at the two outside edges, leaving the
    // camera side open when the player looks in across the climbing wall.
    static const uint8_t ends[]={0,4,8,11,15,18,22,25,29,32,36,40};
    for(int s=-1;s<=1;s+=2) {
        float u=x+48-48*s;
        if((eye_x-u)*s<.98f || fabsf(u-eye_x)>cam_dist+31)continue;
        for(int i=0;i<11;i++) {
            float a=z+2*ends[i],b=z+2*ends[i+1];
            float lo=vertex_y(u,b),hi=vertex_y(u,a);
            if(!gym_visible(u,lo+7,(a+b)*.5f,14))continue;
            gradient(P(u,hi+18,a),P(u,lo+18,b),P(u,lo-.12f,b),P(u,hi-.12f,a),0x132139,0x324661);
            float t=u+s*.082f;
            gradient(P(t,hi+.76f,a),P(t,lo+.76f,b),P(t,lo,b),P(t,hi,a),0x638498,0x1e3147);
            quad(P(t+.036f*s,hi+.54f,a),P(t+.036f*s,lo+.54f,b),
                 P(t+.036f*s,lo+.44f,b),P(t+.036f*s,hi+.44f,a),0x87ded8);
            box(u-.183f,hi-.04f,a-.092f,.366f,15,.284f,0x4c657a);
            box(u-.221f,hi+3.148f,a-.126f,.442f,.174f,.393f,0xf4b856);
        }
    }
    if(eye_z>z+79 || !gym_visible(x+48,.375f,z+80,49))return;
    z+=80;
    for(int i=0;i<8;i++) {
        float u=x+12*i;
        if(!gym_visible(u+6,4,z,10))continue;
        gradient(P(u,15,z),P(u+12,15,z),P(u+12,0,z),P(u,0,z),0x132139,0x38536a);
        box(u-.154f,0,z-.34f,.31f,12,.31f,0x496276);
        wall(u+1.68f,5.61f,z-.08f,8.64f,.22f,0xeff6db);
    }
    if(gym_visible(x+48,2,z,4.65f)) {
        box(x+45.68f,.36f,z-.462f,4.64f,3.94f,.43f,0xb0c6cd);
        for(int i=0;i<2;i++)wall(x+46.09f+2*i,.388f,z-.494f,1.82f,3.377f,0x253e53);
        wall(x+47.37f,3.826f,z-.513f,1.26f,.277f,0x6ef6b8);
    }
}

static void gym_backdrop(void) {
    float x=shores[NAVEL_GYM].x,z=shores[NAVEL_GYM].z;
    float y=vertex_y(x+48,z);
    gym_sides(x,z);
    if(eye_z>z+1.36f && gym_visible(x+48,y+3,z,50)) {
        for(int i=0;i<12;i++) {
            float a=x+i*8;
            if(!gym_visible(a+4,y+5,z,7.32f))continue;
            gradient(P(a,y+14,z),P(a+8,y+14,z),P(a+8,y,z),P(a,y,z),0x152236,0x344c60);
            box(a-.24f,y,z+.02f,.48f,12,.47f,0x566d7e);
            box(a+.02f,y+4.63f,z+.23f,7.96f,.27f,.18f,0x101f34);
            box(a+.08f,y+4.735f,z+.4f,7.84f,.095f,.08f,0xacbbc6);
            wall(a+1.23f,y+7.1f,z+.12f,5.54f,.27f,0xf2ffe2);
        }
        // A fluted shell above the champion's landing, with the same
        // red enamel and jade center as the badge held by Orange.
        float a=x+49,b=z+.69f;
        if(gym_visible(a,y+4,b,5)) {
            box(a-3.42f,y+.055f,z+.56f,6.84f,6.49f,.17f,0x9b3b4e);
            box(a-3.17f,y+.055f,z+.74f,6.34f,6.28f,.11f,0x451f3b);
            static const int8_t points[][2]={{-24,5},{-17,14},{-9,12},{0,15},{8,12},
                                             {16,13},{23,6},{21,-3},{8,-12},{-3,-15},{-15,-9},{-24,5}};
            for(int i=0;i<11;i++) {
                Pt p=P(a+points[i][0]*.101f,y+4.32f+points[i][1]*.113f,b+.26f);
                Pt q=P(a+points[i+1][0]*.101f,y+4.32f+points[i+1][1]*.113f,b+.26f);
                tri(p,q,P(a-.21f,y+3.08f,b+.49f),i%2?0xf0bb80:0xffedbc);
            }
            for(int i=-1;i<=1;i++)
                tri(P(a-.73f,y+3.2f,b+.54f),P(a+.27f,y+3.2f,b+.54f),
                    P(a-.23f+i*1.28f,y+(i?4.25f:4.87f),b+.55f),0xd92036);
            gem(a-.23f,y+3.45f,b+.61f,.34f,.34f,.29f,0x42eb98);
            gem(a-.23f,y+3.45f,b+.61f,.34f,-.34f,.29f,0x159066);
        }
    }
    gym_cabin(x+57,y,z+2);
}

static void gym_stage(void) {
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    float lift[4];
    for(int i=0;i<4;i++)lift[i]=gym_level(game,i);
    for(int i=0;i<GYM_DECKS;i++)gym_deck(navel_decks[i]);
    for(int i=0;i<GYM_ROUTES;i++)gym_route(navel_routes[i],lift);
    for(int i=0;i<GYM_PAIRS;i++)gym_console(navel_pairs[i],lift);
    gym_backdrop();
}
#pragma GCC pop_options
