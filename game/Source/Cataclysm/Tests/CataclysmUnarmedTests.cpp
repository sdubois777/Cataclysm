// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Items/CataclysmWearing.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"

/**
 * A character with no weapon in either hand. Issue #2983.
 *
 * THE RULINGS. The project owner, 2026-11-28: "Allow unarmed", so any weapon comes off, the last one included; and for
 * what an unarmed character has, "No attack for now". `docs/DECISIONS.md`, 2026-11-28.
 *
 * WHAT THESE GUARD. `ACataclysmPlayerCharacter::FillAbilitySlotsFromWornWeapon` with nothing worn past possession: it
 * empties the ability slots, the basic attack included. Until issue #2983 it filled them from the starting weapon
 * type, a Greataxe, and warned, because `UCataclysmWearing::TakeOffInto` refused the last weapon and the case could
 * not arise; with the refusal gone that net would have given an unarmed character the Greataxe's skills while its
 * hands and gear panel showed nothing. And a save made unarmed: `FCataclysmSaveApply::CharacterInto` puts the empty
 * hands back over the Greataxe a fresh pawn begins wearing, and no second axe appears.
 *
 * A POSSESSED PLAYER IN A WORLD THAT HAS BEGUN PLAY, which wears the Greataxe it begins with (`GiveStartingWeapon`),
 * so every test has the armed state to compare with.
 */
namespace CataclysmUnarmedTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	const FName GreataxeBase(TEXT("Weapon_Greataxe"));

	/** The parts of one possessed player a test reads. */
	struct FUnarmedCarrier
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmInventoryComponent* Inventory = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
		UAbilitySystemComponent* Abilities = nullptr;

		bool IsComplete() const { return Character && Inventory && Equipment && Slots && Abilities; }

		float Attribute(const FGameplayAttribute& Which) const { return Abilities->GetNumericAttribute(Which); }

		bool BothHandsEmpty() const
		{
			return Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon1)
				&& Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon2);
		}

		bool HasABasicAttack() const
		{
			return Slots->GetAvailableSkills().ContainsByPredicate(
				[](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == ECataclysmAbilitySlot::BasicAttack; });
		}

		/** Greataxes worn and carried. The starting weapon is given once, so this is one, never two. */
		int32 Greataxes() const
		{
			int32 Count = 0;
			for (const ECataclysmGearSlot Hand : UCataclysmGearSlots::WeaponSlots())
			{
				const FCataclysmItem* Worn = Equipment->EquippedAt(Hand);
				Count += (Worn && Worn->Base == GreataxeBase) ? 1 : 0;
			}
			for (int32 Cell = 0; Cell < UCataclysmInventoryComponent::SlotCount; ++Cell)
			{
				const FCataclysmItem* Carried = Inventory->ItemAt(Cell);
				Count += (Carried && Carried->Base == GreataxeBase) ? 1 : 0;
			}
			return Count;
		}
	};

	/** A possessed player wearing the Greataxe it begins with. One set-up check. */
	FUnarmedCarrier SpawnUnarmedCarrier(FAutomationTestBase& Test, UWorld* World,
										const FVector& Where = FVector::ZeroVector)
	{
		FUnarmedCarrier Made;
		ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		Made.Character = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
		if (PlayerState && Controller && Made.Character)
		{
			Controller->SetPlayerState(PlayerState);
			Controller->Possess(Made.Character);
		}
		if (Made.Character)
		{
			Made.Inventory = Made.Character->GetInventory();
			Made.Equipment = Made.Character->GetEquipment();
			Made.Slots = Made.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			Made.Abilities = Made.Character->GetAbilitySystemComponent();
		}
		if (!Test.TestTrue(TEXT("set-up: a possessed player with its bag, equipment, weapon slots and abilities"),
						   Made.IsComplete()))
		{
			return FUnarmedCarrier();
		}
		const FCataclysmItem* Worn = Made.Equipment->EquippedAt(ECataclysmGearSlot::Weapon1);
		if (!Test.TestTrue(TEXT("set-up: it begins wearing the Greataxe, and only that weapon"),
						   Worn && Worn->Base == GreataxeBase
							   && Made.Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon2)))
		{
			return FUnarmedCarrier();
		}
		return Made;
	}

	/** Takes the Greataxe off into the bag, the press the owner could not make before issue #2983. */
	bool TakeTheAxeOff(FAutomationTestBase& Test, const FUnarmedCarrier& Carrier, int32* OutCell = nullptr)
	{
		return Test.TestEqual(TEXT("set-up: the only weapon comes off into the bag"),
							  UCataclysmWearing::TakeOffInto(Carrier.Inventory, Carrier.Equipment,
															 ECataclysmGearSlot::Weapon1, OutCell),
							  ECataclysmWearResult::TakenOff);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmUnarmedNoAttackTest,
	"Cataclysm.Wearing.AnUnarmedCharacterHasNoAttack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Greataxe taken off: no basic attack, no skill on any key, an empty pool, no weapon type, and attack damage and
 * critical strike chance at zero. Put back on, the basic attack returns. CONTROLS: before it came off, each of those
 * held the Greataxe's.
 */
bool FCataclysmUnarmedNoAttackTest::RunTest(const FString&)
{
	using namespace CataclysmUnarmedTest;
	using Combat = UCataclysmCombatAttributeSet;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FUnarmedCarrier Carrier = SpawnUnarmedCarrier(*this, World);
	if (!Carrier.IsComplete())
	{
		return false;
	}

	// CONTROLS: ARMED, every one of these holds something, so the zeroes below are the weapon coming off. THE STAT LINE
	// IS APPLIED HERE BY HAND, as `Cataclysm.Equipment.` tests do (`AttributeWearing`), so the controls do not lean on
	// possession's order; taking the axe off below goes through the game's own path, the equipment's announcement.
	Carrier.Equipment->RefreshAttributes(Carrier.Abilities);
	TestTrue(TEXT("CONTROL: armed, the character has a basic attack"), Carrier.HasABasicAttack());
	TestTrue(TEXT("CONTROL: and skills beyond it"), Carrier.Slots->GetAvailableSkills().Num() > 1);
	TestEqual(TEXT("CONTROL: and the Greataxe's weapon type"), Carrier.Slots->GetEquippedWeaponType(),
			  FString(TEXT("Greataxe")));
	TestTrue(TEXT("CONTROL: and attack damage above zero"), Carrier.Attribute(Combat::GetAttackDamageAttribute()) > 0.0f);
	TestTrue(TEXT("CONTROL: and a critical strike chance above zero"),
			 Carrier.Attribute(Combat::GetCritChanceAttribute()) > 0.0f);

	int32 AxeCell = INDEX_NONE;
	if (!TakeTheAxeOff(*this, Carrier, &AxeCell))
	{
		return false;
	}

	TestTrue(TEXT("both hands are empty"), Carrier.BothHandsEmpty());
	TestFalse(TEXT("**an unarmed character has no basic attack** (the owner: \"No attack for now\")"),
			  Carrier.HasABasicAttack());
	TestEqual(TEXT("and no skill on any key"), Carrier.Slots->GetAvailableSkills().Num(), 0);
	TestEqual(TEXT("and nothing in the skill pool"), Carrier.Slots->GetSkillPool().Num(), 0);
	TestTrue(TEXT("and no weapon type, the Greataxe's stand-in included"),
			 Carrier.Slots->GetEquippedWeaponType().IsEmpty());
	TestEqual(TEXT("attack damage is zero"), Carrier.Attribute(Combat::GetAttackDamageAttribute()), 0.0f);
	TestEqual(TEXT("critical strike chance is zero"), Carrier.Attribute(Combat::GetCritChanceAttribute()), 0.0f);
	TestEqual(TEXT("the axe is in the bag and nowhere else"), Carrier.Greataxes(), 1);

	// AND BACK: the axe worn again from the bag gives the basic attack back, so nothing was lost on the way.
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	TestEqual(TEXT("the axe goes back on from the bag"),
			  UCataclysmWearing::WearFromCarried(Carrier.Inventory, Carrier.Equipment, AxeCell, Went),
			  ECataclysmWearResult::Worn);
	TestTrue(TEXT("and the basic attack is back"), Carrier.HasABasicAttack());
	TestTrue(TEXT("and attack damage with it"), Carrier.Attribute(Combat::GetAttackDamageAttribute()) > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmUnarmedSaveTest,
	"Cataclysm.Wearing.ASaveMadeUnarmedLoadsUnarmed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character with its Greataxe in the bag, gathered into a record and put into a second player that begins wearing
 * its own Greataxe: both of the second player's hands are empty, it has no attack, and it holds exactly one Greataxe,
 * the one in the bag. CONTROL: the record holds no worn weapon.
 */
bool FCataclysmUnarmedSaveTest::RunTest(const FString&)
{
	using namespace CataclysmUnarmedTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FUnarmedCarrier Carrier = SpawnUnarmedCarrier(*this, World);
	const FUnarmedCarrier Fresh = SpawnUnarmedCarrier(*this, World, FVector(2000.0f, 0.0f, 0.0f));
	if (!Carrier.IsComplete() || !Fresh.IsComplete() || !TakeTheAxeOff(*this, Carrier))
	{
		return false;
	}

	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	if (!TestTrue(TEXT("set-up: the record is gathered"), FCataclysmSaveGather::CharacterFrom(*Carrier.Character, *Record)))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: the record holds no worn weapon"),
			  Record->WornGear.ContainsByPredicate([](const FCataclysmWornItem& Each)
			  {
				  return UCataclysmGearSlots::IsWeaponSlot(Each.Slot);
			  }));

	int32 Refused = 0;
	FString Why;
	if (!TestTrue(TEXT("set-up: the record loads into the second player"),
				  FCataclysmSaveApply::CharacterInto(*Record, *Fresh.Character, Refused, Why)))
	{
		AddError(Why);
		return false;
	}
	TestTrue(TEXT("**the loaded character's hands are empty**, its own starting axe taken off by the load"),
			 Fresh.BothHandsEmpty());
	TestFalse(TEXT("and it has no basic attack"), Fresh.HasABasicAttack());
	TestEqual(TEXT("and no skill on any key"), Fresh.Slots->GetAvailableSkills().Num(), 0);
	TestEqual(TEXT("and exactly one Greataxe, the one saved in the bag"), Fresh.Greataxes(), 1);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
