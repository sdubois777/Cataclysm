// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmAnglerCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Tests/CataclysmVoidNexusFixture.h"

/** The Angler, the Void's escort, in the Void Nexus's round room, 18 m to its wall. 2026-12-23. */
namespace CataclysmAnglerTest
{
	using FAngler = ACataclysmAnglerCharacter;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::LostTo;

	template <typename T>
	T* StandAt(const FNexusFight& Fight, double Bearing, double Along)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* One = Fight.Room.World->SpawnActor<T>(T::StaticClass(), FVector(30000.0, 30000.0, 0.0), FRotator::ZeroRotator, Spawn);
		if (One)
		{
			One->SetActorLocation(FNexusFight::Standing(*One, Fight.Room.At(Bearing, Along, 0.0)));
			One->SetHealth(100000.0f);
			One->SetAttackDamage(100.0f);
		}
		return One;
	}

	/** A dungeon in the room, an Angler at bearing 180, 700 cm out, and the player in the middle who lives through all of it. */
	FAngler* StandTheAngler(FAutomationTestBase& Test, FNexusFight& Fight, ACataclysmDungeonGameMode*& OutMode, bool bWithItsBrain)
	{
		OutMode = Fight.Player ? CataclysmVoidNexusTest::GiveTheRoomADungeon(Test, Fight) : nullptr;
		FAngler* Angler = OutMode ? StandAt<FAngler>(Fight, 180.0, 700.0) : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: an Angler in the room"), Angler))
		{
			return nullptr;
		}
		Fight.GiveThePlayerHealth();
		Fight.PutThePlayer(0.0, 0.0);
		if (!bWithItsBrain)
		{
			Angler->DetachFromControllerPendingDestroy();
		}
		return Angler;
	}

	/** An Imp of this group on the floor, with no brain. */
	ACataclysmImpCharacter* PutAGroupsImp(const FNexusFight& Fight, ACataclysmDungeonGameMode* Mode, int32 Group, double Bearing,
										  double Along)
	{
		ACataclysmImpCharacter* Imp = StandAt<ACataclysmImpCharacter>(Fight, Bearing, Along);
		if (Imp)
		{
			Imp->DetachFromControllerPendingDestroy();
			Imp->PackGroup = Group;
			Mode->FloorEnemies.Add(Imp);
		}
		return Imp;
	}
}

#define CATACLYSM_ANGLER_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_ANGLER_TEST(FCataclysmAnglerPlaceTest, "Cataclysm.Angler.ItsCircleLiesBetweenThePlayerAndTheNearestGroup")
{
	using namespace CataclysmAnglerTest;
	FNexusFight Fight(*this);
	ACataclysmDungeonGameMode* Mode = nullptr;
	FAngler* Angler = StandTheAngler(*this, Fight, Mode, /*bWithItsBrain=*/false);
	if (!Angler)
	{
		return false;
	}
	const FVector Middle = Fight.Room.At(0.0, 0.0, 0.0);
	FVector Place;
	TestTrue(TEXT("alone it finds a place"), Angler->FindsAPlaceFor(*Fight.Player, Place));
	TestTrue(TEXT("**alone, towards itself**"), FVector::Dist2D(Place, Fight.Room.At(180.0, 400.0, 0.0)) < 5.0);

	PutAGroupsImp(Fight, Mode, 1, 90.0, 1400.0);
	PutAGroupsImp(Fight, Mode, 2, 0.0, 900.0);
	PutAGroupsImp(Fight, Mode, 2, 0.0, 1100.0);
	TestTrue(TEXT("set-up: it finds a place"), Angler->FindsAPlaceFor(*Fight.Player, Place));
	TestTrue(TEXT("**towards the nearer of two groups, 4 m from the player**"),
			 FVector::Dist2D(Place, Fight.Room.At(0.0, 400.0, 0.0)) < 5.0);
	TestTrue(TEXT("so that they stand 1 m inside its edge"),
			 FMath::IsNearlyEqual(FAngler::PullRadiusCm - FVector::Dist2D(Place, Middle), 100.0, 5.0));

	// A GROUP THAT IS NEARER THAN 4 M is not pulled past.
	PutAGroupsImp(Fight, Mode, 3, 270.0, 250.0);
	TestTrue(TEXT("and it finds a place yet"), Angler->FindsAPlaceFor(*Fight.Player, Place));
	TestTrue(TEXT("**never past the group**"), FVector::Dist2D(Place, Fight.Room.At(270.0, 250.0, 0.0)) < 5.0);
	return true;
}

CATACLYSM_ANGLER_TEST(FCataclysmAnglerInTheGroupTest, "Cataclysm.Angler.AtAPlayerWhoStandsInAGroupItShootsAndDoesNotPull")
{
	using namespace CataclysmAnglerTest;
	FNexusFight Fight(*this);
	ACataclysmDungeonGameMode* Mode = nullptr;
	FAngler* Angler = StandTheAngler(*this, Fight, Mode, /*bWithItsBrain=*/true);
	const ACataclysmEnemyController* Brain = Angler ? Cast<ACataclysmEnemyController>(Angler->GetController()) : nullptr;
	ACataclysmImpCharacter* Imp = Brain ? PutAGroupsImp(Fight, Mode, 1, 0.0, 100.0) : nullptr;
	if (!TestNotNull(TEXT("set-up: an Angler with its brain, and a group"), Imp))
	{
		return false;
	}
	const FVector Stands = Fight.Player->GetActorLocation();
	const auto Does = [&](float Seconds)
	{
		TSet<int32> Begun;
		Fight.Pass(Angler, Seconds, [&]
		{
			Fight.Player->SetActorLocation(Stands);
			Begun.Add(Brain->WindingUpAbility);
		});
		return Begun;
	};
	const TSet<int32> Beside = Does(6.0f);
	TestFalse(TEXT("**a group 1 m from the player: no pull**"), Beside.Contains(FAngler::PullAbility));
	TestTrue(TEXT("**it shoots**"), Beside.Contains(FAngler::BoltAbility));
	Imp->SetActorLocation(FNexusFight::Standing(*Imp, Fight.Room.At(0.0, 400.0, 0.0)));
	TestTrue(TEXT("CONTROL: 4 m from them it pulls"), Does(6.0f).Contains(FAngler::PullAbility));
	return true;
}

CATACLYSM_ANGLER_TEST(FCataclysmAnglerPullTest, "Cataclysm.Angler.WhoeverStandsInTheMarkedCircleIsStruckAndDraggedToItsMiddle")
{
	using namespace CataclysmAnglerTest;
	FNexusFight Fight(*this);
	ACataclysmDungeonGameMode* Mode = nullptr;
	FAngler* Angler = StandTheAngler(*this, Fight, Mode, /*bWithItsBrain=*/false);
	if (!Angler)
	{
		return false;
	}
	ACataclysmImpCharacter* Imp = PutAGroupsImp(Fight, Mode, 1, 0.0, 1000.0);
	const FVector Marked = Fight.Room.At(0.0, 400.0, 0.0);
	Angler->BeginEnemyAbilityWindUp(FAngler::PullAbility, Fight.Player);
	TestEqual(TEXT("one circle is marked"), Angler->OwnMarkers.Num(), 1);
	// THE GROUP WALKS AWAY MEANWHILE, and the circle does not follow it.
	Imp->SetActorLocation(FNexusFight::Standing(*Imp, Fight.Room.At(90.0, 1000.0, 0.0)));

	Fight.PutThePlayer(0.0, 150.0);
	const double Before = FVector::Dist2D(Fight.Player->GetActorLocation(), Marked);
	const float Lost = LostTo(Fight, [&] { Angler->UseEnemyAbility(FAngler::PullAbility, Fight.Player, Fight.Room.At(0.0, 0.0, 0.0)); });
	TestTrue(TEXT("**in the circle they are struck**"), Lost > 1.0f);
	TestEqual(TEXT("and the circle is gone"), Angler->OwnMarkers.Num(), 0);
	Fight.Pass(Angler, FAngler::DragSeconds + 0.1f);
	const double After = FVector::Dist2D(Fight.Player->GetActorLocation(), Marked);
	TestTrue(FString::Printf(TEXT("**and dragged to the middle of the MARKED circle: from %.0f to %.0f cm**"), Before, After),
			 After < 10.0);
	TestEqual(TEXT("then it lets go"), Angler->Dragged().Num(), 0);

	Fight.PutThePlayer(180.0, 200.0);
	const FVector Outside = Fight.Player->GetActorLocation();
	Fight.PutThePlayer(0.0, 0.0);
	Imp->SetActorLocation(FNexusFight::Standing(*Imp, Fight.Room.At(0.0, 1000.0, 0.0)));
	Angler->BeginEnemyAbilityWindUp(FAngler::PullAbility, Fight.Player);
	Fight.Player->SetActorLocation(Outside);
	TestEqual(TEXT("**one who has left it is not struck**"),
			  LostTo(Fight, [&] { Angler->UseEnemyAbility(FAngler::PullAbility, Fight.Player, Fight.Room.At(0.0, 0.0, 0.0)); }), 0.0f);
	Fight.Pass(Angler, FAngler::DragSeconds + 0.1f);
	TestTrue(TEXT("**nor moved**"), FVector::Dist2D(Fight.Player->GetActorLocation(), Outside) < 1.0);
	return true;
}

CATACLYSM_ANGLER_TEST(FCataclysmAnglerOneAtATimeTest, "Cataclysm.Angler.OnePullAtATimeOnAFloorAndTheOthersShootOn")
{
	using namespace CataclysmAnglerTest;
	FNexusFight Fight(*this);
	ACataclysmDungeonGameMode* Mode = nullptr;
	FAngler* First = StandTheAngler(*this, Fight, Mode, /*bWithItsBrain=*/true);
	FAngler* Second = First ? StandAt<FAngler>(Fight, 90.0, 700.0) : nullptr;
	if (!TestNotNull(TEXT("set-up: a second Angler"), Second))
	{
		return false;
	}
	int32 MostAtOnce = 0;
	int32 Pulls = 0;
	int32 Shots = 0;
	double LastBegan = -100.0;
	double LeastApart = 100.0;
	TMap<FAngler*, int32> Was;
	const FVector Stands = Fight.Player->GetActorLocation();
	Fight.Pass(First, 24.0f, [&]
	{
		Second->Tick(0.05f);
		Fight.Player->SetActorLocation(Stands);
		int32 Now = 0;
		for (FAngler* One : {First, Second})
		{
			const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(One->GetController());
			const int32 Does = Brain ? Brain->WindingUpAbility : INDEX_NONE;
			Now += Does == FAngler::PullAbility ? 1 : 0;
			if (Does != Was.FindOrAdd(One, INDEX_NONE))
			{
				Shots += Does == FAngler::BoltAbility ? 1 : 0;
				if (Does == FAngler::PullAbility)
				{
					++Pulls;
					const double At = Fight.Room.World->GetTimeSeconds();
					LeastApart = FMath::Min(LeastApart, At - LastBegan);
					LastBegan = At;
				}
				Was[One] = Does;
			}
		}
		MostAtOnce = FMath::Max(MostAtOnce, Now);
	});
	AddInfo(FString::Printf(TEXT("ANGLERS: %d pulls and %d shots of two in 24 s, pulls %.2f s apart at least"), Pulls, Shots, LeastApart));
	TestTrue(TEXT("CONTROL: both kinds of attack were made"), Pulls >= 3 && Shots >= 6);
	TestEqual(TEXT("**never two pulls at once**"), MostAtOnce, 1);
	TestTrue(TEXT("**and 4 seconds of rest after each**"), LeastApart
			 >= FAngler::PullWindUpSeconds + FAngler::DragSeconds + FAngler::RestAfterAPullSeconds - 0.1);
	return true;
}

CATACLYSM_ANGLER_TEST(FCataclysmAnglerWallTest, "Cataclysm.Angler.ItDoesNotPullWhereAWallWouldStopTheDrag")
{
	using namespace CataclysmAnglerTest;
	FNexusFight Fight(*this);
	ACataclysmDungeonGameMode* Mode = nullptr;
	FAngler* Angler = StandTheAngler(*this, Fight, Mode, /*bWithItsBrain=*/true);
	ACataclysmEnemyController* Brain = Angler ? Cast<ACataclysmEnemyController>(Angler->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: it has its brain"), Brain))
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 1500.0);
	Angler->SetActorLocation(FNexusFight::Standing(*Angler, Fight.Room.At(0.0, 800.0, 0.0)));
	Brain->CurrentTarget = Fight.Player;
	TestEqual(TEXT("CONTROL: with free floor it may pull"), Angler->EnemyAbilities()[FAngler::PullAbility].Phase, 1);
	// A GROUP BEHIND THE ROOM'S WALL.
	PutAGroupsImp(Fight, Mode, 1, 0.0, 2600.0);
	TestEqual(TEXT("**towards a group behind the wall it may not**"),
			  Angler->EnemyAbilities()[FAngler::PullAbility].Phase, FAngler::PhaseNeverReached);
	TestEqual(TEXT("and it may still shoot"), Angler->EnemyAbilities()[FAngler::BoltAbility].Phase, 1);
	return true;
}

CATACLYSM_ANGLER_TEST(FCataclysmAnglerBoltTest, "Cataclysm.Angler.ItsBoltStrikesAndItsDeathEndsItsPull")
{
	using namespace CataclysmAnglerTest;
	FNexusFight Fight(*this);
	ACataclysmDungeonGameMode* Mode = nullptr;
	FAngler* Angler = StandTheAngler(*this, Fight, Mode, /*bWithItsBrain=*/false);
	if (!Angler)
	{
		return false;
	}
	const float Lost = LostTo(Fight, [&]
	{
		Angler->UseEnemyAbility(FAngler::BoltAbility, Fight.Player, Fight.Player->GetActorLocation());
		Fight.Pass(Angler, 1.5f);
	});
	TestTrue(TEXT("**its bolt flies 7 m and strikes**"), Lost > 1.0f);

	TestEqual(TEXT("CONTROL: its eye shines as it does at rest"), Angler->GetLight().Times, 1.0f, 0.001f);
	Angler->BeginEnemyAbilityWindUp(FAngler::PullAbility, Fight.Player);
	FCataclysmHitDelivery Delivery;
	Delivery.bCannotCriticallyStrike = true;
	Delivery.bCannotBeEvaded = true;
	Delivery.bCannotBeMitigated = true;
	UCataclysmSkillEffects::ApplyDirectDamage(Fight.Player, Angler, 1.0e9f, Delivery);
	TestTrue(TEXT("set-up: it died"), UCataclysmSkillEffects::IsDead(Angler));
	TestEqual(TEXT("**its circle goes with it**"), Angler->OwnMarkers.Num(), 0);
	TestFalse(TEXT("and the floor's rest runs on"), Mode->APullMayBegin());
	return true;
}

CATACLYSM_ANGLER_TEST(FCataclysmAnglerEscortTest, "Cataclysm.Angler.ItJoinsOneGroupInFourOnAVoidFloorWhereTheSuccubusWas")
{
	using namespace CataclysmAnglerTest;
	TestTrue(TEXT("**the Void's escort is the Angler**"),
			 FCataclysmFloorPopulator::EscortFor(ECataclysmType::Void) == ECataclysmDungeonCreature::Angler);
	TestTrue(TEXT("CONTROL: Demonic's is the Succubus"),
			 FCataclysmFloorPopulator::EscortFor(ECataclysmType::Demonic) == ECataclysmDungeonCreature::Succubus);
	TestTrue(TEXT("it has its class"),
			 ACataclysmDungeonGameMode::ClassFor(ECataclysmDungeonCreature::Angler) == FAngler::StaticClass());
	TestEqual(TEXT("and its name"), FString(CataclysmDungeonCreatureName(ECataclysmDungeonCreature::Angler)), FString(TEXT("Angler")));

	FCataclysmFloorBrief Brief;
	Brief.Cataclysm = ECataclysmType::Void;
	int32 Anglers = 0;
	int32 Succubi = 0;
	int32 Groups = 0;
	for (int32 Seed = 11; Seed < 31; ++Seed)
	{
		const FCataclysmFloorPlan Plan = CataclysmVoidNexusTest::NexusPlan(Seed, 2, ECataclysmFloorLayout::Halls);
		if (Plan.IsBuilt())
		{
			const FCataclysmFloorPopulation Floor = FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief);
			Anglers += Floor.HowMany(ECataclysmDungeonCreature::Angler);
			Succubi += Floor.HowMany(ECataclysmDungeonCreature::Succubus);
			Groups += Floor.PackCount;
		}
	}
	AddInfo(FString::Printf(TEXT("ANGLERS PLACED: %d in %d groups of twenty Void floors"), Anglers, Groups));
	TestTrue(TEXT("**about one group in four has one**"), Groups > 0 && Anglers > Groups * 0.17 && Anglers < Groups * 0.33);
	TestEqual(TEXT("**and no Void floor has a Succubus**"), Succubi, 0);
	return true;
}

CATACLYSM_ANGLER_TEST(FCataclysmAnglerFiguresTest, "Cataclysm.Angler.EachOfItsAttacksHasAClipInTheTableOfBodies")
{
	using namespace CataclysmAnglerTest;
	const TArray<FCataclysmEnemyAbility> Attacks = GetDefault<FAngler>()->EnemyAbilities();
	if (!TestEqual(TEXT("two attacks"), Attacks.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("the pull first"), Attacks[FAngler::PullAbility].Name.ToString(), FString(TEXT("Pull")));
	TestEqual(TEXT("then the bolt"), Attacks[FAngler::BoltAbility].Name.ToString(), FString(TEXT("Bolt")));
	for (const FCataclysmEnemyAbility& Attack : Attacks)
	{
		TestNotNull(*(Attack.Name.ToString() + TEXT(" has a clip")), FCataclysmVoidBodies::Angler().ClipOf(Attack.Name));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
