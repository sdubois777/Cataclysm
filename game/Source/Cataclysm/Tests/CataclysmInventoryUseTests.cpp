// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Character/CataclysmComparisonStandIn.h"
#include "Character/CataclysmFigureStage.h"
#include "Components/RectLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Interface/CataclysmInventoryScreen.h"
#include "Interface/CataclysmInventoryWidget.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmMerchant.h"
#include "Items/CataclysmWearing.h"
#include "Tests/CataclysmKeyedPlayer.h"
#include "Tests/CataclysmTestBag.h"

/**
 * THE INVENTORY AS A PLAYER USES IT, 2026-12-31: a piece let go of on the panel and beside it, what is said while pieces stand beside
 * the bag, and what an open screen leaves behind.
 */
namespace CataclysmInventoryUseTest
{
	template <typename T>
	int32 HowMany(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<T> It(World); It; ++It)
		{
			Count += IsValid(*It) ? 1 : 0;
		}
		return Count;
	}
}

#define CATACLYSM_INVENTORY_USE_TEST(TClass, Name)                                                                                      \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TClass, Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)          \
	bool TClass::RunTest(const FString& Parameters)

/** NOT ASKED: where the panel is. A test world has no viewport, so `SetCursorOverInterfaceForTest` stands in for it. */
CATACLYSM_INVENTORY_USE_TEST(FCataclysmInventoryUseDropsBesideThePanel, "Cataclysm.InventoryUse.APieceFallsBesideThePanelAndNotOnIt")
{
	using namespace CataclysmInventoryUseTest;
	for (const bool bPaused : {false, true})
	{
		const FString What = bPaused ? TEXT("paused: ") : TEXT("running: ");
		const CataclysmKeyedPlayer::FKeyedPlayer Keys(bPaused ? TEXT("game=/Script/Cataclysm.CataclysmDungeonGameMode")
															  : TEXT("game=/Script/Engine.GameModeBase"));
		UCataclysmInventoryComponent* const Bag = Keys.Player ? Keys.Player->GetInventory() : nullptr;
		if (!TestTrue(*(What + TEXT("set-up: a player with keys and a bag, ") + Keys.Describe()), Keys.IsUsable() && Bag))
		{
			return false;
		}
		const auto Click = [&Keys]
		{
			Keys.Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Pressed, 1.0f));
			Keys.Frames(1);
			Keys.Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Released, 0.0f));
			Keys.Frames(1);
		};
		Keys.Controller->SetInventoryOpenForTest(true);
		Keys.Controller->ApplyThePause();
		TestEqual(*(What + TEXT("set-up: the game stands still in a dungeon only")), Keys.World->IsPaused(), bPaused);
		const int32 Piece = Bag->AddItem(CataclysmTestBag::PieceOf(TEXT("Head_Helm")));

		// CONTROL: with nothing on the cursor a press beside the panel is not the inventory's.
		Click();
		TestEqual(*(What + TEXT("CONTROL: nothing held, the press is the world's")), Keys.Controller->InventoryLeftPressesSeen(), 0);

		TestEqual(*(What + TEXT("set-up: the helm is lifted")), UCataclysmWearing::PickUpCarried(Bag, Piece), ECataclysmWearResult::PickedUp);
		Click();
		TestEqual(*(What + TEXT("with a piece on the cursor it is the inventory's")), Keys.Controller->InventoryLeftPressesSeen(), 1);

		// ON THE PANEL, where the press hits no cell and no slot.
		const int32 LayThere = HowMany<ACataclysmDroppedItem>(Keys.World);
		Keys.Controller->SetCursorOverInterfaceForTest(true);
		TestEqual(*(What + TEXT("on the panel it does not fall")), Keys.Controller->LetGoOfThePiece(*Keys.Player),
				  ECataclysmWearResult::DoesNotFitThere);
		TestTrue(*(What + TEXT("it is still in the bag and on the cursor")), Bag->ItemAt(Piece) && Bag->HeldSlot() == Piece);
		TestEqual(*(What + TEXT("and not on the floor")), HowMany<ACataclysmDroppedItem>(Keys.World), LayThere);

		// AND BESIDE IT.
		Keys.Controller->SetCursorOverInterfaceForTest(false);
		TestEqual(*(What + TEXT("beside the panel it falls")), Keys.Controller->LetGoOfThePiece(*Keys.Player), ECataclysmWearResult::Dropped);
		TestTrue(*(What + TEXT("it is in the bag no more")), Bag->ItemAt(Piece) == nullptr && !Bag->IsHolding());
		TestEqual(*(What + TEXT("and once on the floor")), HowMany<ACataclysmDroppedItem>(Keys.World), LayThere + 1);
	}
	TestEqual(TEXT("the screen says why it did not fall"), UCataclysmInventoryScreen::PressLineFor(ECataclysmWearResult::DoesNotFitThere),
			  FString(TEXT("It does not fit there.")));
	return true;
}

CATACLYSM_INVENTORY_USE_TEST(FCataclysmInventoryUseSaysWhatToDoFirst, "Cataclysm.InventoryUse.WithAPieceBesideTheBagItSaysToPutThatAwayFirst")
{
	UCataclysmInventoryComponent* const Bag = NewObject<UCataclysmInventoryComponent>();
	const FString First = TEXT("Put away what lies beside the bag first.");
	CataclysmTestBag::Fill(*Bag);
	TestEqual(TEXT("CONTROL: a full bag names the piece"), UCataclysmWearing::NoRoomLine(TEXT("Greatsword"), Bag),
			  FString(TEXT("No room in the bag for Greatsword.")));

	// AS AN OLD SAVE COMES IN: one piece more than there is room for.
	TArray<FCataclysmCarriedSlot> Saved = Bag->GetSlots();
	FCataclysmCarriedSlot& More = Saved.AddDefaulted_GetRef();
	More.Item = CataclysmTestBag::PieceOf(TEXT("Weapon_Greatsword"));
	More.Quantity = 1;
	Bag->RestoreSlots(Saved);
	TestEqual(TEXT("set-up: one piece stands beside the bag"), Bag->NumBeside(), 1);
	TestEqual(TEXT("a pick-up says what to do first"), UCataclysmWearing::NoRoomLine(TEXT("Greatsword"), Bag), First);
	TestEqual(TEXT("and so does the merchant"), UCataclysmMerchant::NoRoomRefusal(CataclysmTestBag::Pebble(), Bag), First);
	return true;
}

/** NOT ASKED: whether memory comes back. That a figure is made at each opening is the control. */
CATACLYSM_INVENTORY_USE_TEST(FCataclysmInventoryUseLeavesNothingBehind, "Cataclysm.InventoryUse.FiftyOpeningsLeaveNoFigureAndNoStandIn")
{
	using namespace CataclysmInventoryUseTest;
	const CataclysmKeyedPlayer::FKeyedPlayer Keys;
	if (!TestTrue(*(FString(TEXT("set-up: a player ")) + Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	int32 Figures = 0;
	int32 StandIns = 0;
	for (int32 Opening = 0; Opening < 50; ++Opening)
	{
		UCataclysmInventoryWidget* const Screen =
			CreateWidget<UCataclysmInventoryWidget>(Keys.Controller, UCataclysmInventoryWidget::StaticClass());
		if (!TestNotNull(TEXT("set-up: the screen"), Screen))
		{
			return false;
		}
		// CLOSED AT THE END OF EACH ROUND, as the game closes it: the last hold on what is drawn goes, and the screen is told.
		const TSharedRef<SWidget> Drawn = Screen->TakeWidget();
		Screen->StandInForComparing();
		Figures += HowMany<ACataclysmFigureStage>(Keys.World);
		StandIns += HowMany<ACataclysmComparisonStandIn>(Keys.World);
	}
	TestEqual(TEXT("CONTROL: each opening has one figure and never two"), Figures, 50);
	TestEqual(TEXT("CONTROL: and one stand-in"), StandIns, 50);
	TestEqual(TEXT("no figure is left"), HowMany<ACataclysmFigureStage>(Keys.World), 0);
	TestEqual(TEXT("and no stand-in"), HowMany<ACataclysmComparisonStandIn>(Keys.World), 0);
	return true;
}

/** ASKED OF THE REGISTERED COMPONENT, since registering it is what takes the flags back. NOT ASKED: how bright the lamps make it. */
CATACLYSM_INVENTORY_USE_TEST(FCataclysmInventoryUseFigureIsLitByItsLampsAlone, "Cataclysm.InventoryUse.TheFiguresPictureHasNoSunSkyOrFogOfTheLevel")
{
	const CataclysmKeyedPlayer::FKeyedPlayer Keys;
	if (!TestTrue(*(FString(TEXT("set-up: a player ")) + Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	UCataclysmInventoryWidget* const Screen =
		CreateWidget<UCataclysmInventoryWidget>(Keys.Controller, UCataclysmInventoryWidget::StaticClass());
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	const TSharedRef<SWidget> Drawn = Screen->TakeWidget();
	int32 Pictures = 0;
	for (TActorIterator<ACataclysmFigureStage> It(Keys.World); It; ++It)
	{
		const USceneCaptureComponent2D* const Capture = It->FindComponentByClass<USceneCaptureComponent2D>();
		if (!TestTrue(TEXT("set-up: the figure's picture is registered"), Capture && Capture->IsRegistered()))
		{
			return false;
		}
		++Pictures;
		TestFalse(TEXT("**the level's sun does not light it**"), Capture->ShowFlags.DirectionalLights != 0);
		TestFalse(TEXT("**nor does the light of its sky**"), Capture->ShowFlags.SkyLighting != 0);
		TestFalse(TEXT("**its sky is not behind the figure**"), Capture->ShowFlags.Atmosphere != 0);
		TestFalse(TEXT("**nor its fog**"), Capture->ShowFlags.Fog != 0 || Capture->ShowFlags.VolumetricFog != 0);
		TestTrue(TEXT("CONTROL: the lamps of the stage light it"), Capture->ShowFlags.PointLights != 0 && Capture->ShowFlags.SpotLights != 0);
		// THE SCREEN'S BRIGHTNESS CURVE IS LAID ON ONCE, by the interface, as on every picture that holds light: neither the picture's
		// format nor the colour step before it does. AND THAT STEP WRITES NO NOISE, which it does into a picture of 8 bits.
		TestTrue(TEXT("**the picture holds light, unrounded**"), Capture->TextureTarget && Capture->TextureTarget->GetFormat() == PF_FloatRGBA);
		TestFalse(TEXT("its format lays no brightness curve on"), Capture->TextureTarget && Capture->TextureTarget->IsSRGB());
		TestEqual(TEXT("**nor does the step before it**"), Capture->TextureTarget ? Capture->TextureTarget->GetDisplayGamma() : 0.0f, 1.0f);
		TestTrue(TEXT("which draws the finished colours as light"), Capture->CaptureSource == ESceneCaptureSource::SCS_FinalToneCurveHDR);
		TestTrue(TEXT("and the panels for metal shine in it"), Capture->ShowFlags.RectLights != 0);
	}
	TestEqual(TEXT("set-up: one figure"), Pictures, 1);
	return true;
}

/**
 * POLISHED STEEL HAS SOMETHING BRIGHT TO SHOW FROM THE BOOTS TO THE HELMET. A plate shows what stands where the view goes on from it and
 * nothing else: with one panel before the chest, greaves and boots of the finest quality were nearly black in the bag (2027-01-02). So for
 * upright faces at five heights, turned up to 45 degrees to each side, the view from the picture's own camera is followed on, and a panel
 * that shines this way must stand there.
 */
CATACLYSM_INVENTORY_USE_TEST(FCataclysmInventoryUseSteelHasSomethingToShow, "Cataclysm.InventoryUse.PolishedSteelHasSomethingBrightToShowFromTheBootsToTheHelmet")
{
	const CataclysmKeyedPlayer::FKeyedPlayer Keys;
	if (!TestTrue(*(FString(TEXT("set-up: a player ")) + Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	UCataclysmInventoryWidget* const Screen =
		CreateWidget<UCataclysmInventoryWidget>(Keys.Controller, UCataclysmInventoryWidget::StaticClass());
	if (!TestNotNull(TEXT("set-up: the screen"), Screen))
	{
		return false;
	}
	const TSharedRef<SWidget> Drawn = Screen->TakeWidget();
	int32 Faces = 0;
	for (TActorIterator<ACataclysmFigureStage> It(Keys.World); It; ++It)
	{
		const USceneCaptureComponent2D* const Capture = It->FindComponentByClass<USceneCaptureComponent2D>();
		if (!TestNotNull(TEXT("set-up: the figure's picture"), Capture))
		{
			return false;
		}
		const FTransform Stage = It->GetActorTransform();
		TArray<URectLightComponent*> Panels;
		It->GetComponents(Panels);
		for (const double Height : {20.0, 60.0, 100.0, 140.0, 180.0})
		{
			for (const double Turned : {-45.0, -25.0, 0.0, 25.0, 45.0})
			{
				const FVector Out = Stage.TransformVectorNoScale(FRotator(0.0, Turned, 0.0).Vector());
				const FVector On = Stage.TransformPosition(FVector(0.0, 0.0, Height)) + Out * 15.0;
				const FVector Goes = FMath::GetReflectionVector((On - Capture->GetComponentLocation()).GetSafeNormal(), Out);
				const bool bSeen = Panels.ContainsByPredicate([&On, &Goes](const URectLightComponent* Panel)
				{
					const FTransform At = Panel->GetComponentTransform();
					const double Against = FVector::DotProduct(Goes, At.GetUnitAxis(EAxis::X));
					const double Far = FVector::DotProduct(At.GetLocation() - On, At.GetUnitAxis(EAxis::X)) / (Against == 0.0 ? 1.0 : Against);
					const FVector Meets = At.InverseTransformPositionNoScale(On + Goes * Far);
					return Panel->IsRegistered() && Panel->Intensity > 0.0f && Against < 0.0 && Far > 0.0 && Far < Panel->AttenuationRadius
						&& FMath::Abs(Meets.Y) <= Panel->SourceWidth / 2.0f && FMath::Abs(Meets.Z) <= Panel->SourceHeight / 2.0f;
				});
				TestTrue(FString::Printf(TEXT("**a plate %.0f cm up, turned %.0f degrees, shows a panel**"), Height, Turned), bSeen);
				++Faces;
			}
		}
	}
	TestEqual(TEXT("set-up: one figure's 25 faces"), Faces, 25);
	return true;
}

#undef CATACLYSM_INVENTORY_USE_TEST

#endif // WITH_AUTOMATION_TESTS
