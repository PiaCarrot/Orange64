// Inspect the N64 layout after loading, before drawing.
#include "../src/monsters.c"
static uint32_t fingerprint=2166136261u;
static void add(const void *bytes,unsigned size) {
    const uint8_t *p=bytes;
    while(size--)fingerprint=(fingerprint^*p++)*16777619u;
}
// Hash the logical strip in draw order, ignoring pair padding and the
// command tags carried in the alpha bytes. Recover indices from actual
// Tiny3D addresses so a wrong remap cannot pass the ROM comparison.
static void mesh(const Actor *a) {
    int16_t offsets[]={0,1};
    t3d_indexbuffer_convert(offsets,2);
    const int stride=(offsets[1]&0x3fff)-offsets[0];
    uint8_t logical[54][16];
    for(int pass=0;pass<2;pass++) {
        Batch *b=pass?at(a->model,a->model->geometry):a->prefix;
        for(;b->vertices;b=next_batch(b)) {
            assert(b->live>0 && b->live<=54);
            T3DVertPacked *p=(T3DVertPacked *)b->v;
            unsigned pos=0;
            while(pos<b->live) {
                unsigned n=(p->rgbaB&255)-VERTEX_TAG;
                unsigned joint=(p->rgbaA&255)-VERTEX_TAG;
                assert(joint<a->model->bones && n && n<=b->live-pos);
                for(unsigned j=0;j<n;j++) {
                    uint8_t *v=logical[pos++];
                    *v=joint;
                    memcpy(v+1,t3d_vertbuffer_get_pos(p,j),6);
                    memcpy(v+7,t3d_vertbuffer_get_norm(p,j),2);
                    memcpy(v+9,t3d_vertbuffer_get_rgba(p,j),3);
                    memcpy(v+12,t3d_vertbuffer_get_uv(p,j),4);
                }
                p+=(n+1)/2;
            }
            assert((void *)p==(void *)strip(b));
            add(&b->material,2);
            add(&b->indices,2);
            for(int i=0;i<b->indices;i++) {
                uint16_t item=strip(b)[i];
                uint8_t restart=item>>15;
                unsigned addr=(item&0x3fff)-offsets[0];
                assert(!(addr%stride) && addr/stride<b->live);
                assert(!!(item&0x4000)==(i==b->indices-1));
                add(&restart,1);
                add(logical[addr/stride],16);
            }
        }
    }
}

int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    rdpq_init();
    overworld_init();
    unsigned done=0,rigs=0;
    for(;;) {
        surface_t *s=display_get();
        uint16_t *fb=s->buffer;
        // Each chunk overwrites all four slots with different sizes.
        for(int side=0;side<4 && done<BD_NUM_POKEMON;side++) {
            uint16_t id=++done;
            PartyIcon record __attribute__((aligned(16)));
            assertf(read_icon(&record,id),"Missing icon %u",id);
            add(&record,146); // Both palette variants and both icon frames.
            PartyStamp image __attribute__((aligned(16)));
            assertf(read_stamp(&image,id),"Missing party image %u",id);
            unsigned bytes=64+(image.w*image.h+1)/2;
            if(image.w!=image.small_w || image.h!=image.small_h)
                bytes+=(image.small_w*image.small_h+1)/2;
            add(&image,(bytes+15)&~15u);
            for(int ink=0;ink<2;ink++) {
                assertf(monster_load(side,id,ink),"Missing model %u variant %d",id,ink);
                const Actor *a=&active[side];
                assertf(a->species==id && a->shiny==ink,"Bad model %u",id);
                if(!ink) {mesh(a);rigs++;}
            }
        }
        if(done==BD_NUM_POKEMON && rigs==done) {
            for(unsigned i=0;i<sizeof(female_models)/sizeof(*female_models);i++) {
                assert(monster_load_gender(1,female_models[i],true,true));
                assertf(active[1].species==560+i,"Missing variant %u",i);
                mesh(&active[1]);
            }
            monsters_unload();
            assert(monster_load_field(0,254,false));
            assert(active[0].model->bones);
            mesh(&active[0]);
            monsters_unload();
            // Exercise both underwater rigs, including a change of light
            // and a return to normal field storage with the same species.
            uint8_t *loan=overworld_borrow(2,STAGE_LIMIT);
            assert(loan);
            memset(loan,0x54,SCHOOL_OFFSET);
            assert(!monster_load_school(BD_WINGULL));
            uint16_t fish[]={BD_LUVDISC,BD_FINNEON};
            for(unsigned i=0;i<2;i++) {
                assert(monster_load_school(fish[i]));
                assert(active[1].storage==REEF_RIG && active[1].species==fish[i]);
                assert((void *)active[1].model==loan+SCHOOL_OFFSET);
                assert((uint8_t *)active[1].prefix+PREFIX_BYTES<=loan+STAGE_LIMIT);
                monsters_enter_field();
                monsters_keep_field(6);
                assert(active[1].model && active[1].model->bones);
                for(unsigned j=0;j<SCHOOL_OFFSET;j++)assert(loan[j]==0x54);
            }
            assert(monster_load_field(1,BD_FINNEON,false));
            assert(active[1].storage==FIELD_RIG && (void *)active[1].model!=loan+SCHOOL_OFFSET);
            assert(monster_load_school(BD_FINNEON));
            monsters_keep_field(4);
            assert(!active[1].model);
            monsters_unload();
            done++;
        }
        unsigned values[]={0x567,done,rigs,0,fingerprint,fingerprint>>12,fingerprint>>24};
        for(int k=0;k<7;k++)for(int i=0;i<12;i++) {
            uint16_t c=values[k]&(1u<<i)?0xffff:1;
            for(int y=5;y<9;y++)for(int x=0;x<4;x++)
                fb[(y+(k/6)*5)*320+12+(k%6)*48+i*4+x]=c;
        }
        display_show(s);
    }
}
