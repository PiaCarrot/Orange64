#include "conch_mesh.inc"

static void conch(float x,float y,float z,float size,bool held) {
    submit();
    // Lift the same object into the palm. Its opening faces the beach path,
    // with the spire tipped away from the player.
    float unit=.004f*size;
    const uint8_t *p=conch_faces;
    for(int k=0;*p;) {
        int n=*p++,t=*p++;
        for(int i=0;i<n;i++,k++) {
            vertex(P(x+conch_points[k].x*unit,y+conch_points[k].y*unit,z+conch_points[k].z*unit),
                   conch_ink[conch_points[k].color]);
        }
        for(int i=0;i<t;i++,p+=3)face(p[0],p[1],p[2]);
        submit();
    }
    if(!held) {
        char ground=ground_at(x,z);
        bool beach=ground==':',pool=wet(ground);
        float floor=field_height(x,z);
        disc(x-.044f,floor+.018f,z+.045f,.345f,.207f,pool?0x399eaf:beach?0xc6945e:0x50843e);
        disc(x-.082f,floor+.028f,z+.058f,.234f,.143f,pool?0x287698:beach?0xa7714d:0x33643b);
    }
}
