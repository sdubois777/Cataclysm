// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Interface/CataclysmCraftPiece.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmInventoryWidget.h"
#include "Interface/CataclysmItemPictures.h"
#include "Interface/CataclysmMerchantLayout.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/SoftObjectPath.h"

/**
 * An item with a picture shows the picture and no words; one without shows its name; the picture is the base's own row name.
 * The owner, 2026-12-31: "2d/3d models for the rest of the gear".
 *
 * NOT CHECKED: how it looks. The tests' editor draws nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemPicturesFoundTest,
	"Cataclysm.ItemPictures.EveryWeaponWithAModelOfItsOwnHasAPictureNamedAfterItsBase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmItemPicturesFoundTest::RunTest(const FString&)
{
	TestEqual(TEXT("the name is made of the base's row name"), FCataclysmItemPictures::PathFor(TEXT("Weapon_Sword_Falchion")),
			  FString(TEXT("/Game/Interface/ItemPictures/T_Item_Weapon_Sword_Falchion.T_Item_Weapon_Sword_Falchion")));
	TestTrue(TEXT("no base has no path"), FCataclysmItemPictures::PathFor(NAME_None).IsEmpty());
	TestNull(TEXT("and no picture"), FCataclysmItemPictures::PictureFor(NAME_None));
	TestNull(TEXT("nor has a base that is not there"), FCataclysmItemPictures::PictureFor(TEXT("Not_A_Base")));

	const UDataTable* Table = UCataclysmWeaponMeshes::LoadTable();
	if (!TestNotNull(TEXT("DT_WeaponMeshes"), Table))
	{
		return false;
	}
	TSet<const UTexture2D*> Seen;
	int32 Own = 0;
	Table->ForeachRow<FCataclysmWeaponMeshRow>(TEXT("ItemPictures"), [&](const FName& Base, const FCataclysmWeaponMeshRow& Row)
	{
		if (!UCataclysmWeaponMeshes::HasAModelOfItsOwn(Table, Base))
		{
			return;
		}
		++Own;
		const UTexture2D* const Picture = FCataclysmItemPictures::PictureFor(Base);
		if (TestNotNull(FString::Printf(TEXT("%s has a picture"), *Base.ToString()), Picture))
		{
			TestEqual(FString::Printf(TEXT("%s's is 256 by 256 dots"), *Base.ToString()), Picture->GetImportedSize(), FIntPoint(256, 256));
			TestFalse(FString::Printf(TEXT("%s's is no other base's"), *Base.ToString()), Seen.Contains(Picture));
			Seen.Add(Picture);
		}
	});
	TestTrue(FString::Printf(TEXT("fifteen weapons and more have a model of their own; it is %d"), Own), Own >= 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemPicturesUprightTest,
	"Cataclysm.ItemPictures.APieceThatIsNotSquareHasAPictureInItsOwnShape",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmItemPicturesUprightTest::RunTest(const FString&)
{
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("the table of bases"), Bases))
	{
		return false;
	}
	int32 Shaped = 0;
	for (const FName& Base : Bases->GetRowNames())
	{
		FCataclysmItem Item;
		Item.Base = Base;
		const FIntPoint Cells = UCataclysmInventoryComponent::CellsOf(Item);
		UTexture2D* const Square = FCataclysmItemPictures::PictureFor(Base);
		FVector2D Shape;
		UTexture2D* const InTheBag = FCataclysmItemPictures::GridPictureFor(Base, Cells, Shape);
		if (Cells.X == Cells.Y || !Square)
		{
			TestTrue(*FString::Printf(TEXT("%s shows its square one"), *Base.ToString()), InTheBag == Square || !Square);
			continue;
		}
		++Shaped;
		TestTrue(*FString::Printf(TEXT("%s has one of %d by %d cells"), *Base.ToString(), Cells.X, Cells.Y),
			InTheBag && InTheBag != Square && Shape == FVector2D(Cells));
	}
	TestTrue(*FString::Printf(TEXT("fifteen weapons and more have one; it is %d"), Shaped), Shaped >= 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemPicturesInACellTest,
	"Cataclysm.ItemPictures.ACellShowsThePictureAloneOrTheNameAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmItemPicturesInACellTest::RunTest(const FString&)
{
	FCataclysmInventoryCellWidgets Cell;
	Cell.Picture = NewObject<UImage>(GetTransientPackage());
	Cell.Label = NewObject<UTextBlock>(GetTransientPackage());
	const FVector2D Room(44.0, 140.0);
	const auto Shown = [&Cell] { return Cell.Picture->GetVisibility() != ESlateVisibility::Collapsed; };

	UCataclysmInventoryWidget::ShowContents(Cell, TEXT("Weapon_Sword"), FIntPoint(1, 3), Room, TEXT("Sword"));
	TestTrue(TEXT("**A SWORD SHOWS ITS PICTURE**"), Shown());
	FVector2D Shape;
	TestTrue(TEXT("which is the sword's upright one"), Cell.Picture->GetBrush().GetResourceObject()
		== FCataclysmItemPictures::GridPictureFor(TEXT("Weapon_Sword"), FIntPoint(1, 3), Shape));
	TestTrue(TEXT("in the shape of its cells, as large as the room lets it be"), Shape == FVector2D(1.0, 3.0)
		&& FVector2D(Cell.Picture->GetBrush().GetImageSize()).Equals(FVector2D(44.0, 132.0), 0.01));
	TestTrue(TEXT("**AND NO WORDS OVER IT**"), Cell.Label->GetText().IsEmpty());
	TestEqual(TEXT("and it takes no click from the cell"), Cell.Picture->GetVisibility(), ESlateVisibility::HitTestInvisible);

	// THE SAME CELL NEXT HOLDS SOMETHING WITHOUT A PICTURE, as when an item is moved: the sword must not stay in it.
	UCataclysmInventoryWidget::ShowContents(Cell, TEXT("Not_A_Base"), FIntPoint(2, 2), Room, TEXT("Helm"));
	TestFalse(TEXT("**WHAT HAS NONE SHOWS NONE**"), Shown());
	TestEqual(TEXT("**BUT ITS NAME**"), Cell.Label->GetText().ToString(), FString(TEXT("Helm")));

	UCataclysmInventoryWidget::ShowContents(Cell, NAME_None, FIntPoint(1, 1), Room, FString());
	TestTrue(TEXT("an empty cell shows neither"), !Shown() && Cell.Label->GetText().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemPicturesInTheListsTest,
	"Cataclysm.ItemPictures.TheMerchantsAndTheForgesLinesSayWhichPictureIsTheirs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmItemPicturesInTheListsTest::RunTest(const FString&)
{
	FCataclysmForgeEntry Empty;
	TestTrue(TEXT("a line without an item asks for none"), Empty.Base.IsNone());

	FCataclysmItem Item;
	Item.Base = TEXT("Weapon_Dagger_Kris");
	Item.GearLevel = 3;
	TestEqual(TEXT("a line of the sell list"), UCataclysmMerchantLayout::SellEntryFor(Item, 0).Base, Item.Base);
	FCataclysmMerchantSale Sale;
	Sale.Item = Item;
	TestEqual(TEXT("a line of the buy back list"), UCataclysmMerchantLayout::SaleEntryFor(Sale, 0).Base, Item.Base);
	FCataclysmMerchantStockPiece Piece;
	Piece.Item = Item;
	TestEqual(TEXT("a line of the stock"), UCataclysmMerchantLayout::StockEntryFor(Piece, 0, 100).Base, Item.Base);

	UCataclysmInventoryComponent* const Bag = NewObject<UCataclysmInventoryComponent>(GetTransientPackage());
	Bag->AddItem(Item);
	const TArray<FCataclysmForgeEntry> AtTheForge = UCataclysmForgeLayout::EntriesFor(nullptr, Bag);
	TestTrue(TEXT("a line of the forge"), AtTheForge.Num() == 1 && AtTheForge[0].Base == Item.Base);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemPicturesOnALineTest,
	"Cataclysm.ItemPictures.ALineShowsASwordsPictureBesideItsNameAndAHelmsNameAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** The line itself, made from the asset both the merchant's and the forge's screen use. */
bool FCataclysmItemPicturesOnALineTest::RunTest(const FString&)
{
	const TSubclassOf<UCataclysmCraftPiece> LineClass = TSoftClassPtr<UCataclysmCraftPiece>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftPiece.WBP_CraftPiece_C"))).LoadSynchronous();
	UWorld* const World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: WBP_CraftPiece loads"), LineClass.Get()) || !TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmCraftPiece* const Line = CreateWidget<UCataclysmCraftPiece>(World, LineClass);
	if (!TestNotNull(TEXT("set-up: a line"), Line))
	{
		return false;
	}
	FCataclysmForgeEntry Sword, Helm;
	Sword.Name = TEXT("Sword");
	Sword.Base = TEXT("Weapon_Sword");
	Helm.Name = TEXT("Helm");
	// A BASE THAT WILL NEVER HAVE A PICTURE stands for the helm, whose own is on its way.
	Helm.Base = TEXT("Not_A_Base");
	Line->SetPiece(Sword, /*bInChosen=*/false);
	TestEqual(TEXT("the line asks for the sword's"), Line->PictureBase(), Sword.Base);
	TestTrue(TEXT("**A SWORD'S LINE SHOWS ITS PICTURE**"), Line->IsPictureShown());
	TestEqual(TEXT("**AND ITS NAME BESIDE IT**"), Line->NameShown(), Sword.Name);
	// THE SAME LINE NEXT HOLDS THE HELM, as when the list is scrolled to another piece.
	Line->SetPiece(Helm, /*bInChosen=*/false);
	TestFalse(TEXT("**A HELM'S SHOWS NONE**"), Line->IsPictureShown());
	TestEqual(TEXT("but its name"), Line->NameShown(), Helm.Name);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemPicturesOnTwoLinesTest,
	"Cataclysm.ItemPictures.AMerchantsLineShowsTheNameAboveTheSlotAndPriceAndAForgesLineKeepsThemBesideEachOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** The longest name of a weapon beside the longest words for its slot, which on one line lay over each other. */
bool FCataclysmItemPicturesOnTwoLinesTest::RunTest(const FString&)
{
	const TSubclassOf<UCataclysmCraftPiece> LineClass = TSoftClassPtr<UCataclysmCraftPiece>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftPiece.WBP_CraftPiece_C"))).LoadSynchronous();
	UWorld* const World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: WBP_CraftPiece loads"), LineClass.Get()) || !TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UCataclysmCraftPiece* const Line = CreateWidget<UCataclysmCraftPiece>(World, LineClass);
	if (!TestNotNull(TEXT("set-up: a line"), Line))
	{
		return false;
	}
	const auto Down = [Line](const TCHAR* Name) {
		const UWidget* const Text = Line->GetWidgetFromName(Name);
		return Text ? static_cast<float>(Text->GetRenderTransform().Translation.Y) : -1000.0f;
	};
	const auto Room = [Line]() {
		const UWidget* const Row = Line->GetWidgetFromName(TEXT("PieceRow"));
		const UOverlaySlot* const Its = Row ? Cast<UOverlaySlot>(Row->Slot) : nullptr;
		return Its ? Its->GetPadding() : FMargin(-1000.0f);
	};
	FCataclysmForgeEntry AtTheForge;
	AtTheForge.Name = TEXT("Cataclysmic Executioner's Sword");
	AtTheForge.Base = TEXT("Weapon_Greatsword_Executioners_Sword");
	AtTheForge.Where = TEXT("Weapon +3");
	FCataclysmForgeEntry Sold = AtTheForge;
	Sold.Where = TEXT("Two-handed weapon +3 \u00B7 ");
	Sold.Price = TEXT("2,600 gold");
	FCataclysmForgeEntry Gone = Sold;
	Gone.Price.Reset();
	Gone.bGone = true;

	Line->SetPiece(AtTheForge, /*bInChosen=*/false);
	const FMargin OneLine = Room();
	TestEqual(TEXT("a forge's name is where it was"), Down(TEXT("ChoiceLabel")), 0.0f);
	TestEqual(TEXT("and so are its words"), Down(TEXT("WhereLabel")), 0.0f);
	for (const FCataclysmForgeEntry* const Entry : {&Sold, &Gone})
	{
		const TCHAR* const What = Entry->bGone ? TEXT("bought") : TEXT("for sale");
		Line->SetPiece(*Entry, /*bInChosen=*/false);
		TestEqual(FString::Printf(TEXT("**THE NAME IS DRAWN ABOVE**: %s"), What), Down(TEXT("ChoiceLabel")), -UCataclysmCraftPiece::HalfALinePx);
		TestEqual(FString::Printf(TEXT("**AND THE SLOT BELOW IT**: %s"), What), Down(TEXT("WhereLabel")), UCataclysmCraftPiece::HalfALinePx);
		TestEqual(FString::Printf(TEXT("with the price: %s"), What), Down(TEXT("PriceLabel")), UCataclysmCraftPiece::HalfALinePx);
		TestEqual(FString::Printf(TEXT("**AND THE ROW IS A LINE HIGHER**: %s"), What), Room().Top + Room().Bottom,
				  OneLine.Top + OneLine.Bottom + 2.0f * UCataclysmCraftPiece::HalfALinePx);
		TestEqual(FString::Printf(TEXT("clear of the scroll bar as before: %s"), What), Room().Right, OneLine.Right);
	}
	// THE SAME LINE ON A FORGE'S PIECE AGAIN is back on one line.
	Line->SetPiece(AtTheForge, /*bInChosen=*/false);
	TestEqual(TEXT("back on one line"), Room().Top + Room().Bottom, OneLine.Top + OneLine.Bottom);
	TestEqual(TEXT("with its name where it was"), Down(TEXT("ChoiceLabel")), 0.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
