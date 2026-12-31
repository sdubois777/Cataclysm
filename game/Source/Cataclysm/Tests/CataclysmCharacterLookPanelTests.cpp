// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmFigureStage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Interface/CataclysmCharacterLookPanel.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "Widgets/SWidget.h"

/**
 * The choices of a character's look (`UCataclysmCharacterLookPanel`). The owner, 2026-12-30: "Let's just do the sliders, give them a
 * bunch of different hairstyles to pick from, skin tones, eye color, hair color".
 *
 * WHAT THESE GUARD. Every choice reaches the look and the figure at once, and brings the face or the whole figure into the picture; a
 * slider is not pulled back under the hand; the other sex keeps what can be kept; every hairstyle and every colour is on the panel at
 * the same time, one of each group marked.
 *
 * WHAT THEY DO NOT COVER. Whether it looks right and whether it fits: `Cataclysm.LookShots` takes the pictures. A press is the cell's
 * own `Press`, which a click calls.
 */
namespace CataclysmCharacterLookPanelTest
{
	using Group = ECataclysmLookGroup;

	const Group AllGroups[] = {Group::Sex, Group::Face, Group::Hair, Group::Beard, Group::HairColour, Group::SkinTone, Group::EyeColour};

	/** A panel with its widgets, as the screen has it. Null when it does not initialise. */
	inline UCataclysmCharacterLookPanel* BuiltPanel()
	{
		UCataclysmCharacterLookPanel* Panel = NewObject<UCataclysmCharacterLookPanel>();
		if (!Panel->Initialize())
		{
			return nullptr;
		}
		Panel->BuildTreeIfNeeded();
		return Panel->GetHeightSlider() ? Panel : nullptr;
	}

	inline int32 CountOf(const UCataclysmCharacterLookPanel& Panel, Group Of, bool bOnlyChosen)
	{
		int32 Count = 0;
		for (const UCataclysmLookCell* Cell : Panel.Cells())
		{
			Count += Cell->Group == Of && (!bOnlyChosen || Cell->bDrawnChosen) ? 1 : 0;
		}
		return Count;
	}
}

#define CATACLYSM_LOOK_PANEL_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_LOOK_PANEL_TEST(FCataclysmLookPanelChoicesTest, "Cataclysm.LookPanel.EveryChoiceIsOnTheFigureAtOnceAndInThePicture")
{
	using namespace CataclysmCharacterLookPanelTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmFigureStage* Stage = World->SpawnActor<ACataclysmFigureStage>();
	if (!TestNotNull(TEXT("set-up: a stage"), Stage))
	{
		return false;
	}
	UCataclysmCharacterLookPanel* Panel = NewObject<UCataclysmCharacterLookPanel>();
	FCataclysmCharacterLook Tall;
	Tall.HeightCm = 191;
	Panel->SetLook(Tall);
	Panel->UseStage(Stage);
	TestTrue(TEXT("a stage given to the panel shows the panel's look at once"), Stage->Shown() == Tall);
	TestEqual(TEXT("and the camera is not moved for it"), Stage->NearnessWanted(), 0.0f);

	const TPair<Group, const TCHAR*> Picks[] = {{Group::Face, TEXT("ManC")},	   {Group::Hair, TEXT("M_Mohawk")},
												{Group::Beard, TEXT("LongFull")},  {Group::HairColour, TEXT("Red")},
												{Group::SkinTone, TEXT("Tone7")}, {Group::EyeColour, TEXT("PaleBlue")}};
	for (const TPair<Group, const TCHAR*>& Pick : Picks)
	{
		Stage->ShowTheWholeFigure();
		TestNotEqual(FString::Printf(TEXT("CONTROL: %s is not chosen yet"), Pick.Value), Panel->Chosen(Pick.Key), FName(Pick.Value));
		TestTrue(FString::Printf(TEXT("%s can be chosen"), Pick.Value), Panel->Choose(Pick.Key, FName(Pick.Value)));
		TestEqual(FString::Printf(TEXT("%s is chosen"), Pick.Value), Panel->Chosen(Pick.Key), FName(Pick.Value));
		TestTrue(FString::Printf(TEXT("%s: the figure wears it at once"), Pick.Value), Stage->Shown() == Panel->GetLook());
		TestEqual(FString::Printf(TEXT("%s brings the face near"), Pick.Value), Stage->NearnessWanted(), 1.0f);
	}
	TestEqual(TEXT("the height was left alone by all of them"), Panel->GetLook().HeightCm, 191);

	Panel->SetHeightCm(170);
	TestEqual(TEXT("the height is on the figure"), Stage->GetFigure()->GetRelativeScale3D().X, 170.0 / CataclysmCharacterLook::FigureHeightCm, 1.0e-4);
	TestEqual(TEXT("and the whole figure is asked into the picture"), Stage->NearnessWanted(), 0.0f);
	Stage->ShowTheFace();
	Panel->SetWeight(0.75f);
	TestEqual(TEXT("the weight is taken"), Stage->Shown().Weight, 0.75f, 1.0e-5f);
	TestEqual(TEXT("and shows the whole figure"), Stage->NearnessWanted(), 0.0f);
	Stage->ShowTheFace();
	Panel->SetMuscle(-0.5f);
	TestEqual(TEXT("the muscle is taken"), Stage->Shown().Muscle, -0.5f, 1.0e-5f);
	TestEqual(TEXT("and shows the whole figure"), Stage->NearnessWanted(), 0.0f);

	Panel->SetHeightCm(400);
	TestEqual(TEXT("a height beyond the limit is the limit"), Panel->GetLook().HeightCm, CataclysmCharacterLook::MostHeightCmMan);
	const FCataclysmCharacterLook Before = Panel->GetLook();
	TestFalse(TEXT("a name nobody knows is not chosen"), Panel->Choose(Group::Hair, FName(TEXT("Wig"))));
	TestFalse(TEXT("nor a woman's face for a man"), Panel->Choose(Group::Face, FName(TEXT("WomanA"))));
	TestTrue(TEXT("and nothing has changed"), Panel->GetLook() == Before);
	return true;
}

CATACLYSM_LOOK_PANEL_TEST(FCataclysmLookPanelSexTest, "Cataclysm.LookPanel.TheOtherSexKeepsWhatCanBeKeptAndTheBeardComesBack")
{
	using namespace CataclysmCharacterLookPanelTest;

	UCataclysmCharacterLookPanel* Panel = BuiltPanel();
	if (!TestNotNull(TEXT("set-up: a built panel"), Panel))
	{
		return false;
	}
	const FName Man(TEXT("Man"));
	const FName Woman(TEXT("Woman"));
	TestTrue(TEXT("CONTROL: a man has beards to choose from"), Panel->BeardsAreShown());
	TestTrue(TEXT("a goatee"), Panel->Choose(Group::Beard, FName(TEXT("Goatee"))));
	TestTrue(TEXT("the second face"), Panel->Choose(Group::Face, FName(TEXT("ManB"))));
	Panel->SetWeight(0.5f);

	TestTrue(TEXT("made a woman"), Panel->Choose(Group::Sex, Woman));
	TestEqual(TEXT("she has the second face of a woman"), Panel->GetLook().Face, FName(TEXT("WomanB")));
	TestEqual(TEXT("no beard"), Panel->GetLook().Beard, FName(NAME_None));
	TestFalse(TEXT("and none to choose from"), Panel->BeardsAreShown());
	TestFalse(TEXT("nor can one be chosen"), Panel->Choose(Group::Beard, FName(TEXT("Goatee"))));
	TestEqual(TEXT("the hair a new woman begins with, since the man had the one a new man begins with"), Panel->GetLook().Hair,
			  CataclysmCharacterLook::DefaultHair(true));
	TestEqual(TEXT("her weight is his"), Panel->GetLook().Weight, 0.5f, 1.0e-5f);
	TestEqual(TEXT("the height slider ends where a woman's does"), Panel->GetHeightSlider()->GetMaxValue(),
			  static_cast<float>(CataclysmCharacterLook::MostHeightCmWoman));
	TestEqual(TEXT("and says her height"), FMath::RoundToInt(Panel->GetHeightSlider()->GetValue()), Panel->GetLook().HeightCm);
	const UCataclysmLookCell* SecondFace = Panel->CellOf(Group::Face, FName(TEXT("WomanB")));
	TestTrue(TEXT("the second of the face buttons is marked, and is hers"), SecondFace && SecondFace->bDrawnChosen);
	TestNull(TEXT("no button is a man's face"), Panel->CellOf(Group::Face, FName(TEXT("ManB"))));
	// SHE HAS THIRTEEN FACES AND HE SIXTEEN: the three buttons she has no face for are hidden, and are his again when he is back.
	TestEqual(TEXT("thirteen face buttons for her"), CountOf(*Panel, Group::Face, false), CataclysmCharacterLook::Faces(true).Num());
	TestEqual(TEXT("one of them marked"), CountOf(*Panel, Group::Face, true), 1);
	if (UCataclysmLookCell* Last = Panel->CellOf(Group::Face, FName(CataclysmCharacterLook::Faces(true).Last().Name)); TestNotNull(TEXT("her last face's button"), Last))
	{
		TestTrue(TEXT("it stands in sight"), Last->Room && Last->Room->GetVisibility() == ESlateVisibility::Visible);
		TestEqual(TEXT("it says its number under the cursor"), Last->GetToolTipText().ToString(), FString(TEXT("Face 13")));
		Last->Press();
		TestEqual(TEXT("pressed, it is her face"), Panel->GetLook().Face, FName(CataclysmCharacterLook::Faces(true).Last().Name));
		TestEqual(TEXT("and its number stands at the heading"), Panel->ChosenWord(Group::Face), FString(TEXT("13")));
		Panel->Choose(Group::Face, FName(TEXT("WomanB")));
	}

	TestTrue(TEXT("hair of her own choosing"), Panel->Choose(Group::Hair, FName(TEXT("L_Straight"))));
	TestTrue(TEXT("made a man again"), Panel->Choose(Group::Sex, Man));
	TestEqual(TEXT("his goatee is back"), Panel->GetLook().Beard, FName(TEXT("Goatee")));
	TestEqual(TEXT("and the hair that was chosen is kept"), Panel->GetLook().Hair, FName(TEXT("L_Straight")));
	TestTrue(TEXT("with beards to choose from"), Panel->BeardsAreShown());
	TestEqual(TEXT("and all sixteen face buttons of a man"), CountOf(*Panel, Group::Face, false), CataclysmCharacterLook::Faces(false).Num());

	UCataclysmCharacterLookPanel* Hers = NewObject<UCataclysmCharacterLookPanel>();
	TestTrue(TEXT("set-up: a second panel"), Hers->Initialize());
	Hers->SetLook(FCataclysmCharacterLook::DefaultFor(true));
	Hers->BuildTreeIfNeeded();
	TestEqual(TEXT("a panel that opens with a woman has the beards' buttons all the same"), CountOf(*Hers, Group::Beard, false),
			  CataclysmCharacterLook::Beards().Num());
	TestFalse(TEXT("hidden"), Hers->BeardsAreShown());
	TestTrue(TEXT("and is still hers"), Hers->GetLook() == FCataclysmCharacterLook::DefaultFor(true));
	return true;
}

CATACLYSM_LOOK_PANEL_TEST(FCataclysmLookPanelThereAndBackTest, "Cataclysm.LookPanel.TheOtherSexAndBackAgainChangesNothing")
{
	const FName Man(CataclysmCharacterLook::Man);
	const FName Woman(CataclysmCharacterLook::Woman);
	UCataclysmCharacterLookPanel* Panel = NewObject<UCataclysmCharacterLookPanel>();
	int32 Tried = 0;
	bool bCutOnTheWay = false;
	for (const bool bWoman : {false, true})
	{
		for (int32 Height = CataclysmCharacterLook::LeastHeightCm(bWoman); Height <= CataclysmCharacterLook::MostHeightCm(bWoman); ++Height)
		{
			// THE OTHER SEX'S USUAL HAIR, which the way back would take for a hairstyle nobody chose.
			for (const FName Hair : {CataclysmCharacterLook::DefaultHair(bWoman), CataclysmCharacterLook::DefaultHair(!bWoman)})
			{
				FCataclysmCharacterLook Begun = FCataclysmCharacterLook::DefaultFor(bWoman);
				Begun.HeightCm = Height;
				Begun.Hair = Hair;
				Panel->SetLook(Begun);
				Panel->Choose(ECataclysmLookGroup::Sex, bWoman ? Man : Woman);
				bCutOnTheWay |= Panel->GetLook().HeightCm == CataclysmCharacterLook::LeastHeightCm(!bWoman)
					|| Panel->GetLook().HeightCm == CataclysmCharacterLook::MostHeightCm(!bWoman);
				Panel->Choose(ECataclysmLookGroup::Sex, bWoman ? Woman : Man);
				if (!(Panel->GetLook() == Begun))
				{
					AddError(FString::Printf(TEXT("a %s of %d cm with %s comes back with %d cm and %s"), bWoman ? TEXT("woman") : TEXT("man"),
											 Height, *Hair.ToString(), Panel->GetLook().HeightCm, *Panel->GetLook().Hair.ToString()));
				}
				++Tried;
			}
		}
	}
	TestTrue(FString::Printf(TEXT("CONTROL: looks were tried (%d)"), Tried), Tried > 40);
	TestTrue(TEXT("CONTROL: some of them stood at the end of the other sex's slider"), bCutOnTheWay);

	// WHAT IS CHANGED IN BETWEEN IS KEPT.
	Panel->SetLook(FCataclysmCharacterLook());
	Panel->Choose(ECataclysmLookGroup::Sex, Woman);
	Panel->SetHeightCm(170);
	Panel->Choose(ECataclysmLookGroup::Hair, FName(TEXT("L_Straight")));
	const int32 Taller = 170 - CataclysmCharacterLook::DefaultHeightCm(true) + CataclysmCharacterLook::DefaultHeightCm(false);
	Panel->Choose(ECataclysmLookGroup::Sex, Man);
	TestEqual(TEXT("a height chosen for her is carried over to him"), Panel->GetLook().HeightCm, Taller);
	TestEqual(TEXT("and so is her hair"), Panel->GetLook().Hair, FName(TEXT("L_Straight")));
	return true;
}

CATACLYSM_LOOK_PANEL_TEST(FCataclysmLookPanelInSightTest, "Cataclysm.LookPanel.EverythingIsOnThePanelAtOnceAndOneOfEachIsMarked")
{
	using namespace CataclysmCharacterLookPanelTest;

	UCataclysmCharacterLookPanel* Panel = BuiltPanel();
	if (!TestNotNull(TEXT("set-up: a built panel"), Panel))
	{
		return false;
	}
	FString Report;
	for (const Group Of : AllGroups)
	{
		const int32 Made = CountOf(*Panel, Of, false);
		Report += FString::Printf(TEXT("%d "), Made);
		TestEqual(FString::Printf(TEXT("group %d: a button for everything it offers"), static_cast<int32>(Of)), Made, Panel->Offered(Of).Num());
		TestEqual(FString::Printf(TEXT("group %d: one of them marked"), static_cast<int32>(Of)), CountOf(*Panel, Of, true), 1);
	}
	AddInfo(FString::Printf(TEXT("LOOK PANEL: sex, face, hair, beard, hair color, skin, eyes: %s"), *Report));
	// WHAT THE OWNER WAS TOLD: 12 hair colors, 8 skin tones, 8 eye colors, every face of Epic's (16 men), 7 beards or none.
	TestEqual(TEXT("12 hair colors"), CountOf(*Panel, Group::HairColour, false), 12);
	TestEqual(TEXT("8 skin tones"), CountOf(*Panel, Group::SkinTone, false), 8);
	TestEqual(TEXT("8 eye colors"), CountOf(*Panel, Group::EyeColour, false), 8);
	TestEqual(TEXT("16 faces of a man"), CountOf(*Panel, Group::Face, false), 16);
	TestEqual(TEXT("a face's picture lies beside the hairstyles'"), UCataclysmCharacterLookPanel::PictureOf(Group::Face, FName(TEXT("ManD"))),
			  FString(TEXT("/Game/PlayerBodies/Pictures/T_Face_ManD")));
	TestEqual(TEXT("7 beards, or none"), CountOf(*Panel, Group::Beard, false), 8);
	TestTrue(TEXT("20 hairstyles at the least, or none"), CountOf(*Panel, Group::Hair, false) >= 21);

	for (UCataclysmLookCell* Cell : Panel->Cells())
	{
		const bool bSaysItself = (Cell->Words && !Cell->Words->GetText().IsEmpty()) || !Cell->GetToolTipText().IsEmpty();
		TestTrue(FString::Printf(TEXT("%s says what it is, on it or under the cursor"), *Cell->Choice.ToString()), bSaysItself);
	}

	// A PRESS CHOOSES, and the mark moves.
	UCataclysmLookCell* Mohawk = Panel->CellOf(Group::Hair, FName(TEXT("M_Mohawk")));
	if (!TestNotNull(TEXT("the mohawk's button"), Mohawk))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: it is not marked"), Mohawk->bDrawnChosen);
	Mohawk->Press();
	TestEqual(TEXT("pressed, it is chosen"), Panel->GetLook().Hair, FName(TEXT("M_Mohawk")));
	TestTrue(TEXT("and marked"), Mohawk->bDrawnChosen);
	TestEqual(TEXT("alone"), CountOf(*Panel, Group::Hair, true), 1);
	TestEqual(TEXT("and its plain word stands at the heading"), Panel->ChosenWord(Group::Hair), FString(TEXT("Mohawk")));
	return true;
}

CATACLYSM_LOOK_PANEL_TEST(FCataclysmLookPanelSlidersTest, "Cataclysm.LookPanel.ASliderChangesTheFigureWhileItIsDraggedAndStaysUnderTheHand")
{
	using namespace CataclysmCharacterLookPanelTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmFigureStage* Stage = World->SpawnActor<ACataclysmFigureStage>();
	UCataclysmCharacterLookPanel* Panel = BuiltPanel();
	if (!TestNotNull(TEXT("set-up: a stage"), Stage) || !TestNotNull(TEXT("set-up: a built panel"), Panel))
	{
		return false;
	}
	Panel->UseStage(Stage);

	// `USlider::SetValue` CALLS WHAT A DRAG CALLS.
	for (const float At : {181.3f, 184.6f, 189.9f})
	{
		Panel->GetHeightSlider()->SetValue(At);
		TestEqual(FString::Printf(TEXT("dragged to %.1f, the figure has that height in whole centimetres"), At), Stage->Shown().HeightCm,
				  FMath::RoundToInt(At));
		TestEqual(FString::Printf(TEXT("and the slider is still at %.1f"), At), Panel->GetHeightSlider()->GetValue(), At, 1.0e-3f);
	}
	Panel->GetWeightSlider()->SetValue(-0.37f);
	TestEqual(TEXT("the weight's slider is on the figure"), Stage->Shown().Weight, -0.37f, 1.0e-5f);
	TestEqual(TEXT("and stays"), Panel->GetWeightSlider()->GetValue(), -0.37f, 1.0e-5f);
	Panel->GetMuscleSlider()->SetValue(0.9f);
	TestEqual(TEXT("the muscle's too"), Stage->Shown().Muscle, 0.9f, 1.0e-5f);
	TestEqual(TEXT("and the weight was left alone"), Stage->Shown().Weight, -0.37f, 1.0e-5f);

	// THE OTHER WAY: a look given to the panel sets its sliders, and that is no choice of the player's.
	FCataclysmCharacterLook Given = FCataclysmCharacterLook::DefaultFor(true);
	Given.HeightCm = 162;
	Given.Muscle = -1.0f;
	Stage->ShowTheFace();
	Panel->SetLook(Given);
	TestTrue(TEXT("a given look is kept as it was given"), Panel->GetLook() == Given);
	TestEqual(TEXT("the height's slider says it"), Panel->GetHeightSlider()->GetValue(), 162.0f, 1.0e-3f);
	TestEqual(TEXT("the muscle's too"), Panel->GetMuscleSlider()->GetValue(), -1.0f, 1.0e-5f);
	TestEqual(TEXT("and the camera stays where it was"), Stage->NearnessWanted(), 1.0f);
	return true;
}

CATACLYSM_LOOK_PANEL_TEST(FCataclysmLookPanelFitsTest, "Cataclysm.LookPanel.EverythingFitsAScreen1080HighWithoutShrinking")
{
	using namespace CataclysmCharacterLookPanelTest;

	UCataclysmCharacterLookPanel* Panel = BuiltPanel();
	if (!TestNotNull(TEXT("set-up: a built panel"), Panel))
	{
		return false;
	}
	// A MAN'S PANEL IS THE HIGHER ONE: he has the beards. The holder keeps 28 units free above and below.
	const TSharedRef<SWidget> Slate = Panel->TakeWidget();
	Slate->SlatePrepass(1.0f);
	const FVector2D Size(Slate->GetDesiredSize());
	AddInfo(FString::Printf(TEXT("LOOK PANEL SIZE: %.0f by %.0f units"), Size.X, Size.Y));
	TestEqual(TEXT("it is as wide as it says"), static_cast<float>(Size.X), UCataclysmCharacterLookPanel::Width, 0.5f);
	TestTrue(TEXT("CONTROL: it was measured with its choices in it"), Size.Y > 500.0);
	TestTrue(TEXT("and no higher than the room between the margins of a screen 1080 high"), Size.Y <= 1080.0 - 2.0 * 28.0);
	return true;
}

#undef CATACLYSM_LOOK_PANEL_TEST

#endif // WITH_AUTOMATION_TESTS
