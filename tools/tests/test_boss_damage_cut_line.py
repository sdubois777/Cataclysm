"""A boss writes a fight-log line naming each cut on what it deals when they change, and asks every frame.

WHY THIS EXISTS. After the seventh play of the Psyker's fight, on 2026-12-06, every blow the Psyker sent was 0.8 of its
designed share and nothing in the log said why. The coordinating session ruled: "add one boss fight-log line that names
each active damage cut on the boss when it changes". `ACataclysmEnemyCharacter::NoteDamageCutsIfChanged` writes it from
`UCataclysmAbilitySystemComponent::DamageCutsDescription`.

WHY IT IS CHECKED FROM PYTHON AS WELL. The automation tests in `CataclysmBossDamageCutLogTests.cpp` call the function by
hand, because no automation test ticks a world, and continuous integration compiles no C++ at all. So this reads the
source: `Tick` calls it, outside a comment, and the description reads each cut `WeaponDamageOf` applies.
"""

from __future__ import annotations

import pathlib
import re

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
ENEMY = SOURCE / "Character" / "CataclysmEnemyCharacter.cpp"
ABILITY_SYSTEM = SOURCE / "AbilitySystem" / "CataclysmAbilitySystemComponent.cpp"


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


def test_tick_asks_whether_the_cuts_changed_each_frame() -> None:
    """`ACataclysmEnemyCharacter::Tick` calls `NoteDamageCutsIfChanged`, so the line is written in play."""
    tick = body_of(read_code(ENEMY), "void ACataclysmEnemyCharacter::Tick")
    assert re.search(r"\bNoteDamageCutsIfChanged\(\s*\)\s*;", tick), (
        "Tick must call NoteDamageCutsIfChanged: nothing announces a debuff ending, so the boss has to ask each frame")


def test_only_a_boss_writes_the_line_and_it_writes_the_description() -> None:
    """The line is a boss's, and it is the description, compared with the last one written."""
    note = body_of(read_code(ENEMY), "bool ACataclysmEnemyCharacter::NoteDamageCutsIfChanged")
    assert "IsBoss()" in note, "only a boss writes the damage-cut line"
    assert "DamageCutsDescription()" in note, "the line is the ability system's description of its cuts"
    assert "DamageCutsLogged" in note, "and it is written only when it differs from the last one written"
    assert note.count("UE_LOG(LogCataclysm") == 2, "one line for a change to some cut, one for the last cut ending"


def test_the_description_names_every_cut_a_creatures_blow_is_worth_less_for() -> None:
    """Each cut `WeaponDamageOf` applies is read by the description: the debuffs', a Siphon's, the riders', Weaken's."""
    code = read_code(ABILITY_SYSTEM)
    description = body_of(code, "FString UCataclysmAbilitySystemComponent::DamageCutsDescription")
    for read, cut in (
        ("DebuffDamageCuts", "each debuff's cut"),
        ("SiphonDamageCutPercentNow()", "a Siphon's cut"),
        ("ECataclysmAilmentRider::DamageDealt", "an ailment's damage-dealt rider"),
        ("GetAttackDamageAttribute()", "the attack damage held below its base, where Weaken works"),
        ("UCataclysmSkillEffects::WeaponDamageOf(this)", "what a blow sends after them all"),
    ):
        assert read in description, f"DamageCutsDescription no longer reads {cut} ({read})"


def test_the_reader_finds_a_call_only_outside_a_comment() -> None:
    """CONTROL: a call named only in a comment is not found."""
    commented = without_comments("void F()\n{\n\t// NoteDamageCutsIfChanged();\n}\n")
    assert not re.search(r"\bNoteDamageCutsIfChanged\(\s*\)\s*;", commented)
