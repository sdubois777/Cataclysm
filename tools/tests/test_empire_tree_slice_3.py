"""The owner's edit of the empire upgrade tree, 2026-12-17, slice 3: Imperial Command, Reclaimer's Resolve, Treasury Guard.

WHY THIS EXISTS. The owner's edit gave three nodes texts that needed a system the game did not have, so all three were
refused until this slice built them:

  Imperial Command      "Cities can now have up to 5 upgrades": two more upgrade slots on every city, so four on
                        Heretic (F10). A respec that takes it away leaves each city what it holds, and no new upgrade
                        starts until it is under the limit (R1).
  Reclaimer's Resolve   1% less damage a point for each DISTINCT city reclaimed, "Only once per unique city
                        reclaimed", its 15% cap kept (R2, R3). A save from before keeps its count (R5).
  Treasury Guard        every 30 days, 100,000 tier 1 gold, all or nothing, restores 5% a point of its maximum defence
                        to the living city with the LOWEST ABSOLUTE defence below its maximum, the lowest id on a tie
                        (F6, R4).

And Imperial Command's old rule, 40% less damage for a city holding two upgrades, is gone from the code (R6).

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the `Cataclysm.EmpireTreeCity.` and
`Cataclysm.EmpireTreeEvents.` automation tests never run on a pull request.
"""

from __future__ import annotations

import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"
EMPIRE = SOURCE / "CataclysmEmpire" / "Empire"
TREE_CPP = SOURCE / "Cataclysm" / "Player" / "CataclysmEmpireTree.cpp"
MAP_H = EMPIRE / "CataclysmEmpireMap.h"
MAP_CPP = EMPIRE / "CataclysmEmpireMap.cpp"
RUN_H = EMPIRE / "CataclysmEmpireRun.h"
RUN_CPP = EMPIRE / "CataclysmEmpireRun.cpp"
BONUSES_CPP = EMPIRE / "CataclysmEmpireTreeBonuses.cpp"
INSTANCE = SOURCE / "Cataclysm" / "Player" / "CataclysmGameInstance.cpp"
GATHER = SOURCE / "Cataclysm" / "Save" / "CataclysmSaveGather.cpp"
APPLY = SOURCE / "Cataclysm" / "Save" / "CataclysmSaveApply.cpp"
RECORDS = SOURCE / "Cataclysm" / "Save" / "CataclysmSaveRecords.h"
sys.path.insert(0, str(REPO_ROOT / "tools"))

import generate_datatables as gen  # noqa: E402

THE_THREE = ("Imperial Command", "Reclaimer's Resolve", "Treasury Guard")


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str, where: str) -> str:
    """The braces-matched body of the function whose signature opens at `signature`."""
    start = text.find(signature)
    assert start != -1, f"{where} no longer defines {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{signature!r} in {where} is not closed")


def case(text: str, kind: str) -> str:
    """The lines of the `case` for `kind`, up to its `break`."""
    start = text.find(f"case ECataclysmEmpireTreeEffect::{kind}:")
    assert start != -1, f"CataclysmEmpireTree.cpp has no case for {kind}"
    return text[start:text.index("break;", start)]


def test_the_three_are_built_with_the_owners_figures_and_none_is_refused() -> None:
    assert gen.EMPIRE_TREE_EFFECTS["Imperial Command"] == [("UpgradeSlotsMore", 2)]
    assert gen.EMPIRE_TREE_EFFECTS["Reclaimer's Resolve"] == [("DamageTakenPerCityReclaimed", 0.01, 0, "", 0.15)]
    assert gen.EMPIRE_TREE_EFFECTS["Treasury Guard"] == [("LowestDefenceRestoredEveryThirtyDays", 0.05)]
    built = {name: gen.EMPIRE_TREE_BUILT.get(name) for name in THE_THREE}
    assert built == {"Imperial Command": 3, "Reclaimer's Resolve": 3, "Treasury Guard": 6}, built
    refused = [name for name in THE_THREE if name in gen.EMPIRE_TREE_REFUSED]
    assert not refused, f"still refused: {refused}"
    for reason in ("upgrade slots", "distinct reclaims", "defence restore"):
        assert reason not in gen.EMPIRE_TREE_SYSTEMS, f"the system {reason!r} is built and nothing waits on it"


def test_imperial_commands_old_forty_percent_is_gone_from_the_code() -> None:
    # R6: the dead rule and its kind are removed, not left behind with no node setting them.
    assert "DamageTakenWithUpgrades" not in gen.EMPIRE_TREE_EFFECT_KINDS
    for path in (TREE_CPP, MAP_H, BONUSES_CPP, RUN_CPP):
        text = code(path)
        for name in ("DamageTakenWithUpgrades", "UpgradesForImperialCommand", "UpgradesHeld"):
            assert name not in text, f"{path.name} still names {name}"


def test_every_reader_of_a_citys_slots_counts_the_trees() -> None:
    slots = body(code(MAP_CPP), "int32 UCataclysmEmpireMap::SlotsPerCity() const", "CataclysmEmpireMap.cpp")
    assert "UpgradeSlots + FMath::Max(0, TreeBonuses.UpgradeSlotsMore)" in slots, "SlotsPerCity leaves out the tree"
    free = body(code(MAP_CPP), "int32 UCataclysmEmpireMap::FreeUpgradeSlots(", "CataclysmEmpireMap.cpp")
    # R1: never below nought, so a city over the limit after a respec keeps what it holds and starts nothing new.
    assert "FMath::Max(0, SlotsPerCity() - City->Upgrades.Num() - City->Building.Num())" in free
    assert "+= FMath::RoundToInt(Total)" in case(code(TREE_CPP), "UpgradeSlotsMore")
    # Every file outside the map that reads the run's slots reads them through SlotsPerCity, but for Begin, which sets
    # them, and the save, which keeps the run's own (the tree's are the character's, applied on load).
    stale = []
    for path in SOURCE.rglob("*.cpp"):
        if "Tests" in path.parts or path == MAP_CPP:
            continue
        text = code(path)
        if re.search(r"Map->UpgradeSlots\b", text):
            stale.append(path.relative_to(SOURCE).as_posix())
    assert sorted(stale) == ["Cataclysm/Save/CataclysmSaveApply.cpp", "Cataclysm/Save/CataclysmSaveGather.cpp",
                             "CataclysmEmpire/Empire/CataclysmEmpireRun.cpp"], (
        f"these read the run's slots without the tree's: {sorted(stale)}; only Begin and the save may")
    for path in (GATHER, APPLY):
        found = re.findall(r"[^\n;]*Map->UpgradeSlots\b[^\n;]*;", code(path))
        assert found and all("CityUpgradeSlots" in line for line in found), f"{path.name} reads the slots for {found}"
    assert "Map->UpgradeSlots = UCataclysmCityUpgradeRules::SlotsFor(" in code(RUN_CPP)


def test_reclaimers_resolve_counts_each_city_once_and_the_save_keeps_which() -> None:
    run = code(RUN_CPP)
    guarded = re.search(r"if \(!ReclaimedCityIds\.Contains\(CityId\)\)\s*\{\s*ReclaimedCityIds\.Add\(CityId\);"
                        r"\s*\+\+CitiesReclaimed;\s*\}", run)
    assert guarded, "a reclaim does not count only the first time a city comes back"
    assert run.count("++CitiesReclaimed;") == 1, "another place still counts a reclaim"
    assert "ReclaimedCityIds.Reset();" in run, "a run begun again keeps the cities reclaimed in the last"
    assert "TArray<int32> ReclaimedCityIds;" in code(RUN_H)
    assert re.search(r"UPROPERTY\(SaveGame[^)]*\)\s*TArray<int32> ReclaimedCityIds;", code(RECORDS))
    assert "Record.ReclaimedCityIds = Run.ReclaimedCityIds;" in code(GATHER)
    assert "Run.ReclaimedCityIds = Record.ReclaimedCityIds;" in code(APPLY)


def test_treasury_guard_restores_the_lowest_absolute_defence_below_full_when_paid() -> None:
    run = code(RUN_CPP)
    intervals = body(run, "void UCataclysmEmpireRun::RunTreeIntervals(int32 Today)", "CataclysmEmpireRun.cpp")
    assert "RunTreasuryGuard(Today);" in intervals
    guard = body(run, "void UCataclysmEmpireRun::RunTreasuryGuard(int32 Today)", "CataclysmEmpireRun.cpp")
    assert "Today % FCataclysmEmpireTreeBonuses::TreasuryGuardIntervalDays != 0" in guard
    assert "TreeBonuses.TreasuryGuardDefenceRestored <= 0.0f" in guard
    # R4: the absolute defence, not the share; living; below its maximum; the lowest id on a tie.
    assert "const float Defence = Map->DefenceOf(City);" in guard and "DefenceFractionOf" not in guard
    assert "if (!City.IsAlive())" in guard
    assert "if (Defence >= Map->EffectiveMaxDefence(City))" in guard
    assert "(Defence == LowestDefence && City.CityId < Lowest->CityId)" in guard
    # Paid first, restored only when paid, and capped at the maximum.
    paid = guard.index("PayTheTreasuryGuard(*this, CityId)")
    assert "if (!PayTheTreasuryGuard || !PayTheTreasuryGuard(*this, CityId))" in guard
    restore = guard.index("MaxDefence * TreeBonuses.TreasuryGuardDefenceRestored")
    assert paid < restore and "FMath::Min(MaxDefence," in guard[paid:]
    assert "Bonuses.TreasuryGuardDefenceRestored += Total;" in case(code(TREE_CPP),
                                                                      "LowestDefenceRestoredEveryThirtyDays")
    header = code(MAP_H)
    assert re.search(r"TreasuryGuardIntervalDays = 30;", header)
    assert re.search(r"TreasuryGuardFeeAtTierOne = 100000;", header)


def test_the_game_pays_treasury_guards_fee_all_or_nothing_at_the_tiers_scale() -> None:
    wire = body(code(INSTANCE), "void UCataclysmGameInstance::WireTheRunToTheBalance(", "CataclysmGameInstance.cpp")
    start = wire.index("Run->PayTheTreasuryGuard = ")
    hook = wire[start:]
    assert re.search(r"FCataclysmEmpireTreeBonuses::TreasuryGuardFeeAtTierOne\)\s*\*\s*"
                     r"UCataclysmDropRoll::GoldScaleFor\(GuardRun\.DifficultyTier\)", hook), (
        "the fee is not 100,000 tier 1 gold at the run's tier's scale")
    # Too little held, or no balance: nothing spent, and the log says why.
    assert "if (!bBalance || Held < Fee || !SpendGoldFor(Paying, Fee, bFromTheCharacter))" in hook
    assert hook.count("TreasuryGuardLine(") == 2, "the log does not say what happened both when paid and when not"
