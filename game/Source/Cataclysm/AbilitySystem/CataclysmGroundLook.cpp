// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmGroundLookRows.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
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
			for (const CataclysmGroundLookRows::FOfAType& Type : {CataclysmGroundLookRows::Demonic(), CataclysmGroundLookRows::Death(), CataclysmGroundLookRows::War()})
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

	/** One look at the floor for this much of a wave each way, and not one for each of its hundred plates. */
	constexpr double AsksEveryCm = 200.0;
	/** A plate is in the air as long as a stone that falls from its height, and a little more to rise. `Fly.z` in `tools/war_heavy_moves.py`. */
	constexpr float RisesSeconds = 0.13f;
	/** It lies for a moment, and slides under in the last 0.2 seconds of this. */
	constexpr float LiesSeconds = 0.32f;
	/** A stone that sinks is gone by then, whatever number of its own it has. */
	constexpr float SinksSeconds = 1.2f;
	/** How much of its radius one piece of a joined line covers either way: a little is under the next. */
	constexpr float JoinsShare = 0.97f;
	/** The trench's own radius for a line that is one wide: its loose stones then reach the line's edge (`tools/war_ground_pictures.py`). */
	constexpr float TrenchForAWidth = 1.7f;
	/** A WHOLE WAY THAT CLOSES raises its dust once for so much of its length. */
	constexpr float DustOfAWayEveryCm = 200.0f;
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
		if (Row->AlongALine)
		{
			Files.Add(Row->AlongALine);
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
		if (bRidge || Row->Stones > 0 || !Row->Slabs.IsEmpty() || Row->bThrowsPieces)
		{
			Files.Add(Row->Parts->StonePaint);
		}
		if (bRidge)
		{
			AddAll(Row->Parts->Tall);
		}
		if (bRidge || !Row->Slabs.IsEmpty() || Row->bThrowsPieces)
		{
			AddAll(Row->Parts->Slabs);
		}
		if (Row->Stones > 0 || Row->bThrowsPieces)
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
							FMath::Clamp(RadiusCm * Row->SlabShare, 50.0f, 130.0f) * Lot.FRandRange(0.6f, 1.25f), Lot.FRandRange(15.0f, 50.0f) * Row->SlabLeans,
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
												  float LateSeconds, const TCHAR* Only, const FCataclysmBandOfAWay* Band)
{
	TArray<const TCHAR*, TInlineAllocator<4>> Pictures;
	for (const TCHAR* One : {Only, Look->Material, Look->Others[0], Look->Others[1]})
	{
		if (One && (!Only || One == Only))
		{
			Pictures.Add(One);
		}
	}
	UDecalComponent* Drawn = NewObject<UDecalComponent>(this);
	Drawn->SetupAttachment(GetRootComponent());
	// OVER GROUND THAT HURTS. NOT 0: the engine compares these without their sign, so 0 comes before every number below it.
	Drawn->SortOrder = FCataclysmEnemyVisuals::BurningGround + 1;
	// ACROSS THE WAY ONLY AS WIDE AS ONE BAND of a picture that holds three: the decal's Y is the picture's second direction.
	Drawn->DecalSize = FVector(HalfThicknessCm, (Band ? Band->DrawnForCm * BandShare : RadiusCm) * PictureReach, RadiusCm * PictureReach);
	Drawn->SetRelativeLocationAndRotation(At - GetActorLocation(), FRotator(-90.0f, TurnDegrees, 0.0f));
	if (UMaterialInstanceDynamic* Paint = Pictures.IsEmpty() ? nullptr : Its(Pictures[FMath::RandHelper(Pictures.Num())], DamageType))
	{
		Paint->SetScalarParameterValue(TEXT("DepthCm"), DepthCm);
		Paint->SetScalarParameterValue(TEXT("RadiusCm"), RadiusCm);
		Paint->SetScalarParameterValue(TEXT("Turn"), FMath::DegreesToRadians(TurnDegrees));
		Paint->SetScalarParameterValue(CataclysmGroundLookFile::BornAt, static_cast<float>(GetWorld()->GetTimeSeconds()) + LateSeconds);
		if (Band)
		{
			Paint->SetScalarParameterValue(TEXT("Band"), static_cast<float>(Band->Band));
			Paint->SetScalarParameterValue(TEXT("Mirror"), Band->bMirrored ? 1.0f : 0.0f);
			Paint->SetScalarParameterValue(TEXT("Spread"), FMath::Max(Band->RunsSeconds, 0.01f));
		}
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

ACataclysmGroundLook* ACataclysmGroundLook::OpenUnderTheStruck(AActor& User, FName SkillRow, const FVector& WhereItStood, const FVector& TheBlowWent,
															   FName DamageType)
{
	const FCataclysmGroundLookRow* const Row = RowFor(SkillRow);
	if (!Row || Row->UnderTheStruckCm <= 0.0f)
	{
		return nullptr;
	}
	// TURNED WITH THE BLOW, so that two of them side by side do not lie the same way; a blow straight down has no way and lies as chance has it.
	const FVector Way = TheBlowWent.GetSafeNormal2D();
	return OpenUntilShut(User, SkillRow, WhereItStood, Row->UnderTheStruckCm, Row->UnderTheStruckSeconds, DamageType,
						 Way.IsNearlyZero() ? TOptional<float>() : TOptional<float>(static_cast<float>(Way.Rotation().Yaw)));
}

ACataclysmGroundLook* ACataclysmGroundLook::OpenForAWhile(AActor& User, FName SkillRow, FVector At, float RadiusCm, FName DamageType, float Seconds,
														  TOptional<float> FacingDegrees)
{
	return OpenUntilShut(User, SkillRow, At, RadiusCm, Seconds, DamageType, FacingDegrees);
}

ACataclysmGroundLook* ACataclysmGroundLook::OpenUnderWhatRises(AActor& User, FName SkillRow, const AActor& Rose, FName DamageType)
{
	const FCataclysmGroundLookRow* const Row = RowFor(SkillRow);
	// ACROSS ITS WAY, so that its hands come down on a long edge.
	return Row && Row->UnderWhatRisesCm > 0.0f
		? OpenUntilShut(User, SkillRow, Rose.GetActorLocation(), Row->UnderWhatRisesCm, UnderWhatRisesSeconds, DamageType,
						static_cast<float>(Rose.GetActorRotation().Yaw) + 90.0f)
		: nullptr;
}

ACataclysmGroundLook* ACataclysmGroundLook::OpenUntilShut(AActor& User, FName SkillRow, FVector At, float RadiusCm, float Seconds,
														  FName DamageType, TOptional<float> FacingDegrees)
{
	float FloorZ = 0.0f;
	if (RadiusCm <= 0.0f || !CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), At, FloorZ))
	{
		return nullptr;
	}
	At.Z = FloorZ;
	ACataclysmGroundLook* Made = Open(User, SkillRow, At, RadiusCm, DamageType, FacingDegrees);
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
	if (Row->AlongALine && Row->WholeWayCm <= 0.0f && HalfCm > 1.0f)
	{
		ACataclysmGroundLook* const Torn = OpenALine(User, SkillRow, Near, Ground.FarEnd, Ground.RadiusCm, DamageType);
		if (Torn)
		{
			Torn->LastAsLongAs(Ground);
			Ground.DrawWith(Row->GroundSystem);
		}
		return Torn;
	}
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
		Made->LastAsLongAs(Ground);
	}
	Ground.DrawWith(Row->GroundSystem);
	return Made;
}

void ACataclysmGroundLook::LastAsLongAs(ACataclysmGroundZone& Ground)
{
	Ground.LooksUnderIt.Add(this);
	// ASKED TEN TIMES A SECOND: the ground may end by its time or by a new use.
	FTimerHandle Asking;
	GetWorldTimerManager().SetTimer(Asking, FTimerDelegate::CreateWeakLambda(this, [this, Its = MakeWeakObjectPtr(&Ground)]()
	{
		if (!Its.IsValid())
		{
			Close();
		}
	}), 0.1f, /*bLoop=*/true);
}

ACataclysmGroundLook* ACataclysmGroundLook::OpenALine(AActor& User, FName SkillRow, const FVector& From, const FVector& To, float HalfWidthCm,
													  FName DamageType, float Seconds, const FCataclysmTornLine& How)
{
	using namespace CataclysmGroundLookFile;
	const FCataclysmGroundLookRow* const Row = RowFor(SkillRow);
	const float LongCm = static_cast<float>(FVector::Dist2D(From, To));
	FVector Middle = (From + To) * 0.5;
	float FloorZ = 0.0f;
	if (!Row || !Row->AlongALine || LongCm < 1.0f || HalfWidthCm <= 0.0f || !CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), Middle, FloorZ))
	{
		return nullptr;
	}
	Middle.Z = FloorZ;
	ACataclysmGroundLook* const Made = Make(User, SkillRow, Middle);
	if (!Made)
	{
		return nullptr;
	}
	const FVector Along = (To - From).GetSafeNormal2D();
	const FVector Beside(-Along.Y, Along.X, 0.0);
	const FVector Begins(From.X, From.Y, FloorZ);
	// AS MANY PIECES AS COVER IT, each stretched or pressed a little so that they end where the line does. OF A PICTURE OF A WHOLE WAY, as many as are
	// about as long as it was drawn.
	const bool bWholeWay = Row->WholeWayCm > 0.0f;
	const int32 Joined = FMath::Max(1, FMath::RoundToInt(LongCm / (2.0f * JoinsShare * TrenchForAWidth * HalfWidthCm)));
	const int32 Count = bWholeWay ? FMath::Max(1, FMath::RoundToInt(LongCm / Row->WholeWayCm)) : Joined;
	const float EachCm = LongCm / (2.0f * JoinsShare * Count);
	FRandomStream Lot(FMath::Rand());
	// WHEN EACH PLACE ALONG IT BREAKS: as fast as every break, or as fast as what tears it goes.
	const float RunsCmASecond = How.RunsCmASecond > 0.0f ? How.RunsCmASecond : BreaksCmASecond;
	const auto BreaksAfter = [&How, RunsCmASecond](float AtCm) { return How.LateSeconds + AtCm / RunsCmASecond; };
	// NO TWO WAYS OF ONE USE ALIKE, as far as three bands and two sides go: which it begins with is its direction, in sixths of a turn.
	const int32 FirstBand = FMath::FloorToInt32(FMath::Fmod(Along.Rotation().Yaw + 360.0, 360.0) / 60.0) % 6;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float AtCm = LongCm * (Index + 0.5f) / Count;
		if (bWholeWay)
		{
			// IT RUNS ONE WAY, from where it began: never turned half round. Each piece breaks from its own near end on.
			const int32 Which = (FirstBand + Index) % 6;
			const FCataclysmBandOfAWay Band{Which % 3 - 1, Which >= 3, LongCm / Count / RunsCmASecond, Row->WholeWayCm / (2.0f * JoinsShare)};
			Made->LayAPicture(Begins + Along * AtCm, EachCm, Row->WayDepthCm, static_cast<float>(Along.Rotation().Yaw), DamageType,
							  BreaksAfter(LongCm * Index / Count), Row->AlongALine, &Band);
			continue;
		}
		// TURNED HALF ROUND OR NOT, so that two pieces are not the same twice; both its ends are alike.
		const float Turn = static_cast<float>(Along.Rotation().Yaw) + (Lot.FRand() < 0.5f ? 180.0f : 0.0f);
		Made->LayAPicture(Begins + Along * AtCm, EachCm, Row->DepthCm, Turn, DamageType, BreaksAfter(AtCm), Row->AlongALine);
		Made->Settles.Add({Begins + Along * AtCm, EachCm});
	}
	// THE DUST AS IT CLOSES is as wide as the line is, and not as the picture of a whole way. ONE FOR EACH TWO METRES OF IT: they all begin within one
	// frame, and one for each width of the line was eight effects for a furrow of six metres.
	const int32 Dusts = FMath::Max(1, FMath::RoundToInt(LongCm / DustOfAWayEveryCm));
	for (int32 Index = 0; bWholeWay && Index < Dusts; ++Index)
	{
		Made->Settles.Add({Begins + Along * (LongCm * (Index + 0.5f) / Dusts), LongCm / (2.0f * JoinsShare * Joined)});
	}
	// SLABS OF THE FLOOR LEAN AWAY FROM IT on both sides, one side after the other.
	int32 Place = 0;
	for (float AtCm = FootSlabEveryCm * 0.5f; How.SlabTimes > 0.0f && AtCm < LongCm; AtCm += FootSlabEveryCm * 0.5f, ++Place)
	{
		const FVector Out = Beside * (Place % 2 ? 1.0 : -1.0);
		const FVector Here = Begins + Along * (AtCm + Lot.FRandRange(-18.0f, 18.0f)) + Out * HalfWidthCm * Lot.FRandRange(0.4f, 0.72f);
		if (Lot.FRand() < 0.2f || !Made->IsFloorAt(Here))
		{
			continue;
		}
		Made->LeanASlab(Here, FQuat(FVector::UpVector, FMath::DegreesToRadians(Lot.FRandRange(-24.0f, 24.0f))).RotateVector(Out),
						Lot.FRandRange(50.0f, 105.0f) * How.SlabTimes, Lot.FRandRange(10.0f, 34.0f), BreaksAfter(AtCm), Lot);
	}
	Made->PaintTheStones(DamageType);
	if (Seconds > 0.0f)
	{
		FTimerHandle Closes;
		Made->GetWorldTimerManager().SetTimer(Closes, Made, &ACataclysmGroundLook::Close, Seconds, /*bLoop=*/false);
	}
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::TearARing(AActor& User, FName SkillRow, const FVector& At, const FCataclysmTornRing& Ring, FName DamageType)
{
	using namespace CataclysmGroundLookFile;
	const FCataclysmGroundLookRow* const Row = RowFor(SkillRow);
	FVector Middle = At;
	float FloorZ = 0.0f;
	if (!Row || !Row->AlongALine || Row->WholeWayCm > 0.0f || Ring.HalfWidthCm <= 0.0f || Ring.RadiusCm <= Ring.HalfWidthCm
		|| !CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), Middle, FloorZ))
	{
		return nullptr;
	}
	Middle.Z = FloorZ;
	ACataclysmGroundLook* const Made = Make(User, SkillRow, Middle);
	if (!Made)
	{
		return nullptr;
	}
	FRandomStream Lot(FMath::Rand());
	for (const FCataclysmRingPiece& Piece : Ring.Pieces)
	{
		const float LongCm = Ring.RadiusCm * FMath::DegreesToRadians(Piece.LongDegrees);
		const int32 Count = FMath::Max(1, FMath::RoundToInt(LongCm / (2.0f * JoinsShare * TrenchForAWidth * Ring.HalfWidthCm)));
		const float EachCm = LongCm / (2.0f * JoinsShare * Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Degrees = Piece.FromDegrees + Piece.LongDegrees * (Index + 0.5f) / Count;
			const float OutDegrees = Ring.FacingDegrees - Degrees;
			const FVector Out = FRotator(0.0f, OutDegrees, 0.0f).Vector();
			const FVector Here = Middle + Out * Ring.RadiusCm;
			// NOT IN A WALL, on a step or past the floor's edge.
			if (!Made->IsFloorAt(Here))
			{
				continue;
			}
			const float Late = Ring.RunsSeconds * Degrees / 360.0f;
			Made->LayAPicture(Here, EachCm, Row->DepthCm, OutDegrees + (Lot.FRand() < 0.5f ? 90.0f : -90.0f), DamageType, Late, Row->AlongALine);
			if (Ring.bSlabs)
			{
				Made->LeanASlab(Here + Out * Ring.HalfWidthCm * Lot.FRandRange(0.4f, 0.8f),
								FQuat(FVector::UpVector, FMath::DegreesToRadians(Lot.FRandRange(-24.0f, 24.0f))).RotateVector(Out),
								Lot.FRandRange(50.0f, 95.0f), Lot.FRandRange(12.0f, 36.0f), Late, Lot);
			}
		}
		// ONE CLOUD OF DUST FOR A PIECE as it shuts.
		Made->Settles.Add({Middle + FRotator(0.0f, Ring.FacingDegrees - Piece.FromDegrees - Piece.LongDegrees * 0.5f, 0.0f).Vector() * Ring.RadiusCm, LongCm * 0.5f});
	}
	Made->PaintTheStones(DamageType);
	if (Ring.Seconds > 0.0f)
	{
		FTimerHandle Closes;
		Made->GetWorldTimerManager().SetTimer(Closes, Made, &ACataclysmGroundLook::Close, Ring.Seconds, /*bLoop=*/false);
	}
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::RunAWaveAlong(AActor& User, FName SkillRow, const FVector& From, const FVector& To,
														  const FCataclysmPlateWave& Wave, FName DamageType)
{
	const FVector Along = (To - From).GetSafeNormal2D();
	const float WholeCm = static_cast<float>(FVector::Dist2D(From, To));
	ACataclysmGroundLook* const Made = Wave.LongCm > 0.0f && WholeCm > Wave.LongCm ? MakeOfPieces(User, SkillRow, From) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	const TConstArrayView<const TCHAR*> Shapes = Made->Look->Parts->Slabs;
	FRandomStream Lot(FMath::Rand());
	float EndsAfter = 0.0f;
	for (const double Side : {-1.0, 1.0})
	{
		const FVector Out = FVector(-Along.Y, Along.X, 0.0) * Side;
		// THE TWO EDGES NOT ABREAST, and no two plates as long.
		for (float AtCm = Wave.LongCm * Lot.FRandRange(0.4f, 0.9f); AtCm < WholeCm; AtCm += Wave.LongCm * Lot.FRandRange(0.85f, 1.2f))
		{
			const float ItsCm = Wave.LongCm * Lot.FRandRange(0.72f, 1.18f);
			const FVector Here = Made->GetActorLocation() + Along * AtCm + Out * (ItsCm * 0.3 + Wave.RadiusCm * Lot.FRandRange(0.15f, 0.3f));
			UStaticMesh* Shape = nullptr;
			FVector SizeCm = FVector::ZeroVector;
			for (const TCHAR* Path : Shapes)
			{
				FVector OnesCm;
				UStaticMesh* const One = Stone(Path, OnesCm);
				if (One && OnesCm.X > 1.0 && (!Shape || FMath::Abs(OnesCm.X - ItsCm) < FMath::Abs(SizeCm.X - ItsCm)))
				{
					Shape = One;
					SizeCm = OnesCm;
				}
			}
			if (!Shape || !Made->IsFloorAt(Here))
			{
				continue;
			}
			const float HighCm = Wave.HighCm * Lot.FRandRange(0.7f, 1.12f);
			const float Late = Wave.LateSeconds + Wave.RunsSeconds * AtCm / WholeCm;
			const float Whole = PlateSeconds(HighCm);
			const FVector Tips = Out * Lot.FRandRange(0.6f, 1.0f);
			Made->AddStone(Shape, FTransform(FRotator(0.0f, static_cast<float>(Along.Rotation().Yaw) + Lot.FRandRange(-18.0f, 18.0f), 0.0f), Here,
											 FVector(ItsCm / SizeCm.X)),
						   Late, HighCm, FVector(Tips.X, Tips.Y, Whole), Lot);
			EndsAfter = FMath::Max(EndsAfter, Late + Whole);
		}
	}
	Made->PaintTheStones(DamageType);
	Made->SetLifeSpan(EndsAfter + 0.05f);
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::MakeOfPieces(AActor& User, FName SkillRow, FVector At)
{
	const FCataclysmGroundLookRow* const Row = RowFor(SkillRow);
	float FloorZ = 0.0f;
	if (!Row || !Row->bThrowsPieces || !CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), At, FloorZ))
	{
		return nullptr;
	}
	At.Z = FloorZ;
	return Make(User, SkillRow, At);
}

void ACataclysmGroundLook::SinkAfter(float Seconds)
{
	for (UMaterialInstanceDynamic* Paint : Paints)
	{
		if (Paint)
		{
			Paint->SetScalarParameterValue(CataclysmGroundLookFile::ClosesAt, static_cast<float>(GetWorld()->GetTimeSeconds()) + Seconds);
		}
	}
	SetLifeSpan(Seconds + CataclysmGroundLookFile::SinksSeconds);
}

float ACataclysmGroundLook::PlateSeconds(float HighCm)
{
	using namespace CataclysmGroundLookFile;
	return RisesSeconds + FMath::Sqrt(2.0f * FMath::Max(HighCm, 0.0f) / 980.0f) + LiesSeconds;
}

ACataclysmGroundLook* ACataclysmGroundLook::RunAWave(AActor& User, FName SkillRow, const FVector& At, const FCataclysmPlateWave& Wave, FName DamageType)
{
	using namespace CataclysmGroundLookFile;
	ACataclysmGroundLook* const Made = Wave.RadiusCm > 0.0f && Wave.LongCm > 0.0f ? MakeOfPieces(User, SkillRow, At) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	struct FShape
	{
		UStaticMesh* Mesh;
		float LongCm;
	};
	TArray<FShape, TInlineAllocator<8>> Shapes;
	for (const TCHAR* Path : Made->Look->Parts->Slabs)
	{
		FVector SizeCm;
		if (UStaticMesh* const Shape = Stone(Path, SizeCm); Shape && SizeCm.X > 1.0)
		{
			Shapes.Add({Shape, static_cast<float>(SizeCm.X)});
		}
	}
	const FVector Middle = Made->GetActorLocation();
	// NOT IN A WALL, on a step or past the floor's edge.
	TMap<FIntPoint, bool> Asked;
	const auto LiesOnTheFloor = [&](const FVector& Out)
	{
		const FIntPoint Cell(FMath::RoundToInt32(Out.X / AsksEveryCm), FMath::RoundToInt32(Out.Y / AsksEveryCm));
		if (const bool* const Known = Asked.Find(Cell))
		{
			return *Known;
		}
		return Asked.Add(Cell, Made->IsFloorAt(Middle + FVector(Cell.X, Cell.Y, 0.0) * AsksEveryCm));
	};
	FRandomStream Lot(FMath::Rand());
	const float FirstCm = Wave.LongCm * 0.85f;
	const float LastCm = FMath::Max(FirstCm, Wave.RadiusCm - Wave.LongCm * 0.35f);
	const int32 Rings = 1 + FMath::RoundToInt((LastCm - FirstCm) / (Wave.LongCm * 0.8f));
	float EndsAfter = 0.0f;
	for (int32 Ring = 0; Ring < Rings && !Shapes.IsEmpty(); ++Ring)
	{
		const float RingCm = Rings > 1 ? FMath::Lerp(FirstCm, LastCm, static_cast<float>(Ring) / (Rings - 1)) : FirstCm;
		const int32 Count = FMath::Max(3, FMath::RoundToInt(UE_TWO_PI * RingCm / (Wave.LongCm * 1.04f)));
		const float Turned = Lot.FRandRange(0.0f, UE_TWO_PI);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Turn = Turned + UE_TWO_PI * (Index + Lot.FRandRange(-0.12f, 0.12f)) / Count;
			const FVector Out(FMath::Cos(Turn), FMath::Sin(Turn), 0.0);
			// NOT ONE IN NINE, so that it is broken floor and not a pattern.
			if (Lot.FRand() < 0.11f || !LiesOnTheFloor(Out * RingCm))
			{
				continue;
			}
			// THE NEAREST IN SIZE, or one beside it.
			const float ItsCm = Wave.LongCm * Lot.FRandRange(0.72f, 1.18f);
			const FShape* Shape = &Shapes[0];
			for (const FShape& One : Shapes)
			{
				Shape = FMath::Abs(One.LongCm - ItsCm) < FMath::Abs(Shape->LongCm - ItsCm) * Lot.FRandRange(0.8f, 1.3f) ? &One : Shape;
			}
			const float HighCm = Wave.HighCm * Lot.FRandRange(0.7f, 1.12f);
			const float Late = Wave.LateSeconds + Wave.RunsSeconds * RingCm / Wave.RadiusCm + Lot.FRandRange(0.0f, 0.03f);
			const float Whole = PlateSeconds(HighCm);
			// ITS LONG SIDE ALONG THE RING, and it tips away from the middle, more or less.
			const FVector Tips = FQuat(FVector::UpVector, FMath::DegreesToRadians(Lot.FRandRange(-20.0f, 20.0f))).RotateVector(Out) * Lot.FRandRange(0.4f, 0.8f);
			const FRotator Lies(0.0f, FMath::RadiansToDegrees(Turn) + 90.0f + Lot.FRandRange(-20.0f, 20.0f), 0.0f);
			Made->AddStone(Shape->Mesh, FTransform(Lies, Middle + Out * RingCm, FVector(ItsCm / Shape->LongCm)), Late, HighCm,
						   FVector(Tips.X, Tips.Y, Whole), Lot);
			EndsAfter = FMath::Max(EndsAfter, Late + Whole);
		}
	}
	Made->PaintTheStones(DamageType);
	Made->SetLifeSpan(EndsAfter + 0.05f);
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::ScatterPieces(AActor& User, FName SkillRow, const FVector& At, float RadiusCm, int32 Count, float Seconds,
														  FName DamageType)
{
	ACataclysmGroundLook* const Made = RadiusCm > 0.0f ? MakeOfPieces(User, SkillRow, At) : nullptr;
	if (Made)
	{
		Made->ThrowStones(Count, RadiusCm);
		Made->PaintTheStones(DamageType);
		Made->SinkAfter(Seconds);
	}
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::ThrowUpChips(AActor& User, FName SkillRow, const FVector& At, float RadiusCm, int32 Count, float Seconds,
														 FName DamageType)
{
	ACataclysmGroundLook* const Made = ScatterPieces(User, SkillRow, At, RadiusCm, Count, Seconds, DamageType);
	if (Made)
	{
		Made->RaiseDust(Made->GetActorLocation(), RadiusCm);
	}
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::ThrowAFew(AActor& User, FName SkillRow, TConstArrayView<FCataclysmThrownFrom> Places, float FromCm,
													  float ToCm, float LieSeconds, FName DamageType)
{
	ACataclysmGroundLook* const Made = !Places.IsEmpty() && ToCm >= FromCm && FromCm > 0.0f ? MakeOfPieces(User, SkillRow, Places[0].At) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	FRandomStream Lot(FMath::Rand());
	const TConstArrayView<const TCHAR*> Shapes = Made->Look->Parts->Flying;
	const int32 Half = Shapes.Num() / 2;
	float LastLands = 0.0f;
	for (const FCataclysmThrownFrom& Place : Places)
	{
		FVector Foot = Place.At;
		float FloorZ = 0.0f;
		if (!CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), Foot + FVector(0.0, 0.0, 60.0), FloorZ))
		{
			continue;
		}
		Foot.Z = FloorZ;
		const FVector Side = Place.Toward.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		for (int32 Index = 0; Index < Place.Count; ++Index)
		{
			// MOST ARE SMALL: one in three is of the upper half of the sizes asked for.
			const float LongCm = FMath::Lerp(FromCm, ToCm, Index % 3 == 0 ? Lot.FRandRange(0.5f, 1.0f) : Lot.FRandRange(0.0f, 0.5f));
			FVector SizeCm;
			UStaticMesh* const Shape = Stone(Shapes[LongCm < 12.0f ? Lot.RandHelper(Half) : Half + Lot.RandHelper(Shapes.Num() - Half)], SizeCm);
			// ALL TO ONE SIDE, in a fan a sixth of a turn wide; a small one flies farther than a large one.
			const FVector Out = FQuat(FVector::UpVector, FMath::DegreesToRadians(Lot.FRandRange(-30.0f, 30.0f))).RotateVector(Side);
			const float UpCmASecond = Lot.FRandRange(150.0f, 240.0f);
			const float FliesSeconds = 2.0f * UpCmASecond / 980.0f;
			const float LandsCm = Lot.FRandRange(45.0f, 120.0f) * FMath::Lerp(1.0f, 0.6f, (LongCm - FromCm) / FMath::Max(ToCm - FromCm, 1.0f));
			if (!Made->IsFloorAt(Foot + Out * LandsCm))
			{
				continue;
			}
			constexpr float ComesFromCm = 10.0f;
			const float Late = Place.LateSeconds + Lot.FRandRange(0.0f, 0.05f);
			const FQuat Lies = FRotator(Lot.FRandRange(-180.0f, 180.0f), Lot.FRandRange(0.0f, 360.0f), Lot.FRandRange(-180.0f, 180.0f)).Quaternion();
			Made->AddStone(Shape, FTransform(Lies, Foot + Out * LandsCm + FVector(0.0, 0.0, LongCm * 0.25f), FVector(SizeCm.GetMax() > 1.0 ? LongCm / SizeCm.GetMax() : 1.0)),
						   Late, 0.0f, Out * (LandsCm - ComesFromCm) / FliesSeconds + FVector(0.0, 0.0, UpCmASecond), Lot);
			LastLands = FMath::Max(LastLands, Late + FliesSeconds);
		}
	}
	Made->PaintTheStones(DamageType);
	Made->SinkAfter(LastLands + FMath::Max(LieSeconds, 0.0f));
	return Made;
}

int32 ACataclysmGroundLook::StonesShown() const
{
	int32 Shown = 0;
	for (const UInstancedStaticMeshComponent* One : Stones)
	{
		Shown += One ? One->GetInstanceCount() : 0;
	}
	return Shown;
}

ACataclysmGroundLook* ACataclysmGroundLook::PryOut(AActor& User, FName SkillRow, const FVector& At, float LongCm, float HighCm, float LateSeconds,
												   FName DamageType)
{
	ACataclysmGroundLook* const Made = LongCm > 0.0f ? MakeOfPieces(User, SkillRow, At) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	FRandomStream Lot(FMath::Rand());
	FVector SizeCm;
	UStaticMesh* const Shape = Stone(Made->Look->Parts->Flying.Last(), SizeCm);
	const float Whole = PlateSeconds(HighCm);
	// UNSEEN UNTIL IT JUMPS: its middle lies in the floor's surface.
	Made->AddStone(Shape, FTransform(FRotator(0.0f, Lot.FRandRange(0.0f, 360.0f), 0.0f), Made->GetActorLocation(),
									 FVector(SizeCm.GetMax() > 1.0 ? LongCm / SizeCm.GetMax() : 1.0)),
				   LateSeconds, HighCm, FVector(0.25, 0.0, Whole), Lot);
	Made->PaintTheStones(DamageType);
	Made->SetLifeSpan(LateSeconds + Whole + 0.05f);
	return Made;
}

ACataclysmGroundLook* ACataclysmGroundLook::HeapUp(AActor& User, FName SkillRow, const FVector& At, float RadiusCm, FName DamageType)
{
	ACataclysmGroundLook* const Made = RadiusCm > 0.0f ? MakeOfPieces(User, SkillRow, At) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	FRandomStream Lot(FMath::Rand());
	const TConstArrayView<const TCHAR*> Shapes = Made->Look->Parts->Flying;
	constexpr int32 Pieces = 34;
	for (int32 Index = 0; Index < Pieces; ++Index)
	{
		// EVENLY OVER THE CIRCLE by the golden angle, large ones and the highest in the middle.
		const float Share = FMath::Sqrt((Index + 0.5f) / Pieces);
		const float Turn = Index * 2.39996f + Lot.FRandRange(-0.3f, 0.3f);
		const float LongCm = FMath::Lerp(62.0f, 24.0f, Share) * Lot.FRandRange(0.8f, 1.2f);
		const float HighCm = FMath::Lerp(34.0f, 5.0f, Share);
		FVector SizeCm;
		UStaticMesh* const Shape = Stone(Shapes[Shapes.Num() / 2 + Lot.RandHelper(Shapes.Num() - Shapes.Num() / 2)], SizeCm);
		const FQuat Lies = FRotator(Lot.FRandRange(-180.0f, 180.0f), Lot.FRandRange(0.0f, 360.0f), Lot.FRandRange(-180.0f, 180.0f)).Quaternion();
		const FVector Out(FMath::Cos(Turn) * Share * RadiusCm * 0.88f, FMath::Sin(Turn) * Share * RadiusCm * 0.88f, HighCm);
		// `Fly.x`: how far each rolls to and fro.
		Made->AddStone(Shape, FTransform(Lies, Made->GetActorLocation() + Out, FVector(SizeCm.GetMax() > 1.0 ? LongCm / SizeCm.GetMax() : 1.0)),
					   Lot.FRandRange(0.0f, 0.12f), HighCm + LongCm, FVector(Lot.FRandRange(0.3f, 0.6f), 0.0, 0.0), Lot);
	}
	Made->Settles.Add({Made->GetActorLocation(), RadiusCm});
	Made->PaintTheStones(DamageType);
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

void ACataclysmGroundLook::GlowAs(float Share)
{
	GlowShare = FMath::Clamp(Share, 0.0f, 1.0f);
	for (UMaterialInstanceDynamic* Paint : Paints)
	{
		if (Paint)
		{
			Paint->SetScalarParameterValue(TEXT("Stays"), FMath::Lerp(DimmestGlow, 1.0f, GlowShare));
		}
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
	for (const FSettles& One : Settles)
	{
		RaiseDust(One.At, One.RadiusCm);
	}
	SetLifeSpan(ClosingSeconds);
}

void ACataclysmGroundLook::RaiseDust(const FVector& At, float RadiusCm) const
{
	UNiagaraSystem* const System = FCataclysmReadyAssets::Get<UNiagaraSystem>(Look ? Look->Parts->Settle : TEXT(""));
	UNiagaraComponent* const Dust = System
		? UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), System, At, FRotator::ZeroRotator,
														 FVector(RadiusCm / CataclysmGroundLookFile::SettleRadiusCm),
														 /*bAutoDestroy=*/true, /*bAutoActivate=*/false)
		: nullptr;
	if (Dust)
	{
		Dust->SetVariableFloat(TEXT("Floor"), 0.0f);
		Dust->Activate(/*bReset=*/true);
	}
}
