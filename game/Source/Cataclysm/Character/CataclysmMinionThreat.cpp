// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmMinionThreat.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Cataclysm.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSiegeWeaponCharacter.h"
#include "Character/CataclysmTargetCandidates.h"
#include "Engine/World.h"
#include "EngineUtils.h"

// ---------------------------------------------------------------------------
// One player's table
// ---------------------------------------------------------------------------

FCataclysmThreatTable::FCataclysmThreatTable()
	: Capacity(UCataclysmMinionThreat::Kept)
{
}

float FCataclysmThreatTable::Faded(float Value, double Since, double Now)
{
	if (Now <= Since)
	{
		return Value;
	}
	return Value * static_cast<float>(FMath::Pow(0.5, (Now - Since) / UCataclysmMinionThreat::HalfLifeSeconds));
}

void FCataclysmThreatTable::Add(AActor* Enemy, ECataclysmThreatAgainst Against, float Amount, double Now)
{
	if (!Enemy || Amount <= 0.0f)
	{
		return;
	}
	// ROOM FIRST, FOR AN ENEMY THE TABLE DOES NOT HOLD YET, so a table never holds more than its `Capacity`.
	if (!Entries.Contains(Enemy) && Entries.Num() >= Capacity)
	{
		Trim(Now, Capacity - 1);
	}
	FEntry& Entry = Entries.FindOrAdd(Enemy);
	// FADED TO NOW BEFORE ANYTHING IS ADDED, so the moment stored is the moment both values are true for.
	Entry.AgainstPlayer = Faded(Entry.AgainstPlayer, Entry.Seconds, Now);
	Entry.AgainstMinions = Faded(Entry.AgainstMinions, Entry.Seconds, Now);
	Entry.Seconds = Now;
	(Against == ECataclysmThreatAgainst::Player ? Entry.AgainstPlayer : Entry.AgainstMinions) += Amount;
}

FCataclysmThreat FCataclysmThreatTable::Read(const AActor* Enemy, double Now) const
{
	FCataclysmThreat Read;
	if (const FEntry* Entry = Enemy ? Entries.Find(const_cast<AActor*>(Enemy)) : nullptr)
	{
		Read.AgainstPlayer = Faded(Entry->AgainstPlayer, Entry->Seconds, Now);
		Read.AgainstMinions = Faded(Entry->AgainstMinions, Entry->Seconds, Now);
	}
	return Read;
}

FCataclysmThreat FCataclysmThreatTable::Totals(double Now) const
{
	FCataclysmThreat Sum;
	for (const TPair<TWeakObjectPtr<AActor>, FEntry>& Each : Entries)
	{
		// A DEAD OR DESTROYED ENEMY THREATENS NOBODY, whether or not the table has dropped it yet.
		const AActor* Enemy = Each.Key.Get();
		if (!Enemy || UCataclysmSkillEffects::IsDead(Enemy))
		{
			continue;
		}
		Sum.AgainstPlayer += Faded(Each.Value.AgainstPlayer, Each.Value.Seconds, Now);
		Sum.AgainstMinions += Faded(Each.Value.AgainstMinions, Each.Value.Seconds, Now);
	}
	return Sum;
}

float FCataclysmThreatTable::Lean(double Now) const
{
	return LeanOf(this, this, Now);
}

float FCataclysmThreatTable::LeanOf(const FCataclysmThreatTable* PlayerTable, const FCataclysmThreatTable* MinionTable,
									double Now)
{
	const float P = PlayerTable ? PlayerTable->Totals(Now).AgainstPlayer : 0.0f;
	const float M = MinionTable ? MinionTable->Totals(Now).AgainstMinions : 0.0f;
	const float R = UCataclysmMinionThreat::RestWeight;
	return (0.0f * R + 0.5f * M + 1.0f * P) / (R + M + P);
}

void FCataclysmThreatTable::Strongest(double Now, int32 Count, TArray<TPair<AActor*, FCataclysmThreat>>& Out) const
{
	Out.Reset();
	for (const TPair<TWeakObjectPtr<AActor>, FEntry>& Each : Entries)
	{
		AActor* Enemy = Each.Key.Get();
		if (!Enemy || UCataclysmSkillEffects::IsDead(Enemy))
		{
			continue;
		}
		FCataclysmThreat Held;
		Held.AgainstPlayer = Faded(Each.Value.AgainstPlayer, Each.Value.Seconds, Now);
		Held.AgainstMinions = Faded(Each.Value.AgainstMinions, Each.Value.Seconds, Now);
		Out.Emplace(Enemy, Held);
	}
	Out.Sort([](const TPair<AActor*, FCataclysmThreat>& A, const TPair<AActor*, FCataclysmThreat>& B)
			 { return A.Value.Total() > B.Value.Total(); });
	if (Out.Num() > Count)
	{
		Out.SetNum(FMath::Max(Count, 0));
	}
}

void FCataclysmThreatTable::Trim(double Now, int32 Room)
{
	for (auto It = Entries.CreateIterator(); It; ++It)
	{
		const AActor* Enemy = It.Key().Get();
		if (!Enemy || UCataclysmSkillEffects::IsDead(Enemy)
			|| (Faded(It.Value().AgainstPlayer, It.Value().Seconds, Now) < UCataclysmMinionThreat::DropBelow
				&& Faded(It.Value().AgainstMinions, It.Value().Seconds, Now) < UCataclysmMinionThreat::DropBelow))
		{
			It.RemoveCurrent();
		}
	}
	while (Entries.Num() > FMath::Max(Room, 0))
	{
		TWeakObjectPtr<AActor> Lowest;
		float LowestTotal = TNumericLimits<float>::Max();
		for (const TPair<TWeakObjectPtr<AActor>, FEntry>& Each : Entries)
		{
			const float Total = Faded(Each.Value.AgainstPlayer, Each.Value.Seconds, Now)
				+ Faded(Each.Value.AgainstMinions, Each.Value.Seconds, Now);
			if (Total < LowestTotal)
			{
				LowestTotal = Total;
				Lowest = Each.Key;
			}
		}
		Entries.Remove(Lowest);
	}
}

// ---------------------------------------------------------------------------
// The world's tables
// ---------------------------------------------------------------------------

UCataclysmMinionThreat* UCataclysmMinionThreat::In(const UWorld* World)
{
	return World ? World->GetSubsystem<UCataclysmMinionThreat>() : nullptr;
}

const TCHAR* UCataclysmMinionThreat::DoubleThreatStat = TEXT("blows_on_you_build_double_minion_threat");

void UCataclysmMinionThreat::NoteBlow(AActor* Attacker, AActor* Target)
{
	if (UCataclysmMinionThreat* Threat = Target ? In(Target->GetWorld()) : nullptr)
	{
		// GUARD THE MASTER DOUBLES A BLOW ON THE PLAYER WHO HOLDS IT, slice M3. Only the player's own value: a blow on a
		// minion is not "an enemy that hit you".
		const UCataclysmAbilitySystemComponent* Holder = Cast<ACataclysmPlayerCharacter>(Target)
			? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Target))
			: nullptr;
		const bool bDoubled =
			Holder && Holder->StatForSkill(FName(DoubleThreatStat), FGameplayTagContainer(), 0.0f) > 0.0f;
		Threat->Note(Attacker, Target, BlowOnPlayer * (bDoubled ? GuardTheMasterBlowMultiplier : 1.0f), BlowOnMinion,
					 /*bIsABlow=*/true);
	}
}

void UCataclysmMinionThreat::NoteAttackBegun(AActor* Attacker, AActor* Target)
{
	if (UCataclysmMinionThreat* Threat = Target ? In(Target->GetWorld()) : nullptr)
	{
		Threat->Note(Attacker, Target, AttackBegunAtPlayer, AttackBegunAtMinion, /*bIsABlow=*/false);
	}
}

AActor* UCataclysmMinionThreat::PlayerSideOf(const AActor* Target, ECataclysmThreatAgainst& OutAgainst)
{
	if (!Target)
	{
		return nullptr;
	}
	if (Cast<ACataclysmPlayerCharacter>(Target))
	{
		OutAgainst = ECataclysmThreatAgainst::Player;
		return const_cast<AActor*>(Target);
	}
	// A DEPLOYED MACHINE IS NOT A MINION: a gadget or a trap is a machine the player placed, not a follower.
	if (const ACataclysmMinion* Machine = Cast<ACataclysmMinion>(Target); Machine && Machine->IsDeployable())
	{
		return nullptr;
	}
	// THE TOP OF THE CHAIN, so a taken Gatekeeper's Imps count for the player who took the Gatekeeper (issue #2791).
	AActor* Top = UCataclysmCommand::TopCommanderOf(Target);
	if (Cast<ACataclysmPlayerCharacter>(Top))
	{
		OutAgainst = ECataclysmThreatAgainst::Minions;
		return Top;
	}
	return nullptr;
}

void UCataclysmMinionThreat::Note(AActor* Attacker, AActor* Target, float OnPlayer, float OnMinion, bool bIsABlow)
{
	ECataclysmThreatAgainst Against = ECataclysmThreatAgainst::Player;
	AActor* Player = PlayerSideOf(Target, Against);
	if (!Player || !Attacker || Attacker == Target || UCataclysmSkillEffects::IsDead(Attacker)
		|| !UCataclysmTargeting::IsHostileTo(Target, Attacker))
	{
		return;
	}
	// ONLY A CHARACTER CAN BE FOUGHT, as only characters are listed for the search (`UCataclysmTargetCandidates`). What a
	// floor's own rules strike with is none: one hostile actor without a body, at the middle of the floor
	// (`ACataclysmFloorHazardSource`). FROM PLAY, 2027-01-01: each pulse of a Blood Altar made it the target of every
	// minion, for the seconds of retaliation below and then by the threat it had built, so they struck at an empty place.
	if (!Attacker->IsA<ACataclysmCharacterBase>())
	{
		return;
	}
	// NOTHING ON THE PLAYER'S OWN SIDE BUILDS THREAT IN ITS TABLE: a maddened minion striking the player is not an enemy
	// for the player's other minions to turn on.
	ECataclysmThreatAgainst AttackersSide = ECataclysmThreatAgainst::Player;
	if (Attacker == Player || PlayerSideOf(Attacker, AttackersSide) == Player)
	{
		return;
	}
	// A DEED AGAINST A MINION GOES IN THAT MINION'S OWN TABLE, and no other minion reads it (2026-12-18).
	if (Against == ECataclysmThreatAgainst::Player)
	{
		Tables.FindOrAdd(Player).Add(Attacker, Against, OnPlayer, Now());
	}
	else
	{
		FCataclysmThreatTable& Own = MinionTables.FindOrAdd(Target);
		Own.Capacity = MinionKept;
		Own.Add(Attacker, Against, OnMinion, Now());
	}

	// AND A BLOW ON THE PLAYER ITSELF IS REMEMBERED FOR `RetaliationTargetFor`. Not a blow on a minion, and not an attack
	// only begun: the owner's rule is about an enemy that hits you.
	// NOT A FAR SIEGE WEAPON'S BLOW: no minion goes to one, and it would take a place among the few that are remembered.
	if (bIsABlow && Against == ECataclysmThreatAgainst::Player && !IsAWeaponTooFarFrom(Attacker, Player))
	{
		TArray<FRetaliation::FHit>& Hits = Retaliations.FindOrAdd(Player).Hits;
		const double Window = RetaliationSecondsFor(Player);
		// THE DEAD GO FIRST, so that none of them takes the place of one that lives.
		Hits.RemoveAll(
			[&](const FRetaliation::FHit& Each)
			{
				const AActor* Enemy = Each.Enemy.Get();
				return !Enemy || Enemy == Attacker || UCataclysmSkillEffects::IsDead(Enemy) || Now() - Each.Seconds > Window;
			});
		// IN THE ORDER OF THEIR LAST BLOWS, so the first is the oldest.
		if (Hits.Num() >= MostRetaliators)
		{
			Hits.RemoveAt(0, Hits.Num() - MostRetaliators + 1);
		}
		Hits.Add({Attacker, Now()});
	}
}

bool UCataclysmMinionThreat::IsAWeaponTooFarFrom(const AActor* Enemy, const AActor* Player)
{
	const ACataclysmSiegeWeaponCharacter* const Weapon = Cast<ACataclysmSiegeWeaponCharacter>(Enemy);
	if (!Weapon || !Player)
	{
		return false;
	}
	const FVector At = Player->GetActorLocation();
	return FVector::Dist2D(At, Weapon->GetActorLocation()) - Weapon->EdgeTowardCm(At) > ACataclysmEnemyController::LeashResumeCm();
}

AActor* UCataclysmMinionThreat::StillRetaliatedAgainst(const TWeakObjectPtr<AActor>& Who, double HitSeconds,
													   const AActor* Player, double Window) const
{
	AActor* Enemy = Who.Get();
	return Enemy && Player && !UCataclysmSkillEffects::IsDead(Enemy) && !IsAWeaponTooFarFrom(Enemy, Player)
			&& Now() - HitSeconds <= Window
			&& FVector::Dist(Enemy->GetActorLocation(), Player->GetActorLocation())
				<= ACataclysmEnemyController::LeashBreakCm()
		? Enemy
		: nullptr;
}

float UCataclysmMinionThreat::RetaliationSecondsFor(const AActor* Player)
{
	const UCataclysmAbilitySystemComponent* Holder =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	return Holder && Holder->StatForSkill(FName(DoubleThreatStat), FGameplayTagContainer(), 0.0f) > 0.0f
		? GuardTheMasterRetaliationSeconds
		: RetaliationSeconds;
}

AActor* UCataclysmMinionThreat::RetaliationTargetFor(const AActor* Player, const ACataclysmCharacterBase* Minion,
													 const AActor* Current, TFunctionRef<bool(const AActor*)> MayTake) const
{
	const FRetaliation* Record = Player && Minion ? Retaliations.Find(const_cast<AActor*>(Player)) : nullptr;
	AActor* Nearest = nullptr;
	double NearestCm = TNumericLimits<double>::Max();
	if (Record && !Record->Hits.IsEmpty())
	{
		// READ ONCE, because it asks the player's stats.
		const double Window = RetaliationSecondsFor(Player);
		for (const FRetaliation::FHit& Each : Record->Hits)
		{
			AActor* Enemy = StillRetaliatedAgainst(Each.Enemy, Each.Seconds, Player, Window);
			if (!Enemy || !MayTake(Enemy) || IsFullFor(Minion, Player, Enemy))
			{
				continue;
			}
			if (Enemy == Current)
			{
				return Enemy;
			}
			const double Cm = FVector::Dist(Enemy->GetActorLocation(), Minion->GetActorLocation());
			if (Cm < NearestCm)
			{
				NearestCm = Cm;
				Nearest = Enemy;
			}
		}
	}
	return Nearest;
}

// ---------------------------------------------------------------------------
// Places: only as many go for one enemy as it takes
// ---------------------------------------------------------------------------

const TCHAR* UCataclysmMinionThreat::ChoiceLogPrefix = TEXT("MINION CHOICE");

int32 UCataclysmMinionThreat::PlacesRound(const AActor* Enemy)
{
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Enemy);
	if (!Creature || Creature->IsBoss() || Creature->bIsACataclysmArenaBoss)
	{
		return NoLimitOfPlaces;
	}
	// THE RUNGS of `game/Data/EnemyRarities.csv`: Common 0, Elite 1, Legendary 2, Herald 3.
	switch (Creature->RarityStep)
	{
	case 0:
		return PlacesRoundACommon;
	case 1:
		return PlacesRoundAnElite;
	case 2:
		return PlacesRoundALegendary;
	case 3:
		return PlacesRoundAHerald;
	default:
		return NoLimitOfPlaces;
	}
}

const TArray<UCataclysmMinionThreat::FFollower>& UCataclysmMinionThreat::FollowersOf(const AActor* Player) const
{
	static const TArray<FFollower> Nobody;
	UWorld* World = GetWorld();
	UCataclysmTargetCandidates* Candidates = UCataclysmTargetCandidates::In(World);
	if (!World || !Candidates)
	{
		return Nobody;
	}
	if (const int32 Present = Candidates->PresentLists(); Present != FollowersBuiltAt)
	{
		FollowersBuiltAt = Present;
		Followers.Reset();
		for (TActorIterator<ACataclysmCharacterBase> It(World); It; ++It)
		{
			const ACataclysmCharacterBase* Body = *It;
			const ACataclysmEnemyController* Brain =
				IsValid(Body) ? Cast<ACataclysmEnemyController>(Body->GetController()) : nullptr;
			if (!Brain || Body->StaysWhereItIsPut() || UCataclysmSkillEffects::IsDead(Body))
			{
				continue;
			}
			ECataclysmThreatAgainst Side = ECataclysmThreatAgainst::Player;
			const AActor* Commander = PlayerSideOf(Body, Side);
			if (Commander && Side == ECataclysmThreatAgainst::Minions)
			{
				Followers.FindOrAdd(Commander).Add({Body, Brain});
			}
		}
	}
	const TArray<FFollower>* Theirs = Player ? Followers.Find(Player) : nullptr;
	return Theirs ? *Theirs : Nobody;
}

int32 UCataclysmMinionThreat::HowManyGoFor(const AActor* Enemy, const AActor* Player, const AActor* Except) const
{
	int32 Going = 0;
	for (const FFollower& Each : FollowersOf(Player))
	{
		const ACataclysmCharacterBase* Body = Each.Body.Get();
		const ACataclysmEnemyController* Brain = Each.Brain.Get();
		Going += Enemy && Body && Body != Except && Brain && Brain->CurrentTarget.Get() == Enemy ? 1 : 0;
	}
	return Going;
}

bool UCataclysmMinionThreat::IsFullFor(const ACataclysmCharacterBase* Minion, const AActor* Player,
									   const AActor* Enemy) const
{
	const int32 Places = PlacesRound(Enemy);
	if (!Minion || Places == NoLimitOfPlaces)
	{
		return false;
	}
	const ACataclysmEnemyController* Mine = Cast<ACataclysmEnemyController>(Minion->GetController());
	const FVector At = Enemy->GetActorLocation();
	const double MineCm = FVector::Dist(Minion->GetActorLocation(), At)
		- (Mine && Mine->CurrentTarget.Get() == Enemy ? NearerToItsOwnCm : 0.0f);
	int32 Nearer = 0;
	for (const FFollower& Each : FollowersOf(Player))
	{
		const ACataclysmCharacterBase* Body = Each.Body.Get();
		const ACataclysmEnemyController* Brain = Each.Brain.Get();
		if (!Body || Body == Minion || !Brain || Brain->CurrentTarget.Get() != Enemy)
		{
			continue;
		}
		// WHO CANNOT ACT HOLDS NO PLACE: it keeps its target through a stun, and the enemy would be left alone for as long.
		if (UCataclysmSkillEffects::CannotAct(Body))
		{
			continue;
		}
		const double TheirsCm = FVector::Dist(Body->GetActorLocation(), At) - NearerToItsOwnCm;
		// EQUALLY NEAR: the one that was made first, so that two of them never both count as the nearer.
		if (TheirsCm < MineCm || (TheirsCm == MineCm && Body->GetUniqueID() < Minion->GetUniqueID()))
		{
			++Nearer;
		}
	}
	return Nearer >= Places && MinionThreatOf(Minion, Enemy).AgainstMinions <= DropBelow;
}
const FCataclysmThreatTable* UCataclysmMinionThreat::TableOf(const AActor* Player) const
{
	return Player ? Tables.Find(const_cast<AActor*>(Player)) : nullptr;
}

FCataclysmThreat UCataclysmMinionThreat::ThreatOf(const AActor* Player, const AActor* Enemy) const
{
	const FCataclysmThreatTable* Table = TableOf(Player);
	return Table ? Table->Read(Enemy, Now()) : FCataclysmThreat();
}

float UCataclysmMinionThreat::LeanFor(const AActor* Player) const
{
	const FCataclysmThreatTable* Table = TableOf(Player);
	return Table ? Table->Lean(Now()) : 0.0f;
}

const FCataclysmThreatTable* UCataclysmMinionThreat::MinionTableOf(const AActor* Minion) const
{
	return Minion ? MinionTables.Find(const_cast<AActor*>(Minion)) : nullptr;
}

FCataclysmThreat UCataclysmMinionThreat::MinionThreatOf(const AActor* Minion, const AActor* Enemy) const
{
	const FCataclysmThreatTable* Table = MinionTableOf(Minion);
	return Table ? Table->Read(Enemy, Now()) : FCataclysmThreat();
}

FCataclysmThreat UCataclysmMinionThreat::ThreatFor(const AActor* Player, const AActor* Minion,
												   const AActor* Enemy) const
{
	FCataclysmThreat Held;
	Held.AgainstPlayer = ThreatOf(Player, Enemy).AgainstPlayer;
	Held.AgainstMinions = MinionThreatOf(Minion, Enemy).AgainstMinions;
	return Held;
}

float UCataclysmMinionThreat::LeanFor(const AActor* Player, const AActor* Minion) const
{
	return FCataclysmThreatTable::LeanOf(TableOf(Player), MinionTableOf(Minion), Now());
}

void UCataclysmMinionThreat::StrongestFor(const AActor* Player, const AActor* Minion,
										  TArray<TPair<AActor*, FCataclysmThreat>>& Out) const
{
	Out.Reset();
	const double At = Now();
	TArray<TPair<AActor*, FCataclysmThreat>> Part;
	for (const FCataclysmThreatTable* Table : {TableOf(Player), MinionTableOf(Minion)})
	{
		if (!Table)
		{
			continue;
		}
		Table->Strongest(At, Table == TableOf(Player) ? Scored : MinionKept, Part);
		for (const TPair<AActor*, FCataclysmThreat>& Each : Part)
		{
			if (!Out.ContainsByPredicate([&Each](const TPair<AActor*, FCataclysmThreat>& Held)
										 { return Held.Key == Each.Key; }))
			{
				Out.Emplace(Each.Key, ThreatFor(Player, Minion, Each.Key));
			}
		}
	}
}

void UCataclysmMinionThreat::RunNearnessPass(float Seconds)
{
	UWorld* World = GetWorld();
	UCataclysmTargetCandidates* Candidates = UCataclysmTargetCandidates::In(World);
	if (!World || !Candidates || Seconds <= 0.0f)
	{
		return;
	}
	const double At = Now();
	TArray<float> Metres;
	TArray<ACataclysmCharacterBase*> Near;
	for (TActorIterator<ACataclysmPlayerCharacter> It(World); It; ++It)
	{
		ACataclysmPlayerCharacter* Player = *It;
		if (!Player || UCataclysmSkillEffects::IsDead(Player))
		{
			continue;
		}
		Metres.Reset();
		Near.Reset();
		Candidates->HostileActorsWithinMetres(Player, Player->GetActorLocation(), NearPlayerMetres, Metres, Near);
		for (ACataclysmCharacterBase* Enemy : Near)
		{
			if (Enemy && !UCataclysmSkillEffects::IsDead(Enemy))
			{
				Tables.FindOrAdd(Player).Add(Enemy, ECataclysmThreatAgainst::Player, NearPlayerPerSecond * Seconds, At);
			}
		}
	}
}

void UCataclysmMinionThreat::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	SinceNearnessPass += DeltaTime;
	if (SinceNearnessPass >= NearnessPassSeconds)
	{
		RunNearnessPass(SinceNearnessPass);
		SinceNearnessPass = 0.0f;
		// A MINION'S OWN TABLE GOES WITH IT, so the map holds only the living.
		for (auto It = MinionTables.CreateIterator(); It; ++It)
		{
			const AActor* Minion = It.Key().Get();
			if (!Minion || UCataclysmSkillEffects::IsDead(Minion))
			{
				It.RemoveCurrent();
			}
		}
	}
}

TStatId UCataclysmMinionThreat::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCataclysmMinionThreat, STATGROUP_Tickables);
}

double UCataclysmMinionThreat::Now() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}
