// Copyright Stephen Dubois. All Rights Reserved.

#include "Save/CataclysmKeptCampaign.h"

#include "Cataclysm.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Engine/World.h"
#include "Interface/CataclysmCharacterSelectWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Player/CataclysmGameInstance.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveWriter.h"

UCataclysmKeptCampaign* UCataclysmKeptCampaign::In(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UCataclysmKeptCampaign>() : nullptr;
}

bool UCataclysmKeptCampaign::IsKeptIn(const UObject* WorldContext)
{
	const UCataclysmKeptCampaign* Kept = In(WorldContext);
	return Kept && Kept->CharacterId.IsValid();
}

bool UCataclysmKeptCampaign::Keep()
{
	if (CharacterId.IsValid())
	{
		return true;
	}

	UWorld* World = GetWorld();
	UCataclysmSaveWriter* Writer = UCataclysmSaveWriter::In(World);
	Instance = UCataclysmGameInstance::In(World);
	if (!Writer || !Instance.IsValid())
	{
		return false;
	}

	GoldPickedUpBefore = Instance->GoldPickedUpThisWalk;
	const ACataclysmDungeonGameMode* Floors = ACataclysmDungeonGameMode::InWorld(World);
	bInAWalk = Floors && Floors->EmpireDungeonId != INDEX_NONE;
	CharacterId = Writer->HandOver(/*bWithItsFloor=*/bInAWalk);
	return CharacterId.IsValid();
}

bool UCataclysmKeptCampaign::GiveBack()
{
	if (!Instance.IsValid() || !CharacterId.IsValid())
	{
		return false;
	}

	Instance->PendingCharacterId = CharacterId; // A kept campaign's: the next level loads this character.
	LevelAsked = bInAWalk ? UCataclysmCharacterSelectWidget::DungeonMap : UCataclysmCharacterSelectWidget::CapitalMap;
	UE_LOG(LogCataclysm, Log, TEXT("The campaign comes back: character %s is loaded again in %s, as it was when it was kept."),
		   *CharacterId.ToString(EGuidFormats::Digits), *LevelAsked);
	if (!GIsAutomationTesting)
	{
		UGameplayStatics::OpenLevel(GetWorld(), FName(*LevelAsked));
	}
	return true;
}

void UCataclysmKeptCampaign::Deinitialize()
{
	// WHAT WAS PLAYED WHILE THE CAMPAIGN WAS KEPT GOES WITH ITS LEVEL: the run, the account record with the gold and the
	// empire upgrade points it gained -- never written, so the next reader reads the slot -- and the account of a walk's
	// days away, which the capital would say on arrival. The count of a walk's gold is the kept walk's again.
	if (CharacterId.IsValid() && Instance.IsValid())
	{
		Instance->EmpireRun = nullptr;
		Instance->HeldAccount = nullptr;
		Instance->PlayLoopAwayAccount.Reset();
		Instance->GoldPickedUpThisWalk = GoldPickedUpBefore;
		UE_LOG(LogCataclysm, Log, TEXT("The level ended with a campaign kept, so nothing that was played in it goes on."));
	}
	Super::Deinitialize();
}
