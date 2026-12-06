# Proposal: War's creatures fight as squads, cast from seven Paragon heroes

**Status: a proposal for the project owner, written 2026-12-06 and rewritten the same day after the owner's
answers (section "Ruled 2026-12-06"). Nothing is built, and `docs/Cataclysm_GDD_v2.md` is not changed by this
file.** It was written without the editor, from the packs' folder and file names in the main checkout. **No clip
length, triangle count or skin colour in it was measured;** the section "What only the editor can settle" lists them.
Every squad size, order and timing below is a proposal, and each is labelled as a judgement where it is one.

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
4. **War's Cataclysm boss.** Chosen: "Choose a creature later (Recommended)".

The coordinating session answered the owner's "Thoughts?" with these, **as its own judgement**: squads with a leader
rather than packs, with a shield line in front, ranged behind it and flankers; squads hold formation; the leader calls
timed actions (a volley on the player, a line-wide shove, focus on a minion); killing the leader breaks the squad
back into individuals; Serath and Feng Mao punish standing still in front of the line; sentries tie in with sight.
It also told the owner this costs more than the first version: squad movement and leader orders are new AI, and the
simulation needs War archetypes of its own.

**Sight.** The owner has ruled that ordinary enemies see in a cone (issue
[#3188](https://github.com/sdubois777/Cataclysm/issues/3188)). It is not built.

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
individuals. The seventh hero is the dungeon's boss, and it leads a squad of its own.

| Hero | Name | Place in the squad | What a player has to do about it |
|---|---|---|---|
| Terra, silver | Shieldbearer | The front line | Get round it or through it to reach the ranged creatures behind |
| Sparrow, black cloak | Archer | Behind the shield line | Avoid its shots, and get out of the marked circle when a volley is called |
| Murdock, all black | Gunner | Behind the shield line, at its centre | Avoid the long shot's marked lane; break or walk round its barrier |
| Feng Mao, golden armor | Legionary | A flanker at either end of the line | Keep moving: it closes on a player standing still in front of the line |
| Serath, mostly grey | Diver | A flanker, held back | Keep moving: it dives on a spot where the player has stood still |
| Kwang, all grey | Champion | The leader, behind the shield line | Kill it first, to stop the orders and break the formation |
| Greystone, bear helm | Warlord | The dungeon boss, leading the last squad | A boss fight with its own squad around it |

**Squad sizes**, my judgement, to be tuned in the simulation:

| Squad | Leader | Shieldbearers | Archers | Gunners | Legionaries | Divers | Total |
|---|---|--:|--:|--:|--:|--:|--:|
| Patrol | none | 1 | 2 | 0 | 1 | 0 | 4 |
| Squad | Champion | 2 | 2 | 1 | 2 | 0 or 1 | 8 or 9 |
| The Warlord's guard | Warlord | 3 | 3 | 1 | 2 | 1 | 11 |

**A patrol has no leader.** It keeps its formation but calls no orders. It is the small group a floor's corridors
hold, and it teaches the formation before the orders arrive.

### The formation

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

The leader calls one order at a time, about every eight seconds (my judgement). **Every order is announced
before it acts:** the leader plays a clip and shouts, and each order that lands on the ground draws its marker
first. That is the design document's telegraph rule.

| Order | Who carries it out | What it does |
|---|---|---|
| Volley | Every Archer together | One circle is marked on the player's position. The arrows land in it after the marker's delay. This is the Archer's arrow rain. |
| Hold the line | Every Shieldbearer | The Shieldbearers close their helmets and plant. For a few seconds they cannot be stunned or moved, and they keep their place in the line. |
| Advance | The shield line | The line steps forward together and shoves whatever is in front of it back. **This would be the first enemy push in the game**, and the remaining question 3 asks. |
| Focus | Every ranged creature | They all target one of the player's minions, which the owner ruled are allies (2026-11-28). When the player has no minions, the leader does not call it. |

### When the leader dies

**The squad becomes individuals.** No more orders are called, the formation ends, and each creature fights as an
ordinary enemy of its kind. For the first two seconds, none of them attacks (my judgement). That pause is the
reward for killing the leader first, and the player can see it. **They do not run away.** In this genre, enemies
that run make the player chase them, and none of the action RPG sources above does it.

## Rarity per squad: the owner's idea, for the owner to rule

**Not ruled.** The owner, 2026-12-06, verbatim: "So if war is going to do squads, do you think instead of individual
enemies having different rarities we should apply it per squad? For instance, instead of a squad of like 10 enemies
with 1 random herald and an elite, the entire squad would be made of heralds or entirely of elites?"

**The coordinating session shaped it as follows, as its own judgement:**
- Rarity is rolled once per squad, and every member has it.
- Modifiers are rolled once per squad, and every member carries the same ones.
- The leader is one rarity rung above its squad.
- The squad gets smaller as its rarity rises. Placeholder sizes: Common 8 to 10, Elite 5 to 6, Herald 3 to 4.
- The simulation must price it, so that a Herald squad is harder than an ordinary group but not worth ten Heralds of
  danger and loot.

### What the genre shows

The coordinating session gave three precedents from memory. I checked them on pages a fetch tool could read on
2026-12-06. **Two were not confirmed, and one is contradicted.**

| Precedent as given | What the readable page says | Verdict |
|---|---|---|
| Path of Exile: a magic pack shares its rarity and modifiers, and a rare comes with magic minions | `poedb.tw/us/Monster`: magic monsters have "one monster affix" and "appear in smaller groups". Rares "spawn by themselves or with a group of normal monsters". | **Not confirmed.** The page does not say a magic pack's members share modifiers. It says a rare's group is normal monsters, not magic ones. The wiki pages that might say more refused the fetch tool. |
| Diablo II: a champion pack shares its affixes | `classic.battle.net/diablo2exp/monsters/bonus.shtml`: "Champions spawn in groups of 2-4". All but one are plain Champions; the last has an equal chance of being a Champion or one of four other kinds. A Unique "spawns with 3-6 minions", and in Nightmare and Hell the minions get part of some of its enchantments, e.g. "Minions gain +33-50% Cold Damage." | **Contradicted for champions.** A Diablo II champion group does not all share one kind. A Unique's minions get part of some of its bonuses, not all of them. |
| Diablo III: a champion pack shares its affixes | No readable page. The wiki pages for Diablo III refused the fetch tool. | **Not confirmed.** |

**So the research settles less than was hoped.** Groups that come in one rarity, smaller as the rarity rises, are
supported. Path of Exile's magic monsters "appear in smaller groups", and Diablo II's champions come in groups of 2 to
4. That every member shares the same modifiers is not confirmed by any page I could read. It is a judgement.

### How it changes the existing rules

- **Today each creature draws its own rarity.** The draw is Common 0.59, Elite 0.2, Legendary 0.15, Herald 0.06
  (the design document, "What actually spawns is drawn from its own weights", and `game/Data/EnemyRarities.csv`). A
  War squad would draw once.
- **The placeholder sizes skip Legendary.** The rungs are Common, Elite, Legendary, Herald, Boss and Cataclysm Boss.
  A Legendary squad needs a size; 4 to 5 would sit between Elite and Herald.
- **A Herald squad's leader would be on the Boss rung**, one above Herald. The design places Bosses and never rolls
  them: "a Boss is never rolled but placed, at the exit of a floor that has one". So either a Herald squad's leader
  stays at Herald, or the Boss rule gets an exception for it. I recommend the leader stays at Herald.
- **Today a creature carries one modifier per rung above Common.** A Herald carries three. Shared, a Herald squad of
  four with its leader is five creatures carrying the same three modifiers. **Some War modifiers do not suit a whole
  squad**:
  - 1 On 1 summons an arena around one creature and the player, and consumes the allies in it. Five creatures
    cannot each do that.
  - Commander and Drums of War buff nearby allies, so every member would buff every other.

  Phalanx, worth 10% damage reduction for every other enemy within 5 metres, is at its strongest in a formation.
  Whether to keep these out of a squad's draw is for the simulation and the owner.
- **The Dungeon Score does not change.** Its rarity weights are a port of the authoritative model, and the design
  says they stay untouched.

### What it does to loot per squad

**Today a creature's gear drops per kill** are Common 0.08, Elite 0.25, Legendary 0.5 and Herald 1.0 (the design
document's loot table). At today's draw weights one creature averages about 0.232 gear drops. A squad of 8 drawn one
creature at a time therefore averages about 1.86.

**Per squad**, with sizes of Common 9, Elite 6, Legendary 5 and Herald 4, drawn at the same weights, and before the
leader:

| Squad rarity | Chance | Creatures | Gear drops |
|---|--:|--:|--:|
| Common | 0.59 | 9 | 0.72 |
| Elite | 0.20 | 6 | 1.50 |
| Legendary | 0.15 | 5 | 2.50 |
| Herald | 0.06 | 4 | 4.00 |
| Average | | 7.5 | 1.34 |

The arithmetic is mine, from the design document's table. It shows two things:
- **Per squad rarity lowers the average loot**, from about 1.86 to about 1.34 gear drops for a squad. The leader,
  one rung higher, adds some back.
- **It spreads loot far more unevenly.** A Herald squad drops more than five times what a Common one does. Most
  squads a player meets are Common and drop less than today's groups.

Both are what the simulation would have to price before any size is chosen.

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
| Diver | Movement | Movement | `RMB_Rise`, `RMB_Hover_Loop`, `RMB_Dive`, `RMB_Land` | Rises, hovers over a marked spot where the player stood still, then dives onto it |
| Champion | Basic | Strike | `PrimaryAttack_A` to `_D`, with recoveries | A greatsword chain |
| Champion | Special | Deployable, then Movement | `Ability_Q_Throw`, then `Ability_Q_Catch` | Throws its sword into the ground and later appears at it, striking around it |
| Champion | orders | none | `Cast`, or a clip the editor shows fits | Calls the squad's orders |
| Warlord | Basic | Strike | `Attack_A` to `_D` | A sword chain |
| Warlord | Heavy | Strike | `RMB_Targeting`, `Attack_RMB` | A strike at a marked spot |
| Warlord | Special | SelfBuff | `Deflect_InPlace` | The deflect stance (above) |
| Warlord | Ultimate | Strike | `Ultimate_Entry`, `Ultimate_Part1`, `Ultimate_Part2` | Two blows, each marked, the second larger |
| Warlord | orders | none | `CardCast`, or a clip the editor shows fits | Calls its guard's orders |

**Not used:** Serath's `E_Ability_Wing_Flap`, a push (remaining question 3); Sparrow's `Q_Ability`; Kwang's
`Ability_R`; Greystone's `Ability_E`, `Ability_Q` and `Ability_R`; Terra's `E_ability`. The editor shows what each
looks like, and any of them could become a creature's second attack later.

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
| Murdock | "all black" | `A_Executioner`, `CS_Magma`, `CS_MatteBlack`, `Tier2/Corrupt`, `Tier2/Merc`, `Tier_1_5/Shogun`, `Tier_1_5/Wasteland` | `CS_MatteBlack`: its materials are `M_Price_Arms_Black`, `_Body_Black`, `_Legs_Black` and `_Weapons_Black` | Near certain |
| Feng Mao | "golden armor" | `Tier_1/FengMaoInnerFire`, `Tier_1/FengMaoWinter` (has a material `ML_Gold_Winter16`), `Tier_2/RoyalGuard` | `RoyalGuard`, with `FengMaoWinter` the other candidate | Guess |
| Kwang | "all grey" | `Tier1/Kwang_rosewood`, `Tier1/Kwang_SilverGhost`, `Tier1/Kwang_Sunrise`, `Tier2/Kwang_Manban`, `Tier2/Kwang_Manbun_Zombie` | `Kwang_SilverGhost`. The pack's meshes include one named `KwangAlbino`, and `SilverGhost` carries the texture `T_Kwang_Albino_Mask` | Guess, a strong one |
| Serath | "mostly grey" | `Tier1/Serath_Frost`, `Serath_Future`, `Serath_Gold`, `Serath_Val` | `Serath_Frost` or `Serath_Future` | Guess |
| Greystone | "bear helm" | `Dragonlord`, `Novaborn`, `Tough`, `WhiteTiger` | **No asset is named for a bear.** `WhiteTiger` has a helm mesh (`SM_Greystone_TigerHelm`); `Dragonlord` has fur (`MIC_Dragonlord_Fur`) | Guess, the weakest |
| Terra | "silver" | `GryphonKnight`, `MountainForge` | Either | Guess |
| Sparrow | "black cloak" | `AutumnFire`, `FelineQueen`, `Monarch`, `Raven`, `Rogue`, `Tough`, `ZechinHuntress` | `Rogue`, which has a material `M_Sparrow_Rogue_Cloak`; `Raven` is the other candidate | Likely |

## Questions remaining for the owner

1. **The skins.** Look at each guess above in the editor, and confirm or correct it. Greystone's "bear helm" matches
   no file name.
2. **The Diver in the air.** Can the player hit it while it hovers, or only once it lands?
3. **Pushes.** Two things here would push the player: Serath's wing flap, and the shield line's Advance order. The
   design says enemy pushes are coming, and the player's immunity clauses are already written for them. Should War
   bring the first ones?
4. **Rarity per squad.** Take the shape in "Rarity per squad", or keep each creature's own draw? If taken:
   - Does a Herald squad's leader stay at Herald?
   - Are 1 On 1, Commander and Drums of War kept out of a squad's draw?

## What this does not decide

- **Numbers.** Health, damage, attack intervals, the order timings and the squad sizes wait for the simulation's War
  archetypes.
- **War's Cataclysm boss.** The owner chose to pick a creature later. The Warlord here is a dungeon's boss.
- **The stand-ins.** When War has its own creatures, the Demonic stand-ins and the tint rule written for them stop
  applying to War. So does the case of the Succubus's Dominion granting Commander in a War dungeon (the design
  document, the innate-ability rule).
- **Mixed dungeons.** The owner's 2026-12-06 ruling that a dungeon holds the creatures of every active Cataclysm is
  not built. How a squad is counted in a dungeon's half-and-rest split of creatures is open until it is.
