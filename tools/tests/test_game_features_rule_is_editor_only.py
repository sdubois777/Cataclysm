"""The asset manager's GameFeatureData rule is editor only. Issue #3219.

The GameFeatures plugin reaches this project only through AllToolsets, which Cataclysm.uproject enables for the Editor
target alone. The cooker runs as the editor and refuses to cook without a rule for GameFeatureData, so the rule must
exist; but a packaged game has no GameFeatureData class, and a rule that is not editor only fails the engine's
"AssetBaseClassLoaded" ensure on every packaged launch.
"""

import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GAME_INI = ROOT / "game" / "Config" / "DefaultGame.ini"
UPROJECT = ROOT / "game" / "Cataclysm.uproject"


def _game_feature_rules() -> list[str]:
    return [
        line
        for line in GAME_INI.read_text(encoding="utf-8").splitlines()
        if line.lstrip().startswith("+PrimaryAssetTypesToScan=") and 'PrimaryAssetType="GameFeatureData"' in line
    ]


def test_there_is_exactly_one_game_feature_data_rule() -> None:
    rules = _game_feature_rules()
    assert len(rules) == 1, f"expected one GameFeatureData rule in {GAME_INI.name}, found {len(rules)}: {rules}"


def test_the_game_feature_data_rule_is_editor_only() -> None:
    (rule,) = _game_feature_rules()
    flag = re.search(r"\bbIsEditorOnly=(\w+)", rule)
    assert flag is not None, f"the GameFeatureData rule states no bIsEditorOnly: {rule}"
    assert flag.group(1) == "True", (
        "the GameFeatureData rule must be editor only: a packaged game has no GameFeatureData class, and the rule "
        f"fails the AssetBaseClassLoaded ensure on every launch. It says bIsEditorOnly={flag.group(1)}."
    )


def test_game_features_reaches_the_project_only_through_editor_only_plugins() -> None:
    """The reason the rule may be editor only: no plugin enabled for the game target brings Game Features in."""
    plugins = json.loads(UPROJECT.read_text(encoding="utf-8"))["Plugins"]
    # ENABLED FOR MORE THAN THE EDITOR: no target list at all, or a list naming any target but the editor.
    for_the_game = [
        plugin["Name"]
        for plugin in plugins
        if plugin.get("Enabled")
        and (not plugin.get("TargetAllowList") or any(target != "Editor" for target in plugin["TargetAllowList"]))
    ]
    assert "GameFeatures" not in for_the_game, (
        "GameFeatures is enabled for the game target, so the packaged game has the class and the rule need not be "
        "editor only; revisit issue #3219"
    )
    assert "AllToolsets" not in for_the_game, "AllToolsets is enabled for the game target; revisit issue #3219"
