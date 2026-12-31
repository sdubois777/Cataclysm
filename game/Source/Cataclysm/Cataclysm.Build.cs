// Copyright Stephen Dubois. All Rights Reserved.

using UnrealBuildTool;

/// <summary>
/// The primary game module: the player, combat, abilities, items and dungeons.
/// </summary>
public class Cataclysm : ModuleRules
{
	public Cataclysm(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// This module uses a flat layout (AbilitySystem/, Character/, Player/)
		// rather than the Public/Private split. Without adding the module root
		// here, includes such as "AbilitySystem/CataclysmAttributeSet.h" do not
		// resolve, because UnrealBuildTool only adds Public and Private
		// automatically.
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",

			// The empire and strategy layer.
			//
			// THE DEPENDENCY RUNS THIS WAY AND ONLY THIS WAY. CataclysmEmpire's
			// own build file says so: the game module may use the empire layer,
			// never the reverse. Adding it here is what that sentence always
			// anticipated, and UCataclysmDayClock's header named the moment --
			// "That dependency is allowed and is not needed yet."
			//
			// IT IS NEEDED NOW because ECataclysmDungeonType and
			// ECataclysmDungeonSubType moved into that module. They were
			// declared in Dungeon/CataclysmEnemyScore.h here, and what kind a
			// dungeon is, is decided by the surge scheduler in the empire layer,
			// which could not see them. Issue #1083.
			//
			// PUBLIC, NOT PRIVATE, because Dungeon/CataclysmEnemyScore.h and
			// Player/CataclysmGameMode.h both name those enums in public
			// headers, so anything depending on this module needs them too.
			"CataclysmEmpire",

			// Click-to-move. SimpleMoveToLocation and the path following
			// component both live in AIModule, which is what actually walks a
			// character along a navigation path. Without a NavMeshBoundsVolume in
			// the level it finds no path and the character does not move, and
			// nothing reports why -- see the test map the generator builds.
			"AIModule",
			"NavigationSystem",

			// The Gameplay Ability System. GameplayTags is public because
			// attribute sets, abilities and item data all expose tags in their
			// headers; GameplayTasks is a hard dependency of GameplayAbilities.
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",

			// Widgets. Interface/CataclysmInventoryWidget.h derives from
			// UUserWidget, so a UMG type appears in a public header of this
			// module and UMG cannot be kept private the way Niagara below is.
			// Issue #735.
			//
			// ALL THREE ARE NEEDED, AND ADDING ONLY UMG DOES NOT COMPILE. UMG
			// lists Slate and SlateCore as PRIVATE dependencies of itself, so
			// neither propagates to whoever depends on UMG, while UMG's own
			// public headers include SlateCore headers. This is exactly the
			// cost issue #650 recorded when the canvas heads-up display was
			// chosen over a widget in the first place.
			"UMG",
			"Slate",
			"SlateCore",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"NetCore",

			// Save files. `FCataclysmSaveStorage` writes the three save records
			// as JSON through FJsonObjectConverter, which is JsonUtilities, and
			// the migration chain works on an FJsonObject, which is Json.
			//
			// PRIVATE, AND IT STAYS PRIVATE ONLY WHILE NOTHING OUTSIDE THIS
			// MODULE INCLUDES `Save/CataclysmSaveMigration.h`. That header names
			// FJsonObject in a function signature, so another module including
			// it would need Json itself. Nothing does today. If one ever has to,
			// move Json to the public list rather than forward-declaring around
			// it -- the same cost UMG above already pays. Issue #529.
			"Json",
			"JsonUtilities",

			// Particle effects. Private rather than public, and deliberately:
			// no header in this module exposes a Niagara type, and the only
			// thing that needs it is the automation test reading the four
			// effect type assets built by tools/generate_effect_types.py.
			// Making it public would put Niagara on every module that depends
			// on this one. Issue #555.
			"Niagara",

			// The Death boss's graveyard test reads the steps mesh's vertex positions from its mesh description, which
			// the editor keeps whatever the renderer. That test names a mesh description type inside
			// WITH_EDITORONLY_DATA, and the grey models of the Void's town and War's field are made of one; no header
			// in this module does, so it is private for Niagara's reason above.
			"MeshDescription",

			// Those grey models are made in code when the first such floor is built (`ACataclysmOpenGround`), through the
			// engine's own mesh description of a static mesh, which this module names. Private: no header here does.
			"StaticMeshDescription",

			// Two things built from triangles in code, both with the engine's own plugin, which is enabled by
			// default, so the project file does not list it. Private for Niagara's reason above: both headers only
			// forward-declare the component.
			// - The Cataclysm boss room's round floor, round wall and round pillars, built by
			//   `ACataclysmDungeonFloor`. Issue #3037.
			// - A cone-shaped wind-up marker, drawn as a fan of triangles: the Psyker's Mind Lash, a 120 degree cone
			//   (issue #3037, slice S4).
			"ProceduralMeshComponent",

			// The particle system components and assets of the older particle system, Cascade:
			// `UParticleSystemComponent` and `UParticleSystem`, which the Headstone, the Warlord, the Soul Ember, the
			// dungeon floor and the particle effect helper use. Unreal 5.9 moved them out of the Engine module into
			// the Cascade plugin's CascadeRuntime module; the plugin is enabled by default, so the project file does
			// not list it. The include paths did not change. Private for Niagara's reason above: only .cpp files
			// include them.
			"CascadeRuntime",

			// A character's body parts, asked by a search with the engine's own shape tests: `CataclysmBodyParts`, issue
			// #3032. Private for Niagara's reason above: its header names no type of them. ChaosCore holds the boxes that the
			// shapes are made of; without it the editor's build compiles and does not link.
			"Chaos",
			"ChaosCore",
			"PhysicsCore",

			// What a picture cost on the graphics card: `RHIGetGPUFrameCycles`, asked once, by the film of the player's own
			// bodies (`CataclysmPlayerBodies.cpp`, not in the shipped game). The engine links this module itself, so its
			// header is found without this line and the file compiles; without it the editor's build does not link.
			"RHI",
		});
	}
}
