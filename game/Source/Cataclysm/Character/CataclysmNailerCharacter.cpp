// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmNailerCharacter.h"

#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

// THE NAIL IS A THING THAT FLIES AND NO SPELL. The chains strike an area at once, from afar, as the Angler's pull.
const TCHAR* ACataclysmNailerCharacter::NailTags = TEXT("Type.Ranged, Type.Projectile");
const TCHAR* ACataclysmNailerCharacter::ChainsTags = TEXT("Type.AOE.PointBlank, Type.Ranged");
const TCHAR* ACataclysmNailerCharacter::StruckGround = TEXT("War_Warhammer_Special");
const TCHAR* ACataclysmNailerCharacter::CrumbsPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Crumbs.NS_Death_Crumbs");
const TCHAR* ACataclysmNailerCharacter::DragPath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Drag.NS_Death_Drag");
const TCHAR* ACataclysmNailerCharacter::SparksPath = TEXT("/Game/Effects/Systems/Skills/NS_War_Rim.NS_War_Rim");

ACataclysmNailerCharacter::ACataclysmNailerCharacter()
{
	ArchetypeRow = TEXT("Nailer");
	CreatureLabel = TEXT("Nailer");
	Wear(FCataclysmVoidBodies::Nailer(), {TEXT("Coffin Nails")});
	AbilitiesItStandsFor = {NailsAbility};
	BlowEffects = {CrumbsPath, DragPath, SparksPath};
	BlowGrounds = {StruckGround};
	BlowThings = {ACataclysmNailersNail::ModelPath, ACataclysmNailersNail::ChainPath, ACataclysmNailersNail::ChainMaterialPath};

	MeleeReachCm = NailReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	NoticeRadiusCm = NailReachCm;
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

TArray<FCataclysmEnemyAbility> ACataclysmNailerCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Throw;
	Throw.Name = TEXT("Coffin Nails");
	Throw.MaxRangeCm = NailReachCm;
	Throw.WindUpSeconds = NailWarnsSeconds;
	Throw.DamagePercent = NailDamagePercent;
	Throw.Shape = ECataclysmSkillShape::Strike;
	Throw.MarkerRadiusCm = NailRadiusCm;
	// HE DRAWS HIS OWN, three of them and the triangle.
	Throw.bDrawsNoMarker = true;
	Throw.bIsBasicAttack = true;
	const ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld());
	if (Mode && !IsThrowing() && !Mode->APullMayBegin())
	{
		// HELD BACK, by a phase no fight reaches, while another's triangle is on this floor.
		Throw.Phase = PhaseNeverReached;
	}
	return {Throw};
}

bool ACataclysmNailerCharacter::HasAClearShotAt(const AActor* Target) const
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Target))
	{
		return false;
	}
	// AS THE CORRUPTED SENTINEL LOOKS: middle to middle, both bodies left out.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmNailerClearShot), /*bInTraceComplex=*/false, this);
	Query.AddIgnoredActor(Target);
	FHitResult Blocked;
	return !World->LineTraceSingleByChannel(Blocked, GetActorLocation(), Target->GetActorLocation(), ECC_Visibility, Query);
}

// ---- Where the nails stand -------------------------------------------------------------------------------------------

bool ACataclysmNailerCharacter::FindsRoomFor(const FVector& First, const FVector& Way, FVector& OutSecond, FVector& OutThird) const
{
	const UWorld* World = GetWorld();
	const FVector Ahead = Way.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const auto Side = [&Ahead](double Degrees) { return Ahead.RotateAngleAxis(Degrees, FVector::UpVector); };
	// THE SIDE THEY WALK TO FIRST, then the nearest to it that has room, in twelfths.
	for (const double Turn : {0.0, 30.0, -30.0, 60.0, -60.0, 90.0, -90.0, 120.0, -120.0, 150.0, -150.0, 180.0})
	{
		// THREE EQUAL SIDES: the two ways from the first nail are 60 degrees apart.
		const FVector ToSecond = Side(Turn + 30.0);
		const FVector ToThird = Side(Turn - 30.0);
		OutSecond = First + ToSecond * NailsApartCm;
		OutThird = First + ToThird * NailsApartCm;
		if (ACataclysmDungeonFloor::FloorAlong(World, First, ToSecond, NailsApartCm) >= NailsApartCm
			&& ACataclysmDungeonFloor::FloorAlong(World, First, ToThird, NailsApartCm) >= NailsApartCm
			&& ACataclysmDungeonFloor::FloorAlong(World, OutSecond, OutThird - OutSecond, NailsApartCm) >= NailsApartCm)
		{
			return true;
		}
	}
	OutSecond = First + Side(30.0) * ACataclysmDungeonFloor::FloorAlong(World, First, Side(30.0), NailsApartCm);
	OutThird = First + Side(-30.0) * ACataclysmDungeonFloor::FloorAlong(World, First, Side(-30.0), NailsApartCm);
	return false;
}

bool ACataclysmNailerCharacter::IsInTheTriangle(const FVector& Where, float BodyRadiusCm) const
{
	const auto Flat = [](const FVector& Each) { return FVector(Each.X, Each.Y, 0.0); };
	const FVector Point = Flat(Where);
	const FVector Nearest = FMath::ClosestPointOnTriangleToPoint(Point, Flat(NailAt[0]), Flat(NailAt[1]), Flat(NailAt[2]));
	return FVector::Dist2D(Point, Nearest) <= BodyRadiusCm;
}

void ACataclysmNailerCharacter::Aim(AActor* Target)
{
	// ONCE THE SECOND NAIL MUST BE MARKED, and not before: on the side they walk to THEN, and by lot when they stand.
	const FVector Walks = Target ? Target->GetVelocity() : FVector::ZeroVector;
	const FVector Way = Walks.Size2D() > MovingThresholdCmPerSecond
		? Walks
		: FVector::ForwardVector.RotateAngleAxis(FMath::FRandRange(0.0, 360.0), FVector::UpVector);
	bIsATriangle = FindsRoomFor(NailAt[0], Way, NailAt[1], NailAt[2]);
	for (int32 Which = 1; Which < Nails; ++Which)
	{
		NailAt[Which] = ACataclysmEnemyController::FloorUnder(this, NailAt[Which]);
	}
}

// ---- The movement ----------------------------------------------------------------------------------------------------

void ACataclysmNailerCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != NailsAbility || !Target)
	{
		return;
	}
	End(/*bNailsGo=*/true);
	BeganAtSeconds = GetWorld()->GetTimeSeconds();
	ThrownAt = Target;
	NailAt[0] = ACataclysmEnemyController::FloorUnder(this, Target->GetActorLocation());
	if (ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld()))
	{
		// ONE THAT IS STOPPED, by his death or a stun, still takes his time from the others, as an Angler does.
		Mode->NoteAPull(ChainsStrikeAtSeconds + DragSeconds);
	}
	Warn(0);
}

void ACataclysmNailerCharacter::Warn(int32 Which)
{
	NailsWarned = Which + 1;
	// THE FIRST LANDS BY HIS BRAIN, which may be a thought late.
	Circles[Which] = ACataclysmTelegraphMarker::ShowCircle(this, NailAt[Which], NailRadiusCm,
														   NailWarnsSeconds + (Which == 0 ? ACataclysmEnemyController::ThinkIntervalSeconds : 0.0f));
	MarkUntilTheStrike(NailsAbility, Circles[Which].Get());
}

void ACataclysmNailerCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& AimedAt)
{
	const UWorld* World = GetWorld();
	if (Index != NailsAbility || !World)
	{
		return;
	}
	if (!IsThrowing())
	{
		// WITH NO WARNING OF ITS OWN, as an echo of the past makes its one attack: one nail, and no chains.
		NailAt[0] = ACataclysmEnemyController::FloorUnder(this, AimedAt);
		Land(0);
		End(/*bNailsGo=*/false);
		return;
	}
	Land(0);
}

void ACataclysmNailerCharacter::Land(int32 Which)
{
	NailsStanding = Which + 1;
	if (Circles[Which].IsValid())
	{
		Circles[Which]->Dismiss();
	}
	ThrownUpByItsBlow.Reset();
	ThrowUp(CrumbsPath, NailAt[Which]);
	ThrowUpStones(StruckGround, NailAt[Which], NailStonesRadiusCm, NailStones, NailStonesLieSeconds);
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(NailTags);
	for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), this, NailAt[Which] + FVector(0.0, 0.0, 90.0), NailRadiusCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, One, NailDamagePercent, HitTags);
	}
}

void ACataclysmNailerCharacter::StepItsOwnRules()
{
	const UWorld* World = GetWorld();
	if (!World || UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	Drag();
	if (!IsThrowing())
	{
		return;
	}
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const bool bGivenUp = NailsStanding == 0 && (!Brain || Brain->WindingUpAbility != NailsAbility);
	FVector FleeSource;
	if (bGivenUp || UCataclysmSkillEffects::CannotAct(this) || UCataclysmFear::FleeSourceOf(this, FleeSource))
	{
		End(/*bNailsGo=*/true);
		BreakOff(ClipOfAbility(NailsAbility));
		return;
	}

	const double Since = World->GetTimeSeconds() - BeganAtSeconds;
	// WHERE THE OTHER TWO STAND, as the second is marked.
	if (NailsWarned == 1 && Since >= NailLandsAtSeconds(1) - NailWarnsSeconds)
	{
		Aim(ThrownAt.Get());
	}
	while (NailsWarned < Nails && Since >= NailLandsAtSeconds(NailsWarned) - NailWarnsSeconds)
	{
		Warn(NailsWarned);
	}
	while (NailsThrown < NailsWarned && Since >= NailLandsAtSeconds(NailsThrown) - ACataclysmNailersNail::FliesSeconds)
	{
		// FROM HIS HAND, by the place it has one picture before it opens: in the next the bone is at his shoulder already.
		const FVector Hand = GetActorTransform().TransformPosition(FVector(HandAheadCm, -HandLeftCm, HandHighCm - CapsuleHalfHeightCm));
		DrawnNails.Add(ACataclysmNailersNail::Throw(GetWorld(), Hand, NailAt[NailsThrown]));
		++NailsThrown;
	}
	// THE FIRST IS HIS BRAIN'S TO LAND (`UseEnemyAbility`).
	while (NailsStanding > 0 && NailsStanding < Nails && Since >= NailLandsAtSeconds(NailsStanding))
	{
		Land(NailsStanding);
	}
	if (NailsStanding < Nails)
	{
		return;
	}
	PullAtTheChains(Since);
	if (!bIsATriangle)
	{
		// NO CHAINS COME, so he does not reach for them either.
		End(/*bNailsGo=*/false);
		BreakOff(ClipOfAbility(NailsAbility));
	}
	else if (!bChainsWarned)
	{
		WarnOfTheChains();
	}
	else if (Since >= ChainsStrikeAtSeconds)
	{
		ChainsStrike();
	}
}

// ---- The chains ------------------------------------------------------------------------------------------------------

FVector ACataclysmNailerCharacter::FistOf(int32 Which) const
{
	const TArray<FName>& Fists = FCataclysmVoidBodies::Nailer().FistBones;
	const FName Bone = Fists[Which == 0 ? 0 : 1];
	const USkeletalMeshComponent* Body = GetMesh();
	return Body && Body->DoesSocketExist(Bone)
		? Body->GetSocketLocation(Bone)
		: GetActorTransform().TransformPosition(FVector(40.0, Which == 0 ? 5.0 : -10.0, 120.0 - CapsuleHalfHeightCm));
}

void ACataclysmNailerCharacter::PullAtTheChains(double Since)
{
	if (!bIsATriangle || Since < ChainsInHandAtSeconds)
	{
		return;
	}
	const double Hangs = ChainsHangShare * FMath::Clamp((ChainsTautAtSeconds - Since) / (ChainsTautAtSeconds - ChainsInHandAtSeconds), 0.0, 1.0);
	for (int32 Which = 0; Which < DrawnNails.Num(); ++Which)
	{
		if (DrawnNails[Which].IsValid())
		{
			const FVector Fist = FistOf(Which);
			DrawnNails[Which]->PullFrom(Fist, static_cast<float>(FVector::Dist(Fist, NailAt[Which]) * Hangs));
		}
	}
}

void ACataclysmNailerCharacter::WarnOfTheChains()
{
	bChainsWarned = true;
	const FVector Middle = MiddleOfTheTriangle();
	// HOW FAR THE TRIANGLE REACHES each way from its middle: to the nearest of its three sides that way.
	constexpr int32 Rays = 72;
	TArray<float> Reach;
	Reach.Reserve(Rays);
	for (int32 Ray = 0; Ray < Rays; ++Ray)
	{
		const FVector Way = FVector::ForwardVector.RotateAngleAxis(360.0 * Ray / Rays, FVector::UpVector);
		double Nearest = NailsApartCm;
		for (int32 Which = 0; Which < Nails; ++Which)
		{
			const FVector One = NailAt[Which] - Middle;
			const FVector Along = NailAt[(Which + 1) % Nails] - NailAt[Which];
			FVector Out(Along.Y, -Along.X, 0.0);
			Out = Out.GetSafeNormal2D() * (FVector::DotProduct(Out, One) < 0.0 ? -1.0 : 1.0);
			const double Towards = FVector::DotProduct(Way, Out);
			if (Towards > UE_KINDA_SMALL_NUMBER)
			{
				Nearest = FMath::Min(Nearest, FVector::DotProduct(One, Out) / Towards);
			}
		}
		Reach.Add(static_cast<float>(Nearest));
	}
	const double Left = BeganAtSeconds + ChainsStrikeAtSeconds - GetWorld()->GetTimeSeconds();
	MarkUntilTheStrike(NailsAbility, ACataclysmTelegraphMarker::ShowReach(this, Middle, Reach, static_cast<float>(FMath::Max(Left, 0.05))));
}

void ACataclysmNailerCharacter::ChainsStrike()
{
	const UWorld* World = GetWorld();
	DragsTo = MiddleOfTheTriangle();
	for (int32 Which = 0; Which < DrawnNails.Num(); ++Which)
	{
		if (DrawnNails[Which].IsValid())
		{
			// SEEN AS THEY STRIKE AND AS LONG AS THEY DRAG. The nails stay for so long, and those to his fists are let go.
			DrawnNails[Which]->ChainTo(NailAt[(Which + 1) % Nails]);
			DrawnNails[Which]->TearOutTo(DragsTo);
		}
	}
	DrawnNails.Reset();
	ThrownUpByItsBlow.Reset();
	for (int32 Which = 0; Which < Nails; ++Which)
	{
		const FVector Along = NailAt[(Which + 1) % Nails] - NailAt[Which];
		for (int32 Part = 0; Part < DragsASide; ++Part)
		{
			ThrowUp(DragPath, NailAt[Which] + Along * Part / DragsASide, Along.Rotation().Yaw,
					static_cast<float>(Along.Size2D() / DragsASide / DragMadeCm));
		}
		ThrowUp(SparksPath, NailAt[Which] + FVector(0.0, 0.0, 10.0), (DragsTo - NailAt[Which]).Rotation().Yaw, SparksScale);
	}

	LastChainsCaught = 0;
	BeingDragged.Reset();
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(ChainsTags);
	for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(World, this, DragsTo + FVector(0.0, 0.0, 90.0), NailsApartCm))
	{
		if (IsInTheTriangle(One->GetActorLocation(), One->GetSimpleCollisionRadius()))
		{
			UCataclysmSkillEffects::ApplyHit(this, One, ChainsDamagePercent, HitTags);
			BeingDragged.Add(One);
			++LastChainsCaught;
		}
	}
	DragBeganAtSeconds = DraggedLastAtSeconds = World->GetTimeSeconds();
	End(/*bNailsGo=*/true);
}

void ACataclysmNailerCharacter::Drag()
{
	if (BeingDragged.IsEmpty())
	{
		return;
	}
	const double Time = GetWorld()->GetTimeSeconds();
	// FAST ENOUGH FROM A NAIL, and never longer than the drag lasts, however long this frame was. As the Angler's.
	const double Now = FMath::Min(Time, DragBeganAtSeconds + DragSeconds);
	const float Step = static_cast<float>(Now - DraggedLastAtSeconds) * NailsApartCm / DragSeconds;
	DraggedLastAtSeconds = Now;
	for (const TWeakObjectPtr<AActor>& One : BeingDragged)
	{
		if (One.IsValid() && !UCataclysmSkillEffects::IsDead(One.Get()))
		{
			UCataclysmSkillEffects::DrawSteadily(this, One.Get(), DragsTo, Step);
		}
	}
	if (Time >= DragBeganAtSeconds + DragSeconds)
	{
		BeingDragged.Reset();
	}
}

void ACataclysmNailerCharacter::End(bool bNailsGo)
{
	for (const TWeakObjectPtr<ACataclysmNailersNail>& Nail : DrawnNails)
	{
		if (Nail.IsValid() && bNailsGo)
		{
			Nail->Destroy();
		}
	}
	DrawnNails.Reset();
	DismissOwnMarkers();
	BeganAtSeconds = -1.0;
	ThrownAt.Reset();
	NailsWarned = NailsThrown = NailsStanding = 0;
	bChainsWarned = bIsATriangle = false;
}

void ACataclysmNailerCharacter::HandleDeath()
{
	Super::HandleDeath();
	if (UCataclysmSkillEffects::IsDead(this))
	{
		BeingDragged.Reset();
		End(/*bNailsGo=*/true);
	}
}

void ACataclysmNailerCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	End(/*bNailsGo=*/true);
	Super::EndPlay(Reason);
}

// ---- A nail as it is drawn -------------------------------------------------------------------------------------------

const TCHAR* const ACataclysmNailersNail::ModelPath = TEXT("/Game/Creatures/Nailer/SM_Nailer_Nail.SM_Nailer_Nail");
// DEATH'S RUSTED CHAIN, a metre of it from nought along plus X. Its own material moves it for a skill, so it wears a still one here.
const TCHAR* const ACataclysmNailersNail::ChainPath = TEXT("/Game/Models/DeathThings/SM_Death_chain.SM_Death_chain");
const TCHAR* const ACataclysmNailersNail::ChainMaterialPath = TEXT("/Game/Creatures/Nailer/M_Nailer_Chain.M_Nailer_Chain");

ACataclysmNailersNail::ACataclysmNailersNail()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Floor")));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	const auto Wears = [this](UStaticMeshComponent* Made)
	{
		Made->SetupAttachment(RootComponent);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Cylinder.Succeeded())
		{
			Made->SetStaticMesh(Cylinder.Object);
		}
	};
	Shaft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shaft"));
	Wears(Shaft);
	Chain = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Chain"));
	Wears(Chain);
	ToHisFist = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ToHisFist"));
	Wears(ToHisFist);
}

void ACataclysmNailersNail::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Nail = FCataclysmReadyAssets::Get<UStaticMesh>(ModelPath))
	{
		bOwnNail = true;
		Shaft->SetStaticMesh(Nail);
	}
	UStaticMesh* Links = FCataclysmReadyAssets::Get<UStaticMesh>(ChainPath);
	UMaterialInterface* Iron = FCataclysmReadyAssets::Get<UMaterialInterface>(ChainMaterialPath);
	if (Links && Iron)
	{
		bOwnChain = true;
		for (UInstancedStaticMeshComponent* One : {Chain.Get(), ToHisFist.Get()})
		{
			One->SetStaticMesh(Links);
			One->SetMaterial(0, Iron);
		}
	}
}

ACataclysmNailersNail* ACataclysmNailersNail::Throw(UWorld* World, const FVector& Hand, const FVector& Feet)
{
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmNailersNail* Nail = World ? World->SpawnActor<ACataclysmNailersNail>(Hand, FRotator::ZeroRotator, Spawn) : nullptr;
	if (Nail)
	{
		Nail->From = Hand;
		Nail->To = Feet;
		Nail->ShowTheShaft(Hand, Feet - Hand);
		// GONE BY ITSELF, whatever becomes of who threw it.
		Nail->SetLifeSpan(FliesSeconds + ACataclysmNailerCharacter::NailsStaySeconds);
	}
	return Nail;
}

void ACataclysmNailersNail::ShowTheShaft(const FVector& Head, const FVector& Points)
{
	const FVector Way = Points.GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
	const FVector Middle = Head + Way * (LongCm / 2.0);
	if (bOwnNail)
	{
		Shaft->SetWorldLocationAndRotation(Middle, Way.ToOrientationQuat());
		return;
	}
	// THE ENGINE'S CYLINDER is a metre across and a metre high round its middle.
	Shaft->SetWorldLocationAndRotation(Middle, FRotationMatrix::MakeFromZ(Way).ToQuat());
	Shaft->SetWorldScale3D(FVector(ThickCm, ThickCm, LongCm) / 100.0);
}

FVector ACataclysmNailersNail::HeadAsItStands() const
{
	return To + FVector(0.0, 0.0, HighCm);
}

void ACataclysmNailersNail::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (TornForSeconds >= 0.0f)
	{
		TornForSeconds += DeltaSeconds;
		const double Share = FMath::Clamp(TornForSeconds / TornSeconds, 0.0f, 1.0f);
		// ITS HEAD FIRST, as the chain on it pulls. Then it is gone, and the chains still drag for a while.
		ShowTheShaft(FMath::Lerp(HeadAsItStands(), TornTo + FVector(0.0, 0.0, HighCm), Share),
					 FMath::Lerp(FVector::DownVector, (To - TornTo).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector), Share));
		Shaft->SetVisibility(Share < 1.0);
		return;
	}
	if (Stands())
	{
		return;
	}
	FlownForSeconds = FMath::Min(FlownForSeconds + DeltaSeconds, FliesSeconds);
	const double Share = FlownForSeconds / FliesSeconds;
	SetActorLocation(FMath::Lerp(From, To, Share));
	// POINT FIRST, and it turns down only at the end of its way.
	const FVector Flies = (To - From).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
	ShowTheShaft(FMath::Lerp(From, HeadAsItStands(), Share), FMath::Lerp(Flies, FVector::DownVector, FMath::Pow(Share, 4.0)));
}

void ACataclysmNailersNail::Lay(UInstancedStaticMeshComponent& Links, const FVector& Begins, const FVector& Ends, float SagsCm) const
{
	const double Long = FVector::Dist(Begins, Ends);
	const int32 Pieces = FMath::Max(1, FMath::RoundToInt32(Long / ChainPieceCm));
	const auto At = [&](int32 Which)
	{
		const double Share = static_cast<double>(Which) / Pieces;
		return FMath::Lerp(Begins, Ends, Share) - FVector(0.0, 0.0, SagsCm * 4.0 * Share * (1.0 - Share));
	};
	TArray<FTransform> Stand;
	Stand.Reserve(Pieces);
	for (int32 Which = 0; Which < Pieces; ++Which)
	{
		const FVector One = At(Which);
		const FVector Way = At(Which + 1) - One;
		Stand.Add(bOwnChain
			? FTransform(Way.ToOrientationQuat(), One, FVector(Way.Size() / ChainPieceCm, 1.0, 1.0))
			: FTransform(FRotationMatrix::MakeFromZ(Way).ToQuat(), One + Way / 2.0, FVector(ChainThickCm, ChainThickCm, Way.Size()) / 100.0));
	}
	if (Links.GetInstanceCount() == Pieces)
	{
		Links.BatchUpdateInstancesTransforms(0, Stand, /*bWorldSpace=*/true, /*bMarkRenderStateDirty=*/true, /*bTeleport=*/true);
		return;
	}
	Links.ClearInstances();
	Links.AddInstances(Stand, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/true);
}

bool ACataclysmNailersNail::IsChained() const
{
	return Chain->GetInstanceCount() > 0;
}

bool ACataclysmNailersNail::IsPulled() const
{
	return ToHisFist->GetInstanceCount() > 0;
}

void ACataclysmNailersNail::ChainTo(const FVector& OtherFeet)
{
	Lay(*Chain, HeadAsItStands(), OtherFeet + FVector(0.0, 0.0, HighCm), 0.0f);
}

void ACataclysmNailersNail::PullFrom(const FVector& Fist, float SagsCm)
{
	Lay(*ToHisFist, HeadAsItStands(), Fist, SagsCm);
}

void ACataclysmNailersNail::TearOutTo(const FVector& Where)
{
	TornTo = Where;
	TornForSeconds = 0.0f;
	ToHisFist->ClearInstances();
	SetLifeSpan(ACataclysmNailerCharacter::DragSeconds);
}
