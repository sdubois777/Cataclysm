"""Everything the game needs of the player's bodies out of Epic's MetaHuman plug-in, as files, in one start of the editor.

    python tools/metahuman_bodies.py --project <a built checkout>/game/Cataclysm.uproject [--folder C:/pc1_shots/bodies]
    python tools/metahuman_bodies.py --project <the same> --only WomanHeavy     # ONE build again; the others' files and numbers stay
    python tools/metahuman_bodies.py --project <the same> --shapes S            # THE ENDS OF THE SLIDERS, into <folder>/shapes, and nothing else
    python tools/metahuman_bodies.py --project <the same> --shapes S --faces ManD,ManE   # ONLY THESE FACES' heads on the five told bodies; nothing else is touched

IT BRINGS, into the folder given (`steps.txt` says after every step what worked, `bodies.json` holds every number):
  textures/       every texture the preview's skin, eye, teeth and lash materials read, as PNG, and `<build>_<part>_colour.png`,
                  the colour as the finished material shows it over the mesh's UVs. FIRST in the run: whether these come out
                  decides whether anybody has to sign in at Epic.
  hair/           the card meshes of every hair that is worn, each level as FBX with its triangles counted, their textures,
                  and `heads/`, each head a hair was made on (`bodies.json`, "hair", "head" names a hair's own)
  <build>/        body, head and both together as FBX, for six builds: man and woman, each lean, athletic and heavy
  mannequin/      the game's own mannequin as FBX, for its rest pose
  look/           pictures: the six in a row from the front, from the side and from the game's camera, and each head

THE SHAPES. Each man has a table of measures (`TARGETS`: chest, waist, hip, upper arm, neck, thigh, across the shoulders, at
the mannequin's height). `shape` finds the plug-in's three shape values that come nearest, reading the measures back from the
plug-in after every try, and `bodies.json` has target, reached and values. The preset's make-up is taken off.
THE WOMEN'S SHAPES ARE TOLD (`TOLD`, `shape_as_told`): Epic's three shape values are fixed and the trunk's girths are pinned in Epic's
own body tool. The search had left them with men's chests.
`--shapes S` makes EVERYTHING THE SLIDERS OF THE PLAYER'S BODY ARE MADE OF, for both sexes and all six faces, in one start of the
editor, into `<folder>/shapes/parts/<Face>/<Shape>_Body.fbx` and `_Head.fbx`: Epic's own thin, normal and heavy person of the plug-in,
each with the tool's body fitted onto it (`EPIC_PEOPLE`, `fitted`), and the told bodies whose differences carry muscle and whose heads
carry the necks (`told_bodies`), each with every face of its sex. Then, outside the editor, `tools/models/player_slider_ends.py`
works the five ends of each sex out of them, point by point, into `<folder>/shapes/<Sex>_ends.npz`.

THE JOINTS are not moved here: the plug-in's length constraints moved nothing on 2026-12-30, and `tools/models/player_bodies.py`
puts every joint on the mannequin's in Blender. For that, `bodies.json` has the mannequin's whole rest pose (`mannequin.rest`:
every bone's parent, place and turn) and `mannequin/SKM_Manny_Simple.fbx` is the same as a file; and every joint of every build
against SKM_Manny_Simple, twice: as the two rest poses stand, and `turned`, with every limb of the build turned the way the
mannequin's points.

IT NEVER SIGNS IN AND NEVER SENDS ANYTHING: `request_auto_rigging` and `request_texture_sources` are not called. NOTHING IS
SAVED INTO THE PROJECT: every asset is made in memory under `/Game/_MetaHumanBodies`; the start refuses when that folder is
already on the disk, and what a step wrote there anyway is deleted after the run and named. The results are Epic's
MetaHuman files: they never go into git, and the folder given must lie outside every repository.

THREE THINGS OF THE ENGINE THAT COST A RUN EACH (2026-12-30):
  - a character keeps the preview material it is opened with, and the default is a grey checker: set it before opening;
  - opening a character copies its collection, and only the copy is assembled: hair goes into get_preview_collection();
  - hair stays where the figure stood when the hair was set up. A groom takes its place in UGroomComponent::InitResources and
    moves on only in its tick, and the world of an editor without a visible viewport does not tick. `refresh_hair` sets it
    up again after every move, for the pictures. WHETHER HAIR LIES ON OUR HEADS is measured where our heads are made
    (`tools/models/player_bodies.py`, "cm from the head it was made on"); a step that counted its points on Epic's figures here
    answered 0 for every hair, right or wrong, and is gone.
THE RUN ENDS ITSELF: after SOFT_LIMIT seconds no further step begins, and at HARD_LIMIT a watchdog that needs neither a tick
nor Python ends the process.
"""

from __future__ import annotations

import faulthandler
import inspect
import json
import math
import os
import pathlib
import sys
import time
import traceback

FOLDER = "CATACLYSM_METAHUMAN_BODIES_FOLDER"
ONLY = "CATACLYSM_METAHUMAN_BODIES_ONLY"   # the builds of `--only`, with commas between them; not set, all six are made
SHAPES = "CATACLYSM_METAHUMAN_BODIES_SHAPES"   # the letter of `--shapes`; set, only what the sliders' ends are made of is made
SEX = "CATACLYSM_METAHUMAN_BODIES_SEX"         # `--sex`: Man or Woman; set, the shapes called S are made of that sex alone
ONLY_FACES = "CATACLYSM_METAHUMAN_BODIES_FACES"   # `--faces`, with commas between them; set, only those faces' five told bodies are made
ENGINE = "CATACLYSM_METAHUMAN_BODIES_ENGINE"   # the engine's root, for Epic's own people of the plug-in (EPIC_BODIES, ARCHETYPE)
LOOKS = "CATACLYSM_METAHUMAN_BODIES_LOOKS"     # `--looks`: one of LOOKS_OF; set, only the skins of the faces are made
PLUGINS = ("MetaHumanCharacter", "GeometryScripting")
OWN = "_MetaHumanBodies"
ROOT = f"/Game/{OWN}"
MANNEQUIN = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
PRESETS = "/MetaHumanCharacter/Optional/Presets"
#: name: (the preset whose face it wears, then where the search for its shape starts: masculine 0 .. feminine 1, fat, muscle;
#: each a share of the plug-in's range). The starts are read off the six bodies of the run of 2026-12-30, 17:00. The faces were
#: chosen from the presets' own small pictures: three men and three women who differ, weathered, broad or thin, none young.
BUILDS = {"ManLean": ("Lorenzo", 0.03, 0.15, 0.62), "ManAthletic": ("Bruce", 0.10, 0.20, 0.80), "ManHeavy": ("Jorge", 0.10, 0.45, 0.87),
          "WomanLean": ("Jelena",), "WomanAthletic": ("Ada",), "WomanHeavy": ("Tuya",)}   # their shapes are told (TOLD); Grace looked too old (the owner's side, 2026-12-30)
SHAPE = ("Masculine/Feminine", "Fat", "Muscularity")
#: What each build has to measure, in cm at the mannequin's height: the coordinating session's table of 2026-12-30.
#: Lightness and redness of the skin. The redness was 0.45 until the first sheet, on which the coordinator found every body too pink.
SKIN = (0.35, 0.30)
MEASURED = ("Chest", "Waist", "Hip", "Bicep", "Neck", "Thigh", "Across Shoulder")
TARGETS = {"ManLean": (94, 76, 93, 32, 38, 54, 37), "ManAthletic": (106, 81, 101, 36, 41, 59, 39), "ManHeavy": (122, 105, 115, 42, 44, 68, 42)}
DOUBLE = ("Waist", "Bicep")            # these two count double in the search
#: THE WOMEN'S SHAPES ARE TOLD, NOT SEARCHED. The owner, 2026-12-30, 21:21, of the three found by the search: "Like hunched monkey
#: shoulders, weird buldging at the top of the torso, small breasts. They don't look feminine I guess?" The search was free to move
#: Epic's Masculine/Feminine slider, because its table held seven girths and nothing else, and left the women at 0.21, 0.31 and 0.50 of
#: it: a man's chest. So for these builds the slider is FIXED (the first value here, a share of its range like the starts in BUILDS) and
#: the girths are pinned as constraints of Epic's own body tool, in cm at the mannequin's height, as a person pins them in its editor.
#: Shoulders follow the slider. EPIC'S MUSCULARITY AND FAT ARE FIXED AS WELL (shares of their ranges): left free with the girths pinned,
#: the tool answered a little under the middle of both for all three, so none had a muscle and the heavy one had a slim woman's neck,
#: forearms and calves. The owner, 22:19: "Have you noticed the women all have the same size arms/legs/necks? Doesn't make a lot of
#: sense". The numbers are the coordinator's of that evening: the eye decides, not the number.
TOLD = {"WomanLean": {"Masculine/Feminine": 0.85, "Fat": 0.30, "Muscularity": 0.50, "Chest": 92, "Underbust": 77, "Waist": 66, "Hip": 94},
        "WomanAthletic": {"Masculine/Feminine": 0.85, "Fat": 0.36, "Muscularity": 0.80, "Chest": 97, "Underbust": 82, "Waist": 72, "Hip": 101},
        "WomanHeavy": {"Masculine/Feminine": 0.85, "Fat": 0.64, "Muscularity": 0.65, "Chest": 111, "Underbust": 97, "Waist": 94, "Hip": 117}}
#: THE FACES a character's look holds, and Epic's preset of each. SLIDER_FACES is the face of each sex on whose character the BODIES
#: of the sliders are made; every face of a sex gets its own heads.
FIRST_FACES = {"ManA": "Lorenzo", "ManB": "Bruce", "ManC": "Jorge", "WomanA": "Jelena", "WomanB": "Ada", "WomanC": "Tuya"}
SLIDER_FACES = {"Man": "ManB", "Woman": "WomanB"}
#: THE OTHER 23 READY-MADE PEOPLE OF EPIC'S TOOL, which become faces to pick from as well. The owner, 2026-12-31, on a sheet of
#: every hairstyle on one man and one woman: "I guess we probably need different noses and eyes as well huh? otherwise they all just
#: look like the same person with a different haircut or skin tone", and then: "oh, if they have more faces we can just use those".
#: The letters are the coordinator's; a save holds them. `--faces` makes the parts of the ones named, in portions, because a run of
#: the editor ends itself after SOFT_LIMIT seconds and a face's five told bodies take about 20 (measured 2026-12-31: 48 parts in 185 s).
MORE_FACES = {"ManD": "Aoi", "ManE": "Bo", "ManF": "Cameron", "ManG": "Dominic", "ManH": "Isaiah", "ManI": "Kelvin", "ManJ": "Mateo", "ManK": "Mikel",
              "ManL": "Omari", "ManM": "Orlando", "ManN": "Trey", "ManO": "Victor", "ManP": "Walter",
              "WomanD": "Aera", "WomanE": "Asha", "WomanF": "Celeste", "WomanG": "Etta", "WomanH": "Grace", "WomanI": "Lani", "WomanJ": "Sook-ja",
              "WomanK": "Sunita", "WomanL": "Vivian", "WomanM": "Zuri"}
#: EVERY FACE OF A LOOK, the lists of `CataclysmCharacterLook.cpp`: the six that stood first, each of which is also one of the six
#: builds and has its skin's pictures from there, and the 23 that came after.
FACES = {**FIRST_FACES, **MORE_FACES}
#: The plug-ins whose own pictures a face's skin names and does not write (`own_pictures`): the looks' import takes our copies of them.
EPICS_OWN = ("/MetaHumanCharacter/", "/MetaHumanCrowd/")
#: THE SHAPES CALLED S: WHAT THE ENDS OF THE SLIDERS ARE MADE OF. The owner, 2026-12-30, 22:47: "Let's just do the sliders". The game
#: mixes five bodies of a sex point by point (figure = Middle + w x (its end - Middle) + m x (its end - Middle)).
#: UNTIL 2026-12-31 EACH OF THE TEN WAS A LIST OF GIRTHS TOLD TO EPIC'S BODY TOOL. Whatever their values, told girths give this tool's
#: own rib cage, too wide and too flat: width over depth 1.4 to 1.6 for women, where Epic's own ready-made people have 1.18 to 1.29.
#: The owner, 2026-12-30, 23:26: "now their ribs are way too wide? it's weird, especially on the skinnier ones. Maybe look up full body
#: measurements instead so we get this looking correct". THE WAY THAT IS DECIDED (the coordinator, 2026-12-31): thin, normal and heavy
#: ARE Epic's own tall people of the plug-in (EPIC_PEOPLE), and MUSCLE IS A DIFFERENCE OF TWO TOLD BODIES laid on top; the sums are in
#: `tools/models/player_slider_ends.py`. What is told here are the bodies those differences are taken of, and whose heads carry the
#: necks: for each sex Base, thin and heavy are told what the tool itself measured on Epic's middle, thin and heavy person at 180.5 cm
#: (heavy: 0.2 of the middle and 0.8 of the heavy one), so the tool's Base is as near Epic's middle person as telling gets, and `high`
#: and `low` differ from Base only in what muscle changes (MUSCLE). A man's underbust is left to the tool (None), and his necks are
#: told lower than measured (40 at the Base): told as measured they came out 5 cm over on the mesh.
SLIDER_TITLES = ("Masculine/Feminine", "Fat", "Muscularity", "Chest", "Underbust", "Waist", "High Hip", "Hip", "Neck", "Bicep", "Elbow", "Forearm", "Wrist",
                 "Hand Circumference", "Thigh", "Knee", "Calf")
TOLD_PEOPLE = {sex: {name: {title: value for title, value in zip(SLIDER_TITLES, values, strict=True) if value is not None} for name, values in people.items()}
               for sex, people in {
    "Man": {"Base": (0.835, 0.3182, 0.4181, 105.97, None, 81.01, 83.4, 94.32, 40.0, 33.25, 27.13, 29.86, 16.99, 20.08, 53.23, 33.21, 39.38),
            "thin": (0.73, 0.2455, 0.2931, 89.02, None, 71.29, 78.96, 87.56, 37.0, 26.64, 23.36, 24.1, 16.85, 20.89, 48.16, 31.88, 33.88),
            "heavy": (0.873, 0.4302, 0.3854, 118.13, None, 105.122, 111.088, 116.352, 42.5, 40.882, 30.13, 31.148, 17.79, 20.744, 66.326, 40.282, 44.748)},
    "Woman": {"Base": (0.8425, 0.3709, 0.4784, 98.41, 82.52, 70.58, 88.31, 101.92, 36.43, 28.26, 22.56, 24.72, 13.96, 20.31, 56.33, 31.96, 36.7),
              "thin": (0.585, 0.3909, 0.4353, 83.84, 71.83, 61.37, 78.5, 90.97, 32.29, 23.89, 21.89, 21.63, 13.66, 19.55, 50.33, 30.82, 33.21),
              "heavy": (0.8385, 0.608, 0.5784, 116.826, 100.456, 96.148, 117.382, 124.832, 36.358, 37.468, 26.984, 28.264, 16.176, 21.054, 69.682, 40.416,
                        44.244)}}.items()}
#: WHAT MUSCLE CHANGES: `high` and `low` are the Base with Epic's Muscularity SET to the second value (a share of its range) and every
#: other value ADDED (Fat, the first, a share; the girths cm; None: the tool's own). The coordinator's table of 2026-12-31.
MUSCLE = {sex: {end: {title: value for title, value in zip(SLIDER_TITLES[1:], values, strict=True) if value is not None} for end, values in ends.items()}
          for sex, ends in {
    "Man": {"high": (-0.05, 0.97, 15.0, None, 4.0, 4.0, 5.0, 3.5, 9.5, 4.0, 5.5, 1.4, 1.1, 8.0, 2.0, 5.5),
            "low": (0.05, 0.2, -6.5, None, 0.5, 0.0, -1.0, -2.5, -4.8, -2.0, -3.0, -0.8, -0.6, -3.5, -1.0, -3.0)},
    "Woman": {"high": (-0.05, 0.97, 8.0, 3.0, 2.0, 3.0, 4.5, 2.2, 5.5, 2.2, 3.2, 0.7, 0.6, 5.0, 1.5, 3.6),
              "low": (0.05, 0.18, -1.0, -0.5, 0.8, 0.3, -0.3, -1.4, -2.2, -1.2, -1.8, -0.5, -0.4, -1.8, -0.5, -2.2)}}.items()}
#: A WOMAN'S THIN AND NORMAL BODY CARRY A LITTLE MORE BUST, a difference of two told bodies again: the name of the told body with more
#: bust, the told body it is made of, and the cm its chest is told wider. The owner, 2026-12-30, of the first women: "small breasts.
#: They don't look feminine I guess?"
MORE_BUST = {"thin_b": ("thin", 7.0), "Base_b": ("Base", 5.0)}
FIVE = ("Base", "high", "low", "thin", "heavy")       # the told bodies every face of a sex gets a head on
#: EPIC'S OWN PEOPLE of one height, by the name of the part made of each and the end of the file's name (`f_tal_unw.dna`, a woman, tall,
#: underweight), in the plug-in's folder EPIC_BODIES under the engine's root. Each file holds body AND head as one mesh (54,412 points),
#: which `get_mesh_for_body_conforming_from_dna` refuses; so its points are read OUTSIDE the editor (`points_of_dna`), written beside the
#: results as numbers, and inside brought into the engine's axes by the ARCHETYPE, which the tool reads itself (`fitted`).
#: THEY ARE PLUG-IN CONTENT: read at run time from the engine's folder, never copied into git, and no test holds a coordinate of them.
EPIC_PEOPLE = {"Epic_thin": "tal_unw", "Epic_normal": "tal_nrw", "Epic_heavy": "tal_ovw"}
EPIC_BODIES = "Engine/Plugins/MetaHuman/MetaHumanCharacter/Content/Optional/Body/FixedCompatibility"
ARCHETYPE = "Engine/Plugins/MetaHuman/MetaHumanCoreTechLib/Content/ArchetypeDNA/SKM_Body.dna"
POINTS = "epic_points"                 # the folder beside the results that holds those points while the editor runs
AXES_APART = 0.05                      # cm the archetype read outside may lie from the one the tool gives, with the axes found
LETTERS = ("S",)
#: WHAT `--looks` MAKES, into `<folder>/looks`. THE SKIN TONE IS EPIC'S: a place (u, v) in the field of its own skin model, which the
#: plug-in turns into the face's colour picture AND into six numbers (`rbias` .. `bgain`) that bring the body's one picture to the same
#: tone (`FMetaHumanCharacterBodyTextureUtils::UpdateBodySkinTone`). So face and body are one tone by Epic's own function, and nothing
#: of it is ours. "survey" asks the six numbers over the whole field on one face and draws nothing; "skins" draws each face's colour
#: picture in every tone of TONES and writes the numbers beside it. "hair" is a trial and makes nothing the game reads: Epic's own card
#: mesh in Epic's card material as it is and in our copy of it with a hair's own colour, against a hard sun and with it, and one
#: hair in every colour of HAIR_COLOURS (`hair_check`).
LOOKS_OF = ("survey", "skins", "hair", "people", "grooms")
#: `--looks grooms`: the folders of Epic's bindings whose grooms are written as card meshes, and how long one run goes on writing
#: before it leaves the rest to the next (a run of the editor is ten minutes at most, and a groom written before is left alone).
GROOM_KINDS, GROOMS_SECONDS = ("Hair", "Beards", "Mustaches"), 300.0
#: Where a groom's own files lie, its picture for the skin under it among them (`<groom>_baked`), and how wide that picture is
#: written for the game: Epic's is 4096 wide and a copy of it is 33 MB in our project, for one hairstyle of 38.
GROOM_ASSETS, PAINT_WIDE = "/MetaHumanCharacter/Optional/Grooms/GroomAssets", 1024
#: The six numbers of a tone, on the body's material and on the head's alike.
TONE_VALUES = ("rbias", "gbias", "bbias", "rgain", "ggain", "bgain")
#: THE EIGHT SKIN TONES a character's look holds (`CataclysmCharacterLook.cpp`), from very pale to very dark, each a place in Epic's
#: field. THE SURVEY OF 2026-12-31 (`looks/survey.json`): u runs from the palest skin (0) to the darkest (1) in even steps, v from a
#: yellower tone (0) to a pinker one (1), a small step; below u 0.5 the body wears Epic's first picture and from there its second.
#: The first eight were spread evenly over u, and the film of 2026-12-31 (take 4, the game's sun and its fixed exposure) could not
#: tell the three palest apart (173, 175, 168 of 255 on the cheek); take 5's eight stood at 171, 167, 158, 131, 114, 106, 94, 72,
#: three pale ones within 13 and then a step of 27. THE EIGHT ARE NOW EVEN STEPS OF THE CHEEK'S BRIGHTNESS IN THE GAME'S SUN, about
#: 14 of 255 each, from the palest (kept, 171: players want a really pale person) to the darkest (kept, 72): 171, 157, 143, 129,
#: 115, 101, 87, 72. Each u is solved from take 5's eight cheeks laid against the field's numbers of the survey (a curve of the
#: second degree through the logarithm of each channel's number, at most 2.3 of 255 off any of the eight). v is a judgement: they
#: take turns between warm and cool, and the third is the coolest the field has, a light olive.
TONES = {"Tone1": (0.21, 0.85), "Tone2": (0.33, 0.60), "Tone3": (0.45, 1.00), "Tone4": (0.55, 0.25), "Tone5": (0.66, 0.55), "Tone6": (0.75, 0.25),
         "Tone7": (0.85, 0.60), "Tone8": (0.96, 0.40)}
#: THE TWELVE HAIR COLOURS a character's look holds: Epic's three numbers of a hair (Melanin from white 0 to black 1, Redness from ash
#: 0 to red 1, WhiteAmount the share of white hairs) and Scatter, how much of its own colour a hair shows in light that falls on it
#: (`generate_player_looks.cards_material`; Epic's own advice for the engine's hair shading is near 0 for black hair and up to 1
#: for blond). Cards, the paint under them, brows and beard all take them. CHOSEN ON THE TRIAL'S FIELD of 2026-12-31
#: (`looks/hair_check_field.jpg`, Melanin against Scatter): at Scatter 0.08 the row runs from ash blond to black as hair does; above
#: 0.2 dark hair turns red, and at 1 black hair is crimson. A judgement, then looked at in the game's two lights; not derived.
#: THE LADDER FROM BLACK TO BLOND WAS UNEVEN in the film of the lists (take 5, 2026-12-31; the lit side's red of 255): 19, 21, 28,
#: 42, 63, 84, 137, the three darkest one black and nothing between dark blond and blond. It is now meant as 20, 32, 45, 62, 82,
#: 104, 137, each about a third lighter than the one before: every step between Black and Blond lies between two of take 5's
#: places, as far along as its brightness lies between theirs. RED WAS A SECOND DARK AUBURN (56, 23, 16) and is meant as a copper
#: (about 150, 72, 38): lighter and with far more of its own colour in the light. Both are solved from take 5, not yet filmed.
#: `CataclysmPlayerFigure.cpp` holds the same table, and a test holds the two equal.
HAIR_COLOURS = {"Black": (1.0, 0.0, 0.0, 0.04), "SoftBlack": (0.83, 0.15, 0.0, 0.1), "DarkBrown": (0.72, 0.32, 0.0, 0.15), "Brown": (0.61, 0.44, 0.0, 0.19),
                "LightBrown": (0.47, 0.63, 0.0, 0.2), "DarkBlond": (0.4, 0.76, 0.0, 0.24), "Blond": (0.3, 0.95, 0.0, 0.3), "Platinum": (0.15, 0.7, 0.0, 0.42),
                "Auburn": (0.83, 0.8, 0.0, 0.11), "Red": (0.58, 1.0, 0.0, 0.42), "GreyMixed": (0.8, 0.1, 0.55, 0.1), "White": (0.05, 0.0, 1.0, 0.5)}
#: The trial of `--looks hair`: the hair laid side by side as Epic's mesh and as ours (its groom, the level of Epic's that is our
#: finest, our mesh in the project), the colour it is seen in, and the hair every colour is seen on.
HAIR_TRIAL = ("Hair_S_CurlyFade", 1, "/Game/PlayerBodies/ManAthletic/SKM_ManAthletic_Hair", (0.62, 0.30, 0.0), "Hair_M_BobStraight")
GROOM_ASSETS = "/MetaHumanCharacter/Optional/Grooms/GroomAssets"
#: The trial's field of hair: (Melanin, Scatter, Redness) of each picture `field_...`.
HAIR_FIELD = tuple((melanin, scatter, 0.3) for scatter in (0.08, 0.2, 0.4, 0.7) for melanin in (0.3, 0.5, 0.7, 0.85, 0.95, 1.0)) + tuple(
    (melanin, scatter, redness) for redness in (0.7, 1.0) for scatter in (0.2, 0.4) for melanin in (0.3, 0.5, 0.7, 0.85))
IRIS_PICTURE = "/MetaHumanCharacter/Lookdev_UHM/Eye/Textures/T_iris_color_picker"
#: The field's places the survey asks: u across, v up.
FIELD = (tuple(step / 8 for step in range(9)), (0.0, 0.25, 0.5, 0.75, 1.0))
#: The card material for skeletal meshes and its parent, whose values the survey writes down (`crowd_hair`).
CROWD_HAIR = ("/MetaHumanCrowd/Materials/MI_Hair_Cards_Actor", "/MetaHumanCrowd/Materials/MI_Hair_Helmet_Actor")
TOLERANCE = 3.0                        # cm a measure may be off before the record names it
HEIGHT = 180.5                         # cm, when the mannequin could not be measured
SHAPE_SECONDS, SHAPE_TRIES = 60.0, 18  # the search: seconds for all six together, tries for one
PROBE, REACH = 0.04, 0.3               # shares of the range: how far a value is moved to learn its slope, and the longest step
#: The joints the owner's movements depend on, and how near each has to be, in cm.
KEY_JOINTS = ("upperarm_l", "lowerarm_l", "hand_l", "thigh_l", "calf_l", "foot_l", "head")
NEAR_ENOUGH = 2.0
GROOMS = "/MetaHumanCharacter/Optional/Grooms/Bindings"
SLOTS = {"Hair": "Hair", "Beard": "Beards", "Mustache": "Mustaches"}
#: EVERY PERSON HAS THEIR OWN HAIR, and each of these has a picture Epic's skin paints on the scalp under it (`Hair_S_SlickBack`, worn
#: before, has none: sky showed between the cards). The order of 2026-12-30. A buzz cut is that picture alone: it has no cards.
HAIR = {"ManLean": {"Hair": "WI_Hair_S_PulledBack"}, "ManAthletic": {"Hair": "WI_Hair_S_CurlyFade"},
        "ManHeavy": {"Hair": "WI_Hair_S_BuzzCut", "Beard": "WI_Beard_L_Full", "Mustache": "WI_Mustache_L_Full"},
        "WomanLean": {"Hair": "WI_Hair_M_BobStraight"}, "WomanAthletic": {"Hair": "WI_Hair_S_Updo"}, "WomanHeavy": {"Hair": "WI_Hair_M_TwistedBraids"}}
BARE = ("Beard", "Mustache", "Outfits")     # slots that are emptied unless HAIR names them
SOFT_LIMIT, HARD_LIMIT = 440.0, 480.0  # seconds from the script's start: no new step, and the end of the process
STEP_LIMIT = 60.0                      # seconds a step may go on over several ticks before the next one begins
TICKING = 20.0                         # seconds the editor ticks so that the hair's bindings are built
PICTURE_TICKS = 14                     # how often the camera looks before a picture is written
FLOOR_GOAL, FACE_GOAL = 70.0, 110.0    # how bright the floor (game's view) and a face (near) are made, of 255
BIG = 50000.0
WHITE, COLD = (1.0, 0.96, 0.9), (0.55, 0.7, 1.0)

try:
    import unreal
except ImportError:
    unreal = None


# ------------------------------------------------------------------------------------------------ sums, without the engine


def solve(rows: list[list[float]], right: list[float]) -> list[float]:
    """A small set of linear equations, by elimination with the largest pivot."""
    size = len(right)
    table = [list(row) + [value] for row, value in zip(rows, right, strict=True)]
    for column in range(size):
        best = max(range(column, size), key=lambda row: abs(table[row][column]))
        table[column], table[best] = table[best], table[column]
        for row in range(size):
            if row != column:
                share = table[row][column] / table[column][column]
                table[row] = [a - share * b for a, b in zip(table[row], table[column], strict=True)]
    return [table[row][size] / table[row][row] for row in range(size)]


def next_step(slopes: list[list[float]], miss: list[float], damping: float = 0.05) -> list[float]:
    """The change that makes the misses smallest. The damping (a share of each value's own weight) shortens the step, and a
    value that moves nothing stays where it is."""
    size = len(slopes[0])
    square = [[sum(row[a] * row[b] for row in slopes) * (1.0 + damping if a == b else 1.0) + (1e-9 if a == b else 0.0) for b in range(size)]
              for a in range(size)]
    return solve(square, [-sum(row[a] * value for row, value in zip(slopes, miss, strict=True)) for a in range(size)])


def nearest(target, counts, start, go_on=lambda: True, tries: int = SHAPE_TRIES):
    """The search for the values (each 0 .. 1) whose measures come nearest to `target`. It yields the values to try and is sent
    what they measure; it returns (the best values, what they measured, how many were tried).

    Slopes once, by moving each value alone; then steps with them (Levenberg and Marquardt), the slopes corrected by what each
    step really did (Broyden). `counts` weighs the measures. `go_on` is asked before every further try; the start is always tried.
    """
    roots = [math.sqrt(count) for count in counts]

    def miss(reached):
        return [root * (now - wish) for root, now, wish in zip(roots, reached, target, strict=True)]

    def size(values):
        return sum(value * value for value in values)

    at = [min(1.0, max(0.0, value)) for value in start]
    reached = yield tuple(at)
    value, used = miss(reached), 1
    best = (size(value), tuple(at), list(reached))
    slopes, damping, failed = None, 0.01, 0
    while used < tries and damping < 1e4 and go_on():
        if slopes is None:
            if used + len(at) > tries:
                break
            columns = []
            for number in range(len(at)):
                step = -PROBE if at[number] > 0.5 else PROBE
                probe = [*at]
                probe[number] += step
                seen = yield tuple(probe)
                moved, used = miss(seen), used + 1
                columns.append([(b - a) / step for a, b in zip(value, moved, strict=True)])
                if size(moved) < best[0]:
                    best = (size(moved), tuple(probe), list(seen))
            slopes = [list(row) for row in zip(*columns, strict=True)]
            continue
        held = set()                # values at an end of their range that the step would push over it
        while True:
            change = next_step([[0.0 if number in held else slope for number, slope in enumerate(row)] for row in slopes], value, damping)
            over = {number for number, step in enumerate(change) if number not in held and ((at[number] <= 0.0 and step < 0) or (at[number] >= 1.0 and step > 0))}
            if not over:
                break
            held |= over
        new = [min(1.0, max(0.0, a + max(-REACH, min(REACH, step)))) for a, step in zip(at, change, strict=True)]
        change = [b - a for a, b in zip(at, new, strict=True)]
        length = sum(step * step for step in change)
        if length < 1e-6:           # under a thousandth of the range: nothing nearer is to be had from here
            break
        seen = yield tuple(new)
        after, used = miss(seen), used + 1
        for row, before, now in zip(slopes, value, after, strict=True):
            error = (now - before - sum(slope * step for slope, step in zip(row, change, strict=True))) / length
            for number, step in enumerate(change):
                row[number] += error * step
        if size(after) < size(value):
            at, value, damping, failed = new, after, max(damping / 5.0, 1e-4), 0
            if size(after) < best[0]:
                best = (size(after), tuple(new), list(seen))
        else:
            damping, failed = damping * 10.0, failed + 1
            if failed == 2:         # the slopes are another place's: each value alone once more
                slopes = None
    return best[1], best[2], used


def apart(a, b) -> float:
    return math.dist(a, b)


def sex_of(face: str) -> str:
    return "Man" if face.startswith("Man") else "Woman"


def told_bodies(sex: str) -> dict:
    """{name: what Epic's body tool is told} for every told body of a sex, in the order they are made: Base, high, low, thin, heavy and,
    for a woman, thin_b and Base_b."""
    people = TOLD_PEOPLE[sex]
    told = {"Base": dict(people["Base"])}
    for end, change in MUSCLE[sex].items():
        told[end] = {title: change[title] if title == "Muscularity" else round(value + change.get(title, 0.0), 4) for title, value in people["Base"].items()}
    told.update(thin=dict(people["thin"]), heavy=dict(people["heavy"]))
    if sex == "Woman":
        for name, (of, more) in MORE_BUST.items():
            told[name] = {**told[of], "Chest": round(told[of]["Chest"] + more, 4)}
    return told


def slider_plan(sex: str = "", faces: tuple = ()) -> list:
    """What `--shapes S` makes, in its order: (the character's key, its face, the shapes made on it one after another). The sex's own
    face (SLIDER_FACES) carries the five told bodies, then on a character of its own the bodies with more bust, then on a third Epic's
    three people; each other face carries the five told bodies, for their heads. A CHARACTER OF ITS OWN for each kind, as in the runs
    whose results were laid before the owner: whether the tool's answer depends on what it was told before has not been measured.
    WITH `faces` (`--faces`) it is those faces alone, each with the five told bodies, in the order given: the heads of faces that
    are added to bodies which stand."""
    if faces:
        return [(face, face, FIVE) for face in faces]
    plan = []
    for one in SLIDER_FACES:
        if sex and one != sex:
            continue
        own = SLIDER_FACES[one]
        plan.append((own, own, FIVE))
        if one == "Woman":
            plan.append((f"{own}_bust", own, tuple(MORE_BUST)))
        plan.append((f"{own}_Epic", own, tuple(EPIC_PEOPLE)))
        plan += [(face, face, FIVE) for face in FIRST_FACES if sex_of(face) == one and face != own]
    return plan


def epic_file(sex: str, shape: str) -> str:
    """The name, without its ending, of Epic's file a part of EPIC_PEOPLE is made of."""
    return f"{'m' if sex == 'Man' else 'f'}_{EPIC_PEOPLE[shape]}"


def points_of_dna(path: pathlib.Path):
    """The points of the first mesh in one of Epic's body files (.dna) as an (N, 3) array of numbers, in the file's own axes.

    The file is read as numbers only: a mesh's places are three arrays of equal length one after another (x, y, z), each led by its
    count, big-endian. The first such run of 8,000 points or more is the finest level's places; the next of the same length are its
    normals. Outside the editor only: it needs numpy."""
    import numpy as np

    data, found = path.read_bytes(), []
    for shift in range(4):
        words = np.frombuffer(data[shift:shift + (len(data) - shift) // 4 * 4], ">u4")
        reals = words.view(">f4")
        for at in np.flatnonzero((words >= 8000) & (words < 200000)):
            count = int(words[at])
            if at + 3 * count + 2 < len(words) and words[at + 1 + count] == count and words[at + 2 + 2 * count] == count:
                xyz = np.stack([reals[at + 1 + axis * (count + 1):at + 1 + axis * (count + 1) + count] for axis in range(3)], axis=1)
                if np.isfinite(xyz).all() and np.abs(xyz).max() < 1000:
                    found.append((shift + 4 * int(at), xyz))
    if not found:
        raise ValueError(f"{path} holds no mesh of 8,000 points or more")
    return min(found, key=lambda one: one[0])[1].astype("<f4")


def turned(ours: dict, theirs: dict, parents: dict) -> dict:
    """Our joints with every limb turned the way theirs points: their directions, our lengths, from our topmost joint on."""
    found = {}

    def place(joint):
        if joint not in found:
            above = parents.get(joint)
            if above not in ours:
                found[joint] = ours[joint]
            else:
                start, long = place(above), apart(theirs[joint], theirs[above])
                share = apart(ours[joint], ours[above]) / long if long > 1e-3 else 0.0
                found[joint] = tuple(s + share * (t - u) for s, t, u in zip(start, theirs[joint], theirs[above], strict=True))
        return found[joint]

    for joint in ours:
        place(joint)
    return found


# ------------------------------------------------------------------------------------------------ inside the editor


class Bodies:
    def __init__(self, folder: pathlib.Path, only: tuple = (), shapes: tuple = (), sex: str = "", looks: str = "", faces: tuple = ()) -> None:
        self.folder, self.steps = folder, []
        self.faces = tuple(faces)                       # `--faces`: of the shapes called S, these faces' five told bodies and nothing else
        self.looks = looks                              # one of LOOKS_OF: the faces' skins and nothing else (`run_looks`)
        # WITH `shapes` the parts of the sliders' ends are made (`run_sliders`) and nothing else; with `sex`, those of one sex.
        self.shapes, self.sex = tuple(shapes), sex
        self.order = [name for name in BUILDS if not only or name in only]
        # ONE BUILD AGAIN keeps what the last whole run wrote of the others: their numbers stay in the record as they were.
        before = folder / "bodies.json"
        self.before = json.loads(before.read_text(encoding="utf-8")) if (only or sex) and before.is_file() else {}
        self.sub = self.ruler = self.manny = None
        self.characters, self.placed, self.bodies = {}, {}, {}
        self.files = {}                                 # a texture's path in the engine: the file it was written to
        self.numbers = {"builds": {}, "textures": {}, "hair": {}}
        self.ticked, self.ticks = 0.0, 0                # seconds and number of the editor's ticks so far
        self.shape_took = 0.0                           # seconds the search for the shapes has taken so far
        self.bias = {"game": 0.0, "near": 0.0}          # exposure, in stops, measured by light_to()
        self.axes = None                                # (cm off, order, signs) of the axes of Epic's files in the engine's, found by fitted()

    # ------------------------------------------------------------------------------------------------ the record

    def step(self, name: str, work) -> bool:
        try:
            self.steps.append({"step": name, "result": "worked", "note": str(work() or "")})
        except Exception as error:  # noqa: BLE001 - every step stands alone, and its failure is the finding
            last = traceback.format_exc().strip().splitlines()[-6:]
            self.steps.append({"step": name, "result": "failed", "note": f"{type(error).__name__}: {error}", "trace": last})
        done = self.steps[-1]
        unreal.log(f"BODIES STEP {len(self.steps)}: {name}: {done['result']}: {done['note']}")
        (self.folder / "steps.json").write_text(json.dumps(self.steps, indent=1), encoding="utf-8")
        (self.folder / "steps.txt").write_text("".join(
            f"{number}. {entry['step']}: {entry['result'].upper()}\n   {entry['note']}\n"
            + "".join(f"      {line}\n" for line in entry.get("trace", []))
            for number, entry in enumerate(self.steps, 1)), encoding="utf-8")
        (self.folder / "bodies.json").write_text(json.dumps(self.record(), indent=1, default=str), encoding="utf-8")
        return done["result"] == "worked"

    def record(self) -> dict:
        """Every number of this run, laid over those of the run before when only some builds are made again."""
        files = list(self.files.values())
        if not self.before:
            return {**self.numbers, "files": files}
        new = {entry["file"] for entry in files}
        said = {**self.before, **self.numbers, "files": [entry for entry in self.before.get("files", []) if entry["file"] not in new] + files}
        for part in ("builds", "textures", "hair", "ranges"):
            if part in self.before or part in self.numbers:
                said[part] = {**self.before.get(part, {}), **self.numbers.get(part, {})}
        return said

    def do(self, name: str, work, limit: float = STEP_LIMIT):
        """One step, over as many ticks as it needs: `work` returns its note, or a generator that yields once a tick.

        Use it as `yield from self.do(...)`. A step over its limit is given up and written down; the run goes on.
        """
        outcome, error, began = None, None, time.monotonic()
        try:
            outcome = work()
            if inspect.isgenerator(outcome):
                going = outcome
                while True:
                    try:
                        next(going)
                    except StopIteration as done:
                        outcome = done.value
                        break
                    if time.monotonic() - began > limit:
                        going.close()
                        raise TimeoutError(f"given up after {limit:.0f} s, the run goes on")
                    yield
        except Exception as problem:  # noqa: BLE001 - step() writes it down
            error = problem

        def result():
            if error is not None:
                raise error
            return outcome

        worked = self.step(name, result)
        yield
        return worked

    # ------------------------------------------------------------------------------------------------ the characters

    def begin(self) -> str:
        self.sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
        for name in ("skins", "textures") if self.looks else [f"parts/{face}" for _, face, _ in slider_plan(self.sex, self.faces)] if self.shapes else ("textures", "hair", "look", "mannequin", *BUILDS):
            (self.folder / name).mkdir(parents=True, exist_ok=True)
        unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([GROOMS, PRESETS], True)
        return f"engine {unreal.SystemLibrary.get_engine_version()}"

    def a_character(self, name: str) -> str:
        head = FACES[name.split('_')[0]] if name.split('_')[0] in FACES else BUILDS[name][0]      # a character of the sliders is named by its face
        preset = unreal.load_asset(f"{PRESETS}/{head}")
        made = unreal.AssetToolsHelpers.get_asset_tools().duplicate_asset(f"MHC_{name}", ROOT, preset) if preset else None
        if not made:
            raise RuntimeError(f"the preset {head} could not be copied")
        # BOTH BEFORE OPENING: the editing data and its materials are made from what the character says at that moment.
        made.set_editor_property("preview_material_type", unreal.MetaHumanCharacterSkinPreviewMaterial.EDITABLE)
        view = made.get_editor_property("viewport_settings")
        view.set_editor_property("always_use_hair_cards", True)
        made.set_editor_property("viewport_settings", view)
        if not self.sub.try_add_object_to_edit(made):
            raise RuntimeError("the character could not be opened for editing")
        self.characters[name] = made
        self.numbers["builds"][name] = {"face": head}
        return (f"the face of {head}; high-resolution textures in the preset: {made.get_editor_property('has_high_resolution_textures')}, "
                f"fixed body: {made.get_editor_property('fixed_body_type')}")

    def skin(self, name: str) -> str:
        character = self.characters[name]
        settings = character.skin_settings
        tone = settings.skin
        tone.u, tone.v = SKIN
        tone.show_top_underwear = name.startswith("Woman")
        settings.skin = tone
        self.sub.commit_skin_settings(character, settings)
        return f"skin tone set from the plug-in's own model on this machine (lightness {SKIN[0]}, redness {SKIN[1]})"

    def no_make_up(self, name: str) -> str:
        """Foundation, eye shadow, blush and lip colour of the preset off: these are people who fight."""
        character = self.characters[name]
        settings = character.get_editor_property("makeup_settings")
        foundation, had = settings.foundation, []
        if foundation.apply_foundation:
            had.append("foundation")
        foundation.apply_foundation = False
        settings.foundation = foundation
        for part, kind in (("eyes", unreal.MetaHumanCharacterEyeMakeupType), ("blush", unreal.MetaHumanCharacterBlushMakeupType),
                           ("lips", unreal.MetaHumanCharacterLipsMakeupType)):
            one = getattr(settings, part)
            if one.type != kind.NONE:
                had.append(f"{part}: {one.type}")
            one.type = kind.NONE
            setattr(settings, part, one)
        self.sub.commit_makeup_settings(character, settings)
        return f"the preset wore: {had or 'none'}; now none"

    def hair(self, name: str) -> str:
        """Into the PREVIEW collection: opening the character copied its own one, and only the copy is assembled."""
        character = self.characters[name]
        collection = self.sub.get_preview_collection(character)
        if not collection:
            raise RuntimeError("the open character has no preview collection")
        worn, said = collection.default_instance, []
        for slot in BARE:
            if slot not in HAIR[name]:
                worn.set_single_slot_selection(slot, unreal.MetaHumanPaletteItemKey())      # an empty key empties the slot
        for slot, wish in HAIR[name].items():
            item = unreal.load_asset(f"{GROOMS}/{SLOTS[slot]}/{wish}")
            if not item:
                raise RuntimeError(f"{wish} could not be loaded")
            key = collection.try_add_item_from_wardrobe_item(slot, item)
            if key is None:
                raise RuntimeError(f"{wish} was refused for the slot {slot}")
            worn.set_single_slot_selection(slot, key)     # takes the place of what the preset had there
            said.append(f"{slot} = {wish}")
        self.sub.on_edit_preview_collection(character)
        now = sorted(str(entry.selection.slot_name) for entry in worn.get_slot_selection_data())
        return f"{', '.join(said)}; now worn: {now}"

    def figure(self, name: str) -> str:
        """The plug-in's own preview actor. Its body's mesh is the one the constraints change."""
        self.sub.assemble_for_preview(self.characters[name])
        actor = self.sub.spawn_meta_human_actor(self.characters[name])
        self.placed[name] = actor
        self.move(name, self.place(name))
        body = self.part(name, "Body").get_skeletal_mesh_asset()
        if not body:
            raise RuntimeError("the figure has no body mesh")
        self.bodies[name] = body
        return f"stands at x {self.place(name):.0f}, its body is {body.get_name()}"

    @staticmethod
    def place(name: str) -> float:
        return list(BUILDS if name in BUILDS else FACES).index(name) * 110.0 - 275.0

    def part(self, name: str, which: str):
        found = [part for part in self.placed[name].get_components_by_class(unreal.SkeletalMeshComponent) if str(part.get_name()) == which]
        if not found:
            raise RuntimeError(f"the figure {name} has no part {which}")
        return found[0]

    def grooms(self, name: str) -> list:
        return [part for part in self.placed[name].get_components_by_class(unreal.GroomComponent) if part.get_editor_property("groom_asset")]

    def move(self, name: str, x: float, turn: float = 0.0) -> None:
        self.placed[name].set_actor_location_and_rotation(unreal.Vector(x, 0, 0), unreal.Rotator(roll=0, pitch=0, yaw=turn), False, True)

    def refresh_hair(self) -> str:
        """Hair takes the figure's place only when it is set up (UGroomComponent::InitResources), so it is set up again."""
        for name in self.shown():
            for part in self.grooms(name):
                part.set_groom_asset(part.get_editor_property("groom_asset"))
        return f"set up again for {self.shown()}"

    def shown(self) -> list[str]:
        return [name for name in (*BUILDS, *FACES) if name in self.placed]

    # ------------------------------------------------------------------------------------------------ the looks: skin tones

    def toned(self, name: str, u: float, v: float) -> None:
        """One place of Epic's field of skin tones, committed as its editor commits it: face picture, and the six numbers on every skin."""
        character = self.characters[name]
        settings = character.skin_settings
        tone = settings.skin
        tone.u, tone.v = u, v
        tone.show_top_underwear = sex_of(name) == "Woman"
        settings.skin = tone
        self.sub.commit_skin_settings(character, settings)

    def worn_in(self, name: str, part_name: str, place: str):
        """The live material in a place of a figure's part: the finest level's."""
        part = self.part(name, part_name)
        for slot, material in zip(part.get_material_slot_names(), part.get_materials(), strict=False):
            if material and str(slot).startswith(place) and "_LOD" not in str(slot):
                return material
        raise RuntimeError(f"the {part_name} of {name} wears nothing in a place that begins {place}")

    def pictures_of(self, material) -> dict:
        return {str(title): (picture.get_name() if (picture := self.value(material, "texture", title)) else None)
                for title in unreal.MaterialEditingLibrary.get_texture_parameter_names(material)}

    def tone_field(self, name: str):
        """The six numbers of the body's skin over the whole field, and which of the body's two pictures: what a tone IS, without a picture.
        A tone's own colour is ((bias / 256) ^ (1 / 2.2)), the other way round from `GetBiasGain`."""
        field = {}
        for u in FIELD[0]:
            for v in FIELD[1]:
                self.toned(name, u, v)
                for _ in range(3):
                    yield
                body = self.worn_in(name, "Body", "body_shader")
                field[f"{u:.3f} {v:.2f}"] = {**{title: round(self.value(body, "scalar", title), 4) for title in TONE_VALUES},
                                              "body picture": self.pictures_of(body).get("Basecolor")}
        self.numbers["field"] = field
        (self.folder / "survey.json").write_text(json.dumps(field, indent=1), encoding="utf-8")
        return f"{len(field)} places of the field on {name}"

    def skins(self, name: str):
        """A face's colour picture in every tone of TONES (`skins/<Face>_<Tone>_Basecolor.png`), and every value and picture of its head's and
        its body's skin: whole at the first tone, and at each other tone what differs from the first."""
        own = self.characters[name].skin_settings.skin
        here = {"preset": {title: getattr(own, title, None) for title in ("u", "v", "face_texture_index", "body_texture_index", "roughness")}, "tones": {}}
        first = None
        for tone, (u, v) in TONES.items():
            self.toned(name, u, v)
            for _ in range(8):
                yield
            head, body = self.worn_in(name, "Face", "head_shader"), self.worn_in(name, "Body", "body_shader")
            picture = self.value(head, "texture", "Basecolor")
            if not isinstance(picture, unreal.Texture2D):
                raise RuntimeError(f"the head's skin has no colour picture at {tone}")
            file = self.folder / "skins" / f"{name}_{tone}_Basecolor.png"
            wide, high = picture.blueprint_get_size_x(), picture.blueprint_get_size_y()
            yield from self.drawn(picture, file, wide, high)
            if not file.is_file() or not file.stat().st_size:
                raise RuntimeError(f"{file.name} was not written")
            now = {"head": self.values(head), "body": self.values(body), "head pictures": self.pictures_of(head), "body pictures": self.pictures_of(body)}
            if first is None:
                first, kept = now, now
            else:
                kept = {part: {title: value for title, value in said.items() if first[part].get(title) != value} for part, said in now.items()}
            here["tones"][tone] = {"u": u, "v": v, "file": file.name, "size": f"{wide}x{high}", "colour": bool(picture.get_editor_property("srgb")),
                                   "first": first is now, **kept}
        self.numbers.setdefault("skins", {})[name] = here
        (self.folder / "skins.json").write_text(json.dumps(self.numbers["skins"], indent=1, default=str), encoding="utf-8")
        return f"{len(here['tones'])} tones, {wide}x{high}; the preset's own place: {here['preset']}"

    def crowd_hair(self) -> str:
        """What Epic's card material for skeletal meshes takes: every value it has, and how each picture it holds is kept."""
        unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/MetaHumanCrowd/Materials"], True)
        library, said = unreal.MaterialEditingLibrary, {}
        for path in CROWD_HAIR:
            material = unreal.load_asset(path)
            if not material:
                said[path] = None
                continue
            chain, at = [], material
            while isinstance(at, unreal.MaterialInstance):
                at = at.get_editor_property("parent")
                chain.append(at.get_path_name() if at else None)
            base = material.get_base_material()
            pictures = {}
            for title in library.get_texture_parameter_names(material):
                picture = self.value(material, "texture", title)
                pictures[str(title)] = picture and {"asset": picture.get_path_name(), **{setting: str(picture.get_editor_property(setting))
                                                                                         for setting in ("srgb", "compression_settings", "lod_group")}}
            said[path] = {"parents": chain, "values": self.values(material), "pictures": pictures,
                          "switches": {str(title): bool(library.get_material_instance_static_switch_parameter_value(material, title))
                                       for title in library.get_static_switch_parameter_names(material)},
                          "base": {setting: str(base.get_editor_property(setting)) for setting in
                                   ("shading_model", "blend_mode", "two_sided", "opacity_mask_clip_value", "dither_opacity_mask", "used_with_skeletal_mesh",
                                    "used_with_morph_targets", "used_with_instanced_static_meshes")}}
        (self.folder / "crowd_hair.json").write_text(json.dumps(said, indent=1, default=str), encoding="utf-8")
        return f"{[path.rsplit('/', 1)[-1] for path, here in said.items() if here]} written; not there: {[path for path, here in said.items() if not here]}"

    def hair_check(self):
        """A TRIAL, NOT A PART OF ANY BODY: why hair on cards was black in the shade and gold where light came through, and what the
        two numbers of our copy of Epic's card material do about it (`generate_player_looks.cards_material`, never saved here).
        Epic's own card mesh of one hair over a ball the size of a head, a hard sun from behind and above added to the studio's
        lights, seen against the sun and with it: Epic's material as it is (Scatter 0, Backlit 1), then with a hair's own colour
        (Scatter 1) at three strengths of the light that comes through. Then our skeletal mesh of the same hair, to see that it is
        the material's and not the mesh's, and one hair in each of the twelve colours. Pictures into `hair_check/`; Epic's picture
        of iris colours beside them, which the eight eye colours are places in."""
        # THE EDITOR RUNS THIS FILE AS TEXT, without a name of its own: the tools lie beside the project's folder.
        sys.path.insert(0, str(pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).parent / "tools"))
        import generate_player_looks as looks

        groom, level, ours, _, strip = HAIR_TRIAL
        ball, out = unreal.load_asset("/Engine/BasicShapes/Sphere"), self.folder / "hair_check"
        out.mkdir(exist_ok=True)
        trial = f"{looks.ROOT}/Epic/Trial"
        parent, said = looks.cards_material(f"{trial}/M_PlayerHairCards_Trial")
        sun = self.actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(roll=0, pitch=-55, yaw=90))
        light = sun.get_component_by_class(unreal.DirectionalLightComponent)
        light.set_mobility(unreal.ComponentMobility.MOVABLE)
        light.set_intensity(8.0)
        light.set_light_source_angle(0.5)

        def cards_of(name: str, number: int):
            folder = f"{GROOM_ASSETS}/Hair/{name}"
            unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([folder], True)
            mesh = unreal.load_asset(f"{folder}/{name}_CardsMesh_Group0_LOD{number}")
            pictures = {value: unreal.load_asset(f"{folder}/{name}{ending}") for value, ending in (("Tangent-CoordU", "_CardsAtlas_Tangent"), ("Coverage-Depth-Seed", "_CardsAtlas_Attribute"))}
            if not mesh or None in pictures.values():
                raise RuntimeError(f"{name}: its card mesh of level {number} or one of its two pictures is not there")
            return mesh, looks.cards_instance(f"MI_{name}_Trial", trial, parent, pictures)

        def stood(key: str, mesh, wears, x: float):
            skeletal = isinstance(mesh, unreal.SkeletalMesh)
            actor = self.actors.spawn_actor_from_class(unreal.SkeletalMeshActor if skeletal else unreal.StaticMeshActor, unreal.Vector(x, 0, 0))
            part = actor.skeletal_mesh_component if skeletal else actor.static_mesh_component
            if skeletal:
                part.set_skinned_asset_and_update(mesh)
            else:
                part.set_mobility(unreal.ComponentMobility.MOVABLE)
                part.set_static_mesh(mesh)
            worn = [part.create_dynamic_material_instance(place, wears) for place in range(part.get_num_materials())]
            middle, half = actor.get_actor_bounds(False)
            top = middle.z + half.z
            head = self.actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(middle.x, 0.5, top - 12.5))
            head.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
            head.static_mesh_component.set_static_mesh(ball)
            head.set_actor_scale3d(unreal.Vector(0.15, 0.19, 0.23))
            self.placed[key], self.placed[f"{key} head"] = actor, head
            return worn, unreal.Vector(middle.x, 0, top - 9.0)

        def coloured(worn: list, colour: tuple, scatter: float | None = None, backlit: float = looks.BACKLIT) -> None:
            """A colour of HAIR_COLOURS, with another Scatter than its own where one is given."""
            for one in worn:
                for value, number in zip(("Melanin", "Redness", "WhiteAmount", "Scatter", "Backlit"), (*colour[:3], colour[3] if scatter is None else scatter, backlit), strict=True):
                    one.set_scalar_parameter_value(value, number)

        def seen(key: str, at, file: str, back: bool = False):
            eye = unreal.Vector(at.x, -38, at.z + 52) if back else unreal.Vector(at.x, 66, at.z + 14)
            self.aim(at, eye, 35.0, self.square, self.bias["near"], (key, f"{key} head"))
            yield from self.look()
            unreal.RenderingLibrary.export_render_target(self.world, self.square, str(out), f"{file}.png")
            said["pictures"].append(file)

        mesh, wears = cards_of(groom, level)
        own = unreal.load_asset(ours)
        said.update({"the hair": groom, "Epic's level": level, "ours": ours if own else None, "pictures": []})
        people = {"epic": stood("epic", mesh, wears, -60.0)}
        if own:
            people["ours"] = stood("ours", own, wears, 60.0)
        strip_mesh, strip_wears = cards_of(strip, level)
        people["strip"] = stood("strip", strip_mesh, strip_wears, 180.0)
        for worn, _ in people.values():
            coloured(worn, HAIR_COLOURS["Brown"])
        _, at = people["epic"]
        yield from self.light_to(FACE_GOAL, (unreal.Vector(at.x, 0, at.z - 6.0), unreal.Vector(at.x, 66, at.z + 14), 35.0, self.square, "near", ("epic head",)), 560, 560, 160)
        unreal.AutomationLibrary.finish_loading_before_screenshot()
        ways = {"epics_own": (0.0, 1.0), "own_colour": (None, 1.0), "own_colour_backlit_025": (None, 0.25), "own_colour_no_backlit": (None, 0.0)}
        for colour in ("Brown", "Blond"):
            for way, (scatter, backlit) in ways.items():
                coloured(people["epic"][0], HAIR_COLOURS[colour], scatter, backlit)
                for back in (False, True):
                    yield from seen("epic", people["epic"][1], f"epic_{colour}_{way}_{'with_the_sun' if back else 'against_the_sun'}", back)
        if own:
            coloured(people["ours"][0], HAIR_COLOURS["Brown"])
            for back in (False, True):
                yield from seen("ours", people["ours"][1], f"ours_Brown_{'with_the_sun' if back else 'against_the_sun'}", back)
        worn, at = people["strip"]
        for name, values in HAIR_COLOURS.items():
            coloured(worn, values)
            yield from seen("strip", unreal.Vector(at.x, 0, at.z - 4.0), f"colour_{name}")
        # HOW DARK AND HOW MUCH OF ITS OWN COLOUR: the field the twelve colours are chosen in (HAIR_FIELD).
        for melanin, scatter, redness in HAIR_FIELD:
            coloured(worn, (melanin, redness, 0.0, scatter))
            yield from seen("strip", unreal.Vector(at.x, 0, at.z - 4.0), f"field_m{round(melanin * 100):03d}_s{round(scatter * 100):03d}_r{round(redness * 100):03d}")
        task = unreal.AssetExportTask()
        task.object, task.filename = unreal.load_asset(IRIS_PICTURE), str(self.folder / "iris_picker.png")
        task.automated, task.prompt, task.replace_identical = True, False, True
        said["Epic's picture of iris colours written"] = bool(task.object) and bool(unreal.Exporter.run_asset_export_task(task))
        (self.folder / "hair_check.json").write_text(json.dumps(said, indent=1), encoding="utf-8")
        return f"{len(said['pictures'])} pictures in {out}; {json.dumps({key: value for key, value in said.items() if key != 'pictures'})}; exposure {self.bias['near']:+.2f} stops"

    def people_check(self):
        """A LOOK BEFORE THE GAME FILMS IT, NOT A PART OF ANY BODY: the six people of the first sheet (`generate_player_looks.PEOPLE`) as
        the game's `Dress` will put them together, from the files `generate_player_looks.py` made: body, head, hair, beard and brows
        in one place at rest, the skin of the look's tone, the eyes of its colour, hair and paint in its hair colour. Each head from
        the front against a hard sun and from three quarters behind with it, into `people_check/`. Nothing is saved."""
        sys.path.insert(0, str(pathlib.Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).parent / "tools"))
        import generate_player_looks as looks

        out, root = self.folder / "people_check", looks.ROOT
        out.mkdir(exist_ok=True)
        sun = self.actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(roll=0, pitch=-55, yaw=90))
        light = sun.get_component_by_class(unreal.DirectionalLightComponent)
        light.set_mobility(unreal.ComponentMobility.MOVABLE)
        light.set_intensity(6.0)
        said = {"pictures": [], "missing": []}
        # EVERY PICTURE IN FULL, as the film's game has them (`-NoTextureStreaming`): the paint of a short hair is fine dots, and at a
        # coarser level of its picture a buzz cut was a bald head.
        unreal.SystemLibrary.execute_console_command(self.world, "r.TextureStreaming 0")
        # THE HAIRSTYLES THAT HAVE A MESH OF CARDS (`tools/models/player_hair.py`); every other is paint in the skin alone.
        with_cards = set(json.loads((self.folder.parent / "game" / "hair.json").read_text(encoding="utf-8"))["hair"])

        def part_of(key: str, asset: str, x: float):
            mesh = unreal.load_asset(asset)
            if not mesh:
                said["missing"].append(asset)
                return None
            actor = self.actors.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(x, 0, 0))
            actor.skeletal_mesh_component.set_skinned_asset_and_update(mesh)
            # A MESH THAT STANDS IN THE EDITOR TAKES NO MORPH TARGET until it is told to move there: without this every hair lay as
            # on its sex's first face, inside the larger skulls of the other two.
            actor.skeletal_mesh_component.set_update_animation_in_editor(True)
            self.placed[key] = actor
            return actor.skeletal_mesh_component

        def place_of(part, name: str) -> int:
            return next((number for number, one in enumerate(part.get_material_slot_names()) if name in str(one)), -1)

        def wears(part, name: str, asset: str, own: bool = False):
            material, place = unreal.load_asset(asset), place_of(part, name)
            if not material or place < 0:
                said["missing"].append(f"{asset} for {name}")
                return None
            worn = part.create_dynamic_material_instance(place, material) if own else material
            # EVERY PLACE THAT HOLDS THE NAME WEARS IT: a body's skin is twelve places (`PlayerBodySkin_<Place>`), a head's two.
            for other, one in enumerate(part.get_material_slot_names()):
                if name in str(one) and not (own and other == place):
                    part.set_material(other, worn)
            return worn if own else None

        def shaped(part, face: str, sex: str, weight: float, muscle: float) -> None:
            for morph, value in (("Weight_High", max(weight, 0.0)), ("Weight_Low", max(-weight, 0.0)), ("Muscle_High", max(muscle, 0.0)), ("Muscle_Low", max(-muscle, 0.0)),
                                 *((f"Face_{other}", 1.0 if other == face else 0.0) for other in looks.PEOPLE if other.startswith(sex))):
                part.set_morph_target(morph, value)

        heads = {}
        for number, (face, (_, weight, muscle, hair, hair_colour, beard, tone, eyes)) in enumerate(looks.PEOPLE.items()):
            sex, x = ("Woman" if face.startswith("Woman") else "Man"), (number - 2.5) * 120.0
            melanin, redness, white, scatter = HAIR_COLOURS[hair_colour]
            keys = [f"{face} body"]
            body = part_of(keys[0], f"{root}/{sex}/SKM_{sex}", x)
            wears(body, "PlayerBodySkin", f"{root}/Skin/{sex}/MI_{sex}_Body_{tone}")
            head = part_of(f"{face} head", f"{root}/Faces/{face}/SKM_{face}", x)
            keys.append(f"{face} head")
            for name, asset in (("PlayerEyeLeft", f"Eyes/MI_EyeLeft_{eyes}"), ("PlayerEyeRight", f"Eyes/MI_EyeRight_{eyes}"), ("PlayerTeeth", "Eyes/MI_Teeth"), ("PlayerLashes", "Eyes/MI_Lashes")):
                wears(head, name, f"{root}/{asset}")
            skin = wears(head, "PlayerHeadSkin", f"{root}/Skin/{face}/MI_{face}_Head_{tone}", own=True)
            paints = {"Hair": f"{root}/Hair/{hair}/T_{hair}_Baked", "Beard": f"{root}/Beards/{beard}/T_{beard}_Baked" if beard else None,
                      "Mustache": f"{root}/Beards/{beard}/T_{beard}_Mustache_Baked" if beard else None}
            brows = max(melanin, min(looks.BROWS_AT_MOST, melanin + looks.BROWS_DARKER), looks.BROWS_AT_LEAST)
            for kind, darker, whites in (("Hair", looks.PAINT_DARKER, white), ("Beard", looks.PAINT_DARKER, white), ("Mustache", looks.PAINT_DARKER, white),
                                         ("Eyebrows", brows - melanin + looks.PAINT_DARKER, 0.0)):
                picture = unreal.load_asset(paints[kind]) if paints.get(kind) else None
                if paints.get(kind) and not picture:
                    said["missing"].append(paints[kind])
                if skin and picture:
                    skin.set_texture_parameter_value(f"{kind}AttributeMap", picture)
                for value, amount in ((f"{kind}Melanin", min(1.0, melanin + darker)), (f"{kind}Redness", redness), (f"{kind}WhiteAmount", whites)):
                    if skin:
                        skin.set_scalar_parameter_value(value, amount)
                if skin:
                    said.setdefault("paint", {})[f"{face} {kind}"] = [str(skin.get_texture_parameter_value(f"{kind}AttributeMap").get_name()),
                                                                     round(skin.get_scalar_parameter_value(f"{kind}Melanin"), 3)]
            cards = {"hair": (f"{root}/Hair/{hair}/SKM_{hair}_{sex}", 0.0) if hair in with_cards else None, "beard": (f"{root}/Beards/{beard}/SKM_{beard}", 0.0) if beard else None,
                     "brows": (f"{root}/Brows/SKM_Brows_{face}", brows - melanin)}
            parts = [body, head]
            for kind, found in cards.items():
                part = part_of(f"{face} {kind}", found[0], x) if found else None
                if not part:
                    continue
                keys.append(f"{face} {kind}")
                parts.append(part)
                for place in range(part.get_num_materials()):
                    worn = part.create_dynamic_material_instance(place, part.get_material(place))
                    for value, amount in (("Melanin", min(1.0, melanin + found[1])), ("Redness", redness), ("WhiteAmount", 0.0 if kind == "brows" else white), ("Scatter", scatter)):
                        worn.set_scalar_parameter_value(value, amount)
            for part in parts:
                if part:
                    shaped(part, face, sex, weight, muscle)
            # THE FACE IS WHERE THE HEAD'S BONE IS, a little over it. A mesh's box is not: a head's reaches down to the hips, because it
            # is on the whole skeleton, and the first pictures taken by it showed the hips near (2026-12-31; they were deleted).
            bone = body.get_socket_location("head")
            if bone.z < 120.0:
                raise RuntimeError(f"{face}: the head's bone is at {bone.z:.0f} cm over the floor, so no picture was taken")
            heads[face] = (tuple(keys), unreal.Vector(bone.x, bone.y, bone.z + 6.0))
        first, at = heads[next(iter(heads))]
        yield from self.light_to(FACE_GOAL, (at, unreal.Vector(at.x, at.y + 95, at.z + 4), 30.0, self.square, "near", first), 640, 700, 160)
        unreal.AutomationLibrary.finish_loading_before_screenshot()
        for face, (keys, at) in heads.items():
            # THE WHOLE FIGURE TOO: Epic's skin paints the underclothes itself, and that is seen here before the game films a body.
            whole = unreal.Vector(at.x, at.y, at.z * 0.54)
            for view, to, eye in (("front", at, unreal.Vector(at.x, at.y + 95, at.z + 4)), ("behind", at, unreal.Vector(at.x - 62, at.y - 62, at.z + 22)),
                                  ("figure", whole, unreal.Vector(at.x, at.y + 400, whole.z))):
                self.aim(to, eye, 30.0, self.square, self.bias["near"], keys)
                yield from self.look()
                unreal.RenderingLibrary.export_render_target(self.world, self.square, str(out), f"{face}_{view}.png")
                said["pictures"].append(f"{face}_{view}")
        (self.folder / "people_check.json").write_text(json.dumps(said, indent=1), encoding="utf-8")
        return f"{len(said['pictures'])} pictures in {out}; missing: {said['missing']}; exposure {self.bias['near']:+.2f} stops"

    def closed(self, name: str) -> str:
        """Every open character keeps Epic's models in memory: its figure and the character go when its files are out."""
        actor = self.placed.pop(name, None)
        if actor:
            self.actors.destroy_actor(actor)
        self.sub.remove_object_to_edit(self.characters.pop(name))
        return "closed"

    def own_pictures(self, name: str):
        """A FACE THAT IS NONE OF THE SIX BUILDS: the pictures of its head's skin that are its own (normal, cavity, the six Epic's face
        rig fades in) as files in `textures/`, and every picture's name and every number of that skin in the form `bodies.json` holds
        them of a build, in `faces.json`: `generate_player_looks.plan` reads both the same way. Epic's own pictures are named and
        not written, because the looks' import takes our copies of them."""
        # A PICTURE MADE FOR THE CHARACTER BEFORE THIS ONE may have had this one's name in the engine: none of them is kept.
        self.files = {found: entry for found, entry in self.files.items() if found.startswith(EPICS_OWN)}
        material = self.worn_in(name, "Face", "head_shader")
        here, failed = {"material": material.get_name(), "textures": {}, "values": self.values(material)}, []
        for title in unreal.MaterialEditingLibrary.get_texture_parameter_names(material):
            texture = self.value(material, "texture", title)
            if not texture:
                continue
            found = texture.get_path_name()
            if found.startswith(EPICS_OWN):
                self.files.setdefault(found, {"file": f"{texture.get_name()}.png", "way": "Epic's own, not written", "engine": found,
                                              "colour": bool(texture.get_editor_property("srgb")) if isinstance(texture, unreal.Texture2D) else False})
                here["textures"][str(title)] = self.files[found]["file"]
                continue
            try:
                here["textures"][str(title)] = yield from self.texture(texture, f"{name}_Face_{title}")
            except Exception as error:  # noqa: BLE001 - one picture that does not come out is named, and the face is not made
                failed.append(f"{title} ({texture.get_name()}): {error}")
        own = sorted(title for title, file in here["textures"].items() if file.startswith(f"{name}_"))
        if failed or not {"Normal", "Cavity"} <= set(own):
            raise RuntimeError(f"its own pictures: {own}; not written: {failed or 'none'}")
        said = self.numbers.setdefault("faces", {"textures": {}, "files": []})
        said["textures"][name] = {"Face head_shader": here}
        new = {entry["file"]: entry for entry in self.files.values()}
        said["files"] = [*(entry for entry in said["files"] if entry["file"] not in new), *new.values()]
        (self.folder / "faces.json").write_text(json.dumps(said, indent=1, default=str), encoding="utf-8")
        return f"{len(own)} pictures of its own: {own}; {len(here['textures']) - len(own)} of Epic's named; {len(here['values'])} numbers and colours"

    def run_looks(self):
        """THE FACES' SKINS (`--looks`, LOOKS_OF) and nothing else: no shape, no hair, no mesh, no picture of a person. With `--faces`
        only those faces', laid over what the runs before wrote of the others (29 faces are more than one run of the editor holds)."""
        if not (yield from self.do("the plug-in and the folders", self.begin)) or not (yield from self.do("a level for the figures", self.studio)):
            return
        survey = self.looks == "survey"
        if self.looks in ("hair", "people", "grooms"):
            if self.looks == "grooms":
                yield from self.do("every hair, beard and mustache of Epic's as card meshes", self.all_grooms, GROOMS_SECONDS + 60.0)
            elif self.looks == "hair":
                yield from self.do("the hair's trial: Epic's card mesh and ours in one light, and the twelve colours", self.hair_check, 200.0)
            else:
                yield from self.do("the six people of the first sheet, their heads before the game films them", self.people_check, 200.0)
            self.step("ended", lambda: "nothing was saved, nothing was sent, no sign-in was tried")
            return
        if survey:
            yield from self.do("the crowd's card material for hair, its values", self.crowd_hair)
        for file, part in (("skins.json", "skins"), ("faces.json", "faces")) if self.faces else ():
            if (self.folder / file).is_file():
                self.numbers[part] = json.loads((self.folder / file).read_text(encoding="utf-8"))
        for face in (SLIDER_FACES["Man"],) if survey else (self.faces or FACES):
            if not (yield from self.do(f"{face}: a character with the face of {FACES[face]}", lambda face=face: self.a_character(face))):
                continue
            yield from self.do(f"{face}: no make-up", lambda face=face: self.no_make_up(face))
            if (yield from self.do(f"{face}: assembled, and a figure of it", lambda face=face: self.figure(face))):
                yield from self.do(f"{face}: shaders, meshes and textures", self.loaded)
                if survey:
                    yield from self.do(f"{face}: the tones over the whole field", lambda face=face: self.tone_field(face), 240.0)
                else:
                    if face not in FIRST_FACES and not (yield from self.do(f"{face}: its head's own pictures and numbers", lambda face=face: self.own_pictures(face), 120.0)):
                        yield from self.do(f"{face}: closed", lambda face=face: self.closed(face))
                        continue
                    yield from self.do(f"{face}: its skin in every tone", lambda face=face: self.skins(face), 120.0)
            yield from self.do(f"{face}: closed", lambda face=face: self.closed(face))
        self.step("ended", lambda: "nothing was saved, nothing was sent, no sign-in was tried")

    # ------------------------------------------------------------------------------------------------ point 1: textures

    def textures(self, name: str, afresh: bool = False):
        """Every texture of every material on face and body, and the materials' other values beside them.

        `afresh` writes this build's own textures once more: the first build's were drawn before its skin was calculated.
        """
        found, failed = {}, []
        if afresh:
            self.files = {path: entry for path, entry in self.files.items() if not entry["file"].startswith(f"{name}_")}
        for part_name in ("Face", "Body"):
            part = self.part(name, part_name)
            slots = [str(slot) for slot in part.get_material_slot_names()]
            for number, material in enumerate(part.get_materials()):
                slot = slots[number] if number < len(slots) else str(number)
                if not material or material.get_name() == "M_Hide" or "_LOD" in slot:
                    continue
                here = {"material": material.get_name(), "textures": {}, "values": self.values(material)}
                for title in unreal.MaterialEditingLibrary.get_texture_parameter_names(material):
                    texture = self.value(material, "texture", title)
                    if not texture:
                        continue
                    try:
                        here["textures"][str(title)] = yield from self.texture(texture, f"{name}_{part_name}_{title}")
                    except Exception as error:  # noqa: BLE001 - one texture that does not come out is a finding, not the end
                        failed.append(f"{part_name} {slot} {title} ({texture.get_name()}): {error}")
                found[f"{part_name} {slot}"] = here
        self.numbers["textures"][name] = found
        colours = [here["textures"].get("Basecolor") for key, here in found.items() if key.startswith(("Face head", "Body body"))]
        said = (f"{len({file for here in found.values() for file in here['textures'].values()})} files for {len(found)} materials; "
                f"skin colour: {[file and self.described(file) for file in colours]}; not written: {failed or 'none'}")
        if len(colours) < 2 or None in colours:
            raise RuntimeError(f"THE SKIN'S COLOUR DID NOT COME OUT. {said}")
        return said

    def described(self, file: str) -> str:
        entry = next(entry for entry in self.files.values() if entry["file"] == file)
        return f"{file} {entry['size']}, {entry['way']}"

    def texture(self, texture, title: str):
        """One texture as PNG: its source as the engine keeps it, else drawn pixel by pixel into a picture of its size."""
        path = texture.get_path_name()
        if path in self.files:
            return self.files[path]["file"]
        if not isinstance(texture, unreal.Texture2D):
            raise RuntimeError(f"a {type(texture).__name__}, which has no single picture")
        own = path.startswith("/Engine/Transient")        # made for this character: its name says nothing, so the parameter names it
        file = self.folder / "textures" / f"{self.plain(title) if own else texture.get_name()}.png"
        wide, high = texture.blueprint_get_size_x(), texture.blueprint_get_size_y()
        way = "its source"
        if own or not self.written(texture, file):
            way = "drawn"
            yield from self.drawn(texture, file, wide, high)
        if not file.is_file() or not file.stat().st_size:
            raise RuntimeError("no file was written")
        colour = bool(texture.get_editor_property("srgb"))
        self.files[path] = {"file": file.name, "size": f"{wide}x{high}", "way": way, "colour": colour, "engine": path}
        # Once for a colour and once for a mask, a texture is written both ways: main() compares them, outside the editor.
        if way == "its source" and wide >= 512 and not any(e.get("twice") and e["colour"] == colour for e in self.files.values()):
            twice = file.with_name(f"check_{file.name}")
            yield from self.drawn(texture, twice, wide, high)
            self.files[path]["twice"] = twice.name
        return file.name

    @staticmethod
    def plain(title: str) -> str:
        return "".join(letter if letter.isalnum() or letter in "_-" else "_" for letter in title)

    @staticmethod
    def written(asset, file: pathlib.Path, options=None) -> bool:
        """The engine's own exporter for this kind of file. A texture made in memory has no source, and it says no."""
        task = unreal.AssetExportTask()
        task.object, task.filename = asset, str(file)
        task.automated, task.prompt, task.replace_identical = True, False, True
        if options:
            task.options = options
        return bool(unreal.Exporter.run_asset_export_task(task)) and file.is_file() and file.stat().st_size > 0

    def drawn(self, texture, file: pathlib.Path, wide: int, high: int):
        kinds = unreal.TextureRenderTargetFormat
        kind = kinds.RTF_RGBA8_SRGB if texture.get_editor_property("srgb") else kinds.RTF_RGBA8
        target = unreal.RenderingLibrary.create_render_target2d(self.world, wide, high, kind)
        target.set_editor_property("target_gamma", 1.0)       # or the canvas brightens what it draws a second time
        texture.set_force_mip_levels_to_be_resident(30.0)
        for _ in range(6):
            yield
        canvas, size, context = unreal.RenderingLibrary.begin_draw_canvas_to_render_target(self.world, target)
        canvas.draw_texture(texture, unreal.Vector2D(0, 0), size, unreal.Vector2D(0, 0), unreal.Vector2D(1, 1),
                            unreal.LinearColor(1, 1, 1, 1), unreal.BlendMode.BLEND_OPAQUE)
        unreal.RenderingLibrary.end_draw_canvas_to_render_target(self.world, context)
        unreal.RenderingLibrary.export_render_target(self.world, target, str(file.parent), file.name)
        unreal.RenderingLibrary.release_render_target2d(target)

    def colours(self, name: str):
        """The colour the finished material shows, over the UVs: the material on a flat square, seen from straight above."""
        square = self.actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 6000, 0))
        square.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
        target = unreal.RenderingLibrary.create_render_target2d(self.world, 2048, 2048, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
        said = []
        try:
            for part_name, wanted in (("Face", ("head_shader", "eyeLeft", "eyeRight", "teeth")), ("Body", ("body_shader",))):
                part = self.part(name, part_name)
                for slot, material in zip(part.get_material_slot_names(), part.get_materials(), strict=False):
                    if not material or not str(slot).startswith(wanted):
                        continue
                    square.static_mesh_component.set_material(0, material)
                    self.eye.set_editor_property("projection_type", unreal.CameraProjectionMode.ORTHOGRAPHIC)
                    self.eye.set_editor_property("ortho_width", 100.0)
                    self.eye.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_BASE_COLOR)
                    self.only(square.static_mesh_component)
                    self.eye.set_editor_property("texture_target", target)
                    self.camera.set_actor_location_and_rotation(unreal.Vector(0, 6000, 200), unreal.Rotator(roll=0, pitch=-90, yaw=0), False, True)
                    self.eye.set_editor_property("camera_cut_this_frame", True)
                    yield from self.look()
                    middle = self.bright(target, 960, 960, 128)
                    file = f"{name}_{str(slot).split('_shader')[0]}_colour.png"
                    unreal.RenderingLibrary.export_render_target(self.world, target, str(self.folder / "textures"), file)
                    said.append(f"{file} (middle {middle:.0f} of 255)")
        finally:
            self.actors.destroy_actor(square)
            unreal.RenderingLibrary.release_render_target2d(target)
        if not said:
            raise RuntimeError("no material was found for it")
        return ", ".join(said)

    # ------------------------------------------------------------------------------------------------ point 2: hair

    def all_grooms(self):
        """EVERY HAIR, BEARD AND MUSTACHE OF EPIC'S AS CARD MESHES (`--looks grooms`), read from the groom's binding, which names the
        groom and the head it was made on; no character is opened. The files go where `hair_files` puts those of the six
        (`<folder>/../hair/<groom>/`, the heads in `hair/heads/`), and `grooms.json` in this run's folder holds what `bodies.json`
        holds of a hair. A groom a run before has written is left, so that a second run goes on where the first one ended."""
        main, file = self.folder.parent, self.folder / "grooms.json"
        record = json.loads(file.read_text(encoding="utf-8")) if file.is_file() else {}
        registry, began, new, left = unreal.AssetRegistryHelpers.get_asset_registry(), time.monotonic(), [], []
        (main / "hair" / "heads").mkdir(parents=True, exist_ok=True)
        for kind in GROOM_KINDS:
            for data in registry.get_assets_by_path(f"{GROOMS}/{kind}", False):
                if str(data.asset_class_path.asset_name) != "GroomBindingAsset":
                    continue
                binding = data.get_asset()
                groom = binding.get_editor_property("groom") if binding else None
                if not groom:
                    left.append(f"{data.asset_name} names no groom")
                    continue
                name, folder = str(groom.get_name()), main / "hair" / str(groom.get_name())
                if record.get(name, {}).get("levels") and all((folder / level["file"]).is_file() for level in record[name]["levels"].values()):
                    continue
                if time.monotonic() - began > GROOMS_SECONDS:
                    left.append(f"{name} is for the next run")
                    continue
                made_on = binding.get_editor_property("source_skeletal_mesh")
                here = {"kind": kind, "binding": str(data.package_name), "levels": {}, "made on": made_on.get_path_name() if made_on else None}
                for entry in groom.get_editor_property("hair_groups_cards"):
                    mesh, level = entry.get_editor_property("imported_mesh"), entry.get_editor_property("lod_index")
                    if not mesh or level < 0:
                        continue
                    folder.mkdir(exist_ok=True)
                    out = folder / f"{mesh.get_name()}.fbx"
                    here["levels"][f"{level} group {entry.get_editor_property('group_index')}"] = {
                        "file": out.name if self.written(mesh, out, unreal.FbxExportOption()) else "NOT WRITTEN", "triangles": mesh.get_num_triangles(0)}
                if made_on and here["levels"]:
                    head = main / "hair" / "heads" / f"{self.plain(str(made_on.get_name()))}.fbx"
                    if head.is_file() or self.written(made_on, head, unreal.FbxExportOption()):
                        here["head"] = head.name
                record[name] = here
                new.append(name)
                file.write_text(json.dumps(record, indent=1), encoding="utf-8")
                yield
        # THE PAINT UNDER A GROOM, where Epic made one: its picture as a file, which main() makes smaller once the editor has ended.
        (self.folder / "paint").mkdir(exist_ok=True)
        for name, here in record.items():
            if "paint" in here or time.monotonic() - began > GROOMS_SECONDS:
                continue
            folder = f"{GROOM_ASSETS}/{here['kind']}/{name}"
            registry.scan_paths_synchronous([folder], True)
            found = [str(one).split(".")[0] for one in unreal.EditorAssetLibrary.list_assets(folder, recursive=False, include_folder=False) if str(one).split(".")[0].endswith("_baked")]
            picture = unreal.load_asset(found[0]) if len(found) == 1 else None
            here["paint"] = f"{name}.png" if picture and self.written(picture, self.folder / "paint" / f"{name}.png") else None
            file.write_text(json.dumps(record, indent=1), encoding="utf-8")
            yield
        left += [f"{name}'s paint is for the next run" for name, here in record.items() if "paint" not in here]
        bad = sorted(name for name, here in record.items() if any(level["file"] == "NOT WRITTEN" for level in here["levels"].values()) or (here["levels"] and "head" not in here))
        bare = sorted(name for name, here in record.items() if not here["levels"])
        said = (f"{len(new)} grooms written now, {len(record)} in all: " + ", ".join(f"{name} {[level['triangles'] for level in record[name]['levels'].values()]}" for name in new)
                + f"; without cards: {bare or 'none'}; with paint for the skin: {sum(1 for here in record.values() if here.get('paint'))}; left: {left or 'none'}")
        if bad:
            raise RuntimeError(f"not written, or made on no head that is named: {bad}; {said}")
        return said

    def hair_files(self):
        """The card meshes of every hair a figure wears, as they lie in the groom: in the space of the head they were made on.

        EACH HAIR NAMES ITS OWN HEAD, and each such head is written once (`hair/heads/`). Epic made its hairstyles on several heads that stand
        at different heights: until 2026-12-30 one head was written, the first groom's, and the three women's hair, made on two others,
        was carried from it and hung at the chin, 13 cm too low.
        """
        said, heads = [], {}
        for name in self.shown():
            for part in self.grooms(name):
                groom = part.get_editor_property("groom_asset")
                if groom.get_name() in self.numbers["hair"]:
                    continue
                here = {"slot": str(part.get_name()), "levels": {}, "textures": [], "materials": {}}
                self.numbers["hair"][groom.get_name()] = here
                folder = self.folder / "hair" / groom.get_name()
                for entry in groom.get_editor_property("hair_groups_cards"):
                    mesh, level = entry.get_editor_property("imported_mesh"), entry.get_editor_property("lod_index")
                    if not mesh or level < 0:
                        continue
                    folder.mkdir(exist_ok=True)
                    file = folder / f"{mesh.get_name()}.fbx"
                    box = mesh.get_bounding_box()
                    here["levels"][f"{level} group {entry.get_editor_property('group_index')}"] = {
                        "file": file.name if self.written(mesh, file, unreal.FbxExportOption()) else "NOT WRITTEN", "triangles": mesh.get_num_triangles(0),
                        "from": [round(v, 2) for v in (box.min.x, box.min.y, box.min.z)], "to": [round(v, 2) for v in (box.max.x, box.max.y, box.max.z)]}
                    for texture in entry.get_editor_property("textures").get_editor_property("textures"):
                        if texture and (written := (yield from self.texture(texture, texture.get_name()))) not in here["textures"]:
                            here["textures"].append(written)
                for material in part.get_materials():
                    if material and here["levels"]:
                        here["materials"][material.get_name()] = self.values(material)
                binding = part.get_editor_property("binding_asset")
                made_on = binding.get_editor_property("source_skeletal_mesh") if binding else None
                here["made on"] = made_on.get_path_name() if made_on else None
                if made_on and here["levels"]:
                    here["head"] = f"{self.plain(str(made_on.get_name()))}.fbx"
                    heads[here["head"]] = made_on
                said.append(f"{groom.get_name()}: triangles {[level['triangles'] for level in here['levels'].values()] or 'none, it has no cards'}")
                yield
        (self.folder / "hair" / "heads").mkdir(exist_ok=True)
        lost = [file for file, head in heads.items() if not self.written(head, self.folder / "hair" / "heads" / file, unreal.FbxExportOption())]
        said.append(f"the heads they were made on: {sorted(heads)}")
        nameless = [name for name, here in self.numbers["hair"].items() if here["levels"] and "head" not in here]
        bad = [name for name, here in self.numbers["hair"].items() for level in here["levels"].values() if level["file"] == "NOT WRITTEN"]
        if bad or lost or nameless or not any(here["levels"] for here in self.numbers["hair"].values()):
            raise RuntimeError(f"card meshes not written: {bad or ('none' if lost or nameless else 'all')}; heads not written: {lost or 'none'}; "
                               f"hair whose binding names no head it was made on: {nameless or 'none'}; " + "; ".join(said))
        return "; ".join(said)

    @staticmethod
    def value(material, kind: str, title):
        """One parameter: a material made while the editor runs answers itself, a saved one is asked through the library."""
        if isinstance(material, unreal.MaterialInstanceDynamic):
            return getattr(material, f"get_{kind}_parameter_value")(title)
        if isinstance(material, unreal.MaterialInstanceConstant):
            return getattr(unreal.MaterialEditingLibrary, f"get_material_instance_{kind}_parameter_value")(material, title)
        return None

    def values(self, material) -> dict:
        """A material's own numbers and colours, for the game's copy of it: the skin's tone is one of them, not a texture."""
        library, found = unreal.MaterialEditingLibrary, {}
        for title in library.get_scalar_parameter_names(material):
            number = self.value(material, "scalar", title)
            found[str(title)] = None if number is None else round(number, 5)
        for title in library.get_vector_parameter_names(material):
            colour = self.value(material, "vector", title)
            found[str(title)] = colour and [round(part, 5) for part in (colour.r, colour.g, colour.b, colour.a)]
        return found

    def head_height(self, name: str) -> float:
        """The middle of the face: 7 cm over the head's joint."""
        return self.numbers["builds"][name].get("joints", {}).get("head", {}).get("at", (0, 0, 160.0))[2] + 7.0

    # ------------------------------------------------------------------------------------------------ points 3 and 4: joints

    def joints(self, mesh) -> tuple[dict, dict]:
        """Every joint of a mesh in its rest pose, in cm, and which joint each hangs on."""
        if self.ruler is None:
            self.ruler = self.measure_stick()
        self.ruler.set_skinned_asset_and_update(None)       # the same mesh again is ignored, although its joints have moved
        self.ruler.set_skinned_asset_and_update(mesh)
        names = [str(self.ruler.get_bone_name(number)) for number in range(self.ruler.get_num_bones())]
        kept = [name for name in names if not name.startswith(("ik_", "VB ")) and name != "root"]
        places, parents = {}, {}
        for name in kept:
            at = self.ruler.get_bone_location_by_name(name, unreal.BoneSpaces.COMPONENT_SPACE)
            places[name], parents[name] = (at.x, at.y, at.z), str(self.ruler.get_parent_bone(name))
        return places, parents

    def measure_stick(self):
        holder = self.actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -5000))
        subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        root = subsystem.k2_gather_subobject_data_for_instance(holder)[0]
        _, why = subsystem.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.PoseableMeshComponent))
        part = holder.get_component_by_class(unreal.PoseableMeshComponent)
        if not part:
            raise RuntimeError(f"no poseable mesh could be made: {why}")
        return part

    def mannequin(self) -> str:
        mesh = unreal.load_asset(MANNEQUIN)
        places, parents = self.joints(mesh)
        shape = unreal.DynamicMesh()
        unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
            mesh, shape, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
        box = unreal.GeometryScript_MeshQueries.get_mesh_bounding_box(shape)
        self.manny = {"joints": places, "parents": parents, "height": box.max.z - box.min.z}
        absent = [joint for joint in (*KEY_JOINTS, "neck_01") if joint not in places]
        if absent or not 150 < self.manny["height"] < 210:
            raise RuntimeError(f"joints not found: {absent}; height {self.manny['height']:.1f} cm")
        self.numbers["mannequin"] = {"height": round(self.manny["height"], 2), "joints": {n: [round(v, 2) for v in p] for n, p in places.items()}}
        rest = self.numbers["mannequin"]["rest"] = {}
        for number in range(self.ruler.get_num_bones()):        # every bone, the ones `joints` leaves out too: Blender needs the whole skeleton
            bone = str(self.ruler.get_bone_name(number))
            pose = self.ruler.get_bone_transform_by_name(bone, unreal.BoneSpaces.COMPONENT_SPACE)
            at, turn = pose.translation, pose.rotation
            rest[bone] = {"parent": str(self.ruler.get_parent_bone(bone)), "at": [round(float(v), 4) for v in (at.x, at.y, at.z)],
                          "turned": [round(float(v), 6) for v in (turn.x, turn.y, turn.z, turn.w)]}
        file = self.folder / "mannequin" / "SKM_Manny_Simple.fbx"
        as_file = f"{file.stat().st_size:,} bytes" if self.written(mesh, file, unreal.FbxExportOption()) else "NOT WRITTEN"
        return f"{len(places)} joints, {self.manny['height']:.1f} cm tall; the rest pose of {len(rest)} bones; {file.name}: {as_file}"

    def constrain(self, name: str, values: dict) -> dict:
        """Sets these body constraints and takes every other one off; gives back what each now measures or is told."""
        character = self.characters[name]
        constraints = list(self.sub.get_body_constraints(character, False))
        real = [str(constraint.name) for constraint in constraints]
        unknown = [title for title in values if title not in real]
        if unknown:
            raise RuntimeError(f"the plug-in has no body constraint {unknown}; it has {real}")
        # WHAT THE TOOL TAKES for each constraint, as it says itself for this character: nothing else says how far a number may be told.
        self.numbers.setdefault("ranges", {})[name] = {str(constraint.name): [round(constraint.min_measurement, 2), round(constraint.max_measurement, 2)]
                                                       for constraint in constraints}
        for constraint in constraints:
            title = str(constraint.name)
            constraint.is_active = title in values
            if title in values:
                low, high = constraint.min_measurement, constraint.max_measurement
                value = low + (high - low) * values[title] if title in SHAPE else values[title]
                constraint.target_measurement = min(max(value, low), high)
        self.sub.set_body_constraints(character, constraints)
        return {str(constraint.name): constraint.target_measurement for constraint in self.sub.get_body_constraints(character, False)}

    def shape(self, name: str):
        """Finds the three shape values whose measures come nearest to TARGETS[name]. The plug-in is asked after every try."""
        tall = self.manny["height"] if self.manny else HEIGHT
        began = time.monotonic()
        share = SHAPE_SECONDS * len(self.order) / len(BUILDS)             # one build again has a sixth of the minute, not all of it
        until = began + max(0.0, share - self.shape_took) / (len(self.order) - self.order.index(name))
        search = nearest(TARGETS[name], [2.0 if title in DOUBLE else 1.0 for title in MEASURED], BUILDS[name][1:], lambda: time.monotonic() < until)
        values, found = next(search), None
        while found is None:
            measured = self.constrain(name, {**dict(zip(SHAPE, values, strict=True)), "Height": tall})
            yield
            try:
                values = search.send([measured[title] for title in MEASURED])
            except StopIteration as done:
                found = done.value
        values, _, tries = found
        measured = self.constrain(name, {**dict(zip(SHAPE, values, strict=True)), "Height": tall})      # the best once more: it is what stays
        self.sub.commit_body_state(self.characters[name])
        unreal.MetaHumanGeneratorSubsystemWrapper.reset_neck_to_body(self.characters[name])
        yield
        took = time.monotonic() - began
        self.shape_took += took
        here = self.numbers["builds"][name]
        here["shape"] = {title: round(value, 4) for title, value in zip(SHAPE, values, strict=True)}
        here["target"] = dict(zip(MEASURED, TARGETS[name], strict=True))
        here["reached"] = {title: round(measured[title], 2) for title in MEASURED}
        here["off"] = {title: round(here["reached"][title] - here["target"][title], 2) for title in MEASURED}
        here["outside"] = [title for title in MEASURED if abs(here["off"][title]) > TOLERANCE]
        here["tries"], here["seconds"] = tries, round(took, 1)
        here["measures"] = {title: round(v, 2) for title, v in self.constrain_nothing(name).items()}
        return (f"target {here['target']}; reached {here['reached']}; values {here['shape']} after {tries} tries in {took:.1f} s; "
                f"more than {TOLERANCE:.0f} cm off: {here['outside'] or 'none'}")

    def constrain_nothing(self, name: str) -> dict:
        return {str(constraint.name): constraint.target_measurement for constraint in self.sub.get_body_constraints(self.characters[name], False)}

    def shape_as_told(self, name: str, told: dict, record: str = ""):
        """The shape of the character `name` as it is told: Epic's three shape values fixed (shares of their ranges), the height the
        mannequin's, and each girth pinned in Epic's own body tool, which fits the body to them. The numbers go into the record under
        `record`, or under the character's own name.

        WHAT A PINNED GIRTH REALLY MEASURES AFTERWARDS IS NOT TO BE HAD FROM PYTHON: the tool answers a pinned constraint with the value
        it was told (its editor reads the real one through `GetMeasurement`, which Python does not have). The record holds what was
        told, what the tool took after keeping each inside its own range, and every measure that was not pinned.
        """
        began = time.monotonic()
        told = {"Height": self.manny["height"] if self.manny else HEIGHT, **told}
        taken = self.constrain(name, told)
        yield
        self.sub.commit_body_state(self.characters[name])
        unreal.MetaHumanGeneratorSubsystemWrapper.reset_neck_to_body(self.characters[name])
        yield
        here = self.numbers["builds"].setdefault(record or name, {})
        here["told"] = {title: round(float(value), 4) for title, value in told.items()}
        here["taken"] = {title: round(float(taken[title]), 4) for title in told}
        here["kept inside its range"] = [title for title in told if title not in SHAPE and abs(taken[title] - told[title]) > 0.05]
        here["measures"] = {title: round(v, 2) for title, v in self.constrain_nothing(name).items()}
        here["seconds"] = round(time.monotonic() - began, 1)
        return (f"told {here['told']}; taken {here['taken']}; kept inside its range: {here['kept inside its range'] or 'none'}; "
                f"not pinned: {({title: value for title, value in here['measures'].items() if title not in told})}")

    def raw(self, file: str):
        """The points `main` read out of one of Epic's files, as numbers in a row: x, y, z of the first, of the second, and so on."""
        import array

        numbers = array.array("f")
        numbers.frombytes((self.folder / POINTS / f"{file}.bin").read_bytes())
        return numbers

    def fitted(self, name: str, shape: str) -> str:
        """Epic's own person `shape` (EPIC_PEOPLE) of the sex of the character `name`: the tool's body is fitted onto its points and
        takes its joints. The points lie in the file's axes; the engine's are found once, by the archetype, which the tool gives
        itself: the order and the signs of the three axes with which the archetype read outside lies on it."""
        import itertools

        began, who = time.monotonic(), self.characters[name]
        engine = pathlib.Path(os.environ[ENGINE])
        if self.axes is None:
            code, theirs = self.sub.get_mesh_for_body_conforming_from_dna(who, str(engine / ARCHETYPE), "")
            ours = self.raw("archetype")
            if len(ours) != 3 * len(theirs):
                raise RuntimeError(f"the archetype read outside has {len(ours) // 3} points, the tool's {len(theirs)} ({code})")
            best = None
            for order in itertools.permutations(range(3)):
                for sign in itertools.product((1, -1), repeat=3):
                    off = max(abs(sign[axis] * ours[3 * point + order[axis]] - (theirs[point].x, theirs[point].y, theirs[point].z)[axis])
                              for point in range(0, len(theirs), 211) for axis in range(3))
                    if best is None or off < best[0]:
                        best = (off, order, sign)
            if best[0] > AXES_APART:
                raise RuntimeError(f"no order of the axes lays the archetype read outside on the tool's: the best is {best[0]:.3f} cm off")
            self.axes = best
            self.numbers["axes"] = {"order": list(best[1]), "signs": list(best[2]), "cm off": round(best[0], 4), "points": len(theirs)}
        _, order, sign = self.axes
        file = epic_file(sex_of(name), shape)
        ours = self.raw(file)
        points = [unreal.Vector3f(*(sign[axis] * ours[3 * point + order[axis]] for axis in range(3))) for point in range(len(ours) // 3)]
        code, places, turns = self.sub.get_joints_for_body_conforming_from_dna(str(engine / EPIC_BODIES / f"{file}.dna"))
        if not self.sub.conform_body_to_target(who, points, turns, target_is_in_a_pose=True, estimate_joints_from_mesh=False):
            raise RuntimeError(f"the tool did not fit its body onto {file} ({len(points)} points, {len(places)} joints, {code})")
        self.sub.commit_body_state(who)
        unreal.MetaHumanGeneratorSubsystemWrapper.reset_neck_to_body(who)
        here = self.numbers["builds"].setdefault(f"{name.split('_')[0]}_{shape}", {})
        here.update({"fitted onto": file, "points": len(points), "joints": len(places),
                     "measures": {title: round(v, 2) for title, v in self.constrain_nothing(name).items()}, "seconds": round(time.monotonic() - began, 1)})
        return f"fitted onto {file}: {len(points)} points, {len(places)} joints; the tool measures {here['measures']}"

    def against(self, name: str) -> str:
        """Every joint this build and the mannequin share, side by side, in bodies.json; the ones that matter in the record."""
        ours, _ = self.joints(self.bodies[name])
        theirs = self.manny["joints"]
        shared = {joint: at for joint, at in ours.items() if joint in theirs}
        moved = turned(shared, {joint: theirs[joint] for joint in shared}, self.manny["parents"])
        self.numbers["builds"][name]["joints"] = {joint: {
            "at": [round(v, 2) for v in at], "mannequin": [round(v, 2) for v in theirs[joint]],
            "off": [round(a - b, 2) for a, b in zip(at, theirs[joint], strict=True)], "cm": round(apart(at, theirs[joint]), 2),
            "turned": round(apart(moved[joint], theirs[joint]), 2)} for joint, at in shared.items()}
        table = self.numbers["builds"][name]["joints"]
        self.numbers["builds"][name]["only the mannequin has"] = sorted(set(theirs) - set(ours))
        far = [joint for joint in KEY_JOINTS if table[joint]["turned"] > NEAR_ENOUGH]
        return ("cm from the mannequin, as the rest poses stand / with the limbs turned its way: "
                + ", ".join(f"{joint} {table[joint]['cm']} / {table[joint]['turned']}" for joint in KEY_JOINTS)
                + f"; still over {NEAR_ENOUGH:.0f} cm when turned: {far or 'none'}")

    def again(self, name: str) -> str:
        """Assembled once more, on the fitted body: the hair's binding is made for the head as it is now."""
        self.sub.assemble_for_preview(self.characters[name])
        self.move(name, self.place(name))
        body = self.part(name, "Body").get_skeletal_mesh_asset()
        same = body == self.bodies[name]
        self.bodies[name] = body
        # Which hair, beard and brows THIS build wears: the hair's files are written once for all, and Blender has to know whose they are.
        self.numbers["builds"][name]["worn"] = {str(part.get_name()): str(part.get_editor_property("groom_asset").get_name()) for part in self.grooms(name)}
        return (f"assembled on {body.get_name()}{'' if same else ', ANOTHER MESH THAN THE FITTED ONE'}; worn: {[p.get_name() for p in self.grooms(name)]}; "
                + (self.against(name) if self.manny else "not measured against the mannequin"))

    def geometry(self, name: str, parts: tuple = ("Body", "Head", "FullBody"), folder: pathlib.Path | None = None, stem: str = "") -> str:
        """The character's meshes as FBX: `<name>/<name>_<part>.fbx`, or `<folder>/<stem>_<part>.fbx` when those are given."""
        parameters = unreal.MetaHumanGeometryExportParams()
        parameters.project_path = f"{ROOT}/Geo"
        asked = {"Body": "body_skeletal_mesh", "Head": "head_skeletal_mesh", "FullBody": "full_body_skeletal_mesh"}
        for part, value in asked.items():
            parameters.set_editor_property(value, part in parts)
        parameters.set_editor_property("overwrite_existing_assets", True)
        unreal.MetaHumanCharacterExportBlueprintLibrary.export_geometry(self.characters[name], parameters)
        said = {}
        for part in parts:
            mesh, file = unreal.load_asset(f"{ROOT}/Geo/MHC_{name}_{part}"), (folder or self.folder / name) / f"{stem or name}_{part}.fbx"
            said[part] = f"{file.stat().st_size:,} bytes" if mesh and self.written(mesh, file, unreal.FbxExportOption()) else "NOT WRITTEN"
        if "NOT WRITTEN" in said.values():
            raise RuntimeError(f"export_geometry left: {said}")
        return str(said)

    # ------------------------------------------------------------------------------------------------ the pictures

    def studio(self) -> str:
        unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
        self.actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        # The figures look towards +y, so a viewer has +x on his right. Main light from his front left, fill from his
        # front right, a cold one from behind.
        for pitch, yaw, strength, colour, soft in ((-40, -45, 4.0, WHITE, 5.0), (-20, -135, 0.9, WHITE, 5.0), (-35, 90, 0.8, COLD, 1.0)):
            sun = self.actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(roll=0, pitch=pitch, yaw=yaw))
            light = sun.get_component_by_class(unreal.DirectionalLightComponent)
            light.set_mobility(unreal.ComponentMobility.MOVABLE)
            light.set_intensity(strength)
            light.set_light_color(unreal.LinearColor(*colour, 1.0))
            light.set_light_source_angle(soft)
        floor = self.actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -5))
        floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
        floor.set_actor_scale3d(unreal.Vector(30, 30, 0.1))
        self.floor = floor
        self.camera = self.actors.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, 0))
        self.eye = self.camera.get_component_by_class(unreal.SceneCaptureComponent2D)
        self.eye.set_editor_property("capture_every_frame", False)
        self.eye.set_editor_property("always_persist_rendering_state", True)     # or every look starts from nothing
        make, kinds = unreal.RenderingLibrary.create_render_target2d, unreal.TextureRenderTargetFormat
        self.square = make(self.world, 1280, 1280, kinds.RTF_RGBA8_SRGB)
        self.broad = make(self.world, 2560, 1080, kinds.RTF_RGBA8_SRGB)
        return "an empty level that is never saved, a soft main light, a fill, a cold one from behind, a floor, one camera"

    def aim(self, at, eye, wide: float, target, bias: float, alone: tuple = ()) -> None:
        """Turns the camera. With `alone`, everything else that was placed is not drawn; the floor always is."""
        self.eye.set_editor_property("projection_type", unreal.CameraProjectionMode.PERSPECTIVE)
        self.eye.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        self.eye.set_editor_property("primitive_render_mode", unreal.SceneCapturePrimitiveRenderMode.PRM_RENDER_SCENE_PRIMITIVES)
        self.eye.clear_show_only_components()
        self.eye.clear_hidden_components()
        for key, actor in self.placed.items():
            if alone and key not in alone:
                self.eye.hide_actor_components(actor)
        self.eye.set_editor_property("fov_angle", wide)
        settings = self.eye.get_editor_property("post_process_settings")
        settings.set_editor_property("override_auto_exposure_method", True)
        settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
        settings.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
        settings.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
        settings.set_editor_property("override_auto_exposure_bias", True)
        settings.set_editor_property("auto_exposure_bias", bias)
        self.eye.set_editor_property("post_process_settings", settings)
        self.eye.set_editor_property("texture_target", target)
        self.camera.set_actor_location_and_rotation(eye, unreal.MathLibrary.find_look_at_rotation(eye, at), False, True)
        self.eye.set_editor_property("camera_cut_this_frame", True)

    def look(self, times: int = PICTURE_TICKS):
        """The camera looks once a tick, so that what this view needs can arrive between two looks."""
        for _ in range(times):
            self.eye.capture_scene()
            yield

    def bright(self, target, x: int, y: int, size: int) -> float:
        """The mean of a square of the last look, 0 .. 255. The engine takes the last two numbers as WIDTH and HEIGHT."""
        points = unreal.RenderingLibrary.read_render_target_raw_pixel_area(self.world, target, x, y, size, size, True)
        if not points:
            raise RuntimeError("the picture could not be read back")
        return sum(point.r + point.g + point.b for point in points) / (3.0 * len(points))

    def light_to(self, goal: float, view, x: int, y: int, size: int):
        """Opens or closes the camera until this square of this view is as bright as wanted; at most six times."""
        at, eye, wide, target, light, alone = view
        seen, best = [], (BIG, self.bias[light])
        for _ in range(6):
            self.aim(at, eye, wide, target, self.bias[light], alone)
            yield from self.look(6)
            now = self.bright(target, x, y, size)
            seen.append(round(now))
            if abs(now - goal) < best[0]:
                best = (abs(now - goal), self.bias[light])
            if best[0] <= 5.0:
                break
            stops = 2.2 * math.log2(goal / max(now, 2.0))      # a picture's 255 steps follow the light to the power 1 / 2.2
            self.bias[light] = max(-10.0, min(10.0, self.bias[light] + max(-3.0, min(3.0, stops))))
        self.bias[light] = best[1]      # the best one seen: a view that does not answer must not end white
        return f"measured {seen} of 255, wanted {goal:.0f}; exposure {self.bias[light]:+.2f} stops"

    def only(self, component) -> None:
        self.eye.set_editor_property("primitive_render_mode", unreal.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
        self.eye.clear_hidden_components()
        self.eye.clear_show_only_components()
        self.eye.show_only_component(component)

    def head_view(self, name: str):
        x, z = self.place(name), self.head_height(name)
        return unreal.Vector(x, 8, z), unreal.Vector(x, 108, z), 35.0, self.square, "near", (name,)

    def row_view(self):
        """All six, 7.5 m wide, from as far as that takes."""
        return unreal.Vector(0, 0, 90), unreal.Vector(0, 700, 110), 56.0, self.broad, "near", ()

    def game_view(self, metres: int):
        """The game's camera: 60 degrees down, 90 degrees wide."""
        return unreal.Vector(0, 0, 90), unreal.Vector(0, metres * 50.0, 90 + metres * 86.6), 90.0, self.broad, "game", ()

    def pictures(self, views: dict):
        for name, (at, eye, wide, target, light, alone) in views.items():
            self.aim(at, eye, wide, target, self.bias[light], alone)
            yield from self.look()
            unreal.RenderingLibrary.export_render_target(self.world, target, str(self.folder / "look"), f"{name}.png")
        missing = [name for name in views if not (self.folder / "look" / f"{name}.png").is_file()]
        if missing or not views:
            raise RuntimeError(f"not written: {missing or 'nobody stands there'}")
        return f"{len(views)} pictures: {sorted(views)}"

    def from_the_side(self):
        """Each figure turns a quarter, so that nobody stands before another; the light falls on the side that is seen."""
        try:
            for name in self.shown():
                self.move(name, self.place(name), 90.0)
            self.refresh_hair()
            return (yield from self.pictures({"row_side": self.row_view()}))
        finally:
            for name in self.shown():
                self.move(name, self.place(name))
            self.refresh_hair()

    def let_it_tick(self, since: float, seconds: float):
        while self.ticked - since < seconds:
            yield
        return f"{self.ticked - since:.0f} s"

    # ------------------------------------------------------------------------------------------------ the order

    def loaded(self) -> str:
        """Waits, in one call, for shaders, meshes and textures. It cannot be broken off: HARD_LIMIT is what guards it."""
        for name in self.shown():
            self.placed[name].prestream_textures(HARD_LIMIT, True, 0)
        began = time.monotonic()
        unreal.AutomationLibrary.finish_loading_before_screenshot()
        return f"{time.monotonic() - began:.0f} s"

    def run_sliders(self):
        """WHAT THE ENDS OF THE SLIDERS ARE MADE OF (`--shapes S`, `slider_plan`): each part with its body and head as FBX straight
        from Epic's tool, and nothing else: no skin, no hair, no figure, no picture. A character's meshes are those of its editing
        data, which the body tool changes and `export_geometry` copies, so nothing has to be assembled for them."""
        if not (yield from self.do("the plug-in and the folders", self.begin)):
            return
        for key, face, shapes in slider_plan(self.sex, self.faces):
            if not (yield from self.do(f"{key}: a character with the face of {FACES[face]}", lambda key=key: self.a_character(key))):
                continue
            told = told_bodies(sex_of(face))
            for shape in shapes:
                part = f"{face}_{shape}"
                if shape in EPIC_PEOPLE:
                    worked = yield from self.do(f"{part}: Epic's own person, the tool's body fitted onto it", lambda key=key, shape=shape: self.fitted(key, shape), 90.0)
                else:
                    worked = yield from self.do(f"{part}: its shape as told", lambda key=key, shape=shape, part=part, told=told: self.shape_as_told(key, told[shape], part), 90.0)
                if worked:
                    yield from self.do(f"{part}: body and head as FBX",
                                       lambda key=key, face=face, shape=shape: self.geometry(key, ("Body", "Head"), self.folder / "parts" / face, shape))
            # EVERY OPEN CHARACTER keeps Epic's whole body model in memory: each is closed when its files are out.
            yield from self.do(f"{key}: closed", lambda key=key: self.sub.remove_object_to_edit(self.characters.pop(key)) and None)
        self.step("ended", lambda: "nothing was saved, nothing was sent, no sign-in was tried")

    def run(self):
        """One yield a tick. The textures of the first build come first: they decide whether anybody has to sign in."""
        if self.shapes:
            yield from self.run_sliders()
            return
        if self.looks:
            yield from self.run_looks()
            return
        if not (yield from self.do("the plug-in and the folders", self.begin)) or not (yield from self.do("a level for the pictures", self.studio)):
            return
        for number, name in enumerate(self.order):
            if not (yield from self.do(f"{name}: a character with a face from the presets", lambda name=name: self.a_character(name))):
                continue
            yield from self.do(f"{name}: skin", lambda name=name: self.skin(name))
            yield from self.do(f"{name}: no make-up", lambda name=name: self.no_make_up(name))
            yield from self.do(f"{name}: hair", lambda name=name: self.hair(name))
            if not (yield from self.do(f"{name}: assembled, and a figure of it", lambda name=name: self.figure(name))):
                self.placed.pop(name, None)
                continue
            if number == 0:
                yield from self.do("shaders, meshes and textures of the first figure", self.loaded)
                yield from self.do(f"POINT 1, {name}: its textures as files", lambda name=name: self.textures(name), 120.0)
                yield from self.do(f"{name}: its colours as the materials show them", lambda name=name: self.colours(name))
                if not (yield from self.do("the mannequin's joints", self.mannequin)):
                    self.manny = None
            if name in TOLD:
                yield from self.do(f"{name}: its shape as told", lambda name=name: self.shape_as_told(name, TOLD[name]), 90.0)
            else:
                yield from self.do(f"{name}: its shape by measure", lambda name=name: self.shape(name), 90.0)
            yield from self.do(f"{name}: assembled on that body", lambda name=name: self.again(name))
            yield from self.do(f"{name}: body and head as FBX", lambda name=name: self.geometry(name))
        yield from self.do("the hair as card meshes", self.hair_files, 90.0)
        since = self.ticked
        yield from self.do("shaders, meshes and textures of all figures", self.loaded)
        yield from self.do(f"the editor ticks {TICKING:.0f} s", lambda: self.let_it_tick(since, TICKING), TICKING + 25)
        yield from self.do("the hair set up where the figures stand", self.refresh_hair)
        if self.shown():
            yield from self.do("the light for the game's view, by the floor", lambda: self.light_to(FLOOR_GOAL, self.game_view(8), 200, 800, 64))
            yield from self.do("the light for the near pictures, by a face", lambda: self.light_to(FACE_GOAL, self.head_view(self.shown()[0]), 560, 560, 160))
        # THE ROW'S PICTURES ARE OF ALL SIX: a run of some builds takes its heads and leaves the row's as they are.
        whole = len(self.order) == len(BUILDS)
        yield from self.do("pictures: the row, each head, the game's view" if whole else "pictures: each head", lambda: self.pictures(
            {**({"row_front": self.row_view()} if whole else {}), **{f"head_{name}": self.head_view(name) for name in self.shown()},
             **({f"row_game_{metres}m": self.game_view(metres) for metres in (8, 5)} if whole else {})} if self.shown() else {}))
        if whole:
            yield from self.do("a picture of the row from the side", self.from_the_side)
        for name in [*self.shown()[1:], *self.shown()[:1]]:    # the first once more, last: its colours were drawn before its skin was calculated
            yield from self.do(f"{name}: its textures as files", lambda name=name: self.textures(name, afresh=name == self.shown()[0]))
            yield from self.do(f"{name}: its colours as the materials show them", lambda name=name: self.colours(name))
        for character in self.characters.values():
            try:
                self.sub.remove_object_to_edit(character)
            except Exception:  # noqa: BLE001, S110
                pass
        self.step("ended", lambda: "nothing was saved, nothing was sent, no sign-in was tried")


class Ticks:
    """Works the order off, one `yield` a tick, and lets the editor close when it is over, however it ends."""

    def __init__(self, bodies: Bodies, soft: float = SOFT_LIMIT) -> None:
        self.bodies, self.soft, self.began = bodies, soft, time.monotonic()
        self.going, self.over = None, False

    def begin(self) -> None:
        unreal.EditorPythonScripting.set_keep_python_script_alive(True)
        try:
            self.going = self.bodies.run()
            unreal.register_ticker_callback(self.tick)
        except BaseException:
            self.end()
            raise

    def tick(self, seconds: float) -> bool:
        """The engine calls this once a tick; False says never again. No error may leave it: the engine would log it and go on."""
        if self.over:
            return False
        try:
            self.bodies.ticks += 1
            self.bodies.ticked += min(seconds, 1.0)      # a long standstill is not a second of ticking
            if time.monotonic() - self.began > self.soft:
                self.going.close()
                self.bodies.step("THE TIME WAS UP", self.time_is_up)
            else:
                next(self.going)
                return True
        except StopIteration:
            pass
        except BaseException:  # noqa: BLE001 - the record must say so, whatever broke
            self.write_crash()
        self.end()
        return False

    def time_is_up(self) -> str:
        raise TimeoutError(f"after {self.soft:.0f} s no further step was begun; what is above is all there is")

    def write_crash(self) -> None:
        try:
            (self.bodies.folder / "crash.txt").write_text(traceback.format_exc(), encoding="utf-8")
        except OSError:
            pass

    def end(self) -> None:
        """The editor closes itself on its next tick once this flag is back (EditorPythonExecuter.cpp)."""
        self.over = True
        unreal.EditorPythonScripting.set_keep_python_script_alive(False)


def in_the_editor() -> None:
    folder = pathlib.Path(os.environ[FOLDER])
    # Its own thread in C, so it ends the process even while a call into the engine holds Python. The file says where it hung.
    watch = open(folder / "hung.txt", "w", encoding="utf-8")  # noqa: SIM115 - it must stay open as long as the editor
    faulthandler.dump_traceback_later(HARD_LIMIT, exit=True, file=watch)
    in_the_editor.kept = watch
    try:
        Ticks(Bodies(folder, tuple(name for name in os.environ.get(ONLY, "").split(",") if name),
                     tuple(letter for letter in os.environ.get(SHAPES, "").split(",") if letter), os.environ.get(SEX, ""),
                     os.environ.get(LOOKS, ""), tuple(face for face in os.environ.get(ONLY_FACES, "").split(",") if face))).begin()
    except Exception:  # noqa: BLE001 - the record must say so, whatever broke
        (folder / "crash.txt").write_text(traceback.format_exc(), encoding="utf-8")
        raise


# ----------------------------------------------------------------------------------------------- outside the editor


def compared(folder: pathlib.Path) -> list[str]:
    """What only the finished files can say: are drawn textures true, and which way round do the materials' colours lie."""
    from PIL import Image, ImageChops, ImageStat

    def small(file: pathlib.Path):
        return Image.open(file).convert("RGB").resize((128, 128), Image.Resampling.BOX)

    def differ(a, b) -> float:
        return sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3.0

    said, place = [], folder / "textures"
    numbers = json.loads((folder / "bodies.json").read_text(encoding="utf-8"))
    for entry in numbers.get("files", []):
        if entry.get("twice") and (place / entry["twice"]).is_file():
            said.append(f"{entry['file']} drawn against its source: {differ(small(place / entry['file']), small(place / entry['twice'])):.1f} of 255 apart "
                        f"({'a colour' if entry['colour'] else 'a mask'}; over 3 means that drawn textures of this kind are not true)")
            (place / entry["twice"]).unlink()
    ways = [None, *Image.Transpose]
    for name, found in numbers["textures"].items():
        for part, slot in (("head", "Face head_shader_shader"), ("body", "Body body_shader_shader")):
            raw, seen = found.get(slot, {}).get("textures", {}).get("Basecolor"), place / f"{name}_{part}_colour.png"
            if not raw or not seen.is_file():
                continue
            theirs, ours = small(place / raw), small(seen)
            marks = [differ(theirs, ours if way is None else ours.transpose(way)) for way in ways]
            best = min(range(len(ways)), key=marks.__getitem__)
            if best:
                with Image.open(seen) as picture:
                    right = picture.convert("RGB").transpose(ways[best])
                right.save(seen)
            said.append(f"{seen.name}: {'lay right' if not best else f'was turned ({ways[best].name})'}, {marks[best]:.1f} of 255 from {raw}, next best way {sorted(marks)[1]:.1f}")
    return said


def in_a_repository(folder: pathlib.Path) -> bool:
    return any((place / ".git").exists() for place in [folder.resolve(), *folder.resolve().parents])


def command(project: pathlib.Path, folder: pathlib.Path, editor: pathlib.Path, switch_off: str, plugins: tuple = PLUGINS) -> list[str]:
    """THE WHOLE EDITOR, not the commandlet: export_geometry tells the content browser of its new assets, and a commandlet
    has no Slate application for that (the first turn ended there with "Assertion failed: CurrentApplication.IsValid()").
    `-ExecutePythonScript` runs the script once the asset registry has loaded and then closes the editor by itself
    (EditorPythonExecuter.cpp); `-RenderOffscreen` keeps every window off the screen."""
    return [str(editor), str(project), f"-ExecutePythonScript={pathlib.Path(__file__).resolve()}", f"-abslog={folder / 'editor.log'}",
            f"-EnablePlugins={','.join(plugins)}", "-RenderOffscreen", "-unattended", "-nopause", "-nosplash", "-nosound", switch_off]


def smaller(folder: pathlib.Path, wide: int = PAINT_WIDE) -> list[str]:
    """Every picture of `folder` wider than `wide`, made that wide where it lies; answers their names."""
    from PIL import Image

    done = []
    for file in sorted(folder.glob("*.png")):
        with Image.open(file) as picture:
            if picture.width <= wide:
                continue
            # EACH CHANNEL BY ITSELF: the skin reads numbers out of them, and a picture with a fourth channel is made smaller as a
            # colour under that channel otherwise, which changes the other three and empties them where the fourth is nought.
            size = (wide, round(picture.height * wide / picture.width))
            small = Image.merge(picture.mode, [channel.resize(size, Image.LANCZOS) for channel in picture.split()])
        small.save(file)
        done.append(file.name)
    return done


def main(arguments: list[str]) -> int:
    import argparse
    import shutil
    import subprocess

    here = pathlib.Path(__file__).resolve().parents[1]
    sys.path[:0] = [str(here / "tools"), str(here / "tools" / "models")]
    import unreal_build

    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--project", type=pathlib.Path, default=here / "game" / "Cataclysm.uproject")
    parser.add_argument("--folder", type=pathlib.Path, default=pathlib.Path("C:/pc1_shots/bodies"))
    parser.add_argument("--only", action="append", choices=list(BUILDS), default=[],
                        help="make this build again and keep the others as the last whole run left them; may be given more than once")
    parser.add_argument("--shapes", default="", help="S: what the ends of the body's sliders are made of and nothing else, body and head as FBX in "
                                                     "<folder>/shapes/parts, for both sexes and all six faces; and then the ends themselves, <folder>/shapes/<Sex>_ends.npz")
    parser.add_argument("--sex", choices=tuple(SLIDER_FACES), default="",
                        help="with --shapes S: the parts and the ends of this sex alone; the other sex's files and numbers stay as the last run left them")
    parser.add_argument("--faces", default="",
                        help="with --shapes S: only these faces (commas between them), each on the five told bodies, into <folder>/shapes/parts/<Face>; every "
                             "other file stays and the ends are not summed. For faces added to bodies that stand, in portions of about ten")
    parser.add_argument("--looks", choices=LOOKS_OF, default="",
                        help="the faces' skins and nothing else, into <folder>/looks: survey asks Epic's field of skin tones on one face, skins draws "
                             "every face's colour picture in the eight tones of TONES")
    given = parser.parse_args(arguments)
    project, folder = given.project.resolve(), given.folder.resolve()
    shapes = [letter for letter in given.shapes.split(",") if letter]
    if shapes not in ([], list(LETTERS)):
        print(f"REFUSED: --shapes takes S (what the ends of the sliders are made of) and was given {given.shapes!r}.")
        return 2
    if given.looks and (shapes or given.only or given.sex):
        print("REFUSED: --looks makes the faces' skins and nothing else; it goes with neither --shapes nor --only nor --sex.")
        return 2
    if given.sex and not shapes:
        print("REFUSED: --sex chooses among the shapes called S, and is given with --shapes S.")
        return 2
    faces = [face for face in given.faces.split(",") if face]
    if faces and (not (shapes or given.looks == "skins") or given.sex or len(set(faces)) != len(faces) or any(face not in FACES for face in faces)):
        print(f"REFUSED: --faces goes with --shapes S or with --looks skins, without --sex, and names each face once, of {', '.join(FACES)}.")
        return 2
    if in_a_repository(folder):
        print(f"REFUSED: {folder} lies inside a git repository, and MetaHuman files never go into one.")
        return 2
    if not (project.parent / "Binaries" / "Win64" / "UnrealEditor-Cataclysm.dll").is_file():
        print(f"REFUSED: {project.parent} has no built editor module. Give --project a checkout that is built.")
        return 2
    left = project.parent / "Content" / OWN
    if left.exists():
        print(f"REFUSED: {left} exists already. This script never saves there, so it is not this script's: look at it first.")
        return 2
    sexes = [sex for sex in SLIDER_FACES if not given.sex or sex == given.sex]
    people = {"archetype": unreal_build.ENGINE_ROOT / ARCHETYPE,
              **{epic_file(sex, shape): unreal_build.ENGINE_ROOT / EPIC_BODIES / f"{epic_file(sex, shape)}.dna" for sex in sexes for shape in EPIC_PEOPLE}}
    if shapes:      # A FOLDER OF THEIR OWN: the six that stand, their numbers and their record stay as they are
        gone = [str(file) for file in people.values() if not file.is_file()]
        if gone:
            print(f"REFUSED: this engine has no {gone}. Epic's own people come with the MetaHumanCharacter plug-in.")
            return 2
        folder = folder / "shapes"
    elif given.looks:   # A FOLDER OF THEIR OWN AS WELL: a run without --only takes every picture and card mesh of the six away first
        folder = folder / "looks"
    elif given.only and not (folder / "bodies.json").is_file():
        print(f"REFUSED: --only keeps the other builds of the last whole run, and {folder} has no bodies.json of one.")
        return 2
    folder.mkdir(parents=True, exist_ok=True)
    for old in ("steps.json", "steps.txt", *(() if (given.only and not shapes) or given.sex or faces else ("bodies.json",)), "crash.txt", "hung.txt", "editor.log"):
        (folder / old).unlink(missing_ok=True)
    own = [*(folder / name for name in ("textures", "look", "mannequin", *BUILDS)), *(folder / "hair").glob("*"), folder / "hair"]
    stale = [path for place in own for path in place.glob("*") if path.suffix in (".png", ".fbx")]
    if shapes:      # of the sexes made again: every part of their faces, and their ends
        import player_slider_ends

        stale = [*(path for face in FIRST_FACES if sex_of(face) in sexes for path in (folder / "parts" / face).glob("*.fbx")),
                 *(file for sex in sexes for one_skull in (True, False) for file in [player_slider_ends.file_of(folder, sex, one_skull)] if file.is_file())]
        if faces:   # ONLY THE FACES NAMED: every other face's parts and the ends stay as they are
            stale = [path for face in faces for path in (folder / "parts" / face).glob("*.fbx")]
    elif faces:     # `--looks skins` OF SOME FACES: their own pictures and tones, and nothing of the faces a run before made
        stale = [path for place in ("textures", "skins") for face in faces for path in (folder / place).glob(f"{face}_*.png")]
    elif given.only:      # of the builds made again: their folders, and the textures and the head's picture that carry their names
        stale = [path for path in stale if path.parent.name in given.only or path.stem.startswith(tuple(f"{name}_" for name in given.only))
                 or path.stem in tuple(f"head_{name}" for name in given.only)]
    for old in stale:                                                                                       # or an old file passes for a new one
        old.unlink()
    if shapes and not faces:      # EPIC'S OWN PEOPLE, as numbers beside the results: the editor's Python has no numpy to read them with
        (folder / POINTS).mkdir(exist_ok=True)
        for name, file in people.items():
            points_of_dna(file).tofile(folder / POINTS / f"{name}.bin")
    line = command(project, folder, unreal_build.ENGINE_ROOT / "Engine" / "Binaries" / "Win64" / "UnrealEditor.exe", unreal_build.MCP_SERVER_OFF,
                   (*PLUGINS, "MetaHumanCrowd") if given.looks else PLUGINS)
    print("Starting:", " ".join(f'"{part}"' if " " in part else part for part in line), flush=True)
    # NO TIMEOUT HERE, as for every start of the editor: the script inside ends itself (SOFT_LIMIT, HARD_LIMIT).
    world = {name: value for name, value in os.environ.items() if name != "PYTHONPATH"}
    ended = subprocess.run(line, env={**world, FOLDER: str(folder), ONLY: ",".join(given.only), SHAPES: ",".join(shapes), SEX: given.sex, LOOKS: given.looks,
                                      ONLY_FACES: ",".join(faces),
                                      ENGINE: str(unreal_build.ENGINE_ROOT)},
                           creationflags=unreal_build.BELOW_NORMAL, check=False)
    print(f"The editor ended with {ended.returncode}.")
    if given.looks == "grooms":
        print(f"paint pictures made {PAINT_WIDE} wide: {smaller(folder / 'paint')}")
    if left.exists():
        files = sorted(str(path.relative_to(left)) for path in left.rglob("*") if path.is_file())
        shutil.rmtree(left)
        print(f"DELETED {left}, which a step wrote although nothing was saved by this script: {files}")
    for trouble in ("crash.txt", "hung.txt"):
        if (folder / trouble).is_file() and (folder / trouble).stat().st_size:
            print(f"{trouble}:", (folder / trouble).read_text(encoding="utf-8", errors="replace"))
    steps = folder / "steps.txt"
    if not steps.is_file():
        print(f"NO STEP WAS RECORDED: the script did not start inside the editor. Read {folder / 'editor.log'}.")
        return 1
    print(steps.read_text(encoding="utf-8"))
    record = json.loads((folder / "steps.json").read_text(encoding="utf-8"))
    try:
        print("\n".join(["What the finished files say:", *(() if shapes or given.looks else compared(folder))]))
    except Exception as error:  # noqa: BLE001 - the run's own record stands without it
        print(f"THE FILES COULD NOT BE COMPARED: {type(error).__name__}: {error}")
    print(f"{sum(entry['result'] == 'worked' for entry in record)} of {len(record)} steps worked. Everything is in {folder}.")
    if not record or record[-1]["step"] != "ended":
        return 1
    if faces and given.looks:       # THE SKINS OF THE FACES NAMED: every tone of each as a file, and a new face's own pictures
        skins = json.loads((folder / "skins.json").read_text(encoding="utf-8")) if (folder / "skins.json").is_file() else {}
        own = json.loads((folder / "faces.json").read_text(encoding="utf-8")).get("textures", {}) if (folder / "faces.json").is_file() else {}
        gone = [f"{face} {tone}" for face in faces for tone in TONES
                if not (folder / "skins" / str(skins.get(face, {}).get("tones", {}).get(tone, {}).get("file", "none"))).is_file()]
        gone += [f"{face}'s own pictures" for face in faces if face not in FIRST_FACES and face not in own]
        print(f"NOT WRITTEN: {gone}" if gone else f"Every skin of {', '.join(faces)} is written.")
        return 1 if gone else 0
    if faces:       # THE PARTS OF THE FACES NAMED, and nothing summed: the ends are summed when every face's parts are there
        gone = [f"{face}/{shape}_{part}.fbx" for face in faces for shape in FIVE for part in ("Body", "Head") if not (folder / "parts" / face / f"{shape}_{part}.fbx").is_file()]
        print(f"NOT WRITTEN: {gone}" if gone else f"Every part of {', '.join(faces)} is written.")
        return 1 if gone else 0
    if shapes:      # THE ENDS THEMSELVES, worked out of the parts: sums, which run again without the editor whenever a share changes
        shutil.rmtree(folder / POINTS, ignore_errors=True)
        return player_slider_ends.main([str(folder), *sexes])
    return 0


if __name__ == "__main__":
    if unreal is not None and FOLDER in os.environ:
        in_the_editor()
    else:
        raise SystemExit(main(sys.argv[1:]))
