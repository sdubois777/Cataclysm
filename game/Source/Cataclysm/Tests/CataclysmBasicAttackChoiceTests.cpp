// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmItemComparison.h"
#include "Interface/CataclysmSkillAssignmentWidget.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"

/**
 * WHICH HELD WEAPON GIVES THE BASIC ATTACK, AND THE SKILLS PAGE IN COLUMNS. The skills page item of 2026-12-03. The
 * owner: "Just add it to the skills page? Seems like the easiest option. It would also be nice if we organized that
 * page better."
 *
 * THE RULINGS TESTED HERE:
 *   - the choice is a weapon TYPE, kept when that weapon comes off, and the basic attack falls back while it is off;
 *   - ruling 3, option A: the choice gives the basic attack's FORM (its shape) and nothing else. The damage and the
 *     swing speed stay the blend of every held weapon, so they are the same before and after a choice;
 *   - ruling 4: with no choice, the first held weapon that HAS a basic attack gives it, so a Shield in hand 1 and a
 *     Sword in hand 2 swing the Sword;
 *   - the page's columns are Basic, Heavy, Special, Aura, Ultimate, Movement, then Support, last.
 *
 * THE WEAPONS. A Dagger's basic attack is a Strike and a Crossbow's a Projectile (game/Data/ItemBases.csv), so which
 * one the basic attack came from shows in its shape. A Shield has none.
 *
 * A POSSESSED PLAYER IN A WORLD THAT HAS BEGUN PLAY, which wears the Greataxe it begins with. Headless: the page is read
 * through its model, and a button is one the test made (`DescribeButtonForTests`).
 */
namespace CataclysmBasicAttackChoiceTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	const FName Demonic(TEXT("Demonic"));
	const FName Crossbow(TEXT("Crossbow"));
	const FName Dagger(TEXT("Dagger"));

	/** The parts of one possessed player a test reads. */
	struct FChoiceCarrier
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
		UAbilitySystemComponent* System = nullptr;
		APlayerController* Controller = nullptr;

		bool IsComplete() const { return Character && State && Equipment && Slots && System && Controller; }
	};

	/** A possessed player wearing the Greataxe it begins with. One set-up check. */
	FChoiceCarrier SpawnChoiceCarrier(FAutomationTestBase& Test, UWorld* World,
									  const FVector& At = FVector::ZeroVector)
	{
		FChoiceCarrier Made;
		Made.State = World->SpawnActor<ACataclysmPlayerState>();
		Made.Controller = World->SpawnActor<APlayerController>();
		Made.Character = World->SpawnActor<ACataclysmPlayerCharacter>(At, FRotator::ZeroRotator);
		if (Made.State && Made.Controller && Made.Character)
		{
			Made.Controller->SetPlayerState(Made.State);
			Made.Controller->Possess(Made.Character);
		}
		if (Made.Character)
		{
			Made.Equipment = Made.Character->GetEquipment();
			Made.Slots = Made.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			Made.System = Made.Character->GetAbilitySystemComponent();
		}
		if (!Test.TestTrue(TEXT("set-up: a possessed player with its state, equipment, weapon slots and ability system"),
						   Made.IsComplete()))
		{
			return FChoiceCarrier();
		}
		return Made;
	}

	/** A plain weapon of a base, at +0, carrying Demonic. */
	FCataclysmItem ChoiceWeapon(const TCHAR* Base)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.GearLevel = 0;
		Item.DamageTypes = {Demonic};
		return Item;
	}

	/** Put a weapon on in `Hand` through the component's own equip, which announces and so fills. One check. */
	bool WearIn(FAutomationTestBase& Test, const FChoiceCarrier& Carrier, const TCHAR* Base, ECataclysmGearSlot Hand)
	{
		FCataclysmItem Removed;
		FCataclysmItem AlsoRemoved;
		const ECataclysmEquipResult Result =
			Carrier.Equipment->EquipInto(ChoiceWeapon(Base), Hand, Removed, AlsoRemoved);
		return Test.TestTrue(*FString::Printf(TEXT("set-up: %s goes on"), Base),
							 Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
	}

	/** A Dagger in hand 1, over the Greataxe, and a Crossbow in hand 2. */
	bool WearDaggerAndCrossbow(FAutomationTestBase& Test, const FChoiceCarrier& Carrier)
	{
		return WearIn(Test, Carrier, TEXT("Weapon_Dagger"), ECataclysmGearSlot::Weapon1)
			&& WearIn(Test, Carrier, TEXT("Weapon_Crossbow"), ECataclysmGearSlot::Weapon2)
			&& Test.TestEqual(TEXT("set-up: the held weapon types are the Dagger, then the Crossbow"),
							  FString::Join(Carrier.Slots->GetWornWeaponTypes(), TEXT(", ")),
							  FString(TEXT("Dagger, Crossbow")));
	}

	/** The basic attack on the key, as the slots filled it, or null. */
	const FCataclysmWeaponSkill* BasicOnTheKey(const FChoiceCarrier& Carrier)
	{
		return Carrier.Slots->GetAvailableSkills().FindByPredicate(
			[](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == ECataclysmAbilitySlot::BasicAttack; });
	}

	/** The granted basic attack's instance, or null. */
	const UCataclysmSkillTemplate* GrantedBasic(const FChoiceCarrier& Carrier)
	{
		const UCataclysmSkillTemplate* Found = nullptr;
		for (const FGameplayAbilitySpec& Spec : Carrier.System->GetActivatableAbilities())
		{
			const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Skill && Skill->Slot == ECataclysmAbilitySlot::BasicAttack)
			{
				Found = Skill;
			}
		}
		return Found;
	}

	/** "Dagger, Strike, granted UCataclysmStrikeSkill", for the line each test prints. */
	FString DescribeBasic(const FChoiceCarrier& Carrier)
	{
		const FCataclysmWeaponSkill* Basic = BasicOnTheKey(Carrier);
		const UCataclysmSkillTemplate* Granted = GrantedBasic(Carrier);
		return FString::Printf(TEXT("from '%s', %s, granted %s"), *Carrier.Slots->GetBasicAttackWeaponType(),
							   Basic ? *UEnum::GetValueAsString(Basic->Shape) : TEXT("no basic attack"),
							   Granted ? *Granted->GetClass()->GetName() : TEXT("nothing"));
	}

	/** The column of the page for a slot, or null. */
	const FCataclysmSkillScreenColumn* ColumnFor(const TArray<FCataclysmSkillScreenColumn>& Columns,
												 ECataclysmAbilitySlot Slot)
	{
		return Columns.FindByPredicate([Slot](const FCataclysmSkillScreenColumn& Each) { return Each.Slot == Slot; });
	}
}

// EVERY TEST OPENS THE NAMESPACE INSIDE ITS OWN BODY, because this module is built as a unity blob and a
// `using namespace` at file scope reaches the other files concatenated with this one.

// ---------------------------------------------------------------------------------------------------------------------
// The choice gives the form, and the blend stays.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBasicAttackChoiceFormTest,
	"Cataclysm.BasicAttackChoice.TheChosenWeaponGivesTheBasicAttacksShapeAndTheBlendStays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Dagger in hand 1 and a Crossbow in hand 2. With no choice the basic attack is the Dagger's, a Strike; with the
 * Crossbow chosen it is the Crossbow's, a Projectile, granted as one. CONTROL (ruling 3, option A): the attack damage
 * and the attack speed attributes, the blend of both weapons, are the same before and after the choice, and the
 * equipped weapon type the sub-type is read off stays the Dagger. Prints "BASIC CHOICE FORM".
 */
bool FCataclysmBasicAttackChoiceFormTest::RunTest(const FString&)
{
	using namespace CataclysmBasicAttackChoiceTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceCarrier Carrier = SpawnChoiceCarrier(*this, World);
	if (!Carrier.IsComplete() || !WearDaggerAndCrossbow(*this, Carrier))
	{
		return false;
	}

	const FString Before = DescribeBasic(Carrier);
	const FCataclysmWeaponSkill* BasicBefore = BasicOnTheKey(Carrier);
	const ECataclysmSkillShape ShapeBefore = BasicBefore ? BasicBefore->Shape : ECataclysmSkillShape::None;
	const float DamageBefore = Carrier.System->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackDamageAttribute());
	const float SpeedBefore = Carrier.System->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute());

	FString Reason;
	const bool bChosen = Carrier.State->ChooseBasicAttackWeapon(Crossbow, Reason);

	const FString After = DescribeBasic(Carrier);
	const FCataclysmWeaponSkill* BasicAfter = BasicOnTheKey(Carrier);
	const UCataclysmSkillTemplate* GrantedAfter = GrantedBasic(Carrier);
	const float DamageAfter = Carrier.System->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackDamageAttribute());
	const float SpeedAfter = Carrier.System->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute());

	AddInfo(FString::Printf(TEXT("BASIC CHOICE FORM: before %s; the Crossbow %s (%s); after %s; attack damage %.4f then "
								 "%.4f, attack speed %.4f then %.4f; the equipped type %s"),
							*Before, bChosen ? TEXT("chosen") : TEXT("refused"), *Reason, *After, DamageBefore,
							DamageAfter, SpeedBefore, SpeedAfter, *Carrier.Slots->GetEquippedWeaponType()));

	TestEqual(TEXT("CONTROL: with no choice the basic attack is the Dagger's, a Strike"), ShapeBefore,
			  ECataclysmSkillShape::Strike);
	TestTrue(TEXT("the Crossbow is chosen"), bChosen);
	TestEqual(TEXT("the player state holds the Crossbow"), Carrier.State->GetBasicAttackWeaponType(), Crossbow);
	TestEqual(TEXT("**THE BASIC ATTACK IS THE CROSSBOW'S, A PROJECTILE**"),
			  BasicAfter ? BasicAfter->Shape : ECataclysmSkillShape::None, ECataclysmSkillShape::Projectile);
	TestTrue(TEXT("and it is granted as one"), GrantedAfter && GrantedAfter->IsA<UCataclysmProjectileSkill>());
	TestEqual(TEXT("the slots say the basic attack comes from the Crossbow"), Carrier.Slots->GetBasicAttackWeaponType(),
			  FString(TEXT("Crossbow")));
	TestTrue(TEXT("CONTROL: the attack damage is a figure and not nought"), DamageBefore > 0.0f);
	TestEqual(TEXT("**THE ATTACK DAMAGE, BOTH WEAPONS' BLEND, IS THE SAME**"), DamageAfter, DamageBefore);
	TestEqual(TEXT("**AND SO IS THE ATTACK SPEED**"), SpeedAfter, SpeedBefore);
	TestEqual(TEXT("the equipped weapon type, which the sub-type and hands are read off, stays the Dagger"),
			  Carrier.Slots->GetEquippedWeaponType(), FString(TEXT("Dagger")));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Ruling 4: the first held weapon that has a basic attack.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBasicAttackChoiceShieldFirstTest,
	"Cataclysm.BasicAttackChoice.AShieldInHandOneSwingsTheSwordInHandTwo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Shield in hand 1 and a Sword in hand 2, no choice: the basic attack is the Sword's. CONTROL: a Sword in hand 1 and
 * a Shield in hand 2 give the Sword's too, and the picker handed the Shield alone gives none. Prints "BASIC CHOICE
 * SHIELD".
 */
bool FCataclysmBasicAttackChoiceShieldFirstTest::RunTest(const FString&)
{
	using namespace CataclysmBasicAttackChoiceTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceCarrier ShieldFirst = SpawnChoiceCarrier(*this, World);
	const FChoiceCarrier SwordFirst = SpawnChoiceCarrier(*this, World, FVector(2000.0f, 0.0f, 0.0f));
	if (!ShieldFirst.IsComplete() || !SwordFirst.IsComplete()
		|| !WearIn(*this, ShieldFirst, TEXT("Weapon_Shield"), ECataclysmGearSlot::Weapon1)
		|| !WearIn(*this, ShieldFirst, TEXT("Weapon_Sword"), ECataclysmGearSlot::Weapon2)
		|| !WearIn(*this, SwordFirst, TEXT("Weapon_Sword"), ECataclysmGearSlot::Weapon1)
		|| !WearIn(*this, SwordFirst, TEXT("Weapon_Shield"), ECataclysmGearSlot::Weapon2))
	{
		return false;
	}
	const FString ShieldAlone = UCataclysmWeaponSlotsComponent::BasicAttackWeaponFrom(
		UCataclysmItemModifiers::LoadBaseTable(), TArray<FString>{FString(TEXT("Shield"))}, NAME_None);

	AddInfo(FString::Printf(TEXT("BASIC CHOICE SHIELD: Shield then Sword (%s) %s; Sword then Shield (%s) %s; the Shield "
								 "alone '%s'"),
							*FString::Join(ShieldFirst.Slots->GetWornWeaponTypes(), TEXT(", ")),
							*DescribeBasic(ShieldFirst), *FString::Join(SwordFirst.Slots->GetWornWeaponTypes(), TEXT(", ")),
							*DescribeBasic(SwordFirst), *ShieldAlone));

	TestEqual(TEXT("set-up: the Shield is the first held type"), ShieldFirst.Slots->GetEquippedWeaponType(),
			  FString(TEXT("Shield")));
	TestEqual(TEXT("**A SHIELD IN HAND 1 AND A SWORD IN HAND 2 SWING THE SWORD**"),
			  ShieldFirst.Slots->GetBasicAttackWeaponType(), FString(TEXT("Sword")));
	TestNotNull(TEXT("and a basic attack is on the key"), BasicOnTheKey(ShieldFirst));
	TestNotNull(TEXT("and granted"), GrantedBasic(ShieldFirst));
	TestEqual(TEXT("CONTROL: a Sword in hand 1 and a Shield in hand 2 swing the Sword"),
			  SwordFirst.Slots->GetBasicAttackWeaponType(), FString(TEXT("Sword")));
	TestEqual(TEXT("CONTROL: the Shield alone gives no basic attack"), ShieldAlone, FString());
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Kept when its weapon comes off.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBasicAttackChoiceKeptTest,
	"Cataclysm.BasicAttackChoice.AChoiceIsKeptWhenItsWeaponComesOffAndReturnsWithIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Crossbow chosen, then taken off: the basic attack falls back to the Dagger's and the player state still holds
 * the Crossbow. The Crossbow worn again: the basic attack is the Crossbow's again. Prints "BASIC CHOICE KEPT".
 */
bool FCataclysmBasicAttackChoiceKeptTest::RunTest(const FString&)
{
	using namespace CataclysmBasicAttackChoiceTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceCarrier Carrier = SpawnChoiceCarrier(*this, World);
	FString Reason;
	if (!Carrier.IsComplete() || !WearDaggerAndCrossbow(*this, Carrier)
		|| !TestTrue(TEXT("set-up: the Crossbow is chosen"), Carrier.State->ChooseBasicAttackWeapon(Crossbow, Reason)))
	{
		return false;
	}

	FCataclysmItem Removed;
	if (!TestTrue(TEXT("set-up: the Crossbow comes off"), Carrier.Equipment->Unequip(ECataclysmGearSlot::Weapon2, Removed)))
	{
		return false;
	}
	const FString Off = Carrier.Slots->GetBasicAttackWeaponType();
	const FName HeldWhileOff = Carrier.State->GetBasicAttackWeaponType();

	if (!WearIn(*this, Carrier, TEXT("Weapon_Crossbow"), ECataclysmGearSlot::Weapon2))
	{
		return false;
	}
	const FString Back = Carrier.Slots->GetBasicAttackWeaponType();
	const FCataclysmWeaponSkill* BasicBack = BasicOnTheKey(Carrier);

	AddInfo(FString::Printf(TEXT("BASIC CHOICE KEPT: the Crossbow off, the basic attack from '%s' and the choice '%s'; "
								 "worn again, from '%s'"),
							*Off, *HeldWhileOff.ToString(), *Back));

	TestEqual(TEXT("**WITH THE CROSSBOW OFF THE BASIC ATTACK FALLS BACK TO THE DAGGER**"), Off, FString(TEXT("Dagger")));
	TestEqual(TEXT("**AND THE CHOICE IS KEPT**"), HeldWhileOff, Crossbow);
	TestEqual(TEXT("**WORN AGAIN, THE BASIC ATTACK IS THE CROSSBOW'S**"), Back, FString(TEXT("Crossbow")));
	TestEqual(TEXT("a Projectile"), BasicBack ? BasicBack->Shape : ECataclysmSkillShape::None,
			  ECataclysmSkillShape::Projectile);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Refusals.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBasicAttackChoiceRefusedTest,
	"Cataclysm.BasicAttackChoice.AWeaponNotHeldOrOneWithNoBasicAttackIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With a Shield in hand 1 and a Sword in hand 2: a Crossbow, not held, is refused; the Shield, held but with no basic
 * attack, is refused; None is refused. Each refusal is a sentence and leaves no choice. CONTROL: the Sword is accepted.
 * Prints "BASIC CHOICE REFUSED".
 */
bool FCataclysmBasicAttackChoiceRefusedTest::RunTest(const FString&)
{
	using namespace CataclysmBasicAttackChoiceTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceCarrier Carrier = SpawnChoiceCarrier(*this, World);
	if (!Carrier.IsComplete() || !WearIn(*this, Carrier, TEXT("Weapon_Shield"), ECataclysmGearSlot::Weapon1)
		|| !WearIn(*this, Carrier, TEXT("Weapon_Sword"), ECataclysmGearSlot::Weapon2))
	{
		return false;
	}

	FString NotHeld;
	FString Shield;
	FString Nothing;
	FString Sword;
	const bool bNotHeld = Carrier.State->ChooseBasicAttackWeapon(Crossbow, NotHeld);
	const bool bShield = Carrier.State->ChooseBasicAttackWeapon(FName(TEXT("Shield")), Shield);
	const bool bNothing = Carrier.State->ChooseBasicAttackWeapon(NAME_None, Nothing);
	const FName HeldAfterRefusals = Carrier.State->GetBasicAttackWeaponType();
	const bool bSword = Carrier.State->ChooseBasicAttackWeapon(FName(TEXT("Sword")), Sword);

	AddInfo(FString::Printf(TEXT("BASIC CHOICE REFUSED: Crossbow '%s'; Shield '%s'; none '%s'; held after them '%s'; "
								 "Sword %s"),
							*NotHeld, *Shield, *Nothing, *HeldAfterRefusals.ToString(),
							bSword ? TEXT("accepted") : *Sword));

	TestFalse(TEXT("a Crossbow, not held, is refused"), bNotHeld);
	TestEqual(TEXT("saying so"), NotHeld, FString(TEXT("No Crossbow is held, so it cannot give the basic attack.")));
	TestFalse(TEXT("the Shield is refused"), bShield);
	TestEqual(TEXT("saying it has none"), Shield, FString(TEXT("The Shield has no basic attack.")));
	TestFalse(TEXT("no weapon is refused"), bNothing);
	TestFalse(TEXT("with a sentence"), Nothing.IsEmpty());
	TestEqual(TEXT("and no refusal leaves a choice"), HeldAfterRefusals, FName(NAME_None));
	TestTrue(TEXT("CONTROL: the Sword is accepted"), bSword);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Saved and put back.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBasicAttackChoiceLoadedTest,
	"Cataclysm.BasicAttackChoice.TheChoiceIsGatheredAndPutBackBeforeTheFill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Crossbow chosen beside a Dagger, gathered into a character record, which holds "Crossbow", and put into a second
 * player: it holds the Crossbow and, wearing the record's Dagger and Crossbow, its basic attack is the Crossbow's.
 * CONTROL: the second player held no choice before the load. Writes no save. Prints "BASIC CHOICE LOADED".
 */
bool FCataclysmBasicAttackChoiceLoadedTest::RunTest(const FString&)
{
	using namespace CataclysmBasicAttackChoiceTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceCarrier Carrier = SpawnChoiceCarrier(*this, World);
	const FChoiceCarrier Fresh = SpawnChoiceCarrier(*this, World, FVector(2000.0f, 0.0f, 0.0f));
	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	FString Reason;
	if (!Carrier.IsComplete() || !Fresh.IsComplete() || !WearDaggerAndCrossbow(*this, Carrier)
		|| !TestTrue(TEXT("set-up: the Crossbow is chosen"), Carrier.State->ChooseBasicAttackWeapon(Crossbow, Reason))
		|| !TestTrue(TEXT("set-up: the record is gathered"), FCataclysmSaveGather::CharacterFrom(*Carrier.Character, *Record)))
	{
		return false;
	}
	const FName FreshBefore = Fresh.State->GetBasicAttackWeaponType();

	int32 Refused = 0;
	FString Why;
	if (!TestTrue(TEXT("set-up: the record loads into the second player"),
				  FCataclysmSaveApply::CharacterInto(*Record, *Fresh.Character, Refused, Why)))
	{
		AddError(Why);
		return false;
	}

	AddInfo(FString::Printf(TEXT("BASIC CHOICE LOADED: the record holds '%s'; the second player held '%s' and holds '%s'; "
								 "its basic attack %s"),
							*Record->BasicAttackWeaponType.ToString(), *FreshBefore.ToString(),
							*Fresh.State->GetBasicAttackWeaponType().ToString(), *DescribeBasic(Fresh)));

	TestEqual(TEXT("**THE RECORD HOLDS THE CROSSBOW**"), Record->BasicAttackWeaponType, Crossbow);
	TestEqual(TEXT("CONTROL: the second player held no choice"), FreshBefore, FName(NAME_None));
	TestEqual(TEXT("**THE SECOND PLAYER HOLDS IT**"), Fresh.State->GetBasicAttackWeaponType(), Crossbow);
	TestEqual(TEXT("**AND ITS FILL SWINGS THE CROSSBOW**"), Fresh.Slots->GetBasicAttackWeaponType(),
			  FString(TEXT("Crossbow")));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The item comparison prices the same basic attack.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBasicAttackChoiceComparisonTest,
	"Cataclysm.BasicAttackChoice.TheComparisonPricesTheSwordBehindAShield",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Shield in hand 1 and a Sword in hand 2: the comparison's basic hit is a figure, the Sword's, where it was nought
 * while the first held weapon was taken whatever it was. CONTROL: with the Sword taken off, the Shield alone prices
 * nought. Prints "BASIC CHOICE COMPARISON".
 */
bool FCataclysmBasicAttackChoiceComparisonTest::RunTest(const FString&)
{
	using namespace CataclysmBasicAttackChoiceTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceCarrier Carrier = SpawnChoiceCarrier(*this, World);
	if (!Carrier.IsComplete() || !WearIn(*this, Carrier, TEXT("Weapon_Shield"), ECataclysmGearSlot::Weapon1)
		|| !WearIn(*this, Carrier, TEXT("Weapon_Sword"), ECataclysmGearSlot::Weapon2))
	{
		return false;
	}
	const float WithSword = UCataclysmItemComparison::BasicHitOf(Carrier.System, *Carrier.Equipment, Demonic);
	FCataclysmItem Removed;
	if (!TestTrue(TEXT("set-up: the Sword comes off"), Carrier.Equipment->Unequip(ECataclysmGearSlot::Weapon2, Removed)))
	{
		return false;
	}
	const float ShieldAlone = UCataclysmItemComparison::BasicHitOf(Carrier.System, *Carrier.Equipment, Demonic);

	AddInfo(FString::Printf(TEXT("BASIC CHOICE COMPARISON: Shield then Sword %.4f; the Shield alone %.4f"), WithSword,
							ShieldAlone));

	TestTrue(TEXT("**A SHIELD THEN A SWORD PRICES THE SWORD'S BASIC HIT, NOT NOUGHT**"), WithSword > 0.0f);
	TestEqual(TEXT("CONTROL: the Shield alone prices nought"), ShieldAlone, 0.0f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The page's columns.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBasicAttackChoiceColumnsTest,
	"Cataclysm.BasicAttackChoice.ThePagesColumnsAreTheOwnersOrderWithSupportLast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The page of a player wearing its Greataxe: seven columns, Basic, Heavy, Special, Aura, Ultimate, Movement, Support;
 * every pool skill in exactly the column of the slot it was made for, and the Basic column holding the Greataxe's
 * basic attack and nothing else. CONTROL: the pool is not empty, and a skill on a key other than its own is in its own
 * slot's column. Prints "BASIC CHOICE COLUMNS".
 */
bool FCataclysmBasicAttackChoiceColumnsTest::RunTest(const FString&)
{
	using namespace CataclysmBasicAttackChoiceTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceCarrier Carrier = SpawnChoiceCarrier(*this, World);
	if (!Carrier.IsComplete())
	{
		return false;
	}
	UCataclysmSkillAssignmentWidget* Screen = NewObject<UCataclysmSkillAssignmentWidget>(Carrier.Controller);
	Screen->SetPlayerStateForTests(Carrier.State);
	Screen->Refresh();
	const TArray<FCataclysmSkillScreenColumn>& Columns = Screen->Columns();
	const TArray<FCataclysmWeaponSkill>& Pool = Screen->PoolRows();

	TArray<FString> Shown;
	int32 InColumns = 0;
	int32 InTheirOwn = 0;
	for (const FCataclysmSkillScreenColumn& Column : Columns)
	{
		Shown.Add(FString::Printf(TEXT("%s %d"), *ACataclysmPlayerState::SkillSlotName(Column.Slot),
								  Column.Skills.Num()));
		for (const FCataclysmWeaponSkill& Skill : Column.Skills)
		{
			InTheirOwn += UCataclysmWeaponSkills::DesignedSlotOf(Skill) == Column.Slot ? 1 : 0;
			InColumns += Column.Slot == ECataclysmAbilitySlot::BasicAttack ? 0 : 1;
		}
	}
	const FCataclysmSkillScreenColumn* Basic = ColumnFor(Columns, ECataclysmAbilitySlot::BasicAttack);
	int32 Skills = 0;
	for (const FCataclysmSkillScreenColumn& Column : Columns)
	{
		Skills += Column.Skills.Num();
	}

	AddInfo(FString::Printf(TEXT("BASIC CHOICE COLUMNS: %s; %d pool skill(s), %d in the six other columns, %d of %d "
								 "skills in their own slot's column"),
							*FString::Join(Shown, TEXT(", ")), Pool.Num(), InColumns, InTheirOwn, Skills));

	const FString Order = FString::JoinBy(Columns, TEXT(", "), [](const FCataclysmSkillScreenColumn& Column)
		{ return ACataclysmPlayerState::SkillSlotName(Column.Slot); });
	TestEqual(TEXT("**THE COLUMNS ARE THE OWNER'S ORDER, SUPPORT LAST**"), Order,
			  FString(TEXT("Basic, Heavy, Special, Aura, Ultimate, Movement, Support")));
	TestTrue(TEXT("CONTROL: the pool is not empty"), Pool.Num() > 0);
	TestEqual(TEXT("**EVERY POOL SKILL IS IN A COLUMN, ONCE**"), InColumns, Pool.Num());
	TestEqual(TEXT("**AND EVERY SKILL IS IN ITS OWN SLOT'S COLUMN**"), InTheirOwn, Skills);
	TestEqual(TEXT("the Basic column holds one basic attack, the Greataxe's"),
			  Basic && Basic->Skills.Num() == 1 ? Basic->Skills[0].WeaponType : FString(), FString(TEXT("Greataxe")));

	// A SKILL MOVED TO ANOTHER KEY STAYS IN ITS OWN SLOT'S COLUMN: Pyroclasm, made for Ultimate, chosen for Heavy.
	const FName Pyroclasm(TEXT("Demonic_Greataxe_Ultimate"));
	FString Reason;
	if (!TestTrue(TEXT("set-up: Pyroclasm is chosen for the Heavy key"),
				  Carrier.State->AssignSkill(ECataclysmAbilitySlot::Heavy, Pyroclasm, Reason)))
	{
		return false;
	}
	Screen->Refresh();
	const FCataclysmSkillScreenColumn* Ultimate = ColumnFor(Screen->Columns(), ECataclysmAbilitySlot::Ultimate);
	const FCataclysmSkillScreenColumn* Heavy = ColumnFor(Screen->Columns(), ECataclysmAbilitySlot::Heavy);
	auto Holds = [Pyroclasm](const FCataclysmSkillScreenColumn* Column)
	{
		return Column && Column->Skills.ContainsByPredicate(
			[Pyroclasm](const FCataclysmWeaponSkill& Skill) { return Skill.RowName == Pyroclasm; });
	};
	TestTrue(TEXT("CONTROL: Pyroclasm on the Heavy key is still in the Ultimate column"), Holds(Ultimate));
	TestFalse(TEXT("and not in the Heavy column"), Holds(Heavy));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The Basic column chooses the weapon.
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBasicAttackChoiceScreenTest,
	"Cataclysm.BasicAttackChoice.ClickingABasicAttackOnThePageChoosesItsWeapon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Dagger and a Crossbow held: the Basic column holds the Dagger's basic attack and the Crossbow's, the line above
 * the keys says "Basic attack: from the Dagger", and the Dagger's button says it is in use. A click on the Crossbow's,
 * with no key selected: the player state holds the Crossbow, the line says "from the Crossbow" and the Crossbow's
 * button says it is in use. CONTROL: no key was selected, and the Dagger's button no longer says in use. Prints "BASIC
 * CHOICE SCREEN".
 */
bool FCataclysmBasicAttackChoiceScreenTest::RunTest(const FString&)
{
	using namespace CataclysmBasicAttackChoiceTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FChoiceCarrier Carrier = SpawnChoiceCarrier(*this, World);
	if (!Carrier.IsComplete() || !WearDaggerAndCrossbow(*this, Carrier))
	{
		return false;
	}
	UCataclysmSkillAssignmentWidget* Screen = NewObject<UCataclysmSkillAssignmentWidget>(Carrier.Controller);
	Screen->SetPlayerStateForTests(Carrier.State);
	Screen->Refresh();

	const FCataclysmSkillScreenColumn* Basic = ColumnFor(Screen->Columns(), ECataclysmAbilitySlot::BasicAttack);
	const FString Held = Basic ? FString::JoinBy(Basic->Skills, TEXT(", "),
		[](const FCataclysmWeaponSkill& Skill) { return Skill.WeaponType; }) : FString();
	const FString LineBefore = UCataclysmSkillAssignmentWidget::BasicAttackLineFor(Screen->BasicAttackWeaponShown());
	UCataclysmChoiceButton* DaggerButton = NewObject<UCataclysmChoiceButton>();
	UCataclysmChoiceButton* CrossbowButton = NewObject<UCataclysmChoiceButton>();
	Screen->DescribeButtonForTests(*DaggerButton, Dagger, /*bIsSlot=*/false);
	const FString DaggerBefore = DaggerButton->GetLabel().ToString();

	const bool bPicked = Screen->PickBasicAttack(Crossbow);

	const FString LineAfter = UCataclysmSkillAssignmentWidget::BasicAttackLineFor(Screen->BasicAttackWeaponShown());
	Screen->DescribeButtonForTests(*DaggerButton, Dagger, /*bIsSlot=*/false);
	Screen->DescribeButtonForTests(*CrossbowButton, Crossbow, /*bIsSlot=*/false);
	const FString DaggerAfter = DaggerButton->GetLabel().ToString();
	const FString CrossbowAfter = CrossbowButton->GetLabel().ToString();

	AddInfo(FString::Printf(TEXT("BASIC CHOICE SCREEN: the Basic column holds %s; '%s', the Dagger's button '%s'; the "
								 "Crossbow clicked %s (%s); '%s', the Dagger's '%s', the Crossbow's '%s'"),
							*Held, *LineBefore, *DaggerBefore, bPicked ? TEXT("chosen") : TEXT("refused"),
							*Screen->RefusalText(), *LineAfter, *DaggerAfter, *CrossbowAfter));

	TestEqual(TEXT("the Basic column holds the Dagger's basic attack and the Crossbow's"), Held,
			  FString(TEXT("Dagger, Crossbow")));
	TestEqual(TEXT("CONTROL: the line says the Dagger's"), LineBefore, FString(TEXT("Basic attack: from the Dagger")));
	TestEqual(TEXT("and the Dagger's button says it is in use"), DaggerBefore,
			  FString(TEXT("Dagger: Basic Attack, in use")));
	TestEqual(TEXT("CONTROL: no key is selected"), Screen->GetSelectedSlot(), ECataclysmAbilitySlot::None);
	TestTrue(TEXT("**THE CROSSBOW CLICKED IS CHOSEN**"), bPicked);
	TestEqual(TEXT("**THE PLAYER STATE HOLDS IT**"), Carrier.State->GetBasicAttackWeaponType(), Crossbow);
	TestEqual(TEXT("**THE LINE SAYS THE CROSSBOW'S**"), LineAfter, FString(TEXT("Basic attack: from the Crossbow")));
	TestEqual(TEXT("the Crossbow's button says it is in use"), CrossbowAfter,
			  FString(TEXT("Crossbow: Basic Attack, in use")));
	TestEqual(TEXT("CONTROL: and the Dagger's no longer does"), DaggerAfter, FString(TEXT("Dagger: Basic Attack")));

	// ITS TOOL TIP IS THE HOLDER'S, as every other skill's on the screen, so its tags are those worn items make of it. 2026-12-30.
	const FCataclysmSkillScreenColumn* Now = ColumnFor(Screen->Columns(), ECataclysmAbilitySlot::BasicAttack);
	const FCataclysmWeaponSkill* Bolt = Now ? Now->Skills.FindByPredicate(
		[](const FCataclysmWeaponSkill& Skill) { return FName(*Skill.WeaponType) == Crossbow; }) : nullptr;
	if (TestNotNull(TEXT("set-up: the Crossbow's basic attack"), Bolt))
	{
		const FString Tip = CrossbowButton->GetToolTipText().ToString();
		AddInfo(FString::Printf(TEXT("BASIC TOOL TIP: %s"), *Tip.Replace(TEXT("\n"), TEXT(" | "))));
		TestEqual(TEXT("**the tool tip is the one for its holder**"), Tip,
				  UCataclysmSkillAssignmentWidget::ToolTipFor(*Bolt, ECataclysmAbilitySlot::None, Carrier.State));
		TestNotEqual(TEXT("CONTROL: which says more than the one for nobody"), Tip,
					 UCataclysmSkillAssignmentWidget::ToolTipFor(*Bolt, ECataclysmAbilitySlot::None));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
