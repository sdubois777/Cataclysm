"""The equipped weapon is drawn in the character's hand, and taking it off clears it.

WHY THIS EXISTS. Issue #1125. No weapon was drawn anywhere in this game. A
player equipped a Greataxe, its stats and its six skills changed, and nothing on
screen changed at all. A search of the whole codebase for mesh attachment found
two socket uses in total: the camera boom on the player, and
`ACataclysmBruteCharacter` holding a rock.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the
automation tests in `game/Source/Cataclysm/Tests/CataclysmWeaponMeshTests.cpp`
never run on a pull request. Reading the source and the data as text does.

THE HALF THAT BREAKS SILENTLY IS CLEARING, NOT DRAWING. A version of
`RefreshWeaponMeshes` that only ever assigned a mesh would look completely
correct: equipping a sword would put a sword in the hand. Taking it off would
leave the sword there, so the character would go on holding a weapon it does not
have while every number said otherwise. That is issue #840 one step along, and
it is what the check below is for.

THE SECOND THING IS THAT THE TWO TABLES SHARE ROW NAMES.
`game/Data/WeaponMeshes.csv` is looked up by `FCataclysmItem::Base`, which is a
row name in `game/Data/ItemBases.csv`. Both are built by the same `row_name` call
in `tools/generate_datatables.py`, and if they ever drift the lookup silently
finds nothing and the hand stays empty.

WHAT IS NOT CHECKED HERE. Whether the weapon looks right, whether it sits in the
hand at a sensible angle, or whether the scale figures read well. The automation
command in `tools/unreal_build.py` passes `-nullrhi`, so nothing reaches a screen
under test. Somebody has to look.
"""

from __future__ import annotations

import csv
import pathlib
import re
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import item_pictures  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = REPO_ROOT / "game" / "Data"
ITEM_BASES = DATA / "ItemBases.csv"
WEAPON_MESHES = DATA / "WeaponMeshes.csv"
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
PLAYER_CPP = SOURCE / "Character" / "CataclysmPlayerCharacter.cpp"
LOOKUP_CPP = SOURCE / "Items" / "CataclysmWeaponMeshes.cpp"
CONTENT = REPO_ROOT / "game" / "Content"
ASSET_RECORD = REPO_ROOT / "game" / "docs" / "weapon-source-assets.md"

def own_models() -> set[str]:
    """The bases with a model made after their own row's name, 2026-12-31. `tools/tests/test_item_pictures.py` holds what each must be."""
    bases = item_pictures.rows()
    return {row["Name"] for row in rows(WEAPON_MESHES) if row["Mesh"] == "/".join(item_pictures.model_for(row["Name"], bases))}


def read(path: pathlib.Path) -> str:
    if not path.is_file():
        pytest.fail(
            f"{path.relative_to(REPO_ROOT).as_posix()} does not exist. Drawing "
            f"the equipped weapon is issue #1125; if a file was renamed, rename "
            f"it here too.")
    return path.read_text(encoding="utf-8")


def rows(path: pathlib.Path) -> list[dict]:
    if not path.is_file():
        pytest.fail(
            f"{path.relative_to(REPO_ROOT).as_posix()} does not exist. It is "
            f"produced by tools/generate_datatables.py from the workbook; run "
            f"that first.")
    with path.open(encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def present_base_of() -> dict[str, str]:
    """Every weapon base's row name -> the row name of its weapon type's present base.

    THE PRESENT BASE IS THE ONE THE TYPE HAD BEFORE 2026-12-30, when each of the 14 weapon types went from one base to
    five: `Weapon_Sword` for a Falchion. Its row name is the smallest of its type, because a later base's row name is
    the present one's with the base's own name after it (`Weapon_Sword_Falchion`). A later base is held with the model
    of that present base until it has one of its own, so what this file holds a model to, it holds for the type."""
    by_type: dict[str, list[str]] = {}
    for row in rows(ITEM_BASES):
        if row["Slot"] == "Weapon":
            by_type.setdefault(row["WeaponType"], []).append(row["Name"])
    return {name: min(names) for names in by_type.values() for name in names}


def function_body(text: str, signature: str) -> str:
    """A function's code, with its comments stripped out.

    THE COMMENTS HAVE TO GO OR THE CHECKS BELOW READ THEM, which is the same
    reason `tools/tests/test_the_player_has_a_body.py` and
    `tools/tests/test_a_dying_enemy_plays_its_death_animation.py` both have this
    function. Every rule in this project is written down beside the code that
    implements it, in a comment naming the very thing being searched for.
    """
    start = text.find(signature)
    assert start != -1, f"the source has no {signature!r}"
    end = text.find("\n}\n", start)
    assert end != -1, f"{signature!r} is not closed"

    body = text[start:end]
    body = re.sub(r"/\*.*?\*/", " ", body, flags=re.DOTALL)
    body = re.sub(r"//[^\n]*", " ", body)
    return body


# --------------------------------------------------------------------------
# The two tables agree
# --------------------------------------------------------------------------


def test_every_weapon_base_has_a_mesh_row_and_nothing_else_does():
    """The lookup is by row name, so the two tables have to hold the same set.

    A BASE WITH NO ROW DRAWS NOTHING AND SAYS NOTHING, which is the exact
    failure issue #1125 asked to be made impossible: "Drawing nothing is a
    reasonable answer; drawing nothing silently is not."
    """
    bases = {r["Name"] for r in rows(ITEM_BASES) if r["Slot"] == "Weapon"}
    meshes = {r["Name"] for r in rows(WEAPON_MESHES)}

    assert bases, "ItemBases.csv holds no weapon bases at all."

    missing = sorted(bases - meshes)
    assert not missing, (
        "these weapon bases have no row in WeaponMeshes.csv, so a character "
        f"holding one would show nothing and no warning: {missing}. Add a row "
        "to the Weapon Meshes sheet of docs/All_Things_Cataclysm.xlsx, writing "
        "'None' in the Mesh column for a weapon meant to be invisible.")

    extra = sorted(meshes - bases)
    assert not extra, (
        "these rows in WeaponMeshes.csv name no weapon base in ItemBases.csv, "
        f"so nothing will ever look them up: {extra}. Both row names are built "
        "by the same row_name('Weapon', name) in tools/generate_datatables.py.")


def test_every_mesh_path_is_content_and_every_scale_is_positive():
    """A path outside /Game/ cannot load, and a scale of zero cannot be seen."""
    for row in rows(WEAPON_MESHES):
        mesh = row["Mesh"]
        if mesh:
            assert mesh.startswith("/Game/"), (
                f"{row['Name']} names the mesh {mesh!r}, which is not under "
                "/Game/ and so is not in the project's content at all.")

        scale = float(row["Scale"])
        assert scale > 0.0, (
            f"{row['Name']} has a scale of {scale}. A scale of zero or less is "
            "a weapon nobody can see, which is what an empty Mesh is for.")


def test_every_base_is_drawn_with_a_model_of_its_own():
    """The owner: "2d/3d models for the rest of the gear". Until 2026-12-31 a type had one mesh, most of them a bought pack's, and the Fist had none.

    What each model must be is held by `tools/tests/test_item_pictures.py`."""
    drawn = {row["Name"]: row["Mesh"] for row in rows(WEAPON_MESHES)}
    assert len(drawn) == 70 == len(set(drawn.values()))
    assert set(drawn) == own_models()
    # LOADED BY PATH AT RUN TIME, so the packaged game has them only if their folder is named here.
    config = read(REPO_ROOT / "game" / "Config" / "DefaultGame.ini")
    assert '+DirectoriesToAlwaysCook=(Path="/Game/Models")' in config


def test_nothing_the_game_reads_names_the_bought_weapons():
    """No checkout but the owner's holds them, so a path into them would be a weapon nobody sees anywhere else."""
    pack = "/Game/" + "Medieval_Weapons"
    named = [file.relative_to(REPO_ROOT).as_posix() for folder in (SOURCE, DATA, REPO_ROOT / "game" / "Config") for file in folder.rglob("*")
             if file.suffix in (".cpp", ".h", ".csv", ".ini", ".json") and pack in file.read_text(encoding="utf-8", errors="ignore")]
    assert not named


# --------------------------------------------------------------------------
# The character draws it, and stops drawing it
# --------------------------------------------------------------------------


def test_an_equipment_change_redraws_what_is_in_the_hands():
    """The swap hangs on the moment that already exists for equipment changes."""
    text = read(PLAYER_CPP)

    changed = function_body(
        text, "void ACataclysmPlayerCharacter::OnEquipmentChanged")
    assert "RefreshWeaponMeshes" in changed, (
        "OnEquipmentChanged does not call RefreshWeaponMeshes, so equipping a "
        "weapon changes the character's stats and its six skills and leaves its "
        "hands exactly as they were. That is what issue #1125 set out to fix.")


def test_a_hand_holding_nothing_is_cleared():
    """The half that would break silently.

    A `RefreshWeaponMeshes` that only assigned would pass every other check in
    this file. Equipping would work; unequipping would leave the last weapon in
    the character's hand for ever.
    """
    body = function_body(
        read(PLAYER_CPP), "void ACataclysmPlayerCharacter::RefreshWeaponMeshes")

    assert "SetStaticMesh(nullptr)" in body, (
        "RefreshWeaponMeshes never clears a hand. Taking a weapon off has to "
        "remove its mesh, or the character goes on holding a weapon it no "
        "longer has while every number says otherwise.")


def test_the_hand_sockets_are_the_ones_the_skeleton_ships():
    """Named once, in C++, and checked here because a typo is silent.

    `USceneComponent::SetupAttachment` accepts any socket name. A misspelled one
    does not fail: the component attaches to the mesh's origin instead, so the
    weapon appears at the character's feet rather than in its hand.
    """
    text = read(LOOKUP_CPP)

    for socket in ("HandGrip_R", "HandGrip_L"):
        assert socket in text, (
            f"CataclysmWeaponMeshes.cpp no longer names the {socket} socket. "
            f"SK_Mannequin ships HandGrip_R on the hand_r bone and HandGrip_L "
            f"on hand_l; those are the two the weapon components attach to.")


def test_the_asset_record_exists_and_names_the_pack():
    """The durable record, in the same shape as the other source-asset files."""
    text = read(ASSET_RECORD)

    for expected in ("Medieval_Weapons", "HandGrip_R", "Scale"):
        assert expected in text, (
            f"{ASSET_RECORD.relative_to(REPO_ROOT).as_posix()} does not "
            f"mention {expected}. It is the only record of which mesh each "
            f"weapon base draws and what was measured to choose it.")


# ---------------------------------------------------------------------------
# The grip, 2026-11-27
# ---------------------------------------------------------------------------

#: A shield is made upright and its row lays it on the arm, chosen from PICTURES of the character holding one: its outer face away from the arm, its lower
#: end 65 degrees from the forearm (2026-12-31; issue #1131). The Buckler is held by a bar behind its middle and not by a strap at the forearm.
LAID = (42.7, -22.2, -109.9)
STRAP, BAR = (-8.0, 4.0, -8.0), (0.0, 4.0, 0.0)
GRIP_FIELDS = ("GripX", "GripY", "GripZ", "GripPitch", "GripYaw", "GripRoll")


def test_only_a_shield_is_held_by_another_point_than_its_origin():
    """The owner, 2026-11-27: "he's holding the greatsword by the tip.. instead of the handle". Every other model has its grip at its origin."""
    shields = 0
    for row in rows(WEAPON_MESHES):
        held = tuple(float(row[field]) for field in GRIP_FIELDS)
        if row["Name"].startswith("Weapon_Shield"):
            shields += 1
            assert held == (*(BAR if row["Name"] == "Weapon_Shield_Buckler" else STRAP), *LAID), row["Name"]
        else:
            assert held == (0.0,) * 6, row["Name"]
        assert float(row["Scale"]) == 1.0, row["Name"]
    assert shields == 5


def test_the_hand_is_placed_by_the_grip():
    """`DrawWeaponsInHands` sets the hand's whole relative transform from `GripFor`.

    A version that went on setting only the scale would compile, draw every
    weapon, and hold the Greatsword by its tip; a comment naming `GripFor` would
    satisfy a plain search, which is why `function_body` strips comments."""
    body = function_body(read(PLAYER_CPP), "void ACataclysmPlayerCharacter::DrawWeaponsInHands")
    # SINCE 2026-12-30 THROUGH `HeldAtItsOwnSize`: a figure made taller by its look would make the weapon larger and hold it
    # farther from the hand. On a body nobody dressed it gives the grip back unchanged, and a hand without a body takes the grip.
    assert re.search(r"const FTransform Grip = UCataclysmWeaponMeshes::GripFor\(Table, Worn->Base, Scale,\s+Hand\.Value == LeftHand\);", body)
    assert ("SetRelativeTransform(Holder ? CataclysmPlayerFigure::HeldAtItsOwnSize(*Holder, Grip) : Grip)" in body)
    assert "SetRelativeScale3D" not in body, (
        "DrawWeaponsInHands sets the scale apart from the grip; GripFor's transform carries the scale")


def test_grip_for_reads_all_six_fields():
    body = function_body(read(LOOKUP_CPP), "FTransform UCataclysmWeaponMeshes::GripFor")
    for field in GRIP_FIELDS:
        assert f"Row->{field}" in body, f"GripFor does not read {field}"
