#pragma once
#include "world.h"

// Values 1 to 5 and 15 share the existing Valencia exterior TMEM pages.
// District signs occupy the next material bit and fifth packed CI4 page.
// Luminous panes have separate material IDs so the RDP can light just the
// rooms. IVY_RAIL through IVY_BRICK use the four pages in art/ivy.rgba16.
enum { SOLID=0, STUCCO=1, REED=2, DETAIL=3, TILE=4, GOLD=5,
       DISTRICT_SIGNS=6, STRIPE=15, GLASS=16,
       IVY_RAIL, IVY_BLUE, IVY_WHITE, IVY_BRICK,
       HANGAR_ROOF, HANGAR_DOORS, HANGAR_TRIM, HANGAR_GLASS,
       CERAMIC, MASONRY, SIGNS, CLAPBOARD, CAVE_ROCK, HEDGE, LANTERN, MATERIALS };
enum { ALL, FRONT, BACK, LEFT, RIGHT, SIDES };
// Several eastern plots deliberately use a different door offset and
// footprint from their western counterparts. Keep map style IDs stable
// for collision, field events and Fly, and select the regional packet here.
enum { GROVE_STORE=CLOSED_STYLE+1,
       ALPINE_STATION, ALPINE_HOME, ALPINE_CENTER, ALPINE_MART, ALPINE_GYM,
       MORO_MUSEUM, MORO_FLAT, MORO_HOME, MORO_CENTER, MORO_MART,
       HOUSE_STYLES };
static inline int house_variant(unsigned district,const Building *s) {
    if(district==DIST_GRAPEFRUITS && s->style==LODGE_STYLE)return GROVE_STORE;
    if(district==DIST_NAVEL && s->x>=128) {
        switch(s->style) {
            case LODGE_STYLE:return ALPINE_STATION;
            case HOME_STYLE:return ALPINE_HOME;
            case CENTER_STYLE:return ALPINE_CENTER;
            case MART_STYLE:return ALPINE_MART;
            case GYM_STYLE:return ALPINE_GYM;
        }
    }
    if(district==DIST_MORO) {
        switch(s->style) {
            case HALL_STYLE:return MORO_MUSEUM;
            case FLAT_STYLE:return MORO_FLAT;
            case HOME_STYLE:return MORO_HOME;
            case CENTER_STYLE:return MORO_CENTER;
            case MART_STYLE:return MORO_MART;
        }
    }
    return s->style;
}
enum { MAX_QUADS=288, MAX_RUNS=56,
       HOUSE_PAGES=7, HOUSE_PAGE_BYTES=1056, HOUSE_CACHE=45056, HOUSE_ID=0x49574831, HOUSE_PACKED=0x49574832 };

// Big-endian IWH1 authoring and IWH2 cartridge layout. HouseBank.bytes
// is resident size. HouseRecord.bytes counts bytes on disk. Mesh
// vertices use the Tiny3D packed format and 128 subunits per field unit.
typedef struct {
    uint32_t id,bytes;
    uint16_t styles,pages,quads,reserved;
} HouseBank;
typedef struct {
    uint32_t offset;
    uint16_t bytes,quads,eave,peak;
    uint8_t w,d;
    int8_t entry;
    uint8_t runs;
} HouseRecord;
typedef struct {uint8_t mat,side,count,start;} HouseRun;
_Static_assert(sizeof(HouseBank)==16 && sizeof(HouseRecord)==16 && sizeof(HouseRun)==4,
               "House geometry bank ABI");
typedef struct { float x,y,z; } V;
typedef uint32_t Ink;
typedef struct { V point; float u,v; Ink shade; } Corner;
typedef struct { Corner vertex[4]; int mat,side; } Part;

int house_model(Part *parts,const Building *s,float *eave,float *peak);
