"""Every skill of the four Cataclysms that have pictures has one, every picture has a skill, and the assets are made from the pictures that lie there."""

import hashlib
import json
import pathlib
import re
import sys

import pytest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import skill_pictures  # noqa: E402

GAME = skill_pictures.ROOT / "game" / "Source" / "Cataclysm" / "Interface" / "CataclysmSkillPictures.cpp"


def pictures():
    return {file.stem for file in skill_pictures.SOURCE.glob("*.jpg")}


def basics():
    return set(skill_pictures.basics())


def test_every_skill_of_the_four_has_a_picture():
    missing = {row: name for name, row in skill_pictures.wanted().items() if name not in pictures()}
    assert not missing, f"rows of WeaponSkills.csv without a picture in {skill_pictures.SOURCE}: {missing}"


def test_every_picture_has_a_skill():
    # A SKILL THAT GETS ANOTHER NAME, or that is taken out of the table, leaves a picture that nothing shows any more.
    rows = {skill_pictures.name_for(row["DamageType"], row["WeaponType"], row["SkillName"]) for row in skill_pictures.skills()}
    left = pictures() - rows - basics()
    assert not left, f"pictures without a row in WeaponSkills.csv: {sorted(left)}"


def test_every_basic_attack_has_a_picture():
    assert len(basics()) == 13, sorted(basics())
    assert not basics() - pictures(), f"basic attacks without a picture: {sorted(basics() - pictures())}"


def test_two_skills_never_share_a_picture():
    names = [skill_pictures.name_for(row["DamageType"], row["WeaponType"], row["SkillName"]) for row in skill_pictures.skills()]
    twice = sorted({name for name in names if names.count(name) > 1})
    assert not twice, f"two rows give one picture's name: {twice}"


def test_every_asset_is_made_from_the_picture_that_lies_there():
    waiting = skill_pictures.to_import()
    assert not waiting, (f"{len(waiting)} pictures are not in the game's files as they are now: {waiting[:10]}. "
                         "Run python tools/run_editor_python.py tools/import_skill_pictures.py")


def test_every_asset_has_a_picture():
    left = {file.stem for file in skill_pictures.ASSETS.glob("*.uasset")} - pictures()
    assert not left, f"assets whose picture is gone, delete them: {sorted(left)}"


def test_every_picture_is_small():
    from PIL import Image

    for file in skill_pictures.SOURCE.glob("*.jpg"):
        if file.stat().st_size < 200:
            pytest.skip("git LFS has not fetched the pictures, so there is only a pointer to each")
        with Image.open(file) as image:
            assert image.size == (skill_pictures.SIZE, skill_pictures.SIZE), f"{file.name} has {image.size} dots"
        assert file.stat().st_size < 80_000, f"{file.name} has {file.stat().st_size} bytes"


def test_a_name_holds_only_what_an_asset_may_be_called():
    assert skill_pictures.name_for("Demonic", "Axe", "Butcher's Heat") == "T_Skill_Demonic_Axe_ButchersHeat"
    assert skill_pictures.name_for("War", "2H Crossbow", "Siege Bolt") == "T_Skill_War_2HCrossbow_SiegeBolt"
    assert skill_pictures.name_for_basic_attack("2H Crossbow") == "T_Basic_2HCrossbow"
    for name in skill_pictures.wanted():
        assert re.fullmatch(r"[A-Za-z0-9_]+", name), name


def test_a_stalkers_own_skill_needs_no_picture():
    row = {"Name": "x", "DamageType": "Void", "WeaponType": "Stalker", "SkillName": "Undertow"}
    assert not skill_pictures.wanted([row])
    assert skill_pictures.wanted([{**row, "WeaponType": "All"}]) == {"T_Skill_Void_All_Undertow": "x"}


def test_a_changed_picture_and_a_missing_asset_are_imported_again(tmp_path):
    source, assets = tmp_path / "source", tmp_path / "assets"
    source.mkdir()
    assets.mkdir()
    for name in ("same", "changed", "lost", "new"):
        (source / f"{name}.jpg").write_bytes(name.encode())
    for name in ("same", "changed", "new"):
        (assets / f"{name}.uasset").write_bytes(b"")
    record = {name: skill_pictures.digest(source / f"{name}.jpg") for name in ("same", "lost")} | {"changed": "another"}
    assert skill_pictures.to_import(source, assets, record) == ["changed", "lost", "new"]


def test_a_pointer_of_git_lfs_counts_as_the_picture_it_names(tmp_path):
    # GITHUB'S MACHINES FETCH NO LFS FILE. The checksum of the pointer itself is never the recorded one.
    recorded = hashlib.sha256(b"the picture").hexdigest()
    for name, oid in (("same", recorded), ("changed", "0" * 64)):
        (tmp_path / f"{name}.jpg").write_bytes(f"version https://git-lfs.github.com/spec/v1\noid sha256:{oid}\nsize 11\n".encode())
        (tmp_path / f"{name}.uasset").write_bytes(b"")
    assert skill_pictures.to_import(tmp_path, tmp_path, {"same": recorded, "changed": recorded}) == ["changed"]

    (tmp_path / "broken.jpg").write_bytes(b"version https://git-lfs.github.com/spec/v1\nsize 11\n")
    with pytest.raises(ValueError, match="broken.jpg"):
        skill_pictures.digest(tmp_path / "broken.jpg")


def test_the_record_names_only_pictures_that_are_there():
    if skill_pictures.RECORD.exists():
        assert not set(json.loads(skill_pictures.RECORD.read_text(encoding="utf-8"))) - pictures()


def test_the_game_builds_the_same_names():
    text = GAME.read_text(encoding="utf-8")
    assert 'TEXT("T_Skill_%s_%s_%s")' in text and 'TEXT("T_Basic_%s")' in text
    folder = "/Game/" + skill_pictures.ASSETS.relative_to(skill_pictures.ROOT / "game" / "Content").as_posix()
    assert f'TEXT("{folder}/")' in text, "the game looks for the pictures in another folder than the import puts them"
