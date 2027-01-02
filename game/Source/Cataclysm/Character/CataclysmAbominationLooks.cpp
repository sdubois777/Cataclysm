// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmAbominationLooks.h"

#include "AbilitySystem/CataclysmDeathBelow.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Character/CataclysmAbominationBody.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

namespace CataclysmAbominationLooksFile
{
	using Looks = FCataclysmAbominationLooks;

	const FName Rock(TEXT("War"));
	/** Plates with slabs that stay under the knee (a ground row of its own); plates alone; a shallow trench for furrows; and cracks that run a whole way. */
	const TCHAR* const Slabs = TEXT("Abomination_Falls");
	const TCHAR* const Plates = TEXT("War_Warhammer_Special");
	const TCHAR* const Furrow = TEXT("War_Greatsword_Special");
	const TCHAR* const Crack = TEXT("War_Spear_Ultimate");

	void Play(const ACataclysmAbominationBodyCharacter& Boss, const TCHAR* What, const FVector& At, float RadiusCm, double Yaw)
	{
		FCataclysmEnemyVisuals::PlayStrike(Boss, What, At, RadiusCm, nullptr, Looks::Owner, static_cast<float>(Yaw));
	}

	FVector Floor(const AActor& Of, const FVector& At)
	{
		return CataclysmEffectPlacement::OnTheFloor(&Of, At);
	}

	float HeightOf(const ACataclysmAbominationBodyCharacter& Boss)
	{
		return FCataclysmAbominationMoves::HeightCm * Boss.GetItsSize();
	}
}

TArray<FString> FCataclysmAbominationLooks::Files()
{
	using namespace CataclysmAbominationLooksFile;
	TArray<FString> Out = FCataclysmEnemyVisuals::FilesOf(Owner);
	for (const TCHAR* One : {Thread, Pulls, Runs, Flies, FCataclysmAbominationMoves::ThrownPath})
	{
		Out.Add(One);
	}
	for (const TCHAR* Ground : {Slabs, Plates, Furrow, Crack})
	{
		Out.Append(ACataclysmGroundLook::FilesOf(Ground));
	}
	Out.Append(FCataclysmDeathSigns::FilesOf({ECataclysmDeathSign::DeadArm, ECataclysmDeathSign::DeadHand}));
	return Out;
}

void FCataclysmAbominationLooks::DragAcross(FBoss& Boss, const FVector& From, double Yaw, float RadiusCm, bool bFromTheLeft)
{
	using namespace CataclysmAbominationLooksFile;
	const FVector At = Floor(Boss, From);
	Play(Boss, bFromTheLeft ? SweepLeft : Sweep, At, RadiusCm, Yaw);
	// TWO ROWS, torn here and there: several limbs drag, and none of them all the way. From its right edge round to its left.
	static const FCataclysmRingPiece Outer[] = {{10.0f, 34.0f}, {56.0f, 52.0f}, {121.0f, 30.0f}};
	static const FCataclysmRingPiece Inner[] = {{28.0f, 30.0f}, {84.0f, 46.0f}};
	FCataclysmTornRing Ring;
	Ring.FacingDegrees = static_cast<float>(Yaw) + 80.0f;
	Ring.RunsSeconds = bFromTheLeft ? 0.0f : 0.4f;
	Ring.Seconds = 1.6f;
	Ring.Pieces = Outer;
	Ring.RadiusCm = RadiusCm * 0.82f;
	Ring.HalfWidthCm = 34.0f;
	ACataclysmGroundLook::TearARing(Boss, Furrow, At, Ring, Rock);
	Ring.Pieces = Inner;
	Ring.RadiusCm = RadiusCm * 0.56f;
	Ring.HalfWidthCm = 26.0f;
	ACataclysmGroundLook::TearARing(Boss, Furrow, At, Ring, Rock);
}

void FCataclysmAbominationLooks::FallOn(FBoss& Boss, const FVector& Feet, double Yaw, float RadiusCm, bool bCrushes)
{
	using namespace CataclysmAbominationLooksFile;
	const FVector At = Floor(Boss, Feet);
	Play(Boss, bCrushes ? Harvest : Fall, At, RadiusCm, Yaw);
	// WHERE ITS BODY LIES and somewhat round it. How far the blow strikes is said by its warning and its dust.
	constexpr float BreaksCm = 380.0f;
	ACataclysmGroundLook::OpenForAWhile(Boss, Slabs, At, BreaksCm, Rock, 2.0f, static_cast<float>(Yaw));
	ACataclysmGroundLook::ThrowUpChips(Boss, Plates, At, BreaksCm, 24, 1.8f, Rock);
}

void FCataclysmAbominationLooks::DrawIn(FBoss& Boss, const AActor& One)
{
	using namespace CataclysmAbominationLooksFile;
	const FVector At = One.GetActorLocation();
	// TURNED AWAY FROM IT: what the body falls into flies backward, which is into the hole.
	Play(Boss, Eaten, At, 0.0f, (At - Boss.GetActorLocation()).Rotation().Yaw);
}

void FCataclysmAbominationLooks::TearOut(FBoss& Boss, const FVector& At)
{
	using namespace CataclysmAbominationLooksFile;
	Play(Boss, Tear, At, HeightOf(Boss), Boss.GetActorRotation().Yaw);
}

void FCataclysmAbominationLooks::BurstAt(FBoss& Boss, const FVector& Where, float RadiusCm)
{
	using namespace CataclysmAbominationLooksFile;
	Play(Boss, Burst, Floor(Boss, Where), RadiusCm, FMath::FRandRange(0.0, 360.0));
}

void FCataclysmAbominationLooks::PutTheArmIn(FBoss& Boss, const FVector& Where)
{
	using namespace CataclysmAbominationLooksFile;
	constexpr float HoleCm = 150.0f;
	const FVector At = Floor(Boss, Where);
	Play(Boss, ArmIn, At, HoleCm, Boss.GetActorRotation().Yaw);
	ACataclysmGroundLook::OpenForAWhile(Boss, Plates, At, HoleCm, Rock, 1.2f);
}

void FCataclysmAbominationLooks::HandsBreakOut(FBoss& Boss, const FVector& From, const FVector& To, float HalfWidthCm, float OverSeconds)
{
	const FVector Side = FVector::CrossProduct(FVector::UpVector, (To - From).GetSafeNormal2D()) * HalfWidthCm * 0.55;
	// LOWER THAN THE PLAYER'S OWN (68 cm): the one they reach for stands among them and has to be seen over them.
	constexpr float HighCm = 48.0f;
	FCataclysmDeathBelow::ArmsPassOn(Boss, From + Side, To + Side, OverSeconds, HighCm);
	FCataclysmDeathBelow::ArmsPassOn(Boss, From - Side, To - Side, OverSeconds, HighCm);
}

void FCataclysmAbominationLooks::HoldTheLegs(FBoss& Boss, const ACharacter& Caught)
{
	if (ACataclysmModelLook* const Hands = FCataclysmDeathBelow::HandsRoundTheLegs(Boss, Caught))
	{
		FTimerHandle Opens;
		Hands->GetWorldTimerManager().SetTimer(Opens, Hands, &ACataclysmModelLook::Close, HoldsTheLegsSeconds, /*bLoop=*/false);
	}
}

void FCataclysmAbominationLooks::BeatTheGround(FBoss& Boss, const FVector& Where, double Yaw, int32 Blow)
{
	using namespace CataclysmAbominationLooksFile;
	const FVector At = Floor(Boss, Where);
	Play(Boss, Steps, At, 300.0f, Yaw);
	ACataclysmGroundLook::ThrowUpChips(Boss, Plates, At, 260.0f, 16, 1.6f, Rock);
	// FANNED OVER THE YARD, unlike in length, and each blow's between those of the one before, which are still shutting.
	static constexpr double LongCm[] = {820.0, 560.0, 700.0, 500.0, 640.0};
	FCataclysmTornLine How;
	How.SlabTimes = 0.0f;
	How.RunsCmASecond = 2600.0f;
	for (int32 Index = 0; Index < CracksABlow; ++Index)
	{
		const double Turned = -57.0 + 32.0 * Index + (Blow % 2 ? 16.0 : 0.0) + FMath::FRandRange(-5.0, 5.0);
		const FVector Way = FRotator(0.0, Yaw + Turned, 0.0).Vector();
		ACataclysmGroundLook::OpenALine(Boss, Crack, At + Way * 90.0, At + Way * LongCm[(Index + Blow) % UE_ARRAY_COUNT(LongCm)], 60.0f, Rock, 1.9f, How);
	}
}

void FCataclysmAbominationLooks::ShedEarth(FBoss& Boss)
{
	using namespace CataclysmAbominationLooksFile;
	Play(Boss, Sheds, Floor(Boss, Boss.GetActorLocation()), HeightOf(Boss), Boss.GetActorRotation().Yaw);
}

void FCataclysmAbominationLooks::Roar(FBoss& Boss)
{
	using namespace CataclysmAbominationLooksFile;
	Play(Boss, Roars, Floor(Boss, Boss.GetActorLocation()), HeightOf(Boss), Boss.GetActorRotation().Yaw);
}

void FCataclysmAbominationLooks::BreakDown(FBoss& Boss)
{
	using namespace CataclysmAbominationLooksFile;
	Play(Boss, Dies, Floor(Boss, Boss.GetActorLocation()), HeightOf(Boss), Boss.GetActorRotation().Yaw);
}

UNiagaraComponent* FCataclysmAbominationLooks::Begin(const AActor& For, const TCHAR* Path, const FVector& At, double Yaw, float Scale)
{
	UWorld* const World = For.GetWorld();
	UNiagaraSystem* const System = World ? FCataclysmReadyAssets::Get<UNiagaraSystem>(Path) : nullptr;
	// THE WORLD'S AND NOT ITS OWN, so that what it made outlives whoever ends it. Never refused for being off the screen: it may come into it.
	UNiagaraComponent* const Made = System
		? UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, System, At, FRotator(0.0, Yaw, 0.0), FVector(Scale), /*bAutoDestroy=*/true,
														 /*bAutoActivate=*/false, ENCPoolMethod::None, /*bPreCullCheck=*/false)
		: nullptr;
	if (!Made)
	{
		return nullptr;
	}
	Made->SetAllowScalability(false);
	if (float FloorZ = 0.0f; CataclysmEffectPlacement::FloorSurfaceUnder(World, At, FloorZ))
	{
		Made->SetVariableFloat(TEXT("Floor"), static_cast<float>(At.Z) - FloorZ);
	}
	Made->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings);
	Made->Activate(/*bReset=*/true);
	return Made;
}

void FCataclysmAbominationLooks::LetGo(TWeakObjectPtr<UNiagaraComponent>& Of)
{
	if (Of.IsValid())
	{
		Of->Deactivate();
	}
	Of.Reset();
}

void FCataclysmAbominationLooks::Move(const TWeakObjectPtr<UNiagaraComponent>& Of, const FVector& To)
{
	if (Of.IsValid())
	{
		Of->SetWorldLocation(To);
	}
}

void FCataclysmAbominationLooks::Span(const TWeakObjectPtr<UNiagaraComponent>& Of, const FVector& Hole, const FVector& Other)
{
	if (Of.IsValid())
	{
		const FVector Way = Other - Hole;
		Of->SetWorldLocationAndRotation(Hole, Way.Rotation());
		Of->SetWorldScale3D(FVector(FMath::Max(Way.Size(), 1.0) / ThreadCm));
	}
}

// ----------------------------------------------------------------------
// The corpses that come off it.
// ----------------------------------------------------------------------

ACataclysmAbominationCorpse::ACataclysmAbominationCorpse()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	RootComponent = Body;
}

ACataclysmAbominationCorpse* ACataclysmAbominationCorpse::Make(ACataclysmAbominationBodyCharacter& Boss, const FVector& From, const FVector& To, float OverSeconds,
															   float TurnsDegrees)
{
	UWorld* const World = Boss.GetWorld();
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.Owner = &Boss;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// IT LANDS AS IT WAS MODELLED, turned some way round: it turns over by whole turns only.
	const FRotator Lies(0.0, (To - From).Rotation().Yaw + FMath::FRandRange(-35.0, 35.0), 0.0);
	ACataclysmAbominationCorpse* const Made = World->SpawnActor<ACataclysmAbominationCorpse>(From, Lies, Parameters);
	if (!Made)
	{
		return nullptr;
	}
	// AS LARGE AS THE BODY IT WAS TORN OUT OF: a boss of 1.25 throws corpses of 1.25.
	const float Size = Boss.GetItsSize();
	Made->SetActorScale3D(FVector(Size));
	Made->Starts = From;
	Made->Ends = CataclysmEffectPlacement::OnTheFloor(&Boss, To);
	Made->Over = FMath::Max(OverSeconds, 0.05f);
	Made->Rests = Lies;
	Made->Turns = TurnsDegrees;
	if (UStaticMesh* const Model = FCataclysmReadyAssets::Get<UStaticMesh>(FCataclysmAbominationMoves::ThrownPath))
	{
		Made->Body->SetStaticMesh(Model);
		const FBoxSphereBounds Box = Model->GetBounds();
		Made->Ends.Z += (Box.BoxExtent.Z - Box.Origin.Z) * Size;
	}
	Made->RunsOff = FCataclysmAbominationLooks::Begin(*Made, FCataclysmAbominationLooks::Flies, From);
	return Made;
}

ACataclysmAbominationCorpse* ACataclysmAbominationCorpse::Throw(ACataclysmAbominationBodyCharacter& Boss, const FVector& From, const FVector& To, float OverSeconds)
{
	return Make(Boss, From, To, OverSeconds, 360.0f);
}

ACataclysmAbominationCorpse* ACataclysmAbominationCorpse::Drop(ACataclysmAbominationBodyCharacter& Boss, const FVector& From, const FVector& Aside)
{
	// THE FLOOR IT STANDS ON, and not asked for from where the corpse lets go: the search looks 3 m down, and the first ones come off higher up than that. They
	// were given the air as their floor and hung there, seen in the film of 2027-01-01.
	const FVector Lands(From.X + Aside.X, From.Y + Aside.Y, CataclysmEffectPlacement::OnTheFloor(&Boss, Boss.GetActorLocation()).Z);
	const double High = FMath::Max(From.Z - Lands.Z, 1.0);
	ACataclysmAbominationCorpse* const Made = Make(Boss, From, Lands, static_cast<float>(FMath::Sqrt(2.0 * High / FallsCmPerSecondSquared)), 0.0f);
	if (Made)
	{
		Made->LieWhereItFalls();
	}
	return Made;
}

void ACataclysmAbominationCorpse::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (!bLanded)
	{
		// THROWN SO THAT ITS FALL ENDS THERE at that moment.
		const double Share = FMath::Clamp(Age / Over, 0.0f, 1.0f);
		const double Seconds = Share * Over;
		const double Up = (Ends.Z - Starts.Z) / Over + 0.5 * FallsCmPerSecondSquared * Over;
		const FVector At(FMath::Lerp(Starts.X, Ends.X, Share), FMath::Lerp(Starts.Y, Ends.Y, Share),
						 Starts.Z + Up * Seconds - 0.5 * FallsCmPerSecondSquared * Seconds * Seconds);
		SetActorLocationAndRotation(At, Rests + FRotator(Turns * Share, 0.0, 0.0));
		FCataclysmAbominationLooks::Move(RunsOff, At);
		if (Share < 1.0)
		{
			return;
		}
		bLanded = true;
		Age = 0.0f;
		FCataclysmAbominationLooks::LetGo(RunsOff);
		if (!bLiesAfterwards || !Body->GetStaticMesh())
		{
			Destroy();
		}
		return;
	}
	if (Age >= LiesSeconds + SinksSeconds)
	{
		Destroy();
	}
	else if (Age > LiesSeconds)
	{
		SetActorLocation(Ends - FVector(0.0, 0.0, SinksCm * (Age - LiesSeconds) / SinksSeconds));
	}
}

void ACataclysmAbominationCorpse::EndPlay(const EEndPlayReason::Type Reason)
{
	FCataclysmAbominationLooks::LetGo(RunsOff);
	Super::EndPlay(Reason);
}
