// A bath, its twin falls and the outdoor spring all borrow the little
// haze patch from the sky atlas. One alpha pass, no extra particle list
// or timer. Vertical billows tilt toward the lens in an overhead shot.
enum { SPRING_GARDEN, SPRING_HALL, SPRING_ARENA };
static __attribute__((noinline,optimize("Os"))) void bath_steam(int where,float seconds) {
    // All coordinates are in field units, relative to the bridge head,
    // the center of the rear wall, or the center of the battle ring.
    static const int16_t at[][4]={
        { 33, 27, 0,18}, {49,36,0,17}, {38,60,0,16}, {57,78,0,12},
        { 34, 14, 1, 9}, {74,66,-3,15}, {19,93,-3,10}, {49,142,-3,12},
        {  6,175, 3,14}, {45,217,7, 8},
        { 41, -95,-2,17}, {41,96,-2,18}, {84,30,-2,15}, {91,-48,-2,19},
    };
    int start=where==SPRING_GARDEN?0:where==SPRING_HALL?4:10;
    int end=where==SPRING_GARDEN?4:where==SPRING_HALL?10:14;
    float x0=where==SPRING_GARDEN?126:where==SPRING_HALL?origin_x+12.16f:origin_x;
    float z0=where==SPRING_GARDEN?26:origin_z;
    bool on=false;
    for(int i=start;i<end;i++)for(int side=-1;side<=1;side+=2) {
        float x=x0+side*.1f*at[i][0],z=z0+.1f*at[i][1];
        float scale=.1f*at[i][3],y=.1f*at[i][2];
        if(!in_frustum(x,y+scale,z,1.78f*scale,where==SPRING_HALL?.405f:VIEW_TAN))continue;
        float depth=ct*((eye_x-x)*sn+(eye_z-z)*cs)+st*(eye_y-y);
        if(depth<3 || depth>36)continue;
        if(!on) {
            submit();
            rdpq_mode_push();
            rdpq_mode_tlut(TLUT_NONE);
            rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
            rdpq_mode_zbuf(true,false);
            weather_texture(true);
            rdpq_mode_combiner(RDPQ_COMBINER1((0,0,0,SHADE),(TEX0,0,SHADE,0)));
            on=true;
        }
        int wisps=depth>10.5f || (where==SPRING_HALL && i!=8)?2:3;
        for(int j=0;j<wisps;j++) {
            float t=weather_phase(3+seconds*(.212f+.026f*(i&3))+.231f*i+.19f*side+j*(wisps==2?.5f:.3333f));
            float s=scale*(.348f+.852f*t);
            float puff=x+.41f*scale*wave_sin(3.72f*t+1.96f*i+j);
            float high=y+scale*(.126f+1.71f*t);
            float h=s*.86f,l=h*st;
            Pt top=P(puff-l*sn,high+h*ct,z-l*cs);
            Pt bot=P(puff+l*sn,high-h*ct,z+l*cs);
            int alpha=(int)(182*ease(depth,3,6)*ease(t,0,.22f)*(1-ease(t,.28f,1)));
            weather_quad(top,bot,s*cs,-s*sn,48,80,63,103,0xfff4ea,0xc5fcff,alpha);
        }
    }
    if(on) {
        submit();
        rdpq_mode_pop();
    }
}
