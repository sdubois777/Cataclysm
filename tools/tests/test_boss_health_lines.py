"""A boss's health lines, the warning on starting attributes written mid-fight, and the Relentless line are wired in.

WHY THIS EXISTS. After the seventh play of the Psyker's fight, on 2026-12-06, the project owner saw the boss bar refill
during a Psychic Nova, and the log could not say whether the boss's health had. The coordinating session asked for a
boss health line on every phase change and every 5 s in combat, a warning whenever `ApplyStartingAttributes` (which
writes health again) runs on an enemy after its first frame in combat naming the setter, and a line with what Relentless
regenerated in each 5 s window.

WHY IT IS CHECKED FROM PYTHON AS WELL. The automation tests in `CataclysmBossHealthLogTests.cpp` drive the frame by hand,
because no automation test ticks a world, and continuous integration compiles no C++. So this reads the source: `Tick`
asks each frame, the phase change writes the line, the regeneration step reports what it restored, and every call of
`ApplyStartingAttributes` outside the tests names who made it.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
ENEMY = SOURCE / "Character" / "CataclysmEnemyCharacter.cpp"
BASE = SOURCE / "Character" / "CataclysmCharacterBase.cpp"


def without_comments(text: str) -> str:
    """`text` with every line comment and every block comment removed, so prose naming a call does not pass for it."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return "\n".join(re.sub(r"//.*$", "", line) for line in text.splitlines())


def read_code(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.skip(f"{path.name} is not present")
    return without_comments(path.read_text(encoding="utf-8"))


def body_of(text: str, signature: str) -> str:
    """The body of the one function whose definition is `signature(`."""
    found = [match.start() for match in re.finditer(re.escape(f"{signature}("), text)]
    assert len(found) == 1, f"expected one definition of {signature}, found {len(found)}"
    brace = text.find("{", found[0])
    depth = 0
    for index in range(brace, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[brace:index + 1]
    raise AssertionError(f"the body of {signature} could not be read")


def test_tick_tells_the_creature_each_frame_whether_it_is_in_a_fight() -> None:
    """`Tick` calls `NoteCombatFrame`, which writes the 5 s line and marks the first frame in combat."""
    tick = body_of(read_code(ENEMY), "void ACataclysmEnemyCharacter::Tick")
    assert re.search(r"\bNoteCombatFrame\(", tick), "Tick must call NoteCombatFrame each frame"


def test_a_phase_change_writes_the_bosss_health() -> None:
    """`RefreshPhase` writes `BossHealthLine` for a boss when the phase moves."""
    refresh = body_of(read_code(ENEMY), "bool ACataclysmEnemyCharacter::RefreshPhase")
    assert 'BossHealthLine(TEXT("phase change"))' in refresh, "RefreshPhase no longer writes the boss's health line"
    assert "IsBoss()" in refresh, "and only for a boss"


def test_starting_attributes_written_mid_fight_warn() -> None:
    """`ApplyStartingAttributes` warns, naming its caller, once the creature has entered combat."""
    apply = body_of(read_code(ENEMY), "void ACataclysmEnemyCharacter::ApplyStartingAttributes")
    assert "bEnteredCombat" in apply, "the warning is for a run after the creature's first frame in combat"
    assert re.search(r"UE_LOG\(LogCataclysm,\s*Warning,", apply), "and it is a warning"
    assert "Caller" in apply, "and it names who called it"


def test_every_call_of_starting_attributes_names_its_caller() -> None:
    """Every `ApplyStartingAttributes(...)` call outside the tests passes a name, so the warning can say who asked."""
    unnamed = []
    for path in sorted(SOURCE.rglob("*.cpp")):
        if "Tests" in path.parts:
            continue
        for match in re.finditer(r"ApplyStartingAttributes\(([^)]*)\)", without_comments(path.read_text(encoding="utf-8"))):
            argument = match.group(1).strip()
            if argument.startswith("const TCHAR*"):
                continue  # the definition
            if not argument.startswith('TEXT("'):
                unnamed.append(f"{path.name}: ApplyStartingAttributes({argument})")
    assert not unnamed, f"these calls do not name themselves, so a warning would not say who asked: {unnamed}"


def test_each_regeneration_step_reports_the_health_it_restored() -> None:
    """`RegenerationStep` reads health either side of `ApplyStep` and passes the difference to `OnHealthRegenerated`."""
    step = body_of(read_code(BASE), "void ACataclysmCharacterBase::RegenerationStep")
    apply_at = step.find("UCataclysmRegeneration::ApplyStep(")
    report_at = step.find("OnHealthRegenerated(")
    assert apply_at != -1 and report_at != -1, "RegenerationStep must apply the step and report what it restored"
    assert step.find("HealthBeforeTheStep") < apply_at < report_at, (
        "the health is read before the step and reported after it")


def test_the_relentless_line_is_written_with_the_health_line() -> None:
    """`NoteCombatFrame` writes the Relentless line for a boss carrying it, from what the steps reported."""
    note = body_of(read_code(ENEMY), "bool ACataclysmEnemyCharacter::NoteCombatFrame")
    assert "UCataclysmEnemyModifiers::RelentlessRow" in note and "RegeneratedInWindow" in note
    forward = body_of(read_code(ENEMY), "void ACataclysmEnemyCharacter::OnHealthRegenerated")
    assert "NoteRegeneratedHealth(" in forward


def test_the_creature_panel_writes_its_line_before_it_is_hidden() -> None:
    """`DrawCreaturePanel` asks `LogsAChange` and writes `LogLineFor` before it returns for a creature the strip covers.

    A line written after that return would never say the panel was hidden, which is half of what it is for.
    """
    hud = SOURCE / "Interface" / "CataclysmHUD.cpp"
    draw = body_of(read_code(hud), "void ACataclysmHUD::DrawCreaturePanel")
    asks = draw.find("UCataclysmCreaturePanel::LogsAChange(")
    writes = draw.find("UCataclysmCreaturePanel::LogLineFor(")
    hidden_return = draw.find("if (bHiddenUnderTheBossStrip)")
    assert -1 not in (asks, writes, hidden_return), "DrawCreaturePanel must ask, write the line, then return when hidden"
    assert asks < writes < hidden_return


def test_the_reader_finds_a_call_only_outside_a_comment() -> None:
    """CONTROL: a call named only in a comment is not found."""
    commented = without_comments("void F()\n{\n\t// NoteCombatFrame(1.0f, true);\n}\n")
    assert not re.search(r"\bNoteCombatFrame\(", commented)
