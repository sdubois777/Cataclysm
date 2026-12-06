# Proposal: War's creatures, cast from seven Paragon heroes

**Status: a proposal for the project owner, written 2026-12-06. Nothing is built, and
`docs/Cataclysm_GDD_v2.md` is not changed by this file.** It was written without the editor, from the packs'
folder and file names in the main checkout. **No clip length, triangle count or skin colour in it was measured;**
the editor reads all three, and the section "What only the editor can settle" lists them.

## What the owner asked for

The project owner, 2026-12-04, verbatim:

- "for the war enemies I think we should use Murdock - all black skin, feng mao - golden armor skin, Kwang - all
  grey skin, Serath - mostly grey skin, Greystone - bear helm skin, Terra - silver skin, and Sparrow - black cloak
  skin. They fit War pretty nicely I think."

And on 2026-12-06: "I'll add them to the project so we can start on setting up the war enemies".

The seven packs are in the main checkout at `game/Content/Paragon<Hero>/`. Like every Paragon pack they are
gitignored, so no worktree has them.

## What War has today

- **War has no creatures of its own.** The game design document, under the Cataclysm selection rule: "War still
  has no creatures of its own: a War dungeon is filled with the Demonic creatures, dealing War damage."
- **War's enemy modifiers** (`game/Data/EnemyModifiers.csv`, War column) are Commander, Battle Cry, Armored
  Juggernaut, Drums of War, Shield Wall, Artillery Barrage, Battle Scarred, 1 On 1 and Phalanx.
- **The innate-ability rule binds the new creatures.** The design document says "An innate ability must not
  duplicate a modifier its own Cataclysm can roll". So no War creature may have one of those nine as an innate
  ability. Three of the attacks below come close to one of them, and the section "Questions for the owner" asks
  about those three.
- **The design does not give War's creatures roles, attacks or innate abilities anywhere.** I searched the game
  design document, `docs/DECISIONS.md`, `game/docs/enemy-source-assets.md` and the proposals for each hero's name
  and for "War creature". The only hits are the stand-in rule above and the tint rule for stand-ins.
- **War's quest dungeons are Sieges**, and War's player classes are the Bulwark, the Berserker and the Saboteur.
  Neither fact settles a creature's role, but both say what the Cataclysm is about: an army in the field.

## The recommendation: one hero to each of the seven slots the Demonic roster already has

The Demonic roster is seven roles: swarm melee, ranged caster, charger, armored slow melee, slow ranged, mini-boss
and boss (`sim/cataclysm_sim/enemy_stats.py`, `ARCHETYPES`). **I recommend War fill the same seven roles, one hero
each.** That way every number the simulation and the game already tune for a role carries over, and only the look and
the attacks are new. Death took the other route and has creatures of its own kind, the Lich and the Wraith. The
roles are an army's: rank and file, archers, cavalry, heavy infantry, artillery, a champion and a warlord.

**This mapping is my judgement, not something the design or the genre decides.** The fit of each hero to a slot is
read from what its pack's clips are called. No clip has been watched.

| Slot (Demonic creature) | War hero | Proposed name | Why this hero |
|---|---|---|---|
| Swarm melee (Imp) | Feng Mao, golden armor | Legionary | Fast sword combos (`Melee_A/B/C` in fast and medium variants) and a dash attack |
| Ranged caster (Succubus) | Sparrow, black cloak | Archer | A bow, with fast, medium and slow shots and a drawn shot |
| Charger (Hellhound) | Serath, mostly grey | Diver | Wings: rises, hovers and dives onto the ground (`RMB_Rise`, `RMB_Dive`, `RMB_Land`) |
| Armored slow melee (Brute) | Terra, silver | Shieldbearer | Shield and axe, slow swings with recoveries, a helmet that closes |
| Slow ranged (Corrupted Sentinel) | Murdock, all black | Gunner | A shotgun and a long-range shot (`TheEleven`), and a trap |
| Mini-boss (Abyssal Warden) | Kwang, all grey | Champion | A thrown sword he can follow (`Ability_Q_Throw`, `Ability_Q_Catch`) |
| Boss (Gatekeeper) | Greystone, bear helm | Warlord | The largest set: four attack chains and an ultimate in two parts (`Ultimate_Part1`, `Ultimate_Part2`) |

**The Gatekeeper slot is a dungeon's boss, not War's Cataclysm boss.** The Psyker is the Demonic Cataclysm's boss,
in its own arena. Who War's Cataclysm boss is stays open, and question 7 asks.

## Each hero's skin

The owner described each skin by what it looks like, not by name. **Only one of the seven is certain from the file
names.** The rest are my best reading, and the editor settles them by eye.

| Hero | Owner's words | Skin folders in the pack | Match | How sure |
|---|---|---|---|---|
| Murdock | "all black" | `A_Executioner`, `CS_Magma`, `CS_MatteBlack`, `Tier2/Corrupt`, `Tier2/Merc`, `Tier_1_5/Shogun`, `Tier_1_5/Wasteland` | `CS_MatteBlack`: its materials are `M_Price_Arms_Black`, `_Body_Black`, `_Legs_Black` and `_Weapons_Black` | Near certain |
| Feng Mao | "golden armor" | `Tier_1/FengMaoInnerFire`, `Tier_1/FengMaoWinter` (has a material `ML_Gold_Winter16`), `Tier_2/RoyalGuard` | `RoyalGuard`, with `FengMaoWinter` the other candidate | Guess |
| Kwang | "all grey" | `Tier1/Kwang_rosewood`, `Tier1/Kwang_SilverGhost`, `Tier1/Kwang_Sunrise`, `Tier2/Kwang_Manban`, `Tier2/Kwang_Manbun_Zombie` | `Kwang_SilverGhost`. The pack's meshes include one named `KwangAlbino`, and `SilverGhost` carries the texture `T_Kwang_Albino_Mask` | Guess, a strong one |
| Serath | "mostly grey" | `Tier1/Serath_Frost`, `Serath_Future`, `Serath_Gold`, `Serath_Val` | `Serath_Frost` or `Serath_Future` | Guess |
| Greystone | "bear helm" | `Dragonlord`, `Novaborn`, `Tough`, `WhiteTiger` | **No asset is named for a bear.** `WhiteTiger` has a helm mesh (`SM_Greystone_TigerHelm`); `Dragonlord` has fur (`MIC_Dragonlord_Fur`) | Guess, the weakest |
| Terra | "silver" | `GryphonKnight`, `MountainForge` | Either | Guess |
| Sparrow | "black cloak" | `AutumnFire`, `FelineQueen`, `Monarch`, `Raven`, `Rogue`, `Tough`, `ZechinHuntress` | `Rogue`, which has a material `M_Sparrow_Rogue_Cloak`; `Raven` is the other candidate | Likely |

## Each hero's attacks, mapped to its clips

An enemy ability is written as a player skill is: a `Shape` and its parameters, and a slot (the design document,
"Vertical Slice Enemy Behaviour"). Every enemy has exactly one Basic ability, paced by its archetype's attack
interval. **Each hero below has one Basic and at most two others**, which matches the Demonic creatures it stands
beside. **Every attack deals War damage.** Every clip named is in the pack, and **none was measured: lengths, and
where in a clip the blow lands, need the editor.** Paragon clips carry no damage notifies, so the moment each blow
lands has to be measured as it was for the Demonic creatures.

**Each hero's ordinary clips are there too.** Every pack has an idle, a jog, hit reactions and a death. Murdock,
Feng Mao and Sparrow have a forward and a backward death; Kwang has one backward; Serath has one forward; Greystone
and Terra have one each, named `Death`. All seven have knockback or stun clips.

### The Legionary (Feng Mao) — swarm melee

| Slot | Shape | Clips | What it does |
|---|---|---|---|
| Basic | Strike | `Melee_A`, `Melee_B`, `Melee_C`, fast variants | A quick sword cut, the Imp's pace |
| Movement | Movement | `Dash_Attack` | A short lunge that ends in a cut, to close on a player who backs away |

No innate ability. A swarm creature is read in numbers, not in tricks. Unused here: `Ultimate`, `SlowAbility`,
`Shield`, `Attack_Air`.

### The Archer (Sparrow) — ranged caster

| Slot | Shape | Clips | What it does |
|---|---|---|---|
| Basic | Projectile | `Primary_Fire_Fast` | An arrow, about the Succubus's bolt every second |
| Heavy | Projectile | `RMB_Drawback`, `RMB_Loop`, `RMB_Fire` | A drawn shot that pierces, with its lane marked while the bow is drawn |

**Not proposed:** a rain of arrows from `R_Ability_*_Fire`. It would be Artillery Barrage under another name, and
War can roll that as a modifier (question 4). Unused: `Q_Ability`.

### The Diver (Serath) — charger

| Slot | Shape | Clips | What it does |
|---|---|---|---|
| Basic | Strike | `Primary_Attack_A`, `_B`, fast and medium | A blade cut |
| Movement | Movement | `RMB_Rise`, `RMB_Hover_Loop`, `RMB_Dive`, `RMB_Land` | Rises, hovers over a spot the ground marks, then dives onto it and strikes where it lands |

The dive is the Diver's signature, as the fire trail is the Hellhound's. The marker gives the player the time to step
out. **A creature in the air can be out of reach of melee**, so question 6 asks whether it can be hit while it hovers.
Unused: `E_Ability_Wing_Flap`, a push (question 5), `R_Ability_*`, `Q_Ability_*`.

### The Shieldbearer (Terra) — armored slow melee

| Slot | Shape | Clips | What it does |
|---|---|---|---|
| Basic | Strike | `Primary_Melee_A` to `_D`, slow, each with its recovery | A slow axe swing |
| Heavy | Strike | `Q_swing_B` | A wide swing, marked on the ground before it lands |

The Brute it stands beside has a stomp that stuns. `E_ability` and the `RMB_*` set (`RMB_intro`, `RMB_melee`,
`RMB_HitReact`, `RMB_helmet_closing`) may give the Shieldbearer something of its own. They are left out until
someone watches them in the editor (question 3).

### The Gunner (Murdock) — slow ranged

| Slot | Shape | Clips | What it does |
|---|---|---|---|
| Basic | Projectile | `SpreadShot`, or `Fire_Fast` | A shotgun spread: several pellets in a cone. It walks toward the player and plants to fire, as the Corrupted Sentinel does |
| Heavy | Projectile | `TheEleven`, `TheEleven_Loop`, `Eleven_Recovery` | A long shot down a lane marked for the whole wind-up |
| Special | Deployable | `TazerTrap` | Throws a trap that stuns a player who steps on it |

**Where sight would matter.** The long shot reaches across a room. Issue
[#3188](https://github.com/sdubois777/Cataclysm/issues/3188), sight-based aggro, is approved and not built. Under
it the Gunner would hold fire without a line to the player. **Nothing here depends on it:** without it the Gunner
fires as the Sentinel does today. Unused: `Shield`, `Shield_Loop` (question 4).

### The Champion (Kwang) — mini-boss

| Slot | Shape | Clips | What it does |
|---|---|---|---|
| Basic | Strike | `PrimaryAttack_A` to `_D`, with recoveries | A greatsword chain |
| Special | Deployable | `Ability_Q_Targeting`, `Ability_Q_Throw` | Throws its sword, which sticks in the ground where it lands |
| Movement | Movement | `Ability_Q_Catch` | Appears at its thrown sword and strikes around it |

The throw and the catch are one idea: the sword in the ground marks where the Champion will be next, which gives
the player a place to stand away from. Unused: `Ability_R`, `Ability_R_Intro`, `Ability_RMB`.

### The Warlord (Greystone) — boss

| Slot | Shape | Clips | What it does |
|---|---|---|---|
| Basic | Strike | `Attack_A` to `_D`, fast, medium and slow, and `Attack_PrimaryA` to `C` | A sword chain |
| Heavy | Strike | `RMB_Targeting`, `Attack_RMB` | A strike at a marked spot |
| Ultimate | Strike | `Ultimate_Entry`, `Ultimate_Part1`, `Ultimate_Part2` | Two blows, each marked, the second larger |

The Gatekeeper's design is phases, and `Ability_E`, `Ability_Q` and `Ability_R` give the Warlord more than one
phase needs. **Which of those to use is left until someone watches them**, as for the Shieldbearer. Unused:
`Deflect_InPlace` (question 4), `CardCast`.

## What only the editor can settle

1. **Each skin but Murdock's**, by looking at it.
2. **Every clip's length and the moment each blow lands.** Paragon clips carry no damage notifies.
3. **Each mesh's triangle and bone counts.** The other Paragon heroes measured run 52,174 to 92,562 triangles; the
   Imp's minion mesh is 9,786 (`game/docs/enemy-source-assets.md`).
4. **What `E_ability` (Terra), `Q_Ability` (Sparrow) and the `Ability_E/Q/R` clips (Greystone) look like.**
5. **Whether a skin is a material swap on the base mesh or a mesh of its own.** Murdock's black skin is a mesh,
   `Murdock_SF`; Kwang's pack has three meshes that are skins.

## Questions for the owner

1. **The seven roles.** Take the seven Demonic roles, one hero each, as in the table above? The other route is roles
   of War's own, like Death's Lich and Wraith. That route needs new archetypes in the simulation.
2. **A swarm of heroes.** The Legionary stands in the Imp's slot, and Imps come in packs. A Paragon hero has five to
   nine times the triangles of the Imp's mesh. Smaller packs of Legionaries, or the full count with whatever cost the
   editor measures?
3. **The skins.** Confirm or correct each guess in the skin table once you have looked in the editor. Greystone's
   "bear helm" matches no file name.
4. **Three attacks are close to War's modifiers.** By the innate-ability rule, no War creature may have Artillery
   Barrage, Shield Wall or Armored Juggernaut built in. Sparrow's arrow rain is close to Artillery Barrage. Murdock's
   shield and Greystone's `Deflect_InPlace` are close to Shield Wall. Terra's closed helmet is close to Armored
   Juggernaut. **I recommend leaving all four out**, as the tables above do. Do you want any of them in, with an
   effect that differs from the modifier?
5. **Serath's wing flap pushes.** `E_Ability_Wing_Flap` reads as a push. The design says enemy displacement is
   coming and the player's immunity clauses are written for it. Use the flap as War's first push, or leave it out?
6. **The Diver in the air.** Can the player hit it while it hovers, or only when it lands? The Psyker's rise has the
   player bring it down by breaking its Conduits; nothing like that is proposed for the Diver.
7. **War's Cataclysm boss.** Is it one of these seven, the way the Psyker is a pack beside the Demonic roster, or a
   creature still to choose? This proposal makes Greystone a dungeon's boss only.
8. **Cloth.** Terra's pack has `Terra_Cloth_Collisions` and Sparrow's has `Sparrow_Dynamics`. No enemy simulates
   cloth today. I recommend keeping it off for these too, the same rule.

## What this does not decide

- **Numbers.** Health, damage, attack intervals and speeds are each slot's archetype's until the creatures are built
  and tuned, which is the point of reusing the slots.
- **The stand-ins.** When War has its own creatures, the Demonic stand-ins and the tint rule written for them stop
  applying to War. The Succubus's Dominion granting Commander in a War dungeon (the design document, the
  innate-ability rule) stops arising there.
- **Mixed dungeons.** The owner's 2026-12-06 ruling that a dungeon holds the creatures of every active Cataclysm is
  not built. When it is, these seven are War's share.
