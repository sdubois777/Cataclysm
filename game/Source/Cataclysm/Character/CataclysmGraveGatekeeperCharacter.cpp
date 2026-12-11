// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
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

// THE WALK-OUT RULE IS THE PSYKER'S, held here to its own constants so the two bosses cannot follow different ones.
static_assert(FCataclysmDeathBossAttacks::WarningSeconds == ACataclysmPsykerCharacter::WalkOutWarningSeconds,
	"The Death boss's warnings must be the walk-out rule's 1.1 s.");
static_assert(FCataclysmDeathBossAttacks::CleaveRadiusCm <= ACataclysmPsykerCharacter::WalkOutRadiusCm
	&& FCataclysmDeathBossAttacks::CleaveRadiusCm > ACataclysmPsykerCharacter::WalkOutRadiusCm - 10.0f,
	"Dread Cleave's half circle must be the walk-out rule's radius, rounded down to the 10 cm.");
static_assert(FCataclysmDeathBossAttacks::SoulfallRadiusCm <= ACataclysmPsykerCharacter::WalkOutRadiusCm,
	"A Soulfall circle must be no wider than the walk-out rule allows.");

ACataclysmGraveGatekeeperCharacter::ACataclysmGraveGatekeeperCharacter()
{
	// AT 70% AND 35%, NOT THE GATEKEEPER'S 60% AND 30%: where the arena makes two and then three headstones active, so
	// its 90%-less channel comes with them (the coordinating session, 2026-12-10). Highest first, as the parent's.
	PhaseHealthFractions = {GraveSecondPhaseHealthFraction, GraveThirdPhaseHealthFraction};
	Souls = FCataclysmGraveHarvest::StartingSouls;
}

void ACataclysmGraveGatekeeperCharacter::SetSouls(int32 InSouls)
{
	Souls = FMath::Clamp(InSouls, 0, FCataclysmGraveHarvest::MostSouls);
}

void ACataclysmGraveGatekeeperCharacter::SetTheBier(const FVector& InBier)
{
	Bier = InBier;
	bHasBier = true;
}

float ACataclysmGraveGatekeeperCharacter::DamageTakenShareFromItsOwnMechanics() const
{
	return Super::DamageTakenShareFromItsOwnMechanics() * FCataclysmGraveHarvest::DamageTakenShare(Souls);
}

bool ACataclysmGraveGatekeeperCharacter::IsStandingAfterAMiss() const
{
	const UWorld* World = GetWorld();
	return World && StandUntil >= 0.0f && static_cast<float>(World->GetTimeSeconds()) < StandUntil;
}

bool ACataclysmGraveGatekeeperCharacter::TakesNoHostileAction() const
{
	return bHarvesting || IsStandingAfterAMiss() || Super::TakesNoHostileAction();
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
	Harvest.Shape = ECataclysmSkillShape::Strike;
	Harvest.bArcsOntoItsTarget = false;
	Harvest.bDrawsNoMarker = true;
	Harvest.MarkerRadiusCm = 0.0f;
	Abilities[SoulHarvestAbility] = Harvest;

	// DREAD CLEAVE, ROW 1: a half circle 4.7 m out, drawn as a half circle (`ConeAngleDegrees`), its basic attack still.
	using Attacks = FCataclysmDeathBossAttacks;
	FCataclysmEnemyAbility& Cleave = Abilities[DreadCleaveAbility];
	Cleave.MaxRangeCm = Attacks::CleaveRadiusCm;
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
	Soulfall.Shape = ECataclysmSkillShape::Strike;
	Soulfall.bArcsOntoItsTarget = false;
	Soulfall.bDrawsNoMarker = true;
	Soulfall.MarkerRadiusCm = 0.0f;

	// WHILE IT IS DUE NOTHING ELSE IS CHOSEN, which the order alone would not give, the basic attack being always ready.
	const UWorld* World = GetWorld();
	const bool bDue = World && IsHarvestDue(static_cast<float>(World->GetTimeSeconds()));
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		if ((Index == SoulHarvestAbility) != bDue)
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
	if (Index != DreadCleaveAbility && Index != SoulfallAbility)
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
		// ON THE PLACE THE BRAIN AIMED AT, which is on the floor under the player as the wind-up began (D5).
		const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
		const FVector Aim = Brain && Brain->WindingUpAbility == SoulfallAbility
			? Brain->WindUpAimedAt
			: ACataclysmEnemyController::FloorUnder(this, Target ? Target->GetActorLocation() : GetActorLocation());
		MarkTheSoulfall(Aim);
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

void ACataclysmGraveGatekeeperCharacter::StartPendingWindUpClip()
{
	if (PendingWindUpAbility != DreadCleaveAbility && PendingWindUpAbility != SoulfallAbility)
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
	const bool bCleave = PendingWindUpAbility == DreadCleaveAbility;
	const float Elapsed = static_cast<float>(World->GetTimeSeconds()) - WindUpBeganAtSeconds;
	if (Elapsed + UE_KINDA_SMALL_NUMBER < (bCleave ? DeathCleaveDelaySeconds() : DeathSoulfallDelaySeconds()))
	{
		return;
	}
	PendingWindUpAbility = INDEX_NONE;
	PlayOneShotAtRate(bCleave ? DeathCleaveAnimation.Get() : DeathSoulfallAnimation.Get(),
					  bCleave ? DeathCleavePlayRate() : DeathSoulfallPlayRate());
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

	// THE NEXT IN 22 SECONDS, counted from this one's start.
	NextHarvestAt = Now + FCataclysmGraveHarvest::IntervalSeconds;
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

	// THE WIND-UP ENDED: the blow, whether or not its brain lands the ability first.
	if (Elapsed + UE_KINDA_SMALL_NUMBER >= Rule::TravelSeconds + Rule::WindUpSeconds)
	{
		StrikeWithTheHarvest();
		return;
	}

	// THE PULL ON THE PLAYER, through its capsule's sweep, so a headstone or a wall it is walked into holds it there. A
	// plain swept move is refused for a character standing on the floor, so it is made through the movement helper.
	UWorld* World = GetWorld();
	for (TActorIterator<ACataclysmPlayerCharacter> It(World); It; ++It)
	{
		ACataclysmPlayerCharacter* Player = *It;
		if (!IsValid(Player) || UCataclysmSkillEffects::IsDead(Player))
		{
			continue;
		}
		const FVector From = Player->GetActorLocation();
		const FVector To = Rule::MovedTowards(From, Bier, Rule::PullCmPerSecond, DeltaSeconds);
		UCataclysmMovement::MoveWithoutSticking(Player, To - From);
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
	PlayOneShot(UltimateAnimation.Get());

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
		UCataclysmSkillEffects::ApplyHit(this, Risen, Rule::DamagePercent, BlowTags);
		Killed += UCataclysmSkillEffects::IsDead(Risen) ? 1 : 0;
	}

	const int32 Before = Souls;
	Souls = Rule::SoulsAfterTheBlow(Souls, Killed, bStruckThePlayer);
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
	if (UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(GetWorld()))
	{
		Events->OnHit.Remove(BlowHandle);
		BlowHandle = Events->OnHit.AddUObject(this, &ACataclysmGraveGatekeeperCharacter::NoteABlowOnThePlayer);
	}
}

void ACataclysmGraveGatekeeperCharacter::NoteABlowOnThePlayer(const FCataclysmHitNotice& Notice)
{
	if (Notice.Attacker != this || Notice.bEvaded || Notice.bDamageOverTime
		|| !Cast<ACataclysmPlayerCharacter>(Notice.Target) || UCataclysmSkillEffects::IsDead(this))
	{
		return;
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
	KnockOutPendingShards();
	const float Now = static_cast<float>(World->GetTimeSeconds());

	// THE FIRST HARVEST 22 SECONDS INTO THE FIGHT: the clock starts the first time it has a maximum health, which a
	// spawner sets after `BeginPlay`, as the Psyker's Psychic Nova's does. A loaded fight starts it again.
	if (NextHarvestAt < 0.0f)
	{
		const UAbilitySystemComponent* Mine = UCataclysmTargeting::AbilitySystemOf(this);
		if (Mine && Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) > 0.0f)
		{
			NextHarvestAt = Now + FCataclysmGraveHarvest::IntervalSeconds;
		}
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
	Super::EndPlay(EndPlayReason);
}
