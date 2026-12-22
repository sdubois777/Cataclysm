// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmWarCreatureCharacter.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmFallingArrow.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmDiverCharacter.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/SoftObjectPath.h"

ACataclysmWarCreatureCharacter::ACataclysmWarCreatureCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ACataclysmWarCreatureCharacter::BeginPlay()
{
	Super::BeginPlay();
	ResolveBody(/*bIncludeAnimation=*/true);
	UpdateLoopingAnimation();
}

void ACataclysmWarCreatureCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	LandVolleyIfDue();
	LandAdvanceIfDue();
	EndHoldIfDue();
	EndFocusIfDue();
	DropAbandonedOwnMarkers();
	StartPendingWindUpClip();
	UpdateLoopingAnimation();
}

UAnimSequence* ACataclysmWarCreatureCharacter::ClipFor(int32 Index, float& OutReleaseSeconds,
													   float& OutWindUpSeconds) const
{
	OutReleaseSeconds = 0.0f;
	OutWindUpSeconds = 0.0f;
	const TArray<FCataclysmEnemyAbility> Abilities = EnemyAbilities();
	if (!Abilities.IsValidIndex(Index) || !AbilityAnimations.IsValidIndex(Index))
	{
		return nullptr;
	}
	OutReleaseSeconds = AbilityReleaseSeconds.IsValidIndex(Index) ? AbilityReleaseSeconds[Index] : 0.0f;
	OutWindUpSeconds = Abilities[Index].WindUpSeconds;
	return AbilityAnimations[Index].Get();
}

void ACataclysmWarCreatureCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* /*Target*/)
{
	// EVERY ABILITY'S CLIP IS LINED UP SO ITS RELEASE FALLS AS THE WIND-UP ENDS, the Lich's and the Succubus's way: it
	// waits, from `Tick`, when the release comes later in the clip than the wind-up is long.
	PendingWindUpAbility = INDEX_NONE;
	float Release = 0.0f;
	float WindUp = 0.0f;
	UAnimSequence* Clip = ClipFor(Index, Release, WindUp);
	if (!Clip)
	{
		return;
	}
	if (const UWorld* World = GetWorld())
	{
		WindUpBeganAtSeconds = World->GetTimeSeconds();
		if (StrikeAlignedDelaySeconds(Release, WindUp, MinimumPlayRate, MaximumPlayRate) > 0.0f)
		{
			PendingWindUpAbility = Index;
			return;
		}
	}
	PlayOneShotAtRate(Clip, StrikeAlignedPlayRate(Release, WindUp, MinimumPlayRate, MaximumPlayRate));
}

void ACataclysmWarCreatureCharacter::StartPendingWindUpClip()
{
	if (PendingWindUpAbility == INDEX_NONE)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	// AN INTERRUPTED WIND-UP STARTS NO CLIP: the brain is asked whether it is still winding this one up.
	if (!World || !Brain || Brain->WindingUpAbility != PendingWindUpAbility)
	{
		PendingWindUpAbility = INDEX_NONE;
		return;
	}
	float Release = 0.0f;
	float WindUp = 0.0f;
	UAnimSequence* Clip = ClipFor(PendingWindUpAbility, Release, WindUp);
	const float Elapsed = World->GetTimeSeconds() - WindUpBeganAtSeconds;
	if (Elapsed + UE_KINDA_SMALL_NUMBER < StrikeAlignedDelaySeconds(Release, WindUp, MinimumPlayRate, MaximumPlayRate))
	{
		return;
	}
	PendingWindUpAbility = INDEX_NONE;
	PlayOneShotAtRate(Clip, StrikeAlignedPlayRate(Release, WindUp, MinimumPlayRate, MaximumPlayRate));
}

float ACataclysmWarCreatureCharacter::StrikeSecondsOfSwing(int32 SwingIndex) const
{
	return SwingStrikeSeconds.IsValidIndex(SwingIndex) ? SwingStrikeSeconds[SwingIndex] : 0.0f;
}

void ACataclysmWarCreatureCharacter::PlaySwingAt(AActor* Target)
{
	// THE SWINGS IN TURN, so a creature standing at the player does not repeat one movement. WITHOUT THE ART THE TURN
	// STILL ADVANCES over the names, so the blow waits for the same swing's strike with or without the pack.
	const int32 SwingCount = SwingClipNames.Num();
	int32 Chosen = INDEX_NONE;
	UAnimSequence* Swing = nullptr;
	if (SwingCount > 0)
	{
		Chosen = NextSwing % SwingCount;
		Swing = SwingAnimations.IsValidIndex(Chosen) ? SwingAnimations[Chosen].Get() : nullptr;
		NextSwing = (Chosen + 1) % SwingCount;
	}
	// FITTED INSIDE THE INTERVAL IN USE, buffs included, so a swing never runs into the next.
	PlayOneShot(Swing, SecondsBetweenAttacks());
	// THE BLOW WAITS FOR THIS SWING'S OWN STRIKE, divided by the rate it really played at.
	StrikeWhenTheSwingConnects(Target, BasicAttackStrikeDelaySeconds(StrikeSecondsOfSwing(Chosen), LastPlayedRate));
}

void ACataclysmWarCreatureCharacter::MarkUntilTheStrike(int32 Ability, ACataclysmTelegraphMarker* Marker)
{
	if (OwnMarkersAbility != Ability)
	{
		DismissOwnMarkers();
		OwnMarkersAbility = Ability;
	}
	if (Marker)
	{
		OwnMarkers.Add(Marker);
	}
}

void ACataclysmWarCreatureCharacter::DismissOwnMarkers()
{
	for (const TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker : OwnMarkers)
	{
		if (Marker.IsValid())
		{
			Marker->Dismiss();
		}
	}
	OwnMarkers.Reset();
	OwnMarkersAbility = INDEX_NONE;
}

void ACataclysmWarCreatureCharacter::DropAbandonedOwnMarkers()
{
	if (OwnMarkersAbility == INDEX_NONE)
	{
		return;
	}
	// STILL WINDING THAT ONE UP: keep them. Otherwise its brain gave it up -- an interruption, a stun, a death -- and a
	// marker of an attack that never comes teaches the player to distrust markers. The Psyker's rule.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (Brain && Brain->WindingUpAbility == OwnMarkersAbility && !UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	DismissOwnMarkers();
}

FVector ACataclysmWarCreatureCharacter::FeetOf(const AActor* Actor)
{
	if (!Actor)
	{
		return FVector::ZeroVector;
	}
	// ON THE FLOOR, NOT AT THE CAPSULE'S MIDDLE, which for the player is 96 cm up: a circle drawn there floats at chest
	// height, and a creature landing there lands in the air. Issue #471's rule, for a point this class marks itself.
	const ACharacter* Character = Cast<ACharacter>(Actor);
	const float HalfHeight = Character && Character->GetCapsuleComponent()
		? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
		: 0.0f;
	return Actor->GetActorLocation() - FVector(0.0f, 0.0f, HalfHeight);
}

void ACataclysmWarCreatureCharacter::UpdateLoopingAnimation()
{
	const UWorld* World = GetWorld();
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!World || !MeshComponent || World->GetTimeSeconds() < OneShotEndsAtSeconds)
	{
		return;
	}
	const bool bMoving = GetVelocity().Size2D() > MovingThresholdCmPerSecond;
	UAnimSequence* Wanted = bMoving ? JogAnimation.Get() : IdleAnimation.Get();
	if (!Wanted || Wanted == CurrentLoopingAnimation)
	{
		return;
	}
	// ONLY ON A CHANGE, because a loop restarts its clip. AT ITS AUTHORED SPEED: no jog's stride was measured.
	CurrentLoopingAnimation = Wanted;
	UCataclysmCreatureAnimInstance::PlayLoop(MeshComponent, Wanted, /*bLooping=*/true, /*PlayRate=*/1.0f);
}

float ACataclysmWarCreatureCharacter::PlayOneShot(UAnimSequence* Animation, float HoldSeconds)
{
	const float Length = Animation ? Animation->GetPlayLength() : 0.0f;
	if (Length <= 0.0f)
	{
		return PlayOneShotAtRate(Animation, 1.0f);
	}
	// NEVER SLOWER THAN AUTHORED, ONLY FASTER, AND ONLY WHEN IT MUST BE: the rule every creature follows.
	const float Hold = HoldSeconds > 0.0f ? HoldSeconds : Length;
	return PlayOneShotAtRate(Animation, FMath::Clamp(FMath::Max(1.0f, Length / Hold), MinimumPlayRate, MaximumPlayRate));
}

float ACataclysmWarCreatureCharacter::PlayOneShotAtRate(UAnimSequence* Animation, float Rate)
{
	// WHATEVER PLAYS NEXT REPLACES A FLINCH. Issue #745.
	ForgetFlinch();
	LastPlayedAnimation = Animation;
	LastPlayedRate = 0.0f;
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!Animation || !MeshComponent || Animation->GetPlayLength() <= 0.0f || Rate <= 0.0f)
	{
		return 0.0f;
	}
	// THROUGH THE ONE HELPER, issue #2976: over the loop, so an additive hit reaction has a pose to add to.
	const float Seconds = UCataclysmCreatureAnimInstance::PlayOneShot(MeshComponent, Animation, Rate);
	if (Seconds <= 0.0f)
	{
		return 0.0f;
	}
	LastPlayedRate = Rate;
	if (const UWorld* World = GetWorld())
	{
		OneShotEndsAtSeconds = World->GetTimeSeconds() + Seconds;
	}
	CurrentLoopingAnimation = nullptr;
	return Seconds;
}

bool ACataclysmWarCreatureCharacter::IsPlayingAOneShot() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < OneShotEndsAtSeconds;
}

float ACataclysmWarCreatureCharacter::PlayFlinchClip(UAnimSequence* Clip)
{
	// AT ITS AUTHORED SPEED, and `UpdateLoopingAnimation` puts the jog or the idle back when it ends. Issue #745.
	return PlayOneShot(Clip);
}

bool ACataclysmWarCreatureCharacter::ResolveBody(bool bIncludeAnimation)
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent || !BodyMeshPath)
	{
		return false;
	}
	USkeletalMesh* Body = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(BodyMeshPath));
	if (!Body)
	{
		UE_CLOG(CataclysmArtLookup::FirstTimeMissing(BodyMeshPath), LogCataclysm, Warning,
			   TEXT("%s art not found at %s, so it is keeping the placeholder cylinder. This is expected without its "
					"Paragon pack, which only the main checkout has; see game/docs/enemy-source-assets.md."),
			   CreatureLabel, BodyMeshPath);
		return false;
	}
	MeshComponent->SetSkeletalMesh(Body);

	// FEET ON THE CAPSULE BOTTOM AND THE ENGINE'S -90 DEGREE YAW, every dressed Paragon creature's convention. AT THE
	// SIZE IT WAS AUTHORED: a Paragon hero is a person's height. Neither the mesh's bounds nor its forward axis was
	// measured for these packs.
	MeshComponent->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -CapsuleHalfHeightCm),
												  FRotator(0.0f, -90.0f, 0.0f));

	if (bIncludeAnimation)
	{
		const auto Load = [this](const TCHAR* Name) -> UAnimSequence*
		{
			return Name ? Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, Name)).TryLoad()) : nullptr;
		};
		IdleAnimation = Load(IdleClipName);
		OrderAnimation = Load(OrderClipName);
		HoldAnimation = Load(HoldClipName);
		JogAnimation = Load(JogClipName);
		SwingAnimations.Reset();
		for (const TCHAR* Name : SwingClipNames)
		{
			SwingAnimations.Add(Load(Name));
		}
		// A NULL ENTRY IS KEPT for a clip that did not load, so each ability keeps its own index.
		AbilityAnimations.Reset();
		for (const TCHAR* Name : AbilityClipNames)
		{
			AbilityAnimations.Add(Load(Name));
		}
		// A NULL ENTRY IS KEPT rather than skipped: see ACataclysmEnemyCharacter::PlayDeathAnimation.
		DeathAnimations.Reset();
		for (const TCHAR* Name : DeathClipNames)
		{
			DeathAnimations.Add(Load(Name));
		}
		LoadHitReactionClips();

		// PLAYED OVER A POSE, NOT IN SINGLE-NODE MODE: every Paragon hero's hit reactions are additive. Issue #2976.
		UCataclysmCreatureAnimInstance::UseOn(MeshComponent);

		int32 Missing = (IdleAnimation ? 0 : 1) + (JogAnimation ? 0 : 1);
		for (const TObjectPtr<UAnimSequence>& Clip : SwingAnimations)
		{
			Missing += Clip ? 0 : 1;
		}
		for (int32 Index = 0; Index < AbilityAnimations.Num(); ++Index)
		{
			Missing += (AbilityClipNames[Index] && !AbilityAnimations[Index]) ? 1 : 0;
		}
		if (Missing > 0)
		{
			UE_LOG(LogCataclysm, Warning, TEXT("%s: %d of its clips did not load from %s."), CreatureLabel, Missing,
				   AnimationFolder);
		}
	}

	// OTHERWISE THE CYLINDER SITS INSIDE THE CREATURE. `test_every_dressed_enemy_hides_its_placeholder_cylinder` holds
	// it, for every War creature through this class.
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
	UE_LOG(LogCataclysm, Verbose, TEXT("%s is wearing %s."), CreatureLabel, BodyMeshPath);
	return true;
}

const TArray<TWeakObjectPtr<ACataclysmWarCreatureCharacter>>& ACataclysmWarCreatureCharacter::Squadmates() const
{
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	if (SquadmatesFoundFor == PackGroup && SquadmatesFoundAt >= 0.0f && Now - SquadmatesFoundAt < SquadmatesRefreshSeconds)
	{
		return SquadmatesFound;
	}
	SquadmatesFound.Reset();
	SquadmatesFoundFor = PackGroup;
	SquadmatesFoundAt = Now;
	if (!World || PackGroup == INDEX_NONE)
	{
		return SquadmatesFound;
	}
	for (TActorIterator<ACataclysmWarCreatureCharacter> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (*It != this && IsValid(*It) && It->PackGroup == PackGroup && !UCataclysmSkillEffects::IsDead(*It))
		{
			SquadmatesFound.Add(*It);
		}
	}
	return SquadmatesFound;
}

// --------------------------------------------------------------------------------------------------------------------
// THE SQUAD'S FORMATION AND ITS LEADER'S DEATH: War creature squads slice S3a, 2026-12-13. `docs/Proposal_War_Creatures.md`,
// "The formation" and "When the leader dies"; the coordinating session's rulings 1 to 10 of 2026-12-13, prototype
// figures under the owner's delegation of unstated numbers (`FCataclysmWarFormationRules`).
// --------------------------------------------------------------------------------------------------------------------

ECataclysmDungeonCreature ACataclysmWarCreatureCharacter::SquadKind() const
{
	if (IsA<ACataclysmShieldbearerCharacter>())
	{
		return ECataclysmDungeonCreature::Shieldbearer;
	}
	if (IsA<ACataclysmArcherCharacter>())
	{
		return ECataclysmDungeonCreature::Archer;
	}
	if (IsA<ACataclysmGunnerCharacter>())
	{
		return ECataclysmDungeonCreature::Gunner;
	}
	if (IsA<ACataclysmLegionaryCharacter>())
	{
		return ECataclysmDungeonCreature::Legionary;
	}
	if (IsA<ACataclysmDiverCharacter>())
	{
		return ECataclysmDungeonCreature::Diver;
	}
	if (IsA<ACataclysmCenturionCharacter>())
	{
		return ECataclysmDungeonCreature::Centurion;
	}
	return ECataclysmDungeonCreature::Gatekeeper;
}

bool ACataclysmWarCreatureCharacter::IsSquadLeader() const
{
	return PackGroup != INDEX_NONE && !IsBoss() && SquadKind() == ECataclysmDungeonCreature::Centurion;
}

ACataclysmWarCreatureCharacter* ACataclysmWarCreatureCharacter::SquadLeader() const
{
	if (UCataclysmSkillEffects::IsDead(this))
	{
		return nullptr;
	}
	if (IsSquadLeader())
	{
		return const_cast<ACataclysmWarCreatureCharacter*>(this);
	}
	for (const TWeakObjectPtr<ACataclysmWarCreatureCharacter>& Mate : Squadmates())
	{
		ACataclysmWarCreatureCharacter* Leader = Mate.Get();
		if (IsValid(Leader) && !UCataclysmSkillEffects::IsDead(Leader) && Leader->IsSquadLeader()
			&& Leader->GetGenericTeamId() == GetGenericTeamId())
		{
			return Leader;
		}
	}
	return nullptr;
}

bool ACataclysmWarCreatureCharacter::FormationPlaceFor(const AActor* Target, FVector& OutPlace)
{
	ACataclysmWarCreatureCharacter* Leader = SquadLeader();
	if (!Leader || !IsValid(Target))
	{
		return false;
	}
	// EVERY MEMBER STEPS THE FORMATION ON ITS LEADER'S TARGET WHILE THAT IS STILL A TARGET, whatever it chose itself
	// (slice S4d, the coordinating session's ruling of 2026-12-13). A step on a target other than the formation's is a
	// new fight: without this, a member whose nearest enemy was a thrall re-formed the whole squad on every thinking
	// pass and its order clock never ran out (measured: 76 passes of 76, no order called). The member keeps its own
	// target for its attacks and fires or swings at it from its place. The formation takes a new target only when it
	// has none, or when its target is no longer one by the test the enemy search accepts a target by,
	// `UCataclysmTargeting::IsHostileTo`: valid, alive, somebody's target and hostile. A Focus (slice S4c) is one case.
	const AActor* Formed = Leader->FormationTarget.Get();
	const AActor* FormedOn =
		Leader->bFormationActive && UCataclysmTargeting::IsHostileTo(Formed, Leader) ? Formed : Target;
	Leader->StepFormation(FormedOn);
	const FVector2D* Offset = Leader->bFormationActive ? Leader->FormationOffsets.Find(this) : nullptr;
	// A FLANKER LEAVES ITS PLACE WHILE THE TARGET STANDS STILL IN FRONT OF THE LINE (ruling 5, slice S3b): "Serath and
	// Feng Mao punish standing still in front of the line" (`docs/Proposal_War_Creatures.md`).
	const ECataclysmDungeonCreature Kind = SquadKind();
	if (Leader->bTargetStandsStill
		&& (Kind == ECataclysmDungeonCreature::Legionary || Kind == ECataclysmDungeonCreature::Diver))
	{
		return false;
	}
	if (!Offset)
	{
		return false;
	}
	const FVector2D At = Leader->FormationAnchor
		+ FCataclysmWarFormationRules::Rotate(*Offset, Leader->FormationYawDegrees);
	OutPlace = FVector(At.X, At.Y, GetActorLocation().Z);
	return true;
}

bool ACataclysmWarCreatureCharacter::HoldsFireAfterItsLeaderFell() const
{
	const UWorld* World = GetWorld();
	return World && LeaderFellAtSeconds >= 0.0f
		&& World->GetTimeSeconds() - LeaderFellAtSeconds < FCataclysmWarFormationRules::LeaderFallPauseSeconds;
}

void ACataclysmWarCreatureCharacter::StepFormation(const AActor* Target)
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Target))
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	const bool bSameFight = bFormationActive && FormationTarget.Get() == Target;
	// ONCE PER SQUAD PER THINKING PASS, on the leader and not once per member: its members think in different frames,
	// so stepping at every moment one asked would walk the grid as often as the squad has members. The coordinating
	// session, 2026-12-13. Between steps a member's place is worked out from the last one.
	if (bSameFight && Now - FormationSteppedAtSeconds < FCataclysmWarFormationRules::StepEverySeconds)
	{
		return;
	}

	// THE LIVING MEMBERS WITH A PLACE: itself and its squadmates on its side, never a boss -- the War floor's Champion
	// stands in its guard's group and fights as it did before (slice S2). A second Centurion that is not the leader
	// has no place in the table either, and fights as an individual.
	TMap<ECataclysmDungeonCreature, TArray<ACataclysmWarCreatureCharacter*>> ByKind;
	for (const TWeakObjectPtr<ACataclysmWarCreatureCharacter>& Mate : Squadmates())
	{
		ACataclysmWarCreatureCharacter* Member = Mate.Get();
		if (!IsValid(Member) || UCataclysmSkillEffects::IsDead(Member) || Member->IsBoss()
			|| Member->GetGenericTeamId() != GetGenericTeamId())
		{
			continue;
		}
		const ECataclysmDungeonCreature Kind = Member->SquadKind();
		if (Kind != ECataclysmDungeonCreature::Centurion && Kind != ECataclysmDungeonCreature::Gatekeeper)
		{
			ByKind.FindOrAdd(Kind).Add(Member);
		}
	}
	// IN A FIXED ORDER WITHIN EACH KIND, so a member keeps its place from one step to the next.
	for (TPair<ECataclysmDungeonCreature, TArray<ACataclysmWarCreatureCharacter*>>& Kind : ByKind)
	{
		Kind.Value.Sort([](const ACataclysmWarCreatureCharacter& A, const ACataclysmWarCreatureCharacter& B)
						{ return A.GetUniqueID() < B.GetUniqueID(); });
	}
	const auto CountOf = [&ByKind](ECataclysmDungeonCreature Kind)
	{
		const TArray<ACataclysmWarCreatureCharacter*>* Found = ByKind.Find(Kind);
		return Found ? Found->Num() : 0;
	};
	FCataclysmFloorPopulator::FWarSquadShape Living;
	Living.Shieldbearers = CountOf(ECataclysmDungeonCreature::Shieldbearer);
	Living.Archers = CountOf(ECataclysmDungeonCreature::Archer);
	Living.Gunners = CountOf(ECataclysmDungeonCreature::Gunner);
	Living.Legionaries = CountOf(ECataclysmDungeonCreature::Legionary);
	Living.Divers = CountOf(ECataclysmDungeonCreature::Diver);

	// NO SHIELDBEARER, NO FORMATION: ruling 9 and its answer Q1.
	if (Living.Shieldbearers <= 0)
	{
		bFormationActive = false;
		FormationOffsets.Reset();
		FormationTarget = nullptr;
		bTargetStandsStill = false;
		TargetStillSinceSeconds = -1.0;
		return;
	}

	const FVector2D TargetAt(Target->GetActorLocation());
	if (!bSameFight)
	{
		// IT FORMS WHERE ITS SHIELD LINE STANDS, facing its target.
		FVector2D Sum = FVector2D::ZeroVector;
		for (const ACataclysmWarCreatureCharacter* Shield : ByKind[ECataclysmDungeonCreature::Shieldbearer])
		{
			Sum += FVector2D(Shield->GetActorLocation());
		}
		FormationAnchor = Sum / Living.Shieldbearers;
		const FVector2D Facing = TargetAt - FormationAnchor;
		FormationYawDegrees = Facing.IsNearlyZero() ? GetActorRotation().Yaw
													: FMath::RadiansToDegrees(FMath::Atan2(Facing.Y, Facing.X));
		FormationSteppedAtSeconds = Now;
		TargetStillSinceSeconds = -1.0;
		// ITS FIRST ORDER COMES `FirstOrderSeconds` AFTER IT FORMS ON A TARGET (F2).
		NextOrderAtSeconds = World->GetTimeSeconds() + FCataclysmWarOrderRules::FirstOrderSeconds;
	}

	// IT HOLDS AT A SHIELDBEARER'S SWING REACH FROM ITS TARGET (ruling 3), and goes at its slowest member's pace
	// (ruling 10; the leader's own walk counts too).
	const ACataclysmWarCreatureCharacter* FrontShield = ByKind[ECataclysmDungeonCreature::Shieldbearer][0];
	const float HoldCm = ACataclysmEnemyController::ReachAgainstCm(FrontShield, Target);
	float PaceCmPerSecond = GetCharacterMovement() ? GetCharacterMovement()->MaxWalkSpeed : 0.0f;
	for (const TPair<ECataclysmDungeonCreature, TArray<ACataclysmWarCreatureCharacter*>>& Kind : ByKind)
	{
		for (const ACataclysmWarCreatureCharacter* Member : Kind.Value)
		{
			if (const UCharacterMovementComponent* Walk = Member->GetCharacterMovement())
			{
				PaceCmPerSecond = FMath::Min(PaceCmPerSecond, Walk->MaxWalkSpeed);
			}
		}
	}
	FVector2D Toward = TargetAt - FormationAnchor;
	if (Toward.IsNearlyZero())
	{
		Toward = FCataclysmWarFormationRules::Rotate(FVector2D(1.0, 0.0), FormationYawDegrees);
	}
	Toward.Normalize();
	const float GoalYaw = FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X));
	const FVector2D Goal = TargetAt - Toward * HoldCm;

	// ON A FLOOR, ALONG ITS GRID, so the centre point never crosses rock; in a world with no floor, straight.
	if (!bFormationFloorSought || FormationFloor.IsStale())
	{
		bFormationFloorSought = true;
		FormationFloor = nullptr;
		for (TActorIterator<ACataclysmDungeonFloor> It(const_cast<UWorld*>(World)); It; ++It)
		{
			if (IsValid(*It) && It->IsBuilt())
			{
				FormationFloor = *It;
				break;
			}
		}
	}
	const ACataclysmDungeonFloor* Floor = FormationFloor.Get();
	const float CellCm = FCataclysmFloorGenerator::CellSizeCm;
	FVector2D Aim = Goal;
	float FreeWidthCm = FCataclysmWarFormationRules::UnlimitedWidthCm;
	const auto ToCells = [Floor, CellCm](const FVector2D& Where)
	{
		const FCataclysmFloorPlan& Plan = Floor->GetPlan();
		const FVector2D Offset = Where - FVector2D(Floor->GetActorLocation());
		return FVector2D(Offset.X / CellCm + (Plan.Width - 1) * 0.5 + 0.5, Offset.Y / CellCm + (Plan.Height - 1) * 0.5 + 0.5);
	};
	const auto FromCells = [Floor, CellCm](const FVector2D& Cells)
	{
		const FCataclysmFloorPlan& Plan = Floor->GetPlan();
		return FVector2D(Floor->GetActorLocation())
			+ FVector2D((Cells.X - 0.5 - (Plan.Width - 1) * 0.5) * CellCm, (Cells.Y - 0.5 - (Plan.Height - 1) * 0.5) * CellCm);
	};
	if (Floor && CellCm > 0.0f)
	{
		Aim = FromCells(FCataclysmWarFormationRules::AimOnTheGrid(Floor->GetPlan(), ToCells(FormationAnchor),
																	ToCells(Goal)));
	}
	FCataclysmWarFormationRules::StepAnchor(FormationAnchor, FormationYawDegrees, Aim, GoalYaw, PaceCmPerSecond,
										   Now - FormationSteppedAtSeconds);
	if (Floor && CellCm > 0.0f)
	{
		const FVector2D Across = FCataclysmWarFormationRules::Rotate(FVector2D(0.0, 1.0), FormationYawDegrees);
		FreeWidthCm = CellCm * FCataclysmWarFormationRules::FreeWidthAcrossCells(
			Floor->GetPlan(), ToCells(FormationAnchor), Across, FCataclysmWarFormationRules::UnlimitedWidthCm / CellCm);
	}

	// DOES ITS TARGET STAND STILL IN FRONT OF THE LINE? Checked on this step, so the 2.0 s is seen up to one step late,
	// 0.25 s: a judgement the coordinating session accepted on 2026-12-13.
	bTargetStandsStill = FCataclysmWarFormationRules::UpdateStandingStill(
		TargetStillAt, TargetStillSinceSeconds, TargetAt, FormationAnchor, FormationYawDegrees, World->GetTimeSeconds());

	const float CapsuleRadiusCm = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleRadius() : 48.0f;
	const FCataclysmWarFormation Formation =
		FCataclysmWarFormationRules::ArrangeWarSquad(Living, /*bLeader=*/true, FreeWidthCm, CapsuleRadiusCm);
	FormationOffsets.Reset();
	for (const TPair<ECataclysmDungeonCreature, TArray<ACataclysmWarCreatureCharacter*>>& Kind : ByKind)
	{
		for (int32 Index = 0; Index < Kind.Value.Num(); ++Index)
		{
			FVector2D Offset;
			if (Formation.PlaceOf(Kind.Key, Index, Offset))
			{
				FormationOffsets.Add(Kind.Value[Index], Offset);
			}
		}
	}
	FVector2D Own;
	if (Formation.PlaceOf(ECataclysmDungeonCreature::Centurion, 0, Own))
	{
		FormationOffsets.Add(this, Own);
	}
	FormationShape = Formation.Shape;
	FormationTarget = Target;
	FormationSteppedAtSeconds = Now;
	bFormationActive = true;

	const TArray<ACataclysmWarCreatureCharacter*>* Archers = ByKind.Find(ECataclysmDungeonCreature::Archer);
	const TArray<ACataclysmWarCreatureCharacter*>* Shields = ByKind.Find(ECataclysmDungeonCreature::Shieldbearer);
	TArray<ACataclysmWarCreatureCharacter*> Ranged;
	for (const TPair<ECataclysmDungeonCreature, TArray<ACataclysmWarCreatureCharacter*>>& Kind : ByKind)
	{
		if (FCataclysmWarOrderRules::ObeysFocus(Kind.Key))
		{
			Ranged.Append(Kind.Value);
		}
	}
	StepOrders(Target, Archers ? *Archers : TArray<ACataclysmWarCreatureCharacter*>(),
			   Shields ? *Shields : TArray<ACataclysmWarCreatureCharacter*>(), Ranged, World->GetTimeSeconds());
}

void ACataclysmWarCreatureCharacter::StepOrders(const AActor* Target,
												const TArray<ACataclysmWarCreatureCharacter*>& Archers,
												const TArray<ACataclysmWarCreatureCharacter*>& Shields,
												const TArray<ACataclysmWarCreatureCharacter*>& Ranged,
												double NowSeconds)
{
	// ONE ORDER AN INTERVAL, the clock running whether or not one could be called, so a squad that can call nothing or
	// a target out of reach waits for the next interval rather than calling the moment it could (F1). A thousandth of a
	// second early counts, so a step taken at the due time is not lost to rounding.
	if (NextOrderAtSeconds < 0.0 || NowSeconds + 1.0e-3 < NextOrderAtSeconds)
	{
		return;
	}
	NextOrderAtSeconds += FCataclysmWarOrderRules::OrderIntervalSeconds;
	if (NextOrderAtSeconds <= NowSeconds)
	{
		NextOrderAtSeconds = NowSeconds + FCataclysmWarOrderRules::OrderIntervalSeconds;
	}

	// ONLY WITH THE TARGET WITHIN `OrderReachCm` OF THE LEADER (F6 of slice S4a), for every order.
	if (!IsValid(Target)
		|| FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > FCataclysmWarOrderRules::OrderReachCm)
	{
		return;
	}

	// THE NEXT ORDER IN THE ROTATION THAT CAN ACT NOW (F8 of slice S4b): Volley, Advance, Hold the line. One that
	// cannot is passed over at this same call. The Volley needs a living Archer, the Advance its target inside the
	// lane it would sweep, the hold a living Shieldbearer.
	const float LaneWidthCm = FCataclysmWarOrderRules::AdvanceLaneWidthCm(Shields.Num());
	for (int32 Step = 0; Step < FCataclysmWarOrderRules::RotationLength; ++Step)
	{
		const int32 Index = (NextOrderInRotation + Step) % FCataclysmWarOrderRules::RotationLength;
		bool bCalled = false;
		switch (FCataclysmWarOrderRules::Rotation[Index])
		{
		case ECataclysmWarOrder::Volley:
			bCalled = !Archers.IsEmpty() && CallVolley(Target, Archers, NowSeconds);
			break;
		case ECataclysmWarOrder::Advance:
			bCalled = !Shields.IsEmpty()
				&& FCataclysmWarOrderRules::InAdvanceLane(FVector2D(Target->GetActorLocation()), FormationAnchor,
														  FormationYawDegrees, LaneWidthCm)
				&& CallAdvance(Shields, NowSeconds);
			break;
		case ECataclysmWarOrder::Hold:
			bCalled = !Shields.IsEmpty() && CallHold(Shields, NowSeconds);
			break;
		case ECataclysmWarOrder::Focus:
			bCalled = !Ranged.IsEmpty() && CallFocus(Target, Ranged, NowSeconds);
			break;
		}
		if (bCalled)
		{
			NextOrderInRotation = (Index + 1) % FCataclysmWarOrderRules::RotationLength;
			++OrdersCalled;
			PlayOrderClip();
			return;
		}
	}
}

bool ACataclysmWarCreatureCharacter::CallVolley(const AActor* Target,
												const TArray<ACataclysmWarCreatureCharacter*>& Archers,
												double NowSeconds)
{
	// FIXED WHEN CALLED AND DRAWN AT ONCE, the general telegraph rule: it lands where its circle was drawn, not where
	// the player has gone. ONE CIRCLE AIMED AT THE PLAYER, the proposal's difference from Artillery Barrage. NO COVER:
	// the arrows fall from above, which is not the horizontal blast the owner's cover rule was made for (a judgement).
	const FVector Where = ACataclysmEnemyController::FloorUnder(this, Target->GetActorLocation());
	const double LandsAt = NowSeconds + FCataclysmWarOrderRules::VolleyWarningSeconds;
	LastVolleyAt = Where;
	LastVolleyMarker = ACataclysmTelegraphMarker::ShowCircle(this, Where, FCataclysmWarOrderRules::VolleyRadiusCm,
															 FCataclysmWarOrderRules::VolleyWarningSeconds);
	++VolleysCalled;
	const TSharedPtr<bool> ArrowsToDrop = MakeShared<bool>(true);
	for (ACataclysmWarCreatureCharacter* Archer : Archers)
	{
		Archer->VolleyAt = Where;
		Archer->VolleyLandsAtSeconds = LandsAt;
		Archer->VolleyArrowsToDrop = ArrowsToDrop;
		Archer->PlayOrderClip();
	}
	UE_LOG(LogCataclysm, Log, TEXT("War squad %d: its leader %s calls a Volley of %d Archers on %s, landing in %.1f s."),
		   PackGroup, *GetName(), Archers.Num(), *Target->GetName(), FCataclysmWarOrderRules::VolleyWarningSeconds);
	return true;
}

bool ACataclysmWarCreatureCharacter::CallAdvance(const TArray<ACataclysmWarCreatureCharacter*>& Shields,
												 double NowSeconds)
{
	// THE LANE IS FIXED WHEN CALLED AND DRAWN AT ONCE, from the shield line forward, as wide as the line and a metre
	// past each end (F3, F4).
	const float WidthCm = FCataclysmWarOrderRules::AdvanceLaneWidthCm(Shields.Num());
	const FVector2D Facing = FCataclysmWarFormationRules::Rotate(FVector2D(1.0, 0.0), FormationYawDegrees);
	const FVector LineAt = ACataclysmEnemyController::FloorUnder(
		this, FVector(FormationAnchor, Shields[0]->GetActorLocation().Z));
	const FVector LaneEnd = LineAt + FVector(Facing * FCataclysmWarOrderRules::AdvanceDepthCm, 0.0);
	LastAdvanceLineAt = FormationAnchor;
	LastAdvanceMarker = ACataclysmTelegraphMarker::ShowLine(this, LineAt, LaneEnd, WidthCm * 0.5f,
															FCataclysmWarOrderRules::AdvanceWarningSeconds);
	++AdvancesCalled;

	TArray<TWeakObjectPtr<ACataclysmWarCreatureCharacter>> Line;
	for (ACataclysmWarCreatureCharacter* Shield : Shields)
	{
		Line.Emplace(Shield);
	}
	for (ACataclysmWarCreatureCharacter* Shield : Shields)
	{
		Shield->AdvanceLandsAtSeconds = NowSeconds + FCataclysmWarOrderRules::AdvanceWarningSeconds;
		Shield->AdvanceLineAt = FormationAnchor;
		Shield->AdvanceYawDegrees = FormationYawDegrees;
		Shield->AdvanceWidthCm = WidthCm;
		Shield->AdvanceLine = Line;
		Shield->PlayOrderClip();
	}
	UE_LOG(LogCataclysm, Log, TEXT("War squad %d: its leader %s calls an Advance of %d Shieldbearers, landing in %.1f s."),
		   PackGroup, *GetName(), Shields.Num(), FCataclysmWarOrderRules::AdvanceWarningSeconds);
	return true;
}

bool ACataclysmWarCreatureCharacter::CallHold(const TArray<ACataclysmWarCreatureCharacter*>& Shields,
											  double NowSeconds)
{
	++HoldsCalled;
	for (ACataclysmWarCreatureCharacter* Shield : Shields)
	{
		Shield->BeginHold(NowSeconds);
	}
	UE_LOG(LogCataclysm, Log, TEXT("War squad %d: its leader %s calls Hold the line on %d Shieldbearers for %.1f s."),
		   PackGroup, *GetName(), Shields.Num(), FCataclysmWarOrderRules::HoldSeconds);
	return true;
}

bool ACataclysmWarCreatureCharacter::CallFocus(const AActor* Target,
											   const TArray<ACataclysmWarCreatureCharacter*>& Ranged, double NowSeconds)
{
	// THE PLAYER'S MINIONS AND THRALLS, GADGETS AND TRAPS INCLUDED (G2): everything `UCataclysmCommand` says follows the
	// player the squad is fighting. When the squad's target is itself one of them, its commander is the player.
	const AActor* Player = UCataclysmCommand::TopCommanderOf(Target);
	if (!Player)
	{
		Player = Target;
	}
	// THE ONE NEAREST THE FORMATION'S CENTRE POINT (G3), within `FocusReachCm` of it (G4), and on the other side.
	AActor* Chosen = nullptr;
	double ChosenCm = 0.0;
	for (AActor* Minion : UCataclysmCommand::ThingsCommandedBy(Player))
	{
		if (!IsValid(Minion) || UCataclysmSkillEffects::IsDead(Minion) || !UCataclysmTargeting::IsHostileTo(Minion, this))
		{
			continue;
		}
		const double Cm = FVector2D::Distance(FVector2D(Minion->GetActorLocation()), FormationAnchor);
		if (Cm > FCataclysmWarOrderRules::FocusReachCm)
		{
			continue;
		}
		if (!Chosen || Cm < ChosenCm)
		{
			Chosen = Minion;
			ChosenCm = Cm;
		}
	}
	if (!Chosen)
	{
		return false;
	}

	// SEEN WHILE IT LASTS (G6): a 1 m ring round the minion in the telegraph's own red, so it reads as targeted and is
	// told apart from the hold's violet. Its lifespan is the Focus's, so it goes even if every member that obeys dies.
	ACataclysmTelegraphMarker* Ring = ACataclysmTelegraphMarker::ShowAuraRing(
		this, ACataclysmEnemyController::FloorUnder(this, Chosen->GetActorLocation()),
		ACataclysmTelegraphMarker::SmallestUsefulRadiusCm, ACataclysmTelegraphMarker::DesignedRingHex);
	if (Ring)
	{
		Ring->SetLifeSpan(FCataclysmWarOrderRules::FocusSeconds);
	}
	LastFocusTarget = Chosen;
	LastFocusRing = Ring;
	++FocusesCalled;
	for (ACataclysmWarCreatureCharacter* Member : Ranged)
	{
		Member->FocusTarget = Chosen;
		Member->FocusEndsAtSeconds = NowSeconds + FCataclysmWarOrderRules::FocusSeconds;
		Member->FocusRing = Ring;
	}
	UE_LOG(LogCataclysm, Log, TEXT("War squad %d: its leader %s calls a Focus of %d ranged members on %s for %.1f s."),
		   PackGroup, *GetName(), Ranged.Num(), *Chosen->GetName(), FCataclysmWarOrderRules::FocusSeconds);
	return true;
}

AActor* ACataclysmWarCreatureCharacter::FocusedTarget() const
{
	const UWorld* World = GetWorld();
	AActor* Minion = FocusTarget.Get();
	if (!World || FocusEndsAtSeconds < 0.0 || World->GetTimeSeconds() + 1.0e-3 >= FocusEndsAtSeconds
		|| !IsValid(Minion) || UCataclysmSkillEffects::IsDead(Minion))
	{
		return nullptr;
	}
	return Minion;
}

void ACataclysmWarCreatureCharacter::EndFocusIfDue()
{
	if (FocusEndsAtSeconds < 0.0)
	{
		return;
	}
	ACataclysmTelegraphMarker* Ring = FocusRing.Get();
	if (AActor* Minion = FocusedTarget())
	{
		if (Ring)
		{
			Ring->SetActorLocation(ACataclysmEnemyController::FloorUnder(this, Minion->GetActorLocation()));
		}
		return;
	}
	FocusEndsAtSeconds = -1.0;
	FocusTarget = nullptr;
	FocusRing = nullptr;
	if (Ring)
	{
		Ring->Dismiss();
	}
}

bool ACataclysmWarCreatureCharacter::HoldsTheLine() const
{
	const UWorld* World = GetWorld();
	return World && HoldEndsAtSeconds >= 0.0 && World->GetTimeSeconds() < HoldEndsAtSeconds;
}

void ACataclysmWarCreatureCharacter::BeginHold(double NowSeconds)
{
	UAbilitySystemComponent* Own = UCataclysmTargeting::AbilitySystemOf(this);
	if (!Own)
	{
		return;
	}
	const FGameplayAttribute Resistance = UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute();
	// ITS OWN RESISTANCE IS KEPT ONCE, at the start of a hold, and the higher of the two is held: a Shieldbearer with
	// Unyielding is at 100 already and stays there.
	if (HoldEndsAtSeconds < 0.0)
	{
		ResistanceBeforeHold = Own->GetNumericAttributeBase(Resistance);
	}
	Own->SetNumericAttributeBase(Resistance,
								 FMath::Max(ResistanceBeforeHold, FCataclysmWarOrderRules::HoldCrowdControlResistance));
	HoldEndsAtSeconds = NowSeconds + FCataclysmWarOrderRules::HoldSeconds;

	// SEEN, as every order is: a ring round it for the whole hold, and its helmet closing.
	if (ACataclysmTelegraphMarker* Ring = HoldRing.Get())
	{
		Ring->Dismiss();
	}
	HoldRing = ACataclysmTelegraphMarker::ShowAuraRing(
		this, ACataclysmEnemyController::FloorUnder(this, GetActorLocation()),
		ACataclysmTelegraphMarker::SmallestUsefulRadiusCm, ACataclysmPsykerCharacter::PsychicPressureRingColourHex);
	if (const UWorld* World = GetWorld())
	{
		HoldClipAskedAtSeconds = World->GetTimeSeconds();
	}
	if (HoldAnimation)
	{
		PlayOneShot(HoldAnimation);
	}
}

void ACataclysmWarCreatureCharacter::EndHoldIfDue()
{
	const UWorld* World = GetWorld();
	if (!World || HoldEndsAtSeconds < 0.0)
	{
		return;
	}
	if (World->GetTimeSeconds() + 1.0e-3 < HoldEndsAtSeconds)
	{
		// THE RING GOES WITH IT while it holds.
		if (ACataclysmTelegraphMarker* Ring = HoldRing.Get())
		{
			Ring->SetActorLocation(ACataclysmEnemyController::FloorUnder(this, GetActorLocation()));
		}
		return;
	}
	HoldEndsAtSeconds = -1.0;
	if (UAbilitySystemComponent* Own = UCataclysmTargeting::AbilitySystemOf(this))
	{
		Own->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(),
									 ResistanceBeforeHold);
	}
	if (ACataclysmTelegraphMarker* Ring = HoldRing.Get())
	{
		Ring->Dismiss();
	}
	HoldRing = nullptr;
}

int32 ACataclysmWarCreatureCharacter::LandAdvanceIfDue()
{
	const UWorld* World = GetWorld();
	if (!World || AdvanceLandsAtSeconds < 0.0 || World->GetTimeSeconds() + 1.0e-3 < AdvanceLandsAtSeconds)
	{
		return 0;
	}
	AdvanceLandsAtSeconds = -1.0;
	LastAdvanceBlows = 0;
	LastAdvanceBlowDamage = 0.0f;
	if (UCataclysmSkillEffects::IsDead(this))
	{
		return 0;
	}
	// THE FIRST SHIELDBEARER ALIVE LANDS IT FOR THE WHOLE LINE, so each target is struck once (F7).
	for (const TWeakObjectPtr<ACataclysmWarCreatureCharacter>& Mate : AdvanceLine)
	{
		if (ACataclysmWarCreatureCharacter* Other = Mate.Get())
		{
			Other->AdvanceLandsAtSeconds = -1.0;
		}
	}

	const FVector2D Facing = FCataclysmWarFormationRules::Rotate(FVector2D(1.0, 0.0), AdvanceYawDegrees);
	const UAbilitySystemComponent* Own = UCataclysmTargeting::AbilitySystemOf(this);
	const float Damage = Own ? FMath::Max(0.0f, Own->GetNumericAttribute(
											  UCataclysmCombatAttributeSet::GetAttackDamageAttribute()))
			* FCataclysmWarOrderRules::AdvanceShieldbearerHits
						 : 0.0f;
	LastAdvanceBlowDamage = Damage;
	FCataclysmHitDelivery Shove;
	Shove.bIsArea = true;
	Shove.bCannotCriticallyStrike = true;
	Shove.BlowName = FName(TEXT("Advance"));

	const FVector2D Middle = AdvanceLineAt + Facing * (FCataclysmWarOrderRules::AdvanceDepthCm * 0.5f);
	const float Reach = FMath::Sqrt(FMath::Square(FCataclysmWarOrderRules::AdvanceDepthCm * 0.5f)
									+ FMath::Square(AdvanceWidthCm * 0.5f));
	for (AActor* Hit : UCataclysmTargeting::FindEnemiesInSphere(World, this, FVector(Middle, GetActorLocation().Z),
																 Reach))
	{
		const FVector2D At(Hit->GetActorLocation());
		if (!FCataclysmWarOrderRules::InAdvanceLane(At, AdvanceLineAt, AdvanceYawDegrees, AdvanceWidthCm))
		{
			continue;
		}
		if (Damage > 0.0f && UCataclysmSkillEffects::ApplyDirectDamage(this, Hit, Damage, Shove))
		{
			++LastAdvanceBlows;
		}
		// STRAIGHT AWAY FROM THE LINE, measured from the point on the line behind it, so every target goes the line's
		// way and not away from the one Shieldbearer that lands it. Every immunity to being moved applies (ruled "Yes,
		// both push", the player's immunity clauses for being moved applying).
		const double Along = FVector2D::DotProduct(At - AdvanceLineAt, Facing);
		const FVector2D OnTheLine = At - Facing * Along;
		UCataclysmSkillEffects::ApplyKnockbackFrom(this, Hit, FVector(OnTheLine, Hit->GetActorLocation().Z),
												   FCataclysmWarOrderRules::AdvancePushCm);
	}

	// AND THE LINE STEPS FORWARD, its members walking to their new places.
	if (ACataclysmWarCreatureCharacter* Leader = SquadLeader())
	{
		Leader->StepAnchorBy(Facing * FCataclysmWarOrderRules::AdvanceStepCm);
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s landed its line's Advance: %d blows of %.0f."), *GetName(), LastAdvanceBlows,
		   Damage);
	return LastAdvanceBlows;
}

void ACataclysmWarCreatureCharacter::StepAnchorBy(const FVector2D& Offset)
{
	const FVector2D To = FormationAnchor + Offset;
	if (const ACataclysmDungeonFloor* Floor = FormationFloor.Get())
	{
		const float CellCm = FCataclysmFloorGenerator::CellSizeCm;
		const FCataclysmFloorPlan& Plan = Floor->GetPlan();
		const auto ToCells = [Floor, CellCm, &Plan](const FVector2D& Where)
		{
			const FVector2D Off = Where - FVector2D(Floor->GetActorLocation());
			return FVector2D(Off.X / CellCm + (Plan.Width - 1) * 0.5 + 0.5, Off.Y / CellCm + (Plan.Height - 1) * 0.5 + 0.5);
		};
		if (CellCm > 0.0f && !FCataclysmWarFormationRules::LineCrossesOnlyFloor(Plan, ToCells(FormationAnchor), ToCells(To)))
		{
			return;
		}
	}
	FormationAnchor = To;
}

void ACataclysmWarCreatureCharacter::PlayOrderClip()
{
	if (const UWorld* World = GetWorld())
	{
		OrderClipAskedAtSeconds = World->GetTimeSeconds();
	}
	if (OrderAnimation)
	{
		PlayOneShot(OrderAnimation);
	}
}

bool ACataclysmWarCreatureCharacter::DrawsAVolley() const
{
	const UWorld* World = GetWorld();
	return World && VolleyLandsAtSeconds >= 0.0 && World->GetTimeSeconds() < VolleyLandsAtSeconds;
}

int32 ACataclysmWarCreatureCharacter::DropVolleyArrowsIfDue(double NowSeconds)
{
	// A SHARED FLAG STILL SET, A LIVING ARCHER, AND THE MOMENT COME: the same 1.0e-3 s allowance `LandVolleyIfDue` gives
	// the landing. Not after it lands: an Archer that first looks at or past the landing drops nothing.
	if (!VolleyArrowsToDrop.IsValid() || !*VolleyArrowsToDrop || VolleyLandsAtSeconds < 0.0
		|| UCataclysmSkillEffects::IsDead(this)
		|| NowSeconds + 1.0e-3 < VolleyLandsAtSeconds - ACataclysmProjectile::SecondsToFall)
	{
		return 0;
	}
	const float Seconds = static_cast<float>(VolleyLandsAtSeconds - NowSeconds);
	if (Seconds <= 0.0f)
	{
		return 0;
	}
	*VolleyArrowsToDrop = false;
	const int32 Made = FCataclysmFallingArrow::Rain(
		this,
		FCataclysmFallingArrow::SpreadInCircle(VolleyAt, FCataclysmWarOrderRules::VolleyRadiusCm,
											   FCataclysmFallingArrow::SquadVolleyArrows),
		GetActorLocation(), Seconds, VolleyArrowsFalling);
	UE_LOG(LogCataclysm, Log, TEXT("%s drops its Volley's %d arrows, landing in %.2f s."), *GetName(), Made, Seconds);
	return Made;
}

int32 ACataclysmWarCreatureCharacter::LandVolleyIfDue()
{
	const UWorld* World = GetWorld();
	if (World && VolleyLandsAtSeconds >= 0.0)
	{
		DropVolleyArrowsIfDue(World->GetTimeSeconds());
	}
	if (!World || VolleyLandsAtSeconds < 0.0 || World->GetTimeSeconds() + 1.0e-3 < VolleyLandsAtSeconds)
	{
		return 0;
	}
	VolleyLandsAtSeconds = -1.0;
	// ITS ARROWS ARE LET GO RATHER THAN TAKEN AWAY: they land with it.
	VolleyArrowsToDrop.Reset();
	VolleyArrowsFalling.Reset();
	LastVolleyBlows = 0;
	LastVolleyBlowDamage = 0.0f;
	if (UCataclysmSkillEffects::IsDead(this))
	{
		return 0;
	}
	// ITS OWN HITS, READ AS IT LANDS, as Artillery Barrage reads its caller's. AN AREA BLOW, which cannot be evaded and
	// can be blocked, NEVER A CRITICAL STRIKE (the figure is hits banked), AND NAMED, so the hit log does not call it
	// "attack".
	const UAbilitySystemComponent* Own = UCataclysmTargeting::AbilitySystemOf(this);
	const float Damage = Own ? FMath::Max(0.0f, Own->GetNumericAttribute(
											  UCataclysmCombatAttributeSet::GetAttackDamageAttribute()))
			* FCataclysmWarOrderRules::VolleyArcherHits
						 : 0.0f;
	LastVolleyBlowDamage = Damage;
	if (Damage > 0.0f)
	{
		FCataclysmHitDelivery Arrows;
		Arrows.bIsArea = true;
		Arrows.bCannotCriticallyStrike = true;
		Arrows.BlowName = FName(TEXT("Volley"));
		for (AActor* Hit :
			 UCataclysmTargeting::FindEnemiesInSphere(World, this, VolleyAt, FCataclysmWarOrderRules::VolleyRadiusCm))
		{
			if (UCataclysmSkillEffects::ApplyDirectDamage(this, Hit, Damage, Arrows))
			{
				++LastVolleyBlows;
			}
		}
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s's share of a Volley landed: %d blows of %.0f."), *GetName(), LastVolleyBlows,
		   Damage);
	return LastVolleyBlows;
}

void ACataclysmWarCreatureCharacter::HandleDeath()
{
	// THE SQUAD IS READ BEFORE THE DEATH IS MARKED, and afresh, so a member that arrived in the last second is told too.
	const bool bLedASquad = IsSquadLeader() && !UCataclysmSkillEffects::IsDead(this);
	TArray<TWeakObjectPtr<ACataclysmWarCreatureCharacter>> Told;
	if (bLedASquad)
	{
		SquadmatesFoundAt = -1.0f;
		Told = Squadmates();
	}
	Super::HandleDeath();
	if (!bLedASquad || !UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}

	// ITS SQUAD BECOMES INDIVIDUALS, and none of them starts an attack for `LeaderFallPauseSeconds` (ruling 8). The
	// formation ends because it has no leader; a wind-up already under way still lands, because the brain lands it
	// before it asks `HoldsFireAfterItsLeaderFell`.
	bFormationActive = false;
	FormationOffsets.Reset();
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	for (const TWeakObjectPtr<ACataclysmWarCreatureCharacter>& Mate : Told)
	{
		if (ACataclysmWarCreatureCharacter* Member = Mate.Get();
			IsValid(Member) && !UCataclysmSkillEffects::IsDead(Member) && !Member->IsBoss())
		{
			Member->LeaderFellAtSeconds = Now;
		}
	}
	UE_LOG(LogCataclysm, Log, TEXT("War squad %d: its leader %s fell; %d members start no attack for %.1f s"),
		   PackGroup, *GetName(), Told.Num(), FCataclysmWarFormationRules::LeaderFallPauseSeconds);
}
