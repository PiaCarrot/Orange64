# IslandWalker battle rules

The cartridge resolves battles in `src/battle.c` and its included C modules. The same code can run without graphics, sound or an N64 SDK. It consumes the generated IslandWalker tables for 552 species and forms, 569 moves and 208 named abilities. Species, move and item indices remain 16 bits. The highest supported level is 100.

## Playing a battle

Press R at the title. Choose trainer singles, trainer doubles, wild singles, a wild pair, a wild Mega or Safari. In trainer doubles the first pairing is Blue and Red. C-up in the lobby opens the form viewer, and C-down opens the Music Room. In regular battles C-up shows move or field information.

Hold L to hide the menu at a command, move or target prompt. Move the stick horizontally to orbit or vertically to zoom. R advances the focus through available allies, opponents and trainers. Release L for the normal shot. R by itself keeps the menu visible. Releasing a deflected stick cannot move the cursor until it returns to neutral. These inputs preserve selections, turn order and the battle random stream.

In a reef battle, press R until the camera settles on Orange. Hold L to orbit. Orange treads water with her cheeks puffed out, sweeps her hands back and forth and kicks through throws, switches and commands. Her swimming cycle continues under the upper-body gestures. The throw camera follows the higher release point.

The Route 49 moving shadows travel across the original land and water trigger points. The approach and cue live in `src/world.c`. The field resolves the encounter separately from ordinary step rolls.

## Timing, motion and effects

A preview in the Move viewer plays the animation and sound with HP fixed. A real turn takes its result from `BattleEvent`. The movement reel demonstrates the difference between a body clip, movement across the stage, the defender's recoil and the return to its position. A preview can deliberately give a move to a species that cannot learn it.

- `src/duel_travel.inc` computes the line between the active positions in singles or doubles. On 48 moves the user travels along a dash, leap or other move-specific path. Seismic Toss also lifts and turns the defender. A short stationary swing or long vine keeps the original reach.
- `src/move_fx.c` reads IslandWalker effects, sounds and separate charge phases. The renderer uses rig attachment points for attacks with a visible launch site. The move reel includes custom 3D effects. The [effects bank](pbr-effects.md) adds Wii particle art and props to a selection of moves. See twelve examples with sound. The [104 additional mappings](move-analogs.md) retain IslandWalker timing and use 3D effects. The [compact timing bank](move-timelines.md) stores no battle tiles.
- `src/stage_substitute.inc` draws the Substitute in front of the active model. Rules in the battle engine redirect damage and check bypasses. `src/stage_weather.inc` draws the appearance of weather. The engine tracks the actual turns, damage and abilities.
- `tests/presentation.c` checks attack travel, lane selection and recovery. The emulator's `tests/animation_sweep.py` verifies all 569 previews in singles with 600 occupied PC slots and 8 MiB. The targeted scene checks also exercise doubles.

### Trainers in doubles

The optional gallery has a two-trainer replay under `Battles/Mega-Doubles.mp4`.

The sideline camera can show all three trainers while all four battlers
are on screen. At a distance of 10.5 units or more, it uses 300 triangles
for Orange and 299 or 300 for each of Blue, Red, Jessie, James and Lorelei.
The same textures, joints and poses drive both views. The five extra
compressed meshes cost 22,080 bytes together. Each fits alongside the
regular model in its existing slot. Orange's mesh uses another 5,752
bytes. Send-outs and regular close views keep their detailed models.

`tools/characters/coach_distance.py` simplifies copies using edges inside the original
UV charts and keeps the joint assignments. `python tools/coaches.py --check`
compares the meshes with the generated assets. The arena draws palms and
shrubs on the far side of the camera's focus so the foreground stays clear
as the view moves. See the [camera and timing tests](../tests/README.md#doubles-cameras).

## Starting a battle

Call `battle_init` with the field's permanent Party, Bag and a seed. Use one of the following entry points.

| Entry point | Opposing team |
| --- | --- |
| `battle_begin` | One wild encounter, copied into the battle |
| `battle_begin_double` | Two copied wild encounters |
| `battle_begin_safari` | One wild opponent facing the player directly, with a separate Ball count |
| `battle_begin_trainer` | External trainer Party that must live through the battle, with a singles or doubles flag |

Set `trainer_split` **before** a two-owner trainer battle. For example, a value of 3 leads with opposing members 0 and 3 and restricts each replacement to its owner's half. An ordinary doubles team has a split of zero. In all modes eggs, fainted Pokémon and invalid records are skipped when choosing a lead. A side may finish a double battle with just one survivor.

Set the optional context **after** begin and before advancing the first `BE_APPEARED`. This allows the field to supply the environment, trainer classes, item slots, Mega permissions, level cap, tournament rules, Exp. Share, player trainer ID and Pokédex counts. A zero level cap means 100. A trainer-class value of zero selects a general profile. The one-based class IDs use the source order in `data/trainers/attributes.asm`.

Set `period` from `island_period`. It defaults to daytime. Morning Sun, Synthesis and Moonlight favor morning, day and night respectively. In clear weather they restore half of maximum HP at their favored time and a quarter otherwise. Sun doubles these amounts, fog fixes recovery at a quarter, and other weather halves the clear-weather amounts. Evening has no matching move. `night` separately supplies the Dusk Ball condition.

The battle owns its local random stream. Waiting during a text box, a sound effect or an animation costs no turns and makes no rolls. The same seed, state and commands give repeatable results on the host.

Optional `player_name` points to a string that must stay valid throughout the encounter. It defaults to Orange. Set `location` to the current landmark for the original level-up friendship bonus. A zero landmark uses the opponent's met location in a wild encounter and gives no home bonus against a trainer. The 22 Gym Leader classes award friendship once at entry to living party members other than eggs. Luxury Ball, Rocket Ball and Soothe Bell apply to friendship changes in the original order.

## Generating encounters

`encounter_generate` takes an output record, an `EncounterContext` and a caller-owned seed. It supports the Valencia and Route 49 grass and water tables plus the Ocean and Shore fish groups. Both parts of Route 49 use Shore. A forced roll skips the step or bite check. Repel still applies. Failed rolls leave the output record unchanged. Advance the same seed across attempts and use `party_owner` to stamp successful encounters with the field's OT, time and location.

The party lead supplies field abilities even if fainted. The first conscious Pokémon supplies the level for Repel and Intimidate. The optional context includes Lure, music, weather, a swarm shiny bonus, the fishing chain before the cast and a second wild record for partner battles. Starfall overrides Lightningrod. Starfall and fishing encounters have no partner. The Shiny Charm and fishing chain modify the shiny roll, with a guaranteed shiny on the hundredth consecutive bite.

Wild opponents can flee at the start of their own action in a single battle. Set `roaming` for a scripted roamer. Sleep, freeze and applicable traps can interrupt that escape. The field owns the map step counters, rod input, progression flags and fishing chain resets.

## Commands and positions

| Position | Team | Location |
| --- | --- | --- |
| 0 | Player | Left |
| 1 | Opponent | Left |
| 2 | Player | Right |
| 3 | Opponent | Right |

A position is empty when `index[position] == BATTLE_NO_SLOT`. For a player position, the value in `index` is the actual party slot. In particular, `active` is only the alias for position 0. Use `chooser` to find the position currently taking input.

* Call `battle_can_choose` and `battle_choose` for basic commands or `battle_can_target` and `battle_choose_target` for a position, full item ID or Mega request. `battle_target_mask` gives the possible positions for a legal move. A target of −1 selects automatically. A spread move processes all appropriate positions even when only one target was provided.
* In doubles the first selection can be undone with `battle_undo` until the second command is committed. The two positions cannot switch to the same reserve or both claim a single Mega Evolution. A successful escape ends the encounter for both.
* For `BATTLE_ITEM`, slot is a party member and target is a move slot for PP items, otherwise −1. For `BATTLE_BALL`, item is a Ball ID, with zero selecting a Poké Ball. Use `battle_choose_item` for Bag choices. It reserves the selected stack, including when both allies select identical items. The direct `BATTLE_BALL` action only allows a capture attempt. In a trainer fight a throw from the Bag spends the selected Ball and the turn, then the trainer blocks it. Tournament mode blocks manual Bag actions and XP, restores each initial held item, and skips regular prizes including Pay Day and ability pickups.
* `BATTLE_SWITCH_REQUIRED` requests a replacement for `chooser`. A KO, a pivot and Baton Pass resume the same battle clock. After a KO in wild singles, check `battle_can_choose(b,BATTLE_RUN,0)` before opening the party. A failed escape returns here with only `BATTLE_SWITCH` available.
* `BATTLE_SHIFT_OFFER` accepts `BATTLE_SWITCH` with a healthy reserve slot or −1 to stay in. The opponent's next choice is already in position 1. The opponent's send-out event waits for the player to decide.
* `BATTLE_LEARN_REQUIRED` identifies the party member in `recipient`. Choose a non-HM slot to replace or −1 to decline. All nine HM moves are protected. Multiple moves at the same level are handled in source order.
* During `BATTLE_EVENT`, read `event` and call `battle_advance` once when ready. A short queue keeps simultaneous effects together. `BATTLE_DONE` leaves the field responsible for post-battle scripts, healing after a loss, prize money, evolution choices, PC storage and persistence.

## Choices after a faint

When your Pokémon faints in a wild single battle and a teammate can still fight, **Use next Pokémon?** appears. Press **A** on **Switch** to choose a teammate or **B** to try to escape. You can also select **Run** with the stick and press **A**. The game uses the normal escape check once. If it fails, choose a teammate without spending another turn. Trainer battles and doubles go directly to the replacement screen. If both sides are out of active Pokémon, victory or defeat takes precedence over the wild escape prompt.

During a regular turn, use `battle_menu_run` to get the trainer warning or attempt a wild escape. A trainer refusal or a trap returns control without spending a turn or rolling for escape. The Poké Doll still works in trapped wild battles. It cannot be used against a trainer. A wild Mega allows Teleport before the capture prompt unless a separate trap applies.

In doubles, a failed Speed roll spends that ally’s action. The second ally can still give a command. If the second ally escapes, a switch, medicine or throw selected first resolves before the escape. A pending attack and Mega request are dropped. After two knockouts at the end of a turn, select both replacements before entry hazards resolve in Speed order.

In singles, losing the Speed roll spends the turn. Escape checks use the active Pokémon's Speed with held items and ignore Tailwind. A successful Smoke Ball escape leaves the item equipped.

In trainer singles, **Shift** previews the opponent's next Pokémon after a knockout. Choose **Switch** to bring in a teammate for free, or **Stay** to keep fighting. **B** also stays in, including from the party list. **Set** skips the offer. Doubles, simultaneous knockouts and a turn where you already switched skip it too. Ingrain and No Retreat prevent the offer unless a Ghost type or a working Shed Shell allows switching.

The field and practice modes apply the selected style after beginning a battle. Standalone callers enable Shift with `b->shift_style=true` after `battle_begin_trainer`. The rules follow `AskUseNextPokemon`, `EnemySwitch` and `OfferSwitch` in `engine/battle/core.asm`, `IngrainCheckWhetherToAskSwitch` in `engine/battle/move_effects/ingrain.asm` and `DoublesPlayerSendIn` in `engine/battle/doubles.asm`.

## Event playback

Named opponents have a VS sequence drawn with the 3D trainer rigs. The challenge message holds the trainer shot before the first throw. Use A to advance the challenge, EXP, prize and closing lines. The visible experience bar and party message show the reward. The victory cue can continue under these prompts. Field battles return through a fade.

`BE_APPEARED` introduces a trainer or a wild lead at position 1. A double wild encounter also announces position 3. `BE_SEND` identifies each trainer lead before the player's leads, then individual replacements for either team. `BE_MEGA` reports the transformed position, new species ID in `amount` and stone ID in `item`. The new form is already active.

`BE_USED` identifies the actor in `side` and the initial target in `target`. A detail of 1 identifies a charge-only turn. A detail of 0 allows an immediate attempt, including Power Herb and SolarBeam in sunlight. A called move can emit a second `BE_USED`.

Keep `BE_DAMAGE` silent in the dialogue area. The hit event carries the affected position in `side`, the attacker in `acting`, and the amount, effectiveness and critical flag for this individual hit. HP has already changed. The next cues can announce a critical hit and effectiveness. Recovery text also avoids numerical HP readouts.

During `BE_FAINT`, `battle_remaining(b,true)` tests for a living opponent on the field or in reserve. Pass `false` for the player. A spread attack may reduce both opponents to zero HP before the first faint cue. To time a victory cue after the last faint, also check the partner position. It must be absent or have its bit set in `fainted`.

The original `SendOutMonText` uses the opponent's remaining HP. `WithdrawMonText` uses HP lost since the current party member entered. A healing opponent counts as zero loss if it has more HP than it had at entry.

| Remaining HP | Send-out cue | HP lost since entry | Recall cue |
| --- | --- | --- | --- |
| 70% or more | Go! | 0% | That's enough! |
| 40% to under 70% | Do it! | Over 0% to under 30% | Come back! |
| 10% to under 40% | Go for it | 30% to under 70% | OK! |
| Under 10% | Your foe's weak! | 70% or more | Good! |

## Battle state and abilities

`BattleMon` is a temporary view. `party_read` selects the stored regular or hidden ability from the personality bits. Temporary effects such as confusion and substitute HP belong to the individual active position. The shared Party retains unrelated identity, capture, nickname and training data. HP, status, items and PP are synchronized before publishing their effects. Mega forms, Transform, Trace, Mimic and Partner Eevee's Eevium move substitutions leave the original durable species, ability and learned slots in place. Sketch explicitly learns a move.

The opening roster has the following regular abilities.

| Pokémon | Regular ability | Battle effect |
| --- | --- | --- |
| Bulbasaur, Charmander, Squirtle | Overgrow, Blaze, Torrent | Boost Grass, Fire, Water respectively at or below one third HP. |
| Partner Dratini, Eevee, Pikachu | Dragoon, Persistance, Overcharged | Boost Dragon, Normal, Electric respectively at the same HP threshold. |
| Pidgey | Keen Eye | Blocks accuracy loss from Sand-Attack and Smokescreen. |
| Pidgey | Tangled Feet | While the defender is confused, halve the incoming move's staged accuracy before capping it at 255. |
| Rattata | Run Away | Guarantees escape from ordinary wild encounters. Scripted fights can still prevent escape. |
| Rattata | Guts | A major status raises Attack by half and burn's Attack penalty is skipped. |
| Both Nidoran | Poison Point | Each damaging contact rolls a 30% chance to poison the attacker. The holder must survive. Existing status and Poison or Steel typing block poisoning. |
| Both Nidoran | Rivalry | Add a quarter of damage for the same gender, subtract a quarter for opposite genders. Fixed species genders take precedence over form bits. |

The six low-HP abilities add half the damage before the same-type attack bonus. Each bonus rounds down separately. Typeless Struggle bypasses those bonuses and Rivalry. Tangled Feet uses the 2048/4096 multiplier from `engine/battle/held_accuracy_items.asm`. Its confusion flag and turn count are volatile. IslandWalker's spelling for Partner Eevee's ability is `PERSISTANCE`.

The larger roster uses entry, priority, accuracy, defensive, contact, status, partner, post-hit, weather and end-of-turn effects. Terrain overrides the map environment for Nature Power, Camouflage and Secret Power. The 17 location categories follow `engine/battle/environment.asm`. The residual clock follows the phase order in `engine/battle/turn_boundary.asm` and takes one speed snapshot for the surviving positions.

Speed caps at 999 before equipment and Tailwind apply. Trick Room reverses move order within a priority group. Singles retain normal Speed order for residual effects and Mega Evolution. Doubles use `DoublesSpeedKey` for residual effects as well. Natural Cure clears status when a living user switches out, wins or escapes normally. Regenerator heals only on a switch.

Entry hazards resolve before abilities. IslandWalker allows one layer each of Spikes and Stealth Rock and two layers of Toxic Spikes. A grounded Poison type absorbs Toxic Spikes even in Heavy-Duty Boots. Defog lowers evasion before removing Mist, clears both teams' hazards and can clear battle fog through Cloud Nine. Sheer Force suppresses Rapid Spin's cleanup and Stone Axe's rocks. These checks follow `engine/battle/entry_hazards.asm` and the move scripts in `engine/battle/move_effects/`.

Intimidate checks Substitute, Clear Amulet and the target's ability before dropping Attack. A White Herb can undo the drop on entry. Download compares stored Defense and Special Defense, including stage changes and Fur Coat. An Assault Vest affects the later damage calculation. In doubles, Download totals both opponents' stats, while Forewarn, Anticipation and Supersweet Syrup use the opposing lane.

Weather counts down before damage and healing. A weather counter at 1 expires immediately. Grassy Terrain still heals on its last turn. A counter of 255 keeps weather or terrain active until replaced. Mega Sol supplies sunlight for the holder's own moves. A Mega Sol user can still take sandstorm damage.

In doubles, each residual phase visits all occupied positions before checking for knockouts. A weather tick does the same in singles. `DoublesCheckFaints` checks the side opposite the acting battler first and keeps the first terminal result. If Explosion knocks out both entire teams in doubles, its user wins. The player loses a simultaneous wipeout in singles.

Several abilities have special rules in the original assembly.

| Ability | IslandWalker behavior |
| --- | --- |
| Curious Medicine | Cures its user's major status on entry in singles. In doubles it resets the living partner's stat stages. In rain, Hydration calls this same routine during early recovery. |
| Plus and Minus | In singles, Plus raises Special Attack and Minus raises Special Defense each turn. In doubles either ability boosts Special Attack with a partner that has either ability. |
| Healer | Checks its living partner after poison and burn damage. |
| Power of Alchemy | Excludes Wonder Guard in addition to the Trace exclusions. A copied entry ability can trigger immediately. |
| Rough Skin and Iron Barbs | Rough Skin takes 1/16 of the attacker's maximum HP if the holder survives. Iron Barbs takes 1/8 even on a knockout. |
| Berserk | Records a hit crossing half HP, then rechecks the holder after all hits and healing. A Sheer Force boost prevents the trigger. |
| Mold Breaker | Can bypass the other team's Damp, Crystal Memory and Flower Gift. Ability Shield protects the holder's contribution, including when that holder is the target's partner. |

All four positions clear the prior turn's damage history before either opponent selects a move. Assurance sees any HP loss during the turn, including recoil and HP paid to use Substitute. Revenge and Focus Punch check for a direct hit. Counter and Mirror Coat require a qualifying attack and the original attacker must still be on the field.

Rage multiplies damage by one plus the hits taken during the chain. Selecting a different command ends the chain. Rage Fist tracks direct hits separately, counting individual strikes and resetting on switch-in. Consecutive Destiny Bond clears the previous effect when the second attempt fails. Flinching interrupts Fury Cutter's chain and prevents a thawing move like Scald from curing freeze.

Flail and Reversal use the power table from `data/moves/flail_reversal_power.asm`. The original `ConstantDamage` routine divides the HP numerator and denominator by four before taking their ratio when maximum HP reaches 256. Both move scripts skip critical hits and random damage variation. Counter and Mirror Coat use the prior qualifying hit without an additional accuracy roll.

Future Sight and Doom Desire schedule one attack per casting position. The target is a position and the caster is a party member. Two teammates may aim at the same opposing position. On arrival the engine uses the current occupant's defenses, types and held item. If the caster has switched out, it uses that member's party stats with neutral stages. The delayed hit bypasses Protect and Endure, can break a Substitute and costs Life Orb HP only if the caster is still active. The impact uses `BE_RESIDUAL`.

Cud Chew remembers an eaten Berry separately from the item that Recycle or Harvest can return. A Berry received through Fling can supply the second effect even when the recipient still holds another item. An eaten Custap Berry affects one move order check. Leppa and Hopo Berries prefer an empty PP slot before a partially depleted one when consumed by an external effect.

Wrap and Mean Look keep separate source positions. Switching or losing one trapper clears only its own effect. Binding Band strength is fixed when the hit lands. Baton Pass carries Mean Look but releases Wrap and Anchor Shot. Ghost types and Shed Shell can switch through these traps. Run Away lets the user flee and bypasses trapping abilities when switching, but a binding move can still prevent recall.

Red Card and Eject Button recheck the holder's item and HP after all hits. A Knock Off or a second-hit knockout can cancel the switch. Red Card checks for a legal replacement before consumption, then checks Ingrain and Suction Cups. Eject Pack ignores Parting Shot's drops. A successful item switch cancels a second switch from U-Turn or Volt Switch. Contact with a Rocky Helmet during a draining move costs HP after recovery. A Life Orb costs HP before Pickpocket can steal it.

Use `battle_shiny` to read the active appearance. Illusion borrows the last eligible teammate's appearance and records its exact slot. Transform keeps the user's shiny state. Neutralizing Gas suppression is recalculated on entry, removal and ability changes. Ability Shield, Mold Breaker and the source's breakable ability list participate in the individual hit checks. Redirected attacks consider turn order, Trick Room and entry order.

The original `SetActiveBattleFormSpecies` changes only the active species for Mimikyu's busted disguise and Cherrim's Sunshine Form. Both retain live type changes. For example, if Mimikyu has become Normal through Conversion, the first kick of Triple Kick breaks the disguise and the next two kicks can still connect.

`battle_ai.inc` and `battle_tactics.inc` use the source trainer-class profiles, move groups and two trainer item slots. The planner shares its damage calculation with live attacks. Its preview never consumes a held item or rolls for a hit. The doubles planner evaluates targets, beneficial spread damage, hits on a partner and likely overkill. In Luana's first turn, Alakazam deliberately Flings Magic Powder at its own Marowak to change its type to Psychic. The tactic requires the correct living ally and item.

The AI checks both item slots in the priority order from `engine/battle/ai/items.asm`. The source trainer's Super and Hyper Potions use 50 and 200 HP, respectively, while the player's Bag uses its manual-use values. Cissy, Danny and James keep party order when replacing a fainted lead. Other trainers compare reserve moves against the opponent's types and check whether the reserve is itself vulnerable.

For a voluntary switch, each trainer sees the opposing Pokémon's four most recent distinct move IDs in first-use order. Switching the player resets that position's history. Before a move is revealed, the AI estimates danger from the opponent's types. It then scores both battlers' damaging move coverage, checks for a reserve immune to the last observed attack and looks for a safe super-effective reply. The last tick of Perish Song relaxes the matchup requirement. Split trainers stay within their own party slots, and two active opponents cannot choose the same reserve. Counter, Mirror Coat, Perish Song, Mean Look and other move choices use this same history.

The ordinary reserve threshold uses `4 * HP >= max HP`, the stated intent of `FindEnemyMonsWithAtLeastQuarterMaxHP` in `engine/battle/ai/switch.asm`. That routine shifts the low byte right while rotating the high byte left, which makes its literal result depend on the bottom two HP bits. This port deliberately uses the stated quarter-HP test. Immunity candidates and emergency fallback replacements can still switch in at 1 HP. Estimates and tie breaks can differ from the original trainer's choices.

## Safari practice

From singles, press left once, then A to meet Rhyhorn. Change the target and level before starting if you like. The recording shows Orange facing a wild opponent without sending out a team member. Bait and rocks reuse the throw, berry and stone art. The Game Boy script cues Throw Ball for both, then Tackle sixteen original frames later for the rock.

The rules live in `src/battle_safari.inc`. The wild opponent gets its starting catch factor from its species and its escape factor from the original group table. The flee roll uses the mood before each throw. Eating quarters the escape factor with a minimum of one. Anger doubles it with a cap of twenty. Each point is five percent. Bait halves the catch factor down to three, while a rock doubles it up to twenty. Either action replaces the opposite mood and adds two to six turns up to a maximum of six. Anger expiring restores the base catch factor. Bait expiring leaves the new factor in place.

A Ball uses four separate 16-bit checks. A successful catch takes priority over fleeing, as does the out-of-Balls message on a failed last throw. A full party can send a new catch to storage if a slot is available. A full PC and party cancel the throw without using a Ball. No ability, ordinary Bag stock, critical capture, PP or XP is involved.

The Practice lobby starts each match with 30 Balls and discards the catch on exit. An eventual field encounter can pass in the remaining count and read it back from `b->safari.balls`. There is no Safari area on the current map.

## Capture, rewards and temporary forms

* A Ball consumes one physical item. Only a single remaining wild opponent may be caught. Four successful checks give three visible shakes, with a separate critical-capture path. When all six party slots are occupied, the field must reserve PC capacity before setting `allow_box`. On a successful overflow catch, `boxed` is true and `wild` holds the captured record even if the survivor occupied position 3.
* The low six bits of the caught byte hold the source Ball code. The high bits preserve the time slot. Heal, Friend and Rocket Balls apply their source effects. Consumed Berries stay consumed. Knock Off, Recycle and trainer Trick track the item and its original owner separately. Recoverable equipment returns to its holder, then to the Bag or PC if the slot is occupied. When both stores are full, the field can recover the `overflow_count` IDs in `overflow_item`.
* Heal Ball and Lunar Dance restore boosted PP. Three boosts on a 40 PP move restore 61 PP. Healing Wish only restores HP and status. Attached Mail, including Postcard, is protected from Knock Off, Trick and theft.
* Each defeated opponent has its own participant mask. Survivors receive independent level-scaled experience and EV rewards, including optional Exp. Share and trainer, owner and held-item modifiers. The newly caught Pokémon is excluded. The field can use `critical_hits[slot]` as a saturating evolution counter.
* Pay Day contributes twice the user's level and Make It Rain contributes five times the user's level. Both teams contribute. After a win or catch, `money` already includes the Amulet Coin or Luck Incense multiplier. Apply `amulet_coin` separately to the trainer prize. `coins` receives Coin Collector's Gimmighoul Coins up to a cap of 999. Ability pickups go straight to party held slots. Wild drops roll independently for each original wild species and enter the Bag when space is available.
* A matching stone, a team key and an eligible party-slot bit enable Mega Evolution. Each team has one activation. The transformed member can switch out and return before the battle ends. The raw party record always keeps its original species.
* For a scripted single wild Mega, set `wild_mega` before the first advance. The opponent needs a matching stone unless it is Marshadow. Zenith Marshadow has three HP layers. A Ball thrown during combat is knocked away. When the last layer is defeated, the original form returns at one HP, awards XP once and offers a guaranteed capture. In `boss_weakened` mode use a Ball or choose Run to leave victorious. The field decides where to enable this mode.

## Source coverage

These checks use the supplied IslandWalker assembly and the generated full roster. `tests/battle_parity.inc` exercises the public turn loop. `tests/battle_lists.py` reads the original tables and compiles a separate host test of the internal rule functions. The table distinguishes direct source comparisons from gameplay checks.

| Area | Original data and rules | Verification |
| --- | --- | --- |
| Moves | 569 moves use 243 of 256 effect IDs in `data/moves/moves.asm` and `effects.asm` | All 376 attacks reduce a valid target's HP. All 193 status moves have a success or expected failure check. The tests supply required conditions such as sleep, prior damage, held items or a partner. |
| Restrictions | `engine/battle/move_effects` and `engine/abilities` | Each move is checked against Gravity, Heal Block, Substitute, Encore, Mimic, Sheer Force and the Parental Bond script scan. Other cases include mid-turn Imprison, Snatch, Pressure and called moves. |
| Species and abilities | 552 species and forms, 208 named abilities, 203 assigned by the roster | Level 100 party reads and battle smoke tests cover every ID. Source comparisons cover all 64 abilities that Mold Breaker bypasses, Ability Shield, Neutralizing Gas and seven low-HP boosts. Focused cases cover entry, retaliation, weather, partner effects, switching and persistent per-member state. |
| Items | 633 items, 494 holdable, 117 held codes including `HELD_NONE` | Each item is tested against Fling, Natural Gift's 81 Berry records and the 18 type-boost codes. Each of the 59 usable non-Ball commands updates the expected field or party state and spends one item. All 40 Ball IDs and one deliberate NoEffect command are exercised. |
| Trainers | 106 class profiles, six AI move groups, 193 generated teams | Compare every profile and move-group membership against `data/trainers` and `data/battle/ai`. Optional trainer tests play every team against a copy, including all seven doubles lineups and Luana's opening. |
| Mega Evolution | 51 entries in `MegaEvolutionTable` plus the explicit Partner Dragonite mapping | All 349,416 species and item combinations are compared with the original table. All 52 eligible pairs transform and revert. Tests also cover permissions, duplicate requests, party records, switch-in and the optional wild boss. |

Several rules intentionally follow source code where a description suggests otherwise. Dark Void always fails in this roster. Eggant Berry has a party menu flag and a NoEffect handler. Razor Claw and Razor Fang both have `HELD_NONE` in this revision. Fling can still use Razor Fang's special effect.

Nionio Berry's description says it raises a lowered stat by one stage. The original `FindNionioLoweredStat` sets bit 4 of the stage code and `ChangeUserStatStage` adds one to the encoded amount. The first lowered stat therefore gains two stages, or four with Ripen, subject to the usual stat limits.

Held Metronome tracks the resolved attack even when Sleep Talk called it. Continuing Rollout or a rampage retains the previous multiplier. Missing every target, failing a move, losing the item or sitting out a recharge turn breaks the chain. Charging Dig counts as a use. Rollout and Ice Ball double damage after type modifiers and before the random roll. Wring Out and Crush Grip add one after scaling by the target's HP fraction.

Low Kick, Grass Knot and the Heavy Ball use the original tenths of a pound from `PokemonBodyData`. The separate metric table drives the Pokédex. The two imply different results after applying both Light Metal and a Float Stone to Clefable.

In sunlight, Thunder and Hurricane start at 128 out of 256 before accuracy, evasion and held items. Wide Lens raises that neutral threshold to 141. Zap Cannon and Wonder Skin use the ordinary 50 percent threshold of 127. Rain makes Thunder and Hurricane hit without a roll after the earlier checks for protection and semi-invulnerability.

The status tests check that Foul Play borrows the target's base Attack and stage while the user's ability, equipment and burn still apply. Facade doubles move power and retains the source burn penalty unless Guts cancels it. Quick Feet skips frozen holders. Psycho Shift preserves the user's condition if the target cannot receive it. One-hit knockout moves check levels and Sheer Cold's Ice immunity before Lock-On or No Guard. Confusion self-damage applies Reflect in singles and can trigger Focus Sash.

## Direct comparison with IslandWalker

The [damage tests](../tests/damage_compare.py) exercise both sides of a battle. The original cartridge and the C engine receive the same levels, types, stats, stages, conditions, abilities, equipment and one fixed random byte per hit. Each side supplies eight values for comparison. These are reduced Attack and Defense, power, level, damage before the type command, type matchup, modified damage and final rolled damage.

The 30,720 comparisons include 86 attacks, with 2,048 cases in each of 15 groups. The groups cover the type chart, both orders of resistance and weakness, stat caps, screens, weather, terrain, species-specific equipment, doubles, partner effects, charge turns and conditional powers. Some cases use deliberately unusual combinations of types and abilities to isolate a rule. Immunity, accuracy, status moves and complete turn sequences have separate tests. See the [test instructions](../tests/README.md) to replay the original commands.

The standard capture run compares the catch rate, shake threshold and critical capture value for 256 cases per Ball. The extended runs use 16,384 cases per damage group and 2,048 per Ball. `tests/battle_commands.py` independently executes individual commands on both engines. These include priority, Speed, accuracy, weather, sleep, semi-invulnerable turns, passive items and damage reactions. Regression tests cover resistance berries and Focus Sash when a move bypasses Substitute, berries at one HP, capped stat boosts and the interaction between Heal Block and passive recovery.

Using a Persim or Reped Berry from the Bag bypasses Embargo to cure confusion. Embargo still prevents automatic use of a held Berry.

These deliberate differences matter when comparing individual results.

* The original confusion routine can read an unrelated address for Attack. The port uses the same self-hit calculation for both sides. The paired confusion checks start with equal incoming damage and compare Focus Sash behavior.
* The port restores PP on both the party record and the active battler. The original `BattleRestorePP.UpdateBattleMonPP` advances six bytes from the moves array. The PP array starts ten bytes later, so the original can overwrite unrelated battle data instead.
* PP Max adds all remaining PP Ups and preserves spent PP. The Game Boy dispatcher restores up to 10 PP like Ether. The medicine probe checks these effects separately.
* A female Snorunt can evolve with a Dawn Stone without an extra landmark check. The port follows its evolution record.

## Host verification and limits

`tests/battle.c` checks the ten opening species, all twelve regular abilities, status, early damage thresholds, capture prompts and rewards. It replays 3,400 early matchups twice. Further cases check multi-hit and spread reactions, partner abilities, traps, held-item switching, weather expiry and simultaneous knockouts. `tests/battle_full.c` exercises every generated move ID, all species at level 100, every ability ID, holdable items, Ball IDs and matching Mega forms. Specific assertions cover command undo, target selection, redirection, split teams, pivots, hazards, charge turns, Eevium, scripted bosses, map effects, trainer decisions, wild escape, drops, XP, friendship and PC handoff. `tests/encounter.c` checks the step, wild generation and fishing paths independently of field movement.

The controller tests in `tests/battle_items.c` and `tests/battle_escape.c` exercise actual menu inputs, from choosing a particular Bag row to a Run attempt after fainting. `tests/battle_theft.c` checks ownership and restoration, including full storage and repeated Trick exchanges. `tests/field_items.c` covers field use, cancellation and registration. `tests/party_teaching.c` checks teaching, evolution records and field rides. `tests/eastern.c` completes the Blood Moon encounter through both a victory and a Poké Doll escape.

The ID sweeps check execution and invariants. They do not prove that every combination of moves, abilities and items matches the original engine. The N64 implementation has its own random sequence, text layout and AI. Exact link-battle synchronization, full story scripting and hardware performance are outside the scope of these host tests.

Run the following from a Linux shell at the project root. The optional trainer build exercises every generated trainer party against a duplicate team. The numeric argument sets the number of additional randomized battles. Long matches continue past the 100-turn checkpoint and must finish within 1,000 turns. Only the final Python command requires the original source checkout. Pass the path to the root of that checkout.

```sh
(
set -e
mkdir -p build/battlecheck build/qa-temp
export TMPDIR="$PWD/build/qa-temp" TMP="$PWD/build/qa-temp" TEMP="$PWD/build/qa-temp"
cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/battle.c \
  src/battle.c src/battle_data.c src/party.c src/bag.c src/care.c -o build/battlecheck/rules
./build/battlecheck/rules
cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/encounter.c src/encounter.c \
  src/battle.c src/battle_data.c src/party.c src/bag.c src/care.c -o build/battlecheck/rolls
./build/battlecheck/rolls
cc -std=c11 -Wall -Wextra -Werror -O1 -g -Isrc -DBATTLE_TEST_TRAINERS \
  -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined \
  tests/battle_full.c src/battle.c src/battle_data.c src/party.c src/bag.c src/care.c \
  src/trainers.c -o build/battlecheck/full
./build/battlecheck/full 12000
python3 tests/battle_lists.py ~/IslandWalker
)
```
