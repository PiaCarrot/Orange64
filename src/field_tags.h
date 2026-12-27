#pragma once
#include "visits.h"

// RAM-only cache keys. A terrain window can address 783 pages in each
// district. Zero is reserved for slots loaned to a room or battle.
enum { PAGE_SIDE=1024 };
typedef uint32_t SectorTag;
static inline SectorTag sector_tag(unsigned district,unsigned page) {
    return district*PAGE_SIDE+page;
}

// A visible reef can lie just outside a byte-sized district on either
// side of a crossing. Keep nine bits for x, including negative offsets,
// and all sixteen bits of the moving channel's fixed-point z. Distant
// slots use zero for empty and are only queried for nonzero tile x.
_Static_assert(FIELD_DISTRICT_LIMIT<=128,"Reef keys need seven district bits");
static inline uint32_t reef_position(unsigned district,int x,int z) {
    return (district<<25)|(((uint32_t)x&511u)<<16)|(uint16_t)z;
}

// Keep the shape variants alongside the eviction clock. Neither the
// tidal setting nor the companion rock may borrow a district bit.
typedef struct {
    uint32_t position;
    unsigned age:30,tidal:1,foam:1;
} ReefTag;
_Static_assert(sizeof(ReefTag)==8,"Keep the original reef cache footprint");
static inline bool reef_hit(const ReefTag *tag,uint32_t position,bool tidal,bool foam) {
    return tag->age && tag->position==position && tag->tidal==tidal && tag->foam==foam;
}
