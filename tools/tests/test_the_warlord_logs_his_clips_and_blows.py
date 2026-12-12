"""The Warlord logs every clip he starts and every blow he strikes, one that catches nothing included.

The owner played the packaged game on 2026-12-12 and said of the Warlord, "The bosses attacks seem... off ... Like the
timing is off or something." That play's log showed only the blows that landed on something, so it could not say when
a swing's clip began against its blow, nor which blows caught nothing. The coordinator ruled the same day (branch
fix/warlord-play-1) a log line per Warlord clip beside each blow. These checks hold the wiring; the next play's log is
the evidence that it prints.
"""
from __future__ import annotations

import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
CHARACTER = ROOT / "game" / "Source" / "Cataclysm" / "Character"


def text(name: str) -> str:
    return (CHARACTER / name).read_bytes().decode("utf-8").replace("\r\n", "\n")


def body_of(source: str, signature: str) -> str:
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


def test_only_the_warlord_says_yes() -> None:
    assert "virtual bool LogsItsClipsAndBlows() const { return false; }" in text("CataclysmGatekeeperCharacter.h")
    assert "virtual bool LogsItsClipsAndBlows() const override { return true; }" in text("CataclysmWarlordCharacter.h")
    for other in ("CataclysmPsykerCharacter.h", "CataclysmGraveGatekeeperCharacter.h"):
        path = CHARACTER / other
        if path.exists():
            assert "LogsItsClipsAndBlows" not in text(other), f"{other} logs its clips too, which nobody ruled"


def test_the_base_logs_a_clip_where_it_records_one_and_a_blow_before_it_strikes() -> None:
    cpp = text("CataclysmGatekeeperCharacter.cpp")
    clip = body_of(cpp, "float ACataclysmGatekeeperCharacter::PlayOneShotAtRate(")
    assert clip.index("StartedClips.Add(") < clip.index('TEXT("BOSS CLIP: ')
    assert re.search(r"^\s*if \(LogsItsClipsAndBlows\(\)\)", clip, re.M)
    blow = body_of(cpp, "void ACataclysmGatekeeperCharacter::StrikeThese(")
    assert blow.index('TEXT("BOSS BLOW: ') < blow.index("UCataclysmSkillEffects::ApplyHit(")
    assert "Caught.Num()" in blow and "IsPlayerControlled()" in blow, "the blow line no longer says whom it caught"


def test_every_blow_of_the_warlords_is_named() -> None:
    calls = re.findall(r"^\s*StrikeThese\(([^;]*)\);", text("CataclysmWarlordCharacter.cpp"), re.M)
    assert len(calls) == 7, f"the Warlord strikes through StrikeThese {len(calls)} times, not 7; name the new one"
    unnamed = [call for call in calls if call.count(",") < 3 or 'TEXT("' not in call]
    assert not unnamed, f"these blows are logged with no name: {unnamed}"
    assert 'TEXT("BOSS BLOW: %s sets off on %s Shield Charge line' in text("CataclysmWarlordCharacter.cpp")


def test_only_the_warlord_swings_at_what_is_in_reach_and_the_brain_offers_it_its_basic_attack_only():
    """The owner, 2026-12-12: "There's nothing wrong with a good sword swing against nearby enemies".

    The switch is the Warlord's alone; the shared brain asks it only with the target out of reach, offers the basic
    attack only while it does, and lands the wind-up on whom it began on.
    """
    overrides = [p.name for p in CHARACTER.glob("*.h") if "SwingsAtWhatIsInReach() const override" in text(p.name)]
    assert overrides == ["CataclysmWarlordCharacter.h"], overrides
    brain = text("CataclysmEnemyController.cpp")
    assert "!Swinger || !Swinger->SwingsAtWhatIsInReach() || !Target || IsInReach(Driven, Target)" in brain
    think = brain[brain.index("ECataclysmBrainAction ACataclysmEnemyController::Think()"):]
    think = think[:think.index("\n}\n")]
    assert "SwingAtWhatIsInReach(Driven, Target);" in think, "Think no longer asks for the swing"
    assert brain.count("(bSilenced || bChoosingTheBasicAttackOnly) && !Ability.bIsBasicAttack") == 1
    assert "WindUpStruckInstead = bChoosingTheBasicAttackOnly ? Target : nullptr;" in brain
    assert "Driven->UseEnemyAbility(Landing, LandsOn, WindUpAimedAt);" in brain
