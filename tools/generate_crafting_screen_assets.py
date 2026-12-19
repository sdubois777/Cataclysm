"""Builds the crafting screen's Widget Blueprints, styled to match the approved mocks, on every run.

    python tools/run_editor_python.py tools/generate_crafting_screen_assets.py

WHAT IT MAKES, under `/Game/Interface`:

    WBP_CraftingScreen   the crafting screen: the panel and its frame, the title, the tabs, the gold held, the three
                         columns (the pieces, the item card, the actions), the preview and Cancel and confirm.
                         Derives from `UCataclysmForgeWidget`, which fills it.
    WBP_CraftTab         one tab: its name, and a line under it while it is the tab shown. Derives from
                         `UCataclysmCraftTab`.
    WBP_CraftPiece       one piece in the item list: its name, its slot and level at the right, and a lifted, framed
                         ground while it is chosen. Derives from `UCataclysmCraftPiece`. Crafting screen slice 2a.
    WBP_CraftLine        one line of the item card, or a heading of the item list: words at the left, a note at the
                         right, a rule under it. Derives from `UCataclysmCraftLine`. Crafting screen slice 2a.
    WBP_CraftActionRow   one action: its words, its material with the count held, its gold and its days, a lifted,
                         framed ground while it waits on its confirm, and its reason greyed under it when it cannot be
                         done. Derives from `UCataclysmCraftActionRow`. Crafting screen slice 2b.
    WBP_CraftCardRow     one pressable line of the item card, an affix on the Forge tab or a socket on the Jeweler
                         tab: its words, its note and an arrow at the right, a rule under it, and a lifted ground and
                         ink outline while it is the part selected. Derives from `UCataclysmCraftCardRow`. The
                         progressive views, the owner's of 2026-12-18.
    WBP_Merchant         the merchant's screen: the same panel and top row as the crafting screen, its three tabs
                         (Sell, Buy, Buy back), the list, the card, what the trade is, the preview and Cancel and
                         confirm. Derives from `UCataclysmMerchantWidget`. Crafting slice 5, which moved it here from
                         `tools/generate_interface_assets.py`; the old, unstyled asset is deleted and rebuilt.

    F_Selawik_Regular,   the screen's two fonts, imported from `game/SourceArt/Fonts/Selawik/` the first time and
    F_Selawik_Semibold   loaded after that, under `/Game/Interface/Fonts` with the font faces they use.

    T_CraftFrame_...     one frame texture for each fill, edge colour and width a frame uses, made the first time and
                         loaded after that, under `/Game/Interface/Frames`. Each is a ring round a centre that a Box
                         brush draws with exact pixels. Crafting screen slice 2b; `framed` says why.

AND IT DELETES `WBP_Forge`, the forge's first, unstyled screen, which `tools/generate_interface_assets.py` made. Its
C++ class now binds widgets that asset does not have, so it would no longer compile.

WHY THIS ONE REBUILDS ITS ASSETS AND STYLES THEM, when `tools/generate_interface_assets.py` refuses to do either.
`docs/DECISIONS.md`, 2026-12-17, "The crafting screen is built as styled Widget Blueprints that a script rebuilds".
The owner, that day, after seeing a working but plain crafting screen: "I want these ones to be built the correct
fancy way so they look good". The other screens' rule is that layout belongs to whoever opens the designer, and a
generator must not fight them. Nobody in this project lays a screen out in the designer by hand: every session
drives the editor by script. So for the crafting screens only, THIS SCRIPT IS WHERE THE LAYOUT AND STYLE ARE WRITTEN,
from the numbers in `tools/crafting_screen_spec.py`, and the assets are its output. An asset edited in the designer is
overwritten by the next run unless the edit is copied into this script or the specification first. Every other screen
keeps the old rule.

WHAT IT SETS THAT THE OLD GENERATOR NEVER DID: brushes with frames, fonts and their sizes and colours, padding, the
size of a column, and a button's look when it is hovered and pressed. All of them are ordinary `EditAnywhere`
properties a script can set once it has the widget; `UCataclysmWidgetAuthoring` makes the widget and hands it back.

THE ACTION ROWS ARE NOT HERE YET. They are still made at run time from `WBP_ChoiceButton`. Crafting screen slice 2b
gives them their own styled asset. The pieces and the item card's lines have theirs since slice 2a.
"""

import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import crafting_screen_spec as spec  # noqa: E402

INTERFACE_DIR = "/Game/Interface"
REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

SCREEN_PARENT = "CataclysmForgeWidget"
SCREEN_ASSET = "WBP_CraftingScreen"
TAB_PARENT = "CataclysmCraftTab"
TAB_ASSET = "WBP_CraftTab"
PIECE_PARENT = "CataclysmCraftPiece"
PIECE_ASSET = "WBP_CraftPiece"
LINE_PARENT = "CataclysmCraftLine"
LINE_ASSET = "WBP_CraftLine"
ACTION_ROW_PARENT = "CataclysmCraftActionRow"
ACTION_ROW_ASSET = "WBP_CraftActionRow"
CARD_ROW_PARENT = "CataclysmCraftCardRow"
CARD_ROW_ASSET = "WBP_CraftCardRow"
MERCHANT_PARENT = "CataclysmMerchantWidget"
MERCHANT_ASSET = "WBP_Merchant"

# THE FRAME TEXTURES' FOLDER, and their side in pixels: `UCataclysmWidgetAuthoring::FrameTextureSize`, which is a
# brush's default image size. A Python test checks the two numbers agree.
FRAME_DIR = "/Game/Interface/Frames"
FRAME_TEXTURE_SIZE = 32

# THE FORGE'S FIRST SCREEN, which this replaces and deletes.
RETIRED_ASSET = "WBP_Forge"

log = unreal.log
editor_assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
authoring = unreal.CataclysmWidgetAuthoring


# --- the plumbing, as `tools/generate_interface_assets.py` has it ---------------------------------------------------

def parent_class(name):
    """The C++ class of that name, or stop saying the C++ has to be compiled first."""
    found = getattr(unreal, name, None)
    if found is None:
        raise SystemExit(
            "unreal.{} does not exist. The C++ has to be compiled before this runs: "
            "python tools/unreal_build.py build".format(name))
    return found


def add(blueprint, widget_class, name, parent=""):
    """One widget into the tree, complaining by name when it does not go in."""
    widget = authoring.add_widget(blueprint, widget_class, name, parent)
    if widget is None:
        raise SystemExit(
            "Could not add {} ({}) under {!r}. The editor log says why."
            .format(name, widget_class.get_name(), parent or "the root"))
    return widget


def check_every_bound_widget(blueprint, parent):
    """Every BindWidget the C++ class declares has a widget in the tree, all reported at once."""
    required = set(authoring.required_widget_names(parent))
    present = set(authoring.widget_names(blueprint))
    missing = sorted(required - present)
    if missing:
        raise SystemExit(
            "{} does not satisfy {}: no widget named {}. Present: {}".format(
                blueprint.get_name(), parent.get_name(), ", ".join(missing), ", ".join(sorted(present))))
    log("  satisfies {} BindWidget properties: {}".format(len(required), ", ".join(sorted(required))))


def delete_if_present(asset):
    """Delete an asset this script owns, or stop saying it could not."""
    delete_if_present_at(INTERFACE_DIR, asset)


def delete_if_present_at(folder, asset):
    path = "{}/{}".format(folder, asset)
    if not editor_assets.does_asset_exist(path):
        return
    if not editor_assets.delete_asset(path):
        raise SystemExit("Could not delete {}. Something still holds it; the editor log says what.".format(path))
    log("deleted {}".format(path))


def fresh_blueprint(asset, parent):
    """A new, empty Widget Blueprint at the asset's path, the one there before deleted first."""
    delete_if_present(asset)
    blueprint = authoring.create_or_load_widget_blueprint(INTERFACE_DIR, asset, parent)
    if blueprint is None:
        raise SystemExit("Could not create {}.".format(asset))
    return blueprint


def finish(blueprint, parent, asset):
    check_every_bound_widget(blueprint, parent)
    if not authoring.compile_and_save(blueprint):
        raise SystemExit("{} did not compile or could not be saved.".format(asset))
    log("built {}/{}".format(INTERFACE_DIR, asset))


# --- the look, from the specification ---------------------------------------------------------------------------

def colour(name, opacity=1.0):
    """A colour of the specification's, by name, as the linear colour the engine stores."""
    hex_colour = spec.COLOURS.get(name) or spec.HOVER_COLOURS[name]
    return unreal.LinearColor(*spec.linear(hex_colour, opacity))


def import_font(weight):
    """The font asset for one weight, imported from its TrueType file the first time and loaded after that.

    NOT REBUILT ON EVERY RUN, unlike the screens: a font asset holds the file's bytes and nothing this script decides,
    so importing it again would only rewrite the same asset. Delete `/Game/Interface/Fonts` to import a changed file.

    MADE BY `UCataclysmWidgetAuthoring.create_font_from_file`, NOT BY AN IMPORT TASK. The engine's TrueType import
    factory reaches Slate, which this commandlet does not have: the first window's import stopped the editor with
    "Assertion failed: CurrentApplication.IsValid()". The helper makes the font face and a runtime font that uses it,
    and saves both."""
    file_name, asset = spec.FONTS[weight]
    path = "{}/{}".format(spec.FONT_DIR, asset)
    if editor_assets.does_asset_exist(path):
        font = unreal.load_asset(path)
        if isinstance(font, unreal.Font):
            log("font: {} (already imported)".format(path))
            return font
        raise SystemExit("{} exists and is not a font. Delete it and run this again.".format(path))

    source = os.path.join(REPO_ROOT, *spec.FONT_SOURCE_DIR.split("/"), file_name)
    if not os.path.isfile(source):
        raise SystemExit("The font file {} does not exist.".format(source))
    face_name = "FF_" + asset[len("F_"):]
    delete_if_present_at(spec.FONT_DIR, face_name)
    font = authoring.create_font_from_file(spec.FONT_DIR, asset, face_name, source)
    if font is None:
        raise SystemExit("Could not make {} from {}. The editor log says why.".format(path, source))
    log("font: imported {} from {}".format(path, file_name))
    return font


def the_fonts():
    """The regular and semibold fonts, as `style_text` uses them."""
    return import_font("regular"), import_font("semibold")


FONT = None


def style_text(widget, text, px, colour_name, semibold=False, letter_spacing=0, wrap=False):
    """A text block's words, font, size and colour, as the mocks give them. The typeface name is left empty, which
    Slate reads as the font's first entry: each font asset holds one face."""
    regular, semi = FONT
    widget.set_text(unreal.Text(text))
    info = widget.get_editor_property("font")
    info.set_editor_property("font_object", semi if semibold else regular)
    info.set_editor_property("typeface_font_name", unreal.Name(""))
    info.set_editor_property("size", spec.points(px))
    info.set_editor_property("letter_spacing", letter_spacing)
    widget.set_editor_property("font", info)
    widget.set_color_and_opacity(unreal.SlateColor(colour(colour_name)))
    if wrap:
        widget.set_editor_property("auto_wrap_text", True)


def solid(colour_value):
    """A brush that fills its box with one colour and draws no frame."""
    brush = unreal.SlateBrush()
    brush.set_editor_property("draw_as", unreal.SlateBrushDrawType.IMAGE)
    brush.set_editor_property("tint_color", unreal.SlateColor(colour_value))
    return brush


def hex_of(name):
    """A colour of the specification's, by name, as its six hex digits."""
    return spec.COLOURS.get(name) or spec.HOVER_COLOURS[name]


def frame_texture_name(fill, edge, width, opacity=1.0):
    """The frame texture's asset name, which says everything it holds: `T_CraftFrame_0A0F12_4A525C_2_94`."""
    name = "T_CraftFrame_{}_{}_{}".format(hex_of(fill), hex_of(edge), width)
    return name if opacity >= 1.0 else "{}_{}".format(name, round(opacity * 100))


def framed(fill, edge, width, opacity=1.0):
    """A square-cornered box: the colour `fill` inside, at `opacity`, and a frame of `width` pixels of the colour `edge`.

    DRAWN FROM A FRAME TEXTURE, NOT A ROUNDED BOX'S OUTLINE (crafting screen slice 2b). The rounded-box shader smooths
    the outline's outer pixel even with no corner radius: the slice 2a captures drew the card's 1-pixel frame `#3B424B`
    for `#4A525C`, the panel's outer pixel `#3A414A`, and the confirm's `#564A37` for `#6B5A42`, while lines drawn with
    a plain brush were exact. A Box brush over `UCataclysmWidgetAuthoring.create_frame_texture`'s texture, with a margin
    of `width` texture pixels on every side at the brush's default image size, which is the texture's size, draws each
    edge exactly `width` pixels of the edge colour and stretches the centre. The texture is made once per name and
    loaded after that; its name says its colours and width, so a changed colour makes a new one."""
    name = frame_texture_name(fill, edge, width, opacity)
    texture = authoring.create_frame_texture(FRAME_DIR, name, hex_of(fill), hex_of(edge), width, opacity)
    if texture is None:
        raise SystemExit("Could not make the frame texture {}/{}. The editor log says why.".format(FRAME_DIR, name))
    edge_share = width / float(FRAME_TEXTURE_SIZE)
    brush = unreal.SlateBrush()
    brush.set_editor_property("draw_as", unreal.SlateBrushDrawType.BOX)
    brush.set_editor_property("resource_object", texture)
    brush.set_editor_property("margin", unreal.Margin(edge_share, edge_share, edge_share, edge_share))
    brush.set_editor_property("tint_color", unreal.SlateColor(unreal.LinearColor(1.0, 1.0, 1.0, 1.0)))
    return brush


def nothing():
    """A brush that draws nothing."""
    brush = unreal.SlateBrush()
    brush.set_editor_property("draw_as", unreal.SlateBrushDrawType.NO_DRAW_TYPE)
    return brush


def style_button(button, normal, hovered, pressed, padding):
    """A button's four looks and the room round its words. Disabled looks as it does when it can be pressed: the
    words, not the face, say it cannot."""
    style = button.get_editor_property("widget_style")
    style.set_editor_property("normal", normal)
    style.set_editor_property("hovered", hovered)
    style.set_editor_property("pressed", pressed)
    style.set_editor_property("disabled", normal)
    style.set_editor_property("normal_padding", padding)
    style.set_editor_property("pressed_padding", padding)
    button.set_editor_property("widget_style", style)
    button.set_editor_property("background_color", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))


def plain_button(button):
    """The mocks' `.btn.plain`: the lifted face and the edge's frame."""
    frame = spec.BUTTON_FRAME
    style_button(button,
                 framed("lift", "edge", frame),
                 framed("plain_hover", "edge", frame),
                 framed("panel", "edge", frame),
                 unreal.Margin(spec.BUTTON_PADDING_X + frame, spec.BUTTON_PADDING_Y + frame,
                               spec.BUTTON_PADDING_X + frame, spec.BUTTON_PADDING_Y + frame))


def confirm_button(button):
    """The mocks' `.btn`: the confirm's warm face and frame."""
    frame = spec.BUTTON_FRAME
    style_button(button,
                 framed("confirm_face", "confirm_edge", frame),
                 framed("confirm_hover", "confirm_edge", frame),
                 framed("panel", "confirm_edge", frame),
                 unreal.Margin(spec.BUTTON_PADDING_X + frame, spec.BUTTON_PADDING_Y + frame,
                               spec.BUTTON_PADDING_X + frame, spec.BUTTON_PADDING_Y + frame))


def slot_of(widget):
    return widget.get_editor_property("slot")


def pad(widget, left=0.0, top=0.0, right=0.0, bottom=0.0):
    slot_of(widget).set_padding(unreal.Margin(left, top, right, bottom))


def fill(widget, share=1.0):
    """Take the box's remaining room along its direction."""
    slot_of(widget).set_size(unreal.SlateChildSize(share, unreal.SlateSizeRule.FILL))


def align(widget, horizontal=None, vertical=None):
    if horizontal is not None:
        slot_of(widget).set_horizontal_alignment(horizontal)
    if vertical is not None:
        slot_of(widget).set_vertical_alignment(vertical)


def rule(blueprint, name, parent, thickness, colour_name):
    """A line across its box: a size box that many pixels high holding a border of the colour."""
    box = add(blueprint, unreal.SizeBox, name, parent)
    box.set_height_override(float(thickness))
    line = add(blueprint, unreal.Border, name + "Line", name)
    line.set_editor_property("background", solid(colour(colour_name)))
    line.set_padding(unreal.Margin(0.0, 0.0, 0.0, 0.0))
    return box


H_FILL = unreal.HorizontalAlignment.H_ALIGN_FILL
H_RIGHT = unreal.HorizontalAlignment.H_ALIGN_RIGHT
H_CENTRE = unreal.HorizontalAlignment.H_ALIGN_CENTER
JUSTIFY_RIGHT = unreal.TextJustify.RIGHT
V_FILL = unreal.VerticalAlignment.V_ALIGN_FILL
V_CENTRE = unreal.VerticalAlignment.V_ALIGN_CENTER


# --- the two assets ---------------------------------------------------------------------------------------------

def make_craft_tab():
    """One tab, the mocks' `.tab`: its name in grey, or in ink and underlined while it is shown."""
    parent = parent_class(TAB_PARENT)
    blueprint = fresh_blueprint(TAB_ASSET, parent)

    # HALF THE GAP BETWEEN TWO TABS ON EACH SIDE, so the tabs, made one after another at run time, sit the mocks'
    # eight pixels apart without the screen setting anything.
    margin = add(blueprint, unreal.Border, "TabMargin")
    margin.set_editor_property("background", nothing())
    margin.set_padding(unreal.Margin(spec.TAB_GAP / 2, 0.0, spec.TAB_GAP / 2, 0.0))

    button = add(blueprint, unreal.Button, "ChoiceButton", "TabMargin")
    style_button(button, nothing(), solid(colour("tab_hover")), solid(colour("panel")),
                 unreal.Margin(0.0, 0.0, 0.0, 0.0))
    stack = add(blueprint, unreal.VerticalBox, "TabStack", "ChoiceButton")
    pad(stack)

    label = add(blueprint, unreal.TextBlock, "ChoiceLabel", "TabStack")
    style_text(label, "Forge", spec.FONT_PX["tab"], "grey")
    pad(label, spec.TAB_PADDING_X, spec.TAB_PADDING_Y, spec.TAB_PADDING_X, spec.TAB_PADDING_Y)

    underline = rule(blueprint, "TabUnderline", "TabStack", spec.TAB_UNDERLINE, "ink")
    align(underline, horizontal=H_FILL)

    finish(blueprint, parent, TAB_ASSET)


def make_craft_piece():
    """One piece, the mocks' `.piece`: name at the left, slot and level in grey at the right, and `.piece.sel`'s lifted,
    framed ground, which the C++ shows only while the piece is chosen. The name's colour is the piece's rarity's, set by
    the C++."""
    parent = parent_class(PIECE_PARENT)
    blueprint = fresh_blueprint(PIECE_ASSET, parent)

    button = add(blueprint, unreal.Button, "ChoiceButton")
    style_button(button, nothing(), solid(colour("tab_hover")), solid(colour("panel")),
                 unreal.Margin(0.0, 0.0, 0.0, 0.0))
    # FILLING THE BUTTON: a button centres its content and sizes it to the words unless told otherwise, and the first
    # slice 2a capture showed each piece as a short box in the middle of the column.
    stack = add(blueprint, unreal.Overlay, "PieceStack", "ChoiceButton")
    align(stack, horizontal=H_FILL, vertical=V_FILL)
    # NO PADDING INSIDE THE BUTTON: the generator never set this slot, so it kept the engine's default padding, which
    # Cataclysm.ForgeMockMatch.EveryScrollingListEndsItsTextAnInsetBeforeTheScrollBar read as 4 on the right. That held
    # the chosen piece's ground 4 short of the scroll bar (window run 5 at 3ae2c22cd, 2026-12-18).
    pad(stack, 0.0, 0.0, 0.0, 0.0)
    ground = add(blueprint, unreal.Border, "PieceGround", "PieceStack")
    ground.set_editor_property("background", framed("lift", "edge", spec.PIECE_FRAME))
    align(ground, horizontal=H_FILL, vertical=V_FILL)

    row = add(blueprint, unreal.HorizontalBox, "PieceRow", "PieceStack")
    align(row, horizontal=H_FILL, vertical=V_FILL)
    # THE INSET FROM THE SCROLL BAR (`spec.SCROLL_TEXT_INSET`) INSIDE THE GROUND, after the piece's own padding: the words
    # end that far before the bar while the chosen piece's ground keeps the list's whole width (2026-12-18).
    pad(row, spec.PIECE_PADDING_X, spec.PIECE_PADDING_Y, spec.PIECE_PADDING_X + spec.SCROLL_TEXT_INSET,
        spec.PIECE_PADDING_Y)
    name = add(blueprint, unreal.TextBlock, "ChoiceLabel", "PieceRow")
    style_text(name, "Quality Helm", spec.FONT_PX["row"], "ink")
    fill(name)
    where = add(blueprint, unreal.TextBlock, "WhereLabel", "PieceRow")
    style_text(where, "Head +0", spec.FONT_PX["row"], "grey")
    pad(where, left=12.0)
    # THE PRICE AFTER THE SLOT, the merchant's mocks' `.price` in gold, "Ring +0 \u00B7 1,200 gold" (crafting slice 5). The
    # C++ collapses it while it is empty, as it is on every forge piece.
    price = add(blueprint, unreal.TextBlock, "PriceLabel", "PieceRow")
    style_text(price, "", spec.FONT_PX["row"], "gold")

    finish(blueprint, parent, PIECE_ASSET)


def cost_column(blueprint, name, parent, width):
    """One of an action row's fixed-width columns (`.act .m`, `.g`, `.d`), or the header's: a size box that wide. Its
    words are added by the caller, by name, so the binding test reads them."""
    box = add(blueprint, unreal.SizeBox, name, parent)
    box.set_width_override(float(width))
    align(box, vertical=V_CENTRE)
    return box


def cost_words(words, sample, colour_name, px, right=False, letter_spacing=0):
    """A cost column's words, right-aligned for the gold and the days as the mocks align them."""
    style_text(words, sample, px, colour_name, letter_spacing=letter_spacing)
    if right:
        words.set_editor_property("justification", JUSTIFY_RIGHT)


def make_craft_action_row():
    """One action, the mocks' `.act`: its words, then the material with the count held, the gold and the days in fixed
    columns; `.act.sel`'s lifted ground and ink outline, which the C++ shows only while the row waits on its confirm;
    and `.why`, the reason an action cannot be done, under it in the smaller size. The C++ greys a refused row."""
    parent = parent_class(ACTION_ROW_PARENT)
    blueprint = fresh_blueprint(ACTION_ROW_ASSET, parent)

    button = add(blueprint, unreal.Button, "ChoiceButton")
    style_button(button, nothing(), solid(colour("tab_hover")), solid(colour("panel")),
                 unreal.Margin(0.0, 0.0, 0.0, 0.0))
    stack = add(blueprint, unreal.Overlay, "RowStack", "ChoiceButton")
    align(stack, horizontal=H_FILL, vertical=V_FILL)
    # NO PADDING INSIDE THE BUTTON, as for a piece (`PieceStack` above): every highlight on both screens reaches the bar.
    pad(stack, 0.0, 0.0, 0.0, 0.0)
    ground = add(blueprint, unreal.Border, "RowGround", "RowStack")
    ground.set_editor_property("background", framed("lift", "ink", spec.ACTION_FRAME))
    align(ground, horizontal=H_FILL, vertical=V_FILL)

    lines = add(blueprint, unreal.VerticalBox, "RowLines", "RowStack")
    align(lines, horizontal=H_FILL, vertical=V_FILL)
    # THE INSET FROM THE SCROLL BAR INSIDE THE GROUND, as a piece's (2026-12-18).
    pad(lines, spec.ACTION_PADDING_X, spec.ACTION_PADDING_Y, spec.ACTION_PADDING_X + spec.SCROLL_TEXT_INSET, 0.0)
    columns = add(blueprint, unreal.HorizontalBox, "RowColumns", "RowLines")
    pad(columns, bottom=spec.ACTION_PADDING_Y)
    words = add(blueprint, unreal.TextBlock, "ChoiceLabel", "RowColumns")
    style_text(words, "Upgrade to +5", spec.FONT_PX["row"], "ink", wrap=True)
    fill(words)
    align(words, vertical=V_CENTRE)
    material, gold, days = spec.ACTION_COLUMN_WIDTHS
    px = spec.FONT_PX["action_cost"]
    cost_column(blueprint, "MaterialColumn", "RowColumns", material)
    cost_words(add(blueprint, unreal.TextBlock, "MaterialLabel", "MaterialColumn"), "2 x Stone +5 (3)", "material", px)
    cost_column(blueprint, "GoldColumn", "RowColumns", gold)
    cost_words(add(blueprint, unreal.TextBlock, "GoldLabel", "GoldColumn"), "1,740", "material", px, right=True)
    cost_column(blueprint, "DaysColumn", "RowColumns", days)
    cost_words(add(blueprint, unreal.TextBlock, "DaysLabel", "DaysColumn"), "5", "material", px, right=True)
    reason = add(blueprint, unreal.TextBlock, "ReasonLabel", "RowLines")
    style_text(reason, "", spec.FONT_PX["reason"], "off", wrap=True)
    pad(reason, bottom=spec.REASON_PADDING_BOTTOM)

    finish(blueprint, parent, ACTION_ROW_ASSET)


def make_craft_line():
    """One line of the item card, the mocks' `.card .row`: words at the left, a grey note at the right in the smaller
    size, a one-pixel rule of the lifted colour under it. A heading (`.head`) uses the same asset; the C++ sets its
    size, colour and spacing and hides its rule."""
    parent = parent_class(LINE_PARENT)
    blueprint = fresh_blueprint(LINE_ASSET, parent)

    add(blueprint, unreal.VerticalBox, "LineStack")
    row = add(blueprint, unreal.HorizontalBox, "LineRow", "LineStack")
    pad(row, top=spec.LINE_PADDING_Y, bottom=spec.LINE_PADDING_Y)
    left = add(blueprint, unreal.TextBlock, "LeftLabel", "LineRow")
    style_text(left, "", spec.FONT_PX["row"], "ink", wrap=True)
    fill(left)
    right = add(blueprint, unreal.TextBlock, "RightLabel", "LineRow")
    style_text(right, "", spec.FONT_PX["note"], "grey")
    pad(right, left=12.0)
    align(right, vertical=V_CENTRE)
    # A LEARNED AFFIX'S KNOWN TIER, the Learned tab's seven square pips (`5_learned.png`). Squares, not a character: the
    # font has no square glyph. The C++ colours them and collapses them on every other kind of line.
    pips = add(blueprint, unreal.HorizontalBox, "TierPips", "LineRow")
    pad(pips, left=12.0)
    align(pips, vertical=V_CENTRE)
    # EACH PIP IS AN IMAGE IN A SIZE BOX of the pip's size, as a rule is a border in one, rather than a brush's own
    # image size, whose Python type differs between engine versions. The C++ finds the images inside the boxes.
    for number in range(1, spec.PIP_COUNT + 1):
        box = add(blueprint, unreal.SizeBox, f"PipBox{number}", "TierPips")
        box.set_width_override(float(spec.PIP_SIZE))
        box.set_height_override(float(spec.PIP_SIZE))
        align(box, vertical=V_CENTRE)
        if number > 1:
            pad(box, left=spec.PIP_GAP)
        pip = add(blueprint, unreal.Image, f"Pip{number}", f"PipBox{number}")
        # THE BRUSH IS WHITE AND THE IMAGE'S OWN COLOUR IS THE PIP'S COLOUR, because Slate multiplies the two and the
        # C++ sets only the image's colour (`UCataclysmCraftLine`, ink for a known tier, `pip_empty` for the rest).
        # Until the forge's mock comparison of 2026-12-18 the brush was `pip_empty` too: a known tier drew ink times
        # `pip_empty`, a grey of about (56, 62, 70), and an unknown one `pip_empty` squared, nearly black -- the
        # colours the owner's capture of the Learned tab shows, where the mock draws white and grey.
        pip.set_editor_property("brush", solid(unreal.LinearColor(1.0, 1.0, 1.0, 1.0)))
        pip.set_editor_property("color_and_opacity", colour("pip_empty"))
    align(rule(blueprint, "LineRule", "LineStack", spec.LINE_RULE, "lift"), horizontal=H_FILL)

    finish(blueprint, parent, LINE_ASSET)


def make_craft_card_row():
    """One pressable line of the item card, the progressive mocks' `.row.part` (the owner, 2026-12-18): the line's words
    at the left, its grey note and an arrow at the right (`.part .arrow`), the card line's rule under it; and
    `.part.picked`'s lifted ground and ink outline, which the C++ shows only while it is the part selected. A choice
    button, so its press selects the part. The arrow is U+203A, the nearest the font draws to the mock's U+25B8."""
    parent = parent_class(CARD_ROW_PARENT)
    blueprint = fresh_blueprint(CARD_ROW_ASSET, parent)

    button = add(blueprint, unreal.Button, "ChoiceButton")
    style_button(button, nothing(), solid(colour("tab_hover")), solid(colour("panel")),
                 unreal.Margin(0.0, 0.0, 0.0, 0.0))
    stack = add(blueprint, unreal.Overlay, "CardRowStack", "ChoiceButton")
    align(stack, horizontal=H_FILL, vertical=V_FILL)
    # NO PADDING INSIDE THE BUTTON, as for a piece and an action row (`PieceStack`, `RowStack`): a button slot's default
    # padding held a piece's ground 4 short of its edge. Here that edge is the card's padding, not the scroll bar: lines
    # inside a framed card keep the card's gap on `CardFrame`, as mock 8 draws the picked one (2026-12-18).
    pad(stack, 0.0, 0.0, 0.0, 0.0)
    ground = add(blueprint, unreal.Border, "CardRowGround", "CardRowStack")
    ground.set_editor_property("background", framed("lift", "ink", spec.CARD_ROW_FRAME))
    align(ground, horizontal=H_FILL, vertical=V_FILL)

    lines = add(blueprint, unreal.VerticalBox, "CardRowLines", "CardRowStack")
    align(lines, horizontal=H_FILL, vertical=V_FILL)
    row = add(blueprint, unreal.HorizontalBox, "CardRowColumns", "CardRowLines")
    pad(row, spec.CARD_ROW_PICKED_PADDING_X, spec.LINE_PADDING_Y, spec.CARD_ROW_PICKED_PADDING_X, spec.LINE_PADDING_Y)
    words = add(blueprint, unreal.TextBlock, "ChoiceLabel", "CardRowColumns")
    style_text(words, "", spec.FONT_PX["row"], "ink", wrap=True)
    fill(words)
    note = add(blueprint, unreal.TextBlock, "NoteLabel", "CardRowColumns")
    style_text(note, "", spec.FONT_PX["note"], "grey")
    pad(note, left=12.0)
    align(note, vertical=V_CENTRE)
    arrow = add(blueprint, unreal.TextBlock, "ArrowLabel", "CardRowColumns")
    style_text(arrow, "\u203a", spec.FONT_PX["note"], "off")
    pad(arrow, left=spec.CARD_ROW_ARROW_GAP)
    align(arrow, vertical=V_CENTRE)
    align(rule(blueprint, "CardRowRule", "CardRowLines", spec.LINE_RULE, "lift"), horizontal=H_FILL)

    finish(blueprint, parent, CARD_ROW_ASSET)


def view_head(blueprint, parent):
    """The actions column's head, the progressive mocks' `.crumb` and `.facts` (the owner, 2026-12-18): the view's title
    at the left and Back, the plain button, at the right; the selected affix's tier, roll and learned tier under them.
    The C++ collapses it with nothing to title, and Back and the facts when a view has none."""
    head = add(blueprint, unreal.VerticalBox, "ViewHead", parent)
    pad(head, spec.ACTION_PADDING_X, 0.0, spec.ACTION_PADDING_X, 0.0)
    crumb = add(blueprint, unreal.HorizontalBox, "ViewCrumb", "ViewHead")
    pad(crumb, bottom=spec.VIEW_HEAD_MARGIN_BOTTOM)
    title = add(blueprint, unreal.TextBlock, "ViewTitleLabel", "ViewCrumb")
    style_text(title, "The whole piece", spec.FONT_PX["view_title"], "ink", wrap=True)
    fill(title)
    align(title, vertical=V_CENTRE)
    back = add(blueprint, unreal.Button, "ViewBackButton", "ViewCrumb")
    frame = spec.BUTTON_FRAME
    back_x, back_y = spec.BACK_PADDING
    style_button(back, framed("lift", "edge", frame), framed("plain_hover", "edge", frame), framed("panel", "edge", frame),
                 unreal.Margin(back_x + frame, back_y + frame, back_x + frame, back_y + frame))
    align(back, vertical=V_CENTRE)
    back_label = add(blueprint, unreal.TextBlock, "ViewBackLabel", "ViewBackButton")
    style_text(back_label, "Back", spec.FONT_PX["back"], "ink")
    facts = add(blueprint, unreal.TextBlock, "ViewNoteLabel", "ViewHead")
    style_text(facts, "", spec.FONT_PX["facts"], "grey", wrap=True)
    pad(facts, bottom=spec.FACTS_MARGIN_BOTTOM)


def close_button(blueprint, parent):
    """Close, the merchant's mock's `.close`: the plain button's face and frame, 4 px by 16 px of padding, the 16 px
    words, and the mocks' 40 px top-row gap before it. ONE CLOSE FOR BOTH SCREENS (crafting slice 5): the forge's mocks
    draw none, and a player should not see two different Close buttons."""
    close = add(blueprint, unreal.Button, "CloseButton", parent)
    frame = spec.BUTTON_FRAME
    style_button(close,
                 framed("lift", "edge", frame),
                 framed("plain_hover", "edge", frame),
                 framed("panel", "edge", frame),
                 unreal.Margin(spec.CLOSE_PADDING_X + frame, spec.CLOSE_PADDING_Y + frame,
                               spec.CLOSE_PADDING_X + frame, spec.CLOSE_PADDING_Y + frame))
    pad(close, left=spec.TOP_GAP)
    align(close, vertical=V_CENTRE)
    close_label = add(blueprint, unreal.TextBlock, "CloseLabel", "CloseButton")
    style_text(close_label, "Close", spec.FONT_PX["close"], "ink")


def panel_and_top(blueprint, title_words):
    """What both crafting screens share, the mocks' `body`, `.panel` and `.top`: the opaque screen, the framed panel, its
    body, and the top row -- the title, the tabs, the gold held at the right, and Close. Crafting slice 5 moved it out
    of `make_crafting_screen()` so the merchant's screen is built by the same lines. The screen adds its columns under
    "Body"."""
    # THE WHOLE SCREEN, opaque: the mocks' `body`. Nothing of the dungeon shows through.
    add(blueprint, unreal.CanvasPanel, "RootCanvas")
    backdrop = add(blueprint, unreal.Border, "Backdrop", "RootCanvas")
    backdrop.set_editor_property("background", solid(colour("backdrop")))
    layout = slot_of(backdrop).get_editor_property("layout_data")
    layout.set_editor_property("anchors", unreal.Anchors(unreal.Vector2D(0.0, 0.0), unreal.Vector2D(1.0, 1.0)))
    layout.set_editor_property("offsets", unreal.Margin(0.0, 0.0, 0.0, 0.0))
    slot_of(backdrop).set_editor_property("layout_data", layout)
    # THE PANEL IS THE MOCKS' 1760 BY 960 ON ANY SCREEN, CENTRED, and made smaller only when the screen cannot hold it.
    # Until the forge's mock comparison of 2026-12-18 the backdrop held the panel by a fixed margin of 80 and 60 from
    # the screen's edges, which is the mocks' panel only at 1920 by 1080: on the owner's 2560 by 1080 screen the panel
    # was 2400 wide and the actions column took almost twice the mocks' width. At 1920 by 1080 the centred panel sits
    # at 80 and 60, where the margin put it. The scale box scales the panel down, never up, so a screen narrower than
    # 16:9 shows all of it rather than cutting its edges off.
    backdrop.set_padding(unreal.Margin(0.0, 0.0, 0.0, 0.0))
    panel_scale = add(blueprint, unreal.ScaleBox, "PanelScale", "Backdrop")
    panel_scale.set_editor_property("stretch", unreal.Stretch.SCALE_TO_FIT)
    panel_scale.set_editor_property("stretch_direction", unreal.StretchDirection.DOWN_ONLY)
    align(panel_scale, horizontal=H_FILL, vertical=V_FILL)
    panel_size = add(blueprint, unreal.SizeBox, "PanelSize", "PanelScale")
    panel_size.set_width_override(float(spec.PANEL_WIDTH))
    panel_size.set_height_override(float(spec.PANEL_HEIGHT))
    align(panel_size, horizontal=H_CENTRE, vertical=V_CENTRE)

    # THE PANEL: 94% of the inventory's panel colour, a two-pixel frame of its edge colour.
    panel = add(blueprint, unreal.Border, "Panel", "PanelSize")
    panel.set_editor_property("background",
                              framed("panel", "edge", spec.PANEL_FRAME, spec.PANEL_OPACITY))
    frame = spec.PANEL_FRAME
    panel.set_padding(unreal.Margin(spec.PANEL_PADDING_X + frame, spec.PANEL_PADDING_Y + frame,
                                    spec.PANEL_PADDING_X + frame, spec.PANEL_PADDING_Y + frame))

    add(blueprint, unreal.VerticalBox, "Body", "Panel")

    # THE TOP ROW, AT THE MOCKS' 43 PX (crafting slice 5): the title, the tabs, and the gold held and Close at the right.
    # Without the size box the row took the height of its tallest child, the forge's 46 px Close, and the columns'
    # rule sat 3 px under both mocks'.
    top_row = add(blueprint, unreal.SizeBox, "TopRow", "Body")
    top_row.set_height_override(float(spec.TOP_ROW_HEIGHT))
    pad(top_row, bottom=spec.TOP_MARGIN_BOTTOM)
    top = add(blueprint, unreal.HorizontalBox, "Top", "TopRow")
    align(top, horizontal=H_FILL, vertical=V_FILL)

    title = add(blueprint, unreal.TextBlock, "TitleLabel", "Top")
    style_text(title, title_words, spec.FONT_PX["title"], "ink", semibold=True)
    align(title, vertical=V_CENTRE)

    tabs = add(blueprint, unreal.HorizontalBox, "TabRow", "Top")
    # The mocks' 40 pixel gap, less the half-gap each tab carries on its left.
    pad(tabs, left=spec.TOP_GAP - spec.TAB_GAP / 2)
    align(tabs, vertical=V_CENTRE)

    room = add(blueprint, unreal.Spacer, "TopRoom", "Top")
    fill(room)

    gold = add(blueprint, unreal.TextBlock, "GoldLabel", "Top")
    style_text(gold, "0 gold", spec.FONT_PX["gold"], "gold")
    align(gold, vertical=V_CENTRE)

    # CLOSE. Escape and the screen's key close it too; the button stays so a mouse can.
    close_button(blueprint, "Top")

    columns = add(blueprint, unreal.HorizontalBox, "Columns", "Body")
    fill(columns)


def card_column(blueprint):
    """The second column, the mocks' card (`.card`, `.name`, `.sub`): a 560 px column opening with a one-pixel rule,
    the framed card in a scroll box, and inside it the name, the grey line under it, and the lines. Both screens'.
    The forge adds `DetailLabel` under the lines."""
    card_column_box = add(blueprint, unreal.SizeBox, "CardColumn", "Columns")
    card_column_box.set_width_override(float(spec.COLUMN_WIDTHS[1]))
    pad(card_column_box, left=spec.COLUMN_GAP)
    align(card_column_box, vertical=V_FILL)
    add(blueprint, unreal.VerticalBox, "CardStack", "CardColumn")
    align(rule(blueprint, "CardRule", "CardStack", spec.COLUMN_RULE, "edge"), horizontal=H_FILL)
    # THE CARD SCROLLS: the Learned tab lists every affix one item slot may take, about thirty for a belt, which ran past
    # the panel's foot in the first capture of the filled tab.
    card_scroll = add(blueprint, unreal.ScrollBox, "CardScroll", "CardStack")
    fill(card_scroll)
    pad(card_scroll, top=spec.COLUMN_PADDING_TOP)
    # NO INSET FROM THE SCROLL BAR ON THE CARD'S SLOT (ruled 2026-12-18): the framed card reaches its column's right edge,
    # x 1081 at 1920 by 1080 as every framed mock draws it; with `spec.SCROLL_TEXT_INSET` here the frame ended 24 px short,
    # at 1057, in run 2's captures. The card's words keep their gap inside the frame, its padding of CARD_PADDING_X +
    # CARD_FRAME. The forge's Learned tab takes the frame and that padding away, and there the C++ (`BuildCard`) gives
    # the list the inset as its own right padding instead, so its text still ends 24 before the bar. THE MERCHANT'S SCREEN
    # SHARES THIS CARD, and its C++ (`UCataclysmMerchantWidget::Refresh`) still puts the inset back on this slot, as
    # ruled: the merchant's card is left as it was.
    card = add(blueprint, unreal.Border, "CardFrame", "CardScroll")
    pad(card, right=0.0)
    card.set_editor_property("background", framed("card", "edge", spec.CARD_FRAME))
    card.set_padding(unreal.Margin(spec.CARD_PADDING_X + spec.CARD_FRAME, spec.CARD_PADDING_Y + spec.CARD_FRAME,
                                   spec.CARD_PADDING_X + spec.CARD_FRAME, spec.CARD_PADDING_Y + spec.CARD_FRAME))
    # THE CARD'S INSIDE (crafting screen slice 2a): the name, the grey line under it, and the sections.
    add(blueprint, unreal.VerticalBox, "CardBody", "CardFrame")
    card_name = add(blueprint, unreal.TextBlock, "CardName", "CardBody")
    style_text(card_name, "", spec.FONT_PX["card_name"], "ink", semibold=True, wrap=True)
    card_sub = add(blueprint, unreal.TextBlock, "CardSub", "CardBody")
    style_text(card_sub, "", spec.FONT_PX["card_sub"], "grey", wrap=True)
    pad(card_sub, top=spec.CARD_SUB_MARGIN_TOP, bottom=spec.CARD_SUB_MARGIN_BOTTOM)
    add(blueprint, unreal.VerticalBox, "CardLines", "CardBody")


def cancel_and_confirm(blueprint, parent, confirm_words):
    """The mocks' `.btns`: Cancel, the plain button, and the confirm, right-aligned under the preview. Both screens'."""
    buttons = add(blueprint, unreal.HorizontalBox, "Buttons", parent)
    pad(buttons, top=spec.BUTTON_MARGIN_TOP)
    align(buttons, horizontal=H_RIGHT)

    cancel = add(blueprint, unreal.Button, "CancelButton", "Buttons")
    plain_button(cancel)
    cancel_label = add(blueprint, unreal.TextBlock, "CancelLabel", "CancelButton")
    style_text(cancel_label, "Cancel", spec.FONT_PX["button"], "ink")

    confirm = add(blueprint, unreal.Button, "ConfirmButton", "Buttons")
    confirm_button(confirm)
    pad(confirm, left=spec.BUTTON_GAP)
    confirm_label = add(blueprint, unreal.TextBlock, "ConfirmLabel", "ConfirmButton")
    style_text(confirm_label, confirm_words, spec.FONT_PX["button"], "ink")


def quiet(blueprint, name, parent, left=True, right=True, inset=0.0):
    """A grey note, the mocks' `.quiet`: 14 px, the `off` colour, 8 px by 10 px of padding; the mocks take away the
    padding on the side that meets a column's edge. `inset` is added at the right: a note in a scroll box takes
    `spec.SCROLL_TEXT_INSET` there, as every list in one does."""
    note = add(blueprint, unreal.TextBlock, name, parent)
    style_text(note, "", spec.FONT_PX["quiet"], "off", wrap=True)
    pad(note, spec.QUIET_PADDING_X if left else 0.0, spec.QUIET_PADDING_Y,
        (spec.QUIET_PADDING_X if right else 0.0) + inset, spec.QUIET_PADDING_Y)
    return note


def preview_row(blueprint, row_name, key_name, value_name):
    """One row of the merchant's preview (`.preview div`): the grey key in a 150 px column (`.preview .k`), then the
    value. The C++ collapses the rows a tab does not use."""
    row = add(blueprint, unreal.HorizontalBox, row_name, "PreviewRows")
    pad(row, top=spec.PREVIEW_ROW_PADDING_Y, bottom=spec.PREVIEW_ROW_PADDING_Y)
    key_box = add(blueprint, unreal.SizeBox, key_name + "Column", row_name)
    key_box.set_width_override(float(spec.PREVIEW_KEY_WIDTH))
    key = add(blueprint, unreal.TextBlock, key_name, key_name + "Column")
    style_text(key, "", spec.FONT_PX["preview"], "grey")
    value = add(blueprint, unreal.TextBlock, value_name, row_name)
    style_text(value, "", spec.FONT_PX["preview"], "ink", wrap=True)
    fill(value)


def make_crafting_screen():
    """The crafting screen, the mocks' `.panel`, `.top` and `.cols`, and the actions column's `.result` and `.btns`."""
    parent = parent_class(SCREEN_PARENT)
    blueprint = fresh_blueprint(SCREEN_ASSET, parent)
    panel_and_top(blueprint, "Cataclysmic Forge")

    # 1. THE PIECES, 380 pixels.
    pieces_column = add(blueprint, unreal.SizeBox, "PiecesColumn", "Columns")
    pieces_column.set_width_override(float(spec.COLUMN_WIDTHS[0]))
    align(pieces_column, vertical=V_FILL)
    add(blueprint, unreal.VerticalBox, "PiecesStack", "PiecesColumn")
    align(rule(blueprint, "PiecesRule", "PiecesStack", spec.COLUMN_RULE, "edge"), horizontal=H_FILL)
    piece_scroll = add(blueprint, unreal.ScrollBox, "PieceScroll", "PiecesStack")
    fill(piece_scroll)
    pad(piece_scroll, top=spec.COLUMN_PADDING_TOP)
    # NO INSET ON THE PIECES' SLOT: each piece takes it inside its ground (`make_craft_piece`) and the heading on its own
    # slot (the C++), so the chosen piece's ground keeps the list's whole width (2026-12-18).
    add(blueprint, unreal.VerticalBox, "PieceBox", "PieceScroll")
    # DISMANTLING BY RARITY (2026-12-18), under the carried pieces and outside their scroll box, so it stays put; the C++
    # collapses it on every tab but Dismantle. THE BOXES ARE MADE AT RUN TIME into `RarityBoxes`, "All rarities" and one
    # per rarity, so they follow `ECataclysmRarity` and take each rarity's colour from the gear rarity table as the
    # pieces' names do. The button under them is the plain button; why it cannot be pressed is the reason line's grey.
    rarity_panel = add(blueprint, unreal.VerticalBox, "RarityPanel", "PiecesStack")
    pad(rarity_panel, top=spec.HEADING_MARGIN_TOP)
    add(blueprint, unreal.VerticalBox, "RarityBoxes", "RarityPanel")
    checked = add(blueprint, unreal.Button, "DismantleCheckedButton", "RarityPanel")
    plain_button(checked)
    pad(checked, top=spec.BUTTON_GAP)
    align(checked, horizontal=H_FILL)
    checked_label = add(blueprint, unreal.TextBlock, "DismantleCheckedLabel", "DismantleCheckedButton")
    style_text(checked_label, "Dismantle checked rarities (0)", spec.FONT_PX["row"], "ink")
    checked_reason = add(blueprint, unreal.TextBlock, "DismantleCheckedReason", "RarityPanel")
    style_text(checked_reason, "", spec.FONT_PX["reason"], "off", wrap=True)
    pad(checked_reason, top=spec.REASON_PADDING_BOTTOM)
    stones = add(blueprint, unreal.TextBlock, "StonesLabel", "PiecesStack")
    style_text(stones, "", spec.FONT_PX["reason"], "grey", wrap=True)
    pad(stones, top=spec.HEADING_MARGIN_TOP)

    # 2. THE ITEM CARD, 560 pixels, and under its lines what the sections do not show.
    card_column(blueprint)
    detail = add(blueprint, unreal.TextBlock, "DetailLabel", "CardBody")
    style_text(detail, "", spec.FONT_PX["note"], "grey", wrap=True)
    pad(detail, top=spec.HEADING_MARGIN_TOP)

    # 3. THE ACTIONS, the rest of the width, with the preview and the two buttons under them. IN A SIZE BOX, so the
    # Learned tab can hold it at `spec.LEARNED_ACTIONS_COLUMN_WIDTH` (the owner, 2026-12-18): the C++ gives the box a
    # width and an automatic slot there, and clears both on every other tab, where it fills the rest as here.
    actions_box = add(blueprint, unreal.SizeBox, "ActionsColumnBox", "Columns")
    fill(actions_box)
    pad(actions_box, left=spec.COLUMN_GAP)
    align(actions_box, vertical=V_FILL)
    actions = add(blueprint, unreal.VerticalBox, "ActionsColumn", "ActionsColumnBox")
    align(actions, horizontal=H_FILL, vertical=V_FILL)
    align(rule(blueprint, "ActionsRule", "ActionsColumn", spec.COLUMN_RULE, "edge"), horizontal=H_FILL)
    # THE COLUMN HEADER (`.colhead`), above the scroll box so it stays put; the C++ collapses it on a tab with no action,
    # which leaves the gap under the rule as it was.
    gap = add(blueprint, unreal.SizeBox, "ActionsGap", "ActionsColumn")
    gap.set_height_override(float(spec.COLUMN_PADDING_TOP))
    header = add(blueprint, unreal.HorizontalBox, "ActionHeader", "ActionsColumn")
    # ITS RIGHT AS THE ROWS' COLUMNS', which end the inset from the scroll bar before it (2026-12-18).
    pad(header, left=spec.ACTION_PADDING_X, right=spec.ACTION_PADDING_X + spec.SCROLL_TEXT_INSET,
        bottom=spec.ACTION_HEADER_PADDING_BOTTOM)
    head_px, spacing = spec.FONT_PX["action_header"], spec.ACTION_HEADER_LETTER_SPACING
    action_words, material_words, gold_words, days_words = spec.ACTION_HEADER_WORDS
    head = add(blueprint, unreal.TextBlock, "ActionHeaderAction", "ActionHeader")
    style_text(head, action_words, head_px, "grey", letter_spacing=spacing)
    fill(head)
    material, gold, days = spec.ACTION_COLUMN_WIDTHS
    cost_column(blueprint, "ActionHeaderMaterialColumn", "ActionHeader", material)
    cost_words(add(blueprint, unreal.TextBlock, "ActionHeaderMaterial", "ActionHeaderMaterialColumn"), material_words,
               "grey", head_px, letter_spacing=spacing)
    cost_column(blueprint, "ActionHeaderGoldColumn", "ActionHeader", gold)
    cost_words(add(blueprint, unreal.TextBlock, "ActionHeaderGold", "ActionHeaderGoldColumn"), gold_words, "grey",
               head_px, right=True, letter_spacing=spacing)
    cost_column(blueprint, "ActionHeaderDaysColumn", "ActionHeader", days)
    cost_words(add(blueprint, unreal.TextBlock, "ActionHeaderDays", "ActionHeaderDaysColumn"), days_words, "grey",
               head_px, right=True, letter_spacing=spacing)
    # THE VIEW'S HEAD (the owner, 2026-12-18), under the column header and above the scroll box, as the mocks place it.
    view_head(blueprint, "ActionsColumn")
    action_scroll = add(blueprint, unreal.ScrollBox, "ActionScroll", "ActionsColumn")
    fill(action_scroll)
    # NO INSET ON THE ACTIONS' SLOT: each action row takes it inside its ground (`make_craft_action_row`) and every
    # other row on its own slot (the C++), so a waiting row's ground keeps the list's whole width (2026-12-18).
    add(blueprint, unreal.VerticalBox, "ActionBox", "ActionScroll")

    align(rule(blueprint, "ResultRule", "ActionsColumn", spec.COLUMN_RULE, "edge"), horizontal=H_FILL)
    # THE PREVIEW (`.preview`), as the merchant's: the chosen action and what it does, its residue and its cost, a grey
    # key and its value; then what the days will bring (`.warn`). The C++ collapses the rows it does not use.
    rows = add(blueprint, unreal.VerticalBox, "PreviewRows", "ActionsColumn")
    pad(rows, top=spec.RESULT_PADDING_TOP)
    preview_row(blueprint, "PreviewRow1", "PreviewKey1", "PreviewValue1")
    preview_row(blueprint, "PreviewRow2", "PreviewKey2", "PreviewValue2")
    preview_row(blueprint, "PreviewRow3", "PreviewKey3", "PreviewValue3")
    warn = add(blueprint, unreal.TextBlock, "PreviewWarn", "ActionsColumn")
    style_text(warn, "", spec.FONT_PX["warn"], "warn", wrap=True)
    pad(warn, top=spec.WARN_MARGIN_TOP)
    message = add(blueprint, unreal.TextBlock, "MessageLabel", "ActionsColumn")
    style_text(message, "", spec.FONT_PX["preview"], "ink", wrap=True)
    pad(message, top=spec.WARN_MARGIN_TOP)

    cancel_and_confirm(blueprint, "ActionsColumn", "Choose an action to see what it costs")

    finish(blueprint, parent, SCREEN_ASSET)


def make_merchant_screen():
    """The merchant's screen, `6_merchant.png`, `6_merchant_buy.png` and `6_merchant_buyback.png` (crafting slice 5):
    the forge's panel and top row, then the list (`.col` with `.head`, the pieces and `.quiet`), the card, and the
    right-hand column -- the trade's lines, a grey note, the result rule, the preview's five rows (`.preview`), the hint
    (`.quiet`, right-aligned), a refusal where the forge's mocks draw `.warn`, and Cancel and the confirm."""
    parent = parent_class(MERCHANT_PARENT)
    blueprint = fresh_blueprint(MERCHANT_ASSET, parent)
    panel_and_top(blueprint, "Merchant")

    # 1. THE LIST, 380 pixels: its heading and pieces (made at run time into `PieceBox`), and the note under them.
    pieces_column = add(blueprint, unreal.SizeBox, "PiecesColumn", "Columns")
    pieces_column.set_width_override(float(spec.COLUMN_WIDTHS[0]))
    align(pieces_column, vertical=V_FILL)
    add(blueprint, unreal.VerticalBox, "PiecesStack", "PiecesColumn")
    align(rule(blueprint, "PiecesRule", "PiecesStack", spec.COLUMN_RULE, "edge"), horizontal=H_FILL)
    piece_scroll = add(blueprint, unreal.ScrollBox, "PieceScroll", "PiecesStack")
    fill(piece_scroll)
    pad(piece_scroll, top=spec.COLUMN_PADDING_TOP)
    # NO INSET ON THE PIECES' SLOT: each piece takes it inside its ground (`make_craft_piece`) and the heading on its own
    # slot (the C++), so the chosen piece's ground keeps the list's whole width (2026-12-18).
    add(blueprint, unreal.VerticalBox, "PieceBox", "PieceScroll")
    quiet(blueprint, "ListNote", "PieceScroll", inset=spec.SCROLL_TEXT_INSET)

    # 2. THE CARD, as the forge's.
    card_column(blueprint)

    # 3. WHAT THE TRADE IS, the rest of the width: the lines and their note, then under the rule the preview, the hint,
    # a refusal, and the buttons.
    info = add(blueprint, unreal.VerticalBox, "InfoColumn", "Columns")
    fill(info)
    pad(info, left=spec.COLUMN_GAP)
    align(rule(blueprint, "InfoRule", "InfoColumn", spec.COLUMN_RULE, "edge"), horizontal=H_FILL)
    info_scroll = add(blueprint, unreal.ScrollBox, "InfoScroll", "InfoColumn")
    fill(info_scroll)
    pad(info_scroll, top=spec.COLUMN_PADDING_TOP)
    pad(add(blueprint, unreal.VerticalBox, "InfoBox", "InfoScroll"), right=spec.SCROLL_TEXT_INSET)
    # `style="padding-left:0"` in the mocks: the note starts at the column's edge, as the lines above it do.
    quiet(blueprint, "ColumnNote", "InfoScroll", left=False, inset=spec.SCROLL_TEXT_INSET)

    align(rule(blueprint, "ResultRule", "InfoColumn", spec.COLUMN_RULE, "edge"), horizontal=H_FILL)
    rows = add(blueprint, unreal.VerticalBox, "PreviewRows", "InfoColumn")
    pad(rows, top=spec.RESULT_PADDING_TOP)
    preview_row(blueprint, "PreviewRow1", "PreviewKey1", "PreviewValue1")
    preview_row(blueprint, "PreviewRow2", "PreviewKey2", "PreviewValue2")
    preview_row(blueprint, "PreviewRow3", "PreviewKey3", "PreviewValue3")
    preview_row(blueprint, "PreviewRow4", "PreviewKey4", "PreviewValue4")
    preview_row(blueprint, "PreviewRow5", "PreviewKey5", "PreviewValue5")

    # `style="text-align:right;padding-right:0"` in the mocks.
    hint = quiet(blueprint, "ShiftHint", "InfoColumn", right=False)
    hint.set_editor_property("justification", JUSTIFY_RIGHT)

    message = add(blueprint, unreal.TextBlock, "MessageLabel", "InfoColumn")
    style_text(message, "", spec.FONT_PX["warn"], "warn", wrap=True)
    pad(message, top=spec.WARN_MARGIN_TOP)

    cancel_and_confirm(blueprint, "InfoColumn", "Choose a piece to sell")

    finish(blueprint, parent, MERCHANT_ASSET)


def main():
    global FONT
    FONT = the_fonts()
    # THE TAB FIRST, as the old generator makes its choice button before the screens that copy it.
    make_craft_tab()
    make_craft_piece()
    make_craft_line()
    make_craft_action_row()
    make_craft_card_row()
    make_crafting_screen()
    make_merchant_screen()
    delete_if_present(RETIRED_ASSET)
    editor_assets.save_directory(INTERFACE_DIR, recursive=True)
    log("done")


main()
