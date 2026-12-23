"""A skill's use never stops the game to load what it shows. Ruled 2026-12-22.

The first use of the Demonic Dagger's skills stopped the game for 0.36 to 0.41 seconds, because each effect and clip was
loaded where it was first drawn. What a use shows now comes from `FCataclysmReadyAssets`, which answers "not here yet" and
loads in the background. One `LoadObject` on the way of a use brings the stop back, and no automation test sees it: they
draw nothing.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
ABILITIES = REPO_ROOT / "game" / "Source" / "Cataclysm" / "AbilitySystem"

#: A load that the game waits for. Tables are read once, as a character is made, and are not pictures.
WAITS = re.compile(r"LoadObject<(?!UDataTable>)|\bTryLoad\(|LoadSynchronous\(")

#: The files of this folder that may, and why.
MAY_WAIT = {
    "CataclysmReadyAssets.cpp": "for a game that draws nothing, and for the films, which ask for it",
    "CataclysmEffectShots.cpp": "takes pictures of effects; nobody plays it",
    "CataclysmSkillFilm.cpp": "takes the films; nobody plays it",
    "CataclysmParticleEffect.cpp": "what creatures and the floor wear, as they are made",
    "CataclysmSplineEffect.cpp": "the Grave Gatekeeper's beam, a boss's and not a player's",
    "CataclysmTelegraphMarker.cpp": "an enemy's warning must never be missing; its material is asked for early",
}


def code(path: pathlib.Path) -> str:
    """The file without its comments."""
    text = path.read_text(encoding="utf-8")
    return re.sub(r"//[^\n]*", "", re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL))


def test_only_the_named_files_load_something_the_game_waits_for() -> None:
    waiting = {path.name for path in ABILITIES.rglob("*.cpp") if WAITS.search(code(path))}
    assert waiting == set(MAY_WAIT), "ask FCataclysmReadyAssets for what a skill shows, or name the file here with the reason"


def test_the_enemies_marked_ground_is_asked_for_early() -> None:
    visuals = code(ABILITIES / "CataclysmSkillVisuals.cpp")
    early = visuals[visuals.index("FilesForAnyWeapon()"):visuals.index("FCataclysmSkillVisuals::LoadAhead(")]
    assert "ACataclysmTelegraphMarker::HazardMaterialPath" in early


def test_a_weapon_that_comes_into_the_hand_asks_for_its_skills_files() -> None:
    slots = code(REPO_ROOT / "game/Source/Cataclysm/Items/CataclysmWeaponSlotsComponent.cpp")
    assert "FCataclysmSkillVisuals::LoadAhead(Looks" in slots
