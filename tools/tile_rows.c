// Build the collision, surface and forest grids once with the actual game
// code. Not running the crown search during travel keeps audio continuous.
#include <stdio.h>
#include "../src/world.c"
#include "../src/tile_rows.h"

static uint8_t data[HEIGHT*(3*WIDTH+1)+257];
static size_t pack(void) {
    _Static_assert(WIDTH<256,"Run positions fit in a byte");
    uint8_t *p=data;
    *p++=next_cell-128;
    for(unsigned i=128;i<next_cell;i++) {
        *p++=field_cells[i].tile;
        *p++=field_cells[i].ground;
    }
    for(unsigned z=0;z<HEIGHT;z++) {
        const uint8_t *row=tiles[z];
        for(unsigned x=0;x<WIDTH;) {
            if(row[x]==(z?tiles[z-1][x]:' ')) {x++;continue;}
            unsigned start=x++;
            while(x<WIDTH && row[x]==row[start])x++;
            *p++=x-start; *p++=start; *p++=row[start];
        }
        *p++=0;
    }
    static uint8_t check[HEIGHT][WIDTH];
    static FieldCell cells[256];
    unsigned used=0;
    assert(tile_rows(check,cells,&used,data)==p && used==next_cell);
    assert(!memcmp(tiles,check,sizeof(tiles)));
    assert(!memcmp(cells+128,field_cells+128,(next_cell-128)*sizeof(*cells)));
    return p-data;
}
int main(void) {
    unsigned offset[DISTRICTS],total=0;
    puts("// Generated and round-tripped by tools/tile_rows.c");
    puts("static const uint8_t shore_rows[]={");
    for(int i=0;i<DISTRICTS;i++) {
        select_shore(i);
        size_t n=pack();
        offset[i]=total;
        total+=n;
        for(size_t k=0;k<n;k++)printf("%u,%s",data[k],k%32==31?"\n":"");
        puts("");
    }
    puts("};\nstatic const unsigned shore_at[]={");
    for(int i=0;i<DISTRICTS;i++)printf("%u,",offset[i]);
    puts("};");
    fprintf(stderr,"Verified %d district grids, %u bytes including dictionary.\n",DISTRICTS,total);
    return fflush(stdout)!=0 || ferror(stdout);
}
