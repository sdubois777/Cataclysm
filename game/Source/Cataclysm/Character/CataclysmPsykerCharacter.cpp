// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPsykerCharacter.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmDamageTakenMultiplier.h"
#include "AbilitySystem/CataclysmDeviceWire.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPsychicConduitCharacter.h"
#include "Character/CataclysmSoulAnchorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "UObject/SoftObjectPath.h"

// THE PSYKEREPIC PACK, not in git (`.gitignore`), in the main checkout only. Every path and clip name below was read
// from the pack's folder on 2026-12-04. WHICH CLIP PLAYS WHICH ATTACK WAS CHOSEN FROM THE MEASURED STRIKE TIMES
// (`tools/measure_psyker_clips.py`, 2026-12-04), PROVISIONAL UNTIL THE OWNER HAS SEEN IT PLAY.
const TCHAR* ACataclysmPsykerCharacter::PsykerName = TEXT("The Psyker");
const TCHAR* ACataclysmPsykerCharacter::PsykerMeshPath = TEXT("/Game/PsykerEpic/Mesh/SK_PsykerEpic.SK_PsykerEpic");
const TCHAR* ACataclysmPsykerCharacter::PsykerAnimationFolder = TEXT("/Game/PsykerEpic/Animations");
const TCHAR* ACataclysmPsykerCharacter::PsykerIdleName = TEXT("Anim_PsykerEpic_Iddle1");
const TCHAR* ACataclysmPsykerCharacter::PsykerWalkName = TEXT("Anim_PsykerEpic_Walking");
const TCHAR* ACataclysmPsykerCharacter::MindLashClipName = TEXT("Anim_PsykerEpic_Attack6");
const TCHAR* ACataclysmPsykerCharacter::HurledRuinClipName = TEXT("Anim_PsykerEpic_Attack1");
const TCHAR* ACataclysmPsykerCharacter::PsychicEchoClipName = TEXT("Anim_PsykerEpic_Attack4");
const TCHAR* ACataclysmPsykerCharacter::PhaseChangeClipName = TEXT("Anim_PsykerEpic_Gethit3");
const TCHAR* ACataclysmPsykerCharacter::PsykerDeathClipName = TEXT("Anim_PsykerEpic_Dead1");
// THE AIR PHASE'S, from the proposal's table (P2): FlyingUP for Ascension, FlyingDN for The Fall, Attack7_Flying for
// Dive and Flying2 for Mind Rain. Flying1, its hover, is the proposal's "FlyingUP, Flying1". Provisional, as every clip.
const TCHAR* ACataclysmPsykerCharacter::AscensionClipName = TEXT("Anim_PsykerEpic_FlyingUP");
const TCHAR* ACataclysmPsykerCharacter::TheFallClipName = TEXT("Anim_PsykerEpic_FlyingDN");
const TCHAR* ACataclysmPsykerCharacter::HoverClipName = TEXT("Anim_PsykerEpic_Flying1");
const TCHAR* ACataclysmPsykerCharacter::DiveClipName = TEXT("Anim_PsykerEpic_Attack7_Flying");
const TCHAR* ACataclysmPsykerCharacter::MindRainClipName = TEXT("Anim_PsykerEpic_Flying2");

// WHAT ITS ATTACKS ARE, AS GAMEPLAY TAGS, in the words the Gatekeeper's use: a cone at its feet, a thrown shot, and
// ground that erupts.
const TCHAR* ACataclysmPsykerCharacter::MindLashTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");
const TCHAR* ACataclysmPsykerCharacter::HurledRuinTags = TEXT("Type.Projectile, Type.Ranged");
const TCHAR* ACataclysmPsykerCharacter::PsychicEchoTags = TEXT("Type.AOE, Type.Ranged");
const TCHAR* ACataclysmPsykerCharacter::MindRainTags = TEXT("Type.AOE, Type.Ranged");

ACataclysmPsykerCharacter::ACataclysmPsykerCharacter()
{
	// THE GATEKEEPER'S ROW, ruled 2026-12-04 "until there is a reason for its own", which its parent's constructor
	// has already named. Its phases, its reach and its flinches are its own.
	PhaseHealthFractions = {PsykerSecondPhaseHealthFraction, PsykerThirdPhaseHealthFraction};
	MeleeReachCm = MindLashRadiusCm;

	// ITS OWN BODY'S HEIGHT, from the mesh's measured bounds, in place of the Gatekeeper's.
	GetCapsuleComponent()->InitCapsuleSize(PsykerCapsuleRadius, PsykerCapsuleHalfHeight);

	// THREE HIT CLIPS AND NO DIRECTIONS in the pack, so front and left take one and back and right the other.
	// Provisional, with every clip choice.
	SetHitReactionClipsIn(PsykerAnimationFolder, TEXT("Anim_PsykerEpic_Gethit1"), TEXT("Anim_PsykerEpic_Gethit2"),
						  TEXT("Anim_PsykerEpic_Gethit1"), TEXT("Anim_PsykerEpic_Gethit2"));
}

void ACataclysmPsykerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UWorld* World = GetWorld();
	if (!World || UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}

	// THE ANCHORS RISE THE FIRST TIME IT HAS A MAXIMUM HEALTH, which a spawner sets after `BeginPlay`, so their health
	// can be a share of it.
	if (SoulAnchorsRaised == 0)
	{
		RaiseSoulAnchors();
	}
	SpanSoulAnchorTethers();

	// IN THE AIR FROM PHASE 2 UNTIL IT FALLS. Asked here as well as on a hit, for a fight loaded in phase 2: phases are
	// not saved, and its health puts it back in phase 2 before anything hits it.
	if (CurrentPhase() == 2 && !bAirborne && !bHasFallen)
	{
		Ascend();
	}
	if (bAirborne)
	{
		if (PsychicConduitsRaised == 0)
		{
			RaisePsychicConduits();
		}
		SpanTethers(PsychicConduits, PsychicConduitTethers);
		// THE LAST CONDUIT BROKEN, IT FALLS. Read each frame rather than on the conduit's death, so a conduit gone
		// any way at all (killed, destroyed, never raised in a world with no room for it) brings it down.
		if (PsychicConduitsRaised > 0 && PsychicConduitsStanding() == 0)
		{
			BeginTheFall();
		}
	}

	// A CLIP THAT WAITS TO START, so its strike arrives as its wind-up ends; dropped if the wind-up was cancelled.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (PsykerPendingClip != INDEX_NONE)
	{
		const bool bStillWindingUp = Brain && Brain->WindingUpAbility == PsykerPendingClip;
		const float Elapsed = static_cast<float>(World->GetTimeSeconds()) - PsykerWindUpBeganAtSeconds;
		const bool bLash = PsykerPendingClip == MindLashAbility;
		const bool bDive = PsykerPendingClip == DiveAbility;
		const float Delay = bDive ? DiveDelaySeconds() : bLash ? MindLashDelaySeconds() : HurledRuinDelaySeconds();
		if (!bStillWindingUp)
		{
			PsykerPendingClip = INDEX_NONE;
		}
		else if (Elapsed + UE_KINDA_SMALL_NUMBER >= Delay)
		{
			PsykerPendingClip = INDEX_NONE;
			if (bDive)
			{
				// AT ITS AUTHORED SPEED, so its lowest point arrives in the middle of the dive.
				PlayOneShotAtRate(DiveAnimation.Get(), 1.0f);
			}
			else
			{
				PlayOneShotAtRate(bLash ? MindLashAnimation.Get() : HurledRuinAnimation.Get(),
								  bLash ? MindLashPlayRate() : HurledRuinPlayRate());
			}
		}
	}

	// ITS TARGET'S PATH, sampled while it has one.
	const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr;
	const float Now = static_cast<float>(World->GetTimeSeconds());
	if (Target && (LastPathSampleSeconds < 0.0f || Now - LastPathSampleSeconds >= PsychicEchoSampleSeconds))
	{
		LastPathSampleSeconds = Now;
		RememberPathPoint(Target->GetActorLocation(), Now);
	}
}

void ACataclysmPsykerCharacter::RememberPathPoint(const FVector& Where, float AtSeconds)
{
	RememberedPath.Add(Where);
	RememberedPathTimes.Add(AtSeconds);
	while (!RememberedPathTimes.IsEmpty() && AtSeconds - RememberedPathTimes[0] > PsychicEchoPathSeconds)
	{
		RememberedPath.RemoveAt(0);
		RememberedPathTimes.RemoveAt(0);
	}
}

// --------------------------------------------------------------------------
// Soul Anchors
// --------------------------------------------------------------------------

int32 ACataclysmPsykerCharacter::RaiseSoulAnchors()
{
	UWorld* World = GetWorld();
	const UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this);
	const float MaxHealth =
		Mine ? Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
	if (!World || SoulAnchorsRaised > 0 || MaxHealth <= 0.0f)
	{
		return 0;
	}

	// A LOADED FIGHT KEEPS THE ANCHORS IT SAVED: the floor's creatures come back from the save, anchors among them, so
	// the Psyker takes those rather than raising three more. They count against the three it raised, so a fight saved
	// with one broken keeps two thirds of the reduction.
	for (TActorIterator<ACataclysmSoulAnchorCharacter> It(World); It; ++It)
	{
		if (IsValid(*It) && !UCataclysmSkillEffects::IsDead(*It))
		{
			SoulAnchors.Add(*It);
		}
	}
	if (!SoulAnchors.IsEmpty())
	{
		SoulAnchorsRaised = SoulAnchorCount;
		SpanSoulAnchorTethers();
		return 0;
	}

	// A THIRD OF THE WAY ROUND FROM EACH OTHER, starting to its right.
	const int32 Raised = RaiseRing(ACataclysmSoulAnchorCharacter::StaticClass(), SoulAnchorCount,
								   SoulAnchorRingRadiusCm, 90.0f, SoulAnchorHealthFraction, SoulAnchors);
	SoulAnchorsRaised = SoulAnchorCount;
	SpanSoulAnchorTethers();

	UE_LOG(LogCataclysm, Log, TEXT("%s raised %d Soul Anchor(s) of %.0f health each; it takes %.0f%% less damage "
								   "while all stand."),
		   *GetNameSafe(this), Raised, MaxHealth * SoulAnchorHealthFraction, SoulAnchorsMostLessFraction * 100.0f);
	return Raised;
}

int32 ACataclysmPsykerCharacter::SoulAnchorsStanding() const
{
	int32 Standing = 0;
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Anchor : SoulAnchors)
	{
		Standing += (Anchor.IsValid() && !UCataclysmSkillEffects::IsDead(Anchor.Get())) ? 1 : 0;
	}
	return Standing;
}

float ACataclysmPsykerCharacter::SoulAnchorsDamageTakenShare() const
{
	// ONE MULTIPLIER, NOT ONE PER ANCHOR: 75% times the share still standing, so it never passes 75% however many
	// anchors there are ("How the reductions combine").
	if (SoulAnchorsRaised <= 0)
	{
		return 1.0f;
	}
	const float Share = FMath::Clamp(static_cast<float>(SoulAnchorsStanding()) / SoulAnchorsRaised, 0.0f, 1.0f);
	return 1.0f - SoulAnchorsMostLessFraction * Share;
}

int32 ACataclysmPsykerCharacter::RaiseRing(TSubclassOf<ACataclysmEnemyCharacter> SourceClass, int32 Count,
										   float RadiusCm, float FirstAngleDegrees, float HealthFraction,
										   TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>>& Into)
{
	UWorld* World = GetWorld();
	const UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this);
	const float MaxHealth =
		Mine ? Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
	if (!World || !SourceClass || Count <= 0 || MaxHealth <= 0.0f)
	{
		return 0;
	}

	const FVector Middle = GetActorLocation();
	const float FeetZ = Middle.Z - (GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f);
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// HOW WIDE A SOURCE IS, so it is stopped clear of a wall rather than inside it. No wider than half the Psyker's own
	// half height, so the sweep below, at the height of its middle, never grazes the floor.
	const ACharacter* SourceDefaults = SourceClass->GetDefaultObject<ACharacter>();
	const float SourceRadiusCm = FMath::Min(
		SourceDefaults && SourceDefaults->GetCapsuleComponent()
			? SourceDefaults->GetCapsuleComponent()->GetScaledCapsuleRadius() : 50.0f,
		0.5f * (GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 100.0f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CataclysmPsykerRing), /*bInTraceComplex=*/false, this);

	int32 Raised = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// EVENLY ROUND, on the floor it stands on.
		const float Angle = FMath::DegreesToRadians(FirstAngleDegrees + 360.0f * Index / Count);
		FVector Out(Middle.X + RadiusCm * FMath::Cos(Angle), Middle.Y + RadiusCm * FMath::Sin(Angle), Middle.Z);

		// IN THE ROOM IT STANDS IN: a spot past the room's wall is moved back to the last point on the line out from the
		// Psyker that is clear of the wall. Ruled by the coordinating session on 2026-12-04, for a room smaller than the
		// ring. ALONG THAT LINE AND NOT THE NEAREST WALKABLE POINT IN EVERY DIRECTION, which can be in the next room
		// through the wall. By the sweep a charge uses (`ACataclysmEnemyCharacter::AdvanceCharge`): what IS a
		// WorldStatic object, so no body stops it.
		FHitResult Wall;
		if (World->SweepSingleByObjectType(Wall, Middle, Out, FQuat::Identity,
										   FCollisionObjectQueryParams(ECC_WorldStatic),
										   FCollisionShape::MakeSphere(SourceRadiusCm), Params))
		{
			Out = Wall.Location;
		}

		// AND ONTO THE NAVIGATION MESH WHERE THERE IS ONE, so a source stands on walkable ground.
		FVector Where(Out.X, Out.Y, FeetZ);
		FNavLocation OnTheMesh;
		if (Navigation && Navigation->ProjectPointToNavigation(Where, OnTheMesh, FVector(400.0f, 400.0f, 300.0f)))
		{
			Where = OnTheMesh.Location;
		}

		ACataclysmEnemyCharacter* Source = World->SpawnActor<ACataclysmEnemyCharacter>(
			SourceClass, FVector(Where.X, Where.Y, Where.Z + 30000.0f), FRotator::ZeroRotator, Spawn);
		if (!Source)
		{
			continue;
		}
		const float HalfHeight =
			Source->GetCapsuleComponent() ? Source->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
		Source->SetActorLocation(FVector(Where.X, Where.Y, Where.Z + HalfHeight));
		Source->SetGenericTeamId(GetGenericTeamId());
		Source->SetHealth(MaxHealth * HealthFraction);
		Source->SetRarityStep(0);
		// IT PAYS NOTHING: it is a part of the boss's fight, not a creature of the floor.
		Source->bDiesUnpaid = true;
		// NOT SAVED, as a floor source a rule raises is not (`CataclysmSaveGather.cpp`): a reloaded Psyker raises its own.
		Source->bRaisedByARule = true;
		Into.Add(Source);
		++Raised;
	}
	return Raised;
}

float ACataclysmPsykerCharacter::DamageTakenShareFromItsOwnMechanics() const
{
	// MULTIPLIED, NEVER ADDED: with every anchor standing during a phase change it takes 0.25 x 0.1 of a blow, and with
	// the conduits up as well 0.25 x 0.5 x 0.1.
	return Super::DamageTakenShareFromItsOwnMechanics() * SoulAnchorsDamageTakenShare()
		* PsychicConduitsDamageTakenShare();
}

void ACataclysmPsykerCharacter::SpanSoulAnchorTethers()
{
	SpanTethers(SoulAnchors, SoulAnchorTethers);
}

void ACataclysmPsykerCharacter::SpanTethers(const TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>>& Sources,
											TArray<TWeakObjectPtr<ACataclysmDeviceWire>>& Tethers)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	Tethers.SetNum(Sources.Num());
	for (int32 Index = 0; Index < Sources.Num(); ++Index)
	{
		const ACataclysmEnemyCharacter* Source = Sources[Index].Get();
		ACataclysmDeviceWire* Tether = Tethers[Index].Get();
		const bool bStands = Source && !UCataclysmSkillEffects::IsDead(Source);
		if (!bStands)
		{
			// A BROKEN SOURCE'S TETHER GOES WITH IT, so the tethers still drawn are the sources still standing.
			if (Tether)
			{
				Tether->Destroy();
				Tethers[Index] = nullptr;
			}
			continue;
		}
		if (Tether)
		{
			Tether->Span(GetActorLocation(), Source->GetActorLocation());
		}
		else
		{
			Tethers[Index] = ACataclysmDeviceWire::Stretch(World, this, GetActorLocation(), Source->GetActorLocation());
		}
	}
}

// --------------------------------------------------------------------------
// The air phase
// --------------------------------------------------------------------------

void ACataclysmPsykerCharacter::HealthChanged()
{
	// ITS PARENT MOVES ITS PHASE FIRST, so the blow that crossed 65% raises it.
	Super::HealthChanged();
	if (CurrentPhase() == 2 && !bAirborne && !bHasFallen)
	{
		Ascend();
	}
}

float ACataclysmPsykerCharacter::HealthItCannotFallBelow() const
{
	// NONE ONCE IT HAS FALLEN, AND NONE IN PHASE 3 HOWEVER IT GOT THERE: a fight loaded below 30% is in phase 3 without
	// having fallen (phases are not saved), and a floor above its health would leave it unkillable.
	if (bHasFallen || CurrentPhase() >= 3)
	{
		return 0.0f;
	}
	const UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this);
	const float MaxHealth =
		Mine ? Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
	return FMath::Max(0.0f, MaxHealth * PsykerAirHealthFloorFraction);
}

bool ACataclysmPsykerCharacter::Ascend()
{
	if (bAirborne || bHasFallen || UCataclysmSkillEffects::IsDead(this))
	{
		return false;
	}
	bAirborne = true;

	// ITS MESH RISES AND ITS CAPSULE STAYS ON THE FLOOR, so every skill still reaches it.
	if (USkeletalMeshComponent* MeshComponent = GetMesh())
	{
		FVector Relative = MeshComponent->GetRelativeLocation();
		GroundMeshZ = Relative.Z;
		Relative.Z += PsykerHoverHeightCm;
		MeshComponent->SetRelativeLocation(Relative);
	}

	// IT HOVERS RATHER THAN STANDS, and its walk is its hover too: it moves in the air only by diving.
	GroundIdleAnimation = IdleAnimation;
	GroundWalkAnimation = JogAnimation;
	if (HoverAnimation)
	{
		IdleAnimation = HoverAnimation;
		JogAnimation = HoverAnimation;
	}

	// A GROUND WIND-UP ALREADY BEGUN STILL LANDS, as a phase change lets one, so nothing it started is cancelled here.
	if (ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController()))
	{
		Brain->StopMovement();
	}

	RaisePsychicConduits();
	UE_LOG(LogCataclysm, Log, TEXT("%s rose into the air; %d Psychic Conduit(s) hold it up, and it takes %.0f%% less "
								   "damage while any stands."),
		   *GetNameSafe(this), PsychicConduitsStanding(), PsychicConduitsLessFraction * 100.0f);
	return true;
}

bool ACataclysmPsykerCharacter::BeginTheFall()
{
	if (!bAirborne || bHasFallen)
	{
		return false;
	}
	bAirborne = false;
	bHasFallen = true;

	if (IsCharging())
	{
		CancelCharge();
	}
	if (USkeletalMeshComponent* MeshComponent = GetMesh())
	{
		FVector Relative = MeshComponent->GetRelativeLocation();
		Relative.Z = GroundMeshZ;
		MeshComponent->SetRelativeLocation(Relative);
	}
	if (GroundIdleAnimation)
	{
		IdleAnimation = GroundIdleAnimation;
	}
	if (GroundWalkAnimation)
	{
		JogAnimation = GroundWalkAnimation;
	}
	PlayOneShot(TheFallAnimation.Get(), 0.0f);

	// "TAKES 50% MORE DAMAGE FOR 6 SECONDS", one "more" multiplier, read at step 6 of the damage calculation.
	UCataclysmDamageTakenMultiplier::Hold(this, TheFallDamageTakenMultiplier, TheFallSeconds);

	// "A RING AT ITS FEET SHOWING THE WINDOW", for as long as the window is open.
	const float FeetZ = GetActorLocation().Z
		- (GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f);
	ACataclysmTelegraphMarker::ShowCircle(this, FVector(GetActorLocation().X, GetActorLocation().Y, FeetZ),
										  TheFallRingRadiusCm, TheFallSeconds);

	// AND ITS THIRD PHASE BEGINS, ON THE CONDUITS AND NOT ON HEALTH. Forward only, as every phase.
	PhaseReached = FMath::Max(PhaseReached, 3);
	UE_LOG(LogCataclysm, Log, TEXT("%s fell: the last Psychic Conduit is broken. It takes %.0f%% more damage for %.0f "
								   "seconds and enters phase 3 on the ground."),
		   *GetNameSafe(this), (TheFallDamageTakenMultiplier - 1.0f) * 100.0f, TheFallSeconds);
	return true;
}

int32 ACataclysmPsykerCharacter::RaisePsychicConduits()
{
	if (PsychicConduitsRaised > 0 || !GetWorld())
	{
		return 0;
	}
	const int32 Raised = RaiseRing(ACataclysmPsychicConduitCharacter::StaticClass(), PsychicConduitCount,
								   PsychicConduitRingRadiusCm, 90.0f + PsychicConduitRingTurnDegrees,
								   PsychicConduitHealthFraction, PsychicConduits);
	if (Raised > 0)
	{
		PsychicConduitsRaised = PsychicConduitCount;
		SpanTethers(PsychicConduits, PsychicConduitTethers);
	}
	return Raised;
}

int32 ACataclysmPsykerCharacter::PsychicConduitsStanding() const
{
	int32 Standing = 0;
	for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Conduit : PsychicConduits)
	{
		Standing += (Conduit.IsValid() && !UCataclysmSkillEffects::IsDead(Conduit.Get())) ? 1 : 0;
	}
	return Standing;
}

float ACataclysmPsykerCharacter::PsychicConduitsDamageTakenShare() const
{
	// ONE MULTIPLIER WHILE ANY STANDS, "not 50% for each".
	return bAirborne && PsychicConduitsStanding() > 0 ? 1.0f - PsychicConduitsLessFraction : 1.0f;
}

TArray<FVector> ACataclysmPsykerCharacter::MindRainCentres(const FVector& Otherwise) const
{
	if (RememberedPath.IsEmpty() || RememberedPathTimes.Num() != RememberedPath.Num())
	{
		return {Otherwise};
	}
	const float Latest = RememberedPathTimes.Last();
	TArray<FVector> Centres;
	for (int32 Circle = 0; Circle < MindRainCircleCount; ++Circle)
	{
		const float Wanted = Latest - Circle * MindRainSpacingSeconds;
		int32 Nearest = 0;
		for (int32 Index = 1; Index < RememberedPathTimes.Num(); ++Index)
		{
			if (FMath::Abs(RememberedPathTimes[Index] - Wanted) < FMath::Abs(RememberedPathTimes[Nearest] - Wanted))
			{
				Nearest = Index;
			}
		}
		Centres.Add(RememberedPath[Nearest]);
	}
	return Centres;
}

void ACataclysmPsykerCharacter::MarkTheRain(const AActor* Target)
{
	MindRainCircles = MindRainCentres(Target ? Target->GetActorLocation() : GetActorLocation());
	for (const FVector& Centre : MindRainCircles)
	{
		ACataclysmTelegraphMarker::ShowCircle(this, Centre, MindRainRadiusCm, MindRainWindUpSeconds);
	}
}

void ACataclysmPsykerCharacter::BurstTheRain()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FGameplayTagContainer RainTags = UCataclysmSkillShapes::TagsFromCell(MindRainTags);
	// EACH CIRCLE STRIKES EACH ENEMY IN IT ONCE: two circles over one place strike it twice, for standing still.
	for (const FVector& Centre : MindRainCircles)
	{
		for (AActor* Caught : UCataclysmTargeting::FindEnemiesInSphere(World, this, Centre, MindRainRadiusCm))
		{
			UCataclysmSkillEffects::ApplyHit(this, Caught, MindRainDamagePercent, RainTags);
		}
	}
}

float ACataclysmPsykerCharacter::DiveDelaySeconds()
{
	// ITS LOWEST POINT IN THE MIDDLE OF THE DIVE: the wind-up, then half the run, less the clip's time to its lowest.
	return FMath::Max(0.0f,
					  DiveWindUpSeconds + 0.5f * DiveLengthCm / DiveSpeedCmPerSecond - DiveLowestPointSeconds);
}

// --------------------------------------------------------------------------
// Its attacks
// --------------------------------------------------------------------------

TArray<FCataclysmEnemyAbility> ACataclysmPsykerCharacter::EnemyAbilities() const
{
	// ONLY ONE SET CAN BE CHOSEN: the ground's on the ground, the air's in the air. "Ground attacks stop; air attacks
	// begin". The other set is given a phase no fight reaches, so its indices stay where they are.
	const int32 GroundPhase = bAirborne ? PhaseNeverReached : 1;
	const int32 AirPhase = bAirborne ? 2 : PhaseNeverReached;

	FCataclysmEnemyAbility Echo;
	Echo.Name = TEXT("Psychic Echo");
	Echo.Phase = GroundPhase;
	Echo.MinRangeCm = 0.0f;
	Echo.MaxRangeCm = GatekeeperNoticeRadiusCm;
	Echo.CooldownSeconds = PsychicEchoCooldownSeconds;
	Echo.WindUpSeconds = PsychicEchoGlowSeconds;
	Echo.Shape = ECataclysmSkillShape::Strike;
	Echo.bArcsOntoItsTarget = false;
	// THE PSYKER DRAWS THE GLOWING PATH ITSELF (`MarkTheEcho`): the controller draws one marker, and a path is
	// several lanes.
	Echo.bDrawsNoMarker = true;
	Echo.MarkerRadiusCm = 0.0f;

	FCataclysmEnemyAbility Ruin;
	Ruin.Name = TEXT("Hurled Ruin");
	Ruin.Phase = GroundPhase;
	Ruin.MinRangeCm = HurledRuinMinimumRangeCm;
	Ruin.MaxRangeCm = HurledRuinRangeCm;
	Ruin.CooldownSeconds = HurledRuinCooldownSeconds;
	Ruin.WindUpSeconds = HurledRuinWindUpSeconds;
	Ruin.Shape = ECataclysmSkillShape::Projectile;
	Ruin.bArcsOntoItsTarget = false;
	// "No ground marker: the block is seen lifting, then in flight, as the design's quick casts are".
	Ruin.bDrawsNoMarker = true;
	Ruin.MarkerRadiusCm = HurledRuinRadiusCm;

	FCataclysmEnemyAbility Lash;
	Lash.Name = TEXT("Mind Lash");
	Lash.Phase = GroundPhase;
	Lash.MinRangeCm = 0.0f;
	Lash.MaxRangeCm = MindLashRadiusCm;
	Lash.CooldownSeconds = 0.0f;
	Lash.WindUpSeconds = MindLashWindUpSeconds;
	Lash.Shape = ECataclysmSkillShape::Strike;
	Lash.bArcsOntoItsTarget = false;
	Lash.MarkerRadiusCm = MindLashRadiusCm;
	Lash.ConeAngleDegrees = MindLashAngleDegrees;
	Lash.bIsBasicAttack = true;

	FCataclysmEnemyAbility Rain;
	Rain.Name = TEXT("Mind Rain");
	Rain.Phase = AirPhase;
	Rain.MinRangeCm = 0.0f;
	Rain.MaxRangeCm = GatekeeperNoticeRadiusCm;
	Rain.CooldownSeconds = MindRainCooldownSeconds;
	Rain.WindUpSeconds = MindRainWindUpSeconds;
	Rain.Shape = ECataclysmSkillShape::Strike;
	Rain.bArcsOntoItsTarget = false;
	// THE PSYKER DRAWS ITS THREE CIRCLES ITSELF (`MarkTheRain`): the controller draws one marker.
	Rain.bDrawsNoMarker = true;
	Rain.MarkerRadiusCm = MindRainRadiusCm;

	FCataclysmEnemyAbility Dive;
	Dive.Name = TEXT("Dive");
	Dive.Phase = AirPhase;
	Dive.MinRangeCm = 0.0f;
	// THE LINE'S LENGTH: a Movement ability's lane runs this far ahead of it (`ACataclysmEnemyController::AimPointFor`).
	Dive.MaxRangeCm = DiveLengthCm;
	Dive.CooldownSeconds = DiveCooldownSeconds;
	Dive.WindUpSeconds = DiveWindUpSeconds;
	Dive.Shape = ECataclysmSkillShape::Movement;
	Dive.bArcsOntoItsTarget = false;
	Dive.MarkerRadiusCm = DiveHalfWidthCm;

	return {Echo, Ruin, Lash, Rain, Dive};
}

float ACataclysmPsykerCharacter::MindLashPlayRate()
{
	return StrikeAlignedPlayRate(MindLashStrikeSeconds, MindLashWindUpSeconds, MinimumPlayRate, MaximumPlayRate);
}

float ACataclysmPsykerCharacter::MindLashDelaySeconds()
{
	return StrikeAlignedDelaySeconds(MindLashStrikeSeconds, MindLashWindUpSeconds, MinimumPlayRate, MaximumPlayRate);
}

float ACataclysmPsykerCharacter::HurledRuinPlayRate()
{
	return StrikeAlignedPlayRate(HurledRuinStrikeSeconds, HurledRuinWindUpSeconds, MinimumPlayRate, MaximumPlayRate);
}

float ACataclysmPsykerCharacter::HurledRuinDelaySeconds()
{
	return StrikeAlignedDelaySeconds(HurledRuinStrikeSeconds, HurledRuinWindUpSeconds, MinimumPlayRate,
									 MaximumPlayRate);
}

void ACataclysmPsykerCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	PsykerPendingClip = INDEX_NONE;
	const UWorld* World = GetWorld();

	switch (Index)
	{
	case PsychicEchoAbility:
		// ONLY THE CAST: the eruption is timed by the echo itself, so the clip is not lined up to it.
		MarkTheEcho();
		PlayOneShot(PsychicEchoAnimation.Get(), PsychicEchoGlowSeconds);
		return;
	case HurledRuinAbility:
	case MindLashAbility:
	{
		// THE STRIKE AT THE END OF THE WIND-UP, as Dread Cleave's: the clip starts late where it strikes early.
		const bool bLash = Index == MindLashAbility;
		if (World && (bLash ? MindLashDelaySeconds() : HurledRuinDelaySeconds()) > 0.0f)
		{
			PsykerWindUpBeganAtSeconds = static_cast<float>(World->GetTimeSeconds());
			PsykerPendingClip = Index;
			return;
		}
		PlayOneShotAtRate(bLash ? MindLashAnimation.Get() : HurledRuinAnimation.Get(),
						  bLash ? MindLashPlayRate() : HurledRuinPlayRate());
		return;
	}
	case MindRainAbility:
		MarkTheRain(Target);
		PlayOneShot(MindRainAnimation.Get(), MindRainWindUpSeconds);
		return;
	case DiveAbility:
		// ITS LOWEST POINT IN THE MIDDLE OF THE DIVE: the clip waits, then plays at its authored speed.
		if (World && DiveDelaySeconds() > 0.0f)
		{
			PsykerWindUpBeganAtSeconds = static_cast<float>(World->GetTimeSeconds());
			PsykerPendingClip = Index;
			return;
		}
		PlayOneShotAtRate(DiveAnimation.Get(), 1.0f);
		return;
	default:
		return;
	}
}

void ACataclysmPsykerCharacter::UseEnemyAbility(int32 Index, AActor* /*Target*/, const FVector& AimedAt)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (Index == MindLashAbility)
	{
		// THE CONE IT DREW: from its feet toward where the wind-up was aimed, its own forward when that is its feet.
		FVector Facing = AimedAt - GetActorLocation();
		Facing.Z = 0.0f;
		if (Facing.IsNearlyZero())
		{
			Facing = GetActorForwardVector();
		}
		const FGameplayTagContainer LashTags = UCataclysmSkillShapes::TagsFromCell(MindLashTags);
		for (AActor* Hit : UCataclysmTargeting::FindEnemiesInCone(World, this, GetActorLocation(),
																 Facing.GetSafeNormal(), MindLashRadiusCm,
																 MindLashAngleDegrees))
		{
			UCataclysmSkillEffects::ApplyHit(this, Hit, MindLashDamagePercent, LashTags);
		}
		return;
	}

	if (Index == HurledRuinAbility)
	{
		// FLAT, WITH A SPEED AND NO FLIGHT TIME, as the Succubus's quick cast: the flight is what is stepped around,
		// and anything solid on the way stops it.
		LastRuinHurled = ACataclysmProjectile::Fire(
			this, GetActorLocation(), AimedAt, HurledRuinRadiusCm, HurledRuinSpeedCmPerSecond, /*InPierce=*/0,
			/*bInReturns=*/false, HurledRuinDamagePercent, UCataclysmSkillShapes::TagsFromCell(HurledRuinTags),
			/*bInBurns=*/false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f, /*InCritChancePercent=*/-1.0f,
			/*InSkillHealthCostPercent=*/-1.0f, /*InFiringSkill=*/nullptr, /*bInQuickCast=*/true);
		return;
	}

	if (Index == PsychicEchoAbility)
	{
		EruptTheEcho();
		return;
	}

	if (Index == MindRainAbility)
	{
		BurstTheRain();
		return;
	}

	if (Index == DiveAbility)
	{
		// TO THE END OF THE LINE IT DREW, as the Warden's Stampede runs to the end of its lane, whether or not anything is
		// still on it. It hovers at the far end ("then hovers at the far end"): the capsule ends there.
		BeginCharge(AimedAt, DiveSpeedCmPerSecond, DiveHalfWidthCm, DiveDamagePercent);
		return;
	}
}

void ACataclysmPsykerCharacter::MarkTheEcho()
{
	EchoLanes.Reset();
	if (RememberedPath.IsEmpty())
	{
		return;
	}

	// LANES OF AT LEAST 2 M ALONG THE PATH, oldest first, and the remainder as a last shorter one. A path that never
	// moved is one point, marked as a circle of the lane's width.
	FVector From = RememberedPath[0];
	for (int32 Index = 1; Index < RememberedPath.Num(); ++Index)
	{
		if (FVector::Dist2D(From, RememberedPath[Index]) >= PsychicEchoSegmentCm || Index == RememberedPath.Num() - 1)
		{
			if (FVector::Dist2D(From, RememberedPath[Index]) > 1.0f)
			{
				EchoLanes.Add({From, RememberedPath[Index]});
				From = RememberedPath[Index];
			}
		}
	}
	if (EchoLanes.IsEmpty())
	{
		EchoLanes.Add({From, From});
	}

	for (const TPair<FVector, FVector>& Lane : EchoLanes)
	{
		if (FVector::Dist2D(Lane.Key, Lane.Value) > 1.0f)
		{
			ACataclysmTelegraphMarker::ShowLine(this, Lane.Key, Lane.Value, PsychicEchoHalfWidthCm,
												PsychicEchoGlowSeconds);
		}
		else
		{
			ACataclysmTelegraphMarker::ShowCircle(this, Lane.Key, PsychicEchoHalfWidthCm, PsychicEchoGlowSeconds);
		}
	}
}

void ACataclysmPsykerCharacter::EruptTheEcho()
{
	UWorld* World = GetWorld();
	if (!World || EchoLanes.IsEmpty())
	{
		return;
	}

	const FGameplayTagContainer EchoTags = UCataclysmSkillShapes::TagsFromCell(PsychicEchoTags);
	const float PerSecond = UCataclysmSkillEffects::WeaponDamageOf(UCataclysmTargeting::AbilitySystemOf(this))
		* PsychicEchoGroundPercent / 100.0f;

	// EACH ENEMY ON THE PATH IS STRUCK ONCE, however many lanes it stands across.
	TSet<AActor*> Struck;
	EchoGroundLeftBurning.Reset();
	for (const TPair<FVector, FVector>& Lane : EchoLanes)
	{
		const FVector Start(Lane.Key.X, Lane.Key.Y, 0.0f);
		const FVector End(Lane.Value.X, Lane.Value.Y, 0.0f);
		const float Reach = FVector::Dist(Start, End) * 0.5f + PsychicEchoHalfWidthCm + 200.0f;
		for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(World, this, (Lane.Key + Lane.Value) * 0.5f, Reach))
		{
			if (!Near || Struck.Contains(Near))
			{
				continue;
			}
			const FVector At(Near->GetActorLocation().X, Near->GetActorLocation().Y, 0.0f);
			const ACharacter* Body = Cast<ACharacter>(Near);
			const float Width = PsychicEchoHalfWidthCm
				+ (Body && Body->GetCapsuleComponent() ? Body->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.0f);
			if (FMath::PointDistToSegment(At, Start, End) <= Width)
			{
				Struck.Add(Near);
				UCataclysmSkillEffects::ApplyHit(this, Near, PsychicEchoDamagePercent, EchoTags);
			}
		}

		// AND THE PATH BURNS FOR 5 SECONDS, so the ground the player used is ground they cannot use for a while.
		ACataclysmGroundZone* Burning = FVector::Dist2D(Lane.Key, Lane.Value) > 1.0f
			? ACataclysmGroundZone::SpawnAlong(this, Lane.Key, Lane.Value, PsychicEchoHalfWidthCm,
											   PsychicEchoGroundSeconds, PerSecond)
			: ACataclysmGroundZone::Spawn(this, Lane.Key, PsychicEchoHalfWidthCm, PsychicEchoGroundSeconds, PerSecond);
		if (Burning)
		{
			EchoGroundLeftBurning.Add(Burning);
		}
	}
}

void ACataclysmPsykerCharacter::PlayPhaseChangeClip(float Seconds)
{
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if ((Brain && Brain->WindingUpAbility != INDEX_NONE) || PsykerPendingClip != INDEX_NONE)
	{
		return;
	}
	// THE CHANGE TO PHASE 2 IS ASCENSION, "FlyingUP, 1.125 s", at its authored length.
	if (CurrentPhase() == 2 && AscensionAnimation)
	{
		PlayOneShot(AscensionAnimation.Get(), 0.0f);
		return;
	}
	PlayOneShot(PhaseChangeAnimation.Get(), Seconds);
}

// --------------------------------------------------------------------------
// What it wears
// --------------------------------------------------------------------------

bool ACataclysmPsykerCharacter::ResolveBody(bool bIncludeAnimation)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return false;
	}

	USkeletalMesh* Body = Cast<USkeletalMesh>(FSoftObjectPath(PsykerMeshPath).TryLoad());
	if (!Body)
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("Psyker art not found at %s, so it is keeping the placeholder cylinder. This is expected anywhere "
					"but the main checkout, which alone has the PsykerEpic pack."),
			   PsykerMeshPath);
		return false;
	}

	MeshComponent->SetSkeletalMesh(Body);
	// PROVISIONAL, as the Gatekeeper's: feet at the capsule's foot, turned to face along the capsule's forward.
	MeshComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -PsykerCapsuleHalfHeight),
												  FRotator(0.0f, -90.0f, 0.0f));

	if (bIncludeAnimation)
	{
		auto Load = [](const TCHAR* Name)
		{ return Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(PsykerAnimationFolder, Name)).TryLoad()); };

		// THE PARENT'S IDLE AND WALK SLOTS, so its looping animation plays the Psyker's.
		IdleAnimation = Load(PsykerIdleName);
		JogAnimation = Load(PsykerWalkName);
		MindLashAnimation = Load(MindLashClipName);
		HurledRuinAnimation = Load(HurledRuinClipName);
		PsychicEchoAnimation = Load(PsychicEchoClipName);
		PhaseChangeAnimation = Load(PhaseChangeClipName);
		AscensionAnimation = Load(AscensionClipName);
		TheFallAnimation = Load(TheFallClipName);
		HoverAnimation = Load(HoverClipName);
		DiveAnimation = Load(DiveClipName);
		MindRainAnimation = Load(MindRainClipName);
		DeathAnimations.Reset();
		DeathAnimations.Add(Load(PsykerDeathClipName));
		// NONE OF THE GATEKEEPER'S CLIPS: it plays none of its attacks.
		CleaveAnimation = nullptr;
		SoulfallAnimation = nullptr;
		CallAnimation = nullptr;
		UltimateAnimation = nullptr;

		LoadHitReactionClips();
		UCataclysmCreatureAnimInstance::UseOn(MeshComponent);

		if (!IdleAnimation || !JogAnimation || !MindLashAnimation || !HurledRuinAnimation || !PsychicEchoAnimation)
		{
			UE_LOG(LogCataclysm, Warning,
				   TEXT("Psyker animations missing: idle %s, walk %s, Mind Lash %s, Hurled Ruin %s, Psychic Echo %s."),
				   IdleAnimation ? TEXT("found") : TEXT("MISSING"), JogAnimation ? TEXT("found") : TEXT("MISSING"),
				   MindLashAnimation ? TEXT("found") : TEXT("MISSING"),
				   HurledRuinAnimation ? TEXT("found") : TEXT("MISSING"),
				   PsychicEchoAnimation ? TEXT("found") : TEXT("MISSING"));
		}
	}

	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("Psyker is wearing %s."), PsykerMeshPath);
	return true;
}
