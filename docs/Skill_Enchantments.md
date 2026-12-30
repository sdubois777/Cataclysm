# Skill-specific enchantments: the design pool for Demonic, War and Death

**What this is.** The pool of skill-specific enchantments for every built Demonic, War and Death weapon skill: 1,096
proposals for 168 skills, 5 to 10 each. The GitHub issues that build it are listed at the end, under "The stories" (the
groundwork is #3098). **It is a design pool, not a list of what ships.** Rows are built in slices and
pruned by play, and not every row will be built. A row enters the design workbook (`docs/All_Things_Cataclysm.xlsx`)
and `game/Data/` only when it is built. How a skill-specific enchantment rolls is in `docs/Cataclysm_GDD_v2.md`,
section "How Enchantments Roll"; the decision that adopted this pool is in `docs/DECISIONS.md`.

**Where it came from.** Drafted on 2026-12-03 for the owner's request of that day, from a reading of the code at
`origin/development` commit `f0bc369d3`; every file and line cited below is from that commit and may have moved since.
After reading the first draft the owner asked that the proposals which read alike be "more... unique based on whatever
skill is being used", and named the kind they value: "shield bash basically turning into shield throw". So the
proposals that would have read as well on most other skills (231 of them) were rewritten from what their own skill
does, with a preference for changing how the skill is delivered, and none was deleted.

The owner's request of 2026-12-03, verbatim: "go through all of the current skills and proposes skill specific enchantments for the
ones we have built. They should be interesting effects that change the behavior of the skill. For instance something
like your ballistas fire x-y additional projectiles in a fan or x ability ricochets or creates fissures or chains or
is homing or explodes at the end or whatever. We're looking for fun effects that players will want to chase. Don't
have it implement anything, just propose 5-10 new enchantments per skill for demonic/war/death."

**The Void was added on 2026-12-23**, in a section of its own after Death: 59 lines the owner had approved, for 41 skills
and one aura. The counts below and the title are of the first three classes only.

## Summary

| | Demonic | War | Death | All three |
|---|---:|---:|---:|---:|
| Skills covered | 56 | 61 | 51 | 168 |
| Proposals | 353 | 397 | 346 | 1096 |
| EXISTS (data rows only) | 18 | 46 | 19 | 83 |
| PARTIAL (mechanism exists, needs a read site) | 273 | 255 | 220 | 748 |
| NEW (engine work) | 62 | 96 | 107 | 265 |
| Size S | 120 | 191 | 170 | 481 |
| Size M | 224 | 195 | 166 | 585 |
| Size L | 9 | 11 | 10 | 30 |
| Weight 1 (rarest) | 43 | 56 | 52 | 151 |
| Weight 2 | 136 | 152 | 133 | 421 |
| Weight 3 | 146 | 161 | 138 | 445 |
| Weight 4 (commonest) | 28 | 28 | 23 | 79 |
| Source column names a pattern (another game's, or an existing row of this game) | 94 | 147 | 104 | 345 |
| Source column says Original (a judgement) | 259 | 250 | 242 | 751 |
| Flagged against a passive keystone or capstone | 45 | 119 | 109 | 273 |

- **Skills left out: none.** All 168 rows of `game/Data/WeaponSkills.csv` whose name begins `Demonic_`, `War_` or
  `Death_` have a shape, every shape parameter they state is parsed (held by
  `tools/tests/test_the_cpp_reads_every_shape_parameter.py`), and each drafting batch found the code that acts on each
  skill's signature behaviour and cited it under the skill's "Built:" line. The War skills became complete with slice
  WS4d (#3044, "every War row has a shape"); the Death weapon skills merged in #2940.
- **Caveats on "built"**, none of which removes a skill:
  - **War is built and drawn, and War weapons are met in play.** War is one of the Cataclysms a run can face:
    `UCataclysmRoster::Built()` has listed War since #3138 (2026-12-03), and War dungeons have War's own creatures since
    2026-12-12. War weapons drop and can be chosen when a character is made. The owner, 2026-12-04: "I see war
    weapons all the time btw. I can also select a war weapons when I create a character". **Until 2026-12-04 this caveat
    said that War was out of the draw and that a player does not meet War weapons in play; both were wrong.**
  - **Issue #3043** lists War behaviours that only a keypress in the packaged game can check (Fortify, Iron Skin,
    Fortress, Braced Guard, Unchained Fury, Skull Splitter, Vanishing Trap, Death by a Thousand Cuts, Worldbreaker,
    Shield Wall, Smoke Bomb, Whirlwind of Steel). Those skills are marked "yes, with caveat".
  - **Issue #3019**: the owner reported on 2026-12-02 that Wand and Death skills are too weak to be fun. Proposals for
    those skills add behaviour, but they are not a fix for that report.
  - Seven skills were found to do less than, or something different from, what their description says. They are
    listed under "Side findings" below; none was left out for it.
- **Counts were taken from the tables in this file by a script**, not from the drafting batches' own summaries. **They are
  of the proposals as drafted.** One was added later and is in none of the counts: WAR-XB-H-8 (Armor Piercing Bolt), on
  2026-12-21.

## Read this first: how these roll, and what is still open

**1. Which items roll them, and how often.** Ruled by the owner:

- **On weapons and rings, and on nothing else.** "skill specific enchantments on weapons and rings. That should provide
  enough slots for a real build." (2026-12-03.)
- **A weapon favours its own skills** (#2882, 2026-11-24): a weapon that drops favours the skill-specific enchantments
  of its own weapon type and of the damage types it carries ("if a demonic whip drops, it will only roll skill
  enchantments for demonic whip skills").
- **A ring favours the skills of the weapons you hold when it drops.** The owner chose the option "Your equipped
  weapon", which read: "A ring that drops rolls enchantments for the skills of the weapon type and damage type you are
  holding when it drops. Rings then feed the build you are playing." With two weapons: "both weapons count". With
  none: "no weapon held means no skill bias". (All 2026-12-03.)
- **The generic enchantments still roll on both.** "rings and weapons should still be able to roll the more generic
  enchantments, they should just have a higher chance to roll enchantments based on your available skills"
  (2026-12-03), which extends #2882's "This isn't going to block other enchantments, but they should be weighted more
  on weapons" to rings.

`docs/Cataclysm_GDD_v2.md`, section "How Enchantments Roll", states this rule and points here. It used to open
"Enchantments are tag-based rather than skill-specific"; that sentence was rewritten when this pool was adopted.

**Answered by the owner on 2026-12-03:**

- **An aura's rows are favoured by a weapon of the aura's damage type.** "aura enchantment favored by a weapon of it's
  damage type". The aura rows are DEM-ALL, WAR-ALL and DTH-ALL; an aura belongs to a damage type and to no weapon type.
- **A ring can roll a skill-specific enchantment for a skill the player does not hold, at a lower than normal
  chance.** "A ring can, but it should be a lower than normal chance. To inspire the player making a new build".

**Answered by the owner on 2026-12-04:**

- **A ring favours the auras of the held weapons' damage types.** Asked whether a ring favours aura rows, the owner
  answered "Yes they should". An aura row is favoured on a ring by any held weapon of the aura's damage type, whatever
  its weapon type.

**Settled when the roll was built (#2882, 2026-12-04).** The rule is in `docs/Cataclysm_GDD_v2.md`, "How Enchantments
Roll", and the reasons and research in `docs/DECISIONS.md`. In short: the band is drawn as before; inside it, a generic
row weighs 1, a skill or aura row the item favours weighs 4, and any other skill or aura row weighs 1/32 on a ring and
nothing on a weapon. **Four parts are judgements, not the owner's rulings: the first three the coordinating session's, the last the
building session's. The two numbers are to be tuned in play.**

- **The two numbers, 4 and 1/32.** No shipped game publishes a figure for this. The often-quoted 85/15 split for
  Diablo III's "smart loot" (85% of drops for your class) is a community figure with no Blizzard source.
- **A ring with no weapon held** draws every skill and aura row at 1/32, and none at 4. The owner's "no weapon held means
  no skill bias" removes the favour, and a ring still rolls a skill it does not serve at the lower chance.
- **The forge's imprint follows the drop's rule**, reading the weapons the crafter holds.

- **A damage type added after the roll does not count toward that weapon's own enchantments.** The enchantment "This
  weapon has 2-4 damage types" adds its types after the weapon's enchantments are drawn, so they are drawn from the
  types the weapon dropped with. That is how the code ran before the roll changed, and it was kept.

**2. The pool size.** This document holds 1,096 rows; the positive pool today has 382
(`game/Data/EnchantmentsPositive.csv`). A weapon type and damage type has 30 to 36 rows here, so a weapon favours only
those, and a ring the rows of the one or two weapons held.

**3. Bull Rush keeps the stun rule.** The owner declined a row that let Bull Rush be used while stunned: "And no to
bull rush being usable while stunned I think? unless there's enough reason to let it" (2026-12-03). The rule of issue
#1627, that a stunned character uses no skill, holds; WAR-FST-M-4 is a different Bull Rush proposal. The one other row
that let a skill be used while stunned, Ashwalk's DEM-DAG-M-6, was replaced in the same way: that is the coordinating
session's judgement applying the owner's ruling, not a ruling of its own.

**4. An enchantment that lays an ailment gives a chance to lay it.** Ruled by the owner on 2026-12-03: "a lot of those
skill enchantments say something about dots but the wording needs to fall in line with the way the game is right now.
So anything that says something like "applies bleed" should be "has 100% bleed chance". This way the players own bleed
chance counts towards it as well and it scales appropriately with the magnitude and such". So a row says "has 100% bleed
chance", "with 100% bleed chance" or "rolls 100% bleed chance on", never "applies bleed" or "sets alight".

How the game treats a chance, read from the code at `5679a835b`:

- **Six ailments deal damage, and each has a chance stat:** Bleed, Burn, Poison, Disease, Necrosis and Void Splinter
  (`bleed_chance`, `burn_chance` and so on; the list is `EveryKind` in `CataclysmAilments.cpp:89-139`). The stat is
  asked for with the skill's own tags (`UCataclysmAilments::ChancesFor`, lines 234-295), so a row requiring one skill's
  three tags adds to the player's chance for that skill only, and the player's own chance from gear and passives is
  added to it. The passive `Shadow_basic_c_b2` already gives `bleed_chance` to one slot's skills this way.
- **Above 100%, the rest becomes strength.** The chance is capped at 100 and the magnitude is the total divided by 100
  (`UCataclysmAilments::Application`, lines 209-214): 200% applies the ailment for certain at twice its strength. A row
  that used to say "bleeds at triple strength" says "+300% bleed chance" (three rows).
- **A chance is rolled only on a landed blow** (`UCataclysmAilments::RollOnLandedBlow`, lines 437-446), and a bleed
  only on a blow that reached health. Three kinds of row lay an ailment by some other route, and their wording cannot
  yet be met by data alone; each is marked in its Status cell:
  - **Ground** (a pool, a trail, a ring, a ridge): a ground zone's sweep is damage over time and carries no chance
    (`CataclysmGroundZone.cpp:465`), and the ailment a zone lays lands at magnitude 1 (line 556). 21 rows.
  - **No blow** (on casting, on a swap, on an enemy that strikes you, in a radius around something): 23 rows.
  - **A minion's or an enemy's blow**: a minion's blow carries none of the player's chances (`CataclysmMinion.cpp:272-278`,
    #899), so the chance in these rows is the minion's own, and the player's does not count. 4 minion rows and 1 row on a
    maddened enemy's blows.
  The groundwork story proposes one general step for ground and one for no blow, rather than one per row. Nine rows that
  were EXISTS because the ground or minion already laid the ailment are PARTIAL for this reason.
  **Since #3098 (2026-12-05) both general steps exist**, so the ground and no-blow rows can be met by data; the minion
  rows cannot yet. A zone a skill leaves carries the skill's chances and rolls them on each enemy its sweep damages, and
  the pool action `roll_skill_ailments` rolls the event skill's chances, plus the player's and the row's own, on the
  event's target or within a radius. With no blow a bleed lands only on a target with no energy shield left. The Status
  cells above and below were written before it and are not changed here; each row is re-read when its slice is built.
  The decision is in `docs/DECISIONS.md`, entry of 2026-12-05 "An enchantment can change a skill's shape parameters".
- **The ailments that deal no damage** (Madness, Cripple, Weaken, Shred, Stun) are chances in the code too, so a row that
  lays one with no figure of its own is worded the same way (10 rows). A row that states its own strength or duration
  ("stunned for 2 seconds", "Crippled by 40% for 3 seconds") keeps it, because a chance cannot state one: a stun at
  100% lasts the stun row's 0.75 seconds. 18 rows are kept for that reason.
- A row's own duration for a damage-over-time ailment ("burns it for 4 seconds") was dropped with the rewording: the
  ailment's own row sets its duration, and magnitude scales it. Two rows keep a damage figure of their own, because
  they are not the ailment: WAR-GAX-H-7 deals 10% of the enemy's armour each second, and DEM-GAX-P-1 burns you as the
  price of its effect.
- **Minions have their own ailment chance: the owner's direction, not a final ruling.** "Minions should have their own
  ailment stats and affixes probably?" (2026-12-03; the "probably" is why it is recorded as a direction). So the 4 rows
  where a minion lays the ailment count the row's chance plus the minion's own, and not the player's. That matches the
  design document's minion rule, "Everything else is blocked unless a modifier says "minion"", whose list includes
  "chance to apply an ailment", and issue #899.
  **No minion ailment-chance stat exists today**: no `minion_*` stat in `game/Source` or `game/Data` names an ailment
  (searched 2026-12-03). The nearest thing is an event action: the Necromancer passives Cold Hands and Grave Cold give
  `apply_status` with Necrosis on the `minion_hit` event, a chance per minion hit, in `game/Data/PassiveEffects.csv`.
  That applies the status directly; it adds to no chance stat. The minion stats and their affixes have to be designed;
  #3098 lists it as a separate item.

**5. The reserve list: approved rows that need code first.** Each was approved for a data-only batch, then found to need a
change in the game or the generator. Each row's status cell says what is missing. A row leaves the list when its code is
built: Flaying Lash's second crack (WAR-WHP-H-4) left it on 2026-12-10, with `echo_hit_later`, and Rending Strike's line
thrust (WAR-SW-H-1), on it from 2026-12-09 though not listed here until 2026-12-11, left it on 2026-12-11, with
`strike_line_metres`. Pale Vault's fissure (DTH-SPR-M-5) was ruled to need code on 2026-12-05, was added here on
2026-12-11, and left it on 2026-12-19, with `movement_fissure_metres`.

| Row | Skill | What is missing |
|---|---|---|
| DEM-DAG-P-4 | Slipstream | A support-use window per skill: `seconds_after_support_skill` reads one time stamp that every support skill sets |

## How a skill-specific enchantment would be built (what the status column means)

Found by reading the code at `f0bc369d3`; the main facts were checked by hand, not only by the drafting batches.

- **One skill can be targeted today, without engine work.** An enchantment effect row reaches a skill when the skill
  carries every tag in the row's RequiredTags (`UCataclysmStatPipeline::ModifierApplies`,
  `CataclysmStatPipeline.cpp:2666-2706`). Every named skill carries exactly one weapon tag (`Item.Weapon.*`), one
  element tag (`Element.*`) and one slot tag (`Slot.*`), and no two skills share the combination. Checked across all
  198 named rows of `WeaponSkills.csv` (the 8 auras carry element plus `Slot.Aura`, one aura per element). Siege Bolt,
  for example, is `Item.Weapon.2HCrossbow, Element.War, Slot.Heavy`. The generator should accept these tags in a
  RequiredTags cell: the check on that cell found in the enchantment validator is that each tag is declared
  (`tools/generate_datatables.py` lines 18807-18810), and they are declared because every skill row uses them. No
  generation was run to prove it. **No test guards that the combination stays unique**; one
  should be added with the first skill-specific row. **Since #3098 one does:**
  `tools/tests/test_weapon_skill_tags_name_one_skill.py`, naming both rows when two share the three tags.
- **An enchantment cannot change a skill's ShapeParams.** The parameters are parsed once from the row and copied onto
  the ability (`UCataclysmWeaponSkills::StampOnto`, `CataclysmWeaponSkills.cpp:79-108`). An enchantment changes a skill
  only through a named stat that the skill's code asks for with the skill's tags (for example `projectile_count`,
  `projectile_bounces`, `strike_arc_at_least_degrees`), or through an event action (`kill`, `hit_dealt`,
  `critical_strike`, `skill_use`, `skill_end`, each raised with the skill's tags).
- **Status words:**
  - **EXISTS**: data rows only. A new row in the Enchantment Effects sheet of the design workbook
    (`docs/All_Things_Cataclysm.xlsx`), scoped by the skill's three tags, using a stat or action the code already reads
    with the skill's tags. **"Exists" means the parts exist and each is used by some row today; several proposals
    combine an action and an event that no shipped row combines, so each still needs a test when built.**
  - **PARTIAL**: the behaviour exists in code (a ShapeParams key on this or another skill, or code an enemy or minion
    uses), but no stat lets an enchantment reach it. The usual work is one read site that adds a stat to the key, in the
    pattern of `UCataclysmProjectileSkill::BouncesWithRows` (`CataclysmSkillTemplates.cpp:1428`).
  - **NEW**: nothing in the code does it (for example forking, homing, a wider or narrower fan, orbiting).
  - **The three words above are what the row was when it was proposed**, and each cell starts with one. What has been
    built since is added after it, as "<word> when proposed. ...":
    - **BUILT**: the row is written in the design workbook, so an item can roll it. What follows the word says when:
      "BUILT <date> as `<stat>`", the date being the day the script that writes it landed, or, in cells written before
      2026-12-11, the batch or slice that wrote it ("BUILT in batch 2 of skill enchantments"). A cell says BUILT exactly
      when a script in
      `tools/tests/enchantment_scripts_in_order.py` writes the row
      (`tools/tests/test_built_enchantments_match_their_pool_lines.py` checks both directions).
    - **CODE BUILT <date> as `<stat>`; its workbook row waits**: the stat or behaviour is in the game, and no workbook
      row gives it yet, so no item can roll it. When the row is written the cell becomes BUILT. Ruled by the
      coordinating session on 2026-12-11; see `docs/DECISIONS.md`.
    - **NOT BUILT**: a batch left the row out, with the reason after it.
  - **Size**: S is data rows or one read site; M is a new key or stat plus behaviour assembled from existing parts, or
    several read sites; L is a new system, actor type, or targeting or movement logic.
- **Recommendation on engine work: build one general "enchantment adds to a shape parameter" step before building
  PARTIAL proposals one by one.** Most PARTIAL proposals ask for the same thing: let a scoped stat add to one
  ShapeParams key (Pierce, Returns, Bounces on a piercing shot, OnDeath target counts, a rack's Count, GroundDuration,
  Knockback, SpreadCurses, Duration and so on). One overlay merged into the copied parameters when a skill is granted
  or its equipment changes would turn most PARTIAL rows into data rows. The catalogue could not confirm when the copied
  parameters are refreshed after an equipment change, which that step would have to settle first.
  **That step is built (#3098, 2026-12-05), as a rebuild at each use rather than an overlay at the grant**, because
  spending a passive re-grants nothing. 44 stats named `shape_<key>` or `shape_<key>_<word>` reach twelve keys:
  `Interval`, `Duration`, `ChargeTime`, `Count`, `MaxTargets`, `Returns`, `ForcedMovement` (Pull, Drag, Launch,
  Knockdown, Pin), `Immune`, `OnDeath` (Burst, Leap, Release, Rise, SpreadDebuff; no row gives Gore, see DECISIONS), `ScalingSource` (13 sources),
  `Mode` (Blink, Charge, Flicker, Leap, Recall) and `Terrain` (Fissure, Pit, Thicket, Wall). A PARTIAL row whose work is
  one of those keys on a skill whose shape acts on it is now data rows, in the slice that builds it. Not reached: a
  figure the skill does not state above 0 (a row cannot give a skill a duration or charge time it lacks), a
  projectile's `Count` on a single throw (that is `projectile_count`), and the keys outside the twelve (`GroundDuration`,
  `Knockback`, `SpreadCurses` and the rest; a radius still grows only through the area-of-effect stat). `Pierce` and `Bounces` already had their stats. List
  keys gain every word given; `Mode` and `Terrain` hold one, and a data test allows at most one row reaching a skill to
  set each. **The Status cells are not changed here.** Which keys a shape acts on is the table `ShapesThatActOn` in
  `CataclysmShapeParamRows.cpp`, which the generator reads.
- **Limits found that decide several statuses:**
  - Extra projectiles from `projectile_count` fan at a fixed 10 degrees (`FanDegreesBetweenProjectiles`,
    `CataclysmSkillTemplates.h:630`). They do not reach a timed throw (Butcher's Bill, Restless Spirits, Artillery
    Barrage, None Spared) or a shot with Speed 0.
  - A piercing projectile never bounces and never blasts where it stops (`CataclysmProjectile.cpp:595, 661-671`).
  - The area-of-effect stat grows a radius only on a skill with a `Type.AOE*` tag.
  - Minion, trap and gadget stats are asked with the minion's own type tags or with `Type.Trap` alone, so they cannot
    be scoped to one summon or trap skill. Bolt Turret and Ballista carry identical minion tags. This is why most
    summon and deployable proposals are PARTIAL or NEW.
  - Four Projectile-shape rows do not carry `Type.Projectile` (Bolt Trap, Grasping Dead, Suppressing Fire,
    Worldbreaker), so the shipped "+1-4 projectile count" and ricochet enchantments never reach them.
  - `ScalingSource=Pierced` is accepted by the generator and read by nothing in C++ (`CataclysmSkillTemplate.cpp:2845`).

## Research: how shipped games make skill-changing modifiers

Fetched on 2026-12-03 unless marked. poewiki.net, icy-veins.com, mobalytics.gg and the Last Epoch wikis refused the
fetch, so Path of Exile text comes from poedb.tw, Diablo IV from the fextralife wiki, Last Epoch from maxroll.gg and a
2019 developer forum post.

| Game and system | What it does | Example and price | Source |
|---|---|---|---|
| Path of Exile support gems | A gem changes the linked skill's behaviour | Greater Multiple Projectiles: 4 more projectiles in a fan, 26-35% less projectile damage. Chain: +2 chains, 11-30% less. Returning Projectiles: 66-70% less only while returning. Trap and Ballista Totem: the skill becomes a deployable, for less damage | https://poedb.tw/us/Greater_Multiple_Projectiles_Support, https://poedb.tw/us/Chain_Support, https://poedb.tw/us/Returning_Projectiles_Support, https://poedb.tw/us/Trap_Support, https://poedb.tw/us/Ballista_Totem_Support |
| Path of Exile Labyrinth helmet enchantments | One rare modifier naming one skill, about 1,500 of them; retired in 3.23 for transfigured gems | "Earthshatter creates +1 fissures" (exact text seen only in a search snippet) | https://poedb.tw/us/Helmets_str, https://poedb.tw/us/Transfigured_Gems |
| Path of Exile transfigured gems | A variant of a skill with a different shape | Split Arrow of Splitting: extra projectiles become split targets. Lightning Arrow of Electrocution: sticks in the last target and hits it 4 more times | https://poedb.tw/us/Split_Arrow_of_Splitting, https://poedb.tw/us/Lightning_Arrow_of_Electrocution |
| Path of Exile uniques | An item triggers or reshapes a skill | Mjölner: triggers a socketed spell on hit, 0.25 s cooldown, +300 Intelligence requirement. Death's Opus: 3 more arrows | https://poedb.tw/us/Mj%C3%B6lner, https://poedb.tw/us/Deaths_Opus |
| Last Epoch skill trees | Behaviour nodes cost the same points as damage nodes, and many carry a written downside | Shield Throw (2019 tree): Shield Barrage removes the cooldown for 30% less damage and size; Rygar's Fury stops you blocking while the shield is out | https://forum.lastepoch.com/t/15432, https://maxroll.gg/last-epoch/news/season-2-sentinel-rework-and-heartseeker |
| Last Epoch 1.0 affixes | An ordinary rolled affix naming one skill | "% Chance for 3 additional projectiles when you directly cast Chaos Bolts" (chance-gated, direct casts only) | https://maxroll.gg/last-epoch/news/new-items-and-affixes-revealed |
| Diablo IV aspects | A legendary power naming one skill (historical: the fextralife pages say these were removed in the Lord of Hatred expansion) | Aspect of Frozen Orbit: the orb stays and explodes 2 more times for 45-65% of its damage. Blood-bathed Aspect: Blood Surge echoes for 10-30% less | https://diablo4.wiki.fextralife.com/Aspect+of+Frozen+Orbit, https://diablo4.wiki.fextralife.com/Blood-bathed+Aspect |
| Torchlight Infinite Magnificent supports | 148 supports, each named for one skill, in that skill's third support slot | Split Shot: Volley: +2 projectiles and a shotgun effect for about 38-39% less damage | https://tlidb.com/Magnificent_Support_Skill |
| Grim Dawn item skill modifiers | Gear modifiers naming one skill, stackable across items | Official examples are numbers and damage-type conversions, not shape changes | https://www.grimdawn.com/guide/character/item-skills/ |

**What the research settles.** The behaviour families players chase recur across all of these games: more projectiles
in a layout; chain, fork or split; ricochet and return; an effect at the end of travel; spawning another effect or
ground on impact; converting a skill into a trap or deployable; triggering on a condition; repeating; changing the
path or shape; removing or adding a cooldown; converting damage type; replacing part of a skill; and giving something
up for a large change. Every proposal below is one of these families or is labelled "Original". The research also
settles the pricing method: a shipped behaviour change is paid for with a "less damage" multiplier sized by how much it
multiplies output, a penalty on only the added part, a chance, a cooldown, or a capability taken away. The proposals'
sentences use those prices.

**What the research does not settle, and is a judgement.** The exact figures, which weight (1 to 4) each row gets,
and whether a skill-specific row's paired negative should be drawn from the general negative pool (the current rule)
or written for the skill. The weights in the tables are the drafting batches' judgements. Homing has only one source
(Last Epoch's 2019 Shield Throw); split-on-kill and pulling enemies in have no fetched source.

## The ten most worth building first

Chosen for how much each changes play per unit of work, and to cover every example in the owner's request (a fan,
a ricochet or chain, fissures, an explosion at the end). Homing is not in the ten: when this pool was assembled no
damaging projectile homed, the aim being fixed at the press (`CataclysmSkillTemplates.cpp:1881-1899`), so every homing
proposal was NEW work. Since 2026-12-09 one shot does: Malefice's seek, DEM-WND-H-6, turns a shot toward the nearest
cursed enemy ahead of it (`ACataclysmProjectile::TurnTowardWhatItSeeks`), and a homing proposal that seeks something
other than a curse is still NEW work. Each "exists" claim below was
checked against the C++ by the session that assembled this pool, not only by the drafting batch.

| # | ID | Skill | Enchantment, in short | Status, size | Why first |
|---|---|---|---|---|---|
| 1 | WAR-SPR-S-1 | Ballista (War Spear Special) | Fires 2-4 more bolts in a fan, each 40% less damage | NEW, M; BUILT 2026-12-10 as `machine_extra_bolts` and `machine_extra_bolt_less_percent`, with a ballista's ordinary shot made a bolt | The owner's own example. A ballista's shot is a direct blow, not a projectile (`ACataclysmMinion::AttackTarget` applies damage directly), so the fan is new; the same work also lets a row single out one machine skill (Ballista and Bolt Turret carry identical tags today), which every other Ballista and Iron Fortress proposal needs |
| 2 | WAR-HAM-H-1 | Earthquake (War Warhammer Heavy) | Opens 3 fissures that run 8 m outward in a star | PARTIAL, M | The owner's "creates fissures" example and Path of Exile's "Earthshatter creates +1 fissures" pattern. Ground along a line (`LeaveZoneAlong`) and fissure terrain both exist; the star layout is new. Flag: the Berserker's Colossus casts Earthquake on every movement skill in Wrath, so price it with that in view |
| 3 | DEM-AXE-S-1 | Harrower (Demonic Axe Special) | When the enemy holding the axe dies, it splits into the 2 nearest enemies, each split 40% less damage | PARTIAL, M; BUILT 2026-12-10 as `buried_weapon_split_hosts` and `buried_weapon_split_less_percent` | Turns one throw into a spreading set of axes through a pack. The one-target leap on death existed (`OnDeath=Leap`); it needed a count. Pattern: Split Arrow of Splitting |
| 4 | DEM-ALL-A-1 | Conflagration (Demonic aura) | A burning enemy dying in the aura passes its burn to 2-3 enemies, not 1 | PARTIAL, S | One read site (`BurnPassesOnDeath`, which today picks one nearest enemy) makes the class aura spread fire through a whole pack. Pattern: Chain |
| 5 | DTH-WND-H-1 | Hungering Soul (Death Wand Heavy) | When its host dies the soul splits into the 2 nearest enemies, up to 4 souls at once | PARTIAL, M; BUILT 2026-12-10 with the Harrower's, as `buried_weapon_split_hosts` and `buried_weapon_most_at_once` | Gives the Wand heavy, which the owner called too weak (#3019), a way to clear packs. Same one-to-many change as the Harrower, in the same code (`CataclysmBuriedWeapon`), so the two are built together. Flag: Soul Collector's Spirit Volley adds spirits on each host kill |
| 6 | WAR-2HXB-H-4 | Siege Bolt (War 2H Crossbow Heavy) | Bursts where its flight ends for 50% of its damage in 3 m with 100% bleed chance on everything caught | PARTIAL, S | The owner's "explodes at the end" example. Piercing shots never blast today (`CataclysmProjectile.cpp:661-671`); one flag lets this one do so, and the same flag serves Spinning Axe, Sundering Throw, Soul Lance and the other piercing throws. Pattern: Aspect of Frozen Orbit |
| 7 | WAR-AXE-U-7 | Skull Splitter (War Axe Ultimate) | Each kill has a 25-50% chance to reset its cooldown | EXISTS, S; BUILT in #2882's first five | One data row (`cooldown_reset_event_skill` on `kill`, the action the shipped "ranged kills refund" row uses) turns the execute into a chain the player plays around |
| 8 | DEM-SW-M-2 | Flashpoint (Demonic Sword Movement) | Killing an enemy with Flashpoint's burst returns Flashpoint at once | EXISTS, S; BUILT in #2882's first five | One data row (same action) makes the conditional dash chain from kill to kill. Flag: the Masochist's Carnage stacks on kills above 75 Fervour, and chained dashes reach it quickly |
| 9 | WAR-WHP-S-1 | Snare Line (War Whip Special) | The trap seizes every enemy within 4 m and drags them all to it | EXISTS, S; BUILT in #2882's first five | One data row: a strike given a least arc has no target limit (`CataclysmSkillTemplates.cpp:448`), so the one-enemy grab becomes a pull of the whole group. That the trap casts the row's Strike, which the assembling session did not check, is now tested by `Cataclysm.WarSkills.SnareLineWidenedDragsEveryEnemyWithinItsReach`. Flag: the Saboteur's Overwhelming Presence doubles trigger radius |
| 10 | DTH-XB-U-1 | None Spared (Death Crossbow Ultimate) | Every enemy it kills adds 1 bolt to the volley, up to 6-10 more | PARTIAL, S | Kills extend the ultimate, which rewards using it on a pack. The volley's limit is one count in `ThrowOne`; a kill must raise it. Flag: execute nodes (Reaper's Edge, Death Sentence) feed more bolts |

**Also cheap, and close behind:** WAR-SW-M-1 (a Lunge kill moves you beside the strongest enemy you can see within 10 m and strikes
it; one data row, `dash_to_strongest_and_strike` on `kill`; BUILT in #2882's first five, reworded to what the action
does), WAR-SPR-M-1 (Cavalry Charge makes every gadget fire at the enemy it strikes; **not one data row after all**, see
its row), DEM-SW-H-1 (Quench cuts twice, the second cut at 60% of the damage; one data row, `repeat_skill`; BUILT in
#2882's first five), DEM-SPR-S-1 (Skewer deals more to each enemy for
every enemy it already ran through; one read site for `ScalingSource=Pierced`, which nothing reads today).


## Side findings (not proposals)

Found while checking which skills are built. Each is a skill doing less than, or something different from, what its
description says. None had been filed as an issue when this pool was written (2026-12-03).

| Skill | Description says | Code does | Checked by |
|---|---|---|---|
| Molten Cleave (Demonic Greataxe Heavy) | "The arc drags a line of molten slag across the ground behind it" | Leaves one round 4 m patch where the swing started (`CataclysmSkillTemplates.cpp` about line 290, `LeaveGroundAt(CastOrigin())`). **Fixed 2026-12-18:** the row states `GroundAcrossArc=1; GroundRadius=1.5`, and the slag is one line from one end of the arc to the other at the swing's reach (`tools/apply_molten_cleave_line_across_arc_2026_12_18.py`; `docs/DECISIONS.md`, 2026-12-18) | Assembling session, in the code |
| Shield Bash (War Shield Heavy) | "If you have blocked an attack in the last 3 seconds, the bash also deals bonus damage equal to the amount blocked" | The row states no key for it, and no code for it was found | Drafting batch, and a search by the assembling session for "blocked in the last", `BlockedRecently`, `RecentBlock` that found nothing. **Fixed 2026-12-23:** the bash adds the largest amount blocked in the last 3 seconds (`BlockedDamageWithin=3`; `docs/DECISIONS.md`, 2026-12-23) |
| Ballista and Iron Fortress (War Spear Special and Ultimate) | Bolts pin struck enemies for 1 second | Not acted: a machine's blow lays only Status Effects rows, and Pin is forced movement. The drafting batch says `docs/DECISIONS.md` recorded this gap on 2026-08-15. **Fixed 2026-12-23 for Ballista** (`ForcedMovement=Pin; ForcedMovementDuration=1`); Iron Fortress's text promises no pin and its ballistas lay none | Drafting batch only |
| Conflagration (Demonic aura), and Blood and Iron and Pall of Ending, the other two built auras | "Drains mana per second while active" | Auras reserve maximum mana and drain none since #2963. **Fixed 2026-12-05:** all three descriptions now end "Reserves part of your maximum mana while active." (`tools/apply_aura_sentences_2026_12_05.py`; `docs/DECISIONS.md`, 2026-12-05). The five unbuilt auras keep the old sentence | Assembling session (the row text and the commit) |
| Foul Wake (Demonic Wand Movement) | "Slip backward 8 meters" | Blinks toward the aim; the row has no `Backward=1`. **Fixed 2026-12-23:** the row states it (`docs/DECISIONS.md`, 2026-12-23) | Drafting batch only |
| Nail Down (Demonic Spear Movement) | "carrying them to the end of the run" | Stops at the enemy. **Fixed 2026-12-23:** the run goes on to its full range and carries the enemy (`docs/DECISIONS.md`, 2026-12-23) | Drafting batch only |

Two data gaps that limit enchantments (not description faults): four Projectile-shape rows lack the
`Type.Projectile` tag (Bolt Trap, Grasping Dead, Suppressing Fire, Worldbreaker), so the shipped projectile
enchantments never reach them; and `ScalingSource=Pierced` is accepted by the generator and read by nothing.

## How to read the tables

Each skill heading gives the row name and in-game name, then what the skill does now and whether it is built. Each
table row is one proposal:

- **ID**: class, weapon, slot letter (P support, H heavy, S special, M movement, U ultimate, A aura), number.
- **Enchantment**: the player-facing sentence, with ranges.
- **What changes in play** and **Who chases it**.
- **Status**: EXISTS, PARTIAL or NEW, with the stat, key or code named.
- **Size**: S, M or L.
- **Wt**: suggested weight, 1 rarest and strongest to 4 commonest.
- **Source**: the shipped pattern it is drawn from, or "Original".
- **Passive flag**: a class keystone or capstone it may combine with too strongly, or "-".

Each class section opens with notes on status that were checked in the code. Those notes were written with the first draft. **Where a note and a row's own Status cell disagree, the Status cell is the current reading**: 231 rows were rewritten after the notes were written, and each rewritten row cites its code in its Status cell.


---

# Demonic


**Notes on status, checked in the code**

Read at origin/development f0bc369d3, worktree upbeat-khorana-05a674, 2026-12-03. Proposals only; nothing implemented.

Line references: `ST.cpp` is `game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp`, `STs.cpp` is `.../CataclysmSkillTemplates.cpp`, `Proj.cpp` is `.../CataclysmProjectile.cpp`.

How an EXISTS row is scoped: RequiredTags `Item.Weapon.<Type>, Element.Demonic, Slot.<Slot>` (Conflagration: `Element.Demonic, Slot.Aura`), which picks out exactly one skill (see "How a skill-specific enchantment would be built" near the top of this document). Where a row instead relies on the condition `seconds_after_support_skill` to mean "while this support runs", the note says so: that window is fixed and does not follow a support that extends itself.

Event-row facts used below, checked in code: `knockdown_seconds` is read with the skill's tags on every landed blow (ST.cpp:3937-3939), not only on charges; `movement_pulls_nearby_on_arrival` is read in the arrival code shared by every movement mode, a Recall included (STs.cpp:5347); rack throws are given `projectile_bounces` (`LetItGlance(Axe)` in `ThrowOne`, STs.cpp:2228); `apply_status` names an ailment from StatusEffects.csv (Shred, Weaken, Cripple, Stun and others; ASC.cpp:12533-12590).

### All (aura)

#### Demonic_All_Aura -- Conflagration (Aura, Aura)
What it does now: 4 m ring around you; 10% weapon damage a second, burns, Shreds Demonic resistance 15%; a burning enemy dying inside passes its burn to the nearest other enemy within 4 m.
Built: yes, with caveat (BurnPassesOnDeath acted on at STs.cpp:7308 and 7956-7987, pulse at STs.cpp:7431; the description still says "drains mana per second", while commit 1dac82f93, #2963, made auras reserve mana and drain none -- I read the commit title, not the change)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-ALL-A-1 | When a burning enemy dies inside your Conflagration, its burn passes to 2-3 enemies instead of 1 | One death lights a cluster rather than one neighbour; the fire snowballs through packs. | Burn-spread players clearing dense floors. | PARTIAL when proposed: BurnPassesOnDeath picked one nearest (STs.cpp:7987) and needed a count stat. BUILT 2026-12-06 as `burn_passes_on_death_count`, a flat 2-3 requiring `Element.Demonic, Slot.Aura`, written by `tools/apply_conflagration_burn_count_2026_12_06.py`; this cell said PARTIAL until 2026-12-11. Differs from the generic "burn spreads on application" row | S | 3 | PoE Chain support | - |
| DEM-ALL-A-2 | Enemies that die burning inside your Conflagration erupt for 8%-12% of their maximum health in a 3 meter radius | Deaths inside the ring become area damage scaled by the victim, not by you. | Players who want the aura to clear packs of large enemies. | PARTIAL: OnDeath=Burst bursts for % max health (CataclysmWoundBurst.cpp:42), used only by Gravetouch. NOT BUILT: a kill burst beside Thrown Axe's (WAR-AXE-S-7); the scaling differs and the delivery does not. Struck by the coordinating session on 2026-12-14 under the owner's 2026-12-03 direction against repeats | M | 2 | Original | - |
| DEM-ALL-A-3 | Your Conflagration is planted where you stand when you turn it on and stays there; turning it on again moves it | The ring becomes a fixed burning zone you fight around instead of a halo. | Players holding a choke point or a summoner's minion line. | NEW: the pulse is centred on the avatar each tick (STs.cpp:7431); needs a stored anchor point | M | 3 | Original | - |
| DEM-ALL-A-4 | Your Conflagration pulses as a ring that sweeps outward from 1 to 8 meters over 2 seconds, striking each enemy once per sweep | Reach doubles but enemies are hit as the wave passes, not every second. | Players who fight at a distance from the pack. | NEW: an expanding sweep; the aura only searches one sphere | M | 3 | Original | - |
| DEM-ALL-A-5 | Your Conflagration's radius grows by 4% for each burning enemy inside it, up to 60% | The ring grows as the fire spreads, so a lit pack pulls the aura wider. | Burn-density builds. | PARTIAL: the Burning count exists as a SelfBuff ScalingSource (STs.cpp:3074); the aura radius does not read it | M | 3 | PoE Cleave of Rage | - |
| DEM-ALL-A-6 | Your Conflagration has 100% Cripple chance against every enemy it burns | Everything inside the ring is slowed and weakened each pulse. | Melee Ravagers who stand in the pack. | EXISTS: apply_status on hit_dealt, Cripple, RequiredTags Element.Demonic, Slot.Aura. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence, as a flat row on `cripple_chance` rather than an `apply_status` action, so the chance is the ailment's own, read with the skill's tags | S | 3 | LE idol "chance to shred Armor on hit with Caltrops" (status on hit) | Ravager Grinding Halt + No Second Wind: every enemy within 4 m stays Crippled and pays Fervour each second with no effort |
| DEM-ALL-A-7 | Your Conflagration no longer reserves mana: it costs 1% of your current health each second, and its radius is doubled | A mana-free aura paid in blood, larger, that keeps your health dropping. | Masochist low-life and health-cost builds. | PARTIAL: a health cost exists only as a one-off (HealthCostPercent, Blood Pyre); a per-second health drain is a new read | M | 2 | Original | Masochist Exsanguinate (30% more for a skill that costs health) and The Reckoning (the cost becomes debt with no ceiling) |
| DEM-ALL-A-8 | Each of your minions carries a 2 meter Conflagration of its own, at 40% of its damage | The army becomes a set of moving fire rings; ring count rises with minion count. | Ritualist summoners. | NEW: the pulse searches around the avatar only; needs a centre per minion | M | 1 | Original | Ritualist The Swarm and Hollow Crown: ring count and damage both rise with minion count |

### Axe

#### Demonic_Axe_Support -- Butcher's Heat (Support, SelfBuff)
What it does now: 8 seconds; each kill gives 1% more damage with no ceiling and adds a second.
Built: yes (ScalingSource=Kill at STs.cpp:3217; DurationPer extends the timer at STs.cpp:3238-3260)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-AXE-P-1 | Each kill during your Butcher's Heat hurls a burning axe at the nearest enemy within 10 meters for 25%-40% weapon damage | Kills throw axes, which find the next kill, which keeps the Heat going. | Axe players chaining kills through packs. | PARTIAL: one-at-a-time throws exist for the rack (`ThrowOne`, STs.cpp:2171); no kill-triggered throw action | M | 3 | PoE Mjolner (trigger on hit) | - |
| DEM-AXE-P-2 | Your Butcher's Heat does not end while you kill at least once every 2 seconds, but each second without a kill takes away 3% of its bonus | The buff becomes a streak to protect rather than an 8 second window. | Speed-clearers who never stop killing. | PARTIAL: KillRefreshesDuration exists for Battle Rage (STs.cpp:3212); the decay is new | M | 1 | Original | Masochist Carnage / Carnivore: a second per-kill multiplier stacked on one that has no ceiling |
| DEM-AXE-P-3 | Your Butcher's Heat also counts enemies that die burning within 10 meters of you, not only those you kill | Burn deaths feed the Heat, so fire set earlier keeps paying. | Burn axe builds whose kills come from damage over time. | PARTIAL: the kill count is taken at STs.cpp:3217; the nearby_death event exists but does not feed it | S | 3 | Original | - |
| DEM-AXE-P-4 | When your Butcher's Heat ends, it bursts from you within 6 meters for 5% weapon damage for every 1% bonus it held | The buff ends in a payoff blast sized by how long the streak ran. | Players who time the end of a streak into a pack. | PARTIAL: the skill_end event exists; no nearby blast sized by the buff's stacks | M | 2 | D4 Aspect of Frozen Orbit (end effect) | - |
| DEM-AXE-P-5 | While your Butcher's Heat lasts, your axe hits kill any enemy they leave below 1% of its health for every kill in the streak, up to 25% | The execute line climbs with the streak, so a long Heat ends fights faster. | Axe players who keep one streak running through a floor. | PARTIAL: execute_target with Condition target_health_below exists (ASC.cpp:10740); a threshold set by the Heat's kill count (STs.cpp:3217) is a new read | S | 2 | Original | Masochist Carnage / Carnivore: each extra kill the execute gives also feeds a second uncapped per-kill multiplier |
| DEM-AXE-P-6 | During your Butcher's Heat, kills no longer add time by themselves: each drops a burning cut, and walking over one within 5 seconds adds 2 seconds and 1% more | The streak is fed by collecting what the kills drop, so you move through the carnage. | Fast axe players who sweep across the room. | NEW when proposed: nothing a kill drops feeds a buff; item pickups exist (`UCataclysmDropPickup`, Items/CataclysmDroppedItem.h:659) but I did not check how they are collected. BUILT 2026-12-19 as `kill_drops_a_cut_seconds` 5 (the code 2026-12-18); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py` | M | 3 | Original | - |

#### Demonic_Axe_Heavy -- Carom (Heavy, Projectile)
What it does now: Thrown axe to 11 m glances through 3 more enemies, burning each, then returns; +20% damage per enemy after the first.
Built: yes (BouncesWithRows STs.cpp:1428, per-glance scaling STs.cpp:1509-1518, Returns `BeginReturn` Proj.cpp:1095)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-AXE-H-1 | Your Carom glances 2-3 more times but never returns: it buries itself in the last enemy it touches, and that last hit has 100% burn chance | Longer, harder-scaling chains, but you lose the axe's return hits. | Carom players who want the per-bounce scaling to run longer. | PARTIAL: projectile_bounces reaches it today; removing Returns and burying (`BuryInStruck`, STs.cpp:2411) are row keys only. Unlike the generic ricochet row, it trades the return away. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 2 | LE Shield Throw tree (Focused Campaign trade) | - |
| DEM-AXE-H-2 | Each enemy your Carom glances from splits off a second axe toward another nearby enemy for 50% of the damage, and each split axe glances once | The single chain becomes a branching tree through the pack. | Pack-clearing axe throwers. | NEW: no fork or split code exists | L | 1 | PoE Fork / TLI Chain Lightning: Web of Lightning | - |
| DEM-AXE-H-3 | Your Carom glances back and forth between the first two enemies it strikes instead of seeking new ones | All the glances, and their growing damage, go into one or two targets. | Single-target axe builds for bosses. | PARTIAL when proposed. BUILT 2026-12-12 as `projectile_glances_between_first_two` 1: once two are struck, each glance goes to the other of the two, A, B, A, B, passing over every other enemy; with the other gone, dead or beyond glance reach, the glances end and the axe returns | S | 3 | LE Heartseeker: Exposed | - |
| DEM-AXE-H-4 | Your Carom glances off walls as well as enemies, and a glance from a wall adds 40% to its damage instead of 20% | Banking the axe off walls becomes the way to build its damage. | Skill-shot axe throwers in corridors. | NEW: a projectile that meets a wall stops and detonates (Proj.cpp:1109-1160); reflecting it is new | M | 2 | Original | - |
| DEM-AXE-H-5 | An enemy holding your Harrower counts as 3 enemies toward your Carom's damage, and Carom glances to it first when it is in reach | Bury a Harrower, then throw Carom through its host for a triple step of scaling. | Axe players running both thrown axes. | PARTIAL: per-glance scaling exists (STs.cpp:1509-1518); the Harrower host is tracked by `BuryInStruck` (STs.cpp:2411-2460); one reading the other is new | M | 3 | Original | - |
| DEM-AXE-H-6 | Your Carom is no longer thrown: you keep the axe and leap from enemy to enemy, striking the target and 3 more within 5 meters of each other, each strike 20% stronger than the last | The thrown chain becomes a melee chain you travel with. | Melee axe players who want Carom's scaling in their hands. | PARTIAL: moving from enemy to enemy exists as Flicker (STs.cpp:4851-4867, 5409, Everywhere at Once); the per-glance scaling exists (STs.cpp:1518) | M | 2 | LE Ravager's Dart (delivery conversion) | - |
| DEM-AXE-H-7 | Your Carom's critical strikes deal 40%-80% of the target's remaining burn damage at once | Crits cash out the burn each glance sets, mid-chain. | Crit axe builds. | EXISTS: dot_remaining_target on critical_strike, Ailment Burn, RequiredTags Item.Weapon.Axe, Element.Demonic, Slot.Heavy. BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), with this sentence | S | 3 | PoE Cast On Critical Strike (crit trigger) | - |

#### Demonic_Axe_Special -- Harrower (Special, Projectile)
What it does now: Buries a burning axe in an enemy within 10 m; when that enemy dies the axe leaps to the nearest living enemy within 10 m, until none is left.
Built: yes (`BuryInStruck` STs.cpp:1984-2005 and 2411-2460; OnDeath=Leap)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-AXE-S-1 | When the enemy holding your Harrower dies, the axe splits and buries itself in the 2 nearest enemies, each split dealing 40% less damage | One axe becomes a doubling swarm of axes through a pack. | Axe players who want one throw to clear a room. | PARTIAL when proposed: OnDeath=Leap picked one target (`UCataclysmBuriedWeapon::LeapFromDying`); needed a count. BUILT 2026-12-11 as `buried_weapon_split_hosts` 2 and `buried_weapon_split_less_percent` 40 (the code 2026-12-10); a split splits again and the less compounds | M | 1 | PoE Split Arrow of Splitting | - |
| DEM-AXE-S-2 | The enemy holding your Harrower is pinned in place until it dies or 4 seconds pass | The axe also holds its host still. | Players kiting with ranged axes. | PARTIAL: ForcedMovement=Pin exists (ST.cpp:4217); not on a buried axe | S | 3 | Original | - |
| DEM-AXE-S-3 | Pressing Harrower again while an axe is buried tears it free: it bursts for 150% weapon damage in 3 meters and returns to your hand | You choose when the axe pays out instead of waiting for a death. | Players who want burst on demand. | PARTIAL: a second press exists for Echo's Recall (STs.cpp:4743); Buried Fire recalls a planted weapon | M | 2 | Original | - |
| DEM-AXE-S-4 | Each time your Harrower leaps, its damage rises by 25%, with no ceiling | Long leap chains become stronger the further they go. | Players in dense floors. | PARTIAL: per-bounce scaling exists (STs.cpp:1518); a leap count is not a ScalingSource | S | 2 | Original (Carom's own ScalingSource=Bounce) | - |
| DEM-AXE-S-5 | The enemy holding your Harrower rolls your Harrower's 100% burn chance on everything within 3 meters of it each second | The host becomes a burning beacon among its allies. | Burn spreaders. | PARTIAL: `SpreadFireAround` exists (ST.cpp:2504-2590); the buried axe has no timer to call it. Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | M | 3 | Original | - |
| DEM-AXE-S-6 | When the enemy holding your Harrower drops below 15% health, the axe executes it and leaps on | The chain stops waiting for full deaths and moves faster. | Speed-clear axe builds. | PARTIAL: KillsBelowPercent exists (ST.cpp:4082); nothing watches the host's health | M | 2 | Original | - |
| DEM-AXE-S-7 | When your Harrower has nothing left in reach, it flies back to your hand, striking every enemy on the way | The end of a chain becomes a final pass back to you. | Players fighting with packs between them and the chain. | PARTIAL: Returns exists for a flying shot (Proj.cpp:1095), not for a buried axe | M | 4 | PoE Returning Projectiles | - |

#### Demonic_Axe_Movement -- Emberhaul (Movement, Movement)
What it does now: Charge to the enemy nearest the cursor within 12 m, burning it and leaving a fire line; a kill on arrival refunds the cooldown.
Built: yes (Requires=Target ST.cpp:1419; `RefundCooldown` ST.cpp:1873-1915; charge ground along the path STs.cpp:5324)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-AXE-M-1 | Emberhaul hauls the enemy to you instead of you to it, dragging it through its own line of fire | A gap-closer becomes a pull; you keep your position. | Ranged axe players. | PARTIAL: ForcedMovement=Drag exists (ST.cpp:4217, Nail Down) | M | 3 | Original | - |
| DEM-AXE-M-2 | When Emberhaul's arrival kills, it throws itself again at the next enemy within 8 meters, up to 3 times, each 20% weaker | One press chains through a line of weak enemies. | Speed-clearers. | PARTIAL: RefundsCooldown=Self only refunds (ST.cpp:1873); an automatic re-cast is new | M | 1 | PoE Chain support | - |
| DEM-AXE-M-3 | Emberhaul can be thrown at a wall or the ground within 12 meters when no enemy is in line, hauling you to that point; the line of fire still burns behind you | The haul works as a grappling hook for travel, not only an attack. | Axe players who want a free reposition. | PARTIAL when proposed: the enemy is required by Requires=Target (ST.cpp:1419); a charge to an aimed point exists (Cinder Rush, Mode=Charge without Requires). BUILT 2026-12-12 as `movement_goes_to_aim_without_target` 1 | S | 3 | Original | - |
| DEM-AXE-M-4 | Emberhaul can reach any enemy within 18 meters and passes through the enemies between | You choose the target in a crowd rather than taking the first (since 2026-12-30 the skill itself does that within 12 m; what is left is the reach). | Players hunting priority targets. | PARTIAL: PassesThroughEnemies exists (STs.cpp:5174); skill_range exists; first-in-line selection needs a change | S | 4 | Original | - |
| DEM-AXE-M-5 | If Emberhaul's arrival does not kill, you swing round the enemy on the axe's chain and land 4 meters behind it, rolling 100% burn chance on every enemy you swing through | A survivor sends you round it in a burning half circle instead of stopping you dead. | Axe players who fight in the middle of packs. | NEW: movement modes are Leap, Charge, Blink, Swap, Recall and Flicker (STs.cpp:4539-4554, 5085-5117); none circles a point. Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | L | 2 | Original | - |
| DEM-AXE-M-6 | Emberhaul's cooldown is also refunded if the enemy dies within 2 seconds of your arrival | Burns finishing the target still return the haul. | Burn axe players. | PARTIAL: the refund is checked on the arrival blow only (ST.cpp:1873); whether a burn kill carries Emberhaul's tags I did not check | S | 3 | LE Shield Throw: Focused Campaign | - |

#### Demonic_Axe_Ultimate -- Butcher's Bill (Ultimate, Projectile)
What it does now: Thirty burning axes over 10 s, one at a time, round-robin at every enemy within 10 m; attack speed throws faster.
Built: yes (rack `ThrowsRepeatedly` STs.cpp:2075, attack-speed interval STs.cpp:2080-2083, TargetMode STs.cpp:2129-2169)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-AXE-U-1 | Your Butcher's Bill throws every axe at the enemy with the most health, and they deal 25% more damage to it | The ultimate becomes a boss-killer instead of a spread. | Bossing axe builds. | PARTIAL: TargetMode has All, Nearest, Furthest (STs.cpp:2129-2169); "most health" is a new mode | S | 3 | Original | - |
| DEM-AXE-U-2 | Your Butcher's Bill throws its axes twice as fast, emptying its rack in half the time | Same axes, front-loaded; the burst lands in 5 seconds. | Burst-window players. | PARTIAL when proposed: `ThrowOne` throws one per tick (STs.cpp:2171). BUILT 2026-12-14 as `shape_interval` 50% less; no row throws two axes at different enemies, so the sentence says twice as fast | S | 3 | Original | - |
| DEM-AXE-U-3 | Each kill by your Butcher's Bill puts 2 axes back in the rack | In a dense room the rack never empties until the room does. | Speed-clearers on crowded floors. | PARTIAL: the rack's Count is read at STs.cpp:2075; nothing refills it | M | 1 | Original | - |
| DEM-AXE-U-4 | Every 10th axe of your Butcher's Bill is a greataxe that bursts in a 3 meter radius for 150% weapon damage | A rhythm of heavy blasts inside the stream of small throws. | Players wanting area damage from the rack. | PARTIAL: rack axes already blast in their Radius where they stop (Proj.cpp:1109-1160); EveryNth exists as a row column but not on a throw | M | 2 | Original | - |
| DEM-AXE-U-5 | Butcher's Bill has no rack: it throws an axe every interval for as long as you hold the key, costing 3 mana for each axe thrown | The ultimate becomes a channel that lasts as long as your mana does. | Mana-heavy axe builds with high attack speed. | PARTIAL: the throw timer exists (STs.cpp:2075-2083, attack speed 2080-2083); ending on key release and a per-axe mana charge are new. BUILT 2026-12-13 as `rack_held_mana_per_throw` 3: the use costs one axe's 3 mana and no up-front 79, each later axe pays its own 3 as it is thrown, and the rack ends when the key comes up or an axe cannot be paid for, with no count and no time limit (ruled); a tap throws one axe, the cooldown starts when it ends, throws kills would add do nothing, and a hit cuts it short as it cuts the rack (ruled); the player walks at the skill-use slow and other skills wait only for the first throw's swing, as for the rack, and it carries no `Type.Channel` tag (accepted) | M | 2 | PoE channelled skills: Cyclone and Blade Flurry are held and pay a small cost on each repeat. Corrected 2026-12-13 from "TLI Blizzard: Freezing Point (skill type conversion)": Torchlight Infinite's Blizzard channels 3 waves on one spot and its page names no conversion, so it does not support the line (see `docs/DECISIONS.md`) | - |
| DEM-AXE-U-6 | Your Butcher's Bill throws onto ground within 6 meters of the aimed point instead of at enemies, and each axe leaves 1.5 meters of ground for 3 seconds with 100% burn chance against enemies on it | The rack becomes a burning field you aim, not a seeking barrage. | Zone-control burn builds. | PARTIAL: ScatterRadius exists (STs.cpp:1863-1877, Artillery Barrage); ground patches exist. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | M | 3 | Original | - |
| DEM-AXE-U-7 | Using Butcher's Bill again while it runs throws every axe left in the rack at once in a full circle | You can cash the rack out in one burst when the pack closes in. | Players who want a panic button. | PARTIAL: the fan exists (STs.cpp:1754-1785) at a fixed 10 degree step; a second press and a full circle are new | M | 3 | Original | - |

### Dagger

#### Demonic_Dagger_Support -- Slipstream (Support, SelfBuff)
What it does now: For 8 s every hit from behind returns your movement skill at once.
Built: yes (Requires=RearHit ST.cpp:1419; RefundsCooldown=Movement ST.cpp:1873-1915)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-DAG-P-1 | While Slipstream lasts, your movement skill leaves an after-image where you left that strikes the nearest enemy from behind for 30% weapon damage | Each dash also leaves a backstab behind. | Dagger players who dash constantly. | PARTIAL: LeavesTrapAtDeparture exists (STs.cpp:5241-5243). NOT BUILT: set aside by the coordinating session on 2026-12-19 as a Demonic repeat of Echo, and on 2026-12-18 as a repeat of a built row (`docs/DECISIONS.md`, 2026-12-19, Demonic's fifth delivery batch) | M | 3 | PoE Trap support | - |
| DEM-DAG-P-2 | While Slipstream lasts, every hit you land in the 1 second after a movement skill counts as from behind | Dashing through an enemy guarantees the rear-hit refund. | Dagger players who struggle to get behind targets. | PARTIAL when proposed. BUILT 2026-12-21 as `buff_rear_hits_after_moving_seconds` 1 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. The second is counted from the end of the last skill used from the Movement slot; a hit landed during the move is still judged by where you stand; it holds only while Slipstream runs, for your own hits and your own projectiles, and for everything that asks whether a hit came from behind (2026-12-21) | M | 2 | Original | - |
| DEM-DAG-P-3 | While Slipstream lasts, a hit from behind refunds every skill's cooldown, not only your movement skill, no more than once every 2 seconds | Backstabs reset the whole bar on a short timer. | Dagger burst builds. | PARTIAL: `RefundCooldown` refunds one named slot (ST.cpp:1873-1915) | S | 1 | Original | - |
| DEM-DAG-P-4 | For 8 seconds after you use Slipstream, your hits have a 30%-50% chance to Shred | The window also lowers the target's resistances. | Burn and crit daggers. | PARTIAL. NOT A DATA ROW, the coordinating session's ruling of 2026-12-09, so not in batch 3; on the reserve list: `seconds_after_support_skill` reads one time stamp that every support skill sets (`NoteSupportSkillUsed`), and a row with no skill tags is not this skill's, so the window would open after any support skill. Needs code: a support-use window per skill | S | 4 | LE idol "chance to shred Armor on hit with Caltrops" | - |
| DEM-DAG-P-5 | While Slipstream lasts, enemies you pass through with a movement skill turn away from you for 2 seconds | Dashing through a pack sets up backstabs on all of it. | Dagger players fighting packs. | NEW: nothing turns an enemy's facing | M | 3 | Original | - |
| DEM-DAG-P-6 | Slipstream lasts 30 seconds, but ends the moment you are hit | A long window kept by never being touched. | Evasion daggers. | PARTIAL: skill_duration is read with skill tags (ST.cpp:4327-4340); `hit_taken_cancels_skills` exists but I did not check its scoping | S | 2 | LE Rygar's Fury (sacrifice) | - |

#### Demonic_Dagger_Heavy -- Emberpierce (Heavy, Strike)
What it does now: Single-target stab that burns; 40% more damage from behind.
Built: yes (MoreDamageFromBehind ST.cpp:3358 and 3674)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-DAG-H-1 | The wound Emberpierce leaves bursts 2 seconds later for 60%-80% of the stab's damage in a 2.5 meter radius | A single-target stab gains a delayed area payoff. | Daggers that need some area clear. | PARTIAL when proposed. BUILT 2026-12-21 as `strike_wound_bursts_percent` 60-80 and `strike_wound_burst_metres` 2.5 (the code 2026-12-21); its two workbook rows were written 2026-12-22 by `tools/apply_code_built_rows_batch14_2026_12_22.py`. It bursts where the stabbed enemy then stands, or where it died, and strikes that enemy too. It is a hit of the skill's own for that share of the stab, its 40% from behind included: it sets alight and can be a critical strike. Two stabs leave two wounds, and an evaded stab none (2026-12-21) | M | 2 | PoE Lightning Arrow of Electrocution (lingering end effect) | - |
| DEM-DAG-H-2 | An Emberpierce from behind moves you behind the nearest other enemy you can see within 6 meters | Each backstab sets up the next one. | Assassin-style dagger builds. | PARTIAL when proposed: Flicker movement and RearHits exist (Everywhere at Once). BUILT 2026-12-19 as `rear_hit_moves_behind_next_metres` 6 (the code 2026-12-19): after a swing in which a blow from behind landed, the user is put behind the nearest other living enemy within 6 m, measured along the floor; whether a blow is from behind is measured before it lands, a missed or evaded blow does not count, every enemy the swing struck is excluded, and with no other enemy in reach nothing moves (accepted by the coordinating session 2026-12-19). Since 2026-12-21 an enemy it cannot see, or whose place is in a chasm or outside a 1 On 1 arena, is passed over for the next nearest | M | 1 | Original | - |
| DEM-DAG-H-3 | Emberpierce can be held for up to 1.5 seconds with the dagger left in the wound: its burn deals 50% more for every half second held, and you cannot move while holding | The stab becomes a hold that trades your footing for a deeper burn. | Burn daggers against bosses. | PARTIAL: a held skill exists (ChargeTime, STs.cpp:816-828, Backswing); scaling the burn rather than the hit is a read change | M | 3 | Original | - |
| DEM-DAG-H-4 | Emberpierce used within 0.5 seconds of an enemy striking you in melee counts as from behind and deals 100% more damage | A stab timed straight after a blow becomes a counter. | Daggers who stand and duel. | PARTIAL: the condition seconds_after_melee_hit_taken exists (CataclysmStatPipeline.cpp:93); counting the stab as from behind (MoreDamageFromBehind, ST.cpp:3358) on it is a read change | S | 3 | Original | - |
| DEM-DAG-H-5 | After an Emberpierce from behind you vanish for 1.5 seconds: enemies cannot target you, and your next hit ends it and counts as from behind | One backstab sets up the next one from hiding. | Assassin daggers working through a pack one back at a time. | PARTIAL: Untargetable (STs.cpp:4881) and RearHits (ST.cpp:3343) exist on movement rows; granting them after a Strike is new | M | 2 | Original | - |
| DEM-DAG-H-6 | Emberpierce marks its target for 4 seconds; your next hit on it from behind deals double damage | Rewards stab, reposition, stab. | Dagger players weaving movement between hits. | PARTIAL: MoreDamageFromBehind exists (ST.cpp:3358); a mark carried to the next hit is new | M | 3 | Original | - |
| DEM-DAG-H-7 | Emberpierce is thrown: the dagger flies up to 10 meters into the first enemy, and you fight bare-handed until you walk over it where it fell or 4 seconds pass; a throw into an enemy's back deals 80% more instead of 40% | The stab becomes a ranged throw you have to go and fetch. | Daggers who want a ranged build. | PARTIAL: DisarmsUntilRecalled exists (STs.cpp:264, ST.cpp:1304, Buried Fire); a Strike delivered as a projectile is new. NOT BUILT: set aside by the coordinating session on 2026-12-18 as a repeat of a built row (`docs/DECISIONS.md`, 2026-12-18, Demonic's third delivery batch) | L | 2 | LE Ravager's Dart (delivery conversion) | - |

#### Demonic_Dagger_Special -- Echo (Special, Movement)
What it does now: Leaves a burning after-image; within 8 s you may return to it from 14 m, bursting 3 m and leaving 4 s of burning ground.
Built: yes (Recall mode STs.cpp:4553, 4743-4772; window from EffectDuration STs.cpp:4760)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-DAG-S-1 | Echo leaves up to 2 after-images; using it again returns you to the nearer one | Two escape points to lay and return to. | Kiting daggers. | PARTIAL: the Recall keeps one marker (STs.cpp:4743); needs a list | M | 3 | Original | - |
| DEM-DAG-S-2 | While your Echo's after-image stands, it strikes the nearest enemy within 3 meters every second for 20% weapon damage | The image fights while you are away. | Dagger players who leave the image in a pack. | PARTIAL: deployable and minion attackers exist; the image is not one | M | 2 | Original | - |
| DEM-DAG-S-3 | While your Echo's after-image stands, it repeats every skill you use, from where it stands, at 35% damage | The image becomes a copy of you fighting from a second position. | Dagger players who place the image beside a pack. | PARTIAL: gadgets copy your last skill (`gadgets_copy_your_last_skill`, CataclysmMinion.cpp:1164); the after-image is a Recall marker (STs.cpp:4743), not a minion | L | 1 | Existing row: Gadgets copy the last skill you used | Ritualist Chorus: minions already repeat each skill at 30%; if the image is built as a minion, every skill lands three times |
| DEM-DAG-S-4 | Echo places its after-image where you aim, up to 10 meters away, instead of where you stand | Returning carries you forward into the fight instead of back out of it. | Dagger players who use Echo to engage. | PARTIAL when proposed. BUILT 2026-12-12 as `movement_mark_at_aim_metres` 10; every Recall mark is now drawn on the floor (`ACataclysmRecallMarker`) | S | 3 | Original | - |
| DEM-DAG-S-5 | If you do not return to your Echo, the image explodes when it expires for 150% weapon damage in 4 meters | Not returning is a choice, not a waste. | Players who use Echo as a mine. | PARTIAL: the expiry of the return window exists (STs.cpp:4760); no burst there | S | 3 | D4 Aspect of Frozen Orbit (end effect) | - |
| DEM-DAG-S-6 | Enemies within 8 meters attack your Echo's after-image instead of you for 3 seconds after you leave it | The image draws aggro while you reposition. | Fragile daggers. | PARTIAL: Taunts exists for summoned and deployed minions (CataclysmNecromancerArmy.cpp:641) | M | 3 | Original | - |
| DEM-DAG-S-7 | Returning to your Echo restores the health you had when you left the after-image, if you now have less | The image becomes a saved point: dive in, then return to undo the damage. | Hardcore and boss daggers. | PARTIAL: the Recall marker is stored at STs.cpp:4743-4772; storing health with it and restoring it on return are a read change | M | 2 | Original | - |

#### Demonic_Dagger_Movement -- Ashwalk (Movement, Movement)
What it does now: Blink up to 9 m; burns enemies at the point you left and the point you arrive; both burn for 3 s.
Built: yes (ground at the start for a Blink STs.cpp:5150-5153, and at the arrival STs.cpp:5328)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-DAG-M-1 | Ashwalk leaves an ember where you left; using Ashwalk again within 4 seconds returns you to it | A blink out and back again for free. | Hit-and-run daggers. | PARTIAL: Recall mode exists (Echo, STs.cpp:4743) | M | 2 | Original | - |
| DEM-DAG-M-2 | Ashwalk's two burning points are joined by a line of ground for 3 seconds with 100% burn chance against enemies on it | The blink paints a burning line, not just two spots. | Burn-ground daggers. | PARTIAL: `LeaveGroundAlong` exists (ST.cpp:4595), used for charges only. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 4 | Original | - |
| DEM-DAG-M-3 | Ashwalk reforms behind the nearest enemy within 9 meters instead of at the aimed point, and your next hit within 2 seconds counts as from behind | The blink is a backstab setup for Emberpierce and Slipstream. | Rear-hit dagger builds. | PARTIAL: Flicker movement and RearHits exist (Everywhere at Once) | M | 2 | Original | - |
| DEM-DAG-M-4 | Ashwalk's cooldown is refunded when it sets alight 3 or more enemies | Blinking into packs keeps the blink available. | Pack-diving daggers. | PARTIAL: RefundsCooldown=Self exists (Emberhaul, ST.cpp:1873); needs a count condition | S | 3 | LE Shield Throw: Focused Campaign | - |
| DEM-DAG-M-5 | Ashwalk becomes a 1 second flight as ash: you are untargetable, pass through enemies and roll 100% burn chance on each one you cross | The blink becomes a travelling, damaging escape. | Evasive burn daggers. | PARTIAL when proposed: Untargetable (STs.cpp:4881) and PassesThroughEnemies (STs.cpp:5174) exist. Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. BUILT 2026-12-17 as `movement_blink_flies_seconds` 1 with the row's 100% as `burn_chance` 100 on Ashwalk's tags (the code 2026-12-16): the blink becomes a 1 second flight to the aimed point, untargetable and through bodies, and each enemy it crosses takes a hit, which is a landed blow and rolls the row's burn chance (the coordinating session's ruling) | M | 3 | Original | - |
| DEM-DAG-M-6 | Ashwalk carries every enemy within 2 meters of where you stood along with you, setting them down around the point you arrive | The escape becomes a way to move a pack into place. | Pack-gathering daggers. | PARTIAL: forced movement exists (the `ForcedMovement` shape key); setting enemies down at the blink's arrival is new | M | 3 | Original | - |

#### Demonic_Dagger_Ultimate -- Everywhere at Once (Ultimate, Movement)
What it does now: 4 s untargetable flicker between enemies within 10 m, 13 strikes from behind for 140% each, burning; it goes on to new enemies, and with none left the first other skill used ends it; its cooldown starts at its end.
Built: yes (Flicker dispatch STs.cpp:4539-4554; RearHits ST.cpp:3343; Untargetable STs.cpp:5571)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-DAG-U-1 | Everywhere at Once goes where you point: each arrival is at the enemy nearest your cursor, not the next one in turn | You choose which enemies take the arrivals, so it can focus one target or sweep a flank. | Daggers who want control over the ultimate. | PARTIAL when proposed: the circuit is gathered once and walked in turn (`FlickerCircuit`, STs.cpp:4851-4867; `FlickerOnce`, 5409-5434); choosing by cursor is new. BUILT 2026-12-19 as `flicker_arrives_nearest_aim` 1 (the code 2026-12-19): each arrival goes to the living enemy nearest the aim, read again at every arrival, within 4 m of the aim and within the run's 10 m reach; with no such enemy the arrival takes the next enemy in turn, and a run may arrive at one enemy many times (ruled by the coordinating session 2026-12-19) | S | 3 | Original | - |
| DEM-DAG-U-2 | Each arrival of Everywhere at Once deals 15% more than the one before it, with no ceiling, but it strikes each enemy only once and ends when none in reach is left unstruck | Bigger packs make a longer, harder-hitting run; a lone target gets one strike. | Pack-clearing daggers. | PARTIAL: the circuit regathers when its enemies fall (STs.cpp:5508-5526); per-step scaling exists only as Carom's Bounce source (STs.cpp:1518) | M | 2 | Original (Carom's ScalingSource=Bounce) | - |
| DEM-DAG-U-3 | Everywhere at Once consumes the burn on each enemy it reaches, dealing the remaining burn at once, and each of its strikes has 100% burn chance | The ultimate cashes in every burn on the floor and re-lights it. | Burn-dagger builds. | PARTIAL: ConsumeBurn exists on movement arrival (`ConsumeBurnFrom`, STs.cpp:5248, Flashpoint). Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | S | 1 | Original | - |
| DEM-DAG-U-4 | Every 4th arrival of Everywhere at Once uses your heavy attack on that enemy at no cost, while you stand behind it | The ultimate lands your best stab several times in one run. | Daggers pairing it with Emberpierce. | PARTIAL: trigger_held_skill casts another held skill (ASC.cpp:7093; `MakePendingHeldTrigger`, CataclysmTriggeredSkill.cpp:318); no flicker arrival raises it | M | 2 | PoE Mjolner (trigger on hit) | - |
| DEM-DAG-U-5 | Everywhere at Once ends with you back where you began, and every enemy it struck takes a final hit of 100% weapon damage | A closing blow on everything, and you land back in safety. | Bossing and safety-minded daggers. | PARTIAL: FinalHitPercent exists on a Strike spin (STs.cpp:697); the return is Recall's | M | 2 | Original | - |
| DEM-DAG-U-6 | Everywhere at Once brings your minions: each creature you command moves to an enemy you strike and attacks it | The army flickers with you. | Ritualist hybrids. | PARTIAL: CommandStrike exists (STs.cpp:603, `OrderEveryCommandedStrikeOn` ST.cpp:2312) | M | 3 | Original | - |

### Fist

#### Demonic_Fist_Support -- Martyr's Ember (Support, SelfBuff)
What it does now: 10 s; stores 40% of damage taken, capped at 200% weapon damage; each hit spends 50% weapon damage of it as fire.
Built: yes (store STs.cpp:3369-3374; spending STs.cpp:3453-3460)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-FST-P-1 | When Martyr's Ember ends, whatever is left in the store bursts from you in a 5 meter radius | Unspent heat is no longer wasted. | Tank fists who take more than they spend. | PARTIAL: the store exists (STs.cpp:3369); skill_end exists; no release there | S | 3 | D4 Aspect of Frozen Orbit (end effect) | - |
| DEM-FST-P-2 | Martyr's Ember's store has no cap and is no longer spent on hits; your next Searing Hook releases all of it at once | The support becomes a charge-up for one enormous hook. | Masochist one-shot fist builds. | PARTIAL: the store exists; a named skill spending it is new | M | 1 | LE Spine of Malatros (replaces a sub-part) | Masochist Carnivore: hits taken also feed uncapped Carnage, so one tanking pattern pays twice |
| DEM-FST-P-3 | Each hit that spends Martyr's Ember's store also strikes the nearest other enemy within 4 meters for the same amount | Stored heat hits two enemies per punch. | Fists fighting packs. | PARTIAL when proposed: chaining to the nearest exists for projectiles only (Proj.cpp:1052). BUILT 2026-12-19 as `store_spend_strikes_nearest_other_metres` 4 (the code 2026-12-19): each time the store is spent on a hit, the nearest other living enemy within 4 m of the struck one takes the same amount, once per enemy per use unless the skill can shotgun; the echo never spends the store (ruled by the coordinating session 2026-12-19) | M | 3 | PoE Chain support | - |
| DEM-FST-P-4 | Martyr's Ember also stores 40% of the damage your minions take | The army's pain becomes your fire. | Ritualist hybrids. | PARTIAL: `StoresFromHitTaken` reads the caster's hits only (STs.cpp:3369) | M | 3 | Original | - |
| DEM-FST-P-5 | While Martyr's Ember holds 100% weapon damage or more, you roll 100% burn chance on each enemy that strikes you in melee | A full store burns attackers. | Melee tanks. | PARTIAL: BurnsAttackers exists (STs.cpp:3393, Burning Wrath). Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | S | 4 | Original | - |
| DEM-FST-P-6 | Martyr's Ember spends its store as retaliation instead of on your hits: each enemy that strikes you takes the next portion | Defensive play pays the damage back. | Retaliation Masochists. | PARTIAL: the retaliation_dealt event and the store spender (STs.cpp:3453) exist separately. NOT BUILT: set aside by the coordinating session on 2026-12-19 so that a Demonic build meets at most one "hit back when struck" skill enchantment, which is Backswing's cut; Martyr's Ember took its chain row instead (`docs/DECISIONS.md`, 2026-12-19, Demonic's fifth delivery batch) | M | 2 | LE Sigeon's Reprisal | Masochist Reciprocity, Reprisal Wave, Feeding Wound all scale retaliation; this feeds the same channel |

#### Demonic_Fist_Heavy -- Searing Hook (Heavy, Strike)
What it does now: Single-target hook, knocks back 4 m, burns; 1% increased damage per 1% health missing.
Built: yes (ScalingSource=HealthMissing ST.cpp:2699; Knockback ST.cpp:4152)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-FST-H-1 | Searing Hook strikes the enemy that last hit you, if you can see it within 10 meters, carrying you to it | The hook becomes a lunge at whoever hurt you, wherever it stands. | Low-life fists against ranged attackers. | PARTIAL when proposed. BUILT 2026-12-21 as `strike_carries_you_to_last_striker_metres` 10 (the code 2026-12-21); its workbook row was written 2026-12-22 by `tools/apply_code_built_rows_batch14_2026_12_22.py`. The sentence read "..., if it is within 10 meters, ..." when proposed. What counts is a blow that landed on you, however long ago, and no damage over time and no pulse of an aura. You are put beside that enemy, never over a chasm or out of a 1 On 1 arena; with no such enemy the hook is thrown ahead of you (2026-12-21) | M | 3 | Original | - |
| DEM-FST-H-2 | The enemy your Searing Hook knocks back strikes every enemy it collides with for 50% of the hit, with 100% burn chance | The target becomes a burning bowling ball. | Fists clearing packs. | NEW: a knocked-back body hits nothing today. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 2 | Original | - |
| DEM-FST-H-3 | Searing Hook costs 5% of your current health instead of mana, and health you owe counts as missing | The hook pays in blood and hits hardest at the edge of death. | Masochist low-life builds. | PARTIAL: HealthCostPercent exists (Blood Pyre); HealthMissing is read at ST.cpp:2699 without debt | S | 2 | Original | Masochist Exsanguinate (30% more for a health-cost skill) with The Reckoning or Deficit (debt counted as missing) |
| DEM-FST-H-4 | Searing Hook pulls the enemy to you instead of knocking it back, and your next Searing Hook on it within 3 seconds deals double damage | Hook becomes a two-punch combo that keeps the target close. | Bossing fists. | PARTIAL: ForcedMovement=Pull exists (ST.cpp:4217) | M | 3 | Original | - |
| DEM-FST-H-5 | While you are below 35% health, Searing Hook strikes every enemy within 3 meters and knocks each one back | Near death, the single-target hook clears space around you. | Low-life fists. | EXISTS: use_hits_all_nearby on skill_use (ASC.cpp:7100, read by the Strike search STs.cpp:449), Condition health_below 35, RequiredTags Item.Weapon.Fist, Element.Demonic, Slot.Heavy. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence | S | 2 | Original | Masochist The Edge and Low Life reward staying at or below 20-35% health, so the area hook is on most of the time |
| DEM-FST-H-6 | Searing Hook catches a second enemy within 4 meters and slams the two together; both take 50% more damage | The hook hits two and drags them into each other. | Fists fighting pairs and elites with escorts. | PARTIAL: Tether binds two enemies (`BindTether`, STs.cpp:1386-1423) | M | 2 | Original | - |
| DEM-FST-H-7 | If Searing Hook kills, the body is flung 6 meters and explodes where it lands for 20% of its maximum health | Kills become thrown explosives. | Fists clearing packs. | PARTIAL: OnDeath=Gore exists (CataclysmWoundBurst.cpp:166); ForcedMovement=Launch exists | M | 2 | Original | - |

#### Demonic_Fist_Special -- Blood Pyre (Special, Projectile)
What it does now: Pay 8% current health to lob burning blood; 3 m blast and an 8 s pyre; your own pyre doubles your health regeneration.
Built: yes (HealthCostPercent read; OwnGroundRegenPercent ST.cpp:4781-4783; LandsAtAim)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-FST-S-1 | Blood Pyre splits in the air into 3 gouts that land in a triangle around the aimed point, each 2 meters across | Three smaller pyres cover more floor. | Area fists. | PARTIAL: ScatterRadius exists (STs.cpp:1863); the generic projectile_count row only fans it at 10 degree steps. NOT BUILT: set aside by the coordinating session on 2026-12-19 as a Demonic repeat of Harrower's DEM-AXE-S-1 (`docs/DECISIONS.md`, 2026-12-19, Demonic's fourth delivery batch) | M | 3 | TLI Split Shot: Volley (shotgun layout) | - |
| DEM-FST-S-2 | Blood Pyre costs twice the health, and its pyre deals 1% more damage for every 1% of your maximum health you have paid in the last 10 seconds | Spending blood fast makes every pyre stronger. | Masochist health-cost builds. | PARTIAL: HealthCostPercent exists; "health paid" is not a ScalingSource | M | 1 | Original | Masochist Blood Tithe and The Reckoning: cost converts to Fervour or to debt with no ceiling |
| DEM-FST-S-3 | Enemies that die in your Blood Pyre return 2% of your maximum health to you | The pyre refunds its own cost in a fight. | Sustain fists. | PARTIAL: health on kill and the condition target_in_your_zone exist, but cannot be held to this pyre alone | S | 4 | Original | - |
| DEM-FST-S-4 | A Blood Pyre thrown into another merges with it, adding its seconds and 1 meter of radius | Pyres stack into one growing pool. | Stationary fists. | NEW: ground zones do not merge | M | 2 | Original | - |
| DEM-FST-S-5 | Blood Pyre leaves no pyre: its impact erupts 3 more times, once a second, for 50% of the impact damage each | A lingering field becomes repeated burst. | Bossing fists. | PARTIAL when proposed: repeated pulses exist on Strike (STs.cpp:355-375), not on a landed projectile. BUILT 2026-12-19 as `impact_erupts_again_percent` 50 (the code 2026-12-19): the impact leaves no ground and no heal; 1, 2 and 3 seconds after it the impact point erupts for 50% of the skill's own percent on every enemy then within its radius (ruled by the coordinating session 2026-12-19: repeats in time strike whatever is there) | M | 2 | D4 Aspect of Frozen Orbit | - |
| DEM-FST-S-6 | Your minions standing in your Blood Pyre regain 5% of their maximum health each second | The pyre becomes a healing pool for the army. | Ritualist hybrids. | PARTIAL: the zone already heals its owner (`AlsoHealItsOwner`, ST.cpp:4783) | S | 3 | Original | - |

#### Demonic_Fist_Movement -- Cinder Rush (Movement, Movement)
What it does now: 10 m charge in 1.1 s, knocking enemies aside and burning them; crowd-control immune; 5 s fire trail.
Built: yes (charge ground along the run STs.cpp:5324; Immune read ST.cpp:1665-1674)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-FST-M-1 | Cinder Rush carries every enemy it hits to the end of the rush instead of knocking them aside | The rush gathers a pack in front of you. | Fists that want enemies grouped. | PARTIAL: ForcedMovement=Drag exists (ST.cpp:4217, Nail Down) | S | 3 | Original | - |
| DEM-FST-M-2 | Cinder Rush lasts 2 seconds and turns toward your cursor as it runs | The rush is steered through the room. | Mobility fists. | NEW: no steered movement | M | 2 | D4 Gravitational Aspect (changed path) | - |
| DEM-FST-M-3 | Cinder Rush runs until it strikes a wall or 3 seconds pass, and deals 3% more damage for every meter run | A longer rush that hits harder the longer it goes. | Fists built around movement damage. | PARTIAL: ScalingSource=Meter exists (ST.cpp:2725, Inexorable) | S | 2 | Original | - |
| DEM-FST-M-4 | Cinder Rush no longer moves you: you stand and send the rush ahead as a 10 meter wave of fire that knocks aside everything it passes, with 100% burn chance, and leaves the same trail | The charge becomes a ranged wave, at the cost of your movement skill. | Fists who want to hit from a distance. | PARTIAL when proposed. BUILT 2026-12-13 as `movement_sends_a_wave` 1: the user stands and a piercing 10 m wave as wide as the charge flies along the aim in the charge's duration, striking and burning each enemy once and knocking it aside, away from its line; the trail is laid along the flight when it stops; the use ends at once and blocks no other skill. Generic projectile rows do not reach the wave | M | 2 | Original | - |
| DEM-FST-M-5 | You move 30% faster while standing in Cinder Rush's trail, and the trail lasts 3 seconds longer | The trail becomes a fast lane to fight on. | Kiting fists. | PARTIAL: `zone_applies_effects_to_owner` exists; I did not check whether it can be held to one skill | S | 4 | Original | - |
| DEM-FST-M-6 | Within 2 seconds of Cinder Rush ending you may rush back along the same line, at 50% damage | A there-and-back charge through the same pack. | Fists fighting in lines. | PARTIAL: Backward movement exists (STs.cpp:4676) | M | 3 | LE Volatile Reversal: Future Focus | - |

#### Demonic_Fist_Ultimate -- Living Pyre (Ultimate, Aura)
What it does now: 6 s self-immolation; immune to stun, slow, displacement; burns enemies within 4 m; each hit taken adds 8% fire damage uncapped and returns 25% of it as health.
Built: yes (HitTaken scaling STs.cpp:7483; HealthFromHitTaken STs.cpp:7566-7627; Immune STs.cpp:7797-7806)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-FST-U-1 | When Living Pyre ends, it collapses: every enemy within 8 meters is pulled to you and takes a final pulse at triple damage | The pyre ends in a gathered burst. | Burst-window fists. | PARTIAL: ForcedMovement=Pull exists (The Gathering); FinalHitPercent exists on a Strike (STs.cpp:697) | M | 2 | D4 Aspect of Frozen Orbit (end effect) | - |
| DEM-FST-U-2 | Living Pyre's radius grows by 0.5 meters for every hit you take, up to 8 meters | Taking hits widens the fire. | Tank fists in big packs. | PARTIAL: hits taken are already counted (STs.cpp:7483); the radius does not read them | S | 3 | PoE Cleave of Rage | - |
| DEM-FST-U-3 | Living Pyre lasts 1 second longer for every 5 hits you take, with no limit | Surrounded, the pyre does not go out. | Masochist tanks. | PARTIAL: DurationPer extends a SelfBuff (STs.cpp:3238); this row is an Aura | S | 1 | Original | Masochist Carnivore: every hit taken also grants uncapped Carnage, alongside this uncapped 8% per hit |
| DEM-FST-U-4 | Living Pyre can be set on an enemy within 8 meters instead of you: it burns everything within 4 meters of that enemy for 6 seconds and each hit it takes adds 8%, but you gain none of its immunities or healing | The pyre becomes a burning enemy that you and the pack feed with hits. | Fists who would rather not be hit. | PARTIAL when proposed: the aura pulse and the hit-taken count exist around the caster (STs.cpp:7483); centring them on an enemy was new. BUILT 2026-12-17 as `aura_set_on_enemy_within_metres` 8 (the code 2026-12-16): the pyre is set on the enemy within 8 m nearest the aim, and with none in reach it goes up on the caster; when that enemy dies the pyre stays where it died and counts no more hits (a judgement, accepted by the coordinating session 2026-12-14); its own pulse on that enemy never counts (ruled 2026-12-17), and a tick of damage over time is not a hit (the owner, 2026-12-17) | M | 2 | Original | - |
| DEM-FST-U-5 | Each hit you take while Living Pyre burns throws a cinder at a random enemy within 8 meters for 20% weapon damage | Getting hit sprays fire back at the room. | Retaliation fists. | PARTIAL: the hit_taken event exists; throws exist for racks (`ThrowOne`, STs.cpp:2171) | M | 3 | LE Sigeon's Reprisal | - |
| DEM-FST-U-6 | If you would die while Living Pyre burns, you are left at 1 health and the pyre ends at once in an explosion of 300% weapon damage | One death prevented, paid for by losing the rest of the pyre. | Hardcore fists. | PARTIAL: the lethal_hit_reprieved event exists in EnchantmentEffects.csv; no blast on it | M | 2 | Original | Ravager Nothing Stops It: a second death guard on a separate timer |

### Greataxe

#### Demonic_Greataxe_Support -- Burning Wrath (Support, SelfBuff)
What it does now: 10 s; 4% more damage per burning enemy within 15 m; melee attackers are set alight.
Built: yes (ScalingSource=Burning STs.cpp:3074; BurnsAttackers STs.cpp:3393)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-GAX-P-1 | Burning Wrath sets you alight as well: you burn for 1% of your maximum health each second and count as 3 burning enemies | The buff starts at 12% with no enemy lit, paid in your own health. | Masochist greataxes. | PARTIAL: the Burning count reads enemies within 15 m (STs.cpp:3074); counting the caster is a read change | S | 2 | Original | Masochist Vessel of Plagues and Doctrine of Pain: a burn on you may also count as a debuff on you |
| DEM-GAX-P-2 | Burning Wrath counts each burning enemy within 4 meters twice, and does not count any beyond 8 meters | The bonus moves into melee range and doubles there. | Melee Ravager greataxes. | PARTIAL: the Burning count exists (STs.cpp:3074); distance weighting is a read change | S | 2 | Original | Ravager In Among Them and Wade In already pay per enemy within 4 m |
| DEM-GAX-P-3 | Each burning enemy that dies within 15 meters during Burning Wrath adds 1 second to it | The buff runs as long as the fire keeps killing. | Burn-clear greataxes. | PARTIAL: DurationPer exists (STs.cpp:3238); nearby_death exists as an event | S | 3 | Original | - |
| DEM-GAX-P-4 | While Burning Wrath lasts, an enemy that strikes you in melee has its burn consumed for 100% of its remaining damage | Attackers detonate their own burns on you. | Tank greataxes. | PARTIAL: BurnsAttackers (STs.cpp:3393) and ConsumeBurn (Quench) exist separately | M | 3 | Original | - |
| DEM-GAX-P-5 | Burning Wrath becomes an aura you hold: no duration and no cooldown, reserving mana while it is on | The buff becomes a standing state. | Greataxe players who run one long fight. | PARTIAL when proposed: the Aura shape and its reservation exist (#2963); a SelfBuff held as an aura is a conversion. BUILT 2026-12-19 as `buff_held_as_aura` 1 (the code 2026-12-19): a press turns it on and a second turns it off, with no duration, no mana cost and no cooldown; while on it reserves the Aura slot's 50 mana through the reservation every aura uses, refused when there is no room, and counts the burning enemies again every second (ruled by the coordinating session 2026-12-19) | M | 1 | TLI Blizzard: Freezing Point (skill type conversion) | - |
| DEM-GAX-P-6 | While Burning Wrath lasts, a line of fire joins you to every burning enemy within 15 meters, with 100% burn chance against any enemy that crosses it | The enemies the buff counts become anchors of a web of fire around you. | Burn greataxes fighting large packs. | PARTIAL: Tether binds enemies with a burning line (`BindTether`, STs.cpp:1386-1423); joining the caster to each counted enemy is new. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | M | 3 | Original | - |

#### Demonic_Greataxe_Heavy -- Molten Cleave (Heavy, Strike)
What it does now: 4 m 120 degree cleave that burns, and leaves slag that burns for 6 s.
Built: yes. Until 2026-12-18 with a caveat: the slag was one 4 m patch at the caster's feet, STs.cpp:283-291, not a line dragged behind the arc as the description says. Since then it is one line across the arc at its 4 m reach, 1.5 m either side (`GroundAcrossArc=1`), and the row states 209%.

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-GAX-H-1 | Molten Cleave throws its slag forward as an 8 meter line of burning ground in the direction you swing | The slag reaches enemies in front of you, not under you. | Greataxes that fight forward. | PARTIAL when proposed: `LeaveGroundAlong` exists (ST.cpp:4595). BUILT 2026-12-18 as `ground_forward_line_metres` 8 (the code 2026-12-18): the burning ground is one line 8 m from end to end from the user's feet the way the swing faces, `GroundRadius` either side, in place of the line across the arc that Molten Cleave's own row states (`GroundAcrossArc=1`). Its row was written with Molten Cleave's `GroundRadius=1.5`, in `fix/molten-cleave-line-across-arc` (the coordinating session's ruling of 2026-12-18): at the 4 m the row stated before, 4 m either side of an 8 m line left it no length, and it would have laid a round patch | S | 4 | Original | - |
| DEM-GAX-H-2 | Molten Cleave swings twice, left then right, the second swing for 60% damage | A two-part cleave. The generic "applies twice" row needs 2 s standing still; this does not | Greataxes that move while attacking. | PARTIAL: repeated pulses exist on Strike (STs.cpp:355-375) | S | 3 | D4 Blood-bathed Aspect (echo at less damage) | - |
| DEM-GAX-H-3 | Molten Cleave releases a wave of molten slag that travels 10 meters, hitting everything in its path for 50% of the swing's damage | The cleave gains a ranged, piercing wave. | Greataxe clearers. | PARTIAL: a piercing projectile that leaves ground exists (Emberhurl); a Strike launching one is new | M | 1 | LE Shield Throw: Eruption (another skill spawned) | - |
| DEM-GAX-H-4 | Each Molten Cleave consumes the burn of enemies standing in its own earlier slag, bursting it for its remaining damage in 2 meters | Repeated cleaves in the same spot detonate. | Stationary greataxes. | PARTIAL: ConsumeBurn and ConsumeRadius exist (Touch Off); the condition target_in_your_zone exists | M | 2 | Original | - |
| DEM-GAX-H-5 | Molten Cleave drags the enemies it hits 2 meters toward you, into its slag | Enemies are pulled onto the burning patch. | Greataxes grouping packs. | PARTIAL: ForcedMovement=Pull exists (ST.cpp:4217) | S | 4 | Original | - |
| DEM-GAX-H-6 | Molten Cleave also swings from every patch of its own slag within 8 meters, dealing 50% damage to enemies the cleave itself did not reach | Each slag patch left earlier becomes a second place the cleave lands. | Greataxes who paint the floor and fight over it. | PARTIAL when proposed. BUILT 2026-12-21 as `strike_from_own_ground_metres` 8 and `strike_from_own_ground_percent` 50 (the code 2026-12-21); its two workbook rows were written 2026-12-22 by `tools/apply_code_built_rows_batch14_2026_12_22.py`. The sentence ended "within 8 meters, at 50% damage" when proposed. Each patch an earlier cleave left swings the cleave's own arc and reach from its middle, the way you point. An enemy takes one blow a swing, however many patches reach it; those swings leave no slag, and patches that merged are one (2026-12-21) | M | 2 | PoE Ice Nova of Frostbolts (cast from other points) | - |

#### Demonic_Greataxe_Special -- Emberhurl (Special, Projectile)
What it does now: Throws the greataxe 12 m through a line, piercing, hitting each enemy out and back; the flight path burns for 4 s.
Built: yes (Pierce=99 and Returns; ground along the flight STs.cpp:2493)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-GAX-S-1 | Emberhurl carries you with the greataxe: you travel its 12 meters with it through the line and land where it turns, and it does not come back | The throw becomes a movement skill that cuts through a line. | Greataxes who want a second way across the room. | PARTIAL when proposed: a charge and its path hits exist (STs.cpp:4584-4596); moving the caster with a projectile was new. BUILT 2026-12-17 as `projectile_carries_you` 1 (the code 2026-12-16): every throw carries the thrower with the axe through the line, and the axe does not come back (the coordinating session's ruling of 2026-12-14, which took "Holding ... as you throw" out of the sentence) | M | 2 | Original | - |
| DEM-GAX-S-2 | Emberhurl circles you at 3 meters for 4 seconds instead of flying out and back | The throw becomes a burning orbit around you. | Melee greataxes who want a shield. | NEW: no orbiting path. NOT BUILT, and not to be made as its own delivery: it repeats Skirmish's circling sword (WAR-SW-S-2, built 2026-12-13), and the coordinating session ruled on 2026-12-13 that the three circling lines are one delivery under three names, so only Skirmish's was built | L | 1 | D4 Gravitational Aspect | - |
| DEM-GAX-S-3 | Pressing Emberhurl again while it flies turns it back at once | You choose how far the throw reaches and how soon the line is struck again. | Greataxes fighting packs at mixed range. | PARTIAL: `BeginReturn` turns a projectile back (Proj.cpp:1095); a second press exists for Recall (STs.cpp:4743) | S | 3 | Original | - |
| DEM-GAX-S-4 | Emberhurl drags every enemy it passes on the return leg back to your feet | The throw gathers a line of enemies to you. | Melee greataxes. | PARTIAL: ForcedMovement=Drag exists (ST.cpp:4217) | M | 2 | Original | - |
| DEM-GAX-S-5 | Emberhurl's burning path erupts when it expires, dealing 40% weapon damage along its whole length | The line pays out a second time. | Greataxes that keep enemies in the line. | PARTIAL: ground zones exist; nothing fires when one expires | S | 3 | D4 Aspect of Frozen Orbit (end effect) | - |
| DEM-GAX-S-6 | Emberhurl's return leg deals 15% more damage for every enemy it passed through on the way out | A long line out makes a hard return. | Greataxes lining up packs. | PARTIAL: ScalingSource=Pierced is accepted by the generator and read by nothing (ST.cpp:2845); Carom's Bounce scaling is the model (STs.cpp:1509-1518) | S | 3 | Original (Carom's ScalingSource=Bounce) | - |

#### Demonic_Greataxe_Movement -- Infernal Plunge (Movement, Movement)
What it does now: Leap up to 10 m, slam in 5 m, burns; leaves a lava pool for 5 s.
Built: yes (Leap mode; ground at the arrival STs.cpp:5328)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-GAX-M-1 | Infernal Plunge splits the ground into 3 fissures that run 6 meters from where you land, each knocking down the first enemy to cross it | The landing leaves lasting traps across the room. | Control greataxes. | PARTIAL: Terrain=Fissure exists (`LeaveTerrainAlong`, ST.cpp:4526-4592, Groundbreaker) | M | 2 | PoE Earthshatter (fissures) | - |
| DEM-GAX-M-2 | Infernal Plunge can be used again within 2 seconds to leap on from the lava to a second point, at 50% damage | Two slams from one cooldown. | Mobile greataxes. | PARTIAL: a second press exists for Recall (STs.cpp:4743) | M | 2 | LE Volatile Reversal: Future Focus | - |
| DEM-GAX-M-3 | Infernal Plunge reaches 20 meters and lands 1.5 seconds later for 100% more damage; you are untargetable in the air | A delayed meteor strike across the room. | Burst greataxes. | PARTIAL: CastDelay (STs.cpp:1794-1807) and Untargetable (STs.cpp:4881) exist | M | 1 | Original | - |
| DEM-GAX-M-4 | Infernal Plunge seizes the nearest enemy within 3 meters as you leap and slams it down where you land, where it takes the slam's damage twice | The leap carries an enemy to where you want it. | Greataxes against elites with escorts. | PARTIAL: ForcedMovement=Drag exists (ST.cpp:4217); carrying an enemy through a leap is new | M | 3 | Original | - |
| DEM-GAX-M-5 | Infernal Plunge throws the enemies it hits 3 meters into the air, and they land in the lava | The slam lifts and drops the pack. | Control greataxes. | PARTIAL: ForcedMovement=Launch exists (ST.cpp:4217, Upthrust) | S | 3 | Original | - |
| DEM-GAX-M-6 | Infernal Plunge throws the greataxe instead of you: it lands at the aimed point within 12 meters with the same slam and lava, and you stay where you are | The leap becomes a ranged slam, at the cost of your movement skill. | Greataxes who fight from range. | PARTIAL when proposed. BUILT 2026-12-13 as `movement_throws_the_weapon` 1, 20% increased `skill_range` (Infernal Plunge's 10 m to the sentence's 12) and a tag row making it a ranged projectile rather than a point-blank melee slam: the greataxe is lobbed to the aimed point, passing over what is beneath it, drawn in flight and removed on landing (ruled 2026-12-13: not unarmed, nothing to pick up); where it lands it strikes and burns everything within the leap's radius and lays the leap's lava; the user does not move, and the use ends at once and blocks no other skill | M | 2 | LE Ravager's Dart (delivery conversion) | - |

#### Demonic_Greataxe_Ultimate -- Pyroclasm (Ultimate, Strike)
What it does now: 3 s spin, hits every 0.5 s within 3.5 m, burns, leaves 5 m of ground for 8 s; final hit 300%.
Built: yes (Duration/Interval spin STs.cpp:355-375; FinalHitPercent STs.cpp:697-699)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-GAX-U-1 | Each turn of Pyroclasm flings a molten shard at a random enemy within 10 meters for 30% weapon damage | The spin reaches enemies outside melee. | Greataxes against ranged packs. | PARTIAL: rack throws and target selection exist (STs.cpp:2129-2171) | M | 3 | Original | - |
| DEM-GAX-U-2 | Pyroclasm's final hit pulls every enemy within 10 meters into the spin before it lands | The finale gathers the room. | Area greataxes. | PARTIAL: ForcedMovement=Pull exists (ST.cpp:4217, The Gathering) | S | 2 | Original | - |
| DEM-GAX-U-3 | Each kill during Pyroclasm adds 0.5 seconds to the spin, and the final hit gains 25% damage for every second spun | Dense rooms keep the spin going and power the finale. | Speed-clear greataxes. | PARTIAL: skill_duration exists; per-kill extension exists for SelfBuff and Flicker (STs.cpp:3238, 5554) | M | 1 | Original | - |
| DEM-GAX-U-4 | Pyroclasm's final hit hurls the greataxe 12 meters forward as Emberhurl, piercing and returning | The spin ends in a throw. | Greataxes using both skills. | PARTIAL: `UCataclysmTriggeredSkill::Trigger` grants a row's skill for one free use (CataclysmTriggeredSkill.h:52-64) | M | 2 | TLI Bombard: Cannon (can now be triggered) | - |
| DEM-GAX-U-5 | Each turn of Pyroclasm carries you 1.5 meters toward the nearest enemy, so the spin travels through the pack | The spin hunts instead of standing still, but you do not choose where it goes. | Greataxes against spread-out packs. | PARTIAL when proposed: the spin's turns run on a timer (`Repeat`, STs.cpp:355-375, 659); moving the caster each turn was new. BUILT 2026-12-17 as `strike_turns_carry_you_metres` 1.5 (the code 2026-12-16): each turn carries the user up to 1.5 m along the ground toward the nearest living enemy within 10 m, through bodies, and stops beside it, or before a chasm since 2026-12-21 | M | 3 | Original | - |
| DEM-GAX-U-6 | When Pyroclasm ends, 2 molten whirlwinds break away and wander toward enemies for 4 seconds, hitting for 20% weapon damage every half second | The ultimate leaves two moving hazards. | Area greataxes. | PARTIAL: summoned minions exist (Summon Imp); a whirlwind minion type is new | M | 2 | Original | - |
| DEM-GAX-U-7 | Pyroclasm's hits have a 15%-25% chance to stagger | The spin breaks enemy attacks. | Defensive greataxes. | EXISTS: apply_status on hit_dealt, Stagger, ChancePercent, RequiredTags Item.Weapon.Greataxe, Element.Demonic, Slot.Ultimate. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence | S | 4 | LE idol "chance to shred Armor on hit with Caltrops" | - |

### Greatsword

#### Demonic_Greatsword_Support -- Unbroken (Support, SelfBuff)
What it does now: 10 s; while standing still, 12.5% more damage every second, to 50%, and no stagger; moving takes 10% a second (issue #1171, 2026-12-23).
Built: yes (Requires=Stationary STs.cpp:3182; ScalingSource=Second STs.cpp:3099)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-GS-P-1 | While Unbroken lasts, moving takes away 5% of its bonus a second instead of 10% | Walking costs half as much. | Greatswords who must move sometimes. | PARTIAL: the Stationary loss is read at STs.cpp:3182 | S | 3 | Original | - |
| DEM-GS-P-2 | While Unbroken holds 25% or more, enemies that strike you in melee are knocked back 2 meters | Holding still pushes attackers off. | Tank greatswords. | PARTIAL: the attacker hook exists (BurnsAttackers, STs.cpp:3393); Knockback exists | S | 4 | Original | - |
| DEM-GS-P-3 | Your first step while Unbroken holds a bonus releases all of it as a shockwave within 6 meters, for 10% weapon damage for every 1% it held | Leaving the plant is a payoff, not a loss. | Greatswords alternating planting and moving. | PARTIAL: the Stationary loss is read at STs.cpp:3182; no blast there | M | 1 | Original | - |
| DEM-GS-P-4 | While you hold still under Unbroken, a 3 meter ring of fire around you has 100% burn chance against enemies that enter it | Standing still builds a burning perimeter. | Stationary greatswords. | PARTIAL: ground patches exist (ST.cpp:4472); ending a zone when you move is new. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 3 | Original | - |
| DEM-GS-P-5 | While Unbroken lasts, 30% of the damage you take is stored and added to your next heavy attack | Planted, you absorb hits and swing them back. | Tank greatswords. | PARTIAL: `StoresFromHitTaken` exists (STs.cpp:3369, Martyr's Ember) | M | 2 | Original | Ravager Nothing Wasted adds mitigated damage to the next melee attack: two such riders on one swing |
| DEM-GS-P-6 | Unbroken leaps you to a point within 8 meters and plants you there | The plant is also a reposition. | Greatswords who need to reach the fight. | PARTIAL when proposed: Leap movement exists (Infernal Plunge). BUILT 2026-12-17 as `buff_leaps_metres` 8 (the code 2026-12-16): the cast moves the caster at once to the aimed point, held within 8 m, through bodies, as Smoke Bomb's blink moves it, and the stand-still count still counts the cast's first second | M | 3 | Original | - |

#### Demonic_Greatsword_Heavy -- Backswing (Heavy, Strike)
What it does now: Hold up to 2 s; release for 175% rising to 350% in a 140 degree arc; cannot move while holding; staggered loses the swing.
Built: yes (ChargeTime STs.cpp:816-828; MinDamagePercent floor STs.cpp:850-858; ChargeBreaksOn STs.cpp:750-759)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-GS-H-1 | A fully held Backswing also releases a burning crescent that travels 10 meters, hitting everything in its path for 50% of the swing | A full hold reaches past melee range. | Greatswords against ranged enemies. | PARTIAL: a piercing projectile exists (Emberhurl); a Strike launching one is new. NOT BUILT: set aside by the coordinating session on 2026-12-18 as a repeat of a built row (`docs/DECISIONS.md`, 2026-12-18, Demonic's third delivery batch) | M | 2 | LE Shield Throw: Eruption (another skill spawned) | - |
| DEM-GS-H-2 | You can walk at 30% speed while holding Backswing, but a full hold takes 3 seconds | Mobility while charging, at a slower charge. | Greatswords who hate standing still. | PARTIAL when proposed. BUILT 2026-12-21 as `hold_walk_speed_percent` 30, with the skill-shape stat `shape_charge_time` 1 added to the skill's own 2 (the code 2026-12-21); its two workbook rows were written 2026-12-22 by `tools/apply_code_built_rows_batch14_2026_12_22.py`. You walk at 30% of your speed in place of the 70% that using a skill leaves. The swing grows from 191% to 382% over the 3 seconds, so 2 seconds give 318%. A stagger still loses it, and walking does not (2026-12-21) | S | 3 | LE Volatile Reversal: Anchored Timeline (trade) | - |
| DEM-GS-H-3 | Backswing has no hold limit: past 2 seconds it gains 50% weapon damage every second, but you take 10% more damage for each second you hold | An uncapped wind-up paid for in danger. | One-shot greatswords. | PARTIAL: the hold ceiling is ChargeTime (STs.cpp:816-858) | S | 1 | Original | - |
| DEM-GS-H-4 | Releasing Backswing within 0.25 seconds of the full hold strikes a full circle and knocks down everything hit | A timing skill rewarded with a bigger, disabling swing. | Skill-expression greatswords. | PARTIAL: full-circle arcs exist (`strike_arc_at_least_degrees`, STs.cpp:380-391); a timing window is new. NOT BUILT: set aside by the coordinating session on 2026-12-19 as a Demonic repeat: The Whole Weight and Quench strike full circles (`docs/DECISIONS.md`, 2026-12-19, Demonic's fifth delivery batch) | M | 2 | Original | - |
| DEM-GS-H-5 | While you hold Backswing, each enemy that strikes you in melee is cut at once for 30% of the damage gathered so far, and the hold goes on | The wind-up becomes a guard that answers blows. | Greatswords who charge swings in the middle of a pack. | PARTIAL when proposed: the gathered damage follows the hold (STs.cpp:816-858); a melee attacker hook exists (BurnsAttackers, STs.cpp:3393). BUILT 2026-12-19 as `hold_cuts_melee_attackers_percent` 30 (the code 2026-12-19): while held, each melee blow from a living enemy is answered at once with one hit on it of 30% of the damage gathered so far, and the hold goes on; ranged blows and damage over time are not answered (accepted by the coordinating session 2026-12-19) | M | 3 | LE Sigeon's Reprisal (retaliation) | - |
| DEM-GS-H-6 | Being staggered no longer loses your Backswing; it releases at once for what it has gathered | Interruptions cost damage, not the whole swing. | Greatswords in crowded fights. | PARTIAL: ChargeBreaksOn is read at STs.cpp:750-759 | S | 4 | Original | - |
| DEM-GS-H-7 | Backswing consumes the burn of every enemy it hits, adding 50% of the remaining burn damage to the swing | Burning targets feed the swing. | Burn greatswords. | PARTIAL: ConsumeBurn exists (Quench) | S | 3 | Original | - |

#### Demonic_Greatsword_Special -- Buried Fire (Special, Strike)
What it does now: Plant the greatsword; it burns 4 m and grows hotter each second; pull it free within 10 s to erupt; unarmed until then.
Built: yes (DisarmsUntilRecalled STs.cpp:264 and ST.cpp:1304; ScalingSource=Second ST.cpp:2747)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-GS-S-1 | While Buried Fire stands, it pulls enemies within 6 meters 1 meter toward it each second | The planted sword gathers the pack into its heat. | Area greatswords. | PARTIAL: ForcedMovement=Pull exists (ST.cpp:4217); a pull on a timer is new | M | 3 | Original | - |
| DEM-GS-S-2 | Pulling Buried Fire free throws the greatsword back to your hand through every enemy between, at the eruption's damage | The recall becomes a line attack. | Greatswords fighting at a distance from the sword. | PARTIAL when proposed: Returns and piercing exist on projectiles (Proj.cpp:1095). BUILT 2026-12-18 as `planted_weapon_recall_strikes_the_line` 1 (the code 2026-12-18): pulling the sword free also strikes every enemy on the line from the sword back to the player, 2 m wide, in the eruption's own blow and at its figure, so an enemy in the ring and on the line is struck once (done inside the eruption, not as a returning projectile, approved by the coordinating session 2026-12-18) | M | 2 | PoE Returning Projectiles | - |
| DEM-GS-S-3 | You may plant 2 greatswords: Buried Fire plants a second without pulling the first, and pulling erupts both | Two heat sources, one payoff, longer unarmed. | Stationary burn greatswords. | PARTIAL: one planted weapon is tracked (`ACataclysmPlantedWeapon::HeldBy`, STs.cpp:1370) | M | 1 | Original | - |
| DEM-GS-S-4 | While Buried Fire stands, your unarmed blows have 100% burn chance | Fighting unarmed is no longer dead time. | Greatswords who plant often. | PARTIAL: the unarmed state exists (STs.cpp:264); burn is a row key. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | S | 4 | Original | - |
| DEM-GS-S-5 | When an enemy dies within Buried Fire's 4 meters, the sword erupts at the heat it has reached and stays planted | Kills trigger free eruptions without pulling. | Greatswords in dense rooms. | PARTIAL: the nearby_death event exists; the eruption is a recall read | M | 2 | Original | - |
| DEM-GS-S-6 | Buried Fire's eruption breaks the ground into a 4 meter pit for 6 seconds | Enemies near the eruption cannot charge out. | Control greatswords. | PARTIAL: Terrain=Pit exists (Crater) | S | 3 | Original | - |
| DEM-GS-S-7 | Buried Fire can be hurled to plant anywhere within 10 meters | The planted heat goes where the pack is. | Ranged-positioning greatswords. | PARTIAL: LandsAtAim projectiles exist (Blood Pyre) | M | 3 | Original | - |

#### Demonic_Greatsword_Movement -- Inexorable (Movement, Movement)
What it does now: 14 m charge in 1.5 s, crowd-control immune, cannot turn or stop, knocks aside and burns; 3% more damage per meter.
Built: yes (ScalingSource=Meter ST.cpp:2725; ChargeBreaksOn=None)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-GS-M-1 | An enemy Inexorable knocks into a wall takes 100% more damage | Charging packs into walls becomes the play. | Greatswords in corridors. | PARTIAL: WallImpactPercent exists (ST.cpp:4176-4196) | S | 3 | Original | - |
| DEM-GS-M-2 | Inexorable bends toward the nearest enemy within 30 degrees as it runs | The charge finds its targets. | Greatswords who miss charges. | NEW: no movement bends toward a target | M | 3 | LE Shield Throw (homing) | - |
| DEM-GS-M-3 | Inexorable charges 28 meters instead of 14 in the same 1.5 seconds, still gaining 3% more damage for every meter it runs | Long rooms become huge hits. | Movement-damage greatswords. | PARTIAL when proposed: the Meter scaling exists (ST.cpp:2725); range is stated. BUILT 2026-12-14 as `skill_range` 100% increased; the charge's speed is its range over its 1.5 second Duration, and nothing reads "until it hits a wall", so the sentence drops it | S | 1 | Original | - |
| DEM-GS-M-4 | Inexorable raises a ridge of broken rock along its path for 6 seconds that blocks movement and projectiles | The charge builds cover behind you. | Greatswords against ranged enemies. | PARTIAL: Terrain=Wall exists (ST.cpp:4526-4592, Upthrust) | M | 2 | Original | - |
| DEM-GS-M-5 | Inexorable ends in a slam: everything within 4 meters of where you stop takes the charge's full damage again | The end point is a second, distance-scaled hit. The generic end explosion is a tenth of the hit | Burst greatswords. | PARTIAL: the end explosion exists (`ExplodeAtBothEnds`, STs.cpp:4598-4632) at a fixed fraction | S | 3 | Original | - |
| DEM-GS-M-6 | Inexorable used while Unbroken holds a bonus takes it with you: the charge gains 1% more damage per meter for every 5% Unbroken held | Plant, build the bonus, then charge out with it. | Greatswords running Unbroken and Inexorable together. | PARTIAL: the Meter scaling is read at ST.cpp:2725 and Unbroken's bonus at STs.cpp:3099 and 3182; one reading the other is new | M | 2 | Original | - |
| DEM-GS-M-7 | Inexorable starts at a walk and gains speed every meter, covering its last meters three times as fast, and meters run at full speed count double for its bonus | Enemies near the start take a shove; those at the far end take the blow. | Greatswords who line up long runs. | NEW: the charge's speed is fixed by its range and duration (Mode dispatch STs.cpp:5085-5117); acceleration is new | M | 3 | Original | - |

#### Demonic_Greatsword_Ultimate -- The Whole Weight (Ultimate, Strike)
What it does now: 3 s hold, no moving, acting or healing; each hit taken adds 8% up to 1930%; lands for 1350% in a 9 m 180 degree arc; dying cancels it.
Built: yes (ChargeTime STs.cpp:816; HitTaken ST.cpp:2787; HoldForbids STs.cpp:770; ChargeBreaksOn STs.cpp:750)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-GS-U-1 | The Whole Weight taunts every enemy within 12 meters to attack you during the wind-up | You call in the hits that power the blow. | Tank greatswords. | PARTIAL: Taunts exists on SelfBuffs (STs.cpp:4297-4315, Warcry) | S | 2 | Original | - |
| DEM-GS-U-2 | If you end The Whole Weight's wind-up below 20% health, the blow lands twice | Surviving on a sliver doubles the payoff. | Masochist low-life greatswords. | PARTIAL: repeat_skill exists but refuses held ChargeTime skills (CataclysmTriggeredSkill.cpp:146-150) | M | 1 | Original | Masochist The Edge and Low Life reward staying below 20-35% health |
| DEM-GS-U-3 | When The Whole Weight lands, you regain health equal to 25% of the damage you took during the wind-up | The no-healing wind-up is repaid at the end. | Survival-minded greatswords. | PARTIAL: HealthFromHitTaken exists (STs.cpp:7566-7627, Living Pyre) | S | 3 | Original | - |
| DEM-GS-U-4 | The Whole Weight's blow throws every enemy it hits 3 meters into the air | The arc is cleared and the room disabled. | Control greatswords. | PARTIAL: ForcedMovement=Launch exists (ST.cpp:4217) | S | 4 | Original | - |
| DEM-GS-U-5 | The Whole Weight strikes a full circle | The blow lands behind you too. | Greatswords surrounded by the hits they invited. | EXISTS: strike_arc_at_least_degrees 360, read with skill tags (STs.cpp:380-391), RequiredTags Item.Weapon.Greatsword, Element.Demonic, Slot.Ultimate. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence | S | 3 | Original | - |
| DEM-GS-U-6 | The Whole Weight can be released early for what it has gathered, and each unspent second of wind-up returns 30% of its cooldown | Early release becomes a choice. | Greatswords who need the blow now. | PARTIAL: early release exists on Backswing (MinDamagePercent, STs.cpp:850) | S | 3 | Original | - |

**Notes on status, checked in the code**

Read-only draft against `origin/development` f0bc369d3. Paths: `ST.cpp` = `game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp`, `STs.cpp` = `.../CataclysmSkillTemplates.cpp`, `ASC.cpp` = `.../CataclysmAbilitySystemComponent.cpp`, `Proj.cpp` = `.../CataclysmProjectile.cpp`, `Terrain.cpp` = `.../CataclysmTerrain.cpp`.

Notes that apply to every row below:
- **EXISTS** means an EnchantmentEffects row whose RequiredTags are `Item.Weapon.<Type>, Element.Demonic, Slot.<Slot>` (one skill each; see "How a skill-specific enchantment would be built" near the top of this document). Not confirmed: whether `tools/generate_datatables.py` accepts `Item.Weapon.*` in an enchantment's RequiredTags; no shipped row uses it.
- `smite_line_by_hit` (a line in the wearer's facing, Event Value metres long, 2 m wide, sized by a share of the hit) and `smite_nearby_by_hit` are listed in `NEARBY_ACTIONS` (`tools/generate_datatables.py:9056-9086`) and handled in `ASC.cpp` (~7158, 12613); today only PassiveEffects.csv rows use them. A row on `hit_dealt` fires once per enemy struck, so a multi-target skill needs the row's `TriggerCooldown` (about 1 s) to fire once per use.
- `apply_status` may name Bleed, Poison, Disease, Void Splinter, Necrosis, Burn, Madness, Cripple, Weaken, Shred, Stagger, Random Debuff (`APPLY_STATUSES`, `tools/generate_datatables.py:9239`). It cannot lay a pin or a knockdown; `knockdown_seconds` (read with the skill's tags on every landed blow, `ST.cpp:3939`) can.
- `repeat_skill` reaches a skill only if `RepeatsFromARow` passes (`CataclysmTriggeredSkill.cpp:146-150`): no Movement, Aura, Summon, SelfBuff, `ChargeTime`, `Requires`, `HealthCostPercent`. In this batch that leaves out Touch Off and Flashpoint (`Requires=Burning`), every Movement row, every SelfBuff support, Summon Imp and Subjugate. Trap/gadget conversion casts only from the same pool (`ACataclysmMinion::SkillGadgetMayCast`), self buffs allowed. Since 2026-12-23 a trap and a gadget also cast skills with a `Requires`, Echo and six Ultimates that hold or move their user (`AsADeviceCasts`, `HeldAsAnAura`); Trade Places and Under Its Skin stay ordinary skills.
- Generic shipped enchantments that already reach skills in this batch, and so are NOT re-proposed: "+1-4 projectile count" and "ricochet 1-4 times" (Skewer, Malefice, Tether); "Spells pierce through all enemies" (Compel, Malefice); "Your spells leave a zone at the impact point" (every `Type.Spell` row: Quarry, Compel, Hex of Cinders, Malefice, Whisper, Anathema, Vesselstep and Foul Wake state their own ground); the movement path, both-ends explosion, both-ends zone, arrival pull and charges rows (every Movement row); "Charge skills knock down 1-2 s" and "Charge skills leave a zone at the impact point" (Nail Down, Flashpoint, Reel); the heavy 180-degree arc, heavy/support/special/ultimate trap and gadget conversions; "Your ultimate ability applies its effect twice".

---

### Spear

#### Demonic_Spear_Support -- Held Fast (Support, SelfBuff)
What it does now: 10 s buff; 10% more damage per enemy you have pinned; pinned enemies within 12 m are set alight each second.
Built: yes (ScalingSource=Pinned counted at `STs.cpp:3285`; the pinned-burn pulse and its gadget ruling at `STs.cpp:2743-2773`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-SPR-P-1 | While Held Fast lasts, every blow you land pins its target for 1 second | Any weapon hit feeds the per-pin bonus, not only the Spear's pinning skills | Spear melee players who want the bonus without casting Impale first | PARTIAL: `EveryBlow` buff key lays a ForcedMovement on each landed blow (`STs.cpp:2860, 3539`); no stat reaches it | M | 2 | Original | Ravager Every Swing Lands: full-circle blows would pin every enemy around you, filling the bonus in one swing |
| DEM-SPR-P-2 | Held Fast's pulse makes each pinned enemy burst for 30%-50% weapon damage to everything within 3 meters | The once-a-second re-ignite becomes an area hit centred on every pinned enemy | Thicket and Skewer users holding many pins at once | PARTIAL: a burst centred on a target exists for Touch Off's `ConsumeRadius` (`ST.cpp:2426-2430`); the pulse at `STs.cpp:2765` would call it | M | 2 | LE Eruption (skill cast at each impact) | - |
| DEM-SPR-P-3 | Held Fast can be planted on yourself: while it lasts you cannot move, and every enemy that comes within 4 meters of you is pinned and counts for Held Fast | The buff becomes a spot you hold; the pack pins itself by reaching you | Spear players who fight from one spot | PARTIAL: a SelfBuff pulse that acts on enemies around you exists (Coil of Embers, `CataclysmSkillTemplates.cpp:3315`) and a pin is laid through `EveryBlow` (`CataclysmSkillTemplates.cpp:2860`); rooting yourself and pinning on entry are new | M | 2 | Original | - |
| DEM-SPR-P-4 | Held Fast's pulse drags every enemy within 4 meters of a pinned enemy 2 meters toward it | Pinned enemies become anchors that clump the pack each second | Area-damage Spear builds wanting tight groups | PARTIAL: a SelfBuff pulse that shoves exists (Coil of Embers, `STs.cpp:3315`); `UCataclysmSkillEffects::ApplyPull` exists | M | 3 | Original | - |
| DEM-SPR-P-5 | Held Fast plants the spear at your feet: you fight unarmed until you pull it free, enemies pinned within 12 meters of the spear count for it, and each gives 20% more damage instead of 10% | The buff becomes a place you hold rather than a state you carry | Spear players holding a choke point or the middle of a Thicket | PARTIAL: a planted weapon that disarms until pulled free exists (`ACataclysmPlantedWeapon`, `CataclysmPlantedWeapon.h:11-19`; `DisarmsUntilRecalled`, `STs.cpp:1352-1370`, Buried Fire); no stat sets it on a SelfBuff, and the pinned count (`ScalingSource=Pinned`, `STs.cpp:3284-3285`) is read around the caster | M | 2 | Original (Buried Fire); LE Rygar's Fury (give something up) | - |
| DEM-SPR-P-6 | While Held Fast lasts, the pinned enemy with the most health counts as 3 pinned enemies | One pinned elite pays the bonus a whole pack would | Spear players fighting elites and bosses one at a time | PARTIAL: the pinned count is `ScalingSource=Pinned` (`STs.cpp:3284-3285`); weighting one enemy is new | S | 3 | Original | - |
| DEM-SPR-P-7 | Using Held Fast strikes every enemy within 5 meters for 60%-100% weapon damage | Casting the buff is also a point-blank hit | Anyone who casts it in melee | EXISTS: `smite_nearby` on `skill_use`. BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Using Held Fast strikes every enemy within 5 meters for 60%-100% weapon damage". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, the table of the fourteen as built); the proposal said: "Using Held Fast strikes every enemy around you for 60%-100% weapon damage". | S | 4 | Original | - |

#### Demonic_Spear_Heavy -- Impale (Heavy, Strike)
What it does now: thrusts one enemy up to 4 m away, pins it 4 s and sets it alight; pinned target takes 30% more damage.
Built: yes (Pin and its damage taken: `ST.cpp:4268`, `CataclysmSkillEffects.cpp:5643-5695`; MaxTargets=1 at `STs.cpp:448`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-SPR-H-1 | When an enemy pinned by Impale dies, the spear tears free and impales the nearest enemy within 8 meters for the time the pin had left | One Impale keeps pinning through a pack as targets die | Spear players who kill pinned targets fast | PARTIAL: `OnDeath=Leap` buried weapon exists for Projectiles (`BuryInStruck`, `STs.cpp:2411-2460`, `CataclysmBuriedWeapon`); Impale is a Strike | M | 2 | Original (Harrower's leap) | - |
| DEM-SPR-H-2 | Impale can be thrown: the spear flies up to 12 meters into the first enemy, pins it and stays in it; you fight unarmed until the pin ends, then it flies back to your hand through everything between | The heavy thrust becomes a returning javelin | Spear players who want to fight from range | PARTIAL: the pieces exist on other rows: a weapon left in what it struck (`BuryInStruck`, `STs.cpp:2411-2460`, Harrower), a disarm until the weapon comes back (`DisarmsUntilRecalled`, `STs.cpp:1352-1370`) and `Returns` (`BeginReturn`, `Proj.cpp:1095`); Impale is a Strike and no stat changes a row's shape (out of date by 2026-12-13: `strike_thrown_metres` throws a strike, Gravepoint 2026-12-12, and a tag row changes its tags) | L | 1 | LE Shield Throw (thrown, returns); PoE Returning Projectiles | - |
| DEM-SPR-H-3 | Impale's pin binds every enemy within 3 meters of its target to it; they share its pin and its 30% damage taken | One pin holds a small cluster | Area builds that want a held group | PARTIAL: `UCataclysmPinnedLine::BindTogether` binds what one use pinned (`ST.cpp:3514`); spreading the pin to neighbours is new. NOT BUILT: ruled a repeat of Nail Down's built row (DEM-SPR-M-3), which pins up to 3 more enemies, by the coordinating session on 2026-12-21; Impale took DEM-SPR-H-4 instead (`docs/DECISIONS.md`, 2026-12-21, the third batch) | M | 2 | Original | - |
| DEM-SPR-H-4 | Impaling an enemy that is already pinned tears the spear out: it deals 150%-250% weapon damage to everything within 3 meters and ends the pin | Gives a second Impale on the same target a detonation | Players who pin with Thicket or Skewer, then cash in | NEW when proposed. BUILT 2026-12-21 as `strike_tears_out_of_pinned_percent` 150-250 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch13_2026_12_21.py`. Any pin counts, Nail Down's included. The press lands its own blow, which lays no pin on an enemy that was already pinned; then everything within 3 metres of that enemy, itself among them, is struck once, and its pin ends. The tear is an area hit and lays no burn and no pin; an evaded blow tears nothing out and leaves the pin (2026-12-21) | M | 2 | Original (mirrors the Sword's consume) | - |
| DEM-SPR-H-5 | Impale has a 25%-40% chance to lay Madness on its target: held in place, it attacks whatever stands beside it | A pinned enemy fights its own pack | Players who pin a strong enemy inside a group | EXISTS: `apply_status` Madness on `hit_dealt`. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence, as a flat row on `madness_chance` rather than an `apply_status` action, so the chance is the ailment's own, read with the skill's tags | S | 3 | Original | - |
| DEM-SPR-H-6 | Impale lifts a non-boss enemy on the spear and carries it for 4 seconds: enemy projectiles from in front of you strike it instead of you | The pinned enemy becomes a shield you walk behind | Spear players advancing on archers and casters | NEW: nothing carries an enemy along with the player; a carry that moves the pinned enemy with you and takes the projectiles that reach it would be built | L | 2 | Original | - |
| DEM-SPR-H-7 | While Impale's enemy is pinned, its pack within 10 meters comes to free it: they walk to it and attack nothing until they reach it | One pin gathers a pack round a point you chose | Spear players setting up Thicket or Held Fast | PARTIAL: `Taunts` draws enemies onto a minion or deployable (`CataclysmNecromancerArmy.cpp:641`, Effigy); drawing them to an enemy is new | M | 3 | Original (Effigy) | - |

#### Demonic_Spear_Special -- Skewer (Special, Projectile)
What it does now: spear flies 14 m through everything, sets each alight and pins the whole line 4 s; killing one frees the rest.
Built: yes (line bound per projectile at `STs.cpp:1968-1981`; `OnDeath=Release` at `ST.cpp:3512`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-SPR-S-1 | Skewer deals 15%-25% more damage to each enemy for every enemy it has already run through | The back of a long line takes the most | Players who line packs up before throwing | PARTIAL when proposed: `ScalingSource=Pierced` is accepted by the generator and read by nothing (`ST.cpp:2845`). BUILT 2026-12-14 as `projectile_more_damage_per_enemy_pierced` 15-25, counted to five enemies, the coordinating session's cap (the code the same day, #3361) | S | 3 | Original (Carom's per-bounce scaling) | - |
| DEM-SPR-S-2 | Killing one of a skewered line no longer frees the rest: the spear tears through, dealing 100% weapon damage to every enemy still on it | A kill becomes a line-wide hit instead of a release | Players who pick off the weakest in the line | PARTIAL: `OnDeath=Release` is handled at `ST.cpp:3512` / `CataclysmPinnedLine`; a hit on release is a change at that site | M | 2 | Original | - |
| DEM-SPR-S-3 | Skewer carries everything it runs through to where the spear stops, and pins them there in one heap | The line becomes a pile at the far end | Area builds that throw first and slam second | NEW: no projectile moves what it hits along its flight; a carry that follows the projectile would be built | L | 1 | Original | - |
| DEM-SPR-S-4 | While Skewer's line is held, a fence of fire stands between its first and last enemy: nothing else can cross it for the 4 seconds | The skewered line becomes a barrier that splits the pack | Spear players who cut a pack in two | PARTIAL: a line of terrain that blocks movement exists (`Terrain=Wall`, `BuildWall`, `Terrain.cpp:297`, Upthrust); spanning it between two pinned enemies and ending it with the pin is new | M | 3 | Original (Upthrust) | - |
| DEM-SPR-S-5 | While Skewer's line is held, its enemies share one fire: whatever a burn deals to any of them is dealt to each of the others at 50% | Burning one enemy on the line burns the whole line | Burn Spear builds pairing Skewer with Held Fast's re-ignite | NEW: no ailment is shared between enemies; the line itself is already joined (`UCataclysmPinnedLine`, `ST.cpp:3512`) | M | 3 | Original | - |
| DEM-SPR-S-6 | Skewer is thrown a second time from where the first spear stopped, back toward you, for 40% less damage | A crossing second line from the far end | Players who throw into a pack's centre | PARTIAL: a free repeat from another origin exists (`bFreeRepeatHasOrigin` / `CastOrigin`, ruled 2026-10-14); `repeat_skill` cannot set the origin | M | 2 | D4 Blood-bathed Aspect (echo at less damage) | - |
| DEM-SPR-S-7 | Skewer leaves a patch of fire 3 meters across for 3-5 seconds where the spear comes to rest | The far end of every throw burns | Burn builds | EXISTS: `zone_at_impact_seconds` (end of flight, `STs.cpp:2479`; Skewer states no ground). BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Skewer leaves a patch of fire 3 meters across for 3-5 seconds where the spear comes to rest". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, ruling 6); the proposal said: "Skewer leaves a 3 meter pool of fire for 3-5 seconds where the spear comes to rest". | S | 4 | LE Eruption | - |

#### Demonic_Spear_Movement -- Nail Down (Movement, Charge)
What it does now: charges up to 12 m to the enemy nearest the cursor, impales it (pin 3 s, burn) and pulls it in on arrival.
Built: yes, with caveat (it stops at its enemy, by ruling -- DECISIONS.md "stop at their enemy ... unchanged (ruled)" -- so "carrying them to the end of the run" is the arrival Drag at `ST.cpp:4230`, not a carry along the run)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-SPR-M-1 | Nail Down runs its full 12 meters through every enemy in its path, carries them all, and nails them in a heap where you stop | A gap-closer becomes a gather-and-pin | Spear players who want a pile for Thicket or Held Fast | PARTIAL: `PassesThroughEnemies` plus `Drag` does this for Reel (`STs.cpp:5174, 5644`); Nail Down states `MaxTargets=1` and `Requires=Target` | M | 2 | Original (Reel) | - |
| DEM-SPR-M-2 | Where Nail Down stops, a 4 meter thicket of spears rises for 6 seconds, pinning anything that walks in | The arrival leaves a pinning field | Control builds | PARTIAL: `Terrain=Thicket` rider exists (`LeaveTerrainAlong`, `ST.cpp:4526-4592`; entry pin `Terrain.cpp:392`); no stat | M | 2 | PoE Earthshatter enchant (fissures on impact) | - |
| DEM-SPR-M-3 | Nail Down becomes a vault: you leap onto the nearest enemy to your cursor within 12 meters, passing over everything between, and come down spear first, pinning it and up to 3 more enemies within 1.5 meters of it for 3 seconds | A ground charge becomes a leap that lands on its target | Spear players who want to clear obstacles and land in a pack | PARTIAL when proposed: `Mode=Leap` exists (Crater; mode switch `STs.cpp:4537-4556`) and so does the `Requires=Target` destination (`STs.cpp:4683`); no stat changes a row's mode (out of date by 2026-12-13: the `shape_mode_` stats change it, `UCataclysmShapeParamRows`, and `movement_ploughs` and `movement_throws_the_weapon` change how a leap is delivered). BUILT 2026-12-14 as `shape_mode_leap` 1 and `shape_max_targets` 3; the landing strikes the skill's own 1.5 meter Radius, so the sentence says 1.5 meters and not 2, and `Requires=Target` sends the leap to the enemy nearest the cursor | M | 2 | Original (Crater) | - |
| DEM-SPR-M-4 | Nail Down leashes its enemy to you: for 4 seconds after the impale it is dragged after you wherever you move, never more than 3 meters away, and every enemy it is dragged into takes 40% weapon damage with 100% burn chance | The impaled enemy becomes something you swing through the pack | Spear players who keep moving | PARTIAL: a line that binds two actors and drags one exists (`ACataclysmTether`, `CataclysmTether.h:39`, dragging at `CataclysmTether.cpp:207`); binding it to Nail Down's impale is new. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 2 | Original | - |
| DEM-SPR-M-5 | Nail Down deals 8% more damage and pins 0.2 seconds longer for every meter it runs before it reaches its enemy | The charge pays most when opened from as far as possible | Spear players who open fights from range | PARTIAL: `ScalingSource=Meter` is read (`ST.cpp:2725`, Headlong Charge); Nail Down states none, no stat sets one, and the pin length has no stat | S | 3 | Original (Headlong Charge) | - |
| DEM-SPR-M-6 | Nail Down nails you to your enemy: for its 3 seconds neither of you can be moved or knocked down, and you take 30% less damage from every other enemy | The gap-closer becomes a held duel inside a crowd | Spear players holding one elite in the middle of its pack | PARTIAL: immunity to being moved exists for Ravager Unstoppable (`CataclysmSkillEffects.cpp:5182, 5606`); laying it for a skill's time is new | M | 3 | Original | - |

#### Demonic_Spear_Ultimate -- Thicket (Ultimate, Strike)
What it does now: 12 m spear eruption for 400%, pins all 6 s; the spears stand 12 s and pin anything that walks in.
Built: yes (`Terrain=Thicket`, pin on entry at `Terrain.cpp:392-404`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-SPR-U-1 | For 12 seconds after Thicket, a 4 meter patch of spears rises under a random enemy within 12 meters every second, pinning it and rolling 100% burn chance on it | The ultimate keeps finding new targets | Spear players fighting moving packs | NEW: a timed placement exists for Projectile racks (`ThrowsRepeatedly`, `STs.cpp:2075-2078`), not for terrain. Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | M | 1 | D4 Aspect of Frozen Orbit (lingering repeats) | - |
| DEM-SPR-U-2 | Thicket's standing spears stop enemy projectiles: anything fired into the field strikes a spear and is lost | The field shelters you from archers and casters | Spear players fighting ranged packs from inside their Thicket | PARTIAL: wall terrain stops projectiles (`BuildWall`, `Terrain.cpp:297`, Upthrust); the Thicket case only pins on entry (`Terrain.cpp:392-404`) | M | 3 | Original (Upthrust) | - |
| DEM-SPR-U-3 | For Thicket's 12 seconds, your basic attack pulls a spear from the field and throws it at the aimed enemy for 80% weapon damage, pinning it for 2 seconds; the field shrinks by 1 meter with each | The field becomes ammunition, spent from range | Spear players who step out of the field and fight from its edge | NEW: terrain is not spent by the player; a basic attack replaced by a throw while the terrain stands would be built | M | 2 | Original | - |
| DEM-SPR-U-4 | Thicket rises at the aimed point up to 15 meters away instead of around you | A ranged ultimate | Spear players who stay back | PARTIAL: a cast origin other than the caster exists (`CastOrigin`, ruled 2026-10-14); no stat sets it | M | 3 | Original | - |
| DEM-SPR-U-5 | Thicket rises as a 30 meter long, 4 meter wide wall of spears in the direction you face | A line ultimate for corridors | Corridor and bridge fighters | PARTIAL when proposed: line-shaped terrain exists (`Terrain=Wall`, `BuildWall`, `Terrain.cpp:297`; line search `Terrain.cpp:374`). BUILT 2026-12-18 as `terrain_thicket_line_metres` 30 (the code 2026-12-18): the thicket is laid as a line 30 m from end to end the way the user faces, 2 m either side of it, instead of the 12 m circle; the strike's own 12 m blow is unchanged (approved by the coordinating session 2026-12-18). `Terrain=Wall` was checked first and is not enough: a wall pins nothing and stops the player's own shots | M | 3 | Original | - |
| DEM-SPR-U-6 | Thicket walks with you: for its 12 seconds the spears rise ahead of you and sink behind, keeping the field around you | The ultimate becomes a moving palisade you push through a floor | Spear players who keep moving rather than holding ground | PARTIAL: a ground zone can follow its owner (`zone_follows_owner_percent`, `ST.cpp:4857`); terrain is placed once (`LeaveTerrainAlong`, `ST.cpp:4526-4592`) | M | 2 | D4 Gravitational Aspect (changed path) | - |

---

### Staff

#### Demonic_Staff_Support -- Quarry (Support, Debuff)
What it does now: marks one enemy 12 s; every commanded creature attacks it at 30% more attack speed; mark jumps on death.
Built: yes (`UCataclysmCommand::QuarryOf`, `CataclysmCommand.cpp:383`; `Debuff_Quarry` in StatusEffects.csv; `OnDeath=SpreadDebuff`, `ST.cpp:2158`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-STF-P-1 | Marking a quarry brings every creature you command to its side at once | The pack arrives instantly instead of running | Ritualists with slow or far-off minions | NEW when proposed: no skill moves every minion; Vesselstep moves one (`Mode=Swap`, `STs.cpp:4543`). BUILT 2026-12-19 as `quarry_brings_commanded` 1 (the code 2026-12-18); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py` | M | 2 | Original | - |
| DEM-STF-P-2 | When your quarry dies it explodes for 10% of its maximum health for each of your minions that struck it, to everything within 4 meters | Big packs turn each kill into an area blast | Large-army Ritualists | PARTIAL: `OnDeath=Burst` (% of maximum health) exists (`CataclysmWoundBurst.cpp:42`); a per-minion count does not | M | 2 | Original | Ritualist Bound Servants / Hollow Crown: also scale per minion, so a big army multiplies this twice |
| DEM-STF-P-3 | Each time your quarry's mark jumps, your minions' attack speed bonus against it rises by 10%, with no limit | The mark grows stronger the longer it chains | Ritualists clearing packs one target at a time | PARTIAL: the jump exists (`OnDeath=SpreadDebuff`); the bonus is the fixed 30 in `Debuff_Quarry` | M | 3 | PoE Cleave of Rage (grows with use) | - |
| DEM-STF-P-4 | Your minions' hits on your quarry have 100% Shred chance | The pack strips the quarry's resistance as it fights | Ritualists who finish quarries themselves | PARTIAL: `apply_status` Shred on the `minion_hit` event exists; no condition asks "target is your quarry". A minion's own chance: the player's chances do not cross to a minion's blow (`CataclysmMinion.cpp:272-278`, #899). | S | 3 | Original | - |
| DEM-STF-P-5 | Quarry also lays Madness on its target for 3 seconds: it turns on its own pack while yours closes in | The mark also breaks up the enemy group | Ritualists with few minions | PARTIAL: a Debuff with two effects exists (Anathema `Effect=Shred, Madness`); an enchantment cannot add one | S | 3 | Original | - |
| DEM-STF-P-6 | When your quarry dies, the mark jumps to the 2 nearest enemies within 8 meters and your minions split between them | One mark forks into two | Ritualists with big armies | PARTIAL: the jump goes to one (`CataclysmCurseSpread`); `QuarryOf` returns one quarry per commander (`CataclysmCommand.cpp:383`) | M | 3 | PoE Fork | - |

#### Demonic_Staff_Heavy -- Compel (Heavy, Projectile)
What it does now: instant 14 m hellfire lance (Speed=0) at one enemy, burns it; every commanded creature strikes it at once.
Built: yes (`CommandStrike`, `OrderEveryCommandedStrikeOn` `ST.cpp:2312`; `STs.cpp:603, 2652`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-STF-H-1 | Compel can be held for up to 3 seconds: each second held, everything you command strikes its target again, and you cannot move | A one-shot order becomes a channelled barrage | Ritualists killing elites and bosses | PARTIAL: a timed repeat exists for Projectile racks (`Count`+`Interval`, `STs.cpp:2075-2078`) and Strike pulses (`STs.cpp:355-375`); no stat sets them and a Speed=0 rack is untested | M | 1 | Original | Ritualist Set the Pack On: 3% more minion damage per minion on every repeated strike; large armies multiply hard |
| DEM-STF-H-2 | Compel's lance arcs on to 2-3 more enemies within 6 meters, and your minions split their strike between all of them | One order hits several targets | Ritualists in packs | PARTIAL when proposed. BUILT 2026-12-21 as `projectile_arcs_on_to` 2-3 and `projectile_arcs_on_metres` 6 (the code 2026-12-21); its two workbook rows were written 2026-12-22 by `tools/apply_code_built_rows_batch14_2026_12_22.py`. From the first enemy struck to the nearest not yet struck within 6 meters, and on from that one, at full damage and with the burn. Your creatures are dealt out one after the other among everyone the lance struck, passing over one that has died. With nobody at the aimed point nothing arcs and nobody is ordered (2026-12-21) | M | 2 | PoE Chain; TLI Web of Lightning | - |
| DEM-STF-H-3 | Compel also carries you: you appear beside its target and strike it for 100% weapon damage with your minions | The caster joins the order | Battle-mage Staff players | NEW: no skill moves the caster to a lance's target | M | 2 | Original | - |
| DEM-STF-H-4 | Compel hauls its target along the lance to 3 meters in front of you, where everything you command strikes it | The order brings the enemy to your guard, not your guard to it | Ritualists whose army stands around them | PARTIAL: `ForcedMovement=Pull` toward the caster exists (`ST.cpp:4230-4235`, The Gathering); Compel states none and no stat adds one. NOT BUILT: a second pull to your feet beside Anathema's (DEM-WND-U-3), struck by the coordinating session on 2026-12-14 under the owner's 2026-12-03 direction against repeats | S | 3 | Original | - |
| DEM-STF-H-5 | Compel spends a creature: the creature you command nearest its target is consumed into the lance, adding 30% of that creature's maximum health to the hit | Minions become ammunition for one large hit | Ritualists whose army refills itself | PARTIAL: destroying your own minions exists (`DetonatesOwnMinions`, `ST.cpp:2191-2310`, Grave Return); adding a share of its health to the hit is new | M | 2 | Original | Ritualist Every One Bursts and Press-Ganged: the spent creature also bursts and is replaced, so the price mostly disappears |
| DEM-STF-H-6 | Compel can be cast through a creature you command: the lance starts from the one nearest your aim and reaches 14 meters from where it stands | Your army becomes firing points spread across the floor | Ritualists who keep themselves far back | PARTIAL when proposed: a use cast from another origin exists (`CastOrigin`, `ST.cpp:3008-3014`, ruled 2026-10-14); no stat sets the origin to a minion. BUILT 2026-12-18 as `projectile_cast_through_commanded` 1 (the code 2026-12-18): the lance is cast from the living commanded creature nearest the aim, at any distance from the player, and reaches 14 m from it; with nothing commanded it is cast from the player | M | 3 | Original | - |

#### Demonic_Staff_Special -- Summon Imp (Special, Summon)
What it does now: summons one lesser imp for 20 s that attacks the nearest enemy and burns; reserves 10 Fervour.
Built: yes (`Minions=Imp:1`, MinionTypes.csv `Imp`; imp also read by `UCataclysmRisenImps` from this row)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-STF-S-1 | Summon Imp tears out 2 imps at once, each lasting 12 seconds | Two short-lived imps per cast | Ritualists building numbers | PARTIAL when proposed: `Count` on a Summon (`Shape.cpp:525`) has no stat. BUILT 2026-12-14 as `shape_count` 1 and `shape_duration` 40% less; Ritualist's risen imps take Summon Imp's duration rows by design, so they last 12 seconds too | S | 3 | PoE helmet enchant (+1 of a skill's count) | Ritualist Crowned: each imp reserves 5 less, so twice as many fit |
| DEM-STF-S-2 | Your imps are permanent: they stay until destroyed, but Summon Imp's cooldown is 10 seconds longer | Imps become a standing army | Ritualists who want a permanent pack | PARTIAL: `Permanent` key exists on Summon rows (`STs.cpp:155`, `CataclysmNecromancerArmy.cpp:493-570`); no stat | S | 2 | Original (Barrow Guard, Bone Choir) | Ritualist A Second Self: the longest-held minion becomes your equal, so a permanent imp would hold that role all floor |
| DEM-STF-S-3 | An imp that kills an enemy tears a second imp out of the corpse for 8 seconds | Imps multiply in fights | Swarm Ritualists | PARTIAL: `minion_kill_spawns_minion` exists but is asked with no tags (`STs.cpp:6555-6565`), so it cannot be scoped to Summon Imp | S | 2 | Original | Ritualist The Swarm: kills already summon a minion where they fall; together, two per kill |
| DEM-STF-S-4 | Your imps hurl firebolts from 8 meters instead of clawing in melee | Ranged imps that stay out of melee | Ritualists who kite | PARTIAL: minions come from MinionTypes.csv; a ranged imp row would be data, but the `Minions` key cannot be changed by an enchantment | M | 3 | LE Spine of Malatros (replace a skill's summons) | - |
| DEM-STF-S-5 | Your imps taunt every enemy within 6 meters for 2 seconds when they arrive | Imps pull attention off you | Low-life Masochists and casters | PARTIAL: `Taunts` exists for Summon minions (`CataclysmNecromancerArmy.cpp:641`); no stat | S | 4 | Original (Effigy) | - |
| DEM-STF-S-6 | Summon Imp is thrown: the imp lands at the aimed point up to 12 meters away and bursts for 80% weapon damage in 3 meters as it arrives | The summon is also a ranged hit | Staff players who want the summon to open fights | NEW: an arrival blast on a summon; I did not check whether placement at the aim exists. BUILT 2026-12-13 as `summon_thrown_metres` 12 and `summon_arrival_damage_percent` 80: the imp is lobbed to the aimed point, an aim further out held to 12 m, and drawn in flight; when it lands it rises there and its burst strikes every enemy within the row's 3 m, widened by area of effect, at 80% weapon damage priced as minion damage (ruled: the burst waits for the landing). An aim at the caster's own feet raises it at once with no flight | M | 3 | Original | Ritualist Every One Bursts: an imp then bursts both arriving and dying |
| DEM-STF-S-7 | Your imps leap onto the first enemy they attack, knocking it down for 1 second | Imps open with crowd control | Ritualists with large imp counts | NEW: minions have no leap-on-attack | M | 4 | Original | - |

#### Demonic_Staff_Movement -- Vesselstep (Movement, Swap)
What it does now: trade places with a commanded creature within 14 m; fire bursts at both points and burns 4 s.
Built: yes (`Mode=Swap`, `STs.cpp:4543, 4810`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-STF-M-1 | Vesselstep detonates the creature you trade with for 20% of its maximum health in 4 meters, then summons it again where it stood | The swap partner becomes a bomb that comes back | Ritualists with imps | PARTIAL: `Detonates` explodes own minions (`DetonatesOwnMinions`, `ST.cpp:2191-2310`; Grave Return); no stat, and re-summon is new | M | 2 | Original | Ritualist Every One Bursts: the minion's own death burst fires as well, doubling the blast |
| DEM-STF-M-2 | Vesselstep can trade places with an enemy: it is knocked down for 1 second where you stood, and Vesselstep rolls 100% burn chance on it | A movement skill that relocates enemies | Staff players without minions out | PARTIAL: the swap exists for own creatures (`STs.cpp:4543`); an enemy target needs a `Requires=Target`-style search (`STs.cpp:4686-4713`). Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. NOT BUILT: set aside by the coordinating session on 2026-12-18 as a repeat of a built row (`docs/DECISIONS.md`, 2026-12-18, Demonic's third delivery batch) | M | 2 | Original | - |
| DEM-STF-M-3 | With no creature to trade with, Vesselstep summons an imp at the aimed point and trades with it | The skill always works | Wand-and-Staff Ritualists early in a floor | PARTIAL: the imp is read from Summon Imp's row by `UCataclysmRisenImps`; summoning it from another skill is new | M | 2 | Original | - |
| DEM-STF-M-4 | Vesselstep brings every creature within 10 meters of you to your arrival point | The army moves with you | Ritualists with large armies | NEW: no skill moves several minions. NOT BUILT: set aside by the coordinating session on 2026-12-19 as a Demonic repeat of Quarry's row that brings every creature the player commands (`docs/DECISIONS.md`, 2026-12-19, Demonic's fifth delivery batch) | M | 3 | Original | - |
| DEM-STF-M-5 | The creature you trade with is healed to full and every enemy within 6 meters attacks it for 3 seconds | The swap becomes a rescue and a decoy | Ritualists protecting a thrall | PARTIAL: `Taunts` exists for minions (`CataclysmNecromancerArmy.cpp:641`); the heal is new | M | 3 | Original | - |
| DEM-STF-M-6 | Vesselstep's burning ground follows the creature you traded with for its 4 seconds | The fire travels with the minion into the fight | Burn Ritualists | PARTIAL when proposed. BUILT 2026-12-21 as `swap_ground_follows_partner` 1 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. The ground left where you stood, which is where the creature now stands, stays under it wherever it goes and stops where it was if it dies; the ground at your own arrival stays, as before (2026-12-21) | S | 4 | Original | - |

#### Demonic_Staff_Ultimate -- Subjugate (Ultimate, Summon)
What it does now: 300% blow at one enemy; if left below 50% it is taken permanently as a thrall (bosses refused), reserving 30 Fervour.
Built: yes (`Possess`, `STs.cpp:150, 6294, 6339`; `HealthThresholdPercent=50`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-STF-U-1 | Subjugate takes every enemy within 4 meters of its target that the blow also leaves below half health | One cast can take several thralls | Thrall-army Ritualists | PARTIAL: `MaxTargets=1` and the take are per target (`STs.cpp:6294-6339`); no stat lifts the count | M | 1 | Original | Ritualist Crowned and Hollow Crown: cheaper reserves fit more thralls, each giving 4% more damage |
| DEM-STF-U-2 | Subjugate can take a boss for 10 seconds; the boss then breaks free at the health it has | A boss fights for you briefly | Boss-killing Ritualists | PARTIAL: `Possess` exists; the boss refusal is a guard in the take path (`STs.cpp:6294`); a timed release is new | M | 1 | Original | - |
| DEM-STF-U-3 | Subjugate's threshold is 70% health instead of half | Takes enemies after a lighter blow | Ritualists taking tough elites | PARTIAL: `HealthThresholdPercent` key has no stat | S | 3 | Original | Ritualist Dominion sets 65%: decide whether this adds to it or the higher figure wins |
| DEM-STF-U-4 | When you take a new thrall, your oldest thrall is sacrificed: it explodes for 30% of its maximum health in 5 meters | Rotating thralls is a damage source | Ritualists with a full Fervour pool | NEW: no thrall replacement exists | M | 2 | Original | - |
| DEM-STF-U-5 | For 8 seconds after Subjugate takes it, a thrall is still counted one of its old pack: they do not attack it while it strikes them | A taken enemy fights from inside its own pack | Ritualists who take thralls in the middle of packs | NEW when proposed: enemies choose targets with no rule to ignore one of your minions; `Untargetable` is laid on the player only (`STs.cpp:4881-4883`). BUILT 2026-12-19 as `thrall_ignored_by_old_pack_seconds` 8 (the code 2026-12-19): a creature Subjugate takes is stamped for 8 seconds, and while the stamp runs a monster of its old pack passes over it when choosing a target; a creature spawned with no pack is passed over by every monster; a taunt still outranks it, and monsters' area blows still reach it (ruled by the coordinating session 2026-12-19) | M | 3 | Original | - |
| DEM-STF-U-6 | Your first thrall reserves no Fervour, but each thrall lasts only 30 seconds | A free, temporary thrall | Ritualists short on Fervour | PARTIAL: `FervourReserve` and a summon `Duration` are row keys with no stat | S | 3 | LE Ravager's Dart (limited but cheaper) | - |

---

### Sword

#### Demonic_Sword_Support -- Ashen Edge (Support, SelfBuff)
What it does now: 10 s; consuming an enemy's burn also sets alight everything within 4 m of it.
Built: yes (held consume spread radius, `ST.cpp:2426-2430, 2622-2626`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-SW-P-1 | While Ashen Edge lasts, every third hit you land on a burning enemy consumes its fire for 50% more damage | Every attack becomes a consumer, not only Quench and Touch Off | Fast-hitting Sword builds | PARTIAL when proposed. BUILT 2026-12-21 as `buff_third_burning_hit_consumes_more_percent` 50 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. One count runs across every enemy while the buff lasts, your own skills, basic attacks and projectiles counting, those that put the fire out themselves included, and damage over time, aura pulses, retaliation, minions, gadgets and traps not, except that under Conduit the blows of your minions, gadgets and taken enemies count as yours; the third hit deals the 50% more, puts that enemy's fire out, and sets alight enemies near it as any fire consumed under Ashen Edge does, and the count starts again (2026-12-21) | M | 2 | Original | - |
| DEM-SW-P-2 | While Ashen Edge lasts, a burn it spreads that is later consumed spreads again, up to 3 times | Fire chains across a pack consume by consume | Consume Sword builds | PARTIAL: `SpreadFireAround` exists (`ST.cpp:2504-2590`); a generation count does not | M | 2 | PoE Chain; TLI Web of Lightning | - |
| DEM-SW-P-3 | Ashen Edge hones on you: using it sets you alight for its 10 seconds, and while you burn every blow you land has 100% burn chance | You carry the fire, so every swing feeds the next consume | Masochist Sword players who want debuffs on themselves | PARTIAL: `apply_status_to_self` exists but hangs only on `hit_taken`, `critical_strike`, `every_seconds`, `skill_end`, `dot_applied` (`tools/generate_datatables.py:9329-9335`); `EveryBlow` lays a buff's ailment on each landed blow (`STs.cpp:2860, 3539`). Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 2 | Original | Masochist Doctrine of Pain, Flagellant, Vessel of Plagues: the burn on you counts as a debuff, and Vessel of Plagues makes it last 50% longer |
| DEM-SW-P-4 | Ashen Edge can be thrown: the burning edge spins at the aimed point up to 10 meters away for its 10 seconds, rolling 100% burn chance on everything within 3 meters, and a burn you consume within 4 meters of it spreads its fire | The buff becomes a placed, spinning blade you fight beside | Sword players who fight around one point | PARTIAL: a support buff pulsing around another point exists for the gadget conversion (`STs.cpp:3286-3287`, ruled S13); a thrown edge that burns on its own is new, and differs from the generic gadget row in being thrown and burning. Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | M | 2 | D4 Aspect of Frozen Orbit (stays in place) | - |
| DEM-SW-P-5 | While Ashen Edge lasts, an enemy whose burn you consume is left as ash for 4 seconds: it cannot be set alight, and takes 25% more damage from your blows | Forces the next consume onto a fresh target | Consume Sword builds working through a pack | NEW: no status stops a burn being laid | M | 3 | Original | - |
| DEM-SW-P-6 | Ashen Edge lasts 1 second longer for every burn you consume while it runs, with no limit | The buff runs as long as you keep consuming | Consume Sword builds | PARTIAL: `DurationPer` exists (Butcher's Heat, `STs.cpp:3217`); a consume source for it does not | S | 2 | Original (Butcher's Heat) | - |

#### Demonic_Sword_Heavy -- Quench (Heavy, Strike)
What it does now: 90-degree 3 m cut; burning enemies have their fire consumed for 50% more damage; the arc is set alight again.
Built: yes (`ConsumeBurn`, `ScalingSource=Consume`, `ST.cpp:2696-2851`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-SW-H-1 | Quench cuts twice: a second cut follows for 60% of the damage | Every Quench strikes twice | Consume Sword builds | EXISTS: `repeat_skill` on `skill_use` with `DamageShare` 60 (Quench is in the repeat pool); the shipped heavy repeat needs 2 s stationary. BUILT in #2882's first five (2026-12-04) with this sentence. The pool's sentence added "and consumes the fire the first one set"; the built row leaves that clause out, because the repeat is a whole Quench and no test checks what the second cut finds left to consume | S | 2 | D4 Blood-bathed Aspect | Ravager Follow Through: a kill repeats it again, three cuts |
| DEM-SW-H-2 | Quench also consumes every burn within 6 meters of what it hits, and each one consumed adds 10% to the cut | The cut reaches past its arc to cash in the field | Players who spread burns widely | PARTIAL: `ScalingSource=Consumed` counts simultaneous consumes (Extinction, `ST.cpp:2696-2851`); consuming outside the arc is new | M | 2 | Original | - |
| DEM-SW-H-3 | A burn Quench consumes leaves an ember on the enemy: your next Quench on it within 4 seconds deals 100% more damage | Rewards hitting the same enemy twice | Single-target Sword builds | NEW: a marker status set by a consume | M | 3 | Original | - |
| DEM-SW-H-4 | Quench pulls every burning enemy within 6 meters into its arc before it lands | The cut gathers its own targets | Burn spreaders | PARTIAL: `ApplyPull` exists; a pull before a Strike resolves does not | M | 3 | Original | - |
| DEM-SW-H-5 | Quench cuts a full circle around you, but deals 20% less damage | All-round consume | Players surrounded by burning enemies | EXISTS: `melee_arc_full_circle` with an `attack_damage` "more" of -20. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence | S | 4 | Original | - |
| DEM-SW-H-6 | Quench parries: an enemy melee blow that lands while the cut is drawn is turned aside, and Quench rolls 100% burn chance on its attacker and consumes any fire it then has at once | Timed against a swing, the cut is also a defence | Sword players who duel elites | NEW: no Strike has a block window; blocking exists for shields only (`StoresBlockedDamage`, `STs.cpp:3842-3869`). Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | M | 2 | Original | - |

#### Demonic_Sword_Special -- Touch Off (Special, Strike)
What it does now: consumes every burning enemy within 8 m; each bursts for damage in 3 m, setting alight what it catches. Needs a burning enemy.
Built: yes (`ConsumeRadius` burst, `ST.cpp:2426-2430`; `Requires=Burning`, `ST.cpp:1419`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-SW-S-1 | Touch Off's bursts set one another off: a burning enemy caught in a burst is consumed in turn, up to 3 links | A chain reaction through a pack | Burn-spreading Sword builds | PARTIAL: the burst exists (`ST.cpp:2426`); a burst that consumes is new at that site | M | 1 | PoE Chain (chain reaction) | - |
| DEM-SW-S-2 | Touch Off no longer needs a burning enemy: with none in reach it rolls 100% burn chance on everything within 8 meters instead | The skill is never dead on the key | Sword players without other burn sources | PARTIAL: `Requires=Burning` is checked in `RequirementsAreMet` (`ST.cpp:1419`); a fallback is new. Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | S | 3 | Original | - |
| DEM-SW-S-3 | Each of Touch Off's bursts is 10% larger and stronger for every second its burn had left | Touch Off pays most right after a pack is set alight | Sword players who ignite, then cash in at once | PARTIAL: the consume burst exists (`ConsumeRadius`, `ST.cpp:2426-2430`); reading the consumed burn's time left is new | S | 3 | PoE Cleave of Rage (size grows with a resource) | - |
| DEM-SW-S-4 | Touch Off marks rather than bursts: each consumed enemy bursts for 150% more when you next hit it within 4 seconds | Delayed detonation on your choice of target | Single-target hitters | NEW: a delayed burst held on the enemy | M | 2 | PoE Lightning Arrow of Electrocution (lingering payoff) | - |
| DEM-SW-S-5 | Each of Touch Off's bursts throws a burning shard at the nearest enemy outside it, for 50% of the burst | Bursts reach enemies outside the 8 meters | Players fighting spread-out packs | NEW: no burst spawns a projectile | M | 2 | Ngamahu's Flame (Molten Burst projectiles); LE Eruption | - |
| DEM-SW-S-6 | Touch Off's bursts are thrown away from you: each one fires a 6 meter cone pointing away from you instead of a 3 meter circle | The fire is pushed outward into the next pack | Sword players fighting a pack ringed by others | NEW when proposed: the consume burst is a circle around the enemy (`ST.cpp:2426-2430`); a cone at a target is new. BUILT 2026-12-19 as `consume_spread_cone_metres` 6 (the code 2026-12-19): each burst is a 6 m cone, 60 degrees wide, from the consumed enemy, pointing along the line from the cast origin through it; the burst's damage and its fire both follow the cone, and an enemy takes one burst a use unless the skill can shotgun (ruled by the coordinating session 2026-12-19) | M | 3 | Original | - |

#### Demonic_Sword_Movement -- Flashpoint (Movement, Charge)
What it does now: darts to the burning enemy nearest the cursor within 14 m, consumes its fire on arrival for a 3 m burst. Needs a burning enemy.
Built: yes (`Requires=Burning` destination, `STs.cpp:4683-4713`; `ConsumeBurn`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-SW-M-1 | Flashpoint carries on through enemies to the next burning enemy within 8 meters, 2-3 more times, bursting at each | One cast hops through a burning pack | Burn-spread Sword builds | PARTIAL when proposed. BUILT 2026-12-21 as `movement_leap_chain_reach_metres` 8 and `movement_leap_chain_leaps` 2-3, Savage Leap's two stats, which now also reach a charge that arrives once (the code 2026-12-21); its two workbook rows were written 2026-12-21 by `tools/apply_code_built_rows_batch13_2026_12_21.py`. The sentence had no "through enemies" when proposed; it was added because the added darts pass through enemy bodies and the design says a charge does not. After the first burst it darts to the nearest burning enemy within 8 metres of you that no burst of this use has struck, through the bodies between, and bursts as the first dart does, at full damage along the line it ran; it stops when there is none. One cooldown and one mana cost (2026-12-21) | M | 1 | LE Shield Throw (ricochets) | - |
| DEM-SW-M-2 | Killing an enemy with Flashpoint's burst resets Flashpoint's cooldown | Kills chain dashes | Fast-clearing Sword builds | EXISTS: `cooldown_reset_event_skill` on `kill`, value 100. BUILT in #2882's first five (2026-12-04), under `killing_blow_was_a_hit`, so a kill by Flashpoint's burn tick does not reset it | S | 2 | Emberhaul's `RefundsCooldown`; LE Focused Campaign | Masochist Carnage: kills above 75 Fervour stack it; chained dashes stack it quickly |
| DEM-SW-M-3 | Flashpoint can be used without moving: a spark darts to the burning enemy in your place and its burst goes off there | The dash becomes a ranged detonation that keeps you where you stand | Sword players who stay out of melee | PARTIAL: the burning-target search exists (`Requires=Burning`, `STs.cpp:4683`); a consume burst centred on an enemy exists (`ConsumeRadius`, `ST.cpp:2426-2430`); a Movement row that does not move its user is new | M | 3 | Original | - |
| DEM-SW-M-4 | Flashpoint consumes every burning enemy it passes on the way, each bursting in 3 meters | Aiming through a burning pack fires a row of bursts | Sword players who line burning enemies up | PARTIAL: hits along a Charge path exist (`movement_path_damage_percent`, `STs.cpp:4334`); a consume per enemy on the path is new. NOT BUILT: covered by the skill itself, whose blow already takes every enemy within 3 metres of the whole line it ran and puts out the fires it finds there; ruled by the coordinating session on 2026-12-21 | M | 2 | LE Eruption (skill at each impact) | - |
| DEM-SW-M-5 | Flashpoint's burst no longer consumes the burn: the fire stays, and the burst deals 40% less damage | Keeps the fire for Extinction or Touch Off | Players saving burns for a bigger consumer | PARTIAL: `ConsumeBurn` is a row flag with no stat | S | 4 | LE Rygar's Fury (give something up) | - |
| DEM-SW-M-6 | Flashpoint's burst is thrown forward: a 120 degree, 5 meter arc in the direction you darted instead of a 3 meter circle | Momentum carries the fire into the enemies behind your target | Sword players darting into the front of a pack | PARTIAL: arc shapes exist on Strikes (`Angle`, `ArcDegrees`, `STs.cpp:394`); a Movement's arrival burst is a circle | M | 3 | Original | - |

#### Demonic_Sword_Ultimate -- Extinction (Ultimate, Strike)
What it does now: consumes every burn within 15 m for 350%, +15% per other enemy consumed (cap 500%); survivors set alight again.
Built: yes (`ScalingSource=Consumed`, `MaxDamagePercent`, `ST.cpp:2696-2851`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-SW-U-1 | Extinction follows the fire: any burning enemy within 6 meters of a consumed one is consumed too, however far from you | Reach is set by how far the fire has spread | Burn-spreading builds | PARTIAL: the consume and `SpreadFireAround` exist; a search outward from each consumed enemy is new | M | 1 | PoE Chain | - |
| DEM-SW-U-2 | Extinction becomes a 3 second channel: every 0.5 seconds it consumes every burn within 15 meters, and you cannot move | Re-ignite and consume loop for three seconds | Stand-and-fight Sword builds | PARTIAL: `Duration`+`Interval` pulses exist for Strikes (`STs.cpp:355-375`); no stat sets them | M | 2 | Original | Ritualist Ritual Focus: standing still costs no mana and gives 30% increased area |
| DEM-SW-U-3 | Extinction drags every enemy it consumes to your feet before they burn out | A gather plus a nuke | Melee Sword builds | PARTIAL: `ForcedMovement=Pull` exists (The Gathering, `ST.cpp:4230`); no stat | M | 2 | Original | - |
| DEM-SW-U-4 | Extinction leaves no fire behind: instead of re-igniting, everything it hits is stunned for 2 seconds | Trades the follow-up burn for control | Players who want a safe ultimate | PARTIAL: `ApplyStunTo` exists (`ST.cpp:3811`); dropping the re-ignite is a row change | S | 3 | TLI Wind Barrier (removes part of the skill) | - |
| DEM-SW-U-5 | Extinction puts every fire out into one enemy: the burning enemy with the most health takes the hit of every burn consumed, and the others take none | The pack's fires become one hit on its strongest member | Sword players killing elites and bosses inside burning packs | PARTIAL when proposed: `ScalingSource=Consumed` counts the consumes (`ST.cpp:2772`); sending them all to one target is new. BUILT 2026-12-19 as `consumed_into_one_enemy` 1 (the code 2026-12-18); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py` | M | 2 | Original | - |
| DEM-SW-U-6 | Extinction also puts out every burning patch of ground within 15 meters and any burn on you, and each counts as another enemy consumed for its 15% | Every fire on the floor feeds the count, not only enemies | Sword players who stack burning ground or burn themselves | PARTIAL: the count is `ScalingSource=Consumed` (`ST.cpp:2772`); consuming a ground zone (`ACataclysmGroundZone`) or a burn on the player is new | M | 3 | Original | - |

---

### Wand

#### Demonic_Wand_Support -- Hex of Cinders (Support, Debuff)
What it does now: lays Shred on one enemy within 12 m for 6 s; if it is burning, sets alight everything within 4 m of it.
Built: yes (`SpreadWhen=Burning`, `STs.cpp:8195-8207`, `SpreadFireAround` `ST.cpp:2504`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-WND-P-1 | A hexed enemy that is set alight again bursts: the hex and the fire pass to everything within 4 meters | The hex spreads itself through a burning pack | Wand burn builds | NEW: no effect reacts to a re-ignite | M | 1 | Original | Ritualist starting node and Open Channel: every enemy dying hexed raises 1-2 imps; a self-spreading curse floods the reserve |
| DEM-WND-P-2 | Hex of Cinders is thrown as a bolt that ricochets to 2 more enemies, hexing each | One cast, three hexes | Wand players in packs | NEW: a Debuff has no projectile; Malefice's bolt and `GlanceOnwardFrom` (`Proj.cpp:1052`) exist on the Projectile shape. NOT BUILT: set aside by the coordinating session on 2026-12-19 as a Demonic repeat of Malefice's DEM-WND-H-2 (`docs/DECISIONS.md`, 2026-12-19, Demonic's fourth delivery batch) | M | 2 | LE Shield Throw (ricochets) | - |
| DEM-WND-P-3 | When a hexed enemy dies, the hex passes to the nearest enemy within 8 meters for the time it had left | Hex walks through a pack | Ritualist Wand builds | PARTIAL: `OnDeath=SpreadDebuff` exists (`ST.cpp:2158`, Quarry and Anathema); no stat | S | 3 | Original | Ritualist starting node: each pass is another cursed death that can raise an imp |
| DEM-WND-P-4 | Hexing a burning enemy also lays Madness on it for 2 seconds | The burning target turns on its pack | Wand players who burn first | PARTIAL: a Debuff with two effects exists (Anathema); an enchantment cannot add one | S | 3 | Original | - |
| DEM-WND-P-5 | Hexing an enemy pulls every burning enemy within 6 meters 3 meters toward it | Groups the burning around the hex for its spread | Burn builds | PARTIAL: `ApplyPull` exists; a Debuff has no ForcedMovement read | M | 3 | Original | - |
| DEM-WND-P-6 | Each burn tick on a hexed enemy splashes 20% of its damage to enemies within 3 meters | Burns on the hexed target damage its neighbours | Damage-over-time Wand builds | NEW when proposed. BUILT 2026-12-21 as `debuff_burn_ticks_splash_percent` 20 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. 20% of what the tick took, energy shield included, goes to each other enemy within 3 metres of the hexed one as damage over time: no hit, no burn, and it does not splash on. It lasts as long as the hex does, on the enemy the use hexed and on one the hex is copied to, whoever lit the fire (2026-12-21) | M | 2 | Original | - |

#### Demonic_Wand_Heavy -- Malefice (Heavy, Projectile)
What it does now: bolt at an enemy within 14 m sets it alight and copies every curse it carries onto the 2 nearest enemies.
Built: yes (`SpreadCursesFrom`, `STs.cpp:2026-2073`, called at flight end `STs.cpp:1965`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-WND-H-1 | Malefice copies curses to every enemy within 6 meters of its target, not only the 2 nearest | One bolt curses a whole pack | Curse Ritualists | PARTIAL: `SpreadCurses` count key (`STs.cpp:2026-2073`) has no stat | S | 2 | Original | Ritualist starting node and Open Channel: every cursed death raises 1-2 imps; a pack-wide copy can fill the reserve in one fight |
| DEM-WND-H-2 | Malefice ricochets only between cursed enemies, 2-4 times, copying curses at each landing | Curses spread further each throw | Curse-stacking Wand builds | PARTIAL: ricochet exists (`projectile_bounces`, `GlanceOnwardFrom` picks the nearest, `Proj.cpp:1052-1093`); a cursed-only filter is new; the generic "ricochet 1-4 times" row already reaches Malefice unfiltered | M | 2 | LE Shield Throw tree (ricochet) | - |
| DEM-WND-H-3 | Malefice has 100% Shred chance, so it always has a curse to copy | No setup needed | Wand players without Hex of Cinders | EXISTS: one stat row, the ailment's `_chance` stat with the skill's three tags, as the passive `Shadow_basic_c_b2` gives `bleed_chance` to `Slot.Movement`. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence | S | 3 | Original | - |
| DEM-WND-H-4 | Malefice detonates the curses on its target: each one bursts for 30% weapon damage to everything within 3 meters | Curses become ammunition | Curse stackers (Anathema, Hex) | NEW: no curse detonation | M | 2 | Original | - |
| DEM-WND-H-5 | When an enemy struck by Malefice dies within 4 seconds, every curse it carries passes to the 3 nearest enemies | Kills spread curses | Ritualist Wand builds | PARTIAL: `OnDeath=SpreadDebuff` exists (`ST.cpp:2158`); no stat, and its count is one | S | 3 | Original | - |
| DEM-WND-H-6 | Malefice seeks: it turns toward the nearest cursed enemy ahead of it within 20 meters that it can still reach | Aim-free curse spreading | Wand players who kite | NEW when proposed: no damaging projectile homed (`STs.cpp:1881-1899`). BUILT 2026-12-11 as `projectile_seeks_cursed_metres` 20 (the code 2026-12-09), reworded to the ruled sentence | M | 3 | LE Shield Throw (homes on its target) | - |

#### Demonic_Wand_Special -- Whisper of Madness (Special, Debuff)
What it does now: lays Madness on one enemy within 15 m for 6 s (12 s if burning): it attacks anything nearby.
Built: yes (doubled duration on a burning target, `STs.cpp:8176`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-WND-S-1 | Madness spreads: every 2 seconds it passes from a mad enemy to one more enemy within 4 meters, up to 3 | One whisper turns a pack on itself | Control Wand builds | PARTIAL when proposed. BUILT 2026-12-21 as `debuff_passes_to_more_enemies` 3 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. Each beat one enemy still mad from this use, the one maddened last first, passes it to the nearest enemy within 4 metres that this use has not taken; the new one is mad for the skill's whole time, doubled if it is burning, and the old one stays mad (2026-12-21) | M | 1 | Original | - |
| DEM-WND-S-2 | An enemy that dies mad rises and fights for you for 8 seconds | Mad enemies become minions | Ritualist Wand builds | PARTIAL: `OnDeath=Rise` exists (`ST.cpp:2179`, `CataclysmRisingCurse`); no stat | S | 2 | Original | Ritualist starting node already raises an imp from a cursed death; with this, two minions per death |
| DEM-WND-S-3 | Every enemy within 6 meters of your mad target attacks it | The mad enemy draws its pack's attacks | Wand players who need space | PARTIAL: `Taunts` exists for buffs and minions (`STs.cpp:4297-4315`, `CataclysmNecromancerArmy.cpp:641`); on an enemy it is new | M | 2 | Original | - |
| DEM-WND-S-4 | A mad enemy's blows have 100% burn chance | Turns the mad enemy into a burn spreader | Burn Wand builds | NEW: an enemy's blows carry none of your effects. An enemy's blow carries the enemy's chances, not yours; needs a rule that adds this row's chance to it. | M | 3 | Original | - |
| DEM-WND-S-5 | An enemy that dies mad bursts for 10% of its maximum health to everything within 4 meters | Mad enemies are bombs | Pack-clearing Wand builds | PARTIAL: `OnDeath=Burst` exists (`CataclysmWoundBurst.cpp:42`); no stat | S | 3 | Original | - |
| DEM-WND-S-6 | Whisper of Madness doubles its target's damage while mad, but lasts half as long | A short, violent madness | Players who whisper into elites | NEW: Madness has no magnitude on the target's damage | S | 3 | Original | - |

#### Demonic_Wand_Movement -- Foul Wake (Movement, Blink)
What it does now: blinks up to 8 m; the ground left burns 6 s and Shreds anything entering.
Built: yes, with caveat (it blinks toward the aim like other blinks; the row states no `Backward=1` (`STs.cpp:4676`, the key added for Recoil Dash), so "slip backward" holds only when aimed behind; I found no ruling on this in DECISIONS.md)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-WND-M-1 | Foul Wake leaves a burning after-image at your start that every enemy within 8 meters attacks for 3 seconds, then it bursts for 80% weapon damage | A decoy that ends in a blast | Kiting Wand players | PARTIAL when proposed: `Taunts` exists on minions and deployables (Effigy, `CataclysmNecromancerArmy.cpp:641`); a decoy from a movement skill is new. BUILT 2026-12-19 as `blink_leaves_a_decoy_seconds` 3 (the code 2026-12-19): a decoy of its own minion type, `FoulWakeDecoy`, 300 health, is left where the user stood, reserves 5 Fervour, taunts every enemy within 8 m once a second for 3 seconds, then bursts for 80% weapon damage in the skill's 3.5 m, or when killed earlier; with no room for its reserve the blink still happens and no decoy is left (ruled by the coordinating session 2026-12-19) | M | 2 | Original | - |
| DEM-WND-M-2 | Foul Wake has 3 charges, and each blink's ground is joined to the last by a line of ground with 100% burn chance against enemies on it | Chained blinks draw walls of cursed fire | Wand players who reposition often | PARTIAL: ground along a line exists (`LeaveGroundAlong`, `ST.cpp:4595`); charges via `skill_charges_bonus`; joining two blinks is new. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | M | 2 | Original | - |
| DEM-WND-M-3 | Foul Wake can be used while you are slowed, crippled or pinned, ending it on you; the first enemy to step into the ground you left takes it for the time it had left | The escape hands your crowd control to the pursuer | Wand players caught by pinning or slowing packs | PARTIAL: a `cleanse` action exists (`tools/generate_datatables.py:9438`); handing the removed effect to an enemy is new. I did not check whether a pinned player may use a Movement skill today | M | 2 | Original | - |
| DEM-WND-M-4 | Foul Wake's ground carries your curses: every curse on enemies within 4 meters of where you started is laid on anything that walks into it | Cursed ground passes Hex and Anathema to whatever chases you | Curse Wand builds that kite | PARTIAL: copying curses exists (`SpreadCursesFrom`, `STs.cpp:2026-2073`, Malefice); ground that lays an effect exists (`CataclysmGroundZone.cpp:511`); ground that copies curses is new | M | 3 | Original (Malefice) | Ritualist starting node and Open Channel: each enemy cursed this way that dies raises 1-2 imps |
| DEM-WND-M-5 | Foul Wake throws the nearest enemy within 3 meters of where you land back into your old ground, knocking it down for 1 second | Escape that punishes the chaser | Kiting Wand players | NEW: no blink moves an enemy | M | 3 | Original | - |
| DEM-WND-M-6 | As you blink, 3 hellfire bolts fly from your start toward your aim with 100% Shred chance against what they strike | The escape also fires | Wand players who blink often | NEW: a movement skill that fires projectiles. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 3 | Original | - |

#### Demonic_Wand_Ultimate -- Anathema (Ultimate, Strike)
What it does now: 350% to everything within 12 m, sets alight, Shred 40% and Madness 10 s; the curse passes on death.
Built: yes (`Effect=Shred, Madness`; `OnDeath=SpreadDebuff`, `CataclysmCurseSpread`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-WND-U-1 | Each enemy that dies damned bursts for 10% of its maximum health in 5 meters and damns everything the burst catches | A curse that chains through deaths | Pack-clearing Wand builds | PARTIAL: `OnDeath=Burst` and `OnDeath=SpreadDebuff` both exist; a row states only one OnDeath | M | 1 | Original | Ritualist starting node and Open Channel: every damned death raises 1-2 imps |
| DEM-WND-U-2 | Anathema takes every non-boss enemy it leaves below 20% health: they fight for you for 10 seconds, then die | The damned become a short-lived army | Ritualists | PARTIAL: `Possess` (Subjugate) and `OnDeath=Rise` exist; neither on a Strike's blow | M | 1 | Original | Ritualist Dominion raises the take threshold to 65% if it applies to this take; check before building |
| DEM-WND-U-3 | Anathema hauls every enemy it damns into a heap at your feet, so the mad attack one another | Madness becomes a brawl | Control Wand builds | PARTIAL when proposed: `ForcedMovement=Pull` exists (The Gathering); no stat. BUILT 2026-12-14 as `shape_forced_movement_pull` 1; a pull with no distance goes the whole way to you, so the heap is at your feet | M | 2 | Original | - |
| DEM-WND-U-4 | Anathema strikes again every 2 seconds for 4 seconds at 40% of its damage, damning everything in reach again | The curse holds the area | Wand players who stay in place | PARTIAL: `Duration`+`Interval` pulses exist for Strikes (`STs.cpp:355-375`); no stat | M | 2 | Original | - |
| DEM-WND-U-5 | Anathema's madness never turns on you or your minions: the damned attack only one another | A safe Madness | Ritualists with fragile minions | NEW: Madness target choice has no filter | S | 3 | Original | - |
| DEM-WND-U-6 | Anathema leaves a 12 meter ring of ground for 6 seconds that damns anything entering it | The curse lasts on the floor | Players fighting waves | PARTIAL: ground that lays an effect exists (`CataclysmGroundZone.cpp:511`); Anathema states no ground, and the generic spell zone is a fixed-size zone with no effect | M | 3 | Original | - |

---

### Warhammer

#### Demonic_Warhammer_Support -- Groundbreaker (Support, SelfBuff)
What it does now: 10 s; every blow opens a 2 m fissure (6 s) that knocks down the next enemy to cross it, then closes.
Built: yes (`Terrain=Fissure`, one knockdown then destroyed, `Terrain.cpp:422-440`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-HAM-P-1 | Groundbreaker's fissures are not spent: each knocks down every enemy that crosses it, once each, but Groundbreaker lasts 4 seconds less | Fissures become lasting knockdown fields | Control Warhammer builds | PARTIAL: "just entered" tracking exists for Pits (`InsideLastSweep`, `Terrain.cpp:380-418`); the Fissure case destroys itself (`Terrain.cpp:439`) | S | 2 | Original | Ravager Every Swing Lands: full-circle blows open a fissure under every enemy around you |
| DEM-HAM-P-2 | Groundbreaker's fissures erupt when crossed, dealing 60%-90% weapon damage with 100% burn chance to everything within 2 meters | Fissures become mines | Warhammer builds | PARTIAL: the crossing check is at `Terrain.cpp:422`; a hit there is new. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | S | 3 | PoE Earthshatter (fissures that deal damage) | - |
| DEM-HAM-P-3 | Groundbreaker's fissures run as 5 meter cracks in the direction of your blow instead of 2 meter patches | Lines of knockdown ahead of you | Warhammer players fighting in corridors | PARTIAL when proposed. BUILT 2026-12-12 as `terrain_crack_metres` 5: each fissure is a crack 5 m end to end and 2 m wide, run away from you along the blow, and drawn on the floor along its length | S | 3 | PoE Earthshatter enchant (+1 fissures) | - |
| DEM-HAM-P-4 | While Groundbreaker lasts, your basic attack slams the ground at the aimed point up to 6 meters away instead of striking, opening a fissure there | Fissures go where enemies will walk, not where they stood | Warhammer players laying knockdown lines before a pack arrives | NEW: fissures open under what a blow hits (`Terrain.cpp:422-440`); a basic attack aimed at the ground is new | M | 3 | Original | - |
| DEM-HAM-P-5 | Three fissures within 6 meters of one another join into a pit for 5 seconds | Repeated blows in one place dig a pit | Stand-and-fight builds | NEW: terrain pieces do not combine | M | 2 | Original | - |
| DEM-HAM-P-6 | While Groundbreaker lasts, stepping onto one of your own fissures closes it and throws you 4 meters the way you are moving, opening a new fissure where you land | Your fissures become springboards for you | Warhammer players who keep moving through a fight | NEW: terrain acts on enemies only (`Terrain.cpp:422-440`) | M | 3 | Original | - |

#### Demonic_Warhammer_Heavy -- Molten Crush (Heavy, Strike)
What it does now: 80-degree 3.5 m slam, knocks back 3 m and sets alight.
Built: yes (plain Strike with `Knockback`, `ApplyKnockbackTo` `ST.cpp:4152`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-HAM-H-1 | Enemies Molten Crush knocks back are thrown into one another: each one they land on takes 50% of the hit and is knocked back as well | Knockback chains through a pack | Warhammer builds in dense fights | NEW when proposed: knockback has no collision with other enemies. BUILT 2026-12-19 as `knockback_throws_into_others_percent` 50 (the code 2026-12-18); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py` | M | 1 | Original | - |
| DEM-HAM-H-2 | Molten Crush comes down on whoever last struck you within 6 meters, wherever it stands, for 60% more damage | The slowest blow in the game punishes whoever hits you during it | Warhammer players trading blows with elites | PARTIAL: the condition `target_is_your_last_attacker` exists (`tools/generate_datatables.py:7355`); aiming a Strike at that enemy is new | M | 2 | Original | - |
| DEM-HAM-H-3 | While you wind up Molten Crush you cannot be knocked back or knocked down, and take 30% less damage | The long swing can be finished inside a pack | Warhammer players standing in melee | PARTIAL: immunity to knockback and knockdown exists for Ravager Unstoppable (`CataclysmSkillEffects.cpp:5182, 5606`); a window during one swing is new | S | 4 | Original | Ravager Unstoppable already grants the immunity with an enemy within 4 metres; together the row adds only the 30% |
| DEM-HAM-H-4 | Molten Crush can be held for up to 2 seconds; each second adds 1 meter of reach and 1.5 meters of knockback | A charged slam | Players who wait for packs to arrive | PARTIAL: `ChargeTime` exists for Strikes (`STs.cpp:816-828`); scaling reach and knockback by it is new | M | 3 | Original (Backswing) | - |
| DEM-HAM-H-5 | Molten Crush on an enemy that is knocked down does not knock it back: it deals 60% more damage and keeps it down 2 seconds longer, once each time it is knocked down | Downed enemies stay where your fissures and pits put them | Warhammer builds with Groundbreaker, Crater or Break the World | PARTIAL when proposed. BUILT 2026-12-21 as `strike_more_to_the_downed_percent` 60 and `strike_keeps_down_longer_seconds` 2 (the code 2026-12-21); its two workbook rows were written 2026-12-22 by `tools/apply_code_built_rows_batch14_2026_12_22.py`. The sentence read "... it crushes it for 60% more damage and keeps it down 2 seconds longer" when proposed; "once each time it is knocked down" was added because the hammer swings often enough to keep one enemy on the floor without end. The next blow on the same knockdown is an ordinary one and knocks it back. Crowd control resistance shortens the 2 seconds, the immunity that follows a knockdown lasts as much longer, and a boss cannot be knocked down (2026-12-21) | S | 3 | Original | - |
| DEM-HAM-H-6 | Molten Crush can be hurled: the hammer flies up to 10 meters, falls there as the slam with its knockback, and flies back to your hand | The heavy blow becomes a returning hammer throw | Warhammer players who want to fight at range | PARTIAL: a returning thrown hammer exists (`Returns`, `BeginReturn`, `Proj.cpp:1095`; Hammer of Dawn); a Strike cast at another origin exists (`CastOrigin`, `ST.cpp:3008`); no stat turns a Strike into a throw. NOT BUILT: set aside by the coordinating session on 2026-12-18 as a repeat of a built row (`docs/DECISIONS.md`, 2026-12-18, Demonic's third delivery batch) | L | 1 | LE Shield Throw (thrown, returns) | - |

#### Demonic_Warhammer_Special -- Upthrust (Special, Strike)
What it does now: raises a 10 m rock ridge for 8 s that blocks movement and projectiles; things where it rises are launched and set alight.
Built: yes (`Terrain=Wall`, `BuildWall` `Terrain.cpp:297`; `ForcedMovement=Launch`, `ApplyLaunch` at `ST.cpp:4247`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-HAM-S-1 | Striking Upthrust's ridge shatters it, flinging rock 6 meters ahead for 150% weapon damage | The wall is also ammunition | Warhammer players who want a second payoff | NEW: walls take no hits | M | 1 | Original | - |
| DEM-HAM-S-2 | Upthrust raises a 5 meter ring of rock around you instead of a line | A fortress | Players who need a breather | PARTIAL: wall terrain exists (`BuildWall`); a ring shape is new. BUILT 2026-12-13 as `terrain_wall_ring_metres` 5: the wall rises as a ring of 16 pieces with no gap round where Upthrust lands (ruled), and the strike reaches only enemies 4 to 6 m away (ruled), leaving those inside unstruck and inside (ruled). The ring holds the enemy side only (ruled): the player, the allies standing when it rises, and their projectiles pass through it, and an enemy and an enemy's projectile are stopped. It leaves the navigation mesh alone so a clicked walk can leave it, so an enemy outside presses against it rather than standing back (a judgement) | M | 2 | Original | - |
| DEM-HAM-S-3 | When Upthrust's ridge falls after 8 seconds, it collapses forward for 120% weapon damage along its length | Wall then strike | Players who funnel enemies along it | NEW: terrain has no end-of-duration effect | M | 2 | D4 Aspect of Frozen Orbit | - |
| DEM-HAM-S-4 | Upthrust raises two ridges in a 60 degree V, funnelling enemies to its point | A killing funnel | Area Warhammer builds | PARTIAL: one wall per use (`BuildWall`); a second one is new | M | 3 | Original | - |
| DEM-HAM-S-5 | Upthrust's ridge has 100% burn chance each second against enemies touching it | The wall hurts | Burn builds | PARTIAL: terrain sweeps exist (`Terrain.cpp:374`); the Wall case has no timer (`Terrain.cpp:444-450`). Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | M | 4 | Original | - |
| DEM-HAM-S-6 | Enemies Upthrust throws are knocked down for 1-2 seconds | Launch becomes a hard stop | Control builds | EXISTS: `knockdown_seconds`. BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Enemies Upthrust throws are knocked down for 1-2 seconds". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, the table of the fourteen as built); the proposal said: "Enemies Upthrust throws land knocked down for 1-2 seconds". | S | 4 | Original | - |

#### Demonic_Warhammer_Movement -- Crater (Movement, Leap)
What it does now: leaps up to 9 m and breaks a 5 m pit (8 s); everything caught knocked down and set alight; enemies inside cannot charge or leap.
Built: yes (`Terrain=Pit`, `Terrain.cpp:406-418`; pit charge block `ST.cpp:1252`, `CataclysmEnemyCharacter.cpp:1556`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-HAM-M-1 | Crater's pit pulls every enemy within 4 meters of its rim into it over 2 seconds | The pit gathers | Area Warhammer builds | PARTIAL: the pit sweep exists (`Terrain.cpp:374`) and `ApplyPull` exists | M | 2 | Original | - |
| DEM-HAM-M-2 | Crater leaps up to 18 meters and lands for 60% more damage, but costs 10% of your current health | A meteor for Masochists | Masochist Warhammer builds | PARTIAL when proposed: `HealthCostPercent` key exists (Blood Pyre); `skill_range` exists; an `added_health_cost` stat exists but I did not check its scoping. BUILT 2026-12-14 as `skill_range` 100% increased, `attack_damage` and `spell_damage` 60% more, and `added_health_cost_of_current` 10 | S | 2 | Original | Masochist Exsanguinate (+30% for a health-cost skill) and The Reckoning (cost becomes debt): a movement skill turns into a damage skill |
| DEM-HAM-M-3 | Crater used from inside one of your own pits costs nothing and reaches 15 meters | You hop from pit to pit across the floor | Warhammer players who open many pits | PARTIAL: whether a character stands in a pit is known, and today it stops the player leaping out at all (`ST.cpp:1251-1256`); this row lifts that for Crater and adds the cost and range change | M | 3 | Original | - |
| DEM-HAM-M-4 | Enemies in Crater's pit cannot use ranged attacks or spells either: they can only strike what is in the pit with them | The pit silences casters and archers | Warhammer players fighting ranged packs | PARTIAL: the pit already refuses charges and leaps (`ST.cpp:1251-1256`; `ACataclysmEnemyCharacter::BeginCharge`, `CataclysmEnemyCharacter.cpp:1541`); refusing ranged attacks at the same kind of check is new | S | 3 | Original | - |
| DEM-HAM-M-5 | Crater's pit crumbles wider: every 2 seconds its rim falls in 1 meter further, up to 9 meters across | The pit takes in more of the pack the longer it stands | Warhammer players holding a fight in one place | PARTIAL: Pit terrain exists (`Terrain.cpp:406-418`); its size is fixed by `TerrainSize` | M | 3 | PoE Cleave of Rage (an area that grows) | - |
| DEM-HAM-M-6 | Crater's pit floor stays for 4-6 seconds as ground with 100% burn chance against enemies on it | Enemies stuck inside burn | Burn builds | PARTIAL: `zone_at_impact_seconds` on arrival (`STs.cpp:5335, 5905`; Crater states no ground; not a charge or a spell, so no generic zone row reaches it). Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 4 | Original | - |

#### Demonic_Warhammer_Ultimate -- Break the World (Ultimate, Strike)
What it does now: 450% in 12 m, knocks down and sets alight; leaves a 12 m bowl for 12 s that knocks down anything falling back in.
Built: yes (`Terrain=Pit` size 12, `Terrain.cpp:406-418`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-HAM-U-1 | Break the World's bowl draws everything within 20 meters toward its centre for its 12 seconds | A gravity well | Area builds | PARTIAL: the pit's sweep exists (`Terrain.cpp:374`) and `ApplyPull`; a pull per sweep is new | M | 1 | D4 Gravitational Aspect (changed pull/orbit path) | Ravager Nowhere to Run: held enemies already cannot move away; together nothing leaves 20 meters |
| DEM-HAM-U-2 | Break the World's floor keeps breaking: every 3 seconds it collapses again for 60% weapon damage | The bowl hurts over time | Warhammer builds | PARTIAL: the pit sweep timer exists; damage on it is new | M | 2 | D4 Aspect of Frozen Orbit (repeat explosions at a fraction) | - |
| DEM-HAM-U-3 | When the bowl closes after 12 seconds it heaves: everything inside is launched 4 meters and takes 200% weapon damage | A closing payoff | Players who keep the pack in the bowl | NEW: terrain has no end-of-duration effect | M | 2 | D4 Aspect of Frozen Orbit | - |
| DEM-HAM-U-4 | Break the World opens three 6 meter bowls one after another in a line ahead of you | A travelling collapse | Corridor fighters | NEW when proposed: one terrain per use, at the caster. BUILT 2026-12-19 as `slam_opens_bowls_in_a_line` 3 (the code 2026-12-19): as the slam connects, 6 m pits open 6, 18 and 30 m ahead, 0.5 seconds apart, each striking with the skill's full blow; an enemy in two bowls is struck once per use unless the skill can shotgun, and the three count as one area (ruled by the coordinating session 2026-12-19) | M | 2 | PoE Earthshatter | - |
| DEM-HAM-U-5 | You leap to the aimed point up to 12 meters away before the hammer falls | The ultimate closes the gap | Melee builds | PARTIAL: `Mode=Leap` exists for Movement; a Strike cast from another origin exists (`CastOrigin`). NOT BUILT: set aside by the coordinating session on 2026-12-18 as a repeat of a built row (`docs/DECISIONS.md`, 2026-12-18, Demonic's third delivery batch) | M | 3 | Original | - |
| DEM-HAM-U-6 | Break the World's bowl has 100% burn chance against enemies in it for its 12 seconds | The knocked-down burn | Burn builds | PARTIAL: `zone_at_impact_seconds` at the cast origin (`STs.cpp:295`; states no ground). Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 3 | Original | - |

---

### Whip

#### Demonic_Whip_Support -- Coil of Embers (Support, SelfBuff)
What it does now: 10 s; +30% attack range; each second, enemies within 3 m are hauled out to the edge of your reach.
Built: yes (range increase `CataclysmBasicAttack.cpp:235`; shove on the buff's repeat `STs.cpp:3315`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-WHP-P-1 | Coil of Embers reverses: each second, enemies beyond 6 meters are hauled in to the edge of your reach | Holds enemies at whip range from both sides | Whip players who want a fixed fighting distance | PARTIAL: the buff pulse shoves (`STs.cpp:3315`); `ApplyPull` exists | S | 2 | Original | - |
| DEM-WHP-P-2 | While Coil of Embers lasts, it lashes the nearest enemy at the edge of your reach every second for 40% weapon damage with 100% burn chance | The buff fights for you | Whip builds that kite | NEW: a SelfBuff pulse that strikes (`StrikesOnCritical` exists for Carrion Crows only). Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). NOT BUILT: set aside by the coordinating session on 2026-12-18 as a repeat of a built row (`docs/DECISIONS.md`, 2026-12-18, Demonic's third delivery batch) | M | 2 | Original | - |
| DEM-WHP-P-3 | Coil of Embers rolls 100% burn chance on the enemies it hauls out, and they are stuck where they land for 1 second | The shove becomes a short pin | Control Whip builds | PARTIAL: the shove exists (`STs.cpp:3315`); `ApplyPin` exists. Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | S | 3 | Original | - |
| DEM-WHP-P-4 | While Coil of Embers lasts, your basic attack cracks twice: at its target and at the nearest other enemy within reach | Doubles basic-attack coverage | Basic-attack Whip builds | NEW: basic attacks have no second target | M | 2 | PoE Chain (one extra target) | - |
| DEM-WHP-P-5 | Coil of Embers throws the enemies it hauls out to the edge of your reach in the direction you face, not straight away from you | The haul lines enemies up in front of your lash | Whip players setting up Searing Lash and The Gathering | PARTIAL: the buff's shove pushes straight away (`STs.cpp:3315`); a pull toward another point exists (`ApplyPullFrom`, `ST.cpp:4235`) | S | 3 | Original | - |
| DEM-WHP-P-6 | While Coil of Embers lasts, an enemy projectile that comes within 3 meters of you is caught in the coils and thrown back at the nearest enemy within 15 meters for 40% weapon damage | The coils become a guard against archers and casters | Whip players fighting ranged packs | NEW when proposed: no projectile is caught or turned; `counterfire` fires back only on a dodge (`tools/generate_datatables.py:10033`). BUILT 2026-12-19 as `buff_catches_projectiles_metres` 3 (the code 2026-12-18); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`. REWORDED 2026-12-18 by the coordinating session: "within 15 meters for 40% weapon damage" added, so the player can read the reach and the figure; 40% is a judgement taken from DEM-WHP-P-2's lash | M | 2 | Original | - |

#### Demonic_Whip_Heavy -- Searing Lash (Heavy, Strike)
What it does now: 45-degree crack out to 5 m, setting alight everything it touches.
Built: yes (plain Strike, `Radius=5; Angle=45; Burn=1`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-WHP-H-1 | Searing Lash leaps from each enemy it hits to the nearest unhit enemy within 4 meters, 2-3 times | A chain whip | Whip builds in packs | NEW: chaining exists for flying projectiles only (`GlanceOnwardFrom`) | M | 1 | PoE Chain; Mjolner ("Skills Chain +1") | - |
| DEM-WHP-H-2 | Searing Lash pulls everything it touches to 2 meters in front of you | Ranged crack, melee follow-up | Whip players pairing with melee skills | PARTIAL: `ForcedMovement=Pull` exists (The Gathering); no stat | S | 2 | Original | Ravager Overreach (+2 m reach): pulls from 7 meters |
| DEM-WHP-H-3 | Searing Lash becomes a flurry: 4 cracks over 1 second, each for 35% of the damage | Sustained crack instead of one | Whip builds that stack on-hit effects | PARTIAL: `Duration`+`Interval` pulses exist for Strikes (`STs.cpp:355-375`); no stat | M | 2 | Original | - |
| DEM-WHP-H-4 | Enemies at the tip of Searing Lash, the last 2 meters, take 50% more damage and are knocked down for 1 second | Rewards spacing | Players who keep distance | NEW: no strike reads where in its reach a target stands | M | 3 | Original | - |
| DEM-WHP-H-5 | Searing Lash cracks behind you as well, for 70% of its damage | Two cracks per use | Whip builds | EXISTS when proposed, as `repeat_skill` on `skill_use` with `DamageShare` 70, and left out on 2026-12-09 because a repeat keeps its aim, so it cannot crack back the other way. BUILT 2026-12-21 as `strike_cracks_back_percent` 70 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch13_2026_12_21.py`. The sentence read "Searing Lash cracks back the other way at once for 30% less damage" when proposed. It is one attack: the lash's own reach and arc turned round behind you, an enemy there struck for 70% and set alight, and one the lash itself reaches struck once, at the full figure (2026-12-21) | S | 3 | D4 Blood-bathed Aspect | - |
| DEM-WHP-H-6 | Searing Lash has 100% Weaken chance | Enemies at whip range hit softer | Defensive Whip builds | EXISTS: one stat row, the ailment's `_chance` stat with the skill's three tags, as the passive `Shadow_basic_c_b2` gives `bleed_chance` to `Slot.Movement`. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence | S | 4 | Original | - |

#### Demonic_Whip_Special -- Tether (Special, Projectile)
What it does now: binds the 2 nearest enemies within 12 m with a burning 5 m line for 8 s; the line burns what touches it.
Built: yes (`BindTether`, `STs.cpp:1382-1423`; `ACataclysmTether`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-WHP-S-1 | Tether shortens over its 8 seconds until the bound enemies are dragged together and smashed for 100% weapon damage each | A delayed collision | Whip control builds | NEW: tether length is fixed | M | 1 | Original | - |
| DEM-WHP-S-2 | Tether binds up to 3-4 enemies into one burning web instead of 2 | More lines, more fire | Area Whip builds | PARTIAL when proposed. BUILT 2026-12-21 as `tether_most_enemies` 3-4, which is how many are bound in all (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch13_2026_12_21.py`. The sentence read "Tether binds 3-4 enemies into one burning web instead of 2" when proposed; "up to" was added because it still binds two when only two are there. One line between each pair, 3 for three enemies and 6 for four, each an ordinary tether; when an enemy dies only its own lines go. Of rows on several items the largest counts (2026-12-21) | S | 2 | Original | - |
| DEM-WHP-S-3 | When one tethered enemy dies, the line snaps tight: the other takes 150% weapon damage and is knocked down | Kills pay out on the partner | Whip builds that focus one target | NEW: no tether reaction to a death | M | 2 | Original (Skewer's release) | - |
| DEM-WHP-S-4 | Tether thrown at a lone enemy pins it for 3 seconds instead of binding nothing | Never wasted | Whip players fighting single elites | PARTIAL: with fewer than 2 enemies it binds nothing (`STs.cpp:1406-1414`); `ApplyPin` exists | S | 3 | Original | - |
| DEM-WHP-S-5 | Tether has 100% Madness chance, so every enemy it strikes goes mad for 3 seconds | Bound enemies attack each other | Control Whip builds | EXISTS: `apply_status_seconds` Madness on `hit_dealt`. BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Tether has 100% Madness chance, so every enemy it strikes goes mad for 3 seconds". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, the refused sentences the coordinating session accepted); the proposal said: "Tether's bolt lays Madness on what it strikes for 2-3 seconds, so the bound pair fight each other". | S | 3 | Original | - |
| DEM-WHP-S-6 | Tether binds its nearest enemy to one of your minions instead: the enemy cannot leave it | Ritualist leash | Whip-and-minion Ritualists | NEW: tether binds enemies only | M | 3 | Original | - |

#### Demonic_Whip_Movement -- Reel (Movement, Charge)
What it does now: hauls yourself up to 12 m to a point; every enemy the line crosses is dragged along and dumped at your feet, burning.
Built: yes (`PassesThroughEnemies`, `STs.cpp:5174, 5644`; `ForcedMovement=Drag`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-WHP-M-1 | Reel can be thrown at an enemy: you stay put and haul it to you, dragging everything between | Pull, not dash | Whip players who hold position | PARTIAL when proposed: `ForcedMovement=Pull` and `Requires=Target` exist; a movement row that does not move its user is new. BUILT 2026-12-18 as `movement_hauls_the_enemy_in` 1 (the code 2026-12-18): with an enemy within 2 m of the aim and in range, the user does not move, the line to that enemy is struck, and Reel's own drag hauls everything struck to the user's feet; with none aimed at, Reel charges as before | M | 2 | Original | - |
| DEM-WHP-M-2 | Within 2 seconds of arriving, Reel can be cast again at no cost | Two hauls in a row | Mobile Whip builds | PARTIAL: `skill_charges_bonus` exists; a free recast window does not | M | 2 | LE Volatile Reversal Future Focus (second jump) | - |
| DEM-WHP-M-3 | Enemies Reel dumps at your feet are slammed down, each bursting for 40% weapon damage in 2 meters | The dump becomes an area hit | Area Whip builds | PARTIAL: an arrival blast exists (`movement_explodes_at_both_ends`, fixed size); one per dragged enemy is new | M | 3 | Original | - |
| DEM-WHP-M-4 | Reel swings you 4 meters past the point; the dragged enemies are flung 4 meters ahead of you and knocked down | Overshoot and throw | Players setting up Molten Crush or The Gathering | NEW: no charge overshoots its aim | M | 3 | Original | - |
| DEM-WHP-M-5 | Reel drags its enemies through fire: the line it crossed stays for 4 seconds as ground with 100% burn chance against enemies on it | A burning trail | Burn Whip builds | PARTIAL: ground along a path exists (`LeaveGroundAlong`, `ST.cpp:4595`; Emberhaul states it); Reel states none. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 4 | Original (Emberhaul) | - |
| DEM-WHP-M-6 | Reel swings you in a half circle to the point instead of straight, and every enemy inside the curve is dragged with you | The haul sweeps an arc of enemies, not a line | Whip players who circle a pack | NEW: a charge moves in a straight line; the drag along it exists (`PassesThroughEnemies`, `STs.cpp:5174, 5644`) | M | 2 | Original | - |

#### Demonic_Whip_Ultimate -- The Gathering (Ultimate, Strike)
What it does now: lashes 14 m in all directions, hauls everything into a burning heap at your feet for 350%, knocked down 2 s.
Built: yes (`ForcedMovement=Pull, Knockdown`, `ST.cpp:4230, 4255`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DEM-WHP-U-1 | One second after landing, The Gathering's heap explodes for 100% weapon damage for each enemy in it, shared among them | Bigger heaps hit harder | Whip builds in dense floors | NEW: no blast scaled by a heap's size | M | 1 | Original | Ravager In Among Them and Wade In: also scale per nearby enemy; the heap is at your feet |
| DEM-WHP-U-2 | The Gathering gathers the heap at the aimed point up to 12 meters away instead of at your feet | Gather into a pit, a Thicket or a fire | Combo players | PARTIAL when proposed. BUILT 2026-12-21 as `gathers_at_aim_within_metres` 12 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. Each enemy struck goes the whole way to the aim, held to 12 metres from you, and is knocked down there. DECISIONS set it aside on 2026-12-18 as a pull toward the aim, before the owner's option B of 2026-12-19; no other Demonic enchantment gathers a whole pack at a chosen point (2026-12-21) | S | 3 | Original | - |
| DEM-WHP-U-3 | The Gathering lashes again 2 seconds later, reaching 20 meters, at 50% of its damage | A second gather catches stragglers | Whip builds | PARTIAL: `Duration`+`Interval` pulses exist for Strikes (`STs.cpp:355-375`); a delayed second pulse at a larger radius is new | M | 2 | D4 Blood-bathed Aspect (delayed echo) | - |
| DEM-WHP-U-4 | Every enemy The Gathering catches is tethered to the one nearest it for 6 seconds | The heap stays a heap | Control Whip builds | PARTIAL: `ACataclysmTether::Bind` exists (Tether) | M | 2 | Original | - |
| DEM-WHP-U-5 | The Gathering hauls your minions into the heap as well, and each strikes the nearest gathered enemy at once | The army arrives with the heap | Whip-and-minion Ritualists | PARTIAL: `CommandStrike` exists (`ST.cpp:2312`); pulling allies is new | S | 3 | Original | - |
| DEM-WHP-U-6 | Everything The Gathering lands is mad for 3 seconds after it rises | The heap fights itself | Control Whip builds | EXISTS: `apply_status_seconds` Madness on `hit_dealt`. NOT BUILT: left out on 2026-12-09: it repeats Tether's madness row | S | 3 | Original | - |
| DEM-WHP-U-7 | The Gathering's heap lands in a pool of fire that lasts 4-6 seconds with 100% burn chance against enemies in it | The knocked-down burn | Burn builds | PARTIAL: `zone_at_impact_seconds` at the cast origin (`STs.cpp:295`; states no ground). Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 4 | Original | - |

---

---

# War


**Notes on status, checked in the code**

Class War. Batch: the aura Blood and Iron (All), 2H Crossbow, Axe, Crossbow, Dagger, Fist, Greataxe. 31 skills.
Read-only reconnaissance of `origin/development` `f0bc369d3`. Paths are relative to the repository root;
`STs.cpp` = `game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp`, `ST.cpp` = `.../CataclysmSkillTemplate.cpp`,
`Minion.cpp` = `.../CataclysmMinion.cpp`, `ASC.cpp` = `.../CataclysmAbilitySystemComponent.cpp`.

### Status note: facts found in the code that bear on the War status column

1. **A W8 trap casts the player's own row with the skill's tags kept, plus `Type.Trap`** (`Minion.cpp:4500-4503`,
   cast through `UCataclysmTriggeredSkill::Trigger`, `Minion.cpp:3485`). So stats read with SkillTags (projectile_count,
   projectile_bounces, strike_arc_at_least_degrees) and hit/kill event rows scoped to the skill's triple reach Bolt
   Trap, Gut Wire and Proximity Mine when the trap goes off. I did not run it; this is read from the code.
2. **Trap-only stats cannot be scoped to one skill.** `trap_rearm_chance`, `traps_do_not_expire`, `trap_pull_radius`,
   `trap_damage_over_time_share` are asked with `Type.Trap` alone (`SkillTrapFigureOf`, `Minion.cpp:4703-4708`);
   `trap_trigger_radius` with the trap minion's type tags (`Minion.cpp:3702`). The Saboteur device figures
   (`trap_creep_*`, `device_wire_*`, `gadget_follow_within_metres`, `CataclysmPlayerClassStats.cpp:799-810`) are
   player-wide. Any per-skill version of these is PARTIAL.
3. **Gadget stats and `deployable_hit` rows cannot tell a Bolt Turret from a Ballista.** `deployable_hit` is raised
   with the machine's `TypeTags` (`Minion.cpp:2357`), and `BoltTurret` and `Ballista` carry identical tags in
   `game/Data/MinionTypes.csv` (rows 4 and 5). Per-turret rows are PARTIAL.
4. **All `zone_*` effect rows ship with no RequiredTags** (`game/Data/EnchantmentEffects.csv`: zone_slow_percent,
   zone_staggers_on_entry, zone_applies_own_ailment, zone_follows_owner_percent), so they already reach every zone of
   every skill. I proposed none of them as a skill enchantment. `zone_at_impact_seconds` is shipped only for
   `Keyword.Charge` and `Type.Spell`, so giving it to one War skill is new for that skill; its zone is the fixed
   1.5 m, 10% row zone (`ST.cpp` `RowZoneRadiusCm`, `CataclysmSkillTemplate.h:1972-1973`), and
   `zone_applies_own_ailment` makes it lay bleed for a War skill (`ST.cpp:4844-4850`).
5. **`movement_skill` is raised with no tags** (`ASC.cpp:6348`), so a scoped row on it never fires; **`skill_use` is
   raised with the skill's tags** (`ASC.cpp:9756`), so a row on `skill_use` scoped to one skill's triple does.
6. **`strike_arc_at_least_degrees` above nought removes MaxTargets** (`STs.cpp:444-448`, `MostTargets = 0`), so it
   turns a single-target Strike into an every-enemy-in-the-arc Strike. The shipped 180-degree row is `Slot.Heavy`
   only, so it does not reach an Ultimate or a trap's own arc beyond what the Heavy slot holds.
7. **`projectile_later_hit_damage`** is a "more" on every landed contact after the first, read with SkillTags
   (`CataclysmProjectile.cpp:742-758`, 930-946). I use it as the price on pierce and ricochet proposals.
8. A named row can be cast by another skill only through hard-wired C++ (`FindSkillRowNamed`, `ASC.cpp:7276`,
   Colossus's Earthquake). Every "this triggers that other skill" proposal is PARTIAL for that reason.
9. A row on an action/event pair that no shipped row uses (e.g. `cooldown_reset_movement` on `skill_use`) relies on
   `ActOnEvent` running any row whose `ActionEvent` matches (catalogue section 9). Not run.

---

### All

#### War_All_Aura -- Blood and Iron (Aura, Aura)
What it does now: 10 m aura; enemies inside lose 10% armour and 15% movement speed; you and allies inside cannot be slowed and move 15% faster.
Built: yes (EnemyArmourRemoved / EnemyMovementSpeedReduced acted at `STs.cpp:7862-7877`; AllyMovementSpeed, Immune, AllyImmune parsed and read; deals no damage, so #2875 does not apply to it)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-ALL-A-1 | Blood and Iron drags bleeding enemies inside it 1 metre toward you each second | The aura gathers bleeding packs into melee range | Bleed melee builds | PARTIAL | S | 3 | Original | - |
| WAR-ALL-A-2 | Every 2 seconds Blood and Iron strikes the enemy inside it with the most armour for 40% weapon damage with 100% bleed chance | A passive aura gains a periodic single-target hit | Anyone running the aura | PARTIAL when proposed. BUILT 2026-12-19 as `aura_strikes_most_armoured_percent` 40 (the code 2026-12-19); its workbook row was written 2026-12-20 by `tools/apply_code_built_rows_batch11_2026_12_20.py`. Armour is compared as each enemy has it at that moment, after the aura's own 10% reduction; a tie goes to the enemy nearest the aura's centre; with no enemy inside nothing happens (ruled 2026-12-19). The aura's own pulse still deals nothing, as its row states none (issue #2875) | M | 3 | Original | - |
| WAR-ALL-A-3 | Blood and Iron's armour reduction grows by 10% for each second an enemy stays inside, up to 50% | Bosses and stationary enemies are stripped of armour over time | Boss killers | NEW | M | 2 | Original | - |
| WAR-ALL-A-4 | An enemy that has stood inside Blood and Iron for 4 seconds is pinned for 1 second, at most once every 6 seconds per enemy | The slow turns into a periodic hold | Trap and ranged builds | PARTIAL | M | 2 | Original | Saboteur Cat's Cradle: a second source of periodic pins on the same pack |
| WAR-ALL-A-5 | A bleeding enemy that dies inside Blood and Iron passes its bleed to the 2 nearest enemies inside it | Bleeds chain through a pack without another skill | Bleed builds | PARTIAL | S | 3 | Original | - |
| WAR-ALL-A-6 | Enemies that leave Blood and Iron are crippled by 40% for 3 seconds | Fleeing or kiting enemies are punished on exit | Melee builds facing ranged enemies | NEW | M | 4 | Original | - |

Notes: A-1 reuses the aura pull Undertow states (`ForcedMovement=Pull` on an Aura row, keys_by_row "ForcedMovement";
Undertow is a Corrupted Stalker's own row since 2026-12-22, and the pull is still built);
a stat or Grant would have to reach Blood and Iron's aura step. A-2: Conflagration and Miasma are damaging auras, so an
aura pulse that hits exists; choosing the most armoured target is new. A-4: Pin is `ApplyForcedMovementTo`
(`ST.cpp:4217`); the time-inside counter is new. A-5 copies Conflagration's `BurnPassesOnDeath` (`STs.cpp:7308,
7956-7987`) for bleed.

---

### 2H Crossbow

#### War_2H_Crossbow_Support -- Fortify (Support, SelfBuff)
What it does now: 10 s brace: +25% armour, +20% War damage, +50% attack speed, and you cannot walk.
Built: yes, with caveat (walking refused while braced is on #3043's packaged-game keypress list; the Grants are acted at `STs.cpp:3665, 3686`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-2HXB-P-1 | While Fortified, your 2H crossbow bolts fire 2 additional bolts in a fan, each bolt dealing 25% less damage | The brace becomes a turret mode with a spread | Stand-and-shoot builds | PARTIAL | S | 2 | PoE GMP | Saboteur Siege Mode / Crossfire: both reward standing still, and Crossfire repeats each extra bolt's hit |
| WAR-2HXB-P-2 | Fortify plants a 4 metre barricade in front of you for its duration that blocks enemy projectiles | Bracing gives cover against ranged packs | Ranged builds | PARTIAL | M | 3 | LE Rygar's Fury (shield as cover) | - |
| WAR-2HXB-P-3 | While Fortified, every 4th bolt you fire is an Artillery Strike shell that bursts in 3 metres for 40% of Artillery Strike's damage | Basic shooting while braced lobs explosive shells | Chase for 2H crossbow players | PARTIAL | M | 1 | Mjölner (trigger a skill on hit) | - |
| WAR-2HXB-P-4 | Fortify no longer has a duration and no longer stops you moving: it lasts until you move or are moved, by any means, and its cooldown starts when it ends | The buff becomes a stance you hold | Turret-style players | NEW when proposed. REWORDED AND BUILT 2026-12-19 as `buff_lasts_until_you_move` 1 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`. The sentence said "until you take a step", while Fortify's own `cannot_walk` grant stops every step, so the buff could never end; it was reworded to lift that grant and to count being moved, which the coordinating session accepted with a check of 10 cm every 0.1 s. The cost is paid at the cast and the cooldown starts when the buff ends, however it ends; a second press while it runs does nothing (ruled 2026-12-19) | M | 2 | LE Shield Barrage (cooldown removed) | Saboteur Siege Mode: an unbroken stance keeps its 10-second ramp maxed |
| WAR-2HXB-P-5 | When Fortify ends, you fire a ring of 8 bolts around you, each dealing 60% weapon damage with 100% bleed chance | Ending the brace clears enemies that closed in | Players surrounded while braced | NEW: Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 3 | D4 Aspect of Frozen Orbit (end-of-duration burst) | - |
| WAR-2HXB-P-6 | While Fortified, an enemy that hits you in melee is pinned for 1 second, at most once every 4 seconds per enemy | Melee attackers stop pushing into a rooted player | Defensive crossbow builds | PARTIAL | S | 3 | LE Sigeon's Reprisal (reaction on being attacked) | - |

Notes: P-1 could ship as EXISTS today as `projectile_count` with Condition `while_stationary` and RequiredTags
`Item.Weapon.2HCrossbow, Element.War, Type.Projectile`, but that fires for any stand-still, not only while Fortified;
no condition asks "this buff is running". P-2 reuses Shield Wall's `Terrain=Wall` on a SelfBuff (`ST.cpp:4526-4592`).
P-3 needs a named-row trigger (fact 8). P-6: Pin exists (`ST.cpp:4217`); `hit_taken` carries only `apply_status_to_self`
today.

#### War_2H_Crossbow_Heavy -- Siege Bolt (Heavy, Projectile)
What it does now: a bolt that pierces up to 3 enemies in a line, bleeding each.
Built: yes (Pierce parsed `Shape.cpp:506`, acted `Proj.cpp:661-671`; Ailment on each contact)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-2HXB-H-1 | Your Siege Bolt pierces every enemy in its path, and each enemy after the first takes 15% less damage | A 3-target line becomes a full lane clear | Corridor and pack clearers | EXISTS: projectile_pierce_all + projectile_later_hit_damage. BUILT in War's batch 1 (#2882, 2026-12-09) with this sentence | S | 3 | PoE Pierce support [M] | - |
| WAR-2HXB-H-2 | Your Siege Bolt fires 3 bolts side by side, 1 metre apart, each dealing 30% less damage | Parallel lanes cover a wide front without a fan's gaps | Pack clearers | NEW | M | 2 | PoE Volley | - |
| WAR-2HXB-H-3 | Your Siege Bolt nails the enemies it pierces to the last one it hits: they are dragged to that point and pinned there for 1.5 seconds | The bolt bunches a line of enemies into one spot | Bleed and area-follow-up builds | PARTIAL | M | 2 | Original | - |
| WAR-2HXB-H-4 | Your Siege Bolt bursts where its flight ends, dealing 50% of its damage to every enemy within 3 meters, and every enemy the burst catches bleeds | A piercing shot also lands an end-of-flight blast | Area builds | PARTIAL: Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). BUILT in Siege Bolt's end burst (#3196, 2026-12-06), on two new stats, `projectile_end_burst_metres` and `projectile_end_burst_damage`. The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-10, Siege Bolt's end-burst sentence); the proposal said: "Your Siege Bolt bursts where its flight ends, dealing 50% of its damage in 3 metres with 100% bleed chance". | S | 3 | D4 Aspect of Frozen Orbit | - |
| WAR-2HXB-H-5 | Your Siege Bolt fired at an enemy within 3 metres is fired point-blank: it deals 60% more damage to that enemy and the recoil throws you 3 metres backward | Close shots become a damage spike and an escape in one press | 2H crossbow players who let melee enemies close | NEW: a projectile that moves its user; backward displacement exists only on the Movement shape (`Backward`, `STs.cpp:4676`) | M | 3 | Original | - |
| WAR-2HXB-H-6 | Your Siege Bolt becomes a channel: hold the key to fire a bolt down your aim every 0.5 seconds for up to 3 seconds, each piercing 1 enemy and dealing 60% less damage, costing 8 mana per bolt | The single heavy shot becomes a repeating siege volley you steer | Stand-and-shoot 2H crossbow builds, Fortify users | PARTIAL: timed shots are the rack (`Count`+`Interval`, `ThrowsRepeatedly`, `STs.cpp:1638`, `ThrowOne` 2171); a hold that keeps throwing is new | M | 2 | TLI Blizzard: Freezing Point (conversion) | Loses "Your heavy attack applies its full effect twice": `repeat_skill` excludes channelled skills (`WildMagicLeavesOut`) |
| WAR-2HXB-H-7 | Each enemy your Siege Bolt passes through keeps its wound open for 6 seconds: the next hit on it from your Bolt Trap, Recoil Dash or Artillery Strike has 100% bleed chance | Siege Bolt sets up the rest of the 2H crossbow kit | 2H crossbow players who mix their skills | NEW: a mark that reapplies one skill's ailment when another skill hits; the nearest shipped hook is `ailment_detonates_when_reapplied`. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 3 | Original | - |

Notes: H-3 reuses Skewer's pinned line (`CataclysmPinnedLine`, `ST.cpp:3512`). H-4: a piercing shot never detonates
(`Proj.cpp:1109-1160`, `!bPierces`); a flag letting it detonate at the end is one read site. H-5: `ScalingSource=Pierced`
is accepted by the generator and read by nothing (`ST.cpp:2845`). H-7: `ChargeTime` is acted only on Strikes
(`STs.cpp:816-828`). H-1 is not the shipped "Spells pierce" row, which is `Type.Spell` only.

#### War_2H_Crossbow_Special -- Bolt Trap (Special, Projectile placing a trap)
What it does now: a trap that fires one bolt at the first enemy within 3 m, pinning it 2 s; reserves 5 Fervour.
Built: yes (`PlacesTrap` acted `STs.cpp:1545`, trap minion `Minion.cpp:4272-4509`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-2HXB-S-1 | Your Bolt Trap fires 3 bolts in a fan at the enemy that sets it off, each bolt pinning the enemy it hits | One trap pins a small group | Trap builds | EXISTS: projectile_count. BUILT in War's batch 1 (#2882, 2026-12-09) with this sentence | S | 3 | PoE GMP | - |
| WAR-2HXB-S-2 | Your Bolt Trap's bolt ricochets to 2 more enemies, pinning each for 2 seconds | The pin chains through a pack | Trap builds | EXISTS when proposed: projectile_bounces. BUILT 2026-12-14 as `projectile_bounces` 2; the pin is the bolt's own 2 seconds, so the sentence says 2 and not 1 | S | 3 | PoE Chain | - |
| WAR-2HXB-S-3 | Your Bolt Trap's bolt pierces every enemy in a 14 meter line | The trap fires down a corridor | Corridor holders | EXISTS: projectile_pierce_all. BUILT in War's batch 1 (#2882, 2026-12-09), reworded to say what the rows do: "Your Bolt Trap's bolt pierces every enemy in a 14 meter line". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, War's batch 1 of skill enchantments, ruling 1 (the rewording rule)); the proposal said: "Your Bolt Trap's bolt pierces every enemy in a 14 metre line". | S | 4 | PoE Pierce support [M] | - |
| WAR-2HXB-S-4 | Your Bolt Trap is not used up: it fires at each enemy that enters its radius, once per enemy, for 6 seconds | One trap covers a doorway against a whole wave | Saboteur trap players | PARTIAL | S | 2 | D4 Eyes in the Dark (re-arm) | - |
| WAR-2HXB-S-5 | When your Bolt Trap goes off, it plants a new Bolt Trap 4 metres past the enemy it shot, armed at once, up to 3 times | The trap walks forward through a pack | Chase for trap players | NEW | M | 1 | D4 Eyes in the Dark | Saboteur Precision Placement (one trap at a time) cancels it; Overwhelming Presence reaches its cap faster |
| WAR-2HXB-S-6 | Your Bolt Trap is strapped to your crossbow instead of planted: it goes where you go and fires at the first enemy to come within 3 metres of you, then is spent | The planted trap becomes a guard you carry | Kiting 2H crossbow players | PARTIAL: things that follow their owner exist (`gadget_follow_within_metres`, `CataclysmPlayerClassStats.cpp:810`; `zone_follows_owner_percent`); a trap minion that follows is one read in `CataclysmMinion.cpp:4272-4509` | M | 2 | Original | Saboteur Lightning Rod: the carried trap is always within 10 metres, so it takes redirected hits and goes off at your feet |
| WAR-2HXB-S-7 | Your Bolt Trap is a sentry: it fires at the nearest enemy within 8 metres every 2 seconds for 8 seconds, then breaks | The trap becomes a short-lived turret | Gadget-and-trap hybrids | PARTIAL | M | 2 | PoE Ballista Totem | Saboteur Army of One / Bolted Together count it as a gadget |

Notes: S-1 to S-3 are distinct from the shipped "+1-4 projectile count" and "ricochet 1-4 times" rows, which require
`Type.Projectile`; Bolt Trap does not carry that tag (catalogue section 1). They reach the trap's shot through fact 1.
S-4 reuses Vanishing Trap's `TrapStrikesEach` + `TrapLifeSeconds` (keys_by_row). S-6: Bolt Trap is not piercing, so it
already blasts in Radius 0.5 where it stops (`Proj.cpp:1109-1160`); `area_of_effect` would not grow it because the row
has no `Type.AOE` tag (`ST.cpp:4437`), so a stat must reach the radius. S-7: `skill_slot_is_a_gadget` scoped to the
triple would convert the SLOT (`ASC.cpp:13012-13068`); whether a gadget casting a `PlacesTrap` row places a trap or
fires is not traced.

#### War_2H_Crossbow_Movement -- Recoil Dash (Movement, Blink backward)
What it does now: blink 6 m backward; the shot's blast knocks back enemies within 2.5 m.
Built: yes (`Backward` acted `STs.cpp:4676, 4976`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-2HXB-M-1 | Your Recoil Dash also fires 3 bolts forward in a fan as you fly back, each dealing 50% weapon damage | The escape doubles as an attack | Kiting crossbow builds | NEW | M | 3 | Original | - |
| WAR-2HXB-M-2 | Your Recoil Dash leaves a Bolt Trap where you stood, armed at once | Pursuers run into a trap | Trap builds | PARTIAL | S | 3 | PoE Trap support | Saboteur Trail of Wire also places a trap at the start: two traps per dash |
| WAR-2HXB-M-3 | Your Recoil Dash's blast sets off every trap of yours within 4 metres of it | The dash detonates a prepared minefield on demand | Trap builds | PARTIAL | S | 2 | Original | Saboteur The Last Surprise: setting off all traps at once is its payout condition |
| WAR-2HXB-M-4 | Your Recoil Dash fires its bolt into the nearest enemy within 2.5 metres instead of the ground: that enemy is pinned where it stands for 1.5 seconds instead of knocked back | You leave the closest chaser nailed down behind you | Kiting crossbow builds against melee | PARTIAL: `ForcedMovement=Pin` (`ApplyForcedMovementTo`, `ST.cpp:4217`); swapping the row's `Knockback` (`ApplyKnockbackTo`, `ST.cpp:4152`) for a pin on one target is one read site | S | 3 | Original | - |
| WAR-2HXB-M-5 | Your Recoil Dash launches you forward through enemies instead of back, and its blast goes off where you land | The escape becomes an engage | Melee-range crossbow players | PARTIAL when proposed. BUILT 2026-12-12 as `movement_forward_through_enemies` 1: the dash goes to the aim through enemy bodies, and its blast strikes only where it lands | S | 4 | LE Volatile Reversal (direction change) | - |
| WAR-2HXB-M-6 | Using Recoil Dash grants your heavy attack 30% increased attack speed for 3 seconds | Dash, then fire Siege Bolt sooner | Siege Bolt builds | REWORDED 2026-12-16 when Heavy skills lost their cooldowns: was "Using Recoil Dash resets your heavy attack's cooldown" (`cooldown_reset_heavy` on skill_use, BUILT in War's batch 1, #2882, 2026-12-09). Now an own stack of `attack_speed` scoped to Slot.Heavy, granted on skill_use by Recoil Dash's tags (the Event Tags column). BUILT | S | 3 | Original | - |

Notes: M-2 reuses `LeavesTrapAtDeparture` (Movement, `STs.cpp:5241-5243`). M-3 reuses Cavalry Charge's
`SetsOffTrapsWithin`. M-4 reuses Haymaker's `WallImpactPercent` (`ST.cpp:4176-4196`). M-5 needs a stat that clears
`Backward`. M-6 uses fact 5 and fact 9 (action/event pair not used by a shipped row); the shipped "next attack after
movement" rows use `movement_skill`, which cannot be scoped.

#### War_2H_Crossbow_Ultimate -- Artillery Strike (Ultimate, Projectile lob)
What it does now: lobs an explosive bolt up to 14 m that bursts in 6 m, bleeding everything caught.
Built: yes (`Arc` lob, `LobFlightSecondsFor` `Proj.cpp:171`; non-piercing blast)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-2HXB-U-1 | Your Artillery Strike's shell splits on impact into 4 bomblets that scatter 3-5 metres and burst in 2 metres for 30% of its damage each | One blast becomes a cluster that covers a wide area | Chase for area builds | NEW | L | 1 | PoE Split Arrow of Splitting | - |
| WAR-2HXB-U-2 | Your Artillery Strike fires 3 shells that land in a line 4 metres apart, nearest first, each dealing 40% less damage | A single crater becomes a creeping barrage | Players fighting long packs | PARTIAL | M | 2 | Original | - |
| WAR-2HXB-U-3 | Your Artillery Strike leaves ground in its crater for 6 seconds with 100% bleed chance against enemies in it | The blast holds the area afterwards | Bleed builds | PARTIAL: zone_at_impact_seconds + zone_applies_own_ailment. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 3 | PoE Earthshatter enchant | - |
| WAR-2HXB-U-4 | Your Artillery Strike scatters 3 proximity mines in its crater, armed at once and reserving no Fervour | Survivors of the blast step on mines | Trap builds | PARTIAL | S | 2 | D4 Eyes in the Dark | Saboteur Overwhelming Presence / Saturation count the mines as active traps |
| WAR-2HXB-U-5 | Your Artillery Strike is fired straight up and comes down 1.5 seconds later where you stood when you fired it, dealing 40% more damage | You call the shell on your own spot and lead enemies into it | Melee-range crossbow players | PARTIAL when proposed: `CastDelay` delays a release (`STs.cpp:1794-1807`); taking the landing point from the caster rather than the aim (`STs.cpp:1881-1899`) is one read site. BUILT 2026-12-14 as `projectile_lands_where_cast_after_seconds` 1.5 with `attack_damage` more 40 (the code the same day, #3361). The landing drawn for the 1.5 seconds was removed the same day: the owner ruled that player abilities need no ground marker (see `docs/DECISIONS.md`) | S | 3 | Original | - |
| WAR-2HXB-U-6 | Your Artillery Strike targets an enemy instead of a place, and the shell follows it, landing where it has moved | The lob cannot be walked out of | Boss killers | NEW | M | 2 | LE Shield Throw (homing) | - |

Notes: U-2 reuses the rack (`Count` + `Interval`, `STs.cpp:2075-2078`); a line of landing points is new. U-3: the row
zone's radius is the fixed 1.5 m times `AreaOfEffectMultiplier`, which applies because the row carries
`Type.AOE.PointBlank`. U-4 reuses Artillery Barrage's `LeavesTrapWhereItLands` (`STs.cpp:1904`). U-5 reuses
`ForcedMovement=Knockdown` (`ST.cpp:4217`). U-6: the aim is fixed at the press (`STs.cpp:1881-1899`). The generic
"+1-4 projectile count" row already fans this skill (it carries `Type.Projectile` and has a Speed), so I did not repeat it.

---

### Axe

#### War_Axe_Support -- Battle Rage (Support, SelfBuff)
What it does now: 8 s of +15% damage and +20% attack speed; each kill resets the duration.
Built: yes (`KillRefreshesDuration` acted `STs.cpp:3212`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-AXE-P-1 | Each kill during Battle Rage throws a free Thrown Axe at the nearest enemy | Kills chain into ranged ricochets | Chase for axe players | PARTIAL | M | 1 | Mjölner (trigger on hit) | Berserker Unstoppable Force: a second free attack per kill in Frenzy |
| WAR-AXE-P-2 | During Battle Rage, every blow you land has 100% bleed chance | The rage becomes a bleed applicator | Bleed builds | PARTIAL: Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | S | 3 | Original | - |
| WAR-AXE-P-3 | Each kill during Battle Rage adds 2 seconds to it instead of resetting it, with no limit, but it drains 3 Fervour per second | A long killing streak banks a long rage | Clear-speed players | PARTIAL | S | 2 | Original | - |
| WAR-AXE-P-4 | When Battle Rage ends, you roar and taunt every enemy within 8 metres for 3 seconds | The end of the rage pulls the next pack in | Melee builds with defences | PARTIAL | S | 4 | Original | - |
| WAR-AXE-P-5 | Battle Rage ends if you go 2 seconds without landing a blow, but each blow you land during it adds 1% attack speed, up to 30% | The rage rewards never stopping, not only killing | Fast dual-wield axe players | PARTIAL: `EveryBlow` notes each landed blow on a SelfBuff (`NoteBlowLanded`, `STs.cpp:2860, 3539`); a per-blow stack and an idle end are new | M | 3 | Original | Berserker Phantom Blades: if each echo counts as a landed blow, the stack fills about twice as fast |
| WAR-AXE-P-6 | Battle Rage can be used again while it runs: doing so ends it with one axe blow on the nearest enemy within 4 metres, dealing 25% weapon damage for each second the rage had left | You choose when to cash a long rage into one blow | Axe players who bank rage with kills | NEW when proposed. BUILT 2026-12-19 as `buff_press_again_blow_percent_per_second` 25 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: a press made after the key came up, while the rage runs, strikes the nearest living enemy within 4 m for 25% weapon damage for each second the rage had left and ends the rage; the cooldown is not touched. With no enemy within 4 m the press does nothing and the rage goes on (ruled 2026-12-19) | M | 2 | Original | - |
| WAR-AXE-P-7 | Battle Rage is shared with allies and minions within 6 metres when you cast it, and a kill by any of them resets the duration for all | The rage spreads across your side and any kill keeps it going | Minion and party axe players | PARTIAL: `AllyRadius` / `AllySharePercent` share a SelfBuff (`STs.cpp:4117-4227`); `KillRefreshesDuration` (`STs.cpp:3212`) counts only your kills | S | 3 | Original | - |

Notes: P-1: fact 8. P-2 reuses `EveryBlow` + `Ailment` on a SelfBuff (Unchained Fury, `STs.cpp:2860, 3539`). P-3 reuses
`DurationPer` with Kill (Danse Macabre, Butcher's Heat). P-4 reuses `Taunts` on a SelfBuff (`STs.cpp:4297-4315`), moved
to the buff's end. P-5: `explode_victim_for_killing_blow` exists on `kill`, but no condition asks "while Battle Rage
runs". P-6: `repeat_skill` on `attack_use` exists; the same "while this buff runs" condition is missing.

#### War_Axe_Heavy -- Cleaving Blow (Heavy, Strike)
What it does now: single-target chop; -20% armour for 8 s; 30% chance to bleed.
Built: yes (`ArmourRemoved` acted `ST.cpp:4055`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-AXE-H-1 | Your Cleaving Blow leaves the axe in the target for 4 seconds; your next Cleaving Blow on it pulls the axe out with +300% bleed chance, so its bleed lands at three times its strength or more | Alternating chops build to a big bleed | Single-target bleed builds | PARTIAL: Chance: above 100% the excess raises magnitude (`UCataclysmAilments::Application`, `CataclysmAilments.cpp:209-214`). | M | 2 | Lightning Arrow of Electrocution (sticks in the target) | - |
| WAR-AXE-H-2 | Your Cleaving Blow's armour reduction stacks up to 5 times on the same enemy | Repeated chops strip a boss bare | Boss killers | PARTIAL | S | 3 | Original | Berserker Warlord oath adds armour reduction on top |
| WAR-AXE-H-3 | Your Cleaving Blow sends a wave 6 metres forward that hits every enemy in its path for 40% of its damage | A melee chop also reaches the back line | Melee builds against ranged enemies | NEW | M | 3 | Original | - |
| WAR-AXE-H-4 | Your Cleaving Blow chops twice: the second chop lands 0.3 seconds later for 50% damage with 100% bleed chance | One press guarantees a bleed | Bleed builds | PARTIAL: Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | S | 3 | D4 Blood-bathed Aspect (delayed echo at less damage) | Berserker Phantom Blades: both chops echo |
| WAR-AXE-H-5 | A kill with Cleaving Blow refunds its mana cost, and your next Cleaving Blow within 3 seconds hits every enemy within 3 metres | Kills turn the single-target chop into a cleave | Chase for axe heavy builds | PARTIAL. REWORDED 2026-12-16 for the Heavy cooldown removal (`docs/DECISIONS.md`, 2026-12-16), as Mercy Stroke's kill rule reads; the proposal said: "A kill with Cleaving Blow resets its cooldown, and your next Cleaving Blow within 3 seconds hits every enemy within 3 metres". | S | 2 | Cleave of Rage (area grows from what the skill builds) | - |
| WAR-AXE-H-6 | Your Cleaving Blow leaves a 4 second pool of ground under the target with 100% bleed chance against enemies in it | The chop leaves a zone for the pack behind | Bleed builds | PARTIAL: zone_at_impact_seconds + zone_applies_own_ailment. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 4 | PoE Earthshatter enchant | - |
| WAR-AXE-H-7 | Your Cleaving Blow is thrown: the axe flies up to 8 metres, chops the first enemy with the same armour reduction and bleed chance, and drops beside it; until you walk over it you fight unarmed | The melee chop becomes a ranged throw you must fetch | Axe players who want reach on their heavy | PARTIAL when proposed; its note said a Strike delivered as a projectile was new, which was out of date: `strike_thrown_metres` already threw a strike (Gravepoint, 2026-12-12). BUILT 2026-12-13 as `strike_thrown_metres` 8 and `strike_thrown_drops_the_weapon` 1: the axe chops the first enemy along the throw and lies half a metre from it on the thrower's side; every skill but the basic attack is refused, the movement skill included, until the player walks within 1.5 m of it; a death or a cleared floor hands it back | M | 2 | Original | - |

Notes: H-1 reuses the buried weapon (`BuryInStruck`, `STs.cpp:2409`; `CataclysmBuriedWeapon`). H-2 reuses
`ArmourRemovedCap` (`ST.cpp:4055`, `Shape.h:778`). H-4: `repeat_skill` exists; a delay and a smaller second hit do not.
H-5: `cooldown_reset_event_skill` on `kill` exists (EXISTS half); "next use hits all within 3 m" needs a condition after a
kill that `use_hits_all_nearby` (`STs.cpp:449`) can read. H-7 reuses `ForcedMovement=Pull` (Snare Line). The shipped
180-degree heavy row already reaches this skill, so I did not propose an arc.

#### War_Axe_Special -- Thrown Axe (Special, Projectile)
What it does now: thrown axe that ricochets to 2 more nearby enemies; 40% bleed chance per hit.
Built: yes (`Bounces` acted through `LetItGlance` `STs.cpp:1509` and `GlanceOnwardFrom` `Proj.cpp:1052-1093`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-AXE-S-1 | Your Thrown Axe returns to your hand after its last ricochet, hitting every enemy on the way back for 50% damage | The throw comes back through the pack | Axe throwers | PARTIAL when proposed. BUILT 2026-12-12 as `shape_returns` 1 and `projectile_return_damage_percent` 50; a return now steers to the thrower's hand | S | 3 | PoE Returning Projectiles | - |
| WAR-AXE-S-2 | Each ricochet of your Thrown Axe splits it into 2 axes that fly to different enemies; split axes deal 40% less damage and do not split again | Ricochets fan out across a whole pack | Chase for axe throwers | NEW | L | 1 | TLI Web of Lightning / PoE Fork | Saboteur Crossfire repeats every split axe's hit from each device |
| WAR-AXE-S-3 | If you wield an axe in each hand, Thrown Axe throws both: the second leaves 0.25 seconds after the first and ricochets only to enemies the first did not hit | Dual-wield throws cover twice the enemies | Dual-wield axe players | PARTIAL: a timed second throw is the rack (`STs.cpp:2075-2078`); one use's shared "landed on" record (`JoinsAUse`, `Proj.cpp:962`); condition `dual_wielding` (`CataclysmStatPipeline.cpp:189`) | M | 2 | Original | Berserker Thousand Deaths (dual wield): in Frenzy each hit of both axes also chains |
| WAR-AXE-S-4 | Your Thrown Axe skips along the ground down your aim instead of ricocheting: it lands 3 times, 4 metres apart, and each landing strikes every enemy within 2 metres with its 40% bleed chance | A ricochet between enemies becomes a skipping line you aim down a corridor | Axe players clearing lines of enemies | NEW: nothing bounces a projectile off the ground; a ricochet only seeks another enemy (`GlanceOnwardFrom`, `CataclysmProjectile.cpp:1052`). BUILT 2026-12-13 as `projectile_skips` 3, `projectile_skip_metres` 4 and `projectile_skip_radius_metres` 2: every throw skips and none ricochets, landing at 4, 8 and 12 m along the aim whatever the range (ruled); each landing deals the throw's full hit with its bleed chance to every enemy within 2 m, each enemy struck once a throw (ruled); a wall ends it, a hop whose path along the ground is blocked not being made (ruled); extra projectiles skip along their own fan headings, and it does not return (ruled). The sentence is reworded from "can be thrown at the ground", because every throw skips (ruled) | M | 2 | Original | - |
| WAR-AXE-S-5 | Each ricochet of your Thrown Axe copies the bleeds on the enemy it leaves onto the next enemy it hits | Bleeds spread along the ricochet path | Bleed builds | PARTIAL | M | 3 | Original | - |
| WAR-AXE-S-6 | Your Thrown Axe ricochets toward the enemy with the most health within reach instead of the nearest | Ricochets seek the dangerous target | Elite and boss hunters | PARTIAL | S | 3 | LE Heartseeker (narrowed targeting) | - |
| WAR-AXE-S-7 | Enemies your Thrown Axe kills burst for 50% of the killing blow to every enemy within 4 meters | Kills along the path clear neighbours | Pack clearers | EXISTS: explode_victim_for_killing_blow on kill. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Enemies your Thrown Axe kills burst for 50% of the killing blow to every enemy within 4 meters". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, ruling 7); the proposal said: "Enemies killed by your Thrown Axe burst for 50% of the killing blow in 3 metres with 100% bleed chance". | S | 3 | Ngamahu's Flame | - |

Notes: S-1 reuses `Returns` (`Proj.cpp:1095`). S-3 reuses `ScalingSource=Bounce` (Carom, `STs.cpp:1518`); plain extra
bounces already come from the shipped "ricochet 1-4 times" row, so the new part is the per-bounce scaling. S-4 reuses
`OnDeath=Leap` (Harrower, `STs.cpp:2411-2460`). S-5 reuses Malefice's `SpreadCurses` (`STs.cpp:2026-2073`) for bleeds.
S-6 changes the choice in `GlanceOnwardFrom` (`Proj.cpp:1052-1093`). S-7: the shipped overkill row needs
`Type.AOE.PointBlank`, which Thrown Axe lacks, so this is new for it.

#### War_Axe_Movement -- Headlong Charge (Movement, Charge)
What it does now: 10 m charge that knocks aside enemies in the path; damage rises 5% per metre; bleeds.
Built: yes (`ScalingSource=Meter` read by `ScalingUnits`, `ST.cpp:2696-2851`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-AXE-M-1 | Your Headlong Charge carries the first enemy it hits to the end of the charge and slams it down for double the charge's damage | The charge removes one enemy from the pack | Single-target melee | PARTIAL. NOT BUILT, and not to be made as its own delivery: a War repeat of Cavalry Charge's WAR-SPR-M-3 (built 2026-12-19), locked out by the coordinating session 2026-12-19 for the reason the proposal gave: both make a War charge carry what it strikes to where the charge ends, so a War build would meet the same effect twice | S | 3 | Original | - |
| WAR-AXE-M-2 | Hold Headlong Charge to keep charging up to 20 metres, turning toward the cursor | A straight line becomes a steerable run that keeps scaling | Chase for axe melee | NEW | L | 2 | Original | - |
| WAR-AXE-M-3 | Your Headlong Charge ends in a 180 degree cleave at the end point for 100% of the charge's damage | The arrival hits the enemies you charged into | Pack clearers | PARTIAL | M | 3 | Original | - |
| WAR-AXE-M-4 | Enemies your Headlong Charge knocks aside are thrown into one another: each one they land on takes 50% of the hit and is knocked back as well | Knocked enemies become projectiles | Pack clearers | NEW when proposed. REWORDED AND BUILT 2026-12-19 with Molten Crush's `knockback_throws_into_others_percent` at 50, no new code (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`. The sentence said "dealing 50% of the charge's damage within 2 metres of where they land", a burst at the landing; it was reworded to the path rule Molten Crush's DEM-HAM-H-1 already built, which follows each body a push moved and strikes what it lands on, once per enemy per use. A cross-element repeat of DEM-HAM-H-1, allowed under the family rule (option B, 2026-12-19) | L | 3 | Original | - |
| WAR-AXE-M-5 | Your Headlong Charge leaves a 4 second trail of ground along its path with 100% bleed chance against enemies on it | Pursuers walk through bleed | Bleed builds | PARTIAL: Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 4 | Original | - |
| WAR-AXE-M-6 | A kill with Headlong Charge resets its cooldown, and the next charge within 2 seconds starts with the damage per metre already built | Chained charges keep their full damage | Chase for movement-heavy builds | PARTIAL | M | 1 | LE Shield Throw Focused Campaign (cooldown on condition) | Berserker Opportunist oath also resets the movement skill on entering Frenzy |
| WAR-AXE-M-7 | Your Headlong Charge stops at the first boss or heavily armoured enemy in its path and strikes it as if the whole 10 metres had been run | The charge becomes a ram that hits big targets at full strength | Axe players hunting bosses and armoured elites | PARTIAL: `IsBoss` (`CataclysmEnemyCharacter.h:446`), `IsHeavilyArmoured` (`CataclysmEnemyStrength.h:148`), Meter units in `ScalingUnits` (`ST.cpp:2696-2851`); ending a Charge on one target is new | M | 3 | Original | - |

Notes: M-1 reuses Cavalry Charge's `ForcedMovement=Drag`. M-3: a landing hit exists for Leap mode; a Charge arrival
strike is a second read site. M-5 reuses the `Ground*` rider and `LeaveGroundAlong` (`ST.cpp:4595`); no stat reaches
it. M-6: `cooldown_reset_event_skill` on `kill` exists; carrying the metre count over is new. M-2 would need a cap on
the 5% per metre, because the longer run raises the scaling with it. The shipped "deals
50-100% weapon damage along its path" and "explosion at start and end" rows already reach this skill and are not repeated.

#### War_Axe_Ultimate -- Skull Splitter (Ultimate, Strike, held)
What it does now: 0.5 s wind-up, 500% single-target blow; a kill explodes in gore that bleeds enemies within 5 m at 15 times strength.
Built: yes, with caveat (the wind-up root and the gore seen in play are on #3043's packaged-game list; `OnDeath=Gore` acted at `CataclysmWoundBurst.cpp:166`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-AXE-U-1 | If Skull Splitter does not kill, the target is stunned for 3 seconds and takes 30% more damage from all sources | A missed execute still sets up the kill | Boss killers | PARTIAL | S | 3 | Original | - |
| WAR-AXE-U-2 | An enemy killed by Skull Splitter's gore bleed within 3 seconds explodes in gore too, at half the strength, up to 3 times | One kill can chain through a pack | Chase for axe bleed builds | PARTIAL | M | 1 | Original | - |
| WAR-AXE-U-3 | Skull Splitter can be held up to 2 seconds; each extra 0.5 seconds adds 100% weapon damage and 1 metre to the gore | A choice between a quick blow and a huge one | Boss killers | NEW | M | 2 | LE Volatile Reversal Future Focus | - |
| WAR-AXE-U-4 | Using your movement skill during Skull Splitter's wind-up carries the blow with you: it lands on the nearest enemy where the movement ends | Close the gap without losing the wind-up | Axe players who charge into the execute | NEW: a held swing (`ChargeTime`, `STs.cpp:251, 808`) kept pending across another skill's movement | M | 2 | Original | - |
| WAR-AXE-U-5 | Skull Splitter hits every enemy within 2.5 meters in a 90 degree arc, but deals 30% less damage, and each one it kills bursts in gore, as its kills already do | The execute becomes a pack opener | Pack clearers | EXISTS: strike_arc_at_least_degrees. BUILT in War's batch 1 (#2882, 2026-12-09), reworded to say what the rows do: "Skull Splitter hits every enemy within 2.5 meters in a 90 degree arc, but deals 30% less damage, and each one it kills bursts in gore, as its kills already do"; the gore is the skill's own (`OnDeath` Gore in WeaponSkills.csv), not added by the row. The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, War's batch 1 of skill enchantments, ruling 1 (the rewording rule)); the proposal said: "Skull Splitter hits every enemy in a 90 degree arc for 30% less damage, and each one it kills explodes in gore". | S | 2 | Original | - |
| WAR-AXE-U-6 | Skull Splitter's gore throws 3 bone shards at the nearest enemies outside the blast, each dealing 100% weapon damage | The gore reaches past its radius | Pack clearers | NEW | M | 3 | Ngamahu's Flame (extra projectiles) | - |
| WAR-AXE-U-7 | Each kill with Skull Splitter has a 25%-50% chance to reset its cooldown | A clean kill can be repeated at once | Chase for kill-streak players | EXISTS: cooldown_reset_event_skill on kill. BUILT in #2882's first five (2026-12-04) | S | 2 | LE Shield Throw Focused Campaign | - |

Notes: U-1 reuses `DamageTakenIncreased` (Entangle, Warlord's Decree) and a stun Effect. U-2: the gore burst is
`CataclysmWoundBurst.cpp:166`; a burst caused by a burst is new. U-5: fact 6; the "30% less" price is a damage row scoped
to the triple; whether each killed enemy gets its own gore is per-target `OnDeath` and not traced. U-7: the shipped
cooldown-refund-on-kill row is `Type.Ranged` only.

---

### Crossbow

#### War_Crossbow_Support -- Suppressing Fire (Support, Projectile, placed)
What it does now: a 5 m volley zone at a spot up to 12 m away for 4 s that cripples enemies inside by 40%.
Built: yes (`Speed=0` resolved by `Land`, `STs.cpp:1695-1700`; ground rider `ST.cpp:4472`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-XB-P-1 | Enemies that stay inside your Suppressing Fire for 2 seconds are pinned for 1 second | The slow zone becomes a hold zone | Trap and turret builds | PARTIAL | S | 3 | Original | - |
| WAR-XB-P-2 | Suppressing Fire becomes a channel: the volley keeps falling while you stand still and hold the key, up to 8 seconds, costing 5 mana per second | You decide how long the zone lasts | Stand-and-shoot builds | NEW | M | 2 | TLI Blizzard: Freezing Point (conversion) | Saboteur Siege Mode rewards the same standing still |
| WAR-XB-P-3 | Each of your Bolt Turrets within 10 metres fires a 3 metre Suppressing Fire volley at the same spot | Turrets join the barrage | Chase for turret builds | PARTIAL | M | 1 | Original | Saboteur Magnum Opus already makes the eldest gadget cast it; with Army of One each turret multiplies it |
| WAR-XB-P-4 | Your Suppressing Fire sweeps forward 8 metres over its 4 seconds | The zone pushes through a pack instead of sitting still | Pack clearers | NEW when proposed. BUILT 2026-12-19 as `ground_sweeps_forward_metres` 8 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: the ground the volley leaves travels away from the caster, straight on from the caster to where it landed, 8 m over its life, moved as dungeon modifiers move ground (`ACataclysmGroundZone::TravelAt`), passing through walls as that ground does (ruled 2026-12-19) | M | 3 | D4 Gravitational Aspect (path change) | - |
| WAR-XB-P-5 | Your crossbow bolts that hit an enemy inside your Suppressing Fire ricochet once to another enemy inside it | The zone powers up your other shots | Crossbow builds | PARTIAL | M | 2 | PoE Chain | - |
| WAR-XB-P-6 | An enemy that dies inside your Suppressing Fire leaves a trip mine where it fell, armed at once, lasting 4 seconds | Kills inside the zone seed traps | Trap builds | PARTIAL | S | 2 | D4 Eyes in the Dark | Saboteur Where They Fall does the same for every device kill; together they double the copies |

Notes: The shipped zone rows (follow you, stagger on entry, slow, DoT) already reach this zone (fact 4), so none is
repeated. P-1 reuses Pin (`ST.cpp:4217`) with a time-inside counter. P-3 reuses `gadgets_copy_your_last_skill`
(`Minion.cpp:1164`), which is all-gadget. P-5: condition `target_in_your_zone` exists, but `projectile_bounces` is read
once at the throw (`STs.cpp:1428`), not per contact. P-6 reuses Where They Fall's action (`ASC.h:2364, 5124`).

#### War_Crossbow_Heavy -- Armor Piercing Bolt (Heavy, Projectile)
What it does now: a bolt that ignores 40% of the target's armour.
Built: yes (`ArmourIgnored` copied `CataclysmProjectile.cpp:326`, applied 702, 925)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-XB-H-1 | Your Armor Piercing Bolt ignores all of the target's armour when it strikes the target in the back | The bolt rewards flanking, or a taunt that turns enemies away | Mobile crossbow players and taunting party members | PARTIAL: rear hits are detected for `RearHits` (`ST.cpp:3343, 3385`); `ArmourIgnored` is copied onto the shot at `CataclysmProjectile.cpp:326` | S | 3 | Original | - |
| WAR-XB-H-2 | The armour your Armor Piercing Bolt ignores is removed from the target for 6 seconds, for every source | One shot opens the target for the whole party | Group and minion players | EXISTS when proposed: enemy_armor_removed on hit_dealt. BUILT 2026-12-14 as `enemy_armor_removed` 40 on `hit_dealt`, Stack Seconds 6, one stack | S | 4 | Original | - |
| WAR-XB-H-3 | Your Armor Piercing Bolt can strike your own Bolt Turret: for 8 seconds the turret's bolts ignore 40% of armour | You load your turret with the heavy's armour piercing | Crossbow turret builds | NEW: a shot that lands on its owner's gadget and hands it the shot's `ArmourIgnored`; per-turret effects cannot be told from a Ballista (the War status note, fact 3) | M | 2 | Original | Saboteur Bolted Together: one loaded bolted turret fires every merged turret's attacks with it |
| WAR-XB-H-4 | Your Armor Piercing Bolt shatters on the enemy it hits into 5 shards that fly on in a 60 degree cone, each dealing 30% damage and ignoring all armour | A single hit sprays the pack behind | Chase for crossbow builds | NEW | L | 1 | PoE Split Arrow of Splitting | Saboteur Crossfire repeats each shard's hit |
| WAR-XB-H-5 | Your Armor Piercing Bolt marks its target: the next 3 hits on it from any of your skills ignore 40% of its armour | The heavy sets up the rest of your kit | Mixed War builds | NEW | M | 3 | Original | - |
| WAR-XB-H-6 | Your Armor Piercing Bolt ricochets 1-2 times, each time to the enemy with the most armour within 10 metres | The shot seeks armoured targets | Elite hunters | PARTIAL | S | 2 | LE Heartseeker | - |
| WAR-XB-H-7 | Your Armor Piercing Bolt can be held for up to 2 seconds to steady the aim; each 0.5 seconds held makes it ignore 15% more armour, up to all of it | A quick shot or a slow aimed one through all armour | Boss killers with crossbows | PARTIAL: `ChargeTime` is acted on Strikes only (`STs.cpp:251, 808`); `ArmourIgnored` is copied onto the shot at `CataclysmProjectile.cpp:326` | M | 3 | LE Volatile Reversal Future Focus (option with a time cost) | Loses "Your heavy attack applies its full effect twice": `repeat_skill` excludes held skills (`WildMagicLeavesOut`) |
| WAR-XB-H-8 | Your Armor Piercing Bolt is fired from your gadget nearest your aim, if one stands, and flies 14 meters from there | Your machines become places to shoot from | Crossbow players whose gadgets stand ahead of them | PARTIAL when proposed, on 2026-12-21, after the rest of this table: Compel's row (DEM-STF-H-6) casts a lance through any creature commanded, and no stat took a gadget alone. BUILT 2026-12-21 as `projectile_fired_from_a_gadget` 1 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch13_2026_12_21.py`. It is your own shot at its own damage, only its start moves; a gadget is a turret, a ballista or a skill gadget and not a trap, at any distance from you; with none standing it is fired from you (2026-12-21) | S | 3 | Original (Compel's DEM-STF-H-6) | - |

Notes: H-1 loses the bolt's end blast, because a piercing shot never detonates (`Proj.cpp:661-671`). H-6: plain
ricochets already come from the shipped "ricochet 1-4 times" row; the new part is the most-armoured choice in
`GlanceOnwardFrom` (`Proj.cpp:1052-1093`). H-7 reuses `UCataclysmEnemyStrength::IsHeavilyArmoured`, which Sundering Arc's
`MoreAgainstHeavilyArmoured` asks (`ST.cpp:3366`).

#### War_Crossbow_Special -- Bolt Turret (Special, Deployable)
What it does now: places a turret that fires at the nearest enemy within 10 m every 1.5 s, applying bleed; stands until destroyed; reserves 15 Fervour.
Built: yes (placed and kept standing at `STs.cpp:6040-6090`; `Effect=Bleed` taught to its blows by `TeachTheRowsEffectsTo`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-XB-S-1 | Your Bolt Turret fires 3 bolts in a fan each volley, each bolt dealing 40% less damage | The turret covers a group instead of one target | Turret builds | NEW when proposed: the turret's shot was a blow at once, and a machine's fan (`machine_extra_bolts`, Ballista's) lowered only its extra bolts. BUILT 2026-12-14 as `machine_every_bolt_less_percent` 40 with `machine_extra_bolts` 2 (the code the same day, in the same change, which also gives the turret travelling bolts at 3000), both requiring `Item.Weapon.Crossbow, Element.War, Slot.Special` | M | 2 | PoE GMP | Saboteur Crossfire / Synchronized fire more often with more bolts |
| WAR-XB-S-2 | Your Bolt Turret deploys as a pair, 3 metres apart, each with half the health, reserving 15 Fervour between them | Two firing angles for one reserve | Turret builds | PARTIAL | S | 2 | PoE Ballista Totem (+2 totems) | Saboteur Army of One (+15% damage per gadget) and Bolted Together double their gain |
| WAR-XB-S-3 | Using Bolt Turret while one stands moves it to the new spot with its health kept | The turret repositions with the fight | Mobile turret players | NEW | M | 3 | Original | - |
| WAR-XB-S-4 | Your Bolt Turret walks after you, staying within 6 metres, and keeps firing as it moves | The turret follows a moving player | Mobile turret players | PARTIAL | S | 3 | Original | Saboteur Walking Arsenal is the same effect for every gadget; together they are redundant |
| WAR-XB-S-5 | Every 5 kills your Bolt Turret makes add a bolt to its volley, up to 3 extra, for as long as it stands | A long-standing turret grows stronger | Chase for turret builds | NEW | M | 1 | Cleave of Rage (grows from what the skill builds) | Saboteur Bolted Together and Magnum Opus favour one long-standing turret |
| WAR-XB-S-6 | When your Bolt Turret is destroyed, it fires 12 bolts in a circle, each dealing 100% of its bolt damage | Losing the turret punishes what killed it | Turret builds | PARTIAL | S | 3 | Original | Saboteur Scrap Mines also leaves a trap on its destruction |
| WAR-XB-S-7 | Your Bolt Turret fires at the last enemy you hit instead of the nearest, if it is within range | You aim the turret by attacking | Boss killers | PARTIAL | S | 4 | Original | - |

Notes: Minion blows are not reached by `projectile_count` (it is read by the projectile skill, `STs.cpp:1460-1487`),
so S-1 and S-5 are new. S-2 reuses `Count` / `Minions=BoltTurret:N` (`STs.cpp:6233`). S-4 reuses
`gadget_follow_within_metres` (player-wide, `CataclysmPlayerClassStats.cpp:810`). S-6 reuses the
`minion_death_blast_*` stats. S-7 changes the gadget's target choice; `gadgets_target_most_health` is all-gadget
(`Minion.cpp:558`). Fact 3: none of these can be scoped to the turret alone today.

#### War_Crossbow_Movement -- Grapple (Movement, Charge)
What it does now: pull yourself to a point up to 14 m away, passing through enemies; a trip mine is left where you started.
Built: yes (`LeavesTrapAtDeparture` acted `STs.cpp:5241-5243`; `PassesThroughEnemies` `STs.cpp:5174`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-XB-M-1 | Aimed at an enemy, your Grapple pulls the enemy to you instead, and the trip mine is left where it stood | The escape becomes a pull | Melee-range crossbow builds | PARTIAL when proposed. BUILT 2026-12-19 as Reel's `movement_hauls_the_enemy_in` 1 on a row naming Grapple, no new stat (DEM-WHP-M-1's haul, reused as ruled 2026-12-19) (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: aimed at an enemy, the caster stays, the line to that enemy is struck, the aimed enemy alone is pulled to the caster, stopping at any body in its way as every pull does, and the trip mine is left where it stood | M | 3 | Original | - |
| WAR-XB-M-2 | Your Grapple leaves a trip mine at both ends | Both the start and arrival are mined | Trap builds | PARTIAL | S | 3 | PoE Trap support | Saboteur Trail of Wire adds a third trap per use |
| WAR-XB-M-3 | Your Grapple's line stays strung between its two ends for 4 seconds; an enemy crossing it is pinned for 1 second and takes 50% weapon damage | The path becomes a tripwire | Chase for trap builds | PARTIAL | M | 2 | Original | Saboteur Cat's Cradle uses the same wire and pin; together they pin twice |
| WAR-XB-M-4 | Use Grapple again within 2 seconds to swing back to where you started, setting off its trip mine as you pass | A two-way move that triggers your own mine | Kiting trap players | PARTIAL | M | 2 | LE Volatile Reversal Future Focus (second jump) | - |
| WAR-XB-M-5 | Your Grapple's trip mine fires 4 bolts outward when it goes off, each hitting the first enemy in its direction | The mine covers more ground | Trap builds | NEW | M | 3 | Ngamahu's Flame (extra projectiles) | - |
| WAR-XB-M-6 | Grappling onto one of your Bolt Turrets picks it up and places it again at your arrival point | You carry your turret | Turret builds | NEW | M | 3 | Original | - |

Notes: M-1 reuses `ForcedMovement=Pull` (Snare Line). M-2 adds an arrival trap beside `LeavesTrapAtDeparture`. M-3
reuses the device wire (`CataclysmDeviceWire.h`, `StepCatsCradle`). M-4 reuses `Mode=Recall` (Grave Return). The
shipped path-damage row already reaches Grapple (a Charge), so it is not repeated.

#### War_Crossbow_Ultimate -- Artillery Barrage (Ultimate, Projectile rack)
What it does now: after 1 s, 18 bolts fall over 3 s on a 6 m area; each lays a proximity mine, armed at once, reserving no Fervour.
Built: yes (rack `STs.cpp:2075-2078`, `ScatterPoint` 1863, `LeavesTrapWhereItLands` 1904)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-XB-U-1 | Your Artillery Barrage follows your aim while it falls, moving toward the cursor at 4 metres per second | The barrage chases a moving pack | Mobile crossbow players | NEW when proposed. BUILT 2026-12-14 as `projectile_rack_follows_aim_metres_per_second` 4 (the code the same day, #3365). The marked point moves toward the aimed point before each bolt after the first, by at most the speed over the time between bolts, and never past it (ruled 2026-12-14; see `docs/DECISIONS.md`) | M | 2 | D4 Gravitational Aspect (path change) | - |
| WAR-XB-U-2 | Your Artillery Barrage drops 27 bolts over the same 3 seconds, each dealing 25% less damage | A denser carpet of mines | Trap builds | PARTIAL | S | 3 | PoE GMP (more projectiles for less each) | Saboteur Saturation and Overwhelming Presence count every mine |
| WAR-XB-U-3 | Your Artillery Barrage's bolts lay no mines; instead each bolt bursts twice, the second burst 0.5 seconds later for 50% damage | Trades the minefield for direct damage | Damage-focused players | NEW when proposed. BUILT 2026-12-14 as `projectile_rack_bursts_twice_percent` 50 (the code the same day, #3365). A value above nought also lays no mines; the 0.5 seconds is fixed in code, and the second burst lays the row's named effects again (ruled 2026-12-14; see `docs/DECISIONS.md`) | M | 3 | D4 Aspect of Frozen Orbit | - |
| WAR-XB-U-4 | Your Artillery Barrage's bolts each land on a different enemy within 8 metres of the mark instead of scattering | Every bolt finds a target | Single-pack clearers | PARTIAL | S | 3 | Original | - |
| WAR-XB-U-5 | Each of your Bolt Turrets fires its own Artillery Barrage at its nearest enemy for 30% of the damage | Turrets turn the ultimate into many barrages | Chase for turret builds | PARTIAL | M | 1 | Original | Saboteur Magnum Opus / Army of One: each turret already adds a cast or damage |
| WAR-XB-U-6 | Your Artillery Barrage lays its mines in a ring around the edge of its 6 metre area instead of where each bolt falls | Enemies caught inside must cross a ring of mines to leave | Trap builds that hold packs in place | PARTIAL: `LeavesTrapsInARing` with `RingRadius` places a ring (`STs.cpp:3959-3977`); the rack's mines come from `LeavesTrapWhereItLands` (`STs.cpp:1904`) | S | 3 | Original | Saboteur Cat's Cradle: 18 mines about 2 metres apart wire the whole ring shut |
| WAR-XB-U-7 | Your Artillery Barrage ends with one heavy shell at the mark for 300% of a bolt's damage in 6 metres | A finishing blast after the rain | Boss killers | PARTIAL | S | 3 | Original | - |

Notes: U-2: no stat raises a rack's `Count` (catalogue section 1). U-4 reuses `TargetMode=All` (`NextThrowTarget`,
`STs.cpp:2129-2169`). U-5 reuses `gadgets_copy_your_last_skill` (all-gadget). U-6 reuses the trap creep
(`trap_creep_metres_per_second`, player-wide). U-7 reuses `FinalHitPercent` (`STs.cpp:697-699`, Strikes only).

---

### Dagger

#### War_Dagger_Support -- Smoke Bomb (Support, SelfBuff with ground)
What it does now: a 5 m cloud at your feet for 3 s that cripples enemies inside by 40%; you gain +20% evasion while it lasts.
Built: yes, with caveat (the cloud "as drawn" is on #3043's packaged-game list; the cloud is laid at `STs.cpp:2857` / `CloudLaidThisCast` 3984)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-DAG-P-1 | While you stand in your Smoke Bomb, every hit you land counts as a hit from behind | The cloud enables back-stab bonuses from any angle | Chase for dagger builds | PARTIAL | M | 2 | Original | - |
| WAR-DAG-P-2 | Your Smoke Bomb hides 3 proximity mines inside the cloud, which arm when the cloud clears | Enemies that chase you into the smoke step on mines | Trap builds | PARTIAL | S | 2 | Original | Saboteur Precision Placement (one trap) keeps only the last mine |
| WAR-DAG-P-3 | An enemy that leaves your Smoke Bomb stops attacking you for 2 seconds | The cloud breaks enemy focus | Evasion builds | NEW | M | 3 | Original | - |
| WAR-DAG-P-4 | Your Smoke Bomb is thrown up to 10 metres and you blink into the cloud | The support doubles as an escape | Mobile dagger players | NEW when proposed. BUILT 2026-12-21 as `buff_ground_thrown_metres` 10 (the code 2026-12-10); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. A wall stops the blink and not the cloud | M | 3 | Original | - |
| WAR-DAG-P-5 | Evading a hit inside your Smoke Bomb releases a fresh 3 metre cloud where you stand, at most once per second | Evasion extends the smoke | Evasion builds | NEW | M | 2 | LE Sigeon's Reprisal (reaction on defence) | Saboteur Counterfire also answers each evade |
| WAR-DAG-P-6 | Using Smoke Bomb resets your movement ability's cooldown | Smoke, then dash again at once | Mobile dagger players | EXISTS: cooldown_reset_movement on skill_use. BUILT in War's batch 1 (#2882, 2026-12-09) with this sentence | S | 3 | Original | - |

Notes: The shipped zone rows (follow you, stagger on entry, slow, DoT) already reach this cloud (fact 4), so none is
repeated. P-1 reuses `RearHits` (Danse Macabre, `ST.cpp:3343, 3385`). P-2 reuses `LeavesTrapsInARing` on a SelfBuff
(`STs.cpp:3959-3977`). P-6: fact 5 and fact 9.

#### War_Dagger_Heavy -- Gut Wire (Heavy, Strike placing a trap)
What it does now: lays a wire 2.5 m long across the aim, a metre ahead, that cuts the next enemy to cross it, bleeding it at double strength; reserves 5 Fervour.
Built: yes (`PlacesTrap` acted `ST.cpp:3040`, `STs.cpp:175`; `AilmentMagnitude` parsed and applied)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-DAG-H-1 | Your two most recent Gut Wires are joined by a wire up to 6 metres long; an enemy crossing it sets off both | Two traps guard a line | Trap builds | PARTIAL | M | 2 | Original | Saboteur Cat's Cradle wires every device together; this is its two-trap version |
| WAR-DAG-H-2 | Your Gut Wire is not used up: it cuts each enemy that crosses it, once each, for 5 seconds | One wire bleeds a whole wave | Trap builds | PARTIAL when proposed. BUILT 2026-12-21 as `trap_cuts_each_for_seconds` 5 (the code 2026-12-21); its workbook row was written 2026-12-22 by `tools/apply_code_built_rows_batch14_2026_12_22.py`. The 5 seconds are counted from placing, in place of the 20 a wire otherwise waits; a row that lengthens how long traps last lengthens them, and "Traps do not expire" does not. The wire gives its Fervour back when it ends. With the row that has it cut every enemy within 1 meter, each cut takes those whom this wire has not cut yet (2026-12-21) | S | 3 | D4 Eyes in the Dark | - |
| WAR-DAG-H-3 | Your Gut Wire drags the enemy that sets it off onto the wire and holds it there for 1.5 seconds | The trap also holds | Crowd-control trap builds | PARTIAL | S | 3 | Original | - |
| WAR-DAG-H-4 | An enemy killed by Gut Wire's bleed leaves a new Gut Wire where it fell, armed at once and reserving no Fervour | Kills reseed the trap line | Chase for dagger trap builds | PARTIAL | M | 1 | D4 Eyes in the Dark | Saboteur Where They Fall makes a copy per kill too; together two per kill |
| WAR-DAG-H-5 | Your Gut Wire lays 3 wires in a fan in front of you, each its own trap reserving 5 Fervour | One press mines a front | Trap builds | NEW | M | 2 | PoE GMP (spread) | Saboteur Precision Placement keeps one; Overwhelming Presence fills its cap at once |
| WAR-DAG-H-6 | Applying Gut Wire's bleed to an enemy already bleeding from it deals the rest of the old bleed at once | Re-triggering cashes in the bleed | Bleed burst builds | PARTIAL | S | 3 | Original | - |
| WAR-DAG-H-7 | Your Gut Wire cuts every enemy within 1 meter of the enemy that sets it off, not only that one | A single-target trap becomes a group trap | Trap builds | EXISTS: strike_arc_at_least_degrees. BUILT in War's batch 1 (#2882, 2026-12-09), reworded to say what the rows do: "Your Gut Wire cuts every enemy within 1 meter of the enemy that sets it off, not only that one". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, War's batch 1 of skill enchantments, ruling 1 (the rewording rule)); the proposal said: "Your Gut Wire cuts every enemy within its reach, not only the first". | S | 3 | Original | - |

Notes: H-1 reuses the device wire (`CataclysmDeviceWire.h`). H-2 reuses `TrapStrikesEach` + `TrapLifeSeconds`. H-3
reuses Snare Line's `ForcedMovement=Pull,Pin` on a trap row. H-4 reuses Where They Fall's action (`ASC.h:5124`). H-6
reuses `ailment_detonates_when_reapplied`, shipped only for Void Splinter with no RequiredTags; whether it is asked with
the applying skill's tags is not traced. H-7: fact 6 (row of 360 on the triple lifts `MaxTargets=1`) and fact 1.

#### War_Dagger_Special -- Proximity Mine (Special, Strike placing a trap)
What it does now: plants a mine that arms after 0.5 s and blasts 3 m when an enemy enters, bleeding everything caught; reserves 5 Fervour.
Built: yes (`PlacesTrap` + `ArmingSeconds` acted in the trap minion, `Minion.cpp:4272-4509`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-DAG-S-1 | Your Proximity Mine lets the first enemies pass: it goes off only when 3 enemies are inside its 3 metre blast, or 3 seconds after the first one entered | The mine waits for a crowd | Trap players clearing packs | PARTIAL: the trap minion's trigger check (`CataclysmMinion.cpp:4272-4509`); counting enemies and a wait are new | S | 3 | Original | - |
| WAR-DAG-S-2 | Your Proximity Mine throws 3 smaller mines 3 metres out when it goes off, each armed after 0.5 seconds and dealing 40% of its damage; they do not split again | One mine becomes a cluster | Chase for trap builds | NEW | M | 1 | PoE Split Arrow of Splitting | Saboteur Saturation (+5% evasion per trap) and Overwhelming Presence count the small mines |
| WAR-DAG-S-3 | Your Proximity Mine can be thrown up to 10 metres instead of planted at your feet | Mines are placed at range | Ranged trap builds | NEW when proposed. BUILT 2026-12-10 as `trap_thrown_metres` 10 | S | 4 | Original | - |
| WAR-DAG-S-4 | Your Proximity Mine sticks to the enemy that sets it off and blasts 1 second later where that enemy is | The blast is carried into the pack | Trap builds | NEW | M | 3 | Lightning Arrow of Electrocution (sticks in the target) | - |
| WAR-DAG-S-5 | Planting a Proximity Mine within 2 metres of another of yours stacks it onto that mine: one mine that blasts for 60% more damage for each mine in the stack, up to 4 | Mines are built up in one spot instead of spread | Single-target trap builds against bosses | PARTIAL: Bolted Together merges a gadget placed near another (`CataclysmMinion.cpp:1372`); a trap version is new | M | 2 | Saboteur Bolted Together (a passive of this game) | Saboteur Precision Placement: a stack counts as one active trap, so it gets around the one-trap limit |
| WAR-DAG-S-6 | Your Proximity Mine reserves no Fervour while you are within 6 metres of it, but goes off where it lies the moment you move farther away | Mines are free, but only while you stay beside them | Trap players short of Fervour who hold one spot | NEW: a trap whose reservation and trigger depend on its owner's distance | M | 3 | Original | - |
| WAR-DAG-S-7 | Your Proximity Mine is a shaped charge: it blasts a 90 degree cone 6 metres long toward the enemy that set it off, instead of a 3 metre circle | Reach traded for width | Corridor holders | PARTIAL | S | 3 | Original | - |

Notes: S-1 reuses `trap_creep_*` (player-wide, fact 2). S-5 and S-6 reach the trap's cast through fact 1; S-6's zone is
laid from the Strike path (`STs.cpp:295`) because the row states no ground. S-7: `Angle` and `Radius` are row keys;
`strike_arc_at_least_degrees` only widens, so a stat that sets them is new.

#### War_Dagger_Movement -- Vanishing Trap (Movement, Blink)
What it does now: teleport up to 12 m; if you passed an enemy, a blade trap lasting 4 s is left at your start, striking each enemy once.
Built: yes, with caveat (the trap seen in play is on #3043's packaged-game list; `DepartureTrapNeedsEnemyWithin` acted `STs.cpp:5238-5240`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-DAG-M-1 | Your Vanishing Trap always leaves its blade trap, whether or not you passed an enemy | The trap is placed on demand | Trap builds | PARTIAL | S | 4 | Original | - |
| WAR-DAG-M-2 | Your Vanishing Trap leaves a decoy where you stood that enemies attack for 2 seconds | Enemies lose you as you vanish | Evasion builds | PARTIAL | M | 2 | Original | - |
| WAR-DAG-M-3 | Your Vanishing Trap cuts every enemy between your start and end for 60% weapon damage with 100% bleed chance | The teleport becomes an attack line | Bleed dagger builds | PARTIAL: Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | S | 3 | Original | - |
| WAR-DAG-M-4 | Aimed at an enemy, your Vanishing Trap swaps places with it, and it lands on the blade trap | Pull an enemy into your trap and escape at once | Chase for dagger trap builds | PARTIAL | M | 2 | Original | - |
| WAR-DAG-M-5 | Each enemy your Vanishing Trap's blade trap cuts takes 1 second off Vanishing Trap's cooldown | Busy traps refund the teleport | Mobile trap players | PARTIAL | S | 3 | LE Shield Throw Focused Campaign | - |
| WAR-DAG-M-6 | Your Vanishing Trap leaves a blade trap beside every enemy you passed, up to 4, not only at your start | A teleport through a pack mines it | Chase for trap builds | NEW when proposed. BUILT 2026-12-19 as `movement_traps_beside_passed_enemies` 4 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: where the start trap is left (an enemy within 1.5 m of the line), a blade trap is also left where each enemy within 1.5 m of the line stands, nearest the start first, up to 4. Each trap is its own and strikes the enemy that sets it off; traps that enemies set off one at a time each strike, with no record shared between them (the trap ruling of 2026-12-05, kept 2026-12-19) | M | 1 | Original | Saboteur Saturation (+5% evasion per trap) and Overwhelming Presence fill from one teleport |
| WAR-DAG-M-7 | You are untargetable for 1 second after your Vanishing Trap | The teleport becomes a true vanish | Evasion builds | PARTIAL | S | 3 | Original | Saboteur Thin Air also hides you while moving |

Notes: M-1 needs a stat that clears `DepartureTrapNeedsEnemyWithin`. M-2 reuses a taunting deployable (Effigy's
`Taunts`, `CataclysmNecromancerArmy.cpp:641`). M-3: `movement_path_damage_percent` acts in Charge mode only
(`STs.cpp:4588`), so the shipped path-damage row misses this Blink. M-4 reuses `Mode=Swap`. M-5 reuses `RefundsCooldown`
(`ST.cpp:1873-1915`). M-7 reuses `Untargetable` (`STs.cpp:4881`).

#### War_Dagger_Ultimate -- Death by a Thousand Cuts (Ultimate, SelfBuff)
What it does now: 5 mines in a 3 m ring and a 5 s evasive frenzy (+30% evasion); mines going off during it bleed at double strength; the rest go off when it ends.
Built: yes, with caveat (the ring of mines seen in play is on #3043's packaged-game list; `LeavesTrapsInARing` acted `STs.cpp:3959-3977`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-DAG-U-1 | Your Death by a Thousand Cuts mines circle you at 3 metres during the frenzy and go off on any enemy they touch | The ring moves with you | Chase for dagger builds | NEW | L | 1 | D4 Gravitational Aspect (orbit) | - |
| WAR-DAG-U-2 | Each enemy that sets off a mine during the frenzy adds a new mine to the ring, up to 10 | A busy fight keeps the ring full | Trap builds | NEW | M | 2 | D4 Eyes in the Dark (re-arm) | Saboteur Saturation counts each mine |
| WAR-DAG-U-3 | Your Death by a Thousand Cuts lays 8 mines in two rings, 4 at 2 metres and 4 at 5 metres | A wider, layered minefield | Trap builds | PARTIAL | S | 3 | Original | - |
| WAR-DAG-U-4 | When the frenzy ends, the remaining mines are flung at the nearest enemies within 8 metres instead of going off where they lie | Unused mines are not wasted | Trap builds | NEW | M | 2 | Original | - |
| WAR-DAG-U-5 | Evading a hit during the frenzy plants a mine under the attacker, at most once per second | Evasion turns into mines | Evasion builds | PARTIAL | M | 2 | LE Sigeon's Reprisal | Saboteur Counterfire also answers each evade with a device |
| WAR-DAG-U-6 | Death by a Thousand Cuts drags every enemy within 6 metres into the ring when it starts | The ring is filled before it arms | Pack clearers | PARTIAL | S | 3 | Original | - |
| WAR-DAG-U-7 | Your Death by a Thousand Cuts lays its ring of mines around the enemy nearest your cursor within 8 metres instead of around you | The ring is dropped on a target, not on yourself | Dagger players fighting bosses or ranged packs | PARTIAL when proposed: `LeavesTrapsInARing` centres on the caster; a centre taken from the aim is one read site. BUILT 2026-12-14 as `buff_ring_on_aimed_enemy_metres` 8 (the code the same day, #3365). With no enemy within 8 metres the ring is laid round the caster (ruled 2026-12-14; see `docs/DECISIONS.md`) | S | 3 | Original | - |

Notes: U-3 needs a stat on `LeavesTrapsInARing` / `RingRadius`. U-5 reuses Counterfire's evade answer (Saboteur
capstone_100, built) for one skill. U-6 reuses `ForcedMovement=Pull`. U-7 relies on fact 1 holding for ring mines (they
cast their own row; not traced beyond `Minion.cpp:4447-4450`).

---

### Fist

#### War_Fist_Support -- Iron Skin (Support, SelfBuff)
What it does now: 10 s of +30% armour and 60% shorter staggers; a hit that would stagger you instead grants 10% damage for 3 s.
Built: yes, with caveat (both stagger behaviours are on #3043's packaged-game list; `StaggerBecomesDamage` acted at `CataclysmSkillEffects.cpp:4683`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-FST-P-1 | While Iron Skin runs, each time it turns a stagger into its bonus damage, it also releases a 4 metre shockwave that staggers enemies for 1 second | Being staggered staggers them back | Melee tanks | PARTIAL when proposed. REWORDED AND BUILT 2026-12-19 as `buff_stagger_shockwave_metres` 4 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`. The sentence said a stagger "instead releases" the shockwave, which would replace Iron Skin's own 10% bonus; the coordinating session kept the bonus and tied the shockwave to it: one shockwave each time a stagger is turned into the bonus, none for a stagger that lands while the bonus runs. Each enemy is staggered through `UCataclysmSkillEffects::ApplyStagger`, the one path every stagger takes, so stagger immunity, immunity to all crowd control, the health ceiling and the duration stats apply; no damage | M | 2 | Original | - |
| WAR-FST-P-2 | Iron Skin taunts every enemy within 8 metres for 3 seconds when cast | The buff pulls aggro onto you | Party tanks | PARTIAL | S | 3 | Original | - |
| WAR-FST-P-3 | While Iron Skin runs, enemies that hit you in melee are pushed 2 metres away | Melee attackers lose contact | Melee tanks | PARTIAL | S | 4 | Original | - |
| WAR-FST-P-4 | Iron Skin stores 20% of the damage you take while it runs and releases it in a 5 metre blast when it ends | Damage taken becomes damage dealt | Chase for Bulwark builds | PARTIAL | S | 2 | Original | Bulwark Blood for Blood / Wrathful Presence also convert damage taken; together they double-count it |
| WAR-FST-P-5 | While Iron Skin runs you cannot be knocked back, pulled or pinned | The buff becomes an anti-displacement window | Melee builds | PARTIAL | S | 4 | Original | Bulwark Immovable Object pays out per CC ignored; this feeds it |
| WAR-FST-P-6 | While Iron Skin runs, every 3rd hit you take triggers a free Haymaker against the attacker | Taking hits throws punches | Chase for fist builds | PARTIAL | M | 1 | LE Sigeon's Reprisal | Bulwark Riposte also counter-attacks on block; with both, blocks and hits each answer |

Notes: P-1 reuses the `StaggerBecomesDamage` interception as its trigger. P-2 reuses `Taunts` on a SelfBuff
(`STs.cpp:4297-4315`). P-3 reuses Knockback (`ST.cpp:4152`) on a hit taken. P-4 reuses `StoresFromHitTaken`
(`STs.cpp:3369-3374`). P-5 reuses `Immune` on a SelfBuff (Unbroken: Displacement). P-6: fact 8.

#### War_Fist_Heavy -- Haymaker (Heavy, Strike)
What it does now: single-target hook that knocks back 4 m; +100% weapon damage if the target hits a wall.
Built: yes (`WallImpactPercent` acted `ST.cpp:4176-4196`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-FST-H-1 | The enemy your Haymaker sends flying hits other enemies in its path for 50% of the punch's damage and knocks them back 2 metres | The target becomes a projectile | Chase for fist builds | NEW | L | 1 | Original | - |
| WAR-FST-H-2 | Your Haymaker's wall impact releases a 3 metre shockwave at the wall that staggers enemies for 1 second | Walls become area attacks | Corridor fighters | PARTIAL. NOT BUILT, and not to be made as its own delivery: a War repeat of Iron Skin's WAR-FST-P-1 (built 2026-12-19), locked out by the coordinating session 2026-12-19: both release a shockwave that staggers the War Fist user's enemies for 1 second, so a War build would meet the same effect twice | S | 3 | Original | - |
| WAR-FST-H-3 | Your Haymaker hooks the target 4 metres toward you instead of away, and stuns it for 1 second | The knockback becomes a pull | Melee builds against ranged enemies | PARTIAL | S | 3 | Original | - |
| WAR-FST-H-4 | Your Haymaker knocks the target toward your cursor instead of straight away from you, up to 90 degrees off | You choose the wall or the pack the target flies into | Fist players who play around walls | PARTIAL when proposed: the knockback direction is set in `ApplyKnockbackTo`; taking it from the aim is one read site. BUILT 2026-12-14 as `strike_knockback_toward_aim_degrees` 90 (the code the same day, #3365). The shove goes through the same knockback, so a target that cannot be knocked back is still not moved, and an aim on the target knocks straight away (ruled 2026-12-14; see `docs/DECISIONS.md`) | S | 3 | Original | - |
| WAR-FST-H-5 | Haymaker can be held for up to 1.5 seconds; held fully, it knocks back 10 metres and the wall impact deals 300% weapon damage | A tap punch or a launched one | Boss killers near walls | PARTIAL | M | 2 | LE Volatile Reversal Future Focus | Loses "Your heavy attack applies its full effect twice" (`repeat_skill` excludes held skills) |
| WAR-FST-H-6 | An enemy killed by Haymaker's wall impact bursts, rolling 100% bleed chance on every enemy within 3 metres | Wall kills spread bleed | Bleed fist builds | PARTIAL: Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | S | 3 | Original | - |
| WAR-FST-H-7 | Your Haymaker knocks the target 1 metre further and adds 25% to its wall impact for each of your other fist blows that hit it in the last 3 seconds, up to 4 | Haymaker becomes the finisher of a punch combination | Fist players who weave basic punches | NEW: a per-target count of recent blows read by the strike; `WallImpactPercent` is acted at `ST.cpp:4176-4196` | M | 3 | Original | - |

Notes: H-2: the wall impact point is known at `ST.cpp:4176-4196`; a blast there is one read site. H-3 reuses
`ForcedMovement=Pull`. H-5: `ChargeTime` exists on Strikes (`STs.cpp:816-828`) as a fixed hold; a variable hold that
scales is new. H-6 reuses Skull Splitter's `OnDeath=Gore` (`CataclysmWoundBurst.cpp:166`). H-7: the shipped
refund-on-kill row is `Type.Ranged` only.

#### War_Fist_Special -- Bolas (Special, Projectile)
What it does now: thrown bolas that pin the target 3 s; 40% chance to bleed.
Built: yes (`ForcedMovement=Pin` acted `ST.cpp:4217`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-FST-S-1 | Your Bolas tie the enemy hit to the nearest enemy within 5 metres; neither can move more than 3 metres from the other for 4 seconds | Two enemies are bound together | Crowd-control builds | PARTIAL | M | 2 | Original | - |
| WAR-FST-S-2 | Your Bolas pull every enemy within 2 metres of the target in and pin them too | One throw pins a cluster | Pack fighters | PARTIAL | S | 3 | Original | - |
| WAR-FST-S-3 | Your Bolas trip the target: it is knocked down for 1.5 seconds instead of pinned, and takes 30% more damage while down | The pin becomes a vulnerability window | Burst builds | PARTIAL | S | 3 | Original | - |
| WAR-FST-S-4 | Your Bolas are lobbed to the aimed spot and wrap every enemy within 2.5 metres of where they land | A single-target throw becomes an area pin | Crowd-control builds | PARTIAL when proposed. BUILT 2026-12-12 as `projectile_lobbed_radius_metres` 2.5: the shot is lobbed and its landing blast pins | S | 3 | Original | - |
| WAR-FST-S-5 | When an enemy pinned by your Bolas dies, the bolas fly to the nearest enemy within 8 metres and pin it, with no limit | Kills keep the bolas working | Chase for fist builds | PARTIAL | S | 1 | Original | - |
| WAR-FST-S-6 | Your Bolas leave a 4 second snare of ground where they hit with 100% bleed chance against enemies in it | The pin site stays dangerous | Bleed fist builds | PARTIAL: zone_at_impact_seconds + zone_applies_own_ailment. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 4 | PoE Earthshatter enchant | - |

Notes: S-1 reuses the projectile `Tether` (`BindTether`, `STs.cpp:1382-1405`). S-2 reuses `ForcedMovement=Pull`. S-3
reuses Knockdown and `DamageTakenIncreased`. S-4 reuses `Arc` + `LandsAtAim`; the radius needs a stat because the row has
no `Type.AOE` tag. S-5 reuses `OnDeath=Leap` (`STs.cpp:2411-2460`). The shipped "+1-4 projectile count" and
"ricochet 1-4 times" rows already reach Bolas, so neither is repeated.

#### War_Fist_Movement -- Bull Rush (Movement, Charge)
What it does now: 10 m charge that knocks aside and staggers enemies; immune to crowd control during it.
Built: yes (`Immune=CrowdControl` and Knockback acted on Charge)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-FST-M-1 | Your Bull Rush carries every enemy it hits to the end of the charge | The rush herds a pack into one spot | Chase for area follow-up builds | PARTIAL | M | 2 | Original | - |
| WAR-FST-M-2 | Enemies your Bull Rush drives into a wall take 100% weapon damage | Walls become weapons | Corridor fighters | PARTIAL | S | 3 | Original | - |
| WAR-FST-M-3 | When your Bull Rush hits a wall, you rebound and charge 5 metres back in the reflected direction | The charge bounces around a room | Fist melee players | NEW when proposed. BUILT 2026-12-19 as `charge_rebounds_metres` 5 (the code 2026-12-18); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: a walked charge that meets world geometry straight ahead turns once along its direction reflected about the wall's face and runs 5 m more; what it struck before the wall is not struck again unless it can shotgun | M | 2 | LE Shield Throw (ricochet) | - |
| WAR-FST-M-4 | Your Bull Rush can be aimed at one of your minions or allies within 10 metres: you charge to it, knocking aside every enemy between, and on arrival it shares your immunity to crowd control for 3 seconds | The escape charge becomes a rescue run to a minion or ally | Fist players who guard minions or a party | PARTIAL: a charge to a chosen target exists (`Requires=Target`, `CataclysmSkillTemplates.cpp:4683`), so does sharing a buff with allies and minions (`AllyRadius`, `CataclysmSkillTemplates.cpp:4117`), and the immunity is read off the running skill (`IsImmuneTo`, `CataclysmSkillTemplate.cpp:1587`); choosing an ally as the target and lending it the immunity are new | M | 2 | Original | - |
| WAR-FST-M-5 | Each crowd-control effect Bull Rush ignores is released as a 4 metre shockwave for 50% weapon damage when the charge ends | Being targeted by CC fuels the charge | Bulwark builds | PARTIAL | M | 2 | Original | Bulwark Immovable Object already pays 3% maximum health per CC ignored; together they double-pay |
| WAR-FST-M-6 | Your Bull Rush deals 4% more damage for every metre travelled | Long rushes hit harder | Fist melee players | PARTIAL | S | 4 | Original | - |

Notes: M-1 reuses `ForcedMovement=Drag` (Cavalry Charge, MaxTargets 1 there). M-2 reuses `WallImpactPercent`. M-5
reuses the immunity record Immovable Object reads. M-6 reuses `ScalingSource=Meter` (Headlong Charge, Shield Charge).
The shipped path-damage and pull-on-arrival rows already reach this Charge and are not repeated.

#### War_Fist_Ultimate -- Unchained Fury (Ultimate, SelfBuff)
What it does now: 6 s in which you cannot be stunned, slowed or knocked back; every hit adds 10% of your maximum health as damage; punches have 50% bleed chance.
Built: yes, with caveat (the bleed from real punches is on #3043's packaged-game list; `HitBonusOfMaximumHealthFor` at `STs.cpp:3884-3897`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-FST-U-1 | During Unchained Fury every punch also hits the nearest other enemy within 4 metres for 50% damage | Single-target punches spill over | Pack fighters | PARTIAL when proposed. BUILT 2026-12-19 as `buff_melee_hits_chain_metres` 4 (the code 2026-12-19); its workbook row was written 2026-12-20 by `tools/apply_code_built_rows_batch11_2026_12_20.py`. A "punch" is every melee hit the wearer lands; the 50% is of the hit as dealt, before the struck enemy's defences; each hit chains once, to one enemy, never onto one the same blow struck, and a chained hit does not chain again (ruled 2026-12-19). The same delivery as Martyr's Ember's spend (DEM-FST-P-3) in another element, allowed under option B. Choosing it locked out Flaying Lash's WAR-WHP-H-1 | M | 2 | Mjölner ("Skills Chain +1") | Berserker Thousand Deaths adds its own chains; together each punch chains twice |
| WAR-FST-U-2 | Every 3rd punch during Unchained Fury releases a 3 metre shockwave that deals the maximum-health bonus to all enemies in it | The health bonus reaches an area | Health-stacking builds | PARTIAL | M | 2 | Original | - |
| WAR-FST-U-3 | Unchained Fury lasts as long as you keep landing punches, each adding 0.3 seconds, but its health bonus falls by 1 point for each second it has run | An open-ended ultimate that weakens over time | Chase for fist builds | NEW | M | 1 | Original | Bulwark Colossus Eternal / Titan raise maximum health, which this scales from |
| WAR-FST-U-4 | During Unchained Fury each punch also spends 2% of your current health and adds 3 times the health spent to its damage | The fury burns your health for bigger punches | Health-stacking fist builds with leech | PARTIAL: a health cost exists on a row (`HealthCostPercent`, Blood Pyre); the hit bonus from health is `HitBonusOfMaximumHealthFor` (`STs.cpp:3884-3897`) | M | 2 | Original | Berserker Eternal Hunger / Open Wounds: overleech refills the spent health, so the cost may never bite |
| WAR-FST-U-5 | During Unchained Fury, each hit you take adds 2% of your maximum health to your next punch | Taking damage loads the next punch | Tanky fist builds | PARTIAL | S | 3 | Original | Bulwark Titanfall also adds a taken hit to the next attack |
| WAR-FST-U-6 | Casting Unchained Fury frees you and allies within 8 metres from every stun, slow, pin and knockdown, and those allies share its immunities for its 6 seconds | The ultimate becomes a rescue for your minions and party | Fist players with minions or a party | PARTIAL: `AllyImmune` is acted for Blood and Iron's aura (`STs.cpp:7862-7877`); `AllyRadius` shares a SelfBuff (`STs.cpp:4117-4227`) | S | 3 | Original | - |

Notes: U-1 reuses Thousand Deaths' attack chain (`ASC.h:2323`, `SetAttackBeingAnnouncedSent`,
`CataclysmPlayerCharacter.cpp:1290`). U-2: shockwave-on-hit exists for Overwhelming Force; the every-3rd count is new.
U-5 reuses `StoresFromHitTaken` (`STs.cpp:3369-3374`). U-6: `health` on `hit_dealt` exists, but no condition asks
"while this buff runs", and a payout at the end is new. `repeat_skill` excludes SelfBuffs, so the shipped "ultimate
applies its effect twice" row does not reach this skill.

---

### Greataxe

#### War_Greataxe_Support -- Blood Frenzy (Support, SelfBuff)
What it does now: 10 s of 5% more damage for each bleeding enemy within 15 m, uncapped.
Built: yes (`ScalingSource=Bleeding` on a SelfBuff, `STs.cpp:3074-3110`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-GAX-P-1 | Casting Blood Frenzy rolls 100% bleed chance on every enemy within 15 metres | The buff supplies its own bleeds | Greataxe bleed builds | PARTIAL when proposed. BUILT 2026-12-21 as a `roll_skill_ailments` action on `skill_use`, 100 and 15 metres (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. No new stat: the action has been in the game since 2026-12-05 with no row using it, and only the generator's limit moved, from 10 metres to 15. The bleeds are rolled before the buff counts bleeding enemies, so they feed its own damage bonus; with no blow, a bleed lands only on an enemy with no energy shield left (2026-12-21) | S | 2 | Original | - |
| WAR-GAX-P-2 | Blood Frenzy has no duration: it lasts while at least 3 enemies within 15 metres are bleeding | The frenzy runs as long as the fight does | Chase for bleed builds | NEW | M | 1 | Original | Berserker Ragnarok (Wrath shockwaves) and Overwhelming Force pair with an always-on bonus |
| WAR-GAX-P-3 | Blood Frenzy also heals you 0.5% of maximum health per second for each bleeding enemy it counts | The bonus turns into sustain | Sustain bleed builds | PARTIAL | S | 3 | Original | - |
| WAR-GAX-P-4 | Casting Blood Frenzy drags every bleeding enemy within 15 metres 3 metres toward you | The counted enemies come into reach | Melee bleed builds | PARTIAL | S | 3 | Original | - |
| WAR-GAX-P-5 | During Blood Frenzy your greataxe swings send a blood wave 5 metres forward for 30% weapon damage per bleeding enemy counted, up to 150% | Melee swings gain reach | Greataxe melee | NEW | M | 2 | Original | - |
| WAR-GAX-P-6 | When Blood Frenzy ends, every bleed within 15 metres deals its remaining damage at once | The frenzy ends in a burst | Bleed burst builds | PARTIAL | S | 2 | Original | - |
| WAR-GAX-P-7 | Blood Frenzy counts enemies with any damage over time, not only bleed | The buff works for mixed-damage builds | Hybrid builds | PARTIAL | S | 4 | Original | - |

Notes: P-1: Blood Frenzy has a Radius; laying an ailment around a SelfBuff on cast is one new read. P-3 and P-7 reuse
the `ScalingSource` counter (`STs.cpp:3074-3110`; Burning is in the same set). P-4 reuses `ForcedMovement=Pull`. P-6
reuses the consume mechanism (`ConsumeBurn` on Quench, Extinction, Touch Off) for bleed.

#### War_Greataxe_Heavy -- Sundering Arc (Heavy, Strike)
What it does now: 120 degree 4 m swing that bleeds every target; 20% more damage to heavily armoured enemies.
Built: yes (`MoreAgainstHeavilyArmoured` acted `ST.cpp:3366-3368`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-GAX-H-1 | Using Sundering Arc while your Spinning Axe is in flight pulls the axe back into your hands at once, and the arc reaches as far as the axe was from you, up to 12 metres | Throw, then swing the axe back through everything between you | Greataxe players who throw and swing | NEW when proposed: one skill reading another skill's projectile in flight. REWORDED AND BUILT 2026-12-19 as `strike_recalls_the_thrown_axe_metres` 12 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`. "As far as the axe had flown" became "as far as the axe was from you", the distance the code measures, which differs once the axe is on its way back. At the press, a running skill of the same weapon from the Special slot whose shot returns, with its shot still flying, has that shot ended where it is with no further effect; the arc's reach is the larger of its own and that distance along the ground, capped at 12 m, for that use only | M | 2 | Original | - |
| WAR-GAX-H-2 | Your Sundering Arc sends its arc forward as a 10 metre wave that hits every enemy in the cone | The swing reaches ranged enemies | Greataxe melee against ranged enemies | NEW | M | 2 | Original | - |
| WAR-GAX-H-3 | Your Sundering Arc swings back the other way 0.4 seconds later for 60% damage | One press, two swings | Greataxe heavy builds | PARTIAL | S | 3 | D4 Blood-bathed Aspect | Berserker Overwhelming Force fires a shockwave on each attack at maximum Fervour; two swings, two shockwaves |
| WAR-GAX-H-4 | Your Sundering Arc leaves a fissure along its arc for 4 seconds with 100% bleed chance against enemies crossing it | The swing leaves terrain behind | Bleed builds | PARTIAL: Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | M | 3 | PoE Earthshatter enchant (fissures) | - |
| WAR-GAX-H-5 | Each enemy your Sundering Arc hits beyond the first widens your next Sundering Arc by 20 degrees, up to 360, for 4 seconds | The swing grows with the pack size | Pack clearers | NEW | M | 2 | Cleave of Rage | - |
| WAR-GAX-H-6 | When a heavily armoured enemy stands in your Sundering Arc, the arc strikes only that enemy, for 25% more damage for each other enemy in it | Armoured enemies take the whole swing | Greataxe players fighting armoured elites | PARTIAL when proposed. BUILT 2026-12-21 as `strike_onto_one_armoured_percent_per_other` 25 (the code 2026-12-21); its workbook row was written 2026-12-22 by `tools/apply_code_built_rows_batch14_2026_12_22.py`. The sentence read "Your Sundering Arc that hits a heavily armoured enemy hits only that enemy, dealing it 25% more damage for each other enemy that was in the arc" when proposed. Of several heavily armoured enemies the nearest is struck and the others count; there is no upper limit, and the skill's own 20% against heavy armour is kept, as a multiplier of its own (2026-12-21) | S | 3 | Original | - |
| WAR-GAX-H-7 | Your Sundering Arc turns armour into bleeding: each enemy hit bleeds for 10% of its armour per second for 4 seconds | Armoured enemies bleed hardest | Chase for anti-armour builds | NEW | M | 1 | Original | - |

Notes: H-1 is distinct from the shipped 180-degree heavy row, which already reaches this skill at 180. H-3: `repeat_skill`
exists; a reversed, delayed, smaller swing does not. H-4 reuses `Terrain=Fissure` (Groundbreaker, `ST.cpp:4526-4592`). The
shipped overkill-explosion row already reaches this skill (it carries `Type.AOE.PointBlank`) and is not repeated.

#### War_Greataxe_Special -- Spinning Axe (Special, Projectile)
What it does now: throws the greataxe through a line, piercing all, and back to your hand, bleeding each enemy on both legs.
Built: yes (`Pierce=99` + `Returns`, `Proj.cpp:661-671`, `BeginReturn` 1095)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-GAX-S-1 | Your Spinning Axe stops at the end of its flight and spins in place for 2 seconds, hitting enemies within 2 metres every 0.5 seconds, before it returns | The throw lingers on a spot | Greataxe throwers | NEW | M | 2 | D4 Aspect of Frozen Orbit (stays in place) | - |
| WAR-GAX-S-2 | On its way back, your Spinning Axe turns aside to pass through each enemy it hit on the way out that has moved off its line, up to 4 | Enemies that step aside still take the second hit | Greataxe throwers against moving packs | NEW: the aim is fixed at the press (`STs.cpp:1881-1899`), and the only homing, Malefice's seek (DEM-WND-H-6), never steers a returning shot | L | 2 | Original | - |
| WAR-GAX-S-3 | After it returns, your Spinning Axe circles you at 3 metres for 4 seconds, hitting every enemy it passes | The throw becomes a guard | Chase for greataxe builds | NEW | L | 1 | D4 Gravitational Aspect (orbit) | - |
| WAR-GAX-S-4 | Your Spinning Axe drags the enemies it hits on the way back 2 metres toward you | Enemies are pulled into melee | Melee greataxe builds | PARTIAL | S | 3 | Original | - |
| WAR-GAX-S-5 | Your Spinning Axe turns back at your cursor instead of at the end of its 12 metre range | Short throws come back sooner through close packs | Greataxe throwers in close fights | PARTIAL when proposed: `LandsAtAim` ends a flight at the aimed point (`FliesItsWholeRange`, `CataclysmSkillShape.h:1511`, used `STs.cpp:1576`); no stat reaches it. BUILT 2026-12-14 as `projectile_lands_at_aim` 1, never nearer than 2 metres (the code the same day, #3361) | S | 3 | Original | - |
| WAR-GAX-S-6 | Catching your returning Spinning Axe makes your next greataxe attack within 2 seconds strike twice | Throw and catch powers a follow-up | Melee-throw hybrids | NEW | M | 3 | Original | - |
| WAR-GAX-S-7 | On its way back, your Spinning Axe deals the remaining damage of each bleed it laid on the way out at once | The return leg cashes in the bleed | Bleed burst builds | PARTIAL | M | 2 | PoE Returning Projectiles (prices the return leg) | - |

Notes: S-4 reuses `ForcedMovement=Pull`. S-5: the row states no ground, so `LeaveGroundForFlight` calls `LeaveRowZoneAt`
at the flight's end point (`STs.cpp:2462-2480`). S-7 reuses the consume mechanism for bleed. The shipped "+1-4
projectile count" row already fans this skill, so it is not repeated; ricochet never applies (it pierces).

#### War_Greataxe_Movement -- Savage Leap (Movement, Leap)
What it does now: leap up to 10 m and slam in 5 m, staggering and bleeding enemies struck.
Built: yes (Leap landing area; `Stagger` acted `ST.cpp:4066-4074`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-GAX-M-1 | After landing, your Savage Leap leaps again to the nearest enemy within 8 metres, up to 2 more times, each slam dealing 30% less damage | One press hops through a pack | Chase for greataxe builds | NEW when proposed. BUILT 2026-12-19 as `movement_leap_chain_reach_metres` 8 and `movement_leap_chain_leaps` 2 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: after the landing, the leap goes on to the nearest living enemy within 8 m of where the caster stands that no slam of the use has struck (when it can shotgun, any enemy but the one just slammed), lands beside it and slams its own radius there at 70% of the first slam's figure, leaving out what an earlier slam struck unless it can shotgun, and stops after 2 leaps or when no such enemy is in reach | M | 1 | LE Volatile Reversal Future Focus (second jump) | Berserker Colossus: each landing in Wrath triggers Earthquake, so three landings give three Earthquakes |
| WAR-GAX-M-2 | Savage Leap used on an enemy within 3 metres vaults you over it: the slam lands 3 metres behind it and strikes it in the back for 50% more damage | Leap past the target instead of onto it | Greataxe players flanking elites | PARTIAL: rear hits are detected for `RearHits` (`ST.cpp:3343, 3385`); a landing point set past the target is new | M | 3 | Original | - |
| WAR-GAX-M-3 | Your Savage Leap throws enemies at the edge of the slam into the air for 1 second; each lands with a burst that rolls 100% bleed chance on every enemy within 2 metres | Edge enemies become small blasts | Bleed builds | PARTIAL: Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | M | 3 | Original | - |
| WAR-GAX-M-4 | Landing your Savage Leap on a staggered enemy refunds its cooldown | Stagger setups chain leaps | Crowd-control greataxe builds | PARTIAL | S | 2 | LE Shield Throw Focused Campaign | Berserker Apex Predator also cuts cooldowns on kill |
| WAR-GAX-M-5 | Your Savage Leap slams a strip 3 metres wide and 10 metres long ahead of where you land, along the line you leapt, instead of a 5 metre circle | The slam carries on in the direction of the leap | Greataxe players clearing corridors | NEW: the Leap landing area is a circle; a strip needs a new area shape | M | 3 | Original | - |
| WAR-GAX-M-6 | Your Savage Leap's slam is 0.5 metres wider for each bleeding enemy within 15 metres when you land | Bleed density grows the slam | Bleed builds | PARTIAL | S | 3 | Cleave of Rage | - |

Notes: M-3 reuses `ForcedMovement=Launch`. M-4 reuses `RefundsCooldown` with a target requirement (`ST.cpp:1419,
1873-1915`). M-5: the shipped execute row is `Type.Strike`, which Savage Leap does not carry, so this is new for it. M-6
reuses the Bleeding counter (`STs.cpp:3074-3110`) for a radius. The shipped pull-on-arrival and start/end explosion rows
already reach this skill and are not repeated.

#### War_Greataxe_Ultimate -- Annihilator (Ultimate, Strike, channel)
What it does now: spin 3 s hitting everything within 3.5 m every 0.5 s, each revolution bleeding and removing 5% armour; final hit 300% weapon damage.
Built: yes (`Duration`+`Interval` repeat `STs.cpp:355-375`, `FinalHitPercent` 697-699, `ArmourRemovedCap=0` parsed `Shape.cpp:877-879`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-GAX-U-1 | Each revolution of your Annihilator drags enemies within 6 metres 1 metre inward | The spin gathers the pack | Pack clearers | PARTIAL | S | 3 | Original | - |
| WAR-GAX-U-2 | Your Annihilator's final hit throws your Spinning Axe forward at no cost | The ultimate ends with a line attack | Greataxe throwers | PARTIAL | M | 2 | Mjölner (trigger) | - |
| WAR-GAX-U-3 | Each enemy your Annihilator kills adds 0.5 seconds to the spin, up to 6 seconds | Big packs keep you spinning | Chase for greataxe builds | PARTIAL | S | 1 | Original | Berserker Overwhelming Force / Ragnarok fire a shockwave per hit; a longer spin multiplies them |
| WAR-GAX-U-4 | Each revolution of your Annihilator throws a blade at a random enemy within 10 metres for 40% damage | The spin reaches the back line | Greataxe melee against ranged enemies | NEW | M | 2 | Ngamahu's Flame | - |
| WAR-GAX-U-5 | Your Annihilator's final hit lands on every enemy the spin struck, wherever it is within 10 metres, not only those still beside you | Enemies that escaped the spin still take its last blow | Greataxe players against fleeing or knocked-back packs | PARTIAL when proposed: `FinalHitPercent` swings once more at the end. BUILT 2026-12-19 as `strike_final_hit_reaches_struck_metres` 10 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: each swing before the final hit records what it landed on, and the final hit strikes the enemies within its own radius as before and, besides them, each recorded enemy still alive within 10 m of the caster, once each (the union, ruled 2026-12-19) | M | 3 | Original | - |
| WAR-GAX-U-6 | Enemy projectiles that reach you during Annihilator are struck back toward where they came from | The spin turns ranged fire back on its source | Greataxe melee against ranged enemies | NEW: nothing reflects projectiles; the spin's pulses are `STs.cpp:355-375` | M | 3 | Original | - |
| WAR-GAX-U-7 | Annihilator has no cooldown and no final hit: it spins for as long as you hold the key, costing 40 mana per second | The ultimate becomes a sustained channel | Chase for mana-heavy builds | NEW | M | 1 | TLI Whirlwind: Wind Barrier (removes part of the skill) | Berserker Overwhelming Force (shockwave per attack at maximum Fervour) becomes unbounded |

Notes: U-1 reuses `ForcedMovement=Pull` on each pulse. U-2: fact 8. U-3 reuses `DurationPer` with Kill (Danse Macabre).
U-5: the shipped execute row needs `Type.Strike`, which Annihilator does not carry. U-6: the Strike path lays the row zone
(`STs.cpp:295, 904, 942`); radius scales with area because the row carries `Type.AOE.PointBlank`. `repeat_skill` excludes
channelled skills, so "ultimate applies its effect twice" does not reach it.

---

**Notes on status, checked in the code**

Read-only, at `origin/development` `f0bc369d3`. Paths are relative to the repository root. `STs.cpp` is
`game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp`, `ST.cpp` is `.../CataclysmSkillTemplate.cpp`,
`ASC.cpp` is `.../CataclysmAbilitySystemComponent.cpp`, `Minion.cpp` is `.../CataclysmMinion.cpp`, `gen` is
`tools/generate_datatables.py`.

### Status note: Notes every table below relies on

- **N1 Scope.** Every `EXISTS` row is an EnchantmentEffects row whose RequiredTags are the skill's `Item.Weapon.<Type>`,
  `Element.War` and `Slot.<Slot>` (see "How a skill-specific enchantment would be built" near the top of this document). As that section says, whether the generator
  accepts `Item.Weapon.*` / `Element.*` in an enchantment's RequiredTags is unconfirmed; that applies to every `EXISTS`
  here.
- **N2 Events.** These carry the skill's tags, so a skill-scoped row fires on them: `skill_use` (ASC.cpp:9756),
  `attack_use` (ASC.cpp:9775), `skill_end` (ST.cpp:1004), `hit_dealt` / `first_hit_dealt` / `critical_strike`
  (`CataclysmPlayerCharacter.cpp:1304-1359`), `kill` (`CataclysmPlayerCharacter.cpp:1638`). These carry NONE, so a
  skill-scoped row never fires on them: `block` (ASC.cpp:4568, 4585) and `movement_skill_ends` (ASC.cpp:6369). I
  checked the generator's event lists for the pairs used: `action_events()` holds `skill_use`, `skill_end`, `kill` and
  `hit_dealt` (run 2026-12-03, `python -B`), which `smite_nearby*` and the cooldown resets accept;
  `smite_nearby_by_hit` and `smite_line_by_hit` take `hit_dealt`/`first_hit_dealt`/`critical_strike` only (gen:9095);
  `knock_back_target` takes `STRIKE_TARGET_EVENTS`, which include `hit_dealt`; `echo_strike_later` and
  `gadgets_attack_hit_enemy` take `hit_dealt` only, and `cast_earthquake_by_fervour` takes `movement_skill_ends` only
  (gen:9800); `execute_target` takes `hit_dealt` only (gen:9843); `burst_slain_for_share_of_maximum_health` and
  `dash_to_strongest_and_strike` take `kill` (gen:17862, 17923); `copy_last_trap` takes `kill`, `dodge` and
  `movement_skill` (since 2026-12-21; until then `copy_last_trap_at_kill`, on `kill` only); `repeat_skill`
  takes `skill_use`/`attack_use` (gen:9520).
- **N3 Machines cannot be singled out today.** Ballista and Iron Fortress's ballistas are the MinionTypes row
  `Ballista`, whose Tags cell is identical to `BoltTurret`'s (`game/Data/MinionTypes.csv`). Gadget stats, `minion_*`
  stats and the `deployable_hit` event are asked with the machine's `TypeTags` (Minion.cpp:1885, 2232-2238), which
  hold no weapon, element or slot tag. So no row can reach one deployable skill's machines, and Ballista and Iron
  Fortress cannot be told apart by tags. Every Ballista / Iron Fortress proposal below also needs the machine to carry
  its placing skill's tags (one line where the Deployable skill spawns it, STs.cpp about 6066-6083, beside the
  `SummoningSkillRow` it already records). Sizes below include that.
- **N4 A ballista's shot is not a projectile.** `ACataclysmMinion::AttackTarget` (Minion.cpp:2104) deals a direct blow
  to one enemy through `UCataclysmSkillEffects::ApplyDirectDamage`; the target is the furthest within reach
  (`bTargetsTheFurthest`, Minion.cpp:1907, from `TargetMode=Furthest`). No projectile actor flies, so a fan, a pierce
  or a ricochet of bolts has nothing to extend.
- **N5 Row traps (Impaler, Snare Line).** The trap's cast is the row's own skill, granted to the player and cast free
  (`UCataclysmTriggeredSkill::Trigger`, Minion.cpp:3544), so `hit_dealt`/`kill` rows and Strike stats scoped to the
  skill reach its blast. Trap-machinery stats (`trap_rearm_chance`, `trap_trigger_radius`, `traps_do_not_expire`, the
  trap damage rows) are asked with `Type.Trap` alone (`SkillTrapFigureOf`, Minion.cpp:4703-4708), so they cannot be
  scoped to one trap skill; whether a row trap reads them at all I did not check.
- **N6 Self buffs.** A SelfBuff's `Grants=` and its keys come from Params only (catalogue fact B); `skill_duration` is
  the only scoped lever on the buff itself.
- **N7 Repeats.** `repeat_skill` refuses SelfBuff, Movement, Aura, Deployable, channelled or `ChargeTime` or
  `HoldsDuringDelay` rows and `DisarmsUntilRecalled` (`CataclysmDungeonModifierEffects.cpp:3590-3620`). Bladestorm and
  Whirlwind of Steel carry no `Type.Channel` tag, so the shipped ultimate-repeat row already reaches them; Warlord's
  Decree, Worldbreaker and Sundering Throw are out of its reach.
- **N8 Generic rows that already reach these skills, so not proposed:** `Type.Projectile` (+1-4 projectile count,
  ricochet 1-4) reaches Sundering Throw, Skirmish and Catapult Stone; `Type.AOE.Persistent` zone rows (stagger on
  entry, slow, follow you, DoT) reach Sundering Throw, Earthquake and Worldbreaker; `Slot.Movement` rows (path damage
  for charges, both-ends explosion and zone, pull on arrival); `Slot.Heavy` 180 degree arc and "twice if stationary";
  `Type.Trap` and `Type.Deployable` rows (rearm, volley at all in range, highest-HP targeting, burst on kill).
- **Two-handed:** Greatsword, Spear and Warhammer are hands 2 in `game/Data/ItemBases.csv`, so the Berserker
  two-handed keystones (Overwhelming Force, Colossus, Apex Predator, Ragnarok, Warlord) apply to them.

---

### Greatsword

#### War_Greatsword_Support -- War Shout (Support, SelfBuff)
What it does now: for 10 s you gain 20% increased damage and 15% increased armour; allies (your minions) within 10 m at the cast get half.
Built: yes (`AllyRadius`/`AllySharePercent` read in the ally path, STs.cpp:4117-4227; slice WS4b).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-GS-P-1 | Using War Shout resets the cooldowns of your other skills, and War Shout's cooldown is 50%-80% longer | The shout becomes a reset for Executioner's Arc, Leaping Cleave and Sundering Throw. | Burst two-hander chaining heavies. | EXISTS: `cooldown_reset_others` on `skill_use`, priced with `cooldown_lengthening`. BUILT in War's batch 1 (#2882, 2026-12-09) with this sentence | S | 1 | LE Heartseeker (adds a cooldown as the price) | Berserker Apex Predator: a second reset source in the same rotation |
| WAR-GS-P-2 | Your War Shout plants your greatsword's banner where you shout for its 10 seconds: you and your allies (minions) within 6 meters of the banner get the full bonus, and nobody gets it anywhere else | The buff becomes a place to hold rather than something you carry. | Players who fight from one spot beside their minions. | NEW when proposed. BUILT 2026-12-19 as `buff_planted_as_banner_metres` 6 (the code 2026-12-19); its workbook row was written 2026-12-20 by `tools/apply_code_built_rows_batch11_2026_12_20.py`. The banner is drawn as a ring on the floor at its reach, in the War colour, with no new art (ruled 2026-12-19); the caster and each ally, minions included, within the reach hold the whole bonus, nobody outside holds any, and who is inside is checked again every 0.25 seconds (ruled: re-checked as they move). Path of Exile's War Banner and Dread Banner are the shipped shape | M | 2 | Original | - |
| WAR-GS-P-3 | Your War Shout no longer runs out: it lasts while it reserves 15 Fervour, and pressing it again lets the reservation go | A timed shout becomes a standing stance paid for in Fervour. | Players who want the bonus always on. | PARTIAL: Fervour reservation exists for placed things (`FervourReserve`, Shape.cpp:940; Ballista, Impaler); a SelfBuff that reserves instead of timing out is new | M | 2 | TLI "Freezing Point" (changes how the skill is used) | Berserker Thick Skin and Overwhelming Force read the Fervour you hold: a standing reservation weakens both |
| WAR-GS-P-4 | Your War Shout grants 4%-6% more damage for each enemy within 10 meters when you shout, instead of 20% increased | The bonus is small alone and large in a crowd. | Players who dive into packs. | PARTIAL: SelfBuff `MoreDamagePer`/`ScalingSource` (STs.cpp:3074-3110) has no "enemies near" source; Blood Frenzy's Bleeding source counts within Radius and is the pattern | M | 2 | PoE Cleave of Rage (grows with what the skill meets) | - |
| WAR-GS-P-5 | When War Shout ends, it echoes, dealing 150%-250% weapon damage to every enemy within 5 meters of you | The buff ends in a blast. | Anyone who keeps it up. | EXISTS: `smite_nearby` on `skill_end`. BUILT in War's batch 1 (#2882, 2026-12-09), reworded to say what the rows do: "When War Shout ends, it echoes, dealing 150%-250% weapon damage to every enemy within 5 meters of you". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, War's batch 1 of skill enchantments, ruling 1 (the rewording rule)); the proposal said: "When War Shout ends, it echoes, dealing 150%-250% weapon damage to every enemy within 5 meters". | S | 3 | D4 Blood-bathed Aspect (echo) | - |
| WAR-GS-P-6 | Your War Shout gives your allies (minions) the full bonus, but you receive none | Turns the shout into a pure minion buff. | Spear or crossbow players' gadgets and minion players. | PARTIAL: `AllySharePercent` (Shape.cpp:1244) has no stat; a self share of nought is new | S | 4 | LE Rygar's Fury (gives something up) | - |

#### War_Greatsword_Heavy -- Executioner's Arc (Heavy, Strike)
What it does now: a 180 degree, 4 m cone; a target the blow leaves below 5% health dies (never a boss); a target above 90% before the blow is staggered 1.5 s.
Built: yes (`KillsBelowPercent` ST.cpp:4082-4084; `StaggerAbovePercent` read; slice WS4a).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-GS-H-1 | Your Executioner's Arc kills outright any enemy it leaves below 12% health, except a Boss or a Cataclysm Boss | The execute threshold triples. | Clear builds. | EXISTS when proposed: `execute_target` on `hit_dealt`, Condition `target_health_below`, Condition2 `target_is_not_boss`. BUILT 2026-12-14 as `execute_target` on `hit_dealt`, Condition `target_health_below` 12; the bosses are refused by `CanBeExecuted`, as Mercy Stroke's are, since an execute takes one condition and a threshold cannot be a range | S | 2 | Original (the skill's own rule, widened) | - |
| WAR-GS-H-2 | Each kill with your Executioner's Arc raises its execute threshold by 1% for 8 seconds, up to 10% higher | Threshold climbs while a pack dies. | Players who chain kills. | PARTIAL: `KillsBelowPercent` is fixed; a kill-count source exists on SelfBuffs (Kill, STs.cpp:3217) | M | 1 | PoE Cleave of Rage | Berserker Apex Predator: more kills at max Fervour |
| WAR-GS-H-3 | When your Executioner's Arc executes an enemy, the health it had left is dealt 5-8 times over to the enemy with the most health within 10 meters | Each execution chips the toughest enemy in reach. | Players who clear packs around an elite. | PARTIAL: `strike_strongest_near` on `kill` (gen:17910) already strikes the strongest enemy within 10 m; a blow sized by the health the execute skipped (`KillIfLeftBelow`, ST.cpp:4084) is new | M | 2 | Original | - |
| WAR-GS-H-4 | Your Executioner's Arc also sends a blade wave 8 meters straight ahead of you, 2 meters wide, dealing every enemy on it 40%-60% of the damage the swing's first hit dealt | The arc reaches past its 4 m. | Two-hander players. | EXISTS: `smite_line_by_hit` on `hit_dealt` with `TriggerCooldown` 1. BUILT in War's batch 1 (#2882, 2026-12-09), reworded to say what the rows do: "Your Executioner's Arc also sends a blade wave 8 meters straight ahead of you, 2 meters wide, dealing every enemy on it 40%-60% of the damage the swing's first hit dealt"; built with `TriggerCooldown` 0.5, not 1, the trigger cooldown the batch uses for a line wave, so one swing sends one wave. The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, War's batch 1 of skill enchantments, ruling 1 (the rewording rule)); the proposal said: "Your Executioner's Arc releases a blade wave 8 meters forward, dealing 40%-60% of the hit's damage to every enemy in its path, once per swing". | S | 2 | LE Shield Throw "Eruption" (another effect on impact) | Berserker Overwhelming Force and Ragnarok also add shockwaves: three per swing |
| WAR-GS-H-5 | Each Executioner's Arc within 3 seconds of the last swings back the other way, through the half circle behind you instead of the one in front | Alternate presses guard your front and your back in turn. | Players who get surrounded. | PARTIAL: the arc is laid around the facing (`ArcDegrees`, STs.cpp:394); turning it behind on every second swing is new | S | 3 | Original | - |
| WAR-GS-H-6 | Your Executioner's Arc knocks down enemies above 90% health for 2 seconds instead of staggering them | A stronger opener on fresh packs. | Control builds. | PARTIAL: the 90% gate and `ForcedMovement=Knockdown` (ST.cpp:4217) both exist; no stat joins them | S | 3 | Original | - |
| WAR-GS-H-7 | Holding Executioner's Arc keeps the blade sweeping after your aim for up to 1.5 seconds, striking each enemy it newly reaches once, with the same execute and stagger | One swing becomes a held sweep you steer through a pack. | Players who like to aim their heavy. | PARTIAL: timed pulses exist (`Duration`/`Interval`, STs.cpp:352-375, `Repeat` 659-669); turning each pulse to the aim and skipping enemies already struck are new | M | 2 | Original | Berserker Overwhelming Force: each pulse at maximum Fervour may release its own shockwave |

#### War_Greatsword_Special -- Sundering Throw (Special, Projectile)
What it does now: throws the greatsword up to 12 m, hitting everything on the line, and embeds it at the aimed point with a 2 m bleeding ground for 5 s; you are disarmed until it is recalled.
Built: yes (`LandsAtAim`, `GroundAilment` ST.cpp:4791, `DisarmsUntilRecalled` read six times in the templates).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-GS-S-1 | When your Sundering Throw's sword is recalled, it flies back to you, striking every enemy on the way for 100% and pulling them 2-3 meters with it | The recall is a second hit that gathers the pack. | Two-hander players. | PARTIAL: `Returns` (`BeginReturn`, Proj.cpp:1095) and `ForcedMovement=Pull` (ST.cpp:4217) exist; the recall is not a flight today | M | 1 | PoE Returning Projectiles; LE Shield Throw | - |
| WAR-GS-S-2 | Your Sundering Throw's embedded sword erupts after 2 seconds, dealing 100%-150% weapon damage within 4 meters | A delayed blast where it lands. | Burst builds. | NEW: a delayed blast at a landed point; `CastDelay` (STs.cpp:1794-1807) is the closest piece | M | 2 | D4 Aspect of Frozen Orbit | - |
| WAR-GS-S-3 | Your Sundering Throw no longer disarms you; the sword is back in your hand at once and its ground lasts 3 seconds | Removes the disarm, shortens the ground. | Players who want to keep swinging. | PARTIAL when proposed: `DisarmsUntilRecalled` (Shape.cpp:1040) has no stat; dropping it also lets `repeat_skill` reach the skill (N7). BUILT 2026-12-14 as `throw_does_not_disarm` 1 with `persistent_area_duration` more -40 (the code the same day, #3361). The stat leaves the row's own flag as it is, so the skill stays out of `repeat_skill` and Wild Magic (ruled 2026-12-14; see `docs/DECISIONS.md`) | S | 3 | LE Shield Barrage (removes a restriction at a price) | - |
| WAR-GS-S-4 | Your Sundering Throw ricochets from the last enemy it pierces to the nearest other enemy, and embeds beside that one | The throw turns a corner. | Players fighting spread packs. | PARTIAL: `projectile_bounces` exists, but a piercing shot never glances (Proj.cpp:595) | M | 3 | LE Shield Throw ricochet | - |
| WAR-GS-S-5 | While your sword is embedded, your movement skill takes you to the sword instead, striking every enemy within 4 meters on arrival | The sword is an anchor to return to. | Mobile two-hander players. | NEW: a movement destination override; `Mode=Recall` (STs.cpp:5085-5117) returns a skill to its own mark only | M | 1 | Original | - |
| WAR-GS-S-6 | Each enemy your Sundering Throw pierces adds 10%-15% damage to its hits on the ones after it | Long lines of enemies pay more. | Players who line packs up. | PARTIAL: `ScalingSource=Pierced` is accepted by the generator and read by nothing (ST.cpp:2845) | S | 3 | Original | - |
| WAR-GS-S-7 | Your Sundering Throw's sword raises a ring of blades: enemies cannot cross its 2 meter circle for 5 seconds | The landing point becomes an obstacle. | Control builds. | PARTIAL: `Terrain=Thicket`/`Wall` (`LeaveTerrainAlong`, ST.cpp:4526-4592) | M | 2 | Original | - |

#### War_Greatsword_Movement -- Leaping Cleave (Movement, Leap)
What it does now: leaps up to 10 m and slams on landing for damage within 4 m, knocking back 3 m and Crippling by 30% for 2 s.
Built: yes (Leap mode, `Knockback`, `Effect=Cripple`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-GS-M-1 | Your Leaping Cleave's slam widens with the leap: 1 meter of radius for every 2 meters leapt, from 2 meters on a short hop to 7 meters at its full 10 | Long leaps clear crowds; short hops strike only what is beside you. | Players who leap in from far away. | PARTIAL: `ScalingSource=Meter` counts the distance a movement skill covered (ST.cpp:2696-2851, Shield Charge); scaling the landing radius by it, rather than the damage, is new | S | 3 | PoE Cleave of Rage (area grows with what the skill does) | - |
| WAR-GS-M-2 | Your Leaping Cleave's slam also sends a blade wave 8 meters straight ahead of you, 2 meters wide, dealing every enemy on it 50%-80% of the damage the slam's first hit dealt | The landing also hits a line ahead. | Two-hander players. | EXISTS: `smite_line_by_hit` on `hit_dealt`, `TriggerCooldown` 1. BUILT in War's batch 1 (#2882, 2026-12-09), reworded to say what the rows do: "Your Leaping Cleave's slam also sends a blade wave 8 meters straight ahead of you, 2 meters wide, dealing every enemy on it 50%-80% of the damage the slam's first hit dealt"; built with `TriggerCooldown` 0.5, not 1, as Executioner's Arc's; it replaced Rending Strike (WAR-SW-H-1) in the batch. The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, War's batch 1 of skill enchantments, ruling 1 (the rewording rule)); the proposal said: "Your Leaping Cleave's slam sends a blade wave 8 meters in the direction you leapt, dealing 50%-80% of the hit's damage". | S | 3 | LE Shield Throw "Eruption" | Berserker Overwhelming Force and Ragnarok shockwaves stack on the same landing |
| WAR-GS-M-3 | Your Leaping Cleave lands as a cleave rather than a ring: a 180 degree, 7 meter arc in the direction you leapt, and nothing behind you is struck | The landing reaches a long front instead of all round. | Players who leap at a line of enemies. | PARTIAL: the landing strikes a circle (`DetonateWhereItArrived`, STs.cpp:4530); the Strike's cone (`ArcDegrees`, STs.cpp:394) is not read there | M | 3 | Original | - |
| WAR-GS-M-4 | Your Leaping Cleave executes enemies below 8%-12% health where it lands | Leaps finish wounded enemies. | Clear builds. | EXISTS: `execute_target` on `hit_dealt`, Condition `target_health_below`. NOT BUILT: a name-swapped copy of Mercy Stroke's execute (DTH-SW-H-2); the owner's 2026-12-03 direction against repeats | S | 3 | Original | - |
| WAR-GS-M-5 | Your Leaping Cleave lands with a free Executioner's Arc toward your aim | The leap and the heavy become one action. | Two-hander burst builds. | PARTIAL: `trigger_held_skill` casts another held skill free, but acts on `attack_use` and does not pick this one; `UCataclysmTriggeredSkill::Trigger` is the piece | M | 1 | PoE Cast On Critical Strike; Mjölner (trigger another skill) | Berserker Colossus casts Earthquake on the same landing in Wrath |
| WAR-GS-M-6 | Your Leaping Cleave takes the nearest enemy within 3 meters of where you jump up with you, and slams it down at the landing for 150% of the slam's damage | Lift one dangerous enemy out of its pack and drop it where you want. | Control players. | PARTIAL: carrying an enemy along a move is `ForcedMovement=Drag` (Cavalry Charge, ST.cpp:4217); a leap that carries one is new | M | 2 | Original | - |

#### War_Greatsword_Ultimate -- Warlord's Decree (Ultimate, Strike)
What it does now: a 1 s held wind-up, then a strike on everything within 8 m; knocks down 2 s; struck enemies take 40% increased damage for 8 s.
Built: yes (`ChargeTime` STs.cpp:816-828, `ForcedMovement=Knockdown`, `DamageTakenIncreased` read).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-GS-U-1 | When an enemy marked by your Warlord's Decree dies, the mark passes to the nearest enemy within 8 meters for its remaining time | The damage-taken mark spreads through the pack. | Group-clear builds. | PARTIAL: `OnDeath=SpreadDebuff` (ST.cpp:2158, `CataclysmCurseSpread`) on Death Warrant, Anathema, Quarry | S | 2 | Original | - |
| WAR-GS-U-2 | Holding Warlord's Decree for up to 2 more seconds widens it by 2 meters a second, to 12 meters | A longer hold buys a bigger strike. | Players who can stand still. | PARTIAL: `ChargeTime` is a fixed wind-up; a hold-longer scale is new | M | 1 | PoE Cleave of Rage (area grows with a resource) | - |
| WAR-GS-U-3 | Your Warlord's Decree is driven into the ground at a point up to 10 meters away, and its 8 meter strike goes off around that point when the 1 second wind-up ends | The ultimate is placed at range instead of struck around you. | Two-hander players who want reach. | PARTIAL when proposed: the Decree is a Strike centred on you. BUILT 2026-12-14 as `strike_cast_at_aim_metres` 10 (the code the same day, #3365). The point is fixed at the press, and nothing is drawn there: the owner ruled that player abilities need no ground marker (2026-12-14; see `docs/DECISIONS.md`) | M | 2 | Original | - |
| WAR-GS-U-4 | Your Warlord's Decree singles out the enemy with the most health it strikes: that one takes 100%-120% increased damage for 8 seconds, and the rest take none | A pack-wide mark becomes one heavy mark on the elite. | Boss killers. | PARTIAL: `DamageTakenIncreased` is laid on everything struck; choosing the strongest exists (`UCataclysmDebuffs::StrongestEnemyNear`, CataclysmDebuffs.cpp:333) | S | 2 | Original | - |
| WAR-GS-U-5 | Your Warlord's Decree gives your allies (minions) within 8 meters 20%-30% more damage for 8 seconds | Ultimate doubles as a minion buff. | Minion and gadget builds. | PARTIAL: `AllyRadius`/`AllyIncreasedDamage` (Phalanx Stance) exist on SelfBuffs only | M | 3 | Original | - |
| WAR-GS-U-6 | Enemies your Warlord's Decree knocks down stay down until you or your allies hit them, up to 6 seconds | You choose when each enemy gets back up. | Control builds. | NEW: a knockdown ended by a hit; `ForcedMovement=Knockdown` (ST.cpp:4217) lasts a fixed time | M | 3 | Original | - |

### Shield

#### War_Shield_Support -- Braced Guard (Support, SelfBuff)
What it does now: for 3 s you have 100 points of block chance; what each block removes is stored, up to 200% of weapon damage, and added to your next non-spell hit.
Built: yes (`StoresBlockedDamage`/`StoreCapPercent`, STs.cpp:3842-3869; blocking live blows in the packaged game is still on #3043).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SHD-P-1 | When your Braced Guard ends, the stored damage bursts out of your shield at every enemy within 4 meters instead of riding your next hit | The store becomes an area blast. | Shield tanks. | PARTIAL: the store (STs.cpp:3842-3869) exists; releasing it as an area blow at the end is new | M | 1 | LE Sigeon's Reprisal (answer blocks) | Bulwark Spiteful Guard also stores blocked damage for retaliation: one block counted twice |
| WAR-SHD-P-2 | Your Braced Guard's store is spread over your next 3 non-spell hits, a third on each, instead of riding one | One big hit becomes three steady ones. | Shield players who attack quickly. | PARTIAL when proposed: the store (`StoresBlockedDamage`) is spent on one hit. BUILT 2026-12-19 as `buff_store_spread_over_hits` 3 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`. A store begun from empty is paid over the next 3 hits that are not spells, ticks or ally shares, each paying what is left divided by the hits still due, so a block between the hits joins the shares still due; the cap is unchanged and death clears the store and its count | S | 3 | Original | - |
| WAR-SHD-P-3 | Your Braced Guard stores up to 400%-500% weapon damage, but lasts 1.5 seconds | A shorter window with a far bigger payoff. | Timing-focused players. | PARTIAL: `StoreCapPercent` has no stat; the shorter time is `skill_duration` (EXISTS) | S | 2 | LE Rygar's Fury (trade) | Bulwark Spiteful Guard |
| WAR-SHD-P-4 | Projectiles you block during Braced Guard are fired back at their shooters | Blocks turn ranged packs against themselves. | Players facing archers and casters. | NEW: no code reflects a projectile; `ReflectsBlockedPercent` reflects damage, not the shot | L | 1 | Original | Bulwark Blood for Blood: a second reflection source |
| WAR-SHD-P-5 | Using Braced Guard resets your Shield Bash's cooldown | Guard, then bash with the store. | Shield players. | EXISTS: `cooldown_reset_heavy` on `skill_use`. NOT BUILT: a name-swapped copy of Recoil Dash's heavy reset (WAR-2HXB-M-6); the owner's 2026-12-03 direction against repeats | S | 3 | Original | - |
| WAR-SHD-P-6 | Each hit you block during Braced Guard knocks its attacker back 2 meters | Blocks push melee away. | Tanks. | PARTIAL: `knock_back_target` exists, but `block` raises no skill tags (N2), so it needs a "while this buff runs" condition | S | 3 | LE Sigeon's Reprisal | Bulwark Riposte |
| WAR-SHD-P-7 | Braced Guard lasts for as long as you hold it, and drains 8% of maximum mana a second | A held guard instead of a timed one. | Tanks who want control. | NEW: a held SelfBuff | M | 2 | TLI Blizzard "Freezing Point" (changes how it is used) | Bulwark The Unbreakable Wall: an unbroken full-block |

#### War_Shield_Heavy -- Shield Bash (Heavy, Strike)
What it does now: hits one enemy in a 2.5 m, 60 degree cone and stuns it for 1.5 s.
Built: yes, with caveat (the sentence's "bonus damage equal to the amount blocked in the last 3 seconds" has no ShapeParams key and no code: the cell is `Radius=2.5; Angle=60; MaxTargets=1; Effect=Stun; StunSeconds=1.5`, and nothing adds blocked damage to this row, though the block clock exists, ASC.cpp:4614 `SecondsSinceBlocked`). **Fixed 2026-12-23:** `BlockedDamageWithin=3`.

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SHD-H-1 | Your Shield Bash throws your shield up to 8 meters: it stuns its target, then ricochets to 2-3 more enemies within 8 meters, stunning each for 1.5 seconds as the bash does | A melee bash becomes a bouncing throw. | Shield players who want reach. | NEW when proposed: a Strike becoming a projectile; `Bounces` (Proj.cpp:1052-1093) is the flight part. BUILT 2026-12-10 as `strike_thrown_metres` 8 and `projectile_bounces` 2-3 | M | 1 | LE Shield Throw | - |
| WAR-SHD-H-2 | Your Shield Bash knocks its target back 4 meters; a target that hits a wall takes 100% more damage and is stunned 1 second longer | Positioning against walls pays. | Control players. | PARTIAL: `Knockback` and `WallImpactPercent` (ST.cpp:4152, 4176-4196, Haymaker) | S | 2 | Original (Haymaker) | - |
| WAR-SHD-H-3 | Your Shield Bash strikes again 0.5 seconds later for 50%-70% of the damage it dealt | A second bash re-applies the stun. | Shield players. | EXISTS when proposed: `echo_strike_later` on `hit_dealt`. BUILT 2026-12-14 as `echo_hit_later` 50-70 on `hit_dealt`, Event Value 0.5, as Flaying Lash's: a share of the damage dealt, so the sentence says that and not "of its damage" | S | 3 | D4 Blood-bathed Aspect | - |
| WAR-SHD-H-4 | Your Shield Bash sends a shockwave 6 meters on from you the way you face, dealing 60%-80% of the hit to every enemy in it | The single-target bash clears a line. | Players who want some area. | EXISTS: `smite_line_by_hit` on `hit_dealt`. BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Your Shield Bash sends a shockwave 6 meters on from you the way you face, dealing 60%-80% of the hit to every enemy in it". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, the table of the fourteen as built); the proposal said: "Your Shield Bash sends a shockwave 6 meters on through its target, dealing 60%-80% of the hit to everything in the line". | S | 2 | LE Shield Throw "Eruption" | - |
| WAR-SHD-H-5 | Your Shield Bash executes crowd-controlled enemies below 12%-18% health | Stunned enemies are finished. | Control players. | EXISTS: `execute_target` on `hit_dealt`, `opponent_is_crowd_controlled` + `target_health_below`. NOT BUILT: not data-only. No condition reads a crowd-controlled target, and an execute takes one condition | S | 3 | Original | - |
| WAR-SHD-H-6 | Your Shield Bash lunges up to 6 meters at the last enemy whose hit you blocked in the past 2 seconds, wherever you aim | The bash answers whoever struck your shield. | Shield tanks. | PARTIAL: a block names its attacker for `strike_target` (gen:9667; `block` carries no skill tags, N2) and `SecondsSinceBlocked` (ASC.cpp:4614) times it; Shield Bash taking that target and closing on it is new | M | 3 | LE Sigeon's Reprisal (answer the attacker of a block) | Bulwark Riposte also answers the blocked attacker |

#### War_Shield_Special -- Shield Wall (Special, SelfBuff)
What it does now: a 4 m wall across the aim, 1 m ahead, for 8 s; it blocks walking and projectiles; you and allies behind it take 50% less from blows struck from the far side.
Built: yes (`Terrain=Wall`, `WallSheltersPercent` read three times; WS4d tests; play check on #3043).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SHD-S-1 | Projectiles that strike your Shield Wall are fired back the way they came | The wall returns fire. | Players facing ranged packs. | NEW: shots stop at terrain today; reflection is new | M | 1 | Original | - |
| WAR-SHD-S-2 | When your Shield Wall's time ends, it falls forward, dealing 200%-300% weapon damage and a 2 second knockdown in a 4 by 3 meter area | The wall ends in an attack. | Shield players. | PARTIAL: a ground blow along a line (`LeaveZoneAlong`, ST.cpp:4654) and Knockdown exist; a blow when the terrain ends is new | M | 2 | D4 Aspect of Frozen Orbit (end-of-life effect) | - |
| WAR-SHD-S-3 | Your Shield Wall is 8 meters long and bends around you in a half circle | Shelter from more than one side. | Tanks. | PARTIAL when proposed. BUILT 2026-12-19 as `wall_bends_into_half_ring_metres` 8 (the code 2026-12-19); its workbook row was written 2026-12-20 by `tools/apply_code_built_rows_batch11_2026_12_20.py`. Half a ring round the caster, of radius 8/pi metres, facing the aim and open behind; it lets nobody through and shelters whoever stands inside it from a blow that crosses the bend (approved 2026-12-19). Iron Fortress (WAR-SPR-U-2) now raises ballistas only, so the two do not conflict | M | 3 | Original | - |
| WAR-SHD-S-4 | Your Shield Wall taunts every enemy within 10 meters of it to attack the wall for 3 seconds | Enemies waste time on the wall. | Tanks and minion players. | NEW: a taunt needs an actor to aim at; the wall is terrain, `Taunts` aims at the caster | M | 2 | Original | - |
| WAR-SHD-S-5 | When your Shield Wall ends, it deals 150%-200% weapon damage to every enemy within 5 meters of you | A burst when the shelter ends. | Shield players. | EXISTS when proposed: `smite_nearby` on `skill_end` (the buff's 8 s; centred on you, not the wall). BUILT 2026-12-14 as `smite_nearby` 150-200 on `skill_end` | S | 3 | D4 Blood-bathed (delayed second effect) | - |
| WAR-SHD-S-6 | Placing your Shield Wall resets your Shield Charge's cooldown | Wall, then charge out from behind it. | Mobile tanks. | EXISTS: `cooldown_reset_movement` on `skill_use`. NOT BUILT: a name-swapped copy of Smoke Bomb's movement reset (WAR-DAG-P-6); the owner's 2026-12-03 direction against repeats | S | 4 | Original | - |

#### War_Shield_Movement -- Shield Charge (Movement, Charge)
What it does now: a 10 m charge that damages, staggers and knocks back 1 m everything in its path, 4% more damage per metre; immune to displacement and stun.
Built: yes (`MoreDamagePer`, `ScalingSource=Meter` read in `ScalingUnits`, ST.cpp:2696-2851).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SHD-M-1 | Your Shield Charge carries every enemy it strikes to the end and slams them together, stunning them for 1 second | A bulldozer charge that groups a pack. | Tanks and area builds. | PARTIAL: `ForcedMovement=Drag` (Cavalry Charge, one target) exists; many targets is new | M | 1 | Original | - |
| WAR-SHD-M-2 | Your Shield Charge ends with a free Shield Bash on the nearest enemy | Charge and bash become one action. | Shield players. | PARTIAL: `UCataclysmTriggeredSkill::Trigger` casts a held row free; nothing calls it at a charge's end, and `movement_skill_ends` has no tags (N2) | M | 2 | PoE Cast On Critical Strike; Mjölner | - |
| WAR-SHD-M-3 | Your Shield Charge's per-metre bonus carries over: your next attack within 2 seconds deals 6% more damage for each meter you charged | The charge loads the blow that follows it. | Shield players. | PARTIAL: `ScalingSource=Meter` (ST.cpp:2696-2851) counts the charge's metres, and `next_attack_damage` (ASC.cpp:6690) holds a charge for the next use; one sized by metres is new | S | 3 | Original | - |
| WAR-SHD-M-4 | Your Shield Charge throws each enemy it strikes 3-5 meters away | Clears a lane rather than nudging. | Players who kite. | EXISTS: `knock_back_target` on `hit_dealt`. BUILT in War's batch 1 (#2882, 2026-12-09) with this sentence | S | 4 | Original | - |
| WAR-SHD-M-5 | Your Shield Charge blocks every projectile from the front while you charge | Charge safely into archers. | Players facing ranged packs. | NEW: a directional block during a move | M | 3 | Original | - |
| WAR-SHD-M-6 | Your Shield Charge turns to follow your aim as it runs, up to 90 degrees in all, and runs 14 meters | The charge can be steered round a corner or through a pack. | Mobile tanks. | NEW when proposed. BUILT 2026-12-21 as `charge_turn_degrees` 90, with `skill_range` 40 increased for the 14 metres (the code 2026-12-09); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. It turns at most 18 degrees a step, ten steps a second | M | 2 | Original | - |

#### War_Shield_Ultimate -- Fortress (Ultimate, SelfBuff)
What it does now: for 5 s, 60% less damage taken, you cannot walk or be moved, each blocked hit reflects 500% of what the block removed, and allies within 6 m at the cast take 30% less.
Built: yes (`ReflectsBlockedPercent` STs.cpp:3842-3869, `AllyDamageTakenLess` read; walk refusal on #3043).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SHD-U-1 | When your Fortress ends, it strikes every enemy within 6 meters for 40%-60% of all the damage you took during it | Tanking the ultimate charges a blast. | Tanks. | EXISTS: `smite_nearby_of_recent_damage_taken` on `skill_end`, EventValue 6 (its 5 s window is Fortress's 5 s). BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "When your Fortress ends, it strikes every enemy within 6 meters for 40%-60% of all the damage you took during it". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, the table of the fourteen as built); the proposal said: "When your Fortress ends, it releases 40%-60% of all the damage you took during it at every enemy within 6 meters". | S | 1 | LE Sigeon's Reprisal | Bulwark Blood for Blood and Wrath Incarnate: three retaliation sources in 5 s |
| WAR-SHD-U-2 | While your Fortress stands, hits on your allies (minions) within 8 meters are taken by you instead, under your 60% less damage taken | The fortress shields your minions by soaking their hits. | Minion and gadget tanks. | PARTIAL: Lightning Rod moves a blow aimed at you onto a device (ASC.cpp:8967); moving a blow aimed at an ally onto you is the reverse, and new | M | 2 | Original | Bulwark Blood for Blood: every soaked hit is also reflected |
| WAR-SHD-U-3 | Enemies that strike you in melee during Fortress are held beside you until it ends | Melee attackers cannot walk out of the reflect. | Reflect builds. | PARTIAL: `ForcedMovement=Pin` exists (ST.cpp:4217); a hit taken raises no skill tags (N2), so it needs a "while this buff runs" rule | M | 3 | Original | - |
| WAR-SHD-U-4 | Your Fortress lets you walk at half speed, but reduces damage taken by 35% instead of 60% | A mobile fortress. | Players who hate rooting. | PARTIAL: `Grants=cannot_walk` is fixed (N6) | S | 3 | LE Volatile Reversal "Anchored Timeline" (trade) | - |
| WAR-SHD-U-5 | When your Fortress ends, a stone copy of you stands where you stood for 5 seconds, and enemies within 8 meters attack it instead of you | You walk away while the pack keeps hitting the fortress. | Tanks who need a way out. | PARTIAL: a taunting deployable exists (Effigy in `game/Data/MinionTypes.csv`; `Taunts` on Deployable minions, STs.cpp:6103); placing one when a SelfBuff ends is new | M | 2 | Original | - |
| WAR-SHD-U-6 | Your Fortress's reflected damage also strikes every enemy within 3 meters of the attacker | Reflect becomes area damage. | Reflect builds. | NEW: the reflect blow (STs.cpp:3842-3869) is single-target; an area version is new | M | 2 | Original | Bulwark Blood for Blood |

### Spear

#### War_Spear_Support -- Phalanx Stance (Support, SelfBuff)
What it does now: for 8 s you take 25% less melee damage; each of your gadgets within 10 m at the cast gets 1.2 times its maximum health and 15% increased damage.
Built: yes (`AllyGadgetsOnly`, `GadgetHealthPercent`, `AllyIncreasedDamage` read; slice WS4b).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SPR-P-1 | Your Phalanx Stance makes every gadget within 10 meters fire at every enemy in its range at once | The stance is a volley command. | Gadget players. | PARTIAL when proposed. BUILT 2026-12-21 as `buff_gadgets_volley_metres` 10 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. One volley, at the cast, after the stance's own damage and health are on the gadgets: each attacks every enemy within its own reach once. It starts no clock and a gadget goes on with its own attacks; a trap or a creature does not fire, and a gadget that casts one of your skills casts it at every enemy within that skill's reach, each enemy taking the damage of one of those casts (2026-12-21) | S | 2 | PoE Ballista Totem (machines doing the work) | Saboteur Bolted Together and Army of One scale with each gadget |
| WAR-SPR-P-2 | While your Phalanx Stance runs, each enemy you hit is fired on by every gadget within 10 meters of it | Your hits direct your ballistas. | Gadget players who melee. | PARTIAL: `gadgets_attack_hit_enemy` exists on `hit_dealt`; no condition asks whether the buff runs | S | 1 | Original | Saboteur Crossfire also repeats every hit from each gadget |
| WAR-SPR-P-3 | Your Phalanx Stance pulls every gadget you have within 20 meters to your side | Regroup your machines. | Gadget players. | PARTIAL: `gadgets_pulled_to_placed` (Forward Operating Base) acts on `gadget_placed` only (gen:9800). NOT BUILT, and not to be made as its own delivery: a War repeat of Iron Fortress's WAR-SPR-U-6 (built 2026-12-19), locked out by the coordinating session 2026-12-19: both bring a War Spear user's gadgets to the user's side, so a War build would meet the same effect twice | S | 3 | Original | Saboteur Forward Operating Base |
| WAR-SPR-P-4 | Your Phalanx Stance repairs each gadget within 10 meters to full health | The stance is a repair. | Gadget players. | PARTIAL: the ally path already writes gadgets' current health when it raises the maximum (STs.cpp:4117-4227) | S | 3 | Original | Saboteur Jury Rigged |
| WAR-SPR-P-5 | Your Phalanx Stance plants an armed Spike Trap at your feet | A trap with every stance. | Trap and gadget hybrids. | PARTIAL: the SpikeTrap machine is placed by Iron Fortress's `Minions=` (Deployable); a SelfBuff places none | M | 3 | Original | Saboteur trap keystones |
| WAR-SPR-P-6 | Your gadgets within 10 meters also take 25% less melee damage while Phalanx Stance runs | The stance protects the machines. | Gadget players. | PARTIAL: the ally path writes onto each gadget's own ability system; a damage-taken line there is new | S | 4 | Original | - |

#### War_Spear_Heavy -- Impaler (Heavy, Strike, trap)
What it does now: places a spike trap at your feet; an enemy within 1.5 m sets it off, spikes erupt in 2 m, hit every enemy and pin them 2 s; reserves 5 Fervour.
Built: yes (`PlacesTrap`, `PlaceItsTrapInstead` ST.cpp:3040; slice WS3).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SPR-H-1 | An enemy killed by your Impaler leaves an armed copy of your last trap where it fell | Kills plant more traps. | Trap players. | EXISTS: `copy_last_trap` on `kill` (the trap's cast carries Impaler's tags, N5). NOT BUILT: the figures are unstated, it chains trap copies, and the order it relies on is inferred | S | 1 | D4 Eyes in the Dark (trap rearms) | Saboteur Where They Fall uses the same action on any kill near a trap; Calculated Chaos removes the reserve limit |
| WAR-SPR-H-2 | Your Impaler's spike circle grows by 0.5 meters for each second it waits armed, up to 5 meters | Plant it early and the eruption covers a room. | Trap players who set up ahead. | PARTIAL when proposed. BUILT 2026-12-21 as `trap_blast_grows_metres_per_second` 0.5 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch13_2026_12_21.py`. Counted without steps from the moment the trap is armed, so the skill's own 2 metres are 5 after 6 seconds; a trap armed again starts again from 2; area of effect then widens what it has grown to; how near an enemy must come to set it off is unchanged (2026-12-21) | M | 2 | PoE Cleave of Rage (area grows) | Saboteur Precision Placement also raises a single trap's area |
| WAR-SPR-H-3 | Your Impaler pulls every enemy within 4 meters into its circle before the spikes erupt | The trap gathers before it pins. | Trap players. | PARTIAL: `ForcedMovement=Pull,Pin` is Snare Line's (ST.cpp:4217) | S | 2 | Original | Saboteur Overwhelming Presence doubles trigger radius |
| WAR-SPR-H-4 | Your Impaler's spikes stay up for 3 seconds as a thicket enemies cannot cross | Pins become a barricade. | Control players. | PARTIAL: `Terrain=Thicket` (ST.cpp:4526-4592) | M | 3 | Original | - |
| WAR-SPR-H-5 | Your Impaler is thrown: the spear flies up to 10 meters toward your aim, striking enemies on the way for 50%, and the spike trap is set where it lands | The trap is set at range instead of at your feet. | Trap players who keep their distance. | PARTIAL: a row trap is placed at the cast origin, the caster's feet (`PlaceItsTrapInstead`, ST.cpp:3040-3052); a projectile that sets the trap where it stops is new. NOT BUILT: covered by Proximity Mine's built row (WAR-DAG-S-3), a War trap thrown to a place instead of planted at your feet; ruled by the coordinating session on 2026-12-21 | M | 2 | Original | - |
| WAR-SPR-H-6 | Your Impaler erupts in a 6 meter line toward where you faced when you placed it, instead of a circle | A lane trap for corridors. | Trap players. | NEW: a line-shaped trap blast | M | 2 | Original | - |
| WAR-SPR-H-7 | Your Impaler has +200% bleed chance, so its bleed lands at twice its strength or more | The trap becomes a damage over time source. | Bleed builds. | EXISTS: `apply_status` Bleed on `hit_dealt`. Chance: above 100% the excess raises magnitude (`UCataclysmAilments::Application`, `CataclysmAilments.cpp:209-214`). BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence, as a flat row on `bleed_chance` rather than an `apply_status` action, so the chance is the ailment's own, read with the skill's tags | S | 4 | Original | - |

#### War_Spear_Special -- Ballista (Special, Deployable)
What it does now: places a ballista that every 2.1 s strikes the furthest enemy within 15 m; it stands until destroyed and reserves 20 Fervour.
Built: yes, with caveat (the sentence's "pinning struck enemies in place for 1 second" is not acted: the row states no `Effect` and no `ForcedMovement`; the deployable path teaches a machine only the row's `Effect` (`TeachTheRowsEffectsTo`, STs.cpp about 6085; ST.cpp:2025-2040); a machine lays only Status Effects rows (Minion.cpp:2508-2523), and Pin is a `ForcedMovement` verb, not a Status Effects row. `docs/DECISIONS.md` 2026-08-15 "The ballista's one-second pin" recorded the gap and nothing had filled it when this was written. **Fixed 2026-12-23:** the row states the pin and every bolt lays it.)

All rows below need N3 (machine scoping) and work against N4 (the shot is a direct blow).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SPR-S-1 | Your Ballista fires 2-4 additional bolts in a fan, each dealing 40% less damage | One target becomes a spread of targets. | Gadget players. | NEW when proposed: the shot was a direct blow (N4). BUILT 2026-12-10: the ordinary shot is a bolt (`ACataclysmMinion::FireShotOfBolts`), and `machine_extra_bolts` 2-4 and `machine_extra_bolt_less_percent` 40 add the fan, both requiring `Item.Weapon.Spear, Element.War, Slot.Special` (N3) | M | 1 | PoE helmet enchant "Artillery Ballista fires an additional Arrow" [S]; PoE GMP | Saboteur Bolted Together and Crossfire multiply blows per shot again |
| WAR-SPR-S-2 | Your Ballista's bolt pierces, striking every enemy on the line to its target and 4 meters beyond | Long lines of enemies all get hit. | Gadget players in corridors. | PARTIAL: a line search exists (`smite_line_by_hit`, from the wearer along its facing); from a machine to its target is new; N3 | M | 2 | PoE Pierce [M] | - |
| WAR-SPR-S-3 | Your Ballista's bolt explodes on its target, dealing 50% of its damage to enemies within 3 meters | Area damage from a sniper. | Gadget players. | PARTIAL: machine explosions exist on death (`ExplosionPercentOfOwnDamage`); a blast on each blow is new; N3 | M | 2 | Original | Saboteur Army of One |
| WAR-SPR-S-4 | Your Ballista's bolt drags its target 3-4 meters toward the ballista | Pulls the furthest enemy into your traps. | Trap and gadget hybrids. | PARTIAL: `ApplyForcedMovementTo` (ST.cpp:4217) is a skill's; machine blows lay Status Effects only (Minion.cpp:2508); N3 | M | 3 | Original | Saboteur Cat's Cradle / Synchronized |
| WAR-SPR-S-5 | Your Ballista's bolt ricochets once to the furthest enemy within 8 meters of its target, for 50% damage | Two kills per shot. | Gadget players. | NEW: no ricochet for a direct blow (N4); N3 | M | 2 | LE Shield Throw ricochet | - |
| WAR-SPR-S-6 | When your Ballista is destroyed, it fires one last bolt at each of the 3-5 furthest enemies within 20 meters | Losing it still pays. | Gadget players. | PARTIAL: `gadget_destroyed` event and `FireVolley` (Minion.cpp:1139) exist; picking the furthest few is new; N3 | S | 3 | Original | Saboteur Scrap Mines also acts on destruction |
| WAR-SPR-S-7 | Your Ballista fires every 1 second while you stand within 4 meters of it, and every 4 seconds otherwise | Crew the ballista or lose its rate. | Players who stand by their gadget. | PARTIAL: the firing interval is read from the type row (Minion.cpp:1910); a distance-to-summoner rule is new; N3 | S | 3 | PoE Ballista Totem (trade) | Saboteur Siege Mode also rewards standing still |

#### War_Spear_Movement -- Cavalry Charge (Movement, Charge)
What it does now: an 8 m charge that impales the first enemy and drags it; on arrival it slams the enemy down and sets off any of your traps within 3 m, centred on it.
Built: yes (`ForcedMovement=Drag`, `SetsOffTrapsWithin` read three times; slice W11).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SPR-M-1 | Each of your gadgets fires at the enemy your Cavalry Charge strikes | The charge marks a target for every ballista. | Gadget players. | PARTIAL: `gadgets_attack_hit_enemy` on `hit_dealt` exists, but Cavalry Charge carries `Type.Trap`, which keeps the gadget rows from reaching it, and `coordinated_strike_all_gadgets` is read with no tags (`CataclysmMinion.cpp:587-591`), so a row cannot scope it to one skill. Found when #2882's first five were built (2026-12-04) and left out of them, not replaced; this said EXISTS until then | S | 2 | LE Sigeon's Reprisal (trigger on an action) | Saboteur Synchronized / Crossfire |
| WAR-SPR-M-2 | Your Cavalry Charge's slam leaves an armed Spike Trap under the slammed enemy | Every charge plants a trap where it ends. | Trap players. | PARTIAL: `LeavesTrapAtDeparture` (STs.cpp:5241-5243) on Grapple and Vanishing Trap; the arrival point is a new read | S | 1 | Original | Saboteur Trail of Wire places a trap where the move began |
| WAR-SPR-M-3 | Your Cavalry Charge impales up to 3 enemies and carries them all | One charge moves a group. | Trap players herding packs. | PARTIAL when proposed: `MaxTargets=1` has no stat on Movement (out of date: `shape_max_targets` raises a movement skill's `MaxTargets`, `UCataclysmShapeParamRows`, #3098). DATA ONLY, found 2026-12-19: `shape_max_targets` 2 on a row naming Cavalry Charge strikes the first three enemies on the line, and the row's own `Drag` carries each to where the charge stops; no code was written. BUILT 2026-12-19: its workbook row was written by `tools/apply_code_built_rows_batch10_2026_12_19.py` | S | 2 | Original | - |
| WAR-SPR-M-4 | Your Cavalry Charge sets off every one of your traps within 8 meters of the slam | A detonator for a trap field. | Trap players. | PARTIAL: `SetsOffTrapsWithin` (Shape.cpp:1044) has no stat | S | 3 | Original | Saboteur The Last Surprise |
| WAR-SPR-M-5 | Your Cavalry Charge pins the slammed enemy for 2 seconds | Holds the target on your traps. | Trap players. | PARTIAL: `ForcedMovement` takes a list (`Drag,Pin` as Snare Line's `Pull,Pin`) | S | 3 | Original | - |
| WAR-SPR-M-6 | After the slam, your Cavalry Charge throws the impaled enemy 5-7 meters further on | Fling a target into a trap field. | Players who set up traps ahead. | EXISTS: `knock_back_target` on `hit_dealt`. NOT BUILT: not data-only. The throw would come before the impale's hold, whose drag hauls the enemy back | S | 4 | Original | - |
| WAR-SPR-M-7 | After the slam, your Cavalry Charge vaults you 5 meters back the way you came, leaving the slammed enemy among your traps | Charge in, drop the enemy, and land clear of the blast. | Trap players. | PARTIAL: a backward move exists (`Backward`, `BackwardDestination`, STs.cpp:4662-4679, Recoil Dash); a second move at a charge's end is new | M | 3 | Original | - |

#### War_Spear_Ultimate -- Iron Fortress (Ultimate, Deployable)
What it does now: places 2 ballistas and 3 spike traps around you, all armed at once and with 150% health; ballistas stand until destroyed (20 Fervour each), spike traps last as a trap does (5 each), 55 in all.
Built: yes, with caveat (its ballistas are the `Ballista` type and lay no pin, which this sentence does not promise; `HealthPercent` and the mixed `Minions=` list are read, Shape.cpp:588, 1457).

All rows below need N3; for the ballista rows N4 applies too.

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SPR-U-1 | Your Iron Fortress's ballistas fire at the enemy nearest your aim point, within their reach, instead of at the furthest | You aim the fortress's guns yourself. | Gadget players. | PARTIAL: machines pick Nearest or Furthest from their type row (`bTargetsTheFurthest`, Minion.cpp:1907); a target taken from the summoner's aim is new; N3 | M | 2 | Original | - |
| WAR-SPR-U-2 | Your Iron Fortress raises a 4 meter Shield Wall on each side of you for 8 seconds | A walled emplacement. | Gadget tanks. | PARTIAL: `Terrain=Wall` (Shield Wall, ST.cpp:4526-4592) | M | 1 | Original | - |
| WAR-SPR-U-3 | Your Iron Fortress places 3 ballistas and no spike traps | All gun, no traps. | Gadget players. | PARTIAL: the `Minions=` list (Shape.cpp:1457) has no stat | S | 3 | Original | Saboteur Army of One counts each gadget |
| WAR-SPR-U-4 | Your Iron Fortress reserves no Fervour, but everything it places falls after 15 seconds | A free temporary fortress. | Players at their Fervour limit. | PARTIAL: `FervourReserve`, `TrapFervourReserve` and `Duration` keys; Artillery Barrage's mines already reserve nothing | S | 2 | LE Shield Barrage (trade) | Saboteur Army of One and Mechanical Familiar: free gadgets raise both |
| WAR-SPR-U-5 | When an enemy sets off one of your Iron Fortress's spike traps, both its ballistas fire at that enemy at once | Traps aim the guns. | Gadget and trap hybrids. | PARTIAL: `gadget_fires_at_trap_enemy` on `trap_triggered`; whether a machine spike trap raises `trap_triggered` is not checked | S | 2 | Original | Saboteur Synchronized is the same rule for every trap |
| WAR-SPR-U-6 | Pressing Iron Fortress again while it stands picks up its ballistas and sets them down where you stand, at full health; its traps stay where they are | The fortress moves with the fight. | Gadget players. | NEW when proposed. REWORDED AND BUILT 2026-12-19 as `deployable_press_again_recalls` 1 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`. The sentence said "folds up everything it placed", which would move its spike traps, and the owner's rule V5g is that traps never move, so it was reworded to keep that rule. While a ballista stands and the cooldown runs, the use stays running, so a press made after the key came up reaches it: each ballista still standing is set down on a 1.5 m ring round the caster at full health, nothing destroyed is replaced, the traps stay, and the cooldown is not touched | M | 2 | Original | Saboteur Walking Arsenal |
| WAR-SPR-U-7 | Your Iron Fortress's spike traps pin what they strike for 2 seconds | Holds enemies under the ballistas. | Trap players. | PARTIAL: machine blows lay Status Effects only (Minion.cpp:2508); Pin is a `ForcedMovement` | M | 3 | Original | - |

### Sword

#### War_Sword_Support -- Combat Stance (Support, SelfBuff)
What it does now: for 8 s you gain 20 points of block chance, take 10% less damage, and deal 1% increased damage per point of block chance.
Built: yes (`Grants=... damage:increased:1:per=block_chance`; slice WS4a).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SW-P-1 | During Combat Stance, each block answers the attacker with a counter-thrust for 80%-120% weapon damage | The stance becomes a riposte stance. | Sword-and-board players. | PARTIAL: `strike_target` exists on `block`, but `block` has no tags and no condition asks whether the stance runs (N2) | S | 2 | LE Sigeon's Reprisal | Bulwark Riposte: two counters per block |
| WAR-SW-P-2 | During Combat Stance, the next attack after a block is a critical strike | Blocks set up crits. | Crit sword builds. | PARTIAL: `next_hit_critical` acts on `kill`, `dodge`, `resource_full` only (gen:17881) | S | 2 | Original | Berserker Coup de Grace |
| WAR-SW-P-3 | Each kill during Combat Stance adds 1 second to it | Keep the stance through a fight. | Clear builds. | PARTIAL: `KillRefreshesDuration` resets, does not add | S | 3 | Original | - |
| WAR-SW-P-4 | When Combat Stance ends, you sweep your sword around you, dealing 150%-250% weapon damage to every enemy within 5 meters | The stance ends in a strike. | Sword players. | EXISTS: `smite_nearby` on `skill_end`. BUILT in War's batch 1 (#2882, 2026-12-09), reworded to say what the rows do: "When Combat Stance ends, you sweep your sword around you, dealing 150%-250% weapon damage to every enemy within 5 meters". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, War's batch 1 of skill enchantments, ruling 1 (the rewording rule)); the proposal said: "When Combat Stance ends, you sweep your sword around you for 150%-250% weapon damage". | S | 3 | D4 Blood-bathed (delayed effect) | - |
| WAR-SW-P-5 | Your Combat Stance blocks every hit from the 90 degrees in front of you and none from behind, instead of granting 20 block chance | Facing the enemy becomes the defence. | Sword-and-board players who duel. | PARTIAL: Shield Wall's shelter already tells which side a blow came from (`ShelterBehind`, STs.cpp:4030-4032); a block decided by the wearer's facing is new | M | 2 | Original | Bulwark Riposte and Unyielding Guard: every frontal hit becomes a block they count |
| WAR-SW-P-6 | Your Combat Stance gives its block chance to allies (minions) within 8 meters | The stance shields minions. | Minion hybrids. | PARTIAL: `AllyRadius`/`AllySharePercent` (War Shout) exist; no stat | S | 3 | Original | - |
| WAR-SW-P-7 | Pressing Combat Stance again ends it with a lunge to the cursor that deals 10% more damage for each hit you blocked during it | Banked blocks become one strike. | Timing-focused players. | NEW: a second press that ends a buff into an attack. NOT BUILT, and not to be made as its own delivery: a War repeat of Battle Rage's WAR-AXE-P-6 (built 2026-12-19), locked out by the coordinating session 2026-12-19: both end a running War buff on a second press with one blow priced by what the buff held, so a War build would meet the same effect twice | M | 1 | TLI "Freezing Point" (changes the use) | Bulwark Unyielding Guard raises blocks in a window |

#### War_Sword_Heavy -- Rending Strike (Heavy, Strike)
What it does now: a 3 m, 30 degree thrust that hits every enemy in it, bleeds them and removes 15% armour for 8 s.
Built: yes (`ArmourRemoved` read; slice W1-W5).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SW-H-1 | Your Rending Strike is a 6 meter thrust through every enemy in its line | A long lance instead of a jab. | Sword players. | EXISTS: `melee_reach_centimetres` (reach of a non-area strike). NOT BUILT in War's batch 1 (2026-12-09), the coordinating session's ruling: the data-only row, `melee_reach_centimetres` 300, makes Rending Strike's 30 degree cone reach 3 meters farther and loses the line thrust the sentence promises, so it goes to the list that needs C++; Leaping Cleave (WAR-GS-M-2) took its place. BUILT 2026-12-11 as `strike_line_metres`, which adds a line that many metres long and 2 meters wide along the aim to the strike's cone, every enemy in it struck once with no target limit; its workbook row written by `tools/apply_rending_strike_line_2026_12_11.py`: flat 6, requiring `Item.Weapon.Sword, Element.War, Slot.Heavy` | S | 3 | Original | - |
| WAR-SW-H-2 | Your Rending Strike's armour removal stacks, up to 5 times | Repeated thrusts strip a boss. | Boss killers. | PARTIAL: `ArmourRemovedCap` (Shape.cpp:877, Bladestorm) has no stat | S | 2 | Original | Berserker Warlord oath also removes armour |
| WAR-SW-H-3 | Critical strikes with your Rending Strike drive on, dealing 60%-100% of the hit to every enemy in a 6 meter line | Crits pierce the pack. | Crit builds. | EXISTS when proposed: `smite_line_by_hit` on `critical_strike`. BUILT 2026-12-14 as `smite_line_by_hit` 60-100 on `critical_strike`, Event Value 6, at most once a quarter second | S | 2 | PoE Cast On Critical Strike | Berserker Hair Trigger / Coup de Grace |
| WAR-SW-H-4 | An enemy your Rending Strike strips of all armour bursts, dealing 150%-200% weapon damage within 3 meters | Stripping a target to nothing is rewarded. | Armour-shred builds. | NEW: no rule fires at a target's armour reaching nought | M | 1 | Original | - |
| WAR-SW-H-5 | Your Rending Strike pins its first target for 1 second | The thrust holds the target. | Control players. | PARTIAL: `ForcedMovement=Pin` | S | 3 | Original | - |
| WAR-SW-H-6 | When an enemy bleeding from your Rending Strike dies, its bleed passes to the strongest enemy within 10 meters | Bleed moves on to the next target. | Bleed builds. | PARTIAL: `pass_bleed_left_to_strongest` acts on an afflicted death, which is not tagged with the skill that laid the bleed | S | 3 | Original | - |

#### War_Sword_Special -- Skirmish (Special, Projectile)
What it does now: throws a sword up to 14 m; it bleeds and Cripples by 30% for 4 s; it does not pierce, so it bursts in 0.5 m where it stops.
Built: yes (Projectile, `Effect=Cripple` read).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SW-S-1 | Your Skirmish turns in flight toward the nearest bleeding enemy within 6 meters of its path | The throw finds the enemies your sword has already cut. | Bleed sword players. | NEW: the aim is fixed at the press (`STs.cpp:1881-1899`), and the only homing, Malefice's seek (DEM-WND-H-6), seeks a cursed enemy and not a bleeding one | M | 2 | LE Shield Throw (homes in on its target) | - |
| WAR-SW-S-2 | Your Skirmish's sword circles you at 3 meters for 4 seconds instead of flying, striking each enemy it passes once every 0.5 seconds with 100% bleed chance and 100% Cripple chance | The throw becomes a blade that guards you. | Melee sword players. | NEW: no projectile orbits its caster. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). BUILT 2026-12-13 as `projectile_orbit_metres` 3, `projectile_orbit_seconds` 4 and `projectile_orbit_seconds_per_turn` 0.5: each sword of the use circles the player's current position, the first from the aimed direction and anticlockwise (ruled), the rest spaced evenly round the circle (ruled); it strikes each enemy once a turn (ruled), passes every enemy and every wall, and ignores the steering stats and splitting (ruled). Bleed and Cripple land on every hit already, the row stating no chance | L | 2 | D4 Gravitational Aspect (path becomes an orbit) | - |
| WAR-SW-S-3 | Your Skirmish throws 3-4 swords one after another at the same target over 0.6 seconds, each for 40% damage | A rapid volley at one enemy. | Single-target builds. | PARTIAL: rack throwing (`Count`+`Interval`, `ThrowsRepeatedly` STs.cpp:2075-2078) has no stat | S | 2 | Original | - |
| WAR-SW-S-4 | The enemy your Skirmish strikes is marked for 4 seconds; your next Lunge goes straight to it from any distance | Throw, then close the gap. | Mobile sword players. | NEW: a mark that redirects a movement skill | M | 1 | Original | - |
| WAR-SW-S-5 | An enemy killed by your Skirmish drops the sword as a blade trap that strikes the next enemy to cross it with 100% bleed chance | Kills leave hazards. | Trap hybrids. | PARTIAL: `LeavesTrapWhereItLands` (STs.cpp:1904) and `RowForALeftTrap` (ST.cpp:3060). Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 3 | Original | Saboteur trap keystones |
| WAR-SW-S-6 | Your Skirmish leaves a 2 meter patch of ground where it stops for 3-4 seconds with 100% bleed chance against enemies in it | A zone at the impact. | Bleed builds. | PARTIAL: `zone_at_impact_seconds` (end of flight, STs.cpp:2479). Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 4 | PoE "spawn on impact" pattern | - |
| WAR-SW-S-7 | Your Skirmish splits on its first hit into 2-3 swords that fly on in a 40 degree spread | One throw becomes several past the first enemy. | Ranged clear builds. | NEW when proposed: no fork or split existed. BUILT 2026-12-09 as `projectile_split_count` 2-3 | M | 2 | PoE Fork; Split Arrow of Splitting | - |

#### War_Sword_Movement -- Lunge (Movement, Charge)
What it does now: an 8 m dash that stops at the first enemy, damages it and stuns it for 0.75 s.
Built: yes (Charge mode, `Effect=Stun`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SW-M-1 | When your Lunge kills, you move beside the strongest enemy you can see within 10 meters (the enemy Deathmark marked, if you have Deathmark) and strike it for 100% of weapon damage | Lunge chains through a pack. | Clear builds. | EXISTS: `dash_to_strongest_and_strike` on `kill`. BUILT in #2882's first five (2026-12-04), reworded to what the action does: the pool said 8 meters and a dash, and the action's reach is a constant 10 m (`StrongestNearReachCm`), its move a placement beside the enemy, and it takes the wearer's Deathmark mark first. The 100% is the action's per cent of weapon damage, the figure Thousand Cuts' shipped row states | S | 1 | Original | Berserker Unstoppable Force (dual wield) adds kill-triggered strikes |
| WAR-SW-M-2 | Your Lunge can be used again within 2 seconds of hitting, at no cost | Two lunges per cooldown. | Mobile players. | PARTIAL: `RefundsCooldown` (ST.cpp:1873-1915) | S | 2 | LE "Future Focus" | - |
| WAR-SW-M-3 | Your Lunge passes through every enemy in its path, with 100% stun chance against each | A line stun instead of one target. | Control players. | PARTIAL: `PassesThroughEnemies` (Shape.cpp:996). Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | S | 2 | Original | - |
| WAR-SW-M-4 | Your Lunge ends with a free Rending Strike on the enemy it hits | Dash and heavy become one action. | Sword players. | PARTIAL: `UCataclysmTriggeredSkill::Trigger`; nothing calls it at a dash's end | M | 2 | PoE Cast On Critical Strike | - |
| WAR-SW-M-5 | You are untargetable during your Lunge and for 0.5 seconds after | A dodge as well as an engage. | Evasive players. | PARTIAL: `Untargetable` (Shape.cpp:992) | S | 3 | Original | - |
| WAR-SW-M-6 | Your Lunge throws its target 4-6 meters back | Engage and push away. | Kiting players. | EXISTS when proposed: `knock_back_target` on `hit_dealt`. BUILT 2026-12-14 as `knock_back_target` 4-6 on `hit_dealt`, with no wait | S | 4 | Original | - |

#### War_Sword_Ultimate -- Bladestorm (Ultimate, Strike)
What it does now: a 3 s spin striking everything within 3 m every 0.5 s (seven strikes at 195%); each bleeds and removes 20% armour for 6 s, up to 100%.
Built: yes (`Duration`/`Interval` repeat STs.cpp:355-375, `ArmourRemovedCap` read; slice WS4c).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-SW-U-1 | Each strike of your Bladestorm also throws a blade at the nearest enemy beyond its reach, within 10 meters | The spin reaches out. | Sword players. | NEW when proposed: a per-strike throw outside the radius. BUILT 2026-12-19 as `strike_throws_beyond_reach_metres` 10 (the code 2026-12-18); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: each swing throws one blade, carrying Bladestorm's tags, at the nearest enemy beyond the swing's reach within 10 m that no blade of the use has struck, unless it can shotgun | M | 1 | Original | - |
| WAR-SW-U-2 | Your Bladestorm ends with a final strike for 200%-300% weapon damage | A payoff at the end. | Burst builds. | PARTIAL: `FinalHitPercent` (STs.cpp:697-699, Annihilator) | S | 2 | Original | - |
| WAR-SW-U-3 | Each strike of your Bladestorm pulls enemies within 6 meters 1 meter inward | The spin gathers the pack. | Clear builds. | PARTIAL: `ForcedMovement=Pull` | S | 2 | Original | - |
| WAR-SW-U-4 | Your Bladestorm carries you toward the enemy with the most health within 6 meters as it spins, at 4 meters a second | The spin hunts the elite instead of turning in place. | Boss killers. | NEW: each swing strikes round the wearer where it stands (`Repeat`, STs.cpp:659-669); moving the wearer toward a chosen enemy during the spin is new | M | 2 | Original | - |
| WAR-SW-U-5 | Critical strikes from your Bladestorm remove all of their target's armour at once for 6 seconds | A crit skips the five-strike build-up. | Crit sword builds. | EXISTS: `enemy_armor_removed` on `critical_strike` (gen:8895), value 100, Stack Seconds 6, Scale Max Steps 1. NOT BUILT: left out on 2026-12-09: Bladestorm already removes armour | S | 3 | Original | - |
| WAR-SW-U-6 | Armour your Bladestorm strips from enemies is added to yours for 6 seconds, up to 100% increased armour | Shredding the pack hardens you. | Sword tanks. | PARTIAL: armour removal and its cap are laid per target (ST.cpp:4055, `ArmourRemovedCap`); handing what was removed to the wearer is new | M | 3 | Original | - |
| WAR-SW-U-7 | A second press of Bladestorm cuts the spin short and lands every strike it had left in one blow, at 60% each | You choose when the spin cashes out. | Burst builds. | PARTIAL: the spin counts its strikes (`RepeatsInTheSpin`, `SpinRepeatsMade`, STs.cpp:363-375, 659-669); a second press that strikes the rest at once is new | M | 2 | Original | - |

### Warhammer

#### War_Warhammer_Support -- Warcry (Support, SelfBuff)
What it does now: taunts enemies within 10 m for 5 s; for those 5 s you take 20% less damage and deal 25% increased damage.
Built: yes (`Taunts` STs.cpp:4297-4315).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-HAM-P-1 | Your Warcry can be aimed at one of your allies (minions) or gadgets within 10 meters: enemies are taunted to it instead of you, and it gets your 20% less damage taken | The cry makes a minion or gadget the tank. | Minion and gadget players. | PARTIAL: `UCataclysmTaunt::ApplyTaunt` takes any taunter (CataclysmTaunt.h:61) and minions already taunt for themselves; the cry names the caster (STs.cpp:4297-4315) | M | 2 | Original | Saboteur Jury Rigged: a gadget that cannot be destroyed holds the taunt forever |
| WAR-HAM-P-2 | Your Warcry carries 20 meters in a 60 degree cone toward your aim, instead of 10 meters all round | Pick out a distant pack and call it to you. | Tanks who gather packs. | PARTIAL when proposed. BUILT 2026-12-12 as `taunt_cone_metres` 20 and `taunt_cone_degrees` 60: the taunt searches the cone toward the aim, its length grown by area of effect since 2026-12-23, and the cone is drawn on the floor for half a second; the round cry is drawn as a circle | S | 3 | Original | - |
| WAR-HAM-P-3 | Your Warcry's taunt holds each enemy until you strike it, up to 10 seconds, and that strike deals 30% more | You release taunted enemies one blow at a time. | Tanks who pick their targets. | NEW: a taunt ended by a hit; the taunt lasts the row's seconds (`ApplyTaunt`, STs.cpp:4309-4313) | M | 3 | Original | - |
| WAR-HAM-P-4 | Your Warcry gives 4% less damage taken for each enemy it taunts, up to 10, instead of 20% | Pulls a crowd to be stronger. | Tanks who gather packs. | PARTIAL: SelfBuff `ScalingSource` has no "taunted" source | M | 2 | PoE Cleave of Rage | Bulwark Eye of the Storm also rewards many enemies near |
| WAR-HAM-P-5 | Your Warcry taunts only the enemy with the most health within 15 meters, and you take 40% less damage from that enemy for 8 seconds | A crowd taunt becomes a duel with the elite. | Players who tank bosses. | PARTIAL: the strongest enemy is found by `UCataclysmDebuffs::StrongestEnemyNear` (CataclysmDebuffs.cpp:333); the taunt takes everything in its radius (STs.cpp:4309), and a damage-taken line limited to one attacker is new | M | 3 | Original | - |
| WAR-HAM-P-6 | Your Warcry gives up its 25% increased damage; instead your next Earthquake within 5 seconds deals 80%-120% more damage | The cry winds up one huge slam. | Two-hander players. | PARTIAL: `next_skill_damage` holds a charge for the next use (`SpendNextUseCharges`, ASC.cpp:9190), but any use spends it; keeping it for Earthquake is new | S | 2 | Original | Berserker Colossus: whether a Colossus-cast Earthquake would spend the charge is unchecked |

#### War_Warhammer_Heavy -- Earthquake (Heavy, Strike)
What it does now: a 6 m slam all round; staggers 0.5 s; removes 20% armour for 6 s; leaves a 2 m fissure at the point for 5 s.
Built: yes (Strike with `GroundRadius`/`GroundDuration`, `Stagger`, `ArmourRemoved`; also cast by name for Colossus, ASC.cpp:7276).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-HAM-H-1 | Your Earthquake opens 3 fissures that run 8 meters outward in a star | The ground cracks open around you. | Two-hander players. | PARTIAL when proposed: ground along a line existed (`LeaveZoneAlong`, ST.cpp:5200); the star layout was new. BUILT 2026-12-10: `UCataclysmSkillTemplate::LeaveGroundStarAt` lays `ground_star_fissures` 3 lines of the skill's own ground, `ground_star_length_metres` 8 long, both requiring `Item.Weapon.Warhammer, Element.War, Slot.Heavy`; the patches of one cast damage an enemy once a second between them | M | 1 | PoE helmet enchant "Earthshatter creates +1 fissures" [F/S] | Berserker Colossus casts it on every movement skill in Wrath |
| WAR-HAM-H-2 | Your Earthquake strikes twice, the second strike dealing 50% of its damage | Two slams per press. | Two-hander players. | EXISTS: `repeat_skill` on `skill_use` with `DamageShare` 40-60 (Earthquake is a repeatable Strike, N7). Differs from the generic heavy repeat: no standing-still condition, and priced. BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Your Earthquake strikes twice at once, the second strike dealing 50% of its damage". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, the refused sentences the coordinating session accepted); the proposal said: "Your Earthquake is followed at once by an aftershock dealing 40%-60% of its damage". | S | 2 | D4 Blood-bathed Aspect | Berserker Colossus: whether its cast raises `skill_use` (and so repeats) I did not check |
| WAR-HAM-H-3 | Each enemy your Earthquake staggers sends out a 3 meter tremor for 30% of the hit | The shockwave spreads from every enemy. | Clear builds. | NEW: a blast centred on each struck enemy on a hit | M | 2 | LE Shield Throw "Eruption" | Berserker Overwhelming Force |
| WAR-HAM-H-4 | Enemies standing on your Earthquake's fissure are pinned for 1 second, once every 3 seconds | The fissure holds what stands in it. | Control players. | PARTIAL: zones are built with SkillTags and `zone_staggers_on_entry` is read there (ST.cpp:4847); a repeating pin is new | S | 3 | Original | - |
| WAR-HAM-H-5 | Your Earthquake's fissure erupts as it closes, dealing 100%-150% weapon damage within 3 meters | A delayed second blast. | Burst builds. | NEW: a blast when a ground zone ends | M | 2 | D4 Aspect of Frozen Orbit | - |
| WAR-HAM-H-6 | Your Earthquake's shockwave runs forward as a 3 meter wide line 14 meters long instead of a 6 meter circle, and its fissure opens at the far end | The slam reaches a distant pack instead of the one around you. | Two-hander players who fight at range. | PARTIAL: a line search exists (`HitTheLineOnce`, STs.cpp:4466; `smite_line_by_hit`); a Strike laid as a line, with its ground at the end, is new | M | 3 | Original | - |

#### War_Warhammer_Special -- Catapult Stone (Special, Projectile)
What it does now: lobs a stone to a point up to 12 m; a 4 m blast; removes 25% armour for 8 s.
Built: yes (`Arc` lob, `LobFlightSecondsFor` Proj.cpp:171; `ArmourRemoved`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-HAM-S-1 | Your Catapult Stone shatters on landing into 3-5 fragments that land within 4 meters, each dealing 30% of its damage within 2 meters | One stone carpets an area. | Ranged hammer players. | PARTIAL: `ScatterPoint` (STs.cpp:1863, Artillery Barrage) places scattered landings | M | 1 | PoE Split Arrow of Splitting (split at the end) | - |
| WAR-HAM-S-2 | Your Catapult Stone bounces once, landing again 5 meters further along its flight for 50% of its damage | Two blasts in a line. | Ranged hammer players. | PARTIAL: the lob exists; a second landing is new | M | 2 | LE Shield Throw ricochet | - |
| WAR-HAM-S-3 | Your Catapult Stone leaves a boulder at the impact that blocks movement and projectiles for 5 seconds | Terrain you place at range. | Control players. | PARTIAL: `Terrain=Wall` (Shield Wall) | M | 2 | Original | - |
| WAR-HAM-S-4 | Enemies within 1.5 meters of where your Catapult Stone lands are knocked down for 2 seconds | A precise hit is rewarded. | Skilled aimers. | PARTIAL: `ForcedMovement=Knockdown`; an inner radius is new | S | 3 | Original | - |
| WAR-HAM-S-5 | Hold your Catapult Stone to wind up: each 0.5 seconds held adds 3 meters of range and 20% damage, up to 2 seconds | A charged throw. | Players who like timing. | PARTIAL: `ChargeTime` is read by strikes only (STs.cpp:816-828) | M | 3 | Original | - |
| WAR-HAM-S-6 | Your Catapult Stone leaves rubble 3 meters across where it lands for 3-4 seconds | A zone where it lands. | Zone builds. | EXISTS when proposed: `zone_at_impact_seconds` (end of flight, STs.cpp:2479). BUILT 2026-12-14 as `zone_at_impact_seconds` 3-4; the ground is the action's fixed 1.5 meter radius, so the sentence says 3 meters across and not 4 | S | 4 | PoE "spawn on impact" pattern | - |

#### War_Warhammer_Movement -- Shockwave Leap (Movement, Leap)
What it does now: leaps up to 9 m; on landing a 5 m shockwave knocks back 3 m and enemies directly beneath are stunned 1 s.
Built: yes (Leap mode, `Knockback`, `Effect=Stun`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-HAM-M-1 | Your Shockwave Leap casts your Earthquake where you land, at 60% of its damage | Colossus's rule outside Wrath, for one skill. | Two-hander players. | PARTIAL: `cast_earthquake_by_fervour` exists on `movement_skill_ends`, which carries no tags (N2), so it cannot be scoped to this skill | S | 1 | PoE Cast On Critical Strike | Berserker Colossus already does this in Wrath: two Earthquakes per leap |
| WAR-HAM-M-2 | If your Shockwave Leap lands within 3 meters of where your Catapult Stone landed in the past 4 seconds, you drive the stone back into the ground and its 4 meter blast goes off again at 100% | Throw the stone, then leap on it for a second blast. | Warhammer players who combine their skills. | NEW: no skill remembers where another skill's shot landed | M | 2 | LE Shield Throw "Eruption" (one skill sets off another) | - |
| WAR-HAM-M-3 | Your Shockwave Leap leaps 9 meters away from your aim, and its shockwave goes off where you took off instead of where you land | The engage becomes an escape that clears what was on you. | Players who need room. | PARTIAL: `Backward` (STs.cpp:4662-4679, Recoil Dash) moves away from the aim, and a blast at the start point exists (`ExplodeAtBothEnds`, STs.cpp:4598) | M | 3 | Original | - |
| WAR-HAM-M-4 | Your Shockwave Leap ploughs along the ground instead of leaping: you charge 9 meters, striking every enemy in your path, and the shockwave goes off where you stop | A leap over the pack becomes a charge through it. | Players who want to hit on the way in. | PARTIAL when proposed; its note said no stat changes a row's Mode, which was out of date: `shape_mode_flicker` and the other `shape_mode_` stats already did (`UCataclysmShapeParamRows`). BUILT 2026-12-13 as `movement_ploughs` 1, a leap that ploughs rather than a change of Mode: the user moves the leap's 9 m along the ground through enemies, every enemy within 1.5 m of the path (a judgement) is struck once at 100% of the skill's hit (ruled), and the shockwave goes off where the user stops; an enemy on the path and inside the shockwave is struck once, by the shockwave (ruled) | M | 2 | Original | - |
| WAR-HAM-M-5 | Your Shockwave Leap leaves broken ground 3 meters across where you land for 4-6 seconds | A zone at the landing only. | Zone builds. | EXISTS: `zone_at_impact_seconds` (Movement call STs.cpp:5335, 5905). Differs from the generic both-ends zone by placing one at the landing. BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Your Shockwave Leap leaves broken ground 3 meters across where you land for 4-6 seconds". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, ruling 6); the proposal said: "Your Shockwave Leap leaves a 3 meter fissure where you land for 4-6 seconds". | S | 4 | Original | - |
| WAR-HAM-M-6 | Your Shockwave Leap brings your allies (minions) and gadgets within 5 meters of you along, setting them down in a ring around your landing | The leap moves your whole force at once. | Minion and gadget players. | PARTIAL: `gadgets_pulled_to_placed` (gen GADGETS_PULLED_TO_PLACED_ACTION, Forward Operating Base) moves gadgets into a ring round a point; moving them and minions to a landing is new | M | 3 | Original | Saboteur Forward Operating Base already regroups gadgets |
| WAR-HAM-M-7 | Your Shockwave Leap's shockwave rolls outward as a ring to 10 meters over 1 second, knocking back what it reaches | A wider, travelling knockback. | Control players. | NEW: an expanding ring | M | 2 | Original | - |

#### War_Warhammer_Ultimate -- Worldbreaker (Ultimate, Projectile)
What it does now: marks a point up to 8 m; you are held 1.5 s; then an 8 m blast knocks down 3 s, removes all armour for 6 s and leaves a 2 m fissure for 10 s.
Built: yes (`CastDelay`, `HoldsDuringDelay`, Speed=0 land; slice WS4d; walk refusal on #3043).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-HAM-U-1 | Your Worldbreaker splits the ground: 4-6 fissures run 10 meters outward from the impact | The ultimate claims the whole screen. | Two-hander players. | PARTIAL: `LeaveZoneAlong` (ST.cpp:4654) and `Terrain=Fissure` | M | 1 | PoE "Earthshatter creates +1 fissures" [F/S] | - |
| WAR-HAM-U-2 | Your Worldbreaker pulls every enemy within 16 meters into the impact as it lands | Gathers everything into the blast. | Clear builds. | PARTIAL: `ForcedMovement=Pull` acts on struck enemies; a wider pull before the blast is new | M | 2 | Original | - |
| WAR-HAM-U-3 | Your Worldbreaker no longer holds you, but its blast deals 60% less damage | Mobility for power. | Players who hate rooting. | PARTIAL when proposed: `HoldsDuringDelay` (Shape.cpp:1421) has no stat; dropping it puts Worldbreaker in `repeat_skill`'s reach (N7). BUILT 2026-12-14 as `cast_delay_does_not_hold` 1 with `attack_damage` more -30 (the code the same day, #3361); -60 since 2026-12-22, when the blast went from 400% to 675%. The stat leaves the row's own flag as it is, so the skill stays out of `repeat_skill` and Wild Magic (ruled 2026-12-14; see `docs/DECISIONS.md`) | S | 3 | LE "Anchored Timeline" (trade) | - |
| WAR-HAM-U-4 | Your Worldbreaker's fissure erupts every 2 seconds for 50% of the blast's damage | The fissure keeps hitting hard. | Burst builds. | NEW: a periodic blast from a zone | M | 2 | D4 Aspect of Frozen Orbit | - |
| WAR-HAM-U-5 | Your Worldbreaker leaves a crater that enemies inside cannot leave for 3 seconds | Holds the pack in the fissure. | Control builds. | PARTIAL: `Terrain=Pit` (Open Grave, Crater rows) | M | 2 | Original | - |
| WAR-HAM-U-6 | During your Worldbreaker's 1.5 second hold, the marked point follows your aim at up to 6 meters a second | You steer the impact onto a moving pack. | Players who dislike a fixed ultimate. | NEW: the mark is fixed at the press (STs.cpp:1581) | M | 2 | Original | - |

### Whip

#### War_Whip_Support -- Entangle (Support, Debuff)
What it does now: binds one enemy within 10 m: Crippled by 50% and takes 20% increased damage for 5 s.
Built: yes (Debuff shape, `Effect=Cripple`, `DamageTakenIncreased` read).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-WHP-P-1 | When an enemy under your Entangle dies, the whip leaps to the nearest enemy within 6 meters for the time left | The debuff walks through a pack. | Whip players. | PARTIAL: `OnDeath=SpreadDebuff` (ST.cpp:2158) on Death Warrant, Anathema, Quarry | S | 2 | Original | - |
| WAR-WHP-P-2 | Your Entangle binds 2-3 enemies near its target | One cast slows several. | Control players. | PARTIAL: `MaxTargets=1` has no stat on Debuff | S | 2 | PoE Chain | - |
| WAR-WHP-P-3 | Your Entangle ties its target to the nearest other enemy within 6 meters; both share its Cripple and damage taken | Two bound enemies for one cast. | Whip players. | PARTIAL when proposed: `Tether` (`BindTether`) on Projectile rows only. BUILT 2026-12-19 as `debuff_ties_to_nearest_metres` 6 (the code 2026-12-18); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: the nearest other enemy within 6 m of each enemy taken is taken too, and the two are bound by a tether that drags them back past 6 m and burns nothing, for the curse's time | M | 1 | TLI "Web of Lightning" | - |
| WAR-WHP-P-4 | Your Entangle keeps its target leashed to you: the bind lasts for as long as you stay within 10 meters of it, up to 15 seconds | The whip stays on one enemy while you fight around it. | Whip players who duel. | PARTIAL: a line binding characters exists (`BindTether`, STs.cpp:1382, Projectile rows only); a debuff that ends on distance is new | M | 3 | Original | - |
| WAR-WHP-P-5 | Your Entangle leaves a 3 meter patch of lashing whips under its target for 3-4 seconds | Adds area to a single-target debuff. | Zone builds. | EXISTS: `zone_at_impact_seconds` (Debuff call site, STs.cpp:8221). NOT BUILT: not data-only. Entangle's ground would deal nothing; the slowing variant is not built either | S | 3 | PoE "spawn on impact" pattern | - |
| WAR-WHP-P-6 | Your Entangle pins its target for its first 1.5 seconds | A hard hold before the slow. | Control players. | PARTIAL: `ForcedMovement=Pin` | S | 4 | Original | - |

#### War_Whip_Heavy -- Flaying Lash (Heavy, Strike)
What it does now: one enemy up to 6 m in a 30 degree cone; bleed at double its normal damage; Weaken for 2 s.
Built: yes (slice WS4a).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-WHP-H-1 | Your Flaying Lash chains to 2-3 more bleeding enemies within 5 meters of its target | A single crack becomes a chain. | Bleed builds. | PARTIAL. NOT BUILT, and not to be made as its own delivery: a War repeat of Unchained Fury's WAR-FST-U-1 (built 2026-12-19), locked out by the coordinating session 2026-12-19: both carry a War user's hit on to nearby enemies, so a War build would meet the same effect twice. When proposed: `frenzy_chain` (Thousand Deaths) chains on `hit_dealt` only while in Frenzy | S | 1 | PoE Chain; TLI "Web of Lightning" | Berserker Thousand Deaths: chains twice during Frenzy |
| WAR-WHP-H-2 | Your Flaying Lash cracks through every enemy in a 6 meter, 60 degree fan | Wider and multi-target, narrower than the generic 180. | Whip players. | EXISTS: `strike_arc_at_least_degrees` 60 (any least arc lifts the target limit, STs.cpp:446). BUILT in War's batch 1 (#2882, 2026-12-09) with this sentence | S | 3 | Original | - |
| WAR-WHP-H-3 | Critical strikes with your Flaying Lash deal at once all the damage your bleeds on the target have left to deal | Crits cash out the bleed. | Crit bleed builds. | EXISTS: `dot_remaining_target` on `critical_strike`. BUILT in War's batch 1 (#2882, 2026-12-09), reworded to say what the rows do: "Critical strikes with your Flaying Lash deal at once all the damage your bleeds on the target have left to deal". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, War's batch 1 of skill enchantments, ruling 1 (the rewording rule)); the proposal said: "Critical strikes with your Flaying Lash deal all of the target's remaining bleed at once". | S | 2 | Original | Berserker Hair Trigger / Coup de Grace |
| WAR-WHP-H-4 | Your Flaying Lash cracks a second time 0.4 seconds later for 50%-70% of its damage | Two cracks per press. | Whip players. | PARTIAL when proposed. NOT A DATA ROW, the coordinating session's ruling of 2026-12-09, so taken out of batch 3: echo_strike_later sizes its blow as a per cent of weapon damage, capped at 100 (`MAX_SIZED_BY_A_STAT_PERCENT` in `tools/generate_datatables.py`), and this row's 50%-70% of the lash's 282% is 141%-197%. BUILT 2026-12-10 as `echo_hit_later`, a share of what the hit sent, so the row states 50-70 (#3291); its workbook row written 2026-12-10 by `tools/apply_flaying_lash_echo_2026_12_10.py`: `echo_hit_later` on `hit_dealt`, 50-70, Event Value 0.4, requiring `Item.Weapon.Whip, Element.War, Slot.Heavy` | S | 3 | D4 Blood-bathed Aspect | - |
| WAR-WHP-H-5 | Your Flaying Lash executes bleeding enemies below 10%-15% health | Finishes what the bleed started. | Bleed builds. | EXISTS: `execute_target` on `hit_dealt`, `target_health_below` + `target_carries_a_dot`. NOT BUILT: not data-only. The bleeding clause needs a second condition, which an execute refuses | S | 2 | Original | - |
| WAR-WHP-H-6 | Your Flaying Lash cracks hardest at its tip: an enemy 4-6 meters away takes 40% more and the lash has +300% bleed chance against it, so its bleed lands at three times its strength or more; an enemy closer than 4 meters takes 30% less | The whip rewards keeping its target at full reach. | Whip players who kite. | PARTIAL: damage sources are counted in `ScalingUnits` (ST.cpp:2696-2851); a distance-to-target source is new. Chance: above 100% the excess raises magnitude (`UCataclysmAilments::Application`, `CataclysmAilments.cpp:209-214`). | S | 3 | Original | - |

#### War_Whip_Special -- Snare Line (Special, Strike, trap)
What it does now: places a whip trap; when an enemy comes within 4 m it lashes out, drags that one enemy to the trap and holds it 3 s, with a burst of damage and bleed; reserves 5 Fervour.
Built: yes (`PlacesTrap`, `ForcedMovement=Pull,Pin`; slice WS3).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-WHP-S-1 | Your Snare Line seizes every enemy within 4 meters, all 360 degrees round it, and drags them all to the trap | A single grab becomes a vacuum. | Trap players. | EXISTS: `strike_arc_at_least_degrees` 360 (lifts `MaxTargets=1`, STs.cpp:446; the trap's cast is the row's Strike, N5). BUILT in #2882's first five (2026-12-04) | S | 1 | Original | Saboteur Overwhelming Presence doubles trigger radius |
| WAR-WHP-S-2 | Your Snare Line is worn instead of placed: it follows you and lashes out at the first enemy to come within 4 meters of you, once every 3 seconds | The trap becomes a guard that travels with you. | Trap players who melee. | PARTIAL: gadgets already walk after their summoner (Walking Arsenal, `ACataclysmMinion::GadgetFollowWithinCmFor`, Minion.cpp:3789); a trap that follows and re-arms is new. BUILT 2026-12-13 as `trap_worn_rearm_seconds` 3: a press puts the trap on the player, where it stays as they move; it lashes the first enemy within 4 m, drags it to the player and pins it for 3 s where it was dragged (ruled), and arms again 3 s later instead of being used up; it lasts the trap's 20 s and still reserves its Fervour (ruled), and a new press takes off the worn trap (ruled) | M | 2 | Original | - |
| WAR-WHP-S-3 | When its hold ends, your Snare Line hurls the held enemy 6 meters into the nearest other enemy | The catch becomes a throw. | Control players. | NEW: a throw at another enemy | M | 2 | Original | - |
| WAR-WHP-S-4 | Your Snare Line taunts every enemy within 8 meters to the trap when it arms | Pulls attention to the trap. | Trap players. | PARTIAL: `taunt_enemies_near_trap` (Baited) acts on `trap_armed`, whose tags are the trap's type, not the skill | S | 3 | Original | Saboteur Baited is the same rule for every trap |
| WAR-WHP-S-5 | Your Snare Line ties the held enemy to the trap with a wire; enemies crossing the wire are pinned for 1 second | A held enemy becomes a fence. | Trap players. | PARTIAL: Cat's Cradle's wires between traps and gadgets exist | M | 2 | Original | Saboteur Cat's Cradle |
| WAR-WHP-S-6 | Enemies your Snare Line catches bleed at triple strength | The hold becomes a kill. | Bleed builds. | EXISTS when proposed: `apply_status` Bleed on `hit_dealt` (sized). BUILT 2026-12-14 as `apply_status_sized` Bleed 3 on `hit_dealt`, with no wait; the trap's own bleed refreshes it rather than replacing it (`Cataclysm.SkillEnchantmentRows.SnareLineWornBleedsAtTripleStrengthAndItsOwnBleedRefreshesIt`) | S | 4 | Original | - |

#### War_Whip_Movement -- Whip Swing (Movement, Blink)
What it does now: swings you to a point or enemy up to 10 m at once; at an enemy, stuns it 0.75 s on arrival.
Built: yes (Blink mode, `Effect=Stun`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-WHP-M-1 | Your Whip Swing swaps places with the enemy you hook, rolling 100% stun chance on it where you stood | Repositions an enemy instead of you. | Control players. | PARTIAL: `Mode=Swap` (STs.cpp:5085-5117) has no stat. Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | S | 2 | Original | - |
| WAR-WHP-M-2 | You can swing back to where you started within 3 seconds of arriving | Hit and return. | Evasive players. | PARTIAL: `Mode=Recall` | M | 2 | LE "Future Focus" | - |
| WAR-WHP-M-3 | Your Whip Swing lashes every enemy you pass with 100% bleed chance | The swing becomes an attack along its line. | Bleed builds. | PARTIAL: `movement_path_damage_percent` acts in Charge mode only (STs.cpp:4588). Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | S | 3 | Original | - |
| WAR-WHP-M-4 | Your Whip Swing leaves an armed Snare Line where you started | Swing away and leave a trap. | Trap players. | PARTIAL: `LeavesTrapAtDeparture` (Grapple, Vanishing Trap) with another row's trap | M | 1 | Original | Saboteur Trail of Wire |
| WAR-WHP-M-5 | Within 1.5 seconds of your Whip Swing arriving, your next attack also cracks the whip all round you, hitting every enemy within 4 meters | The swing ends in a spinning crack. | Whip players who swing into packs. | PARTIAL: `use_hits_all_nearby` makes one use hit everything within 3 m (ASC.cpp:7100, STs.cpp:449), granted on `skill_use` for that same use; holding it for the next attack after the swing is new | S | 3 | Original | - |
| WAR-WHP-M-6 | Your Whip Swing throws every enemy it strikes 4-6 meters away from you | Hook, stun, scatter. | Kiting players. | EXISTS when proposed: `knock_back_target` on `hit_dealt`. BUILT 2026-12-14 as `knock_back_target` 4-6 on `hit_dealt`, with no wait; every enemy its arrival strikes, since the action cannot single out a hooked one | S | 4 | Original | - |

#### War_Whip_Ultimate -- Whirlwind of Steel (Ultimate, Strike)
What it does now: a 4 s spin striking everything within 7 m every 0.5 s; each strike bleeds and Cripples 30% for 1 s.
Built: yes (spin by `Duration`/`Interval`, STs.cpp:355-375; slice WS4d added only its row, and its slow is on #3043).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| WAR-WHP-U-1 | Each lash of your Whirlwind of Steel throws a blade trap 4-7 meters out that lasts 4 seconds and strikes with 100% bleed chance | The spin seeds a trap field. | Trap hybrids. | PARTIAL: `LeaveTrapAt` (ST.cpp:3094) and `LeavesTrapsInARing` (STs.cpp:3959-3977). Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 1 | Original | Saboteur Saturation and trap-count keystones scale with traps |
| WAR-WHP-U-2 | Each lash of your Whirlwind of Steel pulls enemies 1 meter toward you | The storm draws the pack in. | Clear builds. | PARTIAL: `ForcedMovement=Pull` | S | 2 | Original | - |
| WAR-WHP-U-3 | Your Whirlwind of Steel ends with a crack dealing 250%-350% weapon damage to everything within 7 meters | A payoff at the end. | Burst builds. | PARTIAL: `FinalHitPercent` (STs.cpp:697-699) | S | 2 | Original | - |
| WAR-WHP-U-4 | Once each time your Whirlwind of Steel strikes, a critical strike from it also strikes every enemy within 12 meters of you for 30%-50% of the damage that critical strike dealt | Crits reach past 7 m. | Crit builds. | EXISTS: `smite_nearby_by_hit` on `critical_strike`, EventValue 12. BUILT in War's batch 1 (#2882, 2026-12-09), reworded to say what the rows do: "Once each time your Whirlwind of Steel strikes, a critical strike from it also strikes every enemy within 12 meters of you for 30%-50% of the damage that critical strike dealt"; the trigger cooldown is the default 0.25 seconds, one smite per spin tick, the coordinating session's ruling, because with none k critical strikes on N enemies would deal damage growing with k times N. The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, War's batch 1 of skill enchantments, ruling 1 (the rewording rule)); the proposal said: "Critical lashes from your Whirlwind of Steel crack outward to 12 meters for 30%-50% of the hit". | S | 3 | PoE Cast On Critical Strike | Berserker Pure Carnage |
| WAR-WHP-U-5 | Your Whirlwind of Steel cuts down enemy projectiles that enter it | A defensive ultimate against ranged packs. | Players facing archers. | NEW: destroying projectiles in a radius | M | 2 | Original | - |
| WAR-WHP-U-6 | Your Whirlwind of Steel is left as a 7 meter storm where you cast it for 4 seconds, and you act freely meanwhile, but its lashes deal 78% less damage | The spin becomes a zone. | Players who want to keep moving. | PARTIAL when proposed. BUILT 2026-12-19 as `strike_spin_left_where_cast` 1 (the code 2026-12-19); its workbook row was written 2026-12-20 by `tools/apply_code_built_rows_batch11_2026_12_20.py`. The 78% is an `attack_damage` more row since 2026-12-22: nine lashes of 200% would deal 1,800% while you attack as well, and an Ultimate that leaves you free deals about 400%. The spin's point is fixed where it is cast and each lash is the skill's own swing from there, so its other rows reach every lash; once the first swing lands the user is let go: other skills no longer wait for the spin and a hit no longer cuts it short. The cooldown starts at the cast (ruled 2026-12-19). No ground zone is used | M | 2 | TLI "Freezing Point" (no casting action) | - |
| WAR-WHP-U-7 | Enemies killed in your Whirlwind of Steel pass their bleed to the strongest enemy within 10 meters | Bleed moves to the next target. | Bleed builds. | PARTIAL: `pass_bleed_left_to_strongest` acts on an afflicted death, not tagged with the skill | S | 3 | Original | - |

---

---

# Death


**Notes on status, checked in the code**

Read at `origin/development` f0bc369d3, worktree `upbeat-khorana-05a674`, read-only. File:line references use the
mechanism catalogue's short names (`ST.cpp` = CataclysmSkillTemplate.cpp, `STs.cpp` = CataclysmSkillTemplates.cpp,
`ASC.cpp`, `Proj.cpp`), all under `game/Source/Cataclysm/AbilitySystem/`.

Facts I checked myself that decide several statuses below (beyond the catalogue):

- `skill_end` is raised with the ending skill's tags (`ST.cpp:1004`, `Ended->ActOnEvent(FName("skill_end"), &SkillTags)`),
  so a `skill_end` row can be scoped to one skill.
- `smite_nearby` strikes every enemy within 5 m of the WEARER (`NearbyActionRadiusCm = 500`, `ASC.h:2564`; hit at
  `ASC.cpp:12698-12705`), not around the event's target. Action hits are depth one and set off no further rows.
- Carrion Crows' crow is an ordinary hit carrying the buff's own `SkillTags` (`STs.cpp:3629-3636`), so `hit_dealt`,
  `critical_strike` and `kill` rows scoped to the crossbow Support reach the crows and nothing else.
- A rack throw reads `PierceWithRows()` and `LetItGlance` (`STs.cpp:2209, 2228`), so `projectile_pierce_all` and
  `projectile_bounces` DO reach None Spared; only `projectile_count` does not.
- Gravetouch's burst is a death consequence that fires none of the caster's on-hit rows (`CataclysmWoundBurst.cpp:115-125`).
- `minion_death_blast_*` and `minion_duration` are commander-wide stats asked without skill tags
  (`CataclysmMinion.cpp:2986-2990`, 2031), so they cannot be scoped to one summon skill.
- `AllyDamageTakenLess` and `BurnsAttackers` are read by the SelfBuff template only (`STs.cpp:3910-4124`, 3393).
- `Type.Channel` skills exist (`Dungeon/CataclysmDungeonModifierEffects.cpp:3611`).
- Not checked: whether `tools/generate_datatables.py` accepts `Item.Weapon.*`/`Element.*` in an enchantment row's
  RequiredTags. Every `EXISTS` below depends on it (catalogue section 10).

---

### All (aura)

#### Death_All_Aura -- Pall of Ending (Aura, Aura)
What it does now: a 10 m aura; enemies in it deal 15% less damage, you and your side deal 10% more; no damage of its own.
Built: yes, with caveat (the Weaken and the 10% `AllyMoreDamage` are acted on, `STs.cpp:7675-7763`, and no damage is ruled, `ST.cpp:279-292`; I did not trace the "5 seconds after they leave" linger)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-ALL-A-1 | Your Pall of Ending gathers the dead: each enemy that dies within it adds a soul, and at 8-12 souls they break out as a wave dealing 300%-500% weapon damage to every enemy within it | The aura gains a payoff that fires itself in long fights | Pack-clearing aura users | NEW: a per-aura death counter and a point-blank blast at the count | M | 1 | Original (the D4 Frozen Orbit end-burst, fed by deaths) | - |
| DTH-ALL-A-2 | Enemies that die within your Pall of Ending rise as husks that fight for you for 4-6 seconds, if your Fervour has room | Every death in the aura becomes a short-lived minion | Necromancer minion builds | PARTIAL: `OnDeath=Rise` / `UCataclysmRisingCurse` (`ST.cpp:2179`) marks from a Debuff row; the aura pulse must mark instead | M | 2 | Original | Necromancer Last Breath: free husks detonated pay twice their reserve, a Fervour loop |
| DTH-ALL-A-3 | An enemy that walks out of your Pall of Ending still Weakened carries the cold with it: every enemy within 3 meters of it is Weakened by 15% too, for as long as its own Weaken lasts | The Weaken spreads past the 10 m ring through enemies that leave it | Aura players who kite at the ring's edge | NEW: the pulse lays its Weaken on those inside (`ApplyNamedEffectsTo`, `STs.cpp:7522-7536`) and one that walks out keeps it for its own duration; laying it around that carrier is new | M | 3 | Original | - |
| DTH-ALL-A-4 | Your Pall of Ending stands around your nearest permanent minion instead of you, and is 30%-50% wider | The aura moves to the front line while you stay back | Summoners who stand behind a Reaper or Guards | NEW when proposed: re-anchoring an aura on another actor. BUILT 2026-12-19 as `aura_stands_around_permanent_minion` 1, the width being `area_of_effect` increased 30-50 on the same row (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: the ring is centred on the caster's nearest living permanent minion for everything it does, moves to the next nearest when that one dies and to the caster when none is left, and the caster carries its More only while inside it | M | 2 | Original | Necromancer Lone Revenant: one huge permanent minion carries the whole aura |
| DTH-ALL-A-5 | The first time each enemy enters your Pall of Ending, grave-cold strikes it for 100%-150% weapon damage and knocks it down for 1 second; once every 8 seconds per enemy | The aura punishes enemies for walking in | Melee and kiting builds alike | NEW: an aura entry event (the aura already tracks who is inside, `STs.cpp:7832-7843`, for allies only) | M | 3 | Original | - |
| DTH-ALL-A-6 | Each enemy that dies within your Pall of Ending leaves a 3-meter patch of grave-cold for 4 seconds that weakens whatever stands in it by 15% | The aura leaves weakening ground behind as you move | Players who move through packs | PARTIAL: `LeaveGroundAt` (`ST.cpp:4472`) and a zone carrying `Effect` (`STs.cpp:2830`); the aura needs a death hook | M | 3 | PoE Earthshatter enchant (ground effect from the skill) | - |
| DTH-ALL-A-7 | Your Pall of Ending makes you, your minions and allies within it take 10%-15% less damage instead of dealing 10% more | The aura turns from offence to defence | Hardcore and minion-tank players | PARTIAL: `AllyDamageTakenLess` key exists but is read by SelfBuff only (`STs.cpp:3910-4124`) | S | 4 | LE Molten Shield (conversion of a skill's part) | Necromancer Bone Armour / Grave Pact: three damage-taken reductions on minions stack |

### Crossbow

#### Death_Crossbow_Support -- Carrion Crows (Support, SelfBuff)
What it does now: for 8 s each critical strike sends a crow at the struck enemy (or nearest within 10 m if it died) for 40%; at most four a second.
Built: yes (`UCataclysmSelfBuffSkill::CriticalStrikeLanded`, `STs.cpp:3572-3640`; told from `ST.cpp:1832`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-XB-P-1 | Your Carrion Crows' own critical strikes can call another crow, each crow in the chain dealing 30%-50% less damage than the one before | Crows chain from crow to crow on a crit build | Critical-strike crossbow builds | PARTIAL: the "a crow's own critical strike calls no other" guard (`STs.cpp:3575`) is one condition to lift by a stat | S | 1 | PoE Cast On Critical Strike, priced by PoE "less" | Shadow Deathmark: every crow crit on the marked enemy pays 5 Fervour |
| DTH-XB-P-2 | Each crow that strikes drives a coffin nail: your critical strike chance against that enemy is 5% higher for each, up to 4 | Crows raise the crit chance that calls more crows | Crit-loop players | PARTIAL: `UCataclysmCoffinNails` (`CataclysmCoffinNails.cpp:70`) is driven only by a shot stating `CritChanceAgainst` | S | 2 | Original | Soul Collector Death's Focus / Shadow Honed Edge: more crit sources on a self-feeding loop |
| DTH-XB-P-3 | A crow that kills its enemy flies on to the nearest enemy within 10 meters and strikes again, up to 3 times | Crows chain through a pack on kills | Pack-clearing crossbow builds | PARTIAL: the nearest-enemy search for a killed target exists (`STs.cpp:3597-3612`); needs a repeat loop | S | 3 | PoE Chain | - |
| DTH-XB-P-4 | Carrion Crows lasts until you go 3 seconds without a critical strike, instead of 8 seconds, but its crows deal 30% less damage | The buff becomes permanent while you keep critting | High-crit players, None Spared users | PARTIAL: `KillRefreshesDuration` (`STs.cpp:3212`) refreshes on a kill; a crit refresh is a sibling | S | 2 | Original (Battle Rage's refresh, moved to crits) | - |
| DTH-XB-P-5 | Every crow's strike has 100% Necrosis chance | Crows lay a damage-over-time ailment | Necrosis builds on a crossbow | PARTIAL: `apply_status` (Ailment Necrosis) on `hit_dealt`, scoped to the crow's tags. A minion's own chance: the player's chances do not cross to a minion's blow (`CataclysmMinion.cpp:272-278`, #899). | S | 4 | Original | - |
| DTH-XB-P-6 | While Carrion Crows runs, a crow circles you and strikes the nearest enemy within 10 meters once each second, critical strike or not | The buff gives steady damage to low-crit builds | Starting characters, low-crit builds | PARTIAL: `every_seconds` event and `strike_target` exist, but no condition "while this buff runs" | M | 3 | Original | - |
| DTH-XB-P-7 | When Carrion Crows ends, the flock strikes every enemy within 5 meters of you for 60%-100% weapon damage | The buff ends with a burst | Players who fight up close with a crossbow | EXISTS: `smite_nearby` on `skill_end` (raised with the skill's tags, `ST.cpp:1004`; 5 m around you, `ASC.h:2564`). BUILT in Death's slice 1 (#2882, 2026-12-05). Not on a cancelled use, which raises no `skill_end` | S | 4 | D4 Aspect of Frozen Orbit (end-of-life burst) | - |

#### Death_Crossbow_Heavy -- Coffin Nail (Heavy, Projectile)
What it does now: one bolt at the first enemy in 14 m; each nail gives +5% crit chance against that enemy, up to 4, kept while renewed within 4 s.
Built: yes (`UCataclysmCoffinNails`, `CataclysmCoffinNails.cpp:70`, laid from `LayWhatALandedShotCarries`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-XB-H-1 | Driving a 4th nail into an enemy hammers them home: the nails burst for 150%-250% weapon damage to it and every enemy within 3 meters, and its count starts again | Every fourth nail becomes an area explosion | Crit crossbow builds wanting pack damage | PARTIAL: the per-target nail count exists in `UCataclysmCoffinNails`; a burst at the cap is new (pattern of the shipped `ailment_detonates_when_reapplied`) | M | 1 | Original (shape of the shipped Void Splinter detonation row) | - |
| DTH-XB-H-2 | When an enemy carrying Coffin Nails dies, its nails fly out, each into a different enemy within 8 meters | Nails carry from a dying enemy into the pack | Pack-clearing crit builds | PARTIAL: `OnDeath=Leap` hops a buried weapon (`BuryInStruck`, `STs.cpp:2411-2460`); splitting the count is new | M | 2 | PoE Split Arrow of Splitting (one becomes several) | - |
| DTH-XB-H-3 | Your Coffin Nail passes through every enemy in its line and nails each, but deals 20%-30% less damage | One nail marks a whole line | Crossbow players lining up packs | EXISTS: `projectile_pierce_all` plus a less-damage row, scoped; generic pierce is spell-only and does not reach it. BUILT in Death's slice 1 (#2882, 2026-12-05): `projectile_pierce_all` and the less damage as `attack_damage` and `spell_damage` more, as every shipped less-damage row is | S | 3 | PoE Pierce (memory) priced as GMP | - |
| DTH-XB-H-4 | Your Coffin Nail fires 2 nails at the same enemy 0.15 seconds apart, each dealing 30% less damage | Two nails per press, so the cap fills twice as fast | Single-target crit builds | PARTIAL: rack `Count`+`Interval` (`ThrowsRepeatedly`, `STs.cpp:2075`); no stat turns a single throw into a rack | M | 2 | PoE Volley pricing | Soul Collector Second Vow threshold: an extra projectile on top of two nails |
| DTH-XB-H-5 | Your Coffin Nail ricochets once to the enemy carrying the most nails within 10 meters | The nail seeks the most-nailed enemy instead of the nearest | Players focusing elites in a pack | NEW: glance target is fixed to nearest (`GlanceOnwardFrom`, `Proj.cpp:1052`); a "most nails" choice is new. Differs from the generic ricochet by its target | M | 3 | LE Heartseeker Exposed (recurve to a chosen target) | - |
| DTH-XB-H-6 | Driving the 4th nail into an enemy pins it in place for 1-1.5 seconds | The cap becomes crowd control | Kiting crossbow players | PARTIAL: Pin via `ApplyForcedMovementTo` (`ST.cpp:4217`); the nail cap is not an event | S | 3 | Original | - |
| DTH-XB-H-7 | Your Coffin Nail's critical strikes give you 2-3 Fervour | Each crit nail feeds the class bar | Fervour-threshold Soul Collector players | EXISTS: `class_resource` on `critical_strike`, scoped. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence | S | 4 | Original | - |

#### Death_Crossbow_Special -- Effigy (Special, Deployable)
What it does now: a bolt raises an effigy for 5 s that taunts non-Boss enemies within 8 m; with the Siphon keystone it siphons; reserves 5 Fervour.
Built: yes (taunt `Taunts=1`, `CataclysmNecromancerArmy.cpp:641`; siphon `Machine->bWidensSummonersSiphon`, `STs.cpp:6111`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-XB-S-1 | Each time an enemy strikes your Effigy, it uses the last skill you used at that enemy, at most once every 2 seconds | The decoy fights back with your own skills | Build-around crossbow players | PARTIAL: `gadgets_copy_your_last_skill` (`CataclysmMinion.cpp:1164`) works for Type.Gadget machines; Effigy is `Type.Deployable`/`Type.Minion` | M | 1 | LE Sigeon's Reprisal (retaliate with a skill) | - |
| DTH-XB-S-2 | Your Effigy looses a bolt at the nearest enemy within 14 meters every second for 40%-60% weapon damage | The decoy becomes a turret as well | Ranged players who want damage while kiting | PARTIAL when proposed: shooting machines exist (Bolt Turret, Ballista); the Effigy's MinionType has no attack. BUILT 2026-12-19 as `deployable_shoots_weapon_percent` 40-60 (the code 2026-12-18); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: each attack the Effigy's brain chooses also looses one bolt of the user's, priced as that percent of the user's weapon damage with the Effigy's tags, at a target within the skill's 14 m; each bolt is fired alone | M | 2 | PoE Ballista Totem | - |
| DTH-XB-S-3 | When your Effigy falls or its time ends, it bursts for 200%-300% weapon damage to every enemy within 5 meters | The taunt gathers enemies, then the effigy explodes on them | Players who pair taunt with area damage | PARTIAL: `UCataclysmDeployableSelfBlast::StrikeWithADeathBlast` (`CataclysmMinion.cpp:2968`) exists; the commander-wide `minion_death_blast_*` cannot be scoped to this skill | M | 2 | Original | Necromancer Last Breath: if counted as a detonation, pays 10 Fervour per Effigy |
| DTH-XB-S-4 | You may have 2-3 Effigies standing at once; each reserves 5 Fervour | Several decoys split a pack | Players who hold several chokepoints | PARTIAL: row `Count=1`; no stat raises it | S | 2 | Original | - |
| DTH-XB-S-5 | Your Effigy rolls 100% Necrosis chance on every enemy that lands a blow on it | Enemies hurt themselves by attacking the decoy | Necrosis builds | PARTIAL: `BurnsAttackers` (`STs.cpp:3393`) does this for a SelfBuff with Burn; a machine needs its own reader. Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | M | 3 | Original | - |
| DTH-XB-S-6 | Your Effigy's bolt can be fired into a non-Boss enemy: that enemy becomes the effigy for 5 seconds, and every enemy within 8 meters turns on it and attacks it | The decoy is an enemy, so the pack strikes one of its own | Crossbow players without minions | PARTIAL: `UCataclysmTaunt::ApplyTaunt` (`CataclysmTaunt.h:61`) makes creatures target only their taunter but refuses one not hostile to them; enemy-on-enemy blows are new | L | 2 | Original | - |
| DTH-XB-S-7 | Once every 20 seconds, a hit that takes you below 35% health raises an Effigy where you stand, at no cost | The decoy saves you automatically | Hardcore players | PARTIAL: `health_falls_below` event and `UCataclysmTriggeredSkill::Trigger` exist; a row naming one skill is hard-wired only (`ASC.cpp:7276`) | M | 2 | PoE Cast when Damage Taken (memory) / LE Sigeon's Reprisal | - |

#### Death_Crossbow_Movement -- Parting Shot (Movement, Movement)
What it does now: leap up to 10 m; on landing the nearest enemy within 10 m is struck and Crippled 30% for 3 s.
Built: yes, with caveat (the "bolt" is the landing's instant hit on one enemy, `MaxTargets=1`, laid by `LayTheRowsEffectsOn`, `STs.cpp:5262-5276`; no flying projectile exists, so projectile stats never reach it)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-XB-M-1 | Parting Shot leaves an Effigy where you leapt from, standing for 3 seconds | Every escape leaves a taunting decoy behind | Kiting crossbow players | PARTIAL: `LeavesTrapAtDeparture` (`STs.cpp:5241-5243`) leaves a trap; leaving the Effigy machine is new | M | 1 | Original | Shadow Afterimage: two things left at the start point |
| DTH-XB-M-2 | Parting Shot looses a bolt at 2-4 more of the nearest enemies within 10 meters as you land | The landing hits a group | Pack-clearing kiters | PARTIAL: `MaxTargets` is a row key; no stat raises it on a Movement. BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Parting Shot looses a bolt at 2-4 more of the nearest enemies within 10 meters as you land". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, the refused sentences the coordinating session accepted); the proposal said: "Parting Shot looses a bolt at each of 3-5 enemies within 10 meters as you land, each dealing 30% less damage". | S | 3 | PoE GMP pricing | - |
| DTH-XB-M-3 | Parting Shot leaps backward, away from where you aim, and looses its bolt at the nearest enemy to where you left | A real disengage that shoots what chased you | Ranged players under melee pressure | PARTIAL when proposed: `Backward` key (Recoil Dash, `STs.cpp:4676`). BUILT 2026-12-14 as `movement_leaps_backward` 1 (the code the same day, #3367). Since 2026-12-14 the bolt flies, at 3000 cm a second, as Parting Shot's own does without the row (`LoosesBolts`) | S | 3 | LE Volatile Reversal (direction change) | - |
| DTH-XB-M-4 | Parting Shot's bolt drives a coffin nail into what it hits | The escape sets up crit chance on the target | Coffin Nail and crit players | PARTIAL: `UCataclysmCoffinNails` is laid only by a flying shot | S | 3 | Original | - |
| DTH-XB-M-5 | You stay in the air 1 second longer on Parting Shot, untouchable, and its bolt is always a critical strike | Safe hang time and a guaranteed crit to call crows | Carrion Crows users | PARTIAL: `Untargetable` (`STs.cpp:4881`) on Leap; a forced crit on a movement hit is new | S | 2 | Original | - |
| DTH-XB-M-6 | As you take off, Parting Shot fires a fan of 5 bolts toward where you aim, each dealing 50% less damage | The leap opens with a spread shot | Players who leap into fights | PARTIAL: the fan exists for Projectile shape (`STs.cpp:1681-1785`); a Movement cannot fire one | M | 3 | PoE GMP | - |
| DTH-XB-M-7 | Each enemy Parting Shot's bolt kills gives you 5 Fervour and leaves remains | Escapes feed Fervour and remains | Necromancer remains builds | PARTIAL: `KillFervour` key exists for skill kills; remains need Bone Fuse's hook outside the keystone | S | 4 | Original | - |

#### Death_Crossbow_Ultimate -- None Spared (Ultimate, Projectile)
What it does now: a 12-bolt rack over 1.5 s, round-robin through enemies in 14 m, each 35% and always a critical strike.
Built: yes (rack `ThrowOne`, `STs.cpp:2171`; `TargetMode=All` in `NextThrowTarget`, `STs.cpp:2129`; row `CritChancePercent=100`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-XB-U-1 | Every enemy None Spared kills adds 1 bolt to the volley, up to 6-10 more | Kills extend the volley | Pack-clearing crossbow builds | PARTIAL when proposed: rack `Count` is the limit in `ThrowOne` (`STs.cpp:2177`); a kill must raise it. BUILT 2026-12-09 as `rack_throws_added_by_kills` 6-10 | S | 1 | Original (Danse Macabre's kill extension, on a rack) | Soul Collector Reaper's Edge / Shadow Death Sentence: execute-kills feed more bolts |
| DTH-XB-U-2 | None Spared can be held: it looses 8 bolts a second for as long as you hold it, each bolt costing 4 mana | The ultimate becomes a channel | Mana-heavy crossbow builds | PARTIAL: `Type.Channel` skills and racks both exist; a held rack is new | M | 1 | TLI Blizzard: Freezing Point (a skill changed to another kind) | Soul Collector Third Vow threshold: at 60 Fervour skills cost no mana, so the channel is free |
| DTH-XB-U-3 | None Spared's bolts go to the enemies with the least health first | Each bolt finishes what it can, fewer wasted crits | Players clearing many weak enemies | PARTIAL: `NextThrowTarget` (`STs.cpp:2129-2169`) has All, Nearest, Furthest; one more mode | S | 3 | Original | - |
| DTH-XB-U-4 | None Spared's bolts pass through every enemy between you and the enemy each is loosed at, but deal 20% less damage | Twelve critical lines through a crowd | Crossbow pack clearers | EXISTS: `projectile_pierce_all` (rack reads `PierceWithRows`, `STs.cpp:2209`), plus a less-damage row. BUILT in Death's slice 1 (#2882, 2026-12-05), reworded to what the rack does, the coordinating session's judgement: each bolt is fired at its target's position and stops there, so it passes through the enemies between and none beyond | S | 2 | PoE GMP pricing | - |
| DTH-XB-U-5 | None Spared's bolts go to the enemies within 4 meters of where you are aiming at the moment each bolt is loosed, so you can sweep the volley across a room | The volley is steered by the cursor while it fires | Crossbow players picking targets in a crowd | PARTIAL: `NextThrowTarget` (`STs.cpp:2128-2168`) already picks afresh for every throw, around `CastOrigin()`; reading the aim live is new (fixed at the press, `STs.cpp:1881-1899`) | M | 2 | PoE Greater Multiple Projectiles (the cursor sets the arc) | - |
| DTH-XB-U-6 | Every bolt of None Spared has 100% Necrosis chance | The volley lays a damage-over-time ailment on all twelve targets | Necrosis builds | EXISTS: `apply_status` (Ailment Necrosis) on `hit_dealt`, scoped. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence, as a flat row on `necrosis_chance` rather than an `apply_status` action, so the chance is the ailment's own, read with the skill's tags | S | 4 | Original | - |
| DTH-XB-U-7 | None Spared's last bolt is a coffin nail that drives 4 nails at once into the enemy it strikes | The volley ends by maxing one target's nails | Coffin Nail users against Bosses | PARTIAL: `UCataclysmCoffinNails`; the rack knows its last throw (`ThrowsMade`, `STs.cpp:2177`) | M | 3 | LE Spine of Malatros (replace a part of the skill) | - |

### Dagger

#### Death_Dagger_Support -- Grave Shroud (Support, Aura)
What it does now: for 6 s you cannot be slowed or stunned, and enemies within 4 m get Necrosis each second.
Built: yes (Aura `Ailment=Necrosis; Interval=1`; immunity asked of running abilities by `UCataclysmSkillTemplate::IsImmuneTo`, `ST.cpp:1587`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-DAG-P-1 | While Grave Shroud runs, every enemy that dies within 4 meters of you adds 1 second to it, up to 12 seconds | The shroud lasts as long as you keep killing | Melee dagger clearers | PARTIAL: `KillRefreshesDuration` (`STs.cpp:3212`) and `DurationPer`+`ScalingSource=Kill` (Danse Macabre) exist on other shapes | M | 1 | Original | Soul Collector Gathered Souls: same deaths also stack speed, so the shroud is near-permanent in a pack |
| DTH-DAG-P-2 | When Grave Shroud ends, every Necrosis you have on enemies within 5 meters deals all its remaining damage at once | The shroud ends in a burst | Necrosis builds | EXISTS: `dot_remaining_nearby` (Ailment Necrosis) on `skill_end`, scoped (`ST.cpp:1004`). BUILT in Death's slice 1 (#2882, 2026-12-05). Also when the shroud is ended early with its key | S | 2 | D4 Aspect of Frozen Orbit (end-of-life burst) | - |
| DTH-DAG-P-3 | Grave Shroud wraps your blade instead of you: for 6 seconds each dagger hit rolls 100% Necrosis chance on every enemy within 4 meters of what it hits, but you lose the shroud's immunity to slows and stuns | The Necrosis ring goes where you strike, not where you stand | Dagger players who fight at reach or throw Wraith Knife | PARTIAL: `EveryBlow` (`NoteBlowLanded`, `STs.cpp:3463`) lays a SelfBuff's ailment on each blow; an Aura row reading it, around the struck enemy, is new. Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | M | 2 | Original (Hemlock's `EveryBlow`, given to the shroud) | - |
| DTH-DAG-P-4 | An enemy that dies with Grave Shroud's Necrosis passes it to every enemy within 3 meters, with the time it had left | The ailment spreads through a pack | Damage-over-time spreaders | PARTIAL: `ailment_spread_on_death` exists (Bleed, Disease, Void Splinter) and is not scoped to a skill | S | 3 | PoE Contagion (memory) | Necromancer Plague Pit: a second spread of the same ailments |
| DTH-DAG-P-5 | Enemies that strike you while Grave Shroud runs are Crippled, moving and attacking 20% slower for 2 seconds | The shroud punishes attackers | Melee daggers who take hits | PARTIAL: `BurnsAttackers` (`STs.cpp:3393`) is the retaliation pattern, SelfBuff only | S | 3 | Original | - |
| DTH-DAG-P-6 | For the first second of Grave Shroud nothing can touch you | A short escape built into the support | Hardcore dagger players | PARTIAL: `Untargetable` is read on Movement only (`STs.cpp:4881, 5571`) | S | 2 | Original | - |
| DTH-DAG-P-7 | Grave Shroud also makes you immune to knockdown, pins and pulls | A full crowd-control shield for its duration | Players fighting heavy-CC Bosses | PARTIAL: `Immune` is a list key; adding kinds by stat is new | S | 4 | Original | - |

#### Death_Dagger_Heavy -- Gravepoint (Heavy, Strike)
What it does now: one enemy, gives Necrosis for 10 s; 40% more damage from behind.
Built: yes (`MoreDamageFromBehind`, `ST.cpp:3343-3360`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-DAG-H-1 | Gravepoint first puts you behind the enemy you aim at, up to 6 meters away, then strikes | Every Gravepoint is from behind, with a short step | Assassin dagger builds | NEW: a pre-strike relocation on a Strike (Movement `Requires=Target` and RearHits exist separately) | M | 1 | Original | - |
| DTH-DAG-H-2 | Gravepoint marks its enemy for 4 seconds: your next hit on it from any skill counts as from behind | One strike sets up a rear hit for another skill | Combo dagger players | PARTIAL: `SetStrikingFromBehindByRule` (`ST.cpp:3372`) sets from-behind for a rule; marking a target is new | M | 2 | Original | - |
| DTH-DAG-H-3 | Gravepoint from behind is always a critical strike | Positioning becomes a guaranteed crit | Crit daggers | PARTIAL: `bFromBehind` is known at `ST.cpp:3343`; forcing the crit there is new | S | 2 | Original | - |
| DTH-DAG-H-4 | When an enemy with Gravepoint's Necrosis dies, the Necrosis leaps to the nearest enemy within 8 meters with the time it had left | The wound walks through a pack | Single-target daggers in packs | PARTIAL: `OnDeath=Leap` (`BuryInStruck`, `STs.cpp:2411`) for Hungering Soul; a second OnDeath on a Strike | S | 3 | Original | - |
| DTH-DAG-H-5 | Gravepoint can be held for up to 1 second; held fully, it passes through its enemy and strikes the one behind it too, from behind | A charged double-target stab | Players who like timing | PARTIAL: `ChargeTime` (`STs.cpp:816-828`) | M | 3 | Original | - |
| DTH-DAG-H-6 | Gravepoint can be thrown at an enemy up to 10 meters away, still dealing 40% more if it faces away; the dagger stays in the wound and Gravepoint cannot be used again until it returns 4 seconds later | The stab becomes a throw from range, paid for by a wait for the dagger | Ranged and kiting dagger builds | PARTIAL: Sundering Throw is a thrown weapon that embeds and returns (`DisarmsUntilRecalled` on a Projectile, `ST.cpp:1297-1305`, `ACataclysmPlantedWeapon`); a stat throwing a Strike is new. BUILT 2026-12-12 as `strike_thrown_metres` 10, `strike_thrown_lodges_seconds` 4 and Shield Bash's tag row; a thrown contact now applies `MoreDamageFromBehind` | M | 1 | WAR-SHD-H-1 (Shield Bash becomes a throw) | - |
| DTH-DAG-H-7 | Gravepoint strikes twice, but deals 25% less damage | A double stab that lays Necrosis twice | Players who want speed over burst | EXISTS: `repeat_skill` on `skill_use`, scoped, plus a less-damage row; unlike the generic heavy repeat it needs no standing still. BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Gravepoint strikes twice at once, but deals 25% less damage". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, ruling 2); the proposal said: "Gravepoint strikes twice, the second 0.3 seconds after the first, but deals 25% less damage". | S | 2 | D4 Blood-bathed Aspect (echo) | - |

#### Death_Dagger_Special -- Wraith Knife (Special, Projectile)
What it does now: a piercing knife 12 m out and back, striking everything both ways and cutting Death resistance by 20 for 6 s.
Built: yes (`Returns`, `BeginReturn`, `Proj.cpp:1095`; `Pierce=99`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-DAG-S-1 | Wraith Knife flies back to wherever you are, following you as you move, rather than to where you threw it from | Moving while the knife is out bends its way back through new enemies | Mobile dagger players who circle a pack | NEW: `BeginReturn` (`Proj.cpp:1095-1107`) reverses the direction and flies back to `StartedAt`; steering the return at the thrower is new | M | 2 | PoE Returning Projectiles (return to you) | - |
| DTH-DAG-S-2 | Casting Wraith Knife again while it is out takes you to the knife | The knife is also a teleport | Mobile dagger players | PARTIAL when proposed: `Recall` mode (Grave Return) moves you to a marked point; marking the knife is new. BUILT 2026-12-14 as `projectile_recast_goes_to_it` 1 (the code the same day, #3363) | M | 2 | Original | - |
| DTH-DAG-S-3 | Catching Wraith Knife resets its cooldown if it struck 3 or more enemies | A packed room makes it spammable | Pack-clearing daggers | PARTIAL: the return ends at your hand; a hit count at the catch is new (`enemies_hit_at_most` is the inverse condition) | M | 2 | LE Shield Throw Focused Campaign | - |
| DTH-DAG-S-4 | Wraith Knife's cut stacks: each pass cuts Death resistance by 20 more, up to 60, for 6 seconds | Out and back stack the debuff | Death-damage builds | NEW: Shred stacking per pass was not found | S | 3 | Original | - |
| DTH-DAG-S-5 | Wraith Knife leaves a line of grave-cold along its flight for 3 seconds that Cripples 20% | The throw leaves a slowing lane | Kiting daggers | PARTIAL: `LeaveZoneAlong` (`ST.cpp:4654`) leaves ground along a line for rows stating ground | S | 3 | PoE Earthshatter enchant (ground from the skill) | - |
| DTH-DAG-S-6 | Wraith Knife circles you twice at 4 meters before it flies out | The knife guards you first, then attacks | Melee daggers | NEW: an orbit path | L | 2 | D4 Gravitational Aspect | - |
| DTH-DAG-S-7 | Wraith Knife can be held instead of thrown: for up to 2 seconds the knife stands 12 meters out from your hand and strikes everything it sweeps across as you turn, each enemy once every 0.5 seconds, costing 5 mana a second | The throw becomes a held sweeping blade | Dagger players who want a channel | NEW: a held line attached to the caster; `Type.Channel` skills exist (`Dungeon/CataclysmDungeonModifierEffects.cpp:3611`) and so does the pierce line's hit (`Proj.cpp:595-640`) | L | 3 | TLI Blizzard: Freezing Point (a skill changed to another kind) | - |

#### Death_Dagger_Movement -- Veilstep (Movement, Movement)
What it does now: blink up to 12 m; every enemy within 2 m of both ends is struck as though from behind.
Built: yes (Blink searches both points, `STs.cpp:5093-5096`; `RearHits`, `ST.cpp:3343`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-DAG-M-1 | Veilstep leaves a shadow at both ends for 4 seconds, and each shadow repeats your next attack from where it stands | Two copies of your next attack | Burst dagger builds | PARTIAL: a free repeat from another origin exists (`bFreeRepeatHasOrigin`, ruled 2026-10-14, `ST.cpp:3343`); a shadow actor that holds it is new | M | 1 | Original | Shadow Afterimage: a third repeat from the start point; three copies of one attack |
| DTH-DAG-M-2 | Within 4 seconds of Veilstep you may cast it again to return to where you left, striking from behind again at both ends | A there-and-back strike | Hit-and-run daggers | PARTIAL: `Recall` mode exists (Grave Return, `EffectDuration`) | M | 2 | LE Volatile Reversal | - |
| DTH-DAG-M-3 | Veilstep strikes every enemy along the line between where you left and where you arrive, as though from behind | The blink becomes a line attack | Pack-clearing daggers | PARTIAL: `movement_path_damage_percent` is Charge-only (`STs.cpp:4588`); a Blink reader is needed | S | 3 | Original | - |
| DTH-DAG-M-4 | Veilstep takes you behind the enemy you aim at within 12 meters, if you can see it | Exact rear positioning on a target | Gravepoint users | PARTIAL: `Requires=Target` (Pale Stride) and rear placement in the Shadow Step capstone. BUILT in Death's slice 1 (#2882, 2026-12-05), reworded to add the line of sight the path asks for, the coordinating session's judgement. `movement_targets_an_enemy_within_metres` 12, with no `Requires=Target`, which would turn the path off. It adds to the Shadow Step capstone's 15 m | S | 3 | Original | - |
| DTH-DAG-M-5 | Veilstep swaps places with the enemy you aim at within 12 meters, striking every enemy near both points from behind | Moves a dangerous enemy out of a pack | Positioning-minded players | PARTIAL: `Swap` mode exists (`Mode` dispatch, `STs.cpp:4539-4554`) | M | 3 | Original | - |
| DTH-DAG-M-6 | Veilstep steps from enemy to enemy instead: it strikes 3-4 enemies within 6 meters of each other in turn, each from behind, and leaves you behind the last | The blink becomes a chain of rear strikes through a group | Pack-clearing daggers | PARTIAL when proposed; its note said no stat changes a row's Mode, which was out of date: `shape_mode_flicker` already did (`UCataclysmShapeParamRows`). BUILT 2026-12-13 as `shape_mode_flicker` 1, `flicker_chain_reach_metres` 6 and `flicker_chain_steps` 3-4: the first enemy is the nearest within Veilstep's 12 m, or the aimed one when DTH-DAG-M-4 is also worn (ruled 2026-12-13: the two combine), each next the nearest unstruck within 6 m of the last, one step every 0.15 s, each struck from behind; the chain blocks other skills for its whole run | M | 2 | Original (Danse Macabre's Flicker, on the blink) | - |
| DTH-DAG-M-7 | Enemies Veilstep strikes where you left turn to face that spot for 2 seconds, so your hits on them from where you arrived land from behind | The departure point keeps the enemies' backs turned to you | Gravepoint users | NEW: turning an enemy to face a point; from-behind is judged by facing (`RearHits`, `ST.cpp:3343`) | M | 3 | Original | - |

#### Death_Dagger_Ultimate -- Reaping Hour (Ultimate, Strike)
What it does now: 350% to everything within 8 m, Necrosis, and 40% Weaken for 8 s.
Built: yes (Strike `Angle=360`, `Radius=8`; Effect and Ailment laid by the Strike template, keys parsed `Shape.cpp:482-490`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-DAG-U-1 | Reaping Hour can be cast on the enemy you aim at within 20 meters: the shadows strike 8 meters around it instead of around you | The ultimate becomes a ranged strike | Ranged and evasive dagger players | NEW: a point-blank Strike centred on an aimed point. BUILT 2026-12-13 as `strike_cast_on_aimed_enemy_metres` 20: the strike is centred on the enemy nearest the aimed point within 20 m of the player (ruled), striking 8 m round it with the row's Necrosis and Weaken; with no enemy within 20 m it strikes round the player (ruled) | M | 2 | PoE Ice Nova of Frostbolts (centre moved) | - |
| DTH-DAG-U-2 | Reaping Hour strikes again 1 second and 2 seconds later at every enemy still within 8 meters, each time 30% weaker than the last | One ultimate becomes three pulses | Players fighting packs that keep coming | PARTIAL: `Duration`+`Interval` repeated pulses (`STs.cpp:355-375`); differs from the generic "ultimate twice" by the decay and timing | S | 1 | D4 Blood-bathed Aspect | - |
| DTH-DAG-U-3 | Reaping Hour first drags every enemy within 12 meters to within 3 meters of you | Gathers the room before the strike | Melee pack clearers | PARTIAL: Pull on a Strike exists (Last Toll's `ForcedMovement=Pull`) | S | 2 | Original | - |
| DTH-DAG-U-4 | Each enemy Reaping Hour kills leaves its shadow where it fell for 6-8 seconds, striking the nearest enemy within 4 meters once a second for 30% weapon damage | Kills leave short-lived strikers behind | Pack-clearing daggers | NEW: a short-lived striking actor raised by a kill (machines that strike on a beat exist, `UCataclysmDeployableSkill`) | M | 2 | Original | - |
| DTH-DAG-U-5 | An enemy that dies while weakened by Reaping Hour passes its Weaken and Necrosis to every enemy within 4 meters, with the time left | The debuffs spread to reinforcements | Players fighting waves | PARTIAL: `OnDeath=SpreadDebuff` (`CataclysmCurseSpread`, Death Warrant) | M | 3 | Original | - |
| DTH-DAG-U-6 | Reaping Hour takes what it weakens: for 8 seconds you take 5% less damage for each enemy it caught, up to 40% | The ultimate's Weaken also becomes your own defence | Hardcore dagger players | PARTIAL: `AllyDamageTakenLess` is read by SelfBuff only (`STs.cpp:4141`); a count of struck enemies feeding it is new | M | 3 | Original | - |
| DTH-DAG-U-7 | Reaping Hour's shadows strike one enemy at a time, nearest first, 0.1 seconds apart, each strike dealing 10% more than the one before, up to 100% more | One burst becomes a rising cascade through the pack | Players facing large packs | NEW: sequencing the strike's targets on a timer; `Duration`+`Interval` pulses (`STs.cpp:355-375`) repeat the whole area instead | M | 3 | Original | - |

### Fist

#### Death_Fist_Support -- Hemlock (Support, SelfBuff)
What it does now: for 6 s every blow you land Poisons what it hits.
Built: yes (`EveryBlow`, `NoteBlowLanded`, `STs.cpp:2860, 3539`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-FST-P-1 | Hemlock no longer has a duration: it stays while you hold 20 or more Fervour and spends 2 Fervour each second | The support becomes a sustained stance paid in Fervour | Soul Collector fist players | NEW: a SelfBuff paid per second from the class bar. LOCKED OUT 2026-12-19 by DTH-FST-P-3 (ruled by the coordinating session): its ruled sentence sets Hemlock on an enemy "for 6 seconds", which this row's "no longer has a duration" would make false | M | 1 | TLI Blizzard: Freezing Point (changed kind) | Soul Collector Feast: 2 Fervour spent a second heals 2% health a second for as long as it runs |
| DTH-FST-P-2 | While Hemlock runs, your blows roll 100% Poison chance on every enemy within 2 meters of what they strike | Poison spreads around each blow | Fist pack clearers | NEW: the blow's ailment laid on a sphere around the struck enemy. Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | S | 2 | Original | - |
| DTH-FST-P-3 | Hemlock can be flicked onto an enemy within 8 meters instead: for 6 seconds every blow that lands on it, from you, your minions or your allies, rolls 100% Poison chance on it | The buff becomes a curse every attacker feeds | Fist players with minions or allies | PARTIAL when proposed: `EveryBlow` (`NoteBlowLanded`) laid the ailment on the wearer's own blows only; a mark read by every attacker's blow was new. BUILT 2026-12-19 as `buff_set_on_enemy_within_metres` 8 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: at the cast it is set on the living enemy nearest the aim within 8 m, and for its 6 seconds every landed blow on that enemy, the caster's, a minion's or an ally's, rolls 100% Poison chance on it, priced as that striker's own Poison (`UCataclysmAilments::SetChanceOn`); the caster's blows on other enemies lay nothing. With no enemy in reach it stays the caster's buff, as without the row | M | 2 | Original | - |
| DTH-FST-P-4 | An enemy that dies Poisoned by you while Hemlock runs passes its Poisons to the 2 nearest enemies within 5 meters | Poison carries through a pack | Poison spreaders | PARTIAL: `ailment_spread_on_death` exists, unscoped; "while this buff runs" is no condition | S | 3 | PoE Contagion (memory) | Necromancer Plague Pit: a second spread of the same ailments |
| DTH-FST-P-5 | Casting Hemlock rolls 100% Poison chance on every enemy within 5 meters of you | The support opens with an area poison | Melee fist players | NEW: a cast-time burst on a SelfBuff (no target on `skill_use` for `apply_status`). Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | S | 4 | Original | - |
| DTH-FST-P-6 | Enemies that die Poisoned by Hemlock burst, dealing 5% of their maximum health to every enemy within 3 meters | Kills turn into small explosions | Pack clearers | PARTIAL: `OnDeath=Burst` (`CataclysmWoundBurst.cpp:42`) keyed to the row's own ailment | M | 2 | Original | Soul Collector The Ferryman: a second chain-burst on the same deaths |
| DTH-FST-P-7 | While Hemlock runs, every third blow you land also throws a vial of nightshade at the nearest enemy within 8 meters | The melee buff adds ranged area Poison and Cripple | Fist players with Nightshade | PARTIAL: `UCataclysmTriggeredSkill::Trigger` casts a row free; a named row is hard-wired only (`ASC.cpp:7276`) | M | 3 | Ngamahu's Flame (trigger a skill on hit) | - |

#### Death_Fist_Heavy -- Gravetouch (Heavy, Strike)
What it does now: one enemy, opens a Bleed; if it dies while bleeding it bursts for 10% of its maximum health within 4 m.
Built: yes (`UCataclysmWoundBurst`, `CataclysmWoundBurst.cpp:42-140`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-FST-H-1 | Gravetouch's burst opens the same wound on every enemy it hits, so one burst can set off the next | One kill can chain through a pack | Fist pack clearers | PARTIAL when proposed: the burst existed and already re-checked for chained deaths. BUILT 2026-12-19 as `burst_opens_the_wound` 1 (the code 2026-12-19); its workbook row was written 2026-12-20 by `tools/apply_code_built_rows_batch11_2026_12_20.py`: the burst lays Gravetouch's own wound on each enemy it strikes, before its damage, as the caster would lay it at that moment -- the `Ailment` Gravetouch's rows name, at their magnitude and chance, in the caster's name and naming Gravetouch (ruled 2026-12-19) -- so an enemy the burst kills dies wounded and bursts in turn. Each enemy bursts at most once a chain: a creature dies once (`MarkDead`, issue #2871) | M | 1 | Original | Soul Collector The Ferryman: a second chain-burst of the same size; together they may clear a room off one kill |
| DTH-FST-H-2 | Gravetouch's wound also bursts when the enemy falls below 20% health, then closes | The burst no longer needs the kill, good on tough enemies | Elite and Boss hunters | NEW: a health-threshold trigger for the burst | M | 2 | Original | - |
| DTH-FST-H-3 | Press Gravetouch again within 2 seconds to tear the wound open: the enemy takes all its remaining Bleed at once | A two-press combo | Combo fist players | PARTIAL: `dot_remaining_target` exists; a follow-up press window is new | M | 2 | Original | Shadow Lethal Dose: a crit-scaled Bleed cashed in whole |
| DTH-FST-H-4 | Gravetouch's burst drags every enemy it hits 2 meters toward where it went off | Bursts gather the pack | Area fist players | PARTIAL: `ApplyForcedMovementTo` (`ST.cpp:4217`); the burst does not call it | S | 3 | Original | - |
| DTH-FST-H-5 | Gravetouch's Bleed always deals its doubled damage, whether the enemy moves or not, but lasts a quarter less | The Bleed is at its strongest on a Boss that stands still | Boss hunters | NEW: a per-skill exception to the Bleed rule. REWORDED 2026-12-23 by the coordinating session: it said "hurts its enemy whether it moves or not, but lasts half as long", and since issue #2929 every Bleed hurts an enemy that stands still | S | 3 | Original | - |
| DTH-FST-H-6 | Gravetouch also has 100% Necrosis chance | Blocks regeneration and leech while the wound runs | Necrosis builds | EXISTS: one stat row, the ailment's `_chance` stat with the skill's three tags, as the passive `Shadow_basic_c_b2` gives `bleed_chance` to `Slot.Movement`. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence | S | 4 | Original | - |
| DTH-FST-H-7 | Gravetouch's hand flies: it strikes the first enemy in a line up to 8 meters away and opens the same wound | The touch becomes a ranged wound | Fist players who fight at range with Nightshade | NEW: a Strike delivered as a flying hand; the Bleed laid by a hit and `UCataclysmWoundBurst` (`CataclysmWoundBurst.cpp:42`) are reused | M | 2 | WAR-SHD-H-1 (Shield Bash becomes a throw) | - |

#### Death_Fist_Special -- Nightshade (Special, Projectile)
What it does now: a vial lands at the aimed point up to 12 m and Poisons and Cripples (20%, 4 s) everything within 2 m.
Built: yes (`LandsAtAim`, `STs.cpp:1576`; blast where it stops, `Proj.cpp:1109-1160`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-FST-S-1 | Enemies Poisoned by Nightshade that die break like a vial, rolling 100% Poison chance and 100% Cripple chance on everything within 2 meters | Kills spread the vial | Poison pack clearers | PARTIAL: `OnDeath=Gore` lays an ailment from a death (`CataclysmWoundBurst.cpp:166`). Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | M | 1 | Original | Necromancer Plague Pit: a second spread of the same ailments |
| DTH-FST-S-2 | Nightshade's vial bounces on from where it breaks 2-3 times, 4 meters each toward the nearest enemy, breaking again each time | One throw breaks in several places | Ranged fist players | PARTIAL when proposed: `projectile_bounces` glances only on touching an enemy (`Proj.cpp:595-640`); a bounce from a break point was new. BUILT 2026-12-14 as `projectile_break_bounces` 2-3 and `projectile_break_bounce_metres` 4 (the code the same day, #3367) | M | 2 | LE Shield Throw (ricochet) | - |
| DTH-FST-S-3 | Nightshade leaves a 3-meter pool where it breaks for 4-6 seconds with 100% Poison chance against what stands in it | The throw leaves Poison ground | Zone-control players | PARTIAL: `zone_at_impact_seconds` (projectile end of flight, `STs.cpp:2479`) and `zone_applies_own_ailment`, scoped; not reached by the spell-only generic. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 3 | PoE Earthshatter enchant | - |
| DTH-FST-S-4 | Nightshade's cloud stays for 2 seconds and drifts after the nearest enemy, rolling 100% Poison chance once on each new enemy it touches | A moving cloud hunts stragglers | Poison players | NEW: a zone that moves toward enemies. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | M | 2 | D4 Gravitational Aspect (changed path) | - |
| DTH-FST-S-5 | A vial that breaks on an enemy already Crippled pins it in place for 1-1.5 seconds | A second vial locks a target | Crowd-control players | PARTIAL: Pin via `ApplyForcedMovementTo` (`ST.cpp:4217`); "target is Crippled" is not a condition | S | 3 | Original | - |
| DTH-FST-S-6 | Nightshade can be held: it flies farther the longer you hold it, up to 20 meters, and breaks 1 meter wider for each second held | A charged long-range throw | Ranged fist players | PARTIAL: `ChargeTime` held swing (`STs.cpp:816-828`) exists for Strike only | M | 3 | Original | - |
| DTH-FST-S-7 | Every enemy Nightshade strikes gives you 1 Fervour | The vial feeds the class bar | Soul Collector players | EXISTS: `class_resource` on `hit_dealt`, scoped. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence | S | 4 | Original | - |

#### Death_Fist_Movement -- Severing Rush (Movement, Movement)
What it does now: charge 12 m through enemies, knocking each 2 m aside and opening a Bleed (which deals double damage while the victim moves).
Built: yes (`PassesThroughEnemies`, `STs.cpp:5174`; `Knockback`, `ST.cpp:4152`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-FST-M-1 | Hold Severing Rush to rush 3 times in a row, each 6 meters toward where you aim; letting go ends it early | One press, three charges in a zig-zag | Mobile fist players | NEW when proposed: a multi-leg charge on one press; differs from generic extra charges by needing no extra cooldowns. BUILT 2026-12-14 as `movement_rushes_while_held` 3 and `movement_rush_metres` 6 (the code the same day, #3367), with the cooldown starting at the press as today. The coordinating session ruled that "before its cooldown starts" described nothing the game does, and the sentence was reworded to the one in this line, the row's own | M | 1 | LE Volatile Reversal Future Focus (a second jump) | Shadow Twin Step: charges and legs multiply |
| DTH-FST-M-2 | Severing Rush carries every enemy it passes along with it and drops them in a heap where it ends | Gathers a pack in front of you | Fist players setting up Quietus | PARTIAL: `ForcedMovement=Drag` exists. NOT BUILT: struck by the coordinating session on 2026-12-14 as the third "enemies carried with you" delivery that night, after Grave Return's carry and Soul Herd's carry, which is a repeat under the owner's direction; DTH-FST-M-1 was built in its place | S | 2 | Original | - |
| DTH-FST-M-3 | Every non-Boss enemy Severing Rush passes through chases you for 2-3 seconds, ignoring everything else, so its Bleed keeps dealing double damage | The rush turns a pack into chasers that bleed | Kiting fist players | PARTIAL: `UCataclysmTaunt::ApplyTaunt` (`CataclysmTaunt.h:61`) and a SelfBuff's `Taunts` (Warcry, `STs.cpp:4297-4315`); a Movement row has no reader | S | 2 | Original | - |
| DTH-FST-M-4 | Severing Rush leaves a 2-meter-wide trail for 4 seconds with 100% Bleed chance against every enemy that crosses it | Anything that chases you along the path bleeds | Kiting fist players | PARTIAL: `LeaveGroundAlong` with `GroundAilment` (Sundering Throw, `ST.cpp:4595, 4791`). Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 3 | Original | - |
| DTH-FST-M-5 | Severing Rush's Bleeds hurt twice as much while the bleeding enemy moves toward you | The "whatever chases you pays" idea, doubled | Kiting players | NEW: a Bleed scaled by the victim's direction. NOTE 2026-12-23: a Bleed already deals double while its enemy moves (issue #2929), so toward you it would deal four times what it deals to an enemy that stands still | S | 3 | Original | - |
| DTH-FST-M-6 | Every Bleed Severing Rush opens is a grave wound: an enemy that dies while it bleeds bursts for 5% of its maximum health within 4 meters | The rush seeds chain bursts | Fist pack clearers | PARTIAL: `OnDeath=Burst` (`CataclysmWoundBurst.cpp:42`) on a Movement row | S | 2 | Original | Soul Collector The Ferryman: a second death burst on the same kills |
| DTH-FST-M-7 | Every enemy Severing Rush passes through gives you 1 Fervour | The escape builds Fervour | Soul Collector players | EXISTS: `class_resource` on `hit_dealt`, scoped. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence | S | 4 | Original | - |

#### Death_Fist_Ultimate -- Quietus (Ultimate, Strike)
What it does now: 400% to one enemy; every Poison, Bleed and Necrosis you laid within 10 m deals all its remaining damage and ends.
Built: yes (cash-in, `ST.cpp:4092-4117`, `CashInRadius`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-FST-U-1 | Quietus's strike also deals the enemy you strike 30%-50% of everything its cash-in dealt; that added damage cannot be a critical strike | All nearby ailments focus onto one target | Boss-killing damage-over-time builds | PARTIAL when proposed. BUILT 2026-12-21 as `cash_in_dealt_to_struck_percent` 30-50 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch13_2026_12_21.py`. The sum is what the ailments cashed in took from every enemy within 10 metres, the struck one among them, energy shield included. It lands as one more hit on the enemy struck, if that enemy still lives and the strike was not evaded, meets that enemy's armour and resistances, and leeches nothing (2026-12-21) | S | 1 | Original | Shadow Lethal Dose: crit-scaled ailments feed a single-target blow |
| DTH-FST-U-2 | Quietus cashes in the ailments without ending them, but its cooldown is 6 seconds longer | Ailments pay out and keep running | Damage-over-time stackers | PARTIAL: the cash-in ends them (`ST.cpp:4092-4117`); a flag to keep them | S | 1 | LE Rygar's Fury (trade-off node) | - |
| DTH-FST-U-3 | Every enemy the cash-in kills passes its unspent ailments to the nearest enemy within 6 meters | Kills keep the ailments in play | Pack damage-over-time builds | PARTIAL: `ailment_spread_on_death` exists, unscoped | M | 2 | Original | Necromancer Plague Pit: passes the same ailments again from remains |
| DTH-FST-U-4 | Quietus's cash-in drags every afflicted enemy within 10 meters 4 meters toward the one you strike | Groups the pack for the next round | Melee fist players | PARTIAL: Pull via `ApplyForcedMovementTo` (`ST.cpp:4217`) | S | 3 | Original | - |
| DTH-FST-U-5 | Quietus has 100% Poison, Bleed and Necrosis chance | The ultimate also opens a fight on a fresh target | Players opening on Bosses | EXISTS: one stat row, the ailment's `_chance` stat with the skill's three tags, as the passive `Shadow_basic_c_b2` gives `bleed_chance` to `Slot.Movement`. BUILT in batch 2 of skill enchantments (#2882, 2026-12-09) with this sentence | S | 3 | Original | - |
| DTH-FST-U-6 | Quietus can be cast on an enemy up to 12 meters away: you step to it through the shadows first | A gap-closing ultimate | Fist players at range | PARTIAL: `Requires=Target` charge (Pale Stride) is a Movement; a Strike that closes first is new | M | 3 | Original | - |
| DTH-FST-U-7 | Each enemy whose ailments Quietus cashes in gives you 2 Fervour | A big cash-in fills the bar | Soul Collector fist players | PARTIAL: the cash-in loop counts enemies; `KillFervour` pays only for kills | S | 3 | Original | Soul Collector Tolling Count: a sudden jump may cross several thresholds at once |

### Greataxe

#### Death_Greataxe_Support -- Death Rattle (Support, Debuff)
What it does now: up to 8 enemies within 5 m of a point are Crippled 20% for 8 s; any that dies rises as a taunting husk for 8 s.
Built: yes (`OnDeath=Rise`, `UCataclysmRisingCurse`, `CataclysmRisingCurse.cpp:15-72`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-GAX-P-1 | Rattled enemies rise as a Bone Reaper instead of husks, but only one may stand at a time and it lasts 12 seconds | One big temporary minion instead of many | Minion players who want the Reaper early | PARTIAL: `RisesAs` is a row key read by `FindTheRowThatRaises` (`CataclysmRisingCurse.cpp:60`); no stat changes it | S | 1 | LE Spine of Malatros (replace the summoned thing) | - |
| DTH-GAX-P-2 | A rattled enemy that dies passes the rattle to the nearest unrattled enemy within 6 meters, for the time it had left | The curse walks through a pack, raising a husk at each step | Necromancer pack builds | PARTIAL: `OnDeath=SpreadDebuff` (Death Warrant) and `OnDeath=Rise` exist; a row states only one OnDeath | M | 2 | Original | Necromancer Strength in Numbers: the army grows itself, capped at 20 |
| DTH-GAX-P-3 | For 8 seconds every enemy that comes within 5 meters of you is rattled | The curse becomes a moving aura | Melee greataxe players | PARTIAL: an Aura shape exists; changing a Debuff row's shape is new | M | 2 | TLI Blizzard: Freezing Point (changed kind) | - |
| DTH-GAX-P-4 | Death Rattle drags every enemy it rattles 2 meters toward the point you cast it on | Groups the rattled enemies | Area greataxe players | PARTIAL: `ForcedMovement=Pull` pulls toward the caster; a pull toward a point is new. BUILT in Death's slice 2 (#2882, 2026-12-05): `pull_toward_aim_metres` 2, scoped to Death Rattle, toward the point it is cast on, the aim clamped to its 12 m (`PullTowardAimPoint`) | S | 3 | Original | - |
| DTH-GAX-P-5 | Death Rattle's husks explode when they fall, dealing 10% of their maximum health to every enemy within 3 meters | Husks become bombs | Detonation Necromancers | PARTIAL: `minion_death_blast_*` exists but is commander-wide, untagged (`CataclysmMinion.cpp:2986`) | S | 3 | Original | Necromancer Mass Grave / Last Breath: each burst may set off neighbours and pay Fervour |
| DTH-GAX-P-6 | Death Rattle has a 25%-40% chance to cast a second time at the same point 1 second later | Up to 16 rattled enemies | Pack-curse players | EXISTS: `repeat_skill` on `skill_use`, scoped (Debuff shape is allowed by `RepeatsFromARow`). NOT BUILT: a name-swapped copy of Gravepoint's repeat (DTH-DAG-H-7); the owner's 2026-12-03 direction against repeats | S | 3 | PoE Spell Echo | - |
| DTH-GAX-P-7 | A rattled enemy that dies gives you 3 Fervour instead of rising as a husk | The curse turns into a Fervour engine | Non-minion Soul Collector players | PARTIAL: `KillFervour` and `OnDeath=Rise` are row keys; switching needs a stat | S | 4 | Original | - |

#### Death_Greataxe_Heavy -- Grim Swath (Heavy, Strike)
What it does now: a 160 degree, 4 m swing for 244%, 1% more per 2 Fervour held up to 427%; each kill gives 2 Fervour.
Built: yes (`ScalingSource=Fervour` in `ScalingUnits`, `ST.cpp:2829`; `KillFervour`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-GAX-H-1 | Grim Swath spends 5 Fervour each swing, gains 1% more damage for every Fervour you hold, and reaches 500% at most | The swing turns from builder into spender | Soul Collector greataxe players | PARTIAL: `MoreDamagePer`, `MaxDamagePercent` keys (`ST.cpp:2829`); no stat changes them, and a per-swing cost is new | S | 1 | PoE Cleave of Rage (scales with a resource) | Soul Collector Heavy Urn: a second per-Fervour more multiplier on the same bar |
| DTH-GAX-H-2 | When you hold 40 or more Fervour, Grim Swath spends 20 of it to swing a full circle 6 meters wide | A big spin when the bar is high | Fervour spenders | PARTIAL: `melee_arc_full_circle` stat exists; spending Fervour to unlock it is new | M | 2 | Original | Soul Collector Soul Furnace / Turn of the Wheel: each 20 spent releases a blast and cuts cooldowns |
| DTH-GAX-H-3 | Grim Swath sends a wave of grave-cold on through its arc, striking everything up to 10 meters away for 50% of the swing's damage | The melee swing reaches past its 4 m | Melee players who want reach | NEW when proposed: an arc-shaped wave beyond the strike. BUILT 2026-12-16 as `strike_wave_metres` 10 and `strike_wave_damage_percent` 50 (the code 2026-12-14, #3374). The wave sets out from the swing's own reach and goes 6 metres in 0.3 seconds, strikes each enemy in the swing's arc once and not those the swing struck, for its share of what the swing struck an enemy for, Fervour's scaling included; a kill pays the row's 2 Fervour (judgements accepted 2026-12-14; see `docs/DECISIONS.md`) | M | 2 | Original | - |
| DTH-GAX-H-4 | Grim Swath can be held for up to 1.5 seconds; each half second held widens it by 40 degrees and adds 1 meter | A charged sweep | Timing players | PARTIAL: `ChargeTime` (`STs.cpp:816-828`) | M | 3 | Original | - |
| DTH-GAX-H-5 | Every enemy Grim Swath strikes owes you its Fervour: if it dies to anything in the next 4 seconds, your minions, your damage over time or an ally, you gain the 2 Fervour | The swing's Fervour no longer needs the axe to land the kill | Minion and damage-over-time greataxe hybrids | PARTIAL: a buried weapon already pays its `KillFervour` when its host dies (`CataclysmBuriedWeapon.cpp:222-229`); a 4-second mark laid by a Strike is new | M | 3 | Original | - |
| DTH-GAX-H-6 | Each Grim Swath carries you 2 meters forward as you swing, so swing after swing mows a path through a pack | The swing becomes an advance | Melee greataxe players clearing corridors | NEW: a Strike that moves its caster (moving is the Movement shape's, e.g. Charge mode) | M | 3 | Original | - |
| DTH-GAX-H-7 | Grim Swath swings a second time, back the other way, 0.4 seconds later, but both swings deal 25% less damage | Two swings and two chances to kill for Fervour | Fervour builders | EXISTS: `repeat_skill` on `skill_use`, scoped, plus a less-damage row. NOT BUILT: a name-swapped copy of Gravepoint's repeat (DTH-DAG-H-7); the owner's 2026-12-03 direction against repeats | S | 2 | D4 Blood-bathed Aspect (echo) | - |
| DTH-GAX-H-8 | Grim Swath leaves grave-cold ground 3 meters across around you for 3-5 seconds | A damage zone after each swing | Stand-and-fight players | EXISTS: `zone_at_impact_seconds` (Strike call site `STs.cpp:295`), scoped. BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Grim Swath leaves grave-cold ground 3 meters across around you for 3-5 seconds". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, ruling 6); the proposal said: "Grim Swath leaves grave-cold where it strikes for 3-5 seconds". | S | 4 | PoE Earthshatter enchant | - |

#### Death_Greataxe_Special -- Shallow Graves (Special, Summon)
What it does now: four husks rise at a point up to 10 m away for 8 s; non-Boss enemies within 4 m of a husk attack it; 3 Fervour reserved each.
Built: yes (Summon with `Minions=Husk:4`, `Taunts=1`; taunt cast by the DS1 slice, `CataclysmNecromancerArmy.cpp:641`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-GAX-S-1 | Husks raised by Shallow Graves on remains last until they are destroyed | Remains make the husks permanent | Necromancer remains builds | PARTIAL: `Permanent` key (`STs.cpp:6394`) and Bone Fuse remains exist; tying one to the other is new | M | 1 | Original | Necromancer Lone Revenant / Bone Lord read permanent minions: whether these husks count needs a ruling |
| DTH-GAX-S-2 | Shallow Graves' husks burst when their time ends, each dealing 150% weapon damage within 3 meters | The taunt ends in an explosion | Detonation Necromancers | PARTIAL: `CollapseBursts` (`STs.cpp:7181`, Grave Mouth) | S | 2 | Original | Necromancer Mass Grave / Last Breath: if counted as detonations, they chain and pay Fervour |
| DTH-GAX-S-3 | Shallow Graves' husks rise at the feet of the 4 enemies nearest the point, holding each in place for 1 second | Husks grab enemies as they rise | Crowd-control players | NEW when proposed: summon placement on enemies plus a pin. BUILT 2026-12-19 as `summon_rises_at_enemies_pin_seconds` 1 (the code 2026-12-18); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: each husk rises at the next of the enemies within 6 m of the point (a judgement), nearest first, and pins it for 1 s through the shared pin, unless it is immune to a pin or resists all crowd control; husks with no enemy left rise at the point | M | 2 | Original | - |
| DTH-GAX-S-4 | Each enemy a Shallow Graves husk kills rises as another husk for 4 seconds, if your Fervour has room | The husks grow their own numbers | Swarm Necromancers | PARTIAL: kill-rises code exists for permanent minions (`CataclysmNecromancerArmy.cpp:762`, Harvest of the Host) | S | 2 | Original | Necromancer Harvest of the Host: the same on permanent minions; the whole army then does it |
| DTH-GAX-S-5 | Shallow Graves raises 6-8 husks, each lasting 4 seconds | A wider, shorter taunt wall | Players covering a wide pack | PARTIAL: `Count` and `Minions=Husk:4` are row keys; no stat changes them | S | 3 | Original | - |
| DTH-GAX-S-6 | When a Shallow Graves husk falls, it pins the enemy that killed it in place for 2 seconds | Losing a husk still holds an enemy | Defensive summoners | PARTIAL: minion death hooks exist (`ACataclysmMinion::DeathBlast`, `CataclysmMinion.cpp:2981`); Pin via `ApplyForcedMovementTo` | M | 3 | Original | - |
| DTH-GAX-S-7 | Shallow Graves opens a 4-meter pit where the husks rise, for 4 seconds: enemies in it cannot charge or leap | Husks hold the enemies in a pit | Zone-control players | PARTIAL: `Terrain=Pit` (`CataclysmTerrain.cpp:407`; no charge out of it, `CataclysmEnemyCharacter.cpp:1554`) | S | 3 | Original | - |

#### Death_Greataxe_Movement -- Open Grave (Movement, Movement)
What it does now: leap up to 9 m; a 5 m pit for 6 s knocks down for 1 s and stops charges and leaps out; your minions inside explode.
Built: yes (Pit knockdown `CataclysmTerrain.cpp:407-418`; no charge out of a pit `CataclysmEnemyCharacter.cpp:1554`; `Detonates`, `STs.cpp:5280`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-GAX-M-1 | When Open Grave's pit closes, every enemy still inside takes 150%-250% weapon damage and is knocked down for 1 second | The pit ends with a slam | Area greataxe players | NEW: an end-of-life hook on terrain | S | 2 | D4 Aspect of Frozen Orbit (end-of-life burst) | - |
| DTH-GAX-M-2 | Open Grave's pit drags every enemy within 8 meters 1 meter toward its middle each second | The pit draws enemies in | Pack-gathering players | PARTIAL: the terrain step acts per kind (`CataclysmTerrain.cpp:407`); Pull via `ApplyForcedMovementTo` | S | 2 | Original | - |
| DTH-GAX-M-3 | Every minion of yours that explodes in Open Grave climbs back out as a husk after 1 second | Detonation without losing the minion | Detonation Necromancers | PARTIAL: `Detonates` (`ST.cpp:2191-2310`) and husk raising exist; the Living Bombs capstone raises husks at 50% | S | 1 | Original | Necromancer Last Breath / Living Bombs: detonate, rise, detonate again, each paying Fervour |
| DTH-GAX-M-4 | Open Grave opens a pit where you leave as well as where you land | Two pits per leap | Zone-control players | PARTIAL: `LeaveTerrainAlong` (`ST.cpp:4526-4592`) takes two points | S | 3 | Original | - |
| DTH-GAX-M-5 | Within 6 seconds you may cast Open Grave again to leap back to where you started, leaving the pit behind | In and out with the pit left as a trap | Hit-and-run greataxe players | PARTIAL when proposed: `Recall` mode exists (Grave Return). BUILT 2026-12-14 as `movement_returns_within_seconds` 6 (the code the same day, #3367) | M | 3 | LE Volatile Reversal | - |
| DTH-GAX-M-6 | Open Grave's landing always Silences every enemy it strikes for 1 second | Enemies in the grave cannot cast | Players fighting casters | EXISTS: `apply_status` (Silence) on `hit_dealt`, scoped. BUILT in batch 3 of skill enchantments (#2882, 2026-12-09), reworded to what the row does: "Open Grave's landing always Silences every enemy it strikes for 1 second". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 3 of skill enchantments, the refused sentences the coordinating session accepted); the proposal said: "Every enemy Open Grave's landing strikes is Silenced for 2 seconds". | S | 3 | Original | - |
| DTH-GAX-M-7 | Open Grave's pit has 100% Necrosis chance each second against every enemy in it | The pit becomes a damage-over-time zone | Necrosis builds | PARTIAL: `GroundAilment` (`ST.cpp:4791`) is read for Ground, not Terrain. Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 4 | Original | - |

#### Death_Greataxe_Ultimate -- Exhume (Ultimate, Summon)
What it does now: 400% to one enemy within 4 m and a permanent Bone Reaper rises at its feet; reserves 15 Fervour.
Built: yes (permanent raise `STs.cpp:6394-6437`; the hewn enemy `STs.cpp:7055`)

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-GAX-U-1 | Your Bone Reaper stands where you stood 2 seconds ago and uses each heavy attack you use, at 50% of its damage | The Reaper becomes a shadow that copies you | Greataxe minion hybrids | PARTIAL: The Horde Ascendant capstone makes minions cast your skill at 10%; a per-minion copy at another share is new | M | 1 | Original | Necromancer The Horde Ascendant: the Reaper would cast each heavy twice |
| DTH-GAX-U-2 | Your Bone Reaper's swings open a 3-meter pit where they land, for 3 seconds | The Reaper controls the ground | Zone-control summoners | NEW: a minion attack that leaves terrain. NOT BUILT: set aside by the coordinating session on 2026-12-19 as a repeat of Open Grave's own pit on the same weapon (`docs/DECISIONS.md`, 2026-12-19, Death's fourth delivery batch) | M | 2 | Original | - |
| DTH-GAX-U-3 | Exhume raises 2 Bone Reapers for the Fervour of one, each with 40% less health and damage | Two slow heavy hitters | Summoners | PARTIAL when proposed. BUILT 2026-12-21 as `summon_health_and_damage` 40 less and `summon_reserve_shared_with` 1, so the two reserve exactly what one does, with `shape_count` 1 for the second Reaper (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. The sentence read "Exhume raises 2 Bone Reapers, each with 40% less health and damage" when proposed; "for the Fervour of one" was added because each Reaper reserves 15 Fervour of its own and the sentence did not say so. The blow is struck once, and each Reaper keeps the share of the reserve it rose with when Exhume gains a level (2026-12-21) | S | 2 | Original | Necromancer Bone Lord: +2 more per raise makes 4 Reapers; Lone Revenant's 300% reserve would price them out |
| DTH-GAX-U-4 | Casting Exhume while your Bone Reaper stands sends the Reaper to the enemy you hew, where it strikes at once | The ultimate also directs the Reaper | Commanding summoners | PARTIAL: `CommandStrike` (`ST.cpp:2312`, Gravebell) | S | 3 | Original | - |
| DTH-GAX-U-5 | Your Bone Reaper kills any non-Boss enemy it leaves below 20% health, and each such kill gives you 3 Fervour | The Reaper culls | Fervour summoners | NEW: an execute on a minion's attack (`KillsBelowPercent` is a skill key, `ST.cpp:4082`) | M | 2 | Original | - |
| DTH-GAX-U-6 | When your Bone Reaper is destroyed, its grave raises 4 husks for 8 seconds | Losing the Reaper leaves a rearguard | Defensive summoners | PARTIAL: `minion_death_summons_tyrants_minion_seconds` raises a minion on a minion's death; the husk raise exists | M | 3 | Original | Necromancer Second Death: the Reaper is not raised from the dead, so it also rises as a husk |
| DTH-GAX-U-7 | Exhume drags every enemy within 8 meters to the hewn enemy and knocks them down for 1 second as the Reaper rises | The Reaper rises into a gathered, floored pack | Melee summoners | PARTIAL: Pull and Knockdown (`ApplyForcedMovementTo`, `ST.cpp:4217`); the hew does not call it | S | 3 | Original | - |

---

**Notes on status, checked in the code**

Drafted 2026-12-03 against origin/development f0bc369d3, read-only. Paths are relative to the repository root; `ST.cpp` = `game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp`, `STs.cpp` = `.../CataclysmSkillTemplates.cpp`, `Shape.cpp` = `.../CataclysmSkillShape.cpp`.

Notes that apply to the whole batch, checked for this file:
- Every ShapeParams key used by the 30 rows below is parsed in `Shape.cpp` (e.g. `AllyIncreasedDamage` 693, `CommandStrike` 919, `MeleeReachMetres` 652, `HitFervour` 852, `KillFervour` 833, `CollapseBursts` 978, `MinionsLayEffect` 973, `HoldsFervour` 837, `SpendsAllFervour` 843, `DurationPer` 623, `RisesAs` 823, `RearHits` 1443, `Untargetable` 992, `PassesThroughEnemies` 996, `Taunts` 954, `Permanent` 969) and read in C++ (read sites cited per skill).
- An impact zone (`zone_at_impact_seconds`) on a **Strike** is left at the caster's feet (`CastOrigin()`, `STs.cpp:295`; `Self->GetActorLocation()` 904, 942), on a **Projectile** where its flight ends, including a Speed=0 placed one (`LandThenFinish` -> `LeaveGroundForFlight`, `STs.cpp:2661-2664`, 2479), on a **Leap/Charge** where it arrives (`STs.cpp:5335`, 5905), and on a **Debuff** at each target (`STs.cpp:8221`). Not on a rack's throws (nothing hooked to their finish, `STs.cpp:2230`). `zone_slow_percent` is asked with the skill's tags (`ST.cpp:4844`), so it scopes to one skill.
- Minion stats (`minion_damage`, `minion_duration`, ...) are asked with the MINION's type tags (`CataclysmMinion.cpp:2031, 2260`), and Shade, Wisp, SkeletalMage, BarrowGuard share `Type.Minion, Type.Summon, Minion.Creature, Minion.Spell|Melee` (`game/Data/MinionTypes.csv`). So no minion stat can be scoped to one summon skill today; summon-skill proposals below are PARTIAL or NEW.
- `OnDeath=Rise` and `OnDeath=SpreadDebuff` are acted on in the base template's effect-laying function, and only when that use laid an `Effect` (`ST.cpp:2156, 2179`, `Applied > 0`). A skill that lays only an `Ailment` would need that condition widened as well as the key reached.
- `repeat_skill` refuses Movement, Aura, Summon/Deployable, channelled, `ChargeTime`, `Requires` rows (`WildMagicLeavesOut`, `Dungeon/CataclysmDungeonModifierEffects.cpp:3590-3610`); `projectile_count` skips racks and Speed=0 shots (`STs.cpp:1478-1487`); `projectile_bounces` never reaches a piercing shot (`Proj.cpp:595`) but does reach a rack's throws (`STs.cpp:2228`).
- Generic enchantments that already reach skills here, and which I therefore did not re-propose: `projectile_count` +1-4 (Soul Lance, Marrow Lance, Hungering Soul, Gallows Chain), ricochet 1-4 (Hungering Soul, Gallows Chain, Restless Spirits), heavy 180 degree arc, heavy/ultimate "applies twice", slot trap/gadget conversions, movement explosion/zone at both ends, movement path damage, movement pull on arrival, "Enemies killed by necrosis rise as temporary minions".

### Greatsword

#### Death_Greatsword_Support -- Grave Muster (Support, Aura)
What it does now: for 8 s, enemies within 8 m are Crippled 20% and your minions and allies within it deal 25% increased damage.
Built: yes (`AllyIncreasedDamage` read `STs.cpp:7678`; aura pulses its Effect each Interval).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-GS-P-1 | Your Grave Muster spreads 4 meters around each of your minions instead of around you, at half its strength | The aura moves out with the army; coverage grows with minion count | Wide-army Necromancer | NEW. NOT BUILT, and not to be made as its own delivery: a Death repeat of Pall of Ending's DTH-ALL-A-4 (built 2026-12-19), locked out by the coordinating session 2026-12-19 for the reason the proposal gave: both move a Death aura off its caster onto the caster's minions, so a Death build would meet the same effect twice | M | 2 | Original | Necromancer: Gathering Dark (2% area per minion) grows every copy, so coverage rises faster than linearly |
| DTH-GS-P-2 | Timed minions you raise while your Grave Muster lasts reserve no Fervour, and every one of them crumbles when it ends | For 8 seconds you field more minions than your Fervour holds | Husk and shade swarm Necromancers | PARTIAL: each summon's reserve is `FervourReserveOfOne` (`STs.cpp:6377`); a reserve of nought while an aura runs, and the cull at `UCataclysmAuraSkill::EndAbility` (`STs.cpp:8036`), are new | M | 2 | Original | Necromancer: Strength in Numbers -- the borrowed minions reach its cap of 20 easily; Last Breath -- crumbling is not a detonation and must refund nothing |
| DTH-GS-P-3 | When your Grave Muster ends, every minion of yours holding its damage increase explodes | Turns the buff into a timed detonation | Detonation builds | PARTIAL | S | 2 | Original | Necromancer: Mass Grave and Last Breath -- a packed army chain-detonates and refunds twice its reserve |
| DTH-GS-P-4 | Your minions holding Grave Muster's damage increase turn every enemy within 3 meters of them on themselves; Bosses are not fooled | Every minion inside becomes a decoy | Minion-tank players | PARTIAL | S | 3 | Original | - |
| DTH-GS-P-5 | Each enemy that dies within your Grave Muster widens it by 1 meter, up to 14 meters, until it ends | Kills push the muster outward over its 8 seconds | Necromancers who fight inside the aura | PARTIAL: the aura's radius is `ScaledRadiusCm` (`ST.cpp:4417-4466`), grown only by `area_of_effect`; counting deaths inside a running aura (`Pulse`, `STs.cpp:7431`) is new. LOCKED OUT 2026-12-19 by DTH-GS-P-6 (ruled by the coordinating session): a one-time call has no running aura to widen | S | 3 | PoE Cleave of Rage (area grows with what the skill earns) | Necromancer: Gathering Dark -- 2% area per minion multiplies the grown radius |
| DTH-GS-P-6 | Your Grave Muster becomes one call: it Cripples every enemy within 8 meters by 40% for 4 seconds at once, and each minion within it carries the 25% increased damage for 8 seconds wherever it goes | A standing aura becomes one cast whose buff travels with the army | Necromancers whose minions run ahead of them | PARTIAL: the aura lays its Effect each `Interval` (`Pulse`, `STs.cpp:7431`; timer 7343); one pulse is the row's own keys, and a buff kept on a minion after it leaves (`AllyIncreasedDamage`, `STs.cpp:7678`) is new. BUILT 2026-12-19 as `aura_becomes_one_call` 1 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: the use ends at once, with its cost and cooldown unchanged; every living enemy within 8 m is Crippled 40% for 4 seconds, and every minion of the caster's within 8 m is given the 25% increased damage for 8 seconds, kept wherever it goes; allies that are not minions get none of it | M | 3 | TLI Blizzard: Freezing Point (the cast type changes) | - |
| DTH-GS-P-7 | Your Grave Muster does not end while 3 or more of your minions stand within it; instead it drains 2 Fervour a second | The timed buff becomes a held stance paid in Fervour | Permanent-army players | NEW. LOCKED OUT 2026-12-19 by DTH-GS-P-6 (ruled by the coordinating session): a one-time call has no standing aura to hold | M | 1 | LE Shield Barrage (removes the timer, adds a cost) | Soul Collector: Death Made Flesh / Heavy Urn -- a constant drain fights both; check it is not free under Reaper's Due |

Status notes: P-2 `OnDeath=Rise; RisesAs=Husk` (`ST.cpp:2179`), needs an aura read site. P-3 `UCataclysmSkillTemplate::DetonatesOwnMinions` (`ST.cpp:2191`) needs an end-of-aura call. P-4 `Taunts` on Summon minions (`CataclysmNecromancerArmy.cpp:641`). P-5 `ForcedMovement=Pull` (`ApplyForcedMovementTo`, `ST.cpp:4217`). P-6 `Ailment` on an Aura (Grave Shroud does this).

#### Death_Greatsword_Heavy -- Gravebell (Heavy, Strike)
What it does now: a 140 degree, 4.5 m swing gives Necrosis; minions in the arc explode; other commanded creatures strike the first enemy hit.
Built: yes (`bDetonates` `ST.cpp:2195`; `bCommandStrike` `STs.cpp:603, 2652`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-GS-H-1 | Every minion your Gravebell detonates tolls the bell again from where it stood: a 3 meter ring at 50% less damage, with 100% Necrosis chance | Each detonation becomes a second Gravebell at the minion | Detonation Necromancer | NEW: Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 1 | LE Eruption (another skill at each impact) | Necromancer: Lit Fuse + Mass Grave -- each chained detonation would toll again; cap the tolls per swing |
| DTH-GS-H-2 | Your Gravebell is thrown: the greatsword spins 10 meters out and back, striking everything it passes with 100% Necrosis chance and detonating every minion of yours on its path, and creatures you command strike the first enemy it hits | A melee swing becomes a returning throw that detonates minions along a line | Necromancers who want the bell's detonations at reach | NEW when proposed: a Strike becoming a projectile; the flight parts exist on Projectile rows (`Returns`, `BeginReturn` `Proj.cpp:1095`; `DetonateOwnMinionsAlong` `STs.cpp:1959`; `CommandStrike` `STs.cpp:2652`). Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). BUILT 2026-12-16 as `strike_thrown_returns` 1, with `strike_thrown_metres` 10 (the code 2026-12-14, #3374). The thrown greatsword passes through every enemy and is struck again on the way back; Gravebell's own `Ailment=Necrosis` lays Necrosis on every enemy it lands on; the caster's minions on its path explode when it is back, and the command strike is ordered then onto the first enemy it landed on going out (ruled 2026-12-14; see `docs/DECISIONS.md`) | M | 1 | WAR-SHD-H-1 (Shield Bash becomes a throw); LE Shield Throw | Necromancer: Mass Grave -- each detonation on the path chains to the minions beside it |
| DTH-GS-H-3 | Creatures you command answer your Gravebell by striking every enemy the arc hit, not only the first | Minion focus becomes a spread of strikes | Command builds | PARTIAL | S | 2 | Original | - |
| DTH-GS-H-4 | Your Gravebell drags every enemy within 8 meters 3 meters toward you before the arc lands | The swing gathers before it hits | Melee clearers | PARTIAL | S | 3 | Original | - |
| DTH-GS-H-5 | Your Gravebell's toll carries: every enemy within 12 meters that already has Necrosis takes 30% of the swing's damage, wherever it stands | The swing reaches every Necrosis-marked enemy in earshot, not only the arc | Necrosis stackers who mark packs with other skills first | PARTIAL: Quietus finds every enemy carrying your ailments within `CashInRadius` (`ST.cpp:4092-4117`, `STs.cpp:574`); dealing a share of the swing to them is new | S | 3 | Quietus in this game (`CashInRadius`) | Necromancer: Grave Cold -- minions give Necrosis on every hit, so nearly every enemy hears the toll |
| DTH-GS-H-6 | Your Gravebell leaves a patch of grave-cold 3 meters across at your feet for 3-5 seconds | Leaves a standing zone where you swung | Stand-and-fight builds | EXISTS: zone_at_impact_seconds. BUILT in Death's slice 1 (#2882, 2026-12-05), reworded to say what the zone is, the coordinating session's judgement: a row's zone is 1.5 m in radius (`RowZoneRadiusCm`), deals 10% of the skill's hit a sweep with the skill's damage type, and lays no ailment | S | 4 | PoE Earthshatter (ground effect) | - |

Status notes: H-1 `UCataclysmDetonation` and the Strike's swing exist; a strike centred on a detonated minion does not. H-3 `OrderEveryCommandedStrikeOn` (`ST.cpp:2312`) takes one target today. H-4 `ForcedMovement=Pull`.

#### Death_Greatsword_Special -- Wailing Host (Special, Summon)
What it does now: five shades rise at a point up to 10 m away, fly at the nearest enemies for 6 s and are mostly ignored.
Built: yes (Summon shape, `Minions=Shade:5`; Shade's `ThreatPercent` is 0 in MinionTypes.csv, which is "pay them little attention").

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-GS-S-1 | Your Wailing Host rises around you, and the shades circle you 3 meters out for 6 seconds, striking everything they pass | Shades orbit you instead of chasing | Melee Necromancer | NEW. LOCKED OUT 2026-12-19 by DTH-GS-S-5 (ruled by the coordinating session): both set how the shades move, a circle round you or passes through enemies | L | 1 | D4 Gravitational Aspect (orbit) | - |
| DTH-GS-S-2 | Each shade of your Wailing Host bursts when it expires, for 300% of its own damage | Shades end in a burst | Burst Necromancer | PARTIAL | S | 3 | Original | - |
| DTH-GS-S-3 | Each enemy a shade of your Wailing Host kills lets loose a new shade, up to 10 at once | Kills extend the host | Swarm builds | PARTIAL | M | 2 | TLI Web of Lightning (more per event) | Necromancer: Strength in Numbers -- more bodies feed its per-minion bonus; capped at 20 |
| DTH-GS-S-4 | Each shade of your Wailing Host wails as it first strikes: every enemy within 4 meters of it flees from it for 1.5 seconds; Bosses do not | The host scatters a pack instead of fighting it | Necromancers who need room more than damage | PARTIAL: a fear status exists (`UCataclysmFear::ApplyFear`, `CataclysmFear.h:71`; a named effect "Fear", `CataclysmSkillEffects.h:2869`); laying it from a minion's first strike is new | S | 3 | Original | - |
| DTH-GS-S-5 | Shades of your Wailing Host pass through enemies, striking each one they pass, instead of stopping at one | Shades become a line attack | Pack clearers | NEW when proposed. BUILT 2026-12-19 as `summon_passes_through_enemies` 1 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: each shade, for as long as it lasts, runs through the nearest living enemy to 2 m past its centre and on to the enemy then nearest (ruled 2026-12-19), at twice its walk speed (accepted 2026-12-19), through the same minion charge as Barrow Guard's (`ACataclysmMinion::BeginMinionCharge`). Each enemy its body passes through takes its ordinary blow once a pass; an enemy met again on a later pass is struck again (ruled 2026-12-19: a lasting minion). Its brain's own attacks are refused while it makes passes | M | 3 | PoE Pierce (pattern) | - |
| DTH-GS-S-6 | Hitting an enemy that a shade of your Wailing Host is fighting spends the shade: it strikes with you for 200% of its damage and is gone | Shades become charges you cash in with your own blows | Melee Necromancers who fight beside their shades | NEW: nothing reads the player's hit against a minion's target; shades draw no attention (`bDrawsNoAttention`, `CataclysmMinion.cpp:1912`) and spending one on a hit is new. LOCKED OUT 2026-12-19 by DTH-GS-S-5 (ruled by the coordinating session): a shade making passes fights no single enemy, so there is no enemy "a shade is fighting" for your hit to find | M | 2 | Original | Necromancer: Last Breath -- if a spent shade counts as detonated, each refunds twice its reserve |
| DTH-GS-S-7 | Your Wailing Host is cast on an enemy up to 10 meters away: the five shades tear out of it, each striking it for 50% weapon damage, then hurl themselves at the enemies nearest it | The host opens with five hits on one target before it spreads | Necromancers who want burst on an Elite | PARTIAL: a summon that strikes as it rises exists (`StrikeAsItRises`, `STs.cpp:6419-6424`, Barrow Guard and Exhume); one blow per minion raised, on one enemy, is new | M | 3 | Original | - |

Status notes: S-2 `CollapseBursts` (`STs.cpp:7181`, Grave Mouth). S-3 `minion_kill_spawns_minion` exists but cannot be scoped to this skill (minion tags), or `RisesAs=Shade`. S-4 `MinionsLayEffect` (`STs.cpp:6413`). S-6 `Taunts`. S-7 `Count` plus a size/strength multiplier per skill (none today).

#### Death_Greatsword_Movement -- Barrow Leap (Movement, Leap)
What it does now: leap up to 10 m; landing strikes everything within 4 m for 100%, Cripples it 30% and explodes your minions there.
Built: yes (Leap mode; `bDetonates` `ST.cpp:2195`, called from `DetonateWhereItArrived` `STs.cpp:4530`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-GS-M-1 | Every minion of yours within 12 meters runs to where you land and arrives before the landing explodes it | Gathers the army into one blast | Detonation Necromancer | NEW | M | 1 | Original | Necromancer: Mass Grave -- every minion is packed within 3 m, so one detonation chains all of them |
| DTH-GS-M-2 | Your Barrow Leap raises 2 husks where you land, for 8 seconds | Movement also summons | Husk builds | PARTIAL | M | 2 | Original | Necromancer: Last Breath with Lit Fuse -- raise then detonate on the next leap is a Fervour loop |
| DTH-GS-M-3 | Your Barrow Leap breaks the ground into a grave 5 meters across: enemies in it cannot charge or leap for 4 seconds | Landing leaves terrain | Control players | PARTIAL | S | 3 | PoE Earthshatter (terrain on impact) | - |
| DTH-GS-M-4 | Hold Barrow Leap to sink into the barrow where you stand instead of leaping: for up to 2 seconds nothing can touch you, and when you let go you burst out with the landing's Cripple and detonations | The leap becomes a defensive burrow in place | Necromancers who need an escape without leaving their army | NEW: a held release on a Leap; `ChargeTime` holds only a Strike's swing (`STs.cpp:234-251`), and `Untargetable` (`STs.cpp:4881, 5571`) is set only while moving. BUILT 2026-12-13 as `leap_held_sink_seconds` 2: a press sinks the player where it stands, hidden and untargetable, and no step or other skill is taken; letting go, or 2 seconds, bursts it out as the leap's own landing where it sank, and only then is the use paid for and the cooldown started (judgements accepted). A tap sinks and bursts at once, so with the row Barrow Leap never leaps | M | 2 | Original | - |
| DTH-GS-M-5 | Your Barrow Leap can land on one of your Barrow Guards within 20 meters: that guard is not detonated, and it lets loose its rising burst again at 50% less damage | Leap onto your guards to fire their burst again | Greatsword Necromancers who keep Barrow Guard out | NEW: the rising burst runs once, when the summon resolves (`StrikeAsItRises`, `STs.cpp:6424`); firing it again from a minion, and a landing that spares one minion, are new | M | 2 | Original | Necromancer: Bone Lord -- four guards to land on |
| DTH-GS-M-6 | Your Barrow Leap strikes every enemy it Cripples for 100% weapon damage, 25% more for each meter you leapt beyond 4 | A long leap lands as a hit; a short hop barely does | Greatsword players who open fights from range | PARTIAL: `ScalingSource=Meter` scales a hit by distance travelled (`ST.cpp:2725-2729`, Headlong Charge); Barrow Leap already lands for 100%, so only that scaling is new for it | S | 3 | Original (Headlong Charge's `ScalingSource=Meter` in this game) | - |

Status notes: M-1 no code moves your own minions to a point. M-2 a husk rising at a point exists (`UCataclysmRisingCurse`, `ST.cpp:2181`) but only from a dying marked enemy. M-3 `Terrain=Pit` (Open Grave, `LeaveTerrainAlong` `ST.cpp:4526`). M-5 `OnDeath=Burst` (`CataclysmWoundBurst.cpp:42`) needs a wound this skill lays. M-6 `Knockback` + `WallImpactPercent` (`ST.cpp:4152, 4176`).

#### Death_Greatsword_Ultimate -- Barrow Guard (Ultimate, Summon)
What it does now: two permanent Barrow Guards that taunt within 5 m; rising burst deals 300% and Cripples 30% within 5 m.
Built: yes (`Permanent` `Shape.cpp:969`; `Taunts` `CataclysmNecromancerArmy.cpp:641`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-GS-U-1 | Your Barrow Guards repeat their rising burst every 6 seconds while they stand, at 50% less damage | Guards become pulsing area damage | Minion-tank builds | NEW | M | 1 | D4 Frozen Orbit (extra blasts at a fraction) | Necromancer: Bone Lord -- four guards pulsing; price the burst per guard |
| DTH-GS-U-2 | While you stand within 5 meters of one of your Barrow Guards, 30% of the damage you take is dealt to that guard instead | The guards shield you as well as drawing the pack | Necromancers who fight in melee beside their guards | PARTIAL: Shared Flesh splits damage taken with minions (`SplitWithMinions`, `CataclysmNecromancerArmy.cpp:876-884`) but asks its stat with no tags, so a row cannot scope it to one skill's minions | M | 2 | Original | Necromancer: Shared Flesh -- both split the same hit; Lone Revenant -- 400% more health lets one guard soak it all |
| DTH-GS-U-3 | Each blow of your Barrow Guards sweeps a 140 degree arc 3 meters deep with 100% Necrosis chance against everything it strikes, as your Gravebell does | Guards cleave packs instead of hitting one enemy | Greatsword Necromancers clearing with permanent minions | NEW: minion blows strike one target; only the player's Strike sweeps an arc (`ArcDegrees`, `STs.cpp:394`); an arc for a minion's attack is new. A minion's own chance: the player's chances do not cross to a minion's blow (`CataclysmMinion.cpp:272-278`, #899). | M | 2 | Original | Necromancer: Grave Cold -- minions already give Necrosis on every hit, so this row's Necrosis adds nothing with it |
| DTH-GS-U-4 | Your Barrow Guards charge the farthest enemy within 12 meters as they rise, with 100% Cripple chance against everything in their path | Guards open with a charge | Melee Necromancer | NEW when proposed: nothing moved a minion over time, and the player's chances do not cross to a minion's blow (`CataclysmMinion.cpp`, #899). BUILT 2026-12-19 as `summon_charges_farthest_within_metres` 12 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: once the guards have risen and the press's burst has gone off where they rose, each charges at 12 m a second (accepted 2026-12-19), side by side, through bodies, at the farthest living enemy within 12 m of where they rose (`ACataclysmMinion::BeginMinionCharge`). Every enemy a guard's body meets on the way gets Barrow Guard's own named effect, its Cripple, once a charge: the skill's effect and not a minion's chance (ruled 2026-12-19). A wall stops a guard; with no enemy in reach they stand where they rose | M | 3 | Original | - |
| DTH-GS-U-5 | A destroyed Barrow Guard lies in its barrow for 8 seconds and then rises again where it fell, without its rising burst | Guards come back on their own after falling | Minion-tank Necromancers | PARTIAL: `minion_resummoned_after_seconds` summons a dead minion again (`ScheduleResummon`, `STs.cpp:6288-6316`) but asks with no tags (`STs.cpp:6298-6299`), so it cannot be scoped to one skill; rising where it fell is new | S | 3 | Original | Necromancer: Second Death -- a fallen guard would rise as a husk first; decide which happens |
| DTH-GS-U-6 | Enemies your Barrow Guards turn on themselves are dragged 1 meter toward the guard each second | The taunt also gathers | Minion-tank builds | PARTIAL | S | 3 | Original | - |
| DTH-GS-U-7 | Your Barrow Guards rise in a barrow 6 meters across for 5 seconds: enemies in it cannot charge or leap | Rising burst leaves terrain | Control players | PARTIAL | S | 3 | PoE Earthshatter (terrain) | - |

Status notes: U-2 `Count` (no size/strength multiplier per skill). U-3 `DetonatesOwnMinions` (`ST.cpp:2191`) exists; a recast condition does not. U-5 `MinionsLayEffect` (`STs.cpp:6413`). U-6 `Taunts` + `ForcedMovement=Pull`. U-7 `Terrain=Pit`.

### Spear

#### Death_Spear_Support -- Grim Reach (Support, SelfBuff)
What it does now: for 10 s your attacks reach 3 m farther and every hit Cripples 30% for 4 s.
Built: yes (`MeleeReachCm` read `ST.cpp:2686`; `EveryBlow` `STs.cpp:3539`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-SPR-P-1 | While Grim Reach lasts, every 4th hit you land throws a Soul Lance along its line for 50% of that skill's damage | Melee hits launch the Spear's Special | Spear spellblade builds | PARTIAL. NOT BUILT: set aside by the coordinating session on 2026-12-19 as a copy of a base skill: Soul Lance is the Death spear's own Special (`docs/DECISIONS.md`, 2026-12-19, Death's fourth delivery batch) | M | 1 | PoE Cast On Critical Strike (trigger) | Soul Collector: Overflow -- Soul Lance gives Fervour per enemy; the bar fills well past full |
| DTH-SPR-P-2 | While Grim Reach lasts, your attacks thrust: each strikes every enemy in a 1 meter wide line to its full reach | Cone hits become line hits | Corridor fighters | NEW. NOT BUILT: set aside by the coordinating session on 2026-12-19 as a repeat of Reaping Arc's DTH-SPR-H-1 line and Pale Vault's DTH-SPR-M-5 fissure on the same weapon (`docs/DECISIONS.md`, 2026-12-19, Death's fourth delivery batch) | M | 2 | Original | - |
| DTH-SPR-P-3 | While Grim Reach lasts, an enemy you hit that is already Crippled by it is Pinned for 1 second | Second hit roots | Control players | PARTIAL | S | 3 | Original | - |
| DTH-SPR-P-4 | When Grim Reach ends, your grip slides back: for 5 seconds your attacks reach 2 meters less and are 40% faster | The buff gains a second, close-range phase | Spear players who alternate reach and speed | PARTIAL when proposed. BUILT 2026-12-21 as `buff_end_quick_short_grip_seconds` 5 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. However the buff ends, melee attacks reach 2 metres less, never under half their own reach, and all attacks are 40% faster for 5 seconds; a second end inside them starts them again, and a death takes it off (2026-12-21) | S | 3 | Original | - |
| DTH-SPR-P-5 | While Grim Reach lasts, each enemy you Crippled that dies gives you 2 Fervour | Cripple becomes a Fervour source | Fervour builds | PARTIAL | S | 3 | Original | - |
| DTH-SPR-P-6 | While Grim Reach lasts, hits on enemies more than 4 meters away deal 30%-50% more damage and Cripple for twice as long | A sweet spot at the tip | Spacing players | NEW | S | 3 | Original | - |

Status notes: P-1 `UCataclysmTriggeredSkill::Trigger` grants a row's skill for one use (`CataclysmTriggeredSkill.h:52-64`), but a named row is triggered only by hard-wired C++. P-3 `ForcedMovement=Pin`. P-4 `Knockback` through `EveryBlow`. P-5 `KillFervour` on a mark (Death Warrant's `UCataclysmCurseSpread`, `ST.cpp:2167`). P-6 conditions offer `target_within_metres` only, not "beyond".

#### Death_Spear_Heavy -- Reaping Arc (Heavy, Strike)
What it does now: a 120 degree, 7 m sweep for 200% that gives Necrosis.
Built: yes (Strike with `Ailment=Necrosis`; plain shape).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-SPR-H-1 | Your Reaping Arc also cleaves a line 17 meters straight ahead of you, 2 meters wide, dealing every enemy on it 50% of the damage the sweep's first hit dealt | Melee sweep gains a ranged wave | Hybrid melee-ranged | NEW. BUILT in Death's slice 1 (#2882, 2026-12-05), reworded to what `smite_line_by_hit` does, the coordinating session's judgement: the line runs from you along the way you face, 2 m wide, for its Event Value of 17 m (the 7 m sweep and the pool's 10 m on; the generator allows up to 20), and deals a share of what the triggering hit took from health, once a swing (a 0.5 s trigger cooldown). The pool's crescent thrown on from the arc's edge, sized by the sweep's damage, is new code | M | 1 | LE Eruption (spawn on impact) | Soul Collector: Soul Barrage / Second Vow threshold -- if the crescent is a projectile they fan it |
| DTH-SPR-H-2 | Your Reaping Arc sweeps a full circle when you use it within 1 second after your movement skill ends | Vault in, then reap all round where you land | Spear players who chain Pale Vault into Reaping Arc | EXISTS: `melee_arc_full_circle` (`STs.cpp:377`) with the condition `seconds_after_movement_skill_ends` (`CataclysmStatPipeline.cpp:172`); `StatForSkill` evaluates conditions (`ASC.cpp:569-598`), not run for this stat. BUILT in Death's slice 1 (#2882, 2026-12-05). The arc is read when the swing connects, not when the key is pressed, so the wind-up uses part of the 1 s | S | 3 | Original | Shadow: Twin Step -- two vault charges give two circles in a row |
| DTH-SPR-H-3 | Your Reaping Arc drags every enemy it strikes beyond 4 meters 3 meters toward you | The far edge gathers in | Melee clearers | PARTIAL | S | 3 | Original | - |
| DTH-SPR-H-4 | Your Reaping Arc reaps 1 Fervour from each enemy it strikes that already has Necrosis, up to 6 a sweep | A second sweep over the same pack fills the bar | Fervour builds that sweep one pack twice | PARTIAL: `HitFervour`/`HitFervourPerCast` pay per enemy hit (`ST.cpp:3975-3986`, Soul Lance) and `target_carries_necrosis` is a condition (`CataclysmStatPipeline.cpp:180`); joining them for this skill is new | S | 3 | Original | Soul Collector: Overflow / Tolling Count -- 6 a sweep crosses thresholds quickly |
| DTH-SPR-H-5 | Hold Reaping Arc to keep sweeping back and forth across the same third of a circle, once every 0.6 seconds, each sweep dealing 40% less damage and costing its mana again | One heavy sweep becomes a held mowing channel | Spear players who hold a doorway | PARTIAL: a Strike repeating on a timer exists (`Duration`/`Interval`, `STs.cpp:329-368`, Bladestorm); repeating while a key is held is new | M | 2 | TLI Blizzard: Freezing Point (the cast type changes) | Soul Collector: The Third Vow -- at 60 Fervour each sweep costs no mana |
| DTH-SPR-H-6 | Your Reaping Arc reaches 1 meter deeper for each enemy the last one struck, up to 4 meters | Arc depth grows in a crowd | Density farmers | NEW | M | 2 | PoE Cleave of Rage (area grows with a self-built resource) | Soul Collector: The First Vow threshold (20% more area) stacks; check 11 m reach |
| DTH-SPR-H-7 | Your Reaping Arc also drives the spear's butt behind you, striking every enemy within 2 meters at your back for 50% of the sweep's damage | The front sweep also covers your back | Surrounded spear players | NEW when proposed. BUILT 2026-12-12 as `strike_rear_metres` 2 and `strike_rear_damage_percent` 50: the half circle behind is struck in the same attack for half the sweep's figure | S | 4 | Original | - |

Status notes: H-3 `ForcedMovement=Pull` with a distance filter. H-4 the shipped row is a 10-20% chance; this is certain, for one skill. H-5 shipped row is ranged-scoped; Reaping Arc is not ranged, so it does not have it today.

#### Death_Spear_Special -- Soul Lance (Special, Projectile)
What it does now: throws the spear 14 m through every enemy in line; each hit gives 1 Fervour, at most 4 a throw.
Built: yes (`HitFervour`/`HitFervourPerCast` `ST.cpp:3975-3986`; `Pierce=99`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-SPR-S-1 | Your Soul Lance stays in the ground where it stops for 6 seconds; using Soul Lance again pulls it back to you, striking everything between | Throw-and-recall, two hits per use | Spear specialists | PARTIAL when proposed: a returning flight (`Returns=1`) and a weapon drawn where it is lodged (`UCataclysmLodgedWeapon`, Gravepoint) existed; a throw that stays and is recalled by a second press was new. BUILT 2026-12-14 as `projectile_stays_seconds` 6 (the code the same day, #3363) | M | 1 | Original (Sundering Throw pattern in this game) | - |
| DTH-SPR-S-2 | Your Soul Lance is not thrown: it circles you 4 meters out for 3 seconds, striking each enemy it passes once a turn and still giving 1 Fervour a hit, up to 4 | The throw becomes a ring that guards you | Spear players who fight surrounded | NEW: no projectile orbits (catalogue section 2); the circling path is new. NOT BUILT, and not to be made as its own delivery: it repeats Skirmish's circling sword (WAR-SW-S-2, built 2026-12-13), and the coordinating session ruled on 2026-12-13 that the three circling lines are one delivery under three names, so only Skirmish's was built | L | 2 | D4 Gravitational Aspect (orbit) | Soul Collector: Soul Barrage -- extra projectiles would add lances to the ring |
| DTH-SPR-S-3 | Your Soul Lance bursts where it stops, dealing its damage again to every enemy within 3 meters with 100% Necrosis chance | A piercing throw gains an end blast | Pack clearers | NEW: Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 3 | D4 Frozen Orbit (end-of-travel blast) | - |
| DTH-SPR-S-4 | Your Soul Lance pins every enemy it passes through for 2 seconds; when one of them dies the rest are released | Throw becomes a line root | Control players | PARTIAL | S | 3 | Original | - |
| DTH-SPR-S-5 | Your Soul Lance forks at the first enemy it pierces into 2 lances, 30 degrees apart | One line becomes three | Projectile builds | NEW | L | 2 | PoE Fork | Soul Collector: Soul Barrage -- each forked lance would also be fanned |
| DTH-SPR-S-6 | Your Soul Lance deals 10% more damage for each enemy it has already passed through | Rewards long lines | Density farmers | PARTIAL | S | 3 | PoE Cleave of Rage / Carom in this game | - |
| DTH-SPR-S-7 | Your Soul Lance is lobbed over the first 7 meters of its line and strikes only the enemies in the far 7, for 50% more damage | The throw passes over the front rank to hit the back | Spear players picking off casters behind melee | PARTIAL: a lobbed flight exists (`Arc`, `LobFlightSecondsFor` `Proj.cpp:171`, `STs.cpp:1677`); a pierce that begins partway along is new | M | 3 | Original | - |

Status notes: S-1 `DisarmsUntilRecalled` (`Shape.cpp:1040`; `EmbedTheWeaponAt`, `STs.cpp:2472`). S-2 `Returns` (`BeginReturn`, `Proj.cpp:1095`). S-3 a piercing projectile never blasts (`Proj.cpp:1109-1160`). S-4 `OnDeath=Release` (Skewer, `CataclysmPinnedLine`). S-6 `ScalingSource=Pierced` is accepted by the generator and read by nothing (`ST.cpp:2845`).

#### Death_Spear_Movement -- Pale Vault (Movement, Leap)
What it does now: vault up to 10 m, land for 150% within 3 m and Cripple 30% for 4 s.
Built: yes (Leap mode; plain shape).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-SPR-M-1 | If your Pale Vault lands on an enemy, you may vault again from it within 1.5 seconds at no cost, up to 3 times | Chain vaults across a pack | Mobile melee | NEW | M | 1 | LE Volatile Reversal: Future Focus (second jump) | Shadow: Twin Step / Flicker -- charges and resets stack on top |
| DTH-SPR-M-2 | Your Pale Vault pins the enemy nearest where you land for 2 seconds | Landing roots a target | Single-target melee | PARTIAL | S | 3 | Original | - |
| DTH-SPR-M-3 | After the landing strike, your Pale Vault springs you 6 meters back the way you came | Hit-and-run | Ranged-leaning players | NEW | M | 3 | Original | - |
| DTH-SPR-M-4 | Aim your Pale Vault at an enemy within 10 meters and you vault over it, landing 3 meters beyond and striking it from behind for 50% more damage | The vault goes over a target to its back | Spear players who want behind the front enemy | PARTIAL when proposed: hits from behind exist (`RearHits`, `ST.cpp:3343, 3385`); a landing set past the aimed enemy is new. BUILT 2026-12-14 as `movement_vaults_over_metres` 3 (the code the same day, #3363) | S | 3 | Original | Shadow: Shadow Step -- also puts you behind an enemy; redundant with it |
| DTH-SPR-M-5 | Your Pale Vault drives a fissure 8 meters on in the direction you vaulted, striking everything on it for 100% weapon damage | Landing extends into a line | Pack clearers | BUILT 2026-12-19 as `movement_fissure_metres` 8 (the code 2026-12-19): once Pale Vault has landed and its own blow is dealt, every enemy within 1.5 m (widened by area of effect) of a line from the landing point 8 m on, the way the leap went, is struck once for 100% weapon damage; the line's whole reach, rounded ends included, is the 8 m (ruled 2026-12-19). An enemy the landing struck is not struck again unless the skill can shotgun. Six judgements accepted by the coordinating session on 2026-12-19, and that ruling, are in `docs/DECISIONS.md`. Until then: NOT A DATA ROW, the coordinating session's ruling of 2026-12-05, so not in Death's slice 1: `smite_line_by_hit` needs a landing hit to fire, is sized by what that hit took from health rather than by weapon damage, and runs along the way you face, not the way you vaulted. Needs code | M | 2 | PoE Earthshatter (fissures) | - |
| DTH-SPR-M-6 | Your Pale Vault throws the spear first: you vault to where it lands, up to 16 meters, or to the first enemy it strikes, and land on it point first | The vault becomes a throw you follow | Spear players who want a longer, aimed gap-closer | NEW: a Leap whose landing is set by a thrown projectile; both halves exist apart (Leap mode, `STs.cpp:4539-4554`; a thrown spear, Soul Lance) | M | 2 | WAR-SHD-H-1 (the delivery changes) | - |

Status notes: M-2 `ForcedMovement=Pin`. M-4 `ForcedMovement=Knockdown`. M-5 `Terrain=Fissure` (`LeaveTerrainAlong`, `ST.cpp:4526`), needs a strike along it.

#### Death_Spear_Ultimate -- Pale Rider (Ultimate, Movement Charge)
What it does now: unstoppable 14 m charge in 1.5 s; 675% to everything in the path, Cripple 50%; 5 Fervour per kill.
Built: yes (Charge; `Immune` read for a running skill `ST.cpp:1665`; `KillFervour`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-SPR-U-1 | Four spectral riders charge beside you, 2 meters apart, each dealing 40% of your Pale Rider's damage | Charge becomes a wide line | Pack clearers | NEW | L | 1 | PoE Volley (parallel copies) | - |
| DTH-SPR-U-2 | Each enemy your Pale Rider kills adds 2 meters to the charge, up to 28 meters | Kills lengthen the ride | Density farmers | PARTIAL when proposed. BUILT 2026-12-21 as `charge_extends_per_kill_metres` 2 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. The 28 metres are the whole charge, its own 14 included; it runs on at the same speed, so it also lasts longer (2026-12-21) | M | 2 | Original | Soul Collector: Soul Tide -- faster Fervour on top of 5 per kill |
| DTH-SPR-U-3 | Your Pale Rider carries every enemy it strikes along with you and drops them where the charge ends, knocked down for 1.5 seconds | The charge moves the pack | Grouping builds | PARTIAL | M | 2 | Original | - |
| DTH-SPR-U-4 | When your Pale Rider ends, you wheel and ride 7 meters back along it, striking again for 50% less damage | A return pass | Ultimate damage | NEW. NOT BUILT: set aside by the coordinating session on 2026-12-19 as a repeat of Wraithwalk's DTH-STF-M-5, `movement_drifts_back` (`docs/DECISIONS.md`, 2026-12-19, Death's fourth delivery batch) | M | 3 | PoE Returning Projectiles (priced return leg) | - |
| DTH-SPR-U-5 | Your Pale Rider ends in a burst within 5 meters that deals 50% weapon damage for each Fervour it gave you | Kills during the ride feed a finisher | Fervour builds | PARTIAL | M | 2 | Original | - |
| DTH-SPR-U-6 | When your Pale Rider ends, the pale horse stays: it fights for you for 6 seconds, trampling the enemies in front of it for 50% weapon damage each second | The charge leaves a minion where it ends | Spear players who want Necromancer support | NEW: no movement skill leaves a minion, and `game/Data/MinionTypes.csv` has no horse; a minion type and a summon at the end of a charge are new | M | 2 | Original | Necromancer: Strength in Numbers -- one more minion counts toward it |
| DTH-SPR-U-7 | Nothing turns your Pale Rider aside: it rides through walls and over gaps for its full 14 meters | The charge ignores the floor's layout | Spear players crossing rooms | NEW: a charge stops at blocking geometry today; passing walls is new movement logic and must never leave you inside one | L | 3 | Original | - |

Status notes: U-2 `DurationPer`/`ScalingSource=Kill` (Danse Macabre, `STs.cpp:3238-3260`) lengthens a Flicker, not a charge. U-3 `ForcedMovement=Drag` exists among the verbs (`ST.cpp:4217`). U-5 `movement_explodes_at_both_ends` exists at a tenth of the hit (`STs.cpp:4598`). U-6 `RefundsCooldown` (`ST.cpp:1873`) with a count condition. U-7: Pale Rider carries `Keyword.Charge`, so the shipped "Charge skills leave a zone" row already reaches it; this row differs by the skill-scoped slow (`zone_slow_percent`, `ST.cpp:4844`).

### Staff

#### Death_Staff_Support -- Grasping Dead (Support, Projectile, Speed=0)
What it does now: hands rise at a point up to 14 m away and pin every enemy within 5 m for 2 s.
Built: yes (Speed=0 resolved by `LandThenFinish`, `STs.cpp:1698`; `ForcedMovement=Pin` `ST.cpp:4217`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-STF-P-1 | Your minions within 10 meters are ordered onto the enemies your Grasping Dead holds, and deal 30% more damage to them | A hold becomes a kill order | Command Necromancer | PARTIAL | S | 2 | Original | - |
| DTH-STF-P-2 | Your Grasping Dead drags every enemy it seizes to the centre before holding it | Spread pack becomes one clump | Area casters | PARTIAL. BUILT in Death's slice 2 (#2882, 2026-12-05): `pull_toward_aim_metres` 5, its radius, scoped to Grasping Dead. The pull goes to the point its hands rose at (`Destination`) and the Pin follows it | S | 3 | Original | - |
| DTH-STF-P-3 | When your Grasping Dead lets go, each enemy it held is crushed for 20% weapon damage for every other enemy it held | The hold pays out by how many it caught | Staff casters who gather packs first | NEW: Grasping Dead deals no damage; a hit on release scaled by the count held is new | S | 2 | Original | - |
| DTH-STF-P-4 | Your Grasping Dead seizes at 3 points scattered within 4 meters of where you aim, over 1 second | Covers a wider, uneven area | Crowd control | PARTIAL | M | 3 | PoE helmet "+1 fissures" pattern | - |
| DTH-STF-P-5 | Your Grasping Dead rises around you instead of at a point: it seizes every enemy within 5 meters of you, and you are held with them but cannot be hit for the 2 seconds | The placed grab becomes a defensive answer to melee | Staff casters caught in melee | PARTIAL: `Untargetable` exists on movement (`STs.cpp:4881, 5571`) and a Speed=0 projectile lands at a point (`LandThenFinish`, `STs.cpp:1698`); centring it on the caster is new | S | 3 | Original | - |
| DTH-STF-P-6 | The hands of your Grasping Dead claw up 1 second after you place it, but seize everything within 8 meters | A slower grab over wider ground | Staff casters who place it ahead of a pack | PARTIAL: `CastDelay` holds a release (`Shape.cpp:1153`; `STs.cpp:1794-1807`, Worldbreaker) and `Radius` is a row key; neither has a stat | S | 3 | Original | - |
| DTH-STF-P-7 | Your Grasping Dead claws up along a line from you to where you aim, 2 meters wide, seizing every enemy on it | The circle becomes a lane | Staff casters holding corridors | PARTIAL: lines along a path exist for ground and terrain (`LeaveGroundAlong` `ST.cpp:4595`; `LeaveTerrainAlong` `ST.cpp:4526`); seizing along one is new | M | 3 | Original | - |

Status notes: P-1 `CommandStrike` (`OrderEveryCommandedStrikeOn`, `ST.cpp:2312`). P-2 `ForcedMovement=Pull` pulls toward the caster; toward the point is a small change. P-3 `OnDeath=Rise` needs an Effect laid (Pin is forced movement). P-4 rack `Count`/`Interval`/`ScatterRadius` (Artillery Barrage, `STs.cpp:1863-1877`). P-5 `ForcedMovement=Launch`. P-7: Grasping Dead is `Type.Spell`, so the shipped "Your spells leave a zone at the impact point" already reaches it; this row is distinct only by the stagger. `zone_staggers_on_entry` scoping by skill tags not traced.

#### Death_Staff_Heavy -- Marrow Lance (Heavy, Projectile)
What it does now: a bone lance along a 14 m line through everything, giving Necrosis; minions on the line explode.
Built: yes (`Pierce=99`, `bDetonates` `ST.cpp:2195`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-STF-H-1 | Every minion your Marrow Lance detonates drives an 8 meter bone lance of its own at the nearest enemy no lance has struck; those lances detonate no more minions | Detonations extend the line | Detonation Necromancer | NEW when proposed. BUILT 2026-12-21 as `detonated_minions_lance_metres` 8 (the code 2026-12-21); its workbook row was written 2026-12-22 by `tools/apply_code_built_rows_batch14_2026_12_22.py`. The sentence read "Every minion your Marrow Lance detonates drives a lance of its own 8 meters on in the same direction" when proposed; the minions stand on the lance's own line, where it has struck everyone already. Each passes through everyone on its 8 meters at the skill's full damage and with its Necrosis, and one use strikes an enemy with one lance at most. With no enemy within 8 meters that minion drives none. They splinter too when the skill's other enchantment is worn (2026-12-21) | M | 1 | LE Eruption | Necromancer: Mass Grave -- a minion its ring detonates away from the lance's line drives no lance |
| DTH-STF-H-2 | Your Marrow Lance leaves a wall of bone along its line for 4 seconds | The line becomes terrain | Control casters | PARTIAL | M | 2 | Original | - |
| DTH-STF-H-3 | Your Marrow Lance splinters where it ends into 5 shards in a fan, each dealing 40% of its damage | End of line becomes a spread | Pack clearers | NEW when proposed. BUILT 2026-12-14 as `projectile_splinters_at_end` 5 and `projectile_splinter_damage` 40 (the code the same day, #3367) | M | 2 | PoE Split Arrow of Splitting | Soul Collector: Soul Barrage -- if shards count as projectiles, they multiply |
| DTH-STF-H-4 | Your Marrow Lance throws every enemy on its line 1 second into the air | Line becomes a launch | Control players | PARTIAL | S | 3 | Original | - |
| DTH-STF-H-5 | Your Marrow Lance leaves bone spurs along its whole line for 4 seconds with 100% Necrosis chance against anything on them | Line becomes a lasting hazard | Necrosis stackers | PARTIAL: Chance on ground: a zone's sweep is damage over time and carries no chance (`CataclysmGroundZone.cpp:465`); its own ailment lands at magnitude 1 (line 556). Needs the groundwork step. | S | 3 | Original | - |
| DTH-STF-H-6 | Your Marrow Lance rises in a ring around you instead of a line: bone lances break the ground 5 meters out in every direction with 100% Necrosis chance, detonating every minion of yours on the ring | The line becomes a nova around you | Staff Necromancers who keep their army close | NEW: a ring is new geometry (`Terrain=Wall` and the lance are lines); detonating along a path exists (`DetonateOwnMinionsAlong`, `STs.cpp:1959`). Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | M | 2 | Original | Necromancer: Ringed in Bone -- its five minions within 6 m stand on the ring and all detonate |

Status notes: H-2 `Terrain=Wall` (Shield Wall; `LeaveTerrainAlong`). H-4 `ForcedMovement=Launch`. H-5 `GroundRadius`/`GroundAilment` along a path (`LeaveGroundAlong`, `ST.cpp:4595`; `ST.cpp:4791`).

#### Death_Staff_Special -- Grave Mouth (Special, Summon)
What it does now: for 4 s a grave lets out a wisp every 0.5 s (8 in all) at the nearest enemy; when it closes the wisps burst.
Built: yes (`MaxActive` `Shape.cpp:529`; `bCollapseBursts` `STs.cpp:7181`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-STF-S-1 | Each enemy a wisp of your Grave Mouth kills opens a small grave where it fell that lets loose 2 wisps | Kills open more graves | Swarm builds | NEW | M | 1 | TLI Web of Lightning | Necromancer: Strength in Numbers -- more minions; Fervour reserve is the cap |
| DTH-STF-S-2 | Your Grave Mouth follows 2 meters behind you while it is open | The grave travels with you | Mobile casters | NEW. LOCKED OUT 2026-12-19 by DTH-STF-S-6 (ruled by the coordinating session): with it the use lays no grave on the ground, so nothing stays in one place to follow you | M | 2 | D4 Gravitational Aspect | - |
| DTH-STF-S-3 | When your Grave Mouth closes, it drags every enemy within 4 meters into it and holds them for 1.5 seconds | Close becomes a pull and root | Control casters | PARTIAL | S | 3 | Original | - |
| DTH-STF-S-4 | Wisps of your Grave Mouth burst on their first hit, for 300% of their damage, instead of fighting on | Wisps become bombs | Burst builds | PARTIAL | S | 2 | Original | Necromancer: Living Bombs -- does this for every minion; redundant with it |
| DTH-STF-S-5 | Your Grave Mouth lets loose 2 wisps every half second but closes after 2 seconds | Same wisps, delivered at once | Burst-window players | PARTIAL | S | 3 | LE Shield Barrage (trade timing) | - |
| DTH-STF-S-6 | Your Grave Mouth opens in your staff instead of on the ground: for 4 seconds each of your hits lets a wisp out at the enemy struck, up to 8 | The timed grave becomes wisps loosed by your own hits | Staff casters who attack without pause | NEW when proposed: wisps came on the `Interval` timer (`MaxActive` `Shape.cpp:529`); a wisp per player hit is new. BUILT 2026-12-19 as `summon_released_by_your_hits` 1 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: the use lays no ground and its timer lets nothing out; for its 4 seconds each landed blow of the caster's lets one wisp out at the feet of the enemy struck, so one blow striking 3 enemies lets 3 out, up to the use's 8 in all (a total made, as the timer's is); the close bursts them as it does without the row | M | 2 | Original | - |
| DTH-STF-S-7 | Wisps of your Grave Mouth do not burst when it closes; they fight on for 4 seconds more | Trade the closing burst for a longer-lived swarm | Necromancers who count minions alive | PARTIAL: `CollapseBursts` is a row key (`STs.cpp:7159-7200`); turning it off and lengthening the wisps' time for one skill is new | S | 4 | Original | Necromancer: Strength in Numbers -- eight wisps count 4 s longer |

Status notes: S-3 `ForcedMovement=Pull/Pin` at the `CollapseBursts` site. S-4 `CollapseBursts` burst exists at the close only. S-5 `Count`/`Interval`/`Duration`. S-6 `MinionsLayEffect` (`STs.cpp:6413`). S-7 `minions_leave_chaos_pools` is a minion-death stat and not scoped to this skill.

#### Death_Staff_Movement -- Wraithwalk (Movement, Charge)
What it does now: drift 12 m in 1 s, untargetable, through enemies, Crippling each 30% for 3 s.
Built: yes (`bUntargetable` `STs.cpp:5571, 5691`; `bPassesThroughEnemies` `STs.cpp:5644`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-STF-M-1 | You steer your Wraithwalk while you drift, and it lasts 2 seconds | Fixed line becomes a free path | Mobile casters | NEW | M | 1 | Original | - |
| DTH-STF-M-2 | Your body stays where you began your Wraithwalk for 4 seconds; enemies within 8 meters attack it, and it bursts when it falls | Leaves a decoy | Defensive casters | PARTIAL | M | 2 | Original | - |
| DTH-STF-M-3 | Each enemy you drift through with Wraithwalk gives you 2 Fervour and lengthens the drift by 0.2 seconds, up to 2 seconds | Drift feeds itself in a crowd | Fervour builds | PARTIAL | M | 2 | Original | Soul Collector: Overflow / Tolling Count -- a long drift through a pack can hit thresholds on a movement skill |
| DTH-STF-M-4 | Each minion of yours you drift through travels with you and stands beside you when you stop | Reposition the army | Necromancer | NEW | M | 3 | Original | Necromancer: Grave Swap -- another army-movement option; not stronger together |
| DTH-STF-M-5 | Your Wraithwalk drifts back to where it began once it stops, passing through everything again | Two passes per use | Cripple stackers | NEW when proposed: a walked charge ended where it stopped. BUILT 2026-12-14 as `movement_drifts_back` 1 (the code the same day, #3363) | S | 3 | PoE Returning Projectiles | - |
| DTH-STF-M-6 | Your Wraithwalk leaves a trail of grave-cold along its path for 3 seconds that slows everything in it by 30% | Path becomes a slow lane | Kiting | PARTIAL | S | 3 | Original | - |

Status notes: M-2 Effigy minion with `Taunts` (Crossbow Effigy, `Minions=Effigy`) is placed by a Deployable, not by a movement. M-3 `HitFervour` + `DurationPer` (Danse Macabre). M-6 `GroundRadius` rider along a charge (`LeaveGroundAlong`, `STs.cpp:5329`).

#### Death_Staff_Ultimate -- Bone Choir (Ultimate, Summon)
What it does now: two permanent Skeletal Mages that keep their distance; a 300% burst within 5 m; burst and bolts Cripple 20% for 2 s.
Built: yes (`bMinionsLayEffect` `STs.cpp:6413`; `Permanent`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-STF-U-1 | Every 5 seconds your Skeletal Mages chant together and call a 6 meter burst of grave-cold on the enemy nearest them for 150% weapon damage | Mages gain a timed area spell | Minion casters | NEW | M | 1 | Original | Necromancer: Bone Lord -- four mages; the chant should be per choir, not per mage |
| DTH-STF-U-2 | Bolts from your Skeletal Mages chain to 2 more enemies within 6 meters | Single-target bolts clear packs | Minion clear | NEW | M | 2 | PoE Chain / Mjolner | - |
| DTH-STF-U-3 | Your Bone Choir calls one Skeletal Mage instead of two, and it throws 3 bolts in a fan | One mage, spread fire | Lone-minion builds | NEW | M | 2 | PoE GMP | Necromancer: Lone Revenant -- 400% more on a mage throwing triple bolts |
| DTH-STF-U-4 | Your Bone Choir calls one mage at your feet and one where you aim, joined by a line of grave-cold that Cripples every enemy crossing it 40% for 2 seconds | The pair of mages becomes a fence you place | Staff casters who control lanes | PARTIAL when proposed: a line binding two actors exists (`Tether`, `BindTether`, the Whip's Tether); binding two minions and Crippling across it is new. BUILT 2026-12-19 as `summon_joined_by_a_line_cripple_percent` 40 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: the first mage rises at the caster's feet and the rest where it aimed, the burst goes off at both places and strikes each enemy once unless it can shotgun, and every mage the press raises is joined to the next in the order they rose (`ACataclysmTether::Join`), except two that rose at one point, by a line 1.5 m either side that Cripples every enemy on it 40% for 2 seconds at each check | M | 2 | Original | Necromancer: Bone Lord -- four mages need a rule for which pairs are joined |
| DTH-STF-U-5 | Your Bone Choir's rising burst pins every enemy it strikes for 2 seconds instead of Crippling it | Burst becomes a root | Control | PARTIAL | S | 3 | Original | - |
| DTH-STF-U-6 | Your Skeletal Mages stand where they rise and never move; each bolt they throw deals 10% more for each second they have stood, up to 100% more | Mobile mages become fixed turrets that ramp up | Staff casters who hold one room | NEW: the mages keep their distance by moving; a standing minion with a damage ramp is new | M | 2 | PoE Ballista Totem (a skill made a stationary turret) | Necromancer: Lone Revenant -- 400% more on top of a doubled bolt |
| DTH-STF-U-7 | When one of your Skeletal Mages is destroyed, the other throws 2 bolts at once until you call Bone Choir again | Losing one mage makes the other stronger | Staff Necromancers fighting with a fragile pair | NEW: nothing reads a sibling minion's death to change a minion's attack | S | 3 | Original | Necromancer: Bone Lord -- with four mages, decide whether every survivor doubles |

Status notes: U-5 `ForcedMovement=Pin` in place of the Effect. U-7 `minion_death_blast_*` stats exist but are not scoped to one skill (minion tags).

### Sword

#### Death_Sword_Support -- Cold Blood (Support, SelfBuff)
What it does now: for 6 s Fervour does not decay and hits deal 1% more per 4 Fervour held.
Built: yes (`bHoldsFervour` `ST.cpp:1579`; `ScalingSource=Fervour` on a SelfBuff `STs.cpp:3074-3110`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-SW-P-1 | When Cold Blood ends, it releases every Fervour gained during it as a nova within 6 meters, dealing 10% of weapon damage for each | Buff ends in a payoff | Fervour burst builds | PARTIAL | M | 1 | D4 Frozen Orbit (end-of-duration blast) | Soul Collector: Soul Furnace -- same formula; if the nova also spends, both fire |
| DTH-SW-P-2 | Using Cold Blood spends half your Fervour; while it lasts your hits deal 1% more for every 2 Fervour spent | Hold becomes a spend | Spender builds | PARTIAL | S | 2 | Original | Soul Collector: Soul Furnace / Feast / Turn of the Wheel -- all fire on a spend of 10 or more |
| DTH-SW-P-3 | When Cold Blood ends, your Fervour decays at once, and each 5 Fervour lost strikes the strongest enemy within 10 meters for 40% weapon damage | Decay becomes strikes | Decay builds | PARTIAL | S | 2 | Original | Soul Collector: Unquiet Souls -- identical effect; would double it |
| DTH-SW-P-4 | While Cold Blood lasts your kills give no Fervour; instead each adds 1 second to Cold Blood, up to 12 seconds | Trade Fervour for duration | Long-fight players | PARTIAL when proposed. BUILT 2026-12-21 as `buff_kills_add_seconds_not_fervour` 1 (the code 2026-12-21); its workbook row was written 2026-12-21 by `tools/apply_code_built_rows_batch12_2026_12_21.py`. The 12 seconds are the whole buff, its own 6 included. No kill credited to you pays Fervour by any way that pays for a kill; an enemy killed near you by somebody else still pays what pays for that, and a row that spends Fervour on a kill still spends it (2026-12-21) | S | 3 | Original | - |
| DTH-SW-P-5 | Cold Blood freezes your bar: nothing gains or decays, and your hits are scaled as though you held 100 Fervour | Flat top-end bonus, no gain | Low-Fervour builds | PARTIAL | S | 2 | LE Rygar's Fury (give up a capability) | Soul Collector: Heavy Urn -- check whether "as though" reaches it; it must not |
| DTH-SW-P-6 | While Cold Blood lasts, your hits Cripple, 20% for 2 seconds | Buff adds a slow | Control | PARTIAL | S | 4 | Original | - |

Status notes: P-1 Soul Furnace's blast code (`Soul Collector keystone_d_kA`) exists for a spend. P-2 `ScalingSource=FervourSpent` (Requiem, `ST.cpp:2696-2851`). P-3 Unquiet Souls' strike exists. P-4 `KillRefreshesDuration` (Battle Rage, `STs.cpp:3212`). P-5 `ScalingSource=Fervour` with a fixed number. P-6 `EveryBlow` + `Effect`.

#### Death_Sword_Heavy -- Mercy Stroke (Heavy, Strike)
What it does now: a slow single-target stroke for 348%; a kill refunds its mana cost. Until 2026-12-16, when Heavy skills lost their cooldowns, a kill made it ready again at once.
Built: yes (`RefundsMana=1`, read in `UCataclysmStrikeSkill::SwingOnce`; until 2026-12-16 `RefundsCooldown=Self`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-SW-H-1 | When your Mercy Stroke kills, the next one is aimed at the lowest-health enemy within 8 meters and puts you behind it | Kill chains move you through a pack | Executioner builds | NEW | M | 1 | Original | Shadow: Thousand Cuts -- also moves you on a kill; together they double-move |
| DTH-SW-H-2 | Your Mercy Stroke kills outright any enemy it leaves below 20% health, except a Boss or a Cataclysm Boss | Lower threshold to keep the chain going | Kill-chain builds | EXISTS: execute_target (hit_dealt, target_health_below). BUILT in batch 2 of skill enchantments (#2882, 2026-12-09), reworded to name who an execute refuses: "Your Mercy Stroke kills outright any enemy it leaves below 20% health, except a Boss or a Cataclysm Boss". The sentence column gives the built sentence since 2026-12-10 (`docs/DECISIONS.md`, 2026-12-09, Batch 2 of skill enchantments, ruling 4); the proposal said: "Your Mercy Stroke kills outright any non-Boss enemy it leaves below 20% health". | S | 2 | Shipped Strike execute row | Soul Collector: Reaper's Edge / Shadow: Death Sentence -- overlaps at 15% |
| DTH-SW-H-3 | Your Mercy Stroke is dealt by your nearest minion within 10 meters, at that minion's target, instead of by you; a kill still refunds Mercy Stroke's mana cost | A melee finisher becomes an order you give a minion from a safe distance | Death minion players who stay back | PARTIAL when proposed: a skill can be cast from another actor (`CastBy`, `CataclysmTriggeredSkill.h:64-69`, used for gadget copies); choosing a minion and striking from it are new. BUILT 2026-12-16 as `strike_dealt_by_minion_metres` 10 (the code 2026-12-14, #3374). The stroke is struck from where the nearest living minion stands at the one enemy that minion's brain chooses, and is still the user's blow; with no minion within 10 metres, or one with no target, the user strikes as usual (judgement accepted 2026-12-14; see `docs/DECISIONS.md`) | M | 2 | Original | - |
| DTH-SW-H-4 | Hold your Mercy Stroke for up to 1 second; held fully, it deals 100% more | Slow stroke becomes a charged blow | Boss killers | PARTIAL | S | 3 | Original | - |
| DTH-SW-H-5 | A kill with Mercy Stroke also stores a stroke, up to 3, and your next Mercy Stroke strikes once for each stored stroke, 0.25 seconds apart, moving to the nearest enemy when its target dies | Kills are banked and spent together on a Boss or a pack | Players who want a burst finisher for Bosses | PARTIAL. REWORDED 2026-12-16 for the Heavy cooldown removal (`docs/DECISIONS.md`, 2026-12-16): a kill no longer makes Mercy Stroke ready at once, it refunds its mana; the proposal said: "A kill with Mercy Stroke no longer makes it ready at once: it stores a stroke instead, up to 3, and your next Mercy Stroke strikes once for each stored stroke, 0.25 seconds apart, moving to the nearest enemy when its target dies", and its reason ended "rather than reused at once". When proposed: skill charges exist (`skill_charges_bonus`, `SkillChargesHeld`, `CataclysmAbilitySystemComponent.cpp:8018-8040`); earning a charge by a kill and spending all at once are new | M | 2 | Original | - |
| DTH-SW-H-6 | Use Mercy Stroke within 0.3 seconds before a melee blow lands on you and the blow is turned aside, and the stroke answers it for 100% more damage | The stroke becomes a parry you time | Sword players who duel Bosses and Elites up close | NEW: nothing reads an incoming melee blow against a skill's use; a timed parry window is new | M | 2 | Original | Shadow: Riposte -- also answers a melee hit, on an evade; both could fire on one blow |

Status notes: H-3 Passed On's overkill spill exists (`Soul Collector keystone_b_kA`). H-4 `ChargeTime` (`STs.cpp:816-828`); it removes `repeat_skill` eligibility. H-5 `OnDeath=Rise; RisesAs` needs an Effect laid; a Strike laying one does not rise today.

#### Death_Sword_Special -- Death Warrant (Special, Debuff)
What it does now: Cripples one enemy 30% for 10 s; if it dies under it, you gain 10 Fervour and it passes to the nearest enemy within 10 m.
Built: yes (`OnDeath=SpreadDebuff` with `KillFervour`, `ST.cpp:2156-2172`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-SW-S-1 | When the holder of your Death Warrant dies, the warrant passes to the 2 nearest enemies within 10 meters | Passing becomes branching | Pack clearers | PARTIAL | M | 1 | PoE Fork | Soul Collector: Overflow / Tolling Count -- 10 Fervour per branch fills the bar exponentially; cap branches |
| DTH-SW-S-2 | Your Death Warrant is signed on every enemy within 4 meters of its target, up to 4 | One warrant becomes a group | Pack clearers | PARTIAL when proposed. BUILT 2026-12-19 as `debuff_signed_on_within_metres` 4, with the skill-shape stat `shape_max_targets` 3 on the same row (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: the skill's own 1.5 m becomes 4 m around the enemy nearest the aim, and its one target becomes four, the target and the three nearest it; each holds its own warrant, which passes on at its death as one does | S | 2 | Original | - |
| DTH-SW-S-3 | The holder of your Death Warrant dies when it falls below 20% health; Bosses are not | The warrant becomes an execute | Fast kills | PARTIAL | M | 2 | Original | Soul Collector: Reaper's Edge -- 15% already for all hits |
| DTH-SW-S-4 | Your minions are ordered onto the holder of your Death Warrant and deal 20%-30% more damage to it | Warrant becomes a target call | Sword-Necromancer | PARTIAL | S | 3 | Original | - |
| DTH-SW-S-5 | If your Death Warrant ends without its holder dying, the holder takes 300% weapon damage | A payoff for a missed kill | Boss fighters | NEW | S | 3 | Original | - |
| DTH-SW-S-6 | The holder of your Death Warrant rises as a husk for 8 seconds when it dies, before the warrant passes | Each pass also gives a minion | Husk builds | PARTIAL | S | 2 | Original | - |
| DTH-SW-S-7 | The holder of your Death Warrant is served once you have dealt it 30% of its maximum health: the warrant passes on and you gain its 10 Fervour, as though it had died | The warrant moves through Elites and Bosses without a kill | Sword players fighting tough packs | PARTIAL: the pass and the Fervour on death exist (`OnDeath=SpreadDebuff`, `ST.cpp:2156-2172`); a damage-dealt trigger is new | S | 3 | Original | Soul Collector: Reaper's Due -- on a Boss the warrant becomes a steady Fervour source |

Status notes: S-1 `SpreadCurses` to N nearest exists on a Projectile (`SpreadCursesFrom`, `STs.cpp:2026-2073`, Malefice). S-2 `Radius`/`MaxTargets` on a Debuff (Soul Snare states 6). S-3 `KillsBelowPercent` (`ST.cpp:4082`) acts at the hit, not while the curse runs. S-4 `CommandStrike`. S-6 `OnDeath` holds one value; Rise and SpreadDebuff marks are separate classes (`UCataclysmRisingCurse`, `UCataclysmCurseSpread`).

#### Death_Sword_Movement -- Pale Stride (Movement, Charge, Requires=Target)
What it does now: lunge at the enemy nearest the cursor within 12 m, cut and Cripple it 30%; a kill makes it ready again.
Built: yes (`Requires=Target` `ST.cpp:1419`; `RefundsCooldown`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-SW-M-1 | When your Pale Stride kills, you lunge at once at the next enemy within 8 meters, up to 4 times | Kill chains without pressing again | Shadow sword | PARTIAL | M | 1 | Original | Shadow: Flicker / Twin Step / Thousand Cuts -- all add kill-movement on top |
| DTH-SW-M-2 | Your Pale Stride lunges at the enemy with the least health within 12 meters | Aims for the kill | Kill-chain builds | NEW | S | 3 | Original | - |
| DTH-SW-M-3 | Your Pale Stride arrives behind its target and cuts it as though from behind | Positional strike | Rear-hit builds | PARTIAL | S | 3 | Original | Shadow: Shadow Step -- also puts you behind; redundant with it |
| DTH-SW-M-4 | After the cut, your Pale Stride springs you 5 meters back | Hit-and-run | Kiting sword | PARTIAL | S | 3 | Original | - |
| DTH-SW-M-5 | Your Pale Stride swaps places with its target, cutting and Crippling it where you stood | Move the enemy out of the pack | Positioning players | PARTIAL when proposed: Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`); the sentence was reworded 2026-12-14 to the stride's own cut and Cripple, so no chance is rolled. BUILT 2026-12-14 as `movement_swaps_with_target` 1 (the code the same day, #3360) | S | 3 | Original | - |
| DTH-SW-M-6 | Your Pale Stride signs a Death Warrant on the enemy it cuts | Lunge applies the Special | Sword specialists | PARTIAL | M | 2 | PoE Cast On Critical Strike (trigger another skill) | - |
| DTH-SW-M-7 | Your Pale Stride can be used with no enemy in reach: you lunge 6 meters where you aim, and the first enemy you hit within 2 seconds takes the stride's cut and Cripple | The lunge works as plain movement and banks its cut | Sword players repositioning between packs | PARTIAL: `Requires=Target` refuses the use without an enemy (`RequirementsAreMet`, `ST.cpp:1419`); a stored cut paid on the next hit is new | S | 3 | Original | - |

Status notes: M-1 `RefundsCooldown` plus Flicker's auto-chain (`FlickerOnce`, `STs.cpp:5409`). M-3 `RearHits` (`ST.cpp:3343`). M-4 `Backward` (`STs.cpp:4676`). M-5 `Mode=Swap`. M-6 `UCataclysmTriggeredSkill::Trigger` (hard-wired for a named row only).

#### Death_Sword_Ultimate -- Danse Macabre (Ultimate, Movement Flicker)
What it does now: 4 s of flickering between enemies within 10 m, striking from behind for 140%, 13 times, untargetable; each kill gives 5 Fervour and 0.5 s, up to 8 s.
Built: yes (Flicker `STs.cpp:4851`; `DurationPer` `STs.cpp:3238-3260`, 5503; `bRearHits`; `bUntargetable`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-SW-U-1 | Each kill during your Danse Macabre adds 1 second rather than half, with no limit, but each arrival deals 30% less damage | The dance can run all floor | Density farmers | PARTIAL | S | 1 | LE Shield Barrage (remove a limit, take less damage) | Shadow: Flurry of the Dead -- extra strikes per arrival make kills near-certain; the dance may never end |
| DTH-SW-U-2 | Each arrival of your Danse Macabre spends 5 Fervour to make that strike a critical strike, while you have 5 to spend | The dance turns Fervour into certain critical strikes | Sword critical-strike builds | PARTIAL: Fervour spending exists (`SpendsAllFervour`, `STs.cpp:190`) and a next-hit-critical state exists (`next_hit_is_critical`, `CataclysmStatPipeline.cpp:167`, Slip); a spend per arrival is new | S | 2 | Original | Soul Collector: Turn of the Wheel -- every two arrivals take 1 second off other cooldowns |
| DTH-SW-U-3 | Your Danse Macabre keeps time: an arrival you call with a key press within 0.15 seconds of its beat deals 100% more damage | The dance rewards pressing on its rhythm | Sword players who like timing play | NEW: arrivals run on the `Interval` timer (Flicker, `STs.cpp:4851`); reading a key press against it is new | M | 2 | Original | - |
| DTH-SW-U-4 | Your minions dance with you: at each arrival one of your minions appears beside the enemy you struck | Army follows the dance | Necromancer-sword hybrids | NEW when proposed: nothing moved a minion with a flicker. BUILT 2026-12-19 as `movement_arrival_brings_a_minion` 1 (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: after each arrival's strike, the living minion nearest the caster that no arrival of this use has moved yet is put beside the enemy struck (`PlaceBeside`); when every one has been moved, the next arrival starts again from the nearest (ruled 2026-12-19). Minions only, not thralls. No strike is ordered. With no minion the arrival is what it was | M | 2 | Original | Necromancer: Mass Grave with Lit Fuse -- teleported minions near targets are detonation fuel |
| DTH-SW-U-5 | Your Danse Macabre reaches 16 meters and goes to the enemy with the most health first | Opens on the biggest target | Elite hunters | NEW | S | 3 | Original | Shadow: Deathmark -- the strongest is also marked |
| DTH-SW-U-6 | Each arrival of your Danse Macabre has 100% Necrosis chance against the struck enemy | Dance lays damage over time | Necrosis stackers | PARTIAL: Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). | S | 4 | Original | - |

Status notes: U-1 `DurationPer`/`MaxDuration` keys, no stat. U-2 `FinalHitPercent` (`STs.cpp:697`) on a Strike spin. U-6 `Ailment` on a movement (`LayTheRowsEffectsOn`, `STs.cpp:4509`) reaches the row's own key only. `repeat_skill` refuses Movement, so no "dance again".

### Wand

#### Death_Wand_Support -- Soul Snare (Support, Debuff)
What it does now: up to 6 enemies within 4 m of a point lose 15 Death resistance for 10 s; any that dies snared lets loose a wisp for 4 s.
Built: yes (`Effect=Shred`; `OnDeath=Rise; RisesAs=Wisp` `ST.cpp:2179`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-WND-P-1 | Enemies snared together by your Soul Snare are bound: 20% of the damage you deal to one is dealt to the others | The snare becomes a damage link | Single-target into pack | PARTIAL | M | 1 | Original | Soul Collector: Passed On -- shared damage can chain overkill |
| DTH-WND-P-2 | Every enemy that dies snared lets loose 2 wisps | More wisps per death | Swarm builds | PARTIAL | S | 3 | Original | - |
| DTH-WND-P-3 | Your Soul Snare drags every snared enemy 3 meters toward where you aimed | Snare gathers | Area casters | PARTIAL. BUILT in Death's slice 2 (#2882, 2026-12-05): `pull_toward_aim_metres` 3, scoped to Soul Snare. The point is the cast point, the aim clamped to Soul Snare's 14 m (`PullTowardAimPoint`) | S | 3 | Original | - |
| DTH-WND-P-4 | When a snared enemy dies, the snare passes to the nearest unsnared enemy within 6 meters | Snare keeps going | Pack clearers | PARTIAL | M | 2 | Original | - |
| DTH-WND-P-5 | Each snared enemy still alive when Soul Snare ends gives up a wisp that fights for you for 4 seconds | Wisps from survivors too | Bossing Necromancer | NEW | S | 2 | Original | - |
| DTH-WND-P-6 | Wisps from your Soul Snare burst when they expire, for 300% of their damage | Wisps end in a burst | Burst builds | PARTIAL | S | 3 | Original | - |
| DTH-WND-P-7 | Your Soul Snare holds up to 6 of the wisps it frees instead of letting them loose; using Soul Snare again releases every held wisp at once where you aim | Wisps are banked and spent as one volley | Wand Necromancers who time a burst | NEW: a wisp rises at once where the snared enemy dies (`OnDeath=Rise`, `ST.cpp:2179`); storing and releasing them is new. BUILT 2026-12-13 as `snare_banked_wisps_most` 6: a wisp is held rather than let loose, up to 6, the rest lost (ruled); the next use releases them all at the point aimed within 14 m, spread round it, and also snares, at its normal cost and cooldown (ruled); each wisp's 4 seconds start at the release, and each must find room for its reserve then (a judgement); the bank is held until the next use and emptied on leaving the floor (ruled), and its count shows beside Soul Snare's icon on the skill bar (ruled, required). The sentence gains "up to 6" from the ruling | M | 2 | Original | Necromancer: Strength in Numbers -- a banked volley arrives all at once |

Status notes: P-1 `Tether` (`BindTether`, `STs.cpp:1386`) binds enemies on a Projectile; damage sharing among them is new. P-2 `RisesAs` raises one. P-3 `ForcedMovement=Pull`. P-4 `OnDeath=SpreadDebuff` (one `OnDeath` value per row; this row states Rise). P-6 `CollapseBursts`. `zone_at_impact_seconds` also reaches it (Debuff, one zone per target, `STs.cpp:8221`) but is not proposed: too close to the shipped spells zone row.

#### Death_Wand_Heavy -- Hungering Soul (Heavy, Projectile)
What it does now: a soul lodges in an enemy with Necrosis; when the host dies it flies into the nearest enemy within 8 m, again and again; 2 Fervour per host.
Built: yes (`OnDeath=Leap`, `BuryInStruck` `STs.cpp:2409`; `CataclysmBuriedWeapon.cpp:229` pays `KillFervour`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-WND-H-1 | When its host dies, your Hungering Soul splits and flies into the 2 nearest enemies, up to 4 souls at once | One chain becomes a spreading tree | Pack clearers | PARTIAL when proposed. BUILT 2026-12-11 as `buried_weapon_split_hosts` 2 and `buried_weapon_most_at_once` 4 (the code 2026-12-10); a split splits again, unlike Fork | M | 1 | PoE Fork | Soul Collector: Spirit Volley -- each host kill also makes spirits; kills feed kills |
| DTH-WND-H-2 | Your Hungering Soul grows with each host it leaves dead: 20% more damage and 1 meter more reach for each | The chain gets stronger | Density farmers | PARTIAL | S | 2 | Carom in this game (scales per bounce) | - |
| DTH-WND-H-3 | When its host dies, your Hungering Soul bursts from it for 10% of the host's maximum health within 3 meters before it moves on | Each jump is also a blast | Clear-speed | PARTIAL | S | 3 | Original | Soul Collector: The Ferryman -- another max-health burst on the same death |
| DTH-WND-H-4 | With no enemy in reach, your Hungering Soul returns to you and lodges in the next enemy you hit | The soul never wastes | Boss and pack hybrids | NEW when proposed. BUILT 2026-12-16 as `projectile_soul_returns` 1 (the code 2026-12-14, #3374). A soul that strikes nobody, and one whose host dies with no living enemy within its 8 metres, comes back to the thrower at the soul's own speed and waits 10 seconds; the next blow the thrower lands in that time, from any skill, lodges it in what that blow struck, with Necrosis, and it goes on from there as before (ruled 2026-12-14; see `docs/DECISIONS.md`) | M | 2 | LE Shield Throw (return) | - |
| DTH-WND-H-5 | Your minions are ordered onto the enemy your Hungering Soul is lodged in | The soul marks a target | Wand-Necromancer | PARTIAL | S | 3 | Original | - |
| DTH-WND-H-6 | With no enemy in reach, your Hungering Soul rises as a wisp that fights for you for 6 seconds | End of chain gives a minion | Necromancer | PARTIAL | S | 3 | Original | - |
| DTH-WND-H-7 | Using Hungering Soul while a soul is lodged moves that soul to the enemy you aim at instead of loosing a new one | You steer the chain rather than wait for deaths | Wand players who choose which enemy dies next | PARTIAL: the lodged soul moves to a new host on a death (`LeapFromDying`, `CataclysmBuriedWeapon.cpp:179`); moving it on a press is new | S | 3 | Original | - |

Status notes: H-1 `CataclysmBuriedWeapon` hops to one nearest enemy; a split needs two buried copies. H-2 `ScalingSource=Bounce` (Carom, `STs.cpp:1518`) is read on glances, not on buried hops. H-3 `OnDeath=Burst` (`CataclysmWoundBurst.cpp:42`) and `OnDeath` holds one value (this row states Leap). H-5 `CommandStrike`. H-6 `RisesAs=Wisp` at the last host. H-7 end of flight is the first host (`STs.cpp:2479`).

#### Death_Wand_Special -- Restless Spirits (Special, Projectile rack)
What it does now: six spirits over 2 s, each at the nearest enemy within 12 m for 25% and Necrosis; 1 Fervour per kill.
Built: yes (rack: `Count=6; Interval=0.33`, `ThrowsRepeatedly` `STs.cpp:2075`; `TargetMode=Nearest` `STs.cpp:2129-2169`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-WND-S-1 | Each enemy your Restless Spirits kill lets loose another spirit, up to 12 a use | Kills extend the volley | Pack clearers | PARTIAL | M | 1 | TLI Web of Lightning | Soul Collector: Spirit Volley -- kills make spirits, spirits make kills, twice over |
| DTH-WND-S-2 | Your Restless Spirits turn to follow the enemy they were loosed at | Spirits home | Moving-target fights | NEW | M | 2 | LE Shield Throw (homes) | - |
| DTH-WND-S-3 | Your Restless Spirits circle you 3 meters out for 2 seconds before they seek an enemy, striking what they pass | Volley becomes a guard ring | Close-range casters | NEW | L | 2 | D4 Gravitational Aspect | - |
| DTH-WND-S-4 | Your Restless Spirits go to a different enemy each, nearest first, before any enemy is struck twice | Six spirits spread over six enemies | Wand players spreading Necrosis | PARTIAL: `TargetMode=All` already shares throws round the enemies in reach (`NextThrowTarget`, `STs.cpp:2129-2169`, None Spared); no stat changes a rack's `TargetMode` | S | 4 | Original | - |
| DTH-WND-S-5 | Your Restless Spirits are loosed all at once in a ring around you | Rack becomes a nova | Surrounded casters | NEW when proposed. BUILT 2026-12-12 as `projectile_ring_at_once` 1: the rack's spirits fly straight out, round the circle | S | 3 | Original | - |
| DTH-WND-S-6 | Hold Restless Spirits to keep loosing a spirit every 0.33 seconds, up to 6 seconds, costing 4 mana each | Rack becomes a channel | Channel builds | NEW | M | 2 | TLI Freezing Point (cast-type change) | Soul Collector: The Third Vow threshold (no mana at 60 Fervour) makes the channel free |
| DTH-WND-S-7 | A spirit that strikes an enemy already given Necrosis by your Restless Spirits deals the rest of that Necrosis at once | Repeat hits cash in | Necrosis burst | PARTIAL | S | 2 | Original | - |

Status notes: S-1 rack `Count` is fixed (`STs.cpp:2075`). S-4 `TargetMode` offers All/Nearest/Furthest (`STs.cpp:2129-2169`); "most health" is a new value. S-7 `ailment_detonates_when_reapplied` exists as an ailment stat, not scoped to a skill. Ricochets already reach the rack (`STs.cpp:2228`), so no bounce proposal.

#### Death_Wand_Movement -- Grave Return (Movement, Recall)
What it does now: leaves a shade; within 8 s you may return to it from within 14 m; arrival bursts, throwing enemies within 3 m back 3 m and exploding your minions there.
Built: yes (Recall mode `STs.cpp:4553, 4743, 4991`; `bDetonates`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-WND-M-1 | The shade of your Grave Return repeats each skill you use within 6 meters of it, at 30% of its damage | A second caster you place | Caster builds | NEW | L | 1 | Original | Shadow: Afterimage / Necromancer: The Horde Ascendant -- more copies of every cast |
| DTH-WND-M-2 | When you return, every minion of yours within 20 meters returns with you and stands around the shade | Army comes along, then explodes | Detonation Necromancer | NEW | M | 2 | Original | Necromancer: Mass Grave + Last Breath -- the whole army packed and detonated |
| DTH-WND-M-3 | Returning leaves a new shade where you were, so you may return again within 8 seconds | Ping-pong between two points | Kiting casters | NEW when proposed. BUILT 2026-12-14 as `movement_return_leaves_a_mark` 1 (the code the same day, #3360) | M | 2 | LE Volatile Reversal: Future Focus | Shadow: Twin Step -- adds more uses |
| DTH-WND-M-4 | Every enemy within 5 meters of the shade of your Grave Return turns on it; Bosses are not fooled | The shade is a decoy | Defensive casters | PARTIAL | S | 3 | Original | - |
| DTH-WND-M-5 | If you do not return, the shade bursts when it expires, dealing 300% weapon damage within 5 meters | A placed bomb | Burst builds | NEW | S | 3 | Original | - |
| DTH-WND-M-6 | When you return to your Grave Return's shade, every enemy within 4 meters of where you left is dragged with you and dropped around the shade, inside its arrival burst | The escape becomes a way to carry a pack into the burst and the minions exploding there | Minion players who stack explosions at the shade | PARTIAL when proposed: the Recall arrival exists (`CataclysmSkillTemplates.cpp:4743`) and so does a `Drag` forced movement (`CataclysmSkillTemplate.cpp:4230`); moving enemies with a recall is new. BUILT 2026-12-14 as `movement_return_carries_metres` 4 (the code the same day, #3360) | M | 2 | Original | - |

Status notes: M-4 `Taunts` on a minion (Effigy). M-6 `Ailment`/`Effect` keys on a movement (`LayTheRowsEffectsOn`, `STs.cpp:4509`). Not checked: whether `zone_at_impact_seconds` reaches a Recall arrival, so no zone proposal.

#### Death_Wand_Ultimate -- Requiem (Ultimate, Strike)
What it does now: spends all Fervour; a 14 m wave for 400%, 1% more per Fervour spent to 1100%, Cripples 40% for 6 s.
Built: yes (`bSpendsAllFervour` `STs.cpp:190`; `ScalingSource=FervourSpent` `ST.cpp:2696-2851`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-WND-U-1 | Your Requiem echoes twice more, 1 second apart, each echo dealing 50% less damage and spending nothing | One wave becomes three | Ultimate builds | PARTIAL | M | 1 | D4 Blood-bathed (echo at less damage) | Soul Collector: Soul Furnace -- fires on the first spend only, which is correct; check echoes do not spend |
| DTH-WND-U-2 | Your Requiem rolls out as a ring that travels 20 meters over 1 second, striking each enemy once as it passes | Instant blast becomes an expanding wave | Wide clear | NEW when proposed. BUILT 2026-12-14 as `strike_rolls_out_as_a_ring` 1 (the code the same day, #3360) | M | 2 | Original | - |
| DTH-WND-U-3 | Every enemy your Requiem kills gives back 2 of the Fervour it spent | Kills refill the bar | Fervour loop builds | PARTIAL | S | 2 | Original | Soul Collector: Turn of the Wheel / Feast -- spend refunds then re-spend |
| DTH-WND-U-4 | Your Requiem also spends your minions: each one within 14 meters is destroyed and counts as 10 Fervour spent | The army is sung away into the wave | Wand Necromancers who end fights in one blow | PARTIAL: `ScalingSource=FervourSpent` scales the wave (`ST.cpp:2696-2851`) and `DetonatesOwnMinions` destroys minions in an area (`ST.cpp:2191-2310`); counting them as spent is new | M | 2 | Original | Necromancer: Last Breath -- if this counts as a detonation, each gives back twice its reserve |
| DTH-WND-U-5 | Your Requiem spends only half your Fervour, and its damage rises 2% for each Fervour spent rather than 1% | Keep half, same scale | Fervour holders | PARTIAL | S | 2 | Original | Soul Collector: Heavy Urn / Death Made Flesh -- keeping Fervour keeps their bonus |
| DTH-WND-U-6 | Enemies your Requiem Cripples lose track of you while they are more than 6 meters from you, for the Cripple's 6 seconds | The ultimate doubles as a way out | Wand casters who need to reset a fight | NEW: no row makes an enemy forget its target; a taunt sets one (`UCataclysmTaunt::ApplyTaunt`, `CataclysmTaunt.h:61`) but nothing clears one | M | 3 | Original | - |
| DTH-WND-U-7 | Hold Requiem to keep singing: each second it rolls out a wave for 100% weapon damage and spends 10 Fervour, 1% more for each Fervour spent so far, until you let go or run out | The one-shot spend becomes a held channel | Wand Necromancers with large Fervour pools | NEW: Requiem spends all at once (`SpendsAllFervour`, `STs.cpp:190`); a timed repeat exists on Strikes (`STs.cpp:329-368`), repeating while held is new | M | 2 | TLI Blizzard: Freezing Point (the cast type changes) | Soul Collector: Soul Furnace -- each second's spend of 10 fires it |

Status notes: U-1 `Duration`/`Interval` repeat pulses on a Strike (`STs.cpp:355-375`); the shipped "ultimate applies twice" row is `repeat_skill`, which casts it again with a full spend question (`STs.cpp:190`, `bFreeRepeat`). U-3 `KillFervour` on a Strike. U-4 `ForcedMovement=Pull`. U-5 `MoreDamagePer` and the spend amount, no stat. U-6 `OnDeath=Rise` (Requiem lays Cripple, so `Applied > 0` holds).

### Whip

#### Death_Whip_Support -- Death Grip (Support, SelfBuff)
What it does now: for 6 s every blow drags what it hits 1 m toward you; a repeat drag within 5 s on the same enemy goes half as far.
Built: yes (`EveryBlow` with `ForcedMovement=Pull`, `STs.cpp:3539`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-WHP-P-1 | While Death Grip lasts, every enemy within 4 meters of the one you hit is dragged or thrown with it, half as far | Single drags become group drags | Melee clearers | NEW | S | 2 | Original | - |
| DTH-WHP-P-2 | While Death Grip lasts, an enemy your blows move to within 1.5 meters of you is Pinned there until Death Grip ends | Pull becomes a hold | Control melee | PARTIAL | S | 2 | Original | - |
| DTH-WHP-P-3 | While Death Grip lasts, your blows drag what they hit toward your nearest minion instead of you | Feeds enemies to the army | Whip-Necromancer | NEW. LOCKED OUT 2026-12-19 by DTH-WHP-P-6 (ruled by the coordinating session): both set where Death Grip's blows move what they hit | S | 2 | Original | - |
| DTH-WHP-P-4 | While Death Grip lasts, an enemy dragged or thrown into another enemy deals 50% weapon damage to both | Drags become collisions | Crowd fighters | NEW | M | 2 | Original | - |
| DTH-WHP-P-5 | While Death Grip lasts, repeat drags or throws on an enemy do not go half as far; instead each one rolls 100% Necrosis chance on it | Repeat drags stack damage | Necrosis stackers | PARTIAL: Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | S | 3 | Original | - |
| DTH-WHP-P-6 | While Death Grip lasts, your blows throw what they hit 1 meter away instead, each throw within 5 seconds of the last on the same enemy going half as far, and an enemy thrown into a wall or obstacle takes 100% weapon damage | Reverse grip for wall play | Positioning players | PARTIAL when proposed. BUILT 2026-12-19 as `blows_throw_instead_of_drag_metres` 1 and `thrown_into_wall_damage_percent` 100 on the same row (the code 2026-12-19); its workbook row was written 2026-12-19 by `tools/apply_code_built_rows_batch10_2026_12_19.py`: each landed blow while Death Grip lasts knocks the enemy 1 m directly away from the caster instead of dragging it, through the shared rule that halves each displacement within 5 seconds of the last on that enemy; one stopped short by a wall, a pillar, a blocking body or ground too steep takes one 100% weapon damage hit | S | 3 | Original | - |

Status notes: P-2 `ForcedMovement=Pin` with a distance check. P-5 `EveryBlow` + `Ailment`. P-6 `Knockback` + `WallImpactPercent` (`ST.cpp:4152, 4176`).

#### Death_Whip_Heavy -- Soul Lash (Heavy, Strike)
What it does now: a 45 degree cone to 5 m gives Necrosis and drags 2 m toward you.
Built: yes (Strike with `ForcedMovement=Pull; ForcedMovementDistance=2`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-WHP-H-1 | Your Soul Lash tears a wisp out of each enemy it strikes that already has Necrosis; each wisp fights for you for 4 seconds | Repeat lashes summon | Whip-Necromancer | NEW | M | 1 | Original | Necromancer: Strength in Numbers -- many wisps; Fervour reserve is the cap |
| DTH-WHP-H-2 | Your Soul Lash drags you to the farthest enemy it struck instead of dragging them to you | Lash becomes a grapple | Mobile melee | PARTIAL when proposed: the lash's `Pull` existed and a move to a struck enemy did not. BUILT 2026-12-14 as `strike_pulls_you_to_farthest` 1 (the code the same day, #3360). Since 2026-12-21 the drag ends before a chasm | M | 2 | Original | - |
| DTH-WHP-H-3 | Your Soul Lash cracks in 3 cones, 45 degrees apart, each dealing 30% less damage | One cone becomes a fan | Pack clearers | NEW | M | 3 | PoE GMP (spread at less damage) | - |
| DTH-WHP-H-4 | Your Soul Lash reaches 9 meters, and enemies beyond 5 meters are dragged all the way to you | Long lash pulls the back row | Melee into casters | PARTIAL | S | 3 | Original | - |
| DTH-WHP-H-5 | Your Soul Lash cracks a second time if it struck 3 or more enemies | Crowds earn a repeat | Pack clearers | PARTIAL | S | 3 | D4 Blood-bathed (repeat) | - |
| DTH-WHP-H-6 | Your Soul Lash piles every enemy it strikes at one point 1 meter in front of you and knocks them down for 1 second | Gathers into one stack | Area combo builds | PARTIAL | S | 3 | Original | - |
| DTH-WHP-H-7 | Your Soul Lash tears your Necrosis out of the first enemy it strikes and lays one twice as strong as the lash's own on the nearest other enemy within 4 meters | Necrosis is moved and grown rather than added | Whip Necrosis stackers | NEW when proposed. BUILT 2026-12-21 as `strike_moves_necrosis_metres` 4 (the code 2026-12-21); its workbook row was written 2026-12-22 by `tools/apply_code_built_rows_batch14_2026_12_22.py`. The sentence read "Your Soul Lash tears the Necrosis out of the first enemy it strikes and lays it, doubled, on the nearest other enemy within 4 meters" when proposed. The one laid is always twice the lash's own strength, never twice what was torn out. The lash then lays its own on the first enemy as before; with no other enemy within 4 meters nothing is torn out (2026-12-21) | S | 3 | Original | - |

Status notes: H-2 Grapple movement (`PassesThroughEnemies`, Movement shape) exists; a Strike that moves you does not. H-4 `melee_reach_centimetres` lengthens a non-area Strike (Soul Lash has no `Type.AOE` tag), and a distance-dependent pull is new. H-5 `repeat_skill` exists; the condition set has `enemies_hit_at_most` and no "at least". H-6 `ForcedMovement=Pull, Knockdown` (Last Toll states both).

#### Death_Whip_Special -- Gallows Chain (Special, Projectile)
What it does now: a chain at the first enemy within 14 m hauls it to your feet, Crippled 30% for 3 s.
Built: yes (projectile with `ForcedMovement=Pull; ForcedMovementDistance=12`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-WHP-S-1 | Your Gallows Chain binds the enemy it hooks to the 2 nearest enemies within 6 meters, and hauls all three to your feet | One haul becomes three | Pack pullers | PARTIAL | M | 1 | Original | - |
| DTH-WHP-S-2 | Your Gallows Chain hangs the enemy it hooks 1.5 meters off the ground for 2 seconds, Pinned and unable to attack | Pull becomes a hanging | Single-target control | PARTIAL | S | 3 | Original | - |
| DTH-WHP-S-3 | Your Gallows Chain stays fastened to the enemy for 4 seconds: using it again in that time hauls that enemy again, wherever it has gone | One hook, two hauls | Whip players who move one enemy twice | PARTIAL: a line binding an enemy exists (`Tether`, `BindTether` `STs.cpp:1382-1423`); a second haul along it is new | S | 3 | Original | - |
| DTH-WHP-S-4 | The enemy your Gallows Chain hauls drags every enemy it passes 3 meters with it | The haul sweeps a lane | Melee clearers | NEW | M | 2 | Original | - |
| DTH-WHP-S-5 | Hold the key and your Gallows Chain hauls you to the enemy instead | Chain doubles as a grapple | Mobile melee | NEW | M | 2 | Original | - |
| DTH-WHP-S-6 | Your Gallows Chain is swung once around you instead of thrown: it hooks every enemy within 6 meters with 100% Cripple chance and hauls each to your feet, but its cooldown is 4 seconds | A single hook becomes a ring that gathers the pack | Whip players who group everything before a big hit | NEW: Gallows Chain is a projectile; a 360 degree Strike with a pull exists on Last Toll (`Angle=360`, `ForcedMovement=Pull`, `ST.cpp:4217`), turning this skill into one is new. Chance: the ailment's `_chance` stat with the skill's tags (`CataclysmAilments.cpp:234-295`). BUILT 2026-12-13 as `projectile_swung_around_metres` 6, `skill_cooldown_seconds` 4 and a tag row making it a point-blank melee skill rather than a ranged projectile: nothing is thrown; every enemy within 6 m, widened by area of effect, is struck once, Crippled and pulled to the user, and the circle is drawn for half a second; the new `skill_cooldown_seconds` sets the one skill's base cooldown before cooldown recovery applies; with DTH-WHP-S-7 also worn the swing wins (ruled) | M | 2 | WAR-SHD-H-1 (the delivery changes) | - |
| DTH-WHP-S-7 | Your Gallows Chain hooks the farthest enemy within 14 meters instead of the first, passing over the others | The chain picks the back row | Whip players dragging casters out | PARTIAL when proposed. BUILT 2026-12-12 as `projectile_hooks_furthest` 1: the chain strikes only the farthest enemy within its range in a 30 degree cone toward the aim, passing through the others and turning toward it if it moves; with none in the cone it flies as before | S | 3 | Original | - |

Status notes: S-1 `Tether` binds N enemies on a Projectile (`BindTether`, `STs.cpp:1386-1423`); hauling all of them is new. S-2 `ForcedMovement=Launch`/`Pin`. S-3 `ForcedMovement=Knockdown` with a pull distance past the caster. Ricochets and +projectile already reach it from the shipped rows; I did not check whether the Pull rides each glance.

#### Death_Whip_Movement -- Soul Herd (Movement, Leap)
What it does now: leap up to 12 m; on landing drag every enemy within 6 m 3 m toward you.
Built: yes (Leap with `ForcedMovement=Pull`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-WHP-M-1 | Your Soul Herd drags every enemy within 6 meters of where you leave along with you to where you land | Move a pack to a new place | Grouping builds | NEW when proposed: no leap moved enemies with it; Grave Return's carry (`movement_return_carries_metres`) was built the same day for a return. BUILT 2026-12-14 as `movement_leap_carries_metres` 6 (the code the same day, #3363) | M | 1 | Original | - |
| DTH-WHP-M-2 | Your Soul Herd raises a ring of bone 6 meters across around where you land for 4 seconds; enemies inside cannot leave | Landing pens the pack | Melee Necromancer | PARTIAL | M | 2 | Original | - |
| DTH-WHP-M-3 | Every enemy your Soul Herd drags is struck as it arrives for 100% weapon damage, 30% more for each other enemy dragged | The crack becomes a hit that scales with the herd | Density players | NEW | S | 2 | Original | - |
| DTH-WHP-M-4 | Your Soul Herd drags every enemy within 6 meters of where you land 3 meters toward where you leapt from, not toward you | You herd the pack back toward your army | Whip Necromancers who herd into their minions | PARTIAL: `ForcedMovement=Pull` pulls toward the caster (`ApplyForcedMovementTo`, `ST.cpp:4217`); toward a point is new | S | 3 | Original | - |
| DTH-WHP-M-5 | Your Soul Herd rolls 100% Necrosis chance on every enemy it drags | Landing lays damage over time | Necrosis stackers | PARTIAL: Chance with no blow: chances roll only on a landed blow (`UCataclysmAilments::RollOnLandedBlow`, `CataclysmAilments.cpp:437-446`). Needs the groundwork step. | S | 4 | Original | - |
| DTH-WHP-M-6 | Your Soul Herd drags only enemies that have Necrosis, but drags them 6 meters | Only marked enemies are herded, twice as far | Whip players who mark with Soul Lash first | PARTIAL: `target_carries_necrosis` is a condition (`CataclysmStatPipeline.cpp:180`); `ForcedMovementDistance` is a row key with no stat | S | 4 | Original | - |

Status notes: M-2 `Terrain=Wall` exists as a line (`LeaveTerrainAlong`, `ST.cpp:4526`); a ring is new geometry. M-4 `ForcedMovement=Pull, Knockdown` (Last Toll states both). M-5 `Ailment` on a movement (`LayTheRowsEffectsOn`, `STs.cpp:4509`).

#### Death_Whip_Ultimate -- Last Toll (Ultimate, Strike)
What it does now: a 12 m ring; every enemy caught is dragged to your feet for 350%, Necrosis, knocked down 1.5 s; 5 Fervour per kill.
Built: yes (Strike, `Angle=360`; `ForcedMovement=Pull, Knockdown`; `KillFervour`).

| ID | Enchantment (player sentence) | What changes in play | Who chases it | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| DTH-WHP-U-1 | Every enemy your Last Toll kills rises as a husk that fights for you for 8 seconds and turns the enemies around it on itself | The ultimate raises a guard | Necromancer | PARTIAL | M | 1 | Original | - |
| DTH-WHP-U-2 | Your Last Toll tolls 3 times over 3 seconds, each ring 4 meters narrower and 50% less damage than the last | One ring becomes three | Ultimate builds | PARTIAL | M | 2 | D4 Blood-bathed (echo at less damage) | - |
| DTH-WHP-U-3 | Your Last Toll throws everything it caught 8 meters back out after the blow, knocked down | Gather, hit, scatter | Positioning players | PARTIAL | M | 3 | Original | - |
| DTH-WHP-U-4 | Your Last Toll drags the enemies it catches one at a time, nearest first, over 2 seconds, striking each for 350% as it reaches your feet | One blow becomes a quick sequence of hauls | Whip players who knock down a pack one by one | NEW when proposed: the strike resolved every enemy at once. BUILT 2026-12-19 as `strike_hauls_one_at_a_time_seconds` 2 (the code 2026-12-19); its workbook row was written 2026-12-20 by `tools/apply_code_built_rows_batch11_2026_12_20.py`: the swing strikes nobody at once; the enemies it caught are taken nearest the caster first, one every 2 seconds divided by their number, each struck once for the use's own figure with everything its blow carries, Last Toll's pull to the caster's feet included. An enemy the pull refuses or moves short is still struck once when its turn comes, where it then stands; no boss exception, as the pull has none (ruled 2026-12-19). One dead before its turn is skipped, and the turns after it keep their times (ruled 2026-12-19). The use runs until the last turn and a hit does not interrupt it | M | 3 | Original | - |
| DTH-WHP-U-5 | Your Last Toll piles everything it caught at one point 4 meters in front of you, and the pile bursts for 10% of their combined maximum health | Pile becomes a bomb | Burst builds | NEW | M | 2 | Original | Soul Collector: The Ferryman -- a second max-health burst; check combined-health scaling |
| DTH-WHP-U-6 | Your Last Toll can be centred on a point up to 12 meters away: everything in the ring is dragged to that point, and you with it | Pull the pack and yourself to a chosen spot | Whip players who choose where the fight happens | NEW: the ring is centred on the caster (`CastOrigin`, `STs.cpp:295`); a ring at the aim that also moves you is new | M | 3 | Original | - |
| DTH-WHP-U-7 | Your Last Toll leaves a patch of grave-cold 3 meters across at your feet, where it piled everything, for 3-5 seconds | A zone on the pile | Stand-and-fight | EXISTS: zone_at_impact_seconds. BUILT in Death's slice 1 (#2882, 2026-12-05), reworded as Gravebell's, the coordinating session's judgement | S | 4 | Original | - |

Status notes: U-1 `OnDeath=Rise` + `Taunts`; Last Toll lays no `Effect`, so `Applied > 0` (`ST.cpp:2179`) does not hold today. U-2 `Duration`/`Interval` repeat pulses on a Strike (`STs.cpp:355-375`). U-3 two forced movements in sequence. U-4 `repeat_skill` with a kill-count condition that does not exist. U-7 a Strike's zone is at the caster's feet (`STs.cpp:295`), which is where Last Toll piles the enemies.

# Void

**Approved by the owner, 2026-12-23:** "void enchantments looks good", of all 59 lines below, none of them changed. They read
the lines with three questions, each with a recommendation, and changed none of the three.

**What is different from the three classes above.** These are 59 lines the owner approved, not a pool to choose from: one or
two for each of the 41 skills of the Void's eight weapons and two for its aura, Feeding Dark. So each is meant to be built.
Undertow, Ysolde's aura, has none, because no player has it. They are in none of the counts under "Summary" and in none of the
stories at the end. One table stands for each weapon, with the skill named in the row.

**Every number is a first guess**, and some percentages become a range when their line is built. "Splinter" is the Void
Splinter: for 4 seconds the enemy loses 1% of its current health every second. "Drag" follows the owner's rule: the same enemy
dragged again within 5 seconds goes half as far.

**Notes on status.** Read in the code at origin/development `db75884da`, 2026-12-23. The status words are those defined near the
top. **A line reaches a player only when its look is in the game.** Until then its row in the design workbook is marked `yes` under
"Waits For Its Look", and no drop rolls it, no dismantling teaches it and no forge offers it. How each skill is meant to look
was approved the same day. **Research was thin:** one page about Diablo III's Black Hole could be read, and the sites tried for Last Epoch and
Diablo IV refused or did not load. Every line with the source "Original" is a judgement.

### Greatsword

| ID | Enchantment (player sentence) | Skill | Remark | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| VOI-GS-P-1 | When Swallowed Light ends, what is left in its store bursts out: every enemy within 6 meters takes that much damage | Swallowed Light (Support) | - | PARTIAL when proposed: an end-of-skill strike exists (smite_nearby); it must read the store instead of weapon damage. The store's own cap, twice weapon damage, is the limit. BUILT 2026-12-23 as `store_bursts_at_end_within_metres` 6 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. However it ends, but not by your death. Each enemy takes the whole of what is left. It is not a hit | S | 3 | Original | - |
| VOI-GS-P-2 | While Swallowed Light lasts, it also swallows an enemy projectile that comes within 3 meters of you, at most one each second: it does not hit you, and 40% of its damage goes into the store | Swallowed Light (Support) | - | PARTIAL when proposed: buff_catches_projectiles_metres (Coil of Embers) catches shots; new: once a second, and into the store instead of thrown back. BUILT 2026-12-23 as `buff_swallows_a_shot_within_metres` 3 and `buff_swallowed_shot_stores_percent` 40 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The nearest one in reach. Its damage is what it was sent with, before your armor. It is swallowed with a full store too | S | 2 | Diablo III, Black Hole (absorbs projectiles) | - |
| VOI-GS-H-1 | Within 2 seconds after your movement skill ends, Erasure sweeps a full circle around you | Erasure (Heavy) | - | EXISTS when proposed: melee_arc_full_circle with the condition seconds_after_movement_skill_ends = 2, as Reaping Arc's row has it with 1. BUILT 2026-12-23 as `melee_arc_full_circle` 1, written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The arc is read when the swing connects, not when the key is pressed, so the wind-up uses part of the 2 s | S | 4 | Original | - |
| VOI-GS-H-2 | Erasure's cut stays in the air for 2 seconds where you made it: each enemy that comes into it takes 50% of the swing's damage, once | Erasure (Heavy) | Good with everything that drags | NEW when proposed: an arc that stands and strikes whoever enters, once each. BUILT 2026-12-23 as `strike_stays_seconds` 2 and `strike_stays_percent` 50 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The cut is the area the swing swept. An enemy that stands in it as you swing has not come into it | M | 2 | Original | - |
| VOI-GS-U-1 | Collapse leaves a hole at your feet for 4 seconds that draws every enemy within 8 meters toward it at 2 meters a second | Collapse (Ultimate) | - | PARTIAL when proposed: the pulling ground exists as a parameter (GroundPullSpeed); new: a row that gives it to a skill with no ground of its own, without damage. BUILT 2026-12-23 as `leaves_a_hole_seconds` 4 and `hole_draws_within_metres` 8 and `hole_draws_metres_per_second` 2 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The hole deals no damage. It stands where the strike fell: at its user's feet, for a gadget the gadget, for a trap the place of the enemy that set it off. With the Singularity's Heaviest Body it is at the strongest enemy | S | 3 | Original | - |
| VOI-GS-M-1 | If Fall Inward drags at least 4 enemies, it is ready again at once, at most twice in a row | Fall Inward (Movement) | - | NEW when proposed: count of enemies dragged by one use, then the existing cooldown reset. BUILT 2026-12-23 as `movement_ready_again_dragging` 4 and `movement_ready_again_times` 2 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. An enemy the landing kills counts as dragged. A use that drags fewer starts the count again, and so does one made after the skill's own cooldown would have run out. The mana is paid each time. A gadget's or a trap's copy does not count | S | 2 | Original | - |
| VOI-GS-S-1 | Dark Star drags enemies to its own center instead of toward you | Dark Star (Special) | - | PARTIAL when proposed: PullsToLandingPoint does this, but is refused for a skill with a Speed; new: a row stat, and the point where the sphere burst. BUILT 2026-12-23 as `pulls_to_where_it_bursts` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. It drags the whole way to the center; the 3 meters of the skill's own text are "toward you", which this replaces | S | 4 | Original | - |
| VOI-GS-S-2 | Dark Star hangs at its point for 3 seconds before it bursts, and draws every enemy within 5 meters toward it at 1.5 meters a second | Dark Star (Special) | - | NEW when proposed: a delay between arrival and burst, with pulling ground under it. BUILT 2026-12-23 as `hangs_before_it_bursts_seconds` 3 and `hole_draws_within_metres` 5 and `hole_draws_metres_per_second` 1.5 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. It hangs where it stops, which is its point unless an enemy or a wall stops it sooner. The skill's use is over as the star leaves the hand, so its 1.9 second cooldown is not lengthened and two stars can hang at once | M | 2 | Original | - |

### Dagger

| ID | Enchantment (player sentence) | Skill | Remark | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| VOI-DAG-P-1 | If an enemy dies before Hollow Edge's second hit reaches it, that hit lands on the nearest enemy within 6 meters instead | Hollow Edge (Support) | - | PARTIAL when proposed: HoldAnEchoOfThisHit keeps the target; new: another target when that one is dead. BUILT 2026-12-23 as `hits_again_passes_on_within_metres` 6 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Measured from where the dead enemy was last seen alive, when the second hit is due | S | 3 | Original | - |
| VOI-DAG-H-1 | Absent Cut also cuts up to 8 splintered enemies within 6 meters of you, for 40% of its damage each. The bonus from behind counts only for the stab | Absent Cut (Heavy) | You splinter many first, then stab one | NEW when proposed: a second strike on enemies carrying a Void Splinter; it lays no new splinter. BUILT 2026-12-23 as `strike_also_cuts_splintered_most` 8 and `strike_also_cuts_splintered_within_metres` 6 and `strike_also_cuts_splintered_percent` 40 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The nearest first, whoever laid the splinter, and not whom the stab struck. A cut lays no new splinter. What the use spent or bought counts for the cuts as for the stab | S | 2 | Original | - |
| VOI-DAG-U-1 | If the enemy you cut your way out of dies, you step at once into the nearest enemy within 6 meters and come out of it for 400%, up to 2 more times | Under Its Skin (Ultimate) | - | NEW when proposed: the inside move repeated with no hold; three exits at most. BUILT 2026-12-23 as `inside_steps_on_within_metres` 6 and `inside_steps_on_percent` 400 and `inside_steps_on_times` 2 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Coming out of the next one strikes that enemy alone. One that dies while you are inside it counts too | M | 2 | Original | - |
| VOI-DAG-U-2 | While you are inside an enemy, it walks where you aim and attacks other enemies, and you can stay up to 4 seconds. The damage still stops growing after 2 seconds. A Boss does not obey | Under Its Skin (Ultimate) | Approved with the question whether you should steer it at all: yes, built last | NEW when proposed: the enemy's own movement and attacks under the player's aim. The largest piece of work on the page. BUILT 2026-12-23 as `inside_stay_seconds` 4 and `inside_host_obeys` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. It attacks the enemy nearest your aim, within 3 meters of it | L | 1 | Original | - |
| VOI-DAG-M-1 | Each enemy Slip Out kills adds 3 meters to the run, up to 28 meters | Slip Out (Movement) | - | EXISTS when proposed: charge_extends_per_kill_metres (Pale Rider); the limit of 28 meters is fixed in the code. Slip Out is a walked charge, which is what the reader asks for, and it lengthens the untargetable time too. BUILT 2026-12-23 as `charge_extends_per_kill_metres` 3, written by `tools/apply_void_skill_enchantments_2026_12_23.py` | S | 3 | Original | - |
| VOI-DAG-S-1 | Within 4 seconds you may use Trade Places again to trade back with the same enemy, striking it a second time | Trade Places (Special) | - | PARTIAL when proposed: movement_returns_within_seconds works for leaps only; new for a swap, and it must remember the enemy. BUILT 2026-12-23 with `movement_returns_within_seconds` 4 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. From wherever the two stand then, and only while the enemy is within the skill's reach and in sight. The second press is free | M | 3 | Original | - |
| VOI-DAG-S-2 | For 3 seconds after you trade places, every enemy within 8 meters of the place you left attacks the enemy that now stands there. A Boss does not | Trade Places (Special) | A Boss cannot be traded with | PARTIAL when proposed: the order to attack one enemy exists (Mob Rule in the Avatar of Madness's tree); new: given by the swap. Bosses do not follow it, as there. BUILT 2026-12-23 as `swap_sets_on_partner_seconds` 3 and `swap_sets_on_partner_within_metres` 8 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The enemy they attack fights back. A trade back does the same | S | 2 | Original | - |

### Spear

| ID | Enchantment (player sentence) | Skill | Remark | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| VOI-SPR-P-1 | While Long Dark lasts, each hit on an enemy within 5 meters throws it 3 meters away from you. Each throw within 5 seconds of the last on the same enemy goes half as far | Long Dark (Support) | - | PARTIAL when proposed: blows_throw_instead_of_drag_metres exists only for a buff whose every blow already drags (EveryBlow); new: for one without, and only within 5 meters. BUILT 2026-12-23 as `buff_blows_throw_the_near_within_metres` 5 and `buff_blows_throw_the_near_metres` 3 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Measured from you to the enemy's middle | S | 3 | Original | - |
| VOI-SPR-H-1 | Lance of Nothing turns at its end and comes back to you, striking everything again and still counting the enemies it has struck | Lance of Nothing (Heavy) | The limit of 100% more damage stays | EXISTS when proposed: shape_returns. The shot forgets whom it struck when it turns, but keeps its count; the count stops at 5 enemies = 100%. BUILT 2026-12-23 as `shape_returns` 1, written by `tools/apply_void_skill_enchantments_2026_12_23.py` | S | 2 | Original | - |
| VOI-SPR-H-2 | While your Axis stands, each Lance of Nothing also goes out from it, in the direction you aim, for 50% of its damage | Lance of Nothing (Heavy) | - | PARTIAL when proposed: a shot can already start from a gadget (projectile_fired_from_a_gadget); new: from Axis's ground, and a second one beside the first. BUILT 2026-12-23 as `projectile_also_from_own_ground_percent` 50 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. An enemy that both lines reach is struck by both | S | 3 | Original | - |
| VOI-SPR-U-1 | Use Axis again while the spear stands to pull it back to your hand: every enemy within 8 meters of it is dragged along to you and struck for 150% weapon damage, and the pull ends. A Boss is struck, not dragged | Axis (Ultimate) | - | NEW when proposed: a second press that ends the ground, then a pull along the line. Skills with a second press exist (Soul Lance's recall). BUILT 2026-12-23 as `ground_recalled_within_metres` 8 and `ground_recalled_percent` 150 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Not an Axis that a gadget or a trap throws. The second press costs nothing and starts no cooldown | M | 2 | Original | - |
| VOI-SPR-M-1 | Vanishing Point drags the enemies it strikes to where you arrive, not to where you left | Vanishing Point (Movement) | It becomes an attack instead of an escape | PARTIAL when proposed: PullsThisUseToward holds the start; new: a row stat that puts the arrival there. BUILT 2026-12-23 as `pulls_to_its_arrival` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py` | S | 4 | Original | - |
| VOI-SPR-S-1 | Anchor takes hold of the farthest enemy within 14 meters instead of the first, passing over the others | Anchor (Special) | - | EXISTS when proposed: projectile_hooks_furthest (Gallows Chain); the drag of the neighbours happens at the enemy it strikes. BUILT 2026-12-23 as `projectile_hooks_furthest` 1, written by `tools/apply_void_skill_enchantments_2026_12_23.py` | S | 4 | Original | - |
| VOI-SPR-S-2 | When the enemy Anchor holds dies, the spear flies on to the nearest enemy within 8 meters and holds it for 2 seconds, up to 3 more times | Anchor (Special) | - | NEW when proposed: a watch on the held enemy's death. The soul that splits to new hosts (Hungering Soul) is the nearest model. BUILT 2026-12-23 as `pin_flies_on_within_metres` 8 and `pin_flies_on_times` 3 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. An enemy that the throw itself kills sends it on too. It only holds the next one and strikes nobody | M | 2 | Original | - |

### Fist

| ID | Enchantment (player sentence) | Skill | Remark | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| VOI-FST-P-1 | When Appetite kills an enemy, the health it still had is dealt as damage to the nearest other enemy within 4 meters | Appetite (Support) | That damage can bring the next one below 10%, but it is not a hit and does not set off Appetite | PARTIAL when proposed: KillIfLeftBelow knows the health left; new: deal it to one neighbour, not as a hit, so nothing can go round in a circle. BUILT 2026-12-23 as `kill_below_passes_health_within_metres` 4 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Measured from the enemy it killed. It is not a hit | S | 2 | Original | - |
| VOI-FST-H-1 | Used on an enemy within 2 meters of you, Beckon throws it 5 meters toward your aim instead. Each enemy it lands on takes 50% of the hit and is knocked back as well | Beckon (Heavy) | Far away it pulls, close by it throws | PARTIAL when proposed: knockback_throws_into_others_percent and strike_knockback_toward_aim_degrees exist; new: the change from pull to throw by distance. BUILT 2026-12-23 as `strike_throws_the_near_within_metres` 2 and `strike_throws_the_near_metres` 5, with `knockback_throws_into_others_percent` 50 and with `strike_knockback_toward_aim_degrees` 180 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The 2 meters are to the enemy's near edge. Those it lands on go 5 meters too | S | 2 | Original | - |
| VOI-FST-H-2 | Beckon also drags every splintered enemy within 10 meters 2 meters closer to you | Beckon (Heavy) | - | NEW when proposed: a second, weaker pull on enemies carrying a Void Splinter; the 5 second rule halves repeated pulls. BUILT 2026-12-23 as `strike_drags_the_splintered_within_metres` 10 and `strike_drags_the_splintered_metres` 2 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Not the enemy the blow itself drags | S | 3 | Original | - |
| VOI-FST-U-1 | Swallow reaches up to 8 meters: the enemy is dragged to you, then struck. A Boss is struck where it stands | Swallow (Ultimate) | A Boss is struck where it stands | NEW when proposed: reach by a row, and the pull before the blow, which Collapse already has. BUILT 2026-12-23 as `strike_drags_its_target_from_metres` 8 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Only when nobody is within the skill's own reach, and then the nearest enemy in its arc. A gadget with it reaches 8 meters too. A trap strikes the enemy that set it off, from that enemy's own place, and drags nobody | S | 3 | Original | - |
| VOI-FST-U-2 | When Swallow kills, every other enemy within 8 meters runs from you for 2 seconds. A Boss does not run | Swallow (Ultimate) | - | PARTIAL when proposed: ApplyFear exists; new: on a kill by this skill. A Boss does not run. BUILT 2026-12-23 as `kill_frightens_within_metres` 8 and `kill_frightens_seconds` 2 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. An ordinary fear: nobody runs who was stunned, knocked down or frightened in the last 5 seconds | S | 3 | Original | - |
| VOI-FST-M-1 | After landing, Pounce leaps on to the nearest enemy within 8 meters, up to 2 more times. Each landing deals 30% less damage than the first | Pounce (Movement) | - | EXISTS when proposed: movement_leap_chain_reach_metres = 8 and movement_leap_chain_leaps = 2 (Savage Leap); the 30% is fixed in the code. Each landing lays the hold by the same blow; a test must show it. BUILT 2026-12-23 as `movement_leap_chain_reach_metres` 8 and `movement_leap_chain_leaps` 2, written by `tools/apply_void_skill_enchantments_2026_12_23.py` | S | 2 | Original | - |
| VOI-FST-S-1 | Rip Away tears out an eye: the enemy goes mad for 3 seconds and attacks whatever is nearest to it. A Boss does not go mad | Rip Away (Special) | The rule of 5 seconds between two madnesses stays. A Boss does not go mad | EXISTS when proposed: madness_chance = 100 (Tether). Every Avatar of Madness gets a sure madness from it, inside the 5 second rule. BUILT 2026-12-23 as `madness_chance` 100, written by `tools/apply_void_skill_enchantments_2026_12_23.py` | S | 3 | Original | Avatar of Madness: a sure madness on a cheap skill, within the rule of 5 seconds |

### Wand

| ID | Enchantment (player sentence) | Skill | Remark | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| VOI-WND-P-1 | When an enemy cursed by Unmaking dies, the curse passes to the nearest enemy within 6 meters that does not carry it, for 8 seconds | Unmaking (Support) | It ends when no such enemy is near | PARTIAL when proposed: shape_on_death_spread_debuff exists, but needs the row's own range (OnDeathRange), which Unmaking does not state; new: the range from a row. Check that the damage-taken part is passed too. BUILT 2026-12-23 as `curse_passes_on_within_metres` 6 and `curse_passes_on_seconds` 8 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The increased damage taken passes with it. It passes on again when the next one dies | S | 3 | Original | - |
| VOI-WND-H-1 | Null Bolt turns toward the nearest enemy ahead of it that carries no Void Splinter | Null Bolt (Heavy) | - | PARTIAL when proposed: projectile_seeks_cursed_metres seeks cursed enemies; new: the opposite question. BUILT 2026-12-23 as `projectile_seeks_unsplintered` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. It turns again after every enemy it passes through. With nobody ahead without a splinter it turns as the player's other shots do | S | 4 | Original | - |
| VOI-WND-H-2 | Where Null Bolt ends, an eye opens for 4 seconds: once a second it looses a bolt at the nearest enemy within 10 meters for 25% weapon damage. You can have 3 eyes at once | Null Bolt (Heavy) | - | PARTIAL when proposed: a thing that stands and shoots exists (deployable_shoots_weapon_percent, Effigy); new: opened by a shot's end, three at most. Needs an effect of its own. BUILT 2026-12-23 as `projectile_opens_an_eye_seconds` 4 and `eye_bolt_within_metres` 10 and `eye_bolt_percent` 25 and `eyes_at_once` 3 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The nearest it can see. Its bolts splinter as Null Bolt does and open no eye. A fourth eye closes the oldest | M | 1 | Original | - |
| VOI-WND-U-1 | When Silence ends on an enemy, or it dies before that, it screams: every other enemy within 3 meters takes 60% weapon damage. An enemy takes at most 3 screams from one use | Silence (Ultimate) | - | NEW when proposed: a watch on the silence's end; the count for each enemy is the limit. BUILT 2026-12-23 as `silence_ends_in_a_scream_within_metres` 3 and `silence_scream_percent` 60 and `silence_screams_taken_most` 3 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. One that the blow itself kills was never silenced and does not scream. A scream silences nobody | M | 2 | Original | - |
| VOI-WND-M-1 | Step Between leaves a tear for 3 seconds between the place you left and the place you reached. Each enemy that crosses it is silenced for 1.5 seconds and splintered, once | Step Between (Movement) | - | PARTIAL when proposed: a line on the ground that lays an effect on who crosses it exists (Bone Choir's line, 40% Cripple); new: silence and splinter, and left by a blink. BUILT 2026-12-23 as `blink_leaves_a_tear_seconds` 3 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The silence is the skill's own. An enemy that stands in it as it opens is taken too. It deals no damage of its own | S | 2 | Original | - |
| VOI-WND-S-1 | Enemies struck by Dread Whisper come to you instead of running away: for 3 seconds they walk toward you and do not attack | Dread Whisper (Special) | Approved with the question whether it should turn the fear round: yes | NEW when proposed: the direction of a fear, turned round. It must still count as a fear, for the 5 second rule and for the Avatar of Madness's nodes. BUILT 2026-12-23 as `fear_draws_to_its_user` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. It is still a fear, for the rule of 5 seconds and for the Avatar of Madness. For a gadget's or a trap's copy they walk to where it was cast | S | 2 | Original | - |

### Staff

| ID | Enchantment (player sentence) | Skill | Remark | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| VOI-STF-P-1 | Gravity Well follows your aim at 3 meters a second | Gravity Well (Support) | - | PARTIAL when proposed: projectile_rack_follows_aim_metres_per_second (Artillery Barrage) and ground_sweeps_forward_metres exist; new: the pulling ground follows, center included. BUILT 2026-12-23 as `ground_follows_aim_metres_per_second` 3 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. As far from you as the skill reaches. A well that a gadget or a trap opens follows your aim too | S | 2 | Original | - |
| VOI-STF-P-2 | When Gravity Well ends, it closes: every enemy within 2 meters of its center takes 150% weapon damage | Gravity Well (Support) | - | NEW when proposed: a strike when a skill's ground ends. The skill itself has ended long before, so smite_nearby at the skill's end does not do it. BUILT 2026-12-23 as `ground_closes_within_metres` 2 and `ground_closes_percent` 150 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Not when it merges into a newer well, which goes on in its place | S | 3 | Diablo III, Black Hole (explodes at its end) | - |
| VOI-STF-H-1 | Crush first drags every enemy within 5 meters to its point, but deals 20% less damage | Crush (Heavy) | - | PARTIAL when proposed: PullsToLandingPoint does this for No Way Out; new: by a row, with a wider reach for the drag than for the blow. BUILT 2026-12-23 as `projectile_drags_first_within_metres` 5 and `attack_damage` and `spell_damage`, 20% less each (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py` | S | 3 | Original | - |
| VOI-STF-H-2 | A Crush that lands in your Gravity Well strikes every enemy in the well | Crush (Heavy) | - | NEW when proposed: ask whether the point is in the player's own pulling ground, then take its radius. Molten Cleave asks a like question of its slag. BUILT 2026-12-23 as `strikes_all_in_own_pulling_ground` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. With the whole blow, the knockdown included | S | 3 | Original | - |
| VOI-STF-U-1 | For 4 seconds, an enemy that gets more than 6 meters away from the point of No Way Out is dragged back to it, once | No Way Out (Ultimate) | - | NEW when proposed: a watch on the enemies struck; one drag each is the limit. BUILT 2026-12-23 as `landing_drags_back_seconds` 4 and `landing_drags_back_beyond_metres` 6 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Those the skill struck, once each, the whole way | M | 2 | Original | - |
| VOI-STF-M-1 | Fold Space changes the two places: enemies within 5 meters of where you arrive are put where you left, and those around where you left are put where you arrive. It does not drag them. A Boss stays where it is | Fold Space (Movement) | A way to send away what stands in your way. A Boss stays | PARTIAL when proposed: TakesEnemiesAlong (Dragged Under) carries one group; new: both groups at once, never behind a wall, by the same rule. BUILT 2026-12-23 as `blink_changes_the_two_places` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Each keeps its place in its circle, or stands near the point where that is in a wall | M | 1 | Original | - |
| VOI-STF-S-1 | Hold Shard Rain and its shards gather around you, one every 0.25 seconds, up to 8. Let go and all of them fly at once at the enemy nearest your aim | Shard Rain (Special) | - | NEW when proposed: a volley kept back while a key is held. BUILT 2026-12-23 as `rack_gathers_while_held` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The first gathers at once. A tap looses one. Without an enemy in reach they fly at your aim | M | 2 | Original | - |
| VOI-STF-S-2 | A shard that kills an enemy flies on to the nearest enemy within 6 meters | Shard Rain (Special) | - | PARTIAL when proposed: projectile_bounces exists for every hit; new: only after a kill. BUILT 2026-12-23 as `projectile_flies_on_after_a_kill_metres` 6 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Again after every kill, and never to an enemy it has struck. A shard that pierces goes on piercing, and turns when it kills | S | 3 | Original | - |

### Whip

| ID | Enchantment (player sentence) | Skill | Remark | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| VOI-WHP-P-1 | Where an enemy dies in Grasping Dark, more arms grow: they cripple and splinter every enemy within 3 meters of that place until Grasping Dark ends, in up to 4 places | Grasping Dark (Support) | - | NEW when proposed: more centers for one aura skill. BUILT 2026-12-23 as `aura_grows_where_enemies_die_within_metres` 3 and `aura_grows_most_places` 4 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. A death among the arms that grew counts too. The first four places stand | M | 2 | Original | - |
| VOI-WHP-H-1 | The enemies Crack Together drags to one place are bound for 3 seconds, up to 6 of them: each takes 20% of the damage your hits deal to the others | Crack Together (Heavy) | Damage passed on is not a hit and is not passed on again | PARTIAL when proposed: debuff_ties_to_nearest_metres and Tether's web bind enemies; new: laid by a strike, sharing damage. BUILT 2026-12-23 as `strike_binds_seconds` 3 and `strike_binds_most` 6 and `bound_share_percent` 20 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Each one's own armor and resistances count for what it takes. An enemy has one bond, the newest | S | 2 | Original | - |
| VOI-WHP-U-1 | Many Arms comes out of a point up to 10 meters away and drags everything there, not to you | Many Arms (Ultimate) | - | PARTIAL when proposed: strike_cast_at_aim_metres (Warlord's Decree) moves the area; to check: a skill that strikes for 4 seconds, and the drag to that point. BUILT 2026-12-23 as `strike_cast_at_aim_metres` 10, written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The stat is the one of Warlord's Decree; new is that the pull goes to the point too | S | 3 | Original | - |
| VOI-WHP-U-2 | Each enemy that dies in Many Arms adds one lash to it, up to 6 lashes more | Many Arms (Ultimate) | - | PARTIAL when proposed: rack_throws_added_by_kills does it for thrown volleys only; new for a spin. 15 lashes in 7 seconds at most. BUILT 2026-12-23 as `strike_lashes_added_by_deaths` 6 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Whoever kills it. Each lash lengthens the spin by the skill's own interval, half a second, which attack speed shortens | S | 2 | Original | - |
| VOI-WHP-M-1 | Hold Dragged Under to stay under the floor for up to 2 seconds, with the enemies you took along. Nothing can touch you, and each of them takes 50% weapon damage a second. Let go to come up | Dragged Under (Movement) | - | PARTIAL when proposed: leap_held_sink_seconds (Barrow Leap) works for leaps only; new for a blink, and the enemies hidden with the player. Enemies must come back when the player dies, leaves the floor or is moved. BUILT 2026-12-23 as `blink_held_under_seconds` 2 and `blink_held_under_percent_per_second` 50 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. You come up where you aim as you let go. The damage is not a hit. Nothing else touches those you hold | M | 1 | Original | - |
| VOI-WHP-S-1 | The arms of Snatch bring what they seize to your feet instead of to the point | Snatch (Special) | - | NEW when proposed: a row stat that lets the pull go to where the skill is cast from; Collapse's pull does that. BUILT 2026-12-23 as `pulls_to_its_user` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py` | S | 4 | Original | - |
| VOI-WHP-S-2 | The arms of Snatch stay at the point for 5 seconds and seize the next enemy that comes within 3 meters of it as well, once | Snatch (Special) | - | NEW when proposed: a trap left by the skill. Snare Line is the model. BUILT 2026-12-23 as `landing_seizes_the_next_seconds` 5 and `landing_seizes_the_next_within_metres` 3 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. It is dragged, struck, held and splintered as the first ones were | M | 3 | Original | - |

### Warhammer

| ID | Enchantment (player sentence) | Skill | Remark | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| VOI-HAM-P-1 | When Weight ends, every enemy within 6 meters is dragged to your feet and knocked down for 1 second | Weight (Support) | - | PARTIAL when proposed: the event at a skill's end exists; new: a pull and a knockdown as what it does. BUILT 2026-12-23 as `buff_end_drags_within_metres` 6 and `buff_end_knocks_down_seconds` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. When it runs out or is used again, not when you die. A Boss is dragged, as by every pull, and not knocked down. This last drag goes the whole way however often Weight's own blows dragged the enemy before | S | 3 | Original | - |
| VOI-HAM-H-1 | Fault's second blow lands where you stand by then, not where the first one landed | Fault (Heavy) | You strike, walk, and strike again | PARTIAL when proposed: StrikesAgainAfter keeps the place; new: a row stat that takes the player's place. BUILT 2026-12-23 as `later_blow_where_you_stand` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. From a trap or a gadget, where that stands by then | S | 3 | Original | - |
| VOI-HAM-H-2 | Just before Fault's second blow, every enemy within 6 meters of its place is dragged 3 meters toward it | Fault (Heavy) | - | NEW when proposed: a pull before the repeated blow; the pull itself exists. The 5 second rule halves it when Fault is used again and again. BUILT 2026-12-23 as `later_blow_drags_within_metres` 6 and `later_blow_drags_metres` 3 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. The 6 meters grow with area of effect | S | 3 | Original | - |
| VOI-HAM-U-1 | After it lands, the moon rolls on 10 meters, away from you: it pushes every enemy in its way along and strikes each once for 150% weapon damage | Fallen Moon (Ultimate) | - | NEW when proposed: a rolling body. Shockwave Leap's ploughing charge and the charge that carries enemies are the models. Needs an effect of its own. BUILT 2026-12-23 as `landing_rolls_on_metres` 10 and `landing_rolls_on_percent` 150 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. 3 meters wide, at 10 meters a second. A wall stops it | M | 2 | Original | - |
| VOI-HAM-M-1 | Hold Gravity Drop to hang above the point for up to 1.5 seconds: every enemy within 8 meters of it is drawn toward it at 3 meters a second until you let go and fall | Gravity Drop (Movement) | - | PARTIAL when proposed: leap_held_sink_seconds (Barrow Leap) holds a leap before it starts; new: the hold at the top, with pulling ground below. BUILT 2026-12-23 as `leap_held_hang_seconds` 1.5 and `leap_hang_draws_within_metres` 8 and `leap_hang_draws_metres_per_second` 3 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. You can be struck while you hang. A tap falls at once. When Shadow Step or Grave Swap makes the move, you do not hang | M | 2 | Original | - |
| VOI-HAM-S-1 | Dent's ground slopes inward: enemies in it are drawn to its middle at 1 meter a second | Dent (Special) | - | PARTIAL when proposed: GroundPullSpeed exists as a parameter of the skill's row; new: a row stat that raises it. BUILT 2026-12-23 as `ground_draws_metres_per_second` 1 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py` | S | 4 | Original | - |
| VOI-HAM-S-2 | Using Dent inside your own dent makes that dent 1 meter wider, up to 8 meters, and starts its 5 seconds again | Dent (Special) | - | NEW when proposed: widen ground that stands. The new blow strikes as wide as the dent has become. BUILT 2026-12-23 as `strike_own_ground_widens_metres` 1 and `strike_own_ground_widest_metres` 8 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Never narrower than it was, nor than the merging of the two makes it without the row | S | 2 | Original | - |

### All (aura)

| ID | Enchantment (player sentence) | Skill | Remark | Status | Size | Wt | Source | Passive flag |
|---|---|---|---|---|---|---|---|---|
| VOI-ALL-A-1 | The first time an enemy within Feeding Dark falls below half of its health, you get half of what its death gives. A Boss pays as before | Feeding Dark (Aura) | Approved with the question whether wounds should pay too: yes, and halved if it proves too strong in play | PARTIAL when proposed: the aura already counts a Boss's lost health; new: one mark on each other enemy. BUILT 2026-12-23 as `aura_pays_below_half_health_percent` 50 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Once for each enemy, whoever wounds it. One that dies from above half pays both. One that comes in wounded pays when the aura first finds it | S | 2 | Original | Classes paid for deaths |
| VOI-ALL-A-2 | Each death within Feeding Dark also makes your running Support skill last 1 second longer, up to 8 seconds for each use | Feeding Dark (Aura) | Ground skills such as Gravity Well too | PARTIAL when proposed: Cold Blood and Butcher's Heat lengthen themselves on kills; new: from the aura, for any Support skill. BUILT 2026-12-23 as `aura_deaths_lengthen_support_seconds` 1 and `aura_deaths_lengthen_support_most_seconds` 8 (the code the same day), written by `tools/apply_void_skill_enchantments_2026_12_23.py`. Every Support skill running on you, on the ground, or as a curse on an enemy, with all the curse's parts. The 8 seconds are counted for each use, an aura's pulses together | S | 2 | Original | Classes paid for deaths |

## The stories: one GitHub issue per weapon type and damage type

Each weapon type and damage type, and each damage type's aura, is one story: the rows a weapon favours when it drops,
under #2882. Every story depends on the groundwork issue, #3098: an enchantment that adds to a skill's shape
parameters, a skill's ailment chance carried by its ground and by an application with no blow, a test that each
skill's three tags stay unique, and the rulings #2882's roll must follow. Each story lists its rows by status, says
which to build first, and names its open questions.

| Weapon type and damage type | Skills | Issue |
|---|---|---|
| Demonic aura | Conflagration | #3099 |
| Demonic Axe | Butcher's Heat, Carom, Harrower, Emberhaul, Butcher's Bill | #3100 |
| Demonic Dagger | Slipstream, Emberpierce, Echo, Ashwalk, Everywhere at Once | #3101 |
| Demonic Fist | Martyr's Ember, Searing Hook, Blood Pyre, Cinder Rush, Living Pyre | #3102 |
| Demonic Greataxe | Burning Wrath, Molten Cleave, Emberhurl, Infernal Plunge, Pyroclasm | #3103 |
| Demonic Greatsword | Unbroken, Backswing, Buried Fire, Inexorable, The Whole Weight | #3104 |
| Demonic Spear | Held Fast, Impale, Skewer, Nail Down, Thicket | #3105 |
| Demonic Staff | Quarry, Compel, Summon Imp, Vesselstep, Subjugate | #3106 |
| Demonic Sword | Ashen Edge, Quench, Touch Off, Flashpoint, Extinction | #3107 |
| Demonic Wand | Hex of Cinders, Malefice, Whisper of Madness, Foul Wake, Anathema | #3108 |
| Demonic Warhammer | Groundbreaker, Molten Crush, Upthrust, Crater, Break the World | #3109 |
| Demonic Whip | Coil of Embers, Searing Lash, Tether, Reel, The Gathering | #3110 |
| War aura | Blood and Iron | #3111 |
| War 2H Crossbow | Fortify, Siege Bolt, Bolt Trap, Recoil Dash, Artillery Strike | #3112 |
| War Axe | Battle Rage, Cleaving Blow, Thrown Axe, Headlong Charge, Skull Splitter | #3113 |
| War Crossbow | Suppressing Fire, Armor Piercing Bolt, Bolt Turret, Grapple, Artillery Barrage | #3114 |
| War Dagger | Smoke Bomb, Gut Wire, Proximity Mine, Vanishing Trap, Death by a Thousand Cuts | #3115 |
| War Fist | Iron Skin, Haymaker, Bolas, Bull Rush, Unchained Fury | #3116 |
| War Greataxe | Blood Frenzy, Sundering Arc, Spinning Axe, Savage Leap, Annihilator | #3117 |
| War Greatsword | War Shout, Executioner's Arc, Sundering Throw, Leaping Cleave, Warlord's Decree | #3118 |
| War Shield | Braced Guard, Shield Bash, Shield Wall, Shield Charge, Fortress | #3119 |
| War Spear | Phalanx Stance, Impaler, Ballista, Cavalry Charge, Iron Fortress | #3120 |
| War Sword | Combat Stance, Rending Strike, Skirmish, Lunge, Bladestorm | #3121 |
| War Warhammer | Warcry, Earthquake, Catapult Stone, Shockwave Leap, Worldbreaker | #3122 |
| War Whip | Entangle, Flaying Lash, Snare Line, Whip Swing, Whirlwind of Steel | #3123 |
| Death aura | Pall of Ending | #3124 |
| Death Crossbow | Carrion Crows, Coffin Nail, Effigy, Parting Shot, None Spared | #3125 |
| Death Dagger | Grave Shroud, Gravepoint, Wraith Knife, Veilstep, Reaping Hour | #3126 |
| Death Fist | Hemlock, Gravetouch, Nightshade, Severing Rush, Quietus | #3127 |
| Death Greataxe | Death Rattle, Grim Swath, Shallow Graves, Open Grave, Exhume | #3128 |
| Death Greatsword | Grave Muster, Gravebell, Wailing Host, Barrow Leap, Barrow Guard | #3129 |
| Death Spear | Grim Reach, Reaping Arc, Soul Lance, Pale Vault, Pale Rider | #3130 |
| Death Staff | Grasping Dead, Marrow Lance, Grave Mouth, Wraithwalk, Bone Choir | #3131 |
| Death Sword | Cold Blood, Mercy Stroke, Death Warrant, Pale Stride, Danse Macabre | #3132 |
| Death Wand | Soul Snare, Hungering Soul, Restless Spirits, Grave Return, Requiem | #3133 |
| Death Whip | Death Grip, Soul Lash, Gallows Chain, Soul Herd, Last Toll | #3134 |
