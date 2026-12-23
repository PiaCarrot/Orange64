// Paths with a recognizable shape need more than a single traveling
// stamp. Positions stay in world space so views from both teams work.
static bool particle_motif(const ParticleShot *s) {
    int m=s->move,tick=s->tick;
    float t=s->time;
    float fade=ease(t,.02f,.135f)*(1-ease(t,.81f,.999f));
    float size=s->size;
    Pt a=s->launch,b=s->to;
    Pt face=facing_point(b,0,0,s->front+.04f);
    switch(m) {
        case BD_ABSORB:case BD_MEGA_DRAIN:case BD_GIGA_DRAIN:case BD_LEECH_LIFE:
        case BD_DRAIN_PUNCH: {
            int mask=particle_find(149);
            bool poison=m==BD_LEECH_LIFE;
            Color shell=poison?0xe43058:0x41f552;
            Color core=poison?0xffe284:0xe8ff8e;
            Pt dest=facing_point(s->from,0,0,s->near);
            int n=m==BD_GIGA_DRAIN?14:m==BD_MEGA_DRAIN?11:8;
            for(int pass=0;pass<2;pass++) {
                particle_bind(mask<0?0:mask,tick);
                for(int i=0;i<n;i++) {
                    float q=(t-.45f*i/n)*1.95f;
                    if(q<=0 || q>=1)continue;
                    float u=ease(q,0,1);
                    float side=sinf(q*3.141593f)*(.51f+.27f*sinf(4*i));
                    Pt p=facing_point(line_point(face,dest,u),side*cosf(q*7+i*2.4f),side*sinf(q*7+i*2.4f),0);
                    float w=(pass?.21f:.35f)*fade;
                    if(mask>=0)particle_ring(p,w*.5f,t+i,pass?core:shell,.95f);
                    else particle_card(p,w,w,1.44f*i,pass?core:shell,.95f);
                }
            }
            return true;
        }
        case BD_TAIL_WHIP: {
            Pt tail=facing_point(s->from,-s->dir*.36f*s->caster,0,s->near);
            particle_bind(0,tick);
            for(int j=-1;j<=1;j+=2) {
                float k=unit_cycle(4*t);
                Pt c=facing_point(tail,j*(.2f+.52f*k),-.20f+.24f*k,0);
                particle_card(c,.54f,.31f,j>0?.25f:2.90f,0xffe680,fade*(1-k));
            }
            return true;
        }
        case BD_WRAP:case BD_BIND:case BD_CONSTRICT:case BD_WRING_OUT: {
            // A short spark at each tightening beat. The solid coils
            // are drawn with the stage before the translucent pass.
            particle_bind(0,tick);
            for(int i=0;i<4;i++) {
                float v=unit_cycle(t*3+i*.25f);
                if(t<.34f)continue;
                Pt p=facing_point(face,(i&1?1:-1)*size*(.37f+v*.21f),
                                  (i&2?1:-1)*size*.21f,0);
                float k=size*.33f*(1-v);
                particle_card(p,k,k,t*5,0xfffaab,fade*(1-v));
            }
            return true;
        }
        case BD_GROWL:case BD_ROAR:case BD_SCREECH:case BD_SUPERSONIC:case BD_SONICBOOM:
        case BD_HYPER_VOICE:case BD_UPROAR:case BD_GUST:case BD_WHIRLWIND: {
            int arc=-1;
            for(int i=0;i<emit.cue.count;i++)if(arc_texture(emit.layers[i].key)) {arc=i;break;}
            if(arc<0)arc=0;
            particle_bind(arc,tick);
            Color c=m==BD_GROWL?0xffaf3d:m==BD_HYPER_VOICE?0x95eaff:m==BD_ROAR?0xff3929:0xe1ffff;
            bool wind=m==BD_GUST || m==BD_WHIRLWIND;
            for(int i=0;i<5;i++) {
                float u=(t-.087f*i)*1.64f;
                if(u<=0 || u>=1)continue;
                Pt p=line_point(a,face,u);
                float w=(.22f+.33f*u+.06f*cosf(i*1.62f))*fade;
                if(wind) {
                    p=facing_point(p,.31f*cosf(9*t+i),.14f+.42f*sinf(9*t+i),0);
                    particle_stamp(arc,tick,p,w*2.3f,t*21,c,fade);
                } else {
                    particle_ring(p,w,u*5,c,fade);
                    particle_ring(p,w*.94f,u*5,0xfffacc,fade);
                }
            }
            return true;
        }
        case BD_SING:case BD_PERISH_SONG:case BD_HEAL_BELL: {
            int mask=particle_find(93);
            if(mask<0)return false;
            particle_bind(mask,tick/3);
            static const Color notes[]={0xffd03a,0xff8fdc,0x86f7ff,0xe5ff43};
            for(int i=0;i<6;i++) {
                float u=(t-i*.072f)*1.56f;
                if(u<=0 || u>=1)continue;
                float v=6.28f*u+i*2.4f;
                Pt p=facing_point(line_point(a,face,u),.29f*cosf(v),.34f+.34f*sinf(v),.09f);
                float w=(.44f+.25f*u)*fade;
                particle_card(facing_point(p,.01f,-.037f,0),w,w,.26f*sinf(v),0x462961,.88f);
                particle_card(p,w,w,.26f*sinf(v),notes[i&3],1);
            }
            return true;
        }
        case BD_SWIFT:case BD_ATTRACT:case BD_LOVELY_KISS:case BD_SWEET_KISS: {
            bool stars=m==BD_SWIFT;
            int mask=stars?particle_find(195):m==BD_ATTRACT?0:2;
            if(mask<0)return false;
            particle_bind(mask,tick);
            int n=stars?7:4;
            for(int i=0;i<n;i++) {
                float u=(t-.47f*i/n)*1.77f;
                if(u<=0 || u>=1)continue;
                float v=u*(1-u);
                Pt p=facing_point(line_point(a,face,u),v*.63f*cosf(2.41f*i),v*(1.08f+1.93f*sinf(i*4.3f)),0);
                float w=(stars?.44f:.68f)*fade;
                float angle=stars?t*12+i*1.13f:.33f*sinf(14*t+i);
                particle_card(p,w*1.2f,w*1.2f,angle,stars?0xf49012:0xb91d69,.89f);
                particle_card(p,w,w,angle,stars?0xffec54:0xff78bf,1);
            }
            return true;
        }
        case BD_ICE_PUNCH:case BD_FIRE_PUNCH:case BD_THUNDERPUNCH: {
            if(t>.37f)particle_hit(s);
            int mask=m==BD_THUNDERPUNCH?2:0;
            Color hue=m==BD_ICE_PUNCH?0x92faff:m==BD_FIRE_PUNCH?0xff641a:0xfff232;
            float k=ease(t,.12f,.56f)*(1-ease(t,.62f,.91f));
            Pt palm=line_point(a,face,ease(t,.38f,.73f));
            particle_bind(mask,tick);
            for(int i=0;i<5;i++) {
                float v=1.256637f*i+t*12;
                Pt p=facing_point(palm,.225f*k*cosf(v),.225f*k*sinf(v),.04f);
                particle_card(p,.57f*k,.57f*k,v,hue,k);
                particle_card(p,.32f*k,.32f*k,v,0xffffbf,k);
            }
            return true;
        }
        case BD_LEER: {
            Color tone=0xff4423;
            int spiral=particle_find(156);
            int mask=spiral>=0?spiral:1;
            Pt focus=facing_point(s->from,0,s->head*.55f,s->near+.04f);
            particle_bind(mask,tick);
            for(int i=-1;i<=1;i+=2) {
                float w=(.42f+.28f*sinf(11*t))*fade;
                Pt eye=facing_point(focus,i*.13f*s->caster,0,0);
                particle_card(eye,1.5f*w,w,0,tone,1);
                particle_card(eye,w,w*.43f,0,0xffffc3,1);
            }
            for(int i=0;i<4;i++) {
                float v=unit_cycle(t*1.64f+i*.25f);
                Pt p=line_point(focus,face,v);
                particle_strip(p,line_point(focus,face,fminf(v+.34f,1)),.10f,.11f,tone,fade,false);
            }
            return true;
        }
        case BD_BLIZZARD:case BD_POWDER_SNOW:case BD_ICY_WIND:
        case BD_SLEEP_POWDER:case BD_POISONPOWDER:case BD_COTTON_SPORE:case BD_STUN_SPORE:
        case BD_SMOKESCREEN:case BD_SPORE:case BD_SMOG:case BD_POISON_GAS:case BD_SAND_ATTACK: {
            bool snow=m==BD_BLIZZARD || m==BD_POWDER_SNOW || m==BD_ICY_WIND;
            int p=snow?particle_find(29):particle_find(76);
            if(p<0)p=0;
            Color c=snow?0xc4faff:m==BD_SLEEP_POWDER?0x61d4ff:m==BD_SAND_ATTACK?0xd8aa58:
                m==BD_SMOKESCREEN?0x434267:m==BD_STUN_SPORE?0xffc52b:
                m==BD_SPORE || m==BD_COTTON_SPORE?0xf6ffd0:0xbe59ea;
            particle_bind(p,tick);
            for(int i=0;i<19;i++) {
                float u=unit_cycle((snow?2.9f:1.6f)*t+i*.381966f);
                float angle=i*2.4f+t*5;
                float spread=u*(.42f+.11f*(i&3));
                Pt pt=facing_point(line_point(a,face,u),spread*cosf(angle),
                                  spread*(.45f+sinf(angle))+.67f*u*(1-u),.34f*u*cosf(i*2));
                float w=(snow?.145f+.22f*u:.20f+.53f*u)*fade;
                particle_card(pt,w,w,angle,c,fade);
                if((i&3)==0)particle_card(pt,w*.69f,w*.69f,angle,c,.83f*fade);
            }
            return true;
        }
        case BD_POISON_STING:case BD_PIN_MISSILE:case BD_TWINEEDLE: {
            Color c=m==BD_POISON_STING?0xc066ef:0xffef99;
            particle_bind(0,tick);
            for(int i=0;i<4;i++) {
                float v=(t-.105f*i)*1.80f;
                if(v<=0 || v>=1)continue;
                Pt q=line_point(a,face,v),r=line_point(a,face,fminf(v+.29f,1));
                float y=.094f*(i-1);
                q.y+=y;r.y+=y;
                particle_strip(q,r,.17f,.11f,c,1,false);
                particle_strip(q,r,.08f,.07f,0xfffee9,1,false);
            }
            if(t>.51f)particle_hit(s);
            return true;
        }
        default:return false;
    }
}
