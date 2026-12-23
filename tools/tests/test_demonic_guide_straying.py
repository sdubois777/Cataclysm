"""Demonic Guide after the owner's play of the packaged build on 2026-12-02.

THE OWNER: "Demonic guide - I thought we discussed it leaving yellow footprints at one point? Also, You don't take
damage if you move away from it. And, that flashing pulse effect it has is super annoying. It should also be able to
phase through you/minion/enemies/etc. It gets surrounded by my minions and can't move." And the ruling on the second:
"Damage over time (Recommended): while you are beyond the distance, you lose a share of your maximum health every second
(figure delegated), with a visible tether/warning, and the increased damage taken stays too."

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the Unreal tests that cover these
(`Cataclysm.DungeonModifierEffects.TheGuide...`, `...BeyondTwelveMetres...`, `Cataclysm.Crowd.TheGuideLeavesTheCrowd...`)
never run on a pull request. This reads the source with its comments removed, so a line only a comment states cannot
satisfy it. `test_marker_material_draws_what_it_is_told.py` checks the footprints are drawn.

WHAT IS CHECKED:

  1. the row's sentence states the drain and the distance the constants hold, and the re-apply script writes it;
  2. the guide's beat drains a share of maximum health once a second beyond the chain, typed as the row, and draws the
     tether while beyond and takes it away once back;
  3. no ground zone is drawn for the chain; the steady ring is moved to the guide's feet every beat;
  4. the guide's capsule ignores every character's channel, the guide alone and not an echo of the past;
  5. the guide's brain takes it out of the crowd before it walks;
  6. the footprints say in the log when they begin and when the first is laid.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import reapply_demonic_guide_straying_workbook_edit as reapply  # noqa: E402

SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
EFFECTS_H = SOURCE / "Dungeon" / "CataclysmDungeonModifierEffects.h"
FOOTPRINTS = SOURCE / "Dungeon" / "CataclysmGuideFootprints.cpp"
BASE_CPP = SOURCE / "Character" / "CataclysmCharacterBase.cpp"
ENEMY_H = SOURCE / "Character" / "CataclysmEnemyCharacter.h"
CONTROLLER = SOURCE / "Character" / "CataclysmEnemyController.cpp"
MODIFIERS_CSV = REPO_ROOT / "game" / "Data" / "DungeonModifiers.csv"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"(?<!:)//[^\n]*", " ", text)


def body(text: str, signature: str) -> str:
    """The braces-matched body of the function whose signature opens at `signature`, whitespace squeezed."""
    start = text.find(signature)
    assert start != -1, f"no {signature!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return re.sub(r"\s+", " ", text[opening:index + 1])
    raise AssertionError(f"{signature!r} is not closed")


def figure(text: str, name: str) -> float:
    found = re.search(rf"\b{name}\s*=\s*([0-9.]+)f?\s*;", text)
    assert found, f"no figure named {name}"
    return float(found.group(1))


def step() -> str:
    return body(code(MODE), "void ACataclysmDungeonGameMode::StepDemonicGuide(")


# ---------------------------------------------------------------------------
# 1. The sentence
# ---------------------------------------------------------------------------

def test_the_rows_sentence_states_the_drain_and_the_distance_the_constants_hold():
    with MODIFIERS_CSV.open(encoding="utf-8-sig", newline="") as handle:
        rows = {row["Name"]: row for row in csv.DictReader(handle)}
    sentence = rows["Demonic_Demonic_Guide"]["Description"]
    effects = code(EFFECTS_H)
    percent = figure(effects, "DemonicGuideStrayHealthPercentPerSecond")
    metres = figure(effects, "DemonicGuideChainCm") / 100.0
    assert f"lose {percent:g}% of their maximum health every second" in sentence, sentence
    assert f"more than {metres:g} meters" in sentence, sentence
    assert sentence == reapply.AFTER, "the generated row is not the sentence the re-apply script writes"


def test_the_reapply_script_keeps_the_rulings_phrases_and_changes_only_its_cell():
    assert reapply.BEFORE != reapply.AFTER
    for phrase in ("chained to a demonic guide", "straying too far", "take increased damage"):
        assert phrase in reapply.BEFORE.lower() and phrase in reapply.AFTER.lower(), phrase
    assert (reapply.SHEET, reapply.KEY, reapply.COLUMN, reapply.NAME) == (
        "Dungeon Modifiers", "Modifier Name", "Description", "Demonic Guide")


# ---------------------------------------------------------------------------
# 2. The drain and the tether
# ---------------------------------------------------------------------------

def test_the_beat_drains_a_share_of_maximum_health_once_a_second_beyond_the_chain():
    beat = step()
    drain = beat[beat.index("if (bBeyond) { DemonicGuideSecondsBeyond += BeatSeconds;"):]
    for needed in ("if (DemonicGuideSecondsBeyond >= 1.0f) { DemonicGuideSecondsBeyond -= 1.0f;",
                   "MaximumHealth * Effects::DemonicGuideStrayHealthPercentPerSecond / 100.0f",
                   "Delivery.bIsDamageOverTime = true;",
                   "Delivery.DamageType = DungeonGameModeTypeOfRow(Effects::DemonicGuideKey);",
                   "UCataclysmSkillEffects::ApplyDirectDamage(Source, Player, Drain, Delivery);",
                   "!UCataclysmSkillEffects::IsDead(Player)",
                   "else { DemonicGuideSecondsBeyond = 0.0f; }"):
        assert needed in drain, f"StepDemonicGuide's drain no longer has {needed!r}"
    # AND THE INCREASED DAMAGE TAKEN STAYS, as ruled.
    assert "const float Wanted = bBeyond ? Effects::DemonicGuideDamageTakenMorePercent : 0.0f;" in beat


def test_the_tether_is_drawn_while_beyond_and_taken_away_once_back():
    beat = step()
    assert ("if (bBeyond && IsValid(Guide)) { if (Tether) { Tether->Span(Player->GetActorLocation(), "
            "Guide->GetActorLocation()); }") in beat
    assert ("DemonicGuideTether = ACataclysmDeviceWire::Stretch(World, this, Player->GetActorLocation(), "
            "Guide->GetActorLocation(), Effects::DemonicGuideTetherColourHex);") in beat
    assert "else if (Tether) { Tether->Destroy(); DemonicGuideTether = nullptr; }" in beat
    forget = body(code(MODE), "void ACataclysmDungeonGameMode::ForgetTheGuide()")
    assert "Tether->Destroy();" in forget and "DemonicGuideTether = nullptr;" in forget, (
        "the tether outlives its guide")


# ---------------------------------------------------------------------------
# 3. No zone for the chain, a steady ring instead
# ---------------------------------------------------------------------------

def test_no_ground_zone_is_drawn_for_the_chain_and_the_ring_follows_the_feet():
    beat = step()
    assert "SpawnForTheFloor" not in beat, (
        "the guide's beat spawns a ground zone again; the owner found the chain's redrawn zone 'super annoying'")
    assert "Footprints->MarkGuideAt(Feet);" in beat
    mark = body(code(FOOTPRINTS), "void ACataclysmGuideFootprints::MarkGuideAt(const FVector& FeetAt)")
    assert "if (!MarkerPaint && PrintMaterial)" in mark, "the ring's paint is no longer made once"
    assert "ACataclysmTelegraphMarker::DrawAsRing(MarkerPaint," in mark
    assert "Marker->SetWorldLocationAndRotation(FeetAt + FVector(0.0f, 0.0f, PrintLiftCm), FRotator::ZeroRotator);" in mark
    assert "DemonicGuideChainRedrawCm" not in code(EFFECTS_H)


# ---------------------------------------------------------------------------
# 4. The guide passes through every body
# ---------------------------------------------------------------------------

def test_the_guide_and_a_procession_in_its_place_ignore_every_characters_channel():
    refresh = body(code(BASE_CPP), "void ACataclysmCharacterBase::RefreshPassThroughBody()")
    # SET BACK TOO, issue #3025: a bearer of Funereal Procession is solid again when it fights. Only a capsule that was
    # asked to ignore the others is touched.
    assert ("const bool bThroughEveryBody = PassesThroughEveryBody(); if (bThroughEveryBody || bIgnoresEveryBody) { "
            "Capsule->SetCollisionResponseToChannel(ECC_Pawn, bThroughEveryBody ? ECR_Ignore : ECR_Block); "
            "bIgnoresEveryBody = bThroughEveryBody; }") in refresh
    enemy = re.sub(r"\s+", " ", code(ENEMY_H))
    assert ("virtual bool PassesThroughEveryBody() const override { return bGuidesThePlayerForTheFloorRule || bBearsTheCoffin; }"
            in enemy), "the guide or a bearer at the coffin is stopped by a body, or an echo now is not"


# ---------------------------------------------------------------------------
# 5. Out of the crowd
# ---------------------------------------------------------------------------

def test_the_guides_brain_takes_it_out_of_the_crowd_before_it_walks():
    controller = code(CONTROLLER)
    leave = body(controller, "void ACataclysmEnemyController::LeaveTheCrowdAsTheGuide()")
    assert leave.index("StopMovement();") < leave.index(
        "Crowd->SetCrowdSimulationState(ECrowdSimulationState::Disabled);"), (
        "the guide's walk is not stopped before it leaves the crowd, which the engine refuses mid-walk")
    flat = re.sub(r"\s+", " ", controller)
    guide = flat[flat.index("Guide && Guide->bGuidesThePlayerForTheFloorRule)"):]
    assert guide.index("if (!bGuideLeftTheCrowd) { LeaveTheCrowdAsTheGuide(); }") < guide.index("MoveTo(Request)"), (
        "the guide's brain no longer leaves the crowd before its first walk")


# ---------------------------------------------------------------------------
# 6. The footprints' log
# ---------------------------------------------------------------------------

def test_the_footprints_say_when_they_begin_and_when_the_first_is_laid():
    text = code(FOOTPRINTS)
    begin = body(text, "ACataclysmGuideFootprints* ACataclysmGuideFootprints::Begin(")
    assert 'UE_LOG(LogCataclysm, Log, TEXT("Demonic Guide: its footprints begin at' in begin
    lay = body(text, "void ACataclysmGuideFootprints::LayAt(")
    first = lay.index("if (Laid == 0)")
    assert lay.index('TEXT("Demonic Guide: its first footprint is laid at', first) < lay.index("++Laid;"), (
        "the first print is no longer said in the log before it is counted")
