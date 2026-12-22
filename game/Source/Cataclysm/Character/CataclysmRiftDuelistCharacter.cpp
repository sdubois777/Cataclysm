// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmRiftDuelistCharacter.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"

const TCHAR* ACataclysmRiftDuelistCharacter::BodyMeshPathInUse =
	TEXT("/Game/Alien5Remake/Mesh/SK_Alien5Remake.SK_Alien5Remake");

const TCHAR* ACataclysmRiftDuelistCharacter::AnimationFolderPath = TEXT("/Game/Alien5Remake/Animations");

// TWO CUTS OF EVERYTHING ROUND IT, both swords' reach and no projectile: melee, the Diver's dive's tags.
const TCHAR* ACataclysmRiftDuelistCharacter::TwinCutTags = TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee");

ACataclysmRiftDuelistCharacter::ACataclysmRiftDuelistCharacter()
{
	ArchetypeRow = TEXT("Rift_Duelist");

	CreatureLabel = TEXT("Rift Duelist");
	BodyMeshPath = BodyMeshPathInUse;
	AnimationFolder = AnimationFolderPath;
	// `Iddle1` (the pack's spelling) is 16.067 s and `Run2` 0.600 s. Lengths read from each clip, 2026-12-21.
	IdleClipName = TEXT("Anim_Iddle1_Alien5Remake");
	JogClipName = TEXT("Anim_Run2_Alien5Remake");
	// 0.400 and 0.967 s, both inside the 1.2 s interval at their authored speed, so each strikes when it was measured to.
	SwingClipNames = {TEXT("Anim_Attack3_Alien5Remake"), TEXT("Anim_Kick_Alien5Remake")};
	SwingStrikeSeconds = {QuickCutStrikeSeconds, KickStrikeSeconds};
	// 2.133 and 3.667 s, inside UCataclysmEnemyDeath::LongestCorpseSeconds's 4.
	DeathClipNames = {TEXT("Anim_Dead1_Alien5Remake"), TEXT("Anim_Dead2_Alien5Remake")};
	// ONE ABILITY, AND ITS CLIP IS THE ROLL, lined up by the shared class to end as the wind-up does. Its two cuts' clips
	// are started by `StepItsOwnRules` and loaded by `LoadItsOtherClips`.
	AbilityClipNames = {TEXT("Anim_Roll_Alien5Remake")};
	AbilityReleaseSeconds = {RollClipSeconds};
	CapsuleHalfHeightCm = RiftDuelistCapsuleHalfHeight;
	// THE PACK HAS TWO HIT REACTIONS: `Gethit1` (0.933 s) for a blow from in front or behind, `Gethit2` (1.033 s) for one
	// from either side. A judgement; the two were not told apart by side.
	SetHitReactionClipsIn(AnimationFolderPath, TEXT("Anim_Gethit1_Alien5Remake"), TEXT("Anim_Gethit1_Alien5Remake"),
						  TEXT("Anim_Gethit2_Alien5Remake"), TEXT("Anim_Gethit2_Alien5Remake"));

	MeleeReachCm = DesignedMeleeReachCm;
	AttackIntervalSeconds = DesignedAttackIntervalSeconds;
	ResistancePercent = DesignedResistancePercent;
	CritChancePercent = DesignedCritChancePercent;
	CritMultiplierPercent = DesignedCritMultiplierPercent;
	EvasionPercent = DesignedEvasionPercent;
	EnergyShieldFraction = DesignedEnergyShieldFraction;
	NoticeRadiusCm = RiftDuelistNoticeRadiusCm;

	GetCapsuleComponent()->InitCapsuleSize(RiftDuelistCapsuleRadius, RiftDuelistCapsuleHalfHeight);
	GetCharacterMovement()->MaxWalkSpeed = DesignedWalkSpeedCmPerSecond;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, DesignedTurnRateDegreesPerSecond, 0.0f);
}

float ACataclysmRiftDuelistCharacter::DesignedSecondsBetweenAttacks() const
{
	return DesignedAttackIntervalSeconds;
}

void ACataclysmRiftDuelistCharacter::LoadItsOtherClips()
{
	FirstCutAnimation = LoadClip(TEXT("Anim_Attack1_Alien5Remake"));
	SecondCutAnimation = LoadClip(TEXT("Anim_Attack2_Alien5Remake"));
}

void ACataclysmRiftDuelistCharacter::AttackTarget(AActor* Target)
{
	// THE QUICK CUT: one target at a sword's reach, the cut and the kick in turn, the base class's blow when it connects.
	PlaySwingAt(Target);
}

TArray<FCataclysmEnemyAbility> ACataclysmRiftDuelistCharacter::EnemyAbilities() const
{
	FCataclysmEnemyAbility Cut;
	Cut.Name = TEXT("Twin Cut");
	Cut.MinRangeCm = 0.0f;
	Cut.MaxRangeCm = TwinCutRangeCm;
	Cut.CooldownSeconds = TwinCutCooldownSeconds;
	Cut.WindUpSeconds = TwinCutWindUpSeconds;
	Cut.DamagePercent = TwinCutDamagePercent;
	Cut.Shape = ECataclysmSkillShape::Movement;
	Cut.bArcsOntoItsTarget = false;
	Cut.MarkerRadiusCm = TwinCutRadiusCm;
	// ITS BRAIN WOULD MARK A CHARGE'S LANE; IT MARKS THE CIRCLE IT CUTS ITSELF, in `BeginEnemyAbilityWindUp`.
	Cut.bDrawsNoMarker = true;

	// HELD BACK WHILE IT HAS STILL TO GET ROUND TO ITS TARGET'S SIDE, by giving it a phase no fight reaches, as the bosses
	// hold back theirs. ASKED OF THE TARGET ITS BRAIN HAS NOW, which the brain sets before it chooses, so the pass on
	// which the circling ends is the pass the attack may begin.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (const AActor* Target = Brain ? Brain->CurrentTarget.Get() : nullptr; Target && HoldsTheTwinCutBack(*Target))
	{
		Cut.Phase = PhaseNeverReached;
	}
	return {Cut};
}

// ---- Running round to its target's side ----------------------------------------------------------------------------

float ACataclysmRiftDuelistCharacter::DegreesRound(const AActor& Target, const FVector& Where)
{
	FVector Facing = Target.GetActorForwardVector();
	FVector Out = Where - Target.GetActorLocation();
	Facing.Z = 0.0;
	Out.Z = 0.0;
	if (Facing.IsNearlyZero() || Out.IsNearlyZero())
	{
		return 0.0f;
	}
	return static_cast<float>(FMath::FindDeltaAngleDegrees(Facing.Rotation().Yaw, Out.Rotation().Yaw));
}

bool ACataclysmRiftDuelistCharacter::CannotRoll() const
{
	// THE TWO THINGS THAT STOP A CHARGE AT ITS START: `AdvanceCharge` cancels one for a pin and `BeginCharge` refuses one
	// from inside a pit. Without this it would mark a circle, roll on the spot and cut nothing.
	return UCataclysmSkillEffects::IsPinned(this) || ACataclysmTerrain::IsStandingIn(this, ECataclysmTerrainKind::Pit);
}

bool ACataclysmRiftDuelistCharacter::HoldsTheTwinCutBack(const AActor& Target) const
{
	FVector Place;
	float Side = 1.0f;
	return CannotRoll() || FindsAPlaceRound(Target, Place, Side);
}

bool ACataclysmRiftDuelistCharacter::FindsAPlaceRound(const AActor& Target, FVector& OutPlace, float& OutSide) const
{
	const UWorld* World = GetWorld();
	const FVector Middle = Target.GetActorLocation();
	// FURTHER THAN IT CAN ROLL: it walks in first, as any creature does.
	if (!World || FVector::Dist2D(GetActorLocation(), Middle) > TwinCutRangeCm)
	{
		return false;
	}
	// LONG ENOUGH: from wherever it has got to, it attacks. NOT BEGUN AGAIN when its target leaves the 6 m and comes back,
	// so a player moving in and out of them cannot keep it circling.
	const bool bUnderWay = CircledTarget.Get() == &Target;
	const float Now = static_cast<float>(World->GetTimeSeconds());
	if (bUnderWay && Now - CircleBeganAtSeconds >= LongestCircleSeconds)
	{
		return false;
	}
	// AT THEIR SIDE ALREADY, OR BEHIND THEM.
	const float Degrees = DegreesRound(Target, GetActorLocation());
	if (FMath::Abs(Degrees) >= AtTheSideDegrees)
	{
		return false;
	}
	// ON THE WAY IT SET OFF, and the first time toward the side it is nearer to.
	OutSide = bUnderWay ? CircleSide : (Degrees < 0.0f ? -1.0f : 1.0f);
	const float Next = OutSide > 0.0f ? FMath::Min(Degrees + CircleStepDegrees, CircleGoalDegrees)
									  : FMath::Max(Degrees - CircleStepDegrees, -CircleGoalDegrees);
	const double Yaw = Target.GetActorForwardVector().Rotation().Yaw + Next;
	OutPlace = Middle + FRotator(0.0, Yaw, 0.0).Vector() * CircleRadiusCm;
	OutPlace.Z = GetActorLocation().Z;
	// A CREATURE HELD BY NOWHERE TO RUN MAY NOT RUN OUT TO ITS CIRCLE (issue #1515), so it attacks from where it is held.
	return MayMoveItselfTo(OutPlace);
}

bool ACataclysmRiftDuelistCharacter::CirclePlaceFor(const AActor* Target, FVector& OutPlace)
{
	const UWorld* World = GetWorld();
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	float Side = 1.0f;
	// ONLY WITH THE ATTACK IT CIRCLES FOR READY TO FOLLOW: not while that cools down, not while it is silenced or may not
	// attack, and not while it could not roll.
	if (!World || !Brain || !Target || !Brain->IsAbilityReady(TwinCutAbility) || TakesNoHostileAction()
		|| UCataclysmSilence::IsSilenced(this) || CannotRoll() || !FindsAPlaceRound(*Target, OutPlace, Side))
	{
		return false;
	}
	if (CircledTarget.Get() != Target)
	{
		CircledTarget = Target;
		CircleSide = Side;
		CircleBeganAtSeconds = static_cast<float>(World->GetTimeSeconds());
	}
	return true;
}

// ---- Twin Cut ------------------------------------------------------------------------------------------------------

void ACataclysmRiftDuelistCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	// THE ROLL'S CLIP FIRST, lined up by the shared class so it ends as the wind-up does.
	Super::BeginEnemyAbilityWindUp(Index, Target);
	const UWorld* World = GetWorld();
	if (Index != TwinCutAbility || !World)
	{
		return;
	}
	// ITS CIRCLING IS DONE WITH, so the next Twin Cut begins a new one.
	CircledTarget.Reset();

	// WHERE THE TARGET STANDS NOW, on the floor: the circle is drawn there and both cuts land there.
	TwinCutCentre = Target ? FeetOf(Target) : FeetOf(this);
	TwinCutBeganAtSeconds = static_cast<float>(World->GetTimeSeconds());
	TwinCut = ERiftDuelistTwinCut::AboutToRoll;
	// ITS LIFESPAN A BACKSTOP THAT OUTLASTS THE CUT by a thinking interval, as its brain's own markers' do.
	MarkUntilTheStrike(TwinCutAbility, ACataclysmTelegraphMarker::ShowCircle(
										   this, TwinCutCentre, TwinCutRadiusCm,
										   TwinCutWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
}

void ACataclysmRiftDuelistCharacter::RollIn(float WindUpElapsedSeconds)
{
	FVector Across = TwinCutCentre - GetActorLocation();
	Across.Z = 0.0;
	const float Distance = static_cast<float>(Across.Size());
	const float Travel = Distance - RollStopsShortCm;
	if (Travel <= UE_KINDA_SMALL_NUMBER)
	{
		// CLOSE ENOUGH ALREADY: it rolls where it stands.
		return;
	}
	// TO ARRIVE WHEN THE CLIP HAS IT ON ITS FEET, whatever frame it set off on. AS A CHARGE WITH NO DAMAGE AND NO SHOVE,
	// so a wall, a pin and a pit stop it as they stop every charge, and whoever it rolls past is not touched.
	const float Left = FMath::Max(RollArrivesAtSeconds - WindUpElapsedSeconds, UE_KINDA_SMALL_NUMBER);
	BeginCharge(GetActorLocation() + Across / Distance * Travel, Travel / Left, RiftDuelistCapsuleRadius,
				/*DamagePercent=*/0.0f);
}

int32 ACataclysmRiftDuelistCharacter::CutTheCircle()
{
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(TwinCutTags);
	int32 Caught = 0;
	for (AActor* Struck : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), this, TwinCutCentre, TwinCutRadiusCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, Struck, TwinCutDamagePercent, HitTags);
		++Caught;
	}
	return Caught;
}

void ACataclysmRiftDuelistCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	const UWorld* World = GetWorld();
	if (Index != TwinCutAbility || !World)
	{
		return;
	}
	// NO WIND-UP BEFORE IT MEANS NO CIRCLE FIXED: an echo of a dead Rift Duelist (Echoes of the Past) makes this one
	// attack with none, standing at its reach of the player. It cuts round its target's feet, where a circle would be.
	const bool bMarked = TwinCut == ERiftDuelistTwinCut::AboutToRoll || TwinCut == ERiftDuelistTwinCut::Rolled
		|| TwinCut == ERiftDuelistTwinCut::FirstCutComing;
	if (!bMarked)
	{
		TwinCutCentre = Target ? FeetOf(Target) : AimedAt;
	}
	FirstCutCaught = -1;
	SecondCutCaught = -1;

	// ONLY FROM INSIDE ITS CIRCLE: a roll stopped short by a pin or a wall cuts nothing. See the header.
	if (FVector::Dist2D(GetActorLocation(), TwinCutCentre) > TwinCutRadiusCm)
	{
		EndTheTwinCut();
		return;
	}

	DismissOwnMarkers();
	FirstCutCaught = CutTheCircle();
	if (UCataclysmSkillEffects::IsDead(this))
	{
		// ITS TARGET'S THORNS KILLED IT, and its death has ended this.
		return;
	}
	TwinCut = ERiftDuelistTwinCut::SecondCutComing;
	FirstCutLandedAtSeconds = static_cast<float>(World->GetTimeSeconds());
	bSecondCutClipStarted = false;
	// THE SAME CIRCLE AGAIN, ITS FILL STARTED ANEW, for the time left to the second cut.
	MarkUntilTheStrike(TwinCutAbility, ACataclysmTelegraphMarker::ShowCircle(
										   this, TwinCutCentre, TwinCutRadiusCm,
										   SecondsBetweenTheCuts + ACataclysmEnemyController::ThinkIntervalSeconds));
}

void ACataclysmRiftDuelistCharacter::StepItsOwnRules()
{
	const UWorld* World = GetWorld();
	if (!World || TwinCut == ERiftDuelistTwinCut::None)
	{
		return;
	}
	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());

	// A HARD STOP OR FLIGHT ENDS IT WHEREVER IT HAS GOT TO, IN THE FRAME IT COMES. Its brain would give the wind-up up on
	// its next pass, up to a quarter of a second later, and a stunned body would set off rolling before that. Death, the
	// third thing `ACataclysmEnemyController::LandWindUpIfDue` asks, ends it in `HandleDeath`.
	FVector FleeSource;
	if (UCataclysmSkillEffects::CannotAct(this) || UCataclysmFear::FleeSourceOf(this, FleeSource))
	{
		if (Brain)
		{
			Brain->CancelWindUp();
		}
		CancelCharge();
		EndTheTwinCut();
		return;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());

	if (!IsChannellingItsOwnAttack())
	{
		// STILL WINDING UP, IF ITS BRAIN IS. Given up for any other reason, nothing more of it happens: the brain has
		// cancelled its roll and the shared class takes its circle away.
		if (!Brain || Brain->WindingUpAbility != TwinCutAbility)
		{
			TwinCut = ERiftDuelistTwinCut::None;
			return;
		}
		const float Elapsed = Now - TwinCutBeganAtSeconds;
		if (TwinCut == ERiftDuelistTwinCut::AboutToRoll && Elapsed >= RollLeavesAtSeconds)
		{
			TwinCut = ERiftDuelistTwinCut::Rolled;
			RollIn(Elapsed);
		}
		if (TwinCut == ERiftDuelistTwinCut::Rolled && Elapsed >= FirstCutClipAtSeconds)
		{
			TwinCut = ERiftDuelistTwinCut::FirstCutComing;
			PlayOneShotAtRate(FirstCutAnimation.Get(), FirstCutPlayRate);
		}
		return;
	}

	// BETWEEN ITS CUTS, OR STANDING AFTER THEM.
	const float SinceTheFirst = Now - FirstCutLandedAtSeconds;
	if (TwinCut == ERiftDuelistTwinCut::SecondCutComing)
	{
		if (!bSecondCutClipStarted && SinceTheFirst >= SecondCutClipAfterSeconds)
		{
			bSecondCutClipStarted = true;
			PlayOneShotAtRate(SecondCutAnimation.Get(), 1.0f);
		}
		if (SinceTheFirst >= SecondsBetweenTheCuts)
		{
			// ONLY FROM INSIDE ITS CIRCLE, as the first cut: one knocked or pulled out of it between the two cuts nothing
			// more.
			if (FVector::Dist2D(GetActorLocation(), TwinCutCentre) > TwinCutRadiusCm)
			{
				EndTheTwinCut();
				return;
			}
			DismissOwnMarkers();
			TwinCut = ERiftDuelistTwinCut::Standing;
			SecondCutCaught = CutTheCircle();
		}
		return;
	}
	if (SinceTheFirst >= SecondsBetweenTheCuts + StandsAfterTheCutsSeconds)
	{
		EndTheTwinCut();
	}
}

void ACataclysmRiftDuelistCharacter::HandleDeath()
{
	Super::HandleDeath();
	// IN THE FRAME IT DIED IN TOO, whose Tick still runs to its end: a swing its target's thorns answer can kill it part
	// way through. No roll sets off, no cut comes and no clip of one replaces its death's.
	if (UCataclysmSkillEffects::IsDead(this))
	{
		TwinCut = ERiftDuelistTwinCut::None;
	}
}

void ACataclysmRiftDuelistCharacter::EndTheTwinCut()
{
	TwinCut = ERiftDuelistTwinCut::None;
	DismissOwnMarkers();
	// `Attack2` IS 2.033 s AND ITS CUT COMES AT 0.318 s. Left to run, it would slide after its target for another second
	// in the end of a cut. ONLY WHEN IT IS WHAT IS PLAYING: a hit reaction that replaced it is left alone.
	if (SecondCutAnimation && LastPlayedAnimation == SecondCutAnimation && IsPlayingAOneShot())
	{
		UCataclysmCreatureAnimInstance::StopOneShots(GetMesh());
		// NOUGHT AND NOT NOW: the world's time is a double, and its `float` can be a little later than now, so the clip would
		// count as playing for one more step.
		OneShotEndsAtSeconds = 0.0f;
	}
}
