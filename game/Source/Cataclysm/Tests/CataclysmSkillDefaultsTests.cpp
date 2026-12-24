// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmConsumptionDoubleCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Data/CataclysmDataRows.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Items/CataclysmWearing.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"

/**
 * The keys stay as they are when a weapon goes on or off, a built skill takes a key before one that does nothing, and
 * what the keys hold is saved. Issue #837, slice 1 of 2026-11-24.
 *
 * THE RULING. The owner, 2026-11-24, issue #837, chosen option verbatim: "Approve all three (Recommended)", every
 * recommendation of the plan (`plan_skill_selection.md`): Q1 the keys stay as they are when a second weapon goes on,
 * its skills joining the pool; Q2 a skill that is not built yet does not take a key a built skill made for it could;
 * Q7 a choice whose weapon is off survives a load; Q10 a row chosen for another key stays refused while a remembered
 * default simply moves.
 *
 * WHAT THESE GUARD. `UCataclysmWeaponSkills::FillWithChoices` (the remembered defaults after the choices, built rows
 * first) and `DefaultFillFrom`; `ACataclysmPlayerState::RememberDefaults`, `ForgetRememberedDefaults` and
 * `RestoreSkillChoices`; the pawn handing the defaults over and remembering after a fill from worn weapons; and the
 * character record's `RememberedDefaults` with `FCataclysmSaveApply::CharacterInto` putting the choices back before its
 * one fill.
 *
 * THE REAL TABLE, `DT_WeaponSkills`, and a possessed player that begins wearing the Greataxe, carrying Demonic, its
 * creation type. Each weapon here carries the types it is made with and nothing else.
 */
namespace CataclysmSkillDefaultsTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	const FName Demonic(TEXT("Demonic"));
	const FName PyroclasmRow(TEXT("Demonic_Greataxe_Ultimate"));

	/** The six keys a skill can be put on: every slot but the basic attack. */
	const TArray<ECataclysmAbilitySlot>& SixKeys()
	{
		static const TArray<ECataclysmAbilitySlot> Keys = {
			ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special, ECataclysmAbilitySlot::Support,
			ECataclysmAbilitySlot::Aura, ECataclysmAbilitySlot::Ultimate, ECataclysmAbilitySlot::Movement};
		return Keys;
	}

	/** The parts of one possessed player a test reads. */
	struct FDefaultsCarrier
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;

		bool IsComplete() const { return Character && State && Equipment && Slots; }
	};

	/** A possessed player wearing the Greataxe it begins with, carrying Demonic. One set-up check. */
	FDefaultsCarrier SpawnDefaultsCarrier(FAutomationTestBase& Test, UWorld* World,
										  const FVector& Where = FVector::ZeroVector)
	{
		FDefaultsCarrier Made;
		ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		Made.Character = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
		if (PlayerState && Controller && Made.Character)
		{
			Controller->SetPlayerState(PlayerState);
			Controller->Possess(Made.Character);
		}
		Made.State = Made.Character ? Made.Character->GetPlayerState<ACataclysmPlayerState>() : nullptr;
		Made.Equipment = Made.Character ? Made.Character->GetEquipment() : nullptr;
		Made.Slots = Made.Character ? Made.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
		if (!Test.TestTrue(TEXT("set-up: a possessed player with its state, equipment and weapon slots"),
						   Made.IsComplete()))
		{
			return FDefaultsCarrier();
		}
		return Made;
	}

	/**
	 * A COPY OF THE LOADED WEAPON SKILL TABLE in which every named row whose key begins `RowPrefix` states no shape and
	 * no shape numbers, for the player's weapon slots (`UCataclysmWeaponSlotsComponent::SetWeaponSkillTable`)
	 * to read: a skill with no shape made in the test, so the test does not depend on a live row staying unshaped.
	 * Null, with the reason reported, when the table does not load or no named row begins so. Issue #2928, the War
	 * weapon skills' window 1, 2026-11-28.
	 */
	UDataTable* DefaultsTableWithNoShapeFor(FAutomationTestBase& Test, const TCHAR* RowPrefix)
	{
		const UDataTable* Loaded = UCataclysmWeaponSkills::LoadGeneratedTable();
		UDataTable* Copy = Loaded ? DuplicateObject<UDataTable>(Loaded, GetTransientPackage()) : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a copy of the weapon skill table"), Copy))
		{
			return nullptr;
		}
		int32 Emptied = 0;
		for (const TPair<FName, uint8*>& Each : Copy->GetRowMap())
		{
			FCataclysmWeaponSkillRow* Row = reinterpret_cast<FCataclysmWeaponSkillRow*>(Each.Value);
			if (Row && !Row->SkillName.IsEmpty() && Each.Key.ToString().StartsWith(RowPrefix, ESearchCase::CaseSensitive))
			{
				Row->Shape.Reset();
				Row->ShapeParams.Reset();
				++Emptied;
			}
		}
		// THE CONTROL: the prefix names at least one named skill, so the copy is not the table as loaded.
		if (!Test.TestTrue(FString::Printf(TEXT("set-up: the copy empties the shape of %d named row(s) beginning %s"),
										   Emptied, RowPrefix),
						   Emptied > 0))
		{
			return nullptr;
		}
		return Copy;
	}

	/** A weapon of this base carrying these types and nothing else. */
	FCataclysmItem DefaultsWeapon(const TCHAR* Base, const TArray<FName>& Types)
	{
		FCataclysmItem Made;
		Made.Base = FName(Base);
		Made.GearLevel = 0;
		Made.DamageTypes = Types;
		return Made;
	}

	/** Put a weapon on in `Slot` through the component's own equip, which announces and so fills. One check. */
	bool WearIn(FAutomationTestBase& Test, const FDefaultsCarrier& Carrier, const FCataclysmItem& Item,
				ECataclysmGearSlot Slot)
	{
		FCataclysmItem Removed;
		FCataclysmItem AlsoRemoved;
		const ECataclysmEquipResult Result = Carrier.Equipment->EquipInto(Item, Slot, Removed, AlsoRemoved);
		return Test.TestTrue(*FString::Printf(TEXT("set-up: %s goes on"), *Item.Base.ToString()),
							 Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
	}

	/** Take what `Slot` holds off through the component, which announces and so fills. One check. */
	bool TakeOff(FAutomationTestBase& Test, const FDefaultsCarrier& Carrier, ECataclysmGearSlot Slot)
	{
		FCataclysmItem Removed;
		return Test.TestTrue(TEXT("set-up: a weapon comes off"), Carrier.Equipment->Unequip(Slot, Removed));
	}

	/** The row on each of the six keys, None for an empty key. */
	TMap<ECataclysmAbilitySlot, FName> RowsOnKeys(const UCataclysmWeaponSlotsComponent* Slots)
	{
		TMap<ECataclysmAbilitySlot, FName> Out;
		for (const ECataclysmAbilitySlot Key : SixKeys())
		{
			Out.Add(Key, NAME_None);
		}
		for (const FCataclysmWeaponSkill& Skill : Slots->GetAvailableSkills())
		{
			if (Out.Contains(Skill.Slot))
			{
				Out[Skill.Slot] = Skill.RowName;
			}
		}
		return Out;
	}

	/** "Heavy Demonic_Axe_Heavy, Special ..." for a message. */
	FString Described(const TMap<ECataclysmAbilitySlot, FName>& Rows)
	{
		TArray<FString> Parts;
		for (const ECataclysmAbilitySlot Key : SixKeys())
		{
			const FName* Row = Rows.Find(Key);
			Parts.Add(FString::Printf(TEXT("%s %s"), *ACataclysmPlayerState::SkillSlotName(Key),
									  Row ? *Row->ToString() : TEXT("-")));
		}
		return FString::Join(Parts, TEXT(", "));
	}

	/** Every row on a key that is not an Aura belongs to `Prefix` (an Aura is shared by every weapon). */
	bool EveryWeaponKeyIs(const TMap<ECataclysmAbilitySlot, FName>& Rows, const FString& Prefix)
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

	/** Whether any row in a list of entries is on `Key` with `Row`. */
	bool Lists(const TArray<FCataclysmSkillChoice>& Entries, ECataclysmAbilitySlot Key, FName Row)
	{
		return Entries.ContainsByPredicate([Key, Row](const FCataclysmSkillChoice& Entry)
			{ return Entry.Slot == Key && Entry.SkillRow == Row; });
	}

	/** The Greataxe off, a Demonic Axe alone in Weapon2, then a Demonic Fist put on in Weapon1. Three checks. */
	bool AxeThenFist(FAutomationTestBase& Test, const FDefaultsCarrier& Carrier)
	{
		return WearIn(Test, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), ECataclysmGearSlot::Weapon2)
			&& Test.TestTrue(TEXT("set-up: the Axe alone holds the Demonic Axe's keys"),
							 EveryWeaponKeyIs(RowsOnKeys(Carrier.Slots), TEXT("Demonic_Axe_")))
			&& WearIn(Test, Carrier, DefaultsWeapon(TEXT("Weapon_Fist"), {Demonic}), ECataclysmGearSlot::Weapon1);
	}
}


// ---------------------------------------------------------------------------------------------------------------------
// SD1. A second weapon leaves every key as it was.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsSecondWeaponTest,
	"Cataclysm.SkillDefaults.ASecondWeaponLeavesEveryKeyAsItWas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Demonic Axe alone in Weapon2, then a Demonic Fist in Weapon1: the keys are still the Demonic Axe's (Q1). CONTROL:
 * the default fill of the same pool names the Fist's, so the rule before slice 1 would have moved every key.
 */
bool FCataclysmSkillDefaultsSecondWeaponTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete() || !AxeThenFist(*this, Carrier))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
	AddInfo(FString::Printf(TEXT("SECOND WEAPON: %s"), *Described(Rows)));
	TestTrue(TEXT("**every key still holds the Demonic Axe's skill**"), EveryWeaponKeyIs(Rows, TEXT("Demonic_Axe_")));

	TMap<ECataclysmAbilitySlot, FName> Default;
	for (const FCataclysmWeaponSkill& Skill : UCataclysmWeaponSkills::DefaultFillFrom(Carrier.Slots->GetSkillPool()))
	{
		Default.Add(Skill.Slot, Skill.RowName);
	}
	TestTrue(TEXT("CONTROL: the default fill of the same pool is the Demonic Fist's"),
			 EveryWeaponKeyIs(Default, TEXT("Demonic_Fist_")));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD2. The second weapon's skills are in the pool and on no key.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsInThePoolTest,
	"Cataclysm.SkillDefaults.TheSecondWeaponsSkillsAreInThePoolAndOnNoKey",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** After SD1's two weapons, the Demonic Fist's five rows are in the pool and none is on a key. */
bool FCataclysmSkillDefaultsInThePoolTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete() || !AxeThenFist(*this, Carrier))
	{
		return false;
	}
	int32 FistRows = 0;
	for (const FCataclysmWeaponSkill& Skill : Carrier.Slots->GetSkillPool())
	{
		FistRows += Skill.RowName.ToString().StartsWith(TEXT("Demonic_Fist_")) ? 1 : 0;
	}
	TestEqual(TEXT("the Demonic Fist's five rows are in the pool"), FistRows, 5);
	int32 OnKeys = 0;
	for (const TPair<ECataclysmAbilitySlot, FName>& Entry : RowsOnKeys(Carrier.Slots))
	{
		OnKeys += Entry.Value.ToString().StartsWith(TEXT("Demonic_Fist_")) ? 1 : 0;
	}
	TestEqual(TEXT("and none of them is on a key"), OnKeys, 0);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD3. Taking a weapon off changes only the keys its skills held.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsTakenOffTest,
	"Cataclysm.SkillDefaults.TakingAWeaponOffChangesOnlyTheKeysItsSkillsHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Axe and the Fist, with the Fist's heavy attack chosen for the Heavy key; the Fist taken off: the Heavy key takes
 * the Axe's heavy attack, and every other key holds what it held. The choice is kept (Q5).
 */
bool FCataclysmSkillDefaultsTakenOffTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	FString Reason;
	if (!Carrier.IsComplete() || !AxeThenFist(*this, Carrier)
		|| !TestTrue(TEXT("set-up: the Fist's heavy attack is chosen for the Heavy key"),
					 Carrier.State->AssignSkill(ECataclysmAbilitySlot::Heavy, FName(TEXT("Demonic_Fist_Heavy")), Reason)))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FName> Before = RowsOnKeys(Carrier.Slots);
	if (!TakeOff(*this, Carrier, ECataclysmGearSlot::Weapon1))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FName> After = RowsOnKeys(Carrier.Slots);
	AddInfo(FString::Printf(TEXT("TAKEN OFF: before %s; after %s"), *Described(Before), *Described(After)));
	TestEqual(TEXT("the Heavy key takes the Axe's heavy attack"), After[ECataclysmAbilitySlot::Heavy],
			  FName(TEXT("Demonic_Axe_Heavy")));
	for (const ECataclysmAbilitySlot Key : SixKeys())
	{
		if (Key != ECataclysmAbilitySlot::Heavy)
		{
			TestEqual(*FString::Printf(TEXT("the %s key is as it was"), *ACataclysmPlayerState::SkillSlotName(Key)),
					  After[Key], Before[Key]);
		}
	}
	TestTrue(TEXT("and the choice is kept for when the Fist returns"),
			 Lists(Carrier.State->GetSkillAssignment(), ECataclysmAbilitySlot::Heavy, FName(TEXT("Demonic_Fist_Heavy"))));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD4. A weapon put on later keeps its keys when the old one comes back.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsForgottenTest,
	"Cataclysm.SkillDefaults.AWeaponPutOnLaterKeepsItsKeysWhenTheOldOneComesBackInTheOtherHand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Demonic Axe alone; a Demonic Dagger worn over it in the same hand, so the Axe comes off and the keys become the
 * Dagger's; then the Axe put on again in the other hand: the keys stay the Dagger's, which was put on after the Axe had
 * left them, or in its place (the owner's "the keys stay as they are"; the coordinating session, 2026-12-24).
 */
bool FCataclysmSkillDefaultsForgottenTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete()
		|| !WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), ECataclysmGearSlot::Weapon2)
		|| !WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Dagger"), {Demonic}), ECataclysmGearSlot::Weapon2))
	{
		return false;
	}
	TestTrue(TEXT("control: the Dagger over the Axe holds the Dagger's keys"),
			 EveryWeaponKeyIs(RowsOnKeys(Carrier.Slots), TEXT("Demonic_Dagger_")));
	if (!WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), ECataclysmGearSlot::Weapon1))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
	AddInfo(FString::Printf(TEXT("FORGOTTEN: %s"), *Described(Rows)));
	TestTrue(TEXT("**the Axe back in Weapon1, the keys are still the Dagger's**"),
			 EveryWeaponKeyIs(Rows, TEXT("Demonic_Dagger_")));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD4b. A key gets its skill back with the weapon that took it.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsBackTest,
	"Cataclysm.SkillDefaults.AKeyGetsItsSkillBackWithTheWeaponThatTookIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's wand and shield of 2026-12-23: with the wand off for a second the shield's Fortress took the Ultimate key and
 * kept it when the wand was back. Ruled by the coordinating session on 2026-12-24: Requiem gets it back, because the shield
 * was already worn when the wand left. What a weapon put on later brought keeps its key as long as that weapon is worn, and so does a
 * skill the player has put on a key by hand meanwhile. THE SHIELD HAS NO HEAVY ATTACK HERE, so that a sword brings one.
 */
bool FCataclysmSkillDefaultsBackTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;
	const FCataclysmItem Wand = DefaultsWeapon(TEXT("Weapon_Wand"), {FName(TEXT("Death"))});
	const FCataclysmItem Shield = DefaultsWeapon(TEXT("Weapon_Shield"), {FName(TEXT("War"))});
	const FCataclysmItem Sword = DefaultsWeapon(TEXT("Weapon_Sword"), {Demonic});
	const TCHAR* const OfWand = TEXT("Death_Wand_");
	const TCHAR* const OfShield = TEXT("War_Shield_");
	const TCHAR* const OfSword = TEXT("Demonic_Sword_");
	constexpr ECataclysmGearSlot One = ECataclysmGearSlot::Weapon1;
	constexpr ECataclysmGearSlot Two = ECataclysmGearSlot::Weapon2;

	enum class ECase { WandOffAndOn, ByHand, SwordStays, SwordGoes };
	for (const ECase Case : {ECase::WandOffAndOn, ECase::ByHand, ECase::SwordStays, ECase::SwordGoes})
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
		const UDataTable* const Loaded = UCataclysmWeaponSkills::LoadGeneratedTable();
		UDataTable* const NoShieldHeavy = Loaded ? DuplicateObject<UDataTable>(Loaded, GetTransientPackage()) : nullptr;
		if (!Carrier.IsComplete() || !TestNotNull(TEXT("set-up: a copy of the skill table"), NoShieldHeavy))
		{
			return false;
		}
		NoShieldHeavy->RemoveRow(FName(TEXT("War_Shield_Heavy")));
		Carrier.Slots->SetWeaponSkillTable(NoShieldHeavy);

		// HEAVY, and every other key but the Aura, which every weapon shares.
		const auto KeysAre = [&](const TCHAR* What, const TCHAR* HeavyOf, const TCHAR* OthersOf)
		{
			const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
			AddInfo(FString::Printf(TEXT("%s: %s"), What, *Described(Rows)));
			bool bAll = true;
			for (const TPair<ECataclysmAbilitySlot, FName>& Key : Rows)
			{
				const TCHAR* const Of = Key.Key == ECataclysmAbilitySlot::Heavy ? HeavyOf : OthersOf;
				bAll &= Key.Key == ECataclysmAbilitySlot::Aura || (Of ? Key.Value.ToString().StartsWith(Of) : Key.Value.IsNone());
			}
			return TestTrue(What, bAll);
		};

		if (!WearIn(*this, Carrier, Wand, One) || !WearIn(*this, Carrier, Shield, Two)
			|| !KeysAre(TEXT("set-up: wand and shield, the wand's skills"), OfWand, OfWand)
			|| !TakeOff(*this, Carrier, One)
			|| !KeysAre(TEXT("set-up: the wand off, the shield's, which has no heavy attack"), nullptr, OfShield))
		{
			return false;
		}
		if (Case == ECase::WandOffAndOn)
		{
			WearIn(*this, Carrier, Wand, One);
			KeysAre(TEXT("**the wand on again, every key has its skill back**"), OfWand, OfWand);
			continue;
		}
		if (Case == ECase::ByHand)
		{
			const FName Fortress(TEXT("War_Shield_Ultimate"));
			FString Reason;
			TestTrue(TEXT("set-up: Fortress is put on the Ultimate key by hand"),
					 Carrier.State->AssignSkill(ECataclysmAbilitySlot::Ultimate, Fortress, Reason));
			WearIn(*this, Carrier, Wand, One);
			const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
			TestEqual(TEXT("**what was put there by hand stays**"), Rows[ECataclysmAbilitySlot::Ultimate], Fortress);
			TestTrue(TEXT("and another key has the wand's again"), Rows[ECataclysmAbilitySlot::Special].ToString().StartsWith(OfWand));
			continue;
		}
		if (!WearIn(*this, Carrier, Sword, One)
			|| !KeysAre(TEXT("set-up: a sword beside the shield fills the key that was empty"), OfSword, OfShield))
		{
			return false;
		}
		if (Case == ECase::SwordStays)
		{
			WearIn(*this, Carrier, Wand, Two);
			KeysAre(TEXT("**the wand in the shield's hand: the sword keeps its key, the shield's are the wand's**"), OfSword, OfWand);
			continue;
		}
		if (TakeOff(*this, Carrier, One) && WearIn(*this, Carrier, Wand, One))
		{
			KeysAre(TEXT("**the sword off again and the wand on: the wand's**"), OfWand, OfWand);
		}
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD5. A choice whose weapon comes off still returns with it.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsChoiceReturnsTest,
	"Cataclysm.SkillDefaults.AChoiceWhoseWeaponComesOffStillReturnsWithIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * SD4's control (Q5): the Axe's heavy attack CHOSEN for the Heavy key; the Dagger worn over the Axe, so the Heavy key
 * shows the Dagger's; the Axe back in the other hand: the Heavy key holds the chosen Axe skill again.
 */
bool FCataclysmSkillDefaultsChoiceReturnsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	FString Reason;
	const FName AxeHeavy(TEXT("Demonic_Axe_Heavy"));
	if (!Carrier.IsComplete()
		|| !WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), ECataclysmGearSlot::Weapon2)
		|| !TestTrue(TEXT("set-up: the Axe's heavy attack is chosen for the Heavy key"),
					 Carrier.State->AssignSkill(ECataclysmAbilitySlot::Heavy, AxeHeavy, Reason))
		|| !WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Dagger"), {Demonic}), ECataclysmGearSlot::Weapon2))
	{
		return false;
	}
	TestEqual(TEXT("control: with the Axe off the Heavy key shows the Dagger's"),
			  RowsOnKeys(Carrier.Slots)[ECataclysmAbilitySlot::Heavy], FName(TEXT("Demonic_Dagger_Heavy")));
	if (!WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), ECataclysmGearSlot::Weapon1))
	{
		return false;
	}
	TestEqual(TEXT("**the Axe back, the Heavy key holds the chosen Axe skill**"),
			  RowsOnKeys(Carrier.Slots)[ECataclysmAbilitySlot::Heavy], AxeHeavy);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD6. A fresh bar is the creation type first, then Weapon1.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsFreshBarTest,
	"Cataclysm.SkillDefaults.AFreshBarIsTheCreationTypeFirstThenWeaponOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The regression anchor for Q11 of 2026-10-25: with nothing remembered and nothing chosen, a Fist in Weapon1 and an Axe
 * in Weapon2, both Demonic, fill the Fist's skills, the weapon in Weapon1 first. CONTROL: before the defaults are
 * forgotten the keys are the Axe's, put on first.
 */
bool FCataclysmSkillDefaultsFreshBarTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete() || !AxeThenFist(*this, Carrier))
	{
		return false;
	}
	TestTrue(TEXT("control: remembered, the keys are the Axe's"),
			 EveryWeaponKeyIs(RowsOnKeys(Carrier.Slots), TEXT("Demonic_Axe_")));
	Carrier.State->ForgetRememberedDefaults();
	Carrier.Character->RefillAbilitySlots();
	const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
	AddInfo(FString::Printf(TEXT("FRESH BAR: %s"), *Described(Rows)));
	TestTrue(TEXT("**nothing remembered, the keys are the Fist's, Weapon1 first**"),
			 EveryWeaponKeyIs(Rows, TEXT("Demonic_Fist_")));
	TestEqual(TEXT("and the Aura is the creation type's"), Rows[ECataclysmAbilitySlot::Aura],
			  FName(TEXT("Demonic_All_Aura")));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD7. No weapon worn forgets the remembered defaults.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsNoWeaponTest,
	"Cataclysm.SkillDefaults.NoWeaponWornForgetsTheRememberedDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * R4: the Greataxe remembers six; everything taken off, nothing is remembered; a Demonic Axe put on alone then fills
 * the Axe's. CONTROL: before, the Greataxe's six were remembered.
 */
bool FCataclysmSkillDefaultsNoWeaponTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete())
	{
		return false;
	}
	TestEqual(TEXT("control: the Greataxe's six are remembered"), Carrier.State->GetRememberedDefaults().Num(), 6);
	Carrier.Equipment->UnequipEverything();
	TestEqual(TEXT("**nothing worn, nothing is remembered**"), Carrier.State->GetRememberedDefaults().Num(), 0);
	if (!WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), ECataclysmGearSlot::Weapon1))
	{
		return false;
	}
	TestTrue(TEXT("and the Axe put on alone fills its own"),
			 EveryWeaponKeyIs(RowsOnKeys(Carrier.Slots), TEXT("Demonic_Axe_")));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD8. A remembered skill chosen for another key moves, and its key takes the next.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsMovesTest,
	"Cataclysm.SkillDefaults.ASkillRememberedOnAnotherKeyMovesWhenChosenAndThatKeyTakesTheNext",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * O4 and Q10: with the Axe's keys remembered beside the Fist, the Axe's heavy attack chosen for the Special key is not
 * refused: it moves there, and the Heavy key takes the next heavy attack in the pool, the Fist's. CONTROL: a skill
 * CHOSEN for another key is still refused ("Clear that slot first").
 */
bool FCataclysmSkillDefaultsMovesTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	FString Reason;
	const FName AxeHeavy(TEXT("Demonic_Axe_Heavy"));
	if (!Carrier.IsComplete() || !AxeThenFist(*this, Carrier)
		|| !TestTrue(TEXT("set-up: the Axe's heavy attack is remembered on the Heavy key"),
					 Lists(Carrier.State->GetRememberedDefaults(), ECataclysmAbilitySlot::Heavy, AxeHeavy)))
	{
		return false;
	}
	TestTrue(TEXT("**a remembered skill chosen for another key is not refused**"),
			 Carrier.State->AssignSkill(ECataclysmAbilitySlot::Special, AxeHeavy, Reason));
	const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
	AddInfo(FString::Printf(TEXT("MOVED: %s (%s)"), *Described(Rows), *Reason));
	TestEqual(TEXT("it is on the Special key"), Rows[ECataclysmAbilitySlot::Special], AxeHeavy);
	TestEqual(TEXT("and the Heavy key takes the next, the Fist's"), Rows[ECataclysmAbilitySlot::Heavy],
			  FName(TEXT("Demonic_Fist_Heavy")));
	TestFalse(TEXT("and it is no longer remembered on the Heavy key"),
			  Lists(Carrier.State->GetRememberedDefaults(), ECataclysmAbilitySlot::Heavy, AxeHeavy));
	TestFalse(TEXT("CONTROL: a skill CHOSEN for another key is still refused"),
			  Carrier.State->AssignSkill(ECataclysmAbilitySlot::Ultimate, AxeHeavy, Reason));
	TestTrue(TEXT("CONTROL: saying which key to clear"), Reason.Contains(TEXT("Clear that slot first")));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD9. "Clear the slot" gives the default and remembers it.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsClearTest,
	"Cataclysm.SkillDefaults.ClearTheSlotGivesTheDefaultAndRemembersIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * O5: with the Axe's keys remembered beside the Fist, the Fist's heavy attack chosen for the Heavy key is not
 * remembered there; cleared, the key shows its default, the first heavy attack in the pool (the Fist's, Weapon1), and
 * that default is remembered.
 */
bool FCataclysmSkillDefaultsClearTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	FString Reason;
	const FName FistHeavy(TEXT("Demonic_Fist_Heavy"));
	if (!Carrier.IsComplete() || !AxeThenFist(*this, Carrier)
		|| !TestTrue(TEXT("set-up: the Fist's heavy attack is chosen for the Heavy key"),
					 Carrier.State->AssignSkill(ECataclysmAbilitySlot::Heavy, FistHeavy, Reason)))
	{
		return false;
	}
	TestFalse(TEXT("control: a chosen key is not remembered"),
			  Carrier.State->GetRememberedDefaults().ContainsByPredicate([](const FCataclysmSkillChoice& Entry)
				  { return Entry.Slot == ECataclysmAbilitySlot::Heavy; }));
	TestTrue(TEXT("set-up: the choice is cleared"), Carrier.State->ClearSkillChoice(ECataclysmAbilitySlot::Heavy));
	TestEqual(TEXT("nothing is chosen"), Carrier.State->GetSkillAssignment().Num(), 0);
	const FName Shown = RowsOnKeys(Carrier.Slots)[ECataclysmAbilitySlot::Heavy];
	TestEqual(TEXT("the Heavy key shows its default, the first heavy attack in the pool"), Shown, FistHeavy);
	TestTrue(TEXT("**and that default is remembered**"),
			 Lists(Carrier.State->GetRememberedDefaults(), ECataclysmAbilitySlot::Heavy, Shown));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD10. A built skill takes a key before a placeholder.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsBuiltFirstTest,
	"Cataclysm.SkillDefaults.AWorkingSkillTakesAKeyBeforeAPlaceholder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Q2: the owner's set of 2026-11-24, an Axe carrying Famine and War in Weapon1 and a Whip carrying War, Pestilence,
 * Death and Chaos in Weapon2, filled with nothing remembered and nothing chosen. Every key for which a BUILT skill is in
 * the pool holds a built one. CONTROL: for at least one such key the first pool entry made for it is not built, so the
 * rule before slice 1 gave it a skill that does nothing. Prints "BUILT FIRST".
 *
 * THE SKILLS THAT DO NOTHING ARE MADE IN THE TEST since issue #2928 (the War weapon skills' window 1, 2026-11-28): the
 * War Axe's five, with their shapes emptied in a copy of the table the player's weapon slots read. Until then the
 * control leaned on live War rows staying unshaped, which every War slice takes away.
 */
bool FCataclysmSkillDefaultsBuiltFirstTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	const FName War(TEXT("War"));
	UDataTable* Shapeless = Carrier.IsComplete() ? DefaultsTableWithNoShapeFor(*this, TEXT("War_Axe_")) : nullptr;
	if (!Shapeless)
	{
		return false;
	}
	Carrier.Slots->SetWeaponSkillTable(Shapeless);
	if (!WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {FName(TEXT("Famine")), War}),
				   ECataclysmGearSlot::Weapon1)
		|| !WearIn(*this, Carrier,
				   DefaultsWeapon(TEXT("Weapon_Whip"), {War, FName(TEXT("Pestilence")), FName(TEXT("Death")),
														FName(TEXT("Chaos"))}),
				   ECataclysmGearSlot::Weapon2))
	{
		return false;
	}
	Carrier.State->ForgetRememberedDefaults();
	Carrier.Character->RefillAbilitySlots();

	const TArray<FCataclysmWeaponSkill>& Pool = Carrier.Slots->GetSkillPool();
	int32 KeysAPlaceholderLedIn = 0;
	for (const ECataclysmAbilitySlot Key : SixKeys())
	{
		const FCataclysmWeaponSkill* First = Pool.FindByPredicate([Key](const FCataclysmWeaponSkill& Skill)
			{ return UCataclysmWeaponSkills::DesignedSlotOf(Skill) == Key; });
		const bool bABuiltOne = Pool.ContainsByPredicate([Key](const FCataclysmWeaponSkill& Skill)
			{ return UCataclysmWeaponSkills::DesignedSlotOf(Skill) == Key && UCataclysmWeaponSkills::IsBuilt(Skill); });
		const FCataclysmWeaponSkill* Held = Carrier.Slots->GetAvailableSkills().FindByPredicate(
			[Key](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Key; });
		const FString KeyName = ACataclysmPlayerState::SkillSlotName(Key);
		AddInfo(FString::Printf(TEXT("BUILT FIRST: %s holds %s (%s); the pool's first for it %s (%s)"), *KeyName,
								Held ? *Held->Name : TEXT("nothing"),
								Held && UCataclysmWeaponSkills::IsBuilt(*Held) ? TEXT("built") : TEXT("not built"),
								First ? *First->Name : TEXT("nothing"),
								First && UCataclysmWeaponSkills::IsBuilt(*First) ? TEXT("built") : TEXT("not built")));
		if (bABuiltOne)
		{
			TestTrue(*FString::Printf(TEXT("**the %s key holds a built skill**"), *KeyName),
					 Held && UCataclysmWeaponSkills::IsBuilt(*Held));
			KeysAPlaceholderLedIn += First && !UCataclysmWeaponSkills::IsBuilt(*First) ? 1 : 0;
		}
	}
	TestTrue(TEXT("CONTROL: for at least one key the pool's first entry does nothing"), KeysAPlaceholderLedIn > 0);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD11. A placeholder still takes a key nothing built is made for.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsPlaceholderKeptTest,
	"Cataclysm.SkillDefaults.APlaceholderStillTakesAKeyNothingWorkingIsMadeFor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * SD10's control: a War Axe alone, whose five weapon skills are not built. Each of its keys still holds one (a key with
 * something made for it stays empty only when nothing is, O4), and the not-built skills are on keys.
 *
 * THE FIVE ARE MADE NOT BUILT IN THE TEST since issue #2928 (the War weapon skills' window 1, 2026-11-28): their
 * shapes are emptied in a copy of the table the player's weapon slots read. Until then the test named a live War
 * weapon, and each War slice that shaped its rows broke it (the Axe in WS1, the Dagger waiting on WS3).
 */
bool FCataclysmSkillDefaultsPlaceholderKeptTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	UDataTable* Shapeless = Carrier.IsComplete() ? DefaultsTableWithNoShapeFor(*this, TEXT("War_Axe_")) : nullptr;
	if (!Shapeless)
	{
		return false;
	}
	Carrier.Slots->SetWeaponSkillTable(Shapeless);
	if (!WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {FName(TEXT("War"))}), ECataclysmGearSlot::Weapon2))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
	AddInfo(FString::Printf(TEXT("PLACEHOLDERS: %s"), *Described(Rows)));
	int32 NotBuiltOnKeys = 0;
	for (const FCataclysmWeaponSkill& Skill : Carrier.Slots->GetAvailableSkills())
	{
		NotBuiltOnKeys += Skill.Slot != ECataclysmAbilitySlot::BasicAttack && !UCataclysmWeaponSkills::IsBuilt(Skill) ? 1 : 0;
	}
	TestTrue(TEXT("every key the War Axe makes a skill for holds one"),
			 EveryWeaponKeyIs(Rows, TEXT("War_Axe_")));
	TestTrue(TEXT("**and its five not-built skills are on keys**"), NotBuiltOnKeys >= 5);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD12. The remembered defaults are written and put back before the fill.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsSavedTest,
	"Cataclysm.SkillDefaults.RememberedDefaultsAreWrittenAndPutBackBeforeTheFill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character wearing a Fist (Weapon1) and an Axe (Weapon2) whose keys hold the Axe's, gathered into a record and put
 * into a second player: its keys hold the Axe's. CONTROL: the default fill of that pool is the Fist's, so the keys are
 * what was remembered and not a fresh fill.
 */
bool FCataclysmSkillDefaultsSavedTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	const FDefaultsCarrier Fresh = SpawnDefaultsCarrier(*this, World, FVector(2000.0f, 0.0f, 0.0f));
	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	if (!Carrier.IsComplete() || !Fresh.IsComplete() || !AxeThenFist(*this, Carrier)
		|| !TestTrue(TEXT("set-up: the record is gathered"), FCataclysmSaveGather::CharacterFrom(*Carrier.Character, *Record)))
	{
		return false;
	}
	TestTrue(TEXT("the record holds the Axe's heavy attack remembered on the Heavy key"),
			 Lists(Record->RememberedDefaults, ECataclysmAbilitySlot::Heavy, FName(TEXT("Demonic_Axe_Heavy"))));
	int32 Refused = 0;
	FString Why;
	if (!TestTrue(TEXT("set-up: the record loads into the second player"),
				  FCataclysmSaveApply::CharacterInto(*Record, *Fresh.Character, Refused, Why)))
	{
		AddError(Why);
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Fresh.Slots);
	AddInfo(FString::Printf(TEXT("LOADED KEYS: %s"), *Described(Rows)));
	TestTrue(TEXT("**the loaded keys are the Axe's**"), EveryWeaponKeyIs(Rows, TEXT("Demonic_Axe_")));
	TestEqual(TEXT("and no choice was refused"), Refused, 0);
	TMap<ECataclysmAbilitySlot, FName> Default;
	for (const FCataclysmWeaponSkill& Skill : UCataclysmWeaponSkills::DefaultFillFrom(Fresh.Slots->GetSkillPool()))
	{
		Default.Add(Skill.Slot, Skill.RowName);
	}
	TestTrue(TEXT("CONTROL: the default fill of the loaded pool is the Fist's"),
			 EveryWeaponKeyIs(Default, TEXT("Demonic_Fist_")));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD13. A choice whose weapon is off survives a load.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsChoiceLoadedTest,
	"Cataclysm.SkillDefaults.AChoiceWhoseWeaponIsOffSurvivesALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Q7: Pyroclasm chosen for the Heavy key, then a Demonic Sword worn over the Greataxe, so the choice's weapon is off;
 * gathered and put into a second player, the choice is still there and nothing was refused; the Greataxe put on it, its
 * Heavy key holds Pyroclasm. CONTROL: the second player's pool has no Pyroclasm, so `AssignSkill`, which the load used
 * until slice 1, refuses it.
 */
bool FCataclysmSkillDefaultsChoiceLoadedTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	const FDefaultsCarrier Fresh = SpawnDefaultsCarrier(*this, World, FVector(2000.0f, 0.0f, 0.0f));
	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	FString Reason;
	if (!Carrier.IsComplete() || !Fresh.IsComplete()
		|| !TestTrue(TEXT("set-up: Pyroclasm is chosen for the Heavy key"),
					 Carrier.State->AssignSkill(ECataclysmAbilitySlot::Heavy, PyroclasmRow, Reason))
		|| !WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Sword"), {Demonic}), ECataclysmGearSlot::Weapon1)
		|| !TestTrue(TEXT("set-up: the record is gathered"), FCataclysmSaveGather::CharacterFrom(*Carrier.Character, *Record)))
	{
		return false;
	}
	int32 Refused = 0;
	FString Why;
	if (!TestTrue(TEXT("set-up: the record loads into the second player"),
				  FCataclysmSaveApply::CharacterInto(*Record, *Fresh.Character, Refused, Why)))
	{
		AddError(Why);
		return false;
	}
	TestEqual(TEXT("**no choice was refused**"), Refused, 0);
	TestTrue(TEXT("**and the choice is kept**"),
			 Lists(Fresh.State->GetSkillAssignment(), ECataclysmAbilitySlot::Heavy, PyroclasmRow));
	TestFalse(TEXT("CONTROL: the loaded pool has no Pyroclasm, so AssignSkill refuses it"),
			  ACataclysmPlayerState::RefusalForSkillChoice(ECataclysmAbilitySlot::Heavy, PyroclasmRow,
														   UCataclysmWeaponSkills::LoadGeneratedTable(),
														   Fresh.Slots->GetSkillPool(), TArray<FCataclysmSkillChoice>())
				  .IsEmpty());
	if (!WearIn(*this, Fresh, DefaultsWeapon(TEXT("Weapon_Greataxe"), {Demonic}), ECataclysmGearSlot::Weapon1))
	{
		return false;
	}
	TestEqual(TEXT("the Greataxe back, the Heavy key holds Pyroclasm"),
			  RowsOnKeys(Fresh.Slots)[ECataclysmAbilitySlot::Heavy], PyroclasmRow);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD15. A double holds the keys the player had.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsDoubleTest,
	"Cataclysm.SkillDefaults.ADoubleHoldsTheKeysThePlayerHad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled by the coordinating session on 2026-11-24: a double holds the keys the player actually had. A character with no
 * choice at all, a Demonic Axe put on before a Demonic Fist, so its keys are the Axe's; its build captured and a double
 * made to wear it: the double's keys are the Axe's. CONTROL: the same build with its remembered defaults emptied gives
 * the double the default fill, the Fist's, Weapon1 first.
 */
bool FCataclysmSkillDefaultsDoubleTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete() || !AxeThenFist(*this, Carrier)
		|| !TestEqual(TEXT("set-up: nothing is chosen"), Carrier.State->GetSkillAssignment().Num(), 0))
	{
		return false;
	}
	const FCataclysmPlayerBuild Build = FCataclysmPlayerBuild::Of(*Carrier.Character);
	const auto KeysOfADoubleWearing = [this, World](const FCataclysmPlayerBuild& Worn, const FVector& Where)
	{
		TMap<ECataclysmAbilitySlot, FName> Out;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmConsumptionDoubleCharacter* Double = World->SpawnActor<ACataclysmConsumptionDoubleCharacter>(
			ACataclysmConsumptionDoubleCharacter::StaticClass(), Where, FRotator::ZeroRotator, Params);
		if (!TestNotNull(TEXT("set-up: a double was spawned"), Double)
			|| !TestTrue(TEXT("set-up: it wears the build"), Double->WearThePlayersBuild(Worn)))
		{
			return Out;
		}
		for (const ECataclysmAbilitySlot Key : SixKeys())
		{
			const FCataclysmWeaponSkill* Held = Double->SkillIn(Key);
			Out.Add(Key, Held ? Held->RowName : NAME_None);
		}
		return Out;
	};
	const TMap<ECataclysmAbilitySlot, FName> Copied = KeysOfADoubleWearing(Build, FVector(3000.0f, 0.0f, 0.0f));
	AddInfo(FString::Printf(TEXT("DOUBLE KEYS: %s"), *Described(Copied)));
	TestTrue(TEXT("**the double's keys are the Axe's, the keys the player had**"),
			 EveryWeaponKeyIs(Copied, TEXT("Demonic_Axe_")));

	FCataclysmPlayerBuild Forgetful = Build;
	Forgetful.RememberedDefaults.Reset();
	const TMap<ECataclysmAbilitySlot, FName> Fresh = KeysOfADoubleWearing(Forgetful, FVector(6000.0f, 0.0f, 0.0f));
	TestTrue(TEXT("CONTROL: with nothing remembered the double holds the default fill, the Fist's"),
			 EveryWeaponKeyIs(Fresh, TEXT("Demonic_Fist_")));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SN1 to SN4 (slice 2). What a new weapon added to the pool is said once, and nothing else says it.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsNoticeTest,
	"Cataclysm.SkillDefaults.AWeaponThatAddsSkillsOnNoKeySaysSo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #837 slice 2, the owner's Q4 of 2026-11-24: a Demonic Axe alone, then a Demonic Fist; the Fist's five skills go
 * on no key (slice 1), so the notice is up, "The Fist adds 5 skills to your pool. Press K, or click a skill box, to
 * choose.", and gone `SkillPoolNoticeSeconds` later. CONTROL: after the Axe alone, which put its skills on keys, nothing
 * was posted. The words for skills not built yet are read from `SkillPoolNoticeFor`.
 */
bool FCataclysmSkillDefaultsNoticeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete()
		|| !WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), ECataclysmGearSlot::Weapon2))
	{
		return false;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	TestFalse(TEXT("control: the Axe alone put its skills on keys and said nothing"),
			  Carrier.Character->SkillPoolNoticeIsUpAt(Now));
	if (!WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Fist"), {Demonic}), ECataclysmGearSlot::Weapon1))
	{
		return false;
	}
	const FString Notice = Carrier.Character->SkillPoolNoticeAt(Now);
	AddInfo(FString::Printf(TEXT("SKILL NOTICE: %s"), *Notice));
	TestEqual(TEXT("**the notice names the Fist and its five skills**"), Notice,
			  FString(TEXT("The Fist adds 5 skills to your pool. Press K, or click a skill box, to choose.")));
	TestFalse(TEXT("and it is gone after its seconds"),
			  Carrier.Character->SkillPoolNoticeIsUpAt(Now + ACataclysmPlayerCharacter::SkillPoolNoticeSeconds + 0.5f));
	TestEqual(TEXT("the words for skills not built yet beside built ones"),
			  ACataclysmPlayerCharacter::SkillPoolNoticeFor(TEXT("Axe"), 1, 4),
			  FString(TEXT("The Axe adds 1 skill to your pool, and 4 not built yet. Press K, or click a skill box, to "
						   "choose.")));
	TestEqual(TEXT("and for weapons that added only skills not built yet"),
			  ACataclysmPlayerCharacter::SkillPoolNoticeFor(FString(), 0, 5),
			  FString(TEXT("Your weapons add 5 skills not built yet to your pool. Press K, or click a skill box, to "
						   "choose.")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsArmourNoticeTest,
	"Cataclysm.SkillDefaults.AChangeOfArmourSaysNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A helm put on beside a Demonic Axe adds nothing to the pool and posts nothing. CONTROL: the Fist after it does. */
bool FCataclysmSkillDefaultsArmourNoticeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	FCataclysmItem Helm;
	Helm.Base = FName(TEXT("Head_Helm"));
	if (!Carrier.IsComplete()
		|| !WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), ECataclysmGearSlot::Weapon2)
		|| !WearIn(*this, Carrier, Helm, ECataclysmGearSlot::Head))
	{
		return false;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	TestFalse(TEXT("**a helm says nothing**"), Carrier.Character->SkillPoolNoticeIsUpAt(Now));
	if (!WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Fist"), {Demonic}), ECataclysmGearSlot::Weapon1))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: the Fist after it does"), Carrier.Character->SkillPoolNoticeIsUpAt(Now));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsPairNoticeTest,
	"Cataclysm.SkillDefaults.AMatchedPairSaysNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The design's "A MATCHED PAIR OF WEAPONS CHANGES NOTHING HERE": a second Demonic Axe beside the first adds nothing to
 * the pool and posts nothing.
 */
bool FCataclysmSkillDefaultsPairNoticeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete()
		|| !WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), ECataclysmGearSlot::Weapon2)
		|| !WearIn(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), ECataclysmGearSlot::Weapon1))
	{
		return false;
	}
	TestFalse(TEXT("**a matched pair says nothing**"),
			  Carrier.Character->SkillPoolNoticeIsUpAt(static_cast<float>(World->GetTimeSeconds())));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsLoadNoticeTest,
	"Cataclysm.SkillDefaults.ALoadSaysNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character with an Axe and a Fist, gathered and loaded into a second player that began with the Greataxe: the load
 * fills the keys and posts no notice (`IsAnnouncingARestore`). CONTROL: the first player posted one when it put the
 * Fist on.
 */
bool FCataclysmSkillDefaultsLoadNoticeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	const FDefaultsCarrier Fresh = SpawnDefaultsCarrier(*this, World, FVector(2000.0f, 0.0f, 0.0f));
	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	if (!Carrier.IsComplete() || !Fresh.IsComplete() || !AxeThenFist(*this, Carrier)
		|| !TestTrue(TEXT("set-up: the record is gathered"), FCataclysmSaveGather::CharacterFrom(*Carrier.Character, *Record)))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: putting the Fist on posted the notice"), Carrier.Character->SkillPoolNoticePostedAtSeconds() >= 0.0f);
	int32 Refused = 0;
	FString Why;
	if (!TestTrue(TEXT("set-up: the record loads into the second player"),
				  FCataclysmSaveApply::CharacterInto(*Record, *Fresh.Character, Refused, Why)))
	{
		AddError(Why);
		return false;
	}
	TestTrue(TEXT("set-up: the loaded keys are the Axe's"), EveryWeaponKeyIs(RowsOnKeys(Fresh.Slots), TEXT("Demonic_Axe_")));
	TestTrue(TEXT("**the load posted no notice**"), Fresh.Character->SkillPoolNoticePostedAtSeconds() < 0.0f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// SD-2982. A second weapon worn from the bag, as the inventory screen wears it, leaves every key as it was. Issue #2982.
// ---------------------------------------------------------------------------------------------------------------------

/**
 * THE OWNER'S REPORT, 2026-11-28, from the packaged build: "The first one goes into a slot, then when you equip a second
 * one it replaces your skills with those of the second weapon." `ASecondWeaponLeavesEveryKeyAsItWas` above passes, and
 * it puts both weapons on through `EquipInto` directly. These put them on as the inventory screen does, out of the bag
 * through `UCataclysmWearing::WearFromCarried`: a click leaves the slot to `Equip`, a drag names it. From the Greataxe
 * the character begins with, as in the packaged game.
 *
 * AND THE OWNER'S RULING ON WHICH SKILL A KEY KEEPS, 2026-11-28, verbatim: "Keep first weapon's (Rec.)". A key keeps
 * the skill it holds while that skill is in the pool, even when it is not built and the new weapon's is; the built-first
 * rule (slice 1's Q2) is for an empty key, or one whose skill left the pool. `AnUnbuiltSkillKeepsItsKeyOverABuiltOne`.
 */
namespace CataclysmSkillDefaultsTest
{
	/**
	 * Carries `Item` in the player's bag and wears it as the inventory screen does: `WearFromCarried`, with the slot
	 * left to `Equip` when `Into` is `Count` (a click), or named (a drag). Where it landed is reported. One check.
	 */
	bool WearFromTheBag(FAutomationTestBase& Test, const FDefaultsCarrier& Carrier, const FCataclysmItem& Item,
						ECataclysmGearSlot Into = ECataclysmGearSlot::Count)
	{
		UCataclysmInventoryComponent* Bag = Carrier.Character->GetInventory();
		if (!Test.TestNotNull(TEXT("set-up: the player has a bag"), Bag))
		{
			return false;
		}
		const int32 Cell = Bag->AddItem(Item);
		ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
		const ECataclysmWearResult Result =
			UCataclysmWearing::WearFromCarried(Bag, Carrier.Equipment, Cell, Went, /*bConfirmedPastThreshold=*/false,
											   /*DifficultyTier=*/0, Into);
		Test.AddInfo(FString::Printf(TEXT("%s %s: %s, into slot %d"), *Item.Base.ToString(),
									 Into == ECataclysmGearSlot::Count ? TEXT("clicked") : TEXT("dragged"),
									 *UCataclysmWearing::Explain(Result), static_cast<int32>(Went)));
		return Test.TestTrue(*FString::Printf(TEXT("set-up: %s is worn from the bag"), *Item.Base.ToString()),
							 Result == ECataclysmWearResult::Worn || Result == ECataclysmWearResult::Swapped);
	}

	/**
	 * WHERE EACH WEAPON IS, and not only what the keys hold: the coordinating session's hypothesis for the owner's
	 * report was that a click puts the second weapon in the first hand, replacing the first, so that only one weapon is
	 * worn and its skills taking the keys is right for one weapon. Each hand holds the base named, and no weapon of
	 * `FirstBase` is in the bag. Three checks.
	 */
	void ExpectHands(FAutomationTestBase& Test, const FDefaultsCarrier& Carrier, const TCHAR* InFirstHand,
					 const TCHAR* InSecondHand, const TCHAR* FirstBase)
	{
		const FCataclysmItem* First = Carrier.Equipment->EquippedAt(ECataclysmGearSlot::Weapon1);
		const FCataclysmItem* Second = Carrier.Equipment->EquippedAt(ECataclysmGearSlot::Weapon2);
		Test.TestTrue(*FString::Printf(TEXT("**the first hand holds %s** (it holds %s)"), InFirstHand,
									   First ? *First->Base.ToString() : TEXT("nothing")),
					  First && First->Base == FName(InFirstHand));
		Test.TestTrue(*FString::Printf(TEXT("**the second hand holds %s** (it holds %s)"), InSecondHand,
									   Second ? *Second->Base.ToString() : TEXT("nothing")),
					  Second && Second->Base == FName(InSecondHand));
		bool bFirstInTheBag = false;
		const UCataclysmInventoryComponent* Bag = Carrier.Character->GetInventory();
		for (int32 Cell = 0; Bag && Cell < UCataclysmInventoryComponent::SlotCount; ++Cell)
		{
			const FCataclysmItem* Carried = Bag->ItemAt(Cell);
			bFirstInTheBag = bFirstInTheBag || (Carried && Carried->Base == FName(FirstBase));
		}
		Test.TestFalse(*FString::Printf(TEXT("and the first weapon, %s, is not back in the bag"), FirstBase),
					   bFirstInTheBag);
	}

	/** Whether the pool holds `Row`. */
	bool PoolHolds(const UCataclysmWeaponSlotsComponent* Slots, const TCHAR* Row)
	{
		return Slots->GetSkillPool().ContainsByPredicate(
			[Row](const FCataclysmWeaponSkill& Skill) { return Skill.RowName == FName(Row); });
	}

	/**
	 * The two weapons worn from the bag, `First` and then `Second`, each where `FirstInto` and `SecondInto` say.
	 * After the first, its keys are checked to be `FirstPrefix`'s. Three checks.
	 */
	bool FirstThenSecondFromTheBag(FAutomationTestBase& Test, const FDefaultsCarrier& Carrier,
								   const FCataclysmItem& First, const TCHAR* FirstPrefix, const FCataclysmItem& Second,
								   ECataclysmGearSlot FirstInto, ECataclysmGearSlot SecondInto)
	{
		if (!WearFromTheBag(Test, Carrier, First, FirstInto))
		{
			return false;
		}
		const TMap<ECataclysmAbilitySlot, FName> AfterFirst = RowsOnKeys(Carrier.Slots);
		Test.AddInfo(FString::Printf(TEXT("FIRST WEAPON: %s"), *Described(AfterFirst)));
		return Test.TestTrue(*FString::Printf(TEXT("set-up: the first weapon alone holds the %s keys"), FirstPrefix),
							 EveryWeaponKeyIs(AfterFirst, FirstPrefix))
			&& WearFromTheBag(Test, Carrier, Second, SecondInto);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsSecondClickedTest,
	"Cataclysm.SkillDefaults.ASecondWeaponClickedOnFromTheBagLeavesEveryKeyAsItWas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * From the Greataxe: a Demonic Axe clicked on from the bag, then a Demonic Fist clicked on: every key still holds the
 * Axe's skill, and the Fist's are in the pool. A SECOND PLAYER, since 2026-12-03: the Axe placed on the hand-2 box,
 * then the Fist clicked on, which takes the first hand. CONTROL: the default fill of that player's pool is not the
 * Axe's, so a fill that forgot the keys would have moved them, and every key there still holds the Axe's skill.
 */
bool FCataclysmSkillDefaultsSecondClickedTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete()
		|| !FirstThenSecondFromTheBag(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), TEXT("Demonic_Axe_"),
									  DefaultsWeapon(TEXT("Weapon_Fist"), {Demonic}), ECataclysmGearSlot::Count,
									  ECataclysmGearSlot::Count))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
	AddInfo(FString::Printf(TEXT("SECOND WEAPON CLICKED: %s"), *Described(Rows)));
	TestEqual(TEXT("both weapons are worn"), Carrier.Equipment->WornWeaponTypes().Num(), 2);
	// FROM THE GREATAXE, read from `Equip` since 2026-12-03 (docs/DECISIONS.md, "A new character carries only the weapon it chose"): the Axe
	// takes the first hand, which the Greataxe empties as it comes off; the Fist then takes the free second hand.
	ExpectHands(*this, Carrier, TEXT("Weapon_Axe"), TEXT("Weapon_Fist"), TEXT("Weapon_Axe"));
	TestTrue(TEXT("**every key still holds the Demonic Axe's skill**"), EveryWeaponKeyIs(Rows, TEXT("Demonic_Axe_")));
	TestTrue(TEXT("and the Fist's skills are in the pool"), PoolHolds(Carrier.Slots, TEXT("Demonic_Fist_Heavy")));

	// CONTROL, since 2026-12-03: an arrangement where a fill that forgot the keys WOULD move them. With the Axe in the
	// first hand the pool lists the Axe first and its default fill is the Axe's, so the checks above cannot tell a fill
	// that kept the keys from one that forgot them. A second player: the Axe placed on the hand-2 box over the Greataxe,
	// which comes off, then the Fist clicked on from the bag, which takes the empty first hand. The pool then lists the
	// Fist first, so its default fill is not the Axe's, and the keys must still hold the Axe's.
	const FDefaultsCarrier Reversed = SpawnDefaultsCarrier(*this, World);
	if (!Reversed.IsComplete()
		|| !FirstThenSecondFromTheBag(*this, Reversed, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), TEXT("Demonic_Axe_"),
									  DefaultsWeapon(TEXT("Weapon_Fist"), {Demonic}), ECataclysmGearSlot::Weapon2,
									  ECataclysmGearSlot::Count))
	{
		return false;
	}
	ExpectHands(*this, Reversed, TEXT("Weapon_Fist"), TEXT("Weapon_Axe"), TEXT("Weapon_Axe"));
	TMap<ECataclysmAbilitySlot, FName> Default;
	for (const FCataclysmWeaponSkill& Skill : UCataclysmWeaponSkills::DefaultFillFrom(Reversed.Slots->GetSkillPool()))
	{
		Default.Add(Skill.Slot, Skill.RowName);
	}
	TestFalse(TEXT("CONTROL: with the Fist in the first hand, the default fill of the pool is not the Axe's"),
			  EveryWeaponKeyIs(Default, TEXT("Demonic_Axe_")));
	TestTrue(TEXT("**and every key on that player still holds the Demonic Axe's skill**"),
			 EveryWeaponKeyIs(RowsOnKeys(Reversed.Slots), TEXT("Demonic_Axe_")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsSecondDraggedTest,
	"Cataclysm.SkillDefaults.ASecondWeaponDraggedOntoAHandLeavesEveryKeyAsItWas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * From the Greataxe: a Demonic Axe dragged onto the first hand, over the Greataxe, then a Demonic Fist dragged onto the
 * second: every key still holds the Axe's skill, and the Fist's are in the pool.
 */
bool FCataclysmSkillDefaultsSecondDraggedTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete()
		|| !FirstThenSecondFromTheBag(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), TEXT("Demonic_Axe_"),
									  DefaultsWeapon(TEXT("Weapon_Fist"), {Demonic}), ECataclysmGearSlot::Weapon1,
									  ECataclysmGearSlot::Weapon2))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
	AddInfo(FString::Printf(TEXT("SECOND WEAPON DRAGGED: %s"), *Described(Rows)));
	TestEqual(TEXT("both weapons are worn"), Carrier.Equipment->WornWeaponTypes().Num(), 2);
	ExpectHands(*this, Carrier, TEXT("Weapon_Axe"), TEXT("Weapon_Fist"), TEXT("Weapon_Axe"));
	TestTrue(TEXT("**every key still holds the Demonic Axe's skill**"), EveryWeaponKeyIs(Rows, TEXT("Demonic_Axe_")));
	TestTrue(TEXT("and the Fist's skills are in the pool"), PoolHolds(Carrier.Slots, TEXT("Demonic_Fist_Heavy")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsUnbuiltKeptTest,
	"Cataclysm.SkillDefaults.AnUnbuiltSkillKeepsItsKeyOverABuiltOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER'S RULING, 2026-11-28: "Keep first weapon's (Rec.)". The Demonic Axe's skills made not built (their shapes
 * emptied in a copy of the table); the Axe clicked on, then the Demonic Fist, whose skills are built: every key still
 * holds the Axe's not-built skill. CONTROL: with nothing remembered, the same pool would fill the keys with the Fist's
 * built skills, so the remembered keys are what kept them.
 */
bool FCataclysmSkillDefaultsUnbuiltKeptTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	UDataTable* Shapeless = Carrier.IsComplete() ? DefaultsTableWithNoShapeFor(*this, TEXT("Demonic_Axe_")) : nullptr;
	if (!Shapeless)
	{
		return false;
	}
	Carrier.Slots->SetWeaponSkillTable(Shapeless);
	if (!FirstThenSecondFromTheBag(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), TEXT("Demonic_Axe_"),
								   DefaultsWeapon(TEXT("Weapon_Fist"), {Demonic}), ECataclysmGearSlot::Count,
								   ECataclysmGearSlot::Count))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
	AddInfo(FString::Printf(TEXT("UNBUILT FIRST, BUILT SECOND: %s"), *Described(Rows)));
	// The Axe in the first hand and the Fist in the second, since 2026-12-03 (docs/DECISIONS.md, "A new character carries only the weapon it chose").
	ExpectHands(*this, Carrier, TEXT("Weapon_Axe"), TEXT("Weapon_Fist"), TEXT("Weapon_Axe"));
	TestTrue(TEXT("**every key still holds the Demonic Axe's not-built skill**"),
			 EveryWeaponKeyIs(Rows, TEXT("Demonic_Axe_")));

	TMap<ECataclysmAbilitySlot, FName> Unremembered;
	for (const FCataclysmWeaponSkill& Skill : UCataclysmWeaponSkills::FillWithChoices(
			 Carrier.Slots->GetSkillPool(), TArray<FCataclysmSkillChoice>(), TArray<FCataclysmSkillChoice>()))
	{
		Unremembered.Add(Skill.Slot, Skill.RowName);
	}
	TestTrue(TEXT("CONTROL: with nothing remembered, the Fist's built skills would take the keys"),
			 EveryWeaponKeyIs(Unremembered, TEXT("Demonic_Fist_")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsOtherTypeFirstTest,
	"Cataclysm.SkillDefaults.ASecondWeaponOfTheCreationTypeLeavesAnotherTypesKeys",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A dropped weapon carries its own types, and the creation type is filled first when a worn weapon carries it (Q11). A
 * War Axe clicked on from the bag, then a Demonic Fist, Demonic being the creation type: every key still holds the War
 * Axe's skill.
 */
bool FCataclysmSkillDefaultsOtherTypeFirstTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete()
		|| !FirstThenSecondFromTheBag(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {FName(TEXT("War"))}),
									  TEXT("War_Axe_"), DefaultsWeapon(TEXT("Weapon_Fist"), {Demonic}),
									  ECataclysmGearSlot::Count, ECataclysmGearSlot::Count))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
	AddInfo(FString::Printf(TEXT("WAR FIRST, DEMONIC SECOND: %s"), *Described(Rows)));
	// The Axe in the first hand and the Fist in the second, since 2026-12-03 (docs/DECISIONS.md, "A new character carries only the weapon it chose").
	ExpectHands(*this, Carrier, TEXT("Weapon_Axe"), TEXT("Weapon_Fist"), TEXT("Weapon_Axe"));
	TestTrue(TEXT("**every key still holds the War Axe's skill**"), EveryWeaponKeyIs(Rows, TEXT("War_Axe_")));
	TestTrue(TEXT("and the Fist's skills are in the pool"), PoolHolds(Carrier.Slots, TEXT("Demonic_Fist_Heavy")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillDefaultsClickedBesideFirstHandTest,
	"Cataclysm.SkillDefaults.ASecondWeaponClickedOnBesideOneInTheFirstHandTakesTheSecondHand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The other start the coordinating session asked for: a Demonic Axe dragged onto the first hand, over the Greataxe, so
 * one one-handed weapon is in the first hand and the second is empty; then a Demonic Fist clicked on from the bag. It
 * takes the empty second hand, the Axe stays in the first, and every key still holds the Axe's skill.
 */
bool FCataclysmSkillDefaultsClickedBesideFirstHandTest::RunTest(const FString&)
{
	using namespace CataclysmSkillDefaultsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDefaultsCarrier Carrier = SpawnDefaultsCarrier(*this, World);
	if (!Carrier.IsComplete()
		|| !FirstThenSecondFromTheBag(*this, Carrier, DefaultsWeapon(TEXT("Weapon_Axe"), {Demonic}), TEXT("Demonic_Axe_"),
									  DefaultsWeapon(TEXT("Weapon_Fist"), {Demonic}), ECataclysmGearSlot::Weapon1,
									  ECataclysmGearSlot::Count))
	{
		return false;
	}
	const TMap<ECataclysmAbilitySlot, FName> Rows = RowsOnKeys(Carrier.Slots);
	AddInfo(FString::Printf(TEXT("FIRST HAND THEN CLICKED: %s"), *Described(Rows)));
	ExpectHands(*this, Carrier, TEXT("Weapon_Axe"), TEXT("Weapon_Fist"), TEXT("Weapon_Axe"));
	TestTrue(TEXT("**every key still holds the Demonic Axe's skill**"), EveryWeaponKeyIs(Rows, TEXT("Demonic_Axe_")));
	TestTrue(TEXT("and the Fist's skills are in the pool"), PoolHolds(Carrier.Slots, TEXT("Demonic_Fist_Heavy")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
