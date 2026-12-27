// IslandWalker turn engine. Gameplay advances only on a command or a request
// for the next event, independently of animation timing and audio playback.
#include "battle.h"
#include "care.h"
#include "island_time.h"
#include <stdio.h>
#include <string.h>

enum { ATK, DEF, SPE, SPA, SPD, ACC, EVA };
enum { PLAYER, WILD };
enum { FOUR = BD_MOVE_SLOTS, NO_SLOT = FOUR };
enum { INDIRECT_LOSS=1, DIRECT_HIT=BD_PHYSICAL|BD_SPECIAL };

static int min_i(int a,int b) { return a<b?a:b; }
static int max_i(int a,int b) { return a>b?a:b; }

// The six IVs come from home/ivs.asm via party_read(). CalcMonStatC in
// engine/pokemon/move_mon.asm truncates EVs before multiplication, then
// applies the nature to a whole-number stat. A neutral nature cancels out.
void battle_recalc(BattleMon *m) {
    const BdSpecies *s=bd_species(m->species);
    if (!s || !m->level || m->level>100) return;
    const int base[]={s->hp,s->atk,s->def,s->spe,s->spa,s->spd};
    uint16_t *dest[]={&m->max_hp,&m->atk,&m->def,&m->spe,&m->spa,&m->spd};
    int nature=m->nature&31;
    int lost=max_i(0,m->max_hp-m->hp);
    for (int i=0;i<6;i++) {
        int stat=(2*base[i]+(m->iv[i]&31)+m->ev[i]/4)*m->level/100;
        stat=min_i(999,stat+(i?5:m->level+10));
        if (!i && s->hp==1) stat=1;
        if (i && nature<25) {
            int scale=10+(nature/5==i-1)-(nature%5==i-1);
            stat=stat*scale/10;
        }
        *dest[i]=(uint16_t)stat;
    }
    if (m->hp) m->hp=(uint16_t)max_i(1,m->max_hp-lost);
}

uint32_t battle_xp_for_level(uint16_t species,int level) {
    return bd_xp(species,level);
}

// Keep rolls local so overworld RNG and idle time never affect a battle.
static unsigned roll(Battle *b) {
    uint32_t x=b->rng;
    x^=x<<13;
    x^=x>>17;
    x^=x<<5;
    b->rng=x;
    return x>>16;
}

static int byte_roll(Battle *b) { return roll(b)>>8; }
static int pick(Battle *b,int n) { return (int)(roll(b)*n>>16); }
static bool chance(Battle *b,int percent) {
    return percent>=100 || (percent>0 && byte_roll(b)<percent*255/100);
}


enum {
    SEND, ENTRY, CHOOSE, MEGA, ACTION, USE_MOVE, RESOLVE, HIT, AFTER_HIT,
    SECONDARY, END_MOVE, ITEMS, END_ACTION, RESIDUAL, SHAKE, XP, LEVEL, LEARN,
    REPLACE, ASK_NEXT, RETURN_TO_MENU, SHIFT_RECALL, SHIFT_SEND, RECALL, CHECK_FAINT, BOSS_CHOICE,
    SAFARI_MENU, SAFARI_REPLY, DONE, FINISHED
};
enum {
    HEAL_POTION, HEAL_ORAN, HEAL_SITRUS, HEAL_DRAIN, HURT_SEED, HURT_RECOIL,
    HURT_POISON, HURT_BURN, HURT_TOXIC, BLOCK_FLINCH, BLOCK_SLEEP, BLOCK_FROZEN,
    BLOCK_PARALYSIS, GOT_FOCUS, GOT_SEEDED, GOT_POISON, GOT_BURN, GOT_PARALYSIS,
    GOT_SLEEP, GOT_ITEM, CURE_SLEEP, CURE_FREEZE, CURE_POISON, SAME_STATUS
};

enum { NOTE, ABILITY, ITEM, WEATHER, TERRAIN, CHANGE, PROTECTION, DROP };
enum { LEFT=0, RIGHT=2, POS=4, ABSENT=BATTLE_NO_SLOT };
static unsigned bit(int n) { return 1u<<n; }
static int team(int s) { return s&1; }
static int partner(int s) { return s^2; }
// The facing position keeps the singles queue indexed by receiving side.
// Both attackers can target the same slot in doubles.
static int future_slot(int source) { return source^1; }
static int first_in(unsigned mask) {
    for (int s=0;s<POS;s++) if (mask&bit(s)) return s;
    return -1;
}
static int population(unsigned mask) {
    int n=0;
    for (;mask;mask&=mask-1) n++;
    return n;
}
static bool present(const Battle *b,int s) {
    return (unsigned)s<POS && b->index[s]!=ABSENT;
}
static bool alive(const Battle *b,int s) {
    return present(b,s) && b->mon[s].hp;
}
static unsigned living(const Battle *b,int t) {
    unsigned mask=0;
    for (int s=t;s<POS;s+=2) if (alive(b,s)) mask|=bit(s);
    return mask;
}
static int foe(const Battle *b,int s) {
    return alive(b,s^1)?s^1:alive(b,s^3)?s^3:s^1;
}
static int position(const Battle *b,int t,int slot) {
    for (int s=t;s<POS;s+=2) if (present(b,s) && b->index[s]==slot) return s;
    return -1;
}
static Party *side_party(const Battle *b,int s) {
    return team(s)?b->enemy:b->party;
}
static bool guest_lane(const Battle *b,int s) {
    return s==RIGHT && b->guest_class;
}
static PartyMon *record(Battle *b,int s) {
    if (guest_lane(b,s)) return &b->wild_partner;
    if (team(s) && !b->trainer) return s==WILD?&b->wild:&b->wild_partner;
    return party_at(side_party(b,s),b->index[s]);
}
static const PartyMon *read_record(const Battle *b,int s) {
    if (guest_lane(b,s)) return &b->wild_partner;
    if (team(s) && !b->trainer) return s==WILD?&b->wild:&b->wild_partner;
    return party_peek(side_party(b,s),b->index[s]);
}
bool battle_shiny(const Battle *b,int s) {
    if (!b || !present(b,s)) return false;
    // GetBattleAppearanceIVs reads the user's original personality under
    // Transform. Illusion alone borrows a party member's display data.
    if (b->effect[s].illusion)
        return party_shiny(party_peek(side_party(b,s),b->effect[s].illusion_slot));
    return party_shiny(read_record(b,s));
}
static bool valid_member(const PartyMon *raw) {
    if (!raw || (raw->bytes[PM_FORM]&PARTY_EGG)) return false;
    BattleMon m;
    party_read(raw,&m);
    if (!bd_species(m.species) || !m.level || m.level>100 || !m.hp || m.hp>m.max_hp)
        return false;
    for (int i=0;i<FOUR;i++)
        if (m.move[i] && !bd_move(m.move[i])) return false;
    return true;
}

static bool available(const Battle *b,int t,int slot) {
    return position(b,t,slot)<0 && valid_member(party_peek(side_party(b,t),slot));
}
static int reserve(const Battle *b,int t) {
    for (int i=0;i<party_count(side_party(b,t));i++) if (available(b,t,i)) return i;
    return -1;
}
bool battle_remaining(const Battle *b,bool opponent) {
    int t=opponent?WILD:PLAYER;
    // DoublesProcessFaint checks the player's six even with a guest standing.
    if (b && b->guest_class && !opponent) return alive(b,PLAYER) || reserve(b,t)>=0;
    return b && (living(b,t) || reserve(b,t)>=0);
}
static int gender(const Battle *b,int s) {
    const BattleMon *m=b->mon+s;
    switch (bd_species(m->species)->gender) {
    case 0: return 0;
    case 254: return 1;
    case 255: return -1;
    }
    return (read_record(b,s)->bytes[PM_FORM]&PARTY_FEMALE)!=0;
}
static bool opposite(const Battle *b,int a,int d) {
    return gender(b,a)>=0 && gender(b,d)>=0 && gender(b,a)!=gender(b,d);
}
static bool typed(const Battle *b,int s,int type) {
    const uint8_t *types=b->effect[s].type;
    return types[0]==type || types[1]==type;
}
static bool move_flag(const BdMove *move,uint32_t flag) {
    return move && (move->flags&flag);
}
static bool has_item(const Battle *b,int s,int id) {
    return !b->effect[s].embargo && b->mon[s].item==id;
}
static int held(const Battle *b,int s) {
    const BagItem *item=bag_item(b->mon[s].item);
    return item && !b->effect[s].embargo?item->held:BAG_HELD_NONE;
}
static bool berry(int item) {
    const BagItem *def=bag_item(item);
    return def && def->pocket==BAG_BERRIES && item>=BAG_PECHA_BERRY;
}
static bool form_ability(int id) {
    return id==BD_DISGUISE || id==BD_STANCE_CHANGE || id==BD_BATTLE_BOND;
}
static bool fixed_ability(int id) {
    return form_ability(id) || id==BD_NEUTRALIZING_GAS;
}
static int ability(const Battle *b,int s) {
    if (!present(b,s)) return BD_NO_ABILITY;
    int a=b->mon[s].ability;
    if (b->effect[s].suppressed) return BD_NO_ABILITY;
    if (a && !fixed_ability(a) && !has_item(b,s,BAG_ABILITY_SHIELD))
        for (int i=0;i<POS;i++)
            if (alive(b,i) && b->mon[i].ability==BD_NEUTRALIZING_GAS &&
                !b->effect[i].suppressed) return BD_NO_ABILITY;
    return a;
}
static bool team_has(const Battle *b,int t,int id) {
    for (int s=t;s<POS;s+=2) if (alive(b,s) && ability(b,s)==id) return true;
    return false;
}
static bool any_has(const Battle *b,int id) {
    return team_has(b,0,id) || team_has(b,1,id);
}
static int defense_ability(const Battle *b,int a,int d) {
    int id=ability(b,d);
    if (a!=d && ability(b,a)==BD_MOLD_BREAKER && !has_item(b,d,BAG_ABILITY_SHIELD))
        switch (id) {
        case BD_BATTLE_ARMOR: case BD_SHELL_ARMOR: case BD_BULLETPROOF:
        case BD_CRYSTAL_BODY: case BD_CRYSTAL_MEMORY: case BD_CACOPHONY:
        case BD_CLEAR_BODY: case BD_AURA_GUARD: case BD_DAMP: case BD_DISGUISE:
        case BD_HEAVY_METAL: case BD_LIGHT_METAL: case BD_MINDS_EYE:
        case BD_DRY_SKIN: case BD_FILTER: case BD_FLASH_FIRE: case BD_FLOWER_GIFT:
        case BD_FRIEND_GUARD: case BD_FUR_COAT: case BD_GOOD_AS_GOLD: case BD_HYPER_CUTTER:
        case BD_IMMUNITY: case BD_INNER_FOCUS: case BD_INSOMNIA: case BD_KEEN_EYE:
        case BD_LEAF_GUARD: case BD_LEVITATE: case BD_LIGHTNINGROD: case BD_LIMBER:
        case BD_MAGIC_BOUNCE: case BD_MAGMA_ARMOR: case BD_MARVEL_SCALE:
        case BD_MOTOR_DRIVE: case BD_MULTISCALE: case BD_OBLIVIOUS: case BD_OVERCOAT:
        case BD_OWN_TEMPO: case BD_SAND_VEIL: case BD_SAP_SIPPER: case BD_SHIELD_DUST:
        case BD_SIMPLE: case BD_SNOW_CLOAK: case BD_SOLID_ROCK: case BD_SOUNDPROOF:
        case BD_STICKY_HOLD: case BD_STORM_DRAIN: case BD_STURDY: case BD_SUCTION_CUPS:
        case BD_TANGLED_FEET: case BD_THICK_FAT: case BD_UNAWARE: case BD_VITAL_SPIRIT:
        case BD_VOLT_ABSORB: case BD_WATER_ABSORB: case BD_WATER_VEIL: case BD_WHITE_SMOKE:
        case BD_WONDER_GUARD: case BD_WONDER_SKIN: case BD_BIG_PECKS: case BD_CONTRARY:
        case BD_TELEPATHY: case BD_ARMOR_TAIL: case BD_PASTEL_VEIL: case BD_SWEET_VEIL:
            return BD_NO_ABILITY;
        }
    return id;
}
static bool defended_by(const Battle *b,int a,int d,int id) {
    return defense_ability(b,a,d)==id ||
        (alive(b,partner(d)) && defense_ability(b,a,partner(d))==id);
}
static bool damp_blocks(const Battle *b,int user) {
    // StoredPartnerHasAbility preserves the attacker's own side. Mold
    // Breaker can bypass either opposing Damp unless an Ability Shield is active.
    if (team_has(b,team(user),BD_DAMP)) return true;
    for (int d=team(user)^1;d<POS;d+=2)
        if (alive(b,d) && defense_ability(b,user,d)==BD_DAMP) return true;
    return false;
}
static int weather(const Battle *b) {
    return any_has(b,BD_CLOUD_NINE)?BW_CLEAR:b->weather;
}
static int local_weather(const Battle *b,int s) {
    int w=weather(b);
    if ((w==BW_RAIN || w==BW_SUN) && has_item(b,s,BAG_UTILITY_UMBRELLA)) return BW_CLEAR;
    return w;
}
// MoveEffectiveWeather / MoveTargetEffectiveWeather give Mega Sol
// sunlight for its own move only, even through a Utility Umbrella.
static int move_weather(const Battle *b,int user,int affected) {
    return ability(b,user)==BD_MEGA_SOL?BW_SUN:local_weather(b,affected);
}
static bool grounded(const Battle *b,int s) {
    if (b->gravity || b->effect[s].ingrain || has_item(b,s,BAG_IRON_BALL)) return true;
    return (!typed(b,s,BD_FLYING) || b->effect[s].roost) && ability(b,s)!=BD_LEVITATE &&
           !b->effect[s].magnet && !has_item(b,s,BAG_AIR_BALLOON);
}
// Terrain_CheckBattlerGrounded checks the hidden turn even when an
// Iron Ball or Gravity removes an ordinary Ground-type immunity.
static bool terrain_grounded(const Battle *b,int s) {
    const BattleEffects *e=b->effect+s;
    if (e->charging) switch (e->locked_move) {
        case BD_FLY: case BD_BOUNCE: case BD_DIG: case BD_DIVE:
        case BD_SHADOW_FORCE: case BD_PHANTOM_FORCE: return false;
    }
    return grounded(b,s);
}
static bool contact(const Battle *b,int s,const BdMove *m) {
    return move_flag(m,BD_MOVE_CONTACT) &&
        !(move_flag(m,BD_MOVE_PUNCH) && has_item(b,s,BAG_PUNCHING_GLOVE));
}
static bool guarded_contact(const Battle *b,int s,const BdMove *m) {
    return contact(b,s,m) && !has_item(b,s,BAG_PROTECTIVE_PADS);
}
static bool is_mega(const Battle *b,int s) {
    return present(b,s) && b->mega_used[team(s)] && b->mega_slot[team(s)]==b->index[s];
}
static bool bound_item(const Battle *b,int s) {
    return b->mon[s].item && (bag_is_mail(b->mon[s].item) || is_mega(b,s) ||
           (b->mon[s].species==BD_EEVEE_PARTNER && b->mon[s].item==BAG_EEVIUM) ||
           bd_mega(b->effect[s].original_species,b->mon[s].item));
}

// engine/items/eevium.asm only changes the active copy of Partner Eevee's
// Last Resort and Trump Card. The original slots and their PP travel home.
static uint16_t eevium_move(const BattleMon *m,uint16_t id) {
    if (m->species!=BD_EEVEE_PARTNER || m->item!=BAG_EEVIUM) return id;
    if (id==BD_LAST_RESORT) return BD_EVO_BOOST;
    if (id==BD_TRUMP_CARD) return BD_VEE_CREATE;
    return id;
}
static void eevium_moves(BattleMon *m) {
    if (m->species!=BD_EEVEE_PARTNER || m->item!=BAG_EEVIUM) return;
    for (int i=0;i<FOUR;i++) m->move[i]=eevium_move(m,m->move[i]);
}

static int replacement_slot(const Battle *b,int s) {
    if (guest_lane(b,s)) return -1;
    int start=0,end=party_count(side_party(b,s));
    if (b->trainer_split && team(s)) {
        if (s==WILD) end=min_i(end,b->trainer_split);
        else start=b->trainer_split;
    }
    for (int i=start;i<end;i++) if (available(b,team(s),i)) return i;
    return -1;
}

// Persist only changes to a real party record. Temporary forms, Trace,
// Transform and Mimic live exclusively in the battle view.
static void sync_member(Battle *b,int s) {
    if (!present(b,s)) return;
    PartyMon *p=record(b,s);
    BattleMon m;
    party_read(p,&m);
    BattleMon *v=b->mon+s;
    m.hp=min_i(v->hp,m.max_hp);
    m.status=v->status;
    m.item=v->item;
    if (!b->effect[s].transformed)
        for (int i=0;i<FOUR;i++)
            if (eevium_move(&m,m.move[i])==v->move[i]) m.pp[i]=v->pp[i];
    party_write(p,&m);
}
static void sync_all(Battle *b) {
    for (int s=0;s<POS;s++) sync_member(b,s);
}
static void refresh(Battle *b,int s) {
    if (!present(b,s)) return;
    BattleMon old=b->mon[s];
    party_read(record(b,s),b->mon+s);
    BattleMon *v=b->mon+s;
    if (b->effect[s].transformed) {
        old.hp=v->hp; old.max_hp=v->max_hp; old.item=v->item;
        old.level=v->level; old.exp=v->exp; old.status=v->status;
        *v=old;
        return;
    }
    if (old.species!=v->species && bd_species(old.species)) {
        v->species=old.species;
        uint16_t hp=v->hp,max_hp=v->max_hp;
        battle_recalc(v);
        v->hp=hp; v->max_hp=max_hp;
    }
    v->ability=old.ability;
    eevium_moves(v);
    int slot=b->effect[s].mimicked;
    if (slot) {
        v->move[slot-1]=old.move[slot-1];
        v->pp[slot-1]=old.pp[slot-1];
    }
}

// A step may announce several simultaneous effects, such as an Intimidate
// on both foes. The FIFO drains before the next step changes the board.
static bool queue(Battle *b,BattleEventKind kind,int side,int detail,int amount,
                  uint16_t item,const char *message) {
    if (b->cue_count>=sizeof(b->cue)/sizeof(*b->cue)) return false;
    b->cue[b->cue_count++]=(BattleEvent){
        .kind=kind,.side=side,.target=b->target,.detail=detail,.move=b->move,
        .item=item,.amount=amount,.critical=kind==BE_DAMAGE && b->crit,.message=message
    };
    return true;
}
static bool emit(Battle *b,BattleEventKind kind,int s,int detail,int amount) {
    return queue(b,kind,s,detail,amount,b->item,NULL);
}
static bool note(Battle *b,int s,const char *text) {
    return queue(b,BE_EFFECT,s,NOTE,0,0,text);
}
static bool doll_note(Battle *b,int s,unsigned action) {
    if(!note(b,s,action==DOLL_CREATE?"made a substitute!":NULL))return false;
    b->cue[b->cue_count-1].doll=action;
    return true;
}
static bool ability_note(Battle *b,int s,const char *text) {
    return queue(b,BE_EFFECT,s,ABILITY,ability(b,s),0,text);
}
static bool item_note(Battle *b,int s,int id,const char *text) {
    return queue(b,BE_EFFECT,s,ITEM,0,id,text);
}
static bool field_note(Battle *b,const char *text) {
    return queue(b,BE_FIELD,b->acting,NOTE,0,0,text);
}
static bool failed(Battle *b,int s) { return emit(b,BE_FAILED,s,0,0); }
static bool immune(Battle *b,int s) { return emit(b,BE_IMMUNE,s,0,0); }
static bool heal(Battle *b,int side,int detail,int amount) {
    BattleMon *m=b->mon+side;
    if (!m->hp || m->hp>=m->max_hp) return false;
    amount=min_i(amount,m->max_hp-m->hp);
    m->hp+=amount;
    return emit(b,BE_HEAL,side,detail,amount);
}

// SubtractHP and confusion both set the Assurance flag. Neither
// triggers Focus Punch, Shell Trap, Counter or Metal Burst.
static int indirect_loss(Battle *b,int s,int amount) {
    BattleMon *m=b->mon+s;
    amount=min_i(m->hp,amount);
    if (amount) b->effect[s].turn_hits|=INDIRECT_LOSS;
    m->hp-=amount;
    return amount;
}
static bool hurt(Battle *b,int side,int detail,int amount) {
    amount=indirect_loss(b,side,max_i(1,amount));
    return emit(b,BE_RESIDUAL,side,detail,amount);
}

static bool residual_damage(Battle *b,int s,int amount,const char *message) {
    BattleMon *m=&b->mon[s];
    if (!m->hp || ability(b,s)==BD_MAGIC_GUARD) return false;
    amount=indirect_loss(b,s,max_i(1,amount));
    return queue(b,BE_RESIDUAL,s,0,amount,0,message);
}

static bool ordered_trainer(const Battle *b,int s);
#include "battle_stats.inc"
#include "battle_conditions.inc"
#include "battle_items.inc"
#include "battle_forms.inc"
#include "battle_moves.inc"
#include "battle_hits.inc"
#include "battle_safari.inc"
#include "battle_rewards.inc"
#include "battle_residual.inc"
#include "battle_turn.inc"
#include "battle_text.inc"
