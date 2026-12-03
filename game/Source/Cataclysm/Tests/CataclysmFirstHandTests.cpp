// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Items/CataclysmWearing.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"

/**
 * A ONE-HANDED WEAPON GOES TO HAND 1 WHEN HAND 1 IS EMPTY OR IS EMPTIED BY THE CHANGE. The project owner's report, made
 * twice: "if you have no weapons equipped and equip a 1h weapon, it goes to weapon 2". The owner's packaged log of
 * 2026-12-03 shows it at character creation: a Dagger chosen over the starting Greataxe left "hand 1 empty, hand 2
 * Weapon_Dagger".
 *
 * THE CAUSE, read in `UCataclysmEquipmentComponent::Equip`: it puts a weapon in the first FREE weapon slot. A
 * two-handed weapon is held in hand 1 with hand 2 empty, so hand 2 is the first free slot, and `EquipInto` then takes
 * the two-handed weapon off for the one-handed one, which lands in hand 2.
 *
 * FOUR PATHS, each with a control in which hand 1 holds a one-handed weapon that stays, so the new one goes to hand 2:
 * a weapon worn from the bag with both hands empty; a weapon worn from the bag over the two-handed Greataxe; the
 * creation choice (`ACataclysmPlayerCharacter::ApplyCreationChoice`); and a loaded character wearing a two-handed
 * weapon. A weapon put on the hand-2 box of the paper doll (`UCataclysmWearing::WearHeldInto`) stays in hand 2:
 * the player named the slot, and that path is unchanged on purpose. Each prints which hand's skills the keys hold.
 *
 * A POSSESSED PLAYER IN A WORLD THAT HAS BEGUN PLAY, which wears the Greataxe it begins with (`GiveStartingWeapon`).
 */
namespace CataclysmFirstHandTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	/** The parts of one possessed player a test reads. */
	struct FHandsCarrier
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmInventoryComponent* Inventory = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;

		bool IsComplete() const { return Character && State && Inventory && Equipment && Slots; }

		/** The base worn in a hand, or None. */
		FName In(ECataclysmGearSlot Hand) const
		{
			const FCataclysmItem* Worn = Equipment->EquippedAt(Hand);
			return Worn ? Worn->Base : NAME_None;
		}

		/** The keys' weapon type and the hands, for the line each test prints. */
		FString HandsAndKeys() const
		{
			return FString::Printf(TEXT("hand 1 %s, hand 2 %s; the keys hold the %s's skills"),
								   *In(ECataclysmGearSlot::Weapon1).ToString(),
								   *In(ECataclysmGearSlot::Weapon2).ToString(), *Slots->GetEquippedWeaponType());
		}
	};

	/** A possessed player wearing the Greataxe it begins with. One set-up check. */
	FHandsCarrier SpawnHandsCarrier(FAutomationTestBase& Test, UWorld* World)
	{
		FHandsCarrier Made;
		Made.State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		Made.Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Made.State && Controller && Made.Character)
		{
			Controller->SetPlayerState(Made.State);
			Controller->Possess(Made.Character);
		}
		if (Made.Character)
		{
			Made.Inventory = Made.Character->GetInventory();
			Made.Equipment = Made.Character->GetEquipment();
			Made.Slots = Made.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
		}
		if (!Test.TestTrue(TEXT("set-up: a possessed player with its state, bag, equipment and weapon slots"),
						   Made.IsComplete())
			|| !Test.TestEqual(TEXT("set-up: it begins wearing the Greataxe in hand 1"),
							   Made.In(ECataclysmGearSlot::Weapon1), FName(TEXT("Weapon_Greataxe"))))
		{
			return FHandsCarrier();
		}
		return Made;
	}

	/** A plain weapon of a base, at +0, carrying Demonic. */
	FCataclysmItem PlainWeapon(const TCHAR* Base)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.GearLevel = 0;
		Item.DamageTypes = {FName(TEXT("Demonic"))};
		return Item;
	}

	/** Puts the item in the bag and wears it from there, as the right button does: no hand named. */
	ECataclysmWearResult WearFromTheBag(FAutomationTestBase& Test, const FHandsCarrier& Carrier,
										const FCataclysmItem& Item, ECataclysmGearSlot& OutSlot)
	{
		const int32 Cell = Carrier.Inventory->AddItem(Item);
		if (!Test.TestTrue(TEXT("set-up: the weapon went into the bag"), Cell != INDEX_NONE))
		{
			return ECataclysmWearResult::NothingWorn;
		}
		return UCataclysmWearing::WearFromCarried(Carrier.Inventory, Carrier.Equipment, Cell, OutSlot,
												  /*bConfirmedPastThreshold=*/true);
	}
}

// ---------------------------------------------------------------------------
// Path 1: both hands empty
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHandFromEmptyHandsTest,
	"Cataclysm.FirstHand.AOneHandedWeaponWornWithBothHandsEmptyGoesToHandOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Greataxe taken off, then a Dagger worn from the bag: it goes to hand 1. CONTROL: a Sword worn first stays in
 * hand 1, and the Dagger worn after it goes to hand 2. Prints "FIRST HAND, EMPTY HANDS".
 */
bool FCataclysmFirstHandFromEmptyHandsTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHandTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FHandsCarrier Carrier = SpawnHandsCarrier(*this, World);
	if (!Carrier.IsComplete())
	{
		return false;
	}
	if (!TestEqual(TEXT("set-up: the Greataxe comes off into the bag"),
				   UCataclysmWearing::TakeOffInto(Carrier.Inventory, Carrier.Equipment, ECataclysmGearSlot::Weapon1),
				   ECataclysmWearResult::TakenOff)
		|| !TestTrue(TEXT("set-up: both hands are empty"),
					 Carrier.Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon1)
						 && Carrier.Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon2)))
	{
		return false;
	}

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	TestEqual(TEXT("the Dagger is worn"), WearFromTheBag(*this, Carrier, PlainWeapon(TEXT("Weapon_Dagger")), Went),
			  ECataclysmWearResult::Worn);
	const FString AfterDagger = Carrier.HandsAndKeys();
	TestEqual(TEXT("the Dagger is in hand 1"), Carrier.In(ECataclysmGearSlot::Weapon1), FName(TEXT("Weapon_Dagger")));
	TestEqual(TEXT("and hand 2 is empty"), Carrier.In(ECataclysmGearSlot::Weapon2), FName(NAME_None));
	TestEqual(TEXT("and the slot reported is hand 1"), Went, ECataclysmGearSlot::Weapon1);
	TestEqual(TEXT("and the keys hold the Dagger's skills"), Carrier.Slots->GetEquippedWeaponType(),
			  FString(TEXT("Dagger")));

	// CONTROL: hand 1 full. The Dagger off again, a Sword on into hand 1, then the Dagger beside it into hand 2.
	UCataclysmWearing::TakeOffInto(Carrier.Inventory, Carrier.Equipment, ECataclysmGearSlot::Weapon1);
	TestEqual(TEXT("CONTROL: the Sword is worn"), WearFromTheBag(*this, Carrier, PlainWeapon(TEXT("Weapon_Sword")), Went),
			  ECataclysmWearResult::Worn);
	TestEqual(TEXT("CONTROL: the Sword is in hand 1"), Carrier.In(ECataclysmGearSlot::Weapon1), FName(TEXT("Weapon_Sword")));
	TestEqual(TEXT("CONTROL: a Dagger is worn beside it"),
			  WearFromTheBag(*this, Carrier, PlainWeapon(TEXT("Weapon_Dagger")), Went), ECataclysmWearResult::Worn);
	TestEqual(TEXT("CONTROL: the Sword stays in hand 1"), Carrier.In(ECataclysmGearSlot::Weapon1), FName(TEXT("Weapon_Sword")));
	TestEqual(TEXT("CONTROL: and the Dagger goes to hand 2"), Carrier.In(ECataclysmGearSlot::Weapon2),
			  FName(TEXT("Weapon_Dagger")));
	AddInfo(FString::Printf(TEXT("FIRST HAND, EMPTY HANDS: after the Dagger, %s; CONTROL, after the Sword and the "
								 "Dagger, %s"), *AfterDagger, *Carrier.HandsAndKeys()));
	return true;
}

// ---------------------------------------------------------------------------
// Path 2: over a two-handed weapon
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHandOverATwoHanderTest,
	"Cataclysm.FirstHand.AOneHandedWeaponWornOverATwoHandedOneGoesToHandOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Dagger worn from the bag over the Greataxe: the Greataxe goes into the bag and the Dagger to hand 1. CONTROL, in a
 * second player: the Greataxe taken off and a Sword worn first, then the Dagger, which goes beside the Sword into hand 2. Prints
 * "FIRST HAND, OVER A TWO-HANDER".
 */
bool FCataclysmFirstHandOverATwoHanderTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHandTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FHandsCarrier Carrier = SpawnHandsCarrier(*this, World);
	if (!Carrier.IsComplete())
	{
		return false;
	}

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	TestEqual(TEXT("the Dagger is worn over the Greataxe"),
			  WearFromTheBag(*this, Carrier, PlainWeapon(TEXT("Weapon_Dagger")), Went), ECataclysmWearResult::Swapped);
	const FString AfterDagger = Carrier.HandsAndKeys();
	TestEqual(TEXT("the Dagger is in hand 1"), Carrier.In(ECataclysmGearSlot::Weapon1), FName(TEXT("Weapon_Dagger")));
	TestEqual(TEXT("and hand 2 is empty"), Carrier.In(ECataclysmGearSlot::Weapon2), FName(NAME_None));
	TestEqual(TEXT("and the slot reported is hand 1"), Went, ECataclysmGearSlot::Weapon1);
	TestEqual(TEXT("and the keys hold the Dagger's skills"), Carrier.Slots->GetEquippedWeaponType(),
			  FString(TEXT("Dagger")));

	// CONTROL: a second player, hand 1 made full with a one-handed Sword first.
	const FHandsCarrier Control = SpawnHandsCarrier(*this, World);
	if (!Control.IsComplete())
	{
		return false;
	}
	// The Greataxe off first, so the Sword goes on with both hands empty, the path that works before this change.
	UCataclysmWearing::TakeOffInto(Control.Inventory, Control.Equipment, ECataclysmGearSlot::Weapon1);
	WearFromTheBag(*this, Control, PlainWeapon(TEXT("Weapon_Sword")), Went);
	if (!TestEqual(TEXT("CONTROL set-up: the Sword is in hand 1"), Control.In(ECataclysmGearSlot::Weapon1),
				   FName(TEXT("Weapon_Sword"))))
	{
		AddInfo(FString::Printf(TEXT("FIRST HAND, OVER A TWO-HANDER: after the Dagger, %s; the control's Sword went "
									 "elsewhere: %s"), *AfterDagger, *Control.HandsAndKeys()));
		return false;
	}
	TestEqual(TEXT("CONTROL: a Dagger is worn beside the Sword"),
			  WearFromTheBag(*this, Control, PlainWeapon(TEXT("Weapon_Dagger")), Went), ECataclysmWearResult::Worn);
	TestEqual(TEXT("CONTROL: the Sword stays in hand 1"), Control.In(ECataclysmGearSlot::Weapon1), FName(TEXT("Weapon_Sword")));
	TestEqual(TEXT("CONTROL: and the Dagger goes to hand 2"), Control.In(ECataclysmGearSlot::Weapon2),
			  FName(TEXT("Weapon_Dagger")));
	AddInfo(FString::Printf(TEXT("FIRST HAND, OVER A TWO-HANDER: after the Dagger, %s; CONTROL, after the Sword and the "
								 "Dagger, %s"), *AfterDagger, *Control.HandsAndKeys()));
	return true;
}

// ---------------------------------------------------------------------------
// Path 3: the creation choice
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHandAtCreationTest,
	"Cataclysm.FirstHand.AOneHandedWeaponChosenAtCreationGoesToHandOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Dagger chosen at creation over the starting Greataxe goes to hand 1, the owner's log of 2026-12-03. CONTROL, in a
 * second player: the Greataxe taken off and a Sword worn in hand 1 first, then the Dagger chosen, which goes beside it into hand 2. Prints "FIRST
 * HAND, AT CREATION".
 */
bool FCataclysmFirstHandAtCreationTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHandTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const auto ChooseTheDagger = [this](const FHandsCarrier& Carrier)
	{
		FString Reason;
		const bool bChosen = Carrier.State->ChooseAtCreation(
			UCataclysmWeaponSkills::LoadGeneratedTable(), UCataclysmItemModifiers::LoadBaseTable(),
			FName(TEXT("Dagger")), FName(TEXT("War")), Reason);
		return TestTrue(FString::Printf(TEXT("set-up: a Dagger carrying War is a legal choice %s"), *Reason), bChosen)
			&& TestTrue(TEXT("the choice is applied"), Carrier.Character->ApplyCreationChoice());
	};

	const FHandsCarrier Carrier = SpawnHandsCarrier(*this, World);
	if (!Carrier.IsComplete() || !ChooseTheDagger(Carrier))
	{
		return false;
	}
	const FString AfterDagger = Carrier.HandsAndKeys();
	TestEqual(TEXT("the chosen Dagger is in hand 1"), Carrier.In(ECataclysmGearSlot::Weapon1), FName(TEXT("Weapon_Dagger")));
	TestEqual(TEXT("and hand 2 is empty"), Carrier.In(ECataclysmGearSlot::Weapon2), FName(NAME_None));
	TestEqual(TEXT("and the keys hold the Dagger's skills"), Carrier.Slots->GetEquippedWeaponType(),
			  FString(TEXT("Dagger")));

	// CONTROL: a second player whose hand 1 holds a Sword it found before the choice.
	const FHandsCarrier Control = SpawnHandsCarrier(*this, World);
	if (!Control.IsComplete())
	{
		return false;
	}
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	// The Greataxe off first, so the Sword goes on with both hands empty, the path that works before this change.
	UCataclysmWearing::TakeOffInto(Control.Inventory, Control.Equipment, ECataclysmGearSlot::Weapon1);
	WearFromTheBag(*this, Control, PlainWeapon(TEXT("Weapon_Sword")), Went);
	if (!TestEqual(TEXT("CONTROL set-up: the Sword is in hand 1"), Control.In(ECataclysmGearSlot::Weapon1),
				   FName(TEXT("Weapon_Sword")))
		|| !ChooseTheDagger(Control))
	{
		AddInfo(FString::Printf(TEXT("FIRST HAND, AT CREATION: after the Dagger, %s; the control did not reach its "
									 "choice: %s"), *AfterDagger, *Control.HandsAndKeys()));
		return false;
	}
	TestEqual(TEXT("CONTROL: the Sword stays in hand 1"), Control.In(ECataclysmGearSlot::Weapon1), FName(TEXT("Weapon_Sword")));
	TestEqual(TEXT("CONTROL: and the chosen Dagger goes to hand 2"), Control.In(ECataclysmGearSlot::Weapon2),
			  FName(TEXT("Weapon_Dagger")));
	AddInfo(FString::Printf(TEXT("FIRST HAND, AT CREATION: after the Dagger, %s; CONTROL, after the Sword and the Dagger, "
								 "%s"), *AfterDagger, *Control.HandsAndKeys()));
	return true;
}

// ---------------------------------------------------------------------------
// Path 4: a loaded character whose save held a two-handed weapon
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstHandAfterALoadTest,
	"Cataclysm.FirstHand.AOneHandedWeaponWornOverARestoredTwoHandedOneGoesToHandOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character loaded wearing a two-handed weapon, then a Dagger worn from the bag: the Dagger goes to hand 1. The load
 * (`CataclysmSaveApply.cpp`) puts the worn gear back with `RestoreWornGear`, every item in its saved slot, so a saved
 * Greataxe is back in hand 1 with hand 2 empty. THIS TEST DOES NOT READ A SAVE FILE: it makes the same two calls the
 * load makes, `RestoreWornGear` and `AnnounceRestored`, and starts from the state they leave. CONTROL, in a second
 * player: a Sword restored in hand 1, and the Dagger goes beside it into hand 2. Prints "FIRST HAND, AFTER A LOAD".
 */
bool FCataclysmFirstHandAfterALoadTest::RunTest(const FString&)
{
	using namespace CataclysmFirstHandTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// AS THE LOAD LEAVES IT: one weapon restored in hand 1, every other slot empty.
	const auto RestoreInHandOne = [](const FHandsCarrier& Carrier, const TCHAR* Base)
	{
		Carrier.Equipment->RestoreWornGear({TPair<ECataclysmGearSlot, FCataclysmItem>(ECataclysmGearSlot::Weapon1,
																						  PlainWeapon(Base))});
		Carrier.Equipment->AnnounceRestored();
	};

	const FHandsCarrier Carrier = SpawnHandsCarrier(*this, World);
	if (!Carrier.IsComplete())
	{
		return false;
	}
	RestoreInHandOne(Carrier, TEXT("Weapon_Greataxe"));
	if (!TestEqual(TEXT("set-up: the restored Greataxe is in hand 1"), Carrier.In(ECataclysmGearSlot::Weapon1),
				   FName(TEXT("Weapon_Greataxe")))
		|| !TestTrue(TEXT("set-up: and hand 2 is empty"), Carrier.Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon2))
		|| !TestFalse(TEXT("set-up: the restored Greataxe was not made at creation"),
					  Carrier.Equipment->EquippedAt(ECataclysmGearSlot::Weapon1)->bMadeAtCreation))
	{
		return false;
	}

	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	TestEqual(TEXT("the Dagger is worn over the restored Greataxe"),
			  WearFromTheBag(*this, Carrier, PlainWeapon(TEXT("Weapon_Dagger")), Went), ECataclysmWearResult::Swapped);
	const FString AfterDagger = Carrier.HandsAndKeys();
	TestEqual(TEXT("the Dagger is in hand 1"), Carrier.In(ECataclysmGearSlot::Weapon1), FName(TEXT("Weapon_Dagger")));
	TestEqual(TEXT("and hand 2 is empty"), Carrier.In(ECataclysmGearSlot::Weapon2), FName(NAME_None));
	TestEqual(TEXT("and the slot reported is hand 1"), Went, ECataclysmGearSlot::Weapon1);
	TestEqual(TEXT("and the keys hold the Dagger's skills"), Carrier.Slots->GetEquippedWeaponType(),
			  FString(TEXT("Dagger")));

	// CONTROL: a second player, loaded wearing a one-handed Sword in hand 1.
	const FHandsCarrier Control = SpawnHandsCarrier(*this, World);
	if (!Control.IsComplete())
	{
		return false;
	}
	RestoreInHandOne(Control, TEXT("Weapon_Sword"));
	TestEqual(TEXT("CONTROL: a Dagger is worn beside the restored Sword"),
			  WearFromTheBag(*this, Control, PlainWeapon(TEXT("Weapon_Dagger")), Went), ECataclysmWearResult::Worn);
	TestEqual(TEXT("CONTROL: the Sword stays in hand 1"), Control.In(ECataclysmGearSlot::Weapon1), FName(TEXT("Weapon_Sword")));
	TestEqual(TEXT("CONTROL: and the Dagger goes to hand 2"), Control.In(ECataclysmGearSlot::Weapon2),
			  FName(TEXT("Weapon_Dagger")));
	AddInfo(FString::Printf(TEXT("FIRST HAND, AFTER A LOAD: after the Dagger, %s; CONTROL, after the restored Sword and "
								 "the Dagger, %s"), *AfterDagger, *Control.HandsAndKeys()));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
