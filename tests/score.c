// Compare the actual MIDI reader's paged and resident paths for 24
// complete loops at NTSC audio speed and two other sample clocks.
#include "sequence.h"
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const uint8_t *file;
    size_t size,reads;
    uint8_t data[SCORE_PAGE];
} File;

static const uint8_t *stream(void *ctx,size_t offset,size_t size) {
    File *f=ctx;
    assert(offset%SCORE_PAGE==0 && size && size<=SCORE_PAGE && offset+size<=f->size);
    memset(f->data,0xfe,SCORE_PAGE);
    memcpy(f->data,f->file+offset,size);
    f->reads++;
    return f->data;
}

// Split the first wheel event across the boundary of a streamed page.
// Exercise running status, the 14-bit extremes and the least significant bit.
static void wheel_boundary(void) {
    static const uint8_t events[]={
        0,0xe5,0,0, 1,0,64, 2,1,64, 1,127,127, 0,0,64
    };
    const size_t start=SCORE_PAGE-3, size=start+sizeof(events);
    uint8_t data[SCORE_PAGE+sizeof(events)]="MThd\0\0\0\6\0\0\0\1\1\340MTrk";
    const size_t text=start-27;
    assert(text>127 && text<16384);
    data[20]=(size-22)>>8;data[21]=(size-22)&255;
    data[23]=0xff;data[24]=1;
    data[25]=128|(text>>7);data[26]=text&127;
    memcpy(data+start,events,sizeof(events));
    File file={.file=data,.size=size};
    Score s;
    score_stream(&s,stream,&file,size,48000);
    int expected[]={0,8192,8193,16383,8192},delay[]={0,50,100,50,0};
    for(int i=0;i<5;i++) {
        MidiEvent e=score_next(&s);
        assert(e.status==0xe5 && score_wheel(e)==expected[i] && e.delay==delay[i]);
    }
    assert(s.pos==size && file.reads==2);
}

static void verify(const char *path,unsigned rate,unsigned notes,unsigned peak,
                   int64_t intro,int64_t repeat,uint32_t expected_events) {
    uint8_t data[48*1024]; // Host-only reference for the larger Ho-Oh MIDI.
    FILE *f=fopen(path,"rb");
    assert(f);
    size_t size=fread(data,1,sizeof(data),f);
    assert(feof(f) && size>22);
    fclose(f);
    Score s,reference;
    File fref={.file=data,.size=size};
    score_open(&reference,data,size,rate);
    score_stream(&s,stream,&fref,size,rate);
    assert(s.denom==480000000 && peak>0 && peak<=9);
    bool selected[10]={false};
    bool held[10][128]={{false}};
    int bends[10]={0},rpn[10]={0};
    int active=0;
    unsigned n=0,loop=0,count=0,pos=0,busiest=0;
    int64_t t=0,when[8192];
    MidiEvent events[8192];
    uint32_t digest=2166136261u;
    for (unsigned step=0;step<200000;step++) {
        MidiEvent e=score_next(&s),ram=score_next(&reference);
        assert(e.status==ram.status && e.value==ram.value && e.delay==ram.delay && e.key==ram.key);
        assert(s.pos==reference.pos && s.loops==reference.loops && s.tempo==reference.tempo);
        assert(e.delay>=0);
        t+=e.delay;
        if(!e.status) {
            assert(!repeat && !s.repeat && !active && !s.loops && s.pos==size);
            assert(t==intro*rate/480000000 && n==notes && busiest==peak);
            assert(digest==expected_events);
            for(int ch=0;ch<10;ch++) assert(!bends[ch]);
            return;
        }
        if (s.loops!=loop) {
            assert(!active && s.loops==loop+1);
            for (int ch=0;ch<10;ch++)assert(bends[ch]==0);
            if (!loop) assert(n==notes && busiest==peak && count && digest==expected_events);
            else assert(pos==count);
            loop=s.loops;
            pos=0;
            assert(t==(intro+repeat*loop)*rate/480000000);
            if(loop==24) {assert(fref.reads>=(size-22)/SCORE_PAGE);return;}
        }
        if (!loop) {
            // Includes every program, volume, pan, attack, key and velocity.
            uint32_t code=(e.status<<16)|(e.key<<8)|e.value;
            digest=(digest^code)*16777619u;
            if (s.repeat) {
                assert(count<8192);
                if(!count) assert(t==intro*rate/480000000);
                events[count]=e;
                when[count++]=t;
            }
        } else {
            assert(pos<count);
            MidiEvent a=events[pos];
            assert(e.status==a.status && e.key==a.key && e.value==a.value);
            int64_t expected=when[pos++]+repeat*loop*rate/480000000;
            assert(t>=expected && t<=expected+1);
        }
        int ch=e.status&15;
        assert((ch<=6 || ch==9) && e.key<128 && e.value<128);
        switch(e.status>>4) {
        case 12:
            assert(!t && !selected[ch]);
            selected[ch]=true;
            break;
        case 11:
            assert(!t || (!repeat && e.key==10 && ch==0 && selected[ch]));
            if(e.key==101 || e.key==100) {
                assert(ch!=9 && (e.value==0 || e.value==127));
                int bit=e.key==101?1:2;
                rpn[ch]=e.value?rpn[ch]&~bit:rpn[ch]|bit;
            } else if(e.key==6 || e.key==38) {
                assert(rpn[ch]==3);
                if(e.key==38)assert(e.value<=99);
            } else assert(e.key==7 || e.key==10 || e.key==91);
            break;
        case 14:
            assert(ch!=9 && selected[ch]);
            bends[ch]=score_wheel(e)-8192;
            assert(bends[ch]>=-8192 && bends[ch]<8192);
            break;
        case 9: case 8: {
            bool down=(e.status>>4)==9 && e.value;
            assert(selected[ch] && held[ch][e.key]!=down);
            held[ch][e.key]=down;
            if(down) n++;
            active+=down?1:-1;
            assert(active>=0 && (unsigned)active<=peak);
            if((unsigned)active>busiest)busiest=(unsigned)active;
            break;
        }
        default: assert(0);
        }
    }
    assert(0 && "score failed to loop");
}

int main(void) {
    wheel_boundary();
    unsigned rates[]={22047,22050,32000};
    for(int i=0;i<3;i++) {
#define SCORE(title,n,peak,start,period,hash) verify("filesystem/" title ".mid",rates[i],n,peak,start,period,hash);
#include "score_expectations.inc"
#undef SCORE
    }
    puts("Verified MIDI events, programs and polyphony, paged and resident playback, fanfare endings and 24 exact loops at three rates");
}
