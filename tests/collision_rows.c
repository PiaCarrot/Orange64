// Compare every field and collision cell with the independently decoded
// district survey. This exercises the same end-aligned placement as PI DMA.
#include <assert.h>
#include <stdio.h>
#include "collision_rows.h"
#include "tile_rows.h"
#include "../build/tile_rows.inc"

static uint8_t bank[ROW_HEADER+DISTRICTS*ROW_GRID];
static _Alignas(16) uint8_t grid[HEIGHT][WIDTH];
static uint8_t expected[HEIGHT][WIDTH];
static FieldCell cells[256],reference[256];

static bool decode(const uint8_t *data,unsigned length,unsigned *used) {
    assert(length<=ROW_GRID);
    memset(grid,0xcc,sizeof(grid));
    memcpy((uint8_t *)grid+ROW_GRID-length,data,length);
    return collision_unpack(bank,length,grid,cells,used);
}

int main(void) {
    FILE *f=fopen("build/collision.bin","rb");
    assert(f);
    size_t size=fread(bank,1,sizeof(bank),f);
    assert(!ferror(f) && fgetc(f)==EOF && fclose(f)==0);
    assert(collision_index(bank,size));
    assert(!collision_index(bank,size-1));
    bank[ROW_INDEX]^=1;
    assert(!collision_index(bank,size));
    bank[ROW_INDEX]^=1;
    unsigned max=0;
    for(unsigned i=0;i<DISTRICTS;i++) {
        const uint8_t *entry=bank+ROW_INDEX+4*i;
        unsigned length=row_word(entry+2),span=(length+15u)&~15u;
        if(span>max)max=span;
        const uint8_t *src=bank+row_word(entry)*16;
        for(unsigned j=0;j<span-length;j++)assert(src[j]==0);
        unsigned used=0,count=0;
        const uint8_t *end=tile_rows(expected,reference,&count,shore_rows+shore_at[i]);
        assert(end==shore_rows+(i+1==DISTRICTS?sizeof(shore_rows):shore_at[i+1]));
        memset(cells,0,sizeof(cells));
        memset(grid,0xcc,sizeof(grid));
        memcpy((uint8_t *)grid+ROW_GRID-span,src,span);
        assert(collision_unpack(bank,length,grid,cells,&used));
        assert(count==used && !memcmp(cells,reference,used*sizeof(*cells)));
        assert(!memcmp(grid,expected,sizeof(grid)));
        assert(!decode(src+span-length,length-1,&used));
    }
    unsigned n=0;
    const uint8_t invalid[][9]={
        {129},                          // too many dictionary entries
        {0,255,0,0,0},                  // repeated row count of zero
        {0,255,HEIGHT,0,0,255,1,1,0},   // overwrite unread bytes
        {0,255,0,1,128,255,HEIGHT,0,0}, // missing cell
        {0,255,WIDTH,1,' ',255,HEIGHT,0,0},
        {0,255,HEIGHT+1,0,0}
    };
    for(unsigned i=0;i<sizeof(invalid)/sizeof(invalid[0]);i++)
        assert(!decode(invalid[i],sizeof(invalid[i]),&n));
    uint8_t blank[]={0,255,HEIGHT,0,0};
    assert(decode(blank,sizeof(blank),&n) && n==128);
    assert(!decode(blank,sizeof(blank)-1,&n));
    assert(!decode(blank,0,&n));
    printf("Collision matched %d districts and %d cells, %zu -> %zu bytes, longest read %u\n",
           DISTRICTS,DISTRICTS*ROW_GRID,sizeof(shore_rows),size,max);
    return 0;
}
