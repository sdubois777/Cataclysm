// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmDeathStones.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmRisingCurse.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT DEATH'S GREATSWORD AND WAND BRING OUT OF THE GROUND, 2026-12-23. How it looks is judged in pictures. HERE: that it reaches as far as the blow at half,
 * whole and double area, that one bell serves one swing, and that nothing stays when its skill is over.
 */
namespace CataclysmDeathStonesTest
{
	using EMoment = ECataclysmVisualMoment;
	using ESign = ECataclysmDeathSign;

	/** Where a piece is told these, among the seven numbers of its material (`ACataclysmModelLook::NumbersEach`). */
	constexpr int32 LengthAt = 3;
	constexpr int32 SizeAt = 4;
	constexpr int32 BendAt = 5;

	/** What is drawn with this sign's model in the world and is not ending. */
	TArray<const UInstancedStaticMeshComponent*> Drawn(UWorld& World, ESign Sign, int32 Which = 0)
	{
		TArray<const UInstancedStaticMeshComponent*> All;
		for (TActorIterator<ACataclysmModelLook> It(&World); It; ++It)
		{
			const UInstancedStaticMeshComponent* Its = It->IsEnding() ? nullptr : It->DrawnWith(FCataclysmDeathSigns::ModelOf(Sign, Which));
			if (Its)
			{
				All.Add(Its);
			}
		}
		return All;
	}

	float Told(const UInstancedStaticMeshComponent* Piece, int32 Number)
	{
		return Piece->PerInstanceSMCustomData[Number];
	}

	/** A world with a player in it, and only Death's signs are made. */
	struct FStage
	{
		FStage()
		{
			Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
		}
		~FStage()
		{
			World->DestroyWorld(false);
		}
		/** Solid ground under the user's feet, for what asks for a floor before it comes up. */
		void LayAFloor() const
		{
			AActor* const Floor = World->SpawnActor<AActor>();
			UBoxComponent* const Solid = NewObject<UBoxComponent>(Floor);
			Solid->InitBoxExtent(FVector(6000.0f, 6000.0f, 20.0f));
			Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Solid->SetCollisionObjectType(ECC_WorldStatic);
			Solid->SetCollisionResponseToAllChannels(ECR_Block);
			Floor->SetRootComponent(Solid);
			Solid->RegisterComponent();
			Floor->SetActorLocation(FVector(0.0, 0.0, User->GetActorLocation().Z - User->GetSimpleCollisionHalfHeight() - 20.0));
		}
		FCataclysmVisualPlace Strike(float ReachCm) const
		{
			FCataclysmVisualPlace Place;
			Place.At = User->GetActorLocation();
			Place.Toward = Place.At + FVector(ReachCm, 0.0, 0.0);
			Place.RadiusCm = ReachCm;
			return Place;
		}

		FCataclysmSkillVisuals::FScopedTestAnswer Answer{true};
		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* User = nullptr;
	};
}

#define CATACLYSM_DEATH_STONES_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_DEATH_STONES_TEST(FCataclysmDeathStonesMusterTest, "Cataclysm.DeathStones.GravestonesStandAtTheEdgeOfTheMistAndNoneCloserAsItsBearerWalks")
{
	using namespace CataclysmDeathStonesTest;
	for (const float RadiusCm : {400.0f, 800.0f, 1600.0f})
	{
		FStage Scene;
		// A STONE COMES UP ONLY WHERE THERE IS FLOOR, and a test's world has none of its own.
		Scene.LayAFloor();
		AActor* Mist = FCataclysmDeathLooks::Look.Begin(*Scene.User, TEXT("Death_Greatsword_Support"), EMoment::While, TEXT("Death"), Scene.Strike(RadiusCm), Scene.User->GetRootComponent());
		if (!TestNotNull(TEXT("the look of the mist"), Mist))
		{
			return false;
		}
		const auto Look = [&](const TCHAR* When)
		{
			int32 Stones = 0;
			bool bAtTheEdge = true;
			for (TActorIterator<ACataclysmModelLook> It(Scene.World); It; ++It)
			{
				if (It->IsEnding())
				{
					continue;
				}
				++Stones;
				const double Share = FVector::Dist2D(It->GetActorLocation(), Scene.User->GetActorLocation()) / RadiusCm;
				// A STEP OF THE BEARER may lie between two looks at the stones.
				bAtTheEdge &= Share > 0.85 && Share < 1.15;
			}
			TestTrue(*FString::Printf(TEXT("%s, at %.0f cm: 1 to 14 stones, not %d"), When, RadiusCm, Stones), Stones >= 1 && Stones <= 14);
			TestTrue(*FString::Printf(TEXT("%s, at %.0f cm: all at the edge"), When, RadiusCm), bAtTheEdge);
		};
		CataclysmTestWorld::RunClock(Scene.World, 1.0f);
		Look(TEXT("standing"));
		// IT SKIPS A LONG WAY AT ONCE: every stone is left behind.
		Scene.User->SetActorLocation(Scene.User->GetActorLocation() + FVector(RadiusCm * 0.5f, 0.0, 0.0));
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		Look(TEXT("farther on"));
		FCataclysmDeathLooks::Look.End(*Mist);
		CataclysmTestWorld::RunClock(Scene.World, 1.0f);
		int32 Left = 0;
		for (TActorIterator<ACataclysmModelLook> It(Scene.World); It; ++It)
		{
			++Left;
		}
		TestEqual(TEXT("and none is left when the mist is gone"), Left, 0);
	}
	return true;
}

CATACLYSM_DEATH_STONES_TEST(FCataclysmDeathStonesBellTest, "Cataclysm.DeathStones.OneBellSwaysBackAndTollsAsFarAsTheBlowReaches")
{
	using namespace CataclysmDeathStonesTest;
	const TCHAR* const Row = TEXT("Death_Greatsword_Heavy");
	for (const float ReachCm : {225.0f, 450.0f, 900.0f})
	{
		FStage Scene;
		FCataclysmVisualPlace Swing = Scene.Strike(ReachCm);
		// THE SWING IS TOLD THE MIDDLE of its strike.
		Swing.At = (Swing.At + Swing.Toward) * 0.5;
		AActor* Sways = FCataclysmDeathLooks::Look.Begin(*Scene.User, Row, EMoment::Cast, TEXT("Death"), Swing, nullptr);
		const TArray<const UInstancedStaticMeshComponent*> Hangs = Drawn(*Scene.World, ESign::Toll);
		if (!TestNotNull(TEXT("the look of the swing"), Sways) || !TestEqual(TEXT("one bell hangs"), Hangs.Num(), 1))
		{
			return false;
		}
		TestEqual(TEXT("as far as the blow reaches"), Told(Hangs[0], LengthAt), ReachCm, 0.1f);
		FTransform Stands;
		Hangs[0]->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
		TestTrue(TEXT("and it swings round the user"), FVector::Dist2D(Stands.GetLocation(), Scene.User->GetActorLocation()) < 1.0);
		CataclysmTestWorld::RunClock(Scene.World, 0.5f);
		FCataclysmDeathLooks::Look.End(*Sways);
		FCataclysmDeathLooks::Look.Play(*Scene.User, Row, EMoment::Way, TEXT("Death"), Scene.Strike(ReachCm));
		TestEqual(TEXT("**the same bell tolls, and no second one**"), Drawn(*Scene.World, ESign::Toll).Num(), 1);
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		TestEqual(TEXT("and is gone after it"), Drawn(*Scene.World, ESign::Toll).Num(), 0);

		Sways = FCataclysmDeathLooks::Look.Begin(*Scene.User, Row, EMoment::Cast, TEXT("Death"), Swing, nullptr);
		TestEqual(TEXT("the next swing has a bell"), Drawn(*Scene.World, ESign::Toll).Num(), 1);
		FCataclysmDeathLooks::Look.End(*Sways);
		CataclysmTestWorld::RunClock(Scene.World, 0.4f);
		TestEqual(TEXT("**which goes when no blow comes**"), Drawn(*Scene.World, ESign::Toll).Num(), 0);
	}

	// AN AFTERIMAGE THAT REPEATS IT IN THE MIDDLE OF THE PLAYER'S SWING. That it says so of itself: `Cataclysm.SkillMoments`.
	FStage Scene;
	FCataclysmVisualPlace Swing = Scene.Strike(450.0f);
	Swing.At = (Swing.At + Swing.Toward) * 0.5;
	AActor* Sways = FCataclysmDeathLooks::Look.Begin(*Scene.User, Row, EMoment::Cast, TEXT("Death"), Swing, nullptr);
	CataclysmTestWorld::RunClock(Scene.World, 0.1f);
	FCataclysmVisualPlace Copied = Swing;
	Copied.bFromACopy = true;
	FCataclysmDeathLooks::Look.Play(*Scene.User, Row, EMoment::Cast, TEXT("Death"), Copied);
	TestEqual(TEXT("**AN AFTERIMAGE'S SWING HANGS NO SECOND BELL BESIDE THE PLAYER**"), Drawn(*Scene.World, ESign::Toll).Num(), 1);
	Copied = Scene.Strike(450.0f);
	Copied.At += FVector(0.0, 900.0, 0.0);
	Copied.Toward += FVector(0.0, 900.0, 0.0);
	Copied.bFromACopy = true;
	FCataclysmDeathLooks::Look.Play(*Scene.User, Row, EMoment::Way, TEXT("Death"), Copied);
	TestEqual(TEXT("**ITS BLOW TOLLS A BELL OF ITS OWN and leaves the player's hanging**"), Drawn(*Scene.World, ESign::Toll).Num(), 2);
	if (TestNotNull(TEXT("the look of the player's swing"), Sways))
	{
		FCataclysmDeathLooks::Look.End(*Sways);
	}
	FCataclysmDeathLooks::Look.Play(*Scene.User, Row, EMoment::Way, TEXT("Death"), Scene.Strike(450.0f));
	TestEqual(TEXT("the player's blow tolls the one that hung"), Drawn(*Scene.World, ESign::Toll).Num(), 2);
	CataclysmTestWorld::RunClock(Scene.World, 1.8f);
	TestEqual(TEXT("**AND NONE STAYS**"), Drawn(*Scene.World, ESign::Toll).Num(), 0);

	FCataclysmDeathLooks::Look.Begin(*Scene.User, Row, EMoment::Cast, TEXT("Death"), Swing, nullptr);
	FCataclysmDeathLooks::Look.Begin(*Scene.User, Row, EMoment::Cast, TEXT("Death"), Swing, nullptr);
	TestEqual(TEXT("a bell that still hangs goes as the next is hung"), Drawn(*Scene.World, ESign::Toll).Num(), 1);
	return true;
}

CATACLYSM_DEATH_STONES_TEST(FCataclysmDeathStonesRidgeTest, "Cataclysm.DeathStones.RequiemsRidgeReachesAsFarAsItStrikesAndRisesWithTheFervour")
{
	using namespace CataclysmDeathStonesTest;
	const TCHAR* const Row = TEXT("Death_Wand_Ultimate");
	for (const float ReachCm : {700.0f, 1400.0f, 2800.0f})
	{
		TArray<float> High;
		for (const float Strength : {0.0f, 1.0f})
		{
			FStage Scene;
			FCataclysmVisualPlace Place = Scene.Strike(ReachCm);
			Place.Strength = Strength;
			FCataclysmDeathLooks::Look.Play(*Scene.User, Row, EMoment::Way, TEXT("Death"), Place);
			const TArray<const UInstancedStaticMeshComponent*> Ridge = Drawn(*Scene.World, ESign::Ridge);
			const TArray<const UInstancedStaticMeshComponent*> Skulls = Drawn(*Scene.World, ESign::Ridge, 1);
			if (!TestTrue(TEXT("one ridge, two things to draw"), Ridge.Num() == 1 && Skulls.Num() == 1))
			{
				return false;
			}
			TestEqual(TEXT("of all its pieces"), Ridge[0]->GetInstanceCount() + Skulls[0]->GetInstanceCount(), FCataclysmDeathStones::RidgePieces);
			TestEqual(TEXT("**ONE WITH A SKULL FOR FIVE WITHOUT**"), Ridge[0]->GetInstanceCount(), 5 * Skulls[0]->GetInstanceCount());
			for (const UInstancedStaticMeshComponent* Kind : {Ridge[0], Skulls[0]})
			{
				int32 Turned = 0;
				for (int32 Index = 0; Index < Kind->GetInstanceCount(); ++Index)
				{
					const int32 First = Index * ACataclysmModelLook::NumbersEach;
					TestEqual(TEXT("each as far as it strikes"), Told(Kind, First + LengthAt), ReachCm, 0.1f);
					TestEqual(TEXT("**AND ALL EQUALLY HIGH**, whichever way round they lie"), FMath::Abs(Told(Kind, First + SizeAt)), FMath::Abs(Told(Ridge[0], SizeAt)), 0.01f);
					Turned += Told(Kind, First + SizeAt) < 0.0f ? 1 : 0;
				}
				TestTrue(TEXT("**SOME OF EACH KIND LIE THE OTHER WAY ROUND**"), Turned > 0 && Turned < Kind->GetInstanceCount());
			}
			High.Add(FMath::Abs(Told(Ridge[0], SizeAt)));
			TestEqual(TEXT("no skull where the user sings"), Drawn(*Scene.World, ESign::Skull).Num(), 0);

			Place.bFromADevice = true;
			Place.At += FVector(0.0, 5000.0, 0.0);
			Place.Toward += FVector(0.0, 5000.0, 0.0);
			FCataclysmDeathLooks::Look.Play(*Scene.User, Row, EMoment::Way, TEXT("Death"), Place);
			TestEqual(TEXT("**a skull sings on a device**"), Drawn(*Scene.World, ESign::Skull).Num(), 1);
			CataclysmTestWorld::RunClock(Scene.World, 3.0f);
			TestEqual(TEXT("and the floor is closed again"), Drawn(*Scene.World, ESign::Ridge).Num(), 0);
		}
		TestTrue(TEXT("**higher with all the Fervour, and never above a hip**"), High[1] > High[0] * 1.5f && High[1] <= 95.0f);
	}
	// ITS ENCHANTMENT'S RING STRIKES AS IT PASSES.
	FStage Scene;
	FCataclysmVisualPlace Ring = Scene.Strike(2000.0f);
	Ring.Seconds = 1.0f;
	FCataclysmDeathLooks::Look.Play(*Scene.User, Row, EMoment::Wave, TEXT("Death"), Ring);
	const TArray<const UInstancedStaticMeshComponent*> Runs = Drawn(*Scene.World, ESign::Ridge);
	if (TestEqual(TEXT("the ring's ridge"), Runs.Num(), 1))
	{
		TestEqual(TEXT("takes as long as the ring"), Told(Runs[0], BendAt), 1.0f, 0.001f);
		TestEqual(TEXT("and goes as far"), Told(Runs[0], LengthAt), 2000.0f, 0.1f);
	}
	return true;
}

CATACLYSM_DEATH_STONES_TEST(FCataclysmDeathStonesSlabTest, "Cataclysm.DeathStones.ASlabBurstsFromBelowOnlyAfterTheUserHasSunk")
{
	using namespace CataclysmDeathStonesTest;
	const TCHAR* const Row = TEXT("Death_Greatsword_Movement");
	FStage Scene;
	const auto UpwardOfTheNext = [&]
	{
		FCataclysmDeathLooks::Look.Play(*Scene.User, Row, EMoment::Arrive, TEXT("Death"), Scene.Strike(400.0f));
		const TArray<const UInstancedStaticMeshComponent*> Pieces = Drawn(*Scene.World, ESign::SlabBroken);
		const float Upward = Pieces.Num() == 1 ? Told(Pieces[0], BendAt) : -1.0f;
		CataclysmTestWorld::RunClock(Scene.World, 3.0f);
		return Upward;
	};
	const float Cracks = UpwardOfTheNext();
	AActor* Sunk = FCataclysmDeathLooks::Look.Begin(*Scene.User, Row, EMoment::Open, TEXT("Death"), Scene.Strike(400.0f), nullptr);
	if (!TestNotNull(TEXT("the look of the sink"), Sunk))
	{
		return false;
	}
	TestEqual(TEXT("one slab closes over the user"), Drawn(*Scene.World, ESign::Slab).Num(), 1);
	CataclysmTestWorld::RunClock(Scene.World, 1.0f);
	FCataclysmDeathLooks::Look.End(*Sunk);
	const float Bursts = UpwardOfTheNext();
	TestTrue(TEXT("a landing cracks one under its weight"), Cracks > 0.0f && Cracks < 240.0f);
	TestTrue(TEXT("**and a sink bursts it from below**"), Bursts > 240.0f);
	TestEqual(TEXT("the next landing cracks one again"), UpwardOfTheNext(), Cracks);
	return true;
}

CATACLYSM_DEATH_STONES_TEST(FCataclysmDeathStonesHalvesTest, "Cataclysm.DeathStones.ASoulThatSplitsFliesAsTwoHalvesAndOneThatDoesNotIsWhole")
{
	using namespace CataclysmDeathStonesTest;
	const TCHAR* const Row = TEXT("Death_Wand_Heavy");
	FStage Scene;
	// A NEW WORLD'S FIRST STEP only takes up what waits for the clock, and fires none of it.
	CataclysmTestWorld::RunClock(Scene.World, 0.05f);
	const auto Halves = [&](int32 Hosts)
	{
		FCataclysmVisualPlace Place = Scene.Strike(500.0f);
		for (int32 Index = 0; Index < Hosts; ++Index)
		{
			Place.Toward = Place.At + FVector(500.0, 300.0 * Index, 0.0);
			FCataclysmDeathLooks::Look.Play(*Scene.User, Row, EMoment::TornFree, TEXT("Death"), Place);
		}
		CataclysmTestWorld::RunClock(Scene.World, 0.05f);
		TArray<float> Which;
		for (const UInstancedStaticMeshComponent* Face : Drawn(*Scene.World, ESign::Shade))
		{
			Which.Add(Told(Face, SizeAt));
		}
		Which.Sort();
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		return Which;
	};
	TestTrue(TEXT("into one host it flies whole"), Halves(1) == TArray<float>{0.0f});
	TestTrue(TEXT("**into two it is one half and the other**"), Halves(2) == TArray<float>{1.0f, 2.0f});
	TestTrue(TEXT("and whole again the next time"), Halves(1) == TArray<float>{0.0f});
	TestTrue(TEXT("no wand is drawn in its host"), FCataclysmSkillBodies::BuriesItsOwnFigure(Row) && !FCataclysmSkillBodies::BuriesItsOwnFigure(TEXT("Demonic_Dagger_Heavy")));
	return true;
}

CATACLYSM_DEATH_STONES_TEST(FCataclysmDeathStonesFacesTest, "Cataclysm.DeathStones.SixFacesClingToTheShouldersAndEachShotTakesOne")
{
	using namespace CataclysmDeathStonesTest;
	const TCHAR* const Row = TEXT("Death_Wand_Special");
	FStage Scene;
	if (!TestNotNull(TEXT("set-up: a body with shoulders"), Scene.User->GetMesh()->GetSkeletalMeshAsset()))
	{
		return false;
	}
	const auto Clinging = [&]
	{
		int32 Count = 0;
		for (const UInstancedStaticMeshComponent* Face : Drawn(*Scene.World, ESign::Shade))
		{
			Count += Told(Face, BendAt) == static_cast<float>(ECataclysmShadeDoes::Floats) ? 1 : 0;
		}
		return Count;
	};
	const FCataclysmVisualPlace Place = Scene.Strike(100.0f);
	AActor* Shoulders = FCataclysmDeathLooks::Look.Begin(*Scene.User, Row, EMoment::Shoulders, TEXT("Death"), Place, Scene.User->GetRootComponent());
	if (!TestNotNull(TEXT("the look on the shoulders"), Shoulders))
	{
		return false;
	}
	TestEqual(TEXT("six faces"), Clinging(), 6);
	// AS A SHOT OF THE SKILL BEGINS ITS LOOK.
	const auto Flies = [&](const FVector& From, bool bFromADevice)
	{
		AActor* Shot = Scene.World->SpawnActor<ATargetPoint>(From, FRotator::ZeroRotator);
		return FCataclysmSkillVisuals::BeginFlight(Scene.User, *Shot, Row, TEXT("Death"), 100.0f, bFromADevice).Num();
	};
	const FVector AtTheUser = Scene.User->GetActorLocation() + FVector(60.0, 0.0, 0.0);
	TestTrue(TEXT("set-up: a gadget's shot has a look"), Flies(AtTheUser, /*bFromADevice=*/true) > 0);
	TestEqual(TEXT("**A GADGET'S SHOT TAKES NONE FROM THE USER, though it leaves beside them**"), Clinging(), 6);
	Flies(AtTheUser + FVector(900.0, 0.0, 0.0), /*bFromADevice=*/false);
	TestEqual(TEXT("**NOR DOES AN AFTERIMAGE'S, which leaves from elsewhere**"), Clinging(), 6);
	Flies(AtTheUser, /*bFromADevice=*/false);
	TestEqual(TEXT("**one has left with the user's first shot**"), Clinging(), 5);
	FCataclysmDeathLooks::Look.End(*Shoulders);
	TestEqual(TEXT("and none stays when the use is over"), Clinging(), 0);
	return true;
}

CATACLYSM_DEATH_STONES_TEST(FCataclysmDeathStonesRingTest, "Cataclysm.DeathStones.FacesRiseInOneCircleRoundTheUserLookOutwardAndLeaveTogether")
{
	using namespace CataclysmDeathStonesTest;
	const TCHAR* const Row = TEXT("Death_Wand_Special");
	constexpr int32 Shots = 6;
	FStage Scene;
	FCataclysmVisualPlace Place = Scene.Strike(100.0f);
	Place.Seconds = 0.5f;
	TArray<AActor*> Looks;
	for (int32 Index = 0; Index < Shots; ++Index)
	{
		Place.Toward = Place.At + FVector(1200.0, 0.0, 0.0).RotateAngleAxis(360.0f * Index / Shots, FVector::UpVector);
		Looks.Add(FCataclysmDeathLooks::Look.Begin(*Scene.User, Row, EMoment::Cast, TEXT("Death"), Place, nullptr));
	}
	const auto Faces = [&]
	{
		TArray<FTransform> All;
		for (const UInstancedStaticMeshComponent* Face : Drawn(*Scene.World, ESign::Shade))
		{
			Face->GetInstanceTransform(0, All.AddDefaulted_GetRef(), /*bWorldSpace=*/true);
		}
		return All;
	};
	const TArray<FTransform> Low = Faces();
	if (!TestEqual(TEXT("**one face for each shot**"), Low.Num(), Shots))
	{
		return false;
	}
	// THE USER WALKS AND TURNS meanwhile.
	const FVector Walked(150.0, 80.0, 0.0);
	Scene.User->SetActorLocationAndRotation(Scene.User->GetActorLocation() + Walked, FRotator(0.0, 90.0, 0.0), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	CataclysmTestWorld::RunClock(Scene.World, 0.45f);
	const TArray<FTransform> High = Faces();
	if (!TestEqual(TEXT("all are there"), High.Num(), Shots))
	{
		return false;
	}
	const FVector Middle = Scene.User->GetActorLocation();
	FVector Together = FVector::ZeroVector;
	for (int32 Index = 0; Index < Shots; ++Index)
	{
		const FVector Out = (High[Index].GetLocation() - Middle).GetSafeNormal2D();
		Together += Out;
		TestTrue(TEXT("**it rose**"), High[Index].GetLocation().Z > Low[Index].GetLocation().Z + 50.0);
		TestEqual(TEXT("**as far from the user as the others, who walked**"), FVector::Dist2D(High[Index].GetLocation(), Middle), 78.0, 4.0);
		const FVector Gaze = High[Index].GetRotation().GetForwardVector();
		TestTrue(TEXT("**and looks outward**"), FVector::DotProduct(Gaze.GetSafeNormal2D(), Out) > 0.99);
		TestTrue(TEXT("**and a little up**, so that the face is seen from above"), Gaze.Z > 0.3 && Gaze.Z < 0.6);
	}
	TestTrue(TEXT("**on every side alike**"), Together.Size() < 0.1);
	for (AActor* Look : Looks)
	{
		if (Look)
		{
			FCataclysmDeathLooks::Look.End(*Look);
		}
	}
	TestEqual(TEXT("**none hangs there as the shots leave**"), Faces().Num(), 0);
	return true;
}

CATACLYSM_DEATH_STONES_TEST(FCataclysmDeathStonesGraveTest, "Cataclysm.DeathStones.ThePlayersPaleShadeLiesInTheGraveForAsLongAsTheMarkStands")
{
	using namespace CataclysmDeathStonesTest;
	FStage Scene;
	const auto Shades = [&]
	{
		int32 Count = 0;
		for (TActorIterator<AActor> It(Scene.World); It; ++It)
		{
			const USkeletalMeshComponent* Body = *It == Scene.User ? nullptr : It->FindComponentByClass<USkeletalMeshComponent>();
			Count += Body && Body->GetSkeletalMeshAsset() == Scene.User->GetMesh()->GetSkeletalMeshAsset() ? 1 : 0;
		}
		return Count;
	};
	FActorSpawnParameters OwnedByThePlayer;
	OwnedByThePlayer.Owner = Scene.User;
	AActor* Mark = Scene.World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(FVector(400.0, 0.0, 0.0)), OwnedByThePlayer);
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = FVector(400.0, 0.0, 0.0);
	AActor* Grave = FCataclysmDeathLooks::Look.Begin(*Mark, TEXT("Death_Wand_Movement"), EMoment::Mark, TEXT("Death"), Place, nullptr);
	if (!TestNotNull(TEXT("the look of the mark"), Grave))
	{
		return false;
	}
	TestEqual(TEXT("one shade lies there"), Shades(), 1);
	CataclysmTestWorld::RunClock(Scene.World, 4.0f);
	TestEqual(TEXT("**and still does after four seconds**"), Shades(), 1);
	FCataclysmDeathLooks::Look.End(*Grave);
	CataclysmTestWorld::RunClock(Scene.World, 0.5f);
	TestEqual(TEXT("it is gone with the mark"), Shades(), 0);
	return true;
}

CATACLYSM_DEATH_STONES_TEST(FCataclysmDeathStonesWispsTest, "Cataclysm.DeathStones.EveryWispAWandHoldsIsALightAtTheWand")
{
	using namespace CataclysmDeathStonesTest;
	FStage Scene;
	const auto Lights = [&]
	{
		return Scene.Answer.Asked.FilterByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.SkillRow == TEXT("Death_Wand_Support") && One.Moment == EMoment::Stands; }).Num();
	};
	UCataclysmWispBank* Bank = UCataclysmWispBank::On(Scene.User);
	FCataclysmRiseFigures Wisp;
	Wisp.Kind = TEXT("Wisp");
	Wisp.LifetimeSeconds = 5.0f;
	for (int32 Held = 1; Held <= 6; ++Held)
	{
		TestTrue(TEXT("set-up: it is held"), Bank && Bank->Hold(Wisp, 6));
		TestEqual(TEXT("one light more"), Lights(), Held);
	}
	TestFalse(TEXT("a seventh is lost"), Bank->Hold(Wisp, 6));
	TestEqual(TEXT("**and brings no light**"), Lights(), 6);
	UCataclysmWispBank::EmptyOn(Scene.User);
	Bank->Hold(Wisp, 6);
	TestEqual(TEXT("an emptied wand begins with one"), Lights(), 7);
	return true;
}

CATACLYSM_DEATH_STONES_TEST(FCataclysmDeathStonesNoConeTest, "Cataclysm.DeathStones.AWispIsALightAndNoConeAlsoAfterItsFirstFrame")
{
	using namespace CataclysmDeathStonesTest;
	FStage Scene;
	const auto Raise = [&](double AtX)
	{
		return ACataclysmMinion::Spawn(Scene.User, Scene.User->GetActorLocation() + FVector(AtX, 0.0, 0.0), 30.0f, /*bBurns=*/false, TEXT("Wisp"));
	};
	// AS EACH SKILL DRESSES ITS OWN, before the minion has had its first frame.
	ACataclysmMinion* OutOfTheGrave = Raise(300.0);
	ACataclysmMinion* OutOfTheSnare = Raise(600.0);
	const ACataclysmMinion* Plain = Raise(900.0);
	if (!TestNotNull(TEXT("set-up: a wisp"), OutOfTheGrave) || !TestNotNull(TEXT("set-up: another"), OutOfTheSnare)
		|| !TestNotNull(TEXT("set-up: one that nothing dresses"), Plain))
	{
		return false;
	}
	FCataclysmSkillVisuals::BeginLasting(OutOfTheGrave, TEXT("Death_Staff_Special"), TEXT("Death"), EMoment::Stands, nullptr);
	FCataclysmDeathLooks::DressARisen(*Scene.User, *OutOfTheSnare, TEXT("Wisp"));
	CataclysmTestWorld::RunClock(Scene.World, 0.2f);
	const auto ShowsACone = [](const ACataclysmMinion& One)
	{
		return One.PlaceholderBody && One.PlaceholderBody->IsVisible() && One.PlaceholderBody->GetStaticMesh();
	};
	TestTrue(TEXT("control: a minion without a body shows its cone after that frame"), ShowsACone(*Plain));
	TestFalse(TEXT("**one out of Grave Mouth does not**"), ShowsACone(*OutOfTheGrave));
	TestFalse(TEXT("**nor one out of Soul Snare**"), ShowsACone(*OutOfTheSnare));
	return true;
}

#undef CATACLYSM_DEATH_STONES_TEST

#endif // WITH_AUTOMATION_TESTS
