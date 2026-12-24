"""Every function in the game that writes the class resource names a source for the Fervour log.

THE RULE, from the Saboteur rework's slice (a), 2026-12-02: `UCataclysmClassResourceAttributeSet::PostAttributeChange`
writes one line for every change to a player's pool, naming the source an `FCataclysmFervourSource` set for it, and
`unnamed` when none did. This holds the C++ to naming one: a function that writes the pool and makes no
`FCataclysmFervourSource` before the write fails here, by file and function.

WHAT COUNTS AS A WRITE, read from the source text: a call to `ApplyModToAttribute` or `SetNumericAttributeBase` whose
first argument is `UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()` itself, or a name the same
function assigns it to or compares with it (`Pool = ...`, `Held == ...`). A write through a gameplay effect is not read
here; it reaches the log as `unnamed`, which is the log's own way of showing a gap. THE SCOPE IS REPORTED: the number of
writes found is pinned below, so a change to how functions are split that finds fewer fails rather than passing on
nothing.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source"

POOL = "UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()"
GUARD = "FCataclysmFervourSource"

# NOT A PLAYER'S POOL: each is a creature wearing a player's build, on its own ability system, which the log leaves out.
EXEMPT_FILES = {
    "CataclysmConsumptionDoubleCharacter.cpp": "the Consumption Double, a creature with its own ability system",
    "CataclysmCorruptedStalkerCharacter.cpp": "a Corrupted Stalker, a creature with its own ability system",
}

# MEASURED 2026-12-02 on feat/saboteur-gadgets-stand-and-reserve: the writes this check finds. A new write moves it.
# 24 SINCE THE SABOTEUR REWORK'S SLICE (b), 2026-12-03, from 27: Overcharge's payment (`ACataclysmMinion::Empower`),
# Overclock's drain (`ACataclysmMinion::StepGadgetReadings`) and Reinforced Housing's payment
# (`CataclysmWarTreesW2::TakeFervourExactly`) are reserves now and write nothing to the pool.
# 25 SINCE THE SOUL COLLECTOR TREE'S SLICE 7, 2026-12-20: Soul Barrage's spend (`UCataclysmSkillTemplate::SpendSoulBarrage`).
# 26 SINCE ITS SLICE 5, the same day: Reap Again's spend (`UCataclysmSkillTemplate::SpendReapAgain`).
# 25 SINCE ITS SLICE 8, the same day: the old Phylactery's lethal save
# (`UCataclysmAbilitySystemComponent::TakeFervourForLethalSave`) is deleted; the new Phylactery spends no Fervour.
# 26 SINCE THE OWNER'S BULWARK TREE EDIT, 2026-12-21: Fervour lost to Unbroken's soak and Bloodied but Unbroken's
# payment (`FCataclysmWarFervour::LoseFromPool`), which names its source as every other write does.
# 27 SINCE THE SINGULARITY'S TREE, 2026-12-21: its decay (`UCataclysmFervour::MoveDecayStep`), logged as "decay after a
# move".
# 28 SINCE THE FILM OF THE DEMONIC DAGGER'S SKILLS, 2026-12-22: it fills the pool before each take (`Stage` in
# CataclysmSkillFilm.cpp), in a development build only.
# 29 SINCE THE MAW'S TREE, the same day: its hunger (`UCataclysmFervour::HungerStep`), logged as "hunger".
# 30 SINCE THE AVATAR OF MADNESS (the same day): what an enemy's hit takes, `UCataclysmMadness::NoteHitTaken`.
# 31 SINCE ITS STEP 4: the fall of a full bar, `UCataclysmMadnessFear::Fall`, logged as "falling further in".
# 32 SINCE THE PICTURES OF WAR'S LOOKS, 2026-12-23: it fills the pool before a picture (CataclysmBodyShots.cpp), in a
# development build only.
WRITES_FOUND = 32

_WRITE = re.compile(r"\b(ApplyModToAttribute|SetNumericAttributeBase)\(\s*([^,]+?)\s*,", re.S)
_BODY_OPEN = re.compile(r"^(\t?)\{\r?$", re.M)


def functions(text: str) -> list[tuple[str, int, str]]:
    """(signature line, offset of the body, body) for each function body.

    A body opens with a brace at column 0, or one tab in for a function inside a namespace. A brace one tab in that
    lies inside a body opened at column 0 is a block of that function and not a function of its own.
    """
    found, spans = [], []
    for indent in ("", "\t"):
        for opening in _BODY_OPEN.finditer(text):
            if opening.group(1) != indent or any(a <= opening.start() < b for a, b in spans):
                continue
            close = re.compile(rf"^{indent}\}}\r?$", re.M).search(text, opening.end())
            if not close:
                continue
            head = text[:opening.start()].rstrip().splitlines()
            if head and head[-1].strip().startswith("namespace"):
                continue
            signature = next((line.strip() for line in reversed(head) if "(" in line), "")
            found.append((signature, opening.end(), text[opening.end():close.start()]))
            if not indent:
                spans.append((opening.start(), close.end()))
    return found


def pool_names(body: str) -> set[str]:
    names = {POOL}
    for match in re.finditer(rf"(\w+)\s*=?=\s*{re.escape(POOL)}", body):
        names.add(match.group(1))
    return names


def unnamed_writes(text: str) -> tuple[int, list[str]]:
    """How many pool writes `text` holds, and the signature of each function writing one with no guard before it."""
    count, missing = 0, []
    for signature, _, body in functions(text):
        names = pool_names(body)
        for write in _WRITE.finditer(body):
            argument = write.group(2).strip()
            if argument not in names and POOL not in argument:
                continue
            count += 1
            if GUARD not in body[:write.start()]:
                missing.append(signature)
    return count, missing


def _sources() -> list[pathlib.Path]:
    return [p for p in sorted(SOURCE.rglob("*.cpp")) if "Tests" not in p.parts and p.name not in EXEMPT_FILES]


def test_every_function_writing_the_pool_names_a_source():
    total, missing = 0, []
    for path in _sources():
        count, unnamed = unnamed_writes(path.read_text(encoding="utf-8", errors="replace"))
        total += count
        missing += [f"{path.relative_to(REPO_ROOT).as_posix()}: {signature}" for signature in unnamed]
    assert not missing, "writes the class resource with no FCataclysmFervourSource before it:\n" + "\n".join(missing)
    assert total == WRITES_FOUND, f"found {total} writes of the class resource; the check was measured at {WRITES_FOUND}"


def test_the_exempt_files_still_write_the_pool_and_are_still_creatures():
    """An exemption whose file no longer writes the pool, or has gone, is stale."""
    for name in EXEMPT_FILES:
        (path,) = [p for p in SOURCE.rglob(name)]
        assert unnamed_writes(path.read_text(encoding="utf-8"))[0] >= 1, name


def test_the_check_fails_a_write_with_no_source_and_passes_one_with():
    """THE CONTROL, on text: the same function with the guard taken out is named, with it in is not."""
    without = (
        "float FThing::Take(UAbilitySystemComponent* AbilitySystem)\n{\n"
        f"\tconst FGameplayAttribute Pool = {POOL};\n"
        "\tAbilitySystem->ApplyModToAttribute(Pool, EGameplayModOp::Additive, -1.0f);\n"
        "\treturn 1.0f;\n}\n"
    )
    with_guard = without.replace(
        "\tAbilitySystem->ApplyModToAttribute",
        '\tconst FCataclysmFervourSource FervourLogSource(AbilitySystem, TEXT("taken"));\n'
        "\tAbilitySystem->ApplyModToAttribute")
    assert unnamed_writes(without) == (1, ["float FThing::Take(UAbilitySystemComponent* AbilitySystem)"])
    assert unnamed_writes(with_guard) == (1, [])
    # A guard AFTER the write does not name it.
    after = without.replace("\treturn 1.0f;", '\tconst FCataclysmFervourSource Late(AbilitySystem, TEXT("late"));')
    assert unnamed_writes(after)[1] == ["float FThing::Take(UAbilitySystemComponent* AbilitySystem)"]


def test_a_write_to_another_pool_is_not_counted():
    text = (
        "void FThing::Heal(UAbilitySystemComponent* AbilitySystem)\n{\n"
        "\tAbilitySystem->ApplyModToAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute(), "
        "EGameplayModOp::Additive, 1.0f);\n}\n"
    )
    assert unnamed_writes(text) == (0, [])
