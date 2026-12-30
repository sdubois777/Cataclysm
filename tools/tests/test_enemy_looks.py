"""Every effect an enemy's attack is drawn with is committed, and the code that ends one is still asked.

The rows stand in `game/Source/Cataclysm/AbilitySystem/CataclysmEnemyVisuals<Cataclysm>.cpp`. An attack whose file is missing looks as it
did before it had one, so nothing in play says that a file was forgotten.
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "game/Source/Cataclysm"
CONTENT = ROOT / "game/Content"


def code(path):
    """The file without its comments."""
    text = path.read_text(encoding="utf-8")
    return re.sub(r"//[^\n]*", "", re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL))


def files_missing(rows, content=CONTENT):
    """The effects these rows name that have no file. A row names one by `CATACLYSM_ENEMY_EFFECT("NS_...")`."""
    names = re.findall(r'CATACLYSM_ENEMY_EFFECT\("(\w+)"\)', rows)
    return sorted({name for name in names if not (content / "Effects/Systems/Enemies" / f"{name}.uasset").is_file()})


def row_files():
    return [path for path in sorted((SOURCE / "AbilitySystem").glob("CataclysmEnemyVisuals*.cpp")) if path.name != "CataclysmEnemyVisuals.cpp"]


def test_every_effect_a_row_names_is_committed():
    assert row_files()
    for path in row_files():
        assert files_missing(code(path)) == [], path.name


def test_a_missing_file_is_named(tmp_path):
    (tmp_path / "Effects/Systems/Enemies").mkdir(parents=True)
    (tmp_path / "Effects/Systems/Enemies/NS_Here.uasset").write_bytes(b"")
    rows = '{A, B, CATACLYSM_ENEMY_EFFECT("NS_Here")}, {A, B, CATACLYSM_ENEMY_EFFECT("NS_Gone")}'
    assert files_missing(rows, tmp_path) == ["NS_Gone"]


def test_a_row_names_its_effect_in_the_one_way_that_is_checked():
    for path in row_files():
        rest = re.sub(r"#define CATACLYSM_ENEMY_EFFECT[^\n]*", "", code(path))
        assert "/Game/" not in rest, path.name


def body_of(text, name):
    start = text.index(f"{name}(")
    return text[start:text.index("\n}", start)]


def test_what_an_attack_shows_is_ended_and_its_files_are_asked_for_early():
    """No automation test ticks a world, so none sees one of these lines go."""
    creature = code(SOURCE / "Character/CataclysmEnemyCharacter.cpp")
    assert "WindUpLook.EndIfBrokenOff(*this);" in body_of(creature, "void ACataclysmEnemyCharacter::Tick")
    assert "WindUpLook.End();" in body_of(creature, "void ACataclysmEnemyCharacter::EndPlay")
    assert "FCataclysmEnemyVisuals::LoadAhead(ArchetypeRow);" in body_of(creature, "void ACataclysmEnemyCharacter::BeginPlay")
    dying = body_of(creature, "float ACataclysmEnemyCharacter::PlayDeathAnimation")
    assert dying.index("DiedWith = Clip;") < dying.index("FCataclysmEnemyVisuals::PlayDeath(*this, Clip->GetName());")
    floor = code(SOURCE / "Dungeon/CataclysmFloorContents.cpp")
    assert "FCataclysmEnemyVisuals::EndAllIn(&World);" in floor[floor.index("UCataclysmFloorContents::ClearTheFloor("):]


def test_an_effect_is_drawn_under_the_warnings_on_the_floor():
    drawing = code(SOURCE / "AbilitySystem/CataclysmEnemyVisuals.cpp")
    below = re.search(r"DrawnBeforeWarnings = (-?\d+);", code(SOURCE / "AbilitySystem/CataclysmEnemyVisuals.h"))
    assert below and int(below.group(1)) < 0
    assert "SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings)" in drawing
