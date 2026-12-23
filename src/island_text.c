#include "island_text.h"
#include "indoors.h"
#include "world.h"
#include <stdint.h>
#include <string.h>
#ifdef __mips__
#include <libdragon.h>
#else
#include <stdio.h>
#endif

typedef struct {
    uint16_t start;
    uint8_t objects, backgrounds;
} FieldSlots;
#include "island_defaults.inc"

IslandLine island_default(int area,int room,bool bg,unsigned index) {
    if (room==ROOM_OUTSIDE) {
        if ((unsigned)area>=AREAS) return ISLE_NONE;
    } else {
        if ((unsigned)room>=ROOM_COUNT) return ISLE_NONE;
        area=AREAS+room;
    }
    const FieldSlots *p=&places[area];
    if (!index || index>(bg?p->backgrounds:p->objects)) return ISLE_NONE;
    return (IslandLine)defaults[p->start+(bg?p->objects:0)+index-1];
}

IslandLine island_trainer(int area,int room,unsigned index,unsigned phase) {
    if (phase>ISLE_AFTER) return ISLE_NONE;
    IslandLine line=island_default(area,room,false,index);
    if (line!=ISLE_NONE) {
        for (unsigned i=0;i<sizeof(encounters)/sizeof(*encounters);i++)
            if (encounters[i][0]==line) return (IslandLine)encounters[i][phase];
    }
    return ISLE_NONE;
}

IslandLine island_next(IslandLine line) {
    for (unsigned i=0;i<sizeof(continuations)/sizeof(*continuations);i++)
        if (continuations[i][0]==line) return (IslandLine)continuations[i][1];
    return ISLE_NONE;
}

// IWT1 header followed by a big-endian index (word offset, byte count).
// Keep the entire index in DragonFS. A read needs one header, one cache line
// from the index and one 16-byte-aligned slice containing just this passage.
enum { FIRST_ROW=(16+4*(ISLE_COUNT-1)+15)&~15, MAX_ROW=736 };
static unsigned read16(const uint8_t *s) {return (unsigned)s[0]*256+s[1];}

#ifdef __mips__
typedef pi_addr_t Source;
static unsigned bank_open(Source *s) {
    static pi_addr_t base;
    static int bytes;
    if (!base) {
        bytes=dfs_rom_size("island.bin");
        base=dfs_rom_addr("island.bin");
    }
    *s=base;
    return base && bytes>0 ? (unsigned)bytes : 0;
}
static bool bank_read(Source s,unsigned offset,void *dest,unsigned bytes) {
    data_cache_hit_invalidate(dest,bytes);
    dma_wait_finished(dma_read_async(dest,s+offset,bytes));
    return true;
}
static void bank_close(Source s) {(void)s;}
#else
#ifndef ISLAND_FILE
#define ISLAND_FILE "filesystem/island.bin"
#endif
typedef FILE *Source;
static unsigned bank_open(Source *s) {
    *s=fopen(ISLAND_FILE,"rb");
    if (!*s) return 0;
    setvbuf(*s,NULL,_IONBF,0);
    if (fseek(*s,0,SEEK_END)) return 0;
    long size=ftell(*s);
    return size>0 && size<=0x20000?(unsigned)size:0;
}
static bool bank_read(Source s,unsigned offset,void *dest,unsigned bytes) {
    return !fseek(s,(long)offset,SEEK_SET) && fread(dest,1,bytes,s)==bytes;
}
static void bank_close(Source s) {if (s) fclose(s);}
#endif

static bool fill(const uint8_t *s,unsigned count,char *out,unsigned capacity,
                 char speaker[24],const char *player,const char *extra) {
    unsigned at=0,used=0;
    while (at<count && s[at]) at++;
    if (at>=24 || at+2>=count || s[count-1]) return false;
    unsigned name=at++;
    while (at<count-1) {
        unsigned tag=s[at++];
        if (tag==1 || (tag>=2 && tag<=4)) {
            const char *value=player;
            if (tag>1) {
                value=extra;
                for (unsigned i=2;i<tag && value;i++) {
                    value=strchr(value,'\n');
                    if (value) value++;
                }
            }
            if (!value) return false;
            const char *end=strchr(value,'\n');
            size_t n=end?(size_t)(end-value):strlen(value);
            if (!n || n>=capacity-used) return false;
            memcpy(out+used,value,n);
            used+=(unsigned)n;
        } else {
            if ((tag<' ' && tag!='\n') || used+1>=capacity) return false;
            out[used++]=(char)tag;
        }
    }
    out[used]=0;
    memcpy(speaker,s,name+1);
    return true;
}

bool island_read(IslandLine line,char *text,unsigned capacity,char speaker[24],
                 const char *player,const char *extra) {
    if (text && capacity) text[0]=0;
    if (speaker) speaker[0]=0;
    if (!text || !capacity || !speaker || line<=ISLE_NONE || line>=ISLE_COUNT)
        return false;

    _Alignas(16) uint8_t meta[16];
    _Alignas(16) uint8_t row[MAX_ROW+16];
    Source file;
    unsigned bytes=bank_open(&file);
    bool ok=false;
    if (bytes>FIRST_ROW && bytes<=0x20000 && !(bytes&15) &&
        bank_read(file,0,meta,16) && !memcmp(meta,"IWT1",4) &&
        read16(meta+4)==ISLE_COUNT-1 && read16(meta+6)==FIRST_ROW &&
        (read16(meta+8)*65536u+read16(meta+10))==bytes) {
        unsigned index=16+4*((unsigned)line-1);
        if (bank_read(file,index&~15u,meta,16)) {
            const uint8_t *record=meta+(index&15);
            unsigned pos=read16(record)*2,size=read16(record+2);
            unsigned transfer=((pos&15)+size+15)&~15u;
            if (pos>=FIRST_ROW && size>=3 && size<=MAX_ROW && pos+size<=bytes &&
                bank_read(file,pos&~15u,row,transfer))
                ok=fill(row+(pos&15),size,text,capacity,speaker,player,extra);
        }
    }
    bank_close(file);
    if (!ok) text[0]=0;
    return ok;
}
