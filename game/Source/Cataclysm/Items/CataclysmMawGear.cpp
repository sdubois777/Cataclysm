// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmMawGear.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "Character/CataclysmClassStats.h"
#include "Character/CataclysmPassiveTree.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

const TCHAR* UCataclysmMawGear::EatsGearPercentStat = TEXT("eats_dropped_gear_percent");
TOptional<float> UCataclysmMawGear::RollForTests;

int32 UCataclysmMawGear::PointsFor(ECataclysmRarity Rarity)
{
	return FMath::Max(0, static_cast<int32>(Rarity) - static_cast<int32>(ECataclysmRarity::Legendary) + 1);
}

bool UCataclysmMawGear::Counts(const ACataclysmPlayerState* State)
{
	return State
		&& UCataclysmPassiveTree::ClassChosenFor(UCataclysmPassiveTree::LoadNodeTable(), State->GetPassiveAllocation(),
												 FName(TEXT("Void")))
			== TEXT("The Maw");
}

float UCataclysmMawGear::ChancePercent(const ACataclysmPlayerState* State)
{
	const UCataclysmAbilitySystemComponent* System = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	return System ? System->StatForSkill(FName(EatsGearPercentStat), FGameplayTagContainer(), 0.0f) : 0.0f;
}

bool UCataclysmMawGear::EatsTheDrop(UWorld* World, const FCataclysmItem& Item, const UDataTable* Bases,
									const UDataTable* Affixes)
{
	ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
	if (!World || !UCataclysmItemValues::RarityOf(Item.EnchantmentCount, Item.Affixes.Num(), Rarity))
	{
		return false;
	}
	if (const ACataclysmDungeonGameMode* Floors = ACataclysmDungeonGameMode::InWorld(World);
		Floors && Floors->IsBuildingASavedFloor())
	{
		return false;
	}
	const int32 Points = PointsFor(Rarity);
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); Points > 0 && It; ++It)
	{
		ACataclysmPlayerState* State = It->IsValid() ? (*It)->GetPlayerState<ACataclysmPlayerState>() : nullptr;
		const float Chance = Counts(State) ? ChancePercent(State) : 0.0f;
		if (Chance > 0.0f && (RollForTests.IsSet() ? RollForTests.GetValue() : FMath::FRand()) * 100.0f < Chance)
		{
			const TArray<FString> Names = FCataclysmAttributePoints::Names();
			State->EatAttributePoints(Names[FMath::RandHelper(Names.Num())], Points,
									  UCataclysmItemName::NameOf(Item, Bases, Affixes));
			return true;
		}
	}
	return false;
}

FString UCataclysmMawGear::SheetText(const ACataclysmPlayerState* State, const FString& Attribute)
{
	const int32 Spent = State ? State->GetSpentAttributePoints().PointsIn(Attribute) : 0;
	const int32 Eaten = State ? State->AttributePointsThatCount().PointsIn(Attribute) - Spent : 0;
	return FString::Printf(TEXT("%s %d"), *Attribute, Spent)
		+ (Eaten > 0 ? FString::Printf(TEXT(" + %d eaten"), Eaten) : FString());
}

FString UCataclysmMawGear::DisplayLine(const UAbilitySystemComponent* Holder)
{
	const ACataclysmPlayerState* State = Holder ? Cast<ACataclysmPlayerState>(Holder->GetOwnerActor()) : nullptr;
	const UWorld* World = State ? State->GetWorld() : nullptr;
	return World ? State->GearEatenLineAt(World->GetTimeSeconds()) : FString();
}
