#pragma once
#include "world.h"

// Material values 1 through 15 correspond to existing TMEM pages.
// Luminous panes have separate material IDs so the RDP can light just the
// rooms. IVY_RAIL through IVY_BRICK use the four pages in art/ivy.rgba16.
enum { SOLID=0, STUCCO=1, REED=2, DETAIL=3, TILE=4, GOLD=5, STRIPE=15, GLASS=16,
       IVY_RAIL, IVY_BLUE, IVY_WHITE, IVY_BRICK,
       HANGAR_ROOF, HANGAR_DOORS, HANGAR_TRIM, HANGAR_GLASS,
       CERAMIC, MASONRY, SIGNS, CLAPBOARD, CAVE_ROCK, HEDGE, LANTERN, MATERIALS };
enum { ALL, FRONT, BACK, LEFT, RIGHT, SIDES };
enum { MAX_QUADS=288, MAX_RUNS=56, HOUSE_STYLES=CISSY_STYLE+1,
       HOUSE_PAGES=4, HOUSE_PAGE_BYTES=1056, HOUSE_CACHE=45056, HOUSE_ID=0x49574831 };

// Wire layout for filesystem/houses.bin, all words big-endian. Mesh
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
