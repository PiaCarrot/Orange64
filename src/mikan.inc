// Near the bathhouse the shore exporter paints the path up the middle
// of a narrow sand bank. Sink just that bank into the water pass, keep
// both beaches, and let the wooden deck carry the feet and contact shade.
#pragma GCC push_options
#pragma GCC optimize ("Os")
static bool bridge_bank(int u,int v) {
    if(!has_spring_bridge())return false;
    SpringBridge b=spring_bridge();
    return u>=b.x-2 && u<=b.x+2 && v>b.north && v<b.north+b.length;
}
static float spring_bay(SpringBridge b,float d) {
    if(d<0)return 1.094f+.13f*d; // steps down towards Cissy's garden
    if(d>=b.length)return 1.094f;
    float f=d/b.length;
    return 1.094f+4.16f*f*(1-f);
}
static float spring_deck(float x,float z) {
    if(!has_spring_bridge())return -1;
    SpringBridge b=spring_bridge();
    float d=z-b.north;
    if(fabsf(x-b.x)>2 || d<(field_district==DIST_THICKET?-2:0) || d>b.length+2)return -1;
    if(d<0)return spring_bay(b,d);
    int k=(int)d&~3;
    float a=spring_bay(b,k);
    return a+.25f*(d-k)*(spring_bay(b,k+4)-a);
}
#pragma GCC pop_options
