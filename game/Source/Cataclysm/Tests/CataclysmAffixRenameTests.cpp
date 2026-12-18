// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmItemTooltip.h"
#include "Items/CataclysmAffixRenames.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmLootFilter.h"
#include "Items/CataclysmLootFilterPreferences.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "UObject/PropertyOptional.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

/**
 * The affix name alias. Fervour slice B, 2026-12-18: "Flat maximum class resource" became "Flat maximum Fervour", under
 * the coordinating session's ruling of 2026-12-17 that every player-visible "class resource" says Fervour.
 *
 * THE NEW NAME IS WRITTEN OUT HERE rather than read from `FCataclysmAffixRenames::Current`, so a walk whose lookup
 * stopped renaming cannot make a test expect the old name back.
 */
namespace CataclysmAffixRenameTest
{
	const TCHAR* OldAffix = TEXT("Stat_Flat_maximum_class_resource");
	const TCHAR* NewAffix = TEXT("Stat_Flat_maximum_Fervour");

	/** Two affix rows that were never renamed, for the controls. */
	const TCHAR* Health = TEXT("Stat_Flat_maximum_health");
	const TCHAR* Mana = TEXT("Stat_Flat_maximum_mana");

	/** A renamed enchantment row from the "critical hits" pass, and the row it means now, for the item round trip. */
	const TCHAR* OldEnchantment = TEXT("Positive_Critical_hits_restore_2_4_of_your_maximum_HP");
	const TCHAR* NewEnchantment = TEXT("Positive_Critical_strikes_restore_2_4_of_your_maximum_H");

	/** An item carrying one affix and, when given, one enchantment. */
	FCataclysmItem Carrying(const TCHAR* Affix, const TCHAR* Enchantment = nullptr)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		FCataclysmRolledAffix Rolled;
		Rolled.Affix = FName(Affix);
		Rolled.Tier = 4;
		Rolled.Roll = 0.25f;
		Item.Affixes.Add(Rolled);
		if (Enchantment)
		{
			FCataclysmRolledEnchantment Pair;
			Pair.Positive = FName(Enchantment);
			Item.Enchantments.Add(Pair);
			Item.EnchantmentCount = 1;
		}
		return Item;
	}

	/** Write a record out and read it back through the save door. Null, with the test failed, when either step fails. */
	template <typename TRecord>
	const TRecord* RoundTrip(FAutomationTestBase& Test, TRecord* Written)
	{
		Written->SchemaVersion = Written->CurrentSchemaVersion();
		FString Json;
		FString Error;
		if (!Test.TestTrue(TEXT("the record writes out"), FCataclysmSaveStorage::ToJson(Written, Json, Error)))
		{
			Test.AddError(Error);
			return nullptr;
		}
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		FString Message;
		const TRecord* Read = Cast<TRecord>(
			FCataclysmSaveStorage::FromJson(Json, TRecord::StaticClass(), nullptr, Result, Message));
		Test.TestNotNull(FString::Printf(TEXT("the record reads back: %s"), *Message), Read);
		return Read;
	}

	/** A loot filter file holding one filter with these rules, read back through the loot filter door. */
	bool LootFilterRoundTrip(FAutomationTestBase& Test, const TArray<TArray<FName>>& RuleAffixes,
							 FCataclysmLootFilter& OutFilter)
	{
		FCataclysmLootFilterPreferences Written = UCataclysmLootFilterStore::NewPlayer();
		FCataclysmLootFilter Filter;
		Filter.Name = TEXT("Renamed affixes");
		for (const TArray<FName>& Affixes : RuleAffixes)
		{
			FCataclysmLootFilterRule Rule;
			Rule.Affixes = Affixes;
			Filter.Rules.Add(Rule);
		}
		Written.Filters.Add(Filter);
		const FString Json = UCataclysmLootFilterStore::ToJson(Written);
		Test.TestTrue(TEXT("the written file still holds the old name"), Json.Contains(OldAffix));

		FCataclysmLootFilterPreferences Read;
		if (!Test.TestTrue(TEXT("the loot filter file reads back"), UCataclysmLootFilterStore::FromJson(Json, Read)))
		{
			return false;
		}
		const FCataclysmLootFilter* Found = Read.Filters.FindByPredicate([](const FCataclysmLootFilter& Each)
		{
			return Each.Name == TEXT("Renamed affixes");
		});
		if (!Test.TestNotNull(TEXT("the filter is kept"), Found)
			|| !Test.TestEqual(TEXT("with its rules"), Found->Rules.Num(), RuleAffixes.Num()))
		{
			return false;
		}
		OutFilter = *Found;
		return true;
	}

	FString Joined(const TArray<FName>& Names)
	{
		TArray<FString> Text;
		for (const FName Name : Names)
		{
			Text.Add(Name.ToString());
		}
		return FString::Join(Text, TEXT(", "));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAffixAliasSavedItemTest,
	"Cataclysm.AffixAliases.ASavedItemWithAnOldAffixNameLoadsUnderItsNewName",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character record whose worn helm carries the flat affix under its name from before the Fervour rename is written
 * out and read back through the save door, and the helm comes back carrying the new name, its tier and roll untouched.
 * A second helm on a row never renamed is the control.
 */
bool FCataclysmAffixAliasSavedItemTest::RunTest(const FString&)
{
	using namespace CataclysmAffixRenameTest;

	UCataclysmCharacterSave* Written = NewObject<UCataclysmCharacterSave>();
	FCataclysmWornItem Old;
	Old.Slot = ECataclysmGearSlot::Head;
	Old.Item = Carrying(OldAffix);
	FCataclysmWornItem Untouched;
	Untouched.Slot = ECataclysmGearSlot::Chest;
	Untouched.Item = Carrying(Health);
	Written->WornGear = {Old, Untouched};

	const UCataclysmCharacterSave* Read = RoundTrip(*this, Written);
	if (!Read || !TestEqual(TEXT("two worn items"), Read->WornGear.Num(), 2)
		|| !TestEqual(TEXT("one affix on the old helm"), Read->WornGear[0].Item.Affixes.Num(), 1))
	{
		return false;
	}
	const FCataclysmRolledAffix& Loaded = Read->WornGear[0].Item.Affixes[0];
	TestEqual(TEXT("the old affix name loads as its new row"), Loaded.Affix, FName(NewAffix));
	TestEqual(TEXT("its tier is carried"), Loaded.Tier, 4);
	TestEqual(TEXT("its roll is carried"), Loaded.Roll, 0.25f, 0.0001f);
	TestEqual(TEXT("a helm on a row never renamed is left as it was"), Read->WornGear[1].Item.Affixes[0].Affix,
			  FName(Health));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAffixAliasAccountLearnedTest,
	"Cataclysm.AffixAliases.TheAccountsLearnedAffixUnderAnOldNameStaysLearned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The account's learned affixes, a map from row name to the highest tier learned, re-keyed through the save door. */
bool FCataclysmAffixAliasAccountLearnedTest::RunTest(const FString&)
{
	using namespace CataclysmAffixRenameTest;

	UCataclysmAccountSave* Written = NewObject<UCataclysmAccountSave>();
	Written->LearnedAffixTiers = {{FName(OldAffix), 3}, {FName(Health), 5}};
	const UCataclysmAccountSave* Read = RoundTrip(*this, Written);
	if (!Read)
	{
		return false;
	}
	const int32* Tier = Read->LearnedAffixTiers.Find(FName(NewAffix));
	TestTrue(TEXT("the affix is learned under its new name"), Tier != nullptr);
	TestEqual(TEXT("at the tier learned under the old one"), Tier ? *Tier : 0, 3);
	TestFalse(TEXT("the old name is gone"), Read->LearnedAffixTiers.Contains(FName(OldAffix)));
	TestEqual(TEXT("a row never renamed keeps its tier"), Read->LearnedAffixTiers.FindRef(FName(Health)), 5);
	TestEqual(TEXT("two learned affixes"), Read->LearnedAffixTiers.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAffixAliasCharacterLearnedTest,
	"Cataclysm.AffixAliases.ASoloSelfFoundCharactersLearnedAffixUnderAnOldNameStaysLearned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A Solo Self-Found character's learned affixes, kept in its character record, re-keyed through the save door. */
bool FCataclysmAffixAliasCharacterLearnedTest::RunTest(const FString&)
{
	using namespace CataclysmAffixRenameTest;

	UCataclysmCharacterSave* Written = NewObject<UCataclysmCharacterSave>();
	Written->LearnedAffixTiers = {{FName(OldAffix), 6}, {FName(Mana), 2}};
	const UCataclysmCharacterSave* Read = RoundTrip(*this, Written);
	if (!Read)
	{
		return false;
	}
	const int32* Tier = Read->LearnedAffixTiers.Find(FName(NewAffix));
	TestTrue(TEXT("the affix is learned under its new name"), Tier != nullptr);
	TestEqual(TEXT("at the tier learned under the old one"), Tier ? *Tier : 0, 6);
	TestFalse(TEXT("the old name is gone"), Read->LearnedAffixTiers.Contains(FName(OldAffix)));
	TestEqual(TEXT("a row never renamed keeps its tier"), Read->LearnedAffixTiers.FindRef(FName(Mana)), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAffixAliasBothNamesTest,
	"Cataclysm.AffixAliases.AnAffixLearnedUnderBothNamesKeepsTheHigherTier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A record learned the affix under both its old and its new name. One entry is left, at the higher tier, whichever name
 * held it. Two cases, so that the higher tier comes second in one of them whatever order the map is read back in.
 */
bool FCataclysmAffixAliasBothNamesTest::RunTest(const FString&)
{
	using namespace CataclysmAffixRenameTest;

	struct FCase
	{
		int32 OldTier;
		int32 NewTier;
	};
	for (const FCase Case : {FCase{3, 2}, FCase{1, 4}})
	{
		UCataclysmAccountSave* Written = NewObject<UCataclysmAccountSave>();
		Written->LearnedAffixTiers = {{FName(OldAffix), Case.OldTier}, {FName(NewAffix), Case.NewTier}};
		const UCataclysmAccountSave* Read = RoundTrip(*this, Written);
		if (!Read)
		{
			return false;
		}
		const FString Label = FString::Printf(TEXT("old %d, new %d"), Case.OldTier, Case.NewTier);
		TestEqual(Label + TEXT(": one entry"), Read->LearnedAffixTiers.Num(), 1);
		TestEqual(Label + TEXT(": the higher tier under the new name"),
				  Read->LearnedAffixTiers.FindRef(FName(NewAffix)), FMath::Max(Case.OldTier, Case.NewTier));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAffixAliasLootFilterTest,
	"Cataclysm.AffixAliases.ALootFilterRuleWithAnOldAffixNameReadsUnderItsNewName",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The loot filter file is read through a door of its own, `UCataclysmLootFilterStore::FromJson`, not through the save
 * records. A rule holding the old name reads with the new one in the same place; a rule holding both keeps the new name
 * once, where the first of the two was; a rule on rows never renamed is the control.
 */
bool FCataclysmAffixAliasLootFilterTest::RunTest(const FString&)
{
	using namespace CataclysmAffixRenameTest;

	FCataclysmLootFilter Filter;
	if (!LootFilterRoundTrip(*this,
							 {{FName(Mana), FName(OldAffix), FName(Health)},
							  {FName(OldAffix), FName(Health), FName(NewAffix)},
							  {FName(Health), FName(Mana)}},
							 Filter))
	{
		return false;
	}
	TestEqual(TEXT("the old name reads as the new one, in its place"), Joined(Filter.Rules[0].Affixes),
			  FString::Printf(TEXT("%s, %s, %s"), Mana, NewAffix, Health));
	TestEqual(TEXT("both names keep the new one once, where the first was"), Joined(Filter.Rules[1].Affixes),
			  FString::Printf(TEXT("%s, %s"), NewAffix, Health));
	TestEqual(TEXT("a rule on rows never renamed is left as it was"), Joined(Filter.Rules[2].Affixes),
			  FString::Printf(TEXT("%s, %s"), Health, Mana));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAffixAliasNothingToRenameTest,
	"Cataclysm.AffixAliases.TheRenameWalkChangesNothingWhenNothingIsRenamed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A record and a loot filter file holding only current names: the walk reports no change and leaves every list and map
 * exactly as it was, order included, so a load does not reorder a player's rules.
 */
bool FCataclysmAffixAliasNothingToRenameTest::RunTest(const FString&)
{
	using namespace CataclysmAffixRenameTest;

	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	FCataclysmWornItem Worn;
	Worn.Item = Carrying(NewAffix);
	Record->WornGear = {Worn};
	Record->LearnedAffixTiers = {{FName(Mana), 2}, {FName(NewAffix), 5}, {FName(Health), 1}};
	TestEqual(TEXT("nothing renamed in a record on current names"), FCataclysmAffixRenames::RenameIn(Record), 0);
	TArray<FName> Keys;
	Record->LearnedAffixTiers.GenerateKeyArray(Keys);
	TestEqual(TEXT("the learned map keeps its order"), Joined(Keys),
			  FString::Printf(TEXT("%s, %s, %s"), Mana, NewAffix, Health));

	FCataclysmLootFilterPreferences Preferences;
	FCataclysmLootFilter Filter;
	FCataclysmLootFilterRule Rule;
	Rule.Affixes = {FName(Mana), FName(NewAffix), FName(Health)};
	Filter.Rules.Add(Rule);
	Preferences.Filters.Add(Filter);
	TestEqual(TEXT("nothing renamed in a loot filter file on current names"),
			  FCataclysmAffixRenames::RenameInStruct(FCataclysmLootFilterPreferences::StaticStruct(), &Preferences), 0);
	TestEqual(TEXT("the rule keeps its order"), Joined(Preferences.Filters[0].Rules[0].Affixes),
			  FString::Printf(TEXT("%s, %s, %s"), Mana, NewAffix, Health));

	// CONTROL: the same walk does rename, so the zeroes above are not a walk that does nothing.
	Record->WornGear[0].Item.Affixes[0].Affix = FName(OldAffix);
	TestEqual(TEXT("CONTROL: one old name is renamed and counted"), FCataclysmAffixRenames::RenameIn(Record), 1);
	return true;
}

/**
 * The sweep (plan sections 11.4 and 11.5). Every field that stores affix row names, and every field that stores items,
 * found by reflection at run time rather than listed by name, so a field added later is covered or reported.
 */
namespace CataclysmAffixNameSweep
{
	using namespace CataclysmAffixRenameTest;

	/** The fields a door reads: `SaveGame` ones for a save record (`FCataclysmSaveStorage::ToJson`), every one for the
	 *  loot filter file. */
	struct FScope
	{
		EPropertyFlags Flags = CPF_None;
		bool Reads(const FProperty* Property) const
		{
			return Flags == CPF_None || Property->HasAnyPropertyFlags(Flags);
		}
	};

	bool IsItemLike(const UStruct* Struct)
	{
		return Struct == FCataclysmItem::StaticStruct() || Struct == FCataclysmRolledAffix::StaticStruct()
			|| Struct == FCataclysmRolledEnchantment::StaticStruct();
	}

	/** A name, or an array, set or map holding names. */
	bool HoldsNames(const FProperty* Property)
	{
		if (CastField<FNameProperty>(Property))
		{
			return true;
		}
		if (const FArrayProperty* Array = CastField<FArrayProperty>(Property))
		{
			return CastField<FNameProperty>(Array->Inner) != nullptr;
		}
		if (const FSetProperty* Set = CastField<FSetProperty>(Property))
		{
			return CastField<FNameProperty>(Set->ElementProp) != nullptr;
		}
		if (const FMapProperty* Map = CastField<FMapProperty>(Property))
		{
			return CastField<FNameProperty>(Map->KeyProp) || CastField<FNameProperty>(Map->ValueProp);
		}
		return false;
	}

	/** A name field named for affixes, in a shape the sweep can fill: a name, a list of names, or a map from name to
	 *  tier. Any other shape named for affixes is reported by `Visit`. */
	bool IsAffixNameField(const FProperty* Property)
	{
		if (!HoldsNames(Property) || !Property->GetName().Contains(TEXT("Affix")))
		{
			return false;
		}
		if (const FMapProperty* Map = CastField<FMapProperty>(Property))
		{
			return CastField<FNameProperty>(Map->KeyProp) && CastField<FIntProperty>(Map->ValueProp);
		}
		return !CastField<FSetProperty>(Property);
	}

	/** The struct a `TOptional` holds, or null. Matched by its field class's name, so this file needs nothing exported
	 *  from the optional property beyond its header's inline layout. */
	const UStruct* OptionalStruct(const FProperty* Property)
	{
		if (Property->GetClass()->GetName() != TEXT("OptionalProperty"))
		{
			return nullptr;
		}
		const FStructProperty* Value = CastField<FStructProperty>(
			static_cast<const FOptionalProperty*>(Property)->GetValueProperty());
		return Value ? Value->Struct : nullptr;
	}

	/**
	 * The static half: every field below `Struct` the door reads. `bWalkReaches` stays true through struct fields and
	 * arrays of structs, which is what both rename walks enter; it is false below a set, a map, a `TOptional` or an
	 * object pointer. An item, a rolled affix or a rolled enchantment there, or a field of affix names there or in a
	 * shape the walk does not rename, is an error.
	 */
	void Visit(const UStruct* Struct, const FString& Path, bool bWalkReaches, const FScope& Scope,
			   TArray<const UStruct*>& Visiting, TArray<FString>& OutErrors)
	{
		if (IsItemLike(Struct))
		{
			if (!bWalkReaches)
			{
				OutErrors.Add(FString::Printf(TEXT("%s holds %s inside a container the rename walks do not enter (a "
												   "set, a map, a TOptional or an object pointer)"),
											  *Path, *Struct->GetName()));
			}
			return;
		}
		if (Visiting.Contains(Struct))
		{
			return;
		}
		Visiting.Push(Struct);
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			const FProperty* Property = *It;
			if (!Scope.Reads(Property))
			{
				continue;
			}
			const FString Here = Path + TEXT(".") + Property->GetName();
			if (HoldsNames(Property))
			{
				if (Property->GetName().Contains(TEXT("Affix")) && (!bWalkReaches || !IsAffixNameField(Property)))
				{
					OutErrors.Add(FString::Printf(TEXT("%s holds affix row names in a place or a shape the rename walk "
													   "does not rename: add it to the walk or rename the field"),
												  *Here));
				}
				continue;
			}
			if (const FStructProperty* Inner = CastField<FStructProperty>(Property))
			{
				Visit(Inner->Struct, Here, bWalkReaches, Scope, Visiting, OutErrors);
			}
			else if (const FArrayProperty* Array = CastField<FArrayProperty>(Property))
			{
				if (const FStructProperty* Element = CastField<FStructProperty>(Array->Inner))
				{
					Visit(Element->Struct, Here + TEXT("[]"), bWalkReaches, Scope, Visiting, OutErrors);
				}
			}
			else if (const FSetProperty* Set = CastField<FSetProperty>(Property))
			{
				if (const FStructProperty* Element = CastField<FStructProperty>(Set->ElementProp))
				{
					Visit(Element->Struct, Here + TEXT("{}"), false, Scope, Visiting, OutErrors);
				}
			}
			else if (const FMapProperty* Map = CastField<FMapProperty>(Property))
			{
				for (const FProperty* Side : {Map->KeyProp, Map->ValueProp})
				{
					if (const FStructProperty* Element = CastField<FStructProperty>(Side))
					{
						Visit(Element->Struct, Here + TEXT("{}"), false, Scope, Visiting, OutErrors);
					}
				}
			}
			else if (const FObjectPropertyBase* Object = CastField<FObjectPropertyBase>(Property))
			{
				Visit(Object->PropertyClass, Here + TEXT("->"), false, Scope, Visiting, OutErrors);
			}
			else if (const UStruct* Optional = OptionalStruct(Property))
			{
				Visit(Optional, Here + TEXT("?"), false, Scope, Visiting, OutErrors);
			}
		}
		Visiting.Pop();
	}

	/** Whether anything below `Struct`, through struct fields and arrays of structs, is something the sweep fills. */
	bool Wants(const UStruct* Struct, const FScope& Scope, TArray<const UStruct*>& Visiting)
	{
		if (IsItemLike(Struct))
		{
			return true;
		}
		if (Visiting.Contains(Struct))
		{
			return false;
		}
		Visiting.Push(Struct);
		bool bWants = false;
		for (TFieldIterator<FProperty> It(Struct); It && !bWants; ++It)
		{
			if (!Scope.Reads(*It))
			{
				continue;
			}
			if (IsAffixNameField(*It))
			{
				bWants = true;
			}
			else if (const FStructProperty* Inner = CastField<FStructProperty>(*It))
			{
				bWants = Wants(Inner->Struct, Scope, Visiting);
			}
			else if (const FArrayProperty* Array = CastField<FArrayProperty>(*It))
			{
				const FStructProperty* Element = CastField<FStructProperty>(Array->Inner);
				bWants = Element && Wants(Element->Struct, Scope, Visiting);
			}
		}
		Visiting.Pop();
		return bWants;
	}

	/** One place filled with old names, and what reading it back found. */
	struct FPlace
	{
		bool bItem = false;
		int32 Renamed = 0;
		int32 NotRenamed = 0;
	};

	/**
	 * The behaviour half, writing: put the old names into every place below `Struct` the walk reaches. An item gets one
	 * rolled affix and one rolled enchantment under their old names; a field of affix names gets the old affix name.
	 * An array of structs gets one element, and only when something below it is filled.
	 */
	void Fill(const UStruct* Struct, void* Memory, const FString& Path, const FScope& Scope,
			  TMap<FString, FPlace>& Places)
	{
		if (Struct == FCataclysmItem::StaticStruct())
		{
			*static_cast<FCataclysmItem*>(Memory) = Carrying(OldAffix, OldEnchantment);
			Places.FindOrAdd(Path).bItem = true;
			return;
		}
		if (Struct == FCataclysmRolledAffix::StaticStruct())
		{
			static_cast<FCataclysmRolledAffix*>(Memory)->Affix = FName(OldAffix);
			Places.FindOrAdd(Path);
			return;
		}
		if (Struct == FCataclysmRolledEnchantment::StaticStruct())
		{
			static_cast<FCataclysmRolledEnchantment*>(Memory)->Positive = FName(OldEnchantment);
			Places.FindOrAdd(Path);
			return;
		}
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			const FProperty* Property = *It;
			if (!Scope.Reads(Property))
			{
				continue;
			}
			const FString Here = Path + TEXT(".") + Property->GetName();
			if (IsAffixNameField(Property))
			{
				if (const FMapProperty* Map = CastField<FMapProperty>(Property))
				{
					Map->ContainerPtrToValuePtr<TMap<FName, int32>>(Memory)->Add(FName(OldAffix), 3);
				}
				else if (const FArrayProperty* Array = CastField<FArrayProperty>(Property))
				{
					Array->ContainerPtrToValuePtr<TArray<FName>>(Memory)->Add(FName(OldAffix));
				}
				else
				{
					*CastField<FNameProperty>(Property)->ContainerPtrToValuePtr<FName>(Memory) = FName(OldAffix);
				}
				Places.FindOrAdd(Here);
				continue;
			}
			TArray<const UStruct*> Visiting;
			if (const FStructProperty* Inner = CastField<FStructProperty>(Property))
			{
				if (Wants(Inner->Struct, Scope, Visiting))
				{
					Fill(Inner->Struct, Inner->ContainerPtrToValuePtr<void>(Memory), Here, Scope, Places);
				}
			}
			else if (const FArrayProperty* Array = CastField<FArrayProperty>(Property))
			{
				const FStructProperty* Element = CastField<FStructProperty>(Array->Inner);
				if (Element && Wants(Element->Struct, Scope, Visiting))
				{
					FScriptArrayHelper Helper(Array, Array->ContainerPtrToValuePtr<void>(Memory));
					const int32 Added = Helper.AddValue();
					Fill(Element->Struct, Helper.GetRawPtr(Added), Here + TEXT("[]"), Scope, Places);
				}
			}
		}
	}

	/** The behaviour half, reading: count, for every place `Fill` filled, the values that now hold the new names and
	 *  the values that still hold an old one. A value holding neither is one `Fill` did not put there (a default
	 *  element of a list, a built-in loot filter) and is not counted. */
	void Check(const UStruct* Struct, const void* Memory, const FString& Path, const FScope& Scope,
			   TMap<FString, FPlace>& Places)
	{
		auto Count = [&Places](const FString& Where, bool bNew, bool bOld)
		{
			if (FPlace* Place = Places.Find(Where))
			{
				Place->NotRenamed += bOld ? 1 : 0;
				Place->Renamed += bNew && !bOld ? 1 : 0;
			}
		};
		if (Struct == FCataclysmItem::StaticStruct())
		{
			const FCataclysmItem& Item = *static_cast<const FCataclysmItem*>(Memory);
			const bool bOld = Item.Affixes.ContainsByPredicate([](const FCataclysmRolledAffix& Each)
			{
				return Each.Affix == FName(OldAffix);
			}) || Item.Enchantments.ContainsByPredicate([](const FCataclysmRolledEnchantment& Each)
			{
				return Each.Positive == FName(OldEnchantment);
			});
			Count(Path,
				  Item.Affixes.Num() == 1 && Item.Affixes[0].Affix == FName(NewAffix) && Item.Enchantments.Num() == 1
					  && Item.Enchantments[0].Positive == FName(NewEnchantment),
				  bOld);
			return;
		}
		if (Struct == FCataclysmRolledAffix::StaticStruct())
		{
			const FName Affix = static_cast<const FCataclysmRolledAffix*>(Memory)->Affix;
			Count(Path, Affix == FName(NewAffix), Affix == FName(OldAffix));
			return;
		}
		if (Struct == FCataclysmRolledEnchantment::StaticStruct())
		{
			const FName Positive = static_cast<const FCataclysmRolledEnchantment*>(Memory)->Positive;
			Count(Path, Positive == FName(NewEnchantment), Positive == FName(OldEnchantment));
			return;
		}
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			const FProperty* Property = *It;
			if (!Scope.Reads(Property))
			{
				continue;
			}
			const FString Here = Path + TEXT(".") + Property->GetName();
			if (IsAffixNameField(Property))
			{
				if (const FMapProperty* Map = CastField<FMapProperty>(Property))
				{
					const TMap<FName, int32>& Tiers = *Map->ContainerPtrToValuePtr<TMap<FName, int32>>(Memory);
					Count(Here, Tiers.FindRef(FName(NewAffix)) == 3, Tiers.Contains(FName(OldAffix)));
				}
				else if (const FArrayProperty* Array = CastField<FArrayProperty>(Property))
				{
					const TArray<FName>& Names = *Array->ContainerPtrToValuePtr<TArray<FName>>(Memory);
					Count(Here, Names.Contains(FName(NewAffix)), Names.Contains(FName(OldAffix)));
				}
				else
				{
					const FName Name = *CastField<FNameProperty>(Property)->ContainerPtrToValuePtr<FName>(Memory);
					Count(Here, Name == FName(NewAffix), Name == FName(OldAffix));
				}
				continue;
			}
			if (const FStructProperty* Inner = CastField<FStructProperty>(Property))
			{
				Check(Inner->Struct, Inner->ContainerPtrToValuePtr<void>(Memory), Here, Scope, Places);
			}
			else if (const FArrayProperty* Array = CastField<FArrayProperty>(Property))
			{
				if (const FStructProperty* Element = CastField<FStructProperty>(Array->Inner))
				{
					FScriptArrayHelper Helper(Array, Array->ContainerPtrToValuePtr<void>(Memory));
					for (int32 Index = 0; Index < Helper.Num(); ++Index)
					{
						Check(Element->Struct, Helper.GetRawPtr(Index), Here + TEXT("[]"), Scope, Places);
					}
				}
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAffixNameFieldSweepTest,
	"Cataclysm.AffixAliases.EveryFieldHoldingAffixNamesIsReachedByTheRenameWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * EVERY STORED AFFIX NAME AND EVERY STORED ITEM IS RENAMED WHEN A ROW IS. Plan sections 11.4 and 11.5, 2026-12-17.
 *
 * For every save record class and for the loot filter file, both halves:
 * - STATIC: fails on a field of affix names in a place or a shape the walk does not rename, and on an item, a rolled
 *   affix or a rolled enchantment reachable only through a set, a map, a `TOptional` or an object pointer.
 * - BEHAVIOUR: fills every place the walk reaches with the old names, found at run time and not listed here, writes it
 *   out and reads it back through its door (`FCataclysmSaveStorage` for a record, `UCataclysmLootFilterStore` for the
 *   loot filter file), and fails on any place that came back holding an old name or came back empty. So a place counts
 *   as reached because its door renamed it, not because a list says the walk should.
 *
 * The line it prints names every place it filled and read back renamed, by record path, so a branch that adds a field
 * holding items (the merchant's stock and buy-back) can read its fields named there.
 */
bool FCataclysmAffixNameFieldSweepTest::RunTest(const FString&)
{
	using namespace CataclysmAffixNameSweep;

	TArray<FString> Errors;
	TMap<FString, FPlace> Places;
	int32 Records = 0;

	const FScope RecordScope{CPF_SaveGame};
	for (TObjectIterator<UClass> It; It; ++It)
	{
		if (!It->IsChildOf(UCataclysmSaveRecord::StaticClass()) || It->HasAnyClassFlags(CLASS_Abstract))
		{
			continue;
		}
		++Records;
		const FString Path = It->GetName();
		TArray<const UStruct*> Visiting;
		Visit(*It, Path, true, RecordScope, Visiting, Errors);

		UCataclysmSaveRecord* Written = NewObject<UCataclysmSaveRecord>(GetTransientPackage(), *It);
		Written->SchemaVersion = Written->CurrentSchemaVersion();
		Fill(*It, Written, Path, RecordScope, Places);
		FString Json;
		FString Error;
		if (!FCataclysmSaveStorage::ToJson(Written, Json, Error))
		{
			Errors.Add(FString::Printf(TEXT("%s would not write out: %s"), *Path, *Error));
			continue;
		}
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		FString Message;
		const UCataclysmSaveRecord* Read = FCataclysmSaveStorage::FromJson(Json, *It, nullptr, Result, Message);
		if (!Read)
		{
			Errors.Add(FString::Printf(TEXT("%s would not read back: %s"), *Path, *Message));
			continue;
		}
		Check(*It, Read, Path, RecordScope, Places);
	}

	{
		const FScope FileScope{CPF_None};
		const FString Path = TEXT("LootFilterPreferences");
		TArray<const UStruct*> Visiting;
		Visit(FCataclysmLootFilterPreferences::StaticStruct(), Path, true, FileScope, Visiting, Errors);

		FCataclysmLootFilterPreferences Written = UCataclysmLootFilterStore::NewPlayer();
		Fill(FCataclysmLootFilterPreferences::StaticStruct(), &Written, Path, FileScope, Places);
		FCataclysmLootFilterPreferences Read;
		if (UCataclysmLootFilterStore::FromJson(UCataclysmLootFilterStore::ToJson(Written), Read))
		{
			Check(FCataclysmLootFilterPreferences::StaticStruct(), &Read, Path, FileScope, Places);
		}
		else
		{
			Errors.Add(TEXT("the loot filter file would not read back"));
		}
	}

	TArray<FString> NameFields;
	TArray<FString> Items;
	for (const TPair<FString, FPlace>& Place : Places)
	{
		if (Place.Value.NotRenamed > 0 || Place.Value.Renamed == 0)
		{
			Errors.Add(FString::Printf(TEXT("%s came back through its door %s: add it to the rename walk"),
									   *Place.Key,
									   Place.Value.NotRenamed > 0 ? TEXT("still holding an old name")
																   : TEXT("holding nothing it was given")));
			continue;
		}
		(Place.Value.bItem ? Items : NameFields).Add(Place.Key);
	}
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}

	// CONTROLS: the sweep read the records, and filled and read back renamed the four places plan 11.3 names. A sweep
	// that filled nothing would pass every check above.
	TestTrue(TEXT("CONTROL: save record classes were read"), Records > 0);
	for (const TCHAR* Known : {TEXT("CataclysmAccountSave.LearnedAffixTiers"),
							   TEXT("CataclysmCharacterSave.LearnedAffixTiers"),
							   TEXT("LootFilterPreferences.Filters[].Rules[].Affixes")})
	{
		TestTrue(FString::Printf(TEXT("CONTROL: %s is filled and read back renamed"), Known), NameFields.Contains(Known));
	}
	TestTrue(TEXT("CONTROL: a worn item is filled and read back renamed"),
			 Items.Contains(TEXT("CataclysmCharacterSave.WornGear[].Item")));

	NameFields.Sort();
	Items.Sort();
	AddInfo(FString::Printf(TEXT("AFFIX NAME FIELDS: %d records read; affix name fields renamed through their door (%d): "
								 "%s; items renamed through their door, affix and enchantment (%d): %s"),
							Records, NameFields.Num(), *FString::Join(NameFields, TEXT(", ")), Items.Num(),
							*FString::Join(Items, TEXT(", "))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAffixAliasFindsTheFervourRowTest,
	"Cataclysm.AffixAliases.AnOldSavedItemFindsTheFervourRowAndItsLineReadsFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE CHECK AGAINST THE REAL TABLE, after the workbook rename of 2026-12-18. A necklace saved with the flat affix's old
 * row name finds nothing in the affix table as it stands, so its line is empty; read back through the save door it
 * carries the new name, the table has that row, and the line the tool tip prints says Fervour and not "class resource".
 */
bool FCataclysmAffixAliasFindsTheFervourRowTest::RunTest(const FString&)
{
	using namespace CataclysmAffixRenameTest;

	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	if (!TestNotNull(TEXT("the item base table loads"), Bases) || !TestNotNull(TEXT("the affix table loads"), Affixes))
	{
		return false;
	}
	TestNull(TEXT("the old row name is not a row of the affix table"),
			 Affixes->FindRow<FCataclysmAffixRow>(FName(OldAffix), TEXT("OldAffix"), false));
	if (!TestNotNull(TEXT("the new row name is a row of the affix table"),
					 Affixes->FindRow<FCataclysmAffixRow>(FName(NewAffix), TEXT("NewAffix"), false)))
	{
		return false;
	}

	FCataclysmItem Saved = Carrying(OldAffix);
	Saved.Base = FName(TEXT("Necklace_Amulet"));
	// WHY THE SAVE DOOR MATTERS: without it the old name finds nothing, and the line is empty.
	TestEqual(TEXT("CONTROL: the old row name, not read through the save door, prints nothing"),
			  UCataclysmItemTooltip::AffixLine(Saved.Affixes[0], Saved, Bases, Affixes), FString());

	UCataclysmCharacterSave* Written = NewObject<UCataclysmCharacterSave>();
	FCataclysmWornItem Worn;
	Worn.Slot = ECataclysmGearSlot::Necklace;
	Worn.Item = Saved;
	Written->WornGear.Add(Worn);
	const UCataclysmCharacterSave* Read = RoundTrip(*this, Written);
	if (!Read || !TestEqual(TEXT("the necklace is read back"), Read->WornGear.Num(), 1)
		|| !TestEqual(TEXT("with its one affix"), Read->WornGear[0].Item.Affixes.Num(), 1))
	{
		return false;
	}
	const FCataclysmItem& Loaded = Read->WornGear[0].Item;
	TestEqual(TEXT("the affix carries the new row name"), Loaded.Affixes[0].Affix, FName(NewAffix));
	const FString Line = UCataclysmItemTooltip::AffixLine(Loaded.Affixes[0], Loaded, Bases, Affixes);
	TestTrue(FString::Printf(TEXT("the line says Fervour: \"%s\""), *Line), Line.Contains(TEXT("Fervour")));
	TestFalse(FString::Printf(TEXT("the line does not say class resource: \"%s\""), *Line),
			  Line.Contains(TEXT("class resource"), ESearchCase::IgnoreCase));
	AddInfo(FString::Printf(TEXT("AN OLD SAVED NECKLACE READS: %s"), *Line));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
