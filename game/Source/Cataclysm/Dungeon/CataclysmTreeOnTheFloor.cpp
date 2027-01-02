// Copyright Stephen Dubois. All Rights Reserved.

// What the empire tree's nodes of 2027-01-01, and the city upgrade that goes with them, do on the floor being walked. The
// declarations and what each is for are in `Dungeon/CataclysmDungeonGameMode.h`; the sums are `UCataclysmEmpireTree`'s.

#include "Dungeon/CataclysmDungeonGameMode.h"

#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmEnemyScore.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Empire/CataclysmCityUpgrade.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSeedMix.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmDroppedItem.h"
#include "Player/CataclysmEmpireTree.h"
#include "TimerManager.h"

namespace
{
	/** The city the walked dungeon stands on, for its upgrades; null for none and for a fallen one, whose upgrades do
	 *  nothing until it is taken back. */
	const FCataclysmCity* TreeOnTheFloorCityOf(const UCataclysmEmpireRun* Run, const FCataclysmDungeon* Dungeon)
	{
		const FCataclysmCity* City = Run && Run->Map && Dungeon ? Run->Map->Find(Dungeon->CityId) : nullptr;
		return City && !City->bFallen ? City : nullptr;
	}

	const APawn* TreeOnTheFloorPlayerIn(const UWorld* World)
	{
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		return Controller ? Controller->GetPawn() : nullptr;
	}

	/** The seed a node draws from on this floor. THE FLOOR'S NUMBER IS MIXED IN, as Illusory Enemies mixes it: every wave of
	 *  a Horde stands on one arena with one plan, and would otherwise draw what the wave before it drew. */
	int32 TreeOnTheFloorSeed(const ACataclysmDungeonFloor& Floor, int32 Salt, int32 FloorNumber)
	{
		return FCataclysmFloorGenerator::SeedForFloor(
			FCataclysmFloorGenerator::SeedForFloor(Floor.GetPlan().Seed, Salt), FloorNumber);
	}
}

// ==========================================================================
// What is added up before the floor is laid
// ==========================================================================

FCataclysmEmpireTreePlayerBonuses ACataclysmDungeonGameMode::EmpireTreeOnThisFloor() const
{
	return BoundDungeon() != nullptr ? EmpireTreePlayerBonusesHere() : FCataclysmEmpireTreePlayerBonuses();
}

float ACataclysmDungeonGameMode::EnemiesTimesHere() const
{
	const FCataclysmDungeon* Dungeon = BoundDungeon();
	if (!Dungeon)
	{
		return 1.0f;
	}
	const FCataclysmCity* City = TreeOnTheFloorCityOf(EmpireRun(), Dungeon);
	return UCataclysmEmpireTree::EnemiesTimesFor(
		EmpireTreeOnThisFloor(), City ? City->UpgradeValueFor(ECataclysmCityUpgradeEffect::DungeonEnemiesMore) : 0.0f);
}

float ACataclysmDungeonGameMode::EnemyHealthTimesHere() const
{
	const FCataclysmCity* City = TreeOnTheFloorCityOf(EmpireRun(), BoundDungeon());
	return City ? FMath::Clamp(1.0f - City->UpgradeValueFor(ECataclysmCityUpgradeEffect::DungeonEnemyHealthLess), 0.0f, 1.0f)
				: 1.0f;
}

float ACataclysmDungeonGameMode::RunStrongerByTierShare() const
{
	const UCataclysmEmpireRun* Run = EmpireRun();
	return Run && BoundDungeon() ? Run->TreeBonuses.DungeonsStrongerByTierShare : 0.0f;
}

float ACataclysmDungeonGameMode::EnemyExperienceTimesIn(UWorld* World, int32 ModifiersCarried)
{
	const ACataclysmDungeonGameMode* Mode = InWorld(World);
	return Mode ? UCataclysmEmpireTree::EnemyExperienceTimes(Mode->EmpireTreeOnThisFloor(), ModifiersCarried) : 1.0f;
}

void ACataclysmDungeonGameMode::BeginTheTreesFloor()
{
	const FCataclysmEmpireTreePlayerBonuses Tree = EmpireTreeOnThisFloor();
	bTreeShowsTheStairs = Tree.bStairsShown;
	CleanSweepShareHere = Tree.CleanSweepShare;
	bCleanSweepShowsTheRest = false;
	bCleanSweepPaid = false;
	CleanSweepStartedWith = 0;
	LastFloorDeathAt.Reset();
	BossesDrawnThisFloor = 0;
	EndlessRanksAsked = 0;
}

void ACataclysmDungeonGameMode::TheTreesFloorStands(int32 Arriving)
{
	// WITH WHAT IS LEFT OF A HORDE'S LAST WAVE, which is still to be killed with this one. `Arriving` counts what was put
	// down and what is still walking in; `LivingFloorEnemies` what stands of both waves.
	CleanSweepStartedWith = FMath::Max(Arriving, LivingFloorEnemies() + WaveStillToArrive.Num());

	// WHEN A FLOOR HAD NO ROOM FOR ITS SHARE, which an outdoor floor may not have, the log says by how much it fell short.
	if (FloorBrief.EnemiesTimes != 1.0f)
	{
		UE_LOG(LogCataclysm, Log, TEXT("The empire tree and the city: %.0f%% of the enemies on floor %d, %d asked for and "
									   "%d placed or arriving%s"),
			   100.0f * FloorBrief.EnemiesTimes, FloorNumber, LastPopulationWanted, Arriving,
			   Arriving < LastPopulationWanted && !FloorBrief.bWaveWalksIn ? TEXT("; the floor had no room for the rest")
																		 : TEXT(""));
	}
}

void ACataclysmDungeonGameMode::SayToThePlayer(const FString& Line) const
{
	UE_LOG(LogCataclysm, Log, TEXT("%s"), *Line);
	if (ACataclysmPlayerCharacter* Player =
			const_cast<ACataclysmPlayerCharacter*>(Cast<ACataclysmPlayerCharacter>(TreeOnTheFloorPlayerIn(GetWorld()))))
	{
		Player->PostNotice(Line);
	}
}

// ==========================================================================
// What a boss pays: The High Roller and The Collector's Decree
// ==========================================================================

ACataclysmDungeonGameMode::FBossPay ACataclysmDungeonGameMode::BossPayOf(ACataclysmEnemyCharacter& Enemy)
{
	FBossPay Pay;
	if (Enemy.BossPayDrawn.IsSet())
	{
		Pay.Times = Enemy.BossPayDrawn->X;
		Pay.ItemsTimes = Enemy.BossPayDrawn->Y;
		return Pay;
	}
	const FCataclysmEmpireTreePlayerBonuses Tree = EmpireTreeOnThisFloor();

	// THE DECREE'S: "its last boss". Every boss its last floor ends with is one of these three, whichever it has.
	if (Tree.LastBossItemsTimes > 1 && IsOnTheLastFloor()
		&& (&Enemy == FloorBoss.Get() || &Enemy == CataclysmBoss.Get() || &Enemy == RiftBossNow()))
	{
		Pay.ItemsTimes = Tree.LastBossItemsTimes;
	}

	// THE HIGH ROLLER'S, for the rank Boss alone.
	if (Tree.bBossDropsGambled && Enemy.RarityStep == UCataclysmDropSpawner::FirstBossRarityStep && CurrentFloor)
	{
		const int32 Floor = TreeOnTheFloorSeed(*CurrentFloor, HighRollerSalt, FloorNumber);
		FRandomStream Stream(CataclysmSeedMix::Mix(Floor, HighRollerSalt, BossesDrawnThisFloor++));
		const bool bNothing = Stream.RandRange(1, UCataclysmEmpireTree::HighRollerOneIn) == 1;
		Pay.Times = bNothing ? 0 : UCataclysmEmpireTree::HighRollerTimes;
		SayToThePlayer(bNothing ? TEXT("The High Roller: this boss drops nothing")
								: TEXT("The High Roller: this boss drops twice as much"));
	}
	Enemy.BossPayDrawn = FIntPoint(Pay.Times, Pay.ItemsTimes);
	return Pay;
}

ACataclysmDungeonGameMode::FBossPay ACataclysmDungeonGameMode::BossPayIn(UWorld* World, ACataclysmEnemyCharacter& Enemy)
{
	ACataclysmDungeonGameMode* Mode = InWorld(World);
	return Mode ? Mode->BossPayOf(Enemy) : FBossPay();
}

// ==========================================================================
// Marked Prey
// ==========================================================================

void ACataclysmDungeonGameMode::ChooseTheMarkedPrey()
{
	// NONE IN A BOSS'S ARENA OR A HORDE'S, as ordered. A floor of Heralds alone, the dark one, has nobody to mark either.
	if (EmpireTreeOnThisFloor().MarkedPreyItems <= 0 || !CurrentFloor || FloorBrief.bArena || FloorBrief.bOneWave
		|| FloorBrief.bWaveWalksIn)
	{
		return;
	}

	// A LEGENDARY WHEN THE FLOOR HAS ONE, AN ELITE WHEN IT HAS NOT, ELSE A COMMON. Which of them, from the floor's seed.
	TArray<int32> Candidates;
	for (int32 Rung = MarkedPreyRung; Rung >= 0 && Candidates.IsEmpty(); --Rung)
	{
		for (int32 Index = 0; Index < FloorEnemies.Num(); ++Index)
		{
			const ACataclysmEnemyCharacter* Enemy = FloorEnemies[Index];
			if (IsValid(Enemy) && Enemy->RarityStep == Rung && IsOneOfTheFloorsOwnStanding(FloorEnemies[Index])
				&& Enemy->PaysForItsDeath() && !Enemy->IsAnIllusion() && MayHoldAPart(Enemy))
			{
				Candidates.Add(Index);
			}
		}
	}
	if (Candidates.IsEmpty())
	{
		return;
	}
	FRandomStream Stream(FCataclysmFloorGenerator::SeedForFloor(CurrentFloor->GetPlan().Seed, MarkedPreySalt));
	const int32 Chosen = Candidates[Stream.RandRange(0, Candidates.Num() - 1)];
	ACataclysmEnemyCharacter* Prey = FloorEnemies[Chosen];
	if (Prey->RarityStep < MarkedPreyRung)
	{
		// AT THAT RANK'S STRENGTH AND WITH ITS MODIFIERS, from the floor, and stood again on the ground at its new size.
		const UCapsuleComponent* Capsule = Prey->GetCapsuleComponent();
		const float Was = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.0f;
		RaiseAtItsNewRungsStrength(Prey, MarkedPreyRung);
		Prey->DrawModifiersForRarity(ModifierSeedForPlacement(Chosen, MarkedPreyModifiersSalt));
		const float Grown = Capsule ? Capsule->GetScaledCapsuleHalfHeight() - Was : 0.0f;
		Prey->SetActorLocation(Prey->GetActorLocation() + FVector(0.0f, 0.0f, Grown));
	}
	Prey->bIsMarkedPrey = true;
	UE_LOG(LogCataclysm, Log, TEXT("Marked Prey: %s on floor %d"), *Prey->GetName(), FloorNumber);
}

ACataclysmEnemyCharacter* ACataclysmDungeonGameMode::MarkedPreyNow() const
{
	for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : FloorEnemies)
	{
		if (IsValid(Enemy) && Enemy->bIsMarkedPrey && !UCataclysmSkillEffects::IsDead(Enemy))
		{
			return Enemy.Get();
		}
	}
	return nullptr;
}

int32 ACataclysmDungeonGameMode::DropTheMarkedPreysItemsIn(UWorld* World, const ACataclysmEnemyCharacter& Enemy,
														   float MagicFind, float LootQuantity)
{
	const ACataclysmDungeonGameMode* Mode = Enemy.bIsMarkedPrey ? InWorld(World) : nullptr;
	const int32 Items = Mode ? Mode->EmpireTreeOnThisFloor().MarkedPreyItems : 0;
	if (Items <= 0 || !Mode->CurrentFloor)
	{
		return 0;
	}
	FRandomStream Stream(
		FCataclysmFloorGenerator::SeedForFloor(Mode->CurrentFloor->GetPlan().Seed, MarkedPreyDropsSalt));
	return UCataclysmDropSpawner::SpawnDropsFor(World, Enemy.RarityStep, MagicFind, LootQuantity, Enemy.GetActorLocation(),
												Stream, /*bMarked=*/false, /*bInfested=*/false, /*GearCountGiven=*/Items,
												/*MaterialCountGiven=*/0);
}

// ==========================================================================
// Clean Sweep
// ==========================================================================

TArray<const ACataclysmEnemyCharacter*> ACataclysmDungeonGameMode::FloorEnemiesStanding() const
{
	TArray<const ACataclysmEnemyCharacter*> Standing;
	for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : FloorEnemies)
	{
		if (IsOneOfTheFloorsOwnStanding(Enemy.Get()))
		{
			Standing.Add(Enemy.Get());
		}
	}
	return Standing;
}

void ACataclysmDungeonGameMode::StepCleanSweep()
{
	// SHOWN FROM THE SHARE ON, and not taken away again when one of the dead rises or a rule sends more.
	if (CleanSweepShareHere <= 0.0f || bCleanSweepShowsTheRest || CleanSweepStartedWith <= 0)
	{
		return;
	}
	const int32 Left = LivingFloorEnemies() + WaveStillToArrive.Num();
	bCleanSweepShowsTheRest = static_cast<float>(Left)
		<= (1.0f - CleanSweepShareHere) * static_cast<float>(CleanSweepStartedWith) + KINDA_SMALL_NUMBER;
}

void ACataclysmDungeonGameMode::PayTheCleanSweep(int32 LeftStanding)
{
	// ONLY WHEN NONE IS LEFT: a Horde's wave is counted cleared with some of it standing, when the next one is called. ONCE
	// A FLOOR, a loaded one included (`bCleanSweepPaid` is saved), and nothing on a floor that held nobody.
	if (CleanSweepShareHere <= 0.0f || bCleanSweepPaid || LeftStanding > 0 || CleanSweepStartedWith <= 0 || !CurrentFloor)
	{
		return;
	}
	bCleanSweepPaid = true;
	const APawn* Player = TreeOnTheFloorPlayerIn(GetWorld());
	const FVector At = LastFloorDeathAt.IsSet() ? LastFloorDeathAt.GetValue()
					   : Player					? Player->GetActorLocation()
												: CurrentFloor->EntranceWorld();
	float MagicFind = 0.0f;
	float LootQuantity = 0.0f;
	UCataclysmDropSpawner::PlayerLootStats(GetWorld(), MagicFind, LootQuantity);
	FRandomStream Stream(TreeOnTheFloorSeed(*CurrentFloor, CleanSweepSalt, FloorNumber));
	const int32 Dropped = UCataclysmDropSpawner::SpawnDropsFor(
		GetWorld(), /*EnemyRarityStep=*/0, MagicFind, LootQuantity, At, Stream, /*bMarked=*/false, /*bInfested=*/false,
		/*GearCountGiven=*/1, /*MaterialCountGiven=*/0, /*LowTierMaterialExtraChance=*/0.0f, ECataclysmRarity::Superb);
	if (Dropped > 0)
	{
		SayToThePlayer(TEXT("Clean Sweep: one item of Superb quality or better"));
	}
}

// ==========================================================================
// Double Time
// ==========================================================================

bool ACataclysmDungeonGameMode::CountAQuickFloor()
{
	// A FLOOR ONE WALKS AND LEAVES. A Horde's arena and a boss's are not, and a practice has no dungeon of the empire.
	if (EmpireTreeOnThisFloor().LootQuantityPerQuickFloor <= 0.0f || FloorBrief.bArena || FloorBrief.bOneWave
		|| FloorBrief.bWaveWalksIn || SecondsOnThisFloor() > UCataclysmEmpireTree::DoubleTimeSeconds)
	{
		return false;
	}
	++QuickFloors;
	return true;
}

void ACataclysmDungeonGameMode::SayTheQuickFloors() const
{
	SayToThePlayer(FString::Printf(
		TEXT("Double Time: +%.0f%% Loot Quantity in this dungeon"),
		UCataclysmEmpireTree::DoubleTimeFor(EmpireTreePlayerBonusesHere(), EmpireTreeDungeonStateHere())));
}

// ==========================================================================
// Endless Ranks
// ==========================================================================

bool ACataclysmDungeonGameMode::RisesAgain(const FCataclysmDeathNotice& Notice)
{
	ACataclysmEnemyCharacter* Fallen = Cast<ACataclysmEnemyCharacter>(Notice.Victim);
	if (!IsValid(Fallen))
	{
		return false;
	}
	if (Fallen->RisesByEndlessRanks.IsSet())
	{
		return Fallen->RisesByEndlessRanks.GetValue();
	}
	const UCataclysmEmpireRun* Run = EmpireRun();
	const APawn* Player = TreeOnTheFloorPlayerIn(GetWorld());
	const float Chance = Run ? UCataclysmEmpireTree::RisesAgainChanceFor(EmpireTreeOnThisFloor(), Run->ActiveCataclysms.Num())
							 : 0.0f;
	bool bRises = false;
	if (Chance > 0.0f && Player && CurrentFloor && CurrentFloor->IsBuilt() && UCataclysmTeams::IsOwnedBy(Notice.Killer, Player)
		&& !Notice.bByAnAreaSkillShareOnAnAlly && Fallen->PaysForItsDeath() && !Fallen->IsAnIllusion()
		&& Fallen->RarityStep < UCataclysmDropSpawner::FirstBossRarityStep && !Fallen->bRoseOneRankHigher
		&& !Fallen->bRaisedByARule && !CreaturesRaisedByARule.Contains(Fallen) && FloorEnemies.Contains(Fallen)
		&& MayHoldAPart(Fallen) && KindOfCreature(Fallen) != ECataclysmDungeonCreature::Count)
	{
		const int32 Floor = TreeOnTheFloorSeed(*CurrentFloor, EndlessRanksSalt, FloorNumber);
		bRises = FRandomStream(CataclysmSeedMix::Mix(Floor, EndlessRanksSalt, EndlessRanksAsked++)).FRand() < Chance;
	}
	Fallen->RisesByEndlessRanks = bRises;
	return bRises;
}

bool ACataclysmDungeonGameMode::RisesAgainIn(UWorld* World, const FCataclysmDeathNotice& Notice)
{
	ACataclysmDungeonGameMode* Mode = InWorld(World);
	return Mode && Mode->RisesAgain(Notice);
}

void ACataclysmDungeonGameMode::NoteDeathForEndlessRanks(const FCataclysmDeathNotice& Notice)
{
	ACataclysmEnemyCharacter* Fallen = Cast<ACataclysmEnemyCharacter>(Notice.Victim);
	if (Fallen && FloorEnemies.Contains(Fallen) && !Fallen->bRaisedByARule)
	{
		LastFloorDeathAt = Notice.Location; // Where Clean Sweep drops its item, when this was the last.
	}
	UWorld* World = GetWorld();
	if (!Fallen || !World || !RisesAgain(Notice))
	{
		return;
	}
	FEndlessRiser& Riser = EndlessRisers.AddDefaulted_GetRef();
	Riser.Id = ++EndlessRisersNamed;
	Riser.Fallen = Fallen;
	Riser.Kind = KindOfCreature(Fallen);
	// ONE RANK HIGHER, and a Herald a Herald: no enemy becomes a boss by it.
	Riser.Rung = FMath::Min(Fallen->RarityStep + 1, UCataclysmDropSpawner::FirstBossRarityStep - 1);
	Riser.Where = Fallen->GetActorLocation();
	Riser.Yaw = Fallen->GetActorRotation().Yaw;
	Riser.FloorSection = Fallen->FloorSection;
	Riser.SightRadiusMultiplier = Fallen->SightRadiusMultiplier;
	Riser.bFromAHollowsWave = Fallen->bFromAHollowsWave;

	// IT LIES, THEN ITS BODY GETS UP AND GROWS, THEN THE ENEMY ITSELF STANDS IN ITS PLACE. Its fall is over first: how long
	// that lasts is known once its death has been, so it is asked when it is about to get up.
	const int32 Id = Riser.Id;
	Fallen->KeepTheBodyFor(LiesBeforeItRisesSeconds + GetsUpSeconds + 1.0f);
	FTimerHandle Lies;
	World->GetTimerManager().SetTimer(Lies, FTimerDelegate::CreateWeakLambda(this, [this, Id]() { BeginToGetUp(Id, true); }),
									  LiesBeforeItRisesSeconds, /*bLoop=*/false);
}

int32 ACataclysmDungeonGameMode::WaitingToRiseInTheWave() const
{
	int32 Waiting = 0;
	for (const FEndlessRiser& Riser : EndlessRisers)
	{
		// ITS BODY LIES THERE UNTIL IT STANDS, so the list still holds it, unless the next wave has begun another list.
		const ACataclysmEnemyCharacter* Fallen = Riser.Fallen.Get();
		Waiting += Fallen && CurrentWave.Contains(Fallen) ? 1 : 0;
	}
	return Waiting;
}

void ACataclysmDungeonGameMode::BeginToGetUp(int32 Id, bool bMayWait)
{
	const FEndlessRiser* Riser = EndlessRisers.FindByPredicate([Id](const FEndlessRiser& One) { return One.Id == Id; });
	UWorld* World = GetWorld();
	if (!Riser || !World)
	{
		return; // THE FLOOR IT LAY ON IS GONE.
	}
	float Seconds = 0.0f;
	if (ACataclysmEnemyCharacter* Fallen = Riser->Fallen.Get())
	{
		const float StillFalling = Fallen->FallSeconds() - LiesBeforeItRisesSeconds;
		if (bMayWait && StillFalling > 0.0f)
		{
			Fallen->KeepTheBodyFor(StillFalling + GetsUpSeconds + 1.0f);
			FTimerHandle Falls;
			World->GetTimerManager().SetTimer(
				Falls, FTimerDelegate::CreateWeakLambda(this, [this, Id]() { BeginToGetUp(Id, false); }), StillFalling,
				/*bLoop=*/false);
			return;
		}
		Fallen->KeepTheBodyFor(GetsUpSeconds + 1.0f);
		Fallen->GetUpAgain(GetsUpSeconds, Riser->Rung);
		Seconds = GetsUpSeconds;
	}
	if (Seconds <= 0.0f)
	{
		StandItUp(Id);
		return;
	}
	FTimerHandle Rises;
	World->GetTimerManager().SetTimer(Rises, FTimerDelegate::CreateWeakLambda(this, [this, Id]() { StandItUp(Id); }), Seconds,
									  /*bLoop=*/false);
}

void ACataclysmDungeonGameMode::StandItUp(int32 Id)
{
	const int32 Index = EndlessRisers.IndexOfByPredicate([Id](const FEndlessRiser& One) { return One.Id == Id; });
	if (Index == INDEX_NONE || !CurrentFloor || !CurrentFloor->IsBuilt())
	{
		return;
	}
	const FEndlessRiser Riser = EndlessRisers[Index];
	EndlessRisers.RemoveAt(Index);

	FCataclysmEnemyPlacement Placement;
	Placement.Cell = CurrentFloor->CellOfWorld(Riser.Where);
	Placement.Creature = Riser.Kind;
	ACataclysmEnemyCharacter* Risen = SpawnPlacedCreature(Placement, Riser.SightRadiusMultiplier, /*FixedRung=*/Riser.Rung);
	if (!Risen)
	{
		return;
	}
	// EXACTLY WHERE THE BODY LAY AND AS IT LAY, and not on the middle of its cell facing the entrance.
	Risen->SetActorLocationAndRotation(FVector(Riser.Where.X, Riser.Where.Y, Risen->GetActorLocation().Z),
									   FRotator(0.0, Riser.Yaw, 0.0));
	Risen->SetIsAnIllusion(false); // No real enemy rises as one of Illusory Enemies' illusions, which drawing it may have made it.
	Risen->bRoseOneRankHigher = true;
	Risen->FloorSection = Riser.FloorSection;
	Risen->bFromAHollowsWave = Riser.bFromAHollowsWave;
	FloorEnemies.Add(Risen);
	if (ACataclysmEnemyCharacter* Fallen = Riser.Fallen.Get())
	{
		if (CurrentWave.Contains(Fallen))
		{
			CurrentWave.Add(Risen); // One of the same wave, which is not cleared while it stands.
		}
		ACataclysmEnemyController::TellOfItsMakersNotice(Fallen, Risen);
		Fallen->Destroy();
	}
	UE_LOG(LogCataclysm, Log, TEXT("Endless Ranks: %s rose again at rank %d on floor %d"), *Risen->GetName(),
		   Risen->RarityStep, FloorNumber);
}

int32 ACataclysmDungeonGameMode::StandTheWaitingUpForTests()
{
	const TArray<FEndlessRiser> Waiting = EndlessRisers;
	for (const FEndlessRiser& Riser : Waiting)
	{
		StandItUp(Riser.Id);
	}
	return Waiting.Num();
}
