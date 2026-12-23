// Write the same terrain and object grids the cartridge uses to the art baker.
#include <stdio.h>
#include <stdlib.h>
#include "../src/world.h"

int main(int argc,char **argv) {
    if (argc<2 || argc>3) return 1;
    FILE *out=fopen(argv[1],"wb");
    if (!out) return 1;
    Game g;
    start_game(&g);
    if (argc==3) {
        int area=atoi(argv[2]);
        if ((unsigned)area>=AREAS) return 1;
        field_arrive(&g,area);
    }
    fputc(WIDTH,out);
    fputc(HEIGHT,out);
    for (int z=0;z<HEIGHT;z++)
        for (int x=0;x<WIDTH;x++) fputc(ground_at(x,z),out);
    for (int z=0;z<HEIGHT;z++)
        for (int x=0;x<WIDTH;x++) fputc(tile(x,z),out);
    for (int z=0;z<HEIGHT;z++)
        for (int x=0;x<WIDTH;x++) fputc(block_at(x,z),out);
    return ferror(out) || fclose(out);
}
