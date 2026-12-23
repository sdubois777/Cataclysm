// Copyright Stephen Dubois. All Rights Reserved.

using UnrealBuildTool;

/// <summary>
/// Editor-only tooling: data import and validation commandlets, asset actions,
/// and the pipeline that turns the design spreadsheet into DataTables.
///
/// Never compiled into a packaged build. Anything here can safely assume the
/// editor is present.
/// </summary>
public class CataclysmEditor : ModuleRules
{
	public CataclysmEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// The same flat layout the Cataclysm module uses, and for the same
		// reason: without the module root here, an include such as
		// "CataclysmLevelAuthoring.h" from a file in Tests/ does not resolve,
		// because UnrealBuildTool only adds Public and Private automatically
		// and this module has neither.
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"UnrealEd",
			"Cataclysm",
			"CataclysmEmpire",

			// FFontData and FTypefaceEntry, for the widget authoring helper that makes a
			// font from a TrueType file (crafting screen slice 1, 2026-12-17).
			"SlateCore",

			// ANavMeshBoundsVolume, for the level authoring helper that gives the
			// sandbox level its navigation bounds.
			"NavigationSystem",

			// FBSPOps::csgPrepMovingBrush, which builds a bounds volume's brush
			// collision, so a packaged game sizes the volume by more than a
			// point. Issue #3053. UnrealEd depends on it only privately, so it is
			// named here.
			"BSPUtils",

			// SimpleMoveToLocation, AAIController and the path following
			// component, for the test that walks a clicked path across a real
			// navigation mesh (issues #1174 and #793). The Cataclysm module
			// already depends on it publicly; it is named here because this
			// module now calls into it directly.
			// It also holds UCrowdManager and UCrowdFollowingComponent, which the
			// crowd test on a navigable floor reads. Issue #761.
			"AIModule",

			// UAbilitySystemComponent::SetNumericAttributeBase, for the test in
			// which a Corrupted Stalker without mana chases a player across a
			// real navigation mesh (2026-12-21). The Cataclysm module depends on
			// it publicly, which gives this module its headers and does not link
			// it.
			"GameplayAbilities",

			// The widget authoring helper, which builds a Widget Blueprint's
			// tree because the editor's Python layer cannot reach it. All four
			// are needed together and none is spare:
			//   UMG          UWidget, UPanelWidget, UUserWidget, UWidgetTree
			//   UMGEditor    UWidgetBlueprint and UWidgetBlueprintFactory
			//   Kismet       FKismetEditorUtilities::CompileBlueprint
			//   AssetTools   IAssetTools::CreateAsset
			// UnrealEd above already brings FBlueprintEditorUtils.
			"UMG",
			"UMGEditor",
			"Kismet",
			"AssetTools",

			// The nodes of an animation Blueprint's graph, for CataclysmAnimationAuthoring, which gives the player's graph a
			// second way to play a clip.
			"AnimGraph",
			"AnimGraphRuntime",
			"BlueprintGraph",
		});
	}
}
