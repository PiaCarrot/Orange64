#pragma once
#include <stddef.h>
#include <stdint.h>

// Type 0 MIDI. The hardware reader supplies one aligned page on demand.
// All positions, including loopStart, are offsets into the unmodified MIDI.
enum { SCORE_PAGE=4096 };
typedef const uint8_t *(*ScoreRead)(void *context,size_t offset,size_t size);
typedef struct {
    const uint8_t *data;
    size_t pos,size,first,last,repeat;
    ScoreRead read;
    void *context;
    uint32_t rate,denom,tempo,loop_tempo,fraction,loops;
    uint8_t running;
} Score;
typedef struct {
    uint8_t status,key,value;
    int delay;
} MidiEvent;

// MIDI sends the least significant seven bits of a bend first.
static inline int score_wheel(MidiEvent e) {
    return e.key | (e.value<<7);
}

void score_open(Score *s,const uint8_t *file,size_t size,unsigned rate);
void score_stream(Score *s,ScoreRead read,void *ctx,size_t size,unsigned rate);
// A one-shot score returns status 0 at its End of Track, with the
// remaining sample delay. Do not request any further events after it.
MidiEvent score_next(Score *s);
