// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmGroundEffect.h"
#include "Cataclysm.h"
#include "Character/CataclysmCharacterBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

const TCHAR* const ACataclysmTelegraphMarker::DesignedOutlineHex = TEXT("0A0F12");
const TCHAR* const ACataclysmTelegraphMarker::DesignedRingHex = TEXT("FF3020");
const TCHAR* const ACataclysmTelegraphMarker::DesignedInnerHex = TEXT("FFD9CF");
const TCHAR* const ACataclysmTelegraphMarker::DesignedFillHex = TEXT("FF3020");
const TCHAR* const ACataclysmTelegraphMarker::HazardMaterialPath = TEXT("/Game/Effects/M_HazardGround.M_HazardGround");
const TCHAR* const ACataclysmTelegraphMarker::HazardSmokePath =
	TEXT("/Game/SmokePack/Niagara/EnvironmentSmokes/NS_EnvironmentSmokes_01.NS_EnvironmentSmokes_01");

int32 ACataclysmTelegraphMarker::HazardSmokeAsked = 0;
int32 ACataclysmTelegraphMarker::LastHazardSmokeCount = 0;
float ACataclysmTelegraphMarker::LastHazardSmokeRadiusCm = 0.0f;
FLinearColor ACataclysmTelegraphMarker::LastHazardSmokeColour = FLinearColor::Black;

/** The ground hazard's look: its two assets, loaded by path, and the smoke's parameters. A named namespace rather than
 *  an anonymous one, because a unity build joins this file to others. */
namespace CataclysmHazardLook
{
	TAutoConsoleVariable<FString> CVarMaterial(
		TEXT("Cataclysm.HazardGround.Material"),
		TEXT(""),
		TEXT("Object path of the material ground that can hurt the player is drawn with. Empty uses "
			 "/Game/Effects/M_HazardGround. A path that does not load draws the flat marker instead."),
		ECVF_Default);

	TAutoConsoleVariable<FString> CVarSmoke(
		TEXT("Cataclysm.HazardGround.Smoke"),
		TEXT(""),
		TEXT("Object path of the Niagara system that rises from ground that can hurt the player. Empty uses "
			 "NS_EnvironmentSmokes_01 from the SmokePack. A path that does not load raises no smoke."),
		ECVF_Default);

	/** The paths already found missing, so each is tried and reported once per session rather than once per zone. */
	TSet<FString>& Missing()
	{
		static TSet<FString> Paths;
		return Paths;
	}

	/**
	 * An asset by path, or null with ONE log line naming it. Not a ConstructorHelpers finder, because the smoke
	 * belongs to a gitignored pack that a worktree does not have, and a finder that fails logs an error every run.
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

	/** A user parameter's default in the system as authored, found by its name without the `User.` prefix. */
	const FNiagaraVariable* FindUserParameter(const TArray<FNiagaraVariable>& Parameters, const TCHAR* Bare)
	{
		for (const FNiagaraVariable& Variable : Parameters)
		{
			FString Name = Variable.GetName().ToString();
			Name.RemoveFromStart(TEXT("User."));
			if (Name == Bare)
			{
				return &Variable;
			}
		}
		return nullptr;
	}

	/** The system's own default for a float user parameter, if it has one by that name and type. */
	TOptional<float> DefaultFloat(const UNiagaraSystem& System, const TCHAR* Bare)
	{
		TArray<FNiagaraVariable> Parameters;
		System.GetExposedParameters().GetUserParameters(Parameters);
		const FNiagaraVariable* Found = FindUserParameter(Parameters, Bare);
		if (!Found || Found->GetType() != FNiagaraTypeDefinition::GetFloatDef())
		{
			return {};
		}
		return System.GetExposedParameters().GetParameterValueOrDefault<float>(*Found, 0.0f);
	}

	/**
	 * Sets a user parameter to the system's own default times `Factor`, for a float, a two- or a three-component
	 * parameter, and says what it did in `Said`. A parameter the system does not have, or has as another type, is left
	 * alone and said so: Niagara ignores a parameter it does not expose in silence.
	 */
	void Scale(UNiagaraComponent& Smoke, const UNiagaraSystem& System, const TCHAR* Bare, float Factor, FString& Said)
	{
		TArray<FNiagaraVariable> Parameters;
		System.GetExposedParameters().GetUserParameters(Parameters);
		const FNiagaraVariable* Found = FindUserParameter(Parameters, Bare);
		const FNiagaraUserRedirectionParameterStore& Store = System.GetExposedParameters();
		if (Found && Found->GetType() == FNiagaraTypeDefinition::GetFloatDef())
		{
			const float Default = Store.GetParameterValueOrDefault<float>(*Found, 0.0f);
			Smoke.SetVariableFloat(FName(Bare), Default * Factor);
			Said += FString::Printf(TEXT(" %s %.3g->%.3g;"), Bare, Default, Default * Factor);
		}
		else if (Found && Found->GetType() == FNiagaraTypeDefinition::GetVec2Def())
		{
			const FVector2f Default = Store.GetParameterValueOrDefault<FVector2f>(*Found, FVector2f::ZeroVector);
			Smoke.SetVariableVec2(FName(Bare), FVector2D(Default * Factor));
			Said += FString::Printf(TEXT(" %s (%.3g, %.3g) x%.2f;"), Bare, Default.X, Default.Y, Factor);
		}
		else if (Found && Found->GetType() == FNiagaraTypeDefinition::GetVec3Def())
		{
			const FVector3f Default = Store.GetParameterValueOrDefault<FVector3f>(*Found, FVector3f::ZeroVector);
			Smoke.SetVariableVec3(FName(Bare), FVector(Default * Factor));
			Said += FString::Printf(TEXT(" %s (%.3g, %.3g, %.3g) x%.2f;"), Bare, Default.X, Default.Y, Default.Z, Factor);
		}
		else
		{
			Said += FString::Printf(TEXT(" %s NOT FOUND as a float or vector, left as authored;"), Bare);
		}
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

	// A CONE'S FOUR, EMPTY UNTIL `ShowCone` FILLS THEM, so a circle or a lane draws nothing extra. In centimetres, at
	// a scale of one whatever the root's: the fan is built to size rather than scaled from a unit mesh.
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

void ACataclysmTelegraphMarker::BuildLaneBand(UStaticMeshComponent* Component,
											  float LaneLengthCm, float HalfWidthCm,
											  float GrowByCm, int32 StepsDown)
{
	if (!Component)
	{
		return;
	}
	Component->SetStaticMesh(LaneMesh);
	Component->SetWorldScale3D(FVector(
		(LaneLengthCm + GrowByCm * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
		(HalfWidthCm * 2.0f + GrowByCm * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
		MarkerThicknessCm / ACataclysmCharacterBase::BasicShapeSize));
	Component->SetRelativeLocation(
		FVector(0.0f, 0.0f, -MarkerThicknessCm * 0.2f * StepsDown));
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

	// THE THREE BOUNDARY BANDS ARE NOT SWEPT. They mark where the danger is and
	// have to be visible from the first frame. They are hollowed out instead,
	// so each draws as a ring of its own width and the ground inside the
	// marker is left alone. See ApplyRingShapes for why that was not always so.
	// AN AURA'S RING: THE TELEGRAPH'S OUTLINE AND INNER LINE, ITS OWN MIDDLE COLOUR, AND NO FILL. Ruled by the coordinating session on 2026-12-05.
	// The fill is hidden rather than painted see-through, so the ground inside an aura that is on for a whole fight is
	// not tinted for a whole fight.
	if (bIsAuraRing)
	{
		ApplyRingShapes(Paint(Edge, Outline, 1.0f), RadiusCm + OutlineThicknessCm, RimDarkCm);
		ApplyRingShapes(Paint(Ring, ResolveColour(FString(), *AuraColourHex), 1.0f), RadiusCm + RimBrightCm + RimLightCm,
						RimBrightCm);
		ApplyRingShapes(Paint(Inner, InnerLine, 1.0f), RadiusCm + RimLightCm, RimLightCm);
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
		// THE LOOK RULED LATER THE SAME DAY, 2026-12-12: `M_HazardGround` on the fill, which brings its own bright ring,
		// and the dark outline band moved in to sit against it. See `HazardIntensity` in the header.
		bHazardDrawnWithItsOwnMaterial = PaintTheHazard();
		if (bHazardDrawnWithItsOwnMaterial)
		{
			UMaterialInstanceDynamic* Band = Paint(Edge, Outline, 1.0f);
			if (IsLane())
			{
				// A LANE'S OUTLINE IS ITS TWO LONG SIDES. The cube is measured across its width only, so `Where` is 1
				// along both long sides and the band shows there; the ends are left open, as the material's ring is.
				BuildLaneBand(Edge, LengthCm, RadiusCm, RimDarkCm, 3);
				if (Band)
				{
					const float Half = ACataclysmCharacterBase::BasicShapeSize * 0.5f;
					Band->SetVectorParameterValue(TelegraphSweepOriginParameter, FLinearColor(FVector::ZeroVector));
					Band->SetVectorParameterValue(TelegraphSweepScaleParameter,
												  FLinearColor(FVector(0.0f, 1.0f / Half, 0.0f)));
					Band->SetScalarParameterValue(TelegraphSweepStartParameter, -1.0f);
					Band->SetScalarParameterValue(TelegraphSweepDurationParameter, 0.0001f);
					Band->SetScalarParameterValue(TelegraphSweepBandParameter, RimDarkCm / (RadiusCm + RimDarkCm));
				}
			}
			else
			{
				BuildCircleBand(Edge, RadiusCm + RimDarkCm, 3);
				ApplyRingShapes(Band, RadiusCm + RimDarkCm, RimDarkCm);
			}
			for (UStaticMeshComponent* Gone : {Ring.Get(), Inner.Get()})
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
		ApplyRingShapes(Paint(Edge, Outline, 1.0f), RadiusCm + OutlineThicknessCm, RimDarkCm);
		ApplyRingShapes(Paint(Ring, HazardColour, 1.0f), RadiusCm + RimBrightCm + RimLightCm, RimBrightCm);
		ApplyRingShapes(Paint(Inner, InnerLine, 1.0f), RadiusCm + RimLightCm, RimLightCm);
		DrawWhole(Paint(Patch, HazardColour, FillOpacity));
		return;
	}

	// A REACH AREA IS PAINTED ON THE CONE'S FOUR, but its three outline bands are strips along its edge rather than whole
	// layers, so each is drawn whole from the first frame, and only its fill sweeps out from the middle. 2026-12-05.
	if (IsReachArea())
	{
		DrawWhole(Paint(ConeEdge, Outline, 1.0f));
		DrawWhole(Paint(ConeRing, Ring3020, 1.0f));
		DrawWhole(Paint(ConeInner, InnerLine, 1.0f));
		ApplySweep(Paint(ConePatch,
						 ResolveColour(CVarTelegraphRingColour.GetValueOnAnyThread(), DesignedFillHex), FillOpacity));
		return;
	}

	// A CONE IS PAINTED ON ITS OWN FOUR, as a lane's bands are: each a whole layer under the one above, so only its
	// rim shows. The fill sweeps out from the apex (`ApplySweep`).
	if (IsCone())
	{
		Paint(ConeEdge, Outline, 1.0f);
		Paint(ConeRing, Ring3020, 1.0f);
		Paint(ConeInner, InnerLine, 1.0f);
		ApplySweep(Paint(ConePatch,
						 ResolveColour(CVarTelegraphRingColour.GetValueOnAnyThread(), DesignedFillHex), FillOpacity));
		return;
	}

	ApplyRingShapes(Paint(Edge, Outline, 1.0f),
					RadiusCm + OutlineThicknessCm, RimDarkCm);
	ApplyRingShapes(Paint(Ring, Ring3020, 1.0f),
					RadiusCm + RimBrightCm + RimLightCm, RimBrightCm);
	ApplyRingShapes(Paint(Inner, InnerLine, 1.0f),
					RadiusCm + RimLightCm, RimLightCm);

	ApplySweep(Paint(Patch,
					 ResolveColour(CVarTelegraphRingColour.GetValueOnAnyThread(),
								   DesignedFillHex),
					 FillOpacity));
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

void ACataclysmTelegraphMarker::ApplyRingShapes(UMaterialInstanceDynamic* Band,
												float BandRadiusCm,
												float WidthCm) const
{
	// A LANE'S BANDS ARE RECTANGLES and the material measures distance
	// radially, so hollowing one out would cut an oval from a rectangle. Lanes
	// keep the stacked discs they have always had; issue #553 covers it.
	if (IsLane())
	{
		return;
	}
	DrawAsRing(Band, BandRadiusCm, WidthCm);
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
	BuildCircleBand(Edge, InRadiusCm + OutlineThicknessCm, 3);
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
	// the danger has an end.
	BuildLaneBand(Edge, InLengthCm, HalfWidthCm, OutlineThicknessCm, 3);
	BuildLaneBand(Ring, InLengthCm, HalfWidthCm, RimBrightCm + RimLightCm, 2);
	BuildLaneBand(Inner, InLengthCm, HalfWidthCm, RimLightCm, 1);
}

ACataclysmTelegraphMarker* ACataclysmTelegraphMarker::ShowCircle(
	AActor* Caster, const FVector& Centre, float RadiusCm, float Seconds)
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
	Marker->BuildCircleBand(Marker->Edge, RadiusCm + OutlineThicknessCm, 3);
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
	Marker->RaiseTheHazardSmoke();

	UE_LOG(LogCataclysm, Verbose, TEXT("Ground that hurts was marked for %s: %s of %.0f cm, %.0f cm long."),
		   *GetNameSafe(Owner), bLane ? TEXT("a lane") : TEXT("a circle"), RadiusCm, Length);
	return Marker;
}

ACataclysmTelegraphMarker* ACataclysmTelegraphMarker::ShowLine(
	AActor* Caster, const FVector& Start, const FVector& End,
	float HalfWidthCm, float Seconds)
{
	if (HalfWidthCm < SmallestUsefulRadiusCm)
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

	Marker->BuildConeBand(Marker->ConeEdge, OutlineThicknessCm, 3);
	Marker->BuildConeBand(Marker->ConeRing, RimBrightCm + RimLightCm, 2);
	Marker->BuildConeBand(Marker->ConeInner, RimLightCm, 1);
	Marker->BuildConeBand(Marker->ConePatch, 0.0f, 0);

	Marker->ApplyColours();

	UE_LOG(LogCataclysm, Verbose, TEXT("A telegraph cone of %.0f cm and %.0f degrees was drawn for %s for %.2f s."),
		   RadiusCm, AngleDegrees, *GetNameSafe(Caster), Seconds);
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

	// THE CIRCLE'S BAND WIDTHS, as strips outside the edge, the outline lowest; and the fill under them.
	BuildReachBand(ConeEdge, OutlineThicknessCm, 3, /*bWholeFan=*/false);
	BuildReachBand(ConeRing, RimBrightCm + RimLightCm, 2, /*bWholeFan=*/false);
	BuildReachBand(ConeInner, RimLightCm, 1, /*bWholeFan=*/false);
	BuildReachBand(ConePatch, 0.0f, 0, /*bWholeFan=*/true);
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
	if (!IsReachArea() || Seconds <= 0.0f || !ColourHex || !*ColourHex || !MarkerMaterial || !ConePatch)
	{
		return false;
	}
	UMaterialInstanceDynamic* Fill = ConePatch->CreateDynamicMaterialInstance(0, MarkerMaterial);
	if (!Fill)
	{
		return false;
	}
	// THE FILL ONLY, AND WHOLE AT ONCE: the three outline bands keep the warning's colours, so the area's edge reads
	// as the same area, and the ground inside it changes colour all at once rather than sweeping.
	Fill->SetVectorParameterValue(TelegraphColourParameter, ResolveColour(FString(), ColourHex));
	Fill->SetScalarParameterValue(TelegraphOpacityParameter, LandedFillOpacity);
	DrawWhole(Fill);
	LandedColourHex = ColourHex;
	SetLifeSpan(Seconds);
	return true;
}

void ACataclysmTelegraphMarker::BuildReachBand(UProceduralMeshComponent* Component, float GrowByCm, int32 StepsDown,
											   bool bWholeFan) const
{
	const int32 Rays = ReachByRayCm.Num();
	if (!Component || Rays < 3)
	{
		return;
	}
	const float Z = -MarkerThicknessCm * 0.2f * StepsDown;
	TArray<FVector> Vertices;
	TArray<int32> Indices;
	auto Along = [&](int32 Ray, float DistanceCm)
	{
		const float Angle = 2.0f * PI * Ray / Rays;
		return FVector(DistanceCm * FMath::Cos(Angle), DistanceCm * FMath::Sin(Angle), Z);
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
			AddStrip([this](int32 Ray) { return ReachByRayCm[Ray]; },
					 [this, GrowByCm](int32 Ray) { return ReachByRayCm[Ray] + GrowByCm; });
			AddStrip([MiddleCm, GrowByCm](int32) { return FMath::Max(0.0f, MiddleCm - GrowByCm); },
					 [MiddleCm](int32) { return MiddleCm; });
		}
	}
	else if (bWholeFan)
	{
		// THE FILL: a fan from the middle, one triangle between each ray and the next, wound to face up as the cone's is.
		Vertices.Add(FVector(0.0f, 0.0f, Z));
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
		// AN OUTLINE BAND: a strip from each ray's reach to `GrowByCm` past it, two triangles between each ray and the
		// next. Where the reach jumps at a shadow's side, the strip runs along that side too.
		for (int32 Ray = 0; Ray < Rays; ++Ray)
		{
			Vertices.Add(Along(Ray, ReachByRayCm[Ray]));
			Vertices.Add(Along(Ray, ReachByRayCm[Ray] + GrowByCm));
		}
		for (int32 Ray = 0; Ray < Rays; ++Ray)
		{
			const int32 Next = (Ray + 1) % Rays;
			Indices.Append({2 * Ray, 2 * Next + 1, 2 * Ray + 1, 2 * Ray, 2 * Next, 2 * Next + 1});
		}
	}
	const float Scale = FMath::Max(RadiusCm + GrowByCm, 1.0f);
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

void ACataclysmTelegraphMarker::BuildConeBand(UProceduralMeshComponent* Component, float GrowByCm,
											  int32 StepsDown) const
{
	if (!Component || RadiusCm <= 0.0f || AngleDegrees <= 0.0f)
	{
		return;
	}

	const float HalfAngle = FMath::DegreesToRadians(AngleDegrees * 0.5f);
	const int32 Triangles = FMath::Max(1, FMath::CeilToInt(AngleDegrees / ConeDegreesPerTriangle));
	const float Z = -MarkerThicknessCm * 0.2f * StepsDown;

	// THE APEX MOVED BACK so each straight side lies `GrowByCm` outside the fill's; a full circle has no sides to
	// move, and is only grown at its rim.
	const float Sine = FMath::Sin(HalfAngle);
	const float Back = (GrowByCm > 0.0f && AngleDegrees < 360.0f && Sine > KINDA_SMALL_NUMBER) ? GrowByCm / Sine : 0.0f;
	const float Reach = RadiusCm + GrowByCm + Back;

	TArray<FVector> Vertices;
	TArray<int32> Indices;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	Vertices.Add(FVector(-Back, 0.0f, Z));
	for (int32 Step = 0; Step <= Triangles; ++Step)
	{
		const float Angle = -HalfAngle + (2.0f * HalfAngle) * Step / Triangles;
		Vertices.Add(FVector(-Back + Reach * FMath::Cos(Angle), Reach * FMath::Sin(Angle), Z));
	}
	for (int32 Step = 0; Step < Triangles; ++Step)
	{
		// WOUND TO FACE UP, so the fan is seen from above as the floor is.
		Indices.Append({0, Step + 2, Step + 1});
	}
	for (const FVector& Vertex : Vertices)
	{
		Normals.Add(FVector::UpVector);
		UVs.Add(FVector2D(Vertex.X / Reach, Vertex.Y / Reach));
	}
	Component->CreateMeshSection(0, Vertices, Indices, Normals, UVs, TArray<FColor>(),
								 TArray<FProcMeshTangent>(), /*bCreateCollision=*/false);
}

bool ACataclysmTelegraphMarker::PaintTheHazard()
{
	UMaterialInterface* Look = CataclysmHazardLook::Load<UMaterialInterface>(
		CataclysmHazardLook::CVarMaterial, HazardMaterialPath, TEXT("as the flat marker instead"));
	UMaterialInstanceDynamic* Fill = (Look && Patch) ? Patch->CreateDynamicMaterialInstance(0, Look) : nullptr;
	if (!Fill)
	{
		return false;
	}

	// THE NAMES tools/generate_hazard_ground_material.py GIVES. A test holds the two files together.
	Fill->SetVectorParameterValue(TEXT("Colour"), HazardColour);
	Fill->SetScalarParameterValue(TEXT("Intensity"), HazardIntensity);
	Fill->SetScalarParameterValue(TEXT("Opacity"), HazardOpacity);
	Fill->SetScalarParameterValue(TEXT("Floor"), HazardFloor);
	Fill->SetScalarParameterValue(TEXT("Gain"), HazardGain);
	Fill->SetScalarParameterValue(TEXT("PanSpeed"), HazardPanSpeed);
	Fill->SetScalarParameterValue(TEXT("TileCm"), HazardTileCm);
	Fill->SetScalarParameterValue(TEXT("FadeStart"), HazardFadeStart);
	Fill->SetScalarParameterValue(TEXT("RimBoost"), HazardRimBoost);

	// MEASURED IN THE MESH'S OWN SPACE, as the telegraph's sweep is: 50 units from the middle to the edge, before the
	// mesh is scaled. A circle fades toward its rim; a lane across its width only, so its two long sides are the edge.
	const float Half = ACataclysmCharacterBase::BasicShapeSize * 0.5f;
	Fill->SetVectorParameterValue(TEXT("EdgeScale"),
								  FLinearColor(FVector(IsLane() ? 0.0f : 1.0f / Half, 1.0f / Half, 0.0f)));

	// THE RING IS A WIDTH IN CENTIMETRES, the same on every size of patch, handed over as a fraction of the way to the
	// edge, which is what the material measures in. Held below half, so a tiny patch is not all ring.
	Fill->SetScalarParameterValue(TEXT("RimWidth"),
								  FMath::Clamp(HazardRimCm / FMath::Max(RadiusCm, 1.0f), 0.01f, 0.5f));
	Patch->SetVisibility(true, /*bPropagateToChildren=*/false);
	return true;
}

void ACataclysmTelegraphMarker::RaiseTheHazardSmoke()
{
	// COUNTED BEFORE ANYTHING CAN REFUSE. See `HazardSmokeAsked`.
	const int32 Count = IsLane() ? UCataclysmGroundEffect::HowManyAlong(LengthCm, RadiusCm) : 1;
	const FLinearColor Colour(HazardColour.R, HazardColour.G, HazardColour.B, HazardSmokeAlpha);
	++HazardSmokeAsked;
	LastHazardSmokeCount = Count;
	LastHazardSmokeRadiusCm = RadiusCm;
	LastHazardSmokeColour = Colour;

	UNiagaraSystem* System = CataclysmHazardLook::Load<UNiagaraSystem>(
		CataclysmHazardLook::CVarSmoke, HazardSmokePath, TEXT("with no smoke"));
	if (!System || !RootComponent)
	{
		return;
	}

	// MORE PUFFS FOR MORE FLOOR, from the system's own rate at its own radius, held within the bounds in the header.
	const float AuthoredRadius = CataclysmHazardLook::DefaultFloat(*System, TEXT("SpawnRadius")).Get(0.0f);
	const float AreaScale = AuthoredRadius > 1.0f
		? FMath::Clamp(FMath::Square(RadiusCm / AuthoredRadius), HazardSmokeLeastAreaScale, HazardSmokeMostAreaScale)
		: 1.0f;

	const FVector Middle = GetActorLocation();
	const FVector Along = GetActorForwardVector();
	FString Said;
	for (int32 Which = 0; Which < Count; ++Which)
	{
		const float Offset = Count > 1 ? LengthCm * (static_cast<float>(Which) / (Count - 1) - 0.5f) : 0.0f;

		// THIS ACTOR'S OWN COMPONENT, attached to its root so it moves with a zone that travels and goes when the
		// marker does. ITS SCALE IS ITS OWN, because the root is the flattened fill and would flatten the smoke too.
		UNiagaraComponent* Smoke = NewObject<UNiagaraComponent>(this);
		Smoke->SetAsset(System);
		Smoke->SetAutoActivate(false);
		Smoke->SetUsingAbsoluteScale(true);
		Smoke->SetupAttachment(RootComponent);
		Smoke->RegisterComponent();
		Smoke->SetWorldLocation(Middle + Along * Offset);
		Smoke->SetWorldScale3D(FVector::OneVector);

		FString ThisOne;
		Smoke->SetVariableLinearColor(TEXT("Color"), Colour);
		Smoke->SetVariableFloat(TEXT("SpawnRadius"), RadiusCm);
		CataclysmHazardLook::Scale(*Smoke, *System, TEXT("SpawnRate"), HazardSmokeRateScale * AreaScale, ThisOne);
		CataclysmHazardLook::Scale(*Smoke, *System, TEXT("MinLifetime"), HazardSmokeLifetimeScale, ThisOne);
		CataclysmHazardLook::Scale(*Smoke, *System, TEXT("MaxLifetime"), HazardSmokeLifetimeScale, ThisOne);
		CataclysmHazardLook::Scale(*Smoke, *System, TEXT("MinScaleSize"), HazardSmokeSizeScale, ThisOne);
		CataclysmHazardLook::Scale(*Smoke, *System, TEXT("MaxScaleSize"), HazardSmokeSizeScale, ThisOne);
		Smoke->Activate(/*bReset=*/true);
		HazardSmoke.Add(Smoke);
		Said = ThisOne;
	}

	// THE SYSTEM'S OWN DEFAULTS AND WHAT THEY BECAME, ONCE A SESSION, so the first look can be tuned from the log.
	static bool bSaid = false;
	if (!bSaid)
	{
		bSaid = true;
		UE_LOG(LogCataclysm, Log, TEXT("Hazard smoke %s, authored radius %.0f cm, area scale %.2f:%s"),
			   *System->GetPathName(), AuthoredRadius, AreaScale, *Said);
	}
}

int32 ACataclysmTelegraphMarker::HazardSmokeRaised() const
{
	int32 Raised = 0;
	for (const TWeakObjectPtr<UNiagaraComponent>& Smoke : HazardSmoke)
	{
		Raised += Smoke.IsValid() ? 1 : 0;
	}
	return Raised;
}

void ACataclysmTelegraphMarker::Dismiss()
{
	if (!IsActorBeingDestroyed())
	{
		Destroy();
	}
}
