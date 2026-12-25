# Proposal: War's creatures fight as squads, cast from seven Paragon heroes

**Status: a proposal for the project owner, written 2026-12-06, and rewritten the same day after two sets of
answers from the owner (section "Ruled 2026-12-06"). Nothing is built, and `docs/Cataclysm_GDD_v2.md` is not changed by this
file.** It was written without the editor, from the packs' folder and file names in the main checkout. **No clip
length, triangle count or skin colour in it was measured;** the section "What only the editor can settle" lists them.
Every squad size, order and timing below is a proposal, and each is labelled as a judgement where it is one.

**Amended 2026-12-11** for the owner's answer of 2026-12-09 that Greystone is War's Cataclysm boss only
(`docs/DECISIONS.md`, 2026-12-11, "War's Cataclysm boss is the Warlord ..."). A War dungeon's boss floor gets a
Boss-rung Champion, and Greystone leaves this file's roster. Since this file was written, War creatures slice 1a has
built the Shieldbearer, the Archer and the Legionary, and slice 1b, on a branch and not yet merged, the Gunner, the
Diver and the Champion, built as the Centurion. **Since 2026-12-12 (War creature squads slice S1) every group on
a War dungeon's floors is a squad of them**, placed with its rarity and size as ruled below. **Since 2026-12-13
(slice S3a) a squad holds its formation**, and since slice S3b the same day its flankers close on a player who stands
still in front of it. Since slice S4a the same day its leader calls the Archers' Volley every 8 s, and since
slice S4b Advance and Hold the line in turn with it, and since slice S4c Focus as well.

## What the owner asked for

The project owner, 2026-12-04, verbatim:

- "for the war enemies I think we should use Murdock - all black skin, feng mao - golden armor skin, Kwang - all
  grey skin, Serath - mostly grey skin, Greystone - bear helm skin, Terra - silver skin, and Sparrow - black cloak
  skin. They fit War pretty nicely I think."

And on 2026-12-06: "I'll add them to the project so we can start on setting up the war enemies".

The seven packs are in the main checkout at `game/Content/Paragon<Hero>/`. Like every Paragon pack they are
gitignored, so no worktree has them.

## Ruled 2026-12-06

The first version of this file gave each hero one of the Demonic roster's seven roles. The owner, relayed by the
coordinating session, answered four of its questions:

1. **Roles.** Verbatim: "I think the war enemies should act differently from death and demonic no? War theme to me
   is less rush and chaos and more formed lines, specific roles, strategic attacks, etc. Thoughts?" **The owner does
   not take the seven Demonic roles.**
2. **A swarm of heroes.** Verbatim: "See previous answer". **War has no swarm.**
3. **The four attacks close to War's modifiers.** Chosen: "Keep them, made different". Sparrow's arrow rain,
   Murdock's shield, Greystone's deflect and Terra's helmet stay in, each with an effect that differs from the
   modifier it resembles. The section "The four attacks made different" says how.
4. **War's Cataclysm boss.** Chosen: "Choose a creature later (Recommended)". **Chosen on 2026-12-09: Greystone,
   the Warlord**, fought in an arena of its own (`docs/Proposal_War_Cataclysm_Boss.md`).

The coordinating session answered the owner's "Thoughts?" with these, **as its own judgement**: squads with a leader
rather than packs, with a shield line in front, ranged behind it and flankers; squads hold formation; the leader calls
timed actions (a volley on the player, a line-wide shove, focus on a minion); killing the leader breaks the squad
back into individuals; Serath and Feng Mao punish standing still in front of the line; sentries tie in with sight.
It also told the owner this costs more than the first version: squad movement and leader orders are new AI, and the
simulation needs War archetypes of its own.

**Sight.** The owner has ruled that ordinary enemies see in a cone (issue
[#3188](https://github.com/sdubois777/Cataclysm/issues/3188)). Built on 2026-12-24.

**The owner's second answers, the same day**, verbatim from the question dialog, after the coordinating session told
the owner that two of its precedents for rarity per squad were wrong and one was unconfirmed:

5. **Rarity per squad.** "Rarity per squad, modifiers per creature". The whole squad shares one rarity, and each
   member rolls its own modifiers. The sizes shrink as the rarity rises (section "Rarity per squad").
6. **The leader's rung.** "One rung up, capped at Herald (Recommended)".
7. **The Diver in the air.** "No, only after it lands". It cannot be hit or targeted while it is in the air.
8. **Pushes.** "Yes, both push (Recommended)". Serath's wing flap and the shield line's Advance order both push the
   player. The player's existing immunity clauses for being moved apply to both.

**Cloth is off,** ruled by the coordinating session, as for every enemy. Terra's pack has `Terra_Cloth_Collisions`
and Sparrow's has `Sparrow_Dynamics`; neither is used.

## What War has today

- **War has no creatures of its own.** The design document, under the Cataclysm selection rule: "War still has no
  creatures of its own: a War dungeon is filled with the Demonic creatures, dealing War damage."
- **War's enemy modifiers** (`game/Data/EnemyModifiers.csv`, War column) are Commander, Battle Cry, Armored
  Juggernaut, Drums of War, Shield Wall, Artillery Barrage, Battle Scarred, 1 On 1 and Phalanx.
- **The innate-ability rule binds the new creatures.** The design document says "An innate ability must not
  duplicate a modifier its own Cataclysm can roll". Two of War's modifiers matter most to a squad. **Commander**
  and **Drums of War** raise nearby allies' movement and attack speed. So a squad leader must not do that as an
  innate ability; its orders do other things (below).
- **Phalanx works with squads, and that is not a clash.** Phalanx gives an enemy 10% damage reduction for every
  other enemy within 5 metres. A squad holding formation keeps its members within 5 metres of each other, so a
  creature that rolls Phalanx is stronger inside a squad. The rule is about innate abilities, and no squad creature
  has damage reduction from neighbours built in, so nothing is duplicated.
- **The simulation has packs for one creature.** `PACK_SIZE` in `sim/cataclysm_sim/enemy_abilities.py` gives the
  Imp a pack of 10, and no other creature has one.

## What the genre settles, and what it does not

I looked for enemy groups with leaders, formations and orders in shipped games. **Every quotation below was read
on the page named, on 2026-12-06,** by a fetch tool; none is from memory.

| Game | Source | What it shows |
|---|---|---|
| Path of Exile, Legion | `poedb.tw/us/Legion_league` | Armies drawn up by rank: a monolith modifier reads "High Rank monsters are near the front of the Legion". Named troops include, for the Eternal Empire, "Imperial Legionnaire", "Imperial Bannerman" and "Heavy Guard", and for the Templars "Templar Tactician". Each Legion can have a General, and encounters can have Sergeants. **The page does not say what a Sergeant does or what a General's death does to its troops.** |
| Diablo II | `classic.battle.net/diablo2exp/monsters/bonus.shtml` | "Unique spawns with 3-6 minions". Some of a Unique's bonuses reach its minions, e.g. "Extra Fast: +100 movement speed for Unique and Minions". **The page does not say what happens to minions when the Unique dies.** |
| Diablo IV | `maxroll.gg/d4/resources/elites-affixes` | "Elites can spawn with Minions that are normal mobs with increased Life values." No affix found that buffs nearby allies. |
| Grim Dawn | `grimdawn.com/guide/gameplay/monsters` | "Hero Monsters represent the champions of the enemy". Several hero types buff nearby allies through an aura. One example: Defender "creates an aura which reduces damage taken by itself and nearby allies". **The page says nothing about what a pack does when its hero dies.** |
| Halo (shooter) | `halopedia.org/Unggoy` | Grunts lose their leader: "If their commanders are eliminated during combat, they frequently panic and scatter in random directions." |
| Total War: Rome II (strategy) | the game's manual, `r2encv2.totalwar.com/.../0087_enc_page_battle_play_phase_conflict_morale/` | "The presence of the general alone can improve morale". Also: "Any units or ships that rout following a general's death will automatically become shattered" (a shattered unit can no longer be rallied). |

**Not found.** I found nothing on Last Epoch's Immortal Empire troops on any page I could read. The pages that
might answer, its wiki pages and Icy Veins, refused the fetch tool. Jeff Orkin's F.E.A.R. talk (GDC 2006) is the
best-known account of enemies that coordinate as a squad; its PDF came back as unreadable binary, so nothing from
it is used here.

**What the research settles:**
- An enemy group with a leader and followers is standard in the genre: Diablo II's Uniques, Diablo IV's elites and
  Grim Dawn's heroes.
- A leader that strengthens the creatures near it is standard too (Diablo II, Grim Dawn).
- Ranks in a fixed order, with the stronger troops at the front, have shipped in an action RPG: Path of Exile's
  Legion.
- A leader's death breaking its followers has shipped in a shooter (Halo) and a strategy game (Total War). I found
  it in no action RPG.

**What it does not settle, and is my judgement:**
- **Timed orders called by a leader.** I found this in no action RPG. It is specific to this game.
- **The squad's shape and sizes.**
- **What a leader's death does.** The precedents disagree: Halo's grunts run away; Total War's units cannot be
  rallied. Neither is an action RPG.
- **The leader buffs nothing by being alive, and acts only through orders.** Diablo II and Grim Dawn leaders do buff
  nearby allies passively, but War's Commander and Drums of War modifiers already do exactly that.

## The recommendation: squads of five roles, led by a sixth

**A War dungeon's creatures come in squads.** A squad holds a formation: a shield line in front, ranged creatures
behind it, and flankers at its ends. It has one leader, who calls orders. When the leader dies, the squad becomes
individuals. The seventh hero, Greystone, is War's Cataclysm boss only, and is not in a squad (amended 2026-12-11).
On a War dungeon's boss floor, a Champion at the Boss rung leads the guard.

| Hero | Name | Place in the squad | What a player has to do about it |
|---|---|---|---|
| Terra, silver | Shieldbearer | The front line | Get round it or through it to reach the ranged creatures behind |
| Sparrow, black cloak | Archer | Behind the shield line | Avoid its shots, and get out of the marked circle when a volley is called |
| Murdock, all black | Gunner | Behind the shield line, at its centre | Avoid the long shot's marked lane; break or walk round its barrier |
| Feng Mao, golden armor | Legionary | A flanker at either end of the line | Keep moving: it closes on a player standing still in front of the line |
| Serath, mostly grey | Diver | A flanker, held back | Keep moving: it dives on a spot where the player has stood still |
| Kwang, all grey | Champion | The leader, behind the shield line | Kill it first, to stop the orders and break the formation |
| Greystone, bear helm | Warlord | Not in a squad: War's Cataclysm boss only, in its own arena (`docs/Proposal_War_Cataclysm_Boss.md`) | The Cataclysm boss fight |

**A squad's size follows its rarity** (ruled, section "Rarity per squad"). The members, not counting the leader, are
split this way. The split is my judgement, to be tuned in the simulation:

| Squad rarity | Members | Shieldbearers | Archers | Gunners | Legionaries | Divers | Leader, one rung up |
|---|--:|--:|--:|--:|--:|--:|---|
| Common | 9 | 3 | 2 | 1 | 2 | 1 | an Elite Champion |
| Elite | 6 | 2 | 2 | 1 | 1 | 0 | a Legendary Champion |
| Legendary | 5 | 2 | 1 | 1 | 1 | 0 | a Herald Champion |
| Herald | 4 | 1 | 1 | 1 | 1 | 0 | a Herald Champion (capped at Herald) |

**A patrol is a squad with no leader**, my judgement: half the members of a squad of its rarity, rounded up (5, 3,
3 and 2), drawn in the same order. It keeps its formation but calls no orders. It is the small group a floor's
corridors hold, and it teaches the formation before the orders arrive.

**The boss floor's guard** is a squad whose leader is a Champion at the Boss rung (amended 2026-12-11; it was the
Warlord). The Champion is the floor's boss, placed as a Boss is placed, so the guard's rarity is drawn as any squad's,
and the Champion's own rung is the Boss rung, not one rung above the squad.

**Built 2026-12-12, War creature squads slice S2.** The Champion is a Centurion at the Boss rung, named "Champion" on its
bar. Its guard is the whole squad of slice S1, its own Centurion included, standing on the boss room's free cells
nearest the Champion. The coordinating session's rulings of that day, in `docs/DECISIONS.md`, settled what this
paragraph left open.

### The formation

**Built 2026-12-13, War creature squads slice S3a**, with the coordinating session's figures of that day in
`docs/DECISIONS.md`: the places below, the line holding at a Shieldbearer's swing reach, a member walking back from
more than 1 m, the line turning at 90 degrees a second, closing up or filing into a column where it does not fit, and
no formation without a Shieldbearer. **The flankers' standing-still trigger is built too (slice S3b, 2026-12-13)**: within
8 m in front of the line, moved under 0.5 m, for 2.0 s, the Legionaries and the Diver leave their places.

My judgement:
- **The squad moves together.** It moves at the pace of its slowest member, and each creature keeps to its place
  in the formation.
- **The squad turns to face the player.** If the player gets behind the line, the line turns. It does not stay
  open from behind, because the owner ruled on 2026-08-09 that enemies have no positional weak points.
- **Ranged creatures stay behind the shield line while the line stands.** Once every Shieldbearer is dead, the
  ranged creatures fight in the open.
- **Flankers wait at the line's ends.** A Legionary leaves its place when the player has stood within the line's
  reach and has not moved for about two seconds. The Diver dives on such a spot. This is how "Serath and Feng Mao
  punish standing still in front of the line" is built.

### The leader's orders

**The clock and the Volley are built, 2026-12-13, War creature squads slice S4a**, with the coordinating session's
figures of that day in `docs/DECISIONS.md`: an order every 8 s, the first 3 s after the squad forms, only with the
player within 20 m; the Volley's one 4 m circle on the player, landing 2.0 s later for 1.5 of each living Archer's hits;
the Archers shooting nothing else meanwhile; a marked Volley landing even if the leader dies; and the boss floor's
Champion calling none. **Hold the line and Advance are built too (slice S4b, 2026-12-13)**: the leader calls Volley, then
Advance, then Hold the line in turn, passing over one that cannot act; a hold makes the Shieldbearers immune to being
stunned or moved for 4 s; an Advance draws a lane 3 m deep and a metre past each end of the line, and after 1.0 s
strikes what is in it once and pushes it 4 m. **Focus is built too (slice S4c, 2026-12-13)**, last in the rotation:
with one of the player's minions within 10 m of the line's centre, the Archers and the Gunner attack the one nearest it
for 6 s or until it dies, under a red ring; a taunt still outranks it.

The leader calls one order at a time, about every eight seconds (my judgement). **Every order is announced
before it acts:** the leader plays a clip and shouts, and each order that lands on the ground draws its marker
first. That is the design document's telegraph rule.

| Order | Who carries it out | What it does |
|---|---|---|
| Volley | Every Archer together | One circle is marked on the player's position. The arrows land in it after the marker's delay. This is the Archer's arrow rain. |
| Hold the line | Every Shieldbearer | The Shieldbearers close their helmets and plant. For a few seconds they cannot be stunned or moved, and they keep their place in the line. |
| Advance | The shield line | The line steps forward together and shoves whatever is in front of it back. **It pushes the player** (ruled: "Yes, both push"), and the player's immunity clauses for being moved apply. |
| Focus | Every ranged creature | They all target one of the player's minions, which the owner ruled are allies (2026-11-28). When the player has no minions, the leader does not call it. |

### When the leader dies

**Built 2026-12-13, slice S3a**, with the pause at 2.0 s and a wind-up already under way still landing.

**The squad becomes individuals.** No more orders are called, the formation ends, and each creature fights as an
ordinary enemy of its kind. For the first two seconds, none of them attacks (my judgement). That pause is the
reward for killing the leader first, and the player can see it. **They do not run away.** In this genre, enemies
that run make the player chase them, and none of the action RPG sources above does it.

## Rarity per squad: ruled

**Ruled 2026-12-06.** The owner first asked, verbatim: "So if war is going to do squads, do you think instead of
individual enemies having different rarities we should apply it per squad? For instance, instead of a squad of like
10 enemies with 1 random herald and an elite, the entire squad would be made of heralds or entirely of elites?" Then,
offered choices, the owner chose "Rarity per squad, modifiers per creature" and "One rung up, capped at Herald
(Recommended)".

**The rule:**
- **A squad draws its rarity once**, and every member has it. It draws from today's per-creature weights: Common
  0.59, Elite 0.2, Legendary 0.15, Herald 0.06.
- **Each member rolls its own modifiers**, as every creature does today: one per rung above Common, from War's
  column and the Generic one.
- **The leader is one rung above its squad, and never above Herald.** A Herald squad's leader is a Herald. The
  design places Bosses and never rolls them: "a Boss is never rolled but placed, at the exit of a floor that has one".
- **The squad gets smaller as its rarity rises.** Common 9, Elite 6, Legendary 5, Herald 4 members, not counting the
  leader. These are placeholders for the simulation to price (see the correction below).

**A correction to the sizes, by the coordinating session.** It first relayed the placeholders put to the owner as
"Common 9, Elite 6, Herald 5, Legendary 4". The rungs run Common, Elite, Legendary, Herald, so that list gave the
higher rung, Herald, the larger squad. The coordinating session then corrected it: it had put Herald above Legendary
out of rung order, and the owner meant sizes that shrink as the rarity rises. **Legendary 5 and Herald 4 stand.** The
sizes are placeholders the coordinating session set under the owner's delegation of unstated numbers.

### What the genre shows

The coordinating session gave three precedents from memory. I checked them on pages a fetch tool could read on
2026-12-06. **Two were not confirmed, and one is contradicted.** The owner was told this before ruling.

| Precedent as given | What the readable page says | Verdict |
|---|---|---|
| Path of Exile: a magic pack shares its rarity and modifiers, and a rare comes with magic minions | `poedb.tw/us/Monster`: magic monsters have "one monster affix" and "appear in smaller groups". Rares "spawn by themselves or with a group of normal monsters". | **Not confirmed.** The page does not say a magic pack's members share modifiers. It says a rare's group is normal monsters, not magic ones. The wiki pages that might say more refused the fetch tool. |
| Diablo II: a champion pack shares its affixes | `classic.battle.net/diablo2exp/monsters/bonus.shtml`: "Champions spawn in groups of 2-4". All but one are plain Champions; the last has an equal chance of being a Champion or one of four other kinds. A Unique "spawns with 3-6 minions", and in Nightmare and Hell the minions get part of some of its enchantments, e.g. "Minions gain +33-50% Cold Damage." | **Contradicted for champions.** A Diablo II champion group does not all share one kind. A Unique's minions get part of some of its bonuses, not all of them. |
| Diablo III: a champion pack shares its affixes | No readable page. The wiki pages for Diablo III refused the fetch tool. | **Not confirmed.** |

**What it supports:** groups that come in one rarity, smaller as the rarity rises. Path of Exile's magic monsters
"appear in smaller groups", and Diablo II's champions come in groups of 2 to 4. The owner's choice that each member
rolls its own modifiers needs no precedent: it is today's rule, kept.

### How it changes the existing rules

- **Today each creature draws its own rarity** (the design document, "What actually spawns is drawn from its own
  weights", and `game/Data/EnemyRarities.csv`). A War squad draws once, at the same weights.
- **Modifiers do not change.** Each creature still carries one per rung above Common and rolls them itself. A Herald
  squad is four Heralds and a Herald leader, each with three modifiers of its own.
- **Phalanx** gives 10% damage reduction for every other enemy within 5 metres, and a formation keeps its members
  that close. A member that rolls it is stronger in a squad than alone. The simulation should see that.
- **The Dungeon Score does not change.** Its rarity weights are a port of the authoritative model, and the design
  says they stay untouched.

### What it does to loot

**A creature's gear drops per kill** are Common 0.08, Elite 0.25, Legendary 0.5 and Herald 1.0 (the design
document's loot table). Material drops are half of those at every rung, so they move in the same proportion. At
today's weights one creature averages about 0.232 gear drops. Modifiers do not change drops, so "modifiers per
creature" leaves this arithmetic as it is.

**Per squad, with the leader one rung up and capped at Herald:**

| Squad rarity | Chance | Members | Their gear drops | Leader | Leader's gear drops | Squad total |
|---|--:|--:|--:|---|--:|--:|
| Common | 0.59 | 9 | 0.72 | Elite | 0.25 | 0.97 |
| Elite | 0.20 | 6 | 1.50 | Legendary | 0.50 | 2.00 |
| Legendary | 0.15 | 5 | 2.50 | Herald | 1.00 | 3.50 |
| Herald | 0.06 | 4 | 4.00 | Herald | 1.00 | 5.00 |
| Average | | 7.5, and the leader | | | | 1.80 |

The arithmetic is mine, from the design document's table. Against today's rule:
- **A squad averages 8.5 creatures.** Drawn one at a time at today's weights, 8.5 creatures average about 1.97 gear
  drops. **Per-squad rarity gives about 1.80, about 9% fewer.**
- **It spreads loot far more unevenly.** A Herald squad drops 5.0 gear drops, about 5.2 times a Common squad's 0.97.
  Most squads a player meets, 59%, are Common, and each drops about half of what 8.5 creatures drop today.

**This is not yet priced.** The simulation has no War archetypes and no squads, so neither how dangerous a squad is
nor the sizes have been measured.

## The four attacks made different

The owner chose "Keep them, made different". For each one, this is how it differs from the War modifier it
resembles:

| Attack | Resembles | How it differs |
|---|---|---|
| The Archers' volley (Sparrow, `R_Ability_*_Fire`) | Artillery Barrage, "Call down explosive projectiles in random areas near the player" | **One** circle, aimed **at** the player and marked before it lands. It is ordered by the leader, so only a squad with a leader and living Archers can do it. The modifier's areas are random and near the player, and it works on a lone creature. |
| The Gunner's barrier (Murdock, `Shield`, `Shield_Loop`) | Shield Wall, "Take 75% less damage from projectiles" | **A barrier placed in the world**, in front of the Gunner (a Deployable shape). It stops projectiles that hit it, from either side, and has its own health. The player can break it or walk round it. The Gunner itself takes full damage. The modifier is a reduction the creature carries wherever it goes. |
| The Warlord's deflect (Greystone, `Deflect_InPlace`) | Shield Wall | **A short, visible stance**, about one second. A hit that lands on the Warlord in that time deals nothing, and the Warlord answers it with a strike. Melee and projectiles alike. The player's answer is to stop attacking when the stance shows. The modifier's reduction is passive, always on, and only for projectiles. |
| The Shieldbearers' closed helmets (Terra, `RMB_helmet_closing`) | Armored Juggernaut, "Gain 50% armor" | **No armour at all.** For a few seconds, on the Hold-the-line order, the Shieldbearers cannot be stunned or moved. The modifier changes how much damage gets through; the helmet changes nothing about damage. |

## Each hero's attacks, mapped to its clips

An enemy ability is written as a player skill is: a `Shape` and its parameters, and a slot (the design document,
"Vertical Slice Enemy Behaviour"). Every enemy has exactly one Basic ability. **Every attack deals War damage.**
**No clip below was measured: its length, and where in it the blow lands, need the editor.** Paragon clips carry no
damage notifies. Every pack also has an idle, a jog, hit reactions, a death, and knockback or stun clips.

| Creature | Slot | Shape | Clips | What it does |
|---|---|---|---|---|
| Shieldbearer | Basic | Strike | `Primary_Melee_A` to `_D`, slow, with recoveries | A slow axe swing at whatever reaches the line |
| Shieldbearer | Heavy | Strike | `Q_swing_B` | A wide swing, marked before it lands |
| Shieldbearer | order | SelfBuff | `RMB_helmet_closing` | Hold the line (above) |
| Archer | Basic | Projectile | `Primary_Fire_Fast` | An arrow over the shield line |
| Archer | order | Projectile | `R_Ability_Fast_Fire`, `_Med_`, `_Slow_` | Its part of the volley |
| Gunner | Basic | Projectile | `SpreadShot`, or `Fire_Fast` | A shotgun spread at a player who comes close to the line |
| Gunner | Heavy | Projectile | `TheEleven`, `TheEleven_Loop`, `Eleven_Recovery` | A long shot down a lane marked for the whole wind-up |
| Gunner | Special | Deployable | `Shield`, `Shield_Loop` | The barrier (above) |
| Legionary | Basic | Strike | `Melee_A`, `_B`, `_C`, fast variants | A quick sword cut |
| Legionary | Movement | Movement | `Dash_Attack` | A lunge from the line's end onto a player standing still |
| Diver | Basic | Strike | `Primary_Attack_A`, `_B` | A blade cut once it has landed |
| Diver | Movement | Movement | `RMB_Rise`, `RMB_Hover_Loop`, `RMB_Dive`, `RMB_Land` | Rises, hovers over a marked spot where the player stood still, then dives onto it. **While it is in the air it cannot be hit or targeted** (ruled: "No, only after it lands") |
| Diver | Special | Strike | `E_Ability_Wing_Flap` | A flap of the wings that pushes the player away (ruled: "Yes, both push"). The player's immunity clauses for being moved apply |
| Champion | Basic | Strike | `PrimaryAttack_A` to `_D`, with recoveries | A greatsword chain |
| Champion | Special | Deployable, then Movement | `Ability_Q_Throw`, then `Ability_Q_Catch` | Throws its sword into the ground and later appears at it, striking around it |
| Champion | orders | none | `Cast`, or a clip the editor shows fits | Calls the squad's orders |
| Warlord | Basic | Strike | `Attack_A` to `_D` | A sword chain |
| Warlord | Heavy | Strike | `RMB_Targeting`, `Attack_RMB` | A strike at a marked spot |
| Warlord | Special | SelfBuff | `Deflect_InPlace` | The deflect stance (above) |
| Warlord | Ultimate | Strike | `Ultimate_Entry`, `Ultimate_Part1`, `Ultimate_Part2` | Two blows, each marked, the second larger |
| Warlord | orders | none | `CardCast`, or a clip the editor shows fits | Calls its guard's orders |

**The Warlord rows above are superseded** (amended 2026-12-11): Greystone is War's Cataclysm boss only, and its
attacks are designed in `docs/Proposal_War_Cataclysm_Boss.md`. They are kept as the clips first read from the pack.

**Not used:** Sparrow's `Q_Ability`; Kwang's
`Ability_R`; Greystone's `Ability_E`, `Ability_Q` and `Ability_R`; Terra's `E_ability`. The editor shows what each
looks like, and any of them could become a creature's second attack later. Kwang's `Ability_R` is the one a
Boss-rung Champion could take as an attack more.

## Sight, and where it matters

**Nothing here depends on sight being built.** Without it, a squad is alerted the way enemies are today. When
the first member is alerted, the whole squad is alerted, so the formation never meets the player half asleep.

**With the owner's cone ruling built**, two things become possible (my judgement):
- **Sentries.** The two Archers of a squad watch outward in their cones while the squad stands. When one sees the
  player, it alerts the squad.
- **The Gunner holds its long shot without a line to the player.**

## The simulation

Squads need work in `sim/` before their numbers mean anything. My judgement of the least that would do:
- **Seven War archetypes** in `ARCHETYPES` (`sim/cataclysm_sim/enemy_stats.py`), with `cataclysm="War"`.
- **A squad table** beside `PACK_SIZE`, holding the composition above.
- **One factor for the leader:** the squad's damage and defence while the leader lives, against after it dies.
  That is how the model sees the value of killing the leader first. It does not need the formation itself.

**None of that exists.** Until it does, a War squad's health and damage are guesses.

## What only the editor can settle

1. **Each skin but Murdock's**, by looking at it (remaining question 1).
2. **Every clip's length and the moment each blow lands.** Paragon clips carry no damage notifies.
3. **Each mesh's triangle and bone counts.** The other Paragon heroes measured run 52,174 to 92,562 triangles
   (`game/docs/enemy-source-assets.md`). An 11-creature guard is about 11 such meshes at once.
4. **Which clip suits a leader calling an order.**
5. **Whether a skin is a material swap on the base mesh or a mesh of its own.** Murdock's black skin is a mesh,
   `Murdock_SF`. Kwang's pack has three meshes that are skins.

## Each hero's skin

The owner described each skin by what it looks like, not by name. **Only one of the seven is certain from the file
names.** The rest are my best reading.

| Hero | Owner's words | Skin folders in the pack | Match | How sure |
|---|---|---|---|---|
| Murdock | "all black" | `A_Executioner`, `CS_Magma`, `CS_MatteBlack`, `Tier2/Corrupt`, `Tier2/Merc`, `Tier_1_5/Shogun`, `Tier_1_5/Wasteland` | `CS_MatteBlack`: its materials are `M_Price_Arms_Black`, `_Body_Black`, `_Legs_Black` and `_Weapons_Black`. **Worn by the Gunner since 2026-12-10 (slice 1b): its mesh `CS_MatteBlack/Mesh/Murdock_SF`** | Near certain |
| Feng Mao | "golden armor" | `Tier_1/FengMaoInnerFire`, `Tier_1/FengMaoWinter` (has a material `ML_Gold_Winter16`), `Tier_2/RoyalGuard` | `RoyalGuard`, with `FengMaoWinter` the other candidate | Guess |
| Kwang | "all grey" | `Tier1/Kwang_rosewood`, `Tier1/Kwang_SilverGhost`, `Tier1/Kwang_Sunrise`, `Tier2/Kwang_Manban`, `Tier2/Kwang_Manbun_Zombie` | `Kwang_SilverGhost`. The pack's meshes include one named `KwangAlbino`, and `SilverGhost` carries the texture `T_Kwang_Albino_Mask`. **Worn by the Centurion since 2026-12-10 (slice 1b): `Kwang_Manbun_Zombie`'s mesh `KwangFrostwalker` instead**, whose saved thumbnail is grey and silver; `KwangAlbino`'s draws dark armour with gold | Guess |
| Serath | "mostly grey" | `Tier1/Serath_Frost`, `Serath_Future`, `Serath_Gold`, `Serath_Val` | `Serath_Frost` or `Serath_Future`. **Worn by the Diver since 2026-12-10 (slice 1b): `Serath_Future`**, whose saved thumbnail is grey with an orange cloth | Guess |
| Greystone | "bear helm" | `Dragonlord`, `Novaborn`, `Tough`, `WhiteTiger` | **No asset is named for a bear.** `WhiteTiger` has a helm mesh (`SM_Greystone_TigerHelm`); `Dragonlord` has fur (`MIC_Dragonlord_Fur`) | Guess, the weakest |
| Terra | "silver" | `GryphonKnight`, `MountainForge` | **Chosen 2026-12-10: the default mesh, `Heroes/Terra/Meshes/Terra`**, which is not a skin folder. Its saved thumbnail shows silver armour; both skins show blue-steel | Seen in a thumbnail |
| Sparrow | "black cloak" | `AutumnFire`, `FelineQueen`, `Monarch`, `Raven`, `Rogue`, `Tough`, `ZechinHuntress` | `Rogue`, which has a material `M_Sparrow_Rogue_Cloak`; `Raven` is the other candidate | Likely |

## Questions remaining for the owner

1. **The skins.** Look at each guess above in the editor, and confirm or correct it. Greystone's
   "bear helm" matches no file name.

## What this does not decide

- **Numbers.** Health, damage, attack intervals, the order timings and the squad sizes wait for the simulation's War
  archetypes.
- **War's Cataclysm boss.** Decided since: Greystone, the Warlord, in `docs/Proposal_War_Cataclysm_Boss.md`. This
  file decides only that a War dungeon's boss floor is led by a Boss-rung Champion.
- **The stand-ins.** When War has its own creatures, the Demonic stand-ins and the tint rule written for them stop
  applying to War. So does the case of the Succubus's Dominion granting Commander in a War dungeon (the design
  document, the innate-ability rule).
- **Mixed dungeons.** The owner's 2026-12-06 ruling that a dungeon holds the creatures of every active Cataclysm is
  not built. How a squad is counted in a dungeon's half-and-rest split of creatures is open until it is.
