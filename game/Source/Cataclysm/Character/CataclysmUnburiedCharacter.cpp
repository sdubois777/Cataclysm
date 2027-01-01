// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmUnburiedCharacter.h"

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

// A BLOW ALL ROUND ITS OWN BODY.
const TCHAR* ACataclysmUnburiedCharacter::ComesUpTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");
// THE CATAPULT STONE'S: War's plain rock, broken into plates.
const TCHAR* ACataclysmUnburiedCharacter::StruckGround = TEXT("War_Warhammer_Special");
const TCHAR* ACataclysmUnburiedCharacter::EarthPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Earth.NS_Death_Earth");
const TCHAR* ACataclysmUnburiedCharacter::CrumbsPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Crumbs.NS_Death_Crumbs");

const TCHAR* const ACataclysmUnburiedsEarth::ModelPath = TEXT("/Game/Creatures/Unburied/Heap/SK_UnburiedHeap.SK_UnburiedHeap");
const TCHAR* const ACataclysmUnburiedsEarth::RunPath = TEXT("/Game/Creatures/Unburied/Heap/Clips/Run.Run");
const TCHAR* const ACataclysmUnburiedsEarth::DivePath = TEXT("/Game/Creatures/Unburied/Heap/Clips/Dive.Dive");
const TCHAR* const ACataclysmUnburiedsEarth::DeepPath = TEXT("/Game/Creatures/Unburied/Heap/Clips/Deep.Deep");
const TCHAR* const ACataclysmUnburiedsEarth::RisePath = TEXT("/Game/Creatures/Unburied/Heap/Clips/Rise.Rise");
const TCHAR* const ACataclysmUnburiedsEarth::OpenPath = TEXT("/Game/Creatures/Unburied/Heap/Clips/Open.Open");

ACataclysmUnburiedsEarth::ACataclysmUnburiedsEarth()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Floor")));
	Model = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Model"));
	Model->SetupAttachment(RootComponent);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// AS EVERY BODY OF OURS: made looking along plus Y.
	Model->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
}

bool ACataclysmUnburiedsEarth::Dress(USkeletalMeshComponent& Mesh)
{
	if (USkeletalMesh* Its = Mesh.GetSkeletalMeshAsset() ? nullptr : FCataclysmReadyAssets::Get<USkeletalMesh>(ModelPath))
	{
		Mesh.SetSkeletalMesh(Its);
		UCataclysmCreatureAnimInstance::UseOn(&Mesh);
	}
	return Mesh.GetSkeletalMeshAsset() != nullptr;
}

ACataclysmUnburiedsEarth* ACataclysmUnburiedsEarth::Travel(UWorld* World, const FVector& Begins, const FVector& Ends, double LooksDegrees, double Size)
{
	ACataclysmUnburiedsEarth* const Earth = OpenHere(World, Begins, (Ends - Begins).Rotation().Yaw, Size, ArrivesAtSeconds);
	if (Earth)
	{
		Earth->To = Ends;
		Earth->FacingDegrees = LooksDegrees;
		Earth->Show(EShows::Dives);
	}
	return Earth;
}

ACataclysmUnburiedsEarth* ACataclysmUnburiedsEarth::OpenHere(UWorld* World, const FVector& At, double LooksDegrees, double Size, float AfterSeconds)
{
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmUnburiedsEarth* const Earth = World
		? World->SpawnActor<ACataclysmUnburiedsEarth>(ACataclysmUnburiedsEarth::StaticClass(), FTransform(FRotator(0.0, LooksDegrees, 0.0), At, FVector(Size)), Spawn)
		: nullptr;
	if (Earth)
	{
		Earth->From = Earth->To = At;
		Earth->FacingDegrees = LooksDegrees;
		Earth->OpensAtSeconds = AfterSeconds;
		Earth->Show(AfterSeconds > 0.0f ? EShows::Nothing : EShows::Opens);
	}
	return Earth;
}

void ACataclysmUnburiedsEarth::Show(EShows What)
{
	Shows = What;
	Model->SetVisibility(What != EShows::Nothing);
	if (What == EShows::Nothing || !Dress(*Model))
	{
		return;
	}
	const TCHAR* const Path = What == EShows::Dives ? DivePath : What == EShows::Travels ? DeepPath : OpenPath;
	UCataclysmCreatureAnimInstance::PlayLoop(Model, FCataclysmReadyAssets::Get<UAnimSequence>(Path), /*bLooping=*/What == EShows::Travels);
	UCataclysmCreatureAnimInstance::ShowTheFirstMoment(Model);
}

void ACataclysmUnburiedsEarth::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ForSeconds += DeltaSeconds;
	if (ForSeconds >= OpensAtSeconds + OpenSeconds)
	{
		Destroy();
	}
	else if (ForSeconds >= OpensAtSeconds)
	{
		if (Shows != EShows::Opens)
		{
			SetActorLocationAndRotation(To, FRotator(0.0, FacingDegrees, 0.0));
			Show(EShows::Opens);
		}
	}
	else if (Shows != EShows::Nothing && ForSeconds >= DivesSeconds)
	{
		if (Shows != EShows::Travels)
		{
			Show(EShows::Travels);
		}
		SetActorLocation(FMath::Lerp(From, To, (ForSeconds - DivesSeconds) / (OpensAtSeconds - DivesSeconds)));
	}
}

ACataclysmUnburiedCharacter::ACataclysmUnburiedCharacter()
{
	ArchetypeRow = TEXT("Unburied");
	CreatureLabel = TEXT("Unburied");
	Wear(FCataclysmVoidBodies::Unburied(), {TEXT("Comes Up")});
	BlowEffects = {EarthPath, CrumbsPath};
	BlowGrounds = {StruckGround};
	BlowThings = {ACataclysmUnburiedsEarth::ModelPath, ACataclysmUnburiedsEarth::RunPath, ACataclysmUnburiedsEarth::DivePath,
				  ACataclysmUnburiedsEarth::DeepPath, ACataclysmUnburiedsEarth::RisePath, ACataclysmUnburiedsEarth::OpenPath};

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	NoticeRadiusCm = UnburiedNoticeRadiusCm;
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);

	HeapMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("HeapMesh"));
	HeapMesh->SetupAttachment(RootComponent);
	HeapMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// RIME, ASH AND THE FLASH OF A HIT show on it while it is a heap.
	HeapMesh->ComponentTags.Add(UCataclysmBodyLayers::OfTheSameBody);
	HeapMesh->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -CapsuleHalfHeightCm), FRotator(0.0, -90.0, 0.0));
}

void ACataclysmUnburiedCharacter::BeginPlay()
{
	Super::BeginPlay();
	ShowWhatItIs();
}

void ACataclysmUnburiedCharacter::LoadItsOtherClips()
{
	const FCataclysmVoidBody& Body = FCataclysmVoidBodies::Unburied();
	FetchedAnimation = LoadClip(Body.ClipOf(TEXT("Is Fetched"))->Clip);
	GoesUnderAnimation = LoadClip(Body.ClipOf(TEXT("Goes Under"))->Clip);
	FallsAnimation = Held.Fall;
}

TArray<FCataclysmEnemyAbility> ACataclysmUnburiedCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility ComesUp;
	ComesUp.Name = TEXT("Comes Up");
	ComesUp.MaxRangeCm = DivesFromCm;
	ComesUp.CooldownSeconds = ComesUpCooldownSeconds;
	ComesUp.WindUpSeconds = ComesUpWindUpSeconds;
	ComesUp.DamagePercent = ComesUpDamagePercent;
	ComesUp.Shape = ECataclysmSkillShape::Strike;
	ComesUp.MarkerRadiusCm = CircleRadiusCm;
	// ITS CIRCLE LIES BESIDE ITS TARGET, so it marks it itself.
	ComesUp.bDrawsNoMarker = true;

	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr;
	// THE COUNT AND THE SEARCH FOR A PLACE LAST, and only for a heap with somebody near enough.
	FVector Place;
	if (Is == EIs::Up || IsStoppedByAnother() || IsKeptFromMovingItself()
		|| (Is == EIs::Heap && Target && FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) <= DivesFromCm
			&& (OthersDeepRound(Target).Num() >= MostAtOnce || !FindsAPlaceBeside(Target, Place))))
	{
		ComesUp.Phase = PhaseNeverReached;
	}
	return {ComesUp};
}

bool ACataclysmUnburiedCharacter::IsStoppedByAnother() const
{
	FVector FleeSource;
	return UCataclysmSkillEffects::CannotAct(this) || UCataclysmSkillEffects::IsPinned(this)
		|| ACataclysmTerrain::IsHeldInAPit(this) || UCataclysmFear::FleeSourceOf(this, FleeSource);
}

bool ACataclysmUnburiedCharacter::IsChannellingItsOwnAttack() const
{
	const UWorld* World = GetWorld();
	return Is == EIs::Up && World && (World->GetTimeSeconds() < SettledAtSeconds || GoesUnderSinceSeconds >= 0.0);
}

// ---- What it is ------------------------------------------------------------------------------------------------------

void ACataclysmUnburiedCharacter::ShowWhatItIs()
{
	// EACH PIECE AND NOT THE ACTOR: a floor's rule about what the player sees hides and shows the actor.
	const bool bBody = Is != EIs::Heap;
	const bool bDressed = GetMesh()->GetSkeletalMeshAsset() != nullptr;
	GetMesh()->SetVisibility(bBody);
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(bBody && !bDressed);
	}
	HeapMesh->SetVisibility(!bBody);
	HeapMesh->SetComponentTickEnabled(!bBody);
}

void ACataclysmUnburiedCharacter::ShowTheHeap()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const double Size = GetActorScale3D().X;
	const double Speed = GetVelocity().Size2D();
	if (!bHeapDressed)
	{
		// ITS FILES MAY STILL BE ON THEIR WAY when the first of them is set down.
		bHeapDressed = ACataclysmUnburiedsEarth::Dress(*HeapMesh);
		bHeapRuns = false;
	}
	// AS FAST AS IT GOES, and hardly at all while it waits.
	const float Rate = static_cast<float>(FMath::Clamp(Speed / (DesignedWalkSpeedCmPerSecond * Size), 0.08, 2.0));
	if (bHeapDressed && !bHeapRuns && Now >= HeapRisesUntilSeconds)
	{
		bHeapRuns = UCataclysmCreatureAnimInstance::PlayLoop(HeapMesh, FCataclysmReadyAssets::Get<UAnimSequence>(ACataclysmUnburiedsEarth::RunPath),
															 /*bLooping=*/true, Rate, FMath::FRandRange(0.0f, 0.5f));
	}
	else if (bHeapRuns)
	{
		UCataclysmCreatureAnimInstance::SetLoopPlayRate(HeapMesh, Rate);
	}
	if (Speed > 100.0 && Now >= CrumbsAtSeconds + CrumbsEverySeconds)
	{
		CrumbsAtSeconds = Now;
		DrawAnEffect(GetWorld(), CrumbsPath, FeetOf(this) - GetActorForwardVector() * 40.0 * Size, GetActorRotation().Yaw, static_cast<float>(0.8 * Size));
	}
}

void ACataclysmUnburiedCharacter::OpenTheFloorHere(float AfterSeconds)
{
	Earth = ACataclysmUnburiedsEarth::OpenHere(GetWorld(), ACataclysmEnemyController::FloorUnder(this, GetActorLocation()),
											   GetActorRotation().Yaw, GetActorScale3D().X, AfterSeconds);
}

void ACataclysmUnburiedCharacter::BreakTheFloor(const FVector& At, bool bWithItsBlow)
{
	const float Size = static_cast<float>(GetActorScale3D().X);
	if (!bWithItsBlow)
	{
		ThrowUp(EarthPath, At, GetActorRotation().Yaw, 1.1f * Size);
		return;
	}
	// AHEAD OF IT, where its claws come down.
	ThrowUp(CrumbsPath, At + GetActorForwardVector() * 70.0 * Size, GetActorRotation().Yaw, 1.4f * Size);
	ThrowUpStones(StruckGround, At, 95.0f * Size, 7, FloorStaysCrackedSeconds);
	CrackTheFloor(StruckGround, At, 115.0f * Size, FloorStaysCrackedSeconds);
}

void ACataclysmUnburiedCharacter::AppearIn(UAnimSequence* Clip, float Rate, float FromSeconds)
{
	const TGuardValue<bool> Cut(bClipsCutIn, true);
	PlayOneShotAtRate(Clip, Rate, FromSeconds, /*bStaysToItsEnd=*/false, /*bThenItsBeginning=*/false);
	UCataclysmCreatureAnimInstance::ShowTheFirstMoment(GetMesh());
}

void ACataclysmUnburiedCharacter::DropEarthOffTheClaw()
{
	const TArray<FName>& Hands = FCataclysmVoidBodies::Unburied().FistBones;
	if (GetMesh()->GetSkeletalMeshAsset() && Hands.IsValidIndex(ClawsWith))
	{
		DrawAnEffect(GetWorld(), CrumbsPath, GetMesh()->GetBoneLocation(Hands[ClawsWith]), GetActorRotation().Yaw,
					 static_cast<float>(0.55 * GetActorScale3D().X));
	}
}

void ACataclysmUnburiedCharacter::ShowItClimb()
{
	const FVector Stands(0.0, 0.0, -CapsuleHalfHeightCm);
	if (!IsClimbing())
	{
		if (bClimbShown)
		{
			bClimbShown = false;
			GetMesh()->SetRelativeLocation(Stands);
		}
		return;
	}
	bClimbShown = true;
	// THE RULE LIFTS IT FROM BELOW THE FLOOR BESIDE THE COFFIN; it is drawn in the coffin, and then on its way over the side.
	const double Gone = (GetWorld()->GetTimeSeconds() - ClimbBeganAtSeconds) / ClimbTakesSeconds;
	const double Over = FMath::SmoothStep(0.3, 0.95, Gone);
	const FVector Away = FVector(ClimbsOutOf - GetActorLocation()) * FVector(1.0 - Over, 1.0 - Over, 0.0)
		+ FVector(0.0, 0.0, ClimbDepthNow() + OverTheSideCm * FMath::Sin(UE_DOUBLE_PI * Over));
	GetMesh()->SetRelativeLocation(Stands + GetActorTransform().InverseTransformVector(Away));
}

void ACataclysmUnburiedCharacter::Become(EIs What)
{
	Is = What;
	GoesUnderSinceSeconds = -1.0;
	bClimbsOut = false;
	if (What == EIs::Heap)
	{
		// UP OUT OF THE FLOOR, and then it runs.
		UAnimSequence* const Rises = bHeapDressed ? FCataclysmReadyAssets::Get<UAnimSequence>(ACataclysmUnburiedsEarth::RisePath) : nullptr;
		bHeapRuns = false;
		HeapRisesUntilSeconds = GetWorld()->GetTimeSeconds() + (Rises ? Rises->GetPlayLength() : 0.0f);
		UCataclysmCreatureAnimInstance::PlayLoop(HeapMesh, Rises, /*bLooping=*/false);
		UCataclysmCreatureAnimInstance::ShowTheFirstMoment(HeapMesh);
	}
	ShowWhatItIs();
	RefreshWalkSpeed();
}

void ACataclysmUnburiedCharacter::RefreshWalkSpeed()
{
	// THE BASE WALKS WHAT WAS READ OFF THIS CLASS, whatever slows or hastes it: on its arms that is the crawl. ZERO IS NOT YET
	// READ.
	if (ACataclysmEnemyCharacter::DesignedWalkSpeedCmPerSecond > 0.0f)
	{
		ACataclysmEnemyCharacter::DesignedWalkSpeedCmPerSecond = Is == EIs::Up ? CrawlSpeedCmPerSecond : DesignedWalkSpeedCmPerSecond;
	}
	Super::RefreshWalkSpeed();
}

void ACataclysmUnburiedCharacter::NoteDisplaced()
{
	Super::NoteDisplaced();
	// AT ITS NEXT STEP, and not in the middle of whoever moves it.
	bMovedByAnother = true;
}

void ACataclysmUnburiedCharacter::ComeUpHere()
{
	DismissOwnMarkers();
	const bool bWasDeep = Is == EIs::Deep;
	const bool bWasSeen = bClimbsOut;
	Become(EIs::Up);
	SettledAtSeconds = -1.0;
	if (bWasDeep)
	{
		BeNowhere(false);
	}
	if (bWasSeen)
	{
		// ALREADY ON ITS WAY OUT, and that goes on.
		return;
	}
	if (Earth.IsValid())
	{
		Earth->Destroy();
	}
	ThrownUpByItsBlow.Reset();
	OpenTheFloorHere(0.0f);
	BreakTheFloor(FeetOf(this), /*bWithItsBlow=*/false);
	// STUNNED OR KNOCKED OVER IT COMES UP THE SAME WAY, and then lies as one that is.
	Held.Stun = Held.Fall = FetchedAnimation;
	AppearIn(FetchedAnimation, 1.0f, 0.0f);
}

void ACataclysmUnburiedCharacter::ClimbOut(double StandingZ, float Seconds, const FVector& OutOf)
{
	Become(EIs::Up);
	BeginTheClimb(StandingZ, Seconds);
	ClimbsOutOf = OutOf;
	ClimbBeganAtSeconds = GetWorld()->GetTimeSeconds();
	ClimbTakesSeconds = Seconds;
	AppearIn(FetchedAnimation, FetchedAnimation ? FetchedAnimation->GetPlayLength() / Seconds : 1.0f, 0.0f);
	ShowItClimb();
}

void ACataclysmUnburiedCharacter::StandAt(const FVector& Feet, const FVector* LooksAt)
{
	const FRotator Looks = LooksAt && FVector::DistSquared2D(*LooksAt, Feet) > 1.0 ? FRotator(0.0, (*LooksAt - Feet).Rotation().Yaw, 0.0) : GetActorRotation();
	const FVector Was = GetActorLocation();
	const FVector Standing = Feet + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0);
	// WITH ITS COLLISION ON the engine looks for room for it, beside whoever stands on that place.
	if (TeleportTo(Standing, Looks, /*bIsATest=*/false, /*bNoCheck=*/false))
	{
		UCataclysmMovement::NoteRelocatedInstantly(this, Was);
	}
}

void ACataclysmUnburiedCharacter::StepItsOwnRules()
{
	const UWorld* World = GetWorld();
	if (!World || UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	ShowItClimb();
	if (IsClimbing())
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const bool bStopped = IsStoppedByAnother() || bMovedByAnother;
	bMovedByAnother = false;
	if (Held.Stun && (Held.IsShown() || !bStopped))
	{
		// ONLY ONCE OUT OF THE GROUND. From here on it falls as a body falls.
		Held.Stun = nullptr;
		Held.Fall = FallsAnimation;
	}
	if (ClawLandsAtSeconds >= 0.0 && Now >= ClawLandsAtSeconds)
	{
		ClawLandsAtSeconds = -1.0;
		if (Is == EIs::Up && !bStopped)
		{
			DropEarthOffTheClaw();
		}
	}

	if (Is == EIs::Heap)
	{
		if (bStopped)
		{
			ComeUpHere();
		}
		else
		{
			ShowTheHeap();
		}
		return;
	}
	if (Is == EIs::Deep)
	{
		// NEVER LEFT DOWN THERE: a brain that is gone, or gave the attack up, lands no blow.
		if (bStopped || Now > DeepSinceSeconds + ComesUpWindUpSeconds + 2.0 * ACataclysmEnemyController::ThinkIntervalSeconds)
		{
			ComeUpHere();
		}
		else if (!bClimbsOut && Now >= DeepSinceSeconds + ComesUpWindUpSeconds - ClimbsOutSeconds)
		{
			// SEEN AND STILL NOT TO BE STRUCK until its blow falls.
			bClimbsOut = true;
			const FVector Sees = DeepRound.IsValid() ? DeepRound->GetActorLocation() : ComesUpAt;
			StandAt(ComesUpAt, &Sees);
			SetActorHiddenInGame(false);
			// ITS CLIP HAS BEEN RUNNING since the circle was laid.
			UCataclysmCreatureAnimInstance::ShowTheFirstMoment(GetMesh());
			BreakTheFloor(ComesUpAt, /*bWithItsBlow=*/false);
		}
		return;
	}

	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr;
	if (bStopped || !Target || Now < SettledAtSeconds
		|| FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) <= GoesUnderBeyondCm)
	{
		if (GoesUnderSinceSeconds >= 0.0)
		{
			BreakOff(GoesUnderAnimation);
			if (Earth.IsValid() && !Earth->IsOpen())
			{
				Earth->Destroy();
			}
		}
		GoesUnderSinceSeconds = -1.0;
	}
	else if (GoesUnderSinceSeconds < 0.0)
	{
		GoesUnderSinceSeconds = Now;
		PlayOneShotAtRate(GoesUnderAnimation, 1.0f, 0.0f, /*bStaysToItsEnd=*/true);
		OpenTheFloorHere(OpensUnderItAfterSeconds);
		DrawAnEffect(GetWorld(), CrumbsPath, FeetOf(this) + GetActorForwardVector() * 60.0, GetActorRotation().Yaw, static_cast<float>(GetActorScale3D().X));
	}
	else if (Now >= GoesUnderSinceSeconds + GoesUnderSeconds)
	{
		Become(EIs::Heap);
	}
}

// ---- Coming up -------------------------------------------------------------------------------------------------------

TArray<const ACataclysmUnburiedCharacter*> ACataclysmUnburiedCharacter::OthersDeepRound(const AActor* Whom) const
{
	TArray<const ACataclysmUnburiedCharacter*> Others;
	for (TActorIterator<ACataclysmUnburiedCharacter> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->Is == EIs::Deep && It->DeepRound == Whom)
		{
			Others.Add(*It);
		}
	}
	return Others;
}

bool ACataclysmUnburiedCharacter::FindsAPlaceBeside(const AActor* Whom, FVector& OutPlace) const
{
	const UWorld* World = GetWorld();
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, Whom->GetActorLocation());
	const FVector ToIt = (GetActorLocation() - Feet).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const TArray<const ACataclysmUnburiedCharacter*> Others = OthersDeepRound(Whom);
	bool bFound = false;
	// ON ITS OWN SIDE FIRST, then where nobody else comes up. IN TWELFTHS, because two that stand opposite each other leave as
	// little as 32 degrees free on either hand.
	for (const double Turn : {0.0, 120.0, -120.0, 90.0, -90.0, 60.0, -60.0, 150.0, -150.0, 180.0, 30.0, -30.0})
	{
		const FVector Way = ToIt.RotateAngleAxis(Turn, FVector::UpVector);
		const double Free = ACataclysmDungeonFloor::FloorAlong(World, Feet, Way, BesideCm);
		const FVector Place = Feet + Way * Free;
		if (Free < BesideAtLeastCm || !MayMoveItselfTo(Place))
		{
			continue;
		}
		const bool bTaken = Others.ContainsByPredicate([&Place](const ACataclysmUnburiedCharacter* Other)
		{
			return FVector::Dist2D(Other->ComesUpAt, Place) < ApartCm;
		});
		if (!bTaken || !bFound)
		{
			OutPlace = Place;
			bFound = true;
		}
		if (!bTaken)
		{
			break;
		}
	}
	return bFound;
}

void ACataclysmUnburiedCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != ComesUpAbility || Is != EIs::Heap || !Target || !FindsAPlaceBeside(Target, ComesUpAt))
	{
		return;
	}
	Become(EIs::Deep);
	DeepRound = Target;
	DeepSinceSeconds = GetWorld()->GetTimeSeconds();
	ThrownUpByItsBlow.Reset();
	Earth = ACataclysmUnburiedsEarth::Travel(GetWorld(), ACataclysmEnemyController::FloorUnder(this, GetActorLocation()), ComesUpAt,
											 (Target->GetActorLocation() - ComesUpAt).Rotation().Yaw, GetActorScale3D().X);
	MarkUntilTheStrike(ComesUpAbility, ACataclysmTelegraphMarker::ShowCircle(
		this, ComesUpAt, CircleRadiusCm, ComesUpWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
	BeNowhere(true);
}

void ACataclysmUnburiedCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& AimedAt)
{
	const UWorld* World = GetWorld();
	if (Index != ComesUpAbility || !World || Is == EIs::Up)
	{
		// UP ALREADY: somebody fetched it out of the ground in its second, and there is no blow.
		return;
	}
	if (Is == EIs::Heap)
	{
		// WITH NO WARNING OF ITS OWN, as an echo of the past makes its one attack.
		ComesUpAt = ACataclysmEnemyController::FloorUnder(this, AimedAt);
	}
	DismissOwnMarkers();
	const bool bWasSeen = bClimbsOut;
	Become(EIs::Up);
	SettledAtSeconds = World->GetTimeSeconds() + SettlesSeconds;
	BeNowhere(false);
	StandAt(ComesUpAt, bWasSeen ? nullptr : &AimedAt);
	if (!bWasSeen)
	{
		if (Earth.IsValid())
		{
			Earth->Destroy();
		}
		ThrownUpByItsBlow.Reset();
		OpenTheFloorHere(0.0f);
		BreakTheFloor(ComesUpAt, /*bWithItsBlow=*/false);
		AppearIn(ClipOfAbility(ComesUpAbility), 1.0f, SeenFromSeconds);
	}
	BreakTheFloor(ComesUpAt, /*bWithItsBlow=*/true);

	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(ComesUpTags);
	LastBurstCaught = 0;
	// WHERE ITS CIRCLE LAY, wherever the engine found room for it.
	for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(World, this, ComesUpAt + FVector(0.0, 0.0, 90.0), CircleRadiusCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, One, ComesUpDamagePercent, HitTags);
		++LastBurstCaught;
	}
}

void ACataclysmUnburiedCharacter::AttackTarget(AActor* Target)
{
	// A HEAP HAS NO CLAWS: one that must wait for its turn runs up to them and does nothing.
	if (Is == EIs::Up)
	{
		PlaySwingAt(Target);
		if (LastPlayedRate > 0.0f && !SwingClipNames.IsEmpty())
		{
			// THE ONE BEFORE THE NEXT.
			ClawsWith = (NextSwing + SwingClipNames.Num() - 1) % SwingClipNames.Num();
			ClawLandsAtSeconds = GetWorld()->GetTimeSeconds() + StrikeSecondsOfSwing(ClawsWith) / LastPlayedRate;
		}
	}
	else if (IsStrikingByOrder() && Target)
	{
		// ORDERED ONTO SOMEBODY, however far off, it bursts out there: beside them as always, and under them where no place is
		// free. AS ONE THAT IS DEEP, which keeps the place chosen here, and which it may be already.
		if (!FindsAPlaceBeside(Target, ComesUpAt))
		{
			ComesUpAt = ACataclysmEnemyController::FloorUnder(this, Target->GetActorLocation());
		}
		Is = EIs::Deep;
		bClimbsOut = false;
		UseOrdinaryAttackOn(ComesUpAbility, Target);
	}
	else if (Is == EIs::Heap && bIsAnEchoOfThePast && Target)
	{
		// AN ECHO WHOSE LAST ATTACK WAS A CLAW stands there as a heap, and has one strike: it bursts out.
		UseEnemyAbility(ComesUpAbility, Target, FeetOf(Target));
	}
}

void ACataclysmUnburiedCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Earth.IsValid())
	{
		Earth->Destroy();
	}
	Super::EndPlay(Reason);
}

void ACataclysmUnburiedCharacter::HandleDeath()
{
	Super::HandleDeath();
	if (UCataclysmSkillEffects::IsDead(this))
	{
		// SEEN TO DIE, as a body, and where it went in when what was on it killed it below.
		if (Is == EIs::Deep && Earth.IsValid())
		{
			Earth->Destroy();
		}
		Is = EIs::Up;
		ShowWhatItIs();
		SetActorHiddenInGame(false);
		// ON THE FLOOR, also one that was still climbing over its coffin's side.
		GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, ClimbDepthNow() / FMath::Max(GetActorScale3D().Z, UE_KINDA_SMALL_NUMBER) - CapsuleHalfHeightCm));
		UCataclysmCreatureAnimInstance::ShowTheFirstMoment(GetMesh());
		// THE LIGHT IN HIS CHEST GOES OUT WITH HIM.
		FCataclysmVoidLight::GoOut(GetMesh());
	}
}
