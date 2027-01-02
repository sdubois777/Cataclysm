"""HOW WORN A PIECE OF GEAR IS (`tools/gear_wear.py`): its nodes worked out in numbers, by a graph that computes instead of drawing."""

import pathlib
import sys
import types

import numpy as np
import pytest

TOOLS = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import gear_wear  # noqa: E402
import weapon_wear  # noqa: E402

IRON, WOOL, LEATHER = np.array((0.082, 0.077, 0.071)), np.array((0.158, 0.160, 0.153)), np.array((0.047, 0.027, 0.017))


class Numbers:
    """The graph of `generate_effect_materials`, each node the number it would give. A value may be a pin: (four numbers, "A")."""

    def __init__(self, **given):
        self.given = given

    def of(self, value):
        if isinstance(value, tuple) and len(value) == 2 and isinstance(value[1], str):
            four = np.asarray(value[0], float)
            return four["RGBA".index(value[1])]
        value = np.asarray(value, float)
        return value[:3] if value.shape == (4,) else value

    def node(self, kind, **properties):
        return StaticSwitch() if kind == "switch" else np.asarray(self.given.get(properties.get("parameter_name"), properties.get("default_value")), float)

    def wire(self, value, made, pin):
        setattr(made, pin, self.of(value))

    def times(self, a, b):
        return self.of(a) * self.of(b)

    def over(self, a, b):
        return self.of(a) / self.of(b)

    def add(self, a, b):
        return self.of(a) + self.of(b)

    def least(self, a, b):
        return np.minimum(self.of(a), self.of(b))

    def minus(self, a, b):
        return self.of(a) - self.of(b)

    def held(self, a):
        return np.clip(self.of(a), 0, 1)

    def between(self, a, b, share):
        return self.of(a) * (1 - self.of(share)) + self.of(b) * self.of(share)

    def triple(self, *three):
        return np.array(three, float)

    def dot(self, a, b):
        return float(self.of(a) @ self.of(b))


class StaticSwitch:
    True_ = False_ = None


@pytest.fixture
def engine(monkeypatch):
    """Stands for the module `unreal`: each kind of node by its name, a colour as its four numbers."""
    class Unreal(types.ModuleType):
        def __getattr__(self, name):
            return "switch" if "StaticSwitch" in name else name
    unreal = Unreal("unreal")
    unreal.MaterialSamplerType = types.SimpleNamespace(SAMPLERTYPE_MASKS=0)
    unreal.LinearColor = lambda *four: np.array(four, float)
    monkeypatch.setitem(sys.modules, "unreal", unreal)


def worn(condition, clean, soft, wear=(0.7, 0.5, 0.5, 1.0), rough=0.5, metal=None, **given):
    """(colour, roughness, metal) of a place at that condition, as the parents draw it with the switch on."""
    g = Numbers(Condition=condition, Wear=wear, **given)
    return [np.asarray(getattr(made, "True")) for made in gear_wear.laid_on(g, None, soft, clean, rough, (0.0 if soft else 1.0) if metal is None else metal)]


def light(colour):
    return float(colour @ (0.2126, 0.7152, 0.0722))


RUSTED, YELLOWED = {"Beaten": (0.27, 0.235, 0.205, 1.0)}, {"Faded": (0.88, 0.72, 0.53, 0.75)}


def before(condition, clean, soft, wear, rough=0.5):
    """The formula as leather and robes were judged with, before there was `Beaten` and `Faded` (commit 9073315ba), written out."""
    def step(value, low, over):
        t = np.clip((value - low) / over, 0, 1)
        return t * t * (3 - 2 * t)
    rubbed, dirty, broken = (step(wear[k], condition, 0.3) for k in range(3))
    polish, bare = step(condition, 0.5, 0.5) * 0.12, np.array(gear_wear.BARES[soft])
    def mix(a, b, t):
        return np.asarray(a) * (1 - t) + np.asarray(b) * t
    if soft:
        new, dull = mix(clean, bare[:3], 0.7 * rubbed) * (1 - 0.55 * broken), rough + rubbed * bare[3] + 0.12 * broken
    else:
        new, dull = mix(mix(clean, bare[:3], 0.6 * rubbed), gear_wear.RUST, broken), mix(mix(rough, 0.28, 0.7 * rubbed), 0.92, broken)
    new, dull = mix(new, gear_wear.DIRT, 0.75 * dirty), mix(dull, 0.93, 0.75 * dirty)
    if soft:
        dry = 1 - step(condition, 0.0, 0.6)
        new, dull = mix(new, light(new) * np.array((1.0, 0.95, 0.88)), 0.4 * dry), dull + 0.1 * dry
    return new, np.clip(dull - polish, 0, 1)


@pytest.mark.parametrize("soft, clean", [(True, LEATHER), (True, WOOL), (False, IRON)])
def test_a_look_that_names_no_neglect_is_drawn_as_before_at_every_condition(engine, soft, clean):
    for condition in np.linspace(0, 1, 11):
        for wear in ((0, 0, 0, 1), (0.9, 0.2, 0.4, 1), (0.3, 0.8, 0.1, 1), (1, 1, 1, 1)):
            new, dull, _ = worn(condition, clean, soft, wear)
            was, was_dull = before(condition, clean, soft, wear)
            assert np.allclose(new, was, atol=1e-9) and np.allclose(dull, was_dull, atol=1e-9), (condition, wear)


def test_neglect_is_nothing_from_six_tenths_on(engine):
    for condition in (0.6, 0.8, 1.0):
        for soft, clean, neglect in ((False, IRON, RUSTED), (True, WOOL, YELLOWED)):
            assert np.allclose(worn(condition, clean, soft, **neglect)[0], worn(condition, clean, soft)[0], atol=1e-9)


def test_beaten_iron_is_dark_and_beaten_wool_is_still_the_pale_thing(engine):
    """At condition 0 by the old formula iron was brighter than wool: white where rubbed, and the wool went to the colour of dirt."""
    place = (0.8, 0.75, 0.1, 1.0)
    iron, wool = (light(worn(0.0, clean, soft, place)[0]) for clean, soft in ((IRON, False), (WOOL, True)))
    assert iron > wool * 0.9
    iron, wool = (light(worn(0.0, clean, soft, place, **neglect)[0]) for clean, soft, neglect in ((IRON, False, RUSTED), (WOOL, True, YELLOWED)))
    assert wool > 2.5 * iron and wool > 0.5 * light(WOOL)


@pytest.mark.parametrize("soft, clean", [(True, LEATHER), (False, IRON)])
def test_what_the_mesh_is_told_goes_before_the_material_s_own_condition_and_zero_is_told_nothing(engine, soft, clean):
    """The game tells a worn piece 1 + its condition (`CataclysmPlayerFigure::ConditionIndex`); a mesh nobody told anything holds 0."""
    for condition in (0.0, 0.2, 0.67, 1.0):
        by_mesh, by_material = worn(0.6, clean, soft, ConditionTold=1.0 + condition), worn(condition, clean, soft)
        assert all(np.allclose(a, b, atol=1e-9) for a, b in zip(by_mesh, by_material, strict=True)), condition
    untold, default = worn(0.6, clean, soft, ConditionTold=0.0), worn(0.6, clean, soft)
    assert all(np.allclose(a, b, atol=1e-9) for a, b in zip(untold, default, strict=True))


def test_gilt_iron_goes_to_the_iron_under_it_and_not_to_bright_steel(engine):
    """Where a picture says gold lies (an alpha of 0) and a look names what is `Under` it, rubbing takes the gold and shows dark iron."""
    gold, rubbed = np.array((0.40, 0.26, 0.12)), (0.95, 0.0, 0.0)
    under = {"Under": (0.08, 0.07, 0.06, 1.0)}
    shown = worn(0.0, gold, False, (*rubbed, 0.0), **under)[0]
    assert np.allclose(shown, (0.08, 0.07, 0.06), atol=1e-6)
    assert light(shown) < 0.3 * light(worn(0.0, gold, False, (*rubbed, 0.0))[0])
    assert np.allclose(worn(0.0, IRON, False, (*rubbed, 1.0), **under)[0], worn(0.0, IRON, False, (*rubbed, 1.0))[0])       # bare iron is rubbed bright as ever


def test_polished_steel_loses_its_stains_above_a_half_and_only_there(engine):
    """A look that names `Polished`: at condition 1 two places of unlike brightness are nearly one, its gold is lighter; at 0.5 and below nothing changes."""
    dark, pale, gold = 0.6 * IRON, 1.5 * IRON, np.array((0.29, 0.20, 0.10))
    steel = {"Polished": (0.115, 0.109, 0.101, 0.68)}
    for condition in (0.0, 0.25, 0.5):
        for clean in (dark, pale, gold):
            assert all(np.allclose(a, b, atol=1e-9) for a, b in zip(worn(condition, clean, False, **steel), worn(condition, clean, False), strict=True))
    apart = light(worn(1.0, pale, False, **steel)[0]) - light(worn(1.0, dark, False, **steel)[0])
    assert apart < 0.35 * (light(pale) - light(dark))
    assert light(worn(1.0, gold, False, (0.0, 0.0, 0.0, 0.0), **steel)[0]) > 1.2 * light(gold)
    assert float(worn(1.0, pale, False, **steel)[1]) < float(worn(1.0, pale, False)[1]) - 0.05          # and its highlight is sharper


@pytest.mark.parametrize("soft", (True, False))
def test_a_parent_just_made_lacks_nothing_and_one_from_before_is_made_anew(engine, soft):
    """`lacks` asks for what `laid_on` makes: a name asked for and never made would have the parent's nodes made anew at every import."""
    made = set()

    class Names(Numbers):
        def node(self, kind, **properties):
            made.add(properties.get("parameter_name"))
            return super().node(kind, **properties)

    gear_wear.laid_on(Names(Condition=0.6, Wear=(0.5, 0.5, 0.5, 1.0)), None, soft, IRON, 0.5, 0.0 if soft else 1.0)
    for name in {*made, None} - {""}:
        have = [one for one in made if one not in (None, name)]
        library = types.SimpleNamespace(get_texture_parameter_names=lambda _, have=have: have, get_scalar_parameter_names=lambda _: [],
                                        get_vector_parameter_names=lambda _: [], get_static_switch_parameter_names=lambda _: [])
        assert gear_wear.lacks(types.SimpleNamespace(LIBRARY=library), None, soft) == ([] if name is None else [f"the parameter {name}"])


def test_the_game_tells_a_mesh_its_condition_where_the_parents_read_it():
    """`ConditionIndex` and `AsMade` of the game are this module's `TOLD_AT` and `STARTS`."""
    import re

    header = (TOOLS.parent / "game/Source/Cataclysm/Character/CataclysmPlayerFigure.h").read_text(encoding="utf-8")
    assert int(re.search(r"ConditionIndex = (\d+);", header).group(1)) == gear_wear.TOLD_AT
    assert float(re.search(r"AsMade = ([\d.]+)f;", header).group(1)) == gear_wear.STARTS


# THE WEAPONS (`tools/weapon_wear.py`): one material for all, hard where the picture says metal ---------------------------------------------------------

BLADE, WOOD, GOLD = np.array((0.185, 0.180, 0.172)), np.array((0.046, 0.0275, 0.016)), np.array((0.285, 0.172, 0.074))
LADDER = (0.0, 0.2, 0.67, 1.0)          # Everyday, Quality, Superb, Masterful: `CataclysmPlayerFigure::ConditionFor`


def weapon(condition, clean, metal, wear=(0.2, 0.2, 0.1, 1.0), rough=0.4):
    return [np.asarray(one, float) for one in weapon_wear.laid_on(Numbers(), np.asarray(clean, float), rough, metal, wear, condition)]


def test_a_blade_gets_lighter_and_smoother_with_every_quality():
    """The owner: beaten for an everyday one, "pristine and shiny" for the best."""
    blades = [weapon(condition, BLADE, 1.0) for condition in LADDER]
    lights, rough = [light(one[0]) for one in blades], [float(one[1]) for one in blades]
    assert lights == sorted(lights) and lights[-1] > 2 * lights[0], lights
    assert rough[-1] < rough[0] - 0.05 and abs(rough[-1] - weapon_wear.MIRROR) < 0.05, rough


def test_wood_is_no_steel_at_the_best_and_gets_an_oiled_shine():
    used, best = weapon(0.5, WOOD, 0.0), weapon(1.0, WOOD, 0.0)
    assert np.allclose(best[0], WOOD, atol=1e-6) and float(best[2]) == 0.0          # its own colour, and no metal
    assert float(best[1]) < float(used[1]) - 0.2


def test_gold_is_whole_at_the_best_and_rubbed_to_the_iron_at_the_worst():
    place = (0.6, 0.0, 0.0, 0.0)                       # a raised place of an ornament: rubbed early, and an alpha of 0 is gold
    worst, best = (weapon(condition, GOLD, 1.0, place)[0] for condition in (0.0, 1.0))
    assert best[0] > 1.5 * best[2] and light(best) > light(GOLD)
    assert np.allclose(worst, np.array(weapon_wear.UNDER) * weapon_wear.BEATEN, atol=1e-6)


def test_no_place_of_a_pristine_weapon_shines_brighter_than_steel_can():
    assert weapon(1.0, (0.60, 0.59, 0.57), 1.0)[0].max() <= weapon_wear.BRIGHTEST + 1e-9


def test_rust_comes_where_the_picture_says_so_and_is_no_metal():
    clean, rusty = (weapon(0.0, BLADE, 1.0, (0.0, 0.0, broken, 1.0)) for broken in (0.0, 1.0))
    assert float(clean[2]) > 0.99 and float(rusty[2]) < 0.01 and light(rusty[0]) < 0.3 * light(clean[0])
    assert np.allclose(weapon(1.0, BLADE, 1.0, (0.0, 0.0, 1.0, 1.0))[0], weapon(1.0, BLADE, 1.0, (0.0, 0.0, 0.0, 1.0))[0])


def test_the_weapons_importer_reads_the_same_number_of_the_mesh_as_the_armour():
    told = (TOOLS / "import_weapons.py").read_text(encoding="utf-8")
    assert "parameter_name=gear_wear.TOLD" in told and "primitive_data_index=gear_wear.TOLD_AT" in told and "default_value=gear_wear.STARTS" in told
    assert "weapon_wear.laid_on(g, " in told and '"wear": (' in told
    assert "weapon_wear.laid_on(Sockets(n), " in (TOOLS / "models/weapon_surface.py").read_text(encoding="utf-8")
