// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmFallingArrow.h"

#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayTagContainer.h"

const TCHAR* FCataclysmFallingArrow::MeshPath =
	TEXT("/Game/Medieval_Weapons/Meshes/VOL2/Ranged/SM_ProjectileArrowMesh.SM_ProjectileArrowMesh");

UStaticMesh* FCataclysmFallingArrow::Mesh()
{
	return FCataclysmReadyAssets::Get<UStaticMesh>(MeshPath);
}

int32 FCataclysmFallingArrow::Rain(AActor* Source, const TArray<FVector>& Points, const FVector& FromWhere,
								   float Seconds, TArray<TWeakObjectPtr<ACataclysmProjectile>>& OutFalling)
{
	if (!Source || Seconds <= 0.0f)
	{
		return 0;
	}
	const int32 Room = FMath::Max(0, MostFallingPerCaster - FallingOwnedBy(Source));
	const int32 Count = FMath::Min(Points.Num(), Room);
	UStaticMesh* Arrow = Mesh();
	int32 Made = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector& Where = Points[Index];
		if (ACataclysmProjectile* Shot = ACataclysmProjectile::FallOnto(
				Source, Where, FromWhere - Where, Seconds, VolleyArrowDrawnRadiusCm, Arrow, FGameplayTagContainer(),
				/*bPointsAlong=*/true, /*bGlows=*/false))
		{
			OutFalling.Emplace(Shot);
			++Made;
		}
	}
	return Made;
}

int32 FCataclysmFallingArrow::FallingOwnedBy(const AActor* Caster)
{
	UWorld* World = Caster ? Caster->GetWorld() : nullptr;
	if (!World)
	{
		return 0;
	}
	int32 Count = 0;
	for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
	{
		if (IsValid(*It) && It->GetOwner() == Caster && It->IsOnlySeen() && !It->bFinished)
		{
			++Count;
		}
	}
	return Count;
}

void FCataclysmFallingArrow::TakeAway(TArray<TWeakObjectPtr<ACataclysmProjectile>>& Falling)
{
	for (const TWeakObjectPtr<ACataclysmProjectile>& Shot : Falling)
	{
		if (Shot.IsValid() && !Shot->IsActorBeingDestroyed())
		{
			Shot->Destroy();
		}
	}
	Falling.Reset();
}

FVector2D FCataclysmFallingArrow::SpreadPoint(int32 Index, int32 Count, FRandomStream& Stream)
{
	// THE GOLDEN ANGLE, 180 (3 - sqrt 5) degrees: no two points share a bearing, so the spread has no rows.
	const double GoldenAngle = UE_DOUBLE_PI * (3.0 - FMath::Sqrt(5.0));
	if (Count <= 0)
	{
		return FVector2D::ZeroVector;
	}
	const double Share = Index + 0.5 + Stream.FRandRange(-SpreadJitterOfAShare, SpreadJitterOfAShare);
	const double Out = FMath::Sqrt(FMath::Clamp(Share / Count, 0.0, 1.0));
	const double Bearing = GoldenAngle * Index + Stream.FRandRange(-SpreadJitterRadians, SpreadJitterRadians);
	return FVector2D(Out * FMath::Cos(Bearing), Out * FMath::Sin(Bearing));
}

TArray<FVector> FCataclysmFallingArrow::SpreadInCircle(const FVector& Centre, float RadiusCm, int32 Count)
{
	FRandomStream Stream(SpreadSeed);
	TArray<FVector> Points;
	Points.Reserve(FMath::Max(0, Count));
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2D Point = SpreadPoint(Index, Count, Stream) * RadiusCm;
		Points.Add(Centre + FVector(Point.X, Point.Y, 0.0));
	}
	return Points;
}
