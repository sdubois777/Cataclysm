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
import math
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

#: Bases that are meant to draw nothing, and why each one does.
#:
#: THE FIST IS A DESIGN DECISION: unarmed should show no weapon.
DRAWS_NOTHING = {
    "Weapon_Fist": "unarmed draws nothing, by design",
}

#: The two weapons drawn with our own models, issue #3180. They are no part of the weapons pack.
OUR_OWN = {
    "Weapon_Wand": "/Game/Models/Weapons/SM_Weapon_Wand",
    "Weapon_Whip": "/Game/Models/Weapons/SM_Weapon_Whip",
}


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


#: The two-handed bases that still draw a one-handed mesh of the pack scaled up; the Greatsword has models of its own since 2026-12-31. 1.75 was set on
#: issue #1130 on 2026-09-14 under the owner's delegation, for all four. The
#: Two-Handed Crossbow's 1.40 was chosen from pictures on 2026-12-24.
SCALED_TWO_HANDED = {"Greataxe": 1.75, "Warhammer": 1.75, "Two-Handed Crossbow": 1.4}
#: Already two-handed meshes in the pack, drawn as they are.
NATIVE_TWO_HANDED = ("Spear", "Staff")


def test_the_four_scaled_two_handed_bases_have_their_ruled_scales():
    """Issue #1130: the owner reported the two-handed weapons too small at 1.45
    and 1.25, and the ruling of 2026-09-14 drew all four at 1.75; the crossbow, 156 cm
    wide then, is at 1.40 since 2026-12-24. The Spear and the Staff are two-handed
    meshes already and stay at 1.

    Read from game/Data/WeaponMeshes.csv, which the Weapon Meshes sheet of
    docs/All_Things_Cataclysm.xlsx generates, so a workbook edit that moves one
    of them fails here rather than only on screen.
    """
    scales = {row["BaseName"]: float(row["Scale"]) for row in rows(WEAPON_MESHES)}

    for name, ruled in SCALED_TWO_HANDED.items():
        assert name in scales, f"{name} has no row in WeaponMeshes.csv"
        assert scales[name] == pytest.approx(ruled), (
            f"{name} is drawn at {scales[name]}, not at its ruled {ruled}: docs/DECISIONS.md, "
            "2026-11-21 (issue #1130) and 2026-12-24 (the Two-Handed Crossbow).")
    for name in NATIVE_TWO_HANDED:
        assert name in scales, f"{name} has no row in WeaponMeshes.csv"
        assert scales[name] == pytest.approx(1.0), (
            f"{name} is drawn at {scales[name]}. It is a two-handed mesh in the "
            "pack already, and issue #1130's ruling left it at 1.")


def test_only_the_fist_draws_nothing():
    """Drawing nothing is deliberate for the Fist and a mistake anywhere else.

    THE WAND AND THE WHIP DREW NOTHING TOO until 2026-12-23. The owner, 2026-12-05: "second weapon is a wand, but there
    isn't a wand in my second hand." Issue #3180.
    """
    present = present_base_of()
    empty = {r["Name"] for r in rows(WEAPON_MESHES) if not r["Mesh"]}

    # EVERY BASE OF THE FIST'S TYPE, AND NO OTHER: the Cestus, the Claws, the Knuckles and the Blood Wraps of 2026-12-30
    # are fists, and are drawn as the Fist is.
    assert empty == {name for name, first in present.items() if first in DRAWS_NOTHING}
    empty = {present[name] for name in empty}
    assert empty == set(DRAWS_NOTHING), (
        f"the bases drawing nothing are {sorted(empty)}, expected "
        f"{sorted(DRAWS_NOTHING)}.\n"
        + "\n".join(f"  {name}: {why}" for name, why in DRAWS_NOTHING.items())
        + "\nIf a base gained a mesh, take it out of DRAWS_NOTHING here. If one "
          "lost its mesh, say why in this table rather than only in the data.")


def test_the_wand_and_the_whip_are_drawn_with_our_own_models():
    drawn = {r["Name"]: r["Mesh"] for r in rows(WEAPON_MESHES)}
    assert {name: drawn[name] for name in OUR_OWN} == OUR_OWN
    # LOADED BY PATH AT RUN TIME, so the packaged game has them only if their folder is named here.
    config = read(REPO_ROOT / "game" / "Config" / "DefaultGame.ini")
    assert '+DirectoriesToAlwaysCook=(Path="/Game/Models")' in config


def test_the_meshes_named_exist_when_the_weapons_pack_is_installed():
    """The paths are real, checked against disk rather than trusted.

    SKIPPED RATHER THAN FAILED WITHOUT THE PACK. The weapons pack is
    third-party content and `.gitignore` excludes it, exactly as it excludes the
    Paragon packs, so a fresh checkout and continuous integration have none of
    it. A skip here means this check did not run, not that it passed.
    """
    named = [r for r in rows(WEAPON_MESHES) if r["Mesh"] and not r["Mesh"].startswith("/Game/Models/")]
    assert named, "no row names a mesh at all, so this check has nothing to do."

    present = [r for r in named
               if (CONTENT / (r["Mesh"][len("/Game/"):] + ".uasset")).is_file()]
    if not present:
        pytest.skip(
            "the weapons pack is not on this machine, so no mesh path could be "
            "checked against disk. Every path's SHAPE is checked by "
            "test_every_mesh_path_is_content_and_every_scale_is_positive; that "
            "the assets exist is not.")

    missing = []
    for row in named:
        on_disk = CONTENT / (row["Mesh"][len("/Game/"):] + ".uasset")
        if not on_disk.is_file():
            missing.append(f"  {row['Name']} -> {row['Mesh']}")

    assert not missing, (
        "the weapons pack is installed but these meshes are not in it:\n"
        + "\n".join(missing)
        + "\n\nThese load by path at run time and a missing one is only a "
          "warning in the log, so nothing else would notice.")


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

#: The rows held somewhere other than their origin, and how: (Grip Z, Grip Roll).
#: Measured from each mesh's own vertices on 2026-11-27; game/docs/weapon-source-assets.md.
GRIPS = {
    "Weapon_Warhammer": (-19.0, 0.0),
}

#: The rows chosen from PICTURES of the character holding them, 2026-12-23, issue #1131: all six fields, in the order of
#: `GRIP_FIELDS`. The owner: "my character holds the 1h crossbow by the neck instead of correctly by the handle."
LAID = {
    "Weapon_Crossbow": (18.0, 0.0, 0.0, -90.0, -90.0, 0.0),
    "Weapon_Two_Handed_Crossbow": (18.0, 0.0, 0.0, -90.0, -90.0, 0.0),
    "Weapon_Shield": (-8.0, -4.0, -8.0, -45.8, -163.4, 82.3),
    "Weapon_Spear": (0.0, 0.0, 90.0, 0.0, 0.0, 0.0),
}

GRIP_FIELDS = ("GripX", "GripY", "GripZ", "GripPitch", "GripYaw", "GripRoll")


def test_each_corrected_row_holds_its_measured_grip_and_every_other_its_origin():
    """The owner, 2026-11-27: "he's holding the greatsword by the tip.. instead of the handle".

    THE CONTROL is every other row: all six grip fields nought, held at the origin
    as before, because those meshes were measured the right way round.

    THE 14 PRESENT BASES ONLY. A later base of a type holds its type's row whole, which
    `test_a_later_base_of_a_type_is_held_exactly_as_its_types_present_base` checks."""
    present = present_base_of()
    seen = {}
    for row in rows(WEAPON_MESHES):
        if present[row["Name"]] != row["Name"]:
            continue
        values = {field: float(row[field]) for field in GRIP_FIELDS}
        seen[row["Name"]] = values
        if row["Name"] in GRIPS:
            grip_z, roll = GRIPS[row["Name"]]
            assert values == {"GripX": 0.0, "GripY": 0.0, "GripZ": grip_z, "GripPitch": 0.0, "GripYaw": 0.0,
                              "GripRoll": roll}, (row["Name"], values)
        elif row["Name"] in LAID:
            assert tuple(values[field] for field in GRIP_FIELDS) == LAID[row["Name"]], (row["Name"], values)
        else:
            assert all(value == 0.0 for value in values.values()), (row["Name"], values)
    assert set(GRIPS) | set(LAID) <= set(seen)
    assert len(seen) == 14


def test_a_later_base_of_a_type_is_held_exactly_as_its_types_present_base():
    """The owner's order of 2026-12-30: "A new weapon base is held with the model of its type's present base", and
    "No base may end up without a model in the hand".

    `tools/generate_datatables.py` writes a row for every weapon base the Weapon Meshes sheet does not name, copied
    from its type's present base: the mesh, the scale and all six grip fields. So a Cleaver is the Axe's model, and a Maul the
    Warhammer's at 1.75. A BASE WITH A MODEL OF ITS OWN is held as that was made, and is left out here. THE CONTROL is that a Cleaver and a Maul are not
    drawn alike, so the copy is of the base's own type and not of one row."""
    present = present_base_of()
    by_name = {row["Name"]: row for row in rows(WEAPON_MESHES)}
    own = ("Name", "BaseName")
    later, ours = 0, own_models()
    for name, first in present.items():
        if name == first:
            continue
        later += 1
        if name in ours:
            continue
        assert {k: v for k, v in by_name[name].items() if k not in own} == {
            k: v for k, v in by_name[first].items() if k not in own}, (name, first)
        assert by_name[name]["BaseName"] != by_name[first]["BaseName"]
    assert later == len(present) - 14 == 56
    assert by_name["Weapon_Axe_Cleaver"]["Mesh"] != by_name["Weapon_Warhammer_Maul"]["Mesh"]
    assert by_name["Weapon_Warhammer_Maul"]["Scale"] == "1.75"
    assert by_name["Weapon_Warhammer_Maul"]["GripZ"] == "-19.0"


def test_a_crossbow_points_where_a_blade_points_with_its_bow_level():
    """Its bow is at the mesh's -X and its trigger under +Z's far side, seen in the pictures. A blade points along the hand's +Z,
    so -X goes there; and the mesh's top goes to the hand's -Y, which is up while the character stands."""
    for name in ("Weapon_Crossbow", "Weapon_Two_Handed_Crossbow"):
        row = next(r for r in rows(WEAPON_MESHES) if r["Name"] == name)
        pitch, yaw, roll = (math.radians(float(row[f])) for f in ("GripPitch", "GripYaw", "GripRoll"))
        # The first and the third row of the engine's `FRotationMatrix`: where the mesh's X and Z go.
        x = (math.cos(pitch) * math.cos(yaw), math.cos(pitch) * math.sin(yaw), math.sin(pitch))
        z = (-(math.cos(roll) * math.sin(pitch) * math.cos(yaw) + math.sin(roll) * math.sin(yaw)),
             math.cos(yaw) * math.sin(roll) - math.cos(roll) * math.sin(pitch) * math.sin(yaw), math.cos(roll) * math.cos(pitch))
        assert [-value for value in x] == pytest.approx([0, 0, 1], abs=1e-6), name
        assert z == pytest.approx((0, -1, 0), abs=1e-6), name


def test_the_one_handed_crossbow_is_smaller_than_its_mesh():
    """The owner: "The crossbow should probably also be smaller." 0.6 of the mesh's 89 cm is 53."""
    scales = {row["Name"]: float(row["Scale"]) for row in rows(WEAPON_MESHES)}
    assert scales["Weapon_Crossbow"] == 0.6


def test_the_spear_alone_is_drawn_thicker_and_its_grip_lies_on_its_length():
    """The pack's spear was a hair from the game's camera (2026-12-30). Thickness widens a mesh across its Z, so a grip on that axis is not moved."""
    table = {row["Name"]: row for row in rows(WEAPON_MESHES)}
    # EVERY BASE THAT IS DRAWN AS THE SPEAR, the Partisan, the Harpoon, the Pike and the Glaive too, and nothing else.
    spears = {name for name, row in table.items() if row["Mesh"] == table["Weapon_Spear"]["Mesh"]}
    assert len(spears) == 5 and {name for name, row in table.items() if float(row["Thickness"]) != 1.0} == spears
    for name in spears:
        assert float(table[name]["Thickness"]) == 1.8 and float(table[name]["GripX"]) == 0.0 and float(table[name]["GripY"]) == 0.0, name
    source = (REPO_ROOT / "game/Source/Cataclysm/Items/CataclysmWeaponMeshes.cpp").read_text(encoding="utf-8")
    assert "return FVector(Across, Across, Long);" in source and "Scale, Row->Thickness);" in source
    # WHEREVER IT IS SEEN: thrown (spinning or not), stuck in a body and standing in the floor take the same three sizes, and none a single one.
    assert source.count("DrawnFor(Row, Scale)") == 3 and "FVector(Drawn)" not in source


def test_the_workbook_holds_the_grips_the_script_writes():
    import sys
    sys.path.insert(0, str(REPO_ROOT / "tools"))
    import apply_weapon_grips_2026_11_27 as script
    import openpyxl

    # OF ITS OWN FOUR ROWS those whose mesh is still the pack's. The rows of `LAID` were nought when it ran, and it refuses a sheet in which they are not.
    book = openpyxl.load_workbook(REPO_ROOT / "docs" / "All_Things_Cataclysm.xlsx", read_only=True, data_only=True)
    sheet = list(book["Weapon Meshes"].iter_rows(values_only=True))
    book.close()
    first = sheet[0].index("Grip X")
    held = {row[0]: tuple(row[first:first + 6]) for row in sheet[1:]}
    still = {name.removeprefix("Weapon_") for name in GRIPS}
    assert still <= set(script.GRIPS)
    assert {name: held[name] for name in still} == {name: tuple(script.GRIPS[name]) for name in still}


def test_the_hand_is_placed_by_the_grip():
    """`DrawWeaponsInHands` sets the hand's whole relative transform from `GripFor`.

    A version that went on setting only the scale would compile, draw every
    weapon, and hold the Greatsword by its tip; a comment naming `GripFor` would
    satisfy a plain search, which is why `function_body` strips comments."""
    body = function_body(read(PLAYER_CPP), "void ACataclysmPlayerCharacter::DrawWeaponsInHands")
    # SINCE 2026-12-30 THROUGH `HeldAtItsOwnSize`: a figure made taller by its look would make the weapon larger and hold it
    # farther from the hand. On a body nobody dressed it gives the grip back unchanged, and a hand without a body takes the grip.
    assert "const FTransform Grip = UCataclysmWeaponMeshes::GripFor(Table, Worn->Base, Scale);" in body
    assert ("SetRelativeTransform(Holder ? CataclysmPlayerFigure::HeldAtItsOwnSize(*Holder, Grip) : Grip)" in body)
    assert "SetRelativeScale3D" not in body, (
        "DrawWeaponsInHands sets the scale apart from the grip; GripFor's transform carries the scale")


def test_grip_for_reads_all_six_fields():
    body = function_body(read(LOOKUP_CPP), "FTransform UCataclysmWeaponMeshes::GripFor")
    for field in GRIP_FIELDS:
        assert f"Row->{field}" in body, f"GripFor does not read {field}"
