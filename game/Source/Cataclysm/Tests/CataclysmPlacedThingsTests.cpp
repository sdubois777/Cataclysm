// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmRiftAltarCharacter.h"
#include "Character/CataclysmRiftCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Dungeon/CataclysmFloorObject.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmPlacedThingLook.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmDroppedItem.h"
#include "Misc/ScopeExit.h"
#include "NavAreas/NavArea_Obstacle.h"
#include "NavModifierComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/UObjectIterator.h"

/**
 * THE MODELS OF THE THINGS RULES PLACE ON A FLOOR. The owner, 2026-12-23: "All dungeon modifiers and enemy modifiers that
 * rely on putting in an asset need to actually have an asset made for them."
 *
 * THESE TESTS WEAR THE ENGINE'S BASIC SHAPES through rows of their own, so they check every state in a checkout that has
 * none of the models; which models are missing is `EveryThingHasItsModels`'s to say.
 */
namespace CataclysmPlacedThingsTest
{
	using EState = ECataclysmPlacedState;
	using Effects = UCataclysmDungeonModifierEffects;

	constexpr uint8 Standing =
		CataclysmSeenIn(EState::Unused) | CataclysmSeenIn(EState::Awake) | CataclysmSeenIn(EState::Damaged);
	constexpr uint8 Always = Standing | CataclysmSeenIn(EState::Gone) | CataclysmSeenIn(EState::Other);

	FCataclysmPlacedPart Shape(const TCHAR* Name, uint8 SeenIn)
	{
		FCataclysmPlacedPart Part;
		Part.Path = FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name);
		Part.SeenIn = SeenIn;
		return Part;
	}

	/** A thing whole as a cube, broken as a plane, with a sphere that rises 100 cm in one second once it is gone. */
	FCataclysmPlacedThing AThing(const TCHAR* Name)
	{
		FCataclysmPlacedThing Thing;
		Thing.Name = FName(Name);
		Thing.HeightCm = 250.0f;
		Thing.WidthCm = 200.0f;
		const float Life[] = {0.5f, 1.0f, 0.75f, 0.0f, 0.25f};
		FMemory::Memcpy(Thing.Life, Life, sizeof(Life));
		Thing.Parts.Add(Shape(TEXT("Cube"), Standing));
		Thing.Parts.Add(Shape(TEXT("Plane"), CataclysmSeenIn(EState::Gone) | CataclysmSeenIn(EState::Other)));
		FCataclysmPlacedPart& Ball = Thing.Parts.Add_GetRef(Shape(TEXT("Sphere"), Always));
		FCataclysmPlacedMove Rises;
		Rises.By = FCataclysmPlacedMove::EBy::Gone;
		Rises.Seconds = 1.0f;
		Rises.Moved = FVector(0.0f, 0.0f, 100.0f);
		Ball.Moves.Add(Rises);
		return Thing;
	}

	bool Seen(const UCataclysmPlacedThingLook* Look, int32 Part)
	{
		const UStaticMeshComponent* Mesh = Look ? Look->PartMesh(Part) : nullptr;
		return Mesh && Mesh->IsVisible();
	}

	TArray<ACataclysmPlacedWreck*> Wrecks(const UWorld* World)
	{
		TArray<ACataclysmPlacedWreck*> Out;
		for (TActorIterator<ACataclysmPlacedWreck> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				Out.Add(*It);
			}
		}
		return Out;
	}

	int32 Objects(const UWorld* World)
	{
		int32 Out = 0;
		for (TActorIterator<ACataclysmFloorObject> It(World); It; ++It)
		{
			Out += IsValid(*It) ? 1 : 0;
		}
		return Out;
	}

	/** A world with a possessed player and a floor that carries these rows and no creatures. */
	struct FPlacedThingsScene
	{
		explicit FPlacedThingsScene(FAutomationTestBase& Test, const TArray<FName>& Rows, int32 Seed = 1)
			: World(CataclysmTestWorld::MakeWorldThatHasBegunPlay())
		{
			if (!Test.TestNotNull(TEXT("a test world was created"), World))
			{
				return;
			}
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			ACataclysmPlayerCharacter* Character =
				World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
			Mode->EnemyScale = 0.0f;
			Mode->DungeonSeed = Seed;
			Mode->DungeonModifiers = Rows;
			Mode->StartPlay();
			bReady = Test.TestTrue(TEXT("the floor was reached"), Mode->GoToFloor(1))
				&& Test.TestNotNull(TEXT("and is built"), Mode->CurrentFloor.Get());
		}
		~FPlacedThingsScene()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		UWorld* World = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		bool bReady = false;
	};
}

// EVERY ROW IS WHOLE: it says what places it, a rule or a class that exists; every state it can be in shows something; and
// its files keep to the names the models are made under. AND WHICH MODELS ARE STILL MISSING IS SAID IN THE RUN'S LAST LINES.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsRowsTest, "Cataclysm.PlacedThings.EveryThingHasItsModels",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsRowsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	TSet<FName> Classes;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		if (It->IsChildOf(ACataclysmFloorSourceCharacter::StaticClass()))
		{
			Classes.Add(It->GetFName());
		}
	}
	TSet<FName> Names;
	TSet<FString> PlacedBy;
	TArray<FString> Missing;
	for (const FCataclysmPlacedRow& Row : FCataclysmPlacedThings::All())
	{
		const FString Name = Row->Name.ToString();
		TestFalse(FString::Printf(TEXT("%s stands once"), *Name), Names.Contains(Row->Name));
		Names.Add(Row->Name);
		const FString By = Row->Creature.ToString() + Row->Rule.ToString() + Row->Kind.ToString();
		TestFalse(FString::Printf(TEXT("%s is placed by something no other row names"), *Name), PlacedBy.Contains(By));
		PlacedBy.Add(By);
		TestTrue(FString::Printf(TEXT("%s is placed by a rule or is a creature, and not both"), *Name),
				 Row->Rule.IsNone() != Row->Creature.IsNone());
		if (!Row->Creature.IsNone())
		{
			TestTrue(FString::Printf(TEXT("%s names a floor source"), *Name), Classes.Contains(Row->Creature));
		}
		for (const EState State : {EState::Unused, EState::Awake, EState::Damaged, EState::Gone})
		{
			TestTrue(FString::Printf(TEXT("%s shows something in state %d"), *Name, static_cast<int32>(State)),
					 Row->Parts.ContainsByPredicate([State](const FCataclysmPlacedPart& Part)
					 {
						 return (Part.SeenIn & CataclysmSeenIn(State)) != 0;
					 }));
		}
		for (const FCataclysmPlacedPart& Part : Row->Parts)
		{
			TestTrue(FString::Printf(TEXT("%s: %s is a model of its own"), *Name, *Part.Path),
					 Part.Path.StartsWith(TEXT("/Game/Models/")) && Part.Path.Contains(TEXT("_") + Name + TEXT("_")));
		}
		if (!Row->HasItsModels())
		{
			Missing.Add(Name);
		}
	}
	TestTrue(TEXT("there are rows"), Names.Num() > 0);
	if (Missing.Num() > 0)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(
			TEXT("%d of %d placed things have no model in the game yet: %s"), Missing.Num(), Names.Num(),
			*FString::Join(Missing, TEXT(", "))));
	}
	return true;
}

// WHAT IS SEEN IN EACH STATE, THE SIGN OF LIFE, AND A MOVEMENT THAT TAKES ITS TIME. No part collides with anything.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsStatesTest,
								 "Cataclysm.PlacedThings.EachStateShowsItsOwnPartsAndLife",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsStatesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FCataclysmPlacedThings::FScopedRows Rows({AThing(TEXT("Thing"))});
	AActor* Thing = World->SpawnActor<ACataclysmFloorObject>(FVector(300.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	UCataclysmPlacedThingLook* Look =
		UCataclysmPlacedThingLook::PutOn(*Thing, FCataclysmPlacedThings::All()[0], /*FloorBelowCm=*/50.0f);
	if (!TestNotNull(TEXT("it has a look"), Look))
	{
		return false;
	}
	TestTrue(TEXT("which is drawn"), Look->IsShown());
	TestEqual(TEXT("on the floor below its middle"), static_cast<float>(Look->GetComponentLocation().Z), -50.0f, 0.01f);
	TestTrue(TEXT("unused it is whole"), Seen(Look, 0) && !Seen(Look, 1) && Seen(Look, 2));
	TestEqual(TEXT("with a little life"), Look->Life(), 0.5f);
	TestFalse(TEXT("and nothing of it moves"), Look->IsComponentTickEnabled());

	Look->SetState(EState::Awake);
	Look->Advance(UCataclysmPlacedThingLook::LifeChangesInSeconds);
	TestEqual(TEXT("awake it has all its life"), Look->Life(), 1.0f);

	Look->SetState(EState::Gone);
	TestTrue(TEXT("broken it lies flat"), !Seen(Look, 0) && Seen(Look, 1) && Seen(Look, 2));
	TestTrue(TEXT("and something of it moves"), Look->IsComponentTickEnabled());
	Look->Advance(0.5f);
	TestEqual(TEXT("half a second in, a quarter of the way"),
			  static_cast<float>(Look->PartMesh(2)->GetRelativeLocation().Z), 25.0f, 0.1f);
	Look->Advance(0.6f);
	TestEqual(TEXT("then all of it"), static_cast<float>(Look->PartMesh(2)->GetRelativeLocation().Z), 100.0f, 0.1f);
	TestEqual(TEXT("and no life"), Look->Life(), 0.0f);
	const TArray<float>& Data = Look->PartMesh(1)->GetCustomPrimitiveData().Data;
	TestTrue(TEXT("which its material is told"),
			 Data.IsValidIndex(UCataclysmPlacedThingLook::LifeDataIndex)
				 && Data[UCataclysmPlacedThingLook::LifeDataIndex] == 0.0f);
	TestFalse(TEXT("and it rests"), Look->IsComponentTickEnabled());
	for (int32 Part = 0; Part < 3; ++Part)
	{
		TestEqual(TEXT("no part collides"), Look->PartMesh(Part)->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		TestFalse(TEXT("nor closes a way"), Look->PartMesh(Part)->CanEverAffectNavigation());
	}
	return true;
}

// A RULE'S COUNT MOVES EACH PART IN ITS OWN SHARE OF IT, and a thing that is gone counts as the row says.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsProgressTest,
								 "Cataclysm.PlacedThings.ARulesCountMovesTheParts",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsProgressTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FCataclysmPlacedThing Coffin;
	Coffin.Name = TEXT("Coffin");
	Coffin.ProgressWhenGone = 1.0f;
	for (int32 Band = 0; Band < 2; ++Band)
	{
		FCataclysmPlacedPart& Part = Coffin.Parts.Add_GetRef(Shape(TEXT("Cube"), Always));
		FCataclysmPlacedMove Falls;
		Falls.By = FCataclysmPlacedMove::EBy::Progress;
		Falls.Starts = 0.5f * Band;
		Falls.Ends = 0.5f * (Band + 1);
		Falls.Moved = FVector(80.0f, 0.0f, 0.0f);
		Part.Moves.Add(Falls);
	}
	const FCataclysmPlacedThings::FScopedRows Rows({Coffin});
	AActor* Thing = World->SpawnActor<ACataclysmFloorObject>(FVector::ZeroVector, FRotator::ZeroRotator);
	UCataclysmPlacedThingLook* Look = UCataclysmPlacedThingLook::PutOn(*Thing, FCataclysmPlacedThings::All()[0], 0.0f);
	if (!TestNotNull(TEXT("it has a look"), Look))
	{
		return false;
	}
	const auto Fallen = [Look](int32 Band) { return static_cast<float>(Look->PartMesh(Band)->GetRelativeLocation().X); };
	Look->SetProgress(0.5f, /*bAtOnce=*/true);
	TestEqual(TEXT("at half, the first band has fallen"), Fallen(0), 80.0f, 0.1f);
	TestEqual(TEXT("and the second has not"), Fallen(1), 0.0f, 0.1f);
	Look->SetState(EState::Gone, /*bAtOnce=*/true);
	TestEqual(TEXT("gone, the second has too"), Fallen(1), 80.0f, 0.1f);
	return true;
}

// WITHOUT ITS FILES A THING IS AS IT WAS: the grey cylinder stays, no wreck is left, and an object's name is where it was.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsMissingTest,
								 "Cataclysm.PlacedThings.WithoutItsModelsAThingIsAsItWas",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsMissingTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	FCataclysmPlacedThing Altar = AThing(TEXT("Altar"));
	Altar.Creature = TEXT("CataclysmRiftAltarCharacter");
	Altar.Parts.Add(Shape(TEXT("ThereIsNoSuchShape"), CataclysmSeenIn(EState::Gone)));
	FCataclysmPlacedThing Totem = AThing(TEXT("Totem"));
	Totem.Rule = FName(Effects::GrimTotemsKey);
	Totem.Parts.Add(Shape(TEXT("ThereIsNoSuchShape"), CataclysmSeenIn(EState::Gone)));
	const FCataclysmPlacedThings::FScopedRows Rows({Altar, Totem});

	FPlacedThingsScene Scene(*this, {FName(Effects::GrimTotemsKey)});
	if (!Scene.bReady || !TestTrue(TEXT("a totem stands"), Scene.Mode->GrimTotemsNow().Num() > 0))
	{
		return false;
	}
	ACataclysmFloorObject* Object = Scene.Mode->GrimTotemsNow()[0];
	TestNull(TEXT("the totem has no look"), Object->Look.Get());
	TestEqual(TEXT("and its name is where it was"), Object->NameHeight(), ACataclysmFloorObject::NameHeightCm);
	TestTrue(TEXT("it can be used"), Scene.Mode->ChooseAtFloorObject(Object, FName(Effects::GrimTotemsCleanse)));

	ACataclysmRiftAltarCharacter* Creature =
		Scene.World->SpawnActor<ACataclysmRiftAltarCharacter>(FVector(0.0f, 0.0f, 5000.0f), FRotator::ZeroRotator);
	TestNull(TEXT("the altar has no look"), Creature->GetLook());
	TInlineComponentArray<UStaticMeshComponent*> Bodies(Creature);
	TestTrue(TEXT("and wears the cylinder"), Bodies.Num() == 1 && Bodies[0]->IsVisible());
	Creature->HandleDeath();
	TestEqual(TEXT("neither leaves a wreck"), Wrecks(Scene.World).Num(), 0);
	return true;
}

// A THING WITH HEALTH: its model stands in for the cylinder at its own size, a blow wakes it, below half its health it is
// damaged, and its death leaves a wreck that is no creature, blocks nothing and goes with the floor.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsBreaksTest,
								 "Cataclysm.PlacedThings.AThingWithHealthIsDamagedAndLeavesItsWreck",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsBreaksTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FCataclysmPlacedThing Row = AThing(TEXT("Altar"));
	Row.Creature = TEXT("CataclysmRiftAltarCharacter");
	const FCataclysmPlacedThings::FScopedRows Rows({Row});

	ACataclysmRiftAltarCharacter* Altar =
		World->SpawnActor<ACataclysmRiftAltarCharacter>(FVector(0.0f, 0.0f, 80.0f), FRotator::ZeroRotator);
	const UCataclysmPlacedThingLook* Look = Altar ? Altar->GetLook() : nullptr;
	if (!TestNotNull(TEXT("it has a look"), Look))
	{
		return false;
	}
	int32 Drawn = 0;
	for (const UStaticMeshComponent* Mesh : TInlineComponentArray<UStaticMeshComponent*>(Altar))
	{
		Drawn += Mesh->IsVisible() && Mesh->GetAttachParent() != Look ? 1 : 0;
	}
	TestEqual(TEXT("and no cylinder"), Drawn, 0);
	TestEqual(TEXT("on the floor"), static_cast<float>(Look->GetComponentLocation().Z), 0.0f, 0.5f);
	Altar->SetActorScale3D(FVector(2.0f));
	TestEqual(TEXT("at its own size, whatever the creature's"),
			  static_cast<float>(Look->PartMesh(0)->GetComponentScale().X), 1.0f, 0.001f);
	Altar->SetActorScale3D(FVector(1.0f));

	Altar->SetHealth(1000.0f);
	TestEqual(TEXT("whole"), Look->State(), EState::Unused);
	UAbilitySystemComponent* Abilities = Altar->GetAbilitySystemComponent();
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const float Most = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	Abilities->SetNumericAttributeBase(Health, 0.9f * Most);
	TestEqual(TEXT("a blow wakes it"), Look->State(), EState::Awake);
	Abilities->SetNumericAttributeBase(Health, 0.4f * Most);
	TestEqual(TEXT("below half it is damaged"), Look->State(), EState::Damaged);

	const float Yaw = static_cast<float>(Look->GetComponentRotation().Yaw);
	Altar->HandleDeath();
	const TArray<ACataclysmPlacedWreck*> Left = Wrecks(World);
	if (!TestEqual(TEXT("its death leaves one wreck"), Left.Num(), 1))
	{
		return false;
	}
	const UCataclysmPlacedThingLook* Lies = Left[0]->Look;
	TestEqual(TEXT("broken"), Lies->State(), EState::Gone);
	TestTrue(TEXT("lying flat"), !Seen(Lies, 0) && Seen(Lies, 1));
	TestEqual(TEXT("where it stood"), static_cast<float>(FVector::Dist(Lies->GetComponentLocation(), FVector::ZeroVector)),
			  0.0f, 0.5f);
	TestEqual(TEXT("turned as it was"), static_cast<float>(Lies->GetComponentRotation().Yaw), Yaw, 0.1f);
	TestTrue(TEXT("and it stays"), Left[0]->GetLifeSpan() == 0.0f);
	for (const UActorComponent* Each : Left[0]->GetComponents())
	{
		const UPrimitiveComponent* Solid = Cast<UPrimitiveComponent>(Each);
		TestFalse(TEXT("it blocks nothing"), Solid && Solid->GetCollisionEnabled() != ECollisionEnabled::NoCollision);
	}

	// A HORDE ARENA PUTS THE NEXT ONE ON THE SAME CELL.
	Altar = World->SpawnActor<ACataclysmRiftAltarCharacter>(FVector(0.0f, 0.0f, 80.0f), FRotator::ZeroRotator);
	TestEqual(TEXT("a new thing clears its place"), Wrecks(World).Num(), 0);
	Altar->HandleDeath();
	TestEqual(TEXT("and leaves its own"), Wrecks(World).Num(), 1);
	UCataclysmFloorContents::ClearTheFloor(*World);
	TestEqual(TEXT("which goes with the floor"), Wrecks(World).Num(), 0);
	return true;
}

// WHAT A CHOICE USES UP STAYS TO BE SEEN, EACH OF ITS TWO WAYS, and is nothing to click. A LOAD LAYS IT DOWN AGAIN from what
// every save already holds, resting at once.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsUsedTest,
								 "Cataclysm.PlacedThings.WhatAChoiceUsesUpStaysAndALoadLaysItDownAgain",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsUsedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	const FName Rule(Effects::GrimTotemsKey);
	FCataclysmPlacedThing Row = AThing(TEXT("Totem"));
	Row.Rule = Rule;
	Row.OtherChoice = FName(Effects::GrimTotemsCleanse);
	const FCataclysmPlacedThings::FScopedRows Rows({Row});
	FPlacedThingsScene Scene(*this, {Rule});
	if (!Scene.bReady || !TestEqual(TEXT("two totems stand"), Scene.Mode->GrimTotemsNow().Num(), 2))
	{
		return false;
	}
	ACataclysmFloorObject* First = Scene.Mode->GrimTotemsNow()[0];
	ACataclysmFloorObject* Second = Scene.Mode->GrimTotemsNow()[1];
	const FVector At[] = {First->GetActorLocation(), Second->GetActorLocation()};
	TestEqual(TEXT("its name is over its model"), First->NameHeight(),
			  Row.HeightCm + ACataclysmFloorObject::NameAboveTheModelCm);

	TestFalse(TEXT("a choice it does not offer"), Scene.Mode->ChooseAtFloorObject(First, TEXT("Nothing")));
	TestEqual(TEXT("leaves it standing"), Wrecks(Scene.World).Num(), 0);
	TestTrue(TEXT("the first is embraced"), Scene.Mode->ChooseAtFloorObject(First, FName(Effects::GrimTotemsEmbrace)));
	TestTrue(TEXT("the second is cleansed"), Scene.Mode->ChooseAtFloorObject(Second, FName(Effects::GrimTotemsCleanse)));

	const auto Both = [&](const TCHAR* When, bool bRests)
	{
		TestEqual(FString::Printf(TEXT("%s: nothing is left to click"), When), Objects(Scene.World), 0);
		TestEqual(FString::Printf(TEXT("%s: both can be seen"), When), Wrecks(Scene.World).Num(), 2);
		const EState As[] = {EState::Gone, EState::Other};
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const ACataclysmPlacedWreck* Wreck = ACataclysmPlacedWreck::Of(Scene.World, Rule, Index);
			if (TestNotNull(FString::Printf(TEXT("%s: totem %d's"), When, Index), Wreck))
			{
				TestEqual(FString::Printf(TEXT("%s: totem %d as it was used"), When, Index), Wreck->Look->State(), As[Index]);
				TestEqual(FString::Printf(TEXT("%s: totem %d where it stood"), When, Index),
						  static_cast<float>(FVector::Dist(Wreck->GetActorLocation(), At[Index])), 0.0f, 1.0f);
				TestEqual(FString::Printf(TEXT("%s: totem %d moves"), When, Index), Wreck->Look->IsComponentTickEnabled(),
						  !bRests);
			}
		}
	};
	Both(TEXT("used"), /*bRests=*/false);

	const FCataclysmSavedFloorChoices Choices = Scene.Mode->FloorChoicesNow();
	const TArray<FCataclysmSavedUsedObject> Used = Scene.Mode->UsedFloorObjectsNow();
	TestTrue(TEXT("the floor is built again"), Scene.Mode->GoToFloor(1));
	TestEqual(TEXT("with no wrecks"), Wrecks(Scene.World).Num(), 0);
	TestEqual(TEXT("and both totems"), Objects(Scene.World), 2);
	Scene.Mode->RestoreFloorChoices(Choices, Used);
	Both(TEXT("loaded"), /*bRests=*/true);
	return true;
}

// A RIFT IS AWAKE FROM ITS FIRST HUNTER ON AND WIDENS AS IT AGES; one destroyed before a save lies there after the load, and
// the one that stood stands. The boss's rung does not enlarge the model.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsRiftTest,
								 "Cataclysm.PlacedThings.ARiftWidensAndALoadLaysDownTheDestroyedOne",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsRiftTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	FCataclysmPlacedThing Row = AThing(TEXT("Rift"));
	Row.Creature = TEXT("CataclysmRiftCharacter");
	const FCataclysmPlacedThings::FScopedRows Rows({Row});
	FPlacedThingsScene Scene(*this, {FName(Effects::AbyssalRiftsKey)});
	const auto LookOf = [&Scene](int32 Index)
	{
		const ACataclysmFloorSourceCharacter* Rift =
			Cast<ACataclysmFloorSourceCharacter>(Scene.Mode->AbyssalRiftsNow()[Index]);
		return Rift ? Rift->GetLook() : nullptr;
	};
	if (!Scene.bReady || !TestTrue(TEXT("rifts stand"), Scene.Mode->AbyssalRiftsNow().Num() >= 2)
		|| !TestNotNull(TEXT("with a look"), LookOf(0)))
	{
		return false;
	}
	TestEqual(TEXT("a boss's rung does not enlarge it"),
			  static_cast<float>(LookOf(0)->PartMesh(0)->GetComponentScale().X), 1.0f, 0.001f);
	TestEqual(TEXT("it stands on the floor"), static_cast<float>(LookOf(0)->GetComponentLocation().Z),
			  static_cast<float>(Scene.Mode->CurrentFloor->ExitWorld().Z), 1.0f);

	const float Beat = ACataclysmDungeonGameMode::SecondsBetweenWaveChecks;
	const auto Beats = [&Scene, Beat](float Seconds)
	{
		for (float Passed = 0.0f; Passed < Seconds; Passed += Beat)
		{
			Scene.Mode->Tick(Beat);
		}
	};
	const int32 Before = static_cast<int32>(LookOf(0)->State());
	Beats(Effects::AbyssalRiftsSecondsBetweenHunters - 1.0f);
	TestEqual(TEXT("asleep until its first hunter"), static_cast<int32>(LookOf(0)->State()), Before);
	Beats(2.0f);
	TestEqual(TEXT("then awake"), LookOf(0)->State(), EState::Awake);
	const float Early = LookOf(0)->Progress();
	Beats(5.0f);
	TestTrue(TEXT("and wider with every second"), Early > 0.0f && LookOf(0)->Progress() > Early);

	const FVector At = Scene.Mode->AbyssalRiftsNow()[0]->GetActorLocation();
	Scene.Mode->AbyssalRiftsNow()[0]->HandleDeath();
	const FCataclysmSavedFloorRuleState Saved = Scene.Mode->FloorRuleStateNow();
	TestTrue(TEXT("the floor is built again"), Scene.Mode->GoToFloor(1));
	TestEqual(TEXT("with no wrecks"), Wrecks(Scene.World).Num(), 0);
	Scene.Mode->RestoreFloorRuleState(Saved);
	const TArray<ACataclysmPlacedWreck*> Left = Wrecks(Scene.World);
	if (TestEqual(TEXT("the destroyed one lies there"), Left.Num(), 1))
	{
		TestEqual(TEXT("where it stood"), static_cast<float>(FVector::Dist2D(Left[0]->GetActorLocation(), At)), 0.0f, 1.0f);
		TestEqual(TEXT("broken"), Left[0]->Look->State(), EState::Gone);
		TestFalse(TEXT("and at rest"), Left[0]->Look->IsComponentTickEnabled());
	}
	return true;
}

// ALTARS AT THE WAY OUT STAND BESIDE THE STAIRS, EACH ON A CELL OF ITS OWN, AND NONE ON THE WAY THE PLAYER COMES. Three rows
// put one there; twelve floors.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsExitTest,
								 "Cataclysm.PlacedThings.TheAltarsAtTheWayOutStandBesideTheStairs",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsExitTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	const FName Rules[] = {FName(Effects::ForcedTithesKey), FName(Effects::PactOfTemptationKey),
						   FName(Effects::SanctionedPassageKey)};
	for (int32 Seed = 1; Seed <= 12; ++Seed)
	{
		FPlacedThingsScene Scene(*this, TArray<FName>(Rules, UE_ARRAY_COUNT(Rules)), Seed);
		if (!Scene.bReady)
		{
			return false;
		}
		const FCataclysmFloorPlan& Plan = Scene.Mode->CurrentFloor->GetPlan();
		const TArray<int32> Walked = CataclysmFloorDistancesFrom(Plan, Plan.Entrance);
		const int32 ToTheStairs = Walked[Plan.IndexOf(Plan.Exit)];
		TSet<FIntPoint> Taken;
		for (const FName& Rule : Rules)
		{
			const FIntPoint Cell = Scene.Mode->CurrentFloor->CellOfWorld(Scene.Mode->ExitAltarWorld(Rule));
			const FString Which = FString::Printf(TEXT("seed %d, %s"), Seed, *Rule.ToString());
			const FIntPoint Off = Cell - Plan.Exit;
			TestTrue(Which + TEXT(": beside the stairs"),
					 FMath::Max(FMath::Abs(Off.X), FMath::Abs(Off.Y)) == 1 && Plan.IsFloor(Cell));
			TestFalse(Which + TEXT(": on a cell of its own"), Taken.Contains(Cell));
			Taken.Add(Cell);
		}
		// THE STAIRS ARE STEPPED ON FROM A CELL ONE STEP NEARER THE ENTRANCE: one of them at least stays free.
		int32 FreeWays = 0;
		for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
		{
			const FIntPoint Cell = Plan.Exit + Step;
			FreeWays += Plan.IsFloor(Cell) && Walked[Plan.IndexOf(Cell)] == ToTheStairs - 1 && !Taken.Contains(Cell) ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("seed %d: the way to the stairs is free"), Seed), FreeWays > 0);
	}
	return true;
}

// A THING IS AS WIDE AS IT LOOKS: walkers stop at it, shots and the cursor pass it, the ground under it is walked round, the
// player's hand and a minion's blow reach its edge, a rung does not widen it, and its wreck stops nobody.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsWidthTest,
								 "Cataclysm.PlacedThings.AThingIsAsWideAsItLooksAndReachedAtItsEdge",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsWidthTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;
	using FRoom = FCataclysmPlacedThingRoom;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FCataclysmPlacedThing Wide = AThing(TEXT("Wide"));
	Wide.Rule = TEXT("ARuleOfThisTest");
	Wide.WidthCm = 400.0f;
	FCataclysmPlacedThing Rift = AThing(TEXT("Rift"));
	Rift.Creature = TEXT("CataclysmRiftCharacter");
	Rift.WidthCm = 450.0f;
	Rift.HeightCm = 540.0f;
	const FCataclysmPlacedThings::FScopedRows Rows({Wide, Rift});

	ACataclysmFloorObject* Object = World->SpawnActor<ACataclysmFloorObject>(FVector::ZeroVector, FRotator::ZeroRotator);
	Object->PutOnItsLook();
	TestFalse(TEXT("without a model nothing stops anybody"), Object->Body != nullptr);
	TestTrue(TEXT("and the reach is a drop's"),
			 Object->IsWithinReachOf(FVector(UCataclysmDropPickup::PickupRangeCm - 1.0f, 0.0f, 0.0f))
				 && !Object->IsWithinReachOf(FVector(UCataclysmDropPickup::PickupRangeCm + 1.0f, 0.0f, 0.0f)));

	Object->RuleKey = Wide.Rule;
	Object->PutOnItsLook();
	if (!TestNotNull(TEXT("with one it has a body"), Object->Body.Get()))
	{
		return false;
	}
	TestEqual(TEXT("as wide as it looks"), Object->Body->GetScaledCapsuleRadius(), 200.0f, 0.01f);
	TestTrue(TEXT("and is reached at its edge"),
			 Object->IsWithinReachOf(FVector(199.0f + UCataclysmDropPickup::PickupRangeCm, 0.0f, 0.0f))
				 && !Object->IsWithinReachOf(FVector(201.0f + UCataclysmDropPickup::PickupRangeCm, 0.0f, 0.0f)));
	const FVector From(-1000.0f, 0.0f, 100.0f);
	const FVector To(1000.0f, 0.0f, 100.0f);
	FHitResult Hit;
	TestTrue(TEXT("a walker stops at it"), World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn,
																		FCollisionShape::MakeCapsule(42.0f, 96.0f)));
	TestEqual(TEXT("at its edge"), static_cast<float>(Hit.Location.X), -242.0f, 2.0f);
	TestFalse(TEXT("a line of sight passes it"), World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility));
	const UNavModifierComponent* Round = Object->FindComponentByClass<UNavModifierComponent>();
	TestTrue(TEXT("and it is walked round"),
			 Round && Round->AreaClass == UNavArea_Obstacle::StaticClass() && Round->FailsafeExtent.X == 200.0);
	ACataclysmPlacedWreck* Wreck = ACataclysmPlacedWreck::Leave(ACataclysmPlacedWreck::Remember(Object), EState::Gone, true);
	Object->Destroy();
	TestNotNull(TEXT("used up, it leaves its wreck"), Wreck);
	TestFalse(TEXT("which stops nobody"), World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn,
																	 FCollisionShape::MakeCapsule(42.0f, 96.0f)));

	const FVector Ground(5000.0f, 0.0f, 0.0f);
	const ACataclysmRiftCharacter* AsMade = GetDefault<ACataclysmRiftCharacter>();
	ACataclysmRiftCharacter* Creature = World->SpawnActor<ACataclysmRiftCharacter>(
		Ground + FVector(0.0f, 0.0f, AsMade->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator::ZeroRotator);
	const UCapsuleComponent* Body = Creature->GetCapsuleComponent();
	for (const int32 Rung : {0, 4, 5})
	{
		Creature->SetRarityStep(Rung);
		const FString At = FString::Printf(TEXT("at rung %d "), Rung);
		TestEqual(At + TEXT("a creature is as wide as its model"), Body->GetScaledCapsuleRadius(), 225.0f, 0.1f);
		TestEqual(At + TEXT("and as high"), Body->GetScaledCapsuleHalfHeight(), 270.0f, 0.1f);
		TestEqual(At + TEXT("with its feet on the floor"),
				  static_cast<float>(Creature->GetActorLocation().Z) - Body->GetScaledCapsuleHalfHeight(), 0.0f, 0.5f);
		TestEqual(At + TEXT("and its model too"), static_cast<float>(Creature->GetLook()->GetComponentLocation().Z), 0.0f,
				  0.5f);
	}
	const ACataclysmMinion* Minion = World->SpawnActor<ACataclysmMinion>(FVector(9000.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
	TestEqual(TEXT("a minion strikes at its edge"),
			  ACataclysmEnemyController::ReachAgainstCm(Minion, Creature)
				  - ACataclysmEnemyController::ReachAgainstCm(Minion, nullptr), 225.0f, 0.1f);
	return true;
}

// THE WIDEST CREATURE THERE IS, AT THE HIGHEST RUNG, IS NO WIDER THAN THE ROOM KEPT FREE FOR IT.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsWidestTest,
								 "Cataclysm.PlacedThings.TheRoomKeptFreeFitsTheWidestCreature",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsWidestTest::RunTest(const FString& Parameters)
{
	const UDataTable* Rungs = UCataclysmEnemyRarity::LoadEnemyRarityTable();
	float Largest = 0.0f;
	for (int32 Step = 0; Step < 10; ++Step)
	{
		Largest = FMath::Max(Largest, UCataclysmEnemyRarity::BodyScaleForStep(Rungs, Step));
	}
	TestTrue(TEXT("rungs enlarge"), Largest > 2.0f);
	float Widest = 0.0f;
	FString Whose;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		// WHAT STANDS STILL NEEDS NO WAY.
		if (!It->IsChildOf(ACataclysmEnemyCharacter::StaticClass()) || It->IsChildOf(ACataclysmFloorSourceCharacter::StaticClass())
			|| It->HasAnyClassFlags(CLASS_Abstract | CLASS_NewerVersionExists))
		{
			continue;
		}
		const float Radius = It->GetDefaultObject<ACataclysmEnemyCharacter>()->GetCapsuleComponent()->GetScaledCapsuleRadius();
		if (Radius > Widest)
		{
			Widest = Radius;
			Whose = It->GetName();
		}
	}
	const float Needs = Widest * Largest;
	AddInfo(FString::Printf(TEXT("the widest is %s: %.0f cm to each side, %.1f at the highest rung"), *Whose, Widest, Needs));
	TestTrue(FString::Printf(TEXT("%s needs %.1f cm to each side"), *Whose, Needs),
			 Needs > 100.0f && Needs <= FCataclysmPlacedThingRoom::WidestCreatureRadiusCm);
	return true;
}

// A SOLID THING NEVER CLOSES A WAY: the narrowest passage is one cell, 4 m, and the widest creature needs 3.5 m of it.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsPassageTest,
								 "Cataclysm.PlacedThings.NoThingClosesThePassageTheWidestCreatureNeeds",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsPassageTest::RunTest(const FString& Parameters)
{
	using FRoom = FCataclysmPlacedThingRoom;

	// TWO ROOMS OF 5 BY 5 CELLS, A PASSAGE ONE CELL WIDE BETWEEN THEM ALONG Y = 3, AND ONE TWO CELLS WIDE FROM THE SECOND TO A
	// THIRD.
	FCataclysmFloorPlan Plan;
	Plan.Reset(27, 7);
	const auto Carve = [&Plan](int32 X0, int32 X1, int32 Y0, int32 Y1)
	{
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			for (int32 X = X0; X <= X1; ++X)
			{
				Plan.Carve(FIntPoint(X, Y));
			}
		}
	};
	Carve(1, 5, 1, 5);
	Carve(6, 10, 3, 3);
	Carve(11, 15, 1, 5);
	Carve(16, 20, 3, 4);
	Carve(21, 25, 1, 5);
	Plan.Entrance = FIntPoint(1, 1);
	Plan.Exit = FIntPoint(25, 5);
	constexpr float Cell = 400.0f;
	constexpr float Walker = FRoom::WidestCreatureRadiusCm / Cell;
	const auto Thing = [](float X, float Y, float WidthCm) { return FVector(X, Y, 0.5f * WidthCm / Cell); };

	TestTrue(TEXT("nothing stands"), FRoom::EveryWayStaysOpen(Plan, {}, Walker));
	TestFalse(TEXT("a pole of 40 cm in the narrow passage"), FRoom::EveryWayStaysOpen(Plan, {Thing(8, 3, 40)}, Walker));
	TestFalse(TEXT("or in its mouth"), FRoom::EveryWayStaysOpen(Plan, {Thing(6, 3, 40)}, Walker));
	TestFalse(TEXT("or between two of its cells"), FRoom::EveryWayStaysOpen(Plan, {Thing(8.5f, 3, 40)}, Walker));
	TestTrue(TEXT("a man passes the pole"), FRoom::EveryWayStaysOpen(Plan, {Thing(8, 3.45f, 40)}, 42.0f / Cell));
	TestTrue(TEXT("the widest thing in the middle of a room"), FRoom::EveryWayStaysOpen(Plan, {Thing(3, 3, 450)}, Walker));
	TestTrue(TEXT("or in the wide passage"), FRoom::EveryWayStaysOpen(Plan, {Thing(18, 3, 450)}, Walker));
	TestFalse(TEXT("but not between its two lanes"), FRoom::EveryWayStaysOpen(Plan, {Thing(18, 3.5f, 100)}, Walker));
	TestFalse(TEXT("nor a second one beside it"),
			  FRoom::EveryWayStaysOpen(Plan, {Thing(18, 3, 100), Thing(18, 4, 100)}, Walker));
	TestFalse(TEXT("nor a second one across it"),
			  FRoom::EveryWayStaysOpen(Plan, {Thing(18, 3, 100), Thing(19, 4, 100)}, Walker));
	TestFalse(TEXT("nothing stands on the entrance"), FRoom::EveryWayStaysOpen(Plan, {Thing(1, 1, 40)}, Walker));
	TestFalse(TEXT("nor on the stairs"), FRoom::EveryWayStaysOpen(Plan, {Thing(25, 5, 40)}, Walker));
	return true;
}

// AND ON THE GAME'S OWN FLOORS, with six rules placing things at once, asked of the collision itself: wherever the widest
// creature could stand before, the places left to it are one area with the way in and the stairs.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsFloorsTest,
								 "Cataclysm.PlacedThings.OnRealFloorsEveryPlaceIsStillReached",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsFloorsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;
	using FRoom = FCataclysmPlacedThingRoom;

	const auto OfRule = [](const TCHAR* Name, const TCHAR* Rule, float WidthCm)
	{
		FCataclysmPlacedThing Row = AThing(Name);
		Row.Rule = FName(Rule);
		Row.WidthCm = WidthCm;
		return Row;
	};
	const auto OfCreature = [](const TCHAR* Name, const TCHAR* Creature, float WidthCm)
	{
		FCataclysmPlacedThing Row = AThing(Name);
		Row.Creature = FName(Creature);
		Row.WidthCm = WidthCm;
		return Row;
	};
	const FCataclysmPlacedThings::FScopedRows Rows({
		OfRule(TEXT("Totem"), Effects::GrimTotemsKey, 80.0f), OfRule(TEXT("Pact"), Effects::PactOfTemptationKey, 180.0f),
		OfRule(TEXT("Tithe"), Effects::ForcedTithesKey, 180.0f), OfRule(TEXT("Banner"), Effects::WarBannerKey, 40.0f),
		OfCreature(TEXT("Rift"), TEXT("CataclysmRiftCharacter"), 450.0f),
		OfCreature(TEXT("Coffin"), TEXT("CataclysmSarcophagusCharacter"), 260.0f)});
	const TArray<FName> Rules = {FName(Effects::GrimTotemsKey), FName(Effects::PactOfTemptationKey),
								 FName(Effects::ForcedTithesKey), FName(Effects::WarBannerKey),
								 FName(Effects::AbyssalRiftsKey), FName(Effects::ObsidianSarcophagiKey)};
	int32 Solid = 0;
	int32 Placed = 0;
	for (int32 Seed = 1; Seed <= 10; ++Seed)
	{
		FPlacedThingsScene Scene(*this, Rules, Seed);
		if (!Scene.bReady)
		{
			return false;
		}
		const ACataclysmDungeonFloor& Floor = *Scene.Mode->CurrentFloor;
		for (TActorIterator<AActor> It(Scene.World); It; ++It)
		{
			if (IsValid(*It) && !It->IsA<ACataclysmPlacedWreck>() && UCataclysmPlacedThingLook::Of(*It))
			{
				++Placed;
				Solid += FRoom::SolidRadiusOf(*It) > 0.0f ? 1 : 0;
			}
		}
		FCollisionObjectQueryParams Bodies;
		Bodies.AddObjectTypesToQuery(ECC_Pawn);
		Bodies.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCataclysmFloorPlan Left = Floor.GetPlan();
		int32 Lost = 0;
		for (int32 Index = 0; Index < Left.Cells.Num(); ++Index)
		{
			const FIntPoint Cell = Left.CellAt(Index);
			if (!Left.IsFloor(Cell))
			{
				continue;
			}
			TArray<FOverlapResult> Found;
			Scene.World->OverlapMultiByObjectType(Found, Floor.WorldOfCell(Cell) + FVector(0.0f, 0.0f, 200.0f), FQuat::Identity,
												  Bodies, FCollisionShape::MakeSphere(FRoom::WidestCreatureRadiusCm - 1.0f));
			if (Found.ContainsByPredicate([](const FOverlapResult& One) { return FRoom::SolidRadiusOf(One.GetActor()) > 0.0f; }))
			{
				Left.Fill(Cell);
				++Lost;
			}
		}
		const FString Which = FString::Printf(TEXT("seed %d: "), Seed);
		TestTrue(Which + TEXT("the collision finds the things"), Lost > 0);
		TestTrue(Which + TEXT("the way in is free"), Left.IsFloor(Left.Entrance));
		TestTrue(Which + TEXT("the stairs are free"), Left.IsFloor(Left.Exit));
		TestTrue(Which + TEXT("everything left is one area"),
				 CataclysmFloorAreaCount(Left) <= CataclysmFloorAreaCount(Floor.GetPlan()));
	}
	AddInfo(FString::Printf(TEXT("%d of %d things are as wide as they look"), Solid, Placed));
	TestTrue(TEXT("things were placed"), Placed >= 50);
	TestEqual(TEXT("and each found a place where it closes no way"), Solid, Placed);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
