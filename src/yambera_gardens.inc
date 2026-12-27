// Tree geometry is continuous around the trunk. A broad ring and a
// narrower one give the crown both a lit shoulder and a darker underside.
static void yam_crown(float x,float y,float z,float w,float h,Color tint,bool near) {
    float xo=.1f*w*wave_sin(x+z);
    if(!near) {
        // A shallow folded crown with a raised centre. The visible
        // flanks fall on opposite sides of the trunk as the camera turns.
        float u=w*cs,v=-w*sn;
        Pt a=P(x-u,y-.32f*h,z-v),b=P(x+u,y-.32f*h,z+v);
        Pt c=P(x+xo-u,y+h,z-v),d=P(x+xo+u,y+h,z+v);
        Pt top=P(x+xo,y+h*.93f,z),l=P(x+.72f*w*sn,y-.32f*h,z+.72f*w*cs);
        Pt r=P(x+xo+.69f*w*sn,y+h*.88f,z+.69f*w*cs);
        tex(YAM_BASE+15,32,0,17,32,c,r,l,a,tint,shade(tint,210));
        tex(YAM_BASE+15,48,0,16,32,r,d,b,l,shade(tint,224),shade(tint,185));
        if(eye_y>y+.61f*h) {
            yam_face(15,32,c,d,P(x+u+w*sn,y+.54f*h,z+v+w*cs),
                     P(x-u+w*sn,y+.54f*h,z-v+w*cs),shade(tint,241),tint);
            if(eye_y>y+h)
                yam_face(15,32,P(x-u-w*sn,y+.46f*h,z-v-w*cs),P(x+u-w*sn,y+.46f*h,z+v-w*cs),
                         d,c,tint,shade(tint,239));
        }
        if(eye_y<y+.43f*h) {
            Pt foot=P(x,y-.16f*h,z);
            tri(top,P(x+.61f*u,y+.27f*h,z+.61f*v),foot,shade(0x3a742d,193));
            tri(top,P(x-.61f*u,y+.28f*h,z-.61f*v),foot,0x33602b);
        }
        return;
    }
    for(int k=0;k<8;k++) {
        int b=(k+1)&7;
        float u=dx[k],v=dz[k],p=dx[b],q=dz[b];
        Pt l=P(x+w*u,y,z+w*v),r=P(x+w*p,y,z+w*q);
        Pt a=P(x+xo+w*.53f*u,y+h*.78f,z+w*.56f*v);
        Pt c=P(x+xo+w*.53f*p,y+h*.78f,z+w*.56f*q);
        Pt top=P(x+xo,y+h,z);
        unsigned t=214+(int)(q*28-u*13);
        yam_face(7,0,top,top,c,a,tint,shade(tint,248));
        if((eye_x-x)*(u+p)+(eye_z-z)*(v+q)<-w*1.4f && eye_y<y+1.3f*h)continue;
        yam_face(7,0,a,c,r,l,shade(tint,t),shade(tint,t*.72f));
        if(eye_y<y+.23f*h)
            yam_face(7,0,l,r,P(x+w*p*.35f,y-.4f*h,z+w*q*.35f),
                     P(x+w*u*.35f,y-.4f*h,z+w*v*.35f),shade(tint,153),shade(tint,93));
    }
}

// Display the same saplings and berry tree as the main game, but use
// only this visit's two Cut flags. The rest of the GBC trees are static.
static void yam_orchard(const Yambera *y) {
    for(int i=YAM_WEST;i<=YAM_EAST;i++) {
        const YamSpot *s=yam_spots+i;
        if(!air_visible(s->x,2,s->z,2.5f,46))continue;
        bool cut=y->cleared&(1u<<(i-YAM_WEST));
        float age=(y->step-.53f)*1.47f;
        Pt p=P(s->x,yam_height(s->x,s->z),s->z);
        float sway=.013f*wave_sin(clock_s*2.34f+s->x),size=.90f;
        if(cut) {
            if(y->trip!=i || age>.675f)continue;
            cut_leaves(p,age);
            size*=1-ease(age,.051f,.35f);
            sway+=.69f*ease(age,0,.37f);
            if(size<.02f)continue;
        }
        float dist=yam_sq(p.x-eye_x,p.z-eye_z);
        yam_shadow(p.x,p.z,.56f*size,.38f*size,0x516b36);
        queue_plant(p,false,dist,sway,size,1);
    }
    if(air_visible(101,2,69,3,43)) {
        Pt p=P(101,yam_height(101,69),69);
        float sway=.013f*wave_sin(2.34f*clock_s+101);
        float d=yam_sq(101-eye_x,69-eye_z);
        yam_shadow(p.x,p.z,.74f,.58f,0x516b36);
        if(d<22*22 && !bag_quantity(&y->bag,BAG_CHOPLE_BERRY))for(int k=0;k<FRUIT_COUNT;k++) {
            const float *v=fruit_joints[k];
            ripe_berry(P(p.x+v[0]+sway*v[1],p.y+v[1],p.z+v[2]),.16f,0xff7744);
        }
        queue_plant(p,true,d,sway,1,1);
    }
}
static void yam_sprays(float x,float z,bool pink,float w) {
    float y=yam_height(x,z);
    float h=w*(pink?.52f:.72f);
    float u=w*cs,v=-w*sn;
    float wind=.07f*wave_sin(x+z+clock_s*2.27f);
    yam_face(10,pink?32:0,P(x-u+wind,y+h,z-v),P(x+u+wind,y+h,z+v),
             P(x+u,y-.09f,z+v),P(x-u,y-.09f,z-v),0xffffec,0xaab18c);
}
// Cache the crown at rest. Sway, fruit, the glow and petals animate
// at runtime, with no need to rebuild the angular profile every frame.
static void yam_bake_canopy(void) {
    static const float level[]={3.2f,4.5f,6.1f,8.4f,10.8f,13.6f,15.4f,16.5f,16.86f};
    static const float radius[]={1.1f,5.5f,7.45f,7.64f,6.42f,4.91f,4.13f,2.86f,0};
    for(int layer=0;layer<9;layer++)for(int k=0;k<16;k++) {
        float t=.39269908f*k;
        float r=radius[layer]*(1+.049f*wave_sin(5*t+layer*.38f)+.028f*wave_sin(k*11.f));
        float v=level[layer]+(layer==8?0:.23f*wave_sin(t*3+.66f*layer));
        yam_geo->blossoms[layer][k]=P(70+r*cosf(t),v,58+r*sinf(t));
    }
}
static void yam_dyna(const Yambera *state) {
    const float x=70,z=58,y=yam_height(x,z);
    if(!air_visible(x,y+9,z,12,81))return;
    bool distant=yam_sq(eye_x-x,eye_z-z)>34*34;
    static const Color tone[]={0x9c254a,0xc72765,0xe83a75,0xf54a72,0xff6993,0xffa9c7,0xffebf7,0xfffafe,0xffffff};
    // Reject the far side of the crown when seen across the water.
    // Slopes are dr/dy for the eight rings, positive on the underside.
    static const float slope[]={0,3.38f,1.22f,.08f,-.51f,-.54f,-.43f,-1.16f,-7.94f};
    float ux=eye_x-x,uz=eye_z-z;
    float margin=.37f*sqrtf(yam_sq(ux,uz))+1.91f;
    float a=state->shake;
    // The source swaps in the fruit-bearing crown when the flock unlocks.
    float fruit_size=state->shakes>=5?1.23f:.81f;
    unsigned glow=(unsigned)(a>0?54.f*fminf(1,a)*(.67f+.33f*wave_sin(6*a)):0);
    float sway=.11f*wave_sin(clock_s*1.37f)+.056f*a*a*wave_sin(a*14);
    yam_shadow(x,z,4.86f,4.33f,0x607d32);
    for(int k=0;k<8;k++) {
        int b=(k+1)&7;
        float r=2.25f+(k%3)*.6f;
        Pt l=P(x+dx[k],y+1.7f,z+dz[k]),p=P(x+dx[b],y+1.7f,z+dz[b]);
        yam_face(7,32,P(x+dx[k]*2.3f+sway,y+4.96f,z+dz[k]*2.3f),
                 P(x+dx[b]*2.3f+sway,y+4.96f,z+dz[b]*2.3f),p,l,0x714957,0xffe3c0);
        yam_face(7,32,l,p,P(x+dx[b]*1.8f,y-.24f,z+dz[b]*1.8f),
                 P(x+dx[k]*1.8f,y-.24f,z+dz[k]*1.8f),0xffd9ae,0x966d67);
        tri(l,P(x+dx[k]*r,y+.02f,z+dz[k]*r),P(x+dx[b]*1.45f,y-.11f,z+dz[b]*1.45f),0x775235);
    }
    // Clip the crown in horizontal bands against the top of the 54-degree
    // gameplay camera. Allow for the widest ring, wind and fruit. Scenic
    // shots can use a wider lens, so keep the complete crown for those.
    float kx=.54f*ct-st;
    float top=state->view?22.f:eye_y-y+((sn*ux+cs*uz)*kx+10*fabsf(kx))/(ct+.54f*st);
    Pt ring[2][16];
    // The untextured fruit and petals share the canopy's light. Leave
    // the trunk and the rest of the garden in the normal moonlight.
    if(light.lamps>68) {submit();yam_ink(8);}
    for(int layer=0;layer<9;layer++) {
        if(layer && yam_geo->blossoms[layer-1][0].y-1.1f>top)break;
        Pt *p=ring[layer&1],*q=ring[(layer+1)&1];
        for(int k=0;k<16;k++) {
            Pt o=yam_geo->blossoms[layer][k];
            p[k]=P(o.x+sway*o.y*.1f,y+o.y,o.z);
        }
        if(!layer)continue;
        Color hi=glow?color_mix(tone[layer],0xffe4eb,glow):tone[layer];
        Color lo=glow?color_mix(tone[layer-1],0xffe4eb,glow):tone[layer-1];
        for(int k=0;k<16;k++) {
            int b=(k+1)&15;
            float wx=(q[b].x+q[k].x)*.5f-x,wz=(q[b].z+q[k].z)*.5f-z;
            float across=wx*ux+wz*uz;
            if(across<0) {
                float radius=sqrtf(yam_sq(wx,wz));
                if(across<radius*(radius+slope[layer]*(eye_y-q[k].y)-margin))continue;
            }
            float side=dz[k>>1]*.084f-dx[k>>1]*.088f;
            int sun=layer>=6?255:228+(int)(side*173);
            unsigned hash=yam_hash(k,layer);
            int u=(hash&1)?32:0;
            tex(YAM_BASE+8,u,0,32,32,p[k],p[b],q[b],q[k],
                shade(hi,sun),shade(lo,sun));
            // Move with the branch and sit just outside the blossom
            // surface. Reuse the rounded berries from the orchard.
            if(layer>1 && layer<8 && hash%5<2 &&
               (p[k].x-x)*(eye_x-x)+(p[k].z-z)*(eye_z-z)>-9.f) {
                float t=.18f+((hash>>8)&7)*.074f;
                Pt o=P(p[k].x+t*(q[k].x-p[k].x),p[k].y+t*(q[k].y-p[k].y),
                       p[k].z+t*(q[k].z-p[k].z));
                float r=.34f+.051f*((hash>>12)&3);
                if(distant && r<.41f)continue;
                r*=fruit_size;
                o.x+=(o.x-x)*.041f;o.z+=(o.z-z)*.041f;
                ripe_berry(o,r,0xfe3555);
            }
        }
    }
    if(top>=16.4f) {
        float tip=x+sway*1.69f;
        box(tip-.105f,y+16.4f,z-.1f,.21f,2.02f,.2f,0xbc2846);
        for(int side=-1;side<=1;side+=2) {
            float u=tip+side*1.23f;
            gradient(P(tip+side*2.34f,y+18.61f,z-.21f),P(u,y+18.36f,z+.32f),
                     P(tip,y+17.25f,z),P(u,y+17.63f,z-.38f),0xff6988,0xbc153b);
        }
        gem(tip,y+18.69f,z,.6f,1.1f,.64f,0xfa505a);
        gem(tip,y+18.69f,z,.6f,-.84f,.64f,0xd02945);
    }
    for(int k=0;k<(a>0?47:9);k++) {
        float fall=clock_s*(.19f+(k%3)*.015f)+k*.361f;
        fall-=floorf(fall);
        float t=k*2.413f+fall*.83f;
        float r=2.6f+4.55f*((k%9)*.11f)+fall*1.3f;
        float u=x+r*cosf(t)+.32f*wave_sin(k+fall*12),v=z+r*sinf(t),h=y+(1-fall)*6.6f;
        float w=.085f*wave_sin(t*10);
        tri(P(u-.11f,h,v-w),P(u+.11f,h,v+w),P(u,h+.16f,v+.09f),k&1?0xff9ac4:0xffdef1);
    }
    if(light.lamps>68) {submit();light_ink(light.stone,light.ambient);}
}
// Soft bloom behind the crown. The centre sits inside the solid tree,
// so depth testing leaves a feathered edge that the houses can occlude.
static void yam_aura(float h,float r,float height,Color c,int alpha) {
    if(count>BATCH-17)submit();
    int start=count;
    sky_point(P(70,h,58),c,alpha);
    for(int k=0;k<16;k++) {
        float a=dx[k&7],b=dz[k&7];
        if(k&8) {
            int j=(k+1)&7;
            a=(a+dx[j])*.5411961f;
            b=(b+dz[j])*.5411961f;
        }
        float u=r*a,v=height*b;
        sky_point(P(70+cs*u-sn*st*v,h+ct*v,58-sn*u-cs*st*v),c,0);
    }
    for(int i=0;i<8;i++) {
        face(start,start+1+i,start+9+i);
        face(start,start+9+i,start+1+((i+1)&7));
    }
}
static void yam_lantern(const Yambera *y) {
    float lamp=ease(light.lamps,40,232);
    if(!lamp || !air_visible(70,10,58,16,74))return;
    float h=yam_height(70,58);
    float pulse=wave_sin(clock_s*1.58f);
    float intensity=lamp*(.86f+.1f*pulse+.16f*fminf(1,y->shake));
    float range=yam_sq(eye_x-70,eye_z-58);
    // The player and the three birds pick up the same blush under the
    // tree as the nearby characters do in the original palette ramp.
    float strength=1-ease(yam_sq(y->x-70,y->z-58),28,148);
    unsigned tint=(unsigned)(strength*intensity*193);
    light.actor=color_mix(light.actor,0xffc7e6,tint);
    light.bounce=color_mix(light.bounce,0x2b0b20,tint);
    if(range>71*71)return;
    submit();
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_zbuf(true,false);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    float far=ease(range,11*11,20*20)*(1-ease(range,49*49,71*71));
    if(far>.01f) {
        yam_aura(h+8.4f,13.5f,9.93f,0xff4eaf,far*intensity*148);
        yam_aura(h+14.1f,8.57f,8.17f,0xffbcea,far*intensity*124);
        yam_aura(h+18.5f,3.82f,3.9f,0xff649a,far*intensity*123);
    }
    if(range<43*43 && air_visible(70,h,58,10,40)) {
        // A shallow subdivided pool follows the sloping garden mesh.
        if(count>BATCH-17)submit();
        int start=count;
        sky_point(P(70,h+.10f,58),0xffadb8,95*intensity);
        for(int k=0;k<8;k++) {
            float x=70+4.66f*dx[k],z=58+4.66f*dz[k];
            sky_point(P(x,yam_height(x,z)+.08f,z),0xff5d96,50*intensity);
            x+=5.f*dx[k];z+=5.f*dz[k];
            sky_point(P(x,yam_height(x,z)+.08f,z),0xff449a,0);
            int i=start+1+2*k,j=start+1+2*((k+1)&7);
            face(start,i,j);face(i,i+1,j);face(i+1,j+1,j);
        }
    }
    submit();
    rdpq_mode_blender(0);
    rdpq_mode_zbuf(true,true);
    light_solid();
}
// The garden trees have a slimmer outline than the orchard trees.
// Use the field wood texture and index strip on both, with continuous
// bark, an irregular shoulder and a closed, sunlit crown.
static void yam_column(YamWood *w,unsigned seed) {
    Pt p=w->at;
    float k=w->size,lean=((int)(seed&15)-7)*.024f;
    float tx=p.x+lean,tz=p.z+((int)((seed>>5)&15)-7)*.021f;
    for(int i=0;i<4;i++) {
        float a=dx[2*i+1]*k,b=dz[2*i+1]*k;
        int s=(i&1?49:62)*32;
        Color col=shade(0xffedd2,205+(int)(b*39-a*25));
        put_corner(w->mesh,i,P(tx+.16f*a,p.y+2.26f*k,tz+.16f*b),col,s,12);
        put_corner(w->mesh,4+i,P(p.x+.32f*a,p.y-.28f,p.z+.32f*b),shade(col,169),s,31*32);
    }
    Color leaf=(Color[]){0xeafcbb,0xc9f0a4,0xfff6ae,0xd5fcca}[(seed>>18)&3];
    for(int j=0;j<6;j++) {
        float a=crown_axis[seed&7][j].x*k,b=crown_axis[seed&7][j].z*k;
        float chip=.052f*((int)((seed>>(4*j))&7)-3);
        int s=32*(1+15*(j<=3?j:6-j));
        Pt high=P(tx+lean+.43f*a,p.y+(4.09f+chip)*k,tz+.43f*b);
        Pt mid=P(tx+1.22f*a,p.y+(2.48f+chip)*k,tz+1.22f*b);
        Pt low=P(tx+.77f*a,p.y+(1.41f-chip)*k,tz+.77f*b);
        int lightness=198+(int)(b*23-a*15+chip*43);
        put_corner(w->mesh,8+j,high,leaf,s,16);
        put_corner(w->mesh,14+j,mid,shade(leaf,lightness),s,16*32);
        put_corner(w->mesh,20+j,low,shade(0x6e926e,lightness),s,31*32);
        put_corner(w->mesh,26+j,high,leaf,32*(int)(23+21*trunk_x[j]),32*(int)(16+14*trunk_z[j]));
    }
}

static void yam_bake_greenery(void) {
    for(int i=0;i<yam_tree_count;i++) {
        YamWood *w=yam_geo->woods+i;
        YamPlant s=yam_plantings[i];
        unsigned seed=yam_hash(s.x,s.z);
        float x=s.x,z=s.z;
        if(s.narrow) {
            x+=((int)((seed>>10)&7)-3)*.046f;
            z+=((int)((seed>>13)&7)-3)*.046f;
            w->size=.827f+.017f*((seed>>20)&15);
            w->at=P(x,yam_height(x,z),z);
            yam_column(w,seed);
        } else {
            // Leave the fishing spot free on the water side of this tree.
            if(s.x==58 && s.z==98) {x=56.72f;z=99.44f;}
            w->size=.82f+.023f*(yam_hash(s.x/4,s.z/4)&15);
            if(s.z==30 && s.x>=30 && s.x<=38)w->size*=.72f;
            w->at=P(x,yam_height(x,z),z);
            Tree t={.x=x,.y=w->at.y,.z=z,.k=w->size,.grove=GROVE_WOOD};
            bake_tree(&t,w->mesh);
        }
    }
}

// A boom hit on every trunk in a double row would make the camera pump.
// Follow the actual screen ray to the subject instead. Only the trees
// between the lens and the subject can fade. Keep the far bank solid.
static float yam_tree_opacity(Pt at,float k,bool narrow) {
    float x=at.x-eye_x,z=at.z-eye_z,h=at.y-eye_y;
    float side=fabsf(x*cs-z*sn),along=-(x*sn+z*cs);
    float width=(narrow?1.31f:2.76f)*k,top=(narrow?4.23f:5.7f)*k;
    // In the wide garden shot the camera looks through a row of
    // young trees. Protect the whole cast from branches near the lens.
    if(yam_geo->cast_width>0 && along<ct*cam_dist-3) {
        float screen=along*st+h*ct;
        if(screen<.9f && screen+top*ct>-1.8f &&
           side<width+yam_geo->cast_width)return 0;
    }
    if(side>width+1.52f || along>ct*cam_dist+width+1.6f)return 1;
    float lens=x*x+z*z,dy=fmaxf(0,-h-top);
    float close=ease(lens+dy*dy,width*width,(width+.9f)*(width+.9f));
    float front=ease(cam_dist*ct-along,-.42f,.87f);
    float axis=h*ct+along*st;
    float crown=fabsf(axis+top*.69f*ct);
    float trunk=fabsf(axis+top*.19f*ct);
    float extent=top*.33f*ct+width*st;
    float mask=(1-ease(side,width+.36f,width+1.47f))*
               (1-ease(crown,extent+.79f,extent+1.49f));
    float stem=(1-ease(side,.89f,1.41f))*(1-ease(trunk,top*.25f+.67f,top*.25f+1.19f));
    return close*(1-front*fmaxf(mask,stem));
}
static void yam_woods(void) {
    yam_geo->faded=0;
    for(int k=0;k<yam_tree_count;k++) {
        const YamPlant *s=yam_plantings+k;
        YamWood *w=yam_geo->woods+k;
        Pt a=w->at;
        float mid=w->size*(s->narrow?2.22f:2.88f);
        if(!air_visible(a.x,a.y+mid,a.z,mid+.56f,64))continue;
        int alpha=(int)(255*yam_tree_opacity(a,w->size,s->narrow)+.5f);
        if(alpha>=254)wood_geometry(w->mesh,GROVE_WOOD);
        else if(alpha>1) {
            if(yam_geo->faded>=48)continue;
            int n=yam_geo->faded++;
            yam_geo->fade[n].id=k;
            yam_geo->fade[n].alpha=alpha;
        }
    }
}

static void yam_foreground(void) {
    t3d_fog_set_enabled(true);
    rdpq_mode_fog(RDPQ_FOG_STANDARD);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY_CONST);
    rdpq_mode_zbuf(true,false);
    light_texture(true);
    light_ink(light.leaf,light.leaf_shade);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    wood_material(GROVE_WOOD);
    for(int i=0;i<yam_geo->faded;i++) {
        rdpq_set_fog_color(light_rgba(light.fog,yam_geo->fade[i].alpha));
        wood_geometry(yam_geo->woods[yam_geo->fade[i].id].mesh,GROVE_WOOD);
    }
    atlas_end();
    rdpq_set_fog_color(light_rgba(light.fog,255));
    rdpq_mode_blender(0);
    rdpq_mode_fog(0);
    rdpq_mode_zbuf(true,true);
    t3d_fog_set_enabled(false);
}

static void yam_garden(const Yambera *y) {
    // The same roots drive the contact shadows and both water passes.
    float min_z=eye_z-16.f,max_z=eye_z+16.f;
    for(int k=0;k<yam_tree_count;k++) {
        const YamPlant *s=yam_plantings+k;
        if(s->z<min_z)continue;
        if(s->z>max_z)break;
        YamWood *tree=yam_geo->woods+k;
        Pt a=tree->at;
        if(yam_sq(a.x-eye_x,a.z-eye_z)>225 || !air_visible(a.x,a.y,a.z,1.55f,15))continue;
        float w=tree->size*(s->narrow?.81f:1.29f)*yam_tree_opacity(a,tree->size,s->narrow);
        if(w>.08f)yam_shadow(a.x,a.z,w,.83f*w,0x527230);
    }
    if(air_visible(58,1,97,1.4f,15))yam_shadow(58,97.19f,1.06f,.61f,0x5a7837);
    int left=(int)(eye_x*.25f)-8,top=(int)(eye_z*.25f)-8;
    for(int j=top<0?0:top;j<30 && j<=top+16;j++)
    for(int i=left<0?0:left;i<30 && i<=left+16;i++) {
        float x=i*4+2,z=j*4+2;
        float dist=yam_sq(x-eye_x,z-eye_z);
        if(dist>31*31 || !air_visible(x,2,z,4.1f,28))continue;
        int b=yam_block(i,j);
        if(b==0x5c) {
            float u=x-1,v=z-1;
            dig_glint(u,yam_height(u,v)+.22f+.056f*wave_sin(3.9f*clock_s+i),v,1,i,false);
        }
        if(b==4 || b==0x1a || b==5 || (b>=0x69 && b<=0x70 && b!=0x6a)) {
            int count=b==5?6:(b==4?2:4);
            // Keep the yellow TM visible from both approaches.
            bool island=i==14 && j==21;
            if(island)count=2;
            if(dist>13*13)count=(count+1)/2;
            for(int k=0;k<count;k++) {
                unsigned t=yam_hash(i+11*k,j);
                float a=x-1.42f+(t&15)*.19f,d=z-1.42f+((t>>6)&15)*.19f;
                // Leave a small clearing under the Nidoran. The short
                // flowers still ring the pair when the camera goes low.
                if(a>40 && a<48 && d>56 && d<62 &&
                   (yam_sq(a-43,d-59)<1.74f || yam_sq(a-45,d-59)<1.74f))continue;
                if(island)yam_sprays(x-1.24f,z-1.42f+k*.76f,true,.77f);
                else yam_sprays(a,d,b!=5,b==5?1.37f:1.06f);
            }
        }
    }
    yam_dyna(y);
    yam_orchard(y);
    if(!y->found && air_visible(59,1,85,1,40)) {
        const YamSpot *tm=yam_spots+YAM_DISC;
        float h=yam_height(tm->x,tm->z);
        yam_shadow(tm->x,tm->z,.216f,.176f,0x405c2c);
        pickup_model(tm->x,h+.287f+.027f*wave_sin(3.4f*clock_s),tm->z,1,BAG_TM_CALM_MIND);
    }
    if(air_visible(10,4,22,4,40)) {
        float h=yam_height(10,20);
        yam_face(0,0,P(8,h+.01f,20),P(12,h+.01f,20),P(12,h,22),P(8,h,22),0xffffff,0xf1fdce);
        yam_front(11,32,8,h-1.35f,22,4,1.35f,0xf9e6b2);
    }
    // Rustic arbors at the mountain path and the entrance to the garden.
    for(int row=0;row<2;row++) {
        float z=row?55:23,h=yam_height(54,z);
        if(!air_visible(54,h+1.5f,z,4.5f,48))continue;
        for(int k=-1;k<=1;k+=2) {
            float x=54+k*3.06f;
            box(x-.23f,h-.08f,z-.23f,.46f,3.67f,.46f,0xa77743);
            box(x-.37f,h-.12f,z-.37f,.74f,.73f,.74f,0x8c8175);
        }
        box(50,h+3.31f,z-.31f,8,.43f,.62f,0x734630);
        for(int k=0;k<9;k++) {
            float x=50.3f+k*.91f;
            box(x,h+3.66f,z-.8f,.25f,.19f,1.6f,0x9a673b);
            if(k%3==1)yam_sprays(x,z+.35f,true,.88f);
        }
    }
}

// Tiny hillside houses outside the playable boundary. Their walls and
// ridges use the town materials even when viewed from the far bank.
static void yam_hamlet(float x,float y,float z,unsigned seed) {
    float w=2.72f+.16f*(seed&3),rise=1.92f+(seed%3)*.35f,top=y+5+(seed&1);
    float a=x-w,b=x+w,f=z+2.52f,n=z-2.52f;
    Color shade_side=0xcbb29e;
    yam_cluster(x,top-1,z,6.5f);
    int ink=1,tile=(seed&4)?32:0;
    for(int k=0;k<2;k++) {
        float v=top-2.8f*k;
        yam_front(ink,0,a,v-2.81f,f,b-a,2.81f,0xfff3d4);
        for(int j=0;j<2;j++) {
            float side=j?b:a;
            yam_face(ink,32,P(side,v,n),P(side,v,f),P(side,v-2.81f,f),P(side,v-2.81f,n),shade_side,shade_side);
        }
    }
    yam_face(4,tile,P(a,top+rise,z),P(b,top+rise,z),P(b+.17f,top,f+.24f),P(a-.17f,top,f+.24f),0xffebcc,0xdcc3a9);
    yam_face(4,tile,P(a,top+rise,z),P(b,top+rise,z),P(b+.17f,top,n-.14f),P(a-.17f,top,n-.14f),0xcdc4c0,0xc1927c);
    for(int j=0;j<2;j++) {
        float side=j?b:a;
        Pt peak=P(side,top+rise,z);
        yam_face(14,32,peak,peak,P(side,top,f),P(side,top,n),0xffdfbe,0xbf9177);
    }
}
static void yam_bake_roofs(void) {
    // Faceted evergreen clumps between the outlying roof lines.
    for(int side=0;side<2;side++)for(int i=-5;i<15;i++) {
        unsigned h=yam_hash(i,side);
        float u=i*8,x=side?-9:u,z=side?u:-9;
        yam_cluster(x,8,z,23);
        Pt a=side?P(0,-.7f,z):P(x,-.7f,0),b=side?P(0,-.7f,z+8):P(x+8,-.7f,0);
        Pt c=side?P(-19,10,z+8):P(x+8,10,-19),d=side?P(-19,10,z):P(x,10,-19);
        Pt l=side?P(-42,18,z):P(x,18,-42),m=side?P(-42,18,z+8):P(x+8,18,-42);
        yam_face(7,0,d,c,b,a,0xa4e296,0xb7cd9a);
        yam_face(7,0,l,m,c,d,0x83bac0,0xaac385);
        for(int j=0;j<3;j++) {
            float q=side?(-5-j*7.f):u,r=side?u:(-5-j*7.f);
            float height=3.1f+j*3.7f;
            float k=(h>>(j*3))&3;
            Pt u0=P(q-2,height,r-2),u1=P(q+10,height,r-2);
            Pt u2=P(q+10,height,r+10),u3=P(q-2,height,r+10);
            Pt top=P(q+3,height+4.48f+k,r+4);
            Color tone=shade(0xb4e7ac,222+(int)k*9);
            yam_face(7,0,top,top,u3,u2,tone,0x558467);
            yam_face(7,0,top,top,u2,u1,tone,0x77a393);
            yam_face(7,0,top,top,u1,u0,tone,0x7da883);
            yam_face(7,0,top,top,u0,u3,tone,0x93b07c);
        }
        if((side && i>=0) || (!side && i>=-2 && i<7)) {
            float wx=side?-19:u+4,wz=side?u+4:-19;
            float r=side?-34:u+4,s=side?u+4:-34;
            yam_hamlet(wx+(h&3)*.63f,10.34f,wz+((h>>8)&3)*.57f,h);
            if(i%3)yam_hamlet(r+2,15.8f,s+1.61f,h>>8);
        }
    }
}
