// Warm cedar and paper screens continue from Cissy's chamber around
// the battle pool. A single 64x32 CI4 page supplies all the new faces.
#pragma GCC push_options
#pragma GCC optimize ("Os")
static void bath_wall(float x,float z,float u,float v,bool lantern) {
    float a=x+u,b=z+v;
    tex(SPRING_INK,0,0,32,32,P(x,5.16f,z),P(a,5.16f,b),P(a,-.48f,b),P(x,-.48f,z),
        0xe2bb94,0xfff8d9);
    gradient(P(x,11,z),P(a,11,b),P(a,5.16f,b),P(x,5.16f,z),0x171e38,0x5d3433);
    box(x-.133f,-.38f,z-.133f,.266f,5.62f,.266f,0xa33726);
    box(x-.16f,3.831f,z-.16f,.32f,.168f,.32f,0xf9ac4e);
    if(!lantern)return;
    // Hang the paper shade toward the interior, perpendicular to the
    // wall normal, leaving a visible gap between paper and wood.
    float l=x+.5f*u-.11f*v,r=z+.5f*v+.11f*u;
    box(l-.039f,3.16f,r-.039f,.078f,1.186f,.078f,0x452331);
    float ex=.092f*u,ez=.092f*v;
    tex(SPRING_INK,48,0,16,16,P(l-ex,3.37f,r-ez),P(l+ex,3.37f,r+ez),
        P(l+ex,2.252f,r+ez),P(l-ex,2.252f,r-ez),0xfffbd9,0xffecb6);
}

static void spring_fall(float x,float z,float w,float top,float bottom,float time,int offset) {
    // Split the falling sheet at a wrapped row in the source pool tile.
    IndoorTexture t=indoor_tex[IT_IS_POOL];
    int cut=((int)(time*29)+offset)&31;
    float seam=top-(top-bottom)*(cut/32.f);
    if(cut)tex(INDOOR_BASE+t.page,t.u,t.v+32-cut,32,cut,
        P(x-w,top,z),P(x+w,top,z),P(x+w,seam,z),P(x-w,seam,z),0xc4ffe8,0xc4ffe8);
    tex(INDOOR_BASE+t.page,t.u,t.v,32,32-cut,
        P(x-w,seam,z),P(x+w,seam,z),P(x+w,bottom,z),P(x-w,bottom,z),0xc4ffe8,0xc4ffe8);
}

static void spring_crest(float x,float z,float y,float w,float h) {
    tex(SPRING_INK,32,0,16,16,P(x-w,y+h,z),P(x+w,y+h,z),
        P(x+w,y,z),P(x-w,y,z),0xffedbb,0xffffff);
}
#pragma GCC pop_options
