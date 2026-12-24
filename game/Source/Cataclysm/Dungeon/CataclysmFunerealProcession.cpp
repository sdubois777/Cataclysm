// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFunerealProcession.h"

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/StaticMesh.h"
#include "Interface/CataclysmFloorMap.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* const ACataclysmFunerealProcession::WholeCoffinPath =
	TEXT("/Game/Models/DeathThings/SM_Death_coffin_carried.SM_Death_coffin_carried");
const TCHAR* const ACataclysmFunerealProcession::BrokenCoffinPath =
	TEXT("/Game/Models/DeathThings/SM_Death_coffin_fallen.SM_Death_coffin_fallen");

namespace
{
	/**
	 * WHERE THE SIX STAND ROUND THE COFFIN, at a Common's size and drawn larger with the rung: three rows, 125 cm apart,
	 * and 70 cm to each side of the middle. The model's two poles lie 44 cm from the middle, in the hands on the inner side.
	 * A Boss is drawn about twice as large, so the rows are 2.6 m apart and the six are 4.6 m wide in a corridor of 8 m.
	 */
	constexpr float ProcessionRowCm = 125.0f;
	constexpr float ProcessionSideCm = 70.0f;

	/** A hanging hand's height as a share of the body's. A judgement, to be looked at in the pictures. */
	constexpr float ProcessionHandShare = 0.47f;

	/** A bearer aims this far ahead of its place, and walks as much faster or slower as it is behind or ahead. */
	constexpr float ProcessionAheadCm = 150.0f;
	constexpr float ProcessionMostTimesAsFast = 3.0f;

	/** The coffin waits for a bearer further than this from its place, and puts it there after this long. */
	constexpr float ProcessionBehindCm = 100.0f;
	constexpr float ProcessionPutsInPlaceAfterSeconds = 3.0f;

	/** It turns no faster than this, so that the bearers at the ends keep their places in a corner. */
	constexpr float ProcessionTurnDegreesPerSecond = 30.0f;

	/** Back to the coffin after a fight, at 3 m a second, and put there after this long. */
	constexpr float ProcessionBackCmPerSecond = 300.0f;
	constexpr float ProcessionBackAtMostSeconds = 10.0f;

	/** Lifted and set down in this long. */
	constexpr float ProcessionLiftSeconds = 0.8f;

	/** The stand-in's size at a Common's. */
	const FVector ProcessionStandInCm(220.0f, 70.0f, 50.0f);

	/** They look this far ahead for a barrier: from the coffin's middle to the front of the first two, at a Common's size. */
	constexpr float ProcessionFrontCm = ProcessionRowCm + 50.0f;

	bool ProcessionOpenAllRound(const FCataclysmFloorPlan& Plan, FIntPoint Cell, const TSet<FIntPoint>& MayBeShut)
	{
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			for (int32 X = -1; X <= 1; ++X)
			{
				if (!Plan.IsFloor(Cell + FIntPoint(X, Y)) || MayBeShut.Contains(Cell + FIntPoint(X, Y)))
				{
					return false;
				}
			}
		}
		return true;
	}

	float ProcessionHealthShare(const AActor* Who)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Who);
		if (!Its || UCataclysmSkillEffects::IsDead(Who))
		{
			return 0.0f;
		}
		const float Most = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		return Most > 0.0f
			? FMath::Clamp(Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) / Most, 0.0f, 1.0f)
			: 0.0f;
	}
}

static_assert(ACataclysmFunerealProcession::BearersRung == ACataclysmEnemyCharacter::FirstBossRarityStep,
			  "The owner asked for six Boss creatures.");

// ---------------------------------------------------------------------------------------------------------------------
// The coffin that can be struck
// ---------------------------------------------------------------------------------------------------------------------

ACataclysmProcessionCoffinCharacter::ACataclysmProcessionCoffinCharacter()
{
	bCannotBeHurt = true;
	GetCapsuleComponent()->InitCapsuleSize(RadiusCm, RadiusCm);
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
}

void ACataclysmProcessionCoffinCharacter::LayBare()
{
	bCannotBeHurt = false;
	RefreshPassThroughBody();
}

// ---------------------------------------------------------------------------------------------------------------------
// Where it begins and which way it goes
// ---------------------------------------------------------------------------------------------------------------------

FIntPoint ACataclysmFunerealProcession::StartCellFor(const FCataclysmFloorPlan& Plan, FRandomStream& Stream,
													 const TSet<FIntPoint>& MayBeShut)
{
	const TArray<int32> ToTheExit = CataclysmFloorDistancesFrom(Plan, Plan.Exit);
	int32 Longest = 0;
	for (const int32 Away : ToTheExit)
	{
		Longest = FMath::Max(Longest, Away);
	}
	const int32 Least = FMath::CeilToInt(Longest * LeastShareOfTheLongestWalk);

	TArray<FIntPoint> FarEnough;
	TArray<FIntPoint> OutOfSight;
	for (int32 Index = 0; Index < ToTheExit.Num(); ++Index)
	{
		const FIntPoint Cell = Plan.CellAt(Index);
		if (ToTheExit[Index] < Least || !ProcessionOpenAllRound(Plan, Cell, MayBeShut))
		{
			continue;
		}
		FarEnough.Add(Cell);
		if (!UCataclysmFloorMap::LineOfSight(Plan, Plan.Entrance, Cell))
		{
			OutOfSight.Add(Cell);
		}
	}
	if (!OutOfSight.IsEmpty())
	{
		return OutOfSight[Stream.RandRange(0, OutOfSight.Num() - 1)];
	}

	const TArray<int32> FromTheEntrance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
	FIntPoint Furthest(-1, -1);
	int32 Most = -1;
	for (const FIntPoint& Cell : FarEnough)
	{
		const int32 Away = FromTheEntrance[Plan.IndexOf(Cell)];
		if (Away > Most)
		{
			Most = Away;
			Furthest = Cell;
		}
	}
	return Furthest;
}

FVector2D ACataclysmFunerealProcession::PlaceBesideTheCoffin(int32 Slot, int32 Standing)
{
	// ONE LEFT CARRIES IT ALONE, ON ITS HEAD, FROM UNDER ITS MIDDLE. Two take the front of one pole and the back of the
	// other, and so on, so that whoever is left holds it as evenly as they can.
	if (Standing <= 1)
	{
		return FVector2D::ZeroVector;
	}
	static const FVector2D Places[Bearers] = {
		FVector2D(ProcessionRowCm, -ProcessionSideCm), FVector2D(-ProcessionRowCm, ProcessionSideCm),
		FVector2D(ProcessionRowCm, ProcessionSideCm),  FVector2D(-ProcessionRowCm, -ProcessionSideCm),
		FVector2D(0.0, -ProcessionSideCm),			   FVector2D(0.0, ProcessionSideCm)};
	return Places[FMath::Clamp(Slot, 0, Bearers - 1)];
}

// ---------------------------------------------------------------------------------------------------------------------
// The procession
// ---------------------------------------------------------------------------------------------------------------------

ACataclysmFunerealProcession::ACataclysmFunerealProcession()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;
	CoffinLook = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoffinLook"));
	CoffinLook->SetupAttachment(Root);
	CoffinLook->SetMobility(EComponentMobility::Movable);
	CoffinLook->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoffinLook->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	StandInMesh = Cube.Succeeded() ? Cube.Object : nullptr;
}

void ACataclysmFunerealProcession::Begin(const TArray<FVector>& InWay, const TArray<ACataclysmEnemyCharacter*>& InBearers,
										 ACataclysmProcessionCoffinCharacter* InCoffin, float AlongCm,
										 const TSet<FIntPoint>& InMayBeShut, const ACataclysmDungeonFloor* InFloor)
{
	Way.Set(InWay, InMayBeShut, InFloor);
	Along = FMath::Clamp(AlongCm, 0.0f, Way.LengthCm());
	Ground = Way.At(Along);
	const FVector Ahead = Way.At(Along + ProcessionAheadCm) - Ground;
	Yaw = Ahead.IsNearlyZero() ? 0.0f : static_cast<float>(Ahead.Rotation().Yaw);
	Coffin = InCoffin;

	BodyScale = UCataclysmEnemyRarity::BodyScaleForStep(UCataclysmEnemyRarity::LoadEnemyRarityTable(), BearersRung);
	for (int32 Index = 0; Index < Bearers; ++Index)
	{
		ACataclysmEnemyCharacter* Bearer = InBearers.IsValidIndex(Index) ? InBearers[Index] : nullptr;
		TheSix[Index] = Bearer;
		bStood[Index] = IsValid(Bearer);
		if (Bearer)
		{
			Bearer->bIsAPoleBearer = true;
			CallToItsPlace(*Bearer);
			BodyHeightCm = 2.0f
				* (Bearer->GetCapsuleComponent() ? Bearer->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f);
		}
	}
	const TArray<ACataclysmEnemyCharacter*> There = Standing();
	for (int32 Slot = 0; Slot < There.Num(); ++Slot)
	{
		PutInItsPlace(*There[Slot], Slot, There.Num());
	}

	UStaticMesh* Whole = Cast<UStaticMesh>(FSoftObjectPath(WholeCoffinPath).TryLoad());
	CoffinLook->SetStaticMesh(Whole ? Whole : StandInMesh.Get());
	CoffinLook->SetRelativeScale3D(Whole ? FVector(BodyScale)
										 : ProcessionStandInCm * BodyScale / ACataclysmCharacterBase::BasicShapeSize);

	Phase = ECataclysmProcessionPhase::Carrying;
	SecondsInPhase = QuietSeconds = HeldSeconds = 0.0f;
	LiftCm = There.IsEmpty() ? 0.0f : CarriedAtCm();
	if (There.IsEmpty())
	{
		SetPhase(ECataclysmProcessionPhase::CoffinAlone);
	}
	DrawTheCoffin(0.0f);
}

void ACataclysmFunerealProcession::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Step(DeltaSeconds);
}

void ACataclysmFunerealProcession::Step(float Seconds)
{
	if (Way.IsEmpty() || Seconds <= 0.0f)
	{
		return;
	}
	SecondsInPhase += Seconds;
	SeeWhoFell();
	switch (Phase)
	{
	case ECataclysmProcessionPhase::Carrying:
		StepCarrying(Seconds);
		break;
	case ECataclysmProcessionPhase::Fighting:
		StepFighting(Seconds);
		break;
	case ECataclysmProcessionPhase::Returning:
		StepReturning(Seconds);
		break;
	case ECataclysmProcessionPhase::CoffinAlone:
		if (!Coffin.IsValid() || UCataclysmSkillEffects::IsDead(Coffin.Get()))
		{
			SetPhase(ECataclysmProcessionPhase::Broken);
		}
		break;
	default:
		break;
	}
	DrawTheCoffin(Seconds);
}

void ACataclysmFunerealProcession::TakeAway()
{
	for (ACataclysmEnemyCharacter* Bearer : Standing())
	{
		Bearer->Destroy();
	}
	if (Coffin.IsValid())
	{
		Coffin->Destroy();
	}
	Destroy();
}

TArray<ACataclysmEnemyCharacter*> ACataclysmFunerealProcession::Standing() const
{
	TArray<ACataclysmEnemyCharacter*> There;
	for (int32 Index = 0; Index < Bearers; ++Index)
	{
		if (ACataclysmEnemyCharacter* Bearer = BearerAt(Index))
		{
			There.Add(Bearer);
		}
	}
	return There;
}

ACataclysmEnemyCharacter* ACataclysmFunerealProcession::BearerAt(int32 Index) const
{
	ACataclysmEnemyCharacter* Bearer = Index >= 0 && Index < Bearers ? TheSix[Index].Get() : nullptr;
	// ONE THE PLAYER HAS TAKEN FOR THEIR OWN IS A BEARER NO LONGER, as a taken Plaguebearer is none.
	return IsValid(Bearer) && !UCataclysmSkillEffects::IsDead(Bearer)
			&& Bearer->GetGenericTeamId() == UCataclysmTeams::IdFor(ECataclysmTeam::Monsters)
		? Bearer : nullptr;
}

int32 ACataclysmFunerealProcession::BearersStanding() const
{
	return Phase == ECataclysmProcessionPhase::Left ? LeftStanding : Standing().Num();
}

int32 ACataclysmFunerealProcession::PlaceOfBearer(const AActor* Who) const
{
	for (int32 Index = 0; Index < Bearers; ++Index)
	{
		if (Who && TheSix[Index].Get(/*bEvenIfPendingKill=*/true) == Who)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

float ACataclysmFunerealProcession::BearersHealthShare(int32 Index) const
{
	return ProcessionHealthShare(BearerAt(Index));
}

float ACataclysmFunerealProcession::CoffinsHealthShare() const
{
	return ProcessionHealthShare(Coffin.Get());
}

bool ACataclysmFunerealProcession::IsTheWayShut() const
{
	return Way.IsShutBetween(Along, Along + ProcessionFrontCm * BodyScale);
}

bool ACataclysmFunerealProcession::HasAWayToGo() const
{
	return Phase == ECataclysmProcessionPhase::Carrying || Phase == ECataclysmProcessionPhase::Fighting
		|| Phase == ECataclysmProcessionPhase::Returning;
}

TSet<FIntPoint> ACataclysmFunerealProcession::CellsStillToWalk() const
{
	return HasAWayToGo() ? Way.CellsBetween(Along, Way.LengthCm()) : TSet<FIntPoint>();
}

float ACataclysmFunerealProcession::NearestToTheirWayCm(const FVector& Where) const
{
	return HasAWayToGo() ? Way.NearestCm(Where, Along) : TNumericLimits<float>::Max();
}

FVector ACataclysmFunerealProcession::SlotAt(const FVector& Middle, float Facing, int32 Slot, int32 Standing) const
{
	return Middle + FRotator(0.0f, Facing, 0.0f).RotateVector(FVector(PlaceBesideTheCoffin(Slot, Standing) * BodyScale, 0.0));
}

void ACataclysmFunerealProcession::SetPhase(ECataclysmProcessionPhase NewPhase)
{
	LeftStanding = Standing().Num();
	Phase = NewPhase;
	SecondsInPhase = QuietSeconds = HeldSeconds = 0.0f;
	UE_LOG(LogCataclysm, Log, TEXT("Funereal Procession: %s; %d of %d bearers stand, %.0f of %.0f m walked"),
		   *UEnum::GetValueAsString(NewPhase), BearersStanding(), Bearers, Along / 100.0f, Way.LengthCm() / 100.0f);

	if (NewPhase == ECataclysmProcessionPhase::CoffinAlone && Coffin.IsValid())
	{
		Coffin->LayBare();
	}
	else if (NewPhase == ECataclysmProcessionPhase::Broken)
	{
		// THE BROKEN ONE LIES THERE UNTIL THE FLOOR IS LEFT. Without its model the stand-in is gone.
		UStaticMesh* BrokenOne = Cast<UStaticMesh>(FSoftObjectPath(BrokenCoffinPath).TryLoad());
		CoffinLook->SetStaticMesh(BrokenOne);
	}
	else if (NewPhase == ECataclysmProcessionPhase::Left)
	{
		for (ACataclysmEnemyCharacter* Bearer : Standing())
		{
			Bearer->Destroy();
		}
		if (Coffin.IsValid())
		{
			Coffin->Destroy();
		}
		CoffinLook->SetVisibility(false);
	}
}

void ACataclysmFunerealProcession::SeeWhoFell()
{
	bool bOneFell = false;
	bool bOneThatWaitedFell = false;
	for (int32 Index = 0; Index < Bearers; ++Index)
	{
		if (bStood[Index] && !BearerAt(Index))
		{
			bStood[Index] = false;
			bOneFell = true;
			const ACataclysmEnemyCharacter* Fallen = TheSix[Index].Get(/*bEvenIfPendingKill=*/true);
			bOneThatWaitedFell |= Fallen && Fallen->bBearsTheCoffin;
		}
	}
	if (!bOneFell)
	{
		return;
	}
	if (BearersStanding() == 0)
	{
		SetPhase(ECataclysmProcessionPhase::CoffinAlone);
	}
	else if (Phase == ECataclysmProcessionPhase::Carrying || Phase == ECataclysmProcessionPhase::Returning)
	{
		BeginTheFight();
	}
	else if (Phase == ECataclysmProcessionPhase::Fighting && bOneThatWaitedFell && SecondsInPhase > FirstBlowsSeconds)
	{
		// ONE THAT DIED OF THE BLOW CALLS THE OTHERS AS ONE THAT LIVED THROUGH IT DOES.
		SendTheOthersToFight();
	}
}

void ACataclysmFunerealProcession::SendTheOthersToFight()
{
	for (ACataclysmEnemyCharacter* Bearer : Standing())
	{
		if (Bearer->bBearsTheCoffin)
		{
			SendToFight(*Bearer);
		}
	}
	QuietSeconds = 0.0f;
}

void ACataclysmFunerealProcession::CallToItsPlace(ACataclysmEnemyCharacter& Bearer)
{
	Bearer.bBearsTheCoffin = true;
	Bearer.bStruckAsABearer = false;
	Bearer.CoffinPlace = Bearer.GetActorLocation();
	Bearer.SetCoffinWalkSpeed(ProcessionBackCmPerSecond);
	Bearer.RefreshPassThroughBody();
}

void ACataclysmFunerealProcession::SendToFight(ACataclysmEnemyCharacter& Bearer)
{
	Bearer.bBearsTheCoffin = false;
	Bearer.SetCoffinWalkSpeed(0.0f);
	Bearer.RefreshPassThroughBody();
}

void ACataclysmFunerealProcession::PutInItsPlace(ACataclysmEnemyCharacter& Bearer, int32 Slot, int32 Standing) const
{
	const float HalfHeight =
		Bearer.GetCapsuleComponent() ? Bearer.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	const FVector There = SlotAt(Ground, Yaw, Slot, Standing) + FVector(0.0, 0.0, HalfHeight);
	Bearer.SetActorLocationAndRotation(There, FRotator(0.0f, Yaw, 0.0f));
	Bearer.CoffinPlace = There;
}

void ACataclysmFunerealProcession::BeginTheFight()
{
	// THE STRUCK ONE AND THE TWO NEAREST IT FIGHT; the others stay beside the coffin.
	TArray<ACataclysmEnemyCharacter*> There = Standing();
	FVector At = Ground;
	for (const ACataclysmEnemyCharacter* Bearer : There)
	{
		if (Bearer->bStruckAsABearer)
		{
			At = Bearer->GetActorLocation();
			break;
		}
	}
	There.StableSort([&At](const ACataclysmEnemyCharacter& One, const ACataclysmEnemyCharacter& Two)
	{
		return FVector::DistSquared2D(One.GetActorLocation(), At) < FVector::DistSquared2D(Two.GetActorLocation(), At);
	});
	for (int32 Index = 0; Index < There.Num(); ++Index)
	{
		There[Index]->bStruckAsABearer = false;
		if (Index < FightFirst)
		{
			SendToFight(*There[Index]);
		}
		else
		{
			There[Index]->CoffinPlace = There[Index]->GetActorLocation();
		}
	}
	SetPhase(ECataclysmProcessionPhase::Fighting);
}

void ACataclysmFunerealProcession::StepCarrying(float Seconds)
{
	const TArray<ACataclysmEnemyCharacter*> There = Standing();
	if (There.ContainsByPredicate([](const ACataclysmEnemyCharacter* Bearer) { return Bearer->bStruckAsABearer; }))
	{
		BeginTheFight();
		return;
	}

	// ON ONLY WHILE EVERY BEARER IS WHERE IT SHOULD BE. One that something holds up is put in its place after three seconds,
	// so nothing on a floor can stop them for good BUT A SECTION'S BARRIER THAT IS SHUT: they stand before it until it opens.
	const bool bShut = IsTheWayShut();
	float Behind = 0.0f;
	for (int32 Slot = 0; Slot < There.Num(); ++Slot)
	{
		Behind = FMath::Max(Behind, static_cast<float>(FVector::Dist2D(There[Slot]->GetActorLocation(),
																	   SlotAt(Ground, Yaw, Slot, There.Num()))));
	}
	if (Behind <= ProcessionBehindCm)
	{
		HeldSeconds = 0.0f;
		Along = FMath::Min(Along + (bShut ? 0.0f : WalkCmPerSecond * Seconds), Way.LengthCm());
		Ground = Way.At(Along);
	}
	else
	{
		HeldSeconds += Seconds;
		if (HeldSeconds >= ProcessionPutsInPlaceAfterSeconds)
		{
			HeldSeconds = 0.0f;
			UE_LOG(LogCataclysm, Log, TEXT("Funereal Procession: a bearer was %.1f m behind and is put in its place"),
				   Behind / 100.0f);
			for (int32 Slot = 0; Slot < There.Num(); ++Slot)
			{
				PutInItsPlace(*There[Slot], Slot, There.Num());
			}
		}
	}
	if (Along >= Way.LengthCm())
	{
		SetPhase(ECataclysmProcessionPhase::Left);
		return;
	}

	const FVector Ahead = Way.At(Along + ProcessionAheadCm);
	if (!(Ahead - Ground).IsNearlyZero(1.0))
	{
		Yaw = FMath::FixedTurn(Yaw, static_cast<float>((Ahead - Ground).Rotation().Yaw),
							   ProcessionTurnDegreesPerSecond * Seconds);
	}
	// EACH GOES TO WHERE ITS PLACE WILL BE once the coffin has gone that far, turned as far as it turns in that time. Aimed
	// along the coffin's present direction they fell behind at every corner, and the coffin stood until they were put in their
	// places (2026-12-23). While the coffin waits for them they go to their places beside it.
	const bool bGoesOn = !bShut && Behind <= ProcessionBehindCm;
	const FVector Middle = bGoesOn ? Ahead : Ground;
	const FVector Beyond = Way.At(Along + (bGoesOn ? 2.0f : 1.0f) * ProcessionAheadCm);
	const float YawThen = (Beyond - Middle).IsNearlyZero(1.0)
		? Yaw
		: FMath::FixedTurn(Yaw, static_cast<float>((Beyond - Middle).Rotation().Yaw),
						   ProcessionTurnDegreesPerSecond * ProcessionAheadCm / WalkCmPerSecond);
	for (int32 Slot = 0; Slot < There.Num(); ++Slot)
	{
		ACataclysmEnemyCharacter& Bearer = *There[Slot];
		const FVector Goal = SlotAt(Middle, YawThen, Slot, There.Num());
		Bearer.CoffinPlace = FVector(Goal.X, Goal.Y, Bearer.GetActorLocation().Z);
		Bearer.SetCoffinWalkSpeed(WalkCmPerSecond
								  * FMath::Clamp(static_cast<float>(FVector::Dist2D(Bearer.GetActorLocation(), Goal))
													 / ProcessionAheadCm,
												 0.1f, ProcessionMostTimesAsFast));
	}
}

void ACataclysmFunerealProcession::StepFighting(float Seconds)
{
	const TArray<ACataclysmEnemyCharacter*> There = Standing();
	bool bOneFights = false;
	bool bCalled = false;
	bool bHasSomebody = false;
	for (ACataclysmEnemyCharacter* Bearer : There)
	{
		bOneFights |= !Bearer->bBearsTheCoffin;
		bCalled |= Bearer->bBearsTheCoffin && Bearer->bStruckAsABearer && SecondsInPhase > FirstBlowsSeconds;
		Bearer->bStruckAsABearer = false;
		const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Bearer->GetController());
		bHasSomebody |= Brain && IsValid(Brain->CurrentTarget) && !UCataclysmSkillEffects::IsDead(Brain->CurrentTarget);
	}
	if (!bOneFights || bCalled)
	{
		SendTheOthersToFight();
		return;
	}

	QuietSeconds = bHasSomebody ? 0.0f : QuietSeconds + Seconds;
	if (QuietSeconds >= LiftsAfterSeconds)
	{
		for (ACataclysmEnemyCharacter* Bearer : There)
		{
			CallToItsPlace(*Bearer);
		}
		SetPhase(ECataclysmProcessionPhase::Returning);
	}
}

void ACataclysmFunerealProcession::StepReturning(float Seconds)
{
	const TArray<ACataclysmEnemyCharacter*> There = Standing();
	if (There.ContainsByPredicate([](const ACataclysmEnemyCharacter* Bearer) { return Bearer->bStruckAsABearer; }))
	{
		BeginTheFight();
		return;
	}
	bool bAllThere = true;
	for (int32 Slot = 0; Slot < There.Num(); ++Slot)
	{
		const FVector Place = SlotAt(Ground, Yaw, Slot, There.Num());
		There[Slot]->CoffinPlace = FVector(Place.X, Place.Y, There[Slot]->GetActorLocation().Z);
		bAllThere &= FVector::Dist2D(There[Slot]->GetActorLocation(), Place) <= ProcessionBehindCm;
	}
	if (bAllThere || SecondsInPhase >= ProcessionBackAtMostSeconds)
	{
		for (int32 Slot = 0; Slot < There.Num() && !bAllThere; ++Slot)
		{
			PutInItsPlace(*There[Slot], Slot, There.Num());
		}
		SetPhase(ECataclysmProcessionPhase::Carrying);
	}
}

float ACataclysmFunerealProcession::LowestOf(const UStaticMesh& Model)
{
	// WITHOUT THE ROOM ROUND IT: the models of the skills' looks, and the coffin with them, have some metres added to their box on every
	// side, so that they are drawn at the edge of the screen. Read with it, the coffin hung 12 metres in the air when it was set down.
	return static_cast<float>(Model.GetBoundingBox().Min.Z + Model.GetNegativeBoundsExtension().Z);
}

float ACataclysmFunerealProcession::CarriedAtCm() const
{
	const UStaticMesh* Drawn = CoffinLook->GetStaticMesh();
	if (!Drawn || Standing().Num() <= 1)
	{
		return BodyHeightCm;
	}
	// THE MODEL'S NOUGHT IS THE MIDDLE OF ITS POLES, which is where the hands are.
	return BodyHeightCm * ProcessionHandShare
		+ LowestOf(*Drawn) * static_cast<float>(CoffinLook->GetRelativeScale3D().Z);
}

void ACataclysmFunerealProcession::DrawTheCoffin(float Seconds)
{
	const float Wanted = Phase == ECataclysmProcessionPhase::Carrying ? CarriedAtCm() : 0.0f;
	LiftCm = FMath::FInterpConstantTo(LiftCm, Wanted, Seconds, BodyHeightCm / ProcessionLiftSeconds);
	SetActorLocationAndRotation(Ground, FRotator(0.0f, Yaw, 0.0f));
	if (const UStaticMesh* Drawn = CoffinLook->GetStaticMesh())
	{
		// ITS LOWEST POINT AT THAT HEIGHT, wherever the model's own middle is.
		CoffinLook->SetRelativeLocation(
			FVector(0.0, 0.0, LiftCm - LowestOf(*Drawn) * CoffinLook->GetRelativeScale3D().Z));
	}
	if (Coffin.IsValid() && Phase != ECataclysmProcessionPhase::CoffinAlone && Phase != ECataclysmProcessionPhase::Broken)
	{
		Coffin->SetActorLocation(Ground + FVector(0.0, 0.0, Coffin->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	}
}
