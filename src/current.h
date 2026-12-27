#pragma once
#include <stdbool.h>
#include <stdint.h>

// The studio credit always streams this many input samples at 11,025 Hz.
// The current may be skipped in the middle of a byte or a PI transfer.
enum { CURRENT_FRAMES=70560 };
typedef struct {
    const uint8_t *p,*end;
    unsigned left;
    uint16_t value,d1,d2;
    uint8_t pair;
} CurrentStream;

static bool current_refill(CurrentStream *s);

static inline bool current_byte(CurrentStream *s,uint8_t *v) {
    if(s->p==s->end && !current_refill(s))return false;
    *v=*s->p++;
    return true;
}

// Third differences modulo 2^16. A control byte holds two small changes
// (-7..7). A 15 extends one change with a signed byte, or with a literal
// signed halfword following -128 for recordings with a sharper attack.
static inline int current_next(CurrentStream *s) {
    if(!s->left)return 0;
    if(!(s->left&1) && !current_byte(s,&s->pair))goto short_read;
    int diff=(s->left&1)?s->pair&15:s->pair>>4;
    if(diff==15) {
        uint8_t hi,lo;
        if(!current_byte(s,&hi))goto short_read;
        diff=(int8_t)hi;
        if(diff==-128) {
            if(!current_byte(s,&hi) || !current_byte(s,&lo))goto short_read;
            diff=(hi<<8)|lo;
        }
    } else diff-=7;
    s->left--;
    s->d2+=diff;
    s->d1+=s->d2;
    s->value+=s->d1;
    return (int16_t)s->value;
short_read:
    s->left=0;
    return 0;
}
