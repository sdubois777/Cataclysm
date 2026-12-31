"""A run can use only so much gold of earlier runs: 50,000 at open tier 1, 150,000 at 2, 400,000 at 3, all at 4.

THE OWNER, 2026-12-30: "On a fresh start such as ssf, the game is pretty difficult. ... However, if I play on a
character with my gold and full empire tree... it's way too easy." Measured in their logs: Tax Collection paid 333,507
gold in tier 2, the dungeons 137,104. `docs/DECISIONS.md`, 2026-12-30.

THE RULE. The run record keeps the gold earned in this run and not yet spent, and how much of the earlier gold it used.
Usable = this run's gold + (limit - used), at most the balance. Paying takes this run's gold first. Everything added is
this run's. `UCataclysmGameInstance::GoldHeldBy` answers the usable gold, so every price check and every effect that
counts held gold counts only that.

WHY FROM PYTHON. Continuous integration compiles no C++, so `Cataclysm.EarlierGold.` and
`Cataclysm.EarlierGoldOfTheRun.` never run on a pull request. A source read shows what a run cannot: that the balance
is written in ONE file, each write beside the run's count, and that nothing else in the game reads it.
"""

from __future__ import annotations

import json
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"
RUN_H = SOURCE / "CataclysmEmpire" / "Empire" / "CataclysmEmpireRun.h"
RUN_CPP = SOURCE / "CataclysmEmpire" / "Empire" / "CataclysmEmpireRun.cpp"
INSTANCE = SOURCE / "Cataclysm" / "Player" / "CataclysmGameInstance.cpp"
RUN_FIXTURE = REPO_ROOT / "game" / "Tests" / "SaveFixtures" / "Run_v23.json"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    start = text.find(signature)
    assert start != -1, f"no {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{signature!r} never closes")


def squeezed(text: str) -> str:
    return re.sub(r"\s+", " ", text)


# The run's count --------------------------------------------------------------------------------------------------------

def test_the_limits_are_fifty_a_hundred_and_fifty_and_four_hundred_thousand_and_none_from_tier_four() -> None:
    header = code(RUN_H)
    for name, gold in (("One", 50000), ("Two", 150000), ("Three", 400000)):
        assert f"static constexpr int64 EarlierGoldAtOpenTier{name} = {gold};" in header
    limit = squeezed(body(code(RUN_CPP), "int64 UCataclysmEmpireRun::EarlierGoldLimitFor(int32 InOpenTier)"))
    assert "if (InOpenTier >= EverythingOpenTier) { return AllEarlierGold; }" in limit
    assert ("return InOpenTier == 3 ? EarlierGoldAtOpenTierThree : InOpenTier == 2 ? EarlierGoldAtOpenTierTwo : "
            "EarlierGoldAtOpenTierOne;") in limit
    assert "static constexpr int32 EverythingOpenTier = 4;" in header


def test_usable_is_this_runs_gold_and_what_the_limit_leaves_at_most_the_balance() -> None:
    run = code(RUN_CPP)
    usable = squeezed(body(run, "int64 UCataclysmEmpireRun::UsableGoldOf(int64 Balance) const"))
    # THE ONE HELPER SAYS WHICH TIER IS OPEN, so a run saved before 2026-12-30 has all of it.
    assert "EarlierGoldLimitFor(OpenTier()) - FMath::Max<int64>(0, EarlierGoldUsed)" in usable
    assert "return ThisRuns + FMath::Min(Held - ThisRuns, Open);" in usable
    assert "bOpensWithTheTier" not in usable, "ask OpenTier, the one helper"
    # PAYING TAKES THIS RUN'S GOLD FIRST, and only the rest counts against the limit.
    spent = squeezed(body(run, "void UCataclysmEmpireRun::NoteGoldSpent(int64 Gold, int64 BalanceBefore)"))
    assert "const int64 FromThisRun = FMath::Min(Gold, ThisRuns);" in spent
    assert "GoldOfThisRun = ThisRuns - FromThisRun;" in spent
    # COUNTED ONLY WHILE A LIMIT STANDS, so a run from before 2026-12-30 enters its next tier with the whole limit.
    assert ("if (EarlierGoldLimitFor(OpenTier()) != AllEarlierGold) { EarlierGoldUsed = FMath::Max<int64>(0, "
            "EarlierGoldUsed) + (Gold - FromThisRun); }") in spent
    # EVERYTHING ADDED IS THIS RUN'S, whatever `bOpensWithTheTier` says.
    earned = squeezed(body(run, "void UCataclysmEmpireRun::NoteGoldEarned(int64 Gold, int64 BalanceBefore)"))
    assert "GoldOfThisRun = CataclysmEmpireRunGold::ThisRunsIn(GoldOfThisRun, BalanceBefore) + Gold;" in earned
    assert "OpenTier" not in earned and "bOpensWithTheTier" not in earned


def model(tier: int, opens: bool = True):
    """The same arithmetic in Python, to hold the worked figures the documents and the Unreal tests state."""
    limit = {1: 50000, 2: 150000, 3: 400000}.get(min(tier, 4) if opens else 4)
    state = {"own": 0, "used": 0, "balance": 0}

    def usable() -> int:
        own = max(0, min(state["own"], state["balance"]))
        rest = state["balance"] - own
        return own + (rest if limit is None else min(rest, max(0, limit - state["used"])))

    def earn(gold: int) -> None:
        state["own"] = max(0, min(state["own"], state["balance"])) + gold
        state["balance"] += gold

    def spend(gold: int) -> None:
        assert gold <= usable()
        own = max(0, min(state["own"], state["balance"]))
        from_own = min(gold, own)
        state["own"] = own - from_own
        state["used"] += gold - from_own
        state["balance"] -= gold

    return state, usable, earn, spend


def test_the_worked_figures_the_documents_state() -> None:
    state, usable, earn, spend = model(1)
    state["balance"] = 1229083
    # THE LINE THE SCREENS SHOW: "50,000 gold" and "1,179,083 more from earlier runs opens in higher tiers."
    assert (usable(), state["balance"] - usable()) == (50000, 1179083)
    spend(30000)
    assert usable() == 20000
    earn(10000)
    assert usable() == 30000
    spend(25000)
    assert (usable(), state["own"], state["used"]) == (5000, 0, 45000)
    earn(25000)  # a price given back
    assert usable() == 30000, "giving a price back leaves what could be used before it was paid"
    for tier, expected in ((1, 50000), (2, 150000), (3, 400000), (4, 1229083), (8, 1229083)):
        fresh, fresh_usable, _, _ = model(tier)
        fresh["balance"] = 1229083
        assert fresh_usable() == expected, tier
    older, older_usable, _, _ = model(1, opens=False)
    older["balance"] = 1229083
    assert older_usable() == 1229083, "a run saved before 2026-12-30 keeps all its gold"


def test_a_win_and_a_loss_hand_both_counts_to_the_next_run() -> None:
    """So what a character earned in tier 1 is its own in tier 2, the limit is one total, and a loss gives no new one."""
    instance = code(INSTANCE)
    for signature, name in (("UCataclysmEmpireRun* UCataclysmGameInstance::BeginTheRunAfterAWin(", "Won"),
                            ("UCataclysmEmpireRun* UCataclysmGameInstance::BeginTheRunAfterALoss(", "Lost")):
        text = squeezed(body(instance, signature))
        read = (f"const int64 GoldOfThe{name}Run = {name}->GoldOfThisRun; "
                f"const int64 EarlierGoldThe{name}RunUsed = {name}->EarlierGoldUsed;")
        handed = f"Next->GoldOfThisRun = GoldOfThe{name}Run; Next->EarlierGoldUsed = EarlierGoldThe{name}RunUsed;"
        assert read in text and handed in text, signature
        # READ BEFORE THE NEXT RUN REPLACES THE OLD ONE, whose object is not read after it.
        assert text.index(read) < text.index("BeginACharactersEmpireRunFacing(") < text.index(handed), signature


def test_a_load_counts_a_solo_self_found_characters_gold_as_its_own() -> None:
    """Its balance is shared with nothing, so none of it is gold of earlier runs.

    A run record written before 2026-12-30 holds no count and reads 0, and a run begun because the record could not be
    read starts at 0: without this, what the character saved before that day is closed once it wins its present tier.
    An ordinary character is left as read. `Cataclysm.SaveLoad.ASoloSelfFoundCharactersSavedGoldIsItsOwn...` run it.
    """
    load = squeezed(body(code(SOURCE / "Cataclysm" / "Save" / "CataclysmSaveLoad.cpp"),
                         "FCataclysmLoadReport FCataclysmSaveLoad::CharacterAndRun("))
    counted = ("UCataclysmEmpireRun* Run = Instance->EmpireRun.Get(); "
               "if (Run != nullptr && State->GetPartition().bSoloSelfFound) "
               "{ Run->GoldOfThisRun = FMath::Max(Run->GoldOfThisRun, State->GetOwnGold()); }")
    assert counted in load
    # AFTER THE CHARACTER WENT BACK, which sets its own gold, AND AFTER BOTH WAYS THE GAME COMES BY ITS RUN: the one
    # read from the record, and the new one begun when there is none to read.
    restored = load.index("FCataclysmSaveApply::CharacterInto(")
    read = load.index("Instance->EmpireRun = RestoredEmpire;")
    begun = load.index("Instance->BeginACharactersEmpireRun(")
    assert max(restored, read, begun) < load.index(counted)


# The one place ------------------------------------------------------------------------------------------------------------

def test_the_gold_held_is_the_gold_that_can_be_used() -> None:
    instance = code(INSTANCE)
    held = squeezed(body(instance, "bool UCataclysmGameInstance::GoldHeldBy(const UObject* WorldContext, int64& OutGold)"))
    assert "OutGold = CataclysmGameInstanceGold::UsableOf(WorldContext, Whole);" in held
    usable = squeezed(body(instance, "int64 UsableOf(const UObject* WorldContext, int64 Balance)"))
    assert "return Run != nullptr ? Run->UsableGoldOf(Balance) : FMath::Max<int64>(0, Balance);" in usable
    closed = squeezed(body(instance, "bool UCataclysmGameInstance::GoldClosedBy("))
    assert "OutClosed = FMath::Max<int64>(0, Whole - CataclysmGameInstanceGold::UsableOf(WorldContext, Whole));" in closed
    text = squeezed(body(instance, "FString UCataclysmGameInstance::GoldClosedText("))
    assert 'TEXT("%s more from earlier runs opens in higher tiers.")' in text
    assert "Closed > 0" in text, "no line when no gold is closed"


def test_every_write_of_the_balance_is_counted_by_the_run() -> None:
    """Each function that changes the balance tells the run, so no gold is earned or paid uncounted."""
    instance = code(INSTANCE)
    adds = {
        "bool UCataclysmGameInstance::AddGoldFor(": 2,
        "bool UCataclysmGameInstance::UndoCreditFor(": 2,
        "bool UCataclysmGameInstance::AddPickedUpGoldFor(": 2,
    }
    takes = {
        "bool UCataclysmGameInstance::SpendGoldFor(": 2,
        "bool UCataclysmGameInstance::SpendGoldOnCreditFor(": 2,
        "int64 UCataclysmGameInstance::RepayTheDaysPartFor(": 2,
    }
    for signature, count in adds.items():  # a Solo Self-Found character's own balance, and an account's
        assert body(instance, signature).count("CataclysmGameInstanceGold::NoteEarned(") == count, signature
    for signature, count in takes.items():
        text = body(instance, signature)
        assert text.count("CataclysmGameInstanceGold::NoteSpent(") == count, signature
        assert text.count("CataclysmGameInstanceGold::UsableOf(") == count, f"{signature} pays more than can be used"
    # AN EARNING GOES THROUGH `AddGoldFor`, and `BankGold` is reached only from there.
    assert "AddGoldFor(WorldContext, Paid, bOutIntoTheCharacter)" in body(
        instance, "bool UCataclysmGameInstance::EarnGoldFor(")
    assert len(re.findall(r"\bBankGold\(", instance)) == 2, "the definition and `AddGoldFor`'s call"

    # AND THERE IS NO OTHER WRITE: every change of either balance in this file is inside one of those functions.
    writes = re.compile(r"Account->Gold\s*(?:\+=|-=|=(?!=))|SetOwnGold\(|AddOwnGold\(")
    inside = sum(len(writes.findall(body(instance, signature))) for signature in {**adds, **takes})
    banked = len(writes.findall(body(instance, "UCataclysmAccountSave* UCataclysmGameInstance::BankGold(")))
    assert banked == 1
    assert len(writes.findall(instance)) == inside + banked, "a balance is written outside the counted functions"


def test_nothing_else_in_the_game_reads_or_writes_a_balance() -> None:
    """Ten files ask the gold functions; none reaches the balance itself, so none can price or count closed gold."""
    own = re.compile(r"\b(?:GetOwnGold|SetOwnGold|AddOwnGold)\(")
    account = re.compile(r"\bAccount(?:->|\.)Gold\b(?!Owed|Spent)")
    allowed = {
        "CataclysmGameInstance.cpp",   # the one place
        "CataclysmPlayerState.h",      # where a Solo Self-Found character's own gold is kept
        "CataclysmSaveGather.cpp",     # a save writes the whole balance
        "CataclysmSaveApply.cpp",      # and a load puts it back
        "CataclysmSaveLoad.cpp",       # and counts a Solo Self-Found character's as its own (the test below)
    }
    offenders = []
    for path in sorted(SOURCE.rglob("*")):
        if path.suffix not in {".cpp", ".h"} or "Tests" in path.parts or path.name in allowed:
            continue
        text = code(path)
        if own.search(text) or account.search(text):
            offenders.append(path.name)
    assert not offenders, f"{offenders} reach a gold balance themselves; ask UCataclysmGameInstance::GoldHeldBy"


def test_every_effect_that_counts_held_gold_asks_for_the_gold_that_can_be_used() -> None:
    instance = code(INSTANCE)
    wire = squeezed(body(instance, "void UCataclysmGameInstance::WireTheRunToTheBalance("))
    # IMPERIAL RESERVE AND THE GILDED PATH read `GoldHeldAtTierOne`, which is set here.
    assert "Run->GoldHeldAtTierOne = " in wire and "!GoldHeldBy(Weak.Get(), Held)" in wire
    # WEALTH INTEREST, PAX IMPERIALIS AND TAX COLLECTION are the day's income, counted from the same answer; TREASURY
    # GUARD and the bailout pay their fee from it.
    assert wire.count("GoldHeldBy(Paying, Held)") >= 3
    assert wire.count("SpendGoldFor(Paying, Fee, bFromTheCharacter)") == 2
    # VENTURE CAPITAL reads the gold held at each kill.
    mode = code(SOURCE / "Cataclysm" / "Dungeon" / "CataclysmDungeonGameMode.cpp")
    assert "State.GoldHeld = UCataclysmGameInstance::GoldHeldBy(this, Held) ? Held : 0;" in mode
    # A CITY UPGRADE'S PRICE, THE FORGE'S AND THE MERCHANT'S are checked against it.
    purchase = code(SOURCE / "Cataclysm" / "Player" / "CataclysmCityUpgradePurchase.cpp")
    assert "return UCataclysmGameInstance::GoldHeldBy(WorldContext, Held) ? Held : 0;" in purchase
    forge = code(SOURCE / "Cataclysm" / "Player" / "CataclysmForgeCraft.cpp")
    assert "return UCataclysmGameInstance::GoldHeldBy(WorldContext, Held) ? Held : 0;" in forge
    assert "UCataclysmGameInstance::GoldHeldBy(WorldContext, Held)" in code(
        SOURCE / "Cataclysm" / "Items" / "CataclysmMerchant.cpp")


def test_every_screen_that_shows_the_balance_adds_the_line_about_closed_gold() -> None:
    interface = SOURCE / "Cataclysm" / "Interface"
    for name in ("CataclysmCityScreenLayout.cpp", "CataclysmEmpireMapWidget.cpp", "CataclysmForgeWidget.cpp",
                 "CataclysmMerchantWidget.cpp"):
        assert "UCataclysmGameInstance::WithTheGoldClosedLine(" in code(interface / name), name
    # THE INVENTORY SHOWS THE GOLD THAT CAN BE USED AND NOT THE LINE: its header is a band one line high (25 px), so a
    # second line lay on the first row of items, and the sentence does not fit beside the header's own text.
    inventory = code(interface / "CataclysmInventoryWidget.cpp")
    assert "UCataclysmGameInstance::GoldBalanceText(this)" in inventory
    assert "WithTheGoldClosedLine" not in inventory and "GoldClosedText" not in inventory
    line = squeezed(body(code(INSTANCE), "FString UCataclysmGameInstance::WithTheGoldClosedLine("))
    assert 'return Closed.IsEmpty() ? Shown : Shown + TEXT("\\n") + Closed;' in line
    # AND NO OTHER SCREEN SHOWS A BALANCE WITHOUT IT: each reader of the balance's text or of the gold held, in the
    # interface, is one of those four or the inventory. The map's line is built in its layout and shown by its widget.
    shows = re.compile(r"GoldBalanceText\(|GoldHeldBy\(")
    readers = sorted(path.name for path in interface.glob("*.cpp")
                     if shows.search(code(path)) and not path.name.endswith("Shots.cpp"))
    assert readers == ["CataclysmCityScreenLayout.cpp", "CataclysmEmpireMapLayout.cpp", "CataclysmForgeWidget.cpp",
                       "CataclysmInventoryWidget.cpp", "CataclysmMerchantWidget.cpp"], readers


# Saved ----------------------------------------------------------------------------------------------------------------------

def test_the_runs_count_is_saved_with_a_default_and_stands_in_the_example_file() -> None:
    records = squeezed(code(SOURCE / "Cataclysm" / "Save" / "CataclysmSaveRecords.h"))
    for name in ("GoldOfThisRun", "EarlierGoldUsed"):
        assert (f'UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save") int64 {name} = 0;'
                in records), name
        assert f"int64 {name} = 0;" in squeezed(code(RUN_H)), name
        assert f"Record.{name} = Run.{name};" in code(SOURCE / "Cataclysm" / "Save" / "CataclysmSaveGather.cpp")
        assert f"Run.{name} = FMath::Max<int64>(0, Record.{name});" in code(
            SOURCE / "Cataclysm" / "Save" / "CataclysmSaveApply.cpp")
    # NOT A VERSION BUMP: a file without the values reads 0 for both, and that run has everything open anyway.
    assert re.search(r"class CATACLYSM_API UCataclysmRunSave\b.*?SchemaVersionNow = 23;", records)
    fixture = json.loads(RUN_FIXTURE.read_text(encoding="utf-8"))
    assert (fixture["GoldOfThisRun"], fixture["EarlierGoldUsed"]) == (23750, 50000)
    assert fixture["SchemaVersion"] == 23
