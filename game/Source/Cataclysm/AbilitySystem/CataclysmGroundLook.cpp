// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmGroundLookRows.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "EngineUtils.h"
#include "TimerManager.h"

namespace CataclysmGroundLookFile
{
	/** How wide a type's settling dust is at scale one. */
	constexpr float SettleRadiusCm = 500.0f;

	/** Every damage type's rows, joined once, each with what its type throws up. */
	TConstArrayView<FCataclysmGroundLookRow> Rows()
	{
		static const TArray<FCataclysmGroundLookRow> All = []
		{
			TArray<FCataclysmGroundLookRow> Joined;
			for (const CataclysmGroundLookRows::FOfAType& Type : {CataclysmGroundLookRows::Demonic()})
			{
				for (FCataclysmGroundLookRow Row : Type.Rows)
				{
					Row.Parts = Type.Parts;
					Joined.Add(Row);
				}
			}
			return Joined;
		}();
		return All;
	}

	const FName BornAt(TEXT("BornAt"));
	const FName HotAt(TEXT("HotAt"));
	const FName ClosesAt(TEXT("ClosesAt"));
	const FName Fire(TEXT("Fire"));

	/** A blow this near to the middle of an open crack, as a share of its radius, falls into that crack. */
	constexpr float SamePlaceShare = 0.35f;

	/** Where the head of the hammer meets the floor, before the user. `NS_Molten_Demonic` starts from the same place. */
	constexpr float StrikesAheadCm = 140.0f;

	/** How long the ridge takes to run from one end to the other. `NS_Ridge_Demonic`'s dust runs with it. */
	constexpr float RidgeRunsSeconds = 0.35f;
	/**
	 * Rocks of the ridge stand this far apart. ABOUT AS HIGH AS THE WALL, which is 400 cm: whoever it throws up comes down on it, and
	 * over lower rocks would stand on nothing (seen 2026-12-23).
	 */
	constexpr float RockEveryCm = 58.0f;
	constexpr float LowestRockCm = 240.0f;
	constexpr float HighestRockCm = 400.0f;
	constexpr float FullHeightAfterCm = 230.0f;
	constexpr float CubeSideCm = 100.0f;
}

ACataclysmGroundLook::ACataclysmGroundLook()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
}

const FCataclysmGroundLookRow* ACataclysmGroundLook::RowFor(FName SkillRow)
{
	for (const FCataclysmGroundLookRow& Row : CataclysmGroundLookFile::Rows())
	{
		if (SkillRow == FName(Row.SkillRow))
		{
			return &Row;
		}
	}
	return nullptr;
}

TArray<FString> ACataclysmGroundLook::FilesOf(FName SkillRow)
{
	using namespace CataclysmGroundLookFile;
	TArray<FString> Files;
	if (const FCataclysmGroundLookRow* Row = RowFor(SkillRow))
	{
		if (Row->Material)
		{
			Files.Add(Row->Material);
		}
		if (Row->GroundSystem)
		{
			Files.Add(Row->GroundSystem);
		}
		for (const TCHAR* Other : Row->Others)
		{
			if (Other)
			{
				Files.Add(Other);
			}
		}
		Files.Add(Row->Parts->Settle);
		if (!Row->Material || Row->Stones > 0)
		{
			Files.Add(Row->Parts->RockPaint);
			for (const TCHAR* Shape : Row->Parts->RockShapes)
			{
				Files.Add(Shape);
			}
		}
	}
	return Files;
}

ACataclysmGroundLook* ACataclysmGroundLook::Make(AActor& User, FName SkillRow, const FVector& OnTheFloor)
{
	UWorld* World = User.GetWorld();
	if (!World)
	{
		return nullptr;
	}
	for (const FString& File : FilesOf(SkillRow))
	{
		if (!FCataclysmReadyAssets::Find(*File))
		{
			return nullptr;
		}
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// NOT OWNED BY THE USER: it outlives the terrain that opened it by the time it takes to close.
	ACataclysmGroundLook* const Made = World->SpawnActor<ACataclysmGroundLook>(StaticClass(), FTransform(OnTheFloor), Parameters);
	if (Made)
	{
		Made->Look = RowFor(SkillRow);
		Made->BrokenBy = &User;
	}
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::Open(AActor& User, FName SkillRow, const FVector& OnTheFloor, float RadiusCm,
												 FName DamageType, TOptional<float> FacingDegrees)
{
	const FCataclysmGroundLookRow* Row = RowFor(SkillRow);
	if (Row && Row->Others[0] && RadiusCm > 0.0f && User.GetWorld())
	{
		// NOT ANOTHER STAR ON THE SAME PLACE.
		for (TActorIterator<ACataclysmGroundLook> It(User.GetWorld()); It; ++It)
		{
			if (It->Look == Row && !It->bClosing && It->Decal && It->BrokenBy == &User
				&& FVector::Dist2D(It->GetActorLocation(), OnTheFloor) < CataclysmGroundLookFile::SamePlaceShare * RadiusCm)
			{
				It->StrikeAgain(OnTheFloor, RadiusCm);
				return *It;
			}
		}
	}
	ACataclysmGroundLook* Made = Row && Row->Material && RadiusCm > 0.0f ? Make(User, SkillRow, OnTheFloor) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	UDecalComponent* Drawn = NewObject<UDecalComponent>(Made);
	Drawn->SetupAttachment(Made->GetRootComponent());
	Drawn->DecalSize = FVector(HalfThicknessCm, RadiusCm * PictureReach, RadiusCm * PictureReach);
	// EACH LIES ANOTHER WAY ROUND, so that two cracks side by side are not the same picture twice.
	const float Turn = FacingDegrees.Get(FMath::FRandRange(0.0f, 360.0f));
	Drawn->SetRelativeRotation(FRotator(-90.0f, Turn, 0.0f));
	const int32 HowMany = 1 + (Row->Others[0] ? 1 : 0) + (Row->Others[1] ? 1 : 0);
	const int32 Which = FMath::RandHelper(HowMany);
	if (UMaterialInstanceDynamic* Paint = Made->Its(Which == 0 ? Row->Material : Row->Others[Which - 1], DamageType))
	{
		Paint->SetScalarParameterValue(TEXT("DepthCm"), Row->DepthCm);
		Paint->SetScalarParameterValue(TEXT("RadiusCm"), RadiusCm);
		Paint->SetScalarParameterValue(TEXT("Turn"), FMath::DegreesToRadians(Turn));
		Drawn->SetDecalMaterial(Paint);
	}
	Drawn->RegisterComponent();
	Made->Decal = Drawn;
	Made->Settles.Add({OnTheFloor, RadiusCm});
	if (Row->Stones > 0)
	{
		Made->ThrowStones(Row->Stones, RadiusCm);
		Made->PaintTheRocks(DamageType);
	}
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::OpenWhereItStruck(AActor& User, FName SkillRow, const FVector& From,
															  const FVector& Toward, FName DamageType)
{
	const FCataclysmGroundLookRow* Row = RowFor(SkillRow);
	const FVector At = From + (Toward - From).GetSafeNormal2D() * CataclysmGroundLookFile::StrikesAheadCm;
	return Row ? OpenUntilShut(User, SkillRow, At, Row->WhereItStruckRadiusCm, Row->WhereItStruckSeconds, DamageType) : nullptr;
}

ACataclysmGroundLook* ACataclysmGroundLook::OpenForAWhile(AActor& User, FName SkillRow, FVector At, float RadiusCm, FName DamageType)
{
	return OpenUntilShut(User, SkillRow, At, RadiusCm, ForAWhileSeconds, DamageType);
}

ACataclysmGroundLook* ACataclysmGroundLook::OpenUntilShut(AActor& User, FName SkillRow, FVector At, float RadiusCm, float Seconds,
														  FName DamageType)
{
	float FloorZ = 0.0f;
	if (RadiusCm <= 0.0f || !CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), At, FloorZ))
	{
		return nullptr;
	}
	At.Z = FloorZ;
	ACataclysmGroundLook* Made = Open(User, SkillRow, At, RadiusCm, DamageType);
	if (Made)
	{
		FTimerHandle Closes;
		Made->GetWorldTimerManager().SetTimer(Closes, Made, &ACataclysmGroundLook::Close, Seconds, /*bLoop=*/false);
	}
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::OpenUnder(AActor& User, FName SkillRow, ACataclysmGroundZone& Ground, const FVector& From,
													  FName DamageType)
{
	const FCataclysmGroundLookRow* Row = RowFor(SkillRow);
	if (!Row || !Row->GroundSystem)
	{
		return nullptr;
	}
	const FVector Near = Ground.GetActorLocation();
	const FVector Along = Ground.FarEnd - Near;
	const float HalfCm = static_cast<float>(Along.Size2D()) * 0.5f;
	FVector At = (Near + Ground.FarEnd) * 0.5;
	float FloorZ = 0.0f;
	if (CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), At, FloorZ))
	{
		At.Z = FloorZ;
	}
	TOptional<float> Facing;
	if (HalfCm > 1.0f)
	{
		// ACROSS THE LINE, on the side away from the one who struck.
		FVector Across(-Along.Y, Along.X, 0.0);
		Across *= FVector::DotProduct(Across, At - From) < 0.0 ? -1.0 : 1.0;
		Facing = static_cast<float>(Across.Rotation().Yaw);
	}
	// ONE AS LARGE AS THE WHOLE LINE, or as many as it takes, each as wide as the line is and touching the next.
	const int32 HowMany = Row->bOneAfterAnother ? 1 + FMath::CeilToInt(2.0f * HalfCm / (1.7f * Ground.RadiusCm)) : 1;
	const float EachCm = Row->bOneAfterAnother ? Ground.RadiusCm * 1.1f : HalfCm + Ground.RadiusCm;
	ACataclysmGroundLook* Made = nullptr;
	for (int32 Index = 0; Index < HowMany; ++Index)
	{
		const FVector Here = HowMany > 1 ? FVector(FMath::Lerp(FVector2D(Near), FVector2D(Ground.FarEnd), double(Index) / (HowMany - 1)), At.Z) : At;
		Made = Open(User, SkillRow, Here, EachCm, DamageType, HowMany > 1 ? TOptional<float>() : Facing);
		if (!Made)
		{
			return nullptr;
		}
		// ASKED TEN TIMES A SECOND: the ground may end by its time, by a new use, or because something moved or lengthened it.
		FTimerHandle Asking;
		Made->GetWorldTimerManager().SetTimer(Asking, FTimerDelegate::CreateWeakLambda(Made, [Made, Its = MakeWeakObjectPtr(&Ground)]()
		{
			if (!Its.IsValid())
			{
				Made->Close();
			}
		}), 0.1f, /*bLoop=*/true);
	}
	Ground.DrawWith(Row->GroundSystem);
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::Raise(AActor& User, FName SkillRow, const FVector& OnTheFloor,
												  TConstArrayView<FTransform> Walls, FName DamageType)
{
	using namespace CataclysmGroundLookFile;
	const FCataclysmGroundLookRow* Row = RowFor(SkillRow);
	ACataclysmGroundLook* Made = Row && !Row->Material && !Walls.IsEmpty() ? Make(User, SkillRow, OnTheFloor) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	float WholeCm = 0.0f;
	for (const FTransform& Wall : Walls)
	{
		WholeCm += static_cast<float>(Wall.GetScale3D().X) * CubeSideCm;
	}
	FRandomStream Lot(FMath::Rand());
	float GoneCm = 0.0f;
	for (const FTransform& Wall : Walls)
	{
		const float LongCm = static_cast<float>(Wall.GetScale3D().X) * CubeSideCm;
		const float HalfThickCm = static_cast<float>(Wall.GetScale3D().Y) * CubeSideCm * 0.5f;
		const FVector Along = Wall.GetRotation().GetForwardVector();
		const FVector Beside = Wall.GetRotation().GetRightVector();
		FVector Near = Wall.GetLocation() - Along * LongCm * 0.5;
		Near.Z = OnTheFloor.Z;
		const int32 Count = FMath::Max(1, FMath::RoundToInt(LongCm / RockEveryCm));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float AtCm = (Index + 0.5f + Lot.FRandRange(-0.25f, 0.25f)) * LongCm / Count;
			// ONE AFTER ANOTHER ALONG THE LINE, as the approved page says.
			const float Late = WholeCm > 0.0f ? RidgeRunsSeconds * (GoneCm + AtCm) / WholeCm : 0.0f;
			// LOWER BESIDE THE USER: rocks of the full height hid the player from the camera (seen 2026-12-23).
			const float HighCm = Lot.FRandRange(LowestRockCm, HighestRockCm)
				* FMath::GetMappedRangeValueClamped(FVector2f(0.0f, FullHeightAfterCm), FVector2f(0.35f, 1.0f),
													static_cast<float>(FVector::Dist2D(Near + Along * AtCm, OnTheFloor)));
			const float Wide = Lot.FRandRange(1.8f, 2.6f);
			// THE TALL ONES STAND ON THE LINE and lean to one side of it and the other.
			const float Leans = (Index % 2 ? 1.0f : -1.0f) * Lot.FRandRange(2.0f, 11.0f);
			const FQuat Tilt = FQuat(Along, FMath::DegreesToRadians(Leans))
				* FQuat(Beside, FMath::DegreesToRadians(Lot.FRandRange(-9.0f, 9.0f)))
				* FQuat(FVector::UpVector, Lot.FRandRange(0.0f, UE_TWO_PI));
			Made->AddRock(FTransform(Tilt, Near + Along * AtCm + Beside * Lot.FRandRange(-12.0f, 12.0f),
									 FVector(Wide, Wide, HighCm / 100.0f)),
						  Late, HighCm, FVector::ZeroVector, Lot);
			// AND LOW ONES AT ITS FOOT, where the floor burst.
			for (int32 Small = 0; Small < 2; ++Small)
			{
				const float Side = (Small ? 1.0f : -1.0f) * HalfThickCm * Lot.FRandRange(0.75f, 1.35f);
				const float LowCm = Lot.FRandRange(45.0f, 130.0f);
				const FQuat Outward = FQuat(Along, FMath::DegreesToRadians((Small ? -1.0f : 1.0f) * Lot.FRandRange(12.0f, 38.0f)))
					* FQuat(FVector::UpVector, Lot.FRandRange(0.0f, UE_TWO_PI));
				Made->AddRock(FTransform(Outward, Near + Along * (AtCm + Lot.FRandRange(-25.0f, 25.0f)) + Beside * Side,
										 FVector(LowCm / 70.0f, LowCm / 70.0f, LowCm / 100.0f)),
							  Late + 0.03f, LowCm, FVector::ZeroVector, Lot);
			}
		}
		GoneCm += LongCm;
		Made->Settles.Add({Near + Along * LongCm * 0.25, LongCm * 0.25f});
		Made->Settles.Add({Near + Along * LongCm * 0.75, LongCm * 0.25f});
	}
	Made->PaintTheRocks(DamageType);
	return Made;
}

void ACataclysmGroundLook::ThrowStones(int32 Count, float RadiusCm)
{
	FRandomStream Lot(FMath::Rand());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Turn = UE_TWO_PI * (Index + Lot.FRandRange(-0.4f, 0.4f)) / Count;
		const FVector Out(FMath::Cos(Turn), FMath::Sin(Turn), 0.0);
		// ALL HAVE LANDED WITHIN 0.7 SECONDS.
		const float UpCmASecond = Lot.FRandRange(190.0f, 320.0f);
		const float FliesSeconds = 2.0f * UpCmASecond / 980.0f;
		// ONE IN NINE IS LARGE and falls near; most are small and fly to the edge and a little past it.
		const bool bLarge = Index % 9 == 0;
		const float LandsCm = RadiusCm * (bLarge ? Lot.FRandRange(0.6f, 0.85f) : Lot.FRandRange(0.7f, 1.25f));
		const float Size = bLarge ? Lot.FRandRange(0.24f, 0.36f) : 0.05f + 0.13f * FMath::Square(Lot.FRand());
		const FQuat Lies = FRotator(Lot.FRandRange(60.0f, 110.0f), Lot.FRandRange(0.0f, 360.0f), 0.0f).Quaternion();
		AddRock(FTransform(Lies, GetActorLocation() + Out * LandsCm, FVector(Size * 1.5, Size * 1.5, Size)),
				Lot.FRandRange(0.0f, 0.06f), 0.0f,
				Out * (LandsCm - RadiusCm * 0.35f) / FliesSeconds + FVector(0.0, 0.0, UpCmASecond), Lot);
	}
}

void ACataclysmGroundLook::AddRock(const FTransform& Where, float LateSeconds, float RisesCm, const FVector& ThrownAt,
								   FRandomStream& Lot)
{
	using namespace CataclysmGroundLookFile;
	const TConstArrayView<const TCHAR*> Shapes = Look->Parts->RockShapes;
	Rocks.SetNum(Shapes.Num());
	const int32 Shape = Lot.RandHelper(Shapes.Num());
	if (!Rocks[Shape])
	{
		UInstancedStaticMeshComponent* Made = NewObject<UInstancedStaticMeshComponent>(this);
		Made->SetupAttachment(GetRootComponent());
		Made->SetStaticMesh(FCataclysmReadyAssets::Get<UStaticMesh>(Shapes[Shape]));
		// ONLY A LOOK: what stops a body or a shot is the terrain's own wall.
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetGenerateOverlapEvents(false);
		Made->SetCanEverAffectNavigation(false);
		Made->SetNumCustomDataFloats(6);
		Rocks[Shape] = Made;
	}
	// FROM THIS ACTOR: a component that is not in the world yet does not know where it stands, and a place in the world given to it
	// comes out twice as far away.
	const int32 Added = Rocks[Shape]->AddInstance(Where.GetRelativeTransform(GetActorTransform()), /*bWorldSpace=*/false);
	const float Told[] = {LateSeconds, RisesCm, Lot.FRand(), static_cast<float>(ThrownAt.X), static_cast<float>(ThrownAt.Y),
						  static_cast<float>(ThrownAt.Z)};
	Rocks[Shape]->SetCustomData(Added, MakeArrayView(Told), /*bMarkRenderStateDirty=*/false);
}

void ACataclysmGroundLook::PaintTheRocks(FName DamageType)
{
	UMaterialInstanceDynamic* Paint = Its(Look->Parts->RockPaint, DamageType);
	for (UInstancedStaticMeshComponent* Shape : Rocks)
	{
		if (Shape)
		{
			Shape->SetMaterial(0, Paint);
			// THE INSTANCES FIRST AND THE COMPONENT INTO THE WORLD AFTER, so that it is built once.
			Shape->RegisterComponent();
		}
	}
}

UMaterialInstanceDynamic* ACataclysmGroundLook::Its(const TCHAR* Path, FName DamageType)
{
	using namespace CataclysmGroundLookFile;
	UMaterialInterface* From = FCataclysmReadyAssets::Get<UMaterialInterface>(Path);
	UMaterialInstanceDynamic* Made = From ? UMaterialInstanceDynamic::Create(From, this) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	Made->SetScalarParameterValue(BornAt, static_cast<float>(GetWorld()->GetTimeSeconds()));
	FLinearColor Primary;
	FLinearColor Secondary;
	if (UCataclysmElementVisuals::ColoursFor(DamageType, Primary, Secondary))
	{
		Made->SetVectorParameterValue(Fire, Primary);
	}
	Paints.Add(Made);
	return Made;
}

int32 ACataclysmGroundLook::RockCount() const
{
	int32 Count = 0;
	for (const UInstancedStaticMeshComponent* Shape : Rocks)
	{
		Count += Shape ? Shape->GetInstanceCount() : 0;
	}
	return Count;
}

void ACataclysmGroundLook::StrikeAgain(const FVector& OnTheFloor, float RadiusCm)
{
	++Holds;
	const float Was = static_cast<float>(Decal->DecalSize.Y) / PictureReach;
	const float Now = FMath::Max(Was, static_cast<float>(FVector::Dist2D(GetActorLocation(), OnTheFloor)) + RadiusCm);
	Decal->DecalSize = FVector(HalfThicknessCm, Now * PictureReach, Now * PictureReach);
	Decal->MarkRenderStateDirty();
	for (FSettles& One : Settles)
	{
		One.RadiusCm = Now;
	}
	for (UMaterialInstanceDynamic* Paint : Paints)
	{
		Paint->SetScalarParameterValue(CataclysmGroundLookFile::HotAt, static_cast<float>(GetWorld()->GetTimeSeconds()));
		Paint->SetScalarParameterValue(TEXT("RadiusCm"), Now);
		// A QUARTER DEEPER, once.
		Paint->SetScalarParameterValue(TEXT("DepthCm"), Look->DepthCm * 1.25f);
	}
}

void ACataclysmGroundLook::Close()
{
	if (bClosing || --Holds > 0)
	{
		return;
	}
	bClosing = true;
	for (UMaterialInstanceDynamic* Paint : Paints)
	{
		if (Paint)
		{
			Paint->SetScalarParameterValue(CataclysmGroundLookFile::ClosesAt, static_cast<float>(GetWorld()->GetTimeSeconds()));
		}
	}
	// LOW DUST AND CRUMBS where it shuts.
	if (UNiagaraSystem* System = FCataclysmReadyAssets::Get<UNiagaraSystem>(Look ? Look->Parts->Settle : TEXT("")))
	{
		for (const FSettles& One : Settles)
		{
			UNiagaraComponent* Dust = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				GetWorld(), System, One.At, FRotator::ZeroRotator, FVector(One.RadiusCm / CataclysmGroundLookFile::SettleRadiusCm),
				/*bAutoDestroy=*/true, /*bAutoActivate=*/false);
			if (Dust)
			{
				Dust->SetVariableFloat(TEXT("Floor"), 0.0f);
				Dust->Activate(/*bReset=*/true);
			}
		}
	}
	SetLifeSpan(ClosingSeconds);
}
