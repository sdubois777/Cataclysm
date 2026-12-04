// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPsykerCharacter.h"
#include "Cataclysm.h"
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

// WHAT ITS ATTACKS ARE, AS GAMEPLAY TAGS, in the words the Gatekeeper's use: a cone at its feet, a thrown shot, and
// ground that erupts.
const TCHAR* ACataclysmPsykerCharacter::MindLashTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");
const TCHAR* ACataclysmPsykerCharacter::HurledRuinTags = TEXT("Type.Projectile, Type.Ranged");
const TCHAR* ACataclysmPsykerCharacter::PsychicEchoTags = TEXT("Type.AOE, Type.Ranged");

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

	// A CLIP THAT WAITS TO START, so its strike arrives as its wind-up ends; dropped if the wind-up was cancelled.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (PsykerPendingClip != INDEX_NONE)
	{
		const bool bStillWindingUp = Brain && Brain->WindingUpAbility == PsykerPendingClip;
		const float Elapsed = static_cast<float>(World->GetTimeSeconds()) - PsykerWindUpBeganAtSeconds;
		const bool bLash = PsykerPendingClip == MindLashAbility;
		if (!bStillWindingUp)
		{
			PsykerPendingClip = INDEX_NONE;
		}
		else if (Elapsed + UE_KINDA_SMALL_NUMBER >= (bLash ? MindLashDelaySeconds() : HurledRuinDelaySeconds()))
		{
			PsykerPendingClip = INDEX_NONE;
			PlayOneShotAtRate(bLash ? MindLashAnimation.Get() : HurledRuinAnimation.Get(),
							  bLash ? MindLashPlayRate() : HurledRuinPlayRate());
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

	const FVector Middle = GetActorLocation();
	const float FeetZ = Middle.Z - (GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f);
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	int32 Raised = 0;
	for (int32 Index = 0; Index < SoulAnchorCount; ++Index)
	{
		// A THIRD OF THE WAY ROUND FROM EACH OTHER, starting to its right, on the floor it stands on; moved onto the
		// navigation mesh where there is one, so an anchor is never inside a wall.
		const float Angle = FMath::DegreesToRadians(90.0f + 360.0f * Index / SoulAnchorCount);
		FVector Where = FVector(Middle.X + SoulAnchorRingRadiusCm * FMath::Cos(Angle),
								Middle.Y + SoulAnchorRingRadiusCm * FMath::Sin(Angle), FeetZ);
		FNavLocation OnTheMesh;
		if (Navigation && Navigation->ProjectPointToNavigation(Where, OnTheMesh, FVector(400.0f, 400.0f, 300.0f)))
		{
			Where = OnTheMesh.Location;
		}

		ACataclysmSoulAnchorCharacter* Anchor = World->SpawnActor<ACataclysmSoulAnchorCharacter>(
			ACataclysmSoulAnchorCharacter::StaticClass(), FVector(Where.X, Where.Y, Where.Z + 30000.0f),
			FRotator::ZeroRotator, Spawn);
		if (!Anchor)
		{
			continue;
		}
		const float HalfHeight =
			Anchor->GetCapsuleComponent() ? Anchor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
		Anchor->SetActorLocation(FVector(Where.X, Where.Y, Where.Z + HalfHeight));
		Anchor->SetGenericTeamId(GetGenericTeamId());
		Anchor->SetHealth(MaxHealth * SoulAnchorHealthFraction);
		Anchor->SetRarityStep(0);
		// IT PAYS NOTHING: it is a part of the boss's fight, not a creature of the floor.
		Anchor->bDiesUnpaid = true;
		// NOT SAVED, as a floor source a rule raises is not (`CataclysmSaveGather.cpp`): a reloaded Psyker raises its own.
		Anchor->bRaisedByARule = true;
		SoulAnchors.Add(Anchor);
		++Raised;
	}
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

float ACataclysmPsykerCharacter::DamageTakenShareFromItsOwnMechanics() const
{
	// MULTIPLIED, NEVER ADDED: with every anchor standing during a phase change it takes 0.25 x 0.1 of a blow.
	return Super::DamageTakenShareFromItsOwnMechanics() * SoulAnchorsDamageTakenShare();
}

void ACataclysmPsykerCharacter::SpanSoulAnchorTethers()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	SoulAnchorTethers.SetNum(SoulAnchors.Num());
	for (int32 Index = 0; Index < SoulAnchors.Num(); ++Index)
	{
		const ACataclysmEnemyCharacter* Anchor = SoulAnchors[Index].Get();
		ACataclysmDeviceWire* Tether = SoulAnchorTethers[Index].Get();
		const bool bStands = Anchor && !UCataclysmSkillEffects::IsDead(Anchor);
		if (!bStands)
		{
			// A BROKEN ANCHOR'S TETHER GOES WITH IT, so the tethers still drawn are the anchors still standing.
			if (Tether)
			{
				Tether->Destroy();
				SoulAnchorTethers[Index] = nullptr;
			}
			continue;
		}
		if (Tether)
		{
			Tether->Span(GetActorLocation(), Anchor->GetActorLocation());
		}
		else
		{
			SoulAnchorTethers[Index] =
				ACataclysmDeviceWire::Stretch(World, this, GetActorLocation(), Anchor->GetActorLocation());
		}
	}
}

// --------------------------------------------------------------------------
// Its attacks
// --------------------------------------------------------------------------

TArray<FCataclysmEnemyAbility> ACataclysmPsykerCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Echo;
	Echo.Name = TEXT("Psychic Echo");
	Echo.Phase = 1;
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
	Ruin.Phase = 1;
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
	Lash.Phase = 1;
	Lash.MinRangeCm = 0.0f;
	Lash.MaxRangeCm = MindLashRadiusCm;
	Lash.CooldownSeconds = 0.0f;
	Lash.WindUpSeconds = MindLashWindUpSeconds;
	Lash.Shape = ECataclysmSkillShape::Strike;
	Lash.bArcsOntoItsTarget = false;
	Lash.MarkerRadiusCm = MindLashRadiusCm;
	Lash.ConeAngleDegrees = MindLashAngleDegrees;
	Lash.bIsBasicAttack = true;

	return {Echo, Ruin, Lash};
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

void ACataclysmPsykerCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor*)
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
