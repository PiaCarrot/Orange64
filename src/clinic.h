#pragma once

// std_scripts.asm (PokecenterNurseScript) and heal_machine_anim.asm.
// The renderer and script share the same frame boundaries at any frame rate.
enum {
    CLINIC_TURN=20, CLINIC_LOAD=30, CLINIC_BALL=30,
    CLINIC_FLASH=10, CLINIC_CYCLES=8, CLINIC_RETURN=30, CLINIC_FACE=10
};
static inline int clinic_chime(int count) {
    return CLINIC_LOAD+CLINIC_BALL*count;
}
static inline int clinic_end(int count) {
    return clinic_chime(count)+CLINIC_CYCLES*CLINIC_FLASH+CLINIC_RETURN+CLINIC_FACE;
}
static inline int clinic_balls(int frame,int count) {
    if(frame<CLINIC_LOAD)return 0;
    int loaded=1+(frame-CLINIC_LOAD)/CLINIC_BALL;
    return loaded>count?count:loaded;
}
static inline int clinic_bright(int frame,int count) {
    int i=frame-clinic_chime(count);
    return i>=0 && i<CLINIC_FLASH*CLINIC_CYCLES && !((i/CLINIC_FLASH)&1);
}
