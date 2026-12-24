// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDeviceWire.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSplineEffect.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGraveRisenCharacter.h"
#include "Character/CataclysmHeadstoneCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmGraveGraspHand.h"
#include "Dungeon/CataclysmGraveSoulShard.h"
#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPath.h"

// 2.5333 seconds, the proposal's clip for the 2.5 s it stands after a missed Harvest.
const TCHAR* ACataclysmGraveGatekeeperCharacter::StandAnimationName = TEXT("Swing2_Return2Idle");

// The proposal's clips for rows 1 and 2, measured 2026-12-10 (`FCataclysmDeathBossAttacks`).
const TCHAR* ACataclysmGraveGatekeeperCharacter::DeathCleaveAnimationName = TEXT("Swing1_Slow");
const TCHAR* ACataclysmGraveGatekeeperCharacter::DeathSoulfallAnimationName = TEXT("Swing_In_Air");

// AN AREA AND NOT A SHOT (D14): the ground bursts under the player, so `Type.AOE` makes it a blow that is not evaded,
// and `Type.Ranged` keeps melee-only defences from stopping it, as they do not stop the Gatekeeper's thrown Soulfall.
const TCHAR* ACataclysmGraveGatekeeperCharacter::DeathSoulfallTags = TEXT("Type.AOE.PointBlank, Type.Ranged");

// The proposal's clip for row 3. Its release, about 0.574 s in, is measured (2026-12-11): it waits so the release meets
// the hand's start (`GraveGraspDelaySeconds`).
const TCHAR* ACataclysmGraveGatekeeperCharacter::GraveGraspAnimationName = TEXT("Cast");

// AN AREA, NOT A SHOT, SO IT IS NOT EVADED (G7): Soulfall's tags. `Type.AOE` alone is not
// area damage to `UCataclysmSkillEffects::IsAreaDamage`, which reads only `Type.AOE.PointBlank` and `Type.AOE.Aura`; the
// window of 2026-12-10 found a player with evasion evade the Grasp tagged so.
const TCHAR* ACataclysmGraveGatekeeperCharacter::GraveGraspTags = TEXT("Type.AOE.PointBlank, Type.Ranged");

// SOUL SIPHON'S CLIPS, the proposal's row 6: "Soul_Siphon_Targeting 0.367, Soul_Siphon_Loop 1.533 repeated, Soul_Siphon
// 1.833 to end". War's Gatekeeper plays `Soul_Siphon` for its Soulfall and phase change; that is unchanged. The pack has
// no `Soul_Siphon_Loop`: its 1.533 s loop is `Soul_Siphon_Targeting_Loop` (the clip listing of 2026-12-11).
const TCHAR* ACataclysmGraveGatekeeperCharacter::SiphonTargetingAnimationName = TEXT("Soul_Siphon_Targeting");
const TCHAR* ACataclysmGraveGatekeeperCharacter::SiphonLoopAnimationName = TEXT("Soul_Siphon_Targeting_Loop");
const TCHAR* ACataclysmGraveGatekeeperCharacter::SiphonEndAnimationName = TEXT("Soul_Siphon");

// AN AREA, SO NOT EVADED (ruled 2026-12-10, the owner's "if they're aoes then no"), as Soulfall's and the Grasp's.
const TCHAR* ACataclysmGraveGatekeeperCharacter::SoulSiphonTags = TEXT("Type.AOE.PointBlank, Type.Ranged");

// THE REAPING'S CLIPS, the proposal's row 9: "Travel_Mode_Start 1.200; Ultimate_Loop held; Ultimate_Swing_120fps 2.633 for
// each blow". The last is the Gatekeeper's `UltimateAnimation`, already loaded. The pack has no `Ultimate_Loop`: its
// 2.233 s loop is `Ultimate_Targeting_Loop` (the clip listing of 2026-12-11). The Harvest plays the same two: the hover's
// and, through its wind-up, the loop.
const TCHAR* ACataclysmGraveGatekeeperCharacter::ReapingTravelAnimationName = TEXT("Travel_Mode_Start");
const TCHAR* ACataclysmGraveGatekeeperCharacter::ReapingLoopAnimationName = TEXT("Ultimate_Targeting_Loop");

// AN AREA, SO NOT EVADED (the owner's rule for area attacks, ruled 2026-12-10), and ranged, as Soulfall's and the Siphon's.
const TCHAR* ACataclysmGraveGatekeeperCharacter::ReapingTags = TEXT("Type.AOE.PointBlank, Type.Ranged");

namespace CataclysmReaping
{
	/** The doorway's colour, sRGB hex: the soul ember's pale green, as the Siphon's tether (R6). */
	const TCHAR* const DoorwayColourHex = TEXT("9CF0C8");

	/** The graveyard floor in this world, or null: the floor that draws the mausoleum doorway's glow. */
	ACataclysmDungeonFloor* GraveyardFloorIn(UWorld* World)
	{
		for (TActorIterator<ACataclysmDungeonFloor> It(World); World && It; ++It)
		{
			if (IsValid(*It) && It->IsGraveyard())
			{
				return *It;
			}
		}
		return nullptr;
	}
}

// R6: THE REAPING STANDS AND MEASURES FROM THE FRONT EDGE OF THE STEPS THE PROPOSAL DRAWS, 3 m in front of the mausoleum's
// face, which is the yard's half-length less the mausoleum's depth from the bier. No steps are built.
static_assert(FCataclysmDeathBossAttacks::ReapingPlaceFromTheBierCm
	== ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm - ACataclysmDungeonFloor::GraveyardMausoleumDepthCm
		- FCataclysmDeathBossAttacks::ReapingStepsDepthCm,
	"The Reaping's place must be the front edge of the proposal's steps, 3 m in front of the mausoleum's face.");
// THE PROPOSAL'S SOUTH END: "12 m deep on the centre line" beyond the 23 m reach, to the gate's wall.
static_assert(ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm
	- (FCataclysmDeathBossAttacks::ReapingReachCm - FCataclysmDeathBossAttacks::ReapingPlaceFromTheBierCm) == 1200.0f,
	"The ground beyond the Reaping's reach must be the proposal's 12 m on the centre line.");
static_assert(FCataclysmDeathBossAttacks::DoorwayWidthCm <= ACataclysmDungeonFloor::GraveyardMausoleumHalfWidthCm * 2.0f,
	"The doorway must fit on the mausoleum's face.");

namespace CataclysmGraveReapsTheRisen
{
	/**
	 * THE HARVEST AND THE REAPING KILL THE BOSS'S OWN RISEN IN REACH OUTRIGHT, THROUGH THE SAME BLOW, so each kill is an
	 * ordinary death and counts toward its Souls. The coordinating session's ruling, 2026-12-11, a consequence of the
	 * owner's Herald Risen: a Herald Risen holds 3.17% of the boss's health, more than either blow deals, and the design
	 * has the Harvest reap the Risen. The Risen is left at 1 health and then struck; a blow that does not land (none
	 * should: both blows carry `Type.AOE`, which is not evaded) gives it back the health it had. Returns whether it died.
	 */
	bool StrikeToKill(AActor* Boss, ACataclysmGraveRisenCharacter* Risen, float DamagePercent,
					  const FGameplayTagContainer& BlowTags)
	{
		UAbilitySystemComponent* Theirs = Risen->GetAbilitySystemComponent();
		const float HealthBefore =
			Theirs ? Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
		const bool bLeftAtOne = Theirs && HealthBefore > 1.0f;
		if (bLeftAtOne)
		{
			Theirs->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
		}
		UCataclysmSkillEffects::ApplyHit(Boss, Risen, DamagePercent, BlowTags);
		const bool bDied = UCataclysmSkillEffects::IsDead(Risen);
		if (!bDied && bLeftAtOne)
		{
			Theirs->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), HealthBefore);
		}
		return bDied;
	}
}

namespace CataclysmSoulSiphon
{
	/** The tether's colour, sRGB hex: the soul ember's pale green, so it reads as the boss's soul magic. A judgement. */
	const TCHAR* const TetherColourHex = TEXT("9CF0C8");
}

// THE WALK-OUT RULE IS THE PSYKER'S, held here to its own constants so the two bosses cannot follow different ones.
static_assert(FCataclysmDeathBossAttacks::WarningSeconds == ACataclysmPsykerCharacter::WalkOutWarningSeconds,
	"The Death boss's warnings must be the walk-out rule's 1.1 s.");
static_assert(FCataclysmDeathBossAttacks::CleaveRadiusCm <= ACataclysmPsykerCharacter::WalkOutRadiusCm
	&& FCataclysmDeathBossAttacks::CleaveRadiusCm > ACataclysmPsykerCharacter::WalkOutRadiusCm - 10.0f,
	"Dread Cleave's half circle must be the walk-out rule's radius, rounded down to the 10 cm.");
static_assert(FCataclysmDeathBossAttacks::SoulfallRadiusCm <= ACataclysmPsykerCharacter::WalkOutRadiusCm,
	"A Soulfall circle must be no wider than the walk-out rule allows.");
static_assert(FCataclysmDeathBossAttacks::GraspHalfWidthCm <= ACataclysmPsykerCharacter::WalkOutRadiusCm,
	"Grave Grasp's lane must be no wider each side than the walk-out rule allows.");

ACataclysmGraveGatekeeperCharacter::ACataclysmGraveGatekeeperCharacter()
{
	// AT 70% AND 35%, NOT THE GATEKEEPER'S 60% AND 30%: where the arena makes two and then three headstones active, so
	// its 90%-less channel comes with them (the coordinating session, 2026-12-10). Highest first, as the parent's.
	PhaseHealthFractions = {GraveSecondPhaseHealthFraction, GraveThirdPhaseHealthFraction};
	Souls = FCataclysmGraveHarvest::StartingSouls;
}

void ACataclysmGraveGatekeeperCharacter::SetSouls(int32 InSouls)
{
	Souls = FMath::Clamp(InSouls, 0, FCataclysmGraveHarvest::MostSoulsAt(ContributedAbilityLevel));
}

void ACataclysmGraveGatekeeperCharacter::SetTheBier(const FVector& InBier)
{
	Bier = InBier;
	bHasBier = true;
}

void ACataclysmGraveGatekeeperCharacter::PlayPhaseChangeClip(float Seconds)
{
	// NOT OVER A WIND-UP IT HAS BEGUN, the Gatekeeper's rule: that attack still lands, and its clip shows the player when.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (PendingWindUpAbility != INDEX_NONE || (Brain && Brain->WindingUpAbility != INDEX_NONE))
	{
		return;
	}
	// AT ITS MADE SPEED, as every creature's clip is: 2.8667 s inside the 2.9 s channel (a static assert holds it).
	PlayOneShot(CallAnimation.Get());
}

float ACataclysmGraveGatekeeperCharacter::DamageTakenShareFromItsOwnMechanics() const
{
	return Super::DamageTakenShareFromItsOwnMechanics()
		* FCataclysmGraveHarvest::DamageTakenShare(Souls, FCataclysmGraveHarvest::MostSoulsAt(ContributedAbilityLevel));
}

bool ACataclysmGraveGatekeeperCharacter::IsStandingAfterAMiss() const
{
	const UWorld* World = GetWorld();
	return World && StandUntil >= 0.0f && static_cast<float>(World->GetTimeSeconds()) < StandUntil;
}

bool ACataclysmGraveGatekeeperCharacter::TakesNoHostileAction() const
{
	return Super::TakesNoHostileAction();
}

bool ACataclysmGraveGatekeeperCharacter::IsHarvestDue(float NowSeconds) const
{
	return bHasBier && !bHarvesting && NextHarvestAt >= 0.0f && NowSeconds + UE_KINDA_SMALL_NUMBER >= NextHarvestAt;
}

bool ACataclysmGraveGatekeeperCharacter::IsHarvestWindingUp() const
{
	const UWorld* World = GetWorld();
	return bHarvesting && !bStruck && World
		&& static_cast<float>(World->GetTimeSeconds()) - HarvestBeganAt + UE_KINDA_SMALL_NUMBER
		>= FCataclysmGraveHarvest::TravelSeconds;
}

bool ACataclysmGraveGatekeeperCharacter::ResolveBody(bool bIncludeAnimation)
{
	const bool bDressed = Super::ResolveBody(bIncludeAnimation);
	if (bDressed && bIncludeAnimation)
	{
		StandAnimation = Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, StandAnimationName)).TryLoad());
		DeathCleaveAnimation =
			Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, DeathCleaveAnimationName)).TryLoad());
		DeathSoulfallAnimation =
			Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, DeathSoulfallAnimationName)).TryLoad());
		GraveGraspAnimation =
			Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, GraveGraspAnimationName)).TryLoad());
		SiphonTargetingAnimation =
			Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, SiphonTargetingAnimationName)).TryLoad());
		SiphonLoopAnimation =
			Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, SiphonLoopAnimationName)).TryLoad());
		SiphonEndAnimation =
			Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, SiphonEndAnimationName)).TryLoad());
		ReapingTravelAnimation =
			Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, ReapingTravelAnimationName)).TryLoad());
		ReapingLoopAnimation =
			Cast<UAnimSequence>(FSoftObjectPath(ClipPathIn(AnimationFolder, ReapingLoopAnimationName)).TryLoad());
	}
	return bDressed;
}

TArray<FCataclysmEnemyAbility> ACataclysmGraveGatekeeperCharacter::EnemyAbilities() const
{
	TArray<FCataclysmEnemyAbility> Abilities = Super::EnemyAbilities();

	// THE ARENA'S RISEN REPLACE THE IMPS: Call the Damned is never chosen, and keeps its place so every other index is
	// the parent's.
	Abilities[CallTheDamnedAbility].Phase = PhaseNeverReached;

	// THE HARVEST, IN SOUL HARVEST'S PLACE, IN EVERY PHASE, AND ONLY WHILE IT IS DUE: its own interval, not a cooldown,
	// as the Psyker's Psychic Nova. Its reach is round the bier and not round the player, so its range is the yard's.
	FCataclysmEnemyAbility Harvest;
	Harvest.Name = TEXT("The Harvest");
	Harvest.Phase = 1;
	Harvest.MinRangeCm = 0.0f;
	Harvest.MaxRangeCm = 10000.0f;
	Harvest.CooldownSeconds = 0.0f;
	// THE MOVE TO THE BIER AND THE WIND-UP THERE. It draws its own reach as it arrives (`StepTheHarvest`).
	Harvest.WindUpSeconds = FCataclysmGraveHarvest::TravelSeconds + FCataclysmGraveHarvest::WindUpSeconds;
	Harvest.DamagePercent = FCataclysmGraveHarvest::DamagePercent;
	Harvest.Shape = ECataclysmSkillShape::Strike;
	Harvest.bArcsOntoItsTarget = false;
	Harvest.bDrawsNoMarker = true;
	Harvest.MarkerRadiusCm = 0.0f;
	Abilities[SoulHarvestAbility] = Harvest;

	// DREAD CLEAVE, ROW 1: a half circle 4.7 m out, drawn as a half circle (`ConeAngleDegrees`), its basic attack still.
	using Attacks = FCataclysmDeathBossAttacks;
	FCataclysmEnemyAbility& Cleave = Abilities[DreadCleaveAbility];
	Cleave.MaxRangeCm = Attacks::CleaveRadiusCm;
	Cleave.DamagePercent = Attacks::CleaveDamagePercent;
	Cleave.WindUpSeconds = Attacks::WarningSeconds;
	Cleave.MarkerRadiusCm = Attacks::CleaveRadiusCm;
	Cleave.ConeAngleDegrees = Attacks::CleaveAngleDegrees;

	// SOULFALL, ROW 2: placed on the player wherever they stand in the yard, so no range limits it (D4). It draws its own
	// three circles as its wind-up begins (`MarkTheSoulfall`).
	FCataclysmEnemyAbility& Soulfall = Abilities[SoulfallAbility];
	Soulfall.MinRangeCm = 0.0f;
	Soulfall.MaxRangeCm = 10000.0f;
	Soulfall.CooldownSeconds = Attacks::SoulfallCooldownSeconds;
	Soulfall.WindUpSeconds = Attacks::WarningSeconds;
	Soulfall.DamagePercent = Attacks::SoulfallDamagePercent;
	Soulfall.Shape = ECataclysmSkillShape::Strike;
	Soulfall.bArcsOntoItsTarget = false;
	Soulfall.bDrawsNoMarker = true;
	Soulfall.MarkerRadiusCm = 0.0f;

	// GRAVE GRASP, ROW 3: only beyond 8 m, every 8 s. After the Gatekeeper's four, so each of theirs keeps its index; and
	// last, so a ready Soulfall is still reached first. It draws its own lane as its wind-up begins (`MarkTheGrasp`).
	FCataclysmEnemyAbility Grasp;
	Grasp.Name = TEXT("Grave Grasp");
	Grasp.Phase = 1;
	Grasp.MinRangeCm = Attacks::GraspMinRangeCm;
	Grasp.MaxRangeCm = 10000.0f;
	Grasp.CooldownSeconds = Attacks::GraspCooldownSeconds;
	Grasp.WindUpSeconds = Attacks::WarningSeconds;
	Grasp.DamagePercent = Attacks::GraspDamagePercent;
	Grasp.Shape = ECataclysmSkillShape::Strike;
	Grasp.bArcsOntoItsTarget = false;
	Grasp.bDrawsNoMarker = true;
	Grasp.MarkerRadiusCm = 0.0f;
	if (ensureMsgf(Abilities.Num() == GraveGraspAbility, TEXT("the Gatekeeper's abilities are no longer four")))
	{
		Abilities.Add(Grasp);
	}

	// SOUL SIPHON, ROW 6: every 18 s, within the cone's 14 m, after a 0.4 s warning. LAST, so the lowest priority (a
	// judgement, 2026-12-10; `GraveSoulSiphonAbility` gives the three range bands). It draws its own cone as its wind-up
	// begins (`AimTheSiphon`), and the channel that follows is its own (`StepTheSiphon`).
	FCataclysmEnemyAbility Siphon;
	Siphon.Name = TEXT("Soul Siphon");
	Siphon.Phase = 1;
	Siphon.MinRangeCm = 0.0f;
	Siphon.MaxRangeCm = Attacks::SiphonLengthCm;
	Siphon.CooldownSeconds = Attacks::SiphonCooldownSeconds;
	Siphon.WindUpSeconds = Attacks::SiphonWarningSeconds;
	Siphon.DamagePercent = Attacks::SiphonDamagePercent;
	Siphon.Shape = ECataclysmSkillShape::Strike;
	Siphon.bArcsOntoItsTarget = false;
	Siphon.bDrawsNoMarker = true;
	Siphon.MarkerRadiusCm = 0.0f;
	if (ensureMsgf(Abilities.Num() == GraveSoulSiphonAbility, TEXT("Soul Siphon is no longer after Grave Grasp")))
	{
		Abilities.Add(Siphon);
	}

	// THE REAPING, ROW 9: any range, its reach being round the steps and not round the player. Its wind-up is the hover to
	// the steps and the light; its blows follow in its `Tick`. Phase 1 here, because only `IsReapingDue` lets it be chosen,
	// and that asks for 15% of its health, which is inside phase 3.
	FCataclysmEnemyAbility Reaping;
	Reaping.Name = TEXT("The Reaping");
	Reaping.Phase = 1;
	Reaping.MinRangeCm = 0.0f;
	Reaping.MaxRangeCm = 10000.0f;
	Reaping.CooldownSeconds = 0.0f;
	Reaping.WindUpSeconds = Attacks::ReapingTravelSeconds + Attacks::ReapingLightSeconds;
	Reaping.DamagePercent = Attacks::ReapingDamagePercent;
	Reaping.Shape = ECataclysmSkillShape::Strike;
	Reaping.bArcsOntoItsTarget = false;
	Reaping.bDrawsNoMarker = true;
	Reaping.MarkerRadiusCm = 0.0f;
	if (ensureMsgf(Abilities.Num() == GraveReapingAbility, TEXT("the Reaping is no longer after Soul Siphon")))
	{
		Abilities.Add(Reaping);
	}

	// WHILE ONE IS DUE NOTHING ELSE IS CHOSEN, which the order alone would not give, the basic attack being always ready.
	// THE REAPING FIRST WHEN BOTH ARE DUE (R1): the Harvest stays due, its clock unchanged, and is chosen once the
	// Reaping's stand has ended. Neither is chosen while it is not due.
	const UWorld* World = GetWorld();
	const float Now = World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
	const bool bReapingDue = World && IsReapingDue(Now);
	const bool bHarvestDue = World && !bReapingDue && IsHarvestDue(Now);
	const int32 Only = bReapingDue ? GraveReapingAbility : (bHarvestDue ? SoulHarvestAbility : INDEX_NONE);
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		const bool bHeldBack = Only != INDEX_NONE ? Index != Only
												   : (Index == SoulHarvestAbility || Index == GraveReapingAbility);
		if (bHeldBack)
		{
			Abilities[Index].Phase = PhaseNeverReached;
		}
	}
	return Abilities;
}

void ACataclysmGraveGatekeeperCharacter::BeginEnemyAbilityWindUp(int32 Index, AActor* Target)
{
	if (Index == SoulHarvestAbility)
	{
		BeginTheHarvest();
		return;
	}
	if (Index == GraveSoulSiphonAbility)
	{
		AimTheSiphon(Target);
		return;
	}
	if (Index == GraveReapingAbility)
	{
		BeginTheReaping();
		return;
	}
	if (Index != DreadCleaveAbility && Index != SoulfallAbility && Index != GraveGraspAbility)
	{
		Super::BeginEnemyAbilityWindUp(Index, Target);
		return;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	WindUpBeganAtSeconds = static_cast<float>(World->GetTimeSeconds());
	PendingWindUpAbility = Index;

	if (Index == DreadCleaveAbility)
	{
		// FROM WHERE IT STANDS NOW, which is where the marker's point is drawn (D3).
		CleaveFrom = GetActorLocation();
		bCleaveFromKnown = true;
	}
	else
	{
		// ON THE PLACE THE BRAIN AIMED AT, which is on the floor under the player as the wind-up began (D5). Grave Grasp's
		// lane runs through the same place, fixed now (c): nothing re-aims it while the hand runs.
		const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
		const FVector Aim = Brain && Brain->WindingUpAbility == Index
			? Brain->WindUpAimedAt
			: ACataclysmEnemyController::FloorUnder(this, Target ? Target->GetActorLocation() : GetActorLocation());
		if (Index == SoulfallAbility)
		{
			MarkTheSoulfall(Aim);
		}
		else
		{
			MarkTheGrasp(Aim);
		}
	}
	StartPendingWindUpClip();
}

void ACataclysmGraveGatekeeperCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	if (Index == SoulHarvestAbility)
	{
		StrikeWithTheHarvest();
		return;
	}
	if (Index == DreadCleaveAbility)
	{
		StrikeWithTheCleave(AimedAt);
		return;
	}
	if (Index == SoulfallAbility)
	{
		if (Row.IsEmpty())
		{
			MarkTheSoulfall(AimedAt);
		}
		StrikeWithSoulfall();
		return;
	}
	if (Index == GraveGraspAbility)
	{
		if (!bGraspLaneFixed)
		{
			MarkTheGrasp(AimedAt);
		}
		ReleaseTheGrasp();
		return;
	}
	if (Index == GraveSoulSiphonAbility)
	{
		if (!bSiphonAimed)
		{
			AimTheSiphon(Target);
		}
		BeginTheSiphon();
		return;
	}
	if (Index == GraveReapingAbility)
	{
		// ITS WIND-UP ENDING LANDS NOTHING: the first blow is its `Tick`'s, on the same second.
		if (!bReaping)
		{
			BeginTheReaping();
		}
		return;
	}
	Super::UseEnemyAbility(Index, Target, AimedAt);
}

float ACataclysmGraveGatekeeperCharacter::DesignedSecondsBetweenAttacks() const
{
	return FCataclysmDeathBossAttacks::CleaveIntervalSeconds;
}

float ACataclysmGraveGatekeeperCharacter::DeathCleaveDelaySeconds()
{
	return StrikeAlignedDelaySeconds(FCataclysmDeathBossAttacks::CleaveClipStrikeSeconds,
									 FCataclysmDeathBossAttacks::WarningSeconds, MinimumPlayRate, MaximumPlayRate);
}

float ACataclysmGraveGatekeeperCharacter::DeathCleavePlayRate()
{
	return StrikeAlignedPlayRate(FCataclysmDeathBossAttacks::CleaveClipStrikeSeconds,
								 FCataclysmDeathBossAttacks::WarningSeconds, MinimumPlayRate, MaximumPlayRate);
}

float ACataclysmGraveGatekeeperCharacter::DeathSoulfallDelaySeconds()
{
	return StrikeAlignedDelaySeconds(FCataclysmDeathBossAttacks::SoulfallClipStrikeSeconds,
									 FCataclysmDeathBossAttacks::WarningSeconds, MinimumPlayRate, MaximumPlayRate);
}

float ACataclysmGraveGatekeeperCharacter::DeathSoulfallPlayRate()
{
	return StrikeAlignedPlayRate(FCataclysmDeathBossAttacks::SoulfallClipStrikeSeconds,
								 FCataclysmDeathBossAttacks::WarningSeconds, MinimumPlayRate, MaximumPlayRate);
}

float ACataclysmGraveGatekeeperCharacter::GraveGraspDelaySeconds()
{
	return StrikeAlignedDelaySeconds(FCataclysmDeathBossAttacks::GraspClipReleaseSeconds,
									 FCataclysmDeathBossAttacks::WarningSeconds, MinimumPlayRate, MaximumPlayRate);
}

float ACataclysmGraveGatekeeperCharacter::GraveGraspPlayRate()
{
	return StrikeAlignedPlayRate(FCataclysmDeathBossAttacks::GraspClipReleaseSeconds,
								 FCataclysmDeathBossAttacks::WarningSeconds, MinimumPlayRate, MaximumPlayRate);
}

void ACataclysmGraveGatekeeperCharacter::StartPendingWindUpClip()
{
	if (PendingWindUpAbility != DreadCleaveAbility && PendingWindUpAbility != SoulfallAbility
		&& PendingWindUpAbility != GraveGraspAbility)
	{
		Super::StartPendingWindUpClip();
		return;
	}
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// THE WIND-UP HAS TO STILL BE HAPPENING, as the Gatekeeper's own check says.
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (!Brain || Brain->WindingUpAbility != PendingWindUpAbility)
	{
		PendingWindUpAbility = INDEX_NONE;
		return;
	}
	// EACH CLIP WAITS SO ITS STRIKE MEETS THE BLOW: Dread Cleave's and Soulfall's hammer, and Grave Grasp's release, measured
	// 2026-12-11, meeting the hand's start as the marker ends.
	const bool bCleave = PendingWindUpAbility == DreadCleaveAbility;
	const bool bGrasp = PendingWindUpAbility == GraveGraspAbility;
	const float Delay = bCleave ? DeathCleaveDelaySeconds() : bGrasp ? GraveGraspDelaySeconds() : DeathSoulfallDelaySeconds();
	const float Elapsed = static_cast<float>(World->GetTimeSeconds()) - WindUpBeganAtSeconds;
	if (Elapsed + UE_KINDA_SMALL_NUMBER < Delay)
	{
		return;
	}
	PendingWindUpAbility = INDEX_NONE;
	if (bGrasp)
	{
		PlayOneShotAtRate(GraveGraspAnimation.Get(), GraveGraspPlayRate());
		bWindUpsClipPlays = true;
		return;
	}
	PlayOneShotAtRate(bCleave ? DeathCleaveAnimation.Get() : DeathSoulfallAnimation.Get(),
					  bCleave ? DeathCleavePlayRate() : DeathSoulfallPlayRate());
	bWindUpsClipPlays = true;
}

void ACataclysmGraveGatekeeperCharacter::StrikeWithTheCleave(const FVector& AimedAt)
{
	using Attacks = FCataclysmDeathBossAttacks;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// THE GROUND THE MARKER SHOWED (D3): from where the wind-up began, towards where it was aimed -- not along the way it
	// faces as the blow lands, which a turn during the wind-up would change.
	const FVector From = bCleaveFromKnown ? CleaveFrom : GetActorLocation();
	bCleaveFromKnown = false;
	FVector Facing = AimedAt - From;
	Facing.Z = 0.0f;
	if (Facing.IsNearlyZero())
	{
		Facing = GetActorForwardVector();
	}
	// TO THE BODY'S CENTRE FOR ITS REACH AND TO ITS EDGE FOR ITS ANGLE, as every creature's cone search measures.
	const TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInCone(
		World, this, From, Facing, Attacks::CleaveRadiusCm, Attacks::CleaveAngleDegrees);
	StrikeThese(Caught, Attacks::CleaveDamagePercent, CleaveTags);
}

void ACataclysmGraveGatekeeperCharacter::MarkTheSoulfall(const FVector& Aim)
{
	using Attacks = FCataclysmDeathBossAttacks;
	ClearTheSoulfallMarkers();
	Row = Attacks::SoulfallCentres(GetActorLocation(), Aim, GetActorForwardVector());
	for (const FVector& Centre : Row)
	{
		// AS LONG AS THE CONTROLLER SHOWS ITS OWN MARKERS: the wind-up and one thinking interval. Taken away at the blow.
		RowMarkers.Add(ACataclysmTelegraphMarker::ShowCircle(
			this, Centre, Attacks::SoulfallRadiusCm,
			Attacks::WarningSeconds + ACataclysmEnemyController::ThinkIntervalSeconds));
	}
}

void ACataclysmGraveGatekeeperCharacter::StrikeWithSoulfall()
{
	using Attacks = FCataclysmDeathBossAttacks;
	UWorld* World = GetWorld();
	ClearTheSoulfallMarkers();
	if (!World || Row.IsEmpty())
	{
		Row.Reset();
		return;
	}

	// ONE BLOW A BODY, HOWEVER MANY CIRCLES IT STANDS IN (D7): its centre within 3 m of a circle's across the ground
	// (D8), the test a ground zone's `Covers` makes. The search is wider than the circle because it measures in three
	// dimensions from the floor to a body's middle; the flat test decides.
	TArray<AActor*> Caught;
	for (const FVector& Centre : Row)
	{
		for (AActor* Found : UCataclysmTargeting::FindEnemiesInSphere(World, this, Centre, Attacks::SoulfallRadiusCm * 2.0f))
		{
			if (FVector::Dist2D(Found->GetActorLocation(), Centre) <= Attacks::SoulfallRadiusCm)
			{
				Caught.AddUnique(Found);
			}
		}
	}
	StrikeThese(Caught, Attacks::SoulfallDamagePercent, DeathSoulfallTags);

	// THEN OPEN-GRAVE GROUND IN EACH CIRCLE FOR 10 S (D9): the open graves' 40% a second of its weapon damage, priced once
	// now. The ordinary kind of ground, which burns the player's side and never its own, so no Risen burns in it and none
	// is raised from it.
	const float PerSecond = UCataclysmSkillEffects::WeaponDamageOf(UCataclysmTargeting::AbilitySystemOf(this))
		* FCataclysmOpenGrave::HitShareOfTheBossPerSecond;
	RowGround.Reset();
	for (const FVector& Centre : Row)
	{
		RowGround.Add(ACataclysmGroundZone::Spawn(this, Centre, Attacks::SoulfallRadiusCm,
												  Attacks::SoulfallGroundSeconds, PerSecond));
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s's Soulfall: %d struck, ground at %.1f a second"), *GetNameSafe(this),
		   Caught.Num(), PerSecond);
	Row.Reset();
}

void ACataclysmGraveGatekeeperCharacter::MarkTheGrasp(const FVector& Aim)
{
	using Attacks = FCataclysmDeathBossAttacks;
	ClearTheGrasp();
	// FROM ITS FEET, THROUGH THE AIM, TO THE WALL (G1): both ends fixed now, so a player who leaves the lane escapes it.
	GraspFrom = ACataclysmEnemyController::FloorUnder(this, GetActorLocation());
	GraspTo = Attacks::GraspLaneEnd(GraspFrom, FVector(Aim.X, Aim.Y, GraspFrom.Z), Bier, bHasBier, GetActorForwardVector());
	bGraspLaneFixed = true;
	// AS LONG AS THE CONTROLLER SHOWS ITS OWN MARKERS: the wind-up and one thinking interval. Taken away as the hand goes.
	GraspMarker = ACataclysmTelegraphMarker::ShowLine(this, GraspFrom, GraspTo, Attacks::GraspHalfWidthCm,
													  Attacks::WarningSeconds + ACataclysmEnemyController::ThinkIntervalSeconds);
}

ACataclysmTelegraphMarker* ACataclysmGraveGatekeeperCharacter::GraspLaneMarker() const
{
	return GraspMarker.Get();
}

ACataclysmGraveGraspHand* ACataclysmGraveGatekeeperCharacter::GraspHand() const
{
	return Hand.Get();
}

void ACataclysmGraveGatekeeperCharacter::ReleaseTheGrasp()
{
	if (!bGraspLaneFixed)
	{
		return;
	}
	if (GraspMarker.IsValid())
	{
		GraspMarker->Destroy();
	}
	GraspMarker.Reset();
	if (Hand.IsValid())
	{
		Hand->Destroy();
	}
	HandAt = GraspFrom;
	bHandRunning = true;
	bLastGraspCaught = false;
	GraspStruck.Reset();
	Hand = ACataclysmGraveGraspHand::Spawn(this, HandAt + FVector(0.0f, 0.0f, ACataclysmGraveGraspHand::OrbCm * 0.5f));
}

void ACataclysmGraveGatekeeperCharacter::StepTheGrasp(float DeltaSeconds)
{
	using Attacks = FCataclysmDeathBossAttacks;
	UWorld* World = GetWorld();
	if (!World || !bHandRunning || DeltaSeconds <= 0.0f)
	{
		return;
	}

	// THE STRETCH RUN THIS FRAME, along the lane and no further than its end, which the last frame lands on exactly.
	const FVector Before = HandAt;
	const double LaneLeft = FVector::Dist2D(Before, GraspTo);
	const bool bReachesTheEnd = Attacks::GraspSpeedCmPerSecond * DeltaSeconds >= LaneLeft;
	const double Run = bReachesTheEnd ? LaneLeft : Attacks::GraspSpeedCmPerSecond * DeltaSeconds;
	const FVector Along = (GraspTo - GraspFrom).GetSafeNormal2D();
	const FVector After = bReachesTheEnd ? GraspTo : Before + Along * Run;

	// WHAT IT PASSED, NEAREST THE BOSS FIRST: each body of the player's side whose centre came within the lane's half width
	// and its own radius of the stretch, the Psyker's lane test. The search is wider than the stretch because it measures
	// in three dimensions from the floor to a body's middle; the flat test decides.
	const FVector Start2D(Before.X, Before.Y, 0.0f);
	const FVector End2D(After.X, After.Y, 0.0f);
	const float SearchCm = static_cast<float>(Run * 0.5) + Attacks::GraspHalfWidthCm + 200.0f;
	TArray<TPair<float, AActor*>> Passed;
	for (AActor* Found : UCataclysmTargeting::FindEnemiesInSphere(World, this, (Before + After) * 0.5f, SearchCm))
	{
		if (!Found || GraspStruck.Contains(Found))
		{
			continue;
		}
		const FVector At(Found->GetActorLocation().X, Found->GetActorLocation().Y, 0.0f);
		const ACharacter* Body = Cast<ACharacter>(Found);
		const float Reach = Attacks::GraspHalfWidthCm
			+ (Body && Body->GetCapsuleComponent() ? Body->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.0f);
		if (FMath::PointDistToSegment(At, Start2D, End2D) <= Reach)
		{
			Passed.Add({static_cast<float>(FVector::DotProduct(At - Start2D, Along)), Found});
		}
	}
	Passed.Sort([](const TPair<float, AActor*>& A, const TPair<float, AActor*>& B) { return A.Key < B.Key; });

	for (const TPair<float, AActor*>& One : Passed)
	{
		AActor* Struck = One.Value;
		GraspStruck.Add(Struck);
		ACataclysmPlayerCharacter* Player = Cast<ACataclysmPlayerCharacter>(Struck);

		// THE BLOW FIRST, so the shard it earns is recorded where the player was caught (b); a minion takes it and the hand
		// goes on (G8).
		StrikeThese({Struck}, Attacks::GraspDamagePercent, GraveGraspTags);
		if (!Player)
		{
			continue;
		}

		// THEN THE DRAG TO 3 M IN FRONT OF IT ALONG THE LANE, through the game's one displacement body: swept, so it stops
		// at a headstone, a wall or a Risen, and under the halving, resistance, immunity and ceiling every pull is (a).
		LastGraspCatch = Player->GetActorLocation();
		bLastGraspCaught = true;
		const FVector Mine = GetActorLocation();
		const FVector Destination =
			FVector(Mine.X, Mine.Y, LastGraspCatch.Z) + Along * Attacks::GraspLeavesAtCm;
		UCataclysmSkillEffects::ApplyPullFrom(this, Player, Destination, 0.0f);

		// AND THE HAND STOPS AT THE PLAYER IT CAUGHT (G3).
		HandAt = Before + Along * FMath::Max(0.0f, One.Key);
		UE_LOG(LogCataclysm, Log, TEXT("%s's Grave Grasp caught %s at %s and dragged them to %s"), *GetNameSafe(this),
			   *GetNameSafe(Player), *LastGraspCatch.ToCompactString(), *Player->GetActorLocation().ToCompactString());
		ClearTheGrasp();
		return;
	}

	HandAt = After;
	if (Hand.IsValid())
	{
		Hand->SetActorLocation(HandAt + FVector(0.0f, 0.0f, ACataclysmGraveGraspHand::OrbCm * 0.5f));
	}
	// AT THE WALL, HAVING CAUGHT NOBODY.
	if (bReachesTheEnd)
	{
		UE_LOG(LogCataclysm, Log, TEXT("%s's Grave Grasp reached the wall at %s and caught nobody"), *GetNameSafe(this),
			   *GraspTo.ToCompactString());
		ClearTheGrasp();
	}
}

void ACataclysmGraveGatekeeperCharacter::ClearTheGrasp()
{
	if (GraspMarker.IsValid())
	{
		GraspMarker->Destroy();
	}
	GraspMarker.Reset();
	if (Hand.IsValid())
	{
		Hand->Destroy();
	}
	Hand.Reset();
	bHandRunning = false;
	bGraspLaneFixed = false;
	GraspStruck.Reset();
}

void ACataclysmGraveGatekeeperCharacter::AimTheSiphon(AActor* Target)
{
	using Attacks = FCataclysmDeathBossAttacks;
	if (!GetWorld())
	{
		return;
	}
	ClearTheSiphon();

	// AT THE PLAYER AS THE WARNING BEGINS, and held there for the warning (a judgement): the 0.4 s cone shows where the
	// channel starts. It turns only once the channel runs.
	SiphonTarget = Target;
	FVector Toward = Target ? Target->GetActorLocation() - GetActorLocation() : GetActorForwardVector();
	Toward.Z = 0.0f;
	SiphonDirection = Toward.IsNearlyZero() ? GetActorForwardVector().GetSafeNormal2D() : Toward.GetSafeNormal();
	bSiphonAimed = true;
	SetActorRotation(SiphonDirection.Rotation());

	// IT STANDS FOR THE WARNING AND THE CHANNEL (a judgement), as it hovers for the Harvest: the cone turns, it does not walk.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}

	// THE CONE FOR THE WARNING ONLY, one thinking interval longer as the controller's own markers are, so its fill sweeps
	// out to the tip over the warning as every other warning's does. `BeginTheSiphon` takes it away as the channel begins:
	// the owner, 2026-12-13, "I want to remove the ground marker once he's actually firing the beam though. It looks goofy
	// right now and the beam is pretty obvious on its own, we don't need the warning indicator". UNTIL 2026-12-12 IT WAS
	// GIVEN THE WARNING AND THE CHANNEL, so its fill took 5.35 s to reach the tip and showed "not yet" where the channel
	// already struck: the owner was struck at 14.3 m with the fill at 8.1 m. From then until 2026-12-13 it was drawn whole
	// for the channel.
	SiphonMarker = ACataclysmTelegraphMarker::ShowCone(
		this, ACataclysmEnemyController::FloorUnder(this, GetActorLocation()), SiphonDirection, Attacks::SiphonLengthCm,
		Attacks::SiphonAngleDegrees, Attacks::SiphonWarningSeconds + ACataclysmEnemyController::ThinkIntervalSeconds);
	PlayOneShotAtRate(SiphonTargetingAnimation.Get(), 1.0f);
}

void ACataclysmGraveGatekeeperCharacter::BeginTheSiphon()
{
	using Attacks = FCataclysmDeathBossAttacks;
	const UWorld* World = GetWorld();
	if (!World || !bSiphonAimed || bSiphoning)
	{
		return;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	bSiphoning = true;
	SiphonBeganAt = Now;
	NextSiphonBlowAt = Now + Attacks::SiphonTickSeconds;
	NextSiphonLoopAt = Now + Attacks::SiphonLoopClipSeconds;
	SiphonHeld = 0.0f;
	SiphonPlayerBlows = 0;
	SiphonEnteredAt.Reset();
	// THE GROUND CONE IS TAKEN AWAY AS THE CHANNEL BEGINS: the beam drawn below shows where it strikes. The owner,
	// 2026-12-13: "I want to remove the ground marker once he's actually firing the beam though. It looks goofy right now
	// and the beam is pretty obvious on its own, we don't need the warning indicator". It warned for the 1.1 s before the
	// first blow can land, its fill sweeping out to the tip, and that warning is unchanged.
	if (SiphonMarker.IsValid())
	{
		SiphonMarker->Destroy();
	}
	SiphonMarker.Reset();
	PlayOneShotAtRate(SiphonLoopAnimation.Get(), 1.0f);
	// AN EFFECT FROM IT ALONG THE CONE FOR THE CHANNEL, a beam in the pack's own colour, turned with the cone in
	// `StepTheSiphon`: the owner's ruling of 2026-12-12, "give it an actual visual effect if possible". Since 2026-12-13 it
	// is the only drawing of the cone while the channel runs.
	if (Stream.IsValid())
	{
		Stream->Destroy();
	}
	Stream = ACataclysmSplineEffect::Draw(this, ACataclysmSplineEffect::SiphonSystemPath,
										  ACataclysmEnemyController::FloorUnder(this, GetActorLocation()), SiphonDirection,
										  Attacks::SiphonLengthCm, UCataclysmSkillEffects::DamageTypeOf(this));
	UE_LOG(LogCataclysm, Log, TEXT("%s begins Soul Siphon at %s with %d Souls"), *GetNameSafe(this),
		   *GetNameSafe(SiphonTarget.Get()), Souls);
}

void ACataclysmGraveGatekeeperCharacter::StepTheSiphon(float DeltaSeconds)
{
	using Attacks = FCataclysmDeathBossAttacks;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!bSiphoning)
	{
		// A WARNING ITS BRAIN NO LONGER WINDS UP gives back its walking and takes the cone away, so an abandoned wind-up
		// does not leave it standing. A test that aims the Siphon with no brain keeps it aimed.
		const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
		if (bSiphonAimed && Brain && Brain->WindingUpAbility != GraveSoulSiphonAbility)
		{
			ClearTheSiphon();
			if (!bHarvesting && !bReaping && !UCataclysmSkillEffects::IsDead(this))
			{
				WalkAgain();
			}
		}
		return;
	}
	// A PHASE CHANGE ENDS IT AT ONCE, WITH NO SOUL (a judgement): the Grave's channel takes its place.
	if (IsChangingPhase())
	{
		EndTheSiphon(false);
		return;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	const FVector Mine = GetActorLocation();

	// THE TURN AFTER ITS TARGET, NO FASTER THAN 45 DEGREES A SECOND, the shorter way round.
	AActor* Followed = SiphonTarget.Get();
	if (Followed && DeltaSeconds > 0.0f)
	{
		FVector Want = Followed->GetActorLocation() - Mine;
		Want.Z = 0.0f;
		if (!Want.IsNearlyZero())
		{
			Want.Normalize();
			const float Between = FMath::RadiansToDegrees(
				FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(SiphonDirection, Want)), -1.0f, 1.0f)));
			const float MostTurn = Attacks::SiphonTurnDegreesPerSecond * DeltaSeconds;
			if (Between <= MostTurn)
			{
				SiphonDirection = Want;
			}
			else
			{
				const float Side = FVector::CrossProduct(SiphonDirection, Want).Z >= 0.0f ? 1.0f : -1.0f;
				SiphonDirection = SiphonDirection.RotateAngleAxis(Side * MostTurn, FVector::UpVector).GetSafeNormal2D();
			}
		}
	}
	SetActorRotation(SiphonDirection.Rotation());
	if (Stream.IsValid())
	{
		Stream->Follow(ACataclysmEnemyController::FloorUnder(this, Mine), SiphonDirection);
	}

	// WHO STANDS IN THE CONE NOW: to the body's centre, as Dread Cleave's search measures.
	const TArray<AActor*> Caught = UCataclysmTargeting::FindEnemiesInCone(
		World, this, Mine, SiphonDirection, Attacks::SiphonLengthCm, Attacks::SiphonAngleDegrees);

	// THE HOLD IS BY WHERE THE TARGET STANDS, frame by frame, so a blow it evades still counts (ruled 2026-12-10). The
	// tether is drawn while it stands in the cone, and taken away the frame it leaves.
	const bool bHolds = Followed && Caught.Contains(Followed);
	if (bHolds)
	{
		SiphonHeld += DeltaSeconds;
		if (Tether.IsValid())
		{
			Tether->Span(Mine, Followed->GetActorLocation());
		}
		else
		{
			Tether = ACataclysmDeviceWire::Stretch(World, this, Mine, Followed->GetActorLocation(),
												   CataclysmSoulSiphon::TetherColourHex);
		}
	}
	else if (Tether.IsValid())
	{
		Tether->Destroy();
		Tether.Reset();
	}

	// WHEN EACH BODY CAME INTO THE CONE: recorded the first frame it is in, forgotten the frame it is not.
	for (AActor* One : Caught)
	{
		if (One && !SiphonEnteredAt.Contains(One))
		{
			SiphonEnteredAt.Add(One, Now);
		}
	}
	for (auto It = SiphonEnteredAt.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !Caught.Contains(It.Key().Get()))
		{
			It.RemoveCurrent();
		}
	}

	// A BLOW ON EACH HALF SECOND OF THE CHANNEL, 0.5 TO 4.0 (TO 5.0 FROM ABILITY LEVEL 1), to every body of the player's
	// side that has stood in the cone `SiphonGraceSeconds` without leaving it (2026-12-12). ITS BLOWS KNOCK OUT NO SHARD
	// (ruled 2026-12-10): row 5's list of the blows that do does not name it.
	const float Ends = SiphonBeganAt + Attacks::SiphonChannelSecondsAt(ContributedAbilityLevel);
	while (NextSiphonBlowAt <= Ends + UE_KINDA_SMALL_NUMBER && Now + UE_KINDA_SMALL_NUMBER >= NextSiphonBlowAt)
	{
		TArray<AActor*> LongEnough;
		for (AActor* One : Caught)
		{
			const float* Entered = SiphonEnteredAt.Find(One);
			if (Entered && NextSiphonBlowAt - *Entered + UE_KINDA_SMALL_NUMBER >= Attacks::SiphonGraceSeconds)
			{
				LongEnough.Add(One);
				if (Cast<ACataclysmPlayerCharacter>(One))
				{
					++SiphonPlayerBlows;
				}
			}
		}
		bSiphonBlowLanding = true;
		StrikeThese(LongEnough, Attacks::SiphonDamagePercent, SoulSiphonTags);
		bSiphonBlowLanding = false;
		NextSiphonBlowAt += Attacks::SiphonTickSeconds;
	}

	// SOUL_SIPHON_LOOP AGAIN EACH TIME IT ENDS, while the channel runs.
	if (Now + UE_KINDA_SMALL_NUMBER >= NextSiphonLoopAt && NextSiphonLoopAt < Ends)
	{
		PlayOneShotAtRate(SiphonLoopAnimation.Get(), 1.0f);
		NextSiphonLoopAt += Attacks::SiphonLoopClipSeconds;
	}

	if (Now + UE_KINDA_SMALL_NUMBER >= Ends)
	{
		EndTheSiphon(true);
	}
}

void ACataclysmGraveGatekeeperCharacter::EndTheSiphon(bool bCompleted)
{
	using Attacks = FCataclysmDeathBossAttacks;
	const int32 Before = Souls;
	LastSiphonHeld = SiphonHeld;
	if (bCompleted && SiphonHeld + UE_KINDA_SMALL_NUMBER >= Attacks::SiphonHoldSecondsForASoul)
	{
		SetSouls(Souls + 1);
	}
	bLastSiphonGainedASoul = Souls > Before;
	UE_LOG(LogCataclysm, Log, TEXT("%s's Soul Siphon %s: held %s for %.2f s, %d blows on the player; Souls %d to %d"),
		   *GetNameSafe(this), bCompleted ? TEXT("ended") : TEXT("was broken off"), *GetNameSafe(SiphonTarget.Get()),
		   SiphonHeld, SiphonPlayerBlows, Before, Souls);
	ClearTheSiphon();
	if (bCompleted)
	{
		PlayOneShotAtRate(SiphonEndAnimation.Get(), 1.0f);
	}
	if (!bHarvesting && !bReaping && !UCataclysmSkillEffects::IsDead(this))
	{
		WalkAgain();
	}
}

void ACataclysmGraveGatekeeperCharacter::ClearTheSiphon()
{
	if (SiphonMarker.IsValid())
	{
		SiphonMarker->Destroy();
	}
	SiphonMarker.Reset();
	if (Tether.IsValid())
	{
		Tether->Destroy();
	}
	Tether.Reset();
	if (Stream.IsValid())
	{
		Stream->Destroy();
	}
	Stream.Reset();
	SiphonEnteredAt.Reset();
	bSiphoning = false;
	bSiphonAimed = false;
	bSiphonBlowLanding = false;
	SiphonTarget.Reset();
}

ACataclysmTelegraphMarker* ACataclysmGraveGatekeeperCharacter::SiphonCone() const
{
	return SiphonMarker.Get();
}

ACataclysmDeviceWire* ACataclysmGraveGatekeeperCharacter::SiphonTether() const
{
	return Tether.Get();
}

ACataclysmSplineEffect* ACataclysmGraveGatekeeperCharacter::SiphonStream() const
{
	return Stream.Get();
}

void ACataclysmGraveGatekeeperCharacter::ClearTheSoulfallMarkers()
{
	for (const TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker : RowMarkers)
	{
		if (Marker.IsValid())
		{
			Marker->Destroy();
		}
	}
	RowMarkers.Reset();
}

TArray<ACataclysmTelegraphMarker*> ACataclysmGraveGatekeeperCharacter::SoulfallMarkers() const
{
	TArray<ACataclysmTelegraphMarker*> Out;
	for (const TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker : RowMarkers)
	{
		if (Marker.IsValid())
		{
			Out.Add(Marker.Get());
		}
	}
	return Out;
}

TArray<ACataclysmGroundZone*> ACataclysmGraveGatekeeperCharacter::LastSoulfallGround() const
{
	TArray<ACataclysmGroundZone*> Out;
	for (const TWeakObjectPtr<ACataclysmGroundZone>& Patch : RowGround)
	{
		if (Patch.IsValid())
		{
			Out.Add(Patch.Get());
		}
	}
	return Out;
}

void ACataclysmGraveGatekeeperCharacter::BeginTheHarvest()
{
	const UWorld* World = GetWorld();
	if (!World || !bHasBier || bHarvesting)
	{
		return;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());

	// THE NEXT IN 22 SECONDS (18 FROM ABILITY LEVEL 4), counted from this one's start.
	NextHarvestAt = Now + FCataclysmGraveHarvest::IntervalSecondsAt(ContributedAbilityLevel);
	bHarvesting = true;
	bStruck = false;
	HarvestBeganAt = Now;
	HarvestFrom = GetActorLocation();
	StandUntil = -1.0f;

	// IT HOVERS: no walking of its own until the Harvest is over, so nothing its brain asks moves it off its line.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	// THE HOVER'S CLIP, `Travel_Mode_Start`, at its made speed: it lasts the hover's 1.2 s.
	bHarvestSwingStarted = false;
	NextHarvestLoopAt = Now + FCataclysmGraveHarvest::TravelSeconds;
	PlayOneShotAtRate(ReapingTravelAnimation.Get(), 1.0f);
	UE_LOG(LogCataclysm, Log, TEXT("%s begins the Harvest with %d Souls"), *GetNameSafe(this), Souls);
}

void ACataclysmGraveGatekeeperCharacter::StepTheHarvest(float NowSeconds, float DeltaSeconds)
{
	using Rule = FCataclysmGraveHarvest;

	const float Elapsed = NowSeconds - HarvestBeganAt;
	const FVector OnTheBier(Bier.X, Bier.Y, HarvestFrom.Z);

	// TO THE BIER, IN A STRAIGHT LINE OVER THE HEADSTONES, in `TravelSeconds` (a judgement).
	if (Elapsed + UE_KINDA_SMALL_NUMBER < Rule::TravelSeconds)
	{
		SetActorLocation(FMath::Lerp(HarvestFrom, OnTheBier, FMath::Clamp(Elapsed / Rule::TravelSeconds, 0.0f, 1.0f)));
		return;
	}
	if (!GetActorLocation().Equals(OnTheBier, 0.1))
	{
		SetActorLocation(OnTheBier);
	}

	// ITS REACH MARKED FOR THE WIND-UP, on the ground under it.
	if (!ReachMarker.IsValid() && !bStruck)
	{
		const float FeetDown = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
		const float Left = FMath::Max(UE_KINDA_SMALL_NUMBER, Rule::TravelSeconds + Rule::WindUpSeconds - Elapsed);
		ReachMarker = ACataclysmTelegraphMarker::ShowCircle(
			this, FVector(Bier.X, Bier.Y, OnTheBier.Z - FeetDown), Rule::ReachCm, Left);
	}

	// THE WIND-UP'S CLIPS: `Ultimate_Targeting_Loop` held from the arrival, again each time it ends, until the swing; then
	// `Ultimate_Swing_120fps` started 0.801 s before the blow, so its hammer comes down on it. The blow does not move.
	if (!bHarvestSwingStarted && !bStruck)
	{
		if (Elapsed + UE_KINDA_SMALL_NUMBER >= Rule::SwingStartsAtSeconds)
		{
			bHarvestSwingStarted = true;
			PlayOneShotAtRate(UltimateAnimation.Get(), 1.0f);
		}
		else if (NowSeconds + UE_KINDA_SMALL_NUMBER >= NextHarvestLoopAt)
		{
			PlayOneShotAtRate(ReapingLoopAnimation.Get(), 1.0f);
			NextHarvestLoopAt += Rule::WindUpLoopClipSeconds;
		}
	}

	// THE WIND-UP ENDED: the blow, whether or not its brain lands the ability first.
	if (Elapsed + UE_KINDA_SMALL_NUMBER >= Rule::TravelSeconds + Rule::WindUpSeconds)
	{
		StrikeWithTheHarvest();
		return;
	}

	// THE PULL ON THE PLAYER, through its capsule's sweep, so a headstone or a wall it is walked into holds it there, and
	// by the one step every steady pull makes, so an immunity to crowd control stops it.
	UWorld* World = GetWorld();
	for (TActorIterator<ACataclysmPlayerCharacter> It(World); It; ++It)
	{
		ACataclysmPlayerCharacter* Player = *It;
		if (!IsValid(Player) || UCataclysmSkillEffects::IsDead(Player))
		{
			continue;
		}
		UCataclysmSkillEffects::DrawSteadily(this, Player, Bier, Rule::PullCmPerSecond * DeltaSeconds);
	}

	// AND EVERY RISEN DRAWN TO THE BIER, its own walking off and attacking nothing while it is drawn.
	for (TActorIterator<ACataclysmGraveRisenCharacter> It(World); It; ++It)
	{
		ACataclysmGraveRisenCharacter* Risen = *It;
		if (!IsValid(Risen) || UCataclysmSkillEffects::IsDead(Risen))
		{
			continue;
		}
		if (!Risen->bDrawnToTheBier)
		{
			// A RISEN STILL CLIMBING OUT OF ITS GRAVE STANDS AT ONCE, so it is drawn along the ground and not under it
			// (slice 3c, G9). The climb's end switches its walking on; the lines below switch it off again.
			Risen->EndTheClimb();
			Risen->bDrawnToTheBier = true;
			DrawnRisen.Add(Risen);
			if (UCharacterMovementComponent* Movement = Risen->GetCharacterMovement())
			{
				Movement->StopMovementImmediately();
				Movement->DisableMovement();
			}
		}
		Risen->SetActorLocation(
			Rule::MovedTowards(Risen->GetActorLocation(), Bier, Rule::DrawCmPerSecond, DeltaSeconds));
	}
}

void ACataclysmGraveGatekeeperCharacter::StrikeWithTheHarvest()
{
	using Rule = FCataclysmGraveHarvest;

	UWorld* World = GetWorld();
	if (!World || !bHarvesting || bStruck)
	{
		return;
	}
	bStruck = true;
	if (ReachMarker.IsValid())
	{
		ReachMarker->Destroy();
	}
	ReachMarker.Reset();

	const FVector OnTheBier(Bier.X, Bier.Y, HarvestFrom.Z);
	SetActorLocation(OnTheBier);
	// ITS SWING STARTED 0.801 s AGO (`StepTheHarvest`). Only a blow its brain lands before that starts it here.
	if (!bHarvestSwingStarted)
	{
		bHarvestSwingStarted = true;
		PlayOneShotAtRate(UltimateAnimation.Get(), 1.0f);
	}

	// EVERYTHING WITHIN 10 M OF THE BIER: the player, as an area blow that nothing shelters from and nothing evades.
	const FGameplayTagContainer BlowTags = UCataclysmSkillShapes::TagsFromCell(SoulHarvestTags);
	bool bStruckThePlayer = false;
	for (AActor* Hit : UCataclysmTargeting::FindEnemiesInSphere(World, this, OnTheBier, Rule::ReachCm))
	{
		bStruckThePlayer = bStruckThePlayer || Hit->IsA<ACataclysmPlayerCharacter>();
		UCataclysmSkillEffects::ApplyHit(this, Hit, Rule::DamagePercent, BlowTags);
	}

	// AND ITS OWN RISEN, which are on its side and so not among its enemies: struck by the same blow, and counted dead.
	int32 Killed = 0;
	for (TActorIterator<ACataclysmGraveRisenCharacter> It(World); It; ++It)
	{
		ACataclysmGraveRisenCharacter* Risen = *It;
		if (!IsValid(Risen) || UCataclysmSkillEffects::IsDead(Risen)
			|| FVector::Dist2D(Risen->GetActorLocation(), Bier) > Rule::ReachCm)
		{
			continue;
		}
		Killed += CataclysmGraveReapsTheRisen::StrikeToKill(this, Risen, Rule::DamagePercent, BlowTags) ? 1 : 0;
	}

	const int32 Before = Souls;
	Souls = Rule::SoulsAfterTheBlow(Souls, Killed, bStruckThePlayer, Rule::MostSoulsAt(ContributedAbilityLevel));
	LastRisenKilled = Killed;
	bLastStruckThePlayer = bStruckThePlayer;
	LetTheRisenGo();
	bHarvesting = false;

	// A MISS: no player struck and fewer than four Risen killed. It stands for 2.5 s without attacking.
	if (Rule::MissedWith(Killed, bStruckThePlayer))
	{
		StandUntil = static_cast<float>(World->GetTimeSeconds()) + Rule::StandSeconds;
		PlayOneShot(StandAnimation.Get());
	}
	else
	{
		WalkAgain();
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s's Harvest: %s, %d Risen killed; Souls %d to %d%s"), *GetNameSafe(this),
		   bStruckThePlayer ? TEXT("the player struck") : TEXT("no player struck"), Killed, Before, Souls,
		   StandUntil >= 0.0f ? TEXT("; it stands") : TEXT(""));
}

float ACataclysmGraveGatekeeperCharacter::HealthShareNow() const
{
	const UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this);
	if (!Mine)
	{
		return 1.0f;
	}
	const float MaxHealth = Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	return MaxHealth > 0.0f ? Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) / MaxHealth
							: 1.0f;
}

bool ACataclysmGraveGatekeeperCharacter::IsReapingDue(float NowSeconds) const
{
	// AT ONCE AFTER A LOAD BELOW 15% (R7, the Harvest's precedent): its clock is not saved, so it starts at 0. The hover and
	// the light still give the player 4.3 s of warning.
	return bHasBier && !bReaping && !bHarvesting && NowSeconds + UE_KINDA_SMALL_NUMBER >= NextReapingAt
		&& HealthShareNow() <= FCataclysmDeathBossAttacks::ReapingHealthFraction + UE_KINDA_SMALL_NUMBER
		&& !UCataclysmSkillEffects::IsDead(this);
}

FVector ACataclysmGraveGatekeeperCharacter::ReapingPlace() const
{
	// R6: 15 m FROM THE BIER TOWARDS THE MAUSOLEUM, at plus X, at the height it stands at.
	return FVector(Bier.X + FCataclysmDeathBossAttacks::ReapingPlaceFromTheBierCm, Bier.Y,
				   bReaping ? ReapingFrom.Z : GetActorLocation().Z);
}

ACataclysmDeviceWire* ACataclysmGraveGatekeeperCharacter::ReapingDoorway() const
{
	return Doorway.Get();
}

ACataclysmTelegraphMarker* ACataclysmGraveGatekeeperCharacter::ReapingReachMarker() const
{
	return ReapingMarker.Get();
}

bool ACataclysmGraveGatekeeperCharacter::IsReapingPulling() const
{
	return bReaping && bReapingArrived && ReapingBlowsDone < ReapingBlows;
}

void ACataclysmGraveGatekeeperCharacter::BeginTheReaping()
{
	const UWorld* World = GetWorld();
	if (!World || !bHasBier || bReaping)
	{
		return;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());

	// THE NEXT IN 20 SECONDS, counted from this one's start (R2). A Reaping dodged costs Souls, so the next is shorter.
	NextReapingAt = Now + FCataclysmDeathBossAttacks::ReapingIntervalSeconds;
	bReaping = true;
	ReapingBeganAt = Now;
	ReapingFrom = GetActorLocation();
	// ONE BLOW A SOUL IT HOLDS AS IT BEGINS, and never fewer than one: fixed now, whatever its Souls do during it.
	ReapingBlows = FCataclysmDeathBossAttacks::ReapingBlowsFor(Souls);
	ReapingBlowsDone = 0;
	ReapingSwingsStarted = 0;
	ReapingHits = 0;
	bReapingArrived = false;
	bReapingShardGiven = false;
	ClearTheReaping();

	// IT HOVERS, as for the Harvest: no walking of its own until the stand ends.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	PlayOneShotAtRate(ReapingTravelAnimation.Get(), 1.0f);
	UE_LOG(LogCataclysm, Log, TEXT("%s begins the Reaping with %d Souls: %d blows"), *GetNameSafe(this), Souls,
		   ReapingBlows);
}

void ACataclysmGraveGatekeeperCharacter::StepTheReaping(float NowSeconds, float DeltaSeconds)
{
	using Attacks = FCataclysmDeathBossAttacks;
	UWorld* World = GetWorld();
	if (!World || !bReaping)
	{
		return;
	}
	const float Elapsed = NowSeconds - ReapingBeganAt;
	const FVector Place = ReapingPlace();
	const FVector OnTheBier(Bier.X, Bier.Y, ReapingFrom.Z);
	const float LightAt = Attacks::ReapingTravelSeconds;
	const float FirstBlowAt = LightAt + Attacks::ReapingLightSeconds;
	const float LastBlowAt = FirstBlowAt + Attacks::ReapingBlowSeconds * static_cast<float>(ReapingBlows - 1);
	const float BackAt = LastBlowAt + Attacks::ReapingTravelSeconds;
	const float EndsAt = BackAt + Attacks::ReapingStandSeconds;

	// TO THE STEPS, IN A STRAIGHT LINE OVER THE HEADSTONES, in the Harvest's 1.2 s (a judgement).
	if (!bReapingArrived)
	{
		if (Elapsed + UE_KINDA_SMALL_NUMBER < LightAt)
		{
			SetActorLocation(FMath::Lerp(ReapingFrom, Place, FMath::Clamp(Elapsed / LightAt, 0.0f, 1.0f)));
			return;
		}
		// THERE: facing the yard, the doorway lit behind it, its first reach marked for the light's 3.1 s, the loop begun.
		bReapingArrived = true;
		SetActorLocation(Place);
		FVector Yard = OnTheBier - Place;
		Yard.Z = 0.0f;
		if (!Yard.IsNearlyZero())
		{
			SetActorRotation(Yard.Rotation());
		}
		// R6: A LIT RECTANGLE ON THE MAUSOLEUM'S FACE, 2 m wide and 3 m tall at Y = 0: a bar stood up from the floor and
		// widened along the face. Just in front of the face, so the block does not hide it.
		const FVector Floor = ACataclysmEnemyController::FloorUnder(this, Place);
		const float FaceX = Bier.X + ACataclysmDungeonFloor::GraveyardInnerHalfLengthCm
			- ACataclysmDungeonFloor::GraveyardMausoleumDepthCm - ACataclysmDeviceWire::ThicknessCm;
		Doorway = ACataclysmDeviceWire::Stretch(World, this, FVector(FaceX, Bier.Y, Floor.Z),
												FVector(FaceX, Bier.Y, Floor.Z + Attacks::DoorwayHeightCm),
												CataclysmReaping::DoorwayColourHex);
		if (Doorway.IsValid() && Doorway->GetLine())
		{
			FVector Scale = Doorway->GetLine()->GetRelativeScale3D();
			Scale.Y *= Attacks::DoorwayWidthCm / ACataclysmDeviceWire::ThicknessCm;
			Doorway->GetLine()->SetRelativeScale3D(Scale);
		}
		ReapingMarker = ACataclysmTelegraphMarker::ShowCircle(
			this, Floor, Attacks::ReapingReachCm, FMath::Max(UE_KINDA_SMALL_NUMBER, FirstBlowAt - Elapsed));
		// THE DOORWAY'S GLOW, the owner's pick of 2026-12-11, from now to the last blow, beside the lit rectangle; the
		// floor draws nothing when its pack is absent, and the rectangle stays either way.
		if (ACataclysmDungeonFloor* Graveyard = CataclysmReaping::GraveyardFloorIn(World))
		{
			Graveyard->LightTheMausoleumDoorway(LastBlowAt - Elapsed);
		}
		PlayOneShotAtRate(ReapingLoopAnimation.Get(), 1.0f);
		NextReapingLoopAt = ReapingBeganAt + LightAt + Attacks::ReapingLoopClipSeconds;
	}

	if (ReapingBlowsDone < ReapingBlows)
	{
		// THE PULL TOWARDS THE STEPS FROM THE LIGHT TO THE LAST BLOW (R4), through its capsule's sweep, so a headstone or a
		// wall it is walked into holds the player there, as the Harvest's pull.
		for (TActorIterator<ACataclysmPlayerCharacter> It(World); It; ++It)
		{
			ACataclysmPlayerCharacter* Player = *It;
			if (!IsValid(Player) || UCataclysmSkillEffects::IsDead(Player))
			{
				continue;
			}
			UCataclysmSkillEffects::DrawSteadily(this, Player, Place, Attacks::ReapingPullCmPerSecond * DeltaSeconds);
		}

		// ULTIMATE_TARGETING_LOOP HELD THROUGH THE LIGHT: again each time it ends, until the first blow's swing starts.
		if (ReapingSwingsStarted == 0 && NowSeconds + UE_KINDA_SMALL_NUMBER >= NextReapingLoopAt
			&& NextReapingLoopAt < ReapingBeganAt + Attacks::ReapingSwingStartsAtSeconds(0))
		{
			PlayOneShotAtRate(ReapingLoopAnimation.Get(), 1.0f);
			NextReapingLoopAt += Attacks::ReapingLoopClipSeconds;
		}

		// EACH BLOW'S SWING, `Ultimate_Swing_120fps`, started 0.801 s before the blow, so its hammer comes down on it.
		while (ReapingSwingsStarted < ReapingBlows
			   && Elapsed + UE_KINDA_SMALL_NUMBER >= Attacks::ReapingSwingStartsAtSeconds(ReapingSwingsStarted))
		{
			++ReapingSwingsStarted;
			PlayOneShotAtRate(UltimateAnimation.Get(), 1.0f);
		}

		// EACH BLOW ON ITS SECOND: 3.1 s after the light, then every 2.7 s.
		while (ReapingBlowsDone < ReapingBlows
			   && Elapsed + UE_KINDA_SMALL_NUMBER >= FirstBlowAt + Attacks::ReapingBlowSeconds * ReapingBlowsDone)
		{
			StrikeWithTheReaping();
		}
		if (ReapingBlowsDone < ReapingBlows)
		{
			return;
		}
	}

	// BACK TO THE BIER IN 1.2 s FROM THE LAST BLOW (a judgement, the hover out's), then the stand. The last blow's clip
	// plays on over the hover back: no clip of its own (a judgement).
	if (Elapsed + UE_KINDA_SMALL_NUMBER < BackAt)
	{
		SetActorLocation(FMath::Lerp(Place, OnTheBier,
									 FMath::Clamp((Elapsed - LastBlowAt) / Attacks::ReapingTravelSeconds, 0.0f, 1.0f)));
		return;
	}
	if (!GetActorLocation().Equals(OnTheBier, 0.1))
	{
		SetActorLocation(OnTheBier);
	}
	// AND IT STANDS 2.5 s ON THE BIER, attacking nothing (R5: its brain stands it through `IsChannellingItsOwnAttack`).
	if (Elapsed + UE_KINDA_SMALL_NUMBER >= EndsAt)
	{
		bReaping = false;
		WalkAgain();
		UE_LOG(LogCataclysm, Log, TEXT("%s's Reaping is over: %d of %d blows struck the player; %d Souls"),
			   *GetNameSafe(this), ReapingHits, ReapingBlows, Souls);
	}
}

void ACataclysmGraveGatekeeperCharacter::StrikeWithTheReaping()
{
	using Attacks = FCataclysmDeathBossAttacks;
	UWorld* World = GetWorld();
	if (!World || !bReaping || ReapingBlowsDone >= ReapingBlows)
	{
		return;
	}
	const FVector Place = ReapingPlace();
	// ITS SWING STARTED 0.801 s AGO (`StepTheReaping`). Only a blow struck before that starts its own here.
	if (ReapingSwingsStarted <= ReapingBlowsDone)
	{
		ReapingSwingsStarted = ReapingBlowsDone + 1;
		PlayOneShotAtRate(UltimateAnimation.Get(), 1.0f);
	}

	// EVERYTHING OF THE PLAYER'S SIDE WITHIN 23 m OF THE STEPS ACROSS THE GROUND, its centre: the search is wider than
	// the reach because it measures in three dimensions; the flat test decides, as Soulfall's.
	TArray<AActor*> Caught;
	bool bStruckThePlayer = false;
	for (AActor* Found : UCataclysmTargeting::FindEnemiesInSphere(World, this, Place, Attacks::ReapingReachCm + 300.0f))
	{
		if (Found && FVector::Dist2D(Found->GetActorLocation(), Place) <= Attacks::ReapingReachCm)
		{
			Caught.Add(Found);
			bStruckThePlayer = bStruckThePlayer || Found->IsA<ACataclysmPlayerCharacter>();
		}
	}
	bReapingBlowLanding = true;
	StrikeThese(Caught, Attacks::ReapingDamagePercent, ReapingTags);
	bReapingBlowLanding = false;

	// AND THE RISEN IT REACHES, which are on its side and so not among its enemies: killed, and no Soul gained from them.
	const FGameplayTagContainer BlowTags = UCataclysmSkillShapes::TagsFromCell(ReapingTags);
	int32 Killed = 0;
	for (TActorIterator<ACataclysmGraveRisenCharacter> It(World); It; ++It)
	{
		ACataclysmGraveRisenCharacter* Risen = *It;
		if (!IsValid(Risen) || UCataclysmSkillEffects::IsDead(Risen)
			|| FVector::Dist2D(Risen->GetActorLocation(), Place) > Attacks::ReapingReachCm)
		{
			continue;
		}
		const bool bReaped = CataclysmGraveReapsTheRisen::StrikeToKill(this, Risen, Attacks::ReapingDamagePercent, BlowTags);
		Killed += bReaped ? 1 : 0;
	}

	// A BLOW THAT STRIKES NO PLAYER COSTS IT A SOUL, held at 0.
	const int32 Before = Souls;
	if (bStruckThePlayer)
	{
		++ReapingHits;
	}
	else
	{
		SetSouls(Souls - 1);
	}
	++ReapingBlowsDone;

	// THE NEXT BLOW'S REACH MARKED FOR THE 2.7 s BEFORE IT; after the last, the doorway and the marker go.
	if (ReapingMarker.IsValid())
	{
		ReapingMarker->Destroy();
	}
	ReapingMarker.Reset();
	if (ReapingBlowsDone < ReapingBlows)
	{
		ReapingMarker = ACataclysmTelegraphMarker::ShowCircle(
			this, ACataclysmEnemyController::FloorUnder(this, Place), Attacks::ReapingReachCm, Attacks::ReapingBlowSeconds);
	}
	else
	{
		ClearTheReaping();
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s's Reaping blow %d of %d: %s, %d Risen killed; Souls %d to %d"),
		   *GetNameSafe(this), ReapingBlowsDone, ReapingBlows,
		   bStruckThePlayer ? TEXT("the player struck") : TEXT("no player struck"), Killed, Before, Souls);
}

void ACataclysmGraveGatekeeperCharacter::ClearTheReaping()
{
	if (Doorway.IsValid())
	{
		Doorway->Destroy();
	}
	Doorway.Reset();
	if (ACataclysmDungeonFloor* Graveyard = CataclysmReaping::GraveyardFloorIn(GetWorld()))
	{
		Graveyard->PutOutTheMausoleumDoorway();
	}
	if (ReapingMarker.IsValid())
	{
		ReapingMarker->Destroy();
	}
	ReapingMarker.Reset();
	bReapingBlowLanding = false;
}

void ACataclysmGraveGatekeeperCharacter::LetTheRisenGo()
{
	for (const TWeakObjectPtr<ACataclysmGraveRisenCharacter>& One : DrawnRisen)
	{
		ACataclysmGraveRisenCharacter* Risen = One.Get();
		if (!Risen)
		{
			continue;
		}
		Risen->bDrawnToTheBier = false;
		if (UCharacterMovementComponent* Movement = Risen->GetCharacterMovement();
			Movement && !UCataclysmSkillEffects::IsDead(Risen))
		{
			Movement->SetMovementMode(MOVE_Walking);
		}
	}
	DrawnRisen.Reset();
}

void ACataclysmGraveGatekeeperCharacter::WalkAgain()
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->SetMovementMode(MOVE_Walking);
	}
}

void ACataclysmGraveGatekeeperCharacter::BeginPlay()
{
	Super::BeginPlay();
	// ITS BEAM IS ON ITS WAY BEFORE THE FIGHT, so the first Siphon does not stop the game to load it. 2026-12-23.
	FCataclysmReadyAssets::LoadAhead({FString(ACataclysmSplineEffect::SiphonSystemPath)}, /*bWait=*/false);
	if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(GetWorld()))
	{
		Events->OnHit.Remove(BlowHandle);
		BlowHandle = Events->OnHit.AddUObject(this, &ACataclysmGraveGatekeeperCharacter::NoteABlowOnThePlayer);
	}
}

void ACataclysmGraveGatekeeperCharacter::NoteABlowOnThePlayer(const FCataclysmHitNotice& Notice)
{
	if (Notice.Attacker != this || Notice.bEvaded || Notice.bDamageOverTime || bSiphonBlowLanding
		|| !Cast<ACataclysmPlayerCharacter>(Notice.Target) || UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	// ONE SHARD A REAPING (R3, row 5's "One shard an attack"): the first of its blows that lands on a player, and none after.
	if (bReapingBlowLanding)
	{
		if (bReapingShardGiven)
		{
			return;
		}
		bReapingShardGiven = true;
	}
	ShardsOwed.Add(Notice.Target->GetActorLocation());
}

void ACataclysmGraveGatekeeperCharacter::KnockOutPendingShards()
{
	if (ShardsOwed.IsEmpty())
	{
		return;
	}
	const TArray<FVector> Owed = MoveTemp(ShardsOwed);
	ShardsOwed.Reset();
	const FVector Towards = bHasBier ? Bier : GetActorLocation();
	for (const FVector& Struck : Owed)
	{
		const FVector Landing = FCataclysmSoulShard::LandingPointFor(
			Struck, Towards, [this](const FVector& Place) { return IsShardLandingBlocked(Place); });
		ACataclysmGraveSoulShard::KnockOut(this, Struck, Landing);
	}
}

bool ACataclysmGraveGatekeeperCharacter::IsShardLandingBlocked(const FVector& Place) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	// AN OPEN GRAVE: any ground zone covering the place, Soulfall's included.
	for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
	{
		if (IsValid(*It) && It->Covers(Place))
		{
			return true;
		}
	}
	// A HEADSTONE: within its capsule and the orb's half width.
	for (TActorIterator<ACataclysmHeadstoneCharacter> It(World); It; ++It)
	{
		const ACataclysmHeadstoneCharacter* Stone = *It;
		if (IsValid(Stone)
			&& FVector::Dist2D(Stone->GetActorLocation(), Place)
				<= Stone->GetCapsuleComponent()->GetScaledCapsuleRadius() + FCataclysmSoulShard::HeadstoneClearanceCm)
		{
			return true;
		}
	}
	return false;
}

void ACataclysmGraveGatekeeperCharacter::DestroyItsShards()
{
	ShardsOwed.Reset();
	TArray<ACataclysmGraveSoulShard*> Shards;
	ACataclysmGraveSoulShard::ShardsIn(GetWorld(), this, Shards);
	for (ACataclysmGraveSoulShard* Shard : Shards)
	{
		Shard->Destroy();
	}
}

void ACataclysmGraveGatekeeperCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UWorld* World = GetWorld();
	if (!World || UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	// NOTHING OF ITS OWN WHILE IT WAITS FOR THE PLAYER'S FIRST ACTION (`bWaitsForThePlayersFirstAction`), so its first
	// Harvest's clock starts when the player acts and not when the floor loads. The project owner, 2026-12-11.
	if (bWaitsForThePlayersFirstAction)
	{
		return;
	}
	KnockOutPendingShards();
	const float Now = static_cast<float>(World->GetTimeSeconds());

	// THE FIRST HARVEST 22 SECONDS INTO THE FIGHT: the clock starts the first time it has a maximum health, which a
	// spawner sets after `BeginPlay`, as the Psyker's Psychic Nova's does. A loaded fight starts it again.
	if (NextHarvestAt < 0.0f)
	{
		const UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this);
		if (Mine && Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) > 0.0f)
		{
			// FROM ABILITY LEVEL 4, 18 SECONDS IN (the coordinating session's ruling, 2026-12-11).
			NextHarvestAt = Now + FCataclysmGraveHarvest::IntervalSecondsAt(ContributedAbilityLevel);
		}
	}

	StepTheGrasp(DeltaSeconds);
	StepTheSiphon(DeltaSeconds);
	if (bReaping)
	{
		StepTheReaping(Now, DeltaSeconds);
	}
	if (bHarvesting)
	{
		StepTheHarvest(Now, DeltaSeconds);
	}
	else if (StandUntil >= 0.0f && Now >= StandUntil)
	{
		StandUntil = -1.0f;
		WalkAgain();
	}
}

void ACataclysmGraveGatekeeperCharacter::HandleDeath()
{
	LetTheRisenGo();
	if (ReachMarker.IsValid())
	{
		ReachMarker->Destroy();
	}
	ReachMarker.Reset();
	bHarvesting = false;
	DestroyItsShards();
	ClearTheSoulfallMarkers();
	ClearTheGrasp();
	ClearTheSiphon();
	ClearTheReaping();
	bReaping = false;
	Row.Reset();
	Super::HandleDeath();
}

void ACataclysmGraveGatekeeperCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	LetTheRisenGo();
	if (ReachMarker.IsValid())
	{
		ReachMarker->Destroy();
	}
	ReachMarker.Reset();
	if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(GetWorld()))
	{
		Events->OnHit.Remove(BlowHandle);
	}
	BlowHandle.Reset();
	ShardsOwed.Reset();
	ClearTheSoulfallMarkers();
	ClearTheGrasp();
	ClearTheSiphon();
	ClearTheReaping();
	bReaping = false;
	Super::EndPlay(EndPlayReason);
}
