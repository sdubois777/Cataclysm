"""The import of our own creatures: a body whose skeleton was renamed is written again.

FOUND IN THE FIRST RUN IN UNREAL, 2026-12-24: after its skeleton got its own name the body did not count as changed, a plain save wrote nothing, and on the
disk it went on naming a skeleton that no longer existed. The game then said "has no skeleton" and the body did not move. The editor is replaced here by a
stand-in that behaves in that way.
"""

import importlib
import pathlib
import sys
import types

import pytest

MODELS = pathlib.Path(__file__).resolve().parents[1] / "models"
SCRIPTS = ("imp_import.py", "sentinel_import.py", "hound_import.py")


class Thing:
    def __init__(self, name):
        self.name = name

    def get_name(self):
        return self.name


class Body(Thing):
    def __init__(self):
        super().__init__("SK_Imp_1")
        self.skeleton, self.physics = Thing("SK_Imp_1_Skeleton"), Thing("SK_Imp_1_PhysicsAsset")

    def get_editor_property(self, _name):
        return self.physics


class Disk:
    """Renaming changes no other file's mark, so a plain save of the body writes nothing."""

    def __init__(self, refuses=()):
        self.holds, self.refuses = {}, refuses

    def rename_loaded_asset(self, thing, path):
        thing.name = path.rsplit("/", 1)[1]
        return True

    def save_loaded_asset(self, thing, only_if_is_dirty=True):
        if thing.name in self.refuses:
            return False
        if not only_if_is_dirty:
            self.holds[thing.name] = (thing.skeleton.name, thing.physics.name) if isinstance(thing, Body) else ()
        return True


@pytest.fixture
def creature(monkeypatch):
    unreal = types.ModuleType("unreal")
    unreal.CustomMaterialOutputType = types.SimpleNamespace(CMOT_FLOAT3=3, CMOT_FLOAT1=1)
    shared = types.ModuleType("voidling_import")
    shared.HERE, shared.assets = "/Game/Models/Imp", Disk()
    monkeypatch.syspath_prepend(str(MODELS))
    monkeypatch.setitem(sys.modules, "unreal", unreal)
    monkeypatch.setitem(sys.modules, "voidling_import", shared)
    monkeypatch.delitem(sys.modules, "creature_import", raising=False)
    yield importlib.import_module("creature_import")
    sys.modules.pop("creature_import", None)


def test_the_body_on_the_disk_names_the_renamed_skeleton(creature):
    skeleton, physics = creature.own_names(Body(), "Imp")
    assert (skeleton.name, physics.name) == ("SKEL_Imp", "PA_Imp")
    assert creature.shared.assets.holds == {"SKEL_Imp": (), "PA_Imp": (), "SK_Imp_1": ("SKEL_Imp", "PA_Imp")}


@pytest.mark.parametrize("name", ["SKEL_Imp", "PA_Imp", "SK_Imp_1"])
def test_a_file_that_was_not_written_stops_the_import(creature, name):
    creature.shared.assets = Disk(refuses=(name,))
    with pytest.raises(RuntimeError, match=name):
        creature.own_names(Body(), "Imp")


@pytest.mark.parametrize("script", SCRIPTS)
def test_every_creature_gets_its_names_there(script):
    text = (MODELS / script).read_text(encoding="utf-8")
    assert "creature.own_names(made, " in text
    assert "save_loaded_asset(made)" not in text
