// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmChampionCharacter.h"

#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmEnemyController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

namespace
{
	/** An ability he may not use now: nobody is this close, so his brain passes it over. */
	constexpr float ChampionNobodyIsThisClose = -1.0f;
}

ACataclysmChampionCharacter::ACataclysmChampionCharacter()
{
	PhaseHealthFractions = {SecondSwordHealthFraction};

	// IN THE ORDER OF `EnemyAbilities`. The broad cut is his fourth swing, the widest; the run begins as the return does.
	AbilityClipNames.Append({TEXT("PrimaryAttack_D_Slow"), TEXT("Ability_Q_Throw"), TEXT("Ability_Q_Catch")});
	AbilityReleaseSeconds.Append({GreatswordDStrikeSeconds, ThrowReleaseSeconds, ReturnReleaseSeconds});
	AbilitiesItStandsFor.Append({SecondThrowAbility, RunAbility});
}

FName ACataclysmChampionCharacter::FiguresRow() const
{
	return TEXT("Gatekeeper");
}

bool ACataclysmChampionCharacter::IsSecondSwordOut() const
{
	return SecondSwordGoneAtSeconds > 0.0f && Now() < SecondSwordGoneAtSeconds;
}

bool ACataclysmChampionCharacter::DoBothSwordsStand() const
{
	return IsSwordInTheGround() && IsSecondSwordOut() && Now() >= SecondSwordLandsAtSeconds;
}

TArray<FCataclysmEnemyAbility> ACataclysmChampionCharacter::EnemyAbilities() const
{
	TArray<FCataclysmEnemyAbility> Abilities = Super::EnemyAbilities();
	const bool bHasTwo = CurrentPhase() > 1;

	FCataclysmEnemyAbility Cut;
	Cut.Name = TEXT("Broad Cut");
	Cut.MaxRangeCm = BroadCutRadiusCm;
	Cut.CooldownSeconds = BroadCutCooldownSeconds;
	Cut.WindUpSeconds = BroadCutWindUpSeconds;
	Cut.DamagePercent = BroadCutDamagePercent;
	Cut.Shape = ECataclysmSkillShape::Strike;
	Cut.MarkerRadiusCm = BroadCutRadiusCm;
	Cut.ConeAngleDegrees = BroadCutAngleDegrees;

	// THE CENTURION'S THROW AGAIN, with no wait of its own: it is there only while one sword is out and the other is not.
	FCataclysmEnemyAbility Second = Abilities[ThrowAbility];
	Second.CooldownSeconds = 0.0f;
	Second.MaxRangeCm = bHasTwo && IsSwordOut() && !IsSecondSwordOut() ? ThrowRangeCm : ChampionNobodyIsThisClose;

	FCataclysmEnemyAbility Run;
	Run.Name = TEXT("Run between the Swords");
	Run.MaxRangeCm = bHasTwo && DoBothSwordsStand() ? RunRangeCm : ChampionNobodyIsThisClose;
	Run.WindUpSeconds = RunWindUpSeconds;
	Run.DamagePercent = RunDamagePercent;
	Run.Shape = ECataclysmSkillShape::Strike;
	Run.MarkerRadiusCm = RunHalfWidthCm;
	// HE MARKS THE LANE BETWEEN THE SWORDS HIMSELF; his brain would mark a circle round him.
	Run.bDrawsNoMarker = true;

	if (bHasTwo && IsSecondSwordOut())
	{
		// THE RUN BRINGS BOTH SWORDS BACK. With one out he may still return to it: a player too near for the second throw
		// (`ThrowMinimumRangeCm`) would else see that sword vanish with nothing done. The throw is tried first.
		Abilities[ReturnAbility].MaxRangeCm = ChampionNobodyIsThisClose;
		Abilities[ThrowAbility].MaxRangeCm = ChampionNobodyIsThisClose;
	}
	Abilities.Append({Cut, Second, Run});
	return Abilities;
}

int32 ACataclysmChampionCharacter::AbilityChosenFirst() const
{
	return CurrentPhase() <= 1 ? INDEX_NONE : DoBothSwordsStand() ? RunAbility : SecondThrowAbility;
}

void ACataclysmChampionCharacter::LaneBetween(const FVector& First, const FVector& Second, const FVector& OtherwiseAlong,
											  FVector& OutFrom, FVector& OutTo)
{
	const FVector Between(Second.X - First.X, Second.Y - First.Y, 0.0);
	const FVector Otherwise = FVector(OtherwiseAlong.X, OtherwiseAlong.Y, 0.0).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Along = Between.GetSafeNormal(1.0, Otherwise);
	OutFrom = First;
	OutTo = First + Along * FMath::Max(Between.Size(), static_cast<double>(RunShortestCm));
}

void ACataclysmChampionCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	Super::BeginEnemyAbilityWindUp(Index, Target);
	if (Index != RunAbility)
	{
		return;
	}
	// BOTH SWORDS STAY UNTIL HE HAS RUN, as the Centurion's stays for a return that has begun.
	const float Until = Now() + RunWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds;
	SwordGoneAtSeconds = FMath::Max(SwordGoneAtSeconds, Until);
	SecondSwordGoneAtSeconds = FMath::Max(SecondSwordGoneAtSeconds, Until);
	LaneBetween(SwordAt, SecondSwordAt, SwordAt - GetActorLocation(), LaneFrom, LaneTo);
	MarkUntilTheStrike(RunAbility, ACataclysmTelegraphMarker::ShowLine(
									   this, LaneFrom, LaneTo, RunHalfWidthCm,
									   RunWindUpSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
}

void ACataclysmChampionCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	if (!GetWorld())
	{
		return;
	}
	switch (Index)
	{
	case BroadCutAbility:
		CutBroadly(AimedAt);
		break;
	case SecondThrowAbility:
		ThrowTheSecondSword(AimedAt);
		break;
	case RunAbility:
		RunBetweenTheSwords(Target);
		break;
	default:
		Super::UseEnemyAbility(Index, Target, AimedAt);
		break;
	}
}

void ACataclysmChampionCharacter::PlayPhaseChangeClip(float Seconds)
{
	// THE CLIP HE CALLS AN ORDER WITH: no clip of the pack draws a second sword.
	PlayOneShot(LoadClip(OrderClipName), Seconds);
}

void ACataclysmChampionCharacter::CutBroadly(const FVector& AimedAt)
{
	// THE HALF CIRCLE HIS BRAIN MARKED: toward the place it aimed at, not toward where he has turned since.
	FVector Facing = AimedAt - GetActorLocation();
	Facing.Z = 0.0;
	Facing = Facing.GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(ReturnTags);
	LastBroadCutCaught = 0;
	for (AActor* Caught : UCataclysmTargeting::FindEnemiesInCone(GetWorld(), this, GetActorLocation(), Facing, BroadCutRadiusCm,
																  BroadCutAngleDegrees))
	{
		UCataclysmSkillEffects::ApplyHit(this, Caught, BroadCutDamagePercent, HitTags);
		UCataclysmSkillEffects::ApplyKnockback(this, Caught, BroadCutKnockbackCm);
		++LastBroadCutCaught;
	}
}

void ACataclysmChampionCharacter::ThrowTheSecondSword(const FVector& AimedAt)
{
	SecondSwordAt = AimedAt;
	SecondSwordLandsAtSeconds = Now() + LobASwordOnto(AimedAt);
	SecondSwordGoneAtSeconds = SecondSwordLandsAtSeconds + SwordStaysSeconds;
	// THE FIRST WAITS FOR THE SECOND, so the run between them is never lost to the first one's time.
	SwordGoneAtSeconds = FMath::Max(SwordGoneAtSeconds, SecondSwordGoneAtSeconds);
}

void ACataclysmChampionCharacter::RunBetweenTheSwords(const AActor* Target)
{
	DismissOwnMarkers();
	// AN ECHO OF HIS LAST ATTACK HAS THROWN NO SWORD: it runs from its own feet to its target's.
	if (LaneFrom == LaneTo)
	{
		LaneBetween(FeetOf(this), Target ? FeetOf(Target) : FeetOf(this), GetActorForwardVector(), LaneFrom, LaneTo);
	}

	// THE LANE HE MARKED IS THE LANE HE STRIKES, whether or not he may stand in it: the marker is the promise.
	const FVector AtBodyHeight(0.0, 0.0, 90.0);
	const FGameplayTagContainer HitTags = UCataclysmSkillShapes::TagsFromCell(ReturnTags);
	LastRunCaught = 0;
	for (AActor* Caught : UCataclysmTargeting::FindEnemiesInMarkedLane(GetWorld(), this, LaneFrom + AtBodyHeight, LaneTo + AtBodyHeight,
																  RunHalfWidthCm))
	{
		UCataclysmSkillEffects::ApplyHit(this, Caught, RunDamagePercent, HitTags);
		++LastRunCaught;
	}

	// AND HE IS SEEN TO RUN IT: at the first sword at once, as the Centurion's return, then to the second. The run itself
	// touches nobody, because the lane has been struck.
	const FVector Was = GetActorLocation();
	const FVector Up(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (MayMoveItselfTo(LaneFrom + Up)
		&& TeleportTo(LaneFrom + Up, (LaneTo - LaneFrom).Rotation(), /*bIsATest=*/false, /*bNoCheck=*/false))
	{
		UCataclysmMovement::NoteRelocatedInstantly(this, Was);
		BeginCharge(LaneTo, RunSpeedCmPerSecond, RunHalfWidthCm, /*DamagePercent=*/0.0f, /*KnockbackCm=*/0.0f);
	}

	// AND HE HAS BOTH SWORDS BACK.
	SwordLandsAtSeconds = 0.0f;
	SwordGoneAtSeconds = 0.0f;
	SecondSwordLandsAtSeconds = 0.0f;
	SecondSwordGoneAtSeconds = 0.0f;
	LaneTo = LaneFrom;
}
