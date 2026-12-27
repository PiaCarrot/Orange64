#pragma once
#include "world.h"
#include "islands.h"
#include "air_layout.h"
#include <math.h>

// Covers the outdoor groups in shore_data. Adjacent transfer gates face
// one another over narrow forest belts. No offsets enter a saved position.
enum { SKY_ORCHARD=AREAS, SKY_GROVE, SKY_SUNBURST, SKY_PINKAN, SKY_PLACES, SKY_SEA=255 };
_Static_assert(SKY_PLACES<=SKY_SEA,"Fly clearings overlap the sea");
typedef struct {
    const char *name;
    Opening center;
    uint8_t fruit;
} SkyClearing;
static const SkyClearing clearings[SKY_PLACES-AREAS]={
    [SKY_ORCHARD-AREAS]={"Hangar Cove",{12,119},FRUIT_COVE},
    [SKY_GROVE-AREAS]={"Canopy Grove",{27,-141},FRUIT_GROVE},
    [SKY_SUNBURST-AREAS]={"Sunburst Strand",{144,-244},FRUIT_SUNBURST},
    [SKY_PINKAN-AREAS]={"Pinkan Bluff",{376,-208},FRUIT_PINKAN}
};
static inline bool sky_clearing(int place) {
    return place>=AREAS && place<SKY_PLACES;
}
static inline Opening sky_offset(int area) {
    // Pinkan keeps its original location in Fly space. East of the
    // island, follow exactly the same origins as the continuous sea map.
    if(area>=ROUTE56_WEST && area<=MORO) {
        unsigned d=shores[area].district;
        return (Opening){214+sea_origin_x(d)-sea_origin_x(DIST_PINKAN),
                         -298+sea_origin_z(d)-sea_origin_z(DIST_PINKAN)};
    }
    // The east rim of Sunburst (156,168) meets Route 55 Cove (20,28).
    // They form one ridge even though the walkable connection is below.
    if(area>=ROUTE55)return (Opening){214,-298};
    if(area>=MANDARIN && area<=MILLSWEET)return (Opening){110,-602};
    if(area>=ROUTE53)return (Opening){78,-438};
    if(area>=THICKET)return (Opening){-10,-522};
    if(area>=ROUTE52)return (Opening){-58,-394};
    if(area==JUNGLE)return (Opening){-62,-254};
    if(area>=TANGELO)return (Opening){-64,area==TANGELO?-120:-116};
    return (Opening){0,0};
}
static inline bool sky_waypoint(int place) {
    return flight_area(place) || sky_clearing(place);
}
// Scouting from the air never sets a visit flag. The clearings are
// reached exclusively from the sky and do not have a field map ID.
static inline bool sky_landable(const FieldVisits *visited,int place) {
    if(sky_clearing(place))return true;
    return flight_area(place) && field_visited(visited,place);
}
static inline Opening fly_landing(int area) {
    if(sky_clearing(area))return clearings[area-AREAS].center;
    Opening o=sky_offset(area);
    return (Opening){o.x+landing[area][0]+.5f,o.z+landing[area][1]+.5f};
}
static inline const char *sky_name(int area) {
    return sky_clearing(area)?clearings[area-AREAS].name:
           (unsigned)area<AREAS?names[area]:"Open Sea";
}
#define SKY_X0 (AIR_ORIGIN_X + 7.f)
#define SKY_X1 (AIR_ORIGIN_X + AIR_COLUMNS*16 - 8.f)
#define SKY_Z0 (AIR_ORIGIN_Z + 15.f)
#define SKY_Z1 (AIR_ORIGIN_Z + AIR_ROWS*16 - 8.f)
#define SKY_FLOOR 11.5f
#define SKY_TOP 37.5f

// Interpolate over the same diagonal the sand triangle strip uses.
extern const int16_t reef_nodes[49][49];
// Mirror the outermost samples when a mapped reef extends beyond the
// original 96-unit patch. Sand rendering and ride clearance share the edge.
static inline int reef_sample(int i) {
    if((unsigned)i<=48)return i;
    i%=96;if(i<0)i+=96;
    return i>48?96-i:i;
}
static inline float reef_bottom(float x,float z) {
    float u=24+.5f*x,v=24+.5f*z;
    if(u<0 || u>48 || v<0 || v>48) {
        int i=(int)floorf(u),j=(int)floorf(v);
        u-=i;v-=j;
        int a=reef_sample(i),b=reef_sample(i+1),c=reef_sample(j),d=reef_sample(j+1);
        float top=reef_nodes[c][a],bottom=reef_nodes[d][b];
        return (u>v?(1-u)*top+(u-v)*reef_nodes[c][b]+v*bottom:
                     (1-v)*top+(v-u)*reef_nodes[d][a]+u*bottom)/128.f;
    }
    int i=u<48?(int)u:47,j=v<48?(int)v:47;
    u-=i;v-=j;
    const int16_t (*p)[49]=reef_nodes+j;
    float top=p[0][i],bottom=p[1][i+1];
    return (u>v?(1-u)*top+(u-v)*p[0][i+1]+v*bottom:
                 (1-v)*top+(v-u)*p[1][i]+u*bottom)/128.f;
}
static inline float reef_dist2(float x,float z,Opening w) {
    float u=x-w.x,v=z-w.z;
    return u*u+v*v;
}
static inline float ride_ease(float f) {
    f=f<0?0:f>1?1:f;
    return f*f*(3-2*f);
}
