// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmVoidFloorLooks.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmRoundMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

static TAutoConsoleVariable<float> CVarChasmPullCmPerSecond(
	TEXT("Cataclysm.ChasmPullCmPerSecond"),
	-1.0f,
	TEXT("How fast a chasm of Those in the Dark pulls a player 8 metres from it, in cm a second; nearer it pulls faster in ")
	TEXT("the game's own proportion. Below 0: the game's own 350, growing to 600 at the hole. 0: no pull."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarDarkFogShown(
	TEXT("Cataclysm.DarkFog"),
	1,
	TEXT("Whether the fog of the dark floor of Those in the Dark is seen: 1 or 0."),
	ECVF_Default);

const TCHAR* const FCataclysmVoidFloorLooks::ChasmDecal = TEXT("/Game/Effects/Materials/M_FX_VoidChasm.M_FX_VoidChasm");
const TCHAR* const FCataclysmVoidFloorLooks::ChasmPullDecal = TEXT("/Game/Effects/Materials/M_FX_VoidChasmPull.M_FX_VoidChasmPull");
const TCHAR* const FCataclysmVoidFloorLooks::SealDecal = TEXT("/Game/Effects/Materials/M_FX_VoidSeal.M_FX_VoidSeal");
const TCHAR* const FCataclysmVoidFloorLooks::DarkFogMaterial = TEXT("/Game/Effects/Materials/M_FX_VoidDarkFog.M_FX_VoidDarkFog");
const TCHAR* const FCataclysmVoidFloorLooks::BeamMaterial = TEXT("/Game/Effects/Materials/M_FX_CleansingBeam.M_FX_CleansingBeam");
const TCHAR* const FCataclysmVoidFloorLooks::PoolDecal = TEXT("/Game/Effects/Materials/M_FX_CleansingPool.M_FX_CleansingPool");

const FName FCataclysmCleansingLight::Tag(TEXT("CleansingLight"));

namespace CataclysmVoidFloorLooksFile
{
	/** The red warnings' own material, which is asked for early and so is there when anything else is not. */
	const TCHAR* const FlatMaterial = TEXT("/Game/Effects/M_TelegraphMarker.M_TelegraphMarker");

	/** The Void's light, or a violet where its row is missing. */
	FLinearColor VoidLight()
	{
		FLinearColor Light(0.147f, 0.05f, 0.352f);
		FLinearColor Dark;
		UCataclysmElementVisuals::ColoursFor(FName(TEXT("Void")), /*bOfAnEnemy=*/true, Light, Dark);
		return Light;
	}

	void SetUpToOnlyDraw(UPrimitiveComponent& Part)
	{
		Part.SetMobility(EComponentMobility::Movable);
		Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part.SetCollisionProfileName(TEXT("NoCollision"));
		Part.SetGenerateOverlapEvents(false);
		Part.SetCanEverAffectNavigation(false);
		Part.SetCastShadow(false);
	}

	void CreateSection(UProceduralMeshComponent& Part, int32 Section, const FCataclysmRoundMesh& Mesh)
	{
		Part.CreateMeshSection(Section, Mesh.Positions, Mesh.Triangles, Mesh.Normals, Mesh.UVs, TArray<FColor>(),
							   TArray<FProcMeshTangent>(), /*bCreateCollision=*/false);
	}

	/**
	 * The side of a column that is `FootRadius` wide at the floor and `TopRadius` at `Height`, with no top and no foot. U
	 * runs once round it, the last corner at the first's place so that it does not jump at the seam, and V from the floor
	 * up. Its normals lie flat: the material fades it towards its outline by them.
	 */
	void AddAColumn(FCataclysmRoundMesh& Mesh, double FootRadius, double TopRadius, double Height, int32 Sides)
	{
		const int32 First = Mesh.Positions.Num();
		for (int32 Side = 0; Side <= Sides; ++Side)
		{
			const double Turn = 2.0 * UE_DOUBLE_PI * Side / Sides;
			const FVector Out(FMath::Cos(Turn), FMath::Sin(Turn), 0.0);
			const double U = static_cast<double>(Side) / Sides;
			Mesh.Add(Out * FootRadius, Out, FVector2D(U, 0.0));
			Mesh.Add(Out * TopRadius + FVector(0.0, 0.0, Height), Out, FVector2D(U, 1.0));
		}
		for (int32 Side = 0; Side < Sides; ++Side)
		{
			const int32 Foot = First + 2 * Side;
			Mesh.Triangles.Append({Foot, Foot + 1, Foot + 2, Foot + 2, Foot + 1, Foot + 3});
		}
	}
}

// ---------------------------------------------------------------------------
// What they share
// ---------------------------------------------------------------------------

const int32 FCataclysmVoidFloorLooks::LitStoneOrder = FCataclysmEnemyVisuals::BurningGround + 1;
const int32 FCataclysmVoidFloorLooks::OpenedOrder = FCataclysmEnemyVisuals::DrawnBeforeWarnings;

TArray<FString> FCataclysmVoidFloorLooks::Files()
{
	return {ChasmDecal, ChasmPullDecal, SealDecal, DarkFogMaterial, BeamMaterial, PoolDecal};
}

double FCataclysmVoidFloorLooks::LotOf(const FVector& Place)
{
	const double Mixed = FMath::Sin(FMath::RoundToDouble(Place.X) * 12.9898 + FMath::RoundToDouble(Place.Y) * 78.233) * 43758.5453;
	return Mixed - FMath::FloorToDouble(Mixed);
}

UDecalComponent* FCataclysmVoidFloorLooks::Lay(AActor& On, const TCHAR* Path, float RadiusCm, float PastCm, int32 SortOrder,
											   double Turn, const FLinearColor& Light, UMaterialInstanceDynamic*& OutPaint)
{
	OutPaint = nullptr;
	UMaterialInterface* const Picture = FCataclysmReadyAssets::Get<UMaterialInterface>(Path);
	if (!Picture || !(RadiusCm > 0.0f))
	{
		return nullptr;
	}
	const FVector Middle = CataclysmEffectPlacement::OnTheFloor(&On, On.GetActorLocation());
	UDecalComponent* const Decal = NewObject<UDecalComponent>(&On);
	Decal->SetupAttachment(On.GetRootComponent());
	Decal->DecalSize = FVector(HalfThicknessCm, RadiusCm + PastCm, RadiusCm + PastCm);
	Decal->SortOrder = SortOrder;
	OutPaint = UMaterialInstanceDynamic::Create(Picture, &On);
	const FVector Ahead = FRotator(0.0, Turn, 0.0).Vector();
	OutPaint->SetVectorParameterValue(TEXT("Middle"), FLinearColor(Middle));
	OutPaint->SetVectorParameterValue(TEXT("Way"), FLinearColor(Ahead.X, Ahead.Y, 0.0));
	OutPaint->SetVectorParameterValue(TEXT("Half"), FLinearColor(RadiusCm, RadiusCm, RadiusCm, 0.0f));
	OutPaint->SetVectorParameterValue(TEXT("Fire"), Light);
	OutPaint->SetScalarParameterValue(TEXT("BornAt"), On.GetWorld() ? static_cast<float>(On.GetWorld()->GetTimeSeconds()) : 0.0f);
	Decal->SetDecalMaterial(OutPaint);
	Decal->RegisterComponent();
	// IN THE WORLD AND NOT BY ITS OWNER, which may stand over the floor or be turned.
	Decal->SetWorldLocationAndRotation(Middle, FRotator(-90.0, Turn, 0.0));
	return Decal;
}

UProceduralMeshComponent* FCataclysmVoidFloorLooks::LayFlat(AActor& On, float RadiusCm, const FLinearColor& Rim)
{
	using namespace CataclysmVoidFloorLooksFile;
	UMaterialInterface* const Marker = FCataclysmReadyAssets::Get<UMaterialInterface>(FlatMaterial);
	if (!Marker || !(RadiusCm > FlatRimWidthCm))
	{
		return nullptr;
	}
	UProceduralMeshComponent* const Flat = NewObject<UProceduralMeshComponent>(&On);
	Flat->SetupAttachment(On.GetRootComponent());
	SetUpToOnlyDraw(*Flat);
	// UNDER AN ATTACK'S MARKER, which is drawn at 0.
	Flat->SetTranslucentSortPriority(-2);
	Flat->RegisterComponent();
	constexpr int32 Sides = 48;
	constexpr double HeightCm = 1.0;
	FCataclysmRoundMesh Stone;
	CataclysmRoundMesh::AddFlatArc(Stone, 0.0, RadiusCm - FlatRimWidthCm, 0.0, 360.0, HeightCm, Sides);
	FCataclysmRoundMesh Edge;
	CataclysmRoundMesh::AddFlatArc(Edge, RadiusCm - FlatRimWidthCm, RadiusCm, 0.0, 360.0, HeightCm, Sides);
	CreateSection(*Flat, 0, Stone);
	CreateSection(*Flat, 1, Edge);
	for (int32 Section = 0; Section < 2; ++Section)
	{
		UMaterialInstanceDynamic* const Made = UMaterialInstanceDynamic::Create(Marker, &On);
		// DRAWN WHOLE, or the material's band test draws it transparent once the world clock runs.
		ACataclysmTelegraphMarker::DrawWhole(Made);
		Made->SetScalarParameterValue(TEXT("Opacity"), 0.9f);
		Made->SetVectorParameterValue(TEXT("Colour"), Section == 0 ? FLinearColor::Black : Rim);
		Flat->SetMaterial(Section, Made);
	}
	return Flat;
}

void FCataclysmVoidFloorLooks::ColourFlat(const UProceduralMeshComponent* Flat, const FLinearColor& Rim)
{
	if (UMaterialInstanceDynamic* const Made = Flat ? Cast<UMaterialInstanceDynamic>(Flat->GetMaterial(1)) : nullptr)
	{
		Made->SetVectorParameterValue(TEXT("Colour"), Rim);
	}
}

// ---------------------------------------------------------------------------
// A chasm
// ---------------------------------------------------------------------------

ACataclysmChasm::ACataclysmChasm()
{
	PrimaryActorTick.bCanEverTick = false;
	Middle = CreateDefaultSubobject<USceneComponent>(TEXT("Middle"));
	RootComponent = Middle;
	Middle->SetMobility(EComponentMobility::Movable);
}

float ACataclysmChasm::PullCmPerSecondAt(float CmFromTheMiddle)
{
	using Effects = UCataclysmDungeonModifierEffects;
	const float Tried = CVarChasmPullCmPerSecond.GetValueOnGameThread();
	const float Share = Tried >= 0.0f ? Tried / Effects::ThoseInTheDarkPullCmPerSecond : 1.0f;
	return Share * Effects::ThoseInTheDarkPullCmPerSecondAt(CmFromTheMiddle);
}

ACataclysmChasm* ACataclysmChasm::Open(UWorld* World, const FVector& Where)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters How;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	How.ObjectFlags |= RF_Transient;
	ACataclysmChasm* const Made = World->SpawnActor<ACataclysmChasm>(Where, FRotator::ZeroRotator, How);
	if (Made)
	{
		Made->Dress();
	}
	return Made;
}

bool ACataclysmChasm::Dress()
{
	using namespace CataclysmVoidFloorLooksFile;
	using Effects = UCataclysmDungeonModifierEffects;
	using FLooks = FCataclysmVoidFloorLooks;
	const FLinearColor Light = VoidLight();
	// EACH LIES ITS OWN WAY, the same every time its floor is built.
	const double Turn = 360.0 * FLooks::LotOf(GetActorLocation());
	UMaterialInstanceDynamic* Paint = nullptr;
	if (!Hole)
	{
		// WHAT OPENS: over ground that hurts and a light's stone, under every effect and warning.
		Hole = FLooks::Lay(*this, FLooks::ChasmDecal, Effects::ThoseInTheDarkMarkRadiusCm, LipCm, FLooks::OpenedOrder, Turn, Light,
						   Paint);
	}
	if (!Field)
	{
		// UNDER ITS OWN HOLE.
		Field = FLooks::Lay(*this, FLooks::ChasmPullDecal, Effects::ThoseInTheDarkPullWithinCm, PastThePullCm,
							FCataclysmEnemyVisuals::BurningGround, Turn, Light, Paint);
		if (Paint)
		{
			Paint->SetScalarParameterValue(TEXT("HoleCm"), Effects::ThoseInTheDarkMarkRadiusCm);
		}
	}
	// NEVER UNMARKED: flat until the hole's own picture is there, and not a moment longer.
	if (!Hole && !Flat)
	{
		Flat = FLooks::LayFlat(*this, Effects::ThoseInTheDarkMarkRadiusCm, Light);
	}
	else if (Hole && Flat)
	{
		Flat->DestroyComponent();
		Flat = nullptr;
	}
	return IsDressed();
}

// ---------------------------------------------------------------------------
// The fog of the dark floor
// ---------------------------------------------------------------------------

ACataclysmDarkFog::ACataclysmDarkFog()
{
	PrimaryActorTick.bCanEverTick = true;
	Middle = CreateDefaultSubobject<USceneComponent>(TEXT("Middle"));
	RootComponent = Middle;
	Middle->SetMobility(EComponentMobility::Movable);
	Sheets = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Sheets"));
	Sheets->SetupAttachment(Middle);
	CataclysmVoidFloorLooksFile::SetUpToOnlyDraw(*Sheets);
	// BEFORE EVERY EFFECT AND EVERY WARNING, as the smoke of the lava islands is: they are drawn over it.
	Sheets->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings - 3);
}

void ACataclysmDarkFog::Keep(TWeakObjectPtr<ACataclysmDarkFog>& Fog, ACataclysmPlayerCharacter* Player, float SightCm)
{
	UWorld* const World = IsValid(Player) ? Player->GetWorld() : nullptr;
	if (!World || !(SightCm > 0.0f))
	{
		return;
	}
	if (!Fog.IsValid())
	{
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		How.ObjectFlags |= RF_Transient;
		const FVector At = CataclysmEffectPlacement::OnTheFloor(Player, Player->GetActorLocation());
		Fog = World->SpawnActor<ACataclysmDarkFog>(At, FRotator::ZeroRotator, How);
		if (ACataclysmDarkFog* const Made = Fog.Get())
		{
			Made->RaisedAt = At;
			Made->Round = Player;
			// LOWEST FIRST, so that from above each is drawn over the one under it. V SAYS WHICH SHEET IT IS.
			FCataclysmRoundMesh Mesh;
			for (int32 Sheet = 0; Sheet < SheetCount; ++Sheet)
			{
				const double High = LowestSheetCm + BetweenSheetsCm * Sheet;
				const double V = static_cast<double>(Sheet) / (SheetCount - 1);
				const int32 First = Mesh.Positions.Num();
				for (const FVector2D& Corner : {FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0), FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0)})
				{
					Mesh.Add(FVector(Corner.X * HalfSideCm, Corner.Y * HalfSideCm, High), FVector::UpVector, FVector2D(0.5 + 0.5 * Corner.X, V));
				}
				Mesh.Triangles.Append({First, First + 2, First + 1, First, First + 3, First + 2});
			}
			CataclysmVoidFloorLooksFile::CreateSection(*Made->Sheets, 0, Mesh);
		}
	}
	if (ACataclysmDarkFog* const Lies = Fog.Get())
	{
		Lies->SightCm = SightCm;
		Lies->Round = Player;
		Lies->Tick(0.0f);
	}
}

bool ACataclysmDarkFog::Dress()
{
	if (!Paint)
	{
		if (UMaterialInterface* const Picture = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmVoidFloorLooks::DarkFogMaterial))
		{
			Paint = UMaterialInstanceDynamic::Create(Picture, this);
			Paint->SetVectorParameterValue(TEXT("Middle"), FLinearColor(RaisedAt));
			Paint->SetScalarParameterValue(TEXT("Clear"), ClearShare);
			Sheets->SetMaterial(0, Paint);
		}
	}
	return Paint != nullptr;
}

void ACataclysmDarkFog::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ACataclysmDungeonGameMode* const Mode = ACataclysmDungeonGameMode::InWorld(GetWorld());
	const ACataclysmPlayerCharacter* const Player = Round.Get();
	if (!Mode || !Mode->ThePlayerIsOnTheDarkFloor() || !Player)
	{
		// THE DARK FLOOR IS LEFT, by its stairs, by a death or with the dungeon: nobody has to tell the fog.
		Destroy();
		return;
	}
	// THE SHEETS GO WITH THE PLAYER AND WHAT IS ON THEM DOES NOT: the material draws by places in the world.
	const FVector At = CataclysmEffectPlacement::OnTheFloor(Player, Player->GetActorLocation());
	SetActorLocation(At);
	Sheets->SetVisibility(Dress() && CVarDarkFogShown.GetValueOnGameThread() != 0);
	if (Paint)
	{
		const FVector Here = At - RaisedAt;
		Paint->SetVectorParameterValue(TEXT("Here"), FLinearColor(Here));
		Paint->SetScalarParameterValue(TEXT("Sight"), SightCm);
	}
}

// ---------------------------------------------------------------------------
// The light that takes voidlings off
// ---------------------------------------------------------------------------

bool FCataclysmCleansingLight::StandsOn(const AActor& Ground)
{
	return !Ground.GetComponentsByTag(UActorComponent::StaticClass(), Tag).IsEmpty();
}

bool FCataclysmCleansingLight::Raise(AActor& Ground, float RadiusCm)
{
	using namespace CataclysmVoidFloorLooksFile;
	using FLooks = FCataclysmVoidFloorLooks;
	UMaterialInterface* const Beam = FCataclysmReadyAssets::Get<UMaterialInterface>(FLooks::BeamMaterial);
	// BOTH OR NEITHER: a beam with no pool does not say where the light ends.
	if (StandsOn(Ground) || !(RadiusCm > ShaftTopRadiusCm) || !Beam || !FCataclysmReadyAssets::Get<UMaterialInterface>(FLooks::PoolDecal))
	{
		return false;
	}
	FLinearColor Light(1.0f, 0.86f, 0.55f);
	FLinearColor Dark;
	UCataclysmElementVisuals::ColoursFor(FName(TEXT("Celestial")), Light, Dark);

	UMaterialInstanceDynamic* PoolPaint = nullptr;
	// UNDER WHATEVER OPENS IN THE FLOOR: a seal that is shut is also a light, and its closed eye is seen over this stone.
	UDecalComponent* const Pool = FLooks::Lay(Ground, FLooks::PoolDecal, RadiusCm, PoolPastCm, FLooks::LitStoneOrder,
											  360.0 * FLooks::LotOf(Ground.GetActorLocation()), Light, PoolPaint);
	if (!Pool)
	{
		return false;
	}
	Pool->ComponentTags.Add(Tag);

	UProceduralMeshComponent* const Column = NewObject<UProceduralMeshComponent>(&Ground);
	Column->SetupAttachment(Ground.GetRootComponent());
	SetUpToOnlyDraw(*Column);
	// WITH EVERY EFFECT: over the fog and the floor, under the red warnings.
	Column->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings);
	Column->ComponentTags.Add(Tag);
	Column->RegisterComponent();
	Column->SetWorldLocationAndRotation(Pool->GetComponentLocation(), FRotator::ZeroRotator);
	constexpr int32 Sides = 32;
	// THE SHAFT FIRST AND THE CORE IN IT.
	FCataclysmRoundMesh Shaft;
	AddAColumn(Shaft, RadiusCm * ShaftFootShare, ShaftTopRadiusCm, ShaftHeightCm, Sides);
	FCataclysmRoundMesh Core;
	AddAColumn(Core, CoreRadiusCm, CoreRadiusCm * 0.6, CoreHeightCm, Sides);
	CreateSection(*Column, 0, Shaft);
	CreateSection(*Column, 1, Core);
	for (int32 Section = 0; Section < 2; ++Section)
	{
		UMaterialInstanceDynamic* const Paint = UMaterialInstanceDynamic::Create(Beam, &Ground);
		Paint->SetVectorParameterValue(TEXT("Fire"), Light);
		Paint->SetScalarParameterValue(TEXT("Core"), Section == 1 ? 1.0f : 0.0f);
		Column->SetMaterial(Section, Paint);
	}
	return true;
}
