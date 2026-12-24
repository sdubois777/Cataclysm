// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmDroppedEyeCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Character/CataclysmWatcherCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interface/CataclysmBossBar.h"
#include "Save/CataclysmSaveApply.h"
#include "Tests/CataclysmVoidNexusFixture.h"

/** The Watcher, the boss of the Void's ordinary boss floors, in the Void Nexus's round room, 18 m to its wall. 2026-12-23. */
namespace CataclysmWatcherTest
{
	using FWatcher = ACataclysmWatcherCharacter;
	using FEye = ACataclysmDroppedEyeCharacter;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::IsSameLoss;
	using CataclysmVoidNexusTest::LostTo;
	using CataclysmVoidNexusTest::Warnings;
	using CataclysmVoidNexusTest::WoundTo;

	/** At the Boss rung in the middle of the room, looking along bearing 0. */
	FWatcher* StandTheWatcher(FAutomationTestBase& Test, FNexusFight& Fight, bool bWithItsBrain)
	{
		FWatcher* Boss = Fight.Player ? Fight.Stand<FWatcher>() : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: the Watcher stands in the room"), Boss))
		{
			return nullptr;
		}
		Boss->bIsACataclysmArenaBoss = false;
		Boss->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
		Boss->SetActorLocation(FNexusFight::Standing(*Boss, Fight.Room.At(0.0, 0.0, 0.0)));
		Boss->SetActorRotation(FRotator::ZeroRotator);
		Fight.GiveThePlayerHealth();
		Boss->SetHealth(100000.0f);
		Boss->SetAttackDamage(100.0f);
		if (!bWithItsBrain)
		{
			Boss->DetachFromControllerPendingDestroy();
		}
		return Boss;
	}

	/** What the player loses to this attack, warned of while they stood in one place and landing while they stand in another. */
	float WatcherTakes(const FNexusFight& Fight, FWatcher* Boss, int32 Attack, double Bearing, double Along)
	{
		Boss->BeginEnemyAbilityWindUp(Attack, Fight.Player);
		const FVector AimedAt = ACataclysmEnemyController::FloorUnder(Boss, Fight.Player->GetActorLocation());
		const FVector Stood = Fight.Player->GetActorLocation();
		Fight.PutThePlayer(Bearing, Along);
		const float Lost = LostTo(Fight, [&] { Boss->UseEnemyAbility(Attack, Fight.Player, AimedAt); });
		Fight.Player->SetActorLocation(Stood);
		return Lost;
	}

	/** Time passes for the eyes as well as for the boss. */
	void PassWithTheEyes(const FNexusFight& Fight, FWatcher* Boss, float Seconds, TFunctionRef<void()> EachStep = [] {})
	{
		Fight.Pass(Boss, Seconds, [&]
		{
			for (TActorIterator<FEye> It(Fight.Room.World); It; ++It)
			{
				if (IsValid(*It))
				{
					It->Tick(0.05f);
				}
			}
			EachStep();
		});
	}
}

#define CATACLYSM_WATCHER_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_WATCHER_TEST(FCataclysmWatcherLooksTest, "Cataclysm.Watcher.ItStaresOnlyAtSomebodyAnEyeOfItsSees")
{
	using namespace CataclysmWatcherTest;
	FNexusFight Fight(*this);
	FWatcher* Boss = StandTheWatcher(*this, Fight, /*bWithItsBrain=*/true);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: it has its brain"), Brain))
	{
		return false;
	}
	TestTrue(TEXT("somebody 20 degrees from its look is seen"), Boss->AnEyeSees(Fight.Room.At(20.0, 900.0, 0.0)));
	TestFalse(TEXT("**somebody 25 degrees from it is not**"), Boss->AnEyeSees(Fight.Room.At(25.0, 900.0, 0.0)));

	// NOTHING TURNS A BODY IN A TEST WORLD, so one behind it stays behind it.
	Fight.PutThePlayer(180.0, 550.0);
	TSet<int32> Begun;
	Fight.Pass(Boss, 12.0f, [&] { Begun.Add(Brain->WindingUpAbility); });
	TestTrue(TEXT("CONTROL: it fights somebody who stands behind it"), Begun.Contains(FWatcher::StampAbility));
	TestFalse(TEXT("**and never stares at them**"), Begun.Contains(FWatcher::StareAbility));

	Fight.PutThePlayer(0.0, 550.0);
	Begun.Reset();
	Fight.Pass(Boss, 6.0f, [&] { Begun.Add(Brain->WindingUpAbility); });
	TestTrue(TEXT("**it stares at them once it looks at them**"), Begun.Contains(FWatcher::StareAbility));
	return true;
}

CATACLYSM_WATCHER_TEST(FCataclysmWatcherOneEyeTest, "Cataclysm.Watcher.AStareBurnsTheWedgeItMarkedAndNothingBesideIt")
{
	using namespace CataclysmWatcherTest;
	FNexusFight Fight(*this);
	FWatcher* Boss = StandTheWatcher(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 800.0);
	const float Stamp = WatcherTakes(Fight, Boss, FWatcher::StampAbility, 0.0, 800.0);
	TestTrue(TEXT("set-up: a stamp takes something"), Stamp > 1.0f);
	TestTrue(TEXT("a stare takes one and a half times as much"),
			 IsSameLoss(WatcherTakes(Fight, Boss, FWatcher::StareAbility, 0.0, 800.0), Stamp * 1.5f));
	TestTrue(TEXT("and as much 11 m away, inside the wedge"),
			 IsSameLoss(WatcherTakes(Fight, Boss, FWatcher::StareAbility, 15.0, 1100.0), Stamp * 1.5f));
	TestEqual(TEXT("**nothing 40 degrees aside**"), WatcherTakes(Fight, Boss, FWatcher::StareAbility, 40.0, 800.0), 0.0f);
	TestEqual(TEXT("nothing behind it"), WatcherTakes(Fight, Boss, FWatcher::StareAbility, 120.0, 800.0), 0.0f);
	TestEqual(TEXT("nothing 13 m away"), WatcherTakes(Fight, Boss, FWatcher::StareAbility, 0.0, 1300.0), 0.0f);

	Boss->BeginEnemyAbilityWindUp(FWatcher::StareAbility, Fight.Player);
	TestEqual(TEXT("one wedge is marked"), Boss->Markers().Num(), 1);
	// THE MARKED WEDGE BURNS, though it has turned since.
	Boss->SetActorRotation(FRotator(0.0, 90.0, 0.0));
	TestTrue(TEXT("**and it burns where it was marked, wherever the body looks by then**"),
			 LostTo(Fight, [&] { Boss->UseEnemyAbility(FWatcher::StareAbility, Fight.Player, Fight.Room.At(0.0, 800.0, 0.0)); }) > 1.0f);
	TestEqual(TEXT("and the warning is gone"), Boss->Markers().Num(), 0);
	return true;
}

CATACLYSM_WATCHER_TEST(FCataclysmWatcherThreeEyesTest, "Cataclysm.Watcher.FromHalfItsHealthThreeWedgesBurnAndTheGapsBetweenThemDoNot")
{
	using namespace CataclysmWatcherTest;
	FNexusFight Fight(*this);
	FWatcher* Boss = StandTheWatcher(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 800.0);
	TestEqual(TEXT("whole, 3 seconds pass between its attacks"), Boss->SecondsBetweenAttacks(), 3.0f, 0.001f);
	TestFalse(TEXT("CONTROL: whole, it does not see 120 degrees aside"), Boss->AnEyeSees(Fight.Room.At(120.0, 800.0, 0.0)));
	WoundTo(Boss, 0.49f);
	TestTrue(TEXT("**below half its health it has three eyes**"), Boss->HasThreeEyes());
	TestEqual(TEXT("**and 2 seconds pass between its attacks**"), Boss->SecondsBetweenAttacks(), 2.0f, 0.001f);
	Boss->BeginEnemyAbilityWindUp(FWatcher::StareAbility, Fight.Player);
	TestEqual(TEXT("**and marks three wedges**"), Boss->Markers().Num(), 3);
	for (const double Bearing : {0.0, 120.0, 240.0})
	{
		TestTrue(FString::Printf(TEXT("**a wedge burns at %.0f degrees**"), Bearing),
				 WatcherTakes(Fight, Boss, FWatcher::StareAbility, Bearing, 800.0) > 1.0f);
		TestEqual(FString::Printf(TEXT("**none burns at %.0f degrees**"), Bearing + 60.0),
				  WatcherTakes(Fight, Boss, FWatcher::StareAbility, Bearing + 60.0, 800.0), 0.0f);
	}
	const float Once = WatcherTakes(Fight, Boss, FWatcher::StareAbility, 0.0, 800.0);
	TestTrue(TEXT("somebody at its body, where the wedges meet, is struck once"),
			 IsSameLoss(WatcherTakes(Fight, Boss, FWatcher::StareAbility, 60.0, 20.0), Once));
	return true;
}

CATACLYSM_WATCHER_TEST(FCataclysmWatcherArmsTest, "Cataclysm.Watcher.SnapStrikesAllRoundItAndStampWhereThePlayerStood")
{
	using namespace CataclysmWatcherTest;
	FNexusFight Fight(*this);
	FWatcher* Boss = StandTheWatcher(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	Fight.PutThePlayer(90.0, 400.0);
	const float Stamp = WatcherTakes(Fight, Boss, FWatcher::StampAbility, 90.0, 400.0);
	TestTrue(TEXT("set-up: a stamp takes something"), Stamp > 1.0f);
	TestTrue(TEXT("**2.5 m from where they stood it still strikes them**"),
			 WatcherTakes(Fight, Boss, FWatcher::StampAbility, 90.0, 650.0) > 1.0f);
	TestEqual(TEXT("**4 m from there it does not**"), WatcherTakes(Fight, Boss, FWatcher::StampAbility, 90.0, 800.0), 0.0f);
	TestTrue(TEXT("**Snap takes twice a stamp, behind it too**"),
			 IsSameLoss(WatcherTakes(Fight, Boss, FWatcher::SnapAbility, 180.0, 450.0), Stamp * 2.0f));
	TestEqual(TEXT("**and nothing 6 m away**"), WatcherTakes(Fight, Boss, FWatcher::SnapAbility, 180.0, 600.0), 0.0f);
	return true;
}

CATACLYSM_WATCHER_TEST(FCataclysmWatcherEyesTest, "Cataclysm.Watcher.TheEyesItDropsPayNothingAreNeverMoreThanTwoAndDieWithIt")
{
	using namespace CataclysmWatcherTest;
	FNexusFight Fight(*this);
	FWatcher* Boss = StandTheWatcher(*this, Fight, /*bWithItsBrain=*/true);
	if (!Boss)
	{
		return false;
	}
	Fight.PutThePlayer(180.0, 900.0);
	int32 Most = 0;
	PassWithTheEyes(Fight, Boss, 5.0f);
	TestEqual(TEXT("none in its first 5 seconds"), Boss->EyesLying().Num(), 0);
	PassWithTheEyes(Fight, Boss, 26.0f, [&] { Most = FMath::Max(Most, Boss->EyesLying().Num()); });
	TestEqual(TEXT("**two lie at most, and two did**"), Most, FWatcher::MostEyes);
	const TArray<FEye*> Lying = Boss->EyesLying();
	if (!TestTrue(TEXT("set-up: one lies there"), Lying.Num() > 0))
	{
		return false;
	}
	FEye* Eye = Lying[0];
	TestTrue(TEXT("**it pays nothing**"), Eye->bDiesUnpaid);
	TestTrue(TEXT("and is a rule's creature"), Eye->bRaisedByARule);
	TestTrue(TEXT("the bar names it as the fight's"), UCataclysmBossBar::RaisedByTheFight(Eye));
	using Vital = UCataclysmVitalAttributeSet;
	TestEqual(TEXT("it has 2% of the Watcher's health"),
			  Eye->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetMaxHealthAttribute()),
			  Boss->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetMaxHealthAttribute()) * 0.02f, 1.0f);
	TestEqual(TEXT("and lies 3 m from the Watcher's middle"),
			  FVector::Dist2D(Eye->GetActorLocation(), Boss->GetActorLocation()), 300.0, 5.0);

	FCataclysmHitDelivery Delivery;
	Delivery.bCannotCriticallyStrike = true;
	Delivery.bCannotBeEvaded = true;
	Delivery.bCannotBeMitigated = true;
	UCataclysmSkillEffects::ApplyDirectDamage(Fight.Player, Boss, 1.0e9f, Delivery);
	TestTrue(TEXT("set-up: the Watcher died"), UCataclysmSkillEffects::IsDead(Boss));
	TestEqual(TEXT("**its eyes went with it**"), Boss->EyesLying().Num(), 0);
	TestEqual(TEXT("and no warning of its is left"), Boss->Markers().Num(), 0);
	return true;
}

CATACLYSM_WATCHER_TEST(FCataclysmWatcherLaneTest, "Cataclysm.Watcher.ADroppedEyeBurnsThreeLanesInItsFifteenSeconds")
{
	using namespace CataclysmWatcherTest;
	FNexusFight Fight(*this);
	FWatcher* Boss = StandTheWatcher(*this, Fight, /*bWithItsBrain=*/false);
	TWeakObjectPtr<FEye> Eye = Boss ? Boss->DropAnEye() : nullptr;
	if (!TestTrue(TEXT("set-up: an eye lies there"), Eye.IsValid()))
	{
		return false;
	}
	Fight.PutThePlayer(90.0, 1000.0);
	const float Stamp = WatcherTakes(Fight, Boss, FWatcher::StampAbility, 90.0, 1000.0);
	const FVector At = Eye->GetActorLocation();
	int32 Lanes = 0;
	float Before = Fight.PlayersHealth();
	float LastLoss = 0.0f;
	PassWithTheEyes(Fight, Boss, 14.9f, [&]
	{
		Fight.HealThePlayerNoMore();
		if (const float Now = Fight.PlayersHealth(); Now < Before - 0.5f)
		{
			++Lanes;
			LastLoss = Before - Now;
			Before = Now;
		}
	});
	TestEqual(TEXT("**three lanes strike one who stands still**"), Lanes, 3);
	TestTrue(TEXT("each half of a stamp"), IsSameLoss(LastLoss, Stamp * 0.5f));
	TestTrue(TEXT("it lies where it fell"), Eye.IsValid() && FVector::Dist2D(Eye->GetActorLocation(), At) < 1.0);
	PassWithTheEyes(Fight, Boss, 0.5f);
	TestEqual(TEXT("**and is gone after 15 seconds**"), Boss->EyesLying().Num(), 0);
	TestEqual(TEXT("with its warnings"), Warnings(Fight.Room.World).Num(), 0);
	return true;
}

CATACLYSM_WATCHER_TEST(FCataclysmWatcherSleepsTest, "Cataclysm.Watcher.AsleepItDropsNoEyeAndAGivenUpWarningGoes")
{
	using namespace CataclysmWatcherTest;
	FNexusFight Fight(*this);
	FWatcher* Boss = StandTheWatcher(*this, Fight, /*bWithItsBrain=*/true);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: it has its brain"), Brain))
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 550.0);
	Boss->bAsleepForTheFloorRule = true;
	PassWithTheEyes(Fight, Boss, 10.0f);
	TestEqual(TEXT("**asleep it drops no eye**"), Boss->EyesLying().Num(), 0);
	TestEqual(TEXT("and warns of nothing"), Warnings(Fight.Room.World).Num(), 0);
	Boss->bAsleepForTheFloorRule = false;
	for (int32 Steps = 0; Steps < 200 && Boss->Markers().IsEmpty(); ++Steps)
	{
		PassWithTheEyes(Fight, Boss, 0.05f);
	}
	if (!TestTrue(TEXT("CONTROL: awake it warns of an attack"), Boss->Markers().Num() > 0))
	{
		return false;
	}
	Brain->CancelWindUp();
	Boss->Tick(0.05f);
	TestEqual(TEXT("**a warning given up goes at once**"), Boss->Markers().Num(), 0);
	return true;
}

CATACLYSM_WATCHER_TEST(FCataclysmWatcherFiguresTest, "Cataclysm.Watcher.ItTurnsSlowlyStandsWideAndKeepsTheGatekeepersRow")
{
	using namespace CataclysmWatcherTest;
	const FWatcher* Watcher = GetDefault<FWatcher>();
	TestEqual(TEXT("**it turns 50 degrees a second**"), Watcher->GetCharacterMovement()->RotationRate.Yaw, 50.0, 0.001);
	TestEqual(TEXT("its fight is seen from 12 m"), Watcher->FightCameraDistanceCm(), 1200.0f);
	TestEqual(TEXT("it has a name of its own"), Watcher->NameInsteadOfItsRow(), FString(TEXT("The Watcher")));
	TestEqual(TEXT("**its figures are the Gatekeeper's row's**"), Watcher->FiguresRow(), FName(TEXT("Gatekeeper")));
	TestTrue(TEXT("**a saved Gatekeeper is still a Gatekeeper by its row**"),
			 FCataclysmSaveApply::ClassForArchetype(FName(TEXT("Gatekeeper"))) == ACataclysmGatekeeperCharacter::StaticClass());
	TestTrue(TEXT("and an eye's missing row is not taken for the training dummy's"),
			 FCataclysmSaveApply::ClassForArchetype(NAME_None) != FEye::StaticClass());

	FNexusFight Fight(*this);
	FWatcher* Boss = StandTheWatcher(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	TestTrue(TEXT("**at the Boss rung its body is at least 1.2 m from its middle to its edge**"),
			 Boss->GetCapsuleComponent()->GetScaledCapsuleRadius() >= 120.0f);
	TArray<FString> Names;
	for (const FCataclysmEnemyAbility& Attack : Boss->EnemyAbilities())
	{
		Names.Add(Attack.Name.ToString());
		TestNotNull(*(Attack.Name.ToString() + TEXT(" has a clip in the table of bodies")),
					FCataclysmVoidBodies::Watcher().ClipOf(Attack.Name));
	}
	TestEqual(TEXT("it chooses in this order"), FString::Join(Names, TEXT(", ")), FString(TEXT("Snap, Stare, Stamp")));
	return true;
}

CATACLYSM_WATCHER_TEST(FCataclysmWatcherPlacedTest, "Cataclysm.Watcher.AVoidBossFloorHoldsItAndALoadFindsItAgain")
{
	using namespace CataclysmWatcherTest;
	FNexusFight Fight(*this);
	ACataclysmDungeonGameMode* Mode =
		Fight.Player ? CataclysmVoidNexusTest::GiveTheRoomADungeon(*this, Fight) : nullptr;
	if (!Mode)
	{
		return false;
	}
	const int32 Boss = ACataclysmEnemyCharacter::FirstBossRarityStep;
	const TSubclassOf<ACataclysmEnemyCharacter> Kind = ACataclysmDungeonGameMode::ClassFor(ECataclysmDungeonCreature::Gatekeeper);
	FCataclysmSavedCreature Saved;
	Saved.ArchetypeRow = FName(TEXT("Gatekeeper"));
	Saved.RarityStep = Boss;

	Mode->DungeonCataclysm = ECataclysmType::Void;
	TestTrue(TEXT("**in a Void dungeon the boss is the Watcher**"), Mode->ClassAtRungHere(Kind, Boss) == FWatcher::StaticClass());
	TestTrue(TEXT("**and a load puts it back as the Watcher**"), Mode->ClassToRestore(Saved) == FWatcher::StaticClass());
	TestTrue(TEXT("CONTROL: below the Boss rung it is not"), Mode->ClassAtRungHere(Kind, Boss - 1) == Kind);
	Saved.bRisenFromTheDead = true;
	TestNull(TEXT("nor is a Gatekeeper that rose from the dead"), Mode->ClassToRestore(Saved).Get());
	Saved.bRisenFromTheDead = false;
	for (const ECataclysmType Other : {ECataclysmType::Death, ECataclysmType::None})
	{
		Mode->DungeonCataclysm = Other;
		TestTrue(TEXT("CONTROL: in any other dungeon it is the Gatekeeper"), Mode->ClassAtRungHere(Kind, Boss) == Kind);
		TestNull(TEXT("CONTROL: on a load too"), Mode->ClassToRestore(Saved).Get());
	}

	// AND THE FLOOR KNOWS IT AS ITS BOSS.
	FWatcher* Placed = StandTheWatcher(*this, Fight, /*bWithItsBrain=*/false);
	TestTrue(TEXT("a floor's rules know it for a boss"), Placed && ACataclysmDungeonGameMode::CouldBeTheFloorsBoss(*Placed));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
