// Copyright Stephen Dubois. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

/// <summary>
/// The editor target. Adds the editor tooling module on top of the two runtime
/// modules the game target ships.
/// </summary>
public class CataclysmEditorTarget : TargetRules
{
	public CataclysmEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;

		ExtraModuleNames.AddRange(new string[] { "Cataclysm", "CataclysmEmpire", "CataclysmEditor" });

		// SHELLTOOLSET STAYS OFF although AllToolsets lists it as a dependency. Without this, Unreal 5.9 enables a plugin
		// the .uproject disables ("Enabled": false) whenever an enabled plugin depends on it, and AllToolsets does; with
		// it, UnrealBuildTool's ShouldIgnorePluginDependency drops that dependency and the editor's plugin manager does
		// the same (TargetRules.Trim.cs, PluginManager.cpp, 5.9.0). game/README.md's toolset table says why it is off.
		bDisabledPluginsOverrideDependencies = true;
	}
}
