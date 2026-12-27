#include "block_lz4.h"
// PFX2. Short sequences unpack once on the first bind. Longer sequences
// still stream one raw frame per layer, shared across all targets.
// finish_display retires every reference before the next frame's DMA.
typedef struct {
    uint32_t page;
    uint16_t move;
    uint8_t kind,count,cam,hitcam,role,flags,ready,cut,delay,hold;
} ParticleCue;
typedef struct {
    uint16_t page16;
    uint8_t width,height,frames,format;
    uint8_t first[3],last[3];
    uint16_t key;
    uint8_t start,stop;
} ParticleLayer;
_Static_assert(sizeof(ParticleCue)==16 && sizeof(ParticleLayer)==16,"PFX2 records");
enum { PFX_PHASED=1,PFX_CONTACT,PFX_CAST,PFX_PRESS,PFX_AERIAL,PFX_TOSS };
// The largest allowed packet is 127 cache lines. Its in-place LZ4 margin
// of 32 + (packed bytes >> 8) rounds up to three more cache lines.
enum { PFX_PAGES=6,PFX_GROUP=4608,PFX_MARGIN=48,PFX_WORK=11264,
       PFX_INDEX=16*(BD_NUM_ATTACKS+2) };
static struct {
    ParticleCue cue;
    ParticleLayer layers[PFX_PAGES];
    uint8_t *pixels;
    unsigned length,atlas;
    pi_addr_t rom;
    uint16_t last,offset[PFX_PAGES];
    uint8_t step16[PFX_PAGES],packed[PFX_PAGES],loaded[PFX_PAGES];
    int bound;
} emit __attribute__((aligned(16)));

_Static_assert(STAGE_LAYER_OFFSET+PFX_WORK<=STAGE_LIMIT,"particle buffers outside stage");
static void particles_retire(void) {
    emit.last=0;
    emit.pixels=NULL;
}

static bool particle_read(void *dst,unsigned offset,unsigned n) {
    if(!emit.rom || (offset|n)&15 || offset>emit.length || n>emit.length-offset)return false;
    data_cache_hit_invalidate(dst,n);
    dma_wait_finished(dma_read_async(dst,emit.rom+offset,n));
    return true;
}

static bool particle_select(unsigned id) {
    if(!id || id>BD_NUM_ATTACKS)return false;
    if(!emit.rom) {
        int n=dfs_rom_size("pbrfx.bin");
        if(n<PFX_INDEX)return false;
        emit.length=n;
        emit.rom=dfs_rom_addr("pbrfx.bin");
        uint32_t header[4] __attribute__((aligned(16)));
        if(!particle_read(header,0,16) || header[0]!=0x50465832 ||
           header[1]!=((BD_NUM_ATTACKS+1)<<16|16) || header[3]!=emit.length ||
           header[2]<PFX_INDEX || header[2]>=emit.length || (header[2]&15)) {
            emit.rom=0;
            return false;
        }
        emit.atlas=header[2];
    }
    if(!emit.pixels) {
        uint8_t *mem=overworld_borrow(2,STAGE_LAYER_OFFSET+PFX_WORK);
        if(!mem)return false;
        emit.pixels=mem+STAGE_LAYER_OFFSET;
    }
    emit.bound=-1;
    if(emit.last==id)return emit.cue.move!=0;
    emit.last=0;
    ParticleCue *c=&emit.cue;
    if(!particle_read(c,16+16*id,16))return false;
    if(!c->move) {emit.last=id;return false;}
    if(c->count>PFX_PAGES || c->kind<PFX_PHASED || c->kind>PFX_TOSS)return false;
    if(c->count && (c->page<PFX_INDEX || c->page>emit.atlas-16*c->count ||
       !particle_read(emit.layers,c->page,16*c->count)))return false;
    unsigned used=0;
    for(int i=0;i<c->count;i++) {
        ParticleLayer *l=&emit.layers[i];
        unsigned size=(l->format&1)?l->width*l->height*2:l->width*l->height/2;
        // The upper seven key bits give the packed group size in 16-byte
        // units. Zero keeps the direct raw-frame path.
        unsigned pos=l->page16*16,packet=l->key>>9;
        l->key&=511;
        unsigned span=packet?size*l->frames:size;
        unsigned stored=packet?packet*16:size*l->frames;
        if(!size || size>2048 || (size&15) || !l->frames || l->frames>30 ||
           span>PFX_GROUP || (packet && stored>=span) || used+span+PFX_MARGIN>PFX_WORK ||
           pos<emit.atlas || pos+stored>emit.length)return false;
        emit.packed[i]=packet;
        emit.offset[i]=used;
        emit.step16[i]=size>>4;
        emit.loaded[i]=255;
        used+=span+PFX_MARGIN;
    }
    emit.last=id;
    return true;
}

static uint8_t *particle_frame(unsigned i,unsigned frame) {
    uint8_t *mem=emit.pixels+emit.offset[i];
    unsigned offset=emit.layers[i].page16*16,size=emit.step16[i]*16,packet=emit.packed[i]*16;
    if(!packet) {
        if(emit.loaded[i]!=frame && !particle_read(mem,offset+frame*size,size))return NULL;
        emit.loaded[i]=frame;
        return mem;
    }
    if(emit.loaded[i]==255) {
        unsigned total=size*emit.layers[i].frames;
        uint8_t *end=mem+total+PFX_MARGIN,*src=end-packet;
        if(!particle_read(src,offset,packet))return NULL;
        unsigned n=src[0]<<8|src[1];
        if(!n || n>packet-2 || decompress_lz4_full_inplace(end-n,n,mem,total)!=(int)total)return NULL;
        data_cache_hit_writeback(mem,total);
        emit.loaded[i]=0;
    }
    return mem+frame*size;
}

static int particle_find(int key) {
    for(int j=0;j<emit.cue.count;j++)if(emit.layers[j].key==key)return j;
    return -1;
}

static Color particle_rgb(const uint8_t rgb[3]) {
    return rgb[0]<<16|rgb[1]<<8|rgb[2];
}

// Every target of a spread attack shares one frame number, even when
// the mask is bound again after drawing other layers.
static void particle_bind(int i,int tick) {
    if((unsigned)i>=emit.cue.count)i=0;
    if(emit.bound==i)return;
    submit();
    ParticleLayer *l=&emit.layers[i];
    int frame=tick%l->frames;
    uint8_t *mem=particle_frame(i,frame);
    assert(mem);
    surface_t image=surface_make_linear(mem,(l->format&1)?FMT_RGBA16:FMT_I4,l->width,l->height);
    rdpq_tex_upload(TILE0,&image,NULL);
    if(l->format&1)
        rdpq_mode_combiner(RDPQ_COMBINER1((TEX0,0,SHADE,0),(TEX0,0,SHADE,0)));
    else if(l->key>=335)
        rdpq_mode_combiner(RDPQ_COMBINER1((SHADE,ENV,TEX0,ENV),(TEX0,0,SHADE,0)));
    else rdpq_mode_combiner(RDPQ_COMBINER1((0,0,0,SHADE),(TEX0,0,SHADE,0)));
    emit.bound=i;
}

static void particle_quad(Pt a,Pt b,Pt c,Pt d,Color color,float opacity,bool upright) {
    if(opacity<.018f)return;
    const ParticleLayer *l=&emit.layers[emit.bound];
    int w=l->width*32-24,h=l->height*32-24;
    int alpha=(int)fminf(255.0f,255.f*opacity);
    T3DVertPacked *dst=&vtx[(cursor+count)/2];
    if(upright) {
        // The long axis of the source image follows the ribbon.
        Pt q=a;a=b;b=c;c=d;d=q;
    }
    put_corner(dst,0,b,color,w,8);
    put_corner(dst,1,c,color,w,h);
    put_corner(dst,2,a,color,8,8);
    put_corner(dst,3,d,color,8,h);
    for(int k=0;k<4;k++)*t3d_vertbuffer_get_color(dst,k)=(color<<8)|alpha;
    count+=4;
    if(count==BATCH)submit();
}

static void particle_card(Pt p,float w,float h,float a,Color c,float alpha) {
    if(alpha<.018f || w<.012f || h<.012f)return;
    float ca=a==0?1:cosf(a),sa=a==0?0:sinf(a);
    float u=.5f*w*ca,v=.5f*w*sa,s=-.5f*h*sa,t=.5f*h*ca;
    particle_quad(facing_point(p,-u+s,-v+t,0),facing_point(p,u+s,v+t,0),
                  facing_point(p,u-s,v-t,0),facing_point(p,-u-s,-v-t,0),c,alpha,false);
}

static void particle_strip(Pt a,Pt b,float r,float end,Color c,float alpha,bool vertical) {
    float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
    float v=cs*x-sn*z,u=st*(sn*x+cs*z)-ct*y;
    float q=u*u+v*v;
    if(q<.0004f)return;
    float n=1.f/sqrtf(q);
    u*=n;v*=n;
    particle_quad(facing_point(a,u*r,v*r,0),facing_point(b,u*end,v*end,0),
                  facing_point(b,-u*end,-v*end,0),facing_point(a,-u*r,-v*r,0),c,alpha,vertical);
}

// An arc mask has its center at the lower-right texture corner.
static void particle_ring(Pt p,float radius,float a,Color color,float alpha) {
    if(radius<.016f || alpha<.018f)return;
    float x=radius*cosf(a),y=radius*sinf(a);
    for(int k=0;k<4;k++) {
        particle_quad(facing_point(p,-x-y,x-y,0),facing_point(p,-y,x,0),p,
                      facing_point(p,-x,-y,0),color,alpha,false);
        float old=x;
        x=-y;y=old;
    }
}
