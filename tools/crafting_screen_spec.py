"""The crafting screen's look, written down once: the approved mocks' style sheet as numbers.

WHAT THIS IS. The owner approved five mock images of the crafting screen on 2026-12-16 and asked on 2026-12-17 for the
screen to be "built the correct fancy way so they look good". The mocks are HTML pages drawn at 1920 by 1080 from a
style sheet (`make_mocks.py`, kept beside the mock images outside the repository), so every size and colour in them is
a number. This file holds those numbers, by the name the style sheet gives them, and nothing else.

WHO READS IT.
- `tools/generate_crafting_screen_assets.py`, inside the editor, writes them into the crafting screen's Widget
  Blueprints. It is the one place the screen's layout and style are written.
- `tools/compare_crafting_mocks.py` reads the colours to say what each sampled point should be.
- `tools/tests/test_the_crafting_screen_takes_its_colours_from_the_mocks.py` checks that the colours the C++ sets
  while the screen runs (`CataclysmCraftingLook.h`) are these, and that the inventory screen's panel, edge, ink and
  empty-cell grey are the same as the mocks'.

PLAIN STANDARD LIBRARY PYTHON, NO `unreal` IMPORT, so the tests can read it outside the editor.

SIZES ARE CSS PIXELS AT 1920 BY 1080. The generator turns a font size into Slate points with `PX_TO_POINTS` (a Slate
font size is in points at 96 dots an inch). Layout sizes are Slate units, which are pixels at 1080 lines high.
"""

# THE MOCKS' COLOURS, as the style sheet writes them (`#rrggbb`), by what they colour.
COLOURS = {
    # Behind the panel: the whole screen (`body`).
    "backdrop": "05080A",
    # The panel (`.panel`), at PANEL_OPACITY. The inventory screen's PanelHex.
    "panel": "0A0F12",
    # Every frame and rule (`.panel`, `.col`, `.card`, `.result`). The inventory screen's PanelEdgeHex.
    "edge": "4A525C",
    # Words (`body`). The inventory screen's InkHex.
    "ink": "F5F0EA",
    # Headings, the tabs not shown, a piece's slot and level (`.head`, `.tab`, `.piece .lv`).
    "grey": "8A949F",
    # A row that cannot be pressed, and its reason (`.act.off`, `.why`). The inventory screen's EmptyCellHex.
    "off": "5A6470",
    # The gold held (`.gold`).
    "gold": "C8B078",
    # A chosen row's ground, and the plain button's face (`.piece.sel`, `.act.sel`, `.btn.plain`).
    "lift": "1C2228",
    # The item card's ground (`.card`).
    "card": "0E1418",
    # A row's material, gold and days (`.act .m`).
    "material": "B8BEC6",
    # What the days will do (`.warn`).
    "warn": "D8B56A",
    # The confirm button's face and frame (`.btn`).
    "confirm_face": "33291F",
    "confirm_edge": "6B5A42",
    # An enchantment's benefit and its drawback on the item card (`.ench`, `.neg`). Crafting screen slice 2a.
    "enchantment": "9FC3E0",
    "drawback": "C98A80",
    # An empty pip of a learned affix's known tier, the Learned tab (`5_learned.png`), measured from the mock: the filled
    # pips are the ink.
    "pip_empty": "3A424C",
}

# THE PANEL'S OPACITY, `.panel`'s rgba(10,15,18,0.94). The inventory screen's PanelOpacity.
PANEL_OPACITY = 0.94

# HOVER AND PRESSED, WHICH THE MOCKS DO NOT SHOW: a still image has no cursor. A judgement, labelled as one in
# docs/DECISIONS.md: a hovered button's face is lifted one step towards its frame, a pressed one is the panel.
HOVER_COLOURS = {
    "plain_hover": "262E36",
    "confirm_hover": "44372A",
    "tab_hover": "12181C",
}

# A SLATE FONT SIZE IS IN POINTS AT 96 DOTS AN INCH: 72 / 96. Measured against a capture in crafting screen slice 1.
PX_TO_POINTS = 0.75

# THE FONT. Selawik, Microsoft's open-licence font made to match Segoe UI, which the mocks name and a game cannot ship.
# SIL Open Font License 1.1; the licence is beside the font files. One font asset per weight, each holding one face, so
# the generator never edits a composite font: a text block names the asset and leaves the typeface name empty, which
# Slate reads as the font's first entry. `docs/DECISIONS.md`, 2026-12-17, says why Selawik and what it was checked for.
FONT_SOURCE_DIR = "game/SourceArt/Fonts/Selawik"
FONT_DIR = "/Game/Interface/Fonts"
FONTS = {
    # weight: (the file in FONT_SOURCE_DIR, the font asset the generator makes from it)
    "regular": ("selawk.ttf", "F_Selawik_Regular"),
    # The mocks' weight 600, Segoe UI Semibold.
    "semibold": ("selawksb.ttf", "F_Selawik_Semibold"),
}

# THE GEOMETRY (`.panel`, `.top`, `.cols`, `.col`), in pixels.
SCREEN = (1920, 1080)
PANEL_LEFT, PANEL_TOP = 80, 60
PANEL_WIDTH, PANEL_HEIGHT = 1760, 960
PANEL_FRAME = 2
PANEL_PADDING_X, PANEL_PADDING_Y = 32, 28
TOP_GAP = 40           # between the title and the tabs
TOP_MARGIN_BOTTOM = 18  # between the top row and the columns
TAB_GAP = 8
TAB_PADDING_X, TAB_PADDING_Y = 18, 6
TAB_UNDERLINE = 2
COLUMN_WIDTHS = (380, 560)  # the pieces and the card; the actions take the rest
# THE LEARNED TAB'S TWO RIGHT COLUMNS: its affix list in the card's place at 696 and its enchantment list at 560. THE
# OWNER NAMED THE NARROW AFFIX LIST ON 2026-12-18, which outranks `5_learned.png`'s 560 for the affix list: at 560 the
# longest affix names wrapped beside their pips. 380 + 28 + 696 + 28 + 560 is the panel's inside width, 1692. The C++
# holds the same numbers (`CataclysmCraftingLook.h`), and `test_the_learned_tab_lists_each_affix_on_one_line.py` checks
# both and that every affix name fits on one line at 696.
LEARNED_CARD_COLUMN_WIDTH = 696
LEARNED_ACTIONS_COLUMN_WIDTH = 560
COLUMN_GAP = 28
COLUMN_RULE = 1
COLUMN_PADDING_TOP = 14
CARD_FRAME = 1
CARD_PADDING_X, CARD_PADDING_Y = 20, 18
RESULT_PADDING_TOP = 14
BUTTON_GAP = 12
BUTTON_MARGIN_TOP = 14
BUTTON_PADDING_X, BUTTON_PADDING_Y = 26, 10
BUTTON_FRAME = 1
HEADING_MARGIN_TOP, HEADING_MARGIN_BOTTOM = 10, 6
# A piece in the list (`.piece`) and a line of the card (`.row`, `.card .sub`). Crafting screen slice 2a.
PIECE_PADDING_X, PIECE_PADDING_Y = 10, 7
PIECE_FRAME = 1
LINE_PADDING_Y = 6
LINE_RULE = 1
CARD_SUB_MARGIN_TOP, CARD_SUB_MARGIN_BOTTOM = 4, 12
# A learned affix's known tier on the Learned tab: seven square pips, measured from `5_learned.png`: 10 pixels square,
# 5 apart, and 12 from the words before them.
PIP_COUNT = 7
PIP_SIZE = 10
PIP_GAP = 5
# An action row (`.act`, `.act.sel`, `.why`) and the column header over them (`.colhead`). Crafting screen slice 2b.
# The three cost columns' widths, `grid-template-columns: 1fr 170px 110px 70px`: the action's words take the rest.
ACTION_COLUMN_WIDTHS = (170, 110, 70)
ACTION_PADDING_X, ACTION_PADDING_Y = 10, 7
ACTION_FRAME = 1
REASON_PADDING_BOTTOM = 4
ACTION_HEADER_PADDING_BOTTOM = 4
ACTION_HEADER_WORDS = ("ACTION", "MATERIAL (HELD)", "GOLD", "DAYS")

# THE MERCHANT'S SCREEN (`6_merchant.png`, `6_merchant_buy.png`, `6_merchant_buyback.png`), crafting slice 5, and the
# top row both screens share since then.
# The top row's height, fixed: both the forge's mock and the merchant's put the columns' rule at y = 151, which is the
# panel's inside top (90), then 43, then TOP_MARGIN_BOTTOM. Measured from the mock images on 2026-12-17.
TOP_ROW_HEIGHT = 43
# Close (`.close`), which the merchant's mock draws: the plain button's face and frame, 4 px by 16 px of padding.
CLOSE_PADDING_X, CLOSE_PADDING_Y = 16, 4
# The grey notes under the list and under the right column's lines, and the hint over the buttons (`.quiet`).
QUIET_PADDING_X, QUIET_PADDING_Y = 10, 8
# THE RIGHT INSET OF EVERY SCROLLING LIST, the forge's and the merchant's: every row's words end this far before the
# scroll bar. Ruled by the coordinating session on 2026-12-18 after the owner's capture of the Learned tab, whose note
# ended six pixels before the bar and read as cut. A piece and an action row take it INSIDE their ground, after their
# own padding, so a chosen row's ground still reaches the bar (ruled the same day, after run 4's comparison found the
# chosen piece's ground 24 px narrower); the card, the lines, the headings and the grey notes, which have no ground,
# take it on their slot. The C++ sets the same padding on every refresh (`CataclysmCraftingLook::ScrollTextInsetPx`),
# so it holds before the Blueprints are generated again.
SCROLL_TEXT_INSET = 24
# A rarity chance (`.odds .row`) and the Sell tab's sum (`.sum`), with the sum's margin over its rule.
ODDS_PADDING_Y = 4
SUM_PADDING_Y = 8
SUM_MARGIN_TOP = 6
# The preview (`.preview`, `.preview .k`): a grey key in a 150 px column, then its value. Five rows, the Sell tab's.
PREVIEW_KEY_WIDTH = 150
PREVIEW_ROWS = 5
# `.preview`'s line height is 1.6, 25.6 px at 16 px. A JUDGEMENT, NOT MEASURED: a text block's own line is about
# 21 px, so 2 px above and below each row. The window's comparison with the mocks checks it.
PREVIEW_ROW_PADDING_Y = 2
# A refusal or what a trade did, where the forge's mocks draw `.warn`.
WARN_MARGIN_TOP = 6

# FONT SIZES, in pixels (`.title`, `.tab`, `.gold`, `.head`, `.piece`, `.row`, `.btn`, `.preview`, `.warn`).
FONT_PX = {
    "title": 28,
    "tab": 18,
    "gold": 18,
    "heading": 13,
    "row": 16,
    "button": 18,
    "preview": 16,
    "warn": 15,
    "reason": 13,
    # The item card (`.card .name`, `.card .sub`, `.row .t`). Crafting screen slice 2a.
    "card_name": 22,
    "card_sub": 14,
    "note": 14,
    # An action row's material, gold and days (`.act .m`), and the column header (`.colhead`). Slice 2b.
    "action_cost": 15,
    "action_header": 12,
    # The merchant's screen (`.close`, `.quiet`, `.odds .row`, `.sum .price`). Crafting slice 5.
    "close": 16,
    "quiet": 14,
    "odds": 15,
    "sum_price": 18,
    # The progressive views' head (`.crumb .what`, `.crumb .back`, `.facts`), the owner's of 2026-12-18.
    "view_title": 18,
    "back": 15,
    "facts": 14,
}

# THE PROGRESSIVE VIEWS (the owner, 2026-12-18; `7_forge_item.png`, `8_forge_affix.png`, `9_jeweler_socket.png`). The
# actions column's head: the title and Back on one line (`.crumb`, 6 px under it), Back's padding (`.crumb .back`,
# 5 px by 16 px, the plain button's face and frame), and the facts line under it (`.facts`, 8 px under it).
VIEW_HEAD_MARGIN_BOTTOM = 6
BACK_PADDING = (16, 5)
FACTS_MARGIN_BOTTOM = 8
# A pressable card line (`.part`): the arrow 8 px after the note (`.part .arrow`), and the selected line's ground and
# 1 px outline in the ink, 6 px in from each side (`.part.picked`).
CARD_ROW_ARROW_GAP = 8
CARD_ROW_FRAME = 1
CARD_ROW_PICKED_PADDING_X = 6

# A HEADING'S LETTER SPACING, `.head`'s 1px at 13px, in the thousandths of an em Slate counts in.
HEADING_LETTER_SPACING = round(1000 * 1 / 13)

# THE ACTION COLUMN HEADER'S LETTER SPACING, `.colhead`'s 1px at 12px. Slice 2b.
ACTION_HEADER_LETTER_SPACING = round(1000 * 1 / 12)


def srgb_to_linear(channel):
    """One 0-255 sRGB channel as a 0-1 linear one, the curve `FLinearColor(FColor)` uses."""
    value = channel / 255.0
    return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4


def linear(hex_colour, opacity=1.0):
    """`rrggbb` as four linear floats, as the engine stores an `FLinearColor` made from that `FColor`."""
    red, green, blue = (int(hex_colour[i:i + 2], 16) for i in (0, 2, 4))
    return (srgb_to_linear(red), srgb_to_linear(green), srgb_to_linear(blue), opacity)


def points(px):
    """A CSS pixel font size as a Slate font size. Not rounded: `FSlateFontInfo::Size` is a float."""
    return px * PX_TO_POINTS
