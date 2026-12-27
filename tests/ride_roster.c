// Metadata from the same tables and spelling as the party menu.
#include <stdio.h>
#include "ride_roster.h"
#include "../src/forms.h"
int main(void) {
    Bag bag={0};
    puts("move\tid\tname\tvia\tfrom\tmega\tparent");
    for(int trip=0;trip<TRIPS;trip++) {
        int move=moves[trip];
        if(!bag_add(&bag,bag_field_disc(move),1))return 1;
        ride_roster(&bag,move);
        for(unsigned s=1;s<=BD_NUM_POKEMON;s++) {
            if(!catalog[s].via)continue;
            PartyMon p;
            ride_member(&bag,&p,s,move);
            char dest[FORM_LABEL_SIZE],src[FORM_LABEL_SIZE];
            printf("%s\t%u\t%s\t%u\t%s\t%d\t%u\n",bd_move(move)->name,s,
                   form_label(s,dest),catalog[s].via,form_label(catalog[s].from,src),
                   s>=BD_FIRST_MEGA_POKEMON && s!=BD_MARSHADOW_ZENITH,bd_parent_species(s));
        }
    }
}
