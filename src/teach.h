#pragma once
#include "battle.h"

// Shared LearnMove rules from engine/pokemon/learn.asm. The caller checks
// how the move is offered (machine, tutor or reminder) before committing.
static inline bool teach_move(BattleMon *m, uint16_t move, int slot, bool preview) {
    const BdMove *lesson = bd_move(move);
    if (!lesson) return false;
    int vacancy = -1;
    bool choice = false;
    for (int k = 0; k < BD_MOVE_SLOTS; ++k) {
        if (m->move[k] == move) return false;
        if (!m->move[k] && vacancy < 0) vacancy = k;
        if (preview && !bd_hm_move(m->move[k])) choice = true;
    }
    if (preview) return choice;
    if (vacancy >= 0) slot = vacancy;
    if ((unsigned)slot >= BD_MOVE_SLOTS || bd_hm_move(m->move[slot])) return false;
    m->move[slot] = move;
    m->pp[slot] = lesson->pp;
    return true; // party_write clears boosts on a replaced move
}
