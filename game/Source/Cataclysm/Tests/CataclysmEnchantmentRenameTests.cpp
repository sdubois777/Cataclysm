// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

// For the leech row's alias test (#1618): the enchantment row and the loaded table.
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmItemTooltip.h"
#include "Items/CataclysmEnchantmentRenames.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmLootFilterPreferences.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

/**
 * The enchantment name alias. Issue #1799, the owner's decision of 2026-09-30.
 */
namespace CataclysmEnchantmentRenameTest
{
	/** A renamed row from the "critical hits" pass, and the row it means now. */
	const TCHAR* OldPositive = TEXT("Positive_Critical_hits_restore_2_4_of_your_maximum_HP");
	const TCHAR* NewPositive = TEXT("Positive_Critical_strikes_restore_2_4_of_your_maximum_H");
	const TCHAR* OldNegative = TEXT("Negative_Critical_hits_drain_3_6_of_your_current_HP");
	const TCHAR* NewNegative = TEXT("Negative_Critical_strikes_drain_3_6_of_your_current_HP");

	/** An item carrying one enchantment pair. */
	FCataclysmItem Carrying(const TCHAR* Positive, const TCHAR* Negative)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = FName(Positive);
		Rolled.Negative = FName(Negative);
		Rolled.PositiveRoll = 0.25f;
		Item.Enchantments.Add(Rolled);
		Item.EnchantmentCount = 1;
		return Item;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSavedOldEnchantmentNameTest,
	"Cataclysm.SaveStorage.AnItemSavedUnderAnOldEnchantmentNameLoadsUnderItsNewRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character record whose worn helm carries two enchantments under their
 * names from before the "critical strikes" rename is written out and read back,
 * and the helm comes back carrying the current names, with its roll untouched.
 * Issue #1799.
 *
 * THROUGH THE WHOLE ROUND TRIP, `ToJson` then `FromJson`, rather than calling
 * the rename directly, because what matters is that the one door every record
 * comes in by applies it. A second helm carrying current names is the control:
 * nothing moves it.
 */
bool FCataclysmSavedOldEnchantmentNameTest::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentRenameTest;

	UCataclysmCharacterSave* Written = NewObject<UCataclysmCharacterSave>();
	Written->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
	FCataclysmWornItem Old;
	Old.Slot = ECataclysmGearSlot::Head;
	Old.Item = Carrying(OldPositive, OldNegative);
	FCataclysmWornItem Current;
	Current.Slot = ECataclysmGearSlot::Chest;
	Current.Item = Carrying(NewPositive, NewNegative);
	Written->WornGear = {Old, Current};

	FString Json;
	FString Error;
	if (!TestTrue(FString::Printf(TEXT("the record writes out: %s"), *Error),
				  FCataclysmSaveStorage::ToJson(Written, Json, Error)))
	{
		return false;
	}
	TestTrue(TEXT("the written text still holds the old name"), Json.Contains(OldPositive));

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmCharacterSave* Read = Cast<UCataclysmCharacterSave>(
		FCataclysmSaveStorage::FromJson(Json, UCataclysmCharacterSave::StaticClass(),
										nullptr, Result, Message));
	if (!TestNotNull(FString::Printf(TEXT("the record reads back: %s"), *Message), Read)
		|| !TestEqual(TEXT("two worn items"), Read->WornGear.Num(), 2)
		|| !TestEqual(TEXT("one enchantment on the old helm"),
					  Read->WornGear[0].Item.Enchantments.Num(), 1))
	{
		return false;
	}
	const FCataclysmRolledEnchantment& Loaded = Read->WornGear[0].Item.Enchantments[0];
	TestEqual(TEXT("the old positive name loads as its current row"),
			  Loaded.Positive, FName(NewPositive));
	TestEqual(TEXT("and the old negative name too"), Loaded.Negative, FName(NewNegative));
	TestEqual(TEXT("the roll is carried as it was"), Loaded.PositiveRoll, 0.25f, 0.0001f);
	TestEqual(TEXT("a helm already on current names is left as it was"),
			  Read->WornGear[1].Item.Enchantments[0].Positive, FName(NewPositive));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentRenameWalkTest,
	"Cataclysm.SaveStorage.TheRenameWalkChangesOnlyRenamedNamesAndCountsThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The walk over a bare item: a renamed name moves and is counted, a current
 * name and an unknown one stay as they are, and a second walk finds nothing
 * left to move. Issue #1799.
 */
bool FCataclysmEnchantmentRenameWalkTest::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentRenameTest;

	FCataclysmItem Item = Carrying(OldPositive, TEXT("Negative_A_name_no_row_ever_had"));
	Item.Enchantments.Add(Carrying(NewPositive, NewNegative).Enchantments[0]);

	TestEqual(TEXT("one renamed name moves"),
			  FCataclysmEnchantmentRenames::RenameInStruct(FCataclysmItem::StaticStruct(), &Item), 1);
	TestEqual(TEXT("to its current row"), Item.Enchantments[0].Positive, FName(NewPositive));
	TestEqual(TEXT("an unknown name is left as it was"),
			  Item.Enchantments[0].Negative, FName(TEXT("Negative_A_name_no_row_ever_had")));
	TestEqual(TEXT("current names are left as they were"),
			  Item.Enchantments[1].Negative, FName(NewNegative));
	TestEqual(TEXT("and a second walk finds nothing to move"),
			  FCataclysmEnchantmentRenames::RenameInStruct(FCataclysmItem::StaticStruct(), &Item), 0);
	return true;
}

// THE LEECH ROW'S REWORD, 2026-10-28 (#1618): "50% less tick rate for your leech
// effects" became the owner's "Your leech pays out 50% more slowly", which
// renamed its row. The two tests above check the alias on the "critical
// strikes" pair only, and the Python checks read the table's text; this one
// carries the leech row's old name through a save, and asks the table the game
// compiled whether every old name means a current row.
namespace CataclysmEnchantmentAliasTest
{
	const TCHAR* OldLeech = TEXT("Negative_50_less_tick_rate_for_your_leech_effects");
	const TCHAR* NewLeech = TEXT("Negative_Your_leech_pays_out_50_more_slowly");

	/** Loads a generated enchantment table, as the roll tests do, so the real rows are read. */
	UDataTable* LoadEnchantmentCsv(const TCHAR* FileName)
	{
		FString Contents;
		const FString Path = FPaths::ProjectDir() / TEXT("Data") / FileName;
		if (!FFileHelper::LoadFileToString(Contents, *Path))
		{
			return nullptr;
		}
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FCataclysmEnchantmentRow::StaticStruct();
		if (Table->CreateTableFromCSVString(Contents).Num() > 0)
		{
			return nullptr;
		}
		return Table;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryEnchantmentAliasResolvesTest,
	"Cataclysm.EnchantmentAliases.AHelmSavedUnderTheLeechRowsOldNameLoadsAsItsNewRowAndEveryOldNameMeansACurrentRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character record whose worn helm carries the leech row under its name from
 * before #1618 is written out and read back, and the helm comes back carrying
 * the row's current name. A second helm already on the current name is the
 * control, read first: nothing moves it.
 *
 * THEN EVERY PAIR IN `Aliases()`, the table the save loader applies: its target
 * is a row of the generated table of its kind, its old name is not, and the
 * target is not itself an old name, so one step reaches a row.
 */
bool FCataclysmEveryEnchantmentAliasResolvesTest::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentAliasTest;

	const UDataTable* Positive = LoadEnchantmentCsv(TEXT("EnchantmentsPositive.csv"));
	const UDataTable* Negative = LoadEnchantmentCsv(TEXT("EnchantmentsNegative.csv"));
	if (!TestNotNull(TEXT("set-up: EnchantmentsPositive.csv can be read"), Positive)
		|| !TestNotNull(TEXT("set-up: EnchantmentsNegative.csv can be read"), Negative)
		|| !TestTrue(TEXT("set-up: the leech row's current name is a row of EnchantmentsNegative.csv"),
					 Negative->GetRowMap().Contains(FName(NewLeech)))
		|| !TestFalse(TEXT("set-up: its old name is not"), Negative->GetRowMap().Contains(FName(OldLeech))))
	{
		return false;
	}

	UCataclysmCharacterSave* Written = NewObject<UCataclysmCharacterSave>();
	Written->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
	FCataclysmWornItem Old;
	Old.Slot = ECataclysmGearSlot::Head;
	Old.Item = CataclysmEnchantmentRenameTest::Carrying(CataclysmEnchantmentRenameTest::NewPositive, OldLeech);
	FCataclysmWornItem Current;
	Current.Slot = ECataclysmGearSlot::Chest;
	Current.Item = CataclysmEnchantmentRenameTest::Carrying(CataclysmEnchantmentRenameTest::NewPositive, NewLeech);
	Written->WornGear = {Old, Current};

	FString Json;
	FString Error;
	if (!TestTrue(FString::Printf(TEXT("set-up: the record writes out: %s"), *Error),
				  FCataclysmSaveStorage::ToJson(Written, Json, Error))
		|| !TestTrue(TEXT("set-up: the written text holds the leech row's old name"), Json.Contains(OldLeech)))
	{
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmCharacterSave* Read = Cast<UCataclysmCharacterSave>(
		FCataclysmSaveStorage::FromJson(Json, UCataclysmCharacterSave::StaticClass(),
										nullptr, Result, Message));
	if (!TestNotNull(FString::Printf(TEXT("set-up: the record reads back: %s"), *Message), Read)
		|| !TestEqual(TEXT("set-up: two worn items"), Read->WornGear.Num(), 2)
		|| !TestEqual(TEXT("set-up: one enchantment on the old helm"), Read->WornGear[0].Item.Enchantments.Num(), 1)
		|| !TestEqual(TEXT("set-up: one enchantment on the control's helm"),
					  Read->WornGear[1].Item.Enchantments.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("control: a helm already on the leech row's current name is left as it was"),
			  Read->WornGear[1].Item.Enchantments[0].Negative, FName(NewLeech));
	TestEqual(TEXT("the leech row's old name loads as its current row"),
			  Read->WornGear[0].Item.Enchantments[0].Negative, FName(NewLeech));
	TestEqual(TEXT("and the benefit beside it, a current name, is left as it was"),
			  Read->WornGear[0].Item.Enchantments[0].Positive, FName(CataclysmEnchantmentRenameTest::NewPositive));

	const TMap<FName, FName>& Aliases = FCataclysmEnchantmentRenames::Aliases();
	if (!TestTrue(TEXT("set-up: the alias table holds pairs"), Aliases.Num() > 0))
	{
		return false;
	}
	TArray<FString> NotARow;
	TArray<FString> StillARow;
	TArray<FString> AChain;
	for (const TPair<FName, FName>& Pair : Aliases)
	{
		const UDataTable* Table = Pair.Value.ToString().StartsWith(TEXT("Positive_")) ? Positive : Negative;
		if (!Table->GetRowMap().Contains(Pair.Value))
		{
			NotARow.Add(Pair.Key.ToString());
		}
		if (Positive->GetRowMap().Contains(Pair.Key) || Negative->GetRowMap().Contains(Pair.Key))
		{
			StillARow.Add(Pair.Key.ToString());
		}
		if (Aliases.Contains(Pair.Value))
		{
			AChain.Add(Pair.Key.ToString());
		}
	}
	TestTrue(FString::Printf(TEXT("every old name's target is a row of its kind's table; not: %s"),
							 *FString::Join(NotARow, TEXT(", "))),
			 NotARow.Num() == 0);
	TestTrue(FString::Printf(TEXT("no old name is still a current row; these are: %s"),
							 *FString::Join(StillARow, TEXT(", "))),
			 StillARow.Num() == 0);
	TestTrue(FString::Printf(TEXT("no target is itself an old name, so one step reaches a row; chains: %s"),
							 *FString::Join(AChain, TEXT(", "))),
			 AChain.Num() == 0);
	return true;
}

// ---------------------------------------------------------------------------
// The learned enchantments: a list of row names, renamed at the same door
// ---------------------------------------------------------------------------

/**
 * LEARNED ENCHANTMENTS ARE STORED BY THEIR BENEFIT ROW'S NAME, so a renamed row a player had learned must be renamed in
 * the record too, or the Learned tab lists it as not learned. Found on 2026-12-18 for the Fervour rewords, the first
 * rename since learning landed (#3408); accepted by the coordinating session the same day. These use rows renamed on
 * 2026-12-16 (the Heavy cooldown rows), which are in the alias table today.
 */
namespace CataclysmLearnedEnchantmentRenameTest
{
	const TCHAR* OldBlocking = TEXT("Positive_Blocking_an_attack_has_a_20_40_chance_to_reset");
	const TCHAR* NewBlocking = TEXT("Positive_Blocking_an_attack_grants_your_heavy_attack_20");
	const TCHAR* OldStaggered = TEXT("Positive_Hitting_a_staggered_enemy_resets_your_heavy_atta");
	const TCHAR* NewStaggered = TEXT("Positive_Your_heavy_attack_deals_25_more_damage_to_stagg");
	const TCHAR* OldCharges = TEXT("Positive_Your_heavy_attack_has_1_2_additional_charges");
	const TCHAR* NewCharges = TEXT("Positive_Your_heavy_attack_has_10_20_increased_attack_s");
	const TCHAR* NeverRenamed = TEXT("Positive_Bleed_you_apply_lasts_50_100_longer");

	/** The names as one line, for a message that shows what came back. */
	FString Listed(const TArray<FName>& Names)
	{
		TArray<FString> Each;
		for (const FName Name : Names)
		{
			Each.Add(Name.ToString());
		}
		return FString::Join(Each, TEXT(", "));
	}

	/** Write a record with `ToJson` and read it back with `FromJson`, the door every record comes in by. */
	template <typename TRecord>
	const TRecord* RoundTrip(FAutomationTestBase& Test, TRecord* Written, const TCHAR* MustHold)
	{
		FString Json;
		FString Error;
		if (!Test.TestTrue(FString::Printf(TEXT("the record writes out: %s"), *Error),
						   FCataclysmSaveStorage::ToJson(Written, Json, Error)))
		{
			return nullptr;
		}
		Test.TestTrue(TEXT("CONTROL: the written text holds the old name"), Json.Contains(MustHold));
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		FString Message;
		const TRecord* Read = Cast<TRecord>(
			FCataclysmSaveStorage::FromJson(Json, TRecord::StaticClass(), nullptr, Result, Message));
		Test.TestNotNull(FString::Printf(TEXT("the record reads back: %s"), *Message), Read);
		return Read;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAccountLearnedOldNameTest,
	"Cataclysm.EnchantmentAliases.AnAccountsLearnedEnchantmentsSavedUnderOldNamesLoadUnderTheirNewRowsOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An account record whose learned enchantments hold one row's old name, and another row under both its old and its new
 * name (a player who learned it before and after the rename), is written and read back. It comes back holding each new
 * name once, sorted by its text as the game writes the list.
 */
bool FCataclysmAccountLearnedOldNameTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentRenameTest;

	UCataclysmAccountSave* Written = NewObject<UCataclysmAccountSave>();
	Written->SchemaVersion = UCataclysmAccountSave::SchemaVersionNow;
	Written->LearnedEnchantments = {FName(OldBlocking), FName(OldStaggered), FName(NewStaggered)};

	const UCataclysmAccountSave* Read = RoundTrip(*this, Written, OldBlocking);
	if (Read == nullptr)
	{
		return false;
	}
	const TArray<FName> Expected = {FName(NewBlocking), FName(NewStaggered)};
	TestTrue(FString::Printf(TEXT("the account's learned enchantments read back as [%s]; they are [%s]"),
							 *Listed(Expected), *Listed(Read->LearnedEnchantments)),
			 Read->LearnedEnchantments == Expected);
	AddInfo(FString::Printf(TEXT("ACCOUNT LEARNED: [%s] -> [%s]"),
							*Listed(Written->LearnedEnchantments), *Listed(Read->LearnedEnchantments)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCharacterLearnedOldNameTest,
	"Cataclysm.EnchantmentAliases.ASoloSelfFoundCharactersLearnedEnchantmentsSavedUnderOldNamesLoadUnderTheirNewRowsOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same for a Solo Self-Found character's own record. One old name, the same row's new name, and a row never renamed,
 * which is the control: it is still there.
 */
bool FCataclysmCharacterLearnedOldNameTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentRenameTest;

	UCataclysmCharacterSave* Written = NewObject<UCataclysmCharacterSave>();
	Written->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
	Written->LearnedEnchantments = {FName(NeverRenamed), FName(NewCharges), FName(OldCharges)};

	const UCataclysmCharacterSave* Read = RoundTrip(*this, Written, OldCharges);
	if (Read == nullptr)
	{
		return false;
	}
	const TArray<FName> Expected = {FName(NeverRenamed), FName(NewCharges)};
	TestTrue(FString::Printf(TEXT("the character's learned enchantments read back as [%s]; they are [%s]"),
							 *Listed(Expected), *Listed(Read->LearnedEnchantments)),
			 Read->LearnedEnchantments == Expected);
	AddInfo(FString::Printf(TEXT("CHARACTER LEARNED: [%s] -> [%s]"),
							*Listed(Written->LearnedEnchantments), *Listed(Read->LearnedEnchantments)));
	return true;
}

namespace CataclysmEnchantmentNameSweep
{
	/** One field that holds names and is named for enchantments, and whether the rename walk renames it. */
	struct FFound
	{
		FString Path;
		bool bRenamed = false;
	};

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

	/**
	 * Every field below `Struct`, as `FCataclysmEnchantmentRenames::RenameInStruct` descends: struct fields and arrays
	 * of structs keep `bWalkReaches`; a set or a map's structs, which that walk does not enter, are visited with it
	 * false, so a field there is reported as not renamed rather than missed.
	 */
	void Visit(const UStruct* Struct, const FString& Path, bool bWalkReaches, TArray<const UStruct*>& Visiting,
			   TArray<FFound>& Out, TArray<FString>& OutRolledReached)
	{
		if (Struct == FCataclysmRolledEnchantment::StaticStruct())
		{
			if (bWalkReaches)
			{
				OutRolledReached.Add(Path + TEXT(" (Positive, Negative)"));
			}
			else
			{
				Out.Add({Path + TEXT(" (rolled enchantments)"), false});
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
			const FString Here = Path + TEXT(".") + Property->GetName();
			if (HoldsNames(Property))
			{
				if (Property->GetName().Contains(TEXT("Enchant")))
				{
					const bool bNamedList = CastField<FArrayProperty>(Property) != nullptr
						&& FCataclysmEnchantmentRenames::NameListFields().Contains(Property->GetFName());
					Out.Add({Here, bWalkReaches && bNamedList});
				}
				continue;
			}
			if (const FStructProperty* Inner = CastField<FStructProperty>(Property))
			{
				Visit(Inner->Struct, Here, bWalkReaches, Visiting, Out, OutRolledReached);
			}
			else if (const FArrayProperty* Array = CastField<FArrayProperty>(Property))
			{
				if (const FStructProperty* Element = CastField<FStructProperty>(Array->Inner))
				{
					Visit(Element->Struct, Here + TEXT("[]"), bWalkReaches, Visiting, Out, OutRolledReached);
				}
			}
			else if (const FSetProperty* Set = CastField<FSetProperty>(Property))
			{
				if (const FStructProperty* Element = CastField<FStructProperty>(Set->ElementProp))
				{
					Visit(Element->Struct, Here + TEXT("{}"), false, Visiting, Out, OutRolledReached);
				}
			}
			else if (const FMapProperty* Map = CastField<FMapProperty>(Property))
			{
				for (const FProperty* Side : {Map->KeyProp, Map->ValueProp})
				{
					if (const FStructProperty* Element = CastField<FStructProperty>(Side))
					{
						Visit(Element->Struct, Here + TEXT("{}"), false, Visiting, Out, OutRolledReached);
					}
				}
			}
		}
		Visiting.Pop();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentNameFieldSweepTest,
	"Cataclysm.EnchantmentAliases.EveryFieldHoldingEnchantmentNamesIsReachedByTheRenameWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * EVERY FIELD THAT STORES ENCHANTMENT ROW NAMES IS RENAMED WHEN A ROW IS. Walks every save record class's reflected
 * fields, and the loot filter file's (`FCataclysmLootFilterPreferences`, which is read through a door of its own that the
 * rename walk does not pass). It fails on any name, or array, set or map of names, whose field is named for
 * enchantments and that the walk does not rename, so a field added later cannot keep an old name silently. The rolled
 * enchantments on items must be reached through struct fields and arrays of structs, which is what the walk enters.
 */
bool FCataclysmEnchantmentNameFieldSweepTest::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentNameSweep;

	TArray<FFound> Found;
	TArray<FString> RolledReached;
	int32 Records = 0;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		if (!It->IsChildOf(UCataclysmSaveRecord::StaticClass()) || It->HasAnyClassFlags(CLASS_Abstract))
		{
			continue;
		}
		++Records;
		TArray<const UStruct*> Visiting;
		Visit(*It, It->GetName(), true, Visiting, Found, RolledReached);
	}
	{
		TArray<const UStruct*> Visiting;
		Visit(FCataclysmLootFilterPreferences::StaticStruct(), TEXT("LootFilterPreferences"), false, Visiting, Found,
			  RolledReached);
	}

	TArray<FString> Renamed;
	for (const FFound& One : Found)
	{
		if (One.bRenamed)
		{
			Renamed.Add(One.Path);
		}
		else
		{
			AddError(FString::Printf(TEXT("%s holds enchantment row names the rename walk does not rename: add it to "
										  "the rename walk or rename the field"),
									 *One.Path));
		}
	}

	// CONTROLS: the sweep read the records, reached the items' rolled enchantments as the walk does, and found the two
	// learned lists. A sweep that read nothing would pass every check above.
	TestTrue(TEXT("CONTROL: save record classes were read"), Records > 0);
	TestTrue(TEXT("CONTROL: the items' rolled enchantments are reached through fields the walk enters"),
			 RolledReached.Num() > 0);
	TestTrue(TEXT("CONTROL: the account's learned enchantments are found and renamed"),
			 Renamed.Contains(TEXT("CataclysmAccountSave.LearnedEnchantments")));
	TestTrue(TEXT("CONTROL: a Solo Self-Found character's learned enchantments are found and renamed"),
			 Renamed.Contains(TEXT("CataclysmCharacterSave.LearnedEnchantments")));
	// THE LINE SAYS ITS OWN SCOPE: every name list it renames AND every place it reaches an item's rolled enchantments,
	// by record path. Asked by the coordinating session on 2026-12-18, so that a branch adding a record field that
	// holds items (the merchant's stock and buy-back) can read its fields named here rather than infer them.
	RolledReached.Sort();
	AddInfo(FString::Printf(TEXT("ENCHANTMENT NAME FIELDS: %d records read; renamed name lists: %s; rolled enchantments "
								 "reached (%d): %s"),
							Records, *FString::Join(Renamed, TEXT(", ")), RolledReached.Num(),
							*FString::Join(RolledReached, TEXT(", "))));
	return true;
}

/**
 * Fervour slice A, 2026-12-18. The coordinating session's ruling that every player-visible "class resource" says
 * Fervour renamed 19 enchantment rows, because a row's name is made from the first 48 characters of its sentence.
 */
namespace CataclysmFervourRenameTest
{
	struct FRenamed
	{
		const TCHAR* Old;
		const TCHAR* New;
	};

	/** The 19 rows, old name then new: 14 benefits, then 5 drawbacks. */
	const FRenamed Rows[] = {
		{TEXT("Positive_When_your_class_resource_is_full_your_next_skil"),
		 TEXT("Positive_When_your_Fervour_is_full_your_next_skill_deals")},
		{TEXT("Positive_When_your_class_resource_is_full_critical_strik"),
		 TEXT("Positive_When_your_Fervour_is_full_critical_strike_chanc")},
		{TEXT("Positive_When_your_class_resource_hits_zero_gain_20_40"),
		 TEXT("Positive_When_your_Fervour_hits_zero_gain_20_40_increa")},
		{TEXT("Positive_When_your_class_resource_hits_zero_instantly_re"),
		 TEXT("Positive_When_your_Fervour_hits_zero_instantly_restore_2")},
		{TEXT("Positive_When_your_class_resource_hits_zero_all_skill_co"),
		 TEXT("Positive_When_your_Fervour_hits_zero_all_skill_cooldowns")},
		{TEXT("Positive_Your_class_resource_generates_20_40_faster"),
		 TEXT("Positive_Your_Fervour_generates_20_40_faster")},
		{TEXT("Positive_Your_maximum_class_resource_is_increased_by_20"),
		 TEXT("Positive_Your_maximum_Fervour_is_increased_by_20_40")},
		{TEXT("Positive_Your_class_resource_does_not_decay_out_of_combat"),
		 TEXT("Positive_Your_Fervour_does_not_decay_out_of_combat")},
		{TEXT("Positive_Blocking_an_attack_generates_5_10_of_your_clas"),
		 TEXT("Positive_Blocking_an_attack_generates_5_10_of_your_Ferv")},
		{TEXT("Positive_Each_skill_use_generates_1_3_of_your_maximum_c"),
		 TEXT("Positive_Each_skill_use_generates_1_3_of_your_maximum_F")},
		{TEXT("Positive_When_your_class_resource_is_full_gain_10_20_d"),
		 TEXT("Positive_When_your_Fervour_is_full_gain_10_20_damage_r")},
		{TEXT("Positive_When_your_class_resource_is_full_your_movement"),
		 TEXT("Positive_When_your_Fervour_is_full_your_movement_speed_i")},
		{TEXT("Positive_When_your_class_resource_is_above_75_all_skill"),
		 TEXT("Positive_When_your_Fervour_is_above_75_all_skills_cost")},
		{TEXT("Positive_Strike_skills_generate_5_10_of_your_class_reso"),
		 TEXT("Positive_Strike_skills_generate_5_10_of_your_Fervour_on")},
		{TEXT("Negative_Your_class_resource_generates_30_50_slower"),
		 TEXT("Negative_Your_Fervour_generates_30_50_slower")},
		{TEXT("Negative_Your_maximum_class_resource_is_reduced_by_20_40"),
		 TEXT("Negative_Your_maximum_Fervour_is_reduced_by_20_40")},
		{TEXT("Negative_Your_class_resource_decays_twice_as_fast"),
		 TEXT("Negative_Your_Fervour_decays_twice_as_fast")},
		{TEXT("Negative_Blocking_attacks_reduces_your_class_resource_by"),
		 TEXT("Negative_Blocking_attacks_reduces_your_Fervour_by_5_10")},
		{TEXT("Negative_Dodging_an_attack_drains_5_10_of_your_class_re"),
		 TEXT("Negative_Dodging_an_attack_drains_5_10_of_your_Fervour")},
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFervourRowsLoadUnderNewNamesTest,
	"Cataclysm.EnchantmentAliases.EveryClassResourceRowSavedUnderItsOldNameLoadsAsItsFervourRowAndReadsFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character record carries 19 items, each holding one of the 19 rows under its OLD name -- a benefit as its positive
 * half, a drawback as its negative half -- and has learned the 14 benefits under their old names. It is written with
 * `ToJson` and read back with `FromJson`, the door every saved record comes in by. Each item comes back holding the new
 * name, the generated table has that row, and the tooltip's line for it says "Fervour" and not "class resource". The
 * learned list comes back as the 14 new names, sorted as the game sorts it.
 *
 * THE OTHER HALF OF EACH PAIR IS LEFT EMPTY, so the tooltip gives exactly one line and that line is the renamed row's.
 * The coordinating session's request of 2026-12-18, (b).
 */
bool FCataclysmFervourRowsLoadUnderNewNamesTest::RunTest(const FString&)
{
	using namespace CataclysmFervourRenameTest;

	const UDataTable* Positive = CataclysmEnchantmentAliasTest::LoadEnchantmentCsv(TEXT("EnchantmentsPositive.csv"));
	const UDataTable* Negative = CataclysmEnchantmentAliasTest::LoadEnchantmentCsv(TEXT("EnchantmentsNegative.csv"));
	if (!TestNotNull(TEXT("the benefits table loads"), Positive)
		|| !TestNotNull(TEXT("the drawbacks table loads"), Negative))
	{
		return false;
	}

	const int32 Count = UE_ARRAY_COUNT(Rows);
	UCataclysmCharacterSave* Written = NewObject<UCataclysmCharacterSave>();
	Written->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
	TArray<FName> ExpectedLearned;
	for (const FRenamed& Row : Rows)
	{
		const bool bBenefit = FString(Row.Old).StartsWith(TEXT("Positive_"));
		FCataclysmCarriedSlot Slot;
		Slot.Item.Base = FName(TEXT("Necklace_Amulet"));
		FCataclysmRolledEnchantment Rolled;
		(bBenefit ? Rolled.Positive : Rolled.Negative) = FName(Row.Old);
		Rolled.PositiveRoll = 0.5f;
		Rolled.NegativeRoll = 0.5f;
		Slot.Item.Enchantments.Add(Rolled);
		Slot.Item.EnchantmentCount = 1;
		Written->CarriedSlots.Add(Slot);
		if (bBenefit)
		{
			Written->LearnedEnchantments.Add(FName(Row.Old));
			ExpectedLearned.Add(FName(Row.New));
		}
	}
	Written->LearnedEnchantments.Sort(FNameLexicalLess());
	ExpectedLearned.Sort(FNameLexicalLess());

	const UCataclysmCharacterSave* Read = CataclysmLearnedEnchantmentRenameTest::RoundTrip(*this, Written, Rows[0].Old);
	if (Read == nullptr
		|| !TestEqual(TEXT("the 19 items read back"), Read->CarriedSlots.Num(), Count))
	{
		return false;
	}

	int32 ItemsRenamed = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FRenamed& Row = Rows[Index];
		const bool bBenefit = FString(Row.Old).StartsWith(TEXT("Positive_"));
		const TArray<FCataclysmRolledEnchantment>& Loaded = Read->CarriedSlots[Index].Item.Enchantments;
		if (!TestEqual(FString::Printf(TEXT("%s: one enchantment"), Row.Old), Loaded.Num(), 1))
		{
			continue;
		}
		const FName Held = bBenefit ? Loaded[0].Positive : Loaded[0].Negative;
		if (!TestEqual(FString::Printf(TEXT("%s loads as %s"), Row.Old, Row.New), Held, FName(Row.New)))
		{
			continue;
		}
		const UDataTable* Table = bBenefit ? Positive : Negative;
		TestNotNull(FString::Printf(TEXT("the table has %s"), Row.New),
					Table->FindRow<FCataclysmEnchantmentRow>(Held, TEXT("FervourRename"), false));
		const TArray<FString> Lines = UCataclysmItemTooltip::EnchantmentLines(Loaded[0], Positive, Negative);
		if (!TestEqual(FString::Printf(TEXT("%s: one tooltip line"), Row.New), Lines.Num(), 1))
		{
			continue;
		}
		const bool bSaysFervour = Lines[0].Contains(TEXT("Fervour"), ESearchCase::CaseSensitive);
		const bool bSaysOld = Lines[0].Contains(TEXT("class resource"), ESearchCase::IgnoreCase);
		TestTrue(FString::Printf(TEXT("\"%s\" says Fervour"), *Lines[0]), bSaysFervour);
		TestFalse(FString::Printf(TEXT("\"%s\" does not say class resource"), *Lines[0]), bSaysOld);
		ItemsRenamed += (bSaysFervour && !bSaysOld) ? 1 : 0;
	}

	int32 LearnedRenamed = 0;
	for (const FName Name : Read->LearnedEnchantments)
	{
		LearnedRenamed += ExpectedLearned.Contains(Name) ? 1 : 0;
	}
	TestTrue(FString::Printf(TEXT("the learned list reads back as [%s]; it is [%s]"),
							 *CataclysmLearnedEnchantmentRenameTest::Listed(ExpectedLearned),
							 *CataclysmLearnedEnchantmentRenameTest::Listed(Read->LearnedEnchantments)),
			 Read->LearnedEnchantments == ExpectedLearned);
	TestEqual(TEXT("CONTROL: 14 benefits were learned"), ExpectedLearned.Num(), 14);

	AddInfo(FString::Printf(TEXT("FERVOUR RENAMES: %d of %d items load under their new rows and read Fervour; "
								 "%d of %d learned names renamed"),
							ItemsRenamed, Count, LearnedRenamed, ExpectedLearned.Num()));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
