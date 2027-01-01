"""The Hollow, the Void's Quest dungeon, in the model and in the game.

The owner, 2026-12-23, "Your picks work", on the page that offered four floors
in place of 20 to 50 that shrank by one a day; and 2026-10-16, on
its hits, "So, maybe Hollow works, but we shouldn't just flat out erase a city if
they player can't get to it in time."

BOTH HALVES HOLD THE RULE AND THIS FILE HOLDS THEM TOGETHER: how many floors, the
stacks each hit adds, that the hit is counted before its stacks are worked out,
and the rows a Hollow never draws. Each comparison has a control that changes one
side and must be seen.
"""
from __future__ import annotations

import csv
import inspect
import pathlib
import re
import sys
from types import SimpleNamespace

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "sim"))

EMPIRE = REPO_ROOT / "game" / "Source" / "CataclysmEmpire" / "Empire"
SURGE_H = EMPIRE / "CataclysmSurge.h"
SURGE_CPP = EMPIRE / "CataclysmSurge.cpp"
RUN_CPP = EMPIRE / "CataclysmEmpireRun.cpp"
MAP_H = EMPIRE / "CataclysmEmpireMap.h"
MODIFIER_CPP = EMPIRE / "CataclysmDungeonModifier.cpp"
MODIFIERS_CSV = REPO_ROOT / "game" / "Data" / "DungeonModifiers.csv"

STACKS = "int32 FCataclysmDungeon::HollowStacksOnto(int32 CityStacks, int32 Hit) const"
MAKE = "FCataclysmDungeon UCataclysmSurgeScheduler::MakeDungeon("
RESOLVE = "void UCataclysmEmpireRun::ResolveDungeon("
POOL = "TArray<FCataclysmDungeonModifier> UCataclysmDungeonModifierRules::HollowPoolFor("


def read(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return path.read_text(encoding="utf-8")


def code_of(text: str, signature: str) -> str:
    """One C++ function's code, comment lines left out, whitespace collapsed."""
    text = text.replace("\r\n", "\n")
    assert text.count(signature) == 1, f"the source holds {signature!r} {text.count(signature)} times"
    start = text.index(signature)
    end = text.index("\n}\n", start)
    lines = [line for line in text[start:end].splitlines() if not line.strip().startswith("//")]
    return re.sub(r"\s+", " ", "\n".join(lines))


def constant(header: str, name: str) -> int:
    found = re.search(rf"static constexpr int32 {name} = (\d+);", header)
    assert found, f"no 'static constexpr int32 {name}' in the header; renamed?"
    return int(found.group(1))


def the_games_stacks(header: str, source: str, map_header: str):
    most = constant(header, "HollowMostStacksAHit")
    below = constant(header, "HollowCannotEraseBelow")
    ten = constant(map_header, "VoidStacksToErase")
    code = code_of(source, STACKS)
    first = re.search(r"int32 Stacks = FMath::Clamp\(Hit, (\d+), UCataclysmSurgeScheduler::HollowMostStacksAHit\);", code)
    cap = re.search(
        r"if \(CityStacks < UCataclysmSurgeScheduler::HollowCannotEraseBelow\) \{ Stacks = FMath::Min\( ?Stacks, "
        r"UCataclysmEmpireMap::VoidStacksToErase - (\d+) - CityStacks\); \}", code)
    least = re.search(r"return FMath::Max\((\d+), Stacks\);", code)
    assert first and cap and least, "HollowStacksOnto no longer reads as clamp, cap, floor"

    def stacks(hit: int, city_stacks: int) -> int:
        added = max(int(first.group(1)), min(hit, most))
        if city_stacks < below:
            added = min(added, ten - int(cap.group(1)) - city_stacks)
        return max(int(least.group(1)), added)

    return stacks


def disagreements(game) -> list[str]:
    from cataclysm_sim.config import TuningConfig
    from cataclysm_sim.engine import Simulation

    model = SimpleNamespace(cfg=TuningConfig())
    found = []
    for hit in range(1, 8):
        for city_stacks in range(12):
            city = SimpleNamespace(void_stacks=city_stacks)
            wanted = Simulation.hollow_hit_stacks(model, SimpleNamespace(times_resolved=hit - 1), city)
            if wanted != game(hit, city_stacks):
                found.append(f"hit {hit}, city at {city_stacks}: model {wanted}, game {game(hit, city_stacks)}")
    return found


def test_the_games_stacks_are_the_models() -> None:
    found = disagreements(the_games_stacks(read(SURGE_H), read(SURGE_CPP), read(MAP_H)))
    assert not found, "; ".join(found[:8])


@pytest.mark.parametrize("old, new", [
    ("HollowMostStacksAHit = 3;", "HollowMostStacksAHit = 2;"),
    ("HollowCannotEraseBelow = 8;", "HollowCannotEraseBelow = 9;"),
])
def test_the_stacks_comparison_sees_a_changed_constant(old: str, new: str) -> None:
    """**THE CONTROL.**"""
    header = read(SURGE_H)
    assert header.count(old) == 1, "the control's anchor is gone"
    assert disagreements(the_games_stacks(header.replace(old, new), read(SURGE_CPP), read(MAP_H)))


def test_a_hollow_is_exactly_its_floors_in_both() -> None:
    from cataclysm_sim.config import TuningConfig

    assert constant(read(SURGE_H), "HollowFloors") == TuningConfig().hollow_floors == 4
    make = code_of(read(SURGE_CPP), MAKE)
    parts = ["const bool bAHollow = Kind == ECataclysmDungeonType::Quest && Cataclysm == ECataclysmType::Void;",
             "if (bAHollow) { Spec.LeastFloors = HollowFloors; Spec.MostFloors = HollowFloors; }",
             "const bool bFixedFloors = bARift || bAHollow;",
             "Stream.RandRange(Spec.LeastFloors, Spec.MostFloors)",
             "if (!bFixedFloors) { Dungeon.Floors = HalvedByTacticalEntry(",
             "if (!bFixedFloors) { Dungeon.Floors = UpgradedFloors(Rolled, "]
    at = [make.find(part) for part in parts]
    assert -1 not in at, parts[at.index(-1)]
    assert at == sorted(at)


def test_the_hit_is_counted_before_its_stacks_in_both() -> None:
    """The first hit adds 1 only if the count already holds it."""
    from cataclysm_sim.engine import Simulation

    clock = read(REPO_ROOT / "game" / "Source" / "CataclysmEmpire" / "DayClock" / "CataclysmDayClock.cpp")
    assert clock.count("++Timer.TimesResolved;") == 1
    assert ("Dungeon->HollowStacksOnto(Host->VoidStacks, HollowTimer != nullptr ? HollowTimer->TimesResolved : 1)"
            in code_of(read(RUN_CPP), RESOLVE))
    resolve = inspect.getsource(Simulation._resolve)
    hit = inspect.getsource(Simulation._quest_hit)
    assert "self.hollow_hit_stacks(d, city, d.times_resolved)" in hit
    # THE QUEST BRANCH OF `_resolve` COUNTS BEFORE IT HITS.
    assert resolve.index("d.times_resolved += 1") < resolve.index("self._quest_hit(d, city)")


def test_the_rows_a_hollow_never_draws_are_the_same() -> None:
    from cataclysm_sim.modifiers import HOLLOW_NEVER_DRAWS

    code = code_of(read(MODIFIER_CPP), POOL)
    keys = re.findall(r'FName\(TEXT\("(\w+)"\)\)', code)
    with MODIFIERS_CSV.open(encoding="cp1252", newline="") as handle:
        names = {row["Name"].lstrip("\ufeff"): row["ModifierName"] for row in csv.DictReader(handle)}
    assert [names[key] for key in keys] == list(HOLLOW_NEVER_DRAWS)
    assert "return PoolWithout(RiftPoolFor(Pool, DifficultyTier), Never);" in code, "the Guide's rule is the Rift's"


def seal_sentences(header: str) -> list[str]:
    """What the design document must say, built from the numbers the game holds."""
    def number(name: str) -> float:
        return float(re.search(rf"constexpr \w+ {name} = ([0-9.]+)f?;", header).group(1))

    waves = [tuple(map(int, wave)) for wave in
             re.findall(r"\{(\d+), (\d+), (\d+), (\d+)\}", re.search(r"TheWaves\[WavesASeal\] = \{(.*)\};", header).group(1))]
    # THE OWNER, 2026-12-27: "only require 90 seconds. Still 3 waves, but the third wave will happen at the end".
    assert len(waves) == number("WavesASeal") == 3
    hold, every = number("FullHoldSeconds"), number("FullHoldSeconds") / 3
    assert waves[2][3] == 1 and not any(wave[3] for wave in waves[:2])
    assert number("SealsAFloor") == 2 and number("VoidlingsAtMost") == 10 and number("SecondsBetweenVoidlings") == 1
    return [
        f"A seal is a circle {2 * number('RadiusCm') / 100:g} meters across",
        f"{hold:g} seconds of standing on it shut it",
        "Three waves come for each seal",
        f"{waves[0][0]} creatures at {every:g} seconds of progress with at least {waves[0][2]} Heralds, {waves[1][0]} at"
        f" {2 * every:g} seconds with at least {waves[1][2]} Heralds, and {waves[2][0]} as the seal shuts, at {hold:g}"
        f" seconds, with at least {waves[2][2]} Heralds and one Boss",
        "None comes as the seal is first stepped on",
        f"out of {waves[0][1]}, {waves[1][1]} and {waves[2][1]} cracks that open"
        f" {number('RiseNearestCm') / 100:g} to {number('RiseFarthestCm') / 100:g} meters from the seal",
        f"At most {number('MostAlive'):g} creatures of the waves are alive at once",
        "a voidling rises every second, never more than ten alive at once",
    ]


def test_the_design_document_states_the_seals_numbers() -> None:
    """CONTROL: another number in the header asks for a sentence the document does not hold."""
    header = read(REPO_ROOT / "game" / "Source" / "Cataclysm" / "Dungeon" / "CataclysmHollowSeals.h")
    document = read(REPO_ROOT / "docs" / "Cataclysm_GDD_v2.md")
    for sentence in seal_sentences(header):
        assert sentence in document, sentence
    for changed in (header.replace("FullHoldSeconds = 90.0f", "FullHoldSeconds = 60.0f"),
                    header.replace("{40, 8, 4, 0}", "{41, 8, 4, 0}")):
        assert changed != header
        assert not all(sentence in document for sentence in seal_sentences(changed))
