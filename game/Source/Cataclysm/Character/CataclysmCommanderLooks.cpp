// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmCommanderLooks.h"
#include "AbilitySystem/CataclysmBodyPlaces.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmCommanderOrders.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "NiagaraComponent.h"

namespace CataclysmCommanderLooksFile
{
	using EMoment = ECataclysmEnemyMoment;

	constexpr float DownTheField = 180.0f;
	constexpr float FallsCmPerSecondPerSecond = 700.0f;
	constexpr float MapTurnsDegreesPerSecond = 160.0f;

	/** A model that stands by itself: nothing runs into it and it throws a shadow. */
	UStaticMeshComponent* Stand(ACataclysmCharacterBase& Commander, const TCHAR* Path)
	{
		UStaticMesh* const Model = FCataclysmReadyAssets::Get<UStaticMesh>(Path);
		if (!Model || !Commander.GetWorld())
		{
			return nullptr;
		}
		UStaticMeshComponent* const Made = NewObject<UStaticMeshComponent>(&Commander, NAME_None, RF_Transient);
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetStaticMesh(Model);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCanEverAffectNavigation(false);
		Made->SetUsingAbsoluteLocation(true);
		Made->SetUsingAbsoluteRotation(true);
		Made->SetUsingAbsoluteScale(true);
		Made->SetupAttachment(Commander.GetRootComponent());
		Made->RegisterComponent();
		return Made;
	}

	void TakeAway(TWeakObjectPtr<UStaticMeshComponent>& Model)
	{
		if (Model.IsValid())
		{
			Model->DestroyComponent();
		}
		Model.Reset();
	}
}

const TCHAR* const FCataclysmCommanderLooks::TornMapPath = TEXT("/Game/Models/SiegeCommander/SM_Commander_Map_Half.SM_Commander_Map_Half");

const TCHAR* FCataclysmCommanderLooks::PolePath(int32 Cloths)
{
	static const TCHAR* const Paths[] = {TEXT("/Game/Models/SiegeCommander/SM_Commander_Pole_1.SM_Commander_Pole_1"),
										 TEXT("/Game/Models/SiegeCommander/SM_Commander_Pole_2.SM_Commander_Pole_2"),
										 TEXT("/Game/Models/SiegeCommander/SM_Commander_Pole_3.SM_Commander_Pole_3")};
	return Paths[FMath::Clamp(Cloths, 1, 3) - 1];
}

TArray<FString> FCataclysmCommanderLooks::Files()
{
	return {PolePath(1), PolePath(2), PolePath(3), TornMapPath};
}

void FCataclysmCommanderLooks::FireTheSignal(const ACataclysmCharacterBase& Commander, const FVector& ToTheFloor)
{
	using namespace CataclysmCommanderLooksFile;
	FFlies Ball;
	Ball.From = FCataclysmBodyPlaces::On(Commander, ECataclysmBodyPlace::Muzzle).Location();
	Ball.To = ToTheFloor;
	Ball.ClimbsCm = SignalClimbsCm;
	Ball.Seconds = SignalFliesSeconds;
	Ball.bOpensAsSmoke = true;
	Ball.Effect = FCataclysmEnemyVisuals::PlayAt(Commander, TEXT("Signal"), EMoment::Flight, Ball.From, DownTheField, /*bEnded=*/true);
	Flying.Add(Ball);
}

void FCataclysmCommanderLooks::ShellFalls(const ACataclysmCharacterBase& Commander, const FVector& OnTheFloor)
{
	using namespace CataclysmCommanderLooksFile;
	FFlies Ball;
	Ball.From = OnTheFloor + FVector(ShellComesFromBehindCm, 0.0, ShellComesFromCm);
	Ball.To = OnTheFloor;
	Ball.Seconds = ShellIsSeenSeconds;
	Ball.Effect = FCataclysmEnemyVisuals::PlayAt(Commander, TEXT("Shell"), EMoment::Flight, Ball.From, DownTheField, /*bEnded=*/true);
	Flying.Add(Ball);
}

void FCataclysmCommanderLooks::ShellStrikes(const ACataclysmCharacterBase& Commander, const FVector& OnTheFloor)
{
	FCataclysmEnemyVisuals::PlayStrike(Commander, TEXT("Shell"), OnTheFloor, FCataclysmCommanderOrders::ShellRadiusCm, nullptr);
}

void FCataclysmCommanderLooks::LineSetsOut(const ACataclysmCharacterBase& Commander, const FVector& OnTheFloor)
{
	using namespace CataclysmCommanderLooksFile;
	LineEnds();
	BeforeTheLine = FCataclysmEnemyVisuals::PlayAt(Commander, TEXT("Line"), EMoment::Flight, OnTheFloor, DownTheField, /*bEnded=*/true);
}

void FCataclysmCommanderLooks::LineGoesOn(const FVector& OnTheFloor)
{
	if (BeforeTheLine.IsValid())
	{
		BeforeTheLine->SetWorldLocation(OnTheFloor);
	}
}

void FCataclysmCommanderLooks::LineEnds()
{
	FCataclysmEnemyVisuals::EndOne(BeforeTheLine);
}

void FCataclysmCommanderLooks::RaiseThePoles(ACataclysmCharacterBase& Commander, const FCataclysmCommanderGround& Ground, double FloorZ, int32 Strip, int32 Cloths)
{
	using namespace CataclysmCommanderLooksFile;
	int32 Number = 0;
	for (double X = Ground.High.X - FirstPoleCm; X > Ground.Low.X + 200.0; X -= PolesApartCm, ++Number)
	{
		FPole Pole;
		Pole.Foot = FVector(X, Ground.MiddleOf(Strip), FloorZ);
		Pole.Strip = Strip;
		// FROM HIS END TOWARD THE PLAYER'S, one after another.
		Pole.Age = -PolesFollowSeconds * static_cast<float>(Number);
		Pole.Model = Stand(Commander, PolePath(Cloths));
		if (Pole.Model.IsValid())
		{
			Pole.Model->SetWorldLocationAndRotation(Pole.Foot - FVector(0.0, 0.0, PoleHighCm), FRotator::ZeroRotator);
		}
		Poles.Add(Pole);
	}
}

void FCataclysmCommanderLooks::WeaponFires(const ACataclysmCharacterBase& Commander, const FCataclysmCommanderGround& Ground, double FloorZ)
{
	using namespace CataclysmCommanderLooksFile;
	const FVector Mouth(Ground.High.X + FCataclysmCommandersField::MuzzleBehindTheFieldCm, 0.5 * (Ground.Low.Y + Ground.High.Y), FloorZ + FCataclysmCommandersField::MuzzleHighCm);
	FCataclysmEnemyVisuals::PlayAt(Commander, TEXT("Weapon"), EMoment::LetGo, Mouth, DownTheField, /*bEnded=*/false);
}

void FCataclysmCommanderLooks::StripGoesUp(const ACataclysmCharacterBase& Commander, const FCataclysmCommanderGround& Ground, double FloorZ, int32 Strip)
{
	const double Long = (Ground.High.X - Ground.Low.X) / PiecesOfAStrip;
	for (int32 Piece = 0; Piece < PiecesOfAStrip; ++Piece)
	{
		Pieces.Add({FVector(Ground.High.X - Long * (Piece + 0.5), Ground.MiddleOf(Strip), FloorZ), PiecesFollowSeconds * static_cast<float>(Piece)});
	}
	for (int32 Index = Poles.Num() - 1; Index >= 0; --Index)
	{
		if (Poles[Index].Strip == Strip)
		{
			CataclysmCommanderLooksFile::TakeAway(Poles[Index].Model);
			Poles.RemoveAt(Index);
		}
	}
	// THE FIRST PIECE WITH THE BLOW ITSELF.
	Step(Commander, 0.0f);
}

void FCataclysmCommanderLooks::TearTheMap(ACataclysmCharacterBase& Commander)
{
	using namespace CataclysmCommanderLooksFile;
	TakeAway(HalfMap);
	HalfMap = Stand(Commander, TornMapPath);
	if (HalfMap.IsValid())
	{
		HalfMap->SetVisibility(false);
	}
	bMapIsTorn = false;
	HalfMapAge = 0.0f;
	HalfMapSpeed = 0.0f;
	HalfMapFallsTo = Commander.GetActorLocation().Z - Commander.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0;
}

void FCataclysmCommanderLooks::Step(const ACataclysmCharacterBase& Commander, float Seconds)
{
	using namespace CataclysmCommanderLooksFile;
	for (int32 Index = Flying.Num() - 1; Index >= 0; --Index)
	{
		FFlies& One = Flying[Index];
		One.Age += Seconds;
		const float Share = FMath::Clamp(One.Age / One.Seconds, 0.0f, 1.0f);
		if (One.Effect.IsValid())
		{
			One.Effect->SetWorldLocation(FMath::Lerp(One.From, One.To, static_cast<double>(Share)) + FVector(0.0, 0.0, 4.0 * One.ClimbsCm * Share * (1.0 - Share)));
		}
		if (Share >= 1.0f)
		{
			FCataclysmEnemyVisuals::EndOne(One.Effect);
			if (One.bOpensAsSmoke)
			{
				FCataclysmEnemyVisuals::PlayStrike(Commander, TEXT("Signal"), One.To, 0.0f, nullptr);
			}
			Flying.RemoveAt(Index);
		}
	}
	for (FPole& Pole : Poles)
	{
		Pole.Age += Seconds;
		if (Pole.Age >= 0.0f && !Pole.bSeen)
		{
			Pole.bSeen = true;
			FCataclysmEnemyVisuals::PlayStrike(Commander, TEXT("Cloths"), Pole.Foot, 0.0f, nullptr);
		}
		if (Pole.Model.IsValid())
		{
			// IT SHOOTS UP PAST ITS HEIGHT by a hand and settles back.
			const float Share = FMath::Clamp(Pole.Age / PoleRisesSeconds, 0.0f, 1.0f);
			const float Up = Share < 1.0f ? 1.06f * FMath::InterpEaseOut(0.0f, 1.0f, Share, 2.5f)
										  : 1.0f + 0.06f * FMath::Max(1.0f - (Pole.Age - PoleRisesSeconds) / 0.12f, 0.0f);
			Pole.Model->SetWorldLocation(Pole.Foot - FVector(0.0, 0.0, PoleHighCm * (1.0f - Up)));
		}
	}
	for (int32 Index = Pieces.Num() - 1; Index >= 0; --Index)
	{
		Pieces[Index].InSeconds -= Seconds;
		if (Pieces[Index].InSeconds <= 0.0f)
		{
			FCataclysmEnemyVisuals::PlayAt(Commander, TEXT("Strip"), EMoment::Strike, Pieces[Index].At, 0.0f, /*bEnded=*/false);
			Pieces.RemoveAt(Index);
		}
	}
	if (!bMapIsTorn)
	{
		HalfMapAge += Seconds;
		if (!bHasTakenTheMap && HalfMapAge >= MapIsTakenSeconds)
		{
			bHasTakenTheMap = true;
			if (HalfMap.IsValid())
			{
				HalfMap->SetVisibility(true);
			}
		}
		if (HalfMapAge >= MapTearsSeconds)
		{
			bMapIsTorn = true;
			FCataclysmEnemyVisuals::PlayOnTheBody(Commander, TEXT("Map"), EMoment::LetGo);
		}
	}
	else if (HalfMap.IsValid())
	{
		HalfMapAge += Seconds;
	}
	if (HalfMap.IsValid())
	{
		const FTransform Was = HalfMap->GetComponentTransform();
		if (HalfMapAge < MapIsHeldSeconds)
		{
			const FCataclysmBodyPoint Hand = FCataclysmBodyPlaces::On(Commander, ECataclysmBodyPlace::LeftPalm);
			HalfMap->SetWorldLocationAndRotation(Hand.Location(), FRotator(0.0f, static_cast<float>(Commander.GetActorRotation().Yaw), 0.0f));
		}
		else if (Was.GetLocation().Z > HalfMapFallsTo)
		{
			HalfMapSpeed = FMath::Min(HalfMapSpeed + FallsCmPerSecondPerSecond * Seconds, 260.0f);
			const double Z = FMath::Max(Was.GetLocation().Z - HalfMapSpeed * Seconds, HalfMapFallsTo);
			HalfMap->SetWorldLocationAndRotation(FVector(Was.GetLocation().X, Was.GetLocation().Y, Z), (Was.Rotator() + FRotator(0.0f, MapTurnsDegreesPerSecond * Seconds, 0.0f)));
		}
	}
}

void FCataclysmCommanderLooks::End()
{
	for (FFlies& One : Flying)
	{
		FCataclysmEnemyVisuals::EndOne(One.Effect);
	}
	Flying.Reset();
	for (FPole& Pole : Poles)
	{
		CataclysmCommanderLooksFile::TakeAway(Pole.Model);
	}
	Poles.Reset();
	Pieces.Reset();
	LineEnds();
	// IT WOULD HANG IN THE AIR where he let go of it: nothing of his moves after his death.
	CataclysmCommanderLooksFile::TakeAway(HalfMap);
	bMapIsTorn = true;
}

int32 FCataclysmCommanderLooks::PolesStanding(int32 Strip) const
{
	return Poles.FilterByPredicate([Strip](const FPole& Pole) { return Pole.Strip == Strip; }).Num();
}
