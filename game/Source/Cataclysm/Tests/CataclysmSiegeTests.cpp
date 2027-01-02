// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Algo/AnyOf.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmMinionThreat.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSiegeMotion.h"
#include "Character/CataclysmSiegeWeaponCharacter.h"
#include "Components/BoxComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFieldPieces.h"
#include "Dungeon/CataclysmFieldStanding.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
#include "Dungeon/CataclysmSiege.h"
#include "Dungeon/CataclysmSiegeEffects.h"
#include "Dungeon/CataclysmSiegeShot.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Interface/CataclysmFloorMap.h"
#include "Items/CataclysmDroppedItem.h"
#include "Misc/ScopeExit.h"
#include "NiagaraComponent.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/StrongObjectPtr.h"

/**
 * War's Quest dungeon, the siege: three floors of an army, four of its weapons, and the commander's, which is another test's. 2027-01-01.
 * The empire's half is in `Cataclysm.Surge.` and `Cataclysm.EmpireRun.`, an old save in `Cataclysm.SaveLoad.`.
 *
 * THE FIXTURE is that of `Cataclysm.Hollow.`: a run of tier 1 after one day, one of its dungeons rewritten into the siege with no modifiers.
 * NOT TESTED HERE: how anything looks, and how it is to fight.
 */
namespace CataclysmSiegeTest
{
	struct FSiegeScene
	{
		/** `Sent` and its dungeon `SentId` are entered as they are. Without them a dungeon of a run of its own is made a siege by hand. */
		FSiegeScene(FAutomationTestBase& Test, int32 Floor, float EnemyScale, UCataclysmEmpireRun* Sent = nullptr, int32 SentId = INDEX_NONE)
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
			Run = Sent ? Sent : NewObject<UCataclysmEmpireRun>();
			if (!Test.TestTrue(TEXT("set-up: a player, a game mode and a run"), State && Controller && Player && Mode && Run))
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten;
			if (!Sent)
			{
				Run->Begin(1);
				Run->AdvanceDay();
			}
			Mode->SetEmpireRunForTests(Run);
			Mode->EnemyScale = EnemyScale;
			Mode->StartPlay(); // A game mode is told of a death only once its play has started.

			if (Sent)
			{
				DungeonId = SentId;
				bUsable = Test.TestTrue(TEXT("set-up: the dungeon that was sent was entered"), Mode->EnterEmpireDungeon(DungeonId));
				return;
			}
			FCataclysmDungeon* Dungeon = Run->Dungeons.FindByPredicate([](const FCataclysmDungeon& One)
			{
				return One.SubType != ECataclysmDungeonSubType::CowLevel;
			});
			if (!Test.TestNotNull(TEXT("set-up: a dungeon to walk"), Dungeon))
			{
				return;
			}
			Dungeon->Floors = UCataclysmSurgeScheduler::SiegeFloors;
			Dungeon->Type = ECataclysmDungeonType::Quest;
			Dungeon->Cataclysm = ECataclysmType::War;
			Dungeon->SubType = ECataclysmDungeonSubType::Siege;
			Dungeon->Place = ECataclysmDungeonPlace::WarField;
			Dungeon->Modifiers.Reset();
			Dungeon->ModifierScore = 0.0f;
			DungeonId = Dungeon->DungeonId;
			bUsable = Test.TestTrue(TEXT("set-up: the dungeon was entered"), Mode->EnterEmpireDungeon(DungeonId))
				&& (Floor == 1 || Test.TestTrue(TEXT("set-up: and its floor"), Mode->GoToFloor(Floor)));
		}

		~FSiegeScene()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		void Beat(float Seconds = ACataclysmDungeonGameMode::SecondsBetweenWaveChecks) const
		{
			for (float Left = Seconds; Left > UE_KINDA_SMALL_NUMBER;)
			{
				const float Step = FMath::Min(Left, ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
				if (ACataclysmSiegeShot* const Shot = Mode->SiegeShotNow())
				{
					Shot->Advance(Step);
				}
				Mode->Tick(Step);
				Left -= Step;
			}
		}

		void StandAt(const FVector& Where) const { Player->SetActorLocation(FVector(Where.X, Where.Y, Mode->CurrentFloor->GetActorLocation().Z + 90.0)); }

		TArray<ACataclysmEnemyCharacter*> Army() const
		{
			TArray<ACataclysmEnemyCharacter*> Alive;
			for (const TObjectPtr<ACataclysmEnemyCharacter>& One : Mode->FloorEnemies)
			{
				if (IsValid(One) && One->bOfTheSiegesArmy && !UCataclysmSkillEffects::IsDead(One))
				{
					Alive.Add(One);
				}
			}
			return Alive;
		}

		void Fell(ACataclysmEnemyCharacter* Victim) const
		{
			if (!IsValid(Victim))
			{
				return;
			}
			if (!Victim->IsA<ACataclysmSiegeWeaponCharacter>())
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
			UCataclysmSkillEffects::ApplyHit(Player, Victim, 1000000.0f);
		}

		int32 SureItems() const
		{
			int32 Items = 0;
			for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
			{
				Items += IsValid(*It) && It->bAPlacedBossesGuaranteedItem ? 1 : 0;
			}
			return Items;
		}

		int32 Wrecks() const
		{
			int32 Lie = 0;
			for (TActorIterator<ACataclysmSiegeWreck> It(World); It; ++It)
			{
				Lie += IsValid(*It) ? 1 : 0;
			}
			return Lie;
		}

		float HealthOf(const AActor* Who) const
		{
			const UAbilitySystemComponent* const Abilities = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Who);
			return Abilities ? Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
		}

		/** The player's life to a round figure, with nothing that could turn a shot aside. */
		void MakeThePlayerWhole() const
		{
			UAbilitySystemComponent* const Abilities = Player->GetAbilitySystemComponent();
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000000.0f);
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000000.0f);
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
			Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		}

		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		UCataclysmEmpireRun* Run = nullptr;
		int32 DungeonId = INDEX_NONE;
		bool bUsable = false;
	};

	FCataclysmFloorPlan FieldWith(ECataclysmSiegePart Part, int32 Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = 5;
		Request.Layout = ECataclysmFloorLayout::WarField;
		Request.bExitAlongTheWalk = true;
		Request.Siege = Part;
		return FCataclysmFloorGenerator::Generate(Request);
	}
}

// ---------------------------------------------------------------------------
// The rules without a world
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeRulesTest,
	"Cataclysm.Siege.EightyOfAHundredOpenTheStairsAndTheWeaponsFireInTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSiegeRulesTest::RunTest(const FString&)
{
	using Siege = FCataclysmSiege;
	TestEqual(TEXT("**160 of 200**"), Siege::ArmyOpensAt(200), 160);
	TestEqual(TEXT("**rounded up**"), Siege::ArmyOpensAt(201), 161);
	TestEqual(TEXT("one of one"), Siege::ArmyOpensAt(1), 1);
	TestEqual(TEXT("and a floor nobody stood on is open"), Siege::ArmyOpensAt(0), 0);
	TestEqual(TEXT("the army's line"), Siege::ArmyGoalLine(143, 200), FString(TEXT("The army: 143 of 200 fallen, the stairs open at 160")));
	TestEqual(TEXT("the weapons' line"), Siege::WeaponsGoalLine(2, 4), FString(TEXT("Siege weapons: 2 of 4 destroyed")));

	// WHICH STAND THERE: each kind once and one twice, and over many floors each is the one.
	TSet<ECataclysmSiegeWeapon> Twice;
	TSet<ECataclysmSiegeWeapon> First;
	int32 Wrong = 0;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		const TArray<ECataclysmSiegeWeapon> Four = Siege::WeaponsFor(Seed);
		TMap<ECataclysmSiegeWeapon, int32> Of;
		for (const ECataclysmSiegeWeapon One : Four)
		{
			if (++Of.FindOrAdd(One) == 2)
			{
				Twice.Add(One);
			}
		}
		Wrong += Four.Num() != 4 || Of.Num() != 3 || Four != Siege::WeaponsFor(Seed) ? 1 : 0;
		First.Add(Four.IsEmpty() ? ECataclysmSiegeWeapon::Count : Four[0]);
	}
	TestEqual(TEXT("**floors without all three, or with other than four**"), Wrong, 0);
	TestTrue(TEXT("any of them is the one that stands there twice, and any the first"), Twice.Num() == 3 && First.Num() == 3);

	// WHERE ITS CIRCLES LIE.
	const FVector From(0.0, 0.0, 0.0);
	const FVector At(3000.0, 0.0, 0.0);
	TestTrue(TEXT("the bombard's one circle lies where the player stands"), Siege::Circles(ECataclysmSiegeWeapon::Bombard, From, At) == TArray<FVector>{At});
	const TArray<FVector> Three = Siege::Circles(ECataclysmSiegeWeapon::Catapult, From, At);
	if (TestEqual(TEXT("the catapult's are three"), Three.Num(), 3))
	{
		int32 OnThePlayer = 0;
		int32 Along = 0;
		double Nearest = UE_BIG_NUMBER;
		for (int32 One = 0; One < 3; ++One)
		{
			OnThePlayer += Three[One].Equals(At, 0.1) ? 1 : 0;
			Along += FMath::Abs(Three[One].X - At.X) > 0.1 ? 1 : 0;
			for (int32 Other = 0; Other < One; ++Other)
			{
				Nearest = FMath::Min(Nearest, FVector::Dist2D(Three[One], Three[Other]));
			}
		}
		TestTrue(TEXT("one of them on the player, and the line across the way the shot comes"), OnThePlayer == 1 && Along == 0);
		TestEqual(TEXT("**they touch and do not overlap**"), Nearest, 2.0 * Siege::Shot(ECataclysmSiegeWeapon::Catapult).RadiusCm, 0.1);
	}
	for (int32 Kind = 0; Kind < static_cast<int32>(ECataclysmSiegeWeapon::Count); ++Kind)
	{
		const FCataclysmSiegeShotRow& Row = Siege::Shot(static_cast<ECataclysmSiegeWeapon>(Kind));
		TestTrue(TEXT("the circle lies there before the weapon fires"), Row.FlightSeconds > 0.0f && Row.FlightSeconds < Row.WarningSeconds);
		TestTrue(TEXT("and who walks leaves it in time"), Row.RadiusCm / 400.0f < Row.WarningSeconds);
		TestTrue(TEXT("what flies begins at the weapon and ends in the circle"), Siege::OnItsWay(static_cast<ECataclysmSiegeWeapon>(Kind), From, At, 0.0f).Equals(From, 0.1)
				 && Siege::OnItsWay(static_cast<ECataclysmSiegeWeapon>(Kind), From, At, 1.0f).Equals(At, 0.1));
	}
	TestTrue(TEXT("not at one nearer than 8 m or farther than 45"), !Siege::MayFireAt(From, FVector(790.0, 0.0, 0.0), false) && !Siege::MayFireAt(From, FVector(4510.0, 0.0, 0.0), false));
	TestTrue(TEXT("but between"), Siege::MayFireAt(From, FVector(810.0, 0.0, 0.0), false) && Siege::MayFireAt(From, FVector(4490.0, 0.0, 0.0), false));
	TestFalse(TEXT("**and not at one in its own pit**"), Siege::MayFireAt(From, At, true));

	// WHO FIRES NEXT.
	FCataclysmSiegeTurn Turn;
	Turn.Start(4);
	const TArray<bool> All = {true, true, true, true};
	Turn.Advance(4.75f);
	TestEqual(TEXT("**nobody before five seconds**"), Turn.Next(All), static_cast<int32>(INDEX_NONE));
	Turn.Advance(0.25f);
	FString Order;
	for (int32 Shot = 0; Shot < 5; ++Shot)
	{
		const int32 Next = Turn.Next(All);
		Order += FString::FromInt(Next);
		Turn.HasFired(Next, 7.0f);
		Turn.Advance(2.0f);
	}
	TestEqual(TEXT("**in turn**"), Order, FString(TEXT("01230")));
	const TArray<bool> OnlyOne = {false, true, false, false};
	Turn.HasFired(1, 7.0f);
	Turn.Advance(6.75f);
	TestEqual(TEXT("**the only one left keeps its own pause**"), Turn.Next(OnlyOne), static_cast<int32>(INDEX_NONE));
	Turn.Advance(0.25f);
	TestEqual(TEXT("and then fires again"), Turn.Next(OnlyOne), 1);
	TestEqual(TEXT("nobody where none may"), Turn.Next({false, false, false, false}), static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeFieldTest,
	"Cataclysm.Siege.EveryFieldHasAWeaponInEachPitWithItsCrewBesideItAndAWayIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Sixty fields. CONTROLS: the same field without the weapons has its pits shut, and an army's field is exactly an ordinary one. Prints "SIEGE FIELDS". */
bool FCataclysmSiegeFieldTest::RunTest(const FString&)
{
	using namespace CataclysmSiegeTest;
	int32 NotFour = 0, NotReached = 0, NoCrew = 0, CrewFar = 0, PitsOpenWithout = 0, ArmyDiffers = 0, NoRoomForSquads = 0, StairsLost = 0;
	int32 GapsNotBarred = 0, PutBeforeAGap = 0, TwoOfThem = 0;
	double Farthest = 0.0;
	for (int32 Seed = 1; Seed <= 60; ++Seed)
	{
		const FCataclysmFloorPlan Plain = FieldWith(ECataclysmSiegePart::None, Seed);
		const FCataclysmFloorPlan Army = FieldWith(ECataclysmSiegePart::Army, Seed);
		const FCataclysmFloorPlan Armed = FieldWith(ECataclysmSiegePart::Weapons, Seed);
		ArmyDiffers += Plain.Cells == Army.Cells && Plain.Entrance == Army.Entrance && Plain.Exit == Army.Exit ? 0 : 1;
		NoRoomForSquads += Army.Field.Squads.Num() >= 4 ? 0 : 1;
		const TSharedRef<const FCataclysmFieldStanding> Standing = FCataclysmFieldStanding::For(Armed);
		NotFour += Standing->Weapons.Num() == 4 && Armed.Field.Pits.Num() == 4 ? 0 : 1;
		const TArray<int32> Far = CataclysmFloorDistancesFrom(Armed, Armed.Entrance);
		StairsLost += Far[Armed.IndexOf(Armed.Exit)] == INDEX_NONE ? 1 : 0;
		// NOTHING A RULE RAISES STANDS BEFORE A GAP. Whoever places something asks `IsBarredAt`; here are the population, the place farthest from a
		// pit, and the places at the edges where waves arrive.
		TSet<FIntPoint> Gates;
		for (const FIntRect& Pit : Armed.Field.Pits)
		{
			Gates.Add(FCataclysmSiege::GateOf(Pit));
			GapsNotBarred += Armed.IsFloor(FCataclysmSiege::GateOf(Pit)) && Armed.IsBarredAt(Armed.IndexOf(FCataclysmSiege::GateOf(Pit))) ? 0 : 1;
			PutBeforeAGap += Gates.Contains(ACataclysmDungeonGameMode::FarthestWalkableCellFrom(Armed, Pit.Min)) ? 1 : 0;
		}
		for (const FIntPoint& Cell : ACataclysmDungeonGameMode::ConvergenceArrivalCells(Armed, Armed.Entrance, Armed.Cells.Num()))
		{
			PutBeforeAGap += Gates.Contains(Cell) ? 1 : 0;
		}
		for (const FCataclysmEnemyPlacement& Enemy : FCataclysmFloorPopulator::Populate(Armed).Enemies)
		{
			PutBeforeAGap += Gates.Contains(Enemy.Cell) ? 1 : 0;
		}
		int32 Trebuchets = 0;
		for (const FCataclysmFieldWeapon& Weapon : Standing->Weapons)
		{
			Trebuchets += Weapon.Kind == ECataclysmSiegeWeapon::Trebuchet ? 1 : 0;
		}
		TwoOfThem += Trebuchets == 2 ? 1 : 0;
		for (const FIntRect& Pit : Armed.Field.Pits)
		{
			for (int32 Y = Pit.Min.Y; Y < Pit.Max.Y; ++Y)
			{
				for (int32 X = Pit.Min.X; X < Pit.Max.X; ++X)
				{
					const FIntPoint Cell(X, Y);
					NotReached += Armed.IsFloor(Cell) && Far[Armed.IndexOf(Cell)] != INDEX_NONE ? 0 : 1;
					PitsOpenWithout += Plain.IsFloor(Cell) ? 1 : 0;
				}
			}
		}
		const TArray<FIntPoint> Crews = FCataclysmSiege::CrewSites(Armed, 3);
		NoCrew += Crews.Num() == 4 ? 0 : 1;
		for (int32 Index = 0; Index < FMath::Min(Crews.Num(), Armed.Field.Pits.Num()) && Crews.Num() == 4; ++Index)
		{
			const FIntRect& Pit = Armed.Field.Pits[Index];
			const FVector2D Away(FMath::Max3(Pit.Min.X - 1 - Crews[Index].X, 0, Crews[Index].X - Pit.Max.X), FMath::Max3(Pit.Min.Y - 1 - Crews[Index].Y, 0, Crews[Index].Y - Pit.Max.Y));
			const double Cm = Away.Size() * FCataclysmFloorGenerator::CellSizeCm;
			Farthest = FMath::Max(Farthest, Cm);
			CrewFar += Cm > FCataclysmSiege::CrewWithinCm ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("SIEGE FIELDS: 60 fields, the crew at most %.0f cm from its pit"), Farthest));
	TestEqual(TEXT("**fields without a weapon in each of four pits**"), NotFour, 0);
	TestEqual(TEXT("**cells of a pit that are not reached from the arrival**"), NotReached, 0);
	TestEqual(TEXT("fields whose stairs are not"), StairsLost, 0);
	TestEqual(TEXT("**cells before a gap that are not barred**"), GapsNotBarred, 0);
	TestEqual(TEXT("**things put before a gap**"), PutBeforeAGap, 0);
	TestTrue(TEXT("set-up: some fields have two trebuchets"), TwoOfThem > 0);
	TestEqual(TEXT("**fields where a crew has no place**"), NoCrew, 0);
	TestEqual(TEXT("**crews farther than 12 m from their pit**"), CrewFar, 0);
	TestEqual(TEXT("CONTROL: cells of a pit that are open on an ordinary field"), PitsOpenWithout, 0);
	TestEqual(TEXT("**the army's field is the ordinary one**"), ArmyDiffers, 0);
	TestEqual(TEXT("with its places for the squads"), NoRoomForSquads, 0);
	return true;
}

// ---------------------------------------------------------------------------
// On a floor
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeArmyTest,
	"Cataclysm.Siege.TheArmysStairsOpenWithTheEightiethOfAHundredAndNotForOneWhoWasRaised",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Floor 1. Prints "SIEGE ARMY". */
bool FCataclysmSiegeArmyTest::RunTest(const FString&)
{
	using namespace CataclysmSiegeTest;
	const FSiegeScene Scene(*this, 1, 0.5f);
	if (!Scene.bUsable)
	{
		return false;
	}
	ACataclysmDungeonGameMode* const Mode = Scene.Mode;
	const int32 Started = Mode->SiegeArmyStarted();
	const int32 Opens = FCataclysmSiege::ArmyOpensAt(Started);
	int32 Commons = 0;
	for (const ACataclysmEnemyCharacter* One : Scene.Army())
	{
		Commons += One->RarityStep < 1 ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("SIEGE ARMY: %d stood there, the stairs open at %d: %s"), Started, Opens, *Mode->SiegeGoalLine()));
	if (!TestTrue(TEXT("set-up: an army stands there"), Started >= 15) || !TestEqual(TEXT("and each of them is counted"), Scene.Army().Num(), Started))
	{
		return false;
	}
	TestEqual(TEXT("**none of them is Common**"), Commons, 0);
	const TArray<FName> ByTheSiege = {FName(ACataclysmDungeonGameMode::SiegeSealKey)};
	TestTrue(TEXT("**the army holds the stairs**"), Mode->StairsSealedBy() == ByTheSiege);
	TestEqual(TEXT("its line"), Mode->SiegeGoalLine(), FCataclysmSiege::ArmyGoalLine(0, Started));
	TestFalse(TEXT("and what to do is said on the first floor"), Mode->SiegeHelpLine().IsEmpty());
	TArray<ACataclysmEnemyCharacter*> Counted;

	// ONE WHO COMES LATER COUNTS NEITHER WAY.
	ACataclysmEnemyCharacter* const Later = Scene.World->SpawnActor<ACataclysmEnemyCharacter>(Scene.Mode->CurrentFloor->EntranceWorld() + FVector(0.0, 0.0, 90.0), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("set-up: one more creature"), Later))
	{
		Mode->FloorEnemies.Add(Later);
		TestEqual(TEXT("**it is not of the army**"), Mode->SiegeArmyStarted(), Started);
		Scene.Fell(Later);
		TestEqual(TEXT("**and its death is none of the army's**"), Mode->SiegeArmyFallen(), 0);
	}

	const TArray<ACataclysmEnemyCharacter*> Army = Scene.Army();
	const int32 Before = Scene.SureItems();
	for (int32 Index = 0; Index < Opens - 1; ++Index)
	{
		Scene.Fell(Army[Index]);
	}
	Scene.Beat();
	TestEqual(TEXT("set-up: one short"), Mode->SiegeArmyFallen(), Opens - 1);
	TestTrue(TEXT("**the stairs are still held**"), Mode->StairsSealedBy() == ByTheSiege);
	TestEqual(TEXT("and nothing has dropped for the floor"), Scene.SureItems(), Before);
	TestTrue(TEXT("its bar is nearly full"), Mode->SiegeBarShare() > 0.9f && Mode->SiegeBarShare() < 1.0f);
	TestTrue(TEXT("and what to do is no longer said"), Opens <= 10 || Mode->SiegeHelpLine().IsEmpty());
	Scene.Fell(Army[Opens - 1]);
	Scene.Beat();
	TestTrue(TEXT("**WITH THE NEXT ONE THEY ARE OPEN**"), Mode->StairsSealedBy().IsEmpty());
	TestEqual(TEXT("**and one item has dropped**"), Scene.SureItems(), Before + 1);
	TestEqual(TEXT("**the rest still fight**"), Scene.Army().Num(), Started - Opens);
	TestTrue(TEXT("one line says so"), Mode->SiegeGoalLine().Contains(TEXT("The stairs are open")));
	Scene.Beat(ACataclysmDungeonGameMode::SiegeOpenSaidSeconds + 1.0f);
	TestTrue(TEXT("and goes"), Mode->SiegeGoalLine().IsEmpty() && Mode->SiegeBarShare() < 0.0f);
	TestEqual(TEXT("once"), Scene.SureItems(), Before + 1);

	// WHAT A SAVE HOLDS: how many there were, and who of them still stands.
	const FCataclysmSavedFloorRuleState Saved = Mode->FloorRuleStateNow();
	TestEqual(TEXT("a save holds how many there were"), Saved.SiegeArmyAtTheStart, Started);
	TestTrue(TEXT("and that the floor is finished"), Saved.bQuestFloorFinished);

	// THE NEXT FLOOR HAS AN ARMY OF ITS OWN.
	Mode->GoToFloor(2);
	TestTrue(TEXT("the next floor's army holds its stairs"), Mode->StairsSealedBy() == ByTheSiege && Mode->SiegeArmyFallen() == 0);
	TestTrue(TEXT("and nothing is explained a second time"), Mode->SiegeHelpLine().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeSentTest,
	"Cataclysm.Siege.ADungeonTheSurgeItselfSendsIsTheBattlefieldOnEveryOneOfItsEightFloors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Two sieges that a run against War alone was sent, NOTHING OF THEM SET BY THE TEST, entered and walked. Prints "SIEGE SENT". */
bool FCataclysmSiegeSentTest::RunTest(const FString&)
{
	using namespace CataclysmSiegeTest;
	int32 Walked = 0;
	FString Told;
	for (int32 Seed = 1; Seed <= 30 && Walked < 2; ++Seed)
	{
		const TStrongObjectPtr<UCataclysmEmpireRun> Sent(NewObject<UCataclysmEmpireRun>());
		Sent->BeginForCharacterFacing(Seed, Seed, {ECataclysmType::War}, ECataclysmSurgeMode::Static, /*LethalityRung=*/0, /*InDifficultyTier=*/1);
		const FCataclysmDungeon* Siege = nullptr;
		for (int32 Day = 0; Day < 40 && !Siege; ++Day)
		{
			Sent->AdvanceDay();
			Siege = Sent->Dungeons.FindByPredicate([](const FCataclysmDungeon& One) { return One.Type == ECataclysmDungeonType::Quest && One.Cataclysm == ECataclysmType::War; });
		}
		if (!Siege)
		{
			continue;
		}
		const int32 Id = Siege->DungeonId;
		const FString Which = FString::Printf(TEXT("seed %d, dungeon %d"), Seed, Id);
		TestTrue(Which + TEXT(": **it is made as the battlefield**"), Siege->Place == ECataclysmDungeonPlace::WarField);
		TestEqual(Which + TEXT(": **with eight floors**"), Siege->Floors, UCataclysmSurgeScheduler::SiegeFloors);
		const FSiegeScene Scene(*this, 1, 0.0f, Sent.Get(), Id);
		if (!Scene.bUsable)
		{
			return false;
		}
		int32 OnTheField = 0;
		for (int32 Floor = 1; Floor <= UCataclysmSurgeScheduler::SiegeFloors; ++Floor)
		{
			const bool bThere = Floor == 1 || Scene.Mode->GoToFloor(Floor);
			OnTheField += bThere && Scene.Mode->CurrentFloor && !Scene.Mode->CurrentFloor->GetPlan().Field.IsEmpty() ? 1 : 0;
		}
		TestEqual(Which + TEXT(": **floors that are the battlefield**"), OnTheField, UCataclysmSurgeScheduler::SiegeFloors);
		Told += Which + FString::Printf(TEXT(": %d floors; "), OnTheField);
		++Walked;
	}
	AddInfo(TEXT("SIEGE SENT: ") + Told);
	TestEqual(TEXT("set-up: two were sent"), Walked, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeWeaponsTest,
	"Cataclysm.Siege.TheWeaponsStairsOpenWithTheFourthAndASaveKnowsWhichAreDestroyed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Floor 4 with nobody else on it. Prints "SIEGE WEAPONS". */
bool FCataclysmSiegeWeaponsTest::RunTest(const FString&)
{
	using namespace CataclysmSiegeTest;
	const FSiegeScene Scene(*this, 4, 0.0f);
	if (!Scene.bUsable)
	{
		return false;
	}
	ACataclysmDungeonGameMode* const Mode = Scene.Mode;
	const auto Weapons = [Mode]() -> const TArray<ACataclysmDungeonGameMode::FSiegeWeaponHere>& { return Mode->SiegeWeaponsNow(); };
	if (!TestEqual(TEXT("**four weapons stand there**"), Weapons().Num(), 4))
	{
		return false;
	}
	FString Told;
	int32 NotMonsters = 0, NotNamed = 0, NotLegendary = 0, TooWeak = 0;
	for (const ACataclysmDungeonGameMode::FSiegeWeaponHere& One : Weapons())
	{
		const ACataclysmSiegeWeaponCharacter* const Body = One.Body.Get();
		NotMonsters += Body->GetGenericTeamId() == UCataclysmTeams::IdFor(ECataclysmTeam::Monsters) ? 0 : 1;
		NotNamed += UCataclysmCombatOverlay::StatusLineFor(Body).Contains(FCataclysmSiege::Title(One.Kind).ToString()) ? 0 : 1;
		NotLegendary += Body->RarityStep == 2 && Body->PaysForItsDeath() ? 0 : 1;
		TooWeak += Scene.HealthOf(Body) >= Mode->SiegeWeaponHealth() ? 0 : 1;
		Told += FString::Printf(TEXT("%s %.0f, "), *FCataclysmSiege::Title(One.Kind).ToString(), Scene.HealthOf(Body));
	}
	AddInfo(FString::Printf(TEXT("SIEGE WEAPONS: %san Elite hits for %.1f"), *Told, Mode->SiegeEliteHit()));
	TestEqual(TEXT("weapons that are not the enemy's"), NotMonsters, 0);
	TestEqual(TEXT("without a name over them"), NotNamed, 0);
	TestEqual(TEXT("**that do not pay as a Legendary**"), NotLegendary, 0);
	TestEqual(TEXT("with less health than the rule gives"), TooWeak, 0);
	TestTrue(TEXT("an Elite's hit is more than nothing"), Mode->SiegeEliteHit() > 1.0f);

	const TArray<FName> ByTheSiege = {FName(ACataclysmDungeonGameMode::SiegeSealKey)};
	const auto OnTheMap = [Mode](bool bDestroyed)
	{
		int32 Marks = 0;
		for (const FCataclysmFloorMapObjectives::FWeapon& One : UCataclysmFloorMap::ObjectivesToMark(*Mode, FVector2D::ZeroVector).Weapons)
		{
			Marks += One.bDestroyed == bDestroyed ? 1 : 0;
		}
		return Marks;
	};
	TestTrue(TEXT("**they hold the stairs**"), Mode->StairsSealedBy() == ByTheSiege);
	TestTrue(TEXT("**the map marks all four from the start**"), OnTheMap(false) == 4 && OnTheMap(true) == 0);
	TestFalse(TEXT("and what to do is said"), Mode->SiegeHelpLine().IsEmpty());

	const int32 Before = Scene.SureItems();
	for (const int32 Index : {2, 0})
	{
		Scene.Fell(Weapons()[Index].Body.Get());
	}
	Scene.Beat();
	TestEqual(TEXT("two are destroyed"), Mode->SiegeGoalLine(), FString(TEXT("Siege weapons: 2 of 4 destroyed")));
	TestEqual(TEXT("**and lie there broken**"), Scene.Wrecks(), 2);
	TestTrue(TEXT("**the map crosses them out**"), OnTheMap(false) == 2 && OnTheMap(true) == 2);
	TestTrue(TEXT("the stairs are still held, and nothing has dropped for the floor"), Mode->StairsSealedBy() == ByTheSiege && Scene.SureItems() == Before);

	// A SAVE AND A LOAD: the floor is made again with all four, and the file says which are destroyed.
	const FCataclysmSavedFloorRuleState Saved = Mode->FloorRuleStateNow();
	TestTrue(TEXT("a save names the two"), Saved.SiegeWeaponsDestroyed.Num() == 2 && Saved.SiegeWeaponsDestroyed.Contains(0) && Saved.SiegeWeaponsDestroyed.Contains(2));
	Mode->GoToFloor(4);
	TestTrue(TEXT("set-up: made again all four stand and no wreck lies there"), Mode->SiegeWeaponsDestroyed() == 0 && Scene.Wrecks() == 0);
	const int32 BeforeTheLoad = Scene.SureItems();
	Mode->RestoreFloorRuleState(Saved);
	Scene.Beat();
	TestTrue(TEXT("**a load destroys the same two**"), Mode->SiegeWeaponsDestroyed() == 2 && !ACataclysmDungeonGameMode::SiegeWeaponStands(Weapons()[0])
			 && !ACataclysmDungeonGameMode::SiegeWeaponStands(Weapons()[2]));
	TestEqual(TEXT("**and they lie there**"), Scene.Wrecks(), 2);
	TestEqual(TEXT("and nothing is paid for it"), Scene.SureItems(), BeforeTheLoad);

	for (const int32 Index : {1, 3})
	{
		Scene.Fell(Weapons()[Index].Body.Get());
	}
	Scene.Beat();
	TestTrue(TEXT("**WITH THE FOURTH THE STAIRS ARE OPEN**"), Mode->StairsSealedBy().IsEmpty());
	TestEqual(TEXT("**and one item has dropped**"), Scene.SureItems(), BeforeTheLoad + 1);
	TestEqual(TEXT("the map keeps its four marks"), OnTheMap(true), 4);

	// THE COMMANDER'S FLOOR: an ordinary last floor for now.
	Mode->GoToFloor(8);
	TestTrue(TEXT("the last floor has neither army nor weapons"), Mode->SiegeArmyStarted() == 0 && Weapons().IsEmpty() && Scene.Wrecks() == 0);
	TestTrue(TEXT("and its boss holds it"), Mode->StairsSealedBy() == TArray<FName>({FName(ACataclysmDungeonGameMode::FloorBossSealKey)}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeWayInTest,
	"Cataclysm.Siege.ABodyWalksThroughTheGapAndRoundEveryWeapon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * In each pit of four floors: the places of a grid of 5 cm where the player's body, 84 cm wide, stands free, asked of the world itself, and
 * which of them are reached from before the gap. All four sides of every weapon are, INSIDE its bank: a place in the gap is none of them. And
 * from each of them the shortest basic attack, 150 cm, reaches the weapon. Prints "SIEGE PITS".
 */
bool FCataclysmSiegeWayInTest::RunTest(const FString&)
{
	using namespace CataclysmSiegeTest;
	const FSiegeScene Scene(*this, 4, 0.0f);
	if (!Scene.bUsable)
	{
		return false;
	}
	constexpr double Step = 5.0;
	constexpr float ShortestAttackCm = 150.0f;
	constexpr double Cell = FCataclysmFloorGenerator::CellSizeCm;
	int32 NoWayIn = 0;
	int32 OutOfReach = 0;
	double FarthestBlow = 0.0;
	TMap<ECataclysmSiegeWeapon, int32> Sides;
	FString Told;
	for (int32 Floor = 4; Floor <= 7; ++Floor)
	{
		if (Floor > 4)
		{
			Scene.Mode->GoToFloor(Floor);
		}
		const FCataclysmFloorPlan& Plan = Scene.Mode->CurrentFloor->GetPlan();
		for (int32 Index = 0; Index < Scene.Mode->SiegeWeaponsNow().Num(); ++Index)
		{
			const ACataclysmDungeonGameMode::FSiegeWeaponHere& Weapon = Scene.Mode->SiegeWeaponsNow()[Index];
			const FIntRect& Pit = Plan.Field.Pits[Index];
			const FVector Middle = Scene.Mode->CurrentFloor->WorldOfCell(Pit.Min) + FVector((Pit.Width() - 1) * Cell * 0.5, (Pit.Height() - 1) * Cell * 0.5, 0.0);
			const double Reach = Pit.Width() * Cell * 0.5 + 150.0; // To 150 cm before the gap, and as far on the other sides, which its bank shuts.
			const int32 Wide = FMath::FloorToInt32(2.0 * Reach / Step) + 1;
			TArray<uint8> Is;
			Is.Init(0, Wide * Wide);
			for (int32 Y = 0; Y < Wide; ++Y)
			{
				for (int32 X = 0; X < Wide; ++X)
				{
					const FVector At = Middle + FVector(X * Step - Reach, Y * Step - Reach, 95.0);
					// WITHIN ITS OWN PIT, and before it in the gap's line only: outside is the field, whose things are another test's.
					const bool bHere = FMath::Abs(At.Y - Middle.Y) < Pit.Height() * Cell * 0.5 && At.X < Middle.X + Pit.Width() * Cell * 0.5
						&& (At.X > Middle.X - Pit.Width() * Cell * 0.5 || FMath::Abs(At.Y - Middle.Y) < FCataclysmSiege::GapCm * 0.5);
					Is[Y * Wide + X] = bHere && !Scene.World->OverlapBlockingTestByProfile(At, FQuat::Identity, TEXT("Pawn"), FCollisionShape::MakeCapsule(ACataclysmPlayerCharacter::CapsuleRadiusCm(), 88.0f)) ? 1 : 0;
				}
			}
			// FROM BEFORE THE GAP.
			TArray<FIntPoint> Open;
			for (int32 Y = 0; Y < Wide; ++Y)
			{
				if (Is[Y * Wide] == 1)
				{
					Is[Y * Wide] = 2;
					Open.Add(FIntPoint(0, Y));
				}
			}
			while (!Open.IsEmpty())
			{
				const FIntPoint Here = Open.Pop();
				for (const FIntPoint& Way : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
				{
					const FIntPoint There = Here + Way;
					if (There.X >= 0 && There.Y >= 0 && There.X < Wide && There.Y < Wide && Is[There.Y * Wide + There.X] == 1)
					{
						Is[There.Y * Wide + There.X] = 2;
						Open.Add(There);
					}
				}
			}
			// WHICH SIDES OF IT ONE REACHES: straight out from its middle to where the bank begins, which is before the gap too.
			const double Inside = FCataclysmFieldStanding::BankStopsFromCm(Weapon.Kind == ECataclysmSiegeWeapon::Trebuchet);
			int32 Reached = 0;
			const FIntPoint At(FMath::RoundToInt32((Weapon.Where.X - Middle.X + Reach) / Step), FMath::RoundToInt32((Weapon.Where.Y - Middle.Y + Reach) / Step));
			for (const FIntPoint& Way : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				for (FIntPoint On = At; On.X >= 0 && On.Y >= 0 && On.X < Wide && On.Y < Wide; On += Way)
				{
					const FVector Stands = Middle + FVector(On.X * Step - Reach, On.Y * Step - Reach, 95.0);
					if (FMath::Max(FMath::Abs(Stands.X - Middle.X), FMath::Abs(Stands.Y - Middle.Y)) > Inside)
					{
						break;
					}
					if (Is[On.Y * Wide + On.X] == 2)
					{
						++Reached;
						const double Blow = FVector::Dist2D(Stands, Weapon.Where) - Weapon.Body->EdgeTowardCm(Stands);
						FarthestBlow = FMath::Max(FarthestBlow, Blow);
						OutOfReach += Blow <= ShortestAttackCm ? 0 : 1;
						break;
					}
				}
			}
			NoWayIn += Reached == 0 ? 1 : 0;
			int32& Least = Sides.FindOrAdd(Weapon.Kind, 4);
			Least = FMath::Min(Least, Reached);
			Told += FString::Printf(TEXT("floor %d %s %d sides; "), Floor, *FCataclysmSiege::Title(Weapon.Kind).ToString(), Reached);
		}
	}
	AddInfo(FString::Printf(TEXT("SIEGE PITS: %sfrom the nearest places a blow has to go at most %.0f cm"), *Told, FarthestBlow));
	TestEqual(TEXT("**sides from which a blow of 150 cm does not reach the weapon**"), OutOfReach, 0);
	TestEqual(TEXT("**weapons one does not get to**"), NoWayIn, 0);
	TestEqual(TEXT("set-up: all three kinds were seen"), Sides.Num(), 3);
	for (const TPair<ECataclysmSiegeWeapon, int32>& One : Sides)
	{
		TestEqual(FString::Printf(TEXT("**the sides of a %s one walks to**"), *FCataclysmSiege::Title(One.Key).ToString()), One.Value, 4);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeWreckTest,
	"Cataclysm.Siege.AWreckStopsNobodyWhereTheWholeWeaponDidNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSiegeWreckTest::RunTest(const FString&)
{
	for (int32 Number = 0; Number < static_cast<int32>(ECataclysmSiegeWeapon::Count); ++Number)
	{
		const FString Name = FCataclysmSiege::PieceName(static_cast<ECataclysmSiegeWeapon>(Number));
		const FCataclysmFieldPieceRow* const Whole = CataclysmFieldPieces::Find(*Name);
		const FCataclysmFieldPieceRow* const Broken = CataclysmFieldPieces::Find(*(Name + TEXT("_broken")));
		if (!TestTrue(Name + TEXT(" has both its pieces"), Whole && Broken))
		{
			return false;
		}
		const TArray<FCataclysmFieldPieceStop> Left = FCataclysmSiegeBody::StopsOfAWreck(*Whole, *Broken);
		int32 New = 0;
		for (const FCataclysmFieldPieceStop& One : Left)
		{
			New += Algo::AnyOf(Whole->Stops, [&One](const FCataclysmFieldPieceStop& Was)
			{
				return FMath::Abs(One.Middle.X - Was.Middle.X) + One.Half.X <= Was.Half.X + 0.1 && FMath::Abs(One.Middle.Y - Was.Middle.Y) + One.Half.Y <= Was.Half.Y + 0.1;
			}) ? 0 : 1;
		}
		TestTrue(Name + TEXT(": its wreck still stops a body"), Left.Num() > 0);
		TestEqual(Name + TEXT(": **blocks of it where there was none**"), New, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeReachTest,
	"Cataclysm.Siege.WhoeverStandsAtAWeaponsEdgeReachesItFromEverySide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * From 24 sides of each weapon, as near as its blocks let a body 66 cm wide stand: a blow that reaches 60 cm finds it, the player's as the
 * minions'. Measured to its middle, a minion would have stood at the trebuchet's end for ever and struck at nothing. Prints "SIEGE REACH".
 */
bool FCataclysmSiegeReachTest::RunTest(const FString&)
{
	using namespace CataclysmSiegeTest;
	const FSiegeScene Scene(*this, 4, 0.0f);
	if (!Scene.bUsable)
	{
		return false;
	}
	constexpr float Short = 60.0f;
	// WHOEVER LOOKS FOR A PLACE is not in his own way.
	const FCollisionQueryParams ButThePlayer(FName(TEXT("SiegeReach")), /*bInTraceComplex=*/false, Scene.Player);
	FString Told;
	for (const ACataclysmDungeonGameMode::FSiegeWeaponHere& One : Scene.Mode->SiegeWeaponsNow())
	{
		ACataclysmSiegeWeaponCharacter* const Weapon = One.Body.Get();
		const FString Name = FCataclysmSiege::Title(One.Kind).ToString();
		if (!TestNotNull(Name + TEXT(": set-up: it stands"), Weapon))
		{
			return false;
		}
		int32 OfThePlayer = 0;
		int32 OfAMinion = 0;
		int32 Found = 0;
		int32 Walked = 0;
		double Furthest = 0.0;
		for (int32 Side = 0; Side < 24; ++Side)
		{
			const FVector Out = FRotator(0.0, 15.0 * Side, 0.0).Vector();
			double Far = 0.0;
			FVector Stands = One.Where;
			do
			{
				Far += 4.0;
				Stands = One.Where + Out * Far + FVector(0.0, 0.0, 95.0);
			}
			while (Far < 700.0 && Scene.World->OverlapBlockingTestByProfile(Stands, FQuat::Identity, TEXT("Pawn"), FCollisionShape::MakeCapsule(33.0f, 88.0f), ButThePlayer));
			Furthest = FMath::Max(Furthest, Far);
			Scene.Player->SetActorLocation(Stands);
			OfThePlayer += UCataclysmBasicAttack::TargetIsInReach(Scene.Player, Weapon, Short) ? 1 : 0;
			OfAMinion += FVector::Dist2D(Stands, Weapon->GetActorLocation()) <= Short + FCataclysmPlacedThingRoom::SolidRadiusToward(Weapon, Stands) ? 1 : 0;
			// AND THE WALK TO IT ENDS ON OPEN GROUND before its edge: sent to its middle, a follower would be refused the way.
			const FVector Goal = Weapon->GroundBefore(One.Where + Out * 1500.0 + FVector(0.0, 0.0, 95.0));
			Walked += !Scene.World->OverlapBlockingTestByProfile(Goal, FQuat::Identity, TEXT("Pawn"), FCollisionShape::MakeCapsule(20.0f, 88.0f), ButThePlayer) ? 1 : 0;
			Found += UCataclysmTargeting::FindEnemiesInSphere(Scene.World, Scene.Player, Stands, Short).Contains(Weapon) ? 1 : 0;
		}
		Told += FString::Printf(TEXT("%s %d, %d, %d of 24, stood up to %.0f cm from its middle; "), *Name, OfThePlayer, OfAMinion, Found, Furthest);
		TestEqual(Name + TEXT(": **sides the player reaches it from**"), OfThePlayer, 24);
		TestEqual(Name + TEXT(": **sides a minion reaches it from**"), OfAMinion, 24);
		TestEqual(Name + TEXT(": **sides a search finds it from**"), Found, 24);
		TestEqual(Name + TEXT(": **sides a walk to it ends on open ground**"), Walked, 24);
		// AND NOT FROM A DISTANCE: four metres off its flank a blow strikes nothing.
		Scene.Player->SetActorLocation(One.Where + FVector(0.0, 430.0 + 130.0, 95.0));
		TestFalse(Name + TEXT(": four metres off its flank it is out of reach"), UCataclysmBasicAttack::TargetIsInReach(Scene.Player, Weapon, 200.0f));
	}
	AddInfo(TEXT("SIEGE REACH: ") + Told);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeLeapTest,
	"Cataclysm.Siege.ALeapAtAWeaponEndsBesideItsBlocksAndALineThatTouchesThemStrikesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * From 8 sides of each weapon, as near as the player's own body lets him stand: a leap at its middle and a step beside it end on the ground
 * with none of him in a block, and a short thrust at it strikes it. Across the bombard, two metres from its middle, a line strikes it too, and
 * one past its end does not. Its targets are no higher than it is.
 */
bool FCataclysmSiegeLeapTest::RunTest(const FString&)
{
	using namespace CataclysmSiegeTest;
	const FSiegeScene Scene(*this, 4, 0.0f);
	if (!Scene.bUsable)
	{
		return false;
	}
	const float Wide = ACataclysmPlayerCharacter::CapsuleRadiusCm();
	const FCollisionQueryParams ButThePlayer(FName(TEXT("SiegeLeap")), /*bInTraceComplex=*/false, Scene.Player);
	const auto Blocked = [&Scene, &ButThePlayer](const FVector& At, float Radius)
	{
		return Scene.World->OverlapBlockingTestByProfile(At + FVector(0.0, 0.0, 5.0), FQuat::Identity, TEXT("Pawn"), FCollisionShape::MakeCapsule(Radius, 88.0f), ButThePlayer);
	};
	TSet<ECataclysmSiegeWeapon> Seen;
	for (const ACataclysmDungeonGameMode::FSiegeWeaponHere& One : Scene.Mode->SiegeWeaponsNow())
	{
		ACataclysmSiegeWeaponCharacter* const Weapon = One.Body.Get();
		const FString Name = FCataclysmSiege::Title(One.Kind).ToString();
		if (!TestNotNull(Name + TEXT(": set-up: it stands"), Weapon))
		{
			return false;
		}
		Seen.Add(One.Kind);
		const FVector Middle = Weapon->GetActorLocation();
		const auto FreeOfIt = [Weapon, &Middle](const FVector& At) { return FVector::Dist2D(At, Middle) - Weapon->EdgeTowardCm(At); };
		for (int32 Side = 0; Side < 8; ++Side)
		{
			const FVector Out = FRotator(0.0, 45.0 * Side, 0.0).Vector();
			const FString From = FString::Printf(TEXT("%s from %d degrees: "), *Name, 45 * Side);
			double Far = 0.0;
			do
			{
				Far += 2.0;
				Scene.StandAt(One.Where + Out * Far);
			}
			while (Far < 700.0 && Blocked(Scene.Player->GetActorLocation(), Wide + 0.5f));
			const FVector Stands = Scene.Player->GetActorLocation();
			if (!TestTrue(From + TEXT("set-up: a place to stand"), Far < 700.0))
			{
				continue;
			}
			const auto EndsWell = [&](const TCHAR* What)
			{
				const FVector Ended = Scene.Player->GetActorLocation();
				TestTrue(From + What + TEXT(" ends on the ground"), UCataclysmMovement::IsOnGround(Scene.World, Ended));
				TestTrue(FString::Printf(TEXT("%s**%s ends before its blocks** (%.1f cm from them)"), *From, What, FreeOfIt(Ended)), FreeOfIt(Ended) >= Wide - 0.2);
				TestFalse(From + What + TEXT(" ends in nothing that stops him"), Blocked(Ended, Wide - 1.0f));
			};
			UCataclysmMovement::BlinkThroughEnemies(Scene.Player, FVector(Middle.X - Stands.X, Middle.Y - Stands.Y, 0.0), /*bCrossesTheEdge=*/true);
			EndsWell(TEXT("a leap"));
			Scene.Player->SetActorLocation(Stands);
			UCataclysmMovement::PlaceBeside(Scene.Player, Weapon);
			EndsWell(TEXT("a step beside it"));
			Scene.Player->SetActorLocation(Stands);
			TestTrue(From + TEXT("**a thrust of 150 cm strikes it**"), UCataclysmTargeting::FindEnemiesInLine(Scene.World, Scene.Player, Stands, Stands - Out * 150.0, 50.0f).Contains(Weapon));
		}
		TestTrue(Name + TEXT(": **the place behind it is before its blocks**"), FreeOfIt(UCataclysmMovement::SpotBehind(Scene.Player, Weapon)) >= Wide - 0.2);

		double High = 0.0;
		for (const UBoxComponent* const Target : Weapon->Body().Targets)
		{
			High = FMath::Max(High, 2.0 * Target->GetUnscaledBoxExtent().Z);
		}
		const FCataclysmFieldPieceRow* const Row = CataclysmFieldPieces::Find(FCataclysmSiege::PieceName(One.Kind));
		TestTrue(FString::Printf(TEXT("%s: **what one aims at is no higher than it is** (%.0f cm)"), *Name, High), Row && High > 100.0 && High <= FMath::Min(Row->High.Z, 260.0) + 0.1);

		if (One.Kind == ECataclysmSiegeWeapon::Bombard)
		{
			const FVector Along = Weapon->GetActorForwardVector();
			const FVector Across = Weapon->GetActorRightVector() * 400.0;
			const auto Strikes = [&](double From)
			{
				return UCataclysmTargeting::FindEnemiesInLine(Scene.World, Scene.Player, Middle + Along * From - Across, Middle + Along * From + Across, 20.0f).Contains(Weapon);
			};
			TestTrue(TEXT("**a line across the bombard, two metres from its middle, strikes it**"), Strikes(200.0));
			TestFalse(TEXT("**and one past its end does not**"), Strikes(Weapon->EdgeTowardCm(Middle + Along * 2000.0) + 80.0));
		}
	}
	TestEqual(TEXT("set-up: all three kinds were seen"), Seen.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeFlamesTest,
	"Cataclysm.Siege.TheTrebuchetsFlamesGoWithTheFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Its shot has burned for a second when the player goes to the next floor. */
bool FCataclysmSiegeFlamesTest::RunTest(const FString&)
{
	using namespace CataclysmSiegeTest;
	const FSiegeScene Scene(*this, 4, 0.0f);
	if (!Scene.bUsable)
	{
		return false;
	}
	const FVector At = Scene.Mode->CurrentFloor->EntranceWorld();
	ACataclysmSiegeWeaponCharacter* const Weapon = ACataclysmSiegeWeaponCharacter::Raise(Scene.World, ECataclysmSiegeWeapon::Trebuchet, At + FVector(3000.0, 0.0, 0.0));
	ACataclysmSiegeShot* const Shot = Weapon ? ACataclysmSiegeShot::Begin(*Weapon, At, 1.0f, FName(TEXT("Physical"))) : nullptr;
	if (!TestNotNull(TEXT("set-up: a shot"), Shot))
	{
		return false;
	}
	Scene.MakeThePlayerWhole();
	for (float Now = 0.0f; Now < ACataclysmSiegeShot::SecondsToTheLastLanding(ECataclysmSiegeWeapon::Trebuchet) + 1.0f; Now += 0.02f)
	{
		Shot->Advance(0.02f);
	}
	TestTrue(TEXT("set-up: it burns"), Shot->IsBurning());
	const TWeakObjectPtr<const UNiagaraComponent> Flames(Shot->FlamesNow());
	const TWeakObjectPtr<ACataclysmSiegeShot> Gone(Shot);
	const bool bDrawn = Flames.IsValid();
	TestTrue(TEXT("set-up: the next floor"), Scene.Mode->GoToFloor(5));
	TestFalse(TEXT("**the shot is gone**"), Gone.IsValid());
	if (bDrawn)
	{
		TestFalse(TEXT("**and so are its flames, at once**"), Flames.IsValid());
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("nothing is drawn here, so that the flames themselves go is not checked; that the shot goes is"));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegePoseTest,
	"Cataclysm.Siege.AWeaponMovesAsItFiresLetsGoWhereItsShotBeginsAndComesToRestAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The movement as numbers, 240 to the second, and what flies off a weapon that bursts. */
bool FCataclysmSiegePoseTest::RunTest(const FString&)
{
	using Pose = FCataclysmSiegePose;
	for (int32 Number = 0; Number < static_cast<int32>(ECataclysmSiegeWeapon::Count); ++Number)
	{
		const ECataclysmSiegeWeapon Kind = static_cast<ECataclysmSiegeWeapon>(Number);
		const FString Name = FCataclysmSiege::PieceName(Kind);
		const Pose Rest = Pose::At(Kind, -100.0);
		TestTrue(Name + TEXT(" at rest is as it was made, and loaded"), Rest.KickCm == 0.0 && Rest.ArmPitch == 0.0 && Rest.WeightPitch == 0.0 && Rest.bLoaded && Rest.bHooked);
		TestTrue(Name + TEXT(": **it has begun before the shot is to leave, never before the circle lies there**"), Pose::BeginsBefore(Kind) <= ACataclysmSiegeShot::LeavesAt(Kind));
		const Pose Again = Pose::At(Kind, FCataclysmSiege::Shot(Kind).PauseSeconds);
		TestTrue(Name + TEXT(": **and it is ready again when it may fire again**"), Again.KickCm < 0.5 && FMath::Abs(Again.ArmPitch) < 0.5 && (Again.bLoaded || Kind == ECataclysmSiegeWeapon::Bombard));
		double Kicked = 0.0;
		double Turned = 0.0;
		double Jump = 0.0;
		Pose Last = Rest;
		for (int32 Step = -240; Step <= 240 * 10; ++Step)
		{
			const Pose Now = Pose::At(Kind, Step / 240.0);
			Kicked = FMath::Max(Kicked, Now.KickCm);
			Turned = FMath::Max(Turned, -Now.ArmPitch);
			Jump = FMath::Max(Jump, FMath::Abs(Now.ArmPitch - Last.ArmPitch));
			Jump = FMath::Max(Jump, FMath::Abs(FMath::FindDeltaAngleDegrees(Last.SlingPitch, Now.SlingPitch)));
			Jump = FMath::Max(Jump, FMath::Abs(Now.WeightPitch - Last.WeightPitch));
			Last = Now;
		}
		TestTrue(FString::Printf(TEXT("%s: nothing of it jumps, %.1f degrees at the most in a 240th of a second"), *Name, Jump), Jump < 6.0);
		TestTrue(Name + TEXT(": **in the end it is at rest**"), Last.KickCm == 0.0 && Last.ArmPitch == 0.0 && Last.bLoaded);
		if (Kind == ECataclysmSiegeWeapon::Bombard)
		{
			TestEqual(TEXT("**the bombard is kicked back 40 cm**"), Kicked, 40.0, 0.5);
			continue;
		}
		TestTrue(Name + TEXT(": **its arm strikes**"), Turned > 70.0);
		// WHERE WHAT IT THROWS LIES in the last moment is where the shot begins.
		const Pose Lets = Pose::At(Kind, -0.0001);
		const FVector Load = Kind == ECataclysmSiegeWeapon::Catapult ? Pose::Turned(Pose::CatapultAxle, Lets.ArmPitch, Pose::CatapultStone)
			: Pose::Turned(Pose::TrebuchetAxle, Lets.ArmPitch, Pose::TrebuchetTip) + FRotator(Lets.SlingPitch, 0.0, 0.0).RotateVector(FVector(Pose::SlingCm, 0.0, 0.0));
		TestTrue(Name + TEXT(": **its shot begins where it lay**"), FVector::Dist(Load, Pose::Leaves(Kind)) < 10.0);
		TestTrue(Name + TEXT(": and nothing it throws is in the ground"), Pose::Leaves(Kind).Z > 200.0);
	}
	// WHAT FLIES OFF ONE THAT BURSTS lies within its pit, short of the bank.
	constexpr double Room = 0.5 * 3.0 * FCataclysmFloorGenerator::CellSizeCm;
	for (int32 Number = 0; Number < static_cast<int32>(ECataclysmSiegeWeapon::Count); ++Number)
	{
		for (int32 Seed = 0; Seed < 40; ++Seed)
		{
			const TArray<ACataclysmSiegeWreck::FThrown> Flies = ACataclysmSiegeWreck::WhatFlies(static_cast<ECataclysmSiegeWeapon>(Number), Seed);
			const bool bAllInside = !Flies.ContainsByPredicate([](const ACataclysmSiegeWreck::FThrown& One) { return FMath::Abs(One.To.X) > Room - 120.0 || FMath::Abs(One.To.Y) > Room - 120.0 || One.To.Z > 30.0; });
			if (Flies.Num() < 8 || !bAllInside)
			{
				AddError(FString::Printf(TEXT("weapon %d, seed %d: %d things fly, and one lies in the bank or in the air"), Number, Seed, Flies.Num()));
				return false;
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeFilesTest,
	"Cataclysm.Siege.EveryPartAndEffectOfTheSiegesWeaponsIsThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** WITHOUT ITS FILE a part is missing and an effect is not drawn, and nothing in play would say so. */
bool FCataclysmSiegeFilesTest::RunTest(const FString&)
{
	for (int32 Number = 0; Number < static_cast<int32>(ECataclysmSiegeWeapon::Count); ++Number)
	{
		const ECataclysmSiegeWeapon Kind = static_cast<ECataclysmSiegeWeapon>(Number);
		const TArray<FString> Files = FCataclysmSiegeEffects::FilesOf(Kind);
		for (const FString& File : Files)
		{
			TestNotNull(File, FSoftObjectPath(File).TryLoad());
		}
		// WHAT FLIES OFF AS IT BURSTS IS ASKED FOR WITH THE REST, before the weapon stands: a part asked for first then would be missing that once.
		for (const ACataclysmSiegeWreck::FThrown& One : ACataclysmSiegeWreck::WhatFlies(Kind, 7))
		{
			TestTrue(FString(TEXT("**loaded ahead:** ")) + One.Part, Files.Contains(FCataclysmSiegeEffects::Model(One.Part)));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeShotTest,
	"Cataclysm.Siege.AShotStrikesWhoStandsInItsCircleOnceAndNobodyElse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A shot of each kind, with the player in its circle, a step outside it, and with the weapon destroyed before it fires. Prints "SIEGE SHOTS". */
bool FCataclysmSiegeShotTest::RunTest(const FString&)
{
	using namespace CataclysmSiegeTest;
	const FSiegeScene Scene(*this, 4, 0.0f);
	if (!Scene.bUsable || !TestEqual(TEXT("set-up: four weapons"), Scene.Mode->SiegeWeaponsNow().Num(), 4))
	{
		return false;
	}
	constexpr float Hit = 1000.0f;
	const FVector At = Scene.Mode->CurrentFloor->EntranceWorld();
	FString Told;
	for (int32 Number = 0; Number < static_cast<int32>(ECataclysmSiegeWeapon::Count); ++Number)
	{
		const ECataclysmSiegeWeapon Kind = static_cast<ECataclysmSiegeWeapon>(Number);
		const FCataclysmSiegeShotRow& Row = FCataclysmSiege::Shot(Kind);
		const FString Name = FCataclysmSiege::Title(Kind).ToString();
		const auto Weapon = [&Scene, Kind, At]()
		{
			return ACataclysmSiegeWeaponCharacter::Raise(Scene.World, Kind, At + FVector(3000.0, 0.0, 0.0));
		};
		// THE LAST CIRCLE'S LANDING WITH A LITTLE MORE, in steps of a frame.
		const auto Fire = [&](const FVector& Stands, bool bDestroyedFirst, float Beyond, float NearASpire = 1.0f)
		{
			Scene.MakeThePlayerWhole();
			Scene.StandAt(Stands);
			ACataclysmSiegeWeaponCharacter* const Of = Weapon();
			ACataclysmSiegeShot* const Shot = Of ? ACataclysmSiegeShot::Begin(*Of, At, Hit, FName(TEXT("Physical"))) : nullptr;
			if (!TestNotNull(Name + TEXT(": a shot"), Shot))
			{
				return 0.0f;
			}
			TestEqual(Name + TEXT(": its circles"), Shot->Circles().Num(), Row.Pieces);
			Of->SetSpireDamageMultiplier(NearASpire);
			if (bDestroyedFirst)
			{
				Of->Destroy();
			}
			const float Long = ACataclysmSiegeShot::SecondsToTheLastLanding(Kind);
			float BeforeItLands = 0.0f;
			for (float Now = 0.0f; Now < Long + Beyond; Now += 0.02f)
			{
				Shot->Advance(0.02f);
				if (Now + 0.06f < Row.WarningSeconds)
				{
					BeforeItLands = 1000000.0f - Scene.HealthOf(Scene.Player);
				}
			}
			TestEqual(Name + TEXT(": nothing before it lands"), BeforeItLands, 0.0f);
			TestFalse(Name + TEXT(": it is over"), Shot->IsUnderWay());
			const float Lost = 1000000.0f - Scene.HealthOf(Scene.Player);
			// WHO THE MINIONS TURN ON is the weapon, which one can fight, and nothing without a body (from play, 2027-01-01).
			const UCataclysmMinionThreat* const Threat = UCataclysmMinionThreat::In(Scene.World);
			if (Lost > 0.0f && !bDestroyedFirst && TestNotNull(TEXT("set-up: the minions' threat"), Threat))
			{
				TestTrue(Name + TEXT(": **who it has struck has the weapon itself for an enemy**"), Threat->ThreatOf(Scene.Player, Of).AgainstPlayer > 0.0f);
			}
			Shot->TakeAway();
			if (IsValid(Of))
			{
				Of->Destroy();
			}
			return Lost;
		};
		const float In = Fire(At, false, 0.1f);
		const float Outside = Fire(At + FVector(Row.RadiusCm + 150.0, 0.0, 0.0), false, 4.0f);
		const float Destroyed = Fire(At, true, 4.0f);
		Told += FString::Printf(TEXT("%s %.0f of %.0f; "), *Name, In, Hit * Row.Damage);
		TestTrue(Name + TEXT(": **who stands in it is struck**"), In > 0.3f * Hit * Row.Damage);
		TestTrue(Name + TEXT(": **and by one piece, not by more**"), In <= 1.3f * Hit * Row.Damage);
		TestTrue(Name + TEXT(": **a rule that raises every enemy's damage raises its shot's, as Golden Spires**"), Fire(At, false, 0.1f, 1.2f) > 1.1f * In);
		TestEqual(Name + TEXT(": **who has left it is not**"), Outside, 0.0f);
		TestEqual(Name + TEXT(": **and nothing comes of a weapon destroyed before it fires**"), Destroyed, 0.0f);
		if (Row.BurnSeconds > 0.0f)
		{
			const float Burnt = Fire(At, false, Row.BurnSeconds + 1.0f) - In;
			Told += FString::Printf(TEXT("and %.0f of %.0f burnt; "), Burnt, Hit * Row.BurnASecond * Row.BurnSeconds);
			TestTrue(Name + TEXT(": **its flames burn who stays**"), Burnt > 0.3f * Hit * Row.BurnASecond * Row.BurnSeconds && Burnt < 1.3f * Hit * Row.BurnASecond * Row.BurnSeconds);
		}
	}
	AddInfo(TEXT("SIEGE SHOTS: ") + Told);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeFireTest,
	"Cataclysm.Siege.NoWeaponFiresBeforeFiveSecondsAndNeverTwoAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A minute of floor 4, the player standing within reach of a weapon, and in its pit. Prints "SIEGE FIRE". */
bool FCataclysmSiegeFireTest::RunTest(const FString&)
{
	using namespace CataclysmSiegeTest;
	const FSiegeScene Scene(*this, 4, 0.0f);
	if (!Scene.bUsable || !TestEqual(TEXT("set-up: four weapons"), Scene.Mode->SiegeWeaponsNow().Num(), 4))
	{
		return false;
	}
	ACataclysmDungeonGameMode* const Mode = Scene.Mode;
	const FVector Before = Mode->SiegeWeaponsNow()[0].Where - FVector(2000.0, 0.0, 0.0);
	float First = -1.0f;
	float Now = 0.0f;
	int32 Shots = 0;
	int32 TwoAtOnce = 0;
	const ACataclysmSiegeShot* Last = nullptr;
	for (; Now < 60.0f; Now += ACataclysmDungeonGameMode::SecondsBetweenWaveChecks)
	{
		Scene.MakeThePlayerWhole();
		Scene.StandAt(Before);
		Scene.Beat();
		int32 UnderWay = 0;
		for (TActorIterator<ACataclysmSiegeShot> It(Scene.World); It; ++It)
		{
			UnderWay += IsValid(*It) && It->IsUnderWay() ? 1 : 0;
		}
		TwoAtOnce += UnderWay > 1 ? 1 : 0;
		const ACataclysmSiegeShot* const Shot = Mode->SiegeShotNow();
		if (Shot && Shot != Last)
		{
			++Shots;
			First = First < 0.0f ? Now : First;
		}
		Last = Shot ? Shot : Last;
	}
	AddInfo(FString::Printf(TEXT("SIEGE FIRE: the first after %.2f s, %d in a minute"), First, Shots));
	TestTrue(TEXT("**the first comes after five seconds and not long after**"), First >= FCataclysmSiege::QuietSeconds - 0.5f && First < FCataclysmSiege::QuietSeconds + 1.0f);
	TestTrue(TEXT("and more follow"), Shots >= 4);
	TestEqual(TEXT("**beats with two shots under way**"), TwoAtOnce, 0);

	// ONCE ALL ARE DESTROYED NOTHING FIRES.
	for (const ACataclysmDungeonGameMode::FSiegeWeaponHere& One : Mode->SiegeWeaponsNow())
	{
		Scene.Fell(One.Body.Get());
	}
	Scene.Beat(4.0f);
	TestNull(TEXT("**with all destroyed none is under way**"), Mode->SiegeShotNow());
	Scene.Beat(20.0f);
	TestNull(TEXT("nor later"), Mode->SiegeShotNow());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSiegeLineTest,
	"Cataclysm.Siege.TheConsoleLineOpensAnyOfItsFloorsAndTheMapSaysWhatWaits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** "6 2 77 yes" walks floor 6 of a siege of eight at tier 2. A line without a floor is answered with how it is written. Prints "SIEGE LINE". */
bool FCataclysmSiegeLineTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();
	World->SetGameInstance(Instance);
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("set-up: a dungeon game mode"), Mode))
	{
		return false;
	}
	for (const TCHAR* const Wrong : {TEXT("9"), TEXT("0"), TEXT("yes")})
	{
		TestEqual(FString::Printf(TEXT("'%s' is no floor of it"), Wrong), FCataclysmOpenDungeon::OpenTheSiege(World, {Wrong}), FCataclysmOpenDungeon::SiegeUsageText());
	}
	TestNull(TEXT("and no run was begun for it"), UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone=*/false));
	const FString Said = FCataclysmOpenDungeon::OpenTheSiege(World, {TEXT("6"), TEXT("2"), TEXT("77"), TEXT("yes")});
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone=*/false);
	const FCataclysmDungeon* Walked = Run ? Run->FindDungeon(Mode->EmpireDungeonId) : nullptr;
	if (!TestNotNull(TEXT("a dungeon is walked"), Walked))
	{
		return false;
	}
	const FString OnTheMap = UCataclysmEmpireMapLayout::CityDetailDungeonLine(Run, Walked->DungeonId);
	AddInfo(FString::Printf(TEXT("SIEGE LINE: %s | %s"), *Said, *OnTheMap));
	TestTrue(TEXT("**it is the siege, of eight floors**"), Walked->IsTheSiege() && Walked->Floors == 8);
	TestEqual(TEXT("**on its sixth**"), Mode->FloorNumber, 6);
	TestEqual(TEXT("with its weapons"), Mode->SiegeWeaponsNow().Num(), 4);
	TestTrue(TEXT("**the map says what waits**"), OnTheMap.Contains(TEXT("8 floors: the army, the siege weapons, their commander")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
