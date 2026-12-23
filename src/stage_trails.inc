// Paths follow the same posed joints and clock as the lit 3D cores.
// Key numbers identify distinct masks in pbrfx.bin, not move numbers.
static bool particle_trail(const ParticleShot *s) {
    float t=s->time,hit=s->hit;
    Pt a=s->launch,b=s->to;
    float fade=ease(t,0,.09f)*(1-ease(t,hit,1.001f));
    int tick=s->tick;
    int m=s->move;
    if(m==BD_FLAMETHROWER || m==BD_EMBER) {
        bool small=m==BD_EMBER;
        float start=ease(t,hit-.18f,hit+.06f),end=ease(t,.025f,.37f);
        if(!small && end<=start)return true;
        particle_bind(0,tick);
        for(int j=0;j<(small?5:10);j++) {
            float u=small?(t-.064f*j)*1.57f:start+(end-start)*.11111f*j;
            if(u<0 || u>1.03f)continue;
            Pt p=line_point(a,b,u);
            if(small) {
                float k=u*(1-u);
                p.y+=k*(.84f+.63f*sinf(j*2.57f));
                p.x+=k*.72f*cosf(j*2.57f);
            } else p.y+=.092f*sinf(8.31f*u-17.5f*t);
            p=facing_point(p,0,.048f,.08f+.17f*u);
            float r=small?.46f:(.39f+.56f*u+.064f*sinf(55*t+2*j))*fade;
            particle_card(p,r*1.08f,r,.3f*sinf(t*15+j),0xff5b09,.96f);
            particle_card(p,r*.81f,r*.71f,-.31f,0xffe24d,.91f);
        }
        if(!small) {
            particle_bind(1,tick);
            particle_strip(line_point(a,b,start),line_point(a,b,end),.082f,.28f,0xffb526,.9f,false);
        }
    } else if(m==BD_WATER_GUN || m==BD_HYDRO_PUMP) {
        bool small=m==BD_WATER_GUN;
        float tail=ease(t,hit-.21f,hit+.04f),head=ease(t,.02f,.30f);
        if(head<=tail)return true;
        particle_bind(particle_find(109),tick);
        for(int j=0;j<11;j++) {
            float u=tail+(head-tail)*unit_cycle(t*2.8f+j*.090909f);
            Pt p=line_point(a,b,u);
            float mag=small?.102f:.226f;
            p.y+=(small?.99f:.44f)*u*(1-u);
            float v=t*42+j*2.4f;
            p=facing_point(p,mag*sinf(v),mag*cosf(v),mag);
            float width=mag*(1.61f+.83f*u);
            particle_card(p,width,width,v,0xd2fcff,fade);
        }
        particle_bind(small?3:0,tick);
        for(int j=0;j<6;j++) {
            float u=unit_cycle(t*1.46f+.343f*j);
            float angle=j*2.41f;
            float w=(.23f+.054f*sinf(j*1.4f))*fade;
            Pt p=facing_point(b,u*.65f*cosf(angle),.86f*u*sinf(angle),s->front);
            particle_card(p,w,w,angle,0x79deff,(1-u*u)*head);
        }
    } else if(m==BD_ICE_BEAM) {
        float tail=ease(t,hit-.097f,1),head=ease(t,.058f,.332f);
        Pt first=line_point(a,b,tail),last=line_point(a,b,head);
        if(head<=tail)return true;
        particle_bind(particle_find(122),tick);
        particle_strip(first,last,.31f,.38f,0x7aa8ff,.86f,true);
        particle_strip(first,last,.095f,.12f,0xedffff,1,true);
        particle_bind(0,tick);
        for(int j=0;j<8;j++) {
            float u=unit_cycle(t*2.15f+j*.125f);
            Pt p=facing_point(line_point(first,last,u),0,.16f*cosf(34*t+2*j),.12f);
            float w=(.198f+.12f*u)*fade;
            particle_card(p,w,w,j+t*5,0xdaffff,.94f);
        }
    } else if(m==BD_RAZOR_LEAF || (s->mesh==FX_LEAVES && particle_find(151)>=0)) {
        particle_bind(particle_find(151),tick);
        for(int i=0;i<10;i++) {
            float start=i*(hit*.054f);
            float u=ease(t,start+.10f,start+.42f);
            if(u<=0 || u>=1)continue;
            float angle=t*21+i*2.4f;
            Pt p=facing_point(line_point(a,b,u),.35f*cosf(angle),.62f*sinf(angle),.34f*cosf(i*7)+.23f);
            float k=fade*(.25f+.16f*fabsf(cosf(angle)));
            particle_card(p,.54f*fade,k,angle*.51f,0xffffff,1);
        }
    } else if(m==BD_THUNDERBOLT || m==BD_THUNDERSHOCK || m==BD_THUNDER_WAVE || m==BD_THUNDER) {
        float u=ease(t,.16f,.49f);
        Pt end=line_point(a,b,u);
        float w=(m==BD_THUNDERSHOCK?.22f:.38f)*fade;
        if(m==BD_THUNDER) {
            a=b;a.y+=3.95f;
            end=line_point(a,b,u);
        }
        int first=particle_find(30),second=particle_find(31);
        particle_bind(first,tick);
        for(int i=0;i<3;i++) {
            float v=i==0?0:i==1?.031f:-.031f;
            particle_strip(facing_point(a,0,v,0),facing_point(end,v,0,0),w,w*1.4f,0xffc525,1,false);
        }
        particle_bind(second,tick);
        for(int i=0;i<2;i++)particle_strip(a,end,w*.66f,w*1.03f,0xffff94,1,false);
        for(int j=0;j<2;j++) {
            float ng=(((int)(tick*.47f)+j*5)%8)*.7854f;
            Pt c=facing_point(b,0,0,s->front);
            Pt p=facing_point(c,s->size*.74f*cosf(ng),s->size*.74f*sinf(ng),0);
            particle_strip(c,p,.105f,.142f,0xffed17,u*fade,false);
        }
        int spark=particle_find(166);
        if(spark>=0) {
            particle_bind(spark,tick);
            float k=s->size*(1.12f+.12f*cosf(56*t))*u*fade;
            particle_card(facing_point(b,0,0,s->front),k,k,t*6,0xffdd0d,1);
        }
    } else if(m==BD_SHADOW_BALL) {
        float radius=.441f*ease(t,0,hit*.55f)*(1-ease(t,hit,1.001f));
        Pt p=facing_point(line_point(a,b,ease(t,hit*.55f,hit)),0,0,radius*.71f);
        particle_bind(2,tick);
        particle_card(p,radius*2,radius*2,t*12,0x100e22,1);
        particle_bind(3,tick);
        particle_ring(p,1.16f*radius,8*t,0x9d43ff,1);
        particle_bind(0,tick);
        particle_card(p,radius*2.21f,radius*2.21f,-14*t,0xea8eff,.97f);
        particle_card(p,radius*1.47f,radius*1.47f,t*9,0xa361fd,.86f);
    } else return false;
    return true;
}
