// The VS bitmap and Rocket scanlines share the dormant HUD
// scratch space for a single 800-byte DMA, never a second scene buffer.
enum { CARD_BYTES=800, VS_WHITE=0xffff, VS_RED=0xb001, VS_INK=1 };
static const uint8_t *match_mark(bool rocket) {
    bool valid;
    uint32_t *tag=(uint32_t *)scene_command_pixels(&valid);
    uint8_t *data=(uint8_t *)tag+16;
    uint32_t key=0x49575653u+rocket;
    if(!valid || *tag!=key) {
        pi_addr_t rom=dfs_rom_addr("versus.bin");
        assert(rom);
        *tag=key;
        data_cache_hit_invalidate(data,CARD_BYTES);
        dma_read(data,rom+rocket*CARD_BYTES,CARD_BYTES);
    }
    return data;
}

static void match_letters(int x,int y,int shine) {
    const uint8_t *mark=match_mark(false);
    const uint16_t *palette=(const uint16_t *)mark;
    const uint8_t *bitmap=mark+16;
    for(int pass=0;pass<2;pass++)for(int j=0;j<32;j++)for(int i=0;i<48;i++) {
        int pixel=bitmap[12*j+i/4]>>(6-2*(i&3))&3;
        if(!pixel)continue;
        if(!pass) {
            fill(x+2*i-1,y+2*j+1,4,5,RGB(0x14233e));
            continue;
        }
        uint16_t color=palette[pixel];
        if(pixel!=3 && abs(i+j/3-shine)<4)color=pixel==1?VS_WHITE:RGB(0xffe455);
        fill(x+2*i,y+2*j,2,2,color);
    }
}

static void match_team(const Party *party,const char *name,int x,int y) {
    // Keep paired trainers and long custom names inside the sloped rim.
    enum { SPACE=130 };
    int width=text_width(name,true);
    if(width>SPACE)width=text_width(name,false);
    if(width>SPACE)width=SPACE;
    member_name(x-width/2,y+1,width,name,RGB(0x152439),VS_WHITE);
    for(int i=0;i<PARTY_CAPACITY;i++) {
        const PartyMon *m=party_peek(party,i);
        uint16_t edge=m?VS_INK:RGB(0x9cacbc);
        bool live=m && (m->bytes[PM_HP] || m->bytes[PM_HP+1]) && !party_is_egg(m);
        int cx=x-35+14*i,cy=y+22;
        for(int j=-5;j<=5;j++) {
            int half=abs(j)==5?2:abs(j)==4?3:abs(j)==3?4:5;
            fill(cx-half,cy+j,half*2+1,1,edge);
            if(j || !m)fill(cx-half+1,cy+j,half*2-1,1,
                m && j<0?(live?RGB(0xf01818):RGB(0x646777)):m?VS_WHITE:RGB(0x283b51));
        }
        if(m) {
            fill(cx-2,cy-1,5,3,edge);fill(cx-1,cy-2,3,5,edge);
            fill(cx-1,cy,3,1,VS_WHITE);fill(cx,cy-1,1,3,VS_WHITE);
        }
    }
}

static void match_cut(float t) {
    // Nineteen GBC frames trace the slash, bright tip first. The field
    // then closes on the cut from both sides, one tile band at a time.
    int steps=(int)(t*60);
    int reach=(steps+1)*13;
    int spread=(int)((t-.31f)*1380);
    for(int y=239;y>=0;y--) {
        int x=279-y;
        if(239-y>=reach)break;
        if(spread>0)fill(x-spread,y,2*spread+1,1,VS_WHITE);
        fill(x-3,y,7,1,VS_RED);
        if(239-y>reach-15)fill(x-2,y,5,1,VS_WHITE);
    }
}

static void match_versus(const Adventure *a,float t) {
    const Duel *d=&a->duel;
    float slide=smooth_unit((t-1.01f)/.31f);
    int offset=(int)(45*(1-slide));
    if(slide>0) {
        for(int i=0;i<2;i++) {
            int y=184+offset;
            uint16_t rim=i?RGB(0x58deff):RGB(0xffb42b);
            for(int j=0;j<43;j++) {
                int width=i?143+j/2:163-j/2;
                fill(i?320-width:0,y+j,width,1,j<2?rim:RGB(0x152439));
            }
        }
        // Skip drawing text offscreen. Trainer names and live party counts
        // first appear as the ribbons reach the bottom letterbox.
        if(offset<=5) {
            match_team(d->battle.party,d->player,77,191+offset);
            match_team(d->battle.enemy,d->trainer->name,242,191+offset);
        }
    }
    if(t>=1.61f) {
        static const int8_t shake[]={4,-4,2,-2,0};
        int hit=(int)((t-1.61f)*48);
        int jolt=hit<5?shake[hit]:0;
        // With two opponents move the impact down the slash, clear of both faces.
        bool pair=d->trainer->partner_class!=0;
        match_letters(pair?97:112,(pair?114:87)+jolt,(int)((t-1.81f)*114));
    }
}

// DMA one pair of fixed-point edges per line. The two rounded boundaries
// need fractional coverage, but most of the logo is a few solid spans.
static uint16_t rocket_dim(uint16_t ink,int k) {
    return (((ink&0xf800)*k>>8)&0xf800) | (((ink&0x7c0)*k>>8)&0x7c0) |
           (((ink&0x3e)*k>>8)&0x3e) | 1;
}

static void rocket_span(int y,int start,int end,int shine,uint16_t ink,int fade) {
    int a=(start+255)>>8,b=end>>8;
    fill(76+a,40+y,b-a,1,ink);
    if(shine>=a-20 && shine<b+20) {
        static const uint8_t w[]={20,12,6,2};
        static const uint16_t c[]={RGB(0xf7181c),RGB(0xff352b),RGB(0xff6043),RGB(0xffaf83)};
        for(int i=0;i<4;i++) {
            int l=shine-w[i],r=shine+w[i];
            if(l<a)l=a;
            if(r>b)r=b;
            if(l<r)fill(76+l,40+y,r-l,1,rocket_dim(c[i],fade));
        }
    }
    uint16_t *line=fb+320*(40+y)+76;
    if(start&255)line[a-1]=rocket_dim(line[a],256-(start&255));
    if(end&255)line[b]=rocket_dim(line[b-1],end&255);
}

static void match_rocket(float t) {
    if(t<DUEL_ROCKET_CUT) {
        // Walk the 20x18 border clockwise, then step inward.
        int cells=15*(1+(int)(t*60));
        for(int i=0;i<9 && cells>0;i++) {
            int x=i,y=i;
            for(int side=0;side<4 && cells>0;side++) {
                int len=(side&1?17:19)-2*i;
                for(int j=0;j<len && cells>0;j++,cells--) {
                    fill(x*16,y*240/18,16,(y+1)*240/18-y*240/18,VS_INK);
                    x+=(side==0)-(side==2);
                    y+=(side==1)-(side==3);
                }
            }
        }
        return;
    }
    const uint16_t *edge=(const uint16_t *)match_mark(true);
    int rows=1+(int)((t-DUEL_ROCKET_CUT)*348);
    int fade=(int)(256*(1-smooth_unit((t-1.32f)/.22f)));
    int shine=(int)((t-.84f)*560)-25;
    fill(0,0,320,240,VS_INK);
    int stem=edge[0];
    for(int y=0;y<rows && y<160;y++) {
        int left=edge[2*y],right=edge[2*y+1];
        uint16_t red=((30-y/24)<<11) | (y<78?0x85:0x43);
        uint16_t ink=rocket_dim(rows-y<=2?RGB(0xff6454):red,fade);
        int gleam=shine-y/2;
        rocket_span(y,0,left==stem?right:stem,gleam,ink,fade);
        if(left!=stem)rocket_span(y,left,right,gleam,ink,fade);
    }
}

void hud_versus(surface_t *frame,const Adventure *a,float age) {
    unsigned card=duel_card(a->duel.trainer);
    fb=CachedAddr(frame->buffer);
    if(card==DUEL_VS) {
        if(age<DUEL_VS_CUT)match_cut(age);
        else match_versus(a,age);
    } else if(card==DUEL_ROCKET)match_rocket(age);
    else {
        // PokeBallTransition's 16x16 mask precedes the original rotating
        // or scattered tile wipe, based on the challenger's level.
        int size=3+(int)(9*smooth_unit(age/.33f));
        for(int y=0;y<16;y++) {
            unsigned bits=duel_ball_row(y);
            for(int x=0;x<16;x++)if(bits&(0x8000>>x))
                fill(160+size*(x-8),120+size*(y-8),size,size,age<.23f?VS_WHITE:VS_INK);
        }
    }
    data_cache_writeback_invalidate_all();
    fb=frame->buffer;
    if(card==DUEL_VS) {
        float alpha=smooth_unit((age-DUEL_VS_END+.29f)/.23f);
        if(age>=DUEL_VS_CUT && age<.74f)alpha=1-smooth_unit((age-DUEL_VS_CUT)/.22f);
        wash(frame,255,255,255,(int)(255*alpha));
        cinema_bars(frame,smooth_unit((age-.32f)/.24f));
    } else if(card==DUEL_BALL) {
        if(age>=DUEL_STAMP)hud_wipe(frame,a->transition,a->scatter,a->seed);
        else wash(frame,255,255,255,(int)(85*smooth_unit(age/.15f)*(1-smooth_unit((age-.17f)/.20f))));
    }
}
