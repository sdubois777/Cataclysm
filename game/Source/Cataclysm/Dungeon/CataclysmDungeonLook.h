// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Containers/ArrayView.h"
#include "Empire/CataclysmRoster.h"

class ACataclysmDungeonFloor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
struct FCataclysmFloorBrief;

/** What the ground of a look is made of, or its walls. */
struct FCataclysmLookSurface
{
	/** The slab, plate or shard, as sRGB hex with no leading hash. The brightest this surface gets: tone only darkens. */
	const TCHAR* SurfaceHex;

	/** The joint, crack, seam or inlaid line between them. */
	const TCHAR* GapHex;
};

/**
 * What one Cataclysm's dungeons are drawn with. The table of eight is in the `.cpp` and in `docs/Cataclysm_GDD_v2.md`
 * section XIII, "How the eight dungeons are told apart"; `tools/tests/test_dungeon_looks.py` holds the two together.
 */
struct FCataclysmDungeonLook
{
	/** Whose dungeons wear it. */
	ECataclysmType Sender;

	/** Its picture, one of the textures in `FCataclysmDungeonLooks::Folder`. */
	const TCHAR* Pattern;

	FCataclysmLookSurface Ground;
	FCataclysmLookSurface Walls;

	/** Light the gaps give off, or `NoGlow`. */
	const TCHAR* GlowHex;

	/** How dull the surface and its gaps are. Never below `SmoothestRoughness`. */
	float SurfaceRoughness;
	float GapRoughness;

	/** 1 where the gaps are metal, else 0. */
	float GapMetallic;

	/** How far the picture's tone darkens the colour, from 0 to 1. */
	float Variation;

	/** How much of the world one picture covers. */
	float TileCm;

	/** Pictures a second its slow second layer moves, and how far that pushes the pattern about: 0 but for Chaos. */
	float Drift;
	float Warp;
};

/**
 * The look of each dungeon: the floor and wall materials worn by a floor, chosen by the Cataclysm that sent the dungeon.
 * Issues #810 and #573. The owner, 2026-12-21: "Each dungeon type will have its own look based on it's cataclysm
 * eventually". Until this every floor was the engine's grey test grid.
 */
struct CATACLYSM_API FCataclysmDungeonLooks
{
	/** Where `tools/generate_dungeon_look_assets.py` puts the eight textures and the two materials. They are in git. */
	static const TCHAR* const Folder;
	static const TCHAR* const GroundMaterialPath;
	static const TCHAR* const WallMaterialPath;

	/** The two materials' parameters, set by `Wear`. */
	static const TCHAR* const PatternParameter;
	static const TCHAR* const SurfaceColourParameter;
	static const TCHAR* const GapColourParameter;
	static const TCHAR* const GlowColourParameter;
	static const TCHAR* const SurfaceRoughnessParameter;
	static const TCHAR* const GapRoughnessParameter;
	static const TCHAR* const GapMetallicParameter;
	static const TCHAR* const VariationParameter;
	static const TCHAR* const TileParameter;
	static const TCHAR* const DriftParameter;
	static const TCHAR* const WarpParameter;
	static const TCHAR* const BrightnessParameter;

	/** Black: the gaps give off no light. */
	static const TCHAR* const NoGlow;

	/** The least any roughness in the table may be. Smoother than about 0.4 and the engine traces reflections for the
	 *  whole floor, which the game cannot afford. */
	static constexpr float SmoothestRoughness = 0.42f;

	/** The eight, in the enum's order. */
	static TConstArrayView<FCataclysmDungeonLook> All();

	/** The look of `Sender`'s dungeons, and Demonic's for nobody's: the damage a dungeon nobody sent also deals. */
	static const FCataclysmDungeonLook& Of(ECataclysmType Sender);

	/** Whose look a floor wears: the boss's own on a Cataclysm's arena, else whoever sent the dungeon. */
	static ECataclysmType SenderFor(const FCataclysmFloorBrief& Brief);

	/**
	 * Dresses `Floor` in `Sender`'s look. CALL IT BEFORE `ACataclysmDungeonFloor::Build`, which hands the ground's and
	 * the walls' materials on to a round room, its pillars, the colosseum's gates and stands and the graveyard's bier.
	 * Called on a floor already dressed it changes the colours of the same two materials, so all of those change too.
	 *
	 * @return false with the materials not in this checkout, and then the floor keeps the engine's grey grid.
	 */
	static bool Wear(ACataclysmDungeonFloor& Floor, ECataclysmType Sender);

	/**
	 * A copy of `WallMaterial` drawn at `Brightness` of its own, for a struck pillar or a crashed gate, or null when
	 * `WallMaterial` is not a dungeon look's.
	 */
	static UMaterialInstanceDynamic* Darkened(UMaterialInterface* WallMaterial, UObject* Outer, float Brightness);
};
