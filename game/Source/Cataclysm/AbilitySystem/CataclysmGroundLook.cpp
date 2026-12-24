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
			for (const CataclysmGroundLookRows::FOfAType& Type : {CataclysmGroundLookRows::Demonic(), CataclysmGroundLookRows::Death()})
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
	/** Stones of the ridge stand this far apart. */
	constexpr float TallEveryCm = 62.0f;
	/** None of them is made lower than this AT FULL HEIGHT. Beside the user each is drawn at 0.35 of its height, rising to all of it at
	 *  `FullHeightAfterCm`; the wall that blocks is of one height. */
	constexpr float LowestTallCm = 240.0f;
	/** How far a tall stone's own foot lies below nought. */
	constexpr float TallFootCm = 40.0f;
	/** One slab against each side of the ridge's foot for this much of it, and one in four is left out. */
	constexpr float FootSlabEveryCm = 105.0f;
	constexpr float FootCrackEveryCm = 260.0f;
	/** Dust as the ridge sinks, one for this much of it. */
	constexpr float SettlesEveryCm = 500.0f;
	/** A slab or a large stone lies only where the floor is as high as in the middle, to within this. */
	constexpr float SameHeightCm = 6.0f;
	/** A break reaches this far in a second: Crater's edge after 0.12 seconds, Break the World's after 0.3. */
	constexpr float BreaksCmASecond = 4100.0f;
	/** Ground narrower than this throws fewer stones. */
	constexpr float AllStonesFromCm = 200.0f;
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
		const auto AddAll = [&Files](TConstArrayView<const TCHAR*> Shapes)
		{
			for (const TCHAR* Shape : Shapes)
			{
				Files.Add(Shape);
			}
		};
		const bool bRidge = !Row->Material;
		if (bRidge || Row->Stones > 0 || !Row->Slabs.IsEmpty())
		{
			Files.Add(Row->Parts->StonePaint);
		}
		if (bRidge)
		{
			AddAll(Row->Parts->Tall);
		}
		if (bRidge || !Row->Slabs.IsEmpty())
		{
			AddAll(Row->Parts->Slabs);
		}
		if (Row->Stones > 0)
		{
			AddAll(Row->Parts->Flying);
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
		Made->BrokenAt = World->GetTimeSeconds();
		if (float Z = 0.0f; CataclysmEffectPlacement::FloorSurfaceUnder(World, OnTheFloor, Z))
		{
			Made->FloorCm = Z;
		}
	}
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::OpenAt(const AActor& User, const FCataclysmGroundLookRow& Row, const FVector& OnTheFloor,
												   float RadiusCm)
{
	for (TActorIterator<ACataclysmGroundLook> It(User.GetWorld()); It; ++It)
	{
		if (It->Look == &Row && !It->bClosing && It->Decal && It->BrokenBy == &User
			&& FVector::Dist2D(It->GetActorLocation(), OnTheFloor) < CataclysmGroundLookFile::SamePlaceShare * RadiusCm)
		{
			return *It;
		}
	}
	return nullptr;
}

bool ACataclysmGroundLook::HasRoomFor(const AActor& User, FName SkillRow, const FVector& OnTheFloor, float RadiusCm, int32 HowMany)
{
	const FCataclysmGroundLookRow* Row = RowFor(SkillRow);
	// ONLY A CRACK is opened once for each enemy.
	if (!Row || !Row->Others[0] || !User.GetWorld())
	{
		return true;
	}
	const double Now = User.GetWorld()->GetTimeSeconds();
	int32 Opened = 0;
	for (TActorIterator<ACataclysmGroundLook> It(User.GetWorld()); It; ++It)
	{
		Opened += It->Look == Row && It->BrokenBy == &User && It->BrokenAt == Now ? 1 : 0;
	}
	return Opened + HowMany <= MostForOneBlow || (HowMany == 1 && OpenAt(User, *Row, OnTheFloor, RadiusCm));
}

bool ACataclysmGroundLook::IsFloorAt(const FVector& Where) const
{
	float Z = 0.0f;
	return !FloorCm
		|| (CataclysmEffectPlacement::FloorSurfaceUnder(GetWorld(), Where, Z)
			&& FMath::Abs(Z - *FloorCm) <= CataclysmGroundLookFile::SameHeightCm);
}

void ACataclysmGroundLook::MoveBy(const FVector& Delta)
{
	AddActorWorldOffset(Delta);
	for (FSettles& One : Settles)
	{
		One.At += Delta;
	}
}

ACataclysmGroundLook* ACataclysmGroundLook::Open(AActor& User, FName SkillRow, const FVector& OnTheFloor, float RadiusCm,
												 FName DamageType, TOptional<float> FacingDegrees)
{
	const FCataclysmGroundLookRow* Row = RowFor(SkillRow);
	if (Row && Row->Others[0] && RadiusCm > 0.0f && User.GetWorld())
	{
		// NOT ANOTHER STAR ON THE SAME PLACE.
		if (ACataclysmGroundLook* Before = OpenAt(User, *Row, OnTheFloor, RadiusCm))
		{
			Before->StrikeAgain(OnTheFloor, RadiusCm);
			return Before;
		}
	}
	ACataclysmGroundLook* Made = Row && Row->Material && RadiusCm > 0.0f ? Make(User, SkillRow, OnTheFloor) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	// EACH LIES ANOTHER WAY ROUND, so that two cracks side by side are not the same picture twice.
	const float Turn = FacingDegrees.Get(FMath::FRandRange(0.0f, 360.0f));
	Made->Decal = Made->LayAPicture(OnTheFloor, RadiusCm, Row->DepthCm, Turn, DamageType, /*LateSeconds=*/0.0f);
	Made->Settles.Add({OnTheFloor, RadiusCm});
	if (Row->Stones > 0 || !Row->Slabs.IsEmpty())
	{
		FRandomStream Lot(FMath::Rand());
		// THE PICTURE'S OWN SIDES on the floor, turned round with it.
		const FVector Across = FRotator(0.0f, Turn, 0.0f).Vector();
		const FVector Down(-Across.Y, Across.X, 0.0);
		for (const FCataclysmSlabPlace& Place : Row->Slabs)
		{
			const FVector From = (Across * Place.Across + Down * Place.Down) * RadiusCm;
			// NOT IN A WALL, on a step or past the floor's edge.
			if (!Made->IsFloorAt(OnTheFloor + From))
			{
				continue;
			}
			Made->LeanASlab(OnTheFloor + From, FRotator(0.0f, Turn + Place.FacesDegrees, 0.0f).Vector(),
							FMath::Clamp(RadiusCm * 0.22f, 50.0f, 130.0f) * Lot.FRandRange(0.6f, 1.25f), Lot.FRandRange(15.0f, 50.0f),
							static_cast<float>(From.Size2D()) / CataclysmGroundLookFile::BreaksCmASecond, Lot);
		}
		if (Row->Stones > 0)
		{
			Made->ThrowStones(Row->Stones, RadiusCm);
		}
		Made->PaintTheStones(DamageType);
	}
	return Made;
}

UDecalComponent* ACataclysmGroundLook::LayAPicture(const FVector& At, float RadiusCm, float DepthCm, float TurnDegrees, FName DamageType,
												  float LateSeconds)
{
	TArray<const TCHAR*, TInlineAllocator<3>> Pictures;
	for (const TCHAR* One : {Look->Material, Look->Others[0], Look->Others[1]})
	{
		if (One)
		{
			Pictures.Add(One);
		}
	}
	UDecalComponent* Drawn = NewObject<UDecalComponent>(this);
	Drawn->SetupAttachment(GetRootComponent());
	Drawn->DecalSize = FVector(HalfThicknessCm, RadiusCm * PictureReach, RadiusCm * PictureReach);
	Drawn->SetRelativeLocationAndRotation(At - GetActorLocation(), FRotator(-90.0f, TurnDegrees, 0.0f));
	if (UMaterialInstanceDynamic* Paint = Pictures.IsEmpty() ? nullptr : Its(Pictures[FMath::RandHelper(Pictures.Num())], DamageType))
	{
		Paint->SetScalarParameterValue(TEXT("DepthCm"), DepthCm);
		Paint->SetScalarParameterValue(TEXT("RadiusCm"), RadiusCm);
		Paint->SetScalarParameterValue(TEXT("Turn"), FMath::DegreesToRadians(TurnDegrees));
		Paint->SetScalarParameterValue(CataclysmGroundLookFile::BornAt, static_cast<float>(GetWorld()->GetTimeSeconds()) + LateSeconds);
		Drawn->SetDecalMaterial(Paint);
	}
	Drawn->RegisterComponent();
	return Drawn;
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
		Ground.LooksUnderIt.Add(Made);
		// ASKED TEN TIMES A SECOND: the ground may end by its time or by a new use.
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
	float NextCrackCm = FootCrackEveryCm * 0.5f;
	float NextSettlesCm = SettlesEveryCm * 0.5f;
	for (const FTransform& Wall : Walls)
	{
		const float LongCm = static_cast<float>(Wall.GetScale3D().X) * CubeSideCm;
		const float HalfThickCm = static_cast<float>(Wall.GetScale3D().Y) * CubeSideCm * 0.5f;
		const FVector Along = Wall.GetRotation().GetForwardVector();
		const FVector Beside = Wall.GetRotation().GetRightVector();
		FVector Near = Wall.GetLocation() - Along * LongCm * 0.5;
		Near.Z = OnTheFloor.Z;
		// ONE AFTER ANOTHER ALONG THE LINE, as the approved page says.
		const auto LateAt = [&](float AtCm) { return WholeCm > 0.0f ? RidgeRunsSeconds * (GoneCm + AtCm) / WholeCm : 0.0f; };
		const int32 Count = FMath::Max(1, FMath::RoundToInt(LongCm / TallEveryCm));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float AtCm = (Index + 0.5f + Lot.FRandRange(-0.25f, 0.25f)) * LongCm / Count;
			FVector SizeCm;
			UStaticMesh* const Shape = Stone(Row->Parts->Tall[Lot.RandHelper(Row->Parts->Tall.Num())], SizeCm);
			// LOWER BESIDE THE USER: stones of the full height hid the player from the camera (seen 2026-12-23).
			const float ItsCm = static_cast<float>(SizeCm.Z) - TallFootCm;
			const float HighCm = FMath::Max(ItsCm * Lot.FRandRange(0.9f, 1.08f), LowestTallCm)
				* FMath::GetMappedRangeValueClamped(FVector2f(0.0f, FullHeightAfterCm), FVector2f(0.35f, 1.0f),
													static_cast<float>(FVector::Dist2D(Near + Along * AtCm, OnTheFloor)));
			const float Tall = ItsCm > 0.0f ? HighCm / ItsCm : 1.0f;
			const float Wide = FMath::Clamp(Tall, 0.7f, 1.1f) * Lot.FRandRange(0.9f, 1.15f);
			// THEY STAND ON THE LINE, broad along it, and lean to one side of it and the other.
			const float Leans = (Index % 2 ? 1.0f : -1.0f) * Lot.FRandRange(2.0f, 11.0f);
			const FQuat Turned = FQuat(Along, FMath::DegreesToRadians(Leans)) * FQuat(Beside, FMath::DegreesToRadians(Lot.FRandRange(-9.0f, 9.0f)))
				* FRotator(0.0f, Along.Rotation().Yaw + (Lot.FRand() < 0.5f ? 180.0f : 0.0f) + Lot.FRandRange(-28.0f, 28.0f), 0.0f).Quaternion();
			Made->AddStone(Shape, FTransform(Turned, Near + Along * AtCm + Beside * Lot.FRandRange(-12.0f, 12.0f), FVector(Wide, Wide, Tall)),
						   LateAt(AtCm), HighCm, FVector::ZeroVector, Lot);
		}
		// THE FLOOR BURST AT ITS FOOT: plates lifted against it on both sides, and cracks that run out from under it.
		for (float AtCm = FootSlabEveryCm * 0.5f; AtCm < LongCm; AtCm += FootSlabEveryCm)
		{
			for (const float Side : {-1.0f, 1.0f})
			{
				if (Lot.FRand() < 0.25f)
				{
					continue;
				}
				const FVector Out = FQuat(FVector::UpVector, FMath::DegreesToRadians(Lot.FRandRange(-25.0f, 25.0f))).RotateVector(Beside * Side);
				Made->LeanASlab(Near + Along * (AtCm + Lot.FRandRange(-30.0f, 30.0f)) + Beside * Side * (HalfThickCm + Lot.FRandRange(5.0f, 30.0f)),
								Out, Lot.FRandRange(55.0f, 120.0f), Lot.FRandRange(20.0f, 60.0f), LateAt(AtCm), Lot);
			}
		}
		// COUNTED ALONG THE WHOLE LINE: a ring is many short pieces.
		for (; NextCrackCm < GoneCm + LongCm; NextCrackCm += FootCrackEveryCm)
		{
			const float AtCm = NextCrackCm - GoneCm;
			Made->LayAPicture(Near + Along * AtCm, HalfThickCm + Lot.FRandRange(50.0f, 150.0f), Row->DepthCm, Lot.FRandRange(0.0f, 360.0f),
							  DamageType, LateAt(AtCm));
		}
		for (; NextSettlesCm <= GoneCm + LongCm; NextSettlesCm += SettlesEveryCm)
		{
			Made->Settles.Add({Near + Along * (NextSettlesCm - GoneCm), SettlesEveryCm * 0.5f});
		}
		GoneCm += LongCm;
	}
	if (Made->Settles.IsEmpty())
	{
		const FVector Middle = Walls[Walls.Num() / 2].GetLocation();
		Made->Settles.Add({FVector(Middle.X, Middle.Y, OnTheFloor.Z), WholeCm * 0.5f});
	}
	Made->PaintTheStones(DamageType);
	return Made;
}

UStaticMesh* ACataclysmGroundLook::Stone(const TCHAR* Path, FVector& OutSizeCm)
{
	UStaticMesh* Shape = FCataclysmReadyAssets::Get<UStaticMesh>(Path);
	OutSizeCm = Shape ? Shape->GetBounds().BoxExtent * 2.0 : FVector::ZeroVector;
	return Shape;
}

void ACataclysmGroundLook::LeanASlab(const FVector& At, const FVector& Out, float LongCm, float LiftDegrees, float LateSeconds,
									 FRandomStream& Lot)
{
	// OF THE SIX THE ONE NEAREST TO THE SIZE ASKED FOR, or one beside it, so that it is hardly stretched.
	const TConstArrayView<const TCHAR*> Shapes = Look->Parts->Slabs;
	UStaticMesh* Shape = nullptr;
	FVector SizeCm = FVector::ZeroVector;
	for (int32 Index = 0; Index < Shapes.Num(); ++Index)
	{
		FVector ItsCm;
		UStaticMesh* const One = Stone(Shapes[Index], ItsCm);
		if (One && (!Shape || FMath::Abs(ItsCm.X - LongCm) < FMath::Abs(SizeCm.X - LongCm) * Lot.FRandRange(0.7f, 1.4f)))
		{
			Shape = One;
			SizeCm = ItsCm;
		}
	}
	if (!Shape || SizeCm.X < 1.0)
	{
		return;
	}
	const float Scale = LongCm / static_cast<float>(SizeCm.X);
	// ITS LONG SIDE ACROSS THE WAY IT FACES, more or less.
	const float Askew = Lot.FRandRange(-35.0f, 35.0f);
	const float Reach = 0.5f * Scale * static_cast<float>(SizeCm.Y * FMath::Cos(FMath::DegreesToRadians(Askew))
														  + SizeCm.X * FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Askew))));
	const float Lift = FMath::DegreesToRadians(LiftDegrees);
	const FVector Hinge = FVector::CrossProduct(FVector::UpVector, Out);
	const FQuat Turned = FQuat(Hinge, Lift) * FRotator(0.0f, Out.Rotation().Yaw + 90.0f + Askew, 0.0f).Quaternion();
	// THE FAR EDGE IS A LITTLE BELOW THE FLOOR, the near one in the air.
	const float MiddleCm = Reach * FMath::Sin(Lift) * 0.85f;
	AddStone(Shape, FTransform(Turned, At + FVector(0.0, 0.0, MiddleCm), FVector(Scale)), LateSeconds,
			 MiddleCm + Reach * FMath::Sin(Lift) + 20.0f, FVector::ZeroVector, Lot);
}

void ACataclysmGroundLook::ThrowStones(int32 Count, float RadiusCm)
{
	FRandomStream Lot(FMath::Rand());
	const TConstArrayView<const TCHAR*> Shapes = Look->Parts->Flying;
	const int32 Half = Shapes.Num() / 2;
	Count = FMath::Max(3, FMath::RoundToInt(Count * FMath::Min(1.0f, RadiusCm / CataclysmGroundLookFile::AllStonesFromCm)));
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Turn = UE_TWO_PI * (Index + Lot.FRandRange(-0.4f, 0.4f)) / Count;
		const FVector Out(FMath::Cos(Turn), FMath::Sin(Turn), 0.0);
		// ONE IN TWELVE IS LARGE and falls near; two in three are smaller than 12 cm.
		const bool bLarge = Index % 12 == 0;
		const bool bSmall = !bLarge && Index % 12 <= 8;
		const float LongCm = bLarge ? Lot.FRandRange(28.0f, 40.0f) : bSmall ? Lot.FRandRange(5.0f, 12.0f) : Lot.FRandRange(12.0f, 26.0f);
		FVector SizeCm;
		UStaticMesh* const Shape = Stone(Shapes[bSmall ? Lot.RandHelper(Half) : Half + Lot.RandHelper(Shapes.Num() - Half)], SizeCm);
		// TWO IN THREE FLY OUTWARD; the others only jump up where they broke loose. ALL HAVE LANDED WITHIN 0.7 SECONDS.
		const bool bFlies = bLarge || Index % 3 != 2;
		const float UpCmASecond = bFlies ? Lot.FRandRange(190.0f, 320.0f) : Lot.FRandRange(70.0f, 150.0f);
		const float FliesSeconds = 2.0f * UpCmASecond / 980.0f;
		const float LandsCm = RadiusCm * (bLarge ? Lot.FRandRange(0.6f, 0.85f) : bFlies ? Lot.FRandRange(0.7f, 1.25f) : Lot.FRandRange(0.62f, 1.05f));
		if (bLarge && !IsFloorAt(GetActorLocation() + Out * LandsCm))
		{
			continue;
		}
		const float ComesFromCm = bFlies ? RadiusCm * 0.35f : LandsCm - Lot.FRandRange(5.0f, 30.0f);
		const FQuat Lies = FRotator(Lot.FRandRange(-180.0f, 180.0f), Lot.FRandRange(0.0f, 360.0f), Lot.FRandRange(-180.0f, 180.0f)).Quaternion();
		AddStone(Shape, FTransform(Lies, GetActorLocation() + Out * LandsCm + FVector(0.0, 0.0, LongCm * 0.25f),
								   FVector(SizeCm.GetMax() > 1.0 ? LongCm / SizeCm.GetMax() : 1.0)),
				 bFlies ? Lot.FRandRange(0.0f, 0.06f) : LandsCm / CataclysmGroundLookFile::BreaksCmASecond, 0.0f,
				 Out * (LandsCm - ComesFromCm) / FliesSeconds + FVector(0.0, 0.0, UpCmASecond), Lot);
	}
}

void ACataclysmGroundLook::AddStone(UStaticMesh* Shape, const FTransform& Where, float LateSeconds, float RisesCm, const FVector& ThrownAt,
									FRandomStream& Lot)
{
	if (!Shape)
	{
		return;
	}
	UInstancedStaticMeshComponent* Drawn = nullptr;
	for (UInstancedStaticMeshComponent* One : Stones)
	{
		Drawn = One->GetStaticMesh() == Shape ? One : Drawn;
	}
	if (!Drawn)
	{
		Drawn = NewObject<UInstancedStaticMeshComponent>(this);
		Drawn->SetupAttachment(GetRootComponent());
		Drawn->SetStaticMesh(Shape);
		// ONLY A LOOK: what stops a body or a shot is the terrain's own wall.
		Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Drawn->SetGenerateOverlapEvents(false);
		Drawn->SetCanEverAffectNavigation(false);
		// THE HOLE IS NOT PAINTED ON THE SLAB that leans in it.
		Drawn->SetReceivesDecals(false);
		Drawn->SetNumCustomDataFloats(6);
		Stones.Add(Drawn);
	}
	// FROM THIS ACTOR: a component that is not in the world yet does not know where it stands, and a place in the world given to it
	// comes out twice as far away.
	const int32 Added = Drawn->AddInstance(Where.GetRelativeTransform(GetActorTransform()), /*bWorldSpace=*/false);
	const float Told[] = {LateSeconds, RisesCm, Lot.FRand(), static_cast<float>(ThrownAt.X), static_cast<float>(ThrownAt.Y),
						  static_cast<float>(ThrownAt.Z)};
	Drawn->SetCustomData(Added, MakeArrayView(Told), /*bMarkRenderStateDirty=*/Drawn->IsRegistered());
}

void ACataclysmGroundLook::PaintTheStones(FName DamageType)
{
	UMaterialInstanceDynamic* Paint = Its(Look->Parts->StonePaint, DamageType);
	for (UInstancedStaticMeshComponent* Shape : Stones)
	{
		Shape->SetMaterial(0, Paint);
		// THE INSTANCES FIRST AND THE COMPONENT INTO THE WORLD AFTER, so that it is built once.
		Shape->RegisterComponent();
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

int32 ACataclysmGroundLook::StoneCount() const
{
	int32 Count = 0;
	for (const UInstancedStaticMeshComponent* Shape : Stones)
	{
		Count += Shape->GetInstanceCount();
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
