# Design documents

The design documents. **These files are authoritative — edit them directly.**

They began as exports from the Google Drive folder "Cataclysm" (owner
`iamstephen777@gmail.com`) on 2026-08-02. As of that date the repository copies
became the source of truth and are **not** synced back to Drive. Treat the Drive
originals as historical.

A design decision is not real until it is in this folder.

## Adding a table to one of the Markdown documents

**Write it as an ordinary Markdown table, with a heading row above the alignment
row.** Do not paste one out of Google Docs.

The Google Docs converter produces tables with an empty heading row and the real
headings one row lower with their bold markers escaped, which GitHub renders as a
blank heading band followed by a row of literal `\*\*Name\*\*` text. Every table
in this folder was converted away from that shape (issue #238), and pasting one
back in would reintroduce it for that table alone.

`tools/reformat_google_docs_artefacts.py` converts a pasted table, and
`tools/tests/test_design_documents_have_no_conversion_artefacts.py` fails if one
is left unconverted:

```bash
python tools/reformat_google_docs_artefacts.py
```

| File | Source in Drive | Format note |
|---|---|---|
| `Cataclysm_GDD_v2.md` | Doc "Cataclysm\_GDD\_v2(1)" | Converted to Markdown so it produces readable diffs. No version number: see below. |
| `Empire_Skill_Tree_Keystones.md` | Doc "Empire Skill Tree Keystones" | The 12 keystones plus all four empire quadrants (Architect, Treasury, Explorer, Artisan). Converted to Markdown. |
| `All_Things_Cataclysm.xlsx` | Sheet "All Things Cataclysm" | 28 sheets, listed below. Exported unchanged as `.xlsx`, and edited in place since. |
| `Empire_Development_Tree_Final.json` | Passive Trees/ | Node graph: `version`, `metadata`, `viewport`, `nodes`, `uiElements`, `edges`. |
| `Berserker_Class_Tree_Final.json` | Passive Trees/ | Same schema. |
| `Bulwark_Class_Tree_Final.json` | Passive Trees/ | Same schema. |
| `Saboteur_Class_Tree_Final.json` | Passive Trees/ | Same schema. |
| `Masochist_Class_Tree_Final.json` | Not from Drive | Same schema. Written in this repository for issue #63, from the prose in the Drive doc "Masochist Passive Tree". It was the only class tree here that Drive did not hold until 2026-09-07, so re-exporting the folder will not overwrite it and will not restore it either. |
| `Ravager_Class_Tree_Final.json` | Not from Drive | Same schema. Written in this repository for issue #950. The Ravager is the class every new character starts on and had no tree at all. Drive does not hold it, so re-exporting the folder will neither overwrite nor restore it. |
| `Ritualist_Class_Tree_Final.json` | Not from Drive | Same schema. Written in this repository for issue #950, alongside the Ravager's. With these two every Demonic class has a tree, which is all three the vertical slice ships. Drive does not hold it either. |
| `DECISIONS.md` | Not from Drive | The log of design decisions and the reasoning behind them, newest first. Written in this repository. |
| `Save_System_Design.md` | Not from Drive | What the game writes to disk: the three persistence records, how saves are partitioned by lethality mode and by offline or online, the storage format, and schema versioning (only the current version is read, since 2026-11-27). Written in this repository for issue #21. |
| `Audio_Design_Plan.md` | Not from Drive | How the audio design in section XIII gets built, and which sounds exist: MetaSounds rather than middleware, the six mixing buses, naming, and how a telegraph cue is authored by animation notify so it survives a play rate change. Written in this repository for issue #33. |
| `Proposal_Playtest_2026-12-02.md` | Not from Drive | **Findings and proposals awaiting the owner's ruling, not design.** From the play test of 2026-12-02: too many dungeons standing (issue #3018), weak Wand and Death skills (#3019), Demonic Quest dungeons at tier 1 (#3017, a fault in the Brand of the Aggressor nova), and predictable floor exits (#3036). |
| `Skill_Looks.md` | Not from Drive | How each skill is meant to look and what the character does while using it, one line each, approved by the owner one damage type at a time. Demonic since 2026-12-22. Written in this repository. |
| `Animation_Plan.md` | Not from Drive | How much animation the game needs and what decides whether two skills share a motion: one set per weapon and slot shared across all eight damage types, identity from effects and behaviour, plus a signature reserve. Written in this repository for issue #18. |
| `Niagara_Conventions.md` | Not from Drive | How particle effects are named, parameterised, reused and budgeted: one system per effect shape rather than per damage type, and the culling settings that decide whether twenty enemies attacking at once is playable. Written in this repository for issue #19. |
| `Inventory_Screen_Design.md` | Not from Drive | How the carried inventory and the worn gear are laid out and operated: a 20 by 12 grid of 240 cells sized to hold the 48 items the Storage section tuned, a footprint per slot and weapon type, the sort button, the dark colours of the rarities, 48-pixel cells, where the nineteen gear slots sit, and what each mouse button does. Written in this repository for issue #854. |
| `Proposal_Cataclysm_Boss_Room.md` | Not from Drive | **A proposal awaiting the owner's ruling, not design.** Replaces the 100 to 150 floor Cataclysm dungeon with one boss arena per active Cataclysm, strengthened by the ordinary dungeons defeated, and settles how a death there ends the run. Written in this repository for issue #3037. |
| `Proposal_Psyker_Boss_Fight.md` | Not from Drive | **A proposal with the owner's answers recorded, not design.** The Psyker as the Demonic Cataclysm's boss: three phases, ten attacks and the mechanics that open windows for damage, the split into three bodies that divide its health, what the Psyker art pack holds, and what is reused and what is new code. Written in this repository for issue #3037. |
| `Proposal_War_Cataclysm_Boss.md` | Not from Drive | **A proposal with the owner's answers of 2026-12-09 recorded and no question open, not design.** The Warlord (the Paragon hero Greystone, White Tiger body with the helm) as the War Cataclysm's boss, in a room of its own: an oval arena with the army in the stands, four gates and no pillars. Three lives, nine attacks with their clips, Guard that the player strips by turning his charge into a gate, what the Greystone art pack holds, and a table comparing the three Cataclysm bosses. Written in this repository on 2026-12-09 at the owner's request. |
| `Proposal_Death_Cataclysm_Boss.md` | Not from Drive | **A proposal with the owner's answers of 2026-12-09 recorded and no question open, not design.** The Gatekeeper as the Death Cataclysm's boss only, in a room of its own: a walled graveyard with headstones, a bier and a mausoleum, the Death modifier Necrotic Ground always on it, and no pillars. The five places the Gatekeeper stands today and what holds them next, three phases, nine attacks with their clips, Souls and soul shards, the Harvest that pulls the player in, 24 headstones that become active as its health falls and raise hordes of undead until the player breaks them, the Harvest that reaps those undead for Souls, what the Sevarog art pack holds, and a table comparing the three Cataclysm bosses. Written in this repository on 2026-12-09 at the owner's request. |
| `Skill_Enchantments.md` | Not from Drive | The design pool of skill-specific enchantments: 1,096 proposals for the 168 Demonic, War and Death weapon skills, each with its status in the code, size, weight, source and the passive it may combine with too strongly. Design, not a list of what ships: rows are built in slices and pruned by play, and a row enters the workbook only when built. Written in this repository for issues #2881 and #2882. |
| `Death_Village_Plan.md` | Not from Drive | **In the game since 2026-12-31: two in three of Death's ordinary dungeons are played through it, one of forty baked floors a floor (`DECISIONS.md`, 2026-12-31).** How a floor of Death's silent village is made by chance from a seed: the frame, the road's four outlines, yards, verge and graveyard, the rules each floor keeps and what checks them, the pieces with their triangles, and what is shared with the lava islands and the Void's town. Written in this repository, 2026-12-30. |
| `Void_Town_Plan.md` | Not from Drive | **Two in three of the Void's ordinary dungeons are played through it since 2027-01-01 (`DECISIONS.md`).** How a floor of the Void's floating town is made from a seed while the game runs: from the plan to the ground, its torn side and what is sown, the limits every floor keeps, the materials, the light and what it costs. Written in this repository. |

## Sheets in `All_Things_Cataclysm.xlsx`

**Rows means rows that hold data, not the padded range.** Every count here is
measured from the file rather than typed, and
`tools/tests/test_docs_readme_sheet_table_is_true.py` fails if any of them drifts
or if a sheet is added or removed without this table changing.

**Columns lists every cell of the sheet's first row, in order**, with `(blank)`
for an empty one, and the same test fails when a sheet gains, loses, renames
or reorders a column without this table changing. The three sheets with no
heading row describe their layout instead. Issue #1884.

| Sheet | Rows | Columns |
|---|---|---|
| Dungeon Modifiers | 123 | Cataclysm Type, Modifier Name, Weight, Description |
| Gems | 28 | Column 1, Everyday Gemstone, Quality Gemstone, Superb Gemstone, Masterful Gemstone, Legendary Gemstone, Mythical Gemstone, Ascendant Gemstone, Cataclysmic Gemstone, Type, Stat, Value Kind |
| City Upgrades | 24 | Type, Tier 1, Tier 2, Tier 3, Tier 1 Gold, Tier 2 Gold, Tier 3 Gold, Gold Note |
| Enchantments | 687 | Positives, Type, Weight, Column 4, Rolls Down, Negatives, Type, Weight, Tags, Rolls Down, Positive Set, Negative Set, Waits For Its Look |
| **Tags** | **150** | **Tag Name, Description** |
| Enemy Modifiers | 11 | Demonic Modifiers, Death Modifiers, War Modifiers, Pestilence Modifiers, Famine Modifiers, Celestial Modifiers, Chaos Modifiers, Void Modifiers, Generic Modifiers |
| Weapon Skills | 409 | Weapon Type, Damage Type, Slot, Skill Name, Skill Description, Tags, Shape, Shape Params, Crit Chance, Damage Percent, Cooldown, Mana Cost, Fervour Cost, Use Time |
| Buffs | 18 | one description per row, no heading row |
| Debuffs | 29 | `Name: Description`, then seven positional numbers and a stat name, no heading row |
| DoTs | 8 | `Name: Description`, then seven positional numbers and a stat name, no heading row |
| Crafting | 49 | Material Name, Tier & Source, Primary Use, Functions, (blank), (blank), CR Metric, Formula, Outcome |
| Item Bases | 130 | Base Name, Slot, Hands, Sub-Type, Weapon Type, Max Damage Types, Implicit 1 Stat, Implicit 1 Kind, Implicit 1 Value, Implicit 2 Stat, Implicit 2 Kind, Implicit 2 Value, Attack Speed, Basic Shape, Basic Shape Params, Cells Wide, Cells High, Implicit 1 At +0, Implicit 2 At +0 |
| Affixes | 102 | Affix Name, Affix Kind, Position, Stat, Value Kind, Top Value, Breadth, Ailment, Gem, Hybrid Part 1, Hybrid Part 2, Allowed Slots, Name Word, Percent, Floor, T1 Min, T1 Max, T2 Min, T2 Max, T3 Min, T3 Max, T4 Min, T4 Max, T5 Min, T5 Max, T6 Min, T6 Max, T7 Min, T7 Max |
| Class Stats | 81 | Class, Stat, Base, Per Level |
| Minion Types | 17 | Minion Type, Family, Base Health, Health Per Level, Base Damage, Damage Per Level, Attack Interval Seconds, Move Speed, Threat Percent, Reach Cm, Notice Radius Cm, Target Mode, Tags, Explosion Percent Of Own Damage, Bolt Speed Cm Per Second |
| Minion Scaling | 2 | Attribute, Requires Tag, Stat, Percent Per Point |
| Attributes | 17 | Attribute, Stat, Percent Per Point |
| Skill Slots | 7 | Slot, Damage Percent, Damage Lowest, Damage Highest, Cooldown, Cooldown Lowest, Cooldown Highest, Mana Cost, Mana On Hit, Note, Fervour Cost, Mana Reserved, Use Time |
| Element Visuals | 8 | Element Tag, Primary, Secondary, Emissive Multiplier, Spawn Rate Scale, Velocity Scale |
| Gear Rarity | 8 | Rarity, Drop Weight, Gear Level Gate, Residue On Drop Lowest, Residue On Drop Highest, Colour, Note |
| Item Sockets | 12 | Slot, Hands, Max Sockets, Note |
| Affix Tiers | 7 | Tier, Drop Weight, Note |
| Enemy Drops | 6 | Enemy Rarity, Step, Gear Drops, Magic Find, Material Drops, Gold Drops, Gem Drops, Note |
| Material Tiers | 5 | Tier, Tier Name, Drop Weight, Materials, Colour, Note |
| Gold | 8 | Difficulty Tier, Gold Per Pile, More Per Floor, Note |
| Passive Effects | 1529 | Node, Stat, Value Kind, Value Per Point, Required Tags, Condition, Condition Value, Scale, Scale Step, Option, Node Name, Reach Metres, Min Points, Scale Max Steps, Per Point From, Condition 2, Condition Value 2, Action Event, Stack Seconds, Action, Max Points, Fraction Of, Scale Offset, Every Seconds, Every Nth, Trigger Cooldown, Event Value, Ailment, Damage Share, Chance Percent, Stack Seconds From |
| Weapon Meshes | 70 | Base Name, Mesh, Scale, Grip X, Grip Y, Grip Z, Grip Pitch, Grip Yaw, Grip Roll |
| Enchantment Effects | 1151 | Enchantment, Effect, Stat, Value Kind, Value Low, Value High, Required Tags, Condition, Condition Value, Scale, Scale Step, Action, Action Event, Fraction Of, Scale Max Steps, Scale Offset, Stack Seconds, Every Seconds, Every Nth, Scale Step High, Stack Seconds High, Condition 2, Condition Value 2, Condition Value High, Trigger Cooldown, Event Value, Ailment, Damage Share, Adds Tags, Removes Tags, Event Tags |

**A row is one entity on eleven of these sheets and not on the other six.** Do not
read a row count as a count of the things the sheet describes without checking
which group it is in:

- **Enchantments** holds two tables side by side: positive enchantments in
  columns A to D and negative ones in columns F to I. The two columns are not
  the same length, so the sheet's row count is the longer one and counts
  neither table; `game/Data/EnchantmentsPositive.csv` and
  `game/Data/EnchantmentsNegative.csv` hold the two counts, and
  `game/Source/Cataclysm/Tests/CataclysmDataTableTests.cpp` pins them.
- **Enemy Modifiers** is a matrix, one column per Cataclysm and each cell holding
  `Name: Description`. Its 11 rows across 8 columns hold 80 modifiers.
- **Crafting** is three tables stacked: 27 materials, a heading row whose first
  cell is the word "Action", and 21 Forge operations, the last the Change Base row (2026-12-30), before it the Chosen Enchantment row (#2919) and before that the Combine row (#2830). Rows 5 to 11 also carry an
  unrelated six-row table in columns 7 to 9.
  `tools/tests/test_crafting_section_matches_the_sheet.py` explains that shape in
  full.
- **Buffs**, **Debuffs** and **DoTs** have no heading row at all, so the first row
  is data. A count that assumes a heading is one short on each of them.

The **Tags** sheet is the intended source for the Unreal `GameplayTag` table, and
is the only sanctioned place to add a gameplay tag.

## The columns on Buffs, Debuffs and DoTs

Those three sheets have no heading row, so **this table is the only place that
says what their columns mean.** `tools/generate_datatables.py` reads them
positionally, in this order, into `game/Data/StatusEffects.csv`. Every one is
optional and an empty cell reads as zero.

| Column | Name in the generated table | What it holds |
|---|---|---|
| A | `EffectName` and `Description` | `Name: Description`, split on the first colon |
| B | `DurationSeconds` | how long the effect lasts |
| C | `PercentOfHit` | what **one tick** deals, as a percent of the hit that applied it |
| D | `Strength` | the effect's own magnitude, in whatever unit its description names |
| E | `StrengthCap` | where `Strength` stops rising and the magnitude extends the duration instead |
| F | `DurationCap` | where `DurationSeconds` stops rising |
| G | `PercentOfCurrentHealth` | what one tick deals as a percent of the target's current health |
| H | `FlatDamagePerTick` | what one tick deals as a plain amount |
| I | `MovesStat` | which character sheet stat `Strength` moves, or empty |

### Column I says what `Strength` is a strength OF

Added on 2026-09-05 for issue #1144, which had recorded the gap: the
`Strength` column said 10, 25 or 30 and nothing anywhere said what the
number changed. That pairing lived in C++ and exactly one effect was in it.

**Names are the character sheet's own**, as `sim/cataclysm_sim/character.py`
spells them: `resistance_demonic`, `armor`, `movement_speed`. **A comma
separates several**, because an effect may move more than one -- Abyssal Aura
cuts both Demonic and War resistance.

**One value is not a stat name.** `resistance_of_source_element` means the
resistance matching whoever applied the effect, which is Shred's rule and
cannot be written as a fixed stat: a Shred from a Demonic skill cuts Demonic
resistance and one from a Death skill cuts Death resistance. An untyped
source cuts the generic All Resistance.

**Empty is the ordinary answer** and means one of two things: the effect
moves no stat, or its own code applies it. Cripple and Weaken are the second
case as of 2026-09-05; naming them here would apply each of them twice.

**Every name is checked when the table is generated.** A misspelling stops
`tools/generate_datatables.py` and names the sheet and row, which is what
makes a name in data safe where the earlier note here worried it would not
be.

### Three of them are alternative ways of saying the same thing

`FlatDamagePerTick`, `PercentOfHit` and `PercentOfCurrentHealth` are three ways
of stating what one tick deals, and **an effect states exactly one of them.**
Which one is a design statement rather than a detail, because they scale
differently:

| Base | Grows with | Who uses it |
|---|---|---|
| `FlatDamagePerTick` | the attacker's three damage over time stats only | Bleed, Poison, Disease, Burn, Necrosis |
| `PercentOfHit` | those stats **and** the hit, so it multiplies twice | nothing, as of 2026-08-24 |
| `PercentOfCurrentHealth` | the target's current health, and two of the attacker's three damage over time stats: frequency and duration | Void Splinter |

`PercentOfHit` was Burn's base until 2026-08-24, when the project owner moved the
ailments to a flat amount. `DECISIONS.md` carries the measurement: a hit grows
about fifteenfold across the eight difficulty tiers and the three damage over
time stats multiply on top of it, so a percent-of-hit burn reaches thirteen times
a Common enemy's health from one application at twelve affix slots at tier 8,
while a flat amount stays between 70% and 107% of it at every tier. The column is
kept because a skill stating its own effect is the obvious future caller.

They are three columns rather than one column and a string naming its basis,
because a misspelled basis would silently read as one of the others with nothing
reporting an error, and a number cannot be misspelled.

### Five more things that are easy to get wrong

- **Every amount is per tick and not a total.** The base tick is one second, so
  Burn's 4 and 25 mean 25 damage every second for four seconds, which is 100
  altogether before the attacker's stats. It was read as a total until
  2026-08-24; `DECISIONS.md` carries why the per-tick reading is the right one.
- **An empty `StrengthCap` means no numeric cap, not a cap of zero.** Shred is
  why the distinction exists: its cap is the target's own resistance reaching
  zero, which belongs to whatever it is applied to rather than to the effect.
- **Only Stun has a `DurationCap`**, at 3 seconds, because it is the one effect
  whose scaling stops dead instead of rolling over into something else.
- **A `PercentOfCurrentHealth` effect cannot go through the ordinary damage over
  time path**, which resolves one fixed amount per tick up front. A share of
  current health is a different amount every tick, so
  `UCataclysmSkillEffects::ApplyShareOfHealthOverTime` carries the share on the
  effect and the target works out each tick from the health it has then. The
  damage over time damage stat does not raise the share, and a boss is never
  taken below half its maximum health by it. Issue #915; `DECISIONS.md` carries
  why.
- **The order is the schema.** Inserting a column anywhere but the end silently
  re-reads every column after it, and a duration arriving as a strength would
  produce no error. Append only — which is why the most-used base sits in column
  H rather than beside the other two — and add a row to the table above at the
  same time.

## Why these documents carry no version number

`Cataclysm_GDD_v2.md` used to say *Version 0.3* in its body while its filename
said `_v2` and the Drive document it came from was titled `Cataclysm_GDD_v2(1)`.
Three identifiers for one document, and none of them was ever advanced when the
design changed, so none of them said anything true.

**The version of a document in this folder is its git history.** Every change
arrives through a pull request and `DECISIONS.md` records the reasoning. A
hand-maintained number would be a fourth thing to keep in step with the other
three, and this project has already been bitten twice by hand-maintained
duplicates of a single fact.

The `_v2` in the filename is part of the name inherited from Drive. It is not a
counter and it does not advance. The file is not renamed because roughly twenty
test files and several C++ sources name it by path.

Issue #35. The table of contents was removed in the same change: it was 106
links back into the Google Drive document, all pointing at the same anchor.

## Decisions made outside Drive

`DECISIONS.md` is the dated log of design decisions and the reasoning behind
them. Decisions are applied directly to the documents in this folder; the log
records *why* a thing is the way it is, which the documents themselves do not.

Entries dated 2026-08-02 predate the switch to editing these files directly, and
say they still need folding into Drive. They do not — that instruction is
obsolete. Those decisions still need applying to the files in this folder.

## Not exported

- **`Empire Diagram.pdf`** — a Lucidchart export from 2023-01-12. It predates the
  layered Pillar / Sanctuary / Bulwark / Outpost graph the sim models, so it is
  probably stale. Ask before relying on it.
- **"Masochist Passive Tree"** and **"Nephilim Passive Tree"** — class design docs
  in the same Drive folder, not part of the empire layer.

## Which file is the empire passive tree

**`Empire_Development_Tree_Final.json` is the tree. `Empire_Skill_Tree_Keystones.md`
is commentary on it.** Both describe the empire passive tree and they are not the
same size, so this needs saying rather than guessing. Issue #25.

| | The node graph | The prose |
|---|---|---|
| File | `Empire_Development_Tree_Final.json` | `Empire_Skill_Tree_Keystones.md` |
| What it holds | 159 nodes, 160 edges, 173 distinct node and capstone-option names | 105 bullets across 4 keystone tiers, 4 branch capstones and 4 quadrants |
| Last edited | 2026-03-05, per its own `metadata.updatedAt` | 2026-02-10 |
| Authoritative for | The tree's structure and every node's name and effect | Nothing the graph also states |

All 105 of the prose's bullets name a node that is in the graph. The graph has 68
names the prose does not mention at all, because it is roughly three weeks newer
and was expanded after the prose was written. **Where the two disagree, the graph
is right.**

**Every prose bullet now names a node in the graph.** Three did not until
2026-08-05: Bounties, Weightless Spoils, and the Architect quadrant's four
decision nodes. Issue #260 asked whether they were cut or lost, and the project
owner answered that this file is brainstorming written before the passive tree
editor existed — so an idea in the prose that is not in the graph was never built
rather than lost from it. The three were removed from the prose and recorded in
full in `DECISIONS.md`. Dropping Weightless Spoils leaves nothing in the design
granting inventory slots, which is issue #308.

**The quadrant is called Treasury.** The prose called it three things: Treasurer
in the branch list, Tyrant in the capstone list and Treasury in its section
heading. The graph uses Treasury nine times, Treasurer and Tyrant never, and its
on-canvas label reads TREASURY. The prose now matches. Note this is a different
word from the **Treasurer** city upgrade in `game/Data/CityUpgrades.csv`, which
keeps its name.

**The node graph is not generated output.** The passive tree editor at
`C:\Projects\PassiveTreeCreator` holds no tree data of its own — it opens a JSON
file the user picks and downloads one back. So this file is the data, and editing
it here is safe. The same is true of the three class tree JSON files.

`tools/tests/test_empire_tree_documents_agree.py` holds the comparison, so the two
files cannot drift apart again without something failing.

## Related, but not in this folder

The authoritative power model is **not** here. It lives in the separate
DungeonSimulator repository at `src/utils/calculateScores.tsx`, and
`sim/cataclysm_sim/scoring.py` is a port of it. That port checks itself against
the original on every run; see the comments in `scoring.py`.

**That model, not this folder, is authoritative for the Enemy Score numbers.**
The Enemy Score Formula section of `Cataclysm_GDD_v2.md` and the Dungeon Score
Formula section are transcriptions of it: the rarity, dungeon type and subtype
weights, the floor scaling bases, the base type scores and the player tier
anchors. Editing a number in the document changes nothing about the game; it only
makes the document wrong.

Those two sections went stale for a year, describing the model's January 2025
first-commit formula after it was replaced upstream and never re-exported. Issue
#30 has the history. `tools/tests/test_enemy_score_formula.py` now compares every
one of those tables against the port, so the same drift cannot happen quietly
again.
