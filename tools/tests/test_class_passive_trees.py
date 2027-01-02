"""The six class passive trees in docs/, checked against the design document.

WHY THIS EXISTS. Issue #63 asked for a Demonic class passive tree, which is one
of the five Phase 1 vertical slice deliverables in section XV of
`docs/Cataclysm_GDD_v2.md`. Three class trees already existed --
`docs/Berserker_Class_Tree_Final.json`, `docs/Bulwark_Class_Tree_Final.json` and
`docs/Saboteur_Class_Tree_Final.json` -- and nothing checked any of them. They
were authored in March 2026, before this repository existed, and the structural
rules they follow were only written down in prose.

`docs/Masochist_Class_Tree_Final.json` is the fourth, added for #63. Writing it
meant reading the other three to work out the rules, and that reading is what
this file makes permanent.

`docs/Ravager_Class_Tree_Final.json` and `docs/Ritualist_Class_Tree_Final.json`
are the fifth and sixth, added on 2026-09-07 for issue #950. They complete the
Demonic damage type, which unlocks exactly those three classes and is the
vertical slice's type, and they give the Ravager -- the class every new
character starts on -- a tree of its own for the first time. They follow the
Masochist's shape rather than the March trees': the same node count, the same
limb topology and the same layered layout the project owner accepted on
2026-08-25 after asking for a tree that "grows like a tree".

WHAT A CLASS TREE IS. A node graph authored in the editor at
C:\\Projects\\PassiveTreeCreator and exported as JSON. Three node kinds: basic
nodes hold several points and give a per-point bonus, keystones hold one point
and change a rule, capstones are the four milestone choices at 25, 50, 100 and
200 points spent. Edges are dependencies: an edge from A to B with
`requiredPoints: 6` means B cannot be taken until 6 points sit in A.

WHAT THE DESIGN DOCUMENT SPECIFIES, in the "Passive Class Trees" section: "Each
class tree has approximately 74 nodes, 15 keystones, 4 capstone tiers (at
25/50/100/200 points), and a total of ~440 spendable points. The per-character
point budget is 230." The keystone rule is separate and exact: keystones
"require full investment in a parent node".

TWO REAL DEFECTS IN THE EXISTING TREES WERE FOUND BY WRITING THIS FILE, and both
were exempted by name below rather than hidden, so that the check still ran over
everything else and a NEW instance of either failed.

    #343  Two different Bulwark keystones were both named "Immovable Object".
          FIXED on 2026-08-14. The crowd control immunity keystone
          (`keystone_jg_t1`) kept the name, because that is what immovable
          plainly means, and the consecutive-block keystone (`keystone_ic_t2`)
          became "Unyielding Guard". `KNOWN_DUPLICATE_NAMES` is now empty and
          every tree is covered.
    #344  Saboteur's "Reinforced Housing" is a basic node using a "more"
          multiplier, which the design document reserves for gems, keystones
          and enchantments. Still exempted.

An exemption is a single named entry. Delete the entry when the issue is fixed;
the test then covers that tree too. The set itself stays, so a future deliberate
duplicate has somewhere to be declared with its issue number.

WHAT IS ASSERTED HERE.

    every class tree parses, is version 1.0, and carries the 230 point budget
    node counts, keystone counts and capstone counts are in range
    total spendable points is in range, and exceeds the budget, because
      specialisation is the point
    keystones and capstones hold exactly one point
    every capstone tier is 25, 50, 100 or 200 and each offers three choices
    no edge requires more points than its source node can hold
    a keystone's edge requires FULL investment in its parent
    the spendable part of the tree is one connected web reachable from a root
    capstones are not wired into the web, because a tier is reached by total
      points spent rather than by a path
    node ids and node names are unique within a tree
    basic nodes do not use "more" or "less" as a magnitude
    EVERY tree grants Fervour from exactly one node holding exactly one point
    the design document's generator table has a row for every tree that exists
    the Masochist tree specifically: it exists, and it has the two ways of
      filling Fervour that the project owner decided on
    the Ravager and Ritualist trees specifically: they exist, their starting
      nodes say both how Fervour fills and what empties it, and the Ritualist's
      grants maximum Fervour, because its army cap IS the Fervour pool

EVERY CLASS SHARES ONE RESOURCE, CALLED FERVOUR, since 2026-08-25. What a tree
owns is a generator -- how it fills Fervour and what that class adds about
emptying it -- rather than a resource of its own. Every tree's starting node
is named "Fervour" for that reason: they are six ways into one bar, not six
resources. `docs/DECISIONS.md` has the reasoning.
"""

from __future__ import annotations

import collections
import json
import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DOCS = REPO_ROOT / "docs"
GDD = DOCS / "Cataclysm_GDD_v2.md"

#: Every class tree in docs/. The empire tree is a different shape and has its
#: own checks in test_empire_tree_documents_agree.py.
#:
#: THE RAVAGER AND RITUALIST JOINED ON 2026-09-07, issue #950. They take the
#: Demonic damage type from one designed class of three to all three, which is
#: what the vertical slice needs, and they take the Ravager -- the class every
#: new character starts on -- from having no tree to having one.
#:
#: THE THREE DEATH TREES JOINED ON 2026-11-24: the Soul Collector, the
#: Necromancer and the Shadow, which the project owner approved that day. "Soul
#: Collector" is the first class name holding a space; its file is
#: `Soul_Collector_Class_Tree_Final.json`, which `tree_path` spells.
#:
#: THE SINGULARITY JOINED ON 2026-12-21, the first Void class with a tree,
#: approved by the project owner that day. AND THE AVATAR OF MADNESS ON 2026-12-22, approved that day.
CLASS_TREES = ("Berserker", "Bulwark", "Saboteur", "Masochist", "Ravager",
               "Ritualist", "Soul Collector", "Necromancer", "Shadow",
               "Singularity", "The Maw", "Avatar of Madness")

#: The tree issue #63 added, and the one the Phase 1 vertical slice needs.
DEMONIC_TREE = "Masochist"

#: The four capstone tiers, from the Passive Class Trees section of the GDD.
CAPSTONE_THRESHOLDS = (25, 50, 100, 200)

#: The per-character budget, from the same sentence.
POINT_BUDGET = 230

#: Empty since issue #343 was fixed on 2026-08-14. Two different Bulwark
#: keystones were both called "Immovable Object"; the crowd control immunity one
#: kept the name and the consecutive-block one became "Unyielding Guard".
#:
#: KEPT AS AN EMPTY SET rather than deleted with the entry. The test below reads
#: it, so removing it means rewriting the test, and the mechanism is the thing
#: worth keeping: a future deliberate duplicate has somewhere to be declared and
#: an issue number to carry. An empty set states that there are none today.
KNOWN_DUPLICATE_NAMES: set[tuple[str, str]] = set()

#: "20% more damage" and "50% less damage" are separate multipliers, where
#: "increased" joins one additive bucket. Since issue #344 the design document
#: permits both on any passive tree node; it still refuses them on a gear affix,
#: which `test_what_affixes_do_not_grant.py` holds.
#:
#: The pattern requires a number and a percent sign so that ordinary English --
#: "5 or more bleed stacks", "no more than once every 10 seconds", "more than 10
#: meters" -- does not match.
#:
#: THE COUNTS HERE WERE WRONG AND ARE NOW MEASURED BY A TEST. This comment said
#: "twenty-five nodes across the five trees contain the word and only ten are
#: magnitudes". Re-measured 2026-08-14 for issue #582: twenty-nine contained the
#: word and twenty were magnitudes. Both figures were wrong, and nothing noticed,
#: so `test_the_measured_wording_counts_are_still_right` now checks them.
MAGNITUDE_WORDING = re.compile(r"\d+\s*%\s+(?:more|less)\b", re.IGNORECASE)

#: How many strings across the five trees contain the bare word "more" or "less",
#: and how many use it as a percentage magnitude. Measured, not estimated.
#:
#: BOTH DROPPED BY ONE WHEN ISSUE #582 LANDED, because Thornwall's "by 5% more"
#: became "by 5%" and so stopped containing the word at all. The Saboteur
#: keystone kept its "more" and still counts in both.
#:
#: BOTH WENT UP BY ONE ON 2026-08-25, when the Masochist's upper-right section
#: was replaced. Two of the strings that went used the word and both were
#: magnitudes; three of the strings that arrived use it and all three are
#: magnitudes. All six are keystones, which is where the wording belongs: the two
#: basic nodes in the new section that reached for it were reworded instead, one
#: of them because a conditional damage bonus joins the increases bracket rather
#: than becoming a separate multiplier.
#:
#: BOTH WENT UP BY ONE AGAIN ON 2026-08-27, when all twelve Masochist capstone
#: options were rewritten. Issue #1031. Two of the old twelve used the word and
#: both were magnitudes: "50% less damage" in The Immortal Champion and "1% more
#: damage" in Apotheosis. FOUR of the new twelve contain it and THREE are
#: magnitudes -- Doctrine Made Flesh, Carnivore and Vessel Unbroken. The fourth
#: is Rock Bottom's "no more than once every 30 seconds", which is ordinary
#: English, and it is the reason these two counts are measured separately rather
#: than one being derived from the other.
#:
#: BOTH ROSE ON 2026-09-07, when the Ravager and Ritualist trees were added for
#: issue #950. Containing went 30 to 42 and magnitudes 21 to 27, so twelve new
#: strings use the word and half of them are magnitudes. The six magnitudes are
#: two Ravager keystones (Unbreaking's "15% less damage", In Among Them's "2%
#: more damage"), two options of the Ravager's 200 point capstone, one option of
#: the Ritualist's 100 point capstone and one of its 200 point capstone. The
#: other six are ordinary English -- "no more than once every 3 seconds", "three
#: or more enemies" -- which is again why the two are counted separately.
#:
#: NOT ONE BASIC NODE IN EITHER NEW TREE USES A MAGNITUDE, which is the practice
#: the 2026-08-25 rewrite settled rather than a rule written anywhere: a
#: conditional bonus on a basic node joins the increases bracket, and only
#: keystones and capstone options take a separate multiplier.
#:
#: BOTH ROSE BY ONE ON 2026-09-07, in the second change to those two trees
#: that day. ONE STRING IS RESPONSIBLE FOR BOTH, which is why they moved
#: together: the Ritualist's 100 point capstone option Hand of the Court was
#: replaced by Set the Pack On, "Enemies you have damaged in the last 2
#: seconds take 25% more damage from your minions". The option it replaced
#: contained neither word. Nothing else in that change added or removed one:
#: the other replacement, Shared Blood, grants energy shield and uses no
#: magnitude, and the vocabulary rewrite only exchanged "what you command"
#: for "minion".
#:
#: NODES_RELYING_ON_THE_WIDENED_RULE DID NOT MOVE, and that is not an
#: oversight. It counts NODES rather than strings, and The Third Pact was
#: already in it for its other option, Standing Apart's "25% less damage".
#: A second magnitude on a capstone already counted adds nothing to it.
#:
#: BOTH FELL ON 2026-09-08, when the Ravager's fire branch was replaced and
#: its four choice gates rewritten. Containing 43 to 42, magnitudes 28 to 26,
#: and the two counts moved by DIFFERENT amounts, which is the case this pair
#: exists to make visible. Two strings left and both were magnitudes -- the
#: Ravager's 200 point options Firestorm Made Flesh, "3% more damage" per
#: burning enemy, and The Whole Field, "2% more damage" per enemy struck. One
#: string arrived containing the word and it is NOT a magnitude: the basic node
#: Set Against It reads "while at 50 Fervour or more", which is ordinary
#: English. So containing lost two and gained one while magnitudes lost two and
#: gained none.
#:
#: CONTAINING ROSE BY FOUR ON 2026-09-16 AND MAGNITUDES DID NOT MOVE, when the
#: owner had the ten Ritualist nodes naming imps or thralls reworded to say
#: minion. Four of the ten new sentences use the word and none as a
#: magnitude: Room for One More's "30 more for your minions to reserve",
#: Press-Ganged's "no more than once every 10 seconds", Crowned's "5 less
#: Fervour, never less than 1" and The Swarm's "allows 2 more". None of the
#: four old sentences contained it. Rekindled and Sacrificial Ward already
#: said "no more than once" and still do.
#:
#: CONTAINING FELL BY ONE ON 2026-11-21 AND MAGNITUDES DID NOT MOVE, issue
#: #2787 branch B. The Swarm's "allows 2 more" became "Your minions reserve 12%
#: reduced Fervour.", which uses neither word: the coordinating session ruled
#: "reduced" rather than "less" because the percentages reaching a kind add.
#: The Fervour node's sentence changed the same day and uses neither word,
#: before or after.
#:
#: CONTAINING ROSE BY FOURTEEN AND MAGNITUDES BY SIX ON 2026-11-24, with the
#: Demonic tree rework the project owner approved that day. Magnitudes: seven
#: sentences gained one -- the Ravager's Wade In, Never Lets Go, Headlong and
#: Nowhere to Run (the owner's answer to question 5, "more" for the vows'
#: damage), the Masochist's Glutton ("1% more damage for every 10 Fervour"),
#: and the Ritualist's Grip of the Pact ("10% less damage") and Wall of
#: Servants ("1% less damage") -- and one lost it, Vessel of Plagues, whose "50%
#: more damage to you" drawback is gone. Seven more rewritten sentences still
#: carry one (Communion of Pain, Flesh Craver, Blood Tithe, Exsanguinate,
#: Doctrine Made Flesh, Carnivore, Set the Pack On). The other eight new
#: containing strings use the word as ordinary English: "50 or more Fervour"
#: (Unflinching, Ceaseless, Deep Reserves, Nothing Moves You), "three or more
#: enemies" (Plated, Thick Blood, Slow to Fall) and Thronged's "5 less Fervour".
#:
#: AND ROSE BY 34 AND 13 MORE THE SAME DAY, TO 93 AND 45, when the three
#: Death trees landed: 15 Necromancer strings contain the word and 7 are
#: magnitudes, 12 Soul Collector strings and 3, 7 Shadow strings and 3. Every
#: magnitude is on a keystone or a vow option except the Soul Collector's
#: starting node, "You deal 1% more damage for every 2 Fervour you hold", which
#: the coordinating session kept on "more" on 2026-11-24 as the class's own
#: Fervour rule. The other 21 are ordinary English,
#: "10 or more Fervour", "one more charge", "more than 4 metres".
#:
#: AND TO 95 AND 47 THE SAME DAY, for the Death classes' kill generator (slice
#: B): two keystones were reworded so their rows' buckets are in their words,
#: Hungry for the Strong ("100% more Fervour", which said "double") and Hoarder
#: ("50% less Fervour to decay", which said "half as fast"). Both are keystones,
#: so the count of nodes relying on the widened rule does not move.
#:
#: CONTAINING ROSE BY THREE AND MAGNITUDES BY ONE ON 2026-11-25, when the War vow
#: options' first slice wrote the Saboteur's twelve approved options into its
#: four oaths (`tools/apply_war_vow_sentences_2026_11_25.py`). Bolted Together's
#: "10% more damage for each gadget in it" is a magnitude; Cat's Cradle's "no
#: more than once every 4 seconds" and Counterfire's "No more than once a
#: second" are ordinary English. The same slice's five rewordings moved
#: neither count: Wrath Incarnate's R18 sentence still says "more than 10%", as
#: the sentence it replaced did, and the other four use neither word.
#:
#: CONTAINING ROSE BY ONE AND MAGNITUDES BY NONE ON 2026-11-25, when Titanfall's
#: ruled sentence R6 replaced its old one (`tools/apply_titanfall_sentence_2026_11_25.py`):
#: "more than 20% of your Maximum HP" is ordinary English. The old sentence used
#: neither word.
#:
#: SO 99 AND 48 SINCE THE DEATH LINE MET THE WAR LINE (the Death trees' bundle 3
#: merge, 2026-11-25): the four and the one the War line's sentences brought on
#: top of the Death line's 95 and 47.
#:
#: AND TO 103 AND 50 ON 2026-11-27, the Soul Collector keystone rework (issue
#: #2951, `tools/apply_soul_collector_keystones_rework_2026_11_27.py`): the tree's
#: strings containing the word went from 14 to 18 and its magnitudes from 5 to 7.
#: Hungry for the Strong's "100% more Fervour" and Hoarder's "50% less Fervour"
#: are gone; Death Made Flesh ("1% less damage"), Heavy Urn ("0.5% more damage"),
#: Trophy of the Strong ("20% more damage") and Reaper's Rhythm ("15% more damage
#: and take 10% less damage") are keystones that use a magnitude. The other two new
#: containing strings are ordinary English: Miser's Grip's and Cold Storage's "50
#: or more Fervour". Reaper's Rhythm's "5 or more kills" is on the same string as
#: its magnitudes.
#: 102 SINCE THE WAR TREES' ENGINE SLICE E1 (2026-11-27): R10 rewrote Open Wounds, whose old rider "Enemies with 5 or
#: more bleed stacks" was ordinary English, not a magnitude.
# 104 SINCE THE WAR TREES' RULED SENTENCES OF 2026-11-27: Flurry's (R11) and Spiteful's each say "more damage",
# and both rows are More multipliers (nth_attack_more_damage, next_retaliation_more).
# 103 SINCE THE WAR TREES' WINDOW 2 (2026-11-28): Siege Mode's ruled sentence (R19) drops "Moving more than 10
# meters", which used the word as ordinary English, so the magnitude count below is unchanged.
# 104 SINCE THE SABOTEUR REWORK'S SLICE (a) (2026-12-02): Thin Air's sentence says "enemies more than 10 metres away
# cannot target you", the word as ordinary English again, so the magnitude count below is unchanged.
# 106 SINCE THE SABOTEUR REWORK'S SLICE (b) (2026-12-03): Steady Power's "reserves 2 more Fervour" and Rapid
# Deployment's "to no less than 0" are new, each the word as ordinary English. Reinforced Housing's sentence was
# rewritten and still holds "20% more damage", so it was counted before and after. The magnitude count is unchanged.
# 105 SINCE THE OWNER'S EDIT OF THE EMPIRE TREE (2026-12-17): Imperial Command's "take 40% less Surge damage" became
# "Cities can now have up to 5 upgrades", which was a magnitude, so both counts fall by one.
# 106 SINCE THE OWNER'S EDIT OF THE SOUL COLLECTOR TREE (2026-12-19), slice 2: Claimed's "+1% increased damage per
# point" became "+1% more damage per point", a magnitude, so both counts rise by one.
# 105 SINCE THE OWNER'S EDIT OF THE SHADOW TREE (2026-12-20), slice S1: Arterial lost ", so more of it lands before a
# quick kill", which held the word and was no magnitude, so only this count falls.
# 106 SINCE THE SOUL COLLECTOR TREE'S SLICE 4 (2026-12-20): Generous Count's "Each Fervour threshold is reached 1 Fervour
# sooner per point" became "You require 10% less Fervour per point to reach each of your Fervour related thresholds", a
# magnitude, so both counts rise by one.
# 105 SINCE THE SOUL COLLECTOR TREE'S SLICE 5 (2026-12-20): Unbroken Chain's "allows 1 second more between kills" became
# "Kills in a chain may be 0.25 seconds further apart per point", and its "more" was ordinary English, so only this
# count falls.
# 104 SINCE THE OWNER'S RITUALIST TREE EDIT (2026-12-20): Room for One More lost ", which is 30 more for your minions
# to reserve", which held the word and was no magnitude, so only this count falls.
# 105 SINCE THE OWNER'S BULWARK TREE EDIT (2026-12-21): Titan's Blood's "Your HP regeneration is doubled" became "For
# every 10 seconds in continuous combat, you have 10% more Maximum HP, up to 50% more", a magnitude, so this count and
# NODES_RELYING_ON_THE_WIDENED_RULE rise by one.
# 106 SINCE THE OWNER'S BERSERKER TREE EDIT (2026-12-21): Unstoppable's "Attacks counted this way do not add more", the
# word as ordinary English, so only this count rises.
# 105 SINCE THE OWNER'S RAVAGER TREE EDIT (2026-12-21): Wade In's "2% more Attack Damage" and In Among Them's "2% more
# damage" are gone with their sentences, and Shoulder Through's says "no more than once a second", ordinary English.
# 119 SINCE THE SINGULARITY'S TREE (the same day): 14 of its strings hold the word. Five are magnitudes: the keystones
# Collapsing Star, Heavy Centre and Dense Matter, and the options Binary and Fixed Star. The other nine are ordinary
# English, such as "three or more enemies" and "more than 6 metres from you".
# 119 STILL AFTER THE OWNER'S NECROMANCER TREE EDIT (the same day): of six rewritten strings three keep the word in
# "five or more of your minions"; Grave Pact, Bone Armour and Strength in Numbers lose a magnitude each, and Bone
# Armour ("A hit of more than 10%"), Strength in Numbers ("never set off more of them") and the Bone Colossus vow ("a
# rarer creature's more") hold it as ordinary English.
# 113 SINCE THE OWNER'S MASOCHIST TREE EDIT (the same day): eight strings lose the word. Seven of them held a magnitude:
# the keystones Communion of Pain, Flesh Craver, Doctrine of Pain, Exsanguinate and Blood Tithe, and the options Glutton
# and Doctrine Made Flesh. The eighth is The Breaking Point's "more than once". Two gain it as ordinary English:
# Stigmatic ("more than 10% of your maximum health", "a third less damage") and Flagellant ("no more than").
# 118 SINCE THE OWNER'S SABOTEUR TREE EDIT (the same day): Saturation's, Mechanical Familiar's, Army of One's and
# Synchronized's "no more than once a second", the word as ordinary English, and Coordinated Strike's "8% more damage per
# point", a magnitude, so this count rises by five and the two below by one.
# 115 SINCE THE RAVAGER'S SIX NEW CAPSTONE OPTIONS (2026-12-22): Never Lets Go's and Headlong's "more damage", Thronged's
# "5 less Fervour" and Nothing Stops It's "no more than once" are gone, and Thronged's "six enemies or more" is new.
# 123 SINCE THE MAW'S TREE (2026-12-22): eight. Three are magnitudes: No Getting Up's "1.5% less damage", Strong
# Constitution's "4% less long" and the option Everything at Once's "10% more damage". The other five are a smaller or
# larger plain number, such as "0.1 less Fervour", or ordinary English, such as "less than 30 Fervour".
# 129 SINCE THE AVATAR OF MADNESS' TREE (the same day): six of its strings hold the word, all as
# ordinary English: "0.5 more Fervour" twice, "0.5 less Fervour", "5 more in each second", "50 or more" and "more than 6 metres".
# 132 SINCE THE OWNER'S NEW EMPIRE PASSIVES (2027-01-01): Quality over Quantity's "60% more experience and loot" and
# Architect of Greed's "3% more loot per point" are magnitudes; Marked Prey's "2 more items" is a plain number. The
# Collector's Decree says "one more modifier" where Tactical Entry's "50 or more floors" is gone.
STRINGS_CONTAINING_THE_WORD = 132
# 52 SINCE 2026-11-27: Flurry's and Spiteful's ruled sentences, as STRINGS_CONTAINING_THE_WORD says. 51 SINCE 2026-12-17:
# Imperial Command's "40% less", as the line above says. 52 SINCE 2026-12-19: Claimed's "+1% more damage", likewise.
# 53 SINCE 2026-12-20: Generous Count's "10% less Fervour", as STRINGS_CONTAINING_THE_WORD says.
# 54 SINCE THE OWNER'S BULWARK TREE EDIT (2026-12-21): Titan's Blood's "10% more Maximum HP", as
# STRINGS_CONTAINING_THE_WORD says.
# 51 SINCE THE OWNER'S RAVAGER TREE EDIT (2026-12-21): Wade In's and In Among Them's, as that line says, and Unbreaking's
# "15% less damage", whose new sentence still says "three or more enemies".
# 56 SINCE THE SINGULARITY'S TREE (the same day): its five, as STRINGS_CONTAINING_THE_WORD says.
# 53 SINCE THE OWNER'S NECROMANCER TREE EDIT (the same day): Grave Pact's "30% less damage", Bone Armour's "1% less
# damage taken" and Strength in Numbers' "1% more damage and 1% less damage taken" are gone.
# 46 SINCE THE OWNER'S MASOCHIST TREE EDIT (the same day): the seven that STRINGS_CONTAINING_THE_WORD names.
# 47 SINCE THE OWNER'S SABOTEUR TREE EDIT (the same day): Coordinated Strike's "8% more damage", as
# STRINGS_CONTAINING_THE_WORD says.
# 45 SINCE THE RAVAGER'S SIX NEW CAPSTONE OPTIONS (2026-12-22): Never Lets Go's "20% more damage" and Headlong's "50% more
# damage", as STRINGS_CONTAINING_THE_WORD says.
# 48 SINCE THE MAW'S TREE (the same day): its three, as STRINGS_CONTAINING_THE_WORD says.
# 50 SINCE THE OWNER'S NEW EMPIRE PASSIVES (2027-01-01): the two, as STRINGS_CONTAINING_THE_WORD says.
STRINGS_USING_IT_AS_A_MAGNITUDE = 50

#: A node that uses BOTH magnitude words for one number, as in "increased by 50%
#: more". Issue #582.
#:
#: WHY IT IS A FAULT RATHER THAN A STYLE PREFERENCE. The two words name different
#: places in the damage pipeline, `(base + flat) x (1 + increases) x more1 x
#: more2`. "increased" joins the additive bucket; "more" is its own multiplier. A
#: sentence using both for one number does not say which the number is, and the
#: two readings differ by a large factor on an invested character.
#:
#: THE 80 CHARACTER WINDOW AND THE FULL STOP MATTER. Without them a node that
#: legitimately grants an increase in one sentence and a "more" multiplier in
#: another would match. Measured 2026-08-14: with them, exactly the two nodes
#: issue #582 names matched and nothing else did.
BOTH_MAGNITUDE_WORDS = re.compile(
    r"(?:increas|reduc|decreas)\w*[^.]{0,80}?\d+\s*%\s+(?:more|less)\b",
    re.IGNORECASE)

#: How many non-keystone nodes use that wording. It was eight on 2026-08-14, when
#: issue #344 widened the rule to cover them: four basic nodes and four capstone
#: options across the Bulwark, Masochist, Saboteur and empire trees.
#:
#: SEVEN SINCE ISSUE #582 the same day. The eighth was Bulwark's Thornwall
#: capstone option, which said "increased by 5% more" and now says "increased by
#: 5%". It is the only one that left the Bulwark tree, so the widened rule is now
#: relied on by the Masochist, Saboteur and empire trees only.
#:
#: STILL SEVEN ON 2026-08-27, BUT NOT THE SAME SEVEN. Issue #1031 rewrote all
#: twelve Masochist capstone options, and the count happens to be unchanged
#: because one Masochist capstone left the list and another joined it. The
#: Second Vow left: its "50% less damage" clause was The Immortal Champion,
#: which is gone. The Third Vow joined: Doctrine Made Flesh grants "1% more
#: damage" per debuff. A count that does not move is exactly the case a reader
#: would assume nothing happened in, so the list is spelled out again below.
#:
#: The seven were Economic Zones, Salvage Protocol, The Imperial Vanguard and
#: Thrifty in the empire tree, The Third Vow and The Final Vow in the Masochist
#: tree, and Reinforced Housing in the Saboteur tree.
#:
#: TEN SINCE 2026-09-07, when the Ravager and Ritualist trees were added for
#: issue #950. The three that joined are all capstones -- the Ravager's The Final
#: Onslaught, and the Ritualist's The Third Pact and The Final Pact. Every one of
#: them wants a separate multiplier rather than an increase: two are 200 point
#: capstone options, which is the tier the design describes as "god-tier
#: mechanics", and the third is a flat conditional damage reduction that would
#: mean almost nothing in a bracket a character already fills from gear.
#:
#: Pinned exactly rather than as a floor, for the reason
#: `test_the_widened_rule_is_actually_relied_on` gives.
#:
#: NINE SINCE 2026-09-08. The Ravager's The Final Onslaught left, because both
#: of its options that used a magnitude were replaced -- Firestorm Made Flesh by
#: Both Hands Full, which grants a second two-handed weapon and states no
#: percentage, and The Whole Field by Nowhere to Run, which stops enemies
#: retreating and states none either. No Ravager node outside a keystone now
#: uses the wording at all, so the remaining nine are the empire tree's four,
#: the Masochist's two, the Ritualist's two and the Saboteur's one.
#:
#: THIRTEEN SINCE 2026-11-24, with the Demonic tree rework. Four joined, each
#: wanting a separate multiplier by the owner's answers that day: the Ravager's
#: The First Onslaught and The Final Onslaught (question 5: the vows' damage
#: clauses use "more"), and the Ritualist's Grip of the Pact ("enemies ... deal
#: 10% less damage", a cut the game applies as its own multiplier) and The
#: Second Pact, whose new Wall of Servants takes "1% less damage for each
#: minion you have, up to 20% less" (question 3).
#:
#: AND MORE SINCE 2026-11-24, when the three Death trees landed with six: the
#: Necromancer's First, Third and Final Rites, the Shadow's First Cut, and the
#: Soul Collector's First Vow (its third option's first threshold, "20% more
#: Area of Effect") and starting node ("1% more damage for every 2 Fervour you
#: hold"). The starting node is the only basic node among them.
#:
#: AND ONE MORE ON 2026-11-25: the Saboteur's Third Oath, for its option Bolted
#: Together, "one gadget ... that fires all their attacks with 10% more damage
#: for each gadget in it" (the twelve approved options, written that day). It
#: wants a separate multiplier: the merged gadget's damage grows with its count.
# 22 SINCE 2026-11-27: Flurry and Spiteful, as above.
# 23 SINCE 2026-12-19: the Soul Collector's Claimed, "+1% more damage per point for 4 seconds after you kill an enemy",
# by the owner's edit of the tree. It is a separate multiplier because the owner's sentence says "more".
# 24 SINCE 2026-12-20: the Soul Collector's Generous Count, "You require 10% less Fervour per point to reach each of
# your Fervour related thresholds", by the owner's edit of the tree (slice 4). Its "less" multiplies each threshold's
# figure, by 1 less the share (`FervourThresholdsReachedFor`).
# 25 SINCE THE OWNER'S BULWARK TREE EDIT (2026-12-21): the Bulwark's Second Oath, for its option Titan's Blood, "you
# have 10% more Maximum HP, up to 50% more" for every 10 seconds in combat. A separate multiplier: the approved sentence
# says "more", and its row is a More of 10 on maximum health a step.
# 27 SINCE THE SINGULARITY'S TREE (2026-12-21): two of its choices, by the sentences the owner approved. The Second
# Collapse, for Binary's two strikes of "35% less damage" each, and The Third Collapse, for Fixed Star's "30% more
# damage from you".
# 26 SINCE THE OWNER'S NECROMANCER TREE EDIT (the same day): the First Rite's Strength in Numbers no longer says "1% more
# damage and 1% less damage taken"; no other option of that node uses the wording.
# 25 SINCE THE OWNER'S MASOCHIST TREE EDIT (the same day): The Third Vow. Its options Glutton ("1% more damage for every 10
# Fervour") and Doctrine Made Flesh ("3% more damage") state no magnitude any more.
# 26 SINCE THE OWNER'S SABOTEUR TREE EDIT (the same day): Coordinated Strike, whose gadget "also attacks that enemy for 8%
# more damage per point". A separate multiplier: the approved sentence says "more", and the engine multiplies that one
# attack by it.
# 25 SINCE THE RAVAGER'S SIX NEW CAPSTONE OPTIONS (2026-12-22): its choice at 25 points, whose two "more damage" are gone.
# 28 SINCE THE MAW'S TREE (the same day), by the sentences the owner approved: No Getting Up, whose enemies "deal 1.5%
# less damage to you per point"; Strong Constitution, "last 4% less long"; and the choice at 100 points, whose Everything
# at Once deals "10% more damage" for each meal.
# 29 SINCE THE OWNER'S NEW EMPIRE PASSIVES (2027-01-01): Architect of Greed, whose enemies "drop 3% more loot per point",
# gold and materials included: a multiplier of its own, beside the player's Loot Quantity.
NODES_RELYING_ON_THE_WIDENED_RULE = 29


def tree_path(tree_name: str) -> pathlib.Path:
    """The tree's file, with a space in the class name written as an underscore,
    as `tools/generate_datatables.py`'s `tree_file` reads it."""
    return DOCS / f"{tree_name.replace(' ', '_')}_Class_Tree_Final.json"


def load(tree_name: str) -> dict:
    path = tree_path(tree_name)
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return json.loads(path.read_text(encoding="utf-8"))


@pytest.fixture(scope="module", params=CLASS_TREES)
def tree(request) -> tuple[str, dict]:
    return request.param, load(request.param)


def nodes_of(data: dict, kind: str) -> list[dict]:
    return [n for n in data["nodes"] if n["type"] == kind]


# --------------------------------------------------------------------------
# The shape the design document specifies
# --------------------------------------------------------------------------

def test_the_file_is_a_version_1_tree_with_the_stated_point_budget(tree):
    """The editor at C:\\Projects\\PassiveTreeCreator refuses any other version
    (`parseTreeJSON` in src/utils/serialization.ts), so a tree that fails this
    cannot be opened and edited at all."""
    name, data = tree
    assert data["version"] == "1.0", (
        f"{name}: the tree is version {data['version']!r}. The editor only "
        f"loads '1.0' and throws on anything else.")
    assert data["metadata"]["pointBudget"] == POINT_BUDGET, (
        f"{name}: the point budget is {data['metadata']['pointBudget']}, not "
        f"{POINT_BUDGET}. The design document sets one budget for every class "
        f"tree, and multiclassing spends the same pool across several trees, "
        f"so they cannot differ.")


def test_the_node_count_is_about_seventy_four(tree):
    """"Approximately 74 nodes." The three March trees are 71, 74 and 74, so
    the range is what "approximately" has meant in practice."""
    name, data = tree
    assert 70 <= len(data["nodes"]) <= 78, (
        f"{name}: {len(data['nodes'])} nodes. The design document asks for "
        f"approximately 74 and the existing trees are 71 to 74.")


#: How many keystones each tree has where it is not the design's 15. The Shadow
#: has 16 since its slice S3 (2026-12-20): the owner's edit removed Sidestep, a
#: 10-point BASIC node, and added Quick Ward, a one-point keystone, and the
#: coordinating session accepted 16 (C2) and amended the design document's
#: sentence to say so.
KEYSTONES_WHERE_NOT_FIFTEEN = {"Shadow": 16}


def test_there_are_exactly_fifteen_keystones(tree):
    """"15 keystones" is stated as a number rather than an approximation, and
    every tree hits it exactly, except the trees the design document names
    with their own count (`KEYSTONES_WHERE_NOT_FIFTEEN`)."""
    name, data = tree
    keystones = nodes_of(data, "keystone")
    expected = next((count for tree_name, count in KEYSTONES_WHERE_NOT_FIFTEEN.items()
                     if tree_name.lower() in name.lower()), 15)
    assert len(keystones) == expected, (
        f"{name}: {len(keystones)} keystones, not {expected}. Keystones are the "
        f"build-defining single-point nodes and the design document fixes the "
        f"count.")


def test_the_design_document_states_the_trees_with_their_own_keystone_count():
    """Each tree in `KEYSTONES_WHERE_NOT_FIFTEEN` is named in the design
    document's sentence with its count, so the exception is the design's and not
    only this file's."""
    design = (REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md").read_text(encoding="utf-8")
    for tree_name, count in KEYSTONES_WHERE_NOT_FIFTEEN.items():
        assert f"the {tree_name} has {count}" in design, (
            f"docs/Cataclysm_GDD_v2.md does not say the {tree_name} has {count} keystones")


def test_there_are_exactly_four_capstones(tree):
    """One per tier: 25, 50, 100, 200."""
    name, data = tree
    capstones = nodes_of(data, "capstone")
    assert len(capstones) == 4, (
        f"{name}: {len(capstones)} capstones, not 4. There is one per tier and "
        f"there are four tiers.")


def test_the_spendable_total_is_about_four_hundred_and_forty(tree):
    """"A total of ~440 spendable points." Berserker is 400 and Saboteur 396,
    so the floor is set by what shipped rather than by the sentence."""
    name, data = tree
    total = sum(n["data"]["maxPoints"] for n in data["nodes"])
    assert 390 <= total <= 460, (
        f"{name}: {total} spendable points. The design document asks for "
        f"about 440 and the existing trees are 396 to 440.")


def test_a_tree_holds_far_more_points_than_a_character_can_spend(tree):
    """The reason the budget matters. "The per-character point budget is 230,
    meaning players invest in roughly 53% of any tree -- specialization is
    required." A tree a character could fill would delete that."""
    name, data = tree
    total = sum(n["data"]["maxPoints"] for n in data["nodes"])
    assert total > POINT_BUDGET * 1.5, (
        f"{name}: {total} spendable points against a {POINT_BUDGET} point "
        f"budget. A character can reach {total / POINT_BUDGET:.0%} of the "
        f"tree. Specialisation stops being a choice when the tree is small "
        f"enough to fill.")


def test_keystones_and_capstones_hold_exactly_one_point(tree):
    """Both are declared `maxPoints: 1` in the editor's own types
    (src/types/nodes.ts). A keystone is a switch, not a scaling node."""
    name, data = tree
    for kind in ("keystone", "capstone"):
        for node in nodes_of(data, kind):
            assert node["data"]["maxPoints"] == 1, (
                f"{name}: {kind} {node['data']['name']!r} holds "
                f"{node['data']['maxPoints']} points. A {kind} is a "
                f"single-point node.")


# --------------------------------------------------------------------------
# Edges, and what an edge means
# --------------------------------------------------------------------------

def test_every_edge_is_a_dependency_carrying_a_point_requirement(tree):
    """There is one edge type. An edge with no `requiredPoints` would be read
    as zero by `isEdgeUnlocked` in the editor's pointsLogic.ts and would gate
    nothing."""
    name, data = tree
    for edge in data["edges"]:
        assert edge["type"] == "dependency", (
            f"{name}: edge {edge['id']} has type {edge['type']!r}. "
            f"'dependency' is the only edge type the editor knows.")
        assert isinstance(edge.get("data", {}).get("requiredPoints"), int), (
            f"{name}: edge {edge['id']} carries no integer requiredPoints, so "
            f"it gates nothing.")


def test_no_edge_asks_for_more_points_than_its_source_can_hold(tree):
    """An edge requiring 9 points from an 8 point node can never unlock, so
    everything beyond it is dead tree. Nothing in the editor prevents it."""
    name, data = tree
    by_id = {n["id"]: n for n in data["nodes"]}
    for edge in data["edges"]:
        source = by_id[edge["source"]]
        required = edge["data"]["requiredPoints"]
        assert required <= source["data"]["maxPoints"], (
            f"{name}: edge {edge['id']} needs {required} points in "
            f"{source['data']['name']!r}, which holds at most "
            f"{source['data']['maxPoints']}. Nothing past this edge can ever "
            f"be reached.")


def test_a_keystone_requires_full_investment_in_its_parent(tree):
    """The design document's node type table: keystones "Require full
    investment in a parent node." All four trees already do this, which is why
    it is asserted rather than recorded as a convention. It is the rule that
    makes a keystone expensive: reaching one costs the whole parent node."""
    name, data = tree
    by_id = {n["id"]: n for n in data["nodes"]}
    for edge in data["edges"]:
        target = by_id[edge["target"]]
        if target["type"] != "keystone":
            continue
        source = by_id[edge["source"]]
        assert edge["data"]["requiredPoints"] == source["data"]["maxPoints"], (
            f"{name}: keystone {target['data']['name']!r} unlocks at "
            f"{edge['data']['requiredPoints']} points in "
            f"{source['data']['name']!r}, which holds "
            f"{source['data']['maxPoints']}. The design document says a "
            f"keystone requires FULL investment in its parent.")


def test_the_spendable_tree_is_one_connected_web(tree):
    """A node no path reaches is unreachable however many points a character
    has. The check walks the edges as undirected, which is how the editor draws
    them, and starts from the node with no incoming edge."""
    name, data = tree
    web = [n["id"] for n in data["nodes"] if n["type"] != "capstone"]
    adjacency = collections.defaultdict(set)
    for edge in data["edges"]:
        adjacency[edge["source"]].add(edge["target"])
        adjacency[edge["target"]].add(edge["source"])

    incoming = collections.Counter(e["target"] for e in data["edges"])
    roots = [n for n in web if incoming[n] == 0]
    assert roots, f"{name}: every node has a parent, so the tree has no entry point."

    seen = {roots[0]}
    stack = [roots[0]]
    while stack:
        for neighbour in adjacency[stack.pop()]:
            if neighbour not in seen:
                seen.add(neighbour)
                stack.append(neighbour)

    stranded = sorted(set(web) - seen)
    assert not stranded, (
        f"{name}: {len(stranded)} nodes are not connected to the rest of the "
        f"tree and can never be taken: {stranded[:5]}")


def test_capstones_are_not_wired_into_the_web(tree):
    """A capstone tier is reached by TOTAL points spent anywhere in the tree,
    not by a path through it. Giving one a parent edge would add a second,
    contradictory condition. All four trees leave them free-standing."""
    name, data = tree
    capstone_ids = {n["id"] for n in nodes_of(data, "capstone")}
    wired = sorted(
        capstone_ids & {e["source"] for e in data["edges"]}
        | capstone_ids & {e["target"] for e in data["edges"]})
    assert not wired, (
        f"{name}: capstones {wired} have edges. A capstone unlocks on total "
        f"points spent, so an edge would gate it twice.")


# --------------------------------------------------------------------------
# Naming and wording
# --------------------------------------------------------------------------

def test_node_ids_are_unique(tree):
    """Two nodes sharing an id makes every edge touching it ambiguous."""
    name, data = tree
    counts = collections.Counter(n["id"] for n in data["nodes"])
    repeated = sorted(i for i, c in counts.items() if c > 1)
    assert not repeated, f"{name}: duplicate node ids {repeated}"


def test_node_names_are_unique_within_a_tree(tree):
    """A player, a build guide and any user interface all identify a node by
    its name. Two nodes sharing one inside a single tree cannot be told apart.

    Sharing a name ACROSS trees is normal here and is not checked: Bulwark and
    Berserker deliberately share eight, including "Iron Will" and "Colossus".

    KNOWN_DUPLICATE_NAMES holds the one real violation, issue #343. It is
    exempted by name rather than skipped, so a second duplicate anywhere --
    including a second one in Bulwark -- still fails this test."""
    name, data = tree
    counts = collections.Counter(n["data"]["name"] for n in data["nodes"])
    repeated = sorted(
        n for n, c in counts.items()
        if c > 1 and (name, n) not in KNOWN_DUPLICATE_NAMES)
    assert not repeated, (
        f"{name}: these node names appear more than once in the same tree: "
        f"{repeated}. Two nodes with one name cannot be told apart by a "
        f"player. If this is deliberate, it needs an issue and an entry in "
        f"KNOWN_DUPLICATE_NAMES.")


def nodes_relying_on_the_widened_wording_rule() -> list[str]:
    """Non-keystone nodes that use "more" or "less" as a magnitude.

    Every one of these was an undocumented exception until issue #344 was
    answered on 2026-08-14. Capstone option text is read as well as the node's
    own description, because a capstone's effects live in its options.

    The EMPIRE tree is included, unlike everywhere else in this file. Two of the
    four are there, and nothing else in the repository scans it for this.
    """
    found: list[str] = []
    paths = sorted(DOCS.glob("*_Class_Tree_Final.json"))
    paths.append(DOCS / "Empire_Development_Tree_Final.json")

    for path in paths:
        if not path.is_file():
            continue
        data = json.loads(path.read_text(encoding="utf-8"))
        for node in data["nodes"]:
            if node["type"] == "keystone":
                continue
            body = node["data"]
            texts = [body.get("description", "")]
            texts += [o.get("description", "")
                      for o in body.get("options", []) or []]
            if any(MAGNITUDE_WORDING.search(t or "") for t in texts):
                tree = (path.stem.removesuffix("_Class_Tree_Final")
                        .removesuffix("_Development_Tree_Final"))
                found.append(f"{tree}/{body['name']}")
    return sorted(found)


def test_the_design_document_permits_the_nodes_that_rely_on_it():
    """WHAT THIS USED TO ASSERT. Until 2026-08-14 this was
    test_basic_nodes_do_not_use_more_or_less_as_a_magnitude, and it forbade a
    basic node from saying "20% more damage", because section IV reserved that
    wording for "gems, passive tree KEYSTONES and enchantments". One Saboteur
    node broke it and was exempted by name in KNOWN_MAGNITUDE_WORDING.

    Issue #344 was answered on 2026-08-14 by widening the rule rather than
    rewording the node: every node in a passive tree may use it. So the old
    assertion now forbids something the design allows, and the property worth
    holding is the reverse one.

    THIS IS NOT A RESTATEMENT OF THE DOCUMENT. It finds the nodes first and only
    then requires the permission, so it fails in both directions: narrowing the
    rule back to keystones fails while those nodes exist, and it stops holding
    on its own if every one of them is reworded.
    """
    if not GDD.is_file():
        pytest.skip("the design document is not present")

    relying = nodes_relying_on_the_widened_wording_rule()
    if not relying:
        pytest.skip(
            "no node outside a keystone uses 'more' or 'less' as a magnitude, "
            "so nothing depends on the widened rule. If that is deliberate, "
            "this test has nothing left to hold.")

    gdd = GDD.read_text(encoding="utf-8")

    # THE ABSENCE CHECK IS THE LOAD-BEARING ONE. The permitted-sources phrase
    # appears TWICE -- once in section IV and once restated in the affix section
    # -- so requiring the wide form only would pass while one of the two had
    # been narrowed back. An adversarial run of exactly that break is what found
    # this: it changed section IV alone and every assertion still passed.
    assert "passive tree keystones" not in gdd, (
        f"{GDD.name} says the 'more' and 'less' wording is reserved for passive "
        f"tree KEYSTONES. It was widened to all passive nodes on 2026-08-14, "
        f"issue #344, and these {len(relying)} non-keystone nodes rely on the "
        f"wider rule: {relying}. Narrowing it makes every one of them an "
        f"undocumented exception.")
    assert gdd.count("gems, passive tree nodes and enchantments") == 2, (
        f"{GDD.name} states the permitted sources for 'more' and 'less' in two "
        f"places -- section IV and the affix section that restates it -- and "
        f"{gdd.count('gems, passive tree nodes and enchantments')} of them now "
        f"say 'gems, passive tree nodes and enchantments'. Both have to, or a "
        f"reader arriving at one of them gets a different rule. Issue #344.")
    assert "Every node in a passive tree may use that wording" in gdd, (
        f"section IV of {GDD.name} names the permitted sources without saying "
        f"plainly that basic nodes and capstones are included. That sentence "
        f"stops the next reader taking 'passive tree nodes' as shorthand for "
        f"keystones, which is what the rule used to say. Issue #344.")


def test_the_widened_rule_is_actually_relied_on():
    """A permission nothing uses is worth deleting, and the test above skips
    when nothing uses it. This says the skip is not the normal case, so a silent
    skip cannot quietly become the way that test always ends.

    PINNED EXACTLY rather than as a floor. A floor is what went wrong in issue
    #550: a number chosen once, never revisited, and eventually so far below the
    real count that the check could not fail. An exact count cannot rot that
    way, and the cost is a deliberate failure whenever a node is added or
    reworded -- which is the moment somebody should look at whether the rule
    still earns its place.

    It takes no tree fixture on purpose: the count is over all five trees at
    once, so running it per tree would assert the same thing four times."""
    relying = nodes_relying_on_the_widened_wording_rule()
    assert len(relying) == NODES_RELYING_ON_THE_WIDENED_RULE, (
        f"{len(relying)} non-keystone node(s) use 'more' or 'less' as a "
        f"magnitude, where {NODES_RELYING_ON_THE_WIDENED_RULE} did when issue "
        f"#344 widened the rule for them on 2026-08-14. Found: {relying}.\n\n"
        f"If a node was added, update the count here and check the new node "
        f"really wants a separate multiplier rather than 'increased'. If one "
        f"was reworded away, update the count and ask whether the widened rule "
        f"still has enough relying on it to be worth keeping.")


def test_every_node_has_a_name_and_a_description(tree):
    """An unnamed or undescribed node is a hole in the design that the file
    format will happily hold."""
    name, data = tree
    for node in data["nodes"]:
        assert node["data"]["name"].strip(), f"{name}: node {node['id']} has no name"
        assert node["data"]["description"].strip(), (
            f"{name}: node {node['id']} ({node['data']['name']!r}) has no "
            f"description, so nothing says what taking it does.")


# --------------------------------------------------------------------------
# The capstone tiers
# --------------------------------------------------------------------------

def test_the_capstone_tiers_are_twenty_five_fifty_one_hundred_and_two_hundred(
        tree):
    """The four thresholds are fixed by the design document. The three March
    trees record them in the capstone's description text; the Masochist tree
    records them in the `threshold` field as well, which is the field the
    editor reads. Either satisfies this, because the three older files cannot
    be re-exported without opening them in the editor."""
    name, data = tree
    found = []
    for node in nodes_of(data, "capstone"):
        threshold = node["data"].get("threshold")
        if threshold is None:
            matched = re.search(r"(\d+)\s+points", node["data"]["description"])
            assert matched, (
                f"{name}: capstone {node['data']['name']!r} states no point "
                f"threshold, in a `threshold` field or in its description.")
            threshold = int(matched.group(1))
        found.append(threshold)
    assert sorted(found) == list(CAPSTONE_THRESHOLDS), (
        f"{name}: capstone tiers are {sorted(found)}, not "
        f"{list(CAPSTONE_THRESHOLDS)}.")


# --------------------------------------------------------------------------
# The Demonic tree, added by issue #63
#
# The vertical slice in section XV of the design document targets the Demonic
# Cataclysm, so it needs a Demonic class tree. The three that existed are
# Berserker, Bulwark and Saboteur, which are all War classes.
# --------------------------------------------------------------------------

@pytest.fixture(scope="module")
def demonic() -> dict:
    return load(DEMONIC_TREE)


def test_a_demonic_class_tree_exists(demonic):
    """The Phase 1 line this file was written for. Before #63 the three trees
    in docs/ were all War classes and the slice had no tree to ship."""
    assert demonic["metadata"]["name"] == "Masochist Class Tree"


def test_the_masochist_capstones_offer_three_named_choices_each(demonic):
    """The design document: capstones are "One per tier (25/50/100/200 pts).
    Player chooses one of three options per tier."

    The three March trees say "Choose one of three oaths" in the description
    and record the oaths nowhere, so what the choices ARE is lost. This tree
    puts them in the `options` field, which is what the editor's decision node
    support (`isDecision` in src/types/nodes.ts) is for, and what
    Empire_Development_Tree_Final.json already does."""
    capstones = nodes_of(demonic, "capstone")
    assert len(capstones) == 4
    for node in capstones:
        assert node["data"].get("isDecision") is True, (
            f"Masochist capstone {node['data']['name']!r} is not marked as a "
            f"decision, so the editor will not offer its options.")
        options = node["data"].get("options") or []
        assert len(options) == 3, (
            f"Masochist capstone {node['data']['name']!r} offers "
            f"{len(options)} choices, not 3.")
        for option in options:
            assert option["name"].strip() and option["description"].strip(), (
                f"Masochist capstone {node['data']['name']!r} has a choice "
                f"with no name or no description.")


def test_every_capstone_in_every_tree_offers_three_named_choices(tree):
    """The rule `test_the_masochist_capstones_offer_three_named_choices_each` checks, for every tree.

    ISSUE #935: the Saboteur's four capstones said "Choose one of three oaths" and offered none, and no test noticed,
    because the check above was written for the Masochist tree alone. The issue asked for the twelve options to be
    written and this rule widened together, since widening it first fails the suite. Both landed on 2026-11-25, with
    the War vow options' first slice (`tools/apply_war_vow_sentences_2026_11_25.py` wrote the twelve approved on
    2026-11-24)."""
    name, data = tree
    capstones = nodes_of(data, "capstone")
    assert len(capstones) == 4, f"{name} has {len(capstones)} capstones, not 4"
    for node in capstones:
        assert node["data"].get("isDecision") is True, (
            f"{name} capstone {node['data']['name']!r} is not marked as a decision, so the editor will not offer its "
            f"options.")
        options = node["data"].get("options") or []
        assert len(options) == 3, f"{name} capstone {node['data']['name']!r} offers {len(options)} choices, not 3."
        for option in options:
            assert str(option.get("name", "")).strip() and str(option.get("description", "")).strip(), (
                f"{name} capstone {node['data']['name']!r} has a choice with no name or no description.")


def test_the_masochist_resource_is_anguish_and_the_tree_unlocks_it(demonic):
    """The design document requires every class to have a resource that "the
    passive tree unlocks and develops", and says they "are not optional stat
    bars, they are the engine of the build". Before this tree the Masochist had
    none: its prose said abilities cost health instead of mana, which is a
    substitution rather than a resource."""
    unlock = [n for n in demonic["nodes"] if n["data"]["name"] == "Fervour"]
    assert len(unlock) == 1, (
        "the Masochist tree has no single node named 'Fervour'. That node is "
        "what grants this class its way of filling the shared resource, and "
        "the design document requires the tree to grant it.")
    assert unlock[0]["data"]["maxPoints"] == 1, (
        "the Fervour node holds more than one point. Granting a way to fill "
        "resource happens once; Bulwark's Resolve node is the same shape.")


def test_anguish_has_the_two_generators_the_owner_decided_on(demonic):
    """THE CONSTRAINT THIS TREE WAS BUILT AROUND, and the one most likely to be
    lost, because it was decided outside the tree.

    `docs/DECISIONS.md`, 2026-08-04, "DECISION 4: the Masochist resource has
    two generators, and the passive tree decides which one a build leans on".
    Three shapes were put to the project owner -- built by taking damage, built
    by spending health, or no resource with power scaling off missing health --
    and the answer was BOTH generators. Everything else about the resource was
    left to this tree.

    A later edit that drops one generator would make the resource a straight
    copy of Bulwark's Resolve and would contradict a recorded decision."""
    unlock = next(n for n in demonic["nodes"] if n["data"]["name"] == "Fervour")
    rule = " ".join(unlock["data"]["description"].split())
    assert "lost to damage" in rule, (
        "the Fervour node no longer says the resource is generated by health "
        "lost to damage. That is one of the two generators the project owner "
        "decided on. See DECISION 4 in docs/DECISIONS.md, 2026-08-04.")
    assert "spent on a skill's cost" in rule, (
        "the Fervour node no longer says the resource is generated by health "
        "spent on a skill's cost. That is the second of the two generators "
        "the project owner decided on, and it is the half that makes the "
        "resource different from Bulwark's Resolve. See DECISION 4 in "
        "docs/DECISIONS.md, 2026-08-04.")


def test_both_generators_can_be_developed_separately_in_the_tree(demonic):
    """The other half of DECISION 4: "the passive tree decides which one a
    build leans on". Two generators nothing can scale separately is one
    generator with extra words, so the tree has to carry nodes for each.

    ONE NODE FOR THE COST SINCE THE OWNER'S EDIT OF 2026-12-21. Blood Tithe
    scaled it too and now shortens cooldowns for what skills cost; Flesh Craver
    left the other list the same way, which still holds two."""
    descriptions = [" ".join(n["data"]["description"].split())
                    for n in demonic["nodes"]]
    from_damage = [d for d in descriptions
                   if "Fervour gained from health lost to damage" in d]
    from_cost = [d for d in descriptions
                 if "Fervour gained from health spent" in d]
    assert len(from_damage) >= 2, (
        "fewer than two nodes scale the Fervour gained from health lost to "
        "damage. DECISION 4 requires the tree to be what decides which "
        "generator a build leans on.")
    assert len(from_cost) >= 1, (
        "no node scales the Fervour gained from health spent as an ability "
        "cost. DECISION 4 requires the tree to be what decides which "
        "generator a build leans on.")


def test_the_tree_says_what_decays_anguish(demonic):
    """Left open by DECISION 4 and settled here: healing removes it, at the
    same rate that losing health grants it. It is the only generator in the game
    whose emptying the player controls -- the Bulwark's Resolve and the
    Berserker's Fury empty on a timer out of combat, and the Saboteur's
    Preparation adds no emptying rule at all.

    It is also the rule that makes the Masochist's stat line make sense. It has
    by far the largest health regeneration of the three Demonic classes, 37.6
    per second against 2,526 maximum health, which is 1.49% per second, so a
    full pool of 100 empties in about 67 seconds standing still.

    THE POOL SIZE IS NO LONGER STATED ON THE NODE, and that assertion was
    removed rather than reworded. Since 2026-08-25 there is one shared resource,
    Fervour, and one pool -- 100 for every class, 150 for the Ritualist, in
    game/Data/ClassStats.csv. Four starting nodes each stating a base of 100
    would be four statements of one number. The node states the generator and
    what that generator adds about emptying, which is all it now owns.
    """
    unlock = next(n for n in demonic["nodes"] if n["data"]["name"] == "Fervour")
    rule = " ".join(unlock["data"]["description"].split())
    assert "healing, health regeneration included, removes" in rule, (
        "the Masochist's Fervour node no longer says what empties the resource "
        "for this "
        "class. Healing does, at 1 Fervour per 1% of maximum health restored. "
        "Fervour does not decay on its own, so without this rule a Masochist's "
        "bar would sit at maximum forever.")
    assert "1 Fervour for each 1% of maximum health restored" in rule, (
        "the Masochist's Fervour node no longer states the rate at which healing "
        "removes "
        "Fervour. It is the same rate losing health grants it, which is what "
        "makes healing and staying powerful the same resource spent twice.")


def test_the_gdd_class_resource_table_names_the_masochist_resource(demonic):
    """The design document's Class Resource Systems table listed only the three
    War classes. A reader of that table would conclude the Masochist has no way
    to fill the resource, which was true until issue #63.

    WHAT IT MATCHES CHANGED ON 2026-08-25 and the reason is worth keeping. The
    table used to give each class a resource of its own, so this asserted the row
    read "Masochist (Demonic) | Anguish". There is one resource now, called
    Fervour, and the table says how each class fills it. Nothing is named
    Anguish, Fury, Resolve or Preparation any more: keeping a name for the
    generator would put a word in front of the player that no bar bears.
    """
    if not GDD.is_file():
        pytest.skip("the design document is not present")
    document = " ".join(GDD.read_text(encoding="utf-8").split())
    assert "Masochist (Demonic) | 1 per 1% of maximum health lost to damage" in document, (
        "the Class Resource Systems table in docs/Cataclysm_GDD_v2.md does "
        "not have a row saying how the Masochist fills Fervour. Every class "
        "needs a way to fill it and the table is where a reader looks. "
        "Issue #63.")
    # A TABLE CELL, NOT THE BARE WORD. The document explains that nothing is
    # called Anguish any more, and a check for the bare word fails on the
    # sentence that says so. A cell is where a name would actually be given.
    for gone in ("Anguish", "Fury", "Resolve", "Preparation"):
        assert f"| {gone} |" not in document, (
            f"docs/Cataclysm_GDD_v2.md has a table cell naming {gone!r}. Every "
            f"class shares one resource called Fervour since 2026-08-25, and a "
            f"second name for it is the confusion that change removed.")


def test_the_gdd_counts_energy_shield_damage_as_health_lost_for_the_masochist():
    """Issue #2873. The project owner, 2026-11-24: "the massochist doesn't gain
    fervour with damage to energy shield, and it should." The coordinating
    session ruled the detail the same day: the shield's share counts exactly as
    health lost, per 1% of maximum HEALTH, and the shield recharging removes no
    Fervour.

    BOTH PLACES THE DESIGN STATES THE GENERATOR, because a reader reaches either
    first: the paragraph led by "A generator is a set of rates" and the class
    table's Masochist row. The game reads neither, so nothing at run time would
    notice the two disagreeing with the code or with each other.
    """
    if not GDD.is_file():
        pytest.skip("the design document is not present")
    document = " ".join(GDD.read_text(encoding="utf-8").split())

    start = document.find("**A generator is a set of rates, and each rate is its own stat.**")
    assert start != -1, (
        "docs/Cataclysm_GDD_v2.md no longer has the paragraph led by \"A "
        "generator is a set of rates\". It is where the Masochist's three rates "
        "are stated. Issue #2873.")
    end = document.find("**A rate is per percent of maximum health", start)
    paragraph = document[start:end if end != -1 else start + 4000]
    assert "Damage the energy shield absorbs counts as health lost to damage" in paragraph, (
        "the generator paragraph does not say that damage the energy shield "
        "absorbs fills the Masochist's Fervour as health lost does. The owner "
        "decided it on 2026-11-24. Issue #2873.")
    assert "The energy shield recharging removes no Fervour" in paragraph, (
        "the generator paragraph does not say that the energy shield recharging "
        "removes no Fervour, which the coordinating session ruled on 2026-11-24 "
        "with the rate. Issue #2873.")

    row = ("| Masochist (Demonic) | 1 per 1% of maximum health lost to damage, "
           "counting damage its energy shield absorbs as health lost,")
    assert row in document, (
        "the class table's Masochist row does not say that damage its energy "
        "shield absorbs counts as health lost. Issue #2873.")
    assert "The energy shield recharging removes none |" in document, (
        "the class table's Masochist row does not say that the energy shield "
        "recharging removes no Fervour. Issue #2873.")


# ---------------------------------------------------------------------------
# The other two Demonic trees, added by issue #950
# ---------------------------------------------------------------------------
#
# Demonic is the vertical slice's damage type and it unlocks three classes:
# Ravager, Ritualist and Masochist. Only the Masochist had a tree, and the
# Ravager is the class every new character starts on --
# `UCataclysmPlayerClassStats::StartingClassName` is `Ravager` and the console
# variable `Cataclysm.PlayerClass` defaults to it -- so the default character's
# own tree did not exist and the only one it could spend a point in belonged to
# another class. Both were added on 2026-09-07.

#: The two trees issue #950 added. Named rather than derived, so that deleting
#: one fails here instead of quietly shrinking every check that globs.
TREES_ADDED_BY_950 = ("Ravager", "Ritualist")


@pytest.mark.parametrize("tree_name", TREES_ADDED_BY_950)
def test_the_other_two_demonic_trees_exist(tree_name):
    """The line issue #950 was opened for. All three Demonic classes ship in the
    vertical slice with one weapon each -- Greataxe for the Ravager, Fist for the
    Masochist, Staff for the Ritualist -- and two of the three had nothing to
    spend a passive point on."""
    data = load(tree_name)
    assert data["metadata"]["name"] == f"{tree_name} Class Tree", (
        f"{tree_name}: the tree's metadata name is "
        f"{data['metadata']['name']!r}. The generated tables key a row on the "
        f"tree name, so it has to match the class.")


def test_every_tree_grants_fervour_from_exactly_one_node(tree):
    """"Every tree's starting node is now called Fervour, because they are four
    ways into one bar rather than four things." `docs/DECISIONS.md`, 2026-08-25.

    THIS GENERALISES A CHECK THAT NAMED THE MASOCHIST. There was one of these
    per tree and only the Masochist had one, so a tree could be added without a
    generator at all and nothing would say so -- which is exactly the state the
    Ravager and Ritualist were in before #950, described by the design document
    as "not optional stat bars, they are the engine of the build".

    A SECOND NODE OF THAT NAME IS A FAULT TOO, not only a missing one. Which
    node is a class's generator is what `Fervour` identifies, and two of them
    makes that ambiguous.
    """
    name, data = tree
    granting = [n for n in data["nodes"] if n["data"]["name"] == "Fervour"]
    assert len(granting) == 1, (
        f"{name}: {len(granting)} nodes are named 'Fervour', not 1. That node "
        f"is what grants this class its way of filling the shared resource, "
        f"and every tree has exactly one.")
    assert granting[0]["data"]["maxPoints"] == 1, (
        f"{name}: the Fervour node holds "
        f"{granting[0]['data']['maxPoints']} points. Granting a way to fill "
        f"the resource happens once.")


@pytest.mark.parametrize("tree_name", TREES_ADDED_BY_950)
def test_the_new_generators_say_both_how_they_fill_and_what_they_empty(tree_name):
    """A generator is two statements, not one. The design document: "What
    differs by class is how it is filled and what it is spent on", and
    separately "Fervour does not decay. A class may add a rule that changes
    that, and it says so on its own starting node rather than the resource
    carrying it."

    So a starting node that says only how it fills has left half the generator
    unstated, and a reader cannot tell whether the class keeps the default of
    not decaying or whether somebody forgot to say. Both of these say which.
    """
    data = load(tree_name)
    text = [n["data"]["description"] for n in data["nodes"]
            if n["data"]["name"] == "Fervour"][0]

    assert "generate" in text.lower() or "generates" in text.lower(), (
        f"{tree_name}: the Fervour node does not say what generates it. "
        f"It reads: {text!r}")

    empties = ("decay", "does not decay", "empties", "removes")
    assert any(word in text.lower() for word in empties), (
        f"{tree_name}: the Fervour node says how the bar fills and says "
        f"nothing about it emptying. Every other generator states one or the "
        f"other -- the Saboteur's says 'Nothing. Fervour keeps its default of "
        f"not decaying' rather than staying silent. It reads: {text!r}")


# ---------------------------------------------------------------------------
# The three Death trees, added 2026-11-24
# ---------------------------------------------------------------------------

#: The three trees the project owner approved on 2026-11-24. Named rather than
#: derived, for the reason `TREES_ADDED_BY_950` gives.
TREES_ADDED_ON_2026_11_24 = ("Soul Collector", "Necromancer", "Shadow")


@pytest.mark.parametrize("tree_name", TREES_ADDED_ON_2026_11_24)
def test_the_three_death_trees_exist_under_their_class_names(tree_name):
    """The metadata name is the class's name, space included, as
    `UCataclysmCharacterCreation::ClassesByDamageType` spells it. The file name
    is the one thing that writes the space as an underscore."""
    data = load(tree_name)
    assert data["metadata"]["name"] == f"{tree_name} Class Tree"
    assert tree_path(tree_name).name == (
        f"{tree_name.replace(' ', '_')}_Class_Tree_Final.json")


@pytest.mark.parametrize("tree_name", TREES_ADDED_ON_2026_11_24)
def test_the_death_generators_say_both_how_they_fill_and_what_they_empty(tree_name):
    """The same two statements `test_the_new_generators_say_both_how_they_fill_
    and_what_they_empty` asks of the Ravager and the Ritualist. Two of the three
    Death classes add a decay; the Necromancer keeps the default and says so."""
    text = [n["data"]["description"] for n in load(tree_name)["nodes"]
            if n["data"]["name"] == "Fervour"][0].lower()
    assert "generate" in text, f"{tree_name}: the Fervour node says nothing fills it"
    assert any(word in text for word in ("decay", "does not decay", "empties", "drains")), (
        f"{tree_name}: the Fervour node says nothing about emptying: {text!r}")


def test_no_death_vow_promises_a_stat_this_game_does_not_have():
    """There is no cast speed in this game (issue #1000). The approved Soul
    Collector draft said "Attack and Cast Speed" four times, which were made
    "Attack Speed" when the tree landed; this keeps a fifth from arriving."""
    for tree_name in TREES_ADDED_ON_2026_11_24:
        for node in load(tree_name)["nodes"]:
            body = node["data"]
            texts = [body["description"]] + [o["description"]
                                            for o in body.get("options") or []]
            for text in texts:
                assert "cast speed" not in text.lower(), (
                    f"{tree_name}/{body['name']} promises cast speed: {text!r}")


# ---------------------------------------------------------------------------
# The first Void tree, added 2026-12-21
# ---------------------------------------------------------------------------

def test_the_first_void_tree_exists_under_its_class_name():
    """The Void's three classes, in the order they were built."""
    assert load("Singularity")["metadata"]["name"] == "Singularity Class Tree"
    assert load("Avatar of Madness")["metadata"]["name"] == "Avatar of Madness Class Tree"


def test_the_maws_tree_exists_under_its_class_name():
    """The metadata name is the class's, space included, as `UCataclysmCharacterCreation::ClassesByDamageType` spells it."""
    assert load("The Maw")["metadata"]["name"] == "The Maw Class Tree"
    assert tree_path("The Maw").name == "The_Maw_Class_Tree_Final.json"


def test_the_maws_generator_says_what_fills_it_and_what_empties_it():
    """The same question for The Maw, whose generator is eating and whose decay is hunger. The figures stand in the design
    document's generator table too, so a change to one alone fails."""
    text = [n["data"]["description"] for n in load("The Maw")["nodes"] if n["data"]["name"] == "Fervour"][0]
    assert "It generates 4 Fervour, or 8 for an Elite, 12 for a Legendary and 20 for a Herald." in text, text
    assert "Your hits on a Boss generate 3 each, at most twice a second." in text, text
    assert "hunger takes 2 Fervour per second in a dungeon" in text, text

    document = " ".join(GDD.read_text(encoding="utf-8").split())
    assert ("| The Maw (Void) | 4 for each enemy it eats, 8 for an Elite, 12 for a Legendary and 20 for a Herald, and 3 "
            "for each of its hits on a Boss, at most twice a second | Hunger takes 2 per second all the time in a dungeon, "
            "and nothing outside one |") in document


def test_the_singularitys_generator_says_what_fills_it_and_what_empties_it():
    """Both ways it fills and its one way it empties, as `test_the_new_generators_say_both_how_they_fill_and_what_
    they_empty` asks of the Ravager. The same figures stand in the design document's generator table, so both are
    read here: a change to one alone fails."""
    text = [n["data"]["description"] for n in load("Singularity")["nodes"] if n["data"]["name"] == "Fervour"][0]
    assert ("Your basic attack pulls each enemy it hits 1 metre toward you, at most once every 2 seconds for each enemy."
            in text), text
    assert "generates 2 Fervour, at most once a second for each enemy" in text, text
    assert "Your hits on a Boss generate 1 each" in text, text
    assert "decays at 5 per second after 4 seconds without either" in text, text

    document = " ".join(GDD.read_text(encoding="utf-8").split())
    assert ("| Singularity (Void) | 2 for each enemy it moves, at most once a second for each enemy, and 1 for each "
            "of its hits on a Boss. Its basic attack pulls each enemy it hits 1 metre toward it, at most once every 2 seconds "
            "for each enemy | Fervour decays at 5 per second after 4 seconds without either |") in document


def test_the_avatars_generator_says_what_fills_it_and_what_empties_it():
    """Its first node and the design document's generator table state the same figures."""
    text = [n["data"]["description"] for n in load("Avatar of Madness")["nodes"] if n["data"]["name"] == "Fervour"][0]
    assert ("Each enemy you madden or frighten generates 5 Fervour, each blow between enemies 1, at most once a second for "
            "each enemy that strikes, and each of your hits on a Boss 1." in text), text
    assert "an enemy's hit on you removes 5 Fervour, at most once a second" in text, text

    document = " ".join(GDD.read_text(encoding="utf-8").split())
    assert ("| Avatar of Madness (Void) | 5 for each enemy it maddens or frightens, 1 for each blow between enemies, at most "
            "once a second for each enemy that strikes, and 1 for each of its hits on a Boss | An enemy's hit on it removes 5 "
            "Fervour, at most once a second |") in document


def test_the_ritualist_tree_grows_the_army_by_growing_the_pool():
    """THE CONSTRAINT THIS TREE WAS BUILT AROUND, and the one most likely to be
    lost, because it was decided outside the tree and outside this file.

    `docs/DECISIONS.md`, 2026-09-01, on the Staff Ultimate `Subjugate`: "Holding
    a thrall reserves 30 Fervour, so your army is only as large as your pool."
    And: "**The army cap is the Fervour pool itself** rather than a separate
    number, so the Ritualist's 150 holds five and every point of maximum Fervour
    a tree grants is progress toward a sixth."

    `UCataclysmCommand::HasRoomForAnotherThrall` already enforces that against
    the character's MAXIMUM class resource. So maximum Fervour is not one stat
    among many for this class. It is one of two things in the tree that let a
    Ritualist hold more thralls -- the other is the keystone Crowned, "Each
    minion reserves 5 less Fervour, never less than 1", which fits six at 25
    each into 150 -- and a tree that granted no maximum Fervour would cap
    every build at five thralls, or six with Crowned, forever.

    WHY A COUNT RATHER THAN ONE NAMED NODE. Naming one node would pass while the
    other four were reworded away, and a single 2% node would not reach a sixth
    thrall: 150 needs +30, which is +20%.
    """
    data = load("Ritualist")
    granting = [n["data"]["name"] for n in data["nodes"]
                if "maximum Fervour" in (n["data"].get("description") or "")]
    assert len(granting) >= 4, (
        f"only {len(granting)} Ritualist nodes grant maximum Fervour: "
        f"{granting}. The army cap is the Fervour pool itself, so apart from "
        f"Crowned's smaller reserve this is the only thing in the tree that "
        f"can make the army bigger than five thralls. docs/DECISIONS.md, "
        f"2026-09-01.")


def test_the_design_document_says_how_every_tree_fills_fervour():
    """The Class Resource Systems table is where a reader looks to find out what
    a class does with the resource, and it listed three of four before issue #63
    and four of six before #950.

    IT FINDS THE TREES FIRST AND THEN REQUIRES THE ROW, so it fails when a tree
    is added without one rather than restating a list that has to be kept in
    step by hand. That is the same shape as
    `test_the_design_document_permits_the_nodes_that_rely_on_it` above and for
    the same reason.
    """
    if not GDD.is_file():
        pytest.skip("the design document is not present")
    document = " ".join(GDD.read_text(encoding="utf-8").split())

    missing = [name for name in CLASS_TREES
               if f"| {name} (" not in document]
    assert not missing, (
        f"the Class Resource Systems table in {GDD.name} has no row for "
        f"{missing}, and those trees exist in docs/. A class whose tree grants "
        f"a generator and whose row is absent reads as a class with no way to "
        f"fill the resource. Rows are written '| Ravager (Demonic) | ...'.")


# ---------------------------------------------------------------------------
# One magnitude word per number
# ---------------------------------------------------------------------------
#
# Issue #582. Two nodes said "increased by X% more", using both magnitude words
# for a single number: the Saboteur keystone Overwhelming Presence and the
# Bulwark capstone option Thornwall. Answered on 2026-08-14 by choosing one word
# for each rather than one word for both -- Overwhelming Presence keeps "more"
# because it is one conditional keystone multiplier, and Thornwall keeps
# "increased" because it is a ten-stack debuff that belongs in the additive
# bucket. docs/DECISIONS.md carries the reasoning and the genre sources.


def every_tree_string() -> list[tuple[str, str]]:
    """Every node and capstone-option description across the five trees.

    Returned with the file it came from, so a failure names where to look.
    """
    strings: list[tuple[str, str]] = []
    paths = sorted(DOCS.glob("*_Class_Tree_Final.json"))
    paths.append(DOCS / "Empire_Development_Tree_Final.json")

    for path in paths:
        if not path.is_file():
            continue
        data = json.loads(path.read_text(encoding="utf-8"))
        for node in data["nodes"]:
            body = node["data"]
            strings.append((path.name, body.get("description", "") or ""))
            for option in body.get("options", []) or []:
                strings.append((path.name, option.get("description", "") or ""))
    return strings


def test_no_node_uses_both_magnitude_words_for_one_number():
    """The fault issue #582 reported, stated as a property rather than by name.

    Naming the two nodes would pass the moment somebody wrote a third. This
    looks for the shape, so it catches the next one as well.
    """
    strings = every_tree_string()
    if not strings:
        pytest.skip("no class tree JSON files are present")

    offenders = [f"{name}: {text}"
                 for name, text in strings
                 if BOTH_MAGNITUDE_WORDS.search(text)]

    assert not offenders, (
        "a passive tree node uses both magnitude words for one number, so it "
        "does not say whether the number joins the additive bucket or is its "
        "own multiplier. The two readings differ by a large factor on an "
        "invested character. Pick one word. Issue #582.\n  "
        + "\n  ".join(offenders))


def test_the_measured_wording_counts_are_still_right():
    """The counts in the comment on MAGNITUDE_WORDING were both wrong.

    It claimed twenty-five strings contained the word and ten were magnitudes;
    the real figures were twenty-nine and twenty. A number written into a
    comment and never checked is a number that drifts, and this one was used to
    argue that the pattern was tight enough.
    """
    strings = every_tree_string()
    if not strings:
        pytest.skip("no class tree JSON files are present")

    bare = re.compile(r"\b(?:more|less)\b", re.IGNORECASE)
    containing = sum(1 for _, text in strings if bare.search(text))
    magnitudes = sum(1 for _, text in strings if MAGNITUDE_WORDING.search(text))

    assert containing == STRINGS_CONTAINING_THE_WORD, (
        f"{containing} tree strings contain the word 'more' or 'less', and "
        f"STRINGS_CONTAINING_THE_WORD says {STRINGS_CONTAINING_THE_WORD}. "
        f"Update it, and check the pattern still separates the magnitudes from "
        f"ordinary English.")

    assert magnitudes == STRINGS_USING_IT_AS_A_MAGNITUDE, (
        f"{magnitudes} tree strings use it as a percentage magnitude, and "
        f"STRINGS_USING_IT_AS_A_MAGNITUDE says "
        f"{STRINGS_USING_IT_AS_A_MAGNITUDE}. Update it.")


# ---------------------------------------------------------------------------
# The owner's edit of the Shadow tree, 2026-12-20, slice S1
# ---------------------------------------------------------------------------

#: The two Shadow nodes the owner moved onto Fervour. Until 2026-12-20 Keen Edge hung off Big Game and Light Feet off
#: Quick Recovery, each at 2 points. The coordinating session's correction made both ask 1 point, because Fervour
#: holds only 1 (`test_no_edge_asks_for_more_points_than_its_source_can_hold` would refuse 2).
SHADOW_NODES_ON_FERVOUR = ("basic_b_stem0", "basic_c_stem0")


@pytest.mark.parametrize("target", SHADOW_NODES_ON_FERVOUR)
def test_the_shadows_keen_edge_and_light_feet_hang_off_fervour_at_one_point(target):
    """Each of the two has exactly one edge leading to it, from Fervour, asking 1 point. Counting the edges, rather
    than looking for the one from Fervour, catches the old edge left in beside the new."""
    data = load("Shadow")
    fervour = [n["id"] for n in data["nodes"] if n["data"]["name"] == "Fervour"]
    assert fervour == ["basic_spine_000"], fervour
    into = [(e["source"], e["data"]["requiredPoints"]) for e in data["edges"] if e["target"] == target]
    assert into == [("basic_spine_000", 1)], (
        f"Shadow {target}: the edges leading to it are {into}; the owner's edit of 2026-12-20 hangs it off "
        f"Fervour (basic_spine_000) at 1 point, and off nothing else.")
