// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
#include "Character/CataclysmCharacterLook.h"
#include "Camera/CameraComponent.h"
#include "Character/CataclysmFigureStage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmChangeLookWidget.h"
#include "Interface/CataclysmCharacterLookPanel.h"
#include "Interface/CataclysmCharacterSelectWidget.h"
#include "Interface/CataclysmNewCharacterWidget.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/OutputDevice.h"
#include "Player/CataclysmFrontEndGameMode.h"
#include "Player/CataclysmGameUserSettings.h"
#include "Save/CataclysmSaveLoad.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveWriter.h"
#include "UnrealClient.h"
#include "UObject/SoftObjectPath.h"

/**
 * `Cataclysm.LookShots <seconds> [quit] [01 05 ...]`: DEVELOPMENT ONLY, never in a shipped build. So the new-character screen, the change-look
 * screen and the list of characters can be photographed and judged, as `Cataclysm.MerchantShots` does for the merchant. In the front
 * end's level, that many seconds after the command, it shows a man and a woman, thin and heavy, the whole figure and the face, the
 * longest words there are, the largest interface size, the change-look screen and the list with its buttons, both sizes of each,
 * `SecondsAShot` apart, and captures each as it is about to go on. Each capture writes a "LOOK SHOT n" line with what is on it and the picture's name;
 * Two more show the figure painted dark brown, as the darkest skin and hair will be, before the hall behind it. After them the graphics
 * card's time is measured with and without that hall ("LOOK SHOTS COST").
 * With numbers, only the pictures whose names begin with them are taken.
 * "LOOK SHOTS: done" is the last, and with `quit` the game then closes.
 *
 * NO SAVE OF ANYBODY'S IS TOUCHED. The list is shown rows of its own making. The change-look screen reads a record this command
 * writes under an identifier made for it, and deletes as soon as it is read; the interface's size is put back and never saved.
 *
 * It has no automated test: it is a camera, and its captures are its check. A NAMED NAMESPACE: unity build.
 */
namespace CataclysmLookShots
{
	/** How long each view stands before it is captured: the camera glides about a second, and materials compile on first sight. */
	constexpr float SecondsAShot = 4.0f;

	/** The largest step of the interface's size. */
	constexpr int32 LargestInterfacePercent = 150;

	struct FShot
	{
		FString Name;
		TFunction<bool(ACataclysmFrontEndPlayerController&)> Show;
	};

	/** The name of `List` with the longest plain word. */
	FName LongestOf(TConstArrayView<FCataclysmLookChoice> List)
	{
		const FCataclysmLookChoice* Longest = nullptr;
		for (const FCataclysmLookChoice& Each : List)
		{
			if (!Longest || FCString::Strlen(Each.Shown) > FCString::Strlen(Longest->Shown))
			{
				Longest = &Each;
			}
		}
		return Longest ? FName(Longest->Name) : FName(NAME_None);
	}

	FCataclysmCharacterLook LookOf(bool bWoman, int32 HeightCm, float Weight, float Muscle)
	{
		FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(bWoman);
		Look.HeightCm = HeightCm;
		Look.Weight = Weight;
		Look.Muscle = Muscle;
		return Look;
	}

	/** Sixteen characters, the most a name may have (`UCataclysmNewCharacterWidget::MostNameLength`). */
	const TCHAR* const LongestName = TEXT("Maximiliana-Rose");

	/** The new-character screen, opened if it is not the one shown, filled in as a player would, with this look. */
	bool ShowNew(ACataclysmFrontEndPlayerController& FrontEnd, const FCataclysmCharacterLook& Look, bool bFace, const TCHAR* Name)
	{
		if (!FrontEnd.NewCharacterScreen() && !FrontEnd.ShowTheNewCharacterScreen())
		{
			return false;
		}
		UCataclysmNewCharacterWidget* Screen = FrontEnd.NewCharacterScreen();
		ACataclysmFigureStage* Stage = FrontEnd.FigureStage();
		if (!Screen || !Stage)
		{
			return false;
		}
		Screen->ChooseWeaponType(FName(TEXT("Greatsword")));
		Screen->ChooseDamageType(FName(TEXT("Demonic")));
		Screen->TypeName(Name);
		Screen->LookChoices()->SetLook(Look);
		if (bFace)
		{
			Stage->ShowTheFace();
		}
		else
		{
			Stage->ShowTheWholeFigure();
		}
		return true;
	}

	bool ShowChange(ACataclysmFrontEndPlayerController& FrontEnd)
	{
		UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
		// THIS BUILD'S VERSION, as the save writer sets it: a record without one is refused as older than any real one.
		Record->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
		Record->CharacterId = FGuid::NewGuid();
		Record->CharacterName = LongestName;
		Record->Look = LookOf(/*bWoman=*/true, 178, 0.0f, 0.5f);
		const FString Slot = UCataclysmSavePartition::CharacterSlotName(Record->CharacterId);
		FString Why;
		const bool bShown = FCataclysmSaveStorage::WriteToSlot(Record, Slot, UCataclysmSaveWriter::UserIndex, Why)
			&& FrontEnd.ShowTheChangeLookScreen(Record->CharacterId, Record->CharacterName, Why);
		FCataclysmSaveStorage::DeleteSlot(Slot, UCataclysmSaveWriter::UserIndex);
		if (!bShown)
		{
			UE_LOG(LogCataclysm, Log, TEXT("LOOK SHOTS: the change-look screen was refused: %s"), *Why);
		}
		return bShown;
	}

	bool ShowList(ACataclysmFrontEndPlayerController& FrontEnd)
	{
		FrontEnd.ShowTheSelectScreen();
		UCataclysmCharacterSelectWidget* Screen = FrontEnd.SelectScreen();
		if (!Screen)
		{
			return false;
		}
		FCataclysmCharacterSummary Idle;
		Idle.bReadable = true;
		Idle.Name = TEXT("Vesper Ash");
		Idle.Level = 34;
		Idle.WeaponType = TEXT("Greatsword");
		FCataclysmCharacterSummary Deep = Idle;
		Deep.Name = LongestName;
		Deep.Partition.bSoloSelfFound = true;
		Deep.bInARun = true;
		Deep.bRunReadable = true;
		Deep.Day = 212;
		Deep.Dungeon = FName(TEXT("The Sunken Reliquary"));
		Deep.Floor = 17;
		FCataclysmCharacterSummary Unreadable;
		Unreadable.SlotName = TEXT("Character_0123456789ABCDEF0123456789ABCDEF");
		Unreadable.Why = TEXT("written by a newer version of the game");
		Screen->SetRowsForTests({Idle, Deep, Unreadable});
		// LEAVING DELETE MODE SHOWS THE ROWS ANEW, without reading the saves.
		Screen->SetDeleteMode(false);
		return true;
	}

	/**
	 * The figure as dark as the darkest skin and hair will be, 0.05 of the light, so that it is seen whether it stands out from the hall.
	 * THE GREY FIGURE IS WHITE: until the bodies of our own are here, no picture shows that otherwise.
	 */
	bool ShowDark(ACataclysmFrontEndPlayerController& FrontEnd, bool bFace, const TCHAR* Name)
	{
		if (!ShowNew(FrontEnd, FCataclysmCharacterLook(), bFace, Name))
		{
			return false;
		}
		// THE PLAIN STONE THAT A SKELETAL MESH MAY WEAR (`tools/generate_stone_material.py`), with one colour to set.
		UMaterialInterface* const Plain = Cast<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Effects/M_WarlordStone.M_WarlordStone")).TryLoad());
		if (!Plain)
		{
			return false;
		}
		UMaterialInstanceDynamic* const Paint = UMaterialInstanceDynamic::Create(Plain, FrontEnd.FigureStage());
		Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.060f, 0.042f, 0.032f));
		TInlineComponentArray<USkeletalMeshComponent*> Bodies(FrontEnd.FigureStage());
		for (USkeletalMeshComponent* Body : Bodies)
		{
			for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
			{
				Body->SetMaterial(Slot, Paint);
			}
		}
		return true;
	}

	/** How long the hall is shown and hidden in turn, how often, and how much of each turn is left out while the picture settles. */
	constexpr float CostSecondsATurn = 2.0f;
	constexpr float CostSecondsLeftOut = 0.8f;
	constexpr int32 CostTurns = 6;

	/** The hall and the softness behind the figure, shown or not. */
	void SetHallShown(ACataclysmFrontEndPlayerController& FrontEnd, bool bShown)
	{
		if (ACataclysmFigureStage* Stage = FrontEnd.FigureStage())
		{
			Stage->GetHall()->SetVisibility(bShown, /*bPropagateToChildren=*/true);
			Stage->GetCamera()->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = bShown;
		}
	}

	void SetInterfacePercent(int32 Percent)
	{
		if (UCataclysmGameUserSettings* Settings = UCataclysmGameUserSettings::Get())
		{
			Settings->SetInterfaceSizePercent(Percent);
			Settings->ApplyInterfaceSize();
		}
	}

	TArray<FShot> AllShots(int32 InterfacePercentBefore)
	{
		TArray<FShot> Shots;
		const auto AddNew = [&Shots](const TCHAR* Name, const FCataclysmCharacterLook& Look, bool bFace, const TCHAR* CharacterName)
		{
			Shots.Add({Name, [Look, bFace, CharacterName](ACataclysmFrontEndPlayerController& FrontEnd)
					   { return ShowNew(FrontEnd, Look, bFace, CharacterName); }});
		};
		const TCHAR* const Usual = TEXT("Vesper Ash");
		AddNew(TEXT("01_man"), FCataclysmCharacterLook(), false, Usual);
		AddNew(TEXT("02_man_tall_thin"), LookOf(false, 195, -1.0f, -1.0f), false, Usual);
		AddNew(TEXT("03_man_short_heavy_strong"), LookOf(false, 165, 1.0f, 1.0f), false, Usual);
		FCataclysmCharacterLook Bearded;
		Bearded.Face = TEXT("ManC");
		Bearded.Hair = TEXT("M_Mohawk");
		Bearded.HairColour = TEXT("Red");
		Bearded.Beard = TEXT("LongFull");
		Bearded.EyeColour = TEXT("PaleBlue");
		AddNew(TEXT("04_man_face"), Bearded, true, Usual);
		AddNew(TEXT("05_woman"), FCataclysmCharacterLook::DefaultFor(true), false, Usual);
		AddNew(TEXT("06_woman_short_heavy"), LookOf(true, 160, 1.0f, 0.0f), false, Usual);
		FCataclysmCharacterLook Hers = LookOf(true, 172, -0.5f, 0.3f);
		Hers.Hair = TEXT("L_Straight");
		Hers.HairColour = TEXT("Black");
		Hers.SkinTone = TEXT("Tone7");
		AddNew(TEXT("07_woman_face"), Hers, true, Usual);
		FCataclysmCharacterLook Longest;
		Longest.Hair = LongestOf(CataclysmCharacterLook::Hairstyles());
		Longest.Beard = LongestOf(CataclysmCharacterLook::Beards());
		Longest.HairColour = LongestOf(CataclysmCharacterLook::HairColours());
		AddNew(TEXT("08_longest_words"), Longest, false, LongestName);
		Shots.Add({TEXT("09_larger_interface"), [Longest](ACataclysmFrontEndPlayerController& FrontEnd)
				   {
					   SetInterfacePercent(LargestInterfacePercent);
					   return ShowNew(FrontEnd, Longest, false, LongestName);
				   }});
		Shots.Add({TEXT("10_change_look_larger_interface"), &ShowChange});
		Shots.Add({TEXT("11_change_look"), [InterfacePercentBefore](ACataclysmFrontEndPlayerController& FrontEnd)
				   {
					   SetInterfacePercent(InterfacePercentBefore);
					   return ShowChange(FrontEnd);
				   }});
		Shots.Add({TEXT("12_list"), &ShowList});
		Shots.Add({TEXT("13_list_larger_interface"), [](ACataclysmFrontEndPlayerController& FrontEnd)
				   {
					   SetInterfacePercent(LargestInterfacePercent);
					   return ShowList(FrontEnd);
				   }});
		Shots.Add({TEXT("14_dark_figure_face"), [InterfacePercentBefore, Usual](ACataclysmFrontEndPlayerController& FrontEnd)
				   {
					   SetInterfacePercent(InterfacePercentBefore);
					   return ShowDark(FrontEnd, /*bFace=*/true, Usual);
				   }});
		// THE LAST: the cost is measured on it.
		Shots.Add({TEXT("15_dark_figure"), [Usual](ACataclysmFrontEndPlayerController& FrontEnd)
				   { return ShowDark(FrontEnd, /*bFace=*/false, Usual); }});
		return Shots;
	}

	/** The front end of the level that is shown now: on a command line the command may run before that level stands. */
	ACataclysmFrontEndPlayerController* FrontEndShown()
	{
		UWorld* World = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
		return World ? Cast<ACataclysmFrontEndPlayerController>(World->GetFirstPlayerController()) : nullptr;
	}

	void End(const TCHAR* How, bool bQuit)
	{
		UE_LOG(LogCataclysm, Log, TEXT("LOOK SHOTS: %s"), How);
		if (bQuit)
		{
			FPlatformMisc::RequestExit(/*Force=*/false);
		}
	}

	/** The graphics card's time of a frame with the hall and without it, in turns, on the view that is shown; then the end. */
	void MeasureTheHall(bool bQuit)
	{
		struct FRun
		{
			double Began = FPlatformTime::Seconds();
			int32 Turn = INDEX_NONE;
			TArray<float> Ms[2];
		};
		const TSharedRef<FRun> Run = MakeShared<FRun>();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([bQuit, Run](float)
		{
			ACataclysmFrontEndPlayerController* FrontEnd = FrontEndShown();
			if (!FrontEnd)
			{
				End(TEXT("STOPPED, no front end here"), bQuit);
				return false;
			}
			const double Since = FPlatformTime::Seconds() - Run->Began;
			const int32 Turn = FMath::FloorToInt32(Since / CostSecondsATurn);
			if (Turn >= CostTurns)
			{
				SetHallShown(*FrontEnd, true);
				// THE MIDDLE ONE OF ALL FRAMES, which one slow frame does not move.
				const auto Middle = [](TArray<float>& Ms) { Ms.Sort(); return Ms.IsEmpty() ? 0.0f : Ms[Ms.Num() / 2]; };
				const float Without = Middle(Run->Ms[0]);
				const float With = Middle(Run->Ms[1]);
				UE_LOG(LogCataclysm, Log, TEXT("LOOK SHOTS COST: graphics card %.2f ms with the hall (%d frames), %.2f ms without (%d frames), %.2f ms more"),
					   With, Run->Ms[1].Num(), Without, Run->Ms[0].Num(), With - Without);
				End(TEXT("done"), bQuit);
				return false;
			}
			const int32 On = Turn % 2;
			if (Turn != Run->Turn)
			{
				Run->Turn = Turn;
				SetHallShown(*FrontEnd, On == 1);
			}
			else if (Since - Turn * CostSecondsATurn > CostSecondsLeftOut)
			{
				Run->Ms[On].Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
			}
			return true;
		}));
	}

	/** Takes the pictures whose names begin with one of `Only`, or all of them when it is empty. */
	void Begin(bool bQuit, const TArray<FString>& Only)
	{
		const UCataclysmGameUserSettings* Settings = UCataclysmGameUserSettings::Get();
		const int32 Before = Settings ? Settings->GetInterfaceSizePercent() : UCataclysmGameUserSettings::DefaultInterfaceSizePercent;
		const TSharedRef<TArray<FShot>> Shots = MakeShared<TArray<FShot>>(AllShots(Before));
		if (!Only.IsEmpty())
		{
			Shots->RemoveAll([&Only](const FShot& Shot)
							 { return !Only.ContainsByPredicate([&Shot](const FString& Number) { return Shot.Name.StartsWith(Number); }); });
		}
		const TSharedRef<int32> Next = MakeShared<int32>(0);
		// EACH STEP CAPTURES WHAT THE LAST ONE SHOWED IN ITS SECOND HALF, so a view stands still while its picture is taken.
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([bQuit, Shots, Next, Before](float)
		{
			const int32 Step = (*Next)++;
			const int32 Index = Step / 2;
			ACataclysmFrontEndPlayerController* FrontEnd = FrontEndShown();
			if (!FrontEnd || !Shots->IsValidIndex(Index))
			{
				SetInterfacePercent(Before);
				if (FrontEnd)
				{
					MeasureTheHall(bQuit);
				}
				else
				{
					End(TEXT("STOPPED, no front end here"), bQuit);
				}
				return false;
			}
			const FShot& Shot = (*Shots)[Index];
			if (Step % 2 == 0)
			{
				if (!Shot.Show(*FrontEnd))
				{
					UE_LOG(LogCataclysm, Log, TEXT("LOOK SHOT %d: %s COULD NOT BE SHOWN"), Index + 1, *Shot.Name);
				}
				return true;
			}
			const FString File = FString::Printf(TEXT("LookShot_%s"), *Shot.Name);
			FScreenshotRequest::RequestScreenshot(File, /*bInShowUI=*/true, /*bAddFilenameSuffix=*/false);
			const ACataclysmFigureStage* Stage = FrontEnd->FigureStage();
			UE_LOG(LogCataclysm, Log, TEXT("LOOK SHOT %d: %s; figure %s, %d cm, nearness %.2f, across %.3f"), Index + 1, *File,
				   Stage ? *Stage->Shown().Sex.ToString() : TEXT("none"), Stage ? Stage->Shown().HeightCm : 0,
				   Stage ? Stage->NearnessNow() : 0.0f, Stage ? Stage->StandsAcross() : 0.0f);
			return true;
		}), SecondsAShot / 2.0f);
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmLookShotsCommand(
	TEXT("Cataclysm.LookShots"),
	TEXT("DEVELOPMENT ONLY. In the front end, that many seconds later, show and capture the new-character screen with a man and a "
		 "woman, thin and heavy, whole figure and face, the longest words and the largest interface, then the change-look screen and the "
		 "list of characters: Cataclysm.LookShots 8. With 'quit' the game then closes; with numbers after it only those pictures are taken. Each capture logs a LOOK SHOT line."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			const float Start = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.0f;
			if (Start <= 0.0f)
			{
				Ar.Logf(TEXT("Cataclysm.LookShots takes seconds above nought. Nothing was set."));
				return;
			}
			const bool bQuit = Args.Num() > 1 && Args[1].Equals(TEXT("quit"), ESearchCase::IgnoreCase);
			TArray<FString> Only = Args;
			Only.RemoveAt(0, bQuit ? 2 : 1);
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([bQuit, Only](float)
			{
				CataclysmLookShots::Begin(bQuit, Only);
				return false;
			}), Start);
			Ar.Logf(TEXT("Look shots begin in %.1f s."), Start);
		}));

#endif // !UE_BUILD_SHIPPING
