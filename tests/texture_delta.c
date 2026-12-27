// Independent host reader for the little and big endian decoder checks.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "texture_delta.h"

static unsigned word(const uint8_t *p) {
    return ((unsigned)p[0]<<8)+p[1];
}

int main(void) {
    uint8_t header[6], input[2177], reference[4096];
    uint16_t output[8+2048+8] __attribute__((aligned(16)));
    unsigned tested=0, rejected=0;
    while(fread(header,1,sizeof(header),stdin)==sizeof(header)) {
        unsigned bytes=word(header),length=word(header+2),valid=word(header+4);
        assert(bytes<=4112 && length<=sizeof(input) && valid<=1);
        assert(fread(input,1,length,stdin)==length);
        memset(output,0xa5,sizeof(output));
        bool ok=texture_delta(output+8,bytes,input,length);
        if(ok!=valid) {
            fprintf(stderr,"Unexpected decoder result in case %u (%u bytes, %u packed)\n",
                    tested,bytes,length);
            return 1;
        }
        if(valid) {
            assert(bytes<=sizeof(reference) && fread(reference,1,bytes,stdin)==bytes);
            for(unsigned i=0;i<bytes/2;i++)assert(output[8+i]==word(reference+2*i));
        } else rejected++;
        for(unsigned i=0;i<8;i++)assert(output[i]==0xa5a5);
        unsigned start=bytes<=4096?bytes/2:0;
        for(unsigned i=start;i<2048+8;i++)assert(output[8+i]==0xa5a5);
        tested++;
    }
    assert(!ferror(stdin) && feof(stdin) && tested>256 && rejected>100);
    printf("Delta texture decoder passed %u cases including %u rejected inputs\n",tested,rejected);
    return 0;
}
