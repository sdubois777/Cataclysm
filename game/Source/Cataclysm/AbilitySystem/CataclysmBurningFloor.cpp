// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBurningFloor.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace CataclysmBurningFloorFile
{
	/** From one flame to the next. Each is 34 to 58 cm wide, so they overlap. */
	constexpr float ApartCm = 26.0f;
	/** The soot fades unevenly up to so far past the ground's edge, which so is no straight line. */
	constexpr float SootPastTheEdgeCm = 20.0f;
	/** Thin, so that it lies on the floor and not on legs. */
	constexpr float HalfThicknessCm = 10.0f;

	/** The same answer from 0 to 1 for the same place, so that ground lit anew in the same place burns on as it did. */
	float Lot(int32 X, int32 Y, int32 Which)
	{
		return static_cast<float>(HashCombineFast(HashCombineFast(GetTypeHash(X * 73856093), GetTypeHash(Y * 19349663)), GetTypeHash(Which * 83492791)) % 10007u)
			/ 10007.0f;
	}
}

const TCHAR* const ACataclysmBurningFloor::Model = TEXT("/Game/Effects/Meshes/SM_FX_FloorFlame.SM_FX_FloorFlame");
const TCHAR* const ACataclysmBurningFloor::FlameMaterial = TEXT("/Game/Effects/Materials/M_FX_FloorFlame.M_FX_FloorFlame");
const TCHAR* const ACataclysmBurningFloor::SootMaterial = TEXT("/Game/Effects/Materials/M_FX_FloorSoot.M_FX_FloorSoot");

float FCataclysmBurningShape::InsideCm(const FVector& Point) const
{
	const FVector2D From = FVector2D(Point) - FVector2D(Near);
	if (WedgeDegrees > 0.0f)
	{
		const double Out = From.Size();
		const FVector2D Way = FVector2D(Facing).GetSafeNormal();
		const double Turned = FMath::Abs(FMath::Atan2(FVector2D::CrossProduct(Way, From), FVector2D::DotProduct(Way, From)));
		const double ToTheSide = FMath::DegreesToRadians(WedgeDegrees * 0.5) - Turned;
		return static_cast<float>(FMath::Min(RadiusCm - Out, WedgeDegrees >= 360.0f ? RadiusCm - Out : FMath::Sin(FMath::Clamp(ToTheSide, -HALF_PI, HALF_PI)) * Out));
	}
	const FVector2D Along = FVector2D(Far) - FVector2D(Near);
	const double Long = Along.Size();
	if (Long <= 1.0)
	{
		return static_cast<float>(RadiusCm - From.Size());
	}
	// WITH ROUND ENDS, as `UCataclysmTargeting::IsInLine` has them: what hurts goes on past both ends as far as it does to the sides.
	const double Gone = FMath::Clamp(FVector2D::DotProduct(Along, From) / Long, 0.0, Long);
	return static_cast<float>(RadiusCm - (From - Along / Long * Gone).Size());
}

TArray<double> FCataclysmBurningShape::HeightsOf(const UWorld* World) const
{
	const FVector Way = Along();
	const int32 Many = IsLane() ? 2 + FMath::FloorToInt(Way.Size() / 200.0) : 1;
	TArray<double> Heights;
	for (int32 Index = 0; Index < Many; ++Index)
	{
		Heights.Add(CataclysmEffectPlacement::OnTheFloor(World, Many > 1 ? Near + Way * (double(Index) / (Many - 1)) : Near).Z);
	}
	return Heights;
}

double FCataclysmBurningShape::HeightAt(TConstArrayView<double> Heights, const FVector& Point) const
{
	const double Step = Heights.Num() > 1 ? ShareAlong(Point) * (Heights.Num() - 1) : 0.0;
	return FMath::Lerp(Heights[FMath::FloorToInt(Step)], Heights[FMath::Min(FMath::CeilToInt(Step), Heights.Num() - 1)], FMath::Frac(Step));
}

double FCataclysmBurningShape::ShareAlong(const FVector& Point) const
{
	const FVector Way = Along();
	return IsLane() ? FMath::Clamp(FVector::DotProduct(Point - Near, Way) / Way.SizeSquared(), 0.0, 1.0) : FVector::Dist2D(Point, Near) / RadiusCm;
}

ACataclysmBurningFloor::ACataclysmBurningFloor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Flames = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Flames"));
	Flames->SetupAttachment(GetRootComponent());
	Flames->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flames->SetCanEverAffectNavigation(false);
	Flames->SetCastShadow(false);
	Flames->SetReceivesDecals(false);
	Flames->SetTranslucentSortPriority(FCataclysmEnemyVisuals::BurningGround);
	Flames->NumCustomDataFloats = 4;
	// ITS MATERIAL MOVES A FLAME ROUND ITS PLACE, further than the model's own box says.
	Flames->SetBoundsScale(2.0f);
}

ACataclysmBurningFloor* ACataclysmBurningFloor::Light(AActor& Whose, const FCataclysmBurningShape& Shape, const FLinearColor& Fire, bool bHostile, bool bWithSoot,
													  float SpreadSeconds, bool bAlreadyBurns)
{
	using namespace CataclysmBurningFloorFile;
	UWorld* const World = Whose.GetWorld();
	UStaticMesh* const Flame = FCataclysmReadyAssets::Get<UStaticMesh>(Model);
	UMaterialInterface* const Burns = FCataclysmReadyAssets::Get<UMaterialInterface>(FlameMaterial);
	UMaterialInterface* const Black = FCataclysmReadyAssets::Get<UMaterialInterface>(SootMaterial);
	if (!World || !Flame || !Burns || !Black || !(Shape.RadiusCm > 0.0f))
	{
		return nullptr;
	}
	const FVector Middle = CataclysmEffectPlacement::OnTheFloor(World, Shape.Middle());
	FActorSpawnParameters How;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	How.ObjectFlags |= RF_Transient;
	ACataclysmBurningFloor* const Made = World->SpawnActor<ACataclysmBurningFloor>(Middle, FRotator::ZeroRotator, How);
	if (!Made)
	{
		return nullptr;
	}

	const TArray<double> Heights = Shape.HeightsOf(World);

	// ONE FLAME IN EACH SQUARE OF THE WORLD'S FLOOR, somewhere in it.
	const FVector Reach = Shape.Reach();
	const double Apart = FMath::Max<double>(ApartCm, FMath::Sqrt(Shape.CoveredCm2() / MostFlames));
	struct FPlace
	{
		FVector At;
		float Own[4];
		double Deep;
	};
	TArray<FPlace> Places;
	const APlayerController* const Player = World->GetFirstPlayerController();
	const FVector Looks = Player && Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraRotation().Vector() : FVector::ForwardVector;
	for (int32 X = FMath::FloorToInt((Middle.X - Reach.X) / Apart); X <= FMath::CeilToInt((Middle.X + Reach.X) / Apart); ++X)
	{
		for (int32 Y = FMath::FloorToInt((Middle.Y - Reach.Y) / Apart); Y <= FMath::CeilToInt((Middle.Y + Reach.Y) / Apart); ++Y)
		{
			FVector At((X + Lot(X, Y, 1)) * Apart, (Y + Lot(X, Y, 2)) * Apart, 0.0);
			// TO THE TRUE EDGE, unevenly: from 5 to 20 cm inside it, so that nobody burns where nothing is seen.
			if (Shape.InsideCm(At) < 5.0f + 15.0f * Lot(X, Y, 3))
			{
				continue;
			}
			At.Z = Shape.HeightAt(Heights, At);
			// THEY STAND IN GROUPS, higher here and lower there, as fire on a floor does.
			const double Group = 0.5 + 0.25 * (FMath::Sin(At.X * 0.031 + 1.7 * FMath::Sin(At.Y * 0.023)) + FMath::Sin(At.Y * 0.037 + 1.3 * FMath::Sin(At.X * 0.019)));
			FPlace& Made1 = Places.AddDefaulted_GetRef();
			Made1.At = At - Middle;
			Made1.Own[0] = Lot(X, Y, 4);
			Made1.Own[1] = static_cast<float>(FMath::Lerp(16.0, 32.0, FMath::Clamp(0.7 * Group + 0.3 * Lot(X, Y, 5), 0.0, 1.0)));
			Made1.Own[2] = static_cast<float>(SpreadSeconds * Shape.ShareAlong(At));
			// ONE IN SIXTEEN IS A WISP OF BLACK SMOKE.
			Made1.Own[3] = Lot(X, Y, 6) < 0.0625f ? 1.0f : 0.0f;
			Made1.Deep = FVector::DotProduct(At, Looks);
		}
	}
	// THE FARTHEST FIRST, because they are drawn in this order and each covers the one behind it.
	Places.Sort([](const FPlace& A, const FPlace& B) { return A.Deep > B.Deep; });
	TArray<FTransform> Stands;
	TArray<float> Told;
	Stands.Reserve(Places.Num());
	Told.Reserve(Places.Num() * 4);
	for (const FPlace& One : Places)
	{
		Stands.Emplace(One.At);
		Told.Append(One.Own, 4);
	}
	Made->Flames->SetStaticMesh(Flame);
	Made->Paints.Add(Made->Flames->CreateDynamicMaterialInstance(0, Burns));
	Made->Flames->AddInstances(Stands, /*bShouldReturnIndices=*/false);
	for (int32 Index = 0; Index < Stands.Num(); ++Index)
	{
		Made->Flames->SetCustomData(Index, MakeArrayView(&Told[Index * 4], 4), /*bMarkRenderStateDirty=*/false);
	}
	Made->Flames->MarkRenderInstancesDirty();

	if (bWithSoot)
	{
		const FVector2D Half = Shape.HalfSize();
		const double Yaw = Shape.IsRound() ? 0.0 : Shape.Way().Rotation().Yaw;
		Made->Soot = NewObject<UDecalComponent>(Made);
		Made->Soot->SetupAttachment(Made->GetRootComponent());
		// ITS PICTURE'S ACROSS IS THE DECAL'S Z, which lies along the ground's length, and its down is the decal's Y.
		Made->Soot->DecalSize = FVector(HalfThicknessCm, Half.Y + SootPastTheEdgeCm, Half.X + SootPastTheEdgeCm);
		Made->Soot->SetRelativeRotation(FRotator(-90.0, Yaw, 0.0));
		Made->Soot->SortOrder = FCataclysmEnemyVisuals::BurningGround;
		UMaterialInstanceDynamic* const Paint = UMaterialInstanceDynamic::Create(Black, Made);
		Paint->SetVectorParameterValue(TEXT("Half"), FLinearColor(Half.X, Half.Y, Half.Y, FMath::DegreesToRadians(FMath::Min(Shape.WedgeDegrees, 360.0f) * 0.5f)));
		Paint->SetScalarParameterValue(TEXT("Spread"), Shape.IsLane() ? SpreadSeconds : 0.0f);
		Made->Soot->SetDecalMaterial(Paint);
		Made->Paints.Add(Paint);
		Made->Soot->RegisterComponent();
	}
	for (UMaterialInstanceDynamic* Paint : Made->Paints)
	{
		Paint->SetVectorParameterValue(TEXT("Fire"), Fire);
	}
	Made->TellAll(TEXT("Hostile"), bHostile ? 1.0f : 0.0f);
	Made->TellAll(TEXT("BornAt"), World->GetTimeSeconds() - (bAlreadyBurns ? 100.0f : 0.0f));
	return Made;
}

void ACataclysmBurningFloor::TellAll(FName Name, float Value)
{
	for (UMaterialInstanceDynamic* Paint : Paints)
	{
		if (Paint)
		{
			Paint->SetScalarParameterValue(Name, Value);
		}
	}
}

void ACataclysmBurningFloor::GoOut()
{
	if (bGoesOut || IsActorBeingDestroyed())
	{
		return;
	}
	bGoesOut = true;
	TellAll(TEXT("ClosesAt"), GetWorld()->GetTimeSeconds());
	SetLifeSpan(GoesOutSeconds);
}
