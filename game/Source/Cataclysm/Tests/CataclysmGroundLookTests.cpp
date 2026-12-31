// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The ground the Warhammer's skills break, 2026-12-23: Crater's pit, Break the World's bowl, Groundbreaker's cracks and Upthrust's
 * rocks. How they look is judged in pictures. HERE: that each skill has its look and every file of it, that the look is as large as the
 * terrain, that a ridge stays solid, and that the look closes when its terrain ends.
 */
namespace CataclysmGroundLookTest
{
	const FName Demonic(TEXT("Demonic"));
	const FName Crater(TEXT("Demonic_Warhammer_Movement"));

	const ACataclysmGroundLook* OnlyLookOf(FAutomationTestBase& Test, const ACataclysmTerrain& Terrain)
	{
		return Test.TestEqual(TEXT("it wears one look"), Terrain.LooksWorn().Num(), 1) ? Terrain.LooksWorn()[0].Get() : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookRowsTest, "Cataclysm.GroundLook.EverySkillThatBreaksTheGroundHasItsLookAndItsFiles",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGroundLookRowsTest::RunTest(const FString&)
{
	int32 Breaks = 0;
	for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
	{
		if (Visual.Moment != ECataclysmVisualMoment::Ground)
		{
			continue;
		}
		++Breaks;
		const FName Row(Visual.SkillRow);
		TestNotNull(*(Row.ToString() + TEXT(" throws up dust, so its ground is drawn too")), ACataclysmGroundLook::RowFor(Row));
		const TArray<FString> Ahead = FCataclysmSkillVisuals::FilesOf({Row});
		for (const FString& File : ACataclysmGroundLook::FilesOf(Row))
		{
			TestNotNull(*(File + TEXT(" is there")), LoadObject<UObject>(nullptr, *File));
			TestTrue(*(File + TEXT(" is loaded ahead with its skill")), Ahead.Contains(File));
		}
	}
	// EACH IS IN THE PAGE OF LOOKS THE OWNER APPROVED: Unbroken's floor breaks where its skill enchantment plants the user, and Thicket's spears
	// break out of the ground.
	// AND WAR'S SPEAR, 2026-12-30: the floor heaves where Iron Fortress and Ballista bring a machine up, and the Impaler's plate waits in broken earth.
	TestEqual(TEXT("four skills of the Demonic Warhammer, Unbroken, Thicket, Death's Open Grave and three of War's Spear leave broken ground"), Breaks, 10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookPitTest, "Cataclysm.GroundLook.APitIsDrawnAsLargeAsItIsAndClosesWhenItEnds",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGroundLookPitTest::RunTest(const FString&)
{
	using namespace CataclysmGroundLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmTerrain* Pit = ACataclysmTerrain::Spawn(User, ECataclysmTerrainKind::Pit, FVector(300.0, 0.0, 0.0),
													  FVector(300.0, 0.0, 0.0), 500.0f, 8.0f, 1.0f);
	if (!TestNotNull(TEXT("set-up: a pit is left"), Pit))
	{
		return false;
	}
	Pit->WearTheLookOf(FName(TEXT("Death_Scythe_Movement")), Demonic);
	TestTrue(TEXT("A SKILL WITHOUT A LOOK KEEPS THE FLAT DISC"), Pit->LooksWorn().IsEmpty() && Pit->DiscDrawing()->IsVisible());

	Pit->WearTheLookOf(Crater, Demonic);
	const ACataclysmGroundLook* Look = OnlyLookOf(*this, *Pit);
	if (!Look || !TestNotNull(TEXT("drawn into the floor"), Look->Broken()))
	{
		return false;
	}
	TestFalse(TEXT("and the flat disc no longer"), Pit->DiscDrawing()->IsVisible());
	TestEqual(TEXT("AS LARGE AS THE PIT IS, with the picture's border"), static_cast<float>(Look->Broken()->DecalSize.Y),
			  500.0f * ACataclysmGroundLook::PictureReach, 0.1f);
	TestEqual(TEXT("under the pit's middle"), static_cast<float>(FVector::Dist2D(Look->GetActorLocation(), Pit->GetActorLocation())),
			  0.0f, 0.1f);
	TestEqual(TEXT("with 13 slabs that lean at its edge and the 54 stones it threw"), Look->StoneCount(), 13 + 54);
	TestFalse(TEXT("it stays open while the pit is there"), Look->IsClosing());
	Pit->Destroy();
	TestTrue(TEXT("IT CLOSES WHEN THE PIT ENDS, and is not gone at once"), IsValid(Look) && Look->IsClosing());
	TestEqual(TEXT("and then it goes by itself"), Look->GetLifeSpan(), ACataclysmGroundLook::ClosingSeconds, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookTearTest, "Cataclysm.GroundLook.AnImpClimbsOutOfACleftAcrossItsWayThatCloses",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGroundLookTearTest::RunTest(const FString&)
{
	using namespace CataclysmGroundLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* const User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmMinion* const Imp = ACataclysmMinion::Spawn(User, FVector(300.0, 0.0, 90.0), 20.0f, false, FString());
	AStaticMeshActor* const Floor = World->SpawnActor<AStaticMeshActor>(FVector(0.0, 0.0, -50.0), FRotator::ZeroRotator);
	UStaticMesh* const Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestTrue(TEXT("set-up: a servant and a floor"), User && Imp && Floor && Cube))
	{
		return false;
	}
	Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
	Floor->SetActorScale3D(FVector(20.0, 20.0, 1.0));
	Floor->GetStaticMeshComponent()->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Imp->SetActorRotation(FRotator(0.0, 30.0, 0.0));
	TestNull(TEXT("CONTROL: a crater's look opens under nobody who rises"), ACataclysmGroundLook::OpenUnderWhatRises(*User, Crater, *Imp, Demonic));
	ACataclysmGroundLook* const Look = ACataclysmGroundLook::OpenUnderWhatRises(*User, FName(TEXT("Demonic_Staff_Special")), *Imp, Demonic);
	if (!TestTrue(TEXT("**THE FLOOR BREAKS OPEN UNDER IT**"), Look && Look->Broken()))
	{
		return false;
	}
	TestEqual(TEXT("where it stands"), static_cast<float>(FVector::Dist2D(Look->GetActorLocation(), Imp->GetActorLocation())), 0.0f, 1.0f);
	// THE PICTURE'S LONG SIDE is the decal's own up, which lies on the floor.
	const FVector Along = FRotator(0.0, 120.0, 0.0).Vector();
	TestEqual(TEXT("**ACROSS ITS WAY**"), FMath::Abs(static_cast<float>(FVector::DotProduct(Look->Broken()->GetUpVector(), Along))), 1.0f, 0.01f);
	TestEqual(TEXT("five slabs lean at its edge and no stone is thrown"), Look->StoneCount(), 5);
	TestFalse(TEXT("open as it climbs"), Look->IsClosing());
	CataclysmTestWorld::RunClock(World, ACataclysmGroundLook::UnderWhatRisesSeconds + 0.2f);
	TestTrue(TEXT("**AND IT CLOSES BY ITSELF**"), Look->IsClosing());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookDentTest, "Cataclysm.GroundLook.TheFloorDentsUnderWhomHaymakerLandedOnAndNowhereElse",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The War Fist's Haymaker, 2026-12-30: a shallow dent of broken slabs under the enemy it struck, in place of a drawn crack. */
bool FCataclysmGroundLookDentTest::RunTest(const FString&)
{
	using namespace CataclysmGroundLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* const User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	AStaticMeshActor* const Floor = World->SpawnActor<AStaticMeshActor>(FVector(0.0, 0.0, -50.0), FRotator::ZeroRotator);
	UStaticMesh* const Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestTrue(TEXT("set-up: a user and a floor"), User && Floor && Cube))
	{
		return false;
	}
	Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
	Floor->SetActorScale3D(FVector(20.0, 20.0, 1.0));
	Floor->GetStaticMeshComponent()->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	const FName War(TEXT("War"));
	const FName Haymaker(TEXT("War_Fist_Heavy"));
	const FVector Stood(300.0, 0.0, 90.0);
	const FVector Went(0.0, 100.0, 0.0);
	TestNull(TEXT("CONTROL: a punch that is no Haymaker dents nothing"),
			 ACataclysmGroundLook::OpenUnderTheStruck(*User, FName(TEXT("War_Fist_Basic")), Stood, Went, War));
	TestNull(TEXT("CONTROL: nor does the Warhammer's Earthquake, which breaks the floor where it struck"),
			 ACataclysmGroundLook::OpenUnderTheStruck(*User, FName(TEXT("War_Warhammer_Heavy")), Stood, Went, War));
	TestNull(TEXT("**A HAYMAKER THAT MEETS NOBODY BREAKS NO FLOOR**"), ACataclysmGroundLook::OpenWhereItStruck(*User, Haymaker, FVector::ZeroVector, Stood, War));
	ACataclysmGroundLook* const Look = ACataclysmGroundLook::OpenUnderTheStruck(*User, Haymaker, Stood, Went, War);
	if (!TestTrue(TEXT("**THE FLOOR DENTS UNDER WHOM IT LANDED ON**"), Look && Look->Broken()))
	{
		return false;
	}
	TestEqual(TEXT("where that one stood"), static_cast<float>(FVector::Dist2D(Look->GetActorLocation(), Stood)), 0.0f, 1.0f);
	const float AcrossCm = static_cast<float>(Look->Broken()->DecalSize.Y) / ACataclysmGroundLook::PictureReach * 2.0f;
	TestTrue(TEXT("**A DENT AND NO CRATER: between 1.4 and 2 m across**"), AcrossCm >= 140.0f && AcrossCm <= 200.0f);
	TestEqual(TEXT("five slabs lean in it and no stone is thrown"), Look->StoneCount(), 5);
	TestEqual(TEXT("**TURNED THE WAY THE BLOW WENT**"),
			  FMath::Abs(static_cast<float>(FVector::DotProduct(Look->Broken()->GetUpVector(), Went.GetSafeNormal()))), 1.0f, 0.01f);
	TestFalse(TEXT("it stays for a while"), Look->IsClosing());
	CataclysmTestWorld::RunClock(World, 9.2f);
	TestTrue(TEXT("**AND IT CLOSES BY ITSELF**"), Look->IsClosing());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookRidgeTest, "Cataclysm.GroundLook.ARidgeIsDrawnAsRocksAndItsWallStaysSolid",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGroundLookRidgeTest::RunTest(const FString&)
{
	using namespace CataclysmGroundLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmTerrain* Ridge = ACataclysmTerrain::Spawn(User, ECataclysmTerrainKind::Wall, FVector(700.0, 300.0, 0.0),
														FVector(1700.0, 300.0, 0.0), 1000.0f, 8.0f, 1.0f);
	if (!TestNotNull(TEXT("set-up: a ridge is raised"), Ridge))
	{
		return false;
	}
	Ridge->WearTheLookOf(FName(TEXT("Demonic_Warhammer_Special")), Demonic);
	const ACataclysmGroundLook* Look = OnlyLookOf(*this, *Ridge);
	if (!Look)
	{
		return false;
	}
	const UInstancedStaticMeshComponent* Wall = Ridge->FindComponentByClass<UInstancedStaticMeshComponent>();
	TestTrue(TEXT("THE WALL STILL STOPS WHAT COMES"), Wall && Wall->GetInstanceCount() == 1
			 && Wall->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics);
	TestTrue(TEXT("only no longer drawn as a block"), Wall && !Wall->IsVisible());
	TestTrue(TEXT("stones stand along it, with slabs at its foot"), Look->StoneCount() >= 24);
	TInlineComponentArray<UDecalComponent*> Cracks(Look);
	TestEqual(TEXT("and cracks run out from under it"), Cracks.Num(), 4);
	TestEqual(TEXT("dust rises in two places as it sinks"), Look->DustPlaces(), 2);
	FBox Rocks(ForceInit);
	TInlineComponentArray<UInstancedStaticMeshComponent*> Shapes(Look);
	for (const UInstancedStaticMeshComponent* Shape : Shapes)
	{
		TestEqual(TEXT("a rock stops nothing itself"), Shape->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		for (int32 Index = 0; Index < Shape->GetInstanceCount(); ++Index)
		{
			FTransform Where;
			Shape->GetInstanceTransform(Index, Where, /*bWorldSpace=*/true);
			Rocks += Where.GetLocation();
		}
	}
	TestTrue(*FString::Printf(TEXT("FROM ONE END OF THE WALL TO THE OTHER (%s)"), *Rocks.ToString()),
			 Rocks.Min.X > 640.0 && Rocks.Min.X < 780.0 && Rocks.Max.X > 1620.0 && Rocks.Max.X < 1770.0
			 && Rocks.Min.Y > 140.0 && Rocks.Max.Y < 460.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookLineTest, "Cataclysm.GroundLook.ACrackAlongALineIsSeveralOneIntoTheNext",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Groundbreaker's skill enchantment runs its fissure 5 m the way of the blow. */
bool FCataclysmGroundLookLineTest::RunTest(const FString&)
{
	using namespace CataclysmGroundLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmTerrain* Line = ACataclysmTerrain::Spawn(User, ECataclysmTerrainKind::Fissure, FVector::ZeroVector,
													   FVector(400.0, 0.0, 0.0), 50.0f, 6.0f, 1.0f);
	if (!TestNotNull(TEXT("set-up: a fissure is left"), Line))
	{
		return false;
	}
	Line->WearTheLookOf(FName(TEXT("Demonic_Warhammer_Support")), Demonic);
	const TArray<TWeakObjectPtr<ACataclysmGroundLook>>& Looks = Line->LooksWorn();
	if (!TestTrue(TEXT("several cracks"), Looks.Num() > 2))
	{
		return false;
	}
	TestEqual(TEXT("the first at its near end"), static_cast<float>(Looks[0]->GetActorLocation().X), 0.0f, 0.1f);
	TestEqual(TEXT("the last at its far end"), static_cast<float>(Looks.Last()->GetActorLocation().X), 400.0f, 0.1f);
	for (int32 Index = 1; Index < Looks.Num(); ++Index)
	{
		TestTrue(TEXT("and each touches the next"),
				 FVector::Dist2D(Looks[Index - 1]->GetActorLocation(), Looks[Index]->GetActorLocation()) <= 2.0 * 50.0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookAgainTest, "Cataclysm.GroundLook.ASecondBlowIntoAnOpenCrackOpensThatOneFurther",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Three stars on one place ran together into a coral. A blow beside it, or another user's, still breaks its own. */
bool FCataclysmGroundLookAgainTest::RunTest(const FString&)
{
	using namespace CataclysmGroundLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	AActor* Other = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	const FName Row(TEXT("Demonic_Warhammer_Support"));
	ACataclysmGroundLook* First = User ? ACataclysmGroundLook::Open(*User, Row, FVector::ZeroVector, 200.0f, Demonic) : nullptr;
	if (!TestTrue(TEXT("set-up: a crack"), First && First->Broken() && Other))
	{
		return false;
	}
	TestTrue(TEXT("**half a metre beside its middle it is the same crack**"),
			 ACataclysmGroundLook::Open(*User, Row, FVector(50.0, 0.0, 0.0), 200.0f, Demonic) == First);
	TestEqual(TEXT("AS LARGE AS BOTH REACH, so nobody trips over what is not drawn"), static_cast<float>(First->Broken()->DecalSize.Y),
			  250.0f * ACataclysmGroundLook::PictureReach, 0.1f);
	const ACataclysmGroundLook* Beside = ACataclysmGroundLook::Open(*User, Row, FVector(150.0, 0.0, 0.0), 200.0f, Demonic);
	TestTrue(TEXT("farther away it is another"), Beside && Beside != First);
	const ACataclysmGroundLook* Theirs = ACataclysmGroundLook::Open(*Other, Row, FVector::ZeroVector, 200.0f, Demonic);
	TestTrue(TEXT("and so is another user's"), Theirs && Theirs != First);
	First->Close();
	TestFalse(TEXT("**the end of one blow's fissure leaves it open for the other**"), First->IsClosing());
	First->Close();
	TestTrue(TEXT("and the end of the last closes it"), First->IsClosing());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookLavaTest, "Cataclysm.GroundLook.LavaAndSlagLieWhereTheGroundBurnsAndCloseWithIt",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Infernal Plunge's pool and Molten Cleave's curve. */
bool FCataclysmGroundLookLavaTest::RunTest(const FString&)
{
	using namespace CataclysmGroundLookTest;
	const FName Plunge(TEXT("Demonic_Greataxe_Movement"));
	const FName Cleave(TEXT("Demonic_Greataxe_Heavy"));
	for (const FName Row : {Plunge, Cleave})
	{
		const TArray<FString> Files = ACataclysmGroundLook::FilesOf(Row);
		// THE SLAG: its ground, what bubbles on it and the dust as it shuts. THE POOL ALSO the material and the six shapes of its slabs, and no
		// stone to throw.
		TestEqual(*(Row.ToString() + TEXT(" names its ground, and only the pool has slabs")), Files.Num(), Row == Plunge ? 10 : 3);
		for (const FString& File : Files)
		{
			TestNotNull(*(File + TEXT(" is there")), LoadObject<UObject>(nullptr, *File));
		}
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmGroundZone* Pool = ACataclysmGroundZone::Spawn(User, FVector(300.0, 0.0, 0.0), 500.0f, 5.0f, 1.0f);
	// ACROSS THE FRONT OF A USER WHO FACES +X.
	ACataclysmGroundZone* Curve =
		ACataclysmGroundZone::SpawnAlong(User, FVector(200.0, -346.0, 0.0), FVector(200.0, 346.0, 0.0), 150.0f, 6.0f, 1.0f);
	if (!TestTrue(TEXT("set-up: both burn"), Pool && Curve))
	{
		return false;
	}
	TestNull(TEXT("GROUND OF A SKILL WITHOUT THIS LOOK KEEPS ITS FLAMES"),
			 ACataclysmGroundLook::OpenUnder(*User, Crater, *Pool, FVector::ZeroVector, Demonic));
	const ACataclysmGroundLook* Lava = ACataclysmGroundLook::OpenUnder(*User, Plunge, *Pool, FVector::ZeroVector, Demonic);
	const ACataclysmGroundLook* Slag = ACataclysmGroundLook::OpenUnder(*User, Cleave, *Curve, FVector::ZeroVector, Demonic);
	if (!TestTrue(TEXT("both are drawn into the floor"), Lava && Slag && Lava->Broken() && Slag->Broken()))
	{
		return false;
	}
	TestEqual(TEXT("THE POOL IS AS LARGE AS WHAT BURNS"), static_cast<float>(Lava->Broken()->DecalSize.Y),
			  500.0f * ACataclysmGroundLook::PictureReach, 0.1f);
	TestEqual(TEXT("the slag reaches from end to end of it"), static_cast<float>(Slag->Broken()->DecalSize.Y),
			  496.0f * ACataclysmGroundLook::PictureReach, 0.1f);
	TestEqual(TEXT("and lies over its middle"), Slag->GetActorLocation().X, 200.0, 0.1);
	TestEqual(TEXT("**four slabs lean at the pool's rim and no stone is thrown: rocks are the Warhammer's**"), Lava->StoneCount(), 4);
	TestEqual(TEXT("and none lies on the slag"), Slag->StoneCount(), 0);
	// "YOUR PERSISTENT AOE ZONES FOLLOW YOU" moves the ground that burns.
	Curve->MoveBy(FVector(0.0, 300.0, 0.0));
	TestEqual(TEXT("**WHERE THE GROUND THAT BURNS GOES THE SLAG GOES TOO**"), Slag->GetActorLocation().Y, 300.0, 0.1);
	TestEqual(TEXT("its picture with it"), Slag->Broken()->GetComponentLocation().Y, 300.0, 0.1);
	TestEqual(TEXT("and the pool, which did not move, stays"), Lava->GetActorLocation().Y, 0.0, 0.1);
	Pool->Destroy();
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestTrue(TEXT("THE POOL CLOSES WHEN ITS GROUND IS GONE"), IsValid(Lava) && Lava->IsClosing());
	TestFalse(TEXT("and the slag burns on"), Slag->IsClosing());
	CataclysmTestWorld::RunClock(World, 6.2f);
	TestTrue(TEXT("until its own time is over"), !IsValid(Slag) || Slag->IsClosing());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookRingTest, "Cataclysm.GroundLook.ARingOfRockStandsAllRoundAndItsDustRunsRoundWithIt",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Upthrust's skill enchantment raises a ring of 5 m round its user instead of a line. */
bool FCataclysmGroundLookRingTest::RunTest(const FString&)
{
	using namespace CataclysmGroundLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	// TURNED ASIDE, because the first piece of a ring stands at the world's X however its user is turned.
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator(0.0f, 70.0f, 0.0f));
	ACataclysmTerrain* Ring = ACataclysmTerrain::SpawnWallRing(User, FVector::ZeroVector, 500.0f, 8.0f, 1.0f);
	if (!TestNotNull(TEXT("set-up: a ring is raised"), Ring))
	{
		return false;
	}
	Ring->WearTheLookOf(FName(TEXT("Demonic_Warhammer_Special")), Demonic);
	const ACataclysmGroundLook* Look = OnlyLookOf(*this, *Ring);
	if (!Look)
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("**AS IT SINKS DUST RISES IN A FEW PLACES, not two for each of its 16 pieces (%d)**"), Look->DustPlaces()),
			 Look->DustPlaces() >= 4 && Look->DustPlaces() <= 8);
	int32 Quarter[4] = {};
	float Tallest[4] = {};
	TInlineComponentArray<UInstancedStaticMeshComponent*> Shapes(Look);
	for (const UInstancedStaticMeshComponent* Shape : Shapes)
	{
		for (int32 Index = 0; Index < Shape->GetInstanceCount(); ++Index)
		{
			FTransform Where;
			Shape->GetInstanceTransform(Index, Where, /*bWorldSpace=*/true);
			const int32 In = (Where.GetLocation().X > 0.0 ? 1 : 0) + (Where.GetLocation().Y > 0.0 ? 2 : 0);
			++Quarter[In];
			Tallest[In] = FMath::Max(Tallest[In], static_cast<float>(Shape->GetStaticMesh()->GetBoundingBox().TransformBy(Where).Max.Z));
		}
	}
	for (int32 In = 0; In < 4; ++In)
	{
		TestTrue(*FString::Printf(TEXT("rocks on every side: %d in quarter %d"), Quarter[In], In), Quarter[In] >= 15);
		TestTrue(*FString::Printf(TEXT("AS TALL ON EVERY SIDE: %.2f"), Tallest[In]),
				 Tallest[In] > 0.7f * FMath::Max3(Tallest[0], Tallest[1], FMath::Max(Tallest[2], Tallest[3])));
	}
	const auto Asked = [&Answer](ECataclysmVisualMoment Moment)
	{
		return Answer.Asked.FilterByPredicate([Moment](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == Moment; });
	};
	TestEqual(TEXT("no dust along a line"), Asked(ECataclysmVisualMoment::Ground).Num(), 0);
	const TArray<FCataclysmSkillVisuals::FAsked> Dust = Asked(ECataclysmVisualMoment::Round);
	if (TestEqual(TEXT("ITS DUST, ALL ROUND"), Dust.Num(), 1))
	{
		TestEqual(TEXT("as large as the ring"), Dust[0].Scale, 1.0f, 0.01f);
		TestEqual(TEXT("and it begins where the first rock rises"), Dust[0].Yaw, 0.0f, 0.1f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookCrowdTest, "Cataclysm.GroundLook.ABlowOnACrowdCracksTheFloorUnderTheFirstTwelve",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Groundbreaker cracks the floor under every enemy a blow strikes, and forty looks in one frame are too many. */
bool FCataclysmGroundLookCrowdTest::RunTest(const FString&)
{
	using namespace CataclysmGroundLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	const FName Row(TEXT("Demonic_Warhammer_Support"));
	const auto Crack = [&](double X)
	{
		ACataclysmTerrain* Made = ACataclysmTerrain::Spawn(User, ECataclysmTerrainKind::Fissure, FVector(X, 0.0, 0.0), FVector(X, 0.0, 0.0),
														   200.0f, 6.0f, 1.0f);
		if (Made)
		{
			Made->WearTheLookOf(Row, Demonic);
		}
		return Made;
	};
	TArray<const ACataclysmTerrain*> Cracks;
	for (int32 Index = 0; Index < 40; ++Index)
	{
		const ACataclysmTerrain* One = Crack(300.0 * Index);
		if (!TestNotNull(TEXT("set-up: a fissure under each of forty"), One))
		{
			return false;
		}
		Cracks.Add(One);
	}
	int32 Worn = 0;
	for (int32 Index = 0; Index < Cracks.Num(); ++Index)
	{
		const bool bWears = !Cracks[Index]->LooksWorn().IsEmpty();
		Worn += bWears ? 1 : 0;
		TestEqual(*FString::Printf(TEXT("fissure %d has its look or its flat mark, never neither"), Index), Cracks[Index]->DiscDrawing()->IsVisible(),
				  !bWears);
	}
	TestEqual(TEXT("**TWELVE OF THEM ARE DRAWN BROKEN**"), Worn, 12);
	TestTrue(TEXT("the first ones, which are the nearest"), !Cracks[11]->LooksWorn().IsEmpty() && Cracks[12]->LooksWorn().IsEmpty());
	const ACataclysmTerrain* Same = Crack(20.0);
	TestTrue(TEXT("one that falls into a crack already open wears that one"), Same && Same->LooksWorn().Num() == 1);
	CataclysmTestWorld::RunClock(World, 0.1f);
	const ACataclysmTerrain* Next = Crack(-900.0);
	TestTrue(TEXT("and the next blow breaks the floor again"), Next && Next->LooksWorn().Num() == 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookNextFloorTest, "Cataclysm.GroundLook.TheNextFloorBeginsWithoutTheLastOnesBrokenGround",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Every floor is built at the same coordinates, and a look closes for three seconds and a half. */
bool FCataclysmGroundLookNextFloorTest::RunTest(const FString&)
{
	using namespace CataclysmGroundLookTest;
	for (const bool bKeepTheRulesCreatures : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		ACataclysmTerrain* Pit = ACataclysmTerrain::Spawn(User, ECataclysmTerrainKind::Pit, FVector::ZeroVector, FVector::ZeroVector, 500.0f, 8.0f,
														  1.0f);
		if (!TestNotNull(TEXT("set-up: a pit"), Pit))
		{
			return false;
		}
		Pit->WearTheLookOf(Crater, Demonic);
		ACataclysmGroundLook::Open(*User, Crater, FVector(2000.0, 0.0, 0.0), 300.0f, Demonic);
		const auto Looks = [World]()
		{
			int32 Count = 0;
			for (TActorIterator<ACataclysmGroundLook> It(World); It; ++It)
			{
				Count += IsValid(*It) ? 1 : 0;
			}
			return Count;
		};
		TestEqual(TEXT("set-up: the pit's look and one without terrain"), Looks(), 2);
		UCataclysmFloorContents::ClearTheFloor(*World, /*bCarryFollowers=*/false, bKeepTheRulesCreatures);
		TestEqual(TEXT("**NEITHER IS LEFT, closing or open**"), Looks(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundLookEdgeTest, "Cataclysm.GroundLook.NoSlabLiesWhereThereIsNoFloor",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Crater at the edge of a floor. */
bool FCataclysmGroundLookEdgeTest::RunTest(const FString&)
{
	using namespace CataclysmGroundLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(-1000.0, 0.0, -50.0), FRotator::ZeroRotator);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestTrue(TEXT("set-up: a floor to lay"), User && Floor && Cube))
	{
		return false;
	}
	// FROM X = -2000 TO 0, its top at nought.
	Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
	Floor->SetActorScale3D(FVector(20.0, 40.0, 1.0));
	Floor->GetStaticMeshComponent()->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	const ACataclysmGroundLook* Whole = ACataclysmGroundLook::Open(*User, Crater, FVector(-1000.0, 0.0, 0.0), 500.0f, Demonic, 0.0f);
	const ACataclysmGroundLook* AtTheEdge = ACataclysmGroundLook::Open(*User, Crater, FVector(-100.0, 1000.0, 0.0), 500.0f, Demonic, 0.0f);
	if (!TestTrue(TEXT("set-up: both are open"), Whole && AtTheEdge))
	{
		return false;
	}
	TestEqual(TEXT("with floor all round every slab lies there"), Whole->StoneCount(), 13 + 54);
	TestTrue(*FString::Printf(TEXT("**at the edge those that would hang in the air are left out (%d)**"), AtTheEdge->StoneCount()),
			 AtTheEdge->StoneCount() < Whole->StoneCount() - 3);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
