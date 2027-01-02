// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Cataclysm.h"
#include "Character/CataclysmCharacterBase.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

const TCHAR* const ACataclysmTelegraphMarker::DesignedOutlineHex = TEXT("0A0F12");
const TCHAR* const ACataclysmTelegraphMarker::DesignedRingHex = TEXT("FF3020");
const TCHAR* const ACataclysmTelegraphMarker::DesignedInnerHex = TEXT("FFD9CF");
const TCHAR* const ACataclysmTelegraphMarker::DesignedFillHex = TEXT("FF3020");
const TCHAR* const ACataclysmTelegraphMarker::HazardFloorMaterialPath = TEXT("/Game/Effects/M_HazardFloor.M_HazardFloor");
const TCHAR* const ACataclysmTelegraphMarker::HazardMaterialPath = TEXT("/Game/Effects/M_HazardGround.M_HazardGround");

/** The ground hazard's look: its material, loaded by path. A named namespace rather than an anonymous one, because a
 *  unity build joins this file to others. */
namespace CataclysmHazardLook
{
	TAutoConsoleVariable<FString> CVarMaterial(
		TEXT("Cataclysm.HazardGround.Material"),
		TEXT(""),
		TEXT("Object path of the material ground that can hurt the player is drawn with. Empty uses "
			 "/Game/Effects/M_HazardGround. A path that does not load draws the flat marker instead."),
		ECVF_Default);

	/** The paths already found missing, so each is tried and reported once per session rather than once per zone. */
	TSet<FString>& Missing()
	{
		static TSet<FString> Paths;
		return Paths;
	}

	/**
	 * An asset by path, or null with ONE log line naming it. Not a ConstructorHelpers finder, because the material
	 * refers to a texture in a gitignored pack, and a finder that fails logs an error every run.
	 */
	template <typename T>
	T* Load(const TAutoConsoleVariable<FString>& Override, const TCHAR* Designed, const TCHAR* WhatItIs)
	{
		FString Path = Override.GetValueOnGameThread().TrimStartAndEnd();
		if (Path.IsEmpty())
		{
			Path = Designed;
		}
		if (Missing().Contains(Path))
		{
			return nullptr;
		}
		T* Found = LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Found)
		{
			Missing().Add(Path);
			UE_LOG(LogCataclysm, Warning,
				   TEXT("%s was not found, so ground that can hurt the player is drawn %s. Said once per session."),
				   *Path, WhatItIs);
		}
		return Found;
	}

}

namespace
{
	/**
	 * Which engine shape a marker is built from.
	 *
	 * TWO MESHES ON ONE ACTOR RATHER THAN TWO ACTOR CLASSES. Everything else
	 * about the two shapes is identical -- no collision, the same lifetime, the
	 * same owner, the same removal -- so splitting them would duplicate all of
	 * that to vary one asset path and one scale.
	 */
	const TCHAR* TelegraphCirclePath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* TelegraphLanePath = TEXT("/Engine/BasicShapes/Cube.Cube");

	/** Built by tools/generate_telegraph_material.py. Unlit, one vector
	 *  parameter. */
	const TCHAR* TelegraphMaterialPath =
		TEXT("/Game/Effects/M_TelegraphMarker.M_TelegraphMarker");

	/** The parameter that script names. Changing one without the other leaves
	 *  every marker at the material's default, which is the fill colour -- so
	 *  the rim would silently become a second fill. */
	const TCHAR* TelegraphColourParameter = TEXT("Colour");
	const TCHAR* TelegraphOpacityParameter = TEXT("Opacity");

	/**
	 * The four the sweeping fill is built from, named by
	 * tools/generate_telegraph_material.py.
	 *
	 * SweepOrigin and SweepScale are in the MESH's own space, not the world's
	 * and not the marker's. That is what lets one material serve both shapes:
	 * the cylinder and the cube map their texture coordinates differently, and
	 * local position does not. The scale is one over the distance from the
	 * origin to the edge along each axis, so the material's `Where` reaches
	 * exactly 1 at the edge, and an axis set to zero is one the sweep ignores.
	 *
	 * AN ALL-ZERO SweepScale MEANS NO SWEEP, which is the material's default and
	 * therefore what the three rings get without being told anything.
	 */
	const TCHAR* TelegraphSweepOriginParameter = TEXT("SweepOrigin");
	const TCHAR* TelegraphSweepScaleParameter = TEXT("SweepScale");
	const TCHAR* TelegraphSweepStartParameter = TEXT("SweepStartTime");
	const TCHAR* TelegraphSweepDurationParameter = TEXT("SweepDuration");
	const TCHAR* TelegraphSweepBandParameter = TEXT("SweepBand");


	/**
	 * Live overrides for the two colours, as sRGB hex without a leading hash.
	 *
	 * WHY THEY ARE WANTED. The project owner accepted cyan on 2026-08-12 with a
	 * stated reservation: red is the genre's colour for danger and a blue-green
	 * warning "just doesn't feel threatening". That is a judgement about how the
	 * game feels, which is the kind of thing that has to be settled by looking
	 * at it rather than by measuring swatches.
	 *
	 * The measured case against red is real and is why cyan is the default: this
	 * game's Demonic Cataclysm is lava and fire, so a red warning is at its least
	 * readable in the one environment that already exists. Both are one console
	 * command away, and the sandbox is where that argument gets settled.
	 *
	 *     Cataclysm.Telegraph.FillColour FF3020
	 *     Cataclysm.Telegraph.FillColour ""
	 *
	 * Empty uses the designed value, matching the other live overrides in this
	 * project, where zero means "use the design".
	 */
	TAutoConsoleVariable<FString> CVarTelegraphRingColour(
		TEXT("Cataclysm.Telegraph.RingColour"),
		TEXT(""),
		TEXT("sRGB hex, no leading hash, for the telegraph's bright ring and "
			 "its fill. Empty uses the designed FF3020."),
		ECVF_Default);

	TAutoConsoleVariable<FString> CVarTelegraphOutlineColour(
		TEXT("Cataclysm.Telegraph.OutlineColour"),
		TEXT(""),
		TEXT("sRGB hex, no leading hash, for the telegraph's outermost ring. "
			 "Empty uses the designed 0A0F12. This ring is what keeps the shape "
			 "readable against Celestial's gold and white, where the red ring "
			 "alone reaches 1.33:1."),
		ECVF_Default);

	TAutoConsoleVariable<FString> CVarTelegraphInnerColour(
		TEXT("Cataclysm.Telegraph.InnerColour"),
		TEXT(""),
		TEXT("sRGB hex, no leading hash, for the light line just outside the "
			 "fill. Empty uses the designed FFD9CF. This line is what keeps the "
			 "shape readable on War's mid grey and on Demonic lava, and without "
			 "it the worst case across the eight environments is 2.47:1, below "
			 "the 3:1 threshold."),
		ECVF_Default);

	/**
	 * Live override for how see-through the innermost band is.
	 *
	 * A NEGATIVE VALUE MEANS "USE THE DESIGN", rather than zero, because zero is
	 * a legitimate setting here: it makes the fill invisible and leaves the
	 * three rings, which is a real look worth being able to try.
	 */
	TAutoConsoleVariable<float> CVarTelegraphFillOpacity(
		TEXT("Cataclysm.Telegraph.FillOpacity"),
		-1.0f,
		TEXT("How opaque the telegraph's innermost band is, 0 to 1. Negative "
			 "uses the designed 0.35. Zero leaves only the three rings, which "
			 "is a legitimate look, which is why zero does not mean 'use the "
			 "design' here."),
		ECVF_Default);

	/**
	 * A hex string as a linear colour, falling back to Designed when it is empty
	 * or will not parse.
	 *
	 * IT FALLS BACK RATHER THAN FAILING because this reads a console variable a
	 * person typed. A typo should put the designed colour back and say so, not
	 * leave a marker black or refuse to draw the warning at all.
	 */
	FLinearColor ResolveColour(const FString& Override, const TCHAR* Designed)
	{
		FString Hex = Override.TrimStartAndEnd();
		Hex.RemoveFromStart(TEXT("#"));

		// THE LENGTH IS NOT ENOUGH ON ITS OWN, and checking only it was a real
		// bug here: FColor::FromHex does not report bad input, it returns
		// something. The word "nonsense" is eight characters, so a length-only
		// check accepted it and produced a colour nobody asked for instead of
		// falling back. The automation test for the fallback is what found it.
		bool bIsHex = Hex.Len() == 6 || Hex.Len() == 8;
		for (const TCHAR Character : Hex)
		{
			if (!FChar::IsHexDigit(Character))
			{
				bIsHex = false;
				break;
			}
		}

		if (bIsHex)
		{
			return FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
		}

		if (!Hex.IsEmpty())
		{
			UE_LOG(LogCataclysm, Warning,
				TEXT("Telegraph colour override '%s' is not 6 or 8 hex digits. "
					 "Using the designed %s instead."),
				*Override, Designed);
		}

		return FLinearColor::FromSRGBColor(FColor::FromHex(Designed));
	}

	/**
	 * Fills `Component` with the strip between two closed outlines, `Near` and `Far`, of as many corners each, both in
	 * the order of a growing angle; flat at `HeightCm` above the marker and wound to face up. No texture coordinates:
	 * the marker's material reads none.
	 */
	void FillTelegraphStrip(UProceduralMeshComponent* Component, const TArray<FVector2D>& Near,
							const TArray<FVector2D>& Far, float HeightCm)
	{
		const int32 Corners = Near.Num();
		if (!Component || Corners < 3 || Far.Num() != Corners)
		{
			return;
		}
		TArray<FVector> Vertices;
		TArray<FVector> Normals;
		TArray<int32> Indices;
		for (int32 Corner = 0; Corner < Corners; ++Corner)
		{
			Vertices.Add(FVector(Near[Corner], HeightCm));
			Vertices.Add(FVector(Far[Corner], HeightCm));
			Normals.Append({FVector::UpVector, FVector::UpVector});
			const int32 Next = (Corner + 1) % Corners;
			Indices.Append({2 * Corner, 2 * Next + 1, 2 * Corner + 1, 2 * Corner, 2 * Next, 2 * Next + 1});
		}
		Component->CreateMeshSection(0, Vertices, Indices, Normals, TArray<FVector2D>(), TArray<FColor>(),
									 TArray<FProcMeshTangent>(), /*bCreateCollision=*/false);
	}

	/** Spawns the actor and gives it its lifetime. Shared by both shapes. */
	ACataclysmTelegraphMarker* SpawnTelegraphMarker(AActor* Caster,
													const FVector& Location,
													const FRotator& Rotation,
													float Seconds)
	{
		UWorld* World = Caster ? Caster->GetWorld() : nullptr;
		if (!World || Seconds <= 0.0f)
		{
			return nullptr;
		}

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = Caster;

		// ALWAYS SPAWN. A marker is drawn on ground the attack is going to land
		// on, which is very often ground something is already standing on --
		// that is the point of it. Letting the engine adjust or refuse the spawn
		// would move the warning off the area it warns about.
		SpawnParams.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		// ON THE FLOOR UNDER THE POINT IT WAS GIVEN, NOT AT THE POINT. Issue #2863.
		// Every caller hands over `ACataclysmEnemyController::FloorUnder`. Until
		// issue #2878 that was the CREATURE's capsule bottom under the target's X
		// and Y, so where the target stood higher than the creature -- on the exit
		// stairs -- it was inside the raised ground and the warning could not be
		// seen at all. Since #2878 it is the surface under the point wherever there
		// is one, and this only adds `LiftCm`; it still places a marker handed any
		// other height.
		//
		// ONLY THE MARKER MOVES, AND ONLY UP OR DOWN. The point the attack is aimed
		// at is the caller's and is not changed here. Wherever there is a floor the
		// two now agree within `LiftCm`, raised ground included, which keeps issue
		// #471's rule that a telegraphed attack arrives where it was marked. A
		// judgement of the writing session; see `CataclysmEffectPlacement`.
		ACataclysmTelegraphMarker* Marker =
			World->SpawnActor<ACataclysmTelegraphMarker>(
				CataclysmEffectPlacement::OnTheFloor(World, Location), Rotation, SpawnParams);
		if (!Marker)
		{
			return nullptr;
		}

		// A LIFESPAN AS WELL AS AN EXPLICIT REMOVAL, deliberately belt and
		// braces. ACataclysmEnemyController dismisses the marker when the attack
		// lands and when a stun abandons the wind-up, and if some third way of
		// ending a wind-up is ever added and forgets to, the worst that happens
		// is a marker that outstays its attack by nothing rather than one that
		// stays on the floor for the rest of the level.
		// The ability's stated wind-up, kept because the sweeping fill needs it.
		// Set before ApplyColours runs, which is what reads it.
		Marker->WindUpSeconds = Seconds;

		Marker->SetLifeSpan(Seconds);
		return Marker;
	}
}

ACataclysmTelegraphMarker::ACataclysmTelegraphMarker()
{
	// Nothing to do per frame. It is drawn once, sits there, and is removed.
	PrimaryActorTick.bCanEverTick = false;

	Patch = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Patch"));
	RootComponent = Patch;
	Patch->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// THE RINGS ARE SIBLINGS OF THE FILL, NOT CHILDREN OF IT. The fill is scaled
	// to the marker's size, and a child would inherit that scale -- so a ring
	// sized as a fraction of its parent would grow with the marker instead of
	// staying a constant edge, which is what the three widths exist to avoid.
	Edge = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Edge"));
	Edge->SetupAttachment(RootComponent);
	Edge->SetAbsolute(false, false, /*bInAbsoluteScale=*/true);
	Edge->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Ring = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ring"));
	Ring->SetupAttachment(RootComponent);
	Ring->SetAbsolute(false, false, /*bInAbsoluteScale=*/true);
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Inner = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Inner"));
	Inner->SetupAttachment(RootComponent);
	Inner->SetAbsolute(false, false, /*bInAbsoluteScale=*/true);
	Inner->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// A CONE'S OR A REACH AREA'S FILL, AND THE OUTLINE STRIPS OF EVERY SHAPE BUT A CIRCLE, empty until one is shaped,
	// so a circle draws nothing extra. In centimetres, at a scale of one whatever the root's: each is built to size
	// rather than scaled from a unit mesh.
	for (TObjectPtr<UProceduralMeshComponent>* Slot : {&ConePatch, &ConeEdge, &ConeRing, &ConeInner})
	{
		const FName Name = Slot == &ConePatch ? TEXT("ConePatch")
			: Slot == &ConeEdge				  ? TEXT("ConeEdge")
			: Slot == &ConeRing				  ? TEXT("ConeRing")
											  : TEXT("ConeInner");
		*Slot = CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		(*Slot)->SetupAttachment(RootComponent);
		(*Slot)->SetAbsolute(false, false, /*bInAbsoluteScale=*/true);
		(*Slot)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	// BOTH FOUND HERE, EVEN THOUGH ONLY ONE IS USED PER MARKER. The static
	// ShowCircle and ShowLine below cannot look an asset up themselves: every
	// ConstructorHelpers finder calls CheckIfIsInConstructor and asserts outside
	// one. So the class default object carries both and each factory picks.
	//
	// Engine content, found by path, so this adds no asset to the project and
	// nothing to Git LFS -- the same arrangement the placeholder bodies use.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FoundCircle(TelegraphCirclePath);
	if (FoundCircle.Succeeded())
	{
		CircleMesh = FoundCircle.Object;
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> FoundLane(TelegraphLanePath);
	if (FoundLane.Succeeded())
	{
		LaneMesh = FoundLane.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FoundMaterial(
		TelegraphMaterialPath);
	if (FoundMaterial.Succeeded())
	{
		MarkerMaterial = FoundMaterial.Object;
	}
}

void ACataclysmTelegraphMarker::BuildCircleBand(UStaticMeshComponent* Component,
											   float BandRadiusCm, int32 StepsDown)
{
	if (!Component)
	{
		return;
	}
	Component->SetStaticMesh(CircleMesh);
	Component->SetWorldScale3D(FVector(
		(BandRadiusCm * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
		(BandRadiusCm * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
		MarkerThicknessCm / ACataclysmCharacterBase::BasicShapeSize));
	Component->SetRelativeLocation(
		FVector(0.0f, 0.0f, -MarkerThicknessCm * 0.2f * StepsDown));
}

// NO PIECE OF A MARKER LIES AT OR UNDER A MARK OF THE FLOOR (2026-12-30): see `FloorMarksStayUnderCm`.
static_assert(ACataclysmTelegraphMarker::LowestPieceOverTheFloorCm
				  == CataclysmEffectPlacement::LiftCm + ACataclysmTelegraphMarker::MarkerThicknessCm * 0.5f
						 - ACataclysmTelegraphMarker::MarkerThicknessCm * 0.2f * ACataclysmTelegraphMarker::LowestBandStepsDown,
			  "A marker stands LiftCm over the floor: LowestPieceOverTheFloorCm is written with that lift.");
static_assert(ACataclysmTelegraphMarker::LowestPieceOverTheFloorCm > CataclysmEffectPlacement::FloorMarksStayUnderCm,
			  "A telegraph marker's lowest piece must lie over every mark the floor draws.");

TArray<UMeshComponent*> ACataclysmTelegraphMarker::GetOutlineBands() const
{
	return OutlineIsStrips() ? TArray<UMeshComponent*>{ConeEdge.Get(), ConeRing.Get(), ConeInner.Get()}
							 : TArray<UMeshComponent*>{Edge.Get(), Ring.Get(), Inner.Get()};
}

TArray<FVector2D> ACataclysmTelegraphMarker::EdgeGrownBy(float GrowByCm) const
{
	if (IsLane())
	{
		const double AlongIt = LengthCm * 0.5 + GrowByCm;
		const double AcrossIt = RadiusCm + GrowByCm;
		return {FVector2D(-AlongIt, -AcrossIt), FVector2D(AlongIt, -AcrossIt), FVector2D(AlongIt, AcrossIt),
				FVector2D(-AlongIt, AcrossIt)};
	}

	TArray<FVector2D> Corners;
	if (!IsCone() || RadiusCm <= 0.0f)
	{
		return Corners;
	}
	const float HalfAngle = FMath::DegreesToRadians(AngleDegrees * 0.5f);
	const int32 Triangles = FMath::Max(1, FMath::CeilToInt(AngleDegrees / ConeDegreesPerTriangle));

	// THE APEX MOVED BACK so each straight side lies `GrowByCm` outside the fill's; a full circle has no sides to
	// move, and is only grown at its rim.
	const float Sine = FMath::Sin(HalfAngle);
	const float Back = (GrowByCm > 0.0f && AngleDegrees < 360.0f && Sine > KINDA_SMALL_NUMBER) ? GrowByCm / Sine : 0.0f;
	const float Reach = RadiusCm + GrowByCm + Back;
	Corners.Add(FVector2D(-Back, 0.0f));
	for (int32 Step = 0; Step <= Triangles; ++Step)
	{
		const float Angle = -HalfAngle + (2.0f * HalfAngle) * Step / Triangles;
		Corners.Add(FVector2D(-Back + Reach * FMath::Cos(Angle), Reach * FMath::Sin(Angle)));
	}
	return Corners;
}

void ACataclysmTelegraphMarker::BuildOutlineStrips(float HeightCm) const
{
	// THE CIRCLE'S THREE WIDTHS, OUTWARDS FROM THE EDGE, each strip beginning where the one inside it ends. None
	// overlaps another or the fill, so all three lie at one height and none has to be put under another.
	FillTelegraphStrip(ConeInner, EdgeGrownBy(0.0f), EdgeGrownBy(RimLightCm), HeightCm);
	FillTelegraphStrip(ConeRing, EdgeGrownBy(RimLightCm), EdgeGrownBy(RimLightCm + RimBrightCm), HeightCm);
	FillTelegraphStrip(ConeEdge, EdgeGrownBy(RimLightCm + RimBrightCm), EdgeGrownBy(OutlineThicknessCm), HeightCm);
}

void ACataclysmTelegraphMarker::ApplyColours()
{
	if (!MarkerMaterial)
	{
		// Left on the engine default, which is lit. Said out loud, because the
		// symptom -- a warning that dims with the room -- is exactly what issue
		// #539 was about and is easy to mistake for a lighting problem.
		UE_LOG(LogCataclysm, Warning,
			TEXT("%s was not found, so this telegraph is drawn with the engine's "
				 "lit default and its brightness will follow the room's lighting."),
			TelegraphMaterialPath);
		return;
	}

	const FLinearColor Ring3020 = ResolveColour(
		CVarTelegraphRingColour.GetValueOnAnyThread(), DesignedRingHex);
	const FLinearColor Outline = ResolveColour(
		CVarTelegraphOutlineColour.GetValueOnAnyThread(), DesignedOutlineHex);
	const FLinearColor InnerLine = ResolveColour(
		CVarTelegraphInnerColour.GetValueOnAnyThread(), DesignedInnerHex);

	const float OpacityOverride = CVarTelegraphFillOpacity.GetValueOnAnyThread();
	const float FillOpacity = OpacityOverride < 0.0f
		? DesignedFillOpacity
		: FMath::Clamp(OpacityOverride, 0.0f, 1.0f);

	// ONE MATERIAL, FOUR INSTANCES. The bands differ only in two parameter
	// values, so they share the asset and each gets its own dynamic instance to
	// set them on.
	//
	// THE THREE RINGS ARE FULLY OPAQUE and the fill is not. That split is the
	// whole arrangement: the rings carry the measured contrast and the fill only
	// tints the ground that hurts.
	auto Paint = [this](UMeshComponent* Component,
						const FLinearColor& Colour,
						float Opacity) -> UMaterialInstanceDynamic*
	{
		if (!Component)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* Instance =
			Component->CreateDynamicMaterialInstance(0, MarkerMaterial);
		if (Instance)
		{
			Instance->SetVectorParameterValue(TelegraphColourParameter, Colour);
			Instance->SetScalarParameterValue(TelegraphOpacityParameter, Opacity);
		}
		return Instance;
	};

	// THE THREE BOUNDARY BANDS ARE NOT SWEPT. They mark where the danger is and have to be visible from the first
	// frame, and the ground inside them is left alone. A CIRCLE'S ARE DISCS HOLLOWED BY THE MATERIAL, each a ring of
	// its own width (`DrawAsRing`). EVERY OTHER SHAPE'S ARE STRIPS ALONG ITS EDGE, each drawn whole (`DrawWhole`).
	//
	// ONE OF THE TWO MUST BE CALLED ON EVERY BAND. Until issue #553's change of 2026-12-21 a lane's and a cone's bands
	// were given neither, and the material draws a mesh given neither fully transparent once the world clock runs: a
	// charge lane and a sweep's cone had no outline, and the player saw where they ended only as the fill arrived.
	const TArray<UMeshComponent*> Bands = GetOutlineBands();
	auto PaintOutline = [&](const FLinearColor& MiddleColour)
	{
		UMaterialInstanceDynamic* const Paints[] = {Paint(Bands[0], Outline, 1.0f), Paint(Bands[1], MiddleColour, 1.0f),
													Paint(Bands[2], InnerLine, 1.0f)};
		if (OutlineIsStrips())
		{
			for (UMaterialInstanceDynamic* Strip : Paints)
			{
				DrawWhole(Strip);
			}
			return;
		}
		DrawAsRing(Paints[0], RadiusCm + OutlineThicknessCm, RimDarkCm);
		DrawAsRing(Paints[1], RadiusCm + RimBrightCm + RimLightCm, RimBrightCm);
		DrawAsRing(Paints[2], RadiusCm + RimLightCm, RimLightCm);
	};

	// AN AURA'S RING: THE TELEGRAPH'S OUTLINE AND INNER LINE, ITS OWN MIDDLE COLOUR, AND NO FILL. Ruled by the coordinating session on 2026-12-05.
	// The fill is hidden rather than painted see-through, so the ground inside an aura that is on for a whole fight is
	// not tinted for a whole fight.
	if (bIsAuraRing)
	{
		PaintOutline(ResolveColour(FString(), *AuraColourHex));
		if (Patch)
		{
			Patch->SetVisibility(false, /*bPropagateToChildren=*/false);
		}
		return;
	}

	// GROUND THAT IS HURTING NOW: THE TELEGRAPH'S OUTLINE AND INNER LINE, ITS DAMAGE TYPE'S COLOUR FOR THE MIDDLE RING
	// AND THE FILL, AND THE FILL DRAWN WHOLE rather than swept, because the damage is already there. Ruled by the
	// coordinating session on 2026-12-12: the type's colour at the telegraph's fill opacity, so it is not read as the
	// red of an attack about to land.
	if (bIsGroundHazard)
	{
		// THE LOOK RULED LATER THE SAME DAY, 2026-12-12: `M_HazardGround` on the fill AND NOTHING ELSE. The first build
		// of it kept the telegraph's dark outline band against a bright ring in the material; the owner played it and
		// asked for "the rings on the outside" to go, so the outline, the middle ring and the inner line are all hidden
		// and the pattern itself is the boundary. See `HazardIntensity` in the header.
		bHazardDrawnWithItsOwnMaterial = PaintTheHazard();
		if (bHazardDrawnWithItsOwnMaterial)
		{
			for (UMeshComponent* Gone : TArray<UMeshComponent*>{Edge.Get(), Ring.Get(), Inner.Get(), ConeEdge.Get(),
																ConeRing.Get(), ConeInner.Get()})
			{
				if (Gone)
				{
					Gone->SetVisibility(false, /*bPropagateToChildren=*/false);
				}
			}
			return;
		}

		// THE FLAT MARKER, WHEN THE MATERIAL IS MISSING: the outline, the type's ring, the inner line and the fill, as
		// first ruled, so ground that hurts is never left unmarked for want of an asset.
		PaintOutline(HazardColour);
		DrawWhole(Paint(FillMesh(), HazardColour, FillOpacity));
		DrawAtPriority(FCataclysmEnemyVisuals::BurningGround);
		return;
	}

	// A WARNING: ITS OUTLINE FROM THE FIRST FRAME AND ITS FILL OVER THE WIND-UP. A cone's and a reach area's fill is
	// their own mesh; it sweeps out from the apex or the middle (`ApplySweep`).
	PaintOutline(Ring3020);
	ApplySweep(Paint(FillMesh(), ResolveColour(CVarTelegraphRingColour.GetValueOnAnyThread(), DesignedFillHex), FillOpacity));
}

UMeshComponent* ACataclysmTelegraphMarker::FillMesh() const
{
	return IsCone() || IsReachArea() ? static_cast<UMeshComponent*>(ConePatch.Get())
									 : static_cast<UMeshComponent*>(Patch.Get());
}

void ACataclysmTelegraphMarker::ApplySweep(UMaterialInstanceDynamic* Fill) const
{
	const UWorld* World = GetWorld();
	if (!Fill || !World || WindUpSeconds <= 0.0f)
	{
		// Nothing to sweep over. Left on the material's all-zero SweepScale,
		// which draws the whole fill from the first frame -- which is the right
		// answer for a marker with no stated wind-up, rather than one that
		// never appears.
		return;
	}

	// THE MESH'S OWN SIZE, NOT THE MARKER'S. Local position is read before the
	// component's scale is applied, so these are the same two vectors whether a
	// marker is drawn at one metre or at six. Both engine basic shapes occupy a
	// BasicShapeSize cube centred on their own origin.
	const float Whole = ACataclysmCharacterBase::BasicShapeSize;
	const float Half = Whole * 0.5f;

	// A LANE SWEEPS FROM THE CASTER'S END, NOT FROM ITS MIDDLE. ShowLine rotates
	// the marker so local +X runs from the caster toward the point that was
	// aimed at, so local -X is the end the shot leaves from. Sweeping that way
	// means the fill travels the way the projectile will.
	//
	// A CIRCLE SWEEPS FROM ITS MIDDLE OUTWARDS, so the Y axis counts too and the
	// distance is radial.
	const FVector Origin = IsLane()
		? FVector(-Half, 0.0f, 0.0f)
		: FVector::ZeroVector;

	// One over the distance from the origin to the edge, per axis. Zero on an
	// axis the sweep ignores: a lane's width does not decide when a pixel is
	// drawn, and neither shape sweeps through its own thickness.
	// A CONE'S FAN IS BUILT IN CENTIMETRES AROUND ITS APEX, so the sweep runs from the apex and reaches its edge at
	// the cone's own radius rather than at a unit mesh's half width.
	// SO IS A REACH AREA'S, around its middle, reaching its edge at its longest ray.
	const FVector Reach = (IsCone() || IsReachArea()) && RadiusCm > 0.0f ? FVector(1.0f / RadiusCm, 1.0f / RadiusCm, 0.0f)
		: IsLane()									  ? FVector(1.0f / Whole, 0.0f, 0.0f)
													  : FVector(1.0f / Half, 1.0f / Half, 0.0f);

	Fill->SetVectorParameterValue(TelegraphSweepOriginParameter,
								  FLinearColor(Origin));
	Fill->SetVectorParameterValue(TelegraphSweepScaleParameter,
								  FLinearColor(Reach));

	// The world's clock, because the material's Time node reads the same one.
	Fill->SetScalarParameterValue(TelegraphSweepStartParameter,
								  static_cast<float>(World->GetTimeSeconds()));
	Fill->SetScalarParameterValue(TelegraphSweepDurationParameter,
								  WindUpSeconds);

	// EVERYTHING BEHIND THE LEADING EDGE, so the fill is a disc that grows
	// rather than a band that travels. The project owner compared the two on
	// 2026-08-14 and chose this: a growing disc says how much ground is already
	// committed, where a band only says where its edge is.
	Fill->SetScalarParameterValue(TelegraphSweepBandParameter,
								  FillCoversEverythingBehindTheEdge);
}

void ACataclysmTelegraphMarker::DrawWhole(UMaterialInstanceDynamic* Paint)
{
	if (!Paint)
	{
		return;
	}
	// NO SWEEP: `Where` is nought everywhere. PROGRESS PINNED AT 1, as a ring's is, so the answer does not depend on
	// the clock. AND A BAND OF 2, so `Progress - SweepBand` is -1 and every pixel passes `Where >= Progress - SweepBand`.
	Paint->SetVectorParameterValue(TelegraphSweepOriginParameter, FLinearColor(FVector::ZeroVector));
	Paint->SetVectorParameterValue(TelegraphSweepScaleParameter, FLinearColor(FVector::ZeroVector));
	Paint->SetScalarParameterValue(TelegraphSweepStartParameter, -1.0f);
	Paint->SetScalarParameterValue(TelegraphSweepDurationParameter, 0.0001f);
	Paint->SetScalarParameterValue(TelegraphSweepBandParameter, 2.0f);
}

void ACataclysmTelegraphMarker::DrawAsRing(UMaterialInstanceDynamic* Band, float BandRadiusCm, float WidthCm)
{
	if (!Band || BandRadiusCm <= 0.0f || WidthCm <= 0.0f)
	{
		return;
	}

	const float Half = ACataclysmCharacterBase::BasicShapeSize * 0.5f;

	Band->SetVectorParameterValue(TelegraphSweepOriginParameter,
								  FLinearColor(FVector::ZeroVector));
	Band->SetVectorParameterValue(
		TelegraphSweepScaleParameter,
		FLinearColor(FVector(1.0f / Half, 1.0f / Half, 0.0f)));

	// PROGRESS PINNED AT 1, because a ring is not a sweep -- it is the shape a
	// finished sweep leaves behind. A start time in the past divided by almost
	// no duration lands the material's saturate() on 1 whatever the world clock
	// happens to read, which a duration of zero would not: the clock is near
	// zero at the start of a session.
	Band->SetScalarParameterValue(TelegraphSweepStartParameter, -1.0f);
	Band->SetScalarParameterValue(TelegraphSweepDurationParameter, 0.0001f);

	// What shows is the outermost WidthCm of this band's own radius. Clamped,
	// because a width at or past the radius is a solid disc again, which is the
	// thing this exists to stop.
	Band->SetScalarParameterValue(TelegraphSweepBandParameter,
								  FMath::Min(WidthCm / BandRadiusCm, 1.0f));
}

void ACataclysmTelegraphMarker::ShapeAsCircle(float InRadiusCm)
{
	RadiusCm = InRadiusCm;
	LengthCm = 0.0f;

	if (Patch)
	{
		Patch->SetStaticMesh(CircleMesh);

		// The engine's basic shapes occupy a BasicShapeSize cube, so a scale of
		// 1 is that wide. A circle of RadiusCm needs twice its radius over that,
		// and the height is flattened to MarkerThicknessCm so it reads as a
		// patch on the floor rather than as a pillar.
		Patch->SetRelativeScale3D(FVector(
			(InRadiusCm * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
			(InRadiusCm * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
			MarkerThicknessCm / ACataclysmCharacterBase::BasicShapeSize));
	}

	// FOUR CONCENTRIC DISCS, EACH SMALLER AND HIGHER THAN THE ONE BELOW, so what
	// shows of each is a ring of its own width. Stacking solid discs draws the
	// bands without the material needing to know the shape's texture
	// coordinates, which the cylinder and the cube map differently.
	BuildCircleBand(Edge, InRadiusCm + OutlineThicknessCm, LowestBandStepsDown);
	BuildCircleBand(Ring, InRadiusCm + RimBrightCm + RimLightCm, 2);
	BuildCircleBand(Inner, InRadiusCm + RimLightCm, 1);
}

void ACataclysmTelegraphMarker::ShapeAsLane(float InLengthCm, float HalfWidthCm)
{
	RadiusCm = HalfWidthCm;
	LengthCm = InLengthCm;

	if (Patch)
	{
		Patch->SetStaticMesh(LaneMesh);

		// X along the lane, Y across it at twice the projectile's radius, Z
		// flattened. The width is the projectile's own body, so what is marked
		// is exactly what will pass through.
		Patch->SetRelativeScale3D(FVector(
			InLengthCm / ACataclysmCharacterBase::BasicShapeSize,
			(HalfWidthCm * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
			MarkerThicknessCm / ACataclysmCharacterBase::BasicShapeSize));
	}

	// The same three rings as a circle gets. A lane grows at both ends as well
	// as both sides, which is right: the rings mark the edge of the danger, and
	// the danger has an end. At the height of the fill's top.
	BuildOutlineStrips(MarkerThicknessCm * 0.5f);
}

bool ACataclysmTelegraphMarker::AnAttackOfIsMarked(const AActor* Creature)
{
	if (!Creature)
	{
		return false;
	}
	// EVERY MARKER IS OWNED BY WHOSE ATTACK IT WARNS OF (`SpawnTelegraphMarker`), so its owner's list holds it.
	for (const AActor* Owned : Creature->Children)
	{
		const ACataclysmTelegraphMarker* Marker = Cast<ACataclysmTelegraphMarker>(Owned);
		if (IsValid(Marker) && Marker->bIsAnAttacksWarning)
		{
			return true;
		}
	}
	return false;
}

ACataclysmTelegraphMarker* ACataclysmTelegraphMarker::ShowCircle(
	AActor* Caster, const FVector& Centre, float RadiusCm, float Seconds, const bool bWarnsOfAnAttack)
{
	// THE ONE METRE FLOOR, REFUSED HERE RATHER THAN BY EVERY CALLER. See the
	// header: a marker smaller than the creature standing in it is not a
	// telegraph. Returning null is the answer, not a failure.
	if (RadiusCm < SmallestUsefulRadiusCm)
	{
		return nullptr;
	}

	ACataclysmTelegraphMarker* Marker =
		SpawnTelegraphMarker(Caster, Centre, FRotator::ZeroRotator, Seconds);
	if (!Marker)
	{
		return nullptr;
	}

	Marker->ShapeAsCircle(RadiusCm);

	Marker->ApplyColours();

	UE_LOG(LogCataclysm, Verbose,
		TEXT("A telegraph circle of %.0f cm was drawn for %s for %.2f s."),
		RadiusCm, *GetNameSafe(Caster), Seconds);

	Marker->bIsAnAttacksWarning = bWarnsOfAnAttack;
	if (bWarnsOfAnAttack)
	{
		UCataclysmCombatEvents::NoteWarning(Caster, /*bOnTheGround=*/true);
	}
	return Marker;
}

ACataclysmTelegraphMarker* ACataclysmTelegraphMarker::ShowAuraRing(AActor* Caster, const FVector& Centre,
																float RadiusCm, const TCHAR* ColourHex)
{
	if (RadiusCm < SmallestUsefulRadiusCm)
	{
		return nullptr;
	}

	// SPAWNED WITH A LIFESPAN AS EVERY MARKER IS, THEN GIVEN NONE: an aura's ring lasts as long as its aura, and its
	// caller takes it away. The one second here is only `SpawnTelegraphMarker`'s refusal of a wind-up of nought.
	ACataclysmTelegraphMarker* Marker = SpawnTelegraphMarker(Caster, Centre, FRotator::ZeroRotator, 1.0f);
	if (!Marker)
	{
		return nullptr;
	}
	Marker->SetLifeSpan(0.0f);
	Marker->WindUpSeconds = 0.0f;
	Marker->RadiusCm = RadiusCm;
	Marker->LengthCm = 0.0f;
	Marker->bIsAuraRing = true;
	Marker->AuraColourHex = ColourHex ? ColourHex : TEXT("");

	if (Marker->Patch)
	{
		Marker->Patch->SetStaticMesh(Marker->CircleMesh);
		Marker->Patch->SetRelativeScale3D(FVector(
			(RadiusCm * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
			(RadiusCm * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
			MarkerThicknessCm / ACataclysmCharacterBase::BasicShapeSize));
		// NO FILL, HERE AS WELL AS IN `ApplyColours`, which returns before it hides anything when the material is
		// missing: a disc 12 m across held all fight would cover the floor the player is meant to read.
		Marker->Patch->SetVisibility(false, /*bPropagateToChildren=*/false);
	}
	Marker->BuildCircleBand(Marker->Edge, RadiusCm + OutlineThicknessCm, LowestBandStepsDown);
	Marker->BuildCircleBand(Marker->Ring, RadiusCm + RimBrightCm + RimLightCm, 2);
	Marker->BuildCircleBand(Marker->Inner, RadiusCm + RimLightCm, 1);
	Marker->ApplyColours();

	UE_LOG(LogCataclysm, Verbose, TEXT("An aura ring of %.0f cm was drawn for %s in %s."), RadiusCm,
		   *GetNameSafe(Caster), *Marker->AuraColourHex);
	return Marker;
}

ACataclysmTelegraphMarker* ACataclysmTelegraphMarker::ShowGroundHazard(AActor* Owner, const FVector& Start,
																	const FVector& End, float RadiusCm,
																	const FLinearColor& Colour)
{
	if (!(RadiusCm > 0.0f))
	{
		return nullptr;
	}

	// FLATTENED BEFORE MEASURING, as `ShowLine` measures: a lane's two ends can be at different heights. A zone whose
	// two ends differ only in height covers a circle round its start, so it is drawn as one.
	FVector Along = End - Start;
	Along.Z = 0.0f;
	const float Length = static_cast<float>(Along.Size());
	const bool bLane = Length > UE_KINDA_SMALL_NUMBER;

	// SPAWNED WITH A LIFESPAN AS EVERY MARKER IS, THEN GIVEN NONE, as an aura's ring is: the one second is only
	// `SpawnTelegraphMarker`'s refusal of a wind-up of nought. The zone takes it away.
	ACataclysmTelegraphMarker* Marker = SpawnTelegraphMarker(
		Owner, bLane ? Start + Along * 0.5f : Start, bLane ? Along.Rotation() : FRotator::ZeroRotator, 1.0f);
	if (!Marker)
	{
		return nullptr;
	}
	Marker->SetLifeSpan(0.0f);
	Marker->WindUpSeconds = 0.0f;
	Marker->bIsGroundHazard = true;
	Marker->HazardColour = Colour;

	if (bLane)
	{
		Marker->ShapeAsLane(Length, RadiusCm);
	}
	else
	{
		Marker->ShapeAsCircle(RadiusCm);
	}
	Marker->ApplyColours();

	UE_LOG(LogCataclysm, Verbose, TEXT("Ground that hurts was marked for %s: %s of %.0f cm, %.0f cm long."),
		   *GetNameSafe(Owner), bLane ? TEXT("a lane") : TEXT("a circle"), RadiusCm, Length);
	return Marker;
}

ACataclysmTelegraphMarker* ACataclysmTelegraphMarker::ShowLine(
	AActor* Caster, const FVector& Start, const FVector& End,
	float HalfWidthCm, float Seconds, const bool bWarnsOfAnAttack)
{
	return HalfWidthCm < SmallestUsefulRadiusCm ? nullptr
												: ShowNarrowLine(Caster, Start, End, HalfWidthCm, Seconds, bWarnsOfAnAttack);
}

ACataclysmTelegraphMarker* ACataclysmTelegraphMarker::ShowNarrowLine(
	AActor* Caster, const FVector& Start, const FVector& End,
	float HalfWidthCm, float Seconds, const bool bWarnsOfAnAttack)
{
	if (HalfWidthCm < SmallestLaneHalfWidthCm)
	{
		return nullptr;
	}

	// FLATTENED BEFORE MEASURING. The caster's centre and the point it aimed at
	// are at different heights -- one is a capsule centre and the other is
	// wherever the target stood -- so an unflattened length would be the
	// hypotenuse rather than the ground the lane covers.
	FVector Along = End - Start;
	Along.Z = 0.0f;
	const float Length = Along.Size();
	if (Length <= 0.0f)
	{
		// Aimed at its own feet. There is no lane, and drawing a zero-length one
		// would leave a square patch that says nothing about a direction.
		return nullptr;
	}

	// Placed at the middle of the lane rather than at its start, because a cube
	// is centred on its own origin. Rotated so its X axis runs along the lane.
	const FVector Middle = Start + Along * 0.5f;

	ACataclysmTelegraphMarker* Marker =
		SpawnTelegraphMarker(Caster, Middle, Along.Rotation(), Seconds);
	if (!Marker)
	{
		return nullptr;
	}

	Marker->ShapeAsLane(Length, HalfWidthCm);

	Marker->ApplyColours();

	UE_LOG(LogCataclysm, Verbose,
		TEXT("A telegraph lane %.0f cm long and %.0f cm wide was drawn for %s "
			 "for %.2f s."),
		Length, HalfWidthCm * 2.0f, *GetNameSafe(Caster), Seconds);

	Marker->bIsAnAttacksWarning = bWarnsOfAnAttack;
	if (bWarnsOfAnAttack)
	{
		UCataclysmCombatEvents::NoteWarning(Caster, /*bOnTheGround=*/true);
	}
	return Marker;
}

ACataclysmTelegraphMarker* ACataclysmTelegraphMarker::ShowCone(AActor* Caster, const FVector& Apex,
																 const FVector& Facing, float RadiusCm,
																 float AngleDegrees, float Seconds)
{
	FVector Flat = Facing;
	Flat.Z = 0.0f;
	if (RadiusCm < SmallestUsefulRadiusCm || AngleDegrees <= 0.0f || AngleDegrees > 360.0f || Flat.IsNearlyZero())
	{
		return nullptr;
	}

	// THE ACTOR TURNED TO FACE THE SWEEP, so the fan is built along its own forward axis.
	ACataclysmTelegraphMarker* Marker = SpawnTelegraphMarker(Caster, Apex, Flat.Rotation(), Seconds);
	if (!Marker)
	{
		return nullptr;
	}

	Marker->RadiusCm = RadiusCm;
	Marker->LengthCm = 0.0f;
	Marker->AngleDegrees = AngleDegrees;

	Marker->BuildConeFill();
	Marker->BuildOutlineStrips(0.0f);

	Marker->ApplyColours();

	UE_LOG(LogCataclysm, Verbose, TEXT("A telegraph cone of %.0f cm and %.0f degrees was drawn for %s for %.2f s."),
		   RadiusCm, AngleDegrees, *GetNameSafe(Caster), Seconds);
	Marker->bIsAnAttacksWarning = true;
	UCataclysmCombatEvents::NoteWarning(Caster, /*bOnTheGround=*/true);
	return Marker;
}

ACataclysmTelegraphMarker* ACataclysmTelegraphMarker::ShowWedgeHazard(AActor* Owner, const FVector& Apex,
																		const FVector& Facing, float RadiusCm,
																		float AngleDegrees, const FLinearColor& Colour)
{
	// SHAPED AND REFUSED AS A CONE'S WARNING IS, then kept and painted as ground that hurts now, as `ShowGroundHazard`
	// keeps a circle: the one second is only the refusal of a wind-up of nought.
	ACataclysmTelegraphMarker* Marker = ShowCone(Owner, Apex, Facing, RadiusCm, AngleDegrees, 1.0f);
	if (!Marker)
	{
		return nullptr;
	}
	Marker->SetLifeSpan(0.0f);
	Marker->WindUpSeconds = 0.0f;
	Marker->bIsAnAttacksWarning = false;
	Marker->bIsGroundHazard = true;
	Marker->HazardColour = Colour;
	Marker->ApplyColours();
	return Marker;
}

ACataclysmTelegraphMarker* ACataclysmTelegraphMarker::ShowReach(AActor* Caster, const FVector& Centre,
																  const TArray<float>& ReachCm, float Seconds,
																  float InnerRadiusCm)
{
	float Furthest = 0.0f;
	for (const float Each : ReachCm)
	{
		Furthest = FMath::Max(Furthest, Each);
	}
	if (ReachCm.Num() < 3 || Furthest < SmallestUsefulRadiusCm)
	{
		return nullptr;
	}

	// NOT TURNED: ray `i` runs at i/N of a turn from the world's +X, as the caller traced it.
	ACataclysmTelegraphMarker* Marker = SpawnTelegraphMarker(Caster, Centre, FRotator::ZeroRotator, Seconds);
	if (!Marker)
	{
		return nullptr;
	}
	Marker->LengthCm = 0.0f;
	Marker->AngleDegrees = 0.0f;
	// THE UNMARKED MIDDLE IS SET BEFORE THE BANDS ARE BUILT, which read it (slice L4, ruling K4).
	Marker->ReachInnerRadiusCm = FMath::Max(0.0f, InnerRadiusCm);
	Marker->SetReach(ReachCm);
	Marker->ApplyColours();

	UE_LOG(LogCataclysm, Verbose, TEXT("A reach area of %d rays, the longest %.0f cm, was drawn for %s for %.2f s."),
		   ReachCm.Num(), Furthest, *GetNameSafe(Caster), Seconds);
	Marker->bIsAnAttacksWarning = true;
	UCataclysmCombatEvents::NoteWarning(Caster, /*bOnTheGround=*/true);
	return Marker;
}

bool ACataclysmTelegraphMarker::SetReach(const TArray<float>& NewReachByRayCm)
{
	if (NewReachByRayCm.Num() < 3 || (ReachByRayCm.Num() > 0 && NewReachByRayCm.Num() != ReachByRayCm.Num()))
	{
		return false;
	}
	ReachByRayCm = NewReachByRayCm;
	RadiusCm = 0.0f;
	for (const float Each : ReachByRayCm)
	{
		RadiusCm = FMath::Max(RadiusCm, Each);
	}

	// THE CIRCLE'S BAND WIDTHS, as strips outside the edge, each beginning where the one inside it ends, all at the
	// fill's height. Until 2026-12-21 all three began at the edge and were told apart by height, which put the dark
	// one 2.4 cm under a marker placed 2 cm above the floor: under the floor.
	BuildReachBand(ConeInner, 0.0f, RimLightCm, /*bWholeFan=*/false);
	BuildReachBand(ConeRing, RimLightCm, RimLightCm + RimBrightCm, /*bWholeFan=*/false);
	BuildReachBand(ConeEdge, RimLightCm + RimBrightCm, OutlineThicknessCm, /*bWholeFan=*/false);
	BuildReachBand(ConePatch, 0.0f, 0.0f, /*bWholeFan=*/true);
	return true;
}

bool ACataclysmTelegraphMarker::ReachAreaCovers(const FVector& Where) const
{
	const int32 Rays = ReachByRayCm.Num();
	if (Rays < 3)
	{
		return false;
	}
	const FVector Local = Where - GetActorLocation();
	float Angle = FMath::Atan2(Local.Y, Local.X);
	if (Angle < 0.0f)
	{
		Angle += 2.0f * PI;
	}
	const float Step = Angle / (2.0f * PI) * Rays;
	const int32 Below = FMath::FloorToInt(Step) % Rays;
	const int32 Above = (Below + 1) % Rays;
	const float Between = Step - FMath::FloorToFloat(Step);
	const float Out = FVector2D(Local.X, Local.Y).Size();
	// ITS UNMARKED MIDDLE, its edge included: the Warlord's centre stone, on which exactly 4.7 m is safe (ruling K5).
	if (ReachInnerRadiusCm > 0.0f && Out <= ReachInnerRadiusCm)
	{
		return false;
	}
	return Out <= FMath::Lerp(ReachByRayCm[Below], ReachByRayCm[Above], Between);
}

bool ACataclysmTelegraphMarker::ShowItLanded(const TCHAR* ColourHex, float Seconds)
{
	if ((!IsReachArea() && !IsCone()) || Seconds <= 0.0f || !ColourHex || !*ColourHex || !MarkerMaterial || !ConePatch || !ConeRing)
	{
		return false;
	}
	UMaterialInstanceDynamic* Line = ConeRing->CreateDynamicMaterialInstance(0, MarkerMaterial);
	if (!Line)
	{
		return false;
	}
	// THE FILL GOES AT ONCE AND NOTHING IS LAID OVER THE GROUND. Only the bright line of the edge, the middle one of its
	// three, takes the colour for the moment: the dark and the light line beside it keep the warning's, so it reads as
	// the same area.
	ConePatch->SetVisibility(false);
	Line->SetVectorParameterValue(TelegraphColourParameter, ResolveColour(FString(), ColourHex));
	Line->SetScalarParameterValue(TelegraphOpacityParameter, 1.0f);
	DrawWhole(Line);
	LandedColourHex = ColourHex;
	SetLifeSpan(Seconds);
	return true;
}

bool ACataclysmTelegraphMarker::IsFillShown() const
{
	// A REACH AREA'S AND A CONE'S FILL IS A FAN OF ITS OWN; every other shape's is the flat patch.
	const USceneComponent* Fill = Patch;
	if (IsReachArea() || IsCone())
	{
		Fill = ConePatch;
	}
	return Fill && Fill->IsVisible();
}

bool ACataclysmTelegraphMarker::PaintWarningIn(const FLinearColor& Colour)
{
	if (bIsAuraRing || IsReachArea() || IsCone() || IsLane() || RadiusCm <= 0.0f || !MarkerMaterial || !Ring || !Patch)
	{
		return false;
	}
	UMaterialInstanceDynamic* Band = Ring->CreateDynamicMaterialInstance(0, MarkerMaterial);
	UMaterialInstanceDynamic* Fill = Patch->CreateDynamicMaterialInstance(0, MarkerMaterial);
	if (!Band || !Fill)
	{
		return false;
	}

	// THE MIDDLE RING AND THE FILL ONLY, painted as `ApplyColours` paints a circle's: the ring opaque and hollowed to
	// its own width, the fill at the warning fill's opacity and sweeping out from the middle over the wind-up.
	Band->SetVectorParameterValue(TelegraphColourParameter, Colour);
	Band->SetScalarParameterValue(TelegraphOpacityParameter, 1.0f);
	DrawAsRing(Band, RadiusCm + RimBrightCm + RimLightCm, RimBrightCm);

	const float OpacityOverride = CVarTelegraphFillOpacity.GetValueOnAnyThread();
	Fill->SetVectorParameterValue(TelegraphColourParameter, Colour);
	Fill->SetScalarParameterValue(TelegraphOpacityParameter, OpacityOverride < 0.0f
		? DesignedFillOpacity
		: FMath::Clamp(OpacityOverride, 0.0f, 1.0f));
	ApplySweep(Fill);
	return true;
}

void ACataclysmTelegraphMarker::BuildReachBand(UProceduralMeshComponent* Component, float FromCm, float ToCm,
											   bool bWholeFan) const
{
	const int32 Rays = ReachByRayCm.Num();
	if (!Component || Rays < 3)
	{
		return;
	}
	TArray<FVector> Vertices;
	TArray<int32> Indices;
	auto Along = [&](int32 Ray, float DistanceCm)
	{
		const float Angle = 2.0f * PI * Ray / Rays;
		return FVector(DistanceCm * FMath::Cos(Angle), DistanceCm * FMath::Sin(Angle), 0.0f);
	};
	// A STRIP FROM `Near` TO `Far` ALONG EACH RAY, two triangles between each ray and the next, wound to face up as the
	// fan's are: the outline bands, and the fill round an unmarked middle.
	auto AddStrip = [&](TFunctionRef<float(int32)> Near, TFunctionRef<float(int32)> Far)
	{
		const int32 First = Vertices.Num();
		for (int32 Ray = 0; Ray < Rays; ++Ray)
		{
			Vertices.Add(Along(Ray, Near(Ray)));
			Vertices.Add(Along(Ray, Far(Ray)));
		}
		for (int32 Ray = 0; Ray < Rays; ++Ray)
		{
			const int32 Next = (Ray + 1) % Rays;
			Indices.Append({First + 2 * Ray, First + 2 * Next + 1, First + 2 * Ray + 1, First + 2 * Ray, First + 2 * Next,
							First + 2 * Next + 1});
		}
	};
	const float MiddleCm = ReachInnerRadiusCm;
	if (MiddleCm > 0.0f)
	{
		// WITH AN UNMARKED MIDDLE (slice L4): the fill runs from it to each ray's reach, and each outline band is drawn
		// along both edges, inside the middle's edge as outside the reach.
		if (bWholeFan)
		{
			AddStrip([MiddleCm](int32) { return MiddleCm; },
					 [this, MiddleCm](int32 Ray) { return FMath::Max(ReachByRayCm[Ray], MiddleCm); });
		}
		else
		{
			AddStrip([this, FromCm](int32 Ray) { return ReachByRayCm[Ray] + FromCm; },
					 [this, ToCm](int32 Ray) { return ReachByRayCm[Ray] + ToCm; });
			AddStrip([MiddleCm, ToCm](int32) { return FMath::Max(0.0f, MiddleCm - ToCm); },
					 [MiddleCm, FromCm](int32) { return FMath::Max(0.0f, MiddleCm - FromCm); });
		}
	}
	else if (bWholeFan)
	{
		// THE FILL: a fan from the middle, one triangle between each ray and the next, wound to face up as the cone's is.
		Vertices.Add(FVector::ZeroVector);
		for (int32 Ray = 0; Ray < Rays; ++Ray)
		{
			Vertices.Add(Along(Ray, ReachByRayCm[Ray]));
		}
		for (int32 Ray = 0; Ray < Rays; ++Ray)
		{
			Indices.Append({0, 1 + (Ray + 1) % Rays, 1 + Ray});
		}
	}
	else
	{
		// AN OUTLINE BAND: a strip from `FromCm` to `ToCm` past each ray's reach. Where the reach jumps at a shadow's
		// side, the strip runs along that side too.
		AddStrip([this, FromCm](int32 Ray) { return ReachByRayCm[Ray] + FromCm; },
				 [this, ToCm](int32 Ray) { return ReachByRayCm[Ray] + ToCm; });
	}
	const float Scale = FMath::Max(RadiusCm + ToCm, 1.0f);
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	for (const FVector& Vertex : Vertices)
	{
		Normals.Add(FVector::UpVector);
		UVs.Add(FVector2D(Vertex.X / Scale, Vertex.Y / Scale));
	}
	Component->CreateMeshSection(0, Vertices, Indices, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(),
								 /*bCreateCollision=*/false);
}

void ACataclysmTelegraphMarker::BuildConeFill() const
{
	const TArray<FVector2D> Corners = EdgeGrownBy(0.0f);
	if (!ConePatch || Corners.Num() < 3)
	{
		return;
	}
	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<int32> Indices;
	for (const FVector2D& Corner : Corners)
	{
		Vertices.Add(FVector(Corner, 0.0));
		Normals.Add(FVector::UpVector);
	}
	for (int32 Step = 0; Step + 2 < Corners.Num(); ++Step)
	{
		// WOUND TO FACE UP, so the fan is seen from above as the floor is.
		Indices.Append({0, Step + 2, Step + 1});
	}
	ConePatch->CreateMeshSection(0, Vertices, Indices, Normals, TArray<FVector2D>(), TArray<FColor>(),
								 TArray<FProcMeshTangent>(), /*bCreateCollision=*/false);
}

bool ACataclysmTelegraphMarker::PaintTheHazard()
{
	UMaterialInterface* Look = CataclysmHazardLook::Load<UMaterialInterface>(
		CataclysmHazardLook::CVarMaterial, HazardMaterialPath, TEXT("as the flat marker instead"));
	UMeshComponent* const Ground = FillMesh();
	if (!Look || !Ground)
	{
		return false;
	}
	// A PICTURE ON THE FLOOR, on every floor: under Necrotic Ground too, whose fog has let the floor be seen since 2026-12-30.
	UMaterialInterface* const Flat = FCataclysmReadyAssets::Get<UMaterialInterface>(HazardFloorMaterialPath);
	UMaterialInstanceDynamic* const Fill = Flat ? UMaterialInstanceDynamic::Create(Flat, this) : Ground->CreateDynamicMaterialInstance(0, Look);
	if (!Fill)
	{
		return false;
	}
	if (Flat && !HazardPicture)
	{
		HazardPicture = NewObject<UDecalComponent>(this);
		HazardPicture->SetupAttachment(GetRootComponent());
		// ITS PICTURE'S ACROSS IS THE DECAL'S Z, which lies along the marker's own forward, and its down is the decal's Y.
		HazardPicture->SetRelativeRotation(FRotator(-90.0, 0.0, 0.0));
		HazardPicture->SortOrder = FCataclysmEnemyVisuals::BurningGround;
	}
	if (Flat)
	{
		HazardPicture->DecalSize = FVector(HazardHalfThicknessCm, RadiusCm, LengthCm * 0.5f + RadiusCm);
		HazardPicture->SetDecalMaterial(Fill);
		if (!HazardPicture->IsRegistered())
		{
			HazardPicture->RegisterComponent();
		}
	}

	// THE NAMES tools/generate_hazard_ground_material.py GIVES. A test holds the two files together.
	Fill->SetVectorParameterValue(TEXT("Colour"), HazardColour);
	Fill->SetScalarParameterValue(TEXT("Saturation"), HazardSaturation);
	Fill->SetScalarParameterValue(TEXT("Intensity"), HazardIntensity);
	Fill->SetScalarParameterValue(TEXT("DimIntensity"), HazardDimIntensity);
	Fill->SetScalarParameterValue(TEXT("Opacity"), HazardOpacity);
	Fill->SetScalarParameterValue(TEXT("Floor"), HazardFloor);
	Fill->SetScalarParameterValue(TEXT("Gain"), HazardGain);
	Fill->SetScalarParameterValue(TEXT("PanSpeed"), HazardPanSpeed);
	Fill->SetScalarParameterValue(TEXT("TileCm"), HazardTileCm);
	Fill->SetScalarParameterValue(TEXT("UnevenCm"), HazardUnevenCm);

	// MEASURED IN THE MESH'S OWN SPACE, as the telegraph's sweep is: 50 units from the middle to the edge, before the
	// mesh is scaled. A circle is broken off at its rim; a lane across its width only, so its two long sides are the edge.
	// A WEDGE IS NOT, which nought on both axes says. The last tenth of the Void Nexus's, 1.8 m before the wall,
	// burns as the rest does, and faded it looked like the dark floor beside it (pictures of 2026-12-21).
	const float Across = IsCone() ? 0.0f : 1.0f / (ACataclysmCharacterBase::BasicShapeSize * 0.5f);
	Fill->SetVectorParameterValue(TEXT("EdgeScale"), FLinearColor(FVector(IsLane() ? 0.0f : Across, Across, 0.0f)));
	if (Flat && IsLane())
	{
		// ON THE FLOOR A LANE HAS ROUND ENDS, as what hurts there does (`UCataclysmTargeting::IsInLine`): past its straight part it is measured from that part's end.
		const float HalfLong = LengthCm * 0.5f + RadiusCm;
		Fill->SetVectorParameterValue(TEXT("EdgeScale"), FLinearColor(FVector(Across * HalfLong / RadiusCm, Across, 0.0f)));
		Fill->SetScalarParameterValue(TEXT("Straight"), ACataclysmCharacterBase::BasicShapeSize * 0.25f * LengthCm / HalfLong);
	}
	// AND HOW FAR A WEDGE OPENS to either side, in radians. Nought for every other shape: the picture is a square, and only a wedge is cut out of it by an angle.
	Fill->SetScalarParameterValue(TEXT("HalfWedge"), IsCone() ? FMath::DegreesToRadians(AngleDegrees * 0.5f) : 0.0f);
	Ground->SetVisibility(!Flat, /*bPropagateToChildren=*/false);
	DrawAtPriority(FCataclysmEnemyVisuals::BurningGround);
	return true;
}

void ACataclysmTelegraphMarker::LeaveItToTheFire()
{
	TInlineComponentArray<UPrimitiveComponent*> Drawn(this);
	for (UPrimitiveComponent* One : Drawn)
	{
		One->SetVisibility(false, /*bPropagateToChildren=*/false);
	}
	if (HazardPicture)
	{
		HazardPicture->SetVisibility(false);
	}
}

void ACataclysmTelegraphMarker::FillAtShare(float Share)
{
	FilledAtShare = FMath::Clamp(Share, 0.0f, 1.0f);
	UMeshComponent* const Fill = FillMesh();
	if (UMaterialInstanceDynamic* const Paint = Fill ? Cast<UMaterialInstanceDynamic>(Fill->GetMaterial(0)) : nullptr)
	{
		Paint->SetScalarParameterValue(TelegraphOpacityParameter, DesignedFillOpacity * FilledAtShare);
	}
}

void ACataclysmTelegraphMarker::DrawAtPriority(int32 SortPriority)
{
	TInlineComponentArray<UMeshComponent*> Meshes(this);
	for (UMeshComponent* Mesh : Meshes)
	{
		Mesh->SetTranslucentSortPriority(SortPriority);
	}
}

void ACataclysmTelegraphMarker::Dismiss()
{
	if (!IsActorBeingDestroyed())
	{
		Destroy();
	}
}
