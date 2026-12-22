// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmDungeonLook.h"

#include "Cataclysm.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

const TCHAR* const FCataclysmDungeonLooks::Folder = TEXT("/Game/Effects/DungeonLook");
const TCHAR* const FCataclysmDungeonLooks::GroundMaterialPath =
	TEXT("/Game/Effects/DungeonLook/M_DungeonGround.M_DungeonGround");
const TCHAR* const FCataclysmDungeonLooks::WallMaterialPath =
	TEXT("/Game/Effects/DungeonLook/M_DungeonWall.M_DungeonWall");

const TCHAR* const FCataclysmDungeonLooks::PatternParameter = TEXT("Pattern");
const TCHAR* const FCataclysmDungeonLooks::SurfaceColourParameter = TEXT("SurfaceColour");
const TCHAR* const FCataclysmDungeonLooks::GapColourParameter = TEXT("GapColour");
const TCHAR* const FCataclysmDungeonLooks::GlowColourParameter = TEXT("GlowColour");
const TCHAR* const FCataclysmDungeonLooks::SurfaceRoughnessParameter = TEXT("SurfaceRoughness");
const TCHAR* const FCataclysmDungeonLooks::GapRoughnessParameter = TEXT("GapRoughness");
const TCHAR* const FCataclysmDungeonLooks::GapMetallicParameter = TEXT("GapMetallic");
const TCHAR* const FCataclysmDungeonLooks::VariationParameter = TEXT("Variation");
const TCHAR* const FCataclysmDungeonLooks::TileParameter = TEXT("TileCm");
const TCHAR* const FCataclysmDungeonLooks::DriftParameter = TEXT("Drift");
const TCHAR* const FCataclysmDungeonLooks::WarpParameter = TEXT("Warp");
const TCHAR* const FCataclysmDungeonLooks::BrightnessParameter = TEXT("Brightness");

const TCHAR* const FCataclysmDungeonLooks::NoGlow = TEXT("000000");

namespace
{
	/**
	 * THE EIGHT LOOKS. Every colour is at or under 30% brightness, the design document's limit for a surface of the
	 * world, so markers, hazards and creatures stay brighter than any floor. They are told apart by their patterns
	 * first and their colours second, because Death and Void are both dark and Famine and Pestilence are both brown
	 * (issue #573). None may be taken for ground that hurts, so each is at least 30 points of brightness darker than
	 * its own Cataclysm's effect colour. `tools/tests/test_dungeon_looks.py` checks all of it. The reasons for each are
	 * in `docs/DECISIONS.md`, 2026-12-21.
	 *
	 * Sender, pattern, ground {surface, gap}, walls {surface, gap}, glow, surface and gap roughness, gap metallic,
	 * variation, tile, drift, warp.
	 */
	const FCataclysmDungeonLook DungeonLookTable[] = {
		// CRACKED BASALT with embers in the cracks.
		{ECataclysmType::Demonic, TEXT("T_Look_Demonic"), {TEXT("2E201C"), TEXT("170E0C")},
		 {TEXT("3A1D16"), TEXT("1E0E0A")}, TEXT("6A3524"), 0.85f, 0.85f, 0.0f, 0.45f, 600.0f, 0.0f, 0.0f},
		// WORN BLUE FLAGSTONES, frost in the joints; walls of old bone and mortar.
		{ECataclysmType::Death, TEXT("T_Look_Death"), {TEXT("1C2A34"), TEXT("3B4850")},
		 {TEXT("444033"), TEXT("25231C")}, FCataclysmDungeonLooks::NoGlow, 0.8f, 0.7f, 0.0f, 0.45f, 600.0f, 0.0f, 0.0f},
		// SQUARE GREY PLATES, bolted in rows.
		{ECataclysmType::War, TEXT("T_Look_War"), {TEXT("40464D"), TEXT("1E2125")},
		 {TEXT("2C3238"), TEXT("15181B")}, FCataclysmDungeonLooks::NoGlow, 0.65f, 0.85f, 0.0f, 0.4f, 600.0f, 0.0f, 0.0f},
		// ROUND SWOLLEN GROWTH pressed together, narrow wet seams between.
		{ECataclysmType::Pestilence, TEXT("T_Look_Pestilence"), {TEXT("252E14"), TEXT("3A441E")},
		 {TEXT("2A2415"), TEXT("353D1F")}, FCataclysmDungeonLooks::NoGlow, 0.6f, 0.45f, 0.0f, 0.6f, 600.0f, 0.0f, 0.0f},
		// DRY MUD split into flat plates with straight edges.
		{ECataclysmType::Famine, TEXT("T_Look_Famine"), {TEXT("503F28"), TEXT("1F1810")},
		 {TEXT("3B2A18"), TEXT("1B130B")}, FCataclysmDungeonLooks::NoGlow, 0.95f, 0.95f, 0.0f, 0.4f, 600.0f, 0.0f, 0.0f},
		// SMOOTH PALE STONE, straight gold lines laid in it that meet in rayed stars. No circle: the game marks ground so.
		{ECataclysmType::Celestial, TEXT("T_Look_Celestial"), {TEXT("45443F"), TEXT("5A4212")},
		 {TEXT("38352C"), TEXT("5A4212")}, FCataclysmDungeonLooks::NoGlow, 0.55f, 0.45f, 1.0f, 0.4f, 800.0f, 0.0f, 0.0f},
		// BLACK AND WHITE STONE RUN TOGETHER, and slowly moving. Never in even bands, never fast: the design document's
		// rules for players with epilepsy, "Three rules that keep Chaos safe".
		{ECataclysmType::Chaos, TEXT("T_Look_Chaos"), {TEXT("151515"), TEXT("454545")},
		 {TEXT("262626"), TEXT("454545")}, FCataclysmDungeonLooks::NoGlow, 0.7f, 0.7f, 0.0f, 0.5f, 600.0f, 0.015f, 0.35f},
		// BROKEN VIOLET GLASS, a weak light in the breaks.
		{ECataclysmType::Void, TEXT("T_Look_Void"), {TEXT("17102A"), TEXT("0A0710")},
		 {TEXT("1C1230"), TEXT("0C0716")}, TEXT("45365E"), 0.45f, 0.6f, 0.0f, 0.6f, 600.0f, 0.0f, 0.0f},
	};

	FLinearColor DungeonLookColour(const TCHAR* Hex)
	{
		return FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
	}

	/** The material `On` wears from the one at `Path`: the one it already has, or a new one put on it. */
	UMaterialInstanceDynamic* DungeonLookMaterialOn(UInstancedStaticMeshComponent* On, const TCHAR* Path)
	{
		UMaterialInterface* Made = On ? LoadObject<UMaterialInterface>(nullptr, Path) : nullptr;
		if (!Made)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* Worn = Cast<UMaterialInstanceDynamic>(On->GetMaterial(0));
		if (!Worn || Worn->Parent != Made)
		{
			Worn = UMaterialInstanceDynamic::Create(Made, On);
			On->SetMaterial(0, Worn);
		}
		return Worn;
	}

	void DungeonLookPaint(UMaterialInstanceDynamic& Paint, const FCataclysmDungeonLook& Look,
						  const FCataclysmLookSurface& Surface, UTexture* Pattern)
	{
		using Looks = FCataclysmDungeonLooks;
		Paint.SetTextureParameterValue(Looks::PatternParameter, Pattern);
		Paint.SetVectorParameterValue(Looks::SurfaceColourParameter, DungeonLookColour(Surface.SurfaceHex));
		Paint.SetVectorParameterValue(Looks::GapColourParameter, DungeonLookColour(Surface.GapHex));
		Paint.SetVectorParameterValue(Looks::GlowColourParameter, DungeonLookColour(Look.GlowHex));
		Paint.SetScalarParameterValue(Looks::SurfaceRoughnessParameter, Look.SurfaceRoughness);
		Paint.SetScalarParameterValue(Looks::GapRoughnessParameter, Look.GapRoughness);
		Paint.SetScalarParameterValue(Looks::GapMetallicParameter, Look.GapMetallic);
		Paint.SetScalarParameterValue(Looks::VariationParameter, Look.Variation);
		Paint.SetScalarParameterValue(Looks::TileParameter, Look.TileCm);
		Paint.SetScalarParameterValue(Looks::DriftParameter, Look.Drift);
		Paint.SetScalarParameterValue(Looks::WarpParameter, Look.Warp);
	}
}

TConstArrayView<FCataclysmDungeonLook> FCataclysmDungeonLooks::All()
{
	return DungeonLookTable;
}

const FCataclysmDungeonLook& FCataclysmDungeonLooks::Of(ECataclysmType Sender)
{
	for (const FCataclysmDungeonLook& Look : DungeonLookTable)
	{
		if (Look.Sender == Sender)
		{
			return Look;
		}
	}
	return DungeonLookTable[0];
}

ECataclysmType FCataclysmDungeonLooks::SenderFor(const FCataclysmFloorBrief& Brief)
{
	return Brief.ArenaCataclysm != ECataclysmType::None ? Brief.ArenaCataclysm : Brief.Cataclysm;
}

bool FCataclysmDungeonLooks::Wear(ACataclysmDungeonFloor& Floor, ECataclysmType Sender)
{
	const FCataclysmDungeonLook& Look = Of(Sender);
	UTexture* Pattern = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), Folder, Look.Pattern, Look.Pattern));
	UMaterialInstanceDynamic* Ground = DungeonLookMaterialOn(Floor.Ground, GroundMaterialPath);
	UMaterialInstanceDynamic* Walls = DungeonLookMaterialOn(Floor.Walls, WallMaterialPath);
	if (!Pattern || !Ground || !Walls)
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("The dungeon's look could not be drawn: something in %s is missing. "
					"tools/generate_dungeon_look_assets.py builds it."),
			   Folder);
		return false;
	}

	// THE HIDDEN CHAMBER'S BLOCKS ARE THE SAME TWO SURFACES, so they wear the same two materials and not copies of them.
	Floor.ChamberGround->SetMaterial(0, Ground);
	Floor.ChamberWalls->SetMaterial(0, Walls);

	DungeonLookPaint(*Ground, Look, Look.Ground, Pattern);
	DungeonLookPaint(*Walls, Look, Look.Walls, Pattern);
	return true;
}

UMaterialInstanceDynamic* FCataclysmDungeonLooks::Darkened(UMaterialInterface* WallMaterial, UObject* Outer,
														   float Brightness)
{
	UMaterialInstanceDynamic* Worn = Cast<UMaterialInstanceDynamic>(WallMaterial);
	if (!Worn || !Worn->Parent || Worn->Parent->GetPathName() != WallMaterialPath)
	{
		return nullptr;
	}
	// FROM THE MATERIAL ITSELF AND NOT FROM `Worn`: a dynamic material's parent has to be one saved as an asset.
	UMaterialInstanceDynamic* Dark = UMaterialInstanceDynamic::Create(Worn->Parent, Outer);
	if (Dark)
	{
		Dark->CopyParameterOverrides(Worn);
		Dark->SetScalarParameterValue(BrightnessParameter, Brightness);
	}
	return Dark;
}
