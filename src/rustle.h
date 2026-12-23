#pragma once
#include <stdint.h>
#include <stdbool.h>

// A leaf bends as the foot lands. A second, lighter group flicks back
// as the leg passes. The surf generator already provides signed noise.
// All times are in 22050 Hz samples. One voice fits between footfalls.
typedef struct {
    int low,high,delay,body,tail,attack,strength;
    int flutter,target,next;
} Rustle;

static inline void rustle_start(Rustle *s,uint32_t seed,bool fast) {
    *s=(Rustle){
        .delay=(fast?720:997)+(int)((seed>>8)&511),
        .body=(fast?1960:2570)+(int)((seed>>18)&511),
        .tail=(fast?2500:3460)+(int)((seed>>22)&511),
        .attack=(fast?290:440)+(int)((seed>>3)&127),
        .strength=(fast?67:38)+(int)(seed&7)
    };
}

static inline int rustle_envelope(int age,int duration,int attack) {
    if((unsigned)age>=(unsigned)duration)return 0;
    return ((duration-age)*(age<attack?age:attack))>>9;
}

static inline int rustle_next(Rustle *s,int age,int noise) {
    // Groups of blades brush the shin in short, irregular bursts.
    // Smooth their gain changes to avoid clicks. Never touch the
    // encounter RNG or read extra samples from ROM.
    if(age==s->next) {
        s->target=noise>>7;
        s->next+=63+((unsigned)noise&127);
    }
    s->flutter+=(s->target-s->flutter)>>4;
    s->low+=(noise-s->low)>>5;
    s->high+=(noise-s->high)>>3;
    int a=rustle_envelope(age,s->body,s->attack);
    int b=rustle_envelope(age-s->delay,s->tail,s->attack+76);
    int v=(s->high-s->low)*a+((noise-s->low)>>3)*b;
    int brush=((v>>10)*(350+s->flutter))>>8;
    return (brush*s->strength)>>10;
}
