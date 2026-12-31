// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmBloomCharacter.h"
#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPortalCharacter.h"
#include "Character/CataclysmPsychicConduitCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmRiftAltarCharacter.h"
#include "Character/CataclysmRiftCharacter.h"
#include "Character/CataclysmWalkingGraveCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorObject.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorWay.h"
#include "Dungeon/CataclysmFunerealProcession.h"
#include "Dungeon/CataclysmPlacedThingLook.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
#include "Dungeon/CataclysmRuleModel.h"
#include "Dungeon/CataclysmSupplyWagon.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Items/CataclysmDroppedItem.h"
#include "Misc/ScopeExit.h"
#include "NavAreas/NavArea_Obstacle.h"
#include "NavModifierComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmPlacedShapes.h"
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

	/** A world with a possessed player and a floor that carries these rows, and no creatures unless asked for. */
	struct FPlacedThingsScene
	{
		explicit FPlacedThingsScene(FAutomationTestBase& Test, const TArray<FName>& Rows, int32 Seed = 1,
									float EnemyScale = 0.0f, ECataclysmFloorLayout Layout = ECataclysmFloorLayout::Halls)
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
			Mode->EnemyScale = EnemyScale;
			Mode->DungeonSeed = Seed;
			Mode->Layout = Layout;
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

// A PART CAN STAND TURNED AND SIZED BEFORE IT MOVES, as the fangs of the Abyssal Rift lean in over a narrow tear, and what a
// movement turns and sizes is added to that.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsStandsTurnedTest,
								 "Cataclysm.PlacedThings.APartStandsTurnedAndSizedBeforeItMoves",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsStandsTurnedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FCataclysmPlacedThing Rift;
	Rift.Name = TEXT("Rift");
	FCataclysmPlacedPart& Fang = Rift.Parts.Add_GetRef(Shape(TEXT("Cube"), Always));
	Fang.Turned = FRotator(0.0f, 30.0f, 0.0f).Quaternion();
	Fang.Scaled = FVector(1.0f, 0.5f, 1.0f);
	FCataclysmPlacedMove Opens;
	Opens.By = FCataclysmPlacedMove::EBy::Progress;
	Opens.Turned = FRotator(0.0f, 20.0f, 0.0f).Quaternion();
	Opens.Scaled = FVector(1.0f, 3.0f, 1.0f);
	Fang.Moves.Add(Opens);
	const FCataclysmPlacedThings::FScopedRows Rows({Rift});
	AActor* Thing = World->SpawnActor<ACataclysmFloorObject>(FVector::ZeroVector, FRotator::ZeroRotator);
	UCataclysmPlacedThingLook* Look = UCataclysmPlacedThingLook::PutOn(*Thing, FCataclysmPlacedThings::All()[0], 0.0f);
	if (!TestNotNull(TEXT("it has a look"), Look) || !TestNotNull(TEXT("and its part is drawn"), Look->PartMesh(0)))
	{
		return false;
	}
	const UStaticMeshComponent* Mesh = Look->PartMesh(0);
	TestEqual(TEXT("before it moves it is turned"), Mesh->GetRelativeRotation().Yaw, 30.0, 0.01);
	TestEqual(TEXT("and sized"), Mesh->GetRelativeScale3D().Y, 0.5, 0.001);
	Look->SetProgress(1.0f, /*bAtOnce=*/true);
	TestEqual(TEXT("a movement turns it further"), Mesh->GetRelativeRotation().Yaw, 50.0, 0.01);
	TestEqual(TEXT("and makes it so many times as large"), Mesh->GetRelativeScale3D().Y, 1.5, 0.001);
	return true;
}
// WHAT FALLS OFF A DAMAGED THING STAYS WHERE IT FELL, however the thing ends: a flower's torn petals.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsBrokenOffTest,
								 "Cataclysm.PlacedThings.WhatBreaksOffStaysWhereItFell",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsBrokenOffTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FCataclysmPlacedThing Flower;
	Flower.Name = TEXT("Flower");
	FCataclysmPlacedMove Falls;
	Falls.By = FCataclysmPlacedMove::EBy::Broken;
	Falls.Moved = FVector(80.0f, 0.0f, 0.0f);
	Flower.Parts.Add_GetRef(Shape(TEXT("Cube"), Always)).Moves.Add(Falls);
	const FCataclysmPlacedThings::FScopedRows Rows({Flower});
	AActor* Thing = World->SpawnActor<ACataclysmFloorObject>(FVector::ZeroVector, FRotator::ZeroRotator);
	UCataclysmPlacedThingLook* Look = UCataclysmPlacedThingLook::PutOn(*Thing, FCataclysmPlacedThings::All()[0], 0.0f);
	if (!TestNotNull(TEXT("it has a look"), Look) || !TestNotNull(TEXT("and its part is drawn"), Look->PartMesh(0)))
	{
		return false;
	}
	const TPair<EState, float> Lies[] = {{EState::Unused, 0.0f}, {EState::Awake, 0.0f}, {EState::Damaged, 80.0f},
										 {EState::Gone, 80.0f}, {EState::Other, 80.0f}};
	for (const TPair<EState, float>& One : Lies)
	{
		Look->SetState(One.Key, /*bAtOnce=*/true);
		TestEqual(FString::Printf(TEXT("in state %d"), static_cast<int32>(One.Key)),
				  static_cast<float>(Look->PartMesh(0)->GetRelativeLocation().X), One.Value, 0.1f);
	}
	return true;
}

// A PLANTED BANNER'S FLAGS STAND 12 M AWAY, AND ONLY WHERE THERE IS FLOOR. They stay when the ground was held, and a load stands
// the same ones there again, at rest.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsFlagsTest,
								 "Cataclysm.PlacedThings.APlantedBannersFlagsStandOnlyWhereThereIsFloor",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsFlagsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	const FName Rule(Effects::WarBannerKey);
	constexpr int32 Flags = 12;
	FCataclysmPlacedThing Row = AThing(TEXT("Banner"));
	Row.Rule = Rule;
	for (int32 Index = 0; Index < Flags; ++Index)
	{
		FCataclysmPlacedPart& Flag = Row.Parts.Add_GetRef(
			Shape(TEXT("Cone"), CataclysmSeenIn(EState::Gone) | CataclysmSeenIn(EState::Other)));
		Flag.Place = FRotator(0.0f, 360.0f * Index / Flags, 0.0f).Vector() * Effects::WarBannerRadiusCm;
		Flag.Sign = Index;
	}
	const FCataclysmPlacedThings::FScopedRows Rows({Row});
	FPlacedThingsScene Scene(*this, {Rule});
	if (!Scene.bReady || !TestNotNull(TEXT("a banner stands"), Scene.Mode->WarBannerNow()))
	{
		return false;
	}
	const auto FlagsThere = [&](const TCHAR* When)
	{
		const ACataclysmPlacedWreck* Banner = ACataclysmPlacedWreck::Of(Scene.World, Rule, 0);
		if (!TestNotNull(FString::Printf(TEXT("%s: the banner"), When), Banner))
		{
			return 0u;
		}
		int32 There = 0;
		for (int32 Index = 0; Index < Flags; ++Index)
		{
			const int32 Part = Row.Parts.Num() - Flags + Index;
			const FVector Foot = Banner->Look->GetComponentTransform().TransformPosition(Row.Parts[Part].Place);
			const bool bFloor = Scene.Mode->CurrentFloor->GetPlan().IsFloor(Scene.Mode->CurrentFloor->CellOfWorld(Foot));
			There += bFloor ? 1 : 0;
			TestEqual(FString::Printf(TEXT("%s: flag %d stands where there is floor"), When, Index), Seen(Banner->Look, Part), bFloor);
		}
		TestTrue(FString::Printf(TEXT("%s: %d of %d stand, neither none nor all"), When, There, Flags), There > 0 && There < Flags);
		return Banner->Look->Signs();
	};
	TestTrue(TEXT("it is planted"), Scene.Mode->ChooseAtFloorObject(Scene.Mode->WarBannerNow(), FName(Effects::WarBannerPlant)));
	const uint32 Planted = FlagsThere(TEXT("planted"));

	const FCataclysmSavedFloorChoices Choices = Scene.Mode->FloorChoicesNow();
	const TArray<FCataclysmSavedUsedObject> Used = Scene.Mode->UsedFloorObjectsNow();
	TestTrue(TEXT("the floor is built again"), Scene.Mode->GoToFloor(1));
	FCataclysmSavedFloorChoices Held = Choices;
	Held.bWarBannerHeld = true;
	Scene.Mode->RestoreFloorChoices(Held, Used);
	TestEqual(TEXT("loaded, the same flags stand"), FlagsThere(TEXT("held and loaded")), Planted);
	if (const ACataclysmPlacedWreck* Banner = ACataclysmPlacedWreck::Of(Scene.World, Rule, 0))
	{
		TestEqual(TEXT("with the second cloth"), Banner->Look->State(), EState::Other);
		TestFalse(TEXT("at rest"), Banner->Look->IsComponentTickEnabled());
	}
	return true;
}

// A PORTAL SHOWS THAT A CREATURE COMES: nothing until two seconds before, then its count rises, and it is shut again afterwards.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsPortalTest,
								 "Cataclysm.PlacedThings.APortalOpensBeforeACreatureComesAndShutsAfterIt",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsPortalTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	FCataclysmPlacedThing Row = AThing(TEXT("Portal"));
	Row.Creature = TEXT("CataclysmPortalCharacter");
	const FCataclysmPlacedThings::FScopedRows Rows({Row});
	FPlacedThingsScene Scene(*this, {FName(Effects::PortalUnleashingKey)}, 1, /*EnemyScale=*/1.0f);
	const ACataclysmPortalCharacter* Portal = nullptr;
	if (Scene.bReady)
	{
		for (TActorIterator<ACataclysmPortalCharacter> It(Scene.World); It; ++It)
		{
			Portal = *It;
			break;
		}
	}
	const UCataclysmPlacedThingLook* Look = Portal ? Portal->GetLook() : nullptr;
	if (!TestNotNull(TEXT("a portal stands, with a look"), Look))
	{
		return false;
	}
	const float Beat = ACataclysmDungeonGameMode::SecondsBetweenWaveChecks;
	const auto Beats = [&Scene, Beat](float Seconds)
	{
		for (float Passed = 0.0f; Passed < Seconds - KINDA_SMALL_NUMBER; Passed += Beat)
		{
			Scene.Mode->Tick(Beat);
		}
	};
	Beats(Effects::PortalUnleashingSecondsBetween - 2.5f);
	TestTrue(TEXT("long before, it is shut"), Look->State() == EState::Unused && Look->Progress() == 0.0f);
	Beats(1.0f);
	TestEqual(TEXT("1.5 s before, it is awake"), Look->State(), EState::Awake);
	TestEqual(TEXT("and a quarter of its time is over"), Look->Progress(), 0.25f, 0.01f);
	Beats(1.0f);
	TestEqual(TEXT("half a second before, three quarters"), Look->Progress(), 0.75f, 0.01f);
	Beats(1.0f);
	TestTrue(TEXT("once the creature has come it is shut again"), Look->State() == EState::Unused && Look->Progress() == 0.0f);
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
	FCataclysmPlacedThing Another = AThing(TEXT("Banner"));
	Another.Rule = TEXT("AnotherRule");
	const FCataclysmPlacedThings::FScopedRows Rows({Row, Another});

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
	ACataclysmFloorObject* Banner = World->SpawnActor<ACataclysmFloorObject>(FVector::ZeroVector, FRotator::ZeroRotator);
	Banner->RuleKey = TEXT("AnotherRule");
	Banner->PutOnItsLook();
	TestNotNull(TEXT("another rule's thing on the same spot has its look"), UCataclysmPlacedThingLook::Of(Banner));
	TestEqual(TEXT("and takes no wreck but its own rule's away"), Wrecks(World).Num(), 1);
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
	TestEqual(TEXT("it begins asleep"), LookOf(0)->State(), EState::Unused);
	Beats(Effects::AbyssalRiftsSecondsBetweenHunters - 1.0f);
	TestEqual(TEXT("and sleeps until its first hunter"), LookOf(0)->State(), EState::Unused);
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
	// ITS BODY IS A BALL, 200 cm about a middle 200 cm up, for a thing no higher than it is wide. The highest part of the walker
	// that is as wide as the walker ends 154 cm up, 46 cm below that middle, so the two touch 4 cm nearer than 242.
	TestEqual(TEXT("at its edge"), static_cast<float>(Hit.Location.X), -FMath::Sqrt(242.0f * 242.0f - 46.0f * 46.0f), 1.0f);
	TestFalse(TEXT("a line of sight passes it"), World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility));
	const UNavModifierComponent* Round = Object->FindComponentByClass<UNavModifierComponent>();
	// WHAT THE NAVIGATION IS TOLD, and not that somebody walks round it: no test here builds a navigation mesh.
	TestTrue(TEXT("the navigation is told that it stands there"),
			 Round && Round->IsNavigationRelevant() && Round->AreaClass == UNavArea_Obstacle::StaticClass()
				 && Round->GetNavigationBounds().GetCenter().Equals(FVector::ZeroVector, 0.5)
				 && Round->GetNavigationBounds().GetExtent().Equals(FVector(200.0f), 0.5));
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
	const UNavModifierComponent* RoundIt = Creature->FindComponentByClass<UNavModifierComponent>();
	TestTrue(TEXT("and the navigation is told its size and place"),
			 RoundIt && RoundIt->GetNavigationBounds().GetCenter().Equals(Creature->GetActorLocation(), 0.5)
				 && RoundIt->GetNavigationBounds().GetExtent().Equals(FVector(225.0f, 225.0f, 270.0f), 0.5));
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
		// NO FLOOR HOLDS A WALKING GRAVE YET, a metre to each side. Its width is settled before its switch goes on.
		if (!FCataclysmFloorPopulator::bTheWalkingGraveIsPlaced && It->IsChildOf(ACataclysmWalkingGraveCharacter::StaticClass()))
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
// creature could stand before, the places left to it are one area with the way in and the stairs. TEN FLOORS AS THE DUNGEON'S
// SEED GIVES THEM, THREE TOWNS OF THE VOID AND THREE FIELDS OF WAR: there no thing closes a street or a way over a trench, and
// none stands on a squad's place.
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
		OfCreature(TEXT("Portal"), TEXT("CataclysmPortalCharacter"), 300.0f),
		OfCreature(TEXT("Coffin"), TEXT("CataclysmSarcophagusCharacter"), 260.0f)});
	const TArray<FName> Rules = {FName(Effects::GrimTotemsKey), FName(Effects::PactOfTemptationKey),
								 FName(Effects::ForcedTithesKey), FName(Effects::WarBannerKey),
								 FName(Effects::AbyssalRiftsKey), FName(Effects::ObsidianSarcophagiKey),
								 FName(Effects::PortalUnleashingKey), FName(Effects::ThoseInTheDarkKey)};
	int32 Chasms = 0;
	int32 Solid = 0;
	int32 Placed = 0;
	int32 OpenSolid = 0;
	int32 OpenPlaced = 0;
	for (int32 Number = 1; Number <= 19; ++Number)
	{
		const bool bOpenEdge = Number > 10;
		const ECataclysmFloorLayout Layout = Number > 16 ? ECataclysmFloorLayout::LavaIslands
			: Number > 13 ? ECataclysmFloorLayout::WarField
			: bOpenEdge ? ECataclysmFloorLayout::VoidTown : ECataclysmFloorLayout::Halls;
		const int32 Seed = Number > 16 ? Number - 16 : Number > 13 ? Number - 13 : bOpenEdge ? Number - 10 : Number;
		FPlacedThingsScene Scene(*this, Rules, Seed, /*EnemyScale=*/0.0f, Layout);
		if (!Scene.bReady)
		{
			return false;
		}
		const ACataclysmDungeonFloor& Floor = *Scene.Mode->CurrentFloor;
		const FString Which = FString::Printf(TEXT("%s, seed %d: "), *UEnum::GetValueAsString(Floor.GetPlan().Layout), Seed);
		if (bOpenEdge && !TestTrue(Which + TEXT("set-up: it is the floor that was asked for"), Floor.GetPlan().Layout == Layout))
		{
			return false;
		}
		for (TActorIterator<AActor> It(Scene.World); It; ++It)
		{
			if (IsValid(*It) && !It->IsA<ACataclysmPlacedWreck>() && UCataclysmPlacedThingLook::Of(*It))
			{
				const bool bIsSolid = FRoom::SolidRadiusOf(*It) > 0.0f;
				++(bOpenEdge ? OpenPlaced : Placed);
				(bOpenEdge ? OpenSolid : Solid) += bIsSolid ? 1 : 0;
				TestFalse(Which + TEXT("none stands on a squad's place"),
						  bIsSolid && FRoom::OnASquadsPlace(Floor.GetPlan(),
							  FRoom::InCells(Floor, *UCataclysmPlacedThingLook::Of(*It)->Row(), It->GetActorLocation())));
			}
		}
		FCollisionObjectQueryParams Bodies;
		Bodies.AddObjectTypesToQuery(ECC_Pawn);
		Bodies.AddObjectTypesToQuery(ECC_WorldDynamic);
		// A CHASM IS NO WAY, so the floor is crossed without one.
		FCataclysmFloorPlan Left = Floor.GetPlan();
		for (const FIntPoint& Chasm : Scene.Mode->ThoseInTheDarkChasmCellsNow())
		{
			Left.Fill(Chasm);
			++Chasms;
		}
		const int32 AreasBefore = CataclysmFloorAreaCount(Left);
		const FCataclysmFloorPlan WithoutThings = Left;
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
		TestTrue(Which + TEXT("the collision finds the things"), Lost > 0);
		TestTrue(Which + TEXT("the way in is free"), Left.IsFloor(Left.Entrance));
		TestTrue(Which + TEXT("the stairs are free"), Left.IsFloor(Left.Exit));
		TestTrue(Which + TEXT("everything left is one area"), CataclysmFloorAreaCount(Left) <= AreasBefore);
		for (const FCataclysmFieldTrench& Trench : Left.Field.Trenches)
		{
			for (const int32 Way : Trench.Ways)
			{
				const FIntPoint Lanes[] = {FIntPoint(Trench.X, Way), FIntPoint(Trench.X, Way + 1)};
				TestTrue(Which + FString::Printf(TEXT("the way over the trench at %d, %d has a lane"), Trench.X, Way),
						 Left.IsFloor(Lanes[0]) || Left.IsFloor(Lanes[1])
							 || (!WithoutThings.IsFloor(Lanes[0]) && !WithoutThings.IsFloor(Lanes[1])));
			}
		}
	}
	AddInfo(FString::Printf(TEXT("%d of %d things are as wide as they look, and %d of %d on towns, fields and islands"), Solid, Placed,
							OpenSolid, OpenPlaced));
	TestTrue(TEXT("on towns, fields and islands too, most of them"), OpenPlaced > 0 && OpenSolid * 2 > OpenPlaced);
	TestTrue(TEXT("things were placed"), Placed >= 50);
	TestTrue(TEXT("and chasms among them"), Chasms >= 50);
	TestEqual(TEXT("and each found a place where it closes no way"), Solid, Placed);
	return true;
}

// ON THE VOID'S TOWN AND WAR'S FIELD NO SINGLE WAY IS CLOSED EITHER, though others lead on: each of the three over a trench, and
// a street that is one of two. NOR IS A SQUAD'S PLACE BUILT ON.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsOpenEdgeTest,
								 "Cataclysm.PlacedThings.NoWayOverATrenchAndNoStreetIsClosed",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsOpenEdgeTest::RunTest(const FString& Parameters)
{
	using FRoom = FCataclysmPlacedThingRoom;

	constexpr float Cell = 400.0f;
	constexpr float Walker = FRoom::WidestCreatureRadiusCm / Cell;
	const auto Thing = [](float X, float Y, float WidthCm) { return FVector(X, Y, 0.5f * WidthCm / Cell); };

	int32 Ways = 0;
	int32 WithAnother = 0;
	for (int32 Seed = 1; Seed <= 10; ++Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::WarField;
		Request.bExitAlongTheWalk = true;
		const FCataclysmFloorPlan Field = FCataclysmFloorGenerator::Generate(Request);
		for (const FCataclysmFieldTrench& Trench : Field.Field.Trenches)
		{
			for (const int32 Way : Trench.Ways)
			{
				++Ways;
				const FString Which = FString::Printf(TEXT("seed %d, trench at %d, way at %d: "), Seed, Trench.X, Way);
				const FVector One = Thing(Trench.X, Way, 100.0f);
				const FVector Other = Thing(Trench.X, Way + 1, 100.0f);
				TestTrue(Which + TEXT("the widest thing in one of its two lanes"),
						 FRoom::EveryWayStaysOpenBesideBarriers(Field, {}, {Thing(Trench.X, Way, 450.0f)}, Walker));
				WithAnother += FRoom::EveryWayStaysOpen(Field, {One, Other}, Walker) ? 1 : 0;
				TestFalse(Which + TEXT("it is not closed"),
						  FRoom::EveryWayStaysOpenBesideBarriers(Field, {}, {One, Other}, Walker));
				TestFalse(Which + TEXT("nor by one thing between the lanes"),
						  FRoom::EveryWayStaysOpenBesideBarriers(Field, {}, {Thing(Trench.X, Way + 0.5f, 100.0f)}, Walker));
			}
		}
		TestTrue(TEXT("a field has squads' places"), Field.Field.Squads.Num() > 0);
		for (const FIntRect& Place : Field.Field.Squads)
		{
			const float Y = Place.Min.Y + 2;
			TestTrue(TEXT("in a squad's place"), FRoom::OnASquadsPlace(Field, Thing(Place.Min.X + 2, Y, 100.0f)));
			TestTrue(TEXT("a wide one beside it"), FRoom::OnASquadsPlace(Field, Thing(Place.Max.X, Y, 450.0f)));
			TestFalse(TEXT("a narrow one beside it"), FRoom::OnASquadsPlace(Field, Thing(Place.Max.X, Y, 100.0f)));
			TestFalse(TEXT("or before it"), FRoom::OnASquadsPlace(Field, Thing(Place.Min.X - 1, Y, 100.0f)));
		}
	}
	TestTrue(TEXT("every way of four trenches or more"), Ways >= 10 * 4 * 3);
	// NOT OF EACH: behind stakes and a gun pit a piece of ground may hang on one way alone.
	TestTrue(TEXT("and most could be closed with the floor still one"), WithAnother > Ways / 2);

	// A STREET TWO CELLS WIDE ROUND A BLOCK OF HOUSES. Closed in one place it is still walked, the other way round.
	FCataclysmFloorPlan Street;
	Street.Reset(14, 14);
	for (int32 Index = 0; Index < Street.Cells.Num(); ++Index)
	{
		const FIntPoint At = Street.CellAt(Index);
		const int32 In = FMath::Min(FMath::Min(At.X, At.Y), FMath::Min(13 - At.X, 13 - At.Y));
		if (In == 1 || In == 2)
		{
			Street.Carve(At);
		}
	}
	Street.Entrance = FIntPoint(1, 1);
	Street.Exit = FIntPoint(12, 12);
	const TArray<FVector> Across = {Thing(7, 1, 100.0f), Thing(7, 2, 100.0f)};
	Street.Layout = ECataclysmFloorLayout::VoidTown;
	TestTrue(TEXT("one thing in a street"), FRoom::EveryWayStaysOpenBesideBarriers(Street, {}, {Across[0]}, Walker));
	TestFalse(TEXT("two across it"), FRoom::EveryWayStaysOpenBesideBarriers(Street, {}, Across, Walker));
	TestTrue(TEXT("two that leave a lane each"),
			 FRoom::EveryWayStaysOpenBesideBarriers(Street, {}, {Across[0], Thing(10, 2, 100.0f)}, Walker));
	Street.Layout = ECataclysmFloorLayout::Halls;
	TestTrue(TEXT("in halls one of two ways may be closed, as before"),
			 FRoom::EveryWayStaysOpenBesideBarriers(Street, {}, Across, Walker));
	return true;
}

// NOTHING SOLID STANDS IN THE WAY OF SUPPLY LINES' WAGON OR OF FUNEREAL PROCESSION, on every kind of floor that has a walk to the
// stairs. Their ways are planned round what the floor holds, and no thing had narrowed a way two cells across; a floor loaded
// after the things were broken has the ways it had; and a thing placed later keeps off what is left of them.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsWaysOfOthersTest,
								 "Cataclysm.PlacedThings.NoneStandsInTheWayOfTheWagonOrTheProcession",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsWaysOfOthersTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;
	using FRoom = FCataclysmPlacedThingRoom;

	const auto Wide = [](FCataclysmPlacedThing Row, const TCHAR* Rule, const TCHAR* Creature, float WidthCm)
	{
		Row.Rule = Rule ? FName(Rule) : NAME_None;
		Row.Creature = Creature ? FName(Creature) : NAME_None;
		Row.WidthCm = WidthCm;
		return Row;
	};
	const FCataclysmPlacedThings::FScopedRows Rows({
		Wide(AThing(TEXT("Late")), TEXT("ARuleOfThisTest"), nullptr, 180.0f),
		Wide(AThing(TEXT("Totem")), Effects::GrimTotemsKey, nullptr, 80.0f),
		Wide(AThing(TEXT("Tithe")), Effects::ForcedTithesKey, nullptr, 180.0f),
		Wide(AThing(TEXT("Rift")), nullptr, TEXT("CataclysmRiftCharacter"), 450.0f),
		Wide(AThing(TEXT("Portal")), nullptr, TEXT("CataclysmPortalCharacter"), 300.0f),
		Wide(AThing(TEXT("Coffin")), nullptr, TEXT("CataclysmSarcophagusCharacter"), 260.0f)});
	const FCataclysmPlacedRow Late = FCataclysmPlacedThings::All()[0];
	const TArray<FName> Rules = {FName(Effects::GrimTotemsKey), FName(Effects::ForcedTithesKey),
								 FName(Effects::AbyssalRiftsKey), FName(Effects::ObsidianSarcophagiKey),
								 FName(Effects::PortalUnleashingKey), FName(Effects::FunerealProcessionKey),
								 FName(Effects::SupplyLinesKey)};
	/** A way is looked at from step to step when it is drawn straight, so it may come this much nearer than it asks. */
	constexpr float StepCm = 25.0f;

	int32 Solid = 0;
	int32 Placed = 0;
	for (const ECataclysmFloorLayout Layout : {ECataclysmFloorLayout::Halls, ECataclysmFloorLayout::Caverns,
											   ECataclysmFloorLayout::VoidTown, ECataclysmFloorLayout::WarField,
											   ECataclysmFloorLayout::LavaIslands})
	{
		for (int32 Seed = 1; Seed <= 4; ++Seed)
		{
			FPlacedThingsScene Scene(*this, Rules, Seed, /*EnemyScale=*/0.0f, Layout);
			if (!Scene.bReady)
			{
				return false;
			}
			const ACataclysmDungeonFloor& Floor = *Scene.Mode->CurrentFloor;
			const FCataclysmFloorPlan& Plan = Floor.GetPlan();
			const FString Which = FString::Printf(TEXT("%s, seed %d: "), *UEnum::GetValueAsString(Layout), Seed);
			const ACataclysmSupplyWagon* Wagon = Scene.Mode->SupplyWagonNow();
			const ACataclysmFunerealProcession* Procession = Scene.Mode->FunerealProcessionNow();
			if (!TestTrue(Which + TEXT("set-up: it is the floor that was asked for"), Plan.Layout == Layout)
				|| !TestNotNull(Which + TEXT("set-up: the wagon has a way"), Wagon)
				|| !TestNotNull(Which + TEXT("set-up: the procession has one"), Procession))
			{
				continue;
			}

			// WHAT THE FLOOR HOLDS.
			TArray<AActor*> Things;
			for (TActorIterator<AActor> It(Scene.World); It; ++It)
			{
				if (IsValid(*It) && !It->IsA<ACataclysmPlacedWreck>() && UCataclysmPlacedThingLook::Of(*It))
				{
					++Placed;
					if (FRoom::SolidRadiusOf(*It) > 0.0f)
					{
						Things.Add(*It);
					}
				}
			}
			Solid += Things.Num();
			for (const AActor* Thing : Things)
			{
				const float Needs = FRoom::SolidRadiusOf(Thing) + FRoom::WidestCreatureRadiusCm - StepCm;
				const FString Whose = Which + UCataclysmPlacedThingLook::Of(Thing)->Row()->Name.ToString();
				const FVector Where = Thing->GetActorLocation();
				TestTrue(Whose + TEXT(" leaves the wagon its way"), Wagon->NearestToItsWayCm(Where) >= Needs);
				TestTrue(Whose + TEXT(" leaves the procession its way"), Procession->NearestToTheirWayCm(Where) >= Needs);
			}
			const TArray<FVector> Solids = FRoom::SolidOn(Floor);
			FCataclysmFloorPlan Round = Plan;
			for (const FIntPoint& Cell : FRoom::CellsTakenBy(Solids, FRoom::WidestWalkerOn(Floor)))
			{
				Round.Fill(Cell);
			}
			TestTrue(Which + TEXT("no way two cells across was narrowed"), FCataclysmFloorWay::StaysWide(Plan, Round));

			// A THING PLACED NOW: never on what they have yet to go, though no way on the floor would be closed.
			int32 Refused = 0;
			int32 Taken = 0;
			for (int32 Index = 0; Index < Plan.Cells.Num() && (Refused < 5 || Taken < 5); ++Index)
			{
				const FIntPoint Cell = Plan.CellAt(Index);
				if (!Plan.IsFloor(Cell) || Cell == Plan.Entrance || Cell == Plan.Exit)
				{
					continue;
				}
				const FVector Where = Floor.WorldOfCell(Cell);
				const bool bInTheWay = Scene.Mode->NearestToAWayAheadCm(Where)
					< FRoom::RadiusOf(*Late) + FRoom::WidestCreatureRadiusCm;
				if (bInTheWay ? Refused >= 5 : Taken >= 5)
				{
					continue;
				}
				TArray<FVector> WithIt = Solids;
				WithIt.Add(FRoom::InCells(Floor, *Late, Where));
				if (FRoom::OnASquadsPlace(Plan, WithIt.Last())
					|| !FRoom::EveryWayStaysOpenBesideBarriers(Plan, {}, WithIt, FRoom::WidestWalkerOn(Floor)))
				{
					continue;
				}
				const bool bMayStand = FRoom::MayStandAt(Floor, Late, Where, Solids);
				++(bInTheWay ? Refused : Taken);
				TestEqual(Which + (bInTheWay ? TEXT("none is placed later in their way") : TEXT("and one beside it may stand")),
						  bMayStand, !bInTheWay);
			}
			TestTrue(Which + TEXT("both were asked"), Refused > 0 && Taken > 0);

			// THE THINGS BROKEN AND THE FLOOR LOADED: the ways are as they were, for the saved distances belong to them.
			TArray<FVector> Places;
			for (AActor* Thing : Things)
			{
				Places.Add(Thing->GetActorLocation());
				Thing->Destroy();
			}
			const float WagonsWay = Wagon->WayLengthCm();
			const float TheirWay = Procession->WayLengthCm();
			Scene.Mode->RestoreWalkState(Scene.Mode->WalkStateNow());
			Wagon = Scene.Mode->SupplyWagonNow();
			Procession = Scene.Mode->FunerealProcessionNow();
			if (TestNotNull(Which + TEXT("the loaded floor has the wagon"), Wagon)
				&& TestNotNull(Which + TEXT("and the procession"), Procession))
			{
				TestEqual(Which + TEXT("the wagon's way is as long as it was"), Wagon->WayLengthCm(), WagonsWay, 1.0f);
				TestEqual(Which + TEXT("and theirs"), Procession->WayLengthCm(), TheirWay, 1.0f);
				for (const FVector& Where : Places)
				{
					TestTrue(Which + TEXT("and leads round where a thing stood"),
							 FMath::Min(Wagon->NearestToItsWayCm(Where), Procession->NearestToTheirWayCm(Where))
								 >= FRoom::WidestCreatureRadiusCm);
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("%d of %d things are as wide as they look beside the two ways"), Solid, Placed));
	TestTrue(TEXT("most things found a place"), Placed >= 50 && Solid * 2 > Placed);

	// ONCE THE WAGON GOES NOWHERE, ITS WAY IS GROUND AS ANY OTHER.
	FPlacedThingsScene Alone(*this, {FName(Effects::SupplyLinesKey)});
	ACataclysmSupplyWagon* Rolling = Alone.bReady ? Alone.Mode->SupplyWagonNow() : nullptr;
	if (!TestNotNull(TEXT("set-up: a wagon"), Rolling))
	{
		return false;
	}
	const FVector OnItsWay = Rolling->GroundPlace();
	TestTrue(TEXT("it stands on its way"), Alone.Mode->NearestToAWayAheadCm(OnItsWay) < 1.0f);
	Rolling->Deliver();
	TestTrue(TEXT("delivered it has none"), Alone.Mode->NearestToAWayAheadCm(OnItsWay) > 1.0e6f);
	return true;
}

// A CORRIDOR TWO CELLS ACROSS STAYS SO for what is wide, unless another as wide leads on; and what never was wide is not asked.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsWideWaysTest,
								 "Cataclysm.PlacedThings.AWideWayIsNotNarrowed",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsWideWaysTest::RunTest(const FString& Parameters)
{
	// A RING OF CORRIDOR ROUND A BLOCK, `Across` cells wide, with a room in each of two corners.
	const auto Ring = [](int32 Across, bool bOneSideOnly)
	{
		FCataclysmFloorPlan Plan;
		Plan.Reset(16, 16);
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			const FIntPoint At = Plan.CellAt(Index);
			const int32 In = FMath::Min(FMath::Min(At.X, At.Y), FMath::Min(15 - At.X, 15 - At.Y));
			const bool bRoom = (At.X >= 1 && At.X <= 4 && At.Y >= 1 && At.Y <= 4)
				|| (At.X >= 11 && At.X <= 14 && At.Y >= 11 && At.Y <= 14);
			const bool bOtherSide = At.X < At.Y;
			if (bRoom || (In >= 1 && In <= Across && !(bOneSideOnly && bOtherSide)))
			{
				Plan.Carve(At);
			}
		}
		Plan.Entrance = FIntPoint(2, 2);
		Plan.Exit = FIntPoint(13, 13);
		return Plan;
	};
	const auto Without = [](FCataclysmFloorPlan Plan, const TArray<FIntPoint>& Cells)
	{
		for (const FIntPoint& Cell : Cells)
		{
			Plan.Fill(Cell);
		}
		return Plan;
	};
	const FCataclysmFloorPlan One = Ring(2, /*bOneSideOnly=*/true);
	const FCataclysmFloorPlan Two = Ring(2, /*bOneSideOnly=*/false);
	const FCataclysmFloorPlan Narrow = Ring(1, /*bOneSideOnly=*/true);
	const FIntPoint InTheCorridor(8, 1);
	TestTrue(TEXT("nothing closed"), FCataclysmFloorWay::StaysWide(One, One));
	TestFalse(TEXT("one lane of the only corridor"), FCataclysmFloorWay::StaysWide(One, Without(One, {InTheCorridor})));
	TestTrue(TEXT("a corner of a room"), FCataclysmFloorWay::StaysWide(One, Without(One, {FIntPoint(1, 4)})));
	TestTrue(TEXT("one lane of one of two corridors"),
			 FCataclysmFloorWay::StaysWide(Two, Without(Two, {InTheCorridor})));
	TestFalse(TEXT("one lane of each"),
			  FCataclysmFloorWay::StaysWide(Two, Without(Two, {InTheCorridor, FIntPoint(1, 8)})));
	TestTrue(TEXT("a corridor one cell wide was never wide"),
			 FCataclysmFloorWay::StaysWide(Narrow, Without(Narrow, {FIntPoint(1, 4)})));
	TestFalse(TEXT("the middle of the room at the exit, all four corners of it"),
			  FCataclysmFloorWay::StaysWide(One, Without(One, {FIntPoint(12, 13), FIntPoint(14, 13)})));
	TestFalse(TEXT("nor where the player arrives"),
			  FCataclysmFloorWay::StaysWide(One, Without(One, {FIntPoint(1, 2), FIntPoint(3, 2)})));

	// AND HOW NEAR A PLACE IS TO THE REST OF A WAY.
	FCataclysmFloorWay Way;
	TestTrue(TEXT("no way is near to nothing"), Way.NearestCm(FVector::ZeroVector, 0.0f) > 1.0e6f);
	Way.Set({FVector(0.0, 0.0, 50.0), FVector(1000.0, 0.0, 50.0), FVector(1000.0, 1000.0, 50.0)}, {}, nullptr);
	TestEqual(TEXT("beside its first leg"), Way.NearestCm(FVector(500.0, 200.0, 0.0), 0.0f), 200.0f, 0.1f);
	TestEqual(TEXT("which is behind it now"), Way.NearestCm(FVector(100.0, 0.0, 0.0), 600.0f), 500.0f, 0.1f);
	TestEqual(TEXT("beside its second leg"), Way.NearestCm(FVector(1300.0, 700.0, 0.0), 1200.0f), 300.0f, 0.1f);
	TestEqual(TEXT("at its end"), Way.NearestCm(FVector(1000.0, 1400.0, 0.0), 2000.0f), 400.0f, 0.1f);
	return true;
}

// A SECTION BARRIER WILL OPEN, so the row of cells before it is a way although it looks like a dead end: a thing in one cell of
// it and a pillar in the other would close the only way through. Lightforged Walls, on the first floor that has such a row.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsBarrierTest,
								 "Cataclysm.PlacedThings.NothingClosesTheWayThatABarrierWillOpen",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsBarrierTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;
	using FRoom = FCataclysmPlacedThingRoom;

	FCataclysmPlacedThing Coffin = AThing(TEXT("Coffin"));
	Coffin.Rule = TEXT("ARuleOfThisTest");
	Coffin.WidthCm = 260.0f;
	const FCataclysmPlacedThings::FScopedRows Rows({Coffin});
	const FCataclysmPlacedRow Row = FCataclysmPlacedThings::All()[0];
	FPlacedThingsScene Scene(*this, {FName(Effects::LightforgedWallsKey)}, 1, /*EnemyScale=*/1.0f);
	if (!Scene.bReady)
	{
		return false;
	}

	// THE ROW: before a closed barrier, every cell of it free, closing the way once the barrier is open and not before.
	TArray<FIntPoint> Across;
	for (int32 Seed = 1; Seed <= 30 && Across.IsEmpty(); ++Seed)
	{
		Scene.Mode->DungeonSeed = Seed;
		if (!TestTrue(TEXT("set-up: the floor was reached"), Scene.Mode->GoToFloor(1)))
		{
			return false;
		}
		const FCataclysmFloorPlan& Shut = Scene.Mode->CurrentFloor->GetPlan();
		const FCataclysmFloorPlan Open = Scene.Mode->PlanWithSectionBarriersOpen();
		const TArray<TArray<FIntPoint>>& Boundaries = Scene.Mode->FloorSectionsNow().Boundaries;
		for (int32 Barrier = 0; Barrier < Boundaries.Num() && Across.IsEmpty(); ++Barrier)
		{
			if (!Scene.Mode->SectionBarrierIsClosed(Barrier) || Boundaries[Barrier].Num() < 2)
			{
				continue;
			}
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				TArray<FIntPoint> Before;
				for (const FIntPoint& Cell : Boundaries[Barrier])
				{
					const FIntPoint Beside = Cell + Step;
					if (Shut.IsFloor(Beside) && Beside != Shut.Entrance && Beside != Shut.Exit)
					{
						Before.Add(Beside);
					}
				}
				TArray<FIntPoint> ButOne = Before;
				ButOne.SetNum(FMath::Max(0, Before.Num() - 1));
				if (Before.Num() == Boundaries[Barrier].Num() && CataclysmFloorClosingSplitsAnArea(Open, Before)
					&& !CataclysmFloorClosingSplitsAnArea(Shut, Before) && !CataclysmFloorClosingSplitsAnArea(Open, ButOne))
				{
					Across = Before;
					AddInfo(FString::Printf(TEXT("seed %d, barrier %d, a row of %d cells"), Seed, Barrier, Before.Num()));
					break;
				}
			}
		}
	}
	if (!TestTrue(TEXT("set-up: one of thirty floors has such a row"), Across.Num() >= 2))
	{
		return false;
	}

	const ACataclysmDungeonFloor& Floor = *Scene.Mode->CurrentFloor;
	const FIntPoint Last = Across.Pop();
	TArray<FVector> Others;
	for (const FIntPoint& Cell : Across)
	{
		Others.Add(FRoom::InCells(Floor, *Row, Floor.WorldOfCell(Cell)));
	}
	TArray<FVector> All = Others;
	All.Add(FRoom::InCells(Floor, *Row, Floor.WorldOfCell(Last)));
	TestTrue(TEXT("while the barrier is closed nothing seems cut off"),
			 FRoom::EveryWayStaysOpen(Floor.GetPlan(), All, FRoom::WidestWalkerOn(Floor)));
	TestFalse(TEXT("yet no thing takes the last free cell"), FRoom::MayStandAt(Floor, Row, Floor.WorldOfCell(Last), Others));

	for (const FIntPoint& Cell : Across)
	{
		ACataclysmFloorObject* Thing =
			Scene.World->SpawnActor<ACataclysmFloorObject>(Floor.WorldOfCell(Cell), FRotator::ZeroRotator);
		Thing->RuleKey = Coffin.Rule;
		Thing->PutOnItsLook();
		TestTrue(TEXT("the others stand, as wide as they look"), FRoom::SolidRadiusOf(Thing) > 0.0f);
	}
	TestFalse(TEXT("nor does a pillar"), FRoom::MayCloseCells(Floor, {Last}));
	const FCataclysmFloorPlan& Plan = Floor.GetPlan();
	const FCataclysmFloorPlan Open = Scene.Mode->PlanWithSectionBarriersOpen();
	for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
	{
		const FIntPoint Cell = Plan.CellAt(Index);
		const FIntPoint Off = Cell - Last;
		if (Plan.IsFloor(Cell) && Cell != Plan.Entrance && Cell != Plan.Exit && FMath::Max(FMath::Abs(Off.X), FMath::Abs(Off.Y)) > 5
			&& !CataclysmFloorClosingSplitsAnArea(Open, {Cell}) && !CataclysmFloorClosingSplitsAnArea(Plan, {Cell}))
		{
			TestTrue(TEXT("which may stand elsewhere"), FRoom::MayCloseCells(Floor, {Cell}));
			break;
		}
	}
	return true;
}

// NO WAY LEADS OVER A CHASM, NOR THROUGH THE THREE BY THREE CELLS ROUND IT, where its pull is not walked out of: where the
// only way past those cells is one cell wide no solid thing stands in it, and beside a solid thing no chasm opens. The
// second is asked of the draw itself, by making a thing there solid by hand and drawing again: the draw refuses other
// cells than before, and nothing but the thing's width has changed. UNTIL 2026-12-30 IT WAS THE CHASM'S OWN CELL, and
// this test looked for a chasm in a passage two cells wide; none opens there any more.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsChasmTest,
								 "Cataclysm.PlacedThings.NoWayPastAThingLeadsOverAChasm",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsChasmTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;
	using FRoom = FCataclysmPlacedThingRoom;

	FCataclysmPlacedThing Portal = AThing(TEXT("Portal"));
	Portal.Rule = TEXT("ARuleOfThisTest");
	Portal.WidthCm = 300.0f;
	const FCataclysmPlacedThings::FScopedRows Rows({Portal});
	const FCataclysmPlacedRow Row = FCataclysmPlacedThings::All()[0];
	FPlacedThingsScene Scene(*this, {FName(Effects::ThoseInTheDarkKey)});
	if (!Scene.bReady)
	{
		return false;
	}
	int32 Asked = 0;
	int32 Answered = 0;
	for (int32 Seed = 1; Seed <= 20 && Answered == 0; ++Seed)
	{
		Scene.Mode->DungeonSeed = Seed;
		if (!TestTrue(TEXT("set-up: the floor was reached"), Scene.Mode->GoToFloor(1)))
		{
			return false;
		}
		const ACataclysmDungeonFloor& Floor = *Scene.Mode->CurrentFloor;
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		const TArray<FIntPoint> Chasms = Scene.Mode->ThoseInTheDarkChasmCellsNow();
		// THE THREE BY THREE CELLS ROUND EVERY CHASM CLOSED, as the game closes them for this question.
		FCataclysmFloorPlan Crossed = Plan;
		for (const FIntPoint& Chasm : Chasms)
		{
			for (const FIntPoint& Cell : Effects::ThoseInTheDarkBlockOf(Plan, Chasm))
			{
				Crossed.Fill(Cell);
			}
		}
		// THE CELLS JUST OUTSIDE THOSE, two from a chasm, that are the only way past it.
		TSet<FIntPoint> Beside;
		for (const FIntPoint& Chasm : Chasms)
		{
			for (int32 Y = -2; Y <= 2; ++Y)
			{
				for (int32 X = -2; X <= 2; ++X)
				{
					const FIntPoint Cell = Chasm + FIntPoint(X, Y);
					if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) == 2 && Crossed.IsFloor(Cell) && Cell != Plan.Entrance
						&& Cell != Plan.Exit && CataclysmFloorClosingSplitsAnArea(Crossed, {Cell})
						&& !CataclysmFloorClosingSplitsAnArea(Plan, {Cell}))
					{
						Beside.Add(Cell);
					}
				}
			}
		}
		for (const FIntPoint& Cell : Beside)
		{
			++Asked;
			const FVector Where = Floor.WorldOfCell(Cell);
			TestTrue(TEXT("but for the chasm it could stand there"),
					 FRoom::EveryWayStaysOpen(Plan, {FRoom::InCells(Floor, *Row, Where)}, FRoom::WidestWalkerOn(Floor)));
			TestFalse(TEXT("no thing stands where only the cells round the chasm are left"), FRoom::MayStandAt(Floor, Row, Where, {}));

			ACataclysmFloorObject* Thing = Scene.World->SpawnActor<ACataclysmFloorObject>(Where, FRotator::ZeroRotator);
			Thing->RuleKey = Portal.Rule;
			Thing->PutOnItsLook();
			TestEqual(TEXT("put there, it is walked through"), FRoom::SolidRadiusOf(Thing), 0.0f);
			const auto Before = Scene.Mode->ThoseInTheDarkCountsRuleByRule();
			UCataclysmPlacedThingLook::Of(Thing)->bTakesRoom = true;
			const auto After = Scene.Mode->ThoseInTheDarkCountsRuleByRule();
			Thing->Destroy();
			Answered += After.RefusedByTheCrossingQuestion != Before.RefusedByTheCrossingQuestion
				|| After.AfterTheCrossingQuestion != Before.AfterTheCrossingQuestion ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("%d cells that are the only way past a chasm; at %d the draw changed for a solid thing"), Asked, Answered));
	TestTrue(TEXT("set-up: on one of 20 floors the way past a chasm's three by three cells is one cell wide"), Asked > 0);
	TestTrue(TEXT("no chasm opens where only a solid thing is left beside it"), Answered > 0);
	return true;
}

// A THING THAT WOULD CLOSE A WAY IS WALKED THROUGH: it has its look and nothing else of a solid one. On the stairs themselves,
// where nothing may stand.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsRefusedTest,
								 "Cataclysm.PlacedThings.AThingThatWouldCloseAWayIsWalkedThrough",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsRefusedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;
	using FRoom = FCataclysmPlacedThingRoom;

	FCataclysmPlacedThing Wide = AThing(TEXT("Wide"));
	Wide.Rule = TEXT("ARuleOfThisTest");
	FCataclysmPlacedThing Rift = AThing(TEXT("Rift"));
	Rift.Creature = TEXT("CataclysmRiftCharacter");
	const FCataclysmPlacedThings::FScopedRows Rows({Wide, Rift});
	FPlacedThingsScene Scene(*this, TArray<FName>());
	if (!Scene.bReady)
	{
		return false;
	}
	const FVector Stairs = Scene.Mode->CurrentFloor->ExitWorld();
	ACataclysmFloorObject* Object = Scene.World->SpawnActor<ACataclysmFloorObject>(Stairs, FRotator::ZeroRotator);
	Object->RuleKey = Wide.Rule;
	Object->PutOnItsLook();
	TestNotNull(TEXT("it has its look"), UCataclysmPlacedThingLook::Of(Object));
	TestTrue(TEXT("and no body"), Object->Body == nullptr);
	TestEqual(TEXT("it is as wide as nothing"), FRoom::SolidRadiusOf(Object), 0.0f);
	TestNull(TEXT("and nobody is led round it"), Object->FindComponentByClass<UNavModifierComponent>());
	const FVector Away(UCataclysmDropPickup::PickupRangeCm + 1.0f, 0.0f, 0.0f);
	TestFalse(TEXT("its reach is a drop's"), Object->IsWithinReachOf(Stairs + Away));

	const float AsMade = GetDefault<ACataclysmRiftCharacter>()->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const ACataclysmRiftCharacter* Creature =
		Scene.World->SpawnActor<ACataclysmRiftCharacter>(Stairs + FVector(0.0f, 0.0f, 200.0f), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("a creature too"), Creature))
	{
		TestNotNull(TEXT("has its look"), Creature->GetLook());
		TestEqual(TEXT("and keeps the body it had"), Creature->GetCapsuleComponent()->GetScaledCapsuleRadius(), AsMade, 0.1f);
		TestEqual(TEXT("and is as wide as nothing"), FRoom::SolidRadiusOf(Creature), 0.0f);
		TestNull(TEXT("and nobody is led round it"), Creature->FindComponentByClass<UNavModifierComponent>());
	}
	return true;
}

// WHAT IS USED UP AND STILL STANDS IS ONLY A LOOK, as a wreck is: it stops nobody, is nobody's target and shows no bar. The
// flower of Necrotic Bloom after its last wave. WITHOUT A MODEL IT STAYS THE TARGET IT WAS.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsUsedUpTest,
								 "Cataclysm.PlacedThings.WhatIsUsedUpAndStillStandsStopsNobody",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsUsedUpTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;
	using FRoom = FCataclysmPlacedThingRoom;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	for (const bool bModel : {true, false})
	{
		FCataclysmPlacedThing Flower = AThing(TEXT("Flower"));
		Flower.Creature = TEXT("CataclysmBloomCharacter");
		if (!bModel)
		{
			Flower.Parts.Add(Shape(TEXT("ThereIsNoSuchShape"), CataclysmSeenIn(EState::Gone)));
		}
		const FCataclysmPlacedThings::FScopedRows Rows({Flower});
		const FString Which = bModel ? TEXT("with its model: ") : TEXT("without: ");
		const FVector Middle(0.0f, bModel ? 0.0f : 3000.0f, 100.0f);
		ACataclysmBloomCharacter* Bloom = World->SpawnActor<ACataclysmBloomCharacter>(Middle, FRotator::ZeroRotator);
		Bloom->SetHealth(100.0f);
		Bloom->SetRarityStep(0);
		const auto Stops = [World, &Middle]()
		{
			FHitResult Hit;
			return World->SweepSingleByChannel(Hit, Middle - FVector(1000.0f, 0.0f, 0.0f), Middle + FVector(1000.0f, 0.0f, 0.0f),
											   FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(42.0f, 88.0f));
		};
		TestTrue(Which + TEXT("it stops who walks into it"), Stops());
		TestTrue(Which + TEXT("and is a target"), UCataclysmTargeting::IsHostileTo(Bloom, nullptr));
		TestFalse(Which + TEXT("with a bar"), UCataclysmCombatOverlay::DrawsNoHealthBar(Bloom));
		TestEqual(Which + TEXT("as wide as it looks"), FRoom::SolidRadiusOf(Bloom), bModel ? 100.0f : 0.0f);

		Bloom->ShowUsedUp();
		TestEqual(Which + TEXT("used up, it stops somebody"), Stops(), !bModel);
		TestEqual(Which + TEXT("used up, it is a target"), UCataclysmTargeting::IsHostileTo(Bloom, nullptr), !bModel);
		TestEqual(Which + TEXT("used up, it has no bar"), UCataclysmCombatOverlay::DrawsNoHealthBar(Bloom), bModel);
		TestEqual(Which + TEXT("used up, it is as wide as nothing"), FRoom::SolidRadiusOf(Bloom), 0.0f);
		TestNull(*(Which + TEXT("used up, nobody is led round it")), Bloom->FindComponentByClass<UNavModifierComponent>());
	}
	return true;
}

// A SOURCE RAISED TOWARD A WALL STOPS CLEAR OF IT WITH ITS MODEL'S WIDTH: the Psyker's conduit is wider than its body was.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsRaisedTest,
								 "Cataclysm.PlacedThings.ASourceIsRaisedClearOfTheWallWithItsModelsWidth",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsRaisedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FCataclysmPlacedThing Conduit = AThing(TEXT("Conduit"));
	Conduit.Creature = TEXT("CataclysmPsychicConduitCharacter");
	Conduit.WidthCm = 200.0f;
	Conduit.HeightCm = 300.0f;
	const FCataclysmPlacedThings::FScopedRows Rows({Conduit});

	// A WALL WHOSE FACE IS 10 M AWAY.
	AActor* Wall = World->SpawnActor<AActor>();
	UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
	Box->InitBoxExtent(FVector(50.0f, 2000.0f, 2000.0f));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Box->SetCollisionObjectType(ECC_WorldStatic);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Wall->SetRootComponent(Box);
	Box->RegisterComponent();
	Wall->SetActorLocation(FVector(1050.0f, 0.0f, 0.0f));

	ACataclysmPsykerCharacter* Psyker =
		World->SpawnActor<ACataclysmPsykerCharacter>(FVector(0.0f, 0.0f, 300.0f), FRotator::ZeroRotator);
	Psyker->SetRarityStep(4);
	const ACataclysmEnemyCharacter* Source = ACataclysmFloorSourceCharacter::RaiseFor(
		Psyker, ACataclysmPsychicConduitCharacter::StaticClass(), FVector(2000.0f, 0.0f, 0.0f), 0.1f);
	if (TestNotNull(TEXT("it is raised"), Source))
	{
		TestEqual(TEXT("its edge at the wall"), static_cast<float>(Source->GetActorLocation().X), 900.0f, 3.0f);
	}
	return true;
}

// NO CREATURE OF THE FLOOR IS PLACED INSIDE A THING. Ten floors, their things as wide as a cell holds.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsPopulationTest,
								 "Cataclysm.PlacedThings.NoCreatureIsPlacedInsideAThing",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsPopulationTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;
	using FRoom = FCataclysmPlacedThingRoom;

	const TArray<FName> Rules = {FName(Effects::GrimTotemsKey), FName(Effects::PactOfTemptationKey),
								 FName(Effects::ForcedTithesKey), FName(Effects::WarBannerKey)};
	TArray<FCataclysmPlacedThing> Wide;
	for (const FName& Rule : Rules)
	{
		FCataclysmPlacedThing& Row = Wide.Add_GetRef(AThing(*Rule.ToString()));
		Row.Rule = Rule;
		Row.WidthCm = 440.0f;
	}
	const FCataclysmPlacedThings::FScopedRows Rows(Wide);
	FPlacedThingsScene Scene(*this, Rules, 1, /*EnemyScale=*/1.0f);
	if (!Scene.bReady)
	{
		return false;
	}
	int32 Creatures = 0;
	int32 Taken = 0;
	int32 Inside = 0;
	for (int32 Seed = 1; Seed <= 10; ++Seed)
	{
		Scene.Mode->DungeonSeed = Seed;
		if (!TestTrue(TEXT("set-up: the floor was reached"), Scene.Mode->GoToFloor(1)))
		{
			return false;
		}
		const TSet<FIntPoint> Cells = FRoom::CellsTakenOn(*Scene.Mode->CurrentFloor);
		Taken += Cells.Num();
		for (const TObjectPtr<ACataclysmEnemyCharacter>& Enemy : Scene.Mode->FloorEnemies)
		{
			if (IsValid(Enemy))
			{
				++Creatures;
				Inside += Cells.Contains(Scene.Mode->CurrentFloor->CellOfWorld(Enemy->GetActorLocation())) ? 1 : 0;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("%d creatures, %d cells taken by things"), Creatures, Taken));
	TestTrue(TEXT("things stand"), Taken >= 30);
	TestTrue(TEXT("and creatures"), Creatures >= 100);
	TestEqual(TEXT("none inside a thing"), Inside, 0);
	return true;
}

// WHAT A RULE SET DOWN STAYS THERE, with a model or without: a shove, a steady pull and an exchange of places leave it.
// CONTROL: an imp is moved.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsUnmovedTest,
								 "Cataclysm.PlacedThings.NothingMovesWhatARuleSetDown",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsUnmovedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;
	using FMoves = UCataclysmMovementSkill;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FCataclysmPlacedThing Flower = AThing(TEXT("Flower"));
	Flower.Creature = TEXT("CataclysmBloomCharacter");
	const FCataclysmPlacedThings::FScopedRows Rows({Flower});

	// THE FLOWER HAS A MODEL HERE, THE PORTAL HAS NO ROW AND SO NONE.
	const TPair<UClass*, bool> Cases[] = {{ACataclysmBloomCharacter::StaticClass(), false},
										  {ACataclysmPortalCharacter::StaticClass(), false},
										  {ACataclysmImpCharacter::StaticClass(), true}};
	double Y = 0.0;
	for (const TPair<UClass*, bool>& Case : Cases)
	{
		const FString Which = Case.Key->GetName() + TEXT(": ");
		ACataclysmEnemyCharacter* One =
			World->SpawnActor<ACataclysmEnemyCharacter>(Case.Key, FVector(0.0, Y, 300.0), FRotator::ZeroRotator);
		Y += 3000.0;
		if (!TestNotNull(*(Which + TEXT("it stands")), One))
		{
			return false;
		}
		One->SetHealth(100.0f);
		One->SetRarityStep(0);
		const FVector Stood = One->GetActorLocation();
		UCataclysmMovement::MoveWithoutSticking(One, FVector(100.0f, 0.0f, 0.0f));
		TestEqual(Which + TEXT("a shove moves it"), !One->GetActorLocation().Equals(Stood, 0.1), Case.Value);
		const FVector Then = One->GetActorLocation();
		UCataclysmSkillEffects::DrawSteadily(nullptr, One, Then + FVector(500.0f, 0.0f, 0.0f), 50.0f);
		TestEqual(Which + TEXT("a steady pull moves it"), !One->GetActorLocation().Equals(Then, 0.1), Case.Value);
		TestEqual(Which + TEXT("a skill may take it along or change places with it"), FMoves::CanBeRelocatedByARow(One),
				  Case.Value);
	}
	return true;
}

// A PLAYER WHOSE SAVE HOLDS A PLACE INSIDE A THING STANDS BESIDE IT AFTER THE LOAD, and one saved anywhere else stands where it
// was saved. The save is of a time when the thing was walked through.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsSavedInsideTest,
								 "Cataclysm.PlacedThings.APlayerSavedInsideAThingStandsBesideIt",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsSavedInsideTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;
	using FRoom = FCataclysmPlacedThingRoom;

	FCataclysmPlacedThing Altar = AThing(TEXT("Altar"));
	Altar.Rule = TEXT("ARuleOfThisTest");
	Altar.WidthCm = 300.0f;
	const FCataclysmPlacedThings::FScopedRows Rows({Altar});
	const FCataclysmPlacedRow Row = FCataclysmPlacedThings::All()[0];
	FPlacedThingsScene Scene(*this, TArray<FName>());
	if (!Scene.bReady)
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = nullptr;
	for (TActorIterator<ACataclysmPlayerCharacter> It(Scene.World); It; ++It)
	{
		Player = *It;
	}
	const ACataclysmDungeonFloor& Floor = *Scene.Mode->CurrentFloor;
	const FCataclysmFloorPlan& Plan = Floor.GetPlan();
	FVector Stands = FVector::ZeroVector;
	bool bFound = false;
	for (int32 Index = 0; Index < Plan.Cells.Num() && !bFound; ++Index)
	{
		const FIntPoint Cell = Plan.CellAt(Index);
		Stands = Floor.WorldOfCell(Cell);
		bFound = Plan.IsFloor(Cell) && Cell != Plan.Entrance && Cell != Plan.Exit && FRoom::MayStandAt(Floor, Row, Stands, {});
	}
	if (!TestTrue(TEXT("set-up: a cell for the thing"), bFound) || !TestNotNull(TEXT("set-up: a player"), Player))
	{
		return false;
	}

	FCataclysmSavedCharacterPlacement Saved;
	Saved.Health = 10.0f;
	const FVector Up(0.0f, 0.0f, Player->GetSimpleCollisionHalfHeight() + 5.0f);
	const double Touching = 150.0 + Player->GetSimpleCollisionRadius();
	for (const FVector& Off : {FVector::ZeroVector, FVector(0.0f, 40.0f, 0.0f)})
	{
		Saved.Location = Stands + Up + Off;
		FCataclysmSaveApply::PlacementInto(*Player, Saved);
		TestTrue(TEXT("without the thing it stands where it was saved"), Player->GetActorLocation().Equals(Saved.Location, 0.1));
	}

	ACataclysmFloorObject* Thing = Scene.World->SpawnActor<ACataclysmFloorObject>(Stands, FRotator::ZeroRotator);
	Thing->RuleKey = Altar.Rule;
	Thing->PutOnItsLook();
	TestEqual(TEXT("set-up: the thing is solid"), FRoom::SolidRadiusOf(Thing), 150.0f);
	for (const FVector& Off : {FVector::ZeroVector, FVector(0.0f, 40.0f, 0.0f)})
	{
		Saved.Location = Stands + Up + Off;
		FCataclysmSaveApply::PlacementInto(*Player, Saved);
		const FVector Now = Player->GetActorLocation();
		TestTrue(TEXT("with it, it stands outside it"), FVector::Dist2D(Now, Stands) >= Touching - 0.1);
		TestTrue(TEXT("and close to it"), FVector::Dist2D(Now, Stands) <= Touching + 15.0);
		TestTrue(TEXT("on the floor's ground"), Plan.IsFloor(Floor.CellOfWorld(Now)));
	}
	Saved.Location = Floor.EntranceWorld() + Up;
	FCataclysmSaveApply::PlacementInto(*Player, Saved);
	TestTrue(TEXT("saved elsewhere, it stands there"), Player->GetActorLocation().Equals(Saved.Location, 0.1));
	return true;
}

namespace CataclysmPlacedThingsTest
{
	/** A creature of the floor's own, which one blow of the player kills. */
	ACataclysmEnemyCharacter* OneToSlay(FPlacedThingsScene& Scene, int32 Index)
	{
		ACataclysmEnemyCharacter* One = Scene.World->SpawnActor<ACataclysmImpCharacter>(
			FVector(400.0f * (Index + 1), 0.0f, 0.0f), FRotator::ZeroRotator);
		if (One)
		{
			Scene.Mode->FloorEnemies.Add(One);
		}
		return One;
	}

	bool Slay(FAutomationTestBase& Test, FPlacedThingsScene& Scene, ACataclysmEnemyCharacter* Victim)
	{
		APlayerController* Controller = Scene.World->GetFirstPlayerController();
		UAbilitySystemComponent* Abilities = Victim ? Victim->GetAbilitySystemComponent() : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a creature to slay"), Abilities) || !Controller)
		{
			return false;
		}
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
		Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
		Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		FCataclysmHitDelivery NoRetaliation;
		NoRetaliation.bCannotBeRetaliatedAgainst = true;
		UCataclysmSkillEffects::ApplyHit(Controller->GetPawn(), Victim, 100000.0f, FGameplayTagContainer(), NoRetaliation);
		return Test.TestTrue(TEXT("set-up: it is slain"), UCataclysmSkillEffects::IsDead(Victim));
	}

	void OneBeat(FPlacedThingsScene& Scene) { Scene.Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks); }

	/** Which parts are seen, a letter for each: x seen, - not. */
	FString SeenParts(const ACataclysmRuleModel* Model)
	{
		FString Out;
		for (int32 Part = 0; Model && Model->Look && Part < Model->Look->Row()->Parts.Num(); ++Part)
		{
			Out += Seen(Model->Look, Part) ? TEXT("x") : TEXT("-");
		}
		return Out;
	}

	float HeightOf(const ACataclysmRuleModel* Model, int32 Part)
	{
		const UStaticMeshComponent* Mesh = Model && Model->Look ? Model->Look->PartMesh(Part) : nullptr;
		return Mesh ? static_cast<float>(Mesh->GetRelativeLocation().Z) : -1.0f;
	}
}

// THE BLOOD ALTAR STANDS BESIDE THE STAIRS, its basin dry, and fills with the deaths the rule counts: some of it runs over from
// near the half, and at the most the rule counts it is full. No ring is drawn then. The next floor's is dry again.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsBloodAltarTest,
								 "Cataclysm.PlacedThings.TheBloodAltarStandsBesideTheStairsAndFillsWithTheDeaths",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsBloodAltarTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	const FName Rule(Effects::BloodAltarKey);
	const FCataclysmPlacedThings::FScopedRows Rows(CataclysmPlacedShapes::OfRules({Rule}));
	FPlacedThingsScene Scene(*this, {Rule});
	const ACataclysmRuleModel* Altar = Scene.bReady ? Scene.Mode->RuleModelNow(Rule) : nullptr;
	if (!TestNotNull(TEXT("the altar stands as the floor is entered"), Altar))
	{
		return false;
	}
	const ACataclysmDungeonFloor& Floor = *Scene.Mode->CurrentFloor;
	TestTrue(TEXT("on the cell beside the stairs that is the altar's"),
			 Altar->GetActorLocation().Equals(Scene.Mode->ExitAltarWorld(Rule), 0.1));
	TestTrue(TEXT("and not on theirs"), Floor.CellOfWorld(Altar->GetActorLocation()) != Floor.GetPlan().Exit);
	TestNotNull(TEXT("it stops whoever walks into it"), Altar->Body.Get());
	TestEqual(TEXT("its basin is dry"), SeenParts(Altar), FString(TEXT("x----")));

	OneBeat(Scene);
	int32 Rings = 0;
	for (TActorIterator<ACataclysmGroundZone> It(Scene.World); It; ++It)
	{
		Rings += IsValid(*It) ? 1 : 0;
	}
	TestEqual(TEXT("and no ring is drawn"), Rings, 0);

	ACataclysmEnemyCharacter* Dead = OneToSlay(Scene, 0);
	if (!Slay(*this, Scene, Dead))
	{
		return false;
	}
	OneBeat(Scene);
	Altar->Look->Advance(5.0f);
	TestEqual(TEXT("one death, and some blood is in it"), SeenParts(Altar), FString(TEXT("xx---")));
	TestEqual(TEXT("a little of it"), HeightOf(Altar, 1), 71.0f + 18.0f / 30.0f, 0.1f);

	FCataclysmDeathNotice Notice;
	Notice.Victim = Dead;
	const auto FeedTo = [&](int32 Deaths)
	{
		while (Scene.Mode->BloodAltarDeathsNow() < Deaths)
		{
			UCataclysmCombatEvents::In(Scene.World)->OnDeath.Broadcast(Notice);
		}
		OneBeat(Scene);
	};
	FeedTo(30);
	TestTrue(TEXT("the blood rises and does not jump"), Altar->Look->IsComponentTickEnabled());
	Altar->Look->Advance(5.0f);
	TestEqual(TEXT("half: some has run over"), SeenParts(Altar), FString(TEXT("xx-x-")));
	TestEqual(TEXT("and it is as high as the half"), HeightOf(Altar, 1), 89.0f, 0.1f);
	FeedTo(Effects::BloodAltarDeathsToCeiling);
	Altar->Look->Advance(5.0f);
	TestEqual(TEXT("full"), SeenParts(Altar), FString(TEXT("x-x-x")));
	TestEqual(TEXT("to the brim"), HeightOf(Altar, 2), 96.0f, 0.1f);

	TestTrue(TEXT("the next floor"), Scene.Mode->GoToFloor(2));
	const ACataclysmRuleModel* Next = Scene.Mode->RuleModelNow(Rule);
	int32 Altars = 0;
	for (TActorIterator<ACataclysmRuleModel> It(Scene.World); It; ++It)
	{
		Altars += IsValid(*It) ? 1 : 0;
	}
	TestEqual(TEXT("has one altar"), Altars, 1);
	TestTrue(TEXT("a dry one"), Next && SeenParts(Next) == TEXT("x----"));
	return true;
}

// THE WINGS OF THE BLOOD GATES LIE ON THE STAIRS, whose blocks are down under them. The groove fills with each death that
// counts; at the number that opens the stairs it is seen full first; then the bolts burst, the wings open, the blocks come up
// and nobody can go down before.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsBloodGatesTest,
								 "Cataclysm.PlacedThings.TheBloodGatesFillAndOpenAndTheStairsRiseThen",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsBloodGatesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	const FName Rule(Effects::BloodGatesKey);
	const FCataclysmPlacedThings::FScopedRows Rows(CataclysmPlacedShapes::OfRules({Rule}));
	FPlacedThingsScene Scene(*this, {Rule});
	const ACataclysmRuleModel* Gates = Scene.bReady ? Scene.Mode->RuleModelNow(Rule) : nullptr;
	if (!TestNotNull(TEXT("the wings lie there as the floor is entered"), Gates))
	{
		return false;
	}
	ACataclysmDungeonStairs* Stairs = Scene.Mode->Stairs;
	TestTrue(TEXT("on the stairs"), Gates->GetActorLocation().Equals(Stairs->GetActorLocation(), 0.1));
	TestNull(TEXT("and stop nobody"), Gates->Body.Get());
	// sill, wing, wing, blood, blood, bolts, burst bolts
	const FString Shut = TEXT("xxxxxx-");
	const FString Open = TEXT("xxx---x");
	TestEqual(TEXT("a floor with nothing to slay has them open"), SeenParts(Gates), Open);
	TestFalse(TEXT("and its stairs stand"), Stairs->AreDown());

	TArray<ACataclysmEnemyCharacter*> Placed;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Placed.Add(OneToSlay(Scene, Index));
	}
	OneBeat(Scene);
	Gates->Look->Advance(5.0f);
	TestEqual(TEXT("with four creatures they are shut"), SeenParts(Gates), Shut);
	TestEqual(TEXT("and their groove is empty"), HeightOf(Gates, 3), 11.2f, 0.05f);
	TestTrue(TEXT("the stairs lie under them"), Stairs->AreDown());
	TestFalse(TEXT("and are hidden"), Stairs->AreSeen());
	TestFalse(TEXT("**and no grate is seen with the wings, whose own rule holds the stairs**"), Stairs->AreBarred() || Stairs->GrateIsSeen());
	TestEqual(TEXT("none of their blocks is higher than the wings"), Stairs->HeightOfStep(2),
			  ACataclysmDungeonGameMode::GatesLidCm, 0.01f);

	if (!Slay(*this, Scene, Placed[0]))
	{
		return false;
	}
	OneBeat(Scene);
	Gates->Look->Advance(5.0f);
	TestEqual(TEXT("one of two: half full"), HeightOf(Gates, 3), 13.1f, 0.05f);
	TestEqual(TEXT("and shut"), SeenParts(Gates), Shut);

	if (!Slay(*this, Scene, Placed[1]))
	{
		return false;
	}
	OneBeat(Scene);
	TestFalse(TEXT("two of two: the rule lets one down"), Scene.Mode->BloodGatesSealTheStairs());
	TestEqual(TEXT("but the groove is seen full first"), SeenParts(Gates), Shut);
	TestTrue(TEXT("and until then nobody goes down"), Stairs->bWaitsForItsLid);
	Gates->Look->Advance(5.0f);
	TestEqual(TEXT("it is full"), HeightOf(Gates, 3), 15.0f, 0.05f);
	OneBeat(Scene);
	TestEqual(TEXT("then they open"), SeenParts(Gates), Open);
	TestTrue(TEXT("the stairs are down as the wings begin"), Stairs->AreDown() && Stairs->bWaitsForItsLid);
	// WHERE THE FAR EDGE OF A WING IS FROM ITS HINGES: shut toward the seam, which is +Y for the left one.
	const auto FarEdge = [Gates](int32 Wing)
	{
		return Gates->Look->PartMesh(Wing)->GetRelativeRotation().RotateVector(FVector(0.0, Wing == 1 ? 1.0 : -1.0, 0.0))
			* FVector(1.0, Wing == 1 ? 1.0 : -1.0, 1.0);
	};
	Gates->Look->SetSigns(3);
	Gates->Look->Advance(0.85f);
	for (const int32 Wing : {1, 2})
	{
		TestTrue(TEXT("a wing goes over the top and not through the floor"), FarEdge(Wing).Z > 0.6);
	}
	Gates->Look->Advance(5.0f);
	for (const int32 Wing : {1, 2})
	{
		TestTrue(TEXT("a wing with ground beside it lies open on the floor"), FarEdge(Wing).Y < -0.99 && FarEdge(Wing).Z < 0.0);
		TestEqual(TEXT("21 cm of it in the floor"), HeightOf(Gates, Wing), 15.0f, 0.1f);
	}
	Gates->Look->SetSigns(1);
	Gates->Look->Advance(5.0f);
	TestTrue(TEXT("the left one alone has ground"), FarEdge(1).Y < -0.99);
	TestTrue(TEXT("the right one stands upright"), FarEdge(2).Z > 0.999);
	TestEqual(TEXT("on its hinges"), HeightOf(Gates, 2), 18.0f, 0.1f);

	// WHICH HAS GROUND is asked of the floor beside the hinges, and of what stands there.
	const FCataclysmFloorPlan& Plan = Scene.Mode->CurrentFloor->GetPlan();
	const uint32 Has = Scene.Mode->WingsWithGround(*Gates);
	for (const int32 Wing : {1, 2})
	{
		const FVector To = Gates->Look->GetComponentTransform().TransformVectorNoScale(FVector(0.0, Wing == 1 ? -1.0 : 1.0, 0.0));
		const FIntPoint Cell = Plan.Exit + FIntPoint(FMath::RoundToInt32(To.X), FMath::RoundToInt32(To.Y));
		TestEqual(TEXT("a wing has ground where the floor goes on"), (Has & (1u << (Wing - 1))) != 0, Plan.IsFloor(Cell));
	}
	Stairs->AdvanceSteps(5.0f);
	TestFalse(TEXT("and the stairs are up"), Stairs->AreDown());
	TestTrue(TEXT("and seen"), Stairs->AreSeen());
	TestEqual(TEXT("as high as they were"), Stairs->HeightOfStep(2), 60.0f, 0.01f);
	TestFalse(TEXT("and one goes down"), Stairs->bWaitsForItsLid);
	OneBeat(Scene);
	TestTrue(TEXT("which stays so"), !Stairs->AreDown() && !Stairs->bWaitsForItsLid && SeenParts(Gates) == Open);
	return true;
}

// THE INFERNAL SEAL LACKS ITS FOUR QUARTERS, and each bearer carries its own on its back. Its death brings that one back, in any
// order. With the last the seal breaks and its halves slide off the rising stairs. WITH THE BLOOD GATES ON THE SAME FLOOR it
// lies on their wings, and the stairs rise only when both are open.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsInfernalSealTest,
								 "Cataclysm.PlacedThings.TheInfernalSealGetsEachBearersQuarterBackAndSplits",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsInfernalSealTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmPlacedThingsTest;

	const FName Rule(Effects::InfernalSealsKey);
	const FName GatesRule(Effects::BloodGatesKey);
	const FCataclysmPlacedThings::FScopedRows Rows(CataclysmPlacedShapes::OfRules({Rule, GatesRule}));
	for (const bool bWithGates : {false, true})
	{
		const TArray<FName> Rules = bWithGates ? TArray<FName>{GatesRule, Rule} : TArray<FName>{Rule};
		FPlacedThingsScene Scene(*this, Rules);
		if (!Scene.bReady)
		{
			return false;
		}
		TestNull(TEXT("no creature, no seal"), Scene.Mode->RuleModelNow(Rule));
		TArray<ACataclysmEnemyCharacter*> Placed;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Placed.Add(OneToSlay(Scene, Index));
		}
		Scene.Mode->ChooseTheSealBearers();
		const TArray<ACataclysmEnemyCharacter*> Bearers = Scene.Mode->InfernalSealBearersNow();
		OneBeat(Scene);
		const ACataclysmRuleModel* Seal = Scene.Mode->RuleModelNow(Rule);
		const ACataclysmRuleModel* Gates = Scene.Mode->RuleModelNow(GatesRule);
		ACataclysmDungeonStairs* Stairs = Scene.Mode->Stairs;
		if (!TestNotNull(TEXT("the seal lies there"), Seal) || !TestEqual(TEXT("set-up: four bearers"), Bearers.Num(), 4)
			|| !TestEqual(TEXT("the gates with it, where they are"), Gates != nullptr, bWithGates))
		{
			return false;
		}
		const auto SettleAll = [&]()
		{
			Seal->Look->Advance(5.0f);
			if (Gates)
			{
				Gates->Look->Advance(5.0f);
			}
		};
		SettleAll();
		TestTrue(TEXT("on the stairs"), Seal->GetActorLocation().Equals(Stairs->GetActorLocation(), 0.1));
		// bed, four quarters, half, half
		TestEqual(TEXT("without its quarters"), SeenParts(Seal), FString(TEXT("x------")));
		TestEqual(TEXT("on the floor, or on the wings"), HeightOf(Seal, 0), bWithGates ? 28.0f : 0.0f, 0.05f);
		TestFalse(TEXT("**no grate with it**"), Stairs->AreBarred() || Stairs->GrateIsSeen());
		TestEqual(TEXT("the stairs lie under it"), Stairs->HeightOfStep(2),
				  bWithGates ? ACataclysmDungeonGameMode::BothLidCm : ACataclysmDungeonGameMode::SealLidCm, 0.01f);
		for (const ACataclysmEnemyCharacter* Bearer : Bearers)
		{
			const UStaticMeshComponent* Quarter = ACataclysmRuleModel::OnTheBackOf(*Bearer);
			if (TestNotNull(TEXT("each bearer has a quarter on its back"), Quarter))
			{
				TestEqual(TEXT("which moves with an Imp's chest"), Quarter->GetAttachSocketName(), FName(TEXT("spine_3")));
			}
		}

		// THE THIRD FIRST, and its own quarter comes back and no other.
		const TCHAR* const Then[] = {TEXT("x--x---"), TEXT("xx-x---"), TEXT("xx-xx--"), TEXT("xxxxx--")};
		int32 Fallen = 0;
		for (const int32 Index : {2, 0, 3, 1})
		{
			if (!Slay(*this, Scene, Bearers[Index]))
			{
				return false;
			}
			OneBeat(Scene);
			TestEqual(TEXT("its quarter is back"), SeenParts(Seal), FString(Then[Fallen]));
			TestTrue(TEXT("and still falls"), HeightOf(Seal, 1 + Index) > 100.0f);
			TestTrue(TEXT("nobody goes down yet"), Stairs->AreDown());
			if (++Fallen < 4)
			{
				SettleAll();
				TestEqual(TEXT("then it lies in its place"), HeightOf(Seal, 1 + Index), HeightOf(Seal, 0), 0.05f);
				TestTrue(TEXT("and the rule holds the stairs"), Scene.Mode->InfernalSealsSealTheStairs());
			}
		}
		TestFalse(TEXT("the rule is open with the fourth"), Scene.Mode->InfernalSealsSealTheStairs());
		TestTrue(TEXT("but nobody goes down before it splits"), Stairs->bWaitsForItsLid);
		SettleAll();
		OneBeat(Scene);
		const FString Halves = TEXT("-----xx");
		TestTrue(TEXT("then it breaks"), Seal->Look->State() == EState::Other && SeenParts(Seal) == Halves);
		TestTrue(TEXT("and the gates under it are shut"), !Gates || Gates->Look->State() == EState::Damaged);
		SettleAll();
		OneBeat(Scene);
		TestTrue(TEXT("and slides off"), Seal->Look->State() == EState::Gone && SeenParts(Seal) == Halves);
		TestTrue(TEXT("as the gates open"), !Gates || Gates->Look->State() == EState::Gone);
		SettleAll();
		TestEqual(TEXT("a half leans on the blocks"), HeightOf(Seal, 5), 58.0f, 0.1f);
		Stairs->AdvanceSteps(5.0f);
		TestTrue(TEXT("and the stairs are up and free"), !Stairs->AreDown() && !Stairs->bWaitsForItsLid);
	}
	return true;
}

// ON THE SENTINEL'S BACK IT WAS INSIDE THE ROCK, 25 cm deep, and his tail and his gun were over it: nobody saw it. It lies on the
// gun, and as he waits, walks and fires no rock beside it reaches higher than two thirds of its thickness.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlacedThingsSentinelBearsTest,
								 "Cataclysm.PlacedThings.TheQuarterOnASentinelLiesOverHisRockWhateverHeDoes",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPlacedThingsSentinelBearsTest::RunTest(const FString& Parameters)
{
	const TCHAR* const Quarter = TEXT("/Game/Models/DemonicThings/SM_Demonic_InfernalSeal_quarter1.SM_Demonic_InfernalSeal_quarter1");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmCorruptedSentinelCharacter* Sentinel =
		World->SpawnActor<ACataclysmCorruptedSentinelCharacter>(FVector::ZeroVector, FRotator::ZeroRotator, Always);
	USkeletalMeshComponent* Skin = Sentinel ? Sentinel->GetMesh() : nullptr;
	const UStaticMesh* Iron = LoadObject<UStaticMesh>(nullptr, Quarter, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!TestNotNull(TEXT("a Sentinel"), Skin))
	{
		return false;
	}
	if (!Iron || !Skin->GetSkeletalMeshAsset() || !Sentinel->IdleAnimation || !Sentinel->JogAnimation || !Sentinel->BoltAnimation)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Sentinel's or the seal's files are not present: whether the quarter is seen on him"));
		return true;
	}
	ACataclysmRuleModel::PutOnTheBack(*Sentinel, Quarter, ACataclysmRuleModel::SealQuartersMiddle);
	const UStaticMeshComponent* Borne = ACataclysmRuleModel::OnTheBackOf(*Sentinel);
	if (!TestNotNull(TEXT("he bears it"), Borne))
	{
		return false;
	}
	TestEqual(TEXT("which moves with his gun"), Borne->GetAttachSocketName(), FName(TEXT("gun")));

	const FBox Size = Iron->GetBoundingBox();
	const FSkeletalMeshLODRenderData& Render = Skin->GetSkeletalMeshRenderData()->LODRenderData[0];
	// THE NEAREST DETAIL, whichever would be drawn.
	Skin->SetForcedLOD(1);
	for (UAnimSequence* Clip : {Sentinel->IdleAnimation.Get(), Sentinel->JogAnimation.Get(), Sentinel->BoltAnimation.Get()})
	{
		Skin->PlayAnimation(Clip, /*bLooping=*/true);
		double Highest = -UE_BIG_NUMBER;
		double LeastUp = 1.0;
		for (int32 Moment = 0; Moment < 8; ++Moment)
		{
			Skin->SetPosition(Clip->GetPlayLength() * Moment / 8.0f, /*bFireNotifies=*/false);
			Skin->TickAnimation(0.0f, /*bNeedsValidRootMotion=*/false);
			Skin->RefreshBoneTransforms(nullptr);
			TArray<FMatrix44f> Bones;
			TArray<FVector3f> Bent;
			Skin->CacheRefToLocalMatrices(Bones);
			USkinnedMeshComponent::ComputeSkinnedPositions(Skin, Bent, Bones, Render, *Skin->GetSkinWeightBuffer(0));
			const FTransform Lies = Borne->GetSocketTransform(NAME_None);
			LeastUp = FMath::Min(LeastUp, Lies.GetUnitAxis(EAxis::Z).Z);
			for (const FVector3f& Corner : Bent)
			{
				const FVector Spot = Lies.InverseTransformPosition(Skin->GetComponentTransform().TransformPosition(FVector(Corner)));
				// WITHIN ITS OUTLINE, a quarter of a disc, and not what is far under it.
				if (Spot.X > 4.0 && Spot.Y < -4.0 && Spot.Size2D() < 118.0 && Spot.Z > -60.0)
				{
					Highest = FMath::Max(Highest, Spot.Z);
				}
			}
		}
		const double Third = Size.GetSize().Z / 3.0;
		TestTrue(*FString::Printf(TEXT("%s: its top is %.1f cm over the highest rock beside it, wanted %.1f (in its file's size)"),
								  *Clip->GetName(), Size.Max.Z - Highest, Third),
				 Highest > -60.0 && Size.Max.Z - Highest >= Third);
		TestTrue(*FString::Printf(TEXT("%s: its face looks up, %.2f"), *Clip->GetName(), LeastUp), LeastUp > 0.9);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
