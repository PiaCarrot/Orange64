// The 32 x 19 palm silhouette in the original Team Protostar card.
// Draw only the ink and let the seabed keep moving behind the letters.
static void studio_card(float t) {
    static const uint32_t palms[]={
        0x000e3800,0x001f7c00,0x003fe600,0x0c63f318,0x3047f906,
        0x500ff805,0x0019ec00,0x0013b400,0x03431160,0x07e303f0,
        0x0d8300d8,0x0883c088,0x008ffc80,0x80ffff80,0x70ffff87,
        0x41ffffc1,0x03ffffe0,0x07fffff0,0x07fffff0
    };
    float alpha=smooth_unit((t+6.12f)*.81f)*(1-smooth_unit((t+2.1f)*.76f));
    if(alpha<=0)return;
    uint16_t amber[16],pearl[16],shadow[16];
    text_palette(amber,RGB(0x02152a),RGB(0xffbc58));
    text_palette(pearl,RGB(0x02152a),RGB(0xfff5cb));
    int intensity=15*alpha+.5f;
    for(int j=0;j<19;j++) {
        text_palette(shadow,pearl[intensity],amber[intensity]);
        for(int i=0;i<32;i++)if((palms[j]>>(31-i))&1)
            fill(128+i*2,68+j*2,2,2,shadow[(j*15)/18]);
    }
    const char *titles[]={"TEAM PROTOSTAR","PRESENTS"};
    for(int row=0;row<2;row++) {
        const char *p=titles[row];
        int gap=row?5:2,size=row?1:2,baseline=row?151:132;
        int x=160-(text_width(p,true)*size+gap*((int)strlen(p)-1))/2;
        uint16_t pen[16];
        text_palette(pen,RGB(0x041a32),row?amber[intensity]:pearl[intensity]);
        for(;*p;p++) {
            if(*p==' ') {x+=gap+size*text_width(" ",true);continue;}
            const Glyph *g=glyph(*p,true);
            const uint8_t *mask=(const uint8_t *)dialogue_font+g->offset;
            for(int j=0;j<g->h;j++)for(int i=0;i<g->w;i++) {
                unsigned a=coverage(mask,j*g->w+i);
                if(a)fill(x+size*(g->left+i),baseline+size*(g->top+j),size,size,pen[a]);
            }
            x+=size*g->advance+gap;
        }
    }
    fill(91,147,14,1,amber[intensity]);
    fill(215,147,14,1,amber[intensity]);
}

void hud_film(surface_t *frame,const TitleFilm *film,bool saved) {
    fb=frame->buffer;
    float t=film->t;
    if(t<0)studio_card(t);
    if(t<TITLE_START+.65f || film->launch>=0)return;
    t-=TITLE_START;
    if(!saved) {
        uint16_t ink[16];
        text_palette(ink,PAGE,GILT);
        unsigned pulse=(int)(7.5f+7.48f*sinf(4*t));
        round_rect(120,176,80,19,TAB);
        story_center(150,179,"Press",TAB,ink[pulse],true);
        ui_button(181,179,'A',TAB,ink[pulse]);
    }
    if(t>=1.8f || saved) {
        const char *hint="L  Games      Z  Field test      R  Practice      C-Up  Yambera";
        int half=(text_width(hint,false)+19)/2;
        round_rect(160-half,209,half*2,16,TAB);
        story_center(160,213,hint,TAB,RGB(0xd0f4ff),false);
    }
}
