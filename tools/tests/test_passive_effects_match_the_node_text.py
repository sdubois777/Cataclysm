"""Every authored passive effect matches the words of the node it is about.

WHY THIS EXISTS. Issue #936. A passive tree node says what it does in a sentence
written for a player -- "+2% increased Life Leech per point" -- and carries no
stat name and no number anywhere a machine can read. The project owner chose on
2026-08-25 to author those numbers in the design workbook, in a `Passive Effects`
sheet, which `tools/generate_datatables.py` turns into
`game/Data/PassiveEffects.csv`.

**That is two statements of one fact in two files, and the second can be edited
without the first.** A number changed in the workbook and not in the tree, or a
node renamed in the tree and not in the workbook, gives a game that grants
something the design never said. Neither errors.

AN AUTOMATED TRANSCRIPTION WAS TRIED FIRST AND WAS WRONG. Deriving the sheet from
the descriptions with a parser produced 44 rows of which about fifteen were
wrong: eight melee-only bonuses were written as global increases, a node about
damage over time DURATION was mapped to damage over time DAMAGE, and a node about
how much Fervour a character gains was mapped to a damage stat because the words
"damage over time" appear in it. So the rows were selected by reading instead,
and this is what keeps them honest afterwards.

WHAT IS ASSERTED HERE.

    every effect names a node that exists
    every effect's value appears, as a number, in that node's own description
    an effect in the `more` bucket is on a node whose description says it
      multiplies, in either of the two wordings the trees use
    every stat named is a stat some class line or attribute supplies
    every required tag is one the workbook declares
    no node grants the same stat twice, though it may grant two different ones
    every row name is its node and the index of that node's effect
    the coverage is what it is measured to be, so it can only move deliberately

WHAT THIS CANNOT CHECK, and it is worth being plain about: whether the stat
chosen is the RIGHT stat. Nothing automatic can read "+2% increased Life Leech"
and know that `life_leech` rather than `health_regen` is meant. That is why the
sheet is written by hand and reviewed. This catches the mistakes a hand-written
table actually makes -- a wrong number, a renamed node, a stat that does not
exist -- rather than a wrong judgement.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
EFFECTS_CSV = DATA / "PassiveEffects.csv"
NODES_CSV = DATA / "PassiveNodes.csv"
CLASS_STATS_CSV = DATA / "ClassStats.csv"
ATTRIBUTES_CSV = DATA / "Attributes.csv"
ITEM_BASES_CSV = DATA / "ItemBases.csv"
WEAPON_SKILLS_CSV = DATA / "WeaponSkills.csv"
WORKBOOK = REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx"

# WHICH STATS GEAR SUPPLIES IS THE GENERATOR'S RULE, imported rather than written
# out a second time here. `validate_passive_effects` in that file refuses exactly
# the rows this file refuses, and two spellings of one rule is the drift this
# whole file exists to catch.
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402

#: The value kinds a row may carry: the three buckets of the damage pipeline,
#: and a removal, which takes the stat to nothing (issue #1791). Anything else
#: is a typo. The generator's own tuple rather than a copy of it, for the reason
#: the import above gives; `test_value_kinds_match_the_engine.py` holds that
#: tuple to the names the game reads.
KINDS = set(gen.VALUE_KINDS)


def words_of(row: dict, nodes: dict) -> str:
    """The sentence a row has to agree with.

    A CAPSTONE'S OWN DESCRIPTION SAYS NOTHING ABOUT WHAT ITS OPTIONS DO.
    Issue #1029. All four Masochist capstones read "Unlocks at N points spent.
    Choose one. The choice is permanent." and the effect is in one of the three
    `OptionNDescription` columns beside it.

    **Every check in this file that compares a row against a sentence would have
    been reading the wrong sentence**, and the direction of the failure is what
    makes this worth a helper rather than a special case in each. A capstone row
    checked against "Choose one. The choice is permanent." finds no number, no
    condition wording and no "more", so the checks fail loudly the first time --
    which is how this was found. But a row whose value happens to appear in the
    boilerplate would pass for the wrong reason, and "25 points spent" contains
    a 25.

    A ROW WITH NO OPTION IS UNCHANGED, which is every row in the four trees
    except the capstones'.
    """
    node = nodes[row["Node"]]
    option = int(row.get("Option", 0) or 0)
    if not option:
        return node["Description"]

    described = node.get(f"Option{option}Description", "")
    assert described, (
        f"{row['Name']} names option {option} and {row['Node']} has no "
        f"Option{option}Description, so there is no sentence to check it "
        "against. Either the tree was re-authored or the option is wrong."
    )
    return described

#: A description saying its number multiplies rather than joining the sum.
#:
#: TWO WORDINGS FOR ONE THING, AND BOTH TREES ARE RIGHT. Issue #977. The Bulwark
#: tree writes "+1.5% damage reduction per point (multiplicative)" on all ten of
#: its multiplying nodes. The Masochist tree writes "You gain 30% more Fervour
#: from health lost to damage, and 50% less Fervour from health spent as an
#: ability cost" and never uses the word "multiplicative" anywhere. Neither tree
#: uses the other's wording.
#:
#: `docs/DECISIONS.md` settles that they mean the same thing, twice. On
#: 2026-08-14: the wording "more" and "less" is "the multipliers that apply
#: separately instead of joining the additive bucket", and that entry names
#: Masochist keystones among the twelve keystones already using it. On
#: 2026-08-17 the project owner ruled that "multiplicative means more".
#:
#: THE SECOND PATTERN NEEDS A NUMBER AND A PERCENT SIGN IN FRONT OF THE WORD, or
#: ordinary English matches: "3 or more enemies", "more than 10 meters" and "5 or
#: more affixes" are not magnitudes. It is the same expression
#: `tools/tests/test_class_passive_trees.py` uses for the same reason, kept
#: separate rather than imported because that file pins counts against the tree
#: JSON while this one reads the generated CSV.
#:
#: A THIRD ALTERNATIVE, THE BARE WORD "halved", WAS HERE AND CAME BACK OUT.
#: Issue #1009. Sanguine Ledger was the only node in the game that needed it, its
#: sentence contained no digits at all, and carrying it meant two other checks in
#: this file had to widen for the same one node. The project owner chose to
#: reword the node on 2026-08-26 instead: it now reads "your Health Regeneration
#: is reduced by 50% (multiplicative)", which the first alternative already
#: matches. **A wording that needs three checks widened at once is the wording
#: rather than the checks being wrong**, and that is the lesson to reuse.
#:
#: SO THIS PATTERN NOW ASKS FOR A NUMBER EVERYWHERE, which is what makes it worth
#: having. A sentence stating no magnitude cannot be tied to a magnitude in a
#: spreadsheet, however honest the word in it is.
#:
#: "ARE DOUBLED" BESIDE "IS DOUBLED" SINCE 2026-11-25, for Colossus Eternal's "Your health regeneration and the healing
#: you receive are doubled" (R17, accepted by the owner on 2026-11-24, so the wording is not this test's to change). The
#: plural of the same word, not a new one.
MULTIPLIES = re.compile(r"multiplicative|\b(?:is|are) doubled\b|\d+\s*%\s+(?:more|less)\b",
                        re.IGNORECASE)

#: How many rows the effects file holds altogether.
#:
#: TWO NUMBERS RATHER THAN ONE SINCE ISSUE #953, because a node may now have
#: several rows. This is the row count and `AUTHORED_NODES` below is the count of
#: nodes with at least one, which is the number that measures the tree. They were
#: the same figure while a node could grant only one stat.
#:
#: IT WENT UP FROM 24 ON 2026-08-25, when Fervour was given a way of being
#: generated: ten rows on eight Masochist nodes. Three of the ten are on the
#: tree's starting node, which grants all three Fervour rates at once and could
#: not be written down at all before #953. Issue #954.
#:
#: AND UP AGAIN BY TWO THE SAME DAY, for Pain Tolerance, which grants a maximum
#: health increase and an armour increase in one sentence. That is the other node
#: #953 was opened for and it needed no code at all.
#:
#: AND BY TWO MORE, for the first two nodes whose bonus depends on where the
#: character's health is: Last Stand and Desperate Measures. Issue #959.
#:
#: AND BY TWO MORE AGAIN, both on one node. Living on the Edge reads "While at or
#: below 35% health, +2% increased damage per point", and the project owner
#: settled on 2026-08-25 that "increased damage" on a passive node means every
#: kind of damage the character DEALS -- attack damage and spell damage -- and
#: not damage over time. So it is two rows rather than one. Issue #958.
#:
#: AND BY TWO MORE, again both on one node. Blood Rush reads "+2% increased
#: damage per point for 2 seconds after you pay a health cost", so it is the same
#: two stats, under the first condition that depends on WHEN something happened
#: rather than on what is true now. Issue #962.
#:
#: AND BY ONE, for Vicious Onslaught: "+1% increased Attack Damage per point for
#: every 5% of your maximum health that is missing". One row rather than two
#: because the node names Attack Damage outright. It is the first bonus whose
#: SIZE grows with a state rather than switching on and off with it. Issue #968.
#:
#: AND BY ONE, for Deeper Cuts: "Your skills also cost 1% of your maximum
#: health per point, in addition to any other cost." A `flat` row, because the
#: stat it supplies is zero for every class and this node is its only source.
#: Issue #970.
#:
#: AND BY ONE, for The Catalyst: "While at or below 5% health, your skills
#: have a 5% chance per point not to go on cooldown." A `flat` row carrying
#: the health threshold, because nothing else supplies the stat. Issue #973.
#:
#: AND BY TWO, both on one node. Cataclysmic Resonance reads "+1% increased
#: damage per point for 5 seconds after you take damage of a Cataclysm type
#: other than Demonic", so it is the same two damage stats under the second
#: kind of timed window. Issue #975.
#:
#: AND BY FOUR, two on each of two keystones, and they are the first keystones
#: in the project with an authored effect at all. Flesh Craver and Blood Tithe
#: are mirror images: each grants "30% more" of one of the two ways Fervour is
#: gained and "50% less" of the other. Four `more` rows, which is what those
#: words mean. Issue #978.
#:
#: AND BY ONE, for Reciprocity: "Your Retaliation damage is increased by 1% for
#: each point of Fervour you currently hold." One row, and the second bonus in
#: the project whose SIZE grows with a state rather than switching on and off
#: with it. Issue #980.
#:
#: AND BY TWO, both on one node. Grand Tithe reads "A skill whose health
#: cost is above 10% of your maximum health deals 4% increased damage per
#: point", so it is the same two damage stats under the first condition that
#: asks about the SKILL rather than about the character. Issue #983.
#:
#: AND BY THREE, all on one node. Exsanguinate reads "Every skill costs an
#: additional 15% of your current health, and every skill deals 40% more
#: damage": a `flat` row for the cost, because that stat is zero for every
#: class and this node is its only source, and the two damage stats in the
#: `more` bucket. It is the first node to hold rows in two different
#: buckets. Issue #986.
#:
#: AND BY THREE MORE, all on one node again. Point of No Return reads "You
#: cannot be healed above 50% of your maximum health, but you deal 25% more
#: damage": a `flat` row reducing the ceiling healing may reach, and the two
#: damage stats in the `more` bucket. Issue #988.
#:
#: AND BY ONE, for Deferred Payment: "10% per point of the health a skill
#: costs is not taken when the skill is used. It is taken 3 seconds later."
#: A `flat` row, because the stat it supplies is zero for every class and
#: this node is its only source. Issue #991.
#:
#: AND BY SEVEN, FOR THE THREE NODES THAT FINISH THE BLOOD TITHE BRANCH.
#: Compound Interest is two damage rows whose size grows with what the character
#: owes, issue #994. Rolling Debt is one `flat` row, the seconds one further
#: payment pushes a debt out, issue #995. The Reckoning is four: a `flat` 100
#: deferring the whole cost, the two damage stats in the `more` bucket growing
#: with what is owed, and a `flat` flag for the rules that a debt is never taken
#: on a timer, is cleared by a kill, and kills a character it passes. Issue #997.
#:
#: AND BY THREE, ONE EACH FOR THE THREE NODES THAT NEEDED A STACK COUNT THAT
#: BUILDS AND EXPIRES. Sanguine Momentum grants attack speed per stack, Blood
#: Offering grants melee damage per stack, and Carnage multiplies melee damage
#: per stack. One row each rather than two, because each names a single stat:
#: this game has no cast speed at all (#1000), and melee damage is attack damage
#: rather than both damage stats. Issues #1002, #1003 and #1004.
#:
#: AND BY FOUR, FOR THE THREE NODES THAT CHANGE HOW THE FERVOUR POOL MOVES.
#: Wounds That Feed is one `flat` flag scoped to leech healing (#1006). Sanguine
#: Ledger is two: the same flag scoped to regeneration healing, and a `more` of
#: -50 on health regeneration, which is its cost (#1007). Low Life is one `flat`
#: row granting Fervour every second below a health threshold (#1008).
#:
#: AND BY TWO, BOTH ON ONE NODE, FOR THE BREAKING POINT. Issue #985. It reads
#: "Dropping below 50% health converts all damage you take into Bleeding over 5
#: seconds. The conversion lasts 3 seconds, increased by 5% per point, and cannot
#: happen more than once every 10 seconds." That is a rule and a magnitude, so it
#: is a `flat` flag saying the rule applies and an `increased` of 5 on how long
#: one turn of it lasts.
#:
#: THE 3 SECONDS IS NOT A ROW HERE AND COULD NOT BE. This sheet carries values
#: PER POINT, and 3 seconds is the base the node's increase multiplies, so it is
#: on the Masochist's own line in the `Class Stats` sheet instead. An `increased`
#: row with no base under it is worth nothing, which is what
#: `test_every_stat_is_one_the_game_supplies` exists to refuse.
#:
#: AND BY EIGHT, FOR THE FIVE NODES THAT ASK ABOUT THE DEBUFFS THE CHARACTER IS
#: CARRYING. Issue #962. Thirst for Pain is one `increased` row on attack speed
#: conditioned on the character Bleeding. The other four scale with a count of
#: debuffs: Battle-Scarred is one row on armour, Endurance in Suffering is three
#: -- attack damage, spell damage and damage reduction -- Doctrine of Pain is two
#: `more` rows on the two damage stats, and Flagellant is one `flat` row granting
#: Fervour every second for each debuff.
#:
#: THAT IS SEVEN NODES' WORTH OF SENTENCE IN FIVE NODES, WHICH IS WHY IT IS EIGHT
#: ROWS AND NOT FIVE. "Increased damage" is two stats in this project, because a
#: character deals attack damage and spell damage and no single stat covers both.
#:
#: AND TO 91 ON 2026-08-27, FOR THE THREE NODES THAT CHANGE HOW MUCH DAMAGE THE
#: CHARACTER TAKES. Issue #1026. Six rows across three nodes: Echoes of Agony is
#: one row on `damage_over_time_taken`; Communion of Pain is three, because
#: "deal 20% more damage" is the same two damage stats as ever plus the damage
#: taken; The Edge is two, one per clause of its sentence.
#:
#: AND TO 93 ON 2026-08-27, FOR THE FIRST CAPSTONE OPTION EVER AUTHORED.
#: Issue #1029. The Final Vow's second option, "Apotheosis, but For the Mind",
#: is two rows: a flag saying the class resource pool has no maximum, and the
#: damage taken that pays for it, scaled by how much of the pool is held.
#:
#: AND TO 94 ON 2026-08-27, FOR MUTILATION MASTERY. Issue #1032. One row:
#: a flat 5 per point on the chance a melee critical strike applies
#: Bleeding, which is 40% at the node's full eight points.
#:
#: AND DOWN TO 92 ON 2026-08-27, WHEN APOTHEOSIS WAS REMOVED. Issue #1031. The
#: project owner judged the twelve Masochist capstone options poor and had all
#: twelve rewritten as pure upgrades with no drawbacks. Apotheosis was The Final
#: Vow's second option and the only one with rows behind it; Carnivore takes
#: that slot, so both of its rows describe a node that no longer exists. THIS IS
#: THE FIRST TIME THIS COUNT HAS GONE DOWN.
#:
#: AND TO 99 ON 2026-08-27, FOR THE FIRST TWO OF THE REWRITTEN CAPSTONE OPTIONS.
#: Issue #1040. Deficit is four rows -- "damage" is two stats in this sheet and
#: "missing or owe" is two scales -- and Doctrine Made Flesh is three: two for
#: the damage it multiplies per debuff, and one flat reduction of the damage a
#: debuff deals back.
#:
#: AND TO 102 ON 2026-08-27, FOR STIGMATIC. Issue #1042. Three rows: two
#: for the damage it increases per debuff carried, and one for the health
#: regeneration, which only reaches a character at all because issue #1038
#: made the regeneration step ASK for its rate rather than read the gameplay
#: attribute a scaled bonus is never folded into.
#:
#: AND TO 106 ON 2026-08-27, FOR VESSEL UNBROKEN. Issue #1039. Four rows: a flag
#: saying damage over time deals the character nothing, two for the damage each
#: debuff multiplies, and the Fervour each grants a second.
#:
#: AND TO 107 ON 2026-08-27, FOR GLUTTON. Issue #1045. ONE row, because
#: retaliation is a single stat where "damage" is two. AUTHORED_NODES does not
#: move with it: Glutton is the second option of a capstone whose other two are
#: already authored, and a capstone counts once.
#:
#: AND TO 109 ON 2026-08-27, FOR REPRISAL WAVE AND FEEDING WOUND. Issues #1047
#: and #1048. ONE row each, and both are single stats for the reason Glutton's is:
#: everything they change is about retaliation, which this sheet spells as one
#: stat. Reprisal Wave's row carries the radius in metres its own sentence
#: states; Feeding Wound's is a flag, because its sentence states a rule and
#: holds no digit at all.
#:
#: AND TO 112 ON 2026-08-27, FOR UNSTABLE AURA AND THE LAST DROP. Issues #1050
#: and #1051. Unstable Aura is one row, the 1% of missing health its nova deals
#: per point; the 5 seconds between novas and the 6 metres they reach are
#: constants of the mechanic, the way The Breaking Point's are. The Last Drop is
#: two, one per clause: a flag saying its skills cost no health, and the Fervour
#: every cast grants. Both of its rows carry `health_below`, which is a new
#: condition and the reason that option needed one.
#:
#: AND TO 116 ON 2026-08-28, FOR SYMPHONY OF PAIN AND VESSEL OF PLAGUES.
#: Issue #1033. Two rows each, one per clause. Both nodes were on the blocked
#: list until the project owner settled two readings on 2026-08-28: that
#: Symphony of Pain's "their effect on you" means the DAMAGE a debuff deals,
#: and that the number of DIFFERENT debuffs a character may carry is
#: deliberately unlimited, which made Vessel of Plagues' first clause doubling
#: nothing and got it reworded.
#:
#: Issues #1057 and #1058 added one row each on 2026-08-28. Beacon of
#: Despair states how much longer the debuffs its aura applies last and
#: Contagious Torment states the chance one enemy has of catching a debuff,
#: and both are `flat` rows because each supplies its own base and because a
#: stat reading zero is how the code knows the character has no points in
#: the node.
#:
#: AND TO 121 ON THE SAME DAY, finishing the tree. Issues #1060 and #1061:
#: one row for Empathic Link, and TWO for Wound Channeling, one per clause
#: of its sentence. Its first clause is an `increased` row, because
#: `damage_over_time_taken` has a real base of 100; its second is `flat`,
#: holding the percentage its reader turns into a fraction.
#:
#: AND TO 122 FOR WATER TO BLOOD. Issue #1067. One flag row, on the FIRST
#: OPTION of the first Masochist capstone, saying the character has traded
#: its mana pool for health.
#:
#: AND TO 130 ON 2026-08-28, FOR THE LAST THREE CAPSTONE OPTIONS THAT GRANTED
#: NOTHING. Issues #1069, #1070 and #1071. Eight rows, one per clause:
#:
#:   Rock Bottom         3   a flag saying an unpayable health cost becomes
#:                           debt instead of killing, a flag saying a drop to
#:                           low health clears that debt, and the 50 Fervour
#:                           the same drop grants
#:   Ceaseless Penance   1   a flag saying debuffs on the character do not
#:                           expire, carrying the new `health_above` condition
#:   Carnivore           4   a flag saying a hit taken grants a Carnage stack,
#:                           a flag saying Carnage has no maximum, and the 2%
#:                           more damage a stack is worth, which is two rows
#:                           because "damage" is two stats in this sheet
#:
#: AND TO 197 ON 2026-09-09, FOR THE RAVAGER AND THE RITUALIST. Issue #1463.
#: Seventy-two rows on 66 nodes: 37 rows on 34 Ravager nodes and 35 rows on 32
#: Ritualist ones, five of them on three capstone options. Every one of them is a plain per-point stat modifier the
#: node's own sentence already states, which is what made them transcribable at
#: all; the two trees were written with per-point wording on purpose.
#:
#: MORE ROWS THAN NODES BECAUSE FOUR NODES STATE TWO STATS. Thick Hide is armour
#: and maximum health, Closing Ground and Hunter's Pace are movement speed and
#: attack speed, and Long Stride is one stat but its neighbours are not.
#:
#: TWO OF THE 67 CARRY A SCALE, and it is the one scale that already existed.
#: Unspent Ruin and Banked Ruin read "for every full 20 Fervour you currently
#: hold" and "for every full 25", which is `class_resource_held` with a step of
#: 20 and of 25.
#:
#: THE REST OF THE TWO TREES IS NOT AUTHORED AND THE REASON IS NOT LAZINESS.
#: 84 of the 148 nodes need something that does not exist yet: a stat with no
#: gameplay attribute behind it (every minion node, issue #898), a condition
#: nothing can express ("while an enemy is within 4 metres"), a scale nothing
#: counts ("for each enemy your attack hits beyond the first"), or a rule rather
#: than a modifier, which is every keystone. Issue #1463 lists them one by one.
#:
#: AND TO 206 ON 2026-09-09, when the Ritualist's generator was built. Issue
#: #1518. Four rows on two nodes: the tree's starting node `Fervour` grants the
#: rate and the death bonus, and `Binding Sigils` increases both. The rate is
#: the first row in the sheet to carry the scale `minions_held`, which that
#: issue added, so it is also the first Fervour generator authored for a class
#: other than the Masochist.
#:
#: AND TO 208 ON 2026-09-11, for two Ritualist nodes that needed no new code.
#: Issue #1515. `Attendant` grants spell damage for each minion held, through
#: the scale `minions_held` that #1518 added, and `Room for One More` grants a
#: flat 30 maximum Fervour. Both stats and the scale already existed.
#: AND TO 209 ON 2026-09-12, for the Ritualist's 100-point capstone third
#: option, `Standing Apart`: "You take 25% less damage from enemies more than 6
#: metres away from you". It is the first row in the sheet to carry the
#: condition `attacker_beyond_metres`, because until that day nothing in the
#: game could answer how far away the character that struck had stood. One row,
#: one node, and the stat it moves already existed.
#: AND TO 216 ON 2026-09-12, for the seven rows that count the enemies
#: standing near a character. Issue #1597. Five Ravager nodes, and seven
#: rows rather than five: `In Among Them` says "you deal 2% more damage"
#: without naming a type, which the decision of 2026-08-25 makes attack
#: damage AND spell damage, and `Wade In` names two stats in one sentence.
#: AND TO 223 ON 2026-09-13, for the six nodes that were the ONLY six of the 73
#: unbuilt Ravager and Ritualist nodes that could be authored at all. Issue
#: #1718 surveys the other 67 and names the mechanism each waits on. Seven rows
#: rather than six: `Wearing Blows` grants a chance at both debuffs in one
#: sentence.
#:
#: FIVE OF THE SEVEN ARE FLAT AND NOT INCREASED. `CrippleChance` and
#: `WeakenChance` both start at zero, and the pipeline computes
#: `(base + flat) * (1 + increases)`, so an increase against a base of nothing
#: is worth nothing. `bleed_on_crit_chance` and `debuff_spread_chance` are the
#: existing rows of that shape; `crit_chance` uses `increased` and is right to,
#: because it has a real base of 5.
#: AND TO 238 ON 2026-09-13, for the fifteen rows the three minion stats
#: allowed once they stopped being refused. Issue #1733. Thirteen nodes granting
#: increased Minion Damage, Health or Attack Speed, plus two rows for
#: `Bound Servants`, the first option of the Ritualist's 25-point capstone,
#: which reads "Your minions deal 25% increased damage and have 25% increased
#: health" and had never granted anything.
#:
#: RE-DERIVED FROM THE REGENERATED FILE RATHER THAN ADDED TO. Incrementing a
#: count preserves a wrong one.
#:
#: AND TO 240 ON 2026-09-13. Two Ravager nodes, `Run Them Ragged` and `Nothing
#: Left In Them`, which are the first rows in the game to ask what ailment the
#: character being hit is carrying. Issue #1515. A third node in the same branch,
#: `Wearing Them Down`, has its condition built and no row: it grants increased
#: DAMAGE REDUCTION, and which stat that row should target is with the project
#: owner on issue #1748.
#:
#: AND TO 242 ON 2026-09-13. Two more nodes, `Cornered Quarry` and `Broken Will`,
#: which are the first rows in the game to ask how much health the character
#: being HIT has left. Issue #1515. Every health predicate before them read the
#: character's own health or a cost.
#:
#: AND TO 245 ON 2026-09-13. Three rows for ONE capstone option -- `The Final
#: Pact`'s second, "Each minion you have grants you 4% more damage and 4%
#: increased Maximum Energy Shield". **No new mechanism at all**: `minions_held`
#: already existed and `Masochist_capstone_100#5` and `#6` are the same sentence
#: shape with a different scale.
#:
#: THREE ROWS FOR ONE OPTION IS THE UNQUALIFIED WORD "DAMAGE". This project
#: writes it as `attack_damage` plus `spell_damage`, which is why the damage half
#: is two rows and the energy shield half is one.
#:
#: AND TO 246 ON 2026-09-13. ONE row, for `Cold Reading`
#: (`Ritualist_basic_c_a2`): "+2% increased Spell Damage per point while your
#: Energy Shield is full". Issue #1515. It is one row and not two because the
#: node names `Spell Damage` specifically rather than the unqualified word the
#: entry above is about.
#:
#: IT NEEDED A NEW PREDICATE, `energy_shield_at_maximum`. Nothing could read an
#: energy shield at all: `class_resource_at_maximum` asks the same question about
#: a different pool, and the six health predicates read health. The condition and
#: the row land together, which is what `target_health_below` did two changes
#: ago rather than a choice made here.
#:
#: AND TO 247 ON 2026-09-14. ONE row, for `Wearing Them Down`
#: (`Ravager_basic_c_b2`): "+2% increased Damage Reduction per point against
#: enemies you have Weakened". Issue #1515, under the project owner's ruling on
#: issue #1748 that the node grants increased damage reduction rather than less
#: damage taken.
#:
#: IT NEEDED NO NEW PREDICATE AND ONE ARGUMENT. `opponent_carries_weaken`
#: already existed, wired at both ends and used by no row -- but the damage
#: reduction lookup in `UCataclysmDamageCalculation::Resolve` was the one
#: defender-side lookup of seven that did not pass the blow record, so a row
#: landing on it found an empty container and granted nothing. The row and that
#: argument land together, which is the same shape as the condition and the row
#: landing together in the entry above.
#:
#: AND TO 249 ON 2026-09-14. Two rows, for the Ravager's `Dragging Weight`
#: (`Ravager_basic_c_a1`) and `Sapped` (`Ravager_basic_c_b1`), which raise how
#: large a Cripple and a Weaken this character applies. Issue #1767.
#:
#: BOTH ARE `increased` ROWS, WHICH IS THE OPPOSITE OF THE TWO NODES DIRECTLY
#: ABOVE THEM ON THE TREE and the thing to get right here. `Ravager_basic_c_a0`
#: and `Ravager_basic_c_b0` grant the chance to apply the same two ailments and
#: are authored `flat`, because `cripple_chance` starts at zero and an increase
#: against zero grants nothing. `cripple_magnitude` starts at 100, supplied by
#: `UCataclysmPlayerClassStats::EngineSuppliedBases`, so a `flat` row would add
#: three percentage points to a hundred instead of three per cent of it.
#: AND TO 253 ON 2026-09-14. Four rows, and they are the rows that make four
#: nodes actually do something in play: the Ritualist's `Dominion`
#: (`Ritualist_keystone_a_kA`), `Crowned` (`Ritualist_keystone_a_kC`) and
#: `The Swarm` (`Ritualist_keystone_b_kA`), and the Ravager's `Spreading Hurt`
#: (`Ravager_basic_c_c0`). Issue #1718. Every stat and condition they name was
#: built in an earlier change; until these rows existed, all four nodes granted
#: nothing.
#:
#: THREE ARE `flat` AND ONE IS `increased`, for the reason the entry above
#: gives. `possession_threshold_bonus` (removed 2026-12-20), `minion_reserve_reduction`
#: and `minion_cap_bonus` all start at zero, so an increase against them would grant
#: nothing; `area_of_effect` starts at 100, so a flat row would add four
#: percentage points instead of four per cent.
#:
#: `Crowned` IS A POSITIVE 5 AND NOT A NEGATIVE 5, and that is not a style
#: choice. `UCataclysmCombatAttributeSet::PreAttributeChange` floors every
#: attribute in that set at zero, so a bonus of -5 is stored as 0 and the node
#: does nothing at all. The stat names the SIZE of the reduction and the one
#: read site subtracts it, which is how `healing_ceiling_reduction` and the
#: other four `_reduction` stats in this project are already spelled.
#: AND TO 268 ON 2026-09-14. Five rows on three Ravager nodes, none of which
#: held a row before: the tree's starting node `Fervour`
#: (`Ravager_basic_spine_000`) takes THREE, because its one sentence states
#: three separate things -- a rate from nearby enemies, a decay rate, and the
#: radius that stops the decay -- and each is its own stat. `Held Ground`
#: (`Ravager_basic_d_b0`) and `No Ground Given` (`Ravager_keystone_d_kC`) take
#: one each. Issue #1515.
#:
#: ONE OF THE FIVE IS `increased` AND THE OTHER FOUR ARE `flat`, which is the
#: exception the rule above describes rather than a lapse.
#: `fervour_per_enemy_in_reach` is zero for every character until the starting
#: node grants it flat, so Held Ground's "+2% increased Fervour gained from
#: enemies near you" has that flat value to multiply.
#: AND TO 270 ON 2026-09-16. Two rows on two Ravager nodes, neither of which
#: held a row before: `Wrung Out` (`Ravager_basic_d_c1`), the tree's first
#: Fervour spender, and `Grinding Halt` (`Ravager_keystone_c_kC`), which grants
#: the starting node's rate over crippled enemies only. Issue #1515.
#: AND TO 273 ON 2026-09-16. Three rows on three Ravager nodes, none of which
#: held a row before, and all three read how many enemies one attack struck
#: together: `Cleaving Arc` (`Ravager_basic_b_a2`), `Bought With Ruin`
#: (`Ravager_basic_b_b2`) and `Sundering` (`Ravager_keystone_b_kA`). Issue
#: #1515. The same workbook turn renamed the Stat of two Ritualist rows,
#: which moves no count.
#: AND TO 276 ON 2026-09-16. Three rows that needed no new stat of their own:
#: the Ravager's starting node `Fervour` (`Ravager_basic_spine_000`) takes a
#: fourth, "1 for each enemy your attacks hit"; `Press the Advantage`
#: (`Ritualist_basic_a_b2`) takes its first; and The First Onslaught's option
#: `Headlong` (`Ravager_capstone_25`, option 3) takes a second, for its
#: clause "your first melee attack after moving 5 metres deals 50% increased
#: damage". Issue #1515.
#: AND TO 280 ON 2026-09-17. Four rows, one on each of four nodes that held
#: none: `Weight Against Them` (`Ravager_capstone_100`, option 2) and `Drawn
#: Deep` (`Ritualist_basic_d_a2`), on the damage reduction and maximum mana
#: scales; `Long Hold` (`Ravager_capstone_50`, option 3) and `Fed by the
#: Fallen` (`Ritualist_capstone_50`, option 2), on the two death stats that
#: cost nothing. Issue #1515.
#: AND TO 282 ON 2026-09-17. Two rows for `Never Lets Go`
#: (`Ravager_capstone_25`, option 2), which needed nothing built: a
#: hundred `cripple_chance`, and 20% increased attack damage under the
#: condition that already existed for a crippled target. Issue #1515.
#: AND TO 285 ON 2026-09-17. Three Ritualist rows, one on each of three
#: nodes that held none: `Every One Bursts` (`Ritualist_keystone_b_kB`), a
#: flag of one; `Volatile` (`Ritualist_basic_b_a2`), 3% increased explosion
#: damage a point; and `Ritual Focus` (`Ritualist_keystone_d_kB`), the
#: FIRST REMOVAL ROW IN THIS SHEET -- twenty-five exist on the Enchantment
#: Effects sheet, and none had gone through the passive-effects path
#: before. Issue #1515.
#:
#: AND 286 SINCE THE CONDUIT KEYSTONE WAS GIVEN ITS ROW, on 2026-09-17:
#: `Ritualist_keystone_spine_003` grants `minion_hits_count_as_yours` as a flag
#: of one, which is what makes a minion's hit and kill count as its summoner's.
#: The engine read that stat from the day before; until this row there was
#: nothing in the data to grant it, so the keystone did nothing in play.
#:
#: AND TO 288 ON 2026-09-18, when `Behind the Veil`
#: (`Ritualist_keystone_spine_002`) was given its TWO rows:
#: `minions_draw_nearby_enemies_metres` at 10 and
#: `minions_draw_nearby_enemies_minimum` at 3. It is the same shape as the
#: entry above and for the same reason -- the engine read both stats before any
#: row granted them -- and it is two rows rather than one because the node
#: states two numbers, a reach and a count, and a reader of the rows must see
#: both.
#:
#: AND TO 290 ON 2026-09-18, when `Set Against It` (`Ravager_basic_a_b1`) was
#: given its two rows: +2% increased damage reduction and +3% increased attack
#: damage per point, both conditioned on holding 50 or more Fervour. Two rows
#: because the node states two bonuses, and no scale on either: "per point" in a
#: node's sentence means per PASSIVE point spent, which is what the three
#: unscaled rows above and the Masochist's low-life nodes already show.
#:
#: AND TO 292 ON 2026-09-18, for the two keystones that turn one pool into
#: another: `Ravager_keystone_a_kC` Weight Bearing, 1 armour for every 10
#: maximum health, and `Ritualist_keystone_d_kC` Vessel, 1 Fervour for every 20
#: maximum mana. One row each, both flat and both scaled, and both nodes had
#: none before.
#:
#: AND TO 294 ON 2026-09-23, for `Ravager_keystone_c_kA` Attrition: flat 100
#: `cripple_chance` and flat 100 `weaken_chance`, each for melee attacks only.
#: Unwritable until an ailment chance was asked for with the skill's tags,
#: which `UCataclysmAilments::ChancesFor` now does.
#:
#: AND TO 295 ON 2026-09-23, for `Ritualist_basic_b_c0` Kept Longer: +3%
#: increased `minion_duration` per point, a stat with no attribute that
#: `ACataclysmMinion::Spawn` reads on the lifetime a summoning states.
#:
#: AND TO 296 ON 2026-09-23, for `Ravager_basic_c_stem2` Deeper Hurt: +3%
#: increased `cripple_and_weaken_duration` per point, read by
#: `UCataclysmAilments::Apply` where a Cripple or a Weaken is created.
#:
#: AND TO 297 ON 2026-09-23, for `Ravager_keystone_b_kC` Overreach: 2 metres of
#: `melee_reach_metres`, flat, for `Type.Melee` skills, read by
#: `UCataclysmSkillTemplate::MeleeReachBonusCm` on a strike's reach and the
#: basic attack's walk.
#:
#: AND TO 299 ON 2026-09-23, for `Ritualist_keystone_a_kB` Press-Ganged and
#: `Ritualist_keystone_b_kC` Rekindled: flat `minion_death_replaced_every_seconds`
#: 10 and `minion_explosion_replaced_every_seconds` 5, read by
#: `UCataclysmSummonSkill::ReplaceLost` after a commanded death.
#:
#: AND TO 300 ON 2026-09-24, for `Ravager_basic_b_b0` Two Hands: 3% increased
#: `attack_damage` per point while `wielding_two_handed_weapon`.
#:
#: AND TO 302 ON 2026-09-24, for `Ritualist_basic_a_b0` Set Upon and the first
#: option of `Ritualist_capstone_100`, Set the Pack On: `minion_damage` 2%
#: increased per point and 25% more, each while
#: `target_damaged_by_you_within_seconds` 2.
#:
#: AND TO 315 ON 2026-09-24, for the nine Demonic options built engine first:
#: two rows each for Shared Ruin, Nothing Stops It, Rendering Blows and Ground
#: Down, and one each for Sacrificial Ward, Cast from Ward, No Second Wind,
#: Nothing Wasted and Shared Blood, every one flat. Issue #1515.
#:
#: AND TO 321 ON 2026-09-25, for the last six Demonic options built engine
#: first, one flat row each: Nowhere to Run, Both Hands Full, Shoulder Through,
#: Follow Through, A Second Self and Chorus. Issue #1515.
#:
#: AND TO 323 ON 2026-09-25, for the two "At 4 points:" clauses, each a row
#: with `MinPoints` 4 on a node that already had one: Scarred Plate's
#: `crowd_control_resistance` and Set Stance's `knockback_suppressed`. The
#: nodes already counted, so `AUTHORED_NODES` does not move. Issue #1755.
#:
#: AND TO 324 ON 2026-09-27, for the Ritualist's risen imps: a third row on the
#: starting node, `curse_death_raises_imp` flat 1. The node already counted, so
#: `AUTHORED_NODES` does not move. Issue #1479.
#:
#: AND TO 325 ON 2026-09-30, for Every Swing Lands' arc: a second row on
#: `Ravager_keystone_spine_002`, `melee_arc_full_circle` flat 1. The node
#: already counted, so `AUTHORED_NODES` does not move. Issue #1515.
#:
#: AND TO 364 ON 2026-11-24, for the Demonic tree rework the project owner
#: approved that day: the Masochist 126 to 150, the Ravager 103 to 113 and the
#: Ritualist 92 to 97. Most of the 39 are the "for every N points" steps that
#: replaced per-point values below 1 (question 4 of the Masochist audit), one
#: row per step: Brutal Determination and Deeper Cuts five each, Battle-Scarred,
#: Bloodletting, Blood Coin and The Breaking Point four each, Rolling Debt three.
#: The rest are second clauses and "At N points:" bonuses, less the drawbacks
#: removed from six Masochist keystones. Every node that changed already had a
#: row, so `AUTHORED_NODES` does not move.
#:
#: AND TO 427 ON 2026-11-24, for the three Death trees' first rows beside the
#: rework's: 63 rows on 49 nodes, every one a stat, condition and scale the game
#: already had, written by `tools/reapply_death_trees_workbook.py`. Seventeen are
#: the Soul Collector's (its starting node's damage half among them), nine the
#: Necromancer's (its starting node's within-10-metres half among them) and 37
#: the Shadow's (Counterstroke's first half among them, and Through and
#: Through's four steps and Untouched's three). Six "damage" sentences are two
#: rows each, one on attack damage and one on spell damage, and so is Restless
#: Host, which raises minion damage and minion health.
#:
#: AND TO 459 THE SAME DAY, for the Death classes' kill generator (slice B): 32
#: rows on 16 more nodes and on the two starting nodes. The Soul Collector's
#: starting node gains eight (five rungs of Fervour a kill, the decay, two
#: graces) and the Shadow's four; Tithe of the Dead, Reaper's Share, Hungry for
#: the Strong, Grave Patience (two steps), Cold Storage, Hoarder, Slow Exhale,
#: Momentum, Siege of One, Quarry, Big Game, Hunter's Eye, Between the Dead,
#: Killing Pace (two), Light Feet (two). Measured then: the Soul Collector 34
#: rows on 21 nodes, the Necromancer 9 on 8, the Shadow 52 on 36.
#:
#: AND TO 498 ON 2026-11-25, for the Death trees' slice C1: 39 rows on sixteen
#: nodes and options that today's rows state whole, the first passive action
#: rows among them. Measured then: the Soul Collector 48 rows on 24 nodes, the
#: Necromancer 19 on 15, the Shadow 67 on 41.
#:
#: AND TO 525 ON 2026-11-25, for the Death trees' slice C2: the Soul Collector's
#: Siphon and the eleven nodes of its limb, 27 rows. Measured then: the Soul
#: Collector 75 rows on 36 nodes.
#:
#: AND TO 529 THE SAME DAY, for slice C3a's three nodes that are rows on the
#: record of Fervour spent: Spent Breath (two), Quick Kindling and Burnt
#: Offering. The Soul Collector 79 rows on 39 nodes.
#:
#: AND TO 535 THE SAME DAY, for slice C3b's six: Feast, Spirit to Mana, Ashen
#: Ward, Soul Furnace and Turn of the Wheel, each one action row sized by what a
#: spend carried, and Bound Offering. The Soul Collector 85 rows on 45 nodes.
#:
#: AND TO 539 THE SAME DAY, for slice C3c: Cinders Kept, Phylactery (the third
#: vow's first option) and the Shadow's Borrowed Step, whose "40 Fervour, reduced
#: by 2 per point" is two rows. The Soul Collector 87 rows on 46 nodes, the
#: Shadow 69 rows on 42.
#:
#: AND TO 547 THE SAME DAY, for slice C3d: the four Soul Collector vows'
#: threshold clauses, Generous Count, Steady Count (two) and Long Shadow. The
#: Soul Collector 95 rows on 50 nodes.
#:
#: AND TO 549 THE SAME DAY, for slice C3e: Empty Hands and Chained Souls. The
#: Soul Collector 97 rows on 52 nodes.
#:
#: AND TO 560 THE SAME DAY, for slice C4a: Soul Tide, Gleaning, Thinning the
#: Herd, and the Shadow's Death's Patience, Flicker, Clean Kill (four, one at each
#: second point) and Hunting Leap (two).
#:
#: AND TO 564 THE SAME DAY, for slice C4b1: Any Fuel, Borrowed Time (two, one at
#: each third point) and Kindred Fires. The Soul Collector 104 rows.
#:
#: AND TO 570 THE SAME DAY, for slice C4b2: Reclaimed, Claimed (four, one at each
#: second point) and Death's Toll. The Soul Collector 110 rows.
#:
#: AND TO 573 THE SAME DAY, for slice C4c1: Passed On (two: the explosion and
#: its radius) and The Ferryman (vow 200, option 2). The Soul Collector 113 rows.
#:
#: AND TO 576 THE SAME DAY, for slice C4c2: Grim Wake (two, attack and spell
#: damage) and the Shadow's Blood Debt. The Soul Collector 115 rows.
#:
#: AND TO 582 THE SAME DAY, for slice C4d1: the Shadow's starting node's "2 for
#: each critical strike you land", Telling Blows, Reaper's Edge (two: the
#: execute and the doubled payment), Relentless and Chain Execution.
#:
#: AND TO 584 THE SAME DAY, for slice C4d2: Patient Blade and Death by Inches.
#:
#: AND TO 589 THE SAME DAY, for slice C4d3: Wearer of the Dead's five worn
#: modifiers. The Soul Collector 122 rows.
#:
#: AND TO 604 THE SAME DAY, for slice C6a: Brim (three), Slip, Find the Rhythm,
#: Sidestep and Keep the Count (two each, one at each step), Soul Barrage,
#: Lasting Wounds (two, Poison and Bleed), Twin Step and Riposte.
#:
#: AND TO 611 THE SAME DAY, for slice C6b1: From Behind, Opening Strike (three),
#: Venomed Prey (two) and Hit and Run.
#:
#: AND TO 615 THE SAME DAY, for slice C6b2: Arrival and Glancing Cuts (two
#: each, attack and spell damage).
#:
#: AND TO 623 THE SAME DAY, for slice C6b3: Opening Found (two), Reaper's Due
#: (two), Tear Loose, Read the Blow, Hunting Ground and Vigil Over the Strong.
#:
#: AND TO 629 THE SAME DAY, for slice C6b4: Festering (five, one at each 2nd
#: point) and Twice Answered.
#:
#: AND TO 636 THE SAME DAY, for slice C6c: Miser's Grip, Soulbound (two),
#: Overflow (two) and Unbroken Chain (two, at 4 and 8 points).
#:
#: AND TO 649 THE SAME DAY, for slice C6d1: Gravekeeper's Hide (two), Shielding
#: Ranks, Steadfast Among Them (two), Ringed in Bone (two), Cold Hands, Grave
#: Cold (two), Hasty Dead (two) and Grave Pact.
#:
#: AND TO 653 THE SAME DAY, for slice C6d2: Death Ward, Bone Knit, Marrow Feast
#: and Avenging Dead. AND TO 654 FOR ITS MARSHAL. AND TO 657 FOR ITS SHARED
#: LEECH, ETERNAL ARMY AND BOUND BONES.
#:
#: AND TO 662 THE SAME DAY, for slice C6e: Deathmark (four) and Two Marks. AND
#: TO 663 FOR ITS HOLLOW STEP. AND TO 669 FOR ITS LETHAL DOSE, BLADE ECHO,
#: THOUSAND CUTS, INTERPOSE AND GUARD THE MASTER (TWO).
#:
#: AND TO 373 ON 2026-11-24, for the War classes' Fervour (slice C of
#: `plan_death_and_war.md`): nine rows on the three War starting nodes, which had
#: none. The Bulwark's three (hit taken, block, decay), the Berserker's two
#: (critical strike, decay) and the Saboteur's four (trap placed, gadget placed,
#: trap triggered, device hit). Three new nodes, so `AUTHORED_NODES` moves too.
#:
#: AND TO 421 ON 2026-11-25, for slice D of `plan_death_and_war.md`: forty-eight
#: rows on thirty War nodes that had none, every one data alone, seven of them the
#: spell damage half of a plain "damage". Written by
#: `tools/reapply_war_data_rows_workbook.py`, which lists them.
#:
#: AND TO 429 ON 2026-11-25, for the Berserker's states (slice B29): eight rows
#: on Wrath, Frenzy and Berserking, which had none
#: (`tools/reapply_war_berserker_states_workbook.py`).
#:
#: AND TO 449 ON 2026-11-25, the War riders: twenty rows on six Berserker and
#: four Bulwark nodes that had none (`tools/reapply_war_riders_workbook.py`).
#:
#: AND TO 465 THE SAME DAY, the Fervour spends: sixteen rows on Warmonger, Cut
#: and Run (a capstone option), Iron Will, Undying, Cleave and Blood Tithe
#: (`tools/reapply_war_fervour_spends_workbook.py`).
#:
#: AND TO 481 THE SAME DAY: sixteen rows on Riposte, Vengeful Discharge and
#: Crimson Tide (`tools/reapply_war_riposte_discharge_tide_workbook.py`).
#:
#: AND TO 488 THE SAME DAY: seven rows on Snap Back, Sprung, Emergency Protocol
#: and Support Network, the Saboteur's device conditions that need no code
#: (`tools/reapply_war_saboteur_devices_workbook.py`).
#:
#: AND TO 494 THE SAME DAY: six rows on Razor Instincts, Sentry Network, Ambush,
#: Overcautious and Overwhelming Presence, on the event and the four conditions
#: the same branch adds.
#:
#: AND TO 517 THE SAME DAY: twenty-three rows on fifteen Saboteur nodes, the
#: survey's groups A and B (`tools/reapply_war_saboteur_rows_workbook.py`).
#:
#: AND TO 520 THE SAME DAY: Durable Modifications' three rows, on the Max Points
#: column and the at-or-below condition.
#:
#: AND TO 532 THE SAME DAY: twelve rows on Skull Splitter, Deathmark and Blood
#: Price (`tools/reapply_war_skull_deathmark_blood_workbook.py`).
#:
#: AND TO 540 THE SAME DAY: eight rows of the Saboteur's trap timing
#: (`tools/reapply_war_saboteur_trap_timing_workbook.py`, the C1 plan).
#:
#: AND TO 543 THE SAME DAY: Thin Air's two rows and Calculated's 6-point row
#: (`tools/reapply_war_saboteur_thin_air_workbook.py`, the C5 plan).
#:
#: AND TO 552 THE SAME DAY: nine rows on eight War vow options
#: (`tools/reapply_war_vows_v1_workbook.py`).
#:
#: AND TO 559 THE SAME DAY: seven rows of the War vow options' second slice,
#: V2a (`tools/reapply_war_vows_v2a_workbook.py`): Unbridled's two, Opportunist,
#: Unbridled's two, Opportunist, Unstoppable's pin, Titan, Ragnarok's doubling and Bastion.
#:
#: AND TO 564 THE SAME DAY: five rows of V2b (`tools/reapply_war_vows_v2b_workbook.py`): Warlord, Pure Carnage,
#: Ragnarok's shockwaves, Blood Oath and Spiteful Guard.
#:
#: AND TO 565 THE SAME DAY: The Unbreakable Wall's flag, by the owner's ruling
#: (`tools/apply_war_owner_rulings_2026_11_25.py`).
#:
#: AND TO 570 THE SAME DAY: five rows of V3a (`tools/reapply_war_vows_v3a_workbook.py`): Thornwall's stack, Wrath
#: Incarnate's pulse, Absorb and Return's share for big hits, and Eternal Hunger's cap and decay.
#:
#: AND TO 574 THE SAME DAY: four rows of V3b (`tools/reapply_war_vows_v3b_workbook.py`): Colossus Eternal's flag, save
#: and bonus from current health, and Thousand Deaths' chain.
#:
#: AND TO 576 THE SAME DAY: two rows of V4a (`tools/reapply_war_vows_v4a_workbook.py`): Baited's taunt and Trail of
#: Wire.
#:
#: AND TO 578 THE SAME DAY: two rows of V4b (`tools/reapply_war_vows_v4b_workbook.py`): Counterfire and Magnum Opus.
#:
#: AND TO 583 THE SAME DAY: five rows of V5a (`tools/reapply_war_vows_v5a_workbook.py`): Lightning Rod, Creeping
#: Mines' two, Where They Fall and Crossfire.
#:
#: AND TO 585 THE SAME DAY: Scrap Mines' two rows, on `gadget_destroyed` and `gadget_expired`
#: (`tools/reapply_war_vows_v5b1_workbook.py`, V5b1).
#:
#: AND TO 588 THE SAME DAY: Cat's Cradle's three flat rows, its reach, its pin and the seconds between pins
#: (`tools/reapply_war_vows_v5b2_workbook.py`, V5b2).
#:
#: AND TO 589 THE SAME DAY: Walking Arsenal's reach (`tools/reapply_war_vows_v5b3_workbook.py`, V5b3).
#:
#: AND TO 590 THE SAME DAY: Titanfall's action row (`tools/reapply_war_titanfall_workbook.py`).
#:
#: AND TO 592 THE SAME DAY: Bolted Together's reach and its "more" (`tools/reapply_war_vows_v5c_workbook.py`, V5c).
#:
#: AND TO 897 ON 2026-11-25, when the Death line met the War line (the Death trees'
#: bundle 3 merge): the Death line's 669 and the War line's 592 less the 364 both had.
#:
#: AND TO 898 THE SAME DAY: Slippery's "After successfully evading, gain 3 Fervour"
#: (`tools/reapply_saboteur_slippery_workbook.py`), window death3-w1's second pass. Its node already had a row.
#:
#: AND TO 899 ON 2026-11-26: the Bulwark's Fervour for a kill, on its starting node
#: (`tools/reapply_war_bulwark_kill_fervour_workbook.py`, the final bundle).
#: AND TO 998 ON 2026-11-26, THE DEATH LINE'S FINISHING BUNDLE, every slice: C's 22 rows
#: (`tools/reapply_death_finish_c_workbook.py`), E's six (`tools/reapply_death_finish_e_shadow_workbook.py`), D's 32
#: (`tools/reapply_death_remains_workbook.py`), A's ten (`tools/reapply_death_finish_soul_collector_workbook.py`) and
#: B's 29 (`tools/reapply_death_finish_b_workbook.py`), on 899.
#: AND TO 1003 ON 2026-11-27, the Soul Collector keystone rework (issue #2951,
#: `tools/reapply_soul_collector_keystones_rework_workbook.py`): twenty nodes rewritten, 37 rows out and 42 in.
#: AND TO 1007 THE SAME DAY, THE AURA RESERVATION (`tools/apply_aura_reservation_2026_11_27.py`), on 1003: one row
#: on each of four nodes that already had rows -- Wider Vessel, Reserve, Beacon of Despair and Aura of Pain.
#: AND TO 1046 THE SAME DAY, THE WAR TREES' DATA ROWS (`tools/reapply_war_trees_data_rows_workbook.py`), on 1007: 39
#: rows on 23 War nodes that had none.
#: AND TO 1082 THE SAME DAY, ENGINE SLICE E1's ROWS on the same script: 36 rows on 20 War nodes that had none.
# 1,181 SINCE THE WAR TREES' ENGINE SLICES E2, E3 AND THE RIDERS (2026-11-27): 99 more rows.
#: AND TO 1231 ON 2026-11-28, THE WAR TREES' WINDOW 2 (`E4_NODES` in `tools/reapply_war_trees_data_rows_workbook.py`),
#: on 1181: 50 rows on 27 Saboteur nodes that had none, the data rows and engine slice E4's.
#: AND TO 1232 ON 2026-11-28, THE WAR WEAPON SKILLS' SLICE WS1 (issue #2972): Colossus's one row (`WS1_NODES`).
#: AND TO 1231 ON 2026-12-02, THE SABOTEUR REWORK'S SLICE (a) (`tools/reapply_saboteur_rework_workbook.py`): Scrap
#: Mines' `gadget_expired` row taken out, since the gadgets now stand until destroyed. Thin Air's two rows are replaced
#: by two and Tinkerer's is rewritten in place.
#: AND TO 1213 ON 2026-12-19, THE OWNER'S EDIT OF THE SOUL COLLECTOR TREE, slice 2
#: (`tools/reapply_soul_collector_tree_edit_workbook.py`): eleven nodes rewritten in place, 18 rows fewer, because every
#: "for every N points" ladder became one row a point -- Kill Chain 8 to 2, Sapping Cold 13 to 5, Soul Fuel 4 to 2,
#: Stolen Strength and Lingering Pull 2 to 1 each.
#: AND TO 1214 ON 2026-12-20, THE SOUL COLLECTOR TREE'S SLICE 3, THE SECOND VOW
#: (`tools/reapply_soul_collector_second_vow_workbook.py`): Death's Focus's two rows replace Second Wind's two, Unspent's
#: one replaces the old Death's Focus's one, and Wearer of the Dead gains its Fervour gate's row.
#: AND TO 1196 ON 2026-12-20, THE OWNER'S EDIT OF THE SHADOW TREE, slice S2
#: (`tools/reapply_shadow_tree_edit_workbook.py`): ten nodes rewritten in place, 18 rows fewer -- Festering 5 to 1,
#: Clean Kill 4 to 1, Wearing Cut 8 to 2, Find the Rhythm 2 to 1, Through and Through 4 to 1 and Untouched 3 to 1, each
#: ladder made one row a point, and Perfect Hunter 1 to 2.
#: AND TO 1194 ON 2026-12-20, THE SOUL COLLECTOR TREE'S SLICE 4, THE THRESHOLDS AND THE KILLS
#: (`tools/reapply_soul_collector_thresholds_and_kills_workbook.py`): Last Breath's three stepped rows become one row a
#: point, and Generous Count's and Tolling Count's one row each is rewritten in place.
#: AND STILL 1194 AFTER THE SOUL COLLECTOR TREE'S SLICES 7, 5 AND 8, IN ONE WRITE
#: (`tools/reapply_soul_collector_vows_workbook.py`): ten nodes and options rewritten in place, Full Lantern one row
#: more and Unbroken Chain one fewer.
#: AND TO 1192 ON 2026-12-20, THE SHADOW TREE'S SLICE S3 (`tools/reapply_shadow_tree_c_plus_plus_workbook.py`):
#: Sidestep's two rows removed with the node, Keep the Count's two become What Doesn't Kill You's one, Slow Exhale's one
#: is rewritten in place, and Quick Ward adds one.
#: AND TO 1194 ON 2026-12-20, THE OWNER'S RITUALIST TREE EDIT (`tools/reapply_ritualist_tree_edit_workbook.py`): For the
#: Horde's two rows (the shield removed, and Fervour from the shield before its removal) replace Cast from Ward's one,
#: The Maddening Swarm's one row replaces The Swarm's, and Hive Mind's two (the reserve added and the auras its
#: minions carry) replace Press-Ganged's one.
#: AND THEN, ON 2026-12-21, THE "EVERY POINT PAYS" BATCH'S SECTION B
#: (`tools/reapply_every_point_pays_workbook.py`): thirteen nodes' "for every N points" ladders. 61 rows are replaced
#: by 16 -- one row a point for each ladder, Lingering Rot's 4 seconds fixed from the first point among them -- and 3
#: are kept as they were (Crimson Tide's instant leech at 5, The Breaking Point's flag, Mantle of Bone's): 45 fewer.
#: AND ITS SECTION A: Blood Tithe's 50% Maximum HP becomes 20% from the first point and 5% a point, and Chain
#: Reaction gains 3% trap damage a point, two more; Shared Leech and Overkill keep their counts.
#: Together: 1194, less 45, plus 2.
#: 1153 SINCE THE OWNER'S BULWARK TREE EDIT (2026-12-21): Battle Scars gains its slower decay out of combat and Shield
#: Oath's one row becomes two (block chance doubled, half removed by each block); every other node rewritten keeps its
#: count. 1154 SINCE ITS SLICE 2: Unbroken gains the share of each hit taken from Fervour beside its stun immunity,
#: and Bloodied but Unbroken's one row is replaced by one. 1155 SINCE ITS SLICE 3: Last Resort's cap on its heal is a
#: stat row beside the heal.
#: 1156 SINCE THE OWNER'S BERSERKER TREE EDIT (2026-12-21, `tools/reapply_berserker_tree_edit_workbook.py`): Iron Will,
#: Vital Strikes and Crimson Pact each go from one row to two, Unstoppable from three to one, and Weaving, Thick Skin,
#: Cut and Run and Eternal Hunger keep their counts.
#: 1160 SINCE THE OWNER'S RAVAGER TREE EDIT (2026-12-21, `tools/reapply_ravager_tree_edit_workbook.py`): Overreach and
#: Ground Down each gain one, No Ground Given two (a decay stopped for each of the three stats that hold one) and the
#: Shadow's Siege of One one, and Nothing Moves You goes from four to three; every other node rewritten keeps its count.
#: 1245 SINCE THE SINGULARITY'S TREE, STAGE 1 (2026-12-21, `tools/reapply_singularity_tree_workbook.py`): 76 rows on its
#: 48 nodes that work, and nine on four nodes of other classes whose sentence speaks of Fervour decay in general and now
#: reaches all four kinds of it: Battle Cry and Reaper's Due three each, Siege of One two and No Ground Given one.
#: 1249 SINCE THE OWNER'S NECROMANCER TREE EDIT (2026-12-21, `tools/reapply_necromancer_tree_edit_workbook.py`): Many Made
#: One and Festering gain two each, the starting node Fervour and Gathering Dark one each, and Strength in Numbers goes
#: from three to one; every other node rewritten keeps its count.
#: 1240 SINCE THE OWNER'S MASOCHIST TREE EDIT (2026-12-21, `tools/reapply_masochist_tree_edit_workbook.py`): sixteen new
#: rows for twenty-five on fifteen nodes and options. The old ones said "damage" on seven of them, which is two rows each.
#: 1241 SINCE THE OWNER'S SABOTEUR TREE EDIT (2026-12-21, `tools/reapply_saboteur_tree_edit_workbook.py`): Overwhelming
#: Presence, Mechanical Familiar and Army of One each go to one row (from two, four and four); Symbiosis, Persistent
#: Systems, Volatile Mixture, Death Ground, Reinforced Frame, Field Engineer, Combat Engineer and Trapsmith each gain one;
#: every other node rewritten keeps its count, the Ritualist's eight among them.
#: 1253 SINCE THE SINGULARITY'S TREE, STAGE 2 (2026-12-22): twelve rows on eight nodes that ask who stands near an enemy or
#: where in an area it stands. AND 1265 WITH WHAT A MOVE DOES (2026-12-22): twelve rows on nine nodes and one option each
#: of two capstones.
#: AND 1266 WITH THE PULL OF THE BASIC ATTACK on the Singularity's starting node (the owner's "Yes, pull", 2026-12-22).
#: 1246 SINCE THE RAVAGER'S SIX NEW CAPSTONE OPTIONS (2026-12-22): Long Hold goes from one row to five, Rendering Blows from
#: two to three and Thronged from one to two, Headlong from two to one, and Never Lets Go and Nothing Stops It keep two.
#: 1271 WITH BOTH, in the joined branch.
#: AND 1281 WITH HOW AN AREA SKILL STRIKES, THE SINGULARITY'S STAGE 3 (2026-12-22): ten rows on seven lines.
#: AND 1290 WITH WHAT THE ENEMIES NEAR A STRUCK ONE TAKE, the same stage: nine rows, and every line of the tree has one.
#: 1369 SINCE THE MAW'S TREE, STEP 1 (2026-12-22, `tools/reapply_maw_tree_workbook.py`): 74 rows on the 45 of its nodes that
#: ask nothing of the belly, one on Reaper's Edge for the Fervour of an enemy eaten, and one for hunger, the fifth kind of
#: Fervour decay, on each of the four nodes of other classes that speak of decay in general.
#: 1452 SINCE THE AVATAR OF MADNESS' STEP 1 (2026-12-22, `tools/reapply_avatar_tree_workbook.py`): 83 rows on 57 nodes.
#: AND 1486 WITH THE MAW'S STEP 2, THE BELLY (the same day): 34 rows on 23 lines, two of them on the starting node.
#: AND 1501 WITH ITS STEP 3, THE OTHER KEYSTONES AND CHOICES: 15 rows on 14 lines, two of them on Lean.
#: AND 1504 WITH ITS STEP 4, THE GEAR: a row more on the starting node, Particular Taste and Taste for Gold.
#: 1460 SINCE THAT TREE'S STEP 2 (2026-12-22): one row for each of four keystones and four choices.
#: 1470 SINCE ITS STEP 3 (2026-12-22): one row for each of five keystones and five choices.
#: 1477 SINCE ITS STEP 4 (2026-12-22): one row for each of four keystones and three choices.
#: 1529 WITH BOTH CLASSES' STEPS 2 TO 4, in the joined branch.
AUTHORED_ROWS = 1529

#: How many of the 441 nodes have an authored effect.
#:
#: THAT FIGURE SAID 293 AND MATCHED NOTHING IN THE DATA. Measured on 2026-09-13
#: from `game/Data/PassiveNodes.csv`: 441 nodes, of which 327 are basic, 90 are
#: keystones and 24 are capstones, across six trees of 74 apiece except the
#: Berserker's 71. None of those is 293, so it was not a subset either -- it is
#: a total from before the trees were finished, left behind when they grew.
#:
#: PINNED RATHER THAN LEFT AS A FLOOR, and the reason is that this number is the
#: honest measure of how much of the passive tree actually does anything. Issue
#: #939 measures the gap and lists what each remaining group would need. A change
#: to this number should be somebody's decision, not a side effect.
#:
#: IT WENT DOWN FROM 26 TO 24 ON 2026-08-25, AND THAT WAS THE DECISION. Replacing
#: the Masochist's upper-right section removed three authored rows -- maximum
#: mana, mana regeneration and area of effect -- because the nodes holding them
#: are gone. One row arrived, for maximum health. The rest of the new section is
#: mechanics rather than modifiers: a cost taken late, a stack that expires, a
#: debt that has to be settled. None of those can be written as a row here, which
#: is the same finding issue #939 made about the other nodes.
#:
#: THEN UP TO 32 THE SAME DAY, from the eight Masochist nodes issue #954 made
#: work: the tree's starting node, five that increase one of the two ways Fervour
#: is gained, one scoped to damage over time, and one that reduces how much
#: health regeneration takes back out.
#:
#: AND TO 33, for Pain Tolerance, then 35 for Last Stand and Desperate Measures,
#: the first two nodes whose bonus depends on where the character's health is.
#: 35 of 293 altogether, and 31 of the Masochist tree's own 74. Issue #959.
#:
#: AND TO 36 FOR ONE NODE, Living on the Edge, which grants increased damage
#: below a health threshold. It is 36 of 293 altogether and 32 of the Masochist
#: tree's own 74. Issue #958.
#:
#: AND TO 37 FOR ONE MORE, Blood Rush, which grants increased damage for a short
#: window after a health cost is paid. 37 of 293 altogether and 33 of the
#: Masochist tree's own 74. Issue #962.
#:
#: AND TO 38 FOR ONE MORE, Vicious Onslaught, whose bonus grows with how much
#: health is missing. 38 of 293 altogether and 34 of the Masochist tree's own 74.
#: Issue #968.
#:
#: AND TO 39 FOR ONE MORE, Deeper Cuts, which adds a health cost to every
#: skill the character uses. 39 of 293 altogether and 35 of the Masochist
#: tree's own 74. Issue #970.
#:
#: AND TO 40 FOR ONE MORE, The Catalyst, whose skills sometimes do not go on
#: cooldown at all. 40 of 293 altogether and 36 of the Masochist tree's own
#: 74. Issue #973.
#:
#: AND TO 41 FOR ONE MORE, Cataclysmic Resonance. 41 of 293 altogether and 37
#: of the Masochist tree's own 74. Issue #975.
#:
#: AND TO 43 FOR TWO MORE, Flesh Craver and Blood Tithe, which trade one of the
#: two ways Fervour is gained against the other. 43 of 293 altogether and 39 of
#: the Masochist tree's own 74. They are the first keystones with an authored
#: effect: every node here before them was a basic node. Issue #978.
#:
#: AND TO 44 FOR ONE MORE, Reciprocity, whose retaliation damage grows with how
#: much Fervour the character is holding. 44 of 293 altogether and 40 of the
#: Masochist tree's own 74. Issue #980.
#:
#: AND TO 45 FOR ONE MORE, Grand Tithe, whose damage depends on what the
#: skill in hand cost. 45 of 293 altogether and 41 of the Masochist tree's
#: own 74. Issue #983.
#:
#: AND TO 46 FOR ONE MORE, Exsanguinate, which charges every skill a share
#: of current health and pays for it in damage. 46 of 293 altogether and 42
#: of the Masochist tree's own 74. Issue #986.
#:
#: AND TO 47 FOR ONE MORE, Point of No Return, which trades how far healing
#: may take the character for damage. 47 of 293 altogether and 43 of the
#: Masochist tree's own 74. Issue #988.
#:
#: AND TO 48 FOR ONE MORE, Deferred Payment, the first node built on a
#: character being able to owe health. 48 of 293 altogether and 44 of the
#: Masochist tree's own 74. Issue #991.
#:
#: AND TO 51 FOR THREE MORE, which finish the Blood Tithe branch: Compound
#: Interest, whose damage grows with what the character owes; Rolling Debt,
#: which pushes an outstanding debt further out every time another cost is
#: paid; and The Reckoning, whose debt is never taken on a timer, is cleared
#: only by a kill, and kills the character if it passes their health. 51 of
#: 293 altogether and 47 of the Masochist tree's own 74. Issues #994, #995
#: and #997.
#:
#: AND TO 54 FOR THREE MORE, the three nodes built on a count of stacks that
#: builds on an event and stops counting when the character goes long enough
#: without it: Sanguine Momentum, Blood Offering and Carnage. 54 of 293
#: altogether and 50 of the Masochist tree's own 74. Issues #1002, #1003 and
#: #1004.
#:
#: TWO OF THOSE THREE ARE SCOPED TO `Type.Melee`, AND THAT TAG NOW REACHES 27
#: SKILLS RATHER THAN 6. Issue #999. The project owner decided on 2026-08-26 that
#: a strike is what "melee" means for a weapon skill, so `Type.Melee` was added to
#: every one of the 27 rows of `game/Data/WeaponSkills.csv` carrying
#: `Type.Strike`. Blood Offering's and Carnage's bonuses reached six skills of 398
#: before that and reach twenty-seven now.
#:
#: THE GAP IT LEAVES IS STILL WORTH KNOWING ABOUT WHEN READING THIS NUMBER. This
#: count measures whether a node has an authored effect, which is not the same
#: question as whether that effect reaches much. Nothing here would notice a row
#: scoped to a tag no skill carries.
#:
#: AND TO 57 FOR THREE MORE, the three nodes that change how the Fervour pool
#: moves: Wounds That Feed and Sanguine Ledger stop healing removing it, for
#: leech and for regeneration respectively, and Low Life fills it every second
#: while the character is at low health. 57 of 293 altogether and 53 of the
#: Masochist tree's own 74. Issues #1006, #1007 and #1008.
#:
#: AND TO 58 FOR THE BREAKING POINT, which is worth more than one to the count
#: it is part of. Issue #985. Eleven further Masochist nodes ask about debuffs
#: the character is carrying -- "While you are Bleeding", "for each unique debuff
#: on you" -- and nothing in this game put a status effect on the PLAYER at all.
#: This node is the tree's own answer to that: a Masochist that bleeds itself
#: needs no enemy system. 58 of 293 altogether and 54 of the Masochist tree's own
#: 74.
#:
#: AND BY FIVE ON 2026-08-26, FOR THE NODES THAT ASK BACK. Issue #962. Once
#: something counts the harmful effects a character is under, Thirst for Pain,
#: Battle-Scarred, Endurance in Suffering, Doctrine of Pain and Flagellant are a
#: condition, a scale and eight rows of data. 63 of 293 altogether and 59 of the
#: Masochist tree's own 74.
#:
#: THREE OF THE ELEVEN NODES THE LINE ABOVE COUNTED ARE NOT AMONG THEM, and the
#: comment above overstated what The Breaking Point unblocks. Contagious Torment,
#: Empathic Link and Beacon of Despair are about debuffs on ENEMIES and are
#: blocked on issues #742 and #674, which nothing here touches. Three more --
#: Wound Channeling, Symphony of Pain and Vessel of Plagues -- need machinery
#: beyond a count: a stat for damage taken from damage over time, stats for a
#: debuff's duration and magnitude on the defender, and a cap on how many
#: debuffs a character may carry. None of those exists.
#:
#: AND BY THREE ON 2026-08-27. Issue #1026. A `damage_taken` stat and a second
#: one for a hit that is damage over time make Echoes of Agony, Communion of
#: Pain and The Edge authorable, and a condition for being at full Fervour is
#: what Communion of Pain needed besides. 66 of 293 altogether and 62 of the
#: Masochist tree's own 74.
#:
#: AND BY ONE ON 2026-08-27, for The Final Vow. Issue #1029. A capstone counts
#: once however many of its three options are authored, and one of that node's
#: three is. 67 of 293 altogether and 63 of the Masochist tree's own 74.
#:
#: AND BY ONE MORE ON 2026-08-27, for Mutilation Mastery. Issue #1032.
#: 68 of 293 altogether and 64 of the Masochist tree's own 74.
#:
#: AND DOWN BY ONE ON 2026-08-27, when Apotheosis was removed. Issue #1031. The
#: Final Vow's only authored option went with the rewrite of all twelve capstone
#: options, and a capstone with no authored option counts for nothing, so The
#: Final Vow leaves this count entirely. 67 of 293 altogether and 63 of the
#: Masochist tree's own 74.
#:
#: AND BACK UP BY ONE ON 2026-08-27, for The Third Vow. Issue #1040. TWO of the
#: rewritten capstone options were authored and they gain ONE node between them,
#: because both are options of `Masochist_capstone_100` and a capstone counts
#: once however many of its three are authored. 68 of 293 altogether and 64 of
#: the Masochist tree's own 74.
#:
#: AND BY ONE MORE ON 2026-08-27, for The First Vow. Issue #1042. Stigmatic
#: is the first of that capstone's three options to be authored, so the node
#: joins this count. 69 of 293 altogether and 65 of the Masochist tree's own
#: 74.
#:
#: AND BY ONE MORE ON 2026-08-27, for The Final Vow. Issue #1039. Vessel Unbroken
#: is the first of that capstone's three options to be authored since Apotheosis
#: was removed, so the node rejoins this count. 70 of 293 altogether and 66 of
#: the Masochist tree's own 74.
#:
#: AND BY ONE MORE ON 2026-08-27, FOR THE SECOND VOW. Issues #1047 and #1048. TWO
#: capstone options were authored and they gain ONE node between them: Feeding
#: Wound is the first of The Second Vow's three options to be authored, so that
#: node joins the count, and Reprisal Wave is a second option of The First Vow,
#: which Stigmatic already put here. A capstone counts once. 71 of 293 altogether
#: and 67 of the Masochist tree's own 74.
#:
#: AND BY ONE MORE ON 2026-08-27, FOR UNSTABLE AURA. Issues #1050 and #1051. TWO
#: things were authored and they gain ONE node between them: Unstable Aura is a
#: basic node with nothing authored before, and The Last Drop is a second option
#: of The Final Vow, which Vessel Unbroken already put here. 72 of 293
#: altogether and 68 of the Masochist tree's own 74.
#:
#: THE SIX MASOCHIST NODES STILL DOING NOTHING ARE ALL BLOCKED OR UNDECIDED.
#: Three need a way to put a debuff on an ENEMY (issues #742 and #674), one has
#: a reading question open (#1033), one needs a cap on how many unique debuffs a
#: character may carry that no document decides, and one needs a comparison
#: between the character's debuffs and an enemy's. Unstable Aura was the last
#: unblocked one.
#:
#: AND BY TWO MORE ON 2026-08-28. Issue #1033. Symphony of Pain and Vessel of
#: Plagues are both basic-or-keystone nodes with nothing authored before, so
#: they gain one each rather than sharing a capstone. 74 of 293 altogether and
#: 70 of the Masochist tree's own 74.
#:
#: THE MASOCHIST TREE IS FINISHED. All 74 of its nodes grant something as of
#: 2026-08-28. The last four went in two changes: Beacon of Despair and
#: Contagious Torment (#1057, #1058), then Empathic Link and Wound
#: Channeling (#1060, #1061), which is what took this from 74 to 78.
#:
#: THE OTHER THREE TREES ARE WHERE THE REMAINING GAP IS. Bulwark has 3 of
#: its 74 nodes authored, Saboteur 1 of 74, and Berserker none of its 71.
#: Issue #939 measures why most nodes are not stat modifiers under any
#: authoring scheme, and that reasoning is unchanged.
#:
#: AND TO 144 ON 2026-09-09, when the Ravager and the Ritualist got the rows
#: they could have without new code. Issue #1463. Ravager 34 of its 74 and
#: Ritualist 32 of its 74, so the share that grants something is 144 of 441
#: rather than 78 of 441 -- 33% where it was 18%.
#:
#: THE SIX TREES NOW STAND AT: Masochist 74 of 74, Ravager 34 of 74, Ritualist
#: 32 of 74, Bulwark 3 of 74, Saboteur 1 of 74, Berserker 0 of 71.
#:
#: AND TO 146 ON 2026-09-09, when the Ritualist's generator was built. Issue
#: #1518. Two more Ritualist nodes grant something: `Fervour`, the tree's
#: starting node, and `Binding Sigils`. Both needed the new scale `minions_held`
#: and the two new stats behind it, which is why #1463 left them out rather than
#: missing them. The Ritualist is now 34 of its 74.
#:
#: AND TO 148 ON 2026-09-11, for the same two rows' nodes, `Attendant` and
#: `Room for One More`. Issue #1515. The Ritualist is now 36 of its 74.
#: AND TO 149 ON 2026-09-12, for the Ritualist's 100-point capstone, whose
#: third option `Standing Apart` was built: "You take 25% less damage from
#: enemies more than 6 metres away from you". It needed a reading that did not
#: exist until that day -- how far away the character that struck had stood --
#: which is why it was among the unauthored rather than among the missed. The
#: Ritualist is now 37 of its 74.
#: AND TO 153 ON 2026-09-12, for four Ravager nodes that count nearby
#: enemies: `Weight of the Axe`, `Onset`, `Unbreaking` and `In Among
#: Them`. Issue #1597. The fifth node authored that day,
#: `The First Onslaught`, was already counted -- it had a row for another
#: of its three options -- which is exactly the blind spot
#: `AUTHORED_OPTIONS` below exists to cover. The Ravager is now 38 of
#: its 74.
#: AND TO 159 ON 2026-09-13. Six nodes, and they are the whole of what could be
#: authored: issue #1718 surveyed all 73 unbuilt Ravager and Ritualist nodes and
#: found six writable with the stats, conditions and scales that exist. The
#: other 67 wait on about a dozen mechanisms, the largest group being the 14
#: that need the three minion stats of #898.
#:
#: SO THIS NUMBER IS NOW NEAR ITS CEILING UNTIL A MECHANISM LANDS, which is
#: worth saying beside a figure described as what the feature is judged on. It
#: cannot be raised again by authoring; the next rise has to be bought with
#: code.
#: AND TO 172 ON 2026-09-13, WHICH IS THE CEILING BEING LIFTED RATHER THAN
#: REACHED. The sentence above said this could not rise again by authoring and
#: that the next rise had to be bought with code. It was, by #1724 and #1732:
#: the three minion stats are now read by the engine, and #1733 stopped three
#: checks refusing rows that name them. Thirteen nodes followed.
#: AND TO 174 ON 2026-09-13, BOUGHT WITH CODE AGAIN AND BY THE SAME ROUTE. Issue
#: #1515. The stat pipeline could ask whether the character being hit was
#: staggered and whether it was a boss, but not what ailment it was carrying.
#: `Run Them Ragged` and `Nothing Left In Them` are the first two nodes that
#: could be authored once it could. The Ravager is now 45 of its 74.
#:
#: THAT 45 WAS MEASURED AND NOT ADDED. The entry above says 38, and 38 plus this
#: change's two is 40, which is wrong -- work merged in between raised it. The
#: line eight comments up already says "incrementing a count preserves a wrong
#: one" and this is what it was warning about.
#: AND TO 176 ON 2026-09-13, bought with code for the third time in one day and
#: by the same route each time. Issue #1515. The stat pipeline gained a
#: predicate reading the TARGET's share of its own maximum health, which no
#: existing one could express: all six health predicates before it read the
#: character's own health, its cost, or the time since it paid one. Measured from
#: `CONDITIONS` in `tools/generate_datatables.py`, not counted by eye -- a first
#: draft said eight by counting `FCataclysmStatConditions` FIELDS as predicates,
#: which they are not. `Cornered Quarry` and `Broken Will` followed.
#:
#: MEASURED, NOT INCREMENTED, AND THE TREE FIGURES WITH IT. The Ravager is 46 of
#: its 74 and the Ritualist 52 of its 74. The entry above says the Ravager was
#: 45; adding one to that happens to be right here and was still not how this
#: was arrived at, because the same addition was wrong two changes ago.
#: AND TO 177 ON 2026-09-13, WHICH IS ONE AND NOT THREE. Three rows landed but
#: they are all on `Ritualist_capstone_200`, which had none, so exactly one node
#: gained its first row. **Measured, not added** -- adding the row count to the
#: node count is the mistake this entry exists to stop.
#:
#: THE RAVAGER DID NOT MOVE. It is 46 of its 74 and the Ritualist 53 of its 74.
#:
#: AND TO 178 ON 2026-09-13. One node, `Cold Reading`
#: (`Ritualist_basic_c_a2`), which had no row. Issue #1515.
#:
#: MEASURED AGAIN RATHER THAN ADDED, and the tree figures with it: the Ravager
#: is 46 of its 74 and DID NOT MOVE, the Ritualist is 54 of its 74. Adding one
#: to the entry above happens to be right again, and is again not how this was
#: arrived at. The counts were read out of `game/Data/PassiveEffects.csv` and
#: `game/Data/PassiveNodes.csv` together, by matching each node's name against
#: the set of nodes holding a row.
#:
#: AND TO 179 ON 2026-09-14. One node, `Wearing Them Down`
#: (`Ravager_basic_c_b2`), which had no row. Issue #1515.
#:
#: MEASURED RATHER THAN ADDED, and this time the Ravager is the one that moves:
#: it is 47 of its 74, and the Ritualist is 54 of its 74 and DID NOT MOVE. Read
#: out of `game/Data/PassiveEffects.csv` and `game/Data/PassiveNodes.csv`
#: together, by matching each node's name against the set of nodes holding a row.
#:
#: AND TO 181 LATER THE SAME DAY. Two nodes, `Dragging Weight`
#: (`Ravager_basic_c_a1`) and `Sapped` (`Ravager_basic_c_b1`), neither of which
#: had a row before. Issue #1767. Measured the same way, and the Ravager is
#: again the only tree that moves: 49 of its 74, where the Masochist is 74 of
#: 74, the Ritualist 54 of 74, the Bulwark 3, the Saboteur 1 and the Berserker
#: none.
#: AND TO 185 ON 2026-09-14. Four nodes, none of which held a row before: the
#: Ritualist's `Dominion` (`Ritualist_keystone_a_kA`), `Crowned`
#: (`Ritualist_keystone_a_kC`) and `The Swarm` (`Ritualist_keystone_b_kA`), and
#: the Ravager's `Spreading Hurt` (`Ravager_basic_c_c0`). Issue #1718.
#:
#: MEASURED PER TREE RATHER THAN ADDED TO THE FIGURE ABOVE, and two trees move
#: this time: the Ritualist is 57 of its 74 and the Ravager 50 of its 74. The
#: Masochist is 74 of 74, the Bulwark 3, the Saboteur 1 and the Berserker none.
#: AND TO 196 ON 2026-09-14. Three Ravager nodes, none of which held a row
#: before: the tree's starting node `Fervour`, `Held Ground` and `No Ground
#: Given`. Issue #1515.
#:
#: THE TWO COUNTS MOVE BY DIFFERENT AMOUNTS AGAIN, five rows over three nodes,
#: because the starting node's sentence states three things.
#:
#: MEASURED PER TREE: the Ravager is 58 of its 74 and the Ritualist 60 of its
#: 74. The Masochist is 74 of 74, the Bulwark 3, the Saboteur 1 and the
#: Berserker none.
#: AND TO 198 ON 2026-09-16. `Wrung Out` and `Grinding Halt`. Issue #1515.
#: One row each, so this and the row count move together this time.
#:
#: MEASURED PER TREE: the Ravager is 60 of its 74 and the Ritualist 60 of its
#: 74. The Masochist is 74 of 74, the Bulwark 3, the Saboteur 1 and the
#: Berserker none.
#: AND TO 201 ON 2026-09-16. `Cleaving Arc`, `Bought With Ruin` and
#: `Sundering`, one row each, so this and the row count move together.
#:
#: MEASURED PER TREE: the Ravager is 63 of its 74 and the Ritualist 60 of its
#: 74. The Masochist is 74 of 74, the Bulwark 3, the Saboteur 1 and the
#: Berserker none.
#: AND TO 202 ON 2026-09-16. `Press the Advantage` only: the other two rows
#: of that workbook turn went to a node and a capstone that already had one.
#:
#: MEASURED PER TREE: the Ravager is 63 of its 74 and the Ritualist 61 of its
#: 74. The Masochist is 74 of 74, the Bulwark 3, the Saboteur 1 and the
#: Berserker none.
#: AND TO 206 ON 2026-09-17. All four rows of that turn went to nodes with
#: no row before, so this and the row count move together.
#:
#: MEASURED PER TREE: the Ravager is 65 of its 74 and the Ritualist 63 of its
#: 74. The Masochist is 74 of 74, the Bulwark 3, the Saboteur 1 and the
#: Berserker none.
#: AND TO 209 ON 2026-09-17. All three rows of that turn went to nodes with
#: no row before, so this and the row count move together.
#:
#: MEASURED PER TREE: the Ritualist is 66 of its 74 and the Ravager 65 of
#: its 74. The Masochist is 74 of 74, the Bulwark 3, the Saboteur 1 and the
#: Berserker none.
#:
#: AND TO 210 LATER THE SAME DAY, when `Conduit`
#: (`Ritualist_keystone_spine_003`) was given the row that grants
#: `minion_hits_count_as_yours`. That node had none before, so this and the row
#: count moved together again, and the Ritualist is 67 of its 74.
#:
#: AND TO 211 ON 2026-09-18, when `Behind the Veil`
#: (`Ritualist_keystone_spine_002`) was given its two rows. That node had none
#: before, so this moved with the row count for the third time, and the
#: Ritualist is 68 of its 74. TWO ROWS RAISED THIS BY ONE, because it counts
#: nodes and not rows.
#:
#: AND TO 212 ON 2026-09-18, when `Set Against It` (`Ravager_basic_a_b1`) was
#: given the two rows above. That node had none before, so this moved with the
#: row count for the fourth time, and the Ravager is 56 of its 74.
#:
#: AND TO 214 ON 2026-09-18, for the two keystones above. Neither had a row, so
#: this moved with the row count for the fifth time, and the Ravager is 67 of
#: its 74 with the Ritualist 69 of its 74.
#:
#: AND TO 215 ON 2026-09-23, for Attrition (`Ravager_keystone_c_kA`), which had
#: no row. Measured then: the Ravager is 68 of its 74, the Ritualist 69 of its
#: 74 and the Masochist 74 of its 74.
#:
#: AND TO 216 ON 2026-09-23, for Kept Longer (`Ritualist_basic_b_c0`), which had
#: no row. Measured then: the Ravager is 68 of its 74, the Ritualist 70 of its
#: 74 and the Masochist 74 of its 74.
#:
#: AND TO 217 ON 2026-09-23, for Deeper Hurt (`Ravager_basic_c_stem2`), which had
#: no row. Measured then: the Ravager is 69 of its 74, the Ritualist 70 of its
#: 74 and the Masochist 74 of its 74.
#:
#: AND TO 218 ON 2026-09-23, for Overreach (`Ravager_keystone_b_kC`), which had
#: no row. Measured then: the Ravager is 70 of its 74, the Ritualist 70 of its
#: 74 and the Masochist 74 of its 74.
#:
#: AND TO 220 ON 2026-09-23, for Press-Ganged (`Ritualist_keystone_a_kB`) and
#: Rekindled (`Ritualist_keystone_b_kC`), which had no rows. Measured then: the
#: Ravager is 70 of its 74, the Ritualist 72 of its 74 and the Masochist 74 of
#: its 74.
#:
#: AND TO 221 ON 2026-09-24, for Two Hands (`Ravager_basic_b_b0`), which had no
#: row. Measured then: the Ravager is 71 of its 74, the Ritualist 72 of its 74
#: and the Masochist 74 of its 74.
#:
#: AND TO 222 ON 2026-09-24, for Set Upon (`Ritualist_basic_a_b0`), which had
#: no row. Set the Pack On moves `AUTHORED_OPTIONS` and not this: its capstone
#: already had a row for its third option. Measured then: the Ravager is 71 of
#: its 74, the Ritualist 73 of its 74 and the Masochist 74 of its 74.
#:
#: AND TO 225 ON 2026-09-24, for the three of the nine Demonic options built
#: engine first whose nodes had no row: No Second Wind
#: (`Ravager_keystone_c_kB`), Sacrificial Ward (`Ritualist_keystone_c_kC`) and
#: the Final Onslaught (`Ravager_capstone_200`), for its third option. The other
#: six are options on capstones that already had a row, and move
#: `AUTHORED_OPTIONS` alone. Measured then: the Ravager is 73 of its 74, the
#: Ritualist 74 of its 74 and the Masochist 74 of its 74. Issue #1515.
#:
#: AND TO 226 ON 2026-09-25: Follow Through (`Ravager_keystone_b_kB`), the one
#: of the last six Demonic options whose node had no row. The other five are
#: options on capstones that already had one, and move `AUTHORED_OPTIONS` alone.
#: Issue #1515.
#:
#: AND TO 275 ON 2026-11-24, for 49 nodes of the three Death trees: the Soul
#: Collector 14 (three of them capstones, for one option each), the Necromancer
#: 8 and the Shadow 27 (two capstones). Measured then: the Soul Collector is 14
#: of its 73, the Necromancer 8 of its 72 and the Shadow 27 of its 74.
#:
#: AND TO 291 THE SAME DAY, for the kill generator's sixteen nodes besides the
#: two starting nodes, which already counted: the Soul Collector 21 of its 73,
#: the Necromancer 8 of its 72 and the Shadow 36 of its 74.
#:
#: AND TO 306 ON 2026-11-25, for the Death trees' slice C1's fifteen nodes not
#: counted before (the Soul Collector's 50-point vow already was): the Soul
#: Collector 24 of its 73, the Necromancer 15 of its 73 and the Shadow 41 of its 74.
#:
#: AND TO 318 ON 2026-11-25, for the Death trees' slice C2's twelve Siphon nodes:
#: the Soul Collector 36 of its 73.
#:
#: AND TO 321 THE SAME DAY, for slice C3a's three: the Soul Collector 39 of its 73.
#:
#: AND TO 327 THE SAME DAY, for slice C3b's six: the Soul Collector 45 of its 73.
#:
#: AND TO 329 THE SAME DAY, for slice C3c's Cinders Kept and Borrowed Step:
#: the Soul Collector 46 of its 73 and the Shadow 42 of its 74. Phylactery is
#: an option of a capstone already counted.
#:
#: AND TO 333 THE SAME DAY, for slice C3d: Generous Count, Steady Count, Long
#: Shadow and The Final Vow, whose threshold clause is its first row. The other
#: three vows were counted for an option already. The Soul Collector 50 of its 73.
#:
#: AND TO 335 THE SAME DAY, for slice C3e's Empty Hands and Chained Souls: the
#: Soul Collector 52 of its 73.
#:
#: AND TO 341 THE SAME DAY, for slice C4a's Gleaning, Thinning the Herd, Death's
#: Patience, Flicker, Clean Kill and Hunting Leap. Soul Tide is an option of a
#: capstone already counted.
#:
#: AND TO 344 THE SAME DAY, for slice C4b1's Any Fuel, Borrowed Time and Kindred
#: Fires.
#:
#: AND TO 347 THE SAME DAY, for slice C4b2's Reclaimed, Claimed and Death's Toll.
#:
#: AND TO 348 THE SAME DAY, for slice C4c1's Passed On. The Ferryman is an option
#: of a capstone already counted.
#:
#: AND TO 350 THE SAME DAY, for slice C4c2's Grim Wake and Blood Debt.
#:
#: AND TO 352 THE SAME DAY, for slice C4d1: Telling Blows, and the Shadow's
#: 100 vow (`Shadow_capstone_100`), which had no row until Relentless and Chain
#: Execution. Reaper's Edge is an option of a capstone already counted.
#:
#: AND TO 354 THE SAME DAY, for slice C4d2's Patient Blade and Death by Inches.
#:
#: AND TO 362 THE SAME DAY, for slice C6a's Brim, Slip, Find the Rhythm,
#: Sidestep, Keep the Count, Lasting Wounds, Twin Step and Riposte.
#:
#: AND TO 365 THE SAME DAY, for slice C6b1's From Behind, Venomed Prey and Hit
#: and Run. Opening Strike is an option, counted in `AUTHORED_OPTIONS`.
#:
#: AND TO 367 THE SAME DAY, for slice C6b2's Arrival and Glancing Cuts.
#:
#: AND TO 372 THE SAME DAY, for slice C6b3's Opening Found, Tear Loose, Read the
#: Blow, Hunting Ground and Vigil Over the Strong. Reaper's Due is an option,
#: counted in `AUTHORED_OPTIONS`.
#:
#: AND TO 374 THE SAME DAY, for slice C6b4's Festering and Twice Answered.
#:
#: AND TO 378 THE SAME DAY, for slice C6c's Miser's Grip, Soulbound, Overflow
#: and Unbroken Chain.
#:
#: AND TO 386 THE SAME DAY, for slice C6d1's Gravekeeper's Hide, Shielding
#: Ranks, Steadfast Among Them, Ringed in Bone, Cold Hands, Grave Cold, Hasty
#: Dead and Grave Pact.
#:
#: AND TO 390 THE SAME DAY, for slice C6d2's Death Ward, Bone Knit, Marrow Feast
#: and Avenging Dead. AND TO 391 FOR ITS MARSHAL. AND TO 392 FOR ITS SHARED
#: LEECH. Eternal Army and Bound Bones are options, counted in
#: `AUTHORED_OPTIONS`; their capstones had no row before, so each moves this
#: count too, to 394.
#:
#: AND TO 396 THE SAME DAY, for slice C6e's Deathmark and Two Marks. AND TO 397
#: FOR ITS HOLLOW STEP. AND TO 400 FOR ITS LETHAL DOSE, INTERPOSE AND GUARD THE
#: MASTER; Blade Echo and Thousand Cuts are options, counted in
#: `AUTHORED_OPTIONS`, on capstones already counted.
#:
#: AND TO 229 ON 2026-11-24: the three War starting nodes, `Bulwark_basic_trunk_000`,
#: `Berserker_trunk_000` and `Saboteur_basic_trunk_000`, each given its Fervour rows
#: by slice C of `plan_death_and_war.md`.
#:
#: AND TO 259 ON 2026-11-24: the thirty War nodes slice D of
#: `plan_death_and_war.md` gave rows, none of which had one -- sixteen Bulwark
#: (fifteen nodes and its Second Oath), seven Berserker (four nodes and its three
#: Oaths) and seven Saboteur.
#:
#: AND TO 262 ON 2026-11-25: Wrath, Frenzy and Berserking, the Berserker's states.
#: AND TO 272 THE SAME DAY: the ten nodes of the War riders.
#: AND TO 277 THE SAME DAY: Warmonger, Iron Will, Undying, Cleave and Blood Tithe,
#: the Fervour spends (Cut and Run is an option of a capstone already counted).
#: AND TO 280 THE SAME DAY: Riposte, Vengeful Discharge and Crimson Tide.
#: AND TO 284 THE SAME DAY: Snap Back, Sprung, Emergency Protocol and Support
#: Network, the Saboteur's device conditions that need no code.
#: AND TO 289 THE SAME DAY: Razor Instincts, Sentry Network, Ambush, Overcautious
#: and Overwhelming Presence.
#: AND TO 304 THE SAME DAY: fifteen Saboteur nodes, the survey's groups A and B.
#: AND TO 305 THE SAME DAY: Durable Modifications.
#: AND TO 308 THE SAME DAY: Skull Splitter, Deathmark and Blood Price.
#: AND TO 311 THE SAME DAY: Volatile Casing, Field Engineer and Delayed Fuse.
#: AND TO 312 THE SAME DAY: Thin Air.
#: AND TO 316 THE SAME DAY: four oaths, with the War vow options' first slice.
#: AND TO 317 THE SAME DAY: Unbridled, with the second slice, V2a. Its options
#: (Opportunist, Titan, Bastion) are on capstones already counted.
#: AND TO 318 THE SAME DAY: Absorb and Return, with the third slice, V3a. Its
#: other option rows (Thornwall, Wrath Incarnate's pulse, Eternal Hunger's) are
#: on capstones already counted.
#: AND TO 320 THE SAME DAY: the Saboteur's First and Second Oaths, with V4a's
#: Baited and Trail of Wire, the first rows on either capstone.
#: AND TO 322 THE SAME DAY: the Saboteur's Third and Final Oaths, with V4b's
#: Counterfire and Magnum Opus, the first rows on either capstone.
#: AND TO 323 THE SAME DAY: the Bulwark's keystone Titanfall, its first row.
#:
#: AND TO 497 ON 2026-11-25, the Death trees' bundle 3 merge: the Death line's 400 and
#: the War line's 323 less the 226 both had.
#: AND TO 543 ON 2026-11-26, THE DEATH LINE'S FINISHING BUNDLE, every slice: C's ten Charnel nodes, E's Ever
#: Moving, D's thirteen Ossuary nodes and Many Made One, A's five Soul Collector nodes and B's sixteen, on 497.
#: AND TO 566 ON 2026-11-27, THE WAR TREES' DATA ROWS: 23 War nodes that had no row, on 543.
#: AND TO 586 THE SAME DAY, ENGINE SLICE E1's ROWS: 20 more War nodes.
# 633 SINCE THE WAR TREES' ENGINE SLICES E2, E3 AND THE RIDERS (2026-11-27): 47 more nodes.
#: AND TO 660 ON 2026-11-28, THE WAR TREES' WINDOW 2: the 27 Saboteur nodes of `E4_NODES` that had no row, on 633.
#: AND 661, EVERY NODE, SINCE THE WAR WEAPON SKILLS' SLICE WS1 (issue #2972, 2026-11-28) gave Colossus its row.
#: AND 709 SINCE THE SINGULARITY'S TREE, STAGE 1 (2026-12-21): 48 of its 74 nodes. The other 26, its four capstones among
#: them, wait for its stages 2 and 3 and are listed in `test_singularity_tree_workbook_script.py`.
#: AND 727 SINCE ITS STAGE 2 (2026-12-22): eighteen more of its nodes, two of its capstones among them.
#: AND 731 WITH HOW AN AREA SKILL STRIKES, ITS STAGE 3 (2026-12-22): two keystones and two capstones.
#: AND 735 WITH THE STAGE'S LAST FOUR KEYSTONES: all 74 nodes of the tree.
#: AND 780 SINCE THE MAW'S TREE, STEP 1 (2026-12-22): 45 of its 74 nodes; `test_maw_tree_workbook_script.py` lists the rest.
#: AND 837 SINCE THE AVATAR OF MADNESS' STEP 1 (2026-12-22): 57 of its 74 nodes.
#: AND 856 WITH THE MAW'S STEP 2, THE BELLY: twelve small nodes, three keystones and the four choices.
#: AND 866 WITH ITS STEP 3: the other ten keystones. The choices of the tree had a row already.
#: AND 844 SINCE THE AVATAR OF MADNESS' STEP 2 (2026-12-22): four keystones and three capstones.
#: AND 850 SINCE ITS STEP 3 (2026-12-22): five keystones and the last capstone.
#: AND 854 SINCE ITS STEP 4 (2026-12-22): Paranoia, Terror, Fight, Not Flight and Slip Away.
#: 883 WITH BOTH CLASSES' STEPS 2 TO 4, in the joined branch.
AUTHORED_NODES = 883

#: How many of the capstone options that are NAMED actually grant something.
#:
#: WHY A SECOND COUNT, WHEN `AUTHORED_NODES` ALREADY EXISTS. That one counts
#: NODES, and a capstone counts once if ANY of its three options has a row. So a
#: capstone with one authored option and two empty ones reads as done. The
#: Masochist tree was reported as 74 of 74 nodes granting something while four of
#: its twelve options granted nothing, and the project owner found out by taking
#: Water to Blood in play and getting nothing. Issue #1066.
#:
#: NAMED OPTIONS ONLY, because the Saboteur's four capstones named none at all
#: until their options were written on 2026-11-25 -- issue #935 -- and counting
#: twelve options nobody wrote as unauthored would have mixed two different
#: problems into one number.
#:
#: IT WENT FROM 8 TO 9 ON 2026-08-28, when Water to Blood was built. The eight
#: before it are spread across the Masochist's four capstones; the Bulwark's
#: twelve and the Berserker's twelve are all unauthored, which is part of those
#: trees being unbuilt rather than a capstone problem.
#:
#: AND FROM 9 TO 12 LATER THE SAME DAY, which finishes the Masochist tree at
#: the level this number measures. Issues #1069, #1070 and #1071 built Rock
#: Bottom, Ceaseless Penance and Carnivore, the last three of its twelve
#: options that granted nothing. All twelve now do.
#:
#: AND FROM 12 TO 15 ON 2026-09-09, for the three of the Ravager's and the
#: Ritualist's 24 new options that are plain stat modifiers. Issue #1463.
#: Warded Flesh and Open Channel are authored in full; Headlong is authored
#: for its movement speed only, because its second clause needs a "first
#: attack after moving 5 metres" trigger that does not exist.
#:
#: THE OTHER 45 NAMED OPTIONS ARE UNAUTHORED: twelve each on the Bulwark and
#: the Berserker, eleven on the Ravager and ten on the Ritualist. This said 24
#: and named two trees until 2026-09-09, which was written before the Ravager
#: and Ritualist trees existed.
#:
#: THE 21 THAT REMAIN ON THOSE TWO TREES ARE UNAUTHORED FOR A REASON RATHER
#: THAN BY OMISSION. Issue #1463 read all 24. They are rules, triggers or
#: minion stats -- "You may hold a two-handed weapon in each hand", "Your
#: minions repeat each skill you cast" -- so authoring them is the C++ half of
#: that issue and not this sheet.
#:
#: AND 16 ON 2026-09-12, when the Ritualist's 100-point capstone third option,
#: `Standing Apart`, was built: "You take 25% less damage from enemies more than
#: 6 metres away from you". It is the first of the 21 that were unauthored on
#: those two trees to be finished, and it was unauthored for exactly the reason
#: recorded above -- it needed a reading that did not exist, in this case how far
#: away the character that struck had stood.
#:
#: THE OTHER TWO OPTIONS OF THAT SAME CAPSTONE ARE STILL UNAUTHORED. `Set the
#: Pack On` needs "enemies you have damaged in the last 2 seconds", and `Shared
#: Ruin` needs a burst when a minion dies. Both are triggers rather than
#: modifiers, so neither is this sheet's work.
#:
#: If this number rises without one of the four unfinished trees being
#: started, something has been authored by accident.
#: AND TO 17 ON 2026-09-12, for `Wade In`, the first option of the
#: Ravager's 25-point capstone: "Each enemy within 4 metres of you
#: grants 3% increased Armor and 3% increased Attack Damage". Issue
#: #1597. Its node already had a row for option 3, so `AUTHORED_NODES`
#: did not move for it and this number did.
#: AND TO 18 ON 2026-09-13, for `Bound Servants`, the first option of the
#: Ritualist's 25-point capstone. Issue #1733. Its node already had rows for
#: options 2 and 3, so `AUTHORED_NODES` did not move for it and this number did
#: -- the same shape as `Wade In` above.
#: AND TO 19 ON 2026-09-13. `The Final Pact`'s second option, the one capstone
#: option in either Demonic tree that could be authored with no new mechanism.
#:
#: THIS COUNT IS THE REASON THIS TEST EXISTS AND IT CAUGHT ITS OWN CASE. A
#: briefing listing the counts this change moves named three -- the row count in
#: `CataclysmDataTableTests.cpp`, `AUTHORED_ROWS` and `AUTHORED_NODES` -- and not
#: this one. **A change authoring a capstone OPTION moves a count that a change
#: authoring a plain node does not**, which is exactly the blind spot recorded
#: above: a capstone counts once however many of its three options work.
#: AND TO 22 ON 2026-09-17: `Weight Against Them`, `Long Hold` and `Fed by the
#: Fallen`, one capstone option each; `Drawn Deep` is a plain node and moves
#: `AUTHORED_NODES` alone. Issue #1515.
#: AND TO 23 ON 2026-09-17: `Never Lets Go`, the First Onslaught's second
#: option. Its node already had rows for the other two options, so
#: `AUTHORED_NODES` does not move. Issue #1515.
#: AND TO 24 ON 2026-09-24: `Set the Pack On`, the Third Pact's first option.
#: Its node already had a row for the third, so `AUTHORED_NODES` does not move
#: for it. Issue #1515.
#: AND TO 31 ON 2026-09-24: seven options built engine first. Shared Ruin,
#: Nothing Stops It, Cast from Ward, Rendering Blows, Ground Down, Nothing
#: Wasted and Shared Blood. Only the Final Onslaught's Nothing Stops It moves
#: `AUTHORED_NODES` too; the other six capstones already had a row. Issue #1515.
#: AND TO 36 ON 2026-09-25: Nowhere to Run, Both Hands Full, Shoulder
#: Through, A Second Self and Chorus. Follow Through is a keystone and moves
#: `AUTHORED_NODES` instead. Issue #1515.
#: AND TO 41 ON 2026-11-24: the five Death vow options whose sentence scales
#: with Fervour held and is a row today. The Soul Collector's Swift Reaper,
#: Death's Focus and Soul Haste, and the Shadow's Quickening and Honed Edge.
#: Each is its capstone's only row, so each moves `AUTHORED_NODES` too.
#:
#: AND TO 45 ON 2026-11-25, for the Death trees' slice C1: the Soul Collector's
#: Second Wind (50, option 1), the Necromancer's Strength in Numbers (25, option
#: 3) and Gathering Dark (50, option 3), and the Shadow's Death Sentence (200,
#: option 2).
#:
#: AND TO 46 THE SAME DAY, for slice C3c: the Soul Collector's Phylactery (100,
#: option 1).
#:
#: AND TO 47 THE SAME DAY, for slice C4a: the Soul Collector's Soul Tide (25,
#: option 1).
#:
#: AND TO 48 THE SAME DAY, for slice C4c1: the Soul Collector's The Ferryman (200,
#: option 2).
#:
#: AND TO 51 ON 2026-11-25, for the Death trees' slice C4d1: Reaper's Edge (the
#: Soul Collector's 100 vow, option 2), Chain Execution and Relentless (the
#: Shadow's 100 vow, options 2 and 3).
#:
#: AND TO 52 THE SAME DAY, for slice C4d3: Wearer of the Dead (the Soul
#: Collector's 200 vow, option 1).
#:
#: AND TO 53 THE SAME DAY, for slice C6a: Soul Barrage (the Soul Collector's
#: 200 vow, option 3).
#:
#: AND TO 54 THE SAME DAY, for slice C6b1: Opening Strike (the Shadow's 25 vow,
#: option 1).
#:
#: AND TO 55 THE SAME DAY, for slice C6b3: Reaper's Due (the Soul Collector's
#: 25 vow, option 2).
#:
#: AND TO 57 THE SAME DAY, for slice C6d2: Bound Bones (the Necromancer's 100
#: vow, option 3) and Eternal Army (its 200 vow, option 2).
#:
#: AND TO 59 THE SAME DAY, for slice C6e: Blade Echo (the Shadow's 50 vow,
#: option 1) and Thousand Cuts (its 200 vow, option 1).
#: AND TO 41 ON 2026-11-24, slice D of `plan_death_and_war.md`: the Bulwark's
#: Iron Aegis and Titan's Blood (its Second Oath), and the Berserker's Vital
#: Strikes, Thrill of the Hunt and Crimson Pact (the third option of each Oath).
#: Each capstone had no row, so all four move `AUTHORED_NODES` too.
#: AND TO 42 ON 2026-11-25: Cut and Run, the Berserker's Second Oath's second
#: option, with the Fervour spends. Its capstone already had a row.
#: AND TO 50 THE SAME DAY: the War vow options' first slice -- Unstoppable,
#: Ragnarok and Eternal Hunger (Berserker), Shield Oath, Flesh Oath, Bloodied but
#: Unbroken, Colossus Eternal and Wrath Incarnate (Bulwark). Four capstones had
#: no row and move `AUTHORED_NODES` too: the Berserker's Final Oath and the
#: Bulwark's First, Third and Final Oaths.
#: AND TO 53 THE SAME DAY: the second slice, V2a -- Opportunist and Titan
#: (Berserker) and Bastion (Bulwark). Each capstone already had a row.
#: AND TO 57 THE SAME DAY: V2b -- Warlord and Pure Carnage (Berserker), and Blood Oath and Spiteful Guard (Bulwark).
#: Each capstone already had a row, so `AUTHORED_NODES` does not move. Ragnarok's shockwaves are a third row on an
#: option already counted.
#: AND TO 58 THE SAME DAY: The Unbreakable Wall (Bulwark), by the owner's ruling. Its capstone already had a row.
#: AND TO 59 THE SAME DAY: V3a -- Thornwall (Bulwark). Its capstone already had a row. Wrath Incarnate's pulse and
#: Eternal Hunger's two are rows on options already counted.
#: AND TO 60 THE SAME DAY: V3b -- Thousand Deaths (Berserker). Its capstone already had a row. Colossus Eternal's three
#: are rows on an option already counted. Every Berserker and Bulwark option has a row from here.
#: AND TO 62 THE SAME DAY: V4a -- Baited and Trail of Wire (Saboteur), the first rows on their capstones, which move
#: `AUTHORED_NODES` too.
#: AND TO 64 THE SAME DAY: V4b -- Counterfire and Magnum Opus (Saboteur), the first rows on their capstones, which move
#: `AUTHORED_NODES` too.
#: AND TO 68 THE SAME DAY: V5a -- Lightning Rod, Creeping Mines, Where They Fall and Crossfire (Saboteur). Each
#: capstone already had a row.
#: AND TO 69 THE SAME DAY: V5b1 -- Scrap Mines (Saboteur). Its capstone already had a row.
#: AND TO 70 THE SAME DAY: V5b2 -- Cat's Cradle (Saboteur). Its capstone already had a row.
#: AND TO 71 THE SAME DAY: V5b3 -- Walking Arsenal (Saboteur). Its capstone already had a row.
#: AND TO 72 THE SAME DAY: V5c -- Bolted Together (Saboteur), the last option with no row. Its capstone already had one.
#: AND TO 95 ON 2026-11-25, the Death trees' bundle 3 merge: the Death line's 59 and the
#: War line's 72 less the 36 both had.
#: AND TO 108 ON 2026-11-26, THE DEATH LINE'S FINISHING BUNDLE, every slice: C's two, E's four, D's two, A's
#: one and B's four, on 95.
#: AND TO 110 ON 2026-12-22, the Singularity's stage 2: Heaviest Body and Inversion.
#: AND TO 115 WITH HOW AN AREA SKILL STRIKES, ITS STAGE 3 (2026-12-22): Lasting Pull, Binary, Fixed Star, Black Star and
#: Satellite.
#: AND TO 120 WITH THE LAST FIVE: Pressed Too Close, Freefall, Quick in the Press, Slow Crush and One Body.
#: AND TO 128 WITH THE MAW'S BELLY (the same day): its three at 25 points, Fast Stomach, Everything at Once and its three at
#: 200.
#: AND TO 132 WITH ITS STEP 3: Something in the Way, Mouth in the Ground, Bite Off More and Swallowed Pain.
#: 124 SINCE THE AVATAR OF MADNESS' STEP 2 (2026-12-22): Catching, Point the Finger, Flailing and Turned Inward.
#: 129 SINCE ITS STEP 3 (2026-12-22): First Glance, Steady Voice, Folie à Deux, Nobody Spared and Laughing Last.
#: 132 SINCE ITS STEP 4 (2026-12-22): Falling Further In, Run and One of Them.
#: 144 WITH BOTH CLASSES' STEPS 2 TO 4, in the joined branch.
AUTHORED_OPTIONS = 144

#: How many capstone options are named at all, across every tree.
#:
#: 36 UNTIL 2026-09-07, when the Ravager and Ritualist trees landed for issue
#: #950 with twelve capstones between them, three options each.
#: 60 UNTIL 2026-11-24, when the three Death trees landed with twelve vows
#: between them, three options each.
#: AND TO 72 ON 2026-11-25, when the Saboteur's twelve options, approved on
#: 2026-11-24, were written into its four oaths (`tools/apply_war_vow_sentences_2026_11_25.py`).
#: AND TO 120 ON 2026-12-21, when the Singularity's tree landed with twelve. None of its options has a row yet, so
#: `AUTHORED_OPTIONS` does not move.
#: AND TO 132 ON 2026-12-22, when The Maw's tree landed with twelve.
#: AND TO 144 ON 2026-12-22, when the Avatar of Madness' tree landed with twelve, none with a row yet.
NAMED_OPTIONS = 144

#: How many nodes there are altogether, so the share is visible in the failure
#: message rather than needing to be worked out.
#:
#: 293 UNTIL 2026-09-07. The two trees added for issue #950 are 74 nodes each.
#:
#: THE SHARE THAT GRANTS SOMETHING FELL, AND THAT IS THE POINT OF PRINTING BOTH.
#: `AUTHORED_NODES` did not move, because a node's numbers are authored in the
#: design workbook's `Passive Effects` sheet and no rows were written for either
#: new tree. So 78 of 441 nodes grant something where 78 of 293 did. Authoring
#: them is issue #1463, opened with the trees rather than left implied.
#:
#: 441 UNTIL 2026-11-24, when the three Death trees landed: the Soul Collector
#: 73 nodes, the Necromancer 72 and the Shadow 74. 660 until the owner's order
#: fixes of the same day reached them and gave the Necromancer Many Made One,
#: the Abomination half moved off Gathered Remains: 73.
#:
#: 661 UNTIL 2026-12-21, when the Singularity's tree landed with 74 nodes.
#:
#: 735 UNTIL 2026-12-22, when The Maw's tree landed with 74 nodes.
#: 809 until the Avatar of Madness' 74 the same day.
TOTAL_NODES = 883


def rows_of(path: pathlib.Path) -> list[dict]:
    if not path.is_file():
        pytest.skip(f"{path.name} is not present. Run "
                    "python tools/generate_datatables.py")
    with path.open(newline="", encoding="utf-8-sig") as handle:
        return list(csv.DictReader(handle))


@pytest.fixture(scope="module")
def effects() -> list[dict]:
    return rows_of(EFFECTS_CSV)


@pytest.fixture(scope="module")
def nodes() -> dict[str, dict]:
    return {row["Name"]: row for row in rows_of(NODES_CSV)}


@pytest.fixture(scope="module")
def skill_shape_params() -> dict[str, dict[str, float]]:
    """Each skill's `ShapeParams`, parsed, keyed by the skill's own name.

    READ SO THAT `VALUE_IS_A_DIFFERENCE` BELOW CANNOT GO STALE. A node there
    adjusts a figure a skill's row states, and its workbook value is the
    DIFFERENCE between that figure and the one the node's sentence states. If
    the base were written out here as a constant, re-tuning the skill row would
    leave the node's arithmetic silently wrong and nothing would say so.
    """
    parsed: dict[str, dict[str, float]] = {}
    for row in rows_of(WEAPON_SKILLS_CSV):
        values: dict[str, float] = {}
        for part in row["ShapeParams"].split(";"):
            if "=" not in part:
                continue
            key, _, raw = part.partition("=")
            try:
                values[key.strip()] = float(raw.strip())
            except ValueError:
                # `Minions=Imp:1` and other non-numeric parameters. Nothing
                # here asks about one, and refusing would make this fixture
                # fail on rows it has no opinion about.
                continue
        parsed[row["SkillName"]] = values
    return parsed


@pytest.fixture(scope="module")
def stats() -> set[str]:
    # A FLAT ROW IN THE EFFECTS FILE SUPPLIES A STAT TOO, and so does a flat
    # implicit on an item base. See `test_every_stat_is_one_the_game_supplies`
    # below for why, and for why a rolled affix does not.
    return ({row["Stat"] for row in rows_of(CLASS_STATS_CSV)}
            | {row["Stat"] for row in rows_of(ATTRIBUTES_CSV)}
            | {row["Stat"] for row in rows_of(EFFECTS_CSV)
               if row["ValueKind"].strip().lower() == "flat"}
            | gen.item_base_flat_stats(rows_of(ITEM_BASES_CSV))
            # AND A COLUMN ON AN ITEM BASE SUPPLIES ONE TOO, since issue #1002.
            # A swing rate is a column rather than an implicit, because two
            # weapons average theirs; see `item_base_column_stats` in
            # tools/generate_datatables.py for why that is a real base under an
            # increase all the same.
            | gen.item_base_column_stats(rows_of(ITEM_BASES_CSV))
            # AND A BASE THE ENGINE STATES IN C++, since issue #985. That one
            # cannot be seen from any CSV, so it is named one stat at a time with
            # the code that supplies it. Imported rather than restated for the
            # reason the header of this file gives about the generator's own
            # rule: two spellings of one rule is the drift this whole file exists
            # to catch.
            #
            # NAMING ONE HERE IS AN EXEMPTION, AND AN EXEMPTION IS A PROMISE.
            # Issue #1025: the first entry named a constant nothing ever put on a
            # character, so this fixture said the stat was supplied, the check
            # below passed, and the base really was zero.
            # `test_every_engine_supplied_base_names_code_that_exists` is the
            # nearest a Python test can get to holding the other side of it. The
            # rest is held in the engine, by
            # `Cataclysm.PlayerStats.EveryEngineSuppliedBaseReachesACharacter`.
            | set(gen.ENGINE_SUPPLIED_BASES)
            # AND THE STATS THAT DELIBERATELY HAVE NO ATTRIBUTE, since #1733.
            #
            # A DIFFERENT KIND OF ENTRY FROM THE LINE ABOVE, and the difference
            # is the whole reason it is a separate call. `ENGINE_SUPPLIED_BASES`
            # promises code puts a BASE on the character. These have no base and
            # can have none: a minion's damage, health and attack interval come
            # from its own type row, and a summoner's gear supplies an increase
            # to apply to that rather than a value of its own. `mana_on_hit` is
            # the basic attack's own figure, and a row may only remove it
            # (issue #1791).
            #
            # READ OUT OF THE C++ RATHER THAN RESTATED. `ENGINE_SUPPLIED_BASES`
            # is a Python restatement held honest by a symbol-existence check;
            # this one cannot drift because there is only one list.
            # `test_the_exempt_stats_are_read_from_the_engine` below states what
            # that parse is allowed to return.
            | gen.stats_with_no_attribute())


@pytest.fixture(scope="module")
def declared_tags() -> set[str]:
    openpyxl = pytest.importorskip("openpyxl")
    if not WORKBOOK.is_file():
        pytest.skip(f"{WORKBOOK.name} is not present")

    book = openpyxl.load_workbook(WORKBOOK, read_only=True)
    declared = {str(row[0]).strip()
                for row in book["Tags"].iter_rows(values_only=True)
                if row and row[0]} - {"Tag Name"}

    # THE PARENTS UNREAL CREATES IMPLICITLY COUNT TOO. Declaring `Type.AOE.Aura`
    # gives `Type` and `Type.AOE` as well, so a required tag naming one of those
    # is legitimate. `known_tags` in tools/generate_datatables.py does the same.
    known: set[str] = set()
    for tag in declared:
        parts = tag.split(".")
        for depth in range(1, len(parts) + 1):
            known.add(".".join(parts[:depth]))
    return known


def test_every_effect_is_about_a_node_that_exists(effects, nodes):
    missing = sorted({row["Node"] for row in effects} - set(nodes))
    assert not missing, (
        f"{EFFECTS_CSV.name} grants something to {missing}, and "
        f"{NODES_CSV.name} has no such node. The effect reaches nothing, and "
        "nothing at run time reports it."
    )


def test_every_row_name_is_its_node_and_an_index(effects):
    """The row name is the DataTable's key and nothing reads it.

    IT USED TO BE THE NODE NAME AND THAT IS WHY THIS EXISTS. Issue #953 gave a
    node the right to several rows, which a key cannot express, so the node moved
    into a column of its own and the row name became the node with `#1`, `#2` and
    so on after it. A row whose name no longer agrees with its `Node` column
    would still load and still apply, so nothing would report it; what it would
    break is a person reading the file.
    """
    counts: dict[str, int] = {}
    for row in effects:
        counts[row["Node"]] = counts.get(row["Node"], 0) + 1
        expected = f"{row['Node']}#{counts[row['Node']]}"
        assert row["Name"] == expected, (
            f"a row for {row['Node']} is named {row['Name']!r} and should be "
            f"{expected!r}. Regenerate with python tools/generate_datatables.py."
        )


def test_no_node_grants_the_same_stat_twice(effects):
    """Two rows for one node are for two different stats.

    A NODE MAY HAVE SEVERAL ROWS SINCE ISSUE #953, because several nodes grant
    two things at once: "+1% increased Maximum Health and +0.5% increased Armor",
    and the Masochist's starting node, which grants three Fervour rates. What is
    still a mistake is the SAME stat twice on one node, which is what copying a
    spreadsheet row and forgetting to change the stat produces. Both would apply
    and the node would be worth double what it says.
    """
    seen: dict[tuple[str, ...], int] = {}
    for row in effects:
        # THE CONDITION IS PART OF WHAT MAKES A ROW DISTINCT since issue #959.
        # A node giving one amount always and more of it below a threshold is a
        # real shape, and it is two rows on the same node and the same stat.
        #
        # AND SO IS THE SCALE, since issue #968, for the same reason: a node
        # could give a fixed amount and a further amount that grows with a
        # state. `tools/generate_datatables.py` keys its own check the same way.
        #
        # AND THE CAPSTONE OPTION AND THE POINT THRESHOLD, since 2026-11-24, which
        # is the key `passive_effects` in the generator has used since issues
        # #1029 and #1755. The Demonic tree rework made it matter: under the
        # project owner's rule of 2026-11-24 (question 4 of the Masochist audit),
        # whole-number "for every 2 points" steps replaced per-point values below
        # 1, and each step was the same row at its own `MinPoints`, so without
        # the threshold in the key five steps of Brutal Determination read as one
        # row written five times. The owner reversed that rule on 2026-12-20:
        # every point pays, a decimal is allowed, and no node has such steps
        # since #3480. An "At N points:" row still sits at its own `MinPoints`.
        #
        # AND THE SECOND CONDITION, since the War riders of 2026-11-25:
        # Quickened Edge's two crit chance rows are both under `in_frenzy`, the
        # second also above 75% Fervour, and they are two rows.
        #
        # AND THE REQUIRED TAGS, since the Saboteur's rows of 2026-11-25: Bag of
        # Tricks lowers what traps reserve and what gadgets reserve, one stat on
        # `Type.Trap` and on `Type.Gadget`. The generator's key has them too.
        #
        # AND THE ACTION AND ITS EVENT, since Scrap Mines (V5b1, 2026-11-25):
        # one action on `gadget_destroyed` and the same on `gadget_expired`,
        # two rows with no stat that differ only in the event they act on.
        key = (row["Node"], row["Stat"], row["Condition"],
               row["ConditionValue"], row["Scale"], row["ScaleStep"],
               row.get("Option", ""), row.get("MinPoints", ""),
               row.get("Condition2", ""), row.get("ConditionValue2", ""),
               row.get("RequiredTags", ""), row.get("Action", ""),
               row.get("ActionEvent", ""))
        seen[key] = seen.get(key, 0) + 1

    twice = sorted(key for key, count in seen.items() if count > 1)
    assert not twice, (
        f"{twice} appear more than once in {EFFECTS_CSV.name} as a node, stat, "
        "condition and scale. Two rows on one node are for two different stats, "
        "or for the same stat under different conditions or scales; anything "
        "else applies both and the node is worth double what it says."
    )


#: The states a bonus may depend on: the words the node must contain, and how
#: the condition's own value is written in that sentence.
#:
#: `tools/generate_datatables.py` holds the same set of names and refuses one it
#: does not know; this holds what the words have to say.
#:
#: THE VALUE'S UNITS ARE PART OF THE ENTRY, since issue #962. A health threshold
#: is written "20%" and a window is written "2 seconds", so one shared format
#: would have looked for "2%" in a sentence about seconds and failed on a
#: perfectly correct row.
#:
#: "second" WITHOUT THE PLURAL, so that "1 second" and "2 seconds" both match.
#:
#: A VALUE FORM OF `None` MEANS THE CONDITION COMPARES NOTHING, so there is no
#: number to find and the value is asserted to be zero instead. Issue #962.
#: Such a condition names a state rather than a threshold, and looking for any
#: number in a sentence like "While you are Bleeding, +2% increased Attack Speed
#: per point" would find the 2 belonging to the bonus itself and pass for the
#: wrong reason. `SCALE_WORDS` below already carries the same convention.
CONDITION_WORDS = {
    "health_at_or_below": ("at or below", "{value:g}%"),

    # AND THE OTHER SIDE OF THAT BOUNDARY. Issue #1051. The Final Vow's first
    # option, The Last Drop, reads "While below 20% health your skills cost no
    # health", and it is the only node in the game that states a health
    # threshold as a STATE and words it "below". The seven that say "at or
    # below" take the predicate above.
    #
    # "below" ALONE IS A WEAK POSITIVE AND `CONDITION_WORDS_MUST_NOT_SAY` BELOW
    # IS WHAT MAKES THE PAIR SHARP, because "below 20% health" is a substring of
    # "at or below 20% health". Requiring only the first would let a node
    # stating the second carry the strict predicate and be worth nothing to a
    # character sitting exactly on the threshold, which is the drift this whole
    # check exists to catch.
    "health_below": ("below", "{value:g}%"),

    # AND THE ONE THAT POINTS UPWARDS. Issue #1070. The Second Vow's third
    # option, Ceaseless Penance, reads "Debuffs on you no longer expire while
    # you are above 50% health", and it is the only node in the game that asks
    # whether health is still HIGH.
    #
    # "you are above" AND NOT "above" ALONE, and the reason is a node that
    # already exists rather than a hypothetical one. Grand Tithe says "a skill
    # whose health COST is above 10% of your maximum health", which contains
    # "above" and is a question about the skill rather than about the character.
    # Requiring the subject as well as the word is what keeps this row off that
    # node. It needs no `CONDITION_WORDS_MUST_NOT_SAY` entry for the same
    # reason: the fragment is already unique.
    #
    # AND "while above", Colossus Eternal's (the War vow options' third slice,
    # second half, V3b, 2026-11-25): "While above 75% health, your attacks deal
    # bonus damage". Still the character's own health and never a cost: Grand
    # Tithe's sentence holds no "while above".
    "health_above": (("you are above", "while above"), "{value:g}%"),
    # VITAL STRIKE, R13 (engine slice E1 of the War trees, 2026-11-27): "While your health is full", at or above 100%.
    # THE VALUE FORM NAMES NO FIGURE, because the sentence states "full" for the 100: the form is the words, and the
    # row's 100 is held by `test_war_trees_data_rows_scripts.py` instead.
    "health_at_or_above": ("while your health is full", "while your health is full"),

    "seconds_after_health_cost": ("after you pay a health cost",
                                  "{value:g} second"),
    # THE WORDS INCLUDE "above", WHICH IS THE POINT. Issue #983. This is the one
    # threshold in the tree written the other way round from every health
    # threshold, and a node reworded to "at or below" while the row kept saying
    # `skill_health_cost_above` would be worth the opposite of what a player
    # reads. Requiring the word here is what notices.
    #
    # AND "COSTS HEALTH" FOR A THRESHOLD OF NOUGHT, since the Demonic tree rework
    # of 2026-11-24. Exsanguinate became "A skill that costs health deals 30% more
    # damage": strictly above 0% is any cost at all, and the sentence says so in
    # those words rather than as "above 0%". The value form is a table so that the
    # 0 can only ever be written that way, and Grand Tithe's 2 (the order fix of
    # the same day) only as "2%"; a third threshold needs its own entry here.
    "skill_health_cost_above": (("health cost is above", "costs health"),
                                {0.0: "costs health", 2.0: "2%"}),

    # THE WORDS ARE THE STATE WORDING AND NOT THE EVENT ONE, and that is the
    # whole of what this entry guards. Issue #1026. Seventeen nodes across the
    # four trees say "at maximum Fervour" and nearly all of them mean an EVENT --
    # "when you attack at maximum Fervour", "Killing an enemy with an attack made
    # at maximum Fervour" -- which is a different rule from one that holds for as
    # long as it is true. Only Communion of Pain says "your Fervour is at
    # maximum". Requiring that wording is what refuses the other seventeen, in
    # the same way `health_at_or_below` refuses a node that says "dropping
    # below".
    # THE ONE CONDITION HERE THAT COUNTS POINTS RATHER THAN A SHARE. Issue
    # #1515. Set Against It reads "While you have 50 or more Fervour", so the
    # fragment carries the pool's NAME as the design writes it -- the sheet's
    # `class_resource` is called Fervour in every Ravager and Masochist
    # sentence -- and the value is written plainly, with no percent sign,
    # because the number is a count.
    #
    # NO ENTRY IN `CONDITION_WORDS_MUST_NOT_SAY` FOR IT. That guard exists for a
    # predicate confusable with a neighbour's words. The neighbour reading this
    # pool as a share, `class_resource_above`, is used by passive rows since
    # slice D (Precision, Prepared, Vital Strikes, and Razor Mind and
    # Quickened Edge since the War riders), and the two are told apart by the
    # number: a share is written "75%", a count "50 Fervour" -- which is why
    # the second wording below carries the pool's name after the number.
    #
    # AND STEELED RESOLVE'S "While above 50 Fervour" (the War riders,
    # 2026-11-25), read as at least 50: the only points condition is inclusive,
    # and the two readings differ at the single value 50 of a pool that drains
    # in quarter-second steps. A judgement, recorded in docs/DECISIONS.md.
    #
    # AND UNDYING'S "if you have at least 50 Fervour" (the Fervour spends,
    # 2026-11-25), the inclusive reading in so many words.
    "class_resource_points_at_least": (("or more fervour", "while above", "have at least"), "{value:g}"),
    # A SOUL COLLECTOR VOW'S FERVOUR THRESHOLD, the Death trees' slice C3d
    # (2026-11-25): "while you hold 20 or more Fervour", the same words.
    "fervour_threshold_reached": ("or more fervour", "{value:g}"),
    # EMPTY HANDS, the Death trees' slice C3e (2026-11-25): "while you hold
    # fewer than 20 Fervour".
    # AND THE MAW'S EMPTY STOMACH (2026-12-22): "while you hold less than 30 Fervour".
    "class_resource_points_below": (("fewer than", "hold less than"), "{value:g} fervour"),
    # DEATH'S FOCUS, the Soul Collector tree's slice 3 (2026-12-20): "While
    # above 100 Fervour", STRICTLY above, as the owner ruled for this node on
    # 2026-12-19. `class_resource_points_at_least` also accepts "while above"
    # (Steeled Resolve's, read as inclusive before this condition existed).
    "class_resource_points_above": ("while above", "{value:g} fervour"),

    # "IS FULL" TOO, since the Ravager's Pressing of 2026-11-24: "While your
    # Fervour is full". The same predicate, in the words the audit wrote.
    # AND "IS AT ITS MAXIMUM", the Soul Collector's Full Measure of 2026-11-24.
    # AND RIPOSTE'S "While at maximum Fervour this counter-attack also stuns"
    # (2026-11-25): a state held while the event happens, which "while" says,
    # unlike the seventeen "when you attack at maximum Fervour".
    # AND WHIRLWIND'S "while you are at maximum Fervour" (the War trees' engine slice E2, 2026-11-27).
    "class_resource_at_maximum": (("fervour is at maximum", "fervour is full", "you are at maximum fervour",
                                   "fervour is at its maximum",
                                   # AND THE FERRYMAN'S "While your bar is full",
                                   # the Death trees' slice C4c1 (2026-11-25).
                                   "your bar is full", "while at maximum fervour"), None),
    # PASSED ON, the Death trees' slice C4c1 (2026-11-25): "the damage your hit
    # deals beyond what killing an enemy needed".
    "killing_blow_was_a_hit": ("damage your hit deals", None),
    # RELENTLESS, the Shadow tree's slice S6 (2026-12-20): "Enemies that die from your bleed or poisons".
    "killing_blow_was_bleed_or_poison": ("die from your bleed or poisons", None),
    # THE SABOTEUR'S DEVICE CONDITIONS, 2026-11-25. Sentry Network's "while
    # within 15 meters of at least one active gadget"; Ambush's "enemies that
    # have not yet triggered one of your traps"; and Overcautious's "for 2 seconds
    # after one of your gadgets is hit", as the owner's Saboteur tree edit of
    # 2026-12-21 states what "while any of your gadgets are under attack" meant.
    "own_gadget_within_metres": ("of at least one active gadget", "{value:g} meters"),
    "target_not_yet_triggered_your_trap": ("have not yet triggered one of your traps", None),
    "seconds_after_gadget_struck": ("after one of your gadgets is hit", "for {value:g} seconds"),
    # AND THE SABOTEUR'S GADGET CONDITIONS OF THE WAR TREES' WINDOW 2 (2026-11-28). Siege Mode's "Once you have stood
    # still for 3 seconds", the player's own stillness before the bonus begins; Last Stand Protocol's "When a gadget is
    # reduced below 25% HP ... for 5 seconds", the window after the gadget fell; and Jury Rigged's "while it is below
    # full HP" (its words since the owner's Saboteur tree edit of 2026-12-21), which compares nothing.
    "player_stationary_for_seconds": ("stood still for", "{value:g} second"),
    "gadget_fell_below_quarter_within_seconds": ("reduced below 25% hp", "for {value:g} second"),
    "gadget_reprieved_below_full_health": ("while it is below full hp", None),

    # THE CONDITIONS THE DEMONIC TREE REWORK OF 2026-11-24 PUT ON A PASSIVE ROW
    # FOR THE FIRST TIME. Each was already known to the generator and the game;
    # none had a passive row, so none had words here. The words are the clause
    # of the approved sentence that states the condition.
    #   Provoked (Masochist)            "for 4 seconds after you are hit"
    #   Never Still (Ravager)           "while out of combat"
    #   Hunter's Pace (Ravager)         "For 4 seconds after you use a Movement skill"
    #   Onset (Ravager)                 "Your first hit against each enemy"
    #   Sustained Assault (Ravager)     "After 5 seconds in combat"
    #   Subjugator, Long Servitude      "enemies carrying your curse", a condition
    #     (Ritualist)                   the rework added to the game
    # AND COUNTER STANCE'S "for 3 seconds after taking a hit" (the War trees' engine slice E2, 2026-11-27).
    # AND "IF YOU HAVE BEEN HIT IN THE LAST 4 SECONDS": Blood and Sweat, the owner's Bulwark tree edit of 2026-12-21.
    # AND THE MAW'S DO NOT TOUCH (2026-12-22): "for 3 seconds after an enemy hits you".
    "seconds_after_hit_taken": (("after you are hit", "after taking a hit", "been hit in the last", "after an enemy hits you"),
                                "{value:g} second"),
    # COUNTER STANCE'S "If you take two hits within 1 second", the War trees' engine slice E2 (2026-11-27).
    "two_hits_taken_within_seconds": ("take two hits within", "{value:g} second"),
    # AND ENGINE SLICE E2'S OTHER TWO (2026-11-27): Death Strike's and Feeding Frenzy's "Dual wield only" outside
    # Frenzy, and Consecutive Blocks' "an unblocked hit".
    "dual_wielding_outside_frenzy": ("dual wield only", None),
    "hit_taken_was_unblocked": ("unblocked hit", None),
    # THE WAR ROWS OF SLICE D, plan_death_and_war.md, 2026-11-24: Punishing Blow's
    # "for 3 seconds after a successful block", On Your Toes' "for 3 seconds after
    # successfully evading", and "while above 50% Fervour" (Precision, Vital
    # Strikes) and "while above 50% of your maximum Fervour" (Prepared).
    "seconds_after_block": ("after a successful block", "{value:g} second"),
    "seconds_after_dodge": (("after successfully evading", "after you evade a hit"), "{value:g} second"),
    "class_resource_above": ("while above", "{value:g}%"),
    # ITS COMPLEMENT, the Saboteur's rows of 2026-11-25. A node may state it only
    # as the other side of a "while above": see `STATED_AS_ITS_COMPLEMENT`.
    "class_resource_at_or_below": ("at or below", "{value:g}%"),
    "out_of_combat": ("out of combat", None),
    # AND "YOUR MOVEMENT SKILL", the Shadow's Fresh Start and Tumble of 2026-11-24.
    "seconds_after_movement_skill": (("after you use a movement skill",
                                      "after you use your movement skill",
                                      "of using your movement skill"),
                                     "{value:g} second"),
    # AND OPENING STRIKE'S WORDING, the Shadow's 25 vow, option 1: "Your first
    # hit on an enemy at full health" (the Death trees' slice C6b1, 2026-11-25).
    "target_not_yet_struck_by_you": (("first hit against each enemy", "your first hit on an enemy"), None),
    "in_combat_for_seconds": ("in combat", "{value:g} second"),
    "target_carries_your_curse": ("carrying your curse", None),
    # DEATH'S PATIENCE, the Death trees' slice C4a (2026-11-25): "an enemy that
    # carries your Poison or Bleed".
    "target_carries_your_poison_or_bleed": ("carries your poison or bleed", None),
    # THE CHARACTER STRUCK IS IN THE ASKER'S SIPHON, the Death trees' slice C2
    # (2026-11-25): Soul-Heavy Air, "Enemies in your Siphon take 1% increased
    # damage from you". No value.
    "target_in_your_siphon": ("enemies in your siphon", None),
    # "for 4 seconds after you spend Fervour": Quick Kindling and Burnt Offering,
    # the Death trees' slice C3a (2026-11-25).
    "seconds_after_fervour_spent": ("after you spend", "{value:g} second"),

    # THE FIVE MOVEMENT CONDITIONS. Issue #41, slice 2. No row in
    # PassiveEffects.csv uses any of them yet, so these entries are not
    # exercised today; they are here because a name missing from this map is a
    # name whose row nothing compares against its node's own words.
    # AND THE SHADOW'S Moving Target, 2026-11-24, says "while you are moving".
    "while_moving": (("while moving", "while you are moving"), None),
    # TWO WORDINGS OF ONE PREDICATE. Issue #1515. `Ritual Focus` says
    # "Skills you cast while standing still cost no mana", and standing
    # still is what this predicate is. Widening the entry is what this
    # table's own comment says to do rather than wording the design prose
    # around the test.
    # AND THE SINGULARITY'S Fixed Star, 2026-12-22, says "While you stand still".
    "while_stationary": (("while stationary", "while standing still", "while you stand still"), None),

    # TWO WORDINGS EXIST FOR THIS ONE IN THE NODES, and the fragment chosen here
    # matches only the first: "after remaining stationary for 3 seconds" and
    # "while you have not moved in the last 2 seconds". A node written the
    # second way will fail this check, and that is the check working: whoever
    # writes the first such row has to either reword the node or widen this
    # entry, rather than discovering later that the row and the sentence
    # disagreed.
    # WIDENED ON 2026-09-13, WHICH IS WHAT THE PARAGRAPH ABOVE SAID TO DO. The
    # Ritualist's `Unbroken Focus` is the first row to carry this condition and
    # it is written the second way: "while you have not moved for 2 seconds".
    # The prose is good and says exactly what the condition means, so the entry
    # widened rather than the node being reworded to suit a test.
    # AND IMMOVABLE'S "while you have not moved in the last 2 seconds" (the War
    # riders, 2026-11-25).
    "stationary_for_seconds": (("stationary for", "not moved for", "not moved in the last"),
                               "{value:g} second"),

    # "while you have not attacked in the last 3 seconds" is the only wording in
    # the trees, and "not attacked" is unique to it.
    "not_attacked_for_seconds": ("not attacked", "{value:g} second"),
    # THE OTHER WAY ROUND, the Avatar of Madness' Quiet Corner: "while no enemy has hit you in the last 3 seconds".
    "not_hit_for_seconds": ("no enemy has hit you in the last", "{value:g} second"),

    # THE FIRST PREDICATE THAT COMPARES A DISTANCE. Standing Apart, the
    # Ritualist's 100-point capstone third option, reads "You take 25% less
    # damage from enemies more than 6 metres away from you" and is the only node
    # in the game that asks how far away the character hitting it stood.
    #
    # "more than" IS REQUIRED AND IT IS THE WHOLE GUARD. The predicate is
    # strictly greater than, so a character at exactly the threshold takes full
    # damage. A node reworded to "at least" while the row kept this name would be
    # worth something different at exactly that distance, which is the drift this
    # check exists to catch -- the same argument `skill_health_cost_above` makes.
    #
    # THE VALUE FORM CARRIES NO PERCENT SIGN, unlike every entry above, because
    # the number is a distance rather than a share of anything.
    "attacker_beyond_metres": ("more than", "{value:g} metre"),

    # THE FIRST PREDICATE WHOSE VALUE IS A COUNT OF THINGS RATHER THAN A
    # THRESHOLD ON ONE. Issue #1597. "While an enemy is within 4 metres" is
    # this with 1 and "while three or more enemies are within 4 metres" is
    # the same name with 3, because the first is the special case of the
    # second.
    #
    # THE FRAGMENT IS "within" AND NOT THE RADIUS, deliberately. Both nodes
    # say "within 4 metres", and writing "within 4 metre" here would pass
    # today and refuse the next row at 3 or 8 metres -- which the data already
    # uses elsewhere. The radius is checked by the generator's own bound, not
    # by this sentence match.
    #
    # THE VALUE FORM IS A MAPPING, WHICH IS NEW IN THIS FILE. Every entry
    # above formats the value as digits and looks for them; these two nodes
    # write their counts as WORDS and contain no such digit. "1" appears in
    # neither sentence, so a numeric form would fail on a correct row -- and
    # a form of `None` is worse, because that means "this predicate compares
    # nothing" and would assert the count must be zero.
    "enemies_in_reach_at_least": ("within",
                                 # AND EYE OF THE STORM'S "3 or more" (the War trees' engine slice E3, 2026-11-27).
                                 {1.0: "an enemy", 3.0: ("three or more", "3 or more")}),

    # AND THE COUNT OF ENEMIES ONE ATTACK STRUCK TOGETHER. Issue #1515.
    # Sundering reads "when they hit three or more enemies at once". The count
    # is written as words, so the value form is a mapping, for the reason the
    # entry above gives.
    #
    # THE FRAGMENT IS "enemies at once" AND NOT "hit". "Hit" is in sentences
    # about every kind of blow; "at once" is what says the enemies were struck
    # together by one attack rather than counted near the character, which is
    # the difference between this predicate and the one above.
    "enemies_hit_at_least": ("enemies at once", {3.0: "three or more"}),

    # THE THREE PREDICATES THAT READ AN AILMENT ON THE OTHER CHARACTER. Issue
    # #1515. Each names its ailment, so the value form is None: there is no
    # threshold, and looking for a number would find the 2 belonging to the
    # bonus itself, which is the trap the header above records.
    #
    # THE FRAGMENTS ARE WHOLE PHRASES RATHER THAN THE AILMENT'S NAME, and that
    # is what keeps each off the other two nodes. All three sentences contain
    # "crippled" or "weakened", so a one-word fragment would pass on any of
    # them; "against crippled enemies" appears only in Run Them Ragged, "both
    # crippled and weakened" only in Nothing Left In Them, and "you have
    # weakened" only in Wearing Them Down.
    #
    # NO `CONDITION_WORDS_MUST_NOT_SAY` ENTRY IS NEEDED, and that was checked
    # rather than assumed: none of these three fragments is a substring of
    # either other sentence, which is the condition that map exists for.
    # TWO WORDINGS OF ONE PREDICATE. Issue #1515. `Ravager_basic_c_a2` says
    # "against Crippled enemies" and `Never Lets Go` says "damage to
    # Crippled enemies"; both are the same promise, and widening the entry
    # is what this table's own comment says to do rather than wording the
    # design prose around the test.
    # AND PRESSURE SENSITIVE'S "Enemies slowed by your traps also take +15%"
    # (2026-11-25): a trap's slow is a Cripple; the row asks any Cripple, a
    # judgement recorded in `tools/reapply_war_saboteur_rows_workbook.py`.
    "target_carries_cripple": (("against crippled enemies",
                                "damage to crippled enemies", "enemies slowed by your traps"), None),
    "target_carries_cripple_and_weaken": ("both crippled and weakened", None),

    # AND THE ONE THAT ASKS ABOUT THE ATTACKER RATHER THAN THE TARGET. Spreading
    # Hurt reads "+4% increased Area of Effect per point for attacks that Cripple
    # or Weaken", which is a question about what this character's blows CAN do,
    # not about what the thing in front of it is already carrying. The two above
    # read the target's debuffs; this one reads the attacker's own chances.
    #
    # WHICH IS WHY IT WORKS ON A ROW THE OTHERS WOULD NOT REACH. An area of
    # effect is decided when the skill goes off, before anything has been hit,
    # so a condition about the target would be false every time for this node.
    "can_cripple_or_weaken": ("cripple or weaken", None),

    # TWO HANDS, `Ravager_basic_b_b0`: "Two-handed weapons only." Issue #1515.
    # The equipped weapon's base row takes two hands.
    "wielding_two_handed_weapon": ("two-handed weapons only", None),

    # THE BERSERKER'S STATES, 2026-11-25. Frenzy's "Dual wield only", and the
    # two states' own "While in Wrath" and "While in Frenzy".
    "dual_wielding": ("dual wield only", None),
    # AND THE SOUL COLLECTOR'S STARTING NODE, "You deal 1% more damage for every 2 Fervour you hold", whose damage rows
    # are stated under `fervour_held_adds_damage` so that Death Made Flesh can take them away (issue #2951): the words
    # are the Fervour held that the rows add damage for.
    "fervour_held_adds_damage": ("1% more damage for every 2 fervour you hold", None),
    # AND TITHE OF THE DEAD'S "against enemies within 6 metres of you" (issue #2951): the struck enemy's distance.
    # AND THE SINGULARITY'S Fixed Star, 2026-12-22: "enemies within 3 metres of you take 30% more damage from you".
    "target_within_metres": (("against enemies within", "enemies within 3 metres of you take"), "{value:g} metres"),
    "in_wrath": ("while in wrath", None),
    "in_frenzy": ("while in frenzy", None),
    # THE WAR TREES' SLICE E1 (2026-11-27): Executioner's "Melee attacks made at maximum Fervour", Vital Strike's "on
    # critical melee strikes" (R13), Relentless' "every melee hit that does not crit", Stalwart's and Reinforced
    # Guard's "while a shield is equipped", Open Wounds' "to bleeding enemies" (R10) and Dead Weight's "while crowd
    # controlled" (R27).
    # AND THE WAR TREES' ENGINE SLICES E2 AND E3 (2026-11-27): Apex Predator's "an attack made at maximum Fervour",
    # Coup de Grace's "attacks made at maximum Fervour", Whirlwind's and Seismic Slam's "you attack at maximum Fervour".
    "attack_at_full_fervour": (("melee attacks made at maximum fervour", "attack made at maximum fervour",
                                "attacks made at maximum fervour", "you attack at maximum fervour",
                                # VITAL STRIKES, the owner's Berserker tree edit of 2026-12-21.
                                "your attack at maximum fervour"), None),
    # AND CRIMSON PACT'S "Only your critical strikes leech life" (the same edit), which states both sides: leech on a
    # critical strike, and none on any other blow.
    "blow_was_critical": (("on critical melee strikes", "only your critical strikes"), None),
    # AND KILLING RHYTHM'S "Missing a critical strike" (the War trees' engine slice E2, 2026-11-27).
    "blow_was_not_critical": (("does not crit", "missing a critical strike", "only your critical strikes"), None),
    # IRON WILL'S "While you are leeching life" (the same edit): a payment of life leech in the last second.
    "leeching_life": ("while you are leeching life", None),
    "holding_shield": ("while a shield is equipped", None),
    "not_holding_shield": ("do not hold a shield", None),
    "target_carries_bleed": ("to bleeding enemies", None),
    "while_crowd_controlled": ("while crowd controlled", None),

    # BRUTE FORCE, the War riders of 2026-11-25: "+10% damage per point against
    # staggered enemies". The character struck is staggered.
    # AND THE SINGULARITY'S "against Elite and stronger enemies while they are staggered" and "a staggered enemy's Armor".
    "target_is_staggered": (("against staggered enemies", "while they are staggered", "a staggered enemy's armor"), None),
    # THE SINGULARITY'S SIX, 2026-12-21: "for 4 seconds after you move an enemy" (Carried Along, Weight Behind It), "Damage
    # Reduction ... against staggered enemies" (the enemy that strikes), "for hits that strike only one enemy", "enemies
    # inside them take 1% increased damage from you" (the areas your skills leave), and "against ranged attacks and spells".
    "seconds_after_enemy_moved": ("after you move an enemy", "{value:g} second"),
    # THE MAW'S FOUR, 2026-12-22: "for 4 seconds after you eat an enemy", "for 6 seconds after you eat an Elite or stronger
    # enemy", "Enemies below 50% health deal 1.5% less damage to you" and "against enemies that cannot move".
    "seconds_after_enemy_eaten": ("after you eat an enemy", "{value:g} second"),
    "ate_an_elite_within_seconds": ("after you eat an elite", "{value:g} second"),
    "opponent_health_below": ("% health deal", {50.0: "50%"}),
    "target_cannot_move": ("enemies that cannot move", None),
    # THE AVATAR OF MADNESS' NINE, 2026-12-22.
    "target_is_mad_or_frightened": (("against mad and frightened enemies", "of a mad or frightened enemy"), None),
    "target_is_frightened": (("against frightened enemies", "enemy you frighten"), None),
    "opponent_is_mad": ("against mad enemies", None),
    "target_struck_by_an_enemy_within_seconds": ("took a blow between enemies in the last", "{value:g} second"),
    "opponent_struck_by_an_enemy_within_seconds": ("took a blow between enemies in the last", "{value:g} second"),
    "target_madness_or_fear_ended_within_seconds": ("whose madness or fear ended in the last", "{value:g} second"),
    "seconds_after_enemy_maddened": ("after you madden or frighten an enemy", "{value:g} second"),
    "mad_enemy_near": ("while a mad enemy is within 10 metres of you", None),
    "target_has_another_enemy_within_metres": ("has another enemy within", "within {value:g} metres of it"),
    # AND THE MAW'S BELLY'S THREE, THE SAME DAY: Acid, Hard to Budge, and the four about an empty belly.
    "seconds_after_meal_digested": ("after you digest a meal", "{value:g} second"),
    "meals_held_at_least": ("meals in your belly", "at least {value:g} meals"),
    "belly_empty": ("while your belly is empty", None),
    # AND ITS STAGE 2'S THREE, 2026-12-22.
    "target_neighbours_at_least": ("within 2 metres of it", {1.0: "has another enemy", 2.0: "two or more other enemies"}),
    "target_stands_alone": ("no other enemy within 4 metres of it", None),
    "target_in_inner_half_of_area": ("in the inner half of an area you strike", None),
    "opponent_is_staggered": ("against staggered enemies", None),
    "enemies_hit_at_most": ("hits that strike only", {1.0: "hits that strike only one enemy"}),
    "target_in_your_zone": ("areas your skills leave on the ground", None),
    "hit_is_ranged_attack": ("against ranged attacks", None),
    "hit_is_spell": ("ranged attacks and spells", None),

    # SET UPON, `Ritualist_basic_a_b0`, and SET THE PACK ON, the first option of
    # `Ritualist_capstone_100`: "enemies you have damaged in the last 2
    # seconds". Issue #1515. The singular matches the plural, as elsewhere.
    # AND DANCING BLADES' "each unique enemy you have hit in the last 3 seconds ... against that enemy" (the War trees'
    # slice E1, 2026-11-27).
    "target_damaged_by_you_within_seconds": (("damaged in the last", "you have hit in the last"), "{value:g} second"),

    # GRIM WAKE, `SoulCollector_basic_b_a2`: "Enemies within 3 metres of an enemy
    # you kill take 2% increased damage from you per point for 3 seconds." The
    # Death trees' slice C4c2 (2026-11-25). The row's reach is the 3 metres.
    "target_near_your_kill_within_seconds": ("of an enemy you kill", "{value:g} second"),

    # REAPER'S EDGE, the Soul Collector's 100 vow, option 2: "Your hits kill a
    # non-Boss enemy below 15% health outright, and those kills give double
    # Fervour." The Death trees' slice C4d1 (2026-11-25).
    "kill_was_an_execute": ("those kills give double", None),

    # WEARER OF THE DEAD, the Soul Collector's 200 vow, option 1: "Killing an
    # Elite or stronger creature gives you its modifiers for 20 seconds." The
    # Death trees' slice C4d3 (2026-11-25). The value is a place in
    # WORN_ENEMY_MODIFIERS, one row a modifier: each place is "its modifiers",
    # so the words are listed against the places, as counts written in words
    # are. A place added to the list is refused here until it is listed too.
    # BRIM, the Shadow's `basic_spine_010`: "your next hit is a critical strike
    # and deals +5% increased damage per point". The Death trees' slice C6a
    # (2026-11-25). It names a state.
    "next_hit_is_critical": ("your next hit is a critical strike", None),

    # THE FOUR OF THE DEATH TREES' SLICE C6b1 (2026-11-25): From Behind's "hits
    # that strike an enemy from behind"; Opening Strike's "an enemy at full
    # health"; Venomed Prey's "enemies carrying your Poison"; Hit and Run's
    # "more than 4 metres from you".
    "target_struck_from_behind": ("from behind", None),
    "target_at_full_health": ("at full health", None),
    "target_carries_your_poison": ("carrying your poison", None),
    "target_beyond_metres": ("metres from you", "more than {value:g} metres"),
    # THE TWO OF THE DEATH TREES' SLICE C6b2 (2026-11-25): Arrival's "within 1
    # second after your movement skill ends"; Glancing Cuts' "Enemies your
    # movement skill hits take ... for 4 seconds".
    "seconds_after_movement_skill_ends": ("after your movement skill ends", "{value:g} second"),
    # THE THREE OF THE DEATH TREES' SLICE C6b3 (2026-11-25): Read the Blow's
    # "attacks from Elite and stronger enemies"; Vigil Over the Strong's "While
    # an Elite or stronger creature is within 15 metres" and Reaper's Due's
    # "while a Boss is within 15 metres", the value the rung. (Hunting Ground's
    # "While no enemy is within 20 metres", `no_enemy_in_reach`, was removed on
    # 2026-12-21, unused.)
    # AND THE SINGULARITY'S "Damage Reduction per point against Elite and stronger enemies".
    "opponent_rarity_at_least": (("attacks from elite", "damage reduction per point against elite"),
                                 {1.0: "elite and stronger enemies"}),
    # AND THE MAW'S "while an Elite or stronger enemy is within 15 metres of you" (2026-12-22).
    "enemy_of_rarity_in_reach": (("stronger creature is within", "stronger enemy is within", "a boss is within"),
                                 {1.0: ("elite or stronger creature is within", "elite or stronger enemy is within"),
                                  4.0: "a boss is within"}),
    # AND THE SINGULARITY'S "against enemies your Movement skill hit in the last 4 seconds".
    "target_struck_by_your_movement_skill_within_seconds": (("your movement skill hits", "your movement skill hit in the last"),
                                                            "{value:g} second"),
    # THE TWO OF THE DEATH TREES' SLICE C6d1 (2026-11-25): Gravekeeper's Hide's
    # "while three or more of your minions are within 6 metres of you", and
    # Shielding Ranks', Steadfast Among Them's and Ringed in Bone's "five or
    # more", the count written in words as for `enemies_in_reach_at_least`
    # above; Grave Cold's "enemies that have Necrosis".
    "minions_in_reach_at_least": ("of your minions are within",
                                  {3.0: "three or more of your minions",
                                   5.0: "five or more of your minions"}),
    "target_carries_necrosis": ("that have necrosis", None),
    # THE THREE OF THE DEATH TREES' SLICE C6d2 (2026-11-25): Bone Knit's "while
    # one of your minions has died in the last 3 seconds"; Death Ward's "for 3
    # seconds after one of your minions dies within 6 metres of you", its reach
    # the row's Reach Metres; Avenging Dead's "When a hit takes more than 5% of
    # your maximum health", an event condition judged at the stack's grant.
    "seconds_after_minion_death": ("has died in the last", "{value:g} second"),
    "minion_death_in_reach_within_seconds": ("after one of your minions dies within", "{value:g} second"),
    "hit_took_at_least_percent_of_max_health": ("when a hit takes more than", "{value:g}% of your maximum health"),
    # AND MARSHAL'S "Your minions within 10 metres of you".
    # AND CALLED TO HEEL'S "while they are within 8 metres of you" (the Death
    # line's finishing slice B, 2026-11-26).
    "minion_within_metres_of_you": (("your minions within", "while they are within"), "{value:g} metres of you"),
    # AND THE SHADOW'S DEATHMARK'S "The strongest enemy within 15 metres is
    # marked. It takes 30% more damage from you" (the Death trees' slice C6e).
    "target_marked_by_you": ("is marked", None),
    # AND GUARD THE MASTER'S "enemies with threat against you", since slice M3 of
    # the minion threat build (2026-12-09).
    "target_has_threat_against_you": ("enemies with threat against you", None),
    # AND FIRST AMONG THE DEAD'S "Your permanent minion with the most maximum
    # health" (the Death line's finishing slice B, 2026-11-26).
    "minion_has_your_most_maximum_health": ("your permanent minion with the most maximum health", None),
    # AND LICH FORM'S "Each time your Fervour reaches its maximum, for 10 seconds"
    # (the same slice), the first passive row on the clock the enchantments read.
    "seconds_after_resource_full": ("reaches its maximum", "for {value:g} seconds"),

    "wearing_enemy_modifier": ("gives you its modifiers",
                               {float(place): "its modifiers"
                                for place in range(1, len(gen.WORN_ENEMY_MODIFIERS) + 1)}),

    # NO ROW CARRIES THIS ONE YET. Wearing Them Down grants increased DAMAGE
    # REDUCTION, and which stat that row should use is with the project owner
    # on issue #1748. The entry is here because a name missing from this map is
    # a name whose row nothing compares against its node's own words -- the
    # reason the five movement conditions above were added before their rows.
    "opponent_carries_weaken": ("you have weakened", None),

    # THE FIRST PREDICATE THAT READS SOMEBODY ELSE'S HEALTH. Issue #1515.
    # `Cornered Quarry` says "against enemies below 35% health" and `Broken
    # Will` says "against enemies below half health".
    #
    # THE FRAGMENT NAMES THE SUBJECT AND NOT JUST THE COMPARISON, which is what
    # keeps this predicate and `health_below` apart. "below" alone appears in
    # both a sentence about the character's own health and one about an enemy's,
    # and the two are different rules on different characters. `health_above`
    # above solves the same problem the same way, by requiring "you are above"
    # rather than "above".
    #
    # NOT UNIQUE TO THESE TWO NODES, AND THAT IS CORRECT. `Berserker_twoh_007`
    # and `Berserker_dw_013` also say "against enemies below", at 25% and 20%.
    # Neither is authored yet and both would want exactly this predicate, so the
    # fragment identifying a family rather than one node is the right breadth.
    #
    # THE VALUE FORM IS A MAPPING, for the reason `enemies_in_reach_at_least`
    # below needs one: `Broken Will` writes its threshold as the word "half" and
    # contains no "50" anywhere, so a numeric form would fail a correct row.
    #
    # A COUNT MAY BE WRITTEN SEVERAL WAYS, and several means any of them. The
    # Shadow's Open the Throat, 2026-11-24, says "below 50% health" where Broken
    # Will says "half health"; its Last Breath and Executioner say 30%.
    # "enemy below" SINCE THE DEATH TREES' SLICE C1 (2026-11-25): Death Sentence,
    # "Your hits kill a non-Boss enemy below 15% health outright; Bosses take
    # double damage from you below 15%".
    "target_health_below": (("against enemies below", "enemy below"),
                            # 20 FOR DEATH STRIKE (the War trees' engine slice E2, 2026-11-27).
                            {15.0: "15%", 20.0: "20%", 25.0: "25%", 30.0: "30%", 35.0: "35%",
                             50.0: ("half health", "50%")}),

    # THE DEATH CLASSES' KILL GENERATOR, 2026-11-24 (slice B). The slain or
    # struck creature's rarity rung, written as words: the Soul Collector's
    # schedule "1 for each enemy you kill, 3 for an Elite, 5 for a Legendary, 8
    # for a Herald and 15 for a Boss", one row a rung, and "Elite or stronger" or
    # "Elite and stronger" for rung 1 and up.
    # AND THE MAW'S "It generates 4 Fervour, or 8 for an Elite, ..." (2026-12-22), whose first figure is for a Common enemy.
    # AND ITS RICH MEAT'S "An Elite you eat becomes 2 separate meals in your belly, a Legendary 3 and a Herald 5".
    "target_rarity_is": (("each enemy you kill", "for an elite", "for a legendary",
                          "for a herald", "an elite you eat becomes"),
                         {0.0: ("each enemy you kill", "it generates 4 fervour"), 1.0: ("for an elite", "an elite you eat"),
                          2.0: ("for a legendary", "a legendary 3"), 3.0: ("for a herald", "a herald 5")}),
    # AND DEATH SENTENCE'S "Bosses take double damage from you", its second condition, which this check reads since
    # the War line's riders (the bundle 3 merge, 2026-11-25).
    "target_rarity_at_least": (("elite or stronger", "elite and stronger", "for a boss", "bosses take"),
                               {1.0: ("elite or stronger", "elite and stronger"),
                                4.0: ("for a boss", "bosses take")}),
    # And the Shadow's Siege of One, "While you have hit a Boss in the last 2
    # seconds", the first passive row on this predicate.
    # AND THE SINGULARITY'S "for 2 seconds after you hit a Boss".
    "seconds_after_striking_a_boss": (("hit a boss in the last", "after you hit a boss"), "{value:g} second"),
    # And the window after a kill: Between the Dead and Killing Pace, "for 4
    # seconds after you kill", and Light Feet, "for 4 seconds after a kill".
    # AND SOUL TIDE'S "Kills within 2 seconds of each other", the Death trees'
    # slice C4a (2026-11-25): the clock reads the time since the previous kill.
    "seconds_after_kill": (("after you kill", "after a kill", "of each other"), "{value:g} second"),

    # THREE PREDICATES NO TREE USED BEFORE THE DEATH TREES OF 2026-11-24.
    #
    # The Soul Collector's Deathly Presence: "enemies within 6 metres deal 1%
    # less damage", the predicate of the enchantment "Nearby enemies deal
    # 10%-30% less damage to you".
    "opponent_within_metres": ("enemies within", "{value:g} metres"),
    # The Shadow's Slow Death, "Against a Boss, ...", and Read the Giant,
    # "against Bosses".
    # AND REAPER'S DUE'S "Each hit on a Boss", the Death trees' slice C6b3, and the Singularity's "Your hits on a Boss".
    "target_is_boss": (("against a boss", "against bosses", "hit on a boss", "hits on a boss"), None),
    # The Shadow's Slipstream: "For 3 seconds after you evade a hit". The
    # predicate reads `Outcome.bEvaded`, which is an evasion. (Its words are on
    # `seconds_after_dodge` above, beside the War line's, since the bundle 3 merge.)

    # THE SECOND POOL ASKED WHETHER IT IS FULL, AND THE FRAGMENT HAS TO KEEP IT
    # OFF THE OTHER TWELVE. Issue #1515. Thirteen nodes mention an energy shield
    # and only `Ritualist_basic_c_a2` Cold Reading says it is FULL: the rest
    # raise "Maximum Energy Shield", raise "Energy Shield Regeneration", or
    # describe what the shield absorbs. "energy shield is full" appears in that
    # one node alone, measured across all 441 nodes, so no MUST_NOT_SAY entry is
    # needed the way `health_below` needed one.
    #
    # THE VALUE FORM IS None BECAUSE "FULL" NAMES THE TOP OF THE BAR. Looking
    # for a number would find the 2 belonging to the bonus itself, which is the
    # trap the header above records.
    "energy_shield_at_maximum": ("energy shield is full", None),
}

#: Words a node must NOT say, for a condition whose required words are a
#: substring of a different condition's. Issue #1051.
#:
#: ONE ENTRY, AND IT IS THE ONLY PAIR IN THE MAP ABOVE THAT NEEDS ONE. Every
#: other required fragment is unique to its predicate: no node saying "at or
#: below" also says "health cost is above", and none saying "while you are
#: bleeding" also says "fervour is at maximum". "below" is the exception,
#: because "at or below 20% health" contains it.
#:
#: THE DIRECTION MATTERS AND ONLY ONE DIRECTION NEEDS GUARDING.
#: `health_at_or_below` already refuses a node that says only "below", because
#: "at or below" is not in it. This is the other way round.
#: A VALUE MAY BE ONE PHRASE OR SEVERAL, and several means "none of these may
#: appear". Widened for issue #1515, which added the second phrase below.
#: (node, condition, value): a threshold the node states as a step from its first rather than as a number of its own.
#: The Inevitable (the War trees' engine slice E2, 2026-11-27): "After 10 seconds in continuous combat ... for every
#: additional 10 seconds in combat", so its rows at 20, 30, 40 and 50 seconds say "10 seconds" and "every additional".
CONDITION_VALUES_COUNTED_IN_STEPS = {
    ("Bulwark_keystone_jg_t3", "in_combat_for_seconds", value): "every additional 10 seconds in combat"
    for value in (20.0, 30.0, 40.0, 50.0)
}

CONDITION_WORDS_MUST_NOT_SAY = {
    # "at or below" -- the inclusive twin, as the paragraphs above explain.
    #
    # AND "against enemies below", WHICH IS A DIFFERENT CHARACTER'S HEALTH.
    # Issue #1515. `health_below` reads the character's OWN health, and its
    # required fragment is the bare word "below". `Cornered Quarry` says
    # "against enemies below 35% health" -- which contains "below", does not
    # contain "at or below", and states 35 -- so a row carrying `health_below`
    # on that node passed both halves of this check before this entry existed.
    #
    # **That row would have read the attacking character's own health instead of
    # its target's**, granting the bonus when the player was wounded rather than
    # when the enemy was. Nothing at run time reports it: the arithmetic runs and
    # the bonus simply arrives against the wrong characters.
    #
    # THE NEW PREDICATE CREATED THIS HOLE, so guarding it belongs to the change
    # that added it rather than to whoever trips it later.
    "health_below": ("at or below", "against enemies below"),
}


def test_a_condition_matches_the_words_of_the_node_it_is_on(effects, nodes):
    """A threshold in the workbook is the threshold the node's own words state.

    THE SAME DRIFT THE VALUE CHECK ABOVE EXISTS FOR, one column across. A row
    reading `health_at_or_below 35` on a node that says "at or below 20% health"
    is a bonus that arrives at the wrong time, and nothing at run time reports
    it: the arithmetic runs and the character simply gets it earlier or later
    than the sentence promises.

    Both halves are checked: that the words the condition implies are in the
    description at all, and that the number is.
    """
    # BOTH CONDITIONS OF A ROW, since the War riders of 2026-11-25 wrote the
    # first rows with a second: Death Blow's "Two-handed weapons only" beside
    # "against enemies below 25% HP", Quickened Edge's "above 75% Fervour" beside
    # "While in Frenzy". Each is held to the node's words as the first is.
    for row, condition, condition_value in (
            (row, (row.get(column) or "").strip(), row.get(value_column) or 0)
            for row in effects
            for column, value_column in (("Condition", "ConditionValue"),
                                         ("Condition2", "ConditionValue2"))):
        if not condition:
            continue

        complement = STATED_AS_ITS_COMPLEMENT.get((row["Node"], condition))
        if complement is not None:
            other, other_words = complement
            value = float(condition_value or 0)
            assert any(each["Node"] == row["Node"] and each["Condition"].strip() == other
                       and float(each["ConditionValue"] or 0) == value for each in effects), (
                f"{row['Node']} states {condition!r} only as the other side of {other!r} at {value:g}, and carries "
                f"no row under {other!r} at that value")
            assert f"{other_words} {value:g}%" in words_of(row, nodes).lower(), (
                f"{row['Node']} states {condition!r} as the other side of {other_words!r} {value:g}%, and its "
                f"sentence does not say that: {words_of(row, nodes)}")
            continue

        assert condition in CONDITION_WORDS, (
            f"{row['Node']} names the condition {condition!r}, which this test "
            f"does not know. Known: {sorted(CONDITION_WORDS)}. Add it here and "
            "to CONDITIONS in tools/generate_datatables.py together."
        )

        expected_words, value_form = CONDITION_WORDS[condition]

        described = words_of(row, nodes)
        words = described.lower()

        # ONE FRAGMENT OR SEVERAL, AND SEVERAL MEANS "ANY OF THESE WILL DO".
        # A condition can be stated in more than one natural way -- "remaining
        # stationary for 2 seconds" and "you have not moved for 2 seconds" are
        # the same promise -- and a single fragment forces the design prose to
        # be worded around this test. Widening the entry is what the comment on
        # `stationary_for_seconds` says to do in that case; this is what makes
        # widening possible.
        #
        # IT DOES NOT WEAKEN THE CHECK. Every alternative still has to appear in
        # the sentence, so a row whose description says none of them fails
        # exactly as before. What it stops is a row failing because the designer
        # chose the other true wording.
        allowed = ((expected_words,) if isinstance(expected_words, str)
                   else tuple(expected_words))
        assert any(fragment in words for fragment in allowed), (
            f"{row['Node']} carries the condition {condition!r} and its "
            f"description says none of {list(allowed)!r}:\n"
            f"    {described}"
        )

        # AND THE WORDS OF THE PREDICATE NEXT DOOR, WHERE ONE CONTAINS THE
        # OTHER. Issue #1051. See CONDITION_WORDS_MUST_NOT_SAY above.
        # ONE PHRASE OR SEVERAL, AND SEVERAL MEANS "NONE OF THESE". Issue #1515.
        # The same one-or-many shape `expected_words` above already takes, and
        # for the same reason: one predicate can be confusable with more than one
        # other. `health_below` is confusable with its inclusive twin AND with
        # the predicate that reads a TARGET's health.
        refused = CONDITION_WORDS_MUST_NOT_SAY.get(condition)
        if refused is not None:
            forbidden = ((refused,) if isinstance(refused, str)
                         else tuple(refused))
            for phrase in forbidden:
                assert phrase not in words, (
                    f"{row['Node']} carries the condition {condition!r}, which "
                    f"means STRICTLY {expected_words}, and its description says "
                    f"{phrase!r}:\n"
                    f"    {described}\n"
                    f"Those are different rules. Either the row should carry a "
                    f"different predicate or the node was reworded."
                )

        value = float(condition_value)

        if value_form is None:
            # THE CONDITION COMPARES NOTHING, SO THE VALUE MUST BE NOTHING.
            # Issue #962. `tools/generate_datatables.py` refuses to write one on
            # a row carrying such a condition, and the engine ignores the column
            # for that predicate, so a number here would be a number that does
            # nothing while looking as though it did.
            assert value == 0.0, (
                f"{row['Node']} carries the condition {condition!r} with a "
                f"value of {value:g}. That condition compares nothing, so the "
                "value is ignored. It has to be empty in the workbook."
            )
            continue

        if isinstance(value_form, dict):
            # A COUNT WRITTEN IN WORDS RATHER THAN DIGITS. Issue #1597.
            # "While an enemy is within 4 metres" is a value of 1 and
            # says no "1"; "three or more enemies" is a value of 3 and
            # says no "3". So the words are listed against the value
            # rather than formatted from it.
            #
            # AN UNLISTED VALUE IS REFUSED RATHER THAN SKIPPED. A row
            # authored with a count nobody has written words for would
            # otherwise pass unchecked, which is the one thing this file
            # exists to stop.
            printed = value_form.get(value)
            if isinstance(printed, tuple):
                # SEVERAL WRITINGS OF ONE COUNT, ANY OF WHICH WILL DO.
                printed = next((one for one in printed if one.lower() in words),
                               printed[0])
            assert printed is not None, (
                f"{row['Node']} carries {condition!r} with a value of "
                f"{value:g}, and this test has no words listed for that "
                f"count. Known: {sorted(value_form)}. The trees write "
                "small counts as words, so add the wording here beside "
                "the others."
            )
        else:
            printed = value_form.format(value=value)
        stepped = CONDITION_VALUES_COUNTED_IN_STEPS.get((row["Node"], condition, value))
        if stepped is not None:
            assert stepped in words, (row["Node"], condition, value, stepped)
            continue

        assert printed.lower() in words, (
            f"{row['Node']} carries {condition!r} with a value written "
            f"{printed!r}, and the node says:\n"
            f"    {nodes[row['Node']]['Description']}\n"
            "The two have to agree. Either the workbook is stale or the tree "
            "file changed."
        )


def test_a_condition_is_actually_used(effects):
    """The two condition columns are exercised rather than merely present.

    Without a row that uses one, the columns, the generator's refusal of an
    unknown condition, and the code that turns a condition into a modifier would
    all be untested, and the first node that needed one would find out whether it
    worked the hard way. The same argument as the required tag check below.
    """
    conditioned = [row for row in effects if row["Condition"].strip()]
    assert conditioned, (
        "No passive effect carries a condition, so nothing exercises the "
        "Condition columns or the code that reads them. If the last one was "
        "deliberately removed, delete these tests with it rather than leaving "
        "the columns untested."
    )


#: The states a bonus's SIZE may grow with: the words the node must contain, and
#: how the step is written in that sentence. Issue #968.
#:
#: A SEPARATE MAP FROM `CONDITION_WORDS`, because the two answer different
#: questions and a row may carry both. `tools/generate_datatables.py` holds the
#: same set of names in `SCALES` and refuses one it does not know.
#: A STEP FORM OF `None` MEANS THE SENTENCE NAMES NO STEP, so the step can only
#: be 1 and that is what is asserted instead. Issue #980. Reciprocity says "for
#: each point of Fervour you currently hold": one point is the step, and there is
#: no number in the sentence to match it against. Looking for "1" in that
#: description would find the "1%" of its own value and pass for the wrong
#: reason, which is worse than not checking.
#: THE WORDS ARE A TUPLE AND ALL OF THEM MUST APPEAR, since issue #994 added a
#: second scale about health. "For every 5% of your maximum health that is
#: MISSING" and "for every 5% of your maximum health you currently OWE" are two
#: different states of one character -- a character that deferred a cost owes
#: health it is still standing on -- and they share every word but the last. A
#: single phrase of "for every" would let either row sit on either node and pass,
#: which is the drift this whole file exists to catch.
#:
#: A THIRD ELEMENT NAMES THE WORDING USED WHEN THE STEP IS ONE, and it exists
#: because one scale now has two nodes that write their step differently.
#: Issue #1029. Reciprocity says "for each point of Fervour you currently hold",
#: which is a step of 1 stated in words, and The Final Vow's second option says
#: "for every 100 Fervour you hold", which states it in digits. Before this, that
#: scale's step form was `None` -- "the sentence names no step, so the step must
#: be 1" -- and the second node could not be authored at all without dropping the
#: check to nothing.
#:
#: `None` FOR THE THIRD ELEMENT MEANS THERE IS NO SUCH WORDING, so a step form of
#: `None` still means the step can only be 1. That is every stack scale and the
#: debuff count, whose sentences say "each stack" and "each unique debuff" and
#: name no number anywhere.
SCALE_WORDS = {
    "health_missing": (("for every", "missing"), "{value:g}%", None),
    # "FERVOUR HELD" AS WELL, since the Death trees of 2026-11-24, whose vow
    # options say "for every 10 Fervour held". A tuple inside a word set means
    # any of its phrases will do.
    # AND Endless Spite's "for every 10 Fervour currently held" (slice D,
    # 2026-11-24), a second word set beside the first.
    # AND "per 10 Fervour", first for Mechanical Familiar (the Saboteur's rows,
    # 2026-11-25), whose rows are gone since the owner's edit of 2026-12-21.
    "class_resource_held": ([(("fervour you", "fervour held"),), ("fervour currently held",), ("per 10 fervour",)],
                            "{value:g} fervour", "each point of fervour"),
    "health_owed": (("for every", "owe"), "{value:g}%", None),
    # War of Attrition's "for every 5 seconds in continuous combat" (the War trees' data rows, 2026-11-27).
    "seconds_in_combat": (("for every", "seconds in continuous combat"), "{value:g} seconds", None),
    # ENGINE SLICE E1'S SCALES (2026-11-27), six until the owner's Berserker tree edit of 2026-12-21 took the last row
    # from Thick Skin's and Iron Will's: Executioner's "for every 1% of HP the target is missing",
    # Dancing Blades' "each unique enemy you have hit in the last 3 seconds", Outnumbered's "each unique enemy that
    # has hit you in the last 10 seconds" and Open Wounds' "each bleeding enemy within 4 metres" (R10).
    # AND DEATH STRIKE'S "+2% per point of the target's missing HP percentage" (engine slice E2, 2026-11-27).
    "target_health_missing": ([("for every", "the target is missing"), ("of the target's missing hp",)], "{value:g}%",
                              None),
    "enemies_struck_recently": (("each unique enemy you have hit",), None, "each unique enemy"),
    "enemies_that_struck_you_recently": (("each unique enemy that has hit you",), None, "each unique enemy"),
    "bleeding_enemies_in_reach": (("each bleeding enemy within",), None, "each bleeding enemy"),
    # ENGINE SLICE E3 (2026-11-27): Colossus's "for every 1,000 Maximum HP you have from other sources" (R3).
    "max_health_from_other_sources": (("for every", "maximum hp you have from other sources"), "{value:,g}", None),
    # AND GRINDING ADVANCE'S "for every 10 seconds in continuous combat", held and falling slowly.
    "combat_seconds_held": (("for every", "seconds in continuous combat"), "{value:g} seconds", None),

    # A READING OF A STAT RATHER THAN OF A STATE. Issue #1045. Glutton reads
    # "for every 1% of life leech you have", and naming the stat is what stops
    # this row sitting on a node about health: "for every" alone is shared with
    # both health scales above.
    #
    # A STEP FORM IN PERCENT, because the sentence writes one -- "1% of life
    # leech" -- unlike the stack counts below, which name no step at all.
    #
    # VITAL STRIKES' "reduced by your current life leech percentage" read it too until the owner's Berserker tree edit
    # of 2026-12-21 gave that option another rule.
    "life_leech": (("for every", "life leech"), "{value:g}%", None),

    # THREE STACK COUNTS, EACH NAMING ITS OWN STACK. Issues #1002, #1003 and
    # #1004. The words include the stack's name wherever the node gives it one,
    # which is what stops a row counting somebody else's stacks: the three are
    # granted by different events and last 3, 5 and 8 seconds, and nothing at run
    # time would report a row that named the wrong one.
    #
    # SANGUINE MOMENTUM'S SENTENCE NAMES NO STACK, so its words are the phrase
    # that describes when one is granted instead.
    #
    # A STEP FORM OF `None` FOR ALL THREE, because all three say "each stack" and
    # name no step. The step can only be 1 and that is what is asserted.
    "momentum_stacks": (("within 3 seconds of the last", "each stack"),
                        None, None),
    "bloodlust_stacks": (("stack of bloodlust", "each stack"), None, None),
    "carnage_stacks": (("stack of carnage", "each stack"), None, None),

    # A COUNT OF WHAT IS BEING DONE TO THE CHARACTER. Issue #962. Every node
    # reading it says "debuff" and says "on you", and requiring both is what
    # stops a row sitting on the wrong node: no other scale in this map is about
    # debuffs at all, so those two fragments already pick this one out.
    #
    # TWO FRAGMENTS RATHER THAN THE ONE PHRASE "debuff on you", since issue
    # #1039. It was that single phrase until The Final Vow's third option was
    # authored, and that option says "DebuffS on you deal no damage at all" --
    # plural, because its subject is every debuff at once rather than each one
    # in turn. The singular phrase is not a substring of the plural, so the
    # check refused a perfectly correct row. Splitting it accepts both forms and
    # gives up nothing: a sentence containing "debuff" and "on you" separately
    # but not about debuffs on the character is not a sentence anyone would
    # write.
    #
    # A STEP FORM OF `None`, because none of the sentences names a step. "For
    # each", "every" and "each one" all count single debuffs, so the step can
    # only be 1, and that is asserted instead. Looking for a "1" in "+1%
    # increased damage" would find the bonus's own number and pass for the wrong
    # reason.
    "debuffs_carried": (("debuff", "on you"), None, None),

    # A COUNT OF WHAT THE CHARACTER COMMANDS. Issue #1518. The Ritualist's
    # generator reads it: "1 per second for each minion you have".
    #
    # BOTH FRAGMENTS NAME THE MINIONS RATHER THAN THE COUNTING, because "for
    # each" alone is shared with several scales above. No other scale in this
    # map is about minions, so the word itself already picks this one out, and
    # "you have" holds the row to the character's own army.
    #
    # A STEP FORM OF `None`, for the reason the debuff and stack counts give:
    # the sentence says "each minion" and names no step, so the step can only be
    # 1 and that is asserted instead. Looking for a "1" would find the rate's own
    # number -- "1 per second" -- and pass for the wrong reason.
    #
    # AND A STEP OF MORE THAN ONE SINCE THE DEATH TREES' SLICE C1 (2026-11-25):
    # "for every 5 minions you have" and "while you have 10 or more minions",
    # the second a step of 10 capped at one step. A step of 1 is still written
    # "each minion", and "alive" is said beside "you have".
    # MOTLEY HOST'S "for each kind of minion you have beyond the first" (the
    # Death line's finishing slice B, 2026-11-26): "each", so a step of 1.
    "minion_kinds_beyond_the_first": (("for each kind of minion you have beyond the first",), None, None),
    # AND OLD BONES' "for every full 30 seconds it has stood, up to 4 times", the
    # first passive row on `minion_seconds_active` (the same slice). AND SLICE C'S
    # SWOLLEN, "for each full second it has stood": the bundle (2026-11-26) gave
    # both slices' entries one key, since a later duplicate replaced the earlier
    # and failed Old Bones. A step of 30 is stated in digits, a step of 1 in words.
    # AND SYMBIOSIS' "for each second a gadget has been continuously active" (the War trees' data rows, 2026-11-27), a
    # second word set with its own step of one in words (`STEP_OF_ONE_ON_ONE_NODE`).
    # AND PERSISTENT SYSTEMS' "Gadgets that survive for 20 seconds gain a permanent +10% damage stack" (the War trees'
    # window 2, 2026-11-28), a third word set: one step of 20 seconds capped at one, its step in
    # `STEP_STATED_ON_ONE_NODE`.
    "minion_seconds_active": ([(("seconds it has stood", "second it has stood"),), ("continuously active",),
                               ("gadgets that survive for",)],
                              "every full {value:g} seconds", "for each full second"),
    "minions_held": (("minion", ("you have", "alive")),
                     ("for every {value:g} minions", "{value:g} or more minions"),
                     "each minion"),
    # THE SAME COUNT WITHOUT THE CHARACTER'S TRAPS AND GADGETS, the Ritualist's eight nodes and options since the owner's
    # Saboteur tree edit of 2026-12-21 (the answer to its question 7). Every one of them counts single minions.
    "minions_held_besides_devices": (("each minion you have, not counting traps and gadgets",), None, None),

    # A ROW'S OWN STACKS AND ITS HITS IN A ROW ON ONE ENEMY, the two counts a
    # passive row's event grants since the passive row port (2026-11-24), first
    # written by the Death trees' slice C1 (2026-11-25): Kill Chain's "for each
    # kill in your current chain" and Wearing Cut's "for each hit in a row".
    # Each says "for each", so the step is 1.
    # AND "after you spend" SINCE THE DEATH TREES' SLICE C3a (2026-11-25): Spent
    # Breath's own stack, granted by `fervour_spent` with a cap of one, is a
    # window renewed by each spend and counts nothing.
    # AND "your minions gain" SINCE SLICE C6d2: Avenging Dead's own stack, granted
    # by `hit_taken` with a cap of one, is a window renewed by each hit that took
    # enough, and counts nothing, as Spent Breath's does.
    # AND BORROWED TIME'S "for every 2 kills in your current chain" (the Soul Collector keystone rework, issue #2951).
    "own_stacks": ([(("for each", "after you spend", "your minions gain"),), ("for", "second"),
                    ("for every", "kills in your current chain"), ("while your current chain of kills has",),
                    ("each stack gives",),
                    # AND SANGUINE'S "Each time you leech HP ... stacking up to 5 times" (engine slice E1, 2026-11-27).
                    ("each time you leech", "stacking up to"),
                    # AND ENGINE SLICE E2'S (2026-11-27): Consecutive Blocks' "per successive block" and Weaving's
                    # "stacking up to 6 times".
                    ("per successive block",), ("stacking up to",)], None, None),

    # THE ENEMIES IN THE CHARACTER'S SIPHON, the Death trees' slice C2
    # (2026-11-25): Sapping Cold, Stolen Strength, Life Siphon and Living Harvest
    # each say "each enemy in your Siphon", and count single enemies, so the
    # step is 1. Their caps ("up to 10 enemies") are the rows' Scale Max Steps.
    "enemies_in_siphon": (("each enemy in your siphon",), None, None),
    # THE MEALS IN THE MAW'S BELLY (2026-12-22), and those its Ultimate digested: "10% more damage for each of them".
    "meals_held": (("each meal in your belly",), None, None),
    "meals_digested_by_ultimate": (("each of them",), None, None),
    # THE FERVOUR THRESHOLDS REACHED, the Death trees' slice C3d (2026-11-25):
    # Steady Count's "for each Fervour threshold you are at or above".
    "fervour_thresholds_reached": (("each fervour threshold",), None, None),
    # AND MOMENTUM'S "Each consecutive melee hit on the same target" (the War trees' engine slice E2, 2026-11-27).
    "consecutive_hits": ([(("hit in a row", "hits in a row"),), ("consecutive melee hit",)], None, None),
    # FESTERING, the Death trees' slice C6b4 (2026-11-25): "for each second the
    # enemy has stayed poisoned by you without a break, up to 10 seconds".
    "seconds_poisoned_by_you": (("for each second the enemy has stayed poisoned by you",), None, None),
    # OVERFLOW, the Death trees' slice C6c (2026-11-25): "Each Fervour above it
    # gives 1% increased Attack Speed for 5 seconds, up to 30%".
    # AND OVERKILL'S "When Fervour is generated while already at maximum, gain a stack of Overkill" (the War trees'
    # data rows, 2026-11-27), a second word set.
    # AND GLASS CANNON'S "Each point of Fervour above your normal maximum" (the War trees' engine slice E2, 2026-11-27).
    "fervour_overflow_stacks": ([("each fervour above it",), ("already at maximum", "stack of overkill"),
                                 ("fervour above your normal maximum",)], None, None),

    # A COUNT OF THE ENEMIES STANDING NEAR THE CHARACTER. Issue #1597. Two
    # nodes read it: "You deal 2% more damage for each enemy within 4 metres
    # of you", and the Wade In capstone option, "Each enemy within 4 metres of
    # you grants 3% increased Armor and 3% increased Attack Damage".
    #
    # BOTH FRAGMENTS ARE NEEDED AND NEITHER IS THE RADIUS. "each" alone is
    # shared with several scales above, and "enemy within" is what makes this
    # one. The number of metres is deliberately not here, for the reason the
    # condition entry gives: the data already uses 3, 4 and 8.
    #
    # A STEP FORM OF `None`, as the debuff and minion counts use. Both
    # sentences say "each enemy" and name no step, so the step can only be 1,
    # and that is asserted instead. Looking for a "1" would find the bonus's
    # own number in "2% more damage" territory and pass for the wrong reason.
    # AND THINNING THE HERD'S "for every 2 enemies within 8 metres" (issue #2951), a step of 2 stated in words.
    "enemies_in_reach": ([("each", "enemy within"), ("for every", "enemies within")], "{value:g} enemies within",
                         # A STEP OF 1 IS "each enemy within" or "every enemy within": a single enemy, unnumbered.
                         "enemy within"),

    # THE SAME COUNT RESTRICTED TO CRIPPLED ENEMIES. Issue #1515. Grinding Halt
    # reads "Each Crippled enemy within 4 metres of you grants you 1 Fervour per
    # second".
    #
    # "CRIPPLED ENEMY WITHIN" AND NOT "ENEMY WITHIN", and the difference is the
    # whole point of this entry. "enemy within" appears in both nodes' sentences,
    # so a crippled-enemy row sitting on the starting node -- whose sentence says
    # "every enemy within 4 metres" -- would pass a check for that phrase alone.
    # Requiring the adjective is what refuses it.
    #
    # THE ENTRY ABOVE CANNOT TELL THE TWO APART IN THE OTHER DIRECTION: an
    # `enemies_in_reach` row on Grinding Halt would find "each" and "enemy
    # within" and pass. That is a limit of the entry above rather than of this
    # one, and fixing it would change a check other nodes rely on, so it is
    # recorded here rather than done here.
    #
    # A STEP FORM OF `None`, for the reason the entry above gives: the sentence
    # says "each" and names no step.
    "crippled_enemies_in_reach": (("each", "crippled enemy within"), None, None),

    # PER REMAINS OF THE CHARACTER'S OWN WITHIN A REACH: Mantle of Bone, the Death finish's slice D (2026-11-26),
    # "for each creature's remains within 6 metres of you, up to 10". A step form of `None`, as above.
    "remains_in_reach": (("each", "remains within"), None, None),

    # PER ENEMY ONE ATTACK STRUCK BEYOND THE FIRST. Issue #1515. Cleaving Arc
    # reads "+1% increased Attack Damage per point for each enemy your attack
    # hits beyond the first".
    #
    # "BEYOND THE FIRST" IS REQUIRED, not only "each enemy", because it is the
    # arithmetic: without it the row could sit on a sentence counting every
    # enemy hit and grant one step too many. A step form of `None`, because
    # the sentence says "each" and names no step.
    "enemies_hit_beyond_the_first": (("each enemy", "beyond the first"), None, None),

    # A READING OF THE CHARACTER'S DAMAGE REDUCTION. Issue #1515. Weight Against
    # Them reads "+1% increased Attack Damage for every 2% of Damage Reduction
    # you have". The step is written as a percentage, the shape `life_leech`
    # uses, and "damage reduction" is the only scale here about it.
    "damage_reduction": (("for every", "damage reduction"), "{value:g}%", None),

    # AND OF ITS MAXIMUM MANA. Issue #1515. Drawn Deep reads "for every full 200
    # maximum mana you have". The step form carries the words after the
    # number, because a bare "200" is a digit a sentence could hold for
    # another reason; "full" is required because it is what makes the steps
    # whole.
    # WIDENED FROM "for every full" ON 2026-09-18. Two nodes now scale by this
    # pool and they word it differently: Drawn Deep says "for every full 200
    # maximum mana you have" and Vessel says "for every 20 maximum mana you
    # have". Every fragment here must appear, so the narrower phrase would have
    # failed a correct row. "for every" and the pool's name still hold the check
    # together, and the step form below still requires the number beside the
    # pool, so nothing is given up but the word "full".
    "max_mana": (("for every", "maximum mana"), "{value:g} maximum mana", None),

    # THE MAXIMUM ITSELF, WHICH IS NOT ANY OF THE THREE HEALTH SCALES ABOVE.
    # Issue #1515. Weight Bearing reads "1 Armor for every 10 maximum health you
    # have": the others read how FULL the bar is, and this reads how BIG it is,
    # so naming the pool is what keeps this row off a node about missing health.
    #
    # AND THE WAR RULINGS' WORDING, accepted by the owner on 2026-11-24 (R1, R2,
    # R22 to R25): "for every 1,000 Maximum HP" and "Each 1,000 Maximum HP", with
    # a thousands comma. A LIST of word sets, any one of which must be wholly
    # present, and a tuple of step forms, any one of which must appear.
    # AND A SHARE, "0.25% of your maximum health" (Warm Core), checked with the value in `SCALES_STATED_AS_A_SHARE`.
    "max_health": ([("for every", "maximum health"), ("for every", "maximum hp"),
                    ("each", "maximum hp"), ("% of your maximum health",)],
                   ("{value:g} maximum health", "{value:,g} maximum hp"), None),
    # THE SCALES SLICE D PUT ON A PASSIVE ROW FOR THE FIRST TIME, 2026-11-24.
    # Iron Constitution's "Gain HP equal to 10% of your Armor value" (1 for every
    # 10 armour); and Mobile Armory's "for each active gadget".
    # AND WRATH INCARNATE'S "increased by 1% for every 100 Armor you have" (R18, written 2026-11-25).
    # AND FLESH FORTRESS'S "for every 50 Armor you would have had" (R16, the War trees' engine slice E3, 2026-11-27).
    "armor": ([("of your armor",), ("armor you have",), ("armor you would have had",)],
              ("{value:g}%", "every {value:g} armor"), None),
    # AND EFFICIENT DESIGN'S "for each other gadget you have active" (the War trees' window 2, 2026-11-28, as the
    # coordinator reworded it that day), a second word set: the reserve is read as a gadget is placed, so the gadgets
    # then active are the others. AND COMBAT ENGINEER'S "for each gadget you have active" (the owner's Saboteur tree edit,
    # 2026-12-21).
    "gadgets_active": ([("active gadget",), ("other gadget you have active",), ("each gadget you have active",)], None,
                       "each active gadget"),
    # AND SNAP BACK'S "while you have at least one active trap" (2026-11-25), the
    # trap count capped at one step, which is exactly "at least one"; and SUPPORT
    # NETWORK'S "for each active trap on the battlefield" the same day. AND VOLATILE
    # CASING'S "for each trap you have active" (the owner's Saboteur tree edit, 2026-12-21).
    "traps_active": ([("at least one active trap",), ("each active trap",), ("each trap you have active",)], None, None),
    # A ROW'S OWN STACK, ON A PASSIVE ROW FOR THE FIRST TIME (the Saboteur's
    # device conditions, 2026-11-25): Sprung's "for 3 seconds after one of your
    # traps is triggered" and Emergency Protocol's "for 5 seconds when a gadget is
    # destroyed". One stack at a time, so the step is one.
    # `test_an_own_stack_states_its_event_and_its_seconds` holds the event and
    # the seconds to the sentence. (Its words are on `own_stacks` above, a second
    # word set beside the Death line's, since the bundle 3 merge.)

    # THE SCALES THE DEMONIC TREE REWORK OF 2026-11-24 PUT ON A PASSIVE ROW FOR
    # THE FIRST TIME. Beacon of Despair counts the debuffs on the enemy struck
    # ("for each debuff they carry"), Distance the metres to it ("for every 2
    # metres between you and the enemy"), and Relentless the character's own
    # increased movement speed, a scale the rework added ("for every 2% increased
    # Movement Speed you have").
    "target_debuffs": (("for each debuff", ("they carry", "it carries")), None, None),
    # THE SINGULARITY'S PACKED TIGHT AND BONE ON BONE, 2026-12-22.
    "target_neighbours": (("for each other enemy within 2 metres of the enemy you hit",), None, None),
    # THE AVATAR OF MADNESS' TWO, 2026-12-22.
    "mad_enemies_near": (("for each mad enemy within 10 metres of you, up to 4",), None, None),
    "target_madness_stacks": (("against a boss for each stack it has",), None, None),
    # ITS HEAVY CENTRE, 2026-12-22. The step of 1 is a percent of the way in from the edge, which the sentence does not count.
    "percent_nearer_the_centre_of_area": (("the nearer an enemy is to their centre", "falling evenly"), None, None),
    "metres_to_target": (("for every", "metres between you and"), "{value:g} metres",
                         None),
    "increased_movement_speed": (("for every", "increased movement speed"),
                                 "{value:g}%", None),

    # THE CLASS RESOURCE'S MAXIMUM AND THE BLOCK CHANCE ATTRIBUTE, the War vow
    # options' second slice (2026-11-25). Titan reads "for every 2 points of
    # maximum Fervour you have" and Unbridled "Every 20 points of maximum Fervour
    # you have": "maximum fervour" keeps the row off a node about the Fervour
    # held, and the step form carries the number beside "points of maximum
    # fervour". Bastion reads "for every 1% Block Chance you have".
    "max_class_resource": (("maximum fervour", "you have"), "{value:g} points of maximum fervour", None),
    # AND INDOMITABLE'S "+2% of your total Block Chance" (the War trees' data rows, 2026-11-27), a second word set; its
    # step of one is `STEP_OF_ONE_ON_ONE_NODE`'s.
    "block_chance": ([("for every", "block chance you have"), ("of your total block chance",)],
                     "{value:g}% block chance", None),

    # THE CHARACTER'S CURRENT HEALTH, the War vow options' third slice, second
    # half (V3b, 2026-11-25): Colossus Eternal's "bonus damage equal to 2% of your
    # current HP", 2 for every 100 points. The sentence states a SHARE, not a
    # step, so the step is checked with the value in `SCALES_STATED_AS_A_SHARE`.
    "current_health": (("of your current hp",), "{value:g}", None),

    # THE FINISHING OF THE DEATH CATACLYSM, SLICE C (2026-11-26): a detonation's
    # damage by the minion going off. Close Packed's "for each other minion of
    # yours within 3 metres of it" (the reach is the row's Reach Metres) and
    # Swollen's "for each full second it has stood", whose entry is slice B's
    # `minion_seconds_active` above. Each says "for each", so the step is 1; each
    # cap is the row's Scale Max Steps ("up to 5").
    "minions_near_the_minion": (("for each other minion of yours within",), None, None),

    # THE RAVAGER'S CAPSTONE OPTIONS OF 2026-12-22. Headlong's "for every 2 metres you have moved on foot since your last
    # one"; and Rendering Blows' "you have that Armor yourself", all of it, so the step is one.
    "metres_moved_since_melee_attack": (("you have moved on foot since your last one",), "for every {value:g} metres",
                                        None),
    "armour_taken_from_enemies": (("you have that armor yourself",), None, None),

    # THE SABOTEUR'S SCALES OF THE WAR TREES' WINDOW 2 (2026-11-28), each the clause of its node that counts it. Steady
    # Power's "for each point of Fervour above 50% of your maximum"; Hot Deploy's "for every 10 Fervour spent in the last
    # 5 seconds"; Callous Setup's "for every 10% of your evasion chance" and Calculated Risk's "for every 1% of evasion
    # chance you would have had", the evasion before its own removal; Hair Wire Expertise's "for each unique trap type
    # you have active"; Siege Mode's "for each second you have stood still"; Overcharge's "per Fervour consumed" and
    # Overclock's "for each Fervour drained"; and Precision Placement's "for every 4 traps your maximum Fervour could
    # hold". A step of one with no number in the words is `None`, so the step is held to 1.
    "class_resource_above_half": (("fervour above 50% of your maximum",), None, None),
    "class_resource_spent_recently": (("fervour spent in the last",), "for every {value:g} fervour", None),
    "evasion": (("of your evasion chance",), "for every {value:g}% of your evasion", None),
    "evasion_before_removal": (("you would have had",), "for every {value:g}% of evasion", None),
    # AND FOR THE HORDE'S "half the maximum Energy Shield you would otherwise have" (the owner's Ritualist tree edit of
    # 2026-12-20), a step of one, the half being the row's value.
    "energy_shield_before_removal": (("energy shield you would otherwise have",), None, None),
    "trap_kinds_active": (("unique trap type",), None, None),
    "player_seconds_stationary": (("second you have stood still",), None, None),
    # SINCE THE SABOTEUR REWORK'S SLICE (b), 2026-12-03, Overcharge's "per Fervour reserved" and Overclock's "for each
    # Fervour reserved", where each consumed or drained; and Hot Deploy's "for every 10 Fervour your gadgets reserve" on
    # its own scale, `gadget_reserved_fervour`. `class_resource_spent_recently` has no row since then and is kept.
    "gadget_empowered_fervour": (("per fervour reserved",), None, None),
    "gadget_overclock_fervour": (("for each fervour reserved",), None, None),
    "gadget_reserved_fervour": (("fervour your gadgets reserve",), "for every {value:g} fervour", None),
    "traps_maximum_fervour_could_hold": (("your maximum fervour could hold",), "for every {value:g} traps", None),
}


#: Scales whose sentence states the value and the step together as one share of
#: a pool, "2% of your current HP", rather than "for every N": the row's value
#: per step of 100 must be that share, printed before these words. The War vow
#: options' third slice, second half (V3b, 2026-11-25).
SCALES_STATED_AS_A_SHARE = {
    "current_health": "of your current hp",
    # ONE NODE'S, by (node, scale): Warm Core's "You regenerate 0.25% of your maximum health each second" (2026-12-21), where
    # the other rows on this scale say "for every 1,000 Maximum HP".
    ("Singularity_basic_d_a2", "max_health"): "of your maximum health",
    # AND BONE KNIT'S, the same words (the owner's Necromancer tree edit, the same day).
    ("Necromancer_basic_gr_b2", "max_health"): "of your maximum health",
    # AND QUIET CORNER'S (the Avatar of Madness, 2026-12-22).
    ("AvatarofMadness_basic_d_a2", "max_health"): "of your maximum health",
}


#: A step of one one node states in words while the rest of its scale states the
#: step in digits, keyed by node and scale. Vital Strikes (the Berserker's First
#: Oath, slice D, 2026-11-24) reads "reduced by your current life leech
#: percentage", one for every 1% of leech; Glutton and Crimson Pact write the
#: same step as "for every 1% of life leech", so giving the whole scale a
#: step-of-one phrase would fail them.
#: A step above one stated by one node's own words, on a scale whose other rows name no step, by (node, scale). The
#: Soul Collector keystone rework (issue #2951): Borrowed Time's "for every 2 kills in your current chain" is a step of
#: 2, and Reaper's Rhythm's "has 5 or more kills" a step of 5 capped at one step.
STEP_STATED_ON_ONE_NODE = {
    ("SoulCollector_basic_b_c1", "own_stacks"): "for every {value:g} kills",
    ("SoulCollector_keystone_b_kC", "own_stacks"): "{value:g} or more kills",
    # Persistent Systems' "Gadgets that survive for 20 seconds gain a permanent +10% damage stack" (the War trees'
    # window 2, 2026-11-28): a step of 20 seconds capped at one step.
    ("Saboteur_basic_gadget_sus_002", "minion_seconds_active"): "survive for {value:g} seconds",
    # THE OWNER'S BERSERKER TREE EDIT (2026-12-21): Vital Strikes' "increased by 1% for every 2 maximum Fervour you
    # have" and Unstoppable's "one for every 25 maximum Fervour you have", where other nodes say "points of maximum
    # Fervour".
    ("Berserker_capstone_25", "max_class_resource"): "for every {value:g} maximum fervour",
    ("Berserker_capstone_50", "max_class_resource"): "for every {value:g} maximum fervour",
}


STEP_OF_ONE_ON_ONE_NODE = {
    # Heavy Urn's "for each Fervour you hold above 50" (the Soul Collector keystone rework, issue #2951): a step of 1
    # counted past an offset of 50.
    ("SoulCollector_keystone_a_kB", "class_resource_held"): "for each fervour you hold above",
    # Indomitable's "+2% of your total Block Chance is added as flat damage reduction" (the War trees' data rows,
    # 2026-11-27): 0.02 for each 1% of block chance, a step of 1.
    ("Bulwark_basic_ic_final_001", "block_chance"): "of your total block chance",
    ("Saboteur_basic_gadget_sus_004", "minion_seconds_active"): "for each second a gadget",
    # Death Strike's "+2% per point of the target's missing HP percentage" (the War trees' engine slice E2, 2026-11-27):
    # a step of 1% of the target's health.
    ("Berserker_dw_013", "target_health_missing"): "of the target's missing hp percentage",
}


#: Rows whose condition the node states only as the other side of a condition
#: the node also carries, by (node, condition): the complement it is the other
#: side of, and the words the sentence says that one in. Durable Modifications
#: (the Saboteur's rows, 2026-11-25): "doubled while above 50% maximum Fervour",
#: whose otherwise is the 3% a point at or below 50%, the ruling on question 4.
#: EXCUSED ONLY WHILE the node carries a row under the complement with the same
#: value and the sentence says the complement's words with that value.
STATED_AS_ITS_COMPLEMENT = {
    ("Saboteur_basic_trunk_014", "class_resource_at_or_below"): ("class_resource_above", "while above"),
}


#: The words that say which event grants a passive row its own stack, by the
#: row's Action Event. The Saboteur's device conditions, 2026-11-25.
OWN_STACK_EVENT_WORDS = {
    "trap_triggered": ("traps is triggered",),
    "gadget_destroyed": ("gadget is destroyed",),
    # Razor Instincts' "after placing a trap or gadget", one event for either.
    "device_placed": ("placing a trap or gadget",),
    # AND TRAPSMITH'S "after you place a trap" (the owner's Saboteur tree edit, 2026-12-21).
    "trap_placed": ("after you place a trap",),
    # AND THE DEATH LINE'S THREE, since the bundle 3 merge (2026-11-25): Kill Chain's kills, Burnt Offering's "after you
    # spend 10 or more Fervour at once", and Avenging Dead's "When a hit takes more than 5% of your maximum health".
    "kill": ("kills within",),
    "fervour_spent": ("after you spend",),
    "hit_taken": ("when a hit takes",),
    # AND BURSTING RANKS' "for each detonation of yours in the last 2 seconds" (the finishing of the Death Cataclysm,
    # slice C, 2026-11-26), on `minion_detonated`.
    "minion_detonated": ("for each detonation of yours",),
    # AND GATHERED SOULS' "Each enemy that dies within 6 metres of you" (the Soul Collector keystone rework, issue #2951).
    "nearby_death": ("dies within",),
    # AND THE MAW'S SECOND HELPING (2026-12-22): "Each enemy you eat raises your eating limit".
    "enemy_eaten": ("each enemy you eat",),
    # AND THE WAR TREES' DATA ROWS (2026-11-27, `tools/reapply_war_trees_data_rows_workbook.py`): Flurry of Blows'
    # "each melee attack you have landed", Blur's "Each melee hit", and Martyrdom's "a hit that reduces you below 50% HP".
    "melee_attack_use": ("melee attack",),
    "hit_dealt": ("melee hit",),
    "health_falls_below": ("reduces you below",),
    # AND ENGINE SLICE E1'S (2026-11-27): War Cry's and Rapid Fire's "attacking at maximum Fervour", Sanguine's "Each
    # time you leech HP" and Unyielding Guard's "Every block".
    "attack_at_full_fervour": ("at maximum fervour",),
    "life_leeched": ("each time you leech",),
    "block": ("every block",),
    # AND ENGINE SLICE E2'S (2026-11-27): Killing Rhythm's "each consecutive critical strike" and Weaving's "a different
    # melee skill from the one you used last" (R12).
    "critical_strike": ("consecutive critical strike",),
    "different_melee_skill_used": ("different melee skill",),
}

#: A kill stack's event in other words than "kills within", by node: the Soul Collector keystone rework (issue #2951).
#: Trophy of the Strong is granted by one kill, and the three chain nodes by the kills of the chain Kill Chain defines,
#: "Kills within 2 seconds of each other form a chain".
OWN_STACK_EVENT_IN_OTHER_WORDS = {
    "SoulCollector_keystone_b_kB": ("killing an elite",),
    "SoulCollector_keystone_b_kC": ("chain of kills",),
    "SoulCollector_basic_b_c0": ("chain of kills",),
    "SoulCollector_basic_b_c1": ("kills in your current chain",),
    # The War trees' data rows (2026-11-27): Bloodlust's "Killing an enemy" and Thick Hide's "Each hit you survive".
    "Berserker_dw_016": ("killing an enemy",),
    "Bulwark_basic_tw_stem_002": ("each hit you survive",),
    # Engine slice E2 (2026-11-27): Feeding Frenzy's "each melee attack you have landed" (on `hit_dealt`) and
    # Consecutive Blocks' "per successive block".
    "Berserker_dw_008": ("melee attack you have landed",),
    "Bulwark_basic_ic_t2_002": ("successive block",),
    # The Shadow tree's slice S2 (2026-12-20): Perfect Hunter's "Each enemy you kill", one stack a kill.
    "Shadow_keystone_spine_002": ("each enemy you kill",),
    # And its slice S4 (2026-12-20): Chain Execution's "Each kill gives you", one stack a kill. The node is the Third
    # Cut; its other two options have no own stack.
    "Shadow_capstone_100": ("each kill",),
}

#: A stack whose window its sentence does not state, by node, with the judgement that chose it. The War trees' engine
#: slice E2 (2026-11-27): a stack needs a window and these three sentences name none, so each took 10 seconds, recorded
#: as a judgement in the decisions entry "The War passive trees finished".
STACK_SECONDS_NOT_STATED = {
    "Berserker_crit_005": "Killing Rhythm's streak: 10 seconds, a judgement",
    "Bulwark_basic_ic_t2_002": "Consecutive Blocks: 10 seconds, the same judgement",
    "Berserker_dw_003": "Weaving's stacks: 10 seconds, the same judgement",
}

#: A stack's seconds written in other words than "for N seconds", by node. Kill Chain (the Death trees' slice C1): "Kills
#: within 2 seconds of each other form a chain" is the 2-second window each kill renews.
STACK_SECONDS_IN_OTHER_WORDS = {
    "SoulCollector_basic_b_a0": "within {seconds:g} seconds of each other",
    # The Maw's Second Helping (2026-12-22): "This ends when you eat nothing for 3 seconds".
    "TheMaw_keystone_a_kA": "eat nothing for {seconds:g} seconds",
    # Bursting Ranks (the finishing of the Death Cataclysm, slice C): "in the last 2 seconds" is the 2-second window each
    # detonation renews.
    "Necromancer_basic_ch_a2": "in the last {seconds:g} seconds",
    # AND THE SOUL COLLECTOR KEYSTONE REWORK (issue #2951): Gathered Souls' one shared window, "lasts 6 seconds", and the
    # three chain nodes' 2 seconds, which is the window of the chain Kill Chain defines and their sentences name.
    "SoulCollector_keystone_spine_001": "lasts {seconds:g} seconds",
    # Feeding Frenzy (the War trees' engine slice E2, 2026-11-27): "in the last 2 seconds".
    "Berserker_dw_008": "in the last {seconds:g} seconds",
    "SoulCollector_keystone_b_kC": "your current chain",
    "SoulCollector_basic_b_c0": "your current chain",
    "SoulCollector_basic_b_c1": "your current chain",
    # FLURRY OF BLOWS (the War trees' data rows, 2026-11-27): "in the last 2 seconds", and from 5 points "The tracking
    # window is extended to 3 seconds". Two rows on one node, so the node names both forms and a row passes on either.
    "Berserker_dw_010": ("in the last {seconds:g} seconds", "extended to {seconds:g} seconds"),
    # SANGUINE (engine slice E1, 2026-11-27): "Stacks reset if you go 2 seconds without leeching".
    "Berserker_leech_005": "go {seconds:g} seconds without leeching",
}


def test_an_own_stack_states_its_event_and_its_seconds(effects, nodes):
    """A passive row's own stack is granted by its Action Event and lasts its
    Stack Seconds, and the node's sentence states both: the event in the words
    `OWN_STACK_EVENT_WORDS` gives, and the seconds as "for N second(s)". A stack
    lasting 4 seconds on a node that says 3, or granted by the wrong event, gives
    a player something the sentence does not promise, and the arithmetic still
    runs. THE CONTROL is the first assertion: the check reads at least one row."""
    stacked = [row for row in effects if row["Scale"].strip() == "own_stacks"]
    assert stacked, "no passive row is scaled by own_stacks, so this check reads nothing"
    for row in stacked:
        words = words_of(row, nodes).lower()
        event = row["ActionEvent"].strip()
        assert event in OWN_STACK_EVENT_WORDS, (
            f"{row['Name']} grants its own stack on {event!r}, whose words this test does not know. "
            f"Known: {sorted(OWN_STACK_EVENT_WORDS)}.")
        said_event = OWN_STACK_EVENT_IN_OTHER_WORDS.get(row["Node"], OWN_STACK_EVENT_WORDS[event])
        assert all(phrase in words for phrase in said_event), (
            f"{row['Name']} grants its own stack on {event!r} and its node does not say "
            f"{said_event}: {words_of(row, nodes)}")
        seconds = float(row["StackSeconds"] or 0)
        if row["Node"] in STACK_SECONDS_NOT_STATED:
            assert seconds > 0, row["Name"]
            continue
        forms = STACK_SECONDS_IN_OTHER_WORDS.get(row["Node"], "for {seconds:g} second")
        forms = (forms,) if isinstance(forms, str) else forms
        assert seconds > 0 and any(form.format(seconds=seconds) in words for form in forms), (
            f"{row['Name']}'s stack lasts {seconds:g} seconds and its node does not say "
            f"\"for {seconds:g} second(s)\": {words_of(row, nodes)}")


def test_a_scale_matches_the_words_of_the_node_it_is_on(effects, nodes):
    """A scaling step in the workbook is the step the node's own words state.

    THE SAME DRIFT THE CONDITION CHECK ABOVE EXISTS FOR, one column further
    across. A row reading `health_missing` with a step of 10 on a node that says
    "for every 5% of your maximum health that is missing" gives a character half
    the bonus the sentence promises, and nothing at run time reports it: the
    arithmetic runs and the number is simply smaller.

    IT ALSO CHECKS THE STAT IS ONE THE GAME ASKS FOR AT THE RIGHT MOMENT is NOT
    something this can check, and that is worth saying. A scaling bonus written
    onto a stat that is read off a gameplay attribute would be dropped, because
    a scaled value is never folded into an attribute. The engine-side tests are
    where that is caught.
    """
    for row in effects:
        scale = row["Scale"].strip()
        if not scale:
            continue

        assert scale in SCALE_WORDS, (
            f"{row['Node']} names the scale {scale!r}, which this test does not "
            f"know. Known: {sorted(SCALE_WORDS)}. Add it here and to SCALES in "
            "tools/generate_datatables.py together."
        )

        expected_words, value_form, step_of_one_words = SCALE_WORDS[scale]

        described = words_of(row, nodes)
        words = described.lower()
        # A LIST OF WORD SETS IS ANY ONE OF THEM, WHOLLY (slice D, 2026-11-24); a
        # tuple is one set, every word of it. AND A TUPLE INSIDE A SET IS ANY ONE
        # OF ITS PHRASES (the Death trees, 2026-11-24).
        word_sets = expected_words if isinstance(expected_words, list) else [expected_words]

        def says(phrase, words=words) -> bool:
            either = (phrase,) if isinstance(phrase, str) else tuple(phrase)
            return any(one in words for one in either)

        assert any(all(says(phrase) for phrase in each) for each in word_sets), (
            f"{row['Node']} carries the scale {scale!r} and its description "
            f"says none of these sets in full: {word_sets}: {described}"
        )

        step = float(row["ScaleStep"])
        assert step > 0.0, (
            f"{row['Node']} carries the scale {scale!r} with a step of {step:g}. "
            "A step of nothing makes the bonus worth nothing at every state."
        )

        # ONE NODE'S OWN STEP IN WORDS. See `STEP_STATED_ON_ONE_NODE`.
        stated_step = STEP_STATED_ON_ONE_NODE.get((row["Node"], scale))
        if stated_step is not None:
            assert stated_step.format(value=step).lower() in words, (
                f"{row['Node']} scales {scale!r} in steps of {step:g}, which its sentence states as "
                f"{stated_step.format(value=step)!r}, and the node says: {described}")
            continue

        if value_form is None:
            # THE SENTENCE NAMES NO STEP, SO THE STEP CAN ONLY BE ONE. Issue
            # #980. "Each stack gives +1% increased attack speed" counts single
            # stacks; a step of 5 on such a node would give a fifth of what the
            # sentence promises, and no number in the description could catch it.
            assert step == 1.0, (
                f"{row['Node']} carries the scale {scale!r} with a step of "
                f"{step:g}, and its description names no step:\n"
                f"    {described}\n"
                "A sentence saying \"each\" counts single units, so the step "
                "has to be 1. If the design now states a step, give this scale a "
                "step form in SCALE_WORDS instead."
            )
            continue

        # A SHARE OF A POOL, THE VALUE AND THE STEP TOGETHER. See `SCALES_STATED_AS_A_SHARE`.
        share_of = SCALES_STATED_AS_A_SHARE.get((row["Node"], scale), SCALES_STATED_AS_A_SHARE.get(scale))
        if share_of is not None:
            share = float(row["ValuePerPoint"]) * 100.0 / step
            stated = f"{share:g}% {share_of}"
            assert stated in words, (
                f"{row['Node']} grants {row['ValuePerPoint']} for every {step:g} on the scale {scale!r}, which is "
                f"{stated!r}, and the node says:\n    {described}")
            continue

        # ONE NODE'S STEP OF ONE IN WORDS. See `STEP_OF_ONE_ON_ONE_NODE`.
        step_of_one_words = STEP_OF_ONE_ON_ONE_NODE.get((row["Node"], scale), step_of_one_words)

        if step == 1.0 and step_of_one_words is not None:
            # A STEP OF ONE STATED IN WORDS RATHER THAN DIGITS. Issue #1029.
            # Reciprocity says "for each point of Fervour you currently hold",
            # which is a step of 1 and contains no "1" that means the step -- the
            # only 1 in the sentence is the bonus's own value. Looking for the
            # digit would pass for the wrong reason.
            assert step_of_one_words in words, (
                f"{row['Node']} carries the scale {scale!r} with a step of 1 "
                f"and its description does not say {step_of_one_words!r}:\n"
                f"    {described}\n"
                "A step of 1 on this scale is written in words. If the node "
                "now states the number, it is no longer this case."
            )
            continue

        forms = (value_form,) if isinstance(value_form, str) else tuple(value_form)
        printed = " or ".join(repr(form.format(value=step)) for form in forms)
        assert any(form.format(value=step).lower() in words for form in forms), (
            f"{row['Node']} scales in steps of {printed} and the node says:\n"
            f"    {described}\n"
            "The two have to agree. Either the workbook is stale or the tree "
            "file changed."
        )


def test_a_scale_is_actually_used(effects):
    """The two scale columns are exercised rather than merely present.

    The same argument as the condition check above. Without a row that uses one,
    the columns, the generator's refusal of an unknown scale, and the code that
    turns a scale into a modifier would all be untested.
    """
    scaled = [row for row in effects if row["Scale"].strip()]
    assert scaled, (
        "No passive effect scales with a state, so nothing exercises the Scale "
        "columns or the code that reads them. If the last one was deliberately "
        "removed, delete these tests with it rather than leaving the columns "
        "untested."
    )


#: Stats whose value a node writes in units other than a percentage.
#:
#: EVERY OTHER VALUE IN THE SHEET IS A PERCENTAGE and was until issue #995, so
#: the check appended a percent sign to every number it looked for. Rolling Debt
#: is the first row that is not: "extends the delay on what is owed by 0.5
#: SECONDS per point". Looking for "0.5%" in that sentence fails on a perfectly
#: correct row, which is the same shape `CONDITION_WORDS` already carries units
#: for. Issue #990 is the general form of this and is not closed by it: a value
#: that is a plain count, like Low Life's "10 Fervour per second", still has
#: nowhere to say so.
VALUE_FORMS = {
    # THE LAST BASTION'S THREE (the War trees' engine slice E3, 2026-11-27): "Can only trigger once every 120 seconds",
    # "immune to damage for 2 seconds" and "gain 100 Fervour".
    "blocked_lethal_hit_survived_every_seconds": "every {value:g} seconds",
    "damage_immunity_after_blocked_lethal_hit_seconds": "for {value:g} seconds",
    "fervour_on_blocked_lethal_hit_survived": "{value:g} Fervour",
    # THE NECROMANCER'S DETONATIONS, the finishing of the Death Cataclysm, slice C (2026-11-26): two or three flat rows on
    # one node each, told apart by the words after each number. Lingering Rot's "1 second for every 2 points" and "10% of
    # the detonation's damage"; Mass Grave's "within 3 metres" and "each for 40% damage"; Living Bombs' "a 50% chance to
    # raise a husk" and "lasts 8 seconds"; The Horde Ascendant's "within 10 metres" and "at 10% of its damage".
    # AND, SINCE THE "EVERY POINT PAYS" BATCH (2026-12-20), Lingering Rot's fixed "rotting ground for 4 seconds".
    "minion_detonation_rot_seconds": ("{value:g} second for every", "rotting ground for {value:g} seconds"),
    "minion_detonation_rot_percent": ("{value:g}% of the detonation",),
    "minion_detonation_spreads_percent": ("each for {value:g}% damage",),
    "minion_detonation_spread_radius_metres": ("within {value:g} metres",),
    "minion_detonation_raises_husk_chance": ("{value:g}% chance to raise a husk",),
    "minion_detonation_husk_seconds": ("lasts {value:g} seconds",),
    "minions_cast_your_skills_within_metres": ("within {value:g} metres",),
    "minion_skill_copy_damage_percent": ("at {value:g}% of its damage",),
    # MANTLE OF BONE'S DETONATION, the Death finish's slice D (2026-11-26): "dealing 1% for every 2 points of the dead
    # creature's maximum health", a row at each step, beside its flag's 1.
    # "PER POINT" SINCE THE "EVERY POINT PAYS" BATCH (2026-12-20), Mantle of Bone's 0.5% a point.
    "remains_detonation_percent_of_maximum_health": ("{value:g}% for every 2 points of the dead creature's maximum",
                                                     "{value:g}% per point of the dead creature's maximum"),
    # AND GRAVEFINDER'S REACH, the same slice: "within 1 metre per point of remains".
    "remains_raise_reach_metres": ("{value:g} metre per point",),
    # AND MANY MADE ONE, the same slice: "each point takes 2 off the percentage".
    "abomination_kill_percent_less": ("takes {value:g} off the percentage",),
    # THE NECROMANCER'S ARMY, the Death line's finishing slice B (2026-11-26): Bone
    # Lord's "raise 2 more permanent minions" and Lich Form's husks "for 10 seconds".
    "summon_raises_more_permanent_minions": ("raise {value:g} more permanent minions",),
    "skills_raise_husks_seconds_after_resource_full": ("for {value:g} seconds",),
    # OVERFLOW'S WINDOW, the Death trees' slice C6c (2026-11-25): "becomes 5
    # seconds of attack speed".
    "fervour_overflow_attack_speed_seconds": ("{value:g} seconds of attack speed",),
    # UNBROKEN CHAIN, the same slice: "allows 1 second more between kills for
    # every 4 points", a row at each step. SINCE THE SOUL COLLECTOR TREE'S SLICE 5
    # (2026-12-20), ruling C1: "Kills in a chain may be 0.25 seconds further apart
    # per point", one row a point.
    "kill_chain_seconds": ("{value:g} seconds further apart",),
    # THE DEATH LINE'S FINISHING SLICE E (2026-11-26): Shadow Clone's "fights for 5
    # seconds", Shadow Step's "any enemy within 15 metres", Flurry of the Dead's
    # "strike again once", one extra strike a step.
    "shadow_clone_seconds": ("fights for {value:g} seconds",),
    "movement_targets_an_enemy_within_metres": ("any enemy within {value:g} metres",),
    # THE TWO DEBUFF CHANCES, WHICH ARE THE FIRST TWO FLAT ROWS ON ONE NODE.
    # The Ravager's `Wearing Blows` reads "+2% chance to Cripple and +2% chance
    # to Weaken on melee hit per point", so both its rows carry the same number
    # and without these entries each is checked against the same "2%" -- and a
    # workbook that swapped them would pass. Issue #990. The words that follow
    # each number are what tell them apart.
    "cripple_chance": "{value:g}% chance to Cripple",
    "weaken_chance": "{value:g}% chance to Weaken",

    "health_debt_delay_extension": "{value:g} second",

    # HOW FAR BEHIND THE VEIL DRAWS ENEMIES, IN METRES. Issue #1515. The node
    # reads "Enemies within 10 metres attack your minions rather than you", so
    # the number is followed by a unit of distance and not by a percent sign.
    #
    # THE NODE'S OTHER ROW IS NOT HERE, and that is the difference between the
    # two mappings: this one says how a number is WRITTEN, and the count of
    # minions is not written as a number at all -- the same sentence says
    # "three or more minions" -- so it is exempted in `VALUE_IN_WORDS` instead.
    "minions_draw_nearby_enemies_metres": "{value:g} metres",

    # "Your melee attacks reach 2 metres further and pull each enemy they hit to
    # within 2 metres of you": two flat distances, written with their unit.
    # Overreach, issue #1515, and the owner's Ravager tree edit of 2026-12-21.
    # AND HEADLONG'S "reaches 1 metre further", 2026-12-22.
    "melee_reach_metres": ("{value:g} metres", "{value:g} metre further"),

    # WHAT A MOVE OF AN ENEMY DOES, the Singularity's stage 2 (2026-12-22).
    "hit_pulls_neighbours_metres": "up to {value:g} metres",
    "hit_pulls_the_struck_metres": "each enemy it hits {value:g} metre",
    "kill_pulls_enemies_within_metres": "within {value:g} metres",
    "long_moves_knock_down_seconds": "knocked down for {value:g} second",
    "fervour_on_a_move_falling_short": "{value:g} Fervour",
    "melee_hits_pull_to_within_metres": "to within {value:g} metres",
    # AND HOW AN AREA SKILL STRIKES, its stage 3 (2026-12-22).
    "area_skills_keep_drawing_metres_per_second": "at {value:g} metres per second",
    "standing_still_draws_metres_per_second": "at {value:g} metres per second",
    "area_skills_second_centre_within_metres": "within {value:g} metres of that centre",
    # AND WHAT THE ENEMIES NEAR A STRUCK ONE TAKE, and where shots and the player go, the same stage.
    "lone_hit_shared_with_neighbours_percent": "takes {value:g}% of that hit's damage",
    "hit_crushes_percent_per_neighbour": "{value:g}% of that hit's damage for each other enemy",
    "hit_shortens_other_cooldowns_percent_per_neighbour": "takes {value:g}% off the remaining cooldown",
    "enemy_hits_stray_percent_per_neighbour": "{value:g}% chance for each other enemy",
    "melee_attack_moves_to_nearest_metres": "nearest enemy within {value:g} metres",
    "caught_projectiles_deal_weapon_percent": "deals {value:g}% of your weapon damage",
    "projectiles_seek_the_crowd_metres": "within {value:g} metres",

    # "reserve 10 more fervour": Hive Mind's Fervour added to each minion's
    # reserve, the owner's Ritualist tree edit of 2026-12-20. Press-Ganged's
    # and Rekindled's replacement intervals stood here until that edit removed
    # them.
    "minion_reserve_added": "{value:g} more fervour",

    # A PLAIN COUNT OF FERVOUR, which is the last form issue #990 named and had
    # no entry for. Low Life reads "you gain 10 Fervour per second", so the
    # number is followed by the resource's name rather than by a percent sign or
    # a unit of time. Issue #1008.
    "fervour_per_second": "{value:g} Fervour",

    # AND THE SAME COUNT GRANTED PER CAST RATHER THAN PER SECOND. Issue #1051.
    # The Last Drop reads "every skill you cast grants 10 Fervour", so the
    # number is followed by the resource's name exactly as above. Two entries
    # rather than one shared form, because they are two stats and a future
    # reword of either must not be able to satisfy the other's check.
    "fervour_per_cast": "{value:g} Fervour",

    # AND THE SAME COUNT GRANTED ONCE, WHEN HEALTH FALLS LOW. Issue #1069.
    # Rock Bottom reads "Dropping below 20% health clears all outstanding debt
    # and grants 50 Fervour". A third entry rather than a shared one, for the
    # reason the second gives: these are three stats and a reword of one must
    # not be able to satisfy another's check.
    "fervour_on_dropping_low": "{value:g} Fervour",

    # BOTH HALVES OF THE RITUALIST'S GENERATOR, AND NEITHER PUTS THE WORD
    # "FERVOUR" AFTER ITS NUMBER. Issue #1518. The node names the resource once
    # at the front and then states two rules against it: "Your minions generate
    # Fervour: 1 per second for each minion you have, and 5 when one of them
    # dies." So the three forms above -- "10 Fervour", "50 Fervour" -- would
    # find nothing here, and the default percent form would look for "1%" and
    # "5%" and find nothing either.
    #
    # EACH FORM CARRIES THE WORDS THAT FOLLOW ITS OWN NUMBER, which is what
    # keeps the two apart inside one sentence. A bare "{value:g}" would match
    # either number anywhere in the line, so a workbook that swapped the 1 and
    # the 5 would still pass. "1 per second" and "5 when a minion" cannot be
    # satisfied by each other's rule.
    "fervour_from_minions": "{value:g} per second",
    "fervour_on_minion_death": "{value:g} when a minion",

    # A DISTANCE, WHICH IS THE FOURTH FORM AND THE FIRST ONE MEASURED IN SPACE.
    # Issue #1047. Reprisal Wave reads "strikes every enemy within 4 METRES", so
    # the number is followed by a unit of distance. The three entries above are a
    # percentage, a unit of time and a count of a resource.
    #
    # THE NUMBER IS HERE RATHER THAN IN THE ENGINE ON PURPOSE, and this entry is
    # what makes that worth doing: a workbook changed to 6 metres while the node
    # still says 4 fails this check, where a constant in C++ could disagree with
    # the sentence for ever and nothing would notice.
    # AND "meters", which the War trees write (Aura of Pain, slice D, 2026-11-24).
    "retaliation_radius_metres": ("{value:g} metre", "{value:g} meter"),

    # A PLAIN COUNT OF MAXIMUM FERVOUR. Issue #1515. `class_resource` is the
    # size of the class's resource pool, and until 2026-09-11 every row on it
    # was an `increased` row, which is read as a percentage whatever the stat.
    # Room for One More is the first `flat` one: "+30 maximum Fervour, which is
    # 30 more for your minions to reserve". A flat maximum on a resource with
    # another name would need its own form, and should get one.
    # TWO WORDINGS FOR ONE STAT, WHICH IS WHY THIS ENTRY IS A PAIR. Issue
    # #1515. Ritualist_keystone_spine_001 says "+30 maximum Fervour" and Vessel
    # says "1 Fervour for every 20 maximum mana you have" -- the same stat,
    # granted flat, written two ways. A single form fails one of them whichever
    # is chosen, and the sentences are the design's rather than this file's to
    # arrange.
    #
    # ANY ONE OF THEM MAY MATCH, the shape `CONDITION_WORDS` already uses for
    # the same reason. It does not weaken the check: each alternative still has
    # to appear in the sentence with the row's own number in it.
    #
    # AND MEAT SHIELD'S RULED "increases your maximum Fervour by 3" (R22, slice
    # D, 2026-11-24), the number after the noun.
    "class_resource": ("{value:g} maximum Fervour", "{value:g} Fervour",
                       "maximum Fervour by {value:g}"),

    # A FLAT AMOUNT OF ARMOUR, WHICH ONLY ONE NODE GRANTS. Issue #1515. Weight
    # Bearing reads "1 Armor for every 10 maximum health you have", so the
    # number is followed by the stat's name as a player sees it. Every other
    # armour row is an INCREASE and is read as a percentage, which this entry
    # does not touch: a form here is consulted for `flat` rows only.
    "armor": "{value:g} Armor",

    # THE THREE RATES ON THE MASOCHIST'S FIRST SPINE NODE, which are the rows
    # issue #990 was opened about. Each is a COUNT OF FERVOUR PER ONE PER CENT OF
    # HEALTH, and each was worth 1, so the default percent form looked for "1%"
    # and found it -- in the share of health, which is a different quantity in
    # the same sentence. All three passed, none of them for its own reason.
    #
    # THE NODE READS: "Health you lose generates Fervour: 1 per 1% of maximum
    # health lost to damage, and 1 per 1% of maximum health spent as an ability
    # cost. While you have this, healing removes Fervour at the same rate, 1 per
    # 1% of maximum health restored ..."
    #
    # EACH FORM CARRIES THE WORDS THAT FOLLOW ITS OWN NUMBER, for the reason the
    # Ritualist's two entries above give: without them the three rows all look
    # for the same text, so a workbook that swapped two of them would still
    # pass. "lost", "spent" and "restored" are what keep the three apart, and
    # they are the words the sentence already uses.
    #
    # THAT THE FORMS CLOSE THE SWAP IS MEASURED, NOT ARGUED. It was put to this
    # file as a doubt -- that typing the three as counts fixes the units and
    # leaves the swap open, because all three still appear in one sentence.
    # Three cases were run on 2026-09-12, each as a break in a `git archive`
    # copy:
    #
    #   A. Exchange the Stat of two rows while both values stay 1.0.
    #      NOT CAUGHT, and correctly so: that produces an identical set of
    #      node, stat and value, so there is nothing for any check to notice.
    #   B. Give the three rates 2, 3 and 4 and leave the node saying 1.
    #      Caught by `test_every_value_appears_in_the_nodes_own_description`.
    #   C. THE REAL SWAP. Reword the node to say 2 lost, 3 spent and 4
    #      restored, then exchange the first two in the sheet, so every number
    #      in the sentence still appears somewhere in the sheet and only the
    #      pairing is wrong.
    #      CAUGHT, by the same test.
    #
    # C is the one that decides it. Before these three entries existed, all
    # three rows looked for a bare percentage and C would have passed.
    #
    # THE "1%" INSIDE EACH FORM IS THE DENOMINATOR AND NOT THIS ROW'S VALUE. It
    # is the share of health that earns one Fervour, and it is part of the rate
    # the design states. A node reworded to grant per 2% of health fails here,
    # which is the right outcome for a check that ties the sheet to the words.
    #
    # WHAT WAS MEASURED BEFORE WRITING THESE. All 40 flat rows across 35 stats,
    # checked one at a time against their node's text on 2026-09-12. Every other
    # unclassified stat is a real percentage and was already correct; these three
    # were the only rows matching a number that belongs to something else.
    #
    # THE OWNER'S EDIT OF 2026-12-21 STATES THE TWO GAINS WITH ONE NUMBER: "1 for each 1% of maximum health lost to damage
    # or spent on a skill's cost". So the cost's form is the whole clause, and the damage's ends where the cost begins.
    "fervour_from_damage": "{value:g} for each 1% of maximum health lost to damage",
    "fervour_from_cost": "{value:g} for each 1% of maximum health lost to damage or spent on a skill's cost",
    "fervour_lost_to_healing": "removes {value:g} Fervour for each 1% of maximum health restored",

    # AND ALL THREE OF THE RAVAGER'S, WHOSE NODE HAS THE SAME SHAPE AS THE
    # RITUALIST'S ABOVE. Issue #1515. It names the resource once at the front
    # and then states three rules against it: "Enemies in reach generate
    # Fervour: 1 for each enemy your attacks hit, and 1 per second for every
    # enemy within 4 metres of you. While you have this, Fervour decays at 5
    # per second after 3 seconds with no enemy within 4 metres".
    #
    # EACH FORM CARRIES THE WORDS THAT FOLLOW ITS OWN NUMBER, for the reason
    # the Ritualist's two give. Here it matters more, not less: that sentence
    # holds two separate numbers followed by "per second", so a form of
    # "{value:g} per second" would be satisfied by either and a workbook that
    # swapped the rate and the decay would pass.
    "fervour_per_enemy_in_reach": "{value:g} per second for every enemy",
    "fervour_decay_per_second": "decays at {value:g} per second",

    # AND THE RADIUS, WHICH IS A DISTANCE RATHER THAN A COUNT OR A RATE. "with
    # no enemy within 4 metres". The keystone that widens it states its value
    # in words instead and is exempted in `VALUE_IN_WORDS` below.
    "fervour_decay_grace_metres": "{value:g} metres",

    # AND THE STARTING NODE'S FIRST CLAUSE, the same node's fourth row. Issue
    # #1515: "1 for each enemy your attacks hit". The whole phrase, for the
    # reason the two forms above give: the sentence holds a second "1" for the
    # rate per enemy in reach, and a bare "{value:g}" would be satisfied by
    # either.
    # AND THE SHADOW'S Through and Through, 2026-11-24: "Each enemy your movement
    # skill hits generates 1 Fervour for every 2 points", one row per step; since
    # the owner's edit (slice S2, 2026-12-20) "0.5 Fervour per point", one row.
    "fervour_per_enemy_hit": ("{value:g} for each enemy your attacks hit",
                              "{value:g} Fervour for every",
                              "{value:g} Fervour per point"),

    # A DEATH RULE THAT COSTS NOTHING. Issue #1515. Fed by the Fallen reads "You
    # gain 10 Fervour whenever an enemy dies within 10 metres of you": the
    # sentence holds a second "10" for the radius, and a bare "{value:g}"
    # would be satisfied by either.
    # THREE FORMS SINCE 2026-11-24: the Masochist's Gorge, "1 Fervour whenever an enemy
    # dies ..., per point", the Ravager's Swing Through, "1 Fervour per point whenever",
    # and the Necromancer's starting node, "1 each time an enemy dies within 10 metres
    # of you", whose sentence holds "10" for the radius as well.
    # THE DEATH CLASSES' KILL GENERATOR, 2026-11-24 (slice B). Each with the
    # words around its number, because one sentence holds all of them: the Soul
    # Collector's "...: 1 for each enemy you kill, 3 for an Elite, ... and 15 for a
    # Boss", "decays at 5 per second once 4 seconds have passed", "for 8 seconds
    # rather than 4"; the Shadow's "drains at 10 per second"; Momentum's "2
    # seconds later" and Grave Patience's "1 second later".
    "fervour_per_kill": (": {value:g} for", ", {value:g} for", "and {value:g} for",
                         "+{value:g} Fervour",
                         # SOUL TIDE, the Death trees' slice C4a (2026-11-25):
                         # "give 1 extra Fervour each".
                         "give {value:g} extra Fervour",
                         # THE SINGULARITY'S "Each enemy you kill generates 0.5 Fervour per point".
                         "enemy you kill generates {value:g} Fervour"),
    # THE SINGULARITY'S OWN FERVOUR, 2026-12-21: "Each enemy you move ... generates 2 Fervour", "Each Elite or stronger
    # enemy you move generates 0.5 more Fervour per point", "Fervour decays at 5 per second after 4 seconds without either".
    "fervour_per_enemy_moved": ("generates {value:g} Fervour", "generates {value:g} more Fervour"),
    # THE AVATAR OF MADNESS, step 1, 2026-12-22.
    "killing_hit_maddens_nearest_within_metres": "within {value:g} metres that can be maddened",
    "fervour_per_enemy_maddened": ("madden or frighten generates {value:g} Fervour", "generates {value:g} more Fervour"),
    "fervour_per_blow_between_enemies": "each blow between enemies {value:g},",
    "fervour_lost_per_enemy_hit": ("removes {value:g} Fervour", "removes {value:g} less Fervour"),
    "madness_chance_on_critical_strikes": "{value:g}% chance to madden per point for critical strikes",
    "mana_restored_per_enemy_maddened_percent": "restores {value:g}% of your maximum mana",
    "health_restored_per_blow_between_enemies_percent": "restores {value:g}% of your maximum health",
    "fervour_per_death_by_an_enemys_blow": "generates {value:g} Fervour",
    "enemy_blow_damage": "deal {value:g}% increased damage",
    "enemy_blow_weapon_percent": "deals {value:g}% of your weapon damage",
    # ITS STEP 2: Mob Rule, Catching, Point the Finger and Flailing.
    "mad_blow_draws_enemies_within_metres": "every other enemy within {value:g} metres of it",
    "mad_blow_madness_chance": "a {value:g}% chance to madden the enemy it strikes",
    "mad_enemies_attack_your_last_hit_within_metres": "within {value:g} metres of you attack the last enemy you hit",
    "mad_blow_also_strikes_near_percent": "for {value:g}% of its own damage",
    # ITS STEP 3: Contagious, Shared Nightmare, The Voices, Look Too Long, Steady Voice, Folie à Deux, Nobody Spared, Laughing Last.
    "mad_enemy_death_maddens_nearest_within_metres": "the nearest enemy within {value:g} metres that can be maddened goes mad",
    "hit_on_a_mad_enemy_hurts_the_others_percent": "takes {value:g}% of that hit's damage",
    "strongest_enemy_goes_mad_every_seconds": "Every {value:g} seconds the strongest enemy",
    "enemy_that_hits_you_goes_mad_every_seconds": "at most one every {value:g} seconds",
    "hit_maddens_the_strongest_every_seconds": "once every {value:g} seconds, your next hit maddens the strongest enemy",
    "madness_takes_a_second_enemy_within_metres": "within {value:g} metres that can be maddened goes mad with it",
    "madness_passes_on_within_metres": "passes to every enemy within {value:g} metres of it",
    "madness_stacks_for_every_enemy_needed": "{value:g} stacks are enough",
    # ITS STEP 4: Paranoia, Terror, Slip Away, Falling Further In, Run, One of Them.
    "frightened_enemy_frightens_others_within_metres": "comes within {value:g} metres of another enemy",
    "critical_strike_on_a_mad_enemy_frightens_for_seconds": "is frightened for {value:g} seconds",
    "movement_skill_frightens_for_seconds": "is frightened for {value:g} seconds",
    "full_fervour_falls_per_second": "{value:g} in the first second",
    "frightens_instead_of_maddening_weapon_percent": "take {value:g}% of your weapon damage each second",
    "unnoticed_near_a_mad_enemy_after_seconds": "have not hit in the last {value:g} seconds",
    "mad_enemy_attack_speed": "attack {value:g}% faster",
    "mad_enemy_damage_taken": "take {value:g}% increased damage from all sources",
    "fervour_move_decay_per_second": "decays at {value:g} per second",
    # THE MAW'S, 2026-12-22: "your eating limit, which is 15% of its health", "rises by 0.5% per point" and "by 1% for every
    # 10 Fervour"; "within 3 metres when your hit" and "from 0.1 metres further away"; "generates 4 Fervour, or 8 for" and
    # "generates 1 more Fervour"; "hunger takes 2 Fervour per second" and "Hunger takes 0.1 less Fervour per second".
    "eating_limit_percent": ("which is {value:g}% of its health", "rises by {value:g}%", "eating limit by {value:g}%"),
    "eating_reach_metres": ("within {value:g} metres when your hit", "from {value:g} metres further away"),
    "fervour_per_enemy_eaten": ("generates {value:g} Fervour", ", or {value:g} for", ", {value:g} for", "and {value:g} for",
                                "generates {value:g} more Fervour"),
    "fervour_hunger_decay_per_second": "takes {value:g} Fervour per second",
    # AND ITS BELLY'S (2026-12-22). What is not named here is a share of weapon damage, in per cent.
    "meal_seconds": ("as a meal for {value:g} seconds", "{value:g} seconds longer"),
    "meal_time_runs_near_enemies_metres": "within {value:g} metres of you",
    "prey_drawn_metres_per_second": "at {value:g} metres per second",
    "eating_reach_on_an_empty_belly_metres": "up to {value:g} metres away",
    "eats_without_a_hit_within_metres": "within {value:g} metres, without a hit",
    "hunger_takes_health_percent_per_second": "takes {value:g}% of your maximum health per second",
    # AND ITS OTHER KEYSTONES AND CHOICES (the same day).
    "eats_the_dead_within_metres": "dies within {value:g} metres of you",
    "eating_removes_oldest_debuff_seconds": "again for {value:g} seconds",
    "boss_health_percent_per_bite": "taken {value:g}% of a Boss's maximum health",
    "gnaw_percent_of_maximum_health": "take {value:g}% of its maximum health",
    "eating_an_elite_holds_others_seconds": "held for {value:g} seconds",
    "eats_where_a_move_ends_within_metres": "every enemy within {value:g} metres",
    "eats_who_hits_within_metres": "from within {value:g} metres",
    "meal_stops_a_large_hit_every_seconds": "once every {value:g} seconds",
    "area_skills_open_mouths_seconds": "opens for {value:g} seconds",
    "fervour_move_decay_grace_seconds": "after {value:g} seconds without either",
    # AND ITS "At 6 points: they are also rooted for 0.5 seconds".
    "stagger_root_seconds": "rooted for {value:g} second",
    # SLICE C4a (2026-11-25): Clean Kill's "restores 1% of your Maximum Health".
    "health_restored_on_critical_kill": ("restores {value:g}% of your Maximum Health",),
    # SLICE C4d1 (2026-11-25): the Shadow's starting node's "and 2 for each
    # critical strike you land", and Telling Blows' "+1 Fervour per point for
    # each critical strike".
    "fervour_per_critical_strike": ("and {value:g} for each critical strike",
                                    "+{value:g} Fervour per point for each critical strike",
                                    # AND THE WAR LINE'S, since the bundle 3 merge: see below.
                                    "{value:g} Fervour per critical strike", "{value:g} Fervour gained",
                                    "{value:g} Fervour per point"),
    # SLICE C4d2 (2026-11-25): Patient Blade's "once every 2 seconds", and Death
    # by Inches' "every 10th hit you land".
    "boss_ticks_pay_a_kill_every_seconds": ("once every {value:g} seconds",),
    "boss_hits_counted_as_a_kill_every": ("every {value:g}th hit",),
    # SLICE C4c1 (2026-11-25): Passed On's "within 3 metres of it".
    "overkill_explosion_radius_metres": ("within {value:g} metres of it",),
    "fervour_kill_decay_per_second": ("decays at {value:g} per second",
                                      "drains at {value:g} per second"),
    # THE SIPHON'S RADIUS AND ITS LINGER, the Death trees' slice C2 (2026-11-25):
    # "within 6 metres of you" and "for 1 second for every 4 points".
    "siphon_radius_metres": ("within {value:g} metres",),
    "siphon_linger_seconds": ("{value:g} second",),
    # BOUND OFFERING, the Death trees' slice C3b (2026-11-25): "counts as
    # Fervour spent, at 15% per point of what is held back".
    "reserved_fervour_spent_percent": ("at {value:g}% per point",),
    # SLICE C3c (2026-11-25): Cinders Kept's "3% per point of the Fervour you
    # spend", Phylactery's "Once every 60 seconds", and Borrowed Step's two rows,
    # "by spending 40 Fervour" and "reduced by 2 per point".
    "fervour_spent_returned_percent": ("{value:g}% per point of the Fervour you spend",),
    # THE SOUL COLLECTOR TREE'S SLICE 3 (2026-12-20): Unspent's "there is a 15%
    # chance to regain the full amount", and Wearer of the Dead's gate, "While
    # above 100 Fervour".
    "fervour_spent_regained_chance_percent": ("{value:g}% chance to regain the full amount",),
    "wear_modifiers_above_fervour_points": ("While above {value:g} Fervour",),
    # CHAINED SOULS, slice C3e: "8% per point of the Fervour your minions ...".
    "reserved_fervour_counts_as_held_percent": ("{value:g}% per point of the Fervour your minions",),
    "movement_on_cooldown_fervour_cost": ("by spending {value:g} Fervour", "reduced by {value:g} per point"),
    # THE SOUL COLLECTOR TREE'S SLICE 5 (2026-12-20): Full Lantern's "+10 to all attributes when at maximum Fervour",
    # and Reap Again's "When you use an Ultimate, spend 50 Fervour, if able, to reset the cooldown". The old
    # Phylactery's "Once every 60 seconds" left with its stat, in slice 8.
    "attributes_at_full_fervour": ("+{value:g} to all attributes",),
    "ultimate_cooldown_reset_fervour_cost": ("spend {value:g} Fervour",),
    # THE DEATH FINISH SLICE A (2026-11-26): Soul Fuel's "spend up to 10 Fervour" and
    # Deeper Draw's "spend 1 more Fervour per point"; Soul Fuel's "+1% increased
    # damage for every 4 points for each Fervour they spend", one row a point since the owner's edit of 2026-12-19,
    # "+1% increased damage per point for each Fervour they spend"; Pyre's "+1% increased
    # Area of Effect per point for every 5 Fervour"; Spirit Volley's "for 30% of
    # weapon damage".
    "skill_fervour_spend": ("spend up to {value:g} Fervour", "spend {value:g} more Fervour per point"),
    "damage_per_skill_fervour_spent": ("+{value:g}% increased damage per point for each Fervour",),
    "area_of_effect_per_five_fervour_spent": ("+{value:g}% increased Area of Effect per point for every 5 Fervour",),
    "spirit_volley_weapon_percent": ("for {value:g}% of weapon damage",),
    "fervour_kill_decay_grace_seconds": ("once {value:g} seconds have passed",
                                         "for {value:g} seconds rather than",
                                         "{value:g} second later",
                                         "{value:g} seconds later"),
    "fervour_on_enemy_death_nearby": ("{value:g} Fervour whenever",
                                      "{value:g} Fervour per point whenever",
                                      "{value:g} each time an enemy dies"),
    # THE NECROMANCER'S, for an enemy that dies farther away than that and to one of the character's minions (2026-12-21).
    "fervour_on_far_enemy_death_to_a_minion": ("{value:g} each time an enemy dies within 10 metres of you or to one of "
                                               "your minions",),
    # AND GATHERING DARK'S, for the minions a Heavy skill may start from (2026-12-21).
    "skill_starts_from_a_minion_within_metres": ("a minion of yours within {value:g} metres",),

    # THE RITUALIST'S TWO KEYSTONES THAT ADJUST A FIGURE A SKILL ROW STATES.
    # Issue #1718. Until the owner reworded both on 2026-09-16, each sentence
    # stated the RESULT -- "reserves 25 Fervour rather than 30", "5 imps active
    # rather than 3" -- and `VALUE_IS_A_DIFFERENCE` below checked the row
    # against the skill's own figure. Both now state the CHANGE, because each
    # now reaches every minion rather than one skill's, so the row's own value
    # is in the sentence and these are ordinary forms.
    #
    # EACH CARRIES THE WORDS AROUND ITS NUMBER, because "5" and "2" alone
    # are digits a sentence could hold for another reason: Crowned's also
    # says "never less than 1".
    "minion_reserve_reduction": "{value:g} less Fervour",
    "minion_cap_bonus": "allows {value:g} more",

    # THE DEMONIC OPTIONS BUILT ENGINE FIRST, 2026-09-24. Issue #1515. Each is a
    # distance or a time written with its unit. "Everything within 4 metres"
    # (Shared Ruin), "within 4 metres of you" (Ground Down, No Second Wind),
    # "take no damage for 3 seconds" (Nothing Stops It), "for 6 seconds" (Rendering Blows) and "once every 3 seconds"
    # (Sacrificial Ward). The singular matches the plural, as above.
    "minion_death_blast_radius_metres": "{value:g} metres",
    "enemies_near_slowed_within_metres": "{value:g} metres",
    # AND WADE IN'S "each enemy within 4 metres of you takes", the owner's
    # Ravager tree edit of 2026-12-21.
    "enemies_near_damaged_within_metres": "{value:g} metres",
    "applied_cripple_and_weaken_held_within_metres": "{value:g} metres",
    # AND THE RAVAGER'S CAPSTONE OPTIONS OF 2026-12-22: Never Lets Go's "an enemy within 4 metres that carries your
    # Cripple"; and Long Hold's "within 4 metres of you", "over 4 seconds" and "2% of your maximum health for every enemy".
    "enemies_with_your_cripple_dragged_within_metres": "within {value:g} metres that carries your Cripple",
    "damage_held_within_metres": "within {value:g} metres of you",
    "damage_held_released_seconds": "over {value:g} seconds",
    "damage_held_removed_on_kill_health_percent": "{value:g}% of your maximum health for every enemy",
    "damage_immunity_after_lethal_hit_seconds": "{value:g} second",
    "third_melee_hit_armour_removed_seconds": "{value:g} second",
    "shield_break_destroys_minion_every_seconds": "{value:g} second",

    # AND THE LAST TWO DEMONIC OPTIONS WHOSE FIGURE IS A NUMBER, 2026-09-25.
    # Issue #1515. "Enemies within 8 metres of you cannot move away from you"
    # (Nowhere to Run) and "no more than once every 3 seconds" (Follow
    # Through).
    "enemies_cannot_move_away_within_metres": "{value:g} metres",
    "melee_kill_repeats_attack_every_seconds": "{value:g} second",

    # THE DEMONIC TREE REWORK OF 2026-11-24. Each flat row's number is followed
    # in its sentence by these words, so it is checked against them rather than
    # against a bare "N%" that another figure in the sentence could satisfy.
    #
    # CROWD CONTROL RESISTANCE IN BOTH SPELLINGS, BECAUSE THE APPROVED SENTENCES
    # USE BOTH. The Masochist and Ritualist audits wrote "+4 Crowd Control
    # Resistance" and "+2 Crowd Control Resistance", the Ravager audit "+5% Crowd
    # Control Resistance" and "+10% Crowd Control Resistance". The stat is one
    # number, a duration cut of that many hundredths, so both mean the same.
    "crowd_control_resistance": ("{value:g} Crowd Control Resistance",
                                 "{value:g}% Crowd Control Resistance"),
    # THE OWNER'S MASOCHIST TREE EDIT OF 2026-12-21, whose switches and whose two values in words stand in
    # `VALUE_IN_WORDS`. The Breaking Point's "plus 0.5 per point" replaces "0.5 seconds longer per point".
    "overflow_nova_damage_per_fervour": "{value:g}% of your weapon damage for each Fervour",
    "aura_damage_per_shared_debuff": "{value:g}% of your weapon damage for each debuff",
    "health_cost_strike_damage_per_percent": "{value:g}% of your weapon damage for every 1%",
    "health_cost_takes_off_cooldowns_seconds": "{value:g} second is taken off the cooldown",
    "ultimate_fervour_shortfall_paid_from_health": "costs {value:g}% of your current health",
    "healing_overflow_barrier_cap_percent": "up to {value:g}% of your maximum health",
    "fervour_held_counts_twice_up_to": "the first {value:g} Fervour you hold count twice",
    "debuffs_copied_seconds": "for {value:g} seconds",
    "damage_to_bleeding_window": "plus {value:g} per point",
    "carnage_stack_seconds": "{value:g} second",
    "fervour_decay_grace_seconds": "{value:g} second",
    "cripple_and_weaken_spread_on_death_metres": "{value:g} metre",
    "minion_lifetime_renewed_every_seconds": "{value:g} second",
    # IRONBLOOD'S RULED "+2 flat HP Regen per second per point" (R26, slice D,
    # 2026-11-24), the first flat health_regen row; the percent form stays for
    # any node that writes the regeneration as a share.
    "health_regen": ("{value:g}%", "{value:g} flat HP Regen"),
    # CRUSHING PRESENCE'S RULED "+1 flat damage per point for every 1,000 Maximum
    # HP" (R1, slice D, 2026-11-24), the first flat attack_damage row.
    "attack_damage": ("{value:g}%", "{value:g} flat damage"),
    # WALKING FORTRESS'S RULED "+40 flat Maximum HP per point" (R25, slice D,
    # 2026-11-24). Iron Constitution's flat row states its value in words and is
    # in `VALUE_IN_WORDS`.
    "max_health": ("{value:g}%", "{value:g} flat Maximum HP"),
    # THE WAR CLASSES' FERVOUR, slice C of plan_death_and_war.md, 2026-11-24. Each
    # the whole phrase after its number, for the reason the Ravager's starting
    # node gives above: the Bulwark's and the Saboteur's sentences each hold
    # several 1s, and a bare "{value:g}" would let the rows satisfy each other.
    # AND RESOLVE UNDER FIRE'S "+1 Fervour generated from taking hits" and its
    # "an additional 10 Fervour", and SHIELD MASTERY'S "generates 3 Fervour"
    # (the War riders, 2026-11-25).
    "fervour_per_hit_taken": ("{value:g} for each hit you take", "{value:g} Fervour generated from taking hits",
                              "additional {value:g} Fervour"),
    "fervour_per_block": ("{value:g} for each block", "generates {value:g} Fervour"),
    "fervour_decay_out_of_combat_per_second": "{value:g} per second after",
    # AND BATTLE LUST'S "+1 Fervour gained per point" and RAZOR MIND'S "+2
    # Fervour per point" (the War riders, 2026-11-25): their forms are on
    # `fervour_per_critical_strike` above since the bundle 3 merge.
    "fervour_per_trap_placed": "{value:g} for each trap placed",
    "fervour_per_gadget_placed": "{value:g} for each gadget placed",
    # AND TRIPWIRE NETWORK'S "+1 Fervour per point when a trap is triggered"
    # (the Saboteur's rows, 2026-11-25).
    "fervour_per_trap_triggered": ("{value:g} each time a trap triggers", "+{value:g} Fervour per point when a trap"),
    "fervour_per_device_hit": "{value:g} for each blow one of them lands",
    # THE BERSERKER'S STATES, 2026-11-25. Wrath's and Frenzy's "Fervour drains
    # at 5 per second" and "at 8 per second"; Frenzy's "all melee hits generate
    # 2 additional Fervour"; Berserking's "+10% bonus damage per point".
    # AND TITAN'S GRIP'S "drain 4 additional Fervour per second" and STEELED
    # RESOLVE'S "drains 5 Fervour per second" (the War riders, 2026-11-25).
    "fervour_drain_per_second": ("drains at {value:g} per second", "drain {value:g} additional Fervour per second",
                                 "drains {value:g} Fervour per second",
                                 # AND WARMONGER'S "each enemy within melee range
                                 # drains 3 additional Fervour per second" (the
                                 # Fervour spends, 2026-11-25).
                                 "drains {value:g} additional Fervour per second"),
    "fervour_per_hit_dealt": "generate {value:g} additional Fervour",
    "berserking_damage_per_fervour": "{value:g}% bonus damage",
    # THE FERVOUR SPENDS, 2026-11-25. Iron Will's "draining 20 Fervour per block"
    # and "reduces the Fervour drain by 2"; Undying's "5% of your maximum HP per
    # 10 Fervour"; Cleave's "180 degree arc", "by 10 degrees", "costs 5
    # Fervour" and "generates 3 Fervour per point"; Blood Tithe's "Lose 5
    # Fervour" and "100 flat HP regenerated".
    "fervour_cost_per_negated_block": ("draining {value:g} Fervour per block", "reduces the Fervour drain by {value:g}"),
    "health_percent_per_ten_fervour_on_lethal_blow": "{value:g}% of your maximum HP per 10 Fervour",
    "strike_arc_at_least_degrees": ("{value:g} degree arc", "by {value:g} degrees"),
    "fervour_cost_per_extra_enemy_hit": "costs {value:g} Fervour",
    "fervour_per_extra_enemy_hit_paid": "generates {value:g} Fervour per point",
    "fervour_lost_to_regeneration": "Lose {value:g} Fervour",
    "regeneration_per_fervour_loss": "{value:g} flat HP regenerated",
    # RIPOSTE, VENGEFUL DISCHARGE AND CRIMSON TIDE, 2026-11-25: "draining 25
    # Fervour", "stuns the target for 1 second", "drains 10 Fervour per second",
    # "within 4 metres", and Crimson Tide's "a heal equal to 1% of your maximum
    # HP", which its "1% life leech" beside it would otherwise satisfy.
    "riposte_fervour_cost": "draining {value:g} Fervour",
    # SKULL SPLITTER, DEATHMARK AND BLOOD PRICE, 2026-11-25: "drain an additional
    # 3 Fervour per hit in exchange for applying a 2-second armor reduction of
    # 10% per point", "stacks up to 6 times instead of 4"; "apply a Deathmark for
    # 5 seconds", "costs 10 Fervour", "+3% increased damage per point"; "within 3
    # seconds deals bonus damage equal to 5% per point of your maximum Fervour".
    "crit_armor_removed_in_wrath": "armor reduction of {value:g}% per point",
    # VOLATILE MIXTURE, the owner's Saboteur tree edit of 2026-12-21: "leave a burning patch for 2 seconds".
    "trap_burning_patch_seconds": "a burning patch for {value:g} seconds",
    # THIN AIR, the Saboteur rework's slice (a), 2026-12-02: "enemies more than 10 metres away cannot target you".
    "cannot_be_targeted_beyond_metres_while_moving": "more than {value:g} metres away cannot target you",
    "crit_armor_fervour_cost": "drain an additional {value:g} Fervour",
    "crit_armor_stack_cap": ("up to {value:g} times", "instead of {value:g}"),
    "crit_armor_seconds": "{value:g}-second armor reduction",
    "deathmark_damage_taken_percent": "+{value:g}% increased damage per point",
    "deathmark_fervour_cost": "costs {value:g} Fervour",
    "deathmark_seconds": "Deathmark for {value:g} seconds",
    "blood_price_percent_of_maximum_fervour": "{value:g}% per point of your maximum Fervour",
    "blood_price_seconds": "within {value:g} seconds",
    "riposte_stun_seconds_at_maximum": "for {value:g} second",
    "retaliation_pulse_drain_per_second": "drains {value:g} Fervour per second",
    "retaliation_pulse_radius_metres": "within {value:g} metres",
    "health_percent_per_ten_fervour_spent": "heals you for {value:g}% of your maximum HP",
    # THE SABOTEUR'S FLAT FIGURES OF THE WAR TREES' WINDOW 2 (2026-11-28), as their sentences write them: Rapid
    # Deployment's "by 1 per point" and "Once every 15 seconds"; Reinforced Housing's "costs 15 Fervour, reduced by 1
    # Fervour per point"; Calculated Chaos's "drains 5 Fervour per second"; and Concealed's "stunned for 1 second".
    # SINCE THE SABOTEUR REWORK'S SLICE (b), 2026-12-03: Steady Power's "reserves 2 more Fervour", and Reinforced
    # Housing's "reserves 15 more Fervour once, reduced by 1 per point", where it cost 15.
    "gadget_empower_cost_less": "by {value:g} per point",
    "gadget_empower_free_every_seconds": "every {value:g} seconds",
    "gadget_extra_reserve": "reserves {value:g} more Fervour",
    "trap_reuse_fervour_cost": "reserves {value:g} more Fervour",
    "trap_reuse_fervour_cost_less": "reduced by {value:g} per point",
    "trap_unreserved_drain_per_second": "drains {value:g} Fervour per second",
    "trap_first_trigger_stun_seconds": "stunned for {value:g} second",
}

#: The stats "all resistances" names, in alphabetical order.
EVERY_RESISTANCE = [f"resistance_{kind}" for kind in
                    ("celestial", "chaos", "death", "demonic", "famine", "pestilence", "void", "war")]

#: Rows whose value the node states in WORDS instead of digits.
#:
#: THE ONLY WAY TO WRITE "NEVER" AS A NUMBER IS TO WRITE THE NUMBER. The
#: Reckoning reads "Health costs are never taken", which is a deferred share of
#: 100, and "the debt is cleared only by killing an enemy", which is a flag of 1.
#: Neither figure is in the sentence, so no search of the description can find
#: it, and refusing the row would leave the tree's last Blood Tithe keystone
#: unauthorable.
#:
#: THE EXEMPTION STILL CHECKS SOMETHING, AND THAT IS THE POINT OF ITS SHAPE. It
#: names the words that state the value AND the value those words mean, so a
#: workbook changed to defer half a cost, or a node reworded to take costs after
#: all, still fails. What it gives up is only the arithmetic tie between a digit
#: in the sheet and a digit in the sentence, because there is no digit.
#:
#: KEYED BY NODE AND STAT, so it exempts one row rather than a stat everywhere.
VALUE_IN_WORDS = {
    # THE MAW'S BELLY (2026-12-22). Rich Meat's rows are what comes ON TOP of the one meal every enemy eaten is, so each is
    # named by its rung; Fast Stomach's is what it takes off the 10 seconds.
    ("TheMaw_basic_spine_000", "meals_per_enemy_eaten"): ("stays in your belly as a meal", 1.0),
    ("TheMaw_keystone_spine_002", "meals_per_enemy_eaten", "target_rarity_is = 1"): ("becomes 2 separate meals", 1.0),
    ("TheMaw_keystone_spine_002", "meals_per_enemy_eaten", "target_rarity_is = 2"): ("a legendary 3", 2.0),
    ("TheMaw_keystone_spine_002", "meals_per_enemy_eaten", "target_rarity_is = 3"): ("a herald 5", 4.0),
    ("TheMaw_capstone_50", "meal_seconds"): ("3 seconds instead of 10", -7.0),
    ("TheMaw_capstone_50", "meals_digest_twice"): ("happens twice", 1.0),
    ("TheMaw_capstone_100", "ultimate_digests_every_meal"): ("first digests every meal in your belly at once", 1.0),
    ("TheMaw_keystone_spine_003", "pulled_enemies_are_eaten_seconds"): ("a single pull counts for 1 second", 1.0),
    ("TheMaw_keystone_a_kC", "enemies_eaten_per_skills_ready"): ("every fifth enemy you eat", 5.0),
    ("TheMaw_keystone_d_kB", "walks_through_enemies"): ("you pass through enemies", 1.0),
    ("TheMaw_keystone_d_kB", "movement_speed_reduction_suppressed"): ("nothing can lower your movement speed", 1.0),
    ("TheMaw_capstone_100", "full_fervour_bite_weapon_damage"): ("1,000% of your weapon damage", 1000.0),
    ("TheMaw_capstone_100", "hit_damage_swallowed_percent"): ("half of the damage of each hit you take", 50.0),
    # THE SINGULARITY'S SWITCH, its tree's stage 2 (2026-12-22).
    # THE AVATAR OF MADNESS' TWO SWITCHES, 2026-12-22.
    ("AvatarofMadness_keystone_spine_001", "boss_gains_madness_stacks"): ("it gains a stack instead", 1.0),
    ("AvatarofMadness_keystone_spine_002", "blows_between_enemies_are_your_kills"): ("counts as your kill", 1.0),
    ("AvatarofMadness_keystone_a_kB", "madness_end_returns_damage_percent"): ("half of the damage its own blows dealt", 50.0),
    ("AvatarofMadness_keystone_d_kA", "mad_enemies_do_not_attack_you"): ("mad enemies do not attack you", 1.0),
    ("AvatarofMadness_capstone_100", "mad_enemies_strike_themselves"): ("mad enemies strike themselves", 1.0),
    ("AvatarofMadness_keystone_spine_003", "madness_at_full_fervour_also_maddens_nearest"): (
        "also reaches the two nearest enemies", 2.0),
    ("AvatarofMadness_capstone_25", "first_hit_maddens_the_strongest"): ("always goes mad", 1.0),
    ("AvatarofMadness_keystone_c_kC", "hit_turns_fear_into_madness"): ("its fear becomes madness", 1.0),
    ("Singularity_keystone_c_kB", "lone_enemy_counts_as_a_crowd"): ("counts as having at least 4 other enemies", 1.0),
    ("Singularity_keystone_d_kA", "cannot_be_moved"): ("you cannot be pulled, pushed or knocked down", 1.0),
    ("Singularity_capstone_25", "pulls_go_to_the_strongest"): ("your pulls go toward the strongest enemy", 1.0),
    ("Singularity_capstone_100", "pulls_push_away"): ("your pulls push enemies away instead", 1.0),
    # AND ITS STAGE 3 (2026-12-22): Black Star's switch, and Heavy Centre's half a point of damage for each per cent of the
    # way from the edge to the centre, which is the sentence's 50% at the middle.
    ("Singularity_capstone_200", "area_skills_half_as_wide"): ("your area skills strike half as wide", 1.0),
    ("Singularity_capstone_200", "hits_pass_on_to_neighbours"): ("also strikes every other enemy within 2 metres of it", 1.0),
    ("Singularity_keystone_a_kC", "controls_pass_on_to_neighbours"): ("suffers the same", 1.0),
    ("Singularity_keystone_b_kA", "attack_damage"): ("50% more in the middle", 0.5),
    ("Singularity_keystone_b_kA", "spell_damage"): ("50% more in the middle", 0.5),
    # GRAVE COLD: "Every hit your minions land inflicts Necrosis", a minion chance of 100. Until 2026-12-06 it was an
    # `apply_status` row on `minion_hit` (the Death trees' slice C6d1); the owner moved it onto the minion's own chance:
    # "oh, yeah those should be moved to minion chance".
    ("Necromancer_keystone_spine_002", "minion_necrosis_chance"): ("every hit your minions land inflicts necrosis", 100.0),
    # THE SABOTEUR'S SWITCHES OF THE WAR TREES' WINDOW 2 (2026-11-28), flags at 1, each a clause that switches a rule on:
    # Calculated Risk's evasion "permanently set to 0%" (removed, 1); Jury Rigged's "cannot be destroyed"; Coordinated
    # Strike's 4-point "triggers for all active gadgets"; Power Surge's charge; Precision Placement's one trap; and The
    # Last Surprise's blow.
    ("Saboteur_basic_gadget_mid_005", "evasion"): ("your evasion chance is permanently set to 0%", 1.0),
    # AND FOR THE HORDE'S "You have no energy shield" (removed, 1), the owner's Ritualist tree edit of 2026-12-20.
    ("Ritualist_capstone_50", "max_energy_shield"): ("you have no energy shield", 1.0),
    # And its "equal to half the maximum Energy Shield", half a point of Fervour a point of that shield.
    ("Ritualist_capstone_50", "class_resource"): ("equal to half the maximum energy shield", 0.5),
    # AND HIVE MIND'S "each one replicates your auras", a flag of 1, the same edit.
    ("Ritualist_keystone_a_kB", "minions_replicate_your_auras"): ("each one replicates your auras", 1.0),
    ("Ritualist_keystone_a_kA", "minion_death_takes_nearest_enemy"):
        ("it possesses the nearest non boss enemy", 1.0),
    ("Saboteur_basic_gadget_mid_007", "gadget_survives_lethal_once"): ("it stays at 1 hp instead", 1.0),
    ("Saboteur_basic_gadget_deep_002", "coordinated_strike_all_gadgets"): ("all your gadgets do", 1.0),
    # THE OWNER'S SABOTEUR TREE EDIT (2026-12-21), three flags: Mechanical Familiar, Field Engineer and Combat Engineer.
    ("Saboteur_keystone_gadget_deep_001", "gadgets_evade_with_your_evasion"):
        ("your gadgets evade hits with your own evasion chance", 1.0),
    ("Saboteur_basic_gadget_stem_001", "gadget_skills_never_wait"): ("while you are using another skill", 1.0),
    ("Saboteur_basic_gadget_deep_001", "gadget_shots_pass_through_walls"): ("shots pass through walls", 1.0),
    ("Saboteur_basic_gadget_sus_003", "gadget_power_surge"): ("your gadgets build a charge over time", 1.0),
    ("Saboteur_keystone_trap_ql", "trap_most_active"): ("only one trap you placed can stand at a time", 1.0),
    ("Saboteur_keystone_trap_deep_001", "trap_last_surprise"): ("when your last active trap is triggered", 1.0),
    # THE WAR TREES' ENGINE SLICES E1 TO E3 (2026-11-27): flags at 1, each a clause that switches a rule on, and
    # Bloodied's "tripled", a More of 200.
    ("Bulwark_keystone_jg_t1", "immune_to_crowd_control"): ("you are immune to crowd control", 1.0),
    ("Berserker_twoh_ks_002", "berserking_spends_half"): ("spends half your fervour", 1.0),
    ("Berserker_trunk_012", "berserking_on_every_melee_hit"): ("berserking triggers on every melee hit", 1.0),
    ("Berserker_trunk_012", "class_resource_generation"): ("your fervour generation is tripled", 200.0),
    ("Berserker_crit_ks_002", "crit_chance_past_cap_to_multiplier"):
        ("converted to critical strike multiplier at a 2:1 ratio", 1.0),
    ("Bulwark_basic_jg_t3_002", "combat_seconds_fall_slower"): ("lost 50% slower", 1.0),
    ("Berserker_dw_ks_001", "melee_arc_full_circle"): ("spinning attack hitting all enemies", 1.0),
    ("Berserker_dw_ks_001", "fervour_per_enemy_hit"): ("each enemy hit generates 3 fervour", 3.0),
    # THE NECROMANCER'S REMAINS, the Death finish's slice D (2026-11-26): six flags at 1, each a clause that switches a
    # mechanism on. Bone Fuse's "Dead creatures leave remains"; Mantle of Bone's "Your weapon skills that land on remains
    # detonate them"; Plague Pit's "pass every ailment"; the Abomination's "their remains combine into an Abomination";
    # and the Bone Colossus's two, the giant and the remains it is fed. AND FESTERING'S, which detonates remains by itself
    # since the owner's tree edit of 2026-12-21.
    ("Necromancer_basic_os_stem0", "remains_left"): ("dead creatures leave remains", 1.0),
    ("Necromancer_basic_os_a0", "weapon_skills_detonate_remains"): ("land on remains detonate them", 1.0),
    ("Necromancer_keystone_os_kC", "detonated_remains_pass_ailments"): ("pass every ailment", 1.0),
    ("Necromancer_capstone_200", "abomination_rises"): ("combine into an abomination", 1.0),
    ("Necromancer_capstone_25", "bone_colossus"): ("one giant", 1.0),
    ("Necromancer_capstone_25", "remains_left"): ("dead creatures leave remains", 1.0),
    ("Necromancer_basic_os_c0", "weapon_skills_detonate_remains"):
        ("your weapon skills that land on remains detonate them", 1.0),
    # AND THREE MORE OF THAT EDIT: Grave Robber's and Bound Bones' switches, and Bone Knit's share of maximum health, whose
    # row pays 0.01 for every 4 of it.
    ("Necromancer_keystone_os_kB", "minion_on_remains_takes_rarity"):
        ("have that rarity's size and extra health and damage", 1.0),
    ("Necromancer_capstone_100", "minion_hits_divided_among_minions"): ("is divided among all your minions", 1.0),
    ("Necromancer_basic_gr_b2", "health_regen"): ("0.25% of your maximum health each second per point", 0.01),
    # THE SECOND AND FOURTH SOUL COLLECTOR VOWS' CLAUSES, the Death trees' slice
    # C3d (2026-11-25): "fire one extra projectile" is 1, and "your skill
    # cooldowns recover twice as fast" is 100 on the rate.
    ("SoulCollector_capstone_50", "projectile_count"): ("fire one extra projectile", 1.0),
    # SOUL BARRAGE AND TWIN STEP, the Death trees' slice C6a (2026-11-25): "+1
    # projectile for every 10 Fervour held" is 1, scaled by every 10 held; "Your
    # movement skill has one more charge" is 1.
    ("SoulCollector_capstone_200", "projectile_count"): ("+1 projectile for every 10 fervour held", 1.0),
    ("Shadow_keystone_c_kC", "skill_charges_bonus"): ("one more charge", 1.0),
    ("SoulCollector_capstone_200", "cooldowns_recover_faster_percent"): ("recover twice as fast", 100.0),
    # REAPER'S EDGE, the Death trees' slice C4d1 (2026-11-25): "those kills give
    # double Fervour" is 100% more on the kill's payment.
    ("SoulCollector_capstone_100", "fervour_per_kill"): ("give double fervour", 100.0),
    # AND WHAT AN ENEMY EATEN PAYS, since a Maw's eating can be that kill (2026-12-22).
    ("SoulCollector_capstone_100", "fervour_per_enemy_eaten"): ("give double fervour", 100.0),
    # WEARER OF THE DEAD, the Death trees' slice C4d3 (2026-11-25): "gives you its
    # modifiers" states each worn modifier's own figure, read off the enemy
    # modifier it copies: Titanic Resolve's 50% more health, Overpowered's crit
    # chance of 100, Bloodthirsty's 10% leech and Unyielding's 100 crowd control
    # resistance. RELENTLESS IS A FLAG SINCE 2026-12-16: the row lent
    # `health_regen` flat 2, which a player reads as 2 health a second, while
    # this comment called it 2% of maximum health. Ruled that day that a
    # borrowed modifier does for the player what it did for the creature, so the
    # row holds `relentless_regeneration_held` at 1 and the engine reads the
    # creature's own share of maximum health.
    ("SoulCollector_capstone_200", "max_health"): ("gives you its modifiers", 50.0),
    ("SoulCollector_capstone_200", "crit_chance"): ("gives you its modifiers", 100.0),
    ("SoulCollector_capstone_200", "life_leech"): ("gives you its modifiers", 10.0),
    ("SoulCollector_capstone_200", "crowd_control_resistance"): ("gives you its modifiers", 100.0),
    ("SoulCollector_capstone_200", "relentless_regeneration_held"): ("gives you its modifiers", 1.0),
    # OPENING STRIKE, the Death trees' slice C6b1 (2026-11-25): "is a critical
    # strike" is a crit chance of 100, held under the ceiling, as Overpowered's is.
    ("Shadow_capstone_25", "crit_chance"): ("is a critical strike", 100.0),
    # AND THE THIRD VOW'S, "your skills cost no mana", a removal of one as the
    # Ritualist's Ritual Focus writes it.
    ("SoulCollector_capstone_100", "mana_cost"): ("cost no mana", 1.0),
    # REAPER'S DUE AND HUNTING GROUND, the Death trees' slice C6b3 (2026-11-25):
    # "Fervour does not decay" and "your Fervour does not drain", each a removal
    # of the kill decay while its condition holds.
    # AND OF THE THREE OTHER KINDS OF DECAY SINCE 2026-12-21, as the coordinating session ruled for every sentence that
    # speaks of decay in general (`test_apply_fervour_decay_rows.py`).
    ("SoulCollector_capstone_25", "fervour_kill_decay_per_second"): ("fervour does not decay", 1.0),
    ("SoulCollector_capstone_25", "fervour_decay_per_second"): ("fervour does not decay", 1.0),
    ("SoulCollector_capstone_25", "fervour_decay_out_of_combat_per_second"): ("fervour does not decay", 1.0),
    ("SoulCollector_capstone_25", "fervour_move_decay_per_second"): ("fervour does not decay", 1.0),
    # AND OF THE MAW'S HUNGER, the fifth kind (2026-12-22).
    ("SoulCollector_capstone_25", "fervour_hunger_decay_per_second"): ("fervour does not decay", 1.0),
    # USED TO POISON'S EIGHT ROWS, one for each damage type's resistance.
    **{("TheMaw_basic_b_c1", stat): ("+2 to all resistances", 2.0) for stat in EVERY_RESISTANCE},
    ("TheMaw_basic_spine_009", "fervour_hunger_decay_per_second"): ("hunger takes 0.1 less fervour per second", -0.1),
    ("Shadow_keystone_spine_002", "fervour_kill_decay_per_second"): ("your fervour does not drain", 1.0),
    # DEATH SENTENCE'S BOSS HALF, the Death trees' slice C1 (2026-11-25):
    # "Bosses take double damage from you below 15%" is 100% more, in a word.
    ("Shadow_capstone_200", "attack_damage", "target_health_below"):
        ("double damage", 100.0),
    ("Shadow_capstone_200", "spell_damage", "target_health_below"):
        ("double damage", 100.0),

    # THE BULWARK'S SECOND OATH, slice D, 2026-11-24: Iron Aegis' "Your Block
    # Chance is doubled ...", a More of 100 stated as "doubled". Titan's Blood's
    # "Your HP regeneration is doubled" was the other until the owner's Bulwark
    # tree edit of 2026-12-21 gave it maximum health in steps, stated in digits.
    ("Bulwark_capstone_50", "block_chance"): ("is doubled", 100.0),
    # THE BULWARK'S FIRST OATH'S SHIELD OATH, the same edit: "Your Block Chance is
    # doubled. Each block removes half as much of the hit as it otherwise would",
    # a More of 100 and a More of -50 on what a block removes.
    ("Bulwark_capstone_25", "block_chance"): ("is doubled", 100.0),
    ("Bulwark_capstone_25", "block_damage_reduction"): ("removes half as much", -50.0),
    # BATTLE SCARS, the same edit: "out of combat, your Fervour decays at 2.5 per second rather than 5" is the
    # Fervour node's 5 a second less 2.5, so the sentence states the result and the row the change.
    ("Bulwark_basic_trunk_005", "fervour_decay_out_of_combat_per_second"): ("decays at 2.5 per second rather than 5",
                                                                           -2.5),
    # VITAL STRIKES, the Berserker's First Oath, slice D, 2026-11-24: "all
    # incoming damage is reduced by your current life leech percentage" is 1
    # damage reduction for every 1% of leech, the 1 stated by "percentage".
    ("Berserker_capstone_25", "damage_reduction"): ("reduced by your current life leech percentage", 1.0),
    # THE BERSERKER'S STATES, 2026-11-25: the two flags a full pool begins its
    # state by, each 1, stated as "enter a state of Wrath" and "of Frenzy".
    ("Berserker_twoh_001", "wrath_on_full_fervour"): ("enter a state of wrath", 1.0),
    ("Berserker_dw_001", "frenzy_on_full_fervour"): ("enter a state of frenzy", 1.0),
    # THE WAR RIDERS, 2026-11-25. Immovable's "your Fervour generation from
    # taking hits is doubled", a More of 100; and Steeled Resolve's "At 6 points:
    # Reduces the drain rate to 2 Fervour per second", 3 less than the 5, on a
    # row with no condition (its other drain row is under the 50 Fervour one).
    ("Bulwark_basic_jg_t1_001", "fervour_per_hit_taken"): ("is doubled", 100.0),
    ("Bulwark_basic_trunk_009", "fervour_drain_per_second", "", "flat"): ("reduces the drain rate to 2", -3.0),
    # Battle Cry's "Reduce your passive Fervour loss by 0.2 per point" (the War trees' data rows, 2026-11-27): 0.2 less
    # of the decay out of combat, the Berserker's own, and since 2026-12-21 of each other class's.
    ("Berserker_trunk_007", "fervour_decay_out_of_combat_per_second"): ("reduce your passive fervour loss by 0.2", -0.2),
    ("Berserker_trunk_007", "fervour_decay_per_second"): ("reduce your passive fervour loss by 0.2", -0.2),
    ("Berserker_trunk_007", "fervour_kill_decay_per_second"): ("reduce your passive fervour loss by 0.2", -0.2),
    ("Berserker_trunk_007", "fervour_move_decay_per_second"): ("reduce your passive fervour loss by 0.2", -0.2),
    ("Berserker_trunk_007", "fervour_hunger_decay_per_second"): ("reduce your passive fervour loss by 0.2", -0.2),
    # Indomitable's "+2% of your total Block Chance is added as flat damage reduction" (the same): 0.02 for each 1%.
    ("Bulwark_basic_ic_final_001", "damage_reduction"): ("2% of your total block chance", 0.02),
    # Overkill's "lasts 2 seconds" (the same): the window of the overflow stacks, whose stat is named for the attack
    # speed node that first read it.
    ("Saboteur_basic_trunk_002", "fervour_overflow_attack_speed_seconds"): ("lasts 2 seconds", 2.0),
    # JUGGERNAUT (engine slice E1, 2026-11-27): "At 5 points: You cannot be staggered, stunned, or knocked back while
    # above 50% Fervour", three flags of 1, each named by its own word.
    ("Berserker_twoh_010", "immune_to_stagger"): ("cannot be staggered", 1.0),
    # VITAL STRIKE, R13: "your critical melee strikes generate 1 additional Fervour per point".
    ("Berserker_leech_003", "fervour_per_critical_strike"): ("generate 1 additional fervour", 1.0),
    # RELENTLESS (the same slice): "every melee hit that does not crit still generates +1 Fervour per point".
    ("Berserker_dw_005", "fervour_per_hit_dealt"): ("still generates +1 fervour", 1.0),
    # SANGUINE (the same slice): "your Fervour generation on the next hit is increased by 1 per point", a stack.
    ("Berserker_leech_005", "fervour_per_hit_dealt"): ("is increased by 1 per point", 1.0),
    # IRON MIND (the same slice): "+15% crowd control duration reduction per point", which is what
    # `crowd_control_resistance` does: it shortens a crowd control effect, at 100 entirely.
    ("Bulwark_basic_jg_t1_002", "crowd_control_resistance"): ("15% crowd control duration reduction", 15.0),
    # UNBROKEN AND UNDYING RAGE (the same slice): "You cannot be stunned" and "cannot be reduced by enemy
    # resistances", each a flag of 1.
    ("Bulwark_keystone_trunk_001", "immune_to_stun"): ("cannot be stunned", 1.0),
    ("Bulwark_basic_tw_final_001", "retaliation_cannot_be_mitigated"): ("cannot be reduced by enemy resistances", 1.0),
    # AND UNDYING RAGE'S "retaliation damage is doubled" below 25%, a More of 100.
    ("Bulwark_basic_tw_final_001", "retaliation", "health_below", "more"): ("is doubled", 100.0),
    ("Berserker_twoh_010", "immune_to_stun"): ("stunned", 1.0),
    ("Berserker_twoh_010", "knockback_suppressed"): ("knocked back", 1.0),
    # THE FERVOUR SPENDS, 2026-11-25. Iron Will's "negate all damage from that
    # hit", a negation chance of 100. Blood Tithe's "At 6 points: The Fervour
    # cost is reduced to 1 per 150 HP regenerated": 4 less than the 5 and 50 more
    # than the 100, each from 6 points -- keyed by the threshold as well, since
    # each stat's two rows differ in nothing else.
    ("Bulwark_basic_ic_resolve_001", "block_negation_chance"): ("negate all damage", 100.0),
    # VENGEFUL DISCHARGE'S "At 5 points: this also applies Bleed", a flag; and
    # CRIMSON TIDE'S "Life leech is applied instantly", 1,100 on a payout rate
    # of 100, which pays within the next quarter-second step (2026-11-25).
    ("Bulwark_basic_tw_resolve_001", "retaliation_pulse_applies_bleed"): ("also applies bleed", 1.0),
    ("Berserker_leech_001", "leech_payout_rate"): ("applied instantly", 1100.0),
    # DURABLE MODIFICATIONS' "doubled while above 50%" from 4 points, 6% a point,
    # the ruling on question 4 (the Saboteur's rows, 2026-11-25); its two 3% rows
    # are checked by their digits.
    ("Saboteur_basic_trunk_014", "damage_reduction", "class_resource_above", "more", "4"): ("doubled", 6.0),
    # DEATHMARK'S "costs 10 Fervour, reduced by 1 per point": the -1 a point
    # beside the 10 once (2026-11-25).
    ("Berserker_crit_004", "deathmark_fervour_cost", "", "flat", "0"): ("reduced by 1 per point", -1.0),
    # THE SABOTEUR'S TRAP TIMING, 2026-11-25 (the C1 plan): Delayed Fuse's "a 1 second additional
    # arming delay", one second, and its "cannot be accidentally triggered ...
    # during the arming period", a flag. Both stand further down.
    # THE OWNER'S BERSERKER TREE EDIT (2026-12-21). VITAL STRIKES' "is always a critical strike", a flag.
    ("Berserker_capstone_25", "every_blow_is_critical"): ("is always a critical strike", 1.0),
    # UNSTOPPABLE'S "one for every 25 maximum Fervour you have": one attack for each step of its scale.
    ("Berserker_capstone_50", "attacks_counted_at_full_fervour"): ("one for every", 1.0),
    # IRON WILL'S "you cannot be stunned", a flag.
    ("Berserker_leech_002", "immune_to_stun"): ("you cannot be stunned", 1.0),
    # CRIMSON PACT: leech removed from every blow that is not critical, and "twice as much" on one that is, a More of 100.
    ("Berserker_capstone_100", "life_leech", "blow_was_not_critical"): ("only your critical strikes leech life", 1.0),
    ("Berserker_capstone_100", "life_leech", "blow_was_critical"): ("they leech twice as much", 100.0),
    # ETERNAL HUNGER: leech "doubled", a More of 100; "applied instantly", the rate Crimson Tide's 5-point part gives;
    # and "You cannot recover life in any other way", a flag.
    ("Berserker_capstone_200", "life_leech"): ("your life leech is doubled", 100.0),
    ("Berserker_capstone_200", "leech_payout_rate"): ("applied instantly", 1100.0),
    ("Berserker_capstone_200", "health_recovered_only_from_leech"): ("you cannot recover life in any other way", 1.0),
    # RAGNAROK'S "Your maximum Fervour is doubled", a More of 100 under "Two-handed weapons only" (V2a, 2026-11-25).
    ("Berserker_capstone_200", "class_resource"): ("maximum fervour is doubled", 100.0),
    # OPPORTUNIST, the Berserker's First Oath (V2a, 2026-11-25): "Entering Frenzy immediately resets the cooldown of
    # your movement skill", a `cooldown_reset_movement` action whose value is its chance, 100 being always. An action
    # row names no stat, so the key's stat is empty. KEYED BY ITS EMPTY CONDITION TOO since V2b gave the node a second
    # action row, Warlord's, under `class_resource_above`, whose 15% is stated in digits.
    ("Berserker_capstone_25", "", ""): ("immediately resets the cooldown of your movement skill", 100.0),
    # SPITEFUL GUARD, the Bulwark's Third Oath (V2b, 2026-11-25): "Blocked damage is stored and added to your next
    # retaliation hit", a flag.
    ("Bulwark_capstone_100", "blocked_damage_added_to_next_retaliation"):
        ("blocked damage is stored and added to your next retaliation hit", 1.0),
    # THE UNBREAKABLE WALL, the Bulwark's Final Oath (the owner's ruling of 2026-11-25): "Every block negates the
    # whole hit.", a flag.
    ("Bulwark_capstone_200", "every_block_negates"): ("every block negates the whole hit", 1.0),
    # RAGNAROK, the Berserker's Final Oath, 2026-11-25: "Wrath no longer drains Fervour passively", the drain removed.
    ("Berserker_capstone_200", "fervour_drain_per_second"): ("no longer drains fervour", 1.0),
    # COLOSSUS ETERNAL, the Bulwark's Final Oath (R17), 2026-11-25: "the healing you receive are doubled", a More of
    # 100 on healing received, which regeneration and leech already pass through.
    ("Bulwark_capstone_200", "healing_received"): ("the healing you receive are doubled", 100.0),
    # AND ITS "your increases to Maximum HP count twice", a flag (V3b, 2026-11-25).
    ("Bulwark_capstone_200", "max_health_increases_count_twice"): ("your increases to maximum hp count twice", 1.0),
    # BAITED, the Saboteur's First Oath (V4a, 2026-11-25): an action row, keyed by its empty stat and condition. Its
    # value is the taunt's seconds. (Trail of Wire's row, the Second Oath's, leaves a copy that lasts its value in seconds
    # since the owner's edit of 2026-12-21, and `ACTION_VALUE_FORMS` has the words.)
    ("Saboteur_capstone_25", "", ""): ("for 4 seconds", 4.0),
    # COUNTERFIRE AND MAGNUM OPUS, the Saboteur's Third and Final Oaths (V4b, 2026-11-25): Counterfire's value is 100%
    # of a gadget's shot, which the sentence says as "a gadget fires at it"; Magnum Opus is a flag.
    ("Saboteur_capstone_100", "", ""): ("a gadget fires at it", 100.0),
    ("Saboteur_capstone_200", "eldest_gadget_casts_every_skill"): ("uses every skill you use", 1.0),
    # THE FIFTH SLICE'S FIRST HALF (V5a, 2026-11-25): Creeping Mines' speed and reach, Lightning Rod's 3% for each
    # device, and the Final Oath's two action rows, keyed by their option: Where They Fall's copy lasts 4 seconds, and
    # Crossfire repeats at 10%.
    ("Saboteur_capstone_100", "trap_creep_metres_per_second"): ("at 3 metres a second", 3.0),
    ("Saboteur_capstone_100", "trap_creep_reach_metres"): ("within 10 metres of them", 10.0),
    ("Saboteur_capstone_25", "blow_to_device_chance_per_device"): ("a 3% chance for each trap and gadget", 3.0),
    ("Saboteur_capstone_200", "option 1", ""): ("lasts 4 seconds", 4.0),
    ("Saboteur_capstone_200", "option 3", ""): ("at 10% of its damage", 10.0),
    # SCRAP MINES (V5b1, 2026-11-25): two action rows, "at double damage", which is 200%.
    ("Saboteur_capstone_50", "option 2", ""): ("at double damage", 200.0),
    # CAT'S CRADLE (V5b2, 2026-11-25): its reach, its pin and the seconds an enemy waits before it is pinned again.
    ("Saboteur_capstone_50", "device_wire_reach_metres"): ("every other one within 10 metres", 10.0),
    ("Saboteur_capstone_50", "device_wire_pin_seconds"): ("pinned for 1 second", 1.0),
    ("Saboteur_capstone_50", "device_wire_repin_seconds"): ("no more than once every 4 seconds", 4.0),
    # TITANFALL (2026-11-25): an action row, keyed by its empty stat and condition; its value is the seconds it cannot
    # be killed.
    ("Bulwark_keystone_jg_final", "", ""): ("you cannot be killed for 2 seconds", 2.0),
    # BOLTED TOGETHER (V5c, 2026-11-25): its reach and its "more" for each gadget.
    ("Saboteur_capstone_100", "gadget_bolt_reach_metres"): ("within 4 metres of another of yours", 4.0),
    ("Saboteur_capstone_100", "bolted_more_percent_per_gadget"): ("10% more damage for each gadget in it", 10.0),
    # WALKING ARSENAL (V5b3, 2026-11-25): how near the player its gadgets stay.
    ("Saboteur_capstone_25", "gadget_follow_within_metres"): ("staying within 8 metres of you", 8.0),
    ("Saboteur_basic_trap_ql_003", "trap_arming_seconds_added"): ("1 second additional arming delay", 1.0),
    ("Saboteur_basic_trap_ql_003", "traps_not_set_off_while_arming"): ("cannot be accidentally triggered", 1.0),
    ("Bulwark_basic_jg_resolve_001", "fervour_lost_to_regeneration", "", "flat", "6"): ("reduced to 1 per 150", -4.0),
    ("Bulwark_basic_jg_resolve_001", "regeneration_per_fervour_loss", "", "flat", "6"): ("reduced to 1 per 150", 50.0),
    # IRON CONSTITUTION, slice D, 2026-11-24: "At 5 points: Gain HP equal to 10%
    # of your Armor value" is 1 maximum health for every 10 armour, a share of
    # another stat. Its other max_health row, "+2% Maximum HP per point", is an
    # increase stated in digits, so the key carries the bucket.
    ("Bulwark_basic_trunk_002", "max_health", "", "flat"): ("10% of your armor", 1.0),
    # AND THE COUNT OF MINIONS BEHIND THE VEIL ASKS FOR. Issue #1515. The node
    # reads "while you have three or more minions", so the sheet's 3 has no
    # digit to match in the sentence. Its OTHER row needs no entry: the same
    # sentence says "within 10 metres", and 10 is written as a number there.
    ("Ritualist_keystone_spine_002", "minions_draw_nearby_enemies_minimum"):
        ("three or more", 3.0),

    ("Masochist_keystone_bt_kA", "deferred_health_cost_share"):
        ("never taken", 100.0),
    # THE PHRASE LOST THE WORD "ONLY" ON 2026-09-01, ISSUE #1122, and the
    # exemption had to move with it. The Reckoning claimed a kill was the
    # sole way out while Rock Bottom clears the same debt another way, so a
    # player holding both could not predict what happened. The stat is still
    # a flag of 1 and still stated in words; only the words changed.
    ("Masochist_keystone_bt_kA", "health_debt_cleared_only_by_a_kill"):
        ("cleared by killing an enemy and never by time", 1.0),

    # THE OWNER'S MASOCHIST TREE EDIT OF 2026-12-21: five switches, each a flag of 1 under a sentence that states a rule,
    # and Deficit's own switch beside its "Half of every health cost", which is 50. Flesh Craver's "a quarter" is 25.
    ("Masochist_keystone_spine_003", "retaliation_strikes_as_your_own_hits"):
        ("your retaliation can critically strike and applies your ailments", 1.0),
    ("Masochist_keystone_fc_kB", "leech_restored_harms_enemies_near"):
        ("takes damage equal to the health your life leech restored in that second", 1.0),
    ("Masochist_keystone_fl_kC", "damage_over_time_dealt_at_once_when_it_would_kill"):
        ("all that damage is dealt at once", 1.0),
    ("Masochist_capstone_25", "debuff_spent_on_a_big_hit"):
        ("removes the oldest one and deals a third less damage", 1.0),
    ("Masochist_capstone_100", "health_owed_counts_as_missing"):
        ("health you owe counts as missing", 1.0),
    ("Masochist_capstone_100", "deferred_health_cost_share"):
        ("half of every health cost is owed", 50.0),
    ("Masochist_keystone_fc_kC", "melee_hits_return_damage_taken_percent"):
        ("a quarter of the health enemy hits took from you", 25.0),

    # AND THE RAVAGER'S `No Ground Given`, WHOSE SENTENCE STATES TWO DISTANCES
    # AND ITS ROW'S VALUE IS NEITHER OF THEM. Issue #1515. It reads "Your
    # Fervour does not decay while an enemy is within 8 metres of you, rather
    # than 4" -- so the 8 is the total a character holding it ends up with and
    # the 4 is what the starting node already grants. The row grants 4 MORE,
    # because two flat rows on one stat sum, and that increment appears in the
    # sentence as neither digit.
    #
    # WHAT THIS EXEMPTION STILL CHECKS is the pair of distances in the words, so
    # a reword that changed either one fails here. WHAT IT DOES NOT CHECK is the
    # arithmetic tying the row's 4 to the sentence's 8, and that is checked
    # instead by `Cataclysm.Passives.NoGroundGivenWidensTheRadiusToEight`, which
    # reads the total off a real Ravager holding both nodes. Neither check alone
    # is enough and the pair is why the increment is authorable at all.

    # AND GRINDING HALT, WHICH IS NOT STRICTLY A VALUE IN WORDS AND IS HERE
    # ANYWAY. Issue #1515. Its sentence has the digit -- "grants you 1 Fervour
    # per second" -- but `VALUE_FORMS` is keyed by STAT, and
    # `fervour_per_enemy_in_reach` is shared with the starting node, whose form
    # is "{value:g} per second for every enemy". Grinding Halt says it the other
    # way round, so that form cannot find its number.
    #
    # THE EXEMPTION STILL CHECKS BOTH HALVES: the phrase must appear, and the
    # row's value must be the 1 it states. A reword dropping the clause fails, and
    # so does a workbook changed away from 1. What it gives up is only that the
    # match is done by a per-node phrase rather than by the per-stat form.
    ("Ravager_keystone_c_kC", "fervour_per_enemy_in_reach"):
        ("grants you 1 fervour per second", 1.0),
    # AND THE NODE THAT TURNS DAMAGE TAKEN INTO BLEEDING. Issue #985. Another
    # flag of 1 whose sentence states a rule rather than a magnitude: "When you
    # drop below 50% health, damage that would reach your health, except damage
    # over time, becomes Bleeding over 5 seconds."
    #
    # THE DIGITS IN THAT SENTENCE BELONG TO OTHER THINGS, which is why none of
    # them can stand in for this row. 50 is the health threshold, 5 is how long
    # the Bleeding lasts, and the node's own magnitude -- "plus 0.5 per point" --
    # is a SECOND row on `damage_to_bleeding_window`, which the ordinary check
    # below matches against that 0.5 with no exemption at all.
    ("Masochist_basic_ll_b1", "damage_to_bleeding_on_low_health"):
        ("becomes bleeding over 5 seconds", 1.0),

    # AND WATER TO BLOOD, which trades the mana pool away. Issue #1067.
    # "You no longer have a mana pool" is a rule, not a magnitude, and the
    # only digit in that whole option description is the 1 nobody wrote --
    # a flag, like the four above.
    ("Masochist_capstone_25", "mana_pool_becomes_health"):
        ("no longer have a mana pool", 1.0),

    # THE EDGE'S SECOND CLAUSE, which is a rule and not a magnitude. Issue #1026.
    # "While at or below 20% health you take 25% less damage and healing does not
    # remove your Fervour." The flag row is a 1 meaning "on", and both digits in
    # that sentence belong to the other clause: 20 is the health threshold and 25
    # is the damage the first row removes. A FLAG RATHER THAN A 99% REDUCTION,
    # because the pipeline clamps a Less multiplier at -99 on purpose, so none
    # can take a stat to zero.
    ("Masochist_keystone_ll_kA", "fervour_loss_suppressed"):
        ("healing does not remove your fervour", 1.0),

    # THE FINAL VOW'S THIRD OPTION, VESSEL UNBROKEN. Issue #1039. "Debuffs on
    # you deal no damage at all, and each one grants 5% more damage and 5
    # Fervour per second." A flag of 1, and a rule rather than a magnitude: the
    # only way to write "no damage at all" as a multiplier would be -100, and
    # `UCataclysmStatPipeline::LessMultiplierFloor` clamps a Less multiplier to
    # -99 on purpose, so the sentence cannot be delivered that way at all.
    #
    # BOTH DIGITS IN THAT SENTENCE BELONG TO THE OTHER TWO CLAUSES, which is why
    # none of them can stand in for this row: the two 5s are the damage each
    # debuff multiplies by and the Fervour each grants a second, and the
    # ordinary check below matches those three rows against them with no
    # exemption at all.
    ("Masochist_capstone_200", "debuff_damage_suppressed"):
        ("deal no damage at all", 1.0),

    # THE SECOND VOW'S SECOND OPTION, FEEDING WOUND. Issue #1048. "Your life
    # leech applies to your retaliation damage as well as to your attacks." A
    # flag of 1, and the sentence carries NO DIGIT ANYWHERE, which is what
    # separates it from every entry above: those each hold digits belonging to
    # their node's other clauses, and this one has none to be confused with.
    #
    # A RULE AND NOT A MAGNITUDE, so it is exempted rather than reworded. How
    # much is leeched is already stated elsewhere -- it is whatever life leech
    # the character has -- and this sentence says only WHERE that figure now
    # applies. There is no number it could be given without inventing one.
    ("Masochist_capstone_50", "retaliation_leeches"):
        ("life leech applies to your retaliation damage", 1.0),

    # THE FINAL VOW'S FIRST OPTION, THE LAST DROP. Issue #1051. "While below 20%
    # health your skills cost no health, and every skill you cast grants 10
    # Fervour." A flag of 1, and a rule rather than a magnitude: "cost no
    # health" as a multiplier would be -100, which
    # `UCataclysmStatPipeline::LessMultiplierFloor` clamps to -99 on purpose.
    #
    # BOTH DIGITS IN THAT SENTENCE BELONG ELSEWHERE, which is why neither can
    # stand in for this row: 20 is the health threshold, which the CONDITION
    # value check above matches against, and 10 is the Fervour the option's
    # other row grants, which the ordinary value check matches with no exemption
    # at all.
    ("Masochist_capstone_200", "health_cost_suppressed"):
        ("your skills cost no health", 1.0),

    # THE SECOND VOW'S FIRST OPTION, ROCK BOTTOM. Issue #1069. "A health cost
    # can never reduce you below 1 health; anything you cannot pay becomes
    # health debt instead. Dropping below 20% health clears all outstanding
    # debt and grants 50 Fervour, no more than once every 30 seconds." Two
    # flags of 1, one per rule, and the sentence has four digits of which none
    # belongs to either: 1 is the health a cost may not take you past, 20 is
    # the threshold the drop is measured at, 50 is the Fervour the third row
    # grants and matches with no exemption, and 30 is how often it may happen.
    #
    # THE FIRST ENTRY COVERS BOTH HALVES OF ONE RULE, deliberately. A floor at
    # 1 health with no debt behind it is a discount rather than a Masochist
    # mechanic, and a debt with no floor in front of it has nothing to collect,
    # so the two are not separable into rows that mean anything apart.
    ("Masochist_capstone_50", "unpayable_health_cost_becomes_debt"):
        ("anything you cannot pay becomes health debt", 1.0),
    ("Masochist_capstone_50", "debt_cleared_on_dropping_low"):
        ("clears all outstanding debt", 1.0),

    # THE SECOND VOW'S THIRD OPTION, CEASELESS PENANCE. Issue #1070. "Debuffs
    # on you no longer expire while you are above 50% health." A flag of 1, and
    # the only digit in the sentence is the 50 belonging to the CONDITION on
    # this same row, which the condition check matches with no exemption.
    #
    # A RULE AND NOT A MAGNITUDE. "No longer expire" is a duration multiplied
    # by nothing, and `debuff_duration_taken` beside it cannot express that: it
    # is a percentage where 100 is normal, so "never" would be an infinity
    # rather than a number.
    ("Masochist_capstone_50", "debuffs_do_not_expire"):
        ("no longer expire", 1.0),

    # THE FINAL VOW'S SECOND OPTION, CARNIVORE. Issue #1071. "Every hit you
    # take grants a stack of Carnage. Carnage has no maximum, and each stack
    # grants 2% more damage." Two flags of 1, one per rule, and the only digit
    # in the sentence is the 2 belonging to the option's other two rows, which
    # the ordinary check matches against with no exemption at all.
    #
    # BOTH ARE CHANGES TO AN EXISTING MECHANIC RATHER THAN NEW ONES, which is
    # what makes them flags. `UCataclysmStacks` already grants Carnage and
    # already caps it at 10; these say that this character earns it from being
    # hit and holds it without limit.
    ("Masochist_capstone_200", "carnage_from_damage_taken"):
        ("every hit you take grants a stack of carnage", 1.0),
    ("Masochist_capstone_200", "carnage_has_no_maximum"):
        ("carnage has no maximum", 1.0),

    # SANGUINE LEDGER'S COST WAS A FOURTH ENTRY HERE AND IS NOT ANY MORE. Issue
    # #1009. Its sentence said "your Health Regeneration is halved", so the -50
    # on that row was a magnitude no digit in the sentence could be matched
    # against, and it was the only such magnitude in any of the four trees. The
    # project owner reworded the node on 2026-08-26 to "reduced by 50%
    # (multiplicative)", which states the number, so the ordinary check below
    # covers it and no exemption is needed.
    #
    # THE DIFFERENCE FROM THE THREE ABOVE IS WHAT DECIDES WHICH WAY TO GO. "Never
    # taken", "cleared only by killing an enemy" and "does not remove Fervour"
    # are RULES, and a rule has no number to state. A halving is a MAGNITUDE, and
    # a magnitude can always be written as one. Exempt a rule; reword a
    # magnitude.
    # THE NINE KEYSTONE ROWS OF 2026-09-14, ISSUE #1515. Every one of them
    # states its value in words because every one of them is a THRESHOLD rather
    # than an amount: a flag that is on, an immunity, or a half. A keystone
    # sentence says what becomes true, not by how much, so there is no digit in
    # it for the ordinary check to find.
    #
    # THE PHRASE IS THE CLAUSE THAT CARRIES THE RULE, not the whole sentence.
    # Ironhide's sentence goes on to name armour penetration and piercing
    # weapons; the rule is "cannot be ignored" and that is what a reword would
    # have to keep for the row to still be right.
    # WARDED SINCE 2026-11-26, the owner's choice: "Your Energy Shield absorbs damage that would bypass it." Until then
    # "absorbs damage over time as well as hits", on `shield_absorbs_damage_over_time`.
    ("Ritualist_keystone_c_kA", "shield_absorbs_what_bypasses_it"):
        ("absorbs damage that would bypass it", 1.0),

    # ATTRITION, "Your melee attacks always Cripple and always Weaken, with no
    # chance roll." Issue #1515, written 2026-09-23. A hundred on each chance is
    # the whole of the roll's range, which is what "always" and "no chance
    # roll" say; the sentence states no number because the rule has none. One
    # phrase per row, each naming its own ailment, so the two rows cannot be
    # satisfied by the same words.
    ("Ravager_keystone_c_kA", "cripple_chance"): ("always cripple", 100.0),
    ("Ravager_keystone_c_kA", "weaken_chance"): ("always weaken", 100.0),
    ("Ritualist_keystone_c_kB", "shield_recharges_while_damaged"):
        ("recharges while you are taking damage", 1.0),
    ("Ritualist_keystone_d_kA", "mana_regen_restores_shield"):
        ("also restores your energy shield", 1.0),
    ("Ravager_keystone_spine_001", "armor_penetration_suppressed"):
        ("cannot be ignored", 1.0),
    # AND EVERY SWING LANDS' SECOND CLAUSE, the arc, a flag of one. Issue
    # #1515. `UCataclysmStrikeSkill::ArcDegrees` asks whether it stands above
    # zero; the sentence says what the arc becomes, not by how much.
    ("Ravager_keystone_spine_002", "melee_arc_full_circle"):
        ("full circle rather than a cone", 1.0),
    ("Ravager_keystone_spine_002", "melee_evasion_suppressed"):
        ("cannot be evaded", 1.0),
    # AND PERFECT HUNTER'S "Your hits cannot be evaded", every hit's and not only a melee one's, a flag of one: the
    # Shadow tree's slice S2 (2026-12-20).
    ("Shadow_keystone_spine_002", "hit_evasion_suppressed"):
        ("your hits cannot be evaded", 1.0),

    # UNSTOPPABLE IS ONE SENTENCE AND TWO ROWS, so it appears twice with two
    # different phrases from it: a flag of one for the immunity, and one for the
    # walking speed, which is resolved somewhere else entirely. NOTHING MOVES
    # YOU SAYS BOTH IN THE SAME WORDS. The owner's Ravager tree edit of
    # 2026-12-21.
    ("Ravager_keystone_spine_003", "immune_to_crowd_control"):
        ("no crowd control can be applied to you", 1.0),
    ("Ravager_keystone_spine_003", "movement_speed_reduction_suppressed"):
        ("nothing lowers your movement speed", 1.0),
    ("Ravager_keystone_a_kB", "immune_to_crowd_control"):
        ("no crowd control can be applied to you", 1.0),
    ("Ravager_keystone_a_kB", "movement_speed_reduction_suppressed"):
        ("nothing lowers your movement speed", 1.0),
    # AND UNBREAKING'S LIMIT, "no single hit can take more than a quarter of
    # your maximum health", which is 25 per cent of it. The same edit.
    ("Ravager_keystone_a_kA", "single_hit_cap_percent_of_maximum_health"):
        ("more than a quarter of your maximum health", 25.0),
    # RINGED IN BONE'S, in the same words, under five or more minions within 6
    # metres. Its slow is the flag `immune_to_slow`, read by
    # `UCataclysmSkillTemplate::IsImmuneTo`. The owner's Necromancer tree edit
    # of 2026-12-21; until then it was 100 Crowd Control Resistance.
    ("Necromancer_keystone_gr_kC", "immune_to_crowd_control"):
        ("no crowd control can be applied to you", 1.0),
    ("Necromancer_keystone_gr_kC", "immune_to_slow"):
        ("nothing lowers your movement speed except using a skill", 1.0),

    # AND THE FIRST ONSLAUGHT'S SECOND OPTION, NEVER LETS GO. Issue #1515.
    # "Enemies you hit are Crippled for 4 seconds." A hundred per cent chance is
    # what "are Crippled" means for a stat that is rolled, and the sentence states
    # no chance in digits. The 4 is Cripple's own duration in
    # game/Data/StatusEffects.csv and belongs to no row.
    ("Ravager_capstone_25", "cripple_chance"):
        ("enemies you hit are crippled", 100.0),

    # AND THE RAVAGER'S OTHER CAPSTONE OPTIONS OF 2026-12-22, whose sentences say
    # "half" and state their flags as rules.
    ("Ravager_capstone_50", "armor"): ("you have that armor yourself", 1.0),
    ("Ravager_capstone_50", "third_melee_hit_armour_removed_percent"): ("removes half its armor", 50.0),
    ("Ravager_capstone_50", "damage_held_while_enemies_near_percent"):
        ("half of what each hit would take from your health is held back", 50.0),
    ("Ravager_capstone_50", "damage_held_most_health_percent"): ("up to half your maximum health", 50.0),
    ("Ravager_capstone_100", "ultimate_cooldown_stands_still"): ("no longer runs down by itself", 1.0),
    ("Ravager_capstone_100", "ultimate_cooldown_taken_off_per_second"): ("takes half a second off it each second", 0.5),
    ("Ravager_capstone_200", "lethal_hit_uses_ultimate"): ("a single hit that would kill you uses it at once", 1.0),

    # AND THE TWO RITUALIST FLAGS OF 2026-09-17, neither of whose sentences
    # holds a digit at all. Issue #1515.
    #
    # `Every One Bursts` is a flag of one: the death path asks whether the
    # stat is above zero, and the sentence says every minion explodes rather
    # than how often or how much.
    #
    # `Ritual Focus` is a REMOVAL of one, which is how a removal states
    # itself in both effect sheets, and "cost no mana" is the phrase that
    # says so. Neither sentence holds a digit anywhere, so neither entry
    # can match a number that belongs to something else.
    ("Ritualist_keystone_b_kB", "minion_explodes_on_death"):
        ("every minion explodes when it dies", 1.0),
    ("Ritualist_keystone_d_kB", "mana_cost"):
        ("cost no mana", 1.0),

    # AND THE THIRD RITUALIST FLAG, `Conduit`, whose sentence holds no digit
    # either. Issue #1515. The row grants one of `minion_hits_count_as_yours`
    # and the engine asks only whether it stands above zero: with the keystone
    # taken, a minion's hit and kill are credited to its summoner, and without
    # it they are the minion's own. The phrase is the clause that says so, and
    # it names no number because the rule is not a quantity.
    ("Ritualist_keystone_spine_003", "minion_hits_count_as_yours"):
        ("count as yours", 1.0),

    # DEATH'S TOLL, the Death trees' slice C4b2 (2026-11-25), on the starting
    # node since the keystone rework (issue #2951): "Enemies your minions,
    # gadgets and traps kill count as your kills", a switch of 1.
    ("SoulCollector_basic_spine_000", "follower_kills_count_as_yours"):
        ("count as your kills", 1.0),

    # AND THE RITUALIST'S RISEN IMPS, a flag of one. Issue #1479. The death path
    # asks whether the stat stands above zero. The sentence's digits belong to
    # other things -- the 1 and the 5 to the two Fervour rows on this node, the
    # 20 to Summon Imp's lifetime -- so the ordinary check would find the 1 of
    # "1 per second" and pass for the wrong reason. The phrase is the clause
    # that carries the rule.
    ("Ritualist_basic_spine_000", "curse_death_raises_imp"):
        ("rises as a lesser imp that fights for you", 1.0),
    # THE SHADOW'S MARKS, the Death trees' slice C6e (2026-11-25): a count of
    # one each, Deathmark's "is marked" and Two Marks' "You mark two enemies".
    ("Shadow_keystone_b_kB", "death_marks_held"): ("the strongest enemy within 15 metres is marked", 1.0),
    ("Shadow_keystone_b_kD", "death_marks_held"): ("you mark two enemies", 1.0),
    # AND HOLLOW STEP'S FLAG, "passes through enemies and hits each one".
    ("Shadow_keystone_c_kB", "movement_passes_through_enemies"): ("passes through enemies and hits each one", 1.0),
    # AND AFTERIMAGE'S FLAG, the Death line's finishing slice E (2026-11-26): "repeats
    # your next attack", a switch of one.
    ("Shadow_capstone_25", "afterimage_repeats_your_next_attack"): ("repeats your next attack", 1.0),
    # AND SHADOW CLONE'S COUNT, "Every third kill of an Elite or stronger", three.
    ("Shadow_capstone_50", "shadow_clone_every_elite_kills"): ("every third kill of an elite or stronger", 3.0),
    # AND FLURRY OF THE DEATH'S "strike again once for every 10 Fervour held", one
    # extra strike a step of ten.
    ("Shadow_capstone_200", "hits_strike_again"): ("strike again once for every 10 fervour held", 1.0),
    # AND EVER MOVING'S "at half its value", 50 per cent of the evasion chance, as
    # Lethal Dose's "at half their value" is written.
    ("Shadow_keystone_d_kB", "evasion_against_area_percent"): ("at half its value", 50.0),
    # AND THE REST OF SLICE C6e: Lethal Dose's "at half their value", 50 per
    # cent; Guard the Master's "build twice the threat", a flag of one a point
    # since slice M3 of the minion threat build (2026-12-09).
    ("Shadow_keystone_a_kA", "crit_multiplier_increases_to_poison_and_bleed_percent"): ("at half their value", 50.0),
    ("Necromancer_basic_gr_c1", "blows_on_you_build_double_minion_threat"): ("build twice the threat", 1.0),
    # THE NECROMANCER'S ARMY, the Death line's finishing slice B (2026-11-26): four
    # flags of one, each by the clause that carries its rule; Harvest of the Host's
    # "Every enemy" is a chance of 100; and Lone Revenant's flag for the Abomination,
    # by the clause the Abomination's own sentence reads ("400% more health and damage").
    ("Necromancer_keystone_spine_001", "minion_death_rises_as_husk"): ("it rises where it fell as a husk", 1.0),
    ("Necromancer_keystone_spine_003", "permanent_minion_kill_rises_as_husk_chance"):
        ("every enemy your permanent minions kill rises", 100.0),
    ("Necromancer_capstone_50", "movement_swaps_with_minion"): ("you swap places with it", 1.0),
    ("Necromancer_capstone_100", "damage_taken_split_with_minions"):
        ("split evenly between you and your minions", 1.0),
    ("Necromancer_keystone_lg_kA", "lone_revenant_held"): ("400% more health and damage", 1.0),
    # AND DEATHMARK'S "each critical strike on it gives 5 Fervour", worded
    # differently from the forms `fervour_per_critical_strike` takes.
    ("Shadow_keystone_b_kB", "fervour_per_critical_strike"): ("each critical strike on it gives 5 fervour", 5.0),
    # THE NECROMANCER'S DETONATIONS, the finishing of the Death Cataclysm, slice C (2026-11-26). Lit Fuse's and Made
    # Room's flags and Living Bombs' are each a switch of one; Last Breath's "twice what it reserved" is 2.
    ("Necromancer_basic_ch_stem0", "weapon_skills_detonate_own_minions"): ("minions detonate it", 1.0),
    ("Necromancer_basic_ch_stem1", "minion_detonates_when_released"): ("detonates as it goes", 1.0),
    ("Necromancer_capstone_50", "minions_detonate_on_contact"): ("detonate on contact", 1.0),
    ("Necromancer_keystone_ch_kC", "fervour_on_minion_detonated_reserve_multiple"): ("equal to twice what it reserved", 2.0),

    ("Ravager_keystone_d_kA", "movement_speed_reduction_suppressed"):
        ("cannot be reduced by any effect", 1.0),

    # AND SUNDERING, WHOSE "ENTIRELY" IS A HUNDRED. Issue #1515. It reads
    # "Your melee attacks ignore enemy Armor entirely when they hit three or
    # more enemies at once". Armour penetration is the share of armour a blow
    # ignores, which the damage calculation clamps at 100, and the sentence
    # has no digit for it.
    ("Ravager_keystone_b_kA", "armor_penetration"):
        ("ignore enemy armor entirely", 100.0),

    # AND FOUR MORE DEMONIC FLAGS OF 1, 2026-09-25. Issue #1515. None of the
    # four sentences states its option as a number. Chorus's does hold one --
    # "dealing 30% of its damage" -- and that 30% is the engine's
    # `UCataclysmChorus::SharePercent`, not a row, so its row is the flag and
    # is checked against the words that say what the option does.
    ("Ravager_capstone_200", "two_handed_weapon_in_each_hand"):
        ("a two-handed weapon in each hand", 1.0),
    ("Ravager_capstone_100", "moving_into_enemy_pushes_aside"):
        ("moving into an enemy pushes it aside", 1.0),
    ("Ritualist_capstone_200", "minion_held_longest_becomes_your_equal"):
        ("the minion you have held longest becomes your equal", 1.0),
    ("Ritualist_capstone_200", "minions_repeat_your_skills"):
        ("your minions repeat each skill you cast", 1.0),

    # THE SWITCHES THE DEMONIC TREE REWORK OF 2026-11-24 ADDED, each a flag the
    # engine reads as on above zero, so its sentence states the rule and no
    # number. The phrase is the clause that states it.
    ("Masochist_basic_fl_stem0", "burn_self_on_burning_an_enemy"):
        ("you are set alight as well", 1.0),
    ("Masochist_keystone_fl_kA", "debuffs_carried_count_twice"):
        ("counts twice", 1.0),
    ("Ravager_keystone_spine_001", "armor_overwhelm_halved"):
        ("overwhelm takes only half as much", 1.0),
    ("Ravager_keystone_d_kA", "attack_speed_reduction_suppressed"):
        ("attack speed cannot be reduced", 1.0),
    ("Ravager_basic_b_c1", "strike_arc_at_least_degrees"):
        ("at least a half circle", 180.0),
    ("Ravager_keystone_d_kC", "fervour_decay_per_second"):
        ("your fervour does not decay", 1.0),
    # AND THE TWO OTHER DECAYS THE SAME SENTENCE STOPS, the Shadow's and the
    # Soul Collector's, counted from the last kill, and the Bulwark's and the
    # Berserker's, counted from the last combat: the owner's Ravager tree edit
    # of 2026-12-21, question 6.
    ("Ravager_keystone_d_kC", "fervour_kill_decay_per_second"):
        ("your fervour does not decay", 1.0),
    ("Ravager_keystone_d_kC", "fervour_decay_out_of_combat_per_second"):
        ("your fervour does not decay", 1.0),
    # AND THE SINGULARITY'S, counted from the last enemy it moved, with its tree the same day.
    ("Ravager_keystone_d_kC", "fervour_move_decay_per_second"):
        ("your fervour does not decay", 1.0),
    # AND THE MAW'S HUNGER, which its tree calls a decay of Fervour (2026-12-22).
    ("Ravager_keystone_d_kC", "fervour_hunger_decay_per_second"):
        ("your fervour does not decay", 1.0),
    ("Ritualist_capstone_25", "curse_death_extra_imps"):
        ("two imps rather than one", 1.0),
    # AND SET STANCE'S KNOCKBACK CLAUSE, a switch since issue #1755 that needed no
    # entry while the node's other row was an increase. Its other row is now a
    # flat "+1% Damage Reduction" and both would look for "1%".
    ("Ravager_basic_spine_006", "knockback_suppressed"):
        ("cannot be knocked back", 1.0),

    # THE SOUL COLLECTOR TREE'S SLICES 5 AND 8 (2026-12-20). Full Lantern's second clause, "Fervour reserved counts as
    # Fervour held", all of it, Chained Souls' stat at 100; and Spent Souls Rise's "Every 10 Fervour you spend creates
    # a Risen minion", one husk for each 10, the 10 written in `UCataclysmAbilitySystemComponent::NoteFervourSpent`.
    ("SoulCollector_capstone_25", "reserved_fervour_counts_as_held_percent"):
        ("fervour reserved counts as fervour held", 100.0),
    ("SoulCollector_capstone_100", "husks_per_ten_fervour_spent"):
        ("every 10 fervour you spend creates a risen minion", 1.0),
}


def in_words(row: dict):
    """The `VALUE_IN_WORDS` entry for a row: by node, stat, condition and value
    kind first, then by node, stat and condition, then by node and stat. The
    three-part key is for a node granting one stat twice under different
    conditions, each stated in its own words (2026-11-24); the four-part key
    for one granting a stat twice in two buckets, one of them stated as a share
    of another stat (Iron Constitution, slice D, 2026-11-24)."""
    #
    # AND A FIVE-PART KEY, the threshold as well, for a node whose two rows of one
    # stat differ only in it: Blood Tithe's "At 6 points" rows (the Fervour
    # spends, 2026-11-25).
    min_points = str(int(float(row.get("MinPoints") or 0)))
    # AND BY THE OPTION, FIRST, for two action rows on one capstone that differ only in it: Where They Fall and
    # Crossfire on the Saboteur's Final Oath (V5a, 2026-11-25), both with no stat and no condition. Keyed as
    # (node, "option N", stat).
    by_option = VALUE_IN_WORDS.get((row["Node"], f"option {row.get('Option') or '0'}", row["Stat"]))
    if by_option:
        return by_option
    # AND BY THE CONDITION'S OWN VALUE, for rows of one stat that differ only in it: Rich Meat's three rarities (2026-12-22).
    by_value = VALUE_IN_WORDS.get((row["Node"], row["Stat"],
                                   f"{row['Condition'].strip()} = {float(row.get('ConditionValue') or 0):g}"))
    if by_value:
        return by_value
    return (VALUE_IN_WORDS.get((row["Node"], row["Stat"], row["Condition"].strip(),
                                row["ValueKind"].strip().lower(), min_points))
            or VALUE_IN_WORDS.get((row["Node"], row["Stat"], row["Condition"].strip(),
                                   row["ValueKind"].strip().lower()))
            or VALUE_IN_WORDS.get((row["Node"], row["Stat"], row["Condition"].strip()))
            or VALUE_IN_WORDS.get((row["Node"], row["Stat"])))


#: Rows whose value is the DIFFERENCE between the figure the node states and the
#: figure a skill's own row already states.
#:
#: A THIRD SHAPE, AND NOT AN EXEMPTION. The two above are about a value the
#: sentence gives in words. This one gives it in digits -- but the digit in the
#: sentence is the RESULT, not the change. Dominion said "below 65% health" while
#: Subjugate's row says `HealthThresholdPercent=50`, so the workbook held 15.
#:
#: NONE SINCE 2026-12-20, when the owner's Ritualist tree edit made Dominion take
#: the nearest enemy when a minion dies and removed `possession_threshold_bonus`.
#: The table and its check are kept for the next node worded by its result.
#:
#: THERE WERE THREE UNTIL 2026-09-16. Crowned said "reserves 25 Fervour" against
#: `FervourReserve=30` and The Swarm "5 imps" against `MaxActive=3`. The owner
#: reworded both to state the change itself -- "5 less Fervour", "allows 2
#: more" -- so `VALUE_FORMS` above checks them like any other row.
#:
#: THE STAT IS A BONUS ON A DESIGNED FIGURE PRECISELY SO THE ROW STAYS THE ONLY
#: PLACE THAT FIGURE IS WRITTEN. A stat holding 65 outright would state the
#: skill's number a second time and win, so re-tuning the skill row would
#: silently do nothing. `docs/DECISIONS.md` carries the argument.
#:
#: SO THIS CHECKS MORE THAN THE ORDINARY BRANCH DOES, RATHER THAN LESS. It reads
#: the skill's own row out of `game/Data/WeaponSkills.csv` and requires the
#: workbook's value to equal the gap between the two figures. Re-tune the skill,
#: reword the node, or change the workbook alone, and it fails.
#:
#: KEYED BY NODE AND STAT, naming the skill, the parameter in its `ShapeParams`,
#: and the figure the node's own sentence states.
VALUE_IS_A_DIFFERENCE: dict[tuple[str, str], tuple[str, str, float]] = {}


#: THE SAME, WHEN THE FIGURE ADJUSTED IS ANOTHER NODE'S ROW RATHER THAN A SKILL'S. The owner's edit of the Shadow tree
#: (2026-12-20) words Momentum by the outcome, "Fervour begins to drain 6 seconds after your last kill, rather than 4",
#: where it said "2 seconds later" before. Its row still adds 2 to the 4 the Shadow's Fervour node grants, so the row
#: stays the one place each figure is written.
#:
#: KEYED BY NODE AND STAT, naming the node whose row of the same stat is the base, and the total the sentence states.
#: The sentence must carry the total and "rather than" the base, and the row must be the gap between them.
VALUE_IS_A_DIFFERENCE_FROM_A_ROW = {
    ("Shadow_keystone_spine_001", "fervour_kill_decay_grace_seconds"): ("Shadow_basic_spine_000", 6.0),
}


#: AN ACTION ROW'S NUMBER, BY ITS ACTION. The passive row port (2026-11-24) lets
#: a passive row act, and the Death trees' slice C1 (2026-11-25) wrote the first
#: ones. An action row has no stat, so `VALUE_FORMS` cannot key it.
#: `apply_status`'s value is a chance in per cent (`APPLY_STATUS_ACTIONS` in the
#: generator).
ACTION_VALUE_FORMS = {
    # THE WAR TREES' ENGINE SLICES E2, E3 AND THE RIDERS (2026-11-27), as their sentences write them.
    "enemy_damage_taken": ("+{value:g}% increased damage",),
    # THICK SKIN'S "adds 1% of your Maximum HP to a barrier" AND CUT AND RUN'S "the nearest other enemy you can see
    # within 6 metres of it", the owner's Berserker tree edit of 2026-12-21.
    "critical_strike_barrier": ("adds {value:g}% of your Maximum HP to a barrier",),
    "move_to_nearest_of_the_slain": ("nearest other enemy you can see within {value:g} metres",),
    "enemy_damage_reduction_removed": ("damage reduction by {value:g}%",),
    # AND SHATTER'S "reduce enemy armor by 5% per point" (`enemy_armor_removed`, placed on a critical strike).
    "enemy_armor_removed": ("armor by {value:g}%",),
    "next_attack_bonus_of_armor": ("{value:g}% of your Armor",),
    "strike_target_of_max_health": ("{value:g}% of your Maximum HP",),
    "smite_nearby_of_max_health": ("{value:g}% of your Maximum HP",),
    "cooldown_reduce_all_percent": ("all cooldowns by {value:g}%",),
    "strike_target_of_target_missing_health": ("{value:g}% of the target's missing HP",),
    "strike_nearest_near": ("{value:g}% weapon damage",),
    "nth_attack_more_damage": ("{value:g}% more damage",),
    "next_retaliation_more": ("{value:g}% more damage",),
    "execute_nearby_below": ("below {value:g}% HP",),
    # AND "OF THE DAMAGE THAT HITS HAVE DEALT YOU": Wrathful Presence, the owner's Bulwark tree edit of 2026-12-21.
    "smite_nearby_of_recent_damage_taken": ("{value:g}% of all damage you have taken",
                                            "{value:g}% of the damage that hits have dealt you"),
    "smite_line_by_hit": ("{value:g}% per point of the hit's damage",),
    "next_attack_bonus_of_blocked_damage": ("+{value:g}% of blocked damage",),
    "fervour_of_frenzy_drain_seconds": ("{value:g} second of Frenzy's drain",),
    "retaliation_burst_on_kill": ("{value:g}% of your retaliation damage",),
    "echo_strike_later": ("{value:g}% of the attack's damage",),
    # THE WAR LINE'S ACTIONS, read by this check since the bundle 3 merge (2026-11-25): the War line's copy of this
    # file skipped every action row, so each form below is the number as its node's sentence writes it.
    "slow_for_seconds": ("{value:g}% slow",),
    "enemy_armor_removed_nearby": ("by {value:g}% for",),
    "smite_nearby_by_hit": ("{value:g}% of the hit's damage",),
    "attacker_retaliation_taken": ("by {value:g}%",),
    "retaliation_pulse": ("for {value:g}% of",),
    "frenzy_chain": ("for {value:g}% damage",),
    "taunt_enemies_near_trap": ("for {value:g} seconds",),
    # SATURATION, TRAIL OF WIRE AND WHERE THEY FALL, one action since the owner's Saboteur tree edit of 2026-12-21.
    "copy_last_trap": ("lasts {value:g} seconds",),
    "crossfire": ("at {value:g}% of its damage",),
    "titanfall": ("for {value:g} seconds",),
    "apply_status": ("{value:g}% chance",),
    # IN AMONG THEM'S "a 4% chance to repeat at once at no cost" AND NOTHING MOVES YOU'S "stunned for 1 second", the
    # owner's Ravager tree edit of 2026-12-21.
    "repeat_skill": ("{value:g}% chance to repeat",),
    "apply_status_seconds": ("for {value:g} second",),
    # Chain Reaction's "the nearest inactive trap within 8 meters" (the War trees' data rows, 2026-11-27): the radius.
    "trigger_traps_nearby": ("within {value:g} meters",),
    # THE FERRYMAN, the Death trees' slice C4c1 (2026-11-25): "bursts for 10% of
    # its maximum health".
    "burst_slain_for_share_of_maximum_health": ("bursts for {value:g}% of its maximum health",),
    # RELENTLESS, the Shadow tree's slice S6 (2026-12-20): "explode for 50% of their total health".
    "burst_slain_laying_bleed_and_poison": ("explode for {value:g}% of their total health",),
    # BLOOD DEBT, the Death trees' slice C4c2 (2026-11-25): "is dealt over 2
    # seconds to the strongest enemy within 10 metres". The value is the seconds.
    "pass_bleed_left_to_strongest": ("dealt over {value:g} seconds",),
    # THE ROWS SIZED BY WHAT A SPEND CARRIED, the Death trees' slice C3b
    # (2026-11-25): a pool's share of its maximum (Feast, Spirit to Mana, Ashen
    # Ward), a smite's share of weapon damage (Soul Furnace) and a cut's seconds
    # (Turn of the Wheel). Each is the figure for ONE Fervour, or one ten.
    # AND MARROW FEAST'S "you recover 1% of your maximum health" (the Death trees'
    # slice C6d2, 2026-11-25).
    "health": ("{value:g}% of maximum health", "recover {value:g}% of your maximum health",
               # AND GRAVE PATIENCE'S AND TEAR LOOSE'S "restores 1% of your maximum health" (issue #2951).
               "restores {value:g}% of your maximum health",
               # AND THE WAR LINE'S SHIELD OATH, since the bundle 3 merge: "restores 2% of your Maximum HP" and
               # "Regenerate 1% of your current HP per second".
               "{value:g}% of your Maximum HP", "{value:g}% of your current HP",
               # AND FEAST'S "you instantly leech 1% per point of your maximum HP" (the War trees' data rows, 2026-11-27).
               "leech {value:g}% per point of your maximum HP",
               # AND SLOW EXHALE'S FLAT AMOUNT, "Evading a hit restores 5 health per point" (the Shadow tree's slice S3,
               # 2026-12-20).
               "restores {value:g} health per point",
               # AND PICKED CLEAN'S "restores 1% of your maximum health for every 3 points" (the Death finish's
               # slice D, 2026-11-26).
               "restores {value:g}% of your maximum health",
               # AND THE SINGULARITY'S "You regenerate 0.25% of your maximum health each second per point".
               "regenerate {value:g}% of your maximum health each second"),
    "mana": ("{value:g}% of your maximum mana",),
    "energy_shield": ("{value:g}% of your Maximum Energy Shield",),
    "smite_nearby": ("{value:g}% of your weapon damage",),
    # AND THE MAW'S EAGER HANDS (2026-12-22), "takes 0.05 seconds per point off".
    "cooldown_reduce_others": ("{value:g} second off", "takes {value:g} seconds per point off"),
    # RELENTLESS, the Death trees' slice C4d1 (2026-11-25): "takes 1 second off
    # all your skill cooldowns for every 100 Fervour held".
    "cooldown_reduce_all": ("{value:g} second off all",),
    # CHAIN EXECUTION, the same slice: "your next hit within 2 seconds".
    "next_hit_critical": ("within {value:g} seconds",),
    # FIND THE RHYTHM AND SIDESTEP, the Death trees' slice C6a (2026-11-25):
    # "takes 1 second for every 4 points off your movement skill's remaining
    # cooldown", one row at each step; Find the Rhythm since the owner's edit
    # (the Shadow tree's slice S2, 2026-12-20) "takes 0.25 seconds per point", one row.
    # AND THE SINGULARITY'S SLINGSHOT, "takes 0.3 seconds off the remaining cooldown of your Movement skill".
    "cooldown_reduce_movement": ("takes {value:g} second for every",
                                 "takes {value:g} seconds per point",
                                 "takes {value:g} seconds off the remaining cooldown of your Movement skill"),
    # QUICK WARD, the Shadow tree's slice S3 (2026-12-20): "Evading a hit starts
    # your Energy Shield recharge at once." The value is 1 and is not written.
    "shield_recharge_starts": ("starts your Energy Shield recharge at once",),
    # A FLAT AMOUNT OF FERVOUR, the Death trees' slice C6b3 (2026-11-25):
    # Opening Found's "generates 1 Fervour per point", Reaper's Due's "gives 5
    # Fervour" and Tear Loose's "to give you 1 Fervour". AND THE SINGULARITY'S "Your hits on a Boss generate 1 each".
    # AND THE AVATAR OF MADNESS' "each of your hits on a Boss 1" (2026-12-22).
    "class_resource": ("{value:g} Fervour", "generate {value:g} each", "each of your hits on a Boss {value:g}"),
    # BLADE ECHO'S "for 100% weapon damage" (the Death trees' slice C6e).
    # AND GLEANING'S AND UNQUIET SOULS' "for 50% of your weapon damage" (the Soul Collector keystone rework).
    "strike_strongest_near": ("{value:g}% weapon damage", "{value:g}% of your weapon damage"),
    # THE SABOTEUR'S GADGET ACTIONS OF THE WAR TREES' WINDOW 2 (2026-11-28), as their sentences write them: Scrap and
    # Rebuild's "ready 2 seconds sooner per point", Overcharge's "consumes 2 Fervour per point", Overclock's "drains 2
    # Fervour per point", Volatile Construction's "+15% of its maximum HP per point" and Coordinated Strike's "for 8% more
    # damage per point" (its words since the owner's edit of 2026-12-21).
    "gadget_move_cooldown_cut": ("ready {value:g} seconds sooner",),
    # COLOSSUS, the War weapon skills' slice WS1 (issue #2972, 2026-11-28): the 25 is the potency at an empty pool,
    # "scaling down to 25% potency at minimum Fervour".
    "cast_earthquake_by_fervour": ("{value:g}% potency",),
    # BOTH "reserves 1 Fervour per point" since the Saboteur rework's slice (b), 2026-12-03, where Overcharge consumed
    # and Overclock drained.
    "gadget_empowered": ("reserves {value:g} Fervour",),
    "gadget_overclocked": ("reserves {value:g} Fervour",),
    "gadget_explodes_for_share_of_maximum_health": ("+{value:g}% of its maximum HP",),
    "gadgets_attack_hit_enemy": ("for {value:g}% more damage per point",),
}

#: THE WORDS A ROW SIZED BY ITS EVENT'S AMOUNT MUST SIT ON, by its Fraction Of.
#: The Death trees' slice C3b (2026-11-25). "For each Fervour spent" multiplies
#: by the whole units and "for every 10" by the whole tens, and the two values
#: differ by one word in the sheet: swapped, Spirit to Mana would pay ten times
#: what its sentence says, and nothing at run time would report it.
SIZED_BY_THE_AMOUNT_WORDS = {
    "for_each_of_event_amount": ("for each fervour spent",),
    "for_each_ten_of_event_amount": ("for every 10 fervour spent", "every 10 fervour you spend"),
}

#: How many rows are sized by their event's amount: Feast, Soul Furnace, Spirit
#: to Mana, Ashen Ward and Turn of the Wheel. Pinned, so a check that finds none
#: cannot pass.
SIZED_BY_THE_AMOUNT_ROWS = 5

#: An action row's number stated in words, by node and action, as
#: `VALUE_IN_WORDS` holds a stat's.
ACTION_VALUE_IN_WORDS = {
    # THE WAR TREES' ENGINE SLICES E2, E3 AND THE RIDERS (2026-11-27). A key may name the row's value as well, for a node
    # with two rows of one action whose second is said in words: Coup de Grace's "tripled" (2 and 4 more) and
    # Unbreakable Will's "three times the rate" (2 and 4 more from 5 points), and Weaving's "costs 3 Fervour" (-3).
    ("Berserker_crit_ks_001", "strike_target_of_target_missing_health", 4.0): ("this bonus is tripled", 4.0),
    ("Bulwark_basic_ic_t1_003", "next_attack_bonus_of_blocked_damage", 4.0): ("three times the rate", 4.0),
    # BLOOD OATH (the owner's Bulwark tree edit, 2026-12-21): its 100% is "all the retaliation damage".
    ("Bulwark_capstone_25", "next_attack_bonus_of_retaliation_dealt"): ("all the retaliation damage", 100.0),
    ("Berserker_dw_003", "class_resource", -3.0): ("costs 3 fervour", -3.0),
    ("Berserker_dw_003", "own_stacks_removed"): ("removes the stacks", 100.0),
    ("Berserker_crit_005", "own_stacks_removed"): ("resets the streak", 100.0),
    ("Bulwark_basic_ic_t2_002", "own_stacks_removed"): ("resets if you take an unblocked hit", 100.0),
    ("Berserker_dw_ks_001", "knock_back_target"): ("are knocked back", 3.0),
    ("Berserker_twoh_008", "smite_nearby"): ("30% of your attack damage", 30.0),
    ("Berserker_dw_015", "class_resource"): ("refunds 10% of your maximum fervour", 10.0),
    ("Berserker_twoh_014", "burst_slain_for_share_of_maximum_health"): ("20% of their max hp", 20.0),
    ("Berserker_dw_ks_002", "strike_nearest_near"): ("at full damage", 100.0),
    ("Berserker_leech_ks_001", "fervour_per_percent_of_max_health_leeched"):
        ("1 fervour per 2% of maximum hp leeched", 0.5),
    # HEMORRHAGE, R8 (the War trees' data rows, 2026-11-27): "at twice its normal strength", a Bleed of size 2.
    ("Bulwark_keystone_tw_t1", "apply_status_sized"): ("at twice its normal strength", 2.0),
    # THE SINGULARITY'S "At 8 points: your Heavy skills stagger the enemies they hit", every one of them (2026-12-21).
    ("Singularity_basic_c_c0", "apply_status"): ("your heavy skills stagger the enemies they hit", 100.0),
    # SYNCHRONIZED (the same): its gadget fires its normal blow (100) at the triggering enemy, and the nearest active
    # trap within 30 metres triggers. The 30 is a judgement; the sentence names no distance.
    ("Saboteur_basic_gadget_mid_003", "gadget_fires_at_trap_enemy"): ("immediately fires at the triggering enemy", 100.0),
    ("Saboteur_basic_gadget_mid_003", "trigger_traps_nearby"): ("the nearest active trap triggers instantly", 30.0),
    # FORWARD OPERATING BASE (the War trees' window 2, 2026-11-28): "all other active gadgets are pulled to the most recent
    # gadget", the whole rule (100), as `GADGETS_PULLED_TO_PLACED_ACTION` in the generator describes it.
    ("Saboteur_keystone_gadget_dep", "gadgets_pulled_to_placed"): ("all other active gadgets are pulled", 100.0),
    # THE WAR LINE'S ACTIONS WHOSE NUMBER IS WORDS, since the bundle 3 merge (2026-11-25): Frenzy's reset of the
    # movement skill (100, the whole cooldown), Counterfire's answer (100, always), and Scrap Mines' "at double damage"
    # (200).
    ("Berserker_capstone_25", "cooldown_reset_movement"): ("immediately resets the cooldown", 100.0),
    ("Saboteur_capstone_100", "counterfire"): ("is answered by one of your traps", 100.0),
    ("Saboteur_capstone_50", "scrap_mine"): ("at double damage", 200.0),
    # THOUSAND CUTS, the Death trees' slice C6e (2026-11-25): "moves you straight
    # to the strongest enemy within 10 metres ... and strikes it", a hit of 100%
    # of weapon damage, as ruled (Q6). Its own action since the Shadow tree's
    # slice S5 (2026-12-20): "and strikes it if they are Deathmarked".
    ("Shadow_capstone_200", "dash_to_strongest_strike_if_marked"): ("and strikes it if they are deathmarked", 100.0),
    # SECOND WIND: "Reaching a full bar refills your health and mana", 100% of
    # each maximum.
    ("SoulCollector_capstone_50", "health"): ("refills your health", 100.0),
    ("SoulCollector_capstone_50", "mana"): ("refills your health and mana", 100.0),
    # DEATH SENTENCE: "Your hits kill a non-Boss enemy below 15% health
    # outright", a chance of 100. The execute never takes a Boss; the engine
    # holds that inside the action.
    ("Shadow_capstone_200", "execute_target"): ("outright", 100.0),
    # TWICE ANSWERED, the Death trees' slice C6b4 (2026-11-25): "to give you two
    # critical strikes rather than one", a charge holding 2.
    ("Shadow_basic_d_a1", "next_hit_critical_twice"): ("two critical strikes", 2.0),
    # REAPER'S EDGE, the Death trees' slice C4d1 (2026-11-25): the same words and
    # the same chance of 100.
    ("SoulCollector_capstone_100", "execute_target"): ("outright", 100.0),
    # BRIM, the Death trees' slice C6a (2026-11-25): "your next hit is a
    # critical strike", with no time stated, so the charge's seconds are 0,
    # "until used".
    ("Shadow_basic_spine_010", "next_hit_critical"): ("your next hit is a critical strike", 0.0),
    # RIPOSTE, the same slice: "you strike the attacker back at once with your
    # basic attack", a strike of 100% attack damage standing in for the basic
    # attack, as ruled (C6 question C4).
    ("Shadow_keystone_d_kA", "strike_target"): ("strike the attacker back at once with your basic attack", 100.0),
    # FLICKER, the Death trees' slice C4a (2026-11-25): "Killing an enemy resets
    # your movement skill's cooldown", a chance of 100.
    ("Shadow_keystone_c_kA", "cooldown_reset_movement"): ("resets your movement skill's cooldown", 100.0),
    # PASSED ON, the Death trees' slice C4c1 (2026-11-25): "Half the damage your
    # hit deals beyond what killing an enemy needed", a share of 50.
    ("SoulCollector_keystone_b_kA", "explode_victim_for_overkill"): ("half the damage your hit deals", 50.0),
}


def test_a_row_sized_by_a_spend_says_each_or_every_ten(effects, nodes):
    """A row sized by the whole units of a spend says "for each", and one sized
    by its whole tens says "every 10". See `SIZED_BY_THE_AMOUNT_WORDS`."""
    sized = [row for row in effects if row["FractionOf"] in SIZED_BY_THE_AMOUNT_WORDS]
    assert len(sized) == SIZED_BY_THE_AMOUNT_ROWS, [row["Name"] for row in sized]
    for row in sized:
        words = words_of(row, nodes).lower()
        mine = SIZED_BY_THE_AMOUNT_WORDS[row["FractionOf"]]
        assert any(said in words for said in mine), (
            f"{row['Name']} is sized {row['FractionOf']!r}, and its node says none of {mine}: {words!r}")
        # THE CONTROL: the other value's words are not there, so a row could not
        # pass on a sentence that says both.
        theirs = next(said for value, said in SIZED_BY_THE_AMOUNT_WORDS.items() if value != row["FractionOf"])
        assert not any(said in words for said in theirs), (
            f"{row['Name']} is sized {row['FractionOf']!r} and its node also says one of {theirs}")


def test_every_value_appears_in_the_nodes_own_description(
        effects, nodes, skill_shape_params):
    """The number in the workbook is the number the design document states.

    THE ONE CHECK THAT TIES THE TWO FILES TOGETHER. Everything else here is
    about the sheet being well formed; this is about it being true.
    """
    for row in effects:
        # THE OPTION'S OWN SENTENCE FOR A CAPSTONE ROW, and the node's for every
        # other. Issue #1029. See `words_of` for why: a capstone's description
        # says only "Choose one. The choice is permanent."
        described = words_of(row, nodes)
        value = float(row["ValuePerPoint"])

        # AN ACTION ROW: its number by its action, or in words.
        action = row.get("Action", "").strip()
        if action:
            spoken = ACTION_VALUE_IN_WORDS.get((row["Node"], action, value),
                                               ACTION_VALUE_IN_WORDS.get((row["Node"], action)))
            if spoken is not None:
                phrase, means = spoken
                assert phrase in described.lower(), (
                    f"{row['Name']}: the workbook states {action}'s number in words, "
                    f"as {phrase!r}, and the node says:\n    {described}")
                assert value == pytest.approx(means), (
                    f"{row['Name']}: {phrase!r} means {means:g} and the workbook "
                    f"grants {value:g}.")
                continue
            assert action in ACTION_VALUE_FORMS, (
                f"{row['Name']} acts with {action!r}, which this test has no value "
                f"form for. Add it to ACTION_VALUE_FORMS, or the node's words to "
                f"ACTION_VALUE_IN_WORDS.")
            printed = [form.format(value=abs(value)) for form in ACTION_VALUE_FORMS[action]]
            assert any(one in described for one in printed), (
                f"{row['Name']}: the workbook's {action} is {' or '.join(printed)} "
                f"per point, and the node says:\n    {described}")
            continue

        # A VALUE THE SENTENCE STATES IN WORDS IS CHECKED AGAINST THOSE WORDS.
        # See `VALUE_IN_WORDS` for why two rows are written that way and what
        # this still catches.
        stated = in_words(row)
        if stated is not None:
            phrase, means = stated
            assert phrase in described.lower(), (
                f"{row['Node']}: the workbook states {row['Stat']} in words "
                f"rather than digits, as {phrase!r}, and the node says:\n"
                f"    {described}\n"
                "Either the node was reworded or the exemption is stale."
            )
            assert value == pytest.approx(means), (
                f"{row['Node']}: {phrase!r} means {means:g} of {row['Stat']} "
                f"and the workbook grants {value:g}."
            )
            continue

        # A VALUE THAT IS A DIFFERENCE IS CHECKED AGAINST BOTH FIGURES, the
        # node's sentence and the skill row it adjusts. See
        # `VALUE_IS_A_DIFFERENCE` for why a row is written that way.
        gap = VALUE_IS_A_DIFFERENCE.get((row["Node"], row["Stat"]))
        if gap is not None:
            skill_name, parameter, states = gap
            params = skill_shape_params.get(skill_name)
            assert params is not None, (
                f"{row['Node']}: {row['Stat']} is a difference from "
                f"{skill_name}'s {parameter}, and no skill is called "
                f"{skill_name!r}. Either the skill was renamed or this entry "
                "is stale."
            )
            assert parameter in params, (
                f"{row['Node']}: {row['Stat']} is a difference from "
                f"{skill_name}'s {parameter}, and that skill's ShapeParams "
                f"does not state one. Either the row dropped the parameter or "
                "this entry is stale."
            )
            base = params[parameter]
            assert f"{states:g}" in described, (
                f"{row['Node']}: {row['Stat']} is the gap up to {states:g}, "
                f"and the node says:\n    {described}\n"
                "Either the node was reworded or this entry is stale."
            )
            assert value == pytest.approx(abs(states - base)), (
                f"{row['Node']}: the node states {states:g} and "
                f"{skill_name}'s {parameter} is {base:g}, so {row['Stat']} "
                f"should be {abs(states - base):g} and the workbook grants "
                f"{value:g}."
            )
            continue

        # AND A DIFFERENCE FROM ANOTHER NODE'S ROW. See `VALUE_IS_A_DIFFERENCE_FROM_A_ROW`.
        from_row = VALUE_IS_A_DIFFERENCE_FROM_A_ROW.get((row["Node"], row["Stat"]))
        if from_row is not None:
            base_node, states = from_row
            bases = [float(other["ValuePerPoint"]) for other in effects
                     if other["Node"] == base_node and other["Stat"] == row["Stat"]]
            assert len(bases) == 1, (
                f"{row['Node']}: {row['Stat']} is a difference from {base_node}'s row of the same stat, and that "
                f"node has {len(bases)} such rows. Either a row moved or this entry is stale.")
            assert f"{states:g}" in described and f"rather than {bases[0]:g}" in described, (
                f"{row['Node']}: the node should state {states:g} rather than {bases[0]:g}, and it says:\n"
                f"    {described}\nEither the node was reworded or this entry is stale.")
            assert value == pytest.approx(states - bases[0]), (
                f"{row['Node']}: the node states {states:g} against {base_node}'s {bases[0]:g}, so {row['Stat']} "
                f"should be {states - bases[0]:g} and the workbook grants {value:g}.")
            continue

        # "3" and not "3.0", because a description writes 3% and 1.5%. `%g`
        # drops a trailing zero and keeps a real fraction.
        #
        # WITHOUT THE SIGN, because a description never writes one. A node that
        # takes something away says "reduced by 5% per point" while the sheet
        # writes -5: the pipeline sums increases, so a reduction is a negative
        # increase. The sign is checked by the test below instead.
        #
        # AND IN THE STAT'S OWN UNITS. Nearly every value is a percentage, and
        # `VALUE_FORMS` names the ones that are not.
        #
        # ONLY A `flat` ROW IS READ IN THE STAT'S OWN UNITS. Issue #1518. A
        # flat row states a quantity of the thing -- "10 Fervour", "4 metres" --
        # but an `increased` or `more` row is a PERCENTAGE of it whatever the
        # thing is, and its node writes one: "+2% increased Fervour gained from
        # your minions per point". Reading that row in the stat's own units
        # looked for "2 per second" in a sentence that says "+2%".
        #
        # IT CHANGES NOTHING ALREADY IN THE SHEET. Measured 2026-09-09: every
        # stat named in `VALUE_FORMS` before this issue is granted by `flat`
        # rows only, so this is the branch all of them already took. The
        # Ritualist's two are the first stats carrying a flat row and an
        # increase together, which is what uncovered it.
        form = (VALUE_FORMS.get(row["Stat"], "{value:g}%")
                if row["ValueKind"] == "flat" else "{value:g}%")

        # ONE FORM OR SEVERAL, AND SEVERAL MEANS "ANY OF THESE WILL DO". Issue
        # #1515. One stat can be granted flat by two nodes that word the grant
        # differently -- "+30 maximum Fervour" against "1 Fervour for every 20
        # maximum mana" -- and a single form fails one of them whichever is
        # chosen. The sentences belong to the design and not to this file.
        #
        # IT DOES NOT WEAKEN THE CHECK. Every alternative still has to appear in
        # the sentence carrying the row's own number, so a row whose description
        # writes none of them fails exactly as before. This is the same shape
        # `CONDITION_WORDS` takes for its fragments, and for the same reason.
        allowed = (form,) if isinstance(form, str) else tuple(form)
        printed = [one.format(value=abs(value)) for one in allowed]
        assert any(one in described for one in printed), (
            f"{row['Node']}: the workbook grants {' or '.join(printed)} of "
            f"{row['Stat']} per point, and the node says:\n"
            f"    {described}\n"
            "The two have to agree. Either the workbook is stale or the tree "
            "file changed."
        )


def text_the_check_looks_for(row: dict) -> tuple[str, ...]:
    """Every string `test_every_value_appears_in_the_nodes_own_description`
    would accept. Shared so the test below cannot drift from the one above it.

    A TUPLE AND NOT A STRING SINCE 2026-09-18, because a stat granted flat by
    two nodes that word it differently carries several forms and any one of them
    may match. Issue #1515. The test below reads every form rather than one, so
    two rows collide when they share ANY of the strings either could be
    satisfied by -- which is stricter than comparing one form each, and is the
    right way round for a check that exists to catch two rows satisfied by the
    same words.
    """
    form = (VALUE_FORMS.get(row["Stat"], "{value:g}%")
            if row["ValueKind"] == "flat" else "{value:g}%")
    allowed = (form,) if isinstance(form, str) else tuple(form)
    return tuple(one.format(value=abs(float(row["ValuePerPoint"])))
                 for one in allowed)


def test_no_two_flat_rows_on_one_node_look_for_the_same_text(effects):
    """Two rows satisfied by the same words are one check, not two.

    WHAT THIS CATCHES, and it is the fault issue #990 was opened about. The
    Masochist's first spine node grants three separate rates -- Fervour per one
    per cent of health lost, per one per cent spent, and Fervour removed per one
    per cent restored -- each worth 1. The default form appended a percent sign
    to every value, so all three looked for "1%", and all three found it in the
    SHARE OF HEALTH written in the same sentence. Three rows passed, none for its
    own reason, and a workbook that swapped two of them would have passed too.

    FLAT ROWS ONLY, AND THAT RESTRICTION IS THE WHOLE DESIGN OF THIS CHECK. An
    `increased` or a `more` row is a percentage of its stat whatever the stat is,
    and one sentence routinely states one percentage covering several: "+2%
    increased attack and spell damage per point" is two rows correctly satisfied
    by one "2%". Measured 2026-09-12: applied to every row this fires on 21
    nodes, all of them correct; applied to flat rows only it fires on none.

    A FLAT ROW IS DIFFERENT because it states a quantity of the thing -- "10
    Fervour", "4 metres", "1 per 1% of maximum health lost" -- so two flat rows
    on one node describe two different quantities and the sentence has to say
    both. `VALUE_FORMS` is how a stat says which words follow its number.

    ROWS STATED IN WORDS ARE LEFT OUT, because `VALUE_IN_WORDS` already checks
    each against its own distinct phrase and its own expected value.

    WHAT THIS DOES NOT CATCH, MEASURED RATHER THAN ASSUMED. It needs TWO rows
    looking for the same text. Removing one of the three Fervour entries from
    `VALUE_FORMS` leaves one row on the percent default and two on their own
    forms, so nothing collides and this stays quiet -- measured 2026-09-12, 19
    passed. Removing two of the three does collide and this fires. So a single
    unclassified count on a node whose other rows are classified still slips
    through here; what this catches is the shape the original fault had, where
    several rows fell back together.
    """
    from collections import Counter, defaultdict

    by_node = defaultdict(list)
    for row in effects:
        if row["ValueKind"] != "flat":
            continue
        if in_words(row) is not None:
            continue
        for printed in text_the_check_looks_for(row):
            # A SET, SO A "FOR EVERY N POINTS" SERIES IS ONE ENTRY. Since
            # 2026-11-24 a node may carry the same flat row at 2, 4, 6 points
            # and so on, each granted whole from its `MinPoints`; those are one
            # quantity stated once, not several rows satisfying each other.
            # What this check is for is DIFFERENT stats sharing words.
            if (printed, row["Stat"]) not in by_node[row["Node"]]:
                by_node[row["Node"]].append((printed, row["Stat"]))

    assert by_node, (
        "no flat row reaches this check at all, so it compares nothing. Either "
        "the sheet has no flat rows left or the exemptions now cover all of "
        "them.")

    for node, entries in sorted(by_node.items()):
        for printed, count in Counter(text for text, _ in entries).items():
            if count == 1:
                continue
            stats = sorted(stat for text, stat in entries if text == printed)
            raise AssertionError(
                f"{node}: {count} flat rows are all checked against the same "
                f"text {printed!r} -- {', '.join(stats)}. Each row needs an "
                "entry in VALUE_FORMS carrying the words that follow its own "
                "number, or the rows can satisfy each other and a workbook "
                "that swapped two of them would still pass. Issue #990.")


#: Words a node uses when its own effect takes something away.
#:
#: "halved" WAS ADDED FOR ISSUE #1007 AND REMOVED AGAIN FOR ISSUE #1009. It was
#: added because Sanguine Ledger read "your Health Regeneration is halved" and
#: the row carrying it is a `more` of -50, and the word plainly does take
#: something away. It came out because the project owner reworded that node on
#: 2026-08-26 to "reduced by 50% (multiplicative)", and "reduce" was already in
#: this list. No node in any of the four trees says "halved" now.
TAKES_AWAY = ("reduce", "less", "fewer", "lower", "removed by")

#: A node that takes something away in other words, by node. Weaving (R12, 2026-11-27): "each stack you gain costs 3
#: Fervour", a class_resource row of -3.
TAKES_AWAY_IN_OTHER_WORDS = {"Berserker_dw_003": "costs 3 fervour",
                             # THE MAW'S FAST STOMACH (2026-12-22): "Meals last 3 seconds instead of 10".
                             "TheMaw_capstone_50": "3 seconds instead of 10",
                             # SHIELD OATH, the owner's Bulwark tree edit of 2026-12-21: a block "removes half as much".
                             "Bulwark_capstone_25": "removes half as much",
                             # BATTLE SCARS, the same edit: Fervour "decays at 2.5 per second rather than 5".
                             "Bulwark_basic_trunk_005": "rather than 5"}


def test_a_negative_value_is_on_a_node_that_says_it_takes_something_away(
        effects, nodes):
    """The number is matched without its sign, so the sign needs its own check.

    THE FAILURE THIS CATCHES. A row written -5 on a node that says "increased"
    would pass the number check above and make the node worth the opposite of
    what a player reads. Nothing at run time reports it: the arithmetic runs and
    the character is simply worse.

    ONLY ONE DIRECTION CAN BE CHECKED, and saying why matters more than the
    check. A POSITIVE value on a node that says "reduced" is often correct,
    because whether a bigger number is better belongs to the STAT rather than to
    the words: `damage_reduction` is a node saying "damage taken is reduced by
    1.5% per point" carrying a positive 1.5, and that is right. So a negative
    value must be on a node whose words take something away, and nothing is
    asserted the other way round.
    """
    for row in effects:
        value = float(row["ValuePerPoint"])
        if value >= 0:
            continue

        described = words_of(row, nodes)
        words = described.lower()
        if TAKES_AWAY_IN_OTHER_WORDS.get(row["Node"], "\0") in words:
            continue
        assert any(term in words for term in TAKES_AWAY), (
            f"{row['Node']} grants {value:g} of {row['Stat']} per point, which "
            f"takes something away, and its description does not say so:\n"
            f"    {nodes[row['Node']]['Description']}\n"
            f"A description that takes something away uses one of {TAKES_AWAY}."
        )


def test_a_node_that_takes_something_away_is_actually_tested(effects):
    """The check above is worth nothing without a row that exercises it.

    ONE ROW HAS A NEGATIVE VALUE TODAY: the Masochist's Staunch node, which
    reduces the Fervour its own health regeneration removes by 5% per point.
    Without a negative row the test above passes over every row without
    asserting anything, which reads as a guard that holds.
    """
    negative = [row for row in effects if float(row["ValuePerPoint"]) < 0]
    assert negative, (
        "No passive effect has a negative value, so nothing exercises the check "
        "that a reduction is on a node whose words reduce something. If the "
        "last one was deliberately removed, delete that test with it rather "
        "than leaving it passing over nothing."
    )


#: Flat stats whose figure the game applies as a multiplier of its own, so a
#: sentence stating them as "N% less" is right while the row is `flat`.
#: `debuffed_enemies_deal_less_percent` is the share by which an enemy carrying
#: one of the character's curses or burns has its damage cut, ruled 2026-10-13;
#: the Ritualist's Grip of the Pact grants it "At 4 points: ... deal 10% less
#: damage" since the rework of 2026-11-24. The row is a figure the game reads,
#: not a term in the pipeline's buckets, so `flat` is the only kind it can be.
#: AND `bolted_more_percent_per_gadget` SINCE V5c (2026-11-25): Bolted Together's "10% more damage for each gadget in
#: it", which `ACataclysmMinion::BoltedMoreMultiplier` applies to a bolted gadget's every attack as a multiplier of its
#: own (one plus the percent times the gadgets in it), for the same reason.
#: AND `trap_reuse_more_percent` SINCE THE WAR TREES' WINDOW 2 (2026-11-28): Reinforced Housing's "At 5 points: Each
#: earlier trigger gives it 20% more damage, up to 100% more", which the engine puts on each later triggering of a
#: reused trap as a multiplier of its own, for the same reason.
#: AND `trap_replaces_oldest_more_percent` SINCE THE OWNER'S SABOTEUR TREE EDIT (2026-12-21): Overwhelming Presence's "the
#: new trap deals 50% more damage", which the engine puts on that trap alone as a multiplier of its own.
FLAT_STATS_THAT_MULTIPLY = frozenset({"debuffed_enemies_deal_less_percent", "bolted_more_percent_per_gadget",
                                      "trap_reuse_more_percent", "trap_replaces_oldest_more_percent"})


#: See `test_the_bucket_matches_the_nodes_own_wording`.
#: An option whose sentence multiplies in a clause a later slice builds; see
#: `test_a_multiplicative_description_has_a_multiplicative_row`. Ragnarok's "Your maximum Fervour is doubled" was the
#: one, until the War vow options' second slice, V2a, wrote its `class_resource` row on 2026-11-25. Empty since.
MULTIPLIER_WAITS_FOR_A_LATER_SLICE: frozenset[tuple[str, int]] = frozenset()

DOUBLES_ITS_OWN_FLAT_BONUS = frozenset({"Berserker_dw_014"})

#: A node whose "doubled" rider grants its own increases a second time from N points under a condition: Tempered
#: Steel's "At 6 points: These bonuses are doubled while at maximum Fervour" (the War trees' data rows, 2026-11-27).
#: Doubling an increase is adding it again, so the rows are in the increased bucket. EXCUSED ONLY WHILE every row of
#: the node from its threshold mirrors a row below it, stat, kind, value and scale alike.
DOUBLES_ITS_OWN_INCREASED_BONUS = frozenset({"Bulwark_basic_trunk_006",
                                             # The War trees' engine slice E2 (2026-11-27): Counter Stance's "At 6
                                             # points: ... this bonus is doubled", the same rows again from 6 points.
                                             "Bulwark_basic_ic_t1_001"})

#: Nodes whose "is doubled" is the same increased rows again under one more condition, by node: Momentum's "While in
#: Wrath, this bonus is doubled" and Weaving's "While in Frenzy ... the damage per stack is doubled" (the War trees'
#: engine slice E2, 2026-11-27). The rows under the condition must mirror the rows without it.
DOUBLES_ITS_OWN_INCREASED_BONUS_UNDER = {"Berserker_twoh_002": "in_wrath", "Berserker_dw_003": "in_frenzy"}

#: Nodes whose "is doubled" doubles a cap and not a value, by (node, option): Feeding Frenzy's "While in Frenzy this cap
#: is doubled" (the War trees' engine slice E2, 2026-11-27), its in-Frenzy row's Scale Max Steps of 20 against 10.
DOUBLES_A_CAP_NOT_A_VALUE = frozenset({("Berserker_dw_008", 0)})

#: An option whose sentence's "more" the engine applies, with no row carrying it: the Abomination's "With Lone
#: Revenant, the Abomination has Lone Revenant's 400% more health and damage" (the Death finish's slice D,
#: 2026-11-26), which `UCataclysmBoneGiants` multiplies by when the player holds slice B's `lone_revenant_held`. Its
#: one row is the flag `abomination_rises`.
MULTIPLIED_BY_THE_ENGINE = frozenset({("Necromancer_capstone_200", 1),
                                      # The War trees' engine slice E2 (2026-11-27): Spiteful's "your next retaliation
                                      # deals 50% more damage" (next_retaliation_more) and Flurry's "deals 50% more
                                      # damage" (nth_attack_more_damage), each a More the engine applies to the use.
                                      ("Bulwark_basic_tw_stem_003", 0), ("Berserker_dw_002", 0),
                                      # The Soul Collector tree's slice 4 (2026-12-20): Generous Count's "10% less
                                      # Fervour per point to reach each ... threshold", a flat percent the engine
                                      # multiplies each threshold's figure by, 1 less the share
                                      # (`FervourThresholdsReachedFor`).
                                      ("SoulCollector_basic_a_c0", 0),
                                      # The owner's Saboteur tree edit (2026-12-21): Coordinated Strike's "for 8% more
                                      # damage per point" (gadgets_attack_hit_enemy), a More the engine applies to the
                                      # gadgets' attack.
                                      ("Saboteur_basic_gadget_deep_002", 0),
                                      # The Singularity tree's stage 3 (2026-12-22): Collapsing Star's "deals 1% more
                                      # damage for each Fervour spent", a More `FCataclysmAreaStrike` puts on the use
                                      # that spent it.
                                      ("Singularity_keystone_spine_003", 0),
                                      # And Binary's "Each strike deals 35% less damage", on both strikes of a use that
                                      # finds a second centre and on neither of one that does not.
                                      ("Singularity_capstone_50", 1)})

#: A more-bucket row whose sentence says it multiplies in a word rather than as
#: "N% more", by node and capstone option, with that word. NOT ADDED TO
#: `MULTIPLIES`: "doubled" also describes increased rows (Light Feet, "doubled for
#: 4 seconds after a kill", adds its own increase again), so the word alone does
#: not mean the more bucket.
MORE_STATED_IN_A_WORD = {
    # BLOODIED (the War trees' engine slice E3, 2026-11-27): "your Fervour generation is tripled" is 200% more.
    ("Berserker_trunk_012", 0): "is tripled",
    # CRIMSON PACT, the owner's Berserker tree edit of 2026-12-21: "they leech twice as much" is 100% more.
    ("Berserker_capstone_100", 3): "twice as much",
    # DEATH SENTENCE, the Death trees' slice C1 (2026-11-25): "Bosses take double
    # damage from you below 15%" is 100% more.
    ("Shadow_capstone_200", 2): "double damage",
    # REAPER'S EDGE, the Death trees' slice C4d1 (2026-11-25): "those kills give
    # double Fervour" is 100% more.
    ("SoulCollector_capstone_100", 2): "double fervour",
    # WEARER OF THE DEAD, the Death trees' slice C4d3 (2026-11-25): Titanic
    # Resolve's "50% more health" is the modifier it copies, named by "its
    # modifiers".
    ("SoulCollector_capstone_200", 1): "its modifiers",
}


def test_the_bucket_matches_the_nodes_own_wording(effects, nodes):
    """A description that says its number multiplies is the more bucket, and
    one that does not is not.

    WHY IT MATTERS RATHER THAN BEING TIDY. The three buckets are
    `(base + flat) x (1 + increases) x more1 x more2`. Putting a value in the
    wrong one changes what it is worth by a large factor on an invested
    character, and by nothing at all on a fresh one -- so it would look right
    in exactly the situation somebody is most likely to check it in.

    IT USED TO ASK FOR THE LITERAL WORD "multiplicative" AND THAT REFUSED HALF
    THE TREES. Issue #977. See `MULTIPLIES` for the two wordings and for the
    two entries in `docs/DECISIONS.md` that say they mean the same thing.

    THE SECOND DIRECTION GAVE WAY ON 2026-08-26, EXACTLY AS PREDICTED HERE.
    Issue #986. Exsanguinate reads "Every skill costs an additional 15% of your
    current health, and every skill deals 40% more damage": one sentence, one
    `flat` row for the cost and two `more` rows for the damage. The `flat` row
    sits on a node whose description says "40% more", so the strict form
    refused it.

    SO THE SECOND DIRECTION NOW ASKS ONLY OF A NODE WITH NO `more` ROW AT ALL.
    A node that has one has a description that legitimately says "more" about
    a different clause, and there is no way to tell from the sentence which
    clause a given row belongs to. A node with none is the case the check was
    really for: a description saying its number multiplies while every row on
    it lands in the additive sum.
    """
    #: Which nodes have at least one row in the more bucket.
    #:
    #: KEYED BY THE OPTION AS WELL AS THE NODE, since issue #1029. A capstone's
    #: three options are three separate sentences and each is judged against its
    #: own: one option may multiply where another adds, and keying by the node
    #: alone would let one option's "more" excuse a second option's sentence from
    #: the check below.
    multiplying_nodes = {(row["Node"], int(row.get("Option", 0) or 0))
                         for row in effects
                         if row["ValueKind"].strip().lower() == "more"
                         or row["Stat"] in FLAT_STATS_THAT_MULTIPLY}

    # A NODE THAT DOUBLES ITS OWN FLAT BONUS UNDER A FURTHER CONDITION, written
    # as a second equal row under both conditions: Quickened Edge's "This bonus is
    # doubled while above 75% Fervour" (the War riders, 2026-11-25). Doubling a
    # flat 2 a point adds 2 a point; a More would double every crit chance the
    # character has. Excused only while the node really holds two equal flat
    # rows of one stat, the second carrying a second condition.
    # A DOUBLING WHOSE ROW A LATER SLICE BUILDS: Ragnarok's "Your maximum Fervour is doubled" waits for the War vow
    # options' second slice, which makes `class_resource` a stat a condition can be stated on; the first slice wrote
    # only its drain removed in Wrath (2026-11-25). Excused only while the option still has no multiplying row, so the
    # entry has to be taken out when the doubling lands.
    for node, option in MULTIPLIER_WAITS_FOR_A_LATER_SLICE:
        assert (node, option) not in multiplying_nodes, (
            f"{node} option {option} now holds its multiplying row: take it out of MULTIPLIER_WAITS_FOR_A_LATER_SLICE")
        multiplying_nodes.add((node, option))

    multiplying_nodes |= MULTIPLIED_BY_THE_ENGINE
    multiplying_nodes |= DOUBLES_A_CAP_NOT_A_VALUE

    for node in DOUBLES_ITS_OWN_FLAT_BONUS:
        own = [row for row in effects if row["Node"] == node]
        assert len(own) == 2 and own[0]["Stat"] == own[1]["Stat"] and own[0]["ValuePerPoint"] == own[1]["ValuePerPoint"]             and {row["ValueKind"] for row in own} == {"flat"} and sorted(bool(row.get("Condition2")) for row in own)             == [False, True], f"{node} no longer doubles its own flat bonus with a second equal row: {own}"
        multiplying_nodes.add((node, 0))

    for node in DOUBLES_ITS_OWN_INCREASED_BONUS:
        own = [row for row in effects if row["Node"] == node]
        def shape(row):
            return (row["Stat"], row["ValueKind"], row["ValuePerPoint"], row["Scale"], row["ScaleStep"])
        base_rows = sorted(shape(row) for row in own if not int(float(row.get("MinPoints") or 0)))
        doubled = sorted(shape(row) for row in own if int(float(row.get("MinPoints") or 0)))
        assert own and base_rows == doubled and {row["ValueKind"] for row in own} == {"increased"}, (
            f"{node} no longer doubles its own increases with mirrored rows: {own}")
        multiplying_nodes.add((node, 0))

    for node, condition in DOUBLES_ITS_OWN_INCREASED_BONUS_UNDER.items():
        own = [row for row in effects if row["Node"] == node and row["ValueKind"] == "increased"]
        def mirrored(row):
            return (row["Stat"], row["ValuePerPoint"], row["Scale"], row["ScaleStep"], row["ScaleMaxSteps"])
        under = sorted(mirrored(row) for row in own if condition in (row["Condition"], row.get("Condition2")))
        plain = sorted(mirrored(row) for row in own if condition not in (row["Condition"], row.get("Condition2")))
        assert own and under == plain, f"{node} no longer doubles its increases under {condition!r}: {own}"
        multiplying_nodes.add((node, 0))

    for row in effects:
        # AN ACTION ROW HAS NO BUCKET (the passive row port, 2026-11-24): the
        # generator judges its value by its action.
        if row.get("Action", "").strip():
            continue
        kind = row["ValueKind"].strip().lower()
        assert kind in KINDS, (
            f"{row['Name']}: {kind!r} is not one of {sorted(KINDS)}"
        )

        described = words_of(row, nodes)
        multiplies = MULTIPLIES.search(described)
        spoken = MORE_STATED_IN_A_WORD.get((row["Node"], int(row.get("Option", 0) or 0)))
        if kind == "more" and spoken is not None:
            assert spoken in described.lower(), (
                f"{row['Node']} is in the more bucket by the word {spoken!r}, which "
                f"its description no longer says:\n    {described}")
            continue
        if kind == "more":
            assert multiplies, (
                f"{row['Node']} is in the more bucket and its description does "
                f"not say so. It has to say \"multiplicative\", or write the "
                f"number as \"30% more\" or \"50% less\":\n    "
                f"{described}"
            )
        elif (row["Node"], int(row.get("Option", 0) or 0)) not in multiplying_nodes:
            assert not multiplies, (
                f"{row['Node']} says {multiplies.group(0)!r}, which multiplies, "
                f"and its only rows are in the {kind} bucket. A multiplicative "
                "value in the increased bucket is added to a sum instead of "
                "multiplying, which is a different number."
            )


def test_every_stat_is_one_the_game_supplies(effects, stats):
    """An increase multiplies a base, so a stat nothing supplies is worth zero.

    That failure is silent: the modifier is applied, the arithmetic runs, and
    the result is the same as not having the node. Issue #120 is the same
    mistake on attack speed, which was worth nothing for some time and which
    nothing reported.

    A FLAT ROW IN THIS FILE COUNTS AS A SUPPLIER, since issue #954. The
    complaint above is about an INCREASE with no base under it; a flat row is
    the base. The three Fervour rates are the case: they are zero for every
    class deliberately, so no class stat line names them and none should -- a
    class stat row that is zero in both columns says nothing, and
    `test_class_sheets_match_the_model.py` refuses one. What supplies them is
    the Masochist's starting node, with a flat row here.

    A FLAT IMPLICIT ON AN ITEM BASE COUNTS TOO, since issue #958, and the case
    is `attack_damage`. No class stat line names it and none should: a
    character's damage comes from the weapon in its hands, which carries an
    `attack_damage` flat implicit, so the class base is correctly zero.
    `UCataclysmPlayerClassStats` states that rule in its own header. The node
    Living on the Edge grants increased damage and has a real base under it the
    moment a weapon is held.

    A ROLLED AFFIX DOES NOT COUNT, and the difference decides whether this check
    is worth anything. An implicit is on EVERY item of that base type, so a
    Sword always carries attack damage; an affix may never roll. A stat whose
    only supplier is an optional affix really is zero for most characters and an
    increase on it really is worth nothing, which is the complaint this test
    exists to make. Counting affixes would admit twelve more stats and blunt it.

    WHAT THIS CANNOT CATCH, AND WHAT DOES. A name misspelt the same way in both
    a flat row and an increased row would pass here. The engine-side test
    `Cataclysm.Passives.EveryStatAPassiveNodeGrantsHasAnAttributeBehindIt` reads
    the same file and fails when a stat has no gameplay attribute behind it,
    which is where a misspelling really stops working.

    A REMOVAL IS NOT ASKED, since issue #1791, for the reason
    `validate_passive_effects` gives: it multiplies nothing, so there is no base
    for it to lack. No node removes a stat yet.
    """
    for row in effects:
        if row["ValueKind"].strip().lower() == "removed":
            continue
        # AN ACTION ROW HAS NO STAT (the passive row port, 2026-11-24): its pool
        # or status is checked by the generator against the ones the game has.
        if row.get("Action", "").strip():
            continue
        assert row["Stat"] in stats, (
            f"{row['Name']} grants {row['Stat']!r}, which is not a stat any "
            f"class stat line or attribute names, and no flat row here supplies "
            f"it either. The nearest are: "
            f"{sorted(s for s in stats if s[:4] == row['Stat'][:4]) or sorted(stats)[:6]}"
        )


def test_no_node_is_worth_nothing_to_its_own_class(effects):
    """A node whose every row increases a stat its own class has no base for.

    WHY THE CHECK ABOVE MISSES THIS, WHICH IS THE WHOLE POINT OF THIS ONE. Issue
    #1106. `test_every_stat_is_one_the_game_supplies` builds one set out of EVERY
    class stat line at once and asks whether the stat is in it. `life_leech` is,
    because the RAVAGER has a base life leech. The two nodes that needed catching
    are in the MASOCHIST tree, and the Masochist has none, so they passed a check
    written to catch exactly them.

    WHAT IT COST. Issue #1105. The project owner spent 14 points on Brutal
    Determination and Undying Hunger, plus the keystone Wounds That Feed, and
    reported from play on 2026-08-31: "I should be getting life leech or
    something I thought, but it seems like I have no healing." All three were
    worth nothing, and had been for the life of the tree.

    ONLY A NODE WHOSE **EVERY** ROW IS DEAD, which is the difference between a
    check worth having and one nobody can keep green. Asking the per-class
    question of every row finds 21 of them, and most are legitimate: a node
    granting "increased damage" is authored as two rows, one on `attack_damage`
    and one on `spell_damage`, and a Masochist has attack damage from the weapon
    in its hands even though its spell damage is zero. Half of that node works,
    which is `docs/Cataclysm_GDD_v2.md`'s rule that "a zero in this table is a
    starting value, not a gate". A node with no working half is a different
    thing: it is a node that cannot do anything for the only class that can take
    it.

    A CLASS WITH NO STAT LINE AT ALL IS SKIPPED AND THAT IS NOT A HOLE. The
    Bulwark, Saboteur and Berserker are outside the vertical slice and name no
    stats, so every one of their nodes would be reported and the check would say
    nothing about the trees that are built. Issue #950 covers the classes.

    A FLAT ROW IN THE SAME TREE COUNTS AS THE BASE, which is what makes the fix
    for #1105 land here: Brutal Determination became a `flat` row, so it supplies
    life leech to its own tree and Undying Hunger now has something to increase.
    """
    class_stats = rows_of(CLASS_STATS_CSV)

    #: What each class names on its own line, and the shared line all fall back
    #: to. `UCataclysmClassStats::BaseFor` reads the class row and then the
    #: `Default` row, and answers zero when neither names the stat.
    #:
    #: KEYED BY THE CLASS NAME WITH ITS SPACES REMOVED, which is how a node's
    #: row name spells its tree: the Soul Collector's line is "Soul Collector"
    #: and its nodes are `SoulCollector_...`. Without this the Soul Collector
    #: would read as a class with no line and be skipped below.
    per_class: dict[str, set[str]] = {}
    for row in class_stats:
        per_class.setdefault(row["ClassName"].replace(" ", ""),
                             set()).add(row["Stat"])
    shared = per_class.get("Default", set())

    #: Everything that supplies a stat whatever class is holding it: the eight
    #: attributes, an item base's flat implicits and its columns, and the bases
    #: the engine states in C++. Same sources as the fixture above, minus the
    #: class lines, which are the ones that differ per class.
    for_everyone = (
        {row["Stat"] for row in rows_of(ATTRIBUTES_CSV)}
        | gen.item_base_flat_stats(rows_of(ITEM_BASES_CSV))
        | gen.item_base_column_stats(rows_of(ITEM_BASES_CSV))
        | set(gen.ENGINE_SUPPLIED_BASES)
        # AND THE STATS THAT NEED NO BASE AT ALL, since issue #1733.
        #
        # THE TWO LINES ABOVE AND BELOW MEAN OPPOSITE THINGS AND SIT IN ONE SET,
        # which is how the next reader misreads it, so: `ENGINE_SUPPLIED_BASES`
        # promises a base EXISTS and names the code that puts it on the
        # character. This one says NO BASE IS NEEDED, because nothing multiplies
        # one. The engine reads the summoner's summed increases -- times any
        # "more" multiplier, for the stats read through
        # `MultiplierForStatAgainst` -- and applies that to the minion's own
        # figure from `game/Data/
        # MinionTypes.csv`, whose columns are BaseHealth, BaseDamage and
        # AttackIntervalSeconds. The base is on the minion and cannot be on the
        # character.
        #
        # SO "THIS CLASS HAS NO BASE FOR IT" IS TRUE HERE AND WILL STAY TRUE,
        # and it still does not mean the node does nothing -- which is the
        # premise this test rests on and the reason it fires on all thirteen.
        #
        # IT DOES NOT WEAKEN WHAT THIS CATCHES. A node granting any OTHER stat
        # its class has no base for still fails, which is what caught #1105.
        # `test_the_dead_node_check_still_catches_a_stat_with_no_base` holds
        # that, because a test that was just widened cannot prove itself by
        # passing.
        | gen.stats_with_no_attribute()
    )

    #: A flat row supplies its stat to the tree it is in, and only to that tree.
    flat_in_tree: dict[str, set[str]] = {}
    for row in effects:
        if row["ValueKind"].strip().lower() == "flat":
            tree = row["Node"].split("_", 1)[0]
            flat_in_tree.setdefault(tree, set()).add(row["Stat"])

    #: Rows grouped by the node and the capstone option they belong to, because
    #: a capstone's three options are three separate things to take and one
    #: option being worth nothing is not excused by another option working.
    by_node: dict[tuple[str, int], list[dict]] = {}
    for row in effects:
        by_node.setdefault(
            (row["Node"], int(row.get("Option", 0) or 0)), []).append(row)

    worthless: list[str] = []
    for (node, option), node_rows in sorted(by_node.items()):
        tree = node.split("_", 1)[0]
        if tree not in per_class:
            continue
        supplied = (per_class[tree] | shared | for_everyone
                    | flat_in_tree.get(tree, set()))
        dead = [row for row in node_rows
                if row["ValueKind"].strip().lower() in ("increased", "more")
                and row["Stat"] not in supplied]
        if dead and len(dead) == len(node_rows):
            named = ", ".join(sorted({row["Stat"] for row in dead}))
            where = f"{node} option {option}" if option else node
            worthless.append(f"{where} increases only {named}")

    assert not worthless, (
        "These nodes are worth nothing to the class whose tree they are in. "
        "Every row on them increases a stat that class has no base for, so the "
        "modifier is applied, the arithmetic runs, and the result is the same "
        "as not having the node. A player spends points and no number moves.\n    "
        + "\n    ".join(worthless)
        + "\n\nEither give the class a base -- a flat row on a node in the same "
          "tree is how issue #1105 was fixed -- or take the node's rows off a "
          "stat it cannot have.")


def test_the_exempt_stats_are_read_from_the_engine():
    """The stats exempt from needing an attribute come out of the C++, not a copy.

    WHAT THIS GUARDS, AND IT IS THE PARSE RATHER THAN THE NAMES. `gen.
    stats_with_no_attribute()` reads
    `UCataclysmPlayerClassStats::StatsWithNoAttribute()` out of the engine source.
    If that accessor is renamed or reshaped, the regex stops matching. A parse
    that returned an empty set on failure would silently refuse every passive row
    that needs the exemption, and the error would name a data row rather than the
    parse -- which is the wrong place to look and the expensive kind of wrong.

    SO THE FUNCTION RAISES AND THIS CHECKS IT RETURNS SOMETHING, rather than
    checking for particular names. Naming them here would put back the second
    copy the whole change exists to remove: the point is that Python holds no
    list, so a name added or removed in the C++ needs no edit here.

    IT DOES ASSERT THE SHAPE, because a parse that matched the wrong construct
    could return real-looking rubbish. Every name is a lower-case stat identifier,
    which is what every stat name in this project is.

    WHAT IT CANNOT CHECK: that anything READS these stats. That is an exemption's
    promise, it is held in the engine by
    `Cataclysm.StatExemption.EveryStatWithNoAttributeIsActuallyRead`, and issue
    #1025 is what an unkept one costs.
    """
    names = gen.stats_with_no_attribute()

    assert names, (
        "the exempt-stat list parsed to nothing. gen.stats_with_no_attribute() "
        "raises rather than returning empty, so reaching this means the "
        "contract changed.")

    for name in names:
        assert re.fullmatch(r"[a-z][a-z0-9_]*", name), (
            f"{name!r} came out of the exempt-stat parse and is not shaped like "
            f"a stat name, so the regex is matching the wrong construct in "
            f"CataclysmPlayerClassStats.cpp.")


def test_every_engine_supplied_base_names_code_that_exists():
    """An exemption from the check above is a promise, and it can go unkept.

    WHAT WENT WRONG. Issue #1025. `ENGINE_SUPPLIED_BASES` exempted
    `damage_to_bleeding_window` from `test_every_stat_is_one_the_game_supplies`
    and said the base was "UCataclysmDamageConversion::BaseWindowSeconds, passed
    to StatForSkill". No code passed it. `BaseWindowSeconds` was referenced only
    by two test files, so the stat's base really was zero, The Breaking Point
    opened a conversion window of zero seconds, and the node converted nothing
    for as long as it existed. The exemption silenced the check and nothing kept
    the other side of the bargain.

    WHAT THIS CHECKS AND WHAT IT CANNOT. Every `Namespace::Symbol` an entry names
    has to appear somewhere in `game/Source/`, so an entry cannot point at code
    that is not there. It CANNOT check that the code is ever called, which is
    exactly what went wrong -- `BaseWindowSeconds` existed the whole time. That
    half is held in the engine by
    `Cataclysm.PlayerStats.EveryEngineSuppliedBaseReachesACharacter`, which spawns
    a character and reads the value back off its attribute.

    IT ALSO REFUSES AN ENTRY THAT NAMES NO SYMBOL AT ALL. The old value's second
    half, "passed to StatForSkill", named a function rather than the code doing
    the passing, which is how it read as an explanation while explaining nothing.
    """
    source = REPO_ROOT / "game" / "Source"
    assert source.is_dir(), f"{source} is missing"

    text = "\n".join(
        path.read_text(encoding="utf-8", errors="replace")
        for path in source.rglob("*")
        if path.suffix in {".h", ".cpp"}
    )

    assert gen.ENGINE_SUPPLIED_BASES, (
        "ENGINE_SUPPLIED_BASES is empty, so this check has nothing to check. "
        "A guard over an empty list cannot fail."
    )

    for stat, supplier in gen.ENGINE_SUPPLIED_BASES.items():
        symbols = re.findall(r"\b(U?[A-Za-z]\w*::\w+)", supplier)
        assert symbols, (
            f"the ENGINE_SUPPLIED_BASES entry for {stat!r} says {supplier!r}, "
            "which names no Namespace::Symbol. An entry has to say which code "
            "supplies the base so a reader can go and look at it."
        )
        for symbol in symbols:
            assert symbol in text, (
                f"the ENGINE_SUPPLIED_BASES entry for {stat!r} names "
                f"{symbol!r}, which does not appear anywhere in game/Source/. "
                "Either the code was renamed or the entry was never true."
            )


def test_every_required_tag_is_declared(effects, declared_tags):
    """An undeclared tag matches nothing, so the modifier applies to nothing."""
    for row in effects:
        for tag in (part.strip() for part in row["RequiredTags"].split(",")):
            if not tag:
                continue
            assert tag in declared_tags, (
                f"{row['Name']} requires the tag {tag!r}, which the workbook's "
                "Tags sheet does not declare. A required tag nothing carries "
                "means the modifier applies to nothing at all."
            )


def test_the_coverage_is_what_it_was_measured_to_be(effects, nodes):
    """How much of the passive tree actually grants anything.

    THIS IS THE NUMBER THE WHOLE FEATURE SHOULD BE JUDGED ON, so it is pinned
    rather than left to drift. Issue #939 measures why the rest are not here:
    most nodes are not stat modifiers under any authoring scheme. They change a
    rule, generate a class resource, or apply only in a condition the three
    buckets cannot express.

    Raise both numbers deliberately when more are authored.
    """
    assert len(effects) == AUTHORED_ROWS, (
        f"{EFFECTS_CSV.name} holds {len(effects)} rows and this test expects "
        f"{AUTHORED_ROWS}. If that is deliberate, raise AUTHORED_ROWS here and "
        "say what changed in the pull request."
    )

    with_an_effect = {row["Node"] for row in effects}
    assert len(with_an_effect) == AUTHORED_NODES, (
        f"{len(with_an_effect)} of the {len(nodes)} passive nodes have an "
        f"authored effect and this test expects {AUTHORED_NODES}. This is the "
        "number the whole feature is judged on, so raise AUTHORED_NODES "
        "deliberately and say what changed in the pull request."
    )
    assert len(nodes) == TOTAL_NODES, (
        f"there are now {len(nodes)} passive nodes, not {TOTAL_NODES}. Raise "
        "TOTAL_NODES here; the share that does anything is what this file is "
        "about and it cannot be read without both numbers."
    )


def test_the_option_coverage_is_what_it_was_measured_to_be(effects, nodes):
    """How many capstone options actually grant something.

    THE NUMBER `AUTHORED_NODES` CANNOT SEE. That one counts nodes, and a capstone
    counts once if any of its three options has a row, so a capstone with one
    authored option reads as done. Issue #1066: the Masochist tree was reported
    as 74 of 74 nodes granting something while four of its twelve options granted
    nothing, and the project owner found out by taking Water to Blood in play and
    getting no health, no conversion and a mana pool that was still there.

    A CAPSTONE OPTION IS A SEPARATE PROMISE. Each is a permanent choice with its
    own sentence, so an unauthored one is a whole decision that does nothing --
    not a rough edge on a node that mostly works.

    Raise both numbers deliberately when more are authored.
    """
    named = set()
    for row in nodes.values():
        if row["Kind"] != "capstone":
            continue
        for index in (1, 2, 3):
            if row[f"Option{index}Name"].strip():
                named.add((row["Name"], index))

    granting = set()
    for row in effects:
        option = row["Option"].strip()
        if option and option != "0":
            granting.add((row["Node"], int(float(option))))

    # AN EFFECT ROW ON AN OPTION NOBODY NAMED IS ITS OWN FAULT, and it is checked
    # here rather than left to the count: the row would apply to a choice a
    # player can never be offered, and `AwaitsAnOptionChoice` refuses a capstone
    # that names nothing, so it would be dead data nothing reports.
    orphans = sorted(granting - named)
    assert not orphans, (
        f"these effect rows are on capstone options that have no name: {orphans}. "
        "Either name the option in the Passive Nodes sheet or remove the row."
    )

    assert len(named) == NAMED_OPTIONS, (
        f"{len(named)} capstone options are named and this test expects "
        f"{NAMED_OPTIONS}. Raise NAMED_OPTIONS here; the share that does "
        "something cannot be read without both numbers."
    )

    assert len(granting) == AUTHORED_OPTIONS, (
        f"{len(granting)} of the {len(named)} named capstone options grant "
        f"something and this test expects {AUTHORED_OPTIONS}. This is a number "
        "the whole feature is judged on, so raise AUTHORED_OPTIONS deliberately "
        "and say what changed in the pull request."
    )


def test_at_least_one_effect_is_scoped_by_a_tag(effects):
    """The Required Tags column is exercised rather than merely present.

    ONE ROW USES IT: the Saboteur's Bigger Traps, whose description scopes its
    area of effect "for traps". Without a row that uses it, the column and the
    code that reads it would both be untested, and the first node that needed
    scoping would find out whether it worked the hard way.
    """
    scoped = [row for row in effects if row["RequiredTags"].strip()]
    assert scoped, (
        "No passive effect requires a tag, so nothing exercises the Required "
        "Tags column or the code that turns it into a modifier's required "
        "tags. If the last scoped node was deliberately removed, delete this "
        "test with it rather than leaving the column untested."
    )


#: A NODE SENTENCE'S THRESHOLD CLAUSE, "At 4 points: ...". Issue #1755. AND "From 6 points: ...", Tinkerer's since the
#: owner's Saboteur tree edit of 2026-12-21, whose figure is paid again for each point from that one on.
AT_N_POINTS = re.compile(r"\b(?:At|From) (\d+) points:")

#: A NODE SENTENCE'S STEP CLAUSE, "... for every 2 points". It was the shape of
#: the project owner's rule of 2026-11-24 (question 4 of the Masochist audit): a
#: per-point value below 1 became a whole number granted at every Nth point, one
#: row per step. The owner reversed that rule on 2026-12-20 (every point pays,
#: decimals allowed), and `test_no_node_says_for_every_n_points` now fails on any
#: node sentence this pattern matches.
FOR_EVERY_N_POINTS = re.compile(r"\bfor every (\d+) points\b")


#: THE ROWS THAT STATE A FIGURE ONCE, FROM THE FIRST POINT, BESIDE A ROW ON THE
#: SAME STAT PAID PER POINT, by node and stat, with the words of the node that
#: say so. The Death trees' slice C3c (2026-11-25): Borrowed Step's cost is 40
#: once and -2 a point. A row paid once by mistake fails the check below; one
#: named here passes only with these words in its sentence and its per-point
#: partner in the sheet.
STATED_ONCE_BESIDE_A_PER_POINT_ROW = {
    ("Shadow_basic_c_c0", "movement_on_cooldown_fervour_cost"): "40 Fervour, reduced by 2 per point",
}


#: Rows granting a fixed figure once from a node's first point: `MinPoints` 1,
#: on a node of several points whose sentence states the figure with no "per
#: point" and no "At N points". Aura of Pain, slice D, 2026-11-24: "+5% aura
#: retaliation damage per point. Enemies within 3 meters take retaliation
#: damage ..." -- the 3 metres is the aura's radius at any number of points, so
#: it is granted once, where a per-point row would make it 24 metres at 8.
#:
#: AND TWO DRAINS, the War riders of 2026-11-25: Titan's Grip's "drain 4
#: additional Fervour per second" and Steeled Resolve's "This bonus drains 5
#: Fervour per second while active" are each one rate, whatever the points; the
#: bonus beside each is the per-point figure.
#: A node written as one row for each point count, because a value per point grows something no column multiplies by
#: the points: Gash (the War trees' engine slice E2, 2026-11-27), "2 seconds per point" of a placed stack's
#: duration, so each point count is its own row from that count (Min Points) to the next (Max Points). Its sentence
#: names no threshold, and none is meant.
ONE_ROW_FOR_EACH_POINT_COUNT = {"Berserker_dw_006": "Gash's wound lasts 2 seconds per point"}

FIXED_FROM_THE_FIRST_POINT = frozenset({
    # LINGERING ROT'S "rotting ground for 4 seconds" (the "every point pays" batch, 2026-12-20): one figure from the
    # first point, because half a second of ground is gone before its first damage; its damage is the per-point part.
    ("Necromancer_basic_ch_a1", "minion_detonation_rot_seconds"),
    # MADE ROOM'S DETONATION ON RELEASE (the finishing of the Death Cataclysm, slice C, 2026-11-26): "A minion of yours
    # that is released to make room for another detonates as it goes" is one switch whatever the points; the two
    # increases beside it are the per-point figures.
    ("Necromancer_basic_ch_stem1", "minion_detonates_when_released"),
    # SOUL FUEL'S "spend up to 10 Fervour", one figure whatever the points; its
    # damage is the "for every 4 points" series (the Death finish slice A, 2026-11-26).
    ("SoulCollector_basic_spine_009", "skill_fervour_spend"),
    # THE SABOTEUR'S TRAP TIMING, 2026-11-25: Delayed Fuse's extra second and its
    # flag are one figure whatever the points.
    ("Saboteur_basic_trap_ql_003", "trap_arming_seconds_added"),
    ("Saboteur_basic_trap_ql_003", "traps_not_set_off_while_arming"),
    # SKULL SPLITTER, DEATHMARK AND BLOOD PRICE, 2026-11-25: each cost, cap and
    # length is one figure whatever the points; Skull Splitter's cap of 4 stops at
    # 5 points (Max Points), where its 6 begins.
    ("Berserker_twoh_003", "crit_armor_fervour_cost"),
    ("Berserker_twoh_003", "crit_armor_stack_cap"),
    ("Berserker_twoh_003", "crit_armor_seconds"),
    ("Berserker_crit_004", "deathmark_fervour_cost"),
    ("Berserker_crit_004", "deathmark_seconds"),
    ("Berserker_trunk_008", "blood_price_seconds"),
    ("Bulwark_basic_tw_t3_001", "retaliation_radius_metres"),
    ("Berserker_twoh_011", "fervour_drain_per_second"),
    ("Bulwark_basic_trunk_009", "fervour_drain_per_second"),
    # AND WARMONGER'S "each enemy within melee range drains 3 additional Fervour
    # per second", 3 for each enemy whatever the points (the Fervour spends,
    # 2026-11-25).
    ("Berserker_twoh_016", "fervour_drain_per_second"),
    # AND THE FERVOUR SPENDS' ONCE-ONLY FIGURES, 2026-11-25: Iron Will's
    # negation and its 20 (the point figure is the -2 beside it); Cleave's 180
    # degrees and its cost of 5 (the 10 degrees and the gain of 3 are a point
    # each); Blood Tithe's 50% maximum health and its 5 per 100.
    ("Bulwark_basic_ic_resolve_001", "block_negation_chance"),
    ("Bulwark_basic_ic_resolve_001", "fervour_cost_per_negated_block"),
    ("Berserker_twoh_004", "strike_arc_at_least_degrees"),
    ("Berserker_twoh_004", "fervour_cost_per_extra_enemy_hit"),
    ("Bulwark_basic_jg_resolve_001", "max_health"),
    ("Bulwark_basic_jg_resolve_001", "fervour_lost_to_regeneration"),
    ("Bulwark_basic_jg_resolve_001", "regeneration_per_fervour_loss"),
    # AND VENGEFUL DISCHARGE'S DRAIN AND PULSE RADIUS, each one figure whatever
    # the points; the 3% beside them is the per-point one (2026-11-25).
    ("Bulwark_basic_tw_resolve_001", "retaliation_pulse_drain_per_second"),
    ("Bulwark_basic_tw_resolve_001", "retaliation_pulse_radius_metres"),
    # AND THE WAR TREES' DATA ROWS (2026-11-27), each one figure whatever the points: Bloodlust's "While in Frenzy
    # kills also restore 5 Fervour", Overkill's 2-second window, Chain Reaction's 8 metres, and Synchronized's second
    # half (its radius). Overkill's "+5% damage" a stack says no "per point", so it is 5 whatever the points. Action rows
    # have no stat, so they are named with an empty one.
    ("Berserker_dw_016", ""),
    # AND WEAVING'S "While in Frenzy, each stack you gain costs 3 Fervour", 3 whatever the points since the owner's
    # Berserker tree edit of 2026-12-21; until then it was paid per point, 24 at its 8 points.
    ("Berserker_dw_003", ""),
    ("Saboteur_basic_trunk_002", "fervour_overflow_attack_speed_seconds"),
    ("Saboteur_basic_trunk_002", "attack_damage"),
    ("Saboteur_basic_trunk_002", "spell_damage"),
    ("Saboteur_basic_trap_qty_002", ""),
    ("Saboteur_basic_gadget_mid_003", ""),
    # AND ENGINE SLICE E1'S (2026-11-27): Dancing Blades' "drains 2 additional Fervour per second" for each enemy,
    # Iron Mind's "generates 10 Fervour" and Outnumbered's 4 metres, each one figure whatever the points.
    ("Berserker_dw_007", "fervour_drain_per_second"),
    ("Bulwark_basic_jg_t1_002", ""),
    ("Bulwark_basic_tw_stem_004", "retaliation_radius_metres"),
    # AND THE WAR TREES' WINDOW 2 (2026-11-28), each one figure whatever the points: Steady Power's "Each active gadget
    # reserves 2 more Fervour while it stands" (the 0.5% beside it is the per-point one; until the Saboteur rework's slice
    # (b), 2026-12-03, it drained 1 a second); Overcharge's and Overclock's "+10% ... per Fervour reserved" and "+10%
    # attack speed for each Fervour reserved", whose "per point" is in the Fervour the action already multiplies; and
    # Reinforced Housing's reserve of 15, from which its own stat takes 1 a point.
    ("Saboteur_basic_gadget_sus_001", "gadget_extra_reserve"),
    ("Saboteur_basic_gadget_stem_004", "attack_damage"),
    ("Saboteur_basic_gadget_stem_004", "spell_damage"),
    ("Saboteur_basic_gadget_dep_002", "minion_attack_speed"),
    ("Saboteur_basic_trap_ql_002", "trap_reuse_fervour_cost"),
})


def test_a_row_from_n_points_is_on_a_node_whose_sentence_says_at_n_points(
        effects, nodes):
    """A row with `MinPoints` belongs to a node that says "At N points:", with
    that N. Issue #1755.

    THE THRESHOLD IS A NUMBER NOTHING ELSE CHECKS. The value check looks for the
    row's figure in the sentence, and "At 4 points: +5%" holds the 5 whether the
    row applies from 4 points, from 3, or per point from the first. So a
    threshold written as 3, or left out, passes every other check here and
    grants the clause at the wrong point, or eight times over.
    """
    wrong = []
    for row in effects:
        min_points = int(float(row.get("MinPoints", 0) or 0))
        if not min_points or row["Node"] in ONE_ROW_FOR_EACH_POINT_COUNT:
            continue
        # A FIXED FIGURE FROM THE FIRST POINT, which the sentence states with no
        # "per point" and no threshold. See `FIXED_FROM_THE_FIRST_POINT`.
        if min_points == 1 and (row["Node"], row["Stat"]) in FIXED_FROM_THE_FIRST_POINT:
            continue
        sentence = nodes.get(row["Node"], {}).get("Description", "")
        # OR A FIGURE STATED ONCE BESIDE A PER-POINT ROW ON THE SAME STAT, from
        # the first point: "40 Fervour, reduced by 2 per point". Named one by
        # one with the words that make it so, and the per-point row must exist.
        once = STATED_ONCE_BESIDE_A_PER_POINT_ROW.get((row["Node"], row["Stat"]))
        if min_points == 1 and once and once in sentence and any(
                other["Node"] == row["Node"] and other["Stat"] == row["Stat"]
                and not int(float(other.get("MinPoints", 0) or 0)) for other in effects):
            continue
        said = [int(n) for n in AT_N_POINTS.findall(sentence)]
        # OR A STEP OF A "FOR EVERY N POINTS" SERIES, at a multiple of its N.
        steps = [int(n) for n in FOR_EVERY_N_POINTS.findall(sentence)]
        if min_points not in said and not any(min_points % n == 0 for n in steps):
            wrong.append(f"{row['Name']} applies from {min_points} points and "
                         f"its node's sentence says {said or 'no threshold'}")
    assert not wrong, wrong


def test_a_row_stopping_at_n_points_is_on_a_node_whose_sentence_says_at_n_points(effects, nodes):
    """A row with `MaxPoints` stops at a threshold its node names, "At N points:", with that N. The Saboteur's rows of
    2026-11-25: Durable Modifications' 3% a point above 50% stops at 4, where "At 4 points" doubles it. THE CONTROL is
    the first assertion: the check reads at least one such row."""
    stopping = [row for row in effects if int(float(row.get("MaxPoints", 0) or 0))]
    assert stopping, "no passive row stops at a number of points, so this check reads nothing"
    wrong = []
    for row in stopping:
        max_points = int(float(row["MaxPoints"]))
        said = [int(n) for n in AT_N_POINTS.findall(nodes.get(row["Node"], {}).get("Description", ""))]
        if row["Node"] in ONE_ROW_FOR_EACH_POINT_COUNT:
            continue
        if max_points not in said:
            wrong.append(f"{row['Name']} stops at {max_points} points and its node's sentence says "
                         f"{said or 'no threshold'}")
    assert not wrong, wrong


def test_no_node_says_for_every_n_points(nodes):
    """No passive node's sentence says "for every N points": a node pays from its first point. The project owner's
    ruling of 2026-12-20, through the coordinating session, and the "every point pays" batch that applied it rewrote
    the last thirteen such sentences as one row a point.

    THIS REPLACES `test_a_for_every_n_points_sentence_has_a_row_at_every_step` (2026-11-24), which held each such
    sentence to a row at every multiple of its N. With no sentence left it checked nothing, and its own control said
    so. THE CONTROL here is that the pattern still recognises the shape it bans, so a pattern broken into matching
    nothing cannot pass this for the wrong reason.
    """
    assert FOR_EVERY_N_POINTS.findall("+1% increased damage for every 2 points") == ["2"]
    ladders = sorted(name for name, node in nodes.items()
                     if FOR_EVERY_N_POINTS.search(node.get("Description", "")))
    assert not ladders, (f"{ladders} say 'for every N points'. A node pays from its first point (ruled 2026-12-20): "
                         f"write one row a point, decimals allowed, with the same total at full points.")


def test_every_demonic_at_n_points_clause_has_a_row_from_n_points(effects, nodes):
    """The other direction, for the three Demonic trees. Issue #1755.

    A clause with no threshold row is either unauthored or authored per point,
    and both grant it wrongly. The other trees are not held to it: their
    clauses are unauthored and the War trees are not being built.
    """
    demonic = {"Masochist", "Ravager", "Ritualist"}
    missing = []
    for name, node in nodes.items():
        if node.get("Tree") not in demonic:
            continue
        for n in {int(x) for x in AT_N_POINTS.findall(node.get("Description", ""))}:
            if not any(row["Node"] == name
                       and int(float(row.get("MinPoints", 0) or 0)) == n
                       for row in effects):
                missing.append(f"{name} says 'At {n} points:' and no row applies "
                               f"from {n} points")
    assert not missing, missing

#: The chances that roll on a hit and are asked WITH THE SKILL'S TAGS, through
#: `UCataclysmAilments::ChancesFor`. A row granting one of them reaches only the
#: skills its `RequiredTags` names, so that column is what scopes it. Issue #944.
#:
#: NOT EVERY ROW WHOSE NODE SAYS "MELEE". `bleed_on_crit_chance` is read off the
#: attribute and the code itself asks whether the blow was melee, and the
#: Onslaught and Every Swing Lands stats are melee by what reads them. Those
#: carry no tag and need none, so they are outside this list.
TAG_SCOPED_CHANCE_STATS = {"cripple_chance", "weaken_chance"}


def test_a_chance_on_melee_hit_is_scoped_to_melee(effects, nodes):
    """Issue #944. Six Ravager rows said "on melee hit" and required no tag, so
    their Cripple and Weaken chances rolled on spells and projectiles too.
    Attrition's two rows already carried `Type.Melee`; now every such row must.
    """
    checked = []
    wrong = []
    for row in effects:
        if row["Stat"] not in TAG_SCOPED_CHANCE_STATS:
            continue
        node = nodes[row["Node"]]
        option = row.get("Option") or "0"
        text = (node["Description"] if option in ("", "0")
                else node[f"Option{option}Description"])
        if not re.search(r"\bmelee\b", text, re.IGNORECASE):
            continue
        checked.append(row["Name"])
        if row["RequiredTags"] != "Type.Melee":
            wrong.append(f"{row['Name']} ({row['Stat']}) requires {row['RequiredTags']!r}")
    assert len(checked) == 8, (
        f"expected the six on-melee-hit rows and Attrition's two, found {checked}")
    assert not wrong, "a chance on a melee hit is not scoped to melee:\n" + "\n".join(wrong)


#: "+3% damage", "20% more damage", "+2% to all damage": a percentage of damage
#: that names no kind. The number is captured so a row is matched to the figure
#: its own sentence states for it.
PLAIN_DAMAGE = re.compile(r"(\d+(?:\.\d+)?)% (?:more |increased )?(?:to all )?damage\b")

#: The columns two rows have to share to be one bonus granted to two stats.
SAME_BONUS_COLUMNS = ("Node", "Option", "ValueKind", "ValuePerPoint", "RequiredTags", "Condition",
                      "ConditionValue", "Condition2", "ConditionValue2", "Scale", "ScaleStep",
                      "ScaleMaxSteps", "ScaleOffset", "MinPoints", "PerPointFrom")


def test_plain_damage_on_a_passive_node_is_attack_and_spell_damage(effects, nodes):
    """A node saying "damage" with no kind grants attack damage AND spell damage.

    THE OWNER'S RULING OF 2026-08-25 (`docs/DECISIONS.md`, "Increased damage" on
    a passive node means attack damage and spell damage): "a node granting it is
    therefore two rows ... one per stat, both the same value". The fifteen
    Demonic nodes saying it were written that way by hand, and nothing checked
    it: slice D of `plan_death_and_war.md` first wrote seven War nodes with
    attack damage alone, and every other check here passed them.

    WHAT IT READS: every `increased` or `more` row on attack or spell damage whose
    own sentence (the option's, for a capstone) states that row's figure as plain
    damage. Such a row needs a partner on the other stat sharing every column of
    `SAME_BONUS_COLUMNS`.

    A SENTENCE NAMING ATTACKS OR SPELLS IS LEFT OUT, because "your attacks deal
    20% more damage" is attack damage alone (the Ravager's First Onslaught), and
    a check that cannot tell that apart from plain damage would fire on it. So it
    can miss a node that says both; it cannot accuse one that is right.
    """
    def bonus(row: dict, stat: str) -> tuple:
        return (stat, *(str(row.get(column, "")).strip() for column in SAME_BONUS_COLUMNS))

    granted = {bonus(row, row["Stat"]) for row in effects}
    checked = []
    alone = []
    for row in effects:
        if row["Stat"] not in ("attack_damage", "spell_damage") or row["ValueKind"] not in ("increased", "more"):
            continue
        described = words_of(row, nodes).lower()
        if "attack" in described or "spell" in described:
            continue
        figure = f"{abs(float(row['ValuePerPoint'])):g}"
        if figure not in {found.group(1) for found in PLAIN_DAMAGE.finditer(described)}:
            continue
        checked.append(row["Name"])
        other = "spell_damage" if row["Stat"] == "attack_damage" else "attack_damage"
        if bonus(row, other) not in granted:
            alone.append(f"{row['Name']}: {row['Stat']} {row['ValueKind']} {figure} has no {other} beside it: "
                         f"{described}")

    # THE CHECK REACHES ROWS AT ALL, and enough of them to cover both sources:
    # the Demonic nodes written by hand and the War nodes slice D wrote. Measured
    # 2026-11-25: 60 rows, 16 of them on War nodes (eight pairs, Prepared's among
    # them).
    assert len(checked) >= 60, f"the check read only {len(checked)} rows: {checked}"
    assert not alone, ("plain damage on a passive node is attack damage and spell damage, two rows of one bonus "
                       "(the owner's ruling of 2026-08-25):\n" + "\n".join(alone))


#: "Melee range" in a node is 4 metres: the coordinating session's ruling of
#: 2026-11-25, a sentence in the design document's Passive Class Trees.
MELEE_RANGE_METRES = 4.0


def test_a_reach_is_the_one_the_node_states(effects, nodes):
    """A row's `ReachMetres` is a distance its node's own sentence states.

    ADDED 2026-11-25 WITH WARMONGER AND CUT AND RUN, the first rows whose reach
    comes from a ruling rather than a number in the sentence. A reach decides
    which enemies count, and nothing at run time reports a wrong one: the count
    is simply smaller or larger than the sentence promises. Every other column
    a row carries is held to the sentence somewhere in this file; the reach was
    not.

    THE SENTENCE WRITES THE NUMBER, "4 metres" or "4 meters", OR "MELEE RANGE"
    FOR 4, per `MELEE_RANGE_METRES`. Measured 2026-11-25: 23 rows carry a reach,
    three of them Warmonger's and Cut and Run's, and every one states it this
    way.
    """
    checked = []
    wrong = []
    for row in effects:
        reach = float(row.get("ReachMetres") or -1)
        if reach <= 0:
            continue
        checked.append(row["Name"])
        words = words_of(row, nodes).lower()
        stated = any(f"{reach:g} {unit}" in words for unit in ("metre", "meter"))
        if not stated and not (reach == MELEE_RANGE_METRES and "melee range" in words):
            wrong.append(f"{row['Name']}: a reach of {reach:g} metres, and the node says: {words}")
    assert len(checked) >= 23, f"the check read only {len(checked)} rows with a reach: {checked}"
    assert not wrong, "a row's reach is not the one its node states:\n" + "\n".join(wrong)
