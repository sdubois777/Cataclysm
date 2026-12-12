"""The Warlord's first life, slices L1a, L1b and L2, is the proposal's: the sword chain, Shield Charge, Guard, Deflect
and the Volley, and every clip he loads.

WHY THIS EXISTS. `docs/Proposal_War_Cataclysm_Boss.md`, rows 1, 3 and 4 of the attack table: three cone swings in a
row, 120 degrees and 3 m, the third 180 degrees, 150% each, every 1.5 s; three Guard, each a "less damage taken"
multiplier of 20%; a Deflect stance of 1.1 s every 12 s beyond 8 m, 90% less, that sends at most five shots back at 100%.
The coordinating session ruled on 2026-12-11 that each swing is warned the whole cone rule (1.257 s at 3 m), that a shot
sent back does him no damage, and that his phases come at 66% and 33%. Row 2, slice L1b: Shield Charge every 8 s beyond
8 m, a 3 m line for 1.1 s, 20 m a second, 450%; a crash into a gate holds him for its clip, `Stun_Start` 2.533 s, and
takes one Guard, and plain wall holds him for `HitReact_Front`, 0.8 s. Row 5, slice L2: the Volley every 20 s, the
stands over the player's quarter and the one opposite firing 3.0 s later on the whole of both, 1200%, while he points on
`Emote_Taunt_SwordPoint_T1`. The coordinating session ruled on 2026-12-12 that it comes before the sword chain in his
order, and that when it fires its two quarters show it landed. The boss is `ACataclysmWarlordCharacter`; the stands are
`ACataclysmArenaStands`, raised by the colosseum floor.

AND EVERY CLIP NAME HE LOADS IS IN THE PACK. The ParagonGreystone pack is gitignored, so without it a missing clip and a
present one both load as null and nothing fails; `tools/tests/greystone_clip_names.txt` is the pack's listing, made
in the editor on 2026-12-11. It lists the clips of the Animations folder and its subfolders by name alone, so this checks
that a name exists in the pack, not that it is at the folder's top level, where `ClipPathIn` looks; every name below was
seen there on disk when the class was written.

WHY IT IS CHECKED FROM PYTHON. Continuous integration compiles no C++, so the automation tests never run on a pull
request. Reading the source as text does, and the proposal's rows are read beside it.

WHAT IS NOT: whether the swings strike, Guard lets through what it says, a shot comes back, or the Volley strikes the
quarters it marked, in play. The automation tests `Cataclysm.Warlord.` check that. Nor the stands' clip names: the
ParagonSparrow pack they come from has no listing in this repository, so a wrong name there loads as null unnoticed.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
BOSS_H = SOURCE / "Character" / "CataclysmWarlordCharacter.h"
BOSS_CPP = SOURCE / "Character" / "CataclysmWarlordCharacter.cpp"
GAME_MODE = SOURCE / "Dungeon" / "CataclysmDungeonGameMode.cpp"
PROPOSAL = REPO_ROOT / "docs" / "Proposal_War_Cataclysm_Boss.md"
FLOOR_CPP = SOURCE / "Dungeon" / "CataclysmDungeonFloor.cpp"
STANDS_H = SOURCE / "Dungeon" / "CataclysmArenaStands.h"
CLIP_LISTING = pathlib.Path(__file__).resolve().parent / "greystone_clip_names.txt"


def code(path: pathlib.Path) -> str:
    """A source file with its comments removed."""
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", " ", text)


def figure(name: str, kind: str = "float") -> float:
    """A `static constexpr` constant the Warlord's header states as a plain number."""
    match = re.search(rf"static constexpr {kind} {name} = (-?[0-9.]+)f?;", code(BOSS_H))
    assert match, f"ACataclysmWarlordCharacter no longer states {kind} {name} as a number"
    return float(match.group(1))


def numbers_of(array: str) -> list[float]:
    """The numbers in the `.cpp`'s array named `array`, in order."""
    match = re.search(rf"\b{array}\[[^\]]*\]\s*=\s*\{{([^}}]*)\}}", code(BOSS_CPP))
    assert match, f"the Warlord's .cpp no longer has the array {array}"
    return [float(number) for number in re.findall(r"(-?[0-9.]+)f", match.group(1))]


def row(number: int, name: str) -> str:
    """The proposal's attack-table row `number`, which names `name`."""
    rows = [line for line in PROPOSAL.read_text(encoding="utf-8").splitlines()
            if line.startswith(f"| {number} | **{name}**")]
    assert len(rows) == 1, f"the proposal has {len(rows)} rows for {name}, expected 1"
    return rows[0]


def pack_clips() -> dict[str, float]:
    """Every clip in the pack's listing, by name, with its length in seconds."""
    clips = {}
    for line in CLIP_LISTING.read_text(encoding="utf-8").splitlines():
        if line.strip() and not line.startswith("#"):
            name, seconds = line.split()
            clips[name] = float(seconds)
    return clips


def clips_the_warlord_loads() -> set[str]:
    """Every clip name the Warlord's .cpp names: the ones it loads, its swings', its Deflect's and its flinches'."""
    text = code(BOSS_CPP)
    names = set(re.findall(r'Load\(TEXT\("([A-Za-z0-9_]+)"\)\)', text))
    swings = re.search(r"SwingClips\[[^\]]*\]\s*=\s*\{([^}]*)\}", text)
    assert swings, "the Warlord's .cpp no longer lists its swings' clips"
    names |= set(re.findall(r'TEXT\("([A-Za-z0-9_]+)"\)', swings.group(1)))
    deflect = re.search(r'DeflectClipName = TEXT\("([A-Za-z0-9_]+)"\)', text)
    assert deflect, "the Warlord's .cpp no longer names its Deflect clip"
    names.add(deflect.group(1))
    names |= set(charge_clips().values())
    volley = re.search(r'VolleyClipName = TEXT\("([A-Za-z0-9_]+)"\)', text)
    assert volley, "the Warlord's .cpp no longer names the Volley's clip"
    names.add(volley.group(1))
    flinches = re.search(r"SetHitReactionClipsIn\(WarlordAnimationFolder,([^;]*)\);", text)
    assert flinches, "the Warlord's .cpp no longer names its flinch clips"
    names |= set(re.findall(r'TEXT\("([A-Za-z0-9_]+)"\)', flinches.group(1)))
    return names


def charge_clips() -> dict[str, str]:
    """Shield Charge's three clips, by the constant naming each: the run's, the crash's and the turn's."""
    text = code(BOSS_CPP)
    clips = {}
    for constant in ("ChargeRunClipName", "CrashClipName", "WallTurnClipName"):
        match = re.search(rf'{constant} = TEXT\("([A-Za-z0-9_]+)"\)', text)
        assert match, f"the Warlord's .cpp no longer names {constant}"
        clips[constant] = match.group(1)
    return clips


def test_the_proposals_rows_still_say_what_the_code_was_built_from():
    chain = row(1, "Sword chain")
    for said in ("every 1.5 s when the player is in reach", "three cone swings in a row, 120 degrees and 3 m, the third "
                 "180 degrees; 150% each", "Attack_A_Med 0.800, Attack_B_Med 1.333, Attack_C_Med 1.867"):
        assert said in chain, f"the proposal's sword chain row no longer says {said!r}; the code was built from it"
    charge = row(2, "Shield Charge")
    for said in ("Every 8 s when the player is further than 8 m", "at 20 m a second through where the player stands to "
                 "the wall; 450% to what he meets", "he is stopped for about 2.5 s, loses one Guard, and the gate takes "
                 "one crash", "he stops, turns in 0.8 s and loses nothing", "A line marker 3 m wide for 1.1 s",
                 "the gate glows", "TravelMode_Fwd", "the crash on Stun_Start 2.533",
                 "the turn on HitReact_Front 0.800"):
        assert said in charge, f"the proposal's Shield Charge row no longer says {said!r}; the code was built from it"
    guard = row(3, "Guard")
    for said in ("Three stacks at the start of each life", 'One "less damage taken" multiplier of 20% for each stack',
                 "60% with three", "P_Greystone_Deflect_Looping"):
        assert said in guard, f"the proposal's Guard row no longer says {said!r}; the code was built from it"
    deflect = row(4, "Deflect")
    for said in ("Every 12 s when the player is further than 8 m", "A stance of 1.1 s: he takes 90% less",
                 "100% each, at most five a stance", "Deflect_InPlace 1.133"):
        assert said in deflect, f"the proposal's Deflect row no longer says {said!r}; the code was built from it"
    volley = row(5, "The Volley")
    for said in ("Every 20 s", "The section of the stands over the player's quarter and the section opposite it stand up",
                 "3.0 s later both fire on the whole of their quarters, 1200%", "The other two quarters are not fired on",
                 "Cross a path into a quarter that is not marked", "Emote_Taunt_SwordPoint_T1 3.800, its first 3.0 s"):
        assert said in volley, f"the proposal's Volley row no longer says {said!r}; the code was built from it"


def test_the_sword_chain_is_the_proposals():
    assert figure("SwordChainSwings", "int32") == 3
    assert figure("SwordChainRadiusCm") == 300.0
    assert figure("SwordChainDamagePercent") == 150.0
    assert figure("WarlordAttackIntervalSeconds") == 1.5
    assert numbers_of("SwingAngles") == [120.0, 120.0, 180.0], "the swings' cones are not 120, 120 and 180 degrees"


def test_each_swing_is_warned_the_whole_cone_rule():
    # THE COORDINATING SESSION'S RULING OF 2026-12-11: the full 1.257 s for every swing, the cone rule at 3 m.
    match = re.search(r"static constexpr float SwingWindUpSeconds = ([^;]+);", code(BOSS_H))
    assert match, "the Warlord's header no longer states SwingWindUpSeconds"
    assert re.sub(r"\s+", " ", match.group(1)) == "0.4f + SwordChainRadiusCm / 100.0f / 3.5f", (
        "each swing's warning is no longer the cone rule, 0.4 s and a second for every 3.5 m of its 3 m")


def test_each_swings_clip_is_the_proposals_at_its_measured_length():
    clips = pack_clips()
    swings = re.search(r"SwingClips\[[^\]]*\]\s*=\s*\{([^}]*)\}", code(BOSS_CPP))
    assert swings, "the Warlord's .cpp no longer lists its swings' clips"
    names = re.findall(r'TEXT\("([A-Za-z0-9_]+)"\)', swings.group(1))
    assert names == ["Attack_A_Med", "Attack_B_Med", "Attack_C_Med"], "the swings no longer play the proposal's clips"
    lengths = numbers_of("SwingClipSeconds")
    for name, length in zip(names, lengths, strict=True):
        assert abs(clips[name] - length) < 0.001, f"{name} is {clips[name]} s in the pack, and the .cpp says {length}"
    strikes = numbers_of("SwingStrikes")
    assert strikes == [0.275, 0.242, 0.284], "the swings' strikes are no longer the times measured on 2026-12-11"
    assert all(0.0 < strike < length for strike, length in zip(strikes, lengths, strict=True))


def test_shield_charge_is_the_proposals():
    assert figure("ShieldChargeCooldownSeconds") == 8.0
    assert figure("ShieldChargeMinRangeCm") == 800.0
    assert figure("ShieldChargeWindUpSeconds") == 1.1
    assert figure("ShieldChargeHalfWidthCm") * 2.0 == 300.0, "the line is no longer 3 m wide"
    assert figure("ShieldChargeSpeedCmPerSecond") == 2000.0
    assert figure("ShieldChargeDamagePercent") == 450.0
    assert figure("GuardLostPerCrash", "int32") == 1


def test_the_charge_holds_him_for_its_clips_lengths():
    clips = pack_clips()
    names = charge_clips()
    assert names == {"ChargeRunClipName": "TravelMode_Fwd", "CrashClipName": "Stun_Start",
                     "WallTurnClipName": "HitReact_Front"}, "Shield Charge no longer plays the proposal's clips"
    # HELD FOR THE CLIP'S LENGTH, to the millisecond the header states it to.
    assert abs(figure("CrashHoldSeconds") - clips["Stun_Start"]) < 0.001, (
        f"the crash holds him {figure('CrashHoldSeconds')} s and Stun_Start is {clips['Stun_Start']} s")
    assert abs(figure("WallTurnSeconds") - clips["HitReact_Front"]) < 0.001, (
        f"the turn holds him {figure('WallTurnSeconds')} s and HitReact_Front is {clips['HitReact_Front']} s")


def test_shield_charge_is_tried_first_and_the_gate_it_ends_on_glows():
    header = code(BOSS_H)
    assert re.search(r"int32 AbilityChosenFirst\(\) const override \{ return ShieldChargeAbility; \}", header), (
        "Shield Charge is no longer tried before Deflect, the judgement accepted on 2026-12-12")
    source = code(BOSS_CPP)
    assert "Gate->ShowItWillStop(true);" in source, "the line no longer lights the gate it ends on"
    assert "Gate->TakeACrash()" in source, "the charge no longer crashes into a gate"


def test_guard_is_the_proposals():
    assert figure("MostGuard", "int32") == 3
    assert figure("GuardLessPerStack") == 0.2
    # THREE STACKS LET 40% THROUGH, the proposal's "60% with three".
    assert round(1.0 - figure("GuardLessPerStack") * figure("MostGuard", "int32"), 6) == 0.4


def test_deflect_is_the_proposals():
    assert figure("DeflectCooldownSeconds") == 12.0
    assert figure("DeflectMinRangeCm") == 800.0
    assert figure("DeflectStanceSeconds") == 1.1
    assert figure("DeflectDamageTakenShare") == 0.1
    assert figure("MostShotsSentBackPerStance", "int32") == 5
    assert figure("SentBackDamagePercent") == 100.0


def test_his_phases_and_his_body_are_the_ruled_and_measured_ones():
    assert re.search(r"PhaseHealthFractions = \{0\.66f, 0\.33f\};", code(BOSS_CPP)), (
        "the Warlord's phases no longer come at 66% and 33%, as ruled on 2026-12-11")
    assert figure("WarlordCapsuleHalfHeight") == 102.8, "half the White Tiger body's measured 205.5 cm"


def test_wars_arena_places_the_warlord():
    switch = code(GAME_MODE)
    start = switch.index("ACataclysmDungeonGameMode::CataclysmBossClassFor(ECataclysmType Cataclysm)")
    body = switch[start:switch.index("\n}", start)]
    assert re.search(r"case ECataclysmType::War:\s*return ACataclysmWarlordCharacter::StaticClass\(\);", body), (
        "War's arena no longer places the Warlord")


def test_every_clip_he_loads_is_in_the_pack():
    names = clips_the_warlord_loads()
    # THE CONTROL: the reader found the clips it should, so an empty set cannot pass.
    assert {"Idle", "Jog_Fwd", "Death", "Deflect_InPlace", "Attack_C_Med", "HitReact_Right", "TravelMode_Fwd",
            "Stun_Start", "Emote_Taunt_SwordPoint_T1"} <= names, names
    missing = sorted(names - set(pack_clips()))
    assert not missing, f"the Warlord loads clips the ParagonGreystone pack does not have: {missing}"


def test_the_volley_is_the_proposals():
    assert figure("VolleyCooldownSeconds") == 20.0
    assert figure("VolleyWindUpSeconds") == 3.0
    assert figure("VolleyDamagePercent") == 1200.0
    # ITS CLIP IS LONGER THAN ITS WARNING, so he is still pointing when it fires: "its first 3.0 s".
    assert pack_clips()["Emote_Taunt_SwordPoint_T1"] >= figure("VolleyWindUpSeconds")
    header = code(BOSS_H)
    order = re.search(r"DeflectAbility = (\d+),\s*ShieldChargeAbility = (\d+),\s*VolleyAbility = (\d+),\s*"
                      r"SwordChainAbility = (\d+),", header)
    assert order, "the Warlord's abilities are no longer Deflect, Shield Charge, the Volley and the sword chain in order"
    assert [int(number) for number in order.groups()] == [0, 1, 2, 3], (
        "the Volley no longer comes before the sword chain, as the coordinating session ruled on 2026-12-12")
    source = code(BOSS_CPP)
    assert re.search(r"Abilities\.SetNum\(4\);", source), "the Warlord no longer has four abilities"
    for said in ("Volley.CooldownSeconds = VolleyCooldownSeconds;", "Volley.WindUpSeconds = VolleyWindUpSeconds;",
                 "Volley.bDrawsNoMarker = true;", "Volley.MinRangeCm = 0.0f;"):
        assert said in source, f"the Volley's record no longer says {said!r}"
    assert "StrikeThese(Caught, VolleyDamagePercent, VolleyTags);" in source, "the Volley no longer strikes at 1200%"
    assert "OppositeQuarter(VolleyFirst)" in source, "the Volley no longer fires on the quarter opposite the player's"


def test_the_volley_is_seen_to_land():
    """The coordinating session's condition of 2026-12-12: when it fires, its two quarters show it landed."""
    source = code(BOSS_CPP)
    assert re.search(r"ShowItLanded\(VolleyLandedColourHex, VolleyLandedSeconds\)", source), (
        "the Volley no longer shows its two quarters struck when it fires")
    assert figure("VolleyLandedSeconds") > 0.0


def test_the_colosseum_raises_four_sections_of_stands_and_none_at_the_west_end():
    floor = code(FLOOR_CPP)
    raised = re.search(r"for \(const ECataclysmArenaQuarter Over : \{([^}]*)\}\)\s*\{\s*if \(ACataclysmArenaStands\* "
                       r"Section = ACataclysmArenaStands::Raise\(", floor)
    assert raised, "the colosseum no longer raises a section of stands over each quarter"
    assert len(re.findall(r"ECataclysmArenaQuarter::\w+", raised.group(1))) == 4
    assert floor.count("DestroyColosseumStands();") >= 2, "the stands are no longer destroyed with the floor and by Build"
    stands = code(STANDS_H)
    # "NONE ON THE WALL WEST OF 12 m WEST OF THE CENTRE", the coordinating session's ruling of 2026-12-09.
    assert re.search(r"static constexpr float WestEndCm = 1200\.0f;", stands), (
        "the stands no longer stop 12 m west of the centre")
    # "THREE WAR CREATURES PER SECTION, 12, UNTIL MEASURED", the coordinating session's ruling of 2026-12-12.
    assert re.search(r"static constexpr int32 BodiesPerSection = 3;", stands)


# ---------------------------------------------------------------------------
# Slice L3: Reforged (row 8) and the Siege Standards (row 6), with the coordinating session's rulings of 2026-12-12
# ---------------------------------------------------------------------------

STANDARD_H = SOURCE / "Character" / "CataclysmSiegeStandardCharacter.h"
STANDARD_CPP = SOURCE / "Character" / "CataclysmSiegeStandardCharacter.cpp"
DEFAULT_GAME_INI = REPO_ROOT / "game" / "Config" / "DefaultGame.ini"
EMPIRE_MAP = SOURCE / "Interface" / "CataclysmEmpireMapLayout.cpp"


def test_the_proposals_reforged_and_standards_rows_still_say_what_the_code_was_built_from():
    reforged = row(8, "Reforged")
    for said in ("ends life 1 at 66% and life 2 at 33%", "He leaps to the centre stone and turns to stone for 4.4 s, "
                 "taking 90% less", "The standards rise", "a circle 8 m in radius round the centre, 450%",
                 "His Guard is whole again", "the circle marked for the last 1.7 s", "Ability_E 1.267 for the leap",
                 "Ability_Ultimate 4.367"):
        assert said in reforged, f"the proposal's Reforged row no longer says {said!r}; the code was built from it"
    standards = row(6, "Siege Standards")
    for said in ("Three are planted at each Reforged, 10 m from the centre, one in each quarter but the player's",
                 "Each holds 10% of his maximum health", "Each one standing adds one more salvo to every Volley, 2.0 s "
                 "after the salvo before it, on the pair of quarters the last salvo spared", "A banner 4 m tall",
                 "a line is drawn from it to the two sections that will fire"):
        assert said in standards, f"the proposal's Siege Standards row no longer says {said!r}; the code was built from it"
    assert 'one more Siege Standard at each Reforged' in PROPOSAL.read_text(encoding="utf-8"), (
        "the proposal no longer says a Horde contribution is one more Siege Standard at each Reforged")


def test_reforged_is_the_proposals():
    assert figure("ReforgeLeapSeconds") == 1.267
    assert abs(figure("ReforgeLeapSeconds") - pack_clips()["Ability_E"]) < 0.001, "the leap is Ability_E's length"
    assert figure("ReforgeStoneSeconds") == 4.4
    assert pack_clips()["Ability_Ultimate"] <= figure("ReforgeStoneSeconds"), "the stone's clip fits the stone"
    assert figure("ReforgeCircleRadiusCm") == 800.0
    assert figure("ReforgeCircleDamagePercent") == 450.0
    assert figure("ReforgeCircleMarkedSeconds") == 1.7
    header = code(BOSS_H)
    assert re.search(r"PhaseChangeLengthSeconds\(\) const override \{ return ReforgeLeapSeconds \+ ReforgeStoneSeconds; \}",
                     header), "his change of life is no longer the leap and the stone together (ruling U7)"
    source = code(BOSS_CPP)
    assert "StrikeThese(Caught, ReforgeCircleDamagePercent, CleaveTags);" in source, "the circle no longer strikes at 450%"
    for constant, clip in (("LeapClipName", "Ability_E"), ("StoneClipName", "Ability_Ultimate")):
        assert re.search(rf'{constant} = TEXT\("{clip}"\)', source), f"{constant} is no longer {clip}"


def test_the_siege_standards_are_the_proposals():
    assert figure("StandardsPlanted", "int32") == 3
    assert figure("StandardRadiusCm") == 1000.0
    assert figure("StandardHealthFraction") == 0.1
    assert figure("SalvoSpacingSeconds") == 2.0
    assert re.search(r"static constexpr float SalvoDamagePercent = VolleyDamagePercent;", code(BOSS_H)), (
        "a salvo no longer deals the Volley's 1200% (ruling U1)")
    match = re.search(r"static constexpr float HeightCm = ([0-9.]+)f;", code(STANDARD_H))
    assert match and float(match.group(1)) == 400.0, "a Siege Standard is no longer a banner 4 m tall"
    assert "StrikeThese(Caught, SalvoDamagePercent, VolleyTags);" in code(BOSS_CPP), "a salvo no longer strikes"


def test_horde_is_more_standards_on_the_fight_and_on_the_map():
    """Ruling J8: the virtual is read beside `Calls()` in both places, so neither gives the Warlord Horde's health."""
    assert "virtual bool TakesHordeAsMoreOfItsOwn() const override { return true; }" in code(BOSS_H)
    assert re.search(r"Calls\(Boss->EnemyAbilities\(\)\)\s*\|\|\s*Boss->TakesHordeAsMoreOfItsOwn\(\)", code(GAME_MODE)), (
        "the fight no longer reads the Warlord's Horde as standards")
    assert re.search(r"Calls\(Default->EnemyAbilities\(\)\)\s*\|\|\s*Default->TakesHordeAsMoreOfItsOwn\(\)",
                     code(EMPIRE_MAP)), "the empire map no longer reads the Warlord's Horde as standards"
    assert "more Siege Standard%s at each Reforged from %s" in code(EMPIRE_MAP)
    assert "StandardsPlanted + FMath::Max(0, ContributedCreaturesPerCall)" in code(BOSS_H)


def test_the_banner_a_standard_loads_at_run_time_is_cooked():
    """The coordinating session's condition on ruling U6: a mesh loaded by path at run time is in a cooked folder, or
    the packaged game draws the cylinder. `test_package_game.py` sweeps every path; this names the banner's."""
    path = re.search(r'BannerMeshPath =\s*TEXT\("(/Game/[^".]+)\.', code(STANDARD_CPP))
    assert path, "the Siege Standard no longer names its banner mesh"
    folder = path.group(1).rsplit("/", 1)[0]
    cooked = re.findall(r'^\+DirectoriesToAlwaysCook=\(Path="([^"]+)"\)', DEFAULT_GAME_INI.read_text(encoding="utf-8"),
                        flags=re.MULTILINE)
    assert folder == "/Game/CastleTown/Static_Mesh/Flags"
    assert any(folder == each or folder.startswith(each + "/") for each in cooked), (
        f"the banner's folder {folder} is not cooked, so a packaged game draws the cylinder")
