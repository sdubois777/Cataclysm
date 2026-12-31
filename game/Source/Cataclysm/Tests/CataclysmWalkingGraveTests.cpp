// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmNailerCharacter.h"
#include "Character/CataclysmUnburiedCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Character/CataclysmWalkingGraveCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
#include "Engine/SkeletalMesh.h"
#include "Tests/CataclysmSixCreaturesFixture.h"
#include "Tests/CataclysmTestSkip.h"

/** Death's large one, in the Void Nexus's round room, 18 m to its wall. 2026-12-24. */
namespace CataclysmWalkingGraveTest
{
	using FGrave = ACataclysmWalkingGraveCharacter;
	using FUnburied = ACataclysmUnburiedCharacter;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::LostTo;
	using CataclysmSixCreaturesTest::StandOne;
	using CataclysmSixCreaturesTest::WhatFloorsHold;

	/** Puts the player so far ahead of it and so far to its right, looking along plus X. */
	void PutThePlayerBefore(const FNexusFight& Fight, const FGrave* One, double Ahead, double Right)
	{
		const FVector Feet(One->GetActorLocation().X, One->GetActorLocation().Y, Fight.Room.At(0.0, 0.0, 0.0).Z);
		Fight.Player->SetActorLocation(FNexusFight::Standing(*Fight.Player, Feet + FVector(Ahead, Right, 0.0)));
	}

	void LeaveIt(FGrave* One, float Share)
	{
		using Vital = UCataclysmVitalAttributeSet;
		UAbilitySystemComponent* System = One->GetAbilitySystemComponent();
		System->SetNumericAttributeBase(Vital::GetHealthAttribute(), System->GetNumericAttribute(Vital::GetMaxHealthAttribute()) * Share);
	}
}

#define CATACLYSM_GRAVE_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_GRAVE_TEST(FCataclysmWalkingGraveAttacksTest, "Cataclysm.WalkingGrave.ItFallsOnFiveMetresBeforeItAndOpensALaneOfEight")
{
	using namespace CataclysmWalkingGraveTest;
	FNexusFight Fight(*this);
	FGrave* One = StandOne<FGrave>(*this, Fight, 180.0, 700.0, /*bWithItsBrain=*/false);
	if (!One)
	{
		return false;
	}
	const auto Struck = [&](int32 Ability, double Ahead, double Right)
	{
		PutThePlayerBefore(Fight, One, Ahead, Right);
		One->BeginEnemyAbilityWindUp(Ability, Fight.Player);
		return LostTo(Fight, [&] { One->UseEnemyAbility(Ability, Fight.Player, Fight.Player->GetActorLocation()); }) > 1.0f;
	};
	TestTrue(TEXT("**its fall reaches 4.9 m before it**"), Struck(FGrave::FallAbility, 490.0, 0.0));
	TestTrue(TEXT("and to its side"), Struck(FGrave::FallAbility, 100.0, 380.0));
	TestFalse(TEXT("**not 5.6 m**"), Struck(FGrave::FallAbility, 560.0, 0.0));
	TestFalse(TEXT("**nor 3.6 m behind it**"), Struck(FGrave::FallAbility, -360.0, 0.0));
	TestTrue(TEXT("**it lies there**"), One->IsChannellingItsOwnAttack());
	Fight.Pass(One, FGrave::GetsUpSeconds - 0.1f);
	TestTrue(TEXT("for 1.2 seconds"), One->IsChannellingItsOwnAttack());
	Fight.Pass(One, 0.2f);
	TestFalse(TEXT("**and is up again**"), One->IsChannellingItsOwnAttack());

	// MARKED FOR ONE WHO STANDS STRAIGHT AHEAD, and who is somewhere else when it strikes.
	const auto StruckAfterGoingTo = [&](double Ahead, double Right)
	{
		PutThePlayerBefore(Fight, One, 600.0, 0.0);
		One->BeginEnemyAbilityWindUp(FGrave::GraveAbility, Fight.Player);
		PutThePlayerBefore(Fight, One, Ahead, Right);
		return LostTo(Fight, [&] { One->UseEnemyAbility(FGrave::GraveAbility, Fight.Player, Fight.Player->GetActorLocation()); }) > 1.0f;
	};
	TestTrue(TEXT("**its lane reaches 7.9 m**"), StruckAfterGoingTo(790.0, 0.0));
	TestFalse(TEXT("**not 8.6 m: nothing past its marked end is struck**"), StruckAfterGoingTo(860.0, 0.0));
	TestTrue(TEXT("whose middle is in it is struck"), StruckAfterGoingTo(600.0, 60.0));
	TestFalse(TEXT("**and whose middle is beside it is not**"), StruckAfterGoingTo(600.0, 90.0));
	// 10 DEGREES OFF, as a brain lets it begin.
	TestTrue(TEXT("**its lane goes to the player and not where its body still faces**"), Struck(FGrave::GraveAbility, 750.0, 132.0));

	const TArray<FCataclysmEnemyAbility> Both = One->EnemyAbilities();
	for (const FCataclysmEnemyAbility& Ability : Both)
	{
		TestTrue(TEXT("**its brain turns it first**"), ACataclysmEnemyController::AbilityNeedsFacing(Ability));
		TestFalse(TEXT("**and who may not move itself may still do it**"), Ability.Shape == ECataclysmSkillShape::Movement);
	}
	Fight.Pass(One, 1.5f);
	PutThePlayerBefore(Fight, One, 200.0, 0.0);
	TestEqual(TEXT("CONTROL: it has no plain blow"), LostTo(Fight, [&] { One->AttackTarget(Fight.Player); }), 0.0f);
	One->bIsAnEchoOfThePast = true;
	TestTrue(TEXT("**an echo that never attacked falls**"), LostTo(Fight, [&] { One->AttackTarget(Fight.Player); }) > 1.0f);
	return true;
}

CATACLYSM_GRAVE_TEST(FCataclysmWalkingGraveCoffinsTest, "Cataclysm.WalkingGrave.AtThreeMarksOfItsHealthACoffinFallsOffAndTwoUnburiedClimbOutWhoAreWorthNothing")
{
	using namespace CataclysmWalkingGraveTest;
	FNexusFight Fight(*this);
	ACataclysmDungeonGameMode* Mode = Fight.Player ? CataclysmVoidNexusTest::GiveTheRoomADungeon(*this, Fight) : nullptr;
	FGrave* One = Mode ? StandOne<FGrave>(*this, Fight, 180.0, 700.0, /*bWithItsBrain=*/false) : nullptr;
	if (!One)
	{
		return false;
	}
	Fight.PutThePlayer(0.0, 1500.0);
	LeaveIt(One, 0.76f);
	Fight.Pass(One, 0.1f);
	TestEqual(TEXT("**above three quarters it keeps them all**"), One->FallenCoffins.Num(), 0);
	LeaveIt(One, 0.74f);
	Fight.Pass(One, 0.1f);
	if (!TestEqual(TEXT("**below, one has fallen**"), One->FallenCoffins.Num(), 1) || !One->FallenCoffins[0].IsValid())
	{
		return false;
	}
	ACataclysmGravesCoffin* const Coffin = One->FallenCoffins[0].Get();
	// ON THE FLOOR WHERE THE MOVEMENT OF ITS FALL ENDS, and off the hill's back.
	const FVector Off = One->GetActorTransform().InverseTransformVector(Coffin->GetActorLocation() - One->GetActorLocation());
	TestTrue(FString::Printf(TEXT("**the first lies 1.3 m ahead and 2.4 m to its left: %s**"), *Off.ToCompactString()),
			 FMath::IsNearlyEqual(Off.X, FGrave::CoffinPlaces[0].AheadCm, 1.0) && FMath::IsNearlyEqual(Off.Y, FGrave::CoffinPlaces[0].RightCm, 1.0));
	if (One->GetMesh()->GetSkeletalMeshAsset())
	{
		TestTrue(TEXT("**and is not on its back any more**"), One->GetMesh()->IsBoneHiddenByName(TEXT("coffin_0")));
		TestFalse(TEXT("CONTROL: the next still is"), One->GetMesh()->IsBoneHiddenByName(TEXT("coffin_1")));
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("without its body no coffin is hidden on it"));
	}
	Fight.Pass(One, 0.6f);
	TestEqual(TEXT("**nobody climbs out while it falls**"), Coffin->Released.Num(), 0);
	Fight.Pass(One, 0.2f);
	if (!TestEqual(TEXT("**then two do**"), Coffin->Released.Num(), 2))
	{
		return false;
	}
	for (const TWeakObjectPtr<FUnburied>& Each : Coffin->Released)
	{
		if (!TestTrue(TEXT("both live"), Each.IsValid()))
		{
			return false;
		}
		TestTrue(TEXT("**worth nothing**"), Each->bDiesUnpaid && Each->bRaisedByARule);
		TestTrue(TEXT("**as bodies and not as heaps**"), Each->WhatItIs() == FUnburied::EIs::Up);
		TestTrue(TEXT("**doing nothing while they climb**"), Each->IsClimbing() && Each->TakesNoHostileAction());
		const double Beside = FVector::Dist2D(Each->GetActorLocation(), Coffin->GetActorLocation());
		TestTrue(FString::Printf(TEXT("**beside their coffin, clear of its side: %.0f cm**"), Beside), Beside > 70.0 && Beside < 120.0);
		TestTrue(TEXT("**drawn in it as they begin**"), FVector::Dist2D(Each->GetMesh()->GetComponentLocation(), Coffin->GetActorLocation()) < 10.0);
		for (float Passed = 0.0f; Passed < FUnburied::GoesUnderSeconds + 0.3f; Passed += 0.05f)
		{
			Each->Tick(0.05f);
		}
		TestTrue(TEXT("**nor do they go under before they stand**"), Each->IsClimbing() && Each->WhatItIs() == FUnburied::EIs::Up);
		for (float Passed = 0.0f; Passed < 0.4f; Passed += 0.05f)
		{
			Each->Tick(0.05f);
		}
		TestFalse(TEXT("**after a second they stand**"), Each->IsClimbing());
		TestTrue(TEXT("**and are drawn where they stand**"),
				 Each->GetMesh()->GetRelativeLocation().Equals(FVector(0.0, 0.0, -FCataclysmVoidBodies::Unburied().CapsuleHalfHeightCm), 0.5));
	}

	LeaveIt(One, 1.0f);
	Fight.Pass(One, 0.1f);
	LeaveIt(One, 0.70f);
	Fight.Pass(One, 0.1f);
	TestEqual(TEXT("**healed and struck again it loses no second one at the same mark**"), One->FallenCoffins.Num(), 1);
	LeaveIt(One, 0.10f);
	Fight.Pass(One, 0.1f);
	TestEqual(TEXT("**one blow through two marks throws off two**"), One->FallenCoffins.Num(), 3);
	TestTrue(TEXT("on two sides"), One->FallenCoffins[1].IsValid() && One->FallenCoffins[2].IsValid()
		&& FVector::Dist2D(One->FallenCoffins[1]->GetActorLocation(), One->FallenCoffins[2]->GetActorLocation()) > 150.0);

	FGrave* Other = StandOne<FGrave>(*this, Fight, 0.0, 700.0, /*bWithItsBrain=*/false);
	if (!Other)
	{
		return false;
	}
	FCataclysmHitDelivery Delivery;
	Delivery.bCannotBeEvaded = true;
	Delivery.bCannotBeMitigated = true;
	UCataclysmSkillEffects::ApplyDirectDamage(Fight.Player, Other, 1.0e9f, Delivery);
	TestTrue(TEXT("set-up: killed in one blow"), UCataclysmSkillEffects::IsDead(Other));
	Fight.Pass(Other, 0.1f);
	TestEqual(TEXT("**what is killed at once throws off nothing**"), Other->FallenCoffins.Num(), 0);

	// OUT OF A SAVED GAME, which gives it its health before its first step.
	FGrave* Loaded = StandOne<FGrave>(*this, Fight, 90.0, 700.0, /*bWithItsBrain=*/false);
	if (!Loaded)
	{
		return false;
	}
	LeaveIt(Loaded, 0.4f);
	Fight.Pass(Loaded, 0.1f);
	TestEqual(TEXT("**loaded below two marks it does not lose those coffins again**"), Loaded->FallenCoffins.Num(), 0);
	LeaveIt(Loaded, 0.2f);
	Fight.Pass(Loaded, 0.1f);
	TestEqual(TEXT("and the third falls"), Loaded->FallenCoffins.Num(), 1);
	return true;
}

CATACLYSM_GRAVE_TEST(FCataclysmWalkingGraveLeftBehindTest, "Cataclysm.WalkingGrave.NoCoffinAndNoNailOfAFloorIsLeftOnTheNextOne")
{
	using namespace CataclysmWalkingGraveTest;
	FNexusFight Fight(*this);
	if (!Fight.Player)
	{
		return false;
	}
	const FVector Middle = Fight.Room.At(0.0, 0.0, 0.0);
	const TWeakObjectPtr<ACataclysmGravesCoffin> Coffin = ACataclysmGravesCoffin::Fall(Fight.Room.World, /*Which=*/0, Middle, FVector::ForwardVector);
	const TWeakObjectPtr<ACataclysmNailersNail> Nail = ACataclysmNailersNail::Throw(Fight.Room.World, Middle + FVector(0.0, 0.0, 200.0), Middle);
	TestTrue(TEXT("set-up: a coffin that is falling and a nail"), Coffin.IsValid() && Nail.IsValid());
	UCataclysmFloorContents::ClearTheFloor(*Fight.Room.World);
	TestFalse(TEXT("**the coffin is gone, so nobody climbs out on the new floor**"), Coffin.IsValid());
	TestFalse(TEXT("**and the nail**"), Nail.IsValid());
	return true;
}

CATACLYSM_GRAVE_TEST(FCataclysmWalkingGraveSeenTest, "Cataclysm.WalkingGrave.ItsFallBreaksTheFloorAllRoundItAndItsLaneIsTornOpenToItsEnd")
{
	using namespace CataclysmWalkingGraveTest;
	FNexusFight Fight(*this);
	FGrave* One = StandOne<FGrave>(*this, Fight, 180.0, 700.0, /*bWithItsBrain=*/false);
	if (!One)
	{
		return false;
	}
	const FVector Stands = One->GetActorLocation();
	PutThePlayerBefore(Fight, One, 400.0, 0.0);
	One->BeginEnemyAbilityWindUp(FGrave::FallAbility, Fight.Player);
	One->UseEnemyAbility(FGrave::FallAbility, Fight.Player, Fight.Player->GetActorLocation());
	int32 ToTheLeft = 0;
	int32 ToTheRight = 0;
	for (const FGrave::FThrownUp& Each : One->ThrownUpByItsBlow)
	{
		const FVector Off = Each.At - Stands;
		TestTrue(TEXT("**what its fall throws up is before its middle and in its circle**"), Off.X >= 0.0 && Off.Size2D() <= 490.0);
		ToTheLeft += Off.Y < -50.0 ? 1 : 0;
		ToTheRight += Off.Y > 50.0 ? 1 : 0;
	}
	TestTrue(FString::Printf(TEXT("**on both sides: %d and %d**"), ToTheLeft, ToTheRight), ToTheLeft >= 3 && ToTheRight >= 3);

	Fight.Pass(One, 1.5f);
	PutThePlayerBefore(Fight, One, 600.0, 0.0);
	One->BeginEnemyAbilityWindUp(FGrave::GraveAbility, Fight.Player);
	One->UseEnemyAbility(FGrave::GraveAbility, Fight.Player, Fight.Player->GetActorLocation());
	double Nearest = TNumericLimits<double>::Max();
	double Furthest = 0.0;
	for (const FGrave::FThrownUp& Each : One->ThrownUpByItsBlow)
	{
		const FVector Off = Each.At - Stands;
		TestTrue(TEXT("**all of it in the lane**"), FMath::Abs(Off.Y) <= FGrave::GraveHalfWidthCm);
		Nearest = FMath::Min(Nearest, Off.X);
		Furthest = FMath::Max(Furthest, Off.X);
	}
	TestTrue(FString::Printf(TEXT("**from its hands on, and to near its end: %.0f to %.0f cm**"), Nearest, Furthest), Nearest > 100.0 && Furthest > 700.0);

	// AS LARGE AS THE LADDER MAKES IT, and never too large for what a floor sets down.
	for (int32 Rung = 0; Rung <= ACataclysmEnemyCharacter::FirstBossRarityStep; ++Rung)
	{
		One->SetRarityStep(Rung);
		TestTrue(FString::Printf(TEXT("**on rung %d it is %.0f cm to each side**"), Rung, One->GetSimpleCollisionRadius()),
				 One->GetSimpleCollisionRadius() <= FCataclysmPlacedThingRoom::WidestCreatureRadiusCm);
	}
	TestTrue(TEXT("CONTROL: it does grow"), One->GetSimpleCollisionRadius() > 1.1f * FGrave::BodyRadiusCm);
	return true;
}

CATACLYSM_GRAVE_TEST(FCataclysmWalkingGraveSwitchTest, "Cataclysm.WalkingGrave.DeathsFloorsHoldItWhereItHasRoomAndNeverTheFirst")
{
	using namespace CataclysmWalkingGraveTest;
	using ECreature = ECataclysmDungeonCreature;
	TestTrue(TEXT("**it has its body and is placed**"), FCataclysmFloorPopulator::bTheWalkingGraveIsPlaced);
	TMap<ECreature, int32> Now;
	{
		const TGuardValue<bool> Placed(FCataclysmFloorPopulator::bTheWalkingGraveIsPlaced, false);
		Now = WhatFloorsHold(ECataclysmType::Death, /*FloorNumber=*/2);
	}
	TestFalse(TEXT("**switched off there is no Walking Grave**"), Now.Contains(ECreature::WalkingGrave));
	TestTrue(TEXT("CONTROL: the floors hold Abyssal Wardens"), Now.Contains(ECreature::AbyssalWarden));
	{
		TMap<ECreature, int32> Held = WhatFloorsHold(ECataclysmType::Death, /*FloorNumber=*/2);
		TestTrue(TEXT("**it takes the Abyssal Warden's place**"), Held.Contains(ECreature::WalkingGrave) && !Held.Contains(ECreature::AbyssalWarden));
		// WHERE IT HAS NO ROOM A PALLBEARER STANDS THERE. How many join either follows from where they stand.
		const auto InThatPlace = [](const TMap<ECreature, int32>& Of)
		{ return Of.FindRef(ECreature::WalkingGrave) + Of.FindRef(ECreature::AbyssalWarden) + Of.FindRef(ECreature::Pallbearer); };
		const int32 Before = InThatPlace(Now);
		const int32 After = InThatPlace(Held);
		TestTrue(FString::Printf(TEXT("**as many as there were: %d against %d, %d of them Graves for %d Wardens**"), After, Before,
								 Held.FindRef(ECreature::WalkingGrave), Now.FindRef(ECreature::AbyssalWarden)),
				 FMath::Abs(After - Before) <= Before / 20 && Held.FindRef(ECreature::WalkingGrave) <= Now.FindRef(ECreature::AbyssalWarden));
		TestTrue(TEXT("**and the first floor holds none, but what it held**"),
				 WhatFloorsHold(ECataclysmType::Death, /*FloorNumber=*/1).OrderIndependentCompareEqual(Now));
	}
	// AND EVERY ONE OF THEM HAS SIX METRES OF FLOOR TO EACH SIDE OF ITS CELL.
	FCataclysmFloorBrief Brief;
	Brief.FloorNumber = 2;
	Brief.Cataclysm = ECataclysmType::Death;
	int32 Seen = 0;
	int32 Narrow = 0;
	int32 NotItsMiddle = 0;
	int32 Floors = 0;
	int32 Everybody = 0;
	int32 Unburied = 0;
	for (int32 Seed = 11; Seed < 31; ++Seed)
	{
		const FCataclysmFloorPlan Plan = CataclysmVoidNexusTest::NexusPlan(Seed, 2, ECataclysmFloorLayout::Halls);
		const FCataclysmFloorPopulation Held = Plan.IsBuilt() ? FCataclysmFloorPopulator::Populate(Plan, 1.0f, Brief) : FCataclysmFloorPopulation();
		Floors += Held.Enemies.IsEmpty() ? 0 : 1;
		Everybody += Held.Enemies.Num();
		Unburied += Held.HowMany(ECreature::Unburied);
		for (const FCataclysmEnemyPlacement& Enemy : Held.Enemies)
		{
			if (Enemy.Creature != ECreature::WalkingGrave)
			{
				continue;
			}
			++Seen;
			bool bRoom = true;
			for (int32 Which = 0; Which < 9; ++Which)
			{
				bRoom &= Plan.IsFloor(Enemy.Cell + FIntPoint(Which % 3 - 1, Which / 3 - 1));
			}
			Narrow += bRoom ? 0 : 1;
			NotItsMiddle += Held.PackSites[Enemy.Pack] == Enemy.Cell ? 0 : 1;
		}
	}
	TestTrue(TEXT("set-up: some were placed"), Seen > 0);
	AddInfo(FString::Printf(TEXT("A second floor of Death's holds %d creatures, %d of them Unburied and %.1f Walking Graves, over %d floors"),
							Everybody / FMath::Max(1, Floors), Unburied / FMath::Max(1, Floors), static_cast<float>(Seen) / FMath::Max(1, Floors), Floors));
	TestEqual(FString::Printf(TEXT("**none of %d stands where it has less than 4 m beside its body**"), Seen), Narrow, 0);
	// WHERE MORALE BREAK BRINGS A GROUP BACK, and what the next group keeps its distance from.
	TestEqual(TEXT("**and each stands on its group's recorded middle**"), NotItsMiddle, 0);
	TestTrue(TEXT("it has its class"),
			 ACataclysmDungeonGameMode::ClassFor(ECreature::WalkingGrave) == ACataclysmWalkingGraveCharacter::StaticClass());
	TestNotNull(TEXT("its fall a clip"), FCataclysmVoidBodies::WalkingGrave().ClipOf(TEXT("Falls Forward")));
	TestNotNull(TEXT("and its open grave"), FCataclysmVoidBodies::WalkingGrave().ClipOf(TEXT("Open Grave")));
	return true;
}

#undef CATACLYSM_GRAVE_TEST

#endif // WITH_AUTOMATION_TESTS
