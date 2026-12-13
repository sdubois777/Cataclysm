"""While the Death boss's Soul Siphon channels, an effect is drawn from it along its cone and turns with it.

WHY THIS EXISTS. The owner played the Death boss on 2026-12-12 and ruled: "I think we need to lower the damage on that
attack and give it an actual visual effect if possible. Yes the long narrow cone shows on the ground, but it hits you so
hard so fast that you can't get out of it anyways." The coordinating session asked for an effect from the boss along
the cone, following it as it turns, in the boss's damage type's colour, and named the _SplineVFX pack's ground effects.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, and no automation test can see a Niagara
component run (`-nullrhi`, issue #559). Reading the source as text, and reading the pack's system for the two user
parameters the code writes, does.

WHAT IS NOT: that the effect is drawn, turns and goes in a world. The automation test
`Cataclysm.BossFloor.WhileTheSoulSiphonChannelsAnEffectRunsAlongItsConeTurnsWithItAndIsGoneWhenItEnds` checks that. HOW
IT LOOKS is checked by nobody until the owner plays it.
"""

from __future__ import annotations

import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
EFFECT_H = SOURCE / "AbilitySystem" / "CataclysmSplineEffect.h"
EFFECT_CPP = SOURCE / "AbilitySystem" / "CataclysmSplineEffect.cpp"
GRAVE_CPP = SOURCE / "Character" / "CataclysmGraveGatekeeperCharacter.cpp"
DEFAULT_GAME = REPO_ROOT / "game" / "Config" / "DefaultGame.ini"
SYSTEM = "/Game/_SplineVFX/NS/NS_Spline_MiasmaBoil.NS_Spline_MiasmaBoil"

sys.path.insert(0, str(REPO_ROOT / "tools"))

import package_game  # noqa: E402


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed, so a name written only in a comment does not count."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def braced(text: str, opener: str) -> str:
    """The braces-matched block that follows the first `opener` in `text`."""
    start = text.find(opener)
    assert start != -1, f"no longer has {opener!r}"
    opening = text.index("{", start)
    depth = 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError(f"{opener!r} is not closed")


def test_the_effect_is_the_packs_tintable_ground_effect_drawn_whole():
    source = code(EFFECT_CPP)
    assert f'ACataclysmSplineEffect::SiphonSystemPath =\n\tTEXT("{SYSTEM}");' in source.replace("\r\n", "\n")
    assert 'ACataclysmSplineEffect::ProgressParameter(TEXT("Progress"));' in source
    assert 'ACataclysmSplineEffect::TintParameter(TEXT("Tint"));' in source
    draw = braced(source, "ACataclysmSplineEffect* ACataclysmSplineEffect::Draw(")
    # The whole line from the first frame, and the colour before it is activated.
    assert "SetVariableFloat(ProgressParameter, 1.0f);" in draw
    assert draw.index("SetVariableLinearColor(TintParameter, Primary);") < draw.index("Effect->Activate(")


def test_the_effect_reads_the_spline_it_is_attached_to():
    # The pack's spline reader, in its default source mode, takes the first spline component on the attach parent.
    built = braced(code(EFFECT_CPP), "ACataclysmSplineEffect::ACataclysmSplineEffect()")
    assert "SetRootComponent(Line);" in built
    assert "Effect->SetupAttachment(Line);" in built
    assert "Effect->bAutoActivate = false;" in built


def test_the_siphon_draws_it_as_the_channel_begins_turns_it_and_takes_it_away():
    source = code(GRAVE_CPP)
    begin = braced(source, "void ACataclysmGraveGatekeeperCharacter::BeginTheSiphon()")
    drawn = re.sub(r"\s+", " ", begin)
    assert ("Stream = ACataclysmSplineEffect::Draw(this, ACataclysmSplineEffect::SiphonSystemPath, "
            "ACataclysmEnemyController::FloorUnder(this, GetActorLocation()), SiphonDirection, "
            "Attacks::SiphonLengthCm, UCataclysmSkillEffects::DamageTypeOf(this));") in drawn
    # Not while it is only aimed: the cone alone warns.
    assert "ACataclysmSplineEffect" not in braced(source, "void ACataclysmGraveGatekeeperCharacter::AimTheSiphon(")
    step = braced(source, "void ACataclysmGraveGatekeeperCharacter::StepTheSiphon(")
    assert step.index("SiphonMarker->SetActorRotation(SiphonDirection.Rotation());") < step.index(
        "Stream->Follow(ACataclysmEnemyController::FloorUnder(this, Mine), SiphonDirection);")
    clear = braced(source, "void ACataclysmGraveGatekeeperCharacter::ClearTheSiphon()")
    assert "Stream->Destroy();" in clear and "Stream.Reset();" in clear


def test_it_turns_by_moving_its_splines_points_not_by_turning_its_actor():
    """The owner, 2026-12-12, of the packaged game: "it stays pointing where he initially casts it instead of moving with
    his rotation". It had been turned by turning its actor. Every emitter reads the spline as a particle is born, and
    nothing showed that a turned spline component was read again; moving the points changes the curves themselves."""
    follow = braced(code(EFFECT_CPP), "void ACataclysmSplineEffect::Follow(")
    compact = re.sub(r"\s+", " ", follow)
    assert "Line->SetLocationAtSplinePoint(0, From, ESplineCoordinateSpace::World," in compact
    assert ("Line->SetLocationAtSplinePoint(1, From + Flat.GetSafeNormal() * Length, ESplineCoordinateSpace::World,"
            in compact)
    assert follow.index("SetLocationAtSplinePoint(1,") < follow.index("Line->UpdateSpline();")
    for turning in ("SetActorRotation", "SetActorLocationAndRotation", "SetActorTransform", "SetActorLocation"):
        assert turning not in follow, f"Follow must not move its actor ({turning}); the points carry the turn"


def test_its_folder_is_cooked():
    folders = re.findall(r'^\+DirectoriesToAlwaysCook=\(Path="([^"]+)"\)', DEFAULT_GAME.read_text(encoding="utf-8"),
                         re.M)
    assert SYSTEM.rsplit("/", 1)[0] in folders, "not cooked, so the packaged game would draw no effect"


def test_the_packs_system_exposes_the_two_parameters_written():
    # A parameter the system does not expose is ignored in silence by Niagara, so the names are read from the asset.
    asset = package_game.main_checkout() / "game" / "Content" / "_SplineVFX" / "NS" / "NS_Spline_MiasmaBoil.uasset"
    if not asset.exists():
        pytest.skip(f"the _SplineVFX pack is not installed at {asset}")
    names = set(re.findall(rb"User\.[A-Za-z_()]+", asset.read_bytes()))
    assert b"User.Progress" in names
    assert b"User.Tint" in names
    assert b"NiagaraDataInterfaceSpline" in asset.read_bytes()
