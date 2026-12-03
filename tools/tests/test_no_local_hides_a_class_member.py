"""`tools/check_hidden_members.py`: no local or parameter is named after a data member of its own class (C4458).

The Unreal build treats C4458 as an error, and it cost a build seven times before this check. The cases below run on a
small source tree written for each test, so each states exactly what is in view; the engine's members come from the
checked-in `tools/engine_base_members.json`. The last tests run the check over the real tree and compare that list
with the engine's headers where the engine is installed.
"""
from __future__ import annotations

import json
import pathlib
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import check_hidden_members  # noqa: E402
import list_engine_base_members  # noqa: E402

ENGINE = json.loads(check_hidden_members.ENGINE_MEMBERS.read_text(encoding="utf-8"))


def _findings(tmp_path: pathlib.Path, header: str, cpp: str) -> list[tuple[str, str, str]]:
    """(function, name, class holding the member) of each finding in a tree of one header and one .cpp."""
    source = tmp_path / "Source"
    folder = source / "Mod" / "Kinds"
    folder.mkdir(parents=True)
    (folder / "Kinds.h").write_text(header, encoding="utf-8")
    (folder / "Kinds.cpp").write_text(cpp, encoding="utf-8")
    classes = check_hidden_members.Classes(source, engine=ENGINE)
    result = check_hidden_members.scan(source, classes)
    return [(finding.function, finding.name, finding.where) for finding in result.findings]


# THE TWO INCIDENTS, IN THEIR OWN WORDS. Window ghost-w1 (f2ce215db) and window death-w1 (935374d9c).
ENEMY = "class MOD_API AEnemy : public ACharacter\n{\n\tvoid WearTheGhostLook();\n};\n"
GHOST = ("void AEnemy::WearTheGhostLook()\n{\n\tTArray<UMeshComponent*> Meshes;\n"
         "\tfor (UMeshComponent* NAME : Meshes)\n\t{\n\t\tNAME->SetMaterial(0, nullptr);\n\t}\n}\n")
BRAIN = "class MOD_API ABrain : public AAIController\n{\n\tAActor* ChooseTarget(APawn* Driven) const;\n};\n"
HUNT = ("AActor* ABrain::ChooseTarget(APawn* Driven) const\n{\n"
        "\tfor (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)\n\t{\n"
        "\t\tAPawn* NAME = It->IsValid() ? (*It)->GetPawn() : nullptr;\n"
        "\t\tif (NAME)\n\t\t{\n\t\t\treturn NAME;\n\t\t}\n\t}\n\treturn nullptr;\n}\n")


def test_a_loop_variable_named_mesh_in_a_character_hides_acharacter_mesh(tmp_path):
    assert _findings(tmp_path, ENEMY, GHOST.replace("NAME", "Mesh")) == [("WearTheGhostLook", "Mesh", "ACharacter")]


def test_the_same_loop_with_the_variable_renamed_body_is_not_a_finding(tmp_path):
    assert _findings(tmp_path, ENEMY, GHOST.replace("NAME", "Body")) == []


def test_a_local_named_pawn_in_an_ai_controller_hides_acontroller_pawn(tmp_path):
    assert _findings(tmp_path, BRAIN, HUNT.replace("NAME", "Pawn")) == [("ChooseTarget", "Pawn", "AController")]


def test_the_same_local_renamed_hunted_is_not_a_finding(tmp_path):
    assert _findings(tmp_path, BRAIN, HUNT.replace("NAME", "Hunted")) == []


# THIS PROJECT'S OWN MEMBERS, held by the class or a project base: four of the seven incidents (ReachCm, c817b16e1).
MINION = ("class MOD_API ABase : public AActor\n{\nprotected:\n\tfloat ReachCm = 100.0f;\n};\n"
          "class MOD_API AMinion : public ABase\n{\n\tvoid Cast(float Reach);\n\tstatic void Spawn(float ReachCm);\n};\n")


def test_a_parameter_named_after_a_project_base_member_is_a_finding(tmp_path):
    cpp = "void AMinion::Cast(float ReachCm)\n{\n}\n"
    assert _findings(tmp_path, MINION, cpp) == [("Cast", "ReachCm", "ABase")]


def test_a_static_member_function_is_not_read_because_the_compiler_does_not_warn_there(tmp_path):
    """The first calibration over development found 38 such names, all in static functions, in a tree that builds."""
    cpp = "void AMinion::Spawn(float ReachCm)\n{\n\tfloat Owner = ReachCm;\n}\n"
    assert _findings(tmp_path, MINION, cpp) == []


@pytest.mark.parametrize("line", [
    "\tconst float LegCm =\n\t\tSpeed * ReachCm;\n",              # a continued line, not `Speed* ReachCm;`
    "\tif (bNear && ReachCm == 0.0f)\n\t{\n\t}\n",                # a condition, not `bNear&& ReachCm =`
    "\tReachCm = 2.0f;\n",                                        # an assignment to the member
    "\tthis->ReachCm = Other.ReachCm;\n",
])
def test_a_use_of_the_member_is_not_a_declaration(tmp_path, line):
    cpp = "void AMinion::Cast(float Reach)\n{\n\tconst float Speed = 1.0f;\n\tconst bool bNear = true;\n" + line + "}\n"
    assert _findings(tmp_path, MINION, cpp) == []


def test_a_lambda_parameter_and_a_comment_and_a_string(tmp_path):
    cpp = ("void AMinion::Cast(float Reach)\n{\n\t// float ReachCm = 1;\n\tconst TCHAR* Text = TEXT(\"float ReachCm = 1;\");\n"
           "\tauto Scaled = [](float ReachCm) { return ReachCm; };\n}\n")
    assert _findings(tmp_path, MINION, cpp) == [("Cast", "ReachCm", "ABase")]


def test_no_member_function_under_game_source_declares_a_name_its_class_holds(capsys):
    """THE REAL TREE. It builds with C4458 as an error, so this must find nothing; the scope printed with it shows how
    much was read, so "nothing" cannot come from a search that read nothing."""
    classes = check_hidden_members.Classes()
    result = check_hidden_members.scan(classes=classes)
    print(result.summary())
    found = [f"{finding.path.name}:{finding.line} {finding.owner}::{finding.function} declares {finding.name}, which "
             f"hides {finding.where}::{finding.name}" for finding in result.findings]
    assert not found, "\n".join(found) + "\n" + result.summary()
    # A POSITIVE CONTROL: the read reached the classes the incidents were in, and found declarations to judge.
    assert result.bodies > 1000 and result.declarations > 5000, result.summary()
    chain = classes.chain
    assert chain("ACataclysmEnemyController").get("Pawn") == "AController"
    assert chain("ACataclysmEnemyCharacter").get("Mesh") == "ACharacter"


def test_the_engine_member_list_holds_the_members_the_incidents_hid():
    assert "Pawn" in ENGINE["AController"]["members"]
    assert "Mesh" in ENGINE["ACharacter"]["members"]
    assert ENGINE["AAIController"]["parent"] == "AController"
    assert ENGINE["ACharacter"]["parent"] == "APawn"


def test_the_engine_member_list_matches_the_engine_headers():
    """Wherever the engine is installed. The hosted machine has none, and the skip says where it looked."""
    root = list_engine_base_members.engine_root()
    if not (root / "Engine" / "Source" / "Runtime").is_dir():
        pytest.skip(f"no Unreal Engine headers at {root / 'Engine' / 'Source' / 'Runtime'} "
                    f"(set CATACLYSM_UE_ROOT to compare tools/engine_base_members.json with them)")
    listed = list_engine_base_members.rendered(list_engine_base_members.read_engine(root))
    assert check_hidden_members.ENGINE_MEMBERS.read_text(encoding="utf-8") == listed, (
        "tools/engine_base_members.json no longer matches the engine headers: run "
        "python tools/list_engine_base_members.py")
