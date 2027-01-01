"""What a figure wears is a row, and every item base of the seven slots says what it shows (`CataclysmPlayerFigure.cpp`)."""

from __future__ import annotations

import csv
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tools" / "models")]
import gear_look_bone as bone  # noqa: E402
import gear_look_iron as iron  # noqa: E402
import gear_look_mail as mail  # noqa: E402
import gear_look_robes as robes  # noqa: E402
import gear_look_robesbare as robesbare  # noqa: E402
import gear_look_shell as shell  # noqa: E402
import player_gear_export as written  # noqa: E402
import player_leather_game as leather  # noqa: E402

SOURCE = ROOT / "game" / "Source" / "Cataclysm" / "Character"
FIGURE = (SOURCE / "CataclysmPlayerFigure.cpp").read_text(encoding="utf-8")
HEADER = (SOURCE / "CataclysmPlayerFigure.h").read_text(encoding="utf-8")
#: The item slots whose pieces are seen on the figure, and the figure's slot each is worn in.
SLOTS = {"Head": "Head", "Shoulders": "Shoulders", "Chest": "Chest", "Gloves": "Hands", "Belt": "Belt", "Pants": "Pants", "Boots": "Boots"}
#: The six looks of the gear's plan (`gear_line.md`, 2026-12-30), by the base names of their pieces.
LOOKS = {
    1: "Helm Pauldrons Cuirass Gauntlets Cinch Greaves Sabatons",
    2: "Hood Mantle Jerkin Grips Purse Leggings Striders",
    3: "Circlet Amice Vestment Handwraps Sash Trousers Slippers",
    4: "Visage Epaulets Hauberk Vambraces Girdle Kilt Sollerets",
    5: "Casque Spaulders Carapace Cerements Baldric Faulds Treads",
    6: "Diadem Shawl Bonecoat Bindings Cord Wrappings Footwraps",
}
#: Whose pieces a look's bases show.
SHOWS = {1: "Iron", 2: "Leather", 3: "Robes", 4: "Mail", 5: "Shell", 6: "Bone"}


def bases() -> dict:
    """{a base's row name: its slot}, for the seven slots, as the design's table has them."""
    with open(ROOT / "game" / "Data" / "ItemBases.csv", encoding="utf-8", newline="") as file:
        return {row["Name"]: row["Slot"] for row in csv.DictReader(file) if row["Slot"] in SLOTS}


def base_rows() -> list:
    """[(base, piece or None)] of `BaseRows`."""
    table = FIGURE[FIGURE.index("const FBaseShows BaseRows[] = {"):]
    table = table[:table.index("\n\t\t};")]
    return [(base, piece or None) for base, piece in re.findall(r'\{TEXT\("(\w+)"\), (?:TEXT\("(\w+)"\)|nullptr)\}', table)]


def worn_rows() -> dict:
    """{a piece's name: (its slot, the man's package, the woman's)} of `WornRows`."""
    table = FIGURE[FIGURE.index("const FWornMesh WornRows[] = {"):]
    table = table[:table.index("\n\t\t};")]
    return {name: (slot, mans, womans) for name, slot, mans, womans in
            re.findall(r'\{TEXT\("(\w+)"\), EWornSlot::(\w+), TEXT\("([\w/]+)"\), TEXT\("([\w/]+)"\)', table)}


def test_every_base_of_the_seven_slots_says_what_it_shows():
    told = [base for base, _ in base_rows()]
    without = sorted(set(bases()) - set(told))
    assert not without, f"these item bases have no row in BaseRows (CataclysmPlayerFigure.cpp): {without}"
    assert not sorted(set(told) - set(bases())), "BaseRows names a base that is no base of the seven slots"
    assert len(told) == len(set(told)) == 42          # six bases a slot, each once


def test_a_base_shows_a_piece_of_its_own_slot():
    pieces = worn_rows()
    for base, piece in base_rows():
        if piece is not None:
            assert piece in pieces, f"{base} shows {piece}, which is no row of WornRows"
            assert pieces[piece][0] == SLOTS[bases()[base]], f"{base} is worn in {bases()[base]} and shows a piece of {pieces[piece][0]}"


def test_each_look_shows_its_own_pieces():
    shown = dict(base_rows())
    by_name = {name.split("_", 1)[1]: name for name in bases()}
    assert sorted(by_name) == sorted(" ".join(LOOKS.values()).split())           # the six looks are all 42 bases
    for look, names in LOOKS.items():
        for name in names.split():
            base = by_name[name]
            wanted = f"{SHOWS[look]}_{SLOTS[bases()[base]]}"
            assert shown[base] == wanted, f"{base} of look {look} shows {shown[base]} and not {wanted}"


def test_the_iron_rows_name_the_files_the_import_makes():
    pieces = worn_rows()
    for slot in written.SLOTS:
        assert pieces[f"Iron_{slot}"] == (slot, *(f"/Game/Models/PlayerGear/Iron/{written.names(iron, slot, sex)}" for sex in written.SEXES))
    covers = set(re.findall(r'TEXT\("/Game/Models/PlayerGear/Iron/(MI_Iron_\w+_Cover)"\)', FIGURE))
    assert covers == {f"MI_Iron_{slot}_Cover" for slot in iron.COVERS}


def test_the_rows_say_what_the_order_says_of_the_skin():
    table = FIGURE[FIGURE.index('{TEXT("Iron_Head")'):FIGURE.index("/** One row of the second table")]
    rows = {name: " ".join(body.split()) for name, body in re.findall(r'\{TEXT\("(Iron_\w+)"\), (.*?)\},\n', table, re.S)}
    assert "EWornHead::Nothing" in rows["Iron_Head"]                      # the helm is closed
    chest = rows["Iron_Chest"]
    assert "SkinBit(ESkinPlace::Trunk), false, SkinBit(ESkinPlace::Chest) | SkinBit(ESkinPlace::UpperArms), TEXT(" in chest       # hidden; covered
    assert "Neck" not in chest and "Forearms" not in chest and "Hips" not in chest
    assert "SkinBit(ESkinPlace::Wrists), false, SkinBit(ESkinPlace::Hands), TEXT(" in rows["Iron_Hands"]       # the gloves' leather is the hands' place
    assert "SkinBit(ESkinPlace::Hips) | SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Knees), false" in rows["Iron_Pants"]
    assert "SkinBit(ESkinPlace::Shins) | SkinBit(ESkinPlace::Feet), false" in rows["Iron_Boots"]
    for name in ("Iron_Shoulders", "Iron_Belt"):
        assert rows[name].endswith("0u, false"), name


def skin_rows(look: str) -> dict:
    """{slot: (the places hidden, the places covered, the cover's name or None, what stays of the head)} of a look's rows."""
    table = FIGURE[FIGURE.index("const FWornMesh WornRows[] = {"):FIGURE.index("/** One row of the second table")]
    out = {}
    for slot, body in re.findall(r'\{TEXT\("' + look + r'_(\w+)"\), (.*?)\},\n', table, re.S):
        hides, covers = body.split(" false")[0], "".join(body.split(" false")[1:])
        cover = re.search(r"/(MI_\w+_Cover)", covers)
        head = re.search(r"EWornHead::(\w+)", body)
        out[slot] = (set(re.findall(r"ESkinPlace::(\w+)", hides)), set(re.findall(r"ESkinPlace::(\w+)", covers)), cover.group(1) if cover else None, head.group(1) if head else "Seen")
    return out


def test_the_leathers_rows_are_what_its_models_say_of_themselves():
    rows, pieces = skin_rows("Leather"), worn_rows()
    shown = dict(base_rows())
    assert len(rows) == 7
    for name, row in leather.ROWS.items():
        slot = name.capitalize()
        assert rows[slot][:3] == (set(row["hides"]), set(row["covers"]), f"MI_Leather_{slot}_Cover" if row["covers"] else None), slot
        assert bool(row["covers"]) == (name in leather.COVERS) and rows[slot][3] == row.get("head", "Seen"), slot
        assert pieces[row["name"]] == (slot, *(f"/Game/Models/PlayerGear/Leather/SKM_Leather_{slot}_{sex}" for sex in written.SEXES))
        assert shown[row["base"]] == row["name"]


def test_the_robes_rows_are_what_their_models_say_of_themselves():
    shown = dict(base_rows())
    for look in (robes, robesbare):
        rows, pieces = skin_rows(look.NAME), worn_rows()
        assert set(rows) == set(look.HIDES)
        for slot in look.HIDES:
            assert rows[slot] == (set(look.HIDES[slot]), set(look.COVERED.get(slot, ())), f"MI_{look.NAME}_{slot}_Cover" if slot in look.COVERS else None, "Seen"), slot
            assert pieces[f"{look.NAME}_{slot}"] == (slot, *(f"/Game/Models/PlayerGear/{look.NAME}/{written.names(look, slot, sex)}" for sex in written.SEXES))
    assert all(shown[base] == f"Robes_{slot}" for slot, base in robes.ITEMS.items())
    assert "RobesBare_Hands" not in shown.values()          # the figure chooses it (`WornOf`), no base


def test_the_mails_rows_are_what_its_models_say_of_themselves():
    rows, pieces, shown = skin_rows("Mail"), worn_rows(), dict(base_rows())
    assert set(rows) == set(mail.HIDES)
    for slot in mail.HIDES:
        cover = f"MI_Mail_{slot}_Cover" if slot in mail.COVERED else None
        assert rows[slot] == (set(mail.HIDES[slot]) - {"Head"}, set(mail.COVERED.get(slot, ())), cover, "Nothing" if slot == "Head" else "Seen"), slot
        assert pieces[f"Mail_{slot}"] == (slot, *(f"/Game/Models/PlayerGear/Mail/{written.names(mail, slot, sex)}" for sex in written.SEXES))
    assert set(mail.COVERS) == set(mail.COVERED)            # a colour for what is covered, and none for what is not
    assert all(shown[base] == f"Mail_{slot}" for slot, base in mail.ITEMS.items())


def test_the_shells_rows_are_what_its_models_say_of_themselves():
    shown, rows, pieces = dict(base_rows()), skin_rows("Shell"), worn_rows()
    assert set(rows) == set(shell.HIDES) == set(shell.ITEMS)
    for slot in shell.HIDES:
        wanted = (set(shell.HIDES[slot]), set(shell.COVERED.get(slot, ())), f"MI_Shell_{slot}_Cover" if slot in shell.COVERS else None, "NoHair" if slot == "Head" else "Seen")
        assert rows[slot] == wanted, slot                   # NoHair: the beard stays under the casque
        assert pieces[f"Shell_{slot}"] == (slot, *(f"/Game/Models/PlayerGear/Shell/{written.names(shell, slot, sex)}" for sex in written.SEXES))
        assert shown[shell.ITEMS[slot]] == f"Shell_{slot}"


def test_the_bone_sets_rows_are_what_its_models_say_of_themselves():
    shown, rows, pieces = dict(base_rows()), skin_rows("Bone"), worn_rows()
    assert set(rows) == set(bone.HIDES) == set(bone.ITEMS)
    for slot in bone.HIDES:
        wanted = (set(bone.HIDES[slot]), set(bone.COVERED.get(slot, ())), f"MI_Bone_{slot}_Cover" if slot in bone.COVERS else None, "Seen")
        assert rows[slot] == wanted, slot                   # Seen: hair, brows and beard stay under the diadem
        assert pieces[f"Bone_{slot}"] == (slot, *(f"/Game/Models/PlayerGear/Bone/{written.names(bone, slot, sex)}" for sex in written.SEXES))
        assert shown[bone.ITEMS[slot]] == f"Bone_{slot}"


def test_no_row_hides_the_neck():
    table = FIGURE[FIGURE.index("const FWornMesh WornRows[] = {"):FIGURE.index("/** One row of the second table")]
    assert "ESkinPlace::Trunk" in table and "ESkinPlace::Neck" not in table


def test_the_header_says_in_one_line_what_a_row_says_of_the_skin():
    assert "A ROW SAYS OF EACH PLACE OF THE BODY'S SKIN: SHOWN (in neither number), HIDDEN (`Hides`: not drawn) OR COVERED (`Covers`: drawn in `Cover`" in HEADER


def test_the_player_is_dressed_in_what_it_has_on_whenever_its_gear_changes():
    player = (SOURCE / "CataclysmPlayerCharacter.cpp").read_text(encoding="utf-8")
    changed = player[player.index("void ACataclysmPlayerCharacter::OnEquipmentChanged()"):player.index("void ACataclysmPlayerCharacter::FillAbilitySlotsFromWornWeapon(")]
    assert changed.rstrip().endswith("WearLook();\n}".rstrip())
    assert "CataclysmPlayerFigure::Dress(*this, *Body, State->GetLook(), CataclysmPlayerFigure::WornOf(CataclysmPlayerFigure::BasesWornBy(Equipment)));" in player
