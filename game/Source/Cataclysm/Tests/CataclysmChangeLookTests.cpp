// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Character/CataclysmCharacterLook.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "Interface/CataclysmChangeLookWidget.h"
#include "Interface/CataclysmCharacterLookPanel.h"
#include "Interface/CataclysmCharacterSelectWidget.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmNewCharacterWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Guid.h"
#include "Misc/ScopeExit.h"
#include "Save/CataclysmSaveLoad.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestWorld.h"
#include "Widgets/SWidget.h"

/**
 * Changing the look of a character that exists, from the list of characters. The decision of 2026-12-30, its fourth judgement.
 *
 * WHAT THESE GUARD. Nothing of a character's record changes but its look, not its place in the list either; a record that cannot be
 * read is left as it is and offers no button; Back changes nothing. And the three screens of the front end fit a screen 1080 high.
 *
 * EVERY SAVE HERE IS THIS TEST'S OWN, under an identifier made for it, and is deleted as the test ends.
 */
namespace CataclysmChangeLookTest
{
	constexpr int32 UserIndex = UCataclysmSaveWriter::UserIndex;

	/** The committed example character, every field of which holds something, written under a new identifier. Invalid when it could not be. */
	inline FGuid WriteACharacter(FAutomationTestBase& Test)
	{
		FString Json;
		FString Why;
		if (!CataclysmSaveFixtures::Read(TEXT("Character_v19.json"), Json, Why))
		{
			Test.AddError(Why);
			return FGuid();
		}
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::SlotIsEmpty;
		UCataclysmCharacterSave* Record = Cast<UCataclysmCharacterSave>(FCataclysmSaveStorage::FromJson(
			Json, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Why));
		if (!Record)
		{
			Test.AddError(FString::Printf(TEXT("set-up: the example character could not be read: %s"), *Why));
			return FGuid();
		}
		const FGuid Id = FGuid::NewGuid();
		Record->CharacterId = Id;
		if (!FCataclysmSaveStorage::WriteToSlot(Record, UCataclysmSavePartition::CharacterSlotName(Id), UserIndex, Why))
		{
			Test.AddError(FString::Printf(TEXT("set-up: the example character could not be written: %s"), *Why));
			return FGuid();
		}
		return Id;
	}

	inline FString TextOf(const FGuid& Id)
	{
		FString Json;
		FString SlotRead;
		FString Message;
		FCataclysmSaveStorage::ReadRecordText(UCataclysmSavePartition::CharacterSlotName(Id), UserIndex, Json, SlotRead, Message);
		return Json;
	}

	inline void Forget(const FGuid& Id)
	{
		FCataclysmSaveStorage::DeleteSlot(UCataclysmSavePartition::CharacterSlotName(Id), UserIndex);
	}

	/** A look that differs from the example character's in every one of its ten values. */
	inline FCataclysmCharacterLook Another()
	{
		FCataclysmCharacterLook Look;
		Look.HeightCm = 193;
		Look.Weight = -0.75f;
		Look.Muscle = 1.0f;
		Look.Face = TEXT("ManC");
		Look.Hair = TEXT("M_Mohawk");
		Look.HairColour = TEXT("White");
		Look.Beard = TEXT("LongFull");
		Look.SkinTone = TEXT("Tone8");
		Look.EyeColour = TEXT("PaleBlue");
		return Look;
	}
}

#define CATACLYSM_CHANGE_LOOK_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_CHANGE_LOOK_TEST(FCataclysmChangeLookNothingElseTest, "Cataclysm.ChangeLook.NothingOfTheCharacterChangesButItsLook")
{
	using namespace CataclysmChangeLookTest;

	const FGuid Id = WriteACharacter(*this);
	if (!Id.IsValid())
	{
		return false;
	}
	ON_SCOPE_EXIT { Forget(Id); };
	const FString Before = TextOf(Id);
	FString Why;
	FCataclysmCharacterLook Was;
	TestTrue(TEXT("the look is read from the record"), FCataclysmSaveLoad::LookOf(Id, UserIndex, Was, Why));
	TestEqual(TEXT("CONTROL: it is the example's"), Was.Face, FName(TEXT("WomanB")));

	const FCataclysmCharacterLook New = Another();
	TestTrue(FString::Printf(TEXT("the look is changed %s"), *Why), FCataclysmSaveLoad::ChangeLook(Id, New, UserIndex, Why));
	FCataclysmCharacterLook Now;
	TestTrue(TEXT("and read again"), FCataclysmSaveLoad::LookOf(Id, UserIndex, Now, Why));
	TestTrue(TEXT("it is the new one, all ten values"), Now == New);

	const FString After = TextOf(Id);
	const TSharedPtr<FJsonObject> Left = CataclysmSaveFixtures::Parse(Before);
	const TSharedPtr<FJsonObject> Right = CataclysmSaveFixtures::Parse(After);
	if (!TestTrue(TEXT("both records are readable text"), Left.IsValid() && Right.IsValid()))
	{
		return false;
	}
	FString Where;
	TestFalse(TEXT("CONTROL: the comparison sees the changed look"), CataclysmSaveFixtures::SameObject(Left, Right, Where));
	TestTrue(FString::Printf(TEXT("CONTROL: and sees it there (%s)"), *Where), Where.Contains(TEXT("Look")));
	const int32 Fields = Left->Values.Num();
	Left->RemoveField(TEXT("Look"));
	Right->RemoveField(TEXT("Look"));
	TestEqual(TEXT("CONTROL: one field was taken out of the comparison"), Left->Values.Num(), Fields - 1);
	const bool bSame = CataclysmSaveFixtures::SameObject(Left, Right, Where);
	TestTrue(FString::Printf(TEXT("every other field is as it was%s%s"), bSame ? TEXT("") : TEXT(": "), bSame ? TEXT("") : *Where), bSame);
	AddInfo(FString::Printf(TEXT("CHANGE LOOK: %d fields of the record compared, the look left out"), Left->Values.Num()));

	// AND BACK AGAIN: the record is then the same text to the letter.
	TestTrue(TEXT("changed back"), FCataclysmSaveLoad::ChangeLook(Id, Was, UserIndex, Why));
	TestTrue(TEXT("the record is the same text to the letter"), TextOf(Id).Equals(Before, ESearchCase::CaseSensitive));
	return true;
}

CATACLYSM_CHANGE_LOOK_TEST(FCataclysmChangeLookPreviousCopyTest, "Cataclysm.ChangeLook.AnOlderCopyIsNeverWrittenOverTheCharacter")
{
	using namespace CataclysmChangeLookTest;

	const FGuid Id = WriteACharacter(*this);
	if (!Id.IsValid())
	{
		return false;
	}
	ON_SCOPE_EXIT { Forget(Id); };
	const FString SlotName = UCataclysmSavePartition::CharacterSlotName(Id);
	FString Why;
	// A SECOND WRITE keeps the record it replaced as the previous copy, as every write of the game does.
	TestTrue(TEXT("set-up: a second write"), FCataclysmSaveLoad::ChangeLook(Id, Another(), UserIndex, Why));

	// THE SLOT CANNOT BE READ. Its bytes are no record here, which the storage answers as it does a file another program holds: it reads
	// the previous copy.
	TArray<uint8> NoRecord;
	NoRecord.SetNumZeroed(512);
	TestTrue(TEXT("set-up: the slot holds no record"), UGameplayStatics::SaveDataToSlot(NoRecord, SlotName, UserIndex));
	// EACH OF THE FOUR READS BELOW SAYS SO IN THE LOG, a warning the test would otherwise fail for.
	AddExpectedMessagePlain(FString::Printf(TEXT("The record in slot '%s' does not hold a JSON object"), *SlotName), ELogVerbosity::Warning,
							EAutomationExpectedMessageFlags::Contains, 4);
	FString Json;
	FString SlotRead;
	FString Message;
	FCataclysmSaveStorage::ReadRecordText(SlotName, UserIndex, Json, SlotRead, Message);
	TestEqual(TEXT("CONTROL: a load reads the previous copy"), SlotRead, FCataclysmSaveStorage::PreviousSlotOf(SlotName));

	const FString Said(TEXT("This character's save can't be read right now. Try again."));
	FCataclysmCharacterLook Look;
	TestFalse(TEXT("its look is not read from there"), FCataclysmSaveLoad::LookOf(Id, UserIndex, Look, Why));
	TestEqual(TEXT("and the player is told"), Why, Said);
	Why.Empty();
	TestFalse(TEXT("nor is a look changed"), FCataclysmSaveLoad::ChangeLook(Id, FCataclysmCharacterLook(), UserIndex, Why));
	TestEqual(TEXT("and the player is told that too"), Why, Said);

	TArray<uint8> Now;
	TestTrue(TEXT("the slot is there"), UGameplayStatics::LoadDataFromSlot(Now, SlotName, UserIndex));
	TestTrue(TEXT("nothing was written into it"), Now == NoRecord);
	FString JsonAfter;
	FCataclysmSaveStorage::ReadRecordText(SlotName, UserIndex, JsonAfter, SlotRead, Message);
	TestTrue(TEXT("and the previous copy is what it was"), JsonAfter.Equals(Json, ESearchCase::CaseSensitive));
	return true;
}

CATACLYSM_CHANGE_LOOK_TEST(FCataclysmChangeLookScreenTest, "Cataclysm.ChangeLook.TheScreenBeginsWithTheCharactersLookAndOnlySaveKeepsAChange")
{
	using namespace CataclysmChangeLookTest;

	const FGuid Id = WriteACharacter(*this);
	if (!Id.IsValid())
	{
		return false;
	}
	ON_SCOPE_EXIT { Forget(Id); };
	const FString Before = TextOf(Id);
	FString Why;
	UCataclysmChangeLookWidget* Screen = NewObject<UCataclysmChangeLookWidget>();
	if (!TestTrue(TEXT("the screen begins"), Screen->Begin(Id, TEXT("Vesper"), nullptr, Why)))
	{
		return false;
	}
	TestEqual(TEXT("with the character's own hair"), Screen->LookChoices()->GetLook().Hair, FName(TEXT("M_BobStraight")));
	TestEqual(TEXT("and height"), Screen->LookChoices()->GetLook().HeightCm, 168);

	TestTrue(TEXT("another hairstyle is chosen"), Screen->LookChoices()->Choose(ECataclysmLookGroup::Hair, FName(TEXT("L_Straight"))));
	Screen->GoBack();
	TestTrue(TEXT("Back keeps nothing of it"), TextOf(Id).Equals(Before, ESearchCase::CaseSensitive));

	TestTrue(TEXT("Save is taken"), Screen->Save());
	TestTrue(TEXT("and says nothing"), Screen->RefusalText().IsEmpty());
	FCataclysmCharacterLook Now;
	TestTrue(TEXT("the record is read"), FCataclysmSaveLoad::LookOf(Id, UserIndex, Now, Why));
	TestEqual(TEXT("and has the hairstyle"), Now.Hair, FName(TEXT("L_Straight")));
	TestEqual(TEXT("the height was left alone"), Now.HeightCm, 168);

	// A CHARACTER THAT IS NOT THERE.
	Why.Empty();
	UCataclysmChangeLookWidget* Nobodys = NewObject<UCataclysmChangeLookWidget>();
	const FGuid Nobody = FGuid::NewGuid();
	TestFalse(TEXT("a character that is not there has no look to change"), Nobodys->Begin(Nobody, TEXT("Nobody"), nullptr, Why));
	TestFalse(TEXT("and why is said"), Why.IsEmpty());
	Why.Empty();
	TestFalse(TEXT("nor is one written for it"), FCataclysmSaveLoad::ChangeLook(Nobody, Another(), UserIndex, Why));
	TestTrue(TEXT("nothing stands in its slot"), TextOf(Nobody).IsEmpty());
	return true;
}

CATACLYSM_CHANGE_LOOK_TEST(FCataclysmChangeLookListTest, "Cataclysm.ChangeLook.EveryReadableCharacterHasTheButtonAndNoneInDeleteMode")
{
	FCataclysmCharacterSummary Idle;
	Idle.bReadable = true;
	Idle.Name = TEXT("Vesper");
	FCataclysmCharacterSummary InADungeon = Idle;
	InADungeon.bInARun = true;
	InADungeon.bRunReadable = true;
	InADungeon.Floor = 3;
	FCataclysmCharacterSummary Unreadable;
	Unreadable.Why = TEXT("written by a newer build");

	UCataclysmCharacterSelectWidget* List = NewObject<UCataclysmCharacterSelectWidget>();
	List->SetRowsForTests({Idle, InADungeon, Unreadable});
	TestTrue(TEXT("a character has the button"), List->CanChangeLookAt(0));
	TestTrue(TEXT("one in the middle of a dungeon too: it is only a look"), List->CanChangeLookAt(1));
	TestFalse(TEXT("one whose record cannot be read has none"), List->CanChangeLookAt(2));
	TestFalse(TEXT("nor has a row that is not there"), List->CanChangeLookAt(3));
	TestFalse(TEXT("pressed all the same, it is refused"), List->ChangeLookAt(2));
	TestFalse(TEXT("with a reason"), List->RefusalText().IsEmpty());

	List->SetDeleteMode(true);
	TestFalse(TEXT("in delete mode no character has it"), List->CanChangeLookAt(0) || List->CanChangeLookAt(1));
	List->SetDeleteMode(false);
	TestTrue(TEXT("and out of it they have it again"), List->CanChangeLookAt(0));
	return true;
}

CATACLYSM_CHANGE_LOOK_TEST(FCataclysmChangeLookLaidOutTest, "Cataclysm.ChangeLook.TheFrontEndsScreensFitAndSayWhereTheKeyboardBegins")
{
	UCataclysmChangeLookWidget* Change = NewObject<UCataclysmChangeLookWidget>();
	if (!TestTrue(TEXT("set-up: the change-look screen initialises"), Change->Initialize()))
	{
		return false;
	}
	Change->BuildTreeIfNeeded();
	const UButton* First = Cast<UButton>(Change->GetDesiredFocusWidget());
	const UTextBlock* Words = First ? Cast<UTextBlock>(First->GetContent()) : nullptr;
	TestEqual(TEXT("on the change-look screen the keyboard begins at Save"), Words ? Words->GetText().ToString() : FString(TEXT("nothing")),
			  FString(TEXT("Save")));

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// THE NEW-CHARACTER SCREEN, its real asset.
	UClass* NewClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Interface/WBP_NewCharacter.WBP_NewCharacter_C"));
	UCataclysmNewCharacterWidget* New = NewClass ? CreateWidget<UCataclysmNewCharacterWidget>(World, NewClass) : nullptr;
	if (!TestNotNull(TEXT("set-up: the new-character screen"), New))
	{
		return false;
	}
	const TSharedRef<SWidget> NewDrawn = New->TakeWidget();
	New->ChooseWeaponType(FName(TEXT("Greatsword")));
	New->ChooseDamageType(FName(TEXT("Demonic")));
	TestTrue(TEXT("a new character's keyboard begins in the box for the name"), Cast<UEditableTextBox>(New->GetDesiredFocusWidget()) != nullptr);
	TestNull(TEXT("the asset's own column was taken apart"), New->WidgetTree->FindWidget(TEXT("Body")));
	const UBorder* Left = Cast<UBorder>(New->WidgetTree->FindWidget(TEXT("Backdrop")));
	if (!TestNotNull(TEXT("set-up: its left side"), Left))
	{
		return false;
	}
	NewDrawn->SlatePrepass(1.0f);
	const FVector2D Size(Left->GetCachedWidget()->GetDesiredSize());
	AddInfo(FString::Printf(TEXT("LEFT SIDE SIZE: %.0f by %.0f units"), Size.X, Size.Y));
	TestTrue(TEXT("CONTROL: it was measured with its choices in it"), Size.Y > 500.0);
	TestTrue(TEXT("it is no higher than a screen of 1080"), Size.Y <= 1080.0);
	int32 Framed = 0;
	const UPanelWidget* Weapons = Cast<UPanelWidget>(New->WidgetTree->FindWidget(TEXT("WeaponTypeBox")));
	for (int32 Index = 0; Weapons && Index < Weapons->GetChildrenCount(); ++Index)
	{
		const UCataclysmChoiceButton* Each = Cast<UCataclysmChoiceButton>(Weapons->GetChildAt(Index));
		const UButton* Button = Each ? Cast<UButton>(Each->WidgetTree->FindWidget(TEXT("ChoiceButton"))) : nullptr;
		Framed += Button && Button->GetStyle().Normal.OutlineSettings.Width > 1.5f ? 1 : 0;
	}
	TestEqual(TEXT("one weapon is framed as chosen"), Framed, 1);

	// THE LIST OF CHARACTERS, its real asset: the name stands apart from the rest.
	UClass* ListClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Interface/WBP_CharacterSelect.WBP_CharacterSelect_C"));
	UCataclysmCharacterSelectWidget* List = ListClass ? CreateWidget<UCataclysmCharacterSelectWidget>(World, ListClass) : nullptr;
	if (!TestNotNull(TEXT("set-up: the list"), List))
	{
		return false;
	}
	const TSharedRef<SWidget> ListDrawn = List->TakeWidget();
	FCataclysmCharacterSummary Vesper;
	Vesper.bReadable = true;
	Vesper.Name = TEXT("Vesper");
	Vesper.Level = 34;
	List->SetRowsForTests({Vesper});
	List->SetDeleteMode(false);
	const UPanelWidget* Rows = Cast<UPanelWidget>(List->WidgetTree->FindWidget(TEXT("CharacterList")));
	const UPanelWidget* Row = Rows && Rows->GetChildrenCount() > 0 ? Cast<UPanelWidget>(Rows->GetChildAt(0)) : nullptr;
	const UCataclysmChoiceButton* Button = Row && Row->GetChildrenCount() > 0 ? Cast<UCataclysmChoiceButton>(Row->GetChildAt(0)) : nullptr;
	if (!TestNotNull(TEXT("the character's button"), Button))
	{
		return false;
	}
	TestEqual(TEXT("it says the name alone"), Button->GetLabel().ToString(), FString(TEXT("Vesper")));
	TestTrue(TEXT("and the rest behind it"), Button->GetNote().StartsWith(TEXT("level 34, ")));
	TestEqual(TEXT("the two together are the row's text"), Button->GetLabel().ToString() + TEXT(", ") + Button->GetNote(),
			  UCataclysmCharacterSelectWidget::RowText(Vesper));
	return true;
}

/**
 * A CHOICE LEAVES THE KEYBOARD WHERE IT IS. The button that was pressed has the keyboard, so choosing a lethality or a population keeps
 * every button and only says anew which is chosen. When new ones were made, Tab, the arrows and Enter were dead until a click of the mouse.
 * NOT ASKED: the focus itself, which a test world without a player has none of.
 */
CATACLYSM_CHANGE_LOOK_TEST(FCataclysmNewCharacterKeepsButtonsTest, "Cataclysm.ChangeLook.ChoosingALethalityKeepsTheButtonsTheKeyboardIsOn")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	UClass* NewClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Interface/WBP_NewCharacter.WBP_NewCharacter_C"));
	UCataclysmNewCharacterWidget* New = NewClass ? CreateWidget<UCataclysmNewCharacterWidget>(World, NewClass) : nullptr;
	if (!TestNotNull(TEXT("set-up: the new-character screen"), New))
	{
		return false;
	}
	const TSharedRef<SWidget> Drawn = New->TakeWidget();
	const auto Held = [New](const TCHAR* Box)
	{
		const UPanelWidget* Panel = Cast<UPanelWidget>(New->WidgetTree->FindWidget(Box));
		return Panel ? Panel->GetAllChildren() : TArray<UWidget*>();
	};
	const TArray<UWidget*> Lethalities = Held(TEXT("LethalityBox"));
	const TArray<UWidget*> Populations = Held(TEXT("PopulationBox"));
	TestEqual(TEXT("CONTROL: three lethalities"), Lethalities.Num(), 3);
	TestEqual(TEXT("CONTROL: two populations"), Populations.Num(), 2);

	const ECataclysmLethality Chosen[] = {ECataclysmLethality::Hardcore, ECataclysmLethality::Heretic};
	for (int32 Each = 0; Each < UE_ARRAY_COUNT(Chosen); ++Each)
	{
		New->ChooseLethality(Chosen[Each]);
		TestTrue(TEXT("THE SAME BUTTONS after a lethality is chosen"), Held(TEXT("LethalityBox")) == Lethalities);
		TestTrue(TEXT("and the same for the population"), Held(TEXT("PopulationBox")) == Populations);
		for (int32 Index = 0; Index < Lethalities.Num(); ++Index)
		{
			const UCataclysmChoiceButton* Button = Cast<UCataclysmChoiceButton>(Lethalities[Index]);
			TestEqual(FString::Printf(TEXT("choice %d: button %d says whether it is chosen"), Each, Index), Button && Button->IsChosen(), Index == Each + 1);
		}
	}
	TestTrue(TEXT("set-up: offline is taken"), New->ChoosePopulation(ECataclysmPopulation::Offline));
	TestTrue(TEXT("THE SAME BUTTONS after a population is chosen"),
			 Held(TEXT("PopulationBox")) == Populations && Held(TEXT("LethalityBox")) == Lethalities);
	return true;
}

#undef CATACLYSM_CHANGE_LOOK_TEST

#endif // WITH_AUTOMATION_TESTS
