#include "forms.h"
#include "battle_data.h"
#include <stdio.h>

const char *form_label(uint16_t id,char out[FORM_LABEL_SIZE]) {
    const BdSpecies *sp=bd_species(id);
    if(!sp)return "";
    const char *p="",*s="";
    if(id>=BD_FIRST_MEGA_POKEMON && id!=BD_MARSHADOW_ZENITH) {
        p="Mega ";
        switch(id) {
            case BD_CHARIZARD_MEGA_X:case BD_MEWTWO_MEGA_X:case BD_RAICHU_MEGA_X:s=" X";break;
            case BD_CHARIZARD_MEGA_Y:case BD_MEWTWO_MEGA_Y:case BD_RAICHU_MEGA_Y:s=" Y";break;
            case BD_LUCARIO_MEGA_Z:s=" Z";break;
            case BD_STEELIX_CRYSTAL_MEGA:p="Mega Crystal ";break;
            case BD_VICTREEBEL_VALENCIA_MEGA:p="Mega Valencian ";break;
        }
    } else if(id>=BD_RATTATA_ALOLA && id<=BD_PERSIAN_ALOLA)p="Alolan ";
    else if(id>=BD_PONYTA_GALAR && id<=BD_MOLTRES_GALAR)p="Galarian ";
    else if(id>=BD_GROWLITHE_HISUI && id<=BD_TYPHLOSION_HISUI)p="Hisuian ";
    else if(id>=BD_CATERPIE_VALENCIA && id<=BD_PARASECT_VALENCIA)p="Valencian ";
    else if(id==BD_LAPRAS_PARTNER || (id>=BD_DRATINI_PARTNER && id<=BD_DRAGONITE_PARTNER))p="Partner ";
    else switch(id) {
        case BD_DUDUNSPARCE:return "Dudunsparce";
        case BD_WOOPER_PALDEA:p="Paldean ";break;
        case BD_TAUROS_COMBAT:s=" (Combat)";break;
        case BD_TAUROS_BLAZE:s=" (Blaze)";break;
        case BD_TAUROS_AQUA:s=" (Aqua)";break;
        case BD_ONIX_CRYSTAL:case BD_STEELIX_CRYSTAL:p="Crystal ";break;
        case BD_URSALUNA_BLOODMOON:p="Bloodmoon ";break;
        case BD_ROCKRUFF_OWN_TEMPO:s=" (Own Tempo)";break;
        case BD_LYCANROC_MIDNIGHT:s=" (Midnight)";break;
        case BD_LYCANROC_DUSK:s=" (Dusk)";break;
        case BD_GIMMIGHOUL_ROAMING:s=" (Roaming)";break;
        case BD_MEOWTH_ROCKET:p="Rocket ";break;
        case BD_ROTOM_HEAT:p="Heat ";break;
        case BD_ROTOM_WASH:p="Wash ";break;
        case BD_ROTOM_FROST:p="Frost ";break;
        case BD_ROTOM_FAN:p="Fan ";break;
        case BD_ROTOM_MOW:p="Mow ";break;
        case BD_AEGISLASH_SHIELD:s=" (Shield)";break;
        case BD_MIMIKYU_BUSTED:s=" (Busted)";break;
        case BD_CHERRIM_SUNSHINE:s=" (Sunshine)";break;
        case BD_MARSHADOW_ZENITH:p="Zenith ";break;
        default:return sp->name;
    }
    snprintf(out,FORM_LABEL_SIZE,"%s%s%s",p,sp->name,s);
    return out;
}
