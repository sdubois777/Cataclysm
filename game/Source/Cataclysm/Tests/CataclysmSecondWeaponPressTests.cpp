// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Interface/CataclysmSkillBar.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Items/CataclysmWearing.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"

/**
 * A second one-handed weapon right-clicked on from the bag, as the owner did. Issue #2982.
 *
 * THE OWNER'S REPORT, 2026-11-28: "The first one goes into a slot, then when you equip a second one it replaces your
 * skills with those of the second weapon." Asked how, the owner said they "Right-clicked it in bag" while already
 * holding one one-handed weapon. `CataclysmSkillDefaultsTests.cpp` wears the weapons through
 * `UCataclysmWearing::WearFromCarried`; these go one step further out, as the coordinating session asked:
 *
 * - THE PRESS ITSELF, `ACataclysmPlayerController::RightPressOnCarriedCell`, on the game's own controller possessing a
 *   player in its real start state, wearing the starting Greataxe. That is everything a right press on a bag cell does
 *   after the cursor has found the cell; finding the cell needs a viewport, which a test world has not got.
 * - WHAT THE SKILL BAR SHOWS, `UCataclysmSkillBar::Read`, which reads the abilities granted with each key's tag and not
 *   the weapon slots' list. A bar drawn from a source that kept the second weapon's grants would look like the report.
 * - A SKILL CHOICE made before the second weapon, and A SAVE AND LOAD between the two weapons.
 *
 * EACH TEST WRITES THE LINE THE GAME NOW LOGS after every change of gear,
 * `ACataclysmPlayerCharacter::HandsAndKeysLine`, so the run's log shows where each weapon went and what each key held.
 */
namespace CataclysmSecondWeaponPressTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	const FName Demonic(TEXT("Demonic"));
	const FName AxeBase(TEXT("Weapon_Axe"));
	const FName FistBase(TEXT("Weapon_Fist"));

	/** The six keys a skill can be put on: every slot but the basic attack. */
	const TArray<ECataclysmAbilitySlot>& SixKeys()
	{
		static const TArray<ECataclysmAbilitySlot> Keys = {
			ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special, ECataclysmAbilitySlot::Support,
			ECataclysmAbilitySlot::Aura, ECataclysmAbilitySlot::Ultimate, ECataclysmAbilitySlot::Movement};
		return Keys;
	}

	/** A player possessed by the game's own controller, wearing the Greataxe it begins with. */
	struct FPresser
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmInventoryComponent* Bag = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;

		bool IsComplete() const { return Character && Controller && State && Bag && Equipment && Slots; }
	};

	/** One set-up check, and one more that it begins wearing the Greataxe. */
	FPresser SpawnPresser(FAutomationTestBase& Test, UWorld* World, const FVector& Where = FVector::ZeroVector)
	{
		FPresser Made;
		Made.State = World->SpawnActor<ACataclysmPlayerState>();
		Made.Controller = World->SpawnActor<ACataclysmPlayerController>();
		Made.Character = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
		if (Made.State && Made.Controller && Made.Character)
		{
			Made.Controller->SetActorTickEnabled(false);
			Made.Controller->SetPlayerState(Made.State);
			Made.Controller->Possess(Made.Character);
			Made.Bag = Made.Character->GetInventory();
			Made.Equipment = Made.Character->GetEquipment();
			Made.Slots = Made.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
		}
		if (!Test.TestTrue(TEXT("set-up: the game's controller possesses a player with its bag, equipment and slots"),
						   Made.IsComplete()))
		{
			return FPresser();
		}
		const FCataclysmItem* Starting = Made.Equipment->EquippedAt(ECataclysmGearSlot::Weapon1);
		if (!Test.TestTrue(TEXT("set-up: it begins wearing the Greataxe"),
						   Starting && Starting->Base == FName(TEXT("Weapon_Greataxe"))))
		{
			return FPresser();
		}
		return Made;
	}

	FCataclysmItem DemonicWeapon(FName Base)
	{
		FCataclysmItem Made;
		Made.Base = Base;
		Made.GearLevel = 0;
		Made.DamageTypes = {Demonic};
		return Made;
	}

	/** The right press on `Cell`, as the owner made it. Logs the game's line after it. One check. */
	bool RightPress(FAutomationTestBase& Test, const FPresser& Presser, int32 Cell, const TCHAR* What)
	{
		const ECataclysmWearResult Result = Presser.Controller->RightPressOnCarriedCell(Presser.Character, Cell);
		Test.AddInfo(FString::Printf(TEXT("RIGHT PRESS ON %s: %s %s"), What, *UCataclysmWearing::Explain(Result),
									 *Presser.Character->HandsAndKeysLine()));
		return Test.TestTrue(*FString::Printf(TEXT("set-up: the right press wears %s"), What),
							 Result == ECataclysmWearResult::Worn || Result == ECataclysmWearResult::Swapped);
	}

	/** The row the weapon slots hold on each of the six keys. */
	TMap<ECataclysmAbilitySlot, FName> RowsOnKeys(const FPresser& Presser)
	{
		TMap<ECataclysmAbilitySlot, FName> Out;
		for (const ECataclysmAbilitySlot Key : SixKeys())
		{
			Out.Add(Key, NAME_None);
		}
		for (const FCataclysmWeaponSkill& Skill : Presser.Slots->GetAvailableSkills())
		{
			if (Out.Contains(Skill.Slot))
			{
				Out[Skill.Slot] = Skill.RowName;
			}
		}
		return Out;
	}

	/** The name the skill bar shows on each of the six keys, empty for an empty box. */
	TMap<ECataclysmAbilitySlot, FString> BarOnKeys(const FPresser& Presser)
	{
		TMap<ECataclysmAbilitySlot, FString> Out;
		for (const FCataclysmSkillBarSlot& Box : UCataclysmSkillBar::Read(Presser.Character))
		{
			if (SixKeys().Contains(Box.Slot))
			{
				Out.Add(Box.Slot, Box.bFilled ? Box.Name : FString());
			}
		}
		return Out;
	}

	/** Every key but the Aura (shared by every weapon) holds a row beginning `Prefix`. */
	bool EveryWeaponKeyIs(const TMap<ECataclysmAbilitySlot, FName>& Rows, const TCHAR* Prefix)
	{
		for (const TPair<ECataclysmAbilitySlot, FName>& Entry : Rows)
		{
			if (Entry.Key != ECataclysmAbilitySlot::Aura && !Entry.Value.ToString().StartsWith(Prefix))
			{
				return false;
			}
		}
		return true;
	}

	/**
	 * What the owner sees after the second press, checked from every side: the Axe in the first hand and the Fist in
	 * the second (read from `Equip` since 2026-12-03: the first right press puts the Axe in the first hand, which the
	 * Greataxe empties as it comes off, and the second puts the Fist in the free second hand; docs/DECISIONS.md, "A new character carries only the weapon it chose"),
	 * every key still holding the Axe's skill, the bar
	 * showing on each key the name of the skill the weapon slots hold there, and the bar the same as after the first
	 * press.
	 */
	void ExpectTheAxesSkillsKept(FAutomationTestBase& Test, const FPresser& Presser,
								 const TMap<ECataclysmAbilitySlot, FString>& BarAfterFirst)
	{
		const FCataclysmItem* First = Presser.Equipment->EquippedAt(ECataclysmGearSlot::Weapon1);
		const FCataclysmItem* Second = Presser.Equipment->EquippedAt(ECataclysmGearSlot::Weapon2);
		Test.TestTrue(TEXT("**the Axe is still in the first hand**"), First && First->Base == AxeBase);
		Test.TestTrue(TEXT("**and the Fist is in the second**"), Second && Second->Base == FistBase);

		const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Presser);
		Test.TestTrue(TEXT("**every key still holds the Demonic Axe's skill**"), EveryWeaponKeyIs(Rows, TEXT("Demonic_Axe_")));

		const TMap<ECataclysmAbilitySlot, FString> Bar = BarOnKeys(Presser);
		for (const ECataclysmAbilitySlot Key : SixKeys())
		{
			const FString KeyName = ACataclysmPlayerState::SkillSlotName(Key);
			const FCataclysmWeaponSkill* Listed = Presser.Slots->GetAvailableSkills().FindByPredicate(
				[Key](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Key; });
			const FString* Shown = Bar.Find(Key);
			Test.TestEqual(*FString::Printf(TEXT("**the bar's %s box shows the skill the weapon slots hold there**"),
											*KeyName),
						   Shown ? *Shown : FString(TEXT("(no box)")), Listed ? Listed->Name : FString());
			// WHAT A PRESS OF THE KEY CASTS: every granted ability carrying the key's tag
			// (`UCataclysmAbilitySystemComponent::AbilityInputTagPressed` queues each one). Exactly the listed skill,
			// and only it; a second is a grant that was not taken back, cast alongside the right one.
			const TArray<FString> Granted = Presser.Character->NamesGrantedOnKey(Key);
			Test.TestEqual(*FString::Printf(TEXT("**a press of %s activates exactly one granted ability** (%s)"), *KeyName,
											*FString::Join(Granted, TEXT(", "))),
						   Granted.Num(), Listed ? 1 : 0);
			if (Listed && Granted.Num() > 0)
			{
				Test.TestEqual(*FString::Printf(TEXT("and it is the skill the weapon slots hold on %s"), *KeyName),
							   Granted[0], Listed->Name);
			}
			const FString* Before = BarAfterFirst.Find(Key);
			Test.TestEqual(*FString::Printf(TEXT("and the %s box shows what it showed after the first weapon"), *KeyName),
						   Shown ? *Shown : FString(), Before ? *Before : FString());
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondWeaponPressTest,
	"Cataclysm.SecondWeaponPress.TwoRightPressesFromTheGreataxeKeepTheFirstWeaponsSkillsOnTheBar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * From the Greataxe: a Demonic Axe right-pressed on from the bag, then a Demonic Fist. CONTROL: after the first press
 * the bar shows the Axe's skills, so a bar that never changed would fail it.
 */
bool FCataclysmSecondWeaponPressTest::RunTest(const FString&)
{
	using namespace CataclysmSecondWeaponPressTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FPresser Presser = SpawnPresser(*this, World);
	if (!Presser.IsComplete())
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FString> BarWithTheGreataxe = BarOnKeys(Presser);
	const int32 AxeCell = Presser.Bag->AddItem(DemonicWeapon(AxeBase));
	const int32 FistCell = Presser.Bag->AddItem(DemonicWeapon(FistBase));
	if (!RightPress(*this, Presser, AxeCell, TEXT("the Axe")))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FString> BarAfterFirst = BarOnKeys(Presser);
	TestNotEqual(TEXT("CONTROL: the first press changed what the bar's Heavy box shows"),
				 BarAfterFirst.FindRef(ECataclysmAbilitySlot::Heavy),
				 BarWithTheGreataxe.FindRef(ECataclysmAbilitySlot::Heavy));
	if (!RightPress(*this, Presser, FistCell, TEXT("the Fist")))
	{
		return false;
	}
	ExpectTheAxesSkillsKept(*this, Presser, BarAfterFirst);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondWeaponPressChoiceTest,
	"Cataclysm.SecondWeaponPress.ASkillChoiceMadeBeforeTheSecondPressStaysOnTheBar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * As above, with the Axe's heavy attack chosen for the Heavy key through `ACataclysmPlayerState::AssignSkill`, which
 * records the choice and refills the keys (`ACataclysmPlayerCharacter::RefillAbilitySlots`), before the Fist goes on.
 * CONTROL: the choice is recorded, so the fill ran with a choice in it.
 */
bool FCataclysmSecondWeaponPressChoiceTest::RunTest(const FString&)
{
	using namespace CataclysmSecondWeaponPressTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FPresser Presser = SpawnPresser(*this, World);
	if (!Presser.IsComplete())
	{
		return false;
	}
	const int32 AxeCell = Presser.Bag->AddItem(DemonicWeapon(AxeBase));
	const int32 FistCell = Presser.Bag->AddItem(DemonicWeapon(FistBase));
	if (!RightPress(*this, Presser, AxeCell, TEXT("the Axe")))
	{
		return false;
	}
	FString Reason;
	if (!TestTrue(TEXT("set-up: the Axe's heavy attack is chosen for the Heavy key"),
				  Presser.State->AssignSkill(ECataclysmAbilitySlot::Heavy, FName(TEXT("Demonic_Axe_Heavy")), Reason)))
	{
		AddError(Reason);
		return false;
	}
	TestEqual(TEXT("CONTROL: the character has a skill choice"), Presser.State->GetSkillAssignment().Num(), 1);
	const TMap<ECataclysmAbilitySlot, FString> BarAfterFirst = BarOnKeys(Presser);
	if (!RightPress(*this, Presser, FistCell, TEXT("the Fist")))
	{
		return false;
	}
	ExpectTheAxesSkillsKept(*this, Presser, BarAfterFirst);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSecondWeaponPressAfterLoadTest,
	"Cataclysm.SecondWeaponPress.ASecondPressAfterASaveAndLoadKeepsTheFirstWeaponsSkills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner plays across sessions. The Axe right-pressed on with the Fist in the bag; the character saved and loaded
 * into a second player, possessed by its own controller; the Fist right-pressed on there. CONTROL: after the load the
 * second player's keys hold the Axe's skills and its bag holds the Fist in the same cell.
 */
bool FCataclysmSecondWeaponPressAfterLoadTest::RunTest(const FString&)
{
	using namespace CataclysmSecondWeaponPressTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FPresser Saved = SpawnPresser(*this, World);
	const FPresser Loaded = SpawnPresser(*this, World, FVector(2000.0f, 0.0f, 0.0f));
	if (!Saved.IsComplete() || !Loaded.IsComplete())
	{
		return false;
	}
	const int32 AxeCell = Saved.Bag->AddItem(DemonicWeapon(AxeBase));
	const int32 FistCell = Saved.Bag->AddItem(DemonicWeapon(FistBase));
	if (!RightPress(*this, Saved, AxeCell, TEXT("the Axe")))
	{
		return false;
	}

	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	int32 Refused = 0;
	FString Why;
	if (!TestTrue(TEXT("set-up: the record is gathered"), FCataclysmSaveGather::CharacterFrom(*Saved.Character, *Record))
		|| !TestTrue(TEXT("set-up: the record loads into the second player"),
					 FCataclysmSaveApply::CharacterInto(*Record, *Loaded.Character, Refused, Why)))
	{
		AddError(Why);
		return false;
	}
	AddInfo(FString::Printf(TEXT("AFTER THE LOAD: %s"), *Loaded.Character->HandsAndKeysLine()));
	TestTrue(TEXT("CONTROL: the loaded keys hold the Axe's skills"),
			 EveryWeaponKeyIs(RowsOnKeys(Loaded), TEXT("Demonic_Axe_")));
	const FCataclysmItem* FistAfterLoad = Loaded.Bag->ItemAt(FistCell);
	if (!TestTrue(TEXT("CONTROL: the Fist is in the loaded bag, in the same cell"),
				  FistAfterLoad && FistAfterLoad->Base == FistBase))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FString> BarAfterLoad = BarOnKeys(Loaded);
	if (!RightPress(*this, Loaded, FistCell, TEXT("the Fist, after the load")))
	{
		return false;
	}
	ExpectTheAxesSkillsKept(*this, Loaded, BarAfterLoad);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
