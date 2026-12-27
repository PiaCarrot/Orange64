"""Read-only checks of the N64 rules against the original IslandWalker tables.

Run with Python 3 and cc from Linux. A temporary C test is compiled from
stdin so even internal rule predicates can be checked without a ROM build.
The generated test is never part of the cartridge.
"""
from pathlib import Path
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "tools"))
from qa_temp import scratch, scratch_env

iw = Path(sys.argv[1]).expanduser() if len(sys.argv) > 1 else Path.home() / "IslandWalker"
build = root / "build/battlecheck"


def asm(path):
    lines = (iw / (path + ".asm")).read_text(encoding="utf-8").splitlines()
    return "\n".join(s for line in lines if (s := line.partition(";")[0].strip()))


def rows(path, pattern):
    return re.findall("^" + pattern + "$", asm(path), re.M)


def table(path, kind="dw", label=""):
    data = asm(path)
    if label:
        data = ("\n" + data).split("\n" + label + "\n", 1)[1]
    entries = re.findall("^" + kind + r"\s+([A-Z_][A-Z0-9_, ]*)$",
                         data.split("\n" + kind + " -1", 1)[0], re.M)
    return [word for row in entries for word in re.split(r",\s*", row)]


def members(label, names, size="BD_NUM_ATTACKS+1"):
    out.append(f"static const uint8_t {label}[{size}]={{")
    out.append(",".join(f"[BD_{name}]=1" for name in names))
    out.append("};")


# Compare the actual helpers after C compilation. ABI names come only from
# uppercase identifiers or decimal literals matched in the source tables.
out = ['#include "battle.c"', r"""
#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr, "rule assertion failed at id %u: %s\n", i, #x); return 1; \
} } while(0)
"""]
moves = rows("data/moves/moves", r"move\s+(EFFECT_[A-Z0-9_]+),.*")
scripts = rows("data/moves/effects_pointers", r"dw\s+([A-Za-z0-9_]+)")
assert len(moves) == 569 and len(scripts) == 256
out.append("static const uint8_t effect[]={0," + ",".join("BD_" + m for m in moves) + "};")
source = asm("data/moves/effects")
out.append("static const uint8_t repeatable[256]={")
for i, name in enumerate(scripts):
    # PrepareParentalBond scans to endmove. Adjacent labels share a script.
    commands = source.split("\n" + name + ":", 1)[1].split("\nendmove", 1)[0].splitlines()
    if set(commands) & {"critical", "constantdamage"} and not set(commands) & {
            "endloop", "charge", "checkcharge", "selfdestruct"}:
        out.append(f"[{i}]=1,")
out.append("};")
fx = "engine/battle/move_effects/"
ab = "engine/abilities/"
members("mimic_ban", table(fx + "mimic", label=".Excluded"))
members("encore_ban", table(fx + "encore", label=".invalid_moves:"))
members("gravity_ban", table(fx + "gravity", label=".Moves:"))
members("sub_moves", table(fx + "substitute_bypass", label=".BypassMoves"))
members("heal_ban", rows(fx + "heal_block", r"cp (EFFECT_\w+)"), "256")
members("bond_ban", table(ab + "parental_bond", label=".ExcludedMoves:"))
members("sheer_list", table(ab + "sheer_force", "db", ".Effects:"), "256")
members("breakable", table(ab + "mold_breaker", "db", ".Breakable:"), "BD_NUM_ABILITIES+1")
gas = asm(ab + "neutralizing_gas").split("NeutralizingGasImmune:\n")[1].split("\nret\n")[0]
members("gas_proof", re.findall(r"^cp ([A-Z_]+)$", gas, re.M), "BD_NUM_ABILITIES+1")

pinch = asm(ab + "battle_abilities").split("PinchAbilityTypeTable:\n", 1)[1]
low_hp = re.findall(r"^db ([A-Z_]+),\s*([A-Z_]+)$", pinch.split("ApplyFlashFireBoost:")[0], re.M)
gear_types = rows("data/types/type_boost_items", r"db (HELD_\w+),\s*([A-Z_]+)")
assert len(low_hp) == 7 and len(gear_types) == 18
out.append("static const uint8_t boost_type[256]={")
out.extend(f"[BAG_{item}]=BD_{kind}+1," for item, kind in gear_types)
out.append("};\nstatic const uint8_t low_hp_type[BD_NUM_ABILITIES+1]={")
out.extend(f"[BD_{ability}]=BD_{kind}+1," for ability, kind in low_hp)
out.append("};")

gift = rows("data/moves/natural_gift", r"natural_gift_data (\w+),\s*(\w+),\s*(\d+)")
fling = rows("data/items/fling", r"dw ([A-Z_0-9]+)\ndb (\d+)")
assert gift and fling
mail = table("data/items/mail_items")
assert len(mail) == 17
out.append("static const uint8_t mail[65536]={")
out.extend(f"[BAG_{item}]=1," for item in mail)
out.append("};\nstatic const uint8_t throws[65536]={")
out.extend(f"[BAG_{item}]={n}," for item, n in fling)
out.append("};\nstatic const uint8_t fruit[65536][2]={")
out.extend(f"[BAG_{item}]={{BD_{kind},{n}}}," for item, kind, n in gift)
out.append("};")
stones = rows("engine/battle/mega_evolution", r"dw (\w+),\s*(\w+),\s*(\w+)")
# FindMegaEvolution explicitly substitutes Dragonite for its Partner form.
assert "cphl16 DRAGONITE_PARTNER" in asm("engine/battle/mega_evolution")
stones += [("DRAGONITE_PARTNER", i, f) for s, i, f in stones if s == "DRAGONITE"]
assert len(stones) == 52
out.append("static const uint16_t stones[][3]={")
out.extend(f"{{BD_{s},BAG_{item},BD_{form}}}," for s, item, form in stones)
out.append("};")

# Trainer profiles include the 22 entries reached by GymLeaders fallthrough.
leaders = table("data/trainers/leaders", "db", "GymLeaders:")
classes = rows("constants/trainer_constants", r"trainerclass\s+([A-Z0-9_]+)")[1:]
attributes = rows("data/trainers/attributes", r"dw\s+([A-Z_ |]+)")
assert len(leaders) == 22 and len(classes) == 106 and len(attributes) == 212
out.append("static const uint16_t profiles[]={0,")
for k, cls in enumerate(classes):
    masks = [re.split(r"\s*\|\s*", attr) for attr in attributes[k*2:k*2+2]]
    flags = ["T_" + bit[3:] for bit in masks[0] if bit != "NO_AI"]
    assert "CONTEXT_USE" in masks[1]
    if "FORCE_ORDER" in masks[1]:
        flags.append("T_FIXED")
    if "SWITCH_OFTEN" in masks[1]:
        flags.append("T_OFTEN")
    if cls in leaders:
        flags.append("T_GYM")
    out.append(("|".join(flags) or "0") + ",")
out.append("};")
tactics = {}
for name in ("encore", "rain_dance", "residual", "stall", "sunny_day", "useful"):
    flag = "TA_" + dict(sunny_day="SUN", rain_dance="RAIN").get(name, name.upper())
    for move in table("data/battle/ai/" + name + "_moves"):
        tactics.setdefault(move, []).append(flag)
out.append("static const uint8_t groups[BD_NUM_ATTACKS+1]={")
out.extend(f"[BD_{m}]={'|'.join(bits)}," for m, bits in tactics.items())
out.append("};")

out.append(r"""
int main(void) {
    Party team0;
    party_init(&team0);
    Battle b;
    battle_init(&b,&team0,NULL,44);
    b.index[0]=b.index[1]=0;
    b.mon[0].hp=b.mon[1].hp=1;
    b.gravity=5;
    unsigned i;
    for (i=1;i<=BD_NUM_ATTACKS;i++) {
        const BdMove *m=bd_move(i);
        CHECK(m && m->effect==effect[i]);
        CHECK(cannot_repeat(i,false)==encore_ban[i]);
        CHECK(cannot_repeat(i,true)==mimic_ban[i]);
        CHECK(gravity_blocks(&b,i)==gravity_ban[i]);
        CHECK(healing_move(m->effect)==heal_ban[m->effect]);
        CHECK(bypass_sub(&b,0,m)==!!(sub_moves[i]||(m->flags&BD_MOVE_SOUND)));
        b.mon[0].ability=BD_SHEER_FORCE;
        CHECK(sheer_force(&b,0,m)==sheer_list[m->effect]);
        b.mon[0].ability=BD_PARENTAL_BOND;
        if (m->category!=BD_STATUS) {
            strikes(&b,m);
            CHECK(b.parental==(repeatable[m->effect]&&!bond_ban[i]));
        }
        CHECK(tactic[i]==groups[i]);
    }
    for (i=1;i<=BD_NUM_ABILITIES;i++) {
        for (int type=BD_NORMAL;type<=BD_FAIRY;type++)
            CHECK(pinch_boost(i,type)==(low_hp_type[i]==type+1));
        b.mon[0].ability=BD_MOLD_BREAKER;
        b.mon[1].ability=i;
        CHECK(defense_ability(&b,0,1)==(int)(breakable[i]?0:i));
        b.mon[1].item=BAG_ABILITY_SHIELD;
        CHECK(defense_ability(&b,0,1)==(int)i);
        b.mon[1].item=0;
        b.mon[0].ability=BD_NEUTRALIZING_GAS;
        CHECK(ability(&b,1)==(int)(gas_proof[i]?i:0));
    }
    for (i=0;i<=UINT16_MAX;i++) CHECK(bag_is_mail(i)==mail[i]);
    for (unsigned j=0;j<bag_num_items();j++) {
        const BagItem *item=bag_at(j);
        i=item->id;
        CHECK(fling_power(i)==(item->pocket==BAG_BERRIES?10:throws[i]));
        CHECK(gift_power(i)==fruit[i][1]);
        if (fruit[i][1]) CHECK(gift_type(i)==fruit[i][0]);
        for (int type=BD_NORMAL;type<=BD_FAIRY;type++)
            CHECK(held_type(item->held,type)==(boost_type[item->held]==type+1));
        uint16_t expected[BD_NUM_POKEMON+1]={0};
        for (size_t k=0;k<sizeof(stones)/sizeof(*stones);k++)
            if (stones[k][1]==i) expected[stones[k][0]]=stones[k][2];
        for (int s=1;s<=BD_NUM_POKEMON;s++)
            CHECK(bd_mega(s,i)==expected[s]);
    }
    CHECK(sizeof(profiles)==sizeof(trainer_flags));
    for (i=1;i<sizeof(profiles)/sizeof(*profiles);i++) {
        b.trainer_class[0]=i;
        CHECK(trainer_profile(&b,1)==profiles[i]);
    }
    // CheckPlayerMoveTypeMatchups and AI_Smart_EffectHandlers use the
    // revealed list, independent of future commands and remaining PP.
    Party team1;
    party_init(&team1);
    for (i=0;i<3;i++) {
        PartyMon p;
        CHECK(party_generate(&p,BD_CHARMANDER,50,i+99) && party_add(&team0,&p));
        CHECK(party_generate(&p,BD_BULBASAUR,50,i+51) && party_add(&team1,&p));
    }
    battle_init(&b,&team0,NULL,1);
    CHECK(battle_begin_trainer(&b,&team1,true));
    b.mon[1].move[0]=BD_TACKLE;
    b.mon[1].move[1]=0;
    b.mon[1].pp[0]=0;
    CHECK(switch_score(&b,1,0)==9);
    observe_move(&b,0,BD_SPLASH);
    CHECK(switch_score(&b,1,0)==12);
    observe_move(&b,0,BD_VINE_WHIP);
    CHECK(switch_score(&b,1,0)==11);
    observe_move(&b,0,BD_TACKLE);
    CHECK(switch_score(&b,1,0)==10);
    observe_move(&b,0,BD_EMBER);
    CHECK(switch_score(&b,1,0)==9);
    CHECK(!b.revealed[1][0]);
#define BIAS(id) smart_bias(&b,1,0,bd_move(BD_##id),0)
    CHECK(BIAS(BATON_PASS)==0 && BIAS(ROAR)==0);
    CHECK(BIAS(MEAN_LOOK)==1 && BIAS(PERISH_SONG)==0);
    b.mon[0].status=BS_TOXIC;
    b.rng=15872; CHECK(BIAS(MEAN_LOOK)==-3);
    b.mon[0].status=0;
    b.effect[0].trapped=true;
    b.rng=15872; CHECK(BIAS(PERISH_SONG)==-1);
    b.effect[0].trapped=false;
    CHECK(BIAS(COUNTER)==0);
    b.rng=6144; CHECK(BIAS(MIRROR_COAT)==0);  // byte 99
    b.rng=6592; CHECK(BIAS(MIRROR_COAT)==-1); // byte 100
    observe_move(&b,0,BD_SCRATCH);
    observe_move(&b,0,BD_SLASH);
    observe_move(&b,0,BD_EMBER);
    b.rng=6592; CHECK(BIAS(COUNTER)==-1);
    observe_move(&b,0,BD_PROTECT);
    CHECK(BIAS(RAZOR_WIND)==6);
    observe_move(&b,0,BD_DIG);
    b.mon[1].spe=200; b.mon[0].spe=50;
    b.effect[0].charging=true;
    b.effect[0].locked_move=BD_DIG;
    CHECK(BIAS(EARTHQUAKE)==-2 && BIAS(GUST)==0);
    b.effect[0].charging=false;
    b.mon[0].move[0]=BD_DIG;
    b.mon[0].pp[0]=5;
    b.rng=6592; CHECK(BIAS(SPITE)==-2);
    b.mon[0].pp[0]=15;
    CHECK(BIAS(SPITE)==1);
#undef BIAS
    // DoublesAITargetTypes. A projected knockout also dissuades a
    // targeted status choice, and spread attacks use that projection
    // once a single opposing slot remains.
    b.ready=bit(1);
    b.choice[1]=(BattleChoice){.move=BD_TACKLE,.target=0};
    b.mon[0].hp=1;
    b.mon[3].move[0]=BD_SAND_ATTACK;
    uint8_t slots[4]={0,1};
    CHECK(expected_ko(&b,1)==0);
    CHECK(trainer_move(&b,3,slots,1,0).target==2);
    b.choice[1].move=BD_SWIFT;
    CHECK(expected_ko(&b,1)==-1);
    b.mon[2].hp=0;
    CHECK(expected_ko(&b,1)==0);
    b.mon[3].move[0]=BD_SWIFT;
    b.mon[3].move[1]=BD_WITHDRAW;
    CHECK(trainer_move(&b,3,slots,2,0).move==BD_WITHDRAW);
    b.ready=0;
    CHECK(trainer_move(&b,3,slots,2,0).move==BD_SWIFT);

    // DoublesTurnStart resets both players' damage history before
    // either trainer previews a move. A previous hit on the right
    // player must not look like a guaranteed Assurance KO this turn.
    battle_init(&b,&team0,NULL,1);
    CHECK(battle_begin_trainer(&b,&team1,true));
    b.mon[1].move[0]=BD_ASSURANCE;
    for (i=1;i<4;i++) b.mon[1].move[i]=0;
    b.mon[2].hp=estimate(&b,1,2,bd_move(BD_ASSURANCE))+1;
    b.effect[2].turn_hits=BD_PHYSICAL;
    CHECK(estimate(&b,1,2,bd_move(BD_ASSURANCE))>=b.mon[2].hp);
    b.rng=1;
    start_turn(&b);
    CHECK(b.choice[1].move==BD_ASSURANCE && b.choice[1].target==0);

    // BeginFoulPlay swaps only the raw stat and stage. Items, status
    // and offensive abilities remain on their original owners.
    battle_init(&b,&team0,NULL,1);
    CHECK(battle_begin_trainer(&b,&team1,false));
    b.mon[0].atk=60;
    b.mon[1].atk=100;
    b.mon[1].def=90;
    b.mon[0].ability=b.mon[1].ability=0;
    const BdMove *foul=bd_move(BD_FOUL_PLAY),*facade=bd_move(BD_FACADE);
    int normal=estimate(&b,0,1,foul);
    CHECK(normal>0);
    b.mon[1].item=BAG_CHOICE_BAND;
    b.mon[1].ability=BD_HUGE_POWER;
    b.mon[1].status=BS_BURN;
    CHECK(estimate(&b,0,1,foul)==normal);
    b.mon[0].item=BAG_CHOICE_BAND;
    CHECK(estimate(&b,0,1,foul)>normal);
    b.mon[0].item=0;
    b.effect[0].stage[ATK]=2;
    CHECK(estimate(&b,0,1,foul)==normal);
    b.effect[1].stage[ATK]=2;
    CHECK(estimate(&b,0,1,foul)>normal);
    b.effect[0].stage[ATK]=b.effect[1].stage[ATK]=0;
    int unhurt=estimate(&b,0,1,facade);
    b.mon[0].status=BS_BURN;
    CHECK(estimate(&b,0,1,foul)<normal);
    CHECK(estimate(&b,0,1,facade)==unhurt);
    b.mon[0].ability=BD_GUTS;
    CHECK(estimate(&b,0,1,foul)>normal);
    CHECK(estimate(&b,0,1,facade)>2*unhurt);
    b.mon[0].ability=BD_QUICK_FEET;
    b.mon[0].spe=80;
    CHECK(stat(&b,0,SPE,false)==120);
    b.mon[0].status=BS_FREEZE;
    CHECK(stat(&b,0,SPE,false)==80);
    b.mon[0].status=BS_PARALYSIS;
    CHECK(stat(&b,0,SPE,false)==120);
    b.mon[0].ability=0;
    CHECK(stat(&b,0,SPE,false)==40);

    const BdMove *cold=bd_move(BD_SHEER_COLD);
    CHECK(ohko_accuracy(&b,0,1,cold)==20);
    b.effect[0].type[0]=BD_ICE;
    CHECK(ohko_accuracy(&b,0,1,cold)==30);
    b.mon[0].level+=5;
    CHECK(ohko_accuracy(&b,0,1,cold)==35);
    b.effect[1].type[1]=BD_ICE;
    CHECK(!ohko_accuracy(&b,0,1,cold));
    printf("Matched %d moves, %d abilities, %u items, %zu Mega pairs and %zu trainer classes\n",
           BD_NUM_ATTACKS,BD_NUM_ABILITIES,bag_num_items(),sizeof(stones)/sizeof(*stones),
           sizeof(profiles)/sizeof(*profiles)-1);
    return 0;
}
""")
build.mkdir(parents=True, exist_ok=True)
exe = build / "battle-lists"
with scratch("battle-lists-") as work:
    env = scratch_env(work)
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-O0", "-Isrc",
                    "src/battle_data.c", "src/bag.c", "src/party.c", "src/care.c",
                    "-x", "c", "-", "-o", str(exe)],
                   cwd=root, env=env, input="\n".join(out), text=True, check=True)
    subprocess.run([str(exe)], cwd=root, env=env, check=True)
