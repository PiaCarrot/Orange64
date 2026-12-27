"""Check the generated C lookup, every PFX1 descriptor, and IW move roles."""
from argparse import ArgumentParser
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from move_analogs import OUTPUT, assignments, render
from qa_temp import scratch, scratch_env


def check_roles(rows):
    def mismatches(attribute):
        return {move.key: donor.key for move, donor, *_ in rows
                if getattr(move, attribute) != getattr(donor, attribute)}

    # These differences are intentional. The battle engine must use the
    # actual move when choosing sides, damage, contact and held-item checks.
    assert mismatches('contact') == {
        'PHANTOM_FORCE': 'SHADOW_FORCE', 'DRAINING_KISS': 'SWEET_KISS'}
    assert mismatches('target') == {
        'GRASSY_TERRAIN': 'AROMATHERAPY', 'MISTY_TERRAIN': 'MIST',
        'ELECTRIC_TERRAIN': 'CHARGE', 'MAKE_IT_RAIN': 'PAY_DAY',
        'STRUGGLE_BUG': 'BUG_BUZZ', 'BOOMBURST': 'HYPER_VOICE'}
    assert mismatches('category') == {
        'INFERNAL_PARADE': 'SACRED_FIRE', 'BEAK_BLAST': 'AURA_SPHERE',
        'METEOR_ASSAULT': 'FOCUS_BLAST', 'MAKE_IT_RAIN': 'PAY_DAY',
        'DRAINING_KISS': 'SWEET_KISS', 'MISTY_EXPLOSION': 'EXPLOSION'}
    assert len(mismatches('element')) == 40
    for move, donor, wii, kind, masks, note in rows:
        assert 0 < wii <= 467 and 0 < len(masks) <= 6 and note
        if move.target in ('BOTH_FOES', 'ALL_OTHERS'):
            assert kind == 1  # phased delivery for each eligible target
        if move.target == 'USER':
            assert donor.target == 'USER'
        if move.effect == 'FLY':
            assert move.key == 'PHANTOM_FORCE' and donor.effect == 'FLY' and kind == 5
        if move.contact:
            assert kind in (2, 4) or move.key in ('DRAINING_KISS', 'SPECTRAL_THIEF')
        if donor.key == 'WATER_GUN':
            assert 109 in masks and len(masks) >= 4
        elif donor.key == 'ICE_BEAM':
            assert 122 in masks
        elif donor.key == 'SWIFT':
            assert 195 in masks
        elif donor.key == 'SWEET_KISS':
            assert masks[2] == 203
        elif donor.key == 'SWORDS_DANCE':
            assert len(masks) >= 4
        elif donor.key in ('LEAF_STORM', 'RAZOR_LEAF'):
            assert 151 in masks


HARNESS = r"""
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include "move_fx.h"
#include "move_analogs.inc"

int main(void) {
    assert(move_analog(UINT_MAX)==UINT_MAX);
    unsigned changed=0,selected=0;
    for(unsigned id=0;id<=UINT16_MAX;id++) {
        unsigned visual=move_analog(id);
        if(id<465 || id>568) {
            assert(visual==id);
            continue;
        }
        assert(visual && visual<465 && move_analog(visual)==visual);
        const BdMove *move=bd_move(id), *asset=bd_move(visual);
        assert(move && asset && move->id==id && asset->id==visual);
        assert(!move_fx_has_charge(id));
        assert(move_fx_has_charge(visual)==(id==BD_CHLOROBLAST));
        for(unsigned actor=0;actor<4;actor++) {
            unsigned target=move->target==BD_MOVE_TARGET_USER ? actor : actor^1;
            MoveFx f;
            assert(move_fx_start(&f,id,actor,target,false));
            assert(f.move==id && f.actor==actor && f.target==target && !f.charge);
            assert(f.seconds>0 && f.strike>=0 && f.strike<=f.seconds && f.frames>1);
            if(move->target==BD_MOVE_TARGET_SELECTED)selected++;
        }
        printf("%u %u\n",id,visual);
        changed++;
    }
    assert(changed==104 && selected>0);
    return 0;
}
"""


def lookup(rows, cc):
    with scratch('iw-moves-') as directory:
        env = scratch_env(directory)
        exe = Path(directory)/'lookup'
        subprocess.run([cc, '-std=c11', '-Wall', '-Wextra', '-Werror', '-O2', '-Isrc',
                        'src/move_fx.c', 'src/battle_data.c', '-x', 'c', '-', '-lm',
                        '-o', str(exe)], input=HARNESS, text=True, check=True, cwd=ROOT, env=env)
        output = subprocess.check_output([str(exe)], cwd=ROOT, text=True, env=env)
    expected = [(move.id, donor.id) for move, donor, *_ in rows]
    assert [tuple(map(int, line.split())) for line in output.splitlines()] == expected


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('--source', type=Path, help='Also audit the IW source animation pointers')
    cli.add_argument('--cc', default='cc')
    args = cli.parse_args()
    rows = assignments(source=args.source)
    assert OUTPUT.read_text(encoding='ascii') == render(rows)
    check_roles(rows)
    lookup(rows, args.cc)
    print('104 visual donors, 416 actor/target replays, 65,536 lookup IDs and UINT_MAX passed')
