// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmRiftAltarCharacter.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Components/DecalComponent.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmDungeonModifierTable.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmHollowSeals.h"
#include "Dungeon/CataclysmVoidFloorLooks.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmFloorMap.h"
#include "Interface/CataclysmFloorModifierPanelLayout.h"
#include "Items/CataclysmDroppedItem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Void's Quest dungeon, the Hollow, as four floors with two seals each, on the floor. 2026-12-23. The empire's half is in
 * `Cataclysm.EmpireRun.` and `Cataclysm.Surge.`, the conversion of a saved one in `Cataclysm.SaveLoad.`.
 *
 * THE OWNER'S WORDS OF 2026-12-23 on the seals are quoted on `FCataclysmHollowSeal`.
 *
 * EVERY FIXTURE: a run of tier 1 after one day; its first dungeon that is not a Cow Level rewritten into a Quest dungeon of
 * four floors with no modifiers, of the Void and the sub-type Hollow, or of Demonic and Elite; `EnemyScale` 0, so that a
 * floor holds its boss and nothing else and no wave brings anybody, or 1 where a test is about the waves; a possessed player
 * with no gear, put where a test says by `SetActorLocation`.
 * NOT TESTED HERE: a player walking there by themself, and how anything looks.
 */
namespace CataclysmHollowTest
{
	/** The world every test of a floor starts from. `Usable` is false, with the reason said, when it could not be made. */
	struct FHollowScene
	{
		FHollowScene(FAutomationTestBase& Test, ECataclysmType Sender, ECataclysmDungeonSubType SubType,
					 const TArray<FName>& Modifiers = {}, float EnemyScale = 0.0f, bool bHearsDeaths = false)
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!Test.TestNotNull(TEXT("set-up: a test world"), World))
			{
				return;
			}
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
			Run = NewObject<UCataclysmEmpireRun>();
			if (!Test.TestTrue(TEXT("set-up: a player, a game mode and a run"),
							   State && Controller && Player && Mode && Run))
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten;
			Run->Begin(1);
			Run->AdvanceDay();
			Mode->SetEmpireRunForTests(Run);
			Mode->EnemyScale = EnemyScale;
			if (bHearsDeaths)
			{
				// A GAME MODE IS TOLD OF A DEATH ONLY ONCE ITS PLAY HAS STARTED, as the game starts it.
				Mode->StartPlay();
			}

			FCataclysmDungeon* Dungeon = Run->Dungeons.FindByPredicate([](const FCataclysmDungeon& One)
			{
				return One.SubType != ECataclysmDungeonSubType::CowLevel;
			});
			if (!Test.TestNotNull(TEXT("set-up: a dungeon to walk"), Dungeon))
			{
				return;
			}
			Dungeon->Floors = 4;
			Dungeon->Type = ECataclysmDungeonType::Quest;
			Dungeon->Cataclysm = Sender;
			Dungeon->SubType = SubType;
			Dungeon->Modifiers = Modifiers;
			Dungeon->ModifierScore = 0.0f;
			DungeonId = Dungeon->DungeonId;
			CityId = Dungeon->CityId;
			bUsable = Test.TestTrue(TEXT("set-up: the dungeon was entered"), Mode->EnterEmpireDungeon(DungeonId));
		}

		~FHollowScene()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		/** One beat of the floor's rules, `Mode->SecondsBetweenWaveChecks` long, or `Seconds` of them. */
		void Beat(float Seconds = ACataclysmDungeonGameMode::SecondsBetweenWaveChecks) const
		{
			// NEVER LONGER THAN A BEAT MAY COVER (`LongestBeatSeconds`), or the rest of the time would be dropped.
			for (float Left = Seconds; Left > UE_KINDA_SMALL_NUMBER;)
			{
				const float Step = FMath::Min(Left, ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
				Mode->Tick(Step);
				Left -= Step;
			}
		}

		/** The player's middle over a place on the floor, at the height they stand at. */
		void StandAt(const FVector& Where) const
		{
			Player->SetActorLocation(FVector(Where.X, Where.Y, Where.Z + 90.0));
		}

		/** A place on the floor out of every light and off every seal. The entrance: none is near it. */
		FVector Dark() const { return Mode->CurrentFloor->EntranceWorld(); }

		FVector Seal(int32 Index) const { return Mode->CurrentFloor->WorldOfCell(Mode->HollowSealsNow()[Index].Cell); }
		const FCataclysmHollowSeal& Rules(int32 Index) const { return Mode->HollowSealsNow()[Index].Rules; }

		/** The creatures of the seals' waves that are alive. */
		TArray<ACataclysmEnemyCharacter*> OfTheWaves() const
		{
			TArray<ACataclysmEnemyCharacter*> Alive;
			for (const TObjectPtr<ACataclysmEnemyCharacter>& One : Mode->FloorEnemies)
			{
				if (IsValid(One) && One->bFromAHollowsWave && !UCataclysmSkillEffects::IsDead(One))
				{
					Alive.Add(One);
				}
			}
			return Alive;
		}

		/** All of them gone, unpaid: this world has no beat in which the dead leave it. */
		void ClearTheWaves() const
		{
			for (ACataclysmEnemyCharacter* One : OfTheWaves())
			{
				Mode->FloorEnemies.Remove(One);
				One->Destroy();
			}
		}

		/** Two voidlings beside the player, who cling on the next beat. */
		int32 LetTwoCling() const
		{
			for (const double Beside : {-100.0, 100.0})
			{
				if (ACataclysmEnemyCharacter* One = Mode->RaiseAVoidling(Player->GetActorLocation()))
				{
					One->SetActorLocation(Player->GetActorLocation() + FVector(Beside, 0.0, 0.0));
				}
			}
			Beat();
			return Mode->VoidParasiteStacksHeld();
		}

		/** The player stands on a seal until it is shut. */
		void ShutTheSeal(int32 Index) const
		{
			for (int32 Beats = 0; !Rules(Index).IsShut() && Beats < 1000; ++Beats)
			{
				StandAt(Seal(Index));
				Beat();
			}
		}

		void ShutEverySeal() const
		{
			for (int32 Index = 0; Index < Mode->HollowSealsNow().Num(); ++Index)
			{
				ShutTheSeal(Index);
			}
		}

		const FCataclysmDungeon* Dungeon() const { return Run->FindDungeon(DungeonId); }
		int32 Stacks() const { return Run->Map->Find(CityId)->VoidStacks; }

		int32 Voidlings() const
		{
			int32 Count = 0;
			for (TActorIterator<ACataclysmVoidlingCharacter> It(World); It; ++It)
			{
				Count += IsValid(*It) && !UCataclysmSkillEffects::IsDead(*It) ? 1 : 0;
			}
			return Count;
		}

		/** The items a finished floor or a placed boss drops, which alone are marked so. */
		TArray<ACataclysmDroppedItem*> SureItems() const
		{
			TArray<ACataclysmDroppedItem*> Items;
			for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
			{
				if (IsValid(*It) && It->bAPlacedBossesGuaranteedItem)
				{
					Items.Add(*It);
				}
			}
			return Items;
		}

		/** One blow by the player that is sure to kill. */
		bool Fell(FAutomationTestBase& Test, ACataclysmEnemyCharacter* Victim, const TCHAR* What) const
		{
			if (!Test.TestNotNull(FString::Printf(TEXT("set-up: %s stands"), What), Victim))
			{
				return false;
			}
			if (!Victim->IsA<ACataclysmRiftAltarCharacter>())
			{
				Victim->ModifierRows.Reset();
				Victim->ApplyStartingAttributes();
			}
			if (UAbilitySystemComponent* Abilities = Victim->GetAbilitySystemComponent())
			{
				Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
				Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
				Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetRetaliationAttribute(), 0.0f);
				Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
				Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
			}
			UCataclysmSkillEffects::ApplyHit(Player, Victim, 100000.0f);
			return Test.TestTrue(FString::Printf(TEXT("set-up: the player felled %s"), What),
								 UCataclysmSkillEffects::IsDead(Victim));
		}

		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		UCataclysmEmpireRun* Run = nullptr;
		int32 DungeonId = INDEX_NONE;
		int32 CityId = INDEX_NONE;
		bool bUsable = false;
	};

	struct FAHollow : FHollowScene
	{
		explicit FAHollow(FAutomationTestBase& Test, const TArray<FName>& Modifiers = {}, float EnemyScale = 0.0f)
			: FHollowScene(Test, ECataclysmType::Void, ECataclysmDungeonSubType::Hollow, Modifiers, EnemyScale)
		{
			bUsable = bUsable && Test.TestEqual(TEXT("set-up: the floor has two seals"), Mode->HollowSealsNow().Num(), 2);
		}
	};
}

// ---------------------------------------------------------------------------
// The rules without a world
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHollowSealRulesTest,
	"Cataclysm.Hollow.ASealFillsWhileHeldAndDrainsAsFastAndEachWaveComesOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHollowSealRulesTest::RunTest(const FString& Parameters)
{
	constexpr float Step = 0.25f;
	FCataclysmHollowSeal Seal;
	TArray<float> WavesAt;
	int32 Voidlings = 0;
	int32 Shut = 0;
	bool bCreaturesLeft = false;
	int32 Standing = 0;
	const auto Go = [&](bool bOn, float Seconds)
	{
		for (float Past = 0.0f; Past < Seconds; Past += Step)
		{
			const FCataclysmHollowSeal::FAsked Asked = Seal.Step(bOn, Step, bCreaturesLeft, Standing);
			for (int32 Wave = 0; Wave < Asked.WavesCalled; ++Wave)
			{
				WavesAt.Add(Seal.SecondsHeld());
			}
			Voidlings += Asked.bVoidling ? 1 : 0;
			Shut += Asked.bShutNow ? 1 : 0;
		}
	};

	Go(false, 100.0f);
	TestTrue(TEXT("with nobody on it nothing happens, and it is not under nought"),
			 Seal.SecondsHeld() == 0.0f && WavesAt.IsEmpty() && Voidlings == 0);
	// THE OWNER, 2026-12-27: 90 seconds, three waves, "the third wave will happen at the end". So one after each 30 seconds.
	TestEqual(TEXT("**A SEAL IS HELD FOR 90 SECONDS**"), FCataclysmHollowSeal::FullHoldSeconds, 90.0f);
	TestEqual(TEXT("**AND HAS THREE WAVES**"), FCataclysmHollowSeal::WavesASeal, 3);
	Go(true, Step);
	TestTrue(TEXT("**NO WAVE COMES AS IT IS STEPPED ON**"), WavesAt.IsEmpty() && Seal.Called() == 0);
	Go(true, 30.0f - 2.0f * Step);
	TestTrue(TEXT("nor a quarter of a second short of 30"), WavesAt.IsEmpty() && Seal.SecondsHeld() == 29.75f);
	Go(true, 5.0f + Step);
	TestEqual(TEXT("35 seconds on it are 35 seconds"), Seal.SecondsHeld(), 35.0f);
	TestEqual(TEXT("**the first wave has come**"), WavesAt.Num(), 1);
	TestEqual(TEXT("at 30 seconds"), WavesAt.Last(), 30.0f);
	TestEqual(TEXT("of 30"), Seal.Called(), 30);
	TestEqual(TEXT("with no creature left, a voidling every second before and between the waves"), Voidlings, 29 + 5);

	// NO VOIDLING WHILE A CREATURE OF A WAVE LIVES, AND NONE OVER THE MOST.
	bCreaturesLeft = true;
	Go(true, 5.0f);
	TestEqual(TEXT("**none while a creature of a wave is left**"), Voidlings, 34);
	bCreaturesLeft = false;
	Standing = FCataclysmHollowSeal::VoidlingsAtMost;
	Go(true, 5.0f);
	TestEqual(TEXT("**none while ten are there**"), Voidlings, 34);
	Standing = 0;

	Go(false, 4.0f);
	TestEqual(TEXT("**4 seconds off it take 4 away**"), Seal.SecondsHeld(), 41.0f);
	Go(false, 200.0f);
	TestEqual(TEXT("**and never under nought**"), Seal.SecondsHeld(), 0.0f);
	TestEqual(TEXT("off it no voidlings are sent"), Voidlings, 34);

	Go(true, 59.75f);
	TestEqual(TEXT("**held again from nought past its mark, the first wave does not come again**"), WavesAt.Num(), 1);
	Go(true, Step);
	TestEqual(TEXT("the second"), WavesAt.Num(), 2);
	TestEqual(TEXT("at 60"), WavesAt.Last(), 60.0f);
	TestEqual(TEXT("and is 40 more"), Seal.Called(), 70);
	Go(true, 29.75f);
	TestTrue(TEXT("a quarter of a second short of 90 it is open and its last wave has not come"),
			 !Seal.IsShut() && WavesAt.Num() == 2);
	Go(true, Step);
	TestTrue(TEXT("**AT 90 SECONDS IT SHUTS**, though they are not dead"), Seal.IsShut() && Shut == 1);
	TestEqual(TEXT("**AND THE THIRD WAVE COMES AS IT SHUTS**"), WavesAt.Num(), 3);
	TestEqual(TEXT("at 90"), WavesAt.Last(), 90.0f);
	TestEqual(TEXT("120 altogether"), Seal.Called(), 120);
	Go(false, 100.0f);
	TestTrue(TEXT("and stays shut, saying so once"), Seal.IsShut() && Seal.Progress() == 1.0f && Shut == 1);
	TestEqual(TEXT("and no wave comes of a shut seal"), WavesAt.Num(), 3);

	// TWO MARKS PASSED IN ONE STEP, AND ALL OF IT IN ONE.
	FCataclysmHollowSeal Jumped;
	TestEqual(TEXT("**a step over two marks calls both waves**"), Jumped.Step(true, 61.0f, false, 0).WavesCalled, 2);
	TestEqual(TEXT("and the next calls none again"), Jumped.Step(true, 1.0f, false, 0).WavesCalled, 0);
	FCataclysmHollowSeal AtOnce;
	const FCataclysmHollowSeal::FAsked Whole = AtOnce.Step(true, 500.0f, false, 0);
	TestTrue(TEXT("a step over the whole hold calls all three and shuts it"), Whole.WavesCalled == 3 && Whole.bShutNow);

	// WHAT A SAVE PUTS BACK IS HELD TO WHAT IS POSSIBLE.
	FCataclysmHollowSeal Loaded;
	Loaded.Restore(-5.0f, 9, 5000, false);
	TestTrue(TEXT("a save's impossible numbers are held to the possible"),
			 Loaded.SecondsHeld() == 0.0f && Loaded.WavesCome() == 3 && Loaded.Taken() == 120 && !Loaded.IsShut());

	// A SAVE FROM WHEN A SEAL WAS HELD FOR 120 SECONDS AND HAD FOUR WAVES: 100 seconds held, all four come and risen.
	FCataclysmHollowSeal Older;
	Older.Restore(100.0f, 4, 140, false);
	TestTrue(TEXT("**an older save's seal that was held past 90 seconds is full, open, and owes no wave**"),
			 Older.SecondsHeld() == 90.0f && Older.WavesCome() == 3 && Older.Waiting() == 0 && !Older.IsShut());
	const FCataclysmHollowSeal::FAsked Next = Older.Step(true, Step, false, 0);
	TestTrue(TEXT("and shuts as it is next stood on, calling none"), Next.bShutNow && Next.WavesCalled == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHollowQueueTest,
	"Cataclysm.Hollow.NeverMoreThanSixtyOfTheWavesAreThereAndNoneIsLost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHollowQueueTest::RunTest(const FString& Parameters)
{
	using FSeal = FCataclysmHollowSeal;
	constexpr float Step = 0.25f;

	// ONE WAVE: a turn is one from each crack, five turns within two seconds.
	FSeal First;
	TestEqual(TEXT("set-up: 30 seconds on it call its first wave"), First.Step(true, 30.0f, false, 0).WavesCalled, 1);
	TArray<int32> Turns;
	for (float Past = 0.0f; Past <= 2.0f; Past += Step)
	{
		if (const int32 Now = First.TakeNext(Step, FSeal::MostAlive).Num())
		{
			Turns.Add(Now);
		}
	}
	TestTrue(TEXT("the first wave comes six at a time out of its six cracks, within two seconds"),
			 Turns == TArray<int32>({6, 6, 6, 6, 6}));

	// ALL THREE WAVES AND NOBODY DIES: 60 come and 60 wait. THEN ONE DIES EVERY BEAT.
	FSeal Seal;
	Seal.Restore(89.0f, 3, 0, false);
	TArray<int32> Came;
	int32 Alive = 0;
	int32 Most = 0;
	const auto Beats = [&](int32 Count, bool bOneDies)
	{
		for (int32 Beat = 0; Beat < Count; ++Beat)
		{
			Alive -= bOneDies && Alive > 0 ? 1 : 0;
			const TArray<int32> Now = Seal.TakeNext(Step, FSeal::MostAlive - Alive);
			Came.Append(Now);
			Alive += Now.Num();
			Most = FMath::Max(Most, Alive);
		}
	};
	Beats(200, false);
	TestEqual(TEXT("**with nobody dead 60 are there**"), Alive, 60);
	TestEqual(TEXT("and 60 wait below"), Seal.Waiting(), 60);
	// THE SEAL SHUT IN THE MEANTIME, which keeps none of them back.
	TestTrue(TEXT("set-up: it shuts"), Seal.Step(true, 2.0f, true, 0).bShutNow);
	Beats(400, true);
	TestEqual(TEXT("**never more than 60**"), Most, 60);
	TArray<int32> Every;
	for (int32 Place = 0; Place < FSeal::CreaturesASeal(); ++Place)
	{
		Every.Add(Place);
	}
	TestTrue(TEXT("**every one of the 120 came, once and in order**"), Came == Every && Every.Num() == 120);

	// THE TABLE'S HERALDS AND ITS BOSS.
	const auto Count = [](const TArray<int32>& Rungs, int32 Rung)
	{
		return Rungs.FilterByPredicate([Rung](int32 One) { return One == Rung; }).Num();
	};
	for (int32 Wave = 0; Wave < FSeal::WavesASeal; ++Wave)
	{
		TArray<int32> Rungs;
		TArray<bool> bIsAVoidling;
		Rungs.Init(0, FSeal::TheWaves[Wave].Creatures);
		bIsAVoidling.Init(false, Rungs.Num());
		bIsAVoidling[0] = true;
		Rungs[0] = 2;
		FSeal::RaiseToTheTable(Wave, Rungs, bIsAVoidling);
		TestEqual(FString::Printf(TEXT("wave %d of Commons gets its Heralds"), Wave + 1), Count(Rungs, 3),
				  FSeal::TheWaves[Wave].LeastHeralds);
		TestEqual(FString::Printf(TEXT("wave %d gets its Bosses"), Wave + 1), Count(Rungs, 4), FSeal::TheWaves[Wave].Bosses);
		TestEqual(TEXT("and no voidling is raised while there is another"), Rungs[0], 2);
	}
	TArray<int32> Rich = {3, 3, 3, 3, 3, 3};
	Rich.SetNumZeroed(50);
	TArray<bool> bNone;
	bNone.Init(false, 50);
	FSeal::RaiseToTheTable(FSeal::WavesASeal - 1, Rich, bNone);
	TestTrue(TEXT("a wave that drew six Heralds keeps five and one is its Boss"), Count(Rich, 3) == 5 && Count(Rich, 4) == 1);
	return true;
}

/**
 * The seals' places on 200 floors of each ordinary kind, and where a wave's cracks open round each. The lights are three cells
 * drawn here, eight cells apart where that can be: in play Eternal Chorus's picker places them. Prints "HOLLOW SEALS": how often
 * the ordered distance and the ordered room held, and the walk between two seals. THE TIMES ARE WALKING ALONE, along cells'
 * sides, at the speed of a character with no gear.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHollowPlacesTest,
	"Cataclysm.Hollow.TheSealsLieApartWithRoomRoundThemAndCracksOpenOnAllSidesOnEveryKindOfFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHollowPlacesTest::RunTest(const FString& Parameters)
{
	using FSeal = FCataclysmHollowSeal;
	const double MetresACell = FCataclysmFloorGenerator::CellSizeCm / 100.0;
	const double Speed = ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond / 100.0;
	for (const TPair<ECataclysmFloorLayout, const TCHAR*>& Kind :
		 {TPair<ECataclysmFloorLayout, const TCHAR*>(ECataclysmFloorLayout::Halls, TEXT("Halls")),
		  TPair<ECataclysmFloorLayout, const TCHAR*>(ECataclysmFloorLayout::Caverns, TEXT("Caverns"))})
	{
		TArray<int32> Walks;
		int32 Missing = 0;
		int32 Wrong = 0;
		int32 AsOrdered = 0;
		int32 NearALight = 0;
		int32 OneSided = 0;
		int32 OutsideTheBand = 0;
		for (int32 Index = 0; Index < 200; ++Index)
		{
			FCataclysmFloorRequest Request;
			Request.DungeonSeed = 5000 + Index * 13;
			Request.FloorNumber = 1 + Index % 4;
			Request.Layout = Kind.Key;
			Request.bExitAlongTheWalk = true;
			Request.bBossRoom = Request.FloorNumber == 4;
			const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);

			const TArray<int32> FromTheEntrance = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
			TArray<FIntPoint> Lights;
			FRandomStream ForLights(Index + 77);
			for (int32 Try = 0; Try < 5000 && Lights.Num() < 3; ++Try)
			{
				const int32 At = ForLights.RandRange(0, FromTheEntrance.Num() - 1);
				const FIntPoint Cell = Plan.CellAt(At);
				if (FromTheEntrance[At] >= 5 && !Lights.ContainsByPredicate([&Cell](const FIntPoint& Other)
											{ return (Other - Cell).SizeSquared() < 64; }))
				{
					Lights.Add(Cell);
				}
			}
			const TSet<FIntPoint> Taken(Lights);
			FSeal::FLaid Laid;
			const TArray<FIntPoint> Seals = FSeal::Cells(Plan, Taken, Lights, Laid);
			if (Seals.Num() != FSeal::SealsAFloor)
			{
				++Missing;
				continue;
			}
			AsOrdered += Laid.Apart == FSeal::ApartCells && Laid.bRoom ? 1 : 0;
			NearALight += Laid.NearALight;
			FSeal::FLaid Again;
			Wrong += FSeal::Cells(Plan, Taken, Lights, Again) == Seals ? 0 : 1;
			for (int32 One = 0; One < Seals.Num(); ++One)
			{
				const TArray<int32> FromIt = CataclysmFloorDistancesFrom(Plan, Seals[One]);
				Wrong += Plan.IsFloor(Seals[One]) && !Taken.Contains(Seals[One])
						&& FromTheEntrance[Plan.IndexOf(Seals[One])] >= Laid.Apart ? 0 : 1;
				for (int32 Other = One + 1; Other < Seals.Num(); ++Other)
				{
					const int32 Walk = FromIt[Plan.IndexOf(Seals[Other])];
					Wrong += Walk >= Laid.Apart ? 0 : 1;
					Walks.Add(Walk);
				}

				FRandomStream Stream(Index);
				const TArray<FIntPoint> Rise = FSeal::CrackCells(Plan, Seals[One], 4, Stream);
				Wrong += Rise.Num() == 4 ? 0 : 1;
				double Least = 1.0;
				for (const FIntPoint& Cell : Rise)
				{
					const double Away = FVector2D(Cell - Seals[One]).Size() * FCataclysmFloorGenerator::CellSizeCm;
					OutsideTheBand += Away >= FSeal::RiseNearestCm && Away <= FSeal::RiseFarthestCm ? 0 : 1;
					Wrong += Plan.IsFloor(Cell) ? 0 : 1;
					// AND NOT ON THE STAIRS NOR BESIDE THEM.
					Wrong += FMath::Max(FMath::Abs(Cell.X - Plan.Exit.X), FMath::Abs(Cell.Y - Plan.Exit.Y)) > 1 ? 0 : 1;
					Least = FMath::Min(Least, FVector2D::DotProduct(FVector2D(Cell - Seals[One]).GetSafeNormal(),
																	FVector2D(Rise[0] - Seals[One]).GetSafeNormal()));
				}
				// ON ONE SIDE: nobody rises more than a right angle away from the first.
				OneSided += Least < 0.0 ? 0 : 1;
			}
		}
		TestEqual(FString::Printf(TEXT("%s: floors without two seals"), Kind.Value), Missing, 0);
		TestEqual(FString::Printf(TEXT("%s: seals or cracks that lie wrong"), Kind.Value), Wrong, 0);
		if (Walks.IsEmpty())
		{
			continue;
		}
		Walks.Sort();
		const auto Seconds = [&](int32 Percent) { return Walks[(Walks.Num() - 1) * Percent / 100] * MetresACell / Speed; };
		UE_LOG(LogTemp, Display,
			   TEXT("HOLLOW SEALS %s: %d of 200 floors with %d cells apart and room round each; of 400 seals %d are 10 to 16 m from "
					"a light; round %d all four cracks are on one side, and %d of 1600 cracks are not 8 to 12 m away; "
					"from seal to seal, seconds at %.1f m/s: shortest %.0f, half under %.0f, "
					"nine in ten under %.0f, longest %.0f"),
			   Kind.Value, AsOrdered, FSeal::ApartCells, NearALight, OneSided, OutsideTheBand, Speed, Seconds(0), Seconds(50), Seconds(90),
			   Seconds(100));
	}
	return true;
}

// ---------------------------------------------------------------------------
// On the floor
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHollowStairsTest,
	"Cataclysm.Hollow.TheStairsStayShutUntilTheLastSealAndTheFloorPaysOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHollowStairsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHollowTest;
	const FAHollow Hollow(*this);
	if (!Hollow.bUsable)
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Hollow.Mode;
	const TArray<FName> BySeals = {FName(ACataclysmDungeonGameMode::HollowSealKey)};
	const int32 StacksBefore = Hollow.Stacks();

	TestTrue(TEXT("the seals hold the stairs"), Mode->StairsSealedBy() == BySeals);
	TestEqual(TEXT("the floor's three lights"), Mode->LightsOfThisFloor().Num(), 3);

	// 2 M FROM THE MIDDLE, AND NO FURTHER.
	Hollow.StandAt(Hollow.Seal(0) + FVector(190.0, 0.0, 0.0));
	Hollow.Beat();
	TestTrue(TEXT("1.9 m from its middle it is held"), Hollow.Rules(0).SecondsHeld() > 0.0f);
	Hollow.StandAt(Hollow.Seal(0) + FVector(210.0, 0.0, 0.0));
	Hollow.Beat();
	TestEqual(TEXT("**2.1 m from it, it is not, and falls again**"), Hollow.Rules(0).SecondsHeld(), 0.0f);
	// A LEAP: over it, high above the floor.
	Hollow.Player->SetActorLocation(Hollow.Seal(0) + FVector(0.0, 0.0, 600.0));
	Hollow.Beat();
	TestTrue(TEXT("in a leap over it, it is held"), Hollow.Rules(0).SecondsHeld() > 0.0f);

	Hollow.ShutTheSeal(1);
	TestEqual(TEXT("one is shut, in an order of the player's own"), Mode->HollowSealsShut(), 1);
	TestTrue(TEXT("**with one shut the stairs are still held**"), Mode->StairsSealedBy() == BySeals);
	TestEqual(TEXT("and nothing has dropped"), Hollow.SureItems().Num(), 0);
	Hollow.ShutTheSeal(0);
	TestTrue(TEXT("with the last the stairs are open"), Mode->StairsSealedBy().IsEmpty());
	const TArray<ACataclysmDroppedItem*> Items = Hollow.SureItems();
	if (TestEqual(TEXT("the finished floor dropped one item"), Items.Num(), 1))
	{
		TestTrue(TEXT("beside the last seal"), FVector::Dist2D(Items[0]->GetActorLocation(), Hollow.Seal(0)) < 500.0);
	}
	Hollow.StandAt(Hollow.Dark());
	Hollow.Beat(40.0f);
	TestEqual(TEXT("and no second one"), Hollow.SureItems().Num(), 1);
	TestTrue(TEXT("and the seals stay shut"), Mode->StairsSealedBy().IsEmpty());

	// THE NEXT FLOOR BEGINS ANEW.
	TestTrue(TEXT("set-up: the stairs lead down"), Mode->GoDownOneFloor());
	TestTrue(TEXT("the next floor's seals are open"), Mode->StairsSealedBy() == BySeals && Mode->HollowSealsShut() == 0);

	// AFTER LEAVING, THE WALK BEGINS ON FLOOR 1 AND THE CITY HAS TAKEN NOTHING: nothing of a walk is kept on the dungeon.
	Hollow.StandAt(Hollow.Seal(0));
	Hollow.Beat(3.0f);
	Mode->LeaveEmpireDungeon();
	TestTrue(TEXT("outside the dungeon there is no seal"), Mode->HollowSealsNow().IsEmpty());
	TestTrue(TEXT("set-up: entered again"), Mode->EnterEmpireDungeon(Hollow.DungeonId));
	TestEqual(TEXT("**on floor 1**"), Mode->FloorNumber, 1);
	TestTrue(TEXT("with every seal open"), Mode->HollowSealsShut() == 0 && Hollow.Rules(0).SecondsHeld() == 0.0f);
	TestEqual(TEXT("**the city took no Void stack for any of it**"), Hollow.Stacks(), StacksBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHollowVoidlingsTest,
	"Cataclysm.Hollow.VoidlingsComeBetweenTheWavesTenAtMostAndPayNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** On an emptied floor, where a wave brings nobody and so is dead as it is called. */
bool FCataclysmHollowVoidlingsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHollowTest;
	const FAHollow Hollow(*this);
	if (!Hollow.bUsable)
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Hollow.Mode;
	Hollow.StandAt(Hollow.Seal(0));
	Hollow.Beat(1.5f);
	TestEqual(TEXT("one is marked"), Mode->HollowStillToRise(), 1);
	TestEqual(TEXT("**nobody stands before the mark is over**"), Hollow.Voidlings(), 0);
	Hollow.Beat(3.0f);
	TestTrue(TEXT("then they rise"), Hollow.Voidlings() > 0);
	for (TActorIterator<ACataclysmVoidlingCharacter> It(Hollow.World); It; ++It)
	{
		TestTrue(TEXT("each is raised by a rule and pays nothing"), It->bRaisedByARule && It->bDiesUnpaid);
	}
	// THE ACTORS DO NOT MOVE HERE: only the game mode's own beat is run, so none reaches the player.
	Hollow.Beat(20.0f);
	TestEqual(TEXT("**never more than ten**"), Hollow.Voidlings() + Mode->HollowStillToRise(), 10);

	// A SHUT SEAL IS A LIGHT: those that cling go as it shuts, and later whenever the player stands there.
	const int32 Lights = Mode->LightsOfThisFloor().Num();
	TestEqual(TEXT("set-up: two cling on the open seal"), Hollow.LetTwoCling(), 2);
	Hollow.ShutTheSeal(0);
	TestTrue(TEXT("set-up: it is shut"), Hollow.Rules(0).IsShut());
	TestEqual(TEXT("**as it shuts it takes every voidling off**"), Mode->VoidParasiteStacksHeld(), 0);
	TestEqual(TEXT("and is one light more"), Mode->LightsOfThisFloor().Num(), Lights + 1);
	Hollow.StandAt(Hollow.Dark());
	Hollow.LetTwoCling();
	Hollow.Beat();
	TestEqual(TEXT("CONTROL: in the dark they stay on"), Mode->VoidParasiteStacksHeld(), 2);
	Hollow.StandAt(Hollow.Seal(0));
	Hollow.Beat();
	TestEqual(TEXT("**and it goes on doing so**"), Mode->VoidParasiteStacksHeld(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHollowWavesTest,
	"Cataclysm.Hollow.TheWavesClimbOutRoundTheSealOnTopOfHalfAFloorSixtyAtMost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHollowWavesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHollowTest;
	using FSeal = FCataclysmHollowSeal;
	// WITH SHADOWY ENEMIES ON IT, whose evasion the waves have as the floor's own do.
	const FAHollow Hollow(*this, {FName(UCataclysmDungeonModifierEffects::ShadowyEnemiesKey)}, 1.0f);
	if (!Hollow.bUsable)
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Hollow.Mode;
	const int32 Before = Mode->FloorEnemies.Num();
	const int32 Whole = FCataclysmFloorPopulator::Populate(Mode->CurrentFloor->GetPlan(), 1.0f, Mode->FloorBrief).Enemies.Num();
	TestTrue(TEXT("**about half of an ordinary floor's creatures stand on it**"),
			 FMath::Abs(Before - Whole * 0.5) <= Whole * 0.1);
	AddInfo(FString::Printf(TEXT("%d creatures on the floor, an ordinary one has %d, the waves bring %d"), Before, Whole,
							2 * FSeal::CreaturesASeal()));

	Hollow.StandAt(Hollow.Seal(0));
	Hollow.Beat();
	TestTrue(TEXT("**STEPPED ON, NO WAVE COMES**"), Hollow.Rules(0).WavesCome() == 0 && Mode->HollowWaveCreaturesToCome() == 0);
	Hollow.Beat(29.5f);
	TestEqual(TEXT("nor a quarter of a second short of 30"), Hollow.Rules(0).WavesCome(), 0);
	Hollow.Beat();
	TestTrue(TEXT("**after 30 seconds on it the first of the first wave are marked**, and no voidling's mark is left"),
			 Mode->HollowStillToRise() == 6 && Mode->HollowWaveCreaturesToCome() == 30);
	TestEqual(TEXT("and nobody has risen"), Hollow.OfTheWaves().Num(), 0);
	// OFF AND ON AGAIN: it comes, and it comes once.
	Hollow.StandAt(Hollow.Dark());
	Hollow.Beat(4.5f);
	TestEqual(TEXT("it rises though the player stepped off"), Hollow.OfTheWaves().Num(), 30);
	for (const ACataclysmEnemyCharacter* Risen : Hollow.OfTheWaves())
	{
		TestTrue(TEXT("each within 15 m of the seal"),
				 FVector::Dist2D(Risen->GetActorLocation(), Hollow.Seal(0)) < 1500.0);
		TestFalse(TEXT("and pays like any other"), Risen->bDiesUnpaid);
	}
	// ITS PROGRESS FELL TO 25.5 SECONDS, UNDER THE FIRST WAVE'S MARK, AND IS HELD PAST IT AGAIN.
	Hollow.StandAt(Hollow.Seal(0));
	Hollow.Beat(10.0f);
	TestTrue(TEXT("set-up: it is held past 30 seconds a second time"), Hollow.Rules(0).SecondsHeld() > 30.0f);
	for (const ACataclysmEnemyCharacter* Risen : Hollow.OfTheWaves())
	{
		TestTrue(TEXT("**each evades at least 25% under Shadowy Enemies**"),
				 Risen->GetAbilitySystemComponent()->GetNumericAttribute(UCataclysmCombatAttributeSet::GetEvasionAttribute())
					 >= 25.0f);
	}
	TestEqual(TEXT("**and the wave does not come again**"), Hollow.OfTheWaves().Num(), 30);
	TestEqual(TEXT("**and no voidling comes while they live**"), Mode->HollowStillToRise(), 0);

	// NOBODY IS KILLED: the second wave finds 30 there, so thirty of it come and ten wait.
	Hollow.Beat(30.0f);
	TestTrue(TEXT("set-up: the second wave was called"), Hollow.Rules(0).WavesCome() == 2);
	TestEqual(TEXT("**sixty are alive and no more**"), Hollow.OfTheWaves().Num(), 60);
	TestEqual(TEXT("and ten wait"), Mode->HollowWaveCreaturesToCome(), 10);
	Hollow.ShutTheSeal(0);
	TestTrue(TEXT("it shuts though they live"), Hollow.Rules(0).IsShut());
	TestEqual(TEXT("**AND ITS THIRD WAVE IS CALLED AS IT SHUTS**"), Hollow.Rules(0).WavesCome(), 3);
	TestEqual(TEXT("sixty yet"), Hollow.OfTheWaves().Num(), 60);
	TestEqual(TEXT("and sixty wait, the fifty of the third among them"), Mode->HollowWaveCreaturesToCome(), 60);

	// AND THE REST COME WHEN THERE IS ROOM, the last wave's Boss with them.
	int32 Bosses = 0;
	int32 Came = 0;
	for (int32 Round = 0; Round < 4; ++Round)
	{
		for (const ACataclysmEnemyCharacter* One : Hollow.OfTheWaves())
		{
			++Came;
			Bosses += One->RarityStep == ACataclysmEnemyCharacter::FirstBossRarityStep ? 1 : 0;
		}
		Hollow.ClearTheWaves();
		Hollow.Beat(12.0f);
	}
	TestEqual(TEXT("**all 120 came, the third wave though its seal was shut**"), Came, 120);
	TestEqual(TEXT("and one of them was a Boss"), Bosses, 1);
	TestTrue(TEXT("who is not the floor's"), Mode->FloorBossNow() == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHollowLastFloorTest,
	"Cataclysm.Hollow.TheLastFloorsBossSleepsUntilTheLastSealAndItsDeathEndsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHollowLastFloorTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHollowTest;
	const FAHollow Hollow(*this);
	if (!Hollow.bUsable || !TestTrue(TEXT("set-up: the last floor"), Hollow.Mode->GoToFloor(4)))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Hollow.Mode;
	ACataclysmEnemyCharacter* Boss = Mode->FloorBossNow();
	if (!TestNotNull(TEXT("set-up: its boss stands"), Boss))
	{
		return false;
	}
	const auto Health = [Boss]()
	{
		return Boss->GetAbilitySystemComponent()->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	};
	const float Full = Health();

	TestTrue(TEXT("**it sleeps before the first beat**"), Boss->bAsleepForTheFloorRule);
	TestTrue(TEXT("it does nothing"), UCataclysmSkillEffects::CannotAct(Boss));
	TestTrue(TEXT("it is nobody's target"), UCataclysmTargeting::IsNeverATarget(Boss));
	TestTrue(TEXT("**its modifier rows strike nobody**"), Boss->TakesNoHostileAction());
	Boss->ModifierRows = {FName(UCataclysmEnemyModifiers::PhasewalkerRow)};
	TestFalse(TEXT("**nor do they move it**"),
			  UCataclysmEnemyModifiers::PhaseStep(Boss, UCataclysmEnemyModifiers::PhasewalkerIntervalSeconds));
	UCataclysmSkillEffects::ApplyHit(Hollow.Player, Boss, 100000.0f);
	Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
	TestEqual(TEXT("**and nothing hurts it**"), Health(), Full);
	TestTrue(TEXT("the line says why"), Mode->HollowHelpLine().Contains(TEXT("sleeps")));

	Hollow.ShutEverySeal();
	TestEqual(TEXT("set-up: both shut"), Mode->HollowSealsShut(), 2);
	TestTrue(TEXT("as the last shuts it sleeps yet"), Boss->bAsleepForTheFloorRule);
	Hollow.Beat(FCataclysmHollowSeal::BossWakesSeconds + 0.25f);
	TestFalse(TEXT("**two seconds later it is awake**"), Boss->bAsleepForTheFloorRule);
	TestFalse(TEXT("and acts"), UCataclysmSkillEffects::CannotAct(Boss));
	TestFalse(TEXT("and can be aimed at"), UCataclysmTargeting::IsNeverATarget(Boss));
	TestFalse(TEXT("and its rows are its own again"), Boss->TakesNoHostileAction());
	TestTrue(TEXT("CONTROL: awake it phases"),
			 UCataclysmEnemyModifiers::PhaseStep(Boss, UCataclysmEnemyModifiers::PhasewalkerIntervalSeconds));
	TestTrue(TEXT("the boss still holds the stairs"),
			 Mode->StairsSealedBy() == TArray<FName>({FName(ACataclysmDungeonGameMode::FloorBossSealKey)}));
	TestFalse(TEXT("and the floor is not finished"), Mode->IsTheQuestFloorFinished());

	if (!Hollow.Fell(*this, Boss, TEXT("the boss")))
	{
		return false;
	}
	const int32 TheBosses = Hollow.SureItems().Num();
	Hollow.Beat();
	TestTrue(TEXT("then the stairs are open"), Mode->StairsSealedBy().IsEmpty());
	TestTrue(TEXT("the floor is finished"), Mode->IsTheQuestFloorFinished());
	TestEqual(TEXT("and drops nothing beside the boss's own"), Hollow.SureItems().Num(), TheBosses);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHollowSavedTest,
	"Cataclysm.Hollow.SealsAreSavedOpenHalfHeldAndShutAndTheFloorDoesNotPayAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHollowSavedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHollowTest;
	const FAHollow Hollow(*this, {}, 1.0f);
	if (!Hollow.bUsable)
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Hollow.Mode;
	const TArray<FVector> Places = {Hollow.Seal(0), Hollow.Seal(1)};
	const auto SaveAndBuildAgain = [&]()
	{
		const FCataclysmSavedFloorRuleState Saved = Mode->FloorRuleStateNow();
		TestTrue(TEXT("set-up: the floor is built again"), Mode->GoToFloor(1));
		TestTrue(TEXT("CONTROL: a floor built again has its seals open"),
				 Mode->HollowSealsShut() == 0 && Hollow.Rules(1).SecondsHeld() == 0.0f && Hollow.Rules(1).WavesCome() == 0);
		for (int32 Index = 0; Index < 2; ++Index)
		{
			TestTrue(TEXT("and each where it lay"), Hollow.Seal(Index).Equals(Places[Index], 1.0));
		}
		Mode->RestoreFloorRuleState(Saved);
	};

	// NEITHER STEPPED ON.
	SaveAndBuildAgain();
	TestTrue(TEXT("two that nobody stood on come back so"), Mode->HollowSealsShut() == 0
			 && Hollow.Rules(0).WavesCome() == 0 && Hollow.Rules(1).SecondsHeld() == 0.0f);

	// ONE SHUT, ONE HELD FOR 35 SECONDS WITH ITS FIRST WAVE COME, all of whom are dead.
	Hollow.ShutTheSeal(0);
	for (int32 Round = 0; Round < 4; ++Round)
	{
		Hollow.ClearTheWaves();
		Hollow.Beat(12.0f);
	}
	Hollow.ClearTheWaves();
	Hollow.StandAt(Hollow.Seal(1));
	Hollow.Beat(35.0f);
	Hollow.ClearTheWaves();
	const float Held = Hollow.Rules(1).SecondsHeld();
	TestTrue(TEXT("set-up: its first wave has risen"),
			 Hollow.Rules(1).Taken() == 30 && Mode->HollowWaveCreaturesToCome() == 0);
	SaveAndBuildAgain();
	TestTrue(TEXT("the shut one is shut"), Hollow.Rules(0).IsShut());
	TestEqual(TEXT("and is a light again"), Mode->LightsOfThisFloor().Num(), 4);
	TestEqual(TEXT("**the held one has its seconds**"), Hollow.Rules(1).SecondsHeld(), Held);
	TestEqual(TEXT("**and its one wave has come**"), Hollow.Rules(1).WavesCome(), 1);
	TestEqual(TEXT("and nobody of them comes again"), Mode->HollowWaveCreaturesToCome(), 0);
	TestEqual(TEXT("and one of two counts"), Mode->HollowSealsShut(), 1);

	// THOSE STILL UNDER A MARK OR WAITING ARE SAVED AS WAITING.
	Hollow.StandAt(Hollow.Seal(1));
	while (Hollow.Rules(1).WavesCome() < 2 && !Hollow.Rules(1).IsShut())
	{
		Hollow.Beat();
	}
	TestTrue(TEXT("set-up: some of its second wave are marked and none has risen"),
			 Hollow.Rules(1).Taken() == 38 && Hollow.OfTheWaves().IsEmpty());
	SaveAndBuildAgain();
	TestEqual(TEXT("**all forty of a wave that had not risen are to come after the load**"),
			  Mode->HollowWaveCreaturesToCome(), 40);
	Hollow.StandAt(Hollow.Dark());
	Hollow.Beat(5.0f);
	TestEqual(TEXT("and they come"), Hollow.OfTheWaves().Num(), 40);

	// BOTH SHUT.
	Hollow.ShutEverySeal();
	Hollow.Beat();
	TestTrue(TEXT("CONTROL: the floor paid"), Mode->IsTheQuestFloorFinished());
	const int32 Items = Hollow.SureItems().Num();
	SaveAndBuildAgain();
	TestTrue(TEXT("two shut seals come back shut"), Mode->StairsSealedBy().IsEmpty());
	Hollow.Beat(2.0f);
	TestTrue(TEXT("and no second item drops"), Hollow.SureItems().Num() <= Items);

	// A FILE WITHOUT THE FIELDS.
	TestTrue(TEXT("set-up: built once more"), Mode->GoToFloor(1));
	Mode->RestoreFloorRuleState(FCataclysmSavedFloorRuleState());
	TestTrue(TEXT("a file from before leaves the seals open"),
			 Mode->HollowSealsShut() == 0 && Mode->HollowSealsNow().Num() == 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHollowShownTest,
	"Cataclysm.Hollow.TheMapShowsTheOpenSealsFromTheStartAndTheLinesSayWhatToDo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHollowShownTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHollowTest;
	using Effects = UCataclysmDungeonModifierEffects;

	// WITH VOID PARASITE AND THOSE IN THE DARK ON IT: three lights where that row alone gives one, and no chasm.
	const FAHollow Hollow(*this, {FName(Effects::VoidParasiteKey), FName(Effects::ThoseInTheDarkKey)});
	if (!Hollow.bUsable)
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Hollow.Mode;
	TestEqual(TEXT("a Hollow's floor with Void Parasite has three lights"), Mode->LightsOfThisFloor().Num(), 3);
	TestEqual(TEXT("with Those in the Dark no chasm"), Mode->ThoseInTheDarkChasmCellsNow().Num(), 0);

	const auto Line = [Mode]()
	{
		for (const FCataclysmFloorModifierLine& One : UCataclysmFloorModifierPanelLayout::LinesFor(
				 Mode->RowsTheFloorPanelLists(), UCataclysmDungeonModifierTable::LoadDungeonModifierTable(),
				 Mode->LiveCountsForTheFloor()))
		{
			if (One.bIsTheHollow)
			{
				return One.LiveCount;
			}
		}
		return FString();
	};
	const auto Marked = [Mode]() { return UCataclysmFloorMap::ObjectivesToMark(*Mode, FVector2D::ZeroVector).Marks.Num(); };

	TestEqual(TEXT("both seals are marked before they are seen"), Marked(), 2);
	TestTrue(TEXT("the panel says which floor it is"), Line().StartsWith(TEXT("floor 1 of 4")));
	TestEqual(TEXT("the line over the game counts"), Mode->HollowGoalLine(), FString(TEXT("Seals shut: 0 of 2")));
	TestEqual(TEXT("and says what to do"), Mode->HollowHelpLine(), FString(TEXT("Stand on the seal until it shuts.")));
	TestFalse(TEXT("no bar while none is begun"), Mode->HollowSealOnTheBar() != nullptr);

	Hollow.StandAt(Hollow.Seal(1));
	TestTrue(TEXT("**the panel says 90 seconds**"), Line().Contains(TEXT("Stand on each for 90 seconds")));
	Hollow.Beat(45.0f);
	const FCataclysmHollowSeal* OnTheBar = Mode->HollowSealOnTheBar();
	TestTrue(TEXT("**a bar at a half after 45 seconds**"), OnTheBar && FMath::IsNearlyEqual(OnTheBar->Progress(), 0.5f, 0.02f));
	TestEqual(TEXT("with the first of its two marks dark"), OnTheBar ? OnTheBar->WavesCome() : 0, 1);
	const ACataclysmHollowSeal* Body = Mode->HollowSealsNow()[1].Body.Get();
	TestTrue(TEXT("and the seal itself is half shut"), Body && FMath::IsNearlyEqual(Body->ShownProgress(), 0.5f, 0.02f));

	// WHAT IS SEEN OF IT: A SLAB OF ITS OWN IN THE FLOOR, whose carved lines fill as it is held. The owner, 2026-12-26:
	// "they're just some super bright purple spot. I think we can do better and create an actual texture for it." Until
	// 2026-12-30 it was a black disc with a violet rim and eye in the red warnings' material.
	if (Body)
	{
		TestTrue(TEXT("**the seal is seen: its own slab, or the flat mark while the slab's file is missing, and never both**"),
				 (Body->GetSlab() != nullptr) != Body->IsMarkedFlat());
		if (const UDecalComponent* Slab = Body->GetSlab())
		{
			const double Wide = FCataclysmHollowSeal::RadiusCm + ACataclysmHollowSeal::PastTheEdgeCm;
			TestTrue(TEXT("**the slab is as large as the place that holds, 4 metres across**, its chipped edge drawn past it"),
					 Slab->DecalSize.Equals(FVector(FCataclysmVoidFloorLooks::HalfThicknessCm, Wide, Wide), 0.1));
			TestEqual(TEXT("it lies with what opens"), Slab->SortOrder, FCataclysmVoidFloorLooks::OpenedOrder);
			TestTrue(TEXT("which is under every red warning, drawn at 0"), FCataclysmVoidFloorLooks::OpenedOrder < 0);
			TestTrue(TEXT("**and over the pale stone under a light**, so a shut seal, which is a light too, shows its closed eye"),
					 FCataclysmVoidFloorLooks::OpenedOrder > FCataclysmVoidFloorLooks::LitStoneOrder);
			UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Slab->GetDecalMaterial());
			TestTrue(TEXT("**and its lines are half filled**"),
					 Paint && FMath::IsNearlyEqual(Paint->K2_GetScalarParameterValue(TEXT("Held")), 0.5f, 0.02f));
		}
		else
		{
			CataclysmTestSkip::ReportSkippedHalf(
				*this, TEXT("the seal's material is not made yet (tools/generate_void_dungeons.py): that it is a slab of its own "
							"whose lines fill is not checked; that it is marked flat is"));
		}
	}

	Hollow.ShutTheSeal(1);
	TestEqual(TEXT("a shut seal is no longer marked"), Marked(), 1);
	TestEqual(TEXT("one of two"), Mode->HollowGoalLine(), FString(TEXT("Seals shut: 1 of 2")));
	TestTrue(TEXT("and what to do is said no more"), Mode->HollowHelpLine().IsEmpty());
	TestTrue(TEXT("and there is no bar"), Mode->HollowSealOnTheBar() == nullptr);

	Hollow.ShutEverySeal();
	Hollow.Beat();
	TestEqual(TEXT("with every seal shut none is marked"), Marked(), 0);
	TestTrue(TEXT("nothing is said over the game"), Mode->HollowGoalLine().IsEmpty() && Mode->HollowHelpLine().IsEmpty());
	TestTrue(TEXT("and the panel says the stairs are open"), Line().Contains(TEXT("the stairs are open")));
	return true;
}

// ---------------------------------------------------------------------------
// The same payment on a Rift's floors
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmQuestFloorRiftTest,
	"Cataclysm.Hollow.ARiftsFloorPaysOneItemOnceItsAltarAndItsBossHaveFallen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmQuestFloorRiftTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmHollowTest;
	const FHollowScene Rift(*this, ECataclysmType::Demonic, ECataclysmDungeonSubType::Elite, {}, 0.0f, /*bHearsDeaths=*/true);
	if (!Rift.bUsable)
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Rift.Mode;
	TestTrue(TEXT("a Rift has no seal of a Hollow"), Mode->HollowSealsNow().IsEmpty());
	const TArray<ACataclysmEnemyCharacter*> Altars = Mode->RiftAltarsStandingNow();
	if (!TestEqual(TEXT("set-up: its first floor has one altar"), Altars.Num(), 1))
	{
		return false;
	}
	const FVector AltarAt = Altars[0]->GetActorLocation();

	// THE BOSS FIRST, SO THE ALTAR IS THE LAST PART.
	if (!Rift.Fell(*this, Mode->FloorBossNow(), TEXT("the floor's boss")))
	{
		return false;
	}
	const int32 TheBosses = Rift.SureItems().Num();
	Rift.Beat();
	TestEqual(TEXT("with the altar standing the floor pays nothing"), Rift.SureItems().Num(), TheBosses);
	if (!Rift.Fell(*this, Altars[0], TEXT("the altar")))
	{
		return false;
	}
	Rift.Beat();
	const TArray<ACataclysmDroppedItem*> Items = Rift.SureItems();
	TestEqual(TEXT("with both fallen it pays one item"), Items.Num(), TheBosses + 1);
	TestTrue(TEXT("where the altar fell"), Items.ContainsByPredicate([&AltarAt](const ACataclysmDroppedItem* One)
	{
		return FVector::Dist2D(One->GetActorLocation(), AltarAt) < 500.0;
	}));
	Rift.Beat(3.0f);
	TestEqual(TEXT("once"), Rift.SureItems().Num(), TheBosses + 1);
	TestTrue(TEXT("and a save says so"), Mode->FloorRuleStateNow().bQuestFloorFinished);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
