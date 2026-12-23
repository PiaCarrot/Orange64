#include "sequence.h"
#include <assert.h>
#include <string.h>

static unsigned take(Score *s) {
    assert(s->pos<s->size);
    if(s->pos<s->first || s->pos>=s->last) {
        s->first=s->pos&~(size_t)(SCORE_PAGE-1);
        s->last=s->first+SCORE_PAGE;
        if(s->last>s->size)s->last=s->size;
        s->data=s->read(s->context,s->first,s->last-s->first);
        assert(s->data);
    }
    return s->data[s->pos++ - s->first];
}

static unsigned variable(Score *s) {
    unsigned n=0;
    for (int i=0;i<4;i++) {
        unsigned b=take(s);
        n=(n<<7)|(b&127);
        if (!(b&128)) return n;
    }
    assert(0 && "invalid MIDI variable length value");
    return 0;
}

static void header(Score *s,unsigned rate) {
    uint8_t file[18];
    assert(s->size>22);
    for(int i=0;i<18;i++)file[i]=take(s);
    assert(!memcmp(file,"MThd\0\0\0\6\0\0\0\1",12));
    assert(!memcmp(file+14,"MTrk",4));
    unsigned ppq=file[12]*256u+file[13];
    assert(ppq>0 && ppq<=4095);
    s->rate=rate;
    s->denom=ppq*1000000u;
    s->tempo=500000;
    unsigned n=0;
    for(int i=0;i<4;i++) n=(n<<8)|take(s);
    assert(n==s->size-22);
}

void score_open(Score *s,const uint8_t *file,size_t size,unsigned rate) {
    *s=(Score){.data=file,.size=size,.last=size};
    header(s,rate);
}

void score_stream(Score *s,ScoreRead read,void *ctx,size_t size,unsigned rate) {
    *s=(Score){.read=read,.context=ctx,.size=size};
    header(s,rate);
}

// Keep the remainder across *all* delta times, including loop boundaries.
// The mixer rounds a callback to the next stereo pair without shifting the
// next deadline. No drift at the intro, tempo changes or the repeat point.
MidiEvent score_next(Score *s) {
    int delay=0;
    for (;;) {
        unsigned delta=variable(s);
        if (delta) {
            uint64_t scaled=(uint64_t)delta*s->tempo*s->rate+s->fraction;
            delay+=(int)(scaled/s->denom);
            s->fraction=(uint32_t)(scaled%s->denom);
        }
        unsigned b=take(s);
        if (b==0xff) {
            s->running=0;
            unsigned type=take(s);
            unsigned n=variable(s);
            assert(n<=s->size-s->pos);
            uint8_t p[9];
            // Metadata, delta times, and note events can all straddle a page.
            if(n<=sizeof(p))for(unsigned i=0;i<n;i++)p[i]=take(s);
            else s->pos+=n;
            if (type==0x51 && n==3) {
                s->tempo=(p[0]<<16)|(p[1]<<8)|p[2];
            } else if (type==6 && n==9 && !memcmp(p,"loopStart",9)) {
                s->repeat=s->pos;
                s->loop_tempo=s->tempo;
            } else if (type==6 && n==7 && !memcmp(p,"loopEnd",7)) {
                assert(s->repeat && s->repeat<s->pos);
                s->pos=s->repeat;
                s->tempo=s->loop_tempo;
                s->loops++;
            } else if (type==0x2f) {
                assert(!n && !s->repeat && s->pos==s->size);
                return (MidiEvent){.delay=delay};
            }
            continue;
        }
        if (b&128) {
            s->running=b;
            b=take(s);
        }
        unsigned op=s->running>>4;
        assert((op==8 || op==9 || op==11 || op==12 || op==14) && b<128);
        unsigned v=op==12?0:take(s);
        assert(v<128);
        return (MidiEvent){s->running,b,v,delay};
    }
}
