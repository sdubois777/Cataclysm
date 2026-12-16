"""How far the difficulty tier reaches on gear rarity, pinned across three copies.

WHY THIS EXISTS. Issue #870, and it is the test that issue asked for by name.
The code let a drop roll one rarity above the difficulty tier; the design
document said rarity was level with the tier, twice in prose and once in its
table. They were one rung apart at every tier from 1 to 7 and agreed only at
tier 8, so the disagreement was invisible until drops began respecting the tier
at all. It was found by reading. Nothing compared the two.

The other two gates the difficulty tier applies already had one --
`test_affix_tier_gate_is_stated_everywhere.py` for affix tiers and
`test_upgrade_stone_gate_is_stated_everywhere.py` for upgrade stones, whose
docstring said outright "the rarity gate has nothing". This is the rarity one.

WHAT IT IS NOW, AND IT IS NO LONGER A GATE. The project owner played the capped
version on 2026-08-23 and said it was too strict: at difficulty tier 1 only
Everyday and Quality could drop at all. **Every gear rarity now drops at every
difficulty tier up to a cap.** The same figure decides where a penalty starts
instead -- above it, a rarity is divided by `RARITY_PENALTY_ABOVE_THE_TIER` once
per rung, all the way to Cataclysmic.

A HARD CAP CAME AND WENT. From the owner's ruling of 2026-11-24 (issue #2853)
nothing more than two rungs above the column could drop at all; the owner's
ruling of 2026-12-16, "Rarity drops, strength by tier (Recommended)", removed it.
The figure survives as the tier's best rarity (`tier_best_rarity`,
`BEST_RARITY_ABOVE_THE_REACH` rungs above the column), and what it decides now is
the upgrade level a drop arrives at (`arrival_gear_level`). The later tests here
hold that figure's other copies: the engine's constant, the design document's
table of arrival levels, and the engine's use of both.

So the three copies to keep together are:

    sim/cataclysm_sim/loot.py           `highest_unpenalised_rarity` and
                                        `DROP_RARITIES_ABOVE_DIFFICULTY`
    docs/Cataclysm_GDD_v2.md            section VII's difficulty tier table,
                                        the column "Highest gear rarity a drop
                                        rolls unpenalised"
    game/Source/.../CataclysmDropRoll.h `RaritiesAboveDifficulty`, which is what
                                        the engine applies

WHAT THIS DOES NOT CHECK, because a Python test cannot run the engine: that the
engine applies its constant the way this file assumes, and that the drop site
passes the tier being played. Those are covered by
`Cataclysm.Drop.TheRarityCascadeMatchesTheModel` and
`Cataclysm.Drop.EveryRarityDropsAtEveryTier`.

AND IT DELIBERATELY DOES NOT CHECK HOW LIKELY EACH RARITY IS. That is a separate
question with a separate answer, it moves with the difficulty tier, and it is
guarded in `sim/tests/test_loot.py`.
"""

from __future__ import annotations

import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
GDD = REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md"
DROP_ROLL_H = (REPO_ROOT / "game" / "Source" / "Cataclysm" / "Items"
               / "CataclysmDropRoll.h")


@pytest.fixture(scope="module")
def model():
    if str(REPO_ROOT / "sim") not in sys.path:
        sys.path.insert(0, str(REPO_ROOT / "sim"))
    from cataclysm_sim import loot
    return loot


@pytest.fixture(scope="module")
def documented_reach() -> dict[int, str]:
    """The highest rarity each tier rolls unpenalised, out of the table.

    Read from the same rows the affix tier and upgrade stone tests read, which
    is the one table in the document that states all three side by side.
    """
    if not GDD.is_file():
        pytest.skip("the design document is not present")

    found: dict[int, str] = {}
    for line in GDD.read_text(encoding="utf-8").splitlines():
        match = re.match(r"\|\s*(\d+)\s*\|\s*T\d+\s*\|\s*(\w+)\s*\|\s*\+\d+",
                         line.strip())
        if match:
            found[int(match.group(1))] = match.group(2)

    assert found, (
        "no difficulty tier row in the design document states a gear rarity. "
        "Section VII's table should have a column headed 'Highest gear rarity "
        "a drop rolls unpenalised', reading like '| 1 | T2 | Quality | +3 "
        "upgrade level |'.")
    return found


def test_the_table_covers_every_difficulty_tier(documented_reach, model) -> None:
    missing = [tier for tier in range(1, model.af.DIFFICULTY_TIERS + 1)
               if tier not in documented_reach]
    assert not missing, (
        "the design document's difficulty tier table has no gear rarity for "
        f"tier(s) {missing}")


def test_every_documented_rarity_is_a_real_rarity(documented_reach,
                                                  model) -> None:
    """A typo in the document would otherwise pass the comparison below by
    failing to match anything at all."""
    unknown = {tier: rarity for tier, rarity in documented_reach.items()
               if rarity not in model.af.RARITIES}
    assert not unknown, (
        f"the design document names gear rarities that do not exist: {unknown}. "
        f"The eight are {list(model.af.RARITIES)}")


def test_the_document_and_the_model_agree(documented_reach, model) -> None:
    """The comparison issue #870 was about, in the direction it was decided.

    The project owner ruled on 2026-08-23 that the code was right and the
    document was stale, so the document says one above the tier.
    """
    wrong = []
    for tier in range(1, model.af.DIFFICULTY_TIERS + 1):
        stated = documented_reach.get(tier)
        built = model.highest_unpenalised_rarity(tier)
        if stated != built:
            wrong.append(f"tier {tier}: document {stated}, model {built}")

    assert not wrong, (
        "the design document's gear rarity column disagrees with "
        "loot.highest_unpenalised_rarity. This is issue #870 recurring: "
        + "; ".join(wrong))


def test_the_engine_uses_the_same_step_above_the_tier(model) -> None:
    """`RaritiesAboveDifficulty` in the C++ is the model's constant.

    Read out of the header rather than restated here, so a change to one copy
    that skips the other fails instead of drifting the way #870 did.
    """
    if not DROP_ROLL_H.is_file():
        pytest.skip(f"{DROP_ROLL_H.name} is not present")

    found = re.search(
        r"RaritiesAboveDifficulty\s*=\s*(\d+)\s*;",
        DROP_ROLL_H.read_text(encoding="utf-8"))
    assert found, (
        f"{DROP_ROLL_H.name} no longer declares RaritiesAboveDifficulty")

    assert int(found.group(1)) == model.DROP_RARITIES_ABOVE_DIFFICULTY, (
        f"{DROP_ROLL_H.name} puts a drop {found.group(1)} rarities above the "
        f"difficulty tier and loot.DROP_RARITIES_ABOVE_DIFFICULTY says "
        f"{model.DROP_RARITIES_ABOVE_DIFFICULTY}")


def test_the_engine_uses_the_same_penalty_above_the_tier(model) -> None:
    """And the same divisor, which is what makes the column not a cap."""
    if not DROP_ROLL_H.is_file():
        pytest.skip(f"{DROP_ROLL_H.name} is not present")

    found = re.search(
        r"RarityPenaltyAboveTheTier\s*=\s*([0-9.]+)f?\s*;",
        DROP_ROLL_H.read_text(encoding="utf-8"))
    assert found, (
        f"{DROP_ROLL_H.name} no longer declares RarityPenaltyAboveTheTier")

    assert float(found.group(1)) == pytest.approx(
        model.RARITY_PENALTY_ABOVE_THE_TIER), (
        f"{DROP_ROLL_H.name} divides by {found.group(1)} per rarity above the "
        f"tier and loot.RARITY_PENALTY_ABOVE_THE_TIER says "
        f"{model.RARITY_PENALTY_ABOVE_THE_TIER}")


def test_the_engine_uses_the_same_penalty_above_the_tiers_best(model) -> None:
    """And the same second divisor, per rung above the tier's best rarity.

    The owner's choice of 2026-12-16, "Keep tiers 2-4, cut above (Recommended)".
    Read out of the header, so a change to one copy that skips the other fails.
    """
    if not DROP_ROLL_H.is_file():
        pytest.skip(f"{DROP_ROLL_H.name} is not present")

    found = re.search(
        r"RarityPenaltyAboveTheTiersBest\s*=\s*([0-9.]+)f?\s*;",
        DROP_ROLL_H.read_text(encoding="utf-8"))
    assert found, (
        f"{DROP_ROLL_H.name} no longer declares RarityPenaltyAboveTheTiersBest")

    assert float(found.group(1)) == pytest.approx(
        model.RARITY_PENALTY_ABOVE_THE_TIERS_BEST), (
        f"{DROP_ROLL_H.name} divides by {found.group(1)} per rarity above the "
        f"tier's best and loot.RARITY_PENALTY_ABOVE_THE_TIERS_BEST says "
        f"{model.RARITY_PENALTY_ABOVE_THE_TIERS_BEST}")


def test_the_document_no_longer_says_rarity_equals_the_tier(model) -> None:
    """The two sentences #870 named, which the table alone would not catch.

    They said "Gear and gem rarity equal the difficulty tier" in sections IV and
    VII. The table can be right while the prose beside it still states the old
    rule, which is how the disagreement survived long enough to be shipped.
    """
    if not GDD.is_file():
        pytest.skip("the design document is not present")

    body = GDD.read_text(encoding="utf-8")
    assert "rarity equal the difficulty tier" not in body, (
        "the design document still says gear rarity equals the difficulty "
        "tier. Issue #870 decided it is one rarity above; the table was "
        "changed and this sentence has to say the same thing.")


def test_the_document_says_the_column_is_not_a_cap(model) -> None:
    """The change of 2026-08-23, which the table cannot show on its own.

    The column looks identical whether it caps a drop or merely marks where a
    penalty starts, and the difference is the whole of what the project owner
    asked for: at difficulty tier 1 the capped version dropped only Everyday
    and Quality. A reader given the table alone would take it for a cap, which
    is what it was.
    """
    if not GDD.is_file():
        pytest.skip("the design document is not present")

    body = GDD.read_text(encoding="utf-8")
    assert "Every gear rarity can drop at every difficulty tier" in body, (
        "the design document's difficulty tier table no longer says that its "
        "gear rarity column is not a cap. Without that sentence the table "
        "reads as the hard gate it stopped being on 2026-08-23.")


def test_the_engine_uses_the_same_best_rarity_above_the_reach(model) -> None:
    """`BestRarityAboveTheReach` in the C++ is the model's constant.

    Read out of the header, so a change to one copy that skips the other fails.
    It was `RaritiesAboveTheReachThatDrop`, the cap of issue #2853, until the
    owner's ruling of 2026-12-16 removed the cap.
    """
    if not DROP_ROLL_H.is_file():
        pytest.skip(f"{DROP_ROLL_H.name} is not present")

    header = DROP_ROLL_H.read_text(encoding="utf-8")
    found = re.search(r"BestRarityAboveTheReach\s*=\s*(\d+)\s*;", header)
    assert found, (
        f"{DROP_ROLL_H.name} no longer declares BestRarityAboveTheReach")
    assert int(found.group(1)) == model.BEST_RARITY_ABOVE_THE_REACH, (
        f"{DROP_ROLL_H.name} puts the tier's best rarity {found.group(1)} "
        "rarities above the tier's reach and loot.BEST_RARITY_ABOVE_THE_REACH "
        f"says {model.BEST_RARITY_ABOVE_THE_REACH}")
    assert not re.search(r"RaritiesAboveTheReachThatDrop\s*=", header), (
        f"{DROP_ROLL_H.name} still declares the cap of issue #2853")


ARRIVAL_HEADING = ("| Difficulty tier | Tier's best rarity | Legendary arrives at | "
                   "Mythical arrives at | Ascendant arrives at | Cataclysmic arrives at |")
ARRIVAL_RARITIES = ("Legendary", "Mythical", "Ascendant", "Cataclysmic")


def test_the_document_states_the_arrival_levels_the_model_applies(model) -> None:
    """The design document's table of the levels a drop arrives at, by tier.

    The owner's ruling of 2026-12-16. Its rows read like `| 1 | Masterful | +0 |
    +0 | +0 | +0 |` and `| 5 to 8 | Cataclysmic | +4 | +6 | +8 | +10 |`. Every
    tier must be covered once, its best rarity must be `loot.tier_best_rarity`
    and each level `loot.arrival_gear_level`.
    """
    if not GDD.is_file():
        pytest.skip("the design document is not present")

    body = GDD.read_text(encoding="utf-8")
    assert ARRIVAL_HEADING in body, (
        "the design document has no table headed " + repr(ARRIVAL_HEADING)
        + ", which states the arrival levels of the owner's ruling of 2026-12-16")

    stated: dict[int, tuple[str, tuple[int, ...]]] = {}
    row = re.compile(r"\|\s*(\d+)(?:\s+to\s+(\d+))?\s*\|\s*(\w+)\s*\|"
                     + r"\s*\+(\d+)\s*\|" * len(ARRIVAL_RARITIES) + "$")
    for line in body[body.index(ARRIVAL_HEADING):].splitlines()[2:]:
        match = row.match(line.strip())
        if not match:
            break
        levels = tuple(int(match.group(4 + i)) for i in range(len(ARRIVAL_RARITIES)))
        for tier in range(int(match.group(1)), int(match.group(2) or match.group(1)) + 1):
            assert tier not in stated, f"tier {tier} is in the arrival table twice"
            stated[tier] = (match.group(3), levels)

    wanted = {tier: (model.tier_best_rarity(tier),
                     tuple(model.arrival_gear_level(rarity, tier) for rarity in ARRIVAL_RARITIES))
              for tier in range(1, model.af.DIFFICULTY_TIERS + 1)}
    assert stated == wanted, (
        f"the arrival table states {stated} and the model applies {wanted}")


def test_the_document_no_longer_states_a_hard_cap() -> None:
    """The cap's table, "Highest gear rarity a drop can roll at all", is gone.

    The owner's ruling of 2026-12-16 removed the cap. The table could otherwise
    stay beside the arrival table and contradict it.
    """
    if not GDD.is_file():
        pytest.skip("the design document is not present")
    body = GDD.read_text(encoding="utf-8")
    assert "Highest gear rarity a drop can roll at all" not in body, (
        "the design document still has the table of the hard cap the owner "
        "removed on 2026-12-16")


SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"


def _code(path: pathlib.Path) -> str:
    """The file with its comments removed, so a comment naming a call cannot pass for one."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def test_the_document_states_the_cataclysm_bosses_piece_the_model_drops(model) -> None:
    """The design document's table "The Cataclysm Boss's piece" agrees with `loot.cataclysm_boss_piece_rarity`.

    Issue #2853, the owner's ruling of 2026-11-24, "The next tier's best (Recommended)". Every tier covered once.
    """
    if not GDD.is_file():
        pytest.skip("the design document is not present")
    body = GDD.read_text(encoding="utf-8")
    heading = "| Difficulty tier | The Cataclysm Boss's piece |"
    assert heading in body, "the design document has no table headed 'The Cataclysm Boss's piece' (issue #2853)"
    stated: dict[int, str] = {}
    for line in body[body.index(heading):].splitlines()[2:]:
        match = re.match(r"\|\s*(\d+)(?:\s+to\s+(\d+))?\s*\|\s*(\w+)\s*\|$", line.strip())
        if not match:
            break
        for tier in range(int(match.group(1)), int(match.group(2) or match.group(1)) + 1):
            assert tier not in stated, f"tier {tier} is in the Cataclysm Boss's piece table twice"
            stated[tier] = match.group(3)
    wanted = {tier: model.cataclysm_boss_piece_rarity(tier) for tier in range(1, 9)}
    assert stated == wanted, f"the document states {stated}, the model drops {wanted}"


def test_the_engine_drops_the_cataclysm_bosses_piece_as_the_model_does() -> None:
    """The C++ gives the piece the next tier's best, and the death site drops it last, after the gems. Issue #2853."""
    roll = _code(SOURCE / "Items" / "CataclysmDropRoll.cpp")
    start = roll.index("ECataclysmRarity UCataclysmDropRoll::CataclysmBossPieceRarity(")
    body = re.sub(r"\s+", " ", roll[start:roll.index("}", start)])
    assert "return TierBestRarity(FMath::Min(Tier + 1, DifficultyTiers));" in body, (
        "CataclysmBossPieceRarity no longer gives the next tier's best, which loot.cataclysm_boss_piece_rarity gives")
    death = re.sub(r"\s+", " ", _code(SOURCE / "Character" / "CataclysmEnemyCharacter.cpp"))
    gems = death.find("UCataclysmDropSpawner::SpawnGemsFor(")
    piece = death.find("UCataclysmDropSpawner::SpawnTheCataclysmBossesPieceFor(")
    assert piece != -1, "the death site no longer drops the Cataclysm Boss's piece"
    assert gems != -1 and gems < piece, (
        "the Cataclysm Boss's piece is dropped before the gems, so it moves every draw after it")

def test_the_document_states_the_cow_level_arrival_the_engine_applies(model) -> None:
    """A Cow Level's drops arrive at the next tier's levels, so a tier 1 Cow Level's Legendary arrives at +4.

    The owner's ruling of 2026-12-04 (#3153) gave a Cow Level the next tier's rarity chances. Since the ruling of
    2026-12-16 the arrival level is read at the tier the rarity was rolled at, so it goes with those chances. The
    section must say so, the model must give those two levels, and the engine must give a Cow Level the next tier,
    stopping at the last, and read the arrival level at the tier the rarity was rolled at.
    """
    if not GDD.is_file():
        pytest.skip("the design document is not present")
    body = GDD.read_text(encoding="utf-8")
    start = body.index(ARRIVAL_HEADING)
    section = body[start:body.index("THE CATACLYSM BOSS ALWAYS DROPS ONE PIECE", start)]
    assert "a Legendary from a tier 1 Cow Level arrives at +4" in section, (
        "the arrival section no longer says a tier 1 Cow Level's Legendary arrives at +4")
    assert (model.arrival_gear_level("Legendary", 2), model.arrival_gear_level("Legendary", 1)) == (4, 0), (
        "the model no longer has a Legendary arrive at +4 at tier 2 and +0 at tier 1")
    roll = _code(SOURCE / "Items" / "CataclysmDropRoll.cpp")
    begin = roll.index("int32 UCataclysmDropRoll::RarityTierFor(")
    function = re.sub(r"\s+", " ", roll[begin:roll.index("}", begin)])
    assert ("return SubType == ECataclysmDungeonSubType::CowLevel ? FMath::Min(Tier + 1, DifficultyTiers) : Tier;"
            in function), "RarityTierFor no longer gives a Cow Level the next tier's rarity"
    begin = roll.index("bool UCataclysmDropRoll::RollItem(")
    function = re.sub(r"\s+", " ", roll[begin:roll.index("OutItem.GearLevelAtDrop", begin)])
    assert ": ArrivalGearLevel(GearRarityTable, Rarity, RollsRarityAt);" in function, (
        "RollItem no longer reads a rolled drop's arrival level at the tier its rarity was rolled at")


def test_the_engine_arrival_is_the_models() -> None:
    """`ArrivalGearLevel` is the smaller of the two gates, as `loot.arrival_gear_level` is. Rule C of 2026-12-16."""
    roll = _code(SOURCE / "Items" / "CataclysmDropRoll.cpp")
    begin = roll.index("int32 UCataclysmDropRoll::ArrivalGearLevel(")
    function = re.sub(r"\s+", " ", roll[begin:roll.index("}", begin)])
    assert ("return FMath::Min(GearLevelGateFor(GearRarityTable, Rarity), "
            "GearLevelGateFor(GearRarityTable, TierBestRarity(RarityTier)));") in function, (
        "ArrivalGearLevel is no longer the smaller of the rarity's gate and the tier's best rarity's gate")
