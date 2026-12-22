// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmCharacterCreation.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmItemTooltip.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmItem.h"

/**
 * A WEAPON DROPS WITH, AND THE FORGE ADDS, ONLY A DAMAGE TYPE THAT HAS A SKILL FOR THAT WEAPON. Ruled by the
 * coordinating session on 2026-12-21: "Leave a damage type out of the drop and out of the forge until that weapon has a
 * skill for it, read from the same rule as character creation, so each type comes back by itself. Dropped weapons keep
 * their types."
 *
 * UNTIL THEN a pair of weapon and damage type counted whether or not a skill was written for it, so a weapon could carry
 * a type that gave its holder nothing: a Shield dropped with Celestial or Chaos, and no Shield skill exists for either.
 *
 * WHICH PAIRS HAVE SKILLS CHANGES AS SKILLS ARE WRITTEN, so no test here names a pair of the game's own table. The rule
 * is asked of tables made up here, and the game's table is only compared with what character creation says of it.
 *
 * Every draw is seeded.
 */
namespace CataclysmWrittenDamageTypesTest
{
	using FDrop = UCataclysmDropRoll;

	const FName ShieldBase(TEXT("Weapon_Shield"));
	const FName War(TEXT("War"));
	const FName Celestial(TEXT("Celestial"));
	const FName Chaos(TEXT("Chaos"));

	/** One row of a made-up weapon skill table; an empty name is a pair the design allows and nobody has written. */
	struct FMadeUpSkill
	{
		const TCHAR* Weapon;
		const TCHAR* Type;
		const TCHAR* Slot;
		const TCHAR* Name;
	};

	UDataTable* SkillTable(const TArray<FMadeUpSkill>& Skills)
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FCataclysmWeaponSkillRow::StaticStruct();
		for (int32 Index = 0; Index < Skills.Num(); ++Index)
		{
			FCataclysmWeaponSkillRow Row;
			Row.WeaponType = Skills[Index].Weapon;
			Row.DamageType = Skills[Index].Type;
			Row.Slot = Skills[Index].Slot;
			Row.SkillName = Skills[Index].Name;
			Table->AddRow(FName(*FString::Printf(TEXT("Made_up_%d"), Index)), Row);
		}
		return Table;
	}

	/** The three rows the design gives a Shield, with a skill written for War alone. */
	UDataTable* ShieldWithAWarSkillAlone()
	{
		return SkillTable({{TEXT("Shield"), TEXT("War"), TEXT("Special"), TEXT("A skill")},
						   {TEXT("Shield"), TEXT("Celestial"), TEXT("Special"), TEXT("")},
						   {TEXT("Shield"), TEXT("Chaos"), TEXT("Special"), TEXT("")}});
	}

	FString Named(const TArray<FName>& Types)
	{
		return FString::JoinBy(Types, TEXT(", "), [](const FName& Type) { return Type.ToString(); });
	}

	/** Whether the game's own table has a skill for the pair, by the lookup a worn weapon's skills come from. */
	bool HasASkill(const UDataTable* Skills, const FString& WeaponType, FName Type)
	{
		return UCataclysmWeaponSkills::SkillsFor(Skills, WeaponType, Type.ToString()).Num() > 0;
	}

	FCataclysmItem Shield(const TArray<FName>& Types)
	{
		FCataclysmItem Item;
		Item.Base = ShieldBase;
		Item.DamageTypes = Types;
		return Item;
	}
}

// --------------------------------------------------------------------------------------------------------------------
// WT1. The rule: a pair counts once a skill is written for it, and character creation says the same of every pair.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWrittenDamageTypesRuleTest,
	"Cataclysm.WrittenDamageTypes.AWeaponCanCarryATypeOnceASkillIsWrittenForThePairAndCreationAgrees",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * In made-up tables: an empty Celestial row leaves a Shield with War alone, and a name written in that row adds Celestial
 * with nothing else changed. A name in a slot the game does not have adds nothing, and nor does the Aura every weapon
 * shares. Then every weapon type and all eight damage types of the game's own tables: the list agrees with
 * `UCataclysmWeaponSkills::SkillsFor` and with what character creation accepts, and no weapon is left with none. Prints
 * "PAIRS".
 */
bool FCataclysmWrittenDamageTypesRuleTest::RunTest(const FString&)
{
	using namespace CataclysmWrittenDamageTypesTest;

	const auto ForAShield = [](const UDataTable* Table)
	{
		return Named(FDrop::DamageTypesAvailableTo(Table, TEXT("Shield")));
	};
	TestEqual(TEXT("a War skill, and empty rows for Celestial and Chaos: War alone"), ForAShield(ShieldWithAWarSkillAlone()),
			  FString(TEXT("War")));
	TestEqual(TEXT("a name written in the Celestial row brings Celestial back"),
			  ForAShield(SkillTable({{TEXT("Shield"), TEXT("War"), TEXT("Special"), TEXT("A skill")},
									 {TEXT("Shield"), TEXT("Celestial"), TEXT("Special"), TEXT("Another")},
									 {TEXT("Shield"), TEXT("Chaos"), TEXT("Special"), TEXT("")}})),
			  FString(TEXT("War, Celestial")));
	TestEqual(TEXT("a name in a slot the game does not have adds nothing"),
			  ForAShield(SkillTable({{TEXT("Shield"), TEXT("War"), TEXT("Special"), TEXT("A skill")},
									 {TEXT("Shield"), TEXT("Celestial"), TEXT("No Such Slot"), TEXT("Another")}})),
			  FString(TEXT("War")));
	TestEqual(TEXT("nor does an Aura, which every weapon shares"),
			  ForAShield(SkillTable({{TEXT("Shield"), TEXT("War"), TEXT("Special"), TEXT("A skill")},
									 {TEXT("All"), TEXT("Chaos"), TEXT("Aura"), TEXT("An aura")}})),
			  FString(TEXT("War")));

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the weapon skill table"), Skills) || !TestNotNull(TEXT("set-up: the base table"), Bases))
	{
		return false;
	}
	TSet<FString> WeaponTypes;
	Bases->ForeachRow<FCataclysmItemBaseRow>(TEXT("WT1"), [&WeaponTypes](const FName&, const FCataclysmItemBaseRow& Row)
	{
		if (Row.MaxDamageTypes > 0)
		{
			WeaponTypes.Add(Row.WeaponType);
		}
	});
	const TArray<FName> AtCreation = UCataclysmCharacterCreation::StartingWeaponTypes(Bases);
	int32 WithASkill = 0;
	int32 WithNone = 0;
	int32 AskedAtCreation = 0;
	for (const FString& WeaponType : WeaponTypes)
	{
		const TArray<FName> Carries = FDrop::DamageTypesAvailableTo(Skills, WeaponType);
		TestTrue(*FString::Printf(TEXT("a %s can carry some damage type"), *WeaponType), Carries.Num() > 0);
		for (const FName& Type : UCataclysmItemModifiers::DamageTypeNames())
		{
			const bool bHasASkill = HasASkill(Skills, WeaponType, Type);
			(bHasASkill ? WithASkill : WithNone) += 1;
			TestTrue(*FString::Printf(TEXT("a %s can carry %s exactly when it has a skill for it (it %s one)"), *WeaponType,
									  *Type.ToString(), bHasASkill ? TEXT("has") : TEXT("does not have")),
					 Carries.Contains(Type) == bHasASkill);
			if (AtCreation.Contains(FName(*WeaponType)))
			{
				++AskedAtCreation;
				FCataclysmCreationChoice Choice;
				Choice.WeaponType = FName(*WeaponType);
				Choice.DamageType = Type;
				TestTrue(*FString::Printf(TEXT("character creation says the same of %s, %s"), *WeaponType, *Type.ToString()),
						 Carries.Contains(Type) == UCataclysmCharacterCreation::IsLegalChoice(Skills, Bases, Choice));
			}
		}
	}
	AddInfo(FString::Printf(TEXT("PAIRS: %d weapon types; %d pairs have a skill and %d have none; %d asked of character "
								 "creation"),
							WeaponTypes.Num(), WithASkill, WithNone, AskedAtCreation));
	TestTrue(TEXT("CONTROL: some pairs have a skill, and creation was asked about some"), WithASkill > 0 && AskedAtCreation > 0);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// WT2. The drop, from the game's own tables.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWrittenDamageTypesDropTest,
	"Cataclysm.WrittenDamageTypes.ADroppedWeaponNeverCarriesATypeWithNoSkillForIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * 400 weapons at each of the eight difficulty tiers, the enchantments' effect table handed over so "This weapon has 2-4
 * damage types" adds its types as it does in play: every weapon carries at least one type, and every type it carries has
 * a skill for it. Prints "WEAPONS DROPPED".
 */
bool FCataclysmWrittenDamageTypesDropTest::RunTest(const FString&)
{
	using namespace CataclysmWrittenDamageTypesTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the weapon skill table"), Skills) || !TestNotNull(TEXT("set-up: the base table"), Bases))
	{
		return false;
	}
	int32 Weapons = 0;
	int32 Types = 0;
	int32 WithNone = 0;
	TMap<FString, int32> WithoutASkill;
	for (int32 Tier = 1; Tier <= FDrop::DifficultyTiers; ++Tier)
	{
		FRandomStream Stream(20261221 + Tier);
		for (int32 Each = 0; Each < 400; ++Each)
		{
			FCataclysmItem Item;
			if (!FDrop::RollItem(Bases, FDrop::LoadAffixTable(), FDrop::LoadGearRarityTable(), FDrop::LoadItemSocketTable(),
								 FDrop::LoadAffixTierTable(), Skills, FDrop::LoadPositiveEnchantmentTable(),
								 FDrop::LoadNegativeEnchantmentTable(), TEXT("Weapon"), Tier, /*MagicFind=*/500.0f, Stream,
								 Item, /*bChaoticTiers=*/false, UCataclysmItemModifiers::LoadEnchantmentEffectTable()))
			{
				AddError(FString::Printf(TEXT("weapon %d of tier %d failed to roll"), Each, Tier));
				return false;
			}
			const FCataclysmItemBaseRow* Row = Bases->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("WT2"), false);
			if (!TestNotNull(TEXT("the weapon's base is in the table"), Row))
			{
				return false;
			}
			++Weapons;
			WithNone += Item.DamageTypes.IsEmpty() ? 1 : 0;
			for (const FName& Type : Item.DamageTypes)
			{
				++Types;
				if (!HasASkill(Skills, Row->WeaponType, Type))
				{
					++WithoutASkill.FindOrAdd(FString::Printf(TEXT("%s %s"), *Type.ToString(), *Row->WeaponType));
				}
			}
		}
	}
	TArray<FString> Offending;
	for (const TPair<FString, int32>& Each : WithoutASkill)
	{
		Offending.Add(FString::Printf(TEXT("%s x%d"), *Each.Key, Each.Value));
	}
	AddInfo(FString::Printf(TEXT("WEAPONS DROPPED: %d, carrying %d damage types; %d carry none; pairs with no skill: %s"),
							Weapons, Types, WithNone, Offending.IsEmpty() ? TEXT("none") : *FString::Join(Offending, TEXT(", "))));
	TestEqual(TEXT("set-up: every weapon rolled"), Weapons, 400 * FDrop::DifficultyTiers);
	TestEqual(TEXT("no weapon carries no damage type"), WithNone, 0);
	TestEqual(TEXT("no weapon carries a damage type it has no skill for"), Offending.Num(), 0);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// WT3. The forge, and a weapon that dropped with such a type before the rule.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWrittenDamageTypesForgeTest,
	"Cataclysm.WrittenDamageTypes.TheForgeAddsOnlyATypeWithASkillAndAWeaponThatHasOneWithoutKeepsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WHERE A SHIELD HAS A WAR SKILL ALONE. One carrying War, Celestial and Chaos, as a Shield could drop until 2026-12-21,
 * keeps the three and is told it is at its most, 3, and not above it; one carrying Celestial alone can take War, by the
 * forge and by the enchantment that adds types, and nothing else. ON THE GAME'S OWN TABLES: 200 random infusions into a
 * weapon of each base never add a type with no skill, and the tool tip of that first Shield lists its three types and
 * says it holds up to 3. Prints "FORGE".
 */
bool FCataclysmWrittenDamageTypesForgeTest::RunTest(const FString&)
{
	using namespace CataclysmWrittenDamageTypesTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the weapon skill table"), Skills) || !TestNotNull(TEXT("set-up: the base table"), Bases))
	{
		return false;
	}
	const UDataTable* WarAlone = ShieldWithAWarSkillAlone();
	const auto Work = [&](const FCataclysmItem& Item, ECataclysmForgeDamageTypeCraft Craft, FName Chosen)
	{
		return UCataclysmForge::DamageTypeWorkOf(Item, Craft, Chosen, /*Seed=*/1, WarAlone, Bases, /*MaterialHeld=*/1,
												 /*DifficultyTier=*/1, /*GoldHeld=*/1000000);
	};

	// THE ONE THAT DROPPED WITH ALL THREE.
	const FCataclysmItem AllThree = Shield({War, Celestial, CataclysmWrittenDamageTypesTest::Chaos});
	TestEqual(TEXT("the Shield with three: its most is the three it has"),
			  UCataclysmForge::MaxDamageTypesOf(AllThree, WarAlone, Bases), 3);
	TestEqual(TEXT("nothing more is open to it"), UCataclysmForge::DamageTypesOpenTo(AllThree, WarAlone, Bases).Num(), 0);
	TestEqual(TEXT("an infusion is refused at that most"),
			  Work(AllThree, ECataclysmForgeDamageTypeCraft::InfuseRandom, NAME_None).Refusal,
			  FString(TEXT("That weapon carries its most damage types, 3.")));
	TestEqual(TEXT("and a change, with no other type to change to"),
			  Work(AllThree, ECataclysmForgeDamageTypeCraft::Change, Celestial).Refusal,
			  FString(TEXT("No other damage type has skills for that weapon.")));

	// THE ONE THAT DROPPED WITH CELESTIAL ALONE.
	const FCataclysmItem CelestialAlone = Shield({Celestial});
	TestEqual(TEXT("the Shield with Celestial can take War and nothing else"),
			  Named(UCataclysmForge::DamageTypesOpenTo(CelestialAlone, WarAlone, Bases)), FString(TEXT("War")));
	TestEqual(TEXT("so its most is 2"), UCataclysmForge::MaxDamageTypesOf(CelestialAlone, WarAlone, Bases), 2);
	TestTrue(TEXT("a random infusion adds War"),
			 Work(CelestialAlone, ECataclysmForgeDamageTypeCraft::InfuseRandom, NAME_None).bPossible
				 && Work(CelestialAlone, ECataclysmForgeDamageTypeCraft::InfuseRandom, NAME_None).ToType == War);
	TestFalse(TEXT("Chaos, which has no skill for it, cannot be chosen"),
			  Work(CelestialAlone, ECataclysmForgeDamageTypeCraft::InfuseSpecific,
				   CataclysmWrittenDamageTypesTest::Chaos).bPossible);
	const FCataclysmItemBaseRow* ShieldRow = Bases->FindRow<FCataclysmItemBaseRow>(ShieldBase, TEXT("WT3"), false);
	if (!TestNotNull(TEXT("set-up: a Shield base"), ShieldRow))
	{
		return false;
	}
	TArray<FName> ToppedUp = {Celestial};
	FRandomStream Stream(20261221);
	FDrop::TopUpDamageTypes(WarAlone, *ShieldRow, 4, Stream, ToppedUp);
	TestEqual(TEXT("the enchantment that asks for four gives it War and keeps Celestial"), Named(ToppedUp),
			  FString(TEXT("Celestial, War")));

	// THE GAME'S OWN TABLES, every weapon base.
	int32 WeaponBases = 0;
	int32 Infused = 0;
	int32 WithoutASkill = 0;
	Bases->ForeachRow<FCataclysmItemBaseRow>(TEXT("WT3"), [&](const FName& Name, const FCataclysmItemBaseRow& Row)
	{
		if (Row.MaxDamageTypes <= 0)
		{
			return;
		}
		++WeaponBases;
		FCataclysmItem Bare;
		Bare.Base = Name;
		for (int32 Seed = 1; Seed <= 200; ++Seed)
		{
			const FCataclysmForgeDamageTypeWork Plan = UCataclysmForge::DamageTypeWorkOf(
				Bare, ECataclysmForgeDamageTypeCraft::InfuseRandom, NAME_None, Seed, Skills, Bases, 1, 1, 1000000);
			Infused += Plan.bPossible ? 1 : 0;
			WithoutASkill += Plan.bPossible && !HasASkill(Skills, Row.WeaponType, Plan.ToType) ? 1 : 0;
		}
	});
	AddInfo(FString::Printf(TEXT("FORGE: %d weapon bases, %d infusions, %d added a type with no skill"), WeaponBases, Infused,
							WithoutASkill));
	TestEqual(TEXT("set-up: every base took every infusion"), Infused, 200 * WeaponBases);
	TestEqual(TEXT("no infusion added a type the weapon has no skill for"), WithoutASkill, 0);

	const TArray<FString> Lines = UCataclysmItemTooltip::WeaponLines(AllThree, Bases);
	TestTrue(*FString::Printf(TEXT("the tool tip lists the three and says it holds up to three: %s"),
							  *FString::Join(Lines, TEXT(" | "))),
			 Lines.Contains(TEXT("War, Celestial, Chaos")) && Lines.Contains(TEXT("Holds up to 3 damage types")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
