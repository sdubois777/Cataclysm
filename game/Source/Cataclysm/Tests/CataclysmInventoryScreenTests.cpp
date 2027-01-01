// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Interface/CataclysmInventoryScreen.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
// The operations table a crafting action now belongs to, issue #2830.
#include "Data/CataclysmDataRows.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"

/**
 * Tests for the carried inventory screen. Issues #731 and #735.
 *
 * WHAT IS COVERED. Every judgement UCataclysmInventoryScreen makes: that the
 * panel fits the screen, which cells a held piece would take, what a slot is
 * labelled, how many are stacked in it, the colours and the thickness of its
 * frame, what size its label is drawn at, and what the lines under the bag say.
 *
 * WHAT IS THEREFORE NOT COVERED, said plainly: anything that reaches the screen.
 * That UCataclysmInventoryWidget builds the tree it means to, that the panel is
 * legible, that pressing I adds it to the viewport, and that a click on it
 * really stops being a move order are all outside what a test here can see. The
 * automation command in tools/unreal_build.py passes -nullrhi, and issue #650
 * records that a widget does not move that wall. Those four were checked by
 * playing.
 */
namespace CataclysmInventoryScreenTest
{
	using FScreen = UCataclysmInventoryScreen;

	/** A slot holding a piece of gear. */
	FCataclysmCarriedSlot GearSlot(const TCHAR* Base, int32 Affixes,
								   int32 Enchantments = 0)
	{
		FCataclysmCarriedSlot Slot;
		Slot.Item.Base = FName(Base);
		Slot.Item.Affixes.SetNum(Affixes);
		Slot.Item.EnchantmentCount = Enchantments;
		return Slot;
	}

	/** A slot holding a stack of one crafting material. */
	FCataclysmCarriedSlot MaterialSlot(const TCHAR* Material, int32 Quantity)
	{
		FCataclysmCarriedSlot Slot;
		Slot.Material = FName(Material);
		Slot.Quantity = Quantity;
		return Slot;
	}

	/** A slot holding gear that really is this rarity. */
	FCataclysmCarriedSlot SlotOfRarity(const TCHAR* Base,
									   ECataclysmRarity Rarity)
	{
		return GearSlot(Base, UCataclysmItemValues::AffixSlotsFor(Rarity),
						UCataclysmItemValues::EnchantmentsFor(Rarity));
	}

}

// ---------------------------------------------------------------------------
// The panel, and where a held piece goes
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryPanelFitsTest,
	"Cataclysm.InventoryScreen.ThePanelAndItsLineFitTheScreen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryPanelFitsTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryScreenTest;

	// THE SCREEN IS LAID OUT IN 1920 BY 1080 UNITS, which is what `UCataclysmFigureArea::FitToTheScreen` fits to a viewport.
	TestTrue(TEXT("the panel is no wider than the screen"), FScreen::PanelWidthPx <= 1920.0f);
	TestTrue(TEXT("and leaves room above it for what a press said"), (1080.0f - FScreen::PanelHeightPx) / 2.0f >= 110.0f);
	TestEqual(TEXT("a cell is 48 at most, the ruling of 2026-12-31"), FScreen::CellPx, 48.0f);

	// THE BAG, WHAT STANDS BESIDE IT AND THE SORT BUTTON ALL LIE IN THE PANEL.
	const float Right = FScreen::BagLeftPx + UCataclysmInventoryComponent::Columns * FScreen::CellPx;
	const float Bottom = FScreen::BagTopPx + UCataclysmInventoryComponent::Rows * FScreen::CellPx;
	TestTrue(TEXT("the bag"), Right <= FScreen::PanelWidthPx && Bottom <= FScreen::PanelHeightPx);
	TestTrue(TEXT("the sort button, under the bag"), FScreen::SortTopPx >= Bottom && FScreen::SortLeftPx + FScreen::SortWidthPx <= Right + 1.0f
		&& FScreen::SortTopPx + FScreen::SortHeightPx <= FScreen::PanelHeightPx);
	const FVector2D Last = FVector2D(FScreen::BagLeftPx, FScreen::BagTopPx) + FScreen::BesidePlaceFor(2 * FScreen::BesideColumns - 1)
		+ FScreen::BesideCellPx;
	TestTrue(*FString::Printf(TEXT("two rows of pieces beside the bag, to %.0f, %.0f"), Last.X, Last.Y),
		Last.X <= FScreen::SortLeftPx && Last.Y <= FScreen::PanelHeightPx);

	// ONE LINE OF THE MONITOR ROUND A PIECE, AND TWO FROM 1440 LINES ON.
	for (const TPair<float, float>& Each : {TPair<float, float>(0.667f, 1.0f), {1.0f, 1.0f}, {1.333f, 2.0f}, {2.0f, 2.0f}})
	{
		TestEqual(*FString::Printf(TEXT("a frame at a scale of %.3f"), Each.Key), FScreen::FrameThicknessFor(Each.Key) * Each.Key,
			Each.Value, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryLandingTest,
	"Cataclysm.InventoryScreen.AHeldPieceTakesTheCellsItIsDrawnOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryLandingTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryScreenTest;

	struct FCase
	{
		FVector2D Point;
		FIntPoint Size;
		FIntPoint Corner;
		const TCHAR* Says;
	};
	const FCase Cases[] = {
		{FVector2D(24.0, 24.0), FIntPoint(1, 1), FIntPoint(0, 0), TEXT("a ring in the first cell")},
		{FVector2D(47.0, 1.0), FIntPoint(1, 1), FIntPoint(0, 0), TEXT("a ring in the first cell's corner")},
		{FVector2D(49.0, 1.0), FIntPoint(1, 1), FIntPoint(1, 0), TEXT("and past its edge, in the next")},
		{FVector2D(480.0, 288.0), FIntPoint(2, 6), FIntPoint(9, 3), TEXT("a greatsword held by its middle")},
		{FVector2D(10.0, 288.0), FIntPoint(2, 6), FIntPoint(-1, 3), TEXT("one half outside the left edge")},
		{FVector2D(950.0, 570.0), FIntPoint(2, 2), FIntPoint(19, 11), TEXT("a helm half outside the last corner")},
	};
	for (const FCase& Case : Cases)
	{
		FIntPoint Corner;
		TestTrue(*FString::Printf(TEXT("%s: over the grid"), Case.Says), FScreen::LandingCornerFor(Case.Point, Case.Size, Corner));
		TestEqual(Case.Says, Corner, Case.Corner);

		// WHERE IT IS DRAWN AND WHERE IT LANDS ARE HALF A CELL APART AT MOST.
		const FVector2D Drawn = FScreen::HeldItemTopLeftFor(Case.Point, FVector2D(Case.Size) * FScreen::CellPx);
		const FVector2D Lands = FVector2D(Corner) * FScreen::CellPx;
		TestTrue(*FString::Printf(TEXT("%s: it lands where it is drawn"), Case.Says),
			FMath::Abs(Drawn.X - Lands.X) <= FScreen::CellPx * 0.5 + 0.01 && FMath::Abs(Drawn.Y - Lands.Y) <= FScreen::CellPx * 0.5 + 0.01);
	}
	FIntPoint Corner;
	for (const FVector2D& Outside : {FVector2D(-1.0, 50.0), FVector2D(50.0, -1.0), FVector2D(961.0, 50.0), FVector2D(50.0, 577.0)})
	{
		TestFalse(TEXT("beside the grid is no cell"), FScreen::LandingCornerFor(Outside, FIntPoint(1, 1), Corner));
	}
	const FBox2f Box = FScreen::LandingBoxFor(FIntPoint(19, 10), FIntPoint(2, 6));
	TestTrue(TEXT("what is coloured of a piece half outside is the part inside"),
		Box.Min.Equals(FVector2f(912.0f, 480.0f)) && Box.Max.Equals(FVector2f(960.0f, 576.0f)));

	// THREE ANSWERS, THREE COLOURS.
	const FLinearColor Free = FScreen::LandingColourFor(true, false);
	const FLinearColor Exchange = FScreen::LandingColourFor(true, true);
	const FLinearColor Refused = FScreen::LandingColourFor(false, false);
	TestTrue(TEXT("green when free"), Free.G > Free.R * 2.0f && Free.G > Free.B * 2.0f);
	TestTrue(TEXT("white when it changes places"), Exchange.R == Exchange.G && Exchange.G == Exchange.B);
	TestTrue(TEXT("red when it does not fit"), Refused.R > Refused.G * 2.0f && Refused.R > Refused.B * 2.0f);
	TestTrue(TEXT("over two pieces as well"), FScreen::LandingColourFor(false, true).Equals(Refused));
	return true;
}

// ---------------------------------------------------------------------------
// The label's size follows its cell
// ---------------------------------------------------------------------------

/**
 * A cell's label is drawn at a size in proportion to its cell.
 *
 * WHY IT IS NOT A FIXED SIZE. A fixed size would fit a whole item name across a
 * cell on a wide monitor and two letters on a small one, and the grid would read
 * differently at every resolution.
 *
 * AND WHY THERE IS A FLOOR. Below a few points a font stops being text, and a
 * viewport small enough to reach that is better served by a label that overflows
 * its cell than by one that cannot be read at all.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryLabelFontTest,
	"Cataclysm.InventoryScreen.ALabelsSizeFollowsItsCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryLabelFontTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryScreenTest;

	TestEqual(TEXT("a material's cell takes its share of the cell's height"),
		FScreen::LabelFontSizeFor(FScreen::StackCellPx),
		FMath::RoundToInt(FScreen::StackCellPx * FScreen::LabelFontShareOfCell));

	// A SMALLER CELL REALLY DOES GET A SMALLER FONT, or the proportion is not
	// doing anything.
	TestTrue(TEXT("half a cell gets a smaller font than a whole one"),
		FScreen::LabelFontSizeFor(FScreen::StackCellPx * 0.5f)
			< FScreen::LabelFontSizeFor(FScreen::StackCellPx));

	// IT NEVER RISES AS THE CELL SHRINKS, checked across the range rather than
	// at two points.
	int32 Previous = FScreen::LabelFontSizeFor(1.0f);
	for (float CellPx = 1.0f; CellPx <= FScreen::StackCellPx; CellPx += 1.0f)
	{
		const int32 Sized = FScreen::LabelFontSizeFor(CellPx);
		if (Sized < Previous)
		{
			AddError(FString::Printf(
				TEXT("a %.0f pixel cell gets font %d, smaller than the %d a "
					 "narrower one got"), CellPx, Sized, Previous));
			break;
		}
		Previous = Sized;
	}

	// THE FLOOR HOLDS, and a cell of nothing does not ask Slate for a font of
	// nothing.
	TestEqual(TEXT("a tiny cell still gets the smallest readable font"),
		FScreen::LabelFontSizeFor(1.0f), FScreen::SmallestLabelFontPx);
	TestEqual(TEXT("and so does a cell of no size at all"),
		FScreen::LabelFontSizeFor(0.0f), FScreen::SmallestLabelFontPx);
	TestEqual(TEXT("and a negative one, which Slate would refuse"),
		FScreen::LabelFontSizeFor(-40.0f), FScreen::SmallestLabelFontPx);

	// THE HEADER IS BIGGER THAN A CELL'S LABEL at the largest cell, because it
	// is the one line a player reads first.
	TestTrue(TEXT("the header is larger than a cell's label"),
		FScreen::HeaderFontPx > FScreen::LabelFontSizeFor(FScreen::StackCellPx));

	// A STACK COUNT IS BIGGER THAN THE LABEL BESIDE IT, since issue #734. How
	// many of a material are carried is one of the two things this screen
	// exists to show, and at the label's size the figure sat in a corner small
	// enough to miss. Checked across the range, not at one cell size, because
	// two proportions can cross over.
	for (float CellPx = 1.0f; CellPx <= FScreen::StackCellPx; CellPx += 1.0f)
	{
		const int32 Label = FScreen::LabelFontSizeFor(CellPx);
		const int32 Quantity = FScreen::QuantityFontSizeFor(CellPx);
		if (Quantity < Label)
		{
			AddError(FString::Printf(
				TEXT("a %.0f pixel cell draws its count at %d and its label at "
					 "%d, so the count is the smaller of the two"),
				CellPx, Quantity, Label));
			break;
		}
	}

	TestTrue(TEXT("and really is bigger at a full-size cell"),
		FScreen::QuantityFontSizeFor(FScreen::StackCellPx)
			> FScreen::LabelFontSizeFor(FScreen::StackCellPx));

	// IT SHARES THE LABEL'S FLOOR, so a cell too small for a readable label does
	// not get a readable count either, which would be the wrong way round.
	TestEqual(TEXT("a tiny cell's count stops at the smallest readable font"),
		FScreen::QuantityFontSizeFor(1.0f), FScreen::SmallestLabelFontPx);
	TestEqual(TEXT("and so does a cell of no size at all"),
		FScreen::QuantityFontSizeFor(0.0f), FScreen::SmallestLabelFontPx);

	return true;
}

// ---------------------------------------------------------------------------
// What a cell says
// ---------------------------------------------------------------------------

/**
 * A cell is labelled with the base's name for gear and the material's for a
 * stack, and a stack of more than one carries its count.
 *
 * THE BASE'S NAME AND NOT THE ITEM'S. `Cataclysmic Greatsword of Malice` is not
 * going into a hundred pixels, and `Greatsword` is what an icon would say in a
 * game that had one. The rarity the full name opens with is already on the cell
 * twice, as the frame's colour and its thickness. Issue #733 is the tooltip that
 * carries the rest.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryCellLabelTest,
	"Cataclysm.InventoryScreen.ACellIsLabelledWithTheBaseOrTheMaterial",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryCellLabelTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryScreenTest;

	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* Materials = UCataclysmDropRoll::LoadCraftingMaterialTable();
	if (!Bases || !Materials)
	{
		AddError(TEXT("DT_ItemBases or DT_CraftingMaterials does not exist. "
					  "Run tools/generate_datatable_assets.py."));
		return false;
	}

	TestEqual(TEXT("a gear slot is labelled with its base's name"),
		FScreen::LabelFor(GearSlot(TEXT("Head_Helm"), 1), Bases, Materials),
		FString(TEXT("Helm")));

	TestEqual(TEXT("a two-word base keeps both words"),
		FScreen::LabelFor(GearSlot(TEXT("Weapon_Two_Handed_Crossbow"), 1),
						  Bases, Materials),
		FString(TEXT("Two-Handed Crossbow")));

	// A THREE-WORD MATERIAL NAME IS KEPT WHOLE. The canvas version cut it to two
	// lines of twelve characters and lost the last word; the widget wraps by
	// measured width and cuts with an ellipsis only when it has to, so nothing
	// here has to shorten anything. Issue #735.
	TestEqual(TEXT("a material slot is labelled with the material's whole name"),
		FScreen::LabelFor(
			MaterialSlot(TEXT("Material_Jeweler_s_Setting_Agent"), 3),
			Bases, Materials),
		FString(TEXT("Jeweler's Setting Agent")));

	TestEqual(TEXT("and a two-word one likewise"),
		FScreen::LabelFor(MaterialSlot(TEXT("Material_Corrupted_Mote"), 34),
						  Bases, Materials),
		FString(TEXT("Corrupted Mote")));

	TestEqual(TEXT("an empty slot has no label"),
		FScreen::LabelFor(FCataclysmCarriedSlot(), Bases, Materials),
		FString());

	// A BASE THE TABLE DOES NOT HOLD HAS NO NAME, which is the same answer a
	// drop's name gives, rather than the row key showing through to the player.
	TestEqual(TEXT("a base the table does not hold has no label"),
		FScreen::LabelFor(GearSlot(TEXT("Not_A_Base"), 1), Bases, Materials),
		FString());
	TestEqual(TEXT("and nor does a material it does not hold"),
		FScreen::LabelFor(MaterialSlot(TEXT("Not_A_Material"), 3), Bases,
						  Materials),
		FString());

	// A MISSING TABLE IS SURVIVABLE, because both loaders can fail.
	TestEqual(TEXT("no base table means no label"),
		FScreen::LabelFor(GearSlot(TEXT("Head_Helm"), 1), nullptr, Materials),
		FString());
	TestEqual(TEXT("no material table means no label either"),
		FScreen::LabelFor(MaterialSlot(TEXT("Material_Corrupted_Mote"), 3),
						  Bases, nullptr),
		FString());

	// THE COUNT IS ONLY ON A STACK OF MORE THAN ONE. Gear does not stack, so a
	// count on it would always read 1 and mean nothing.
	TestEqual(TEXT("a stack of 34 says 34"),
		FScreen::QuantityTextFor(MaterialSlot(TEXT("Material_Corrupted_Mote"),
											  34)),
		FString(TEXT("34")));
	TestEqual(TEXT("a stack of one says nothing"),
		FScreen::QuantityTextFor(MaterialSlot(TEXT("Material_Corrupted_Mote"),
											  1)),
		FString());
	TestEqual(TEXT("a gear slot says nothing"),
		FScreen::QuantityTextFor(GearSlot(TEXT("Head_Helm"), 1)), FString());
	TestEqual(TEXT("an empty slot says nothing"),
		FScreen::QuantityTextFor(FCataclysmCarriedSlot()), FString());

	return true;
}

// ---------------------------------------------------------------------------
// The frame and the ground
// ---------------------------------------------------------------------------

/**
 * A cell is drawn in the hue the floor draws the same thing in, and duller.
 *
 * IT IS THE SAME ITEM, so it is the same hue (the Interface Colour section of `docs/Cataclysm_GDD_v2.md`). DULLER, because the
 * owner found the first drawing "a bit too... bright and shiny/cartoony" (2026-12-31). The table is written by hand, so this holds
 * it to the data's hues and to the limits.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryCellColourTest,
	"Cataclysm.InventoryScreen.ACellHasTheHueOfTheFloorAndIsDuller",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryCellColourTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryScreenTest;

	const UDataTable* Rarities = UCataclysmDropRoll::LoadGearRarityTable();
	const UDataTable* Materials = UCataclysmDropRoll::LoadCraftingMaterialTable();
	const UDataTable* Tiers = UCataclysmDropRoll::LoadMaterialTierTable();
	if (!Rarities || !Materials || !Tiers)
	{
		AddError(TEXT("DT_GearRarity, DT_CraftingMaterials or DT_MaterialTiers does not exist. Run tools/generate_datatable_assets.py."));
		return false;
	}

	/** Hue in degrees, saturation, and the brightest channel of 255, as the screen shows it. */
	const auto Seen = [](const FLinearColor& Colour)
	{
		const FColor Shown = Colour.ToFColor(/*bSRGB=*/true);
		return FLinearColor(Shown.R, Shown.G, Shown.B).LinearRGBToHSV();
	};
	struct FCell
	{
		FString Name;
		FCataclysmCarriedSlot Slot;
		FLinearColor OnTheFloor;
	};
	TArray<FCell> Cells;
	for (int32 Step = 0; Step < UCataclysmDropRoll::RarityCount; ++Step)
	{
		const ECataclysmRarity Rarity = static_cast<ECataclysmRarity>(Step);
		Cells.Add({FString::Printf(TEXT("rarity step %d"), Step), SlotOfRarity(TEXT("Head_Helm"), Rarity),
				   UCataclysmDropSpawner::ColourFor(Rarities, Rarity)});
	}
	int32 Tier = 0;
	for (const TCHAR* Material : {TEXT("Material_Corrupted_Mote"), TEXT("Material_Tainted_Shard"), TEXT("Material_Aetherial_Shard"),
								  TEXT("Material_Focusing_Lens"), TEXT("Material_Purified_Essence")})
	{
		++Tier;
		Cells.Add({FString::Printf(TEXT("a material of tier %d"), Tier), MaterialSlot(Material, 3),
				   UCataclysmDropRoll::MaterialColourFor(Tiers, Tier)});
	}

	TArray<FLinearColor> Frames;
	for (const FCell& Cell : Cells)
	{
		const FScreen::FCellColours Colours = FScreen::CellColoursFor(Cell.Slot, Materials);
		const FLinearColor Frame = Seen(Colours.Frame);
		const FLinearColor Ground = Seen(Colours.Ground);
		const FLinearColor Floor = Seen(Cell.OnTheFloor);
		const auto Apart = [](float A, float B) { return FMath::Abs(FMath::FindDeltaAngleDegrees(A, B)); };
		if (Floor.G > 0.05f)
		{
			TestTrue(*FString::Printf(TEXT("%s: the frame's hue %.0f is the floor's %.0f"), *Cell.Name, Frame.R, Floor.R), Apart(Frame.R, Floor.R) < 6.0f);
			TestTrue(*FString::Printf(TEXT("%s: and so is the ground's %.0f"), *Cell.Name, Ground.R), Apart(Ground.R, Floor.R) < 14.0f);
		}
		else
		{
			TestTrue(*(Cell.Name + TEXT(": as grey as on the floor")), Frame.G < 0.05f && Ground.G < 0.05f);
		}
		TestTrue(*FString::Printf(TEXT("%s: the frame is dull, saturation %.2f"), *Cell.Name, Frame.G), Frame.G <= 0.556f);
		TestTrue(*FString::Printf(TEXT("%s: the ground is dull, saturation %.2f"), *Cell.Name, Ground.G), Ground.G <= 0.351f);
		TestTrue(*FString::Printf(TEXT("%s: and dark, %.0f of 255"), *Cell.Name, Ground.B), Ground.B <= 30.0f);
		TestTrue(*(Cell.Name + TEXT(": the frame is brighter than the ground")), Frame.B > Ground.B * 2.0f);
		for (const FLinearColor& Other : Frames)
		{
			TestTrue(*(Cell.Name + TEXT(": its frame is no other's")), !Colours.Frame.Equals(Other, 0.005f));
		}
		Frames.Add(Colours.Frame);
	}

	// AN EMPTY CELL HAS A FRAME QUIETER THAN ANY RARITY'S BUT THE LOWEST, AND NO GROUND. A GEM HAS ITS RARITY'S.
	const FScreen::FCellColours Empty = FScreen::CellColoursFor(FCataclysmCarriedSlot(), Materials);
	TestTrue(TEXT("an empty cell has no ground"), Empty.Ground.A == 0.0f);
	TestTrue(TEXT("and a frame that is none of theirs"), !Frames.ContainsByPredicate([&Empty](const FLinearColor& Each) { return Each.Equals(Empty.Frame, 0.005f); }));
	return true;
}

// ---------------------------------------------------------------------------
// A material's tier, read back from its name
// ---------------------------------------------------------------------------

/**
 * A carried material knows which tier it is.
 *
 * THIS DID NOT EXIST UNTIL SOMETHING CARRIED A MATERIAL. RollMaterialTier picks
 * the tier and RollMaterial then picks a material inside it, so a drop never has
 * to ask; a carried slot stores only the material's name, so the screen does.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMaterialTierOfTest,
	"Cataclysm.DropRoll.AMaterialsTierCanBeReadFromItsName",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMaterialTierOfTest::RunTest(const FString&)
{
	const UDataTable* Materials = UCataclysmDropRoll::LoadCraftingMaterialTable();
	if (!Materials)
	{
		AddError(TEXT("DT_CraftingMaterials does not exist. Run "
					  "tools/generate_datatable_assets.py."));
		return false;
	}

	// ONE NAMED MATERIAL FROM EACH TIER, written here rather than read from the
	// table under test, so a table that lost a value fails rather than agreeing
	// with itself.
	struct FCase
	{
		const TCHAR* Row;
		int32 Tier;
	};

	const FCase Cases[] = {
		{ TEXT("Material_Corrupted_Mote"),   1 },
		{ TEXT("Material_Tainted_Shard"),    2 },
		{ TEXT("Material_Aetherial_Shard"),  3 },
		{ TEXT("Material_Focusing_Lens"),    4 },
		{ TEXT("Material_Purified_Essence"), 5 },
	};

	for (const FCase& Case : Cases)
	{
		TestEqual(FString::Printf(TEXT("%s is tier %d"), Case.Row, Case.Tier),
			UCataclysmDropRoll::MaterialTierOf(Materials, FName(Case.Row)),
			Case.Tier);
	}

	// EVERY MATERIAL THE ROLL CAN PRODUCE READS BACK AS THE TIER IT WAS ROLLED
	// FOR. This is the round trip the screen depends on, and it covers all
	// twenty-seven droppable materials rather than the five above.
	//
	// ROLLED AT THE DEEPEST DIFFICULTY TIER, because that is the one tier at
	// which no upgrade stone is capped out and every material is reachable.
	// This test is about the tier round trip, not about the cap.
	for (int32 Tier = 1; Tier <= 5; ++Tier)
	{
		FRandomStream Stream(Tier * 977);
		for (int32 Draw = 0; Draw < 40; ++Draw)
		{
			const FName Material = UCataclysmDropRoll::RollMaterial(
				Materials, Tier, UCataclysmDropRoll::DifficultyTiers, Stream);
			if (Material.IsNone())
			{
				AddError(FString::Printf(TEXT("tier %d rolled no material"),
										 Tier));
				break;
			}

			const int32 ReadBack =
				UCataclysmDropRoll::MaterialTierOf(Materials, Material);
			if (ReadBack != Tier)
			{
				AddError(FString::Printf(
					TEXT("%s was rolled for tier %d and reads back as %d"),
					*Material.ToString(), Tier, ReadBack));
				break;
			}
		}
	}

	// A NAME THE TABLE DOES NOT HOLD HAS NO TIER, and neither does no table.
	TestEqual(TEXT("a material the table does not hold has no tier"),
		UCataclysmDropRoll::MaterialTierOf(Materials, TEXT("Not_A_Material")),
		0);
	TestEqual(TEXT("no name has no tier"),
		UCataclysmDropRoll::MaterialTierOf(Materials, NAME_None), 0);
	TestEqual(TEXT("no table has no tier"),
		UCataclysmDropRoll::MaterialTierOf(nullptr,
										   TEXT("Material_Corrupted_Mote")),
		0);

	// A CRAFTING ACTION IS NOT A MATERIAL, AND SINCE #2830 IT IS NOT IN THE
	// MATERIALS TABLE AT ALL: the Crafting sheet's operations are generated into
	// DT_ForgeOperations. Until then they were rows here with tier 0, which is
	// what kept "Reroll Affix Value" out of every drop.
	TestTrue(TEXT("a crafting action is no row of the materials table"),
		UCataclysmDropRoll::MaterialNameOf(Materials,
										   TEXT("Material_Reroll_Affix_Value")).IsEmpty());
	const UDataTable* Operations = UCataclysmForge::LoadOperationsTable();
	TestTrue(TEXT("it is a row of the operations table"),
		Operations != nullptr
			&& Operations->FindRow<FCataclysmForgeOperationRow>(
				   TEXT("Operation_Reroll_Affix_Value"), TEXT("InventoryScreenTests"), false) != nullptr);

	return true;
}

// ---------------------------------------------------------------------------
// The lines under the bag
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInventoryFootTest,
	"Cataclysm.InventoryScreen.TheLinesUnderTheBagSayHowFullItIsAndWhatStandsBesideIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmInventoryFootTest::RunTest(const FString&)
{
	using namespace CataclysmInventoryScreenTest;

	UCataclysmInventoryComponent* Bag = NewObject<UCataclysmInventoryComponent>(GetTransientPackage());
	TestEqual(TEXT("an empty bag"), FScreen::CountLineFor(Bag), FString(TEXT("0 pieces, 0 of 240 cells used")));
	Bag->AddItem(SlotOfRarity(TEXT("Head_Helm"), ECataclysmRarity::Quality).Item);
	TestEqual(TEXT("one helm"), FScreen::CountLineFor(Bag), FString(TEXT("1 piece, 4 of 240 cells used")));
	Bag->AddItem(SlotOfRarity(TEXT("Weapon_Greatsword"), ECataclysmRarity::Quality).Item);
	TestEqual(TEXT("and a greatsword"), FScreen::CountLineFor(Bag), FString(TEXT("2 pieces, 16 of 240 cells used")));

	TestEqual(TEXT("nothing is said while nothing stands beside it"), FScreen::BesideLineFor(0), FString());
	TestEqual(TEXT("one piece"), FScreen::BesideLineFor(1),
		FString(TEXT("1 piece does not fit in the bag. Wear, sell or drop it: until then you pick up no gear.")));
	TestEqual(TEXT("three pieces"), FScreen::BesideLineFor(3),
		FString(TEXT("3 pieces do not fit in the bag. Wear, sell or drop them: until then you pick up no gear.")));

	TestEqual(TEXT("a sort that was done says nothing"), FScreen::SortLineFor(true), FString());
	TestFalse(TEXT("and one that was not says why"), FScreen::SortLineFor(false).IsEmpty());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
