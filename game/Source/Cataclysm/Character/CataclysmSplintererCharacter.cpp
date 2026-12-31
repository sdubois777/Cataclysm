// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmSplintererCharacter.h"

#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"
#include "UObject/ConstructorHelpers.h"

// THE ARCHER'S ARROW'S: a thing that flies and is no spell.
const TCHAR* ACataclysmSplintererCharacter::ShardTags = TEXT("Type.Ranged, Type.Projectile");
const TCHAR* ACataclysmSplintererCharacter::DropsPath = TEXT("/Game/Effects/Systems/Skills/NS_Void_Spit.NS_Void_Spit");

ACataclysmSplintererCharacter::ACataclysmSplintererCharacter()
{
	ArchetypeRow = TEXT("Splinterer");
	CreatureLabel = TEXT("Splinterer");
	Wear(FCataclysmVoidBodies::Splinterer(), {TEXT("Step Through"), TEXT("Shard")});
	AbilitiesItStandsFor = {ShardAbility};
	BlowEffects = {DropsPath};
	BlowThings = {ACataclysmSplintererTear::ModelPath, ACataclysmSplintererTear::OpensPath, ACataclysmSplintererTear::ShutsPath};

	MeleeReachCm = ShardReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = ShardReachCm;
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

TArray<FCataclysmEnemyAbility> ACataclysmSplintererCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Step;
	Step.Name = TEXT("Step Through");
	Step.MaxRangeCm = StepsWithinCm;
	Step.CooldownSeconds = StepCooldownSeconds;
	// NOT A MOVEMENT TO ITS BRAIN, which would turn it to its target first and mark a lane. It goes at once, whichever way it
	// faces; what keeps a creature from moving itself is asked below.
	Step.Shape = ECataclysmSkillShape::Strike;
	Step.bDrawsNoMarker = true;
	// AT ONCE, and not when its next shard would be due.
	Step.bIsNoAttack = true;

	FCataclysmEnemyAbility Shard;
	Shard.Name = TEXT("Shard");
	Shard.MaxRangeCm = ShardReachCm;
	Shard.WindUpSeconds = ShardWindUpSeconds;
	Shard.DamagePercent = ShardDamagePercent;
	Shard.Shape = ECataclysmSkillShape::Strike;
	Shard.MarkerRadiusCm = ShardRadiusCm;
	// ITS LANE BEGINS BESIDE ITS TARGET and not at itself, so it marks it itself.
	Shard.bDrawsNoMarker = true;
	Shard.bIsBasicAttack = true;
	Shard.bLetsAShotFly = true;

	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr)
	{
		// THE SEARCH FOR A PLACE LAST, and only with somebody near enough.
		FVector Place;
		const bool bNear = FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) <= StepsWithinCm;
		if (IsStoppedByAnother() || (bNear && !FindsAWayOut(FeetOf(Target), Place)))
		{
			Step.Phase = PhaseNeverReached;
		}
	}
	return {Step, Shard};
}

bool ACataclysmSplintererCharacter::HasAClearShotAt(const AActor* Target) const
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Target))
	{
		return false;
	}
	// AS THE CORRUPTED SENTINEL LOOKS: middle to middle, both bodies left out.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmSplintererClearShot), /*bInTraceComplex=*/false, this);
	Query.AddIgnoredActor(Target);
	FHitResult Blocked;
	return !World->LineTraceSingleByChannel(Blocked, GetActorLocation(), Target->GetActorLocation(), ECC_Visibility, Query);
}

// ---- The shard -------------------------------------------------------------------------------------------------------

bool ACataclysmSplintererCharacter::FindsATear(const FVector& Feet, FVector& OutTear, FVector& OutEnd) const
{
	const UWorld* World = GetWorld();
	const FVector ToIt = (GetActorLocation() - Feet).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	constexpr int32 Ways = 16;
	constexpr float WayDegrees = 360.0f / Ways;
	const int32 First = FMath::RandRange(0, Ways - 1);
	double Longest = 0.0;
	for (int32 Step = 0; Step < Ways; ++Step)
	{
		const float Turn = FRotator::NormalizeAxis(((First + Step) % Ways) * WayDegrees);
		if (FMath::Abs(Turn) < TearOffTheWayToItDegrees)
		{
			continue;
		}
		const FVector Way = ToIt.RotateAngleAxis(Turn, FVector::UpVector);
		const double Free = ACataclysmDungeonFloor::FloorAlong(World, Feet, Way, TearFromTheTargetCm);
		// THE FIRST SIDE WITH ALL OF IT, drawn by lot; else the one with the most.
		if (Free > Longest)
		{
			Longest = Free;
			OutTear = Feet + Way * Free;
			OutEnd = OutTear - Way * ACataclysmDungeonFloor::FloorAlong(World, OutTear, -Way, ShardLaneCm);
			if (Free >= TearFromTheTargetCm)
			{
				return true;
			}
		}
	}
	return Longest >= TearAtLeastCm;
}

void ACataclysmSplintererCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != ShardAbility || !Target)
	{
		return;
	}
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, Target->GetActorLocation());
	if (!FindsATear(Feet, TearAt, LaneTo))
	{
		// WALLED IN ON EVERY SIDE BUT ITS OWN: out of the air before itself, as any shooter's.
		const FVector Way = (GetActorLocation() - Feet).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		TearAt = Feet + Way * FMath::Min(static_cast<double>(TearFromTheTargetCm), FVector::Dist2D(GetActorLocation(), Feet));
		LaneTo = TearAt - Way * ACataclysmDungeonFloor::FloorAlong(GetWorld(), TearAt, -Way, ShardLaneCm);
	}
	OpenATear(TearAt, LaneTo);
	Light.Grow(ShardWindUpSeconds, 0.1f);
	MarkUntilTheStrike(ShardAbility, ACataclysmTelegraphMarker::ShowNarrowLine(
		this, TearAt, LaneTo, ShardRadiusCm, ShardWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
}

void ACataclysmSplintererCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& Aimed)
{
	if (!GetWorld())
	{
		return;
	}
	// AN ORDER AND AN ECHO AIM AT A BODY'S MIDDLE.
	const FVector AimedAt = ACataclysmEnemyController::FloorUnder(this, Aimed);
	if (Index == StepAbility)
	{
		if (FindsAWayOut(Target ? FeetOf(Target) : AimedAt, ComesOutAt))
		{
			LeavesBecauseOf = Target;
			Begin(ESteps::GoesIn);
		}
		return;
	}
	if (Index != ShardAbility)
	{
		return;
	}
	if (OwnMarkersAbility != ShardAbility && !FindsATear(AimedAt, TearAt, LaneTo))
	{
		// WITH NO WARNING OF ITS OWN, as an echo of the past makes its one attack, and nowhere for a tear.
		return;
	}
	if (OwnMarkersAbility != ShardAbility)
	{
		OpenATear(TearAt, LaneTo);
	}
	DismissOwnMarkers();
	ShutTheTear();
	const FVector Up(0.0, 0.0, ShardHighCm);
	// THROUGH EVERYBODY IN ITS LANE, not into the first.
	LastShotFired = ACataclysmProjectile::Fire(
		this, TearAt + Up, LaneTo + Up, ShardRadiusCm, ShardSpeedCmPerSecond, /*InPierce=*/100, /*bInReturns=*/false,
		ShardDamagePercent, UCataclysmSkillShapes::TagsFromCell(ShardTags), /*bInBurns=*/false);
	if (LastShotFired)
	{
		LastShotFired->IsDrawnFrom(TearAt + FVector(0.0, 0.0, ACataclysmSplintererTear::MiddleHighCm), ShardComesDownWithinCm);
	}
}

// ---- Stepping through ------------------------------------------------------------------------------------------------

bool ACataclysmSplintererCharacter::FindsAWayOut(const FVector& Near, FVector& OutPlace) const
{
	const UWorld* World = GetWorld();
	const FVector Feet = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	const FVector Away = (Feet - Near).GetSafeNormal2D(UE_SMALL_NUMBER, GetActorForwardVector().GetSafeNormal2D());
	constexpr int32 Ways = 16;
	double Longest = 0.0;
	for (int32 Step = 0; Step < Ways; ++Step)
	{
		// STRAIGHT AWAY FROM THEM FIRST, and then to either hand of that.
		const double Turn = 360.0 / Ways * ((Step + 1) / 2) * (Step % 2 ? 1.0 : -1.0);
		const FVector Way = Away.RotateAngleAxis(Turn, FVector::UpVector);
		const double Free = ACataclysmDungeonFloor::FloorAlong(World, Feet, Way, StepsAwayCm);
		const FVector Place = Feet + Way * Free;
		// NEVER OUT AGAIN WHERE THEY STAND: past them it must be as far off as it was near.
		if (Free > Longest && Free >= StepsAtLeastCm && FVector::Dist2D(Place, Near) > StepsWithinCm && MayMoveItselfTo(Place))
		{
			Longest = Free;
			OutPlace = Place;
			if (Free >= StepsAwayCm)
			{
				break;
			}
		}
	}
	if (Longest <= 0.0)
	{
		return false;
	}
	OutPlace = ACataclysmEnemyController::FloorUnder(this, OutPlace);
	return true;
}

bool ACataclysmSplintererCharacter::IsStoppedByAnother() const
{
	return UCataclysmSkillEffects::CannotAct(this) || UCataclysmSkillEffects::IsPinned(this) || IsKeptFromMovingItself()
		|| ACataclysmTerrain::IsHeldInAPit(this);
}

void ACataclysmSplintererCharacter::LoadItsOtherClips()
{
	ArriveAnimation = LoadClip(FCataclysmVoidBodies::Splinterer().ClipOf(TEXT("Arrive"))->Clip);
}

void ACataclysmSplintererCharacter::Begin(ESteps What)
{
	UAnimSequence* const Folds = ClipOfAbility(StepAbility);
	if (What == ESteps::GoesIn)
	{
		PlayOneShotAtRate(Folds, 1.0f, 0.0f, /*bStaysToItsEnd=*/true);
	}
	else if (What == ESteps::ComesOut)
	{
		PlayOneShotAtRate(ArriveAnimation, 1.0f);
	}
	else
	{
		// STOPPED AS IT FOLDED: it unfolds again.
		BreakOff(Folds);
	}
	Steps = What;
	StepSinceSeconds = GetWorld()->GetTimeSeconds();
}

void ACataclysmSplintererCharacter::BeGone()
{
	// WHERE TO IS CHOSEN NOW, half a second after it began to go, because whoever is near has moved since.
	const AActor* Near = LeavesBecauseOf.Get();
	if (IsStoppedByAnother() || (Near && !FindsAWayOut(FeetOf(Near), ComesOutAt)))
	{
		Begin(ESteps::Not);
		return;
	}
	Begin(ESteps::Gone);
	BeNowhere(true);
	OpenATear(ComesOutAt, Near ? FeetOf(Near) : FeetOf(this));
}

void ACataclysmSplintererCharacter::ComeOut()
{
	// THE SECOND TEAR GOES in the moment it comes out: its own is there.
	if (Tear.IsValid())
	{
		Tear->Destroy();
	}
	Begin(ESteps::ComesOut);
	const FVector Was = GetActorLocation();
	const FVector Standing = ComesOutAt + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0);
	// THERE FIRST, so the engine looks for room for it: beside whoever stands on that place and not inside them.
	BeNowhere(false);
	if (TeleportTo(Standing, GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/false))
	{
		UCataclysmMovement::NoteRelocatedInstantly(this, Was);
	}
}

void ACataclysmSplintererCharacter::StepItsOwnRules()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double For = World->GetTimeSeconds() - StepSinceSeconds;
	if (Steps == ESteps::GoesIn && IsStoppedByAnother())
	{
		// STOPPED AS IT FOLDS, it stays where it is, at its whole size.
		Begin(ESteps::Not);
	}
	else if (Steps == ESteps::GoesIn && For >= FoldsSeconds)
	{
		BeGone();
	}
	else if (Steps == ESteps::Gone && For >= GoneSeconds)
	{
		ComeOut();
	}
	else if (Steps == ESteps::ComesOut && For >= UnfoldsSeconds)
	{
		Begin(ESteps::Not);
	}
	WearItsSize();

	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (!Brain || Brain->WindingUpAbility != ShardAbility)
	{
		Light.Fall();
	}
	Light.Step(GetMesh(), static_cast<float>(World->GetTimeSeconds() - LightSteppedAtSeconds));
	LightSteppedAtSeconds = World->GetTimeSeconds();

	// A SHARD THAT NEVER COMES SHUTS ITS TEAR TOO: its lane is taken away when its brain gives it up.
	if (Steps == ESteps::Not && OwnMarkersAbility != ShardAbility)
	{
		ShutTheTear();
	}
}

void ACataclysmSplintererCharacter::HandleDeath()
{
	Super::HandleDeath();
	if (UCataclysmSkillEffects::IsDead(this))
	{
		if (IsGone())
		{
			// WHAT BURNED IN IT KILLED IT ON THE WAY: seen to die where it went in.
			SetActorHiddenInGame(false);
		}
		// AT ITS WHOLE SIZE, because its Tick ends here.
		Steps = ESteps::Not;
		WearItsSize();
		ShutTheTear();
		FCataclysmVoidLight::GoOut(GetMesh());
	}
}

void ACataclysmSplintererCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Tear.IsValid())
	{
		Tear->Destroy();
	}
	Super::EndPlay(Reason);
}

// ---- Its size, and its second tear -----------------------------------------------------------------------------------

float ACataclysmSplintererCharacter::SizeNow() const
{
	const UWorld* World = GetWorld();
	const float For = World ? static_cast<float>(World->GetTimeSeconds() - StepSinceSeconds) : 0.0f;
	switch (Steps)
	{
	case ESteps::GoesIn:
		return FMath::Clamp((FoldsSeconds - For) / ShrinksSeconds, 0.0f, 1.0f);
	case ESteps::Gone:
		return 0.0f;
	case ESteps::ComesOut:
		return FMath::Clamp(For / ShrinksSeconds, 0.0f, 1.0f);
	default:
		return 1.0f;
	}
}

void ACataclysmSplintererCharacter::WearItsSize()
{
	USkeletalMeshComponent* Body = GetMesh();
	const float Size = SizeNow();
	if (!Body || Size == WornAt)
	{
		return;
	}
	WornAt = Size;
	// ABOUT ITS OWN TEAR, which stays where it is while the rest goes into it. The bone is asked where the pose has it, in
	// the mesh's own measure, which the component's size does not change.
	static const FName TearBone(TEXT("tear"));
	const FVector Whole(0.0, 0.0, -CapsuleHalfHeightCm);
	const FVector ToTheTear = Body->DoesSocketExist(TearBone)
		? Body->GetRelativeRotation().RotateVector(
			  Body->GetSocketTransform(TearBone, RTS_Component).GetLocation() * BodyScale)
		: FVector(OwnTearAheadCm, 0.0, OwnTearHighCm);
	// NEVER QUITE NOTHING: a size of 0 has no inverse, which what hangs on a bone asks for.
	Body->SetRelativeScale3D(FVector(BodyScale * FMath::Max(Size, 0.01f)));
	Body->SetRelativeLocation(Whole + ToTheTear * (1.0 - Size));
}

void ACataclysmSplintererCharacter::OpenATear(const FVector& Feet, const FVector& Toward)
{
	ShutTheTear();
	Tear = ACataclysmSplintererTear::Open(GetWorld(), Feet, Toward);
	ThrownUpByItsBlow.Reset();
	ThrowUp(DropsPath, Feet + FVector(0.0, 0.0, ACataclysmSplintererTear::MiddleHighCm), (Toward - Feet).Rotation().Yaw, DropsScale);
}

void ACataclysmSplintererCharacter::ShutTheTear()
{
	if (Tear.IsValid() && !Tear->IsShutting())
	{
		Tear->Shut();
	}
}

const TCHAR* const ACataclysmSplintererTear::ModelPath = TEXT("/Game/Creatures/SplintererTear/SK_SplintererTear.SK_SplintererTear");
const TCHAR* const ACataclysmSplintererTear::OpensPath = TEXT("/Game/Creatures/SplintererTear/Clips/Open.Open");
const TCHAR* const ACataclysmSplintererTear::ShutsPath = TEXT("/Game/Creatures/SplintererTear/Clips/Shut.Shut");

ACataclysmSplintererTear::ACataclysmSplintererTear()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Floor")));
	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	Ball->SetupAttachment(RootComponent);
	Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ball->SetRelativeLocation(FVector(0.0, 0.0, MiddleHighCm));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded())
	{
		Ball->SetStaticMesh(Sphere.Object);
	}
	Model = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Model"));
	Model->SetupAttachment(RootComponent);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// AS EVERY BODY OF OURS: made looking along plus Y.
	Model->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
	ShowItsSize();
}

bool ACataclysmSplintererTear::WearsItsModel() const
{
	return Model->GetSkeletalMeshAsset() != nullptr;
}

void ACataclysmSplintererTear::BeginPlay()
{
	Super::BeginPlay();
	if (USkeletalMesh* Its = FCataclysmReadyAssets::Get<USkeletalMesh>(ModelPath))
	{
		Model->SetSkeletalMesh(Its);
		Ball->SetVisibility(false);
		UCataclysmCreatureAnimInstance::UseOn(Model);
		// ITS LAST PICTURE STAYS, for a warning that lasts longer.
		UCataclysmCreatureAnimInstance::PlayLoop(Model, FCataclysmReadyAssets::Get<UAnimSequence>(OpensPath), /*bLooping=*/false);
		UCataclysmCreatureAnimInstance::ShowTheFirstMoment(Model);
	}
	ShowItsSize();
}

ACataclysmSplintererTear* ACataclysmSplintererTear::Open(UWorld* World, const FVector& Feet, const FVector& Toward)
{
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World ? World->SpawnActor<ACataclysmSplintererTear>(Feet, (Toward - Feet).GetSafeNormal2D().Rotation(), Spawn) : nullptr;
}

void ACataclysmSplintererTear::Shut()
{
	ShutForSeconds = 0.0f;
	if (WearsItsModel())
	{
		UCataclysmCreatureAnimInstance::PlayLoop(Model, FCataclysmReadyAssets::Get<UAnimSequence>(ShutsPath), /*bLooping=*/false);
	}
}

float ACataclysmSplintererTear::SizeNow() const
{
	const float Grown = FMath::Clamp(OpenForSeconds / GrowsSeconds, 0.0f, 1.0f);
	return IsShutting() ? FMath::Min(Grown, FMath::Clamp((ShutSeconds - ShutForSeconds) / GrowsSeconds, 0.0f, 1.0f)) : Grown;
}

void ACataclysmSplintererTear::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	OpenForSeconds += DeltaSeconds;
	if (IsShutting())
	{
		ShutForSeconds += DeltaSeconds;
		if (ShutForSeconds >= ShutSeconds)
		{
			Destroy();
			return;
		}
	}
	ShowItsSize();
}

void ACataclysmSplintererTear::ShowItsSize()
{
	const double Size = FMath::Max(SizeNow(), 0.01f);
	// A BALL OF ONE METRE, pressed flat towards its front.
	Ball->SetRelativeScale3D(FVector(0.1, WideCm / 100.0, HighCm / 100.0) * Size);
	// ABOUT ITS MIDDLE, and its model has its own nought on the floor.
	Model->SetRelativeScale3D(FVector(Size));
	Model->SetRelativeLocation(FVector(0.0, 0.0, MiddleHighCm * (1.0 - Size)));
}
