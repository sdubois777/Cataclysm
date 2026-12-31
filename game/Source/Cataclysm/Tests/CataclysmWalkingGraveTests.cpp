// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmNailerCharacter.h"
#include "Character/CataclysmUnburiedCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Character/CataclysmWalkingGraveCharacter.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Tests/CataclysmSixCreaturesFixture.h"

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
		TestTrue(TEXT("beside their coffin"), FVector::Dist2D(Each->GetActorLocation(), Coffin->GetActorLocation()) < 60.0);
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
	const TWeakObjectPtr<ACataclysmGravesCoffin> Coffin = ACataclysmGravesCoffin::Fall(Fight.Room.World, Middle, FVector::ForwardVector);
	const TWeakObjectPtr<ACataclysmNailersNail> Nail = ACataclysmNailersNail::Throw(Fight.Room.World, Middle + FVector(0.0, 0.0, 200.0), Middle);
	TestTrue(TEXT("set-up: a coffin that is falling and a nail"), Coffin.IsValid() && Nail.IsValid());
	UCataclysmFloorContents::ClearTheFloor(*Fight.Room.World);
	TestFalse(TEXT("**the coffin is gone, so nobody climbs out on the new floor**"), Coffin.IsValid());
	TestFalse(TEXT("**and the nail**"), Nail.IsValid());
	return true;
}

CATACLYSM_GRAVE_TEST(FCataclysmWalkingGraveSwitchTest, "Cataclysm.WalkingGrave.NoneIsOnAFloorWhileItsSwitchIsOffAndNeverOnTheFirst")
{
	using namespace CataclysmWalkingGraveTest;
	using ECreature = ECataclysmDungeonCreature;
	TestFalse(TEXT("**it waits for its body**"), FCataclysmFloorPopulator::bTheWalkingGraveIsPlaced);
	const TMap<ECreature, int32> Now = WhatFloorsHold(ECataclysmType::Death, /*FloorNumber=*/2);
	TestFalse(TEXT("**no Walking Grave**"), Now.Contains(ECreature::WalkingGrave));
	TestTrue(TEXT("CONTROL: the floors hold Abyssal Wardens"), Now.Contains(ECreature::AbyssalWarden));
	{
		const TGuardValue<bool> Placed(FCataclysmFloorPopulator::bTheWalkingGraveIsPlaced, true);
		TMap<ECreature, int32> Held = WhatFloorsHold(ECataclysmType::Death, /*FloorNumber=*/2);
		TestTrue(TEXT("**switched on it takes the Abyssal Warden's place**"),
				 Held.Contains(ECreature::WalkingGrave) && !Held.Contains(ECreature::AbyssalWarden));
		int32 Many = 0;
		Held.RemoveAndCopyValue(ECreature::WalkingGrave, Many);
		Held.Add(ECreature::AbyssalWarden, Many);
		TestTrue(TEXT("as many as there were, and nobody else's"), Held.OrderIndependentCompareEqual(Now));
		TestTrue(TEXT("**and the first floor holds none, but what it held**"),
				 WhatFloorsHold(ECataclysmType::Death, /*FloorNumber=*/1).OrderIndependentCompareEqual(Now));
	}
	TestTrue(TEXT("it has its class"),
			 ACataclysmDungeonGameMode::ClassFor(ECreature::WalkingGrave) == ACataclysmWalkingGraveCharacter::StaticClass());
	TestNotNull(TEXT("its fall a clip"), FCataclysmVoidBodies::WalkingGrave().ClipOf(TEXT("Falls Forward")));
	TestNotNull(TEXT("and its open grave"), FCataclysmVoidBodies::WalkingGrave().ClipOf(TEXT("Open Grave")));
	return true;
}

#undef CATACLYSM_GRAVE_TEST

#endif // WITH_AUTOMATION_TESTS
