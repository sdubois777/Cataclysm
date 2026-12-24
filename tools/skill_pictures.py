"""The pictures of the skill bar: what each is called, which there should be, and which of them the game's files still lack.

    python tools/skill_pictures.py collect <folder with the finished pictures>
    python tools/skill_pictures.py state

THE NAME SAYS WHICH SKILL IT IS, so no list beside the table of skills says it a second time: `T_Skill_`, the damage type, the weapon type and
the skill's name out of `game/Data/WeaponSkills.csv`, letters and figures only, as in `T_Skill_Demonic_Axe_ButchersHeat`. A basic attack is
the weapon's and the same for every damage type: `T_Basic_Axe`. `UCataclysmSkillPictures::NameFor` builds the same names in the game.

THREE STEPS LEAD INTO THE GAME. `tools/models/skillpic_*.py` make a picture in Blender. `collect` puts it into `game/SourceArt/SkillPictures/`
under its name, as a JPEG of 256 by 256 dots: 27 kilobytes where the PNG has 86. `tools/import_skill_pictures.py`, run in the editor, makes the
asset in `game/Content/Interface/SkillPictures/` and notes in `imported.json` what it was made from.
"""

from __future__ import annotations

import csv
import hashlib
import io
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
ROWS = ROOT / "game" / "Data" / "WeaponSkills.csv"
SOURCE = ROOT / "game" / "SourceArt" / "SkillPictures"
RECORD = SOURCE / "imported.json"
ASSETS = ROOT / "game" / "Content" / "Interface" / "SkillPictures"
#: Dots each way.
SIZE = 256
#: The Cataclysms whose skills all have a picture. The others' skills show the box as it was before there were pictures.
WITH_PICTURES = ("Demonic", "Death", "War", "Void")
#: The weapon type of skills that only a Corrupted Stalker has: no player ever sees one on a bar.
STALKERS_OWN = "Stalker"


def plain(words: str) -> str:
    """Letters and figures only, because an asset's name may hold neither a blank nor an apostrophe."""
    return re.sub(r"[^A-Za-z0-9]", "", words)


def name_for(damage_type: str, weapon_type: str, skill: str) -> str:
    return f"T_Skill_{plain(damage_type)}_{plain(weapon_type)}_{plain(skill)}"


def name_for_basic_attack(weapon_type: str) -> str:
    return f"T_Basic_{plain(weapon_type)}"


def skills(rows=None) -> list[dict[str, str]]:
    """Every row a player can have on a bar: named, and not a Stalker's own."""
    if rows is None:
        with ROWS.open(encoding="utf-8", newline="") as file:
            rows = list(csv.DictReader(file))
    return [row for row in rows if row["SkillName"] and row["WeaponType"] != STALKERS_OWN]


def wanted(rows=None) -> dict[str, str]:
    """Each picture there has to be, by its name, and the skill it shows."""
    return {name_for(row["DamageType"], row["WeaponType"], row["SkillName"]): row["Name"]
            for row in skills(rows) if row["DamageType"] in WITH_PICTURES}


def digest(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def recorded() -> dict[str, str]:
    return json.loads(RECORD.read_text(encoding="utf-8")) if RECORD.exists() else {}


def to_import(source=None, assets=None, record=None) -> list[str]:
    """The pictures whose asset is missing, or was made from another picture than the one that lies there now."""
    source, assets = source or SOURCE, assets or ASSETS
    record = recorded() if record is None else record
    return [file.stem for file in sorted(source.glob("*.jpg"))
            if record.get(file.stem) != digest(file) or not (assets / f"{file.stem}.uasset").exists()]


def collect(folder: pathlib.Path) -> None:
    """Takes every finished picture there is, and says which are still missing. One that has not changed is left alone, to the byte."""
    from PIL import Image

    sys.path.insert(0, str(ROOT / "tools" / "models"))
    import skillpic_names as drawn

    files = {name_for(kind, weapon, skill): drawn.file_name(skill)
             for kind, weapons in drawn.SKILLS.items() for weapon, names in weapons.items() for skill in names}
    files |= {name_for_basic_attack(weapon): f"basic_{drawn.file_name(weapon)}" for weapon in drawn.BASIC}
    SOURCE.mkdir(parents=True, exist_ok=True)
    changed, missing = 0, []
    for name, file in sorted(files.items()):
        picture = folder / f"{file}.png"
        if not picture.exists():
            missing.append(name)
            continue
        image = Image.open(picture).convert("RGB")
        if image.size != (SIZE, SIZE):
            raise SystemExit(f"{picture} has {image.size} dots and not {SIZE} by {SIZE}")
        out = io.BytesIO()
        # NO COLOUR IS THINNED OUT (subsampling 0): the narrow deep red and ice blue lines would lose theirs.
        image.save(out, "JPEG", quality=95, subsampling=0, optimize=True)
        target = SOURCE / f"{name}.jpg"
        if not target.exists() or target.read_bytes() != out.getvalue():
            target.write_bytes(out.getvalue())
            changed += 1
    size = sum(file.stat().st_size for file in SOURCE.glob("*.jpg"))
    print(f"{len(files) - len(missing)} of {len(files)} pictures lie in {SOURCE}, {changed} new or changed, {size / 1e6:.1f} MB")
    for name in missing:
        print(f"  no picture yet: {name}")


def state() -> None:
    here = {file.stem for file in SOURCE.glob("*.jpg")}
    for name, row in sorted(wanted().items()):
        if name not in here:
            print(f"no picture for {row}: {name}")
    waiting = to_import()
    print(f"{len(here)} pictures, {len(waiting)} of them to be imported")


def main() -> None:
    if sys.argv[1:2] == ["collect"] and len(sys.argv) == 3:
        collect(pathlib.Path(sys.argv[2]))
    elif sys.argv[1:] == ["state"]:
        state()
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main()
