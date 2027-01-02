// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmOpenDungeon.h"

#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmWalkFromTheScreen.h"
#include "Misc/DateTime.h"
#include "Player/CataclysmCapitalGameMode.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmGameMode.h"

namespace
{
	/** The one word a line may hold besides the name and the numbers. */
	const TCHAR* OpenDungeonYesWord()
	{
		return TEXT("yes");
	}

	/** Digits and nothing else, so "-1" and "2nd" are words the line does not know rather than numbers. */
	bool IsAWholeNumberInTheLine(const FString& Word)
	{
		for (const TCHAR Character : Word)
		{
			if (!FChar::IsDigit(Character))
			{
				return false;
			}
		}
		return !Word.IsEmpty();
	}

	/** "day 12 at difficulty tier 1, facing Demonic, War": the run a line without `yes` would throw away. */
	FString TheRunThatWouldGo(const UCataclysmEmpireRun& Run)
	{
		TArray<FString> Facing;
		for (const ECataclysmType Cataclysm : Run.ActiveCataclysms)
		{
			Facing.Add(UCataclysmRoster::NameFor(Cataclysm).ToString());
		}
		return FString::Printf(TEXT("day %d at difficulty tier %d, facing %s"), Run.Day(), Run.DifficultyTier,
							   Facing.IsEmpty() ? TEXT("nobody") : *FString::Join(Facing, TEXT(", ")));
	}
}

FString FCataclysmOpenDungeon::UsageText()
{
	TArray<FString> Names;
	for (const ECataclysmType Cataclysm : UCataclysmRoster::All())
	{
		Names.Add(UCataclysmRoster::NameFor(Cataclysm).ToString());
	}
	return FString::Printf(TEXT("Write Cataclysm.OpenDungeon <cataclysm> [tier %d to %d] [seed] yes. The Cataclysms: %s."),
						   ACataclysmGameMode::LowestDifficultyTier, ACataclysmGameMode::HighestDifficultyTier,
						   *FString::Join(Names, TEXT(", ")));
}

FString FCataclysmOpenDungeon::Read(const TArray<FString>& Words, FRequest& Out)
{
	Out = FRequest();
	if (Words.IsEmpty())
	{
		return UsageText();
	}

	for (const ECataclysmType Cataclysm : UCataclysmRoster::All())
	{
		if (UCataclysmRoster::NameFor(Cataclysm).ToString().Equals(Words[0], ESearchCase::IgnoreCase))
		{
			Out.Cataclysm = Cataclysm;
		}
	}
	if (Out.Cataclysm == ECataclysmType::None)
	{
		return FString::Printf(TEXT("'%s' is not a Cataclysm. %s"), *Words[0], *UsageText());
	}

	// THE FIRST NUMBER IS THE TIER AND THE SECOND THE SEED, wherever the two words stand among them.
	int32 NumbersRead = 0;
	for (int32 Index = 1; Index < Words.Num(); ++Index)
	{
		const FString& Word = Words[Index];
		if (Word.Equals(OpenDungeonYesWord(), ESearchCase::IgnoreCase))
		{
			Out.bMayThrowTheRunAway = true;
		}
		else if (NumbersRead == 0 && IsAWholeNumberInTheLine(Word))
		{
			// REFUSED OUTSIDE THE EIGHT RATHER THAN HELD TO THEM: the line throws a run away, so a typed 9 is asked about
			// before anything is lost.
			Out.Tier = FCString::Atoi(*Word);
			if (Out.Tier < ACataclysmGameMode::LowestDifficultyTier || Out.Tier > ACataclysmGameMode::HighestDifficultyTier)
			{
				return FString::Printf(TEXT("There is no difficulty tier %s. %s"), *Word, *UsageText());
			}
			++NumbersRead;
		}
		else if (NumbersRead == 1 && IsAWholeNumberInTheLine(Word))
		{
			Out.Seed = FCString::Atoi(*Word);
			++NumbersRead;
		}
		else
		{
			return FString::Printf(TEXT("'%s' is not understood here. %s"), *Word, *UsageText());
		}
	}
	return FString();
}

int32 FCataclysmOpenDungeon::DungeonToWalk(const UCataclysmEmpireRun& Run, bool bNoHorde)
{
	const FCataclysmDungeon* Plain = nullptr;
	const FCataclysmDungeon* Any = nullptr;
	for (const FCataclysmDungeon& Dungeon : Run.Dungeons)
	{
		if (bNoHorde && Dungeon.SubType == ECataclysmDungeonSubType::Horde)
		{
			continue;
		}
		if (Any == nullptr || Dungeon.Floors < Any->Floors)
		{
			Any = &Dungeon;
		}
		if (Dungeon.Type == ECataclysmDungeonType::Basic && (Plain == nullptr || Dungeon.Floors < Plain->Floors))
		{
			Plain = &Dungeon;
		}
	}
	const FCataclysmDungeon* Chosen = Plain != nullptr ? Plain : Any;
	return Chosen != nullptr ? Chosen->DungeonId : INDEX_NONE;
}

FString FCataclysmOpenDungeon::PlaceUsageText(ECataclysmDungeonPlace Place)
{
	return FString::Printf(TEXT("Write Cataclysm.%s [tier %d to %d] [seed] yes."),
						   Place == ECataclysmDungeonPlace::WarField	   ? TEXT("WarField")
							   : Place == ECataclysmDungeonPlace::LavaIslands ? TEXT("LavaIslands")
							   : Place == ECataclysmDungeonPlace::DeathVillage ? TEXT("SilentVillage")
																			  : TEXT("VoidTown"),
						   ACataclysmGameMode::LowestDifficultyTier, ACataclysmGameMode::HighestDifficultyTier);
}

FString FCataclysmOpenDungeon::OpenAPlace(UWorld* World, ECataclysmDungeonPlace Place, const TArray<FString>& Words)
{
	const ECataclysmType Whose = Place == ECataclysmDungeonPlace::WarField ? ECataclysmType::War
		: Place == ECataclysmDungeonPlace::LavaIslands ? ECataclysmType::Demonic
		: Place == ECataclysmDungeonPlace::DeathVillage ? ECataclysmType::Death
													   : ECataclysmType::Void;
	TArray<FString> AsAnyOther = {UCataclysmRoster::NameFor(Whose).ToString()};
	AsAnyOther.Append(Words);
	return OpenAs(World, AsAnyOther, Place);
}

FString FCataclysmOpenDungeon::SiegeUsageText()
{
	return FString::Printf(TEXT("Write Cataclysm.WarSiege <floor 1 to %d> [tier %d to %d] [seed] yes."), UCataclysmSurgeScheduler::SiegeFloors,
						   ACataclysmGameMode::LowestDifficultyTier, ACataclysmGameMode::HighestDifficultyTier);
}

FString FCataclysmOpenDungeon::OpenTheSiege(UWorld* World, const TArray<FString>& Words)
{
	const int32 Floor = !Words.IsEmpty() && IsAWholeNumberInTheLine(Words[0]) ? FCString::Atoi(*Words[0]) : 0;
	if (Floor < 1 || Floor > UCataclysmSurgeScheduler::SiegeFloors)
	{
		return SiegeUsageText();
	}
	TArray<FString> AsAnyOther = Words;
	AsAnyOther[0] = UCataclysmRoster::NameFor(ECataclysmType::War).ToString();
	return OpenAs(World, AsAnyOther, ECataclysmDungeonPlace::WarField, Floor);
}

FString FCataclysmOpenDungeon::OpenTheSiegeCommander(UWorld* World, const TArray<FString>& Words)
{
	TArray<FString> OnHisFloor = {FString::FromInt(UCataclysmSurgeScheduler::SiegeFloors)};
	OnHisFloor.Append(Words);
	return OpenTheSiege(World, OnHisFloor).Replace(*SiegeUsageText(),
		*FString::Printf(TEXT("Write Cataclysm.SiegeCommander [tier %d to %d] [seed] yes."), ACataclysmGameMode::LowestDifficultyTier, ACataclysmGameMode::HighestDifficultyTier));
}

FString FCataclysmOpenDungeon::OpenAs(UWorld* World, const TArray<FString>& Words, ECataclysmDungeonPlace Place, int32 SiegeFloor)
{
	const bool bAPlace = Place != ECataclysmDungeonPlace::Carved;
	FRequest Request;
	const FString NotUnderstood = Read(Words, Request);
	if (!NotUnderstood.IsEmpty())
	{
		return bAPlace ? NotUnderstood.Replace(*UsageText(), SiegeFloor > 0 ? *SiegeUsageText() : *PlaceUsageText(Place)) : NotUnderstood;
	}

	UCataclysmGameInstance* Instance = World ? Cast<UCataclysmGameInstance>(World->GetGameInstance()) : nullptr;
	if (Instance == nullptr)
	{
		return TEXT("This world has no Cataclysm game instance, so there is nowhere for a run to live.");
	}

	// WHAT A WALK BUTTON IS REFUSED FOR IS ASKED BEFORE THE RUN IS TOUCHED. One refusal is left for after it: in the
	// capital, a trip whose records cannot be written (`ACataclysmGameMode::TravelTo`) is refused once the fresh run has
	// begun, and the answer says both. THE LEVEL'S OWN GAME MODE, found by walking the level as the Walk buttons find it.
	ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(World);
	ACataclysmCapitalGameMode* Capital = ACataclysmCapitalGameMode::InWorld(World);
	if (Mode == nullptr && Capital == nullptr)
	{
		return FCataclysmWalkFromTheScreen::NotADungeonLevelText();
	}
	if (Mode != nullptr && Mode->EmpireDungeonId != INDEX_NONE)
	{
		return FCataclysmWalkFromTheScreen::NoLeavingEarlyText(Mode->EmpireDungeonId);
	}

	// AND THE RUN IN PROGRESS IS NAMED BEFORE IT GOES. With none in progress there is nothing to ask about.
	const UCataclysmEmpireRun* InProgress = UCataclysmGameInstance::EmpireRunFor(World, /*bStartIfNone=*/false);
	if (InProgress != nullptr && !Request.bMayThrowTheRunAway)
	{
		return FString::Printf(TEXT("This would throw away the run in progress: %s. Nothing has changed. Add the word %s "
									"to do it."),
							   *TheRunThatWouldGo(*InProgress), OpenDungeonYesWord());
	}

	// A SEED FROM THE CLOCK WHEN NONE IS NAMED, as `UCataclysmGameInstance::GetOrBeginEmpireRun` takes one, and printed
	// either way, so the same floors can be opened again.
	const int32 Seed = Request.Seed.IsSet() ? Request.Seed.GetValue()
											: static_cast<int32>(FDateTime::Now().GetTicks() & 0x7FFFFFFF);
	UCataclysmEmpireRun* Run = Instance->BeginEmpireRunFacing(Seed, {Request.Cataclysm}, Request.Tier);
	const FString Begun = FString::Printf(TEXT("A fresh run, seed %d, difficulty tier %d, facing only %s."), Seed,
										  Run->DifficultyTier, *UCataclysmRoster::NameFor(Request.Cataclysm).ToString());

	const int32 DungeonId = DungeonToWalk(*Run, /*bNoHorde=*/bAPlace);
	if (bAPlace)
	{
		// MARKED BEFORE IT IS WALKED: its first floor is made as the walk begins, and a trip from the capital writes the run
		// down first.
		if (FCataclysmDungeon* Marked = Run->Dungeons.FindByPredicate(
				[DungeonId](const FCataclysmDungeon& Each) { return Each.DungeonId == DungeonId; }))
		{
			Marked->Place = Place;
			if (SiegeFloor > 0)
			{
				// WAR'S QUEST DUNGEON, GIVEN ITS EIGHT FLOORS AS A SAVED ONE OF BEFORE 2027-01-01 IS, which needs it off the field.
				Marked->Type = ECataclysmDungeonType::Quest;
				Marked->SubType = ECataclysmDungeonSubType::Siege;
				Marked->Place = ECataclysmDungeonPlace::Carved;
				Run->GiveOldSiegesEightFloors();
			}
			// AND ITS MODIFIERS ARE DRAWN AGAIN, out of those that work in the place.
			Run->GiveModifiers(*Marked);
		}
	}
	// IN THE CAPITAL THE WALK BEGINS ONCE THE TRIP IS OVER; here it has begun when `Walk` answers.
	Instance->PendingWalkFloor = Mode == nullptr ? FMath::Max(1, SiegeFloor) : 1;
	const FString Refusal = FCataclysmWalkFromTheScreen::Walk(Run, Mode, DungeonId, Capital);
	if (!Refusal.IsEmpty())
	{
		Instance->PendingWalkFloor = 1;
	}
	else if (Mode != nullptr && SiegeFloor > 1)
	{
		Mode->GoToFloor(SiegeFloor);
	}
	const FCataclysmDungeon* Dungeon = Run->FindDungeon(DungeonId);
	if (!Refusal.IsEmpty() || Dungeon == nullptr)
	{
		return Begun + TEXT(" ") + Refusal;
	}

	const TCHAR* Doing = Mode != nullptr ? TEXT("Walking") : TEXT("Travelling to");
	const FCataclysmCity* City = Run->Map != nullptr ? Run->Map->Find(Dungeon->CityId) : nullptr;
	return FString::Printf(TEXT("%s %s dungeon %d on %s, %d floors deep%s."), *Begun, Doing, DungeonId,
						   City != nullptr ? *City->Name : TEXT("no city"), Dungeon->Floors,
						   Dungeon->Place == ECataclysmDungeonPlace::VoidTown	 ? TEXT(", every floor a town")
							   : Dungeon->Place == ECataclysmDungeonPlace::WarField ? TEXT(", every floor a battlefield")
							   : Dungeon->Place == ECataclysmDungeonPlace::LavaIslands ? TEXT(", every floor islands in lava")
							   : Dungeon->Place == ECataclysmDungeonPlace::DeathVillage ? TEXT(", every floor a silent village")
																				 : TEXT(""));
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmOpenDungeon(
	TEXT("Cataclysm.OpenDungeon"),
	TEXT("Walk a dungeon of one Cataclysm at any difficulty tier: Cataclysm.OpenDungeon <cataclysm> [tier 1-8] [seed] "
		 "yes. It begins a fresh empire run that faces only that Cataclysm and walks the shallowest ordinary dungeon it "
		 "sent. THROWS AWAY THE RUN IN PROGRESS, so while there is one nothing happens without the word yes. Works in the "
		 "capital and in a dungeon level, and not while a walk is under way: there is no leaving a dungeon early."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			Ar.Log(FCataclysmOpenDungeon::Open(World, Args));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmVoidTown(
	TEXT("Cataclysm.VoidTown"),
	TEXT("Walk a dungeon of the Void whose floors are towns over a depth, as two in three ordinary dungeons of the Void "
		 "are: Cataclysm.VoidTown [tier 1-8] [seed] yes. Ordinary creatures and loot. Everything else is as "
		 "Cataclysm.OpenDungeon does it: IT THROWS AWAY THE RUN IN PROGRESS, and does nothing without the word yes while "
		 "there is one."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			Ar.Log(FCataclysmOpenDungeon::OpenAPlace(World, ECataclysmDungeonPlace::VoidTown, Args));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmWarField(
	TEXT("Cataclysm.WarField"),
	TEXT("Walk a dungeon of War whose floors are the battlefield before the city, as two in three of its ordinary dungeons "
		 "are: Cataclysm.WarField [tier 1-8] [seed] yes. Ordinary creatures and loot. Everything else is as "
		 "Cataclysm.OpenDungeon does it: IT THROWS AWAY THE RUN IN PROGRESS, and does nothing without the word yes while "
		 "there is one."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			Ar.Log(FCataclysmOpenDungeon::OpenAPlace(World, ECataclysmDungeonPlace::WarField, Args));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmSiegeCommander(
	TEXT("Cataclysm.SiegeCommander"),
	TEXT("Fight the Siege Commander, the boss of War's Quest dungeon, on his own field: Cataclysm.SiegeCommander [tier 1-8] "
		 "[seed] yes. It is the last of the siege's eight floors, as Cataclysm.WarSiege 8 opens it. Everything else is as Cataclysm.OpenDungeon does it: IT THROWS "
		 "AWAY THE RUN IN PROGRESS, and does nothing without the word yes while there is one."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			Ar.Log(FCataclysmOpenDungeon::OpenTheSiegeCommander(World, Args));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmWarSiege(
	TEXT("Cataclysm.WarSiege"),
	TEXT("Walk War's Quest dungeon, the siege, from any of its eight floors: 1 to 3 its army, 4 to 7 its weapons, 8 its "
		 "commander. Cataclysm.WarSiege <floor 1-8> [tier 1-8] [seed] yes. Everything else is as Cataclysm.OpenDungeon does "
		 "it: IT THROWS AWAY THE RUN IN PROGRESS, and does nothing without the word yes while there is one."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			Ar.Log(FCataclysmOpenDungeon::OpenTheSiege(World, Args));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmLavaIslands(
	TEXT("Cataclysm.LavaIslands"),
	TEXT("Walk a dungeon of Demonic whose floors are islands in lava, as two in three of its ordinary dungeons are: "
		 "Cataclysm.LavaIslands [tier 1-8] [seed] yes. Ordinary creatures and loot. Everything else is as "
		 "Cataclysm.OpenDungeon does it: IT THROWS AWAY THE RUN IN PROGRESS, and does nothing without the word yes while "
		 "there is one."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			Ar.Log(FCataclysmOpenDungeon::OpenAPlace(World, ECataclysmDungeonPlace::LavaIslands, Args));
		}));

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmSilentVillage(
	TEXT("Cataclysm.SilentVillage"),
	TEXT("Walk a dungeon of Death whose floors are its silent village at night, as two in three of its ordinary dungeons are: "
		 "Cataclysm.SilentVillage [tier 1-8] [seed] yes. Ordinary creatures and loot. Everything else is as "
		 "Cataclysm.OpenDungeon does it: IT THROWS AWAY THE RUN IN PROGRESS, and does nothing without the word yes while "
		 "there is one. (Cataclysm.DeathVillage only raises one floor in the sandbox, without a dungeon.)"),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
		{
			Ar.Log(FCataclysmOpenDungeon::OpenAPlace(World, ECataclysmDungeonPlace::DeathVillage, Args));
		}));
