"""A creature whose body is not on this machine is searched for once in a process, and said to be missing once.

WHY THIS EXISTS. The art packs are not in git, so in every worktree each creature keeps its placeholder cylinder. Until
2026-12-21 each one searched the disk for its body again and logged again that it was missing. A whole Unreal run in a
worktree that day wrote 1,029,332 warnings, 671,976 of them that line, and the engine's test controller keeps every
warning until the run ends. `CataclysmArtLookup` (`game/Source/Cataclysm/Character/CataclysmArtLookup.h`) remembers a path
whose file is not there.

WHAT THIS HOLDS. A creature dresses itself in a `ResolveBody` of its own, usually copied from another creature's, so a new
one could bring the cost back with every test still passing. For each `ResolveBody` under `Character/`:

  1. the body is loaded with `CataclysmArtLookup::TryLoad`;
  2. a warning that it is missing is written under `CataclysmArtLookup::FirstTimeMissing`, asked about the same path.

A creature that wears one of several bodies, as the Imp does, puts the path together in a text of its own and loads `*Path`.
Asked about that path it would warn once for each body, so it asks about the folder they lie in and warns once for all.

A `ResolveBody` that dresses as its parent class does, or in the Mannequin's body, which is in git, loads none of its own.

WHAT IT DOES NOT HOLD: what the lookup does. `Cataclysm.MissingArt.` in the Unreal suite checks that.
"""
from __future__ import annotations

import pathlib
import re

CHARACTERS = pathlib.Path(__file__).resolve().parents[2] / "game" / "Source" / "Cataclysm" / "Character"

DEFINITION = re.compile(r"\bbool (ACataclysm\w+)::ResolveBody\(")
#: The path is a name of the class or, for a body of the Void, a field of its row in a table: `Wears.MeshPath`.
#: One of several bodies has its path in a text put together there: `*Path`.
LOOKUP = re.compile(r"Cast<USkeletalMesh>\( ?CataclysmArtLookup::TryLoad\((\*?[\w:.]+)\)\)")
DIRECT = re.compile(r"Cast<USkeletalMesh>\( ?FSoftObjectPath\((\*?[\w:.]+)\)\.TryLoad\(\)\)")
#: The name the loaded body has in the function: `Body` in most, `Worn` in the Imp's.
LOADED = re.compile(r"USkeletalMesh\* ?(?:const )?(\w+) = Cast<USkeletalMesh>\(")

#: The creatures with a `ResolveBody` that loads a body, on 2026-12-21. Fewer means the search below stopped finding them.
CREATURES_FOUND = 13

OLD_SHAPE = """
bool ACataclysmNewCharacter::ResolveBody(bool bIncludeAnimation)
{
	USkeletalMesh* Body = Cast<USkeletalMesh>(FSoftObjectPath(BodyMeshPath).TryLoad());
	if (!Body)
	{
		// UE_CLOG(CataclysmArtLookup::FirstTimeMissing(BodyMeshPath), a comment does not count
		UE_LOG(LogCataclysm, Warning, TEXT("New art not found at %s."), BodyMeshPath);
		return false;
	}
	return true;
}
"""


def code(text: str) -> str:
    """The text with its comments removed and every run of spaces and line breaks made one space."""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"\s+", " ", re.sub(r"//[^\n]*", " ", text))


def block(text: str, start: int) -> str:
    """From the first brace at or after `start` to the one that closes it."""
    opening, depth = text.index("{", start), 0
    for index in range(opening, len(text)):
        depth += {"{": 1, "}": -1}.get(text[index], 0)
        if depth == 0:
            return text[opening:index + 1]
    raise AssertionError("a brace is never closed")


def dressings(text: str) -> dict[str, str]:
    """Each class in `text` with a `ResolveBody` that loads a body of its own, and that function's code."""
    flat = code(text)
    found = {match.group(1): block(flat, match.end()) for match in DEFINITION.finditer(flat)}
    return {name: body for name, body in found.items()
            if "Super::ResolveBody(" not in body and "WearTheMannequinsBody(" not in body}


def faults(name: str, body: str) -> list[str]:
    """What is wrong with one creature's `ResolveBody`, in words."""
    loaded = LOADED.search(body)
    called = loaded.group(1) if loaded else "Body"
    missing = body.find(f"if (!{called})")
    if missing == -1:
        return [f"{name} has no `if (!{called})` for a machine without its art"]
    # WHAT IS LOADED BEFORE THAT CHECK IS THE BODY. Everything after it is reached only on a machine that has the body.
    loading, said = body[:missing], block(body, missing)
    wrong = [f"{name} searches for {path} again for every creature created: load it with CataclysmArtLookup::TryLoad"
             for path in DIRECT.findall(loading)]
    paths = LOOKUP.findall(loading)
    if len(paths) != 1 and not wrong:
        wrong.append(f"{name} does not load one body with CataclysmArtLookup::TryLoad: {paths}")
    if "UE_LOG(LogCataclysm, Warning" in said:
        wrong.append(f"{name} warns again for every creature created that its art is missing: write the warning with "
                     "UE_CLOG under CataclysmArtLookup::FirstTimeMissing")
    for asked in re.findall(r"UE_CLOG\(([^,]+),", said):
        if len(paths) == 1 and paths[0].startswith("*"):
            if not re.fullmatch(r"CataclysmArtLookup::FirstTimeMissing\(\w+::Folder\)", asked):
                wrong.append(f"{name} wears one of several bodies and asks {asked} before it warns: ask about their Folder, "
                             "or it warns once for each of them")
        elif [asked] != [f"CataclysmArtLookup::FirstTimeMissing({path})" for path in paths]:
            wrong.append(f"{name} loads {paths} and asks {asked} before it warns")
    return wrong


def test_the_check_sees_a_creature_that_searches_and_warns_every_time() -> None:
    """THE CONTROL: both faults are reported on the shape every creature had before."""
    found = [fault for name, body in dressings(OLD_SHAPE).items() for fault in faults(name, body)]
    assert len(found) == 2, found
    assert "searches for BodyMeshPath again" in found[0] and "warns again" in found[1], found


def test_a_body_named_in_a_table_is_held_to_the_same_rule() -> None:
    """THE CONTROL for a path that is a field of a table's row, as the Watcher's is."""
    direct = OLD_SHAPE.replace("BodyMeshPath", "Wears.MeshPath")
    found = [fault for name, body in dressings(direct).items() for fault in faults(name, body)]
    assert len(found) == 2 and "searches for Wears.MeshPath again" in found[0], found
    asks_another = direct.replace("FSoftObjectPath(Wears.MeshPath).TryLoad()", "CataclysmArtLookup::TryLoad(Wears.MeshPath)")
    asks_another = asks_another.replace("UE_LOG(LogCataclysm, Warning,",
                                        "UE_CLOG(CataclysmArtLookup::FirstTimeMissing(Wears.OtherPath), LogCataclysm, Warning,")
    found = [fault for name, body in dressings(asks_another).items() for fault in faults(name, body)]
    assert len(found) == 1 and "FirstTimeMissing(Wears.OtherPath)" in found[0], found


ONE_OF_SEVERAL = """
bool ACataclysmPackCharacter::ResolveBody(bool bIncludeAnimation)
{
	const FString Path = FCataclysmPackBodies::MeshPath(WhichBody);
	USkeletalMesh* const Worn = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(*Path));
	if (!Worn)
	{
		UE_CLOG(CataclysmArtLookup::FirstTimeMissing(FCataclysmPackBodies::Folder), LogCataclysm, Warning, TEXT("None at %s."), *Path);
		return false;
	}
	return true;
}
"""


def test_a_creature_that_wears_one_of_several_bodies_is_held_to_the_same_rule() -> None:
    """THE CONTROL for the Imp's shape: as it is nothing is reported, and each of its four faults is."""
    def found(text: str) -> list[str]:
        return [fault for name, body in dressings(text).items() for fault in faults(name, body)]

    assert found(ONE_OF_SEVERAL) == []
    for old, new, says in (
            ("CataclysmArtLookup::TryLoad(*Path)", "FSoftObjectPath(*Path).TryLoad()", "searches for *Path again"),
            ("FirstTimeMissing(FCataclysmPackBodies::Folder)", "FirstTimeMissing(*Path)", "once for each of them"),
            ("UE_CLOG(CataclysmArtLookup::FirstTimeMissing(FCataclysmPackBodies::Folder), ", "UE_LOG(", "warns again"),
            ("if (!Worn)", "if (!WornBefore)", "has no `if (!Worn)`")):
        broken = ONE_OF_SEVERAL.replace(old, new)
        assert broken != ONE_OF_SEVERAL, old
        assert says in "".join(found(broken)[:1]), (says, found(broken))


def test_every_creature_searches_for_its_body_once_and_says_once_that_it_is_missing() -> None:
    found = {}
    for path in sorted(CHARACTERS.glob("*.cpp")):
        found.update(dressings(path.read_text(encoding="utf-8-sig")))
    assert len(found) >= CREATURES_FOUND, f"only {len(found)} creatures with a body of their own: {sorted(found)}"
    wrong = [fault for name, body in found.items() for fault in faults(name, body)]
    assert not wrong, "\n".join(wrong)


def test_the_body_put_on_before_components_register_is_searched_for_once_too() -> None:
    text = code((CHARACTERS / "CataclysmCharacterBase.cpp").read_text(encoding="utf-8-sig"))
    start = text.index("void ACataclysmCharacterBase::WearBodyBeforeComponentsRegister(")
    body = block(text, start)
    assert LOOKUP.findall(body) == ["BodyMeshPath"] and not DIRECT.findall(body), (
        "WearBodyBeforeComponentsRegister searches the disk again for every creature created")
