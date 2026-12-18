// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmMinionThreat.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Cataclysm.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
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
	// THE FIRST ATTACKER IS TAKEN AT ONCE when the minions hold no target, so two blows before any minion asks do not lose
	// the first; while they hold one, a different attacker waits as the most recent.
	if (bIsABlow && Against == ECataclysmThreatAgainst::Player)
	{
		FRetaliation& Record = Retaliations.FindOrAdd(Player);
		if (Record.Target.Get() == Attacker)
		{
			Record.TargetHitSeconds = Now();
		}
		else if (!StillRetaliatedAgainst(Record.Target, Record.TargetHitSeconds, Player))
		{
			TakeAsRetaliationTarget(Record, Attacker, Now(), Player);
		}
		else
		{
			Record.Latest = Attacker;
			Record.LatestHitSeconds = Now();
		}
	}
}

AActor* UCataclysmMinionThreat::StillRetaliatedAgainst(const TWeakObjectPtr<AActor>& Who, double HitSeconds,
													   const AActor* Player) const
{
	AActor* Enemy = Who.Get();
	return Enemy && Player && !UCataclysmSkillEffects::IsDead(Enemy)
			&& Now() - HitSeconds <= RetaliationSecondsFor(Player)
			&& FVector::Dist(Enemy->GetActorLocation(), Player->GetActorLocation())
				<= ACataclysmEnemyController::LeashBreakCm()
		? Enemy
		: nullptr;
}

void UCataclysmMinionThreat::TakeAsRetaliationTarget(FRetaliation& Record, AActor* Enemy, double HitSeconds,
													 const AActor* Player) const
{
	Record.Target = Enemy;
	Record.TargetHitSeconds = HitSeconds;
	if (Record.Latest.Get() == Enemy)
	{
		Record.Latest = nullptr;
	}
	UE_LOG(LogCataclysm, Log, TEXT("%s: %s's minions take %s, which hit it %.1f s ago."), RetaliationLogPrefix,
		   *Player->GetName(), *Enemy->GetName(), Now() - HitSeconds);
}

const TCHAR* UCataclysmMinionThreat::RetaliationLogPrefix = TEXT("MINION RETALIATION");

float UCataclysmMinionThreat::RetaliationSecondsFor(const AActor* Player)
{
	const UCataclysmAbilitySystemComponent* Holder =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	return Holder && Holder->StatForSkill(FName(DoubleThreatStat), FGameplayTagContainer(), 0.0f) > 0.0f
		? GuardTheMasterRetaliationSeconds
		: RetaliationSeconds;
}

AActor* UCataclysmMinionThreat::RetaliationTargetFor(const AActor* Player)
{
	FRetaliation* Record = Player ? Retaliations.Find(const_cast<AActor*>(Player)) : nullptr;
	if (!Record)
	{
		return nullptr;
	}
	if (AActor* Kept = StillRetaliatedAgainst(Record->Target, Record->TargetHitSeconds, Player))
	{
		return Kept;
	}
	if (AActor* Next = StillRetaliatedAgainst(Record->Latest, Record->LatestHitSeconds, Player))
	{
		TakeAsRetaliationTarget(*Record, Next, Record->LatestHitSeconds, Player);
		return Next;
	}
	Record->Target = nullptr;
	return nullptr;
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
