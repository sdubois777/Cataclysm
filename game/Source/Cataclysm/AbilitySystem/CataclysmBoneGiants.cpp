// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBoneGiants.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNamedTag.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmRemains.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStruckOnce.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Cataclysm.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

const TCHAR* UCataclysmBoneGiants::AbominationRisesStat = TEXT("abomination_rises");
const TCHAR* UCataclysmBoneGiants::AbominationKillPercentLessStat = TEXT("abomination_kill_percent_less");
const TCHAR* UCataclysmBoneGiants::BoneColossusStat = TEXT("bone_colossus");
const TCHAR* UCataclysmBoneGiants::AbominationTagName = TEXT("Minion.Abomination");
const TCHAR* UCataclysmBoneGiants::GiantTypeName = TEXT("BarrowGuard");

namespace
{
	/** Named for this file, for the unity build's reason `CataclysmRemains.cpp` gives. */
	UAbilitySystemComponent* BoneGiantsAbilitySystemOf(const AActor* Actor)
	{
		return UCataclysmTargeting::AbilitySystemOf(Actor);
	}

	float BoneGiantsMaximumHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* Its = BoneGiantsAbilitySystemOf(Actor);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
	}

	float BoneGiantsHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* Its = BoneGiantsAbilitySystemOf(Actor);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
	}

	/** Write a giant's maximum and current health, the maximum first for the reason `ACataclysmMinion::Spawn` gives. */
	void BoneGiantsWriteHealth(ACataclysmMinion* Giant, float Maximum, float Current)
	{
		UAbilitySystemComponent* Its = BoneGiantsAbilitySystemOf(Giant);
		if (!Its || Maximum <= 0.0f)
		{
			return;
		}
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Maximum);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
									 FMath::Clamp(Current, 0.0f, Maximum));
	}

	/** A dead creature's blow: a creature's attack damage, a minion's damage a hit. */
	float BoneGiantsBlowOf(const AActor* Dead)
	{
		if (const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Dead))
		{
			return Creature->OwnAttackDamage();
		}
		if (const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Dead))
		{
			return Minion->OwnDamagePerHit;
		}
		return 0.0f;
	}

	bool BoneGiantsIsAlive(const ACataclysmMinion* Giant)
	{
		return IsValid(Giant) && !UCataclysmSkillEffects::IsDead(Giant);
	}

	/**
	 * Lone Revenant's "400% more", as a multiplier: five with the flag, one without. Read through slice B's
	 * `UCataclysmNecromancerArmy::LoneRevenantHeld`, the flag's one reader, by the coordinating session's ruling at the
	 * bundle's assembly (2026-11-26). THE ONLY PATH BY WHICH THE 400% REACHES A GIANT: Lone Revenant's `minion_health`
	 * and `minion_damage` rows require `Minion.Permanent`, which a giant does not carry, so they do not apply a second
	 * time. `Cataclysm.NecromancerArmy.LoneRevenantGivesTheAbominationFiveTimesNotTwentyFive` holds the two apart.
	 */
	float BoneGiantsLoneRevenantMultiplier(const AActor* Player)
	{
		return UCataclysmNecromancerArmy::LoneRevenantHeld(Player)
			? 1.0f + UCataclysmBoneGiants::LoneRevenantMorePercent / 100.0f
			: 1.0f;
	}
}

UCataclysmBoneGiants* UCataclysmBoneGiants::In(const UWorld* World)
{
	return World ? World->GetSubsystem<UCataclysmBoneGiants>() : nullptr;
}

FCataclysmGiantsOfAPlayer& UCataclysmBoneGiants::TallyOf(const AActor* Player)
{
	return Players.FindOrAdd(TWeakObjectPtr<const AActor>(Player));
}

const FCataclysmGiantsOfAPlayer* UCataclysmBoneGiants::FindTallyOf(const AActor* Player) const
{
	return Players.Find(TWeakObjectPtr<const AActor>(Player));
}

// ==========================================================================
// The floor's tally
// ==========================================================================

void UCataclysmBoneGiants::BeginFloor(UWorld* World)
{
	if (World)
	{
		EndTheFloor(*World);
	}
}

void UCataclysmBoneGiants::NoteStartedWith(AActor* Creature)
{
	UCataclysmBoneGiants* Giants = Creature ? In(Creature->GetWorld()) : nullptr;
	if (!Giants || Giants->StartedWith.Contains(Creature))
	{
		return;
	}
	Giants->StartedWith.Add(Creature);
	++Giants->StartedCount;
}

int32 UCataclysmBoneGiants::StartedWithCount(const UWorld* World)
{
	const UCataclysmBoneGiants* Giants = In(World);
	return Giants ? Giants->StartedCount : 0;
}

FGameplayTag UCataclysmBoneGiants::AbominationTag()
{
	static const FCataclysmNamedTag Named(AbominationTagName);
	return Named.Get();
}

bool UCataclysmBoneGiants::IsAGiant(const ACataclysmMinion* Minion)
{
	if (!IsValid(Minion))
	{
		return false;
	}
	const UCataclysmBoneGiants* Giants = In(Minion->GetWorld());
	const FCataclysmGiantsOfAPlayer* Tally = Giants ? Giants->FindTallyOf(Minion->Summoner.Get()) : nullptr;
	return Tally && (Tally->Abomination.Get() == Minion || Tally->Colossus.Get() == Minion);
}

int32 UCataclysmBoneGiants::KilledOfStartBy(const AActor* Player)
{
	const UCataclysmBoneGiants* Giants = Player ? In(Player->GetWorld()) : nullptr;
	const FCataclysmGiantsOfAPlayer* Tally = Giants ? Giants->FindTallyOf(Player) : nullptr;
	return Tally ? Tally->KilledOfStart : 0;
}

int32 UCataclysmBoneGiants::KillsNeededFor(const AActor* Player)
{
	const int32 Started = Player ? StartedWithCount(Player->GetWorld()) : 0;
	if (Started <= 0)
	{
		return MAX_int32;
	}
	// MANY MADE ONE: "each point takes 2 off the percentage ... from 50% down to 34% at 8 points". Rounded up, so "at
	// least 50%" of 7 is 4.
	const float Percent = FMath::Clamp(
		AbominationKillPercent - UCataclysmRemains::StatOf(Player, AbominationKillPercentLessStat), 0.0f, 100.0f);
	return FMath::Max(1, FMath::CeilToInt(static_cast<float>(Started) * Percent / 100.0f - KINDA_SMALL_NUMBER));
}

void UCataclysmBoneGiants::NoteDeath(AActor* Player, const FCataclysmDeathNotice& Notice)
{
	UCataclysmBoneGiants* Giants = Player ? In(Player->GetWorld()) : nullptr;
	if (!Giants || !Notice.Victim)
	{
		return;
	}
	// A KILL OF THE PLAYER'S OR OF ANYTHING IT COMMANDS, the Abomination's own included.
	const bool bTheirs = Notice.Killer
		&& (Notice.Killer == Player || UCataclysmCommand::CommanderOf(Notice.Killer) == Player);
	if (!bTheirs)
	{
		return;
	}

	FCataclysmGiantsOfAPlayer& Tally = Giants->TallyOf(Player);
	const float Health = BoneGiantsMaximumHealthOf(Notice.Victim);
	const float Blow = BoneGiantsBlowOf(Notice.Victim);
	Tally.SummedHealth += Health;
	Tally.SummedDamage += Blow;
	if (Giants->StartedWith.Contains(Notice.Victim))
	{
		++Tally.KilledOfStart;
	}

	// GROWN BY EACH KILL AFTER IT ROSE, by the same shares, Lone Revenant's included.
	if (ACataclysmMinion* Standing = Tally.Abomination.Get(); BoneGiantsIsAlive(Standing))
	{
		const float Revenant = BoneGiantsLoneRevenantMultiplier(Player);
		const float HealthRows = UCataclysmCommand::SummonerMultiplierFor(Player, TEXT("minion_health"),
																		  Standing->TypeTags);
		const float Added = Health * AbominationHealthSharePercent / 100.0f * FMath::Max(0.0f, HealthRows) * Revenant;
		BoneGiantsWriteHealth(Standing, BoneGiantsMaximumHealthOf(Standing) + Added, BoneGiantsHealthOf(Standing) + Added);
		Standing->OwnDamagePerHit += Blow * AbominationDamageSharePercent / 100.0f * Revenant;
		return;
	}

	if (!Tally.bAbominationRose && UCataclysmRemains::StatOf(Player, AbominationRisesStat) > 0.0f
		&& Tally.KilledOfStart >= KillsNeededFor(Player))
	{
		RaiseAbomination(Player, Notice.Location);
	}
}

// ==========================================================================
// The Abomination
// ==========================================================================

ACataclysmMinion* UCataclysmBoneGiants::RaiseAbomination(AActor* Player, const FVector& Where)
{
	UCataclysmBoneGiants* Giants = Player ? In(Player->GetWorld()) : nullptr;
	const UCataclysmAbilitySystemComponent* Pool =
		Cast<UCataclysmAbilitySystemComponent>(BoneGiantsAbilitySystemOf(Player));
	if (!Giants || !Pool)
	{
		return nullptr;
	}

	// ITS 100 AFTER THE PLAYER'S RESERVE ROWS, since 2026-11-27: ruled by the coordinating session, "Route the Bone
	// Colossus and the Abomination through ReserveFor, so reductions reach them." Asked with the giant's type tags,
	// which carry no `Minion.Permanent`, so Lone Revenant's "more" still does not reach it, as its sentence says.
	const float Reserve = UCataclysmCommand::ReserveFor(Player, AbominationReserve,
													   ACataclysmMinion::TagsOfType(GiantTypeName));

	// ROOM, MADE BY RELEASING THE OLDEST, but only when it can be made: what stays (the machines) and the reserve must fit.
	if (!UCataclysmCommand::HasRoomToReserve(Player, Reserve))
	{
		if (UCataclysmCommand::ReserveThatCannotBeReleased(Player) + Reserve > Pool->MaximumClassResource())
		{
			UE_LOG(LogCataclysm, Log, TEXT("ABOMINATION REFUSED: %s's pool of %.0f cannot hold its %.0f Fervour."),
				   *Player->GetName(), Pool->MaximumClassResource(), Reserve);
			return nullptr;
		}
		// MADE ROOM, WHICH UNTIL 2026-12-21 DID NOTHING HERE though its sentence said "released to make room for another":
		// the loop a take uses, so each release detonates as it goes, all of them one group.
		// IT COUNTS AS RISEN WHILE THEY GO, because their blasts kill, every kill comes back through `NoteDeath`, and the
		// count that raised this one is still reached there: without this a second would rise inside the first's releases.
		Giants->TallyOf(Player).bAbominationRose = true;
		FCataclysmStruckOnce Together;
		UCataclysmCommand::ReleaseOldestUntil(
			Player, Reserve, [Player, Reserve] { return UCataclysmCommand::HasRoomToReserve(Player, Reserve); }, &Together,
			TEXT("to raise its Abomination"));
	}

	// ASKED FOR AFTER THE RELEASES, whose kills it already counts, and which may have grown the map it stands in.
	FCataclysmGiantsOfAPlayer& Tally = Giants->TallyOf(Player);
	ACataclysmMinion* Abomination = ACataclysmMinion::Spawn(Player, Where, /*Lifetime=*/60.0f, /*bBurns=*/false,
															 GiantTypeName);
	if (!Abomination)
	{
		Tally.bAbominationRose = false;
		return nullptr;
	}
	// ITS OWN TAG, which its health is asked with below and again at each kill it grows by (`NoteDeath`).
	Abomination->TypeTags.AddTag(AbominationTag());
	// IT STANDS UNTIL THE FLOOR IS LEFT: the engine's lifespan of nought never expires, as a permanent raise's.
	Abomination->SetLifeSpan(0.0f);
	// AND ITS FIGURES ARE THE DEAD'S, NOT ITS TYPE ROW'S, so they do not follow the row live (step 3, 2026-12-20): its
	// health and blow are shares of what it was raised from and grow by each kill, below and in `NoteDeath`.
	UCataclysmNecromancerArmy::StopFollowingTheRow(Abomination);
	Abomination->SetActorScale3D(FVector(AbominationDrawnScale));

	const float Revenant = BoneGiantsLoneRevenantMultiplier(Player);
	const float HealthRows = UCataclysmCommand::SummonerMultiplierFor(Player, TEXT("minion_health"),
																	  Abomination->TypeTags);
	const float Health = Tally.SummedHealth * AbominationHealthSharePercent / 100.0f * FMath::Max(0.0f, HealthRows)
		* Revenant;
	BoneGiantsWriteHealth(Abomination, Health, Health);
	Abomination->OwnDamagePerHit = Tally.SummedDamage * AbominationDamageSharePercent / 100.0f * Revenant;

	UCataclysmCommand::HoldReserve(Player, Abomination, Reserve);
	Tally.Abomination = Abomination;
	Tally.bAbominationRose = true;
	UE_LOG(LogCataclysm, Log,
		   TEXT("ABOMINATION: %s's Abomination rose after %d of %d starting creatures, %.0f health, %.1f a blow%s."),
		   *Player->GetName(), Tally.KilledOfStart, Giants->StartedCount, Health, Abomination->OwnDamagePerHit,
		   Revenant > 1.0f ? TEXT(", with Lone Revenant") : TEXT(""));
	return Abomination;
}

ACataclysmMinion* UCataclysmBoneGiants::AbominationOf(const AActor* Player)
{
	const UCataclysmBoneGiants* Giants = Player ? In(Player->GetWorld()) : nullptr;
	const FCataclysmGiantsOfAPlayer* Tally = Giants ? Giants->FindTallyOf(Player) : nullptr;
	ACataclysmMinion* Standing = Tally ? Tally->Abomination.Get() : nullptr;
	return BoneGiantsIsAlive(Standing) ? Standing : nullptr;
}

// ==========================================================================
// The Bone Colossus
// ==========================================================================

ACataclysmMinion* UCataclysmBoneGiants::ColossusOf(const AActor* Player)
{
	const UCataclysmBoneGiants* Giants = Player ? In(Player->GetWorld()) : nullptr;
	const FCataclysmGiantsOfAPlayer* Tally = Giants ? Giants->FindTallyOf(Player) : nullptr;
	ACataclysmMinion* Standing = Tally ? Tally->Colossus.Get() : nullptr;
	return BoneGiantsIsAlive(Standing) ? Standing : nullptr;
}

void UCataclysmBoneGiants::RemainsLanded(AActor* Player, ACataclysmRemainsMarker* Remains)
{
	UCataclysmBoneGiants* Giants = Player ? In(Player->GetWorld()) : nullptr;
	if (!Giants || !IsValid(Remains) || Remains->LeftFor.Get() != Player
		|| UCataclysmRemains::StatOf(Player, BoneColossusStat) <= 0.0f)
	{
		return;
	}
	FCataclysmGiantsOfAPlayer& Tally = Giants->TallyOf(Player);
	ACataclysmMinion* Colossus = ColossusOf(Player);

	// FED: remains landing within reach of it.
	if (Colossus)
	{
		if (FVector::Dist2D(Colossus->GetActorLocation(), Remains->GetActorLocation()) > ColossusFeedReachCm)
		{
			return;
		}
		// 2% OF THE HEALTH IT ROSE WITH, TIMES THE DEAD CREATURE'S RARITY HEALTH MULTIPLE. The owner, 2026-11-27.
		const float Added = FedHealthFor(Tally.ColossusStartHealth, Remains->RarityStep);
		BoneGiantsWriteHealth(Colossus, BoneGiantsMaximumHealthOf(Colossus) + Added, BoneGiantsHealthOf(Colossus) + Added);
		UE_LOG(LogCataclysm, Log,
			   TEXT("BONE COLOSSUS FED: %s's Colossus took the remains of %s (rung %d), +%.0f health: %.0f%% of the %.0f "
					"it rose with, times the rung's multiple."),
			   *Player->GetName(), *Remains->Kind.ToString(), Remains->RarityStep, Added, ColossusFedStartHealthPercent,
			   Tally.ColossusStartHealth);
		Remains->Destroy();
		StepColossusOf(Player);
		return;
	}

	// OR RAISED ON THEM, the first remains of a floor or the first after one was killed, when its 20 fit -- AFTER THE
	// PLAYER'S RESERVE ROWS since 2026-11-27, as the Abomination's 100 above.
	const float Reserve = UCataclysmCommand::ReserveFor(Player, ColossusReserve,
													   ACataclysmMinion::TagsOfType(GiantTypeName));
	if (!UCataclysmCommand::HasRoomToReserve(Player, Reserve))
	{
		return;
	}
	ACataclysmMinion* Risen = ACataclysmMinion::Spawn(Player, Remains->GetActorLocation(), /*Lifetime=*/60.0f,
													   /*bBurns=*/false, GiantTypeName);
	if (!Risen)
	{
		return;
	}
	Risen->SetLifeSpan(0.0f);
	// ITS BLOW, SIZE AND REACH FOLLOW ITS HEALTH AGAINST WHAT IT ROSE WITH (`StepColossusOf`), not its type row live.
	UCataclysmNecromancerArmy::StopFollowingTheRow(Risen);
	UCataclysmCommand::HoldReserve(Player, Risen, Reserve);
	Tally.Colossus = Risen;
	Tally.ColossusStartHealth = BoneGiantsMaximumHealthOf(Risen);
	Tally.ColossusStartDamage = Risen->OwnDamagePerHit;
	Tally.ColossusStartReach = Risen->ReachCm;
	Remains->Destroy();
	// DRAWN AT ITS STARTING SIZE AT ONCE, not a quarter of a second later at a normal minion's.
	StepColossusOf(Player);
	UE_LOG(LogCataclysm, Log,
		   TEXT("BONE COLOSSUS: %s's Colossus rose on the remains of %s, %.0f health, drawn %.2f times a minion at X=%.0f "
				"Y=%.0f."),
		   *Player->GetName(), *Remains->Kind.ToString(), Tally.ColossusStartHealth, Risen->GetActorScale3D().X,
		   Risen->GetActorLocation().X, Risen->GetActorLocation().Y);
	Giants->StartColossusStep();
}

void UCataclysmBoneGiants::StepColossusOf(const AActor* Player)
{
	const UCataclysmBoneGiants* Giants = Player ? In(Player->GetWorld()) : nullptr;
	const FCataclysmGiantsOfAPlayer* Tally = Giants ? Giants->FindTallyOf(Player) : nullptr;
	ACataclysmMinion* Colossus = ColossusOf(Player);
	if (!Tally || !Colossus || Tally->ColossusStartHealth <= 0.0f)
	{
		return;
	}
	// ITS MASS IS ITS HEALTH against the health it rose with: its blow follows it, and so does its size, below.
	const float Mass = FMath::Max(0.0f, BoneGiantsHealthOf(Colossus) / Tally->ColossusStartHealth);
	Colossus->OwnDamagePerHit = Tally->ColossusStartDamage * Mass;
	// AN ENEMY'S SIZE FOR ITS HEALTH: the multiple a `ColossusStartsAtStep` creature has over a Common, carried by its
	// health against the health it rose with. The owner, 2026-11-27.
	const UDataTable* Rarities = UCataclysmEnemyRarity::LoadEnemyRarityTable();
	float StartMultiple = 1.0f;
	float UnusedDamage = 1.0f;
	float UnusedArmour = 1.0f;
	UCataclysmEnemyRarity::ScalingFromCommon(Rarities, ColossusStartsAtStep, StartMultiple, UnusedDamage, UnusedArmour);
	const float Scale = FMath::Max(ColossusSmallestScale,
								   UCataclysmEnemyRarity::BodyScaleForHealthMultiple(Rarities, StartMultiple * Mass));
	Colossus->SetActorScale3D(FVector(Scale));
	// ITS REACH FROM ITS BODY'S EDGE KEPT: a minion's reach is centre to centre, and its capsule grows with its scale.
	// The growth is the enemies' one definition of it, negative when hurt below a normal minion's size.
	if (Tally->ColossusStartReach > 0.0f)
	{
		Colossus->ReachCm =
			Tally->ColossusStartReach + ACataclysmEnemyCharacter::CapsuleGrowthCm(Colossus->GetCapsuleComponent());
	}
}

void UCataclysmBoneGiants::StartColossusStep()
{
	UWorld* World = GetWorld();
	if (!World || World->GetTimerManager().IsTimerActive(ColossusStepTimer))
	{
		return;
	}
	World->GetTimerManager().SetTimer(ColossusStepTimer,
									  FTimerDelegate::CreateUObject(this, &UCataclysmBoneGiants::StepEveryColossus),
									  ColossusStepSeconds, /*bLoop=*/true);
}

void UCataclysmBoneGiants::StepEveryColossus()
{
	TArray<const AActor*> Stepping;
	for (const TPair<TWeakObjectPtr<const AActor>, FCataclysmGiantsOfAPlayer>& Each : Players)
	{
		if (const AActor* Player = Each.Key.Get(); Player && BoneGiantsIsAlive(Each.Value.Colossus.Get()))
		{
			Stepping.Add(Player);
		}
	}
	for (const AActor* Player : Stepping)
	{
		StepColossusOf(Player);
	}
	if (Stepping.IsEmpty())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(ColossusStepTimer);
		}
	}
}

// ==========================================================================
// The floor left
// ==========================================================================

float UCataclysmBoneGiants::FedHealthFor(float StartHealth, int32 RarityStep)
{
	float Multiple = 1.0f;
	float UnusedDamage = 1.0f;
	float UnusedArmour = 1.0f;
	UCataclysmEnemyRarity::ScalingFromCommon(UCataclysmEnemyRarity::LoadEnemyRarityTable(), FMath::Max(0, RarityStep),
											 Multiple, UnusedDamage, UnusedArmour);
	return StartHealth * ColossusFedStartHealthPercent / 100.0f * Multiple;
}

int32 UCataclysmBoneGiants::EndTheColossi(UWorld& World)
{
	UCataclysmBoneGiants* Giants = In(&World);
	if (!Giants)
	{
		return 0;
	}
	int32 Ended = 0;
	for (TPair<TWeakObjectPtr<const AActor>, FCataclysmGiantsOfAPlayer>& Each : Giants->Players)
	{
		if (ACataclysmMinion* Colossus = Each.Value.Colossus.Get(); IsValid(Colossus))
		{
			Colossus->Destroy();
			++Ended;
		}
		Each.Value.Colossus.Reset();
		Each.Value.ColossusStartHealth = 0.0f;
		Each.Value.ColossusStartDamage = 0.0f;
		Each.Value.ColossusStartReach = 0.0f;
	}
	if (Ended > 0)
	{
		UE_LOG(LogCataclysm, Log, TEXT("BONE COLOSSUS: %d ended as a Horde dungeon's next floor began in the same arena."),
			   Ended);
	}
	return Ended;
}

int32 UCataclysmBoneGiants::EndTheFloor(UWorld& World)
{
	UCataclysmBoneGiants* Giants = In(&World);
	if (!Giants)
	{
		return 0;
	}
	int32 Ended = 0;
	for (TPair<TWeakObjectPtr<const AActor>, FCataclysmGiantsOfAPlayer>& Each : Giants->Players)
	{
		for (ACataclysmMinion* Giant : {Each.Value.Abomination.Get(), Each.Value.Colossus.Get()})
		{
			if (IsValid(Giant))
			{
				Giant->Destroy();
				++Ended;
			}
		}
	}
	Giants->Players.Reset();
	Giants->StartedWith.Reset();
	Giants->StartedCount = 0;
	World.GetTimerManager().ClearTimer(Giants->ColossusStepTimer);
	return Ended;
}
