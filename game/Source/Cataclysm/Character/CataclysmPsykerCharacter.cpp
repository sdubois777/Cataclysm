// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPsykerCharacter.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDamageTakenMultiplier.h"
#include "AbilitySystem/CataclysmDeviceWire.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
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
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsychicConduitCharacter.h"
#include "Character/CataclysmPsykerBodyCharacter.h"
#include "Character/CataclysmSoulAnchorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmBreakablePillar.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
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
// THE FINALE'S, from the proposal's table (P3): Dodge then Jump for Mirror Split's bodies, Attack5 for Psychic Collapse.
// Provisional, as every clip.
const TCHAR* ACataclysmPsykerCharacter::MirrorSplitDodgeClipName = TEXT("Anim_PsykerEpic_Dodge");
const TCHAR* ACataclysmPsykerCharacter::MirrorSplitJumpClipName = TEXT("Anim_PsykerEpic_Jump");
const TCHAR* ACataclysmPsykerCharacter::PsychicCollapseClipName = TEXT("Anim_PsykerEpic_Attack5");

// WHAT ITS ATTACKS ARE, AS GAMEPLAY TAGS, in the words the Gatekeeper's use: a cone at its feet, a thrown shot, and
// ground that erupts.
const TCHAR* ACataclysmPsykerCharacter::MindLashTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");
const TCHAR* ACataclysmPsykerCharacter::HurledRuinTags = TEXT("Type.Projectile, Type.Ranged");
// THE ECHO, THE RAIN AND THE NOVA ARE AREAS, SO THEY ARE NOT EVADED. The owner, 2026-12-10: "if they're aoes then no".
// `UCataclysmSkillEffects::IsAreaDamage` counts only `Type.AOE.PointBlank` and `Type.AOE.Aura`, so `Type.AOE` alone,
// which these three carried until then, let a player with evasion evade them.
const TCHAR* ACataclysmPsykerCharacter::PsychicEchoTags = TEXT("Type.AOE.PointBlank, Type.Ranged");
const TCHAR* ACataclysmPsykerCharacter::MindRainTags = TEXT("Type.AOE.PointBlank, Type.Ranged");
// A RING AT ITS FEET, in the words of Soul Harvest's, the ring at a boss's weight it is measured against.
const TCHAR* ACataclysmPsykerCharacter::PsychicCollapseTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");
// AN AREA FROM AFAR, as Mind Rain's: it is cast from the room's middle at the whole room.
const TCHAR* ACataclysmPsykerCharacter::PsychicNovaTags = TEXT("Type.AOE.PointBlank, Type.Ranged");
// ITS STEADY DAMAGE (2026-12-05): a flat bolt, as Hurled Ruin's block is; an area at its feet; and a pillar's flat
// shot, a projectile since the coordinating session's ruling of that day.
const TCHAR* ACataclysmPsykerCharacter::PsychicBoltTags = TEXT("Type.Projectile, Type.Ranged");
const TCHAR* ACataclysmPsykerCharacter::PsychicPressureTags = TEXT("Type.AOE.PointBlank");
const TCHAR* ACataclysmPsykerCharacter::PillarShotTags = TEXT("Type.Projectile, Type.Ranged");
const TCHAR* ACataclysmPsykerCharacter::PsychicPressureRingColourHex = TEXT("9B30FF");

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

void ACataclysmPsykerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// ONLY A PSYKER DESTROYED IN PLAY sweeps the world for what it drew; a world being torn down takes those with it.
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		TakeAwayWhatItDrew();
	}
	else
	{
		ClearPressureRing();
	}
	Super::EndPlay(EndPlayReason);
}

void ACataclysmPsykerCharacter::HandleDeath()
{
	// A JUMP IT DIES IN ends on the floor under it. BEFORE Super, because landing sets it walking and Super's
	// `DisableMovement` must be the last word on a corpse's movement.
	StopTheJump();
	Super::HandleDeath();
	// ONLY IF IT DIED: Super refuses a creature that is nobody's target.
	if (UCataclysmSkillEffects::IsDead(this))
	{
		TakeAwayWhatItDrew();
	}
}

void ACataclysmPsykerCharacter::TakeAwayWhatItDrew()
{
	ClearPressureRing();
	DropAbandonedMarkers();
	// THE RAIN STILL TO BE PLACED is not placed.
	MindRainCirclesToPlace = 0;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (TActorIterator<ACataclysmTelegraphMarker> It(World); It; ++It)
	{
		// EXCEPT THE WARNING OF A STRIKE ALREADY UNDER WAY: a thrown block still lands, so its circle stays.
		if (It->GetOwner() == this && !MarkersOfAStrikeThatCame.Contains(TWeakObjectPtr<ACataclysmTelegraphMarker>(*It)))
		{
			It->Dismiss();
		}
	}
	for (TActorIterator<ACataclysmDeviceWire> It(World); It; ++It)
	{
		if (It->GetOwner() == this && !It->IsActorBeingDestroyed())
		{
			It->Destroy();
		}
	}
}

void ACataclysmPsykerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UWorld* World = GetWorld();
	if (!World || UCataclysmSkillEffects::IsDead(this))
	{
		// NOT REACHED AT A DEATH, which switches the Tick off; `HandleDeath` does this there (issue #3199). Kept for a
		// world with none.
		StopTheJump();
		TakeAwayWhatItDrew();
		return;
	}

	// NOTHING OF ITS OWN WHILE IT WAITS FOR THE PLAYER'S FIRST ACTION (`bWaitsForThePlayersFirstAction`): its Psychic
	// Nova's clock does not start and its Soul Anchors are not raised until the player acts. The project owner, 2026-12-11.
	if (bWaitsForThePlayersFirstAction)
	{
		return;
	}

	// THE MIDDLE OF ITS FIGHT, where it stands the first time it has a maximum health: Mirror Split's circle is centred
	// here and its bodies join here.
	if (!bHasFightCentre)
	{
		const UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this);
		const float MaxHealth =
			Mine ? Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
		if (MaxHealth > 0.0f)
		{
			FightCentre = GetActorLocation();
			bHasFightCentre = true;
			// THE FIRST PSYCHIC NOVA 20 SECONDS INTO THE FIGHT, and every 20 after (`PsychicNovaIntervalSeconds`).
			NextPsychicNovaAtSeconds = static_cast<float>(World->GetTimeSeconds()) + PsychicNovaIntervalSeconds;
			// A FIGHT LOADED PAST PHASE 1 RAISES NO ANCHORS: they are phase 1's, and its health is already past them.
			bSoulAnchorsPassedOver = Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
				<= MaxHealth * PsykerSecondPhaseHealthFraction;
		}
	}

	// ITS ROOM, FOUND ONCE: the middle a Psychic Nova is cast from, and whose pillars shelter from it.
	if (!bHasNovaRoom)
	{
		bHasNovaRoom = FindItsRoom(NovaRoomCentre, NovaWallRadiusCm);
	}

	// MIRROR SPLIT, AT 20% IN PHASE 3. Asked here rather than as a blow lands, so a load's write of its health is
	// finished before anything is spawned, and so a fight loaded at or below 20% splits too (the coordinating session's
	// judgement, 2026-12-04).
	if (ShouldSplit())
	{
		BeginMirrorSplit();
	}
	if (IsSplitApart())
	{
		StepMirrorSplit(static_cast<float>(World->GetTimeSeconds()));
		ClearPressureRing();
		return;
	}

	// THE ANCHORS RISE THE FIRST TIME IT HAS A MAXIMUM HEALTH, which a spawner sets after `BeginPlay`, so their health
	// can be a share of it; not for a fight loaded past phase 1.
	if (SoulAnchorsRaised == 0 && !bSoulAnchorsPassedOver)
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
		// AND ITS BODY INSIDE ITS ROOM'S WALL while it flies, whatever moved it.
		if (bHasNovaRoom && GetCapsuleComponent())
		{
			const FVector Inside = KeptInsideTheWall(GetActorLocation(), NovaRoomCentre, NovaWallRadiusCm,
													 GetCapsuleComponent()->GetScaledCapsuleRadius());
			if (!Inside.Equals(GetActorLocation(), 0.1))
			{
				SetActorLocation(Inside);
			}
		}
	}

	StepTheJump(static_cast<float>(World->GetTimeSeconds()));
	PlayThePendingClip();
	DropAbandonedMarkers();
	RedrawNovaDangerArea(static_cast<float>(World->GetTimeSeconds()));
	StepTheRain(static_cast<float>(World->GetTimeSeconds()));

	// ITS STEADY DAMAGE: Psychic Pressure once a second, inside the ring drawn at its edge, and a shot from each
	// pillar still standing every `PillarShotIntervalSeconds`.
	SpanPressureRing();
	StepSteadyDamage(static_cast<float>(World->GetTimeSeconds()));
	StepPillarShots(static_cast<float>(World->GetTimeSeconds()));

	// ITS TARGET'S PATH, sampled while it has one.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr;
	const float Now = static_cast<float>(World->GetTimeSeconds());
	// THE PLAYER'S SPEED AND SHIELD, once, the first time it takes a player.
	if (!bSaidTheFightStart && Cast<ACataclysmPlayerCharacter>(Target))
	{
		bSaidTheFightStart = true;
		UE_LOG(LogCataclysm, Display, TEXT("%s"), *FightStartLine(Target));
	}
	if (Target && (LastPathSampleSeconds < 0.0f || Now - LastPathSampleSeconds >= PsychicEchoSampleSeconds))
	{
		LastPathSampleSeconds = Now;
		RememberPathPoint(Target->GetActorLocation(), Now);
	}
}

FString ACataclysmPsykerCharacter::FightStartLine(const AActor* Player)
{
	const ACharacter* Character = Cast<ACharacter>(Player);
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Player);
	auto Read = [Its](const FGameplayAttribute& Attribute) { return Its ? Its->GetNumericAttribute(Attribute) : 0.0f; };
	return FString::Printf(
		TEXT("PSYKER FIGHT START: %s moves at %.0f cm/s; energy shield %.0f of %.0f; health %.0f of %.0f"),
		*GetNameSafe(Player), Movement ? Movement->MaxWalkSpeed : 0.0f,
		Read(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute()),
		Read(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute()),
		Read(UCataclysmVitalAttributeSet::GetHealthAttribute()), Read(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
}

void ACataclysmPsykerCharacter::PlayThePendingClip()
{
	// A CLIP THAT WAITS TO START, so its strike arrives as its wind-up ends; dropped if the wind-up was cancelled.
	const UWorld* World = GetWorld();
	if (PsykerPendingClip == INDEX_NONE || !World)
	{
		return;
	}
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const bool bStillWindingUp = Brain && Brain->WindingUpAbility == PsykerPendingClip;
	const float Elapsed = static_cast<float>(World->GetTimeSeconds()) - PsykerWindUpBeganAtSeconds;
	const bool bLash = PsykerPendingClip == MindLashAbility;
	const bool bDive = PsykerPendingClip == DiveAbility;
	const bool bCollapse = PsykerPendingClip == PsychicCollapseAbility;
	const bool bNova = PsykerPendingClip == PsychicNovaAbility;
	const float CollapseWindUp = PsychicCollapseWindUpFor(BodiesKilledAtTheJoin);
	// PSYCHIC NOVA'S CLIP AS IT LANDS: Attack5, Psychic Collapse's, slowed so its strike comes as the channel ends.
	const float Delay = bNova
		? PsychicNovaJumpSeconds
			+ StrikeAlignedDelaySeconds(PsychicCollapseStrikeSeconds, PsychicNovaChannelSeconds, MinimumPlayRate,
										MaximumPlayRate)
		: bCollapse
		? StrikeAlignedDelaySeconds(PsychicCollapseStrikeSeconds, CollapseWindUp, MinimumPlayRate, MaximumPlayRate)
		: bDive ? DiveDelaySecondsFor(DiveLaneLengthCm) : bLash ? MindLashDelaySeconds() : HurledRuinDelaySeconds();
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
		else if (bNova)
		{
			PlayOneShotAtRate(PsychicCollapseAnimation.Get(),
							  StrikeAlignedPlayRate(PsychicCollapseStrikeSeconds, PsychicNovaChannelSeconds,
													MinimumPlayRate, MaximumPlayRate));
		}
		else if (bCollapse)
		{
			PlayOneShotAtRate(PsychicCollapseAnimation.Get(),
							  StrikeAlignedPlayRate(PsychicCollapseStrikeSeconds, CollapseWindUp, MinimumPlayRate,
													MaximumPlayRate));
		}
		else
		{
			PlayOneShotAtRate(bLash ? MindLashAnimation.Get() : HurledRuinAnimation.Get(),
							  bLash ? MindLashPlayRate() : HurledRuinPlayRate());
		}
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

bool ACataclysmPsykerCharacter::TakesNoHostileAction() const
{
	return IsSplitApart() || Super::TakesNoHostileAction();
}

bool ACataclysmPsykerCharacter::IsNeverATarget() const
{
	return IsSplitApart() || Super::IsNeverATarget();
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
		// THE SAME HEIGHT IN THE WORLD AT EVERY SIZE: a child's offset is scaled by its actor's.
		Relative.Z += PsykerHoverHeightCm / FMath::Max(static_cast<float>(GetActorScale3D().Z), UE_KINDA_SMALL_NUMBER);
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
	// HOW HIGH IT REACHED, MEASURED: the rise above is one step, so it has reached its hover now.
	UE_LOG(LogCataclysm, Log, TEXT("%s"), *HoverLine(this, FeetAboveTheFloorCm()));
	return true;
}

float ACataclysmPsykerCharacter::FeetAboveTheFloorCm() const
{
	const USkeletalMeshComponent* MeshComponent = GetMesh();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!MeshComponent || !Capsule)
	{
		return 0.0f;
	}
	// ITS MESH'S ORIGIN IS ITS FEET (`ResolveBody` stands it a half height down), and the capsule's bottom is the floor.
	const double Floor = Capsule->GetComponentLocation().Z - Capsule->GetScaledCapsuleHalfHeight();
	return static_cast<float>(MeshComponent->GetComponentLocation().Z - Floor);
}

FString ACataclysmPsykerCharacter::HoverLine(const AActor* Psyker, float FeetAboveTheFloorCm)
{
	const FVector Where = Psyker ? Psyker->GetActorLocation() : FVector::ZeroVector;
	return FString::Printf(TEXT("PSYKER reached its hover: %s's feet %.0f cm above the floor (designed %.0f) at X=%.0f "
								"Y=%.0f"),
						   *GetNameSafe(Psyker), FeetAboveTheFloorCm, PsykerHoverHeightCm, Where.X, Where.Y);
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

void ACataclysmPsykerCharacter::MarkTheRain(const AActor* Target, float NowSeconds)
{
	// A NEW RAIN: what is left of an old one still bursts where it was drawn, and nothing more of it is placed.
	MindRainTarget = Target;
	MindRainCirclesPlaced = 0;
	MindRainCirclesBurst = 0;
	PlaceRainCircle(Target ? Target->GetActorLocation() : GetActorLocation(), NowSeconds);
	MindRainCirclesToPlace = MindRainCircleCount - 1;
	MindRainNextPlaceAtSeconds = NowSeconds + MindRainSpacingSeconds;
}

void ACataclysmPsykerCharacter::PlaceRainCircle(const FVector& Centre, float NowSeconds)
{
	ACataclysmTelegraphMarker::ShowCircle(this, Centre, MindRainRadiusCm, MindRainWindUpSeconds);
	MindRainCircles.Add(Centre);
	MindRainBurstAtSeconds.Add(NowSeconds + MindRainWindUpSeconds);
	++MindRainCirclesPlaced;
}

void ACataclysmPsykerCharacter::StepTheRain(float NowSeconds)
{
	// THE CIRCLES STILL TO COME, each where its target stands as it is placed. A target gone or dead ends the placing:
	// the circles already drawn still burst, since a marked place must be struck.
	while (MindRainCirclesToPlace > 0 && NowSeconds + UE_KINDA_SMALL_NUMBER >= MindRainNextPlaceAtSeconds)
	{
		const AActor* Target = MindRainTarget.Get();
		if (!IsValid(Target) || UCataclysmSkillEffects::IsDead(Target) || UCataclysmSkillEffects::IsDead(this))
		{
			MindRainCirclesToPlace = 0;
			break;
		}
		PlaceRainCircle(Target->GetActorLocation(), MindRainNextPlaceAtSeconds);
		--MindRainCirclesToPlace;
		MindRainNextPlaceAtSeconds += MindRainSpacingSeconds;
	}

	// AND EACH CIRCLE WHOSE WARNING HAS RUN OUT BURSTS, once.
	for (int32 Index = 0; Index < MindRainCircles.Num();)
	{
		if (NowSeconds + UE_KINDA_SMALL_NUMBER >= MindRainBurstAtSeconds[Index])
		{
			const FVector Centre = MindRainCircles[Index];
			MindRainCircles.RemoveAt(Index);
			MindRainBurstAtSeconds.RemoveAt(Index);
			BurstRainCircle(Centre);
			++MindRainCirclesBurst;
		}
		else
		{
			++Index;
		}
	}
}

void ACataclysmPsykerCharacter::BurstRainCircle(const FVector& Centre)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// EACH CIRCLE STRIKES EACH ENEMY IN IT ONCE: two circles over one place strike it twice, for standing still.
	const FGameplayTagContainer RainTags = UCataclysmSkillShapes::TagsFromCell(MindRainTags);
	for (AActor* Caught : UCataclysmTargeting::FindEnemiesInSphere(World, this, Centre, MindRainRadiusCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, Caught, MindRainDamagePercent, RainTags);
	}
}

float ACataclysmPsykerCharacter::DiveDelaySeconds()
{
	return DiveDelaySecondsFor(DiveLengthCm);
}

float ACataclysmPsykerCharacter::DiveDelaySecondsFor(float LaneLengthCm)
{
	// ITS LOWEST POINT IN THE MIDDLE OF THE DIVE: the wind-up, then half the run, less the clip's time to its lowest.
	return FMath::Max(0.0f, DiveWindUpSeconds + 0.5f * FMath::Max(0.0f, LaneLengthCm) / DiveSpeedCmPerSecond
							   - DiveLowestPointSeconds);
}

float ACataclysmPsykerCharacter::HoverRiseInTheWorldCm() const
{
	const USkeletalMeshComponent* MeshComponent = GetMesh();
	return MeshComponent && bAirborne
		? static_cast<float>((MeshComponent->GetRelativeLocation().Z - GroundMeshZ) * GetActorScale3D().Z)
		: 0.0f;
}

FVector ACataclysmPsykerCharacter::KeptInsideTheWall(const FVector& Where, const FVector& RoomCentre,
													 float WallRadiusCm, float BodyRadiusCm)
{
	const float Reach = FMath::Max(0.0f, WallRadiusCm - BodyRadiusCm);
	const FVector2D Out(Where.X - RoomCentre.X, Where.Y - RoomCentre.Y);
	if (Out.Size() <= Reach)
	{
		return Where;
	}
	const FVector2D In = Out.GetSafeNormal() * Reach;
	return FVector(RoomCentre.X + In.X, RoomCentre.Y + In.Y, Where.Z);
}

FVector ACataclysmPsykerCharacter::DiveLaneEndFor(const FVector& Start, const FVector& Facing, bool bHasRoom,
												  const FVector& RoomCentre, float WallRadiusCm, float BodyRadiusCm)
{
	FVector Along(Facing.X, Facing.Y, 0.0f);
	Along = Along.GetSafeNormal();
	if (Along.IsNearlyZero())
	{
		Along = FVector::ForwardVector;
	}

	// TO THE WALL, LESS ITS BODY: where the line from `Start` meets the circle of the wall's radius less its capsule, at
	// its size. Solved in the floor's plane: |Start + t Along - Centre| = Reach, the larger root.
	const float Reach = WallRadiusCm - BodyRadiusCm;
	if (bHasRoom && Reach > 0.0f)
	{
		const FVector2D From(Start.X - RoomCentre.X, Start.Y - RoomCentre.Y);
		const float B = From.X * Along.X + From.Y * Along.Y;
		const float CTerm = From.SizeSquared() - Reach * Reach;
		const float Discriminant = B * B - CTerm;
		if (CTerm < 0.0f && Discriminant >= 0.0f)
		{
			const float Run = -B + FMath::Sqrt(Discriminant);
			return Start + Along * Run;
		}
	}
	return Start + Along * DiveLengthCm;
}

bool ACataclysmPsykerCharacter::FindItsRoom(FVector& OutCentre, float& OutWallRadiusCm) const
{
	if (const UWorld* World = GetWorld())
	{
		for (TActorIterator<ACataclysmDungeonFloor> It(World); It; ++It)
		{
			if (IsValid(*It) && It->IsRoundRoom())
			{
				// ITS CENTRE IS THE FLOOR ACTOR'S LOCATION, at the floor's top (`RoundRoomWallRadiusCm`).
				OutCentre = It->GetActorLocation();
				OutWallRadiusCm = ACataclysmDungeonFloor::RoundRoomWallRadiusCm;
				return true;
			}
		}
	}
	return false;
}

// --------------------------------------------------------------------------
// Mirror Split and Psychic Collapse
// --------------------------------------------------------------------------

namespace CataclysmPsykerSplit
{
	float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Actor);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
							 : 0.0f;
	}

	/** Who dealt `Body` its last blow: whoever killed it, once it is dead. */
	AActor* KillerOf(const AActor* Body)
	{
		const UCataclysmAbilitySystemComponent* AbilitySystem =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Body));
		AActor* Attacker = AbilitySystem ? AbilitySystem->GetLastBlow().Attacker.Get() : nullptr;
		return IsValid(Attacker) ? Attacker : nullptr;
	}
}

bool ACataclysmPsykerCharacter::ShouldSplit() const
{
	if (MirrorSplit != EMirrorSplit::NotYet || bAirborne || CurrentPhase() < 3 || UCataclysmSkillEffects::IsDead(this))
	{
		return false;
	}
	const UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this);
	const float MaxHealth =
		Mine ? Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
	const float Health = CataclysmPsykerSplit::HealthOf(this);
	return MaxHealth > 0.0f && Health > 0.0f && Health <= MaxHealth * MirrorSplitHealthFraction;
}

TArray<FVector> ACataclysmPsykerCharacter::MirrorSplitLandingPoints(const FVector& Centre, const FVector& Player) const
{
	TArray<FVector> Points;
	const UWorld* World = GetWorld();

	// TURNED SO THE PLAYER IS HALF WAY BETWEEN TWO POINTS, so the nearest is 13 m x sin 60 degrees, 11.3 m, from them
	// wherever they stand: the proposal's "no point is within 6 m of the player" always holds.
	const FVector Away(Player.X - Centre.X, Player.Y - Centre.Y, 0.0f);
	const float PlayerDegrees = Away.SizeSquared2D() > 1.0f ? FMath::RadiansToDegrees(FMath::Atan2(Away.Y, Away.X)) : 0.0f;
	const float HalfGapDegrees = 180.0f / MirrorSplitBodyCount;

	const float BodyRadiusCm = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleRadius() : PsykerCapsuleRadius;
	const float HalfHeightCm =
		GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : PsykerCapsuleHalfHeight;
	const UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CataclysmPsykerSplit), /*bInTraceComplex=*/false, this);
	constexpr float StepCm = 25.0f;

	for (int32 Index = 0; Index < MirrorSplitBodyCount; ++Index)
	{
		const float Angle = FMath::DegreesToRadians(PlayerDegrees + HalfGapDegrees + 360.0f * Index / MirrorSplitBodyCount);
		FVector Out(Centre.X + MirrorSplitCircleRadiusCm * FMath::Cos(Angle),
					Centre.Y + MirrorSplitCircleRadiusCm * FMath::Sin(Angle), Centre.Z);

		// OFF A PILLAR OR A WALL IT WOULD LAND IN, toward the middle until a body fits: "a point that falls on a pillar
		// or a wall moves to the nearest open floor". The bodies jump, so what lies between does not matter, only where
		// they land: unlike the anchors' ring, the line out is not swept. A WorldStatic object only, so no body moves it.
		if (World)
		{
			const FVector Inward = FVector(Centre.X - Out.X, Centre.Y - Out.Y, 0.0f).GetSafeNormal() * StepCm;
			for (int32 Step = 0; Step * StepCm < MirrorSplitCircleRadiusCm
				 && World->OverlapAnyTestByObjectType(Out, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
													  FCollisionShape::MakeSphere(BodyRadiusCm), Params);
				 ++Step)
			{
				Out += Inward;
			}
		}

		// AND ONTO THE NAVIGATION MESH WHERE THERE IS ONE, which in a dungeon also brings a point past a small room's wall
		// back inside it.
		FNavLocation OnTheMesh;
		if (Navigation && Navigation->ProjectPointToNavigation(FVector(Out.X, Out.Y, Out.Z - HalfHeightCm), OnTheMesh,
																 FVector(400.0f, 400.0f, 300.0f)))
		{
			Out = FVector(OnTheMesh.Location.X, OnTheMesh.Location.Y, OnTheMesh.Location.Z + HalfHeightCm);
		}
		Points.Add(Out);
	}
	return Points;
}

void ACataclysmPsykerCharacter::HideWhileSplit(bool bHide)
{
	// HIDDEN, WITH NO BODY AND NO MOVEMENT: nothing walks into it, it does not fall through a floor it no longer touches,
	// and the overhead bar, which skips a hidden creature, is not drawn. The boss bar still reads it, and shows its
	// bodies' health, which it holds.
	SetActorHiddenInGame(bHide);
	SetActorEnableCollision(!bHide);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		if (bHide)
		{
			Movement->StopMovementImmediately();
			Movement->DisableMovement();
		}
		else
		{
			Movement->SetMovementMode(MOVE_Walking);
		}
	}
}

bool ACataclysmPsykerCharacter::BeginMirrorSplit()
{
	UWorld* World = GetWorld();
	UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this);
	if (!World || !Mine || MirrorSplit != EMirrorSplit::NotYet || UCataclysmSkillEffects::IsDead(this))
	{
		return false;
	}
	const float MaxHealth = Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	const float Health = CataclysmPsykerSplit::HealthOf(this);
	if (MaxHealth <= 0.0f || Health <= 0.0f)
	{
		return false;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());

	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr;
	const FVector Centre = bHasFightCentre ? FightCentre : GetActorLocation();
	const TArray<FVector> Points = MirrorSplitLandingPoints(Centre, Target ? Target->GetActorLocation() : Centre);

	// IT STOPS WHAT IT WAS DOING: a hidden creature's attack would land from nowhere, and the marker of one it was
	// winding up goes with it, or it would warn of an attack that never comes.
	if (Brain)
	{
		Brain->CancelWindUp();
		Brain->StopMovement();
	}
	PsykerPendingClip = INDEX_NONE;
	if (IsCharging())
	{
		CancelCharge();
	}
	// AND A NOVA'S JUMP, so its bodies leave from the floor, and the markers of the wind-up it gave up: its frames stop
	// reading them while it is split.
	StopTheJump();
	DropAbandonedMarkers();

	const FVector From = GetActorLocation();
	const float HalfHeightCm = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	const FVector FromFeet(From.X, From.Y, From.Z - HalfHeightCm);
	HideWhileSplit(true);
	MirrorSplit = EMirrorSplit::JumpingOut;
	MirrorSplitStageBeganAtSeconds = Now;

	// "EACH HOLDING A THIRD OF ITS REMAINING HEALTH", times `MirrorSplitBodyHealthMultiplier` since the owner's sixth
	// play of 2026-12-05, so a body lives long enough to act.
	const float Share = Health / MirrorSplitBodyCount * MirrorSplitBodyHealthMultiplier;
	const float OutSeconds = MirrorSplitDodgeSeconds + MirrorSplitJumpSeconds;
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const FVector& Point : Points)
	{
		ACataclysmPsykerBodyCharacter* Body = World->SpawnActor<ACataclysmPsykerBodyCharacter>(
			ACataclysmPsykerBodyCharacter::StaticClass(), From + FVector(0.0f, 0.0f, 30000.0f), GetActorRotation(), Spawn);
		if (!Body)
		{
			continue;
		}
		Body->SetActorLocation(From);
		Body->SetGenericTeamId(GetGenericTeamId());
		Body->Whole = this;
		// IT PAYS NOTHING AND IS NOT SAVED, as the anchors: the Psyker pays when it dies, and a reloaded fight splits again
		// from the health it saved.
		Body->bDiesUnpaid = true;
		Body->bRaisedByARule = true;

		// WHATEVER THE PSYKER CARRIES, as it stands at the split (the coordinating session's ruling, 2026-12-04).
		Body->TakeTheStatsOf(*this);
		// AND, AS AN ARENA'S BOSS, IT TAKES THE PLAYER AS THE WHOLE DOES (`bIsACataclysmArenaBoss`). 2026-12-05.
		Body->bIsACataclysmArenaBoss = bIsACataclysmArenaBoss;
		Body->SetHealth(GetStartingMaxHealth() > 0.0f ? GetStartingMaxHealth() * Share / MaxHealth : Share);
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Body))
		{
			// EXACTLY THE SHARE, whatever its scale makes of the figure above, and its own bar full.
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Share);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Share);
		}

		Body->BeginJump(Point, MirrorSplitDodgeSeconds, MirrorSplitJumpSeconds, Now);
		// ITS FIRST HURLED RUIN AS IT LANDS, 0.3 SECONDS APART (`MirrorSplitFirstRuinSecondsFor`), then on its own
		// cooldown.
		Body->FirstRuinAtSeconds = Now + OutSeconds + MirrorSplitFirstRuinSecondsFor(SplitBodies.Num());

		// "A RING MARKER AT EACH LANDING POINT AND A LINE FROM THE PSYKER TO IT, FOR THE WHOLE JUMP".
		const FVector PointFeet(Point.X, Point.Y, Point.Z - HalfHeightCm);
		ACataclysmTelegraphMarker::ShowCircle(this, PointFeet, MirrorSplitLandingRingRadiusCm, OutSeconds);
		ACataclysmTelegraphMarker::ShowLine(this, FromFeet, PointFeet, MirrorSplitLandingRingRadiusCm, OutSeconds);
		SplitBodies.Add(Body);
	}
	SplitBodySeenDead.Init(false, SplitBodies.Num());

	// NOTHING COULD BE RAISED: it fights on as one, at full strength, rather than standing hidden for ever.
	if (SplitBodies.IsEmpty())
	{
		HideWhileSplit(false);
		MirrorSplit = EMirrorSplit::Joined;
		BodiesKilledAtTheJoin = 0;
		NextPsychicCollapseAtSeconds = Now;
		return false;
	}

	UE_LOG(LogCataclysm, Log, TEXT("%s split into %d bodies of %.0f health each; they join again after %.0f seconds."),
		   *GetNameSafe(this), SplitBodies.Num(), Share, MirrorSplitHoldSeconds);
	return true;
}

int32 ACataclysmPsykerCharacter::SplitBodiesStanding() const
{
	int32 Standing = 0;
	for (const TWeakObjectPtr<ACataclysmPsykerBodyCharacter>& Body : SplitBodies)
	{
		Standing += (Body.IsValid() && !UCataclysmSkillEffects::IsDead(Body.Get())) ? 1 : 0;
	}
	return Standing;
}

void ACataclysmPsykerCharacter::StepMirrorSplit(float NowSeconds)
{
	if (!IsSplitApart())
	{
		return;
	}

	// HIDDEN FOR AS LONG AS IT IS SPLIT, whatever else showed it: the game mode shows a creature it hid for being out of
	// sight when it comes back into sight.
	if (!IsHidden())
	{
		SetActorHiddenInGame(true);
	}

	// ITS BODIES' HEALTH, AND WHERE AND TO WHOM EACH FELL.
	SplitBodySeenDead.SetNum(SplitBodies.Num());
	float Sum = 0.0f;
	int32 Standing = 0;
	for (int32 Index = 0; Index < SplitBodies.Num(); ++Index)
	{
		const ACataclysmPsykerBodyCharacter* Body = SplitBodies[Index].Get();
		if (Body && !UCataclysmSkillEffects::IsDead(Body))
		{
			Sum += CataclysmPsykerSplit::HealthOf(Body);
			++Standing;
			continue;
		}
		if (!SplitBodySeenDead[Index])
		{
			SplitBodySeenDead[Index] = true;
			if (Body)
			{
				LastBodyFellAt = Body->GetActorLocation();
				LastBodyKilledBy = CataclysmPsykerSplit::KillerOf(Body);
			}
		}
	}

	// "ALL THREE KILLED: THE PSYKER DIES AND THE FINALE IS SKIPPED".
	if (Standing == 0)
	{
		DieWithItsLastBody();
		return;
	}

	// ITS HEALTH IS ITS BODIES', ON ITS OWN SCALE (`HealthFromItsBodies`), so the boss bar shows what is left of the
	// fight and stands at the split health until a body is struck.
	if (UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this))
	{
		const float Whole = HealthFromItsBodies(Sum);
		if (!FMath::IsNearlyEqual(CataclysmPsykerSplit::HealthOf(this), Whole, 0.01f))
		{
			Mine->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Whole);
		}
	}

	const float InStage = NowSeconds - MirrorSplitStageBeganAtSeconds;
	switch (MirrorSplit)
	{
	case EMirrorSplit::JumpingOut:
		// "OR AT ONCE WHEN ONLY ONE BODY IS LEFT", even before they have landed.
		if (Standing <= 1 && SplitBodies.Num() > 1)
		{
			BeginTheJoin(NowSeconds);
		}
		else if (InStage + UE_KINDA_SMALL_NUMBER >= MirrorSplitDodgeSeconds + MirrorSplitJumpSeconds)
		{
			// LANDED: "After 20 seconds (counted from the landing)".
			MirrorSplit = EMirrorSplit::Holding;
			MirrorSplitStageBeganAtSeconds = NowSeconds;
		}
		return;
	case EMirrorSplit::Holding:
		if (Standing <= 1 || InStage + UE_KINDA_SMALL_NUMBER >= MirrorSplitHoldSeconds)
		{
			BeginTheJoin(NowSeconds);
		}
		return;
	case EMirrorSplit::Joining:
		if (InStage + UE_KINDA_SMALL_NUMBER >= MirrorSplitJumpSeconds)
		{
			FinishTheJoin(NowSeconds);
		}
		return;
	default:
		return;
	}
}

void ACataclysmPsykerCharacter::BeginTheJoin(float NowSeconds)
{
	// "THE BODIES STILL STANDING JUMP BACK TO THE MIDDLE OF THE ROOM AND JOIN". A body killed on the way still counts.
	MirrorSplit = EMirrorSplit::Joining;
	MirrorSplitStageBeganAtSeconds = NowSeconds;
	const FVector Middle = bHasFightCentre ? FightCentre : GetActorLocation();
	for (const TWeakObjectPtr<ACataclysmPsykerBodyCharacter>& Body : SplitBodies)
	{
		if (Body.IsValid() && !UCataclysmSkillEffects::IsDead(Body.Get()))
		{
			Body->BeginJump(Middle, /*WaitSeconds=*/0.0f, MirrorSplitJumpSeconds, NowSeconds);
		}
	}
}

void ACataclysmPsykerCharacter::FinishTheJoin(float NowSeconds)
{
	// "THEIR REMAINING HEALTH IS ADDED BACK INTO ONE PSYKER", on its own scale (`HealthFromItsBodies`), and the kills
	// are counted for the finale.
	float Sum = 0.0f;
	int32 Standing = 0;
	for (const TWeakObjectPtr<ACataclysmPsykerBodyCharacter>& Body : SplitBodies)
	{
		if (Body.IsValid() && !UCataclysmSkillEffects::IsDead(Body.Get()))
		{
			Sum += CataclysmPsykerSplit::HealthOf(Body.Get());
			++Standing;
			Body->Destroy();
		}
	}
	BodiesKilledAtTheJoin = SplitBodies.Num() - Standing;

	SetActorLocation(bHasFightCentre ? FightCentre : GetActorLocation());
	HideWhileSplit(false);
	const float Whole = HealthFromItsBodies(Sum);
	if (UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this))
	{
		Mine->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Whole);
	}
	MirrorSplit = EMirrorSplit::Joined;
	// "CAST AS THE BODIES JOIN AND EVERY 20 SECONDS AFTER".
	NextPsychicCollapseAtSeconds = NowSeconds;

	UE_LOG(LogCataclysm, Log, TEXT("%s joined again with %.0f health, its bodies' %.0f left over %.1f; %d of its %d "
								   "bodies were killed, so Psychic Collapse is %.1f m at %.0f%%, wound up for %.1f s."),
		   *GetNameSafe(this), Whole, Sum, MirrorSplitBodyHealthMultiplier, BodiesKilledAtTheJoin, SplitBodies.Num(),
		   PsychicCollapseRadiusCm / 100.0f, PsychicCollapseDamagePercentFor(BodiesKilledAtTheJoin),
		   PsychicCollapseWindUpFor(BodiesKilledAtTheJoin));
}

void ACataclysmPsykerCharacter::DieWithItsLastBody()
{
	// "ITS HEALTH WAS THE THREE BODIES' HEALTH": none is left, so it dies, where the last fell, by the hand that felled
	// it, so its death pays and opens the stairs as any other.
	MirrorSplit = EMirrorSplit::AllKilled;
	BodiesKilledAtTheJoin = SplitBodies.Num();
	if (!LastBodyFellAt.IsZero())
	{
		SetActorLocation(LastBodyFellAt);
	}
	HideWhileSplit(false);

	// EVEN IF IT IS IMMUNE TO THAT HAND: a player wearing "Enemies that have been alive for more than 15 seconds become
	// immune to your damage until you disengage for 3 seconds" is still in the combat that began on the Psyker, and the
	// death the split owes is not that player's damage (the coordinating session's judgement, 2026-12-05).
	AActor* Killer = LastBodyKilledBy.Get();
	const float Health = CataclysmPsykerSplit::HealthOf(this);
	UCataclysmSkillEffects::ReduceHealthDirectly(IsValid(Killer) ? Killer : this, this, FMath::Max(Health, 1.0f),
												 /*bEvenIfImmune=*/true);
	UE_LOG(LogCataclysm, Log, TEXT("%s died: every one of its %d bodies was killed, so there is no finale."),
		   *GetNameSafe(this), SplitBodies.Num());
}

float ACataclysmPsykerCharacter::PsychicCollapseDamagePercentFor(int32 Killed)
{
	return Killed <= 0 ? PsychicCollapseDamagePercentNoneKilled
		: Killed == 1	? PsychicCollapseDamagePercentOneKilled
						: PsychicCollapseDamagePercentTwoKilled;
}

float ACataclysmPsykerCharacter::PsychicCollapseWindUpFor(int32 Killed)
{
	return Killed <= 0 ? PsychicCollapseWindUpNoneKilledSeconds
		: Killed == 1	? PsychicCollapseWindUpOneKilledSeconds
						: PsychicCollapseWindUpTwoKilledSeconds;
}

float ACataclysmPsykerCharacter::MirrorSplitFirstRuinSecondsFor(int32 BodyIndex)
{
	return BodyIndex <= 0 ? MirrorSplitFirstRuinSecondsFirst
		: BodyIndex == 1  ? MirrorSplitFirstRuinSecondsSecond
						  : MirrorSplitFirstRuinSecondsThird;
}

int32 ACataclysmPsykerCharacter::StrikeWithPsychicCollapse()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}
	const int32 Killed = BodiesKilledAtTheJoin;
	const float Radius = PsychicCollapseRadiusCm;
	const float Percent = PsychicCollapseDamagePercentFor(Killed);
	const FVector Origin = PsychicNovaTraceOrigin();
	const FVector Floor(Origin.X, Origin.Y, Origin.Z - PsychicNovaTraceHeightCm);
	const FGameplayTagContainer CollapseTags = UCataclysmSkillShapes::TagsFromCell(PsychicCollapseTags);
	int32 Struck = 0;
	int32 Sheltered = 0;
	for (AActor* Hit : UCataclysmTargeting::FindEnemiesInSphere(World, this, Floor, Radius + PsychicNovaTraceHeightCm))
	{
		// WITHIN ITS RADIUS IN THE FLOOR'S PLANE, as its marking is drawn.
		if (FVector::Dist2D(Hit->GetActorLocation(), Floor) > Radius)
		{
			continue;
		}
		// TRACED NOW, AT THE STRIKE: only a wall or a stone pillar shelters, and a pillar broken in the wind-up does not.
		// No pillar is worn by it.
		if (PsychicNovaShelterFor(Hit->GetActorLocation()))
		{
			++Sheltered;
			continue;
		}
		UCataclysmSkillEffects::ApplyHit(this, Hit, Percent, CollapseTags);
		++Struck;
	}
	int32 BlocksLeft = 0;
	const int32 PillarsStanding = BreakablePillarsStanding(BlocksLeft);
	++PsychicCollapsesCast;
	LastCollapseStruck = Struck;
	LastCollapseSheltered = Sheltered;
	UE_LOG(LogCataclysm, Display,
		   TEXT("PSYCHIC COLLAPSE %d: %d of its bodies killed, radius %.1f m, %.0f%% of a hit, wind-up %.1f s, %d pillar(s) "
				"standing; %d struck, %d sheltered"),
		   PsychicCollapsesCast, Killed, Radius / 100.0f, Percent, PsychicCollapseWindUpFor(Killed), PillarsStanding, Struck,
		   Sheltered);
	return Struck;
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
	// THE PSYKER DRAWS ITS CIRCLE ITSELF, where its target stands, for the lift and the flight together
	// (`BeginEnemyAbilityWindUp`): the brain would draw a projectile's lane, which marks the flight and not the burst.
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
	// THE ROOM'S, AS IT FLIES: it never walks in the air, so a reach of its 14 m notice left a player standing between
	// 14 m and the wall's 22 m out of every attack it has up there. The owner's sixth fight of 2026-12-05: 33 s in the
	// air, two attacks, and its one Mind Rain begun as the player came within 14 m.
	Rain.MaxRangeCm = PsykerAirReachCm;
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
	// THE ROOM'S, AS MIND RAIN'S (above): `DiveLengthCm` until the sixth fight of 2026-12-05, and Dive was never begun in
	// the fifth or the sixth. The line it runs is the one it draws to the wall (`DiveLaneEndFor`), not the brain's.
	Dive.MaxRangeCm = PsykerAirReachCm;
	Dive.CooldownSeconds = DiveCooldownSeconds;
	Dive.WindUpSeconds = DiveWindUpSeconds;
	Dive.Shape = ECataclysmSkillShape::Movement;
	Dive.bArcsOntoItsTarget = false;
	// THE PSYKER DRAWS ITS LINE ITSELF, to the room's wall (`BeginEnemyAbilityWindUp`): the brain's runs
	// `DiveLengthCm` ahead whatever the room.
	Dive.bDrawsNoMarker = true;
	Dive.MarkerRadiusCm = DiveHalfWidthCm;

	// PSYCHIC COLLAPSE ONCE THE BODIES HAVE JOINED: from its room's middle, wherever its target is.
	FCataclysmEnemyAbility Collapse;
	Collapse.Name = TEXT("Psychic Collapse");
	Collapse.Phase = MirrorSplit == EMirrorSplit::Joined ? 3 : PhaseNeverReached;
	Collapse.MinRangeCm = 0.0f;
	Collapse.MaxRangeCm = PsykerAirReachCm;
	Collapse.CooldownSeconds = PsychicCollapseCooldownSeconds;
	Collapse.WindUpSeconds = PsychicCollapseWindUpFor(BodiesKilledAtTheJoin);
	Collapse.Shape = ECataclysmSkillShape::Strike;
	Collapse.bArcsOntoItsTarget = false;
	// THE PSYKER DRAWS ITS MARKING ITSELF, from its room's middle (`BeginEnemyAbilityWindUp`).
	Collapse.bDrawsNoMarker = true;
	Collapse.MarkerRadiusCm = PsychicCollapseRadiusCm;

	// PSYCHIC BOLT, ON THE GROUND: a quick cast at a target beyond Mind Lash, so a player who keeps their distance is
	// still struck. The owner, 2026-12-05: "it's ok if they get hit by stuff". Last in the order, so it fills the
	// intervals the attacks before it leave.
	FCataclysmEnemyAbility Bolt;
	Bolt.Name = TEXT("Psychic Bolt");
	Bolt.Phase = GroundPhase;
	Bolt.MinRangeCm = PsychicBoltMinimumRangeCm;
	Bolt.MaxRangeCm = GatekeeperNoticeRadiusCm;
	Bolt.CooldownSeconds = 0.0f;
	Bolt.WindUpSeconds = FCataclysmEnemyAbility::QuickCastSeconds;
	Bolt.Shape = ECataclysmSkillShape::Projectile;
	Bolt.bArcsOntoItsTarget = false;
	// A QUICK CAST: NO LANE ON THE GROUND. The bolt in flight is the warning.
	Bolt.bDrawsNoMarker = true;
	Bolt.MarkerRadiusCm = PsychicBoltRadiusCm;

	// PSYCHIC NOVA, IN EVERY PHASE, AND ONLY WHILE IT IS DUE (below). It strikes the whole room, so its range is the
	// room's, and the Psyker draws the room's tint and its shelters itself (`BeginEnemyAbilityWindUp`).
	FCataclysmEnemyAbility Nova;
	Nova.Name = TEXT("Psychic Nova");
	Nova.Phase = 1;
	Nova.MinRangeCm = 0.0f;
	Nova.MaxRangeCm = PsykerAirReachCm;
	// ITS OWN INTERVAL, NOT A COOLDOWN: `NextPsychicNovaAtSeconds`.
	Nova.CooldownSeconds = 0.0f;
	Nova.WindUpSeconds = PsychicNovaWindUpSeconds;
	Nova.Shape = ECataclysmSkillShape::Strike;
	Nova.bArcsOntoItsTarget = false;
	Nova.bDrawsNoMarker = true;
	Nova.MarkerRadiusCm = 0.0f;

	TArray<FCataclysmEnemyAbility> Abilities = {Echo, Ruin, Lash, Rain, Dive, Collapse, Bolt, Nova};

	// "CAST AS THE BODIES JOIN AND EVERY 20 SECONDS AFTER": while it is due nothing else is chosen, which the order
	// alone would not give, the basic attack being always ready. THE SAME FOR PSYCHIC NOVA, "every 20 s"; when both are
	// due Psychic Collapse goes first, being the finale "cast as the bodies join", and the Nova waits for it.
	const UWorld* World = GetWorld();
	const float Now = World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
	const bool bCollapseDue = Collapse.Phase != PhaseNeverReached && World
		&& Now + UE_KINDA_SMALL_NUMBER >= NextPsychicCollapseAtSeconds;
	const bool bNovaDue = !bCollapseDue && World && IsPsychicNovaDue(Now);
	if (!bNovaDue)
	{
		Abilities[PsychicNovaAbility].Phase = PhaseNeverReached;
	}
	const int32 OnlyOne = bCollapseDue ? PsychicCollapseAbility : bNovaDue ? PsychicNovaAbility : INDEX_NONE;
	if (OnlyOne != INDEX_NONE)
	{
		for (int32 Index = 0; Index < Abilities.Num(); ++Index)
		{
			if (Index != OnlyOne)
			{
				Abilities[Index].Phase = PhaseNeverReached;
			}
		}
	}
	return Abilities;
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

float ACataclysmPsykerCharacter::HurledRuinSpeedFor(float DistanceCm)
{
	// AT LEAST A METRE A SECOND, so a block thrown at its own feet still moves.
	return FMath::Max(100.0f, DistanceCm / HurledRuinFlightSeconds);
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
		// HURLED RUIN'S BURST IS DRAWN WHERE ITS TARGET STANDS, the point the brain aims it at, for the lift and the
		// flight together, so the block lands as the circle's time runs out. 2026-12-05.
		if (Index == HurledRuinAbility && Target)
		{
			AwaitTheStrike(Index, ACataclysmTelegraphMarker::ShowCircle(this, Target->GetActorLocation(), HurledRuinRadiusCm,
																	  HurledRuinWindUpSeconds + HurledRuinFlightSeconds));
		}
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
		MarkTheRain(Target, World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f);
		PlayOneShot(MindRainAnimation.Get(), MindRainWindUpSeconds);
		return;
	case DiveAbility:
	{
		// THE LINE, FROM ITS FEET ALONG ITS FACING TO THE ROOM'S WALL: its brain has already turned it at its target.
		FVector RoomCentre = FVector::ZeroVector;
		float WallRadiusCm = 0.0f;
		const bool bHasRoom = FindItsRoom(RoomCentre, WallRadiusCm);
		DiveLaneEnd = DiveLaneEndFor(GetActorLocation(), GetActorForwardVector(), bHasRoom, RoomCentre, WallRadiusCm,
									 GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleRadius() : PsykerCapsuleRadius);
		DiveLaneLengthCm = FVector::Dist2D(GetActorLocation(), DiveLaneEnd);
		bDiveLaneDrawn = true;
		const float FeetDown = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
		AwaitTheStrike(Index, ACataclysmTelegraphMarker::ShowLine(this, GetActorLocation() - FVector(0.0f, 0.0f, FeetDown),
																 DiveLaneEnd - FVector(0.0f, 0.0f, FeetDown), DiveHalfWidthCm,
																 DiveWindUpSeconds));
		// ITS LOWEST POINT IN THE MIDDLE OF THE DIVE: the clip waits, then plays at its authored speed.
		if (World && DiveDelaySecondsFor(DiveLaneLengthCm) > 0.0f)
		{
			PsykerWindUpBeganAtSeconds = static_cast<float>(World->GetTimeSeconds());
			PsykerPendingClip = Index;
			return;
		}
		PlayOneShotAtRate(DiveAnimation.Get(), 1.0f);
		return;
	}
	case PsychicNovaAbility:
	{
		// THE NEXT IN 20 SECONDS, counted from this one's start.
		const float Now = World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
		NextPsychicNovaAtSeconds = Now + PsychicNovaIntervalSeconds;

		// IT JUMPS TO THE ROOM'S MIDDLE, on the Jump clip, and channels there.
		const FVector Source = PsychicNovaSource();
		BeginJump(FVector(Source.X, Source.Y, GetActorLocation().Z), /*WaitSeconds=*/0.0f, PsychicNovaJumpSeconds, Now);

		// THE GROUND IT CAN REACH, marked from the jump to the strike, about 4 seconds, and the floor behind each wall and
		// stone pillar left unmarked: drawn from the same traces its strike makes (`ReachAlongCm`), so the two agree. The
		// owner, 2026-12-05: "when telegraphing those big attacks they need to not cover places where they can't hit".
		const FVector Origin = PsychicNovaTraceOrigin();
		ACataclysmTelegraphMarker* Danger = ACataclysmTelegraphMarker::ShowReach(
			this, FVector(Origin.X, Origin.Y, Origin.Z - PsychicNovaTraceHeightCm), PsychicNovaReachByRay(),
			PsychicNovaWindUpSeconds);
		AwaitTheStrike(Index, Danger);
		NovaDangerArea = Danger;
		NovaDangerReachCm = 0.0f;
		NovaDangerTracedAtSeconds = Now;

		// AND ITS CLIP AS IT LANDS, slowed to strike as the channel ends (`PlayThePendingClip`).
		PsykerWindUpBeganAtSeconds = Now;
		PsykerPendingClip = Index;
		return;
	}
	case PsychicCollapseAbility:
	{
		// FROM ITS ROOM'S MIDDLE, AT ITS FULL SIZE WHATEVER THE KILLS, and only the ground its traces reach marked, as the
		// Nova's: the floor behind a wall or a stone pillar is left unmarked, and marked again if the pillar breaks.
		const float Radius = PsychicCollapseRadiusCm;
		const float WindUp = PsychicCollapseWindUpFor(BodiesKilledAtTheJoin);
		const FVector Origin = PsychicNovaTraceOrigin();
		ACataclysmTelegraphMarker* Danger = ACataclysmTelegraphMarker::ShowReach(
			this, FVector(Origin.X, Origin.Y, Origin.Z - PsychicNovaTraceHeightCm), PsychicNovaReachByRay(Radius), WindUp);
		AwaitTheStrike(Index, Danger);
		NovaDangerArea = Danger;
		NovaDangerReachCm = Radius;
		NovaDangerTracedAtSeconds = World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
		// AND ITS CLIP'S STRIKE AT THE END OF THE WIND-UP, as Mind Lash's.
		if (World
			&& StrikeAlignedDelaySeconds(PsychicCollapseStrikeSeconds, WindUp, MinimumPlayRate, MaximumPlayRate) > 0.0f)
		{
			PsykerWindUpBeganAtSeconds = static_cast<float>(World->GetTimeSeconds());
			PsykerPendingClip = Index;
			return;
		}
		PlayOneShotAtRate(PsychicCollapseAnimation.Get(),
						  StrikeAlignedPlayRate(PsychicCollapseStrikeSeconds, WindUp, MinimumPlayRate, MaximumPlayRate));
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

	// ITS STRIKE CAME, so the markers it drew for it are let go: each goes at the end of its own time.
	if (MarkersAwaitAbility == Index)
	{
		MarkersOfAStrikeThatCame.RemoveAll([](const TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker)
		{
			return !Marker.IsValid();
		});
		MarkersOfAStrikeThatCame.Append(MarkersAwaitingTheStrike);
		MarkersAwaitingTheStrike.Reset();
		MarkersAwaitAbility = INDEX_NONE;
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
		// AT THE SPEED THAT LANDS IT AS ITS CIRCLE'S TIME RUNS OUT, wherever it was aimed.
		LastRuinHurled = ACataclysmProjectile::Fire(
			this, GetActorLocation(), AimedAt, HurledRuinRadiusCm,
			HurledRuinSpeedFor(FVector::Dist(GetActorLocation(), AimedAt)), /*InPierce=*/0,
			/*bInReturns=*/false, HurledRuinDamagePercent, UCataclysmSkillShapes::TagsFromCell(HurledRuinTags),
			/*bInBurns=*/false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f, /*InCritChancePercent=*/-1.0f,
			/*InSkillHealthCostPercent=*/-1.0f, /*InFiringSkill=*/nullptr, /*bInQuickCast=*/true);

		// AND WHEN IT STOPS, a pillar it stopped on counts it (P4). A shot steps only on its own frames, never inside
		// `Fire`, so listening now hears every stop.
		if (LastRuinHurled)
		{
			LastRuinHurled->OnFinished.AddUObject(this, &ACataclysmPsykerCharacter::HurledRuinStopped);
		}
		return;
	}

	if (Index == PsychicEchoAbility)
	{
		EruptTheEcho();
		return;
	}

	if (Index == MindRainAbility)
	{
		// THE FIRST CIRCLE'S WARNING HAS RUN OUT: its course, stepped now; the rest come each frame from `Tick`.
		StepTheRain(static_cast<float>(World->GetTimeSeconds()));
		return;
	}

	if (Index == DiveAbility)
	{
		// TO THE END OF THE LINE IT DREW, as the Warden's Stampede runs to the end of its lane, whether or not anything is
		// still on it. It hovers at the far end ("then hovers at the far end"): the capsule ends there.
		// WITH NO LINE DRAWN, `DiveLengthCm` along its facing, as the line with no room runs: the brain's aim is its
		// reach ahead, which is the room's, 100 m.
		BeginCharge(bDiveLaneDrawn ? DiveLaneEnd
								   : DiveLaneEndFor(GetActorLocation(), GetActorForwardVector(), /*bHasRoom=*/false,
													FVector::ZeroVector, 0.0f),
					DiveSpeedCmPerSecond, DiveHalfWidthCm, DiveDamagePercent);
		bDiveLaneDrawn = false;
		return;
	}

	if (Index == PsychicCollapseAbility)
	{
		// FROM ITS ROOM'S MIDDLE, AS LARGE AND AS STRONG AS THE KILLS LEFT IT, and the next in 20 seconds.
		NextPsychicCollapseAtSeconds = static_cast<float>(World->GetTimeSeconds()) + PsychicCollapseCooldownSeconds;
		StrikeWithPsychicCollapse();
		return;
	}

	if (Index == PsychicNovaAbility)
	{
		StrikeWithPsychicNova();
		return;
	}

	if (Index == PsychicBoltAbility)
	{
		// FLAT, AT WHERE ITS TARGET STOOD WHEN THE CAST BEGAN, as the Siege Bolt is fired, AND ON PAST IT to the room's
		// width (`OnPastTheAim`), as a pillar shot is since the owner's seventh play.
		LastBoltFired = ACataclysmProjectile::Fire(
			this, GetActorLocation(), OnPastTheAim(GetActorLocation(), AimedAt), PsychicBoltRadiusCm, PsychicBoltSpeedCmPerSecond, /*InPierce=*/0,
			/*bInReturns=*/false, PsychicBoltDamagePercent, UCataclysmSkillShapes::TagsFromCell(PsychicBoltTags),
			/*bInBurns=*/false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f, /*InCritChancePercent=*/-1.0f,
			/*InSkillHealthCostPercent=*/-1.0f, /*InFiringSkill=*/nullptr, /*bInQuickCast=*/true);
		return;
	}
}

// --------------------------------------------------------------------------
// Its steady damage
// --------------------------------------------------------------------------

bool ACataclysmPsykerCharacter::StepSteadyDamage(float NowSeconds)
{
	// THE FIRST CALL STARTS THE CLOCK, so the first pulse is a second after the fight's first frame.
	if (NextSteadyDamageAtSeconds < 0.0f)
	{
		NextSteadyDamageAtSeconds = NowSeconds + SteadyDamageIntervalSeconds;
		return false;
	}
	if (NowSeconds + UE_KINDA_SMALL_NUMBER < NextSteadyDamageAtSeconds)
	{
		return false;
	}
	// FROM NOW, NOT FROM WHEN IT WAS DUE, so a long frame never lands two pulses at once.
	NextSteadyDamageAtSeconds = NowSeconds + SteadyDamageIntervalSeconds;
	if (TakesNoHostileAction())
	{
		return false;
	}
	PulseSteadyDamage();
	return true;
}

int32 ACataclysmPsykerCharacter::PulseSteadyDamage()
{
	UWorld* World = GetWorld();
	if (!World || UCataclysmSkillEffects::IsDead(this))
	{
		return 0;
	}

	// NOT A BLOW TO DODGE OR TO CRITICALLY STRIKE WITH, AND NOT ANSWERED: an aura that is simply on. A blow the player's
	// defences still meet, armour, resistance and the energy shield.
	FCataclysmHitDelivery Steady;
	Steady.bIsArea = true;
	Steady.bIsSpell = true;
	Steady.bCannotBeEvaded = true;
	Steady.bCannotCriticallyStrike = true;
	Steady.bCannotBeRetaliatedAgainst = true;
	// AND IT APPLIES NONE OF THE PSYKER'S ON-HIT MODIFIERS, ruled by the coordinating session on 2026-12-05 by #2874's
	// reasoning: steady damage is not a blow a player can answer. The owner's fight of that day died to five Infernal
	// Brand explosions of 560 whose stacks were this and the pillars' beams, two or three a second.
	Steady.bAppliesNoOnHitModifiers = true;

	int32 Struck = 0;
	const FGameplayTagContainer PressureTags = UCataclysmSkillShapes::TagsFromCell(PsychicPressureTags);
	for (AActor* Hit : UCataclysmTargeting::FindEnemiesInSphere(World, this, GetActorLocation(), PsychicPressureRadiusCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, Hit, PsychicPressurePercentPerSecond, PressureTags, Steady);
		++Struck;
	}
	return Struck;
}

bool ACataclysmPsykerCharacter::StepPillarShots(float NowSeconds)
{
	// THE FIRST CALL STARTS THE CLOCK, so the first volley is an interval after the fight's first frame.
	if (NextPillarShotAtSeconds < 0.0f)
	{
		NextPillarShotAtSeconds = NowSeconds + PillarShotIntervalSeconds;
		return false;
	}
	if (NowSeconds + UE_KINDA_SMALL_NUMBER < NextPillarShotAtSeconds)
	{
		return false;
	}
	// FROM NOW, NOT FROM WHEN IT WAS DUE, so a long frame never fires two volleys at once.
	NextPillarShotAtSeconds = NowSeconds + PillarShotIntervalSeconds;
	if (TakesNoHostileAction())
	{
		return false;
	}
	FirePillarShots();
	return true;
}

int32 ACataclysmPsykerCharacter::FirePillarShots()
{
	LastPillarShots.Reset();
	UWorld* World = GetWorld();
	AActor* Target = PillarShotTarget();
	if (!World || !Target || UCataclysmSkillEffects::IsDead(this))
	{
		return 0;
	}

	// AT WHERE THE PLAYER STANDS NOW, flat, as Psychic Bolt is fired at where its target stood: the flight is what is
	// stepped out of. Fired by the Psyker, so a shot is a percentage of its hit, as the beam was. AND ON PAST IT, to
	// the room's width (`OnPastTheAim`), since the owner's seventh play: a shot that stopped where the player had
	// stood never reached a player who kept moving.
	const FVector Aim = Target->GetActorLocation();
	const FGameplayTagContainer ShotTags = UCataclysmSkillShapes::TagsFromCell(PillarShotTags);
	for (const ACataclysmEnemyCharacter* Pillar : PillarsStanding())
	{
		const FVector From = Pillar->GetActorLocation();
		const FVector Toward = FVector(Aim.X - From.X, Aim.Y - From.Y, 0.0f).GetSafeNormal();
		if (Toward.IsNearlyZero())
		{
			continue;
		}
		// FROM THE PILLAR'S EDGE, NOT ITS MIDDLE, so the shot starts clear of the pillar that fired it, whatever the
		// pillar's body answers to a trace.
		const float PillarRadiusCm =
			Pillar->GetCapsuleComponent() ? Pillar->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.0f;
		const FVector Start = From + Toward * (PillarRadiusCm + PillarShotRadiusCm + PillarShotClearanceCm);
		ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(
			this, Start, OnPastTheAim(Start, Aim), PillarShotRadiusCm, PillarShotSpeedCmPerSecond, /*InPierce=*/0,
			/*bInReturns=*/false,
			PillarShotDamagePercent, ShotTags, /*bInBurns=*/false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f,
			/*InCritChancePercent=*/-1.0f, /*InSkillHealthCostPercent=*/-1.0f, /*InFiringSkill=*/nullptr,
			/*bInQuickCast=*/true);
		if (!Shot)
		{
			continue;
		}
		// IT APPLIES THE PSYKER'S ON-HIT MODIFIERS, Infernal Brand's stack among them, since the owner's sixth play of
		// 2026-12-05: a shot is seen in flight and stepped out of, and at one every 6 seconds three pillars brand a player
		// who stands still to an explosion every 10 seconds. Psychic Pressure, which cannot be stepped out of, still
		// applies none (`PulseSteadyDamage`).
		LastPillarShots.Add(Shot);
	}
	return LastPillarShots.Num();
}

float ACataclysmPsykerCharacter::SteadyShotReachCm()
{
	// THE ROUND ROOM'S WIDTH, read from its wall rather than written again: a shot fired from anywhere inside it
	// reaches the far wall. A pillar 12 m from a Psyker that has drifted off the room's middle stands at most about
	// 19 m from it, and the far wall is then about 41 m away.
	return 2.0f * ACataclysmDungeonFloor::RoundRoomWallRadiusCm;
}

FVector ACataclysmPsykerCharacter::OnPastTheAim(const FVector& From, const FVector& Aim)
{
	const FVector Toward = FVector(Aim.X - From.X, Aim.Y - From.Y, 0.0f).GetSafeNormal();
	if (Toward.IsNearlyZero())
	{
		return Aim;
	}
	// AT THE AIM'S HEIGHT: a flat shot keeps the height it was fired at whatever this says, and the height is kept
	// only so the point means the same thing the aim did.
	return FVector(From.X, From.Y, Aim.Z) + Toward * SteadyShotReachCm();
}

TArray<ACataclysmEnemyCharacter*> ACataclysmPsykerCharacter::PillarsStanding() const
{
	TArray<ACataclysmEnemyCharacter*> Standing;
	for (const TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>>* Ring : {&SoulAnchors, &PsychicConduits})
	{
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Pillar : *Ring)
		{
			if (Pillar.IsValid() && !UCataclysmSkillEffects::IsDead(Pillar.Get()))
			{
				Standing.Add(Pillar.Get());
			}
		}
	}
	return Standing;
}

AActor* ACataclysmPsykerCharacter::PillarShotTarget() const
{
	// THE NEAREST LIVING PLAYER CHARACTER, wherever in the room.
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	AActor* Nearest = nullptr;
	double NearestCm = TNumericLimits<double>::Max();
	for (TActorIterator<ACataclysmPlayerCharacter> It(World); It; ++It)
	{
		ACataclysmPlayerCharacter* Player = *It;
		if (!IsValid(Player) || UCataclysmSkillEffects::IsDead(Player))
		{
			continue;
		}
		const double Cm = FVector::Dist(Player->GetActorLocation(), GetActorLocation());
		if (Cm < NearestCm)
		{
			NearestCm = Cm;
			Nearest = Player;
		}
	}
	return Nearest;
}

void ACataclysmPsykerCharacter::SpanPressureRing()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// ON THE FLOOR UNDER ITS FEET, on the ground and in the air alike.
	const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, HalfHeight);
	if (ACataclysmTelegraphMarker* Ring = PressureRing.Get())
	{
		Ring->SetActorLocation(CataclysmEffectPlacement::OnTheFloor(World, Feet));
		return;
	}
	PressureRing = ACataclysmTelegraphMarker::ShowAuraRing(this, Feet, PsychicPressureRadiusCm,
														 PsychicPressureRingColourHex);
}

void ACataclysmPsykerCharacter::ClearPressureRing()
{
	if (ACataclysmTelegraphMarker* Ring = PressureRing.Get())
	{
		Ring->Dismiss();
	}
	PressureRing.Reset();
}

// --------------------------------------------------------------------------
// Psychic Nova
// --------------------------------------------------------------------------

float ACataclysmPsykerCharacter::ReachAlongCm(const UWorld* World, const FVector& From, const FVector& Toward,
											 float MaxCm, const AActor* Ignore, AActor** OutCover)
{
	if (OutCover)
	{
		*OutCover = nullptr;
	}
	FVector Along(Toward.X - From.X, Toward.Y - From.Y, 0.0f);
	if (!World || MaxCm <= 0.0f || !Along.Normalize())
	{
		return FMath::Max(0.0f, MaxCm);
	}

	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmPsykerCover), /*bInTraceComplex=*/false);
	if (Ignore)
	{
		Query.AddIgnoredActor(Ignore);
	}
	const FVector End = From + Along * MaxCm;

	// A PROJECTILE'S CHANNEL, STOPPED ONLY BY STATIC WORLD GEOMETRY. A pawn met is ignored, and so is any part that is
	// not WorldStatic, and the same line traced again, so the answer is the first wall, floor or stone pillar. No pawn
	// meets it in play (the engine's Pawn and CharacterMesh profiles ignore Visibility), and the type check would pass
	// one that did; the pawn branch is kept beside it all the same. The bound
	// only stops a line that meets an absurd crowd; past it the line is taken to reach.
	constexpr int32 MostPassedThrough = 64;
	for (int32 Pass = 0; Pass < MostPassedThrough; ++Pass)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, From, End, ECC_Visibility, Query))
		{
			return MaxCm;
		}
		AActor* By = Hit.GetActor();
		if (By && By->IsA<APawn>())
		{
			Query.AddIgnoredActor(By);
			continue;
		}
		const UPrimitiveComponent* Part = Hit.GetComponent();
		if (Part && Part->GetCollisionObjectType() != ECC_WorldStatic)
		{
			Query.AddIgnoredComponent(Part);
			continue;
		}
		if (OutCover)
		{
			*OutCover = By;
		}
		return Hit.Distance;
	}
	return MaxCm;
}

FVector ACataclysmPsykerCharacter::PsychicNovaTraceOrigin() const
{
	const FVector Source = PsychicNovaSource();
	return FVector(Source.X, Source.Y, Source.Z - PsychicNovaSourceHeightCm + PsychicNovaTraceHeightCm);
}

float ACataclysmPsykerCharacter::PsychicNovaTraceRangeCm() const
{
	return (bHasNovaRoom ? NovaWallRadiusCm : ACataclysmDungeonFloor::RoundRoomWallRadiusCm) + PsychicNovaTracePastTheWallCm;
}

AActor* ACataclysmPsykerCharacter::PsychicNovaShelterFor(const FVector& Where) const
{
	const FVector Origin = PsychicNovaTraceOrigin();
	const float Distance = FVector::Dist2D(Origin, Where);
	AActor* Cover = nullptr;
	const float Reach = ReachAlongCm(GetWorld(), Origin, Where, Distance, this, &Cover);
	// STOPPED SHORT OF IT, by more than a centimetre of rounding.
	return Reach + 1.0f < Distance ? Cover : nullptr;
}

TArray<float> ACataclysmPsykerCharacter::PsychicNovaReachByRay(float MaxCm) const
{
	TArray<float> Reach;
	Reach.Reserve(PsychicNovaRays);
	const UWorld* World = GetWorld();
	const FVector Origin = PsychicNovaTraceOrigin();
	const float Range = MaxCm > 0.0f ? FMath::Min(MaxCm, PsychicNovaTraceRangeCm()) : PsychicNovaTraceRangeCm();
	for (int32 Ray = 0; Ray < PsychicNovaRays; ++Ray)
	{
		const float Angle = 2.0f * PI * Ray / PsychicNovaRays;
		const FVector Toward = Origin + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Range;
		Reach.Add(ReachAlongCm(World, Origin, Toward, Range, this));
	}
	return Reach;
}

bool ACataclysmPsykerCharacter::RedrawNovaDangerArea(float NowSeconds)
{
	ACataclysmTelegraphMarker* Danger = NovaDangerArea.Get();
	if (!Danger || Danger->IsActorBeingDestroyed())
	{
		NovaDangerArea.Reset();
		return false;
	}
	if (NowSeconds - NovaDangerTracedAtSeconds < PsychicNovaRedrawSeconds)
	{
		return false;
	}
	NovaDangerTracedAtSeconds = NowSeconds;

	// "A PILLAR THAT BREAKS DURING THE CHANNEL is tested again at the strike", and the floor it sheltered is marked again.
	const TArray<float> Traced = PsychicNovaReachByRay(NovaDangerReachCm);
	bool bMoved = Traced.Num() != Danger->ReachByRayCm.Num();
	for (int32 Ray = 0; !bMoved && Ray < Traced.Num(); ++Ray)
	{
		bMoved = FMath::Abs(Traced[Ray] - Danger->ReachByRayCm[Ray]) > 1.0f;
	}
	return bMoved && Danger->SetReach(Traced);
}

FVector ACataclysmPsykerCharacter::PsychicNovaSource() const
{
	if (bHasNovaRoom)
	{
		return NovaRoomCentre + FVector(0.0f, 0.0f, PsychicNovaSourceHeightCm);
	}
	// NO ROUND ROOM FOUND: the middle of its fight, on its floor.
	const FVector Middle = bHasFightCentre ? FightCentre : GetActorLocation();
	const float HalfHeightCm = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	return FVector(Middle.X, Middle.Y, Middle.Z - HalfHeightCm + PsychicNovaSourceHeightCm);
}

bool ACataclysmPsykerCharacter::IsPsychicNovaDue(float NowSeconds) const
{
	// ONLY IN ITS ROUND ROOM, whose pillars are the shelter: anywhere else a Nova could not be escaped.
	return bHasNovaRoom && bHasFightCentre && NowSeconds + UE_KINDA_SMALL_NUMBER >= NextPsychicNovaAtSeconds;
}

int32 ACataclysmPsykerCharacter::StrikeWithPsychicNova()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}
	// TRACED AGAIN NOW, AT THE STRIKE: a pillar broken during the channel shelters nothing.
	const FVector Source = PsychicNovaSource();
	const FVector Floor(Source.X, Source.Y, Source.Z - PsychicNovaSourceHeightCm);
	const float ReachCm = PsychicNovaTraceRangeCm();
	const FGameplayTagContainer NovaTags = UCataclysmSkillShapes::TagsFromCell(PsychicNovaTags);
	int32 Struck = 0;
	int32 Sheltered = 0;
	TSet<ACataclysmBreakablePillar*> Worn;
	for (AActor* Hit : UCataclysmTargeting::FindEnemiesInSphere(World, this, Floor, ReachCm))
	{
		if (AActor* Shelter = PsychicNovaShelterFor(Hit->GetActorLocation()))
		{
			++Sheltered;
			// A STONE PILLAR THAT SHELTERS A PLAYER takes one of its blocks, once a Nova however many it shelters, so
			// hiding uses the cover up as Hurled Ruin's blocks do. The owner, 2026-12-05: "Yes to the nova taking a pillars
			// hits".
			// What shelters a minion is not worn by it.
			if (Cast<ACataclysmPlayerCharacter>(Hit))
			{
				if (ACataclysmBreakablePillar* Pillar = Cast<ACataclysmBreakablePillar>(Shelter))
				{
					Worn.Add(Pillar);
				}
			}
			continue;
		}
		UCataclysmSkillEffects::ApplyHit(this, Hit, PsychicNovaDamagePercent, NovaTags);
		++Struck;
	}
	for (ACataclysmBreakablePillar* Pillar : Worn)
	{
		Pillar->TakeABlock();
	}
	++PsychicNovasCast;
	LastNovaStruck = Struck;
	LastNovaSheltered = Sheltered;
	LastNovaPillarsWorn = Worn.Num();
	// THE COVER LEFT, AFTER THIS NOVA'S BLOCKS: the coordinating session's ruling of 2026-12-05, so a log can say how
	// fast the room's shelter is used up.
	LastNovaPillarsStanding = BreakablePillarsStanding(LastNovaBlocksLeft);
	UE_LOG(LogCataclysm, Display,
		   TEXT("PSYCHIC NOVA %d: %d struck in the open at %.0f%% of a hit, %d sheltered; %d pillar(s) took a block; %d "
				"pillar(s) standing with %d block(s) left"),
		   PsychicNovasCast, Struck, PsychicNovaDamagePercent, Sheltered, Worn.Num(), LastNovaPillarsStanding,
		   LastNovaBlocksLeft);
	return Struck;
}

int32 ACataclysmPsykerCharacter::BreakablePillarsStanding(int32& OutBlocksLeft) const
{
	OutBlocksLeft = 0;
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}
	int32 Standing = 0;
	for (TActorIterator<ACataclysmBreakablePillar> It(World); It; ++It)
	{
		if (IsValid(*It) && !It->IsBroken())
		{
			++Standing;
			OutBlocksLeft += FMath::Max(0, ACataclysmBreakablePillar::BlocksToBreak - It->BlocksTaken());
		}
	}
	return Standing;
}

void ACataclysmPsykerCharacter::AddWhatItsChargePassesOver(FCollisionQueryParams& Params) const
{
	// IN THE AIR, WHERE ITS ONLY CHARGE IS THE DIVE. Its capsule stays on the floor while its mesh flies (`Ascend`), so a
	// pillar stood in the dive's way at body height and stopped it short of the line it drew. The owner, 2026-12-06:
	// "Flies over pillars (Recommended)". Only this charge's queries pass over them: the pillars keep their collision, so
	// they still block the player, and the finale's trace (`PsychicNovaShelterFor`) still stops on them.
	UWorld* World = GetWorld();
	if (!bAirborne || !World)
	{
		return;
	}
	for (TActorIterator<ACataclysmBreakablePillar> It(World); It; ++It)
	{
		if (IsValid(*It))
		{
			Params.AddIgnoredActor(*It);
		}
	}
}

// --------------------------------------------------------------------------
// Its jump
// --------------------------------------------------------------------------

void ACataclysmPsykerCharacter::BeginJump(const FVector& To, float WaitSeconds, float JumpSeconds, float NowSeconds)
{
	JumpFrom = GetActorLocation();
	JumpTo = To;
	JumpBeganAtSeconds = NowSeconds;
	JumpWaitSeconds = FMath::Max(0.0f, WaitSeconds);
	JumpLengthSeconds = FMath::Max(UE_KINDA_SMALL_NUMBER, JumpSeconds);
	bJumping = true;
	bJumpClipStarted = false;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	if (JumpWaitSeconds > 0.0f)
	{
		PlayOneShotAtRate(MirrorSplitDodgeAnimation.Get(), 1.0f);
	}
	else
	{
		bJumpClipStarted = true;
		PlayOneShotAtRate(MirrorSplitJumpAnimation.Get(), 1.0f);
	}
}

void ACataclysmPsykerCharacter::StepTheJump(float NowSeconds)
{
	if (!bJumping)
	{
		return;
	}
	const float InFlight = NowSeconds - JumpBeganAtSeconds - JumpWaitSeconds;
	if (InFlight < 0.0f)
	{
		return;
	}
	if (!bJumpClipStarted)
	{
		bJumpClipStarted = true;
		PlayOneShotAtRate(MirrorSplitJumpAnimation.Get(), 1.0f);
	}
	if (InFlight + UE_KINDA_SMALL_NUMBER >= JumpLengthSeconds)
	{
		// LANDED, where its marker was.
		SetActorLocation(JumpTo);
		bJumping = false;
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			Movement->SetMovementMode(MOVE_Walking);
		}
		return;
	}
	const float Alpha = InFlight / JumpLengthSeconds;
	FVector Where = FMath::Lerp(JumpFrom, JumpTo, Alpha);
	Where.Z += JumpArcHeightCm * FMath::Sin(PI * Alpha);
	SetActorLocation(Where);
}

void ACataclysmPsykerCharacter::StopTheJump()
{
	if (!bJumping)
	{
		return;
	}
	// DOWN WHERE IT IS, at the height it would have landed at: the floor it jumps across is flat.
	const FVector Here = GetActorLocation();
	SetActorLocation(FVector(Here.X, Here.Y, JumpTo.Z));
	bJumping = false;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->SetMovementMode(MOVE_Walking);
	}
}

void ACataclysmPsykerCharacter::AwaitTheStrike(int32 Ability, ACataclysmTelegraphMarker* Marker)
{
	if (MarkersAwaitAbility != Ability)
	{
		MarkersAwaitingTheStrike.Reset();
		MarkersAwaitAbility = Ability;
	}
	if (Marker)
	{
		MarkersAwaitingTheStrike.Add(Marker);
	}
}

void ACataclysmPsykerCharacter::DropAbandonedMarkers()
{
	if (MarkersAwaitAbility == INDEX_NONE)
	{
		return;
	}
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (Brain && Brain->WindingUpAbility == MarkersAwaitAbility && !UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	// ABANDONED: its brain landed it (which lets these go first) or gave it up. A marker of an attack that never
	// comes teaches the player to distrust markers.
	for (const TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker : MarkersAwaitingTheStrike)
	{
		if (Marker.IsValid())
		{
			Marker->Dismiss();
		}
	}
	MarkersAwaitingTheStrike.Reset();
	MarkersAwaitAbility = INDEX_NONE;
	bDiveLaneDrawn = false;
}

void ACataclysmPsykerCharacter::HurledRuinStopped(ACataclysmProjectile* Block)
{
	// BROADCAST AFTER THE BURST (`ACataclysmProjectile::Finish`), so a pillar the third block breaks has still stopped
	// that block and its burst landed on this side of it.
	if (Block && Block->bBlockedByGeometry)
	{
		if (ACataclysmBreakablePillar* Pillar = ACataclysmBreakablePillar::From(Block->WhatBlockedIt()))
		{
			Pillar->TakeABlock();
		}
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
		MirrorSplitDodgeAnimation = Load(MirrorSplitDodgeClipName);
		MirrorSplitJumpAnimation = Load(MirrorSplitJumpClipName);
		PsychicCollapseAnimation = Load(PsychicCollapseClipName);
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
