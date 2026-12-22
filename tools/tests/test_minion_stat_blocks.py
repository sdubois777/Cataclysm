"""The minion type table: what is in it, and whether it plays the way it was set.

`tools/tests/test_minion_damage.py` checks that `docs/Cataclysm_GDD_v2.md` states
the minion rules and that the data agrees with the prose. This file checks the
stat blocks themselves -- the numbers in `game/Data/MinionTypes.csv`, the table
generated from the "Minion Types" sheet of `docs/All_Things_Cataclysm.xlsx`.

Issue #336.
"""

from __future__ import annotations

import csv
import pathlib
import sys

import openpyxl
import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "sim"))

import generate_datatables as gen  # noqa: E402
from cataclysm_sim import player_damage as pd  # noqa: E402
from cataclysm_sim import player_power as pp  # noqa: E402

#: Summon Imp and Open the Rift are both Staff skills, so the summoner holds a
#: Staff. Read from the skill table below rather than assumed.
SUMMONER_WEAPON = "Staff"

#: From the Shape Params of the skills that produce them.
IMP_MAX_ACTIVE = 3
MOTE_MAX_ACTIVE = 4


def minion_rows() -> dict[str, dict]:
    path = ROOT / "game" / "Data" / "MinionTypes.csv"
    with path.open(encoding="utf-8") as handle:
        return {r["Name"]: r for r in csv.DictReader(handle)}


def skill_rows() -> list[dict]:
    path = ROOT / "game" / "Data" / "WeaponSkills.csv"
    with path.open(encoding="utf-8") as handle:
        return list(csv.DictReader(handle))


def damage_at(row: dict, level: int) -> float:
    return float(row["BaseDamage"]) + float(row["DamagePerLevel"]) * level


def health_at(row: dict, level: int) -> float:
    return float(row["BaseHealth"]) + float(row["HealthPerLevel"]) * level


def squad_per_second(row: dict, level: int, count: int) -> float:
    return count * damage_at(row, level) / float(row["AttackIntervalSeconds"])


# --------------------------------------------------------------------------
# What is in the table
# --------------------------------------------------------------------------

def test_the_table_holds_every_minion_type_a_skill_produces():
    """Two summoned creatures and three deployed machines.

    The Demonic pair landed with issue #336, for the vertical slice. The three
    War deployables followed with issue #338, because their numbers lived only
    in prose and a skill deploying two ballistae and three spike traps cannot
    say so without them.

    AND ONE MACHINE NO SKILL PRODUCES. `SkillGadget`, ruled 2026-10-16, is the
    gadget a slot converted by an enchantment places: it casts the player's own
    skill and carries no blow of its own, so its base damage is 0.

    AND ONE CREATURE NO SKILL PRODUCES. `TyrantsMinion`, ruled 2026-10-18, is
    what Tyrant's Chains' six-piece summons at a minion's death: twice the
    Ballista's health and its damage a second as a melee hit a second.

    AND ONE MORE. `Warhound`, ruled 2026-10-18, is what Warlord's Will's
    six-piece summons on a blow taken: twice the Imp's health and no damage of
    its own, because each hit is a share of its summoner's armour.

    AND ONE MORE MACHINE NO SKILL PRODUCES. `SkillTrap`, ruled 2026-10-19 and
    2026-10-20, is the trap a slot converted by an enchantment places: it casts
    the player's own skill when an enemy comes within 3 m, so its base damage
    is 0, and it is a trap (`Type.Trap`) and not a gadget.

    AND TWO DEATH CREATURES, issue #2885, entered on 2026-11-24 with the rows
    that raise them: the `Shade`, Wailing Host's, and the `Husk`, Shallow
    Graves'. `tools/reapply_death_skills_workbook.py` writes them; the other
    kinds the Death draft names arrive with the rows that raise them.

    AND THREE MORE WITH SLICE DS2 THE SAME DAY, the permanent raises' kinds:
    `BarrowGuard` (Barrow Guard), `BoneReaper` (Exhume) and `SkeletalMage`
    (Bone Choir). The draft's `Wisp` waited with Grave Mouth and Soul Snare.

    AND ONE MORE WITH SLICE DS4: the `Wisp`, which Grave Mouth raises (N12)
    and Soul Snare's snared dead rise as, read from Grave Mouth's row.

    AND ONE MACHINE WITH THE DEATH FINISH SLICE A (2026-11-26): the `Effigy`,
    the Death Crossbow's decoy, which its row places.

    AND ONE MORE MACHINE NO SKILL ROW MAKES (2026-12-19): `FoulWakeDecoy`, the
    decoy Foul Wake's enchantment (DEM-WND-M-1) leaves where its user stood.
    It was made from the Effigy's row until the coordinating session ruled that
    day that anything a log names must say what it is.
    `tools/apply_foul_wake_decoy_type_2026_12_19.py` writes it.
    """
    assert set(minion_rows()) == {"Imp", "Mote", "BoltTurret", "Ballista",
                                  "SpikeTrap", "SkillGadget", "TyrantsMinion",
                                  "Warhound", "SkillTrap", "Shade", "Husk",
                                  "BarrowGuard", "BoneReaper", "SkeletalMage",
                                  "Wisp", "Effigy", "FoulWakeDecoy"}



def test_a_summon_that_names_no_minion_type_is_refused():
    """A summoning row has to say what it summons.

    WHY THIS EXISTS NOW. Until 2026-09-17 a summoning skill whose shape
    parameters named no minion kind produced a creature that dealt 30% of its
    SUMMONER'S weapon damage. The owner ruled that a bug -- a minion's blow
    carries the minion's own numbers -- and the fallback is deleted, so such a
    minion would now swing for nothing at all. The mistake is refused at
    generation rather than shipped as a creature that cannot hurt anything.

    TWO SHAPES SUMMON AND THE REST DO NOT. `Summon` and `Deployable` are the two
    that put a creature in the world; a strike or a projectile naming no minions
    is ordinary and is not checked.

    AND ONE SUMMON SHAPE LEGITIMATELY NAMES NONE. The Staff's Subjugate is a
    Summon that summons nothing: it takes an enemy over instead, and the
    creature it commands already has its own stat block. Its row carries
    `Possess=1`, which is what exempts it, and this case asserts the exemption
    as well as the refusal -- an exemption nothing tests is an exemption that
    can be dropped by accident.
    """
    skills_path = ROOT / "game" / "Data" / "WeaponSkills.csv"
    types_path = ROOT / "game" / "Data" / "MinionTypes.csv"
    rows = list(csv.DictReader(skills_path.open(encoding="utf-8-sig")))
    types = list(csv.DictReader(types_path.open(encoding="utf-8-sig")))

    summoning = [row for row in rows
                 if row["Shape"] in ("Summon", "Deployable")]
    assert summoning, (
        f"{skills_path.name} holds no Summon or Deployable row, so this "
        f"check is measuring nothing.")

    for row in summoning:
        params = row["ShapeParams"] or ""
        if "Possess=1" in params:
            continue
        assert "Minions=" in params, (
            f"{row['Name']} is a {row['Shape']} and names no Minions, so the "
            f"creature it summons would have no stat block and would deal "
            f"nothing. Name a type from MinionTypes.csv, or mark the row "
            f"Possess=1 if it takes an enemy over instead.")

    possessing = [row for row in summoning
                  if "Possess=1" in (row["ShapeParams"] or "")]
    assert possessing, (
        "no summoning row carries Possess=1 any more, so the exemption the "
        "generator grants is unused. Either a row lost it or the exemption "
        "should go with it.")
    for row in possessing:
        assert "Minions=" not in (row["ShapeParams"] or ""), (
            f"{row['Name']} both possesses and names Minions, which the "
            f"engine cannot do: UCataclysmSummonSkill::ActivateAbility takes "
            f"the possession branch and never reaches the spawn.")

    assert types, f"{types_path.name} is empty, so nothing could be named."


def _tables(shape, params):
    """The two tables `validate_minion_references` reads, with one skill row."""
    return {
        "WeaponSkills": [{
            "Name": "Test_Weapon_Slot",
            "Shape": shape,
            "ShapeParams": params,
        }],
        "MinionTypes": [{"Name": "Imp"}],
    }


def test_the_generator_refuses_a_summon_that_names_no_minion_type():
    """The check itself, driven with a bad row and with the two good ones.

    WHY THIS EXISTS BESIDE THE CASE ABOVE. That one reads the shipped rows and
    would pass with this refusal deleted, because the shipped rows are correct.
    This one hands the check a row that is wrong, so a deleted refusal fails a
    test rather than going unnoticed until a bad row ships.

    THE THREE CASES ARE THE THREE BRANCHES. A summoning shape naming no minions
    is the mistake; one naming a type is ordinary; and a summoning shape that
    takes an enemy over instead carries `Possess=1` and names none on purpose.
    """
    refused = gen.validate_minion_references(
        _tables("Summon", "Count=1; Duration=20; Radius=3"))
    assert any("names no Minions" in problem for problem in refused), (
        "a Summon row naming no minion type was accepted. Since 2026-09-17 a "
        "minion with no type row deals nothing, so such a row summons a "
        "creature that cannot hurt anything.")

    accepted = gen.validate_minion_references(
        _tables("Summon", "Count=1; Duration=20; Minions=Imp:1"))
    assert not accepted, (
        f"a Summon row naming a real type was refused: {accepted}")

    possessing = gen.validate_minion_references(
        _tables("Summon", "Range=15; Possess=1; HealthThresholdPercent=50"))
    assert not possessing, (
        f"the possession exemption has gone: {possessing}. The Staff's "
        f"Subjugate is a Summon shape that takes an enemy over and names no "
        f"minions on purpose.")

    ordinary = gen.validate_minion_references(
        _tables("Strike", "Radius=2; MaxTargets=3"))
    assert not ordinary, (
        f"a Strike naming no minions was refused: {ordinary}. Only the two "
        f"shapes that summon are checked.")

def test_every_demonic_minion_skill_produces_a_type_the_table_defines():
    """The whole reason this table exists: a skill names a creature and the
    creature's numbers live in one place, so two skills making the same creature
    cannot disagree about it."""
    # SUBJUGATE PRODUCES NO NAMED TYPE, because a thrall is the enemy it was
    # taken from and carries that enemy's own stat block. Open the Rift and
    # Cinder Swarm were retired on 2026-09-01 by the Demonic verb rewrite.
    produced = {"Summon Imp": "Imp"}
    demonic_minion_skills = {
        r["SkillName"] for r in skill_rows()
        if "Type.Minion" in r["Tags"] and r["DamageType"] == "Demonic"
        # A possessing skill produces a minion and names no type, because the
        # thrall keeps the stat block of the enemy it was taken from. There is
        # nothing in the Minion Types sheet for it to point at.
        and "Possess=1" not in (r["ShapeParams"] or "")}

    assert demonic_minion_skills == set(produced), (
        "the Demonic minion skills in game/Data/WeaponSkills.csv changed, so "
        "the mapping this test uses is stale")
    for skill, minion_type in produced.items():
        assert minion_type in minion_rows(), (
            f"{skill} produces a {minion_type} and no such row exists")


def test_two_skills_making_the_same_creature_share_one_stat_block():
    """Summon Imp is the one Staff skill that makes a lesser imp. There is one Imp row,
    so the numbers cannot exist twice and drift apart.

    DEMONIC STAFF SKILLS, since the Death Staff's Bone Choir and Grave Mouth
    (issue #2885, 2026-11-24) make skeletal mages and wisps, not imps."""
    staff_minion_skills = [
        r["SkillName"] for r in skill_rows()
        if "Type.Minion" in r["Tags"] and r["WeaponType"] == "Staff"
        and r["DamageType"] == "Demonic"]
    assert sorted(staff_minion_skills) == ["Subjugate", "Summon Imp"]
    assert len([n for n in minion_rows() if n == "Imp"]) == 1


def scaling_rows() -> list[dict]:
    path = ROOT / "game" / "Data" / "MinionScaling.csv"
    with path.open(encoding="utf-8") as handle:
        return list(csv.DictReader(handle))


def tags_of(row: dict) -> set[str]:
    return {t.strip() for t in row["Tags"].split(",") if t.strip()}


def increase_for(minion: dict, stat: str, points: dict[str, int]) -> float:
    """What the summoner's attribute points add to one of a minion's stats.

    Only rows whose tag the minion carries count, which is the whole point of
    scoping by tag rather than by a shared stat name.
    """
    total = 0.0
    for row in scaling_rows():
        if row["Stat"] != stat or row["RequiresTag"] not in tags_of(minion):
            continue
        total += points.get(row["Attribute"], 0) * float(row["PercentPerPoint"])
    return total / 100.0


def test_a_creature_is_raised_by_spirit_and_a_machine_by_agility():
    """Settled in issue #335, and now expressed as a tag rather than a column."""
    by_tag = {(r["RequiresTag"], r["Stat"]): r for r in scaling_rows()}
    assert by_tag[("Minion.Creature", "damage")]["Attribute"] == "spirit"
    assert by_tag[("Minion.Machine", "damage")]["Attribute"] == "agility"
    for row in scaling_rows():
        assert float(row["PercentPerPoint"]) == 1.0, row


def test_every_minion_carries_its_familys_tag_and_only_its_familys_tag():
    """Carrying both would let both families' scaling reach one minion."""
    for name, row in minion_rows().items():
        tags = tags_of(row)
        mine = f"Minion.{row['Family']}"
        others = {f"Minion.{f}" for f in ("Creature", "Machine")} - {mine}
        assert "Type.Minion" in tags, name
        assert mine in tags, name
        assert not (others & tags), name


#: MACHINES THAT ARE NOT PLACED, and why each is not `Type.Deployable`. Foul
#: Wake's decoy is left by a blink, not placed by a deployable skill, and is
#: not a gadget, so no gadget, trap or device count may see it: the coordinating
#: session's ruling of 2026-12-19 that gave it its own row, kind Machine, with no
#: `Type.Gadget` or `Type.Deployable` tag. `test_a_machine_minion_is_a_deployable.py`
#: names the same decoys, under the rule as amended on 2026-12-19: "a Machine is a
#: minion with no body of flesh: every placed device (Type.Deployable) and every
#: decoy a skill leaves (FoulWakeDecoy today)".
NOT_PLACED = {"FoulWakeDecoy"}


def test_a_deployed_machine_does_not_move_and_a_summoned_creature_does():
    """The design says move speed is how the two are told apart without a rule
    of its own: zero for a deployable, non-zero for a summon. A machine that is
    not placed (`NOT_PLACED`) still does not move."""
    for name, row in minion_rows().items():
        speed = float(row["MoveSpeed"])
        if row["Family"] == "Machine":
            assert speed == 0.0, f"{name} is a machine and moves at {speed}"
            assert ("Type.Deployable" in tags_of(row)) == (name not in NOT_PLACED), name
        else:
            assert speed > 0.0, f"{name} is a creature and does not move"
            assert "Type.Summon" in tags_of(row), name


#: MACHINES WHOSE JOB IS TO BE ATTACKED, and why each draws as much as a creature.
#: The Effigy, the Death Crossbow's decoy (the Death finish slice A, 2026-11-26):
#: "Every enemy that comes within 8 meters of it turns on it and attacks it",
#: and its row in the Crossbow draft gives it a threat of 100 so the nearest
#: search seeks it; its taunt is what draws. And Foul Wake's decoy (DEM-WND-M-1,
#: 2026-12-19), "every enemy within 8 meters attacks" it, at the Effigy's 100.
DECOYS = {"Effigy", "FoulWakeDecoy"}


def test_a_turret_draws_far_less_attention_than_a_creature():
    """The design's own example of what the threat column is for: a turret near
    zero, an imp at 100. A decoy is the exception, and draws as a creature does
    (THE CONTROL that the exception is narrow: every other machine is held)."""
    imp = float(minion_rows()["Imp"]["ThreatPercent"])
    held = 0
    for name, row in minion_rows().items():
        if row["Family"] == "Machine" and name not in DECOYS:
            assert float(row["ThreatPercent"]) < imp / 4, name
            held += 1
        elif name in DECOYS:
            assert float(row["ThreatPercent"]) >= imp, name
    assert held >= 5


def test_agility_does_nothing_for_a_creature():
    """THE DOUBLE COUNT THIS SHAPE EXISTS TO PREVENT.

    A single shared "increased minion damage" stat would let a summoner's
    Agility raise an imp, because the character sheet sums every attribute that
    names a stat. Scoping by tag means an Agility point reaches a machine and
    nothing else.
    """
    imp = minion_rows()["Imp"]
    assert increase_for(imp, "damage", {"spirit": 100}) == pytest.approx(1.0)
    assert increase_for(imp, "damage", {"agility": 100}) == pytest.approx(0.0)
    assert increase_for(imp, "damage", {"spirit": 50, "agility": 50}) == \
        pytest.approx(0.5)


def test_one_hundred_points_of_the_right_attribute_doubles_minion_damage():
    """The design document states "Each grants 1.0% increased minion damage per
    point, so 100 points doubles it"."""
    imp = minion_rows()["Imp"]
    plain = damage_at(imp, 100)
    raised = plain * (1.0 + increase_for(imp, "damage", {"spirit": 100}))
    assert raised == pytest.approx(plain * 2.0)


def test_only_damage_is_decided_and_health_is_expressible():
    """Health scaling has no figure yet. The table can carry it; nothing does."""
    assert {r["Stat"] for r in scaling_rows()} == {"damage"}
    assert "health" in gen.MINION_SCALABLE_STATS


def test_the_ballista_is_the_one_that_picks_the_furthest_enemy():
    """Which is the whole reason target mode is a column rather than one global
    rule. Its skill description says it "fires massive bolts at the furthest
    enemy within 15 meters"."""
    rows = minion_rows()
    furthest = [n for n, r in rows.items() if r["TargetMode"] == "Furthest"]
    assert furthest == ["Ballista"]
    for name, row in rows.items():
        if name != "Ballista":
            assert row["TargetMode"] == "Nearest", name


# --------------------------------------------------------------------------
# How it plays
# --------------------------------------------------------------------------

def test_three_imps_out_damage_the_summoners_own_basic_attack_at_every_tier():
    """DECIDED BY THE PROJECT OWNER on 2026-08-15, and it reverses the floor
    issue #336 originally proposed, which was that an uninvested summoner should
    get LESS from three imps than from their basic attack.

    Three imps are permanent in normal play: Summon Imp holds 3 for 20 seconds
    against a 5 second cooldown.

    RE-PINNED ON 2026-11-25, AND IT NO LONGER HOLDS AT TIERS 6 TO 8. The
    whole-number affix ranges of #2883 raised the summoner's own damage, and the
    imps read the summoner's level only, so at tiers 6, 7 and 8 three imps deal
    0.78 to 0.80 of the basic attack. The owner ruled on #2884 (2026-11-24) that
    minion damage is re-fitted in its own later slice, issue #2903, and the
    coordinating session ruled on 2026-11-25 that these pins hold what the game
    does now until then. #2903 restores the owner's rule and removes this note.

    AND AGAIN ON 2026-12-22: tiers 1 and 5 fall below as well, at 0.96 and 0.93, and
    tiers 6 to 8 read 0.71 to 0.73. THE GAME DID NOT CHANGE: an imp stated at 1.0
    seconds between attacks attacked every 1.1, and the table now states 1.1 (the
    owner: "As strong as today").
    """
    imp = minion_rows()["Imp"]
    holds_until_2903 = {1: False, 2: True, 3: True, 4: True, 5: False, 6: False, 7: False, 8: False}
    for tier in range(1, 9):
        level = pp.reference_character(tier).level
        squad = squad_per_second(imp, level, IMP_MAX_ACTIVE)
        player = pd.damage_per_second(tier, SUMMONER_WEAPON)
        assert (squad > player) == holds_until_2903[tier], (
            f"at difficulty tier {tier} three imps deal {squad:,.0f} a second "
            f"and the summoner's own basic attack deals {player:,.0f}; re-pinned "
            f"for #2903, so a change here means minion damage or the affixes moved")


def test_a_mote_is_the_weaker_body():
    """The project owner's words on 2026-08-15: a mote is a weaker body in
    larger numbers. So one mote hits for less than one imp, and there are more
    of them."""
    imp, mote = minion_rows()["Imp"], minion_rows()["Mote"]
    for level in (1, 25, 50, 100):
        assert damage_at(mote, level) < damage_at(imp, level), level
        assert health_at(mote, level) < health_at(imp, level), level
    assert MOTE_MAX_ACTIVE > IMP_MAX_ACTIVE


def test_a_full_swarm_of_motes_deals_less_than_a_full_squad_of_imps():
    """The project owner left the size of the difference open and it is set at
    about two thirds since 2026-12-22: three quarters by the seconds the two stated
    until then, and two thirds by what they did, which the table states now. The swarm is paid back by the burst each mote leaves
    when it expires, which an imp only gives when a fourth is summoned over the
    cap."""
    imp, mote = minion_rows()["Imp"], minion_rows()["Mote"]
    for tier in range(1, 9):
        level = pp.reference_character(tier).level
        motes = squad_per_second(mote, level, MOTE_MAX_ACTIVE)
        imps = squad_per_second(imp, level, IMP_MAX_ACTIVE)
        assert 0.60 <= motes / imps <= 0.75, (
            f"at difficulty tier {tier} four motes deal {motes / imps:.2f}x "
            f"what three imps deal")


def test_a_minion_keeps_pace_with_its_summoner_rather_than_running_away():
    """RECORDS A CONSEQUENCE, not a defect. REWRITTEN ON 2026-09-03.

    THIS TEST USED TO ASSERT THE OPPOSITE. It required the imp squad to be worth
    MORE at difficulty tier 1 than at tier 8, on the reasoning that a minion's
    damage rises with the summoner's LEVEL only while the summoner's own rises
    with level AND affix tier AND gear upgrade level, so the summoner climbs
    faster and the squad falls behind.

    That was true, and it was true because the gear ladder was steep. Issue
    #1179 eased both affix ladders -- the tier ladder from a span of 7.0 to 3.0
    and the gear ladder from 3.52 to 2.5 -- so the summoner's own damage now
    climbs more gently, and the squad no longer falls away from it. The fall-off
    was a consequence of the old numbers rather than something anybody chose.

    WHAT IS WORTH GUARDING NOW is that the two stay near each other, in both
    directions. A squad that runs away from its summoner makes an uninvested
    summoner strictly better off ignoring their own weapon, and a squad that
    falls far behind makes summoning pointless without the minion affixes of
    issue #337. The band below is wide because nothing here has been played yet;
    it is here to catch a change that breaks the relationship, not to pin a
    tuned number.

    RE-PINNED ON 2026-11-25 for issue #2903, as the test above is: since the
    whole-number affix ranges of #2883 the ratios are 1.05, 1.39, 1.34, 1.21,
    1.02, 0.78, 0.80 and 0.80, so tiers 6 to 8 fall below the band. Until #2903
    re-fits minion damage, those three tiers are held to the band 0.75 to 2.0
    and the others to the band below; #2903 restores 1.0 everywhere.

    AND ON 2026-12-22, when the imp's stated 1.0 seconds between attacks became the
    1.1 it did: the ratios are 0.96, 1.26, 1.22, 1.10, 0.93, 0.71, 0.73 and 0.73.
    Tiers 1 and 5 are held to 0.90 and tiers 6 to 8 to 0.65 until #2903.
    """
    imp = minion_rows()["Imp"]
    ratios = {}
    for tier in range(1, 9):
        level = pp.reference_character(tier).level
        ratios[tier] = (squad_per_second(imp, level, IMP_MAX_ACTIVE)
                        / pd.damage_per_second(tier, SUMMONER_WEAPON))

    for tier, ratio in ratios.items():
        floor = 0.65 if tier >= 6 else 0.90 if tier in (1, 5) else 1.0  # 1.0 everywhere from #2903
        assert floor < ratio < 2.0, (
            f"at difficulty tier {tier} three imps are worth {ratio:.2f}x the "
            f"summoner's own basic attack, outside the band this test holds. "
            f"Below 1.0 there is no reason to summon; above 2.0 there is no "
            f"reason to swing. Ratios across all eight tiers: "
            f"{ {t: round(r, 2) for t, r in ratios.items()} }")

    spread = max(ratios.values()) / min(ratios.values())
    assert spread < 2.0, (
        f"the squad's worth against the summoner varies {spread:.2f}x across "
        f"the eight difficulty tiers, which is too much for one relationship. "
        f"Ratios: { {t: round(r, 2) for t, r in ratios.items()} }")


def test_a_minion_is_fragile_enough_to_be_worth_killing():
    """A minion inherits no armour and no resistance, so it takes hits whole.
    Both should die to a handful of Common hits rather than being ignorable."""
    from cataclysm_sim import enemy_stats as es

    for name, row in minion_rows().items():
        level = pp.reference_character(8).level
        hit = es.stats_on_floor("Common", 8, "Cataclysm").average_damage_per_hit
        survives = health_at(row, level) / hit
        assert survives < 5.0, (
            f"a {name} survives {survives:.1f} Common hits at tier 8")


# --------------------------------------------------------------------------
# The generator's guards
# --------------------------------------------------------------------------

#: THE SHEET'S COLUMNS, AND EVERY ONE OF THEM IS REQUIRED. A column added to
#: the sheet has to be added here too, or every guard below fails on a figure
#: that is missing from the fixture rather than on the thing it guards.
#: `Explosion Percent Of Own Damage` arrived on 2026-09-17.
#: `Bolt Speed Cm Per Second` arrived on 2026-12-10, with Ballista's fan.
HEADERS = ["Minion Type", "Family", "Base Health", "Health Per Level",
           "Base Damage", "Damage Per Level", "Explosion Percent Of Own Damage",
           "Attack Interval Seconds", "Move Speed", "Threat Percent",
           "Reach Cm", "Notice Radius Cm", "Target Mode",
           "Bolt Speed Cm Per Second", "Tags"]

GOOD = ["Imp", "Creature", 200, 90, 10, 10.0, 300, 1.0, 4.4, 100, 200, 1500,
        "Nearest", 0, "Type.Minion, Type.Summon, Minion.Creature, Minion.Melee"]

SCALING_HEADERS = ["Attribute", "Requires Tag", "Stat", "Percent Per Point"]
GOOD_SCALING = ["spirit", "Minion.Creature", "damage", 1.0]


def book_with(tmp_path, row, sheet_name="Minion Types", headers=None):
    book = openpyxl.Workbook()
    book.remove(book.active)
    sheet = book.create_sheet(sheet_name)
    sheet.append(headers or HEADERS)
    sheet.append(row)
    path = tmp_path / "w.xlsx"
    book.save(path)
    return openpyxl.load_workbook(path)


def scaling_book(tmp_path, row):
    return book_with(tmp_path, row, "Minion Scaling", SCALING_HEADERS)


def test_the_good_row_is_accepted(tmp_path):
    """A guard that rejects everything proves nothing, so check the control."""
    rows = gen.minion_types(book_with(tmp_path, list(GOOD)))
    assert rows[0]["Name"] == "Imp"
    assert "Minion.Creature" in rows[0]["Tags"]


def test_a_creature_without_its_familys_tag_is_refused(tmp_path):
    row = list(GOOD)
    row[HEADERS.index("Tags")] = "Type.Minion, Type.Summon, Minion.Melee"
    with pytest.raises(gen.DataError, match="does not carry Minion.Creature"):
        gen.minion_types(book_with(tmp_path, row))


def test_a_minion_carrying_both_family_tags_is_refused(tmp_path):
    """Both families' scaling would reach it, which is the double count again."""
    row = list(GOOD)
    row[HEADERS.index("Tags")] = ("Type.Minion, Minion.Creature, Minion.Machine")
    with pytest.raises(gen.DataError, match="also carries"):
        gen.minion_types(book_with(tmp_path, row))


def test_a_minion_with_no_tags_at_all_is_refused(tmp_path):
    row = list(GOOD)
    row[HEADERS.index("Tags")] = ""
    with pytest.raises(gen.DataError, match="carries no tags"):
        gen.minion_types(book_with(tmp_path, row))


def test_an_unknown_family_is_refused(tmp_path):
    row = list(GOOD)
    row[HEADERS.index("Family")] = "Elemental"
    with pytest.raises(gen.DataError, match="family"):
        gen.minion_types(book_with(tmp_path, row))


def test_an_unknown_target_mode_is_refused(tmp_path):
    row = list(GOOD)
    row[HEADERS.index("Target Mode")] = "Weakest"
    with pytest.raises(gen.DataError, match="targets"):
        gen.minion_types(book_with(tmp_path, row))


def test_an_attack_interval_of_zero_is_refused(tmp_path):
    row = list(GOOD)
    row[HEADERS.index("Attack Interval Seconds")] = 0
    with pytest.raises(gen.DataError, match="rather than at a rate"):
        gen.minion_types(book_with(tmp_path, row))


def test_no_health_at_all_is_refused(tmp_path):
    row = list(GOOD)
    row[HEADERS.index("Base Health")] = 0
    with pytest.raises(gen.DataError, match="base health"):
        gen.minion_types(book_with(tmp_path, row))


def test_a_good_scaling_row_is_accepted(tmp_path):
    rows = gen.minion_scaling(scaling_book(tmp_path, list(GOOD_SCALING)))
    assert rows[0]["Attribute"] == "spirit"
    assert rows[0]["RequiresTag"] == "Minion.Creature"


def test_a_scaling_row_with_no_tag_is_refused(tmp_path):
    """Without a tag it would reach every minion of every family."""
    row = list(GOOD_SCALING)
    row[SCALING_HEADERS.index("Requires Tag")] = ""
    with pytest.raises(gen.DataError, match="requires no tag"):
        gen.minion_scaling(scaling_book(tmp_path, row))


def test_a_scaling_row_naming_a_stat_a_minion_does_not_have_is_refused(tmp_path):
    row = list(GOOD_SCALING)
    row[SCALING_HEADERS.index("Stat")] = "crit_chance"
    with pytest.raises(gen.DataError, match="expected one of"):
        gen.minion_scaling(scaling_book(tmp_path, row))


def test_a_scaling_row_worth_nothing_per_point_is_refused(tmp_path):
    row = list(GOOD_SCALING)
    row[SCALING_HEADERS.index("Percent Per Point")] = 0
    with pytest.raises(gen.DataError, match="the point is wasted"):
        gen.minion_scaling(scaling_book(tmp_path, row))
