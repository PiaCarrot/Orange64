"""Resolve the 104 newer IslandWalker moves to existing visual assets.

Each line pairs an IW move with a visual donor. Both names are from
battle_data_ids.inc. Wii IDs in PFX1 have a different numbering scheme.
This tool never alters the game data, playback times, or scripted sounds.
"""
from argparse import ArgumentParser
import csv
from dataclasses import dataclass
from pathlib import Path
import re
from struct import unpack_from

from pbr_effects_verify import verify

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT/'src/move_analogs.inc'

# In the source order from data/moves/animations_modern.asm. The comments
# describe visual choices, particularly when the two elements differ.
PAIRS = """
WORK_UP          FOCUS_ENERGY   Energy spheres converge on the user.
DAZZLING_GLEAM   SWIFT          Starbursts fan out to both opponents.
LOW_SWEEP        LOW_KICK       Low leg impact.
VOLT_SWITCH      CHARGE_BEAM    Charged electrical streak before the switch.
SCALD            WATER_GUN      Water ribbon over the game's steaming jet.
SNARL            HYPER_VOICE    Outgoing sound rings for each opponent.
BULLDOZE         MAGNITUDE      Rocks and dust above the existing quake.
GRASSY_TERRAIN   AROMATHERAPY   Green motes over a leaf-covered floor.
MISTY_TERRAIN    MIST           Mist masks over the pink ground haze.
ELECTRIC_TERRAIN CHARGE         Sparks over the electrified ground.
PSYCHIC_TERRAIN  TRICK_ROOM     Psychic distortions over the floor ripples.
PSYSHIELD_BASH   ZEN_HEADBUTT   Psychic contact burst.
BARB_BARRAGE     POISON_STING   Four flying poison needles.
RAGE_FIST        SHADOW_PUNCH   Ghost punch, with original rage timing.
TWIN_BEAM        PSYBEAM        Twin eye rays use the psychic beam palette.
HYPER_DRILL      HORN_DRILL     Rotating contact at the end of the ram.
DRAGON_CHEER     HOWL           Team-wide sound pulses.
PHANTOM_FORCE    SHADOW_FORCE   Explicit far jump in the original IW animation.
SHELL_SIDE_ARM   SLUDGE         Poison splash, with physical choice left to IW.
CHLOROBLAST      SOLARBEAM      Green beam only, no extra charge turn.
SHADOW_BONE      BONE_CLUB      Bone swing at the target.
STRANGE_STEAM    MIST_BALL      A shimmering cloud crosses the field.
RAGING_BULL      HORN_ATTACK    Horn impact over the existing bull rush.
FREEZING_GLARE   PSYCHIC_M      Focused psychic spiral.
THUNDEROUS_KICK  ROLLING_KICK   Sweeping leg impact.
FIERY_WRATH      HEAT_WAVE      The IW animation sends fire at both foes.
PSYSTRIKE        PSYCHO_BOOST   Concentrated psychic impact.
TOXIC_THREAD     SPIDER_WEB     A single target gets wrapped in thread.
INFERNAL_PARADE  SACRED_FIRE    IW uses Sacred Fire and Dragon Rage flames.
CHILLY_RECEPTION HAIL           The IW animation calls Snowscape.
EERIE_SPELL      PSYWAVE        Psychic waves timed to the original spell.
TAKE_HEART       CALM_MIND      A quiet aura builds on the user.
BITTER_MALICE    OMINOUS_WIND   Cold ghost wisps.
NIGHT_DAZE       DARK_PULSE     Dark shock front.
SNAP_TRAP        CLAMP          A closing trap at the target.
PARTING_SHOT     TORMENT        The original uses a Torment speech bubble.
KINGS_SHIELD     PROTECT        Shield flash.
TOPSY_TURVY      HEART_SWAP     Swirling reversal.
SHELTER          IRON_DEFENSE   Metallic facets close on the user.
BEAK_BLAST       AURA_SPHERE    The IW shot uses the Aura Sphere object.
POLLEN_PUFF      ENERGY_BALL    A green pollen projectile for friend or foe.
ACCELEROCK       HEAD_SMASH     Rock impact after the existing dash.
BANEFUL_BUNKER   PROTECT        Shield flash around the caster.
SHORE_UP         RECOVER        Recovery sparkles from the sand.
SHELL_TRAP       ERUPTION       Fire erupts around both opponents.
ANCHOR_SHOT      IRON_TAIL      A metallic sweep lands at the target.
SPECTRAL_THIEF   SHADOW_SNEAK   The original uses the Shadow Sneak object.
DOUBLE_IRON_BASH METEOR_MASH    Steel punch, with hit count determined by IW.
GRAV_APPLE       SEED_BOMB      Falling fruit bursts into debris.
APPLE_ACID       ACID           The original uses Acid droplets.
OBSTRUCT         DETECT         A defensive pulse on the user.
METEOR_ASSAULT   FOCUS_BLAST    A ranged fighting burst.
NO_RETREAT       SWORDS_DANCE   Source calls for swords around the caster.
ZING_ZAP         SPARK          Electrical contact.
STONE_AXE        SLASH          Long diagonal slash at the target.
BLOOD_MOON       JUDGMENT       Radiant normal-type strike.
DIRE_CLAW        CROSS_POISON   Crossed poison cuts.
ARMOR_CANNON     FIRE_BLAST     Fiery cannon detonation.
BITTER_BLADE     CUT            Blade trail with a sharp diagonal crossing.
KOWTOW_CLEAVE    NIGHT_SLASH    Dark slash after the bow.
MAKE_IT_RAIN     PAY_DAY        Coin masks under a spread of falling coins.
SYRUP_BOMB       SLUDGE_BOMB    The IW source uses the Sludge Bomb object.
FICKLE_BEAM      DRAGON_PULSE   Dragon beam at the selected target.
SNOWSCAPE        HAIL           Snowflakes with the original weather state.
DRAINING_KISS    SWEET_KISS     Hearts travel to the victim.
FAIRY_WIND       SILVER_WIND    Glittering wind streaks.
PLAY_ROUGH       RETURN         Heart and impact particles on contact.
BABY_DOLL_EYES   CHARM          Hearts and twinkles.
DISARMING_VOICE  HYPER_VOICE    Sound rings travel to both opponents.
MISTY_EXPLOSION  EXPLOSION      Blast expands to everyone except the user.
HEADLONG_RUSH    HEAD_SMASH     Rock fragments at the end of the ram.
MOONBLAST        FLASH_CANNON   IW uses Flash Cannon glints on the lunar orb.
EVO_BOOST        COSMIC_POWER   Rising motes and a radiant aura.
VEE_CREATE       FLARE_BLITZ    Fiery contact matching the V-shaped blaze.
HONE_CLAWS       SHARPEN        Paired metallic glints.
PSYSHOCK         CONFUSION      Psychic waves at the target.
VENOSHOCK        SLUDGE         Flying poison droplets.
SACRED_SWORD     SLASH          A blade cuts across the victim.
LEAF_TORNADO     LEAF_STORM     Vortex of leaves.
COTTON_GUARD     DEFENSE_CURL   Soft expanding defensive halo.
HURRICANE        GUST           Single-target wind mask for the vortex.
QUIVER_DANCE     TAIL_GLOW      Glowing motes surround the dancer.
FLAME_CHARGE     FLAME_WHEEL    Fire at the end of the native dash.
COIL             DRAGON_DANCE   Spiral rising around the caster.
FOUL_PLAY        PAYBACK        Dark contact pulse.
ECHOED_VOICE     SONICBOOM      Repeated traveling sound rings.
CLEAR_SMOG       SMOG           A puff of poison mist.
SHELL_SMASH      ROCK_POLISH    Shell shards and metallic sparkles.
HEX              NIGHT_SHADE    A dark ghost flare.
ACROBATICS       AERIAL_ACE     Airborne slash after the existing leap.
STRUGGLE_BUG     BUG_BUZZ       Bug pulses rendered once per opponent.
DRAGON_TAIL      IRON_TAIL      Sweeping tail impact.
WILD_CHARGE      VOLT_TACKLE    Electrical ram and recoil.
DRILL_RUN        HORN_DRILL     The same drill as the IW Hyper Drill effect.
FIERY_DANCE      FIRE_SPIN      Whirling flames.
ICICLE_CRASH     ICICLE_SPEAR   Shards strike at range.
FREEZE_DRY       ICE_BEAM       Ice crystals and a cold mist trail.
BOOMBURST        HYPER_VOICE    Sound wave reaches every other battler.
NUZZLE           SPARK          Small electrical contact burst.
LEAFAGE          RAZOR_LEAF     Traveling leaf masks.
DRAGON_HAMMER    HAMMER_ARM     Downward impact and debris.
PSYCHIC_FANGS    CRUNCH         Bite flash with the original wall break.
LIQUIDATION      AQUA_TAIL      Contact splash.
WAVE_CRASH       WATERFALL      Water burst at the end of the ram.
"""


@dataclass(frozen=True)
class Move:
    key: str
    title: str
    id: int
    element: str
    category: str
    target: str
    contact: bool
    effect: str


def registry(root=ROOT):
    src = root/'src'
    symbols = (src/'battle_data_ids.inc').read_text(encoding='utf8')
    ids = {key: int(v) for key, v in re.findall(r'BD_(\w+)\s*=\s*(\d+),', symbols)}
    text = (src/'battle_data_tables.inc').read_text(encoding='utf8')
    section = text.split('static const BdMove techniques[BD_NUM_ATTACKS] = {')[1].split('};')[0]
    moves = {}
    for row in section.splitlines():
        if not row.strip():
            continue
        title, name, effect, _, element, category, _, _, _, _, target, flags = (
            row.strip().strip('{},').split(', '))
        key = name[3:]
        moves[key] = Move(key, title.strip('"'), ids[key], element[3:], category[3:], target[15:],
                          'BD_MOVE_CONTACT' in flags.split(' | '), effect[10:])
    assert {m.id for m in moves.values()} == set(range(1, ids['NUM_ATTACKS']+1))
    return moves


def validate_iw(source, names):
    directory = source/'data/moves'
    pointers = (directory/'animations_modern.asm').read_text(encoding='utf8')
    labels = re.findall(r'dw\s+(BattleAnim_\w+)\s*;\s*(\w+)', pointers)
    rows = [(k, label) for label, k in labels if k != 'HELPING_HAND']
    assert [k for k, _ in rows] == names
    files = '\n'.join(path.read_text(encoding='utf8') for path in directory.glob('animations*.asm'))
    defined = set(re.findall(r'^(BattleAnim_\w+):', files, re.M))
    assert all(label in defined for _, label in rows)
    assert re.search(r'BattleAnim_ModernFallback_ShadowForce:\s*anim_farjump BattleAnim_ShadowForce', files)


def assignments(root=ROOT, source=None):
    moves = registry(root)
    data = (root/'filesystem/pbrfx.bin').read_bytes()
    assert verify(data)['variant'] == 'merged'
    slots = {}
    for move in moves.values():
        off, wii, kind, count = unpack_from('>IHBB', data, 16+16*move.id)
        if wii:
            slots[move.id] = (wii, kind, tuple(unpack_from('>H', data, off+16*j+12)[0]
                                               for j in range(count)))
    missing = sorted(m.id for m in moves.values() if m.id not in slots)
    rows = []
    for line in PAIRS.strip().splitlines():
        name, match, note = line.split(None, 2)
        move, donor = moves[name], moves[match]
        wii, kind, textures = slots[donor.id]
        assert textures and all(key < 335 for key in textures), match
        rows.append((move, donor, wii, kind, textures, note))
    assert missing == list(range(465, 569)) == [row[0].id for row in rows]
    if source:
        validate_iw(source, [row[0].key for row in rows])
    return rows


def render(rows):
    lines = ['// Generated by tools/move_analogs.py. Both sides are IslandWalker IDs.',
             '// Use only for PFX1 lookups and matching visual motifs. Keep the',
             '// original move for targeting, timing, sound and battle rules.',
             'static unsigned move_analog(unsigned id) {',
             '    static const uint16_t donor[] = {']
    for move, match, *_ in rows:
        index = '[BD_'+move.key+'-BD_WORK_UP]'
        lines.append(f'        {index:<34} = BD_{match.key},')
    lines.extend(['    };',
                  '    _Static_assert(sizeof(donor)==208, "Update move aliases for the new registry");',
                  '    return id >= BD_WORK_UP && id <= BD_WAVE_CRASH ? donor[id-BD_WORK_UP] : id;',
                  '}', ''])
    return '\n'.join(lines)


def report(rows, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open('w', encoding='utf8', newline='') as file:
        csvout = csv.writer(file)
        csvout.writerow(('IW','Move','Type','Class','Target','Contact','Donor IW','Donor','Donor type',
                         'Donor class','Donor target','Donor contact','Wii ID','Family','Masks','Rationale'))
        for m, d, wii, kind, textures, note in rows:
            csvout.writerow((m.id, m.title, m.element, m.category, m.target, int(m.contact),
                             d.id, d.title, d.element, d.category, d.target, int(d.contact),
                             wii, kind, ' '.join(map(str, textures)), note))


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('--check', action='store_true')
    cli.add_argument('--source', type=Path, help='Optional local IslandWalker source directory')
    cli.add_argument('--report', type=Path, help='Write a CSV of matches, roles and masks')
    args = cli.parse_args()
    rows = assignments(source=args.source)
    result = render(rows)
    if args.check:
        assert result == OUTPUT.read_text(encoding='ascii'), 'Run tools/move_analogs.py'
    else:
        OUTPUT.write_bytes(result.encode('ascii'))
    if args.report:
        report(rows, args.report)
    print(len(rows), 'visual aliases,', len({m[1] for m in rows}), 'distinct native donors')
