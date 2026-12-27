#pragma once
#include <libdragon.h>
#include "packet_dma.h"
#include "people_data.h"

// IWN1. Each row stores near and far geometry, three expressions and up
// to two fabric pages. The original merged actor offsets remain available
// to the offline wardrobe tools through people_codec.decode().
enum { CAST_ROWS=(sizeof(actor_assets)/sizeof(*actor_assets))-1, CAST_SLOTS=7 };
typedef struct {uint16_t line,packed,bytes;} CastPacket;
typedef struct __attribute__((aligned(16))) {
    uint32_t magic;
    uint16_t rows,slots;
    uint32_t length,checksum;
    CastPacket packets[CAST_ROWS][CAST_SLOTS];
} CastDirectory;

static bool cast_open(CastDirectory *dir,pi_addr_t rom,unsigned length) {
    if(!rom || length<sizeof(*dir))return false;
    read_motion(dir,rom,sizeof(*dir));
    if(dir->magic!=0x49574e31 || dir->rows!=CAST_ROWS || dir->slots!=CAST_SLOTS
       || dir->length!=length)return false;
    unsigned total=0;
    for(unsigned i=0;i<CAST_ROWS;i++) {
        const ActorAsset *a=actor_assets+i+1;
        unsigned end=i+1<CAST_ROWS?a[1].near_at:PEOPLE_LENGTH;
        if(total!=a->near_at)return false;
        for(unsigned k=0;k<CAST_SLOTS;k++) {
            CastPacket p=dir->packets[i][k];
            unsigned size=k==0?a->near_len:k==1?a->far_len:total<end?4096:0;
            if(p.bytes!=size)return false;
            if(!size) {
                if(p.line || p.packed)return false;
                continue;
            }
            unsigned offset=p.line*16u;
            if(offset<sizeof(*dir) || !p.packed || p.packed>size ||
               offset+((p.packed+15u)&~15u)>length)return false;
            total+=size;
        }
    }
    return total==PEOPLE_LENGTH;
}
