#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "party.h"

// trainer_at() returns immutable metadata valid for the lifetime of the game.
// class_id and id are one-based, as in loadtrainer. The public roster index
// is zero-based. Names include both owners for paired battles.
typedef struct Trainer {
    const char *name, *title;
    uint16_t items[2]; // trainer bag, separate from individual held items
    uint16_t offset;   // byte offset in the generated party data
    uint8_t class_id, id, level, partner_class; // level is the highest on the team
    // These fields are initialized directly by the compiler, never serialized.
    uint8_t count:3, split:2, doubles:1, tournament:1, challenge:1;
    uint8_t mega_mask:6, mega:1; // permitted party slots, never a per-species override
} Trainer;

enum {
    TRAINER_KUKUI, TRAINER_BLUE, TRAINER_BLUE_CHALLENGE,
    TRAINER_KUKUI_GEETA, TRAINER_BLUE_RED, TRAINER_BLUE_RED_CHALLENGE,
    TRAINER_STORY_FIRST
};

unsigned trainer_count(void);
const Trainer *trainer_at(unsigned i);
unsigned trainer_reward(unsigned i); // primary class rate times its last level, zero in tournament mode
// Full map battle base, before the four installments and multiplier items.
// A story pair contributes both final levels. Tournament doubles are a
// single primary-class reward at level 100. Tournament singles pay nothing.
unsigned trainer_base_reward(unsigned i);
// Zero split means one owner, even for solo doubles (Luana, Lee).
// A nonzero split is the first partner slot. The two owners lead with
// slots 0 and split and replace only from their own section of the Party.
bool trainer_party(unsigned i, Party *out, uint32_t seed);

// The default party uses the listed held items and each row's own IV mode.
// A challenge row always has perfect IVs. TRAINER_MAX_IVS also enables them
// for regular rows when Challenge Mode has no separate team. Original Timeline
// requires the caller to disable Mega Evolution and use the substitute items.
enum { TRAINER_MAX_IVS = 1, TRAINER_ORIGINAL_TIMELINE = 2 };
bool trainer_party_mode(unsigned i, Party *out, uint32_t seed, unsigned options);
