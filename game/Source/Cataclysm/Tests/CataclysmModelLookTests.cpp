// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmModelLookStore.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Looks made of models, 2026-12-23, which the Void and Death share. How one looks is judged in pictures. HERE: where it is put and what it
 * hangs on, that it moves and grows without opening again, how it goes, and that it ends with its body and with the floor. With the
 * engine's own cube, because no model of a skill is needed for any of it.
 */
namespace CataclysmModelLookTest
{
	const TCHAR* const Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const Ball = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* const Skin = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
	/** Not round, so that a place on the floor is never the world's nought by chance. */
	constexpr float FloorCm = 37.0f;

	FCataclysmModelPiece Piece(const FVector& At, float Seconds = 0.0f, const TCHAR* Model = Cube)
	{
		FCataclysmModelPiece Made;
		Made.Model = Model;
		Made.Material = Skin;
		Made.Stands = FTransform(At);
		Made.Seconds = Seconds;
		Made.LengthCm = 200.0f;
		Made.SizeCm = 40.0f;
		Made.Bend = 1.5f;
		return Made;
	}

	/** A floor 20 metres square whose top is at this height, with its middle here. */
	void LayModelLookFloor(UWorld& World, const FVector2D& Middle, float TopCm)
	{
		const FVector At(Middle, TopCm - 20.0f);
		AActor* Floor = World.SpawnActor<AActor>(At, FRotator::ZeroRotator);
		UBoxComponent* Body = NewObject<UBoxComponent>(Floor);
		Body->InitBoxExtent(FVector(1000.0f, 1000.0f, 20.0f));
		Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Body->SetCollisionObjectType(ECC_WorldStatic);
		Body->SetCollisionResponseToAllChannels(ECR_Block);
		Floor->SetRootComponent(Body);
		Body->RegisterComponent();
		Floor->SetActorLocation(At);
	}

	FVector PlaceOf(const ACataclysmModelLook& Look, int32 Index = 0, const TCHAR* Model = Cube)
	{
		FTransform Stands;
		const UInstancedStaticMeshComponent* Part = Look.DrawnWith(Model);
		return Part && Part->GetInstanceTransform(Index, Stands, /*bWorldSpace=*/true) ? Stands.GetLocation() : FVector(UE_BIG_NUMBER);
	}

	TArray<float> ToldOf(const ACataclysmModelLook& Look, int32 Index = 0)
	{
		const UInstancedStaticMeshComponent* Part = Look.DrawnWith(Cube);
		return Part ? TArray<float>(&Part->PerInstanceSMCustomData[Index * ACataclysmModelLook::NumbersEach], ACataclysmModelLook::NumbersEach)
					: TArray<float>();
	}

	/** What its material was told under this name, or minus one when it was told nothing. */
	float MaterialsOwn(const ACataclysmModelLook& Look, FName Name)
	{
		const UInstancedStaticMeshComponent* Part = Look.DrawnWith(Cube);
		const UMaterialInstanceDynamic* Its = Part ? Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)) : nullptr;
		const FScalarParameterValue* Told =
			Its ? Its->ScalarParameterValues.FindByPredicate([Name](const FScalarParameterValue& One) { return One.ParameterInfo.Name == Name; })
				: nullptr;
		return Told ? Told->ParameterValue : -1.0f;
	}

	/** The world's time as a material is told it. */
	float NowIn(const UWorld& World)
	{
		return static_cast<float>(World.GetTimeSeconds());
	}
}

#define CATACLYSM_MODEL_LOOK_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookPlacesTest, "Cataclysm.ModelLook.ItIsPutAtAPointOnABodyOrOnABone")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	UStaticMesh* Shape = NewObject<UStaticMesh>();
	UStaticMeshSocket* Hand = NewObject<UStaticMeshSocket>(Shape);
	Hand->SocketName = TEXT("Hand");
	Hand->RelativeLocation = FVector(0.0, 50.0, 0.0);
	Shape->AddSocket(Hand);
	AActor* Body = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	UStaticMeshComponent* Limb = NewObject<UStaticMeshComponent>(Body);
	Limb->SetStaticMesh(Shape);
	Limb->SetMobility(EComponentMobility::Movable);
	Body->SetRootComponent(Limb);
	Limb->RegisterComponent();

	FCataclysmModelPiece Second = Piece(FVector(300.0, 100.0, 70.0));
	Second.Own = 0.25f;
	Second.LateSeconds = 0.3f;
	Second.SeeThrough = 0.5f;
	const FCataclysmModelPiece Pieces[] = {Piece(FVector(100.0, 20.0, 50.0)), Second};
	const ACataclysmModelLook* Alone = ACataclysmModelLook::Show(*Body, Pieces);
	const FCataclysmModelPiece One[] = {Piece(FVector(100.0, 0.0, 0.0))};
	const ACataclysmModelLook* OnTheBody = ACataclysmModelLook::Show(*Body, One, {Limb});
	const ACataclysmModelLook* OnTheHand = ACataclysmModelLook::Show(*Body, One, {Limb, TEXT("Hand")});
	if (!TestNotNull(TEXT("one is shown at a point"), Alone) || !TestNotNull(TEXT("one on a body"), OnTheBody)
		|| !TestNotNull(TEXT("and one on a bone"), OnTheHand))
	{
		return false;
	}
	TestEqual(TEXT("two of one model are one drawn thing"), Alone->CountOf(Cube), 2);
	TestEqual(TEXT("each at its own place"), PlaceOf(*Alone, 1), FVector(300.0, 100.0, 70.0), 0.1f);
	const TArray<float> Told = ToldOf(*Alone, 1);
	const float Meant[] = {0.3f, 0.0f, 0.25f, 200.0f, 40.0f, 1.5f, 0.5f};
	for (int32 Index = 0; Index < ACataclysmModelLook::NumbersEach; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("its material is told number %d"), Index), Told[Index], Meant[Index], 0.001f);
	}
	TestEqual(TEXT("one on a bone begins where it was asked for too"), PlaceOf(*OnTheHand), FVector(100.0, 0.0, 0.0), 0.1f);

	Body->SetActorLocation(FVector(0.0, 0.0, 500.0));
	TestEqual(TEXT("the one at a point stays"), PlaceOf(*Alone), FVector(100.0, 20.0, 50.0), 0.1f);
	TestEqual(TEXT("the one on the body goes with it"), PlaceOf(*OnTheBody), FVector(100.0, 0.0, 500.0), 0.1f);
	Hand->RelativeLocation.X += 30.0;
	Limb->UpdateChildTransforms();
	TestEqual(TEXT("the one on the bone goes with the bone"), PlaceOf(*OnTheHand), FVector(130.0, 0.0, 500.0), 0.1f);
	TestEqual(TEXT("and the one on the body does not"), PlaceOf(*OnTheBody), FVector(100.0, 0.0, 500.0), 0.1f);
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookFlatTest, "Cataclysm.ModelLook.AFlatOneLiesOnTheFloorUnderEveryWarning")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	LayModelLookFloor(*World, FVector2D::ZeroVector, FloorCm);
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	const FVector Waist(100.0, 0.0, FloorCm + 90.0);
	FCataclysmModelPiece Pieces[] = {Piece(Waist), Piece(Waist), Piece(FVector(9000.0, 0.0, 90.0))};
	Pieces[0].OverTheFloorCm = ACataclysmModelLook::FlatCm;
	Pieces[2].OverTheFloorCm = ACataclysmModelLook::FlatCm;
	const ACataclysmModelLook* Look = ACataclysmModelLook::Show(*User, Pieces);
	if (!TestNotNull(TEXT("it is shown"), Look))
	{
		return false;
	}
	const double Warning = CataclysmEffectPlacement::OnTheFloor(World, Waist).Z;
	TestEqual(TEXT("CONTROL: a warning asked for there is drawn over this floor"), Warning, static_cast<double>(FloorCm + CataclysmEffectPlacement::LiftCm), 0.2);
	TestEqual(TEXT("asked for at the waist, it lies on the floor"), PlaceOf(*Look).Z, static_cast<double>(FloorCm + ACataclysmModelLook::FlatCm), 0.2);
	TestTrue(TEXT("AND UNDER THE WARNING"), PlaceOf(*Look).Z < Warning);
	TestEqual(TEXT("one that does not ask for the floor stays where it was put"), PlaceOf(*Look, 1).Z, Waist.Z, 0.1);
	TestEqual(TEXT("and so does one with no floor under it"), PlaceOf(*Look, 2).Z, 90.0, 0.1);
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookMovesTest, "Cataclysm.ModelLook.ItMovesOverTheFloorWithoutOpeningAgain")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	LayModelLookFloor(*World, FVector2D::ZeroVector, FloorCm);
	LayModelLookFloor(*World, FVector2D(2000.0, 0.0), FloorCm + 60.0f);
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	FCataclysmModelPiece Pieces[] = {Piece(FVector(100.0, 0.0, 90.0)), Piece(FVector(150.0, 30.0, 90.0))};
	Pieces[0].OverTheFloorCm = Pieces[1].OverTheFloorCm = ACataclysmModelLook::FlatCm;
	CataclysmTestWorld::RunClock(World, 0.5f);
	ACataclysmModelLook* Look = ACataclysmModelLook::Show(*User, Pieces);
	if (!TestNotNull(TEXT("it is shown"), Look))
	{
		return false;
	}
	const TArray<float> Before = ToldOf(*Look);
	const float Born = MaterialsOwn(*Look, ACataclysmModelLook::BornAt);
	TestEqual(TEXT("CONTROL: it is told when it was born"), Born, NowIn(*World), 0.001f);
	CataclysmTestWorld::RunClock(World, 0.5f);
	Look->MoveTo(FVector(1500.0, 200.0, 0.0));
	const double Step = FloorCm + 60.0 + ACataclysmModelLook::FlatCm;
	TestEqual(TEXT("it lies on the higher floor there"), PlaceOf(*Look), FVector(1500.0, 200.0, Step), 0.2f);
	TestEqual(TEXT("and the others go with the first"), PlaceOf(*Look, 1), FVector(1550.0, 230.0, Step), 0.2f);
	Look->MoveTo(FVector(9000.0, 0.0, 0.0));
	TestEqual(TEXT("where there is no floor it keeps its height"), PlaceOf(*Look), FVector(9000.0, 0.0, Step), 0.2f);
	TestTrue(TEXT("NOTHING OPENS AGAIN: its numbers are the same"), ToldOf(*Look) == Before);
	TestEqual(TEXT("and it was born when it was"), MaterialsOwn(*Look, ACataclysmModelLook::BornAt), Born, 0.001f);
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookDrawnInTest, "Cataclysm.ModelLook.ItIsDrawnInSlowlyAtFirstAndStaysWhereItWasDrawnTo")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	const FVector Begins(100.0, 0.0, 90.0);
	const FVector There(500.0, 200.0, 190.0);
	FCataclysmModelPiece Pieces[] = {Piece(Begins), Piece(Begins + FVector(0.0, 30.0, 0.0))};
	ACataclysmModelLook* Look = ACataclysmModelLook::Show(*User, Pieces);
	if (!TestNotNull(TEXT("it is shown"), Look))
	{
		return false;
	}
	const TArray<float> Before = ToldOf(*Look);
	Look->DrawInTo(There, /*AfterSeconds=*/0.3f, /*WithinSeconds=*/1.0f);
	CataclysmTestWorld::RunClock(World, 0.25f);
	TestEqual(TEXT("it waits first"), PlaceOf(*Look), Begins, 0.1f);
	CataclysmTestWorld::RunClock(World, 0.55f);
	const double Share = FVector::Dist(PlaceOf(*Look), Begins) / FVector::Dist(There, Begins);
	TestTrue(*FString::Printf(TEXT("**HALF THE TIME, A QUARTER OF THE WAY** (%.2f)"), Share), Share > 0.18 && Share < 0.33);
	CataclysmTestWorld::RunClock(World, 0.7f);
	TestEqual(TEXT("it is there and stays"), PlaceOf(*Look), There, 0.1f);
	TestEqual(TEXT("and the others went with the first"), PlaceOf(*Look, 1), There + FVector(0.0, 30.0, 0.0), 0.1f);
	TestTrue(TEXT("NOTHING OPENS AGAIN"), ToldOf(*Look) == Before);
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookGrowsTest, "Cataclysm.ModelLook.ItGrowsWithoutOpeningAgain")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	const FCataclysmModelPiece Pieces[] = {Piece(FVector::ZeroVector)};
	ACataclysmModelLook* Look = ACataclysmModelLook::Show(*User, Pieces);
	if (!TestNotNull(TEXT("it is shown"), Look))
	{
		return false;
	}
	const TArray<float> Before = ToldOf(*Look);
	const float Born = MaterialsOwn(*Look, ACataclysmModelLook::BornAt);
	CataclysmTestWorld::RunClock(World, 0.5f);
	Look->GrowTo(2.0f, 0.4f);
	TestEqual(TEXT("it does not jump"), ToldOf(*Look)[4], 40.0f, 0.01f);
	CataclysmTestWorld::RunClock(World, 0.2f);
	TestTrue(TEXT("half way it is larger than it was and smaller than it will be"), ToldOf(*Look)[4] > 45.0f && ToldOf(*Look)[4] < 75.0f);
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestEqual(TEXT("then it is twice as wide"), ToldOf(*Look)[4], 80.0f, 0.01f);
	TestEqual(TEXT("and twice as long or deep"), ToldOf(*Look)[3], 400.0f, 0.05f);
	// AS A DENT DEEPENS: each blow counts from what was asked for, not from what the last one made of it.
	Look->GrowTo(3.0f, 0.2f);
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestEqual(TEXT("a second blow makes it three times as wide as it was asked for"), ToldOf(*Look)[4], 120.0f, 0.01f);
	for (const int32 Same : {0, 1, 2, 5, 6})
	{
		TestEqual(*FString::Printf(TEXT("NOTHING OPENS AGAIN: number %d is the same"), Same), ToldOf(*Look)[Same], Before[Same], 0.0001f);
	}
	TestEqual(TEXT("and it was born when it was"), MaterialsOwn(*Look, ACataclysmModelLook::BornAt), Born, 0.001f);
	TestEqual(TEXT("it still stays until it is closed"), Look->GetLifeSpan(), 0.0f);
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookGoesTest, "Cataclysm.ModelLook.ItGoesByItselfClosesOrBreaksIntoDots")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	FCataclysmModelPiece Late = Piece(FVector::ZeroVector, 1.0f);
	Late.LateSeconds = 0.5f;
	const FCataclysmModelPiece Timed[] = {Piece(FVector::ZeroVector, 0.7f), Late};
	const ACataclysmModelLook* ByItself = ACataclysmModelLook::Show(*User, Timed);
	FCataclysmModelPiece Half = Piece(FVector(50.0, 0.0, 0.0));
	Half.SeeThrough = 0.5f;
	const FCataclysmModelPiece Staying[] = {Piece(FVector::ZeroVector, 0.7f), Half};
	ACataclysmModelLook* Closed = ACataclysmModelLook::Show(*User, Staying);
	ACataclysmModelLook* Broken = ACataclysmModelLook::Show(*User, Staying);
	if (!TestNotNull(TEXT("one is shown"), ByItself) || !TestNotNull(TEXT("a second"), Closed) || !TestNotNull(TEXT("a third"), Broken))
	{
		return false;
	}
	TestEqual(TEXT("it goes when the last piece's time is over"), ByItself->GetLifeSpan(), 1.6f, 0.01f);
	TestEqual(TEXT("ONE PIECE WITHOUT A TIME and all of it stays"), Closed->GetLifeSpan(), 0.0f);

	CataclysmTestWorld::RunClock(World, 2.0f);
	Closed->Close();
	TestTrue(TEXT("closed, it is on its way out"), Closed->IsEnding());
	TestEqual(TEXT("its material is told when"), MaterialsOwn(*Closed, ACataclysmModelLook::ClosesAt), NowIn(*World), 0.001f);
	TestEqual(TEXT("and it is gone when the last part has played"), Closed->GetLifeSpan(), FCataclysmModelHold().ClosingSeconds, 0.001f);
	CataclysmTestWorld::RunClock(World, 0.2f);
	Closed->Close();
	Closed->BreakIntoDots(5.0f);
	TestTrue(TEXT("ASKED AGAIN, it does not begin again"), Closed->GetLifeSpan() < 0.3f && MaterialsOwn(*Closed, ACataclysmModelLook::ClosesAt) < NowIn(*World) - 0.1f);

	Broken->BreakIntoDots(0.4f);
	TestTrue(TEXT("breaking, it is on its way out too"), Broken->IsEnding());
	TestEqual(TEXT("it goes from where each stood"), ToldOf(*Broken, 1)[6], 0.5f, 0.01f);
	CataclysmTestWorld::RunClock(World, 0.2f);
	TestTrue(TEXT("half way the whole one is partly dissolved"), ToldOf(*Broken, 0)[6] > 0.2f && ToldOf(*Broken, 0)[6] < 0.8f);
	TestTrue(TEXT("and the other further"), ToldOf(*Broken, 1)[6] > ToldOf(*Broken, 0)[6]);
	CataclysmTestWorld::RunClock(World, 0.25f);
	TestEqual(TEXT("then nothing is left of the one"), ToldOf(*Broken, 0)[6], 1.0f, 0.001f);
	TestEqual(TEXT("nor of the other"), ToldOf(*Broken, 1)[6], 1.0f, 0.001f);
	TestTrue(TEXT("it did not close as well"), MaterialsOwn(*Broken, ACataclysmModelLook::ClosesAt) < 0.0f);
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookNearestTest, "Cataclysm.ModelLook.AtMostTwelveEnemiesTheNearestToTheStrikeFirst")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FVector StrikesAt(1000.0, 0.0, 0.0);
	TArray<AActor*> Struck = {nullptr};
	for (int32 Index = 0; Index < 15; ++Index)
	{
		// THE LAST MADE STANDS NEAREST, so that the order given is not the answer.
		Struck.Add(World->SpawnActor<ACataclysmImpCharacter>(StrikesAt + FVector(300.0 * (15 - Index), 0.0, 100.0), FRotator::ZeroRotator));
	}
	// ONE HIGH ABOVE IT is still the nearest, as every reach in the game is counted along the floor.
	Struck.Last()->SetActorLocation(StrikesAt + FVector(10.0, 0.0, 900.0));
	const TArray<AActor*> Shown = ACataclysmModelLook::NearestOf(Struck, StrikesAt);
	TestEqual(TEXT("twelve of fifteen"), Shown.Num(), ACataclysmModelLook::MostEnemies);
	for (int32 Index = 0; Index < Shown.Num(); ++Index)
	{
		TestTrue(*FString::Printf(TEXT("number %d from the strike comes as number %d"), Index, Index), Shown[Index] == Struck[15 - Index]);
	}
	TestEqual(TEXT("one that was struck twice counts once"), ACataclysmModelLook::NearestOf({Struck[1], Struck[1]}, StrikesAt).Num(), 1);
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookBodyTest, "Cataclysm.ModelLook.ItEndsWhenItsBodyDiesOrIsDestroyed")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	// A PLAYER, WHO IS NOT DESTROYED WHEN HE DIES, so that only the death can end it.
	ACataclysmPlayerCharacter* Dies = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 500.0, 100.0), FRotator::ZeroRotator);
	// WITH HIS STATE, which holds what a death is written on: without it `MarkDead` refuses, and he never dies.
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	AActor* Destroyed = World->SpawnActor<ACataclysmImpCharacter>(FVector(0.0, 900.0, 100.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), Dies) || !TestNotNull(TEXT("set-up: his state"), State)
		|| !TestNotNull(TEXT("set-up: an enemy"), Destroyed))
	{
		return false;
	}
	Dies->SetPlayerState(State);
	Dies->OnRep_PlayerState();
	const FCataclysmModelPiece One[] = {Piece(FVector(0.0, 500.0, 100.0))};
	const FCataclysmModelPiece Other[] = {Piece(FVector(0.0, 900.0, 100.0))};
	const ACataclysmModelLook* OnTheDying = ACataclysmModelLook::Show(*User, One, {Dies->GetRootComponent()});
	const ACataclysmModelLook* OnTheDestroyed = ACataclysmModelLook::Show(*User, Other, {Destroyed->GetRootComponent()});
	const ACataclysmModelLook* OnNobody = ACataclysmModelLook::Show(*User, One);
	if (!TestNotNull(TEXT("one is shown"), OnTheDying) || !TestNotNull(TEXT("another"), OnTheDestroyed) || !TestNotNull(TEXT("a third"), OnNobody))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestFalse(TEXT("CONTROL: while they live nothing ends"), OnTheDying->IsEnding() || OnTheDestroyed->IsEnding());
	if (!TestTrue(TEXT("set-up: the player dies"), UCataclysmSkillEffects::MarkDead(Dies)))
	{
		return false;
	}
	Destroyed->Destroy();
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestTrue(TEXT("it closes when its body dies"), OnTheDying->IsEnding());
	TestTrue(TEXT("and when its body is destroyed"), OnTheDestroyed->IsEnding());
	TestEqual(TEXT("where it was"), PlaceOf(*OnTheDestroyed), FVector(0.0, 900.0, 100.0), 0.1f);
	TestFalse(TEXT("one on nobody stays"), OnNobody->IsEnding());
	const ACataclysmModelLook* OnTheDead = ACataclysmModelLook::Show(*User, One, {Dies->GetRootComponent()});
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("one put on a body that is dead already is not ended by that"), OnTheDead && !OnTheDead->IsEnding());
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookHiddenTest, "Cataclysm.ModelLook.ItIsHiddenWhileItsBodyIs")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	AActor* Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(0.0, 500.0, 100.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	const FCataclysmModelPiece One[] = {Piece(FVector(0.0, 500.0, 100.0))};
	const ACataclysmModelLook* Sign = ACataclysmModelLook::Show(*User, One, {Enemy->GetRootComponent()});
	const ACataclysmModelLook* OnNobody = ACataclysmModelLook::Show(*User, One);
	if (!TestNotNull(TEXT("a sign is on it"), Sign) || !TestNotNull(TEXT("and one stands by itself"), OnNobody))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestFalse(TEXT("CONTROL: while the enemy is seen so is its sign"), Sign->IsHidden());
	Enemy->SetActorHiddenInGame(true);
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestTrue(TEXT("THE ENEMY IS HIDDEN AND ITS SIGN DOES NOT GIVE IT AWAY"), Sign->IsHidden());
	TestFalse(TEXT("it is not ending"), Sign->IsEnding());
	TestFalse(TEXT("one on nobody is seen as before"), OnNobody->IsHidden());
	const ACataclysmModelLook* Later = ACataclysmModelLook::Show(*User, One, {Enemy->GetRootComponent()});
	TestTrue(TEXT("one put on a hidden enemy is hidden from its first moment"), Later && Later->IsHidden());
	Enemy->SetActorHiddenInGame(false);
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestTrue(TEXT("the enemy is seen again and so are both"), !Sign->IsHidden() && Later && !Later->IsHidden());
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookLetsGoTest, "Cataclysm.ModelLook.WhatFallsOffABodyStaysWhereItFellForAsLongAsItsMaterialTakes")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	const FVector Began(0.0, 500.0, 100.0);
	const FVector Walked(300.0, 500.0, 100.0);
	const FVector WalkedOn(700.0, 500.0, 100.0);
	AActor* Walks = World->SpawnActor<ACataclysmImpCharacter>(Began, FRotator::ZeroRotator);
	AActor* Goes = World->SpawnActor<ACataclysmImpCharacter>(FVector(0.0, 900.0, 100.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: an enemy that walks"), Walks) || !TestNotNull(TEXT("set-up: one that is destroyed"), Goes))
	{
		return false;
	}
	const auto Hold = [](AActor& Body, bool bStays) { return FCataclysmModelHold{Body.GetRootComponent(), NAME_None, 1.5f, bStays}; };
	const FCataclysmModelPiece One[] = {Piece(Began)};
	const FCataclysmModelPiece Timed[] = {Piece(Began, 2.0f)};
	const FCataclysmModelPiece Other[] = {Piece(FVector(0.0, 900.0, 100.0))};
	ACataclysmModelLook* Plates = ACataclysmModelLook::Show(*User, One, Hold(*Walks, true));
	ACataclysmModelLook* Usual = ACataclysmModelLook::Show(*User, One, Hold(*Walks, false));
	const ACataclysmModelLook* RunsOut = ACataclysmModelLook::Show(*User, Timed, Hold(*Walks, true));
	const TWeakObjectPtr<ACataclysmModelLook> OnTheDestroyed = ACataclysmModelLook::Show(*User, Other, Hold(*Goes, true));
	if (!TestTrue(TEXT("set-up: all four are shown"), Plates && Usual && RunsOut && OnTheDestroyed.IsValid()))
	{
		return false;
	}
	Walks->SetActorLocation(Walked);
	TestEqual(TEXT("CONTROL: until it ends it goes with the body"), PlaceOf(*Plates), Walked, 0.5f);
	Plates->Close();
	Usual->Close();
	TestEqual(TEXT("ITS OWN CLOSING TIME, not the usual one"), Plates->GetLifeSpan(), 1.5f, 0.001f);
	Walks->SetActorLocation(WalkedOn);
	TestEqual(TEXT("WHAT FELL STAYS WHERE IT FELL"), PlaceOf(*Plates), Walked, 0.5f);
	TestEqual(TEXT("one that was not told to goes on with the body"), PlaceOf(*Usual), WalkedOn, 0.5f);
	TestEqual(TEXT("and so does one whose time still runs"), PlaceOf(*RunsOut), WalkedOn, 0.5f);

	Goes->Destroy();
	CataclysmTestWorld::RunClock(World, 0.7f);
	Walks->SetActorLocation(Began);
	TestEqual(TEXT("THAT ONE LETS GO A CLOSING TIME BEFORE ITS END, though nobody closes it"), PlaceOf(*RunsOut), WalkedOn, 0.5f);
	TestTrue(TEXT("one outlives a body that is destroyed"), OnTheDestroyed.IsValid() && OnTheDestroyed->IsEnding());
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("for longer than the usual closing time"), OnTheDestroyed.IsValid());
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("and then goes"), OnTheDestroyed.IsValid());

	ACataclysmModelLook* Fallen = ACataclysmModelLook::Show(*User, One, Hold(*Walks, true));
	if (!TestNotNull(TEXT("set-up: one more"), Fallen))
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmModelLook> OnTheFloor = Fallen;
	Fallen->Close();
	ACataclysmModelLook::EndWithTheFloor(*World);
	TestFalse(TEXT("what has fallen goes with the floor, though its enemy is still there"), OnTheFloor.IsValid());
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookShadowTest, "Cataclysm.ModelLook.OnlyWhatIsToldToCastsAShadowAndNothingIsInTheRoomsLighting")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	// THE SAME MODEL WITH ONE AND WITHOUT, which cannot be one drawn thing.
	FCataclysmModelPiece Pieces[] = {Piece(FVector::ZeroVector), Piece(FVector(100.0, 0.0, 0.0)), Piece(FVector(200.0, 0.0, 0.0))};
	Pieces[1].bCastsShadow = true;
	const ACataclysmModelLook* Look = ACataclysmModelLook::Show(*User, Pieces);
	if (!TestNotNull(TEXT("it is shown"), Look))
	{
		return false;
	}
	// BY WHAT HANGS ON IT: the store owns every part, so that the next look can use it.
	TArray<UInstancedStaticMeshComponent*> Parts;
	for (USceneComponent* Hangs : Look->GetRootComponent()->GetAttachChildren())
	{
		if (UInstancedStaticMeshComponent* Part = Cast<UInstancedStaticMeshComponent>(Hangs))
		{
			Parts.Add(Part);
		}
	}
	TestEqual(TEXT("two drawn things"), Parts.Num(), 2);
	int32 Cast = 0;
	int32 CastNone = 0;
	for (const UInstancedStaticMeshComponent* Part : Parts)
	{
		(Part->CastShadow ? Cast : CastNone) += Part->GetInstanceCount();
		TestFalse(TEXT("THE LIGHTING OF THE ROOM DOES NOT KNOW ITS UNBENT SHAPE"), Part->bAffectDistanceFieldLighting || Part->bAffectDynamicIndirectLighting);
	}
	TestEqual(TEXT("one casts a shadow"), Cast, 1);
	TestEqual(TEXT("and the two that were not told to cast none"), CastNone, 2);
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookFloorTest, "Cataclysm.ModelLook.ItGoesWhenTheFloorIsLeftUnlessItsBodyGoesAlong")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator);
	AActor* Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(0.0, 900.0, 100.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	const FCataclysmModelPiece One[] = {Piece(FVector(0.0, 300.0, 0.0))};
	const TWeakObjectPtr<ACataclysmModelLook> OnTheFloor = ACataclysmModelLook::Show(*Player, One);
	const TWeakObjectPtr<ACataclysmModelLook> OnTheEnemy = ACataclysmModelLook::Show(*Player, One, {Enemy->GetRootComponent()});
	const TWeakObjectPtr<ACataclysmModelLook> OnThePlayer = ACataclysmModelLook::Show(*Player, One, {Player->GetRootComponent()});
	// A HOLE THAT ENDS WITH ITS GROUND hangs on the zone, which is cleared after the creatures are.
	ACataclysmGroundZone* Ground = ACataclysmGroundZone::Spawn(Player, FVector(0.0, 300.0, 0.0), 200.0f, 30.0f, 1.0f);
	if (!TestTrue(TEXT("set-up: a zone with a root to hang on"), Ground && Ground->GetRootComponent()))
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmModelLook> OnTheZone = ACataclysmModelLook::Show(*Player, One, {Ground->GetRootComponent()});
	if (!TestTrue(TEXT("CONTROL: all four are shown"), OnTheFloor.IsValid() && OnTheEnemy.IsValid() && OnThePlayer.IsValid() && OnTheZone.IsValid()))
	{
		return false;
	}
	UCataclysmFloorContents::ClearTheFloor(*World, /*bCarryFollowers=*/true);
	TestFalse(TEXT("the one on the floor is gone"), OnTheFloor.IsValid());
	TestFalse(TEXT("and the one on an enemy of that floor"), OnTheEnemy.IsValid());
	TestFalse(TEXT("AND THE ONE ON A ZONE OF IT"), OnTheZone.IsValid());
	TestTrue(TEXT("THE ONE ON THE PLAYER GOES ALONG, as an aura does"), OnThePlayer.IsValid() && !OnThePlayer->IsEnding());
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookAgainTest, "Cataclysm.ModelLook.AnEndedOneIsUsedAgainAndWhoStillHoldsItHoldsNothing")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	AActor* Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(0.0, 500.0, 100.0), FRotator::ZeroRotator);
	const UCataclysmModelLookStore* Store = World->GetSubsystem<UCataclysmModelLookStore>();
	if (!TestNotNull(TEXT("set-up: an enemy"), Enemy) || !TestNotNull(TEXT("set-up: the store"), Store))
	{
		return false;
	}
	const FCataclysmModelPiece One[] = {Piece(FVector(0.0, 500.0, 100.0))};
	ACataclysmModelLook* First = ACataclysmModelLook::Show(*User, One, {Enemy->GetRootComponent()});
	ACataclysmModelLook* Belongs = ACataclysmModelLook::Show(*User, One);
	if (!TestNotNull(TEXT("one is shown"), First) || !TestNotNull(TEXT("and one that belongs to it"), Belongs))
	{
		return false;
	}
	// EVERYTHING A SKILL WRITES ON ONE.
	const TWeakObjectPtr<ACataclysmModelLook> OldEnd = First;
	const FName Colour(TEXT("Color"));
	First->Tags.Add(TEXT("Somebody's"));
	Belongs->SetOwner(First);
	First->Paint(Colour, FLinearColor::Red);
	First->GrowTo(2.0f, 0.0f);
	const UInstancedStaticMeshComponent* Drew = First->DrawnWith(Cube);
	if (!TestNotNull(TEXT("CONTROL: it is drawn"), Drew))
	{
		return false;
	}
	Enemy->SetActorHiddenInGame(true);
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestTrue(TEXT("WHAT IS ON AN ENEMY THAT IS NOT SEEN IS NOT SEEN, though its component belongs to another actor"), Drew->bHiddenInGame);
	First->Close();
	TestTrue(TEXT("CONTROL: while it closes it is still held"), OldEnd.IsValid());
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("WHEN IT IS OVER, WHO HELD IT HOLDS NOTHING"), OldEnd.IsValid());
	TestEqual(TEXT("what it was drawn with is in the store"), Store->Num(), 1);
	TestTrue(TEXT("it draws nothing there and hangs on nobody"), Drew->GetInstanceCount() == 0 && Drew->GetAttachParent() == nullptr);

	FCataclysmModelPiece Shadowed = Piece(FVector::ZeroVector);
	Shadowed.bCastsShadow = true;
	TestTrue(TEXT("FOR ONE OF ANOTHER KIND IT IS MADE NEW"), ACataclysmModelLook::Show(*User, MakeArrayView(&Shadowed, 1))->DrawnWith(Cube) != Drew);
	const FCataclysmModelPiece Two[] = {Piece(FVector(70.0, 0.0, 0.0)), Piece(FVector(90.0, 0.0, 0.0))};
	ACataclysmModelLook* Second = ACataclysmModelLook::Show(*User, Two);
	if (!TestTrue(TEXT("ONE OF ITS KIND IS DRAWN WITH THE SAME"), Second && Second->DrawnWith(Cube) == Drew))
	{
		return false;
	}
	TestEqual(TEXT("it is out of the store"), Store->Num(), 0);
	TestFalse(TEXT("THE OLD END STILL HOLDS NOTHING"), OldEnd.IsValid());
	TestEqual(TEXT("it draws what was asked for now"), Second->CountOf(Cube), 2);
	TestEqual(TEXT("there"), PlaceOf(*Second, 1), FVector(90.0, 0.0, 0.0), 0.1f);
	TestEqual(TEXT("as large as asked for, not as the last one had grown"), ToldOf(*Second)[4], 40.0f, 0.01f);
	TestEqual(TEXT("born now"), MaterialsOwn(*Second, ACataclysmModelLook::BornAt), NowIn(*World), 0.001f);
	TestTrue(TEXT("not closing"), MaterialsOwn(*Second, ACataclysmModelLook::ClosesAt) < 0.0f && !Second->IsEnding());
	TestFalse(TEXT("seen, though the enemy the last one hung on is not"), Second->IsHidden() || Drew->bHiddenInGame);
	TestTrue(TEXT("nobody's"), Second->Tags.IsEmpty() && Second->Children.IsEmpty());
	const UMaterialInstanceDynamic* Its = Cast<UMaterialInstanceDynamic>(Second->DrawnWith(Cube)->GetMaterial(0));
	TestTrue(TEXT("and without the last one's colour"), Its && Its->VectorParameterValues.IsEmpty());
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("IT STAYS: nothing of the last one's time ends it"), Second->GetLifeSpan() == 0.0f && Second->CountOf(Cube) == 2);
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookSpreadTest, "Cataclysm.ModelLook.AtMostFourAreMadeInOneFrameAndTheOthersInTheFramesAfterIt")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	CataclysmTestWorld::RunClock(World, 0.5f);
	const float Struck = NowIn(*World);
	const FName Colour(TEXT("Color"));
	TArray<ACataclysmModelLook*> Shown;
	for (int32 Index = 0; Index < 11; ++Index)
	{
		const FCataclysmModelPiece One[] = {Piece(FVector(100.0 * Index, 0.0, 0.0), Index == 7 ? 0.05f : 0.0f)};
		Shown.Add(ACataclysmModelLook::Show(*User, One));
		if (!TestNotNull(TEXT("every one is there at once, so that a skill can hold it"), Shown.Last()))
		{
			return false;
		}
		Shown.Last()->Paint(Colour, FLinearColor::Red);
	}
	// NOT BY `DrawnWith`, which draws it.
	const auto Drawn = [&Shown]
	{
		FString Which;
		for (const ACataclysmModelLook* One : Shown)
		{
			Which += One->IsWaiting() ? TEXT("-") : TEXT("X");
		}
		return Which;
	};
	TestEqual(TEXT("FOUR ARE DRAWN AT ONCE, those that were shown first"), Drawn(), TEXT("XXXX-------"));
	TestEqual(TEXT("one that is asked is drawn before its turn"), Shown[9]->CountOf(Cube), 1);
	Shown[10]->Close();
	TestTrue(TEXT("one that is closed before its turn closes"), Shown[10]->IsEnding());
	CataclysmTestWorld::RunClock(World, 0.05f);
	TestEqual(TEXT("in the next frame the next four"), Drawn(), TEXT("XXXXXXXX-XX"));
	CataclysmTestWorld::RunClock(World, 0.05f);
	TestEqual(TEXT("and then the last"), Drawn(), TEXT("XXXXXXXXXXX"));
	TestEqual(TEXT("THEY BEGAN WITH THE STRIKE, all of them"), MaterialsOwn(*Shown[8], ACataclysmModelLook::BornAt), Struck, 0.001f);
	const UMaterialInstanceDynamic* Its = Cast<UMaterialInstanceDynamic>(Shown[8]->DrawnWith(Cube)->GetMaterial(0));
	TestTrue(TEXT("and have the colour they were given while they waited"),
			 Its && Its->VectorParameterValues.Num() == 1 && Its->VectorParameterValues[0].ParameterValue == FLinearColor::Red);
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookStoreTest, "Cataclysm.ModelLook.TheStoreKeepsSixtyFourAndIsEmptiedWithTheFloor")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	const UCataclysmModelLookStore* Store = World->GetSubsystem<UCataclysmModelLookStore>();
	if (!TestNotNull(TEXT("set-up: the store"), Store))
	{
		return false;
	}
	const FCataclysmModelPiece One[] = {Piece(FVector::ZeroVector, 2.0f)};
	for (int32 Index = 0; Index < UCataclysmModelLookStore::Most + 6; ++Index)
	{
		ACataclysmModelLook::Show(*User, One);
	}
	const auto InTheWorld = [World]
	{
		int32 Many = 0;
		for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
		{
			++Many;
		}
		return Many;
	};
	TestEqual(TEXT("CONTROL: all are shown"), InTheWorld(), UCataclysmModelLookStore::Most + 6);
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestEqual(TEXT("sixty-four are kept"), Store->Num(), UCataclysmModelLookStore::Most);
	TestEqual(TEXT("and every look is gone"), InTheWorld(), 0);
	const ACataclysmModelLook* Stands = ACataclysmModelLook::Show(*User, One);
	TestTrue(TEXT("set-up: one stands, drawn from the store"), Stands && Store->Num() == UCataclysmModelLookStore::Most - 1);
	TestEqual(TEXT("ONLY WHAT STANDS COUNTS as going with the floor"), ACataclysmModelLook::EndWithTheFloor(*World), 1);
	TestEqual(TEXT("it is gone"), InTheWorld(), 0);
	TestEqual(TEXT("AND THE STORE IS EMPTY, of what that one gave back too"), Store->Num(), 0);
	TestNotNull(TEXT("the next one is made new"), ACataclysmModelLook::Show(*User, One));
	return true;
}

CATACLYSM_MODEL_LOOK_TEST(FCataclysmModelLookFilesTest, "Cataclysm.ModelLook.APieceWithoutItsFilesIsLeftOutAndTheOthersAreDrawn")
{
	using namespace CataclysmModelLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	// TWO KINDS WITHOUT A FILE: one that names none, and a model whose material is not named.
	FCataclysmModelPiece Bare = Piece(FVector::ZeroVector, 9.0f, Ball);
	Bare.Material = nullptr;
	const FCataclysmModelPiece Pieces[] = {FCataclysmModelPiece(), Bare, Piece(FVector(70.0, 0.0, 0.0), 1.0f)};
	const ACataclysmModelLook* Look = ACataclysmModelLook::Show(*User, Pieces);
	if (!TestNotNull(TEXT("what is there is shown"), Look))
	{
		return false;
	}
	TestEqual(TEXT("one is drawn"), Look->CountOf(Cube), 1);
	TestEqual(TEXT("at its own place"), PlaceOf(*Look), FVector(70.0, 0.0, 0.0), 0.1f);
	TestEqual(TEXT("the other is not"), Look->CountOf(Ball), 0);
	TestEqual(TEXT("and does not make it stay longer"), Look->GetLifeSpan(), 1.1f, 0.01f);
	TestNull(TEXT("none is shown when no file is there"), ACataclysmModelLook::Show(*User, MakeArrayView(Pieces, 2)));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
