// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmPlayerCharacter.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmForgeWidget.h"
#include "Interface/CataclysmItemTooltip.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmGems.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSavePartition.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmTestRun.h"

/**
 * THE FORGE MATCHES ITS MOCKS (the forge's mock comparison, 2026-12-18): the Dismantle tab as `4_dismantle.png` draws it
 * -- carried pieces only, what the piece gives back and what it teaches, the foot's two lines and a confirm that asks
 * twice; the Forge tab's one "Add a learned affix..." row opening a list of every affix the piece's slot can take; the
 * card without the forge's long sentence and with a weapon's DAMAGE TYPES; the foot's preview; and, by the owner's
 * word of the same day, the Learned tab's wider affix list. Screens are made with no Blueprint unless a test reads the
 * generated `WBP_CraftingScreen`, as `CataclysmForgeScreenTests.cpp`'s do.
 */
namespace CataclysmForgeMockMatchTest
{
	struct FMockScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEmpireRun* Run = nullptr;

		bool IsUsable() const
		{
			return World && Instance && Character && State && Character->GetInventory() && Character->GetEquipment()
				&& Run && Run->Clock;
		}
		UCataclysmInventoryComponent* Bag() const { return Character->GetInventory(); }
	};

	FCataclysmRolledAffix MockAffix(const TCHAR* Row, int32 Tier)
	{
		FCataclysmRolledAffix Out;
		Out.Affix = FName(Row);
		Out.Tier = Tier;
		Out.Roll = 0.5f;
		return Out;
	}

	/** A Head_Helm at gear level `Level` with flat evasion at tier 2 and flat armor at tier 4. */
	FCataclysmItem MockHelm(int32 Level = 3)
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Head_Helm"));
		Item.GearLevel = Level;
		Item.Residue = 40.0f;
		Item.Affixes = {MockAffix(TEXT("Stat_Flat_evasion"), 2), MockAffix(TEXT("Stat_Flat_armor"), 4)};
		return Item;
	}

	/** A sword carrying War and Death, as `CataclysmForgeDamageTypesTests.cpp`'s. */
	FCataclysmItem MockSword()
	{
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Weapon_Sword"));
		Item.GearLevel = 3;
		Item.Residue = 40.0f;
		Item.DamageTypes = {FName(TEXT("War")), FName(TEXT("Death"))};
		return Item;
	}

	/** A world with this project's game instance, a possessed player with a million gold of its own, and a run. */
	FMockScene MakeMockScene()
	{
		FMockScene Out;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Out.Instance);
		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Out.Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Out.Character);
			FCataclysmCharacterPartition Partition;
			Partition.Lethality = ECataclysmLethality::Standard;
			Partition.Population = ECataclysmPopulation::Offline;
			// SOLO SELF-FOUND, WITH GOLD OF ITS OWN, so every craft can pay (#2830) and no account record is written.
			Partition.bSoloSelfFound = true;
			Out.State->SetIdentity(TEXT("Mocker"), Partition);
			Out.State->SetOwnGold(1000000);
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 1218, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Out.Run;
		if (Out.Character && Out.Character->GetInventory() && Out.Character->GetEquipment())
		{
			Out.Character->GetInventory()->RemoveEverything();
			Out.Character->GetEquipment()->RestoreWornGear({});
		}
		return Out;
	}

	UCataclysmForgeWidget* MakeMockScreen(const FMockScene& Scene)
	{
		UCataclysmForgeWidget* Screen = NewObject<UCataclysmForgeWidget>();
		if (Screen)
		{
			Screen->SetWorldContextForTests(Scene.World);
			Screen->RefreshDisplay();
		}
		return Screen;
	}

	bool AnyLineContains(const TArray<FCataclysmCraftLine>& Lines, const TCHAR* Words)
	{
		return Lines.ContainsByPredicate([Words](const FCataclysmCraftLine& Line)
										 { return Line.Left.Contains(Words) || Line.Right.Contains(Words); });
	}
}

/**
 * THE DISMANTLE TAB LISTS ONLY WHAT IS CARRIED (`4_dismantle.png`): a worn helm and carried gloves are both listed on the
 * Forge tab, and only the gloves on the Dismantle tab; the worn helm chosen on the Forge tab is no longer chosen there.
 * Prints "CARRIED ONLY".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeMockMatchCarriedOnlyTest,
	"Cataclysm.ForgeMockMatch.TheDismantleTabListsOnlyCarriedPieces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeMockMatchCarriedOnlyTest::RunTest(const FString&)
{
	using namespace CataclysmForgeMockMatchTest;
	FMockScene Scene = MakeMockScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmItem First;
	FCataclysmItem Second;
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	Scene.Character->GetEquipment()->Equip(MockHelm(), First, Second, Went);
	FCataclysmItem Gloves;
	Gloves.Base = FName(TEXT("Gloves_Handwraps"));
	Gloves.Residue = 50.0f;
	const int32 Cell = Scene.Bag()->AddItem(Gloves);

	UCataclysmForgeWidget* Screen = MakeMockScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	const auto WornListed = [Screen]()
	{
		return Screen->Entries().FilterByPredicate([](const FCataclysmForgeEntry& Entry) { return Entry.Target.bWorn; }).Num();
	};
	TestEqual(TEXT("CONTROL: the Forge tab lists the worn helm and the carried gloves"), Screen->Entries().Num(), 2);
	TestEqual(TEXT("CONTROL: one of them worn"), WornListed(), 1);
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Worn(Went)));
	TestTrue(TEXT("CONTROL: the worn helm is chosen on the Forge tab"), Screen->HasChosen());

	Screen->SelectTabForTests(ECataclysmCraftTab::Dismantle);
	TestEqual(TEXT("the Dismantle tab lists one piece"), Screen->Entries().Num(), 1);
	TestEqual(TEXT("and no worn one"), WornListed(), 0);
	TestTrue(TEXT("it is the carried gloves"),
			 Screen->Entries().Num() == 1 && Screen->Entries()[0].Target == FCataclysmForgeTarget::Carried(Cell));
	TestFalse(TEXT("the worn helm is no longer chosen"), Screen->HasChosen());

	Screen->SelectTabForTests(ECataclysmCraftTab::Jeweler);
	TestEqual(TEXT("every other tab lists both again"), Screen->Entries().Num(), 2);
	AddInfo(FString::Printf(TEXT("CARRIED ONLY: %d listed on the Jeweler, worn %d"), Screen->Entries().Num(), WornListed()));
	return true;
}

/**
 * THE DISMANTLE VIEW'S WORDS FOR WHAT COMES BACK, from plain data (`UCataclysmForgeLayout`): the gems, or "none
 * socketed"; the stones refunded by level, or "none (never raised)"; and a drawn yield as
 * `UCataclysmForge::DrawWholeAndFraction` draws it -- the chance of one below 1, and above it the whole count and the
 * chance of one more. Prints "WORDS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeMockMatchReturnWordsTest,
	"Cataclysm.ForgeMockMatch.TheDismantleRowsWordGemsStonesAndChances",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeMockMatchReturnWordsTest::RunTest(const FString&)
{
	using FLayout = UCataclysmForgeLayout;
	TestEqual(TEXT("no gem"), FLayout::DismantleGemsWords({}), FString(TEXT("none socketed")));
	const FName OfLife(TEXT("Gem_Of_Life"));
	TestEqual(TEXT("one gem, by name and rarity"),
			  FLayout::DismantleGemsWords({TPair<FName, ECataclysmRarity>(OfLife, ECataclysmRarity::Superb)}),
			  FString::Printf(TEXT("%s (%s)"), *UCataclysmGems::NameOf(OfLife),
							  *UCataclysmGems::RarityName(ECataclysmRarity::Superb)));

	TestEqual(TEXT("never raised"), FLayout::DismantleStonesWords({}), FString(TEXT("none (never raised)")));
	TestEqual(TEXT("two of one level"),
			  FLayout::DismantleStonesWords({UCataclysmForge::StoneFor(3), UCataclysmForge::StoneFor(3)}),
			  FString(TEXT("2 x +3 stones")));
	TestEqual(TEXT("two levels, lowest first"),
			  FLayout::DismantleStonesWords({UCataclysmForge::StoneFor(4), UCataclysmForge::StoneFor(3)}),
			  FString(TEXT("1 x +3, 1 x +4 stones")));
	TestEqual(TEXT("one stone"), FLayout::DismantleStonesWords({UCataclysmForge::StoneFor(5)}), FString(TEXT("1 x +5 stone")));

	TestEqual(TEXT("below 1: the chance of one"), FLayout::DismantleChanceWords(0.1f), FString(TEXT("10% chance of 1")));
	TestEqual(TEXT("the mock's upgrade stone"), FLayout::DismantleChanceWords(0.05f), FString(TEXT("5% chance of 1")));
	TestEqual(TEXT("above 1: the whole, and the chance of one more"), FLayout::DismantleChanceWords(1.3f),
			  FString(TEXT("1, and 30% chance of 1 more")));
	TestEqual(TEXT("a whole count"), FLayout::DismantleChanceWords(2.0f), FString(TEXT("2")));
	TestEqual(TEXT("nothing"), FLayout::DismantleChanceWords(0.0f), FString(TEXT("none")));
	TestEqual(TEXT("a sliver reads 1%, not 0%"), FLayout::DismantleChanceWords(0.001f), FString(TEXT("1% chance of 1")));
	AddInfo(FString::Printf(TEXT("WORDS: '%s'; '%s'"), *FLayout::DismantleChanceWords(1.3f),
							*FLayout::DismantleStonesWords({UCataclysmForge::StoneFor(4), UCataclysmForge::StoneFor(3)})));
	return true;
}

/**
 * IT TEACHES (`4_dismantle.png`): one line per affix that counts, in the card's order -- "known tier 1 to 2" for an affix
 * whose known tier rises, "new: tier 3" for one not known, "known tier 7" for one at the top -- and one per
 * enchantment, "new" before it is learned and "known" after. A piece with no socket has no Dismantling Dust row; one
 * with a socket has. Prints "TEACHES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeMockMatchTeachesTest,
	"Cataclysm.ForgeMockMatch.ItTeachesSaysNewKnownOrRisingForEachAffixAndEnchantment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeMockMatchTeachesTest::RunTest(const FString&)
{
	using namespace CataclysmForgeMockMatchTest;
	using FLayout = UCataclysmForgeLayout;
	TestEqual(TEXT("rising"), FLayout::DismantleTeachesWords(1, 2), FString(TEXT("known tier 1 to 2")));
	TestEqual(TEXT("new"), FLayout::DismantleTeachesWords(0, 3), FString(TEXT("new: tier 3")));
	TestEqual(TEXT("not rising"), FLayout::DismantleTeachesWords(4, 4), FString(TEXT("known tier 4")));

	const UDataTable* Positive = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* Negative = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
	FCataclysmItem Helm;
	Helm.Base = FName(TEXT("Head_Helm"));
	Helm.Affixes = {MockAffix(TEXT("Stat_Flat_maximum_health"), 2), MockAffix(TEXT("Stat_Flat_armor"), 3),
					MockAffix(TEXT("Stat_Flat_evasion"), 1)};
	FCataclysmRolledEnchantment Pair;
	Pair.Positive = FName(TEXT("Positive_Gain_10_30_increased_health"));
	Pair.Negative = FName(TEXT("Negative_You_have_no_armor"));
	Helm.Enchantments = {Pair};
	Helm.EnchantmentCount = 1;
	TestTrue(TEXT("set-up: the enchantment is one a dismantle teaches"),
			 UCataclysmForge::IsLearnableEnchantment(Pair.Positive, Positive));

	FCataclysmForgeDismantle Plan;
	Plan.bPossible = true;
	Plan.FragmentsExpected = 0.1f;
	Plan.StonesExpected = 0.05f;
	const TMap<FName, int32> Learned = {{FName(TEXT("Stat_Flat_maximum_health")), 1}, {FName(TEXT("Stat_Flat_evasion")), 7}};
	const TArray<FCataclysmCraftLine> Lines =
		FLayout::DismantleLinesFor(Helm, TEXT("Band of Ash +0"), Plan, Learned, {}, Positive, Negative);
	TArray<FString> Words;
	for (const FCataclysmCraftLine& Line : Lines)
	{
		Words.Add(Line.Left + TEXT(" = ") + Line.Right);
	}
	AddInfo(FString::Printf(TEXT("TEACHES: %s"), *FString::Join(Words, TEXT(" | "))));
	if (!TestEqual(TEXT("two headings, four rows, three affixes and an enchantment"), Lines.Num(), 10))
	{
		return false;
	}
	TestTrue(TEXT("the heading names the piece in capitals"),
			 Lines[0].Kind == ECataclysmCraftLineKind::Heading && Lines[0].Left == TEXT("DISMANTLE BAND OF ASH +0"));
	TestEqual(TEXT("gems"), Lines[1].Left + TEXT(" = ") + Lines[1].Right, FString(TEXT("Gems returned = none socketed")));
	TestEqual(TEXT("stones"), Lines[2].Left + TEXT(" = ") + Lines[2].Right,
			  FString(TEXT("Stones refunded = none (never raised)")));
	TestEqual(TEXT("fragments"), Lines[3].Left + TEXT(" = ") + Lines[3].Right,
			  FString(TEXT("Schematic Fragments = 10% chance of 1")));
	TestEqual(TEXT("upgrade stone"), Lines[4].Left + TEXT(" = ") + Lines[4].Right,
			  FString(TEXT("Upgrade stone = 5% chance of 1")));
	TestFalse(TEXT("no Dismantling Dust row without a socket"), AnyLineContains(Lines, TEXT("Dismantling Dust")));
	TestTrue(TEXT("then IT TEACHES"), Lines[5].Kind == ECataclysmCraftLineKind::Heading && Lines[5].Left == TEXT("IT TEACHES"));
	TestEqual(TEXT("max health rises"), Lines[6].Right, FString(TEXT("known tier 1 to 2")));
	TestEqual(TEXT("in the card's words"), Lines[6].Left, FLayout::AffixWordsFor(Helm, 0));
	TestEqual(TEXT("armor is new"), Lines[7].Right, FString(TEXT("new: tier 3")));
	TestEqual(TEXT("evasion, known at tier 7 already, does not rise"), Lines[8].Right, FString(TEXT("known tier 7")));
	const TArray<FString> Halves = UCataclysmItemTooltip::EnchantmentLines(Pair, Positive, Negative);
	TestEqual(TEXT("the enchantment by its benefit"), Lines[9].Left,
			  TEXT("Enchantment ") + (Halves.IsEmpty() ? Pair.Positive.ToString() : Halves[0]));
	TestEqual(TEXT("new before it is learned"), Lines[9].Right, FString(TEXT("new")));

	const TArray<FCataclysmCraftLine> Again =
		FLayout::DismantleLinesFor(Helm, TEXT("Band of Ash +0"), Plan, Learned, {Pair.Positive}, Positive, Negative);
	TestEqual(TEXT("known after"), Again.Num() == 10 ? Again[9].Right : FString(), FString(TEXT("known")));

	Helm.Sockets.AddDefaulted();
	Plan.DustExpected = 0.02f;
	const TArray<FCataclysmCraftLine> Socketed =
		FLayout::DismantleLinesFor(Helm, TEXT("Band of Ash +0"), Plan, Learned, {}, Positive, Negative);
	TestTrue(TEXT("a socketed piece has the Dismantling Dust row"), AnyLineContains(Socketed, TEXT("Dismantling Dust")));
	TestEqual(TEXT("one more line"), Socketed.Num(), 11);
	return true;
}

/**
 * THE DISMANTLE TAB ON THE SCREEN (`4_dismantle.png`): a carried helm with four affixes chosen there shows the view in
 * the actions column's place, the foot's two lines, a confirm reading "Dismantle" that asks on its first press and
 * dismantles on its second, and the "Dismantled. It gave ..." message after. Prints "DISMANTLE VIEW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeMockMatchDismantleViewTest,
	"Cataclysm.ForgeMockMatch.TheDismantleTabShowsTheViewAndConfirmsTwice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeMockMatchDismantleViewTest::RunTest(const FString&)
{
	using namespace CataclysmForgeMockMatchTest;
	FMockScene Scene = MakeMockScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmItem Helm = MockHelm(0);
	Helm.Affixes.Add(MockAffix(TEXT("Stat_Flat_maximum_health"), 1));
	Helm.Affixes.Add(MockAffix(TEXT("Stat_Increased_maximum_health"), 1));
	const int32 Cell = Scene.Bag()->AddItem(Helm);
	UCataclysmForgeWidget* Screen = MakeMockScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->SelectTabForTests(ECataclysmCraftTab::Dismantle);
	TestEqual(TEXT("CONTROL: nothing chosen, the confirm says to choose"), Screen->ConfirmText(),
			  FString(UCataclysmForgeLayout::ConfirmIdleText));
	TestFalse(TEXT("CONTROL: and cannot be pressed"), Screen->IsConfirmPressable());
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));

	const TArray<FCataclysmCraftLine> View = Screen->DismantleLinesShown();
	if (!TestTrue(TEXT("the view is shown for the helm"), View.Num() > 0))
	{
		AddInfo(FString::Printf(TEXT("DISMANTLE VIEW: none; message '%s', detail '%s'"), *Screen->MessageText(),
								*Screen->DetailText()));
		return false;
	}
	TestEqual(TEXT("its heading names the card"), View[0].Left,
			  CataclysmCraftPieces::Heading(TEXT("Dismantle ") + Screen->Card().Name).Left);
	TestTrue(TEXT("it says what it teaches"), AnyLineContains(View, TEXT("IT TEACHES")));
	TestFalse(TEXT("the card has no forge sentence"), Screen->CardNoteText().Contains(TEXT("Raising it to")));
	const TArray<FCataclysmForgePreviewRow> Foot = Screen->Preview();
	TestTrue(TEXT("the foot's two lines"),
			 Foot.Num() == 2 && Foot[0].Key == TEXT("Dismantle")
				 && Foot[0].Value == FString::Printf(TEXT("%s is destroyed"), *Screen->Card().Name)
				 && Foot[1].Key == TEXT("Cost") && Foot[1].Value == TEXT("nothing; no days pass"));
	TestEqual(TEXT("the confirm reads Dismantle"), Screen->ConfirmText(), FString(TEXT("Dismantle")));
	TestTrue(TEXT("and can be pressed"), Screen->IsConfirmPressable());

	Screen->ConfirmForTests();
	TestTrue(TEXT("the first press waits"), Screen->IsConfirmWaiting());
	TestEqual(TEXT("and asks for the second"), Screen->ConfirmText(), FString(TEXT("Press again to dismantle")));
	TestTrue(TEXT("the helm is still carried"), Scene.Bag()->ItemAt(Cell) != nullptr);
	Screen->ConfirmForTests();
	AddInfo(FString::Printf(TEXT("DISMANTLE VIEW: %d lines; then '%s'"), View.Num(), *Screen->MessageText()));
	TestTrue(TEXT("the second dismantles it"), Scene.Bag()->ItemAt(Cell) == nullptr);
	TestTrue(TEXT("and says what it gave"), Screen->MessageText().StartsWith(TEXT("Dismantled. It gave ")));
	TestTrue(TEXT("the view is gone with the piece"), Screen->DismantleLinesShown().IsEmpty());
	return true;
}

/**
 * THE CARD HAS NO LONG SENTENCE (`1_forge.png`, `4_dismantle.png`): the forge's "Raising it to +4 takes ..." is not under
 * the card on the Forge tab or the Dismantle tab, though the screen still computes it (`DetailText`); and a weapon's card
 * has a DAMAGE TYPES section with its types and "2 of at most 4". Prints "CARD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeMockMatchCardTest,
	"Cataclysm.ForgeMockMatch.TheCardHasNoForgeSentenceAndAWeaponsHasItsDamageTypes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeMockMatchCardTest::RunTest(const FString&)
{
	using namespace CataclysmForgeMockMatchTest;
	const TArray<FCataclysmCraftLine> Pure = UCataclysmForgeLayout::DamageTypesCardLinesFor(MockSword(), 4);
	TestTrue(TEXT("the section, from plain data"),
			 Pure.Num() == 2 && Pure[0].Kind == ECataclysmCraftLineKind::Heading && Pure[0].Left == TEXT("DAMAGE TYPES")
				 && Pure[1].Left == TEXT("War, Death") && Pure[1].Right == TEXT("2 of at most 4"));
	TestTrue(TEXT("none for a piece that is no weapon"), UCataclysmForgeLayout::DamageTypesCardLinesFor(MockHelm(), 0).IsEmpty());

	FMockScene Scene = MakeMockScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 HelmCell = Scene.Bag()->AddItem(MockHelm());
	const int32 SwordCell = Scene.Bag()->AddItem(MockSword());
	Scene.Bag()->AddMaterial(UCataclysmForge::StoneFor(4), 2);
	UCataclysmForgeWidget* Screen = MakeMockScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(HelmCell)));
	TestTrue(TEXT("CONTROL: the screen still computes the sentence"), Screen->DetailText().Contains(TEXT("Raising it to")));
	for (const ECataclysmCraftTab Tab : {ECataclysmCraftTab::Forge, ECataclysmCraftTab::Dismantle})
	{
		Screen->SelectTabForTests(Tab);
		const FString Name = Tab == ECataclysmCraftTab::Forge ? TEXT("Forge") : TEXT("Dismantle");
		TestFalse(FString::Printf(TEXT("%s: the note under the card has no forge sentence"), *Name),
				  Screen->CardNoteText().Contains(TEXT("Raising it to")));
		TestFalse(FString::Printf(TEXT("%s: nor does the card"), *Name),
				  AnyLineContains(Screen->Card().Lines, TEXT("Raising it to")));
		TestFalse(FString::Printf(TEXT("%s: nor an affix to add"), *Name), Screen->CardNoteText().Contains(TEXT("Affix to add")));
	}
	TestFalse(TEXT("a helm's card has no DAMAGE TYPES"), AnyLineContains(Screen->Card().Lines, TEXT("DAMAGE TYPES")));

	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(SwordCell)));
	const TArray<FCataclysmCraftLine> Lines = Screen->Card().Lines;
	const int32 At = Lines.IndexOfByPredicate([](const FCataclysmCraftLine& Line) { return Line.Left == TEXT("DAMAGE TYPES"); });
	AddInfo(FString::Printf(TEXT("CARD: the sword's DAMAGE TYPES at line %d of %d; note '%s'"), At, Lines.Num(),
							*Screen->CardNoteText()));
	if (TestTrue(TEXT("the sword's card has the DAMAGE TYPES heading"), At != INDEX_NONE && Lines.IsValidIndex(At + 1)))
	{
		TestEqual(TEXT("its types"), Lines[At + 1].Left, FString(TEXT("War, Death")));
		TestEqual(TEXT("and how many of how many"), Lines[At + 1].Right, FString(TEXT("2 of at most 4")));
	}
	TestFalse(TEXT("and the note no longer repeats them"), Screen->CardNoteText().Contains(TEXT("Damage types:")));
	return true;
}

/**
 * THE ADD-AN-AFFIX LIST, FROM PLAIN DATA (2026-12-18, the owner's request): every affix the slot can take, in the
 * Learned tab's order and words; a learned and addable one choosable, "learned up to tier 3"; one not learned greyed,
 * "dismantle a piece that has it"; one learned but refused greyed with why -- on the piece already, or a stat group it
 * holds; one for another slot not listed. Prints "CHOICES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeMockMatchChoicesTest,
	"Cataclysm.ForgeMockMatch.TheAddAffixListShowsLearnedUnlearnedAndRefusedRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeMockMatchChoicesTest::RunTest(const FString&)
{
	using namespace CataclysmForgeMockMatchTest;
	const auto Learn = [](const TCHAR* Row, const TCHAR* Name, const TCHAR* Slot, int32 Known)
	{
		FCataclysmLearnedAffix Out;
		Out.Affix = FName(Row);
		Out.Name = Name;
		Out.Slots = {FString(Slot)};
		Out.KnownTier = Known;
		return Out;
	};
	const TArray<FCataclysmLearnedAffix> Learned = {
		Learn(TEXT("Affix_A"), TEXT("Alpha"), TEXT("Head"), 3), Learn(TEXT("Affix_B"), TEXT("Beta"), TEXT("Head"), 0),
		Learn(TEXT("Affix_C"), TEXT("Gamma"), TEXT("Head"), 2), Learn(TEXT("Affix_D"), TEXT("Delta"), TEXT("Head"), 2),
		Learn(TEXT("Affix_E"), TEXT("Epsilon"), TEXT("Ring"), 5)};
	FCataclysmItem Piece = MockHelm();
	Piece.Affixes = {MockAffix(TEXT("Affix_C"), 1)};
	const TArray<FCataclysmAddAffixChoice> Choices =
		UCataclysmForgeLayout::AddAffixChoicesFor(Piece, Learned, TEXT("Head"), {FName(TEXT("Affix_A"))});
	TArray<FString> Words;
	for (const FCataclysmAddAffixChoice& Each : Choices)
	{
		Words.Add(FString::Printf(TEXT("%s%s = %s"), *Each.Name, Each.bChoosable ? TEXT("") : TEXT(" (greyed)"), *Each.Note));
	}
	const FString Joined = FString::Join(Words, TEXT(" | "));
	AddInfo(FString::Printf(TEXT("CHOICES: %s"), *Joined));
	TestEqual(TEXT("the four for the head, in order, each with its note"), Joined,
			  FString::Printf(TEXT("Alpha = learned up to tier 3 | Beta (greyed) = %s | Gamma (greyed) = already on this piece"
								   " | Delta (greyed) = the piece holds an affix of its kind"),
							  *UCataclysmForgeLayout::LearnedNote()));
	TestTrue(TEXT("no slot, no list"), UCataclysmForgeLayout::AddAffixChoicesFor(Piece, Learned, FString(), {}).IsEmpty());
	TestEqual(TEXT("the add row's words, before and after a choice"),
			  UCataclysmForgeLayout::AddAffixRowLabel(FString(), 1) + TEXT(" / ")
				  + UCataclysmForgeLayout::AddAffixRowLabel(TEXT("Alpha"), 1),
			  FString(TEXT("Add a learned affix (adds at tier 1, a hybrid at tier 3)\u2026 / Add a learned affix: Alpha (adds at tier "
						   "1)\u2026")));
	TestEqual(TEXT("the list's heading"), UCataclysmForgeLayout::AddAffixListHeading(TEXT("Warplate +4")),
			  FString(TEXT("ADD AN AFFIX TO WARPLATE +4")));
	FName Back;
	TestTrue(TEXT("a choice's button reads back to its affix"),
			 UCataclysmForgeLayout::AddAffixChoiceForButton(
				 UCataclysmForgeLayout::AddAffixChoiceButtonNameFor(FName(TEXT("Affix_A"))), Back)
				 && Back == FName(TEXT("Affix_A")));
	TestFalse(TEXT("Back is no choice"),
			  UCataclysmForgeLayout::AddAffixChoiceForButton(UCataclysmForgeLayout::AddAffixBackButtonName(), Back));
	return true;
}

/**
 * THE ADD-AN-AFFIX LIST ON THE SCREEN: the add row's press opens it, a greyed row's press does nothing, Back closes it,
 * and choosing a learned affix closes it, names it on the add row with the confirm saying "Add affix", and the confirm
 * adds exactly that affix at tier 1. Pressing the row again reopens the list with the choice on its ground. Prints
 * "ADD LIST".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeMockMatchAddListTest,
	"Cataclysm.ForgeMockMatch.TheAddAffixListChoosesOnlyALearnedAffixAndTheConfirmAddsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeMockMatchAddListTest::RunTest(const FString&)
{
	using namespace CataclysmForgeMockMatchTest;
	FMockScene Scene = MakeMockScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FName Health(TEXT("Stat_Flat_maximum_health"));
	const FName Regeneration(TEXT("Stat_Flat_energy_shield_regeneration"));
	// FLAT ARMOR, NOT FLAT EVASION: evasion rolls on chest armour only (Affixes.csv), so a helm's list never shows it.
	const FName Armor(TEXT("Stat_Flat_armor"));
	// TWO LEARNED THAT THE HELM CAN TAKE, AND FLAT ARMOR, LEARNED BUT ON THE HELM ALREADY.
	Scene.State->SetOwnLearnedAffixTiers({{Health, 2}, {Regeneration, 5}, {Armor, 3}});
	const int32 Cell = Scene.Bag()->AddItem(MockHelm());
	Scene.Bag()->AddMaterial(FName(UCataclysmForge::SchematicFragmentsRow), 2);
	UCataclysmForgeWidget* Screen = MakeMockScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	TestFalse(TEXT("CONTROL: the list starts closed"), Screen->IsAddAffixListOpen());

	Screen->ClickAddAffixRowForTests();
	TestTrue(TEXT("the add row's press opens the list"), Screen->IsAddAffixListOpen());
	const TArray<FCataclysmAddAffixChoice> Choices = Screen->AddAffixChoicesShown();
	const FCataclysmAddAffixChoice* HealthRow =
		Choices.FindByPredicate([&Health](const FCataclysmAddAffixChoice& Each) { return Each.Affix == Health; });
	const FCataclysmAddAffixChoice* ArmorRow =
		Choices.FindByPredicate([&Armor](const FCataclysmAddAffixChoice& Each) { return Each.Affix == Armor; });
	const int32 Unlearned = Choices.FilterByPredicate([](const FCataclysmAddAffixChoice& Each)
													  { return Each.Note == UCataclysmForgeLayout::LearnedNote(); }).Num();
	AddInfo(FString::Printf(TEXT("ADD LIST: %d rows, %d unlearned"), Choices.Num(), Unlearned));
	TestTrue(TEXT("flat maximum health is choosable, learned up to tier 2"),
			 HealthRow && HealthRow->bChoosable && HealthRow->Note == TEXT("learned up to tier 2"));
	TestTrue(TEXT("flat armor is greyed, on the piece already"),
			 ArmorRow && !ArmorRow->bChoosable && ArmorRow->Note == TEXT("already on this piece"));
	TestTrue(TEXT("and the head's unlearned affixes are listed, greyed"), Unlearned > 0);
	const TArray<FCataclysmCraftRow> Rows = Screen->RowsShown();
	TestTrue(TEXT("the list's heading names the piece"),
			 Rows.Num() > 1 && Rows[0].bHeading
				 && Rows[0].Label == UCataclysmForgeLayout::AddAffixListHeading(Screen->Card().Name));
	TestTrue(TEXT("then Back"), Rows.Num() > 1 && Rows[1].ButtonName == UCataclysmForgeLayout::AddAffixBackButtonName());

	// A GREYED ROW CANNOT BE CHOSEN: its press leaves the list open and nothing chosen or waiting.
	Screen->ClickActionForTests(UCataclysmForgeLayout::AddAffixChoiceButtonNameFor(Armor));
	TestTrue(TEXT("a greyed row's press leaves the list open"), Screen->IsAddAffixListOpen());
	TestTrue(TEXT("and chooses nothing"), Screen->AddAffixPickedForTests().IsNone());
	TestFalse(TEXT("and nothing waits"), Screen->IsConfirmWaiting());

	// BACK CLOSES IT.
	Screen->ClickActionForTests(UCataclysmForgeLayout::AddAffixBackButtonName());
	TestFalse(TEXT("Back closes the list"), Screen->IsAddAffixListOpen());
	TestTrue(TEXT("having chosen nothing"), Screen->AddAffixPickedForTests().IsNone());

	// CHOOSING A LEARNED AFFIX closes the list, names it on the row and waits on the confirm.
	Screen->ClickAddAffixRowForTests();
	Screen->ClickActionForTests(UCataclysmForgeLayout::AddAffixChoiceButtonNameFor(Regeneration));
	TestFalse(TEXT("choosing closes the list"), Screen->IsAddAffixListOpen());
	TestTrue(TEXT("and picks it"), Screen->AddAffixPickedForTests() == Regeneration);
	const FCataclysmForgeAffixChangeAction* AddRow = Screen->AffixChangeActionsShown().FindByPredicate(
		[](const FCataclysmForgeAffixChangeAction& Each) { return Each.ButtonName == UCataclysmForgeLayout::AddAffixButtonName(); });
	TestTrue(TEXT("the add row names it"),
			 AddRow && AddRow->Label == UCataclysmForgeLayout::AddAffixRowLabel(TEXT("Flat energy shield regeneration"), 1));
	TestTrue(TEXT("the choice waits on the confirm"), Screen->IsConfirmWaiting());
	TestTrue(TEXT("which says Add affix"), Screen->ConfirmText().StartsWith(TEXT("Add affix: ")));
	const TArray<FCataclysmForgePreviewRow> Foot = Screen->Preview();
	TestTrue(TEXT("the foot previews it, its residue and its cost"),
			 Foot.Num() == 3 && Foot[0].Key == TEXT("Add a learned affix") && Foot[1].Key == TEXT("Residue")
				 && Foot[2].Key == TEXT("Cost"));

	// PRESSING THE ROW AGAIN reopens the list with the choice on its ground, and cancels the wait.
	Screen->ClickAddAffixRowForTests();
	TestTrue(TEXT("the row's press reopens the list"), Screen->IsAddAffixListOpen());
	const FName ChosenButton = UCataclysmForgeLayout::AddAffixChoiceButtonNameFor(Regeneration);
	const FCataclysmCraftRow* Chosen = Screen->RowsShown().FindByPredicate(
		[&ChosenButton](const FCataclysmCraftRow& Row) { return Row.ButtonName == ChosenButton; });
	TestTrue(TEXT("with the choice on its ground"), Chosen && Chosen->bChosen);
	TestFalse(TEXT("and nothing waits while it is open"), Screen->IsConfirmWaiting());
	Screen->ClickActionForTests(ChosenButton);

	Screen->ConfirmForTests();
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	AddInfo(FString::Printf(TEXT("ADD LIST: added? '%s'"), *Screen->MessageText()));
	TestTrue(TEXT("the confirm adds exactly that affix, at tier 1, as the third"),
			 After && After->Affixes.Num() == 3 && After->Affixes[2].Affix == Regeneration && After->Affixes[2].Tier == 1);
	TestTrue(TEXT("and says so"), Screen->MessageText().StartsWith(TEXT("Added Flat energy shield regeneration at tier 1")));
	TestTrue(TEXT("and the row names no affix again"), Screen->AddAffixPickedForTests().IsNone());
	return true;
}

/**
 * THE FORGE TAB'S FOOT PREVIEW (`1_forge.png`): before a press nothing; after an upgrade's first press its words, the
 * residue it takes the piece from and to, and its cost; after the craft, nothing again and the craft's message. From
 * plain data, a row's words split at its colon and its cost in the mock's words. Prints "PREVIEW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeMockMatchPreviewTest,
	"Cataclysm.ForgeMockMatch.TheForgeFootPreviewsTheActionItsResidueAndItsCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeMockMatchPreviewTest::RunTest(const FString&)
{
	using namespace CataclysmForgeMockMatchTest;
	FCataclysmForgeRowCost Cost;
	Cost.bCosted = true;
	Cost.bPossible = true;
	Cost.Gold = 2600;
	Cost.Days = 3;
	Cost.bResidue = true;
	Cost.ResidueBefore = 87.0f;
	Cost.ResidueAfter = 117.0f;
	const TArray<FCataclysmForgePreviewRow> Pure =
		UCataclysmForgeLayout::CraftPreviewFor(TEXT("Raise tier: +64 to armour, tier 3 to 4"), Cost);
	TestTrue(TEXT("the key and value of the row's words, the residue, and the cost"),
			 Pure.Num() == 3 && Pure[0].Key == TEXT("Raise tier") && Pure[0].Value == TEXT("+64 to armour, tier 3 to 4")
				 && Pure[1].Key == TEXT("Residue") && Pure[1].Value == TEXT("87 to 117") && Pure[2].Key == TEXT("Cost")
				 && Pure[2].Value == TEXT("2,600 gold, 3 days"));
	TestEqual(TEXT("a free craft"), UCataclysmForgeLayout::CostWords(FCataclysmForgeRowCost()),
			  FString(TEXT("nothing; no days pass")));

	FMockScene Scene = MakeMockScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmItem Gloves;
	Gloves.Base = FName(TEXT("Gloves_Handwraps"));
	Gloves.Residue = 50.0f;
	const int32 Cell = Scene.Bag()->AddItem(Gloves);
	Scene.Bag()->AddMaterial(UCataclysmForge::StoneFor(1), 4);
	UCataclysmForgeWidget* Screen = MakeMockScreen(Scene);
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	TestTrue(TEXT("CONTROL: nothing previewed before a press"), Screen->Preview().IsEmpty());
	Screen->ClickUpgradeForTests();
	const TArray<FCataclysmForgePreviewRow> Foot = Screen->Preview();
	TArray<FString> Words;
	for (const FCataclysmForgePreviewRow& Row : Foot)
	{
		Words.Add(Row.Key + TEXT(" = ") + Row.Value);
	}
	AddInfo(FString::Printf(TEXT("PREVIEW: %s; warning '%s'"), *FString::Join(Words, TEXT(" | ")),
							*Screen->PreviewWarningText()));
	if (TestEqual(TEXT("three rows after the upgrade's first press"), Foot.Num(), 3))
	{
		TestTrue(TEXT("the upgrade's words"), Foot[0].Value.Contains(TEXT("Upgrade")) || Foot[0].Key.Contains(TEXT("Upgrade")));
		TestEqual(TEXT("its residue"), Foot[1].Key, FString(TEXT("Residue")));
		TestTrue(TEXT("from the gloves' 50"), Foot[1].Value.StartsWith(TEXT("50 to ")));
		TestEqual(TEXT("its cost"), Foot[2].Key, FString(TEXT("Cost")));
		TestTrue(TEXT("in gold and a day"), Foot[2].Value.Contains(TEXT("gold")) && Foot[2].Value.Contains(TEXT("1 day")));
	}
	Screen->ConfirmForTests();
	TestTrue(TEXT("after the craft nothing is previewed"), Screen->Preview().IsEmpty());
	TestFalse(TEXT("and the craft's message stays"), Screen->MessageText().IsEmpty());
	return true;
}

/**
 * THE LEARNED TAB'S COLUMNS (the owner, 2026-12-18), on the generated `WBP_CraftingScreen`: on the Learned tab the card
 * column, which holds the affix list, is 696 wide and the actions column, which holds the enchantment list, 560; on every
 * other tab the card column is 560 and the actions column fills the rest (read back as 0). And the forge's preview rows
 * are collapsed until an action waits. Prints "COLUMNS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeMockMatchColumnsTest,
	"Cataclysm.ForgeMockMatch.TheLearnedTabWidensTheAffixListAndOtherTabsDoNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeMockMatchColumnsTest::RunTest(const FString&)
{
	using namespace CataclysmForgeMockMatchTest;
	TestEqual(TEXT("the Learned card column, from the layout"),
			  UCataclysmForgeLayout::CardColumnWidthFor(ECataclysmCraftTab::Learned), 696.0f);
	TestEqual(TEXT("its actions column"), UCataclysmForgeLayout::ActionsColumnWidthFor(ECataclysmCraftTab::Learned), 560.0f);

	const TSubclassOf<UCataclysmForgeWidget> ScreenClass = TSoftClassPtr<UCataclysmForgeWidget>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftingScreen.WBP_CraftingScreen_C"))).LoadSynchronous();
	if (!TestNotNull(TEXT("set-up: WBP_CraftingScreen loads; tools/generate_crafting_screen_assets.py makes it"),
					 ScreenClass.Get()))
	{
		return false;
	}
	FMockScene Scene = MakeMockScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Cell = Scene.Bag()->AddItem(MockHelm(0));
	Scene.Bag()->AddMaterial(UCataclysmForge::StoneFor(1), 4);
	UCataclysmForgeWidget* Screen = CreateWidget<UCataclysmForgeWidget>(Scene.World, ScreenClass);
	if (!TestNotNull(TEXT("set-up: the screen was made from the asset"), Screen))
	{
		return false;
	}
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();

	TArray<FString> Seen;
	for (const ECataclysmCraftTab Tab : UCataclysmForgeLayout::CraftTabs())
	{
		Screen->SelectTabForTests(Tab);
		const bool bLearned = Tab == ECataclysmCraftTab::Learned;
		const float Card = Screen->CardColumnWidthForTests();
		const float Actions = Screen->ActionsColumnWidthForTests();
		Seen.Add(FString::Printf(TEXT("%d: %.0f / %.0f"), static_cast<int32>(Tab), Card, Actions));
		TestEqual(FString::Printf(TEXT("tab %d's card column"), static_cast<int32>(Tab)), Card, bLearned ? 696.0f : 560.0f);
		TestEqual(FString::Printf(TEXT("tab %d's actions column"), static_cast<int32>(Tab)), Actions,
				  bLearned ? 560.0f : 0.0f);
	}
	AddInfo(FString::Printf(TEXT("COLUMNS: %s"), *FString::Join(Seen, TEXT(", "))));

	Screen->SelectTabForTests(ECataclysmCraftTab::Forge);
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	TestEqual(TEXT("no preview row shown before a press"), Screen->PreviewRowsShownForTests(), 0);
	Screen->ClickUpgradeForTests();
	TestEqual(TEXT("three after the upgrade's first press"), Screen->PreviewRowsShownForTests(), 3);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
