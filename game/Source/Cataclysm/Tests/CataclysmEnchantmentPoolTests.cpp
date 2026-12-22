// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Items/CataclysmDropRoll.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

/**
 * A pool of enchantments made once draws what the tables draw.
 *
 * `UCataclysmDropRoll::RollEnchantments` makes a pool for each item and draws from it. `RollEnchantmentsFrom` draws from
 * a pool the caller made, which the tests that draw thousands of times use since 2026-12-21. These tests hold that the
 * two draw the same pairs from the same seed, so what those tests measure is what a drop does.
 *
 * WHAT A SEED DREW BEFORE EITHER EXISTED is held by
 * `Cataclysm.SkillEnchantmentRoll.WhileNoSkillRowIsACandidateASeedDrawsWhatItDrewBefore`, whose lines are written out.
 */
namespace CataclysmEnchantmentPoolTest
{
	using FDrop = UCataclysmDropRoll;

	/** One of the two generated enchantment tables, read from game/Data/, or null. */
	UDataTable* EnchantmentTable(const TCHAR* FileName)
	{
		FString Contents;
		if (!FFileHelper::LoadFileToString(Contents, *(FPaths::ProjectDir() / TEXT("Data") / FileName)))
		{
			return nullptr;
		}
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FCataclysmEnchantmentRow::StaticStruct();
		return Table->CreateTableFromCSVString(Contents).Num() == 0 ? Table : nullptr;
	}

	FCataclysmWeaponCarrying Weapon(const TCHAR* WeaponType, const TCHAR* DamageType)
	{
		FCataclysmWeaponCarrying Made;
		Made.WeaponType = WeaponType;
		Made.DamageTypes = {DamageType};
		return Made;
	}

	/** Everything an item keeps of its pairs, in one line. Nine digits tell any two floats apart. */
	FString Written(const TArray<FCataclysmRolledEnchantment>& Pairs)
	{
		FString Line;
		for (const FCataclysmRolledEnchantment& Each : Pairs)
		{
			Line += FString::Printf(TEXT("%s at %.9g with %s at %.9g; "), *Each.Positive.ToString(), Each.PositiveRoll,
									*Each.Negative.ToString(), Each.NegativeRoll);
		}
		return Line;
	}

	/** What every benefit in a pool weighs together. */
	float BenefitWeight(const FCataclysmEnchantmentPool& Pool)
	{
		float Total = Pool.SetWeight * static_cast<float>(Pool.Sets.Num());
		for (const TPair<FName, float>& Each : Pool.PositiveWeights)
		{
			Total += Each.Value;
		}
		return Total;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentPoolSameSeedTest,
	"Cataclysm.EnchantmentPool.OnePoolDrawsTheSamePairsAsTheTablesFromTheSameSeedOnEverySlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentPoolSameSeedTest::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentPoolTest;

	UDataTable* Positive = EnchantmentTable(TEXT("EnchantmentsPositive.csv"));
	UDataTable* Negative = EnchantmentTable(TEXT("EnchantmentsNegative.csv"));
	if (!TestNotNull(TEXT("set-up: the positive table"), Positive)
		|| !TestNotNull(TEXT("set-up: the negative table"), Negative))
	{
		return false;
	}

	const TArray<FString> Slots = {TEXT("Belt"), TEXT("Boots"), TEXT("Chest"), TEXT("Gloves"), TEXT("Head"),
								   TEXT("Necklace"), TEXT("Pants"), TEXT("Relic"), TEXT("Ring"), TEXT("Shoulders"),
								   TEXT("Weapon")};
	int32 Draws = 0;
	TSet<FString> Different;
	for (const FString& Slot : Slots)
	{
		// WHAT EACH SLOT FAVOURS, as `FavouredWeaponsFor` gives it: a weapon its own skills, a ring the weapons held.
		TArray<FCataclysmWeaponCarrying> Favoured;
		if (Slot == TEXT("Weapon") || Slot == TEXT("Ring"))
		{
			Favoured.Add(Weapon(TEXT("Greataxe"), TEXT("Demonic")));
		}
		if (Slot == TEXT("Ring"))
		{
			Favoured.Add(Weapon(TEXT("Dagger"), TEXT("War")));
		}

		// ONE POOL FOR ALL THE SLOT'S DRAWS, so a draw that changed it would show in the draws after it.
		const FCataclysmEnchantmentPool Pool = FDrop::EnchantmentPoolFor(Positive, Negative, Slot, &Favoured);
		if (Favoured.Num() > 0)
		{
			const float Without = BenefitWeight(FDrop::EnchantmentPoolFor(Positive, Negative, Slot));
			TestTrue(FString::Printf(TEXT("CONTROL: the weapons a %s favours reach its pool: its benefits weigh %.3f "
										  "with them and %.3f without"),
									 *Slot, BenefitWeight(Pool), Without),
					 BenefitWeight(Pool) > Without);
		}

		TArray<FCataclysmRolledEnchantment> OnThePiece;
		for (int32 Count = 1; Count <= 4; ++Count)
		{
			for (int32 Seed = 1; Seed <= 4; ++Seed)
			{
				// EVERY SECOND DRAW IS ONTO A PIECE THAT HOLDS A PAIR, as the forge's imprint draws one.
				const TArray<FCataclysmRolledEnchantment>* AlreadyOn =
					Seed % 2 == 0 && Count < 4 && OnThePiece.Num() == 1 ? &OnThePiece : nullptr;
				FRandomStream FromTheTables(Seed * 100 + Count);
				FRandomStream FromThePool(Seed * 100 + Count);
				TArray<FCataclysmRolledEnchantment> Expected;
				TArray<FCataclysmRolledEnchantment> Drawn;
				const FString What = FString::Printf(TEXT("%d pairs on a %s from seed %d"), Count, *Slot,
													 Seed * 100 + Count);
				TestTrue(What + TEXT(": the tables fill them"),
						 FDrop::RollEnchantments(Positive, Negative, Slot, Count, FromTheTables, Expected, AlreadyOn,
												 &Favoured)
							 && Expected.Num() == Count);
				TestTrue(What + TEXT(": the pool fills them"),
						 FDrop::RollEnchantmentsFrom(Pool, Count, FromThePool, Drawn, AlreadyOn));
				TestEqual(What + TEXT(": the same pairs at the same rolls"), Written(Drawn), Written(Expected));
				TestEqual(What + TEXT(": the stream left in the same place, for whatever is drawn next"),
						  FromThePool.GetCurrentSeed(), FromTheTables.GetCurrentSeed());
				++Draws;
				Different.Add(Written(Expected));
				if (Count == 1)
				{
					OnThePiece = Expected;
				}
			}
		}
	}
	TestTrue(FString::Printf(TEXT("CONTROL: the draws are not all one answer: %d different in %d"), Different.Num(),
							 Draws),
			 Draws == 176 && Different.Num() > Draws / 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentPoolNoTableTest,
	"Cataclysm.EnchantmentPool.APoolMadeWithATableMissingDrawsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentPoolNoTableTest::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentPoolTest;

	UDataTable* Positive = EnchantmentTable(TEXT("EnchantmentsPositive.csv"));
	UDataTable* Negative = EnchantmentTable(TEXT("EnchantmentsNegative.csv"));
	if (!TestNotNull(TEXT("set-up: the positive table"), Positive)
		|| !TestNotNull(TEXT("set-up: the negative table"), Negative))
	{
		return false;
	}

	const FCataclysmEnchantmentPool Pools[] = {FDrop::EnchantmentPoolFor(nullptr, Negative, TEXT("Chest")),
											   FDrop::EnchantmentPoolFor(Positive, nullptr, TEXT("Chest"))};
	for (const FCataclysmEnchantmentPool& Pool : Pools)
	{
		FRandomStream Stream(1);
		TArray<FCataclysmRolledEnchantment> Drawn;
		TestFalse(TEXT("a pair cannot be drawn"), FDrop::RollEnchantmentsFrom(Pool, 1, Stream, Drawn));
		TestEqual(TEXT("and none is given"), Drawn.Num(), 0);
		TestTrue(TEXT("asking for no pairs succeeds, as it does from the tables"),
				 FDrop::RollEnchantmentsFrom(Pool, 0, Stream, Drawn));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
