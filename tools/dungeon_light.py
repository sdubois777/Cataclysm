"""The light of the dungeon floors: every number of it in one place.

`tools/generate_dungeon_map.py` builds `L_Dungeon` with these, and `tools/dungeon_light_shots.py` photographs them. Plain numbers and no import, so
that the editor's Python and the ordinary one can both read the file. After a change, build the level again:

    python tools/run_editor_python.py tools/generate_dungeon_map.py

CHOSEN ON 2026-12-23 from pictures of the running game (`docs/DECISIONS.md`). THE THREE RULES, for the worlds that bring a light of their own:

1. DIRECTION. The sunlight goes to the lower right of the picture and falls at 45 degrees, so a wall's shade lies on the floor before it.
2. BRIGHTNESS. The sun and the sky make it dark and the camera's exposure does not, or fire, warnings and loot lose their white and yellow.
   Ground in the sun is 60 to 75 of 255.
3. THE SHADED SIDE. The sky light is strong and nearly without colour. A creature in a wall's shade is 45 or more, a shaded wall 28 or more.
"""

#: Where the sunlight goes, in degrees: 0 is up in the picture and 90 is right. And how steeply it falls.
SUN_YAW, SUN_PITCH = 150.0, 45.0
#: The engine's own sun has 10. This is one and a half stops less.
SUN_INTENSITY = round(10.0 * 2.0 ** -1.5, 4)
SUN_COLOUR = (1.0, 0.93, 0.84)
#: THE SKY LIGHT IS A PICTURE OF THE SKY, WHICH THE SUN LIGHTS: a weaker sun makes it weaker by the same share. Its colour takes away most of the
#: sky's blue; a light's colour cannot be above 1, so the intensity (6.5 x 1.28) gives back what the colour takes.
SKY_INTENSITY = 8.32
SKY_COLOUR = (1.0, 0.78, 0.58)
