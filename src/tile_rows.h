#pragma once
// First row over blank space. Each following row patches its predecessor.
// Only the immutable map and cell dictionary are packed. Collected items,
// Cut and Rock Smash are reapplied by the normal game after every crossing.
static inline const uint8_t *tile_rows(uint8_t grid[HEIGHT][WIDTH],FieldCell *cells,
                                      unsigned *used,const uint8_t *p) {
    *used=128+*p++;
    for(unsigned k=128;k<*used;k++) {
        cells[k].tile=*p++;
        cells[k].ground=*p++;
    }
    for(unsigned z=0;z<HEIGHT;z++) {
        uint8_t *row=grid[z];
        if(z)memcpy(row,grid[z-1],WIDTH);
        else memset(row,' ',WIDTH);
        while(*p) {
            unsigned n=p[0],x=p[1];
            memset(row+x,p[2],n);
            p+=3;
        }
        ++p;
    }
    return p;
}
