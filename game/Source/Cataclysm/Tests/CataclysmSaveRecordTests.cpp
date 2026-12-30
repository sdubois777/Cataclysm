// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveGather.h"
#include "Tests/CataclysmTestWorld.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Save/CataclysmSaveRecord.h"
#include "Empire/CataclysmSurge.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Tests/CataclysmSaveFixtures.h"

/**
 * The three save records, and the text they turn into. Issue #529.
 *
 * WHAT IS BEING GUARDED HERE IS QUIET. A field dropped from a save does not
 * crash, does not log and does not fail to load. It comes back at its default,
 * and the only thing that notices is a player whose character lost its level.
 * So the checks below are about what reaches the file rather than about whether
 * the call returned true.
 */
namespace CataclysmSaveRecordTest
{
	/** A character record with something in every kind of field it has. */
	static UCataclysmCharacterSave* AFilledCharacter()
	{
		UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
		Record->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
		Record->CharacterId = FGuid(0x5C0B1A4E, 0x5B7F4D2E, 0x9A3C6F81, 0xD24E7B03);
		Record->CharacterName = TEXT("Vesper");
		Record->Partition.Lethality = ECataclysmLethality::Hardcore;
		Record->Partition.Population = ECataclysmPopulation::Online;
		Record->Partition.bSoloSelfFound = false;
		Record->Level = 42;
		Record->Experience = 12884901888;
		Record->CataclysmicResidue = 13.5f;

		FCataclysmRolledAffix Affix;
		Affix.Affix = FName(TEXT("PrefixLifeFlat"));
		Affix.Tier = 5;
		Affix.Roll = 0.75f;

		// AN ENCHANTMENT WITH BOTH ROLLS AWAY FROM THEIR DEFAULT OF 1, so a roll
		// that did not reach the file would come back as 1 and be noticed.
		FCataclysmRolledEnchantment Enchantment;
		Enchantment.Positive =
			FName(TEXT("Positive_Your_block_chance_is_increased_by_10_20"));
		Enchantment.Negative =
			FName(TEXT("Negative_Your_attack_speed_is_reduced_by_20_35"));
		Enchantment.PositiveRoll = 0.25f;
		Enchantment.NegativeRoll = 0.625f;

		FCataclysmCarriedSlot Gear;
		Gear.Item.Base = FName(TEXT("Circlet"));
		Gear.Item.GearLevel = 7;
		Gear.Item.Sockets.SetNum(2);
		Gear.Item.Residue = 4.25f;
		Gear.Item.Affixes.Add(Affix);
		Gear.Item.Enchantments.Add(Enchantment);
		Record->CarriedSlots.Add(Gear);

		// AN EMPTY CELL, where the material stack was until version 16 (issue #2849): a carried slot holds gear only,
		// and the stack is in the materials tab below. Kept so the weapon stays at index 2.
		Record->CarriedSlots.Add(FCataclysmCarriedSlot());

		// THE TWO TABS, one stack each, the gem at Superb rather than the Everyday default so a rarity that did not
		// reach the file would come back as Everyday and be noticed.
		FCataclysmCarriedSlot Material;
		Material.Material = FName(TEXT("Whispering_Ash"));
		Material.Quantity = 12;
		Record->CarriedMaterials.Add(Material);
		FCataclysmCarriedSlot Gem;
		Gem.Gem = FName(TEXT("Gem_Of_The_Viper"));
		Gem.GemRarity = ECataclysmRarity::Superb;
		Gem.Quantity = 3;
		Record->CarriedGems.Add(Gem);

		// A WEAPON, BECAUSE ONLY A WEAPON CARRIES DAMAGE TYPES. The gear above
		// is a Circlet and every item in the committed fixtures is one, so
		// without this the whole save suite only ever writes an empty
		// Item.DamageTypes and a fault serialising a filled one would not show.
		// War and Void are both designed for a Greatsword. Issue #857.
		FCataclysmCarriedSlot Weapon;
		Weapon.Item.Base = FName(TEXT("Greatsword"));
		Weapon.Item.GearLevel = 3;
		Weapon.Item.DamageTypes.Add(FName(TEXT("War")));
		Weapon.Item.DamageTypes.Add(FName(TEXT("Void")));
		Record->CarriedSlots.Add(Weapon);

		return Record;
	}

	/** The first key in a piece of JSON text, or empty when there is none. */
	static FString FirstKeyIn(const FString& Json)
	{
		const int32 Open = Json.Find(TEXT("{"));
		if (Open == INDEX_NONE)
		{
			return FString();
		}

		const int32 QuoteStart = Json.Find(TEXT("\""), ESearchCase::CaseSensitive,
										   ESearchDir::FromStart, Open);
		if (QuoteStart == INDEX_NONE)
		{
			return FString();
		}

		const int32 QuoteEnd = Json.Find(TEXT("\""), ESearchCase::CaseSensitive,
										 ESearchDir::FromStart, QuoteStart + 1);
		if (QuoteEnd == INDEX_NONE)
		{
			return FString();
		}

		return Json.Mid(QuoteStart + 1, QuoteEnd - QuoteStart - 1);
	}

	/** The fixture that holds each record type at its only version so far. */
	struct FFixture
	{
		TSubclassOf<UCataclysmSaveRecord> RecordClass;
		const TCHAR* FileName;
	};

	static TArray<FFixture> Fixtures()
	{
		return {
			// ACCOUNT IS AT v8 SINCE 2026-11-24, when it came to count the tier 1 gold spent at
			// the forge, which Treasury Synergy reads (#47 slice F6a); Account_v7.json is a
			// migration input now.
			// ACCOUNT WAS AT v7 FROM 2026-11-22, when it came to count the tier 1 gold
			// spent on city upgrades, which Reinvestment reads (issue #2741 slice 9); it
			// was at v6 from 2026-11-21, when its empire tree came to hold Imperial
			// Prowess's extra option (slice 8), and at v5 from 2026-11-20, for a gold debt
			// (slice 6e); Account_v6.json, Account_v5.json and Account_v4.json are
			// migration inputs now.
			// ACCOUNT WAS AT v4 FROM 2026-11-18, when it came to hold what its
			// empire upgrade tree has bought (issue #2741 slice 1b);
			// Account_v3.json is a migration input now.
			// ACCOUNT WAS AT v3 FROM 2026-11-18, when it came to hold its gold
			// (issue #2742); Account_v2.json is a migration input now.
			// ACCOUNT WAS AT v2 FROM 2026-11-03, when its banked empire upgrade
			// points became a double so a fraction of a point is kept (issue #52);
			// Account_v1.json is a migration input now.
			{ UCataclysmAccountSave::StaticClass(),   TEXT("Account_v8.json") },
			// RUN IS AT v19 SINCE 2026-11-24, when a floor's rule state came to keep a Rift's
			// fallen altars (issue #51 slice B1); it was at v18 from the same day, when an item
			// came to record where it arrived (issue #2848); Run_v18.json is a migration input now.
			// RUN WAS AT v17 FROM 2026-11-22, when a thrall's saved creature came to keep the
			// skill that took it and its level factor (issue #2840); it was at v16 from the
			// same day, when a run came to carry whether the cleanse
			// city upgrade was bought (issue #2838), at v15 from the same day, when
			// it came to carry Economic Bailout, Scout Parties and Bribery (issue #2741
			// slice 9), at v14 from the same
			// day, when its items' sockets became lists and its floor's items could hold a
			// gem (issue #46), at v13 from 2026-11-21, when a city upgrade came to take days
			// to build (issue #2825), and at v12 from 2026-11-20 (slice 6b); Run_v16.json
			// and the older files are migration inputs now.
			// RUN WAS AT v11 FROM 2026-11-20, when a run came to carry the dungeons cleared
			// since the last death (issue #2741 slice 5b); Run_v10.json is a migration input now.
			// RUN WAS AT v10 FROM 2026-11-19, when a saved creature came to say whether it
			// is a Vengeful Wraith (issue #2725); Run_v9.json is a migration input now.
			// RUN WAS AT v9 FROM 2026-11-19, when a run came to carry the empire upgrade
			// tree's event counts and each city upgrade its bought day (issue #2741
			// slice 3b); Run_v8.json is a migration input now.
			// RUN WAS AT v8 FROM 2026-11-18, when a run came to carry its mask on its
			// dungeons' walk seeds (issue #2749, B10); Run_v7.json is a migration
			// input now.
			// RUN WAS AT v7 FROM 2026-11-18, when a ground item came to carry a gold
			// pile's amount (issue #2742); Run_v6.json is a migration input now.
			// RUN WAS AT v6 FROM 2026-11-17, when a trip between levels became a
			// save and a load and a run came to carry the last award, the last clear
			// and what the last walk's days did (issue #2733 slice 3); Run_v5.json
			// is a migration input now.
			// RUN WAS AT v5 FROM 2026-11-03, when a run came to carry the win
			// of the run before it (issue #1324 slice 6e); Run_v4.json is a migration
			// input now.
			// RUN WAS AT v4 FROM 2026-11-02 AS WELL, when a run came to keep its
			// Cataclysm boss dungeon (issue #1324 slice 6b); Run_v3.json is a
			// migration input now.
			// CHARACTER IS AT v9 SINCE 2026-11-18, when a Solo Self-Found character
			// came to bank and spend its own empire upgrade points (issue #2741
			// slice 1c); Character_v8.json is a migration input now.
			// CHARACTER WAS AT v8 FROM 2026-11-18, when a Solo Self-Found character
			// came to hold its own gold (issue #2742); Character_v7.json is a
			// migration input now.
			// CHARACTER WAS AT v7 FROM 2026-11-02, when a character came to carry its
			// Cataclysm order seed (issue #1324 slice 6a); Character_v6.json is a
			// migration input now.
			// RUN WAS AT v3 FROM 2026-11-02 AS WELL, when a run came to keep what the
			// player's last death cost (issue #41); Run_v2.json is a migration input now.
			// CHARACTER WAS AT v6 AND RUN WAS AT v2 FROM 2026-11-02, when a character
			// came to carry the build its corrupted double wears and a run the
			// double's hunt (issue #2688); the character was at v5 from earlier
			// that day, when it came to carry its Consumption mark. Run_v1.json
			// and Character_v5.json are migration inputs now.
			// CHARACTER WAS AT v4 FROM 2026-11-01, when a character came to
			// carry its difficulty tier (issue #1472); at v3 from 2026-09-24,
			// when a character became limited to one class tree per damage
			// type (issue #2064); and at v2 from 2026-08-24, when the attribute
			// allocation became a field on it. Character_v1.json, v2 and v3
			// are still committed and still read, by the migration tests
			// further down.
			// THIS LIST IS THE CURRENT SHAPE OF EACH RECORD, and an out-of-date
			// file here would leave the completeness check below comparing a
			// record against a fixture that no longer describes it. Issue #50.
			// CHARACTER IS AT v19 SINCE 2026-12-03, when a character came to keep which held weapon gives the
			// basic attack (the skills page item).
			// CHARACTER WAS AT v18 FROM 2026-11-25, when a Solo Self-Found character came to count the
			// tier 1 gold it spends at the forge, which Treasury Synergy reads (#47 slice F6a);
			// Character_v17.json is a migration input now.
			// CHARACTER WAS AT v17 FROM 2026-11-24, when a character came to keep what each skill key
			// held by default (issue #837 slice 1).
			// CHARACTER WAS AT v16 FROM 2026-11-24, when a character's crafting materials and gems
			// moved out of its 48 carried slots into a tab each (issue #2849).
			// CHARACTER WAS AT v15 FROM 2026-11-24, when each item came to record the gear level and
			// the tier it arrived at (issue #2848 slice S2).
			// CHARACTER WAS AT v14 FROM 2026-11-22, when a Solo Self-Found character came to
			// count the tier 1 gold it spends on city upgrades (issue #2741 slice 9); it was at
			// v13 from the same day, when its items' sockets became lists and its slots could
			// hold a gem (issue #46), and at v12 from 2026-11-21, when its allocations came to
			// hold Imperial Prowess's extra option (slice 8). The older files were deleted with
			// the save migrations on 2026-11-27 (issue #2928 slice 12).
			{ UCataclysmCharacterSave::StaticClass(), TEXT("Character_v19.json") },
			{ UCataclysmRunSave::StaticClass(),       TEXT("Run_v23.json") },
		};
	}
}

/**
 * Every record type has its own name and its own version.
 *
 * IT ALSO ASKED THAT EACH RECORD'S MIGRATION CHAIN REACHED ITS VERSION, until the
 * chain was removed on 2026-11-27 (issue #2928 slice 12): a record of another
 * version is now refused, so there is no chain to check, and the test's name lost
 * "Complete Chain".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRecordsAreThreeDistinctKinds,
	"Cataclysm.SaveRecords.EachRecordTypeHasItsOwnNameAndVersion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRecordsAreThreeDistinctKinds::RunTest(const FString&)
{
	const TArray<TSubclassOf<UCataclysmSaveRecord>> Classes = CataclysmSaveRecordClasses();
	TestEqual(TEXT("the design defines three records"), Classes.Num(), 3);

	TSet<FName> Names;
	for (const TSubclassOf<UCataclysmSaveRecord>& Class : Classes)
	{
		const UCataclysmSaveRecord* Default = Class.GetDefaultObject();
		if (Default == nullptr)
		{
			AddError(TEXT("a record class has no default object"));
			return false;
		}

		const FName Name = Default->RecordType();
		if (Name.IsNone())
		{
			AddError(FString::Printf(TEXT("%s does not say what kind of record it is"),
				*Class->GetName()));
			return false;
		}

		bool bAlreadyThere = false;
		Names.Add(Name, &bAlreadyThere);
		if (bAlreadyThere)
		{
			AddError(FString::Printf(TEXT("two record classes both call themselves '%s'"),
				*Name.ToString()));
			return false;
		}

		const int32 Version = Default->CurrentSchemaVersion();
		if (Version < UCataclysmSaveRecord::FirstSchemaVersion)
		{
			AddError(FString::Printf(TEXT("the %s record is at version %d, below the first real version %d"),
				*Name.ToString(), Version, UCataclysmSaveRecord::FirstSchemaVersion));
			return false;
		}
	}

	return true;
}

/**
 * The schema version is the first thing in the file.
 *
 * WHY THIS IS A TEST AND NOT A COMMENT. `docs/Save_System_Design.md` section 5
 * rule 1 requires the version first "so it can be read without parsing the
 * rest". A JSON object has no inherent order, so nothing in the language makes
 * this true: it is true because `FCataclysmSaveStorage::ToJson` puts that key in
 * the object before the converter adds any other. That is an arrangement, and an
 * arrangement can be undone by a tidy-up that looks harmless. This reads the
 * produced text and looks at what is actually first.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveVersionComesFirst,
	"Cataclysm.SaveRecords.TheSchemaVersionIsTheFirstThingInTheFile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveVersionComesFirst::RunTest(const FString&)
{
	using namespace CataclysmSaveRecordTest;

	for (const TSubclassOf<UCataclysmSaveRecord>& Class : CataclysmSaveRecordClasses())
	{
		UCataclysmSaveRecord* Record = NewObject<UCataclysmSaveRecord>(GetTransientPackage(), Class);
		Record->SchemaVersion = Record->CurrentSchemaVersion();

		FString Json;
		FString Error;
		if (!FCataclysmSaveStorage::ToJson(Record, Json, Error))
		{
			AddError(FString::Printf(TEXT("a %s record would not convert to JSON: %s"),
				*Record->RecordType().ToString(), *Error));
			return false;
		}

		const FString First = FirstKeyIn(Json);
		if (First != UCataclysmSaveRecord::SchemaVersionField)
		{
			AddError(FString::Printf(
				TEXT("the first key in a %s record's file is '%s', and it has to be '%s'"),
				*Record->RecordType().ToString(), *First,
				UCataclysmSaveRecord::SchemaVersionField));
			return false;
		}
	}

	return true;
}

/**
 * Only fields marked `UPROPERTY(SaveGame)` reach the file.
 *
 * WITHOUT A FIELD THAT MUST NOT BE WRITTEN, THIS CANNOT BE TESTED AT ALL. A
 * converter that ignores the flag and writes every property would pass every
 * other check in this file, because every other field IS supposed to be there.
 * `SlotItWasReadFrom` is the one field that must not appear.
 *
 * IT HAS ALREADY BEEN WORTHLESS ONCE. `SlotItWasReadFrom` was declared
 * `Transient`, and the engine's converter drops a Transient property whatever
 * the check flags say, so converting every property instead of only the marked
 * ones left this test passing. Its header says the whole of it. Breaking a guard
 * on purpose is the only thing that found it.
 *
 * IT ALSO CHECKS THE FLAG REACHES INSIDE A NESTED STRUCT, by looking for a
 * carried item's affix tier. The converter carries the flag down into structs
 * held by structs, so an item whose own fields were not marked would serialise as
 * an empty object -- which is what would happen today if
 * `FCataclysmRolledAffix::Tier` lost its `SaveGame`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveWritesOnlyMarkedFields,
	"Cataclysm.SaveRecords.AFieldWithoutTheSaveGameFlagDoesNotReachTheFile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveWritesOnlyMarkedFields::RunTest(const FString&)
{
	using namespace CataclysmSaveRecordTest;

	UCataclysmCharacterSave* Record = AFilledCharacter();
	Record->SlotItWasReadFrom = TEXT("Character_ThisMustNotBeWritten");

	FString Json;
	FString Error;
	if (!FCataclysmSaveStorage::ToJson(Record, Json, Error))
	{
		AddError(FString::Printf(TEXT("a character record would not convert to JSON: %s"), *Error));
		return false;
	}

	const TSharedPtr<FJsonObject> Written = CataclysmSaveFixtures::Parse(Json);
	if (!Written.IsValid())
	{
		AddError(TEXT("what ToJson produced is not a JSON object"));
		return false;
	}

	if (Written->HasField(TEXT("SlotItWasReadFrom")))
	{
		AddError(TEXT("the transient field SlotItWasReadFrom reached the file, so the "
					  "SaveGame flag is not deciding what is persisted"));
		return false;
	}

	// AND THE MARKED FIELDS DID GET THERE, all the way down. A converter that
	// wrote nothing at all would also pass the check above.
	const TArray<TSharedPtr<FJsonValue>>* Slots = nullptr;
	if (!Written->TryGetArrayField(TEXT("CarriedSlots"), Slots) || Slots->Num() != 3)
	{
		AddError(TEXT("the three carried slots did not reach the file"));
		return false;
	}

	const TSharedPtr<FJsonObject> FirstSlot = (*Slots)[0]->AsObject();
	const TSharedPtr<FJsonObject>* Item = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Affixes = nullptr;
	if (!FirstSlot.IsValid()
		|| !FirstSlot->TryGetObjectField(TEXT("Item"), Item)
		|| !Item->IsValid()
		|| !(*Item)->TryGetArrayField(TEXT("Affixes"), Affixes)
		|| Affixes->Num() != 1)
	{
		AddError(TEXT("the carried item's affix did not reach the file"));
		return false;
	}

	const TSharedPtr<FJsonObject> Affix = (*Affixes)[0]->AsObject();
	if (!Affix.IsValid())
	{
		AddError(TEXT("the affix in the file is not an object"));
		return false;
	}

	TestEqual(TEXT("the affix's tier survived two levels of nesting"),
		static_cast<int32>(Affix->GetNumberField(TEXT("Tier"))), 5);
	TestEqual(TEXT("the affix's name survived two levels of nesting"),
		Affix->GetStringField(TEXT("Affix")), FString(TEXT("PrefixLifeFlat")));

	// AND THE TWO ENCHANTMENT ROLLS, which are the newest fields on an item and
	// would be dropped with no error if either lost its SaveGame flag.
	const TArray<TSharedPtr<FJsonValue>>* Enchantments = nullptr;
	if (!(*Item)->TryGetArrayField(TEXT("Enchantments"), Enchantments)
		|| Enchantments->Num() != 1)
	{
		AddError(TEXT("the carried item's enchantment did not reach the file"));
		return false;
	}
	const TSharedPtr<FJsonObject> Enchantment = (*Enchantments)[0]->AsObject();
	if (!Enchantment.IsValid())
	{
		AddError(TEXT("the enchantment in the file is not an object"));
		return false;
	}
	TestEqual(TEXT("the benefit roll reached the file"),
		static_cast<float>(Enchantment->GetNumberField(TEXT("PositiveRoll"))), 0.25f);
	TestEqual(TEXT("the drawback roll reached the file"),
		static_cast<float>(Enchantment->GetNumberField(TEXT("NegativeRoll"))), 0.625f);

	return true;
}

/**
 * A record survives being written out and read back with every field intact.
 *
 * THIS IS THE WEAKEST TEST IN THE FILE AND IT IS HERE ON PURPOSE. Section 5 says
 * why: "a test that writes a save with the current code and reads it back proves
 * only that the code agrees with itself". It catches a field whose type does not
 * round-trip -- an enum written one way and read another, a 64-bit number losing
 * its top bits -- and nothing about older files. The fixture tests are what cover
 * that.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRoundTripKeepsEveryField,
	"Cataclysm.SaveRecords.AFilledRecordSurvivesBeingWrittenAndReadBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRoundTripKeepsEveryField::RunTest(const FString&)
{
	using namespace CataclysmSaveRecordTest;

	UCataclysmCharacterSave* Written = AFilledCharacter();

	FString Json;
	FString Error;
	if (!FCataclysmSaveStorage::ToJson(Written, Json, Error))
	{
		AddError(FString::Printf(TEXT("a character record would not convert to JSON: %s"), *Error));
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmSaveRecord* Back = FCataclysmSaveStorage::FromJson(
		Json, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message);

	if (Back == nullptr)
	{
		AddError(FString::Printf(TEXT("a character record would not read back: %s -- %s"),
			FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}

	UCataclysmCharacterSave* Read = Cast<UCataclysmCharacterSave>(Back);
	if (Read == nullptr)
	{
		AddError(TEXT("what came back is not a character record"));
		return false;
	}

	TestEqual(TEXT("the schema version came back"), Read->SchemaVersion,
		UCataclysmCharacterSave::SchemaVersionNow);
	TestEqual(TEXT("the identifier came back"), Read->CharacterId, Written->CharacterId);
	TestEqual(TEXT("the name came back"), Read->CharacterName, Written->CharacterName);
	TestEqual(TEXT("the lethality mode came back"),
		static_cast<int32>(Read->Partition.Lethality),
		static_cast<int32>(ECataclysmLethality::Hardcore));
	TestEqual(TEXT("the population came back"),
		static_cast<int32>(Read->Partition.Population),
		static_cast<int32>(ECataclysmPopulation::Online));
	TestFalse(TEXT("the Solo Self-Found flag came back"), Read->Partition.bSoloSelfFound);
	TestEqual(TEXT("the level came back"), Read->Level, 42);

	// 12,884,901,888 IS PAST WHAT 32 BITS HOLD, on purpose. A field silently
	// narrowed to int32 would come back as zero.
	TestEqual(TEXT("an experience total past two billion came back whole"),
		Read->Experience, static_cast<int64>(12884901888));
	TestEqual(TEXT("the residue came back"), Read->CataclysmicResidue, 13.5f);

	if (Read->CarriedSlots.Num() != 3)
	{
		AddError(FString::Printf(TEXT("%d carried slots came back, expected 3"),
			Read->CarriedSlots.Num()));
		return false;
	}

	TestEqual(TEXT("the gear's base came back"), Read->CarriedSlots[0].Item.Base,
		FName(TEXT("Circlet")));
	TestEqual(TEXT("the gear's upgrade level came back"), Read->CarriedSlots[0].Item.GearLevel, 7);
	TestEqual(TEXT("the gear's sockets came back"), Read->CarriedSlots[0].Item.Sockets.Num(), 2);
	TestEqual(TEXT("the gear's residue came back"), Read->CarriedSlots[0].Item.Residue, 4.25f);

	if (Read->CarriedSlots[0].Item.Affixes.Num() != 1)
	{
		AddError(TEXT("the gear's affix did not come back"));
		return false;
	}
	TestEqual(TEXT("the affix's tier came back"), Read->CarriedSlots[0].Item.Affixes[0].Tier, 5);
	TestEqual(TEXT("the affix's roll came back"), Read->CarriedSlots[0].Item.Affixes[0].Roll, 0.75f);

	// WHERE EACH HALF OF AN ENCHANTMENT ROLLED. The project owner ruled on
	// 2026-09-11 that an item keeps its enchantment's roll, so a save that lost
	// it would change the item.
	if (Read->CarriedSlots[0].Item.Enchantments.Num() != 1)
	{
		AddError(TEXT("the gear's enchantment did not come back"));
		return false;
	}
	TestEqual(TEXT("the enchantment's benefit roll came back"),
		Read->CarriedSlots[0].Item.Enchantments[0].PositiveRoll, 0.25f);
	TestEqual(TEXT("the enchantment's drawback roll came back"),
		Read->CarriedSlots[0].Item.Enchantments[0].NegativeRoll, 0.625f);

	// THE MATERIALS AND GEMS TABS, version 16 (issue #2849). Until then the material stack was CarriedSlots[1].
	TestTrue(TEXT("the empty cell came back empty"),
		Read->CarriedSlots[1].Item.Base.IsNone() && Read->CarriedSlots[1].Material.IsNone() && Read->CarriedSlots[1].Quantity == 0);
	if (TestEqual(TEXT("one material stack came back"), Read->CarriedMaterials.Num(), 1))
	{
		TestEqual(TEXT("the material's name came back"), Read->CarriedMaterials[0].Material,
			FName(TEXT("Whispering_Ash")));
		TestEqual(TEXT("the material's count came back"), Read->CarriedMaterials[0].Quantity, 12);
	}
	if (TestEqual(TEXT("one gem stack came back"), Read->CarriedGems.Num(), 1))
	{
		TestEqual(TEXT("the gem's name came back"), Read->CarriedGems[0].Gem, FName(TEXT("Gem_Of_The_Viper")));
		TestEqual(TEXT("the gem's rarity came back"), static_cast<int32>(Read->CarriedGems[0].GemRarity),
			static_cast<int32>(ECataclysmRarity::Superb));
		TestEqual(TEXT("the gem's count came back"), Read->CarriedGems[0].Quantity, 3);
	}

	// THE WEAPON'S DAMAGE TYPES, IN ORDER. A list that came back reordered
	// would still hold the same types and would still be wrong, because the
	// order is what makes one seed roll one weapon. Issue #857.
	TestEqual(TEXT("the weapon's base came back"), Read->CarriedSlots[2].Item.Base,
		FName(TEXT("Greatsword")));
	if (Read->CarriedSlots[2].Item.DamageTypes.Num() != 2)
	{
		AddError(FString::Printf(
			TEXT("%d of the weapon's damage types came back, expected 2"),
			Read->CarriedSlots[2].Item.DamageTypes.Num()));
		return false;
	}
	TestEqual(TEXT("the weapon's first damage type came back"),
		Read->CarriedSlots[2].Item.DamageTypes[0], FName(TEXT("War")));
	TestEqual(TEXT("the weapon's second damage type came back"),
		Read->CarriedSlots[2].Item.DamageTypes[1], FName(TEXT("Void")));

	return true;
}

/**
 * Every committed example save file loads, and holds every field its record
 * writes.
 *
 * THIS IS THE ACCEPTANCE CRITERION FROM ISSUE #21, by way of #529: a test that
 * loads a save the current code did not write. The files in
 * `game/Tests/SaveFixtures/` were written by hand.
 *
 * THE SECOND HALF IS WHAT KEEPS THEM HONEST. The fixture is loaded, written back
 * out, and the two are compared field by field. A field added to a record but not
 * to its fixture appears on one side only and fails here -- otherwise a fixture
 * would slowly stop covering the record it is named for, while still passing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveFixturesAreComplete,
	"Cataclysm.SaveRecords.EveryFixtureHoldsEveryFieldItsRecordWrites",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveFixturesAreComplete::RunTest(const FString&)
{
	using namespace CataclysmSaveRecordTest;

	for (const FFixture& Fixture : Fixtures())
	{
		FString Text;
		FString Reason;
		if (!CataclysmSaveFixtures::Read(Fixture.FileName, Text, Reason))
		{
			AddError(Reason);
			return false;
		}

		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
		FString Message;
		UCataclysmSaveRecord* Loaded = FCataclysmSaveStorage::FromJson(
			Text, Fixture.RecordClass, GetTransientPackage(), Result, Message);

		if (Loaded == nullptr)
		{
			AddError(FString::Printf(TEXT("%s would not load: %s -- %s"),
				Fixture.FileName, FCataclysmSaveStorage::Describe(Result), *Message));
			return false;
		}

		FString Rewritten;
		FString Error;
		if (!FCataclysmSaveStorage::ToJson(Loaded, Rewritten, Error))
		{
			AddError(FString::Printf(TEXT("%s loaded but would not write back out: %s"),
				Fixture.FileName, *Error));
			return false;
		}

		const TSharedPtr<FJsonObject> FromFile = CataclysmSaveFixtures::Parse(Text);
		const TSharedPtr<FJsonObject> FromRecord = CataclysmSaveFixtures::Parse(Rewritten);
		if (!FromFile.IsValid() || !FromRecord.IsValid())
		{
			AddError(FString::Printf(TEXT("%s or what it wrote back is not a JSON object"),
				Fixture.FileName));
			return false;
		}

		FString Where;
		if (!CataclysmSaveFixtures::SameObject(FromFile, FromRecord, Where))
		{
			AddError(FString::Printf(
				TEXT("%s and the record it loads into disagree at %s. Either the fixture is ")
				TEXT("missing a field the record now has, or it holds one the record dropped"),
				Fixture.FileName, *Where));
			return false;
		}
	}

	return true;
}

/**
 * The character fixture holds the values it is supposed to hold.
 *
 * SEPARATE FROM THE COMPLETENESS CHECK ABOVE, AND NOT THE SAME QUESTION. That
 * one asks whether the fixture and the record agree with each other; this asks
 * whether the record ends up holding what the file actually says. A reader that
 * put every value in the wrong field would satisfy the first and fail this.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveCharacterFixtureReadsCorrectly,
	"Cataclysm.SaveRecords.TheCommittedCharacterFileReadsIntoTheValuesItStates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveCharacterFixtureReadsCorrectly::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Character_v19.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmCharacterSave* Read = Cast<UCataclysmCharacterSave>(FCataclysmSaveStorage::FromJson(
		Text, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));

	if (Read == nullptr)
	{
		AddError(FString::Printf(TEXT("Character_v19.json would not load: %s -- %s"),
			FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}

	// THE CURRENT VERSION SINCE `Character_v19.json` BECAME THE COMMITTED FILE (the skills page item of 2026-12-03); it was 18 from #47 slice F6a, 17 from issue #837 slice 1, 16 from issue #2849, 15 from issue #2848, 14 from issue #2741 slice 9, 13 from issue #46,
	// the gems window, 12 from issue #2741 slice 8, 11 from issue #2741 slice 6e, 10 from issue #2764, 9 from issue #2741 slice 1c, 8 until then. Read from the record rather
	// than written here, because gems slice G2 also moves the character record and the second to merge renumbers.
	TestEqual(TEXT("it says it is the current version"), Read->SchemaVersion, UCataclysmCharacterSave::SchemaVersionNow);
	// THE SEED THE FILE STATES, NOT THE ONE ITS IDENTIFIER GIVES, so a seed re-derived on load cannot pass. #1324 6a.
	TestEqual(TEXT("the Cataclysm order seed in the file"), Read->CataclysmOrderSeed,
		CataclysmSaveFixtures::CommittedCharacterOrderSeed);
	// TRUE AND NOT FALSE, the default, so a mark that was not read cannot pass. Issue #2688.
	TestTrue(TEXT("the Consumption mark in the file"), Read->bMarkedByConsumption);
	// THE BASIC ATTACK'S WEAPON, VERSION 19, a type and not None, the default, so a field that was not read cannot pass.
	// The skills page item of 2026-12-03.
	TestEqual(TEXT("the basic attack's weapon in the file"), Read->BasicAttackWeaponType, FName(TEXT("Greatsword")));
	// AND THE BUILD CAPTURED AT THE CROSSING, VERSION 6, read back field by field with values the record's own fields
	// do not hold (level 41 and not 42, Ferocity 9 and not 10, the Heavy key and not the Ultimate), so a build read
	// from the record's fields instead of its own cannot pass. Issue #2688.
	{
		const FCataclysmPlayerBuild& Build = Read->ConsumptionBuild;
		TestEqual(TEXT("the build holds one worn item"), Build.Worn.Num(), 1);
		if (Build.Worn.Num() == 1)
		{
			TestTrue(TEXT("in the first weapon slot, read by name"), Build.Worn[0].Slot == ECataclysmGearSlot::Weapon1);
			TestEqual(TEXT("the build's greatsword"), Build.Worn[0].Item.Base, FName(TEXT("Weapon_Greatsword")));
			TestEqual(TEXT("with its residue"), Build.Worn[0].Item.Residue, 2.5f);
		}
		TestEqual(TEXT("the build's level"), Build.Level, 41);
		TestEqual(TEXT("the build's class"), Build.ClassName, FString(TEXT("Masochist")));
		TestEqual(TEXT("the build's ferocity"), Build.SpentAttributePoints.Ferocity, 9);
		TestEqual(TEXT("the build's creation damage type"), Build.CreationDamageType, FName(TEXT("Void")));
		TestTrue(TEXT("the build's chosen skill, on the Heavy key"),
				 Build.SkillAssignment.Num() == 1 && Build.SkillAssignment[0].Slot == ECataclysmAbilitySlot::Heavy);
		TestEqual(TEXT("the build's passive points"), Build.PassiveAllocation.Nodes.Num(), 1);
		TestEqual(TEXT("the build's points besides gear"), Build.PassivePointsBesidesGear, 7);
	}
	// 2 AND NOT 1, the default, so a tier that was not read cannot pass. Issue #1472.
	TestEqual(TEXT("the difficulty tier in the file"), Read->DifficultyTier, 2);
	TestEqual(TEXT("the name in the file"), Read->CharacterName, FString(TEXT("Vesper")));
	TestEqual(TEXT("the identifier in the file"),
		Read->CharacterId.ToString(EGuidFormats::Digits),
		FString(TEXT("5C0B1A4E5B7F4D2E9A3C6F81D24E7B03")));
	TestEqual(TEXT("the lethality mode in the file"),
		static_cast<int32>(Read->Partition.Lethality),
		static_cast<int32>(ECataclysmLethality::Hardcore));
	TestEqual(TEXT("the population in the file"),
		static_cast<int32>(Read->Partition.Population),
		static_cast<int32>(ECataclysmPopulation::Online));
	TestFalse(TEXT("it is not Solo Self-Found"), Read->Partition.bSoloSelfFound);
	TestEqual(TEXT("the level in the file"), Read->Level, 42);
	TestEqual(TEXT("the experience in the file"), Read->Experience,
		static_cast<int64>(12884901888));
	TestEqual(TEXT("the kills in every run, issue #1833"), Read->LifetimeKills, 335500);
	TestEqual(TEXT("the residue in the file"), Read->CataclysmicResidue, 13.5f);

	if (Read->CarriedSlots.Num() != 2)
	{
		AddError(FString::Printf(TEXT("%d carried slots read, expected 2"), Read->CarriedSlots.Num()));
		return false;
	}

	TestEqual(TEXT("the gear's base"), Read->CarriedSlots[0].Item.Base, FName(TEXT("Circlet")));
	TestEqual(TEXT("the gear's affix count"), Read->CarriedSlots[0].Item.Affixes.Num(), 2);
	TestEqual(TEXT("the resistance affix names its damage type"),
		Read->CarriedSlots[0].Item.Affixes[1].DamageTypes.Num(), 1);
	TestEqual(TEXT("and that damage type is the one in the file"),
		Read->CarriedSlots[0].Item.Affixes[1].DamageTypes[0], FName(TEXT("Fire")));

	// THE CIRCLET'S ENCHANTMENT, added 2026-09-25 beside the worn gear so the
	// committed file shows an enchantment surviving, carried as well as worn.
	TestEqual(TEXT("the circlet states one enchantment"),
		Read->CarriedSlots[0].Item.EnchantmentCount, 1);
	if (TestEqual(TEXT("and carries it"), Read->CarriedSlots[0].Item.Enchantments.Num(), 1))
	{
		const FCataclysmRolledEnchantment& Enchantment = Read->CarriedSlots[0].Item.Enchantments[0];
		TestEqual(TEXT("its positive half"), Enchantment.Positive,
			FName(TEXT("Positive_Ultimate_has_1_3_additional_charges")));
		TestEqual(TEXT("its negative half"), Enchantment.Negative,
			FName(TEXT("Negative_Can_t_use_a_basic_attack")));
		TestEqual(TEXT("the positive roll"), Enchantment.PositiveRoll, 0.5f);
		TestEqual(TEXT("the negative roll"), Enchantment.NegativeRoll, 0.125f);
	}
	// THE MATERIAL STACK IS IN ITS OWN TAB SINCE VERSION 15 (issue #2849), and the cell it held until then is blank:
	// `CarriedSlots[1]` held 12 Whispering_Ash through version 14. Its gem, 3 Gem_Of_The_Viper at Superb and not the
	// Everyday default, is read too, so a reader that dropped either list cannot pass.
	TestTrue(TEXT("the cell the material stack left is blank"),
		Read->CarriedSlots[1].Material.IsNone() && Read->CarriedSlots[1].Quantity == 0
		&& Read->CarriedSlots[1].Item.Base.IsNone());
	if (TestEqual(TEXT("one material stack"), Read->CarriedMaterials.Num(), 1))
	{
		TestEqual(TEXT("the material stack's material"), Read->CarriedMaterials[0].Material, FName(TEXT("Whispering_Ash")));
		TestEqual(TEXT("the material stack"), Read->CarriedMaterials[0].Quantity, 12);
	}
	if (TestEqual(TEXT("one gem stack"), Read->CarriedGems.Num(), 1))
	{
		TestEqual(TEXT("the gem stack's gem"), Read->CarriedGems[0].Gem, FName(TEXT("Gem_Of_The_Viper")));
		TestEqual(TEXT("at Superb"), static_cast<int32>(Read->CarriedGems[0].GemRarity),
			static_cast<int32>(ECataclysmRarity::Superb));
		TestEqual(TEXT("the gem stack"), Read->CarriedGems[0].Quantity, 3);
	}

	// THE PRIVATE STASH IS EMPTY BECAUSE THIS CHARACTER IS NOT SOLO SELF-FOUND,
	// which is the design's rule rather than an accident of the fixture: an
	// ordinary character's stash lives in an account record.
	TestEqual(TEXT("a character that is not Solo Self-Found has no private stash"),
		Read->PrivateStash.Num(), 0);
	// ITS PRIVATE EMPIRE UPGRADE POINTS AND TREE ARE NOT ZERO, AND PLAY DOES NOT GIVE
	// IT THEM. Version 9 (issue #2741 slice 1c) put 12.75 points and Structural
	// Integrity at 3 in the file, so that a reader putting the defaults back is
	// caught, as version 8 put a gold of its own there; the fixtures README says
	// so. Until version 9 this said the character held no private points, 0.
	TestTrue(TEXT("its private empire upgrade points, a fraction"),
		Read->PrivateEmpireUpgradePoints == 12.75);
	TestEqual(TEXT("and its private tree's one node"),
		Read->PrivateEmpireTree.PointsIn(FName(TEXT("basic_0000000w"))), 3);
	// ITS SKILLS' EXPERIENCE, TWO ENTRIES AND FRACTIONS, which play does not give it either. Version 10 (issue #2764)
	// put them in the file so a reader putting back the empty default is caught; the fixtures README says so.
	const FCataclysmSkillExperience* Greatsword = Read->SkillExperience.FindByPredicate(
		[](const FCataclysmSkillExperience& Each) { return Each.SkillRow == FName(TEXT("War_Greatsword_Heavy")); });
	const FCataclysmSkillExperience* Greataxe = Read->SkillExperience.FindByPredicate(
		[](const FCataclysmSkillExperience& Each) { return Each.SkillRow == FName(TEXT("Demonic_Greataxe_Ultimate")); });
	TestEqual(TEXT("two skills' experience"), Read->SkillExperience.Num(), 2);
	TestTrue(TEXT("the Greatsword's Heavy at 37810.5, a fraction"), Greatsword && Greatsword->Experience == 37810.5);
	TestTrue(TEXT("and the Greataxe's Ultimate, whose weapon is off, at 1234.25"),
		Greataxe && Greataxe->Experience == 1234.25);

	// THE ATTRIBUTE ALLOCATION, which the v2 fixture is the reason for. Issue
	// #50. Read field by field rather than only as a total, because a reader
	// that put every count in the wrong attribute would still total 42.
	const FCataclysmAttributePoints& Points = Read->SpentAttributePoints;
	TestEqual(TEXT("the ferocity in the file"), Points.Ferocity, 10);
	TestEqual(TEXT("the constitution in the file"), Points.Constitution, 12);
	TestEqual(TEXT("the vitality in the file"), Points.Vitality, 20);
	TestEqual(TEXT("and nothing in agility"), Points.Agility, 0);

	// AND THE POINTS THE MAW ATE, a field of their own (2026-12-22).
	TestEqual(TEXT("three eaten in ferocity"), Read->EatenAttributePoints.Ferocity, 3);
	TestEqual(TEXT("one in luck"), Read->EatenAttributePoints.Luck, 1);
	TestEqual(TEXT("and none elsewhere"), Read->EatenAttributePoints.Total(), 4);

	// AND THE TOTAL IS THE CHARACTER'S LEVEL, which is not a coincidence in the
	// fixture: the design gives one attribute point per level, so a fully spent
	// level 42 character has spent exactly 42. A fixture that broke that rule
	// would be describing a character the game cannot produce.
	TestEqual(TEXT("a fully spent character has one point for every level"),
		Points.Total(), Read->Level);

	// AND THE CHOSEN SKILL, added 2026-10-25 for issue #837 layer 3: a heavy attack chosen for the Ultimate key, read
	// back by its slot's NAME into the right key and by its row.
	if (TestEqual(TEXT("the file states one chosen skill"), Read->SkillAssignment.Num(), 1))
	{
		TestTrue(TEXT("it is on the Ultimate key, read by the slot's name"),
			Read->SkillAssignment[0].Slot == ECataclysmAbilitySlot::Ultimate);
		TestEqual(TEXT("and it is the War Greatsword's heavy attack"), Read->SkillAssignment[0].SkillRow,
			FName(TEXT("War_Greatsword_Heavy")));
	}

	return true;
}

/**
 * The run fixture keeps the floor as it stood, which is what section 6 is for.
 *
 * THE BOSS'S HEALTH IS THE POINT OF THE WHOLE FEATURE. The project owner set the
 * rule on 2026-08-20: a Hardcore character must not be able to leave a losing
 * boss fight by closing the game, so a boss comes back at the health it had.
 * `RarityStep` 4 is the first boss rung.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFixtureKeepsTheFloor,
	"Cataclysm.SaveRecords.TheCommittedRunFileKeepsTheFloorAndTheDamageDoneToIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFixtureKeepsTheFloor::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
		Text, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));

	if (Read == nullptr)
	{
		AddError(FString::Printf(TEXT("Run_v23.json would not load: %s -- %s"),
			FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}

	TestEqual(TEXT("the day"), Read->Day, 118);

	// AND THE PART OF A DAY THE FIXTURE CARRIES. Issue #1299 added `PartialDay`
	// and this file gained it under the exception documented in
	// `game/Tests/SaveFixtures/README.md`: nothing has ever loaded a save, so no
	// file this fixture describes exists on anybody's disk and it may be edited
	// to match a field its record gained.
	//
	// A QUARTER RATHER THAN ZERO, DELIBERATELY. Zero is the field's default, so a
	// fixture holding zero would pass whether the field was read or not. That the
	// value is absent from a file at all is covered separately, by
	// `AFileWithoutThePartOfADayStillLoads` below.
	TestEqual(TEXT("and the part of a day it carries"),
		Read->PartialDay, 0.25f, 0.0001f);

	// AND THE WHOLE DAYS A WALK OWES, since 2026-10-24. Thirteen rather than the
	// default nought, for the reason the quarter above is not zero.
	TestEqual(TEXT("and the days the walk owes"), Read->DaysOwed, 13);

	TestTrue(TEXT("somebody is on a floor"), Read->Floor.IsOccupied());
	TestEqual(TEXT("which floor"), Read->Floor.Floor, 6);
	TestEqual(TEXT("which dungeon"), Read->Floor.Dungeon, FName(TEXT("Hell_On_Earth")));

	if (Read->Floor.Creatures.Num() != 2)
	{
		AddError(FString::Printf(TEXT("%d creatures read, expected 2"), Read->Floor.Creatures.Num()));
		return false;
	}

	const FCataclysmSavedCreature& Boss = Read->Floor.Creatures[0];
	TestEqual(TEXT("the boss's archetype"), Boss.ArchetypeRow, FName(TEXT("Brute")));
	TestEqual(TEXT("the boss's rung on the rarity ladder"), Boss.RarityStep, 4);
	TestEqual(TEXT("the boss keeps every point taken off it"), Boss.Health, 812.25f);
	TestEqual(TEXT("the boss's modifier"), Boss.ModifierRows.Num(), 1);
	TestEqual(TEXT("and which modifier it is"), Boss.ModifierRows[0],
		FName(TEXT("Demonic_Hellfire_Aura")));
	TestEqual(TEXT("where the boss was standing"), Boss.Location, FVector(1250.5, -640.25, 96.0));
	// AND WHOM IT FOLLOWS, since 2026-12-21: the thrall beside it, the second of the two. Neither value is the default.
	TestTrue(TEXT("that it follows a thrall"), Boss.bFollowsAThrall);
	TestEqual(TEXT("and which record that thrall is"), Boss.CommandersRecord, 1);
	TestTrue(TEXT("CONTROL: the second creature is a thrall"), Read->Floor.Creatures[1].bCommandedByThePlayer);
	TestFalse(TEXT("CONTROL: and follows none"), Read->Floor.Creatures[1].bFollowsAThrall);
	// AND WHAT FEEDING DARK HAS NOTED OF ITS HEALTH, since 2026-12-22: not the default, which the second holds.
	TestEqual(TEXT("the lowest share of its health a Feeding Dark has noted"),
		Boss.LowestHealthNotedForFeedingDark, 62.5f);
	TestEqual(TEXT("CONTROL: none has noted the second's"),
		Read->Floor.Creatures[1].LowestHealthNotedForFeedingDark, 100.0f);
	// AND WHICH OF ITS KIND'S BODIES IT WEARS, since 2026-12-23: the seventh, and none chosen for the second.
	TestEqual(TEXT("which body the boss wears"), Boss.WhichBody, 6);
	TestEqual(TEXT("CONTROL: the second has chosen none"), Read->Floor.Creatures[1].WhichBody, -1);
	if (TestEqual(TEXT("the minion's record"), Read->Floor.Minions.Num(), 1))
	{
		TestEqual(TEXT("what chose the minion's body"), Read->Floor.Minions[0].BodyNumber, static_cast<int64>(3));
	}

	if (Read->Floor.Characters.Num() != 1)
	{
		AddError(TEXT("the character's placement did not read"));
		return false;
	}
	TestEqual(TEXT("the character's health"), Read->Floor.Characters[0].Health, 318.75f);
	TestEqual(TEXT("the character's mana"), Read->Floor.Characters[0].Mana, 82.5f);
	TestEqual(TEXT("the character's energy shield"),
		Read->Floor.Characters[0].EnergyShield, 25.0f);

	// AN ITEM AND A GOLD PILE LEFT ON THE FLOOR. `Run_v7.json` added the pile, 37 gold, when the run record went to
	// version 7 (issue #2742); the item beside it holds no gold.
	if (Read->Floor.GroundItems.Num() != 2)
	{
		AddError(FString::Printf(TEXT("%d things on the floor read, expected an item and a gold pile"),
			Read->Floor.GroundItems.Num()));
		return false;
	}
	TestEqual(TEXT("an item left on the floor"), Read->Floor.GroundItems[0].Item.Base, FName(TEXT("Circlet")));
	TestEqual(TEXT("holding no gold"), Read->Floor.GroundItems[0].Gold, 0);
	TestEqual(TEXT("and a pile of 37 gold beside it"), Read->Floor.GroundItems[1].Gold, 37);

	return true;
}

/**
 * A run file written from 2026-12-26 to 2026-12-30 holds two values of a rule that is gone: the last day with a Quest
 * dungeon, and who opened one after a long wait. It loads, and reads as the same run without them.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunWithTheLongWaitLoads,
	"Cataclysm.SaveRecords.ARunFileWithTheRemovedLongWaitForAQuestDungeonStillLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunWithTheLongWaitLoads::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	const TSharedPtr<FJsonObject> Json = CataclysmSaveFixtures::Parse(Text);
	const TSharedPtr<FJsonObject>* Away = nullptr;
	if (!Json.IsValid() || !Json->TryGetObjectField(TEXT("LastDaysAway"), Away))
	{
		AddError(TEXT("Run_v23.json has no LastDaysAway object, so this test would prove nothing"));
		return false;
	}
	TArray<TSharedPtr<FJsonValue>> OpenedOne;
	OpenedOne.Add(MakeShared<FJsonValueString>(TEXT("Void")));
	(*Away)->SetArrayField(TEXT("QuestAfterALongWait"), OpenedOne);
	Json->SetNumberField(TEXT("LastDayWithAQuestDungeon"), 101);
	FString WithThem;
	FJsonSerializer::Serialize(Json.ToSharedRef(), TJsonWriterFactory<>::Create(&WithThem));

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
		WithThem, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
	FString Again;
	if (Read == nullptr || !FCataclysmSaveStorage::ToJson(Read, Again, Message))
	{
		AddError(FString::Printf(TEXT("the file with the two values would not load and be written: %s -- %s"),
			FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}
	FString Where;
	const bool bSame =
		CataclysmSaveFixtures::SameObject(CataclysmSaveFixtures::Parse(Text), CataclysmSaveFixtures::Parse(Again), Where);
	TestTrue(FString::Printf(TEXT("it is the run the file without them holds; differing at '%s'"), *Where), bSame);
	return true;
}

/**
 * A file that predates a field still loads, and the field takes its default.
 *
 * WHAT THIS IS THE TEST FOR. Issue #1299 added `UCataclysmRunSave::PartialDay`
 * WITHOUT bumping the schema version, on the strength of
 * `docs/Save_System_Design.md` section 5: "Adding a field with a sensible default
 * is not a version bump -- `UPROPERTY(SaveGame)` already handles a missing field
 * by leaving the default." That is a claim about what the engine does, and this
 * is what makes it a tested claim rather than an asserted one.
 *
 * IT BUILDS THE OLD SHAPE RATHER THAN READING A COMMITTED FILE, and it has to.
 * `Run_v1.json` gained the field under the exception in
 * `game/Tests/SaveFixtures/README.md`, and
 * `Cataclysm.SaveRecords.EveryFixtureHoldsEveryFieldItsRecordWrites` requires
 * every fixture to hold every field its record writes -- so no committed fixture
 * can be missing one. Taking the fixture and removing the line is the only way
 * to have a file in the shape a player's disk would hold.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFileWithoutThePartOfADay,
	"Cataclysm.SaveRecords.AFileWithoutThePartOfADayStillLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFileWithoutThePartOfADay::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}

	// THE CONTROL. If the line were not there, removing it would do nothing and
	// the assertion below would pass for the wrong reason.
	const FString Line = TEXT("\t\"PartialDay\": 0.25,\r\n");
	const FString Alternate = TEXT("\t\"PartialDay\": 0.25,\n");

	FString Older = Text;
	if (Older.Contains(Line))
	{
		Older = Older.Replace(*Line, TEXT(""));
	}
	else if (Older.Contains(Alternate))
	{
		Older = Older.Replace(*Alternate, TEXT(""));
	}
	else
	{
		AddError(TEXT("Run_v23.json no longer carries a PartialDay line to "
					  "remove, so this test would prove nothing. If the field "
					  "was renamed, rename it here."));
		return false;
	}

	if (!TestFalse(TEXT("the older shape really is missing the field"),
				   Older.Contains(TEXT("PartialDay"))))
	{
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(
		FCataclysmSaveStorage::FromJson(Older, UCataclysmRunSave::StaticClass(),
										GetTransientPackage(), Result, Message));

	// IT LOADS AT ALL, which is the half a player would notice. A missing field
	// that refused the file would lose the whole save rather than one number.
	if (!TestNotNull(TEXT("a file without the field still loads"), Read))
	{
		AddError(FString::Printf(TEXT("it was refused: %s -- %s"),
			FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}

	TestEqual(TEXT("and the missing field takes its default"),
		Read->PartialDay, 0.0f, 0.0001f);

	// AND NOTHING ELSE WAS LOST WITH IT. A load that quietly dropped the rest of
	// the record would also satisfy the two lines above.
	TestEqual(TEXT("the day still reads"), Read->Day, 118);
	TestTrue(TEXT("and somebody is still on a floor"), Read->Floor.IsOccupied());
	TestEqual(TEXT("on the floor the file names"), Read->Floor.Floor, 6);

	return true;
}

/**
 * The committed run file's surge schedule reads into the fields it names.
 *
 * NOT THE SAME QUESTION AS THE COMPLETENESS CHECK, and this is the record where
 * the difference bites hardest. That test loads a fixture, writes it back out and
 * compares -- so it catches a field the fixture has forgotten, but two integer
 * fields whose values were swapped agree with themselves perfectly and pass it.
 * `SurgeIndex` and `SurgesFired` are two integers side by side that mean
 * different things, and reading them back one at a time is the only thing that
 * would notice.
 *
 * SO THE FIXTURE HOLDS 7 AND 9 RATHER THAN THE SAME NUMBER TWICE, and every one
 * of the six values differs from its field's default. See
 * `game/Tests/SaveFixtures/README.md`.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFixtureKeepsTheSchedule,
	"Cataclysm.SaveRecords.TheCommittedRunFileKeepsTheSurgeSchedule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFixtureKeepsTheSchedule::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(
		FCataclysmSaveStorage::FromJson(Text, UCataclysmRunSave::StaticClass(),
										GetTransientPackage(), Result, Message));

	if (Read == nullptr)
	{
		AddError(FString::Printf(TEXT("Run_v23.json would not load: %s -- %s"),
			FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}

	// THE ENUM BY NAME, WHICH IS HOW THE FILE SPELLS IT. A mode read as its
	// default would be `Static`, and the file says `Both`.
	TestEqual(TEXT("the escalation the run is played under"),
			  static_cast<uint8>(Read->SurgeMode),
			  static_cast<uint8>(ECataclysmSurgeMode::Both));

	TestEqual(TEXT("the lethality rung"), Read->SurgeLethalityRung, 2);

	// TWO COUNTS THAT ARE NOT THE SAME NUMBER, on purpose. Swap them and one of
	// these two lines fails; make them equal and neither could.
	TestEqual(TEXT("how far escalation has got"), Read->SurgeIndex, 7);
	TestEqual(TEXT("how many waves have landed"), Read->SurgesFired, 9);

	TestEqual(TEXT("which day the next wave is due on"), Read->NextSurgeDay,
			  122.5f, 0.0001f);

	// AND WHERE THE RUN'S CHANCE HAD GOT TO. A position in a sequence rather
	// than a seed somebody chose; see `UCataclysmRunSave::RandomStreamSeed`.
	TestEqual(TEXT("where the run's chance had got to"),
			  Read->RandomStreamSeed, 1743984213);

	// AND THE KILLS MADE THIS RUN. Issue #1833, the kill counter.
	TestEqual(TEXT("the kills this run"), Read->RunKills, 1234);

	return true;
}


/**
 * A save written before the surge schedule existed still loads.
 *
 * THE SAME CLAIM `AFileWithoutThePartOfADayStillLoads` MAKES, PUT TO A DIFFERENT
 * KIND OF FIELD. That test covers one float. `SurgeMode` is an enum, and an enum
 * property missing from the JSON is a different path through the reader from a
 * missing number -- a reader that refused it, or that left the property
 * uninitialised rather than at its declared default, would satisfy that test and
 * fail this one.
 *
 * IT BUILDS THE OLD SHAPE RATHER THAN READING A COMMITTED FILE, and it has to:
 * `Cataclysm.SaveRecords.EveryFixtureHoldsEveryFieldItsRecordWrites` requires
 * every fixture to hold every field its record writes, so no committed file can
 * be missing one.
 *
 * WHAT IT IS EVIDENCE FOR is the reason issue #1307 added six fields at schema
 * version 1 with no migration step. `docs/Save_System_Design.md` section 5 says
 * "adding a field with a sensible default is not a version bump", which is a
 * claim about what the engine does; this is what makes it a tested claim.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFileWithoutTheSchedule,
	"Cataclysm.SaveRecords.AFileWithoutTheSurgeScheduleStillLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFileWithoutTheSchedule::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}

	// EACH LINE EXACTLY AS THE FILE SPELLS IT, so that a renamed field fails
	// here with a message saying so rather than quietly removing nothing and
	// leaving the assertions below to pass for the wrong reason.
	const TArray<TPair<FString, FString>> Lines = {
		{ TEXT("SurgeMode"), TEXT("\"Both\"") },
		{ TEXT("SurgeLethalityRung"), TEXT("2") },
		{ TEXT("SurgeIndex"), TEXT("7") },
		{ TEXT("SurgesFired"), TEXT("9") },
		{ TEXT("NextSurgeDay"), TEXT("122.5") },
		{ TEXT("RandomStreamSeed"), TEXT("1743984213") },
	};

	FString Older = Text;
	for (const TPair<FString, FString>& Field : Lines)
	{
		const FString Line = FString::Printf(TEXT("\t\"%s\": %s,"), *Field.Key,
											 *Field.Value);

		bool bRemoved = false;
		for (const TCHAR* Ending : { TEXT("\r\n"), TEXT("\n") })
		{
			const FString Whole = Line + Ending;
			if (Older.Contains(Whole))
			{
				Older = Older.Replace(*Whole, TEXT(""));
				bRemoved = true;
				break;
			}
		}

		if (!bRemoved)
		{
			AddError(FString::Printf(
				TEXT("Run_v23.json no longer carries the line `%s`, so this test "
					 "would prove nothing. If the field was renamed or its value "
					 "changed, change it here too."), *Line));
			return false;
		}

		if (!TestFalse(*FString::Printf(TEXT("%s really is gone"), *Field.Key),
					   Older.Contains(Field.Key)))
		{
			return false;
		}
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(
		FCataclysmSaveStorage::FromJson(Older, UCataclysmRunSave::StaticClass(),
										GetTransientPackage(), Result, Message));

	// IT LOADS AT ALL, which is the half a player would notice. A missing field
	// that refused the file would lose the whole save rather than six numbers.
	if (!TestNotNull(TEXT("a file without the schedule still loads"), Read))
	{
		AddError(FString::Printf(TEXT("it was refused: %s -- %s"),
			FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}

	TestEqual(TEXT("the missing mode takes its default"),
			  static_cast<uint8>(Read->SurgeMode),
			  static_cast<uint8>(ECataclysmSurgeMode::Static));
	TestEqual(TEXT("the missing lethality rung"), Read->SurgeLethalityRung, 0);
	TestEqual(TEXT("the missing surge index"), Read->SurgeIndex, 0);
	TestEqual(TEXT("the missing wave count"), Read->SurgesFired, 0);
	TestEqual(TEXT("the missing due day"), Read->NextSurgeDay, 0.0f, 0.0001f);
	TestEqual(TEXT("and the missing stream position"), Read->RandomStreamSeed, 0);

	// AND NOTHING ELSE WENT WITH THEM. A load that quietly dropped the rest of
	// the record would also satisfy every line above.
	TestEqual(TEXT("the day still reads"), Read->Day, 118);
	TestEqual(TEXT("the cities still read"), Read->Cities.Num(), 2);
	TestEqual(TEXT("the dungeons still read"), Read->Dungeons.Num(), 1);
	TestTrue(TEXT("and somebody is still on a floor"), Read->Floor.IsOccupied());

	return true;
}


// ---------------------------------------------------------------------------
// Worn gear in the character record. Recorded on issue #753 as a
// precondition for loading: the record had no field for it.
// ---------------------------------------------------------------------------

/**
 * The committed character file's worn gear reads back entry by entry.
 *
 * SEPARATE FROM THE COMPLETENESS CHECK, which a field re-defaulted identically on
 * both sides would pass. THE SECOND ENTRY IS IN Ring3 ON PURPOSE: an entry read
 * back by position would land in the first slot whatever the file said, so a
 * slot other than the first is what shows the NAME was kept.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveCharacterFixtureKeepsWornGear,
	"Cataclysm.SaveRecords.TheCommittedCharacterFileKeepsItsWornGear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveCharacterFixtureKeepsWornGear::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Character_v19.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmCharacterSave* Read = Cast<UCataclysmCharacterSave>(FCataclysmSaveStorage::FromJson(
		Text, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (Read == nullptr)
	{
		AddError(FString::Printf(TEXT("Character_v19.json would not load: %s -- %s"),
			FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}

	if (!TestEqual(TEXT("two worn items are read"), Read->WornGear.Num(), 2))
	{
		return false;
	}

	const FCataclysmWornItem& Weapon = Read->WornGear[0];
	TestEqual(TEXT("the first is worn in Weapon1"),
		static_cast<int32>(Weapon.Slot), static_cast<int32>(ECataclysmGearSlot::Weapon1));
	TestEqual(TEXT("and is the greatsword"), Weapon.Item.Base, FName(TEXT("Weapon_Greatsword")));
	TestEqual(TEXT("at gear level 9"), Weapon.Item.GearLevel, 9);
	TestTrue(TEXT("carrying the damage type Void alone"),
		Weapon.Item.DamageTypes.Num() == 1 && Weapon.Item.DamageTypes[0] == FName(TEXT("Void")));
	if (TestEqual(TEXT("with one affix"), Weapon.Item.Affixes.Num(), 1))
	{
		TestEqual(TEXT("the affix in the file"), Weapon.Item.Affixes[0].Affix,
			FName(TEXT("Stat_Flat_maximum_health")));
		TestEqual(TEXT("at tier 4"), Weapon.Item.Affixes[0].Tier, 4);
		TestEqual(TEXT("rolled at a half"), Weapon.Item.Affixes[0].Roll, 0.5f);
	}
	TestEqual(TEXT("with 3 sockets"), Weapon.Item.Sockets.Num(), 3);
	TestEqual(TEXT("and 2.5 residue"), Weapon.Item.Residue, 2.5f);
	TestEqual(TEXT("and 123456 kills, issue #1833"), Weapon.Item.Kills, 123456);

	// AND ONE ENCHANTMENT, every field of it away from its default, so a worn
	// item's enchantment is shown to survive rather than be re-defaulted.
	TestEqual(TEXT("the greatsword states one enchantment"), Weapon.Item.EnchantmentCount, 1);
	if (TestEqual(TEXT("and carries it"), Weapon.Item.Enchantments.Num(), 1))
	{
		const FCataclysmRolledEnchantment& Enchantment = Weapon.Item.Enchantments[0];
		TestEqual(TEXT("its positive half"), Enchantment.Positive,
			FName(TEXT("Positive_Additional_100_300_crit_multiplier")));
		TestEqual(TEXT("its negative half"), Enchantment.Negative,
			FName(TEXT("Negative_80_99_of_your_health_is_reserved")));
		TestEqual(TEXT("the positive roll"), Enchantment.PositiveRoll, 0.75f);
		TestEqual(TEXT("the negative roll"), Enchantment.NegativeRoll, 0.25f);
	}

	const FCataclysmWornItem& Ring = Read->WornGear[1];
	TestEqual(TEXT("the second is worn in Ring3, by name"),
		static_cast<int32>(Ring.Slot), static_cast<int32>(ECataclysmGearSlot::Ring3));
	TestEqual(TEXT("and is the ring"), Ring.Item.Base, FName(TEXT("Ring_Band")));
	TestEqual(TEXT("at gear level 3"), Ring.Item.GearLevel, 3);
	TestEqual(TEXT("with 0.25 residue"), Ring.Item.Residue, 0.25f);
	return true;
}

/**
 * A real player's worn gear is written into its record, each item with the
 * slot it is worn in. Nothing worn writes nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveWritesWornGear,
	"Cataclysm.SaveRecords.AWornItemIsWrittenWithItsSlotByName",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveWritesWornGear::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>(
		FVector::ZeroVector, FRotator::ZeroRotator);
	if (!State || !Controller || !Player)
	{
		AddError(TEXT("A possessed player could not be built."));
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);
	UCataclysmEquipmentComponent* Equipment = Player->GetEquipment();
	if (!TestNotNull(TEXT("the player has equipment"), Equipment))
	{
		return false;
	}

	// IT STARTS HOLDING A GREATAXE, so everything comes off first.
	Equipment->UnequipEverything();
	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	TestTrue(TEXT("a character's record is written"),
		FCataclysmSaveGather::CharacterFrom(*Player, *Record));
	TestEqual(TEXT("wearing nothing writes nothing"), Record->WornGear.Num(), 0);

	FCataclysmItem Greatsword;
	Greatsword.Base = FName(TEXT("Weapon_Greatsword"));
	Greatsword.GearLevel = 9;
	FCataclysmRolledAffix Rolled;
	Rolled.Affix = FName(TEXT("Stat_Flat_maximum_health"));
	Rolled.Tier = 4;
	Rolled.Roll = 0.5f;
	Greatsword.Affixes.Add(Rolled);
	FCataclysmItem Ring;
	Ring.Base = FName(TEXT("Ring_Band"));
	Ring.GearLevel = 3;

	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;
	Equipment->EquipInto(Greatsword, ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
	Equipment->EquipInto(Ring, ECataclysmGearSlot::Ring3, Removed, AlsoRemoved);
	if (!TestEqual(TEXT("both are worn"), Equipment->NumEquipped(), 2))
	{
		return false;
	}

	FCataclysmSaveGather::CharacterFrom(*Player, *Record);
	if (!TestEqual(TEXT("two worn items are written"), Record->WornGear.Num(), 2))
	{
		return false;
	}
	const FCataclysmWornItem* InWeapon1 = Record->WornGear.FindByPredicate(
		[](const FCataclysmWornItem& Entry) { return Entry.Slot == ECataclysmGearSlot::Weapon1; });
	const FCataclysmWornItem* InRing3 = Record->WornGear.FindByPredicate(
		[](const FCataclysmWornItem& Entry) { return Entry.Slot == ECataclysmGearSlot::Ring3; });
	if (!TestNotNull(TEXT("an entry names Weapon1"), InWeapon1)
		|| !TestNotNull(TEXT("and one names Ring3"), InRing3))
	{
		return false;
	}
	TestEqual(TEXT("the greatsword is written against Weapon1"),
		InWeapon1->Item.Base, FName(TEXT("Weapon_Greatsword")));
	TestEqual(TEXT("with its gear level"), InWeapon1->Item.GearLevel, 9);
	TestTrue(TEXT("and its affix"), InWeapon1->Item.Affixes.Num() == 1
		&& InWeapon1->Item.Affixes[0].Affix == FName(TEXT("Stat_Flat_maximum_health")));
	TestEqual(TEXT("the ring is written against Ring3"),
		InRing3->Item.Base, FName(TEXT("Ring_Band")));
	return true;
}

/**
 * The committed run file says its floor is the dark floor, and which floor the player fell from.
 *
 * READ BACK ONE AT A TIME, for the reason `TheCommittedRunFileKeepsTheSurgeSchedule` gives: the completeness check
 * loads the fixture, writes it back and compares, so two whole numbers written into one another agree with
 * themselves and pass it. The floor's number is 6 and the floor fallen from is 5, so a swap of the two is seen
 * here. Issues #1820 and #41, 2026-10-09.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFixtureKeepsTheDarkFloor,
	"Cataclysm.SaveRecords.TheCommittedRunFileKeepsTheDarkFloorAndTheFloorFallenFrom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFixtureKeepsTheDarkFloor::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(
		FCataclysmSaveStorage::FromJson(Text, UCataclysmRunSave::StaticClass(),
										GetTransientPackage(), Result, Message));
	if (Read == nullptr)
	{
		AddError(FString::Printf(TEXT("Run_v23.json would not load: %s -- %s"),
			FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}

	TestTrue(TEXT("the file's floor is the dark floor"), Read->Floor.bOnTheDarkFloor);
	TestEqual(TEXT("the floor fallen from"), Read->Floor.DarkFloorFellFrom, 5);
	TestEqual(TEXT("the floor's own number, which is not the floor fallen from"), Read->Floor.Floor, 6);
	return true;
}

/**
 * A run file written before the dark floor's two fields existed still loads, and reads as not on the dark floor.
 *
 * THE SAME SHAPE AS `AFileWithoutThePartOfADayStillLoads`, and for its reason: the two fields were added without a
 * schema version bump, on `docs/Save_System_Design.md` section 5, and no committed fixture can be missing a field
 * its record writes. So this takes the fixture and removes the two lines. The fixture holds true and 5, so a file
 * that read them from anywhere else than their defaults would be seen. Issues #1820 and #41, 2026-10-09.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFileWithoutTheDarkFloor,
	"Cataclysm.SaveRecords.AFileWithoutTheDarkFloorStillLoadsAsNotOnIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFileWithoutTheDarkFloor::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}

	// THE CONTROL. If the lines were not there, removing them would do nothing and the assertions below would pass
	// for the wrong reason. Either line ending, as the fixture may be checked out with either.
	const FString Lines = TEXT("\t\t\"bOnTheDarkFloor\": true,\r\n\t\t\"DarkFloorFellFrom\": 5,\r\n");
	const FString Alternate = TEXT("\t\t\"bOnTheDarkFloor\": true,\n\t\t\"DarkFloorFellFrom\": 5,\n");

	FString Older = Text;
	if (Older.Contains(Lines))
	{
		Older = Older.Replace(*Lines, TEXT(""));
	}
	else if (Older.Contains(Alternate))
	{
		Older = Older.Replace(*Alternate, TEXT(""));
	}
	else
	{
		AddError(TEXT("Run_v23.json no longer carries the two dark floor lines to remove, so this test would prove "
					  "nothing. If a field was renamed, rename it here."));
		return false;
	}
	if (!TestFalse(TEXT("set-up: the older shape really is missing both fields"),
				   Older.Contains(TEXT("bOnTheDarkFloor")) || Older.Contains(TEXT("DarkFloorFellFrom"))))
	{
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(
		FCataclysmSaveStorage::FromJson(Older, UCataclysmRunSave::StaticClass(),
										GetTransientPackage(), Result, Message));
	if (Read == nullptr)
	{
		AddError(FString::Printf(TEXT("a run file without the dark floor's fields would not load: %s -- %s"),
			FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}

	TestFalse(TEXT("a file without the fields reads as not on the dark floor"), Read->Floor.bOnTheDarkFloor);
	TestEqual(TEXT("and with no floor fallen from"), Read->Floor.DarkFloorFellFrom, 0);
	TestEqual(TEXT("and it still reads its floor's number"), Read->Floor.Floor, 6);
	return true;
}

/**
 * A RUN FILE WRITTEN BEFORE MINIONS WERE SAVED STILL LOADS, with no minions and nothing refused. The owner's current
 * save is such a file. `FCataclysmSavedFloor::Minions` was added on 2026-12-04 WITHOUT raising the run record's
 * version, under the coordinating session's ruling of that day that a field added with a default raises none, so a
 * version 23 file may or may not hold it, and both must load.
 *
 * It goes through `FCataclysmSaveStorage::FromJson`, the storage's own read with its version and shape checks, which
 * `Cataclysm.SaveLoad.AFloorRecordWrittenBeforeMinionsWereSavedReadsBackWithNone` (one floor record, read with the
 * JSON converter) does not. Built from the committed file with the key taken out, as
 * `AFileWithoutThePartOfADayStillLoads` is, because `EveryFixtureHoldsEveryFieldItsRecordWrites` lets no committed
 * file lack it. Parsed and written back rather than a line removed, because the minion list spans many lines.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFileWithoutMinions,
	"Cataclysm.SaveRecords.ARunFileWithoutMinionsStillLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFileWithoutMinions::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}

	const TSharedPtr<FJsonObject> Json = CataclysmSaveFixtures::Parse(Text);
	const TSharedPtr<FJsonObject>* Floor = nullptr;
	if (!Json.IsValid() || !Json->TryGetObjectField(TEXT("Floor"), Floor) || Floor == nullptr || !Floor->IsValid())
	{
		AddError(TEXT("Run_v23.json has no Floor object, so this test would prove nothing"));
		return false;
	}

	// THE CONTROL. If the committed file held no minion, taking the key out would change nothing and the empty list
	// below would pass for the wrong reason.
	const TArray<TSharedPtr<FJsonValue>>* Minions = nullptr;
	if (!TestTrue(TEXT("CONTROL: the committed file holds a minion list"),
				  (*Floor)->TryGetArrayField(TEXT("Minions"), Minions) && Minions != nullptr)
		|| !TestEqual(TEXT("CONTROL: with one minion in it"), Minions->Num(), 1))
	{
		return false;
	}
	(*Floor)->RemoveField(TEXT("Minions"));

	FString Older;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Older);
	if (!TestTrue(TEXT("set-up: the file without the key was written back to text"),
				  FJsonSerializer::Serialize(Json.ToSharedRef(), Writer)))
	{
		return false;
	}
	if (!TestFalse(TEXT("the older shape really is missing the key"), Older.Contains(TEXT("\"Minions\""))))
	{
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(
		FCataclysmSaveStorage::FromJson(Older, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result,
										Message));
	AddInfo(FString::Printf(TEXT("RUN FILE WITHOUT MINIONS: %s -- %s; %d minions"),
							FCataclysmSaveStorage::Describe(Result), *Message, Read ? Read->Floor.Minions.Num() : -1));

	// IT LOADS AT ALL, which is the half a player would notice: a refused file loses the whole save.
	if (!TestNotNull(TEXT("a run file without the key still loads"), Read))
	{
		return false;
	}
	TestEqual(TEXT("and nothing was refused"), static_cast<int32>(Result),
			  static_cast<int32>(ECataclysmSaveLoadResult::Loaded));
	TestEqual(TEXT("the floor holds no minions"), Read->Floor.Minions.Num(), 0);

	// AND NOTHING ELSE WAS LOST WITH IT.
	TestEqual(TEXT("the day still reads"), Read->Day, 118);
	TestEqual(TEXT("on the floor the file names"), Read->Floor.Floor, 6);
	TestEqual(TEXT("with its two creatures"), Read->Floor.Creatures.Num(), 2);
	TestEqual(TEXT("and its one character placement"), Read->Floor.Characters.Num(), 1);
	return true;
}

/**
 * A run file written before 2026-12-22 still loads, and no Feeding Dark has noted the health of any creature in it.
 * `FCataclysmSavedCreature::LowestHealthNotedForFeedingDark` was added without raising the run record's version, under
 * the ruling the test above gives. Built from the committed file with the key taken out of each creature.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFileWithoutFeedingDark,
	"Cataclysm.SaveRecords.ARunFileWithoutWhatFeedingDarkNotedStillLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFileWithoutFeedingDark::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	const TSharedPtr<FJsonObject> Json = CataclysmSaveFixtures::Parse(Text);
	const TSharedPtr<FJsonObject>* Floor = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Creatures = nullptr;
	if (!Json.IsValid() || !Json->TryGetObjectField(TEXT("Floor"), Floor)
		|| !(*Floor)->TryGetArrayField(TEXT("Creatures"), Creatures))
	{
		AddError(TEXT("Run_v23.json has no creatures, so this test would prove nothing"));
		return false;
	}
	const TCHAR* const Key = TEXT("LowestHealthNotedForFeedingDark");
	int32 Taken = 0;
	for (const TSharedPtr<FJsonValue>& Creature : *Creatures)
	{
		Taken += Creature->AsObject()->HasField(Key) ? 1 : 0;
		Creature->AsObject()->RemoveField(Key);
	}
	FString Older;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Older);
	if (!TestEqual(TEXT("CONTROL: both creatures of the committed file held the key"), Taken, 2)
		|| !TestTrue(TEXT("set-up: the file without it was written back to text"),
					 FJsonSerializer::Serialize(Json.ToSharedRef(), Writer))
		|| !TestFalse(TEXT("the older shape really is missing the key"), Older.Contains(Key)))
	{
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
		Older, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!TestNotNull(FString::Printf(TEXT("a run file without the key still loads (%s)"), *Message), Read)
		|| !TestEqual(TEXT("with its two creatures"), Read->Floor.Creatures.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("and none of the first one's health is noted"),
			  Read->Floor.Creatures[0].LowestHealthNotedForFeedingDark, 100.0f);
	TestEqual(TEXT("whose health still reads"), Read->Floor.Creatures[0].Health, 812.25f);
	return true;
}

/**
 * A RUN FILE WRITTEN BEFORE A CREATURE AND A MINION SAID WHICH BODY THEY WEAR STILL LOADS. `FCataclysmSavedCreature::WhichBody` and
 * `FCataclysmSavedMinion::BodyNumber` were added on 2026-12-23 without raising the run record's version, under the ruling above. Built
 * from the committed file with both keys taken out.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFileWithoutBodies,
	"Cataclysm.SaveRecords.ARunFileWithoutWhichBodyEachWearsStillLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFileWithoutBodies::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	const TSharedPtr<FJsonObject> Json = CataclysmSaveFixtures::Parse(Text);
	const TSharedPtr<FJsonObject>* Floor = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Creatures = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Minions = nullptr;
	if (!Json.IsValid() || !Json->TryGetObjectField(TEXT("Floor"), Floor)
		|| !(*Floor)->TryGetArrayField(TEXT("Creatures"), Creatures) || !(*Floor)->TryGetArrayField(TEXT("Minions"), Minions))
	{
		AddError(TEXT("Run_v23.json has no creatures or no minions, so this test would prove nothing"));
		return false;
	}
	int32 Taken = 0;
	const auto TakeOut = [&Taken](const TArray<TSharedPtr<FJsonValue>>& From, const TCHAR* Key)
	{
		for (const TSharedPtr<FJsonValue>& Each : From)
		{
			Taken += Each->AsObject()->HasField(Key) ? 1 : 0;
			Each->AsObject()->RemoveField(Key);
		}
	};
	TakeOut(*Creatures, TEXT("WhichBody"));
	TakeOut(*Minions, TEXT("BodyNumber"));
	FString Older;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Older);
	if (!TestEqual(TEXT("CONTROL: two creatures and one minion of the committed file held the key"), Taken, 3)
		|| !TestTrue(TEXT("set-up: the file without them was written back to text"),
					 FJsonSerializer::Serialize(Json.ToSharedRef(), Writer))
		|| !TestFalse(TEXT("the older shape really is missing both"),
					  Older.Contains(TEXT("\"WhichBody\"")) || Older.Contains(TEXT("\"BodyNumber\""))))
	{
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
		Older, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!TestNotNull(FString::Printf(TEXT("a run file without the keys still loads (%s)"), *Message), Read)
		|| !TestEqual(TEXT("with its two creatures"), Read->Floor.Creatures.Num(), 2)
		|| !TestEqual(TEXT("and its minion"), Read->Floor.Minions.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("no creature has chosen a body"), Read->Floor.Creatures[0].WhichBody, -1);
	TestEqual(TEXT("whose health still reads"), Read->Floor.Creatures[0].Health, 812.25f);
	TestEqual(TEXT("the minion has no number of its own"), Read->Floor.Minions[0].BodyNumber, static_cast<int64>(0));
	TestEqual(TEXT("and still the place it was made at"), Read->Floor.Minions[0].SpawnOrder, static_cast<int64>(7));
	return true;
}

/**
 * A RUN FILE WRITTEN BEFORE A MINION KEPT ITS SHARES LOADS EACH MINION AT ITS WHOLE HEALTH AND DAMAGE, RESERVING FOR ITSELF
 * ALONE. `HealthShare`, `DamageShare` and `ReserveSharedBetween` were added on 2026-12-21 for Exhume's skill enchantment
 * (DTH-GAX-U-3), whose two Bone Reapers stand at 60% of each and share one reserve, WITHOUT raising the run record's
 * version, under the ruling the test above gives. So the owner's save may lack all three. What a later level or item adds
 * to a loaded minion is multiplied by its share (`UCataclysmNecromancerArmy`), so a share read as nought would let it gain
 * nothing; and its reserve at its skill's next level is divided by the third (`UCataclysmSkillLevels::RepriceReservesOf`).
 *
 * Built as the test above builds its older file: from the committed one, with the three keys taken out.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFileWithoutMinionShares,
	"Cataclysm.SaveRecords.ARunFileWithoutAMinionsSharesLoadsItWhole",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFileWithoutMinionShares::RunTest(const FString&)
{
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}

	const TSharedPtr<FJsonObject> Json = CataclysmSaveFixtures::Parse(Text);
	const TSharedPtr<FJsonObject>* Floor = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Minions = nullptr;
	if (!Json.IsValid() || !Json->TryGetObjectField(TEXT("Floor"), Floor) || Floor == nullptr || !Floor->IsValid()
		|| !(*Floor)->TryGetArrayField(TEXT("Minions"), Minions) || Minions == nullptr || Minions->Num() != 1)
	{
		AddError(TEXT("Run_v23.json does not hold one minion on its floor, so this test would prove nothing"));
		return false;
	}
	const TSharedPtr<FJsonObject>* Minion = nullptr;
	if (!(*Minions)[0].IsValid() || !(*Minions)[0]->TryGetObject(Minion) || Minion == nullptr || !Minion->IsValid())
	{
		AddError(TEXT("the minion in Run_v23.json is not an object, so this test would prove nothing"));
		return false;
	}

	// THE CONTROL. The committed file must hold all three, none of them 1, or the ones below would pass for the wrong
	// reason.
	double Health = 1.0;
	double Damage = 1.0;
	double Between = 1.0;
	if (!TestTrue(TEXT("CONTROL: the committed file holds all three"),
				  (*Minion)->TryGetNumberField(TEXT("HealthShare"), Health)
					  && (*Minion)->TryGetNumberField(TEXT("DamageShare"), Damage)
					  && (*Minion)->TryGetNumberField(TEXT("ReserveSharedBetween"), Between))
		|| !TestTrue(TEXT("CONTROL: and none is a whole"), Health < 1.0 && Damage < 1.0 && Between > 1.0))
	{
		return false;
	}
	(*Minion)->RemoveField(TEXT("HealthShare"));
	(*Minion)->RemoveField(TEXT("DamageShare"));
	(*Minion)->RemoveField(TEXT("ReserveSharedBetween"));

	FString Older;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Older);
	if (!TestTrue(TEXT("set-up: the file without the keys was written back to text"),
				  FJsonSerializer::Serialize(Json.ToSharedRef(), Writer)))
	{
		return false;
	}
	if (!TestFalse(TEXT("the older shape really is missing the health share"), Older.Contains(TEXT("\"HealthShare\"")))
		|| !TestFalse(TEXT("and the damage share"), Older.Contains(TEXT("\"DamageShare\"")))
		|| !TestFalse(TEXT("and how many share its reserve"), Older.Contains(TEXT("\"ReserveSharedBetween\""))))
	{
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(
		FCataclysmSaveStorage::FromJson(Older, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result,
										Message));
	AddInfo(FString::Printf(TEXT("RUN FILE WITHOUT A MINION'S SHARES: %s -- %s"), FCataclysmSaveStorage::Describe(Result),
							*Message));
	if (!TestNotNull(TEXT("a run file without the keys still loads"), Read)
		|| !TestEqual(TEXT("with its minion"), Read->Floor.Minions.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and nothing was refused"), static_cast<int32>(Result),
			  static_cast<int32>(ECataclysmSaveLoadResult::Loaded));
	TestEqual(TEXT("**THE MINION'S HEALTH SHARE IS WHOLE**"), Read->Floor.Minions[0].HealthShare, 1.0f);
	TestEqual(TEXT("**AND ITS DAMAGE SHARE**"), Read->Floor.Minions[0].DamageShare, 1.0f);
	TestEqual(TEXT("**AND ITS RESERVE IS ITS OWN**"), Read->Floor.Minions[0].ReserveSharedBetween, 1.0f);

	// AND NOTHING ELSE OF THE MINION WAS LOST WITH THEM.
	TestEqual(TEXT("its health still reads"), Read->Floor.Minions[0].Health, 140.5f);
	TestEqual(TEXT("and what its blow deals"), Read->Floor.Minions[0].OwnDamagePerHit, 18.25f);
	return true;
}

/**
 * A RUN FILE WHOSE TRAP HAS NO `bSkillTrapStaysForEach` STILL LOADS, and the trap is one that is used up. The key came with
 * Gut Wire's skill enchantment (WAR-DAG-H-2, 2026-12-21), after version 23 files were written without it.
 *
 * Built as the test above builds its older file: from the committed one, with the one key taken out.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFileWithoutATrapStandingForEach,
	"Cataclysm.SaveRecords.ARunFileWithoutATrapsStandingForEachLoadsItAsUsedUpOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFileWithoutATrapStandingForEach::RunTest(const FString&)
{
	const TCHAR* const Key = TEXT("bSkillTrapStaysForEach");
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	const TSharedPtr<FJsonObject> Json = CataclysmSaveFixtures::Parse(Text);
	const TSharedPtr<FJsonObject>* Floor = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Minions = nullptr;
	const TSharedPtr<FJsonObject>* Minion = nullptr;
	if (!Json.IsValid() || !Json->TryGetObjectField(TEXT("Floor"), Floor) || Floor == nullptr || !Floor->IsValid()
		|| !(*Floor)->TryGetArrayField(TEXT("Minions"), Minions) || Minions == nullptr || Minions->Num() != 1
		|| !(*Minions)[0].IsValid() || !(*Minions)[0]->TryGetObject(Minion) || Minion == nullptr || !Minion->IsValid())
	{
		AddError(TEXT("Run_v23.json does not hold one minion on its floor, so this test would prove nothing"));
		return false;
	}

	// THE CONTROL. The committed file must hold the key, as true, or the false below would pass for the wrong reason.
	bool bHeld = false;
	if (!TestTrue(TEXT("CONTROL: the committed file holds the key"), (*Minion)->TryGetBoolField(Key, bHeld))
		|| !TestTrue(TEXT("CONTROL: as true"), bHeld))
	{
		return false;
	}
	(*Minion)->RemoveField(Key);

	FString Older;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Older);
	if (!TestTrue(TEXT("set-up: the file without the key was written back to text"),
				  FJsonSerializer::Serialize(Json.ToSharedRef(), Writer))
		|| !TestFalse(TEXT("the older shape really is missing the key"), Older.Contains(Key)))
	{
		return false;
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(
		FCataclysmSaveStorage::FromJson(Older, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result,
										Message));
	AddInfo(FString::Printf(TEXT("RUN FILE WITHOUT A TRAP'S STANDING FOR EACH: %s -- %s"),
							FCataclysmSaveStorage::Describe(Result), *Message));
	if (!TestNotNull(TEXT("a run file without the key still loads"), Read)
		|| !TestEqual(TEXT("with its minion"), Read->Floor.Minions.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and nothing was refused"), static_cast<int32>(Result),
			  static_cast<int32>(ECataclysmSaveLoadResult::Loaded));
	TestFalse(TEXT("**THE TRAP IS ONE THAT IS USED UP**"), Read->Floor.Minions[0].bSkillTrapStaysForEach);

	// AND NOTHING ELSE OF THE MINION WAS LOST WITH IT.
	TestTrue(TEXT("it still casts its own row"), Read->Floor.Minions[0].bSkillTrapCastsItsOwnRow);
	TestEqual(TEXT("and its health still reads"), Read->Floor.Minions[0].Health, 140.5f);
	return true;
}

/**
 * A RUN FILE WRITTEN BEFORE A MACHINE'S PIN, A BOLTED ATTACK'S PIN AND DAMAGE OVER TIME, THE WAY A WIRE LIES AND WHETHER A
 * TRAP IS WORN WERE SAVED STILL LOADS, with none of the six. The keys came on 2026-12-23 (Ballista, Gut Wire, Snare Line),
 * after version 23 files were written without them.
 * `FCataclysmSaveApply::MinionInto` then takes the first from the skill's row and the last from the way the player faces, as
 * `Cataclysm.WarFollowsItsText.` and `Cataclysm.SaveLoad.` test.
 *
 * Built as the test above builds its older file: from the committed one, with the six keys taken out.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveRunFileWithoutPinsAndFacing,
	"Cataclysm.SaveRecords.ARunFileWithoutAMachinesPinsAndAWiresDirectionStillLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveRunFileWithoutPinsAndFacing::RunTest(const FString&)
{
	const TCHAR* const Keys[] = {TEXT("PinSecondsItsBlowsLay"), TEXT("BoltedAttackPins"),
								 TEXT("BoltedAttackDamageOverTime"), TEXT("SkillTrapFacing"),
								 TEXT("SkillTrapWornRearmSeconds"), TEXT("SkillTrapWornHeightCm")};
	FString Text;
	FString Reason;
	if (!CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Text, Reason))
	{
		AddError(Reason);
		return false;
	}
	const TSharedPtr<FJsonObject> Json = CataclysmSaveFixtures::Parse(Text);
	const TSharedPtr<FJsonObject>* Floor = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Minions = nullptr;
	const TSharedPtr<FJsonObject>* Minion = nullptr;
	if (!Json.IsValid() || !Json->TryGetObjectField(TEXT("Floor"), Floor) || Floor == nullptr || !Floor->IsValid()
		|| !(*Floor)->TryGetArrayField(TEXT("Minions"), Minions) || Minions == nullptr || Minions->Num() != 1
		|| !(*Minions)[0].IsValid() || !(*Minions)[0]->TryGetObject(Minion) || Minion == nullptr || !Minion->IsValid())
	{
		AddError(TEXT("Run_v23.json does not hold one minion on its floor, so this test would prove nothing"));
		return false;
	}

	// THE CONTROL. The committed file must hold each key, or what is read below would pass for the wrong reason.
	for (const TCHAR* Key : Keys)
	{
		if (!TestTrue(FString::Printf(TEXT("CONTROL: the committed file holds '%s'"), Key), (*Minion)->HasField(Key)))
		{
			return false;
		}
		(*Minion)->RemoveField(Key);
	}

	FString Older;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Older);
	if (!TestTrue(TEXT("set-up: the file without the keys was written back to text"),
				  FJsonSerializer::Serialize(Json.ToSharedRef(), Writer)))
	{
		return false;
	}
	for (const TCHAR* Key : Keys)
	{
		TestFalse(FString::Printf(TEXT("the older shape really is missing '%s'"), Key), Older.Contains(Key));
	}

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	UCataclysmRunSave* Read = Cast<UCataclysmRunSave>(
		FCataclysmSaveStorage::FromJson(Older, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Result,
										Message));
	AddInfo(FString::Printf(TEXT("RUN FILE WITHOUT PINS AND A WIRE'S DIRECTION: %s -- %s"),
							FCataclysmSaveStorage::Describe(Result), *Message));
	if (!TestNotNull(TEXT("a run file without the keys still loads"), Read)
		|| !TestEqual(TEXT("with its minion"), Read->Floor.Minions.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("and nothing was refused"), static_cast<int32>(Result),
			  static_cast<int32>(ECataclysmSaveLoadResult::Loaded));
	TestEqual(TEXT("no pin"), Read->Floor.Minions[0].PinSecondsItsBlowsLay, 0.0f);
	TestEqual(TEXT("no bolted attack's pin"), Read->Floor.Minions[0].BoltedAttackPins.Num(), 0);
	TestEqual(TEXT("nor its damage over time"), Read->Floor.Minions[0].BoltedAttackDamageOverTime.Num(), 0);
	TestTrue(TEXT("and no direction"), Read->Floor.Minions[0].SkillTrapFacing.IsNearlyZero());
	TestEqual(TEXT("and it is not worn"), Read->Floor.Minions[0].SkillTrapWornRearmSeconds, 0.0f);
	TestEqual(TEXT("its bolted attack's figure still reads"), Read->Floor.Minions[0].BoltedAttackFigures.Num(), 1);

	// AND NOTHING ELSE OF THE MINION WAS LOST WITH IT.
	TestTrue(TEXT("it still casts its own row"), Read->Floor.Minions[0].bSkillTrapCastsItsOwnRow);
	TestEqual(TEXT("and its health still reads"), Read->Floor.Minions[0].Health, 140.5f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
