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
    "CataclysmBodyShots.cpp": "takes pictures of the player's own machines and servants; nobody plays it",
    "CataclysmSkillFilm.cpp": "takes the films; nobody plays it",
    "CataclysmEnemyFilm.cpp": "takes the films of the enemies, and does nothing without its own argument; nobody plays it",
    "CataclysmModelLookShots.cpp": "takes pictures of looks made of models; nobody plays it",
    "CataclysmKneelShots.cpp": "takes pictures of the kneeling soldiers; nobody plays it",
    "CataclysmParticleEffect.cpp": "what creatures and the floor wear, as they are made",
    "CataclysmSplineEffect.cpp": "the Grave Gatekeeper's beam, asked for early as the boss comes onto the floor",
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


def test_the_reaper_does_not_stop_the_fight_it_appears_in() -> None:
    """It appears ten seconds into a floor. Its files are asked for on the floor's first beat, and every one of them."""
    mode = code(REPO_ROOT / "game/Source/Cataclysm/Dungeon/CataclysmDungeonGameMode.cpp")
    step = mode[mode.index("::StepTheReaper()"):mode.index("::RaiseTheReaper()")]
    ask = "FCataclysmReadyAssets::LoadAhead(ACataclysmWraithCharacter::WhatTheReaperAppearsWith()"
    assert ask in step and step.index(ask) < step.index("TheReaperSecondsOnFloor +=")
    wraith = code(REPO_ROOT / "game/Source/Cataclysm/Character/CataclysmWraithCharacter.cpp")
    start = wraith.index("::WhatTheReaperAppearsWith()")
    asked = wraith[start:wraith.index("\n}", start)]
    loaded = set(re.findall(r"(?:TryLoad|FSoftObjectPath|Load)\((\w+Path)\)", wraith))
    assert len(loaded) >= 14, loaded
    assert not {name for name in loaded if name not in asked}, "the Reaper loads a file nobody asked for early"
    assert "ReaperSkinPaths()" in asked and "HitReactionClipPaths" in asked


def test_the_grave_gatekeepers_beam_is_asked_for_as_it_comes_onto_the_floor() -> None:
    boss = code(REPO_ROOT / "game/Source/Cataclysm/Character/CataclysmGraveGatekeeperCharacter.cpp")
    start = boss.index("::BeginPlay()")
    assert "FCataclysmReadyAssets::LoadAhead({FString(ACataclysmSplineEffect::SiphonSystemPath)}" in boss[start:boss.index("\n}", start)]


def test_a_weapon_that_comes_into_the_hand_asks_for_its_skills_files() -> None:
    slots = code(REPO_ROOT / "game/Source/Cataclysm/Items/CataclysmWeaponSlotsComponent.cpp")
    assert "FCataclysmSkillVisuals::LoadAhead(Looks" in slots


def test_a_voidling_clings_without_waiting_for_the_disk():
    """Its files are asked for when a Voidling appears, before it can reach the player."""
    characters = REPO_ROOT / "game/Source/Cataclysm/Character"
    clings = code(characters / "CataclysmClingingVoidlings.cpp")
    assert not WAITS.search(clings)
    assert "LoadOwnClip(" not in clings, "that one waits"
    assert "LoadAhead(UCataclysmClingingVoidlings::WhatClings()" in code(characters / "CataclysmVoidlingCharacter.cpp")


def test_the_lava_worlds_files_are_asked_for_as_the_game_starts() -> None:
    """Their first load held a packaged game for 5.8 seconds on the first lava floor, 2026-12-25."""
    instance = code(REPO_ROOT / "game/Source/Cataclysm/Player/CataclysmGameInstance.cpp")
    start = instance.index("UCataclysmGameInstance::Init()")
    assert "FCataclysmReadyAssets::LoadAhead(ACataclysmIslandGround::Files(), " in instance[start:instance.index("\n}", start)]
    # WHAT THE FLOOR LOADS BY A NAME OF ITS OWN is in the list. Its models' names come from the same function as the list's.
    folder = REPO_ROOT / "game/Source/Cataclysm/Dungeon"
    ground = code(folder / "CataclysmIslandGround.cpp")
    start = ground.index("::Files()")
    listed = ground[start:ground.index("\n}", start)]
    used = set(re.findall(r'TEXT\("(MI?_Lava_\w+)"\)', ground.replace(listed, "") + code(folder / "CataclysmIslandAir.cpp")))
    assert len(used) >= 9
    assert not {name for name in used if f'TEXT("{name}")' not in listed}
