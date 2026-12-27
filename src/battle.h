#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "bag.h"
#include "battle_data.h"
#include "party.h"

// The party format in party.h is authoritative. This unpacked, temporary
// view uses the source order HP, Attack, Defense, Speed, Sp.Atk, Sp.Def.
// PP excludes PP Up bits. Ability is the resolved ID, not the slot index.
typedef struct BattleMon {
    uint32_t exp;
    uint16_t species, item, move[4];
    uint16_t hp, max_hp, atk, def, spe, spa, spd;
    uint8_t level, pp[4], status, nature, ability;
    uint8_t ev[6], iv[6];
} BattleMon;

enum {
    BS_SLEEP=7, BS_POISON=8, BS_BURN=16, BS_FREEZE=32, BS_PARALYSIS=64, BS_TOXIC=128
};
typedef enum {
    BATTLE_IDLE, BATTLE_EVENT, BATTLE_CHOICE, BATTLE_SWITCH_REQUIRED,
    BATTLE_LEARN_REQUIRED, BATTLE_SHIFT_OFFER, BATTLE_DONE
} BattlePhase;
typedef enum {
    BATTLE_ONGOING, BATTLE_WON, BATTLE_LOST, BATTLE_FLED, BATTLE_CAUGHT
} BattleResult;
typedef enum {
    BATTLE_MOVE, BATTLE_SWITCH, BATTLE_RUN, BATTLE_BALL, BATTLE_POTION, BATTLE_LEARN,
    BATTLE_ITEM, BATTLE_BAIT, BATTLE_ROCK
} BattleAction;
typedef enum {
    BE_NONE, BE_APPEARED, BE_SEND, BE_RECALL, BE_USED, BE_MISS, BE_DAMAGE,
    BE_CRITICAL, BE_EFFECTIVE, BE_RESISTED, BE_IMMUNE, BE_FAILED, BE_STAT,
    BE_STATUS, BE_BLOCKED, BE_CURED, BE_RESIDUAL, BE_HEAL, BE_FAINT,
    BE_THROW, BE_SHAKE, BE_BREAK_FREE, BE_CAUGHT, BE_FLED, BE_NO_ESCAPE,
    BE_XP, BE_LEVEL, BE_LEARNED, BE_LOST, BE_DECLINED, BE_MEGA, BE_SAFARI_TOSS, BE_EFFECT, BE_PARTY_XP, BE_FIELD
} BattleEventKind;
enum { DOLL_NONE, DOLL_CREATE, DOLL_HIT, DOLL_BREAK };

// BE_APPEARED introduces the wild positions (1, 3) or the trainer (1).
// BE_SEND identifies each trainer lead, then the player leads, as well
// as all subsequent replacements. BE_MEGA identifies the transformed
// position with the new species in amount before its attack.
// For BE_USED side is the actor, target is the initial selected position,
// detail is 1 for a charge-only turn and 0 when the move can strike.
// BE_DAMAGE, BE_RESIDUAL and BE_HEAL refer to the affected side, with
// positive amount and the new HP already applied when the event appears.
// For BE_DAMAGE only, detail is the type multiplier in tenths (10 neutral)
// and b->acting is the attacking position, including multi-target moves.
typedef struct {
    BattleEventKind kind;
    uint8_t side, detail, target;
    uint16_t move, item;
    int amount;
    bool critical; // true only on a BE_DAMAGE event for this specific hit
    uint8_t doll; // BE_EFFECT on a Substitute, separate from real HP damage
    const char *message; // optional static text for ability/field events
} BattleEvent;

// Battler indices interleave teams. 0 / 2 are the player's left / right
// positions. 1 / 3 are the opposing positions. A team is index & 1, its
// partner is index ^ 2. An empty position has index == BATTLE_NO_SLOT.
enum { BATTLE_POSITIONS=4, BATTLE_GUEST_SLOT=PARTY_CAPACITY, BATTLE_NO_SLOT=255 };
enum { SAFARI_BALLS=30 };
typedef struct {
    uint8_t balls, factor, escape, eating, angry;
    bool active, flee;
} SafariState;
typedef enum {
    BW_CLEAR, BW_RAIN, BW_SUN, BW_SAND, BW_HAIL, BW_SNOW, BW_FOG
} BattleWeather;
typedef enum { BT_NONE, BT_ELECTRIC, BT_GRASSY, BT_MISTY, BT_PSYCHIC } BattleTerrain;
// constants/battle_constants.asm, in source map-override order.
typedef enum {
    BENV_PLAIN, BENV_CAVE, BENV_SAND, BENV_WATER, BENV_SNOW, BENV_VOLCANO,
    BENV_GRASS, BENV_TALL_GRASS, BENV_POND, BENV_UNDERWATER, BENV_MISTY,
    BENV_ELECTRIC, BENV_PSYCHIC, BENV_DARK, BENV_HOT_WATER, BENV_DIRT, BENV_ROCK
} BattleEnvironment;

typedef struct {
    int8_t stage[7]; // Attack, Defense, Speed, Sp.Atk, Sp.Def, accuracy, evasion
    uint8_t mirror[7]; // grouped positive deltas pending a Mirror Herb check
    uint8_t toxic_turn, type[2];
    uint8_t focus; // source Focus Energy and Dragon Cheer bits as 0, 1 or 2 stages
    bool seeded, flinch, confused;
    bool nightmare, curled, recharging, charging, charged, protected, endured;
    bool identified, miracle, infatuated, cursed, ingrain, aqua_ring, minimized;
    bool tormented, imprisoned, snatch, magic_coat, helping, trapped;
    bool destiny, grudge, transformed, suppressed, unburden, flash_fire;
    bool roost:1, power_trick:1, rage:1;
    bool berserk:1, hit_switch:1, eject_pack:1, pickpocket:1; // end-of-move reactions
    bool no_retreat:1, clear_last:1, clear_counter:1;
    uint8_t blood_moon:2; // independent of selected or called move history
    bool acted;
    uint8_t rage_count; // consecutive Rage only, separate from Rage Fist's rage_hits
    bool protean:1, eaten_custap:1, mimicry:1;
    uint8_t binder:2; // The source of Wrap can differ from Mean Look's trapper.
    bool binding_band:1, anchor:1, burst_airborne:1;
    uint8_t confusing, infatuator, seeder, trapper, binding, protect_chain;
    uint8_t encore, disable, taunt, yawn, perish, heal_block, embargo, magnet;
    uint8_t stockpile, rollout, fury, rampage, bide, uproar, syrup, lock_on;
    uint8_t charge_slot, charge_target, metronome, turns, used_slots, rage_hits;
    uint8_t last_target, last_hit_by, last_hit_category, last_slot;
    uint8_t focus_bonus, lock_target, cud, mimicked; // Lansat stacks independently
    uint8_t turn_hits, faint_on_entry; // hit categories, indirect HP loss and Supreme Overlord snapshot
    uint8_t illusion_slot; // appearance and nickname source while illusion is nonzero
    int8_t stock_def:4, stock_spd:4; // net stage changes applied by Stockpile
    uint16_t last_move, disabled_move, encore_move, choice_move, locked_move;
    uint16_t metronome_move; // actual attack, including a move called by Sleep Talk
    uint16_t substitute, bide_damage, last_received;
    uint16_t binding_move, protection, consumed_item, illusion, original_species;
} BattleEffects;

typedef struct {
    uint8_t reflect, light_screen, safeguard, mist, lucky_chant, tailwind;
    uint8_t spikes, toxic_spikes, faint_count;
    bool stealth_rock, bond_used;
    uint8_t syrup_used; // source party slot mask
} BattleTeam;

typedef struct {
    BattleAction action;
    uint16_t move, item;
    int8_t slot, target, priority;
    bool mega;
    int16_t bag_row; // selected pocket row, or -1 for an item chosen by ID
} BattleChoice;

typedef struct {
    Party *party, *enemy; // external trainer parties
    Bag *bag;
    PartyMon wild, wild_partner;
    BattleMon mon[BATTLE_POSITIONS];
    BattlePhase phase;
    BattleResult result;
    BattleEvent event;
    union {
        uint8_t active; // legacy alias for index[0]
        uint8_t index[BATTLE_POSITIONS]; // zero-based party member by position
    };
    uint8_t chooser; // input belongs to this player position, 0 or 2
    uint8_t recipient; // party index receiving experience or learning a move
    uint16_t learn_move;
    uint32_t rng;
    unsigned turn;
    bool trainer, doubles;
    // In a story pair, wild_partner holds the visiting trainer's private
    // member. No slot, held item, or EXP in the player's party is borrowed.
    uint8_t guest_class;
    uint8_t trainer_split; // set before begin for a pair of trainers (e.g. 3 + 3)
    uint8_t trainer_class[2]; // one-based source AI profiles, owner then partner
    uint8_t mega_mask[2]; // allowed party slots per team, defaults to all
    bool mega_key[2], mega_used[2]; // enable after begin, one Mega per team
    bool allow_box, boxed; // when boxed is true, store b->wild in the PC
    bool tournament, critical_capture, amulet_coin;
    // Optional scripted boss encounter. Set wild_mega after a single wild
    // begin, before advancing BE_APPEARED. Once weakened, only a Ball or
    // leaving (BATTLE_RUN) can end it. Ordinary wild battles ignore this.
    bool wild_mega, boss_weakened, roaming;
    SafariState safari;
    uint8_t boss_phase; // Zenith Marshadow uses three layers, 1..3
    uint8_t level_cap; // optional badge-dependent cap, zero means 100
    uint8_t location; // landmark at level-up, zero falls back to the wild met location
    uint8_t period; // wTimeOfDay for Morning Sun, Synthesis and Moonlight
    // engine/battle/core.asm pays participants, then eligible reserves.
    bool exp_share:1, sharing:1, shared_member:1;
    bool fixed_trap:1; // Scripted encounter in the past. Must fight or catch.
    bool trainer_id_known:1; // distinguish a real OT 0000 from an isolated battle
    bool shift_style:1; // enable after begin to offer a free switch in trainer singles
    bool switched:1; // a player replacement has already occurred this turn
    bool inverse:1; // Inverse Mode, set after begin before entrance abilities
    bool night, fishing, surfing, cave, caught_species;
    uint16_t caught_count, trainer_id, coins;
    const char *player_name; // optional field name for item, Ball and prize messages
    uint16_t trainer_items[2]; // original item IDs, cleared on use
    union {
        uint16_t overflow_item[2*PARTY_CAPACITY]; // both Bag and PC full on item return
        uint16_t tournament_item[2][PARTY_CAPACITY]; // tournaments replace normal item returns
    };
    uint8_t overflow_count;
    uint8_t critical_hits[PARTY_CAPACITY]; // successful player hits by party slot
    uint32_t money;
    BattleWeather weather;
    BattleTerrain terrain;
    BattleEnvironment environment;
    uint8_t weather_turns, terrain_turns, gravity, trick_room, mud_sport, water_sport;
    uint8_t echoed_voice;
    bool used_echo;
    BattleTeam team[2];

    // Internal state to resume after each presentation event.
    uint16_t revealed[2][BD_MOVE_SLOTS], counter_move[2]; // per-player-position AI observations
    BattleEffects effect[BATTLE_POSITIONS];
    BattleChoice choice[BATTLE_POSITIONS];
    uint8_t step, action, slot[4], first, acting, target, escapes, participants;
    uint8_t hits, shakes, pending, fainted, learn, hit_num, target_mask;
    uint16_t move, item, last_move, move_power;
    int damage, total_damage;
    bool crit, spread, parental, passed, blocked, move_succeeded;
    uint16_t entry_hp, right_entry_hp;
    uint8_t order[4], count, cursor, ready, pending_switch, resume;
    uint8_t mega_slot[2], replacement, payee, rewarded, reward_mask[4];
    uint8_t entered, called, attack_type, attack_category, turn_order[4];
    uint8_t redirect_rank[4], gas_mask; // relative ability age and current suppressions
    uint16_t wish_hp[4], future_move[4];
    uint16_t lost_item[2][7], knocked_off[2][7], recovery_id[13];
    uint8_t recycle_owner[2][7], recovery_owner[13];
    uint8_t trick_owner[2][7], disguise_broken[2][6];
    // One delayed attack per source column. The target is a field position,
    // the user is a party member, and damage is rolled only on arrival.
    uint8_t wish[4], future[4], future_user[4], future_target[4], healing_wish[4];
    uint8_t victim, forced, saved_step, reward_next;
    uint8_t cue_head, cue_count;
    BattleEvent cue[32];
} Battle;

// Recalculation preserves missing HP and leaves fainted party members
// fainted. Set hp=max_hp explicitly when generating a fresh member.
void battle_recalc(BattleMon *mon);
uint32_t battle_xp_for_level(uint16_t species,int level);

// party and bag remain owned by the field. battle_begin copies wild.
void battle_init(Battle *b,Party *party,Bag *bag,uint32_t seed);
bool battle_begin(Battle *b,const PartyMon *wild);
BattleEnvironment battle_environment(const Battle *b);
bool battle_shiny(const Battle *b,int position); // visible personality, including Illusion
bool battle_remaining(const Battle *b,bool opponent); // active or reserve able to fight
// Read-only move menu queries. Both arguments are field positions, not party
// slots. Matchup uses the displayed target's type chart only (neutral = 10).
// Return -1 for invalid inputs or no applicable chart, including status moves.
int battle_move_type(const Battle *b,int side,uint16_t move);
int battle_matchup(const Battle *b,int side,int target,uint16_t move);
// True when the current player has no usable attack even after accounting
// for held items, move restrictions and forced continuations.
bool battle_must_struggle(const Battle *b);
// move slot 0..3 or party slot 0..5 for switching. Ball, run and potion
// ignore slot. A potion treats the active member. Invalid actions leave
// the current choice intact. Without a usable move, any slot uses Struggle.
// For BATTLE_LEARN, slot 0..3 replaces an old move and -1 declines.
// BATTLE_SHIFT_OFFER accepts BATTLE_SWITCH with a reserve or -1 to stay.
// At BATTLE_SWITCH_REQUIRED, query BATTLE_RUN for a wild KO escape attempt.
bool battle_can_choose(const Battle *b,BattleAction action,int slot);
bool battle_choose(Battle *b,BattleAction action,int slot);
bool battle_advance(Battle *b);
void battle_text(const Battle *b,char line0[36],char line1[36]);

// The enemy trainer's party must remain live for the battle. Wild records
// are copied. In doubles, submit one choice per conscious player position.
// A selected target is a position (0..3), or -1 for an automatic target.
// A spread move needs just one choice. The mask is a bit per position.
// BATTLE_ITEM uses slot=party member, target=move slot (-1 unless PP).
// BATTLE_BALL accepts the full item ID, or 0 for a normal Poké Ball.
// Undo only withdraws an unexecuted first choice while choosing the second.
bool battle_begin_trainer(Battle *b,Party *enemy,bool doubles);
bool battle_begin_guest(Battle *b,Party *enemy,const PartyMon *ally,uint8_t guest_class);
bool battle_begin_double(Battle *b,const PartyMon *first,const PartyMon *second);
// A Safari encounter has no player battler. Pass the session's remaining
// Ball count, then keep b->safari.balls after the encounter.
bool battle_begin_safari(Battle *b,const PartyMon *wild,unsigned balls);
uint8_t battle_target_mask(const Battle *b,int move_slot);
bool battle_can_mega(const Battle *b,int battler);
bool battle_can_target(const Battle *b,BattleAction action,int slot,int target,uint16_t item,bool mega);
bool battle_choose_target(Battle *b,BattleAction action,int slot,int target,uint16_t item,bool mega);
// Queue the highlighted stack for this battler. Opening the Bag for the
// other position in doubles may change the cursor before this action runs.
// Unlike the capture command, a confirmed Bag throw against a Trainer
// spends the Ball and the turn, but can never start a capture.
bool battle_choose_item(Battle *b,uint16_t item,int row,int slot,int move);
// Run menu feedback is available even when the Trainer command is illegal.
bool battle_menu_run(Battle *b);
bool battle_undo(Battle *b);
