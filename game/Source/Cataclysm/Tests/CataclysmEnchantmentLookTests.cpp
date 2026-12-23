// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmItem.h"
#include "UObject/Package.h"

/**
 * A BENEFIT THAT WAITS FOR ITS LOOK REACHES NO PLAYER (`FCataclysmEnchantmentRow::WaitsForItsLook`), ruled by the coordinating
 * session 2026-12-23: "the drop roll, learning and the forge refuse a marked row; one test for each of the three".
 *
 * THE TABLE IS MADE HERE, two rows alike but for the mark, so no test changes when a line's look comes into the game.
 */
namespace CataclysmEnchantmentLookTest
{
	const FName LookSeen(TEXT("Positive_Seen"));
	const FName LookWaits(TEXT("Positive_Waits"));
	const FName LookDrawback(TEXT("Negative_Any"));

	UDataTable* LookTable(FAutomationTestBase& Test, const TCHAR* Rows)
	{
		UDataTable* Table = NewObject<UDataTable>(GetTransientPackage());
		Table->RowStruct = FCataclysmEnchantmentRow::StaticStruct();
		const TArray<FString> Problems = Table->CreateTableFromCSVString(
			FString(TEXT("Name,Effect,EnchantmentType,Weight,Tags,IsNegative,RollsDown,SetId,WaitsForItsLook\n")) + Rows);
		for (const FString& Problem : Problems)
		{
			Test.AddError(Problem);
		}
		return Problems.IsEmpty() ? Table : nullptr;
	}

	/** Two weight 4 benefits for any slot, the second of which waits for its look. */
	UDataTable* LookBenefits(FAutomationTestBase& Test)
	{
		return LookTable(Test, TEXT("Positive_Seen,One that is seen,Generic,4.0,Stat.Offense.Crit,False,,0,False\n"
									"Positive_Waits,One that waits,Generic,4.0,Stat.Offense.Crit,False,,0,True\n"));
	}

	UDataTable* LookDrawbacks(FAutomationTestBase& Test)
	{
		return LookTable(Test, TEXT("Negative_Any,A drawback,Generic,4.0,Stat.Defense.Life,True,,0,False\n"));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentLookDropTest,
	"Cataclysm.EnchantmentLook.NoDropRollsOneThatWaitsForItsLook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentLookDropTest::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentLookTest;
	const UDataTable* Benefits = LookBenefits(*this);
	const UDataTable* Drawbacks = LookDrawbacks(*this);
	if (!TestTrue(TEXT("set-up: the tables"), Benefits && Drawbacks))
	{
		return false;
	}
	TArray<FName> Candidates;
	UCataclysmDropRoll::EnchantmentCandidatesFor(Benefits, TEXT("Weapon"), Candidates);
	TestTrue(TEXT("**the one that is seen is a candidate, and only it**"),
			 Candidates.Num() == 1 && Candidates[0] == LookSeen);
	TArray<int32> PerBand;
	UCataclysmDropRoll::EnchantmentRowsPerBand(Benefits, /*SetOptions=*/0, PerBand);
	TestTrue(TEXT("**and its band counts one row, so the other takes none of its share**"),
			 PerBand.Num() == 4 && PerBand[3] == 1);

	// A HUNDRED SEEDED DROPS. With the other row a candidate about half of them would be it.
	FRandomStream Stream(20261223);
	int32 Seen = 0;
	int32 Others = 0;
	for (int32 Index = 0; Index < 100; ++Index)
	{
		TArray<FCataclysmRolledEnchantment> Rolled;
		if (UCataclysmDropRoll::RollEnchantments(Benefits, Drawbacks, TEXT("Weapon"), 1, Stream, Rolled) && Rolled.Num() == 1)
		{
			Seen += Rolled[0].Positive == LookSeen ? 1 : 0;
			Others += Rolled[0].Positive == LookSeen ? 0 : 1;
		}
	}
	TestEqual(TEXT("**a hundred drops roll the one that is seen**"), Seen, 100);
	TestEqual(TEXT("**and never the other**"), Others, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentLookLearnTest,
	"Cataclysm.EnchantmentLook.NoDismantleTeachesOneThatWaitsForItsLook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentLookLearnTest::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentLookTest;
	const UDataTable* Benefits = LookBenefits(*this);
	if (!TestNotNull(TEXT("set-up: the table"), Benefits))
	{
		return false;
	}
	TestFalse(TEXT("**it is not learnable**"), UCataclysmForge::IsLearnableEnchantment(LookWaits, Benefits));
	TestTrue(TEXT("control: the one that is seen is"), UCataclysmForge::IsLearnableEnchantment(LookSeen, Benefits));

	FCataclysmItem Helm;
	Helm.Base = FName(TEXT("Head_Helm"));
	for (const FName& Row : {LookWaits, LookSeen})
	{
		FCataclysmRolledEnchantment& Pair = Helm.Enchantments.AddDefaulted_GetRef();
		Pair.Positive = Row;
		Pair.Negative = LookDrawback;
	}
	Helm.EnchantmentCount = Helm.Enchantments.Num();
	const TArray<FName> Taught = UCataclysmForge::EnchantmentsTaughtByDismantling(Helm, {}, Benefits);
	TestTrue(TEXT("**a piece with both teaches the one that is seen**"), Taught.Num() == 1 && Taught[0] == LookSeen);

	// AND THE DISMANTLE LIST SAYS WHY, and does not call it a set's.
	TArray<FString> Said;
	for (const FCataclysmCraftLine& Line : UCataclysmForgeLayout::DismantleLinesFor(
			 Helm, TEXT("Helm +0"), FCataclysmForgeDismantle(), {}, {}, Benefits, LookDrawbacks(*this)))
	{
		if (Line.Left.StartsWith(TEXT("Enchantment ")))
		{
			Said.Add(Line.Right);
		}
	}
	TestEqual(TEXT("**its words**"), FString::Join(Said, TEXT(" | ")), FString(TEXT("not in the game yet | new")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEnchantmentLookForgeTest,
	"Cataclysm.EnchantmentLook.TheForgeOffersNoneThatWaitsForItsLookEvenToOneWhoLearnedIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEnchantmentLookForgeTest::RunTest(const FString&)
{
	using namespace CataclysmEnchantmentLookTest;
	const UDataTable* Benefits = LookBenefits(*this);
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestTrue(TEXT("set-up: the tables"), Benefits && Bases))
	{
		return false;
	}
	FCataclysmItem Sword;
	Sword.Base = FName(TEXT("Weapon_Sword"));
	Sword.GearLevel = 4;
	Sword.DamageTypes = {FName(TEXT("War"))};
	const TArray<FName> Offered =
		UCataclysmForge::ChosenEnchantmentCandidatesFor(Sword, {LookWaits, LookSeen}, Bases, Benefits);
	TestTrue(TEXT("**with both learned, the one that is seen is offered and only it**"),
			 Offered.Num() == 1 && Offered[0] == LookSeen);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
