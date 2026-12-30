"""Enter in a text field must not leave the keyboard dead.

`UEditableTextBox` starts with `ClearKeyboardFocusOnCommit` true: Enter then takes the focus from everything, and no key,
Escape included, does anything until a click. Every text field of the interface turns that off. Found by a reader on
2026-12-30 in the Enchanter's search field; the three name fields had it too. The fields of a generated screen are plain
assets, so nothing but the C++ that owns them can say it.
"""

import re
from pathlib import Path

INTERFACE = Path(__file__).resolve().parents[2] / "game/Source/Cataclysm/Interface"
FIELD = re.compile(r"TObjectPtr<UEditableTextBox>\s+(\w+);")


def fields() -> list[tuple[str, str]]:
    return [(header.stem, name) for header in sorted(INTERFACE.glob("*.h"))
            for name in FIELD.findall(header.read_text(encoding="utf-8"))]


def test_the_text_fields_are_found() -> None:
    assert {name for _, name in fields()} >= {"EnchantmentSearchBox", "NameBox", "ConfirmNameBox"}


def test_enter_leaves_every_text_field_typed_into() -> None:
    dead = [f"{stem}: {name}" for stem, name in fields()
            if f"{name}->SetClearKeyboardFocusOnCommit(false);" not in (INTERFACE / f"{stem}.cpp").read_text(encoding="utf-8")]
    assert not dead, f"after Enter in these fields every key is dead until a click: {dead}"
