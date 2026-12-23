// The Safari actions borrow the hand socket, berry and rock meshes.
// Both paths use the same release time as the trainer's overhand throw.
static void safari_prop(Pt p,bool bait,float size,float turn) {
    if(size<=0)return;
    if(!bait) {
        rolling_rock(p,.136f*size,turn,17,false);
        return;
    }
    float u=cosf(turn)*size,v=sinf(turn)*size;
    ripe_berry(p,.109f*size,0xf56c37);
    blade_leaf(facing_point(p,-.114f*v,.114f*u,0),.086f*size,turn+.42f,false);
    blade_leaf(facing_point(p,-.094f*u-.106f*v,-.094f*v+.106f*u,0),.068f*size,turn-.36f,false);
}

static void safari_cast(const Duel *d,const float release[3],float x,float z,DuelSize body) {
    float t=d->elapsed-duel_cast_delay(d);
    if(t<0)return;
    float span=duel_safari_flight(d);
    bool bait=d->battle.event.detail==BATTLE_BAIT;
    float radius=fminf(1.12f,body.height*body.shadow+.11f);
    // The landing mark stays independent of the little recoil hop.
    Pt end=P(origin_x+x-.47f*radius,bait?.12f:fmaxf(.23f,body.top*.47f),
             origin_z+z+.88f*radius);
    if(t<span) {
        float u=t/span;
        Pt start=P(origin_x+release[0],release[1],origin_z+release[2]);
        Pt p=line_point(start,end,u);
        p.y+=u*(1-u)*(bait?3.41f:1.65f);
        safari_prop(p,bait,1,u*(bait?6.283185f:9.424778f));
        disc(p.x,.013f,p.z,.101f,.076f,0x467141);
        return;
    }
    float age=t-span;
    if(bait) {
        // A soft bounce at the front paws and a few tiny crumbs.
        float k=ease(age,.21f,.51f);
        end.y+=.117f*fabsf(sinf(17*age))*(1-ease(age,0,.32f));
        safari_prop(end,true,1-k,age*2);
        if(k>0 && k<1)for(int i=0;i<5;i++) {
            float u=k*(.12f+.056f*i);
            Pt p=P(end.x+u*cosf(i*2.4f),end.y*(1-k)+k*(1-k)*(.68f+.13f*i),
                   end.z+u*sinf(i*2.4f));
            ripe_berry(p,.047f*(1-k*k),i&1?0xffdf79:0xea7946);
        }
    } else {
        float flash=1-ease(age,.043f,.19f);
        if(flash>0) {
            glint(end,.342f*flash,.33f,0xff9246);
            glint(facing_point(end,0,0,.033f),.204f*flash,.45f,0xfff5b4);
        }
        chips(end,age/.46f,.199f,17,false);
    }
}
