// Apply these local edits once to the partner's private model allocation.
// The normal and shiny materials and the expression track stay independent.
typedef struct {
    int16_t x,y,depth,vertical,width;
    uint8_t u,v;
} FaceEdit;
#include "young_lapras.inc"

static void partner_head_vertex(int16_t p[3],int16_t uv[2],int joint,int material) {
    if(joint!=16 && joint!=18)return;
    int first=joint==16?0:YOUNG_JAW;
    int end=joint==16?YOUNG_JAW:(int)(sizeof(young_lapras)/sizeof(*young_lapras));
    for(int i=first;i<end;i++) {
        const FaceEdit *f=young_lapras+i;
        if(f->x!=p[0] || f->y!=p[1])continue;
        p[0]=f->depth;p[1]=f->vertical;
        p[2]=p[2]<0?-f->width:f->width;
        if(material==10) {uv[0]=32*f->u;uv[1]=32*f->v;}
        return;
    }
}
static void partner_face(Batch *b) {
    // Only the first pair carries a joint number and vertex count.
    // Every pair in that run moves together, including duplicated seams.
    for(int i=0;i<b->paired;) {
        T3DVertPacked *pair=(T3DVertPacked *)(b->v+i);
        int joint=(pair->rgbaA&255)-VERTEX_TAG;
        int n=(pair->rgbaB&255)-VERTEX_TAG;
        if(joint==16 || joint==18)for(int j=0;j<n/2;j++) {
            partner_head_vertex(pair[j].posA,pair[j].stA,joint,b->material);
            partner_head_vertex(pair[j].posB,pair[j].stB,joint,b->material);
        }
        i+=n;
    }
    for(int i=b->paired;i<b->vertices;i++) {
        Vertex *v=b->v+i;
        int16_t pos[]={v->x,v->y,v->z},st[]={v->u,v->v};
        partner_head_vertex(pos,st,v->pad,b->material);
        v->x=pos[0];v->y=pos[1];v->z=pos[2];v->u=st[0];v->v=st[1];
    }
}

// The small, rounded dark iris and the two highlights are still readable
// at ride scale. Sample the local blue or violet from the active palette.
static void partner_eyes(uint16_t *data) {
    static const char mask[][21]={
        "   ......           ",
        "  .******..         ",
        "  *#####@@@*..      ",
        " .#####@@@@@@*.     ",
        " .####@@@@**@@*.    ",
        " *####@@@#%%#@@*.   ",
        " *####@@@#%%#@@@*.  ",
        " *####@@@#%%#@@@@*  ",
        " *####@@@@#%#@@@@*. ",
        " *####@@@@@#@@@@@@* ",
        " *####@@@@@@@@@@@@* ",
        " .####@@@@@@@@@@@@* ",
        " .####@@@@@@@@@@@@* ",
        " .#%###@@@@@@@=@@@* ",
        "  *%####@@===*#*@@* ",
        "  .%%###@=====#===* ",
        "   .*%%###*======*. ",
        "      ..*********.  "
    };
    const uint16_t ink=data[4];
    for(int j=9;j<26;j++)for(int i=5;i<31;i++)data[32*j+i]=ink;
    for(int j=0;j<18;j++)for(int i=0;i<20;i++) {
        uint16_t c;
        switch(mask[j][i]) {
        case '.':c=((ink>>1)&0x7bde)+0x808;break;
        case '*':c=0x10c9;break;
        case '#':c=0xfffb;break;
        case '@':c=0x1085;break;
        case '=':c=0x524d;break;
        case '%':c=0xd6bf;break;
        default:continue;
        }
        data[(j+8)*32+i+8]=c|1;
    }
    data_cache_hit_writeback(data,2048);
}
