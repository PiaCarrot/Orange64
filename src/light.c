#include "light.h"
#include "light_data.h"
#include "overworld.h"
#include <string.h>

__asm__(".pushsection .rodata\n.balign 16\noutdoor_inks:\n.incbin \"art/light.rgba16\"\n.popsection");
extern uint16_t outdoor_inks[LIGHT_PHASES][256];
static uint16_t current[256] __attribute__((aligned(16)));
static uint16_t previous[256];
static LightSet origin;
LightSet light;
bool full_daylight;
const LightSet *light_noon(void) {return &phases[LIGHT_DAY];}

uint16_t *light_palette(void) {return current;}

static uint16_t tint16(unsigned a,unsigned b,unsigned n) {
    unsigned m=32-n;
    return ((((a&0xf83e)*m+(b&0xf83e)*n)>>5)&0xf83e)
         | ((((a&0x07c0)*m+(b&0x07c0)*n)>>5)&0x07c0)
         | (b&1);
}

void light_update(const Game *g) {
    static int target=-1,shown;
    static unsigned bank;
    static uint16_t palette[256];
    static float start;
    int p=island_phase(island_display(&g->clock));
    // A save can start indoors before its outdoor terrain has loaded.
    // Key the cache to the palette in RAM so the first outdoor frame
    // picks up the new inks even when the clock phase did not change.
    unsigned district=overworld_district();
    if(bank!=district) {bank=district;target=-1;}
    if (target!=p) {
        // Preserve each district's local ink ramp. Use the channel delta
        // from the GBC time palette for night, sunset, dawn and morning.
        const uint16_t *field=overworld_palette();
        for(int i=0;i<256;i++) {
            if(cavern_district(bank)) {palette[i]=field[i];continue;}
            if(bank<=DIST_TANGELO || i==0) {palette[i]=outdoor_inks[p][i];continue;}
            int rgb=field[i]&1;
            for(int shift=1;shift<=11;shift+=5) {
                int c=((field[i]>>shift)&31)+((outdoor_inks[p][i]>>shift)&31)
                     -((outdoor_inks[LIGHT_DAY][i]>>shift)&31);
                rgb|=(c<0?0:c>31?31:c)<<shift;
            }
            palette[i]=rgb;
        }
        // Snapshot the *visible* colors, even if another phase is requested
        // partway through the fade in the live time selector.
        start=g->time-(target<0?2.f:0.f);
        target=p;
        origin=light;
        memcpy(previous,current,sizeof(previous));
        shown=-1;
    }
    if (shown==32) return;
    float elapsed=g->time-start;
    int n=elapsed<0 || elapsed>=1.f ? 32 : (int)(elapsed*32);
    if (n==shown) return;
    shown=n;
    full_daylight=p==LIGHT_DAY && n==32;
    if (n==32) {
        light=phases[p];
        memcpy(current,palette,sizeof(current));
    } else {
        // Just 512 bytes of terrain palette, plus the sky and material inks.
        for (unsigned i=0;i<256;i++)
            current[i]=tint16(previous[i],palette[i],n);
        for (unsigned i=0;i<sizeof(light);i+=sizeof(uint32_t)) {
            uint32_t a,b;
            memcpy(&a,(const char*)&origin+i,sizeof(a));
            memcpy(&b,(const char*)&phases[p]+i,sizeof(b));
            uint32_t value=color_mix(a,b,8*n);
            memcpy((char*)&light+i,&value,sizeof(value));
        }
    }
    data_cache_hit_writeback(current,sizeof(current));
}
