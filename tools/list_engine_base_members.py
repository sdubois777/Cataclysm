"""Write `tools/engine_base_members.json`: the data members of the engine classes this project's classes derive from.

    python tools/list_engine_base_members.py           # read the engine headers and write the list
    python tools/list_engine_base_members.py --check   # compare the list with the headers; write nothing

`tools/check_hidden_members.py` reads the list to find a local named after a member a class inherits from the engine
(compiler warning C4458: `Pawn` from AController, `Mesh` from ACharacter). The hosted continuous integration machine
has no engine, so the list is checked in, and `--check` (run by a test wherever the engine is installed) says when it
no longer matches the headers.

THE ENGINE is found at `CATACLYSM_UE_ROOT` when set, else at `unreal_build.ENGINE_ROOT` (which `UE_ROOT` overrides). Each class's header is
named in ENGINE_CLASSES; a class whose engine parent is not in that table stops the chain there, and a missing header
or class is an error rather than an empty entry.
"""

from __future__ import annotations

import json
import os
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from check_hidden_members import ENGINE_MEMBERS, class_blocks, data_members, prepared  # noqa: E402

from unreal_build import ENGINE_ROOT as DEFAULT_ENGINE  # noqa: E402

# Each engine class the project derives from (directly or through another listed class), and its header under
# Engine/Source/Runtime. UObject is where every chain stops; its members are not listed.
ENGINE_CLASSES = {
    "AActor": "Engine/Classes/GameFramework/Actor.h",
    "APawn": "Engine/Classes/GameFramework/Pawn.h",
    "ACharacter": "Engine/Classes/GameFramework/Character.h",
    "AController": "Engine/Classes/GameFramework/Controller.h",
    "AAIController": "AIModule/Classes/AIController.h",
    "APlayerController": "Engine/Classes/GameFramework/PlayerController.h",
    "AInfo": "Engine/Classes/GameFramework/Info.h",
    "AGameModeBase": "Engine/Classes/GameFramework/GameModeBase.h",
    "UActorComponent": "Engine/Classes/Components/ActorComponent.h",
    "UVisual": "UMG/Public/Components/Visual.h",
    "UWidget": "UMG/Public/Components/Widget.h",
    "UUserWidget": "UMG/Public/Blueprint/UserWidget.h",
}


def engine_root() -> pathlib.Path:
    return pathlib.Path(os.environ.get("CATACLYSM_UE_ROOT", DEFAULT_ENGINE))


def read_engine(root: pathlib.Path | None = None) -> dict:
    """{class: {"parent": engine parent or None, "members": sorted names}} read from the headers."""
    runtime = (root or engine_root()) / "Engine" / "Source" / "Runtime"
    listed = {}
    for name, relative in ENGINE_CLASSES.items():
        header = runtime / relative
        if not header.is_file():
            raise FileNotFoundError(f"{name}: no header at {header}")
        found = [(bases, body) for block, bases, body in class_blocks(prepared(header.read_text(encoding="utf-8")))
                 if block == name]
        if not found:
            raise LookupError(f"{name}: no class with a body in {header}")
        bases, body = found[0]
        parent = next((base for base in bases if base in ENGINE_CLASSES), None)
        listed[name] = {"parent": parent, "header": relative, "members": sorted(data_members(body))}
    return listed


def rendered(listed: dict) -> str:
    return json.dumps(listed, indent=1, sort_keys=True) + "\n"


def main(argv: list[str] | None = None) -> int:
    argv = sys.argv[1:] if argv is None else argv
    listed = read_engine()
    if "--check" in argv:
        same = ENGINE_MEMBERS.is_file() and ENGINE_MEMBERS.read_text(encoding="utf-8") == rendered(listed)
        print(f"{ENGINE_MEMBERS.name} {'matches' if same else 'DOES NOT MATCH'} the headers under {engine_root()}")
        return 0 if same else 1
    ENGINE_MEMBERS.write_text(rendered(listed), encoding="utf-8", newline="\n")
    print(f"Wrote {ENGINE_MEMBERS.name}: {len(listed)} classes, "
          f"{sum(len(entry['members']) for entry in listed.values())} members, from {engine_root()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
