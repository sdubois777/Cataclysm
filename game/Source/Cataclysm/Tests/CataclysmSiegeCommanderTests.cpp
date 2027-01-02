// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmCastEffect.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmCommanderOrders.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Character/CataclysmSiegeCommanderCharacter.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmCommandersField.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmDungeonModifierTable.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFieldPieces.h"
#include "Dungeon/CataclysmFieldStanding.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmSupplyWagon.h"
#include "Empire/CataclysmDungeonModifier.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/Material.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmVoidNexusFixture.h"

/** The Siege Commander, the boss of War's Quest dungeon, his field and his orders. 2027-01-01. */
namespace CataclysmSiegeCommanderTest
{
	using FHisField = FCataclysmCommandersField;
	using FGround = FCataclysmCommanderGround;
	using FOrders = FCataclysmCommanderOrders;
	using FCommander = ACataclysmSiegeCommanderCharacter;
	using CataclysmVoidNexusTest::IsSameLoss;
	using CataclysmVoidNexusTest::WoundTo;

	/** The player's own body, and the one the design measures gaps with. */
	constexpr float PlayersRadiusCm = 42.0f;
	constexpr float GapsBodyCm = 33.0f;

	FCataclysmFloorPlan FieldOf(int32 Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.Layout = ECataclysmFloorLayout::WarField;
		Request.Siege = ECataclysmSiegePart::Commander;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	/** A field of 52 by 36 m from nought. */
	FGround GroundAlone()
	{
		FGround Ground;
		Ground.High = FVector2D(FHisField::Length * 400.0, FHisField::Across * 400.0);
		return Ground;
	}

	/** The last floor of a Quest dungeon of War over the battlefield, entered by a player, as the game fills one. */
	struct FFight
	{
		FFight(FAutomationTestBase& Test, ECataclysmDungeonType Type = ECataclysmDungeonType::Quest, int32 OnFloor = UCataclysmSurgeScheduler::SiegeFloors)
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!Test.TestNotNull(TEXT("set-up: a test world"), World))
			{
				return;
			}
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			ACataclysmPlayerCharacter* Hero = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			ACataclysmDungeonGameMode* Made = World->SpawnActor<ACataclysmDungeonGameMode>();
			UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
			if (!Test.TestTrue(TEXT("set-up: a player and a game mode"), State && Controller && Hero && Made && Run))
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Hero);
			const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten;
			Run->Begin(1);
			Run->AdvanceDay();
			Made->SetEmpireRunForTests(Run);
			Made->StartPlay(); // A game mode is told of a death only once its play has started.
			FCataclysmDungeon* Dungeon = Run->Dungeons.FindByPredicate([](const FCataclysmDungeon& One) { return One.SubType != ECataclysmDungeonSubType::CowLevel; });
			if (!Test.TestNotNull(TEXT("set-up: a dungeon"), Dungeon))
			{
				return;
			}
			Dungeon->Floors = UCataclysmSurgeScheduler::SiegeFloors;
			Dungeon->Type = Type;
			Dungeon->Cataclysm = ECataclysmType::War;
			Dungeon->SubType = ECataclysmDungeonSubType::Siege;
			Dungeon->Place = ECataclysmDungeonPlace::WarField;
			Dungeon->Modifiers.Reset();
			Dungeon->ModifierScore = 0.0f;
			DungeonId = Dungeon->DungeonId;
			if (!Test.TestTrue(TEXT("set-up: the dungeon was entered"), Made->EnterEmpireDungeon(DungeonId))
				|| !Test.TestTrue(TEXT("set-up: its floor"), OnFloor == 1 || Made->GoToFloor(OnFloor)))
			{
				return;
			}
			Mode = Made;
			Player = Hero;
			FindHim();
		}

		~FFight()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		FFight(const FFight&) = delete;
		FFight& operator=(const FFight&) = delete;

		void FindHim()
		{
			Boss = nullptr;
			for (ACataclysmEnemyCharacter* One : Mode->FloorEnemies)
			{
				Boss = IsValid(One) && One->IsA<FCommander>() ? Cast<FCommander>(One) : Boss;
			}
		}

		/** He alone with a hit worth 100 before his rank, without his brain and, unless asked for, without his squads. */
		bool Ready(FAutomationTestBase& Test, bool bWithSquads = false)
		{
			if (!Test.TestNotNull(TEXT("set-up: the Siege Commander stands"), Boss))
			{
				return false;
			}
			for (ACataclysmEnemyCharacter* One : TArray<ACataclysmEnemyCharacter*>(Mode->FloorEnemies))
			{
				if (!IsValid(One) || One == Boss)
				{
					continue;
				}
				if (bWithSquads)
				{
					One->DetachFromControllerPendingDestroy();
				}
				else
				{
					One->HandleDeath();
				}
			}
			Boss->SetAttackDamage(100.0f);
			Boss->DetachFromControllerPendingDestroy();
			GiveThePlayerHealth();
			Boss->FightSeconds = FOrders::FirstForwardAfterSeconds;
			return true;
		}

		/** Without the modifiers his rank drew. One of them, Phasewalker, takes him three metres away every four seconds, and a test of what he does by himself needs him where he was put. */
		void WithoutWhatHisRankDrew() const
		{
			Boss->ModifierRows.Reset();
			Boss->SetAttackDamage(100.0f);
		}

		void GiveThePlayerHealth() const
		{
			using Vital = UCataclysmVitalAttributeSet;
			using Combat = UCataclysmCombatAttributeSet;
			UAbilitySystemComponent* System = Player->GetAbilitySystemComponent();
			System->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetHealingReceivedReductionAttribute(), 100.0f);
			System->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 1.0e6f);
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), 1.0e6f);
		}

		float LostTo(TFunctionRef<void()> Do) const
		{
			const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
			UAbilitySystemComponent* System = Player->GetAbilitySystemComponent();
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealingReceivedReductionAttribute(), 100.0f);
			const float Before = System->GetNumericAttribute(Health);
			Do();
			return Before - System->GetNumericAttribute(Health);
		}

		/** On the field, by how far from its near end and from its left side. */
		void PutThePlayer(double Along, double Aside) const
		{
			const FGround Ground = Boss->Ground();
			Player->SetActorLocation(FVector(Ground.Low.X + Along, Ground.Low.Y + Aside, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0));
		}

		/** What a blow of a hundred in a hundred takes: his kick, from beside him. */
		float AHit() const
		{
			const FVector Stood = Player->GetActorLocation();
			Player->SetActorLocation(Boss->GetActorLocation() + FVector(-150.0, 0.0, 0.0));
			const float Lost = LostTo([&] { Boss->UseEnemyAbility(FCommander::KickAbility, Player, Boss->GetActorLocation()); });
			Player->SetActorLocation(Stood);
			return Lost;
		}

		/** Time for what he ordered, in steps of a twentieth of a second. */
		void Step(float Seconds, TFunctionRef<void()> Each = [] {}) const
		{
			for (int32 Left = FMath::RoundToInt32(Seconds / 0.05f); Left > 0; --Left)
			{
				Boss->StepWhatHeOrdered(0.05f, /*bFights=*/false);
				Each();
			}
		}

		int32 Marked() const { return CataclysmVoidNexusTest::Warnings(World).Num(); }

		TArray<ACataclysmEnemyCharacter*> Soldiers() const
		{
			TArray<ACataclysmEnemyCharacter*> Found;
			for (ACataclysmEnemyCharacter* One : Mode->FloorEnemies)
			{
				if (IsValid(One) && One != Boss && !UCataclysmSkillEffects::IsDead(One))
				{
					Found.Add(One);
				}
			}
			return Found;
		}

		UWorld* World = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		FCommander* Boss = nullptr;
		int32 DungeonId = INDEX_NONE;
	};
}

#define CATACLYSM_COMMANDER_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderFieldTest, "Cataclysm.SiegeCommander.HisFieldIsOpenMudWithNothingOnItButTheFlagsOfItsStrips")
{
	using namespace CataclysmSiegeCommanderTest;
	int32 Thing = 0, Shut = 0, FewFlags = 0, NotReached = 0, HisStandards = 0;
	for (int32 Seed = 1; Seed <= 12; ++Seed)
	{
		const FCataclysmFloorPlan Plan = FieldOf(Seed);
		const FIntRect Open = FHisField::OpenGround();
		const TSharedPtr<const FCataclysmFieldStanding>& Stands = Plan.FieldStands;
		if (!TestTrue(TEXT("set-up: a field of his"), FHisField::Is(Plan) && Stands.IsValid()))
		{
			return false;
		}
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			Shut += Plan.IsFloor(Plan.CellAt(Index)) != Open.Contains(Plan.CellAt(Index)) ? 1 : 0;
		}
		// WHAT STANDS OVER THE OPEN GROUND, from the grid's middle.
		const FVector2D Low((Open.Min.X - 0.5 * Plan.Width) * 400.0, (Open.Min.Y - 0.5 * Plan.Height) * 400.0), High = Low + FVector2D(5200.0, 3600.0);
		TArray<double> Flags[2];
		for (const FCataclysmFieldStood& One : Stands->Pieces)
		{
			const FVector At = One.Place.GetLocation();
			const bool bBesideHim = At.X > High.X && At.X < High.X + 200.0 && FMath::Abs(At.Y - Low.Y - 1800.0) < 601.0;
			HisStandards += bBesideHim && FString(CataclysmFieldPieces::All()[One.Row].Name).StartsWith(TEXT("standard_")) && One.Place.GetScale3D().X > 0.99 ? 1 : 0;
			if (At.X <= Low.X || At.X >= High.X || At.Y <= Low.Y || At.Y >= High.Y)
			{
				continue;
			}
			const FString Name(CataclysmFieldPieces::All()[One.Row].Name);
			const int32 Border = FMath::IsNearlyEqual(At.Y, Low.Y + 1200.0, 1.0) ? 0 : FMath::IsNearlyEqual(At.Y, Low.Y + 2400.0, 1.0) ? 1 : INDEX_NONE;
			if (Name.StartsWith(TEXT("standard_")) && Border != INDEX_NONE)
			{
				Flags[Border].Add(At.X - Low.X);
			}
			else
			{
				++Thing;
			}
		}
		for (const FCataclysmFieldSolid& One : Stands->Blocked)
		{
			Thing += One.bOnWalkedGround || (One.Foot.X > Low.X && One.Foot.X < High.X && One.Foot.Y > Low.Y && One.Foot.Y < High.Y) ? 1 : 0;
		}
		// FROM THE MIDDLE OF EVERY CELL ALONG THE FIELD, as far as the fight's camera sees: 9.2 m before and 3.9 m behind at the ordinary distance of 8 m.
		const double Wider = FCommander::CameraCm / 800.0;
		for (int32 Cell = 0; Cell < FHisField::Length; ++Cell)
		{
			const double From = (Cell + 0.5) * 400.0;
			for (const TArray<double>& Row : Flags)
			{
				FewFlags += Row.FilterByPredicate([&](double X) { return X > From - 390.0 * Wider && X < From + 920.0 * Wider; }).Num() < 2 ? 1 : 0;
			}
		}
		NotReached += Open.Contains(Plan.Entrance) && Open.Contains(Plan.Exit) && Plan.Exit.X > Plan.Entrance.X + 6 ? 0 : 1;
	}
	TestEqual(TEXT("**cells that are walked and should not be, or the other way round**"), Shut, 0);
	TestEqual(TEXT("**things that stand on the field or stop a body there**"), Thing, 0);
	TestEqual(TEXT("**two standards on each of the twelve fields show the place he commands from**"), HisStandards, 24);
	TestEqual(TEXT("**places from which fewer than two flags of a border are on the screen**"), FewFlags, 0);
	TestEqual(TEXT("fields whose two ends are not far apart on it"), NotReached, 0);
	FCataclysmFloorRequest Ordinary;
	Ordinary.Layout = ECataclysmFloorLayout::WarField;
	TestFalse(TEXT("CONTROL: a field nobody asked to be his is not"), FHisField::Is(FCataclysmFloorGenerator::Generate(Ordinary)));
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderShellsTest, "Cataclysm.SiegeCommander.TheFourShellsFallInALineAwayFromHimAndOneStepsOutSideways")
{
	using namespace CataclysmSiegeCommanderTest;
	const FGround Ground = GroundAlone();
	const FVector2D Him(4400.0, 1800.0), Player(3000.0, 1800.0);
	const TArray<FVector2D> Places = FOrders::ShellPlaces(Ground, Him, Player);
	if (!TestEqual(TEXT("**four shells**"), Places.Num(), 4))
	{
		return false;
	}
	TestTrue(TEXT("**the first where the player stands**"), Places[0].Equals(Player, 0.1));
	for (int32 Shell = 0; Shell < 4; ++Shell)
	{
		TestTrue(TEXT("**and each onward, straight away from him**"), Places[Shell].Equals(Player - FVector2D(500.0 * Shell, 0.0), 0.1));
		// WHO WALKS ON BEFORE THEM at the player's slowest is caught, and who walks aside is not.
		const float At = FOrders::ShellLandsAfter(Shell);
		TestTrue(TEXT("**none reaches who walked aside**"),
			FVector2D::Distance(Player + FVector2D(0.0, FOrders::SlowWalkCmPerSecond * At), Places[Shell]) > FOrders::ShellRadiusCm);
	}
	TestEqual(TEXT("the first after 1.3 s"), FOrders::ShellLandsAfter(0), 1.3f, 0.001f);
	TestEqual(TEXT("the last after 3.4 s"), FOrders::ShellLandsAfter(3), 3.4f, 0.001f);
	const float AtTheThird = FOrders::ShellLandsAfter(2);
	TestTrue(TEXT("who runs on along the line is under the third"), FVector2D::Distance(Player - FVector2D(350.0 * AtTheThird, 0.0), Places[2]) < FOrders::ShellRadiusCm);
	TestEqual(TEXT("**none is fired past the field's end**"), FOrders::ShellPlaces(Ground, Him, FVector2D(700.0, 1800.0)).Num(), 2);
	TestEqual(TEXT("and one always falls on the player"), FOrders::ShellPlaces(Ground, Him, FVector2D(50.0, 1800.0)).Num(), 1);
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderLineTest, "Cataclysm.SiegeCommander.NobodyGetsThroughTheLineOfEightButWhereOneFell")
{
	using namespace CataclysmSiegeCommanderTest;
	const FGround Ground = GroundAlone();
	const float Shield = ACataclysmShieldbearerCharacter::ShieldbearerCapsuleRadius;
	for (int32 Strip = 0; Strip < FGround::Strips; ++Strip)
	{
		const TArray<double> Places = FOrders::ShieldPlaces(Ground, Strip);
		TestEqual(TEXT("eight shields"), Places.Num(), 8);
		const double Left = Strip * 1200.0;
		// WHERE A BODY COULD PASS, by every centimetre across the strip.
		const auto Passes = [&](int32 Dead, float BodyCm)
		{
			TArray<FVector2D> Living;
			for (int32 One = 0; One < Places.Num(); ++One)
			{
				if (One != Dead)
				{
					Living.Add(FVector2D(1000.0, Places[One]));
				}
			}
			int32 Free = 0;
			// WITHIN ITS BORDERS: a body of 66 cm whose middle is on one stands half beside what is marked.
			for (double Y = Left + 10.0; Y <= Left + 1190.0; Y += 1.0)
			{
				Free += FOrders::LineTouches(Living, Shield, FVector2D(1000.0, Y), BodyCm) ? 0 : 1;
			}
			return Free;
		};
		TestEqual(TEXT("**nowhere between eight that stand**"), Passes(INDEX_NONE, GapsBodyCm), 0);
		TArray<FVector2D> All;
		for (const double Place : Places)
		{
			All.Add(FVector2D(1000.0, Place));
		}
		TestFalse(TEXT("**nobody beside the marked twelve metres is touched**"), FOrders::LineTouches(All, Shield, FVector2D(1000.0, Left - 0.5), PlayersRadiusCm)
			|| FOrders::LineTouches(All, Shield, FVector2D(1000.0, Left + 1200.5), PlayersRadiusCm));
		TestTrue(TEXT("and a step inside one is"), FOrders::LineTouches(All, Shield, FVector2D(1000.0, Left + 2.0), PlayersRadiusCm)
			&& FOrders::LineTouches(All, Shield, FVector2D(1000.0, Left + 1198.0), PlayersRadiusCm));
		for (int32 Dead = 0; Dead < 8; ++Dead)
		{
			TestTrue(TEXT("**where one fell a body of 66 cm passes**"), Passes(Dead, GapsBodyCm) >= 30);
			TestTrue(TEXT("**and so does the player's own**"), Passes(Dead, PlayersRadiusCm) >= 20);
		}
	}
	TestFalse(TEXT("who stands in the next strip's middle is not touched"),
		FOrders::LineTouches({FVector2D(1000.0, FOrders::ShieldPlaces(Ground, 0).Last())}, Shield, FVector2D(1000.0, 1800.0), PlayersRadiusCm));
	TestFalse(TEXT("nor who is two metres before it"), FOrders::LineTouches({FVector2D(1000.0, 600.0)}, Shield, FVector2D(800.0, 600.0), PlayersRadiusCm));
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderStripsTest, "Cataclysm.SiegeCommander.TheThreeStripsComeInEveryOrderAndNeverInTheSameTwice")
{
	using namespace CataclysmSiegeCommanderTest;
	FRandomStream Draws(7);
	TArray<int32> Last;
	TSet<int32> Seen;
	int32 Same = 0, Wrong = 0;
	for (int32 Time = 0; Time < 200; ++Time)
	{
		const TArray<int32> Now = FOrders::OrderOfTheStrips(Draws, Last);
		Same += Now == Last ? 1 : 0;
		Wrong += Now.Num() == 3 && Now.Contains(0) && Now.Contains(1) && Now.Contains(2) ? 0 : 1;
		Seen.Add(Now.Num() == 3 ? Now[0] * 9 + Now[1] * 3 + Now[2] : -1);
		Last = Now;
	}
	TestEqual(TEXT("**never the same order twice running**"), Same, 0);
	TestEqual(TEXT("each of the three once"), Wrong, 0);
	TestEqual(TEXT("**and all six orders come**"), Seen.Num(), 6);
	const FGround Ground = GroundAlone();
	TestEqual(TEXT("the left strip"), Ground.StripOf(FVector2D(100.0, 1199.0)), 0);
	TestEqual(TEXT("**a step over the border is the next strip**"), Ground.StripOf(FVector2D(100.0, 1201.0)), 1);
	TestEqual(TEXT("the right one to its edge"), Ground.StripOf(FVector2D(5200.0, 3600.0)), 2);
	TestEqual(TEXT("nothing outside the field"), Ground.StripOf(FVector2D(100.0, 3700.0)), static_cast<int32>(INDEX_NONE));
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderFloorTest, "Cataclysm.SiegeCommander.TheLastFloorOfWarsQuestDungeonIsHisAndHoldsHimAndTwoSquads")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!TestNotNull(TEXT("**the Siege Commander stands on it**"), Fight.Boss))
	{
		return false;
	}
	TestTrue(TEXT("**on the field of his own**"), FHisField::Is(Fight.Mode->CurrentFloor->GetPlan()));
	TestTrue(TEXT("at the Boss rung"), Fight.Boss->RarityStep == ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestTrue(TEXT("**the way on is shut while he lives**"), Fight.Mode->FloorBossNow() == Fight.Boss && Fight.Mode->FloorBossSealsTheStairs());
	TestTrue(TEXT("**and he does not stand in its steps: they are away until he is dead**"),
		Fight.Mode->Stairs && Fight.Mode->Stairs->IsHidden() && !Fight.Mode->Stairs->GetActorEnableCollision());
	const TArray<ACataclysmEnemyCharacter*> Soldiers = Fight.Soldiers();
	TestEqual(TEXT("**nine soldiers and nobody else**"), Soldiers.Num(), FHisField::ShieldSquad().Num() + FHisField::ShooterSquad().Num());
	int32 Paid = 0;
	for (const ACataclysmEnemyCharacter* One : Soldiers)
	{
		Paid += One->PaysForItsDeath() ? 1 : 0;
	}
	TestEqual(TEXT("who pay as any creature does"), Paid, Soldiers.Num());
	TestEqual(TEXT("**in two squads**"), Fight.Boss->SquadsStanding().Num(), 2);

	// A LOAD KNOWS HIM BY HIS ROW AND HIS RUNG.
	FCataclysmSavedCreature Saved;
	Saved.ArchetypeRow = Fight.Boss->ArchetypeRow;
	Saved.RarityStep = Fight.Boss->RarityStep;
	TestTrue(TEXT("**a load puts him back**"), Fight.Mode->ClassToRestore(Saved) == FCommander::StaticClass());
	Saved.RarityStep = FHisField::SquadsRung;
	TestNull(TEXT("CONTROL: and a Gunner of his squads as a Gunner"), Fight.Mode->ClassToRestore(Saved).Get());
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderOtherFloorsTest, "Cataclysm.SiegeCommander.NoOtherFloorIsHis")
{
	using namespace CataclysmSiegeCommanderTest;
	{
		const FFight First(*this, ECataclysmDungeonType::Quest, /*OnFloor=*/1);
		TestTrue(TEXT("**the first floor of the same dungeon is an ordinary field**"),
			First.Mode && !First.Boss && !FHisField::Is(First.Mode->CurrentFloor->GetPlan()) && !First.Mode->IsTheSiegeCommandersFloor());
	}
	const FFight Ordinary(*this, ECataclysmDungeonType::Basic);
	TestTrue(TEXT("**and so is the last one of an ordinary dungeon of War**"),
		Ordinary.Mode && !Ordinary.Boss && !FHisField::Is(Ordinary.Mode->CurrentFloor->GetPlan()) && !Ordinary.Mode->IsTheSiegeCommandersFloor());
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderSignalTest, "Cataclysm.SiegeCommander.AShellStrikesItsCircleWhenItIsDueAndNobodyBesideIt")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	const float Hit = Fight.AHit();
	TestTrue(TEXT("set-up: a kick takes something"), Hit > 1.0f);
	Fight.PutThePlayer(3000.0, 1800.0);
	Fight.Boss->UseEnemyAbility(FCommander::SignalShotAbility, Fight.Player, Fight.Player->GetActorLocation());
	TestEqual(TEXT("**four circles are marked at once**"), Fight.Marked(), 4);
	TestEqual(TEXT("nothing falls before 1.3 s"), Fight.LostTo([&] { Fight.Step(1.25f); }), 0.0f);
	TestTrue(TEXT("**then the first takes two hits**"), IsSameLoss(Fight.LostTo([&] { Fight.Step(0.1f); }), 2.0f * Hit));
	TestEqual(TEXT("**and its circle is gone**"), Fight.Marked(), 3);
	TestEqual(TEXT("**the others fall further on**"), Fight.LostTo([&] { Fight.Step(2.5f); }), 0.0f);
	TestEqual(TEXT("and nothing is left"), Fight.Marked() + Fight.Boss->ShellsToLand().Num(), 0);

	Fight.Boss->UseEnemyAbility(FCommander::SignalShotAbility, Fight.Player, Fight.Player->GetActorLocation());
	Fight.PutThePlayer(3000.0, 2200.0);
	TestEqual(TEXT("**who stepped out sideways is not struck**"), Fight.LostTo([&] { Fight.Step(4.0f); }), 0.0f);
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderForwardTest, "Cataclysm.SiegeCommander.EightShieldsWalkDownTheMarkedStripStrikeOnceAndPush")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	const float Hit = Fight.AHit();
	const FGround Ground = Fight.Boss->Ground();
	// IN THE LEFT STRIP, straight before the third shield.
	const double Aside = FOrders::ShieldPlaces(Ground, 0)[2] - Ground.Low.Y;
	Fight.PutThePlayer(3800.0, Aside);
	TestTrue(TEXT("set-up: he may order it"), Fight.Boss->MayOrderForward());
	Fight.Boss->UseEnemyAbility(FCommander::ForwardAbility, Fight.Player, Fight.Player->GetActorLocation());
	const FCommander::FLine& Line = Fight.Boss->LineNow();
	TestTrue(TEXT("**the strip the player stands in is marked**"), Line.bIsOut && Line.Strip == 0 && Fight.Marked() == 1);
	TestEqual(TEXT("**eight shields**"), Fight.Boss->LeftOfTheLastLine(), 8);
	TestEqual(TEXT("**called, and worth nothing**"), Fight.Soldiers().FilterByPredicate([](const ACataclysmEnemyCharacter* One) { return One->bCalledOntoTheFloor && !One->PaysForItsDeath(); }).Num(), 8);
	TestFalse(TEXT("one line at a time"), Fight.Boss->MayOrderForward());
	// BELOW HALF HIS HEALTH TOO the great weapon waits for the line.
	WoundTo(Fight.Boss, 0.49f);
	TestTrue(TEXT("**no great weapon while the line is out**"), Fight.Boss->EnemyAbilities()[FCommander::GreatWeaponAbility].MaxRangeCm < 0.0f);
	Fight.Boss->UseEnemyAbility(FCommander::GreatWeaponAbility, Fight.Player, Fight.Player->GetActorLocation());
	TestEqual(TEXT("**nor though it is asked for**"), Fight.Boss->StripsToStrike().Num(), 0);

	const double From = Line.X;
	Fight.Step(1.45f);
	TestEqual(TEXT("for a second and a half it stands"), Line.X, From, 0.5);
	Fight.Step(1.05f);
	TestEqual(TEXT("**then it walks at 3 m a second**"), From - Line.X, 300.0, 16.0);
	TestEqual(TEXT("and the mark is gone"), Fight.Marked(), 0);
	TestTrue(TEXT("**each says it walks, so its legs do**"), Line.Shields[0].IsValid() && FMath::IsNearlyEqual(Line.Shields[0]->GetVelocity().X, -300.0, 1.0) && Line.Shields[0]->IsChannellingItsOwnAttack());

	// PUSHED AGAIN AND AGAIN for as long as it walks at them, and struck once.
	const double Stood = Fight.Player->GetActorLocation().X;
	TestTrue(TEXT("**it strikes the player once, one and a half hits**"), IsSameLoss(Fight.LostTo([&] { Fight.Step(3.0f); }), 1.5f * Hit));
	TestTrue(TEXT("**and pushes them down the strip before it**"), Fight.Player->GetActorLocation().X < Stood - 100.0);
	int32 OutOfPlace = 0;
	for (int32 One = 0; One < Line.Shields.Num(); ++One)
	{
		const AActor* const Shield = Line.Shields[One].Get();
		OutOfPlace += Shield && FVector2D(Shield->GetActorLocation()).Equals(FVector2D(Line.X, Line.Places[One]), 1.0) ? 0 : 1;
	}
	TestEqual(TEXT("**every shield keeps its place**"), OutOfPlace, 0);

	Fight.Step(13.0f);
	TestFalse(TEXT("**at the far end it is a line no longer**"), Line.bIsOut);
	TestTrue(TEXT("and the great weapon may fire again"), Fight.Boss->EnemyAbilities()[FCommander::GreatWeaponAbility].MaxRangeCm > 0.0f);
	TestEqual(TEXT("and eight ordinary soldiers stand there"), Fight.Soldiers().FilterByPredicate([](const ACataclysmEnemyCharacter* One) { return !CastChecked<ACataclysmShieldbearerCharacter>(One)->IsInALine(); }).Num(), 8);
	TestFalse(TEXT("**no new one while they live**"), Fight.Boss->MayOrderForward());
	for (int32 One = 0; One < 5; ++One)
	{
		TestFalse(TEXT("nor with more than three of them"), Fight.Boss->MayOrderForward());
		Line.Shields[One]->HandleDeath();
	}
	TestTrue(TEXT("**three left: he may again**"), Fight.Boss->MayOrderForward());
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderGapTest, "Cataclysm.SiegeCommander.WhoStandsWhereAShieldFellIsNotStruckByTheLine")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	const FGround Ground = Fight.Boss->Ground();
	Fight.PutThePlayer(3000.0, FOrders::ShieldPlaces(Ground, 1)[3] - Ground.Low.Y);
	Fight.Boss->UseEnemyAbility(FCommander::ForwardAbility, Fight.Player, Fight.Player->GetActorLocation());
	Fight.Step(2.0f);
	if (!TestTrue(TEXT("set-up: the fourth shield walks"), Fight.Boss->LineNow().Shields.IsValidIndex(3) && Fight.Boss->LineNow().Shields[3].IsValid()))
	{
		return false;
	}
	Fight.Boss->LineNow().Shields[3]->HandleDeath();
	const float Lost = Fight.LostTo([&] { Fight.Step(13.0f); });
	TestEqual(TEXT("**the line passes on both sides of them**"), Lost, 0.0f);
	TestTrue(TEXT("CONTROL: and it did pass"), Fight.Boss->LineNow().X < Fight.Player->GetActorLocation().X - 300.0);
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderWeaponTest, "Cataclysm.SiegeCommander.TheGreatWeaponStrikesEachStripInItsTurnAndHisOwnMenInIt")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this, /*bWithSquads=*/true))
	{
		return false;
	}
	const auto MayFire = [&] { return Fight.Boss->EnemyAbilities()[FCommander::GreatWeaponAbility].MaxRangeCm > 0.0f; };
	const float Hit = Fight.AHit();
	TestFalse(TEXT("**not while he has more than half his health**"), MayFire());
	WoundTo(Fight.Boss, 0.49f);
	TestTrue(TEXT("**from half on he may call it**"), MayFire());

	const FGround Ground = Fight.Boss->Ground();
	Fight.Boss->UseEnemyAbility(FCommander::GreatWeaponAbility, Fight.Player, Fight.Player->GetActorLocation());
	const TArray<int32> Turns = Fight.Boss->LastOrderOfStrips;
	if (!TestEqual(TEXT("**all three strips are marked**"), Fight.Marked(), 3) || !TestEqual(TEXT("set-up: in an order"), Turns.Num(), 3))
	{
		return false;
	}
	TestFalse(TEXT("no line is sent under it"), Fight.Boss->MayOrderForward());
	Fight.Boss->UseEnemyAbility(FCommander::ForwardAbility, Fight.Player, Fight.Player->GetActorLocation());
	TestFalse(TEXT("**nor though it is asked for**"), Fight.Boss->LineNow().bIsOut);
	const auto InStrip = [&](int32 Strip)
	{
		return Fight.Soldiers().FilterByPredicate([&](const ACataclysmEnemyCharacter* One) { return Ground.StripOf(FVector2D(One->GetActorLocation())) == Strip; });
	};
	const auto MiddleOf = [&](int32 Strip) { return Ground.MiddleOf(Strip) - Ground.Low.Y; };
	int32 StoodThere = 0;
	for (int32 Turn = 0; Turn < 3; ++Turn)
	{
		const TArray<ACataclysmEnemyCharacter*> Men = InStrip(Turns[Turn]);
		StoodThere += Men.Num();
		Fight.PutThePlayer(2600.0, MiddleOf(Turns[Turn]));
		TestEqual(TEXT("**nothing before its turn**"), Fight.LostTo([&] { Fight.Step(Turn == 0 ? 3.95f : 1.9f); }), 0.0f);
		TestTrue(TEXT("**then six hits**"), IsSameLoss(Fight.LostTo([&] { Fight.Step(0.1f); }), 6.0f * Hit));
		TestEqual(TEXT("its red is gone at once"), Fight.Marked(), 2 - Turn);
		TestEqual(TEXT("**and his own men in it are dead**"), InStrip(Turns[Turn]).Num(), 0);
		for (const ACataclysmEnemyCharacter* One : Men)
		{
			TestFalse(TEXT("**for nothing**"), One->PaysForItsDeath());
		}
	}
	TestEqual(TEXT("CONTROL: all nine stood in one of them"), StoodThere, 9);
	TestFalse(TEXT("he himself is not struck"), UCataclysmSkillEffects::IsDead(Fight.Boss));

	// WHO STEPS INTO THE STRIP THAT WAS STRUCK is safe for the rest of it.
	Fight.Boss->UseEnemyAbility(FCommander::GreatWeaponAbility, Fight.Player, Fight.Player->GetActorLocation());
	const TArray<int32> Again = Fight.Boss->LastOrderOfStrips;
	TestTrue(TEXT("another order than last time"), Again != Turns);
	Fight.PutThePlayer(2600.0, MiddleOf(Again[1]));
	const float First = Fight.LostTo([&] { Fight.Step(4.1f); });
	Fight.PutThePlayer(2600.0, MiddleOf(Again[0]));
	TestEqual(TEXT("**leave a strip before its turn, step into one that was struck**"), First + Fight.LostTo([&] { Fight.Step(5.0f); }), 0.0f);
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderSquadsTest, "Cataclysm.SiegeCommander.HeCallsTheSquadThatIsMissingAndNeverAThird")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this, /*bWithSquads=*/true))
	{
		return false;
	}
	TestFalse(TEXT("**with two standing nobody comes**"), Fight.Boss->CallASquad());
	const TArray<FCommander::FSquad> Standing = Fight.Boss->SquadsStanding();
	const auto KillThe = [&](bool bShields)
	{
		for (const FCommander::FSquad& Squad : Fight.Boss->SquadsStanding())
		{
			for (ACataclysmEnemyCharacter* One : Fight.Soldiers())
			{
				if (Squad.bShields == bShields && One->PackGroup == Squad.Group)
				{
					One->HandleDeath();
				}
			}
		}
	};
	KillThe(/*bShields=*/false);
	// BY HIS OWN CLOCK.
	Fight.Boss->SecondsToNextSquad = 1.0f;
	for (int32 Step = 0; Step < 30; ++Step)
	{
		Fight.Boss->StepWhatHeOrdered(0.05f, /*bFights=*/true);
	}
	TestEqual(TEXT("**the shooters fell: shooters come**"), Fight.Boss->SquadsCalled, 1);
	TestTrue(TEXT("forty seconds until the next"), FMath::IsNearlyEqual(Fight.Boss->SecondsToNextSquad, 39.5f, 0.1f));
	const TArray<ACataclysmEnemyCharacter*> Called = Fight.Soldiers().FilterByPredicate([](const ACataclysmEnemyCharacter* One) { return One->bCalledOntoTheFloor; });
	TestEqual(TEXT("a whole squad"), Called.Num(), FHisField::ShooterSquad().Num());
	for (const ACataclysmEnemyCharacter* One : Called)
	{
		TestTrue(TEXT("**a squad of its own, worth nothing, at the Common rung**"),
			!One->PaysForItsDeath() && One->RarityStep == 0 && One->PackGroup == Called[0]->PackGroup && !Standing.ContainsByPredicate([One](const FCommander::FSquad& Squad) { return Squad.Group == One->PackGroup; }));
	}
	TestFalse(TEXT("**and no third**"), Fight.Boss->CallASquad());
	KillThe(/*bShields=*/true);
	TestTrue(TEXT("**the shields fell: shields come**"), Fight.Boss->CallASquad());
	TestEqual(TEXT("one squad of each again"), Fight.Boss->SquadsStanding().FilterByPredicate([](const FCommander::FSquad& Squad) { return Squad.bShields; }).Num(), 1);
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderMostCalledTest, "Cataclysm.SiegeCommander.NeverMoreThanTwentyFourCalledSoldiersLiveAtOnce")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	Fight.PutThePlayer(2600.0, 600.0);
	const FGround Ground = Fight.Boss->Ground();
	TArray<ACataclysmEnemyCharacter*> Called;
	const auto FillTo = [&](int32 Many)
	{
		while (Called.Num() < Many)
		{
			const FVector Place(Ground.High.X - 300.0 - 160.0 * (Called.Num() / 8), Ground.Low.Y + 1400.0 + 160.0 * (Called.Num() % 8), 0.0);
			ACataclysmEnemyCharacter* const One = Fight.Mode->CallASoldier(ECataclysmDungeonCreature::Archer, Place, INDEX_NONE);
			if (!TestNotNull(TEXT("set-up: a soldier came"), One))
			{
				return false;
			}
			Called.Add(One);
		}
		return TestEqual(TEXT("set-up: so many are called"), Fight.Boss->CalledSoldiersAlive(), Many);
	};
	if (!FillTo(16))
	{
		return false;
	}
	TestTrue(TEXT("**eight shields to sixteen: twenty-four, he may**"), Fight.Boss->MayOrderForward());
	if (!FillTo(17))
	{
		return false;
	}
	TestFalse(TEXT("**eight to seventeen: he may not**"), Fight.Boss->MayOrderForward());
	if (!FillTo(20))
	{
		return false;
	}
	TestFalse(TEXT("**a squad of five to twenty: nobody comes**"), Fight.Boss->CallASquad());
	Called[0]->HandleDeath();
	TestTrue(TEXT("**to nineteen: it comes**"), Fight.Boss->CallASquad());
	TestEqual(TEXT("**and twenty-four live**"), Fight.Boss->CalledSoldiersAlive(), 24);
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderNotThroughTest, "Cataclysm.SiegeCommander.AShieldThatCannotPushThePlayerLeavesTheLineAndStandsInNobody")
{
	using namespace CataclysmSiegeCommanderTest;
	for (const bool bImmune : {true, false})
	{
		FFight Fight(*this);
		if (!Fight.Ready(*this, /*bWithSquads=*/true))
		{
			return false;
		}
		const FString Who = bImmune ? TEXT("nothing pushes them: ") : TEXT("a squad stands behind them: ");
		const FGround Ground = Fight.Boss->Ground();
		const double Aside = FOrders::ShieldPlaces(Ground, 0)[3] - Ground.Low.Y;
		Fight.PutThePlayer(3000.0, Aside);
		const FVector Stood = Fight.Player->GetActorLocation();
		if (bImmune)
		{
			UCataclysmAbilitySystemComponent* const Its = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Fight.Player));
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = 1.0f;
			TMap<FName, FCataclysmStatInputs> Lines;
			Lines.FindOrAdd(FName(UCataclysmSkillEffects::KnockbackSuppressedStat)).Modifiers.Add(Row);
			if (!TestNotNull(TEXT("set-up: the player's ability system"), Its))
			{
				return false;
			}
			Its->SetStatInputs(MoveTemp(Lines));
		}
		else
		{
			// SHOULDER TO SHOULDER behind them, across the strip.
			const TArray<ACataclysmEnemyCharacter*> Men = Fight.Soldiers();
			for (int32 One = 0; One < Men.Num(); ++One)
			{
				Men[One]->SetActorLocation(FVector(Stood.X - 100.0, Stood.Y + 90.0 * (One - 0.5 * (Men.Num() - 1)), Men[One]->GetActorLocation().Z));
			}
		}
		Fight.Boss->UseEnemyAbility(FCommander::ForwardAbility, Fight.Player, Stood);
		const FCommander::FLine& Line = Fight.Boss->LineNow();
		const float Touching = ACataclysmShieldbearerCharacter::ShieldbearerCapsuleRadius + Fight.Player->GetSimpleCollisionRadius() - FOrders::MayTouchCm;
		int32 InThem = 0, MostLeft = 0;
		double Furthest = Stood.X;
		// A SECOND AND A HALF OF WARNING, and 48.5 m at 3 m a second.
		const float Lost = Fight.LostTo([&] { Fight.Step(18.5f, [&]
		{
			int32 Left = 0;
			for (const TWeakObjectPtr<ACataclysmShieldbearerCharacter>& Shield : Line.Shields)
			{
				InThem += Shield.IsValid() && FVector::Dist2D(Shield->GetActorLocation(), Fight.Player->GetActorLocation()) < Touching - 0.5 ? 1 : 0;
				Left += Shield.IsValid() && !Shield->IsInALine() ? 1 : 0;
			}
			if (Line.bIsOut)
			{
				MostLeft = FMath::Max(MostLeft, Left);
				Furthest = FMath::Min(Furthest, Line.X);
			}
		}); });
		TestEqual(Who + TEXT("**no shield ever stands in the player**"), InThem, 0);
		TestTrue(Who + TEXT("the line strikes them"), Lost > 0.0f);
		TestTrue(Who + TEXT("**those before them leave it and the others walk on**"), MostLeft >= 1 && MostLeft <= 3);
		TestTrue(Who + TEXT("as far as the near end"), Furthest < Ground.Low.X + 400.0);
		if (bImmune)
		{
			TestTrue(TEXT("CONTROL: they were not moved"), FVector::Dist2D(Fight.Player->GetActorLocation(), Stood) < 1.0);
		}
	}
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderTurnedTest, "Cataclysm.SiegeCommander.AShieldThePlayerTookWalksInTheLineNoLonger")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	Fight.PutThePlayer(1000.0, 1800.0);
	Fight.Boss->UseEnemyAbility(FCommander::ForwardAbility, Fight.Player, Fight.Player->GetActorLocation());
	Fight.Step(3.0f);
	const FCommander::FLine& Line = Fight.Boss->LineNow();
	if (!TestTrue(TEXT("set-up: the line walks"), Line.bIsOut && Line.Shields.Num() == 8 && Line.Shields[2].IsValid() && Line.Shields[2]->IsInALine()))
	{
		return false;
	}
	ACataclysmShieldbearerCharacter* const Taken = Line.Shields[2].Get();
	Taken->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Fight.Step(0.1f);
	const double Stood = Taken->GetActorLocation().X;
	TestFalse(TEXT("**it is out of the line at once**"), Taken->IsInALine());
	TestEqual(TEXT("**and does not walk on the spot**"), Taken->GetVelocity().Size2D(), 0.0, 1.0);
	Fight.Step(2.0f);
	TestTrue(TEXT("the others walk on"), Line.bIsOut && Line.X < Stood - 400.0 && Line.Shields[3]->IsInALine());
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderPistolTest, "Cataclysm.SiegeCommander.HisPistolsLaneIsFourteenMetresAndHisShotFliesAllOfItWhereverThePlayerStands")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	Fight.WithoutWhatHisRankDrew();
	Fight.Boss->OnlyOrder = FCommander::PistolAbility;
	TestTrue(TEXT("**his pistol is his ordinary attack, so an order of a rule has him fire it**"), Fight.Boss->OrdinaryAttackAbility() == FCommander::PistolAbility);
	for (const double Away : {500.0, 1300.0})
	{
		Fight.Player->SetActorLocation(Fight.Boss->GetActorLocation() + FVector(-Away, 0.0, 0.0));
		Fight.Boss->SpawnDefaultController();
		const ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(Fight.Boss->GetController());
		for (int32 Left = 200; Left > 0 && Brain && Brain->WindingUpAbility != FCommander::PistolAbility; --Left)
		{
			CataclysmTestWorld::RunClock(Fight.World, 0.05f, 0.05f);
		}
		if (!TestTrue(TEXT("set-up: he takes aim"), Brain && Brain->WindingUpAbility == FCommander::PistolAbility))
		{
			return false;
		}
		// THE ONE POINT the lane on the floor is drawn to, and the shot is fired at.
		const FVector2D From(Fight.Boss->GetActorLocation()), To(Fight.Player->GetActorLocation());
		const FVector2D Lane = FVector2D(Brain->WindUpAimedAt) - From;
		TestEqual(FString::Printf(TEXT("**14 metres long with the player at %.0f m**"), Away / 100.0), Lane.Size(), 1400.0, 2.0);
		TestTrue(TEXT("and it runs through them"), (Lane.GetSafeNormal() | (To - From).GetSafeNormal()) > 0.999);

		// THE SHOT ITSELF, fired at it as his brain does, with the player out of its way.
		const FVector AimedAt = Brain->WindUpAimedAt;
		Fight.Boss->DetachFromControllerPendingDestroy();
		Fight.Player->SetActorLocation(Fight.Player->GetActorLocation() + FVector(0.0, 500.0, 0.0));
		Fight.Boss->UseEnemyAbility(FCommander::PistolAbility, Fight.Player, AimedAt);
		ACataclysmProjectile* const Shot = Fight.Boss->LastPistolShot;
		if (!TestNotNull(TEXT("set-up: his shot"), Shot))
		{
			return false;
		}
		FVector CameTo = Shot->GetActorLocation();
		for (int32 Left = 200; Left > 0 && Shot->Step(0.01f); --Left)
		{
			CameTo = Shot->GetActorLocation();
		}
		TestEqual(TEXT("**and the shot flies to the end of it**"), FVector2D::Distance(FVector2D(CameTo), From), 1400.0, 35.0);
	}
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderRulesTest, "Cataclysm.SiegeCommander.ARuleWhoseThingsFindNoPlaceOnHisFieldIsNotOnThatFloor")
{
	using namespace CataclysmSiegeCommanderTest;
	using FRules = UCataclysmDungeonModifierRules;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	// OVER FORTY SEEDS nothing that is put 20 metres from the entrance finds ground, beside a wall or not.
	const auto Found = [&](const FCataclysmFloorPlan& Plan)
	{
		ACataclysmDungeonFloor* const Floor = Fight.World->SpawnActor<ACataclysmDungeonFloor>();
		int32 Places = -1;
		if (Floor && Floor->Build(Plan))
		{
			Places = ACataclysmDungeonGameMode::EternalChorusCells(*Floor, 1).Num() + ACataclysmDungeonGameMode::InfestedVeinsCells(*Floor, 1).Num();
		}
		if (Floor)
		{
			Floor->Destroy();
		}
		return Places;
	};
	int32 WithAPlace = 0;
	for (int32 Seed = 1; Seed <= 40; ++Seed)
	{
		WithAPlace += Found(FieldOf(Seed)) != 0 ? 1 : 0;
	}
	TestEqual(TEXT("**of forty of his fields none has a place for a rule's thing**"), WithAPlace, 0);
	FCataclysmFloorRequest Ordinary;
	Ordinary.Layout = ECataclysmFloorLayout::WarField;
	TestTrue(TEXT("CONTROL: an ordinary field has"), Found(FCataclysmFloorGenerator::Generate(Ordinary)) > 0);

	const TArray<FName>& Never = FRules::RowsTheCommandersFieldNeverHas();
	const UDataTable* const Table = UCataclysmDungeonModifierTable::LoadDungeonModifierTable();
	for (const FName& Row : Never)
	{
		TestNotNull(FString::Printf(TEXT("%s is a row of the table"), *Row.ToString()), UCataclysmDungeonModifierTable::FindRow(Table, Row));
	}
	FCataclysmDungeonIdentity Dungeon = Fight.Mode->DungeonIdentity();
	// THE ROWS WITH WHAT EACH IS PAID, which the game gives a run and this test's run was not given.
	Dungeon.ModifierPool = Dungeon.EveryBuiltModifier = UCataclysmDungeonModifierTable::LoadPool();
	if (!TestTrue(TEXT("set-up: the game mode leaves them out here"), !Dungeon.NeverOnTheLastFloor.IsEmpty() && Dungeon.ModifierPool.Num() > Never.Num()))
	{
		return false;
	}
	const FName Stays(UCataclysmDungeonModifierEffects::BloodGatesKey);
	Dungeon.Modifiers = Never;
	Dungeon.Modifiers.Add(Stays);
	Dungeon.ModifierScore = 1000.0f;
	const FCataclysmFloorBrief First = FCataclysmDungeonFloorRules::BriefFor(Dungeon, 1);
	const FCataclysmFloorBrief Last = FCataclysmDungeonFloorRules::BriefFor(Dungeon, Dungeon.TotalFloors);
	TestEqual(TEXT("the dungeon's other floors have them all"), First.Modifiers.Num(), Never.Num() + 1);
	TestTrue(TEXT("**his floor has none of them, and what needs no place**"), Last.Modifiers.Num() == 1 && Last.Modifiers.Contains(Stays));
	TestTrue(TEXT("**and is not paid for them**"), Last.ModifierScore < First.ModifierScore);

	// NOR DOES REALITY TWISTER ADD ONE.
	Dungeon.Modifiers = {FName(FCataclysmDungeonFloorRules::RealityTwisterKey)};
	int32 Added = 0, Wrong = 0;
	for (int32 Seed = 1; Seed <= 200; ++Seed)
	{
		Dungeon.DungeonSeed = Seed;
		const FCataclysmFloorBrief Twisted = FCataclysmDungeonFloorRules::BriefFor(Dungeon, Dungeon.TotalFloors);
		Added += Twisted.TwistedIn.IsNone() ? 0 : 1;
		Wrong += Never.Contains(Twisted.TwistedIn) ? 1 : 0;
	}
	TestTrue(TEXT("CONTROL: it adds one each time"), Added == 200);
	TestEqual(TEXT("**and never one of these**"), Wrong, 0);

	const FFight Another(*this, ECataclysmDungeonType::Basic);
	TestTrue(TEXT("an ordinary dungeon of War leaves none out"), Another.Mode && Another.Mode->DungeonIdentity().NeverOnTheLastFloor.IsEmpty());
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderWagonTest, "Cataclysm.SiegeCommander.SupplyLinesWagonIsNotStruckByTheLineOrTheGreatWeapon")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	const FGround Ground = Fight.Boss->Ground();
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmSupplyWagonCharacter* const Wagon = Fight.World->SpawnActor<ACataclysmSupplyWagonCharacter>(
		FVector(Ground.Low.X + 2000.0, Ground.MiddleOf(1), 100.0), FRotator::ZeroRotator, Spawn);
	UAbilitySystemComponent* const Its = Wagon ? UCataclysmTargeting::AbilitySystemOf(Wagon) : nullptr;
	if (!TestNotNull(TEXT("set-up: the wagon"), Its))
	{
		return false;
	}
	Wagon->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Wagon->SetHealth(1000.0f);
	const float Whole = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	WoundTo(Fight.Boss, 0.49f);
	Fight.PutThePlayer(3000.0, 1800.0);
	Fight.Boss->UseEnemyAbility(FCommander::GreatWeaponAbility, Fight.Player, Fight.Player->GetActorLocation());
	Fight.Step(9.0f);
	Fight.Boss->UseEnemyAbility(FCommander::ForwardAbility, Fight.Player, Fight.Player->GetActorLocation());
	Fight.Step(18.5f);
	TestTrue(TEXT("set-up: both went over it"), Fight.Boss->LinesSent == 1 && !Fight.Boss->LineNow().bIsOut);
	TestTrue(TEXT("**it has all its health**"), Whole > 0.0f && Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) == Whole);
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderDeathTest, "Cataclysm.SiegeCommander.AfterHisDeathNothingOfHisFallsAndHisSoldiersStand")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	WoundTo(Fight.Boss, 0.49f);
	// IN THE MIDDLE STRIP, where all four circles lie on the field: straight down it, away from him.
	Fight.PutThePlayer(2600.0, 1800.0);
	Fight.Boss->UseEnemyAbility(FCommander::ForwardAbility, Fight.Player, Fight.Player->GetActorLocation());
	Fight.Boss->UseEnemyAbility(FCommander::SignalShotAbility, Fight.Player, Fight.Player->GetActorLocation());
	Fight.Boss->UseEnemyAbility(FCommander::PistolAbility, Fight.Player, Fight.Player->GetActorLocation());
	const TWeakObjectPtr<ACataclysmProjectile> Shot = Fight.Boss->LastPistolShot.Get();
	TestEqual(TEXT("set-up: a strip and four circles are marked"), Fight.Marked(), 5);
	TestTrue(TEXT("set-up: and a shot is in the air"), Shot.IsValid());
	TestEqual(TEXT("**nothing of it takes anything once he is dead**"), Fight.LostTo([&]
	{
		Fight.Boss->HandleDeath();
		Fight.Step(12.0f);
	}), 0.0f);
	TestEqual(TEXT("**every mark is gone**"), Fight.Marked(), 0);
	TestFalse(TEXT("**and the shot of his pistol**"), Shot.IsValid());
	TestEqual(TEXT("**his eight stand, as ordinary soldiers**"), Fight.Soldiers().FilterByPredicate([](const ACataclysmEnemyCharacter* One) { return !CastChecked<ACataclysmShieldbearerCharacter>(One)->IsInALine(); }).Num(), 8);
	TestFalse(TEXT("**and the way on is open**"), Fight.Mode->FloorBossSealsTheStairs());
	TestTrue(TEXT("**and is seen now**"), Fight.Mode->Stairs && !Fight.Mode->Stairs->IsHidden());

	FFight Second(*this);
	if (!Second.Ready(*this))
	{
		return false;
	}
	WoundTo(Second.Boss, 0.49f);
	Second.PutThePlayer(2600.0, 600.0);
	Second.Boss->UseEnemyAbility(FCommander::GreatWeaponAbility, Second.Player, Second.Player->GetActorLocation());
	TestEqual(TEXT("set-up: three strips are marked"), Second.Marked(), 3);
	TestTrue(TEXT("set-up: and half of the map he tore is out"), Second.Boss->Shown().HalfTheMapIsOut());
	TestEqual(TEXT("**the great weapon is silent once he is dead**"), Second.LostTo([&]
	{
		Second.Boss->HandleDeath();
		Second.Step(12.0f);
	}), 0.0f);
	TestEqual(TEXT("**its marks are gone too**"), Second.Marked(), 0);
	TestFalse(TEXT("**and no half of a map hangs in the air**"), Second.Boss->Shown().HalfTheMapIsOut());
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderSavedTest, "Cataclysm.SiegeCommander.ASaveKeepsHimHisSquadsAndWhomHeCalled")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this, /*bWithSquads=*/true))
	{
		return false;
	}
	Fight.PutThePlayer(2600.0, 600.0);
	Fight.Boss->UseEnemyAbility(FCommander::ForwardAbility, Fight.Player, Fight.Player->GetActorLocation());
	Fight.Step(3.0f);
	const int32 Stood = Fight.Soldiers().Num();
	TestEqual(TEXT("set-up: two squads and a line"), Stood, 17);
	const FCataclysmSavedFloor Saved = FCataclysmSaveGather::FloorFrom(*Fight.World, FName(TEXT("CommanderTest")), /*Floor=*/2, FGuid::NewGuid());
	if (!TestTrue(TEXT("set-up: the floor is entered again"), Fight.Mode->EnterEmpireDungeon(Fight.DungeonId) && Fight.Mode->GoToFloor(UCataclysmSurgeScheduler::SiegeFloors)))
	{
		return false;
	}
	const FCataclysmFloorRestored Restored = FCataclysmSaveApply::DungeonFloorInto(*Fight.Mode, Saved);
	for (const TPair<ACataclysmEnemyCharacter*, int32>& Back : Restored.Spawned)
	{
		if (IsValid(Back.Key) && Saved.Creatures.IsValidIndex(Back.Value))
		{
			Fight.Mode->RestoreCreatureRoles(*Back.Key, Saved.Creatures[Back.Value]);
		}
	}
	Fight.FindHim();
	if (!TestNotNull(TEXT("**he is back**"), Fight.Boss))
	{
		return false;
	}
	TestTrue(TEXT("**and holds the way on shut**"), Fight.Mode->FloorBossNow() == Fight.Boss);
	TestTrue(TEXT("**with its steps away**"), Fight.Mode->Stairs && Fight.Mode->Stairs->IsHidden());
	TestEqual(TEXT("**with every soldier**"), Fight.Soldiers().Num(), Stood);
	TestEqual(TEXT("**in two squads**"), Fight.Boss->SquadsStanding().Num(), 2);
	TestEqual(TEXT("**the eight he called worth nothing**"),
		Fight.Soldiers().FilterByPredicate([](const ACataclysmEnemyCharacter* One) { return One->bCalledOntoTheFloor && !One->PaysForItsDeath(); }).Num(), 8);
	TestFalse(TEXT("no order is on its way"), Fight.Boss->LineNow().bIsOut || !Fight.Boss->ShellsToLand().IsEmpty());
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderBrainTest, "Cataclysm.SiegeCommander.HeGivesHisOrdersFromBehindHisMenAndNeverComesForThePlayer")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this, /*bWithSquads=*/true))
	{
		return false;
	}
	Fight.WithoutWhatHisRankDrew();
	Fight.Boss->FightSeconds = 0.0f;
	Fight.Boss->SpawnDefaultController();
	ACataclysmEnemyController* const Brain = Cast<ACataclysmEnemyController>(Fight.Boss->GetController());
	if (!TestNotNull(TEXT("set-up: his brain"), Brain))
	{
		return false;
	}
	Fight.PutThePlayer(3200.0, 1800.0);
	const int32 FlaresBefore = UCataclysmCastEffect::TimesAsked;
	TSet<int32> Begun;
	bool bChased = false, bForwardTooSoon = false;
	const auto Watch = [&](float Seconds)
	{
		for (int32 Left = FMath::RoundToInt32(Seconds / 0.05f); Left > 0; --Left)
		{
			Fight.GiveThePlayerHealth();
			CataclysmTestWorld::RunClock(Fight.World, 0.05f, 0.05f);
			Fight.Boss->Tick(0.05f);
			Begun.Add(Brain->WindingUpAbility);
			bChased |= Brain->LastAction == ECataclysmBrainAction::Chasing;
			bForwardTooSoon |= Brain->WindingUpAbility == FCommander::ForwardAbility && Fight.Boss->FightSeconds < FOrders::FirstForwardAfterSeconds;
		}
	};
	Watch(12.0f);
	TestTrue(TEXT("**he fires the signal**"), Begun.Contains(FCommander::SignalShotAbility));
	TestTrue(TEXT("**sends the line**"), Begun.Contains(FCommander::ForwardAbility));
	TestTrue(TEXT("**and fires his pistol**"), Begun.Contains(FCommander::PistolAbility));
	TestFalse(TEXT("not the line at once"), bForwardTooSoon);
	TestEqual(TEXT("**no order has the flare of a cast at his hand**"), UCataclysmCastEffect::TimesAsked, FlaresBefore);
	TestFalse(TEXT("**never the great weapon with half his health left**"), Begun.Contains(FCommander::GreatWeaponAbility));
	TestFalse(TEXT("**he goes after nobody**"), bChased);
	TestFalse(TEXT("nobody has reached him, so he kicks nobody"), Begun.Contains(FCommander::KickAbility));
	Fight.Player->SetActorLocation(Fight.Boss->GetActorLocation() + FVector(-160.0, 0.0, 0.0));
	Watch(4.0f);
	TestTrue(TEXT("**who reaches him is kicked**"), Begun.Contains(FCommander::KickAbility));
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderLooksTest, "Cataclysm.SiegeCommander.EveryOrderIsSeenWhereItStrikes")
{
	using namespace CataclysmSiegeCommanderTest;
	using EMoment = ECataclysmEnemyMoment;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	FCataclysmEnemyVisuals::FScopedTestAnswer Drawn(/*bEveryEffectLoads=*/true);
	const auto Seen = [&Drawn](const TCHAR* What, EMoment Moment)
	{
		TArray<FVector> Places;
		for (const FCataclysmEnemyVisuals::FAsked& One : Drawn.Asked)
		{
			if (One.Owner == TEXT("Siege_Commander") && One.Attack == What && One.Moment == Moment)
			{
				Places.Add(One.At);
			}
		}
		return Places;
	};
	const auto LiesIn = [](const TArray<FVector>& Places, TFunctionRef<bool(const FVector&)> Here) { return !Places.IsEmpty() && !Places.ContainsByPredicate([&Here](const FVector& At) { return !Here(At); }); };
	const FGround Ground = Fight.Boss->Ground();
	Fight.PutThePlayer(2600.0, Ground.MiddleOf(1) - Ground.Low.Y);

	// THE SIGNAL: a ball that climbs, and its smoke lies at the first circle before the first shell strikes.
	Fight.Boss->UseEnemyAbility(FCommander::SignalShotAbility, Fight.Player, Fight.Player->GetActorLocation());
	TestEqual(TEXT("**a smoking ball leaves the pistol**"), Seen(TEXT("Signal"), EMoment::Flight).Num(), 1);
	const FVector2D First = Fight.Boss->ShellsToLand().IsEmpty() ? FVector2D::ZeroVector : Fight.Boss->ShellsToLand()[0].At;
	Fight.Step(FOrders::FirstShellSeconds - 0.1f);
	TestTrue(TEXT("**its smoke opens at the first circle before a shell falls**"),
			 LiesIn(Seen(TEXT("Signal"), EMoment::Strike), [&](const FVector& At) { return FVector2D::Distance(FVector2D(At), First) < 1.0; }));
	TestEqual(TEXT("and no shell has struck"), Seen(TEXT("Shell"), EMoment::Strike).Num(), 0);
	TestEqual(TEXT("but the first is seen to come"), Seen(TEXT("Shell"), EMoment::Flight).Num(), 1);
	Fight.Step(2.5f);
	TestEqual(TEXT("**four shells are seen to strike**"), Seen(TEXT("Shell"), EMoment::Strike).Num(), 4);

	// FORWARD: mud before the line, in its strip.
	Fight.Boss->UseEnemyAbility(FCommander::ForwardAbility, Fight.Player, Fight.Player->GetActorLocation());
	Fight.Step(FOrders::ForwardWarningSeconds - 0.1f);
	TestEqual(TEXT("nothing before the line walks"), Seen(TEXT("Line"), EMoment::Flight).Num(), 0);
	Fight.Step(0.2f);
	TestTrue(TEXT("**the mud begins with its walk, in its strip**"), LiesIn(Seen(TEXT("Line"), EMoment::Flight), [&](const FVector& At) { return Ground.StripOf(FVector2D(At)) == 1; }));
	Fight.Step(20.0f);

	// THE GREAT WEAPON: one, two and three cloths; the one struck next is the strongest; each strip goes up in its turn and its poles with it.
	WoundTo(Fight.Boss, 0.49f);
	Fight.Boss->UseEnemyAbility(FCommander::GreatWeaponAbility, Fight.Player, Fight.Player->GetActorLocation());
	const TArray<int32> Turns = Fight.Boss->LastOrderOfStrips;
	if (!TestEqual(TEXT("set-up: three strips to strike"), Fight.Boss->StripsToStrike().Num(), 3))
	{
		return false;
	}
	for (int32 Turn = 0; Turn < 3; ++Turn)
	{
		TestTrue(TEXT("**at least four poles stand down each strip**"), Fight.Boss->Shown().PolesStanding(Turns[Turn]) >= 4);
		const TArray<FCommander::FStripToStrike>& Left = Fight.Boss->StripsToStrike();
		for (int32 Index = 0; Index < Left.Num(); ++Index)
		{
			const ACataclysmTelegraphMarker* const Red = Left[Index].Marker.Get();
			TestTrue(TEXT("**the strip that is struck next is the strongest, and each after it weaker**"), Red && FMath::IsNearlyEqual(Red->FilledAtShare, FCommander::StripFill[Index]));
		}
		Drawn.Asked.Reset();
		Fight.Step(Turn == 0 ? FOrders::FirstStripSeconds - 0.1f : FOrders::SecondsBetweenStrips - 0.3f);
		TestEqual(TEXT("**the weapon is seen to fire before**"), Seen(TEXT("Weapon"), EMoment::LetGo).Num(), 1);
		TestEqual(TEXT("and nothing goes up yet"), Seen(TEXT("Strip"), EMoment::Strike).Num(), 0);
		Fight.Step(0.3f);
		TestTrue(TEXT("**what goes up is the strip that was struck**"), LiesIn(Seen(TEXT("Strip"), EMoment::Strike), [&](const FVector& At) { return Ground.StripOf(FVector2D(At)) == Turns[Turn]; }));
		TestEqual(TEXT("all of it"), Seen(TEXT("Strip"), EMoment::Strike).Num(), FCataclysmCommanderLooks::PiecesOfAStrip);
		TestEqual(TEXT("**and its poles are gone**"), Fight.Boss->Shown().PolesStanding(Turns[Turn]), 0);
	}

	// AND HIS DEATH TAKES THE REST.
	Fight.Boss->UseEnemyAbility(FCommander::GreatWeaponAbility, Fight.Player, Fight.Player->GetActorLocation());
	Fight.Boss->HandleDeath();
	TestEqual(TEXT("**no pole outlives him**"), Fight.Boss->Shown().PolesStanding(0) + Fight.Boss->Shown().PolesStanding(1) + Fight.Boss->Shown().PolesStanding(2), 0);
	return true;
}


CATACLYSM_COMMANDER_TEST(FCataclysmCommanderMovementsTest, "Cataclysm.SiegeCommander.EachOrderHasItsOwnMovementAndGoesOutAsItStrikes")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	const TArray<FCataclysmEnemyAbility> Orders = Fight.Boss->EnemyAbilities();
	const TConstArrayView<FCommander::FMovement> Movements = FCommander::Movements();
	TestEqual(TEXT("one movement for each order"), Movements.Num(), Orders.Num());
	TSet<FString> Names;
	for (int32 Index = 0; Index < FMath::Min(Movements.Num(), Orders.Num()); ++Index)
	{
		Names.Add(Movements[Index].Clip);
		TestEqual(FString::Printf(TEXT("**%s goes out at the moment its movement strikes**"), *Orders[Index].Name.ToString()), Orders[Index].WindUpSeconds, Movements[Index].StrikeSeconds);
	}
	TestEqual(TEXT("**no two orders share a movement**"), Names.Num(), Orders.Num());
	TestEqual(TEXT("**he is 2.1 m tall, though a floor boss grows larger**"), Fight.Boss->GetActorScale3D().Z, static_cast<double>(FCommander::TallerThanHisBody), 0.001);
	return true;
}


/** A minion goes only after a body that struck its master, so a shell of nobody's would send it after nobody. */
CATACLYSM_COMMANDER_TEST(FCataclysmCommanderHisNameTest, "Cataclysm.SiegeCommander.WhatHeOrdersIsDealtInHisName")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	UCataclysmAbilitySystemComponent* const Its = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Fight.Player));
	if (!TestNotNull(TEXT("set-up: the player's ability system"), Its))
	{
		return false;
	}
	WoundTo(Fight.Boss, 0.49f);
	const TPair<int32, float> Ordered[] = {{FCommander::SignalShotAbility, 4.0f}, {FCommander::GreatWeaponAbility, 9.0f}, {FCommander::ForwardAbility, 20.0f}};
	for (const TPair<int32, float>& One : Ordered)
	{
		Fight.PutThePlayer(2600.0, 600.0);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000000.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000000.0f);
		Its->RecordLastBlow(FCataclysmLastBlow());
		const FString What = FString::Printf(TEXT("order %d"), One.Key);
		const auto Lost = [&]
		{
			return Fight.LostTo([&]
			{
				Fight.Boss->UseEnemyAbility(One.Key, Fight.Player, Fight.Player->GetActorLocation());
				Fight.Step(One.Value);
			});
		};
		const float Plain = Lost();
		TestTrue(What + TEXT(" strikes the player"), Plain > 0.0f);
		TestTrue(What + TEXT(" **is a blow of his**"), Its->GetLastBlow().Attacker.Get() == Fight.Boss && Its->GetLastBlow().DealtBy.Get() == Fight.Boss);

		// A RULE OF THE FLOOR THAT RAISES A CREATURE'S DAMAGE raises what he orders, once: neither left out nor counted twice.
		Fight.PutThePlayer(2600.0, 600.0);
		Fight.Boss->SetSpireDamageMultiplier(1.5f);
		TestTrue(What + TEXT(" **is raised once by a rule that raises every enemy's damage**"), IsSameLoss(Lost(), 1.5f * Plain));
		Fight.Boss->SetSpireDamageMultiplier(1.0f);
	}
	return true;
}

/** A BLOW THAT FALLS FROM `Tick` is no attack of his brain's, so each says itself whose strike was drawn. */
CATACLYSM_COMMANDER_TEST(FCataclysmCommanderOneBurstTest, "Cataclysm.SiegeCommander.NoBlowHeOrderedDrawsTheGeneralBurstBesideItsOwn")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!Fight.Ready(*this))
	{
		return false;
	}
	FCataclysmEnemyVisuals::FScopedTestAnswer Drawn(/*bEveryEffectLoads=*/true);
	const FGround Ground = Fight.Boss->Ground();
	const auto Bursts = [&](const TCHAR* What, TFunctionRef<void()> Do)
	{
		const int32 Before = UCataclysmImpactEffect::TimesAsked;
		TestTrue(FString::Printf(TEXT("set-up: %s strikes the player"), What), Fight.LostTo(Do) > 0.0f);
		return UCataclysmImpactEffect::TimesAsked - Before;
	};
	Fight.PutThePlayer(2600.0, Ground.MiddleOf(1) - Ground.Low.Y);
	TestTrue(TEXT("CONTROL: a blow of his outside every attack draws it"), Bursts(TEXT("a blow"), [&] { UCataclysmSkillEffects::ApplyHit(Fight.Boss, Fight.Player, 100.0f, FGameplayTagContainer()); }) > 0);

	TestEqual(TEXT("**not a shell**"), Bursts(TEXT("a shell"), [&]
	{
		Fight.Boss->UseEnemyAbility(FCommander::SignalShotAbility, Fight.Player, Fight.Player->GetActorLocation());
		if (!Fight.Boss->ShellsToLand().IsEmpty())
		{
			Fight.Player->SetActorLocation(FVector(Fight.Boss->ShellsToLand()[0].At, Fight.Player->GetActorLocation().Z));
		}
		Fight.Step(6.0f);
	}), 0);
	Fight.PutThePlayer(2600.0, Ground.MiddleOf(1) - Ground.Low.Y);
	TestEqual(TEXT("**not the line**"), Bursts(TEXT("the line"), [&]
	{
		Fight.Boss->UseEnemyAbility(FCommander::ForwardAbility, Fight.Player, Fight.Player->GetActorLocation());
		Fight.Step(20.0f);
	}), 0);
	WoundTo(Fight.Boss, 0.49f);
	Fight.PutThePlayer(2600.0, Ground.MiddleOf(1) - Ground.Low.Y);
	TestEqual(TEXT("**not a strip**"), Bursts(TEXT("a strip"), [&]
	{
		Fight.Boss->UseEnemyAbility(FCommander::GreatWeaponAbility, Fight.Player, Fight.Player->GetActorLocation());
		Fight.Step(12.0f);
	}), 0);
	return true;
}

/** IN A GAME THAT DRAWS, a file asked for at its first use is missing that time (`FCataclysmReadyAssets`), and a pole is raised once. */
CATACLYSM_COMMANDER_TEST(FCataclysmCommanderReadyTest, "Cataclysm.SiegeCommander.WhatHisOrdersShowIsAskedForBeforeTheFight")
{
	using namespace CataclysmSiegeCommanderTest;
	const FCataclysmReadyAssets::FScopedDrawnGame Drawn;
	FFight Fight(*this);
	if (!TestNotNull(TEXT("set-up: the Siege Commander stands"), Fight.Boss))
	{
		return false;
	}
	TArray<FString> Needs = FCataclysmEnemyVisuals::FilesOf(TEXT("Siege_Commander"));
	TestTrue(TEXT("set-up: his effects are named"), Needs.Num() > 10);
	for (int32 Cloths = 1; Cloths <= 3; ++Cloths)
	{
		Needs.Add(FCataclysmCommanderLooks::PolePath(Cloths));
	}
	Needs.Add(FCataclysmCommanderLooks::TornMapPath);
	for (const FString& File : Needs)
	{
		TestTrue(TEXT("**asked for as he comes into the world:** ") + File, Drawn.AskedAhead.Contains(File));
	}
	// NOTHING OF IT ARRIVES in the next test.
	FlushAsyncLoading();
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderCoatTest, "Cataclysm.SiegeCommander.WhatLiesOnHisBodyLiesOnHisCoat")
{
	using namespace CataclysmSiegeCommanderTest;
	FFight Fight(*this);
	if (!TestNotNull(TEXT("set-up: the Siege Commander stands"), Fight.Boss))
	{
		return false;
	}
	if (!Fight.Boss->GetMesh()->GetSkeletalMeshAsset())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the pack with the Siege Commander's body is not here, so he wears no coat"));
		return true;
	}
	TInlineComponentArray<USkeletalMeshComponent*> All(Fight.Boss);
	USkeletalMeshComponent* const* const Coat = All.FindByPredicate([](const USkeletalMeshComponent* One) { return One->GetSkeletalMeshAsset() && One->GetSkeletalMeshAsset()->GetName() == TEXT("SKM_Commander_Coat"); });
	UMaterialInterface* const Any = UMaterial::GetDefaultMaterial(MD_Surface);
	if (!TestTrue(TEXT("he wears his coat"), Coat != nullptr) || !TestNotNull(TEXT("set-up: a material"), Any))
	{
		return false;
	}
	UCataclysmBodyLayers::PutOn(*Fight.Boss->GetMesh(), *Any, TEXT("Test"));
	const UMaterialInterface* const Laid = Fight.Boss->GetMesh()->GetOverlayMaterial();
	TestTrue(TEXT("**what is laid on him lies on his coat**"), Laid && (*Coat)->GetOverlayMaterial() == Laid);
	return true;
}

CATACLYSM_COMMANDER_TEST(FCataclysmCommanderFlareTest, "Cataclysm.SiegeCommander.HisThreeOrdersAloneHaveNoFlareOfACast")
{
	const TArray<FCataclysmEnemyAbility> Orders = GetDefault<ACataclysmSiegeCommanderCharacter>()->EnemyAbilities();
	for (int32 Index = 0; Index < Orders.Num(); ++Index)
	{
		const bool bOrder = Index == ACataclysmSiegeCommanderCharacter::GreatWeaponAbility || Index == ACataclysmSiegeCommanderCharacter::ForwardAbility || Index == ACataclysmSiegeCommanderCharacter::SignalShotAbility;
		TestEqual(Orders[Index].Name.ToString(), Orders[Index].bDrawsNoCastFlare, bOrder);
	}
	for (const FCataclysmEnemyAbility& One : GetDefault<ACataclysmGunnerCharacter>()->EnemyAbilities())
	{
		TestFalse(TEXT("**the Gunner keeps his:** ") + One.Name.ToString(), One.bDrawsNoCastFlare);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
