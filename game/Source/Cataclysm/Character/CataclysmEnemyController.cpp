// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmEnemyController.h"
#include "Dungeon/CataclysmSupplyWagon.h"
#include "UObject/ObjectKey.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "GameFramework/Character.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmCastEffect.h"
// For announcing a creature's ability as a skill used. Issue #41, slice 4.
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
// For whether a minion is a living bomb, whose contact is measured body to body. 2026-11-27.
#include "AbilitySystem/CataclysmDetonation.h"
// For the walking surface under an aim point. Issue #2878.
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmMadnessSpread.h"
#include "AbilitySystem/CataclysmSilence.h"
// For the target a gadget takes when its summoner's row says the most health. Ruled 2026-10-13.
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmTargeting.h"
// For the creature a taunt sends this one at. Warlord's Will's six-piece, ruled 2026-10-17 and 2026-10-18.
#include "AbilitySystem/CataclysmTaunt.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmCharacterBase.h"
// The charge lives on the enemy subclass rather than the shared base, so the
// brain has to know about it to ask whether one is running. Issue #499.
#include "Character/CataclysmEnemyCharacter.h"
// For Death's Shadow Step, which a creature's attack reveals. 2026-11-24.
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmHitLog.h"
#include "Character/CataclysmMinionThreat.h"
// The player's body, which every melee reach is designed against. Issue #2706.
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSiegeWeaponCharacter.h"
#include "Character/CataclysmTargetCandidates.h"
#include "Character/CataclysmTimerSpread.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Items/CataclysmDroppedItem.h"
#include "Player/CataclysmPlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
#include "EngineUtils.h"
// The crowd every creature walks in, and the manager that simulates it. Issue #761.
#include "Navigation/CrowdFollowingComponent.h"
#include "Navigation/CrowdManager.h"
#include "Navigation/PathFollowingComponent.h"
#include "Cataclysm.h"
#include "TimerManager.h"
#include "Save/CataclysmSaveWriter.h"
#include "ProfilingDebugging/CsvProfiler.h"

// WHAT A CSV PROFILE CAPTURE RECORDS OF THE THINKING. Issue #1543. The capture of
// the project owner's Horde session showed a wave's thinking landing in one
// frame, and could not show what inside a pass cost the time, because nothing
// here was named to the profiler. Four figures are now:
// `CataclysmAI/ThinkPasses`, how many passes the timer ran in a frame;
// `CataclysmAI/Think`, how long all the passes in that frame took together,
// which a capture writes as `CataclysmAI/GameThread/Think`;
// `Exclusive/GameThread/EnemyTargetSearch`, how much of that was the search for
// the nearest target; and `CataclysmAI/TargetListRebuilds`, how many times that
// search's lists were rebuilt in the frame, recorded in
// CataclysmTargetCandidates.cpp for issue #1547. Nothing is recorded unless a
// capture is running, and a build without the profiler compiles them out.
CSV_DEFINE_CATEGORY(CataclysmAI, true);

namespace
{
	/** Spreads the first thinking passes of each world's creatures. See `FirstThinkDelaySeconds` in the header. */
	FCataclysmTimerSpread GCataclysmFirstThinks;

	/** How far a boss's search for somebody in its own room reaches, in centimetres: past the corner of every floor. */
	constexpr float BossRoomSearchCm = 100000.0f;
}

// A DETOUR CROWD AGENT RATHER THAN A PLAIN PATH FOLLOWER. Issue #761; see the
// header for the design's sentence and for the subobject's name.
ACataclysmEnemyController::ACataclysmEnemyController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCrowdFollowingComponent>(
		TEXT("PathFollowingComponent")))
{
	// Nothing to do per frame. Think() runs on a timer; see the class comment.
	PrimaryActorTick.bCanEverTick = false;

	// A monster turns to face where it is walking, like the player character
	// does. Without this the pawn slides sideways while facing its old
	// direction, which reads as the movement not working.
	bSetControlRotationFromPawnOrientation = false;
}

ACataclysmCharacterBase* ACataclysmEnemyController::Body() const
{
	return Cast<ACataclysmCharacterBase>(GetPawn());
}

void ACataclysmEnemyController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// WHERE IT STARTED, RECORDED ONCE. Roaming is a circle around this, so a
	// character left alone wanders around where it was put rather than
	// random-walking across the level. Taken here rather than at the first roam
	// because by then it may have chased something a long way, and "where it
	// started" would silently come to mean "where it gave up".
	if (InPawn)
	{
		RoamAnchor = InPawn->GetActorLocation();
		bHasRoamAnchor = true;
	}

	if (UWorld* World = GetWorld())
	{
		// STAGGERED RATHER THAN ONE INTERVAL FOR EVERYONE. Issue #1543. See
		// `FirstThinkDelaySeconds` in the header for what the old delay did to a
		// Horde wave, and why the spread is a golden-ratio sequence rather than a
		// random draw.
		World->GetTimerManager().SetTimer(
			ThinkTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				// COUNTED IN A CSV PROFILE CAPTURE as `CataclysmAI/ThinkPasses`,
				// the number of passes the timer ran in each frame. It is what
				// shows whether a wave still thinks all in one frame. Nothing
				// is recorded unless a capture is running.
				CSV_CUSTOM_STAT(CataclysmAI, ThinkPasses, 1,
								ECsvCustomStatOp::Accumulate);
				Think();
			}),
			ThinkIntervalSeconds, /*bLoop=*/true,
			/*InFirstDelay=*/GCataclysmFirstThinks.NextFirstDelaySeconds(World, ThinkIntervalSeconds));
	}

	// AFTER `Super::OnPossess`, WHICH IS WHERE THE CROWD IS JOINED:
	// `AAIController::OnPossess` calls `PathFollowingComponent->Initialize()`.
	LeaveTheCrowdIfItWasNotTakenIn();
}

void ACataclysmEnemyController::LeaveTheCrowdIfItWasNotTakenIn()
{
	UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(GetPathFollowingComponent());
	if (!Crowd || !Crowd->IsCrowdSimulationEnabled())
	{
		return;
	}

	// NO MANAGER, NOTHING TO DO. A world without a navigation system has none, and
	// the component has already set itself to `Disabled` there.
	UCrowdManager* Manager = UCrowdManager::GetCurrent(GetWorld());
	if (!Manager)
	{
		return;
	}

	// TAKEN IN MEANS GIVEN A SLOT IN THE DETOUR CROWD, which is what
	// `UCrowdManager::IsAgentValid` answers. A registered agent without one is
	// never moved: the manager applies the crowd's velocity only to agents it
	// holds, and a crowd-mode component asks nothing else to move it.
	if (Manager->IsAgentValid(Crowd))
	{
		return;
	}

	// SAID IN THE LOG, because a creature that walks without avoiding the others
	// looks exactly like one whose crowd is working badly.
	UE_LOG(LogCataclysm, Warning,
		TEXT("%s was not taken into the crowd (%s), so it walks without crowd "
			 "avoidance. Issue #761."),
		*GetNameSafe(GetPawn()),
		Manager->GetNavData()
			? TEXT("the crowd is full: see MaxAgents in game/Config/DefaultEngine.ini")
			: TEXT("there is no navigation mesh for the crowd to walk on"));

	// `SetCrowdSimulationState` REFUSES UNLESS PATH FOLLOWING IS IDLE, which it
	// is on possession: no walk has been ordered yet, because `Think` first runs
	// from the timer set above. Taking it out of crowd mode also unregisters it.
	Crowd->SetCrowdSimulationState(ECrowdSimulationState::Disabled);
}

void ACataclysmEnemyController::LeaveTheCrowdAtDeath()
{
	// NOT IN CROWD MODE, NOTHING TO LEAVE: a world with no crowd manager, where
	// the component switched itself off, or a body the crowd never took in,
	// which `LeaveTheCrowdIfItWasNotTakenIn` already took out.
	UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(GetPathFollowingComponent());
	if (!Crowd || Crowd->GetCrowdSimulationState() == ECrowdSimulationState::Disabled)
	{
		return;
	}

	// THE WALK FIRST, because `SetCrowdSimulationState` refuses while path
	// following is anything but idle, and a creature can die mid-stride.
	// `AbortMove` resets the component to idle before it returns.
	StopMovement();

	// AND OUT OF THE CROWD, the same call `LeaveTheCrowdIfItWasNotTakenIn` makes:
	// it unregisters the agent from the manager and frees its Detour slot.
	Crowd->SetCrowdSimulationState(ECrowdSimulationState::Disabled);
}

void ACataclysmEnemyController::LeaveTheCrowdAsTheGuide()
{
	bGuideLeftTheCrowd = true;
	UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(GetPathFollowingComponent());
	if (!Crowd || Crowd->GetCrowdSimulationState() == ECrowdSimulationState::Disabled)
	{
		return;
	}
	// THE WALK FIRST, for `LeaveTheCrowdAtDeath`'s reason: the state is refused while path following is not idle.
	StopMovement();
	Crowd->SetCrowdSimulationState(ECrowdSimulationState::Disabled);
	UE_LOG(LogCataclysm, Log, TEXT("Demonic Guide: %s leaves the crowd, so no body near it steers it aside"),
		   *GetNameSafe(GetPawn()));
}

void ACataclysmEnemyController::KeepTheBearersPlaceInTheCrowd(bool bInTheCrowd)
{
	const ECrowdSimulationState Wanted =
		bInTheCrowd ? ECrowdSimulationState::Enabled : ECrowdSimulationState::Disabled;
	UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(GetPathFollowingComponent());
	if (!Crowd || Crowd->GetCrowdSimulationState() == Wanted)
	{
		return;
	}
	StopMovement(); // The state is refused while path following is not idle.
	Crowd->SetCrowdSimulationState(Wanted);
}

bool ACataclysmEnemyController::IsDrivenByACrowdAgent(const AActor* Actor)
{
	// NAMED SO AS TO HIDE NOTHING: `Body` is a member function of this class, and
	// a local that hides a member draws the compiler's shadow-variable warning.
	const APawn* ItsPawn = Cast<APawn>(Actor);
	const AAIController* ItsDriver = ItsPawn ? Cast<AAIController>(ItsPawn->GetController()) : nullptr;
	return ItsDriver && Cast<UCrowdFollowingComponent>(ItsDriver->GetPathFollowingComponent()) != nullptr;
}

FPathFollowingRequestResult ACataclysmEnemyController::MoveTo(const FAIMoveRequest& MoveRequest,
															  FNavPathSharedPtr* OutPath)
{
	// STEERING OFF FOR A WALK AT ANOTHER CROWD MEMBER, ON FOR EVERY OTHER WALK.
	// Issue #761; the header says why. `GetGoalActor` answers null for a walk to
	// a point, so a point is steered for.
	if (UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(GetPathFollowingComponent()))
	{
		Crowd->SuspendCrowdSteering(IsDrivenByACrowdAgent(MoveRequest.GetGoalActor()));
	}

	// COUNTED BEFORE IT IS MADE, so a walk a world with no navigation could not make is still one the brain ordered.
	++MovesOrdered;
	const FPathFollowingRequestResult Result = Super::MoveTo(MoveRequest, OutPath);
	// KEPT FOR THE LEASH'S LOG LINES, issue #3024: what the last walk asked answered, and when one was last accepted.
	bAnyMoveAsked = true;
	LastMoveResult = Result.Code;
	if (Result.Code == EPathFollowingRequestResult::RequestSuccessful && GetWorld())
	{
		LastMoveAcceptedAt = GetWorld()->GetTimeSeconds();
	}
	return Result;
}

float ACataclysmEnemyController::FirstThinkDelaySeconds(uint32 PossessionsBefore)
{
	return FCataclysmTimerSpread::FirstDelaySeconds(ThinkIntervalSeconds, PossessionsBefore);
}

float ACataclysmEnemyController::SecondsUntilNextThink() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimerManager().GetTimerRemaining(ThinkTimer) : -1.0f;
}

float ACataclysmEnemyController::SecondsBetweenThinks() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimerManager().GetTimerRate(ThinkTimer) : -1.0f;
}

void ACataclysmEnemyController::OnUnPossess()
{
	// The pawn is going away. Without clearing this the timer keeps firing on a
	// controller with nothing to drive, and Think() does its sphere overlap for
	// a pawn that no longer exists.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ThinkTimer);
	}

	CurrentTarget = nullptr;
	LastAction = ECataclysmBrainAction::Idle;
	NoticedLast.Reset();
	ForgetsAtSeconds = -1.0;
	StruckBy.Reset();
	StruckForgottenAtSeconds = -1.0;

	// The anchor and the roam target belong to the pawn that is leaving. A
	// controller that possesses a second pawn without clearing them would walk
	// it to a point chosen for the first one, from an anchor somewhere else
	// entirely.
	bHasRoamAnchor = false;
	bHasRoamTarget = false;
	RoamPauseUntil = 0.0f;

	// A wind-up belongs to the pawn that started it. Left set, a controller
	// that possessed a second pawn would land the first one's attack.
	WindingUpAbility = INDEX_NONE;
	AbilityLastUsedAt.Reset();

	// AND SO DOES ITS MARKER. A creature killed part way through a stomp is the
	// ordinary case here, and its circle has to go with it rather than stay on
	// the floor warning about an attack that will never arrive.
	DismissWindUpMarker();

	Super::OnUnPossess();
}

void ACataclysmEnemyController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ThinkTimer);
	}

	DismissWindUpMarker();

	Super::EndPlay(EndPlayReason);
}

int32 ACataclysmEnemyController::RoamMovesRequested = 0;
int32 ACataclysmEnemyController::RoamMovesRefused = 0;

bool ACataclysmEnemyController::IsOnTheNavigationMesh(const FVector& Point) const
{
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation OnMesh;
	return Navigation
		&& Navigation->ProjectPointToNavigation(Point, OnMesh,
												FVector(ACataclysmDungeonGameMode::DemonicGuideGoalSearchCm,
														ACataclysmDungeonGameMode::DemonicGuideGoalSearchCm, 250.0f));
}

AActor* ACataclysmEnemyController::ChooseTarget() const
{
	AActor* const There = ChooseFromWhatIsThere();
	return There ? There : NoticedEarlier();
}

bool ACataclysmEnemyController::KeepsWhomItNoticed() const
{
	const ACataclysmCharacterBase* Driven = Body();
	if (!Driven || Driven->StaysWhereItIsPut() || Driven->NoticesFromCm() <= 0.0f || UCataclysmSkillEffects::IsDead(Driven))
	{
		return false;
	}
	if (const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Driven);
		Enemy && (Enemy->HuntsOnlyThePlayer() || Enemy->bIsACataclysmArenaBoss))
	{
		return false;
	}
	// A PLAYER'S MINIONS AND THRALLS choose by their player's threat table, which has a memory of its own.
	ECataclysmThreatAgainst Side = ECataclysmThreatAgainst::Minions;
	return UCataclysmMinionThreat::PlayerSideOf(Driven, Side) == nullptr;
}

bool ACataclysmEnemyController::HasNoticedSomebody() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < ForgetsAtSeconds;
}

bool ACataclysmEnemyController::NoticesByEye() const
{
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Body());
	return Enemy && KeepsWhomItNoticed() && !Enemy->NoticesAllRound() && Enemy->SightRadiusMultiplier <= 1.0f
		&& !UCataclysmTeams::IsMaddened(Enemy)
		&& UCataclysmTeams::TeamOf(Enemy) == UCataclysmTeams::IdFor(ECataclysmTeam::Monsters);
}

bool ACataclysmEnemyController::HasAClearLineTo(const ACataclysmCharacterBase& Whom) const
{
	const ACataclysmCharacterBase* Driven = Body();
	const UWorld* World = GetWorld();
	if (!Driven || !World)
	{
		return false;
	}
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmEnemySight), /*bInTraceComplex=*/false, Driven);
	Query.AddIgnoredActor(&Whom);
	FHitResult Blocked;
	return !World->LineTraceSingleByChannel(Blocked, Driven->GetActorLocation(), Whom.GetActorLocation(), ECC_Visibility,
											Query);
}

bool ACataclysmEnemyController::SeesFromHere(const ACataclysmCharacterBase& Whom) const
{
	const ACataclysmCharacterBase* Driven = Body();
	if (!Driven)
	{
		return false;
	}
	if (UCataclysmTargetCandidates::CapsuleReachesInto(&Whom, Driven->GetActorLocation(), SensesWithinCm))
	{
		return true;
	}
	// ON THE GROUND PLANE, so a step up or down narrows nothing. The line is traced only for one inside the cone.
	const FVector Toward = (Whom.GetActorLocation() - Driven->GetActorLocation()).GetSafeNormal2D();
	static const double LeastCosine = FMath::Cos(FMath::DegreesToRadians(SeesWithinDegrees * 0.5));
	return (Toward | Driven->GetActorForwardVector().GetSafeNormal2D()) >= LeastCosine - UE_KINDA_SMALL_NUMBER
		&& HasAClearLineTo(Whom);
}

bool ACataclysmEnemyController::SharesItsRoomWith(const ACataclysmCharacterBase& Whom) const
{
	const ACataclysmEnemyCharacter* Boss = Cast<ACataclysmEnemyCharacter>(Body());
	const UWorld* World = GetWorld();
	if (!World || !Boss || !Boss->IsBoss())
	{
		return false;
	}
	const TActorIterator<ACataclysmDungeonFloor> Found(World);
	const ACataclysmDungeonFloor* Floor = Found ? *Found : nullptr;
	if (!Floor || !Floor->IsBuilt())
	{
		return false;
	}
	const FCataclysmFloorPlan& Plan = Floor->GetPlan();
	const FIntPoint Its = Floor->CellOfWorld(Boss->GetActorLocation());
	const FIntPoint Theirs = Floor->CellOfWorld(Whom.GetActorLocation());
	if (Plan.IsInBossRoom(Its))
	{
		return Plan.IsInBossRoom(Theirs);
	}
	// A FLOOR THAT IS ONE OPEN SPACE IS ONE ROOM. On the others a boss outside a boss room has its own notice distance.
	switch (Plan.Layout)
	{
	case ECataclysmFloorLayout::Arena:
	case ECataclysmFloorLayout::CataclysmBossRoom:
	case ECataclysmFloorLayout::CataclysmGraveyard:
	case ECataclysmFloorLayout::CataclysmColosseum:
	case ECataclysmFloorLayout::CataclysmNexusRoom:
		return Plan.Contains(Its) && Plan.Contains(Theirs);
	default:
		return false;
	}
}

bool ACataclysmEnemyController::IsWithinItsNotice(const ACataclysmCharacterBase& Whom) const
{
	const ACataclysmCharacterBase* Driven = Body();
	return Driven
		&& (UCataclysmTargetCandidates::CapsuleReachesInto(&Whom, Driven->GetActorLocation(), Driven->NoticesFromCm())
			|| SharesItsRoomWith(Whom));
}

bool ACataclysmEnemyController::KeepsFromForgetting(const ACataclysmCharacterBase& Whom) const
{
	if (!KeepsWhomItNoticed() || !IsWithinItsNotice(Whom))
	{
		return false;
	}
	if (!NoticesByEye())
	{
		return true;
	}
	if (!HasNoticedSomebody())
	{
		return SeesFromHere(Whom);
	}
	if (UCataclysmTargetCandidates::CapsuleReachesInto(&Whom, Body()->GetActorLocation(), SensesWithinCm)
		|| HasAClearLineTo(Whom))
	{
		return true;
	}
	// ANYBODY HOSTILE IN ITS LINE OF SIGHT KEEPS IT AWAKE, not only the nearest, which a wall may hide. Asked only then.
	const ACataclysmCharacterBase* Driven = Body();
	UCataclysmTargetCandidates* Candidates = UCataclysmTargetCandidates::In(GetWorld());
	return Candidates
		&& Candidates->NearestHostile(Driven, Driven->GetActorLocation(), Driven->NoticesFromCm(),
									  [this](const ACataclysmCharacterBase& Other) { return HasAClearLineTo(Other); });
}

bool ACataclysmEnemyController::MayGoAfter(ACataclysmCharacterBase* Whom) const
{
	if (!Whom || !KeepsWhomItNoticed() || UCataclysmSkillEffects::IsDead(Whom))
	{
		return false;
	}
	// ASKED ANEW EACH TIME, SO ONE THAT HAS VANISHED IS NOT GONE AFTER WHILE IT IS HIDDEN, and is again if it shows
	// itself within the five seconds. A body whose collision is off is found by no search, so it is not found here.
	const ACataclysmCharacterBase* Driven = Body();
	const double DistanceSquared = FVector::DistSquared(Whom->GetActorLocation(), Driven->GetActorLocation());
	return UCataclysmTargetCandidates::CapsuleReachesInto(Whom, Whom->GetActorLocation(), 1.0f)
		&& UCataclysmTargetCandidates::MayChoose(Driven, Whom, DistanceSquared);
}

AActor* ACataclysmEnemyController::StruckLatelyBy() const
{
	const UWorld* World = GetWorld();
	ACataclysmCharacterBase* Whom = Cast<ACataclysmCharacterBase>(StruckBy.Get());
	return World && World->GetTimeSeconds() < StruckForgottenAtSeconds && MayGoAfter(Whom) ? Whom : nullptr;
}

AActor* ACataclysmEnemyController::NoticedEarlier() const
{
	ACataclysmCharacterBase* Whom = Cast<ACataclysmCharacterBase>(NoticedLast.Get());
	if (!HasNoticedSomebody() || !MayGoAfter(Whom))
	{
		return nullptr;
	}
	// AND BEHIND THE VEIL DRAWS IT TO A MINION, as it draws one that sees the character.
	if (AActor* Drawn = UCataclysmCommand::MinionDrawingEnemyFrom(Whom, Body()))
	{
		return Drawn;
	}
	return Whom;
}

void ACataclysmEnemyController::NoteDamage(const AActor* Struck, AActor* DealtBy)
{
	const APawn* StruckBody = Cast<APawn>(Struck);
	ACataclysmEnemyController* Brain =
		StruckBody ? Cast<ACataclysmEnemyController>(StruckBody->GetController()) : nullptr;
	if (!Brain || !IsValid(DealtBy) || DealtBy == Struck)
	{
		return;
	}
	// ONE OF FUNEREAL PROCESSION'S BEARERS REMEMBERS THAT IT WAS STRUCK, which is what makes them set the coffin down.
	// Not when one beside it calls it: a call is no blow. Issue #3025.
	if (ACataclysmEnemyCharacter* Bearer = Cast<ACataclysmEnemyCharacter>(Brain->GetPawn());
		Bearer && Bearer->bIsAPoleBearer && UCataclysmTargeting::IsHostileTo(DealtBy, Bearer))
	{
		Bearer->bStruckAsABearer = true;
	}
	if (!Brain->KeepsWhomItNoticed())
	{
		return;
	}
	// A TRAP, A GADGET OR ANOTHER DEVICE IS NOT GONE AFTER, BUT THE ONE WHO PLACED IT (the coordinating session,
	// 2026-12-23). A minion or a thrall is gone after itself.
	AActor* Whom = DealtBy;
	if (const ACataclysmMinion* Machine = Cast<ACataclysmMinion>(DealtBy);
		Machine && (Machine->IsDeployable() || Machine->StaysWhereItIsPut()))
	{
		Whom = UCataclysmCommand::TopCommanderOf(DealtBy);
	}
	if (Cast<ACataclysmCharacterBase>(Whom) && Whom != Struck && UCataclysmTargeting::IsHostileTo(Whom, StruckBody))
	{
		Brain->Notice(Whom, /*bByItself=*/true);
		// AND WHO STRUCK IT IS KEPT APART FROM WHOM IT NOTICED, which every look renews: only this takes it off a wagon.
		if (const UWorld* World = Brain->GetWorld())
		{
			Brain->StruckBy = Whom;
			Brain->StruckForgottenAtSeconds = World->GetTimeSeconds() + ForgetsAfterSeconds;
		}
	}
}

void ACataclysmEnemyController::TellOfItsMakersNotice(const APawn* Maker, const ACataclysmCharacterBase* Brought)
{
	// NOT ASKED WHETHER THE MAKER LIVES: a body that gets up again is told what it knew when it fell.
	const ACataclysmEnemyController* Its = Maker ? Cast<ACataclysmEnemyController>(Maker->GetController()) : nullptr;
	ACataclysmEnemyController* Brain = Brought ? Cast<ACataclysmEnemyController>(Brought->GetController()) : nullptr;
	if (!Its || !Brain || !Brain->KeepsWhomItNoticed())
	{
		return;
	}
	// THE TARGET FIRST, because a boss of an arena remembers nobody: it sees everyone.
	AActor* Whom = Its->CurrentTarget.Get();
	if (!Whom && Its->HasNoticedSomebody())
	{
		Whom = Its->NoticedLast.Get();
	}
	if (Cast<ACataclysmCharacterBase>(Whom) && UCataclysmTargeting::IsHostileTo(Whom, Brought))
	{
		Brain->Notice(Whom, /*bByItself=*/false);
	}
}

bool ACataclysmEnemyController::CannotLook(const ACataclysmCharacterBase& Driven)
{
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(&Driven);
	FVector From;
	return UCataclysmSkillEffects::CannotAct(&Driven) || UCataclysmSkillEffects::IsPinned(&Driven)
		|| (Creature && Creature->IsHeld()) || UCataclysmFear::FleeSourceOf(&Driven, From);
}

void ACataclysmEnemyController::Notice(AActor* Whom, bool bByItself)
{
	const UWorld* World = GetWorld();
	if (!World || !Whom)
	{
		return;
	}
	const bool bAlreadyNoticed = HasNoticedSomebody();
	NoticedLast = Whom;
	ForgetsAtSeconds = World->GetTimeSeconds() + ForgetsAfterSeconds;
	if (bByItself && !bAlreadyNoticed)
	{
		CallThoseNear(Whom);
	}
}

void ACataclysmEnemyController::CallThoseNear(AActor* Whom) const
{
	const ACataclysmCharacterBase* Driven = Body();
	UWorld* World = GetWorld();
	if (!Driven || !World)
	{
		return;
	}
	const FVector From = Driven->GetActorLocation();
	for (TActorIterator<ACataclysmCharacterBase> It(World); It; ++It)
	{
		ACataclysmCharacterBase* Near = *It;
		if (!IsValid(Near) || Near == Driven || Near == Whom
			|| FVector::DistSquared(Near->GetActorLocation(), From) > FMath::Square(CallsWithinCm))
		{
			continue;
		}
		ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Near->GetController());
		// ONE OF ITS OWN SIDE ONLY, and one that has noticed nobody: the others keep whom they have.
		if (!Brain || !Brain->KeepsWhomItNoticed() || Brain->HasNoticedSomebody()
			|| UCataclysmTargeting::IsHostileTo(Near, Driven) || !UCataclysmTargeting::IsHostileTo(Whom, Near))
		{
			continue;
		}
		// A CLEAR LINE: a wall stops the call.
		if (HasAClearLineTo(*Near))
		{
			Brain->Notice(Whom, /*bByItself=*/false);
		}
	}
}

AActor* ACataclysmEnemyController::ChooseFromWhatIsThere() const
{
	const ACataclysmCharacterBase* Driven = Body();
	ChosenBecause = nullptr;
	if (!Driven)
	{
		return nullptr;
	}

	// A TAUNTED CREATURE TARGETS ONLY ITS TAUNTER, FOR THE TAUNT'S SECONDS, AND IT IS ASKED FIRST FOR THAT REASON.
	// Ruled 2026-10-17 by the project owner (#6) for Warlord's Will's six-piece, and 2026-10-18 (Q1): "the taunted
	// enemy targets only its taunter for the taunt's seconds, and the taunt ends at once if the taunter dies or goes".
	// WHEREVER THE TAUNTER STANDS, as an order is obeyed below, and before the order, the gadget's choice and the draw
	// of Behind the Veil, each of which a taunt outranks. `UCataclysmTaunt::TaunterOf` answers null for every creature
	// nothing taunts, and for one whose taunt has ended, and the lines below then run exactly as before.
	// THE REAPER CHOOSES THE PLAYER AND NOTHING ELSE, BEFORE A TAUNT, AN ORDER OR A DRAW, issue #2988: the owner, "ONLY
	// target the player. Right now you can distract it by throwing out a minion or gadget." The player it sees, alive and
	// on the other side; nothing when there is none.
	if (const ACataclysmEnemyCharacter* Hunter = Cast<ACataclysmEnemyCharacter>(Driven); Hunter && Hunter->HuntsOnlyThePlayer())
	{
		const float HunterSight = Driven->NoticesFromCm();
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APawn* Hunted = It->IsValid() ? (*It)->GetPawn() : nullptr;
			if (Hunted && !UCataclysmSkillEffects::IsDead(Hunted) && UCataclysmTargeting::IsHostileTo(Hunted, Driven)
				&& FVector::Dist(Hunted->GetActorLocation(), Driven->GetActorLocation()) <= HunterSight)
			{
				return Hunted;
			}
		}
		return nullptr;
	}

	// THE TWO OF FOLIE À DEUX "ATTACK ONLY EACH OTHER", a taunt or not. The Avatar of Madness, 2026-12-22.
	if (AActor* Opponent = UCataclysmMadnessSpread::OpponentOf(Driven))
	{
		return Opponent;
	}
	// AND NOT YOU HOLDS AGAINST A TAUNT TOO: "mad enemies do not attack you" holds for the character that taunts one.
	if (AActor* Taunter = UCataclysmTaunt::TaunterOf(Driven); Taunter && !UCataclysmMadness::PassesOver(Driven, Taunter))
	{
		ChosenBecause = TEXT("a taunt");
		return Taunter;
	}
	// A WAR SQUAD'S RANGED MEMBER UNDER ITS LEADER'S FOCUS TAKES THE FOCUSED MINION, DIRECTLY AFTER THE TAUNT: slice S4c,
	// the coordinating session's ruling of 2026-12-13. A taunt outranks it, as the owner ruled a taunt outranks an order;
	// it outranks the threat table, the search and the draw below, which is the order's whole effect. Null for every
	// creature with no Focus, which runs the lines below exactly as before.
	if (const ACataclysmWarCreatureCharacter* Obeying = Cast<ACataclysmWarCreatureCharacter>(Driven))
	{
		if (AActor* Focused = Obeying->FocusedTarget())
		{
			return Focused;
		}
	}

	// AND WHOM THE AVATAR OF MADNESS MAKES IT ATTACK, wherever it stands: Point the Finger for a mad enemy, Mob Rule for one
	// that is not. Below a taunt, as an order is. Null for every other creature. 2026-12-22.
	if (AActor* Forced = UCataclysmMadness::TargetForcedOn(Driven))
	{
		return Forced;
	}

	// A CATACLYSM ARENA BOSS TAKES THE PLAYER, BELOW A TAUNT AND ABOVE EVERYTHING ELSE. The project owner, 2026-12-05:
	// "it should target you unless a minion/gadget/trap has a taunt effect or something that pulls aggro", and of which creatures, "Just the cataclysm bosses". In the owner's second Psyker fight that day 17 of its 18 attacks were begun on
	// the player's Bolt Turrets, the nearest things it could attack. BELOW THE TAUNT, so a taunt that lands wins; a boss
	// is immune to one (`UCataclysmTaunt::ApplyTaunt`), so in play it takes the player always. ABOVE THE ORDER, THE
	// SEARCH AND THE DRAW, each of which can hand it a minion. The nearest living player hostile to it, or nothing: never
	// a minion, gadget or trap in the player's place. AT ANY DISTANCE, ruled by the coordinating session the same day:
	// the player is sealed in the arena with it, and its 14 m notice is less than the round room's 22 m wall radius, so
	// a notice limit would leave a player standing past 14 m untargeted. Ordinary creatures and ordinary dungeons'
	// bosses never carry the flag and run the lines below exactly as before.
	if (const ACataclysmEnemyCharacter* ArenaBoss = Cast<ACataclysmEnemyCharacter>(Driven);
		ArenaBoss && ArenaBoss->bIsACataclysmArenaBoss)
	{
		APawn* NearestPlayer = nullptr;
		double NearestCm = TNumericLimits<double>::Max();
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APawn* Candidate = It->IsValid() ? (*It)->GetPawn() : nullptr;
			if (!Candidate || UCataclysmSkillEffects::IsDead(Candidate) || !UCataclysmTargeting::IsHostileTo(Candidate, Driven))
			{
				continue;
			}
			const double Cm = FVector::Dist(Candidate->GetActorLocation(), Driven->GetActorLocation());
			if (Cm < NearestCm)
			{
				NearestCm = Cm;
				NearestPlayer = Candidate;
			}
		}
		return NearestPlayer;
	}

	// AN ORDER OUTRANKS WHATEVER IS NEAREST, AND IT IS ASKED FIRST FOR THAT
	// REASON. The Staff's Quarry: "mark an enemy as your quarry for 12 seconds.
	// Everything you command breaks off and attacks it." "Breaks off" is the
	// whole value of the skill -- it is how a Ritualist aims an army that
	// otherwise fights whatever wandered closest -- so it has to beat the search
	// below rather than be considered alongside it.
	//
	// IT IGNORES SIGHT DELIBERATELY. A creature is told what to attack by its
	// commander, not by what it can see, and Compel beside it is explicit that
	// distance is not the player's problem: "wherever it happens to be standing".
	// A mark that only worked on what a minion had already noticed would order
	// nothing that was not already being fought.
	//
	// NOTHING HERE IS SPECIFIC TO A MINION. A subjugated enemy is driven by this
	// same controller and takes the same orders, which is what makes a thrall
	// part of the army rather than a creature that happens to be friendly.
	// BUT NOT ONE THAT IS NOWHERE FOR A MOMENT (`BeNowhere`), whom it could not strike: the lines below find somebody else, and
	// the order holds again when that one is back. Nor below, where it struck the player before it went. 2026-12-24.
	const auto IsNowhere = [](const AActor* Whom)
	{
		const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Whom);
		return Creature && Creature->IsNowhere();
	};
	if (AActor* Ordered = UCataclysmCommand::OrderedTargetFor(Driven))
	{
		if (!IsNowhere(Ordered))
		{
			ChosenBecause = TEXT("an order");
			return Ordered;
		}
	}
	// EVERY ENEMY THAT HIT THE PLAYER IS ANSWERED BY ITS NEAREST FEW, 2027-01-01: the owner, 2026-12-18, "if an enemy hits
	// you they instantly come back to kill it", and 2027-01-01, "they all attack the same thing at all times". BELOW THE
	// TAUNT AND THE QUARRY ORDER, which an enemy forces and the player chose; ABOVE THE GADGET RULES AND THE THREAT SCALE.
	// Every follower that walks, a ranged one included, and wherever it stands, travelling or not: the leash still brings
	// back one past its break distance before it fights. A gadget stays where it is put and keeps its own rules. Null when
	// no enemy has hit the player within the window, and when each that has is full for this minion, which then goes on to
	// the threat scale. `UCataclysmMinionThreat::RetaliationTargetFor` says which enemy and for how long.
	if (!Driven->StaysWhereItIsPut())
	{
		ECataclysmThreatAgainst RetaliatingSide = ECataclysmThreatAgainst::Minions;
		const AActor* Defended = UCataclysmMinionThreat::PlayerSideOf(Driven, RetaliatingSide);
		const UCataclysmMinionThreat* Threat = Defended ? UCataclysmMinionThreat::In(GetWorld()) : nullptr;
		const auto MayTake = [&](const AActor* Attacker)
		{
			return Attacker != Driven && !IsNowhere(Attacker) && UCataclysmTargeting::IsHostileTo(Attacker, Driven)
				&& !UCataclysmMinionThreat::IsAWeaponTooFarFrom(Attacker, Defended);
		};
		if (AActor* Attacker =
				Threat ? Threat->RetaliationTargetFor(Defended, Driven, CurrentTarget.Get(), MayTake) : nullptr)
		{
			ChosenBecause = TEXT("hit you");
			return Attacker;
		}
	}

	// WHILE ITS COMMANDER IS TRAVELLING, A FOLLOWER THAT WALKS FIGHTS ONLY WHAT IS NEAR THE COMMANDER. Issue #3039, the
	// owner: "when they all stop to attack or wander off to attack something they lose out since I'm just rushing through
	// the levels". The coordinating session's ruling: while `IsCommanderTravelling`, the ordinary search below takes only what is within `LeashResumeCm` of the COMMANDER, measured from the commander.
	// BELOW THE TAUNT AND THE QUARRY ORDER, which are exempt: an enemy forces the one and the player chose the other. A
	// gadget, which stays where it is put, is exempt too. Null for every creature nobody commands, which is every monster.
	const AActor* TravellingCommander = nullptr;
	if (!Driven->StaysWhereItIsPut())
	{
		const AActor* Commander = UCataclysmCommand::CommanderOf(Driven);
		if (IsValid(Commander) && IsCommanderTravelling(Commander))
		{
			TravellingCommander = Commander;
		}
	}

	// AND WHILE ITS PLAYER MOVES, THE POINT AHEAD IT IS LED TO (`LeadPointFor`), which the travelling rule below and the
	// search both read. 2026-12-02, the owner: "They never move ahead of you to clear the way". False for a gadget, for
	// every creature nobody commands, and for a follower whose commander is not a player's pawn.
	FVector LeadPoint = FVector::ZeroVector;
	const bool bLeads = LeadPointFor(Driven, LeadPoint);

	// GUARD THE MASTER NO LONGER CHOOSES A TARGET HERE: slice M3 of the minion threat build (2026-12-09) made it a lever
	// on the threat table (`UCataclysmMinionThreat::GuardTheMasterBlowMultiplier`), which `ChooseByThreat` reads, and
	// retired "the last enemy that hit you".

	// AND A GADGET WHOSE SUMMONER'S ROW SAYS SO TAKES THE ENEMY WITH THE MOST HEALTH WITHIN ITS REACH. Ruled
	// 2026-10-13 by the coordinating session under the owner's delegation, for "Your gadgets prioritize the highest
	// HP enemy within their range instead of the nearest".
	//
	// AFTER THE ORDER ABOVE AND BEFORE THE SEARCH BELOW, as ruled: a Quarry mark still comes first, and with
	// nothing within its reach the gadget does what it did before.
	//
	// NOTHING ELSE THIS CONTROLLER DRIVES IS CHANGED. A monster is not a minion, so the cast answers null. An imp,
	// a mote, a Spike Trap and a gadget whose summoner holds no such row are answered null by
	// `ACataclysmMinion::MostHealthWithinReach`, and each falls through to the lines below exactly as before.
	//
	// IT RETURNS HERE, AS THE ORDER DOES, and so does not pass through the draw below. That draw sends a creature
	// to a minion of the character it would attack, where that character holds Behind the Veil; an enemy holds no
	// passive tree, so for a player's gadget it answers null.
	if (const ACataclysmMinion* Gadget = Cast<ACataclysmMinion>(Driven))
	{
		if (AActor* Healthiest = Gadget->MostHealthWithinReach())
		{
			return Healthiest;
		}

		// AND THEN A MINION WHOSE TYPE ROW SAYS `Furthest` TAKES THE FURTHEST ENEMY WITHIN ITS REACH: the Ballista,
		// which "fires massive bolts at the furthest enemy within 15 meters". Issues #2397 and #1712, ruled 2026-10-26
		// and 2026-10-27 by the coordinating session: after the taunt, the order and the row above, before the search
		// below. MEASURED ON `HostilesWithinReach` AND NOT ON THE SEARCH'S CANDIDATES, which admit a body whose capsule
		// only reaches in; `ACataclysmMinion::FurthestWithinReach` says why. Every other minion is answered null, and
		// so is a Ballista with nothing within its reach; each falls through to the search exactly as before. It
		// returns here, as the row above does.
		if (AActor* FurthestInReach = Gadget->FurthestWithinReach())
		{
			return FurthestInReach;
		}
	}

	// `NoticesFromCm` AND NOT `SightRadiusCm`, so the floor the creature is
	// standing on can widen what it notices. A Horde dungeon's arena is up to
	// 271 metres corner to corner and the creatures in it notice from 10, so
	// without this the wave that is meant to rush the player would stand where
	// it spawned until the player walked up to it.
	const float Sight = Driven->NoticesFromCm();
	if (Sight <= 0.0f)
	{
		return nullptr;
	}

	// A MINION OR THRALL A PLAYER COMMANDS CHOOSES BY ITS PLAYER'S THREAT TABLE, in place of the nearest-first search
	// below: slice M2 of the minion threat build, the owner's ruling of 2026-12-09. The owner: minions "targeting near
	// the cursor" got the player swarmed. A gadget stays where it is put and keeps the search; so does every creature
	// no player commands, which is every monster and a monster's own summons.
	if (!Driven->StaysWhereItIsPut())
	{
		ECataclysmThreatAgainst Side = ECataclysmThreatAgainst::Minions;
		if (const AActor* ThreatPlayer = UCataclysmMinionThreat::PlayerSideOf(Driven, Side))
		{
			return ChooseByThreat(Driven, ThreatPlayer, TravellingCommander ? LeashResumeCm() : Sight,
								  TravellingCommander != nullptr);
		}
	}

	// NEAREST FIRST, ONE RESULT, FROM LISTS OF THE CHARACTERS IT COULD ATTACK.
	// Issue #1547. This used to ask `FindEnemiesInSphere`, a physics sphere that
	// in a Horde arena covers the whole arena and returned every creature in it,
	// and the owner's capture of 2026-09-10 measured that at 94% of the time
	// spent thinking. `UCataclysmTargetCandidates` says what it does instead, and
	// the few cases in which its answer can differ from the sphere's.
	//
	// TIMED ON ITS OWN IN A CSV PROFILE CAPTURE, as
	// `Exclusive/GameThread/EnemyTargetSearch`, the figure the sphere was measured
	// by, so captures from before and after the change compare directly.
	CSV_SCOPED_TIMING_STAT_EXCLUSIVE(EnemyTargetSearch);
	// FROM THE COMMANDER, AND ONLY `LeashResumeCm` OUT, WHILE IT TRAVELS (issue #3039, above): the nearest hostile to the
	// commander within that distance, as the search measures it. From the follower, as far as it notices, otherwise.
	const FVector SearchFrom = TravellingCommander ? TravellingCommander->GetActorLocation() : Driven->GetActorLocation();
	const float SearchCm = TravellingCommander ? LeashResumeCm() : Sight;
	// ONE THAT HAS NOTICED NOBODY SEES IN A CONE, AND NOT THROUGH WALLS; one that has chooses the nearest all round. The
	// owner's ruling of 2026-12-06, issue #3188.
	TFunction<bool(const ACataclysmCharacterBase&)> IsSeen;
	if (NoticesByEye() && !HasNoticedSomebody())
	{
		IsSeen = [this](const ACataclysmCharacterBase& Whom) { return SeesFromHere(Whom); };
	}
	AActor* Nearest = nullptr;
	if (UCataclysmTargetCandidates* Candidates = UCataclysmTargetCandidates::In(GetWorld()))
	{
		// AHEAD FIRST WHILE IT IS LED: the nearest hostile within `LeashResumeCm` of the lead point, and only with none
		// there the search above. The coordinating session's ruling of 2026-12-02: first, so a minion clears the way the
		// player is going rather than turning back to something behind. The world with no subsystems below has no lead
		// search, as it has no threat filter; no test's world reaches it.
		if (bLeads)
		{
			Nearest = Candidates->NearestHostile(Driven, LeadPoint, LeashResumeCm());
		}
		if (!Nearest)
		{
			Nearest = Candidates->NearestHostile(Driven, SearchFrom, SearchCm, IsSeen);
		}
		// A BOSS NOTICES ITS WHOLE ROOM OR ARENA, however far that reaches. The same ruling.
		if (const ACataclysmEnemyCharacter* Boss = Cast<ACataclysmEnemyCharacter>(Driven);
			!Nearest && Boss && Boss->IsBoss() && !TravellingCommander)
		{
			Nearest = Candidates->NearestHostile(Driven, SearchFrom, BossRoomSearchCm,
				[this](const ACataclysmCharacterBase& Whom) { return SharesItsRoomWith(Whom); });
		}
	}
	else
	{
		// A WORLD WITH NO SUBSYSTEMS -- a preview, never the game or a test's world --
		// asks the sphere, which answers nearly the same question more slowly.
		//
		// NEARLY: IT DOES NOT PASS OVER A MINION WHOSE ROW STATES A THREAT OF NOUGHT,
		// which `NearestHostile` does since the owner's decision of 2026-11-01 (issue
		// #2553). Left so deliberately: no test's world reaches this route, so a
		// filter here could not be shown to work, and a preview is not play.
		const TArray<AActor*> Nearby = UCataclysmTargeting::FindEnemiesInSphere(
			GetWorld(), Driven, SearchFrom, SearchCm, /*MaxTargets=*/1);

		Nearest = Nearby.IsEmpty() ? nullptr : Nearby[0];
	}

	// A WAR SQUAD IS ALERTED TOGETHER: a member that sees nothing takes the nearest thing a living squadmate sees, within
	// that squadmate's own notice of where it stands. `docs/Proposal_War_Creatures.md`, "Sight, and where it matters":
	// "When the first member is alerted, the whole squad is alerted". MEMORYLESS, as the search above is: no creature
	// here is ever "alerted", so the squad shares what its members see on each pass rather than a state. Ruling Q10 of
	// War creature squads slice S1, 2026-12-12. Not while following a travelling commander, whose leash rules above win.
	if (!Nearest && !TravellingCommander)
	{
		if (const ACataclysmWarCreatureCharacter* Soldier = Cast<ACataclysmWarCreatureCharacter>(Driven))
		{
			UCataclysmTargetCandidates* Candidates = UCataclysmTargetCandidates::In(GetWorld());
			for (const TWeakObjectPtr<ACataclysmWarCreatureCharacter>& Mate : Soldier->Squadmates())
			{
				const ACataclysmWarCreatureCharacter* Seer = Mate.Get();
				if (!IsValid(Seer) || UCataclysmSkillEffects::IsDead(Seer))
				{
					continue;
				}
				if (Candidates)
				{
					// AS THE SQUADMATE SEES: in its cone while it has noticed nobody, all round once it has. Issue #3188.
					const ACataclysmEnemyController* Eyes = Cast<ACataclysmEnemyController>(Seer->GetController());
					TFunction<bool(const ACataclysmCharacterBase&)> IsSeenByIt;
					if (Eyes && Eyes->NoticesByEye() && !Eyes->HasNoticedSomebody())
					{
						IsSeenByIt = [Eyes](const ACataclysmCharacterBase& Whom) { return Eyes->SeesFromHere(Whom); };
					}
					Nearest = Candidates->NearestHostile(Driven, Seer->GetActorLocation(), Seer->NoticesFromCm(), IsSeenByIt);
				}
				else
				{
					const TArray<AActor*> SeenThere = UCataclysmTargeting::FindEnemiesInSphere(
						GetWorld(), Driven, Seer->GetActorLocation(), Seer->NoticesFromCm(), /*MaxTargets=*/1);
					Nearest = SeenThere.IsEmpty() ? nullptr : SeenThere[0];
				}
				if (Nearest)
				{
					break;
				}
			}
		}
	}

	// ONE THAT WOULD GO FOR SUPPLY LINES' WAGON GOES FOR WHOEVER STRUCK IT IN THE LAST FIVE SECONDS INSTEAD, so a player can
	// take an enemy off the wagon. The wagon alone: between two that fight, the nearest is chosen as ever. 2026-12-23.
	if (Nearest && Nearest->IsA<ACataclysmSupplyWagonCharacter>())
	{
		if (AActor* Striker = StruckLatelyBy())
		{
			Nearest = Striker;
		}
	}

	// AND A MINION MAY DRAW THIS CREATURE OFF WHAT IT FOUND. Behind the Veil:
	// "Enemies within 10 metres attack your minions rather than you, while you
	// have three or more minions." Issue #1515.
	//
	// AFTER THE SEARCH AND NOT INSTEAD OF IT, because the keystone redirects a
	// creature that would attack the character; one that found nobody, or found
	// somebody else, is left alone. `MinionDrawingEnemyFrom` answers null for
	// every character without the node, which is all of them but a Ritualist's.
	//
	// ON BOTH ROUTES ABOVE, so a world with no subsystems behaves the same way.
	if (AActor* Drawn = UCataclysmCommand::MinionDrawingEnemyFrom(Nearest, Driven))
	{
		return Drawn;
	}

	return Nearest;
}

AActor* ACataclysmEnemyController::ChooseByThreat(const ACataclysmCharacterBase* Driven, const AActor* Player,
												 float ReachCm, bool bPlayerTravels) const
{
	// TIMED ON ITS OWN, beside `EnemyTargetSearch`, so a capture shows what the choice costs.
	CSV_SCOPED_TIMING_STAT_EXCLUSIVE(MinionThreatChoice);

	UWorld* World = GetWorld();
	UCataclysmTargetCandidates* Candidates = UCataclysmTargetCandidates::In(World);
	if (!World || !Driven || !Player || !Candidates)
	{
		return nullptr;
	}
	const FVector PlayerAt = Player->GetActorLocation();
	const FVector DrivenAt = Driven->GetActorLocation();

	// ITS OWN NOTICE AS WELL AS THE PLAYER'S REACH, while the player does not travel: a minion must not ignore an enemy
	// beside it because its player is far away. The coordinating session's judgement of 2026-12-09, from the leash's
	// tests (a minion 15 m off goes after a monster 2 m from it). While the player travels, #3039's reach alone.
	const bool bMinionSideReach = !bPlayerTravels;
	const float MinionReachCm = Driven->NoticesFromCm();

	const UCataclysmMinionThreat* Threat = UCataclysmMinionThreat::In(World);
	AActor* const Current = CurrentTarget.Get();

	// MEASURED AS `NearestHostile` MEASURES, any part of the capsule inside the sphere, so a candidate one search
	// finds is never dropped by a second, different measure: window B of slice M2 found a monster whose centre was
	// 15.13 m from the player found by the search and dropped by a centre-distance filter. Anything not a character,
	// which the search never returns, is measured by its centre.
	const auto Reaches = [](const AActor* Enemy, const FVector& Origin, float RadiusCm)
	{
		if (const ACataclysmCharacterBase* Body = Cast<const ACataclysmCharacterBase>(Enemy))
		{
			return UCataclysmTargetCandidates::CapsuleReachesInto(Body, Origin, RadiusCm);
		}
		return FVector::Dist(Enemy->GetActorLocation(), Origin) <= RadiusCm;
	};
	const auto MayFight = [&](const AActor* Enemy)
	{
		// NOR A SIEGE WEAPON FAR FROM THE PLAYER, by any of the ways below (`IsAWeaponTooFarFrom`).
		return IsValid(Enemy) && Enemy != Driven && !UCataclysmSkillEffects::IsDead(Enemy)
			&& UCataclysmTargeting::IsHostileTo(Enemy, Driven) && !UCataclysmMinionThreat::IsAWeaponTooFarFrom(Enemy, Player);
	};
	const auto Eligible = [&](const AActor* Enemy)
	{
		return MayFight(Enemy)
			&& (Reaches(Enemy, PlayerAt, ReachCm) || (bMinionSideReach && Reaches(Enemy, DrivenAt, MinionReachCm)));
	};
	// ONLY AS MANY GO FOR ONE ENEMY AS IT TAKES. 2027-01-01, `UCataclysmMinionThreat::IsFullFor`.
	const auto IsFull = [&](const AActor* Enemy) { return Threat && Threat->IsFullFor(Driven, Player, Enemy); };

	// THE 0 END IS THIS MINION'S OWN PICK, since 2027-01-01: the nearest to IT, of the enemies within 4 m of its player;
	// with none there, of those ahead along the player's walk while it moves, by its velocity and not the cursor; with
	// none, of those within the player's reach; with none, of those it notices itself. Until then it was the enemy nearest
	// the PLAYER, one and the same for every minion. A blink travels at a velocity of nought, so it is standing here.
	const float NearThePlayerCm = UCataclysmMinionThreat::NearPlayerMetres * 100.0f;
	const ACharacter* Walker = Cast<const ACharacter>(Player);
	const UCharacterMovementComponent* Movement = Walker ? Walker->GetCharacterMovement() : nullptr;
	const FVector Walk = Movement ? FVector(Movement->Velocity.X, Movement->Velocity.Y, 0.0f) : FVector::ZeroVector;
	const bool bPlayerWalks = !Walk.IsNearlyZero() && IsCommanderMovingForTheLead(Player);
	const FVector AheadAt = PlayerAt + Walk.GetSafeNormal() * LeadAheadCm();
	const bool bCurrentStillFits =
		Eligible(Current) || (bPlayerWalks && MayFight(Current) && Reaches(Current, AheadAt, LeashResumeCm()));
	const auto OwnPick = [&](bool bPlacesCount) -> AActor*
	{
		const auto NearestToItOfThoseRound = [&](const FVector& Middle, float RadiusCm)
		{
			return Candidates->NearestHostile(
				Driven, Middle, RadiusCm,
				[&](const ACataclysmCharacterBase& Whom)
				{
					return !UCataclysmMinionThreat::IsAWeaponTooFarFrom(&Whom, Player) && (!bPlacesCount || !IsFull(&Whom));
				},
				&DrivenAt);
		};
		AActor* Fresh = NearestToItOfThoseRound(PlayerAt, NearThePlayerCm);
		const bool bFreshIsNearThePlayer = Fresh != nullptr;
		if (!Fresh && bPlayerWalks)
		{
			Fresh = NearestToItOfThoseRound(AheadAt, LeashResumeCm());
		}
		if (!Fresh)
		{
			Fresh = NearestToItOfThoseRound(PlayerAt, ReachCm);
		}
		if (!Fresh && bMinionSideReach)
		{
			Fresh = NearestToItOfThoseRound(DrivenAt, MinionReachCm);
		}
		// IT KEEPS THE ONE IT HAS, unless that one is full without it, or somebody stands near the player and its own does
		// not, or it has still to walk to its own and another is nearer by the quarter that `Stickiness` asks.
		if (!bCurrentStillFits || (bPlacesCount && IsFull(Current)))
		{
			return Fresh;
		}
		if (Fresh && bFreshIsNearThePlayer && !Reaches(Current, PlayerAt, NearThePlayerCm))
		{
			return Fresh;
		}
		const bool bAnotherIsMuchNearer = Fresh && !IsInReach(Driven, Current)
			&& FVector::Dist(Fresh->GetActorLocation(), DrivenAt) * UCataclysmMinionThreat::Stickiness
				< FVector::Dist(Current->GetActorLocation(), DrivenAt);
		return bAnotherIsMuchNearer ? Fresh : Current;
	};
	AActor* ZeroEnd = OwnPick(/*bPlacesCount=*/true);
	if (!ZeroEnd)
	{
		// EVERYBODY HAS ITS FEW, AND NOBODY STANDS IDLE: asked once more as if there were room.
		ZeroEnd = OwnPick(/*bPlacesCount=*/false);
	}

	// THE CANDIDATES: the strongest entries of the tables, the 0 end's enemy and the current target, once each.
	// THE PLAYER'S TABLE AND THIS MINION'S OWN, and no other minion's: threat against the player is shared, threat
	// against a minion is that minion's alone, and no minion defends another (2026-12-18).
	TArray<TPair<AActor*, FCataclysmThreat>> Scored;
	if (Threat)
	{
		Threat->StrongestFor(Player, Driven, Scored);
	}
	const float Lean = Threat ? Threat->LeanFor(Player, Driven) : 0.0f;
	Scored.RemoveAll([&](const TPair<AActor*, FCataclysmThreat>& Each) { return !Eligible(Each.Key); });
	// THE 0 END'S ENEMY IS NOT HELD TO THE REACH: its own search already bounds it, and ahead along the walk that is
	// 10 m from a point 6 m out, up to 16 m from the player, which the owner ruled. Window B of slice M2 caught the
	// reach filter dropping a monster 15.5 m ahead.
	for (AActor* Also : {ZeroEnd, Current})
	{
		const bool bAllowed = (Also && Also == ZeroEnd) || Eligible(Also);
		if (bAllowed && !Scored.ContainsByPredicate([Also](const TPair<AActor*, FCataclysmThreat>& Each)
														  { return Each.Key == Also; }))
		{
			Scored.Emplace(Also, Threat ? Threat->ThreatFor(Player, Driven, Also) : FCataclysmThreat());
		}
	}
	// ONE THAT IS FULL IS LEFT OUT WHILE ANOTHER IS NOT, for the two ends of the scale as for its own pick.
	if (auto WithRoom = Scored.FilterByPredicate([&](const TPair<AActor*, FCataclysmThreat>& Each)
												 { return !IsFull(Each.Key); });
		!WithRoom.IsEmpty())
	{
		Scored = MoveTemp(WithRoom);
	}

	float MostOnPlayer = 0.0f;
	float MostOnMinions = 0.0f;
	for (const TPair<AActor*, FCataclysmThreat>& Each : Scored)
	{
		MostOnPlayer = FMath::Max(MostOnPlayer, Each.Value.AgainstPlayer);
		MostOnMinions = FMath::Max(MostOnMinions, Each.Value.AgainstMinions);
	}

	// THE THREE TRIANGLES ON THE LEAN, so at every lean a minion weighs at most two of the three anchors.
	const float WeightAhead = FMath::Max(0.0f, 1.0f - Lean / 0.5f);
	const float WeightMinions = Lean <= 0.5f ? Lean / 0.5f : FMath::Max(0.0f, (1.0f - Lean) / 0.5f);
	const float WeightPlayer = FMath::Max(0.0f, (Lean - 0.5f) / 0.5f);

	AActor* Best = nullptr;
	float BestScore = -1.0f;
	for (const TPair<AActor*, FCataclysmThreat>& Each : Scored)
	{
		const float AsItsOwnPick = Each.Key == ZeroEnd ? WeightAhead : 0.0f;
		const float AsItsAttacker = MostOnMinions > 0.0f ? WeightMinions * Each.Value.AgainstMinions / MostOnMinions : 0.0f;
		const float AsThePlayers = MostOnPlayer > 0.0f ? WeightPlayer * Each.Value.AgainstPlayer / MostOnPlayer : 0.0f;
		float Score = AsItsOwnPick + AsItsAttacker + AsThePlayers;
		if (Each.Key == Current)
		{
			Score *= UCataclysmMinionThreat::Stickiness;
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Each.Key;
			// WHAT WEIGHED MOST, for the line `NoteTheChoice` writes.
			ChosenBecause = AsThePlayers > FMath::Max(AsItsOwnPick, AsItsAttacker) ? TEXT("threatens you")
				: AsItsAttacker > AsItsOwnPick									   ? TEXT("strikes it")
																				   : TEXT("its own pick");
		}
	}
	return Best;
}

void ACataclysmEnemyController::NoteTheChoice(const ACataclysmCharacterBase& Driven, const AActor* Target) const
{
	if (!Target || Target == CurrentTarget.Get() || !ChosenBecause || Driven.StaysWhereItIsPut())
	{
		return;
	}
	ECataclysmThreatAgainst Side = ECataclysmThreatAgainst::Player;
	const AActor* Player = UCataclysmMinionThreat::PlayerSideOf(&Driven, Side);
	const UCataclysmMinionThreat* Threat = UCataclysmMinionThreat::In(GetWorld());
	if (Player && Threat && Side == ECataclysmThreatAgainst::Minions)
	{
		UE_LOG(LogCataclysm, Log, TEXT("%s: %s takes %s, %s, %d others on it, %.1f m from it"),
			   UCataclysmMinionThreat::ChoiceLogPrefix, *Driven.GetName(), *Target->GetName(), ChosenBecause,
			   Threat->HowManyGoFor(Target, Player, &Driven),
			   FVector::Dist(Driven.GetActorLocation(), Target->GetActorLocation()) / 100.0);
	}
}

bool ACataclysmEnemyController::StartsAFight(const AActor* Target) const
{
	const UWorld* World = GetWorld();
	if (!World || !Target)
	{
		return false;
	}

	if (const ACataclysmEnemyCharacter* Boss = Cast<ACataclysmEnemyCharacter>(GetPawn());
		Boss && UCataclysmTeams::TeamOf(Boss) != UCataclysmTeams::IdFor(ECataclysmTeam::Players)
		&& (Boss->IsBoss() || Boss->bIsACataclysmArenaBoss || ACataclysmDungeonGameMode::CouldBeTheFloorsBoss(*Boss)))
	{
		return true;
	}

	const bool bThePlayers = Target->IsA<ACataclysmPlayerCharacter>();
	for (TActorIterator<ACataclysmEnemyController> It(World); It; ++It)
	{
		const AActor* Fought = It->CurrentTarget;
		const APawn* Fighter = It->GetPawn();
		if (*It == this || !IsValid(Fought) || !Fighter || UCataclysmSkillEffects::IsDead(Fighter)
			|| UCataclysmSkillEffects::IsDead(Fought))
		{
			continue;
		}
		if (!bThePlayers || Fought == Target)
		{
			return false;
		}
	}
	return true;
}

ECataclysmBrainAction ACataclysmEnemyController::Think()
{
	// EVERY PASS IN A FRAME, TOGETHER, in a CSV profile capture, as
	// `CataclysmAI/Think`. See the category at the top of this file.
	CSV_SCOPED_TIMING_STAT(CataclysmAI, Think);

	// NO PLACE UNTIL THIS PASS GIVES IT ONE (War creature squads slice S3a).
	FormationGoal = FVector::ZeroVector;

	ACataclysmCharacterBase* Driven = Body();
	if (!Driven)
	{
		LastAction = ECataclysmBrainAction::Idle;
		CurrentTarget = nullptr;
		return LastAction;
	}

	// DEATH OUTRANKS EVERYTHING, INCLUDING A STUN. A dead creature does nothing
	// at all: it does not chase, does not swing, and does not finish a wind-up it
	// had committed to. Checked before the stun below, because being stunned is a
	// state a creature comes back from and being dead is not, and because
	// ACataclysmEnemyCharacter::HandleDeath has already stopped its movement -- a
	// pass that then asked it to chase would be arguing with that.
	//
	// IT IS ONLY BRIEFLY TRUE. The creature is destroyed on the next tick, so
	// this catches the passes between the killing blow and its removal. Before
	// issue #517 there were no such passes, because nothing ever died.
	if (UCataclysmSkillEffects::IsDead(Driven))
	{
		WindingUpAbility = INDEX_NONE;
		CurrentTarget = nullptr;
		LastAction = ECataclysmBrainAction::Idle;
		return LastAction;
	}

	// THE FIVE SECONDS DO NOT RUN WHILE IT CANNOT LOOK: one that had noticed somebody when it began to flee, was stunned or was
	// held still knows them when that ends, however long it lasted. The coordinating session, 2026-12-24: after eight seconds
	// of flight a creature stood with its back to the player and did nothing. A push, a pull and a throw move their target
	// within one frame, so there is nothing to wait out.
	if (HasNoticedSomebody() && CannotLook(*Driven))
	{
		ForgetsAtSeconds = GetWorld()->GetTimeSeconds() + ForgetsAfterSeconds;
	}

	// A STUN OUTRANKS EVEN A COMMITTED WIND-UP, and it is the only thing that
	// does. The design says a stunned target cannot act at all, and the wind-up
	// rules say interrupting one cancels it -- the rule ECataclysmBrainAction
	// records as the one nothing could satisfy, because nothing could interrupt.
	//
	// THE WIND-UP IS ABANDONED RATHER THAN PAUSED. Left set, WindUpLandsAt would
	// still hold a deadline in the past by the time the stun wore off, so the
	// first pass afterwards would land a stomp the player had already survived
	// the telegraph of. Clearing it means an interrupted attack simply did not
	// happen.
	//
	// IT IS NOT PUT ON COOLDOWN EITHER. AbilityLastUsedAt is stamped when an
	// ability LANDS, in ContinueWindUp, so an attack that was interrupted before
	// it landed was never spent and is available again. That is what makes
	// interrupting worth doing to the enemy rather than to the player.
	//
	// A KNOCKDOWN IS THE SAME HARD STOP AND TAKES THE SAME BRANCH, which is why
	// this asks `CannotAct` rather than `IsStunned`. Section VI of the design
	// document puts the two in one row of its table -- a knocked-down target
	// "cannot act at all; it is simply on the floor while it happens" -- so
	// everything below applies to it word for word: the wind-up is abandoned,
	// the charge stops, the marker goes and the creature does not move.
	//
	// THE BRAIN STILL RECORDS IT AS `Stunned`, because ECataclysmBrainAction
	// names what the creature is doing and the answer for both is "not acting at
	// all until it wears off". A second enum value would be two names for one
	// behaviour, and every test and log line reading the first would have to
	// learn about the second.
	if (UCataclysmSkillEffects::CannotAct(Driven))
	{
		WindingUpAbility = INDEX_NONE;

		// AND A CHARGE ALREADY IN FLIGHT STOPS TOO. Issue #499. A stunned
		// creature "cannot act at all" by the design's own words, and one that
		// kept travelling would be acting.
		//
		// THE COMMITMENT RULE DOES NOT PROTECT IT, which is worth saying because
		// it reads as though it might. That rule says a charge runs its full
		// distance whether or not the TARGET is still there -- it is what stops
		// the attack tracking the player -- and it says nothing about crowd
		// control. Reading it the other way would make a charge the one attack
		// in the game that interrupting cannot answer.
		if (ACataclysmEnemyCharacter* Charger =
				Cast<ACataclysmEnemyCharacter>(Driven))
		{
			Charger->CancelCharge();
		}

		// THE MARKER GOES WITH THE ATTACK IT WARNED OF. An interrupted wind-up
		// did not happen, so leaving its circle on the floor would be telling
		// the player to walk out of ground where nothing is now going to land.
		// Do that a few times and they stop reading the next one.
		DismissWindUpMarker();

		// Every pass, not once. Think runs four times a second and StopMovement
		// is not sticky -- the comment below on the roaming path records this
		// same trap biting there.
		StopMovement();

		LastAction = ECataclysmBrainAction::Stunned;
		return LastAction;
	}

	// A CATACLYSM ARENA'S BOSS DOES NOTHING UNTIL THE PLAYER FIRST ACTS: no walk, no target, no ability and no swing.
	// The project owner, 2026-12-11 (`ACataclysmEnemyCharacter::bWaitsForThePlayersFirstAction`). After death and a
	// stun, before everything else. `TakesNoHostileAction` alone would still let it walk to the player.
	if (const ACataclysmEnemyCharacter* Waiting = Cast<ACataclysmEnemyCharacter>(Driven);
		Waiting && Waiting->bWaitsForThePlayersFirstAction)
	{
		WindingUpAbility = INDEX_NONE;
		CurrentTarget = nullptr;
		DismissWindUpMarker();
		StopMovement();
		LastAction = ECataclysmBrainAction::Idle;
		return LastAction;
	}

	// WHAT THE PLAYER SUMMONED DOES NOTHING UNTIL IT HAS RISEN OR UNFOLDED, 2026-12-23 (`ACataclysmMinion::SecondsToRise`): no
	// walk, or it would slide over the floor while it is still half in it.
	if (const ACataclysmMinion* Rising = Cast<ACataclysmMinion>(Driven); Rising && Rising->IsStillRising())
	{
		CurrentTarget = nullptr;
		StopMovement();
		LastAction = ECataclysmBrainAction::Idle;
		return LastAction;
	}

	// A FLOOR RULE'S GUIDE WALKS WHERE THE RULE SENDS IT AND DOES NOTHING ELSE. Issues #1820 and #41, Demonic
	// Guide. After death and a stun, which still stop it; before the charge, the wind-up and the choice of a target,
	// so it notices nobody and starts no ability. The walk is the roam's request: the same acceptance radius and the
	// same straight-line fallback when there is no navigation mesh.
	if (const ACataclysmEnemyCharacter* Guide = Cast<ACataclysmEnemyCharacter>(Driven);
		Guide && Guide->bGuidesThePlayerForTheFloorRule)
	{
		CurrentTarget = nullptr;
		bHasRoamTarget = false;
		// OUT OF THE CROWD, ONCE, before its first walk: 2026-12-02, "It gets surrounded by my minions and can't move".
		if (!bGuideLeftTheCrowd)
		{
			LeaveTheCrowdAsTheGuide();
		}
		if (Guide->bGuideWaits
			|| FVector::Dist2D(Guide->GetActorLocation(), Guide->GuideDestination) <= RoamAcceptanceRadiusCm)
		{
			StopMovement();
			LastAction = ECataclysmBrainAction::Idle;
			return LastAction;
		}

		FaceTravelDirection(Driven);
		FAIMoveRequest Request(Guide->GuideDestination);
		Request.SetAcceptanceRadius(RoamAcceptanceRadiusCm);
		Request.SetUsePathfinding(true);
		bool bRefused = false;
		if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
		{
			Request.SetUsePathfinding(false);
			bRefused = MoveTo(Request) == EPathFollowingRequestResult::Failed;
		}
		// REFUSED BOTH WAYS, IT WALKS THE FLOOR'S OWN GRID, issue #3005. A move to a point is refused, with or without a
		// path, when the point does not land on the navigation mesh: the engine projects the goal onto the mesh first.
		// The owner's play of 2026-12-02 found every guide refused so on floors 60 to 62, standing at the entrance for
		// minutes. So the guide steps to the next walkable cell toward the exit, a straight move whose goal is not
		// projected, which the engine accepts with or without a mesh there.
		bool bOnTheGrid = false;
		if (bRefused)
		{
			const ACataclysmDungeonFloor* Floor = nullptr;
			for (TActorIterator<ACataclysmDungeonFloor> It(GetWorld()); It && !Floor; ++It)
			{
				Floor = IsValid(*It) && It->IsBuilt() ? *It : nullptr;
			}
			if (Floor)
			{
				FAIMoveRequest Step(Floor->NextCellTowardTheExit(Guide->GetActorLocation()));
				Step.SetAcceptanceRadius(GuideGridStepAcceptanceCm);
				Step.SetUsePathfinding(false);
				Step.SetProjectGoalLocation(false);
				bOnTheGrid = MoveTo(Step) != EPathFollowingRequestResult::Failed;
				bRefused = !bOnTheGrid;
			}
		}
		if (bOnTheGrid && !bGuideWalksTheGrid)
		{
			UE_LOG(LogCataclysm, Log, TEXT("Demonic Guide: the navigation mesh refused its way to the exit, so it walks "
										   "the floor's grid toward it, from X=%.0f Y=%.0f; its own place %s the mesh"),
				   Guide->GetActorLocation().X, Guide->GetActorLocation().Y,
				   IsOnTheNavigationMesh(Guide->GetActorLocation()) ? TEXT("is on") : TEXT("is not on"));
		}
		bGuideWalksTheGrid = bOnTheGrid;
		// A MOVE REFUSED BOTH WAYS IS LOGGED, once after a move that was accepted: issue #3005, a guide that sat at the
		// floor's start with nothing in the log to say why.
		if (bRefused && bGuideMoveAccepted)
		{
			UE_LOG(LogCataclysm, Log, TEXT("Demonic Guide: its move to the exit was refused, with and without a path, "
										   "from X=%.0f Y=%.0f"),
				   Guide->GetActorLocation().X, Guide->GetActorLocation().Y);
		}
		GuideMovesRefused += bRefused ? 1 : 0;
		bGuideMoveAccepted = !bRefused;
		LastAction = ECataclysmBrainAction::Guiding;
		return LastAction;
	}

	// AND A BEARER OF FUNEREAL PROCESSION KEEPS ITS PLACE AT THE COFFIN AND DOES NOTHING ELSE, until it is sent to fight.
	// Issue #3025. A straight move, whose goal the engine does not first look for on the navigation mesh: the place is
	// always a step or two ahead on open ground, and moves with the coffin.
	if (const ACataclysmEnemyCharacter* Bearer = Cast<ACataclysmEnemyCharacter>(Driven);
		Bearer && Bearer->bIsAPoleBearer)
	{
		KeepTheBearersPlaceInTheCrowd(!Bearer->bBearsTheCoffin);
		if (Bearer->bBearsTheCoffin)
		{
			CurrentTarget = nullptr;
			bHasRoamTarget = false;
			WindingUpAbility = INDEX_NONE;
			DismissWindUpMarker();
			if (FVector::Dist2D(Bearer->GetActorLocation(), Bearer->CoffinPlace) <= BearersPlaceWithinCm)
			{
				StopMovement();
				LastAction = ECataclysmBrainAction::Idle;
				return LastAction;
			}
			FaceTravelDirection(Driven);
			FAIMoveRequest Walk(Bearer->CoffinPlace);
			Walk.SetAcceptanceRadius(BearersPlaceWithinCm * 0.5f);
			Walk.SetUsePathfinding(false);
			Walk.SetProjectGoalLocation(false);
			MoveTo(Walk);
			LastAction = ECataclysmBrainAction::Guiding;
			return LastAction;
		}
	}

	// FLEEING OUTRANKS EVERYTHING BUT A HARD STOP. A feared creature, or one a
	// rule told to flee, drops what it was winding up and moves away from the
	// point, as the stun above drops it, and makes no attack. BELOW THE STUN
	// because a stunned creature cannot act at all, flight included.
	FVector FleeSource;
	if (UCataclysmFear::FleeSourceOf(Driven, FleeSource))
	{
		WindingUpAbility = INDEX_NONE;
		ACataclysmEnemyCharacter* Fleer = Cast<ACataclysmEnemyCharacter>(Driven);
		if (Fleer)
		{
			Fleer->CancelCharge();
		}
		DismissWindUpMarker();

		// NOWHERE TO RUN WINS. Ruled 2026-09-25: a held creature cannot move
		// away from its holder, so a feared one it holds stands still.
		bLastFleeHeld = false;
		if (Fleer && Fleer->IsHeld())
		{
			StopMovement();
			bLastFleeHeld = true;
			LastFleeGoal = FVector::ZeroVector;
			LastAction = ECataclysmBrainAction::Fleeing;
			return LastAction;
		}

		LastFleeGoal = UCataclysmFear::FleeGoalFor(Driven, FleeSource);
		FAIMoveRequest Request(LastFleeGoal);
		Request.SetAcceptanceRadius(50.0f);

		// A STRAIGHT LINE WITHOUT A NAVIGATION MESH, as the chase does; AND
		// STANDING STILL WHEN EVEN THAT FAILS, which is a cornered creature.
		if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
		{
			Request.SetUsePathfinding(false);
			if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
			{
				StopMovement();
				LastFleeGoal = FVector::ZeroVector;
			}
		}
		FaceTravelDirection(Driven);

		LastAction = ECataclysmBrainAction::Fleeing;
		return LastAction;
	}

	// A FLOOR RULE'S PLAGUEBEARER, WHEN IT IS NOT FLEEING, STANDS: it attacks nobody and does not come to the player,
	// or it would walk in and flee out again. Issues #1820 and #41, The Plaguebearer. BELOW THE FLIGHT ABOVE, which is
	// what moves it.
	if (const ACataclysmEnemyCharacter* Bearer = Cast<ACataclysmEnemyCharacter>(Driven);
		Bearer && Bearer->bIsPlaguebearer)
	{
		CurrentTarget = nullptr;
		bHasRoamTarget = false;
		StopMovement();
		LastAction = ECataclysmBrainAction::Idle;
		return LastAction;
	}

	// CHOSEN BY THE CURSED ABOMINATION'S FEED, it lets go of whatever it does and runs there, by its own feet and as fast as
	// they are. After the stun and the fear, which keep it from arriving.
	if (ACataclysmEnemyCharacter* Food = Cast<ACataclysmEnemyCharacter>(Driven); Food && Food->RunsToItsEater.IsValid())
	{
		Food->CancelCharge();
		CancelWindUp();
		CurrentTarget = nullptr;
		bHasRoamTarget = false;
		if (UCataclysmSkillEffects::IsPinned(Driven))
		{
			StopMovement();
			LastAction = ECataclysmBrainAction::Idle;
			return LastAction;
		}
		FaceTravelDirection(Driven);
		FAIMoveRequest Request = MakeChaseMoveRequest(Food->RunsToItsEater.Get(), 0.0f);
		if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
		{
			Request.SetUsePathfinding(false);
			MoveTo(Request);
		}
		LastAction = ECataclysmBrainAction::Guiding;
		return LastAction;
	}

	// THE LEASH, issue #2998: a minion left more than 20 m behind breaks off whatever it is doing, a charge or a
	// wind-up included, and walks back noticing nobody until within 10 m. After a stun and fear, which keep their hold.
	// One that cannot move on the way attacks what is beside it (`AttackWhileHeldOnTheWayBack`, issue #3024).
	if (LeashToCommander(Driven))
	{
		return LastAction;
	}

	// A CHARGE ALREADY IN FLIGHT OUTRANKS EVERYTHING BELOW, and the brain does
	// NOTHING while it runs. Issue #499.
	//
	// WHY IT IS NEEDED. ContinueWindUp returns true only while the creature is
	// winding UP; it clears the wind-up and returns on the pass that LANDS the
	// ability, and for a charge that is the pass the travel STARTS on. Without
	// this test every pass afterwards ran the ordinary logic four times a second
	// on a creature in flight: it turned to face its target, ordered a walk
	// toward it, and stopped movement when it came within reach. The project
	// owner saw the first of those -- "he turns around mid charge to face you as
	// he's flying past".
	//
	// DOING NOTHING IS THE WHOLE POINT, so there is deliberately no FaceTarget
	// here. The control rotation was pointed down the lane by UseAbilitiesOn
	// before the wind-up began and nothing has moved it since, so leaving it
	// alone is what keeps the creature facing the way it is travelling. Setting
	// it again from the target's CURRENT position is exactly the defect.
	//
	// THE TRAVEL ITSELF IS NOT DRIVEN FROM HERE. AdvanceCharge runs from the
	// character's Tick, per frame, because a charge covers metres inside one
	// quarter-second thinking pass.
	//
	// AFTER THE STUN TEST, NOT BEFORE, so a stun still cancels it.
	if (const ACataclysmEnemyCharacter* Charger =
			Cast<ACataclysmEnemyCharacter>(Driven))
	{
		if (Charger->IsCharging())
		{
			// STOPPED ONCE A PASS, for the same reason the stun branch does it:
			// StopMovement is not sticky, and a charge moves the creature with
			// SetActorLocation, so any velocity the movement component still
			// carries would fight it.
			StopMovement();

			LastAction = ECataclysmBrainAction::Charging;
			return LastAction;
		}

		// AND THE CHANNEL BEFORE AN INFERNO CHARGE, WHICH STANDS. Issue #1560.
		// The row: "Channel for 2 seconds, then dash". The creature neither
		// walks nor attacks while its lane is drawn, the same commitment a
		// wind-up makes; `UCataclysmEnemyModifiers::TimedStep` runs the count
		// and sets the charge off.
		if (Charger->IsChannellingInfernoCharge())
		{
			StopMovement();

			LastAction = ECataclysmBrainAction::WindingUp;
			return LastAction;
		}
	}

	// A WIND-UP ALREADY RUNNING OUTRANKS EVERYTHING, including looking for a
	// target at all. See ContinueWindUp for why a committed attack finishes
	// whether or not what it was aimed at is still there.
	if (ContinueWindUp(Driven))
	{
		return LastAction;
	}

	// A CREATURE CHANGING PHASE STANDS AND STARTS NOTHING NEW, for the about 2 seconds the design gives the change
	// ("channels its soul-siphon animation for about 2 seconds"). AFTER THE WIND-UP ABOVE, so an attack it had already
	// begun still lands: crossing a threshold is never a way to cancel a telegraphed attack, Soul Harvest included.
	// Issue #3037, slice S4.
	if (Driven->IsChangingPhase())
	{
		StopMovement();
		LastAction = ECataclysmBrainAction::Idle;
		return LastAction;
	}

	// A CREATURE CHANNELLING ONE OF ITS OWN ATTACKS STANDS AND STARTS NOTHING NEW, the same as the phase change above, and
	// for the same place: after a wind-up already running, before a target is chosen or faced. The channel aims itself
	// (the Death boss's Soul Siphon turns its own cone), so facing the target here would turn the body away from it. NOT
	// `TakesNoHostileAction`, which would also pause the creature's modifier rows while it is attacking. Issue #3037.
	if (Driven->IsChannellingItsOwnAttack())
	{
		StopMovement();
		LastAction = ECataclysmBrainAction::Idle;
		return LastAction;
	}

	// AN ECHO OF ECHOES OF THE PAST STANDS STILL UNTIL THE GAME MODE HAS SEEN IT NOTICE THE PLAYER, THEN WALKS IN TO
	// ITS REACH OF THEM AND STOPS, AND DOES NOTHING ELSE. Issue #2740, the owner's ruling of 2026-11-18. After death, a
	// hard stop and flight, which still hold it as they hold any creature, and after the charge and wind-up branches,
	// so the attack the game mode orders runs as any creature's does. BEFORE THE CHOICE OF A TARGET, so it notices
	// nobody of its own, starts no ability and makes no swing: the game mode makes its one attack. A pinned echo stands
	// where it is held, as a pinned creature does not chase. The walk is the chase's request and its straight-line
	// fallback when there is no navigation mesh.
	if (const ACataclysmEnemyCharacter* Echo = Cast<ACataclysmEnemyCharacter>(Driven);
		Echo && Echo->bIsAnEchoOfThePast)
	{
		CurrentTarget = nullptr;
		bHasRoamTarget = false;
		AActor* Quarry = Echo->EchoMovesInOn.Get();
		if (!Quarry || Echo->EchoStandsWithinItsStrike() || UCataclysmSkillEffects::IsPinned(Driven))
		{
			StopMovement();
			if (Quarry)
			{
				FaceTarget(Driven, Quarry);
			}
			LastAction = ECataclysmBrainAction::Idle;
			return LastAction;
		}

		FaceTravelDirection(Driven);
		FAIMoveRequest Request = MakeChaseMoveRequest(Quarry, Echo->EchoMovesInToCm);
		if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
		{
			Request.SetUsePathfinding(false);
			MoveTo(Request);
		}
		LastAction = ECataclysmBrainAction::Chasing;
		return LastAction;
	}

	// TURNED INWARD OF THE AVATAR OF MADNESS: a mad enemy stands and strikes itself, and nobody else. Below a wind-up already
	// running, which lands as every attack begun does. 2026-12-22.
	if (UCataclysmMadness::StrikesOnlyItself(Driven))
	{
		CurrentTarget = nullptr;
		bHasRoamTarget = false;
		StopMovement();
		return OrderTheOrdinaryAttack(Driven, Driven);
	}

	// ONE THAT A SKILL SENDS SOMEWHERE WALKS THERE AND ATTACKS NOBODY ON THE WAY: Under Its Skin's skill enchantment, 2026-12-23
	// ("it walks where you aim"). Below an attack already begun, which lands. The walk is the guide's.
	if (FVector SentTo; UCataclysmMadness::WalksWhereItIsSent(Driven, SentTo))
	{
		CurrentTarget = nullptr;
		bHasRoamTarget = false;
		if (UCataclysmSkillEffects::IsPinned(Driven)
			|| FVector::Dist2D(Driven->GetActorLocation(), SentTo) <= RoamAcceptanceRadiusCm)
		{
			StopMovement();
			LastAction = ECataclysmBrainAction::Idle;
			return LastAction;
		}
		FaceTravelDirection(Driven);
		FAIMoveRequest Request(SentTo);
		Request.SetAcceptanceRadius(RoamAcceptanceRadiusCm);
		Request.SetUsePathfinding(true);
		if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
		{
			Request.SetUsePathfinding(false);
			MoveTo(Request);
		}
		LastAction = ECataclysmBrainAction::Guiding;
		return LastAction;
	}

	// WHAT IS THERE NOW, AND WITH NOTHING THERE WHOM IT NOTICED IN THE LAST FIVE SECONDS: `ChooseTarget`'s two halves, taken
	// apart because only somebody within its own notice and seen is noticed anew, keeps it from forgetting and makes it
	// call. Not a taunter, an order's target or what a squadmate sees, from further off. 2026-12-23.
	AActor* const There = ChooseFromWhatIsThere();
	if (const ACataclysmCharacterBase* Seen = Cast<ACataclysmCharacterBase>(There);
		Seen && KeepsFromForgetting(*Seen))
	{
		Notice(There, /*bByItself=*/true);
	}
	AActor* Target = There ? There : NoticedEarlier();

	// A FLOOR RULE'S HUNGRY CREATURE WALKS TO THE NEAREST DROP WITHIN REACH AND EATS IT BEFORE IT CHASES THE PLAYER,
	// unless what it would fight is already within its attack reach, where it fights. Issues #1820 and #41, Famished
	// Beasts. The game mode's beat does the eating. The walk is the guide's: the roam's acceptance radius and the same
	// straight-line fallback when there is no navigation mesh. BELOW THE CHARGE AND THE WIND-UP, which it does not cut.
	// "WITHIN ITS ATTACK REACH" IS THE SWING'S OWN TEST, `IsInReach`, the contact tolerance and the target's width
	// included; until issue #2706 this compared the bare reach, so a Brute pressed against the player went to eat.
	if (const ACataclysmEnemyCharacter* Hungry = Cast<ACataclysmEnemyCharacter>(Driven);
		Hungry && Hungry->bSeeksDropsForTheFloorRule && !IsInReach(Driven, Target))
	{
		if (const AActor* Drop = UCataclysmDungeonModifierEffects::FamishedBeastsNearestDrop(
				GetWorld(), Driven->GetActorLocation(), UCataclysmDungeonModifierEffects::FamishedBeastsSeekWithinCm))
		{
			bHasRoamTarget = false;
			FaceTravelDirection(Driven);
			FAIMoveRequest Request(Drop->GetActorLocation());
			Request.SetAcceptanceRadius(RoamAcceptanceRadiusCm);
			Request.SetUsePathfinding(true);
			if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
			{
				Request.SetUsePathfinding(false);
				MoveTo(Request);
			}
			LastAction = ECataclysmBrainAction::SeekingADrop;
			return LastAction;
		}
	}

	// A FIGHT STARTS WHEN SOMEBODY IT COULD NOT SEE BEFORE IS NOTICED AND EITHER
	// NOBODY ELSE WAS FIGHTING OR THIS IS A BOSS. That is the first of the five
	// events section 6 writes on, and this is the only moment in the game that
	// answers to the description. Losing a target and finding it again counts as
	// a second fight starting, which is right: the player walked away and came
	// back.
	//
	// UNTIL 2026-12-21 EVERY CREATURE THAT NOTICED SOMEBODY RAISED IT, so a pack
	// wrote the whole run record once for each of its members. `StartsAFight` has
	// the rule.
	//
	// A TARGET THAT DIED IS STILL HELD HERE, so going from it straight to the next
	// one is not a notice, and the kill's own save is not followed by this one.
	const bool bJustNoticedSomebody = Target != nullptr && CurrentTarget == nullptr;

	NoteTheChoice(*Driven, Target);
	CurrentTarget = Target;

	if (bJustNoticedSomebody && StartsAFight(Target))
	{
		UCataclysmSaveWriter::NoteTriggerIn(GetWorld(),
											ECataclysmSaveTrigger::FightStarted);
	}

	if (!Target && UCataclysmMadness::LeavesItsAuthorAlone(Driven))
	{
		// NOT YOU: "with nobody else near, a mad enemy stands still".
		bHasRoamTarget = false;
		StopMovement();
		LastAction = ECataclysmBrainAction::Idle;
		return LastAction;
	}

	if (!Target)
	{
		// WHAT USED TO BE HERE WAS AN UNCONDITIONAL StopMovement(). It was
		// right when standing still was the only thing to do with nothing in
		// sight, and it is a trap now: Think runs four times a second, so a
		// StopMovement on this path cancels every roam leg a quarter second
		// after it is ordered and the character never takes a step. Stopping is
		// now Roam's business, which does it once on arrival rather than every
		// pass.
		//
		// AND FOLLOWING COMES FIRST, WHICH IS NEW IN ISSUE #1517. A creature
		// with a commander walks back to it; only one that has nobody to follow
		// falls through to roaming. Returns Idle when there is no commander or
		// when this body is a deployed gadget, and the line below then runs
		// unchanged -- which is every monster in the game.
		const ECataclysmBrainAction Followed = FollowCommander(Driven);
		if (Followed != ECataclysmBrainAction::Idle)
		{
			return Followed;
		}

		return Roam();
	}

	// IT HAS SOMETHING TO CHASE, SO WHATEVER IT WAS WALKING TO IS STALE. Left
	// set, the roam target it had before it noticed the player would be resumed
	// the moment the player left again, sending it back to a point it chose for
	// reasons that no longer exist.
	//
	// WHAT IT PICKS INSTEAD IS NEAR THE ANCHOR, NOT NEAR WHERE THE CHASE ENDED,
	// because ChooseRoamTarget always draws around RoamAnchor and the anchor is
	// set once at possession. So a character that chased the player across the
	// level and lost them walks back toward where it started. That is a soft
	// leash-return and it is a good thing, but it arrived as a consequence of
	// anchoring rather than as a designed rule -- there is still no leash while
	// the target is in sight, which is the part issue #383 asks for.
	bHasRoamTarget = false;
	RoamPauseUntil = 0.0f;

	// NO CLEAR SHOT, NO SHOT: IT CLOSES ON ITS TARGET INSTEAD, whatever the distance, and uses no ability. Only a
	// character that says it needs one asks (`HasAClearShotAt`), the Corrupted Sentinel since the owner's "Walk
	// everywhere" (2026-11-27); every other answers true and goes on below unchanged. Aimed at the target itself
	// rather than short of it, so a Sentinel in range behind a wall walks round it until it can see the player.
	if (!Driven->HasAClearShotAt(Target))
	{
		if (UCataclysmSkillEffects::IsPinned(Driven))
		{
			StopMovement();
			FaceTarget(Driven, Target);
			LastAction = ECataclysmBrainAction::Pinned;
			return LastAction;
		}
		FaceTravelDirection(Driven);
		FAIMoveRequest Request = MakeChaseMoveRequest(Target, /*ReachCm=*/0.0f);
		if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
		{
			Request.SetUsePathfinding(false);
			MoveTo(Request);
		}
		LastAction = ECataclysmBrainAction::Chasing;
		return LastAction;
	}

	// NO ROOM BEHIND IT FOR ITS OWN BODY: IT WALKS ON BEFORE IT STANDS TO ATTACK, or half of it would be in the wall. Only a creature
	// that needs that room, the Corrupted Sentinel; every other goes on below unchanged. Ruled 2026-12-24.
	if (WalksOnForRoomBehind(Driven, Target))
	{
		LastAction = ECataclysmBrainAction::Chasing;
		return LastAction;
	}

	// THE REACH AGAINST THIS TARGET, which is the designed reach against the player and longer against a wider body.
	// Issue #2706; see `ReachAgainstCm`. The chase below aims short of it, and `IsInReach` decides with it.
	const float Reach = ReachAgainstCm(Driven, Target);

	// HORIZONTAL DISTANCE, NOT 3D DISTANCE. Reach is a floor-plane question --
	// how close is it standing -- and capsule centres sit at different heights,
	// so a 3D distance charges melee reach for a height difference nobody chose.
	//
	// This matters because contact reach is exact. The model derives it as
	// PLAYER_BODY_RADIUS + body_radius (ring_distance in
	// sim/cataclysm_sim/enemy_abilities.py), which for the Brute is
	// 0.42 + 0.48 = 0.90 m, and the engine's capsules are the same 42 and 48 cm.
	// The player's capsule half-height is 96 and an enemy's is 80, so two of them
	// touching are 16 cm apart vertically. In 3D that is
	// sqrt(90^2 + 16^2) = 91.4 cm, which is greater than the 90 cm reach, so a
	// Brute pressed against the player would read as out of reach and chase for
	// ever without landing a hit.
	//
	// Nothing that existed before this changes behaviour: the training dummy's
	// reach is 200 cm and the imp's is well clear of contact, so both were
	// already far outside the margin this affects. Issue #373.
	const float Distance = FVector::Dist2D(
		Driven->GetActorLocation(), Target->GetActorLocation());

	// ABILITIES BEFORE EVERYTHING ELSE, INCLUDING BEFORE THE CHASE. An ability
	// that reaches beyond the melee reach is the only reason a creature would
	// stop walking at something it cannot touch yet, so asking here rather than
	// after the reach test is what lets a Brute throw a rock while closing.
	// Returns Idle when it has nothing to use, and the ordinary logic below
	// then runs unchanged.
	// A WAR SQUAD WHOSE LEADER HAS JUST FALLEN STARTS NO ATTACK FOR `LeaderFallPauseSeconds`: no ability and no swing.
	// It still walks to its target and turns to it, as individuals now. War creature squads slice S3a, ruling 8 of
	// 2026-12-13. BELOW THE WIND-UP ABOVE, so an attack it had already begun still lands: its warning was shown.
	if (const ACataclysmWarCreatureCharacter* Shaken = Cast<ACataclysmWarCreatureCharacter>(Driven);
		Shaken && Shaken->HoldsFireAfterItsLeaderFell())
	{
		if (IsInReach(Driven, Target) || UCataclysmSkillEffects::IsPinned(Driven))
		{
			StopMovement();
			FaceTarget(Driven, Target);
		}
		else
		{
			FaceTravelDirection(Driven);
			FAIMoveRequest Request = MakeChaseMoveRequest(Target, Reach);
			if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
			{
				Request.SetUsePathfinding(false);
				MoveTo(Request);
			}
		}
		LastAction = ECataclysmBrainAction::NotAttacking;
		return LastAction;
	}

	// AN ARCHER DRAWING ITS LEADER'S VOLLEY STARTS NO ATTACK UNTIL THE VOLLEY LANDS: no ability and no swing, so the
	// volley has a visible cause (the coordinating session's ruling, slice S4a, 2026-12-13). It still keeps or walks to
	// its place below; an attack it had already begun still lands, its warning having been shown.
	const ACataclysmWarCreatureCharacter* Volleying = Cast<ACataclysmWarCreatureCharacter>(Driven);
	const bool bDrawsAVolley = Volleying && Volleying->DrawsAVolley();
	if (!bDrawsAVolley)
	{
		const ECataclysmBrainAction Used = UseAbilitiesOn(Driven, Target, Distance);
		if (Used != ECataclysmBrainAction::Idle)
		{
			return Used;
		}

		// A CREATURE THAT GETS ROUND TO ITS TARGET'S SIDE BEFORE ITS ATTACK RUNS THERE instead of swinging or chasing: the
		// Rift Duelist, step 5a of the Void plan (2026-12-21). AFTER ITS ABILITIES, so the pass on which it is no longer
		// held back is the pass its attack begins. Every other creature answers that it is not circling.
		const ECataclysmBrainAction Circled = CircleRoundTo(Driven, Target);
		if (Circled != ECataclysmBrainAction::Idle)
		{
			return Circled;
		}

		// A PLAIN SWING AT WHAT STANDS IN ITS REACH, its target being out of it: its basic attack only, so its other
		// abilities stay on its target. The owner, 2026-12-12: "There's nothing wrong with a good sword swing against
		// nearby enemies" (fix/warlord-play-1). Only a creature that says so; every other creature is unchanged.
		const ECataclysmBrainAction Swung = SwingAtWhatIsInReach(Driven, Target);
		if (Swung != ECataclysmBrainAction::Idle)
		{
			return Swung;
		}
	}

	// A WAR SQUAD IN FORMATION KEEPS ITS PLACES. War creature squads slice S3a, 2026-12-13 (`docs/Proposal_War_Creatures.md`,
	// "The formation"; the coordinating session's rulings of that day). A member further than
	// `DriftBeforeWalkingBackCm` from its place walks back to it instead of chasing, and starts no ordinary attack on
	// the way; within it, it stands and faces its target, and strikes only what is within its reach from there. AFTER
	// ITS ABILITIES, which it still uses from wherever it stands. A pinned member cannot walk, and is left to the pin
	// below. Every creature that is not in a War squad's formation answers false and goes on unchanged.
	if (ACataclysmWarCreatureCharacter* Soldier = Cast<ACataclysmWarCreatureCharacter>(Driven))
	{
		FVector Place;
		if (Soldier->FormationPlaceFor(Target, Place))
		{
			FormationGoal = Place;
			const bool bAway =
				FVector::Dist2D(Driven->GetActorLocation(), Place) > FCataclysmWarFormationRules::DriftBeforeWalkingBackCm;
			if (bAway && !UCataclysmSkillEffects::IsPinned(Driven))
			{
				FaceTravelDirection(Driven);
				FAIMoveRequest Request(Place);
				Request.SetAcceptanceRadius(FCataclysmWarFormationRules::DriftBeforeWalkingBackCm * 0.5f);
				Request.SetUsePathfinding(true);
				if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
				{
					Request.SetUsePathfinding(false);
					MoveTo(Request);
				}
				LastAction = ECataclysmBrainAction::WalkingToItsPlace;
				return LastAction;
			}
			if (!bAway && !IsInReach(Driven, Target))
			{
				StopMovement();
				FaceTarget(Driven, Target);
				LastAction = ECataclysmBrainAction::HoldingItsPlace;
				return LastAction;
			}
		}
	}

	// STILL DRAWING THE VOLLEY, and out of its formation or within its reach: it stands and faces its target.
	if (bDrawsAVolley)
	{
		StopMovement();
		FaceTarget(Driven, Target);
		LastAction = ECataclysmBrainAction::HoldingItsPlace;
		return LastAction;
	}

	// PLUS A TOLERANCE, because the Brute's reach IS its contact distance and a
	// collision solver never leaves two touching capsules at exactly the
	// distance where they touch. See ContactToleranceCm for the measurement
	// this comes from and why no other enemy needs it.
	//
	// ASKED OF `IsInReach`, the one test the swing's landing and Famished Beasts
	// ask too, so the three cannot disagree. Issue #2706.
	if (!IsInReach(Driven, Target))
	{
		// A PINNED CREATURE DOES NOT CHASE, AND STILL FACES WHAT IT IS FIGHTING.
		// `ForcedMovement=Pin` holds a target where it stands and leaves
		// everything else working -- it turns, it uses abilities and it swings at
		// whatever comes within reach. That is the whole difference between a pin
		// and the hard stop above, which returns before any of this.
		//
		// AFTER `UseAbilitiesOn` RATHER THAN BEFORE IT, so a pinned creature can
		// still throw a rock at a player standing out of its reach. Four Spear
		// skills pin, and one that made a creature harmless as well as immobile
		// would be a stun by another name.
		//
		// EVERY PASS, NOT ONCE. Think runs four times a second and StopMovement is
		// not sticky, which is the same trap the stun branch above records.
		if (UCataclysmSkillEffects::IsPinned(Driven))
		{
			StopMovement();
			FaceTarget(Driven, Target);
			LastAction = ECataclysmBrainAction::Pinned;
			return LastAction;
		}

		// BACK TO FACING WHERE IT WALKS. An ability that made it turn on the
		// spot left the movement component pointed at the controller's
		// rotation, and a creature that then chases would walk forward while
		// still facing wherever it last aimed. Issue #457.
		FaceTravelDirection(Driven);

		FAIMoveRequest Request = MakeChaseMoveRequest(Target, Reach);

		// A STRAIGHT LINE WHEN THERE IS NO NAVIGATION MESH. Pathfinding needs a
		// NavMeshBoundsVolume in the level; without one the request fails and,
		// with no fallback, the pawn stands still and nothing says why -- the
		// same failure the player's click-to-move has, recorded on
		// UCataclysmLevelAuthoring::BuildNavigation. Walking straight at the
		// target ignores walls, which is wrong in a real level, but a level with
		// no navigation mesh is already broken and a monster that visibly walks
		// at you is a far easier fault to notice than one that does nothing.
		if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
		{
			Request.SetUsePathfinding(false);
			MoveTo(Request);
		}

		LastAction = ECataclysmBrainAction::Chasing;
		return LastAction;
	}

	// In reach. Stop walking before hitting, so that a pawn does not push its
	// target along in front of it while attacking.
	StopMovement();

	// TURNS TO FACE, BUT DOES NOT WAIT TO BE FACING. Issue #457 asked for
	// directional ABILITIES to wait, and an ordinary swing is deliberately not
	// held to that: the Brute turns at 180 degrees per second and a player
	// circling at its reach sweeps 223, so a swing that waited for facing would
	// make a Brute unable to land any melee hit at all on a player who keeps
	// circling. That is a balance change nobody asked for, and it should be a
	// decision rather than a side effect of this one. Turning without waiting
	// fixes the thing that was actually wrong -- a creature visibly swinging at
	// nothing while its target stands behind it.
	FaceTarget(Driven, Target);

	return OrderTheOrdinaryAttack(Driven, Target);
}

ECataclysmBrainAction ACataclysmEnemyController::OrderTheOrdinaryAttack(ACataclysmCharacterBase* Driven, AActor* Target)
{
	// AND A CREATURE THAT STARTS NOTHING HOSTILE STOPS HERE. Issue #1680.
	//
	// AFTER `StopMovement` AND `FaceTarget`, WHICH IS THE WHOLE SHAPE OF THIS.
	// It still walks to its target and still turns to it; it simply never
	// strikes. Refusing earlier -- by declining to pick a target at all --
	// would stop the walking too, and a creature whose roam radius is zero
	// would then stand where it spawned for the whole floor. The row wants
	// the player to have to deal with the medic, which they need not do if it
	// never comes to them.
	//
	// BEFORE THE STATE IS RECORDED, not after. `Attacking` is set below ahead
	// of the interval check, so setting it and skipping the blow would report
	// a creature attacking for a whole floor while it never does.
	if (Driven->TakesNoHostileAction())
	{
		LastAction = ECataclysmBrainAction::NotAttacking;
		return LastAction;
	}

	LastAction = ECataclysmBrainAction::Attacking;

	// ONE WITH NOTHING BUT ABILITIES WAITS FOR THEM, and its interval is not begun anew by a blow it does not strike. BUT ON
	// ITSELF (Turned Inward of the Avatar of Madness) it lands one blow of its ability, in `StrikeItself`.
	const ACataclysmEnemyCharacter* const AsCreature = Cast<ACataclysmEnemyCharacter>(Driven);
	if (AsCreature && Target != Driven && !AsCreature->HasAnOrdinaryAttack())
	{
		return LastAction;
	}

	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	// AND THE MARK MAKES THE ARMY SWING FASTER AT IT. Quarry grants "30%
	// attack speed while the mark holds", and attacking faster is a shorter
	// interval. `AttackIntervalScaleFor` answers 1 for everything that is not
	// a commanded creature hitting its commander's quarry, which is every
	// creature in the game but a Ritualist's army.
	//
	// HERE RATHER THAN INSIDE `SecondsBetweenAttacks`, because that is a
	// property of the creature and this is a property of what it is hitting.
	// It is also the one place a minion and a subjugated enemy share: they are
	// different classes with different overrides and one controller.
	const float Interval = Driven->SecondsBetweenAttacks()
		* UCataclysmCommand::AttackIntervalScaleFor(Driven, Target);
	if (!bHasAttacked || Now - LastAttackTime >= Interval)
	{
		// AS OF WHEN IT WAS DUE, IF THIS IS THE FIRST THOUGHT SINCE. See `LateByAThought`.
		// THE FIRST BLOW OF A SUMMON IS DUE WHEN IT HAS RISEN, so none of its time is lost to the thoughts' quarter seconds.
		const ACataclysmMinion* const Summon = Cast<ACataclysmMinion>(Driven);
		const float FirstDueAt = Summon ? Summon->ActsFromSeconds() : 0.0f;
		LastAttackTime = Now
			- (bHasAttacked ? LateByAThought(LastAttackTime + Interval, Now)
							: FirstDueAt > 0.0f ? LateByAThought(FirstDueAt, Now) : 0.0f);
		bHasAttacked = true;
		// SEEN AS IT SWINGS: Death's Shadow Step, "Become invisible when not attacking", 2026-11-24. Before the swing,
		// so a blow that lands at once is struck by a creature already seen.
		UCataclysmEnemyModifiers::RevealForShadowStep(Driven);
		// THE ATTACK ITS BRAIN CHOSE, which is `AttackTarget` for every creature but a minion that fires its shot as a
		// bolt (Ballista's fan, ruled by the coordinating session 2026-12-10; the Skeletal Mage's bolts, 2026-12-16).
		if (ACataclysmEnemyCharacter* Inward = Target == Driven ? Cast<ACataclysmEnemyCharacter>(Driven) : nullptr)
		{
			Inward->StrikeItself();
		}
		else
		{
			Driven->AttackChosenByItsBrain(Target);
		}
		// RECORDED FOR ECHOES OF THE PAST: its last attack was the ordinary one.
		if (ACataclysmEnemyCharacter* Recorded = Cast<ACataclysmEnemyCharacter>(Driven))
		{
			Recorded->LastAttackUsed = ACataclysmEnemyCharacter::OrdinaryAttackUsed;
		}
		++AttacksOrdered;
	}

	return LastAction;
}

bool ACataclysmEnemyController::AbilityNeedsFacing(
	const FCataclysmEnemyAbility& Ability)
{
	// A PROJECTILE AND A CHARGE ARE THE DIRECTIONAL SHAPES. See the header for
	// why a Strike must not require facing: the Brute's Stomp is a full ring
	// precisely so that standing behind it is not the answer to it.
	//
	// A CHARGE MUST WAIT TO BE FACING, AND MORE SO THAN A SHOT. The lane is
	// fixed when the wind-up starts and the creature travels down it, so a
	// charge begun while turned away does not merely miss -- it carries the
	// creature further from its target than it started. Issue #491.
	// AND AN ABILITY THAT SAYS SO ITSELF (`bTurnsFirst`).
	return Ability.Shape == ECataclysmSkillShape::Projectile
		|| Ability.Shape == ECataclysmSkillShape::Movement || Ability.bTurnsFirst;
}

float ACataclysmEnemyController::DegreesOffTarget(const AActor* Driven,
												  const AActor* Target)
{
	if (!Driven || !Target)
	{
		// Reads as "facing". A missing actor must not leave a creature turning
		// on the spot for ever waiting for an angle that can never be measured.
		return 0.0f;
	}

	FVector ToTarget = Target->GetActorLocation() - Driven->GetActorLocation();
	ToTarget.Z = 0.0f;
	if (ToTarget.IsNearlyZero())
	{
		// Standing on the same spot. There is no direction to face, so any
		// facing is as correct as any other.
		return 0.0f;
	}

	FVector Forward = Driven->GetActorForwardVector();
	Forward.Z = 0.0f;
	if (Forward.IsNearlyZero())
	{
		return 0.0f;
	}

	const float Cosine = FVector::DotProduct(ToTarget.GetSafeNormal(),
											 Forward.GetSafeNormal());
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cosine, -1.0f, 1.0f)));
}

void ACataclysmEnemyController::FaceTarget(ACataclysmCharacterBase* Driven,
										   const AActor* Target)
{
	if (!Driven || !Target)
	{
		return;
	}

	UCharacterMovementComponent* Movement = Driven->GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	// THE ORDER MATTERS. PhysicsRotation checks bOrientRotationToMovement first
	// and only falls through to the controller's rotation when it is off, so
	// leaving it on would make every line below do nothing.
	Movement->bOrientRotationToMovement = false;
	Movement->bUseControllerDesiredRotation = true;

	FVector ToTarget = Target->GetActorLocation() - Driven->GetActorLocation();
	ToTarget.Z = 0.0f;
	if (ToTarget.IsNearlyZero())
	{
		return;
	}

	// YAW ONLY. The creature stands upright whatever height its target is at,
	// and RotationRate carries zero for pitch and roll in any case, so a pitch
	// here would be a value nothing could ever turn toward.
	FRotator Facing = ToTarget.Rotation();
	Facing.Pitch = 0.0f;
	Facing.Roll = 0.0f;
	SetControlRotation(Facing);
}

void ACataclysmEnemyController::FaceTravelDirection(
	ACataclysmCharacterBase* Driven)
{
	if (!Driven)
	{
		return;
	}

	if (UCharacterMovementComponent* Movement = Driven->GetCharacterMovement())
	{
		Movement->bUseControllerDesiredRotation = false;
		Movement->bOrientRotationToMovement = true;
	}
}

FVector ACataclysmEnemyController::FloorUnder(
	const ACataclysmCharacterBase* Driven, const FVector& Point)
{
	// THE WALKING SURFACE UNDER THE POINT ITSELF, WHEN THERE IS ONE. Issue #2878.
	// This used to be the creature's own capsule bottom moved under the point's
	// X and Y, so wherever the point lay over ground higher than the creature's
	// -- a target standing on the exit stairs, whose top tier is 60 cm up -- it
	// was inside that ground: the lobbed shots (the Brute's rock, the Sentinel's
	// mortar, the Gatekeeper's Soulfall) ended their flight there, and
	// Soulfall's burning ground, the far end of Hellrush's burning lane and
	// Inferno Charge's path were laid there. A flat shot and a charge read only
	// its X and Y, so they are unchanged.
	//
	// STILL ONE FUNCTION, SO EVERY CALLER STILL AGREES. The reason this answered
	// from the creature's capsule was that every caller had to get the same
	// answer, and the creature was the one constant. A search of the world is as
	// constant: the same point gives the same surface to every caller that asks,
	// and they all ask here.
	//
	// THE SURFACE, NOT THE CAPSULE'S 2 CM GAP ABOVE IT. A gameplay point, which
	// a lob lands on and a zone is laid at; the marker drawn there adds its own
	// lift (`ACataclysmTelegraphMarker`'s spawn asks `OnTheFloor`).
	float SurfaceZ = 0.0f;
	if (Driven
		&& CataclysmEffectPlacement::FloorSurfaceUnder(Driven->GetWorld(), Point, SurfaceZ))
	{
		return FVector(Point.X, Point.Y, static_cast<double>(SurfaceZ));
	}

	// WITH NO SURFACE UNDER IT, THE CREATURE'S OWN FLOOR, as before. Every test
	// world that builds no geometry lands here, and so does a point out over the
	// void. An actor's location is its capsule centre, so dropping by the
	// capsule's half height is what turns a point about a character into a point
	// on the ground it is standing on.
	float HalfHeightCm = 0.0f;
	if (Driven)
	{
		if (const UCapsuleComponent* Capsule = Driven->GetCapsuleComponent())
		{
			HalfHeightCm = Capsule->GetScaledCapsuleHalfHeight();
		}
	}

	const float FloorZ = Driven
		? Driven->GetActorLocation().Z - HalfHeightCm
		: Point.Z;
	return FVector(Point.X, Point.Y, FloorZ);
}

FVector ACataclysmEnemyController::AimPointFor(
	const ACataclysmCharacterBase* Driven, const AActor* Target,
	const FCataclysmEnemyAbility& Ability)
{
	if (!Driven)
	{
		return FVector::ZeroVector;
	}

	// A CHARGE AIMS AT THE END OF ITS OWN LANE, NOT AT ITS TARGET, and that is
	// the whole difference between this shape and the other two. Issue #491.
	//
	// The design says the creature is committed and runs the full distance
	// whether or not anything is still there -- "it ends up ten metres past the
	// player, facing away, and covering that ground again ... is the window the
	// telegraph buys". So the point that both the marker and the travel are
	// built from has to be the far end of the range, not wherever the target
	// happened to be standing.
	//
	// ALONG THE CREATURE'S FACING, WHICH IS WHY IT WAITED TO BE FACING.
	// AbilityNeedsFacing returns true for this shape, so UseAbilitiesOn has
	// already turned the creature at its target and returned Turning until it
	// was pointed there. Read here, that forward vector IS the aim.
	if (Ability.Shape == ECataclysmSkillShape::Movement)
	{
		FVector Forward = Driven->GetActorForwardVector();
		Forward.Z = 0.0f;
		Forward = Forward.GetSafeNormal();

		return FloorUnder(Driven,
						  Driven->GetActorLocation()
							  + Forward * Ability.MaxRangeCm);
	}

	// A SHOT THAT FLIES ITS WHOLE RANGE is aimed through its target at that range's end, and its lane is drawn there.
	if (Ability.Shape == ECataclysmSkillShape::Projectile && Ability.bFliesItsWholeRange && Target)
	{
		const FVector Along = (Target->GetActorLocation() - Driven->GetActorLocation()).GetSafeNormal2D();
		if (!Along.IsNearlyZero())
		{
			return FloorUnder(Driven, Driven->GetActorLocation() + Along * Ability.MaxRangeCm);
		}
	}

	// ON THE FLOOR, NOT AT THE TARGET'S MIDDLE. Issue #471. A character's actor
	// location is its capsule centre, which for the player is 96 cm up, and this
	// value is BOTH what the marker is drawn at and what the shot is aimed at.
	// Left unflattened, every marker flattened it for itself and the shot did
	// not, so the Brute's lobbed rock ended its flight a metre above the circle
	// it had drawn. `docs/DECISIONS.md` records the rule it broke: a telegraphed
	// attack that marks a place must arrive at that place.
	return FloorUnder(Driven, Target ? Target->GetActorLocation()
									 : Driven->GetActorLocation());
}

void ACataclysmEnemyController::ShowWindUpMarker(
	ACataclysmCharacterBase* Driven, const FCataclysmEnemyAbility& Ability)
{
	// Whatever is still up from a previous wind-up goes first. Nothing should
	// reach here with one still drawn, and if something ever does, one marker
	// on the floor is a bug and two is a bug that is also confusing.
	DismissWindUpMarker();

	if (!Driven)
	{
		return;
	}

	// ON THE GROUND, NOT AT THE CREATURE'S MIDDLE. An actor's location is its
	// capsule centre, which for a Brute is 130 cm up. A marker drawn there
	// floats at chest height and reads as a wall rather than as a patch of
	// floor.
	const FVector Feet = FloorUnder(Driven, Driven->GetActorLocation());

	// A QUICK CAST DRAWS NOTHING ON THE GROUND. The bolt in flight is its
	// warning, and the cast flare at the creature says it is coming: the owner's
	// requirement of 2026-11-21, "Make sure those attacks can actually be seen".
	// Issue #2808; see `FCataclysmEnemyAbility::bDrawsNoMarker`.
	if (Ability.bDrawsNoMarker)
	{
		// AN ATTACK WITH A WIND-UP OF ITS OWN SAYS SO ITSELF, begun beside this. 2026-12-23.
		if (!Ability.bDrawsNoCastFlare && !FCataclysmEnemyVisuals::HasOwn(FCataclysmEnemyVisuals::OwnerOf(Driven), Ability.Name, ECataclysmEnemyMoment::WindUp))
		{
			UCataclysmCastEffect::PlayFor(Driven, WindUpAimedAt - Driven->GetActorLocation(),
				UCataclysmSkillEffects::DamageTypeOf(Driven), Ability.MarkerRadiusCm);
		}
		return;
	}

	// THE MARKER'S OWN LIFESPAN IS A BACKSTOP, AND IT MUST OUTLAST THE LANDING.
	// The landing removes the marker (`ContinueWindUp`), on the first frame at
	// or after the wind-up's length, so a lifespan of exactly that length could
	// take the marker off the floor a frame before the attack it warns about.
	// Issue #413 found the same fault when a landing could come a tenth of a
	// second after the designed figure; since issue #2808 it is at most a
	// frame, and a thinking interval is a margin far wider than any frame.
	// A LOB'S CIRCLE IS NOT REMOVED BY THE LANDING but handed to its shot, and
	// its backstop is set again then, to the flight plus a thinking interval
	// (`HandLobWarningToItsShot`, issue #3217).
	const float ShownForSeconds = Ability.WindUpSeconds + ThinkIntervalSeconds;

	switch (Ability.Shape)
	{
	case ECataclysmSkillShape::Strike:
		// A CONE IS DRAWN AS A CONE, toward where the wind-up was aimed; its own forward when that is its own feet.
		if (Ability.ConeAngleDegrees > 0.0f && Ability.ConeAngleDegrees < 360.0f)
		{
			FVector Facing = WindUpAimedAt - Feet;
			Facing.Z = 0.0f;
			if (Facing.IsNearlyZero())
			{
				Facing = Driven->GetActorForwardVector();
			}
			WindUpMarker = ACataclysmTelegraphMarker::ShowCone(
				Driven, Feet, Facing, Ability.MarkerRadiusCm, Ability.ConeAngleDegrees, ShownForSeconds);
			return;
		}
		// CENTRED ON THE CREATURE, because that is where a Strike hits from.
		// The Brute's stomp sweeps from its own location, so the circle drawn
		// here is the circle that sweep will use.
		WindUpMarker = ACataclysmTelegraphMarker::ShowCircle(
			Driven, Feet, Ability.MarkerRadiusCm, ShownForSeconds);
		return;

	case ECataclysmSkillShape::Projectile:
		if (Ability.bArcsOntoItsTarget)
		{
			// WHERE IT COMES DOWN, because a lobbed shot passes over everything
			// between here and there. Marking the lane would tell the player to
			// leave ground on which nothing is going to happen, and a marker
			// that is wrong once is a marker they stop reading. Issue #459.
			//
			// DRAWN AT THE AIM POINT ITSELF, NOT AT A FLATTENED COPY OF IT.
			// Issue #471. This used to read the X and Y and substitute the
			// creature's floor height, which was right for the marker and left
			// the SHOT still aimed at the target's capsule centre, 96 cm up.
			// The rock therefore finished its flight a metre above the circle
			// this drew. WindUpAimedAt is now on the floor when it is captured,
			// so there is one point rather than two that have to agree.
			//
			// AND IT STAYS UNTIL THE SHOT COMES DOWN, not only until it is let
			// go. Issue #3217; see `HandLobWarningToItsShot`.
			WindUpMarker = ACataclysmTelegraphMarker::ShowCircle(
				Driven, WindUpAimedAt, Ability.MarkerRadiusCm, ShownForSeconds);
			return;
		}

		// FROM THE CREATURE TO WHERE IT AIMED. Both ends lie on the ground at
		// the creature's feet, so the lane lies on the floor rather than tilting
		// toward wherever the target's capsule centre happened to be. The far
		// end needs no flattening here since issue #471, because WindUpAimedAt
		// is captured on the floor.
		WindUpMarker = ACataclysmTelegraphMarker::ShowLine(
			Driven, Feet, WindUpAimedAt, Ability.MarkerRadiusCm, ShownForSeconds);
		return;

	case ECataclysmSkillShape::Movement:
		// THE GROUND THE CREATURE WILL RUN OVER. The design's telegraph table
		// gives the Movement shape "the path the enemy will travel, of width
		// 2 x Radius", which is the same lane a flat projectile draws and is
		// drawn by the same call.
		//
		// TO THE END OF THE LANE, NOT TO THE TARGET. WindUpAimedAt holds the far
		// end of the charge for a Movement ability rather than the target's
		// feet -- see UseAbilitiesOn -- because a charge runs its full range and
		// ends PAST whatever it was aimed at. A lane drawn only as far as the
		// player would stop short of where the creature finishes, so the marker
		// would be telling the truth about the beginning of the charge and not
		// about the end of it.
		//
		// AND IT IS THE SAME POINT THE CHARGE ITSELF RUNS TO, which is the
		// discipline issue #471 established after the Brute's rock landed a
		// metre above the circle it had drawn: one point, read twice, rather
		// than two that have to agree.
		WindUpMarker = ACataclysmTelegraphMarker::ShowLine(
			Driven, Feet, WindUpAimedAt, Ability.MarkerRadiusCm, ShownForSeconds);
		return;

	default:
		// SelfBuff, Summon, Debuff, Aura and None. The first three have no
		// marker in the design at all and are answered by interrupting rather
		// than by walking out of. Aura does have one in
		// sim/cataclysm_sim/enemy_abilities.py and no enemy in the project has
		// one yet, so it is not built; when one is, it lands here.
		return;
	}
}

void ACataclysmEnemyController::CancelWindUp()
{
	WindingUpAbility = INDEX_NONE;
	DismissWindUpMarker();
}

TArray<const ACataclysmProjectile*> ACataclysmEnemyController::ShotsOwnedBy(const ACataclysmCharacterBase* Driven)
{
	TArray<const ACataclysmProjectile*> Shots;
	UWorld* World = Driven ? Driven->GetWorld() : nullptr;
	if (World)
	{
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Driven)
			{
				Shots.Add(*It);
			}
		}
	}
	return Shots;
}

void ACataclysmEnemyController::HandLobWarningToItsShot(ACataclysmCharacterBase* Driven,
	ACataclysmTelegraphMarker* Marker, const TArray<const ACataclysmProjectile*>& ShotsBefore)
{
	if (!Marker)
	{
		return;
	}
	UWorld* World = Driven ? Driven->GetWorld() : nullptr;
	ACataclysmProjectile* Shot = nullptr;
	if (World)
	{
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			ACataclysmProjectile* Candidate = *It;
			// ITS OWN, LOBBED, NOT IN THE AIR BEFORE THIS THROW, AND NOT ALREADY CARRYING A CIRCLE. NOR A SHELL ONLY SEEN
			// FALLING (`ACataclysmProjectile::FallOnto`): its circle is the barrage's own, and it is not this throw.
			if (IsValid(Candidate) && Candidate->GetOwner() == Driven && Candidate->FlightSeconds > 0.0f
				&& !Candidate->bFinished && !Candidate->IsOnlySeen() && !ShotsBefore.Contains(Candidate)
				&& !Candidate->LandingWarning())
			{
				Shot = Candidate;
				break;
			}
		}
	}
	if (!Shot)
	{
		Marker->Dismiss();
		return;
	}
	Shot->KeepWarningUntilItLands(Marker);
	Marker->SetLifeSpan(Shot->FlightSeconds + ThinkIntervalSeconds);
}

void ACataclysmEnemyController::DismissWindUpMarker()
{
	if (ACataclysmTelegraphMarker* Marker = WindUpMarker.Get())
	{
		Marker->Dismiss();
	}
	WindUpMarker = nullptr;
}

bool ACataclysmEnemyController::IsWindUpDue(float Now, float LandsAt)
{
	// AT ITS OWN LENGTH, with a millisecond for a float deadline. See the header.
	return Now + WindUpLandingToleranceSeconds >= LandsAt;
}

bool ACataclysmEnemyController::LandWindUpIfDue()
{
	if (WindingUpAbility == INDEX_NONE)
	{
		return false;
	}

	ACataclysmCharacterBase* Driven = Body();
	const UWorld* World = GetWorld();
	if (!Driven || !World || !IsWindUpDue(World->GetTimeSeconds(), WindUpLandsAt))
	{
		return false;
	}

	// WHAT `Think` ASKS BEFORE IT LETS A WIND-UP CONTINUE: death, a hard stop and
	// flight, each of which abandons it. Left to the next pass, which abandons it
	// in that order and clears the marker, rather than repeated here.
	FVector FleeSource;
	if (UCataclysmSkillEffects::IsDead(Driven) || UCataclysmSkillEffects::CannotAct(Driven)
		|| UCataclysmFear::FleeSourceOf(Driven, FleeSource))
	{
		return false;
	}

	// THE SAME LANDING A THINKING PASS MAKES, so there is one way to land one.
	const int32 Before = AbilitiesUsed;
	ContinueWindUp(Driven);
	return AbilitiesUsed != Before;
}

bool ACataclysmEnemyController::ContinueWindUp(ACataclysmCharacterBase* Driven)
{
	if (WindingUpAbility == INDEX_NONE || !Driven)
	{
		return false;
	}

	// COMMITTED MEANS COMMITTED, INCLUDING WHEN THE TARGET IS GONE. This runs
	// before the target search rather than after it, and that is a behaviour
	// decision rather than an ordering detail: an enemy that has begun a stomp
	// finishes it even if what it was aiming at died or walked out of sight.
	// The attack was already aimed at a fixed point, so there is nothing left
	// for a target to contribute.
	//
	// It also closes a hole. Written the other way round, losing the target
	// mid-wind-up left WindingUpAbility set and never cleared, so the next
	// thing the creature noticed was hit by an attack it started long ago and
	// aimed somewhere else.
	StopMovement();

	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;

	// DUE AT ITS OWN LENGTH, and checked here on a thinking pass as well as
	// every frame by `LandWindUpIfDue`, which in play is what lands it: a pass
	// only finds one already landed. Issue #2808, which removed the count of
	// thinking passes issue #413 had landed it by; see `IsWindUpDue`.
	if (!IsWindUpDue(Now, WindUpLandsAt))
	{
		LastAction = ECataclysmBrainAction::WindingUp;
		return true;
	}

	// IT LANDS WHERE IT WAS MARKED, not where the target is now. That is the
	// whole of why walking out of a telegraph works.
	const int32 Landing = WindingUpAbility;
	WindingUpAbility = INDEX_NONE;

	// A LOBBED SHOT HAS NOT LANDED WHEN IT IS LET GO. Issue #3217: the owner's report of 2026-12-09, "the telegraph goes
	// away only to catch a lobbed projectile when you move back". Ruled by the coordinating session the same day: a
	// telegraph stays until the blow it warns of has landed. So a lob's circle is kept back here and handed to the shot
	// below, which takes it away when it comes down.
	const TArray<FCataclysmEnemyAbility> Abilities = Driven->EnemyAbilities();
	const bool bLobs = Abilities.IsValidIndex(Landing) && Abilities[Landing].bArcsOntoItsTarget;
	ACataclysmTelegraphMarker* LobWarning = bLobs ? WindUpMarker.Get() : nullptr;
	TArray<const ACataclysmProjectile*> ShotsBefore;
	if (LobWarning)
	{
		WindUpMarker = nullptr;
		ShotsBefore = ShotsOwnedBy(Driven);
	}

	// EVERY OTHER MARKER IS TAKEN AWAY BEFORE THE ATTACK RESOLVES, NOT AFTER. A
	// strike's job is finished the moment there is nothing left to walk out of,
	// and removing it first means the frame the blow lands on is the frame the
	// warning goes, rather than the two overlapping. A flat shot's lane goes too:
	// the shot in flight is its warning from here on.
	DismissWindUpMarker();

	if (AbilityLastUsedAt.IsValidIndex(Landing))
	{
		AbilityLastUsedAt[Landing] = Now - WindUpCooldownLateSeconds;
	}
	// ON WHAT IT SWUNG AT, where a basic attack began on what stood in its reach rather than its target.
	AActor* LandsOn = WindUpStruckInstead.IsValid() ? WindUpStruckInstead.Get() : CurrentTarget.Get();
	// AND ONE A RULE ORDERED GOES TO WHERE ITS ENEMY STANDS NOW, if that enemy is still there. See `StrikeAsARuleOrders`.
	ACataclysmEnemyCharacter* Ordered =
		bWindUpOrderedByARule && WindUpStruckInstead.IsValid() ? Cast<ACataclysmEnemyCharacter>(Driven) : nullptr;
	bWindUpOrderedByARule = false;
	WindUpStruckInstead.Reset();
	if (Ordered)
	{
		Ordered->UseOrdinaryAttackOn(Landing, LandsOn);
	}
	else
	{
		const FCataclysmEnemyVisuals::FScopedAttack Its(Driven, Landing, WindUpAimedAt);
		Driven->UseEnemyAbility(Landing, LandsOn, WindUpAimedAt);
	}
	if (LobWarning)
	{
		HandLobWarningToItsShot(Driven, LobWarning, ShotsBefore);
	}
	++AbilitiesUsed;

	// AND ANNOUNCED AS A SKILL USED, which nothing else does for a creature: no
	// creature ability goes through the skill template's `CommitAndBegin`.
	// Issue #41, slice 4. Here and in `UseAbilitiesOn`, the two places a
	// creature's ability begins.
	UCataclysmCombatEvents::NoteCreatureAbility(Driven, Landing);
	// RECORDED FOR ECHOES OF THE PAST: its last attack was this ability.
	if (ACataclysmEnemyCharacter* Recorded = Cast<ACataclysmEnemyCharacter>(Driven))
	{
		Recorded->LastAttackUsed = Landing;
	}
	UCataclysmMadness::NoteAttackConnects(Driven, Abilities.IsValidIndex(Landing) ? Abilities[Landing].DamagePercent : 0.0f);

	// AN ABILITY THAT LANDS COUNTS AS AN ATTACK FOR THE ATTACK INTERVAL.
	//
	// WHAT THIS FIXED, reported from a play session on 2026-08-08 as the slam
	// ending part way through. Without it, the ordinary swing was free to start
	// on the very next thinking pass -- a quarter of a second later -- and the
	// swing animation replaced the stomp's release clip after 0.25 of its 0.70
	// seconds. The attack visibly stopped a third of the way in.
	//
	// IT IS ALSO RIGHT ON ITS OWN TERMS, animation aside. A Brute that stomps
	// and then swings a quarter of a second later has attacked twice in the
	// time its designed interval allows one attack, so the interval was not
	// doing what it says.
	LastAttackTime = Now - WindUpIntervalLateSeconds;
	bHasAttacked = true;

	LastAction = ECataclysmBrainAction::Attacking;
	return true;
}

float ACataclysmEnemyController::LateByAThought(float DueAt, float Now) const
{
	const UWorld* World = GetWorld();
	const float Late = Now - DueAt;
	const float AThought = ThinkIntervalSeconds + (World ? World->GetDeltaSeconds() : 0.0f) + UE_KINDA_SMALL_NUMBER;
	return Late > 0.0f && Late <= AThought ? Late : 0.0f;
}

bool ACataclysmEnemyController::IsAbilityReady(int32 Index) const
{
	const ACataclysmCharacterBase* Driven = Body();
	if (!Driven)
	{
		return false;
	}

	const TArray<FCataclysmEnemyAbility> Abilities = Driven->EnemyAbilities();
	if (!Abilities.IsValidIndex(Index))
	{
		return false;
	}

	if (Abilities[Index].CooldownSeconds <= 0.0f)
	{
		return true;
	}

	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	const float LastUsed = AbilityLastUsedAt.IsValidIndex(Index)
		? AbilityLastUsedAt[Index] : NeverUsed;

	return Now - LastUsed >= Abilities[Index].CooldownSeconds;
}

const TCHAR* ACataclysmEnemyController::AbilityChoicePrefix = TEXT("ABILITY CHOICE: ");

FString ACataclysmEnemyController::AbilityChoiceLine(float DistanceCm, int32 Chosen) const
{
	const ACataclysmCharacterBase* Driven = Body();
	if (!Driven)
	{
		return FString(AbilityChoicePrefix) + TEXT("no body");
	}

	const TArray<FCataclysmEnemyAbility> Abilities = Driven->EnemyAbilities();
	const int32 Phase = Driven->CurrentPhase();
	const bool bSilenced = UCataclysmSilence::IsSilenced(Driven);
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;

	// THE SAME TESTS AS `ChooseAbility`, IN ITS ORDER, each ability of the present phase sorted by the first it fails.
	TArray<FString> Ready;
	TArray<FString> Cooling;
	TArray<FString> OutOfRange;
	TArray<FString> Silenced;
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		const FCataclysmEnemyAbility& Ability = Abilities[Index];
		if (Ability.Phase > Phase)
		{
			continue;
		}
		const FString Name = Ability.Name.ToString();
		if (bSilenced && !Ability.bIsBasicAttack)
		{
			Silenced.Add(Name);
		}
		else if (DistanceCm < Ability.MinRangeCm || DistanceCm > Ability.MaxRangeCm)
		{
			OutOfRange.Add(FString::Printf(TEXT("%s (%.1f to %.1f m)"), *Name, Ability.MinRangeCm / 100.0f,
										   Ability.MaxRangeCm / 100.0f));
		}
		else if (!IsAbilityReady(Index))
		{
			const float LastUsed = AbilityLastUsedAt.IsValidIndex(Index) ? AbilityLastUsedAt[Index] : NeverUsed;
			Cooling.Add(FString::Printf(TEXT("%s %.1f s"), *Name,
										FMath::Max(0.0f, Ability.CooldownSeconds - (Now - LastUsed))));
		}
		else
		{
			Ready.Add(Name);
		}
	}

	auto Listed = [](const TArray<FString>& Names) { return Names.Num() > 0 ? FString::Join(Names, TEXT(", ")) : FString(TEXT("none")); };
	const FString What = Abilities.IsValidIndex(Chosen) ? Abilities[Chosen].Name.ToString() : FString(TEXT("nothing"));
	FString Out = FString::Printf(TEXT("%s%s chose %s at %.1f m from %s; ready: %s; cooling down: %s; out of range: %s"),
								  AbilityChoicePrefix, *GetNameSafe(Driven), *What, DistanceCm / 100.0f,
								  *GetNameSafe(CurrentTarget.Get()), *Listed(Ready), *Listed(Cooling), *Listed(OutOfRange));
	if (Silenced.Num() > 0)
	{
		Out += FString::Printf(TEXT("; silenced: %s"), *Listed(Silenced));
	}
	return Out;
}

ECataclysmBrainAction ACataclysmEnemyController::SwingAtWhatIsInReach(ACataclysmCharacterBase* Driven, AActor* Target)
{
	const ACataclysmEnemyCharacter* Swinger = Cast<ACataclysmEnemyCharacter>(Driven);
	if (!Swinger || !Swinger->SwingsAtWhatIsInReach() || !Target || IsInReach(Driven, Target))
	{
		return ECataclysmBrainAction::Idle;
	}
	// ONE WHOSE TARGET IS FORCED ON IT ATTACKS THAT ALONE (the Avatar of Madness, 2026-12-22).
	AActor* Near = UCataclysmMadness::TargetForcedOn(Driven) ? nullptr : NearestOtherWithinBasicReach(Driven, Target);
	if (!Near)
	{
		return ECataclysmBrainAction::Idle;
	}
	bChoosingTheBasicAttackOnly = true;
	const ECataclysmBrainAction Swung =
		UseAbilitiesOn(Driven, Near, FVector::Dist2D(Driven->GetActorLocation(), Near->GetActorLocation()));
	bChoosingTheBasicAttackOnly = false;
	return Swung;
}

bool ACataclysmEnemyController::WalksOnForRoomBehind(ACataclysmCharacterBase* Driven, AActor* Target)
{
	const ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(Driven);
	if (!Creature || !Target || Creature->NeedsRoomBehindCm <= 0.0f || UCataclysmSkillEffects::IsPinned(Driven) || Creature->IsHeld())
	{
		return false;
	}
	FVector ToTarget = Target->GetActorLocation() - Driven->GetActorLocation();
	ToTarget.Z = 0.0;
	const float Missing = Creature->RoomMissingBehindCm(ToTarget);
	// A CENTIMETRE IS NOT WORTH A STEP.
	if (Missing <= 1.0f)
	{
		return false;
	}
	// HOW FAR IT CAN WALK: to the wall ahead or to its target, whichever is nearer.
	const float OwnRadius = Driven->GetSimpleCollisionRadius();
	const float Ahead = FMath::Min(Creature->RoomToward(ToTarget, Missing + OwnRadius) - OwnRadius,
								   static_cast<float>(ToTarget.Size2D()) - OwnRadius - Target->GetSimpleCollisionRadius());
	if (Ahead < Missing - 1.0f)
	{
		return false;
	}
	FaceTravelDirection(Driven);
	FAIMoveRequest Request = MakeChaseMoveRequest(Target, /*ReachCm=*/0.0f);
	if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
	{
		Request.SetUsePathfinding(false);
		MoveTo(Request);
	}
	return true;
}

ECataclysmBrainAction ACataclysmEnemyController::CircleRoundTo(ACataclysmCharacterBase* Driven, AActor* Target)
{
	ACataclysmEnemyCharacter* Circler = Cast<ACataclysmEnemyCharacter>(Driven);
	FVector Place;
	if (!Circler || !Target || !Circler->CirclePlaceFor(Target, Place))
	{
		return ECataclysmBrainAction::Idle;
	}
	LastCirclePlace = Place;
	// THE WAR FORMATION'S WALK TO A PLACE: facing the way it runs, and a straight line where there is no navigation mesh
	// or the place is off it, a pillar in the way included. The creature's own time limit ends a run that gets nowhere.
	FaceTravelDirection(Driven);
	FAIMoveRequest Request(Place);
	Request.SetAcceptanceRadius(CircleAcceptanceRadiusCm);
	Request.SetUsePathfinding(true);
	if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
	{
		Request.SetUsePathfinding(false);
		MoveTo(Request);
	}
	LastAction = ECataclysmBrainAction::Circling;
	return LastAction;
}

AActor* ACataclysmEnemyController::NearestOtherWithinBasicReach(const ACataclysmCharacterBase* Driven,
																 const AActor* Target)
{
	const UWorld* World = Driven ? Driven->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	float Reach = 0.0f;
	for (const FCataclysmEnemyAbility& Ability : Driven->EnemyAbilities())
	{
		if (Ability.bIsBasicAttack)
		{
			Reach = FMath::Max(Reach, Ability.MaxRangeCm);
		}
	}
	if (Reach <= 0.0f)
	{
		return nullptr;
	}
	AActor* Nearest = nullptr;
	double NearestCm = TNumericLimits<double>::Max();
	for (AActor* Other : UCataclysmTargeting::FindEnemiesInSphere(World, Driven, Driven->GetActorLocation(), Reach))
	{
		// AND A THRALL ITS OLD PACK STILL COUNTS ONE OF THEIRS IS NOT SWUNG AT BY THAT PACK (DEM-STF-U-5, 2026-12-19).
		if (!IsValid(Other) || Other == Target || UCataclysmSkillEffects::IsDead(Other)
			|| ACataclysmEnemyCharacter::OldPackPassesOver(Driven, Other) || UCataclysmMadness::PassesOver(Driven, Other))
		{
			continue;
		}
		const double Cm = FVector::Dist2D(Driven->GetActorLocation(), Other->GetActorLocation());
		if (Cm <= Reach && Cm < NearestCm)
		{
			Nearest = Other;
			NearestCm = Cm;
		}
	}
	return Nearest;
}

int32 ACataclysmEnemyController::ChooseAbility(float DistanceCm) const
{
	const ACataclysmCharacterBase* Driven = Body();
	if (!Driven)
	{
		return INDEX_NONE;
	}

	// FIRST IN RANGE AND OFF COOLDOWN WINS. The order of EnemyAbilities is the
	// priority order, which is the pawn's business rather than the brain's:
	// only the creature knows which of its attacks it would rather land.
	const TArray<FCataclysmEnemyAbility> Abilities = Driven->EnemyAbilities();
	const int32 Phase = Driven->CurrentPhase();
	const bool bSilenced = UCataclysmSilence::IsSilenced(Driven);
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Driven);
	const bool bMayNotMoveItself = Creature && Creature->IsKeptFromMovingItself();
	const auto CanChoose = [&](int32 Index)
	{
		const FCataclysmEnemyAbility& Ability = Abilities[Index];

		// A SILENCED CREATURE STARTS NOTHING BUT ITS BASIC ATTACK. The owner, 2026-10-17 (O1). HERE AND NOT AT THE TOP
		// OF `UseAbilitiesOn`, so the three creatures whose basic attack is an entry here can still choose it. Nothing
		// else is stopped: a wind-up already running is finished by `ContinueWindUp`, which does not ask this (O3); the
		// swing, the chase and every timed behaviour do not pass through here.
		if ((bSilenced || bChoosingTheBasicAttackOnly) && !Ability.bIsBasicAttack)
		{
			return false;
		}

		// A PHASE THE FIGHT HAS NOT REACHED YET. **At most, not equal to**:
		// phases ADD and never take away, so an ability from phase 2 is still
		// there in phase 3. The research this rests on is recorded with issue
		// #354 in docs/DECISIONS.md.
		//
		// EVERY CREATURE BUT THE BOSS IS IN PHASE 1 FOR EVER and every ability
		// defaults to phase 1, so this skips nothing for six of the seven and
		// needs no special case for them.
		if (Ability.Phase > Phase)
		{
			return false;
		}
		if (DistanceCm < Ability.MinRangeCm || DistanceCm > Ability.MaxRangeCm)
		{
			return false;
		}
		// NOR A CHARGE, A LEAP, A DASH OR A BLINK BY ONE THAT MAY NOT MOVE ITSELF (`KeepFromMovingItself`), so it does not
		// wind up a move it would then not make.
		if (bMayNotMoveItself && Ability.Shape == ECataclysmSkillShape::Movement)
		{
			return false;
		}
		if (!IsAbilityReady(Index))
		{
			return false;
		}
		return true;
	};

	// ONE ABILITY THE CREATURE NAMES IS TRIED FIRST, by the same tests as every other (`AbilityChosenFirst`; only the
	// Death boss names one, its Soul Siphon). None named, or the one named not choosable now, and the order decides.
	const int32 First = Driven->AbilityChosenFirst();
	if (Abilities.IsValidIndex(First) && CanChoose(First))
	{
		return First;
	}
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		if (CanChoose(Index))
		{
			return Index;
		}
	}

	return INDEX_NONE;
}

ECataclysmBrainAction ACataclysmEnemyController::UseAbilitiesOn(
	ACataclysmCharacterBase* Driven, AActor* Target, float DistanceCm)
{
	// A CREATURE THAT STARTS NOTHING HOSTILE CHOOSES NO ABILITY. Issue #1680.
	//
	// BEFORE `ChooseAbility` RATHER THAN AFTER, so no wind-up can begin: this
	// is the only place one ever starts, which is why `ContinueWindUp` needs
	// no guard of its own.
	//
	// `Idle` MEANS "NO ABILITY" HERE, not "do nothing" -- the comment further
	// down says so. The caller falls through to the swing, which refuses
	// separately and reports `NotAttacking`.
	if (Driven->TakesNoHostileAction())
	{
		return ECataclysmBrainAction::Idle;
	}

	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;

	const int32 Chosen = ChooseAbility(DistanceCm);

	// THE INTERVAL, ASKED BEFORE THE CHOICE IS ACTED ON (its reasons are below, where it holds an ability back), so a
	// boss's choice is said only when it is free to attack.
	// FOR WHAT IT WOULD ATTACK, AS THE ORDINARY SWING ASKS, and not for `CurrentTarget`: a minion held on its way back has
	// none, and beside its commander's Quarry it struck a plain blow in place of its ability. Issue #3024.
	const float AbilityInterval = Driven->SecondsBetweenAttacks()
		* UCataclysmCommand::AttackIntervalScaleFor(Driven, Target);
	const bool bWaitingOnTheInterval = bHasAttacked && AbilityInterval > 0.0f && Now - LastAttackTime < AbilityInterval;

	// A CATACLYSM ARENA BOSS SAYS WHAT IT CHOSE AND WHY THE REST WERE NOT, 2026-12-05: the owner's sixth Psyker fight
	// spent 33 s in the air with two attacks, and nothing in its log said why it never dived. Only once it is free to
	// attack, and no more than once each `ChoiceLineRepeatSeconds` for the same choice.
	const ACataclysmEnemyCharacter* AsCreature = Cast<ACataclysmEnemyCharacter>(Driven);
	if (!bWaitingOnTheInterval && AsCreature && AsCreature->bIsACataclysmArenaBoss
		&& (!bHasSaidAChoice || Chosen != LastChoiceLineChosen || Now - LastChoiceLineAt >= ChoiceLineRepeatSeconds))
	{
		UE_LOG(LogCataclysm, Log, TEXT("%s"), *AbilityChoiceLine(DistanceCm, Chosen));
		bHasSaidAChoice = true;
		LastChoiceLineAt = Now;
		LastChoiceLineChosen = Chosen;
	}

	if (Chosen == INDEX_NONE)
	{
		return ECataclysmBrainAction::Idle;
	}

	// THE ATTACK INTERVAL GATES ABILITIES TOO, NOT ONLY THE ORDINARY SWING.
	//
	// Until 2026-08-08 an ability was held back by its own cooldown and by
	// nothing else, so a creature could land one attack and begin another on
	// the very next thinking pass a quarter of a second later. The Brute did
	// exactly that: it stomped and then immediately began a rock throw, whose
	// wind-up animation replaced the stomp's release clip part way through.
	// Reported from a play session as the slam ending half way.
	//
	// WHAT THE INTERVAL MEANS, WHICH IS THE REAL ARGUMENT. It is how often this
	// creature attacks. A Brute that stomps and throws a rock inside one
	// interval has attacked twice in the time the design allows one attack, and
	// the interval was not describing the creature. Cooldowns say how often a
	// PARTICULAR ability may be used; the interval says how often ANY attack
	// may start. Both have to hold.
	//
	// RETURNING Idle MEANS "NO ABILITY", not "do nothing" -- see ChooseAbility.
	// The caller falls through to chasing or to the ordinary swing, and the
	// ordinary swing has always been gated by this same interval.
	// THE SAME SCALE THE ORDINARY SWING TAKES, so a hurried creature is not
	// hurried for its swing and held back for its abilities. Measured above, before the choice is said.
	const TArray<FCataclysmEnemyAbility> Abilities = Driven->EnemyAbilities();
	// WHAT IS NO ATTACK DOES NOT WAIT FOR IT, and does not begin it anew either (`bIsNoAttack`).
	if (bWaitingOnTheInterval && !(Abilities.IsValidIndex(Chosen) && Abilities[Chosen].bIsNoAttack))
	{
		return ECataclysmBrainAction::Idle;
	}

	if (AbilityLastUsedAt.Num() < Abilities.Num())
	{
		AbilityLastUsedAt.SetNum(Abilities.Num());
		for (int32 Index = 0; Index < AbilityLastUsedAt.Num(); ++Index)
		{
			if (AbilityLastUsedAt[Index] == 0.0f)
			{
				AbilityLastUsedAt[Index] = NeverUsed;
			}
		}
	}

	StopMovement();

	// TURN FIRST, THEN WIND UP. Issue #457, and the project owner chose this
	// shape over turning during the wind-up on 2026-08-08.
	//
	// WHAT IT COSTS THE CREATURE, WHICH IS THE POINT. The Brute turns at 180
	// degrees per second, so a player who gets directly behind it costs it up
	// to a full second of turning BEFORE a wind-up that is itself a second.
	// That is two seconds of free hits for outmanoeuvring it, and it is the
	// design's "can be outmaneuvered" being worth something rather than being a
	// number in a file.
	//
	// WHAT IT BUYS THE PLAYER. The ground marker is drawn below, after this,
	// so a marker is only ever drawn by a creature already pointed at what it
	// is about to hit. A telegraph that appears while the creature faces
	// elsewhere is a telegraph that has lied once, and once is enough for a
	// player to stop reading the next one.
	//
	// ONLY A DIRECTIONAL ABILITY WAITS. A Strike is a ring around the creature
	// and requiring facing for one would hand back exactly the answer its full
	// circle exists to remove. See AbilityNeedsFacing.
	if (AbilityNeedsFacing(Abilities[Chosen])
		&& DegreesOffTarget(Driven, Target) > FacingToleranceDegrees)
	{
		FaceTarget(Driven, Target);
		LastAction = ECataclysmBrainAction::Turning;
		return LastAction;
	}

	// STILL FACED EVEN WHEN IT DID NOT HAVE TO WAIT, so that a creature which
	// was already pointed the right way holds that facing through the wind-up
	// instead of drifting, and so that a Strike faces its target while it
	// stomps even though it does not wait to.
	FaceTarget(Driven, Target);

	if (Abilities[Chosen].WindUpSeconds > 0.0f)
	{
		WindingUpAbility = Chosen;
		WindUpLandsAt = Now + Abilities[Chosen].WindUpSeconds;
		// HOW LATE IT BEGINS, for the two clocks it stamps when it lands. See `LateByAThought`.
		WindUpIntervalLateSeconds =
			bHasAttacked && AbilityInterval > 0.0f ? LateByAThought(LastAttackTime + AbilityInterval, Now) : 0.0f;
		WindUpCooldownLateSeconds = Abilities[Chosen].CooldownSeconds > 0.0f
			? LateByAThought(AbilityLastUsedAt[Chosen] + Abilities[Chosen].CooldownSeconds, Now)
			: 0.0f;
		WindUpStruckInstead = bChoosingTheBasicAttackOnly ? Target : nullptr;
		bWindUpOrderedByARule = false;
		BeginTheWindUp(Driven, Target, Chosen, Abilities[Chosen]);

		LastAction = ECataclysmBrainAction::WindingUp;
		return LastAction;
	}

	// No wind-up, so it lands at once. Aimed through the same helper as the
	// telegraphed path for the reason issue #471 records: an ability that reads
	// the aim point must not get a different answer depending on whether it was
	// telegraphed.
	AbilityLastUsedAt[Chosen] = Now
		- (Abilities[Chosen].CooldownSeconds > 0.0f
			   ? LateByAThought(AbilityLastUsedAt[Chosen] + Abilities[Chosen].CooldownSeconds, Now)
			   : 0.0f);
	// SEEN AS IT ACTS, an ability with no wind-up: Death's Shadow Step, 2026-11-24.
	UCataclysmEnemyModifiers::RevealForShadowStep(Driven);
	// SAID AS IT BEGINS, as a wound-up one is above.
	UE_LOG(LogCataclysm, Log, TEXT("%s"),
		   *FCataclysmHitLog::AbilityStartLine(Driven, Abilities[Chosen].Name, Target, /*WindUpSeconds=*/0.0f));
	// IT BEGINS AND LANDS AT ONCE. See the wind-up above.
	UCataclysmCombatEvents::NoteCreatureBeginsAttack(Driven);
	{
		const FVector AimedAt = AimPointFor(Driven, Target, Abilities[Chosen]);
		const FCataclysmEnemyVisuals::FScopedAttack Its(Driven, Chosen, AimedAt);
		Driven->UseEnemyAbility(Chosen, Target, AimedAt);
	}
	++AbilitiesUsed;
	// Announced as a skill used. See `ContinueWindUp`. Issue #41, slice 4.
	UCataclysmCombatEvents::NoteCreatureAbility(Driven, Chosen);
	// RECORDED FOR ECHOES OF THE PAST, as after a wind-up above. NOT WHAT IS NO ATTACK: the echo of a Splinterer that had just
	// stepped away would step away and strike nobody.
	if (ACataclysmEnemyCharacter* Recorded = Abilities[Chosen].bIsNoAttack ? nullptr : Cast<ACataclysmEnemyCharacter>(Driven))
	{
		Recorded->LastAttackUsed = Chosen;
	}
	UCataclysmMadness::NoteAttackConnects(Driven, Abilities[Chosen].DamagePercent);

	LastAction = ECataclysmBrainAction::Attacking;
	return LastAction;
}

void ACataclysmEnemyController::BeginTheWindUp(ACataclysmCharacterBase* Driven, AActor* Target, int32 Chosen,
											   const FCataclysmEnemyAbility& Ability)
{
	// ON THE FLOOR, NOT AT THE TARGET'S MIDDLE. Issue #471. A character's
	// actor location is its capsule centre, which for the player is 96 cm
	// up, and this value is BOTH what the marker is drawn at and what the
	// shot is aimed at. Left unflattened, every marker flattened it for
	// itself and the shot did not, so the Brute's lobbed rock ended its
	// flight a metre above the circle it had drawn. `docs/DECISIONS.md`
	// records the rule it broke: a telegraphed attack that marks a place
	// must arrive at that place.
	WindUpAimedAt = AimPointFor(Driven, Target, Ability);

	// DRAWN BEFORE THE ANIMATION STARTS, AND AFTER WindUpAimedAt IS FIXED.
	// After, because a lane marker runs to the point the shot was aimed at
	// and would otherwise be drawn to last pass's aim. Before the character
	// hook, because that hook is where a subclass does its own thing and
	// this must not depend on what it does. Issue #396.
	ShowWindUpMarker(Driven, Ability);

	// SEEN AS ITS WIND-UP BEGINS, beside the marker: Death's Shadow Step, 2026-11-24.
	UCataclysmEnemyModifiers::RevealForShadowStep(Driven);
	// AND HEARD BY THE MINION THREAT TABLE, an attack begun at the player or at one of its minions (2026-12-09).
	UCataclysmMinionThreat::NoteAttackBegun(Driven, Target);
	// ONE WARNING FOR ONE ATTACK. A creature that marks its own attack does it here, and the marker announces itself;
	// the cast is announced only for an attack that marked nothing. 2026-12-21.
	const UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(Driven->GetWorld());
	const uint32 MarkedBefore = Events ? Events->GroundWarningsSent() : 0;
	Driven->BeginEnemyAbilityWindUp(Chosen, Target);
	if (ACataclysmEnemyCharacter* const Seen = Cast<ACataclysmEnemyCharacter>(Driven))
	{
		Seen->WindUpLook.Begin(*Seen, Ability.Name, Chosen);
	}
	if (Events && Ability.bDrawsNoMarker && Events->GroundWarningsSent() == MarkedBefore)
	{
		UCataclysmCombatEvents::NoteWarning(Driven, /*bOnTheGround=*/false);
	}
	// AND THE ATTACK ITSELF, whatever it marked: its voice begins now and not when it lands. 2026-12-22.
	UCataclysmCombatEvents::NoteCreatureBeginsAttack(Driven);
	// SAID AS IT BEGINS, 2026-12-05: the owner's Psyker fight could not say which attacks it began, or at whom.
	UE_LOG(LogCataclysm, Log, TEXT("%s"),
		   *FCataclysmHitLog::AbilityStartLine(Driven, Ability.Name, Target,
											   Ability.WindUpSeconds));
}

bool ACataclysmEnemyController::BeginOrderedAttack(int32 Index, AActor* Target)
{
	ACataclysmCharacterBase* Driven = Cast<ACataclysmCharacterBase>(GetPawn());
	const UWorld* World = GetWorld();
	const TArray<FCataclysmEnemyAbility> Abilities =
		Driven ? Driven->EnemyAbilities() : TArray<FCataclysmEnemyAbility>();
	if (!World || !Target || !Abilities.IsValidIndex(Index) || Abilities[Index].WindUpSeconds <= 0.0f)
	{
		return false;
	}

	// IN THE PLACE OF WHAT IT WAS ABOUT TO DO, and whatever its cooldown, its attack interval and the distance say. Neither
	// clock is late, so both are counted from the moment it lands.
	CancelWindUp();
	StopMovement();
	FaceTarget(Driven, Target);
	WindingUpAbility = Index;
	WindUpLandsAt = World->GetTimeSeconds() + Abilities[Index].WindUpSeconds;
	WindUpIntervalLateSeconds = 0.0f;
	WindUpCooldownLateSeconds = 0.0f;
	WindUpStruckInstead = Target;
	bWindUpOrderedByARule = true;
	BeginTheWindUp(Driven, Target, Index, Abilities[Index]);
	LastAction = ECataclysmBrainAction::WindingUp;
	return true;
}

float ACataclysmEnemyController::ReachAgainstCm(const ACataclysmCharacterBase* Attacker,
												const AActor* Target)
{
	if (!Attacker)
	{
		return 0.0f;
	}
	const float Designed = Attacker->AttackReachCm();

	// A MINION'S OR A GADGET'S REACH IS LEFT AS IT IS: a range set against enemies, and the measure its own
	// `HostilesWithinReach` chooses by. See the header.
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Attacker);
	if (!Creature)
	{
		// EXCEPT A LIVING BOMB'S, WHICH IS CONTACT AND IS MEASURED BODY TO BODY, as
		// `UCataclysmDetonation::DetonateOnContact` measures it. Its reach is cut to `ContactAllowanceCm`, and
		// this test is centre to centre, so until 2026-11-27 a minion whose body and its target's were together
		// wider than that walked into its target and stood there: never in reach, it never detonated or struck.
		// The owner's play test: Skeletal Mages and Husks under Living Bombs stood at an enemy's face, while
		// Wisps, small enough to get that close, went off.
		const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Attacker);
		if (Minion && UCataclysmDetonation::IsALivingBomb(Minion))
		{
			return Designed + UCataclysmTargeting::BodyRadiusOf(Minion) + UCataclysmTargeting::BodyRadiusToward(Target, Minion->GetActorLocation());
		}
		// AND TO THE EDGE OF A THING A RULE PLACED, which is as wide as it looks, as `HostilesWithinReach` does.
		return Designed + FCataclysmPlacedThingRoom::SolidRadiusToward(Target, Attacker->GetActorLocation());
	}

	// A RANGE IS LEFT AS IT IS TOO: the Gatekeeper's sweep, the Succubus's and the Sentinel's bolt, a Stalker's
	// weapon. Each is chosen by `ChooseAbility` against its own centre-to-centre `MaxRangeCm` or started from its
	// centre, so lengthening it would stand the creature where it may not attack. See
	// `ACataclysmEnemyCharacter::AttackReachIsAContactReach`.
	if (!Creature->AttackReachIsAContactReach())
	{
		return Designed;
	}

	float Reach = Designed;

	// ITS OWN BODY AS IT STANDS, AGAINST ITS BODY AS DESIGNED: a rarer creature is scaled bigger by `SetRarityStep`,
	// and its blow starts that much further out. Asked of `BodyGrowthCm`, the one measure of it, which a lobbed
	// attack's minimum range asks too (issue #2716). Never shortened.
	Reach += Creature->BodyGrowthCm();

	// A WEAPON OF WAR'S SIEGE, which the player's thralls fight, is long and not round.
	if (Cast<ACataclysmSiegeWeaponCharacter>(Target))
	{
		return Reach + UCataclysmTargeting::BodyRadiusToward(Target, Attacker->GetActorLocation());
	}

	// THE TARGET'S BODY AS IT STANDS, scaled with it, so a rarer creature's wider body counts. A character's root is
	// its capsule; anything without one has no width to read and adds nothing.
	const UCapsuleComponent* TargetCapsule =
		Target ? Cast<UCapsuleComponent>(Target->GetRootComponent()) : nullptr;
	if (!TargetCapsule)
	{
		return Reach;
	}

	// WIDER THAN THE PLAYER LENGTHENS IT BY THE DIFFERENCE; NARROWER LEAVES IT. See the header for why it is never
	// shortened.
	return Reach
		+ FMath::Max(0.0f, TargetCapsule->GetScaledCapsuleRadius() - ACataclysmPlayerCharacter::CapsuleRadiusCm());
}

bool ACataclysmEnemyController::IsInReach(const ACataclysmCharacterBase* Attacker, const AActor* Target)
{
	// ON THE FLOOR PLANE, for the reason `Think` records at its own distance: capsule centres sit at different
	// heights, and a designed reach is a floor-plane quantity.
	return Attacker && Target
		&& FVector::Dist2D(Attacker->GetActorLocation(), Target->GetActorLocation())
			<= ReachAgainstCm(Attacker, Target) + ContactToleranceCm;
}

FAIMoveRequest ACataclysmEnemyController::MakeChaseMoveRequest(
	AActor* Target, float ReachCm) const
{
	// A WEAPON OF WAR'S SIEGE STANDS WHERE IT IS AND HAS NO FLOOR UNDER ITS MIDDLE, where the engine would look for the end of a path
	// and refuse the walk: the follower would press against the bank of its pit. So the walk goes to the ground before its edge.
	if (const ACataclysmSiegeWeaponCharacter* const Weapon = Cast<ACataclysmSiegeWeaponCharacter>(Target); Weapon && Body())
	{
		FAIMoveRequest ToItsEdge(Weapon->GroundBefore(Body()->GetActorLocation()));
		ToItsEdge.SetAcceptanceRadius(BeforeAnEdgeWithinCm);
		ToItsEdge.SetUsePathfinding(true);
		ToItsEdge.SetProjectGoalLocation(false);
		ToItsEdge.SetReachTestIncludesAgentRadius(false);
		ToItsEdge.SetReachTestIncludesGoalRadius(false);
		return ToItsEdge;
	}

	// MOVETOACTOR RATHER THAN MOVETOLOCATION, because the target moves. A
	// location is where the target was when the order was given; an actor is
	// re-followed as it walks.
	FAIMoveRequest Request(Target);
	Request.SetAcceptanceRadius(ReachCm * ApproachFractionOfReach);
	Request.SetUsePathfinding(true);

	// BOTH OFF, AND THIS IS THE WHOLE POINT OF THE FUNCTION. They default to
	// true, which quietly adds both capsule radii to the acceptance radius and
	// stops the Brute 162 cm from a target it can only hit at 90. See the
	// header for the measurement.
	Request.SetReachTestIncludesAgentRadius(false);
	Request.SetReachTestIncludesGoalRadius(false);

	return Request;
}

bool ACataclysmEnemyController::ChooseRoamTarget(FVector& OutTarget) const
{
	const ACataclysmCharacterBase* Driven = Body();
	if (!Driven || !bHasRoamAnchor)
	{
		return false;
	}

	const float RoamRadius = Driven->RoamRadiusCm();
	if (RoamRadius <= 0.0f)
	{
		return false;
	}

	// THE NAVIGATION SYSTEM'S ANSWER WHEN THERE IS ONE. It returns a point on
	// the navigation mesh that a path exists to, so it respects walls and it
	// never picks somewhere the character would walk into a corner trying to
	// reach. FNavigationSystem::GetCurrent is the accessor the rest of this
	// project uses; see UCataclysmLevelAuthoring.
	// NOT A const UWorld*, and the compiler is right to insist. FNavigationSystem
	// ::GetCurrent returns a const navigation system for a const world, and
	// GetRandomReachablePointInRadius is not a const member -- it can build
	// missing data as a side effect of being asked.
	if (UWorld* World = GetWorld())
	{
		if (UNavigationSystemV1* Navigation =
				FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
		{
			FNavLocation Reachable;
			if (Navigation->GetRandomReachablePointInRadius(
					RoamAnchor, RoamRadius, Reachable))
			{
				OutTarget = Reachable.Location;
				return true;
			}
		}
	}

	// A CIRCLE AROUND THE ANCHOR WHEN THERE IS NOT, and this branch is not only
	// for broken levels: every automation test world is built by
	// UWorld::CreateWorld, which has no navigation system at all, so without
	// this there would be no way to check any of the roaming behaviour headless.
	//
	// SAFE IN A WAY THE CHASE'S EQUIVALENT IS NOT. The chase falls back to
	// walking straight at a target that could be anywhere. This point is always
	// within RoamRadiusCm of the anchor, so the character cannot end up further
	// from where it started than the radius its own class asked for. That is
	// what makes the fallback acceptable rather than merely convenient.
	//
	// SQUARE ROOT ON THE RADIUS, which is not decoration. Drawing the distance
	// uniformly puts half the points inside the half-radius circle, which is a
	// quarter of the area, so the character would spend most of its time near
	// the anchor and the roam would read as fidgeting. The square root spreads
	// them evenly over the disc.
	const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
	const float Distance = RoamRadius * FMath::Sqrt(FMath::FRand());

	OutTarget = RoamAnchor
		+ FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0f);
	return true;
}

static TAutoConsoleVariable<float> CVarMinionLeashBreakMetres(
	TEXT("Cataclysm.MinionLeash.BreakMetres"), 20.0f,
	TEXT("How far from its commander a walking minion may be before it breaks off and walks back. The owner's starting "
		 "figure, issue #2998."),
	ECVF_Default);
static TAutoConsoleVariable<float> CVarMinionLeashResumeMetres(
	TEXT("Cataclysm.MinionLeash.ResumeMetres"), 10.0f,
	TEXT("How near a returning minion must come before it fights again. The owner's starting figure, issue #2998."),
	ECVF_Default);
static TAutoConsoleVariable<float> CVarMinionLeashReturnSpeedShare(
	TEXT("Cataclysm.MinionLeash.ReturnSpeedShare"), 1.5f,
	TEXT("How fast a returning minion walks, as a share of the greater of its commander's walking speed and its "
		 "commander's travel speed over Cataclysm.MinionLeash.TravelWindowSeconds. The coordinating session's figure for "
		 "the owner's \"a little faster\", issue #3039."),
	ECVF_Default);
static TAutoConsoleVariable<float> CVarMinionLeashTravelWindowSeconds(
	TEXT("Cataclysm.MinionLeash.TravelWindowSeconds"), 3.0f,
	TEXT("The seconds over which a commander's travel speed, blinks and dashes included, is measured for the minion "
		 "leash. The coordinating session's figure, issue #3039."),
	ECVF_Default);
static TAutoConsoleVariable<float> CVarMinionLeashTravelThresholdShare(
	TEXT("Cataclysm.MinionLeash.TravelThresholdShare"), 1.1f,
	TEXT("A commander is travelling while its travel speed over Cataclysm.MinionLeash.TravelWindowSeconds is above this "
		 "share of its walking speed: its followers then walk at the leash's return share of that travel speed and fight "
		 "only what is within Cataclysm.MinionLeash.ResumeMetres of it. The coordinating session's figure, issue #3039."),
	ECVF_Default);

float ACataclysmEnemyController::LeashReturnSpeedShare()
{
	return FMath::Max(0.0f, CVarMinionLeashReturnSpeedShare.GetValueOnAnyThread());
}

float ACataclysmEnemyController::LeashTravelWindowSeconds()
{
	// ABOVE NOUGHT, so the speed is always a measurement, and NO LONGER THAN THE STEPS ARE KEPT.
	return FMath::Clamp(CVarMinionLeashTravelWindowSeconds.GetValueOnAnyThread(), 0.25f,
						UCataclysmAbilitySystemComponent::LongestTravelWindowSeconds);
}

float ACataclysmEnemyController::CommanderTravelSpeedCmPerSecond(const AActor* Commander)
{
	const UCataclysmAbilitySystemComponent* Abilities =
		Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Commander));
	return Abilities ? Abilities->TravelSpeedCmPerSecond(LeashTravelWindowSeconds()) : 0.0f;
}

float ACataclysmEnemyController::LeashTravelThresholdShare()
{
	return FMath::Max(0.0f, CVarMinionLeashTravelThresholdShare.GetValueOnAnyThread());
}

bool ACataclysmEnemyController::IsCommanderTravelling(const AActor* Commander)
{
	// A COMMANDER THAT IS NOT A WALKING CHARACTER HAS NO WALK TO COMPARE AGAINST, so it is never travelling.
	// AGAINST THE WALK A FOLLOWER KEEPS PACE WITH: THE SPEED BEFORE THE SKILL-USE SLOW, the coordinating session's
	// ruling of 2026-12-06, so it does not slow down each time the player swings
	// (`ACataclysmCharacterBase::WalkSpeedToKeepPaceWithCm`). A player swinging as it walks is not travelling.
	const float Walk = ACataclysmCharacterBase::WalkSpeedToKeepPaceWithCmOf(Commander);
	if (Walk <= 0.0f)
	{
		return false;
	}
	return CommanderTravelSpeedCmPerSecond(Commander) > LeashTravelThresholdShare() * Walk;
}

static TAutoConsoleVariable<float> CVarMinionLeadAheadMetres(
	TEXT("Cataclysm.MinionLead.AheadMetres"), 6.0f,
	TEXT("How far ahead of its moving player, toward the cursor, a minion is led. The coordinating session's figure, "
		 "2026-12-02, for the owner's \"They never move ahead of you to clear the way\"."),
	ECVF_Default);
static TAutoConsoleVariable<float> CVarMinionLeadMovingShare(
	TEXT("Cataclysm.MinionLead.MovingShare"), 0.5f,
	TEXT("A player leads its minions while its horizontal velocity is above this share of its walking speed, or while it "
		 "is travelling (Cataclysm.MinionLeash.TravelThresholdShare). The coordinating session's figure, 2026-12-02."),
	ECVF_Default);

float ACataclysmEnemyController::LeadAheadCm()
{
	return FMath::Max(0.0f, CVarMinionLeadAheadMetres.GetValueOnAnyThread()) * 100.0f;
}

float ACataclysmEnemyController::LeadMovingShare()
{
	return FMath::Max(0.0f, CVarMinionLeadMovingShare.GetValueOnAnyThread());
}

bool ACataclysmEnemyController::IsCommanderMovingForTheLead(const AActor* Commander)
{
	// A COMMANDER THAT IS NOT A WALKING CHARACTER HAS NO WALK TO COMPARE AGAINST, as `IsCommanderTravelling` says.
	const ACharacter* Walker = Cast<const ACharacter>(Commander);
	const UCharacterMovementComponent* Movement = Walker ? Walker->GetCharacterMovement() : nullptr;
	if (!Movement || Movement->MaxWalkSpeed <= 0.0f)
	{
		return false;
	}
	// THE VELOCITY NOW, which a walk gives at once and a stop takes away at once; OR TRAVELLING, which a blink gives at a
	// velocity of nought. The coordinating session's ruling of 2026-12-02: the owner's #3039 complaint was minions left
	// behind a player chaining movement skills.
	return Movement->Velocity.Size2D() > LeadMovingShare() * Movement->MaxWalkSpeed || IsCommanderTravelling(Commander);
}

bool ACataclysmEnemyController::IsCarriedByTheWalk(const AActor* Commander, const FVector& Goal, const FVector& From)
{
	const ACharacter* Walker = Cast<const ACharacter>(Commander);
	const UCharacterMovementComponent* Movement = Walker ? Walker->GetCharacterMovement() : nullptr;
	if (!Movement || Movement->MaxWalkSpeed <= 0.0f)
	{
		return false;
	}
	const FVector Walk(Movement->Velocity.X, Movement->Velocity.Y, 0.0f);
	// HALF, the cosine of 60 degrees: a turn of up to 120 degrees by the player does not stop who walks behind it.
	return Walk.Size() > LeadMovingShare() * Movement->MaxWalkSpeed
		&& FVector::DotProduct(Walk.GetSafeNormal(), (Goal - From).GetSafeNormal2D()) > -0.5;
}

/**
 * Whether each commander's lead was on when it was last asked, so a line is logged only when it changes. A NAME NO OTHER
 * FILE USES, because a unity build joins this file to others and a file-local name can meet its double there.
 */
static TMap<FObjectKey, bool>& MinionLeadCommandersLeading()
{
	static TMap<FObjectKey, bool> Leading;
	return Leading;
}

bool ACataclysmEnemyController::LeadPointOf(const AActor* Commander, FVector& OutPoint)
{
	bool bLeads = false;
	FVector Point = FVector::ZeroVector;

	// ONLY A PLAYER'S PAWN LEADS, AND ONLY WHILE IT MOVES. The coordinating session's ruling of 2026-12-02: a monster's
	// minions, and a taken Gatekeeper's Imps, follow as before.
	const APawn* Pawn = Cast<const APawn>(Commander);
	const ACataclysmPlayerController* Player =
		Pawn ? Cast<const ACataclysmPlayerController>(Pawn->GetController()) : nullptr;
	const ACharacter* Walker = Cast<const ACharacter>(Commander);
	const UCharacterMovementComponent* Movement = Walker ? Walker->GetCharacterMovement() : nullptr;
	if (Player && Movement && IsCommanderMovingForTheLead(Commander))
	{
		const FVector From = Commander->GetActorLocation();
		const float Ahead = LeadAheadCm();

		// TOWARD THE CURSOR, `LeadAheadCm` out or to the cursor when it is nearer; along the walk when the cursor points
		// at nothing or within `LeadCursorNoiseCm` of the player; nowhere with neither.
		FVector Direction = FVector::ZeroVector;
		float Distance = Ahead;
		FVector Cursor;
		if (Player->AimPointUnderCursor(Cursor))
		{
			const FVector ToCursor(Cursor.X - From.X, Cursor.Y - From.Y, 0.0f);
			const float CursorCm = static_cast<float>(ToCursor.Size());
			if (CursorCm > LeadCursorNoiseCm)
			{
				Direction = ToCursor / CursorCm;
				Distance = FMath::Min(CursorCm, Ahead);
			}
		}
		if (Direction.IsZero())
		{
			const FVector Walk(Movement->Velocity.X, Movement->Velocity.Y, 0.0f);
			Direction = Walk.GetSafeNormal();
		}

		if (!Direction.IsZero())
		{
			Point = From + Direction * Distance;
			bLeads = true;

			// REACHABLE: cut short where a navigation ray from the player meets the mesh's edge, then put on the mesh.
			// A world with no navigation mesh, every test's, takes the point as it is.
			UWorld* World = Commander->GetWorld();
			UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
			if (Navigation && Navigation->GetDefaultNavDataInstance(FNavigationSystem::DontCreate))
			{
				FVector Hit;
				if (UNavigationSystemV1::NavigationRaycast(World, From, Point, Hit))
				{
					Point = Hit;
				}
				FNavLocation OnMesh;
				if (Navigation->ProjectPointToNavigation(Point, OnMesh, FVector(100.0f, 100.0f, 250.0f)))
				{
					Point = FVector(OnMesh.Location.X, OnMesh.Location.Y, From.Z);
				}
				else
				{
					bLeads = false;
				}
			}
		}
	}

	// ONE LINE WHEN A COMMANDER'S LEAD STARTS AND ONE WHEN IT STOPS, as the coordinating session asked.
	if (Commander)
	{
		bool& bWasLeading = MinionLeadCommandersLeading().FindOrAdd(FObjectKey(Commander), false);
		if (bWasLeading != bLeads)
		{
			bWasLeading = bLeads;
			if (bLeads)
			{
				UE_LOG(LogCataclysm, Log, TEXT("Minion lead: %s moves, and its minions are led to X=%.0f Y=%.0f, %.1f m ahead."),
					   *Commander->GetName(), Point.X, Point.Y,
					   FVector::Dist2D(Point, Commander->GetActorLocation()) / 100.0f);
			}
			else
			{
				UE_LOG(LogCataclysm, Log, TEXT("Minion lead: %s has stopped leading, and its minions follow it."),
					   *Commander->GetName());
			}
		}
	}

	if (bLeads)
	{
		OutPoint = Point;
	}
	return bLeads;
}

bool ACataclysmEnemyController::LeadPointFor(const ACataclysmCharacterBase* Follower, FVector& OutPoint)
{
	// A GADGET STAYS WHERE IT IS PUT and is led nowhere.
	if (!Follower || Follower->StaysWhereItIsPut())
	{
		return false;
	}
	const AActor* Commander = UCataclysmCommand::CommanderOf(Follower);
	return IsValid(Commander) && LeadPointOf(Commander, OutPoint);
}

FVector ACataclysmEnemyController::PlaceRoundTheLead(const ACataclysmCharacterBase& Follower, const AActor& Commander,
													 const FVector& LeadPoint)
{
	const FVector Along = (LeadPoint - Commander.GetActorLocation()).GetSafeNormal2D();
	// FROM ITS OWN NUMBER, so it is the same place for its whole life and another's for the next minion.
	FRandomStream Own(static_cast<int32>(HashCombine(GetTypeHash(Follower.GetUniqueID()), 20270101u)));
	const float Aside = Own.FRandRange(-PlaceAsideCm, PlaceAsideCm);
	const float Ahead = Own.FRandRange(-PlaceAlongCm, PlaceAlongCm);
	const FVector Place = LeadPoint + FVector(-Along.Y, Along.X, 0.0f) * Aside + Along * Ahead;

	// WHERE IT CAN WALK STRAIGHT FROM THE POINT, or the point itself. A world with no navigation mesh takes the place.
	UWorld* World = Follower.GetWorld();
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	FVector Hit;
	const bool bHasAMesh = Navigation && Navigation->GetDefaultNavDataInstance(FNavigationSystem::DontCreate);
	return bHasAMesh && UNavigationSystemV1::NavigationRaycast(World, LeadPoint, Place, Hit) ? LeadPoint : Place;
}

float ACataclysmEnemyController::LeashBreakCm()
{
	return FMath::Max(0.0f, CVarMinionLeashBreakMetres.GetValueOnAnyThread()) * 100.0f;
}

float ACataclysmEnemyController::LeashResumeCm()
{
	// NEVER PAST THE BREAK-OFF DISTANCE, or a returning minion would never be near enough to fight again.
	return FMath::Clamp(CVarMinionLeashResumeMetres.GetValueOnAnyThread() * 100.0f, 0.0f, LeashBreakCm());
}

bool ACataclysmEnemyController::LeashToCommander(ACataclysmCharacterBase* Driven)
{
	// ONLY A MINION THAT WALKS AND HAS A COMMANDER. A gadget, a trap or a turret stays where it is put and keeps its own
	// following rule; an ordinary monster has no commander.
	AActor* Commander = Driven && !Driven->StaysWhereItIsPut() ? UCataclysmCommand::CommanderOf(Driven) : nullptr;
	if (!IsValid(Commander) || LeashBreakCm() <= 0.0f)
	{
		bReturningToCommander = false;
		return false;
	}

	const float Distance = FVector::Dist2D(Driven->GetActorLocation(), Commander->GetActorLocation());
	bool bJustBrokeOff = false;
	if (!bReturningToCommander)
	{
		if (Distance <= LeashBreakCm())
		{
			return false;
		}
		// BREAKS OFF: drops its target, and whatever it was winding up or charging, as fear does.
		bReturningToCommander = true;
		bJustBrokeOff = true;
		CurrentTarget = nullptr;
		bHasRoamTarget = false;
		WindingUpAbility = INDEX_NONE;
		if (ACataclysmEnemyCharacter* Charger = Cast<ACataclysmEnemyCharacter>(Driven))
		{
			Charger->CancelCharge();
		}
		DismissWindUpMarker();
		NoteLeashProgressFrom(Driven->GetActorLocation());
		// THE SPEED IT IS GIVEN, read after the flag is set so it is the returning speed, and what it was measured from.
		// The given speed is recomputed every frame while it walks back (`RefreshWalkSpeed`); this is its first.
		// THE WALK THE RETURNING SPEED WAS MEASURED FROM (`UCataclysmCommand::CommandedWalkSpeedCmPerSecond`), the speed
		// before the skill-use slow since 2026-12-06.
		const float CommanderWalk = ACataclysmCharacterBase::WalkSpeedToKeepPaceWithCmOf(Commander);
		UE_LOG(LogCataclysm, Log,
			   TEXT("Minion leash: %s is %.1f m from %s, past %.0f m, and walks back at %.1f m/s; %s travelled %.1f m/s "
					"over the last %.1f s and walks at %.1f m/s."),
			   *Driven->GetName(), Distance / 100.0f, *Commander->GetName(), LeashBreakCm() / 100.0f,
			   UCataclysmCommand::CommandedWalkSpeedCmPerSecond(Driven) / 100.0f, *Commander->GetName(),
			   CommanderTravelSpeedCmPerSecond(Commander) / 100.0f, LeashTravelWindowSeconds(), CommanderWalk / 100.0f);
	}
	else if (Distance <= LeashResumeCm())
	{
		bReturningToCommander = false;
		UE_LOG(LogCataclysm, Log, TEXT("Minion leash: %s is back within %.0f m of %s (%.1f m) and fights again."),
			   *Driven->GetName(), LeashResumeCm() / 100.0f, *Commander->GetName(), Distance / 100.0f);
		return false;
	}

	// AN ATTACK IT BEGAN WHILE HELD IS FINISHED FIRST, as every wind-up is: it was begun below, on what stood beside it.
	// A wind-up it had when it broke off was dropped above. Issue #3024.
	if (ContinueWindUp(Driven))
	{
		return true;
	}

	// TO THE COMMANDER AND NOT TO ITS LEAD POINT: the leash is unchanged by the lead (2026-12-02).
	FollowCommander(Driven, /*bMayLead=*/false);
	LastAction = ECataclysmBrainAction::Returning;
	// AFTER THE WALK IS ASKED, so the lines carry what this think's `MoveTo` answered. Issue #3024.
	WatchTheLeash(Driven, Commander, Distance, bJustBrokeOff);
	AttackWhileHeldOnTheWayBack(Driven);
	return true;
}

void ACataclysmEnemyController::NoteLeashProgressFrom(const FVector& Where)
{
	const UWorld* World = GetWorld();
	LeashHeldFrom = Where;
	LeashHeldSince = World ? World->GetTimeSeconds() : 0.0f;
	bLeashHeldSaid = false;
}

void ACataclysmEnemyController::AttackWhileHeldOnTheWayBack(ACataclysmCharacterBase* Driven)
{
	const UWorld* World = GetWorld();
	if (!World || !Driven || Driven->TakesNoHostileAction())
	{
		return;
	}

	// IT IS STILL GETTING THERE: a metre from where it last was starts the second again.
	const FVector Here = Driven->GetActorLocation();
	if (FVector::Dist2D(Here, LeashHeldFrom) >= LeashHeldCm)
	{
		NoteLeashProgressFrom(Here);
		return;
	}
	const float HeldFor = World->GetTimeSeconds() - LeashHeldSince;
	if (HeldFor < LeashHeldSeconds)
	{
		return;
	}

	AActor* Near = NearestEnemyInReach(Driven);
	if (!Near)
	{
		return;
	}
	if (!bLeashHeldSaid)
	{
		bLeashHeldSaid = true;
		UE_LOG(LogCataclysm, Log,
			   TEXT("Minion leash: %s has not moved a metre in %.1f s on its way back, and attacks %s until it can."),
			   *Driven->GetName(), HeldFor, *Near->GetName());
	}

	// ITS BASIC ATTACK ONLY, and `CurrentTarget` stays empty: it is still walking back and has chosen nobody. A thrall
	// whose basic attack is one of its abilities begins that; a charge or any other ability would carry on after a way
	// opened. Then the ordinary attack, which does not stop the walk asked for above, so it leaves as soon as it can.
	bChoosingTheBasicAttackOnly = true;
	const ECataclysmBrainAction Used =
		UseAbilitiesOn(Driven, Near, FVector::Dist2D(Here, Near->GetActorLocation()));
	bChoosingTheBasicAttackOnly = false;
	if (Used != ECataclysmBrainAction::Idle)
	{
		return;
	}
	FaceTarget(Driven, Near);
	OrderTheOrdinaryAttack(Driven, Near);
}

AActor* ACataclysmEnemyController::NearestEnemyInReach(const ACataclysmCharacterBase* Driven)
{
	const UWorld* World = Driven ? Driven->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	// THE SPHERE FINDS ANY ENEMY BODY THAT REACHES INTO IT, nearest first, and never the dead or Demonic Guide's guide.
	// `IsInReach`, the swing's own test, then decides. No target is named for the sphere's size, so it is the attacker's
	// own reach, without the width a target adds; that width is what the sphere finds a body by.
	for (AActor* Other : UCataclysmTargeting::FindEnemiesInSphere(
			 World, Driven, Driven->GetActorLocation(), ReachAgainstCm(Driven, nullptr) + ContactToleranceCm))
	{
		if (IsInReach(Driven, Other) && Driven->HasAClearShotAt(Other)
			&& !ACataclysmEnemyCharacter::OldPackPassesOver(Driven, Other))
		{
			return Other;
		}
	}
	return nullptr;
}

void ACataclysmEnemyController::WatchTheLeash(const ACataclysmCharacterBase* Driven, const AActor* Commander,
											  const float DistanceCm, const bool bJustBrokeOff)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	if (bJustBrokeOff)
	{
		LeashNextReportAt = Now + LeashReportSeconds;
		LeashProgressSince = Now;
		LeashProgressFromCm = DistanceCm;
		bLeashNotClosingSaid = false;
		return;
	}

	// NOT CLOSING: under a metre gained in five seconds. Said once per walk back; a minion that closes the metre starts a
	// new window, so it is said again if it stalls again.
	if (LeashProgressFromCm - DistanceCm >= LeashNotClosingCm)
	{
		LeashProgressSince = Now;
		LeashProgressFromCm = DistanceCm;
		bLeashNotClosingSaid = false;
	}
	else if (!bLeashNotClosingSaid && Now - LeashProgressSince >= LeashNotClosingSeconds)
	{
		bLeashNotClosingSaid = true;
		ReportTheLeash(Driven, Commander, DistanceCm,
					   *FString::Printf(TEXT("Minion leash, not closing: gained %.1f m in %.1f s;"),
										(LeashProgressFromCm - DistanceCm) / 100.0f, Now - LeashProgressSince));
	}

	if (Now >= LeashNextReportAt)
	{
		LeashNextReportAt = Now + LeashReportSeconds;
		ReportTheLeash(Driven, Commander, DistanceCm, TEXT("Minion leash, still returning:"));
	}
}

void ACataclysmEnemyController::ReportTheLeash(const ACataclysmCharacterBase* Driven, const AActor* Commander,
											   const float DistanceCm, const TCHAR* Lead) const
{
	// NOT CONST: `UCrowdManager::GetCurrent` takes a world it may change. The build of window followers-w1 failed on it.
	UWorld* World = GetWorld();
	if (!Driven || !Commander || !World)
	{
		return;
	}
	const FVector At = Driven->GetActorLocation();

	const UCharacterMovementComponent* Movement = Driven->GetCharacterMovement();
	const float SpeedCm = Movement ? static_cast<float>(Movement->Velocity.Size2D()) : 0.0f;
	const float MostCm = Movement ? Movement->MaxWalkSpeed : 0.0f;
	const FString Mode = Movement ? Movement->GetMovementName() : FString(TEXT("none"));

	const TCHAR* Asked = TEXT("none asked");
	if (bAnyMoveAsked)
	{
		Asked = LastMoveResult == EPathFollowingRequestResult::RequestSuccessful ? TEXT("RequestSuccessful")
			  : LastMoveResult == EPathFollowingRequestResult::AlreadyAtGoal	 ? TEXT("AlreadyAtGoal")
																				 : TEXT("Failed");
	}

	const UPathFollowingComponent* Follower = GetPathFollowingComponent();
	const TCHAR* Status = TEXT("none");
	int32 PathPoints = 0;
	bool bPartial = false;
	if (Follower)
	{
		switch (Follower->GetStatus())
		{
			case EPathFollowingStatus::Idle:
				Status = TEXT("Idle");
				break;
			case EPathFollowingStatus::Waiting:
				Status = TEXT("Waiting");
				break;
			case EPathFollowingStatus::Paused:
				Status = TEXT("Paused");
				break;
			case EPathFollowingStatus::Moving:
				Status = TEXT("Moving");
				break;
		}
		if (const FNavPathSharedPtr Walked = Follower->GetPath())
		{
			PathPoints = Walked->GetPathPoints().Num();
			bPartial = Walked->IsPartial();
		}
	}

	const UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(Follower);
	const UCrowdManager* Manager = UCrowdManager::GetCurrent(World);
	const bool bHeld = Crowd && Manager && Manager->IsAgentValid(Crowd);
	const TCHAR* Simulation = TEXT("none");
	if (Crowd)
	{
		switch (Crowd->GetCrowdSimulationState())
		{
			case ECrowdSimulationState::Enabled:
				Simulation = TEXT("Enabled");
				break;
			case ECrowdSimulationState::ObstacleOnly:
				Simulation = TEXT("ObstacleOnly");
				break;
			case ECrowdSimulationState::Disabled:
				Simulation = TEXT("Disabled");
				break;
		}
	}

	FString OnTheMesh = TEXT("no");
	if (const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
	{
		FNavLocation Landed;
		if (Navigation->ProjectPointToNavigation(At, Landed,
												 FVector(ACataclysmDungeonGameMode::DemonicGuideGoalSearchCm,
														 ACataclysmDungeonGameMode::DemonicGuideGoalSearchCm, 250.0f)))
		{
			OnTheMesh = FString::Printf(TEXT("yes, %.0f cm across"), FVector::Dist2D(At, Landed.Location));
		}
	}

	const FString SinceAccepted = LastMoveAcceptedAt < 0.0f
		? FString(TEXT("never"))
		: FString::Printf(TEXT("%.1f s"), World->GetTimeSeconds() - LastMoveAcceptedAt);

	UE_LOG(LogCataclysm, Log,
		   TEXT("%s %s at %.0f %.0f %.0f, %.1f m from %s; speed %.0f of %.0f cm/s, %s; last move %s, %s since one was "
				"accepted; path following %s, %d point(s)%s; crowd agent %s, %s; on the navmesh %s; cannot act %s; "
				"target %s."),
		   Lead, *Driven->GetName(), At.X, At.Y, At.Z, DistanceCm / 100.0f, *Commander->GetName(), SpeedCm, MostCm,
		   *Mode, Asked, *SinceAccepted, Status, PathPoints, bPartial ? TEXT(", partial") : TEXT(""),
		   bHeld ? TEXT("held") : TEXT("not held"), Simulation, *OnTheMesh,
		   UCataclysmSkillEffects::CannotAct(Driven) ? TEXT("yes") : TEXT("no"),
		   IsValid(CurrentTarget) ? *CurrentTarget->GetName() : TEXT("none"));
}

ECataclysmBrainAction ACataclysmEnemyController::FollowCommander(
	ACataclysmCharacterBase* Driven, bool bMayLead)
{
	// A DEPLOYED GADGET IS REFUSED BEFORE ANYTHING ELSE IS ASKED. See the
	// header for why this tests the flag rather than the walk speed.
	if (!Driven || Driven->StaysWhereItIsPut())
	{
		return ECataclysmBrainAction::Idle;
	}

	// NULL FOR EVERY ORDINARY MONSTER, which is what leaves roaming and
	// standing still exactly as they were.
	AActor* Commander = UCataclysmCommand::CommanderOf(Driven);
	if (!IsValid(Commander))
	{
		return ECataclysmBrainAction::Idle;
	}

	// WHILE ITS PLAYER MOVES, TO THE POINT AHEAD (`LeadPointFor`), and to the commander otherwise. 2026-12-02, the owner:
	// "They never move ahead of you to clear the way". The goal is kept for tests, which tick no walk.
	FVector LeadPoint = FVector::ZeroVector;
	const bool bLeads = bMayLead && LeadPointFor(Driven, LeadPoint);
	const FVector Goal = bLeads ? LeadPoint : Commander->GetActorLocation();
	LastFollowGoal = Goal;
	bLastFollowLed = bLeads;

	// HORIZONTAL DISTANCE, for the reason the chase in Think records: capsule
	// centres sit at different heights and a 3D distance charges the follow
	// for a height difference nobody chose.
	const float Distance = FVector::Dist2D(Driven->GetActorLocation(), Goal);

	// BESIDE A GOAL THAT IS WALKING, IT WALKS ON, AT ITS COMMANDER'S OWN SPEED. Issue #3023; see `IsKeepingPace`. Until
	// 2026-12-21 it stopped here and set off again each time the goal was past the follow distance.
	const bool bGoalWalks = IsCarriedByTheWalk(Commander, Goal, Driven->GetActorLocation());
	const bool bWaits = Distance <= FollowDistanceCm && !bGoalWalks;
	// LED, TO A PLACE OF ITS OWN ROUND THE POINT, so they do not run as one lump. 2027-01-01. NEAR THAT PLACE IT KEEPS PACE
	// AS WELL: judged by the point alone, one whose place lies to the side never came near enough, walked at 1.25 times its
	// player's speed, stopped at its place and set off again, which was about a third of them.
	const FVector Place = bLeads && !bWaits ? PlaceRoundTheLead(*Driven, *Commander, LeadPoint) : Goal;
	bKeepingPace = bGoalWalks
		&& (Distance <= FollowDistanceCm || FVector::Dist2D(Driven->GetActorLocation(), Place) <= FollowDistanceCm);

	if (bWaits)
	{
		// CLOSE ENOUGH, SO IT STOPS. Every pass rather than once, for the reason
		// the stun and pin branches record: StopMovement is not sticky.
		StopMovement();
		LastAction = ECataclysmBrainAction::Following;
		return LastAction;
	}

	// BACK TO FACING WHERE IT WALKS, the same restoration the chase makes for
	// the same reason: an ability that turned it on the spot left the movement
	// component pointed at the controller's rotation. Issue #457.
	FaceTravelDirection(Driven);

	// MOVETOACTOR RATHER THAN MOVETOLOCATION, because the commander moves --
	// which in a Horde dungeon is the whole of the problem being fixed. A LEAD
	// POINT IS A PLACE, asked for again on every pass as the player moves it.
	FAIMoveRequest Request;
	if (bLeads)
	{
		Request.SetGoalLocation(Place);
	}
	else
	{
		Request.SetGoalActor(Commander);
	}
	// TO A WALKING GOAL, WELL INSIDE THE FOLLOW DISTANCE, or a follower that comes within it between two passes stops
	// there until the next. Issue #3023.
	Request.SetAcceptanceRadius(bGoalWalks ? NearestToAWalkingGoalCm : FollowDistanceCm);
	Request.SetUsePathfinding(true);

	// BOTH OFF, so the acceptance radius means the distance stated above
	// rather than that distance plus two capsule radii. MakeChaseMoveRequest
	// records the measurement that made this matter.
	Request.SetReachTestIncludesAgentRadius(false);
	Request.SetReachTestIncludesGoalRadius(false);

	// A STRAIGHT LINE WHEN THERE IS NO NAVIGATION MESH, the same fallback the
	// chase uses and for the same reason.
	// A LEAD POINT is not put on the mesh first on that second try, as the guide's grid step is not (issue #3005): the
	// engine refuses a move to a place it cannot project, with or without a path. A move to the commander is unchanged.
	if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
	{
		Request.SetUsePathfinding(false);
		if (bLeads)
		{
			Request.SetProjectGoalLocation(false);
		}
		MoveTo(Request);
	}

	LastAction = ECataclysmBrainAction::Following;
	return LastAction;
}

ECataclysmBrainAction ACataclysmEnemyController::Roam()
{
	ACataclysmCharacterBase* Driven = Body();

	// NOT A ROAMER, SO THE OLD BEHAVIOUR EXACTLY. Standing still with nothing in
	// sight is what every character in this project did before roaming existed,
	// and it is still what a monster that has not asked to roam does.
	//
	// IT NO LONGER COVERS A SUMMONED IMP, AND THIS COMMENT USED TO SAY IT DID.
	// Until issue #1517 the sentence above ended "and it is still what a
	// summoned imp and a stationary enemy should do". That was the defect the
	// project owner reported on 2026-09-09 rather than the behaviour: an imp
	// with nothing to fight stood where it was summoned for the rest of its
	// twenty seconds. `docs/Cataclysm_GDD_v2.md` is the authority against it --
	// "a summon spawns at the caster and walks" -- and Think now sends a
	// commanded creature to FollowCommander before this is ever reached.
	//
	// WHAT STILL REACHES HERE is a character with nobody to follow, which is
	// every ordinary monster in the game, and a deployed bolt turret, ballista
	// or spike trap, which FollowCommander refuses.
	if (!Driven || Driven->RoamRadiusCm() <= 0.0f)
	{
		StopMovement();
		bHasRoamTarget = false;
		LastAction = ECataclysmBrainAction::Idle;
		return LastAction;
	}

	// A PINNED CREATURE DOES NOT WANDER EITHER. This is the second of the two
	// places the brain orders a walk, and a pin that stopped only the chase would
	// leave a creature with nothing in sight strolling out of the thicket it was
	// nailed into.
	//
	// THE ROAM TARGET IS ABANDONED RATHER THAN KEPT, so the creature picks a
	// fresh point when the pin ends. Keeping it would send it walking to a place
	// it chose several seconds earlier, from a position it can no longer reach it
	// from.
	if (UCataclysmSkillEffects::IsPinned(Driven))
	{
		StopMovement();
		bHasRoamTarget = false;
		LastAction = ECataclysmBrainAction::Pinned;
		return LastAction;
	}

	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;

	// Standing at the point it reached, waiting out the pause.
	if (Now < RoamPauseUntil)
	{
		LastAction = ECataclysmBrainAction::Roaming;
		return LastAction;
	}

	if (bHasRoamTarget)
	{
		// ARRIVED? Measured in the horizontal plane, for the same reason the
		// reach comparison is: the character's capsule centre and a point on
		// the floor are at different heights, and charging the arrival test for
		// that difference would mean it never fires. Issue #373 records the
		// same mistake made against the attack reach.
		const float Remaining = FVector::Dist2D(Driven->GetActorLocation(), RoamTarget);

		// OR IT HAS TAKEN LONGER THAN THE WALK COULD POSSIBLY TAKE, which is
		// what stops a character freezing for good. A roam move is ordered once
		// and never re-issued, so anything that ends the walk short of the
		// target -- blocked by geometry, the path invalidated, the request
		// aborted, or simply stopping just outside the acceptance radius --
		// otherwise leaves it standing still holding a target it will never
		// reach and nothing to notice.
		//
		// A DEADLINE RATHER THAN THE PATH FOLLOWING STATUS, and that is measured
		// rather than preferred. The obvious test is GetMoveStatus() == Idle,
		// and it is wrong here: on 2026-08-07 a world built by UWorld::CreateWorld
		// -- every automation test world, and the case with no navigation mesh
		// that the circle fallback exists to serve -- was found to accept the
		// move request and report Idle immediately. Using the status would make
		// the character "arrive" on the pass after setting off without having
		// moved at all, so the fallback would never walk anywhere. A test caught
		// it by failing.
		const bool bTakenTooLong = Now >= RoamLegDeadline;

		if (Remaining <= RoamAcceptanceRadiusCm || bTakenTooLong)
		{
			StopMovement();
			bHasRoamTarget = false;
			RoamPauseUntil = Now + RoamPauseSeconds;
			LastAction = ECataclysmBrainAction::Roaming;
			return LastAction;
		}

		// Still walking. Deliberately no second MoveTo: the path following
		// component is already carrying out the first one, and re-issuing it
		// four times a second restarts the path and makes the character stutter.
		LastAction = ECataclysmBrainAction::Roaming;
		return LastAction;
	}

	// Nothing chosen and nothing to wait for, so pick somewhere and set off.
	//
	// SOMEWHERE WORTH WALKING TO, not merely somewhere. A random reachable
	// point can land where the character is already standing, and one that does
	// counts as arrived on the very next pass without a step being taken, then
	// holds the full pause before drawing again. Several of those in a row is a
	// character that stands still and twitches, which is what a play session on
	// 2026-08-07 reported. Re-drawing a handful of times costs nothing and
	// removes it.
	const float Speed = Driven->GetCharacterMovement()
		? Driven->GetCharacterMovement()->GetMaxSpeed() : 0.0f;
	const float ShortestWorthwhileLegCm =
		Speed * ShortestWorthwhileRoamLegSeconds;

	FVector Chosen = FVector::ZeroVector;
	bool bChose = false;
	for (int32 Attempt = 0; Attempt < RoamTargetDrawAttempts; ++Attempt)
	{
		if (!ChooseRoamTarget(Chosen))
		{
			break;
		}
		bChose = true;

		// GOOD ENOUGH, SO STOP DRAWING. The last draw is kept even when every
		// attempt was too close, because a character with nowhere far to go
		// should still shuffle rather than freeze.
		if (FVector::Dist2D(Driven->GetActorLocation(), Chosen)
				>= ShortestWorthwhileLegCm)
		{
			break;
		}
	}

	if (!bChose)
	{
		StopMovement();
		LastAction = ECataclysmBrainAction::Idle;
		return LastAction;
	}

	RoamTarget = Chosen;
	bHasRoamTarget = true;

	// BACK TO FACING WHERE IT WALKS, for the same reason the chase does it. A
	// creature that aimed an ability, lost its target and then wandered off
	// would otherwise walk sideways for ever, still pointed at where the player
	// used to be. Issue #457.
	FaceTravelDirection(Driven);

	FAIMoveRequest Request(RoamTarget);
	Request.SetAcceptanceRadius(RoamAcceptanceRadiusCm);
	Request.SetUsePathfinding(true);

	// The same fallback the chase makes, for the same reason. A roam target
	// chosen by the circle rather than by the navigation system has no path to
	// follow, so without this the request fails and the character stands still
	// holding a target it never walks to.
	// COUNTED, AND A MOVE REFUSED BOTH WAYS COUNTED AS REFUSED, issue #3005: until then nothing showed a roam that
	// never started.
	++RoamMovesRequested;
	if (MoveTo(Request) == EPathFollowingRequestResult::Failed)
	{
		Request.SetUsePathfinding(false);
		RoamMovesRefused += MoveTo(Request) == EPathFollowingRequestResult::Failed ? 1 : 0;
	}

	// HOW LONG THIS LEG IS ALLOWED TO TAKE. The straight-line time at the
	// character's own walking speed, times a generous factor because a path
	// around obstacles is longer than the straight line, plus a floor so that a
	// very short leg still gets a sensible allowance. This is a safety net for
	// a walk that ends early, not a pacing mechanism: a leg that finishes
	// normally is detected by arriving, long before this.
	//
	// Speed is the one read above, when the shortest worthwhile leg was worked
	// out; both want the same number.
	const float StraightLineSeconds = Speed > 0.0f
		? FVector::Dist2D(Driven->GetActorLocation(), RoamTarget) / Speed
		: 0.0f;
	RoamLegDeadline = Now + FMath::Max(
		RoamLegMinimumSeconds, StraightLineSeconds * RoamLegGenerosity);

	LastAction = ECataclysmBrainAction::Roaming;
	return LastAction;
}
