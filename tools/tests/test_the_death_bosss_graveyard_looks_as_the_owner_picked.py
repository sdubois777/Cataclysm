"""The Death boss's graveyard is drawn with the art the project owner picked on 2026-12-11.

WHY THIS EXISTS. The choice window of 2026-12-11 captured candidates from the art packs; the owner picked, verbatim: "I
actually think we should use all of the headstones and just fix the shader 6 issue. That way there's a mix. The rest of
your recs are good". So: all six HauntedVillage tombs, chosen by a headstone's place; Sevarog's `P_Ult_GreenFlames` on
each tomb's top at its made size; a green face light, (0.24, 1.0, 0.43), 40 cd, 2.5 m, on only while the headstone is
active; HallowedDepths' `SM_Door_Open_Crypt_Var_01` on the mausoleum; MysticDungeon's `SM_Stairs_Short_A_300` before it,
with no collision; `NS_MagicalGlowRays` in the doorway; `P_SoulStageEmbers` on the soul ember; Sevarog's
`SM_AssetPlatform` as the bier, 4 m across; and no `P_GhostHand` on Grave Grasp. Each path below is pinned to that pick,
and each one's folder must be cooked, or the package draws the fallback.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++. The automation tests
`Cataclysm.DeathBossVisuals.*` check the look in a world where the packs are.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
HEADSTONE_H = SOURCE / "Character" / "CataclysmHeadstoneCharacter.h"
HEADSTONE_CPP = SOURCE / "Character" / "CataclysmHeadstoneCharacter.cpp"
FLOOR_H = SOURCE / "Dungeon" / "CataclysmDungeonFloor.h"
FLOOR_CPP = SOURCE / "Dungeon" / "CataclysmDungeonFloor.cpp"
EMBER_CPP = SOURCE / "Dungeon" / "CataclysmSoulEmber.cpp"
HAND_CPP = SOURCE / "Dungeon" / "CataclysmGraveGraspHand.cpp"
GAME_MODE_CPP = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
DEFAULT_GAME = REPO_ROOT / "game" / "Config" / "DefaultGame.ini"

PICKS = {
    "tombs": [f"/Game/HauntedVillage/Meshes/Props/SM_Tomb_0{n}.SM_Tomb_0{n}" for n in (1, 2, 3, 4, 6, 7)],
    "flame": "/Game/ParagonSevarog/FX/Particles/Abilities/Ultimate/FX/P_Ult_GreenFlames.P_Ult_GreenFlames",
    "front": "/Game/HallowedDepths/Meshes/Modules/SM_Door_Open_Crypt_Var_01.SM_Door_Open_Crypt_Var_01",
    "steps": "/Game/MysticDungeon/Meshes/Stairs/SM_Stairs_Short_A_300.SM_Stairs_Short_A_300",
    "bier": "/Game/ParagonSevarog/Characters/Maps/BackGroundAssets/SM_AssetPlatform.SM_AssetPlatform",
    "doorway": "/Game/RPGEnvironmentVFX/VFX/Niagara/NS_MagicalGlowRays.NS_MagicalGlowRays",
    "ember": "/Game/ParagonSevarog/FX/Particles/Abilities/SoulStackPassive/FX/P_SoulStageEmbers.P_SoulStageEmbers",
}


def code(path: pathlib.Path) -> str:
    return path.read_text(encoding="utf-8")


def constant(text: str, name: str) -> float:
    match = re.search(rf"static constexpr float {name} = (-?[0-9.]+)f?;", text)
    assert match, f"no longer states {name}"
    return float(match.group(1))


def cooked_folders() -> list[str]:
    return re.findall(r'^\+DirectoriesToAlwaysCook=\(Path="([^"]+)"\)', code(DEFAULT_GAME), re.M)


def test_the_six_tombs_are_drawn_by_place():
    source = code(HEADSTONE_CPP)
    listed = re.findall(r'TEXT\("(/Game/HauntedVillage/Meshes/Props/SM_Tomb_0\d\.SM_Tomb_0\d)"\)', source)
    assert listed == PICKS["tombs"], "the six tombs, in order, are the owner's 'all of the headstones'"
    assert "static constexpr int32 TombCount = 6;" in code(HEADSTONE_H)
    assert "Stone->DressAs(PlaceIndex," in code(GAME_MODE_CPP), "the tomb is chosen by the headstone's place"


def test_the_flame_and_the_face_light_are_the_picks():
    header = code(HEADSTONE_H)
    source = code(HEADSTONE_CPP)
    assert PICKS["flame"] in source
    assert "FaceLightColour(0.24f, 1.0f, 0.43f)" in source
    assert constant(header, "FaceLightCandela") == 40.0
    assert constant(header, "FaceLightRadiusCm") == 250.0
    # On only while active: both follow `SetActive`, and the light starts off.
    assert "Light->SetVisibility(false);" in source
    assert "Light->SetVisibility(bNowActive);" in source
    # At its made size, on the top of the tomb's own bounds.
    flat = " ".join(source.split())
    assert "FlamePath, FVector(0.0f, 0.0f, Top), 1.0f, bActive);" in flat
    assert "Top = Ground + static_cast<float>(Bounds.Max.Z - Bounds.Min.Z);" in source


def test_the_mausoleum_steps_doorway_and_bier_are_the_picks():
    source = code(FLOOR_CPP)
    for piece in ("front", "steps", "bier", "doorway"):
        assert f'TEXT("{PICKS[piece]}")' in source, piece
    header = code(FLOOR_H)
    assert constant(header, "GraveyardBierAcrossCm") == 400.0
    # None of the dressing collides or is seen by the navigation system.
    assert "(*Piece)->SetCollisionEnabled(ECollisionEnabled::NoCollision);" in source
    assert "(*Piece)->SetCanEverAffectNavigation(false);" in source


def test_the_ember_wears_the_pick_and_the_grasp_has_no_ghost_hand():
    assert PICKS["ember"] in code(EMBER_CPP)
    assert "P_GhostHand" not in re.sub(r"//.*|/\*.*?\*/", "", code(HAND_CPP), flags=re.S), (
        "the owner ruled no P_GhostHand: the Grasp keeps today's shape")


def test_every_picks_folder_is_cooked():
    folders = cooked_folders()
    paths = PICKS["tombs"] + [PICKS[key] for key in ("flame", "front", "steps", "bier", "doorway", "ember")]
    for path in paths:
        folder = path.rsplit("/", 1)[0]
        assert folder in folders, f"{folder} is not cooked, so the package would draw {path}'s fallback"
