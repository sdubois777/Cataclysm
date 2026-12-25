// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmAnglerCharacter.h"

#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmVoidBodies.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

// THE LICH'S BOLT'S, a spell that flies. The pull strikes an area at once, from afar, as the Void Nexus's Devour.
const TCHAR* ACataclysmAnglerCharacter::BoltTags = TEXT("Type.Spell, Type.Projectile");
const TCHAR* ACataclysmAnglerCharacter::PullTags = TEXT("Type.AOE.PointBlank, Type.Ranged");

ACataclysmAnglerCharacter::ACataclysmAnglerCharacter()
{
	ArchetypeRow = TEXT("Angler");
	const FCataclysmVoidBody& Body = FCataclysmVoidBodies::Angler();
	CreatureLabel = TEXT("Angler");
	BodyMeshPath = Body.MeshPath;
	AnimationFolder = Body.AnimationFolder;
	IdleClipName = Body.Idle;
	JogClipName = Body.Walk;
	DeathClipNames = {Body.Death};
	for (const TCHAR* Attack : {TEXT("Pull"), TEXT("Bolt")})
	{
		const FCataclysmVoidClip* Clip = Body.ClipOf(Attack);
		AbilityClipNames.Add(Clip ? Clip->Clip : nullptr);
		AbilityReleaseSeconds.Add(Clip ? Clip->StrikeSeconds : 0.0f);
	}
	AbilitiesItStandsFor = {PullAbility, BoltAbility};
	BodyScale = Body.MeshScale;
	AuthoredJogSpeedCmPerSecond = Body.WalkSpeedCmPerSecond;
	LoopBlendSeconds = Body.LoopBlendSeconds;
	CapsuleHalfHeightCm = Body.CapsuleHalfHeightCm;
	SetHitReactionClipsIn(Body.AnimationFolder, Body.Struck[0], Body.Struck[1], Body.Struck[2], Body.Struck[3]);

	MeleeReachCm = BoltRangeCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = AnglerNoticeRadiusCm;
	GetCapsuleComponent()->InitCapsuleSize(Body.CapsuleRadiusCm, Body.CapsuleHalfHeightCm);
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

TArray<FCataclysmEnemyAbility> ACataclysmAnglerCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Pull;
	Pull.Name = TEXT("Pull");
	Pull.MaxRangeCm = PullRangeCm;
	Pull.CooldownSeconds = PullCooldownSeconds;
	Pull.WindUpSeconds = PullWindUpSeconds;
	Pull.DamagePercent = PullDamagePercent;
	Pull.Shape = ECataclysmSkillShape::Strike;
	Pull.MarkerRadiusCm = PullRadiusCm;
	// IT DRAWS ITS OWN, because the circle lies neither round itself nor round its target.
	Pull.bDrawsNoMarker = true;

	// HELD BACK, by a phase no fight reaches, while another pull is on this floor, where a wall would stop the drag, and at
	// a player who stands in the group already.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr)
	{
		const ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld());
		FVector Place;
		// THE SEARCH FOR A PLACE LAST, and for nobody out of its range: it asks every creature of the floor.
		const bool bNear = FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) <= PullRangeCm;
		if ((Mode && !Mode->APullMayBegin()) || (bNear && !FindsAPlaceFor(*Target, Place)))
		{
			Pull.Phase = PhaseNeverReached;
		}
	}

	FCataclysmEnemyAbility Bolt;
	Bolt.Name = TEXT("Bolt");
	Bolt.MaxRangeCm = BoltRangeCm;
	Bolt.WindUpSeconds = BoltWindUpSeconds;
	Bolt.DamagePercent = BoltDamagePercent;
	Bolt.Shape = ECataclysmSkillShape::Projectile;
	Bolt.bArcsOntoItsTarget = false;
	Bolt.MarkerRadiusCm = BoltRadiusCm;
	// A QUICK CAST, as the Lich's: the bolt in flight is the warning.
	Bolt.bDrawsNoMarker = true;
	Bolt.bIsBasicAttack = true;
	return {Pull, Bolt};
}

bool ACataclysmAnglerCharacter::FindsAPlaceFor(const AActor& Target, FVector& OutPlace) const
{
	// THE GROUP NEAREST TO WHOM IT PULLS, by the middle of those of it that live. ITSELF WHEN THERE IS NONE.
	const FVector From = FeetOf(&Target);
	const FVector Own = FeetOf(this);
	FVector To = Own + FVector(From.X - Own.X, From.Y - Own.Y, 0.0).GetClampedToMaxSize(PullBeforeItselfCm);
	if (const ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld()))
	{
		TMap<int32, TPair<FVector, int32>> Groups;
		for (const TObjectPtr<ACataclysmEnemyCharacter>& One : Mode->FloorEnemies)
		{
			if (IsValid(One) && One->PackGroup != INDEX_NONE && !One->IsA<ACataclysmAnglerCharacter>()
				&& One->GetGenericTeamId() == GetGenericTeamId() && !One->TakesNoHostileAction()
				&& !UCataclysmSkillEffects::IsDead(One))
			{
				TPair<FVector, int32>& Group = Groups.FindOrAdd(One->PackGroup, {FVector::ZeroVector, 0});
				Group.Key += One->GetActorLocation();
				++Group.Value;
			}
		}
		double Nearest = TNumericLimits<double>::Max();
		for (const TPair<int32, TPair<FVector, int32>>& Group : Groups)
		{
			const FVector Middle = Group.Value.Key / Group.Value.Value;
			if (const double Away = FVector::Dist2D(Middle, From); Away < Nearest)
			{
				Nearest = Away;
				To = Middle;
			}
		}
	}
	const FVector Way(To.X - From.X, To.Y - From.Y, 0.0);
	// NOT PAST THEM, when they stand nearer than that already.
	const float Along = static_cast<float>(FMath::Min(Way.Size(), static_cast<double>(PullMiddleFromThePlayerCm)));
	OutPlace = From + Way.GetSafeNormal() * Along;
	// AND NOT AT ALL WHEN THEY STAND SO NEAR that the warning is too short to walk out of the circle.
	return Along >= PullMiddleAtLeastCm && ACataclysmDungeonFloor::FloorAlong(GetWorld(), From, Way, Along) >= Along;
}

void ACataclysmAnglerCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != PullAbility || !Target)
	{
		return;
	}
	Light.Grow(PullWindUpSeconds, DragSeconds);
	// THE THREADS' FILES, over the warning.
	FCataclysmReadyAssets::LoadAhead(FCataclysmVoidForms::FilesOf({ECataclysmVoidForm::Threads}), /*bWait=*/false);
	FindsAPlaceFor(*Target, PullPlace);
	PullPlace = ACataclysmEnemyController::FloorUnder(this, PullPlace);
	if (ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld()))
	{
		// ONE THAT IS STOPPED, by its death or a stun, still takes its time from the others.
		Mode->NoteAPull(PullWindUpSeconds + DragSeconds + RestAfterAPullSeconds);
	}
	MarkUntilTheStrike(PullAbility, ACataclysmTelegraphMarker::ShowCircle(
		this, PullPlace, PullRadiusCm, PullWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
}

FVector ACataclysmAnglerCharacter::ShotLeavesFrom(const FVector& AimedAt) const
{
	const FCataclysmVoidBody& Body = FCataclysmVoidBodies::Angler();
	const FVector Way = FVector(AimedAt.X - GetActorLocation().X, AimedAt.Y - GetActorLocation().Y, 0.0);
	// THE TABLE'S MEASURES are those of a body of its ordinary size; a higher rung is larger.
	const double Size = GetActorScale3D().X;
	const double Ahead = FMath::Clamp(Way.Size() - 100.0, 0.0, Body.ShotAheadCm * Size);
	return GetActorLocation() + Way.GetSafeNormal() * Ahead + FVector(0.0, 0.0, Body.ShotAboveMiddleCm * Size);
}

void ACataclysmAnglerCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (Index == BoltAbility)
	{
		LastShotFired = ACataclysmProjectile::Fire(
			this, ShotLeavesFrom(AimedAt), AimedAt,
			BoltRadiusCm, BoltSpeedCmPerSecond, /*InPierce=*/0, /*bInReturns=*/false, BoltDamagePercent,
			UCataclysmSkillShapes::TagsFromCell(BoltTags), /*bInBurns=*/false, /*InBodyMesh=*/nullptr,
			/*InFlightSeconds=*/0.0f, /*InCritChancePercent=*/-1.0f, /*InSkillHealthCostPercent=*/-1.0f,
			/*InFiringSkill=*/nullptr, /*bInQuickCast=*/true);
		return;
	}
	if (Index != PullAbility)
	{
		return;
	}
	if (OwnMarkersAbility != PullAbility)
	{
		// WITH NO WARNING OF ITS OWN, as an echo of the past makes its one attack: where it was aimed.
		PullPlace = AimedAt;
	}
	DismissOwnMarkers();
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(PullTags);
	LetGoOfThem();
	for (AActor* One : UCataclysmTargeting::FindEnemiesInSphere(World, this, PullPlace + FVector(0.0, 0.0, 90.0),
																PullRadiusCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, One, PullDamagePercent, HitTags);
		BeingDragged.Add(One);
	}
	DragBeganAtSeconds = DraggedLastAtSeconds = World->GetTimeSeconds();
	ShowTheThreads();
}

FVector ACataclysmAnglerCharacter::PullingHandAt() const
{
	const USkeletalMeshComponent* Body = GetMesh();
	const FName Hand = FCataclysmVoidBodies::Angler().PullingHandBone;
	return Body && Body->DoesSocketExist(Hand) ? Body->GetSocketLocation(Hand) : GetActorLocation();
}

namespace CataclysmAnglerFile
{
	/** Where threads stick: on the side of the chest that is turned to the hand, and not in the middle of the body. */
	FVector StickTo(const AActor& One, const FVector& Hand)
	{
		const FVector Chest = FCataclysmBodySlide::ChestSeenAt(One);
		return Chest + (Hand - Chest).GetSafeNormal() * One.GetSimpleCollisionRadius() * 0.4;
	}
}

void ACataclysmAnglerCharacter::ShowTheThreads()
{
	const FVector Hand = PullingHandAt();
	for (const TWeakObjectPtr<AActor>& One : BeingDragged)
	{
		FThreads& Its = Threads.AddDefaulted_GetRef();
		// WHO DIED OF THE BLOW OR CANNOT BE MOVED IS NOT DRAGGED.
		if (!One.IsValid() || UCataclysmSkillEffects::IsDead(One.Get()) || UCataclysmSkillEffects::RefusesToBeMoved(this, One.Get()))
		{
			continue;
		}
		FCataclysmBodySlide::Lean(One.Get(), Hand, DragSeconds);
		FCataclysmVoidFormAsk Ask;
		Ask.Form = ECataclysmVoidForm::Threads;
		Ask.At = CataclysmAnglerFile::StickTo(*One, Hand);
		Ask.Toward = Hand;
		Ask.SizeCm = ThreadsSizeCm;
		// THEY STAY UNTIL IT LETS GO. With a time of their own they would slide along their way by themselves.
		Ask.Seconds = 0.0f;
		// THERE AT ONCE, IN FULL LENGTH: they shoot out of the body they hold, and here they come from the hand.
		Ask.LateSeconds = -0.13f;
		Its.Look = FCataclysmVoidForms::Show(*this, {Ask});
		Its.ShownAs = (Ask.Toward - Ask.At).ToOrientationQuat();
	}
}

void ACataclysmAnglerCharacter::MoveTheThreads()
{
	const FVector Hand = PullingHandAt();
	for (int32 Index = 0; Index < Threads.Num(); ++Index)
	{
		ACataclysmModelLook* Look = Threads[Index].Look.Get();
		const AActor* One = BeingDragged.IsValidIndex(Index) ? BeingDragged[Index].Get() : nullptr;
		if (!Look)
		{
			continue;
		}
		if (!One || UCataclysmSkillEffects::IsDead(One))
		{
			Look->BreakIntoDots(ThreadsSnapSeconds);
			continue;
		}
		const FVector At = CataclysmAnglerFile::StickTo(*One, Hand);
		const FVector Way = Hand - At;
		Look->SetActorLocationAndRotation(At, Way.ToOrientationQuat() * Threads[Index].ShownAs.Inverse());
		Look->SetLength(static_cast<float>(Way.Size()));
	}
}

void ACataclysmAnglerCharacter::LetGoOfThem()
{
	for (const FThreads& One : Threads)
	{
		if (ACataclysmModelLook* Look = One.Look.Get())
		{
			Look->BreakIntoDots(ThreadsSnapSeconds);
		}
	}
	Threads.Reset();
	for (const TWeakObjectPtr<AActor>& One : BeingDragged)
	{
		FCataclysmBodySlide::EndLean(One.Get());
	}
	BeingDragged.Reset();
}

void ACataclysmAnglerCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	LetGoOfThem();
	Super::EndPlay(Reason);
}

void ACataclysmAnglerCharacter::StepItsOwnRules()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (BeingDragged.IsEmpty() && (!Brain || Brain->WindingUpAbility != PullAbility))
	{
		// NO PULL ANY MORE, or one that caught nobody or was broken off.
		Light.Fall();
	}
	Light.Step(GetMesh(), static_cast<float>(World->GetTimeSeconds() - LightSteppedAtSeconds));
	LightSteppedAtSeconds = World->GetTimeSeconds();
	if (BeingDragged.IsEmpty())
	{
		return;
	}
	// FAST ENOUGH FROM THE CIRCLE'S EDGE, and never longer than the drag lasts, however long this frame was.
	const double Now = FMath::Min(World->GetTimeSeconds(), DragBeganAtSeconds + DragSeconds);
	const float Step = static_cast<float>(Now - DraggedLastAtSeconds) * PullRadiusCm / DragSeconds;
	DraggedLastAtSeconds = Now;
	for (const TWeakObjectPtr<AActor>& One : BeingDragged)
	{
		if (One.IsValid() && !UCataclysmSkillEffects::IsDead(One.Get()))
		{
			UCataclysmSkillEffects::DrawSteadily(this, One.Get(), PullPlace, Step);
		}
	}
	MoveTheThreads();
	if (World->GetTimeSeconds() >= DragBeganAtSeconds + DragSeconds)
	{
		LetGoOfThem();
	}
}

void ACataclysmAnglerCharacter::HandleDeath()
{
	Super::HandleDeath();
	if (UCataclysmSkillEffects::IsDead(this))
	{
		LetGoOfThem();
		FCataclysmVoidLight::GoOut(GetMesh());
	}
}
