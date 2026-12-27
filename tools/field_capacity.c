// Host-only inventory. Read actual cartridge layouts so the growth report
// follows changes to the save format, district tables and streaming windows.
#include <stdio.h>
#include "../src/world.c"
#include "../src/save.c"
#include "../src/indoors.c"
#include "../src/air_routes.h"
#include "../src/scenery.h"
#include "../src/encounter.h"

static void label(const char *s) {
    putchar('"');
    for(;*s;s++) {
        if(*s=='"' || *s=='\\')putchar('\\');
        if((unsigned char)*s<32)printf("\\u%04x",(unsigned)*s);
        else putchar(*s);
    }
    putchar('"');
}

int main(void) {
    printf("{\"district_limit\":%u,\"rooms\":%u,\"trainers\":%u,\"trainer_limit\":%u,"
           "\"finds\":%u,\"world_bytes\":%zu,\"world_space\":%u,",
           (unsigned)FIELD_DISTRICT_LIMIT,(unsigned)ROOM_COUNT,(unsigned)CH_ORDINARY,
           (unsigned)CH_ORDINARY_CAPACITY,(unsigned)shore_total(),sizeof(SavedWorld),
           (unsigned)(SAVE_SECTOR-SAVE_WORLD));
    printf("\"areas\":%u,\"area_limit\":%u,\"districts\":%u,"
           "\"save_body\":%u,\"commit\":%u,\"event_limit\":%zu,"
           "\"props\":%u,\"woods\":%u,\"palms\":%u,\"air\":%u,"
           "\"model\":%u,\"events\":[",
           (unsigned)AREAS,(unsigned)FIELD_AREA_LIMIT,(unsigned)DISTRICTS,(unsigned)CLOTHES_END,
           (unsigned)SAVE_COMMIT,8*sizeof(((Game*)0)->taken),
           (unsigned)SCENERY_PROPS,(unsigned)SCENERY_WOODS,(unsigned)SCENERY_PALMS,
           (unsigned)AIR_CAPACITY-1,(unsigned)STAGE_MODEL_BYTES);
    for(unsigned d=0;d<DISTRICTS;d++)
        printf("%s%u",d?",":"",(unsigned)shore_banks[d].total);
    printf("],\"fields\":[");
    for(unsigned a=0;a<AREAS;a++) {
        const ShoreArea *s=shores+a;
        unsigned place=encounter_landmark(a);
        printf("%s{\"name\":",a?",":"");
        label(names[a]);
        printf(",\"source\":%u,\"district\":%u,\"blocks\":%u,\"landmark\":%u,\"fly\":%s,\"label\":",
               (unsigned)s->map,(unsigned)s->district,(unsigned)s->w*s->d/(4*SPAN*SPAN),
               place,flight_area(a)?"true":"false");
        label(encounter_met_name(place));
        putchar('}');
    }
    printf("],\"room_limit\":%u,\"room_maps\":[",(unsigned)UINT8_MAX);
    for(unsigned r=0;r<ROOM_COUNT;r++)
        printf("%s%u",r?",":"",(unsigned)indoor_map(r));
    puts("]}");
    return ferror(stdout)!=0;
}
