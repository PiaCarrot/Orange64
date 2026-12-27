#pragma once
#include <stdbool.h>
#include <stdint.h>

// Permanent field IDs share a byte with four Fly-only clearings and open
// sea (255). The first word stays at its original locations in saves 1–7.
enum { FIELD_AREA_LIMIT=251, VISIT_WORDS=4, FIELD_DISTRICT_LIMIT=128 };
typedef struct { uint64_t word[VISIT_WORDS]; } FieldVisits;

static inline uint64_t visit_bit(unsigned area) {
    return UINT64_C(1)<<(area&63);
}
static inline void field_visit(FieldVisits *set,unsigned area) {
    if(area<FIELD_AREA_LIMIT)set->word[area>>6]|=visit_bit(area);
}
static inline void field_forget(FieldVisits *set,unsigned area) {
    if(area<FIELD_AREA_LIMIT)set->word[area>>6]&=~visit_bit(area);
}
static inline bool field_visited(const FieldVisits *set,unsigned area) {
    return area<FIELD_AREA_LIMIT && (set->word[area>>6]&visit_bit(area));
}
static inline bool visits_fit(const FieldVisits *set,unsigned count) {
    if(count>FIELD_AREA_LIMIT || set->word[count>>6]>>(count&63))return false;
    for(unsigned i=(count>>6)+1;i<VISIT_WORDS;i++)if(set->word[i])return false;
    return true;
}
