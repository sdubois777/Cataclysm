"""DirectX 12 compiles shader model 6, and only 6. The project owner's ruling of 2026-12-11.

The owner, on the Death boss's art: "I actually think we should use all of the headstones and just fix the shader 6
issue." The headstones, crypt pieces and stairs in the art packs are Nanite meshes, and Nanite needs shader model 6.
The engine's `Engine/Config/BaseEngine.ini` targets `PCD3D_SM5` alone for DirectX 12, so until this change a Nanite
mesh drew its fallback mesh, in the editor and in the packaged game.

`game/Config/DefaultEngine.ini` changes that with two lines, in the form the engine's own
`Engine/Plugins/Experimental/USDPregen/Templates/PregenProject/Config/DefaultEngine.ini` writes:

    -D3D12TargetedShaderFormats=PCD3D_SM5
    +D3D12TargetedShaderFormats=PCD3D_SM6

A `-` line removes an entry from the list the engine's base config built, a `+` line adds one. SM5 is removed rather
than kept beside SM6 so that every material is not compiled and cooked twice; see docs/DECISIONS.md. DirectX 11 is
left at the engine's SM5.

HOW IT IS READ: line by line, not with configparser, because the meaning is in the order of the `-` and `+` lines and
configparser keeps one value per key.
"""

from __future__ import annotations

import pathlib
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
ENGINE_INI = REPO_ROOT / "game" / "Config" / "DefaultEngine.ini"
sys.path.insert(0, str(REPO_ROOT / "tools"))
from unreal_build import ENGINE_ROOT  # noqa: E402
BASE_ENGINE_INI = ENGINE_ROOT / "Engine" / "Config" / "BaseEngine.ini"

SECTION = "[/Script/WindowsTargetPlatform.WindowsTargetSettings]"
D3D12 = "D3D12TargetedShaderFormats"
D3D11 = "D3D11TargetedShaderFormats"

#: What UE 5.8's BaseEngine.ini gives the D3D12 list, line 3412. Read from the engine instead when it is installed;
#: `test_the_engines_base_list_is_still_shader_model_5` says when this copy has gone stale.
PINNED_BASE_D3D12 = ["PCD3D_SM5"]


def section_lines(text: str, section: str = SECTION) -> list[str]:
    """The lines inside one section, comments and blank lines dropped."""
    lines: list[str] = []
    inside = False
    for raw in text.splitlines():
        line = raw.strip()
        if line.startswith("[") and line.endswith("]"):
            inside = line == section
            continue
        if inside and line and not line.startswith(";"):
            lines.append(line)
    return lines


def apply_array_lines(base: list[str], lines: list[str], key: str) -> list[str]:
    """Apply the `-key=` and `+key=` lines to a base list, in order, as the engine's config does."""
    result = list(base)
    for line in lines:
        name, _, value = line.partition("=")
        if name == f"-{key}":
            result = [entry for entry in result if entry != value]
        elif name == f"+{key}" and value not in result:
            result.append(value)
        elif name == f"!{key}":
            result = []
        elif name == key:
            result = [value]
    return result


def base_d3d12_list() -> list[str]:
    if BASE_ENGINE_INI.is_file():
        lines = section_lines(BASE_ENGINE_INI.read_text(encoding="utf-8", errors="replace"))
        return apply_array_lines([], lines, D3D12)
    return list(PINNED_BASE_D3D12)


def project_lines() -> list[str]:
    return section_lines(ENGINE_INI.read_text(encoding="utf-8"))


def test_directx_12_targets_shader_model_6_and_nothing_else():
    targeted = apply_array_lines(base_d3d12_list(), project_lines(), D3D12)
    assert targeted == ["PCD3D_SM6"], (
        f"DirectX 12 would compile {targeted}. The owner ruled shader model 6 on 2026-12-11 so that the Nanite art "
        "draws in full; SM5 is removed so every material is not compiled twice. See this file's docstring.")


def test_directx_11_is_left_at_the_engines_list():
    touching = [line for line in project_lines() if line.lstrip("-+!.").startswith(f"{D3D11}=")]
    assert touching == [], f"DefaultEngine.ini changes the DirectX 11 list, which the ruling leaves alone: {touching}"


def test_the_default_rhi_is_still_directx_12():
    assert "DefaultGraphicsRHI=DefaultGraphicsRHI_DX12" in project_lines()


def test_the_reader_applies_removes_and_adds_in_order():
    lines = [f"-{D3D12}=PCD3D_SM5", f"+{D3D12}=PCD3D_SM6"]
    assert apply_array_lines(["PCD3D_SM5"], lines, D3D12) == ["PCD3D_SM6"]
    assert apply_array_lines(["PCD3D_SM5"], lines[1:], D3D12) == ["PCD3D_SM5", "PCD3D_SM6"]
    assert apply_array_lines(["PCD3D_SM5"], lines[:1], D3D12) == []
    assert apply_array_lines(["PCD3D_SM5"], [f"!{D3D12}=ClearArray", f"+{D3D12}=PCD3D_SM6"], D3D12) == ["PCD3D_SM6"]


@pytest.mark.skipif(not BASE_ENGINE_INI.is_file(), reason=f"no engine at {BASE_ENGINE_INI}, so the pinned base was not checked")
def test_the_engines_base_list_is_still_shader_model_5():
    lines = section_lines(BASE_ENGINE_INI.read_text(encoding="utf-8", errors="replace"))
    assert apply_array_lines([], lines, D3D12) == PINNED_BASE_D3D12, (
        "The engine's BaseEngine.ini no longer targets SM5 alone for DirectX 12; update PINNED_BASE_D3D12 and check "
        "that the project's `-` line still removes what the base adds.")
